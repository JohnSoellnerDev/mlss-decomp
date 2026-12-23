#ifndef GUARD_MARIO_BROS_FISH_BONE_H
#define GUARD_MARIO_BROS_FISH_BONE_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.state of a fish bone: index into gFishBoneStateTable */
enum MbFishBoneState
{
    FISH_BONE_ON_HEAD = 0,
    FISH_BONE_FALL = 1
};

extern MbActorFn *const gFishBoneStateTable[2];

u16 mb_fish_bone_spawn(struct MbPlayer *player);
void mb_fish_bone_follow(struct MbActor *actor);
void mb_fish_bone_fall(struct MbActor *actor);
void mb_fish_bone_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_FISH_BONE_H */
