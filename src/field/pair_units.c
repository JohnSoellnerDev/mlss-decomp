/* Pair unit setup: scripted poses, unit jumps and moves, and release of a unit's OAM blocks. */

#include "global.h"
#include "struct/room.h"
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
#include "struct/pair_vtbl.h"
#include "struct/task.h"
#include "struct/pair_frames.h"
#include "field/pair_units.h"
#include "struct/field_obj.h"

extern const u8 gPairUnitStepTable[];
extern const u16 gPairUnitSpriteTable[];

/* One frame of a scripted pose on `unit`: field355 / 4 picks a step of the byte script
 * gPairUnitStepTable. The step's low 7 bits index the (object id, sprite half6) pairs of gPairUnitSpriteTable,
 * moved on one pair for each step of field359's top 3 bits (the variant); the unit takes that id,
 * its sprite reloads its record and gets the half6 value. A step with bit 7 set is the last one:
 * it clears owner->gfxState and sets owner->state246 bit 0; otherwise field355 counts on. */
void pair_sub_load_record(struct Room *owner, struct FieldObj *unit)
{
    u8 step = gPairUnitStepTable[unit->u.bro.counter / 4];
    u32 last = step & 0x80;
    u8 recA = ((struct PairSprite *)unit->sprite)->byte21;
    u8 recB = ((struct PairSprite *)unit->sprite)->unk23;
    u32 entry = step & 0x7F;
    u16 id = gPairUnitSpriteTable[entry + ((unit->u.bro.flags.bytes.b359 >> 5) << 1)];
    obj_set_id((struct FieldObj *)unit, id);
    obj_load_record((struct Sprite *)((struct PairSprite *)unit->sprite), recA, recB, NULL, 0);
    ((struct PairSprite *)unit->sprite)->half6 =
        gPairUnitSpriteTable[(entry + ((unit->u.bro.flags.bytes.b359 >> 5) << 1)) + 1];
    if (last != 0)
    {
        owner->gfxState = 0;
        ((struct Bit0Only *)&owner->state246.byte)->b0 = 1;
    }
    else
    {
        unit->u.bro.counter++;
    }
}

/* Makes one brother of the pair jump (state 0x3E, like pair_sub_jump_state_3e without the block check):
   stops the pair's movement, sets flags210 bits 1-2 and flags351 bit 6, clears field23B and
   mode352 bit 6, puts stateWord214 in mode 4, takes object id 0x1044 (the jump) with sprite mode 1
   and plays sound 0x38. */
void setup_sub_unit(struct Room *obj, struct FieldObj *brother)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    ((struct Bits35B *)&brother->u.bro.flags.bytes.b35B)->bit4 = 0;
    brother->flags.bits.unk210_1 = 1;
    brother->flags.bits.passesLedges = 1;
    brother->action = 0x3E;
    ((struct Bits352 *)&brother->u.bro.touch.bytes.b351)->bit6 = 1;
    brother->spriteOfsY = 0;
    ((struct Bits352 *)&brother->u.bro.touch.bytes.b352)->bit6 = 0;
    ((struct StateLo3 *)&brother->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)brother, 0x1044);
    ((struct PairSprite *)brother->sprite)->flags12.bits.mode = 1;
    set_slot_value(0x38, -1);
}

struct Flag351Bits
{
    u8 lo6 : 6;
    u8 b6 : 1;
    u8 rest : 1;
};

struct SubTable80
{
    s16 off0;
    u8 filler2[2];
    void (*func4)(void *, u32);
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
void set_unit_table_flags(struct Room *obj, struct FieldObj *unit)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (gUnitStatusIdTable[i] == unit->spriteKind)
        {
            unit->u.bro.flags.bytes.b359 =
                (i << UNIT_STATUS_INDEX_SHIFT) | (unit->u.bro.flags.bytes.b359 & UNIT_STATUS_LOW_MASK);
            break;
        }
    }
    update_pair_facing((struct FollowObj *)obj, 1, 1);

    ((struct StateLo3 *)&unit->flags.bytes.b214)->lo3 = 0;
    unit->action = 0x6B;
    ((struct Flag351Bits *)&unit->u.bro.touch.bytes.b351)->b6 = 1;
    unit->spriteOfsY = 0;
    if (unit->u.bro.flags.bytes.b358 & UNIT_HAS_LINKED_PART)
    {
        unit->u.bro.partner->action = 0x6B;
        ((struct Flag351Bits *)&unit->u.bro.partner->u.bro.touch.bytes.b351)->b6 = 1;
        unit->u.bro.partner->spriteOfsY = 0;
    }
    unit->u.bro.counter = 0;
    set_slot_value(0x4A, -1); /* plays sound 0x4A */
}

/*
 * Makes the unit jump: updates the pair's facing, puts the unit (and its linked part) into state
 * 0x48 with flags351 bit 6, sets its id to 0x1002, starts a 24-pixel jump (gravity 0x75) at the
 * pair's speed, calls the unit's method at table338 + 0x38 with 1, copies the pair's frame
 * (fieldFB / 8) to the unit's control block and plays sound 0x46.
 */
void setup_unit_move(struct Room *obj, struct FieldObj *unit)
{
    struct PairVtbl *table;
    void *self;
    void (*method)(void *, u32);

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    unit->action = 0x48;
    ((struct Flag351Bits *)&unit->u.bro.touch.bytes.b351)->b6 = 1;
    unit->spriteOfsY = 0;
    if (unit->u.bro.flags.bytes.b358 & UNIT_HAS_LINKED_PART)
    {
        unit->u.bro.partner->action = 0x48;
        ((struct Flag351Bits *)&unit->u.bro.partner->u.bro.touch.bytes.b351)->b6 = 1;
        unit->u.bro.partner->spriteOfsY = 0;
    }
    obj_set_id((struct FieldObj *)unit, 0x1002);
    motion_obj_set_move_target((struct FieldObj *)unit, 0x18, 0x75, obj->move100);
    table = (struct PairVtbl *)((u8 *)unit->klass);
    self = (u8 *)unit + table->step38.offset;
    method = table->step38.fn;
    method(self, 1);
    unit->spriteOfsY = 0;
    obj_setup_aux_1045((struct FieldObj *)unit);
    ((struct PairSprite *)unit->u.bro.attached)->prio20 = obj->flagsFB >> 3;
    set_slot_value(0x46, -1); /* plays sound 0x46 */
}

/* Starts the pair's move 0x58: both subs take state 0x58 and flag bit 6 and clear field23B, the
 * lead sub is sent to the move target (0x18, 0x75) at the pair's speed and its motion method runs,
 * then the animation frame is set from fieldFB and sound 0x46 plays. */
void setup_pair_move_58(struct Room *obj)
{
    u8 zero;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    {
        struct FieldObj *b = obj->subB;
        struct FieldObj *a = obj->subA;

        zero = 0;
        a->action = 0x58;
        b->action = 0x58;
    }
    {
        struct FieldObj *b = obj->subB;
        struct FieldObj *a = obj->subA;

        ((struct Flag351Bits *)&a->u.bro.touch.bytes.b351)->b6 = 1;
        ((struct Flag351Bits *)&b->u.bro.touch.bytes.b351)->b6 = 1;
    }
    {
        struct FieldObj *b = obj->subB;
        struct FieldObj *a = obj->subA;

        a->spriteOfsY = zero;
        b->spriteOfsY = zero;
    }
    obj_set_id((struct FieldObj *)obj->subA, 0x1002);
    motion_obj_set_move_target((struct FieldObj *)obj->subA, 0x18, 0x75, obj->move100);
    {
        struct PairVtbl *table = (struct PairVtbl *)((u8 *)obj->subA->klass);
        u8 *self = (u8 *)obj->subA + table->step38.offset;
        void (*method)(void *, u32) = table->step38.fn;
        method(self, 1);
    }
    *(u32 *)&obj->flags208 &= 0xFFFE7FFF;
    obj_setup_aux_1045((struct FieldObj *)obj->subA);
    ((struct PairSprite *)obj->subA->u.bro.attached)->prio20 = obj->flagsFB >> 3;
    set_slot_value(0x46, -1);
}

/*
 * Puts the unit into state 0x3A: updates the pair's facing, sets flags351 bit 6, clears field23B,
 * sets the low state bits to 4 and the unit's id to 0x1030, copies the pair's frame (fieldFB / 8)
 * to the unit's sprite and field239, sets up the pair's first OAM block (4) for unit A, sets
 * field355 to 0x46 and plays sound 0x56.
 */
void init_sub_unit_table(struct Room *obj, struct FieldObj *unit)
{
    struct PairSprite *sprite;
    u8 frame;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    unit->action = 0x3A;
    ((struct Flag351Bits *)&unit->u.bro.touch.bytes.b351)->b6 = 1;
    unit->spriteOfsY = 0;
    ((struct StateLo3 *)&unit->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)unit, 0x1030);
    sprite = ((struct PairSprite *)unit->sprite);
    frame = obj->flagsFB >> 3;
    sprite->prio20 = frame;
    unit->animSpeed = frame;
    obj_init_from_table(obj->heapBufs[0], 4, (struct TileObj *)obj->subA, 0);
    unit->u.bro.counter = 0x46;
    set_slot_value(0x56, -1); /* plays sound 0x56 */
}

/*
 * Puts the unit (and its linked part) into state 0xF and releases the pair's 8 OAM blocks, then
 * sets the unit's id to 0x1001 (group54 == 0) or 0x1002, resets its sprite scale to 1.0 (0x100),
 * clears field23B, calls the unit's method at table338 + 0x80 with 1 and plays sound 0x49.
 */
void release_unit(struct Room *obj, struct FieldObj *unit)
{
    s32 i;
    s32 id;
    struct PairSprite *sprite;

    unit->action = 0xF;
    if (unit->u.bro.flags.bytes.b358 & UNIT_HAS_LINKED_PART)
        unit->u.bro.partner->action = 0xF;
    for (i = 0; i < 8; i++)
        obj_release_oam(obj->heapBufs[i]);
    if (unit->index == 0)
        id = 0x1001;
    else
        id = 0x1002;
    obj_set_id((struct FieldObj *)unit, id);
    sprite = ((struct PairSprite *)unit->sprite);
    sprite->half6 = 0x100; /* scale 1.0 */
    sprite->half4 = 0x100;
    unit->spriteOfsY = 0;
    {
        struct SubTable80 *method = (struct SubTable80 *)(((u8 *)unit->klass) + 0x80);
        u8 *self = (u8 *)unit + method->off0;
        method->func4(self, 1);
    }
    set_slot_value(0x49, -1); /* plays sound 0x49 */
}
