#ifndef GUARD_BATTLE_BROS_TIMED_PRESS_H
#define GUARD_BATTLE_BROS_TIMED_PRESS_H

#include "battle/actor.h"
#include "battle/battle_engine.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "global.h"
#include "battle/bros/hero_moves.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/map_units.h"
#include "struct/sys.h"

/* The parts of a hero's move that wait for a button: Actor.timing of the hero whose path runs keeps the
 * TIMING_ result; the bodies that take part slow down for it. */

/* A key of these brings in the other button, too, when the move is done with both (World.pressOpen) */
#define PRESS_KEY_A_OR_BOTH 0xFF000001
#define PRESS_KEY_B_OR_BOTH 0xFF000002

#endif /* GUARD_BATTLE_BROS_TIMED_PRESS_H */
