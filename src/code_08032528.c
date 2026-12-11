#include "global.h"

struct PairSpr
{
    u8 filler0[2];
    s16 half2;
    u8 filler4[0x12 - 0x04];
    u8 flags12;
    u8 filler13[0x1F - 0x13];
    u8 flags1F;
    u8 value20;
};

/* The routine table of a sub object: +0x68 is the per-frame routine and the offset of its argument. */
struct PairVtbl
{
    u8 filler0[0x68];
    s16 frameOffset;
    u16 filler6A;
    void (*frame)(void *self);
};

/* One routine of a sub object's table: the offset of its argument, then the routine. */
struct PairVtSlot
{
    s16 offset;
    u16 filler2;
    void (*fn)(void *self);
};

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

struct StateLo3
{
    u8 lo3 : 3;
    u8 rest : 5;
};

struct Bit0Bits
{
    u8 bit0 : 1;
    u8 rest : 7;
};

struct Bit1Bits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
};

struct Bit2Bits
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 rest : 5;
};

struct Bit3Bits
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct Bit4Bits
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct Bit5Bits
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 rest : 2;
};

struct Bit6Bits
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 hi1 : 1;
};

struct Bit7Bits
{
    u8 lo7 : 7;
    u8 bit7 : 1;
};

struct Hi3Bits
{
    u8 lo5 : 5;
    u8 hi3 : 3;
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

/* bits 2-4 */
struct Mid3Bits
{
    u8 lo2 : 2;
    u8 mid3 : 3;
    u8 rest : 3;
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

struct Half20A
{
    u16 lo7 : 7;
    u16 b78 : 2;
    u16 rest : 7;
};

/* bits 4-5 */
struct Bits45
{
    u8 lo4 : 4;
    u8 b45 : 2;
    u8 rest : 2;
};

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

void update_pair_facing(void *obj, u32 a, u32 b);
void obj_shift_state_slots(void *sub);
void advance_anim_frame(void *obj, void *sub, u32 a, u32 b);
/* Starts a jump: the launch speed that reaches `height` pixels under `gravity` (-1: the object's defaults). */
void motion_obj_set_move_target(void *obj, u32 height, s32 gravity, s32 speed);
/* Moves obj in a straight line to pixel (x, y, z) (by it when relative == 1); kind: enum MoveKind. */
void contacts_obj_start_move(void *obj, s32 kind, s32 relative, s32 x, s32 y, s32 z, s32 speedOrFrames);

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* PairObj.flagFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE
void obj_set_id(void *sub, u32 id);
void sound_stop_song(u32 song);
void set_slot_value(u32 id, s32 value);
u32 obj_find_hit_entry(void *obj, void *sub);
u16 drop_roll(u32 item, u32 kind, u32 group);
void obj_draw_desc_entries(void *obj, s32 x, s32 y, s32 z, s32 w, u32 amount, ByteArg flag, ByteArg one);
void obj_build_message(void *obj, u32 a, u32 amount, u32 item, u32 wide);
void set_flag(u8 *flags, u32 a, u32 id, u32 value);
u32 *tile_ptr_at(void *map, u32 x, u32 y);
void layer3_entries_by_group(void *map, u32 group);
void obj_reset_movement(void *ent);
void attach_sprite_setup(void *sub);
extern u8 *gUnk_03000FC0;

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct PairObj *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((which & 2) != 0)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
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

    update_pair_facing(obj, 1, 1);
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

    motion_obj_set_move_target(obj->subB, jumpHeight, PAIR_JUMP_GRAVITY >> (((u32)obj->flagFB << 29) >> 31),
        obj->move100);
    contacts_obj_start_move(obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100, 0,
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
    contacts_obj_start_move(obj->subA, MOVE_BY_SPEED, 0, entry->posX / 0x100, entry->posY / 0x100,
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
    contacts_obj_start_move(obj->subA, 1, 0, entry->posX / 0x100, entry->posY / 0x100,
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
void motion_obj_step_motion(void *sub);
void advance_obj_motion(void *sub, void *entries);
void follow_obj_move_step(void *obj, void *keys);
void child_forward_obj_step_motion(void *sub, void *entries);
void pair_call_entry_routine(void *obj, void *sub);
void obj_advance_motion(void *sub);
void update_linked_pos(void *sub, void *entries, u32 a, u32 b);
void obj_finish_move_step(void *sub);
u8 obj_flags_2b5_07_set(void *sub);
u8 obj_test_mode(void *obj, u32 mode);
void update_facing_bits(void *sub);
s32 obj_compare_depth(void *a, void *b);
void pair_turn_and_sample(void *obj, u32 a);
void obj_init_motion(void *sub, u32 id, u32 a, s32 b);
void pair_frame4_step(struct PairObj *obj)
{
    u32 pad;

    switch ((s16)obj->subB->state4)
    {
    case 0x1D:
    case 0x1E:
    case 0x1F:
    case 0x20:
    case 0x25:
    case 0x26:
        motion_obj_step_motion(obj->subB);
        advance_obj_motion(obj->subB, obj->entries);
        if (obj->flags20A & 2)
        {
            motion_obj_step_motion(obj->subB);
            advance_obj_motion(obj->subB, obj->entries);
        }
        break;
    case 0x21:
    {
        u8 dir;

        pad = (*obj->keysD0 & 0xF0) >> 4;
        dir = gNibbleDirTable[pad];
        if (dir == 0xFF)
            break;
        obj->subA->dir2 = dir;
        ((struct PairState246Bits *)obj)->hi3 = dir >> 5;
        break;
    }
    case 0x22:
        obj->subA->posZB += 0x200;
        break;
    case 0x23:
        obj->count251--;
        follow_obj_move_step(obj, obj->keysD0);
        child_forward_obj_step_motion(obj->subA, obj->entries);
        if (obj->subA->velX242 != 0 || obj->subA->velY244 != 0)
            ((struct PairState246Bits *)obj)->hi3 = obj->subA->dir2 >> 5;
        break;
    case 0x24:
        motion_obj_step_motion(obj->subA);
        break;
    case 0x27:
        advance_obj_motion(obj->subA, obj->entries);
        break;
    case 0x29:
        obj->count251--;
    case 0x28:
        pad = (*obj->keysD0 & 0xF0) >> 4;
        if (gTileCodeOffsets[pad * 2] != 0 || gTileCodeOffsets[pad * 2 + 1] != 0)
        {
            struct PairSub *subB;

            obj->field258 = pad;
            subB = obj->subB;
            ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 0;
            ((struct Bit6Bits *)&subB->flags351)->bit6 = 0;
        }
        if ((s16)obj->subB->state4 == 0x29)
        {
            obj->subA->velX242 = (s16)obj->subA->jump23E * gTileCodeOffsets[obj->field258 * 2] / 256;
            obj->subA->velY244 = (s16)obj->subA->jump23E * gTileCodeOffsets[obj->field258 * 2 + 1] / 256;
            child_forward_obj_step_motion(obj->subA, obj->entries);
        }
        break;
    case 0x2A:
        advance_obj_motion(obj->subA, obj->entries);
        break;
    case 0x2C:
        follow_obj_move_step(obj, obj->keysD0);
        child_forward_obj_step_motion(obj->subA, obj->entries);
        if (obj->subA->velX242 != 0 || obj->subA->velY244 != 0)
            ((struct PairState246Bits *)obj)->hi3 = obj->subA->dir2 >> 5;
        break;
    }

    pair_call_entry_routine(obj, obj->subA);
    obj_advance_motion(obj->subA);
    {
        struct PairSub *sub = obj->subA;
        struct PairVtSlot *entry = (struct PairVtSlot *)&sub->vtbl->frameOffset;

        entry->fn((u8 *)sub + entry->offset);
    }
    if ((s16)obj->subA->state4 != 0x22)
        update_linked_pos(obj->subA, obj->entries, 0, 0);

    if ((obj->subB->state4 >= 0x21 && obj->subB->state4 <= 0x24) || (obj->subB->state4 >= 0x27 && obj->subB->state4 <= 0x29)
        || (obj->subB->state4 >= 0x2A && obj->subB->state4 <= 0x2C))
    {
        if ((s16)obj->subB->state4 > 0x21)
        {
            if (--obj->field252 == 0)
            {
                ((struct Cell24Bits *)obj->subA)->lo3++;
                if ((s16)obj->subB->state4 > 0x29)
                {
                    obj->field252 = 2;
                }
                else
                {
                    obj->field252 = (s16)obj->subA->state4 > 0x27 ? 1 : 2;
                    obj->field252 <<= ((u32)obj->flagFB << 29) >> 31;
                }
            }
        }
        ((struct Type26Bits *)obj->subB)->bit1 = ((struct Type26Bits *)obj->subA)->bit1;
        obj->subB->dir2 = obj->subA->dir2;
        ((struct Cell24Bits *)obj->subB)->lo3 = ((struct Cell24Bits *)obj->subA)->lo3;
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
        obj->subB->posZ = obj->subA->posZ;
        obj->subB->posZB = obj->subA->posZB + 0x2000;
        obj->subB->link230 = obj->subA->link230;
        obj->subB->link234 = obj->subA->link234;
    }
    else
    {
        pair_call_entry_routine(obj, obj->subB);
        obj_advance_motion(obj->subB);
        {
            struct PairSub *sub = obj->subB;
            struct PairVtSlot *entry = (struct PairVtSlot *)&sub->vtbl->frameOffset;

            entry->fn((u8 *)sub + entry->offset);
        }
        update_linked_pos(obj->subB, obj->entries, 0, 0);
    }

    switch ((s16)obj->subB->state4)
    {
    case 0x1D:
        if (obj->subB->moveLeft258 < 0)
        {
            struct PairSub *sub = obj->subB;

            if (((((u32)*(u16 *)&sub->cell24) << 23) >> 30) & 1 || ((*(u32 *)&sub->cell24 << 15) >> 30) & 1)
            {
                u16 frames;

                obj->subA->state4 = 0x20;
                sub->state4 = 0x20;
                frames = obj->subB->frames2DE;
                obj_finish_move_step(obj->subB);
                contacts_obj_start_move(obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0, frames);
                ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
            }
            else
            {
                obj->subA->state4 = 0x1E;
                sub->state4 = 0x1E;
            }
        }
        if ((s16)obj->subB->state4 == 0x20)
            break;
        if ((*(u16 *)&obj->subB->cell24 & 0x7878) == 0)
            break;
        {
            struct PairSub *subB = obj->subB;

            obj->subA->state4 = 0x1F;
            subB->state4 = 0x1F;
        }
        obj_finish_move_step(obj->subB);
        break;
    case 0x1E:
        if (obj_flags_2b5_07_set(obj->subB))
            break;
        sub_bits20c(obj->subB)->mode = 0;
        {
            struct PairSub *subB = obj->subB;

            obj->subA->state4 = 0x21;
            subB->state4 = 0x21;
        }
        break;
    case 0x21:
        if ((obj->flags20A & 2) || obj_test_mode(obj, 0))
        {
            motion_obj_set_move_target(obj->subB, 4, PAIR_JUMP_GRAVITY >> (((u32)obj->flagFB << 29) >> 31), obj->move100);
            contacts_obj_start_move(obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                (obj->flagFB & PAIR_SLOW_JUMP) ? 0xE : 8);
            sub_bits20c(obj->subB)->mode = 1;
            ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
            obj->subA->dir2 = obj->subA->cell24 << 5;
            ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 3;
            obj->subB->layer238 = obj->subA->layer238;
            {
                struct PairSub *subB = obj->subB;

                obj->subA->state4 = 0x25;
                subB->state4 = 0x25;
            }
            set_slot_value(0x2B, -1);
        }
        else if (obj_test_mode(obj, 1))
        {
            obj->field252 = 2 << (((u32)obj->flagFB << 29) >> 31);
            obj->field254 = obj->subA->posZ + obj->subA->posZB + 0xC00;
            ((struct Bit6Bits *)&obj->subA->flags20D)->bit6 = 0;
            {
                struct PairSub *subB = obj->subB;

                ((struct Bit3Bits *)&obj->subA->flags353)->bit3 = 0;
                ((struct Bit3Bits *)&subB->flags353)->bit3 = 0;
            }
            {
                struct PairSub *subB = obj->subB;

                ((struct Bits45 *)&obj->subA->flags353)->b45 = 0;
                ((struct Bits45 *)&subB->flags353)->b45 = 0;
            }
            {
                struct PairSub *subB = obj->subB;

                ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 2;
                ((struct StateLo3 *)&subB->stateBits214)->lo3 = 2;
            }
            {
                struct PairSub *subB = obj->subB;

                obj->subA->state4 = 0x22;
                subB->state4 = 0x22;
            }
            set_slot_value(0x5D, -1);
        }
        break;
    case 0x22:
    {
        struct PairSub *subA = obj->subA;
        s32 z = subA->posZ;

        if (z + subA->posZB < obj->field254)
            break;
        subA->posZB = obj->field254 - z;
        obj->count251 = 0x30 << (((u32)obj->flagFB << 29) >> 31);
        {
            struct PairSub *subB = obj->subB;

            ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 0;
            ((struct Bit6Bits *)&subB->flags351)->bit6 = 0;
        }
        obj->subA->baseZ24C = obj->subA->posZ;
        obj->subA->baseZB250 = obj->subA->posZB;
        obj->subA->jump23E = 0x200 >> (((u32)obj->flagFB << 29) >> 31);
        obj->subA->shadow274 = obj->subA->shadow274 + obj->subB->shadow274 - 0x800;
        obj->subA->shadow27A = obj->subA->shadow27A + obj->subB->shadow27A - 0x800;
        {
            struct PairSub *subB = obj->subB;

            obj->subA->state4 = 0x23;
            subB->state4 = 0x23;
        }
        break;
    }
    case 0x29:
        if ((obj->subA->slot33C & 0x7F) == 0x7F)
        {
            ((struct Bit4Bits *)&obj->subB->flags20D)->bit4 = 1;
            ((struct Bit4Bits *)&obj->subA->flags20D)->bit4 = 1;
        }
    case 0x23:
        if ((obj->flags20A & 2) == 0 && (s8)obj->count251 != 0)
            break;
        ((struct Bit6Bits *)&obj->subA->flags20D)->bit6 = 1;
        obj->subA->jump23E = obj->move100;
        {
            struct PairSub *subB = obj->subB;

            ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
            ((struct Bit6Bits *)&subB->flags351)->bit6 = 1;
        }
        {
            struct PairSub *subB = obj->subB;

            obj->subA->state4 = 0x24;
            subB->state4 = 0x24;
        }
        break;
    case 0x24:
    case 0x2C:
    {
        struct PairSub *sub;
        s32 x;
        s32 y;
        s32 baseY;
        s32 vy;
        u32 dir;

        if (obj->subA->path25C != -1)
            break;
        if (obj->subA->target1 != -1 && (obj->entries[obj->subA->target1]->state20E & 0x38) == 0x18)
            break;
        {
            struct PairSub *subB = obj->subB;

            ((struct Cell24Bits *)subB)->lo3 = ((struct Cell24Bits *)obj->subA)->lo3 = ((struct Hi3BitsP *)&obj->state246)->hi3;
        }
        {
            struct PairSub *subB = obj->subB;

            subB->dir2 = obj->subA->dir2 = ((struct Hi3BitsP *)&obj->state246)->hi3 << 5;
        }
        update_facing_bits(obj->subA);
        sub = obj->subB;
        x = sub->posX / 0x100 + gDirVectors[(dir = ((struct Cell24Bits *)sub)->lo3, dir ^= 4) * 2] / 16;
        vy = gDirVectors[dir * 2 + 1];
        baseY = sub->posY / 0x100;
        if (obj->subA->flags353 & 0x30)
            y = baseY + vy / 32;
        else
            y = baseY + vy / 16;
        motion_obj_set_move_target(obj->subB, 4, PAIR_JUMP_GRAVITY >> (((u32)obj->flagFB << 29) >> 31), obj->move100);
        contacts_obj_start_move(obj->subB, MOVE_BY_FRAMES, 0, x, y, 0, (obj->flagFB & PAIR_SLOW_JUMP) ? 0xE : 8);
        sub_bits20c(obj->subB)->mode = 1;
        {
            struct PairSub *subB = obj->subB;

            ((struct Bit3Bits *)&obj->subA->flags353)->bit3 = 1;
            ((struct Bit3Bits *)&subB->flags353)->bit3 = 1;
        }
        obj->subB->velX242 = obj->subB->velY244 = 0;
        obj->subA->velX242 = obj->subA->velY244 = 0;
        obj->subA->shadow274 = obj->subA->shadow274 - obj->subB->shadow274 + 0x800;
        obj->subA->shadow27A = obj->subA->shadow27A - obj->subB->shadow27A + 0x800;
        obj->subA->dir2 = obj->subA->cell24 << 5;
        ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 3;
        obj->subB->layer238 = obj->subA->layer238;
        {
            struct PairSub *subB = obj->subB;

            obj->subA->state4 = 0x25;
            subB->state4 = 0x25;
        }
        set_slot_value(0x2B, -1);
        break;
    }
    case 0x1F:
        if (obj->subB->moveLeft258 < 0)
        {
            obj_finish_move_step(obj->subB);
            contacts_obj_start_move(obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                (obj->flagFB & PAIR_SLOW_JUMP) ? 0xE : 8);
            ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
        }
    case 0x25:
        if (obj->subB->moveLeft258 < 0)
        {
            obj->subB->state4++;
            obj->subA->state4++;
        }
    case 0x20:
    case 0x26:
    {
        u8 turn;
        u32 zero;

        if (!(obj->state246 & 2) && obj_compare_depth(obj->subB, obj->subA))
        {
            obj->subB->posX = obj->subB->moveX34 & ~0xFF;
            obj->subB->posY = obj->subB->moveY38 & ~0xFF;
            obj->subB->posZB += obj->subB->posZ;
            obj->subB->posZ = obj->subB->moveZ3C;
            obj->subB->posZB -= obj->subB->posZ;
            obj_finish_move_step(obj->subB);
            obj->subB->layer238 = obj->subB->layer354;
            ((struct Bit1Bits *)&obj->state246)->bit1 = 1;
        }
        if (obj->subB->path25C != -1)
            break;
        turn = 0;
        if ((s16)obj->subB->state4 == 0x26)
            turn = 1;
        *obj->subB->frames = *obj->subA->frames = zero = 0;
        obj->subB->state4 = obj->subA->state4 = zero;
        {
            struct PairSub *subB = obj->subB;

            ((struct Bit3Bits *)&obj->subA->flags358)->bit3 = 0;
            ((struct Bit3Bits *)&subB->flags358)->bit3 = 0;
        }
        {
            struct PairSub *subB = obj->subB;

            ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 0;
            ((struct Bit6Bits *)&subB->flags351)->bit6 = 0;
        }
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 3;
        obj_finish_move_step(obj->subB);
        obj->subB->dir2 = obj->subB->cell24 << 5;
        ((struct Bit7Bits *)&obj->select20B)->bit7 = 0;
        if (turn)
            pair_turn_and_sample(obj, 0);
        break;
    }
    case 0x27:
        if (obj_flags_2b5_07_set(obj->subA))
            break;
        {
            struct PairSub *subB = obj->subB;

            obj->subA->state4 = 0x28;
            subB->state4 = 0x28;
        }
        obj->count251 = 0x14;
        obj->field252 = 1;
        break;
    case 0x28:
    {
        u8 *sys = gSys;

        if ((*(u16 *)(sys + 0x2A) & 0xF0) == 0)
            break;
        {
            struct PairSub *subB = obj->subB;

            obj->subA->state4 = 0x29;
            subB->state4 = 0x29;
        }
        obj->subA->jump23E = 0x300 >> (((u32)obj->flagFB << 29) >> 31);
        obj->count251 = 0x40;
        sound_stop_song(0x8E);
        set_slot_value(0x5D, -1);
        break;
    }
    case 0x2A:
        if (obj_flags_2b5_07_set(obj->subA))
            break;
        {
            struct PairSub *subB = obj->subB;

            obj->subA->state4 = 0x2B;
            subB->state4 = 0x2B;
        }
        obj->timer26E = 8;
        obj->speed25A = 0x80;
        break;
    case 0x2B:
        obj->subA->posZB += obj->speed25A;
        if (obj->subA->posZ + obj->subA->posZB >= obj->field254)
        {
            {
                struct PairSub *subB = obj->subB;

                obj->subA->state4 = 0x2C;
                subB->state4 = 0x2C;
            }
            ((struct Bit6Bits *)&obj->subA->flags20D)->bit6 = 1;
            ((struct Bit4Bits *)&obj->entries[obj->field25C]->flags20D)->bit4 = 1;
            ((struct Bit0Bits *)&obj->entries[obj->field25C]->flags217)->bit0 = 1;
            ((struct Bit4Bits *)&obj->subB->flags20D)->bit4 = 1;
            ((struct Bit4Bits *)&obj->subA->flags20D)->bit4 = 1;
            obj_init_motion(obj->subA, 0x11A, 10, -1);
            {
                struct PairSub *subB = obj->subB;

                ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 0;
                ((struct Bit6Bits *)&subB->flags351)->bit6 = 0;
            }
            break;
        }
        if (obj->speed25A > 0x1FF)
            break;
        if (--obj->timer26E != 0)
            break;
        switch (obj->speed25A)
        {
        case 0x80:
            obj->speed25A = 0x100;
            break;
        case 0x100:
            obj->speed25A = 0x200;
            break;
        }
        obj->timer26E = 8;
        break;
    }
}

/*
 * A and B start state 0x3B: both step their animation, take frame 6 and state 0x3B; B gets object
 * id 0x1025 and a move target of height 0x10 (speed 0xEE, halved when flagFB bit 2 is set), A's
 * frame byte 0x10 moves to 0x12, slot 0x3C is set and field272 becomes 10 (20 with flagFB bit 2).
 */
void pair_start_state_3b(struct PairObj *obj)
{
    update_pair_facing(obj, 1, 1);
    pair_shift_advance(obj, 1);
    {
        u8 *framesB = obj->subB->frames;
        *obj->subA->frames = 6;
        *framesB = 6;
    }
    {
        struct PairSub *subB = obj->subB;
        obj->subA->state4 = 0x3B;
        subB->state4 = 0x3B;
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
    /* A's flags */
    ((struct Bit4Bits *)&obj->subA->flags35B)->bit4 = 1;
    ((struct Bit5Bits *)&obj->subA->flags20D)->bit5 = 1;
    ((struct Bit1Bits *)&obj->subA->flags210)->bit1 = 0;
    ((struct Bit2Bits *)&obj->subA->flags210)->bit2 = 0;
    /* B's flags */
    ((struct Bit6Bits *)&obj->subB->seqFlags212)->bit6 = 1;
    ((struct Bit5Bits *)&obj->subB->flags20D)->bit5 = 1;
    ((struct Bit1Bits *)&obj->subB->flags35A)->bit1 = 1;
    /* the pair's flags */
    ((struct Bit0Bits *)&obj->flags208)->bit0 = 0;
    ((struct Bit7Bits *)&obj->select20B)->bit7 = 1;
    /* B starts its move */
    ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 4;
    obj_set_id(obj->subB, 0x1025);
    motion_obj_set_move_target(obj->subB, 0x10, 0xEE >> (((u32)obj->flagFB << 29) >> 31), obj->move100);
    ((struct ModeBits *)&obj->subB->sprite->flags12)->mode = 1;
    obj->subA->frames[0x12] = obj->subA->frames[0x10];
    obj->subA->frames[0x10] = 0;
    ((struct Mid3Bits *)&obj->state246)->mid3 = 3;
    set_slot_value(0x3C, -1);
    obj->field272 = (obj->flagFB & 4) == 0 ? 0xA : 0x14;
}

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

    update_pair_facing(obj, 1, 1);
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
    obj_set_id(sub, 0x1044);
    ((struct ModeBits *)&sub->sprite->flags12)->mode = 1;
    sub->sprite->value20 = (obj->flagFB >> 3) << (((u32)obj->flags20A << 30) >> 31);
    ((struct Bit7Bits *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x38, -1);
    if (obj->flags20A & 2)
        return;

    /* -1: no block; bit 7 set: near a block but not right under it */
    blockIndex = obj_find_hit_entry(obj, sub);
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
        obj_build_message(obj, 1, dropItem, dropCount, sub->sprite->half2 <= 0x3F);
        if (dropGiven)
        {
            set_flag(gUnk_03000FC0 + 0x38C, 0, (u16)(block->half4 + 0x1360), 1);
            if (!(block->flags & 1))
            {
                u32 *tile = tile_ptr_at(obj->map304, block->tileX, block->tileY);
                layer3_entries_by_group(obj->map304, (*tile << 1) >> 30);
            }
        }
    }
    if (sub->entryIndex33E != -1)
    {
        struct PairSub *linked = obj->entries[sub->entryIndex33E];
        if ((linked->state20E & 0x38) == 0x18)
        {
            obj_reset_movement(linked);
            attach_sprite_setup(sub);
        }
        else
            motion_obj_set_move_target(linked, 0x30, -1, obj->move100);
    }
}
