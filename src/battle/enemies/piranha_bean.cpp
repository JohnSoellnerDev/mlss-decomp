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
        effect_spawn_at(EFFECT_PIRANHA_BEAN_SPITS_FIRE, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ), obj);

        shot = actor_spawn(obj->part, SPRITE_PIRANHA_BEAN_FIRE, TO_PIXELS(obj->baseX) - 17,
                           TO_PIXELS(obj->baseY) + 5, TO_PIXELS(obj->baseZ) + 23, obj->sprite->flipX, 1);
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

        shot->dx = TO_PIXELS(shot->baseX);
        shot->dy = TO_PIXELS(shot->baseY);
        shot->dh = TO_PIXELS(shot->baseZ);

        shot->targetX = obj->target->part->homeX - PIXELS(shot->dx - 4);
        shot->targetY = obj->target->part->homeY - PIXELS(shot->dy);
        shot->targetZ = PIXELS(6) - PIXELS(shot->dh);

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
        effect_spawn_at(EFFECT_PIRANHA_BEAN_SPITS_BEANISH, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ), obj);

        shot = actor_spawn(obj->part, SPRITE_PIRANHA_BEAN_BEANISH, TO_PIXELS(obj->baseX) - 24,
                           TO_PIXELS(obj->baseY) + 5, TO_PIXELS(obj->baseZ) + 29, obj->sprite->flipX, 1);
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

        shot->dx = TO_PIXELS(shot->baseX);
        shot->dy = TO_PIXELS(shot->baseY);
        shot->dh = TO_PIXELS(shot->baseZ);

        shot->targetX = obj->target->part->homeX - PIXELS(shot->dx);
        shot->targetY = obj->target->part->homeY - PIXELS(shot->dy);
        shot->targetZ = PIXELS(6) - PIXELS(shot->dh);

        shot->state = bean_boomerang_fly;
        obj->state = piranha_bean_boomerang_wait;
    }
}

static void bean_ball_fly(struct Actor *shot)
{
    shot->sprite->rotation += ANGLE_TO_SPIN(18);
    shot->posX -= PIXELS(4);
    shot->posY = ((shot->posX - PIXELS(shot->dx)) * shot->targetY) / shot->targetX + PIXELS(shot->dy);
    shot->posZ = ((shot->posX - PIXELS(shot->dx)) * shot->targetZ) / shot->targetX + PIXELS(shot->dh);

    if (shot->posX < PIXELS(shot->dx) + shot->targetX)
    {
        play_sound(SE_SHOT_BURST, -1);
        shot->dhStep = jump_velocity(&shot->dx, &shot->dy, &shot->dh, -PIXELS(200),
                                     -(shot->targetY * PIXELS(200)) / shot->targetX, 0, PIXELS(48), FIXED(4),
                                     FIXED(1), NULL);
        shot->state = bean_ball_bounce;
    }
}

static void bean_boomerang_fly(struct Actor *shot)
{
    shot->sprite->rotation += ANGLE_TO_SPIN(16);
    shot->posX -= FIXED(2.5);
    shot->posY = ((shot->posX - PIXELS(shot->dx)) * shot->targetY) / shot->targetX + PIXELS(shot->dy);

    shot->posZ = ((shot->posX - PIXELS(shot->dx)) * shot->targetZ) / shot->targetX + PIXELS(shot->dh);
    if (shot->posZ < PIXELS(6))
    {
        shot->dhStep = jump_velocity(&shot->dx, &shot->dy, &shot->dh, -PIXELS(160),
                                     -(shot->targetY * PIXELS(160)) / shot->targetX, 0, PIXELS(56),
                                     FIXED(2.5), FIXED(1), NULL);
        shot->state = bean_boomerang_bounce;
    }
}

/* Once it has left the screen on the left it comes back from the right to the Piranha Bean. */
static void bean_boomerang_bounce(struct Actor *shot)
{
    shot->sprite->rotation += ANGLE_TO_SPIN(16);
    shot->dh += shot->dhStep;

    shot->posX += shot->dx;
    shot->posY += shot->dy;
    shot->posZ += shot->dh;

    if (shot->posX < -PIXELS(16))
    {
        play_sound(SE_LIFT_OFF, -1);
        shot->posX = PIXELS(256);
        shot->posY = shot->part->body.baseY;
        shot->posZ = shot->part->body.baseZ;
        shot->dhStep = jump_velocity(&shot->dx, &shot->dy, &shot->dh, shot->part->body.baseX - PIXELS(233),
                                     PIXELS(5), PIXELS(35), PIXELS(64), FIXED(2.5), FIXED(1), NULL);
        contact_list_remove(shot);

        shot->state = bean_boomerang_return;
    }
}

static void bean_boomerang_return(struct Actor *shot)
{
    shot->sprite->rotation += ANGLE_TO_SPIN(16);
    shot->dh += shot->dhStep;

    shot->posX += shot->dx;
    shot->posY += shot->dy;
    shot->posZ += shot->dh;

    if (shot->posX <= shot->part->body.baseX + PIXELS(23))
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
    obj->sprite->rotation += ANGLE_TO_SPIN(18);
    obj->dh += obj->dhStep;

    obj->posX += obj->dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;

    if (obj->posX < -PIXELS(16))
        actor_release(obj);
}
