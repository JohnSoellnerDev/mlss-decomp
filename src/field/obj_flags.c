/* Field object flag, id and move-parameter setters, sprite entry allocation, link fields and
 * constructor defaults. */

#include "global.h"
#include "struct/sub_bits12.h"
#include "struct/field_data.h"
#include "struct/field_obj.h"
#include "struct/field_bits24.h"
#include "struct/flags216_bits.h"
#include "struct/stage_bits.h"
#include "struct/bit2_byte.h"
#include "struct/bit6_byte.h"
#include "struct/sprite.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "structs.h"
#include "field/obj_flags.h"
#include "gfx/sprite_parts.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/slot_buf.h"
#include "struct/flag7_byte.h"

struct LinkBits20F
{
    u8 bit0 : 1;
    u8 linked : 1;
    u8 hi6 : 6;
} __attribute__((packed));

static inline void obj_alloc_entry_inl(struct FieldObj *obj, u8 mode)
{
    if (obj->entrySprite != 0xFFFF)
    {
        s32 shift = 0;

        while (((((u8)(obj->sprite->slotMask >> shift)) ^ 1) & 1) != 0)
            shift++;
        obj->entry =
            sprite_alloc(obj->spriteTable, mode, obj->entrySprite, (u8)(shift + 0x10), 0xFFFF, 0xFFFF);
        ((struct Flags216Bits *)&obj->flags.bytes.b216)->entry = 1;
    }
}

// Links (linked != 0) or unlinks a FieldObj's sprite. Linking queues the sprite update and marks or
// allocates its menu entry when flags20E bit 6 is set; unlinking unmarks the entry, stores the link
// in unk23D and takes the sprite off the list. Nothing happens if unk222 is 0xFF or the link is unchanged.
void obj_set_sprite_link(struct FieldObj *obj, u32 linked)
{
    if (obj->spriteKindIndex == 0xFF)
        return;
    if (((struct LinkBits20F *)&obj->flags.bytes.b20F)->linked == linked)
        return;
    ((struct LinkBits20F *)&obj->flags.bytes.b20F)->linked = linked;
    if (linked != 0)
    {
        u32 mode = ((struct SubBits12 *)&obj->sprite->flags.byte)->mode;

        obj_queue_update(obj->sprite);
        ((struct SubBits12 *)&obj->sprite->flags.byte)->mode = mode;
        if (obj->flags.bytes.b20E & 0x40)
        {
            if (obj->entry != 0xFF)
                menu_entry_mark_1(obj->spriteTable, obj->entry);
            else
                obj_alloc_entry_inl(obj, 0xFF);
        }
    }
    else
    {
        if (obj->entry != 0xFF)
            menu_entry_mark_2(obj->spriteTable, obj->entry);
        obj->icon = linked;
        unlink_d54(obj->sprite);
    }
}

/* flags213 bits 6-7: motion sub-mode, copied from sub->unk12 by obj_set_motion_mode */
struct FieldBits213
{
    u8 low : 6;
    u8 hi : 2;
};

/* 2-bit motion mode at halfword bits 7-8 (flags212 bit 7 and flags213 bit 0), set by obj_set_motion_mode;
   mode 1 picks the other move list */
struct FieldBits212
{
    u16 low : 7;
    u16 mode : 2;
    u16 high : 7;
};

struct FieldBit0
{
    u8 active : 1;
    u8 rest : 7;
};

struct FieldBit7
{
    u8 low : 7;
    u8 b7 : 1;
};

struct FieldTail
{
    s16 off;
    u16 pad;
    void (*callback)(u8 *, u32);
};

struct FieldBits12
{
    u8 b0 : 1;
    u8 mid2 : 2;
    u8 rest : 5;
};

struct FieldBit3
{
    u8 low3 : 3;
    u8 bit3 : 1;
    u8 high4 : 4;
};

struct FieldBit5
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 high2 : 2;
};

struct FieldBit6
{
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 high1 : 1;
};

struct FieldBits378
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b23 : 2;
    u8 b45 : 2;
    u8 b67 : 2;
};

struct FieldBits379
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

/* Sets the object's active flag (bit 0 of flags20C: it takes part in contacts) to `on`. */
void obj_set_active(struct FieldObj *obj, u32 on)
{
    ((struct FieldBit0 *)&obj->flags.bytes.b20C)->active = on;
}

static inline void set_u8_bits(u8 *p, u32 v)
{
    *p |= v;
}

/* Marks the object as changed: sets bit 0x10 of flags20D and bit 0x01 of flags217. */
void obj_mark_dirty(struct FieldObj *obj)
{
    set_u8_bits(&obj->flags.bytes.b20D, 0x10);
    set_u8_bits(&obj->flags.bytes.b217, 1);
}

struct FieldBit4
{
    u8 low : 4;
    u8 bit4 : 1;
    u8 high : 3;
};

struct FieldLow3
{
    u8 low3 : 3;
    u8 high5 : 5;
} __attribute__((packed));

struct FieldBits1F
{
    u8 lo : 2;
    u8 hi : 2;
    u8 rest : 4;
};

/* Script command 85: sets the two 2-bit fields of the object's sub-object byte (unk1F) to low and high, stores high
 * in unk23C and clears bit 4 of flags20D. */
void obj_set_sub_1f_bits(struct FieldObj *obj, u32 low, u32 high)
{
    obj->flags.bits.autoPriority = 0;
    ((struct FieldBits1F *)&obj->sprite->unk1F.byte)->lo = low;
    ((struct FieldBits1F *)&obj->sprite->unk1F.byte)->hi = high;
    obj->iconPriority = high;
}

/* Sets the object's id to entry tableIdx of its id table. If the id changed, the object's
 * special flag and animation are refreshed, and the object's request bit is set. */
void obj_set_table_id(struct FieldObj *obj, u8 tableIdx)
{
    u16 newId = obj->spriteKinds[tableIdx];
    u16 oldId = obj->spriteKind;

    obj->prevSpriteKind = oldId;
    obj->spriteKind = newId;
    if (obj->prevSpriteKind != newId)
    {
        obj_update_special_flag(obj);
        obj_refresh_anim_state(obj, 1, -1, -1);
    }
    ((struct FieldBit0 *)&obj->flags.bytes.b215)->active = 1;
}

/* Temporarily switches the object to the id in its id table at idx. The previous id is saved in
 * idPrevState7 so the override can undo it; a changed id refreshes the special flag and the
 * animation. Sets the override bit (state bit 7) that marks the object as overridden. */
void obj_set_table_id_flag7(struct FieldObj *obj, u8 idx)
{
    u16 newId = obj->spriteKinds[idx];
    u16 oldId = obj->spriteKind;

    obj->nextSpriteKind = oldId;
    obj->spriteKind = newId;
    if (obj->nextSpriteKind != newId)
    {
        obj_update_special_flag(obj);
        obj_refresh_anim_state(obj, 1, -1, -1);
    }
    ((struct FieldBit7 *)&obj->flags.bytes.b214)->b7 = 1;
}

/* Turns obj to face direction stage (0-7): the low bits of stage hold the facing, unk02 and unk2A
 * get the angle (stage * 32), unk4C gets the facing again, and the object's data callback runs with 0. */
void obj_set_stage(struct FieldObj *obj, u8 stage)
{
    ((struct FieldBits24 *)&obj->touch.bytes.b24)->low = stage;
    obj->heading = stage << 5;
    ((struct FieldBits24 *)&obj->prev.touch.bytes.b24)->low =
        ((struct FieldLow3 *)&obj->touch.bytes.b24)->low3;
    obj->prev.heading = obj->heading;
    ((struct FieldData *)obj->klass)->callback((u8 *)obj + ((struct FieldData *)obj->klass)->unk38, 0);
}

/* Sets an object's mode and copies it to the object's main sprite (sub->unk20). */
void flags_obj_set_mode(obj, mode) struct FieldObj *obj;
u8 mode;
{
    obj->animSpeed = mode;
    obj->sprite->animSpeed = mode;
}

/* Reloads the object's main sprite attributes from its current record group (sub->unk21),
 * so they follow any change to the group. */
void obj_refresh_sub_attr(struct FieldObj *obj)
{
    obj_load_record(obj->sprite, obj->sprite->anim, 0, NULL, 0);
}

/* Sets the object's current move speed (moveSpeed, 8.8 px a frame). The target speed (unk260) is not
 * touched. */
void set_half_23e(struct FieldObj *obj, s16 speed)
{
    obj->moveSpeed = speed;
}

/* Sets the rotation tween's mode (flags2B6 bits 4-5, axis E) to 0. */
void obj_clear_flags_2b6_30(struct FieldObj *obj)
{
    ((struct FlagPairs *)&obj->move.bytes.b2B6)->b45 = 0;
}

/* Clears the 2-bit field at bits 2-3 (mask 0x0C) of the object's flags2B6 byte. */
void obj_clear_flags_2b6_0c(struct FieldObj *obj)
{
    ((struct FlagPairs *)&obj->move.bytes.b2B6)->b23 = 0;
}

/* Clears the post-scale X tween mode (flags2B6 bits 0-1), leaving the other tween modes alone. */
void obj_clear_flags_2b6_03(struct FieldObj *obj)
{
    ((struct FlagPairs *)&obj->move.bytes.b2B6)->b01 = 0;
}

/* Clears bits 6-7 of obj's flags2B5 (the bits obj_flags_2b5_c0_set tests), leaving the other bits alone. */
void obj_clear_flags_2b5_c0(struct FieldObj *obj)
{
    obj->move.bytes.b2B5 &= 0x3F;
}

/* Clears the scale tween mode of axis A (flags2B5 bits 4-5), leaving the other flags alone. */
void obj_clear_flags_2b5_30(struct FieldObj *obj)
{
    ((struct FlagPairs *)&obj->move.bytes.b2B5)->b45 = 0;
}

/* Returns 1 if the rotation tween's mode (flags2B6 bits 4-5) is nonzero, 0 otherwise. */
u8 obj_flags_2b6_30_set(struct FieldObj *obj)
{
    u32 v = obj->move.bytes.b2B6 & 0x30;
    s32 r = (u8)v;

    while (v != 0)
    {
        r = 1;
        break;
    }
    return r;
}

/* Returns 1 if the tween mode in flags2B6 bits 2-3 (axis D) is nonzero, 0 otherwise. */
s32 obj_flags_2b6_0c_set(struct FieldObj *obj)
{
    u32 modeBits = obj->move.bytes.b2B6 & 0xC;
    s32 result = (u8)modeBits;

    while (modeBits != 0)
    {
        result = 1;
        break;
    }
    return result;
}

/* Returns 1 if the post-scale X tween's mode (flags2B6 bits 0-1) is nonzero, 0 otherwise. */
s32 obj_flags_2b6_03_set(struct FieldObj *obj)
{
    u32 mode = obj->move.bytes.b2B6 & 0x3;
    s32 active = (u8)mode;

    while (mode != 0)
    {
        active = 1;
        break;
    }
    return active;
}

/* Returns 1 if flags2B5 bits 6-7 are set, 0 otherwise. */
u8 obj_flags_2b5_c0_set(struct FieldObj *obj)
{
    u32 bits = obj->move.bytes.b2B5 & 0xC0;
    s32 anySet = (u8)bits;

    while (bits != 0)
    {
        anySet = 1;
        break;
    }
    return anySet;
}

/* Returns 1 if the object's scale tween (axis A's TweenMode, flags2B5 bits 4-5) is not off, 0 otherwise. */
u8 obj_flags_2b5_30_set(struct FieldObj *obj)
{
    u32 mode = obj->move.bytes.b2B5 & 0x30;
    s32 active = (u8)mode;
    while (mode != 0)
    {
        active = 1;
        break;
    }
    return active;
}

/* Starts obj's rotation tween: turns `angle` (whole units, the sign of `dir` gives the way) from the
 * sprite's current rotation, by `stepOrFrames` per frame (mode 1, TWEEN_STEP) or over `stepOrFrames`
 * frames (mode 2, TWEEN_TIMED). A timed tween of angle 0 isn't started: returns 0, else 1. */
u32 obj_set_move_params(obj, mode, angle, dir, stepOrFrames)
struct FieldObj *obj;
u32 mode;
u16 angle;
s32 dir;
u16 stepOrFrames;
{
    if (mode == 2 && angle == 0)
        return 0;
    obj->axisEBase = obj->sprite->rotation;
    if (dir >= 0)
        dir = 1;
    else
        dir = -1;
    obj->axisETarget = angle * (dir << 8);
    if (mode == 1)
        obj->axisEStep = stepOrFrames * dir;
    else
        obj->axisESpeed = stepOrFrames;
    obj->axisEOffset = 0;
    obj->axisECount = 0;
    ((struct FlagPairs *)&obj->move.bytes.b2B6)->b45 = mode & 3;
    return 1;
}

/* Returns bit 3 of flags2B5 (0 or 1). What the bit means is not known yet. */
u32 flag_2b5_bit3(struct FieldObj *obj)
{
    return (obj->move.bytes.b2B5 >> 3) & 1;
}

/* Starts a move to `value`: mode 0 goes through obj_init_motion, other modes through
   motion_obj_set_move_target. The speed (moveSpeed) is kept across the call, and flags2B5 bit 3 is set. */
void obj_set_move(struct FieldObj *obj, u32 mode, u32 value)
{
    s32 speed = obj->moveSpeed;

    if (mode == 0)
        obj_init_motion(obj, value, -1, -1);
    else
        motion_obj_set_move_target(obj, value, -1, -1);
    obj->moveSpeed = speed;
    ((struct FieldBit3 *)&obj->move.bytes.b2B5)->bit3 = 1;
}

/* Sets the object's default gravity to limit; the previous one is kept in pending268. */
void obj_set_limit(struct FieldObj *obj, s32 limit)
{
    obj->savedGravity = obj->defaultGravity;
    obj->defaultGravity = limit;
}

/* Returns 1 if any of flags2B5 bits 0-2 are set, 0 otherwise. */
u8 obj_flags_2b5_07_set(struct FieldObj *obj)
{
    u32 bits = obj->move.bytes.b2B5 & 0x7;
    s32 anySet = (u8)bits;

    while (bits != 0)
    {
        anySet = 1;
        break;
    }
    return anySet;
}

extern const u8 gObjMoveTableMode1[];

/* Sets the object's motion mode. Copies the sub-object's two motion bits into flags213, stores mode in
   flags212, points moveTable at the matching move list (mode 1 uses the other one), loads the first
   move entry into unk2B4 and re-links the sprite. */
void obj_set_motion_mode(struct FieldObj *obj, u32 mode)
{
    u32 subMode = ((u32)obj->sprite->flags.byte << 29) >> 30;

    ((struct FieldBits213 *)&obj->flags.bytes.b213)->hi = subMode;
    ((struct FieldBits212 *)&obj->flags.bytes.b212)->mode = mode;
    obj->blinkPtr = mode == 1 ? (u8 *)(gObjMoveTableMode1 + 1) : (u8 *)(gFrameAttrTable + 0x31);
    obj->blinkTimer = *obj->blinkPtr;
    obj_set_sprite_link(obj, 0);
}

/* Sort comparator for field objects: returns a->unk1C - b->unk1C (their sort depth), or 0
   when the depths are equal or both objects share a bit in their masks at ptr20 (bits 29-30). */
s32 obj_compare_depth(struct FieldObj *a, struct FieldObj *b)
{
    u32 mask;

    if (a->depth == b->depth)
        goto zero;
    if ((a->touch.bytes.b26 & 0xC) == 0 && (b->touch.bytes.b26 & 0xC) == 0)
        goto diff;
    mask = *a->tile;
    if ((((*b->tile) & mask) << 1) >> 30)
        goto zero;
diff:
    return a->depth - b->depth;
zero:
    return 0;
}

/* Runs the object's data callback (data->callback, with the object's sub-offset and idx), then keeps
 * its link to list[linkIndex], the object it stands on. Once its height (unk14) reaches the top of
 * that object (unk14 + unk18 + unk274), the link is dropped. unk1C gets the height the object is
 * drawn at: unk14, plus the linked object's top when it is still linked. */
void obj_update_link_pos(struct FieldObj *obj, struct FieldObj **list, u8 idx)
{
    struct FieldTail *tail;
    struct FieldObj *linked;
    s32 drawH;

    tail = (struct FieldTail *)((u8 *)((struct FieldData *)obj->klass) + 0x78);
    tail->callback((u8 *)obj + tail->off, idx);
    linked = 0;
    if (obj->linkIndex != -1)
    {
        linked = list[obj->linkIndex];
        if (obj->posZ >= linked->posZ + linked->zOffset + linked->boxHeight)
        {
            obj->prev.standingOn = 0xFF;
            obj->standingOn = 0xFF;
            obj->linkIndex = -1;
            linked = 0;
        }
    }
    drawH = obj->posZ;
    if (linked != 0)
        drawH += linked->zOffset + linked->boxHeight;
    obj->depth = drawH;
}

/* Detaches the field object from its link: unk00 and unk01 become 0xFF, linkIndex becomes -1, and the link
 * bits of the stage word (b3, b7, b9, b10, b11, b15) are cleared. */
void obj_reset_link_fields(struct FieldObj *obj)
{
    obj->touchedIndex = 0xFF;
    obj->standingOn = 0xFF;
    obj->linkIndex = -1;
    ((struct FieldBits24 *)&obj->touch.bytes.b24)->b3 = 0;
    ((struct FieldBits24 *)&obj->touch.bytes.b24)->b7 = 0;
    ((struct FieldBits24 *)&obj->touch.bytes.b24)->b9 = 0;
    ((struct FieldBits24 *)&obj->touch.bytes.b24)->b10 = 0;
    ((struct FieldBits24 *)&obj->touch.bytes.b24)->b11 = 0;
    ((struct FieldBits24 *)&obj->touch.bytes.b24)->b15 = 0;
}

/* Activates the object's sprite entry: its slot in entryTable goes from state 2 back to state 1
   (menu_entry_mark_1). Other states are left alone. */
void obj_entry_activate(struct FieldObj *obj)
{
    menu_entry_mark_1(obj->spriteTable, obj->entry);
}

/* Releases the object's sprite entry: switches its slot in the entry table from state 1 to
 * state 2 (menu_entry_mark_2). */
void obj_entry_release(struct FieldObj *obj)
{
    menu_entry_mark_2(obj->spriteTable, obj->entry);
}

/* Frees the object's menu entry: refreshes it with restorePalette, clears the entry flag (flags20E bit 6)
   and marks the entry slot and sprite key as free. */
void obj_release_entry(struct FieldObj *obj, u8 restorePalette)
{
    menu_entry_refresh(obj->spriteTable, obj->entry, restorePalette);
    ((struct FieldBit6 *)&obj->flags.bytes.b20E)->bit6 = 0;
    obj->entry = 0xFF;
    obj->entrySprite = 0xFFFF;
}

/* Allocates the object's sprite entry from its key and sets the entry flag (flags216 bit 6).
 * The first slot in the object's slot mask gives the palette bank of the entry. */
void obj_alloc_entry(struct FieldObj *obj, u8 mode)
{
    if (obj->entrySprite != 0xFFFF)
    {
        s32 firstSlot = 0;
        s32 mask = obj->sprite->slotMask;

        while (((((u8)(mask >> firstSlot)) ^ 1) & 1) != 0)
            firstSlot++;
        obj->entry =
            sprite_alloc(obj->spriteTable, mode, obj->entrySprite, (u8)(firstSlot + 0x10), 0xFFFF, 0xFFFF);
        set_u8_bits(&obj->flags.bytes.b216, 0x40);
    }
}

/* Sets the object's sprite key and its entry flag (flags20E bit 6), then allocates the sprite entry
 * again using the object's current entry as its mode. */
void obj_request_entry(struct FieldObj *obj, u32 spriteKey)
{
    obj->entrySprite = spriteKey;
    ((struct FieldBit6 *)&obj->flags.bytes.b20E)->bit6 = 1;
    obj_alloc_entry(obj, obj->entry);
}

/* Angle (0..0xFFFF) from the object's position to its saved target point (fields 0x34/0x38),
   or -1 when it is already there. */
u32 obj_angle_to_saved_pos(struct FieldObj *obj)
{
    if (obj->posY == obj->prev.posY && obj->posX == obj->prev.posX)
        return -1;
    return (u16)arc_tan2((s16)(obj->prev.posY - obj->posY), (s16)(obj->posX - obj->prev.posX));
}

/* Clears an object's move state: no move counter (-1), bit 5 of flags213 cleared, the two
   pending-move words (unk24C, unk250) set to -1 (none), and the current speed (moveSpeed) set back to savedMoveSpeed. */
void obj_reset_move_state(struct FieldObj *obj)
{
    obj->jumpFrame = -1;
    ((struct FieldBit5 *)&obj->flags.bytes.b213)->bit5 = 0;
    {
        s32 *p24C = &obj->jumpStartZ;
        s32 *p250 = &obj->jumpStartOffset;

        *p250 = -1;
        *p24C = -1;
    }
    obj->moveSpeed = obj->savedMoveSpeed;
}

/* Sets an object's speed: the current speed (moveSpeed) and the target speed (unk260) become `speed`,
   unk262/264/266 take the other three values, and the motion counters reset (-1 means none pending). */
void obj_set_motion_params(struct FieldObj *obj, u16 speed, u32 unk262, u32 unk264, u32 unk266)
{
    obj->moveSpeed = speed;
    obj->walkSpeed = speed;
    obj->airSpeed = unk262;
    obj->defaultJumpSpeed = unk264;
    obj->defaultGravity = unk266;
    obj->jumpSpeed = 0;
    obj->jumpFrame = -1;
    obj->jumpStartZ = -1;
    obj->jumpStartOffset = -1;
}

/* Sets the object's position to (x, y, z), or moves it by (x, y, z) plus its pending z step when addOffset is
   set. With copyPos, the new position is also saved as the tween base, and an object with an owner runs its
   data's tail callback so the sub-object follows. */
void obj_set_or_add_pos(struct FieldObj *obj, s32 x, s32 y, s32 z, u32 copyPos, u32 addOffset)
{
    if (addOffset == 0)
    {
        obj->posX = x;
        obj->posY = y;
        obj->zOffset = z;
    }
    else
    {
        obj->posX += x;
        obj->posY += y;
        obj->zOffset += obj->posZ + z;
    }
    obj->posZ = 0;
    if (copyPos != 0)
    {
        struct FieldTail *tail;

        obj->prev.posX = obj->posX;
        obj->prev.posY = obj->posY;
        obj->prev.posZ = 0;
        obj->prev.zOffset = obj->zOffset;
        if (obj->map != 0)
        {
            tail = (struct FieldTail *)((u8 *)((struct FieldData *)obj->klass) + 0x78);
            tail->callback((u8 *)obj + tail->off, 1);
        }
    }
    set_u8_bits(&obj->flags.bytes.b217, 1);
}

/* Syncs the object's sub-sprite when it has an entry (unk222 not 0xFF): sets flags20F |= 2,
 * queues the sub-sprite's update with that flag byte, copies the entry's mode into the sub's
 * unk12 bits, and reallocates the sprite entry when the object's entry key is set (flags20E bit 6). */
void obj_sync_sprite_link(struct FieldObj *obj)
{
    u32 mode;

    if (obj->spriteKindIndex != 0xFF)
    {
        set_u8_bits(&obj->flags.bytes.b20F, 2);
        mode = (((u32)obj->sprite->flags.byte) << 29) >> 30;
        obj_queue_update(obj->sprite);
        ((struct FieldBits12 *)&obj->sprite->flags.byte)->mid2 = mode;
        if (((struct FieldBit6 *)&obj->flags.bytes.b20E)->bit6 != 0)
            obj_alloc_entry(obj, 0xFF);
    }
}

/* Points the object's data at the base class table (gObjBaseClass), then frees the object when flags bit 0
 * is set. */
void obj_set_base_table(struct FieldObj *obj, u32 flags)
{
    obj->klass = (struct FieldObjClass *)(struct FieldData *)gObjBaseClass;
    if (flags & 1)
        heap_free_b(obj);
}

struct FieldHalf358
{
    u16 lo4 : 4;
    u16 mid8 : 8;
    u16 hi4 : 4;
};

struct FieldBits352
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 hi : 2;
};

extern const u8 gObjDefaultClass[];

/*
 * Constructor of the default field object class: builds the base object (obj_init, which loads
 * object definition `def` when it isn't -1), switches the class table to gObjDefaultClass and
 * resets the class's own fields: the 7-bit values at 0x33C/0x33D to 0x7F, 0x33E to 0xFF, the
 * sprite flags in 0x352 and the attr sprite (none yet).
 */
struct FieldObj *obj_init_defaults(struct FieldObj *obj, s32 def, u32 index)
{
    obj_init(obj, def, index);
    obj->klass = (struct FieldObjClass *)(struct FieldData *)gObjDefaultClass;
    obj->u.bro.counter = 0;
    ((struct FieldBit7 *)&obj->u.bro.contact.byte)->low = 0x7F;
    ((struct FieldBit7 *)&obj->u.bro.prevContact.byte)->low = 0x7F;
    obj->u.bro.blockIndex = 0xFF;
    obj->u.bro.zoneWidth = 0xE;
    obj->u.bro.zoneHeight = 7;
    obj->u.bro.contactKind = 0;
    ((struct FieldBit6 *)&obj->u.bro.touch.bytes.b351)->bit6 = 0;
    ((struct FieldBit3 *)&obj->u.bro.flags.bytes.b358)->bit3 = 0;
    ((struct FieldHalf358 *)&obj->u.bro.flags.bytes.b358)->mid8 = 0;
    ((struct FieldBit4 *)&obj->u.bro.flags.bytes.b359)->bit4 = 0;
    ((struct FieldBits352 *)&obj->u.bro.touch.bytes.b352)->b0 = 0;
    ((struct FieldBits352 *)&obj->u.bro.touch.bytes.b352)->b1 = 0;
    ((struct FieldBits352 *)&obj->u.bro.touch.bytes.b352)->b2 = 0;
    ((struct FieldBits352 *)&obj->u.bro.touch.bytes.b352)->b3 = 0;
    ((struct FieldBits352 *)&obj->u.bro.touch.bytes.b352)->b4 = 0;
    ((struct FieldBits352 *)&obj->u.bro.touch.bytes.b352)->b5 = 0;
    set_u8_bits(&obj->flags.bytes.b211, 1);
    obj->flags.bits.unk210_7 = 1;
    set_u8_bits(&obj->u.bro.touch.bytes.b353, 8);
    obj->u.bro.attached = NULL;
    return obj;
}

extern u8 *gSelectStateCodePtrTable[];

/* Picks the object's state code (unk344) for `mode`. The base code comes from its character's
   table (gSelectStateCodePtrTable[unk54], 0 or 1) at its action. For actions 0-4 and 0xD,
   modes 0-4 override it for one character or the other (flags213 bit 5 picks between pairs);
   in mode 2 character 0 also turns 7 into 0xC and 9 into 0xE. Last, codes 7 and 0xC become
   their variants 8 and 0xD when last frame's code (unk345) was that variant, unk343 is set, or
   unk2C is 6 or 7. */
void obj_select_state_code(struct FieldObj *obj, u32 mode)
{
    s32 code = *(s8 *)(gSelectStateCodePtrTable[obj->index] + ((s16)obj->action));

    if ((u16)((s16)obj->action) <= 4 || ((s16)obj->action) == 0xD)
    {
        switch (mode)
        {
        case 0:
            if (code == 1 && (obj->flags.bytes.b213 & 0x20) == 0)
                code = 0;
            break;
        case 1:
            if (obj->index == 0)
                code = 0x17;
            break;
        case 2:
            if (obj->index == 0)
            {
                if (code == 1 && (obj->flags.bytes.b213 & 0x20) != 0)
                    code = 0xF;
                else
                    code = 0xB;
            }
            break;
        case 3:
            if (obj->index == 1)
                code = 0x10;
            break;
        case 4:
            if (obj->index == 1)
                code = 0x12;
            break;
        case 5:
        case 6:
        default:
            break;
        }
    }
    if (obj->index == 0 && mode == 2)
    {
        if (code == 7)
            code = 0xC;
        else if (code == 9)
            code = 0xE;
    }
    if (code == 7)
    {
        if (obj->u.bro.prevPose == 8 || obj->u.bro.prevUnk342 != -1 || obj->prev.action == 6 ||
            obj->prev.action == 7)
            code = 8;
    }
    else if (code == 0xC)
    {
        if (obj->u.bro.prevPose == 0xD || obj->u.bro.prevUnk342 != -1 || obj->prev.action == 6 ||
            obj->prev.action == 7)
            code = 0xD;
    }
    obj->u.bro.pose = code;
}

struct FieldSpr16
{
    u8 filler0[0x16];
    u8 unk16;
    u8 unk17;
};

struct FieldByte7
{
    u8 low : 7;
    u8 b7 : 1;
} __attribute__((packed));

struct FieldByte6
{
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 high1 : 1;
} __attribute__((packed));

struct FieldHalf350
{
    u16 lo7 : 7;
    u16 mid4 : 4;
    u16 hi5 : 5;
};

struct FieldBits34
{
    u8 low3 : 3;
    u8 mid2 : 2;
    u8 high3 : 3;
};

static inline void store_low7(u8 *p, u32 v)
{
    ((struct FieldBit7 *)p)->low = v;
}

static inline void merge_hi(u8 *p, u32 v)
{
    *p = (*p & 0x7F) | v;
}

static inline void store_bit5(u8 *p, u32 v)
{
    ((struct FieldBit5 *)p)->bit5 = v;
}

static inline void store_mid2(u8 *p, u32 v)
{
    ((struct FieldBits34 *)p)->mid2 = v;
}

static inline void store_mid4(u8 *p, u32 v)
{
    ((struct FieldHalf350 *)p)->mid4 = v;
}

/* Refreshes the object's dirty data, then copies its packed attribute bytes into the mirror fields
   (0x33D-0x364) and the attr sprite's bits (0x368), packing the bitfields as it goes. */
void obj_store_attrs(struct FieldObj *obj)
{
    obj_refresh_dirty(obj);
    store_low7(&obj->u.bro.prevContact.byte, ((u32)obj->u.bro.contact.byte << 25) >> 25);
    store_bit5(&obj->u.bro.touch.bytes.b351, ((u32)obj->u.bro.touch.bytes.b350 << 25) >> 31);
    merge_hi(&obj->u.bro.prevContact.byte, ((u32)obj->u.bro.contact.byte >> 7) << 7);
    obj->u.bro.prevBlockIndex = ((u8)obj->u.bro.blockIndex);
    obj->u.bro.prevContactKind = obj->u.bro.contactKind;
    obj->u.bro.prevUnk342 = ((u8)obj->u.bro.unk342);
    store_mid4(&obj->u.bro.touch.bytes.b350, ((u32)obj->u.bro.touch.bytes.b350 << 28) >> 28);
    store_mid2(&obj->u.bro.touch.bytes.b351, ((u32)obj->u.bro.touch.bytes.b350 << 26) >> 30);
    obj->u.bro.prevPose = ((u8)obj->u.bro.pose);
    obj->u.bro.prevLinkIndex = obj->linkIndex;
    obj->u.bro.prevSpeedX = obj->speedX;
    obj->u.bro.prevSpeedY = obj->speedY;
    ((struct FieldBit7 *)&obj->u.bro.touch.bytes.b353)->b7 =
        ((struct FieldByte6 *)&obj->u.bro.touch.bytes.b353)->bit6;
    ((struct FieldBit7 *)&((struct FieldSpr16 *)obj->u.bro.slot)->unk17)->low =
        ((struct FieldByte7 *)&((struct FieldSpr16 *)obj->u.bro.slot)->unk16)->low;
    merge_hi(&((struct FieldSpr16 *)obj->u.bro.slot)->unk17,
             ((u32)((struct FieldSpr16 *)obj->u.bro.slot)->unk16 >> 7) << 7);
    store_low7(&((struct FieldSpr16 *)obj->u.bro.slot)->unk16, 0);
}

/* Places the object's sprites for a camera at (camX, camY). Objects flagged for simple placement
 * (unk352 bit 6) get their screen position straight from x, y and unk14, and their main sprite is
 * put there in front (depth 0xFFFF), unless they have no sprite yet or are culled; the rest go
 * through obj_update_screen_pos. Then the attr sprite, if shown and set to follow (unk353 bit 0),
 * is moved to the main sprite plus its offsets and takes the main sprite's priority bits. */
void obj_place_sprite(struct FieldObj *obj, u16 camX, u16 camY, void *objs)
{
    u8 culled;
    s32 sx;
    s32 sy;

    if ((obj->u.bro.touch.bytes.b352 & 0x40) != 0)
    {
        if ((obj->flags.bytes.b20F & 2) != 0)
        {
            culled = obj->flags.bytes.b216 & 0x20;
            if (culled == 0)
            {
                obj->screenX = sx = obj->posX / 0x100 - (s16)camX;
                sy = (obj->posY - obj->posZ) / 0x100 - (s16)camY - 3;
                obj->screenY = sy;
                obj->sprite->x = obj->screenX + (s8)obj->spriteOfsX;
                obj->sprite->y = (u16)(obj->screenY - obj->zOffset / 0x100 + ((s8)obj->spriteOfsY + 4));
                obj->sprite->unkE = 0xFFFF;
                obj->screenZ = 0;
            }
        }
    }
    else
    {
        obj_update_screen_pos(obj, (s16)camX, (s16)camY, objs);
    }

    if ((obj->u.bro.attached->flags.byte & 0x20) == 0)
    {
        if ((obj->u.bro.touch.bytes.b353 & 1) != 0)
        {
            obj->u.bro.attached->x = obj->sprite->x + (s8)((u8)obj->u.bro.attachedX);
            obj->u.bro.attached->y = obj->sprite->y + (s8)((u8)obj->u.bro.attachedY);
            obj->u.bro.attached->unkE = obj->sprite->unkE + (s8)((u8)obj->u.bro.attachedDepth);
            ((struct FieldBits1F *)&obj->u.bro.attached->unk1F.byte)->lo =
                (((u32)obj->sprite->unk1F.byte << 30) >> 30);
        }
    }
}

/* Creates the object's sub sprite and its attr sprite. If obj_copy_sprite_attrs saved the attr sprite's
 * state earlier, the sprite is rebuilt from it (animation, frame, flags, timers) and the save is used up;
 * otherwise an empty attr sprite is made. */
void init_pos_obj_refresh_sprite(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table)
{
    obj_create_sub(obj, ids, extras, table);
    if ((obj->u.bro.attachedSave.flags.bytes[0] & 1) != 0)
    {
        obj->u.bro.attached = create_obj_de4(0, obj->u.bro.attachedKind, 1, -1, -1, -1, -1);
        obj_load_record(obj->u.bro.attached, obj->u.bro.attachedSave.anim, -1, NULL, 0);
        obj_load_record(obj->u.bro.attached, obj->u.bro.attachedSave.anim, obj->u.bro.attachedSave.frame,
                        NULL, 0);
        obj_queue_update(obj->u.bro.attached);
        ((struct FieldBit6 *)&obj->u.bro.attached->mirror.byte)->bit6 =
            (((u32)obj->u.bro.attachedSave.flags.bytes[0] << 30) >> 31);
        ((struct FieldBits1F *)&obj->u.bro.attached->unk1F.byte)->lo =
            (((u32)obj->u.bro.attachedSave.flags.bytes[0] << 28) >> 30);
        ((struct FieldBits1F *)&obj->u.bro.attached->unk1F.byte)->hi =
            (((u32)obj->u.bro.attachedSave.flags.bytes[0] << 26) >> 30);
        ((struct FieldBits12 *)&obj->u.bro.attached->flags.byte)->mid2 =
            obj->u.bro.attachedSave.flags.bytes[0] >> 6;
        ((struct FieldBit3 *)&obj->u.bro.attached->flags.byte)->bit3 =
            (((u32)obj->u.bro.attachedSave.flags.bytes[1] << 31) >> 31);
        ((struct FieldBit4 *)&obj->u.bro.attached->flags.byte)->bit4 =
            (((u32)obj->u.bro.attachedSave.flags.bytes[1] << 30) >> 31);
        obj->u.bro.attached->unk2A = obj->u.bro.attachedSave.unk2A;
        obj->u.bro.attached->unk2C = obj->u.bro.attachedSave.unk2C;
        obj->u.bro.attached->unk04 = obj->u.bro.attachedSave.unk04;
        obj->u.bro.attached->scale = obj->u.bro.attachedSave.unk06;
        ((struct FieldBit0 *)&obj->u.bro.attachedSave.flags.bytes[0])->active = 0;
    }
    else
    {
        obj->u.bro.attached = create_obj_de4(0, -1, 1, -1, -1, -1, -1);
    }
}

static inline void set_flags378_b1(u8 *p, u32 v)
{
    ((struct FieldBits378 *)p)->b1 = v;
}

static inline void set_flags379_b0(u8 *p, u32 v)
{
    ((struct FieldBits379 *)p)->b0 = v;
}

/* Saves the object's sprites so init_pos_obj_refresh_sprite can rebuild them later: the main
 * sprite through obj_copy_sub_fields, then (unless the attr sprite's unk12 bit 5 is set) the attr
 * sprite's flag bits, animation, frame and timers, and marks that save valid. */
void obj_copy_sprite_attrs(struct FieldObj *obj)
{
    obj_copy_sub_fields(obj);
    if ((obj->u.bro.attached->flags.byte & 0x20) == 0)
    {
        set_flags378_b1(&obj->u.bro.attachedSave.flags.bytes[0],
                        ((u32)obj->u.bro.attached->mirror.byte << 25) >> 31); // unk11 bit 6
        ((struct FieldBits378 *)&obj->u.bro.attachedSave.flags.bytes[0])->b23 =
            ((u32)obj->u.bro.attached->unk1F.byte << 30) >> 30; // unk1F bits 0-1
        ((struct FieldBits378 *)&obj->u.bro.attachedSave.flags.bytes[0])->b45 =
            ((u32)obj->u.bro.attached->unk1F.byte << 28) >> 30; // unk1F bits 2-3
        ((struct FieldBits378 *)&obj->u.bro.attachedSave.flags.bytes[0])->b67 =
            ((u32)obj->u.bro.attached->flags.byte << 29) >> 30; // unk12 bits 1-2
        set_flags379_b0(&obj->u.bro.attachedSave.flags.bytes[1],
                        ((u32)obj->u.bro.attached->flags.byte << 28) >> 31); // unk12 bit 3
        ((struct FieldBits379 *)&obj->u.bro.attachedSave.flags.bytes[1])->b1 =
            ((u32)obj->u.bro.attached->flags.byte << 27) >> 31; // unk12 bit 4
        obj->u.bro.attachedSave.anim = obj->u.bro.attached->anim;
        obj->u.bro.attachedSave.frame = obj->u.bro.attached->frame;
        obj->u.bro.attachedSave.unk2A = obj->u.bro.attached->unk2A;
        obj->u.bro.attachedSave.unk2C = obj->u.bro.attached->unk2C;
        obj->u.bro.attachedSave.unk04 = obj->u.bro.attached->unk04;
        obj->u.bro.attachedSave.unk06 = obj->u.bro.attached->scale;
        set_u8_bits(&obj->u.bro.attachedSave.flags.bytes[0], 1); // the save is valid
    }
}

/* Picks the animation record for a field object's sub-object: the frame index comes from the
   gFrameAttrTable entry for the object's flags and stage (plus a per-state offset on the walking
   and jumping states), and the record is reloaded only when the index, the direction bit or
   force changes. For actions 0 to 3 the frame is kept as it is unless the flags select an attribute
   entry, and the record is reloaded only when the frame or direction changes. */
void obj_sub_frame_update(struct FieldObj *obj, u8 force)
{
    u8 frameIndex;
    u32 dirBit;
    s32 extraFlag;

    if (((s16)obj->action) >= 0 && ((s16)obj->action) <= 3)
    {
        u32 flags;
        u32 bit7;

        extraFlag = 0;
        flags = obj->flags.bytes.b216;
        if (!(flags & 0xC))
        {
            frameIndex = obj->sprite->anim;
            dirBit = 0;
        }
        else
        {
            u8 attr = gFrameAttrTable[(((flags << 28) >> 30) << 4) + (((flags << 27) >> 31) << 3) +
                                      (((u32)obj->touch.bytes.b24 << 29) >> 29)];
            frameIndex = attr & 0x7F;
            dirBit = attr >> 7;
            bit7 = 0x80;
            bit7 &= flags;
            if (bit7 &&
                (((struct FieldBit3 *)&obj->flags.bytes.b214)->low3 == 2 ||
                 ((struct FieldBit3 *)&obj->flags.bytes.b214)->low3 == 3) &&
                (((s16)obj->action) == 2 || ((s16)obj->action) == 3))
                frameIndex += (((s16)obj->action) - 1) * 5;
        }
        if (((s16)obj->action) == 1 && obj->prev.action == 0 &&
            (((struct FieldBit3 *)&obj->flags.bytes.b214)->low3 == 2 ||
             ((struct FieldBit3 *)&obj->flags.bytes.b214)->low3 == 3))
            extraFlag = 1;
        if (obj->sprite->anim != frameIndex || (((u32)obj->sprite->mirror.byte << 25) >> 31) != dirBit ||
            force != 0)
        {
            obj_load_record(obj->sprite, frameIndex, extraFlag, NULL, 0);
            ((struct FieldBit6 *)&obj->sprite->mirror.byte)->bit6 = dirBit;
        }
    }
    else
    {
        u8 attr = gFrameAttrTable[((((u32)obj->flags.bytes.b216 << 28) >> 30) << 4) +
                                  ((((u32)obj->flags.bytes.b216 << 27) >> 31) << 3) +
                                  (((u32)obj->touch.bytes.b24 << 29) >> 29)];
        frameIndex = attr & 0x7F;
        dirBit = attr >> 7;
        if (obj->u.bro.touch.bytes.b352 & 0x80)
        {
            switch (((s16)obj->action))
            {
            case 6:
            case 8:
                frameIndex += 10;
                break;
            case 7:
            case 9:
                frameIndex += 5;
                break;
            case 11:
            case 12:
                frameIndex += 5;
                break;
            case 20:
                frameIndex += 20;
                break;
            case 25:
            case 26:
                frameIndex += 15;
                break;
            case 33:
            case 34:
            case 35:
            case 36:
            case 39:
            case 40:
            case 41:
            case 42:
            case 43:
            case 44:
                frameIndex += 15;
                break;
            case 63:
            case 133:
            case 141:
            case 149:
            case 157:
                frameIndex += 5;
                break;
            case 116:
            case 124:
                frameIndex += 10;
                break;
            case 72:
            case 88:
            case 101:
                if ((obj->flags.bytes.b216 & 0x80) && obj->jumpFrame >= 0)
                {
                    if (obj->speedZ > 0)
                        frameIndex += 5;
                    else if (obj->speedZ < 0)
                        frameIndex += 10;
                }
                break;
            case 115:
                frameIndex += 5;
                break;
            case 161:
                frameIndex += 2;
                break;
            case 172:
            case 173:
                frameIndex += 5;
                break;
            case 165:
            case 166:
                frameIndex += 10;
                break;
            case 167:
                frameIndex += 15;
                break;
            case 169:
                frameIndex += 30;
                break;
            case 171:
                frameIndex += 30;
                break;
            case 174:
                frameIndex += 20;
                break;
            case 176:
                frameIndex += 25;
                break;
            }
        }
        else
        {
            switch (((s16)obj->action))
            {
            case 11:
            case 12:
            case 78:
            case 98:
            case 109:
            case 110:
            case 120:
            case 121:
            case 145:
            case 146:
            case 153:
            case 154:
                frameIndex += 5;
                break;
            case 16:
            case 18:
            case 23:
            case 27:
            case 29:
            case 31:
            case 37:
            case 46:
            case 48:
            case 53:
            case 63:
            case 64:
            case 66:
            case 68:
            case 81:
            case 83:
            case 86:
            case 102:
            case 105:
            case 172:
                frameIndex += 5;
                break;
            case 17:
            case 19:
            case 24:
            case 28:
            case 30:
            case 32:
            case 38:
            case 47:
            case 49:
            case 54:
            case 65:
            case 67:
            case 69:
            case 82:
            case 84:
            case 87:
            case 103:
            case 106:
            case 116:
            case 124:
            case 173:
                frameIndex += 10;
                break;
            case 101:
            case 160:
                if ((obj->flags.bytes.b216 & 0x80) && obj->jumpFrame >= 0)
                {
                    if (obj->speedZ > 0)
                        frameIndex += 5;
                    else if (obj->speedZ < 0)
                        frameIndex += 10;
                }
                break;
            case 20:
            case 25:
            case 26:
                frameIndex += 20;
                break;
            case 161:
                frameIndex += 1;
                break;
            case 162:
                frameIndex += 2;
                break;
            case 163:
                frameIndex += 3;
                break;
            case 165:
            case 166:
                frameIndex += 10;
                break;
            case 167:
                frameIndex += 15;
                break;
            case 175:
                frameIndex += 20;
                break;
            case 33:
            case 34:
            case 35:
            case 36:
            case 39:
            case 40:
            case 41:
            case 42:
            case 43:
            case 44:
            case 176:
                frameIndex += 25;
                break;
            }
        }
        if (obj->sprite->anim != frameIndex || (((u32)obj->sprite->mirror.byte << 25) >> 31) != dirBit ||
            force != 0)
        {
            obj_load_record(obj->sprite, frameIndex, 0, NULL, 0);
            ((struct FieldBit6 *)&obj->sprite->mirror.byte)->bit6 = dirBit;
        }
    }
}

// FieldObj.action: what the unit is doing; picks its animation.
enum UnitState
{
    UNIT_STATE_STAND = 0,
    UNIT_STATE_WALK = 1, // velocity unk242/unk244 not zero
    UNIT_STATE_AIR_UP = 2, // in the air (jumpFrame >= 0), unk14 + unk18 >= unk3C + unk40
    UNIT_STATE_AIR_DOWN = 3, // in the air, below that
    UNIT_STATE_4 = 4, // stage 4 (obj_enter_stage4), sprite 0x103B/0x103C/0x1052
    UNIT_STATE_5 = 5, // obj_enter_stage4_slot
    UNIT_STATE_A = 0xA, // obj_enter_stage4_aux
};

struct Bit4Byte
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct Lo3Byte
{
    u8 lo3 : 3;
    u8 rest : 5;
};

extern u8 gAuxOffsetTable[];

/* Switches the unit's body sprite to `spriteId` (nothing to do when it already has it): gives back
   the palette slot the old sprite held, flags the default sprites (0x1001, 0x1002, 0x1028) in
   flags216 bit 7, loads the sprite into obj->sub, packs its unk1E/unk1C into pos21E and refreshes
   the animation state. */
void obj_set_id(struct FieldObj *obj, u16 spriteId)
{
    u32 isDefault;

    if (obj->spriteKind != spriteId)
    {
        obj->spriteKind = spriteId;
        if (obj->entry != 0xFF)
        {
            menu_entry_refresh(obj->spriteTable, obj->entry, 0);
            obj->entrySprite = 0xFFFF;
            obj->entry = 0xFF;
        }
        isDefault = (u16)(obj->spriteKind - 0x1001) <= 1 || obj->spriteKind == 0x1028;
        ((struct Flag7Byte *)&obj->flags.bytes.b216)->bit7 = isDefault;
        setup_obj_10bc(obj->sprite, 0, obj->spriteKind, 1, -1, -1, -1, -1);
        obj->spriteExtra = ((obj->sprite->b1E.byte >> 4) + 1) << 12 | obj->sprite->unk1C;
        obj_refresh_anim_state(obj, 1, -1, -1);
    }
}

// Picks the unit's state from its motion: standing or walking on the ground, rising or coming down
// in the air. With switchStage set (and flags2B5's low nibble clear) a unit in the air goes to
// state 4 and stage 5 instead, and one with unk2C == 4 gets its default sprite set and stage 3.
void flags_obj_update_stage(struct FieldObj *obj, u8 switchStage)
{
    u32 spriteId;

    if (!(obj->flags.bytes.b20C & 1))
        return;
    if (obj->flags.bytes.b216 & 0x20)
        return;
    if (obj->jumpFrame >= 0)
    {
        if (switchStage != 0 && (obj->move.bytes.b2B5 & 0xF) == 0)
        {
            obj->action = UNIT_STATE_4;
            if (obj->index == 0)
                spriteId = (obj->u.bro.flags.bytes.b35B & 8) ? 0x103C : 0x103B;
            else
                spriteId = 0x1052;
            obj_set_id(obj, spriteId);
            if (((struct StageBits *)&obj->flags.bytes.b214)->stage != 4)
                ((struct StageBits *)&obj->flags.bytes.b214)->stage = 5;
        }
        else
        {
            if (obj->posZ + obj->zOffset >= obj->prev.posZ + obj->prev.zOffset)
                obj->action = UNIT_STATE_AIR_UP;
            else
                obj->action = UNIT_STATE_AIR_DOWN;
        }
    }
    else
    {
        if (obj->speedX != 0)
            obj->action = UNIT_STATE_WALK;
        else if (obj->speedY != 0)
            obj->action = UNIT_STATE_WALK;
        else
            obj->action = UNIT_STATE_STAND;
    }
    if (switchStage == 0)
        return;
    if (obj->move.bytes.b2B5 & 0xF)
        return;
    if (obj->prev.action != 4)
        return;
    if (((s16)obj->action) == UNIT_STATE_4)
        return;
    if (obj->index == 0)
        spriteId = (obj->u.bro.flags.bytes.b35B & 8) ? 0x1028 : 0x1001;
    else
        spriteId = 0x1002;
    obj_set_id(obj, spriteId);
    ((struct StageBits *)&obj->flags.bytes.b214)->stage = 3;
}

// Puts the bro in stage 4 and state UNIT_STATE_4: on entering it, body sprite 0x103B for Mario
// (variant54 0; 0x103C with flags35B bit 3) or 0x1052 for Luigi; already in it, the animation
// state is refreshed if the sprite's flags12 bit 4 is set. Then starts the motion toward
// (unk264, unk266), sets flags355 and queues sound 0xD7 (set_slot_value).
void obj_enter_stage4(struct FieldObj *obj)
{
    u32 spriteId;

    ((struct StageBits *)&obj->flags.bytes.b214)->stage = 4;
    if (((s16)obj->action) != UNIT_STATE_4)
    {
        if (obj->index == 0)
            spriteId = (obj->u.bro.flags.bytes.b35B & 8) ? 0x103C : 0x103B;
        else
            spriteId = 0x1052;
        obj_set_id(obj, spriteId);
    }
    else
    {
        if (obj->sprite->flags.byte & 0x10)
            obj_refresh_anim_state(obj, 1, -1, -1);
    }
    obj_init_motion(obj, obj->defaultJumpSpeed, obj->defaultGravity, -1);
    obj->u.bro.counter = 1;
    obj->action = UNIT_STATE_4;
    set_slot_value(0xD7, -1);
}

// Called for a unit whose flags35A bit 2 is set. If it is a stage-3 body sprite already (0x103E for
// Mario, 0x1053 for Luigi), it goes to stage 3 with the default sprite for its variant (0x1028 or
// 0x1001 for Mario by flags35B bit 3, 0x1002 for Luigi). Either way the flag is cleared.
void obj_update_stage3_id(struct FieldObj *obj)
{
    u32 spriteId;

    if (obj->index == 0)
    {
        if (obj->spriteKind == 0x103E)
            goto setDefault;
    }
    if (obj->index != 1)
        goto done;
    if (obj->spriteKind != 0x1053)
        goto done;
setDefault:
    ((struct StageBits *)&obj->flags.bytes.b214)->stage = 3;
    if (obj->index == 0)
        spriteId = (obj->u.bro.flags.bytes.b35B & 8) ? 0x1028 : 0x1001;
    else
        spriteId = 0x1002;
    obj_set_id(obj, spriteId);
done:
    ((struct Bit2Byte *)&obj->u.bro.flags.bytes.b35A)->bit2 = 0;
}

// Puts the bro in stage 4 and state 5 (UNIT_STATE_5): body sprite 0x1025 for Mario (variant54 0;
// 0x1029 with flags35B bit 3) or 0x103F for Luigi, sprite mode 1, sound 0x3C (set_slot_value
// queues the song; both branches of `flag` play the same one), then sets flags212 bit 6 and
// clears flags359 bit 4 and flags353 bit 2.
void obj_enter_stage4_slot(struct FieldObj *obj, u8 flag)
{
    u32 spriteId;
    struct Sprite *sub;

    ((struct StageBits *)&obj->flags.bytes.b214)->stage = 4;
    if (obj->index == 0)
        spriteId = (obj->u.bro.flags.bytes.b35B & 8) ? 0x1029 : 0x1025;
    else
        spriteId = 0x103F;
    obj_set_id(obj, spriteId);
    sub = obj->sprite;
    sub->flags.bits.mode = 1;
    if (flag == 0)
        set_slot_value(0x3C, -1);
    else
        set_slot_value(0x3C, -1);
    obj->action = UNIT_STATE_5;
    ((struct Bit6Byte *)&obj->flags.bytes.b212)->bit6 = 1;
    ((struct Bit4Byte *)&obj->u.bro.flags.bytes.b359)->bit4 = 0;
    ((struct Bit2Byte *)&obj->u.bro.touch.bytes.b353)->bit2 = 0;
}

// Puts the bro in stage 4 and state UNIT_STATE_A: body sprite 0x1026 for Mario (variant54 0;
// 0x102A with flags35B bit 3) or 0x1040 for Luigi, and shows the attached sprite (0x1059 / 0x105A,
// offset set 1 when the unit's slot value is 0xB, else 0). Queues the looping sound 0x157 for
// Mario or 0x87 for Luigi (obj_enter_stage3_unlink stops it), clears flags355 and flags359 bit 4.
void obj_enter_stage4_aux(struct FieldObj *obj)
{
    u32 spriteId;
    u32 offsetSet;
    u32 song;
    u8 *variant;
    u32 isLuigi;

    ((struct StageBits *)&obj->flags.bytes.b214)->stage = 4;
    if (obj->index == 0)
        spriteId = (obj->u.bro.flags.bytes.b35B & 8) ? 0x102A : 0x1026;
    else
        spriteId = 0x1040;
    obj_set_id(obj, spriteId);
    offsetSet = 0;
    if (((struct SlotBuf *)((struct FieldSpr16 *)obj->u.bro.slot))->value == 0xB)
        offsetSet = 1;
    obj_setup_aux_sprite(obj, offsetSet);
    variant = &obj->index;
    isLuigi = *variant;
    song = 0x87;
    if (isLuigi == 0)
        song += 0xD0;
    set_slot_value(song, -1);
    obj->action = UNIT_STATE_A;
    obj->u.bro.counter = 0;
    ((struct Bit4Byte *)&obj->u.bro.flags.bytes.b359)->bit4 = 0;
}

/* Moves obj to stage 3: sets the stage bits, unlinks its aux sprite from the sprite list, picks the
   sprite id (0x1028 for a flagged unit with variant 0, 0x1001 for the rest of variant 0, 0x1002
   otherwise), stops the two sounds that belong to its variant and resets its state to UNIT_STATE_STAND. */
void obj_enter_stage3_unlink(struct FieldObj *obj)
{
    u32 spriteId;
    u32 songFirst;
    u32 songSecond;
    u8 *variant;
    u32 v;

    ((struct StageBits *)&obj->flags.bytes.b214)->stage = 3;
    unlink_d54(obj->u.bro.attached);
    if (obj->index == 0)
        spriteId = (obj->u.bro.flags.bytes.b35B & 8) ? 0x1028 : 0x1001;
    else
        spriteId = 0x1002;
    obj_set_id(obj, spriteId);
    variant = &obj->index;
    v = *variant;
    songFirst = 0x87;
    if (v == 0)
        songFirst += 0xD0;
    sound_stop_song(songFirst);
    if (*variant == 0)
        songSecond = 0x158;
    else
        songSecond = 0x156;
    sound_stop_song(songSecond);
    obj->action = UNIT_STATE_STAND;
}

/* Sets up the unit's attached sprite (aux36C) as the aux sprite for its variant (0x1059 or 0x105A),
 * places it at the unit sprite's position plus the offset for the unit's facing from the offset set
 * offsetSet in gAuxOffsetTable, and starts it in animation mode 0. */
void obj_setup_aux_sprite(struct FieldObj *obj, u32 offsetSet)
{
    u8 *offsets;

    obj->u.bro.attachedKind = obj->index == 0 ? 0x1059 : 0x105A;
    setup_obj_10bc(obj->u.bro.attached, 0, obj->u.bro.attachedKind, 1, -1, -1, -1, -1);
    obj_load_record(obj->u.bro.attached, 0, -1, NULL, 0);
    obj_queue_update(obj->u.bro.attached);
    offsets = gAuxOffsetTable + offsetSet * 24;
    ((struct Bit0Byte *)&obj->u.bro.touch.bytes.b353)->bit0 = 1;
    obj->u.bro.attachedX = offsets[((u32)obj->touch.bytes.b24 << 29 >> 29) * 3];
    obj->u.bro.attachedY = offsets[((u32)obj->touch.bytes.b24 << 29 >> 29) * 3 + 1];
    obj->u.bro.attachedDepth = offsets[((u32)obj->touch.bytes.b24 << 29 >> 29) * 3 + 2];
    obj->u.bro.attached->mirror.bits.flip = 0;
    obj->u.bro.attached->unk1F.bits.prio0 = ((u32)obj->sprite->unk1F.byte << 30) >> 30;
    obj->u.bro.attached->unk1F.bits.prio1 = (obj->sprite->unk1F.byte & 0xC) >> 2;
    obj->u.bro.attached->x = (s8)((u8)obj->u.bro.attachedX) + obj->sprite->x;
    obj->u.bro.attached->y = (s8)((u8)obj->u.bro.attachedY) + obj->sprite->y;
    obj->u.bro.attached->unkE = (s8)((u8)obj->u.bro.attachedDepth) + obj->sprite->unkE;
    obj->u.bro.attached->flags.bits.mode = 0;
}

/* Shows sprite 0x1045 (animation 1) as the unit's attached sprite (aux36C): it takes bits 0-3 of the
 * unit's sprite's flags1F and sits at the unit sprite's position, offset by (0, 0, -4), animation
 * mode 2 (stop at the end). */
void obj_setup_aux_1045(struct FieldObj *obj)
{
    struct Sprite *aux;
    u32 bits01;
    u32 bits23;

    obj->u.bro.attachedKind = 0x1045;
    setup_obj_10bc(obj->u.bro.attached, 0, 0x1045, 1, -1, -1, -1, -1);
    obj_load_record(obj->u.bro.attached, 1, -1, NULL, 0);
    obj_queue_update(obj->u.bro.attached);
    ((struct Bit0Byte *)&obj->u.bro.touch.bytes.b353)->bit0 = 1;
    obj->u.bro.attachedX = 0;
    obj->u.bro.attachedY = 0;
    obj->u.bro.attachedDepth = -4;
    obj->u.bro.attached->mirror.bits.flip = 0;
    aux = obj->u.bro.attached;
    bits01 = ((u32)obj->sprite->unk1F.byte << 30) >> 30;
    aux->unk1F.byte = (aux->unk1F.byte & ~3) | bits01;
    aux = obj->u.bro.attached;
    bits23 = obj->sprite->unk1F.byte & 0xC;
    aux->unk1F.bits.prio1 = bits23 >> 2;
    /* the offsets aren't added here: the sprite starts right on the unit's sprite */
    obj->u.bro.attached->x = obj->sprite->x;
    obj->u.bro.attached->y = obj->sprite->y;
    obj->u.bro.attached->unkE = obj->sprite->unkE;
    obj->u.bro.attached->flags.bits.mode = 2;
}

/* Shows sprite 0x1054 as the unit's attached sprite (aux36C): it takes bits 0-3 of the unit's sprite's
 * flags1F and sits at the unit sprite's position, offset by (0, -16, -4). */
void obj_setup_aux_1054(struct FieldObj *obj)
{
    struct Sprite *aux;
    u32 bits01;
    u32 bits23;
    u32 flags;

    obj->u.bro.attachedKind = 0x1054;
    setup_obj_10bc(obj->u.bro.attached, 0, 0x1054, 1, -1, -1, -1, -1);
    obj_load_record(obj->u.bro.attached, 0, -1, NULL, 0);
    obj_queue_update(obj->u.bro.attached);
    ((struct Bit0Byte *)&obj->u.bro.touch.bytes.b353)->bit0 = 1;
    obj->u.bro.attachedX = 0;
    obj->u.bro.attachedY = -16;
    obj->u.bro.attachedDepth = -4;
    obj->u.bro.attached->mirror.bits.flip = 0;
    aux = obj->u.bro.attached;
    bits01 = ((u32)obj->sprite->unk1F.byte << 30) >> 30;
    aux->unk1F.byte = (aux->unk1F.byte & ~3) | bits01;
    aux = obj->u.bro.attached;
    bits23 = obj->sprite->unk1F.byte & 0xC;
    flags = aux->unk1F.byte;
    flags = (flags & ~0xC) | bits23;
    aux->unk1F.byte = flags;
    obj->u.bro.attached->x = (s8)((u8)obj->u.bro.attachedX) + obj->sprite->x;
    obj->u.bro.attached->y = (s8)((u8)obj->u.bro.attachedY) + obj->sprite->y;
    obj->u.bro.attached->unkE = (s8)((u8)obj->u.bro.attachedDepth) + obj->sprite->unkE;
    obj->u.bro.attached->flags.bits.mode = 0;
}

/* Shows sprite 0x8004 as the unit's attached sprite (aux36C): it takes bits 0-3 of the unit's sprite's
 * flags1F and sits at the unit sprite's position, offset by (0, -32, -4). */
void obj_setup_aux_8004(struct FieldObj *obj)
{
    struct Sprite *aux;
    u32 bits01;
    u32 bits23;
    u32 flags;

    obj->u.bro.attachedKind = 0x8004;
    setup_obj_10bc(obj->u.bro.attached, 0, 0x8004, 1, -1, -1, -1, -1);
    obj_load_record(obj->u.bro.attached, 0, -1, NULL, 0);
    obj_queue_update(obj->u.bro.attached);
    ((struct Bit0Byte *)&obj->u.bro.touch.bytes.b353)->bit0 = 1;
    obj->u.bro.attachedX = 0;
    obj->u.bro.attachedY = -32;
    obj->u.bro.attachedDepth = -4;
    obj->u.bro.attached->mirror.bits.flip = 0;
    aux = obj->u.bro.attached;
    bits01 = ((u32)obj->sprite->unk1F.byte << 30) >> 30;
    aux->unk1F.byte = (aux->unk1F.byte & ~3) | bits01;
    aux = obj->u.bro.attached;
    bits23 = obj->sprite->unk1F.byte & 0xC;
    flags = aux->unk1F.byte;
    flags = (flags & ~0xC) | bits23;
    aux->unk1F.byte = flags;
    obj->u.bro.attached->x = (s8)((u8)obj->u.bro.attachedX) + obj->sprite->x;
    obj->u.bro.attached->y = (s8)((u8)obj->u.bro.attachedY) + obj->sprite->y;
    obj->u.bro.attached->unkE = (s8)((u8)obj->u.bro.attachedDepth) + obj->sprite->unkE;
    obj->u.bro.attached->flags.bits.mode = 0;
}

/* Shows sprite 0x800B (bank 2, animation 2) as the unit's attached sprite (aux36C), unlinked from the
 * body (flags353 bit 0 clear) and with no offset: it takes bits 0-3 of the unit's sprite's flags1F and
 * sits at the unit sprite's position, animation mode 2 (stop at the end). */
void attach_sprite_setup(struct FieldObj *obj)
{
    struct Sprite *aux;
    u32 bits01;
    u32 bits23;

    obj->u.bro.attachedKind = 0x800B;
    setup_obj_10bc(obj->u.bro.attached, 2, 0x800B, 1, -1, -1, -1, -1);
    obj_load_record(obj->u.bro.attached, 2, -1, NULL, 0);
    obj_queue_update(obj->u.bro.attached);
    ((struct Bit0Byte *)&obj->u.bro.touch.bytes.b353)->bit0 = 0;
    obj->u.bro.attachedX = 0;
    obj->u.bro.attachedY = 0;
    obj->u.bro.attachedDepth = 0;
    obj->u.bro.attached->mirror.bits.flip = 0;
    aux = obj->u.bro.attached;
    bits01 = ((u32)obj->sprite->unk1F.byte << 30) >> 30;
    aux->unk1F.bits.prio0 = bits01;
    aux = obj->u.bro.attached;
    bits23 = obj->sprite->unk1F.byte & 0xC;
    aux->unk1F.bits.prio1 = bits23 >> 2;
    obj->u.bro.attached->x = obj->sprite->x;
    obj->u.bro.attached->y = obj->sprite->y;
    obj->u.bro.attached->unkE = obj->sprite->unkE;
    obj->u.bro.attached->flags.bits.mode = 2;
}

/* Mode 0: shows the attached sprite 0x800B (bank 2) with animation `anim`, unlinked from the body
   (flags353 bit 0 clear), copying the body sprite's flags1F bits 0-3 and unkE. Mode 1: copies the
   body sprite's fields back (obj_copy_sub_fields), restores unk356 from id218 and the facing from
   flags24, and sets the unit's own sprite id (0x104B for variant units, else 0x103D or 0x1032 by
   flags35B bit 3). */
void attach_sprite_mode(struct FieldObj *obj, u32 mode, u32 anim)
{
    struct Sprite *aux;
    u32 bits23;
    u32 facing;
    u32 spriteId;

    switch (mode)
    {
    case 0:
        obj->u.bro.attachedKind = 0x800B;
        setup_obj_10bc(obj->u.bro.attached, 2, 0x800B, 1, -1, -1, -1, -1);
        obj_load_record(obj->u.bro.attached, anim, -1, NULL, mode);
        obj_queue_update(obj->u.bro.attached);
        ((struct Bit0Byte *)&obj->u.bro.touch.bytes.b353)->bit0 = 0;
        obj->u.bro.attached->mirror.bits.flip = 0;
        aux = obj->u.bro.attached;
        aux->unk1F.bits.prio0 = ((u32)obj->sprite->unk1F.byte << 30) >> 30;
        aux = obj->u.bro.attached;
        bits23 = obj->sprite->unk1F.byte & 0xC;
        aux->unk1F.bits.prio1 = bits23 >> 2;
        obj->u.bro.attached->unkE = obj->sprite->unkE;
        break;
    case 1:
    {
        obj_copy_sub_fields(obj);
        obj->u.bro.savedSpriteKind = obj->spriteKind;
        facing = ((u32)obj->touch.bytes.b24 << 29) >> 29;
        ((struct Lo3Byte *)&obj->u.bro.flags.bytes.b358)->lo3 = facing;
        if (obj->index == 0)
            spriteId = (obj->u.bro.flags.bytes.b35B & 8) ? 0x103D : 0x1032;
        else
            spriteId = 0x104B;
        obj_set_id(obj, spriteId);
    }
    break;
    }
}

/* Sets the unit's current slot value. The first change from the old value saves it in prev and
   takes the pending count from pair[] for the side the unit is on; the new value then clears that pair entry. */
void obj_set_slot_value(struct FieldObj *unit, u32 value)
{
    struct SlotBuf **slots = (struct SlotBuf **)(struct FieldSpr16 **)&unit->u.bro.slot;
    u8 old = (*slots)->value;
    if (old != value)
    {
        if ((*slots)->unk13 == -1)
        {
            (*slots)->prev = old;
            (*slots)->unk13 = (*slots)->pair[(unit->u.bro.touch.bytes.b352 >> 7) ^ 1];
        }
        (*slots)->value = value;
        (*slots)->pair[(unit->u.bro.touch.bytes.b352 >> 7) ^ 1] = 0;
    }
}
