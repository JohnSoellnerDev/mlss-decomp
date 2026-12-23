/* Attack of the Gunner Guy: it fetches a cannon and fires it. */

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

void gunner_guy_call_cannon(struct Actor *obj)
{
    struct Actor *child;

    if (is_unpacking() == 0)
    {
        child = actor_spawn(obj->part, 0x412B, 0x100, TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 2,
                            obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->flags.noShadow = 1;
        pass_hit_flags(child, obj);
        child->onEnd = actor_end_attack;
        share_attack(child, obj);
        child->drawGroup = obj->drawGroup;
        child->targetX = obj->baseX + PIXELS(34);
        child->timer = 0;
        child->state = cannon_roll_in;
        if (obj->work.charge.variant == 0)
            play_sound(SE_ENEMY_RUN, -1);
        else
            play_sound(SE_ENEMY_RUN, -1);
        obj->state = gunner_guy_wait_cannon;
    }
}

/* The cannon goes off the screen: from here on it is part of the Gunner Guy's pictures. */
void gunner_guy_wait_cannon(struct Actor *obj)
{
    if (obj->child->timer != 0)
    {
        if (obj->work.charge.variant == 0)
            sound_stop_song(SE_ENEMY_RUN);
        else
            sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, 2, 0, 0);
        obj->child->posX = PIXELS(256);
        obj->u.dx = TO_PIXELS(obj->baseX);
        obj->dy = TO_PIXELS(obj->baseY);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS((mt19937_next() % 0x30) + 0x30),
                obj->target->part->homeY, obj->baseZ, 0x166);
        if (obj->work.charge.variant == 0)
            play_sound(SE_ENEMY_WALK, -1);
        else
            play_sound(SE_ENEMY_WALK, -1);
        obj->state = gunner_guy_arrive;
    }
}

void gunner_guy_mount(struct Actor *obj)
{
    obj->timer++;
    if (obj->work.charge.variant == 0)
    {
        if (obj->timer == 30)
            play_sound(SE_HIT, -1);
    }
    else if (obj->timer == 10)
        play_sound(SE_HIT, -1);
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.charge.variant == 0)
            sound_stop_song(SE_ENEMY_WALK);
        else
            sound_stop_song(SE_ENEMY_WALK);
        if (obj->work.charge.variant == 0)
        {
            sprite_set_action(obj, 3, 0, 0);
            obj->timer = 0;
        }
        else
        {
            sprite_set_action(obj, 6, 0, 0);
            obj->timer = 3;
        }
        obj->child->posX = obj->baseX + PIXELS(34);
        obj->child->posY = obj->baseY;
        obj->state = gunner_guy_aim;
    }
}

/* What the cannon shoots starts at its muzzle. */
static inline struct Actor *cannon_shot_create(struct Actor *obj, s32 kind)
{
    struct Actor *shot = actor_spawn(obj->part, kind, obj->baseX / 256 - 0x17, obj->baseY / 256 + 1,
                                     obj->baseZ / 256 + 0x10, obj->sprite->oam.flipX, 1);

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
        if (obj->work.charge.variant == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
            effect_spawn_at(0x1C73, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseZ / 256, obj);
            shot = cannon_shot_create(obj, 0x412C);
            shot->state = cannon_bullet_fly;
            play_sound(SE_ENEMY_SHOOT, -1);
        }
        else
        {
            sprite_set_action(obj, 8, 0, 0);
            effect_spawn_at(0x1C7A, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
            shot = cannon_shot_create(obj, 0x412D);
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
            sprite_set_action(obj, 1, 0, 0);
        }
    }
    if (TO_PIXELS(obj->posX) <= -0x20)
        actor_release(obj);
}

void cannon_bullet_fly(struct Actor *obj)
{
    obj->posX -= 0x233;
    if (TO_PIXELS(obj->posX) <= -0x20)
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
    if (obj->child->child == 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->child->posX = PIXELS(256);
        MOVE_TO(obj, PIXELS(obj->u.dx), PIXELS(obj->dy), obj->baseZ, 0x166);
        obj->state = gunner_guy_end;
    }
}

void gunner_guy_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if (obj->work.charge.variant == 0)
            sprite_set_action(obj, 4, 0, 0);
        else
            sprite_set_action(obj, 7, 0, 0);
        obj->state = gunner_guy_fire;
    }
}

void gunner_guy_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.charge.variant == 0)
            sound_stop_song(SE_ENEMY_WALK);
        else
            sound_stop_song(SE_ENEMY_WALK);
        if (obj->work.charge.variant == 0)
            sprite_set_action(obj, 0xB, 0, 0);
        else
            sprite_set_action(obj, 0xE, 0, 0);
        obj->state = gunner_guy_load;
    }
}

u32 gunner_guy_fire_ball(struct Actor *obj)
{
    obj->work.charge.variant = 1;
    obj->state = gunner_guy_call_cannon;
    return 1;
}

u32 gunner_guy_fire_bullet(struct Actor *obj)
{
    obj->work.charge.variant = 0;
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
        sprite_set_action(obj, 0, 0, 0);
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
        if (obj->work.charge.variant == 0)
        {
            sprite_set_action(obj, 0xC, 0, 0);
            obj->timer = 1;
        }
        else
        {
            sprite_set_action(obj, 0xF, 0, 0);
            obj->timer = 1;
        }
        obj->state = gunner_guy_load_wait;
    }
}

void cannon_roll_out(struct Actor *obj)
{
    obj->posX += PIXELS(2);
    if (TO_PIXELS(obj->posX) > 0xFF)
        actor_release(obj);
}

void gunner_guy_load_wait(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if (obj->work.charge.variant == 0)
            sprite_set_action(obj, 0xD, 0, 0);
        else
            sprite_set_action(obj, 0x10, 0, 0);
        obj->state = gunner_guy_mount;
        obj->timer = 0;
    }
}
