/* Tile collision for objects: stepping toward the target height against the map, corner checks
 * and snapping to tile edges. */

#include "global.h"
#include "struct/field_obj.h"
#include "field/map_loader.h"
#include "field/obj_motion.h"
#include "field/obj_tile_collide.h"
#include "struct/stack_arg.h"
#include "struct/map_tile.h"

struct MapTile;

struct FieldMap;

struct MapTile *tile_query(struct FieldMap *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC,
                           SlotFlagArg adjust, ByteArg flag);
/* Per facing: the direction to push the box out to when only corner 1, 2, 4 or 8 is blocked. */
extern const u8 gTileFacingDirATable[];
extern const u8 gTileFacingDirBTable[];
extern const u8 gTileFacingDirCTable[];
extern const u8 gTileFacingDirDTable[];

/*
 * Moves obj from its position toward its target height against the map: probes the cells under
 * the corners of its box for the floor (outA) and the top (outC) heights, picks the height it
 * stands on, works out its new posZ/posZB and the cell it stands on, and bounces it off a
 * ceiling (outB) when it rises into one. With stoppedByTiles it also pushes the box out of the
 * cells its corners ended up in. cellStep != 0 skips the first checks; force runs the corner
 * check obj_tile_corners_check even without airborne.
 */
void obj_step_tile_collide(struct FieldObj *obj, u8 cellStep, u8 force)
{
    s32 surf;
    s32 lo;
    s32 hi;
    s32 outA;
    s32 outB;
    s32 outC;
    s32 cA;
    s32 cB;
    s32 cC;
    struct MapTile *bestATile;
    struct MapTile *bestTile;
    s32 bestB;
    s32 candA;
    s32 candB;
    s32 bestAX;
    s32 bestAY;
    s32 bestCX;
    s32 bestCY;
    u8 kindA;
    u8 kindC;
    s32 topTgt;
    s32 topTgtExt;
    s32 topCur;
    s32 topCurExt;
    struct MapTile *cell;
    s32 curX;
    s32 goalX;
    s32 z;
    s32 tz;
    s32 tzb;
    struct MapTile *tile;
    s32 bestA;
    s32 bestC;
    s32 probeX;
    s32 probeY;
    s32 adj;
    s32 topLim;
    s32 topExt;
    s32 edgeOk;
    s32 zb;
    s32 lim;
    s32 found;

    struct
    {
        u8 raw;
    } __attribute__((packed)) flags;

    if (cellStep != 0 || (obj->active && !obj->disabled))
    {
        if (cellStep == 0 && obj->airborne && !obj->climbsInAir)
        {
            s32 x;
            s32 y;
            s32 tx;
            s32 on;
            s32 zOffset;

            tx = obj->prev.posX;
            x = obj->posX;
            y = obj->posY;
            if (x != tx || y != obj->prev.posY || obj->posZ != obj->prev.posZ ||
                (zOffset = obj->zOffset) != (tzb = obj->prev.zOffset))
            {
                obj->tile =
                    tile_query(obj->map, x, y, &surf, &lo, &hi, (u8)0, (u8)(obj->stoppedByTiles != 0));
                on = 0;
                if (hi != -1 && obj->posZ + obj->zOffset >= hi)
                    on = 1;
                obj->onUpperFloor = on;
                obj->cellX = obj->posX;
                obj->cellY = obj->posY;
                if (obj->onUpperFloor)
                {
                    obj->zOffset = obj->posZ + obj->zOffset - hi;
                    obj->posZ = hi;
                }
                else
                {
                    obj->zOffset = obj->posZ + obj->zOffset - surf;
                    obj->posZ = surf;
                }
                obj->layers = 0;
            }
        }
        else
        {
            curX = obj->posX;
            goalX = obj->prev.posX;
            z = obj->posZ;
            tz = obj->prev.posZ;
            tzb = obj->prev.zOffset;
            if (curX != goalX || obj->posY != obj->prev.posY || z != tz || obj->zOffset != tzb ||
                cellStep != 0)
            {
                bestTile = NULL;
                bestB = 0x00FFFFFF;
                bestC = 0;
                kindA = 0;
                kindC = 0;
                topTgt = tz + tzb;
                topTgtExt = topTgt + obj->tileBoxHeight;
                topCur = z + obj->zOffset;
                topCurExt = topCur + obj->tileBoxHeight;
                /* probe 0: the object's position */
                tile = tile_query(obj->map, obj->posX, obj->posY, &outA, &outB, &outC, (u8)1,
                                  (u8)(obj->stoppedByTiles != 0));
                candA = outA;
                if (tile->floorSlope > 3u)
                    candA += 0x1000;
                if (obj->usesUpperFloor)
                {
                    candB = outC;
                    if (outC >= 0)
                    {
                        u32 kind = tile->blockShape;

                        if (kind > 3)
                        {
                            if (kind <= 6)
                                candB += 0x1000;
                        }
                    }
                }
                else
                {
                    outC = -1;
                    candB = -1;
                }
                bestA = outA;
                bestAX = obj->posX;
                bestAY = obj->posY;
                bestATile = tile;
                if (bestC < outC)
                {
                    bestC = outC;
                    bestCX = bestAX;
                    bestCY = bestAY;
                    bestTile = bestATile;
                }
                /* probe 1: left edge */
                probeX = bestAX - (obj->floorBoxWidth >> 1);
                probeY = bestAY;
                tile = tile_query(obj->map, probeX, probeY, &outA, &outB, &outC, (u8)1,
                                  (u8)(obj->stoppedByTiles != 0));
                if (tile->floorSlope == 5)
                    outA -= obj->floorBoxWidth >> 1;
                if (candA < outA && candB <= outA && bestA < outA)
                {
                    bestA = outA;
                    bestAX = probeX;
                    bestAY = probeY;
                    bestATile = tile;
                    kindA = 1;
                    if (tile->floorSlope > 3u)
                        candA = bestA + 0x1000;
                }
                if (obj->usesUpperFloor)
                {
                    if (tile->blockShape == 5)
                        outC -= obj->floorBoxWidth >> 1;
                    if (candA < outC && candB < outC && bestC < outC)
                    {
                        bestC = outC;
                        bestCX = probeX;
                        bestCY = probeY;
                        bestTile = tile;
                        kindC = 1;
                        if ((u32)(bestTile->blockShape - 4) <= 2)
                            candB = bestC + 0x1000;
                    }
                    tile_query(obj->map, obj->posX - (obj->tileBoxWidth >> 1), obj->posY, &outA, &outB, &outC,
                               (u8)0, (u8)(obj->stoppedByTiles != 0));
                    if (outB >= 0 && bestB > outB)
                        bestB = outB;
                }
                /* probe 2: right edge */
                probeX = obj->posX + ((obj->floorBoxWidth >> 1) - 0x100);
                probeY = obj->posY;
                tile = tile_query(obj->map, probeX, probeY, &outA, &outB, &outC, (u8)1,
                                  (u8)(obj->stoppedByTiles != 0));
                if (tile->floorSlope == 4)
                    outA = outA - ((obj->floorBoxWidth >> 1) - 0x100);
                if (candA < outA && candB <= outA && bestA < outA)
                {
                    bestA = outA;
                    bestAX = probeX;
                    bestAY = probeY;
                    bestATile = tile;
                    kindA = 2;
                    if (tile->floorSlope > 3u)
                        candA = bestA + 0x1000;
                }
                if (obj->usesUpperFloor)
                {
                    if (tile->blockShape == 4)
                        outC = outC - ((obj->floorBoxWidth >> 1) - 0x100);
                    if (candA < outC && candB < outC && bestC < outC)
                    {
                        bestC = outC;
                        bestCX = probeX;
                        bestCY = probeY;
                        bestTile = tile;
                        kindC = 2;
                        if ((u32)(bestTile->blockShape - 4) <= 2)
                            candB = bestC + 0x1000;
                    }
                    tile_query(obj->map, obj->posX + ((obj->tileBoxWidth >> 1) - 0x100), obj->posY, &outA,
                               &outB, &outC, (u8)0, (u8)(obj->stoppedByTiles != 0));
                    if (outB >= 0 && bestB > outB)
                        bestB = outB;
                }
                /* the cell at the back edge */
                cell = tile_ptr_at(obj->map, (obj->posX & ~0xFFF) / 0x1000,
                                   ((obj->posY - (obj->floorBoxDepth - 0x100)) & ~0xFFF) / 0x1000);

                {
                    s32 modeA;
                    s32 modeB;
                    /* probe 3: back left corner */
                    modeA = 0;
                    probeX = obj->posX - (obj->floorBoxWidth >> 1);
                    probeY = obj->posY - (obj->floorBoxDepth - 0x100);
                    tile = tile_query(obj->map, probeX, probeY, &outA, &outB, &outC, (u8)1,
                                      (u8)(obj->stoppedByTiles != 0));
                    if (tile->layers != 0 &&
                        (tile->floorSlope != 3 || tile->kind != 8 || tile->blockShape != 3))
                        modeA = tile->layers;
                    if (tile->floorSlope == 5)
                        outA -= obj->floorBoxWidth >> 1;
                    else if (tile->floorSlope == 4)
                    {
                        outA += obj->floorBoxWidth >> 1;
                        if (cell->floorSlope != 4 && cell->blockShape != 4)
                            outA &= 0xFFFFF000;
                    }
                    else if (tile->floorSlope == 6)
                        outA = outA - (obj->floorBoxDepth - 0x100);
                    if (candA < outA && candB <= outA && bestA < outA)
                    {
                        bestA = outA;
                        bestAX = probeX;
                        bestAY = probeY;
                        bestATile = tile;
                        kindA = 3;
                    }
                    if (obj->usesUpperFloor)
                    {
                        if (tile->blockShape == 5)
                            outC -= obj->floorBoxWidth >> 1;
                        else if (tile->blockShape == 4)
                        {
                            outC += obj->floorBoxWidth >> 1;
                            if (cell->floorSlope != 4 && cell->blockShape != 4)
                                outC &= 0xFFFFF000;
                        }
                        else if (tile->blockShape == 6)
                            outC = outC - (obj->floorBoxDepth - 0x100);
                        if (candA < outC && candB < outC && bestC < outC)
                        {
                            bestC = outC;
                            bestCX = probeX;
                            bestCY = probeY;
                            bestTile = tile;
                            kindC = 3;
                        }
                        tile_query(obj->map, obj->posX - (obj->tileBoxWidth >> 1),
                                   obj->posY - (obj->tileBoxDepth - 0x100), &outA, &outB, &outC, (u8)0,
                                   (u8)(obj->stoppedByTiles != 0));
                        if (outB >= 0 && bestB > outB)
                            bestB = outB;
                    }
                    /* probe 4: back right corner */
                    modeB = 0;
                    probeX = obj->posX + ((obj->floorBoxWidth >> 1) - 0x100);
                    probeY = obj->posY - (obj->floorBoxDepth - 0x100);
                    tile = tile_query(obj->map, probeX, probeY, &outA, &outB, &outC, (u8)1,
                                      (u8)(obj->stoppedByTiles != 0));
                    if (tile->layers != 0 &&
                        (tile->floorSlope != 3 || tile->kind != 8 || tile->blockShape != 3))
                        modeB = tile->layers;
                    adj = 0;
                    if (tile->floorSlope == 4)
                        outA = outA - ((obj->floorBoxWidth >> 1) - 0x100);
                    else if (tile->floorSlope == 5)
                    {
                        outA = outA + ((obj->floorBoxWidth >> 1) - 0x100);
                        if (modeA & modeB)
                            adj = 0x1000;
                    }
                    else if (tile->floorSlope == 6)
                        outA = outA - (obj->floorBoxDepth - 0x100);
                    else if (modeA & modeB)
                        adj = -0x1000;
                    if (candA < outA && candB <= outA && bestA < outA + adj)
                    {
                        bestA = outA;
                        bestAX = probeX;
                        bestAY = probeY;
                        bestATile = tile;
                        kindA = 4;
                    }
                    if (obj->usesUpperFloor)
                    {
                        adj = 0;
                        if (tile->blockShape == 4)
                            outC = outC - ((obj->floorBoxWidth >> 1) - 0x100);
                        else if (tile->blockShape == 5)
                        {
                            s32 half = (obj->floorBoxWidth >> 1) - 0x100;

                            if ((outC & 0xFFF) != 0 && 0x1000 - (outC & 0xFFF) > half)
                            {
                                outC += half;
                                if (modeA & modeB)
                                    adj = 0x1000;
                            }
                        }
                        else if (tile->blockShape == 6)
                            outC = outC - (obj->floorBoxDepth - 0x100);
                        else if (modeA & modeB)
                            adj = -0x1000;
                        if (candA < outC && candB < outC && bestC < outC + adj)
                        {
                            bestC = outC;
                            bestCX = probeX;
                            bestCY = probeY;
                            bestTile = tile;
                            kindC = 4;
                        }
                        tile_query(obj->map, obj->posX + ((obj->tileBoxWidth >> 1) - 0x100),
                                   obj->posY - (obj->tileBoxDepth - 0x100), &outA, &outB, &outC, (u8)0,
                                   (u8)(obj->stoppedByTiles != 0));
                        if (outB >= 0 && bestB > outB)
                            bestB = outB;
                    }
                }

                if (bestB == 0x00FFFFFF)
                    bestB = 0;
                /* upper limit for the new height; bounce off a ceiling when rising into one */
                topLim = topCur;
                found = 0;
                if (topLim > topTgt)
                {
                    if (obj->stoppedByTiles && bestB > 0)
                    {
                        if (topTgtExt < bestB + 0x800 && topCurExt > bestB)
                        {
                            topLim = bestB - obj->tileBoxHeight;
                            found = 1;
                            if (obj->jumpFrame >= 0 && obj->speedZ > 0)
                                obj->speedZ = -obj->speedZ;
                        }
                        else if (topTgtExt >= bestC && topCur < bestC)
                            topLim = bestC;
                    }
                }
                else if (topLim < topTgt)
                {
                    if (bestC > 0 && topTgtExt > bestC && topLim < bestC)
                        topLim = bestC;
                    else if (topCur < bestA)
                        topLim = bestA;
                }
                topExt = 0;
                if (bestTile->layers & obj->layers)
                    topExt = obj->moveSpeed;

                edgeOk = 0;
                if (bestC > 0)
                {
                    if (bestA >= bestC)
                    {
                        if (bestA > topLim)
                            edgeOk = 1;
                    }
                    else if (bestC <= topLim + topExt)
                        edgeOk = 1;
                }

                if (edgeOk)
                {
                    /* stand on the top height */
                    u32 kind = bestTile->blockShape;

                    if (kind - 4 <= 2 && bestTile->kind != 2)
                    {
                        obj->slopeDir = kind - 3;
                        switch (kindC)
                        {
                        case 1:
                            if (bestTile->blockShape == 4 || bestTile->blockShape == 5)
                            {
                                bestC += 0xFFF;
                                bestC &= 0xFFFFF000;
                            }
                            else if (bestTile->blockShape == 6)
                            {
                                tile_query(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY, &outA,
                                           &outB, &outC, kindC, (u8)(obj->stoppedByTiles != 0));
                                bestC = outC;
                            }
                            break;
                        case 2:
                            if (bestTile->blockShape == 4 || bestTile->blockShape == 5)
                            {
                                bestC += 0xFFF;
                                bestC &= 0xFFFFF000;
                            }
                            else if (bestTile->blockShape == 6)
                            {
                                tile_query(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100),
                                           obj->posY, &outA, &outB, &outC, (u8)1,
                                           (u8)(obj->stoppedByTiles != 0));
                                bestC = outC;
                            }
                            break;
                        case 3:
                            if (bestTile->blockShape == 4 || bestTile->blockShape == 5)
                            {
                                tile =
                                    tile_query(obj->map, obj->posX, obj->posY - (obj->floorBoxDepth - 0x100),
                                               &outA, &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                                if (bestTile->layers & tile->layers)
                                {
                                    if (outA >= bestC - 0x1000 && outA < bestC + 0x1000)
                                        bestC = outA;
                                    else
                                        bestC = outC;
                                }
                                else
                                {
                                    if (bestTile->blockShape == 5)
                                        bestC += 0xFFF;
                                    bestC &= 0xFFFFF000;
                                }
                            }
                            else if (bestTile->blockShape == 6)
                            {
                                tile = tile_query(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY,
                                                  &outA, &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                                if (bestTile->layers & tile->layers)
                                {
                                    if (outA >= bestC - 0x1000 && outA < bestC + 0x1000)
                                        bestC = outA;
                                    else
                                        bestC = outC;
                                }
                                else
                                    bestC &= 0xFFFFF000;
                            }
                            break;
                        case 4:
                            if (bestTile->blockShape == 4 || bestTile->blockShape == 5)
                            {
                                tile =
                                    tile_query(obj->map, obj->posX, obj->posY - (obj->floorBoxDepth - 0x100),
                                               &outA, &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                                if (bestTile->layers & tile->layers)
                                {
                                    if (outA >= bestC - 0x1000 && outA < bestC + 0x1000)
                                        bestC = outA;
                                    else
                                        bestC = outC;
                                }
                                else
                                {
                                    if (bestTile->blockShape == 4)
                                        bestC += 0xFFF;
                                    bestC &= 0xFFFFF000;
                                }
                            }
                            else if (bestTile->blockShape == 6)
                            {
                                tile = tile_query(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100),
                                                  obj->posY, &outA, &outB, &outC, (u8)1,
                                                  (u8)(obj->stoppedByTiles != 0));
                                if (bestTile->layers & tile->layers)
                                {
                                    if (outA >= bestC - 0x1000 && outA < bestC + 0x1000)
                                        bestC = outA;
                                    else
                                        bestC = outC;
                                }
                                else
                                    bestC &= 0xFFFFF000;
                            }
                            break;
                        }
                    }
                    else
                        obj->slopeDir = 0;

                    zb = topLim - bestC;
                    if (obj->followsFloor)
                        lim = obj->moveSpeed + 0x100;
                    else
                        lim = 0;
                    if (cellStep == 0 && obj->zOffset <= 0 && zb <= lim &&
                        (obj->stoppedByTiles || (obj->prev.zOffset == 0 && (bestTile->layers & obj->layers))))
                        zb = 0;
                    if (zb > 0 && obj->zOffset == 0 && -obj->speedZ >= zb && obj->followsFloor)
                        zb = 0;
                    obj->zOffset = zb;
                    obj->posZ = bestC;
                    obj->onUpperFloor = 1;
                    obj->cellX = bestCX;
                    obj->cellY = bestCY;
                    obj->tile = bestTile;
                    if (((obj->airborne ^ 1) | obj->climbsInAir) == 0 || bestTile->layers == 0 ||
                        bestTile->floorSlope == 3 || bestTile->blockShape == 3 || bestTile->kind == 8)
                        obj->layers = 0;
                    else
                        obj->layers = bestTile->layers;
                }
                else
                {
                    /* stand on the floor height */
                    u32 kind = bestATile->floorSlope;

                    if (kind - 4 <= 2 && bestATile->kind != 2)
                    {
                        obj->slopeDir = kind - 3;
                        switch (kindA)
                        {
                        case 1:
                            if (bestATile->floorSlope == 4 || bestATile->floorSlope == 5)
                            {
                                bestA += 0xFFF;
                                bestA &= 0xFFFFF000;
                            }
                            else if (bestATile->floorSlope == 6)
                            {
                                tile_query(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY, &outA,
                                           &outB, &outC, kindA, (u8)(obj->stoppedByTiles != 0));
                                bestA = outA;
                            }
                            break;
                        case 2:
                            if (bestATile->floorSlope == 4 || bestATile->floorSlope == 5)
                            {
                                bestA += 0xFFF;
                                bestA &= 0xFFFFF000;
                            }
                            else if (bestATile->floorSlope == 6)
                            {
                                tile_query(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100),
                                           obj->posY, &outA, &outB, &outC, (u8)1,
                                           (u8)(obj->stoppedByTiles != 0));
                                bestA = outA;
                            }
                            break;
                        case 3:
                            if (bestATile->floorSlope == 4 || bestATile->floorSlope == 5)
                            {
                                tile =
                                    tile_query(obj->map, obj->posX, obj->posY - (obj->floorBoxDepth - 0x100),
                                               &outA, &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                                if (bestATile->layers & tile->layers)
                                {
                                    if (outA >= bestA - 0x1000 && outA < bestA + 0x1000)
                                        bestA = outA;
                                    else
                                        bestA = outC;
                                }
                                else
                                {
                                    if (bestATile->floorSlope == 5)
                                        bestA += 0xFFF;
                                    bestA &= 0xFFFFF000;
                                }
                            }
                            else if (bestATile->floorSlope == 6)
                            {
                                tile_query(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY, &outA,
                                           &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                                bestA = outA;
                            }
                            break;
                        case 4:
                            if (bestATile->floorSlope == 4 || bestATile->floorSlope == 5)
                            {
                                tile =
                                    tile_query(obj->map, obj->posX, obj->posY - (obj->floorBoxDepth - 0x100),
                                               &outA, &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                                if (bestATile->layers & tile->layers)
                                {
                                    if (outA >= bestA - 0x1000 && outA < bestA + 0x1000)
                                        bestA = outA;
                                    else
                                        bestA = outC;
                                }
                                else
                                {
                                    if (bestATile->floorSlope == 4)
                                        bestA += 0xFFF;
                                    bestA &= 0xFFFFF000;
                                }
                            }
                            else if (bestATile->floorSlope == 6)
                            {
                                tile_query(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100),
                                           obj->posY, &outA, &outB, &outC, (u8)1,
                                           (u8)(obj->stoppedByTiles != 0));
                                bestA = outA;
                            }
                            break;
                        }
                    }
                    else
                        obj->slopeDir = 0;

                    zb = topLim - bestA;
                    if (obj->followsFloor)
                        lim = obj->moveSpeed + 0x100;
                    else
                        lim = 0;
                    if (cellStep == 0 && obj->zOffset <= 0 && zb <= lim &&
                        (obj->stoppedByTiles ||
                         (obj->prev.zOffset == 0 && (bestATile->layers & obj->layers))))
                        zb = 0;
                    if (zb > 0 && obj->zOffset == 0 && -obj->speedZ >= zb && obj->followsFloor)
                        zb = 0;
                    obj->zOffset = zb;
                    obj->posZ = bestA;
                    if (bestA + zb < 0)
                    {
                        obj->zOffset = 0;
                        obj->posZ = 0;
                    }
                    obj->onUpperFloor = 0;
                    obj->cellX = bestAX;
                    obj->cellY = bestAY;
                    obj->tile = bestATile;
                    if (((obj->airborne ^ 1) | obj->climbsInAir) == 0 || bestATile->layers == 0 ||
                        bestATile->floorSlope == 3 || bestATile->blockShape == 3 || bestATile->kind == 8)
                        obj->layers = 0;
                    else
                        obj->layers = bestATile->layers;
                }

                if (obj->jumpFrame >= 0)
                    obj->jumpStartOffset += obj->prev.posZ - obj->posZ;
                if (found)
                    obj->tileContact = 1;
                else if (obj->zOffset == 0)
                    obj->tileContact = 2;
            }

            if (obj->zOffset > 0 && obj->jumpFrame == -1 && obj->followsFloor && obj->standingOn == -1 &&
                cellStep == 0)
            {
                if (obj->zOffset <= obj->moveSpeed && (FIELD_OBJ_BYTE(obj, 0x26) & 0x30) /* layers */)
                    obj->zOffset = 0;
                else
                    obj_init_motion(obj, 0, -1, obj->moveSpeed);
            }
        }
    }

    if (cellStep == 0 && (obj->airborne || force) && !obj->climbsInAir && obj_tile_corners_check(obj))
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
    /* push the box out of the cells its corners stand in */
    flags.raw = FIELD_OBJ_BYTE(obj, 0x20D);
    if (flags.raw & 8)
    {
        s32 zb2 = obj->zOffset;
        s32 tzb2 = obj->prev.zOffset;
        s32 top;

        if (zb2 == 0 && tzb2 == 0)
            return;
        top = obj->posZ + zb2;
        if (top < obj->prev.posZ + tzb2)
        {
            s32 pxLo;
            s32 pxHi;
            s32 pyLo;
            s32 pyHi;
            u16 edgeHits;
            u32 slope;
            u16 slopeHits;
            u8 hits;
            struct MapTile *tile0;
            struct MapTile *tile1;
            struct MapTile *tile2;
            struct MapTile *tile3;
            s32 h;
            s32 x;
            s32 y;
            u32 half;
            u8 dir;
            s32 lift;

            half = obj->tileBoxWidth >> 1;
            pxLo = obj->posX - half;
            pxHi = (obj->posX + (half - 0x100) + 0xFF) & 0xFFFFFF00;
            pyLo = obj->posY - (obj->tileBoxDepth - 0x100);
            pyHi = (obj->posY + 0xFF) & 0xFFFFFF00;
            h = top;
            if (h < 0)
                h = 0;
            edgeHits = 0;
            slope = 0;
            slopeHits = 0;
            hits = 0;
            /* corner 1: front left */
            tile0 = tile_query(obj->map, pxLo, pyLo, &cA, &cB, &cC, (u8)1, (u8)((flags.raw >> 3) & 1));
            if (obj->slopeDir == 0 && !(tile0->layers & obj->layers))
            {
                if (tile0->floorSlope > 3u)
                    cA = (cA + 0x1000) & 0xFFFFF000;
                if ((u32)(tile0->blockShape - 4) <= 2)
                    cC = (cC + 0x1000) & 0xFFFFF000;
            }
            if (h > 0 && h < cA)
            {
                lift = 0;
                if (tile0->layers != 0)
                {
                    if (obj->layers & tile0->layers)
                        lift = 0x1000;
                    else if (tile0->floorSlope == 5 || tile0->floorSlope == 6)
                        slopeHits |= 1;
                }
                if (cA >= h + lift)
                    hits |= 1;
            }
            else if (h >= cB && h < cC)
            {
                lift = 0;
                if (tile0->layers != 0)
                {
                    if (obj->layers & tile0->layers)
                        lift = 0x1000;
                    else if (tile0->blockShape == 5 || tile0->blockShape == 6)
                        slopeHits |= 1;
                }
                else if (tile0->blockShape == 14)
                    slope = (*(u32 *)tile0 & 0xF0000) >> 16;
                if (cC >= h + lift)
                {
                    hits |= 1;
                    edgeHits |= 1;
                }
            }

            if (slope == 0)
            {
                /* corner 2: front right */
                tile1 =
                    tile_query(obj->map, pxHi, pyLo, &cA, &cB, &cC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                if (obj->slopeDir == 0 && !(tile1->layers & obj->layers))
                {
                    if (tile1->floorSlope > 3u)
                        cA = (cA + 0x1000) & 0xFFFFF000;
                    if ((u32)(tile1->blockShape - 4) <= 2)
                        cC = (cC + 0x1000) & 0xFFFFF000;
                }
                if (h > 0 && h < cA)
                {
                    lift = 0;
                    if (tile1->layers != 0)
                    {
                        if (obj->layers & tile1->layers)
                            lift = 0x1000;
                        else if (tile1->floorSlope == 4 || tile1->floorSlope == 6)
                            slopeHits |= 2;
                    }
                    if (cA >= h + lift)
                        hits |= 2;
                }
                else if (h >= cB && h < cC)
                {
                    lift = 0;
                    if (tile1->layers != 0)
                    {
                        if (obj->layers & tile1->layers)
                            lift = 0x1000;
                        else if (tile1->blockShape == 4 || tile1->blockShape == 6)
                            slopeHits |= 2;
                    }
                    else if (tile1->blockShape == 12)
                        slope = (*(u32 *)tile1 & 0xF0000) >> 16;
                    if (cC >= h + lift)
                    {
                        hits |= 2;
                        edgeHits |= 2;
                    }
                }

                if (slope == 0)
                {
                    /* corner 4: back left */
                    tile2 = tile_query(obj->map, pxLo, pyHi, &cA, &cB, &cC, (u8)1,
                                       (u8)(obj->stoppedByTiles != 0));
                    if (obj->slopeDir == 0 && !(tile2->layers & obj->layers))
                    {
                        if (tile2->floorSlope > 3u)
                            cA = (cA + 0x1000) & 0xFFFFF000;
                        if ((u32)(tile2->blockShape - 4) <= 2)
                            cC = (cC + 0x1000) & 0xFFFFF000;
                    }
                    if (h > 0 && h < cA)
                    {
                        lift = 0;
                        if (tile2->layers != 0)
                        {
                            if (obj->layers & tile2->layers)
                                lift = 0x1000;
                            else if (tile2->floorSlope == 5 || tile2->floorSlope == 6)
                                slopeHits |= 4;
                        }
                        if (cA >= h + lift)
                            hits |= 4;
                    }
                    else if (h >= cB && h < cC)
                    {
                        lift = 0;
                        if (tile2->layers != 0)
                        {
                            if (obj->layers & tile2->layers)
                                lift = 0x1000;
                            else if (tile2->blockShape == 5 || tile2->blockShape == 6)
                                slopeHits |= 4;
                        }
                        else if (tile2->blockShape == 15)
                            slope = (*(u32 *)tile2 & 0xF0000) >> 16;
                        if (cC >= h + lift)
                        {
                            hits |= 4;
                            edgeHits |= 4;
                        }
                    }

                    if (slope == 0)
                    {
                        /* corner 8: back right */
                        tile3 = tile_query(obj->map, pxHi, pyHi, &cA, &cB, &cC, (u8)1,
                                           (u8)(obj->stoppedByTiles != 0));
                        if (obj->slopeDir == 0 && !(tile3->layers & obj->layers))
                        {
                            if (tile3->floorSlope > 3u)
                                cA = (cA + 0x1000) & 0xFFFFF000;
                            if ((u32)(tile3->blockShape - 4) <= 2)
                                cC = (cC + 0x1000) & 0xFFFFF000;
                        }
                        if (h > 0 && h < cA)
                        {
                            lift = 0;
                            if (tile3->layers != 0)
                            {
                                if (obj->layers & tile3->layers)
                                    lift = 0x1000;
                                else if (tile3->floorSlope == 4 || tile3->floorSlope == 6)
                                    slopeHits |= 8;
                            }
                            if (cA >= h + lift)
                                hits |= 8;
                        }
                        else if (h >= cB && h < cC)
                        {
                            lift = 0;
                            if (tile3->layers != 0)
                            {
                                if (obj->layers & tile3->layers)
                                    lift = 0x1000;
                                else if (tile3->blockShape == 4 || tile3->blockShape == 6)
                                    slopeHits |= 8;
                            }
                            else if (tile3->blockShape == 13)
                                slope = (*(u32 *)tile3 & 0xF0000) >> 16;
                            if (cC >= h + lift)
                            {
                                hits |= 8;
                                edgeHits |= 8;
                            }
                        }
                    }
                }
            }

            if (hits != 0)
            {
                dir = 0;
                if ((hits & 1) == 1 && (hits & 2) == 2)
                    dir = 1;
                else if ((hits & 4) == 4 && (hits & 8) == 8)
                    dir = 4;
                if ((hits & 1) == 1 && (hits & 4) == 4)
                    dir |= 8;
                else if ((hits & 2) == 2 && (hits & 8) == 8)
                    dir |= 2;
                if (dir == 0)
                {
                    hits &= ~slopeHits;
                    if (hits & 1)
                        dir = gTileFacingDirATable[obj->heading >> 5];
                    if (hits & 2)
                        dir = gTileFacingDirBTable[obj->heading >> 5];
                    if (hits & 4)
                        dir = gTileFacingDirCTable[obj->heading >> 5];
                    if (hits & 8)
                        dir = gTileFacingDirDTable[obj->heading >> 5];
                }

                if (dir & 1)
                {
                    y = (pyLo + 0x1000) & 0xFFFFF000;
                    if (((edgeHits & 1) && tile0->blockShape == 8) ||
                        ((edgeHits & 2) && tile1->blockShape == 8))
                        y -= 0x800;
                    else if ((edgeHits & 1) && tile0->blockShape == 14)
                        y -= pxLo & 0xFFF;
                    else if ((edgeHits & 2) && tile1->blockShape == 12)
                        y = y - (0x1000 - (pxHi & 0xFFF));
                    obj->posY = y + (obj->tileBoxDepth - 0x100);
                }
                else if (dir & 4)
                {
                    y = pyHi & 0xFFFFF000;
                    if (((edgeHits & 4) && tile2->blockShape == 9) ||
                        ((edgeHits & 8) && tile3->blockShape == 9))
                        y += 0x800;
                    else if ((edgeHits & 4) && tile2->blockShape == 15)
                        y += pxLo & 0xFFF;
                    else if ((edgeHits & 8) && tile3->blockShape == 13)
                        y = y + (0x1000 - (pxHi & 0xFFF));
                    obj->posY = y - 0x100;
                }

                if (dir & 8)
                {
                    x = (pxLo + 0x1000) & 0xFFFFF000;
                    if (((edgeHits & 1) && tile0->blockShape == 11) ||
                        ((edgeHits & 4) && tile2->blockShape == 11))
                        x -= 0x800;
                    else if ((edgeHits & 1) && tile0->blockShape == 14)
                        x -= pyLo & 0xFFF;
                    else if ((edgeHits & 4) && tile2->blockShape == 15)
                        x = x - (0x1000 - (pyHi & 0xFFF));
                    obj->posX = x + (obj->tileBoxWidth >> 1);
                }
                else if (dir & 2)
                {
                    x = pxHi & 0xFFFFF000;
                    if (((edgeHits & 2) && tile1->blockShape == 10) ||
                        ((edgeHits & 8) && tile3->blockShape == 10))
                        x += 0x800;
                    else if ((edgeHits & 2) && tile1->blockShape == 12)
                        x += pyLo & 0xFFF;
                    else if ((edgeHits & 8) && tile3->blockShape == 13)
                        x = x + (0x1000 - (pyHi & 0xFFF));
                    obj->posX = x - (obj->tileBoxWidth >> 1);
                }

                obj->tileSides |= hits;
            }
        }
    }
}

/* Bits 3-6 of a map tile's first byte (tile_ptr_at): the tile's kind. */
#define TILE_KIND_MASK 0x78

/* Returns 1 when the object (with index 0 and mini set) stands on a map tile of kind 0x18,
   either the one at its spot (unk34, unk38) or the one at the far edge of its box (unk38 - tileBoxDepth).
   Positions are 8.8 and tiles 16 px, so / 0x1000 gives tile coordinates. */
u8 obj_on_tile_18(struct FieldObj *obj)
{
    struct MapTile *tile;

    if (obj->index != 0)
        return 0;
    if (!obj->u.bro.mini)
        return 0;
    tile = tile_ptr_at(obj->map, obj->prev.posX / 0x1000, obj->prev.posY / 0x1000);
    if (tile->kind == 3)
        return 1;
    tile = tile_ptr_at(obj->map, obj->prev.posX / 0x1000, (obj->prev.posY - obj->tileBoxDepth) / 0x1000);
    if (tile->kind != 3)
        return 0;
    return 1;
}

/* Returns 1 when the object would hit a tile at one of the four corners of its footprint at its
 * current height (the base and top of its box, the footprint's width and depth), else 0. */
u8 obj_tile_corners_check(struct FieldObj *obj)
{
    s32 outA;
    s32 outB;
    s32 outC;
    s32 leftX;
    s32 rightX;
    s32 backY;
    s32 frontY;
    s32 base;
    s32 top;
    u32 width;

    width = obj->tileBoxWidth;
    leftX = obj->posX - (width >> 1);
    rightX = leftX + (width - 0x100);
    backY = obj->posY - (obj->tileBoxDepth - 0x100);
    frontY = obj->posY;
    base = obj->posZ + obj->zOffset;
    if (base < 0)
        base = 0;
    top = obj->tileBoxHeight + base;

    tile_query(obj->map, leftX, backY, &outA, &outB, &outC, (u8)1, (u8)1);
    if (base < outA)
        return 1;
    if (base < outC && top >= outB)
        return 1;

    tile_query(obj->map, rightX, backY, &outA, &outB, &outC, (u8)1, (u8)1);
    if (base < outA)
        return 1;
    if (base < outC && top >= outB)
        return 1;

    tile_query(obj->map, leftX, frontY, &outA, &outB, &outC, (u8)1, (u8)1);
    if (base < outA)
        return 1;
    if (base < outC && top >= outB)
        return 1;

    tile_query(obj->map, rightX, frontY, &outA, &outB, &outC, (u8)1, (u8)1);
    if (base < outA)
        return 1;
    if (base < outC && top >= outB)
        return 1;
    return 0;
}

s32 snap_to_tile_edge(struct FieldObj *obj)
{
    s32 outA;
    s32 outB;
    s32 outC;
    u8 hits;
    s32 zTop;
    s32 top;
    s32 probeX;
    s32 probeY;
    s32 snapY;
    s32 edgeY;
    s32 posX;
    s32 snapX;
    u32 w;

    union
    {
        u8 raw;

        struct
        {
            u8 lo : 3;
            u8 sides : 4;
            u8 hi : 1;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) hit; /* the byte that holds obj->tileSides */

    u32 nibble;
    u32 bit;
    u32 left;
    u8 dirs;

    hit.raw = FIELD_OBJ_BYTE(obj, 0x25);
    if (hit.bits.sides == 0)
        return -1;
    if (obj->prev.objSides != 0)
        return -1;
    if (obj->speedX != 0 && obj->speedY != 0)
        return -1;

    bit = 1;
    left = 4;
    dirs = (((u32)hit.raw << 25) >> 28) & bit;
    nibble = ((u32)hit.raw << 25) >> 28;
    while (1)
    {
        bit = (bit << 25) >> 24;
        left--;
        if (left == 0)
            break;
        if ((nibble & bit) == 0)
            continue;
        dirs++;
        if (dirs == 2)
            break;
    }
    if (dirs != 1)
        return -1;

    hits = 0;
    zTop = obj->posZ + obj->zOffset;
    top = obj->tileBoxHeight + zTop;

    if (obj->speedX != 0)
    {
        s32 y;

        if (obj->u.bro.slideY != obj->posY)
            return -1;
        if (obj->speedX < 0)
        {
            probeX = obj->u.bro.slideX - (obj->tileBoxWidth >> 1);
        }
        else
        {
            s32 x = obj->u.bro.slideX - 0x100;

            probeX = (x + (obj->tileBoxWidth >> 1) + 0xFF) & 0xFFFFFF00;
        }

        y = obj->u.bro.slideY;
        y += 0x100;
        probeY = y - obj->tileBoxDepth;
        snapY = ((y + 0xFF) & 0xFFFFFF00) - 0x100;

        tile_query(obj->map, probeX, probeY, &outA, &outB, &outC, (u8)1,
                   (u8)((FIELD_OBJ_BYTE(obj, 0x20D) >> 3) & 1));
        if (zTop < outA || (outB >= 0 && top > outB && zTop < outC) ||
            (obj->airborne && zTop > outA && zTop != outC))
            hits = 1;

        tile_query(obj->map, probeX, snapY, &outA, &outB, &outC, (u8)1,
                   (u8)((FIELD_OBJ_BYTE(obj, 0x20D) >> 3) & 1));
        if (zTop < outA || (outB >= 0 && top > outB && zTop < outC) ||
            (obj->airborne && zTop > outA && zTop != outC))
            hits |= 8;

        if (hits == 1)
        {
            obj->posY = (obj->posY + 0x100) & 0xFFFFFF00;
            return 4;
        }
        if (hits != 8)
            return -1;
        obj->posY = ((obj->posY + 0xFF) & 0xFFFFFF00) - 0x100;
        return 0;
    }

    if (obj->speedY == 0)
        return -1;
    if (obj->u.bro.slideX != obj->posX)
        return -1;
    if (obj->speedY > 0)
        edgeY = obj->posY + 0x100;
    else
        edgeY = obj->posY - obj->tileBoxDepth;
    {
        s32 x;

        w = obj->tileBoxWidth;
        x = obj->posX - (w >> 1);
        posX = obj->posX;
        snapX = (x + w + 0xFF) & 0xFFFFFF00;

        tile_query(obj->map, x, edgeY, &outA, &outB, &outC, (u8)1,
                   (u8)((FIELD_OBJ_BYTE(obj, 0x20D) >> 3) & 1));
    }
    if (zTop < outA || (outB >= 0 && top > outB && zTop < outC) ||
        (obj->airborne && zTop > outA && zTop != outC))
        hits = 1;

    tile_query(obj->map, posX - 0x100, edgeY, &outA, &outB, &outC, (u8)1,
               (u8)((FIELD_OBJ_BYTE(obj, 0x20D) >> 3) & 1));
    if (zTop < outA || (outB >= 0 && top > outB && zTop < outC) ||
        (obj->airborne && zTop > outA && zTop != outC))
        hits |= 2;

    tile_query(obj->map, posX, edgeY, &outA, &outB, &outC, (u8)1,
               (u8)((FIELD_OBJ_BYTE(obj, 0x20D) >> 3) & 1));
    if (zTop < outA || (outB >= 0 && top > outB && zTop < outC) ||
        (obj->airborne && zTop > outA && zTop != outC))
        hits |= 4;

    tile_query(obj->map, snapX, edgeY, &outA, &outB, &outC, (u8)1,
               (u8)((FIELD_OBJ_BYTE(obj, 0x20D) >> 3) & 1));
    if (zTop < outA || (outB >= 0 && top > outB && zTop < outC) ||
        (obj->airborne && zTop > outA && zTop != outC))
        hits |= 8;

    if (hits == 1)
    {
        obj->posX = (obj->posX + 0x200) & 0xFFFFFE00;
        return 2;
    }
    if (hits != 8)
        return -1;
    obj->posX = (obj->posX - 0x100) & 0xFFFFFE00;
    return 6;
}
