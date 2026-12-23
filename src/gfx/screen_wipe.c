/* Screen wipes: a shape opens or closes over the whole screen (enum WipeKind). */

#include "global.h"
#include "effect/line_window.h"
#include "gfx/screen_wipe.h"
#include "struct/vec.h"
#include "struct/wipe_task.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

/* Turns the point (*x, *y) by angle / 256 of a full turn. */
static inline void wipe_rotate(s32 *x, s32 *y, u8 angle)
{
    if (angle != 0)
    {
        s32 oldX = *x;

        *x = (oldX * (gCosineTable[angle] / 64) - *y * (gSineTable[angle] / 64)) / 256;
        *y = (*y * (gCosineTable[angle] / 64) + oldX * (gSineTable[angle] / 64)) / 256;
    }
}

/* The point function of a wipe: for a frame the points, before the first of which one value is skipped, and for -1
 * their number */
typedef s16 *WipePointsFn(s32 frame);
typedef u8 WipeCountFn(s32 frame);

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
            heap_free(obj->buffer);
        if (obj->release != NULL)
            obj->release(obj->shape);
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
    if (!line_window_start(window, windowArg))
    {
        obj->buffer = (void *)-1;
        if (obj != NULL)
            wipe_destroy(obj, 3);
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
        obj->vertexCount = ((WipeCountFn *)obj->shape)(-1);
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

/* The corner (x, y) turned by angle / 256 of a full turn, in 1/256 pixels */
#define WIPE_ROT_X(x, y, angle) \
    ((x) * (gCosineTable[(angle) & 0xFF] / 64) - (y) * (gSineTable[(angle) & 0xFF] / 64))
#define WIPE_ROT_Y(x, y, angle) \
    ((y) * (gCosineTable[(angle) & 0xFF] / 64) + (x) * (gSineTable[(angle) & 0xFF] / 64))

/* More than half of the screen's diagonal (144 pixels): an ellipse of this radius covers the screen. */
#define WIPE_FULL_RADIUS 150
/* More than the diagonal: the arm of the sweep always ends beyond the screen. */
#define WIPE_ARM_LENGTH 290

/* The frames that have passed, or the frames left for the wipes of kind `backwards` */
#define GET_WIPE_TIME(frames, task, backwards) \
    if ((task)->kind == (backwards))           \
        frames = (task)->time.left;            \
    else                                       \
        frames = (task)->time.duration - (task)->time.left;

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
        s32 frames;
        s32 scale;

        GET_WIPE_TIME(frames, task, WIPE_STAR_CLOSE)
        scale = DIV(frames << 6, task->time.duration);
        if (task->kind == WIPE_STAR_OPEN)
            frames = -frames;
        for (i = 0; i < task->vertexCount; i++)
        {
            s32 x, y;

            x = gWipeStarPoints[i * 2];
            y = gWipeStarPoints[i * 2 + 1];
            wipe_rotate(&x, &y, frames * 3);
            x *= scale;
            y *= scale;
            x += FX8(SCREEN_WIDTH / 2);
            y += FX8(SCREEN_HEIGHT / 2);
            WIPE_VERTS(task)[i].x = x;
            WIPE_VERTS(task)[i].y = y;
        }
        line_window_draw_polygon(WIPE_VERTS(task), task->vertexCount);
        break;
    }
    case WIPE_CROSS_OPEN:
    case WIPE_CROSS_CLOSE:
    {
        s32 frames;
        s32 x, y;
        struct Vec2 *verts;

        GET_WIPE_TIME(frames, task, WIPE_CROSS_OPEN)
        x = DIV(frames * FX8(SCREEN_WIDTH / 2), task->time.duration);
        y = DIV(frames * FX8(SCREEN_HEIGHT / 2), task->time.duration);
        verts = WIPE_VERTS(task);
        verts[0].x = x;
        verts[0].y = y;
        verts[2].x = FX8(SCREEN_WIDTH) - x;
        verts[2].y = y;
        verts[4].x = FX8(SCREEN_WIDTH) - x;
        verts[4].y = FX8(SCREEN_HEIGHT) - y;
        verts[6].x = x;
        verts[6].y = FX8(SCREEN_HEIGHT) - y;
        line_window_draw_polygon(verts, task->vertexCount);
        break;
    }
    case WIPE_DIAGONAL_OPEN:
    case WIPE_DIAGONAL_CLOSE:
    {
        s32 frames;
        s32 x, y;
        struct Vec2 *verts;

        GET_WIPE_TIME(frames, task, WIPE_DIAGONAL_OPEN)
        x = DIV(frames * FX8(SCREEN_WIDTH / 2), task->time.duration);
        y = DIV(frames * FX8(SCREEN_HEIGHT / 2), task->time.duration);
        verts = WIPE_VERTS(task);
        verts[1].y = y;
        verts[3].x = FX8(SCREEN_WIDTH) - x;
        verts[5].y = FX8(SCREEN_HEIGHT) - y;
        verts[7].x = x;
        line_window_draw_polygon(verts, task->vertexCount);
        break;
    }
    case WIPE_SWEEP_OPEN:
    case WIPE_SWEEP_CLOSE:
    {
        s32 frames;
        u32 angle;
        struct Vec2 *verts;

        GET_WIPE_TIME(frames, task, WIPE_SWEEP_OPEN)
        angle = UDIV(frames << 6, task->time.duration);
        verts = WIPE_VERTS(task);
        verts[1].x = gCosineTable[angle & 0xFF] / 64 * WIPE_ARM_LENGTH;
        verts[1].y = gSineTable[angle & 0xFF] / 64 * WIPE_ARM_LENGTH;
        line_window_draw_polygon(verts, task->vertexCount);
        break;
    }
    case WIPE_SPIN_OPEN:
    case WIPE_SPIN_CLOSE:
    {
        s32 frames;
        s32 cornerX, cornerY;

        GET_WIPE_TIME(frames, task, WIPE_SPIN_CLOSE)
        /* frames becomes the progress in 1/1024: it sizes the corners, and frames / 8 is the angle */
        frames = DIV(frames << 10, task->time.duration);
        cornerX = frames * -(SCREEN_WIDTH / 2) / 1024;
        cornerY = frames * -(SCREEN_HEIGHT / 2) / 1024;
        if (task->kind == WIPE_SPIN_OPEN)
            frames = -frames;
        WIPE_VERTS(task)[0].x = WIPE_ROT_X(cornerX, cornerY, frames / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[0].y = WIPE_ROT_Y(cornerX, cornerY, frames / 8) + FX8(SCREEN_HEIGHT / 2);
        cornerX = -cornerX;
        WIPE_VERTS(task)[1].x = WIPE_ROT_X(cornerX, cornerY, frames / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[1].y = WIPE_ROT_Y(cornerX, cornerY, frames / 8) + FX8(SCREEN_HEIGHT / 2);
        cornerY = -cornerY;
        WIPE_VERTS(task)[2].x = WIPE_ROT_X(cornerX, cornerY, frames / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[2].y = WIPE_ROT_Y(cornerX, cornerY, frames / 8) + FX8(SCREEN_HEIGHT / 2);
        cornerX = -cornerX;
        WIPE_VERTS(task)[3].x = WIPE_ROT_X(cornerX, cornerY, frames / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[3].y = WIPE_ROT_Y(cornerX, cornerY, frames / 8) + FX8(SCREEN_HEIGHT / 2);
        line_window_draw_polygon(WIPE_VERTS(task), task->vertexCount);
        break;
    }
    case WIPE_ROUND_OPEN:
    case WIPE_ROUND_CLOSE:
    {
        s32 frames;
        s32 radiusX, radiusY;
        s32 size = WIPE_FULL_RADIUS;

        GET_WIPE_TIME(frames, task, WIPE_ROUND_CLOSE)
        radiusX = DIV(size * frames, task->time.duration);
        radiusY = DIV(size * frames, task->time.duration);
        line_window_draw_ellipse(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, radiusX, radiusY);
        break;
    }
    case WIPE_EYE_OPEN:
    case WIPE_EYE_CLOSE:
    {
        s32 frames;
        s32 radius;

        GET_WIPE_TIME(frames, task, WIPE_EYE_CLOSE)
        radius = DIV(frames * WIPE_FULL_RADIUS, task->time.duration);
        line_window_draw_ellipse(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, WIPE_FULL_RADIUS, radius);
        break;
    }
    case WIPE_CIRCLE_OPEN:
    case WIPE_CIRCLE_CLOSE:
    {
        s32 centerX = SCREEN_WIDTH / 2;
        s32 centerY = SCREEN_HEIGHT / 2;
        s32 size = WIPE_FULL_RADIUS;
        struct WipeCircle *circle = task->shape;
        s32 frames;
        s32 radiusX, radiusY;

        if (circle != NULL)
        {
            centerX = circle->x;
            centerY = circle->y;
            size = circle->radius;
        }
        GET_WIPE_TIME(frames, task, WIPE_CIRCLE_CLOSE)
        radiusX = DIV(frames * size, task->time.duration);
        radiusY = DIV(frames * size, task->time.duration);
        line_window_draw_ellipse(centerX, centerY, radiusX, radiusY);
        break;
    }
    case WIPE_FUNCTION_BACKWARDS:
    case WIPE_FUNCTION:
    {
        s32 frames;
        s16 *coords;
        struct Vec2 *verts;

        GET_WIPE_TIME(frames, task, WIPE_FUNCTION_BACKWARDS)
        coords = ((WipePointsFn *)task->shape)(frames);
        for (i = 0; i < task->vertexCount; i++)
        {
            verts = &WIPE_VERTS(task)[i];
            verts->x = FX8(*++coords);
            verts->y = FX8(*++coords);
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
