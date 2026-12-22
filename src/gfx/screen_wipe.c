/* Screen wipes: a shape opens or closes over the whole screen (enum WipeKind). */

#include "global.h"
#include "struct/wipe_task.h"
#include "struct/vec.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/screen_wipe.h"
#include "system/agb_main.h"

/* Turns the point (*pa, *pb) by a / 256 of a full turn. */
static inline void wipe_rotate(s32 *pa, s32 *pb, u8 a)
{
    if (a != 0)
    {
        s32 a0 = *pa;

        *pa = (a0 * (gCosineTable[a] / 64) - *pb * (gSineTable[a] / 64)) / 256;
        *pb = (*pb * (gCosineTable[a] / 64) + a0 * (gSineTable[a] / 64)) / 256;
    }
}

#define WIPE_VERTS(task) ((struct Vec2 *)(task)->buffer)

extern const u8 gWipeTaskClass[];

/* wipe_destroy for the functions of this file */
static inline void shape_task_release(struct WipeTask *obj, u32 freeMem)
{
    obj->task.vtable = gWipeTaskClass;
    if (obj->buffer != (void *)-1)
    {
        line_window_stop();
        if (obj->buffer != NULL)
        {
            heap_free(obj->buffer);
        }
        if (obj->release != NULL)
        {
            obj->release(obj->shape);
        }
    }
    task_remove(&obj->task, freeMem);
}

#define FX8(n) ((n) << 8)
extern const u8 gHeapTagWipePoints[];

/* Starts a wipe that takes `duration` frames. shape is the struct WipeCircle or the point function of the
 * kinds that have one (the function returns the number of points for -1); window is the DMA channel and
 * windowArg the layers of line_window_start. If the windows are in use already the task ends at once. */
struct WipeTask *wipe_init(struct WipeTask *obj, u8 taskKind, const u8 *tag, u8 kind, u16 duration,
                           void *shape, u32 window, u32 windowArg, void (*release)(void *shape))
{
    task_insert(&obj->task, taskKind, tag);
    obj->task.vtable = gWipeTaskClass;
    if (line_window_start(window, windowArg) == 0)
    {
        obj->buffer = (void *)-1;
        if (obj != NULL)
        {
            wipe_destroy(obj, 3);
        }
        return obj;
    }
    obj->buffer = NULL;
    obj->kind = kind;
    obj->time.duration = duration;
    obj->release = release;
    obj->shape = shape;
    switch (kind)
    {
    case WIPE_STAR_OPEN:
    case WIPE_STAR_CLOSE:
        obj->vertexCount = 10;
        obj->buffer = heap_alloc_block(1, 10 * sizeof(struct Vec2), gHeapTagWipePoints);
        obj->time.left = duration;
        wipe_step(obj);
        break;
    case WIPE_CROSS_OPEN:
    case WIPE_CROSS_CLOSE:
        obj->vertexCount = 8;
        obj->buffer = heap_alloc_block(1, 8 * sizeof(struct Vec2), gHeapTagWipePoints);
        obj->time.left = duration;
        WIPE_VERTS(obj)[1].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[1].y = 0;
        WIPE_VERTS(obj)[3].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[3].y = FX8(SCREEN_HEIGHT / 2);
        WIPE_VERTS(obj)[5].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[5].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[7].x = 0;
        WIPE_VERTS(obj)[7].y = FX8(SCREEN_HEIGHT / 2);
        wipe_step(obj);
        break;
    case WIPE_DIAGONAL_OPEN:
    case WIPE_DIAGONAL_CLOSE:
        obj->vertexCount = 8;
        obj->buffer = heap_alloc_block(1, 8 * sizeof(struct Vec2), gHeapTagWipePoints);
        obj->time.left = duration;
        WIPE_VERTS(obj)[0].x = 0;
        WIPE_VERTS(obj)[0].y = 0;
        WIPE_VERTS(obj)[1].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[2].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[2].y = 0;
        WIPE_VERTS(obj)[3].y = FX8(SCREEN_HEIGHT / 2);
        WIPE_VERTS(obj)[4].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[4].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[5].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[6].x = 0;
        WIPE_VERTS(obj)[6].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[7].y = FX8(SCREEN_HEIGHT / 2);
        wipe_step(obj);
        break;
    case WIPE_SWEEP_OPEN:
    case WIPE_SWEEP_CLOSE:
        obj->vertexCount = 4;
        obj->buffer = heap_alloc_block(1, 4 * sizeof(struct Vec2), gHeapTagWipePoints);
        obj->time.left = duration;
        WIPE_VERTS(obj)[0].x = 0;
        WIPE_VERTS(obj)[0].y = 0;
        WIPE_VERTS(obj)[2].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[2].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[3].x = 0;
        WIPE_VERTS(obj)[3].y = FX8(SCREEN_HEIGHT);
        wipe_step(obj);
        break;
    case WIPE_SPIN_OPEN:
    case WIPE_SPIN_CLOSE:
        obj->vertexCount = 4;
        obj->buffer = heap_alloc_block(1, 4 * sizeof(struct Vec2), gHeapTagWipePoints);
    case WIPE_ROUND_OPEN:
    case WIPE_ROUND_CLOSE:
    case WIPE_EYE_OPEN:
    case WIPE_EYE_CLOSE:
    case WIPE_CIRCLE_OPEN:
    case WIPE_CIRCLE_CLOSE:
        obj->time.left = duration;
        wipe_step(obj);
        break;
    case WIPE_FUNCTION_BACKWARDS:
    case WIPE_FUNCTION:
        obj->vertexCount = ((u8 (*)(s32))obj->shape)(-1);
        obj->buffer = heap_alloc_block(1, obj->vertexCount * sizeof(struct Vec2), gHeapTagWipePoints);
        obj->time.left = duration;
        ((u32 (*)(struct WipeTask *))wipe_step)(obj);
        return obj;
    default:
        return obj;
    }
    return obj;
}

extern s16 gWipeStarPoints[];
/* The corner (a, b) turned by ang / 256 of a full turn, in 1/256 pixels */
#define WIPE_ROT_X(a, b, ang) \
    ((a) * (gCosineTable[(ang) & 0xFF] / 64) - (b) * (gSineTable[(ang) & 0xFF] / 64))
#define WIPE_ROT_Y(a, b, ang) \
    ((b) * (gCosineTable[(ang) & 0xFF] / 64) + (a) * (gSineTable[(ang) & 0xFF] / 64))

/* The frames that have passed, or the frames left for the wipes of kind `backwards` */
#define GET_WIPE_TIME(t, task, backwards) \
    if ((task)->kind == (backwards))      \
        t = (task)->time.left;            \
    else                                  \
        t = (task)->time.duration - (task)->time.left;

/* Draws the shape for the next frame. The task ends after the last one. */
void wipe_step(struct WipeTask *task)
{
    s32 i;

    if (--task->time.left == -1)
    {
        if (task != NULL)
            shape_task_release(task, 3);
        return;
    }

    switch (task->kind)
    {
    case WIPE_STAR_OPEN:
    case WIPE_STAR_CLOSE:
    {
        s32 t;
        s32 scale;

        GET_WIPE_TIME(t, task, WIPE_STAR_CLOSE)
        scale = DIV(t << 6, task->time.duration);
        if (task->kind == WIPE_STAR_OPEN)
            t = -t;
        for (i = 0; i < task->vertexCount; i++)
        {
            s32 px, py;

            px = gWipeStarPoints[i * 2];
            py = gWipeStarPoints[i * 2 + 1];
            wipe_rotate(&px, &py, t * 3);
            px *= scale;
            py *= scale;
            px += FX8(SCREEN_WIDTH / 2);
            py += FX8(SCREEN_HEIGHT / 2);
            WIPE_VERTS(task)[i].x = px;
            WIPE_VERTS(task)[i].y = py;
        }
        line_window_draw_polygon(WIPE_VERTS(task), task->vertexCount);
        break;
    }
    case WIPE_CROSS_OPEN:
    case WIPE_CROSS_CLOSE:
    {
        s32 t;
        s32 x, y;
        struct Vec2 *v;

        GET_WIPE_TIME(t, task, WIPE_CROSS_OPEN)
        x = DIV(t * FX8(SCREEN_WIDTH / 2), task->time.duration);
        y = DIV(t * FX8(SCREEN_HEIGHT / 2), task->time.duration);
        v = WIPE_VERTS(task);
        v[0].x = x;
        v[0].y = y;
        v[2].x = FX8(SCREEN_WIDTH) - x;
        v[2].y = y;
        v[4].x = FX8(SCREEN_WIDTH) - x;
        v[4].y = FX8(SCREEN_HEIGHT) - y;
        v[6].x = x;
        v[6].y = FX8(SCREEN_HEIGHT) - y;
        line_window_draw_polygon(v, task->vertexCount);
        break;
    }
    case WIPE_DIAGONAL_OPEN:
    case WIPE_DIAGONAL_CLOSE:
    {
        s32 t;
        s32 x, y;
        struct Vec2 *v;

        GET_WIPE_TIME(t, task, WIPE_DIAGONAL_OPEN)
        x = DIV(t * FX8(SCREEN_WIDTH / 2), task->time.duration);
        y = DIV(t * FX8(SCREEN_HEIGHT / 2), task->time.duration);
        v = WIPE_VERTS(task);
        v[1].y = y;
        v[3].x = FX8(SCREEN_WIDTH) - x;
        v[5].y = FX8(SCREEN_HEIGHT) - y;
        v[7].x = x;
        line_window_draw_polygon(v, task->vertexCount);
        break;
    }
    case WIPE_SWEEP_OPEN:
    case WIPE_SWEEP_CLOSE:
    {
        s32 t;
        u32 angle;
        struct Vec2 *v;

        GET_WIPE_TIME(t, task, WIPE_SWEEP_OPEN)
        angle = UDIV(t << 6, task->time.duration);
        v = WIPE_VERTS(task);
        v[1].x = gCosineTable[angle & 0xFF] / 64 * 0x122;
        v[1].y = gSineTable[angle & 0xFF] / 64 * 0x122;
        line_window_draw_polygon(v, task->vertexCount);
        break;
    }
    case WIPE_SPIN_OPEN:
    case WIPE_SPIN_CLOSE:
    {
        s32 t;
        s32 a, b;

        GET_WIPE_TIME(t, task, WIPE_SPIN_CLOSE)
        /* t becomes the progress in 1/1024: it sizes the corners, and t / 8 is the angle */
        t = DIV(t << 10, task->time.duration);
        a = t * -120 / 1024;
        b = t * -80 / 1024;
        if (task->kind == WIPE_SPIN_OPEN)
            t = -t;
        WIPE_VERTS(task)[0].x = WIPE_ROT_X(a, b, t / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[0].y = WIPE_ROT_Y(a, b, t / 8) + FX8(SCREEN_HEIGHT / 2);
        a = -a;
        WIPE_VERTS(task)[1].x = WIPE_ROT_X(a, b, t / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[1].y = WIPE_ROT_Y(a, b, t / 8) + FX8(SCREEN_HEIGHT / 2);
        b = -b;
        WIPE_VERTS(task)[2].x = WIPE_ROT_X(a, b, t / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[2].y = WIPE_ROT_Y(a, b, t / 8) + FX8(SCREEN_HEIGHT / 2);
        a = -a;
        WIPE_VERTS(task)[3].x = WIPE_ROT_X(a, b, t / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[3].y = WIPE_ROT_Y(a, b, t / 8) + FX8(SCREEN_HEIGHT / 2);
        line_window_draw_polygon(WIPE_VERTS(task), task->vertexCount);
        break;
    }
    case WIPE_ROUND_OPEN:
    case WIPE_ROUND_CLOSE:
    {
        s32 t;
        s32 scale, radius;
        s32 size = 0x96;

        GET_WIPE_TIME(t, task, WIPE_ROUND_CLOSE)
        scale = DIV(size * t, task->time.duration);
        radius = DIV(size * t, task->time.duration);
        line_window_draw_ellipse(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, scale, radius);
        break;
    }
    case WIPE_EYE_OPEN:
    case WIPE_EYE_CLOSE:
    {
        s32 t;
        s32 radius;

        GET_WIPE_TIME(t, task, WIPE_EYE_CLOSE)
        radius = DIV(t * 0x96, task->time.duration);
        line_window_draw_ellipse(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, 0x96, radius);
        break;
    }
    case WIPE_CIRCLE_OPEN:
    case WIPE_CIRCLE_CLOSE:
    {
        s32 cx = SCREEN_WIDTH / 2;
        s32 cy = SCREEN_HEIGHT / 2;
        s32 size = 0x96;
        struct WipeCircle *circle = task->shape;
        s32 t;
        s32 scale, radius;

        if (circle != NULL)
        {
            cx = circle->x;
            cy = circle->y;
            size = circle->radius;
        }
        GET_WIPE_TIME(t, task, WIPE_CIRCLE_CLOSE)
        scale = DIV(t * size, task->time.duration);
        radius = DIV(t * size, task->time.duration);
        line_window_draw_ellipse(cx, cy, scale, radius);
        break;
    }
    case WIPE_FUNCTION_BACKWARDS:
    case WIPE_FUNCTION:
    {
        s32 t;
        s16 *pts;
        struct Vec2 *v;

        GET_WIPE_TIME(t, task, WIPE_FUNCTION_BACKWARDS)
        pts = ((s16 * (*)(s32)) task->shape)(t);
        for (i = 0; i < task->vertexCount; i++)
        {
            v = &WIPE_VERTS(task)[i];
            v->x = *++pts << 8;
            v->y = *++pts << 8;
        }
        line_window_draw_polygon(WIPE_VERTS(task), task->vertexCount);
        break;
    }
    }
}

/* Destructor of a wipe. */
void wipe_destroy(struct WipeTask *task, u32 freeMem)
{
    shape_task_release(task, freeMem);
}
