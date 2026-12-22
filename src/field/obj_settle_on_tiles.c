/* Puts an object onto the floor below it, and says where the ceiling is too low for a bro. */

#include "global.h"
#include "field/map_loader.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_settle_on_tiles.h"
#include "field/obj_entry_update.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/map_tile.h"

/* FieldObj.blinkMode in its halfword */
#define BLINK_MODE_MASK 0x180
#define BLINK_MODE_BACKWARD 0x080
#define BLINK_END 0xFF /* blinkTimer value that ends the sequence */

extern s16 gTableLedge[];

/* Puts the object on the highest floor below its box, looking at every cellStep-th cell, and stops its jump
 * there or at a ceiling. */
void obj_settle_on_tiles(struct FieldObj *obj, u8 cellStep)
{
    u8 zero = 0;
    s32 surf;
    s32 lo;
    s32 hi;
    s32 outA;
    s32 outB;
    s32 outC;
    struct MapTile *bestTile;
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
    struct MapTile *cell;
    s32 curX;
    s32 goalX;
    s32 z;
    s32 tz;
    s32 tzb;
    struct MapTile *tile;
    struct MapTile *bestATile;
    s32 bestA;
    s32 bestC;
    s32 probeX;
    s32 probeY;
    s32 adj;
    s32 topLim;
    s32 topExt;
    s32 edgeOk;
    s32 zb;

    if (cellStep == 0)
    {
        if (!obj->active)
            return;
        if (obj->disabled)
            return;
        if (obj->airborne && !obj->climbsInAir)
        {
            s32 tx = obj->prev.posX;
            s32 x = obj->posX;
            s32 y = obj->posY;
            s32 on;

            if (x == tx && y == obj->prev.posY && obj->posZ == obj->prev.posZ &&
                obj->zOffset == obj->prev.zOffset)
                return;
            obj->tile =
                map_tile_heights(obj->map, x, y, &surf, &lo, &hi, zero, (u8)(obj->stoppedByTiles != 0));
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
            return;
        }
    }

    curX = obj->posX;
    goalX = obj->prev.posX;
    z = obj->posZ;
    tz = obj->prev.posZ;
    tzb = obj->prev.zOffset;
    if (curX != goalX || obj->posY != obj->prev.posY || z != tz || obj->zOffset != tzb || cellStep != 0)
    {
        s32 found = 0;

        bestTile = NULL;
        bestC = 0;
        kindA = 0;
        kindC = 0;
        topTgt = tz + tzb;
        topTgtExt = topTgt + obj->tileBoxHeight;
        topCur = z + obj->zOffset;

        /* probe 0: the object's position */
        tile = map_tile_heights(obj->map, obj->posX, obj->posY, &outA, &outB, &outC,
                                (u8)(!obj->airborne || obj->climbsInAir), (u8)(obj->stoppedByTiles != 0));
        candA = outA;
        if (tile->floorSlope > 3u)
            candA += 0x1000;
        if (obj->usesUpperFloor)
        {
            candB = outC;
            if (outC >= 0)
            {
                u32 kc = tile->blockShape;

                if (kc > 3)
                {
                    if (kc <= 6)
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
        tile = map_tile_heights(obj->map, probeX, probeY, &outA, &outB, &outC,
                                (u8)(!obj->airborne || obj->climbsInAir), (u8)(obj->stoppedByTiles != 0));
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
                if ((u32)(tile->blockShape - 4) <= 2)
                    candB = bestC + 0x1000;
            }
        }

        /* probe 2: right edge */
        probeX = obj->posX + ((obj->floorBoxWidth >> 1) - 0x100);
        probeY = obj->posY;
        tile = map_tile_heights(obj->map, probeX, probeY, &outA, &outB, &outC,
                                (u8)(!obj->airborne || obj->climbsInAir), (u8)(obj->stoppedByTiles != 0));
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
                if ((u32)(tile->blockShape - 4) <= 2)
                    candB = bestC + 0x1000;
            }
        }

        /* the cell at the back edge */
        cell = field_map_tile_at(obj->map, TO_CELL(obj->posX & ~0xFFF),
                                 TO_CELL((obj->posY - (obj->floorBoxDepth - ONE_PIXEL)) & ~0xFFF));

        {
            s32 modeA;
            s32 modeB;

            /* probe 3: back left corner */
            modeA = 0;
            probeX = obj->posX - (obj->floorBoxWidth >> 1);
            probeY = obj->posY - (obj->floorBoxDepth - ONE_PIXEL);
            tile = map_tile_heights(obj->map, probeX, probeY, &outA, &outB, &outC,
                                    (u8)(!obj->airborne || obj->climbsInAir), (u8)(obj->stoppedByTiles != 0));
            if (tile->layers != 0 && (tile->floorSlope != 3 || tile->kind != 8 || tile->blockShape != 3))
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
                outA = outA - (obj->floorBoxDepth - ONE_PIXEL);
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
                    outC = outC - (obj->floorBoxDepth - ONE_PIXEL);
                if (candA < outC && candB < outC && bestC < outC)
                {
                    bestC = outC;
                    bestCX = probeX;
                    bestCY = probeY;
                    bestTile = tile;
                    kindC = 3;
                }
            }

            /* probe 4: back right corner */
            modeB = 0;
            probeX = obj->posX + ((obj->floorBoxWidth >> 1) - 0x100);
            probeY = obj->posY - (obj->floorBoxDepth - ONE_PIXEL);
            tile = map_tile_heights(obj->map, probeX, probeY, &outA, &outB, &outC,
                                    (u8)(!obj->airborne || obj->climbsInAir), (u8)(obj->stoppedByTiles != 0));
            if (tile->layers != 0 && (tile->floorSlope != 3 || tile->kind != 8 || tile->blockShape != 3))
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
                outA = outA - (obj->floorBoxDepth - ONE_PIXEL);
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
                    outC = outC - (obj->floorBoxDepth - ONE_PIXEL);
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
            }
        }

        /* upper limit for the new height */
        topLim = topCur;
        if (topLim < topTgt)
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
            /* stand on the edge height */
            u32 kc = bestTile->blockShape;

            if (kc >= 4 && kc <= 6)
            {
                obj->slopeDir = kc - 3;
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
                        map_tile_heights(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY, &outA,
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
                        map_tile_heights(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100), obj->posY,
                                         &outA, &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                        bestC = outC;
                    }
                    break;
                case 3:
                    if (bestTile->blockShape == 4 || bestTile->blockShape == 5)
                    {
                        tile = map_tile_heights(obj->map, obj->posX,
                                                obj->posY - (obj->floorBoxDepth - ONE_PIXEL), &outA, &outB,
                                                &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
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
                        tile = map_tile_heights(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY,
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
                        tile = map_tile_heights(obj->map, obj->posX,
                                                obj->posY - (obj->floorBoxDepth - ONE_PIXEL), &outA, &outB,
                                                &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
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
                        tile = map_tile_heights(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100),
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
            if (cellStep == 0 && obj->zOffset == 0 && zb <= obj->moveSpeed + 0x100 &&
                (obj->stoppedByTiles || (obj->prev.zOffset == 0 && (bestTile->layers & obj->layers))))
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
            /* stand on the surface height */
            u32 ka = bestATile->floorSlope;

            if (ka >= 4 && ka <= 6)
            {
                obj->slopeDir = ka - 3;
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
                        map_tile_heights(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY, &outA,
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
                        map_tile_heights(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100), obj->posY,
                                         &outA, &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                        bestA = outA;
                    }
                    break;
                case 3:
                    if (bestATile->floorSlope == 4 || bestATile->floorSlope == 5)
                    {
                        tile = map_tile_heights(obj->map, obj->posX,
                                                obj->posY - (obj->floorBoxDepth - ONE_PIXEL), &outA, &outB,
                                                &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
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
                        map_tile_heights(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY, &outA,
                                         &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                        bestA = outA;
                    }
                    break;
                case 4:
                    if (bestATile->floorSlope == 4 || bestATile->floorSlope == 5)
                    {
                        tile = map_tile_heights(obj->map, obj->posX,
                                                obj->posY - (obj->floorBoxDepth - ONE_PIXEL), &outA, &outB,
                                                &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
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
                        map_tile_heights(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100), obj->posY,
                                         &outA, &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
                        bestA = outA;
                    }
                    break;
                }
            }
            else
                obj->slopeDir = 0;

            zb = topLim - bestA;
            if (cellStep == 0 && obj->zOffset == 0 && zb <= obj->moveSpeed + 0x100 &&
                (obj->stoppedByTiles || (obj->prev.zOffset == 0 && (bestATile->layers & obj->layers))))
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
            obj_jump_at_speed(obj, 0, -1, obj->moveSpeed);
    }
}

/* The heights of the tile at (x, y) for the object: its floor, and the bottom and top of the block above it,
 * -1 without one. Returns the tile. */
struct MapTile *obj_tile_heights(struct FieldObj *obj, s32 x, s32 y, s32 *baseZ, s32 *midZ, s32 *topZ)
{
    struct MapTile *tile = field_map_tile_at(obj->map, x, y);
    s32 top;

    if (tile->kind != 15)
    {
        s32 z = (tile->floor << 11) << tile->doubled;

        *baseZ = z;
        if (obj->usesUpperFloor && (tile->top != 0 || (tile_open_top(tile) & obj->blockedByOpenTop)))
        {
            z += (tile->height << 11) << tile->doubled;
            *midZ = z;
            if (!(tile_open_top(tile) & obj->blockedByOpenTop))
                top = z + ((tile->top << 11) << tile->doubled);
            else
                top = 0x7FFFFFFF;
            *topZ = top;
        }
        else
        {
            *topZ = -1;
            *midZ = -1;
        }
    }
    else
    {
        *baseZ = 0x7FFFFFFF;
        *topZ = -1;
        *midZ = -1;
    }
    return tile;
}

/* Is the buried bro in a passage too low to come out of the ground (tile kinds 5 and 7)? */
u8 bro_in_low_passage(struct FieldObj *obj)
{
    s32 surf;
    s32 lo;
    s32 hi;
    u32 step;
    struct MapTile *tile;

    for (step = 0; step <= 9; step++)
    {
        tile = map_tile_heights(obj->map, obj->posX + gTableLedge[step * 2],
                                obj->posY + gTableLedge[step * 2 + 1], &surf, &lo, &hi, (u8)0,
                                (u8)(obj->stoppedByTiles != 0));
        if ((tile->kind == 5 || tile->kind == 7) && hi > obj->posZ && lo <= obj->posZ + obj->tileBoxHeight)
            return 1;
    }
    return 0;
}

/* One frame of blinking: blinkPtr points to pairs of times, hidden and shown. */
void obj_step_blink(struct FieldObj *obj)
{
    u16 *seqFlags = (u16 *)&FIELD_OBJ_BYTE(obj, 0x212);
    u8 *cur;
    u8 *next;

    if (*seqFlags & BLINK_MODE_MASK)
    {
        obj->blinkTimer -= 1;
        if (obj->blinkTimer == 0)
        {
            if (obj->visible)
            {
                obj_set_visible(obj, 0);
                cur = obj->blinkPtr;
                if ((*seqFlags & BLINK_MODE_MASK) == BLINK_MODE_BACKWARD)
                    next = cur - 2;
                else
                    next = cur + 2;
                obj->blinkPtr = next;
                obj->blinkTimer = *next;
            }
            else
            {
                obj_set_visible(obj, 1);
                obj->blinkTimer = obj->blinkPtr[1];
            }
        }
        if ((s8)obj->blinkTimer == (s8)BLINK_END)
        {
            s32 link = 0;

            if (obj->blinkMode == 1)
                link = 1;
            obj_set_visible(obj, link);
            obj->blinkMode = 0;
            obj->sprite->flags.bits.mode = obj->blinkEnd;
        }
    }
}
