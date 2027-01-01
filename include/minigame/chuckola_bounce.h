#ifndef GUARD_MINIGAME_CHUCKOLA_BOUNCE_H
#define GUARD_MINIGAME_CHUCKOLA_BOUNCE_H

#include "global.h"

#include "struct/task.h"
class ChuckolaBro;
class ChuckolaGame;
class ChuckolaPair;
class ChuckolaRock;
class Chuckorok;
class ChuckolaDrawTask;
class MiniObj;
class MiniObjList;
class TimeBar;
struct Vec3;

void chuckola_trail_step(MiniObj *trail, MiniObjList *list);

/* Draws the sprites of "Chuckola Bounce" each frame, whatever the game itself does; the game is its parent. */
class ChuckolaDrawTask : public Task
{
public:
    s32 scrollX;
    s32 scrollY;

    ChuckolaDrawTask(u8 prio, const char *tag);
    virtual ~ChuckolaDrawTask();
    virtual void run();
};

#endif /* GUARD_MINIGAME_CHUCKOLA_BOUNCE_H */
