/* Attacks of the Pestnut: it rolls at the hero or sneaks up on it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/enemies/pestnut.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum PestnutAction
{
    PESTNUT_STANDS = 0,
    PESTNUT_ROLLS = 2,
    PESTNUT_AIMS = 3, /* spins on the spot */
    PESTNUT_ROLLS_AT_BRO = 4,
    PESTNUT_ROLLS_HOME = 5
};

void pestnut_roll_approach(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(44), obj->target->part->homeY,
                obj->target->part->homeZ, FIXED(4));
        PLAY(obj, PESTNUT_ROLLS);
        obj->state = pestnut_roll_aim;
    }
}

void pestnut_roll_run(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ,
                PIXELS(obj->work.pestnutRoll.speed));
        PLAY(obj, PESTNUT_ROLLS_AT_BRO);
        obj->timer = 8;

        obj->state = pestnut_roll_go_home;
    }
}

void pestnut_roll_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        MOVE_HOME(obj, FIXED(6));
        PLAY(obj, PESTNUT_ROLLS_HOME);
        obj->state = pestnut_roll_end;
    }
}

void pestnut_sneak_hopping(struct Actor *obj)
{
    HOP_FRAME(obj, FIXED(0.99));
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        PLAY(obj, PESTNUT_ROLLS);
        sprite_toggle_flip_x(obj->sprite);
        play_sound(SE_ENEMY_ROLL, -1);
        obj->timer = 32;

        obj->state = pestnut_sneak_leave;
    }
}

void pestnut_sneak_leave(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        obj->targetX = obj->target->part->homeX + PIXELS(obj->work.pestnutSneak.unused);
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->targetX = PIXELS(272);
        START_MOVE(obj, PIXELS(obj->work.pestnutSneak.speed));
        obj->timer = 20;

        obj->state = pestnut_sneak_run;
    }
}

void pestnut_sneak_run(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct ActorPart *part;

        if (--obj->timer < 0)
        {
            contact_list_add_enemy(obj);
            obj->handlers[CONTACT_JUMP] = pestnut_sneak_hit_by_jump;

            part = obj->target->part;
            obj->baseX = part->homeX + PIXELS(obj->work.pestnutSneak.fromX);
            obj->posX = obj->baseX;
            obj->baseY = part->homeY;
            obj->posY = obj->baseY;
            obj->baseZ = part->homeZ;
            obj->posZ = obj->baseZ;
            obj->targetX = part->homeX + PIXELS(4);
            obj->targetY = part->homeY;
            obj->targetZ = part->homeZ;

            START_MOVE(obj, PIXELS(obj->work.pestnutSneak.speed));
            PLAY(obj, PESTNUT_ROLLS_AT_BRO);

            obj->state = pestnut_sneak_go_home;
        }
    }
}

void pestnut_sneak_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_remove(obj);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;
        START_MOVE(obj, FIXED(4));
        PLAY(obj, PESTNUT_ROLLS);

        obj->state = pestnut_sneak_end;
    }
}

s32 pestnut_sneak_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result;

    obj->onHit = obj->state;
    result = enemy_hit_by_jump(obj, partner, face);
    if (result == 0)
        obj->state = pestnut_sneak_resume;

    return result;
}

void pestnut_sneak_resume(struct Actor *obj)
{
    if (obj->sprite->anim == PESTNUT_STANDS)
    {
        PLAY(obj, PESTNUT_ROLLS);
        obj->state = obj->onHit;
    }
}

void pestnut_roll_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_ROLL);
        actor_end_attack(obj);
    }
}

void pestnut_roll_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY(obj, PESTNUT_AIMS);
        obj->timer = obj->work.pestnutRoll.aimTime;
        obj->state = pestnut_roll_run;
    }
}

/* It leaves the screen on the right and comes back at the hero from a given side. The arguments: unused,
 * where it comes back, in pixels from the hero, and its speed. */
u32 pestnut_sneak(struct Actor *obj)
{
    obj->state = pestnut_sneak_start;
    return 1;
}

/* The arguments: its speed and how long it takes aim. */
u32 pestnut_roll(struct Actor *obj)
{
    obj->state = pestnut_roll_start;
    return 1;
}

u32 pestnut_random(struct Actor *obj)
{
    if (RANDOM(1) != 0)
        obj->state = pestnut_roll_start;
    else
        obj->state = pestnut_sneak_start;

    return 1;
}

void pestnut_sneak_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_ROLL);
        sprite_toggle_flip_x(obj->sprite);
        actor_end_attack(obj);
    }
}

void pestnut_sneak_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = pestnut_sneak_hop;
}

void pestnut_roll_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = pestnut_roll_curl_up;
}

void pestnut_sneak_hop(struct Actor *obj)
{
    s32 ground;

    obj->ground = ground = obj->part->homeZ;
    obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, 0, 0, ground - obj->baseZ, PIXELS(20),
                                FIXED(4.8), FIXED(0.99), NULL);
    play_sound(SE_HOP, -1);
    obj->state = pestnut_sneak_hopping;
}

void pestnut_roll_curl_up(struct Actor *obj)
{
    PLAY(obj, PESTNUT_ROLLS);
    play_sound(SE_ENEMY_ROLL, -1);
    obj->timer = 48;
    obj->state = pestnut_roll_approach;
}
