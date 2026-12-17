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

/*
 * A and B start state 0x1D: B jumps over to A's spot in MOVE_BY_FRAMES (8 frames, 14 when slow).
 * The jump is 0x24 pixels plus the height A stands above B, capped at 0x24 unless A is higher
 * on a layer both share.
 */
void pair_start_state_1d(struct PairObj *obj)
{
    s32 maxHeight;
    s32 jumpHeight;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);
    ((struct Bit1Bits *)&obj->state246)->bit1 = 0;
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    {
        u8 *framesB = obj->subB->frames;
        *obj->subA->frames = 4;
        *framesB = 4;
    }
    {
        struct PairSub *subB = obj->subB;
        obj->subA->state4 = 0x1D;
        subB->state4 = 0x1D;
    }
    {
        struct PairSub *subB = obj->subB;
        ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bit6Bits *)&subB->flags351)->bit6 = 1;
    }
    {
        struct PairSub *subB = obj->subB;
        ((struct Bit3Bits *)&obj->subA->flags358)->bit3 = 1;
        ((struct Bit3Bits *)&subB->flags358)->bit3 = 1;
    }
    obj->field258 = 0;
    ((struct Hi3Bits *)&obj->state246)->hi3 = ((struct Cell24Bits *)obj->subA)->lo3;

    maxHeight = 0x24;
    if (obj->subA->posZ + obj->subA->posZB > obj->subB->posZ + obj->subB->posZB)
    {
        /* type26 bits 4-5: the layers the object stands on */
        u8 layersA = obj->subA->type26;
        u8 layersB = obj->subB->type26;
        if ((((u32)(layersA & layersB)) << 26) >> 30)
            maxHeight = obj->subA->posZ - obj->subB->posZ + 0x24;
    }
    jumpHeight = ((obj->subA->posZ + obj->subA->posZB) - (obj->subB->posZ + obj->subB->posZB)) / 0x100 + 0x24;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    motion_obj_set_move_target((struct FieldObj *)obj->subB, jumpHeight, PAIR_JUMP_GRAVITY >> (((u32)obj->flagFB << 29) >> 31),
        obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100, 0,
        (obj->flagFB & PAIR_SLOW_JUMP) ? 0xE : 8);
    ((struct Bit7Bits *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x2B, -1);
}

/*
 * A in state 0x23 or 0x29 and within 8 pixels of the height of its slot entry: A and B start
 * state 0x27, A moves onto the entry (keeping its own height), A's sprite takes the entry's base
 * layer (bits 2-3) and B's sprite the layer the entry is drawn on now (bits 0-1).
 */
void pair_start_state_27(struct PairObj *obj)
{
    struct PairSub *entry;
    s32 heightA;
    s32 entryHeight;
    s32 reach;

    if ((s16)obj->subA->state4 != 0x23 && (s16)obj->subA->state4 != 0x29)
        return;
    heightA = (obj->subA->posZ + obj->subA->posZB) / 0x100;
    entry = pair_slot_entry(obj, obj->subA);
    entryHeight = entry->posZ + entry->posZB;
    if (entryHeight < 0)
        entryHeight += 0xFF;
    entryHeight >>= 8;
    reach = heightA + 8;
    if (reach < entryHeight)
        return; /* the entry is more than 8 pixels above A */
    if (reach - 0x10 > entryHeight)
        return; /* A is more than 8 pixels above the entry */
    {
        struct PairSub *subB = obj->subB;
        obj->subA->state4 = 0x27;
        subB->state4 = 0x27;
    }
    {
        struct PairSub *subB = obj->subB;
        ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bit6Bits *)&subB->flags351)->bit6 = 1;
    }
    /* A moves to the entry's x/y, keeping its own height */
    entry = pair_slot_entry(obj, obj->subA);
    contacts_obj_start_move((struct MoveObj *)obj->subA, MOVE_BY_SPEED, 0, entry->posX / 0x100, entry->posY / 0x100,
        (obj->subA->posZ + obj->subA->posZB) / 0x100, 0);
    ((struct Half20A *)&obj->flags20A)->b78 = 1;
    ((struct Bit0Bits *)&obj->subA->flags20D)->bit0 = 1;
    ((struct Bit4Bits *)&obj->subA->flags20D)->bit4 = 0;
    /* A takes the entry's base layer, B the layer the entry is drawn on */
    {
        struct PairSpr *sprite = obj->subA->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23
            = ((struct SprLayerP *)&pair_slot_entry(obj, obj->subA)->sprite->flags1F)->b23;
    }
    ((struct Bit4Bits *)&obj->subB->flags20D)->bit4 = 0;
    {
        struct PairSpr *sprite = obj->subB->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23
            = ((struct SprLayerP *)&pair_slot_entry(obj, obj->subA)->sprite->flags1F)->lo2;
    }
    sound_stop_song(0x5D);
    set_slot_value(0x8E, -1);
}

/*
 * A in state 0x21-0x24 or 0x2C: A and B start state 0x2A and A moves onto its slot entry. The
 * pair remembers the slot and a height 0x60 pixels above the entry; A's and B's sprites take the
 * entry's layer, and the entry is drawn one layer below.
 */
void pair_start_state_2a(struct PairObj *obj)
{
    struct PairSub *entry;
    s32 slot;
    u16 state;

    state = obj->subA->state4;
    if ((u16)(state - 0x21) > 3 && state != 0x2C)
        return;
    slot = ((s32)(obj->subA->slot33C << 25)) >> 25;
    entry = obj->entries[slot];
    obj->field25C = slot;
    obj->field254 = entry->posZ + entry->posZB + 0x6000;
    {
        struct PairSub *subB = obj->subB;
        obj->subA->state4 = 0x2A;
        subB->state4 = 0x2A;
    }
    {
        struct PairSub *subB = obj->subB;
        ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bit6Bits *)&subB->flags351)->bit6 = 1;
    }
    /* A moves to the entry's x/y, keeping its own height */
    contacts_obj_start_move((struct MoveObj *)obj->subA, 1, 0, entry->posX / 0x100, entry->posY / 0x100,
        (obj->subA->posZ + obj->subA->posZB) / 0x100, 0);
    ((struct Half20A *)&obj->flags20A)->b78 = 1;
    obj->field252 = 2;
    ((struct Bit0Bits *)&obj->subA->flags20D)->bit0 = 1;
    ((struct Bit4Bits *)&obj->subA->flags20D)->bit4 = 0;
    /* A and B are drawn on the entry's layer */
    {
        struct PairSpr *sprite = obj->subA->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23
            = ((struct SprLayerP *)&entry->sprite->flags1F)->b23;
    }
    ((struct Bit4Bits *)&obj->subB->flags20D)->bit4 = 0;
    {
        struct PairSpr *sprite = obj->subB->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23
            = ((struct SprLayerP *)&entry->sprite->flags1F)->b23;
    }
    /* and the entry one layer below */
    ((struct SprLayerBits *)&entry->sprite->flags1F)->lo2 = ((struct SprLayerP *)&entry->sprite->flags1F)->b23 - 1;
    ((struct Bit4Bits *)&entry->flags20D)->bit4 = 0;
    ((struct Bit6Bits *)&obj->subA->flags20D)->bit6 = 0;
    {
        struct PairSub *subB = obj->subB;
        ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 2;
        ((struct StateLo3 *)&subB->stateBits214)->lo3 = 2;
    }
}

extern const u8 gNibbleDirTable[];
extern const s16 gTileCodeOffsets[];
extern const s16 gDirVectors[];
extern u8 gSys[];
