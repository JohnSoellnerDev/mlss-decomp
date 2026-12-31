/* Screen wipes: a shape opens or closes over the whole screen (enum WipeKind). */

#include "global.h"
#include "effect/line_window.h"
#include "gfx/screen_wipe.h"
#include "struct/vec.h"
#include "struct/wipe_task.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

/* The point function of a wipe: for a frame the points, before the first of which one value is skipped, and
 * for -1 their number */
typedef s16 *WipePointsFn(s32 frame);

typedef u8 WipeCountFn(s32 frame);
extern s16 gWipeStarPoints[];

/* More than half of the screen's diagonal (144 pixels): an ellipse of this radius covers the screen. */
#define WIPE_FULL_RADIUS 150

/* More than the diagonal: the arm of the sweep always ends beyond the screen. */
#define WIPE_ARM_LENGTH 290

/* Starts a wipe that takes `duration` frames. shape is the struct WipeCircle or the point function of the
 * kinds that have one (the function returns the number of points for -1); window is the DMA channel and
 * windowArg the layers of line_window_start. If the windows are in use already the task ends at once. */
WipeTask::WipeTask(u8 prio, const char *tag, u8 kind, u16 duration, void *shape, u32 window, u32 windowArg,
                   void (*release)(void *shape))
    : Task(prio, tag)
{
    if (!line_window_start(window, windowArg))
    {
        points = (struct Vec2 *)-1;
        delete this;
        return;
    }

    points = NULL;
    this->kind = kind;
    time.duration = duration;
    this->release = release;
    this->shape = shape;

    switch (kind)
    {
    case WIPE_STAR_OPEN:
    case WIPE_STAR_CLOSE:
        vertexCount = 10;
        points = heap_alloc_block(1, 10 * sizeof(struct Vec2), "yWtn");
        time.left = duration;
        run();
        break;

    case WIPE_CROSS_OPEN:
    case WIPE_CROSS_CLOSE:
        vertexCount = 8;
        points = heap_alloc_block(1, 8 * sizeof(struct Vec2), "yWtn");
        time.left = duration;

        points[1].x = SCREEN_WIDTH / 2 * ONE_PIXEL;
        points[1].y = 0;
        points[3].x = SCREEN_WIDTH * ONE_PIXEL;
        points[3].y = SCREEN_HEIGHT / 2 * ONE_PIXEL;
        points[5].x = SCREEN_WIDTH / 2 * ONE_PIXEL;
        points[5].y = SCREEN_HEIGHT * ONE_PIXEL;
        points[7].x = 0;
        points[7].y = SCREEN_HEIGHT / 2 * ONE_PIXEL;

        run();
        break;

    case WIPE_DIAGONAL_OPEN:
    case WIPE_DIAGONAL_CLOSE:
        vertexCount = 8;
        points = heap_alloc_block(1, 8 * sizeof(struct Vec2), "yWtn");
        time.left = duration;

        points[0].x = 0;
        points[0].y = 0;
        points[1].x = SCREEN_WIDTH / 2 * ONE_PIXEL;
        points[2].x = SCREEN_WIDTH * ONE_PIXEL;
        points[2].y = 0;
        points[3].y = SCREEN_HEIGHT / 2 * ONE_PIXEL;
        points[4].x = SCREEN_WIDTH * ONE_PIXEL;
        points[4].y = SCREEN_HEIGHT * ONE_PIXEL;
        points[5].x = SCREEN_WIDTH / 2 * ONE_PIXEL;
        points[6].x = 0;
        points[6].y = SCREEN_HEIGHT * ONE_PIXEL;
        points[7].y = SCREEN_HEIGHT / 2 * ONE_PIXEL;

        run();
        break;

    case WIPE_SWEEP_OPEN:
    case WIPE_SWEEP_CLOSE:
        vertexCount = 4;
        points = heap_alloc_block(1, 4 * sizeof(struct Vec2), "yWtn");
        time.left = duration;

        points[0].x = 0;
        points[0].y = 0;
        points[2].x = SCREEN_WIDTH * ONE_PIXEL;
        points[2].y = SCREEN_HEIGHT * ONE_PIXEL;
        points[3].x = 0;
        points[3].y = SCREEN_HEIGHT * ONE_PIXEL;

        run();
        break;

    case WIPE_SPIN_OPEN:
    case WIPE_SPIN_CLOSE:
        vertexCount = 4;
        points = heap_alloc_block(1, 4 * sizeof(struct Vec2), "yWtn");

    case WIPE_ROUND_OPEN:
    case WIPE_ROUND_CLOSE:
    case WIPE_EYE_OPEN:
    case WIPE_EYE_CLOSE:
    case WIPE_CIRCLE_OPEN:
    case WIPE_CIRCLE_CLOSE:
        time.left = duration;
        run();
        break;

    case WIPE_FUNCTION_BACKWARDS:
    case WIPE_FUNCTION:
        vertexCount = ((WipeCountFn *)this->shape)(-1);
        points = heap_alloc_block(1, vertexCount * sizeof(struct Vec2), "yWtn");
        time.left = duration;
        run();
        break;
    }
}

/* Destructor of a wipe. */
WipeTask::~WipeTask()
{
    /* ~WipeTask() for the functions of this file */
    if (points != (struct Vec2 *)-1)
    {
        line_window_stop();
        if (points != NULL)
            heap_free(points);
        if (release != NULL)
            release(shape);
    }
}

/* Turns (x, y) around the origin by angle (256 = a full turn). */
static void rotate(s32 *x, s32 *y, u8 angle)
{
    if (angle != 0)
    {
        s32 oldX = *x;

        *x = (oldX * (gCosineTable[angle & 0xFF] / 64) - *y * (gSineTable[angle & 0xFF] / 64)) / 256;
        *y = (*y * (gCosineTable[angle & 0xFF] / 64) + oldX * (gSineTable[angle & 0xFF] / 64)) / 256;
    }
}

/* Draws the shape for the next frame. The task ends after the last one. */
void WipeTask::run()
{
    s32 i;

    if (--time.left == -1)
    {
        delete this;

        return;
    }

    switch (kind)
    {
    case WIPE_STAR_OPEN:
    case WIPE_STAR_CLOSE:
    {
        s32 frames;
        s32 scale;

        if (kind == WIPE_STAR_CLOSE)
            frames = time.left;
        else
            frames = time.duration - time.left;

        scale = DIV(frames << 6, time.duration);
        if (kind == WIPE_STAR_OPEN)
            frames = -frames;
        for (i = 0; i < vertexCount; i++)
        {
            s32 x, y;

            x = gWipeStarPoints[i * 2];
            y = gWipeStarPoints[i * 2 + 1];

            rotate(&x, &y, frames * 3);
            x *= scale;
            y *= scale;
            x += SCREEN_WIDTH / 2 * ONE_PIXEL;
            y += SCREEN_HEIGHT / 2 * ONE_PIXEL;
            points[i].x = x;
            points[i].y = y;
        }

        line_window_draw_polygon(points, vertexCount);
        break;
    }

    case WIPE_CROSS_OPEN:
    case WIPE_CROSS_CLOSE:
    {
        s32 frames;
        s32 x, y;
        struct Vec2 *verts;

        if (kind == WIPE_CROSS_OPEN)
            frames = time.left;
        else
            frames = time.duration - time.left;

        x = DIV(frames * (SCREEN_WIDTH / 2 * ONE_PIXEL), time.duration);
        y = DIV(frames * (SCREEN_HEIGHT / 2 * ONE_PIXEL), time.duration);

        verts = points;
        verts[0].x = x;
        verts[0].y = y;
        verts[2].x = SCREEN_WIDTH * ONE_PIXEL - x;
        verts[2].y = y;
        verts[4].x = SCREEN_WIDTH * ONE_PIXEL - x;
        verts[4].y = SCREEN_HEIGHT * ONE_PIXEL - y;
        verts[6].x = x;
        verts[6].y = SCREEN_HEIGHT * ONE_PIXEL - y;

        line_window_draw_polygon(verts, vertexCount);
        break;
    }

    case WIPE_DIAGONAL_OPEN:
    case WIPE_DIAGONAL_CLOSE:
    {
        s32 frames;
        s32 x, y;
        struct Vec2 *verts;

        if (kind == WIPE_DIAGONAL_OPEN)
            frames = time.left;
        else
            frames = time.duration - time.left;

        x = DIV(frames * (SCREEN_WIDTH / 2 * ONE_PIXEL), time.duration);
        y = DIV(frames * (SCREEN_HEIGHT / 2 * ONE_PIXEL), time.duration);

        verts = points;
        verts[1].y = y;
        verts[3].x = SCREEN_WIDTH * ONE_PIXEL - x;
        verts[5].y = SCREEN_HEIGHT * ONE_PIXEL - y;
        verts[7].x = x;

        line_window_draw_polygon(verts, vertexCount);
        break;
    }

    case WIPE_SWEEP_OPEN:
    case WIPE_SWEEP_CLOSE:
    {
        s32 frames;
        u32 angle;
        struct Vec2 *verts;

        if (kind == WIPE_SWEEP_OPEN)
            frames = time.left;
        else
            frames = time.duration - time.left;

        angle = DIV(frames << 6, time.duration);
        verts = points;
        verts[1].x = gCosineTable[angle & 0xFF] / 64 * WIPE_ARM_LENGTH;
        verts[1].y = gSineTable[angle & 0xFF] / 64 * WIPE_ARM_LENGTH;
        line_window_draw_polygon(verts, vertexCount);
        break;
    }

    case WIPE_SPIN_OPEN:
    case WIPE_SPIN_CLOSE:
    {
        s32 frames;
        s32 cornerX, cornerY;

        if (kind == WIPE_SPIN_CLOSE)
            frames = time.left;
        else
            frames = time.duration - time.left;

        /* frames becomes the progress in 1/1024: it sizes the corners, and frames / 8 is the angle */
        frames = DIV(frames << 10, time.duration);
        cornerX = frames * -(SCREEN_WIDTH / 2) / 1024;
        cornerY = frames * -(SCREEN_HEIGHT / 2) / 1024;

        if (kind == WIPE_SPIN_OPEN)
            frames = -frames;

        points[0].x = cornerX * (gCosineTable[(frames / 8) & 0xFF] / 64) -
                      cornerY * (gSineTable[(frames / 8) & 0xFF] / 64) + SCREEN_WIDTH / 2 * ONE_PIXEL;
        points[0].y = cornerY * (gCosineTable[(frames / 8) & 0xFF] / 64) +
                      cornerX * (gSineTable[(frames / 8) & 0xFF] / 64) + SCREEN_HEIGHT / 2 * ONE_PIXEL;
        cornerX = -cornerX;
        points[1].x = cornerX * (gCosineTable[(frames / 8) & 0xFF] / 64) -
                      cornerY * (gSineTable[(frames / 8) & 0xFF] / 64) + SCREEN_WIDTH / 2 * ONE_PIXEL;
        points[1].y = cornerY * (gCosineTable[(frames / 8) & 0xFF] / 64) +
                      cornerX * (gSineTable[(frames / 8) & 0xFF] / 64) + SCREEN_HEIGHT / 2 * ONE_PIXEL;
        cornerY = -cornerY;
        points[2].x = cornerX * (gCosineTable[(frames / 8) & 0xFF] / 64) -
                      cornerY * (gSineTable[(frames / 8) & 0xFF] / 64) + SCREEN_WIDTH / 2 * ONE_PIXEL;
        points[2].y = cornerY * (gCosineTable[(frames / 8) & 0xFF] / 64) +
                      cornerX * (gSineTable[(frames / 8) & 0xFF] / 64) + SCREEN_HEIGHT / 2 * ONE_PIXEL;
        cornerX = -cornerX;
        points[3].x = cornerX * (gCosineTable[(frames / 8) & 0xFF] / 64) -
                      cornerY * (gSineTable[(frames / 8) & 0xFF] / 64) + SCREEN_WIDTH / 2 * ONE_PIXEL;
        points[3].y = cornerY * (gCosineTable[(frames / 8) & 0xFF] / 64) +
                      cornerX * (gSineTable[(frames / 8) & 0xFF] / 64) + SCREEN_HEIGHT / 2 * ONE_PIXEL;
        line_window_draw_polygon(points, vertexCount);
        break;
    }

    case WIPE_ROUND_OPEN:
    case WIPE_ROUND_CLOSE:
    {
        s32 frames;
        s32 radiusX, radiusY;
        s32 size = WIPE_FULL_RADIUS;

        if (kind == WIPE_ROUND_CLOSE)
            frames = time.left;
        else
            frames = time.duration - time.left;

        radiusX = DIV(size * frames, time.duration);
        radiusY = DIV(size * frames, time.duration);
        line_window_draw_ellipse(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, radiusX, radiusY);
        break;
    }

    case WIPE_EYE_OPEN:
    case WIPE_EYE_CLOSE:
    {
        s32 frames;
        s32 radius;

        if (kind == WIPE_EYE_CLOSE)
            frames = time.left;
        else
            frames = time.duration - time.left;

        radius = DIV(frames * WIPE_FULL_RADIUS, time.duration);
        line_window_draw_ellipse(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, WIPE_FULL_RADIUS, radius);
        break;
    }

    case WIPE_CIRCLE_OPEN:
    case WIPE_CIRCLE_CLOSE:
    {
        s32 centerX = SCREEN_WIDTH / 2;
        s32 centerY = SCREEN_HEIGHT / 2;
        s32 size = WIPE_FULL_RADIUS;
        struct WipeCircle *circle = shape;
        s32 frames;
        s32 radiusX, radiusY;

        if (circle != NULL)
        {
            centerX = circle->x;
            centerY = circle->y;
            size = circle->radius;
        }

        if (kind == WIPE_CIRCLE_CLOSE)
            frames = time.left;
        else
            frames = time.duration - time.left;

        radiusX = DIV(frames * size, time.duration);
        radiusY = DIV(frames * size, time.duration);
        line_window_draw_ellipse(centerX, centerY, radiusX, radiusY);
        break;
    }

    case WIPE_FUNCTION_BACKWARDS:
    case WIPE_FUNCTION:
    {
        s32 frames;
        s16 *coords;
        struct Vec2 *verts;

        if (kind == WIPE_FUNCTION_BACKWARDS)
            frames = time.left;
        else
            frames = time.duration - time.left;

        coords = ((WipePointsFn *)shape)(frames);
        for (i = 0; i < vertexCount; i++)
        {
            verts = &points[i];
            verts->x = *++coords * ONE_PIXEL;
            verts->y = *++coords * ONE_PIXEL;
        }

        line_window_draw_polygon(points, vertexCount);
        break;
    }
    }
}
