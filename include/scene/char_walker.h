#ifndef GUARD_SCENE_CHAR_WALKER_H
#define GUARD_SCENE_CHAR_WALKER_H

#include "global.h"

struct CartObj;

/* The movement of the guide of the mine cart game's tutorial. */

enum GuideState
{
    GUIDE_STAND = 0,
    GUIDE_WALK = 1,
    GUIDE_JUMP_START = 2,
    GUIDE_JUMP_AIR = 3,
    GUIDE_JUMP_LAND = 4,
    GUIDE_WALK_PAST = 10 /* walking on after the jump, won't jump again */
};

void cart_guide_animate(struct CartObj *obj);
void cart_guide_follow_mario(struct CartObj *obj);

#endif /* GUARD_SCENE_CHAR_WALKER_H */
