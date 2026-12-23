/* The jumps on the shell of a Troopea (bros_jump_arc.c) for a bro that carries the other one, who has no HP
 * left */

#include "global.h"
#include "struct/party.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_orbit.h"
#include "hero/bros_random_pause.h"
#include "system/agb_main.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/bros_attack.h"
#include "hero/dodge_moves.h"
#include "hero/hero_moves.h"

u32 carry_shell_jump_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    DODGE_PAUSE(self, SPRITE_MARIO, rand_below(6, mt19937_next()) + 4, carry_shell_jump_mario_wind_up,
                carry_shell_jump_mario_take_off);
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

u32 carry_shell_jump_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    DODGE_PAUSE(self, SPRITE_LUIGI, rand_below(11, mt19937_next()) + 5, carry_shell_jump_luigi_wind_up,
                carry_shell_jump_luigi_take_off);
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

void carry_shell_jump_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 0x48, SPRITE_LUIGI, carry_shell_jump_luigi_rise);
}

void carry_shell_jump_luigi_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_shell_jump_luigi_take_off);
}

void carry_shell_jump_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 0x58, SPRITE_MARIO, carry_shell_jump_mario_rise);
}

void carry_shell_jump_mario_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_shell_jump_mario_take_off);
}

u32 carry_shell_jump_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, carry_shell_jump_mario_start, carry_shell_jump_luigi_start);
    return 1;
}

void carry_shell_jump_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, carry_shell_jump_luigi_fall);
}

void carry_shell_jump_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, carry_shell_jump_mario_fall);
}

void carry_shell_jump_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY_ONCE, SPRITE_LUIGI, carry_shell_jump_luigi_land);
}

void carry_shell_jump_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY_ONCE, SPRITE_MARIO, carry_shell_jump_mario_land);
}

void carry_shell_jump_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void carry_shell_jump_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}

u32 carry_shell_heavy_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    DODGE_PAUSE(self, SPRITE_MARIO, rand_below(5, mt19937_next()) + 7, carry_shell_heavy_mario_wind_up,
                carry_shell_heavy_mario_take_off);
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

u32 carry_shell_heavy_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    DODGE_PAUSE(self, SPRITE_LUIGI, rand_below(11, mt19937_next()) + 5, carry_shell_heavy_luigi_wind_up,
                carry_shell_heavy_luigi_take_off);
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

void carry_shell_heavy_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 0x48, SPRITE_LUIGI, carry_shell_heavy_luigi_rise);
}

void carry_shell_heavy_luigi_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_shell_heavy_luigi_take_off);
}

void carry_shell_heavy_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 0x58, SPRITE_MARIO, carry_shell_heavy_mario_rise);
}

void carry_shell_heavy_mario_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_shell_heavy_mario_take_off);
}

u32 carry_shell_heavy_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, carry_shell_heavy_mario_start, carry_shell_heavy_luigi_start);
    return 1;
}

void carry_shell_heavy_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, carry_shell_heavy_luigi_fall);
}

void carry_shell_heavy_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, carry_shell_heavy_mario_fall);
}

void carry_shell_heavy_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY_ONCE, SPRITE_LUIGI, carry_shell_heavy_luigi_land);
}

void carry_shell_heavy_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY_ONCE, SPRITE_MARIO, carry_shell_heavy_mario_land);
}

void carry_shell_heavy_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void carry_shell_heavy_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}

u32 carry_shell_light_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    DODGE_PAUSE(self, SPRITE_MARIO, rand_below(4, mt19937_next()) + 2, carry_shell_light_mario_wind_up,
                carry_shell_light_mario_take_off);
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

u32 carry_shell_light_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    DODGE_PAUSE(self, SPRITE_LUIGI, rand_below(11, mt19937_next()) + 5, carry_shell_light_luigi_wind_up,
                carry_shell_light_luigi_take_off);
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

void carry_shell_light_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 0x48, SPRITE_LUIGI, carry_shell_light_luigi_rise);
}

void carry_shell_light_luigi_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_shell_light_luigi_take_off);
}

void carry_shell_light_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 0x58, SPRITE_MARIO, carry_shell_light_mario_rise);
}

void carry_shell_light_mario_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, carry_shell_light_mario_take_off);
}

u32 carry_shell_light_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, carry_shell_light_mario_start, carry_shell_light_luigi_start);
    return 1;
}

void carry_shell_light_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, carry_shell_light_luigi_fall);
}

void carry_shell_light_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, carry_shell_light_mario_fall);
}

void carry_shell_light_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY_ONCE, SPRITE_LUIGI, carry_shell_light_luigi_land);
}

void carry_shell_light_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY_ONCE, SPRITE_MARIO, carry_shell_light_mario_land);
}

void carry_shell_light_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void carry_shell_light_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}
