#ifndef GUARD_BATTLE_ENEMIES_KOOPALING_SHELL_H
#define GUARD_BATTLE_ENEMIES_KOOPALING_SHELL_H

#include "global.h"

struct Actor;
struct ShockWaveTask;

void unused_roy_quake_end(struct Actor *obj);
void roy_quake_next_spin(struct Actor *obj);
void roy_quake_rise(struct Actor *obj);
void roy_quake_jump(struct Actor *obj);
void roy_quake_crouch(struct Actor *obj);
void roy_quake_approach(struct Actor *obj);
u32 roy_quake(struct Actor *obj);

u32 koopaling_spin(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_KOOPALING_SHELL_H */
