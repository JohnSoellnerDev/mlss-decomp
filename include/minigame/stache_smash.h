#ifndef GUARD_MINIGAME_STACHE_SMASH_H
#define GUARD_MINIGAME_STACHE_SMASH_H

#include "global.h"

#include "struct/task.h"
class StacheDrawTask;
class MiniObj;
class MiniObjList;
class StacheBar;
class StacheBarEnd;
class StacheClock;
class StacheGame;
class StacheMouth;
class StacheScores;
class StacheStar;

/* Draws the sprites of "Star Stache Smash" each frame, whatever the game itself does; the game is its
 * parent. */
class StacheDrawTask : public Task
{
public:
    s32 scrollX;
    s32 scrollY;

    StacheDrawTask(u8 prio, const char *tag);
    virtual ~StacheDrawTask();
    virtual void run();
};

#endif /* GUARD_MINIGAME_STACHE_SMASH_H */
