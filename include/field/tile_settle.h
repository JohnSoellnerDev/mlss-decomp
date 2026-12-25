#ifndef GUARD_FIELD_TILE_SETTLE_H
#define GUARD_FIELD_TILE_SETTLE_H

#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"

/* What obj_settle_on_tiles and bro_settle_on_tiles have in common. Both look for the highest floor and the
 * highest top of a block below the object: under its middle, its left and right edge and the two back corners
 * of its floor box. They collect them in bestFloor and bestTop, with the place (floorX, floorY and topX,
 * topY), the tile (floorTile and topTile) and which of the five it was (floorProbe and topProbe). The file
 * defines HEIGHTS_AT(x, y, withSlopes): the tile there, its heights go to floor, blockBottom and blockTop. */
enum FloorProbe
{
    AT_MIDDLE,
    AT_LEFT,
    AT_RIGHT,
    AT_BACK_LEFT,
    AT_BACK_RIGHT
};

/* From the middle of the front edge, where the object's position is, to the edges of its floor box */
#define TO_LEFT(obj)  ((obj)->floorBoxWidth >> 1)
#define TO_RIGHT(obj) (((obj)->floorBoxWidth >> 1) - ONE_PIXEL)
#define TO_BACK(obj)  ((obj)->floorBoxDepth - ONE_PIXEL)

#define FLOOR_SLOPES(tile)     ((tile)->floorSlope >= (u32)TILE_RISES_RIGHT)
#define SLOPES_SIDEWAYS(shape) ((shape) == TILE_RISES_RIGHT || (shape) == TILE_RISES_LEFT)

#define CELL_BORDER_BELOW(height) ((height) & -ONE_CELL)

#define TO_NEXT_CELL_BORDER(height) \
    height += ONE_CELL - 1;         \
    height &= -ONE_CELL

/* In the air the object only remembers the tile below it and counts its height from there. */
#define HANG_OVER_TILE(obj)                                  \
    {                                                        \
        s32 overBlock = false;                               \
                                                             \
        if (blockTop != NO_HEIGHT && OBJ_Z(obj) >= blockTop) \
            overBlock = true;                                \
        obj->onUpperFloor = overBlock;                       \
        obj->cellX = obj->posX;                              \
        obj->cellY = obj->posY;                              \
                                                             \
        if (obj->onUpperFloor)                               \
        {                                                    \
            obj->zOffset = OBJ_Z(obj) - blockTop;            \
            obj->posZ = blockTop;                            \
        }                                                    \
        else                                                 \
        {                                                    \
            obj->zOffset = OBJ_Z(obj) - floor;               \
            obj->posZ = floor;                               \
        }                                                    \
                                                             \
        obj->layers = 0;                                     \
    }

/* Whether the floor or the block at a probe is higher than what was found so far. Where the slope under the
 * middle goes on to the edge, only what is higher than its upper end counts (floorLimit, topLimit). */
#define IS_BEST_FLOOR(seam) (floorLimit < floor && topLimit <= floor && bestFloor < floor + (seam))
#define IS_BEST_TOP(seam)   (floorLimit < blockTop && topLimit < blockTop && bestTop < blockTop + (seam))

#define TAKE_FLOOR(probe) \
    bestFloor = floor;    \
    floorX = probeX;      \
    floorY = probeY;      \
    floorTile = tile;     \
    floorProbe = probe

#define TAKE_TOP(probe) \
    bestTop = blockTop; \
    topX = probeX;      \
    topY = probeY;      \
    topTile = tile;     \
    topProbe = probe

/* The layers of a tile that joins others: not those of a hidden one that the hammer passes */
#define JOINS_LAYERS(tile)                                                                                   \
    ((tile)->layers != 0 && ((tile)->floorSlope != TILE_SECRET || (tile)->kind != TILE_KIND_HAMMER_PASSES || \
                             (tile)->blockShape != TILE_SECRET))

/* At the back left corner: the height that the slope has at the middle of the back edge */
#define SLOPE_FROM_BACK_LEFT(height, shape)                                                       \
    if (shape == TILE_RISES_LEFT)                                                                 \
    {                                                                                             \
        height -= TO_LEFT(obj);                                                                   \
    }                                                                                             \
    else if (shape == TILE_RISES_RIGHT)                                                           \
    {                                                                                             \
        height += TO_LEFT(obj);                                                                   \
        if (backTile->floorSlope != TILE_RISES_RIGHT && backTile->blockShape != TILE_RISES_RIGHT) \
            height &= -ONE_CELL;                                                                  \
    }                                                                                             \
    else if (shape == TILE_RISES_BACK)                                                            \
    {                                                                                             \
        height -= TO_BACK(obj);                                                                   \
    }

/* The same at the back right corner. `seam` is how much more or less than the left corner this one needs to
 * count if both are on the same layers. */
#define SLOPE_FROM_BACK_RIGHT_FLOOR()             \
    if (tile->floorSlope == TILE_RISES_RIGHT)     \
    {                                             \
        floor -= TO_RIGHT(obj);                   \
    }                                             \
    else if (tile->floorSlope == TILE_RISES_LEFT) \
    {                                             \
        floor += TO_RIGHT(obj);                   \
        if (leftLayers & rightLayers)             \
            seam = ONE_CELL;                      \
    }                                             \
    else if (tile->floorSlope == TILE_RISES_BACK) \
    {                                             \
        floor -= TO_BACK(obj);                    \
    }                                             \
    else if (leftLayers & rightLayers)            \
    {                                             \
        seam = -ONE_CELL;                         \
    }

#define SLOPE_FROM_BACK_RIGHT_TOP()                                             \
    if (tile->blockShape == TILE_RISES_RIGHT)                                   \
    {                                                                           \
        blockTop -= TO_RIGHT(obj);                                              \
    }                                                                           \
    else if (tile->blockShape == TILE_RISES_LEFT)                               \
    {                                                                           \
        s32 toRight = TO_RIGHT(obj);                                            \
                                                                                \
        if ((blockTop & 0xFFF) != 0 && ONE_CELL - (blockTop & 0xFFF) > toRight) \
        {                                                                       \
            blockTop += toRight;                                                \
            if (leftLayers & rightLayers)                                       \
                seam = ONE_CELL;                                                \
        }                                                                       \
    }                                                                           \
    else if (tile->blockShape == TILE_RISES_BACK)                               \
    {                                                                           \
        blockTop -= TO_BACK(obj);                                               \
    }                                                                           \
    else if (leftLayers & rightLayers)                                          \
    {                                                                           \
        seam = -ONE_CELL;                                                       \
    }

/* Whether the object stands on the block or on the floor. It climbs a block on its own layers by one step. */
#define CHOOSE_BLOCK_OR_FLOOR()             \
    climb = 0;                              \
    if (topTile->layers & obj->layers)      \
        climb = obj->moveSpeed;             \
                                            \
    onBlock = false;                        \
                                            \
    if (bestTop > 0)                        \
    {                                       \
        if (bestFloor >= bestTop)           \
        {                                   \
            if (bestFloor > height)         \
                onBlock = true;             \
        }                                   \
        else if (bestTop <= height + climb) \
        {                                   \
            onBlock = true;                 \
        }                                   \
    }

/* FieldObj.slopeDir from the shape of a slope */
#define SLOPE_DIR(shape) ((shape) - (TILE_RISES_RIGHT - SLOPE_RISES_RIGHT))

/* The object stands on a slope that one of its edges has found: `best` becomes the height of the slope below
 * its middle. If the slope ends before, that is the border of a cell. AT_SIDE does it for a slope to the
 * back. */
#define FOLLOW_SLOPE(best, slopeTile, shape, probe, heightThere, AT_SIDE)     \
    switch (probe)                                                            \
    {                                                                         \
    case AT_LEFT:                                                             \
        if (SLOPES_SIDEWAYS(shape))                                           \
        {                                                                     \
            TO_NEXT_CELL_BORDER(best);                                        \
        }                                                                     \
        else if (shape == TILE_RISES_BACK)                                    \
        {                                                                     \
            HEIGHTS_AT(obj->posX - TO_LEFT(obj), obj->posY, probe);           \
            best = heightThere;                                               \
        }                                                                     \
        break;                                                                \
                                                                              \
    case AT_RIGHT:                                                            \
        if (SLOPES_SIDEWAYS(shape))                                           \
        {                                                                     \
            TO_NEXT_CELL_BORDER(best);                                        \
        }                                                                     \
        else if (shape == TILE_RISES_BACK)                                    \
        {                                                                     \
            HEIGHTS_AT(obj->posX + TO_RIGHT(obj), obj->posY, true);           \
            best = heightThere;                                               \
        }                                                                     \
        break;                                                                \
                                                                              \
    case AT_BACK_LEFT:                                                        \
        if (SLOPES_SIDEWAYS(shape))                                           \
            FOLLOW_SLOPE_ALONG_BACK(best, slopeTile, shape, TILE_RISES_LEFT)  \
        else if (shape == TILE_RISES_BACK)                                    \
            AT_SIDE(best, slopeTile, obj->posX - TO_LEFT(obj))                \
        break;                                                                \
                                                                              \
    case AT_BACK_RIGHT:                                                       \
        if (SLOPES_SIDEWAYS(shape))                                           \
            FOLLOW_SLOPE_ALONG_BACK(best, slopeTile, shape, TILE_RISES_RIGHT) \
        else if (shape == TILE_RISES_BACK)                                    \
            AT_SIDE(best, slopeTile, obj->posX + TO_RIGHT(obj))               \
        break;                                                                \
    }

/* The floor or the block of a tile that belongs to the slope, whichever is at its height */
#define TAKE_HEIGHT_NEAR(best)                               \
    if (floor >= best - ONE_CELL && floor < best + ONE_CELL) \
        best = floor;                                        \
    else                                                     \
        best = blockTop

#define FOLLOW_SLOPE_ALONG_BACK(best, slopeTile, shape, upwards)      \
    {                                                                 \
        tile = HEIGHTS_AT(obj->posX, obj->posY - TO_BACK(obj), true); \
        if (slopeTile->layers & tile->layers)                         \
        {                                                             \
            TAKE_HEIGHT_NEAR(best);                                   \
        }                                                             \
        else                                                          \
        {                                                             \
            if (shape == upwards)                                     \
                best += ONE_CELL - 1;                                 \
            best &= -ONE_CELL;                                        \
        }                                                             \
    }

#define TOP_AT_SIDE(best, slopeTile, x)        \
    {                                          \
        tile = HEIGHTS_AT(x, obj->posY, true); \
        if (slopeTile->layers & tile->layers)  \
        {                                      \
            TAKE_HEIGHT_NEAR(best);            \
        }                                      \
        else                                   \
        {                                      \
            best &= -ONE_CELL;                 \
        }                                      \
    }

#define FLOOR_AT_SIDE(best, slopeTile, x) \
    {                                     \
        HEIGHTS_AT(x, obj->posY, true);   \
        best = floor;                     \
    }

/* Remembers the tile the object is on and, if it stands there, the layers of a slope or stairs. */
#define STAND_ON_TILE(obj, tileBelow, onBlock, x, y)                                    \
    obj->onUpperFloor = onBlock;                                                        \
    obj->cellX = x;                                                                     \
    obj->cellY = y;                                                                     \
    obj->tile = tileBelow;                                                              \
                                                                                        \
    if (((obj->airborne ^ 1) | obj->climbsInAir) == 0 || tileBelow->layers == 0 ||      \
        tileBelow->floorSlope == TILE_SECRET || tileBelow->blockShape == TILE_SECRET || \
        tileBelow->kind == TILE_KIND_HAMMER_PASSES)                                     \
    {                                                                                   \
        obj->layers = 0;                                                                \
    }                                                                                   \
    else                                                                                \
    {                                                                                   \
        obj->layers = tileBelow->layers;                                                \
    }

/* What the object touches; a jump that goes on counts its height from the new floor. */
#define NOTE_TILE_CONTACT(obj, hitCeiling)                  \
    if (obj->jumpFrame >= 0)                                \
        obj->jumpStartOffset += obj->prev.posZ - obj->posZ; \
    if (hitCeiling)                                         \
        obj->tileContact = TILE_ABOVE;                      \
    else if (obj->zOffset == 0)                             \
    obj->tileContact = TILE_BELOW

/* The floor went down under the object: down a slope or stairs it walks on, else it falls. */
#define FALL_OFF_EDGE(obj, cellStep)                                                              \
    if (obj->zOffset > 0 && obj->jumpFrame == -1 && obj->followsFloor && obj->standingOn == -1 && \
        cellStep == 0)                                                                            \
    {                                                                                             \
        if (obj->zOffset <= obj->moveSpeed && obj->layers != 0u)                                  \
            obj->zOffset = 0;                                                                     \
        else                                                                                      \
            obj_jump_at_speed(obj, 0, -1, obj->moveSpeed);                                        \
    }

#endif /* GUARD_FIELD_TILE_SETTLE_H */
