#ifndef GUARD_BATTLE_ENEMIES_GROUND_WAVE_H
#define GUARD_BATTLE_ENEMIES_GROUND_WAVE_H

#include "global.h"
#include "battle/battle_engine.h"
#include "battle/damage.h"
#include "struct/actor.h"
#include "struct/sprite_node.h"
#include "system/ram_routines.h"

enum GroundWaveSprite
{
    SPRITE_GROUND_WAVE = 0x403C /* white jags with a yellow edge; the slow waves have SPRITE_PINK_SPIKES */
};

#endif /* GUARD_BATTLE_ENEMIES_GROUND_WAVE_H */
