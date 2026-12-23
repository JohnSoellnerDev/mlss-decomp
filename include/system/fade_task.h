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
struct FadeTask
{
    struct Task task;
    u16 duration;
    u16 counter;
    u8 mode; /* enum FadeMode */
};

void fade_task_set_blend(struct FadeTask *fade, s32 mode, s32 elapsed, s32 total);
void fade_task_update(struct FadeTask *obj);
void fade_task_destroy(struct FadeTask *fade, u32 prio);
struct FadeTask *fade_task_create(struct FadeTask *fade, u8 prio, const u8 *tag, u32 mode, u16 duration);
void moving_sprite_destroy(struct MovingSprite *sprite, u32 flags);

#endif /* GUARD_SYSTEM_FADE_TASK_H */
