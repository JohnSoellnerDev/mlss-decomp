#ifndef GUARD_BATTLE_ENEMIES_KOOPALING_SHELL_H
#define GUARD_BATTLE_ENEMIES_KOOPALING_SHELL_H

#include "global.h"

struct Actor;
struct ShockWaveTask;

enum ShellEffect
{
    EFFECT_ROY_LEAPS = 0x2734,
    EFFECT_ROY_LANDS = 0x273D, /* the map shakes, dust all around */
    EFFECT_SPIN_DUST_LEFT = 0x27A9,
    EFFECT_SPIN_DUST_RIGHT = 0x27B2
};

void unused_roy_quake_end(struct Actor *obj);
void roy_quake_next_spin(struct Actor *obj);
void roy_quake_rise(struct Actor *obj);
void roy_quake_jump(struct Actor *obj);
void roy_quake_crouch(struct Actor *obj);
void roy_quake_approach(struct Actor *obj);
u32 roy_quake(struct Actor *obj);

u32 koopaling_spin(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_KOOPALING_SHELL_H */
