/* Pair unit setup: scripted poses, unit jumps and moves, and release of a unit's OAM blocks. */

#include "global.h"
#include "struct/pair_sprite.h"
#include "struct/bits35_b.h"
#include "structs.h"
#include "field/obj_flags.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "system/agb_main.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "field/obj_motion.h"

struct PairFrames
{
    u8 count;
    u8 filler1;
    u8 frame;
    u8 filler3;
    u16 keys4;
    u8 filler6[0x10 - 0x6];
    u8 cnt10;
    u8 cnt11;
    u8 filler12[0x16 - 0x12];
    u8 lo16 : 7;
    u8 bit16_7 : 1;
};

struct PairSub
{
    u8 filler0[0x2 - 0x0];
    u8 byte2;
    u8 filler3;
    u16 state;
    u8 filler6[0xC - 0x6];
    s32 posX0C;
    s32 posY10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 lo3_24 : 3;
    u8 hi24 : 5;
    u8 filler25;
    u8 b0_26 : 1;
    u8 b1_26 : 1;
    u8 hi26 : 6;
    u8 filler27[0x40 - 0x27];
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 group54;
    u8 filler55[0x20D - 0x55];
    u8 lo3_20D : 3;
    u8 b3_20D : 1;
    u8 b4_20D : 1;
    u8 b5_20D : 1;
    u8 b6_20D : 1;
    u8 b7_20D : 1;
    u8 filler20E[0x210 - 0x20E];
    u8 flags210;
    u8 filler211[0x214 - 0x211];
    u8 stateWord214;
    u8 filler215[0x218 - 0x215];
    u16 half218;
    u8 filler21A[0x230 - 0x21A];
    s32 unk230;
    s32 unk234;
    s8 field238;
    u8 field239;
    u8 filler23A;
    u8 field23B;
    u8 filler23C[0x258 - 0x23C];
    s32 unk258;
    s32 unk25C;
    u8 filler260[0x283 - 0x260];
    u8 byte283;
    u8 filler284[0x294 - 0x284];
    struct PairSprite *sprite;
    u8 filler298[0x2B4 - 0x298];
    s8 field2B4;
    u8 filler2B5[0x338 - 0x2B5];
    struct SubTable338 *table338;
    u8 filler33C[0x351 - 0x33C];
    u8 flags351;
    u8 mode352;
    u8 filler353[0x355 - 0x353];
    s8 field355;
    u8 filler356[0x358 - 0x356];
    u8 ringFlags358;
    u8 field359;
    u8 filler35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct PairFrames *frames;
    struct PairCtl *ctl36C;
    u8 filler370[0x388 - 0x370];
    struct PairSub *part388;
};

struct PairObj
{
    u8 filler0[0x28 - 0x0];
    void *entries[32];
    void *oamBlocks[8];
    u8 fillerC8[0xD0 - 0xC8];
    u16 *keysD0;
    u8 fillerD4[0xF8 - 0xD4];
    u8 flagsF8; /* bit 0: object callbacks pending */
    u8 fillerF9;
    u8 maskFA;
    u8 fieldFB;
    u8 fillerFC[0x100 - 0xFC];
    s16 speed100;
    u8 filler102[0x10B - 0x102];
    u8 field10B;
    u8 filler10C[0x12A - 0x10C];
    u8 byte12A;
    u8 filler12B[0x1FC - 0x12B];
    void *block1FC;
    struct PairSub *subA;
    struct PairSub *subB;
    u32 word208;
    u8 filler20C[0x246 - 0x20C];
    u8 byte246;
    u8 filler247[0x28D - 0x247];
    u8 byte28D;
    u8 filler28E;
    u8 byte28F;
    u8 byte290;
    u8 flags291;
    u16 half292;
    u8 filler294[0x2A8 - 0x294];
    u8 flags2a8;
    u8 flags2a9;
    u8 filler2AA[0x2B6 - 0x2AA];
    u16 half2B6;
    u8 filler2B8[0x304 - 0x2B8];
    void *map304;
    u8 filler308[0x30C - 0x308];
    void *task30C;
    struct GfxTask *task310;
    void *menu314;
    u8 filler318[0x31C - 0x318];
    void **slotRef31C;
};

extern const u8 gPairUnitStepTable[];
extern const u16 gPairUnitSpriteTable[];

/* One frame of a scripted pose on `unit`: field355 / 4 picks a step of the byte script
 * gPairUnitStepTable. The step's low 7 bits index the (object id, sprite half6) pairs of gPairUnitSpriteTable,
 * moved on one pair for each step of field359's top 3 bits (the variant); the unit takes that id,
 * its sprite reloads its record and gets the half6 value. A step with bit 7 set is the last one:
 * it clears owner->byte290 and sets owner->byte246 bit 0; otherwise field355 counts on. */
void pair_sub_load_record(struct PairObj *owner, struct PairSub *unit)
{
    u8 step = gPairUnitStepTable[unit->field355 / 4];
    u32 last = step & 0x80;
    u8 recA = unit->sprite->byte21;
    u8 recB = unit->sprite->unk23;
    u32 entry = step & 0x7F;
    u16 id = gPairUnitSpriteTable[entry + ((unit->field359 >> 5) << 1)];
    obj_set_id((struct UnitObj *)unit, id);
    obj_load_record((struct RecObj *)unit->sprite, recA, recB, (void (*)(void *, s32))0, 0);
    unit->sprite->half6 = gPairUnitSpriteTable[(entry + ((unit->field359 >> 5) << 1)) + 1];
    if (last != 0)
    {
        owner->byte290 = 0;
        ((struct Bit0Only *)&owner->byte246)->b0 = 1;
    }
    else
    {
        unit->field355++;
    }
}

/* Makes one brother of the pair jump (state 0x3E, like pair_sub_jump_state_3e without the block check):
   stops the pair's movement, sets flags210 bits 1-2 and flags351 bit 6, clears field23B and
   mode352 bit 6, puts stateWord214 in mode 4, takes object id 0x1044 (the jump) with sprite mode 1
   and plays sound 0x38. */
void setup_sub_unit(struct PairObj *obj, struct PairSub *brother)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    ((struct Bits35B *)&brother->flags35B)->bit4 = 0;
    brother->flags210 |= 2;
    brother->flags210 |= 4;
    brother->state = 0x3E;
    ((struct Bits352 *)&brother->flags351)->bit6 = 1;
    brother->field23B = 0;
    ((struct Bits352 *)&brother->mode352)->bit6 = 0;
    ((struct StateLo3 *)&brother->stateWord214)->lo3 = 4;
    obj_set_id((struct UnitObj *)brother, 0x1044);
    ((struct ModeBits12 *)&brother->sprite->flags12)->mode = 1;
    set_slot_value(0x38, -1);
}

struct Flag351Bits
{
    u8 lo6 : 6;
    u8 b6 : 1;
    u8 rest : 1;
};

struct SubTable338
{
    u8 filler0[0x38];
    s16 off38;
    u8 filler3A[0x3C - 0x3A];
    void (*func3C)(void *, u32);
};

struct SubTable80
{
    s16 off0;
    u8 filler2[2];
    void (*func4)(void *, u32);
};

struct GfxTask
{
    u8 filler0[0x18];
    const u8 *klass;
};

extern const u16 gUnitStatusIdTable[]; /* 5 ids; a unit's position in it goes in status359 bits 5-7 */

/* PairSub.ringFlags358: the unit has a second part (part388) that takes the same state. */
#define UNIT_HAS_LINKED_PART 0x08
/* PairSub.status359: bits 0-4 are kept, bits 5-7 hold the gUnitStatusIdTable index. */
#define UNIT_STATUS_LOW_MASK 0x1F
#define UNIT_STATUS_INDEX_SHIFT 5

/*
 * Puts the unit into state 0x6B: stores where its id (half218) sits in gUnitStatusIdTable in
 * status359 bits 5-7 (unchanged if it isn't there), updates the pair's facing, clears the low
 * state bits, sets state 0x6B with flags351 bit 6 on the unit and its linked part, clears
 * field355 and plays sound 0x4A.
 */
void set_unit_table_flags(struct PairObj *obj, struct PairSub *unit)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (gUnitStatusIdTable[i] == unit->half218)
        {
            unit->field359 = (i << UNIT_STATUS_INDEX_SHIFT) | (unit->field359 & UNIT_STATUS_LOW_MASK);
            break;
        }
    }
    update_pair_facing((struct FollowObj *)obj, 1, 1);

    ((struct StateLo3 *)&unit->stateWord214)->lo3 = 0;
    unit->state = 0x6B;
    ((struct Flag351Bits *)&unit->flags351)->b6 = 1;
    unit->field23B = 0;
    if (unit->ringFlags358 & UNIT_HAS_LINKED_PART)
    {
        unit->part388->state = 0x6B;
        ((struct Flag351Bits *)&unit->part388->flags351)->b6 = 1;
        unit->part388->field23B = 0;
    }
    unit->field355 = 0;
    set_slot_value(0x4A, -1); /* plays sound 0x4A */
}

/*
 * Makes the unit jump: updates the pair's facing, puts the unit (and its linked part) into state
 * 0x48 with flags351 bit 6, sets its id to 0x1002, starts a 24-pixel jump (gravity 0x75) at the
 * pair's speed, calls the unit's method at table338 + 0x38 with 1, copies the pair's frame
 * (fieldFB / 8) to the unit's control block and plays sound 0x46.
 */
void setup_unit_move(struct PairObj *obj, struct PairSub *unit)
{
    struct SubTable338 *table;
    void *self;
    void (*method)(void *, u32);

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    unit->state = 0x48;
    ((struct Flag351Bits *)&unit->flags351)->b6 = 1;
    unit->field23B = 0;
    if (unit->ringFlags358 & UNIT_HAS_LINKED_PART)
    {
        unit->part388->state = 0x48;
        ((struct Flag351Bits *)&unit->part388->flags351)->b6 = 1;
        unit->part388->field23B = 0;
    }
    obj_set_id((struct UnitObj *)unit, 0x1002);
    motion_obj_set_move_target((struct FieldObj *)unit, 0x18, 0x75, obj->speed100);
    table = unit->table338;
    self = (u8 *)unit + table->off38;
    method = table->func3C;
    method(self, 1);
    unit->field23B = 0;
    obj_setup_aux_1045((struct UnitObj *)unit);
    unit->ctl36C->frame20 = obj->fieldFB >> 3;
    set_slot_value(0x46, -1); /* plays sound 0x46 */
}

/* Starts the pair's move 0x58: both subs take state 0x58 and flag bit 6 and clear field23B, the
 * lead sub is sent to the move target (0x18, 0x75) at the pair's speed and its motion method runs,
 * then the animation frame is set from fieldFB and sound 0x46 plays. */
void setup_pair_move_58(struct PairObj *obj)
{
    u8 zero;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    {
        struct PairSub *b = obj->subB;
        struct PairSub *a = obj->subA;

        zero = 0;
        a->state = 0x58;
        b->state = 0x58;
    }
    {
        struct PairSub *b = obj->subB;
        struct PairSub *a = obj->subA;

        ((struct Flag351Bits *)&a->flags351)->b6 = 1;
        ((struct Flag351Bits *)&b->flags351)->b6 = 1;
    }
    {
        struct PairSub *b = obj->subB;
        struct PairSub *a = obj->subA;

        a->field23B = zero;
        b->field23B = zero;
    }
    obj_set_id((struct UnitObj *)obj->subA, 0x1002);
    motion_obj_set_move_target((struct FieldObj *)obj->subA, 0x18, 0x75, obj->speed100);
    {
        struct SubTable338 *table = obj->subA->table338;
        u8 *self = (u8 *)obj->subA + table->off38;
        void (*method)(void *, u32) = table->func3C;
        method(self, 1);
    }
    obj->word208 &= 0xFFFE7FFF;
    obj_setup_aux_1045((struct UnitObj *)obj->subA);
    obj->subA->ctl36C->frame20 = obj->fieldFB >> 3;
    set_slot_value(0x46, -1);
}

/*
 * Puts the unit into state 0x3A: updates the pair's facing, sets flags351 bit 6, clears field23B,
 * sets the low state bits to 4 and the unit's id to 0x1030, copies the pair's frame (fieldFB / 8)
 * to the unit's sprite and field239, sets up the pair's first OAM block (4) for unit A, sets
 * field355 to 0x46 and plays sound 0x56.
 */
void init_sub_unit_table(struct PairObj *obj, struct PairSub *unit)
{
    struct PairSprite *sprite;
    u8 frame;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    unit->state = 0x3A;
    ((struct Flag351Bits *)&unit->flags351)->b6 = 1;
    unit->field23B = 0;
    ((struct StateLo3 *)&unit->stateWord214)->lo3 = 4;
    obj_set_id((struct UnitObj *)unit, 0x1030);
    sprite = unit->sprite;
    frame = obj->fieldFB >> 3;
    sprite->prio20 = frame;
    unit->field239 = frame;
    obj_init_from_table(obj->oamBlocks[0], 4, (struct TileObj *)obj->subA, 0);
    unit->field355 = 0x46;
    set_slot_value(0x56, -1); /* plays sound 0x56 */
}

/*
 * Puts the unit (and its linked part) into state 0xF and releases the pair's 8 OAM blocks, then
 * sets the unit's id to 0x1001 (group54 == 0) or 0x1002, resets its sprite scale to 1.0 (0x100),
 * clears field23B, calls the unit's method at table338 + 0x80 with 1 and plays sound 0x49.
 */
void release_unit(struct PairObj *obj, struct PairSub *unit)
{
    u8 *group;
    s32 id;
    struct PairSprite *sprite;
    void **blocks;

    unit->state = 0xF;
    if (unit->ringFlags358 & UNIT_HAS_LINKED_PART)
        unit->part388->state = 0xF;
    blocks = obj->oamBlocks;
    group = &unit->group54;
    obj_release_oam(blocks[0]);
    obj_release_oam(obj->oamBlocks[1]);
    obj_release_oam(obj->oamBlocks[2]);
    obj_release_oam(obj->oamBlocks[3]);
    obj_release_oam(obj->oamBlocks[4]);
    obj_release_oam(obj->oamBlocks[5]);
    obj_release_oam(obj->oamBlocks[6]);
    obj_release_oam(obj->oamBlocks[7]);
    {
        register s32 noValue asm("r5") = -1;

        do
        {
            if (*group == 0)
                id = 0x1001;
            else
                id = 0x1002;
            obj_set_id((struct UnitObj *)unit, id);
        } while (0);
        sprite = unit->sprite;
        sprite->half6 = 0x100; /* scale 1.0 */
        sprite->half4 = 0x100;
        unit->field23B = 0;
        {
            struct SubTable80 *method = (struct SubTable80 *)((u8 *)unit->table338 + 0x80);
            u8 *self = (u8 *)unit + method->off0;
            method->func4(self, 1);
        }
        set_slot_value(0x49, noValue); /* plays sound 0x49 */
    }
}
