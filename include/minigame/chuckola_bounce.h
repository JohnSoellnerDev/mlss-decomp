#ifndef GUARD_MINIGAME_CHUCKOLA_BOUNCE_H
#define GUARD_MINIGAME_CHUCKOLA_BOUNCE_H

#include "global.h"

#include "struct/task.h"
struct ChuckolaBro;
struct ChuckolaGame;
struct ChuckolaPair;
struct ChuckolaRock;
struct Chuckorok;
struct ChuckolaDrawTask;
struct MiniObj;
struct MiniObjList;
struct TimeBar;
struct Vec3;

void chuckola_trail_step(struct MiniObj *trail, struct MiniObjList *list);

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
