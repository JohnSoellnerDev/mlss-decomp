#ifndef GUARD_STRUCT_SHAPE_TASK_H
#define GUARD_STRUCT_SHAPE_TASK_H

#include "global.h"
#include "struct/task.h"

/* Where a round wipe closes */
struct WipeCircle
{
    s16 x;
    s16 y;
    s16 radius; /* when it is wide open */
    s16 mode; /* the fade mode of the room (6, 7), for clear_bd4_bit6 */
} __attribute__((packed, aligned(2)));

struct WipeTime
{
    s16 left; /* in frames */
    u16 duration;
};

/*
 * A screen wipe (iris) task: iris_timer_step redraws the window shape each frame from
 * time, and the task ends (calling release with shape) when it runs out.
 */
struct ShapeTask
{
    struct Task task;
    void *buffer;           /* the shape's vertices (struct Vec2), or -1 when it failed */
    void (*release)(void *shape);
    void *shape; /* the struct WipeCircle (kinds 14, 15), or the function that gives the vertices (16, 17) */
    u8 filler28[0x32 - 0x28];
    u8 vertexCount;
    u8 kind; /* the shape; each comes in a pair that runs in opposite directions */
    u8 filler34[0x40 - 0x34];
    struct WipeTime time;
};

#endif // GUARD_STRUCT_SHAPE_TASK_H
