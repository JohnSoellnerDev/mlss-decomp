#ifndef GUARD_MENU_GAME_OVER_SCREEN_H
#define GUARD_MENU_GAME_OVER_SCREEN_H

#include "global.h"

#include "struct/task.h"
class GameOver;
class Task;

/* Draws the sprites of the game over screen */
class GameOverDrawTask : public Task
{
public:
    GameOverDrawTask(u8 prio, const char *tag);
    virtual void run();
};

extern u8 *const gTextLastSave[]; /* "Continue from last saved area" */

#endif /* GUARD_MENU_GAME_OVER_SCREEN_H */
