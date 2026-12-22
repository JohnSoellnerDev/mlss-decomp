#ifndef GUARD_STRUCT_SHAPE_TASK_H
#define GUARD_STRUCT_SHAPE_TASK_H

#include "global.h"
#include "struct/task.h"

struct WipeTime
{
    s16 left; /* in frames */
    u16 duration;
};

/*
 * A screen wipe (iris) task: iris_timer_step redraws the window shape each frame from
 * time, and the task ends (calling release) when it runs out.
 */
struct ShapeTask
{
    struct Task task;
    void *buffer;           /* the shape's vertices (struct Vec2), or -1 when it failed */
    void (*release)(u32 arg);
    u32 releaseArg;         /* also the shape's own data: (x, y, radius) or a vertex callback */
    u8 filler28[0x32 - 0x28];
    u8 vertexCount;
    u8 kind;                /* the shape; each comes in a pair that runs in opposite directions */
    u8 filler34[0x40 - 0x34];
    struct WipeTime time;
};

#endif // GUARD_STRUCT_SHAPE_TASK_H
