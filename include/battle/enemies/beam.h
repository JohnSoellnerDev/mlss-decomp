#ifndef GUARD_BATTLE_ENEMIES_BEAM_H
#define GUARD_BATTLE_ENEMIES_BEAM_H

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/actor_part.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "system/ram_routines.h"
#include "battle/actor_inline.h"

/* The beams of the Hoohooros, the Pillars and the Anuboo: an actor whose nodes lie on the line from
 * (targetX, targetY, targetZ) to its front */

/* Actions of a beam's sprite; the first one is the beam itself. */
enum BeamAction
{
    BEAM_HITS_GROUND = 1 /* light where it ends */
};

#endif /* GUARD_BATTLE_ENEMIES_BEAM_H */
