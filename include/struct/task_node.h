#ifndef GUARD_STRUCT_TASK_NODE_H
#define GUARD_STRUCT_TASK_NODE_H

#include "global.h"

/* A node of the pool World.taskFree, on one of the per-frame task lists (World.list40 to
 * World.frameTasks). run_task_list calls fn(node) once per frame; a node whose fn is NULL is taken off
 * its list and goes back to the pool. Everything after fn belongs to the task: tasks with their own
 * use of it have their own struct that starts with next and fn. */
struct TaskNode
{
    struct TaskNode *next;
    void (*fn)(struct TaskNode *);
    void *obj; /* the object the task works on */
    void *data;
    u16 timer; /* list_add_task and the others clear it */
    s16 unk12;
    s16 unk14;
    s16 unk16;
    s16 unk18;
    u8 filler1A[2];
};

/* A node of World.rasterList, from the same pool: `handler` runs in the VCOUNT interrupt at scanline
 * `line`, `fn` once per frame like a TaskNode's. The list is sorted by line. */
struct RasterNode
{
    struct RasterNode *next;
    void (*fn)(struct RasterNode *);      /* NULL frees the node */
    struct RasterNode *link;              /* the node whose slide this one follows */
    void (*handler)(struct RasterNode *);
    s16 line;
    s16 ticks;                            /* since the voice message ended */
    u16 slide;                            /* how far the background or the window has slid, in lines */
    u16 scroll;                           /* BG2's vertical scroll in the timer window */
};

#endif /* GUARD_STRUCT_TASK_NODE_H */
