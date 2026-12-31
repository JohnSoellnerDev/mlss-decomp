#ifndef GUARD_FIELD_TILE_SETTLE_H
#define GUARD_FIELD_TILE_SETTLE_H

#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"

/* What FieldObj::settle_on_tiles and Bro::land_on_tiles have in common. Both look for the highest floor and the
 * highest top of a block below the object: under its middle, its left and right edge and the two back corners
 * of its floor box. They collect them in bestFloor and bestTop, with the place (floorX, floorY and topX,
 * topY), the tile (floorTile and topTile) and which of the five it was (floorProbe and topProbe). */
enum FloorProbe
{
    AT_MIDDLE,
    AT_LEFT,
    AT_RIGHT,
    AT_BACK_LEFT,
    AT_BACK_RIGHT
};

#endif /* GUARD_FIELD_TILE_SETTLE_H */
