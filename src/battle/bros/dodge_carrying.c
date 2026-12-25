/* The dodges of dodge.c for a bro that carries the other one, who has no HP left: everything is slower and
 * starts with a random pause. */

#include "global.h"
#include "battle/bros/dodge.h"
#include "battle/bros/dodge_carrying.h"
#include "battle/bros/dodge_moves.h"
#include "battle/bros/hero_moves.h"
#include "battle/turn.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bros_attack.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "system/interwork_glue.h"

/* ==========================================================================
 * Normal weight
 * ========================================================================== */

/* Under the weight of the other bro the jump only starts some frames after the press. */
u32 carry_jump_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    DODGE_PAUSE(self, SPRITE_MARIO, rand_below(6, mt19937_next()) + 4, carry_jump_mario_wind_up,
                carry_jump_mario_take_off);
    self->dh = jump_speed(PIXELS(38), 88);

    return 1;
}

u32 carry_jump_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    DODGE_PAUSE(self, SPRITE_LUIGI, rand_below(22, mt19937_next()) + 10, carry_jump_luigi_wind_up,
                carry_jump_luigi_take_off);
    self->dh = jump_speed(PIXELS(38), 72);

    return 1;
}

void carry_hammer_mario_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -12, 4, carry_hammer_mario_raise);
}

void carry_hammer_mario_raise(struct Actor *self)
{
    self->state = carry_hammer_mario_raise;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_RAISE_PICTURES(self, SPRITE_MARIO_DODGE_HAMMER, 3);
    HAMMER_RAISE_STEP(self, PLAY_SPRITE_LOOP, 3, 2, carry_hammer_mario_lower, carry_hammer_mario_hold);
}

void carry_hammer_mario_lower(struct Actor *self)
{
    self->state = carry_hammer_mario_lower;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_LOWER(self, PLAY_SPRITE_ONCE, SPRITE_MARIO_DODGE_HAMMER, 3, 2, 10, carry_hammer_finish);
}

void carry_hammer_mario_hold(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(22, mt19937_next()) + 10;
        PLAY_LOOP(self, HAMMER_POSE_WAIT);
        self->state = carry_hammer_mario_swing_start;
        self->timer = 0;
        return;
    }

    HAMMER_TIRE(self, PLAY_SPRITE_ONCE, 50, 25, 10, carry_hammer_finish);
}

void carry_hammer_mario_swing(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    HAMMER_SWING_MARIO(self, HAMMER_REST_THEN_LOOP, carry_hammer_mario_swing_end);
}

void carry_hammer_luigi_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -12, 4, carry_hammer_luigi_raise);
}

void carry_hammer_luigi_raise(struct Actor *self)
{
    self->state = carry_hammer_luigi_raise;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_RAISE_PICTURES(self, SPRITE_LUIGI_DODGE_HAMMER, 2);
    HAMMER_RAISE_STEP(self, PLAY_SPRITE_LOOP, 2, 3, carry_hammer_luigi_lower, carry_hammer_luigi_hold);
}

void carry_hammer_luigi_lower(struct Actor *self)
{
    self->state = carry_hammer_luigi_lower;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_LOWER(self, PLAY_SPRITE_ONCE, SPRITE_LUIGI_DODGE_HAMMER, 2, 3, 12, carry_hammer_finish);
}

void carry_hammer_luigi_hold(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(6, mt19937_next()) + 8;
        PLAY_LOOP(self, HAMMER_POSE_WAIT);
        self->state = carry_hammer_luigi_swing_start;
        self->timer = 0;
        return;
    }

    HAMMER_TIRE(self, PLAY_SPRITE_ONCE, 39, 24, 12, carry_hammer_finish);
}

void carry_hammer_luigi_swing(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    HAMMER_SWING_LUIGI(self, HAMMER_REST_LOOP, carry_hammer_luigi_swing_end);
}

void carry_hammer_luigi_swing_end(struct Actor *self)
{
    HAMMER_AFTER_SWING(self, 24);
}

void carry_hammer_luigi_swing_start(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
        return;
    }

    HAMMER_START_SWING(self, LUIGI_SWING_SPEED, carry_hammer_luigi_swing);
}

void carry_hammer_mario_swing_end(struct Actor *self)
{
    HAMMER_AFTER_SWING(self, 20);
}

void carry_hammer_mario_swing_start(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
        return;
    }

    HAMMER_START_SWING(self, MARIO_SWING_SPEED, carry_hammer_mario_swing);
}

void carry_hammer_finish(struct Actor *self)
{
    if (self->mode.hold)
        dodge_hammer_end(self);
    else if (self->sprite->flags.animDone)
        dodge_hammer_end(self);
}

u32 carry_hammer_start(struct Actor *self)
{
    DODGE_HAMMER_SETUP(self, carry_hammer_take);
    return 1;
}

void carry_jump_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 72, SPRITE_LUIGI, carry_jump_luigi_rise);
}

void carry_jump_luigi_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_jump_luigi_take_off);
}

void carry_jump_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 88, SPRITE_MARIO, carry_jump_mario_rise);
}

void carry_jump_mario_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_jump_mario_take_off);
}

u32 carry_jump_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, carry_jump_mario_start, carry_jump_luigi_start);
    return 1;
}

void carry_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        carry_hammer_mario_start(self);
    else
        carry_hammer_luigi_start(self);
}

void carry_jump_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, carry_jump_luigi_fall);
}

void carry_jump_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, carry_jump_mario_fall);
}

void carry_jump_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE_ONCE, SPRITE_LUIGI, carry_jump_luigi_land);
}

/* obj->mode bits that interrupt a move in progress (it then calls dodge_hammer_end) */
/* sprite_set_action animation of the charge wind-up (frames 0-3) */
void carry_jump_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE_ONCE, SPRITE_MARIO, carry_jump_mario_land);
}

void carry_jump_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void carry_jump_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}

/* ==========================================================================
 * Heavy
 * ========================================================================== */

s32 carry_heavy_jump_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    DODGE_PAUSE(self, SPRITE_MARIO, rand_below(8, mt19937_next()) + 8, carry_heavy_jump_mario_wind_up,
                carry_heavy_jump_mario_take_off);
    self->dh = jump_speed(PIXELS(40), 88);

    return 1;
}

s32 carry_heavy_jump_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    DODGE_PAUSE(self, SPRITE_LUIGI, rand_below(22, mt19937_next()) + 10, carry_heavy_jump_luigi_wind_up,
                carry_heavy_jump_luigi_take_off);
    self->dh = jump_speed(PIXELS(40), 72);

    return 1;
}

void carry_heavy_hammer_mario_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -12, 4, carry_heavy_hammer_mario_raise);
}

void carry_heavy_hammer_mario_raise(struct Actor *self)
{
    self->state = carry_heavy_hammer_mario_raise;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_RAISE_PICTURES(self, SPRITE_MARIO_DODGE_HAMMER, 2);
    HAMMER_RAISE_STEP(self, PLAY_SPRITE_LOOP, 2, 2, carry_heavy_hammer_mario_lower,
                      carry_heavy_hammer_mario_hold);
}

void carry_heavy_hammer_mario_lower(struct Actor *self)
{
    self->state = carry_heavy_hammer_mario_lower;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_LOWER(self, PLAY_SPRITE_ONCE, SPRITE_MARIO_DODGE_HAMMER, 2, 2, 8, carry_heavy_hammer_finish);
}

void carry_heavy_hammer_mario_hold(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 10;
        PLAY_LOOP(self, HAMMER_POSE_WAIT);
        self->state = carry_heavy_hammer_mario_swing_start;
        self->timer = 0;
        return;
    }

    HAMMER_TIRE(self, PLAY_SPRITE_ONCE, 50, 25, 8, carry_heavy_hammer_finish);
}

void carry_heavy_hammer_mario_swing(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    HAMMER_SWING_MARIO(self, HAMMER_REST_THEN_LOOP, carry_heavy_hammer_mario_swing_end);
}

void carry_heavy_hammer_luigi_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -12, 4, carry_heavy_hammer_luigi_raise);
}

void carry_heavy_hammer_luigi_raise(struct Actor *self)
{
    self->state = carry_heavy_hammer_luigi_raise;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_RAISE_PICTURES(self, SPRITE_LUIGI_DODGE_HAMMER, 3);
    HAMMER_RAISE_STEP(self, PLAY_SPRITE_LOOP, 3, 3, carry_heavy_hammer_luigi_lower,
                      carry_heavy_hammer_luigi_hold);
}

void carry_heavy_hammer_luigi_lower(struct Actor *self)
{
    self->state = carry_heavy_hammer_luigi_lower;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_LOWER(self, PLAY_SPRITE_ONCE, SPRITE_LUIGI_DODGE_HAMMER, 3, 3, 12, carry_heavy_hammer_finish);
}

void carry_heavy_hammer_luigi_hold(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 10;
        PLAY_LOOP(self, HAMMER_POSE_WAIT);
        self->state = carry_heavy_hammer_luigi_swing_start;
        self->timer = 0;
        return;
    }

    HAMMER_TIRE(self, PLAY_SPRITE_ONCE, 45, 30, 12, carry_heavy_hammer_finish);
}

void carry_heavy_hammer_luigi_swing(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    HAMMER_SWING_LUIGI(self, HAMMER_REST_LOOP, carry_heavy_hammer_luigi_swing_end);
}

void carry_heavy_hammer_luigi_swing_end(struct Actor *self)
{
    HAMMER_AFTER_SWING(self, 24);
}

void carry_heavy_hammer_luigi_swing_start(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
        return;
    }

    HAMMER_START_SWING(self, LUIGI_SWING_SPEED, carry_heavy_hammer_luigi_swing);
}

void carry_heavy_hammer_mario_swing_end(struct Actor *self)
{
    HAMMER_AFTER_SWING(self, 20);
}

void carry_heavy_hammer_mario_swing_start(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
        return;
    }

    HAMMER_START_SWING(self, MARIO_SWING_SPEED, carry_heavy_hammer_mario_swing);
}

void carry_heavy_hammer_finish(struct Actor *self)
{
    if (self->mode.hold)
        dodge_hammer_end(self);
    else if (self->sprite->flags.animDone)
        dodge_hammer_end(self);
}

s32 carry_heavy_hammer_start(struct Actor *self)
{
    DODGE_HAMMER_SETUP(self, carry_heavy_hammer_take);
    return 1;
}

void carry_heavy_jump_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 72, SPRITE_LUIGI, carry_heavy_jump_luigi_rise);
}

void carry_heavy_jump_luigi_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_heavy_jump_luigi_take_off);
}

void carry_heavy_jump_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 88, SPRITE_MARIO, carry_heavy_jump_mario_rise);
}

void carry_heavy_jump_mario_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_heavy_jump_mario_take_off);
}

s32 carry_heavy_jump_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, carry_heavy_jump_mario_start, carry_heavy_jump_luigi_start);
    return 1;
}

void carry_heavy_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        carry_heavy_hammer_mario_start(self);
    else
        carry_heavy_hammer_luigi_start(self);
}

void carry_heavy_jump_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, carry_heavy_jump_luigi_fall);
}

void carry_heavy_jump_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, carry_heavy_jump_mario_fall);
}

void carry_heavy_jump_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE_ONCE, SPRITE_LUIGI, carry_heavy_jump_luigi_land);
}

void carry_heavy_jump_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE_ONCE, SPRITE_MARIO, carry_heavy_jump_mario_land);
}

void carry_heavy_jump_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void carry_heavy_jump_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}

/* ==========================================================================
 * Light
 * ========================================================================== */

void carry_light_hammer_mario_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -12, 4, carry_light_hammer_mario_raise);
}

void carry_light_hammer_mario_raise(struct Actor *self)
{
    self->state = carry_light_hammer_mario_raise;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_RAISE_PICTURES(self, SPRITE_MARIO_DODGE_HAMMER, 2);
    HAMMER_RAISE_STEP(self, PLAY_SPRITE_LOOP, 2, 2, carry_light_hammer_mario_lower,
                      carry_light_hammer_mario_hold);
}

void carry_light_hammer_mario_lower(struct Actor *self)
{
    self->state = carry_light_hammer_mario_lower;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_LOWER(self, PLAY_SPRITE_ONCE, SPRITE_MARIO_DODGE_HAMMER, 2, 2, 8, carry_light_hammer_finish);
}

void carry_light_hammer_mario_hold(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 10;
        PLAY_LOOP(self, HAMMER_POSE_WAIT);
        self->state = carry_light_hammer_mario_swing_start;
        self->timer = 0;
        return;
    }

    HAMMER_TIRE(self, PLAY_SPRITE_ONCE, 50, 25, 8, carry_light_hammer_finish);
}

void carry_light_hammer_mario_swing(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    HAMMER_SWING_MARIO(self, HAMMER_REST_THEN_LOOP, carry_light_hammer_mario_swing_end);
}

void carry_light_hammer_luigi_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -12, 4, carry_light_hammer_luigi_raise);
}

void carry_light_hammer_luigi_raise(struct Actor *self)
{
    self->state = carry_light_hammer_luigi_raise;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_RAISE_PICTURES(self, SPRITE_LUIGI_DODGE_HAMMER, 3);
    HAMMER_RAISE_STEP(self, PLAY_SPRITE_LOOP, 3, 3, carry_light_hammer_luigi_lower,
                      carry_light_hammer_luigi_hold);
}

void carry_light_hammer_luigi_lower(struct Actor *self)
{
    self->state = carry_light_hammer_luigi_lower;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_LOWER(self, PLAY_SPRITE_ONCE, SPRITE_LUIGI_DODGE_HAMMER, 3, 3, 12, carry_light_hammer_finish);
}

void carry_light_hammer_luigi_hold(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 10;
        PLAY_LOOP(self, HAMMER_POSE_WAIT);
        self->state = carry_light_hammer_luigi_swing_start;
        self->timer = 0;
        return;
    }

    HAMMER_TIRE(self, PLAY_SPRITE_ONCE, 45, 30, 12, carry_light_hammer_finish);
}

void carry_light_hammer_luigi_swing(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    HAMMER_SWING_LUIGI(self, HAMMER_REST_LOOP, carry_light_hammer_luigi_swing_end);
}

void carry_light_hammer_luigi_swing_end(struct Actor *self)
{
    HAMMER_AFTER_SWING(self, 24);
}

void carry_light_hammer_luigi_swing_start(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
        return;
    }

    HAMMER_START_SWING(self, LUIGI_SWING_SPEED, carry_light_hammer_luigi_swing);
}

void carry_light_hammer_mario_swing_end(struct Actor *self)
{
    HAMMER_AFTER_SWING(self, 20);
}

void carry_light_hammer_mario_swing_start(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
        return;
    }

    HAMMER_START_SWING(self, MARIO_SWING_SPEED, carry_light_hammer_mario_swing);
}

void carry_light_hammer_finish(struct Actor *self)
{
    if (self->mode.hold)
        dodge_hammer_end(self);
    else if (self->sprite->flags.animDone)
        dodge_hammer_end(self);
}

u32 carry_light_hammer_start(struct Actor *self)
{
    DODGE_HAMMER_SETUP(self, carry_light_hammer_take);
    return 1;
}

u32 carry_light_jump_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, carry_light_jump_mario_start, carry_light_jump_luigi_start);
    return 1;
}

void carry_light_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        carry_light_hammer_mario_start(self);
    else
        carry_light_hammer_luigi_start(self);
}

u32 carry_light_jump_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    DODGE_PAUSE(self, SPRITE_LUIGI, rand_below(5, mt19937_next()) + 10, carry_light_jump_luigi_wind_up,
                carry_light_jump_luigi_take_off);
    return 1;
}

u32 carry_light_jump_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    DODGE_PAUSE(self, SPRITE_MARIO, rand_below(6, mt19937_next()) + 2, carry_light_jump_mario_wind_up,
                carry_light_jump_mario_take_off);
    return 1;
}

void carry_light_jump_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 40, 72, SPRITE_LUIGI, carry_light_jump_luigi_rise);
}

void carry_light_jump_luigi_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_light_jump_luigi_take_off);
}

void carry_light_jump_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 40, 88, SPRITE_MARIO, carry_light_jump_mario_rise);
}

void carry_light_jump_mario_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_light_jump_mario_take_off);
}

void carry_light_jump_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, carry_light_jump_luigi_fall);
}

void carry_light_jump_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, carry_light_jump_mario_fall);
}

void carry_light_jump_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE_ONCE, SPRITE_LUIGI, carry_light_jump_luigi_land);
}

void carry_light_jump_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE_ONCE, SPRITE_MARIO, carry_light_jump_mario_land);
}

void carry_light_jump_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void carry_light_jump_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}
