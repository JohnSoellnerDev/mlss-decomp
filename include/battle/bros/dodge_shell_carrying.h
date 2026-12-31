#ifndef GUARD_BATTLE_BROS_DODGE_SHELL_CARRYING_H
#define GUARD_BATTLE_BROS_DODGE_SHELL_CARRYING_H

#include "global.h"

struct Actor;

u32 carry_shell_jump_start(struct Actor *self);

u32 carry_shell_heavy_start(struct Actor *self);

u32 carry_shell_light_start(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_DODGE_SHELL_CARRYING_H */
