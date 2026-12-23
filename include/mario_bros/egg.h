#ifndef GUARD_MARIO_BROS_EGG_H
#define GUARD_MARIO_BROS_EGG_H

#include "global.h"
#include "mario_bros/actor.h"

struct MbPlayer;

/* What is in an egg (MbActor.frame) */
enum MbEggContent
{
    EGG_COIN = 0,
    EGG_STAR = 1,
    EGG_HEART = 2
};

/* MbActor.state of an egg: index into gEggStateTable */
enum MbEggState
{
    EGG_CARRIED = 0,
    EGG_THROWN = 1,
    EGG_BROKEN = 2
};

extern MbActorFn *const gEggStateTable[3];

u16 mb_egg_spawn(struct MbPlayer *player, u8 content);
void mb_egg_carried(struct MbActor *actor);
struct MbPlayer *mb_egg_find_player(struct MbActor *actor);
void mb_egg_thrown(struct MbActor *actor);
void mb_egg_broken(struct MbActor *actor);
void mb_egg_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_EGG_H */
