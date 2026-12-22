/* Screen-wipe (iris) task: starts the wipe shape, redraws it every frame and releases it. */

#include "global.h"
#include "struct/shape_task.h"
#include "struct/vec.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/screen_wipe.h"
#include "system/agb_main.h"

/* Turns the point (*pa, *pb) by the 256-step angle a (nothing to do for 0). The table values are
   used at 1/64 and the products divided by 256. */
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

extern const u8 gShapeTaskClass[];

/* sprite_release, for iris_timer_step to inline. */
static inline void shape_task_release(struct ShapeTask *obj, u32 freeMem)
{
    obj->task.vtable = gShapeTaskClass;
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
extern const u8 gHeapTagKindSpriteBuf[];

/*
 * Starts a screen wipe task of the given shape that runs for duration frames: opens the
 * window buffer, allocates the shape's vertex buffer (filling in the vertices that never move:
 * screen corners and edge midpoints) and draws the first frame. Kinds 0-1 are a 10-point
 * shape, 2-3 a diamond, 4-5 a rectangle, 6-7 and 8-9 4-point shapes, 10-15 shapes drawn
 * without vertices, and 16-17 a polygon from the function shape (called with -1 for
 * its vertex count). If the window buffer can't be had, the task is released at once.
 */
struct ShapeTask *spawn_kind_sprite(struct ShapeTask *obj, u8 taskKind, const u8 *tag, u8 kind, u16 duration,
                                    void *shape, u32 window, u32 windowArg, void (*release)(void *shape))
{
    task_insert(&obj->task, taskKind, tag);
    obj->task.vtable = gShapeTaskClass;
    if (line_window_start(window, windowArg) == 0)
    {
        obj->buffer = (void *)-1;
        if (obj != NULL)
        {
            sprite_release(obj, 3);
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
    case 0:
    case 1:
        obj->vertexCount = 10;
        obj->buffer = heap_alloc_raw(1, 10 * sizeof(struct Vec2), gHeapTagKindSpriteBuf);
        obj->time.left = duration;
        iris_timer_step(obj);
        break;
    case 2:
    case 3:
        /* diamond: the edge midpoints, the others move */
        obj->vertexCount = 8;
        obj->buffer = heap_alloc_raw(1, 8 * sizeof(struct Vec2), gHeapTagKindSpriteBuf);
        obj->time.left = duration;
        WIPE_VERTS(obj)[1].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[1].y = 0;
        WIPE_VERTS(obj)[3].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[3].y = FX8(SCREEN_HEIGHT / 2);
        WIPE_VERTS(obj)[5].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[5].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[7].x = 0;
        WIPE_VERTS(obj)[7].y = FX8(SCREEN_HEIGHT / 2);
        iris_timer_step(obj);
        break;
    case 4:
    case 5:
        /* rectangle: the corners and one coordinate of each edge midpoint */
        obj->vertexCount = 8;
        obj->buffer = heap_alloc_raw(1, 8 * sizeof(struct Vec2), gHeapTagKindSpriteBuf);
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
        iris_timer_step(obj);
        break;
    case 6:
    case 7:
        /* three corners fixed, vertex 1 sweeps round */
        obj->vertexCount = 4;
        obj->buffer = heap_alloc_raw(1, 4 * sizeof(struct Vec2), gHeapTagKindSpriteBuf);
        obj->time.left = duration;
        WIPE_VERTS(obj)[0].x = 0;
        WIPE_VERTS(obj)[0].y = 0;
        WIPE_VERTS(obj)[2].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[2].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[3].x = 0;
        WIPE_VERTS(obj)[3].y = FX8(SCREEN_HEIGHT);
        iris_timer_step(obj);
        break;
    case 8:
    case 9:
        obj->vertexCount = 4;
        obj->buffer = heap_alloc_raw(1, 4 * sizeof(struct Vec2), gHeapTagKindSpriteBuf);
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
        obj->time.left = duration;
        iris_timer_step(obj);
        break;
    case 16:
    case 17:
        obj->vertexCount = ((u8 (*)(s32))obj->shape)(-1);
        obj->buffer = heap_alloc_raw(1, obj->vertexCount << 3, gHeapTagKindSpriteBuf);
        obj->time.left = duration;
        ((u32 (*)(struct ShapeTask *))iris_timer_step)(obj);
        return obj;
    default:
        return obj;
    }
    return obj;
}

extern s16 gShapeTable[];
/* Corner (a, b) rotated by the 256-step angle ang, in 1/256 pixels. */
#define WIPE_ROT_X(a, b, ang) \
    ((a) * (gCosineTable[(ang) & 0xFF] / 64) - (b) * (gSineTable[(ang) & 0xFF] / 64))
#define WIPE_ROT_Y(a, b, ang) \
    ((b) * (gCosineTable[(ang) & 0xFF] / 64) + (a) * (gSineTable[(ang) & 0xFF] / 64))

/* Redraws the wipe shape for the frame, or releases the task when its time runs out. */
void iris_timer_step(struct ShapeTask *task)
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
    case 0:
    case 1:
    {
        s32 t;
        s32 scale;

        if (task->kind == 1)
            t = task->time.left;
        else
            t = task->time.duration - task->time.left;
        scale = DIV(t << 6, task->time.duration);
        if (task->kind == 0)
            t = -t;
        for (i = 0; i < task->vertexCount; i++)
        {
            s32 px, py;

            px = gShapeTable[i * 2];
            py = gShapeTable[i * 2 + 1];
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
    case 2:
    case 3:
    {
        s32 t;
        s32 x, y;
        struct Vec2 *v;

        if (task->kind == 2)
            t = task->time.left;
        else
            t = task->time.duration - task->time.left;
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
    case 4:
    case 5:
    {
        s32 t;
        s32 x, y;
        struct Vec2 *v;

        if (task->kind == 4)
            t = task->time.left;
        else
            t = task->time.duration - task->time.left;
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
    case 6:
    case 7:
    {
        s32 t;
        u32 angle;
        struct Vec2 *v;

        if (task->kind == 6)
            t = task->time.left;
        else
            t = task->time.duration - task->time.left;
        angle = UDIV(t << 6, task->time.duration);
        v = WIPE_VERTS(task);
        v[1].x = gCosineTable[angle & 0xFF] / 64 * 0x122;
        v[1].y = gSineTable[angle & 0xFF] / 64 * 0x122;
        line_window_draw_polygon(v, task->vertexCount);
        break;
    }
    case 8:
    case 9:
    {
        s32 t;
        s32 a, b;

        if (task->kind == 9)
            t = task->time.left;
        else
            t = task->time.duration - task->time.left;
        /* t becomes the progress in 1/1024: it sizes the corners, and t / 8 is the angle */
        t = DIV(t << 10, task->time.duration);
        a = t * -120 / 1024;
        b = t * -80 / 1024;
        if (task->kind == 8)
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
    case 10:
    case 11:
    {
        s32 t;
        s32 scale, radius;
        s32 size = 0x96;

        if (task->kind == 11)
            t = task->time.left;
        else
            t = task->time.duration - task->time.left;
        scale = DIV(size * t, task->time.duration);
        radius = DIV(size * t, task->time.duration);
        line_window_draw_ellipse(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, scale, radius);
        break;
    }
    case 12:
    case 13:
    {
        s32 t;
        s32 radius;

        if (task->kind == 13)
            t = task->time.left;
        else
            t = task->time.duration - task->time.left;
        radius = DIV(t * 0x96, task->time.duration);
        line_window_draw_ellipse(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, 0x96, radius);
        break;
    }
    case 14:
    case 15:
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
        if (task->kind == 15)
            t = task->time.left;
        else
            t = task->time.duration - task->time.left;
        scale = DIV(t * size, task->time.duration);
        radius = DIV(t * size, task->time.duration);
        line_window_draw_ellipse(cx, cy, scale, radius);
        break;
    }
    case 16:
    case 17:
    {
        s32 t;
        s16 *pts;
        struct Vec2 *v;

        if (task->kind == 16)
            t = task->time.left;
        else
            t = task->time.duration - task->time.left;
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

/* Releases a screen-wipe task: clears its class, frees its vertex buffer (unless it failed to
   allocate, -1) and calls its release callback, then removes it from the task list. */
void sprite_release(struct ShapeTask *task, u32 freeMem)
{
    task->task.vtable = gShapeTaskClass;
    if (task->buffer != (void *)-1)
    {
        line_window_stop();
        if (task->buffer != NULL)
        {
            heap_free(task->buffer);
        }
        if (task->release != NULL)
        {
            task->release(task->shape);
        }
    }
    task_remove(&task->task, freeMem);
}
