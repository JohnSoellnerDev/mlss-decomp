#ifndef GUARD_BATTLE_BATTLE_MAP_H
#define GUARD_BATTLE_BATTLE_MAP_H

#include "global.h"

struct Actor;
struct BattleMap;
struct Sprite;

/* The depth of a sprite at the back edge of the field. Whoever stands further down has a lower one, and so is
 * drawn in front. */
#define SPRITE_DEPTH_BASE 496

#endif /* GUARD_BATTLE_BATTLE_MAP_H */
