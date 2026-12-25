/* Puts an object onto the floor below it, and says where the ceiling is too low for a bro. */

#include "global.h"
#include "field/field_map_load.h"
#include "field/obj.h"
#include "field/obj_floor.h"
#include "field/obj_state.h"
#include "field/room_sprites.h"
#include "field/tile_settle.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/sprite.h"

#define BLINK_END (-1) /* the time that ends the sequence */

extern s16 gTableLedge[];

/* The tile at (x, y); its heights go to floor, blockBottom and blockTop. */
#define HEIGHTS_AT(x, y, withSlopes)                                              \
    map_tile_heights(obj->map, x, y, &floor, &blockBottom, &blockTop, withSlopes, \
                     (bool)(obj->stoppedByTiles != 0))

/* In the air an object does not count the slopes. */
#define PROBE_AT(x, y) \
    probeX = x;        \
    probeY = y;        \
    tile = HEIGHTS_AT(probeX, probeY, (bool)(!obj->airborne || obj->climbsInAir))

/* How high the object is above what it stands on, `best`. A small step down keeps it on the ground. */
#define PUT_ABOVE(best, tileBelow)                                                              \
    aboveFloor = height - best;                                                                 \
    if (cellStep == 0 && obj->zOffset == 0 && aboveFloor <= obj->moveSpeed + ONE_PIXEL &&       \
        (obj->stoppedByTiles || (obj->prev.zOffset == 0 && (tileBelow->layers & obj->layers)))) \
    {                                                                                           \
        aboveFloor = 0;                                                                         \
    }                                                                                           \
    obj->zOffset = aboveFloor;                                                                  \
    obj->posZ = best

/* Puts the object on the highest floor below its box and stops its jump there. With cellStep it does so even
 * if the object has not moved. */
void obj_settle_on_tiles(struct FieldObj *obj, u8 cellStep)
{
    struct MapTile *topTile;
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
    struct MapTile *backTile;
    struct MapTile *tile;
    struct MapTile *floorTile;
    s32 bestFloor;
    s32 bestTop;
    s32 probeX;
    s32 probeY;
    s32 seam;
    s32 height;
    s32 climb;
    s32 onBlock;
    s32 aboveFloor;

    if (cellStep == 0)
    {
        if (!obj->active || obj->disabled)
            return;
        if (obj->airborne && !obj->climbsInAir)
        {
            bool withSlopes = false;
            s32 floor;
            s32 blockBottom;
            s32 blockTop;

            if (obj->posX != obj->prev.posX || obj->posY != obj->prev.posY || obj->posZ != obj->prev.posZ ||
                obj->zOffset != obj->prev.zOffset)
            {
                obj->tile = HEIGHTS_AT(obj->posX, obj->posY, withSlopes);
                HANG_OVER_TILE(obj);
            }

            return;
        }
    }

    if (obj->posX != obj->prev.posX || obj->posY != obj->prev.posY || obj->posZ != obj->prev.posZ ||
        obj->zOffset != obj->prev.zOffset || cellStep != 0)
    {
        s32 hitCeiling = false;
        s32 floor;
        s32 blockBottom;
        s32 blockTop;

        topTile = NULL;
        bestTop = 0;
        floorProbe = AT_MIDDLE;
        topProbe = AT_MIDDLE;
        prevBottom = obj->prev.posZ + obj->prev.zOffset;
        prevTop = prevBottom + obj->tileBoxHeight;
        bottom = OBJ_Z(obj);

        tile = HEIGHTS_AT(obj->posX, obj->posY, (bool)(!obj->airborne || obj->climbsInAir));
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
                if (BLOCK_SLOPES(tile))
                    topLimit = bestTop + ONE_CELL;
            }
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
                if (BLOCK_SLOPES(tile))
                    topLimit = bestTop + ONE_CELL;
            }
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
            }

            /* the back right corner; of two corners on the same layers the left one goes first, except on a
             * slope to the left */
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
            }
        }

        /* an object that falls comes to rest on what is between its old and its new height */
        height = bottom;
        if (height < prevBottom)
        {
            if (bestTop > 0 && prevTop > bestTop && height < bestTop)
                height = bestTop;
            else if (bottom < bestFloor)
                height = bestFloor;
        }

        CHOOSE_BLOCK_OR_FLOOR();

        if (onBlock)
        {
            u32 shape = topTile->blockShape;

            if (shape >= TILE_RISES_RIGHT && shape <= TILE_RISES_BACK)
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

            if (shape >= TILE_RISES_RIGHT && shape <= TILE_RISES_BACK)
            {
                obj->slopeDir = SLOPE_DIR(shape);
                FOLLOW_SLOPE(bestFloor, floorTile, floorTile->floorSlope, floorProbe, floor, FLOOR_AT_SIDE);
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

/* The heights of the tile at (x, y) for the object: its floor, and the bottom and top of the block above it,
 * -1 without one. Returns the tile. */
struct MapTile *obj_tile_heights(struct FieldObj *obj, s32 x, s32 y, s32 *floor, s32 *blockBottom,
                                 s32 *blockTop)
{
    struct MapTile *tile = field_map_tile_at(obj->map, x, y);
    s32 top;

    if (tile->kind != TILE_KIND_NONE)
    {
        s32 z = TILE_HEIGHT(tile, floor);

        *floor = z;

        if (obj->usesUpperFloor && (tile->top != 0 || (tile_open_top(tile) & obj->blockedByOpenTop)))
        {
            z += TILE_HEIGHT(tile, height);
            *blockBottom = z;

            if (!(tile_open_top(tile) & obj->blockedByOpenTop))
                top = z + TILE_HEIGHT(tile, top);
            else
                top = ENDLESS_HEIGHT;

            *blockTop = top;
        }
        else
        {
            *blockTop = NO_HEIGHT;
            *blockBottom = NO_HEIGHT;
        }
    }
    else
    {
        *floor = ENDLESS_HEIGHT;
        *blockTop = NO_HEIGHT;
        *blockBottom = NO_HEIGHT;
    }

    return tile;
}

/* Is the buried bro in a passage too low to come out of the ground? */
bool bro_in_low_passage(struct FieldObj *bro)
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    u32 i;

    for (i = 0; i < 10; i++)
    {
        struct MapTile *tile =
            map_tile_heights(bro->map, bro->posX + gTableLedge[i * 2], bro->posY + gTableLedge[i * 2 + 1],
                             &floor, &blockBottom, &blockTop, false, (bool)(bro->stoppedByTiles != 0));

        if ((tile->kind == TILE_KIND_LEDGE || tile->kind == TILE_KIND_LEDGE_SHOTS_PASS) &&
            blockTop > bro->posZ && blockBottom <= bro->posZ + bro->tileBoxHeight)
        {
            return true;
        }
    }

    return false;
}

/* One frame of blinking: blinkPtr points to pairs of times, hidden and shown. */
void obj_step_blink(struct FieldObj *obj)
{
    if (obj->blinkMode)
    {
        if (--obj->blinkTimer == 0)
        {
            if (obj->visible)
            {
                u8 *times;
                u8 *next;

                obj_set_visible(obj, 0);
                times = obj->blinkPtr;

                if (obj->blinkMode == BLINK_SLOWER)
                    next = times - 2;
                else
                    next = times + 2;

                obj->blinkPtr = next;
                obj->blinkTimer = *next;
            }
            else
            {
                obj_set_visible(obj, 1);
                obj->blinkTimer = obj->blinkPtr[1];
            }
        }

        if (obj->blinkTimer == BLINK_END)
        {
            obj_set_visible(obj, obj->blinkMode == BLINK_SLOWER);
            obj->blinkMode = BLINK_OFF;
            obj->sprite->flags.mode = obj->blinkEnd;
        }
    }
}
