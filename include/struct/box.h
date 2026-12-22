#ifndef GUARD_STRUCT_BOX_H
#define GUARD_STRUCT_BOX_H

#include "global.h"
#include "struct/map_units.h"

/* A box in pixels, as point_in_box, boxes_overlap and boxes_overlap_oriented take it: `s16 box[BOX_SIZE]`. For
 * point_in_box the edges are places on the map, for the other two how far the box reaches to each side. */
enum BoxEdge
{
    BOX_LEFT,
    BOX_RIGHT,
    BOX_BOTTOM,
    BOX_TOP,
    BOX_ABOVE, /* in height */
    BOX_BELOW,
    BOX_SIZE = 8, /* the last two are not used */

    /* the same edges of a box that turns with its object */
    BOX_AHEAD = BOX_BOTTOM,
    BOX_BEHIND = BOX_TOP
};

/* A height that no bro reaches: such a box has no upper or lower end. */
#define BOX_ANY_HEIGHT 0x7FFF

/* Turns a struct TileBox into pixels. Its edges go through the middle of the cells. */
#define TILE_BOX_TO_PIXELS(box, cells)                   \
    {                                                    \
        (box)[BOX_LEFT] = CELL_MIDDLE((cells).left);     \
        (box)[BOX_TOP] = CELL_MIDDLE((cells).top);       \
        (box)[BOX_RIGHT] = CELL_MIDDLE((cells).right);   \
        (box)[BOX_BOTTOM] = CELL_MIDDLE((cells).bottom); \
    }

/* The same with a pointer `edge` that steps through the edges left, top, right and bottom */
#define TILE_EDGES_TO_PIXELS(box, edge)             \
    {                                               \
        (box)[BOX_LEFT] = CELL_MIDDLE(*(edge));     \
        (edge)++;                                   \
        (box)[BOX_TOP] = CELL_MIDDLE(*(edge));      \
        (edge)++;                                   \
        (box)[BOX_RIGHT] = CELL_MIDDLE(*(edge));    \
        (box)[BOX_BOTTOM] = CELL_MIDDLE((edge)[1]); \
    }

/* Whether `other` touches a box that turns with `obj` */
#define TOUCHES_BOX(box, obj, other) \
    ((u8)boxes_overlap_oriented(box, obj, other, (box)[BOX_ABOVE], (box)[BOX_BELOW]))

/* Whether the place (x, y), in 24.8 pixels, is in the box */
#define IN_BOX(box, x, y)                                                                                  \
    ((x) >= PIXELS((box)[BOX_LEFT]) && (x) <= PIXELS((box)[BOX_RIGHT]) && (y) >= PIXELS((box)[BOX_TOP]) && \
     (y) <= PIXELS((box)[BOX_BOTTOM]))

#endif // GUARD_STRUCT_BOX_H
