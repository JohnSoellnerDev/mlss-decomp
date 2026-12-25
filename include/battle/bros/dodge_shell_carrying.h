#ifndef GUARD_BATTLE_BROS_DODGE_SHELL_CARRYING_H
#define GUARD_BATTLE_BROS_DODGE_SHELL_CARRYING_H

#include "global.h"

struct Actor;

u32 carry_shell_jump_mario_start(struct Actor *self);
u32 carry_shell_jump_luigi_start(struct Actor *self);
void carry_shell_jump_luigi_take_off(struct Actor *self);
void carry_shell_jump_luigi_wind_up(struct Actor *self);
void carry_shell_jump_mario_take_off(struct Actor *self);
void carry_shell_jump_mario_wind_up(struct Actor *self);
u32 carry_shell_jump_start(struct Actor *self);

void carry_shell_jump_luigi_rise(struct Actor *self);
void carry_shell_jump_mario_rise(struct Actor *self);
void carry_shell_jump_luigi_fall(struct Actor *self);
void carry_shell_jump_mario_fall(struct Actor *self);
void carry_shell_jump_luigi_land(struct Actor *self);
void carry_shell_jump_mario_land(struct Actor *self);

u32 carry_shell_heavy_mario_start(struct Actor *self);
u32 carry_shell_heavy_luigi_start(struct Actor *self);
void carry_shell_heavy_luigi_take_off(struct Actor *self);
void carry_shell_heavy_luigi_wind_up(struct Actor *self);
void carry_shell_heavy_mario_take_off(struct Actor *self);
void carry_shell_heavy_mario_wind_up(struct Actor *self);
u32 carry_shell_heavy_start(struct Actor *self);
void carry_shell_heavy_luigi_rise(struct Actor *self);
void carry_shell_heavy_mario_rise(struct Actor *self);
void carry_shell_heavy_luigi_fall(struct Actor *self);
void carry_shell_heavy_mario_fall(struct Actor *self);
void carry_shell_heavy_luigi_land(struct Actor *self);
void carry_shell_heavy_mario_land(struct Actor *self);

u32 carry_shell_light_mario_start(struct Actor *self);
u32 carry_shell_light_luigi_start(struct Actor *self);
void carry_shell_light_luigi_take_off(struct Actor *self);
void carry_shell_light_luigi_wind_up(struct Actor *self);
void carry_shell_light_mario_take_off(struct Actor *self);
void carry_shell_light_mario_wind_up(struct Actor *self);
u32 carry_shell_light_start(struct Actor *self);
void carry_shell_light_luigi_rise(struct Actor *self);
void carry_shell_light_mario_rise(struct Actor *self);
void carry_shell_light_luigi_fall(struct Actor *self);
void carry_shell_light_mario_fall(struct Actor *self);
void carry_shell_light_luigi_land(struct Actor *self);
void carry_shell_light_mario_land(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_DODGE_SHELL_CARRYING_H */
