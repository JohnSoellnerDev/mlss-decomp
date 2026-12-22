/* Settles a field object on map tiles, with the height and ledge probes and its timed link
 * sequence. */

#include "global.h"
#include "struct/sub_obj.h"
#include "struct/sub_bits12.h"
#include "struct/seq_bits.h"
#include "struct/field_bits24.h"
#include "structs.h"
#include "field/map_loader.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_settle_on_tiles.h"
#include "field/obj_entry_update.h"
#include "struct/tile.h"
#include "struct/byte_bits.h"
#include "struct/field_obj.h"

#define SEQ_DIR_MASK 0x180     /* SeqBits.dir as a mask of the u16 */
#define SEQ_DIR_BACKWARD 0x080 /* SeqBits.dir == 1 */
#define OBJ_FLAG20F_LINKED 0x02 /* obj_set_sprite_link's current state */
#define SEQ_END 0xFF           /* seqTimer value that ends the sequence */

extern s16 gTableLedge[];

void obj_settle_on_tiles(struct FieldObj *obj, u8 cellStep)
{
    u8 zero = 0;
    s32 surf;
    s32 lo;
    s32 hi;
    s32 outA;
    s32 outB;
    s32 outC;
    struct Tile *bestTile;
    s32 candA;
    s32 candB;
    s32 bestAX;
    s32 bestAY;
    s32 bestCX;
    s32 bestCY;
    s32 kindA;
    s32 kindC;
    s32 topTgt;
    s32 topTgtExt;
    s32 topCur;
    struct Tile *cell;
    s32 curX;
    s32 goalX;
    s32 z;
    s32 tz;
    s32 tzb;
    struct Tile *tile;
    struct Tile *bestATile;
    s32 bestA;
    s32 bestC;
    s32 probeX;
    s32 probeY;
    s32 adj;
    s32 topLim;
    s32 topExt;
    s32 edgeOk;
    s32 zb;
    s32 found;

    if (cellStep == 0)
    {
        if (!(obj->flags.bytes.b20C & 1))
            return;
        if (obj->flags.bytes.b216 & 0x20)
            return;
        if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
        {
            s32 x;
            s32 y;
            s32 tx;
            s32 on;

            tx = obj->prev.posX;
            x = obj->posX;
            y = obj->posY;
            if (x == tx && y == obj->prev.posY && obj->posZ == obj->prev.posZ &&
                obj->zOffset == obj->prev.zOffset)
                return;
            obj->tile = (u32 *)tile_query(obj->map, x, y, &surf, &lo, &hi, zero,
                                          (u8)((obj->flags.bytes.b20D >> 3) & 1));
            on = 0;
            if (hi != -1 && obj->posZ + obj->zOffset >= hi)
                on = 1;
            ((struct GroundBits *)&obj->touch.bytes.b26)->onTile = on;
            obj->cellX = obj->posX;
            obj->cellY = obj->posY;
            if (((struct GroundBits *)&obj->touch.bytes.b26)->onTile)
            {
                obj->zOffset = obj->posZ + obj->zOffset - hi;
                obj->posZ = hi;
            }
            else
            {
                obj->zOffset = obj->posZ + obj->zOffset - surf;
                obj->posZ = surf;
            }
            ((struct GroundBits *)&obj->touch.bytes.b26)->art = 0;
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
        found = 0;
        bestTile = NULL;
        bestC = 0;
        kindA = 0;
        kindC = 0;
        topTgt = tz + tzb;
        topTgtExt = topTgt + obj->tileBoxHeight;
        topCur = z + obj->zOffset;

        /* probe 0: the object's position */
        tile = (struct Tile *)tile_query(obj->map, obj->posX, obj->posY, &outA, &outB, &outC,
                                         (u8)(!(obj->flags.bytes.b20D & 0x20) || obj->flags.bits.climbsInAir),
                                         (u8)((obj->flags.bytes.b20D >> 3) & 1));
        candA = outA;
        if (tile->kindA > 3u)
            candA += 0x1000;
        if (obj->flags.bits.usesUpperFloor)
        {
            candB = outC;
            if (outC >= 0)
            {
                u32 kc = tile->kindC;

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
        tile = (struct Tile *)tile_query(obj->map, probeX, probeY, &outA, &outB, &outC,
                                         (u8)(!(obj->flags.bytes.b20D & 0x20) || obj->flags.bits.climbsInAir),
                                         (u8)((obj->flags.bytes.b20D >> 3) & 1));
        if (tile->kindA == 5)
            outA -= obj->floorBoxWidth >> 1;
        if (candA < outA && candB <= outA && bestA < outA)
        {
            bestA = outA;
            bestAX = probeX;
            bestAY = probeY;
            bestATile = tile;
            kindA = 1;
            if (tile->kindA > 3u)
                candA = bestA + 0x1000;
        }
        if (obj->flags.bits.usesUpperFloor)
        {
            if (tile->kindC == 5)
                outC -= obj->floorBoxWidth >> 1;
            if (candA < outC && candB < outC && bestC < outC)
            {
                bestC = outC;
                bestCX = probeX;
                bestCY = probeY;
                bestTile = tile;
                kindC = 1;
                if ((u32)(tile->kindC - 4) <= 2)
                    candB = bestC + 0x1000;
            }
        }

        /* probe 2: right edge */
        probeX = obj->posX + ((obj->floorBoxWidth >> 1) - 0x100);
        probeY = obj->posY;
        tile = (struct Tile *)tile_query(obj->map, probeX, probeY, &outA, &outB, &outC,
                                         (u8)(!(obj->flags.bytes.b20D & 0x20) || obj->flags.bits.climbsInAir),
                                         (u8)((obj->flags.bytes.b20D >> 3) & 1));
        if (tile->kindA == 4)
            outA = outA - ((obj->floorBoxWidth >> 1) - 0x100);
        if (candA < outA && candB <= outA && bestA < outA)
        {
            bestA = outA;
            bestAX = probeX;
            bestAY = probeY;
            bestATile = tile;
            kindA = 2;
            if (tile->kindA > 3u)
                candA = bestA + 0x1000;
        }
        if (obj->flags.bits.usesUpperFloor)
        {
            if (tile->kindC == 4)
                outC = outC - ((obj->floorBoxWidth >> 1) - 0x100);
            if (candA < outC && candB < outC && bestC < outC)
            {
                bestC = outC;
                bestCX = probeX;
                bestCY = probeY;
                bestTile = tile;
                kindC = 2;
                if ((u32)(tile->kindC - 4) <= 2)
                    candB = bestC + 0x1000;
            }
        }

        /* the cell at the back edge */
        cell = (struct Tile *)tile_ptr_at(obj->map, (obj->posX & ~0xFFF) / 0x1000,
                                          ((obj->posY - (obj->floorBoxDepth - 0x100)) & ~0xFFF) / 0x1000);

        {
            s32 modeA;
            s32 modeB;

            /* probe 3: back left corner */
            modeA = 0;
            probeX = obj->posX - (obj->floorBoxWidth >> 1);
            probeY = obj->posY - (obj->floorBoxDepth - 0x100);
            tile = (struct Tile *)tile_query(
                obj->map, probeX, probeY, &outA, &outB, &outC,
                (u8)(!(obj->flags.bytes.b20D & 0x20) || obj->flags.bits.climbsInAir),
                (u8)((obj->flags.bytes.b20D >> 3) & 1));
            if (tile->mode != 0 && (tile->kindA != 3 || tile->shape != 8 || tile->kindC != 3))
                modeA = tile->mode;
            if (tile->kindA == 5)
                outA -= obj->floorBoxWidth >> 1;
            else if (tile->kindA == 4)
            {
                outA += obj->floorBoxWidth >> 1;
                if (cell->kindA != 4 && cell->kindC != 4)
                    outA &= 0xFFFFF000;
            }
            else if (tile->kindA == 6)
                outA = outA - (obj->floorBoxDepth - 0x100);
            if (candA < outA && candB <= outA && bestA < outA)
            {
                bestA = outA;
                bestAX = probeX;
                bestAY = probeY;
                bestATile = tile;
                kindA = 3;
            }
            if (obj->flags.bits.usesUpperFloor)
            {
                if (tile->kindC == 5)
                    outC -= obj->floorBoxWidth >> 1;
                else if (tile->kindC == 4)
                {
                    outC += obj->floorBoxWidth >> 1;
                    if (cell->kindA != 4 && cell->kindC != 4)
                        outC &= 0xFFFFF000;
                }
                else if (tile->kindC == 6)
                    outC = outC - (obj->floorBoxDepth - 0x100);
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
            probeY = obj->posY - (obj->floorBoxDepth - 0x100);
            tile = (struct Tile *)tile_query(
                obj->map, probeX, probeY, &outA, &outB, &outC,
                (u8)(!(obj->flags.bytes.b20D & 0x20) || obj->flags.bits.climbsInAir),
                (u8)((obj->flags.bytes.b20D >> 3) & 1));
            if (tile->mode != 0 && (tile->kindA != 3 || tile->shape != 8 || tile->kindC != 3))
                modeB = tile->mode;
            adj = 0;
            if (tile->kindA == 4)
                outA = outA - ((obj->floorBoxWidth >> 1) - 0x100);
            else if (tile->kindA == 5)
            {
                outA = outA + ((obj->floorBoxWidth >> 1) - 0x100);
                if (modeA & modeB)
                    adj = 0x1000;
            }
            else if (tile->kindA == 6)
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
            if (obj->flags.bits.usesUpperFloor)
            {
                adj = 0;
                if (tile->kindC == 4)
                    outC = outC - ((obj->floorBoxWidth >> 1) - 0x100);
                else if (tile->kindC == 5)
                {
                    s32 half = (obj->floorBoxWidth >> 1) - 0x100;

                    if ((outC & 0xFFF) != 0 && 0x1000 - (outC & 0xFFF) > half)
                    {
                        outC += half;
                        if (modeA & modeB)
                            adj = 0x1000;
                    }
                }
                else if (tile->kindC == 6)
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
        if (bestTile->mode & ((struct GroundBits *)&obj->touch.bytes.b26)->art)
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
            u32 kc = bestTile->kindC;

            if (kc >= 4 && kc <= 6)
            {
                ((struct GroundBits *)&obj->touch.bytes.b26)->side = kc - 3;
                switch (kindC)
                {
                case 1:
                    if (bestTile->kindC == 4 || bestTile->kindC == 5)
                    {
                        bestC += 0xFFF;
                        bestC &= 0xFFFFF000;
                    }
                    else if (bestTile->kindC == 6)
                    {
                        tile_query(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY, &outA, &outB,
                                   &outC, (u8)kindC, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        bestC = outC;
                    }
                    break;
                case 2:
                    if (bestTile->kindC == 4 || bestTile->kindC == 5)
                    {
                        bestC += 0xFFF;
                        bestC &= 0xFFFFF000;
                    }
                    else if (bestTile->kindC == 6)
                    {
                        tile_query(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100), obj->posY,
                                   &outA, &outB, &outC, (u8)1, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        bestC = outC;
                    }
                    break;
                case 3:
                    if (bestTile->kindC == 4 || bestTile->kindC == 5)
                    {
                        tile = (struct Tile *)tile_query(
                            obj->map, obj->posX, obj->posY - (obj->floorBoxDepth - 0x100), &outA, &outB,
                            &outC, (u8)1, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        if (bestTile->mode & tile->mode)
                        {
                            if (outA >= bestC - 0x1000 && outA < bestC + 0x1000)
                                bestC = outA;
                            else
                                bestC = outC;
                        }
                        else
                        {
                            if (bestTile->kindC == 5)
                                bestC += 0xFFF;
                            bestC &= 0xFFFFF000;
                        }
                    }
                    else if (bestTile->kindC == 6)
                    {
                        tile = (struct Tile *)tile_query(obj->map, obj->posX - (obj->floorBoxWidth >> 1),
                                                         obj->posY, &outA, &outB, &outC, (u8)1,
                                                         (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        if (bestTile->mode & tile->mode)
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
                    if (bestTile->kindC == 4 || bestTile->kindC == 5)
                    {
                        tile = (struct Tile *)tile_query(
                            obj->map, obj->posX, obj->posY - (obj->floorBoxDepth - 0x100), &outA, &outB,
                            &outC, (u8)1, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        if (bestTile->mode & tile->mode)
                        {
                            if (outA >= bestC - 0x1000 && outA < bestC + 0x1000)
                                bestC = outA;
                            else
                                bestC = outC;
                        }
                        else
                        {
                            if (bestTile->kindC == 4)
                                bestC += 0xFFF;
                            bestC &= 0xFFFFF000;
                        }
                    }
                    else if (bestTile->kindC == 6)
                    {
                        tile = (struct Tile *)tile_query(
                            obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100), obj->posY, &outA,
                            &outB, &outC, (u8)1, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        if (bestTile->mode & tile->mode)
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
                ((struct GroundBits *)&obj->touch.bytes.b26)->side = 0;

            zb = topLim - bestC;
            if (cellStep == 0 && obj->zOffset == 0 && zb <= obj->moveSpeed + 0x100 &&
                ((obj->flags.bytes.b20D & 8) ||
                 (obj->prev.zOffset == 0 &&
                  (bestTile->mode & ((struct GroundBits *)&obj->touch.bytes.b26)->art))))
                zb = 0;
            obj->zOffset = zb;
            obj->posZ = bestC;
            ((struct GroundBits *)&obj->touch.bytes.b26)->onTile = 1;
            obj->cellX = bestCX;
            obj->cellY = bestCY;
            obj->tile = (u32 *)bestTile;
            if (((obj->flags.bits.airborne ^ 1) | obj->flags.bits.climbsInAir) == 0 || bestTile->mode == 0 ||
                bestTile->kindA == 3 || bestTile->kindC == 3 || bestTile->shape == 8)
                ((struct GroundBits *)&obj->touch.bytes.b26)->art = 0;
            else
                ((struct GroundBits *)&obj->touch.bytes.b26)->art = bestTile->mode;
        }
        else
        {
            /* stand on the surface height */
            u32 ka = bestATile->kindA;

            if (ka >= 4 && ka <= 6)
            {
                ((struct GroundBits *)&obj->touch.bytes.b26)->side = ka - 3;
                switch (kindA)
                {
                case 1:
                    if (bestATile->kindA == 4 || bestATile->kindA == 5)
                    {
                        bestA += 0xFFF;
                        bestA &= 0xFFFFF000;
                    }
                    else if (bestATile->kindA == 6)
                    {
                        tile_query(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY, &outA, &outB,
                                   &outC, (u8)kindA, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        bestA = outA;
                    }
                    break;
                case 2:
                    if (bestATile->kindA == 4 || bestATile->kindA == 5)
                    {
                        bestA += 0xFFF;
                        bestA &= 0xFFFFF000;
                    }
                    else if (bestATile->kindA == 6)
                    {
                        tile_query(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100), obj->posY,
                                   &outA, &outB, &outC, (u8)1, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        bestA = outA;
                    }
                    break;
                case 3:
                    if (bestATile->kindA == 4 || bestATile->kindA == 5)
                    {
                        tile = (struct Tile *)tile_query(
                            obj->map, obj->posX, obj->posY - (obj->floorBoxDepth - 0x100), &outA, &outB,
                            &outC, (u8)1, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        if (bestATile->mode & tile->mode)
                        {
                            if (outA >= bestA - 0x1000 && outA < bestA + 0x1000)
                                bestA = outA;
                            else
                                bestA = outC;
                        }
                        else
                        {
                            if (bestATile->kindA == 5)
                                bestA += 0xFFF;
                            bestA &= 0xFFFFF000;
                        }
                    }
                    else if (bestATile->kindA == 6)
                    {
                        tile_query(obj->map, obj->posX - (obj->floorBoxWidth >> 1), obj->posY, &outA, &outB,
                                   &outC, (u8)1, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        bestA = outA;
                    }
                    break;
                case 4:
                    if (bestATile->kindA == 4 || bestATile->kindA == 5)
                    {
                        tile = (struct Tile *)tile_query(
                            obj->map, obj->posX, obj->posY - (obj->floorBoxDepth - 0x100), &outA, &outB,
                            &outC, (u8)1, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        if (bestATile->mode & tile->mode)
                        {
                            if (outA >= bestA - 0x1000 && outA < bestA + 0x1000)
                                bestA = outA;
                            else
                                bestA = outC;
                        }
                        else
                        {
                            if (bestATile->kindA == 4)
                                bestA += 0xFFF;
                            bestA &= 0xFFFFF000;
                        }
                    }
                    else if (bestATile->kindA == 6)
                    {
                        tile_query(obj->map, obj->posX + ((obj->floorBoxWidth >> 1) - 0x100), obj->posY,
                                   &outA, &outB, &outC, (u8)1, (u8)((obj->flags.bytes.b20D >> 3) & 1));
                        bestA = outA;
                    }
                    break;
                }
            }
            else
                ((struct GroundBits *)&obj->touch.bytes.b26)->side = 0;

            zb = topLim - bestA;
            if (cellStep == 0 && obj->zOffset == 0 && zb <= obj->moveSpeed + 0x100 &&
                ((obj->flags.bytes.b20D & 8) ||
                 (obj->prev.zOffset == 0 &&
                  (bestATile->mode & ((struct GroundBits *)&obj->touch.bytes.b26)->art))))
                zb = 0;
            obj->zOffset = zb;
            obj->posZ = bestA;
            if (bestA + zb < 0)
            {
                obj->zOffset = 0;
                obj->posZ = 0;
            }
            ((struct GroundBits *)&obj->touch.bytes.b26)->onTile = 0;
            obj->cellX = bestAX;
            obj->cellY = bestAY;
            obj->tile = (u32 *)bestATile;
            if (((obj->flags.bits.airborne ^ 1) | obj->flags.bits.climbsInAir) == 0 || bestATile->mode == 0 ||
                bestATile->kindA == 3 || bestATile->kindC == 3 || bestATile->shape == 8)
                ((struct GroundBits *)&obj->touch.bytes.b26)->art = 0;
            else
                ((struct GroundBits *)&obj->touch.bytes.b26)->art = bestATile->mode;
        }

        if (obj->jumpFrame >= 0)
            obj->jumpStartOffset += obj->prev.posZ - obj->posZ;
        if (found)
            ((struct FieldBits24 *)&obj->touch.bytes.b24)->b15 = 1;
        else if (obj->zOffset == 0)
            ((struct FieldBits24 *)&obj->touch.bytes.b24)->b15 = 2;
    }

    if (obj->zOffset > 0 && obj->jumpFrame == -1 && (obj->flags.bytes.b20D & 0x40) &&
        (s8)((u8)obj->standingOn) == -1 && cellStep == 0)
    {
        if (obj->zOffset <= obj->moveSpeed && ((struct GroundBits *)&obj->touch.bytes.b26)->art)
            obj->zOffset = 0;
        else
            obj_init_motion(obj, 0, -1, obj->moveSpeed);
    }
}

/* Reads the map cell under (x, y) for obj and returns it. The cell's first word packs the
 * heights of up to three stacked steps: baseZ is the ground, midZ the step above it (when the
 * object has flag 0x40 and the cell has a second step), topZ the top of that. Unused heights
 * are -1 (or 0x7FFFFFFF for a solid cell that blocks the probe). */
u8 *obj_probe_tile_heights(struct FieldObj *obj, s32 x, s32 y, s32 *baseZ, s32 *midZ, s32 *topZ)
{
    u8 *tile;
    u32 w0;
    u32 w1;
    u32 w2;
    u32 flags;
    u32 upper;
    u32 kind;
    s32 z;
    s32 top;

    tile = (u8 *)tile_ptr_at(obj->map, x, y);
    if ((tile[0] & 0x78) != 0x78)
    {
        w0 = *(u32 *)tile;
        z = (((w0 << 20) >> 28) << 11) << (w0 >> 31);
        *baseZ = z;
        flags = obj->flags.bytes.b210;
        upper = flags & 0x40;
        w1 = *(u32 *)tile;
        if (upper != 0)
        {
            kind = tile[2] & 0xF0;
            flags <<= 28;
            if (kind != 0 || (((w1 << 24) >> 31) & (flags >> 31)) != 0)
            {
                z += (((w1 << 16) >> 28) << 11) << (w1 >> 31);
                *midZ = z;
                w2 = *(u32 *)tile;
                if ((((w2 << 24) >> 31) & (flags >> 31)) == 0)
                    top = z + ((((w2 << 8) >> 28) << 11) << (w2 >> 31));
                else
                    top = 0x7FFFFFFF;
                *topZ = top;
                return tile;
            }
        }
        *topZ = -1;
        *midZ = -1;
    }
    else
    {
        *baseZ = 0x7FFFFFFF;
        *topZ = -1;
        *midZ = -1;
    }
    return tile;
}

/* Returns 1 when one of the ten probe points of gTableLedge (offsets from the object's
 * position) finds a ledge tile (shape 5 or 7) with its top above the object's Z and its
 * bottom no higher than the object's top; 0 otherwise. */
u8 obj_probe_ledge(struct FieldObj *obj)
{
    s32 surf;
    s32 lo;
    s32 hi;
    u32 step;
    u8 *tile;

    for (step = 0; step <= 9; step++)
    {
        tile = (u8 *)tile_query(obj->map, obj->posX + gTableLedge[step * 2],
                                obj->posY + gTableLedge[step * 2 + 1], &surf, &lo, &hi, (u8)0,
                                (u8)((obj->flags.bytes.b20D >> 3) & 1));
        if ((tile[0] & 0x78) == 0x28 || (tile[0] & 0x78) == 0x38)
        {
            if (hi > obj->posZ && lo <= obj->posZ + obj->tileBoxHeight)
                return 1;
        }
    }
    return 0;
}

/* Steps the obj's timed link sequence while SeqBits.dir is set: seqPtr points at
 * {unlinked frames, linked frames} pairs. When the timer runs out it toggles obj_set_sprite_link,
 * taking the next pair's first byte (stepping backward or forward) after unlinking, or the pair's
 * second byte after linking. A timer of 0xFF ends the sequence: the link is left on for a
 * backward sequence, dir is cleared and the sub's mode is restored from change213's top bits. */
void obj_step_sequence(struct FieldObj *obj)
{
    u16 *seqFlags;
    u8 *timer;
    s32 link;
    u8 *cur;
    u8 *next;

    seqFlags = (u16 *)&obj->flags.bytes.b212;
    if (*seqFlags & SEQ_DIR_MASK)
    {
        timer = &obj->blinkTimer;
        *timer = *timer - 1;
        if (*timer == 0)
        {
            if (obj->flags.bytes.b20F & OBJ_FLAG20F_LINKED)
            {
                obj_set_sprite_link(obj, 0);
                cur = obj->blinkPtr;
                if ((*seqFlags & SEQ_DIR_MASK) == SEQ_DIR_BACKWARD)
                    next = cur - 2;
                else
                    next = cur + 2;
                obj->blinkPtr = next;
                *timer = *next;
            }
            else
            {
                obj_set_sprite_link(obj, 1);
                *timer = obj->blinkPtr[1];
            }
        }
        if (*(s8 *)&obj->blinkTimer == (s8)SEQ_END)
        {
            link = 0;
            if (((struct SeqBits *)&obj->flags.bytes.b212)->dir == 1)
                link = 1;
            obj_set_sprite_link(obj, link);
            ((struct SeqBits *)&obj->flags.bytes.b212)->dir = 0;
            ((struct SubObj *)obj->sprite)->unk12.bits.mode = obj->flags.bytes.b213 >> 6;
        }
    }
}
