#ifndef GUARD_MINIGAME_BORDER_JUMP_H
#define GUARD_MINIGAME_BORDER_JUMP_H

#include "global.h"

#include "struct/task.h"
class BorderBro;
class BorderFlagpole;
class BorderJump;
class BorderDrawTask;
class MiniObj;
class MiniObjList;
class Rope;

void border_emote_step(MiniObj *emote, MiniObjList *list);

/* Draws the sprites of "Border Jump" each frame, whatever the game itself does; the game is its parent. */
class BorderDrawTask : public Task
{
public:
    s32 scrollX;
    s32 scrollY;

    BorderDrawTask(u8 prio, const char *tag);
    virtual ~BorderDrawTask();
    virtual void run();
};

#endif /* GUARD_MINIGAME_BORDER_JUMP_H */
