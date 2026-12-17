#include "global.h"
#include "structs.h"
#include "struct/bit5_bits.h"
#include "struct/bit1_bits.h"
#include "struct/bit3_bits.h"
#include "struct/bit6_bits.h"
#include "struct/bit4_bits.h"
#include "struct/bit2_bits.h"
#include "struct/pair_spr.h"
#include "struct/pair_vt_slot.h"
#include "struct/mid3_bits.h"
#include "struct/bit0_bits.h"
#include "struct/bits45.h"
#include "struct/pair_vtbl.h"
#include "field/map_loader.h"
#include "field/pair_frame4_step.h"
#include "field/pair_moves.h"
#include "field/pair_steps.h"
#include "hero/hero_follow.h"
#include "scene/scene_sprites.h"
#include "text/text_window.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "scene/entity_update.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"

/* bits 5-7, read as a byte */
struct Hi3BitsP
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

struct PairSub
{
    u8 filler0;
    s8 target1;   /* entry it looks at, -1: none */
    u8 dir2;      /* bits 5-7: facing */
    u8 filler3;
    u16 state4;
    u8 filler6[0x0C - 0x06];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 posZB;
    u8 filler1C[0x24 - 0x1C];
    u8 cell24;
    u8 filler25;
    u8 type26;
    u8 filler27[0x34 - 0x27];
    s32 moveX34;
    s32 moveY38;
    s32 moveZ3C;
    u8 filler40[0x54 - 0x40];
    u8 group54;
    u8 filler55[0x20D - 0x55];
    u8 flags20D;
    u8 state20E;
    u8 filler20F;
    u8 flags210;
    u8 filler211;
    u8 seqFlags212;
    u8 filler213;
    u8 stateBits214;
    u8 filler215[0x217 - 0x215];
    u8 flags217;
    u8 filler218[0x230 - 0x218];
    u32 link230;
    u32 link234;
    u8 layer238;
    u8 filler239[0x23E - 0x239];
    u16 jump23E;
    u8 filler240[0x242 - 0x240];
    s16 velX242;
    s16 velY244;
    u8 filler246[0x24C - 0x246];
    s32 baseZ24C;
    s32 baseZB250;
    u8 filler254[0x258 - 0x254];
    s32 moveLeft258;
    s32 path25C;
    u8 filler260[0x274 - 0x260];
    u16 shadow274;
    u8 filler276[0x27A - 0x276];
    u16 shadow27A;
    u8 filler27C[0x294 - 0x27C];
    struct PairSpr *sprite;
    u8 filler298[0x2DE - 0x298];
    u16 frames2DE;
    u8 filler2E0[0x338 - 0x2E0];
    struct PairVtbl *vtbl;
    u8 slot33C;
    u8 filler33D;
    s8 entryIndex33E;
    u8 filler33F[0x351 - 0x33F];
    u8 flags351;
    u8 mode352;
    u8 flags353;
    u8 layer354;
    u8 filler355[0x358 - 0x355];
    u8 flags358;
    u8 filler359;
    u8 flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    u8 *frames;
    u8 filler36C[0x388 - 0x36C];
    struct PairSub *partner;
};

/* A block on the map that can be hit from below. */
struct HitEntry
{
    u8 flags;       /* bit 0: stays solid after a hit, bit 1: already hit */
    u8 tileX;
    u8 tileY;
    u8 tileZ;
    u16 half4;      /* its "hit" flag is 0x1360 + half4 */
    u8 filler6[2];
    u8 *data;       /* [0]: drop kind, [6..7]: drop table index */
};

struct PairObj
{
    u8 filler0[0x28];
    struct PairSub *entries[32];
    u8 filler0A8[0xD0 - 0xA8];
    u16 *keysD0;  /* bits 4-7: the d-pad */
    u8 filler0D4[0xFB - 0xD4];
    u8 flagFB;
    u8 filler0FC[0x100 - 0xFC];
    s16 move100;
    u8 filler102[0x134 - 0x102];
    struct HitEntry hits[16];
    u8 filler1F4[0x200 - 0x1F4];
    struct PairSub *subA;
    struct PairSub *subB;
    u8 flags208;
    u8 filler209;
    u8 flags20A;
    u8 select20B;
    u8 filler20C[0x246 - 0x20C];
    u8 state246;
    u8 filler247;
    s16 pixX;
    s16 pixY;
    u8 filler24C[0x251 - 0x24C];
    u8 count251;
    u8 field252;
    u8 filler253;
    s32 field254;
    u16 field258;
    s16 speed25A;
    u8 field25C;
    u8 filler25D[0x26E - 0x25D];
    u16 timer26E;
    u8 filler270[0x272 - 0x270];
    u16 field272;
    u8 filler274[0x304 - 0x274];
    void *map304;
};

/* bits 5-7 of the pair object byte +0x246 (state246) */
struct PairState246Bits
{
    u8 filler0[0x246];
    u8 lo5 : 5;
    u8 hi3 : 3;
};

/* bits 0-2 of the sub object byte +0x24 */
struct Cell24Bits
{
    u8 filler0[0x24];
    u8 lo3 : 3;
    u8 rest : 5;
};

/* bit 1 of the sub object byte +0x26 */
struct Type26Bits
{
    u8 filler0[0x26];
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
};

/* bits 1-2 */
struct ModeBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

/* bits 0-1 and 2-3 of the sprite byte +0x1F */
struct SprLayerBits
{
    u8 lo2 : 2;
    u8 b23 : 2;
    u8 rest : 4;
};

/* the same fields, read as a byte */
struct SprLayerP
{
    u8 lo2 : 2;
    u8 b23 : 2;
    u8 rest : 4;
} __attribute__((packed));

/* the flag word at +0x24 of a sub object */
struct Sub24Bits
{
    u32 lo7 : 7;
    u32 f7 : 2;
    u32 mid9 : 6;
    u32 f15 : 2;
    u32 rest : 15;
};

/* bits 15-17 of the word at +0x20C of a sub object: its move mode */
struct Sub20CBits
{
    u32 lo15 : 15;
    u32 mode : 3;
    u32 rest : 14;
};

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

static inline struct Sub20CBits *sub_bits20c(struct PairSub *sub)
{
    return (struct Sub20CBits *)&sub->filler55[0x20C - 0x55];
}


enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* PairObj.flagFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE
u16 drop_roll(u32 item, u32 kind, u32 group);
void obj_draw_desc_entries(void *obj, s32 x, s32 y, s32 z, s32 w, u32 amount, ByteArg flag, ByteArg one);
extern u8 *gUnk_03000FC0;

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct PairObj *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        obj_shift_state_slots((struct Obj *)obj->subA);
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
    }
    if ((which & 2) != 0)
    {
        obj_shift_state_slots((struct Obj *)obj->subB);
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

/* The entry that the slot byte of a sub object selects. */
static inline struct PairSub *pair_slot_entry(struct PairObj *obj, struct PairSub *sub)
{
    return obj->entries[((s32)(sub->slot33C << 25)) >> 25];
}

extern const u8 gNibbleDirTable[];
extern const s16 gTileCodeOffsets[];
extern const s16 gDirVectors[];
extern u8 gSys[];

/* (pair_sub_state_3e) The sub object jumps into state 0x3E. If it is right under an unhit block,
   the block is marked hit, its drop is rolled for this brother and shown, and its save flag is set. */
void sub_08033BAC(struct PairObj *obj, struct PairSub *sub)
{
    u32 blockIndex;
    struct HitEntry *block;
    u32 drop;
    u16 dropItem;
    u8 dropGiven;
    u32 dropCount;
    u32 indexHi;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    ((struct Bit4Bits *)&sub->flags35B)->bit4 = 0;
    ((struct Bit1Bits *)&sub->flags210)->bit1 = 1;
    ((struct Bit2Bits *)&sub->flags210)->bit2 = 1;
    sub->state4 = 0x3E;
    ((struct Bit6Bits *)&sub->flags351)->bit6 = 1;
    if (obj->flags208 & 0x10)
    {
        if (sub->mode352 & 0x80)
            pair_shift_advance(obj, 2);
        ((struct Bit6Bits *)&sub->partner->flags351)->bit6 = 1;
    }
    ((struct Bit6Bits *)&sub->mode352)->bit6 = 0;
    ((struct StateLo3 *)&sub->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)sub, 0x1044);
    ((struct ModeBits *)&sub->sprite->flags12)->mode = 1;
    sub->sprite->value20 = (obj->flagFB >> 3) << (((u32)obj->flags20A << 30) >> 31);
    ((struct Bit7Bits *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x38, -1);
    if (obj->flags20A & 2)
        return;

    /* -1: no block; bit 7 set: near a block but not right under it */
    blockIndex = obj_find_hit_entry((struct Obj *)obj, (struct Desc *)sub);
    if (blockIndex != -1 && !(blockIndex & 0x80))
    {
        block = &obj->hits[blockIndex];
        ((struct Bit1Bits *)&block->flags)->bit1 = 1;
        indexHi = block->data[7] << 8;
        drop = drop_roll(block->data[6] | indexHi, block->data[0], sub->group54);
        dropItem = drop & 0xF;
        dropGiven = (drop >> 4) & 1;
        dropCount = (drop >> 5) & 0x7F;
        obj_draw_desc_entries(obj, (block->tileX << 12) + 0x800, (block->tileY << 12) - 0x800,
            block->tileZ << 11, 0xC00, dropItem, dropGiven, (u8)1);
        obj_build_message((struct Obj *)obj, 1, dropItem, dropCount, sub->sprite->half2 <= 0x3F);
        if (dropGiven)
        {
            set_flag(gUnk_03000FC0 + 0x38C, 0, (u16)(block->half4 + 0x1360), 1);
            if (!(block->flags & 1))
            {
                u32 *tile = (u32 *)tile_ptr_at(obj->map304, block->tileX, block->tileY);
                layer3_entries_by_group(obj->map304, (*tile << 1) >> 30);
            }
        }
    }
    if (sub->entryIndex33E != -1)
    {
        struct PairSub *linked = obj->entries[sub->entryIndex33E];
        if ((linked->state20E & 0x38) == 0x18)
        {
            obj_reset_movement((struct Obj *)linked);
            attach_sprite_setup((struct UnitObj *)sub);
        }
        else
            motion_obj_set_move_target((struct FieldObj *)linked, 0x30, -1, obj->move100);
    }
}
