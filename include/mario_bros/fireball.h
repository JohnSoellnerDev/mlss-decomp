#ifndef GUARD_MARIO_BROS_FIREBALL_H
#define GUARD_MARIO_BROS_FIREBALL_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.tile of a new fireball, later in its work block */
enum MbFireballKind
{
    FIREBALL_RED = 0, /* bounces between the floors */
    FIREBALL_GREEN = 1 /* flies across the field at the height of a player */
};

u8 mb_fireball_spawn_at(u8 kind, struct MbPlayer *player);

#endif /* GUARD_MARIO_BROS_FIREBALL_H */
