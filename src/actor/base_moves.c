/* Attacks of the Blooper, the Cheep Cheep and Puffer-Cheep, the Piranha Plants and the Gritty Goomba. */

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/actor_touch_flags.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/base_moves.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_inline.h"

/* The numbers of the leap: [0] Cheep Cheep, [1] Puffer-Cheep */
struct CheepLeapParams
{
    s32 dx; /* where it swims to, in pixels from the hero */
    s32 dy;
    s32 dh;
    s32 speed;
    s32 windUp; /* frames below the hero */
    s32 jumpHeight; /* in pixels above the hero's feet */
    s32 jumpSpeed;
    s32 topWait; /* frames at the top */
    s32 trailWait; /* frames between two pictures of its trail */
};
extern struct CheepLeapParams gCheepLeapParams[];

/* Up and a third of the way to the hero. */
void blooper_dive_stroke_1(struct Actor *obj)
{
    struct Actor *target;

    if (obj->sprite->flags.bits.animDone)
    {
        play_sound(0xD9, -1);
        target = obj->target;
        MOVE_TO(obj, target->part->homeX + ((obj->work.place.x << 8) - target->part->homeX) * 2 / 3,
                target->part->homeY + ((obj->work.place.y << 8) - target->part->homeY) * 2 / 3,
                (obj->work.place.z + 0x30) << 8, 0x380);
        sprite_set_action(obj, 4, 0, 0);
        obj->sprite->animSpeed = 0x10;
        effect_spawn_at(0x1071, BASE_PX(obj), obj);
        obj->state = blooper_dive_sink_1;
    }
}

/* Two thirds of the way. */
void blooper_dive_stroke_2(struct Actor *obj)
{
    struct Actor *target;

    if (obj->sprite->flags.bits.animDone)
    {
        sound_stop_song(0xD9);
        play_sound(0xD9, -1);
        target = obj->target;
        MOVE_TO(obj, target->part->homeX + ((obj->work.place.x << 8) - target->part->homeX) / 3,
                target->part->homeY + ((obj->work.place.y << 8) - target->part->homeY) / 3,
                (obj->work.place.z + 0x30) << 8, 0x380);
        sprite_set_action(obj, 4, 0, 0);
        obj->sprite->animSpeed = 0x10;
        effect_spawn_at(0x1071, BASE_PX(obj), obj);
        obj->state = blooper_dive_sink_2;
    }
}

/* From here on it can touch a hero who jumps. */
void blooper_dive_sink_2(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        MOVE_TO(obj, obj->baseX, obj->baseY, obj->baseZ - 0x3000, 0x280);
        sprite_set_action(obj, 5, 0, 0);
        obj_list_push_default(obj);
        obj->handlers[0] = blooper_dive_touch;
        obj->touchFlags.bits.skipHurt = 1;
        obj->timer = 0;
        obj->work.place.moved = 0;
        obj->state = blooper_dive_wind_up_3;
    }
}

/* Above the hero, higher when it has seen the hero jump. */
void blooper_dive_stroke_3(struct Actor *obj)
{
    struct Actor *target;

    if (obj->sprite->flags.bits.animDone)
    {
        sound_stop_song(0xD9);
        play_sound(0xD9, -1);
        target = obj->target;
        obj->targetX = target->part->homeX;
        obj->targetY = target->part->homeY;
        if (obj->work.place.moved == 0)
        {
            obj->targetZ = (obj->work.place.z + 0x30) << 8;
        }
        else
        {
            obj->targetZ = (obj->work.place.z + 0x48) << 8;
        }
        START_MOVE(obj, 0x380);
        sprite_set_action(obj, 4, 0, 0);
        obj->sprite->animSpeed = 0x10;
        effect_spawn_at(0x1071, BASE_PX(obj), obj);
        obj->state = blooper_dive_drop;
    }
}

void blooper_dive_drop(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0xD9);
        play_sound(0xD9, -1);
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        if (obj->timer == 0)
            obj->targetZ = obj->baseZ - 0x5000;
        else
            obj->targetZ = obj->baseZ - 0x6000;
        START_MOVE(obj, 0x280);
        sprite_set_action(obj, 5, 0, 0);
        obj->state = blooper_dive_return;
    }
}

void blooper_dive_return(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        MOVE_TO(obj, obj->work.place.x << 8, obj->work.place.y << 8, obj->work.place.z << 8, 0x300);
        sprite_set_action(obj, 6, 0, 0);
        obj->sprite->oam.bits.flipX = 0;
        obj->state = blooper_dive_land;
    }
}

s32 blooper_dive_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    partner_link_update(obj, partner, kind);
    obj->motionLeft = 0;
    obj->state = blooper_dive_return;
    return 0;
}

void blooper_dive_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = blooper_dive_end;
    }
}

/* Notes in place.moved whether the hero has jumped, and in timer how long it took. */
void blooper_dive_wind_up_3(struct Actor *obj)
{
    if ((u16)obj->timer <= 0x3FFF && obj->target->baseZ > 0)
    {
        obj->work.place.moved = 1;
    }
    obj->timer++;
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = blooper_dive_stroke_3;
    }
}

void blooper_dive_sink_1(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        MOVE_TO(obj, obj->baseX, obj->baseY, obj->baseZ - 0x3000, 0x280);
        sprite_set_action(obj, 5, 0, 0);
        obj->state = blooper_dive_wind_up_2;
    }
}

/* The Blooper's attack: swims to the hero in three strokes, sinking after each, and drops on it. Its place on
 * the field is kept in work.place. */
s32 blooper_dive(struct Actor *obj)
{
    obj->work.place.x = obj->baseX / 0x100;
    obj->work.place.y = obj->baseY / 0x100;
    obj->work.place.z = obj->baseZ / 0x100;
    obj->state = blooper_dive_start;
    return 1;
}

void blooper_dive_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void blooper_dive_wind_up_2(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = blooper_dive_stroke_2;
    }
}

void blooper_dive_start(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = blooper_dive_wind_up_1;
    }
}

void blooper_dive_wind_up_1(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = blooper_dive_stroke_1;
    }
}

/* Every pick.duration frames, where it swims. */
void cheep_spawn_trail(struct Actor *obj)
{
    if (++obj->work.pick.frame >= obj->work.pick.duration)
    {
        obj->work.pick.frame = 0;
        if (obj->work.pick.variant == 0)
        {
            effect_spawn_at(0x125C, BASE_PX(obj), obj);
        }
        else
        {
            effect_spawn_at(0x1274, BASE_PX(obj), obj);
        }
    }
}

void cheep_leap_dive(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        if (obj->work.pick.variant == 0)
        {
            effect_spawn_at(0x1254, BASE_PX(obj), obj);
            play_sound(0x88, -1);
        }
        else
        {
            effect_spawn_at(0x126C, BASE_PX(obj), obj);
            play_sound(0x88, -1);
        }
        obj->state = cheep_leap_swim;
    }
}

void cheep_leap_swim(struct Actor *obj)
{
    s32 variant;

    if (obj->sprite->flags.bits.animDone)
    {
        variant = obj->work.pick.variant;
        MOVE_TO(obj, obj->target->part->homeX + (gCheepLeapParams[variant].dx << 8),
                obj->target->part->homeY + (gCheepLeapParams[variant].dy << 8),
                obj->target->part->homeZ + (gCheepLeapParams[variant].dh << 8),
                gCheepLeapParams[variant].speed);
        sprite_set_action(obj, 3, 0, 0);
        obj->work.pick.frame = 0;
        obj->work.pick.duration = gCheepLeapParams[variant].trailWait;
        if (obj->work.pick.variant == 0)
        {
            play_sound(0xD8, -1);
        }
        else
        {
            play_sound(0xD9, -1);
        }
        obj->state = cheep_leap_arrive;
    }
}

void cheep_leap_jump(struct Actor *obj)
{
    s32 variant;

    cheep_spawn_trail(obj);

    if (obj->sprite->flags.bits.animDone)
    {
        variant = obj->work.pick.variant;
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ + (gCheepLeapParams[variant].jumpHeight << 8);
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = gCheepLeapParams[variant].jumpSpeed;
        obj->motionStart = 0;
        start_motion(obj);
        obj_list_push_default(obj);
        sprite_set_action(obj, 6, 0, 0);
        obj->state = cheep_leap_top;
    }
}

void cheep_leap_top(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (obj->motionLeft == 0)
    {
        s32 variant = obj->work.pick.variant;

        obj->timer = gCheepLeapParams[variant].topWait;
        obj->state = cheep_leap_fall_back;
    }
}

void cheep_leap_arrive(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (obj->motionLeft == 0)
    {
        s32 paramIdx;

        sprite_set_action(obj, 4, 0, 0);
        paramIdx = obj->work.pick.variant;
        obj->timer = gCheepLeapParams[paramIdx].windUp;
        if (obj->work.pick.variant == 0)
        {
            sound_stop_song(0xD8);
            play_sound(0x88, -1);
        }
        else
        {
            sound_stop_song(0xD9);
            play_sound(0x88, -1);
        }
        obj->state = cheep_leap_wind_up;
    }
}

/* The Puffer-Cheep does the same with its own numbers. */
s32 puffer_cheep_leap(struct Actor *obj)
{
    obj->work.pick.variant = 1;
    obj->state = cheep_leap_dive;
    return 1;
}

/* The Cheep Cheep's attack: dives, swims to the hero and leaps up from below. */
s32 cheep_cheep_leap(struct Actor *obj)
{
    obj->work.pick.variant = 0;
    obj->state = cheep_leap_dive;
    return 1;
}

void cheep_leap_fall_back(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void cheep_leap_wind_up(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            sprite_set_action(obj, 5, 0, 0);
            obj->state = cheep_leap_jump;
        }
    }
}

/* The action shows who it aims at: 3 to 5 for Mario, 7 to 9 for Luigi. */
void piranha_plant_spit_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        play_sound(0, -1);
        if (obj->work.aim.variant == 0)
        {
            play_sound(0x88, -1);
        }
        else
        {
            play_sound(0x88, -1);
        }
        switch (obj->work.aim.hero & 1)
        {
        case 0:
            sprite_set_action(obj, 3, 0, 0);
            obj->timer = 4;
            break;
        case 1:
            sprite_set_action(obj, 7, 0, 0);
            obj->timer = 4;
            break;
        }
        obj->state = piranha_plant_spit_aim;
    }
}

/* aim.hero 2 to 4: at the upper, middle or lower left of the field instead of a hero. */
void piranha_plant_spit_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        play_sound(0, -1);
        effect_spawn_at(0xC7F, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        if (obj->work.aim.hero == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 9, 0, 0);
        }
        /* spawned 0x11 px to the left and 0x13 px up, facing the way the actor faces */
        if (obj->work.aim.variant == 0)
        {
            shot = obj_spawn(obj->part, 0x40CB, obj->baseX / 0x100 - 0x11, obj->baseY / 0x100 + 2,
                             obj->baseZ / 0x100 + 0x13, obj->sprite->oam.bits.flipX, 1);
        }
        else
        {
            shot = obj_spawn(obj->part, 0x40CE, obj->baseX / 0x100 - 0x11, obj->baseY / 0x100,
                             obj->baseZ / 0x100 + 0x13, obj->sprite->oam.bits.flipX, 1);
        }
        obj->child = shot;
        obj_child_flags(obj, shot, 1);
        shot->handler68 = actor_end_attack;
        share_attack(shot, obj);
        obj_list_push_default(shot);
        shot->handlers[1] = NULL;
        shot->handlers[2] = NULL;
        shot->handlers[3] = NULL;
        shot->drawGroup = 3;
        /* start point in pixels; targetX/Y become the flight vector (8.8 fixed point) */
        shot->u.dx = shot->baseX / 0x100;
        shot->dy = shot->baseY / 0x100;
        switch (obj->work.aim.hero)
        {
        case 0:
        case 1:
            shot->targetX = obj->target->part->homeX + shot->u.dx * -0x100;
            shot->targetY = obj->target->part->homeY + shot->dy * -0x100;
            break;
        case 2:
            shot->targetX = shot->u.dx * -0x100 + 0x3000;
            shot->targetY = shot->dy * -0x100 + 0x3000;
            break;
        case 3:
            shot->targetX = shot->u.dx * -0x100 + 0x3000;
            shot->targetY = 0x6800 + shot->dy * -0x100;
            break;
        default:
            shot->targetX = shot->u.dx * -0x100 + 0x3000;
            shot->targetY = 0x9800 + shot->dy * -0x100;
            break;
        }
        shot->state = piranha_ball_fly;
        obj->state = piranha_plant_spit_end;
        if (obj->work.aim.variant == 0)
        {
            play_sound(0x9C, -1);
        }
        else
        {
            play_sound(0x85, -1);
        }
    }
}

/* Spits a seed at (place.x, place.y); a farther throw is higher. */
void piranha_plant_sow_spit(struct Actor *obj)
{
    struct Actor *child;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 curve;
    s32 half;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        effect_spawn_at(0xC8E, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        child = obj_spawn(obj->part, 0x40CC, obj->baseX / 0x100, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 0x18, obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 1);
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        obj_list_push_default(child);
        child->handlers[1] = NULL;
        child->handlers[2] = NULL;
        child->handlers[3] = NULL;
        child->drawGroup = 3;

        /* start in pixels, target 8.8 */
        child->targetX = obj->work.place.x << 8;
        child->targetY = obj->work.place.y << 8;
        child->u.dx = child->baseX / 0x100;
        child->dy = child->baseY / 0x100;
        child->dh = child->baseZ / 0x100;
        dx = child->targetX - child->baseX;
        dy = child->targetY - child->baseY;
        dist = SQRT(dx * dx + dy * dy);

        /* height = top - curve * (frames from the top)^2 */
        if (dist <= 0x2FFF)
        {
            duration = dist / 0x80;
            half = duration / 2 - 5;
            curve = 0x1E00 / (half * half);
            child->targetZ = 0x1E;
        }
        else
        {
            duration = dist / 0x100;
            half = duration / 2 - 5;
            curve = 0x5000 / (half * half);
            child->targetZ = 0x50;
        }
        if (curve == 1)
        {
            curve = 2;
        }
        child->work.arc.curve = -curve;
        child->work.arc.frames = duration;
        child->work.arc.dx = dx;
        child->work.arc.dy = dy;
        child->timer = 0;
        child->state = piranha_seed_fly;
        obj->state = piranha_plant_sow_wait;
        play_sound(0x57, -1);
    }
}

/* The seed has landed: a sprout grows there. */
void piranha_plant_sow_grow(struct Actor *obj)
{
    struct Actor *spawned;

    if (obj->child == NULL)
    {
        play_sound(0xAE, -1);
        effect_spawn_at(0xC95, obj->work.place.x, obj->work.place.y + 2, obj->baseZ / 256, obj);
        spawned = obj_spawn(obj->part, 0x4011, obj->work.place.x, obj->work.place.y, obj->baseZ,
                            obj->sprite->oam.bits.flipX, 1);
        sprite_set_action(spawned, 0xC, 0, 0);
        obj->child = spawned;
        obj_child_flags(obj, spawned, 1);
        spawned->handler68 = actor_end_attack;
        spawned->target = obj->target;
        spawned->attack = NULL;
        obj->timer = 1;
        obj->state = enemy_go_home_when_there;
    }
}

void piranha_seed_fly(struct Actor *obj)
{
    s32 fromPeak;
    s32 drop;

    obj->sprite->rotation += 0x800;
    obj->posX = (obj->work.arc.dx * obj->timer) / obj->work.arc.frames + (obj->u.dx << 8);
    obj->posY = (obj->work.arc.dy * obj->timer) / obj->work.arc.frames + (obj->dy << 8);
    fromPeak = obj->timer + 6;
    fromPeak -= obj->work.arc.frames / 2;
    drop = fromPeak * fromPeak;
    drop = obj->work.arc.curve * drop;
    obj->posZ = drop + (obj->targetZ << 8) + (obj->dh << 8);
    obj->timer++;
    if (obj->posZ <= 0x3FF)
    {
        obj->timer = -1;
        obj_release(obj);
    }
}

void piranha_plant_sow_wait(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = piranha_plant_sow_grow;
    }
}

/* On the straight line from (dx, dy) over the target until it is off the screen. */
void piranha_ball_fly(struct Actor *obj)
{
    s32 newX;

    obj->sprite->rotation += 0x1600;
    newX = obj->posX;
    newX += -0x280;
    obj->posX = newX;
    obj->posY = ((newX - (obj->u.dx << 8)) * obj->targetY) / obj->targetX + (obj->dy << 8);
    if (newX < -0x20)
    {
        obj_release(obj);
    }
}

void piranha_plant_spit_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void piranha_plant_spit_aim(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            if ((obj->work.aim.hero & 1) == 0)
            {
                sprite_set_action(obj, 4, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 8, 0, 0);
            }
            obj->state = piranha_plant_spit_shoot;
        }
    }
}

s32 piranha_plant_spark_at_row(struct Actor *obj)
{
    if ((u32)obj->work.aim.hero > 2)
        obj->work.aim.hero = 2;
    else
        obj->work.aim.hero += 2;
    obj->work.aim.variant = 1;
    obj->state = piranha_plant_spit_start;
    return 1;
}

s32 piranha_plant_spark(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->work.aim.variant = 1;
    obj->state = piranha_plant_spit_start;
    return 1;
}

/* Lets the sprout wither. */
s32 piranha_plant_clear_sprout(struct Actor *obj)
{
    obj->state = piranha_plant_clear_sprout_now;
    return 1;
}

/* Spits past the heroes: attack parameter 0 to 2 is the row. */
s32 piranha_plant_fire_at_row(struct Actor *obj)
{
    if ((u32)obj->work.aim.hero > 2)
        obj->work.aim.hero = 2;
    else
        obj->work.aim.hero += 2;
    obj->work.aim.variant = 0;
    obj->state = piranha_plant_spit_start;
    return 1;
}

/* Spits a seed that grows into another Piranha Plant. */
s32 piranha_plant_sow(struct Actor *obj)
{
    obj->state = piranha_plant_sow_start;
    return 1;
}

/* The red Piranha Plant spits a fireball at the hero, the blue one (piranha_plant_spark) a ball of lightning. */
s32 piranha_plant_fire(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->work.aim.variant = 0;
    obj->state = piranha_plant_spit_start;
    return 1;
}

void piranha_plant_clear_sprout_now(struct Actor *obj)
{
    if (obj->child != NULL)
    {
        obj_release(obj->child);
    }
    obj->state = enemy_go_home_when_there;
}

void piranha_plant_sow_start(struct Actor *obj)
{
    if (obj->child != NULL)
    {
        obj->state = enemy_go_home_when_there;
    }
    else if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->state = piranha_plant_sow_spit;
    }
}

void piranha_plant_spit_start(struct Actor *obj)
{
    if (obj->child != NULL)
    {
        obj_release(obj->child);
    }
    if (is_state_busy() == 0)
    {
        switch (obj->work.aim.hero & 1)
        {
        case 0:
            sprite_set_action(obj, 2, 0, 0);
            break;
        case 1:
            sprite_set_action(obj, 6, 0, 0);
            break;
        }
        obj->state = piranha_plant_spit_inhale;
    }
}

void gritty_goomba_charge_run(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj_list_push_default(obj);
        obj->handlers[0] = gritty_goomba_touch;
        obj->handlers[2] = gritty_goomba_hit_by_hammer;
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->baseZ, 0x199);
        sprite_set_action(obj, 9, 0, 0);
        effect_spawn_at(0xED2, BASE_PX(obj), obj);
        obj->timer = 0;
        obj->state = gritty_goomba_charge_dust;
        play_sound(0x81, -1);
    }
}

void gritty_goomba_charge_dust(struct Actor *obj)
{
    if (++obj->timer > 15)
    {
        effect_spawn_at(0xED2, BASE_PX(obj), obj);
        obj->timer = 0;
    }
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        obj->timer = 8;
        obj->state = gritty_goomba_charge_end;
    }
}

s32 gritty_goomba_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 found = hammer_contact_check(obj, partner, kind);

    if (found != 0)
    {
        return found;
    }
    sound_stop_song(0x81);
    resolve_contact_action(partner, obj, obj->posX / 0x100, obj->posZ / 0x100,
                           HIT_BY(partner) | HIT_HAMMER | HIT_COUNTER);
    obj->state = enemy_go_home_when_there;
    return 0;
}

s32 gritty_goomba_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x81);
    partner_link_update(obj, partner, 0xFF);
    obj->state = enemy_go_home_when_there;
    return 0;
}

void gritty_goomba_charge_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* The Gritty Goomba's attack: walks to the middle, shows who it is after and runs into that hero. */
u32 gritty_goomba_charge(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = gritty_goomba_charge_start;
    return 1;
}

void gritty_goomba_charge_start(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = gritty_goomba_charge_dig_out;
    }
}

void gritty_goomba_charge_dig_out(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        effect_spawn_at(0xE92, BASE_PX(obj), obj);
        sprite_set_action(obj, 3, 0, 0);
        obj->state = gritty_goomba_charge_approach;
        play_sound(0x127, -1);
    }
}

void gritty_goomba_charge_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        MOVE_TO(obj, 0x6800, obj->work.place.y << 8, obj->baseZ, 0x200);
        sprite_set_action(obj, 4, 0, 0);
        obj->state = gritty_goomba_charge_show_target;
        play_sound(0x81, -1);
    }
}

void gritty_goomba_charge_show_target(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        if (obj->work.aim.hero == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 7, 0, 0);
        }
        obj->timer = 4;
        obj->state = gritty_goomba_charge_wind_up;
    }
}

void gritty_goomba_charge_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer < 0)
        {
            if (obj->work.aim.hero == 0)
            {
                sprite_set_action(obj, 6, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 8, 0, 0);
            }
            obj->state = gritty_goomba_charge_run;
        }
    }
}
