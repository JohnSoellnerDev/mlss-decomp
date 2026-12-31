/* Attacks of the Parabeanie: it swoops down on the hero or runs at it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/damage.h"
#include "battle/enemies/parabeanie.h"
#include "battle/enemies/unpacking.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "system/sound.h"

enum ParabeanieAction
{
    PARABEANIE_FLIES = 2,
    PARABEANIE_SWOOP_AIMS = 3,
    PARABEANIE_SWOOPS = 4,
    PARABEANIE_DESCENDS = 6,
    PARABEANIE_RUNS_ON_SPOT = 7, /* before it dashes at the hero */
    PARABEANIE_DASHES = 8
};

static void parabeanie_swoop_pull_up(struct Actor *obj);
static void parabeanie_dash_back_off(struct Actor *obj);
static void parabeanie_swoop_start(struct Actor *obj);
static void parabeanie_swoop_approach(struct Actor *obj);
static void parabeanie_swoop_aim(struct Actor *obj);
static void parabeanie_swoop_go_home(struct Actor *obj);
static void parabeanie_swoop_end(struct Actor *obj);
static void parabeanie_dash_start(struct Actor *obj);
static void parabeanie_dash_approach(struct Actor *obj);
static void parabeanie_dash_descend(struct Actor *obj);
static void parabeanie_dash_land(struct Actor *obj);
static s32 parabeanie_dash_touch(struct Actor *obj, struct Actor *partner, s32 face);
static s32 parabeanie_dash_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
static s32 parabeanie_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void parabeanie_dash_go_home(struct Actor *obj);
static void parabeanie_dash_end(struct Actor *obj);

static void parabeanie_swoop_dive(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ + PIXELS(8);

        obj->arrived = 1;
        obj->motionSpeed = FIXED(2);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, PARABEANIE_SWOOPS, SAME_SPRITE, 0);
        obj->timer = 8;

        obj->state = parabeanie_swoop_pull_up;
    }
}

static void parabeanie_swoop_pull_up(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer < 0)
    {
        obj->targetX = obj->target->part->homeX + PIXELS(40);
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(4);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, PARABEANIE_FLIES, SAME_SPRITE, 0);
        obj->state = parabeanie_swoop_go_home;
    }
}

static void parabeanie_dash_run(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(2);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, PARABEANIE_DASHES, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_RUN, -1);
        obj->timer = 24;

        obj->state = parabeanie_dash_back_off;
    }
}

static void parabeanie_dash_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer < 0)
    {
        sound_stop_song(SE_ENEMY_RUN);

        obj->targetX = obj->target->part->homeX + PIXELS(40);
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(4);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, PARABEANIE_FLIES, SAME_SPRITE, 0);
        obj->state = parabeanie_dash_go_home;
    }
}

u32 parabeanie_random(struct Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
        obj->state = parabeanie_swoop_start;
    else
        obj->state = parabeanie_dash_start;

    return 1;
}

/* It dives at the hero from the air. */
u32 parabeanie_swoop(struct Actor *obj)
{
    obj->state = parabeanie_swoop_start;
    return 1;
}

static void parabeanie_swoop_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        play_sound(SE_ENEMY_FLAP, -1);
        obj->state = parabeanie_swoop_approach;
    }
}

static void parabeanie_swoop_approach(struct Actor *obj)
{
    obj->targetX = obj->target->part->homeX + PIXELS(40);
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->part->homeZ;

    obj->arrived = 1;
    obj->motionSpeed = FIXED(2);
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, PARABEANIE_FLIES, SAME_SPRITE, 0);
    obj->state = parabeanie_swoop_aim;
}

static void parabeanie_swoop_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, PARABEANIE_SWOOP_AIMS, SAME_SPRITE, 0);
        obj->timer = 24;
        obj->state = parabeanie_swoop_dive;
    }
}

/* It lands in front of the hero and runs at them. */
u32 parabeanie_dash(struct Actor *obj)
{
    obj->state = parabeanie_dash_start;
    return 1;
}

static void parabeanie_swoop_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_remove(obj);

        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(6);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, PARABEANIE_FLIES, SAME_SPRITE, 0);
        obj->state = parabeanie_swoop_end;
    }
}

static void parabeanie_swoop_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_end_attack(obj);
}

static void parabeanie_dash_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        play_sound(SE_ENEMY_FLAP, -1);
        obj->state = parabeanie_dash_approach;
    }
}

static void parabeanie_dash_approach(struct Actor *obj)
{
    obj->targetX = obj->target->part->homeX + PIXELS(40);
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->part->homeZ;

    obj->arrived = 1;
    obj->motionSpeed = FIXED(5);
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, PARABEANIE_FLIES, SAME_SPRITE, 0);
    obj->state = parabeanie_dash_descend;
}

static void parabeanie_dash_descend(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_ENEMY_FLAP, -1);

        obj->targetX = obj->target->part->homeX + PIXELS(40);
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(5);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, PARABEANIE_DESCENDS, SAME_SPRITE, 0);
        obj->state = parabeanie_dash_land;
    }
}

static void parabeanie_dash_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_FALL_FLAT, -1);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = parabeanie_dash_touch;
        obj->handlers[CONTACT_JUMP] = parabeanie_dash_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = parabeanie_dash_hit_by_hammer;
        sprite_set_action(obj, PARABEANIE_RUNS_ON_SPOT, SAME_SPRITE, 0);
        obj->timer = 16;

        obj->state = parabeanie_dash_run;
    }
}

static s32 parabeanie_dash_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_attack_hit(obj, partner, face);
}

static s32 parabeanie_dash_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_jump(obj, partner, face);
}

static s32 parabeanie_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_hammer(obj, partner, face);
}

static void parabeanie_dash_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_remove(obj);

        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(6);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, PARABEANIE_FLIES, SAME_SPRITE, 0);
        obj->state = parabeanie_dash_end;
    }
}

static void parabeanie_dash_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_end_attack(obj);
}
