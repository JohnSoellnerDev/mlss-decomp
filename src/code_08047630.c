#include "global.h"
#include "ram_routines.h"
#include "struct/obj_class.h"
#include "struct/sub_bits12.h"
#include "struct/field_obj.h"
#include "struct/field_sub.h"
#include "struct/flags216_bits.h"
#include "struct/motion_bits.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/obj_tweens.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "system/link_window.h"

/*
 * Sprite tweens: axis A moves sub->scaleX, B scaleY, C postScaleX, D postScaleY, E rotation
 * (as axisEBase + axisEOffset). Each axis has a 2-bit enum TweenMode, at moveFlags2B5 bits 4-5 (A)
 * and 6-7 (B), flags2B6 bits 0-1 (C), 2-3 (D) and 4-5 (E).
 */
enum TweenMode
{
    TWEEN_STEP = 1,     /* add axisStep every frame until the target */
    TWEEN_TIMED = 2,    /* reach the target after axisSpeed frames */
};

static inline u32 round_to_pixel(u32 v)
{
    return (v + ((v & 0x80) << 1)) & 0xFFFFFF00;
}

extern u16 gUnk_0203FFC4[];
extern const u8 gFrameAttrTable[];
void obj_update_special_flag(struct FieldObj *obj);
void obj_refresh_anim_state(struct FieldObj *obj, u32 a, s32 b, s32 c);

struct ModeBits45
{
    u8 lo4 : 4;
    u8 mode : 2; /* axis A's enum TweenMode */
    u8 hi2 : 2;  /* axis B's enum TweenMode */
};

struct ModeBits23
{
    u8 lo2 : 2;
    u8 mode : 2;
    u8 hi4 : 4;
};

struct ModeBits01
{
    u8 mode : 2;
    u8 hi6 : 6;
};

struct MoveBits
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 hi4 : 4;
};

/* axis lock bits and an 8-bit shape index spanning bytes +0x2B7/+0x2B8 */
struct ObjShape2B7
{
    u8 filler0[0x2B7];
    u8 lock : 3;
    s32 shape : 8;
    u8 hi5 : 5;
} __attribute__((packed));

struct ShapeRef
{
    u8 filler0[0x0C];
    s32 a0C;
    s32 a10;
    s32 a14;
    s32 a18;
};

void motion_obj_step_motion(struct FieldObj *obj);
u32 arc_tan2(s32 x, s32 y);

struct MoveBitsP
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 hi4 : 4;
} __attribute__((packed));

struct ModeBits23P
{
    u8 lo2 : 2;
    u8 mode : 2;
    u8 hi4 : 4;
} __attribute__((packed));

struct ChangeBits
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct Flags11
{
    u8 lo6 : 6;
    u8 bit6 : 1;        /* drawn flipped horizontally */
    u8 hi1 : 1;
};

/* FieldObj.flags216 bits 2-3: how many directions the object's frames face (0: one, 1: four,
   2/3: eight). Bit 4 clear: mirrored directions share frames, so a group has 3 (or 5) frames;
   set: every direction has its own. gFrameAttrTable[bits 2-3][bit 4][direction] gives the
   frame within the group (bits 0-6) and whether it is drawn flipped (bit 7). */
#define FIELD_OBJ_DIRS_MASK 0x0C
#define FIELD_OBJ_DIRS_4 0x04
#define FIELD_OBJ_ALL_DIRS_DRAWN 0x10

struct SlotBits
{
    u8 bit0 : 1;
    u8 has0 : 1;
    u8 has1 : 1;
    u8 flip0 : 1;
    u8 flip1 : 1;
    u8 hi3 : 3;
};

/* 4-bit step index in bits 13-16 of the word at +0x214 */
struct IdxWord214
{
    u8 filler0[0x214];
    u32 lo13 : 13;
    u32 idx : 4;
    u32 hi15 : 15;
};

/* state byte: current state in bits 0-2, previous state in bits 3-5 */
struct StateBits214
{
    u8 cur : 3;
    u8 prev : 3;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

void menu_entry_mark_1(void *table, u32 idx);
void menu_entry_mark_2(void *table, u32 idx);
u32 sprite_alloc(void *ctx, u32 a, u32 b, u32 c, u32 d, u32 e);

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
void obj_set_sprite_link(struct FieldObj *obj, s32 linked)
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
