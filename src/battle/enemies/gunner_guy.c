/* Attack of the Gunner Guy, whose mouth is a cannon: a helper comes, pushes him before a hero and loads him, and
 * he fires. The helper is what the names of the functions call the cannon. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/gunner_guy.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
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
    EFFECT_BULLET_FIRED = 0x1C73, /* smoke */
    EFFECT_CANNON_BALL_FIRED = 0x1C7A /* smoke */
};

/* work.charge.variant */
enum GunnerGuyShot
{
    SHOT_BULLET = 0,
    SHOT_CANNON_BALL = 1
};

void gunner_guy_call_cannon(struct Actor *obj)
{
    struct Actor *helper;

    if (is_unpacking() == 0)
    {
        helper = actor_spawn(obj->part, SPRITE_GUNNER_GUY_HELPER, 256, TO_PIXELS(obj->baseY) + 2,
                             TO_PIXELS(obj->baseZ) + 2, obj->sprite->oam.flipX, 1);
        obj->child = helper;
        helper->flags.noShadow = 1;
        pass_hit_flags(helper, obj);
        helper->onEnd = actor_end_attack;
        share_attack(helper, obj);
        helper->drawGroup = obj->drawGroup;
        helper->targetX = obj->baseX + PIXELS(34);
        helper->timer = 0;
        helper->state = cannon_roll_in;
        if (obj->work.charge.variant == SHOT_BULLET)
            play_sound(SE_ENEMY_RUN, -1);
        else
            play_sound(SE_ENEMY_RUN, -1);
        obj->state = gunner_guy_wait_cannon;
    }
}

/* The helper goes off the screen: from here on it is part of the Gunner Guy's pictures. Its timer tells that it
 * has come. */
void gunner_guy_wait_cannon(struct Actor *obj)
{
    if (obj->child->timer != 0)
    {
        if (obj->work.charge.variant == SHOT_BULLET)
            sound_stop_song(SE_ENEMY_RUN);
        else
            sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, GUNNER_GUY_IS_PUSHED, 0, 0);
        obj->child->posX = PIXELS(256);
        obj->u.dx = TO_PIXELS(obj->baseX);
        obj->dy = TO_PIXELS(obj->baseY);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS((mt19937_next() % 48) + 48), obj->target->part->homeY,
                obj->baseZ, 0x166);
        if (obj->work.charge.variant == SHOT_BULLET)
            play_sound(SE_ENEMY_WALK, -1);
        else
            play_sound(SE_ENEMY_WALK, -1);
        obj->state = gunner_guy_arrive;
    }
}

void gunner_guy_mount(struct Actor *obj)
{
    obj->timer++;
    if (obj->work.charge.variant == SHOT_BULLET)
    {
        if (obj->timer == 30)
            play_sound(SE_HIT, -1);
    }
    else if (obj->timer == 10)
        play_sound(SE_HIT, -1);
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.charge.variant == SHOT_BULLET)
            sound_stop_song(SE_ENEMY_WALK);
        else
            sound_stop_song(SE_ENEMY_WALK);
        if (obj->work.charge.variant == SHOT_BULLET)
        {
            sprite_set_action(obj, GUNNER_GUY_AIMS_BULLET, 0, 0);
            obj->timer = 0;
        }
        else
        {
            sprite_set_action(obj, GUNNER_GUY_AIMS_BALL, 0, 0);
            obj->timer = 3;
        }
        obj->child->posX = obj->baseX + PIXELS(34);
        obj->child->posY = obj->baseY;
        obj->state = gunner_guy_aim;
    }
}

/* What he shoots starts at his muzzle. */
static inline struct Actor *cannon_shot_create(struct Actor *obj, s32 shotSprite)
{
    struct Actor *shot = actor_spawn(obj->part, shotSprite, obj->baseX / 256 - 23, obj->baseY / 256 + 1,
                                     obj->baseZ / 256 + 16, obj->sprite->oam.flipX, 1);

    obj->child->child = shot;
    obj_child_flags(obj, shot, 1);
    shot->onEnd = actor_end_attack;
    share_attack(shot, obj);
    shot->drawGroup = obj->drawGroup;
    contact_list_add_enemy(shot);
    return shot;
}

void gunner_guy_fire(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        if (obj->work.charge.variant == SHOT_BULLET)
        {
            sprite_set_action(obj, GUNNER_GUY_FIRES_BULLET, 0, 0);
            effect_spawn_at(EFFECT_BULLET_FIRED, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseZ / 256,
                            obj);
            shot = cannon_shot_create(obj, SPRITE_GUNNER_GUY_BULLET);
            shot->state = cannon_bullet_fly;
            play_sound(SE_ENEMY_SHOOT, -1);
        }
        else
        {
            sprite_set_action(obj, GUNNER_GUY_FIRES_BALL, 0, 0);
            effect_spawn_at(EFFECT_CANNON_BALL_FIRED, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256,
                            obj);
            shot = cannon_shot_create(obj, SPRITE_GUNNER_GUY_BALL);
            shot->state = cannon_ball_fly;
            play_sound(SE_ENEMY_FIRE, -1);
        }
        obj->state = gunner_guy_go_home;
    }
}

/* Falls to the ground and rolls on. */
void cannon_ball_fly(struct Actor *obj)
{
    obj->posX -= 0x133;
    if (obj->posZ > PIXELS(8))
    {
        obj->posZ -= ONE_PIXEL;
        if (obj->posZ <= PIXELS(8))
        {
            obj->posZ = PIXELS(8);
            sprite_set_action(obj, CANNON_BALL_ROLLS, 0, 0);
        }
    }
    if (TO_PIXELS(obj->posX) <= -32)
        actor_release(obj);
}

void cannon_bullet_fly(struct Actor *obj)
{
    obj->posX -= 0x233;
    if (TO_PIXELS(obj->posX) <= -32)
        actor_release(obj);
}

void cannon_roll_in(struct Actor *obj)
{
    if (obj->timer == 0)
    {
        obj->posX -= PIXELS(2);
        if (obj->targetX >= obj->posX)
            obj->timer = 1;
    }
}

void gunner_guy_go_home(struct Actor *obj)
{
    if (obj->child->child == NULL)
    {
        sprite_set_action(obj, GUNNER_GUY_IS_PUSHED_HOME, 0, 0);
        obj->child->posX = PIXELS(256);
        MOVE_TO(obj, PIXELS(obj->u.dx), PIXELS(obj->dy), obj->baseZ, 0x166);
        obj->state = gunner_guy_end;
    }
}

void gunner_guy_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if (obj->work.charge.variant == SHOT_BULLET)
            sprite_set_action(obj, GUNNER_GUY_SWALLOWS_BULLET, 0, 0);
        else
            sprite_set_action(obj, GUNNER_GUY_SWALLOWS_BALL, 0, 0);
        obj->state = gunner_guy_fire;
    }
}

void gunner_guy_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.charge.variant == SHOT_BULLET)
            sound_stop_song(SE_ENEMY_WALK);
        else
            sound_stop_song(SE_ENEMY_WALK);
        if (obj->work.charge.variant == SHOT_BULLET)
            sprite_set_action(obj, GUNNER_GUY_HELPER_STOPS_BULLET, 0, 0);
        else
            sprite_set_action(obj, GUNNER_GUY_HELPER_STOPS_BALL, 0, 0);
        obj->state = gunner_guy_load;
    }
}

u32 gunner_guy_fire_ball(struct Actor *obj)
{
    obj->work.charge.variant = SHOT_CANNON_BALL;
    obj->state = gunner_guy_call_cannon;
    return 1;
}

u32 gunner_guy_fire_bullet(struct Actor *obj)
{
    obj->work.charge.variant = SHOT_BULLET;
    if (obj->work.charge.delay == 0)
    {
        obj->work.charge.delay = 2;
        obj->work.charge.speed = 0x30;
    }
    obj->state = gunner_guy_call_cannon;
    return 1;
}

void gunner_guy_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GUNNER_GUY_STANDS, 0, 0);
        obj->child->posX = obj->baseX + PIXELS(34);
        obj->child->posY = obj->baseY;
        obj->child->state = cannon_roll_out;
        obj->state = NULL;
    }
}

void gunner_guy_load(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.charge.variant == SHOT_BULLET)
        {
            sprite_set_action(obj, GUNNER_GUY_HELPER_WAITS_BULLET, 0, 0);
            obj->timer = 1;
        }
        else
        {
            sprite_set_action(obj, GUNNER_GUY_HELPER_WAITS_BALL, 0, 0);
            obj->timer = 1;
        }
        obj->state = gunner_guy_load_wait;
    }
}

void cannon_roll_out(struct Actor *obj)
{
    obj->posX += PIXELS(2);
    if (TO_PIXELS(obj->posX) >= 256)
        actor_release(obj);
}

void gunner_guy_load_wait(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if (obj->work.charge.variant == SHOT_BULLET)
            sprite_set_action(obj, GUNNER_GUY_HELPER_JUMPS_ON_HIM, 0, 0);
        else
            sprite_set_action(obj, GUNNER_GUY_HELPER_KNOCKS_HIM, 0, 0);
        obj->state = gunner_guy_mount;
        obj->timer = 0;
    }
}
