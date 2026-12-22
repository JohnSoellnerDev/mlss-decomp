/* Field object frame coordinate, state and step index, state overrides and sprite slot. */

#include "global.h"
#include "struct/obj_class.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "gfx/sprite_parts.h"
#include "field/obj_state.h"
#include "globals.h"
#include "field/obj_motion.h"

/* FieldObj.flags216 bits 2-3: how many directions the object's frames face (0: one, 1: four,
   2/3: eight). Bit 4 clear: mirrored directions share frames, so a group has 3 (or 5) frames;
   set: every direction has its own. gFrameAttrTable[bits 2-3][bit 4][direction] gives the
   frame within the group (bits 0-6) and whether it is drawn flipped (bit 7). */
#define FIELD_OBJ_DIRS_MASK 0x0C
#define FIELD_OBJ_DIRS_4 0x04
#define FIELD_OBJ_ALL_DIRS_DRAWN 0x10

/*
 * Shows frame `index` of an object whose frames face several directions (index = group *
 * directions + direction, see FIELD_OBJ_DIRS_MASK): stores the direction (four-direction indices
 * are doubled to 0, 2, 4, 6) as the object's facing, looks up the group's frame for it in
 * gFrameAttrTable, loads that record into the sprite and flips the sprite when the table says so.
 * An object with one direction just loads record `index`.
 */
void obj_set_cell_coord(struct FieldObj *obj, s32 index, u32 loadFlags)
{
    u32 groupStart;
    u32 flipped;
    u8 attr;

    groupStart = 0;
    flipped = 0;
    if (obj->dirMode != 0)
    {
        if (!obj->allDirsDrawn)
        {
            if (obj->dirMode == 1)
            {
                /* 3 frames a group */
                s32 group = index / 4;
                groupStart = (group << 1) + group;
                index -= group << 2;
                index <<= 1;
            }
            else
            {
                /* 5 frames a group */
                s32 group = index / 8;
                groupStart = (group << 2) + group;
                index -= group << 3;
            }
        }
        else
        {
            if (obj->dirMode == 1)
            {
                s32 group = index / 4;
                groupStart = group << 2;
                index -= groupStart;
                index <<= 1;
            }
            else
            {
                s32 group = index / 8;
                groupStart = group << 3;
                index -= groupStart;
            }
        }
        obj->dir = index;
        obj->prev.dir = index;
        /* [flags216 bits 2-3][flags216 bit 4][direction] */
        attr = gFrameAttrTable[(obj->dirMode << 4) + (obj->allDirsDrawn << 3) + index];
        index = attr & 0x7F;
        flipped = attr >> 7;
    }
    obj_load_record(obj->sprite, groupStart + index, loadFlags, NULL, 0);
    obj->sprite->oam.bits.flipX = flipped;
}

void obj_sync_sub_slot(struct FieldObj *obj, s32 slot)
{
    /* Saves the sub-object's animation (anim21) and its flip bit (flags11 bit 6) in slot 0 or 1 of the
       object: anim220 or anim221, and the flip and has bits in flags215. */
    u32 flip;

    if (slot == 0)
    {
        obj->slotAnim[0] = obj->sprite->anim;
        flip = obj->sprite->oam.bits.flipX;
        obj->flipAnim0 = flip;
        obj->hasAnim0 = 1;
    }
    else
    {
        obj->slotAnim[1] = obj->sprite->anim;
        flip = obj->sprite->oam.bits.flipX;
        obj->flipAnim1 = flip;
        obj->hasAnim1 = 1;
    }
}

/* 4-bit step index in bits 13-16 of the word at +0x214 */
struct IdxWord214
{
    u8 filler0[0x214];
    u32 lo13 : 13;
    u32 idx : 4;
    u32 hi15 : 15;
};

/* Sets the object's 4-bit step index (bits 13-16 of +0x214). With a source object, copies its index and moves it one
   step up when advance is set (up to 15) or one step down otherwise. Without one, goes to the top (15) or the bottom (0). */
void obj_step_index(struct FieldObj *obj, struct FieldObj *src, u32 advance)
{
    struct IdxWord214 *step = (struct IdxWord214 *)obj;

    if (src != NULL)
    {
        step->idx = src->depthLayer;
        if (advance)
        {
            if ((u32)step->idx < 15)
                step->idx++;
        }
        else
        {
            /* index bits tested on the whole word */
            if (*(u32 *)&FIELD_OBJ_BYTE(obj, 0x214) & 0x1E000)
                step->idx--;
        }
    }
    else
    {
        if (advance)
            step->idx = 15;
        else
            step->idx = 0;
    }
}

/* state byte: current state in bits 0-2, previous state in bits 3-5 */
struct StateBits214
{
    u8 cur : 3;
    u8 prev : 3;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

/* Sets the object's state, keeping the old one in the state byte as prev. States above 2 also reset unk02
 * from unk24, and state 3 reloads the sub's animation record. Sets bit6 at the end. */
void obj_set_state(struct FieldObj *obj, u8 state)
{
    struct StateBits214 *st = (struct StateBits214 *)&FIELD_OBJ_BYTE(obj, 0x214);

    st->prev = st->cur;
    st->cur = state;
    if (st->cur > 2)
    {
        u32 v;
        obj->heading = FIELD_OBJ_BYTE(obj, 0x24) << 5;
        v = FIELD_OBJ_BYTE(obj, 0x214);
        {
            register u32 mask asm("r0") = 7;
            mask &= v;
            if (mask == 3)
            {
                struct Sprite *sub = obj->sprite;
                obj_load_record(sub, sub->anim, 0, NULL, 0);
            }
        }
    }
    obj->stateChanged = 1;
}

/*
 * Undoes a temporary override: a pending state change goes back to the previous state (facing
 * reset for states above 2), an id set by obj_set_table_id_flag7 goes back to the saved one, and
 * the sprite animation is refreshed with the one saved in slot 0 (or the default). Then the
 * override flags are cleared and the class callback runs with 1.
 */
void obj_apply_state_a(struct FieldObj *obj)
{
    u8 *state;
    u32 bits;
    u32 restored;
    u32 prevState;
    u32 slotFlags;
    s32 anim;
    s32 flip;
    u8 idOverridden;

    state = &FIELD_OBJ_BYTE(obj, 0x214);
    bits = *state;
    if (bits & 0x40)
    {
        /* state changed: cur = prev */
        prevState = (bits << 26) >> 29;
        restored = (bits & -8) | prevState;
        *state = restored;
        if (((restored << 29) >> 29) > 2)
            obj->heading = FIELD_OBJ_BYTE(obj, 0x24) << 5;
        *(s8 *)state &= -0x41;
    }
    if (obj->idOverridden)
    {
        if (obj->nextSpriteKind != obj->spriteKind)
        {
            obj->spriteKind = obj->nextSpriteKind;
            obj_update_special_flag(obj);
        }
    }
    idOverridden = FIELD_OBJ_BYTE(obj, 0x214) >> 7;
    if (obj->hasAnim0)
        anim = obj->slotAnim[0];
    else
        anim = -1;
    slotFlags = FIELD_OBJ_BYTE(obj, 0x215);
    if (slotFlags & 2)
        flip = (slotFlags << 28) >> 31;
    else
        flip = -1;
    obj_refresh_anim_state(obj, idOverridden, anim, flip);
    obj->idOverridden = 0;
    obj->hasAnim0 = 0;
    ((void (*)(void *, u32))((struct ObjClass *)obj->klass)->fn3C)(
        (u8 *)obj + ((struct ObjClass *)obj->klass)->thisOffset38, 1);
}

/*
 * The slot-1 twin of obj_apply_state_a: undoes a temporary override. A pending state change goes
 * back to the previous state (facing reset for states above 2), an id overridden under flags215
 * bit 0 goes back to prevId21C, and the sprite animation is refreshed with the one saved in slot 1
 * (or the default). Then flags215 bit 0 and slot 1 are cleared; no class callback runs.
 */
void obj_apply_state_b(struct FieldObj *obj)
{
    u8 *state;
    u32 bits;
    u32 restored;
    u32 prevState;
    u8 idOverridden;
    u32 slotFlags;
    s32 anim;
    s32 flip;

    state = &FIELD_OBJ_BYTE(obj, 0x214);
    bits = *state;
    if (bits & 0x40)
    {
        /* state changed: cur = prev */
        prevState = (bits << 26) >> 29;
        restored = (bits & -8) | prevState;
        *state = restored;
        if (((restored << 29) >> 29) > 2)
            obj->heading = FIELD_OBJ_BYTE(obj, 0x24) << 5;
        *(s8 *)state &= -0x41;
    }
    if (obj->prevIdOverridden)
    {
        if (obj->prevSpriteKind != obj->spriteKind)
        {
            obj->spriteKind = obj->prevSpriteKind;
            obj_update_special_flag(obj);
        }
    }
    idOverridden = obj->prevIdOverridden != 0;
    if (obj->hasAnim1)
        anim = obj->slotAnim[1];
    else
        anim = -1;
    slotFlags = FIELD_OBJ_BYTE(obj, 0x215);
    if (slotFlags & 4)
        flip = (slotFlags << 27) >> 31;
    else
        flip = -1;
    obj_refresh_anim_state(obj, idOverridden, anim, flip);
    obj->prevIdOverridden = 0;
    obj->hasAnim1 = 0;
}

/* Points obj at the sprite set in object-slot table entry `slot` (gObjSlotTable: kind in bits 10-13, id in
   bits 0-9), and marks the table entries of its sprite as used, from `slot` on. */
void obj_set_sprite_slot(struct FieldObj *obj, u32 slot)
{
    u16 key;
    u32 kind;
    u16 id;
    u32 i;

    key = *(slot + gObjSlotTable);
    kind = (key >> 10) & 0xf;
    id = key & 0x3ff;
    obj->spriteExtra = ((kind + 1) << 12) | id;
    obj->sprite->banks.bits.paletteBank = kind;
    obj->sprite->paletteId = id;
    obj->sprite->palMask = 0;
    for (i = 0; i < (obj->sprite->flags13.byte >> 4); i++, slot++)
    {
        obj->sprite->palMask |= 1 << slot;
    }
}
