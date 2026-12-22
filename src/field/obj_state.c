/* Field object frame coordinate, state and step index, state overrides and sprite slot. */

#include "global.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "gfx/sprite_parts.h"
#include "field/obj_state.h"
#include "globals.h"
#include "field/obj_motion.h"

/* Shows animation `index` of an object that is drawn in several directions: index = group * directions +
 * direction (0-3 or 0-7, FieldObj.dirMode). The object turns to that direction; directions that are not
 * drawn are mirrored (gFrameAttrTable). With one direction index is the animation itself. */
void obj_set_dir_anim(struct FieldObj *obj, s32 index, u32 loadFlags)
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
                groupStart = group * 3;
                index -= group << 2;
                index <<= 1;
            }
            else
            {
                /* 5 frames a group */
                s32 group = index / 8;
                groupStart = group * 5;
                index -= group << 3;
            }
        }
        else if (obj->dirMode == 1)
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
        obj->dir = index;
        obj->prev.dir = index;
        /* [dirMode][allDirsDrawn][direction] */
        attr = gFrameAttrTable[(obj->dirMode << 4) + (obj->allDirsDrawn << 3) + index];
        index = attr & 0x7F;
        flipped = attr >> 7;
    }
    obj_load_record(obj->sprite, groupStart + index, loadFlags, NULL, 0);
    obj->sprite->oam.bits.flipX = flipped;
}

/* Keeps the sprite's animation and its flip in slot 0 or 1, for obj_undo_override_0 and _1. */
void obj_save_anim(struct FieldObj *obj, s32 slot)
{
    /* Saves the sprite's animation and its flip bit in slot 0 or 1 of the object, and marks the slot as used. */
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

/* FieldObj.depthLayer as a field of a whole word */
struct FieldObjDepthWord
{
    u8 filler0[0x214];
    u32 state : 13;
    u32 layer : 4;
    u32 rest : 15;
};

/* Puts the object one step in front of `src` in the draw order, or one behind it. Without `src` it goes to
 * the very front or back. */
void obj_set_depth_layer(struct FieldObj *obj, struct FieldObj *src, u32 advance)
{
    struct FieldObjDepthWord *depth = (struct FieldObjDepthWord *)obj;

    if (src != NULL)
    {
        depth->layer = src->depthLayer;
        if (advance)
        {
            if ((u32)depth->layer < 15)
                depth->layer++;
        }
        else if (obj->depthLayer != 0)
            depth->layer--;
    }
    else if (advance)
        depth->layer = 15;
    else
        depth->layer = 0;
}

/* Changes what the sprite shows; the old state is kept for obj_undo_override_0 and _1. */
void obj_set_state(struct FieldObj *obj, u8 state)
{
    obj->prevState = obj->state;
    obj->state = state;
    if (obj->state > 2)
    {
        u32 v;
        obj->heading = obj->dir << 5;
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

/* Puts back what was there before a temporary change: the state, the sprite of obj_override_table_sprite and
 * the animation in slot 0. */
void obj_undo_override_0(struct FieldObj *obj)
{
    u32 slotFlags;
    s32 anim;
    s32 flip;
    u8 idOverridden;

    if (obj->stateChanged)
    {
        /* state changed: cur = prev */
        obj->state = obj->prevState;
        if (obj->state > 2)
            obj->heading = obj->dir << 5;
        obj->stateChanged = 0;
    }
    if (obj->idOverridden && obj->nextSpriteKind != obj->spriteKind)
    {
        obj->spriteKind = obj->nextSpriteKind;
        obj_update_special_flag(obj);
    }
    idOverridden = obj->idOverridden;
    if (obj->hasAnim0)
        anim = obj->slotAnim[0];
    else
        anim = -1;
    if (obj->hasAnim0)
        flip = obj->flipAnim0;
    else
        flip = -1;
    obj_refresh_anim_state(obj, idOverridden, anim, flip);
    obj->idOverridden = 0;
    obj->hasAnim0 = 0;
    OBJ_CALL(obj, syncFacing, 1);
}

/* The same for the sprite of obj_set_table_sprite and slot 1. */
void obj_undo_override_1(struct FieldObj *obj)
{
    u8 idOverridden;
    u32 slotFlags;
    s32 anim;
    s32 flip;

    if (obj->stateChanged)
    {
        /* state changed: cur = prev */
        obj->state = obj->prevState;
        if (obj->state > 2)
            obj->heading = obj->dir << 5;
        obj->stateChanged = 0;
    }
    if (obj->prevIdOverridden && obj->prevSpriteKind != obj->spriteKind)
    {
        obj->spriteKind = obj->prevSpriteKind;
        obj_update_special_flag(obj);
    }
    idOverridden = obj->prevIdOverridden != 0;
    if (obj->hasAnim1)
        anim = obj->slotAnim[1];
    else
        anim = -1;
    if (obj->hasAnim1)
        flip = obj->flipAnim1;
    else
        flip = -1;
    obj_refresh_anim_state(obj, idOverridden, anim, flip);
    obj->prevIdOverridden = 0;
    obj->hasAnim1 = 0;
}

/* Gives the sprite the palette of table entry `slot` (gObjSlotTable: bank in bits 10-13, palette in bits
 * 0-9) and marks the palettes it takes up from there on. */
void obj_set_palette_slot(struct FieldObj *obj, u32 slot)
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
