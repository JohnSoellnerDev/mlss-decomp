#ifndef GUARD_BATTLE_LEVEL_UP_H
#define GUARD_BATTLE_LEVEL_UP_H

#include "global.h"
#include "battle/battle_draw.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"

struct TaskNode;

/* Actions of SPRITE_LEVEL_UP */
enum LevelUpAction
{
    LEVEL_UP_MARIO = 0, /* the bro's name */
    LEVEL_UP_LUIGI = 1,
    LEVEL_UP_STAR = 2,
    LEVEL_UP_CURSOR_COMES = 3, /* the hand that picks the stat of the bonus */
    LEVEL_UP_CURSOR_TURNS = 4,
    LEVEL_UP_CURSOR_POINTS = 5,
    LEVEL_UP_CURSOR_GRABS = 6,
    LEVEL_UP_CURSOR_WAITS = 7,
    LEVEL_UP_BURST = 8
};

/* The sounds of the result screen */
enum ResultSound
{
    SE_LEVEL_UP_STARS = 0x3E,
    SE_STATS_COUNT = 0x36,
    SE_COUNT = 0x79,
    SE_MARIO_LEVEL_UP = 0x7A,
    SE_LUIGI_LEVEL_UP = 0x7B,
    SE_BONUS_ROULETTE = 0x123,
    SE_BONUS_CURSOR = 0x162
};

#endif /* GUARD_BATTLE_LEVEL_UP_H */
