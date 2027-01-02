/* Attacks of the Lakipea, which throws an egg that turns into a Sharpea, or a plain one. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/lakipea.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/enemy_id.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* the attacker of an egg, and the egg itself */
enum EggWork
{
    EGG_DELAY,
    EGG_SLOT = 2, /* the enemy slot for the Sharpea in the egg, -1 none is free */
    EGG_DONE      /* set in the thrower when the egg is gone */
};

/* It dives into its cloud for an egg. The leaf on its head sticks out meanwhile and shows whom it aims at. */
enum LakipeaAction
{
    LAKIPEA_DIVES_FOR_MARIO = 2,
    LAKIPEA_HIDES_FOR_MARIO = 3,
    LAKIPEA_COMES_UP_FOR_MARIO = 4,
    LAKIPEA_THROWS_AT_MARIO = 5,
    LAKIPEA_DIVES_FOR_LUIGI = 6,
    LAKIPEA_HIDES_FOR_LUIGI = 7,
    LAKIPEA_COMES_UP_FOR_LUIGI = 8,
    LAKIPEA_THROWS_AT_LUIGI = 9
};

#define SPRITE_SHARPEA_EGG        0x4070 /* a Sharpea that has curled up */
#define SHARPEA_EGG_SPINS         2
#define EFFECT_SHARPEA_EGG_BREAKS 0xC6E /* dust */

static void hatching_egg_first_hop(Actor *obj);
static void hatching_egg_second_hop(Actor *obj);
static void hatched_sharpea_run(Actor *obj);
static void hatched_sharpea_back_off(Actor *obj);
static void plain_egg_first_hop(Actor *obj);
static void plain_egg_second_hop(Actor *obj);
static void plain_egg_third_hop(Actor *obj);

static s32 lakipea_egg_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void lakipea_egg_fall(Actor *obj);
static void lakipea_throw_hatching(Actor *obj);
static void lakipea_throw_hatching_look(Actor *obj);
static void lakipea_throw_hatching_raise(Actor *obj);
static void lakipea_throw_hatching_swing(Actor *obj);
static void lakipea_throw_hatching_end(Actor *obj);

static void hatched_sharpea_uncurl(Actor *obj);
static void hatched_sharpea_hop(Actor *obj);
static void lakipea_throw_plain(Actor *obj);
static void lakipea_throw_plain_look(Actor *obj);
static void lakipea_throw_plain_raise(Actor *obj);
static void lakipea_throw_plain_swing(Actor *obj);
static void lakipea_throw_plain_end(Actor *obj);

/* The egg spins and can be hit with the hammer */
static void egg_throw(Actor *egg, Actor *obj)
{
    egg->onEnd = actor_end_attack;
    egg->attack = obj->attack;
    egg->target = obj->target;
    contact_list_add_enemy(egg);

    egg->handlers[CONTACT_HAMMER] = lakipea_egg_hit_by_hammer;

    /* the attack's own values go on with it (Actor.work) */
    egg->work[0] = obj->work[0];
    egg->work[1] = obj->work[1];
    egg->work[2] = obj->work[2];
    egg->work[3] = obj->work[3];
    egg->drawGroup = -1;
    sprite_set_action(egg, SHARPEA_EGG_SPINS, SAME_SPRITE, 0);
    egg->ground = obj->target->part->homeZ;
}

/* ==========================================================================
 * Lakipea throws the eggs
 * ========================================================================== */

/* Lakipea throws an egg at the hero once its throwing animation is over; a Sharpea may hatch where it
 * lands. */
static void lakipea_throw_hatching_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        Actor *child =
            actor_spawn(obj->part, SPRITE_SHARPEA_EGG, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL + 12, obj->sprite->flipX, 1);

        /* the egg is the child of Lakipea */
        obj->child = child;
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;
        child->state = hatching_egg_first_hop;

        /* the egg is thrown in a high arc toward the hero */
        egg_throw(child, obj);
        child->dhStep =
            jump_velocity(&child->dx, &child->dy, &child->dh, (obj->target->part->homeX - child->baseX) / 3,
                          (obj->target->part->homeY - child->baseY) / 3, child->ground - child->baseZ,
                          60 * ONE_PIXEL, Q8(4.8), Q8(0.99), NULL);

        /* Lakipea no longer hurts while it throws */
        obj->attack = NULL;
        sprite_set_action(
            obj, (obj->target->part->id == PART_ID_MARIO) ? LAKIPEA_THROWS_AT_MARIO : LAKIPEA_THROWS_AT_LUIGI,
            SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = lakipea_throw_hatching_end;
    }
}

static void hatching_egg_first_hop(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->pos.z <= obj->ground)
    {
        /* An egg lands and hops on, half of the way to the hero. */
        obj->pos.z = obj->ground;
        play_sound(SE_LANDING, -1);
        ActorPart *ownerPart = obj->target->part;
        obj->ground = ownerPart->homeZ;

        s32 halfX = (ownerPart->homeX - obj->baseX) / 2;
        s32 halfY = (ownerPart->homeY - obj->baseY) / 2;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, halfX, halfY, obj->ground - obj->baseZ,
                                    20 * ONE_PIXEL, Q8(4.8), Q8(0.99), NULL);
        obj->state = hatching_egg_second_hop;
    }
}

static void hatching_egg_second_hop(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        ActorPart *spawned = place_part_by_layout(obj->work[EGG_SLOT], ENEMY_SHARPEA, 1);
        enemy_start_attack(&spawned->body, obj->target, 0);
        spawned->hadTurn = 1;
        sprite_set_action(&spawned->body, SHARPEA_STANDS, OWN_SPRITE, 0);

        spawned->body.pos.x = obj->pos.x;
        spawned->body.pos.y = obj->pos.y;
        spawned->body.pos.z = obj->pos.z;
        spawned->body.state = hatched_sharpea_uncurl;
        obj->part->body.work[EGG_DONE] = 1;
        actor_release(obj);
    }
}

static void hatched_sharpea_hopping(Actor *obj)
{
    obj->dx = obj->dx * 260 / 256;
    obj->dy = obj->dy * 260 / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        obj->timer = obj->work[ARG_DELAY];
        actor_play_timed(obj, SHARPEA_HOPS, 0);
        obj->savedState = hatched_sharpea_run;
    }
}

static void hatched_sharpea_run(Actor *obj)
{
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->target->part->homeZ;
    obj->targetZ = obj->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = Q8(2.0);
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, SHARPEA_CHARGES, SAME_SPRITE, 0);
    obj->timer = 16;
    obj->state = hatched_sharpea_back_off;
}

static void hatched_sharpea_back_off(Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        obj->targetX = obj->baseX + 40 * ONE_PIXEL;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(4.0);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, SHARPEA_BACKS_OFF, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* Lakipea throws an egg that does not hatch, once its throwing animation is over. */
static void lakipea_throw_plain_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        Actor *child =
            actor_spawn(obj->part, SPRITE_SHARPEA_EGG, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL + 12, obj->sprite->flipX, 1);

        obj->child = child;
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;
        child->state = plain_egg_first_hop;

        /* the egg is thrown toward the hero */
        egg_throw(child, obj);
        child->dhStep =
            jump_velocity(&child->dx, &child->dy, &child->dh, (obj->target->part->homeX - child->baseX) / 3,
                          (obj->target->part->homeY - child->baseY) / 3, obj->ground - child->baseZ,
                          60 * ONE_PIXEL, Q8(4.8), Q8(0.99), NULL);

        obj->attack = NULL;
        sprite_set_action(
            obj, (obj->target->part->id == PART_ID_MARIO) ? LAKIPEA_THROWS_AT_MARIO : LAKIPEA_THROWS_AT_LUIGI,
            SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = lakipea_throw_plain_end;
    }
}

static void plain_egg_first_hop(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->pos.z <= obj->ground)
    {
        /* An egg lands and hops on, half of the way to the hero. */
        obj->pos.z = obj->ground;
        play_sound(SE_LANDING, -1);
        ActorPart *ownerPart = obj->target->part;
        obj->ground = ownerPart->homeZ;

        s32 halfX = (ownerPart->homeX - obj->baseX) / 2;
        s32 halfY = (ownerPart->homeY - obj->baseY) / 2;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, halfX, halfY, obj->ground - obj->baseZ,
                                    40 * ONE_PIXEL, Q8(4.8), Q8(0.99), NULL);
        obj->part->body.work[EGG_DONE] = 1;
        obj->state = plain_egg_second_hop;
    }
}

static void plain_egg_second_hop(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->pos.z <= obj->ground)
    {
        s32 targetH;

        obj->pos.z = obj->ground;
        ActorPart *target = obj->target->part;
        obj->ground = targetH = target->homeZ;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, target->homeX - obj->baseX,
                                    target->homeY - obj->baseY, targetH - obj->baseZ, 20 * ONE_PIXEL, Q8(4.8),
                                    Q8(0.99), NULL);
        obj->state = plain_egg_third_hop;
    }
}

static void plain_egg_third_hop(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        effect_spawn_at(EFFECT_SHARPEA_EGG_BREAKS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj->target);
        play_sound(SE_SHOT_BURST, -1);
        actor_release(obj);
    }
}

/* ==========================================================================
 * Where the egg lands
 * ========================================================================== */

/* If there is room for another enemy, a Sharpea hatches where the egg lands; else the egg flies on at the
 * hero. */
bool lakipea_throw_egg(Actor *obj)
{
    obj->work[EGG_SLOT] = find_enemy_slot(ENEMY_SHARPEA);

    if (obj->work[EGG_SLOT] >= 0)
        obj->state = lakipea_throw_hatching;
    else
        obj->state = lakipea_throw_plain;

    return true;
}

u32 lakipea_throw_hatching_start(Actor *obj)
{
    obj->state = lakipea_throw_hatching;
    return 1;
}

u32 lakipea_throw_plain_start(Actor *obj)
{
    obj->state = lakipea_throw_plain;
    return 1;
}

static s32 lakipea_egg_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 result = hammer_contact_check(obj, partner, face);

    if (result == CONTACT_PARRIED)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        obj->state = lakipea_egg_fall;
        sprite_set_action(obj, REST_ACTION, SAME_SPRITE, 0);
    }

    return result;
}

/* A shot that a hammer knocked back falls until it is off the screen. */
static void lakipea_egg_fall(Actor *obj)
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

static void lakipea_throw_hatching(Actor *obj)
{
    if (!is_unpacking())
        obj->state = lakipea_throw_hatching_look;
}

static void lakipea_throw_hatching_look(Actor *obj)
{
    sprite_set_action(
        obj, obj->target->part->id == PART_ID_MARIO ? LAKIPEA_DIVES_FOR_MARIO : LAKIPEA_DIVES_FOR_LUIGI,
        SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = lakipea_throw_hatching_raise;
}

static void lakipea_throw_hatching_raise(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(
            obj, obj->target->part->id == PART_ID_MARIO ? LAKIPEA_HIDES_FOR_MARIO : LAKIPEA_HIDES_FOR_LUIGI,
            SAME_SPRITE, 0);
        obj->timer = 24;
        obj->state = lakipea_throw_hatching_swing;
    }
}

static void lakipea_throw_hatching_swing(Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj,
                          obj->target->part->id == PART_ID_MARIO ? LAKIPEA_COMES_UP_FOR_MARIO
                                                                 : LAKIPEA_COMES_UP_FOR_LUIGI,
                          SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = lakipea_throw_hatching_release;
    }
}

static void lakipea_throw_hatching_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

static void hatched_sharpea_uncurl(Actor *obj)
{
    contact_list_add_enemy(obj);
    sprite_set_action(obj, SHARPEA_UNCURLS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = hatched_sharpea_hop;
}

static void hatched_sharpea_hop(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        s32 targetH;

        obj->ground = targetH = obj->part->homeZ;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, targetH - obj->baseZ, 20 * ONE_PIXEL,
                                    Q8(4.8), 260, NULL);
        sprite_set_action(obj, SHARPEA_HOPS, SAME_SPRITE, 0);
        obj->state = hatched_sharpea_hopping;
    }
}

static void lakipea_throw_plain(Actor *obj)
{
    if (!is_unpacking())
        obj->state = lakipea_throw_plain_look;
}

static void lakipea_throw_plain_look(Actor *obj)
{
    sprite_set_action(
        obj, obj->target->part->id == PART_ID_MARIO ? LAKIPEA_DIVES_FOR_MARIO : LAKIPEA_DIVES_FOR_LUIGI,
        SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = lakipea_throw_plain_raise;
}

static void lakipea_throw_plain_raise(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(
            obj, obj->target->part->id == PART_ID_MARIO ? LAKIPEA_HIDES_FOR_MARIO : LAKIPEA_HIDES_FOR_LUIGI,
            SAME_SPRITE, 0);
        obj->timer = 24;
        obj->state = lakipea_throw_plain_swing;
    }
}

static void lakipea_throw_plain_swing(Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj,
                          obj->target->part->id == PART_ID_MARIO ? LAKIPEA_COMES_UP_FOR_MARIO
                                                                 : LAKIPEA_COMES_UP_FOR_LUIGI,
                          SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = lakipea_throw_plain_release;
    }
}

static void lakipea_throw_plain_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}
