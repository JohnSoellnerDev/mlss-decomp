/* Attacks of the Sniper Bill (a shot, then itself as a bullet), the Glurp (three attacks at close range) and
 * the Goomdiver (a hop, and a swim along a curved path). */

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/spline_path.h"
#include "actor/pose_steps.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "actor/actor_inline.h"
#include "actor/actor_shot.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "system/ram_routines.h"
#include "system/link_window.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"

/* The sights on the hero tell which of the two shots comes. */
void sniper_bill_fire_aim(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        play_sound(0x3A, -1);
        if (obj->dy == 0)
        {
            effect_spawn_at(0xDCE, HOME_PX(obj->target->part), obj);
        }
        else
        {
            effect_spawn_at(0xE1F, HOME_PX(obj->target->part), obj);
        }
        obj->state = sniper_bill_fire_shoot;
    }
}

/* The shot flies along the line from the muzzle to the hero. */
void sniper_bill_fire_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        effect_spawn_at(0xE64, BASE_PX(obj), obj);
        shot = actor_spawn(obj->part, 0x4132, obj->baseX / 0x100 - 0x20, obj->baseY / 0x100 + 2,
                           obj->baseZ / 0x100 + 0x10, obj->sprite->oam.bits.flipX, 1);
        obj->child = shot;
        obj_child_flags(obj, shot, 2);
        SEND_SHOT(shot, obj);
        shot->handlers[1] = sniper_shot_hit_by_jump;
        shot->handlers[2] = sniper_shot_hit_by_jump;
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        shot->work.line.homeX = obj->work.line.homeX;
        shot->work.line.homeY = obj->work.line.homeY;
        shot->work.line.x = obj->baseX - 0x2000;
        shot->work.line.y = obj->baseY;
        shot->targetX = obj->target->part->homeX;
        shot->targetY = obj->target->part->homeY;
        if (obj->dy == 0)
        {
            shot->state = sniper_shot_fly_fast;
            shot->u.dx = 0x40;
        }
        else
        {
            shot->state = sniper_shot_fly_slow;
            shot->u.dx = 2;
        }
        play_sound(0x85, -1);
        obj->state = sniper_bill_fire_lean;
    }
}

/* Now the Bill itself takes off; the flame behind it is an actor of its own. */
void sniper_bill_fire_launch(struct Actor *obj)
{
    struct Actor *effect;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->dh = 1;
        contact_list_add_enemy(obj);
        obj->handlers[1] = sniper_bill_hit_by_jump;
        obj->handlers[2] = sniper_bill_hit_by_jump;
        obj->touchFlags.bits.skipHurt = 1;
        effect = actor_spawn(obj->part, 0x4131, BASE_PX(obj), obj->sprite->oam.bits.flipX, 1);
        effect->flags.bits.noShadow = 1;
        pass_hit_flags(effect, obj);
        effect->onEnd = actor_end_attack;
        share_attack(effect, obj);
        effect->drawGroup = obj->drawGroup;
        effect->state = sniper_bill_flame_wait;
        obj->timer = 0;
        play_sound(0x86, -1);
        obj->state = sniper_bill_fire_fly;
    }
}

/* Past the hero and off the left edge, then in again from the right. */
void sniper_bill_fire_fly(struct Actor *obj)
{
    s32 lineDX = obj->work.line.homeX - obj->targetX;
    s32 lineDY = obj->work.line.homeY - obj->targetY;

    if (obj->dy != 0)
    {
        obj->u.dx += 0x10;
    }
    else
    {
        obj->u.dx += 0x13;
    }
    obj->posX -= obj->u.dx;
    obj->posY = (obj->posX - obj->work.line.homeX) * lineDY / lineDX + obj->work.line.homeY;
    if (++obj->timer > 7)
    {
        obj->timer = 0;
        effect_spawn_at(0xE72, BASE_PX(obj), obj);
    }
    if (obj->posX < -0x20)
    {
        contact_list_remove(obj);
        obj->posX = 0x11000;
        obj->posY = obj->work.line.homeY;
        obj->state = sniper_bill_fire_return;
    }
}

/* x speeds up, y follows the line. */
#define SNIPER_SHOT_FLY(obj, accel)                                                      \
    {                                                                                    \
        s32 screen[3];                                                                   \
        s32 lineDX = obj->work.line.x - obj->targetX;                                    \
        s32 lineDY = obj->work.line.y - obj->targetY;                                    \
                                                                                         \
        obj->u.dx += accel;                                                              \
        obj->posX -= obj->u.dx;                                                          \
        obj->posY = (obj->posX - obj->work.line.x) * lineDY / lineDX + obj->work.line.y; \
        get_screen_pos(obj, screen);                                                     \
        if (++obj->timer > 0xB)                                                          \
        {                                                                                \
            obj->timer = 0;                                                              \
            effect_spawn_at(0xE7A, BASE_PX(obj), obj);                                   \
        }                                                                                \
        if (screen[0] < -0x20)                                                           \
        {                                                                                \
            actor_release(obj);                                                          \
        }                                                                                \
    }

void sniper_shot_fly_fast(struct Actor *obj)
{
    SNIPER_SHOT_FLY(obj, 0xC);
}

void sniper_shot_fly_slow(struct Actor *obj)
{
    SNIPER_SHOT_FLY(obj, 4);
}

s32 sniper_shot_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind)
{
    s32 contact = jump_contact_check(obj, other, kind);

    if (contact != 0)
    {
        return contact;
    }
    obj->u.dx /= 2;
    obj->dy = 0;
    obj->dh = 0;
    sprite_set_action(obj, 1, 0, 0);
    obj->state = sniper_shot_fall;
    return 0;
}

/* A jump on the flying Bill sends it home at once. */
s32 sniper_bill_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 found;

    found = jump_contact_check(obj);
    if (found != 0)
        return found;
    contact_list_remove(obj);
    obj->sprite->oam.bits.flipX = 0;
    obj->targetX = obj->work.line.homeX;
    obj->targetY = obj->work.line.homeY;
    obj->flags.bits.absTarget = 1;
    obj->motionSpeed = 0x300;
    obj->motionStart = found;
    start_motion(obj);
    sprite_set_action(obj, 7, 0, 0);
    obj->state = sniper_bill_fire_stomped;
    return 0;
}

/* Burns until the Bill is back (its dh is the flag). */
void sniper_bill_flame_wait(struct Actor *obj)
{
    if (obj->part->body.dh == 0)
    {
        actor_release(obj);
    }
}

void sniper_bill_fire_return(struct Actor *obj)
{
    if (obj->dy != 0)
    {
        obj->u.dx += 0x10;
    }
    else
    {
        obj->u.dx += 0x13;
    }
    obj->posX -= obj->u.dx;
    if (obj->posX < obj->work.line.homeX)
    {
        obj->dh = 0;
        obj->posX = obj->work.line.homeX;
        sprite_set_action(obj, 8, 0, 0);
        obj->state = sniper_bill_fire_end;
    }
}

void sniper_bill_fire_lean(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = sniper_bill_fire_launch;
    }
}

/* dy tells the two attacks apart: 0 the fast shot, 1 the slow one. line.home is where the Bill stands. */
s32 sniper_bill_fire_slow(struct Actor *obj)
{
    obj->u.dx = 0x100;
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->work.line.homeX = obj->posX;
    obj->work.line.homeY = obj->posY;
    obj->dy = 1;
    obj->state = sniper_bill_fire_start;
    return 1;
}

s32 sniper_bill_fire_fast(struct Actor *obj)
{
    obj->u.dx = 0x100;
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->work.line.homeX = obj->posX;
    obj->work.line.homeY = obj->posY;
    obj->dy = 0;
    obj->state = sniper_bill_fire_start;
    return 1;
}

void sniper_shot_fall(struct Actor *obj)
{
    s32 sx;
    s32 sy;
    s32 sz;

    obj->posX = obj->baseX - obj->u.dx;
    obj->posZ = obj->baseZ - obj->dh;
    obj->dh += 0x20;
    sx = obj->posX / 0x100;
    sy = obj->posY / 0x100;
    sz = obj->posZ / 0x100;
    world_to_screen(&sx, &sy, &sz, 0);
    if (sy > 0x110)
    {
        actor_release(obj);
    }
    else if (sx < -0x10)
    {
        actor_release(obj);
    }
}

void sniper_bill_fire_stomped(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->sprite->oam.bits.flipX = 1;
        obj->dh = 0;
        obj->posX = obj->work.line.homeX;
        sprite_set_action(obj, 8, 0, 0);
        obj->state = sniper_bill_fire_end;
    }
}

void sniper_bill_fire_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        void (*onArrive)(struct Actor *) = obj->onEnd;

        if (onArrive != NULL)
        {
            onArrive(obj);
        }
        obj->attack = NULL;
    }
}

void sniper_bill_fire_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = sniper_bill_fire_aim;
    }
}

/* Where it stops: in front of the hero to strike, 64 pixels away to spit, or right on the hero. */
void glurp_attack_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct ActorPart *ownerPart;
        s32 mode;

        switch (obj->work.pick.variant)
        {
        case 0:
            obj->targetX = (ownerPart = obj->target->part)->homeX + 0x1800;
            obj->targetY = ownerPart->homeY - 2;
            obj->targetZ = ownerPart->homeZ;
            break;
        case 1:
            obj->targetX = (ownerPart = obj->target->part)->homeX + 0x4000;
            obj->targetY = ownerPart->homeY - 2;
            obj->targetZ = ownerPart->homeZ;
            break;
        case 2:
            obj->targetX = (ownerPart = obj->target->part)->homeX;
            obj->targetY = ownerPart->homeY + 2;
            obj->targetZ = ownerPart->homeZ;
            break;
        }
        START_MOVE(obj, 0x180);
        sprite_set_action(obj, 3, 0, 0);
        mode = obj->work.pick.variant;
        if (mode == 0)
        {
            play_sound(0x5C, -1);
            obj->state = glurp_strike_arrive;
        }
        else if (mode == 1)
        {
            play_sound(0x5C, -1);
            obj->state = glurp_spit_arrive;
        }
        else
        {
            play_sound(0x5C, -1);
            obj->state = glurp_cover_arrive;
        }
    }
}

void glurp_spit_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        shot = actor_spawn(obj->part, 0x410E, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100,
                           obj->baseZ / 0x100 + 8, obj->sprite->oam.bits.flipX, 1);
        obj->child = shot;
        shot->flags.bits.noShadow = 1;
        pass_hit_flags(shot, obj);
        shot->state = glurp_spittle_start;
        SEND_SHOT(shot, obj);
        shot->handlers[0] = glurp_spittle_touch;
        shot->handlers[1] = glurp_spittle_hit_by_jump;
        shot->drawGroup = obj->drawGroup;
        play_sound(0x114, -1);
        obj->state = glurp_attack_go_home;
    }
}

s32 glurp_spittle_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 contact = jump_contact_check(obj);

    if (contact != 0)
    {
        return contact;
    }
    effect_spawn_at(0x110F, BASE_PX(obj), obj);
    actor_release(obj);
    return 0;
}

s32 glurp_spittle_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(obj, partner, 0xFF);
    effect_spawn_at(0x1118, BASE_PX(obj), obj);
    actor_release(obj);
    return 0;
}

void glurp_spittle_start(struct Actor *obj)
{
    obj->posX -= 0x166;
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->timer = 8;
        obj->state = glurp_spittle_fly;
    }
}

void glurp_cover_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x5C);
        sprite_set_action(obj, 4, 0, 0);
        obj->state = glurp_cover_wind_up;
    }
}

void glurp_spit_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x5C);
        sprite_set_action(obj, 4, 0, 0);
        obj->state = glurp_spit_wind_up;
    }
}

void glurp_attack_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        MOVE_HOME(obj, 0x180);
        obj->state = glurp_attack_back_home;
    }
}

/* Only this attack can be stopped with the hammer. */
void glurp_strike_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x5C);
        contact_list_add_enemy(obj);
        obj->handlers[2] = glurp_hit_by_hammer;
        sprite_set_action(obj, 4, 0, 0);
        obj->state = glurp_strike_wind_up;
    }
}

s32 glurp_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 slot = enemy_hit_by_hammer(obj, partner, kind);

    if (slot != 0)
    {
        return slot;
    }
    obj->motionLeft = 0;
    sprite_set_action(obj, 1, 0, 0);
    obj->timer = 0x1E;
    obj->state = glurp_hit_wait;
    return 0;
}

/* No Glurp uses this one: it stands over the hero. */
s32 glurp_cover(struct Actor *obj)
{
    obj->work.pick.variant = 2;
    obj->state = glurp_attack_start;
    return 1;
}

s32 glurp_spit(struct Actor *obj)
{
    obj->work.pick.variant = 1;
    obj->state = glurp_attack_start;
    return 1;
}

s32 glurp_strike(struct Actor *obj)
{
    obj->work.pick.variant = 0;
    obj->state = glurp_attack_start;
    return 1;
}

void glurp_spittle_fly(struct Actor *obj)
{
    obj->posX -= 0x166;
    if (obj->posX / 0x100 <= -0x20)
    {
        actor_release(obj);
    }
}

void glurp_cover_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xC, 0, 0);
        obj->timer = 8;
        obj->state = glurp_cover_hit;
    }
}

void glurp_spit_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = glurp_spit_inhale;
    }
}

void glurp_attack_back_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = glurp_attack_end;
    }
}

void glurp_strike_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = glurp_strike_raise;
    }
}

void glurp_attack_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = glurp_attack_approach;
    }
}

void glurp_hit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->state = enemy_go_home_when_there;
    }
}

void glurp_cover_hit(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer < 0)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        play_sound(0x83, -1);
        obj->state = glurp_attack_recover;
    }
}

void glurp_spit_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->timer = 4;
        sprite_set_action(obj, 9, 0, 0);
        effect_spawn_at(0x10F5, BASE_PX(obj), obj);
        obj->state = glurp_spit_open_mouth;
    }
}

void glurp_attack_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void glurp_attack_recover(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = glurp_attack_go_home;
    }
}

void glurp_strike_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->timer = 1;
        obj->state = glurp_strike_hit;
    }
}

void glurp_spit_open_mouth(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer < 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        effect_spawn_at(0x1107, BASE_PX(obj), obj);
        obj->state = glurp_spit_shoot;
    }
}

void glurp_strike_hit(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer < 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, 0x1428);
        obj->handlers[2] = glurp_hit_by_hammer;
        play_sound(0x83, -1);
        obj->state = glurp_attack_recover;
    }
}

/* The arc is a parabola: the peak lies 0x1000 above the start, at half of the frames. */
void goomdiver_hop_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        s32 distX;
        s32 distY;
        s32 frames;
        s32 curve;
        struct Actor *target;

        contact_list_add_enemy(obj);
        play_sound(0xD8, -1);
        target = obj->target;
        obj->targetX = target->part->homeX;
        obj->targetY = target->part->homeY;
        obj->targetZ = obj->part->homeZ;
        ARC_FROM_BASE(obj);
        distX = obj->targetX - obj->baseX;
        distY = obj->targetY - obj->baseY;
        frames = SQRT(distX * distX + distY * distY) / 0x200;
        curve = 0x1000 / ((frames / 2) * (frames / 2));
        if (curve == 1)
        {
            curve = 2;
        }
        obj->work.arc.curve = -curve;
        obj->work.arc.frames = frames;
        obj->work.arc.dx = distX;
        obj->work.arc.dy = distY;
        obj->timer = 0;
        sprite_set_action(obj, 5, 0, 0);
        effect_spawn_at(0x120A, BASE_PX(obj), obj);
        obj->state = goomdiver_hop_fly;
    }
}

void goomdiver_hop_fly(struct Actor *obj)
{
    FLY_ARC(obj, 0x1000);
    if (obj->timer > obj->work.arc.frames)
    {
        play_sound(0xD8, -1);
        obj->timer = 18;
        sprite_set_action(obj, 6, 0, 0);
        effect_spawn_at(0x120A, BASE_PX(obj), obj);
        obj->state = goomdiver_hop_land;
    }
}

extern s16 gGoomdiverPathPoints[][2]; /* 5 points in pixels */
/* four points from the hero, in pixels */
extern const s16 gGoomdiverPathOffsets[][4][2];
extern const u8 gHeapTagGoomdiverPath[];

/* The path: from the diver through four points around the hero. */
void goomdiver_swim_set_off(struct Actor *obj)
{
    s32 i;

    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->work.curve.frames = 0;
        play_sound(0xD8, -1);
        gActorSplinePath =
            clear_anim_record(heap_alloc2(sizeof(struct SplinePath), 0, gHeapTagGoomdiverPath, 0));
        gGoomdiverPathPoints[0][0] = obj->baseX / 0x100;
        gGoomdiverPathPoints[0][1] = obj->baseY / 0x100;
        for (i = 1; i <= 4; i++)
        {
            gGoomdiverPathPoints[i][0] =
                obj->target->part->homeX / 0x100 + gGoomdiverPathOffsets[obj->work.curve.path][i - 1][0];
            gGoomdiverPathPoints[i][1] =
                obj->target->part->homeY / 0x100 + gGoomdiverPathOffsets[obj->work.curve.path][i - 1][1];
        }
        init_anim_record(gActorSplinePath, gGoomdiverPathPoints, 5, 0x100);
        obj->state = goomdiver_swim_follow_path;
    }
}

extern s32 gSplinePathX;
extern s32 gSplinePathY;

void goomdiver_swim_strike(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = (obj->dh - 0x10) << 8;
        obj->dh = obj->posZ / 0x100;
        START_MOVE(obj, 0x300);
        obj->state = goomdiver_swim_pass;
        play_sound(0x11D, -1);
    }
}

void goomdiver_swim_pass(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->dh << 8, 0x100);
        obj->state = goomdiver_swim_go_home;
    }
}

void goomdiver_swim_follow_path(struct Actor *obj)
{
    u8 running = poll_spline_path(gActorSplinePath, &gSplinePathX, &gSplinePathY);

    if (running == 1)
    {
        obj->posX = gSplinePathX;
        obj->posY = gSplinePathY;
    }
    else
    {
        obj->posX = gSplinePathX;
        obj->posY = gSplinePathY;
        heap_free_b(gActorSplinePath);
        obj->state = goomdiver_swim_aim;
    }
}

void goomdiver_hop_land(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 goomdiver_swim_path_2(struct Actor *obj)
{
    obj->work.curve.path = 2;
    obj->state = goomdiver_swim_start;
    return 1;
}

/* The routines for a fixed path are left over; the Goomdiver picks one by chance. */
s32 goomdiver_swim_path_1(struct Actor *obj)
{
    obj->work.curve.path = 1;
    obj->state = goomdiver_swim_start;
    return 1;
}

s32 goomdiver_swim(struct Actor *obj)
{
    obj->work.curve.path = RANDOM(3);
    obj->state = goomdiver_swim_start;
    return 1;
}

s32 goomdiver_hop(struct Actor *obj)
{
    obj->state = goomdiver_hop_start;
    return 1;
}

void goomdiver_swim_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        MOVE_TO(obj, obj->u.dx << 8, obj->dy << 8, obj->dh << 8, 0x200);
        obj->state = goomdiver_swim_end;
    }
}

void goomdiver_swim_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->timer = 2;
        obj->state = goomdiver_swim_strike;
    }
}

void goomdiver_swim_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        contact_list_add_enemy(obj);
        obj->handlers[2] = goomdiver_hit_by_hammer;
        obj->dh = obj->posZ / 0x100;
        obj->u.dx = obj->posX / 0x100;
        obj->dy = obj->posY / 0x100;
        sprite_set_action(obj, 2, 0, 0);
        obj->state = goomdiver_swim_splash;
    }
}

s32 goomdiver_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 found;
    struct Actor *target;

    found = hammer_contact_check(obj, partner, kind);
    if (found != 0)
    {
        return found;
    }
    heap_free_b(gActorSplinePath);
    target = obj->target;
    bro_attack_hit(target, obj, obj->posX / 0x100, obj->posZ / 0x100,
                   HIT_BY(target) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, 1, 0, 0);
    obj->timer = 0x20;
    obj->state = goomdiver_hit_wait;
    return 0;
}

void goomdiver_swim_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void goomdiver_swim_splash(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0x124C, BASE_PX(obj), obj);
        obj->targetZ = obj->baseZ;
        obj->state = goomdiver_swim_ready;
    }
}

void goomdiver_hit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void goomdiver_swim_ready(struct Actor *obj)
{
    obj->timer = 0;
    obj->state = goomdiver_swim_set_off;
}
