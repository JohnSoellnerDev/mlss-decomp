#ifndef GUARD_BATTLE_ENEMIES_KOOPALING_SHELL_H
#define GUARD_BATTLE_ENEMIES_KOOPALING_SHELL_H

#include "global.h"

struct Actor;
struct ShockWaveTask;

void roy_quake_fall(struct Actor *obj);
void shock_wave_tile_task(struct ShockWaveTask *task);
void roy_quake_send_waves(struct Actor *obj);
void shock_wave_spread(struct Actor *obj);
void unused_roy_quake_end(struct Actor *obj);
void roy_quake_landed(struct Actor *obj);
void roy_quake_next_spin(struct Actor *obj);
void roy_quake_spin(struct Actor *obj);
void roy_quake_rise(struct Actor *obj);
void roy_quake_jump(struct Actor *obj);
void roy_quake_crouch(struct Actor *obj);
void roy_quake_approach(struct Actor *obj);
u32 roy_quake(struct Actor *obj);

u32 koopaling_spin(struct Actor *obj);
void koopaling_spin_there_and_back(struct Actor *obj);
void koopaling_spin_round_heroes(struct Actor *obj);
void koopaling_spin_round_field(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_KOOPALING_SHELL_H */
