#ifndef GUARD_BATTLE_ENEMIES_EARLY_BOSSES_H
#define GUARD_BATTLE_ENEMIES_EARLY_BOSSES_H

#include "global.h"

struct Actor;

s32 tolstar_throw_high_luigi(struct Actor *obj);
s32 tolstar_throw_high_mario(struct Actor *obj);
s32 tolstar_throw_low_luigi(struct Actor *obj);
s32 tolstar_throw_low_mario(struct Actor *obj);

s32 hoohooros_beam(struct Actor *obj);
s32 pillar_beam(struct Actor *obj);

s32 dragohoho_stone_luigi(struct Actor *obj);
s32 dragohoho_stone_mario(struct Actor *obj);
s32 dragohoho_spit_luigi(struct Actor *obj);
s32 dragohoho_spit_mario(struct Actor *obj);

s32 fawful_ram(struct Actor *obj);
s32 fawful_shoot_luigi(struct Actor *obj);
s32 fawful_shoot_mario(struct Actor *obj);

s32 bowser_fire(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_EARLY_BOSSES_H */
