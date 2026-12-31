#ifndef GUARD_FIELD_TILE_STOP_H
#define GUARD_FIELD_TILE_STOP_H

#include "struct/field_obj.h"
#include "struct/map_units.h"

/* What FieldObj::stop_at_tiles and WaterShot::stop_at_tiles have in common. Both have the edges of the box
 * in left, right, back and front, those of the last frame in prevLeft, prevRight, prevBack and prevFront,
 * the edges of the solid part of a cell in blockLeft, blockRight, blockBack and blockFront, and collect in
 * stopX, stopY and `stopped` where the object stops. */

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

#endif /* GUARD_FIELD_TILE_STOP_H */
