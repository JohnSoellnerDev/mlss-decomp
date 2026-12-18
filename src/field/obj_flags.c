/* Field object flag, id and move-parameter setters, sprite entry allocation, link fields and
 * constructor defaults. */

#include "global.h"
#include "struct/sub_bits12.h"
#include "struct/field_obj.h"
#include "struct/flags216_bits.h"
#include "struct/field_sub.h"
#include "struct/bits1_f.h"
#include "struct/stage_bits.h"
#include "struct/bit2_byte.h"
#include "struct/bit6_byte.h"
#include "struct/sprite_obj.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "structs.h"
#include "field/obj_flags.h"
#include "gfx/sprite_parts.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "agb/libagbsyscall.h"

struct MenuTable;
u8 sprite_alloc(struct MenuTable *obj, u8 mode, u16 key, u8 attr, u16 unused4, u16 unused5);

struct LinkBits20F
{
    u8 bit0 : 1;
    u8 linked : 1;
    u8 hi6 : 6;
} __attribute__((packed));

static inline void obj_alloc_entry_inl(struct FieldObj *obj, u8 mode)
{
    if (obj->spriteId != 0xFFFF)
    {
        s32 shift = 0;

        while (((((u8)(obj->sub->mask14 >> shift)) ^ 1) & 1) != 0)
            shift++;
        obj->entry = sprite_alloc(obj->table334, mode, obj->spriteId, (u8)(shift + 0x10), 0xFFFF, 0xFFFF);
        ((struct Flags216Bits *)&obj->flags216)->entry = 1;
    }
}

// Links (linked != 0) or unlinks a FieldObj's sprite. Linking queues the sprite update and marks or
// allocates its menu entry when flags20E bit 6 is set; unlinking unmarks the entry, stores the link
// in unk23D and takes the sprite off the list. Nothing happens if unk222 is 0xFF or the link is unchanged.
void obj_set_sprite_link(struct FieldObj *obj, u32 linked)
{
    if (obj->unk222 == 0xFF)
        return;
    if (((struct LinkBits20F *)&obj->flags20F)->linked == linked)
        return;
    ((struct LinkBits20F *)&obj->flags20F)->linked = linked;
    if (linked != 0)
    {
        u32 mode = ((struct SubBits12 *)&obj->sub->unk12)->mode;

        obj_queue_update((struct ObjNode *)obj->sub);
        ((struct SubBits12 *)&obj->sub->unk12)->mode = mode;
        if (obj->flags20E & 0x40)
        {
            if (obj->entry != 0xFF)
                menu_entry_mark_1(obj->table334, obj->entry);
            else
                obj_alloc_entry_inl(obj, 0xFF);
        }
    }
    else
    {
        if (obj->entry != 0xFF)
            menu_entry_mark_2(obj->table334, obj->entry);
        obj->unk23D = linked;
        unlink_d54((struct ObjNode *)obj->sub);
    }
}

struct FieldData
{
    u8 filler0[0x38];
    s16 unk38;
    u8 filler3A[0x2];
    void (*callback)(u8 *, u32);
    u8 filler40[0x78 - 0x40];
    s16 unk78;
    u8 filler7A[0x2];
    void (*callbackA)(u8 *, u32);
};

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
u32 menu_entry_refresh(struct MenuTable *obj, u8 slotIndex, u8 restorePalette);
struct ObjNode;
struct ObjNode *create_obj_de4(u32 bank, u32 index, u32 withSize, s32 tiles, s32 frames, s32 size, s32 index2);
extern const u8 gObjBaseClass[];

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

/* The object's second sprite, which can follow the main one */
struct FieldAttrEntry
{
    u16 x;
    u16 y;
    u16 unk04;
    u16 unk06;
    u8 filler08[0x6];
    u16 depth;
    u8 filler10;
    u8 unk11;
    u8 unk12;
    u8 filler13[0x1F - 0x13];
    u8 unk1F;
    u8 filler20;
    u8 unk21;
    u8 filler22;
    u8 unk23;
    u8 filler24[0x2A - 0x24];
    u16 unk2A;
    u16 unk2C;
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
    ((struct FieldBit0 *)&obj->flags20C)->active = on;
}

static inline void set_u8_bits(u8 *p, u32 v)
{
    *p |= v;
}

/* Marks the object as changed: sets bit 0x10 of flags20D and bit 0x01 of flags217. */
void obj_mark_dirty(struct FieldObj *obj)
{
    set_u8_bits(&obj->flags20D, 0x10);
    set_u8_bits(&obj->flags217, 1);
}

struct FieldBit4
{
    u8 low : 4;
    u8 bit4 : 1;
    u8 high : 3;
};

struct FieldBits24
{
    u32 low : 3;
    u32 b3 : 4;
    u32 b7 : 2;
    u32 b9 : 1;
    u32 b10 : 1;
    u32 b11 : 4;
    u32 b15 : 2;
    u32 rest : 15;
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
    ((struct FieldBit4 *)&obj->flags20D)->bit4 = 0;
    ((struct FieldBits1F *)&obj->sub->unk1F)->lo = low;
    ((struct FieldBits1F *)&obj->sub->unk1F)->hi = high;
    obj->unk23C = high;
}

/* Sets the object's id to entry tableIdx of its id table. If the id changed, the object's
 * special flag and animation are refreshed, and the object's request bit is set. */
void obj_set_table_id(struct FieldObj *obj, u8 tableIdx)
{
    u16 newId = obj->idTable[tableIdx];
    u16 oldId = obj->id218;

    obj->prevId21C = oldId;
    obj->id218 = newId;
    if (obj->prevId21C != newId)
    {
        obj_update_special_flag(obj);
        obj_refresh_anim_state(obj, 1, -1, -1);
    }
    ((struct FieldBit0 *)&obj->flags215)->active = 1;
}

/* Temporarily switches the object to the id in its id table at idx. The previous id is saved in
 * idPrevState7 so the override can undo it; a changed id refreshes the special flag and the
 * animation. Sets the override bit (state bit 7) that marks the object as overridden. */
void obj_set_table_id_flag7(struct FieldObj *obj, u8 idx)
{
    u16 newId = obj->idTable[idx];
    u16 oldId = obj->id218;

    obj->nextId21A = oldId;
    obj->id218 = newId;
    if (obj->nextId21A != newId)
    {
        obj_update_special_flag(obj);
        obj_refresh_anim_state(obj, 1, -1, -1);
    }
    ((struct FieldBit7 *)&obj->state214)->b7 = 1;
}

/* Turns obj to face direction stage (0-7): the low bits of stage hold the facing, unk02 and unk2A
 * get the angle (stage * 32), unk4C gets the facing again, and the object's data callback runs with 0. */
void obj_set_stage(struct FieldObj *obj, u8 stage)
{
    ((struct FieldBits24 *)&obj->unk24)->low = stage;
    obj->unk02 = stage << 5;
    ((struct FieldBits24 *)&obj->unk4C)->low = ((struct FieldLow3 *)&obj->unk24)->low3;
    obj->unk2A = obj->unk02;
    obj->data->callback((u8 *)obj + obj->data->unk38, 0);
}

/* Sets an object's mode and copies it to the object's main sprite (sub->unk20). */
void flags_obj_set_mode(obj, mode)
    struct FieldObj *obj;
    u8 mode;
{
    obj->unk239 = mode;
    obj->sub->unk20 = mode;
}

/* Reloads the object's main sprite attributes from its current record group (sub->unk21),
 * so they follow any change to the group. */
void obj_refresh_sub_attr(struct FieldObj *obj)
{
    obj_load_record((struct RecObj *)obj->sub, obj->sub->unk21, 0, (void (*)(void *, s32))0, 0);
}

/* Sets the object's current move speed (unk23E, 8.8 px a frame). The target speed (unk260) is not touched. */
void set_half_23e(struct FieldObj *obj, s16 speed)
{
    obj->unk23E = speed;
}

/* Sets the rotation tween's mode (flags2B6 bits 4-5, axis E) to 0. */
void obj_clear_flags_2b6_30(struct FieldObj *obj)
{
    ((struct FlagPairs *)&obj->flags2B6)->b45 = 0;
}

/* Clears the 2-bit field at bits 2-3 (mask 0x0C) of the object's flags2B6 byte. */
void obj_clear_flags_2b6_0c(struct FieldObj *obj)
{
    ((struct FlagPairs *)&obj->flags2B6)->b23 = 0;
}

/* Clears the post-scale X tween mode (flags2B6 bits 0-1), leaving the other tween modes alone. */
void obj_clear_flags_2b6_03(struct FieldObj *obj)
{
    ((struct FlagPairs *)&obj->flags2B6)->b01 = 0;
}

/* Clears bits 6-7 of obj's flags2B5 (the bits obj_flags_2b5_c0_set tests), leaving the other bits alone. */
void obj_clear_flags_2b5_c0(struct FieldObj *obj)
{
    obj->moveFlags2B5 &= 0x3F;
}

/* Clears the scale tween mode of axis A (flags2B5 bits 4-5), leaving the other flags alone. */
void obj_clear_flags_2b5_30(struct FieldObj *obj)
{
    ((struct FlagPairs *)&obj->moveFlags2B5)->b45 = 0;
}

/* Returns 1 if the rotation tween's mode (flags2B6 bits 4-5) is nonzero, 0 otherwise. */
u8 obj_flags_2b6_30_set(struct FieldObj *obj)
{
    u32 v = obj->flags2B6 & 0x30;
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
    u32 modeBits = obj->flags2B6 & 0xC;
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
    u32 mode = obj->flags2B6 & 0x3;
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
    u32 bits = obj->moveFlags2B5 & 0xC0;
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
    u32 mode = obj->moveFlags2B5 & 0x30;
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
    obj->axisEBase = obj->sub->rotation;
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
    ((struct FlagPairs *)&obj->flags2B6)->b45 = mode & 3;
    return 1;
}

/* Returns bit 3 of flags2B5 (0 or 1). What the bit means is not known yet. */
u32 flag_2b5_bit3(struct FieldObj *obj)
{
    return (obj->moveFlags2B5 >> 3) & 1;
}

/* Starts a move to `value`: mode 0 goes through obj_init_motion, other modes through
   motion_obj_set_move_target. The speed (unk23E) is kept across the call, and flags2B5 bit 3 is set. */
void obj_set_move(struct FieldObj *obj, u32 mode, u32 value)
{
    s32 speed = obj->unk23E;

    if (mode == 0)
        obj_init_motion(obj, value, -1, -1);
    else
        motion_obj_set_move_target(obj, value, -1, -1);
    obj->unk23E = speed;
    ((struct FieldBit3 *)&obj->moveFlags2B5)->bit3 = 1;
}

/* Sets the object's limit to limit; the previous limit is kept in unk268. */
void obj_set_limit(struct FieldObj *obj, s32 limit)
{
    obj->pending268 = obj->unk266;
    obj->unk266 = limit;
}

/* Returns 1 if any of flags2B5 bits 0-2 are set, 0 otherwise. */
u8 obj_flags_2b5_07_set(struct FieldObj *obj)
{
    u32 bits = obj->moveFlags2B5 & 0x7;
    s32 anySet = (u8)bits;

    while (bits != 0)
    {
        anySet = 1;
        break;
    }
    return anySet;
}

extern const u8 gUnk_083A1E72[];
extern const u8 gFrameAttrTable[];
/* Sets the object's motion mode. Copies the sub-object's two motion bits into flags213, stores mode in
   flags212, points moveTable at the matching move list (mode 1 uses the other one), loads the first
   move entry into unk2B4 and re-links the sprite. */
void obj_set_motion_mode(struct FieldObj *obj, u32 mode)
{
    u32 subMode = ((u32)obj->sub->unk12 << 29) >> 30;

    ((struct FieldBits213 *)&obj->flags213)->hi = subMode;
    ((struct FieldBits212 *)&obj->flags212)->mode = mode;
    obj->moveTable = mode == 1 ? (u8 *)(gUnk_083A1E72 + 1) : (u8 *)(gFrameAttrTable + 0x31);
    obj->unk2B4 = *obj->moveTable;
    obj_set_sprite_link(obj, 0);
}

/* Sort comparator for field objects: returns a->unk1C - b->unk1C (their sort depth), or 0
   when the depths are equal or both objects share a bit in their masks at ptr20 (bits 29-30). */
s32 obj_compare_depth(struct FieldObj *a, struct FieldObj *b)
{
    u32 mask;

    if (a->unk1C == b->unk1C)
        goto zero;
    if ((a->flags26 & 0xC) == 0 && (b->flags26 & 0xC) == 0)
        goto diff;
    mask = *a->ptr20;
    if ((((*b->ptr20) & mask) << 1) >> 30)
        goto zero;
diff:
    return a->unk1C - b->unk1C;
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

    tail = (struct FieldTail *)((u8 *)obj->data + 0x78);
    tail->callback((u8 *)obj + tail->off, idx);
    linked = 0;
    if (obj->linkIndex != -1)
    {
        linked = list[obj->linkIndex];
        if (obj->unk14 >= linked->unk14 + linked->unk18 + linked->unk274)
        {
            obj->unk29 = 0xFF;
            obj->unk01 = 0xFF;
            obj->linkIndex = -1;
            linked = 0;
        }
    }
    drawH = obj->unk14;
    if (linked != 0)
        drawH += linked->unk18 + linked->unk274;
    obj->unk1C = drawH;
}

/* Detaches the field object from its link: unk00 and unk01 become 0xFF, linkIndex becomes -1, and the link
 * bits of the stage word (b3, b7, b9, b10, b11, b15) are cleared. */
void obj_reset_link_fields(struct FieldObj *obj)
{
    obj->unk00 = 0xFF;
    obj->unk01 = 0xFF;
    obj->linkIndex = -1;
    ((struct FieldBits24 *)&obj->unk24)->b3 = 0;
    ((struct FieldBits24 *)&obj->unk24)->b7 = 0;
    ((struct FieldBits24 *)&obj->unk24)->b9 = 0;
    ((struct FieldBits24 *)&obj->unk24)->b10 = 0;
    ((struct FieldBits24 *)&obj->unk24)->b11 = 0;
    ((struct FieldBits24 *)&obj->unk24)->b15 = 0;
}

/* Activates the object's sprite entry: its slot in entryTable goes from state 2 back to state 1
   (menu_entry_mark_1). Other states are left alone. */
void obj_entry_activate(struct FieldObj *obj)
{
    menu_entry_mark_1(obj->table334, obj->entry);
}

/* Releases the object's sprite entry: switches its slot in the entry table from state 1 to
 * state 2 (menu_entry_mark_2). */
void obj_entry_release(struct FieldObj *obj)
{
    menu_entry_mark_2(obj->table334, obj->entry);
}

/* Frees the object's menu entry: refreshes it with restorePalette, clears the entry flag (flags20E bit 6)
   and marks the entry slot and sprite key as free. */
void obj_release_entry(struct FieldObj *obj, u8 restorePalette)
{
    menu_entry_refresh(obj->table334, obj->entry, restorePalette);
    ((struct FieldBit6 *)&obj->flags20E)->bit6 = 0;
    obj->entry = 0xFF;
    obj->spriteId = 0xFFFF;
}

/* Allocates the object's sprite entry from its key and sets the entry flag (flags216 bit 6).
 * The first slot in the object's slot mask gives the palette bank of the entry. */
void obj_alloc_entry(struct FieldObj *obj, u8 mode)
{
    if (obj->spriteId != 0xFFFF)
    {
        s32 firstSlot = 0;
        s32 mask = obj->sub->mask14;

        while (((((u8)(mask >> firstSlot)) ^ 1) & 1) != 0)
            firstSlot++;
        obj->entry = sprite_alloc(obj->table334, mode, obj->spriteId, (u8)(firstSlot + 0x10), 0xFFFF, 0xFFFF);
        set_u8_bits(&obj->flags216, 0x40);
    }
}

/* Sets the object's sprite key and its entry flag (flags20E bit 6), then allocates the sprite entry
 * again using the object's current entry as its mode. */
void obj_request_entry(struct FieldObj *obj, u32 spriteKey)
{
    obj->spriteId = spriteKey;
    ((struct FieldBit6 *)&obj->flags20E)->bit6 = 1;
    obj_alloc_entry(obj, obj->entry);
}

/* Angle (0..0xFFFF) from the object's position to its saved target point (fields 0x34/0x38),
   or -1 when it is already there. */
u32 obj_angle_to_saved_pos(struct FieldObj *obj)
{
    if (obj->posY == obj->tgtY && obj->posX == obj->tgtX)
        return -1;
    return (u16)arc_tan2((s16)(obj->tgtY - obj->posY), (s16)(obj->posX - obj->tgtX));
}

/* Clears an object's move state: no move counter (-1), bit 5 of flags213 cleared, the two
   pending-move words (unk24C, unk250) set to -1 (none), and the current speed (unk23E) set back to unk240. */
void obj_reset_move_state(struct FieldObj *obj)
{
    obj->counter25C = -1;
    ((struct FieldBit5 *)&obj->flags213)->bit5 = 0;
    {
        s32 *p24C = &obj->jumpStartZ;
        s32 *p250 = &obj->jumpStartHeight;

        *p250 = -1;
        *p24C = -1;
    }
    obj->unk23E = obj->savedMoveSpeed;
}

/* Sets an object's speed: the current speed (unk23E) and the target speed (unk260) become `speed`,
   unk262/264/266 take the other three values, and the motion counters reset (-1 means none pending). */
void obj_set_motion_params(struct FieldObj *obj, u16 speed, u32 unk262, u32 unk264, u32 unk266)
{
    obj->unk23E = speed;
    obj->unk260 = speed;
    obj->jumpMoveSpeed = unk262;
    obj->defaultJumpVelocity = unk264;
    obj->unk266 = unk266;
    obj->jumpVelocity = 0;
    obj->counter25C = -1;
    obj->jumpStartZ = -1;
    obj->jumpStartHeight = -1;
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
        obj->unk18 = z;
    }
    else
    {
        obj->posX += x;
        obj->posY += y;
        obj->unk18 += obj->unk14 + z;
    }
    obj->unk14 = 0;
    if (copyPos != 0)
    {
        struct FieldTail *tail;

        obj->tgtX = obj->posX;
        obj->tgtY = obj->posY;
        obj->unk3C = 0;
        obj->unk40 = obj->unk18;
        if (obj->owner != 0)
        {
            tail = (struct FieldTail *)((u8 *)obj->data + 0x78);
            tail->callback((u8 *)obj + tail->off, 1);
        }
    }
    set_u8_bits(&obj->flags217, 1);
}

/* Syncs the object's sub-sprite when it has an entry (unk222 not 0xFF): sets flags20F |= 2,
 * queues the sub-sprite's update with that flag byte, copies the entry's mode into the sub's
 * unk12 bits, and reallocates the sprite entry when the object's entry key is set (flags20E bit 6). */
void obj_sync_sprite_link(struct FieldObj *obj)
{
    u32 mode;

    if (obj->unk222 != 0xFF)
    {
        set_u8_bits(&obj->flags20F, 2);
        mode = (((u32)obj->sub->unk12) << 29) >> 30;
        obj_queue_update((struct ObjNode *)obj->sub);
        ((struct FieldBits12 *)&obj->sub->unk12)->mid2 = mode;
        if (((struct FieldBit6 *)&obj->flags20E)->bit6 != 0)
            obj_alloc_entry(obj, 0xFF);
    }
}

/* Points the object's data at the base class table (gObjBaseClass), then frees the object when flags bit 0 is set. */
void obj_set_base_table(struct FieldObj *obj, u32 flags)
{
    obj->data = (struct FieldData *)gObjBaseClass;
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
    obj->data = (struct FieldData *)gObjDefaultClass;
    obj->unk355 = 0;
    ((struct FieldBit7 *)&obj->unk33C)->low = 0x7F;
    ((struct FieldBit7 *)&obj->unk33D)->low = 0x7F;
    obj->unk33E = 0xFF;
    obj->unk346 = 0xE;
    obj->unk347 = 7;
    obj->unk340 = 0;
    ((struct FieldBit6 *)&obj->unk351)->bit6 = 0;
    ((struct FieldBit3 *)&obj->unk358)->bit3 = 0;
    ((struct FieldHalf358 *)&obj->unk358)->mid8 = 0;
    ((struct FieldBit4 *)&obj->unk359)->bit4 = 0;
    ((struct FieldBits352 *)&obj->unk352)->b0 = 0;
    ((struct FieldBits352 *)&obj->unk352)->b1 = 0;
    ((struct FieldBits352 *)&obj->unk352)->b2 = 0;
    ((struct FieldBits352 *)&obj->unk352)->b3 = 0;
    ((struct FieldBits352 *)&obj->unk352)->b4 = 0;
    ((struct FieldBits352 *)&obj->unk352)->b5 = 0;
    set_u8_bits(&obj->flags211, 1);
    ((struct FieldBit7 *)&obj->flags210)->b7 = 1;
    set_u8_bits(&obj->unk353, 8);
    obj->attr = NULL;
    return obj;
}

extern u8 *gSelectStateCodePtrTable[];

/* Picks the object's state code (unk344) for `mode`. The base code comes from its character's
   table (gSelectStateCodePtrTable[unk54], 0 or 1) at its action unk04. For actions 0-4 and 0xD,
   modes 0-4 override it for one character or the other (flags213 bit 5 picks between pairs);
   in mode 2 character 0 also turns 7 into 0xC and 9 into 0xE. Last, codes 7 and 0xC become
   their variants 8 and 0xD when last frame's code (unk345) was that variant, unk343 is set, or
   unk2C is 6 or 7. */
void obj_select_state_code(struct FieldObj *obj, u32 mode)
{
    s32 code = *(s8 *)(gSelectStateCodePtrTable[obj->unk54] + obj->unk04);

    if ((u16)obj->unk04 <= 4 || obj->unk04 == 0xD)
    {
        switch (mode)
        {
        case 0:
            if (code == 1 && (obj->flags213 & 0x20) == 0)
                code = 0;
            break;
        case 1:
            if (obj->unk54 == 0)
                code = 0x17;
            break;
        case 2:
            if (obj->unk54 == 0)
            {
                if (code == 1 && (obj->flags213 & 0x20) != 0)
                    code = 0xF;
                else
                    code = 0xB;
            }
            break;
        case 3:
            if (obj->unk54 == 1)
                code = 0x10;
            break;
        case 4:
            if (obj->unk54 == 1)
                code = 0x12;
            break;
        case 5:
        case 6:
        default:
            break;
        }
    }
    if (obj->unk54 == 0 && mode == 2)
    {
        if (code == 7)
            code = 0xC;
        else if (code == 9)
            code = 0xE;
    }
    if (code == 7)
    {
        if (obj->unk345 == 8 || obj->unk343 != -1 || obj->unk2C == 6 || obj->unk2C == 7)
            code = 8;
    }
    else if (code == 0xC)
    {
        if (obj->unk345 == 0xD || obj->unk343 != -1 || obj->unk2C == 6 || obj->unk2C == 7)
            code = 0xD;
    }
    obj->unk344 = code;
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
    store_low7(&obj->unk33D, ((u32)obj->unk33C << 25) >> 25);
    store_bit5(&obj->unk351, ((u32)obj->unk350 << 25) >> 31);
    merge_hi(&obj->unk33D, ((u32)obj->unk33C >> 7) << 7);
    obj->unk33F = obj->unk33E;
    obj->unk341 = obj->unk340;
    obj->unk343 = obj->unk342;
    store_mid4(&obj->unk350, ((u32)obj->unk350 << 28) >> 28);
    store_mid2(&obj->unk351, ((u32)obj->unk350 << 26) >> 30);
    obj->unk345 = obj->unk344;
    obj->unk354 = obj->linkIndex;
    obj->unk362 = obj->unk242;
    obj->unk364 = obj->unk244;
    ((struct FieldBit7 *)&obj->unk353)->b7 = ((struct FieldByte6 *)&obj->unk353)->bit6;
    ((struct FieldBit7 *)&obj->unk368->unk17)->low = ((struct FieldByte7 *)&obj->unk368->unk16)->low;
    merge_hi(&obj->unk368->unk17, ((u32)obj->unk368->unk16 >> 7) << 7);
    store_low7(&obj->unk368->unk16, 0);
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

    if ((obj->unk352 & 0x40) != 0)
    {
        if ((obj->flags20F & 2) != 0)
        {
            culled = obj->flags216 & 0x20;
            if (culled == 0)
            {
                obj->screenX = sx = obj->posX / 0x100 - (s16)camX;
                sy = (obj->posY - obj->unk14) / 0x100 - (s16)camY - 3;
                obj->screenY = sy;
                obj->sub->posX = obj->screenX + (s8)obj->unk23A;
                obj->sub->posY = obj->screenY - obj->unk18 / 0x100 + ((s8)obj->unk23B + 4);
                obj->sub->depth = 0xFFFF;
                obj->unkA = 0;
            }
        }
    }
    else
    {
        obj_update_screen_pos(obj, (s16)camX, (s16)camY, objs);
    }

    if ((obj->attr->unk12 & 0x20) == 0)
    {
        if ((obj->unk353 & 1) != 0)
        {
            obj->attr->x = obj->sub->posX + (s8)obj->attrOfsX;
            obj->attr->y = obj->sub->posY + (s8)obj->attrOfsY;
            obj->attr->depth = obj->sub->depth + (s8)obj->attrOfsDepth;
            ((struct FieldBits1F *)&obj->attr->unk1F)->lo = (((u32)obj->sub->unk1F << 30) >> 30);
        }
    }
}

/* Creates the object's sub sprite and its attr sprite. If obj_copy_sprite_attrs saved the attr sprite's
 * state earlier, the sprite is rebuilt from it (animation, frame, flags, timers) and the save is used up;
 * otherwise an empty attr sprite is made. */
void init_pos_obj_refresh_sprite(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table)
{
    obj_create_sub(obj, ids, extras, table);
    if ((obj->savedAttrFlags & 1) != 0)
    {
        obj->attr = (struct FieldAttrEntry *)create_obj_de4(0, obj->attrSpriteId, 1, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)obj->attr, obj->savedAnim, -1, (void (*)(void *, s32))0, 0);
        obj_load_record((struct RecObj *)obj->attr, obj->savedAnim, obj->savedFrame, (void (*)(void *, s32))0, 0);
        obj_queue_update((struct ObjNode *)obj->attr);
        ((struct FieldBit6 *)&obj->attr->unk11)->bit6 = (((u32)obj->savedAttrFlags << 30) >> 31);
        ((struct FieldBits1F *)&obj->attr->unk1F)->lo = (((u32)obj->savedAttrFlags << 28) >> 30);
        ((struct FieldBits1F *)&obj->attr->unk1F)->hi = (((u32)obj->savedAttrFlags << 26) >> 30);
        ((struct FieldBits12 *)&obj->attr->unk12)->mid2 = obj->savedAttrFlags >> 6;
        ((struct FieldBit3 *)&obj->attr->unk12)->bit3 = (((u32)obj->savedAttrFlags2 << 31) >> 31);
        ((struct FieldBit4 *)&obj->attr->unk12)->bit4 = (((u32)obj->savedAttrFlags2 << 30) >> 31);
        obj->attr->unk2A = obj->savedAttr2A;
        obj->attr->unk2C = obj->savedAttr2C;
        obj->attr->unk04 = obj->savedAttr04;
        obj->attr->unk06 = obj->savedAttr06;
        ((struct FieldBit0 *)&obj->savedAttrFlags)->active = 0;
    }
    else
    {
        obj->attr = (struct FieldAttrEntry *)create_obj_de4(0, -1, 1, -1, -1, -1, -1);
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
    if ((obj->attr->unk12 & 0x20) == 0)
    {
        set_flags378_b1(&obj->savedAttrFlags, ((u32)obj->attr->unk11 << 25) >> 31);                     // unk11 bit 6
        ((struct FieldBits378 *)&obj->savedAttrFlags)->b23 = ((u32)obj->attr->unk1F << 30) >> 30;      // unk1F bits 0-1
        ((struct FieldBits378 *)&obj->savedAttrFlags)->b45 = ((u32)obj->attr->unk1F << 28) >> 30;      // unk1F bits 2-3
        ((struct FieldBits378 *)&obj->savedAttrFlags)->b67 = ((u32)obj->attr->unk12 << 29) >> 30;      // unk12 bits 1-2
        set_flags379_b0(&obj->savedAttrFlags2, ((u32)obj->attr->unk12 << 28) >> 31);                   // unk12 bit 3
        ((struct FieldBits379 *)&obj->savedAttrFlags2)->b1 = ((u32)obj->attr->unk12 << 27) >> 31;      // unk12 bit 4
        obj->savedAnim = obj->attr->unk21;
        obj->savedFrame = obj->attr->unk23;
        obj->savedAttr2A = obj->attr->unk2A;
        obj->savedAttr2C = obj->attr->unk2C;
        obj->savedAttr04 = obj->attr->unk04;
        obj->savedAttr06 = obj->attr->unk06;
        set_u8_bits(&obj->savedAttrFlags, 1); // the save is valid
    }
}

/* Picks the animation record for a field object's sub-object: the frame index comes from the
   gFrameAttrTable entry for the object's flags and stage (plus a per-state offset on the walking
   and jumping states), and the record is reloaded only when the index, the direction bit or
   force changes. For unk04 0 to 3 the frame is kept as it is unless the flags select an attribute
   entry, and the record is reloaded only when the frame or direction changes. */
void obj_sub_frame_update(struct FieldObj *obj, u8 force)
{
    u8 frameIndex;
    u32 dirBit;
    s32 extraFlag;

    if (obj->unk04 >= 0 && obj->unk04 <= 3)
    {
        u32 flags;
        u32 bit7;

        extraFlag = 0;
        flags = obj->flags216;
        if (!(flags & 0xC))
        {
            frameIndex = obj->sub->unk21;
            dirBit = 0;
        }
        else
        {
            u8 attr = gFrameAttrTable[(((flags << 28) >> 30) << 4) + (((flags << 27) >> 31) << 3) + (((u32)obj->unk24 << 29) >> 29)];
            frameIndex = attr & 0x7F;
            dirBit = attr >> 7;
            bit7 = 0x80;
            bit7 &= flags;
            if (bit7
                && (((struct FieldBit3 *)&obj->state214)->low3 == 2 || ((struct FieldBit3 *)&obj->state214)->low3 == 3)
                && (obj->unk04 == 2 || obj->unk04 == 3))
                frameIndex += (obj->unk04 - 1) * 5;
        }
        if (obj->unk04 == 1 && obj->unk2C == 0
            && (((struct FieldBit3 *)&obj->state214)->low3 == 2 || ((struct FieldBit3 *)&obj->state214)->low3 == 3))
            extraFlag = 1;
        if (obj->sub->unk21 != frameIndex || (((u32)obj->sub->unk11 << 25) >> 31) != dirBit || force != 0)
        {
            obj_load_record((struct RecObj *)obj->sub, frameIndex, extraFlag, (void (*)(void *, s32))0, 0);
            ((struct FieldBit6 *)&obj->sub->unk11)->bit6 = dirBit;
        }
    }
    else
    {
        u8 attr = gFrameAttrTable[((((u32)obj->flags216 << 28) >> 30) << 4) + ((((u32)obj->flags216 << 27) >> 31) << 3) + (((u32)obj->unk24 << 29) >> 29)];
        frameIndex = attr & 0x7F;
        dirBit = attr >> 7;
        if (obj->unk352 & 0x80)
        {
            switch (obj->unk04)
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
                if ((obj->flags216 & 0x80) && obj->counter25C >= 0)
                {
                    if (obj->velocityZ > 0)
                        frameIndex += 5;
                    else if (obj->velocityZ < 0)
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
            switch (obj->unk04)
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
                if ((obj->flags216 & 0x80) && obj->counter25C >= 0)
                {
                    if (obj->velocityZ > 0)
                        frameIndex += 5;
                    else if (obj->velocityZ < 0)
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
        if (obj->sub->unk21 != frameIndex || (((u32)obj->sub->unk11 << 25) >> 31) != dirBit || force != 0)
        {
            obj_load_record((struct RecObj *)obj->sub, frameIndex, 0, (void (*)(void *, s32))0, 0);
            ((struct FieldBit6 *)&obj->sub->unk11)->bit6 = dirBit;
        }
    }
}

struct SlotBuf
{
    u8 value;
    u8 prev;
    u8 filler2[0x0E];
    u8 pair[2];
    u8 unk12;
    s8 unk13;
    u8 filler14[2];
    u8 unk16;
};

struct Flag7Byte
{
    u8 lo7 : 7;
    u8 bit7 : 1;
};

// UnitObj.state4: what the unit is doing; picks its animation.
enum UnitState
{
    UNIT_STATE_STAND = 0,
    UNIT_STATE_WALK = 1, // velocity unk242/unk244 not zero
    UNIT_STATE_AIR_UP = 2, // in the air (counter25C >= 0), unk14 + unk18 >= unk3C + unk40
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

struct Mode12Byte
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct UnitObj
{
    s8 unk0;            /* variant54 of the first unit it touched (-1: none), see obj_resolve_entry_contacts */
    u8 unk1;            /* variant54 of the unit it stands on */
    u8 filler2[4 - 2];
    s16 state4;
    s16 unk6;           /* x in pixels (sync_levels_with_list compares it) */
    u8 filler8[0xC - 8];
    s32 x;
    s32 y;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 flags24;
    u8 flags25;
    u8 flags26;         /* bit 1: the layer the unit is on (find_zone_offset) */
    u8 filler27[0x29 - 0x27];
    s8 unk29;
    u8 filler2A[0x2C - 0x2A];
    s16 unk2C;
    u8 filler2E[0x34 - 0x2E];
    s32 unk34;          /* where it is heading (x, y) */
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    u16 unk4C;
    u8 filler4E[0x54 - 0x4E];
    u8 variant54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 filler20F;
    u8 flags210;
    u8 filler211;
    u8 flags212;
    u8 filler213;
    u8 bits214;
    u8 filler215;
    u8 flags216;        /* bit 7: id218 is one of the default sprites (0x1001, 0x1002, 0x1028) */
    u8 flags217;        /* bit 0: sync_levels_with_list changed its sub's layer bits */
    u16 id218;          /* body sprite id, loaded into sub by obj_set_id */
    u8 filler21A[0x21E - 0x21A];
    u16 pos21E;
    u8 filler220[0x238 - 0x220];
    s8 link238;         /* list index of the unit it stands on (-1: none) */
    u8 filler239[0x242 - 0x239];
    s16 unk242;
    s16 unk244;
    u8 filler246[0x258 - 0x246];
    s32 unk258;
    s32 counter25C;
    u8 filler260[0x264 - 0x260];
    s16 unk264;
    s16 unk266;
    u8 filler268[0x26C - 0x268];
    u16 entryKey;       /* 0xFFFF while entry26E is free */
    u8 entry26E;        /* palette slot in entryTable the sprite holds (0xFF: none) */
    u8 filler26F;
    s16 unk270;         /* box: y offset, width, height and depth (8.8) */
    u16 width272;
    u16 unk274;         /* height added to unk14 + unk18 when comparing levels */
    u16 unk276;
    u16 unk278;
    u8 filler27A[2];
    u16 unk27C;
    u8 filler27E[0x282 - 0x27E];
    u8 width282;        /* overlap box width in pixels (sync_levels_with_list) */
    u8 depth283;        /* overlap box depth in pixels */
    u8 filler284[0x290 - 0x284];
    u8 *layer290;       /* the map its tiles are read from (tile_query) */
    struct SpriteObj *sub;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;
    u8 flags2B6;
    u8 filler2B7[0x334 - 0x2B7];
    void *entryTable;
    u8 filler338[0x33C - 0x338];
    u8 unk33C;
    u8 filler33D;
    u8 unk33E;
    u8 filler33F;
    u8 unk340;
    u8 filler341;
    u8 unk342;
    u8 filler343[0x346 - 0x343];
    u8 width346;        /* box size in pixels (positions are 8.8) */
    u8 depth347;
    u8 filler348[0x350 - 0x348];
    u8 flags350;
    u8 flags351;
    u8 flags352;        /* bits 0-5: the state's code from gAttachedSpriteCodePtrTable; bit 7: which of the pair */
    u8 flags353;
    u8 filler354;
    u8 flags355;
    u16 unk356;
    u8 flags358;
    u8 flags359;
    u8 flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct SlotBuf *slots;
    struct SpriteObj *aux36C;
    u16 auxId370;
    s8 auxOfs372;
    s8 auxOfs373;
    s8 auxOfs374;
};
extern u8 gAuxOffsetTable[];

/* Switches the unit's body sprite to `spriteId` (nothing to do when it already has it): gives back
   the palette slot the old sprite held, flags the default sprites (0x1001, 0x1002, 0x1028) in
   flags216 bit 7, loads the sprite into obj->sub, packs its unk1E/unk1C into pos21E and refreshes
   the animation state. */
void obj_set_id(struct UnitObj *obj, u16 spriteId)
{
    u32 isDefault;

    if (obj->id218 != spriteId)
    {
        obj->id218 = spriteId;
        if (obj->entry26E != 0xFF)
        {
            menu_entry_refresh(obj->entryTable, obj->entry26E, 0);
            obj->entryKey = 0xFFFF;
            obj->entry26E = 0xFF;
        }
        isDefault = (u16)(obj->id218 - 0x1001) <= 1 || obj->id218 == 0x1028;
        ((struct Flag7Byte *)&obj->flags216)->bit7 = isDefault;
        setup_obj_10bc((struct ObjNode *)obj->sub, 0, obj->id218, 1, -1, -1, -1, -1);
        obj->pos21E = ((obj->sub->unk1E >> 4) + 1) << 12 | obj->sub->unk1C;
        obj_refresh_anim_state((struct FieldObj *)obj, 1, -1, -1);
    }
}

// Picks the unit's state from its motion: standing or walking on the ground, rising or coming down
// in the air. With switchStage set (and flags2B5's low nibble clear) a unit in the air goes to
// state 4 and stage 5 instead, and one with unk2C == 4 gets its default sprite set and stage 3.
void flags_obj_update_stage(struct UnitObj *obj, u8 switchStage)
{
    u32 spriteId;

    if (!(obj->flags20C & 1))
        return;
    if (obj->flags216 & 0x20)
        return;
    if (obj->counter25C >= 0)
    {
        if (switchStage != 0 && (obj->flags2B5 & 0xF) == 0)
        {
            obj->state4 = UNIT_STATE_4;
            if (obj->variant54 == 0)
                spriteId = (obj->flags35B & 8) ? 0x103C : 0x103B;
            else
                spriteId = 0x1052;
            obj_set_id(obj, spriteId);
            if (((struct StageBits *)&obj->bits214)->stage != 4)
                ((struct StageBits *)&obj->bits214)->stage = 5;
        }
        else
        {
            if (obj->unk14 + obj->unk18 >= obj->unk3C + obj->unk40)
                obj->state4 = UNIT_STATE_AIR_UP;
            else
                obj->state4 = UNIT_STATE_AIR_DOWN;
        }
    }
    else
    {
        if (obj->unk242 != 0)
            obj->state4 = UNIT_STATE_WALK;
        else if (obj->unk244 != 0)
            obj->state4 = UNIT_STATE_WALK;
        else
            obj->state4 = UNIT_STATE_STAND;
    }
    if (switchStage == 0)
        return;
    if (obj->flags2B5 & 0xF)
        return;
    if (obj->unk2C != 4)
        return;
    if (obj->state4 == UNIT_STATE_4)
        return;
    if (obj->variant54 == 0)
        spriteId = (obj->flags35B & 8) ? 0x1028 : 0x1001;
    else
        spriteId = 0x1002;
    obj_set_id(obj, spriteId);
    ((struct StageBits *)&obj->bits214)->stage = 3;
}

// Puts the bro in stage 4 and state UNIT_STATE_4: on entering it, body sprite 0x103B for Mario
// (variant54 0; 0x103C with flags35B bit 3) or 0x1052 for Luigi; already in it, the animation
// state is refreshed if the sprite's flags12 bit 4 is set. Then starts the motion toward
// (unk264, unk266), sets flags355 and queues sound 0xD7 (set_slot_value).
void obj_enter_stage4(struct UnitObj *obj)
{
    u32 spriteId;

    ((struct StageBits *)&obj->bits214)->stage = 4;
    if (obj->state4 != UNIT_STATE_4)
    {
        if (obj->variant54 == 0)
            spriteId = (obj->flags35B & 8) ? 0x103C : 0x103B;
        else
            spriteId = 0x1052;
        obj_set_id(obj, spriteId);
    }
    else
    {
        if (obj->sub->unk12 & 0x10)
            obj_refresh_anim_state((struct FieldObj *)obj, 1, -1, -1);
    }
    obj_init_motion((struct FieldObj *)obj, obj->unk264, obj->unk266, -1);
    obj->flags355 = 1;
    obj->state4 = UNIT_STATE_4;
    set_slot_value(0xD7, -1);
}

// Called for a unit whose flags35A bit 2 is set. If it is a stage-3 body sprite already (0x103E for
// Mario, 0x1053 for Luigi), it goes to stage 3 with the default sprite for its variant (0x1028 or
// 0x1001 for Mario by flags35B bit 3, 0x1002 for Luigi). Either way the flag is cleared.
void obj_update_stage3_id(struct UnitObj *obj)
{
    u32 spriteId;

    if (obj->variant54 == 0)
    {
        if (obj->id218 == 0x103E)
            goto setDefault;
    }
    if (obj->variant54 != 1)
        goto done;
    if (obj->id218 != 0x1053)
        goto done;
setDefault:
    ((struct StageBits *)&obj->bits214)->stage = 3;
    if (obj->variant54 == 0)
        spriteId = (obj->flags35B & 8) ? 0x1028 : 0x1001;
    else
        spriteId = 0x1002;
    obj_set_id(obj, spriteId);
done:
    ((struct Bit2Byte *)&obj->flags35A)->bit2 = 0;
}

// Puts the bro in stage 4 and state 5 (UNIT_STATE_5): body sprite 0x1025 for Mario (variant54 0;
// 0x1029 with flags35B bit 3) or 0x103F for Luigi, sprite mode 1, sound 0x3C (set_slot_value
// queues the song; both branches of `flag` play the same one), then sets flags212 bit 6 and
// clears flags359 bit 4 and flags353 bit 2.
void obj_enter_stage4_slot(struct UnitObj *obj, u8 flag)
{
    u32 spriteId;
    struct SpriteObj *sub;

    ((struct StageBits *)&obj->bits214)->stage = 4;
    if (obj->variant54 == 0)
        spriteId = (obj->flags35B & 8) ? 0x1029 : 0x1025;
    else
        spriteId = 0x103F;
    obj_set_id(obj, spriteId);
    sub = obj->sub;
    ((struct Mode12Byte *)&sub->unk12)->mode = 1;
    if (flag == 0)
        set_slot_value(0x3C, -1);
    else
        set_slot_value(0x3C, -1);
    obj->state4 = UNIT_STATE_5;
    ((struct Bit6Byte *)&obj->flags212)->bit6 = 1;
    ((struct Bit4Byte *)&obj->flags359)->bit4 = 0;
    ((struct Bit2Byte *)&obj->flags353)->bit2 = 0;
}

// Puts the bro in stage 4 and state UNIT_STATE_A: body sprite 0x1026 for Mario (variant54 0;
// 0x102A with flags35B bit 3) or 0x1040 for Luigi, and shows the attached sprite (0x1059 / 0x105A,
// offset set 1 when the unit's slot value is 0xB, else 0). Queues the looping sound 0x157 for
// Mario or 0x87 for Luigi (obj_enter_stage3_unlink stops it), clears flags355 and flags359 bit 4.
void obj_enter_stage4_aux(struct UnitObj *obj)
{
    u32 spriteId;
    u32 offsetSet;
    u32 song;
    u8 *variant;
    u32 isLuigi;

    ((struct StageBits *)&obj->bits214)->stage = 4;
    if (obj->variant54 == 0)
        spriteId = (obj->flags35B & 8) ? 0x102A : 0x1026;
    else
        spriteId = 0x1040;
    obj_set_id(obj, spriteId);
    offsetSet = 0;
    if (obj->slots->value == 0xB)
        offsetSet = 1;
    obj_setup_aux_sprite(obj, offsetSet);
    variant = &obj->variant54;
    isLuigi = *variant;
    song = 0x87;
    if (isLuigi == 0)
        song += 0xD0;
    set_slot_value(song, -1);
    obj->state4 = UNIT_STATE_A;
    obj->flags355 = 0;
    ((struct Bit4Byte *)&obj->flags359)->bit4 = 0;
}

/* Moves obj to stage 3: sets the stage bits, unlinks its aux sprite from the sprite list, picks the
   sprite id (0x1028 for a flagged unit with variant 0, 0x1001 for the rest of variant 0, 0x1002
   otherwise), stops the two sounds that belong to its variant and resets its state to UNIT_STATE_STAND. */
void obj_enter_stage3_unlink(struct UnitObj *obj)
{
    u32 spriteId;
    u32 songFirst;
    u32 songSecond;
    u8 *variant;
    u32 v;

    ((struct StageBits *)&obj->bits214)->stage = 3;
    unlink_d54((struct ObjNode *)obj->aux36C);
    if (obj->variant54 == 0)
        spriteId = (obj->flags35B & 8) ? 0x1028 : 0x1001;
    else
        spriteId = 0x1002;
    obj_set_id(obj, spriteId);
    variant = &obj->variant54;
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
    obj->state4 = UNIT_STATE_STAND;
}

/* Sets up the unit's attached sprite (aux36C) as the aux sprite for its variant (0x1059 or 0x105A),
 * places it at the unit sprite's position plus the offset for the unit's facing from the offset set
 * offsetSet in gAuxOffsetTable, and starts it in animation mode 0. */
void obj_setup_aux_sprite(struct UnitObj *obj, u32 offsetSet)
{
    u8 *offsets;

    obj->auxId370 = obj->variant54 == 0 ? 0x1059 : 0x105A;
    setup_obj_10bc((struct ObjNode *)obj->aux36C, 0, obj->auxId370, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->aux36C, 0, -1, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)obj->aux36C);
    offsets = gAuxOffsetTable + offsetSet * 24;
    ((struct Bit0Byte *)&obj->flags353)->bit0 = 1;
    obj->auxOfs372 = offsets[((u32)obj->flags24 << 29 >> 29) * 3];
    obj->auxOfs373 = offsets[((u32)obj->flags24 << 29 >> 29) * 3 + 1];
    obj->auxOfs374 = offsets[((u32)obj->flags24 << 29 >> 29) * 3 + 2];
    ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
    ((struct Bits1F *)&obj->aux36C->flags1F)->b01 = ((u32)obj->sub->flags1F << 30) >> 30;
    ((struct Bits1F *)&obj->aux36C->flags1F)->b23 = (obj->sub->flags1F & 0xC) >> 2;
    obj->aux36C->x = obj->auxOfs372 + obj->sub->x;
    obj->aux36C->attr1 = obj->auxOfs373 + obj->sub->attr1;
    obj->aux36C->unkE = obj->auxOfs374 + obj->sub->unkE;
    ((struct Mode12Byte *)&obj->aux36C->unk12)->mode = 0;
}

/* Shows sprite 0x1045 (animation 1) as the unit's attached sprite (aux36C): it takes bits 0-3 of the
 * unit's sprite's flags1F and sits at the unit sprite's position, offset by (0, 0, -4), animation
 * mode 2 (stop at the end). */
void obj_setup_aux_1045(struct UnitObj *obj)
{
    struct SpriteObj *aux;
    u32 bits01;
    u32 bits23;

    obj->auxId370 = 0x1045;
    setup_obj_10bc((struct ObjNode *)obj->aux36C, 0, 0x1045, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->aux36C, 1, -1, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)obj->aux36C);
    ((struct Bit0Byte *)&obj->flags353)->bit0 = 1;
    obj->auxOfs372 = 0;
    obj->auxOfs373 = 0;
    obj->auxOfs374 = -4;
    ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
    aux = obj->aux36C;
    bits01 = ((u32)obj->sub->flags1F << 30) >> 30;
    aux->flags1F = (aux->flags1F & ~3) | bits01;
    aux = obj->aux36C;
    bits23 = obj->sub->flags1F & 0xC;
    ((struct Bits1F *)&aux->flags1F)->b23 = bits23 >> 2;
    /* the offsets aren't added here: the sprite starts right on the unit's sprite */
    obj->aux36C->x = obj->sub->x;
    obj->aux36C->attr1 = obj->sub->attr1;
    obj->aux36C->unkE = obj->sub->unkE;
    ((struct Mode12Byte *)&obj->aux36C->unk12)->mode = 2;
}

/* Shows sprite 0x1054 as the unit's attached sprite (aux36C): it takes bits 0-3 of the unit's sprite's
 * flags1F and sits at the unit sprite's position, offset by (0, -16, -4). */
void obj_setup_aux_1054(struct UnitObj *obj)
{
    struct SpriteObj *aux;
    u32 bits01;
    u32 bits23;
    u32 flags;

    obj->auxId370 = 0x1054;
    setup_obj_10bc((struct ObjNode *)obj->aux36C, 0, 0x1054, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->aux36C, 0, -1, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)obj->aux36C);
    ((struct Bit0Byte *)&obj->flags353)->bit0 = 1;
    obj->auxOfs372 = 0;
    obj->auxOfs373 = -16;
    obj->auxOfs374 = -4;
    ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
    aux = obj->aux36C;
    bits01 = ((u32)obj->sub->flags1F << 30) >> 30;
    aux->flags1F = (aux->flags1F & ~3) | bits01;
    aux = obj->aux36C;
    bits23 = obj->sub->flags1F & 0xC;
    flags = aux->flags1F;
    flags = (flags & ~0xC) | bits23;
    aux->flags1F = flags;
    obj->aux36C->x = obj->auxOfs372 + obj->sub->x;
    obj->aux36C->attr1 = obj->auxOfs373 + obj->sub->attr1;
    obj->aux36C->unkE = obj->auxOfs374 + obj->sub->unkE;
    ((struct Mode12Byte *)&obj->aux36C->unk12)->mode = 0;
}

/* Shows sprite 0x8004 as the unit's attached sprite (aux36C): it takes bits 0-3 of the unit's sprite's
 * flags1F and sits at the unit sprite's position, offset by (0, -32, -4). */
void obj_setup_aux_8004(struct UnitObj *obj)
{
    struct SpriteObj *aux;
    u32 bits01;
    u32 bits23;
    u32 flags;

    obj->auxId370 = 0x8004;
    setup_obj_10bc((struct ObjNode *)obj->aux36C, 0, 0x8004, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->aux36C, 0, -1, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)obj->aux36C);
    ((struct Bit0Byte *)&obj->flags353)->bit0 = 1;
    obj->auxOfs372 = 0;
    obj->auxOfs373 = -32;
    obj->auxOfs374 = -4;
    ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
    aux = obj->aux36C;
    bits01 = ((u32)obj->sub->flags1F << 30) >> 30;
    aux->flags1F = (aux->flags1F & ~3) | bits01;
    aux = obj->aux36C;
    bits23 = obj->sub->flags1F & 0xC;
    flags = aux->flags1F;
    flags = (flags & ~0xC) | bits23;
    aux->flags1F = flags;
    obj->aux36C->x = obj->auxOfs372 + obj->sub->x;
    obj->aux36C->attr1 = obj->auxOfs373 + obj->sub->attr1;
    obj->aux36C->unkE = obj->auxOfs374 + obj->sub->unkE;
    ((struct Mode12Byte *)&obj->aux36C->unk12)->mode = 0;
}

/* Shows sprite 0x800B (bank 2, animation 2) as the unit's attached sprite (aux36C), unlinked from the
 * body (flags353 bit 0 clear) and with no offset: it takes bits 0-3 of the unit's sprite's flags1F and
 * sits at the unit sprite's position, animation mode 2 (stop at the end). */
void attach_sprite_setup(struct UnitObj *obj)
{
    struct SpriteObj *aux;
    u32 bits01;
    u32 bits23;

    obj->auxId370 = 0x800B;
    setup_obj_10bc((struct ObjNode *)obj->aux36C, 2, 0x800B, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->aux36C, 2, -1, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)obj->aux36C);
    ((struct Bit0Byte *)&obj->flags353)->bit0 = 0;
    obj->auxOfs372 = 0;
    obj->auxOfs373 = 0;
    obj->auxOfs374 = 0;
    ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
    aux = obj->aux36C;
    bits01 = ((u32)obj->sub->flags1F << 30) >> 30;
    ((struct Bits1F *)&aux->flags1F)->b01 = bits01;
    aux = obj->aux36C;
    bits23 = obj->sub->flags1F & 0xC;
    ((struct Bits1F *)&aux->flags1F)->b23 = bits23 >> 2;
    obj->aux36C->x = obj->sub->x;
    obj->aux36C->attr1 = obj->sub->attr1;
    obj->aux36C->unkE = obj->sub->unkE;
    ((struct Mode12Byte *)&obj->aux36C->unk12)->mode = 2;
}

/* Mode 0: shows the attached sprite 0x800B (bank 2) with animation `anim`, unlinked from the body
   (flags353 bit 0 clear), copying the body sprite's flags1F bits 0-3 and unkE. Mode 1: copies the
   body sprite's fields back (obj_copy_sub_fields), restores unk356 from id218 and the facing from
   flags24, and sets the unit's own sprite id (0x104B for variant units, else 0x103D or 0x1032 by
   flags35B bit 3). */
void attach_sprite_mode(struct UnitObj *obj, u32 mode, u32 anim)
{
    struct SpriteObj *aux;
    u32 bits23;
    u32 facing;
    u32 spriteId;

    switch (mode)
    {
    case 0:
        obj->auxId370 = 0x800B;
        setup_obj_10bc((struct ObjNode *)obj->aux36C, 2, 0x800B, 1, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)obj->aux36C, anim, -1, (void (*)(void *, s32))0, mode);
        obj_queue_update((struct ObjNode *)obj->aux36C);
        ((struct Bit0Byte *)&obj->flags353)->bit0 = 0;
        ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
        aux = obj->aux36C;
        ((struct Bits1F *)&aux->flags1F)->b01 = ((u32)obj->sub->flags1F << 30) >> 30;
        aux = obj->aux36C;
        bits23 = obj->sub->flags1F & 0xC;
        ((struct Bits1F *)&aux->flags1F)->b23 = bits23 >> 2;
        obj->aux36C->unkE = obj->sub->unkE;
        break;
    case 1:
    {
        obj_copy_sub_fields((struct FieldObj *)obj);
        obj->unk356 = obj->id218;
        facing = ((u32)obj->flags24 << 29) >> 29;
        ((struct Lo3Byte *)&obj->flags358)->lo3 = facing;
        if (obj->variant54 == 0)
            spriteId = (obj->flags35B & 8) ? 0x103D : 0x1032;
        else
            spriteId = 0x104B;
        obj_set_id(obj, spriteId);
    }
        break;
    }
}

/* Sets the unit's current slot value. The first change from the old value saves it in prev and
   takes the pending count from pair[] for the side the unit is on; the new value then clears that pair entry. */
void obj_set_slot_value(struct UnitObj *unit, u32 value)
{
    struct SlotBuf **slots = &unit->slots;
    u8 old = (*slots)->value;
    if (old != value)
    {
        if ((*slots)->unk13 == -1)
        {
            (*slots)->prev = old;
            (*slots)->unk13 = (*slots)->pair[(unit->flags352 >> 7) ^ 1];
        }
        (*slots)->value = value;
        (*slots)->pair[(unit->flags352 >> 7) ^ 1] = 0;
    }
}
