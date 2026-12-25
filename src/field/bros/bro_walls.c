/* How the walls of the map stop a bro, push him around their corners and when he fits only as mini Mario. */

#include "global.h"
#include "field/bros/bro_walls.h"
#include "field/field_map_load.h"
#include "field/obj.h"
#include "field/room_sprites.h"
#include "field/tile_settle.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"

/* Per direction: the side that counts as blocked when only the back left, back right, front left or front
 * right corner is (enum BoxCorner) */
extern const u8 gTileFacingDirATable[];
extern const u8 gTileFacingDirBTable[];
extern const u8 gTileFacingDirCTable[];
extern const u8 gTileFacingDirDTable[];

/* The tile at (x, y); its heights go to floor, blockBottom and blockTop. */
#define HEIGHTS_AT(x, y, withSlopes) \
    TILE_QUERY(obj->map, x, y, &floor, &blockBottom, &blockTop, withSlopes, (bool)(obj->stoppedByTiles != 0))

#define PROBE_AT(x, y) \
    probeX = x;        \
    probeY = y;        \
    tile = HEIGHTS_AT(probeX, probeY, true)

/* No ceiling found yet */
#define NO_CEILING 0x00FFFFFF

/* The lowest bottom of a block above him, at an edge of the box that the tiles stop */
#define NOTE_CEILING_AT(x, y)                      \
    HEIGHTS_AT(x, y, false);                       \
    if (blockBottom >= 0 && ceiling > blockBottom) \
    ceiling = blockBottom

/* How high he is above what he stands on, `best`. A small step down keeps him on the ground. */
#define PUT_ABOVE(best, tileBelow)                                                              \
    aboveFloor = height - best;                                                                 \
                                                                                                \
    if (obj->followsFloor)                                                                      \
        maxStep = obj->moveSpeed + ONE_PIXEL;                                                   \
    else                                                                                        \
        maxStep = 0;                                                                            \
                                                                                                \
    if (cellStep == 0 && obj->zOffset <= 0 && aboveFloor <= maxStep &&                          \
        (obj->stoppedByTiles || (obj->prev.zOffset == 0 && (tileBelow->layers & obj->layers)))) \
    {                                                                                           \
        aboveFloor = 0;                                                                         \
    }                                                                                           \
                                                                                                \
    if (aboveFloor > 0 && obj->zOffset == 0 && -obj->speedZ >= aboveFloor && obj->followsFloor) \
        aboveFloor = 0;                                                                         \
    obj->zOffset = aboveFloor;                                                                  \
    obj->posZ = best

/* The corners of his box, from above */
enum BoxCorner
{
    CORNER_BACK_LEFT = 1,
    CORNER_BACK_RIGHT = 2,
    CORNER_FRONT_LEFT = 4,
    CORNER_FRONT_RIGHT = 8
};

/* Whether a corner at the height `z` is in the floor or the block of its tile. On the layers he walks on, he
 * may be a cell below it. If the ground is a slope towards the corner (`inwards`: to the side he would come
 * from), it only counts together with another one. `cutShape` is the slanted block whose slant this corner
 * touches. */
#define LOOK_AT_CORNER(cornerTile, corner, inwards, cutShape)                                        \
    if (obj->slopeDir == 0 && !(cornerTile->layers & obj->layers))                                   \
    {                                                                                                \
        if (FLOOR_SLOPES(cornerTile))                                                                \
            floor = (floor + ONE_CELL) & -ONE_CELL;                                                  \
        if (BLOCK_SLOPES(cornerTile))                                                                \
            blockTop = (blockTop + ONE_CELL) & -ONE_CELL;                                            \
    }                                                                                                \
                                                                                                     \
    if (z > 0 && z < floor)                                                                          \
    {                                                                                                \
        s32 stepUp = 0;                                                                              \
                                                                                                     \
        if (cornerTile->layers != 0)                                                                 \
        {                                                                                            \
            if (obj->layers & cornerTile->layers)                                                    \
                stepUp = ONE_CELL;                                                                   \
            else if (cornerTile->floorSlope == inwards || cornerTile->floorSlope == TILE_RISES_BACK) \
                onSlopes |= corner;                                                                  \
        }                                                                                            \
                                                                                                     \
        if (floor >= z + stepUp)                                                                     \
            corners |= corner;                                                                       \
    }                                                                                                \
    else if (z >= blockBottom && z < blockTop)                                                       \
    {                                                                                                \
        s32 stepUp = 0;                                                                              \
                                                                                                     \
        if (cornerTile->layers != 0)                                                                 \
        {                                                                                            \
            if (obj->layers & cornerTile->layers)                                                    \
                stepUp = ONE_CELL;                                                                   \
            else if (cornerTile->blockShape == inwards || cornerTile->blockShape == TILE_RISES_BACK) \
                onSlopes |= corner;                                                                  \
        }                                                                                            \
        else if (cornerTile->blockShape == cutShape)                                                 \
        {                                                                                            \
            slantedBlock = MAP_TILE_SHAPE_MASKED(cornerTile);                                        \
        }                                                                                            \
                                                                                                     \
        if (blockTop >= z + stepUp)                                                                  \
        {                                                                                            \
            corners |= corner;                                                                       \
            inBlocks |= corner;                                                                      \
        }                                                                                            \
    }

/* A corner is in a block of this shape */
#define CORNER_IN(corner, cornerTile, shape) ((inBlocks & corner) && cornerTile->blockShape == shape)

/* Puts a bro on the highest floor below his box and stops his jump there or at a ceiling, then pushes him out
 * of the tiles his corners are in. With cellStep he is put there even if he has not moved, with `force` also
 * in the air. */
void bro_settle_on_tiles(struct FieldObj *obj, u8 cellStep, u8 force)
{
    struct MapTile *floorTile;
    struct MapTile *topTile;
    s32 ceiling;
    s32 floorLimit;
    s32 topLimit;
    s32 floorX;
    s32 floorY;
    s32 topX;
    s32 topY;
    u8 floorProbe;
    u8 topProbe;
    s32 prevBottom;
    s32 prevTop;
    s32 bottom;
    s32 top;
    struct MapTile *backTile;
    struct MapTile *tile;
    s32 bestFloor;
    s32 bestTop;
    s32 probeX;
    s32 probeY;
    s32 seam;
    s32 height;
    s32 climb;
    s32 onBlock;
    s32 aboveFloor;
    s32 maxStep;
    s32 hitCeiling;

    if (cellStep != 0 || (obj->active && !obj->disabled))
    {
        if (cellStep == 0 && obj->airborne && !obj->climbsInAir)
        {
            s32 floor;
            s32 blockBottom;
            s32 blockTop;

            if (obj->posX != obj->prev.posX || obj->posY != obj->prev.posY || obj->posZ != obj->prev.posZ ||
                obj->zOffset != obj->prev.zOffset)
            {
                obj->tile = HEIGHTS_AT(obj->posX, obj->posY, false);
                HANG_OVER_TILE(obj);
            }
        }
        else
        {
            if (obj->posX != obj->prev.posX || obj->posY != obj->prev.posY || obj->posZ != obj->prev.posZ ||
                obj->zOffset != obj->prev.zOffset || cellStep != 0)
            {
                s32 floor;
                s32 blockBottom;
                s32 blockTop;

                topTile = NULL;
                ceiling = NO_CEILING;
                bestTop = 0;
                floorProbe = AT_MIDDLE;
                topProbe = AT_MIDDLE;
                prevBottom = obj->prev.posZ + obj->prev.zOffset;
                prevTop = prevBottom + obj->tileBoxHeight;
                bottom = OBJ_Z(obj);
                top = bottom + obj->tileBoxHeight;

                tile = HEIGHTS_AT(obj->posX, obj->posY, true);
                floorLimit = floor;
                if (FLOOR_SLOPES(tile))
                    floorLimit += ONE_CELL;

                if (obj->usesUpperFloor)
                {
                    topLimit = blockTop;

                    if (blockTop >= 0)
                    {
                        u32 shape = tile->blockShape;

                        if (shape >= TILE_RISES_RIGHT)
                        {
                            if (shape <= TILE_RISES_BACK)
                                topLimit += ONE_CELL;
                        }
                    }
                }
                else
                {
                    blockTop = NO_HEIGHT;
                    topLimit = NO_HEIGHT;
                }

                bestFloor = floor;
                floorX = obj->posX;
                floorY = obj->posY;
                floorTile = tile;

                if (bestTop < blockTop)
                {
                    bestTop = blockTop;
                    topX = floorX;
                    topY = floorY;
                    topTile = floorTile;
                }

                /* the left edge */
                PROBE_AT(floorX - TO_LEFT(obj), floorY);
                if (tile->floorSlope == TILE_RISES_LEFT)
                    floor -= TO_LEFT(obj);

                if (IS_BEST_FLOOR(0))
                {
                    TAKE_FLOOR(AT_LEFT);
                    if (FLOOR_SLOPES(tile))
                        floorLimit = bestFloor + ONE_CELL;
                }

                if (obj->usesUpperFloor)
                {
                    if (tile->blockShape == TILE_RISES_LEFT)
                        blockTop -= TO_LEFT(obj);

                    if (IS_BEST_TOP(0))
                    {
                        TAKE_TOP(AT_LEFT);
                        if (BLOCK_SLOPES(topTile))
                            topLimit = bestTop + ONE_CELL;
                    }

                    NOTE_CEILING_AT(obj->posX - (obj->tileBoxWidth >> 1), obj->posY);
                }

                /* the right edge */
                PROBE_AT(obj->posX + TO_RIGHT(obj), obj->posY);
                if (tile->floorSlope == TILE_RISES_RIGHT)
                    floor -= TO_RIGHT(obj);

                if (IS_BEST_FLOOR(0))
                {
                    TAKE_FLOOR(AT_RIGHT);
                    if (FLOOR_SLOPES(tile))
                        floorLimit = bestFloor + ONE_CELL;
                }

                if (obj->usesUpperFloor)
                {
                    if (tile->blockShape == TILE_RISES_RIGHT)
                        blockTop -= TO_RIGHT(obj);

                    if (IS_BEST_TOP(0))
                    {
                        TAKE_TOP(AT_RIGHT);
                        if (BLOCK_SLOPES(topTile))
                            topLimit = bestTop + ONE_CELL;
                    }

                    NOTE_CEILING_AT(obj->posX + ((obj->tileBoxWidth >> 1) - ONE_PIXEL), obj->posY);
                }

                backTile = field_map_tile_at(obj->map, TO_CELL(CELL_BORDER_BELOW(obj->posX)),
                                             TO_CELL(CELL_BORDER_BELOW(obj->posY - TO_BACK(obj))));

                /* the two back corners */
                {
                    s32 leftLayers = 0;
                    s32 rightLayers;

                    PROBE_AT(obj->posX - TO_LEFT(obj), obj->posY - TO_BACK(obj));
                    if (JOINS_LAYERS(tile))
                        leftLayers = tile->layers;

                    SLOPE_FROM_BACK_LEFT(floor, tile->floorSlope);

                    if (IS_BEST_FLOOR(0))
                    {
                        TAKE_FLOOR(AT_BACK_LEFT);
                    }

                    if (obj->usesUpperFloor)
                    {
                        SLOPE_FROM_BACK_LEFT(blockTop, tile->blockShape);

                        if (IS_BEST_TOP(0))
                        {
                            TAKE_TOP(AT_BACK_LEFT);
                        }

                        NOTE_CEILING_AT(obj->posX - (obj->tileBoxWidth >> 1),
                                        obj->posY - (obj->tileBoxDepth - ONE_PIXEL));
                    }

                    /* of two corners on the same layers the left one goes first, except on a slope to the
                     * left */
                    rightLayers = 0;
                    PROBE_AT(obj->posX + TO_RIGHT(obj), obj->posY - TO_BACK(obj));
                    if (JOINS_LAYERS(tile))
                        rightLayers = tile->layers;

                    seam = 0;
                    SLOPE_FROM_BACK_RIGHT_FLOOR();

                    if (IS_BEST_FLOOR(seam))
                    {
                        TAKE_FLOOR(AT_BACK_RIGHT);
                    }

                    if (obj->usesUpperFloor)
                    {
                        seam = 0;
                        SLOPE_FROM_BACK_RIGHT_TOP();

                        if (IS_BEST_TOP(seam))
                        {
                            TAKE_TOP(AT_BACK_RIGHT);
                        }

                        NOTE_CEILING_AT(obj->posX + ((obj->tileBoxWidth >> 1) - ONE_PIXEL),
                                        obj->posY - (obj->tileBoxDepth - ONE_PIXEL));
                    }
                }

                if (ceiling == NO_CEILING)
                    ceiling = 0;

                height = bottom;
                hitCeiling = false;

                if (height > prevBottom)
                {
                    /* he rises: a ceiling throws him back, a block he comes up through carries him */
                    if (obj->stoppedByTiles && ceiling > 0)
                    {
                        if (prevTop < ceiling + PIXELS(8) && top > ceiling)
                        {
                            height = ceiling - obj->tileBoxHeight;
                            hitCeiling = true;
                            if (obj->jumpFrame >= 0 && obj->speedZ > 0)
                                obj->speedZ = -obj->speedZ;
                        }
                        else if (prevTop >= bestTop && bottom < bestTop)
                        {
                            height = bestTop;
                        }
                    }
                }
                else if (height < prevBottom)
                {
                    /* he falls: he comes to rest on what is between his old and his new height */
                    if (bestTop > 0 && prevTop > bestTop && height < bestTop)
                        height = bestTop;
                    else if (bottom < bestFloor)
                        height = bestFloor;
                }

                CHOOSE_BLOCK_OR_FLOOR();

                if (onBlock)
                {
                    u32 shape = topTile->blockShape;

                    if (shape - TILE_RISES_RIGHT <= 2 && topTile->kind != TILE_KIND_SURF_SLOPE)
                    {
                        obj->slopeDir = SLOPE_DIR(shape);
                        FOLLOW_SLOPE(bestTop, topTile, topTile->blockShape, topProbe, blockTop, TOP_AT_SIDE);
                    }
                    else
                    {
                        obj->slopeDir = 0;
                    }

                    PUT_ABOVE(bestTop, topTile);
                    STAND_ON_TILE(obj, topTile, 1, topX, topY);
                }
                else
                {
                    u32 shape = floorTile->floorSlope;

                    if (shape - TILE_RISES_RIGHT <= 2 && floorTile->kind != TILE_KIND_SURF_SLOPE)
                    {
                        obj->slopeDir = SLOPE_DIR(shape);
                        FOLLOW_SLOPE(bestFloor, floorTile, floorTile->floorSlope, floorProbe, floor,
                                     FLOOR_AT_SIDE);
                    }
                    else
                    {
                        obj->slopeDir = 0;
                    }

                    PUT_ABOVE(bestFloor, floorTile);
                    if (bestFloor + aboveFloor < 0)
                    {
                        obj->zOffset = 0;
                        obj->posZ = 0;
                    }

                    STAND_ON_TILE(obj, floorTile, 0, floorX, floorY);
                }

                NOTE_TILE_CONTACT(obj, hitCeiling);
            }

            FALL_OFF_EDGE(obj, cellStep);
        }
    }

    /* flying into a tile or with `force`: he stands */
    if (cellStep == 0 && (obj->airborne || force) && !obj->climbsInAir && bro_hits_tile(obj))
    {
        obj->posZ += obj->zOffset;
        obj->zOffset = 0;
        obj->jumpFrame = -1;
    }

    if (force && obj->followsFloor && obj->zOffset > 0 && obj->jumpFrame >= 0)
    {
        obj->zOffset = 0;
        obj->jumpFrame = -1;
    }

    /* on his way down he does not end up with a corner in a tile */
    if (obj->stoppedByTiles)
    {
        if (obj->zOffset == 0 && obj->prev.zOffset == 0)
            return;

        if (OBJ_Z(obj) < obj->prev.posZ + obj->prev.zOffset)
        {
            u32 half = obj->tileBoxWidth >> 1;
            s32 left = obj->posX - half;
            s32 right = PIXELS_ROUNDED_UP(obj->posX + (half - ONE_PIXEL));
            s32 back = obj->posY - (obj->tileBoxDepth - ONE_PIXEL);
            s32 front = PIXELS_ROUNDED_UP(obj->posY);
            s32 z = OBJ_Z(obj);
            u16 inBlocks;
            u32 slantedBlock;
            u16 onSlopes;
            u8 corners;
            struct MapTile *backLeft;
            struct MapTile *backRight;
            struct MapTile *frontLeft;
            struct MapTile *frontRight;
            s32 x;
            s32 y;
            u8 blockedSides;
            s32 floor;
            s32 blockBottom;
            s32 blockTop;

            if (z < 0)
                z = 0;

            inBlocks = 0;
            slantedBlock = 0;
            onSlopes = 0;
            corners = 0;
            backLeft = HEIGHTS_AT(left, back, true);
            LOOK_AT_CORNER(backLeft, CORNER_BACK_LEFT, TILE_RISES_LEFT, BLOCK_BACK_LEFT);

            if (slantedBlock == 0)
            {
                backRight = HEIGHTS_AT(right, back, true);
                LOOK_AT_CORNER(backRight, CORNER_BACK_RIGHT, TILE_RISES_RIGHT, BLOCK_BACK_RIGHT);

                if (slantedBlock == 0)
                {
                    frontLeft = HEIGHTS_AT(left, front, true);
                    LOOK_AT_CORNER(frontLeft, CORNER_FRONT_LEFT, TILE_RISES_LEFT, BLOCK_FRONT_LEFT);

                    if (slantedBlock == 0)
                    {
                        frontRight = HEIGHTS_AT(right, front, true);
                        LOOK_AT_CORNER(frontRight, CORNER_FRONT_RIGHT, TILE_RISES_RIGHT, BLOCK_FRONT_RIGHT);
                    }
                }
            }

            if (corners != 0)
            {
                /* two corners of a side: that side is blocked; with only one it depends on the way he goes */
                blockedSides = 0;

                if ((corners & CORNER_BACK_LEFT) == CORNER_BACK_LEFT &&
                    (corners & CORNER_BACK_RIGHT) == CORNER_BACK_RIGHT)
                {
                    blockedSides = OBJ_SIDE_UP;
                }
                else if ((corners & CORNER_FRONT_LEFT) == CORNER_FRONT_LEFT &&
                         (corners & CORNER_FRONT_RIGHT) == CORNER_FRONT_RIGHT)
                {
                    blockedSides = OBJ_SIDE_DOWN;
                }

                if ((corners & CORNER_BACK_LEFT) == CORNER_BACK_LEFT &&
                    (corners & CORNER_FRONT_LEFT) == CORNER_FRONT_LEFT)
                {
                    blockedSides |= OBJ_SIDE_LEFT;
                }
                else if ((corners & CORNER_BACK_RIGHT) == CORNER_BACK_RIGHT &&
                         (corners & CORNER_FRONT_RIGHT) == CORNER_FRONT_RIGHT)
                {
                    blockedSides |= OBJ_SIDE_RIGHT;
                }

                if (blockedSides == 0)
                {
                    corners &= ~onSlopes;
                    if (corners & CORNER_BACK_LEFT)
                        blockedSides = gTileFacingDirATable[obj->heading >> 5];
                    if (corners & CORNER_BACK_RIGHT)
                        blockedSides = gTileFacingDirBTable[obj->heading >> 5];
                    if (corners & CORNER_FRONT_LEFT)
                        blockedSides = gTileFacingDirCTable[obj->heading >> 5];
                    if (corners & CORNER_FRONT_RIGHT)
                        blockedSides = gTileFacingDirDTable[obj->heading >> 5];
                }

                /* to the border of the cell, the middle of one that is half solid, or the slant */
                if (blockedSides & OBJ_SIDE_UP)
                {
                    y = (back + ONE_CELL) & -ONE_CELL;

                    if (CORNER_IN(CORNER_BACK_LEFT, backLeft, BLOCK_BACK_HALF) ||
                        CORNER_IN(CORNER_BACK_RIGHT, backRight, BLOCK_BACK_HALF))
                    {
                        y -= ONE_CELL / 2;
                    }
                    else if (CORNER_IN(CORNER_BACK_LEFT, backLeft, BLOCK_BACK_LEFT))
                    {
                        y -= CELL_REST(left);
                    }
                    else if (CORNER_IN(CORNER_BACK_RIGHT, backRight, BLOCK_BACK_RIGHT))
                    {
                        y -= ONE_CELL - CELL_REST(right);
                    }

                    obj->posY = y + (obj->tileBoxDepth - ONE_PIXEL);
                }
                else if (blockedSides & OBJ_SIDE_DOWN)
                {
                    y = front & -ONE_CELL;

                    if (CORNER_IN(CORNER_FRONT_LEFT, frontLeft, BLOCK_FRONT_HALF) ||
                        CORNER_IN(CORNER_FRONT_RIGHT, frontRight, BLOCK_FRONT_HALF))
                    {
                        y += ONE_CELL / 2;
                    }
                    else if (CORNER_IN(CORNER_FRONT_LEFT, frontLeft, BLOCK_FRONT_LEFT))
                    {
                        y += CELL_REST(left);
                    }
                    else if (CORNER_IN(CORNER_FRONT_RIGHT, frontRight, BLOCK_FRONT_RIGHT))
                    {
                        y += ONE_CELL - CELL_REST(right);
                    }

                    obj->posY = y - ONE_PIXEL;
                }

                if (blockedSides & OBJ_SIDE_LEFT)
                {
                    x = (left + ONE_CELL) & -ONE_CELL;

                    if (CORNER_IN(CORNER_BACK_LEFT, backLeft, BLOCK_LEFT_HALF) ||
                        CORNER_IN(CORNER_FRONT_LEFT, frontLeft, BLOCK_LEFT_HALF))
                    {
                        x -= ONE_CELL / 2;
                    }
                    else if (CORNER_IN(CORNER_BACK_LEFT, backLeft, BLOCK_BACK_LEFT))
                    {
                        x -= CELL_REST(back);
                    }
                    else if (CORNER_IN(CORNER_FRONT_LEFT, frontLeft, BLOCK_FRONT_LEFT))
                    {
                        x -= ONE_CELL - CELL_REST(front);
                    }

                    obj->posX = x + (obj->tileBoxWidth >> 1);
                }
                else if (blockedSides & OBJ_SIDE_RIGHT)
                {
                    x = right & -ONE_CELL;

                    if (CORNER_IN(CORNER_BACK_RIGHT, backRight, BLOCK_RIGHT_HALF) ||
                        CORNER_IN(CORNER_FRONT_RIGHT, frontRight, BLOCK_RIGHT_HALF))
                    {
                        x += ONE_CELL / 2;
                    }
                    else if (CORNER_IN(CORNER_BACK_RIGHT, backRight, BLOCK_BACK_RIGHT))
                    {
                        x += CELL_REST(back);
                    }
                    else if (CORNER_IN(CORNER_FRONT_RIGHT, frontRight, BLOCK_FRONT_RIGHT))
                    {
                        x += ONE_CELL - CELL_REST(front);
                    }

                    obj->posX = x - (obj->tileBoxWidth >> 1);
                }

                obj->tileSides |= corners;
            }
        }
    }
}

/* Is mini Mario in a passage only he fits through? */
bool bro_in_mini_passage(struct FieldObj *obj)
{
    if (obj->index != 0)
        return false;
    if (!obj->u.bro.mini)
        return false;
    if (field_map_tile_at(obj->map, TO_CELL(obj->prev.posX), TO_CELL(obj->prev.posY))->kind ==
        TILE_KIND_MINI_PASSAGE)
    {
        return true;
    }

    if ((field_map_tile_at(obj->map, TO_CELL(obj->prev.posX), TO_CELL(obj->prev.posY - obj->tileBoxDepth)))
            ->kind != TILE_KIND_MINI_PASSAGE)
    {
        return false;
    }

    return true;
}

/* The corner of the box at (x, y) is in the floor or in a block */
#define RETURN_IF_CORNER_HITS(x, y)                                          \
    TILE_QUERY(obj->map, x, y, &floor, &blockBottom, &blockTop, true, true); \
    if (bottom < floor)                                                      \
        return 1;                                                            \
    if (bottom < blockTop && top >= blockBottom)                             \
    return 1

/* Is one of the bro's four corners inside a tile? */
bool bro_hits_tile(struct FieldObj *obj)
{
    u32 width = obj->tileBoxWidth;
    s32 left = obj->posX - (width >> 1);
    s32 right = left + (width - ONE_PIXEL);
    s32 back = obj->posY - (obj->tileBoxDepth - ONE_PIXEL);
    s32 front = obj->posY;
    s32 bottom = OBJ_Z(obj);
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 top;

    if (bottom < 0)
        bottom = 0;
    top = obj->tileBoxHeight + bottom;

    RETURN_IF_CORNER_HITS(left, back);
    RETURN_IF_CORNER_HITS(right, back);
    RETURN_IF_CORNER_HITS(left, front);
    RETURN_IF_CORNER_HITS(right, front);

    return false;
}

#define TILE_STOPS_BRO                                                                \
    bottom < floor || (blockBottom >= 0 && top > blockBottom && bottom < blockTop) || \
        (obj->airborne && bottom > floor && bottom != blockTop)

/* The byte of a FieldObj that has tileSides in it. SIDES_IN: the same four bits by shifts */
union TileSidesByte
{
    u8 raw;

    struct
    {
        u8       : 3;
        u8 sides : 4;
        u8       : 1;
    } __attribute__((packed)) bits;
} __attribute__((packed));

#define SIDES_IN(byte) (((u32)(byte) << 25) >> 28)

/* The places along the side he walks against, from the left or from the back */
#define FIRST_PLACE   (1 << 0)
#define BEFORE_MIDDLE (1 << 1)
#define BEHIND_MIDDLE (1 << 2)
#define LAST_PLACE    (1 << 3)

/* A bro who walks straight against a corner that only stops one edge of him is moved a pixel or two around
 * it. Returns the direction of that, -1 if there is none. */
s32 bro_slip_around_corner(struct FieldObj *obj)
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    u8 stopped;
    s32 bottom;
    s32 top;
    s32 aheadX;
    s32 backY;
    s32 frontY;
    s32 aheadY;
    s32 posX;
    s32 rightX;

    union TileSidesByte hit;
    u8 side;
    s32 i;
    u8 sideCount;

    hit.raw = TILE_SIDES_BYTE(obj);
    if (hit.bits.sides == 0)
        return -1;
    if (obj->prev.objSides != 0)
        return -1;
    if (obj->speedX != 0 && obj->speedY != 0)
        return -1;

    /* only one side may be blocked */
    sideCount = 0;
    for (side = 1, i = 4; i != 0; side <<= 1, i--)
    {
        if ((SIDES_IN(hit.raw) & side) && ++sideCount == 2)
            break;
    }

    if (sideCount != 1)
        return -1;

    stopped = 0;
    bottom = OBJ_Z(obj);
    top = obj->tileBoxHeight + bottom;

    if (obj->speedX != 0)
    {
        s32 y;

        if (obj->u.bro.slideY != obj->posY)
            return -1;

        if (obj->speedX < 0)
        {
            aheadX = obj->u.bro.slideX - (obj->tileBoxWidth >> 1);
        }
        else
        {
            s32 x = obj->u.bro.slideX - ONE_PIXEL;

            aheadX = PIXELS_ROUNDED_UP(x + (obj->tileBoxWidth >> 1));
        }

        y = obj->u.bro.slideY;
        y += ONE_PIXEL;
        backY = y - obj->tileBoxDepth;
        frontY = PIXELS_ROUNDED_UP(y) - ONE_PIXEL;

        HEIGHTS_AT(aheadX, backY, true);
        if (TILE_STOPS_BRO)
            stopped = FIRST_PLACE;

        HEIGHTS_AT(aheadX, frontY, true);
        if (TILE_STOPS_BRO)
            stopped |= LAST_PLACE;

        if (stopped == FIRST_PLACE)
        {
            obj->posY = (obj->posY + ONE_PIXEL) & -ONE_PIXEL;
            return DIR8_DOWN;
        }

        if (stopped != LAST_PLACE)
            return -1;

        obj->posY = PIXELS_ROUNDED_UP(obj->posY) - ONE_PIXEL;
        return DIR8_UP;
    }

    if (obj->speedY == 0)
        return -1;
    if (obj->u.bro.slideX != obj->posX)
        return -1;

    if (obj->speedY > 0)
        aheadY = obj->posY + ONE_PIXEL;
    else
        aheadY = obj->posY - obj->tileBoxDepth;

    {
        u32 width = obj->tileBoxWidth;
        s32 x = obj->posX - (width >> 1);

        posX = obj->posX;
        rightX = PIXELS_ROUNDED_UP(x + width);

        HEIGHTS_AT(x, aheadY, true);
    }

    if (TILE_STOPS_BRO)
        stopped = FIRST_PLACE;

    HEIGHTS_AT(posX - ONE_PIXEL, aheadY, true);
    if (TILE_STOPS_BRO)
        stopped |= BEFORE_MIDDLE;

    HEIGHTS_AT(posX, aheadY, true);
    if (TILE_STOPS_BRO)
        stopped |= BEHIND_MIDDLE;

    HEIGHTS_AT(rightX, aheadY, true);
    if (TILE_STOPS_BRO)
        stopped |= LAST_PLACE;

    if (stopped == FIRST_PLACE)
    {
        obj->posX = (obj->posX + PIXELS(2)) & -PIXELS(2);
        return DIR8_RIGHT;
    }

    if (stopped != LAST_PLACE)
        return -1;

    obj->posX = (obj->posX - ONE_PIXEL) & -PIXELS(2);
    return DIR8_LEFT;
}
