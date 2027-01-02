/* Attack of the Gunner Guy, whose mouth is a cannon: a helper comes, pushes him before a hero and loads him,
 * and he fires. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/gunner_guy.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* His helper is part of these pictures while it is right behind him. */
enum GunnerGuyAction
{
    GUNNER_GUY_STANDS = 0,
    GUNNER_GUY_IS_PUSHED = 2, /* by the helper */
    GUNNER_GUY_AIMS_BULLET = 3,
    GUNNER_GUY_SWALLOWS_BULLET = 4, /* pulls his barrel in */
    GUNNER_GUY_FIRES_BULLET = 5,

    GUNNER_GUY_AIMS_BALL = 6, /* these three look like the ones for the bullet */
    GUNNER_GUY_SWALLOWS_BALL = 7,
    GUNNER_GUY_FIRES_BALL = 8,
    GUNNER_GUY_IS_PUSHED_HOME = 9,

    GUNNER_GUY_HELPER_STOPS_BULLET = 11,
    GUNNER_GUY_HELPER_WAITS_BULLET = 12,
    GUNNER_GUY_HELPER_JUMPS_ON_HIM = 13, /* that loads a bullet */
    GUNNER_GUY_HELPER_STOPS_BALL = 14,
    GUNNER_GUY_HELPER_WAITS_BALL = 15,
    GUNNER_GUY_HELPER_KNOCKS_HIM = 16 /* that loads a cannon ball */
};

enum CannonBallAction
{
    CANNON_BALL_ROLLS = 1
};

enum GunnerGuySprite
{
    SPRITE_GUNNER_GUY_HELPER = 0x412B, /* a Shy Guy in camouflage */
    SPRITE_GUNNER_GUY_BULLET = 0x412C,
    SPRITE_GUNNER_GUY_BALL = 0x412D
};

enum GunnerGuyEffect
{
    EFFECT_BULLET_FIRED = 0x1C73,     /* smoke */
    EFFECT_CANNON_BALL_FIRED = 0x1C7A /* smoke */
};

/* work[CHARGE_VARIANT] */
enum GunnerGuyShot
{
    SHOT_BULLET = 0,
    SHOT_CANNON_BALL = 1
};

static void gunner_guy_wait_helper(Actor *obj);
static void gunner_guy_arrive(Actor *obj);
static void gunner_guy_load(Actor *obj);
static void gunner_guy_load_wait(Actor *obj);
static void gunner_guy_aim(Actor *obj);
static void gunner_guy_go_home(Actor *obj);
static void gunner_guy_end(Actor *obj);
static void gunner_helper_leave(Actor *obj);
static void gunner_helper_arrive(Actor *obj);

static void cannon_bullet_fly(Actor *obj);
static void cannon_ball_fly(Actor *obj);

static void gunner_guy_call_helper(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        Actor *helper = actor_spawn(obj->part, SPRITE_GUNNER_GUY_HELPER, 256, obj->baseY / ONE_PIXEL + 2,
                                    obj->baseZ / ONE_PIXEL + 2, obj->sprite->flipX, 1);

        obj->child = helper;
        helper->noShadow = 1;
        helper->hitOnce = obj->hitOnce;
        helper->skipHurt = obj->skipHurt;
        helper->onEnd = actor_end_attack;
        helper->attack = obj->attack;
        helper->target = obj->target;

        helper->drawGroup = obj->drawGroup;
        helper->targetX = obj->baseX + 34 * ONE_PIXEL;
        helper->timer = 0;
        helper->state = gunner_helper_arrive;

        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
            play_sound(SE_ENEMY_RUN, -1);
        else
            play_sound(SE_ENEMY_RUN, -1);

        obj->state = gunner_guy_wait_helper;
    }
}

/* The helper goes off the screen: from here on it is part of the Gunner Guy's pictures. Its timer tells that
 * it has come. */
static void gunner_guy_wait_helper(Actor *obj)
{
    if (obj->child->timer != 0)
    {
        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
            sound_stop_song(SE_ENEMY_RUN);
        else
            sound_stop_song(SE_ENEMY_RUN);

        sprite_set_action(obj, GUNNER_GUY_IS_PUSHED, SAME_SPRITE, 0);
        obj->child->pos.x = 256 * ONE_PIXEL;
        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;
        obj->targetX = obj->target->part->homeX + ((mt19937_next() % 48) + 48) * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = Q8(1.4);
        obj->motionStart = 0;
        start_motion(obj);

        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
            play_sound(SE_ENEMY_WALK, -1);
        else
            play_sound(SE_ENEMY_WALK, -1);

        obj->state = gunner_guy_arrive;
    }
}

/* The gunner gets ready on its cannon and, when the animation is done, aims the bullet or the ball. */
static void gunner_guy_mount(Actor *obj)
{
    obj->timer++;

    /* the warning sound: later for a bullet than for a ball */
    if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
    {
        if (obj->timer == 30)
            play_sound(SE_HIT, -1);
    }
    else if (obj->timer == 10)
    {
        play_sound(SE_HIT, -1);
    }

    /* the mount is done: the gunner aims */
    if (obj->sprite->animDone)
    {
        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
            sound_stop_song(SE_ENEMY_WALK);
        else
            sound_stop_song(SE_ENEMY_WALK);

        /* aiming the bullet at once, or the ball after a short wait */
        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
        {
            sprite_set_action(obj, GUNNER_GUY_AIMS_BULLET, SAME_SPRITE, 0);
            obj->timer = 0;
        }
        else
        {
            sprite_set_action(obj, GUNNER_GUY_AIMS_BALL, SAME_SPRITE, 0);
            obj->timer = 3;
        }

        /* the aim sits 34 pixels to the side of the gunner */
        obj->child->pos.x = obj->baseX + 34 * ONE_PIXEL;
        obj->child->pos.y = obj->baseY;
        obj->state = gunner_guy_aim;
    }
}

/* The gunner fires a bullet or a ball once its aiming is done; the shot then flies on its own. */
static void gunner_guy_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        Actor *shot;

        /* a bullet is fired */
        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
        {
            sprite_set_action(obj, GUNNER_GUY_FIRES_BULLET, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_BULLET_FIRED, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                            obj->baseZ / ONE_PIXEL, obj);

            shot =
                actor_spawn(obj->part, SPRITE_GUNNER_GUY_BULLET, obj->baseX / ONE_PIXEL - 23,
                            obj->baseY / ONE_PIXEL + 1, obj->baseZ / ONE_PIXEL + 16, obj->sprite->flipX, 1);
            obj->child->child = shot;

            shot->shadow = 1;
            shot->hitOnce = obj->hitOnce;
            shot->skipHurt = obj->skipHurt;
            shot->onEnd = actor_end_attack;
            shot->attack = obj->attack;
            shot->target = obj->target;

            shot->drawGroup = obj->drawGroup;
            contact_list_add_enemy(shot);
            shot->state = cannon_bullet_fly;
            play_sound(SE_ENEMY_SHOOT, -1);
        }
        else
        {
            /* otherwise a cannon ball is fired */
            sprite_set_action(obj, GUNNER_GUY_FIRES_BALL, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_CANNON_BALL_FIRED, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);

            shot =
                actor_spawn(obj->part, SPRITE_GUNNER_GUY_BALL, obj->baseX / ONE_PIXEL - 23,
                            obj->baseY / ONE_PIXEL + 1, obj->baseZ / ONE_PIXEL + 16, obj->sprite->flipX, 1);
            obj->child->child = shot;

            shot->shadow = 1;
            shot->hitOnce = obj->hitOnce;
            shot->skipHurt = obj->skipHurt;
            shot->onEnd = actor_end_attack;
            shot->attack = obj->attack;
            shot->target = obj->target;

            shot->drawGroup = obj->drawGroup;
            contact_list_add_enemy(shot);
            shot->state = cannon_ball_fly;
            play_sound(SE_CANNON_SHOT, -1);
        }

        /* the gunner goes back home */
        obj->state = gunner_guy_go_home;
    }
}

bool gunner_guy_fire_bullet(Actor *obj)
{
    obj->work[CHARGE_VARIANT] = SHOT_BULLET;

    if (obj->work[CHARGE_DELAY] == 0)
    {
        obj->work[CHARGE_DELAY] = 2;
        obj->work[CHARGE_SPEED] = Q8(0.1875);
    }

    obj->state = gunner_guy_call_helper;
    return true;
}

bool gunner_guy_fire_ball(Actor *obj)
{
    obj->work[CHARGE_VARIANT] = SHOT_CANNON_BALL;
    obj->state = gunner_guy_call_helper;
    return true;
}

static void gunner_guy_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
            sound_stop_song(SE_ENEMY_WALK);
        else
            sound_stop_song(SE_ENEMY_WALK);

        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
            sprite_set_action(obj, GUNNER_GUY_HELPER_STOPS_BULLET, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, GUNNER_GUY_HELPER_STOPS_BALL, SAME_SPRITE, 0);

        obj->state = gunner_guy_load;
    }
}

static void gunner_guy_load(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
        {
            sprite_set_action(obj, GUNNER_GUY_HELPER_WAITS_BULLET, SAME_SPRITE, 0);
            obj->timer = 1;
        }
        else
        {
            sprite_set_action(obj, GUNNER_GUY_HELPER_WAITS_BALL, SAME_SPRITE, 0);
            obj->timer = 1;
        }

        obj->state = gunner_guy_load_wait;
    }
}

static void gunner_guy_load_wait(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
            sprite_set_action(obj, GUNNER_GUY_HELPER_JUMPS_ON_HIM, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, GUNNER_GUY_HELPER_KNOCKS_HIM, SAME_SPRITE, 0);

        obj->state = gunner_guy_mount;
        obj->timer = 0;
    }
}

static void gunner_guy_aim(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        if (obj->work[CHARGE_VARIANT] == SHOT_BULLET)
            sprite_set_action(obj, GUNNER_GUY_SWALLOWS_BULLET, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, GUNNER_GUY_SWALLOWS_BALL, SAME_SPRITE, 0);

        obj->state = gunner_guy_fire;
    }
}

static void gunner_guy_go_home(Actor *obj)
{
    if (obj->child->child == NULL)
    {
        sprite_set_action(obj, GUNNER_GUY_IS_PUSHED_HOME, SAME_SPRITE, 0);
        obj->child->pos.x = 256 * ONE_PIXEL;
        obj->targetX = obj->dx * ONE_PIXEL;
        obj->targetY = obj->dy * ONE_PIXEL;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = Q8(1.4);
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = gunner_guy_end;
    }
}

static void gunner_guy_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GUNNER_GUY_STANDS, SAME_SPRITE, 0);
        obj->child->pos.x = obj->baseX + 34 * ONE_PIXEL;
        obj->child->pos.y = obj->baseY;
        obj->child->state = gunner_helper_leave;
        obj->state = NULL;
    }
}

static void gunner_helper_leave(Actor *obj)
{
    obj->pos.x += 2 * ONE_PIXEL;
    if (obj->pos.x / ONE_PIXEL >= 256)
        actor_release(obj);
}

static void gunner_helper_arrive(Actor *obj)
{
    if (obj->timer == 0)
    {
        obj->pos.x -= 2 * ONE_PIXEL;
        if (obj->targetX >= obj->pos.x)
            obj->timer = 1;
    }
}

static void cannon_bullet_fly(Actor *obj)
{
    obj->pos.x -= Q8(2.2);
    if (obj->pos.x / ONE_PIXEL <= -32)
        actor_release(obj);
}

/* Falls to the ground and rolls on. */
static void cannon_ball_fly(Actor *obj)
{
    obj->pos.x -= Q8(1.2);

    if (obj->pos.z > 8 * ONE_PIXEL)
    {
        obj->pos.z -= ONE_PIXEL;

        if (obj->pos.z <= 8 * ONE_PIXEL)
        {
            obj->pos.z = 8 * ONE_PIXEL;
            sprite_set_action(obj, CANNON_BALL_ROLLS, SAME_SPRITE, 0);
        }
    }

    if (obj->pos.x / ONE_PIXEL <= -32)
        actor_release(obj);
}
