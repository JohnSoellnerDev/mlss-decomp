#ifndef GUARD_MARIO_BROS_ACTOR_SLOTS_H
#define GUARD_MARIO_BROS_ACTOR_SLOTS_H

#include "global.h"

/* What mb_add_score adds: index into gScorePointsTable */
enum MbPoints
{
    POINTS_0 = 0,
    POINTS_10 = 1,
    POINTS_200 = 2,
    POINTS_500 = 3,
    POINTS_800 = 4,
    POINTS_1000 = 5,
    POINTS_1600 = 6,
    POINTS_2400 = 7,
    POINTS_3200 = 8
};

void mb_slot_reset_all(void);
void mb_add_score(u8 player, u8 points);

#endif /* GUARD_MARIO_BROS_ACTOR_SLOTS_H */
