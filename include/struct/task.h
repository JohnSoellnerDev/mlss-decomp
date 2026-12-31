#ifndef GUARD_STRUCT_TASK_H
#define GUARD_STRUCT_TASK_H

#include "global.h"

struct Actor;
struct Sprite;
struct SpriteNode;

/* tasks_pause_all leaves these alone */
#define TASK_PRIO_FIRST 0
#define TASK_PRIO_LAST  0xFF

/* A task of the main loop's scheduler: every object that run_tasks runs once a frame is one. The constructor
 * links it into the list at gSys.listHead, the destructor takes it out. */
class Task
{
public:
    u8 state;             /* 0 at first; for the object's own use */
    u8 prio;              /* the list is kept sorted by it, lowest first */
    u16 active       : 1; /* run_tasks only runs active tasks */
    u16 ranThisFrame : 1; /* set once the task has run this frame */
    s16 period       : 4; /* n > 0: runs n times a frame, n < 0: once every -n frames */
    u16 periodCount  : 4; /* run_tasks' counter for period */
    u16 depth        : 6; /* position in the list when it was inserted */

    u32 runCount; /* times run */
    u8 tag[4];
    struct Task *prev;
    struct Task *next;
    struct Task *parent; /* the task that was running when this one was inserted */

    Task(u8 prio, const char *tag);
    ~Task();
    virtual void run() = 0;
    void pause();
    void resume();
};

/* A node of the pool World.taskFree, on one of the per-frame task lists (World.blockingTasks to
 * World.frameTasks). run_task_list calls fn(node) once per frame; a node whose fn is NULL is taken off
 * its list and goes back to the pool. Everything after fn belongs to the task: tasks with their own
 * use of it have their own struct that starts with next and fn. */
struct TaskNode
{
    struct TaskNode *next;
    void (*fn)(struct TaskNode *);

    union
    {
        void *obj;  /* the object the task works on */
        u32 number; /* the number it shows, as to_bcd returns it */
    };

    union
    {
        void *data;
        u32 paletteAnim; /* which animation, as PaletteFader::anim_find returns it */
    };

    s16 timer; /* task_list_add and the others clear it */
    s16 x;
    s16 y;
    s16 index;
    s16 step;
    u8 filler1A[2];
};

/* An effect run by a script of halfwords (effect_spawn_at), on a node of the same pool */
struct EffectTask
{
    struct EffectTask *next;
    void (*fn)(struct EffectTask *); /* NULL ends the effect */

    union
    {
        struct Actor *owner;
        struct Sprite *sprite;    /* one the effect made itself */
        struct SpriteNode *nodes; /* the points of a node effect */
    };

    s16 *script;
    s16 timer; /* frames until the next command; a node effect's points still to spawn */
    s16 x;
    s16 y;
    s16 z;
    s16 frame;
    u8 filler1A[2];
};

/* A node of World.rasterList, from the same pool: `handler` runs in the VCOUNT interrupt at scanline
 * `line`, `fn` once per frame like a TaskNode's. The list is sorted by line. */
struct RasterNode
{
    struct RasterNode *next;
    void (*fn)(struct RasterNode *); /* NULL frees the node */
    struct RasterNode *link;         /* the node whose slide this one follows */
    void (*handler)(struct RasterNode *);
    s16 line;
    s16 ticks;  /* since the voice message ended */
    s16 slide;  /* how far the background or the window has slid, in lines */
    s16 scroll; /* BG2's vertical scroll in the timer window */
};

#endif /* GUARD_STRUCT_TASK_H */
