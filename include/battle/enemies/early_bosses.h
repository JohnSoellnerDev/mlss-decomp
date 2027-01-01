#ifndef GUARD_BATTLE_ENEMIES_EARLY_BOSSES_H
#define GUARD_BATTLE_ENEMIES_EARLY_BOSSES_H

#include "global.h"

struct Actor;

bool tolstar_throw_high_luigi(Actor *obj);
bool tolstar_throw_high_mario(Actor *obj);
bool tolstar_throw_low_luigi(Actor *obj);
bool tolstar_throw_low_mario(Actor *obj);

bool hoohooros_beam(Actor *obj);
bool pillar_beam(Actor *obj);

bool dragohoho_stone_luigi(Actor *obj);
bool dragohoho_stone_mario(Actor *obj);
bool dragohoho_spit_luigi(Actor *obj);
bool dragohoho_spit_mario(Actor *obj);

bool fawful_ram(Actor *obj);
bool fawful_shoot_luigi(Actor *obj);
bool fawful_shoot_mario(Actor *obj);

bool bowser_fire(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_EARLY_BOSSES_H */
