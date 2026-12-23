/* Attacks of the Chuck Guy: it rams the hero or stabs it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/damage.h"
#include "battle/enemies/chuck_guy.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

#define EFFECT_CHUCK_GUY_RUN 0x1C81

/* Only the ramming Chuck Guy jumps down; the other one waits for the end of its picture. */
void chuck_guy_hop_down(struct Actor *obj)
{
    if (obj->work.charge.variant != 0)
    {
        if (!obj->sprite->flags.animDone)
            return;
    }
    else
    {
        obj->posZ += obj->targetZ;
        obj->targetZ -= 0x80;
        if (obj->posZ > 0)
            return;
        obj->posZ = 0;
    }
    sprite_set_action(obj, 3, 0, 0);
    MOVE_TO(obj, obj->target->part->homeX + PIXELS(64), obj->target->part->homeY, obj->posZ, 0x199);
    obj->timer = 0;
    obj->state = chuck_guy_arrive;
    if (obj->work.charge.variant == 0)
        play_sound(SE_ENEMY_RUN, -1);
    else
        play_sound(SE_ENEMY_RUN, -1);
}

void chuck_guy_ram_run(struct Actor *obj)
{
    if ((++obj->timer) > 0x10)
    {
        effect_spawn_at(EFFECT_CHUCK_GUY_RUN, BASE_PX(obj), obj);
        obj->timer = 0;
    }
    obj->posX -= obj->work.charge.speed;
    if (TO_PIXELS(obj->posX) <= -0x30)
    {
        contact_list_remove(obj);
        obj->posX = PIXELS(256);
        obj->posY = obj->part->homeY;
        obj->state = chuck_guy_ram_return;
    }
}

/* In again from the right. */
void chuck_guy_ram_return(struct Actor *obj)
{
    if ((++obj->timer) > 0x10)
    {
        effect_spawn_at(EFFECT_CHUCK_GUY_RUN, BASE_PX(obj), obj);
        obj->timer = 0;
    }
    obj->posX -= obj->work.charge.speed;
    if (obj->posX <= obj->part->homeX)
    {
        sound_stop_song(SE_ENEMY_ROLL);
        sprite_set_action(obj, 0xC, 0, 0);
        obj->state = chuck_guy_ram_end;
    }
}

void chuck_guy_ram_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void chuck_guy_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.charge.variant == 0)
        {
            sound_stop_song(SE_ENEMY_RUN);
            sprite_set_action(obj, 4, 0, 0);
            obj->timer = obj->work.charge.delay;
            play_sound(SE_WIND_UP, -1);
        }
        else
        {
            sound_stop_song(SE_ENEMY_RUN);
            sprite_set_action(obj, 7, 0, 0);
            obj->timer = obj->work.charge.delay;
            play_sound(SE_WIND_UP, -1);
        }
        obj->state = chuck_guy_wait;
    }
}

/* The arguments: frames until it attacks (0: 48 to 77 by chance) and the speed. */
u32 chuck_guy_stab(struct Actor *obj)
{
    obj->work.charge.variant = 1;
    if (obj->work.charge.delay == 0)
        obj->work.charge.delay = mt19937_next() % 30 + 0x30;
    obj->state = chuck_guy_attack_start;
    return 1;
}

u32 chuck_guy_ram(struct Actor *obj)
{
    obj->work.charge.variant = 0;
    if (obj->work.charge.delay == 0)
        obj->work.charge.delay = mt19937_next() % 30 + 0x30;
    obj->state = chuck_guy_attack_start;
    return 1;
}

void chuck_guy_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        if (obj->work.charge.variant == 0)
            sprite_set_action(obj, 5, 0, 0);
        else
            sprite_set_action(obj, 8, 0, 0);
        obj->state = chuck_guy_set_off;
    }
}

void chuck_guy_attack_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->targetZ = PIXELS(3);
        obj->state = chuck_guy_hop_down;
    }
}

void chuck_guy_set_off(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.charge.variant == 0)
        {
            obj->timer = 0;
            sprite_set_action(obj, 6, 0, 0);
            obj->state = chuck_guy_ram_run;
            contact_list_add_enemy(obj);
            obj->handlers[CONTACT_BODY] = chuck_guy_touch;
            obj->handlers[CONTACT_JUMP] = chuck_guy_hit_by_jump;
            play_sound(SE_ENEMY_ROLL, -1);
        }
        else
        {
            sprite_set_action(obj, 9, 0, 0);
            obj->state = chuck_guy_stab_run;
        }
    }
}

s32 chuck_guy_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(obj, obj->target, 0xFF);
    obj->state = chuck_guy_ram_run;
    return 0;
}

s32 chuck_guy_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = enemy_hit_by_jump(obj, partner, kind);

    if (contact != 0)
        return contact;
    obj->state = chuck_guy_ram_stop;
    return 0;
}

void chuck_guy_stab_run(struct Actor *obj)
{
    s32 stopX;

    obj->posX -= obj->work.charge.speed;
    stopX = obj->target->part->homeX + PIXELS(22);
    if (stopX >= obj->posX)
    {
        obj->posX = stopX;
        sprite_set_action(obj, 0xA, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, 0x1608);
        play_sound(SE_SWING, -1);
        obj->state = chuck_guy_stab_end;
    }
}

void chuck_guy_ram_stop(struct Actor *obj)
{
    sound_stop_song(SE_ENEMY_ROLL);
    obj->state = enemy_go_home_when_there;
}

void chuck_guy_stab_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}
