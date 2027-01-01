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

/* What is said in the game, in each language */
extern u8 *const gTextStacheWelcome[];    /* "our most popular machine" */
extern u8 *const gTextStachePressStart[]; /* "to view the rules" */
extern u8 *const gTextStacheCongratulations[];
extern u8 *const gTextStacheGoodbye[];
extern u8 *const gTextStacheAskAgain[];
extern u8 *const gTextStacheHighScore[];

#endif /* GUARD_MINIGAME_STACHE_SMASH_H */
