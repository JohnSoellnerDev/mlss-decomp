#ifndef GUARD_FIELD_TILE_STOP_H
#define GUARD_FIELD_TILE_STOP_H

#include "struct/field_obj.h"
#include "struct/map_units.h"

/* What obj_stop_at_tiles and shot_stop_at_tiles have in common. Both have the edges of the box in left,
 * right, back and front, those of the last frame in prevLeft, prevRight, prevBack and prevFront, the edges of
 * the solid part of a cell in blockLeft, blockRight, blockBack and blockFront, and collect in stopX, stopY
 * and `stopped` where the object stops. The file defines NOTE_STOP(side), what it keeps of a stop, and
 * SLIDE_POS(pos), how it rounds a position on a slant. */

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
#define CROSSES_X(from, to) ((from < prevRight && to > left) || (to > prevLeft && from < right))
#define CROSSES_Y(from, to) ((from < prevFront && to > back) || (to > prevBack && from < front))

/* Where the object has to be so that an edge of its box is at x or y */
#define X_FOR_LEFT(x)  ((x) + (obj->tileBoxWidth >> 1))
#define X_FOR_RIGHT(x) ((x) - (obj->tileBoxWidth >> 1))
#define Y_FOR_BACK(y)  ((y) + (obj->tileBoxDepth - ONE_PIXEL))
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

#define SLIDE_BACK_AT_LEFT()                                                                                \
    if (blockFront - back - (left - blockLeft) > 0)                                                         \
    {                                                                                                       \
        s32 inX = left - blockLeft;                                                                         \
        s32 blockBack = blockFront - ONE_CELL;                                                              \
        s32 inY = back - blockBack;                                                                         \
                                                                                                            \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + blockLeft + (obj->tileBoxWidth >> 1),                      \
              inY + (ONE_CELL - inY - inX) / 2 + blockBack + (obj->tileBoxDepth - ONE_PIXEL), OBJ_SIDE_UP); \
    }

#define SLIDE_BACK_AT_RIGHT()                                                                    \
    if (blockFront - back - (blockRight - right) > 0)                                            \
    {                                                                                            \
        s32 blockBack = blockFront - ONE_CELL;                                                   \
        s32 inX = right - blockLeft;                                                             \
        s32 inY = back - blockBack;                                                              \
                                                                                                 \
        SLIDE(inY + (inX - inY) / 2 + blockLeft - (obj->tileBoxWidth >> 1),                      \
              inX + (inY - inX) / 2 + blockBack + (obj->tileBoxDepth - ONE_PIXEL), OBJ_SIDE_UP); \
    }

#define SLIDE_FRONT_AT_LEFT()                                                \
    if ((front - blockBack) - (left - blockLeft) > 0)                        \
    {                                                                        \
        s32 inY = front - blockBack;                                         \
        s32 inX = left - blockLeft;                                          \
                                                                             \
        SLIDE(inY + (inX - inY) / 2 + blockLeft + (obj->tileBoxWidth >> 1),  \
              inX + (inY - inX) / 2 + blockBack - ONE_PIXEL, OBJ_SIDE_DOWN); \
    }

#define SLIDE_FRONT_AT_RIGHT()                                                          \
    if ((front - blockBack) - (blockRight - right) > 0)                                 \
    {                                                                                   \
        s32 inY = front - blockBack;                                                    \
        s32 inX = right - blockLeft;                                                    \
                                                                                        \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + blockLeft - (obj->tileBoxWidth >> 1),  \
              inY + (ONE_CELL - inY - inX) / 2 + blockBack - ONE_PIXEL, OBJ_SIDE_DOWN); \
    }

#define SLIDE_LEFT_AT_BACK()                                                                  \
    if ((blockRight - left) - (back - blockBack) > 0)                                         \
    {                                                                                         \
        s32 inY = back - blockBack;                                                           \
        s32 blockLeft = blockRight - ONE_CELL;                                                \
        s32 inX = left - blockLeft;                                                           \
                                                                                              \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + (obj->tileBoxWidth >> 1) + blockLeft,        \
              inY + (ONE_CELL - inY - inX) / 2 + (obj->tileBoxDepth - ONE_PIXEL) + blockBack, \
              OBJ_SIDE_LEFT);                                                                 \
    }

#define SLIDE_LEFT_AT_FRONT()                                                \
    if ((blockRight - left) - (blockFront - front) > 0)                      \
    {                                                                        \
        s32 blockLeft = blockRight - ONE_CELL;                               \
        s32 inX = left - blockLeft;                                          \
        s32 inY = front - blockBack;                                         \
                                                                             \
        SLIDE(inY + (inX - inY) / 2 + blockLeft + (obj->tileBoxWidth >> 1),  \
              inX + (inY - inX) / 2 + blockBack - ONE_PIXEL, OBJ_SIDE_LEFT); \
    }

#define SLIDE_RIGHT_AT_BACK()                                                                       \
    if ((right - blockLeft) - (back - blockBack) > 0)                                               \
    {                                                                                               \
        s32 inX = right - blockLeft;                                                                \
        s32 inY = back - blockBack;                                                                 \
                                                                                                    \
        SLIDE(inY + (inX - inY) / 2 + blockLeft - (obj->tileBoxWidth >> 1),                         \
              inX + (inY - inX) / 2 + blockBack + (obj->tileBoxDepth - ONE_PIXEL), OBJ_SIDE_RIGHT); \
    }

#define SLIDE_RIGHT_AT_FRONT()                                                           \
    if ((right - blockLeft) - (blockFront - front) > 0)                                  \
    {                                                                                    \
        s32 inX = right - blockLeft;                                                     \
        s32 inY = front - blockBack;                                                     \
                                                                                         \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + blockLeft - (obj->tileBoxWidth >> 1),   \
              inY + (ONE_CELL - inY - inX) / 2 + blockBack - ONE_PIXEL, OBJ_SIDE_RIGHT); \
    }

#endif /* GUARD_FIELD_TILE_STOP_H */
