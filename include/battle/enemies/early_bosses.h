#ifndef GUARD_BATTLE_ENEMIES_EARLY_BOSSES_H
#define GUARD_BATTLE_ENEMIES_EARLY_BOSSES_H

#include "global.h"

struct Actor;

s32 tolstar_throw_high_luigi(Actor *obj);
s32 tolstar_throw_high_mario(Actor *obj);
s32 tolstar_throw_low_luigi(Actor *obj);
s32 tolstar_throw_low_mario(Actor *obj);

s32 hoohooros_beam(Actor *obj);
s32 pillar_beam(Actor *obj);

s32 dragohoho_stone_luigi(Actor *obj);
s32 dragohoho_stone_mario(Actor *obj);
s32 dragohoho_spit_luigi(Actor *obj);
s32 dragohoho_spit_mario(Actor *obj);

s32 fawful_ram(Actor *obj);
s32 fawful_shoot_luigi(Actor *obj);
s32 fawful_shoot_mario(Actor *obj);

s32 bowser_fire(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_EARLY_BOSSES_H */
