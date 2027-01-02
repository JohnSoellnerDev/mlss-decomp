/* Attacks of the Hammer Bro. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/hammer_bro.h"
#include "battle/enemies/shot.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum HammerBroAction
{
    HAMMER_BRO_WINDS_UP = 2, /* swings the hammer behind his back */
    HAMMER_BRO_THROWS = 3,
    HAMMER_BRO_WINDS_UP_IN_JUMP = 4, /* the pictures are those of 2 and 3 */
    HAMMER_BRO_THROWS_IN_JUMP = 5
};

enum ThrownHammerAction
{
    HAMMER_SPINS = 0
};

static void hammer_fly(Actor *obj);
static void hammer_bro_jump_throw_fall(Actor *obj);
static void jump_hammer_fly(Actor *obj);

static s32 hammer_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void hammer_deflected(Actor *obj);
static void hammer_bro_throw_wind_up(Actor *obj);
static void hammer_bro_throw_swing(Actor *obj);
static void hammer_bro_jump_throw_crouch(Actor *obj);
static void hammer_bro_jump_throw_jump(Actor *obj);
static void hammer_bro_throw_end(Actor *obj);
static void hammer_bro_jump_throw_end(Actor *obj);

/* The hammer flies in an arc to the place of the target */
static void hammer_throw(Actor *hammer, Actor *obj, s32 aimXOfs, s32 aimHOfs)
{
    hammer->onEnd = actor_end_attack;
    hammer->attack = obj->attack;
    hammer->target = obj->target;
    contact_list_add_enemy(hammer);
    hammer->handlers[CONTACT_HAMMER] = hammer_hit_by_hammer;

    /* the attack's own values go on with it (Actor.work) */
    hammer->work[0] = obj->work[0];
    hammer->work[1] = obj->work[1];
    hammer->work[2] = obj->work[2];
    hammer->work[3] = obj->work[3];
    hammer->drawGroup = -1;
    sprite_set_action(hammer, HAMMER_SPINS, SAME_SPRITE, 0);
    hammer->ground = obj->target->part->homeZ;

    ActorPart *target = obj->target->part;
    hammer->dhStep =
        jump_velocity(&hammer->dx, &hammer->dy, &hammer->dh, target->homeX - (hammer->baseX - aimXOfs),
                      target->homeY - hammer->baseY, hammer->ground - (hammer->baseZ - aimHOfs),
                      92 * ONE_PIXEL, Q8(4.4), Q8(1.0), NULL);
}

static void hammer_bro_throw_release(Actor *obj)
{
    s32 aimHOfs = 4;
    s32 aimXOfs = 10;

    if (obj->sprite->animDone)
    {
        /* Lets go of a hammer that flies to the target. */
        Actor *child =
            actor_spawn(obj->part, SPRITE_HAMMER, obj->baseX / ONE_PIXEL - 20, obj->baseY / ONE_PIXEL - 1,
                        obj->baseZ / ONE_PIXEL + 20, obj->sprite->flipX, 1);

        obj->child = child;
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;
        child->state = hammer_fly;
        hammer_throw(child, obj, aimXOfs, aimHOfs);

        obj->attack = NULL;
        sprite_set_action(obj, HAMMER_BRO_THROWS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(SE_ENEMY_THROW, -1);
        obj->state = hammer_bro_throw_end;
    }
}

static void hammer_fly(Actor *obj)
{
    obj->dx = obj->dx * Q8(1.0) / 256;
    obj->dy = obj->dy * Q8(1.0) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        actor_release(obj);
    }
}

/* At the top of the jump. */
static void hammer_bro_jump_throw_release(Actor *obj)
{
    s32 aimHOfs = 4;
    s32 aimXOfs = 10;

    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0)
    {
        /* Lets go of a hammer that flies to the target. */
        Actor *child =
            actor_spawn(obj->part, SPRITE_HAMMER, obj->baseX / ONE_PIXEL - 20, obj->baseY / ONE_PIXEL - 1,
                        obj->baseZ / ONE_PIXEL + 20, obj->sprite->flipX, 1);

        obj->child = child;
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;
        child->state = jump_hammer_fly;
        hammer_throw(child, obj, aimXOfs, aimHOfs);

        obj->attack = NULL;
        sprite_set_action(obj, HAMMER_BRO_THROWS_IN_JUMP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(SE_ENEMY_THROW, -1);
        obj->state = hammer_bro_jump_throw_fall;
    }
}

static void hammer_bro_jump_throw_fall(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->pos.z <= obj->part->homeZ)
    {
        obj->pos.z = obj->part->homeZ;
        obj->state = hammer_bro_jump_throw_end;
    }
}

static void jump_hammer_fly(Actor *obj)
{
    obj->dx = obj->dx * Q8(1.0) / 256;
    obj->dy = obj->dy * Q8(1.0) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        actor_release(obj);
    }
}

u32 hammer_bro_random(Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
        obj->state = hammer_bro_throw_wind_up;
    else
        obj->state = hammer_bro_jump_throw_crouch;

    return 1;
}

bool hammer_bro_throw(Actor *obj)
{
    obj->state = hammer_bro_throw_wind_up;
    return true;
}

bool hammer_bro_jump_throw(Actor *obj)
{
    obj->state = hammer_bro_jump_throw_crouch;
    return true;
}

static s32 hammer_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact == CONTACT_PARRIED)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        obj->state = hammer_deflected;
        sprite_set_action(obj, REST_ACTION, SAME_SPRITE, 0);
    }

    return contact;
}

/* A shot that a hammer knocked back falls until it is off the screen. */
static void hammer_deflected(Actor *obj)
{
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.z = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;

    s32 x = obj->pos.x / ONE_PIXEL;
    s32 y = obj->pos.y / ONE_PIXEL;
    s32 z = obj->pos.z / ONE_PIXEL;
    world_to_screen(&x, &y, &z, 0);

    if (x < -16 || y > 272)
        actor_release(obj);
}

static void hammer_bro_throw_wind_up(Actor *obj)
{
    obj->timer = 48;
    actor_play_timed(obj, HAMMER_BRO_WINDS_UP, 27);
    obj->savedState = hammer_bro_throw_swing;
}

static void hammer_bro_throw_swing(Actor *obj)
{
    sprite_set_action(obj, HAMMER_BRO_WINDS_UP, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = hammer_bro_throw_release;
}

static void hammer_bro_jump_throw_crouch(Actor *obj)
{
    obj->timer = 48;
    actor_play_timed(obj, HAMMER_BRO_WINDS_UP_IN_JUMP, 27);
    obj->savedState = hammer_bro_jump_throw_jump;
}

static void hammer_bro_jump_throw_jump(Actor *obj)
{
    obj->dhStep =
        jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, 20 * ONE_PIXEL, Q8(4.6), Q8(0.99), NULL);
    play_sound(SE_JUMP, -1);
    sprite_set_action(obj, HAMMER_BRO_WINDS_UP_IN_JUMP, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = hammer_bro_jump_throw_release;
}

static void hammer_bro_throw_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

static void hammer_bro_jump_throw_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}
