/* How each technique is broken off when a battle begins. */

#include "global.h"
#include "field/bro_sounds.h"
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
#include "struct/bro_sprite.h"

extern const u8 gRegrowSteps[];
extern const u16 gRegrowSizes[];

/* One frame of growing again before a battle: gRegrowSteps names the size for every four frames. */
void bro_step_regrow(struct Room *owner, struct FieldObj *unit)
{
    u8 step = gRegrowSteps[unit->u.bro.counter / 4];
    u32 last = step & 0x80;
    u8 recA = unit->sprite->anim;
    u8 recB = unit->sprite->frame;
    u32 entry = step & 0x7F;
    bro_set_sprite(unit, gRegrowSizes[entry + (unit->u.bro.statusIndex << 1)]);
    sprite_set_anim(unit->sprite, recA, recB, NULL, 0);
    unit->sprite->scaleY = gRegrowSizes[(entry + (unit->u.bro.statusIndex << 1)) + 1];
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
    bros_stop(obj, 1, 1);
    brother->u.bro.underground = 0;
    brother->passesHardFloor = 1;
    brother->passesLedges = 1;
    brother->action = BRO_DIG_OUT;
    brother->u.bro.busy = 1;
    brother->spriteOfsY = 0;
    brother->u.bro.drawnBelowAll = 0;
    brother->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(brother, BRO_SPRITE_LUIGI_DIG_OUT);
    brother->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    play_sound(SOUND_DIG, -1);
}

extern const u16 gMiniMarioSprites[]; /* 5 ids; a unit's position in it goes in the unit's status */

/* Mini Mario begins to grow. */
void bro_regrow_for_battle(struct Room *obj, struct FieldObj *unit)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (gMiniMarioSprites[i] == unit->spriteKind)
        {
            unit->u.bro.statusIndex = i;
            break;
        }
    }
    bros_stop(obj, 1, 1);

    unit->state = OBJ_STATE_STILL;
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
    play_sound(SOUND_GROW, -1);
}

/* The bro jumps out of his barrel, which breaks. */
void bro_break_barrel_for_battle(struct Room *obj, struct FieldObj *unit)
{
    bros_stop(obj, 1, 1);
    unit->action = BRO_BARREL_BREAK;
    unit->u.bro.busy = 1;
    unit->spriteOfsY = 0;
    if (unit->u.bro.joined)
    {
        unit->u.bro.partner->action = BRO_BARREL_BREAK;
        unit->u.bro.partner->u.bro.busy = 1;
        unit->u.bro.partner->spriteOfsY = 0;
    }
    bro_set_sprite(unit, BRO_SPRITE_LUIGI);
    obj_jump_to_height(unit, 0x18, 0x75, obj->walkSpeed);
    OBJ_CALL(unit, syncFacing, 1);
    unit->spriteOfsY = 0;
    bro_attach_barrel_debris(unit);
    unit->u.bro.attached->animSpeed = obj->animSpeed;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* The same while the other stands on it. */
void bros_break_barrel_for_battle(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    obj->back->action = obj->front->action = BRO_BARREL_BATTLE;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->spriteOfsY = obj->front->spriteOfsY = 0;
    bro_set_sprite(obj->front, BRO_SPRITE_LUIGI);
    obj_jump_to_height(obj->front, 0x18, 0x75, obj->walkSpeed);
    OBJ_CALL(obj->front, syncFacing, 1);
    obj->drawnInFront = 0;
    bro_attach_barrel_debris(obj->front);
    obj->front->u.bro.attached->animSpeed = obj->animSpeed;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* Mario spits the water out. */
void bro_spit_out_for_battle(struct Room *obj, struct FieldObj *unit)
{
    bros_stop(obj, 1, 1);
    unit->action = BRO_SPIT_ALL;
    unit->u.bro.busy = 1;
    unit->spriteOfsY = 0;
    unit->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(unit, BRO_SPRITE_MARIO_SPIT);
    unit->animSpeed = unit->sprite->animSpeed = obj->animSpeed;
    shot_start(obj->shots[0], 4, obj->front, 0);
    unit->u.bro.counter = 0x46;
    play_sound(SOUND_SPRAY, -1);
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
        shot_end(obj->shots[i]);
    if (unit->index == 0)
        id = BRO_SPRITE_MARIO;
    else
        id = BRO_SPRITE_LUIGI;
    bro_set_sprite(unit, id);
    sprite = unit->sprite;
    sprite->scaleY = 0x100; /* scale 1.0 */
    sprite->scaleX = 0x100;
    unit->spriteOfsY = 0;
    OBJ_CALL(unit, startBlink, 1);
    play_sound(SOUND_DROP_TECHNIQUE, -1);
}
