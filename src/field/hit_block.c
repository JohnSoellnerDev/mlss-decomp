/* Hit blocks: their state-class constructor, drops, hittable sprite swaps and per-frame animation. */

#include "global.h"
#include "struct/vt_slot.h"
#include "struct/mode3.h"
#include "struct/bit0.h"
#include "struct/flags20_c.h"
#include "struct/sprite_flags.h"
#include "struct/word20_c.h"
#include "struct/bits33_c.h"
#include "structs.h"
#include "field/hit_block.h"
#include "field/obj_motion.h"
#include "gfx/sprite_parts.h"
#include "menu/item_use.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "field/obj_flags.h"

struct ObjVtable
{
    u8 filler0[8];
    struct VtSlot slot8;
    struct VtSlot slot10;
    struct VtSlot slot18;
    s16 thisOffset;
    u16 filler22;
    void (*update)(void *);
    struct VtSlot slot28;
    struct VtSlot slot30;
    u8 filler38[8];
    struct VtSlot slot40;
    struct VtSlot slot48;
    struct VtSlot slot50;
    struct VtSlot slot58;
    struct VtSlot slot60;
    struct VtSlot slot68;
    struct VtSlot slot70;
    u8 filler78[0x10];
    struct VtSlot slot88;
};

struct SpriteObj
{
    s16 posX;
    s16 posY;
    u8 filler4[0xA];
    u16 unkE;
    u8 filler10[0x1F - 0x10];
    u8 flags1F;
};

struct MainObj
{
    u8 filler0[0x0C];
    s32 x; /* 8.8 fixed point; the sprite's posX is whole pixels */
    s32 y; /* 8.8 fixed point; the sprite's posY is whole pixels */
    u8 filler14[0x20F - 0x14];
    u8 flags20F; /* bit 1: the sprite follows x and y */
    u8 filler210[0x214 - 0x210];
    u32 unk214_0 : 13;
    u32 unk214_13 : 4;
    u32 unk214_17 : 15;
    u8 filler218[0x23D - 0x218];
    u8 unk23D;
    u8 filler23E[0x294 - 0x23E];
    struct SpriteObj *sprite;
};

struct ObjTimer
{
    u8 filler0[0x23B];
    u8 unk23B;
    u8 filler23C[0x33E - 0x23C];
    u16 unk33E;
    s16 timer340;
};

struct Mid8Bits
{
    u16 b0 : 1;
    u16 mid : 8;
    u16 rest : 7;
};

struct Mid4At6
{
    u16 lo6 : 6;
    u16 mid4 : 4;
    u16 rest : 6;
};

/* animation step counter in bits 1-8 of the halfword at 0x33E */
struct AnimStepP
{
    u16 b0 : 1;
    s16 step : 8;
    u16 rest : 7;
};

/* a sprite's attributes saved in its object (obj_save_sprite_attrs, obj_copy_sub_fields) so a
 * new sprite can take them over; each field names the SpriteObj field it is saved from */
struct ObjShadow298
{
    u8 filler0[0x298];
    u8 active : 1;   /* the fields below hold a saved sprite */
    u8 mirror : 1;   /* 0x11 bit 6 */
    u8 b23 : 2;      /* 0x1F bits 0-1 */
    u8 b45 : 2;      /* 0x1F bits 2-3 */
    u8 b67 : 2;      /* 0x12 bits 1-2 */
    u8 b0 : 1;       /* 0x12 bit 3 */
    u8 b1 : 1;       /* 0x12 bit 4 */
    u8 rest299 : 6;
    u8 filler29A;
    u8 unk29B;       /* 0x21 */
    u8 unk29C;       /* 0x23 */
    u8 filler29D;
    u16 unk29E;      /* 0x2A */
    u16 unk2A0;      /* 0x2C */
    u16 unk2A2;      /* 0x04 */
    u16 unk2A4;      /* 0x06 */
};

/* object flag bits at 0x33C that obj_replace_sprite tests */
#define OBJ_FLAG_HIDDEN      1 /* no pending sprite takes over the old one's attributes */
#define OBJ_FLAG_REPLACE_NOW 4 /* the sprite is replaced at once, no pending sprite */

/* animation level in bits 10-16 of the word at 0x33C (a hit block: how many of its drop it gave) */
struct ObjAnimWord33C
{
    u8 filler0[0x33C];
    u32 lo10 : 10;
    u32 level : 7;
    u32 rest : 15;
};

/* animation frame in bits 6-9 of the halfword at 0x33C (a hit block: what its drop looks like, drop_roll bits 0-3) */
struct ObjAnimHalf33C
{
    u8 filler0[0x33C];
    u16 lo6 : 6;
    u16 frame : 4;
    u16 rest : 6;
};


/* a hit block's repeat hits (obj_apply_anim_code) */
struct ObjTimers340
{
    u8 filler0[0x340];
    s16 timer340; /* hits left */
    s16 timer342; /* frames left for the next hit, -1 before the first one */
    u16 unk344;
};

/* width field of a sprite, raised to the measured size of its graphics */
struct SpriteW28
{
    u8 filler0[0x28];
    u16 width : 9;
    u16 rest : 7;
};

struct ObjInitS
{
    u8 filler0[0x23B];
    u8 unk23B;
    u8 filler23C[0x338 - 0x23C];
    struct ObjVtable *vtable;
    u8 flags;
    u8 filler33D;
    u16 mask;
    s16 timer340;
    u16 timerB342;
    s16 unk344;     /* hit block: its id (BLOCK_HIT_FLAG), -1 for none */
    u32 unk348;     /* hit block: its 6-byte map entry (obj_init_from_entry) */
    u32 unk34C;     /* pending sprite (obj_activate_sprite) */
};

/* the object's pending sprite (ObjInitS.unk34C), built in the background and swapped in later */
#define OBJ_PENDING_SPRITE(obj) (*(struct SpriteObj **)((obj) + 0x34C))

extern u8 *gUnk_03000FC0;
/* the game's flags (test_flag, set_flag) */
#define GAME_FLAGS (gUnk_03000FC0 + 0x38C)
/* game flag set once the map's hit block `id` has been hit */
#define BLOCK_HIT_FLAG(id) ((u16)((id) + 0x1360))
extern const u16 gSpriteSelectAnimTable[];
extern const u8 gObjStateClass[];

/* Constructs an object of class gObjStateClass: the base object (obj_init, loading definition def
 * unless it is -1), then clears its state flags, sets the mask bits 1-8, timer340 to 1 and leaves
 * it without a hit block (unk344 -1) or pending sprite. Returns obj. */
u32 obj_init_state(u8 *obj, u32 def, u32 index)
{
    struct ObjInitS *self;
    u16 mask;

    obj_init((struct FieldObj *)obj, def, index);
    self = (struct ObjInitS *)obj;
    self->vtable = (struct ObjVtable *)gObjStateClass;
    ((struct Bits33C *)&self->flags)->b0 = 1;
    ((struct Bits33C *)&self->flags)->mid3 = 0;
    ((struct Bits33C *)&self->flags)->b1 = 0;
    ((struct Bits33C *)&self->flags)->b2 = 0;
    ((struct Mid4At6 *)&self->flags)->mid4 = 0;
    self->unk23B = 0;
    mask = self->mask;
    self->mask = mask | 0x1FE;
    self->timer340 = 1;
    self->timerB342 = 0xFFFF;
    self->unk344 = -1;
    self->unk348 = 0;
    self->unk34C = 0;
    return (u32)obj;
}

/* Sets up a hit block from its 6-byte map entry: places it at the entry's tile position, sets its
   object flags and, unless its BLOCK_HIT_FLAG is already set, makes it hittable with the animation
   set its kind (entry[0]: 0x20, 0x40 or other) picks. Remembers `blockId` and the entry. */
u32 obj_init_from_entry(u8 *obj, u8 *entry, u16 blockId, u32 a, u32 b)
{
    s32 x;
    s32 y;
    s32 z;
    s32 fine;
    u32 animSet;
    u16 mask;

    obj_init((struct FieldObj *)obj, a, b);
    ((struct ObjInitS *)obj)->vtable = (struct ObjVtable *)gObjStateClass;

    /* tile position * 16 (z: * 8) plus a signed 5-bit offset packed into bytes 3-5 */
    fine = (entry[3] >> 7) | ((entry[4] << 1) & 0x1E);
    x = ((entry[1] << 4) + ((entry[4] & 8) ? fine | -0x20 : fine)) << 8;
    fine = (entry[4] >> 4) | ((entry[5] << 4) & 0x10);
    y = ((entry[2] << 4) + ((entry[5] & 1) ? fine | -0x20 : fine)) << 8;
    fine = entry[5] >> 1;
    z = (((entry[3] & 0x7F) << 3) + ((entry[5] & 0x20) ? fine | -0x20 : fine)) << 8;
    obj_set_or_add_pos((struct FieldObj *)obj, x, y, z, 0, 0);

    ((struct Bits8 *)(obj + 0x20F))->b1 = 1;
    ((struct Bits8 *)(obj + 0x20F))->b2 = 1;
    ((struct Flags20C *)(obj + 0x20C))->mid = 0;
    ((struct Flags20C *)(obj + 0x20C))->b4 = 0;
    ((struct Flags20C *)(obj + 0x20C))->bit5 = 1;
    ((struct Flags20C *)(obj + 0x20C))->bit6 = 1;
    ((struct Flags20C *)(obj + 0x20C))->bit7 = 1;
    ((struct Bits8 *)(obj + 0x20D))->b0 = 0;
    ((struct Bits8 *)(obj + 0x20D))->b1 = 0;
    ((struct Bits8 *)(obj + 0x20D))->b3 = 0;
    ((struct Bits8 *)(obj + 0x20D))->b4 = 1;
    ((struct Bits8 *)(obj + 0x20D))->b5 = 0;
    ((struct Bits8 *)(obj + 0x20D))->b6 = 0;
    ((struct Word20C *)(obj + 0x20C))->mv = 3;
    ((struct Bits8 *)(obj + 0x20E))->b2 = 1;
    ((struct Bits33C *)(obj + 0x20E))->mid3 = 7;
    ((struct Bits8 *)(obj + 0x20E))->b7 = 0;
    obj[0x222] = 0;
    obj[0x223] = 0;
    ((struct Bits8 *)(obj + 0x216))->b1 = 0;
    obj[0x55] = 0;
    *(u32 *)(obj + 0x228) = 0;
    *(u32 *)(obj + 0x22C) = 0;
    ((struct Bits8 *)(obj + 0x20C))->b0 = 1;
    ((struct Bits8 *)(obj + 0x20F))->b0 = 0;
    ((struct Mode3 *)(obj + 0x214))->mode = 1;

    if (test_flag(GAME_FLAGS, 0, BLOCK_HIT_FLAG(blockId)) == 0)
    {
        /* not hit yet: hittable, animation set (gSpriteSelectAnimTable) by kind */
        animSet = entry[0] == 0x20 ? 2 : entry[0] == 0x40;
        ((struct Bits33C *)&((struct ObjInitS *)obj)->flags)->mid3 = animSet;
        ((struct Bits33C *)&((struct ObjInitS *)obj)->flags)->b0 = 1;
    }
    else
    {
        ((struct Bits33C *)&((struct ObjInitS *)obj)->flags)->b0 = 0;
    }
    ((struct Bits33C *)&((struct ObjInitS *)obj)->flags)->b1 = 0;
    ((struct Bits33C *)&((struct ObjInitS *)obj)->flags)->b2 = 1;
    ((struct Mid4At6 *)&((struct ObjInitS *)obj)->flags)->mid4 = 0;
    ((struct ObjInitS *)obj)->unk23B = 0;
    mask = ((struct ObjInitS *)obj)->mask;
    ((struct ObjInitS *)obj)->mask = mask | 0x1FE;
    ((struct ObjInitS *)obj)->timer340 = 1;
    ((struct ObjInitS *)obj)->timerB342 = 0xFFFF;
    ((struct ObjInitS *)obj)->unk344 = blockId;
    ((struct ObjInitS *)obj)->unk348 = (u32)entry;
    ((struct ObjInitS *)obj)->unk34C = 0;
    return (u32)obj;
}

/*
 * Gives the object a new sprite. Normally (flag bit 2 clear) obj_create_sub builds it from
 * the given tables; unless the object is hidden (flag bit 0) a blank pending sprite then
 * takes over the old sprite's attributes and the two are swapped, so the old one stays
 * pending. With flag bit 2 set the sprite is replaced at once by the one its kind (flag
 * bits 3-5, gSpriteSelectAnimTable) selects, with the shadow attributes if there are any.
 */
void obj_replace_sprite(u8 *obj, u32 sprite_ids, u32 anim_ids, u32 codes)
{
    u8 *flags;
    u8 f;
    u8 replace_now;
    struct SpriteObj *swap;
    struct SpriteObj *spr;
    u32 sel;
    u32 anim;
    u32 width;
    u8 *gfx;

    flags = obj + 0x33C;
    replace_now = (f = *flags) & 4;
    if (replace_now == 0)
    {
        obj_create_sub((struct FieldObj *)obj, (const u16 *)sprite_ids, (const u16 *)anim_ids, (void *)codes);
        if (*(u16 *)(obj + 0x218) == 0x8000)
        {
            return;
        }
        OBJ_PENDING_SPRITE(obj) = (struct SpriteObj *)create_obj_de4(0, 0x8000, 0, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)OBJ_PENDING_SPRITE(obj), 3, -1, (void (*)(void *, s32))0, replace_now);
        if (*flags & 1)
        {
            return;
        }
        OBJ_PENDING_SPRITE(obj)->unkE = ((struct MainObj *)obj)->sprite->unkE;
        ((struct SpriteFlags *)OBJ_PENDING_SPRITE(obj))->lo2 = ((struct SpriteFlags *)((struct MainObj *)obj)->sprite)->lo2;
        ((struct SpriteFlags *)OBJ_PENDING_SPRITE(obj))->b23 = ((struct SpriteFlags *)((struct MainObj *)obj)->sprite)->b23;
        ((struct SpriteFlags *)OBJ_PENDING_SPRITE(obj))->b45 = ((struct SpriteFlags *)((struct MainObj *)obj)->sprite)->b45;
        ((struct SpriteFlags *)OBJ_PENDING_SPRITE(obj))->b67 = ((struct SpriteFlags *)((struct MainObj *)obj)->sprite)->b67;
        swap = OBJ_PENDING_SPRITE(obj);
        OBJ_PENDING_SPRITE(obj) = ((struct MainObj *)obj)->sprite;
        ((struct MainObj *)obj)->sprite = swap;
        return;
    }
    if (f & 1)
    {
        sel = gSpriteSelectAnimTable[(((u32)f << 26) >> 29) * 2];
        anim = gSpriteSelectAnimTable[(((u32)f << 26) >> 29) * 2 + 1];
    }
    else
    {
        sel = 0x8000;
        anim = 3;
    }
    spr = (struct SpriteObj *)create_obj_de4(2, sel, 0, -1, -1, -1, -1);
    ((struct Lo4Bits *)(obj + 0x216))->b23 = 0;
    ((struct Bits8 *)(obj + 0x216))->b4 = 0;
    obj_load_record((struct RecObj *)spr, anim, -1, (void (*)(void *, s32))0, 0);
    /* widen the sprite to its graphics' size */
    gfx = *(u8 **)((u8 *)spr + 0x48);
    if (gfx != NULL)
    {
        width = read_varlen_plus1(*(void **)(gfx + 4)) >> 5;
        if ((s32)width > (s32)((struct SpriteW28 *)spr)->width)
        {
            ((struct SpriteW28 *)spr)->width = width;
        }
    }
    if (((struct ObjShadow298 *)obj)->active)
    {
        ((struct SpriteFlags *)spr)->lo2 = ((struct ObjShadow298 *)obj)->b23;
        ((struct SpriteFlags *)spr)->b23 = ((struct ObjShadow298 *)obj)->b45;
    }
    else
    {
        ((struct SpriteFlags *)spr)->b23 = 1;
        ((struct SpriteFlags *)spr)->lo2 = 1;
    }
    ((struct MainObj *)obj)->sprite = spr;
    ((struct ObjShadow298 *)obj)->active = 0;
    obj_load_part_shape((struct ContactObj *)obj);
}

/* Saves a sprite's attributes into the object's shadow (ObjShadow298): those of the pending
 * sprite when there is one (the object neither hidden nor replacing at once), otherwise
 * obj_copy_sub_fields saves the current sprite's. */
void obj_apply_pending_sprite(u8 *obj)
{
    struct ObjShadow298 *saved;
    u8 **pending;

    saved = (struct ObjShadow298 *)obj;
    if ((obj[0x33C] & (OBJ_FLAG_HIDDEN | OBJ_FLAG_REPLACE_NOW)) == 0)
    {
        pending = (u8 **)&OBJ_PENDING_SPRITE(obj);
        if (*pending != NULL)
        {
            saved->mirror = ((u32)(*pending)[0x11] << 25) >> 31;
            saved->b23 = ((u32)(*pending)[0x1F] << 30) >> 30;
            saved->b45 = ((u32)(*pending)[0x1F] << 28) >> 30;
            saved->b67 = ((u32)(*pending)[0x12] << 29) >> 30;
            saved->b0 = ((u32)(*pending)[0x12] << 28) >> 31;
            saved->b1 = ((u32)(*pending)[0x12] << 27) >> 31;
            saved->unk29B = (*pending)[0x21];
            saved->unk29C = (*pending)[0x23];
            saved->unk29E = *(u16 *)(*pending + 0x2A);
            saved->unk2A0 = *(u16 *)(*pending + 0x2C);
            saved->unk2A2 = *(u16 *)(*pending + 4);
            saved->unk2A4 = *(u16 *)(*pending + 6);
            saved->active = 1;
            return;
        }
    }
    obj_copy_sub_fields((struct FieldObj *)obj);
}

/* A hit block was hit: rolls its drop (drop_roll on its map entry) and keeps what the drop looks
 * like. Drops 1 and 2 given more than once make it a multi-hit block: the first hit allows
 * count - 1 more within count * 17 frames, each further hit uses one up. Any other drop keeps its
 * count. Then marks the block as hit (BLOCK_HIT_FLAG) and returns 1; 0 if nothing was rolled. */
u32 obj_apply_anim_code(u8 *obj, u32 arg)
{
    u8 *mapEntry;
    u16 drop;
    u32 count;
    u32 look;

    mapEntry = *(u8 **)(obj + 0x348);
    /* the rolled drop: its look in bits 0-3, bit 4 = rolled, its count in bits 5-11 */
    drop = drop_roll((mapEntry[7] << 8) | mapEntry[6], mapEntry[0], arg);
    count = (drop >> 5) & 0x7F;
    look = drop & 0xF;
    ((struct ObjAnimHalf33C *)obj)->frame = look;
    if (drop & 0x10)
    {
        if (((struct ObjAnimHalf33C *)obj)->frame != 0 && ((struct ObjAnimHalf33C *)obj)->frame <= 2)
        {
            if (count > 1)
            {
                if (((struct ObjTimers340 *)obj)->timer342 == -1)
                {
                    ((struct ObjTimers340 *)obj)->timer342 = count * 17;
                    ((struct ObjTimers340 *)obj)->timer340 = count - 1;
                }
                else if (--((struct ObjTimers340 *)obj)->timer340 == 0)
                {
                    ((struct ObjTimers340 *)obj)->timer342 = 0;
                }
            }
            else
            {
                ((struct ObjTimers340 *)obj)->timer340 = 0;
                ((struct ObjTimers340 *)obj)->timer342 = 0;
            }
            ((struct ObjAnimWord33C *)obj)->level = 0;
        }
        else
        {
            ((struct ObjAnimWord33C *)obj)->level = count;
            ((struct ObjTimers340 *)obj)->timer340 = 0;
            ((struct ObjTimers340 *)obj)->timer342 = 0;
        }
        set_flag(GAME_FLAGS, 0, BLOCK_HIT_FLAG(*(u16 *)(obj + 0x344)), 1);
        return 1;
    }
    return 0;
}

/* Makes a hit block hittable again (bit 0 of its flags at 0x33C), unless it already is. With a pending
   sprite, that one is swapped in with the current sprite's attributes (and the old one unlinked unless
   bit 1 of 0x20F keeps it); otherwise its kind's animation (flag bits 3-5, gSpriteSelectAnimTable)
   is loaded, the block's hit flag cleared and its animation state reset. */
void obj_activate_sprite(u8 *obj)
{
    u8 *blockFlags;
    u8 armed;
    u16 mask;
    struct ObjInitS *block;
    struct SpriteObj **pending;
    struct SpriteObj **current;
    struct SpriteObj *swap;

    blockFlags = obj + 0x33C;
    if (*blockFlags & 1)
    {
        return;
    }
    armed = *blockFlags | 1;
    *blockFlags = armed;
    pending = (struct SpriteObj **)(obj + 0x34C);
    if (*pending != NULL)
    {
        ((struct Bits33C *)blockFlags)->mid3 = 0;
        current = (struct SpriteObj **)(obj + 0x294);
        unlink_d54((struct ObjNode *)(*current));
        obj_queue_update((struct ObjNode *)(*pending));
        (*pending)->unkE = (*current)->unkE;
        ((struct SpriteFlags *)*pending)->lo2 = ((struct SpriteFlags *)*current)->lo2;
        ((struct SpriteFlags *)*pending)->b23 = ((struct SpriteFlags *)*current)->b23;
        ((struct SpriteFlags *)*pending)->b45 = ((struct SpriteFlags *)*current)->b45;
        ((struct SpriteFlags *)*pending)->b67 = ((struct SpriteFlags *)*current)->b67;
        swap = *pending;
        *pending = *current;
        *current = swap;
        if (obj[0x20F] & 2)
        {
            return;
        }
        unlink_d54((struct ObjNode *)swap);
    }
    else
    {
        obj_load_record(*(void **)(obj + 0x294), gSpriteSelectAnimTable[(((u32)armed << 26) >> 29) * 2 + 1], 1, 0, 0);
        set_flag(GAME_FLAGS, 0, BLOCK_HIT_FLAG(*(u16 *)(obj + 0x344)), 0);
        block = (struct ObjInitS *)obj;
        ((struct Mid4At6 *)&block->flags)->mid4 = 0;
        block->unk23B = 0;
        mask = block->mask;
        block->mask = mask | 0x1FE;
        block->timer340 = 1;
        block->timerB342 = 0xFFFF;
    }
}

/* A hit block is spent (the reverse of obj_activate_sprite): clears its hittable bit (bit 0 of its
   flags at 0x33C) and its animation offset 0x23B. With a pending sprite, the current one is
   unlinked and the pending one swapped in with the current sprite's attributes; otherwise the
   current sprite loads animation 3. Does nothing when the block isn't hittable. */
void obj_commit_sprite(u8 *obj)
{
    struct SpriteObj **pending;
    struct SpriteObj **current;
    struct SpriteObj *swap;

    if ((obj[0x33C] & 1) == 0)
    {
        return;
    }
    ((struct Bit0 *)(obj + 0x33C))->b0 = 0;
    ((struct ObjTimer *)obj)->unk23B = 0;
    pending = (struct SpriteObj **)(obj + 0x34C);
    if (*pending != NULL)
    {
        current = (struct SpriteObj **)(obj + 0x294);
        unlink_d54((struct ObjNode *)(*current));
        obj_queue_update((struct ObjNode *)(*pending));
        (*pending)->unkE = (*current)->unkE;
        ((struct SpriteFlags *)*pending)->lo2 = ((struct SpriteFlags *)*current)->lo2;
        ((struct SpriteFlags *)*pending)->b23 = ((struct SpriteFlags *)*current)->b23;
        ((struct SpriteFlags *)*pending)->b45 = ((struct SpriteFlags *)*current)->b45;
        ((struct SpriteFlags *)*pending)->b67 = ((struct SpriteFlags *)*current)->b67;
        swap = *pending;
        *pending = *current;
        *current = swap;
    }
    else
    {
        /* *pending is NULL here: the last argument is 0 */
        obj_load_record(*(void **)(obj + 0x294), 3, 0, 0, (u32)*pending);
    }
}
extern const u8 gObjAnimOffsetTable[];
extern u8 gObjAnimWaveTable[]; /* not const: its frames are tested as plain bytes */

/*
 * Per-frame animation of a hit block. While it's hittable (bit 0 of its flags at 0x33C), 0x23B
 * cycles through gObjAnimOffsetTable (every 8 frames of `frame`) when idle (step bits 1-8 of 0x33E
 * all set), or follows gObjAnimWaveTable one step a frame after a hit; when the wave reaches 0 the
 * block goes idle again, and a block with bit 2 set whose timer at 0x342 has run out is spent
 * (obj_commit_sprite). The timer counts down every frame. A block that isn't hittable but has
 * bit 2 set reloads its kind's animation (flag bits 3-5, gSpriteSelectAnimTable) until its hit
 * flag is set.
 */
void obj_step_anim(u8 *obj, u32 frame)
{
    struct ObjInitS *block;
    u8 *blockFlags;
    u16 *mask;
    struct AnimStepP *anim;
    s16 *timer;

    block = (struct ObjInitS *)obj;
    blockFlags = obj + 0x33C;
    if (*blockFlags & 1)
    {
        mask = (u16 *)(obj + 0x33E);
        anim = (struct AnimStepP *)mask;
        /* step a running animation wave, or show the offset frame when idle */
        if ((*mask & 0x1FE) == 0x1FE)
        {
            block->unk23B = gObjAnimOffsetTable[(frame >> 3) & 3];
        }
        else if (anim->step >= 0)
        {
            anim->step++;
            block->unk23B = gObjAnimWaveTable[anim->step];
            if (block->unk23B == 0)
            {
                *mask |= 0x1FE;
                if (*blockFlags & 4)
                {
                    if (*(s16 *)(obj + 0x342) == 0)
                    {
                        obj_commit_sprite(obj);
                    }
                }
            }
        }
        timer = (s16 *)(obj + 0x342);
        if (*timer > 0)
        {
            (*timer)--;
        }
    }
    else if (*blockFlags & 4)
    {
        if (test_flag(GAME_FLAGS, 0, BLOCK_HIT_FLAG(*(u16 *)(obj + 0x344))) == 0)
        {
            obj_load_record(*(void **)(obj + 0x294), gSpriteSelectAnimTable[(((u32)*blockFlags << 26) >> 29) * 2 + 1], 0, 0, 0);
        }
    }
}

/* While the object's timer (timer340) is running, clears its flag byte unk23B and the mid field of
 * unk33E. Once the timer has run out, nothing changes. */
void obj_clear_mask_if_timer(u8 *obj)
{
    struct ObjTimer *o;
    int f;

    o = (struct ObjTimer *)obj;
    if (o->timer340 != 0)
    {
        o->unk23B = 0;
        ((struct Mid8Bits *)&o->unk33E)->mid = 0;
    }
}

/* Script init for an object: sets flags20F bit 1 (the sprite follows x and y), queues the object's
 * sprite for a refresh (obj_queue_update) and sets unk23D to 7. */
void script_init_obj_refresh_sprite(u8 *obj)
{
    struct MainObj *o;
    int flags;

    o = (struct MainObj *)obj;
    flags = o->flags20F;
    flags = flags | 2;
    o->flags20F = flags;
    obj_queue_update((struct ObjNode *)o->sprite);
    o->unk23D = 7;
}
