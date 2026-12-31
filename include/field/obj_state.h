#ifndef GUARD_FIELD_OBJ_STATE_H
#define GUARD_FIELD_OBJ_STATE_H

#include "global.h"

struct FieldObj;

/* Stops the horizontal scale tween */

/* Nonzero while the horizontal scale tween runs */

/* The places of the glow of Firebrand and Thunderhand: at the hand of a bro alone, of one who carries mini
 * Mario (ACTIONS_MINI) and of the one behind the other */
enum GlowPlace
{
    GLOW_IN_FRONT,
    GLOW_IN_FRONT_MINI,
    GLOW_BEHIND
};

/* What Bro::show_battle_hit shows */
enum BattleHit
{
    BATTLE_HIT_STAR,
    BATTLE_HIT_HURTS
};

#endif /* GUARD_FIELD_OBJ_STATE_H */
