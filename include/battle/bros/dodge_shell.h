#ifndef GUARD_BATTLE_BROS_DODGE_SHELL_H
#define GUARD_BATTLE_BROS_DODGE_SHELL_H

#include "global.h"

struct Actor;

void shell_float_mario_rise(struct Actor *self);
void shell_float_luigi_rise(struct Actor *self);

s32 shell_jump_start(struct Actor *self);
s32 shell_heavy_start(struct Actor *self);

u32 shell_light_start(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_DODGE_SHELL_H */
