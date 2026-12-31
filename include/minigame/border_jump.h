#ifndef GUARD_MINIGAME_BORDER_JUMP_H
#define GUARD_MINIGAME_BORDER_JUMP_H

#include "global.h"

#include "struct/task.h"
struct BorderBro;
struct BorderFlagpole;
struct BorderJump;
struct BorderDrawTask;
struct MiniObj;
struct MiniObjList;
struct Rope;

void border_emote_step(struct MiniObj *emote, struct MiniObjList *list);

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
