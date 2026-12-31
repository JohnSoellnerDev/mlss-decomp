/* Attacks of the Piranha Bean: it spits fire, or a Beanish who comes back to it like a boomerang.
 * At the top an attack that nothing uses. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/piranha_bean.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum PiranhaBeanAction
{
    PIRANHA_BEAN_STANDS = 0,
    PIRANHA_BEAN_OPENS_MOUTH = 4,
    PIRANHA_BEAN_HEATS_FIRE = 5, /* it glows in the open mouth */
    PIRANHA_BEAN_LUNGES = 6,
    PIRANHA_BEAN_SPITS_FIRE = 7,
    PIRANHA_BEAN_LOOKS_UP = 8, /* with an open mouth, as in the next one */
    PIRANHA_BEAN_GAPES = 9,
    PIRANHA_BEAN_FETCHES_BEANISH = 10, /* a lump comes up through the stem */
    PIRANHA_BEAN_SPITS_BEANISH = 11,
    PIRANHA_BEAN_SWALLOWS_BEANISH = 13 /* the lump goes down again */
};

enum PiranhaBeanSprite
{
    SPRITE_PIRANHA_BEAN_FIRE = 0x4103,
    SPRITE_PIRANHA_BEAN_BEANISH = 0x4104 /* with fair hair, turns over and over */
};

enum PiranhaBeanEffect
{
    EFFECT_PIRANHA_BEAN_SPITS_FIRE = 0x2177, /* four white sparks, both */
    EFFECT_PIRANHA_BEAN_SPITS_BEANISH = 0x217F
};

static void piranha_bean_spit_start(struct Actor *obj);
static void piranha_bean_spit_aim(struct Actor *obj);
static void piranha_bean_spit_aiming(struct Actor *obj);
static void bean_ball_fly(struct Actor *shot);
static void bean_boomerang_fly(struct Actor *shot);
static void bean_boomerang_bounce(struct Actor *shot);
static void bean_boomerang_return(struct Actor *shot);
static void piranha_bean_boomerang_start(struct Actor *obj);
static void piranha_bean_boomerang_gape(struct Actor *obj);
static void piranha_bean_boomerang_gaping(struct Actor *obj);
static void piranha_bean_spit_end(struct Actor *obj);
static void piranha_bean_boomerang_wait(struct Actor *obj);
static void piranha_bean_boomerang_catch(struct Actor *obj);
static void bean_ball_bounce(struct Actor *obj);

static void piranha_bean_spit_release(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_BEAN_SPITS_FIRE, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_SHOOT, -1);
        effect_spawn_at(EFFECT_PIRANHA_BEAN_SPITS_FIRE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL, obj);

        shot = actor_spawn(obj->part, SPRITE_PIRANHA_BEAN_FIRE, obj->baseX / ONE_PIXEL - 17,
                           obj->baseY / ONE_PIXEL + 5, obj->baseZ / ONE_PIXEL + 23, obj->sprite->flipX, 1);
        obj->child = shot;
        shot->shadow = 1;

        shot->hitOnce = obj->hitOnce;
        shot->skipHurt = obj->skipHurt;
        shot->onEnd = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;

        shot->target->hurt = 0;
        contact_list_add_enemy(shot);

        /* No jump and no hammer stops the shot. (u.dx, dy, dh) is where its way starts. */
        s32 i;

        for (i = 1; i < 4; i++)
            shot->handlers[i] = NULL;

        shot->drawGroup = 3;

        shot->dx = shot->baseX / ONE_PIXEL;
        shot->dy = shot->baseY / ONE_PIXEL;
        shot->dh = shot->baseZ / ONE_PIXEL;

        shot->targetX = obj->target->part->homeX - (shot->dx - 4) * ONE_PIXEL;
        shot->targetY = obj->target->part->homeY - shot->dy * ONE_PIXEL;
        shot->targetZ = 6 * ONE_PIXEL - shot->dh * ONE_PIXEL;

        shot->state = bean_ball_fly;
        obj->state = piranha_bean_spit_end;
    }
}

/* The argument: how long it takes aim, in frames. */
u32 piranha_bean_spit(struct Actor *obj)
{
    obj->state = piranha_bean_spit_start;
    return 1;
}

static void piranha_bean_spit_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, PIRANHA_BEAN_OPENS_MOUTH, SAME_SPRITE, 0);
        obj->state = piranha_bean_spit_aim;
    }
}

static void piranha_bean_spit_aim(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_BEAN_HEATS_FIRE, SAME_SPRITE, 0);
        obj->timer = obj->work[ARG_DELAY];
        play_sound(SE_SEED, -1);
        obj->state = piranha_bean_spit_aiming;
    }
}

static void piranha_bean_spit_aiming(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, PIRANHA_BEAN_LUNGES, SAME_SPRITE, 0);
        obj->state = piranha_bean_spit_release;
    }
}

static void piranha_bean_boomerang_release(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_BEAN_SPITS_BEANISH, SAME_SPRITE, 0);
        play_sound(SE_LIFT_OFF, -1);
        effect_spawn_at(EFFECT_PIRANHA_BEAN_SPITS_BEANISH, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL, obj);

        shot = actor_spawn(obj->part, SPRITE_PIRANHA_BEAN_BEANISH, obj->baseX / ONE_PIXEL - 24,
                           obj->baseY / ONE_PIXEL + 5, obj->baseZ / ONE_PIXEL + 29, obj->sprite->flipX, 1);
        obj->child = shot;
        shot->shadow = 1;

        shot->hitOnce = obj->hitOnce;
        shot->skipHurt = obj->skipHurt;
        shot->onEnd = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;

        contact_list_add_enemy(shot);

        /* No jump and no hammer stops the shot. (u.dx, dy, dh) is where its way starts. */
        s32 i;

        for (i = 1; i < 4; i++)
            shot->handlers[i] = NULL;

        shot->drawGroup = 3;

        shot->dx = shot->baseX / ONE_PIXEL;
        shot->dy = shot->baseY / ONE_PIXEL;
        shot->dh = shot->baseZ / ONE_PIXEL;

        shot->targetX = obj->target->part->homeX - shot->dx * ONE_PIXEL;
        shot->targetY = obj->target->part->homeY - shot->dy * ONE_PIXEL;
        shot->targetZ = 6 * ONE_PIXEL - shot->dh * ONE_PIXEL;

        shot->state = bean_boomerang_fly;
        obj->state = piranha_bean_boomerang_wait;
    }
}

static void bean_ball_fly(struct Actor *shot)
{
    shot->sprite->rotation += 0x1200;
    shot->pos.x -= 4 * ONE_PIXEL;
    shot->pos.y =
        ((shot->pos.x - shot->dx * ONE_PIXEL) * shot->targetY) / shot->targetX + shot->dy * ONE_PIXEL;
    shot->pos.z =
        ((shot->pos.x - shot->dx * ONE_PIXEL) * shot->targetZ) / shot->targetX + shot->dh * ONE_PIXEL;

    if (shot->pos.x < shot->dx * ONE_PIXEL + shot->targetX)
    {
        play_sound(SE_SHOT_BURST, -1);
        shot->dhStep = jump_velocity(&shot->dx, &shot->dy, &shot->dh, -200 * ONE_PIXEL,
                                     -(shot->targetY * (200 * ONE_PIXEL)) / shot->targetX, 0, 48 * ONE_PIXEL,
                                     0x400, 0x100, NULL);
        shot->state = bean_ball_bounce;
    }
}

static void bean_boomerang_fly(struct Actor *shot)
{
    shot->sprite->rotation += 0x1000;
    shot->pos.x -= 0x280;
    shot->pos.y =
        ((shot->pos.x - shot->dx * ONE_PIXEL) * shot->targetY) / shot->targetX + shot->dy * ONE_PIXEL;

    shot->pos.z =
        ((shot->pos.x - shot->dx * ONE_PIXEL) * shot->targetZ) / shot->targetX + shot->dh * ONE_PIXEL;
    if (shot->pos.z < 6 * ONE_PIXEL)
    {
        shot->dhStep = jump_velocity(&shot->dx, &shot->dy, &shot->dh, -160 * ONE_PIXEL,
                                     -(shot->targetY * (160 * ONE_PIXEL)) / shot->targetX, 0, 56 * ONE_PIXEL,
                                     0x280, 0x100, NULL);
        shot->state = bean_boomerang_bounce;
    }
}

/* Once it has left the screen on the left it comes back from the right to the Piranha Bean. */
static void bean_boomerang_bounce(struct Actor *shot)
{
    shot->sprite->rotation += 0x1000;
    shot->dh += shot->dhStep;

    shot->pos.x += shot->dx;
    shot->pos.y += shot->dy;
    shot->pos.z += shot->dh;

    if (shot->pos.x < -16 * ONE_PIXEL)
    {
        play_sound(SE_LIFT_OFF, -1);
        shot->pos.x = 256 * ONE_PIXEL;
        shot->pos.y = shot->part->body.baseY;
        shot->pos.z = shot->part->body.baseZ;
        shot->dhStep =
            jump_velocity(&shot->dx, &shot->dy, &shot->dh, shot->part->body.baseX - 233 * ONE_PIXEL,
                          5 * ONE_PIXEL, 35 * ONE_PIXEL, 64 * ONE_PIXEL, 0x280, 0x100, NULL);
        contact_list_remove(shot);

        shot->state = bean_boomerang_return;
    }
}

static void bean_boomerang_return(struct Actor *shot)
{
    shot->sprite->rotation += 0x1000;
    shot->dh += shot->dhStep;

    shot->pos.x += shot->dx;
    shot->pos.y += shot->dy;
    shot->pos.z += shot->dh;

    if (shot->pos.x <= shot->part->body.baseX + 23 * ONE_PIXEL)
    {
        play_sound(SE_TAKE_HOLD, -1);
        sprite_set_action(&shot->part->body, PIRANHA_BEAN_SWALLOWS_BEANISH, SAME_SPRITE, 0);
        shot->part->body.sprite->flipX = 0;
        shot->part->body.state = piranha_bean_boomerang_catch;
        actor_release(shot);
    }
}

/* It spits a Beanish who flies all round the screen and lands in its mouth again. */
u32 piranha_bean_boomerang(struct Actor *obj)
{
    obj->state = piranha_bean_boomerang_start;
    return 1;
}

static void piranha_bean_boomerang_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, PIRANHA_BEAN_LOOKS_UP, SAME_SPRITE, 0);
        obj->state = piranha_bean_boomerang_gape;
    }
}

static void piranha_bean_boomerang_gape(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_BEAN_GAPES, SAME_SPRITE, 0);
        obj->timer = 60;
        obj->state = piranha_bean_boomerang_gaping;
    }
}

static void piranha_bean_boomerang_gaping(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, PIRANHA_BEAN_FETCHES_BEANISH, SAME_SPRITE, 0);
        play_sound(SE_ITEM_CAUGHT, -1);
        obj->state = piranha_bean_boomerang_release;
    }
}

static void piranha_bean_spit_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_BEAN_STANDS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void piranha_bean_boomerang_wait(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_BEAN_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void piranha_bean_boomerang_catch(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_BEAN_STANDS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void bean_ball_bounce(struct Actor *obj)
{
    obj->sprite->rotation += 0x1200;
    obj->dh += obj->dhStep;

    obj->pos.x += obj->dx;
    obj->pos.y += obj->dy;
    obj->pos.z += obj->dh;

    if (obj->pos.x < -16 * ONE_PIXEL)
        actor_release(obj);
}
