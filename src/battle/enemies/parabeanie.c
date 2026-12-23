/* Attacks of the Parabeanie: it swoops down on the hero or runs at it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/damage.h"
#include "battle/enemies/parabeanie.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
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

void parabeanie_swoop_dive(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ + PIXELS(8),
                0x200);
        sprite_set_action(obj, PARABEANIE_SWOOPS, 0, 0);
        obj->timer = 8;
        obj->state = parabeanie_swoop_pull_up;
    }
}

void parabeanie_swoop_pull_up(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer < 0)
    {
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(40), obj->target->part->homeY, obj->part->homeZ,
                0x400);
        sprite_set_action(obj, PARABEANIE_FLIES, 0, 0);
        obj->state = parabeanie_swoop_go_home;
    }
}

void parabeanie_dash_run(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x200);
        sprite_set_action(obj, PARABEANIE_DASHES, 0, 0);
        play_sound(SE_ENEMY_RUN, -1);
        obj->timer = 0x18;
        obj->state = parabeanie_dash_back_off;
    }
}

void parabeanie_dash_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer < 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(40), obj->target->part->homeY,
                obj->target->part->homeZ, 0x400);
        sprite_set_action(obj, PARABEANIE_FLIES, 0, 0);
        obj->state = parabeanie_dash_go_home;
    }
}

void parabeanie_dash_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_remove(obj);
        MOVE_HOME(obj, 0x600);
        sprite_set_action(obj, PARABEANIE_FLIES, 0, 0);
        obj->state = parabeanie_dash_end;
    }
}

void parabeanie_swoop_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_remove(obj);
        MOVE_HOME(obj, 0x600);
        sprite_set_action(obj, PARABEANIE_FLIES, 0, 0);
        obj->state = parabeanie_swoop_end;
    }
}

/* It lands in front of the hero and runs at them. */
u32 parabeanie_dash(struct Actor *obj)
{
    obj->state = parabeanie_dash_start;
    return 1;
}

/* It dives at the hero from the air. */
u32 parabeanie_swoop(struct Actor *obj)
{
    obj->state = parabeanie_swoop_start;
    return 1;
}

u32 parabeanie_random(struct Actor *obj)
{
    if (RANDOM(1) != 0)
        obj->state = parabeanie_swoop_start;
    else
        obj->state = parabeanie_dash_start;
    return 1;
}

void parabeanie_dash_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_end_attack(obj);
}

void parabeanie_dash_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        play_sound(SE_ENEMY_FLAP, -1);
        obj->state = parabeanie_dash_approach;
    }
}

void parabeanie_swoop_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_end_attack(obj);
}

void parabeanie_swoop_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        play_sound(SE_ENEMY_FLAP, -1);
        obj->state = parabeanie_swoop_approach;
    }
}

void parabeanie_dash_approach(struct Actor *obj)
{
    MOVE_TO(obj, obj->target->part->homeX + PIXELS(40), obj->target->part->homeY, obj->part->homeZ, 0x500);
    sprite_set_action(obj, PARABEANIE_FLIES, 0, 0);
    obj->state = parabeanie_dash_descend;
}

void parabeanie_swoop_approach(struct Actor *obj)
{
    MOVE_TO(obj, obj->target->part->homeX + PIXELS(40), obj->target->part->homeY, obj->part->homeZ, 0x200);
    sprite_set_action(obj, PARABEANIE_FLIES, 0, 0);
    obj->state = parabeanie_swoop_aim;
}

void parabeanie_dash_descend(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_ENEMY_FLAP, -1);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(40), obj->target->part->homeY,
                obj->target->part->homeZ, 0x500);
        sprite_set_action(obj, PARABEANIE_DESCENDS, 0, 0);
        obj->state = parabeanie_dash_land;
    }
}

void parabeanie_swoop_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, PARABEANIE_SWOOP_AIMS, 0, 0);
        obj->timer = 0x18;
        obj->state = parabeanie_swoop_dive;
    }
}

void parabeanie_dash_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_FALL_FLAT, -1);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = parabeanie_dash_touch;
        obj->handlers[CONTACT_JUMP] = parabeanie_dash_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = parabeanie_dash_hit_by_hammer;
        sprite_set_action(obj, PARABEANIE_RUNS_ON_SPOT, 0, 0);
        obj->timer = 0x10;
        obj->state = parabeanie_dash_run;
    }
}

s32 parabeanie_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_hammer(obj, partner, face);
}

s32 parabeanie_dash_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_jump(obj, partner, face);
}

s32 parabeanie_dash_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_attack_hit(obj, partner, face);
}
