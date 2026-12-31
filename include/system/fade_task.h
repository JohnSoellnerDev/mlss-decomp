#ifndef GUARD_SYSTEM_FADE_TASK_H
#define GUARD_SYSTEM_FADE_TASK_H

#include "global.h"
#include "struct/task.h"

struct MovingSprite;

/* FadeTask.mode */
enum FadeMode
{
    FADE_FROM_BLACK,
    FADE_TO_BLACK,
    FADE_FROM_WHITE,
    FADE_TO_WHITE
};

/* A fade of the whole screen to or from black or white */
class FadeTask : public Task
{
public:
    u16 duration;
    u16 counter;
    u8 mode; /* enum FadeMode */

    FadeTask(u8 prio, const char *tag, u32 mode, u16 duration);
    ~FadeTask();
    virtual void run();
    void set_blend(s32 mode, s32 elapsed, s32 total);
};

#endif /* GUARD_SYSTEM_FADE_TASK_H */
