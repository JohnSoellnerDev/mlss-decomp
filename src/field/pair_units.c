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

/* One frame of growing again before a battle: gPairUnitStepTable names the size for every four frames. */
void bro_step_regrow(struct Room *owner, struct FieldObj *unit)
{
    u8 step = gPairUnitStepTable[unit->u.bro.counter / 4];
    u32 last = step & 0x80;
    u8 recA = unit->sprite->anim;
    u8 recB = unit->sprite->frame;
    u32 entry = step & 0x7F;
    bro_set_sprite(unit, gPairUnitSpriteTable[entry + (unit->u.bro.statusIndex << 1)]);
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

/* The buried bro jumps out of the ground. */
void bro_dig_out_for_battle(struct Room *obj, struct FieldObj *brother)
{
    update_pair_facing(obj, 1, 1);
    brother->u.bro.underground = 0;
    brother->passesHardFloor = 1;
    brother->passesLedges = 1;
    brother->action = BRO_DIG_OUT;
    brother->u.bro.busy = 1;
    brother->spriteOfsY = 0;
    brother->u.bro.drawnBelowAll = 0;
    brother->state = 4;
    bro_set_sprite(brother, 0x1044);
    brother->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    play_sound(0x38, -1);
}

extern const u16 gUnitStatusIdTable[]; /* 5 ids; a unit's position in it goes in the unit's status */

/* Mini Mario begins to grow. */
void bro_regrow_for_battle(struct Room *obj, struct FieldObj *unit)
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
    unit->action = BRO_MINI_BATTLE;
    unit->u.bro.busy = 1;
    unit->spriteOfsY = 0;
    if (unit->u.bro.joined)
    {
        unit->u.bro.partner->action = BRO_MINI_BATTLE;
        unit->u.bro.partner->u.bro.busy = 1;
        unit->u.bro.partner->spriteOfsY = 0;
    }
    unit->u.bro.counter = 0;
    play_sound(0x4A, -1); /* plays sound 0x4A */
}

/* The bro jumps out of his barrel, which breaks. */
void bro_break_barrel_for_battle(struct Room *obj, struct FieldObj *unit)
{
    update_pair_facing(obj, 1, 1);
    unit->action = BRO_BARREL_BREAK;
    unit->u.bro.busy = 1;
    unit->spriteOfsY = 0;
    if (unit->u.bro.joined)
    {
        unit->u.bro.partner->action = BRO_BARREL_BREAK;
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

/* The same while the other stands on it. */
void bros_break_barrel_for_battle(struct Room *obj)
{
    update_pair_facing(obj, 1, 1);
    obj->subB->action = obj->subA->action = BRO_BARREL_BATTLE;
    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->spriteOfsY = obj->subA->spriteOfsY = 0;
    bro_set_sprite(obj->subA, 0x1002);
    motion_obj_set_move_target(obj->subA, 0x18, 0x75, obj->move100);
    OBJ_CALL(obj->subA, syncFacing, 1);
    obj->frontBro = 0;
    bro_attach_barrel_debris(obj->subA);
    obj->subA->u.bro.attached->animSpeed = obj->animSpeed;
    play_sound(0x46, -1);
}

/* Mario spits the water out. */
void bro_spit_out_for_battle(struct Room *obj, struct FieldObj *unit)
{
    update_pair_facing(obj, 1, 1);
    unit->action = BRO_SPIT_ALL;
    unit->u.bro.busy = 1;
    unit->spriteOfsY = 0;
    unit->state = 4;
    bro_set_sprite(unit, 0x1030);
    unit->animSpeed = unit->sprite->animSpeed = obj->animSpeed;
    obj_init_from_table(obj->shots[0], 4, obj->subA, 0);
    unit->u.bro.counter = 0x46;
    play_sound(0x56, -1); /* plays sound 0x56 */
}

/* Any other technique: the bro just looks normal again and blinks. */
void bro_drop_technique(struct Room *obj, struct FieldObj *unit)
{
    s32 i;
    s32 id;
    struct Sprite *sprite;

    unit->action = BRO_BLINK;
    if (unit->u.bro.joined)
        unit->u.bro.partner->action = BRO_BLINK;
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
