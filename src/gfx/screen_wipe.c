/* Screen-wipe (iris) task: starts the wipe shape, redraws it every frame and releases it. */

#include "global.h"
#include "struct/sprite_entry.h"
#include "ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/screen_wipe.h"
#include "system/agb_main.h"

struct SpriteObj
{
    u8 filler0[0x08];
    struct SpriteEntry *entry;
    u8 filler0C[0x28 - 0x0C];
    struct SpriteObj *main;
    struct SpriteObj *owner;
    struct SpriteObj *child;
    u8 filler34[0x38 - 0x34];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    void (*callback)(struct SpriteObj *obj);
    u8 filler50[0x9C - 0x50];
    u32 mode;
    u32 unkA0;
    u32 phaseTimer;
    u32 phase;
    u16 timer;
    u16 timer2;
    u8 fillerB0[0x113 - 0xB0];
    u8 unk113;
};

/*
 * A screen wipe (iris) task: iris_timer_step redraws the window shape each frame from
 * framesLeft and duration, and the task ends (calling release) when framesLeft runs out.
 */
struct ShapeTask
{
    u8 filler0[0x18];
    void *cls;
    void *buffer;           /* the shape's vertices (struct WipeVertex), or -1 when it failed */
    void (*release)(u32 arg);
    u32 releaseArg;         /* also the shape's own data: (x, y, radius) or a vertex callback */
    u8 filler28[0x32 - 0x28];
    u8 vertexCount;
    u8 kind;                /* the shape; each comes in a pair that runs in opposite directions */
    u8 filler34[0x40 - 0x34];
    s16 framesLeft;
    u16 duration;
};

/* A vertex of a wipe shape, in 8.8 fixed-point screen coordinates. */
struct WipeVertex
{
    s32 x;
    s32 y;
};

#define WIPE_VERTS(task) ((struct WipeVertex *)(task)->buffer)


extern const u8 gShapeTaskClass[];

/* sprite_release, for iris_timer_step to inline. */
static inline void shape_task_release(struct ShapeTask *obj, u32 freeMem)
{
    obj->cls = (void *)gShapeTaskClass;
    if (obj->buffer != (void *)-1)
    {
        stop_dma_channel();
        if (obj->buffer != NULL)
        {
            heap_free(obj->buffer);
        }
        if (obj->release != NULL)
        {
            obj->release(obj->releaseArg);
        }
    }
    task_remove((struct ListNode *)obj, freeMem);
}

#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 160
#define FX8(n) ((n) << 8)
extern const u8 gHeapTagKindSpriteBuf[];

/*
 * Starts a screen wipe task of the given shape that runs for duration frames: opens the
 * window buffer, allocates the shape's vertex buffer (filling in the vertices that never move:
 * screen corners and edge midpoints) and draws the first frame. Kinds 0-1 are a 10-point
 * shape, 2-3 a diamond, 4-5 a rectangle, 6-7 and 8-9 4-point shapes, 10-15 shapes drawn
 * without vertices, and 16-17 a polygon from the callback in releaseArg (called with -1 for
 * its vertex count). If the window buffer can't be had, the task is released at once.
 */
struct ShapeTask *spawn_kind_sprite(struct ShapeTask *obj, u8 taskKind, u32 taskData, u8 kind, u16 duration, u32 releaseArg, u32 window, u32 windowArg, void (*release)(u32 arg))
{
    task_insert((struct ListNode *)obj, taskKind, (u8 *)taskData);
    obj->cls = (void *)gShapeTaskClass;
    if ((u8)start_window_buffer(window, windowArg) == 0)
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
    obj->duration = duration;
    obj->release = release;
    obj->releaseArg = releaseArg;
    switch (kind)
    {
    case 0:
    case 1:
        obj->vertexCount = 10;
        obj->buffer = heap_alloc_raw(1, 10 * sizeof(struct WipeVertex), gHeapTagKindSpriteBuf);
        obj->framesLeft = duration;
        iris_timer_step((struct SpriteObj *)obj);
        break;
    case 2:
    case 3:
        /* diamond: the edge midpoints, the others move */
        obj->vertexCount = 8;
        obj->buffer = heap_alloc_raw(1, 8 * sizeof(struct WipeVertex), gHeapTagKindSpriteBuf);
        obj->framesLeft = duration;
        WIPE_VERTS(obj)[1].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[1].y = 0;
        WIPE_VERTS(obj)[3].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[3].y = FX8(SCREEN_HEIGHT / 2);
        WIPE_VERTS(obj)[5].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[5].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[7].x = 0;
        WIPE_VERTS(obj)[7].y = FX8(SCREEN_HEIGHT / 2);
        iris_timer_step((struct SpriteObj *)obj);
        break;
    case 4:
    case 5:
        /* rectangle: the corners and one coordinate of each edge midpoint */
        obj->vertexCount = 8;
        obj->buffer = heap_alloc_raw(1, 8 * sizeof(struct WipeVertex), gHeapTagKindSpriteBuf);
        obj->framesLeft = duration;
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
        iris_timer_step((struct SpriteObj *)obj);
        break;
    case 6:
    case 7:
        /* three corners fixed, vertex 1 sweeps round */
        obj->vertexCount = 4;
        obj->buffer = heap_alloc_raw(1, 4 * sizeof(struct WipeVertex), gHeapTagKindSpriteBuf);
        obj->framesLeft = duration;
        WIPE_VERTS(obj)[0].x = 0;
        WIPE_VERTS(obj)[0].y = 0;
        WIPE_VERTS(obj)[2].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[2].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[3].x = 0;
        WIPE_VERTS(obj)[3].y = FX8(SCREEN_HEIGHT);
        iris_timer_step((struct SpriteObj *)obj);
        break;
    case 8:
    case 9:
        obj->vertexCount = 4;
        obj->buffer = heap_alloc_raw(1, 4 * sizeof(struct WipeVertex), gHeapTagKindSpriteBuf);
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
        obj->framesLeft = duration;
        iris_timer_step((struct SpriteObj *)obj);
        break;
    case 16:
    case 17:
        obj->vertexCount = ((u8 (*)(s32))obj->releaseArg)(-1);
        obj->buffer = heap_alloc_raw(1, obj->vertexCount << 3, gHeapTagKindSpriteBuf);
        obj->framesLeft = duration;
        ((u32 (*)(struct SpriteObj *))iris_timer_step)((struct SpriteObj *)obj);
        return obj;
    default:
        return obj;
    }
    return obj;
}

extern s16 gShapeTable[];
/* Corner (a, b) rotated by the 256-step angle ang, in 1/256 pixels. */
#define WIPE_ROT_X(a, b, ang) ((a) * (gCosineTable[(ang) & 0xFF] / 64) - (b) * (gSineTable[(ang) & 0xFF] / 64))
#define WIPE_ROT_Y(a, b, ang) ((b) * (gCosineTable[(ang) & 0xFF] / 64) + (a) * (gSineTable[(ang) & 0xFF] / 64))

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

/* Redraws the wipe shape for the frame, or releases the task when framesLeft runs out. */
void iris_timer_step(struct SpriteObj *self)
{
    struct ShapeTask *task = (struct ShapeTask *)self;
    s32 i;

    if (--task->framesLeft == -1)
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
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t << 6, task->duration);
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
        clip_edges_to_lines((struct EdgePoint *)WIPE_VERTS(task), task->vertexCount);
        break;
    }
    case 2:
    case 3:
    {
        s32 t;
        s32 x, y;
        struct WipeVertex *v;

        if (task->kind == 2)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * FX8(SCREEN_WIDTH / 2), task->duration);
        y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * FX8(SCREEN_HEIGHT / 2), task->duration);
        v = WIPE_VERTS(task);
        v[0].x = x;
        v[0].y = y;
        v[2].x = FX8(SCREEN_WIDTH) - x;
        v[2].y = y;
        v[4].x = FX8(SCREEN_WIDTH) - x;
        v[4].y = FX8(SCREEN_HEIGHT) - y;
        v[6].x = x;
        v[6].y = FX8(SCREEN_HEIGHT) - y;
        clip_edges_to_lines((struct EdgePoint *)v, task->vertexCount);
        break;
    }
    case 4:
    case 5:
    {
        s32 t;
        s32 x, y;
        struct WipeVertex *v;

        if (task->kind == 4)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * FX8(SCREEN_WIDTH / 2), task->duration);
        y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * FX8(SCREEN_HEIGHT / 2), task->duration);
        v = WIPE_VERTS(task);
        v[1].y = y;
        v[3].x = FX8(SCREEN_WIDTH) - x;
        v[5].y = FX8(SCREEN_HEIGHT) - y;
        v[7].x = x;
        clip_edges_to_lines((struct EdgePoint *)v, task->vertexCount);
        break;
    }
    case 6:
    case 7:
    {
        s32 t;
        u32 angle;
        struct WipeVertex *v;

        if (task->kind == 6)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        angle = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(t << 6, task->duration);
        v = WIPE_VERTS(task);
        v[1].x = gCosineTable[angle & 0xFF] / 64 * 0x122;
        v[1].y = gSineTable[angle & 0xFF] / 64 * 0x122;
        clip_edges_to_lines((struct EdgePoint *)v, task->vertexCount);
        break;
    }
    case 8:
    case 9:
    {
        s32 t;
        s32 a, b;

        if (task->kind == 9)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        /* t becomes the progress in 1/1024: it sizes the corners, and t / 8 is the angle */
        t = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t << 10, task->duration);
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
        clip_edges_to_lines((struct EdgePoint *)WIPE_VERTS(task), task->vertexCount);
        break;
    }
    case 10:
    case 11:
    {
        s32 t;
        s32 scale, radius;
        s32 size = 0x96;

        if (task->kind == 11)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(size * t, task->duration);
        radius = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(size * t, task->duration);
        fill_iris_spans(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, scale, radius);
        break;
    }
    case 12:
    case 13:
    {
        s32 t;
        s32 radius;

        if (task->kind == 13)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        radius = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * 0x96, task->duration);
        fill_iris_spans(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, 0x96, radius);
        break;
    }
    case 14:
    case 15:
    {
        s32 cx = SCREEN_WIDTH / 2;
        s32 cy = SCREEN_HEIGHT / 2;
        s32 size = 0x96;
        s16 *data = (s16 *)task->releaseArg;
        s32 t;
        s32 scale, radius;

        if (data != NULL)
        {
            cx = data[0];
            cy = data[1];
            size = data[2];
        }
        if (task->kind == 15)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * size, task->duration);
        radius = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * size, task->duration);
        fill_iris_spans(cx, cy, scale, radius);
        break;
    }
    case 16:
    case 17:
    {
        s32 t;
        s16 *pts;
        struct WipeVertex *v;

        if (task->kind == 16)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        pts = ((s16 *(*)(s32))task->releaseArg)(t);
        for (i = 0; i < task->vertexCount; i++)
        {
            v = &WIPE_VERTS(task)[i];
            v->x = *++pts << 8;
            v->y = *++pts << 8;
        }
        clip_edges_to_lines((struct EdgePoint *)WIPE_VERTS(task), task->vertexCount);
        break;
    }
    }
}

/* Releases a screen-wipe task: clears its class, frees its vertex buffer (unless it failed to
   allocate, -1) and calls its release callback, then removes it from the task list. */
void sprite_release(struct ShapeTask *task, u32 freeMem)
{
    task->cls = (void *)gShapeTaskClass;
    if (task->buffer != (void *)-1)
    {
        stop_dma_channel();
        if (task->buffer != NULL)
        {
            heap_free(task->buffer);
        }
        if (task->release != NULL)
        {
            task->release(task->releaseArg);
        }
    }
    task_remove((struct ListNode *)task, freeMem);
}
