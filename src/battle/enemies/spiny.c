/* Attacks of the Spiny: it rolls at the hero or charges. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/spiny.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum SpinyAction
{
    SPINY_WALKS = 2,
    SPINY_CURLS_UP = 3,
    SPINY_SPINS = 4, /* on the spot */
    SPINY_ROLLS = 5,
    SPINY_UNCURLS = 6, /* and stands again */
    SPINY_RUNS_ON_THE_SPOT = 7,
    SPINY_GETS_SET = 8,
    SPINY_CHARGES = 9
};

/* It is thrown like a ball that comes to a halt and rolls back: the speed falls from 0x200 to -0x200, just so
 * that the distance is a little more than that to the hero. */
void spiny_roll_run(struct Actor *obj)
{
    struct ActorPart *ownerData;
    s32 quarterX;
    s32 quarterY;
    s32 quarterH;
    s32 quarterDist;
    s32 span;

    if (--obj->timer < 0)
    {
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        ownerData = obj->target->part;
        quarterX = (ownerData->homeX - obj->baseX) / 4;
        quarterY = (ownerData->homeY - obj->baseY) / 4;
        quarterH = (ownerData->homeZ - obj->baseZ) / 4;
        quarterDist = SQRT(quarterX * quarterX + quarterY * quarterY + quarterH * quarterH);
        span = quarterDist * 8 + (obj->u.dx = 0x200);
        obj->dy = DIV((span >> 1) - 0x40000, span);
        obj->onHit = spiny_roll_bounce_back;
        sprite_set_action(obj, SPINY_ROLLS, 0, 0);
        obj->state = spiny_roll_running;
    }
}

void spiny_roll_running(struct Actor *obj)
{
    s16 x;
    s16 y;
    s16 h;

    obj->u.dx += obj->dy;
    set_velocity_3d(&x, &y, &h, obj->target->part->homeX - obj->targetX,
                    obj->target->part->homeY - obj->targetY, obj->target->part->homeZ - obj->targetZ,
                    obj->u.dx);
    obj->posX = obj->baseX + x;
    obj->posY = obj->baseY + y;
    obj->posZ = obj->baseZ + h;
    if (obj->u.dx <= -0x200)
    {
        PLAY_ONCE(obj, SPINY_UNCURLS);
        obj->state = spiny_roll_go_home;
    }
}

void spiny_charge_run(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = spiny_charge_touch;
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x200);
        sprite_set_action(obj, SPINY_CHARGES, 0, 0);
        play_sound(SE_ENEMY_RUN, -1);
        obj->timer = 2;
        obj->state = spiny_charge_back_off;
    }
}

void spiny_charge_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer < 0)
    {
        contact_list_remove(obj);
        sound_stop_song(SE_ENEMY_RUN);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(52), obj->target->part->homeY,
                obj->target->part->homeZ, 0x600);
        sprite_set_action(obj, SPINY_WALKS, 0, 0);
        obj->state = spiny_charge_end;
    }
}

void spiny_charge_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        obj->state = enemy_go_home_when_there;
}

s32 spiny_charge_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = enemy_attack_hit(obj, partner, kind);

    sound_stop_song(SE_ENEMY_RUN);
    return result;
}

void spiny_roll_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        contact_list_remove(obj);
        MOVE_HOME(obj, 0x600);
        sprite_set_action(obj, SPINY_WALKS, 0, 0);
        obj->state = spiny_roll_end;
    }
}

void spiny_roll_bounce_back(struct Actor *obj)
{
    obj->u.dx = -100;
    obj->state = spiny_roll_running;
}

u32 spiny_charge(struct Actor *obj)
{
    obj->state = spiny_charge_start;
    return 1;
}

u32 spiny_roll(struct Actor *obj)
{
    obj->state = spiny_roll_start;
    return 1;
}

u32 spiny_random(struct Actor *obj)
{
    if (RANDOM(1) != 0)
        obj->state = spiny_roll_start;
    else
        obj->state = spiny_charge_start;
    return 1;
}

void spiny_charge_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = spiny_charge_approach;
}

void spiny_roll_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_end_attack(obj);
}

void spiny_roll_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = spiny_roll_approach;
}

void spiny_charge_approach(struct Actor *obj)
{
    MOVE_TO(obj, obj->target->part->homeX + PIXELS(52), obj->target->part->homeY, obj->target->part->homeZ,
            0x400);
    obj->state = spiny_charge_aim;
}

void spiny_roll_approach(struct Actor *obj)
{
    MOVE_TO(obj, obj->target->part->homeX + PIXELS(32), obj->target->part->homeY, obj->target->part->homeZ,
            0x400);
    play_sound(SE_ENEMY_RUN, -1);
    sprite_set_action(obj, SPINY_WALKS, 0, 0);
    obj->state = spiny_roll_stop;
}

void spiny_charge_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, SPINY_RUNS_ON_THE_SPOT, 0, 0);
        obj->timer = 0x20;
        obj->state = spiny_charge_get_set;
    }
}

void spiny_roll_stop(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY_ONCE(obj, SPINY_CURLS_UP);
        contact_list_add_enemy(obj);
        obj->state = spiny_roll_curl_up;
    }
}

void spiny_charge_get_set(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, SPINY_GETS_SET, 0, 0);
        obj->state = spiny_charge_run;
    }
}

void spiny_roll_curl_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SPINY_SPINS, 0, 0);
        play_sound(SE_LIFT_OFF, -1);
        obj->timer = 0x20;
        obj->state = spiny_roll_run;
    }
}

/* An unused shot that gets faster until it leaves the screen. */
void unused_shot_fly(struct Actor *obj)
{
    s32 screen[3];

    obj->u.dx += 4;
    if (obj->sprite->oam.flipX)
        obj->posX = obj->baseX - obj->u.dx;
    else
        obj->posX = obj->baseX + obj->u.dx;
    get_screen_pos(obj, screen);
    if (screen[0] <= -0x10)
        actor_release(obj);
}
