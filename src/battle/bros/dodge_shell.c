/* The jumps of dodge.c as they are while the shell of a Troopea bounces between the bros and the enemies
 * (shell_* in shell.c) */

#include "global.h"
#include "battle/bros/dodge_moves.h"
#include "battle/bros/dodge_shell.h"
#include "battle/bros/hero_moves.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/bros_attack.h"
#include "struct/party.h"
#include "struct/sprite.h"

/* Not used, like float_jump_mario_rise */
void shell_float_mario_rise(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, A_BUTTON, FIXED(0.48));
    if (self->dh > 0)
        return;

    PLAY_SPRITE_ONCE(self, HERO_FALL, SPRITE_MARIO);
    self->touchFlags.contact = CONTACT_JUMP;
    self->state = shell_float_mario_fall;
}

void shell_float_mario_fall(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, A_BUTTON, FIXED(0.48));
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        PLAY_SPRITE(self, HERO_LAND, SPRITE_MARIO);
        self->state = shell_float_mario_land;
    }
}

void shell_float_luigi_rise(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, B_BUTTON, FIXED(0.48));
    if (self->dh > 0)
        return;

    PLAY_SPRITE_ONCE(self, HERO_FALL, SPRITE_LUIGI);
    self->touchFlags.contact = CONTACT_JUMP;
    self->state = shell_float_luigi_fall;
}

void shell_float_luigi_fall(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, B_BUTTON, FIXED(0.48));
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        PLAY_SPRITE(self, HERO_LAND, SPRITE_LUIGI);
        self->state = shell_float_luigi_land;
    }
}

void shell_float_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void shell_float_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}

s32 shell_jump_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, shell_jump_mario_start, shell_jump_luigi_start);
    return 1;
}

s32 shell_jump_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    self->state = shell_jump_luigi_take_off;
    return 1;
}

s32 shell_jump_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    self->state = shell_jump_mario_take_off;
    return 1;
}

void shell_jump_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 28, 72, SPRITE_LUIGI, shell_jump_luigi_rise);
}

void shell_jump_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 28, 88, SPRITE_MARIO, shell_jump_mario_rise);
}

void shell_jump_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, shell_jump_luigi_fall);
}

void shell_jump_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, shell_jump_mario_fall);
}

void shell_jump_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE, SPRITE_LUIGI, shell_jump_luigi_land);
}

void shell_jump_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE, SPRITE_MARIO, shell_jump_mario_land);
}

void shell_jump_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void shell_jump_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}

s32 shell_heavy_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, shell_heavy_mario_start, shell_heavy_luigi_start);
    return 1;
}

u32 shell_heavy_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    self->state = shell_heavy_luigi_take_off;
    return 1;
}

u32 shell_heavy_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    self->state = shell_heavy_mario_take_off;
    return 1;
}

void shell_heavy_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 28, 172, SPRITE_LUIGI, shell_heavy_luigi_rise);
}

void shell_heavy_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 28, 188, SPRITE_MARIO, shell_heavy_mario_rise);
}

void shell_heavy_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, shell_heavy_luigi_fall);
}

void shell_heavy_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, shell_heavy_mario_fall);
}

void shell_heavy_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE, SPRITE_LUIGI, shell_heavy_luigi_land);
}

void shell_heavy_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE, SPRITE_MARIO, shell_heavy_mario_land);
}

void shell_heavy_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void shell_heavy_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}

u32 shell_light_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, shell_light_mario_start, shell_light_luigi_start);
    return 1;
}

u32 shell_light_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    DODGE_WIND_UP_FOR(self, SPRITE_LUIGI, 96, 1, shell_light_luigi_wind_up);
    return 1;
}

u32 shell_light_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    DODGE_WIND_UP_FOR(self, SPRITE_MARIO, 96, 1, shell_light_mario_wind_up);
    return 1;
}

void shell_light_luigi_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, shell_light_luigi_take_off);
}

void shell_light_mario_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, shell_light_mario_take_off);
}

void shell_light_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 28, 43, SPRITE_LUIGI, shell_light_luigi_rise);
}

void shell_light_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 28, 47, SPRITE_MARIO, shell_light_mario_rise);
}

void shell_light_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, shell_light_luigi_fall);
}

void shell_light_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, shell_light_mario_fall);
}

void shell_light_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE, SPRITE_LUIGI, shell_light_luigi_land);
}

void shell_light_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, PLAY_SPRITE, SPRITE_MARIO, shell_light_mario_land);
}

void shell_light_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void shell_light_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}
