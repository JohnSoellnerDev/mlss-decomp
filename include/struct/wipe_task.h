#ifndef GUARD_STRUCT_WIPE_TASK_H
#define GUARD_STRUCT_WIPE_TASK_H

#include "global.h"
#include "struct/task.h"

struct Vec2;

/* Where a round wipe closes */
struct WipeCircle
{
    s16 x;
    s16 y;
    s16 radius; /* when it is wide open */
    s16 mode;   /* the fade mode of the room (6, 7), for room_circle_wipe_done */
} __attribute__((packed, aligned(2)));

/* The shapes of a wipe. The even ones open from nothing to the whole screen, the odd ones close. */
enum WipeKind
{
    WIPE_STAR_OPEN, /* a turning star */
    WIPE_STAR_CLOSE,
    WIPE_CROSS_OPEN, /* a star with four points to the edges of the screen */
    WIPE_CROSS_CLOSE,
    WIPE_DIAGONAL_OPEN, /* one with four points to the corners */
    WIPE_DIAGONAL_CLOSE,
    WIPE_SWEEP_OPEN, /* an edge that turns around the top left corner */
    WIPE_SWEEP_CLOSE,

    WIPE_SPIN_OPEN, /* a turning rectangle */
    WIPE_SPIN_CLOSE,
    WIPE_ROUND_OPEN, /* a circle around the middle */
    WIPE_ROUND_CLOSE,
    WIPE_EYE_OPEN, /* an ellipse that only changes its height */
    WIPE_EYE_CLOSE,
    WIPE_CIRCLE_OPEN, /* a circle around the point of a struct WipeCircle */
    WIPE_CIRCLE_CLOSE,

    WIPE_FUNCTION_BACKWARDS, /* the points come from a function: it gets the frames left */
    WIPE_FUNCTION            /* or the frames that have passed */
};

struct WipeTime
{
    s16 left; /* in frames */
    u16 duration;
};

/* A screen wipe: windows 0 and 1 show the inside of a shape that changes from frame to frame. release is
 * called with shape at the end. */
class WipeTask : public Task
{
public:
    Vec2 *points; /* of the shape, or -1 when the windows were in use */
    void (*release)(void *shape);
    void *shape;              /* the struct WipeCircle, or the function that gives the points */
    u8 filler28[0x32 - 0x28]; /* unknown */

    u8 vertexCount;
    u8 kind;                  /* enum WipeKind */
    u8 filler34[0x40 - 0x34]; /* unknown */
    WipeTime time;

    WipeTask(u8 prio, const char *tag, u8 kind, u16 duration, void *shape, u32 window, u32 windowArg,
             void (*release)(void *shape));
    ~WipeTask();
    virtual void run();
};

#endif /* GUARD_STRUCT_WIPE_TASK_H */
