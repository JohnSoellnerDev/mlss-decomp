#include "global.h"

/* A field object with a collision box. Positions are 8.8 fixed point. */
struct BoxObj
{
    u8 unk0;
    s8 unk1;            /* group (compared with another object's unk54) */
    u8 filler2[0xC - 0x2];
    s32 unkC;           /* x */
    s32 unk10;          /* y */
    s32 unk14;          /* z */
    s32 unk18;          /* z offset */
    u8 filler1C[0x24 - 0x1C];
    u8 unk24;           /* bits 0-2: facing */
    u8 filler25[0x29 - 0x25];
    s8 unk29;
    u8 filler2A[0x34 - 0x2A];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54;           /* group */
    u8 filler55[0x20C - 0x55];
    u8 unk20C;          /* bit 0: active; bit 5: checked by objects_overlap; bit 7: by obj_push_out */
    u8 filler20D[0x216 - 0x20D];
    u8 unk216;          /* bit 5: no collision */
    u8 filler217[0x270 - 0x217];
    s16 unk270;         /* box: y offset, width, height and depth */
    u16 unk272;
    u16 unk274;
    u16 unk276;
    u8 filler278[0x284 - 0x278];
    s32 unk284;         /* box edges */
    s32 unk288;
    s32 unk28C;
    u8 filler290[0x33C - 0x290];
    u8 group33C : 7;    /* unk54 of the object obj_push_out last worked out a contact with */
    u8 bit7_33C : 1;
    u8 filler33D[0x350 - 0x33D];
    u8 unk350;
};

/* BoxObj.unk350: the side obj touches the other box on and the kind of contact. Declared with
 * u16 bit fields: with u8 ones GCC ties the masked value to the 0xF constant instead of a copy. */
struct PushBits
{
    u16 dir : 4;
    u16 kind : 2;
    u16 rest : 2;
};

/* One map cell as tile_query and tile_ptr_at return it. kindA and kindC say how the floor and the
 * top of the cell slant (4-6: they follow the position in the cell), mode is the cell's layer. */
struct Tile
{
    u8 kindA : 3;
    u8 shape : 4;
    u8 unk7 : 1;
    u8 unk8;
    u8 kindC : 4;
    u8 unk20 : 4;
    u8 unk24 : 5;
    u8 mode : 2;
    u8 unk31 : 1;
};

/* StepObj.ground26 */
struct GroundBits
{
    u8 bit0 : 1;
    u8 onTile : 1;      /* standing on the top of a cell instead of its floor */
    u8 side : 2;        /* slant of the cell it stands on (kind - 3) */
    u8 art : 2;         /* layer of the cell it stands on */
    u8 hi : 2;
} __attribute__((packed));

/* StepObj.sides25 */
struct SideBits
{
    u32 lo : 3;
    u32 sides : 4;      /* the corners the box was pushed out of (1, 2, 4, 8) */
    u32 b7 : 1;
} __attribute__((packed));

struct ByteBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

/* StepObj.w24 */
struct Word24
{
    u32 lo : 15;
    u32 mode : 2;       /* 1: bounced off a ceiling, 2: landed */
    u32 hi : 15;
};

/* A field object moved against the map by obj_step_tile_collide. Positions are fixed point,
 * 0x1000 is one map cell. */
struct StepObj
{
    u8 filler0;
    s8 link01;
    u8 flags2;          /* bits 5-7: facing */
    u8 filler3[0x0C - 0x03];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 posZB;          /* height above posZ */
    u8 filler1C[0x20 - 0x1C];
    struct Tile *tile20;
    u8 w24;
    u8 sides25;
    u8 ground26;
    u8 filler27[0x34 - 0x27];
    s32 tgtX;
    s32 tgtY;
    s32 tgtZ;
    s32 tgtZB;
    u8 filler44[0x20C - 0x44];
    u8 flags20C;
    u8 flags20D;
    u8 filler20E[0x210 - 0x20E];
    u8 flags210;
    u8 filler211[0x216 - 0x211];
    u8 flags216;
    u8 filler217[0x230 - 0x217];
    s32 savedX;
    s32 savedY;
    u8 filler238[0x23E - 0x238];
    s16 unk23E;
    u8 filler240[0x250 - 0x240];
    s32 accum250;
    u8 filler254[0x258 - 0x254];
    s32 speed258;
    s32 counter25C;
    u8 filler260[0x278 - 0x260];
    u16 boxW;           /* box used for the ceiling probes */
    u16 sizeZ;
    u16 boxH;
    u16 sizeX;          /* box used for the floor probes */
    u16 sizeY;
    u8 filler282[0x290 - 0x282];
    u8 *world;
};

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
/* tile_query's byte `adjust` is built straight in its stack slot (slot address first, then
 * the value): a BLKmode one-byte aggregate does that. */
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
struct Tile *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, ByteArg flag);
struct Tile *tile_ptr_at(u8 *world, s16 x, s16 y);
void obj_init_motion(struct StepObj *obj, s32 x, s32 y, s32 z);
u8 obj_tile_corners_check(struct StepObj *obj);
/* Per facing: the direction to push the box out to when only corner 1, 2, 4 or 8 is blocked. */
extern const u8 gTileFacingDirATable[];
extern const u8 gTileFacingDirBTable[];
extern const u8 gTileFacingDirCTable[];
extern const u8 gTileFacingDirDTable[];

/* Works out on which side the box of obj touches the box of other (bits 0-3: 1, 2, 4 or 8)
 * and how (bits 4-5: 0, 1 or 2), stores both in unk350 and returns them, or 0 when the boxes
 * do not touch. */
u32 obj_push_out(struct BoxObj *obj, struct BoxObj *other)
{
    s32 aw, ad, ah;
    u16 bw, bd, bh;
    s32 left, limX, ox, top, limY, oy, z, zd, limZ, oz;
    s32 kind, zlo, bx34, yA, yB, sum;
    u8 bits;
    u32 facing;

    if ((other->unk20C & 1) && !(other->unk216 & 0x20) && (other->unk20C & 0x80))
    {
        aw = obj->unk272;
        ad = obj->unk276;
        ah = obj->unk274;
        bw = other->unk272;
        bd = other->unk276;
        bh = other->unk274;

        left = other->unkC - (bw >> 1);
        limX = obj->unk284;
        if (left < limX)
            ox = left + bw - limX;
        else
            ox = limX + aw - left;
        if (ox >= 0)
        {
            top = other->unk10 + other->unk270;
            limY = obj->unk288;
            if (top > limY)
                oy = limY - (top - bd);
            else
                oy = top - (limY - ad);
            if (oy >= 0 && (oy != 0 || ox != 0))
            {
                z = other->unk14;
                zd = other->unk18;
                if (zd > 0 || (zd < 0 && other->unk40 < 0))
                    z += zd;
                limZ = obj->unk28C;
                if (z <= limZ)
                    oz = z + bh - limZ;
                else
                    oz = limZ + ah - z;
                if (oz >= 0)
                {
                    bits = 0;
                    kind = 0;
                    if (obj->unk29 == other->unk54)
                        kind = 2;
                    else if (ox > 0 && oy > 0)
                    {
                        zlo = obj->unk3C + obj->unk40;
                        if (zlo + ah <= z)
                            kind = 1;
                        else if (zlo >= z + bh)
                            kind = 2;
                    }

                    bx34 = other->unk34;
                    yA = obj->unk38 + obj->unk270 - ad / 2;
                    yB = other->unk38 + other->unk270 - (bd >> 1);
                    if (obj->unk34 == bx34 && yA == yB)
                    {
                        facing = ((u32)obj->unk24 << 29) >> 29;
                        if (facing <= 1)
                            bits |= 1;
                        else if (facing <= 2)
                            bits |= 8;
                        else if (facing <= 5)
                            bits |= 4;
                        else if (facing <= 6)
                            bits |= 2;
                        else
                            bits |= 1;
                    }
                    else
                    {
                        sum = (ad + bd) >> 1;
                        if (yA < yB + sum && yA > yB - sum)
                        {
                            if (obj->unk34 < other->unkC)
                                bits |= 2;
                            else
                                bits |= 8;
                        }
                        else if (yA > top - ad / 2)
                            bits |= 1;
                        else
                            bits |= 4;
                    }

                    obj->group33C = other->unk54;
                    ((struct PushBits *)&obj->unk350)->dir = bits;
                    ((struct PushBits *)&obj->unk350)->kind = kind;
                    return bits | (kind << 4);
                }
            }
        }
    }
    return 0;
}

/* Returns 1 when the boxes of obj and other overlap in x, y and z, 0 otherwise. other has to be
 * active (bits 0 and 5 of unk20C set, bit 5 of unk216 clear) and in another group than obj. */
u32 objects_overlap(struct BoxObj *obj, struct BoxObj *other)
{
    s32 aw, ad, ah, bd, bh;
    u32 bw;
    s32 left, limX, ox, top, limY, oy, z, zd, limZ, oz;

    if (!(other->unk20C & 1))
        return 0;
    if (other->unk216 & 0x20)
        return 0;
    if (!(other->unk20C & 0x20))
        return 0;
    if (obj->unk1 == other->unk54)
        return 0;

    aw = obj->unk272;
    ad = obj->unk276;
    ah = obj->unk274;
    bw = other->unk272;
    bd = other->unk276;
    bh = other->unk274;

    left = other->unkC - (bw >> 1);
    limX = obj->unk284;
    if (left < limX)
        ox = left + bw - limX;
    else
        ox = limX + aw - left;
    if (ox <= 0)
        return 0;

    top = other->unk10 + other->unk270;
    limY = obj->unk288;
    if (top > limY)
        oy = limY - (top - bd);
    else
        oy = top - (limY - ad);
    if (oy <= 0)
        return 0;

    z = other->unk14;
    zd = other->unk18;
    if (zd > 0 || (zd < 0 && other->unk40 < 0))
        z += zd;
    limZ = obj->unk28C;
    if (z <= limZ)
        oz = z + bh - limZ;
    else
        oz = limZ + ah - z;
    if (oz <= 0)
        return 0;
    return 1;
}

/*
 * Moves obj from its position toward its target height against the map: probes the cells under
 * the corners of its box for the floor (outA) and the top (outC) heights, picks the height it
 * stands on, works out its new posZ/posZB and the cell it stands on, and bounces it off a
 * ceiling (outB) when it rises into one. With flags20D bit 3 it also pushes the box out of the
 * cells its corners ended up in. cellStep != 0 skips the first checks; force runs the corner
 * check obj_tile_corners_check even without flags20D bit 5.
 */
void obj_step_tile_collide(struct StepObj *obj, u8 cellStep, u8 force)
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
    struct Tile *bestATile;
    struct Tile *bestTile;
    s32 bestB;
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
    s32 topCurExt;
    struct Tile *cell;
    s32 curX;
    s32 goalX;
    s32 z;
    s32 tz;
    s32 tzb;
    struct Tile *tile;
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
    struct { u8 raw; } __attribute__((packed)) flags;

    if (cellStep == 0)
    {
        if (!(obj->flags20C & 1))
            goto corners;
        if (obj->flags216 & 0x20)
            goto corners;
        if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
        {
            s32 x;
            s32 y;
            s32 tx;
            s32 on;

            tx = obj->tgtX;
            x = obj->posX;
            y = obj->posY;
            if (x == tx && y == obj->tgtY && obj->posZ == obj->tgtZ)
            {
                s32 zb0 = obj->posZB;

                tzb = obj->tgtZB;
                if (zb0 == tzb)
                    goto corners;
            }
            obj->tile20 = tile_query(obj->world, x, y, &surf, &lo, &hi, (u8)0, (u8)((obj->flags20D >> 3) & 1));
            on = 0;
            if (hi != -1 && obj->posZ + obj->posZB >= hi)
                on = 1;
            ((struct GroundBits *)&obj->ground26)->onTile = on;
            obj->savedX = obj->posX;
            obj->savedY = obj->posY;
            if (((struct GroundBits *)&obj->ground26)->onTile)
            {
                obj->posZB = obj->posZ + obj->posZB - hi;
                obj->posZ = hi;
            }
            else
            {
                obj->posZB = obj->posZ + obj->posZB - surf;
                obj->posZ = surf;
            }
            ((struct GroundBits *)&obj->ground26)->art = 0;
            goto corners;
        }
    }

    curX = obj->posX;
    goalX = obj->tgtX;
    z = obj->posZ;
    tz = obj->tgtZ;
    tzb = obj->tgtZB;
    if (curX != goalX || obj->posY != obj->tgtY || z != tz || obj->posZB != tzb || cellStep != 0)
    {
        bestTile = 0;
        bestB = 0x00FFFFFF;
        bestC = 0;
        kindA = 0;
        kindC = 0;
        topTgt = tz + tzb;
        topTgtExt = topTgt + obj->sizeZ;
        topCur = z + obj->posZB;
        topCurExt = topCur + obj->sizeZ;

        /* probe 0: the object's position */
        tile = tile_query(obj->world, obj->posX, obj->posY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
        candA = outA;
        if (tile->kindA > 3u)
            candA += 0x1000;
        if (obj->flags210 & 0x40)
        {
            candB = outC;
            if (outC >= 0)
            {
                u32 kind = tile->kindC;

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
        probeX = bestAX - (obj->sizeX >> 1);
        probeY = bestAY;
        tile = tile_query(obj->world, probeX, probeY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
        if (tile->kindA == 5)
            outA -= obj->sizeX >> 1;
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
        if (obj->flags210 & 0x40)
        {
            if (tile->kindC == 5)
                outC -= obj->sizeX >> 1;
            if (candA < outC && candB < outC && bestC < outC)
            {
                bestC = outC;
                bestCX = probeX;
                bestCY = probeY;
                bestTile = tile;
                kindC = 1;
                if ((u32)(bestTile->kindC - 4) <= 2)
                    candB = bestC + 0x1000;
            }
            tile_query(obj->world, obj->posX - (obj->boxW >> 1), obj->posY, &outA, &outB, &outC, (u8)0, (u8)((obj->flags20D >> 3) & 1));
            if (outB >= 0 && bestB > outB)
                bestB = outB;
        }

        /* probe 2: right edge */
        probeX = obj->posX + ((obj->sizeX >> 1) - 0x100);
        probeY = obj->posY;
        tile = tile_query(obj->world, probeX, probeY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
        if (tile->kindA == 4)
            outA = outA - ((obj->sizeX >> 1) - 0x100);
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
        if (obj->flags210 & 0x40)
        {
            if (tile->kindC == 4)
                outC = outC - ((obj->sizeX >> 1) - 0x100);
            if (candA < outC && candB < outC && bestC < outC)
            {
                bestC = outC;
                bestCX = probeX;
                bestCY = probeY;
                bestTile = tile;
                kindC = 2;
                if ((u32)(bestTile->kindC - 4) <= 2)
                    candB = bestC + 0x1000;
            }
            tile_query(obj->world, obj->posX + ((obj->boxW >> 1) - 0x100), obj->posY, &outA, &outB, &outC, (u8)0, (u8)((obj->flags20D >> 3) & 1));
            if (outB >= 0 && bestB > outB)
                bestB = outB;
        }

        /* the cell at the back edge */
        cell = tile_ptr_at(obj->world, (obj->posX & ~0xFFF) / 0x1000, ((obj->posY - (obj->sizeY - 0x100)) & ~0xFFF) / 0x1000);

        {
            s32 modeA;
            s32 modeB;

            /* probe 3: back left corner */
            modeA = 0;
            probeX = obj->posX - (obj->sizeX >> 1);
            probeY = obj->posY - (obj->sizeY - 0x100);
            tile = tile_query(obj->world, probeX, probeY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
            if (tile->mode != 0 && (tile->kindA != 3 || tile->shape != 8 || tile->kindC != 3))
                modeA = tile->mode;
            if (tile->kindA == 5)
                outA -= obj->sizeX >> 1;
            else if (tile->kindA == 4)
            {
                outA += obj->sizeX >> 1;
                if (cell->kindA != 4 && cell->kindC != 4)
                    outA &= 0xFFFFF000;
            }
            else if (tile->kindA == 6)
                outA = outA - (obj->sizeY - 0x100);
            if (candA < outA && candB <= outA && bestA < outA)
            {
                bestA = outA;
                bestAX = probeX;
                bestAY = probeY;
                bestATile = tile;
                kindA = 3;
            }
            if (obj->flags210 & 0x40)
            {
                if (tile->kindC == 5)
                    outC -= obj->sizeX >> 1;
                else if (tile->kindC == 4)
                {
                    outC += obj->sizeX >> 1;
                    if (cell->kindA != 4 && cell->kindC != 4)
                        outC &= 0xFFFFF000;
                }
                else if (tile->kindC == 6)
                    outC = outC - (obj->sizeY - 0x100);
                if (candA < outC && candB < outC && bestC < outC)
                {
                    bestC = outC;
                    bestCX = probeX;
                    bestCY = probeY;
                    bestTile = tile;
                    kindC = 3;
                }
                tile_query(obj->world, obj->posX - (obj->boxW >> 1), obj->posY - (obj->boxH - 0x100), &outA, &outB, &outC, (u8)0, (u8)((obj->flags20D >> 3) & 1));
                if (outB >= 0 && bestB > outB)
                    bestB = outB;
            }

            /* probe 4: back right corner */
            modeB = 0;
            probeX = obj->posX + ((obj->sizeX >> 1) - 0x100);
            probeY = obj->posY - (obj->sizeY - 0x100);
            tile = tile_query(obj->world, probeX, probeY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
            if (tile->mode != 0 && (tile->kindA != 3 || tile->shape != 8 || tile->kindC != 3))
                modeB = tile->mode;
            adj = 0;
            if (tile->kindA == 4)
                outA = outA - ((obj->sizeX >> 1) - 0x100);
            else if (tile->kindA == 5)
            {
                outA = outA + ((obj->sizeX >> 1) - 0x100);
                if (modeA & modeB)
                    adj = 0x1000;
            }
            else if (tile->kindA == 6)
                outA = outA - (obj->sizeY - 0x100);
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
            if (obj->flags210 & 0x40)
            {
                adj = 0;
                if (tile->kindC == 4)
                    outC = outC - ((obj->sizeX >> 1) - 0x100);
                else if (tile->kindC == 5)
                {
                    s32 half = (obj->sizeX >> 1) - 0x100;

                    if ((outC & 0xFFF) != 0 && 0x1000 - (outC & 0xFFF) > half)
                    {
                        outC += half;
                        if (modeA & modeB)
                            adj = 0x1000;
                    }
                }
                else if (tile->kindC == 6)
                    outC = outC - (obj->sizeY - 0x100);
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
                tile_query(obj->world, obj->posX + ((obj->boxW >> 1) - 0x100), obj->posY - (obj->boxH - 0x100), &outA, &outB, &outC, (u8)0, (u8)((obj->flags20D >> 3) & 1));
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
            if ((obj->flags20D & 8) && bestB > 0)
            {
                if (topTgtExt < bestB + 0x800 && topCurExt > bestB)
                {
                    topLim = bestB - obj->sizeZ;
                    found = 1;
                    if (obj->counter25C >= 0 && obj->speed258 > 0)
                        obj->speed258 = -obj->speed258;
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
        if (bestTile->mode & ((struct GroundBits *)&obj->ground26)->art)
            topExt = obj->unk23E;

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
            u32 kind = bestTile->kindC;

            if (kind - 4 <= 2 && bestTile->shape != 2)
            {
                ((struct GroundBits *)&obj->ground26)->side = kind - 3;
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
                        tile_query(obj->world, obj->posX - (obj->sizeX >> 1), obj->posY, &outA, &outB, &outC, (u8)kindC, (u8)((obj->flags20D >> 3) & 1));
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
                        tile_query(obj->world, obj->posX + ((obj->sizeX >> 1) - 0x100), obj->posY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
                        bestC = outC;
                    }
                    break;
                case 3:
                    if (bestTile->kindC == 4 || bestTile->kindC == 5)
                    {
                        tile = tile_query(obj->world, obj->posX, obj->posY - (obj->sizeY - 0x100), &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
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
                        tile = tile_query(obj->world, obj->posX - (obj->sizeX >> 1), obj->posY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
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
                        tile = tile_query(obj->world, obj->posX, obj->posY - (obj->sizeY - 0x100), &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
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
                        tile = tile_query(obj->world, obj->posX + ((obj->sizeX >> 1) - 0x100), obj->posY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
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
                ((struct GroundBits *)&obj->ground26)->side = 0;

            zb = topLim - bestC;
            if (obj->flags20D & 0x40)
                lim = obj->unk23E + 0x100;
            else
                lim = 0;
            if (cellStep == 0 && obj->posZB <= 0 && zb <= lim
                && ((obj->flags20D & 8) || (obj->tgtZB == 0 && (bestTile->mode & ((struct GroundBits *)&obj->ground26)->art))))
                zb = 0;
            if (zb > 0 && obj->posZB == 0 && -obj->speed258 >= zb && (obj->flags20D & 0x40))
                zb = 0;
            obj->posZB = zb;
            obj->posZ = bestC;
            ((struct GroundBits *)&obj->ground26)->onTile = 1;
            obj->savedX = bestCX;
            obj->savedY = bestCY;
            obj->tile20 = bestTile;
            if (((((struct ByteBits *)&obj->flags20D)->b5 ^ 1) | ((struct ByteBits *)&obj->flags210)->b0) == 0
                || bestTile->mode == 0 || bestTile->kindA == 3 || bestTile->kindC == 3 || bestTile->shape == 8)
                ((struct GroundBits *)&obj->ground26)->art = 0;
            else
                ((struct GroundBits *)&obj->ground26)->art = bestTile->mode;
        }
        else
        {
            /* stand on the floor height */
            u32 kind = bestATile->kindA;

            if (kind - 4 <= 2 && bestATile->shape != 2)
            {
                ((struct GroundBits *)&obj->ground26)->side = kind - 3;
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
                        tile_query(obj->world, obj->posX - (obj->sizeX >> 1), obj->posY, &outA, &outB, &outC, (u8)kindA, (u8)((obj->flags20D >> 3) & 1));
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
                        tile_query(obj->world, obj->posX + ((obj->sizeX >> 1) - 0x100), obj->posY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
                        bestA = outA;
                    }
                    break;
                case 3:
                    if (bestATile->kindA == 4 || bestATile->kindA == 5)
                    {
                        tile = tile_query(obj->world, obj->posX, obj->posY - (obj->sizeY - 0x100), &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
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
                        tile_query(obj->world, obj->posX - (obj->sizeX >> 1), obj->posY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
                        bestA = outA;
                    }
                    break;
                case 4:
                    if (bestATile->kindA == 4 || bestATile->kindA == 5)
                    {
                        tile = tile_query(obj->world, obj->posX, obj->posY - (obj->sizeY - 0x100), &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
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
                        tile_query(obj->world, obj->posX + ((obj->sizeX >> 1) - 0x100), obj->posY, &outA, &outB, &outC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
                        bestA = outA;
                    }
                    break;
                }
            }
            else
                ((struct GroundBits *)&obj->ground26)->side = 0;

            zb = topLim - bestA;
            if (obj->flags20D & 0x40)
                lim = obj->unk23E + 0x100;
            else
                lim = 0;
            if (cellStep == 0 && obj->posZB <= 0 && zb <= lim
                && ((obj->flags20D & 8) || (obj->tgtZB == 0 && (bestATile->mode & ((struct GroundBits *)&obj->ground26)->art))))
                zb = 0;
            if (zb > 0 && obj->posZB == 0 && -obj->speed258 >= zb && (obj->flags20D & 0x40))
                zb = 0;
            obj->posZB = zb;
            obj->posZ = bestA;
            if (bestA + zb < 0)
            {
                obj->posZB = 0;
                obj->posZ = 0;
            }
            ((struct GroundBits *)&obj->ground26)->onTile = 0;
            obj->savedX = bestAX;
            obj->savedY = bestAY;
            obj->tile20 = bestATile;
            if (((((struct ByteBits *)&obj->flags20D)->b5 ^ 1) | ((struct ByteBits *)&obj->flags210)->b0) == 0
                || bestATile->mode == 0 || bestATile->kindA == 3 || bestATile->kindC == 3 || bestATile->shape == 8)
                ((struct GroundBits *)&obj->ground26)->art = 0;
            else
                ((struct GroundBits *)&obj->ground26)->art = bestATile->mode;
        }

        if (obj->counter25C >= 0)
            obj->accum250 += obj->tgtZ - obj->posZ;
        if (found)
            ((struct Word24 *)&obj->w24)->mode = 1;
        else if (obj->posZB == 0)
            ((struct Word24 *)&obj->w24)->mode = 2;
    }

    if (obj->posZB > 0 && obj->counter25C == -1 && (obj->flags20D & 0x40) && obj->link01 == -1 && cellStep == 0)
    {
        if (obj->posZB <= obj->unk23E && ((struct GroundBits *)&obj->ground26)->art)
            obj->posZB = 0;
        else
            obj_init_motion(obj, 0, -1, obj->unk23E);
    }

corners:
    if (cellStep == 0 && ((obj->flags20D & 0x20) || force) && !(obj->flags210 & 1) && obj_tile_corners_check(obj))
    {
        obj->posZ += obj->posZB;
        obj->posZB = 0;
        obj->counter25C = -1;
    }
    if (force && (obj->flags20D & 0x40) && obj->posZB > 0 && obj->counter25C >= 0)
    {
        obj->posZB = 0;
        obj->counter25C = -1;
    }

    /* push the box out of the cells its corners stand in */
    flags.raw = obj->flags20D;
    if (flags.raw & 8)
    {
        s32 zb2 = obj->posZB;
        s32 tzb2 = obj->tgtZB;
        s32 top;

        if (zb2 == 0 && tzb2 == 0)
            return;
        top = obj->posZ + zb2;
        if (top < obj->tgtZ + tzb2)
        {
            s32 pxLo;
            s32 pxHi;
            s32 pyLo;
            s32 pyHi;
            u16 edgeHits;
            u32 slope;
            u16 slopeHits;
            u8 hits;
            struct Tile *tile0;
            struct Tile *tile1;
            struct Tile *tile2;
            struct Tile *tile3;
            s32 h;
            s32 x;
            s32 y;
            u32 half;
            u8 dir;
            s32 lift;

            half = obj->boxW >> 1;
            pxLo = obj->posX - half;
            pxHi = (obj->posX + (half - 0x100) + 0xFF) & 0xFFFFFF00;
            pyLo = obj->posY - (obj->boxH - 0x100);
            pyHi = (obj->posY + 0xFF) & 0xFFFFFF00;
            h = top;
            if (h < 0)
                h = 0;
            edgeHits = 0;
            slope = 0;
            slopeHits = 0;
            hits = 0;

            /* corner 1: front left */
            tile0 = tile_query(obj->world, pxLo, pyLo, &cA, &cB, &cC, (u8)1, (u8)((flags.raw >> 3) & 1));
            if (((obj->ground26 & 0xC) >> 2) == 0 && !(tile0->mode & ((struct GroundBits *)&obj->ground26)->art))
            {
                if (tile0->kindA > 3u)
                    cA = (cA + 0x1000) & 0xFFFFF000;
                if ((u32)(tile0->kindC - 4) <= 2)
                    cC = (cC + 0x1000) & 0xFFFFF000;
            }
            if (h > 0 && h < cA)
            {
                lift = 0;
                if (tile0->mode != 0)
                {
                    if (((struct GroundBits *)&obj->ground26)->art & tile0->mode)
                        lift = 0x1000;
                    else if (tile0->kindA == 5 || tile0->kindA == 6)
                        slopeHits |= 1;
                }
                if (cA >= h + lift)
                    hits |= 1;
            }
            else if (h >= cB && h < cC)
            {
                lift = 0;
                if (tile0->mode != 0)
                {
                    if (((struct GroundBits *)&obj->ground26)->art & tile0->mode)
                        lift = 0x1000;
                    else if (tile0->kindC == 5 || tile0->kindC == 6)
                        slopeHits |= 1;
                }
                else if (tile0->kindC == 14)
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
                tile1 = tile_query(obj->world, pxHi, pyLo, &cA, &cB, &cC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
                if (((obj->ground26 & 0xC) >> 2) == 0 && !(tile1->mode & ((struct GroundBits *)&obj->ground26)->art))
                {
                    if (tile1->kindA > 3u)
                        cA = (cA + 0x1000) & 0xFFFFF000;
                    if ((u32)(tile1->kindC - 4) <= 2)
                        cC = (cC + 0x1000) & 0xFFFFF000;
                }
                if (h > 0 && h < cA)
                {
                    lift = 0;
                    if (tile1->mode != 0)
                    {
                        if (((struct GroundBits *)&obj->ground26)->art & tile1->mode)
                            lift = 0x1000;
                        else if (tile1->kindA == 4 || tile1->kindA == 6)
                            slopeHits |= 2;
                    }
                    if (cA >= h + lift)
                        hits |= 2;
                }
                else if (h >= cB && h < cC)
                {
                    lift = 0;
                    if (tile1->mode != 0)
                    {
                        if (((struct GroundBits *)&obj->ground26)->art & tile1->mode)
                            lift = 0x1000;
                        else if (tile1->kindC == 4 || tile1->kindC == 6)
                            slopeHits |= 2;
                    }
                    else if (tile1->kindC == 12)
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
                    tile2 = tile_query(obj->world, pxLo, pyHi, &cA, &cB, &cC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
                    if (((obj->ground26 & 0xC) >> 2) == 0 && !(tile2->mode & ((struct GroundBits *)&obj->ground26)->art))
                    {
                        if (tile2->kindA > 3u)
                            cA = (cA + 0x1000) & 0xFFFFF000;
                        if ((u32)(tile2->kindC - 4) <= 2)
                            cC = (cC + 0x1000) & 0xFFFFF000;
                    }
                    if (h > 0 && h < cA)
                    {
                        lift = 0;
                        if (tile2->mode != 0)
                        {
                            if (((struct GroundBits *)&obj->ground26)->art & tile2->mode)
                                lift = 0x1000;
                            else if (tile2->kindA == 5 || tile2->kindA == 6)
                                slopeHits |= 4;
                        }
                        if (cA >= h + lift)
                            hits |= 4;
                    }
                    else if (h >= cB && h < cC)
                    {
                        lift = 0;
                        if (tile2->mode != 0)
                        {
                            if (((struct GroundBits *)&obj->ground26)->art & tile2->mode)
                                lift = 0x1000;
                            else if (tile2->kindC == 5 || tile2->kindC == 6)
                                slopeHits |= 4;
                        }
                        else if (tile2->kindC == 15)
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
                        tile3 = tile_query(obj->world, pxHi, pyHi, &cA, &cB, &cC, (u8)1, (u8)((obj->flags20D >> 3) & 1));
                        if (((obj->ground26 & 0xC) >> 2) == 0 && !(tile3->mode & ((struct GroundBits *)&obj->ground26)->art))
                        {
                            if (tile3->kindA > 3u)
                                cA = (cA + 0x1000) & 0xFFFFF000;
                            if ((u32)(tile3->kindC - 4) <= 2)
                                cC = (cC + 0x1000) & 0xFFFFF000;
                        }
                        if (h > 0 && h < cA)
                        {
                            lift = 0;
                            if (tile3->mode != 0)
                            {
                                if (((struct GroundBits *)&obj->ground26)->art & tile3->mode)
                                    lift = 0x1000;
                                else if (tile3->kindA == 4 || tile3->kindA == 6)
                                    slopeHits |= 8;
                            }
                            if (cA >= h + lift)
                                hits |= 8;
                        }
                        else if (h >= cB && h < cC)
                        {
                            lift = 0;
                            if (tile3->mode != 0)
                            {
                                if (((struct GroundBits *)&obj->ground26)->art & tile3->mode)
                                    lift = 0x1000;
                                else if (tile3->kindC == 4 || tile3->kindC == 6)
                                    slopeHits |= 8;
                            }
                            else if (tile3->kindC == 13)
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
                        dir = gTileFacingDirATable[obj->flags2 >> 5];
                    if (hits & 2)
                        dir = gTileFacingDirBTable[obj->flags2 >> 5];
                    if (hits & 4)
                        dir = gTileFacingDirCTable[obj->flags2 >> 5];
                    if (hits & 8)
                        dir = gTileFacingDirDTable[obj->flags2 >> 5];
                }

                if (dir & 1)
                {
                    y = (pyLo + 0x1000) & 0xFFFFF000;
                    if (((edgeHits & 1) && tile0->kindC == 8) || ((edgeHits & 2) && tile1->kindC == 8))
                        y -= 0x800;
                    else if ((edgeHits & 1) && tile0->kindC == 14)
                        y -= pxLo & 0xFFF;
                    else if ((edgeHits & 2) && tile1->kindC == 12)
                        y = y - (0x1000 - (pxHi & 0xFFF));
                    obj->posY = y + (obj->boxH - 0x100);
                }
                else if (dir & 4)
                {
                    y = pyHi & 0xFFFFF000;
                    if (((edgeHits & 4) && tile2->kindC == 9) || ((edgeHits & 8) && tile3->kindC == 9))
                        y += 0x800;
                    else if ((edgeHits & 4) && tile2->kindC == 15)
                        y += pxLo & 0xFFF;
                    else if ((edgeHits & 8) && tile3->kindC == 13)
                        y = y + (0x1000 - (pxHi & 0xFFF));
                    obj->posY = y - 0x100;
                }

                if (dir & 8)
                {
                    x = (pxLo + 0x1000) & 0xFFFFF000;
                    if (((edgeHits & 1) && tile0->kindC == 11) || ((edgeHits & 4) && tile2->kindC == 11))
                        x -= 0x800;
                    else if ((edgeHits & 1) && tile0->kindC == 14)
                        x -= pyLo & 0xFFF;
                    else if ((edgeHits & 4) && tile2->kindC == 15)
                        x = x - (0x1000 - (pyHi & 0xFFF));
                    obj->posX = x + (obj->boxW >> 1);
                }
                else if (dir & 2)
                {
                    x = pxHi & 0xFFFFF000;
                    if (((edgeHits & 2) && tile1->kindC == 10) || ((edgeHits & 8) && tile3->kindC == 10))
                        x += 0x800;
                    else if ((edgeHits & 2) && tile1->kindC == 12)
                        x += pyLo & 0xFFF;
                    else if ((edgeHits & 8) && tile3->kindC == 13)
                        x = x + (0x1000 - (pyHi & 0xFFF));
                    obj->posX = x - (obj->boxW >> 1);
                }

                ((struct SideBits *)&obj->sides25)->sides |= hits;
            }
        }
    }
}
