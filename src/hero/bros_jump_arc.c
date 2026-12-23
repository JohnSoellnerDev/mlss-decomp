/* The jumps of bros_orbit.c as they are while the shell of a Troopea bounces between the bros and the enemies
 * (shell_* in partner_chase.c) */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_jump_arc.h"
#include "system/agb_main.h"
#include "hero/bros_orbit.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/bros_attack.h"
#include "hero/dodge_moves.h"
#include "hero/hero_moves.h"

/* Not used, like float_jump_mario_rise */
void shell_float_mario_rise(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, A_BUTTON, 0x7A);
    if (self->dh > 0)
        return;
    ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = shell_float_mario_fall;
}

void shell_float_mario_fall(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, A_BUTTON, 0x7A);
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        ACTOR_PLAY(self, HERO_LAND, SPRITE_MARIO);
        self->state = shell_float_mario_land;
    }
}

void shell_float_luigi_rise(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, B_BUTTON, 0x7A);
    if (self->dh > 0)
        return;
    ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = shell_float_luigi_fall;
}

void shell_float_luigi_fall(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, B_BUTTON, 0x7A);
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        ACTOR_PLAY(self, HERO_LAND, SPRITE_LUIGI);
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
    DODGE_TAKE_OFF_TO(self, 28, 0x48, SPRITE_LUIGI, shell_jump_luigi_rise);
}

void shell_jump_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 28, 0x58, SPRITE_MARIO, shell_jump_mario_rise);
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
    DODGE_FALL(self, ACTOR_PLAY, SPRITE_LUIGI, shell_jump_luigi_land);
}

void shell_jump_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY, SPRITE_MARIO, shell_jump_mario_land);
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
    DODGE_TAKE_OFF_TO(self, 28, 0xAC, SPRITE_LUIGI, shell_heavy_luigi_rise);
}

void shell_heavy_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 28, 0xBC, SPRITE_MARIO, shell_heavy_mario_rise);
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
    DODGE_FALL(self, ACTOR_PLAY, SPRITE_LUIGI, shell_heavy_luigi_land);
}

void shell_heavy_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY, SPRITE_MARIO, shell_heavy_mario_land);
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
    DODGE_WIND_UP_FOR(self, SPRITE_LUIGI, 0x60, 1, shell_light_luigi_wind_up);
    return 1;
}

u32 shell_light_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    DODGE_WIND_UP_FOR(self, SPRITE_MARIO, 0x60, 1, shell_light_mario_wind_up);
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
    DODGE_TAKE_OFF_TO(self, 28, 0x2B, SPRITE_LUIGI, shell_light_luigi_rise);
}

void shell_light_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 28, 0x2F, SPRITE_MARIO, shell_light_mario_rise);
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
    DODGE_FALL(self, ACTOR_PLAY, SPRITE_LUIGI, shell_light_luigi_land);
}

void shell_light_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY, SPRITE_MARIO, shell_light_mario_land);
}

void shell_light_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void shell_light_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}
