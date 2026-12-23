#ifndef GUARD_FIELD_TILE_STOP_H
#define GUARD_FIELD_TILE_STOP_H

#include "struct/field_obj.h"
#include "struct/map_units.h"

/* What obj_stop_at_tiles and shot_stop_at_tiles have in common. Both have the edges of the box in left,
 * right, back and front, those of the last frame in oldLeft, oldRight, oldBack and oldFront, the edges of the
 * solid part of a cell in x0, x1, y0 and y1, and collect in stopX, stopY and `stopped` where the object
 * stops. The file defines NOTE_STOP(side), what it keeps of a stop, and SLIDE_POS(pos), how it rounds a
 * position on a slant. */

/* What they look at next: the cells along one edge of the object's box or the one at a corner */
enum TileStep
{
    STEPS_END = -1,
    STEP_BACK,
    STEP_FRONT,
    STEP_LEFT,
    STEP_RIGHT,
    STEP_BACK_LEFT,
    STEP_BACK_RIGHT,
    STEP_FRONT_LEFT,
    STEP_FRONT_RIGHT,
};

/* The axes on which a tile has stopped the object */
#define STOPPED_X (1 << 0)
#define STOPPED_Y (1 << 1)

/* The object was or is between two x or y. */
#define CROSSES_X(x0, x1) ((x0 < oldRight && x1 > left) || (x1 > oldLeft && x0 < right))
#define CROSSES_Y(y0, y1) ((y0 < oldFront && y1 > back) || (y1 > oldBack && y0 < front))

/* Where the object has to be so that an edge of its box is at x or y */
#define X_FOR_LEFT(x) ((x) + (obj->tileBoxWidth >> 1))
#define X_FOR_RIGHT(x) ((x) - (obj->tileBoxWidth >> 1))
#define Y_FOR_BACK(y) ((y) + (obj->tileBoxDepth - ONE_PIXEL))
#define Y_FOR_FRONT(y) ((y) - ONE_PIXEL)

#define STOP_AT(axis, side) \
    stopped |= axis;        \
    NOTE_STOP(side)

#define STOP_BACK_AT(y)                  \
    {                                    \
        stopY = Y_FOR_BACK(y);           \
        STOP_AT(STOPPED_Y, OBJ_SIDE_UP); \
    }
#define STOP_FRONT_AT(y)                   \
    {                                      \
        stopY = Y_FOR_FRONT(y);            \
        STOP_AT(STOPPED_Y, OBJ_SIDE_DOWN); \
    }
#define STOP_LEFT_AT(x)                    \
    {                                      \
        stopX = X_FOR_LEFT(x);             \
        STOP_AT(STOPPED_X, OBJ_SIDE_LEFT); \
    }
#define STOP_RIGHT_AT(x)                    \
    {                                       \
        stopX = X_FOR_RIGHT(x);             \
        STOP_AT(STOPPED_X, OBJ_SIDE_RIGHT); \
    }

/* A corner of the object's box is in the solid half of a cell that is cut slantwise: it goes to the slant,
 * half of the way in x and half in y. SLIDE_BACK_AT_LEFT: the object moves to the back, its left corner is in
 * the block. */
#define SLIDE(x, y, side)            \
    stopX = SLIDE_POS(x);            \
    stopY = SLIDE_POS(y);            \
    stopped = STOPPED_X | STOPPED_Y; \
    NOTE_STOP(side)

#define SLIDE_BACK_AT_LEFT()                                                                         \
    if (y1 - back - (left - x0) > 0)                                                                 \
    {                                                                                                \
        s32 inX = left - x0;                                                                         \
        s32 y0 = y1 - ONE_CELL;                                                                      \
        s32 inY = back - y0;                                                                         \
                                                                                                     \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + x0 + (obj->tileBoxWidth >> 1),                      \
              inY + (ONE_CELL - inY - inX) / 2 + y0 + (obj->tileBoxDepth - ONE_PIXEL), OBJ_SIDE_UP); \
    }
#define SLIDE_BACK_AT_RIGHT()                                                             \
    if (y1 - back - (x1 - right) > 0)                                                     \
    {                                                                                     \
        s32 y0 = y1 - ONE_CELL;                                                           \
        s32 inX = right - x0;                                                             \
        s32 inY = back - y0;                                                              \
                                                                                          \
        SLIDE(inY + (inX - inY) / 2 + x0 - (obj->tileBoxWidth >> 1),                      \
              inX + (inY - inX) / 2 + y0 + (obj->tileBoxDepth - ONE_PIXEL), OBJ_SIDE_UP); \
    }
#define SLIDE_FRONT_AT_LEFT()                                                                                \
    if ((front - y0) - (left - x0) > 0)                                                                      \
    {                                                                                                        \
        s32 inY = front - y0;                                                                                \
        s32 inX = left - x0;                                                                                 \
                                                                                                             \
        SLIDE(inY + (inX - inY) / 2 + x0 + (obj->tileBoxWidth >> 1), inX + (inY - inX) / 2 + y0 - ONE_PIXEL, \
              OBJ_SIDE_DOWN);                                                                                \
    }
#define SLIDE_FRONT_AT_RIGHT()                                                   \
    if ((front - y0) - (x1 - right) > 0)                                         \
    {                                                                            \
        s32 inY = front - y0;                                                    \
        s32 inX = right - x0;                                                    \
                                                                                 \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + x0 - (obj->tileBoxWidth >> 1),  \
              inY + (ONE_CELL - inY - inX) / 2 + y0 - ONE_PIXEL, OBJ_SIDE_DOWN); \
    }
#define SLIDE_LEFT_AT_BACK()                                                                           \
    if ((x1 - left) - (back - y0) > 0)                                                                 \
    {                                                                                                  \
        s32 inY = back - y0;                                                                           \
        s32 x0 = x1 - ONE_CELL;                                                                        \
        s32 inX = left - x0;                                                                           \
                                                                                                       \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + (obj->tileBoxWidth >> 1) + x0,                        \
              inY + (ONE_CELL - inY - inX) / 2 + (obj->tileBoxDepth - ONE_PIXEL) + y0, OBJ_SIDE_LEFT); \
    }
#define SLIDE_LEFT_AT_FRONT()                                                                                \
    if ((x1 - left) - (y1 - front) > 0)                                                                      \
    {                                                                                                        \
        s32 x0 = x1 - ONE_CELL;                                                                              \
        s32 inX = left - x0;                                                                                 \
        s32 inY = front - y0;                                                                                \
                                                                                                             \
        SLIDE(inY + (inX - inY) / 2 + x0 + (obj->tileBoxWidth >> 1), inX + (inY - inX) / 2 + y0 - ONE_PIXEL, \
              OBJ_SIDE_LEFT);                                                                                \
    }
#define SLIDE_RIGHT_AT_BACK()                                                                \
    if ((right - x0) - (back - y0) > 0)                                                      \
    {                                                                                        \
        s32 inX = right - x0;                                                                \
        s32 inY = back - y0;                                                                 \
                                                                                             \
        SLIDE(inY + (inX - inY) / 2 + x0 - (obj->tileBoxWidth >> 1),                         \
              inX + (inY - inX) / 2 + y0 + (obj->tileBoxDepth - ONE_PIXEL), OBJ_SIDE_RIGHT); \
    }
#define SLIDE_RIGHT_AT_FRONT()                                                    \
    if ((right - x0) - (y1 - front) > 0)                                          \
    {                                                                             \
        s32 inX = right - x0;                                                     \
        s32 inY = front - y0;                                                     \
                                                                                  \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + x0 - (obj->tileBoxWidth >> 1),   \
              inY + (ONE_CELL - inY - inX) / 2 + y0 - ONE_PIXEL, OBJ_SIDE_RIGHT); \
    }

#endif /* GUARD_FIELD_TILE_STOP_H */
