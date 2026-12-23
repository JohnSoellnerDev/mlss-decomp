#ifndef GUARD_BATTLE_ENEMIES_JOJORA_H
#define GUARD_BATTLE_ENEMIES_JOJORA_H

#include "global.h"

struct Actor;

void jojora_breath_walk(struct Actor *obj);
void jojora_breath_blow(struct Actor *obj);
void jojora_breath_end(struct Actor *obj);
void ice_block_grow(struct Actor *obj);
void ice_block_land(struct Actor *obj);
void jojora_breath_inhale(struct Actor *obj);
u32 jojora_breath(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_JOJORA_H */
