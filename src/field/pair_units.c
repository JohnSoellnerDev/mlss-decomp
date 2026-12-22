/* Pair unit setup: scripted poses, unit jumps and moves, and release of a unit's OAM blocks. */

#include "global.h"
#include "struct/room.h"
#include "field/obj_flags.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "system/agb_main.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "field/obj_motion.h"
#include "struct/vtable.h"
#include "struct/task.h"
#include "field/pair_units.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

extern const u8 gPairUnitStepTable[];
extern const u16 gPairUnitSpriteTable[];

/* One frame of a scripted pose on `unit`: counter / 4 picks a step of the byte script gPairUnitStepTable. The
 * step's low 7 bits index the (object id, sprite scaleY) pairs of gPairUnitSpriteTable, moved on one pair for
 * each variant; the unit takes that id, its sprite reloads its record and gets the scale. A step with bit 7
 * set is the last one: it clears owner->gfxState and sets owner->resetsAction; otherwise the counter goes on. */
void pair_sub_load_record(struct Room *owner, struct FieldObj *unit)
{
    u8 step = gPairUnitStepTable[unit->u.bro.counter / 4];
    u32 last = step & 0x80;
    u8 recA = unit->sprite->anim;
    u8 recB = unit->sprite->frame;
    u32 entry = step & 0x7F;
    u16 id = gPairUnitSpriteTable[entry + (unit->u.bro.statusIndex << 1)];
    bro_set_sprite(unit, id);
    obj_load_record(unit->sprite, recA, recB, NULL, 0);
    unit->sprite->scaleY = gPairUnitSpriteTable[(entry + (unit->u.bro.statusIndex << 1)) + 1];
    if (last != 0)
    {
        owner->gfxState = 0;
        owner->resetsAction = 1;
    }
    else
    {
        unit->u.bro.counter++;
    }
}

/* Makes one brother of the pair jump (state 0x3E, like pair_sub_jump_state_3e without the block check): stops
 * the pair's movement, lets the brother pass hard floors and ledges, puts it in state 4, takes object id
 * 0x1044 (the jump) with sprite mode 1 and plays sound 0x38. */
void setup_sub_unit(struct Room *obj, struct FieldObj *brother)
{
    update_pair_facing(obj, 1, 1);
    brother->u.bro.underground = 0;
    brother->passesHardFloor = 1;
    brother->passesLedges = 1;
    brother->action = 0x3E;
    brother->u.bro.busy = 1;
    brother->spriteOfsY = 0;
    brother->u.bro.drawnBelowAll = 0;
    brother->state = 4;
    bro_set_sprite(brother, 0x1044);
    brother->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    play_sound(0x38, -1);
}

extern const u16 gUnitStatusIdTable[]; /* 5 ids; a unit's position in it goes in the unit's status */

/*
 * Puts the unit into state 0x6B: stores where its spriteKind sits in gUnitStatusIdTable (unchanged if it
 * isn't there), updates the pair's facing, clears the low state bits, sets state 0x6B with busy on the unit
 * and its linked part, clears counter and plays sound 0x4A.
 */
void set_unit_table_flags(struct Room *obj, struct FieldObj *unit)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (gUnitStatusIdTable[i] == unit->spriteKind)
        {
            unit->u.bro.statusIndex = i;
            break;
        }
    }
    update_pair_facing(obj, 1, 1);

    unit->state = 0;
    unit->action = 0x6B;
    unit->u.bro.busy = 1;
    unit->spriteOfsY = 0;
    if (unit->u.bro.joined)
    {
        unit->u.bro.partner->action = 0x6B;
        unit->u.bro.partner->u.bro.busy = 1;
        unit->u.bro.partner->spriteOfsY = 0;
    }
    unit->u.bro.counter = 0;
    play_sound(0x4A, -1); /* plays sound 0x4A */
}

/*
 * Makes the unit jump: updates the pair's facing, puts the unit (and its linked part) into state 0x48 with
 * busy, sets its id to 0x1002, starts a 24-pixel jump (gravity 0x75) at the pair's speed, turns to the pair's
 * facing (syncFacing), copies the pair's animSpeed to the unit's sprite and plays sound 0x46.
 */
void setup_unit_move(struct Room *obj, struct FieldObj *unit)
{
    update_pair_facing(obj, 1, 1);
    unit->action = 0x48;
    unit->u.bro.busy = 1;
    unit->spriteOfsY = 0;
    if (unit->u.bro.joined)
    {
        unit->u.bro.partner->action = 0x48;
        unit->u.bro.partner->u.bro.busy = 1;
        unit->u.bro.partner->spriteOfsY = 0;
    }
    bro_set_sprite(unit, 0x1002);
    motion_obj_set_move_target(unit, 0x18, 0x75, obj->move100);
    OBJ_CALL(unit, syncFacing, 1);
    unit->spriteOfsY = 0;
    bro_attach_barrel_debris(unit);
    unit->u.bro.attached->animSpeed = obj->animSpeed;
    play_sound(0x46, -1); /* plays sound 0x46 */
}

/* Starts the pair's move 0x58: both subs take state 0x58 and flag bit 6 and clear spriteOfsY, the lead sub is
 * sent to the move target (0x18, 0x75) at the pair's speed and its motion method runs, then both sprites get
 * the pair's animSpeed and sound 0x46 plays. */
void setup_pair_move_58(struct Room *obj)
{
    update_pair_facing(obj, 1, 1);
    {
        struct FieldObj *b = obj->subB;
        struct FieldObj *a = obj->subA;

        a->action = 0x58;
        b->action = 0x58;
    }
    {
        struct FieldObj *b = obj->subB;
        struct FieldObj *a = obj->subA;

        a->u.bro.busy = 1;
        b->u.bro.busy = 1;
    }
    {
        struct FieldObj *b = obj->subB;
        struct FieldObj *a = obj->subA;

        a->spriteOfsY = 0;
        b->spriteOfsY = 0;
    }
    bro_set_sprite(obj->subA, 0x1002);
    motion_obj_set_move_target(obj->subA, 0x18, 0x75, obj->move100);
    OBJ_CALL(obj->subA, syncFacing, 1);
    obj->frontBro = 0;
    bro_attach_barrel_debris(obj->subA);
    obj->subA->u.bro.attached->animSpeed = obj->animSpeed;
    play_sound(0x46, -1);
}

/*
 * Puts the unit into state 0x3A: updates the pair's facing, sets busy, clears spriteOfsY, sets the state to 4
 * and the unit's id to 0x1030, copies the pair's animSpeed to the unit and its sprite, sets up the pair's
 * first OAM block (4) for unit A, sets counter to 0x46 and plays sound 0x56.
 */
void init_sub_unit_table(struct Room *obj, struct FieldObj *unit)
{
    struct Sprite *sprite;
    u8 frame;

    update_pair_facing(obj, 1, 1);
    unit->action = 0x3A;
    unit->u.bro.busy = 1;
    unit->spriteOfsY = 0;
    unit->state = 4;
    bro_set_sprite(unit, 0x1030);
    sprite = unit->sprite;
    frame = obj->animSpeed;
    sprite->animSpeed = frame;
    unit->animSpeed = frame;
    obj_init_from_table(obj->shots[0], 4, obj->subA, 0);
    unit->u.bro.counter = 0x46;
    play_sound(0x56, -1); /* plays sound 0x56 */
}

/*
 * Puts the unit (and its linked part) into state 0xF and releases the pair's 8 OAM blocks, then sets the
 * unit's id to 0x1001 (Mario) or 0x1002 (Luigi), resets its sprite scale to 1.0 (0x100), clears spriteOfsY,
 * calls setMotionMode with 1 and plays sound 0x49.
 */
void release_unit(struct Room *obj, struct FieldObj *unit)
{
    s32 i;
    s32 id;
    struct Sprite *sprite;

    unit->action = 0xF;
    if (unit->u.bro.joined)
        unit->u.bro.partner->action = 0xF;
    for (i = 0; i < 8; i++)
        obj_release_oam(obj->shots[i]);
    if (unit->index == 0)
        id = 0x1001;
    else
        id = 0x1002;
    bro_set_sprite(unit, id);
    sprite = unit->sprite;
    sprite->scaleY = 0x100; /* scale 1.0 */
    sprite->scaleX = 0x100;
    unit->spriteOfsY = 0;
    OBJ_CALL(unit, setMotionMode, 1);
    play_sound(0x49, -1); /* plays sound 0x49 */
}
