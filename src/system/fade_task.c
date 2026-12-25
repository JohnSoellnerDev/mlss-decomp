/* A task that fades the screen by a blend. */

#include "global.h"
#include "math/spline_path.h"
#include "system/fade_task.h"
#include "system/hardware.h"
#include "system/task.h"

extern const u8 gFadeTaskClass[];

void fade_task_set_blend(struct FadeTask *fade, s32 mode, s32 elapsed, s32 total)
{
    switch (mode)
    {
    case FADE_FROM_BLACK:
        REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
        REG_BUF_BLDY = 0x10 - elapsed * 16 / total;
        break;

    case FADE_TO_BLACK:
        REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
        REG_BUF_BLDY = elapsed * 16 / total;
        break;

    case FADE_FROM_WHITE:
        REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
        REG_BUF_BLDY = 0x10 - elapsed * 16 / total;
        break;

    case FADE_TO_WHITE:
        REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
        REG_BUF_BLDY = elapsed * 16 / total;
        break;
    }
}

void fade_task_update(struct FadeTask *obj)
{
    obj->counter++;
    fade_task_set_blend(obj, obj->mode, obj->counter, obj->duration);
    if (obj->counter >= obj->duration && obj != NULL)
    {
        obj->task.vtable = gFadeTaskClass;
        task_remove(&obj->task, 3);
    }
}

void fade_task_destroy(struct FadeTask *fade, u32 prio)
{
    fade->task.vtable = gFadeTaskClass;
    task_remove(&fade->task, prio);
}

/* Fades the screen over a number of frames (0: at once); the task frees itself at the end. */
struct FadeTask *fade_task_create(struct FadeTask *fade, u8 prio, const u8 *tag, u32 mode, u16 duration)
{
    task_insert(&fade->task, prio, tag);
    fade->task.vtable = gFadeTaskClass;

    if (duration == 0)
    {
        fade_task_set_blend(fade, mode, 1, 1);
        copy_shadow_to_io();
        if (fade != NULL)
            fade_task_destroy(fade, 3);
    }
    else
    {
        fade->duration = duration;
        fade->mode = mode;
        fade->counter = 0;
    }

    return fade;
}

void moving_sprite_destroy(struct MovingSprite *sprite, u32 flags)
{
    sprite->task.vtable = gMovingSpriteClass;
    task_remove(&sprite->task, flags);
}
