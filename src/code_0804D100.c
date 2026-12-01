#include "global.h"

struct TileObj
{
    u8 unk0;
    u8 unk1;
    u8 unk2;
    u8 filler3[0x8 - 0x3];
    s32 unk8;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    u8 unk24;
    u8 unk25;
    u8 filler26[0x28 - 0x26];
    u16 unk28; /* projectile: distance moved per frame */
    s16 unk2A; /* projectile: x velocity (added to unk8) */
    s16 unk2C; /* projectile: y velocity (added to unkC) */
    u16 unk2E; /* projectile: distance travelled so far */
    u16 unk30; /* projectile: range; removed once unk2E passes it */
    u16 unk32;
    s32 unk34;
    s32 unk38;
    u8 filler3C[0x3E - 0x3C];
    s8 unk3E; /* first animation frame to show (wrapped to the animation's frame count) */
    u8 filler3F[0x40 - 0x3F];
    u8 *unk40; /* the map it stands on (tile_ptr_at) */
    u8 *unk44; /* the object's sprite (see SPRITE_FRAME_COUNT / SPRITE_ANIM) */
    void *unk48;
    u8 unk4C;
    u8 filler4D[0x54 - 0x4D];
    u8 unk54;
    u8 filler55[0x20C - 0x55];
    u8 unk20C;
    u8 unk20D;
    u8 unk20E;
    u8 unk20F;
    u8 unk210;
    u8 filler211[0x216 - 0x211];
    u8 unk216;
    u8 filler217[0x242 - 0x217];
    s16 unk242;
    s16 unk244;
    u8 filler246[0x270 - 0x246];
    s16 unk270;
    u16 unk272;
    u16 unk274;
    u16 unk276;
    u16 unk278;
    u16 unk27A;
    u16 unk27C;     /* depth of its box in y (8.8) */
    u8 filler27E[0x290 - 0x27E];
    u8 *layer290;   /* the map its tiles are read from (tile_ptr_at / tile_query) */
    u8 *unk294;
    u8 filler298[0x33C - 0x298];
    u8 unk33C;
    u8 filler33D;
    u8 unk33E;
    u8 filler33F[0x342 - 0x33F];
    u8 unk342;
    u8 filler343;
    struct TileObj *unk344;
    s32 unk348;
    s32 unk34C;
    u8 unk350;
    u8 filler351;
    u8 unk352;
    u8 filler353[0x35B - 0x353];
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    u8 *unk368;
};

/* TileObj.unk0: bit 6 set when the object has a real sprite; bits 3-5 its kind
   (kind - 2 indexes gAttachedSpriteProtoTable). TileObj.unk1 bits 3-5: its facing. */
#define TILE_OBJ_HAS_SPRITE 0x40

/* Bits 3-6 of a map tile's first byte (tile_ptr_at): the tile's kind. */
#define TILE_KIND_MASK 0x78

/* Byte offsets in a sprite object (as set by obj_load_record). */
#define SPRITE_ANIM 0x21        /* animation record loaded */
#define SPRITE_FRAME_COUNT 0x25 /* frames in that animation */

/* gFrameAttrTable row for eight directions with mirrored ones sharing frames
   (see obj_set_cell_coord): frame in bits 0-6, drawn flipped in bit 7. */
#define FRAME_ATTR_8DIR_MIRRORED 0x20

struct SpriteFlags11
{
    u8 filler0[0x11];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct SpriteFlags12
{
    u8 filler0[0x12];
    u8 lo1 : 1;
    u8 mode : 2;
    u8 hi5 : 5;
};

struct SpriteFlags1F
{
    u8 filler0[0x1F];
    u8 lo2 : 2;
    u8 hi6 : 6;
};

struct ObjFlags0
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct SpriteFlags16
{
    u8 filler0[0x16];
    u8 lo7 : 7;
    u8 bit7 : 1;
};

/* An attached sprite object's first halfword (TileObj.unk0 and unk1, see obj_init_from_table). */
struct AttachedObjHead
{
    u32 lo3 : 3;
    u32 kind : 3;   /* kind - 2 indexes the gAttachedSprite tables */
    u32 active : 1; /* TILE_OBJ_HAS_SPRITE */
    u32 prio : 4;
    u32 facing : 3;
    u32 bit14 : 1;
    u32 flip : 1;
    u8 unk2;
    u8 filler3[0x8 - 0x3];
};

/* The fields of an attached sprite object that TileObj lays out for the bigger objects. */
struct AttachedObjBox
{
    u8 filler0[0x24];
    s32 z0;    /* start z (unk20 is unk14 at the start too) */
    u8 filler28[0x32 - 0x28];
    u16 unk32; /* box sizes (8.8), from a gPartShapeRow00 row */
    u16 unk34;
    u16 unk36;
    u16 unk38;
    u16 unk3A;
    u16 unk3C;
};

/* TileObj.unk368 (obj_scan_contacts) */
struct ContactSprite
{
    u8 unk0;
    u8 unk1;
    u8 filler2[0x10 - 0x2];
    u8 unk10[3];
    s8 unk13;
    u8 filler14[0x16 - 0x14];
    u8 lo7_16 : 7;
    u8 bit7_16 : 1;
};

/* TileObj.unk20C bits 1-3 */
struct ObjKind20C
{
    u8 bit0 : 1;
    u8 kind : 3;
    u8 hi4 : 4;
};

/* TileObj.unk33C (obj_scan_contacts): the contact's unk54 in bits 0-6; bit 7 set when it was
   reached through the unk344 link of the listed object. */
struct ContactBits
{
    u8 id : 7;
    u8 linked : 1;
};

/* TileObj.unk1 (resolve_obj_overlap): its facing in bits 3-5; with bit 7 set it is pushed
   back out of the solid objects it runs into. */
struct ObjFlags1
{
    u8 filler0;
    u8 lo3 : 3;
    u8 facing : 3;
    u8 bit6 : 1;
    u8 solid : 1;
} __attribute__((packed));

/* resolve_obj_overlap: the contact it records on its owner (TileObj.unk48), see ContactBits. */
struct OwnerContact
{
    u8 filler0[0x33C];
    u8 id : 7;
    u8 linked : 1;
} __attribute__((packed));

/* resolve_obj_overlap: a projectile's unk2 holds the sides it hit in bits 0-3. */
struct HitBits2
{
    u8 filler0[2];
    u8 hit : 4;
    u8 hi4 : 4;
} __attribute__((packed));

/* resolve_obj_overlap: TileObj.unk24 bits 3-6, the sides the object was hit from. */
struct PushBits24
{
    u32 lo3 : 3;
    u32 push : 4;
    u32 hi1 : 1;
} __attribute__((packed));

/* TileObj.unk350: bits 0-3 the sides hit, bit 6 set once a hit is recorded. */
struct HitBits350
{
    u8 hit : 4;
    u8 hi4 : 4;
} __attribute__((packed));

/* A map cell as tile_query returns it, read as one word (heights in 1/16 tiles). */
struct ProbeTile
{
    u32 kindA : 3;
    u32 kind : 4;   /* TILE_KIND_MASK */
    u32 high : 1;
    u32 floor : 4;
    u32 height : 4;
    u32 slope : 4;
    u32 top : 4;
    u32 unk24 : 5;
    u32 unk29 : 2;
    u32 doubled : 1;
};

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
// tile_query's byte `adjust` is built straight in its stack slot (slot address first, then
// the value): a BLKmode one-byte aggregate does that (see src/code_08171CAC.c).
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
u8 *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, ByteArg flag);
u32 tile_ptr_at(u8 *obj, s16 x, s16 y);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
void obj_queue_update(void *sprite);
extern const u16 gAttachedSpriteProtoTable[];
extern const u8 gFrameAttrTable[];
void resolve_obj_overlap();
u32 obj_snap_to_tile_walls(struct TileObj *obj);
void sweep_obj_motion(struct TileObj *obj);
void obj_release_oam(void *obj);

/* Returns 1 when the object (with unk54 0 and flags35B bit 3 set) stands on a map tile of kind 0x18,
   either the one at its spot (unk34, unk38) or the one at the far edge of its box (unk38 - unk27C).
   Positions are 8.8 and tiles 16 px, so / 0x1000 gives tile coordinates. */
s32 obj_on_tile_18(struct TileObj *obj)
{
    u8 **map;
    u8 *layer;
    u8 *tile;

    if (obj->unk54 != 0)
        return 0;
    if ((obj->flags35B & 8) == 0)
        return 0;
    map = &obj->layer290;
    layer = *map;
    tile = (u8 *)tile_ptr_at(layer, (s16)(obj->unk34 / 0x1000), (s16)(obj->unk38 / 0x1000));
    if ((*tile & TILE_KIND_MASK) == 0x18)
        return 1;
    tile = (u8 *)tile_ptr_at(*map, (s16)(obj->unk34 / 0x1000), (s16)((obj->unk38 - obj->unk27C) / 0x1000));
    if ((*tile & TILE_KIND_MASK) != 0x18)
        return 0;
    return 1;
}

/* Returns 1 when the object would hit a tile at one of the four corners of its footprint at its
 * current height (the base and top of its box, the footprint's width and depth), else 0. */
u32 obj_tile_corners_check(struct TileObj *obj)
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

    width = obj->unk278;
    leftX = obj->unkC - (width >> 1);
    rightX = leftX + (width - 0x100);
    backY = obj->unk10 - (obj->unk27C - 0x100);
    frontY = obj->unk10;
    base = obj->unk14 + obj->unk18;
    if (base < 0)
        base = 0;
    top = obj->unk27A + base;

    tile_query(obj->layer290, leftX, backY, &outA, &outB, &outC, (u8)1, (u8)1);
    if (base < outA)
        return 1;
    if (base < outC && top >= outB)
        return 1;

    tile_query(obj->layer290, rightX, backY, &outA, &outB, &outC, (u8)1, (u8)1);
    if (base < outA)
        return 1;
    if (base < outC && top >= outB)
        return 1;

    tile_query(obj->layer290, leftX, frontY, &outA, &outB, &outC, (u8)1, (u8)1);
    if (base < outA)
        return 1;
    if (base < outC && top >= outB)
        return 1;

    tile_query(obj->layer290, rightX, frontY, &outA, &outB, &outC, (u8)1, (u8)1);
    if (base < outA)
        return 1;
    if (base < outC && top >= outB)
        return 1;
    return 0;
}

NONMATCH("asm/code_0804D100/snap_to_tile_edge.s", s32 snap_to_tile_edge(struct TileObj *obj))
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
    u32 move;
    u32 nibble;
    u32 bit;
    u32 left;
    u8 dirs;

    move = obj->unk25;
    if ((0x78 & obj->unk25) == 0)
        return -1;
    if ((0x78 & obj->unk4C) != 0)
        return -1;
    if (obj->unk242 != 0 && obj->unk244 != 0)
        return -1;

    bit = 1;
    left = 4;
    dirs = ((move << 25) >> 28) & bit;
    nibble = (move << 25) >> 28;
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
    zTop = obj->unk14 + obj->unk18;
    top = obj->unk27A + zTop;

    if (obj->unk242 != 0)
    {
        s32 y;

        if (obj->unk34C != obj->unk10)
            return -1;
        if (obj->unk242 < 0)
        {
            probeX = obj->unk348 - (obj->unk278 >> 1);
        }
        else
        {
            s32 x = obj->unk348 - 0x100;

            probeX = (x + (obj->unk278 >> 1) + 0xFF) & 0xFFFFFF00;
        }

        y = obj->unk34C;
        y += 0x100;
        probeY = y - obj->unk27C;
        snapY = ((y + 0xFF) & 0xFFFFFF00) - 0x100;

        tile_query(obj->layer290, probeX, probeY, &outA, &outB, &outC, (u8)1, (u8)((obj->unk20D >> 3) & 1));
        if (zTop < outA || (outB >= 0 && top > outB && zTop < outC)
            || ((obj->unk20D & 0x20) != 0 && zTop > outA && zTop != outC))
            hits = 1;

        tile_query(obj->layer290, probeX, snapY, &outA, &outB, &outC, (u8)1, (u8)((obj->unk20D >> 3) & 1));
        if (zTop < outA || (outB >= 0 && top > outB && zTop < outC)
            || ((obj->unk20D & 0x20) != 0 && zTop > outA && zTop != outC))
            hits |= 8;

        if (hits == 1)
        {
            obj->unk10 = (obj->unk10 + 0x100) & 0xFFFFFF00;
            return 4;
        }
        if (hits != 8)
            return -1;
        obj->unk10 = ((obj->unk10 + 0xFF) & 0xFFFFFF00) - 0x100;
        return 0;
    }

    if (obj->unk244 == 0)
        return -1;
    if (obj->unk348 != obj->unkC)
        return -1;
    if (obj->unk244 > 0)
        edgeY = obj->unk10 + 0x100;
    else
        edgeY = obj->unk10 - obj->unk27C;
    {
        s32 x;

        w = obj->unk278;
        x = obj->unkC - (w >> 1);
        posX = obj->unkC;
        snapX = (x + w + 0xFF) & 0xFFFFFF00;

        tile_query(obj->layer290, x, edgeY, &outA, &outB, &outC, (u8)1, (u8)((obj->unk20D >> 3) & 1));
    }
    if (zTop < outA || (outB >= 0 && top > outB && zTop < outC)
        || ((obj->unk20D & 0x20) != 0 && zTop > outA && zTop != outC))
        hits = 1;

    tile_query(obj->layer290, posX - 0x100, edgeY, &outA, &outB, &outC, (u8)1, (u8)((obj->unk20D >> 3) & 1));
    if (zTop < outA || (outB >= 0 && top > outB && zTop < outC)
        || ((obj->unk20D & 0x20) != 0 && zTop > outA && zTop != outC))
        hits |= 2;

    tile_query(obj->layer290, posX, edgeY, &outA, &outB, &outC, (u8)1, (u8)((obj->unk20D >> 3) & 1));
    if (zTop < outA || (outB >= 0 && top > outB && zTop < outC)
        || ((obj->unk20D & 0x20) != 0 && zTop > outA && zTop != outC))
        hits |= 4;

    tile_query(obj->layer290, snapX, edgeY, &outA, &outB, &outC, (u8)1, (u8)((obj->unk20D >> 3) & 1));
    if (zTop < outA || (outB >= 0 && top > outB && zTop < outC)
        || ((obj->unk20D & 0x20) != 0 && zTop > outA && zTop != outC))
        hits |= 8;

    if (hits == 1)
    {
        obj->unkC = (obj->unkC + 0x200) & 0xFFFFFE00;
        return 2;
    }
    if (hits != 8)
        return -1;
    obj->unkC = (obj->unkC - 0x100) & 0xFFFFFE00;
    return 6;
}
END_NONMATCH

/* TileObj.unk350 as u32 bit fields: bits 0-3 the sides hit (see HitBits350). */
struct HitBits350W
{
    u32 hit : 4;
    u32 hi4 : 4;
} __attribute__((packed));

/* A flag byte read bit by bit. */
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

/* find_obj_contact: per mode two boxes (rows mode * 2 and mode * 2 + 1), per direction
   (dir * 4) the x0, x1, y0, y1 offsets from the object's position. */
extern const s16 gBoxOffsetTable[][32];
extern const u8 gDirBits23b8[];
extern const u8 gDirBits23c0[];

/* Looks through the objects in list for one that touches obj's contact boxes (A for the first
   box set, B for the second, both from gBoxOffsetTable) within the z range of obj. Mode 0 is the
   push test: it sets the push bits of obj and of the object it touches; mode 1 is the contact
   test. Stops with 1 when a touched object asks to stop the search, else returns 0. */
u32 find_obj_contact(struct TileObj *obj, u32 mode, struct TileObj **list, u32 count)
{
    s32 zMax;
    s32 zMin;
    s32 aLeft;
    s32 bLeft;
    s32 aRight;
    s32 bRight;
    s32 aTop;
    s32 bTop;
    s32 aBottom;
    s32 bBottom;
    s32 remaining;
    s32 depth;
    s32 baseZ;
    s32 curZ;
    struct TileObj *cur;
    struct TileObj *child;

    if (mode != 1
        && !((obj->flags35B & 8) && obj->unk294[0x23] > 2 && obj->unk294[0x23] <= 4)
        && !(obj->unk294[0x23] == 3 || obj->unk294[0x23] == 4))
        return 0;
    if (mode == 0)
    {
        if (obj->flags35B & 8)
        {
            switch (obj->unk294[0x23])
            {
            case 3:
                zMax = 0x1800;
                zMin = 0x100;
                break;
            case 4:
                zMax = 0x1000;
                zMin = 0;
                break;
            }
        }
        else
        {
            switch (obj->unk294[0x23])
            {
            case 3:
                zMax = 0x2800;
                zMin = 0x1000;
                break;
            case 4:
                zMax = 0x1000;
                zMin = 0;
                break;
            }
        }
    }
    else if (obj->flags35B & 8)
    {
        zMax = 0x1000;
        zMin = 0x100;
    }
    else
    {
        zMax = 0x2000;
        zMin = 0x100;
    }

    aLeft = obj->unkC + gBoxOffsetTable[mode * 2][((struct PushBits24 *)&obj->unk24)->lo3 * 4 + 0];
    aRight = obj->unkC + gBoxOffsetTable[mode * 2][((struct PushBits24 *)&obj->unk24)->lo3 * 4 + 1];
    aTop = obj->unk10 + gBoxOffsetTable[mode * 2][((struct PushBits24 *)&obj->unk24)->lo3 * 4 + 2];
    aBottom = obj->unk10 + gBoxOffsetTable[mode * 2][((struct PushBits24 *)&obj->unk24)->lo3 * 4 + 3];
    bLeft = obj->unkC + gBoxOffsetTable[mode * 2 + 1][((struct PushBits24 *)&obj->unk24)->lo3 * 4 + 0];
    bRight = obj->unkC + gBoxOffsetTable[mode * 2 + 1][((struct PushBits24 *)&obj->unk24)->lo3 * 4 + 1];
    bTop = obj->unk10 + gBoxOffsetTable[mode * 2 + 1][((struct PushBits24 *)&obj->unk24)->lo3 * 4 + 2];
    bBottom = obj->unk10 + gBoxOffsetTable[mode * 2 + 1][((struct PushBits24 *)&obj->unk24)->lo3 * 4 + 3];
    baseZ = obj->unk14 + obj->unk18;
    zMax += baseZ;
    zMin += baseZ;

    for (remaining = count; remaining != 0; remaining--, list++)
    {
        cur = *list;
        depth = 0;
        for (;;)
        {
            if (cur->unk54 == obj->unk54 || !(cur->unk20C & 1) || (cur->unk216 & 0x20)
                || (cur->unk20E & 0x38) == 0x30 || !(cur->unk20C & 0xA0))
                goto skip;
            if ((cur->unk20E & 0x38) == 0x18)
            {
                u32 w = cur->unk272;
                s32 left = cur->unkC - (w >> 1);
                s32 top;

                if (aLeft >= (s32)(left + w) || aRight <= left)
                    goto skip;
                top = cur->unk10 + cur->unk270;
                if (aTop <= top - cur->unk276 || aBottom >= top)
                    goto skip;
            }
            else
            {
                u32 w = cur->unk272;
                s32 left = cur->unkC - (w >> 1);
                s32 top;

                if (bLeft >= (s32)(left + w) || bRight <= left)
                    goto skip;
                top = cur->unk10 + cur->unk270;
                if (bTop <= top - cur->unk276 || bBottom >= top)
                    goto skip;
            }
            curZ = cur->unk14 + cur->unk18;
            if (zMin >= curZ + cur->unk274 || zMax <= curZ)
                goto skip;

            if (((struct ByteBits *)&obj->unk20D)->b0
                & (mode == 0 ? ((struct ByteBits *)&cur->unk210)->b4 : ((struct ByteBits *)&cur->unk20C)->b5))
                ((struct PushBits24 *)&obj->unk24)->push |= gDirBits23b8[((struct PushBits24 *)&obj->unk24)->lo3];
            if (((u32)cur->unk20C << 25 >> 31) & ((u32)obj->unk20D << 30 >> 31))
                ((struct PushBits24 *)&(*list)->unk24)->push |= gDirBits23c0[((struct PushBits24 *)&obj->unk24)->lo3];
            if ((obj->unk20F & 1)
                && (((u32)obj->unk20D << 31 >> 31) & ((u32)cur->unk20C >> 7))
                && (obj->unk350 & 0xF) == 0)
            {
                ((struct ContactBits *)&obj->unk33C)->id = cur->unk54;
                ((struct ContactBits *)&obj->unk33C)->linked = depth;
                ((struct HitBits350W *)&obj->unk350)->hit = gDirBits23b8[((struct PushBits24 *)&obj->unk24)->lo3];
                obj->unk342 = mode;
            }
            if (mode == 0 ? (cur->unk210 & 0x10) : (cur->unk20C & 0x20))
                return 1;
        skip:
            if ((cur->unk20E & 0x38) != 0x18)
                goto next;
            child = cur->unk344;
            if (child == NULL)
                goto next;
            if (!(child->unk20C & 1))
                goto next;
            cur = child;
            if (++depth > 1)
                goto next;
        }
    next:;
    }
    return 0;
}


extern const s16 gProbeRows[][8][6];
extern const u8 gProbeOffsets083a2488[];
NONMATCH("asm/code_0804D100/probe_obj_cells.s", u32 probe_obj_cells(struct TileObj *obj, u32 mode))
{
    const s16 *rows;
    const u8 *offsets;
    s32 zHi;
    s32 zLo;
    s32 outA;
    s32 outB;
    s32 outC;
    u32 i;
    struct ProbeTile *tile;
    u8 *flags;

    if (mode != 1
        && !((obj->flags35B & 8) && obj->unk294[0x23] > 2 && obj->unk294[0x23] <= 4)
        && !(obj->unk294[0x23] == 3 || obj->unk294[0x23] == 4))
        return 0;
    rows = gProbeRows[mode][((u32)obj->unk24 << 29) >> 29];
    if (mode == 0)
    {
        if (obj->flags35B & 8)
        {
            switch (obj->unk294[0x23])
            {
            case 3:
                zHi = 0x1800;
                zLo = 0x100;
                break;
            case 4:
                zHi = 0x1000;
                zLo = 0;
                break;
            }
        }
        else
        {
            switch (obj->unk294[0x23])
            {
            case 3:
                zHi = 0x2800;
                zLo = 0x1000;
                break;
            case 4:
                zHi = 0x1000;
                zLo = 0;
                break;
            }
        }
    }
    else if (obj->flags35B & 8)
    {
        zHi = 0x1000;
        zLo = 0x100;
    }
    else
    {
        zHi = 0x2000;
        zLo = 0x100;
    }
    zHi += obj->unk14;
    zLo += obj->unk14;
    flags = &obj->unk20D;
    offsets = gProbeOffsets083a2488;
    for (i = 0; i <= 8; offsets += 2, i++)
    {
        tile = (struct ProbeTile *)tile_query(obj->layer290, obj->unkC + rows[offsets[0]], obj->unk10 + rows[offsets[1]],
                                              &outA, &outB, &outC, (u8)1, (u8)(((*flags) >> 3) & 1));
        if (zLo <= outA)
        {
            if (mode != 0 || (*(u8 *)tile & TILE_KIND_MASK) != 0x40 || ((tile->unk29 ^ 1) & 1))
                return 1;
        }
        else
        {
            if (outB >= 0 && zLo <= outC && zHi > outB
                && (!(tile->high & (((u32)*flags << 28) >> 31)) || tile->floor + tile->height + tile->top != 0)
                && (mode != 0 || (*(u32 *)tile & 0x40000078) != 0x40000040))
                return 1;
        }
    }
    return 0;
}
END_NONMATCH

NONMATCH("asm/code_0804D100/obj_scan_contacts.s", void obj_scan_contacts(struct TileObj *obj, struct TileObj **list, s32 count))
{
    struct TileObj *other;
    struct TileObj *found;
    struct TileObj **entry;
    s32 left;
    s32 bottom;
    s32 i;
    s32 depth;
    u16 w;
    u16 d;
    u16 myW;
    u16 myD;
    s32 oLeft;
    s32 oRight;
    s32 oBottom;
    s32 dy;
    s32 dz;

    left = obj->unkC - (obj->unk272 >> 1);
    bottom = obj->unk10 + obj->unk270;
    found = NULL;
    entry = list;
    for (i = 0; i < count; i++)
    {
        other = *entry++;
        depth = 0;
        while (1)
        {
            if ((other->unk20C & 0x81) == 0x81)
            {
                w = other->unk272;
                d = other->unk276;
                myW = obj->unk272;
                myD = obj->unk276;
                oLeft = w;
                oLeft = other->unkC - (oLeft >> 1);
                if (oLeft < left)
                {
                    oRight = oLeft + w;
                    oLeft = left;
                }
                else
                {
                    oRight = left + myW;
                }
                if ((oRight - oLeft) > 0)
                {
                    oBottom = other->unk10 + other->unk270;
                    if (oBottom > bottom)
                        dy = bottom - (oBottom - d);
                    else
                        dy = oBottom - (bottom - myD);
                    if (dy > 0)
                    {
                        dz = (other->unk14 + other->unk18) - obj->unk14;
                        if ((other->unk20C & 0x20) ? (dz <= 0x2800) : (dz <= 0))
                        {
                            obj->unk33E = other->unk54;
                            found = other;
                            if (((((u32)other->unk20C) << 28) >> 29) > 1)
                            {
                                ((struct ContactBits *)(&obj->unk33C))->id = other->unk54;
                                ((struct ContactBits *)(&obj->unk33C))->linked = depth;
                            }
                            break;
                        }
                    }
                }
            }
            if ((other->unk20E & 0x38) != 0x18)
                break;
            other = other->unk344;
            if (other == NULL)
                break;
            if ((other->unk20C & 1) == 0U)
                break;
            if ((++depth) > 1)
                break;
        }
    }
    if (((struct ContactSprite *)obj->unk368)->unk13 != -1)
    {
        ((struct ContactSprite *)obj->unk368)->unk0 = ((struct ContactSprite *)obj->unk368)->unk1;
        ((struct ContactSprite *)obj->unk368)->unk10[(obj->unk352 >> 7) ^ 1] = ((struct ContactSprite *)obj->unk368)->unk13;
        ((struct ContactSprite *)obj->unk368)->unk13 = -1;
    }
    if (found != NULL && !(found->unk20D & 4))
        ((struct ContactSprite *)obj->unk368)->lo7_16 |= 1;
}
END_NONMATCH

// Gives the object its sprite. Without TILE_OBJ_HAS_SPRITE it gets an empty one. Otherwise the sprite
// for its kind (unk0 bits 3-5) is created with palette 0x1004 in slot 12, shows the frame for its
// facing (unk1 bits 3-5, eight directions with mirrored ones shared), starts at frame unk3E
// (wrapped to the animation's length) and is flipped when the frame table says so.
void attached_sprite_obj_setup_sprite(struct TileObj *obj)
{
    u32 paletteSlots;
    u8 *sprite;
    u32 spriteId;
    u32 anim;
    s32 frame;
    u32 flipped;
    u8 attr;
    u32 flags;

    flags = obj->unk0;
    if ((flags & TILE_OBJ_HAS_SPRITE) == 0)
    {
        obj->unk44 = create_obj_de4(0, -1, 1, -1, -1, -1, -1);
        return;
    }
    spriteId = gAttachedSpriteProtoTable[((flags << 26) >> 29) - 2];
    find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &paletteSlots, 0xc);
    sprite = create_obj_de4(0, spriteId, 1, -1, -1, -1, -1);
    obj->unk44 = sprite;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + ((((u32)obj->unk1) << 26) >> 29)];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    obj_load_record(sprite, anim, -1, 0, 0);
    obj_queue_update(obj->unk44);
    if (obj->unk3E != 0)
    {
        frame = obj->unk3E;
        while (frame >= obj->unk44[SPRITE_FRAME_COUNT])
        {
            frame -= obj->unk44[SPRITE_FRAME_COUNT];
        }
        obj_load_record(obj->unk44, anim, frame, 0, 0);
    }
    ((struct SpriteFlags11 *)obj->unk44)->bit6 = flipped;
}

extern const s16 gAttachedSpriteZOffsetTable[];
extern const u8 gPartShapeRow00[];
extern const u16 gAttachedSpriteSpeedTable[];
extern const s16 gDirectionStepVectors[];
extern const s16 gAttachedSpriteLimitTable[];
extern const s16 gAttachedSpriteOffsetTable[];
extern const u8 gSpriteFlipTable[];
void setup_obj_10bc(void *obj, u32 bank, s32 val, u32 one, s32 a, s32 b, s32 c, s32 d);
// Sets up an attached object of the given kind from the table entries for that kind and its
// facing: its sprite and animation, its start position (copied from src, offset by the kind's
// tables), its speed and limit, its hit box from the part shape table, and its priority and flip.
void obj_init_from_table(struct TileObj *obj, u32 kind, struct TileObj *src, s32 frame)
{
    u8 *sprite;
    const u8 *shape;
    u32 spriteId;
    u32 anim;
    u32 flipped;
    u8 attr;
    s32 x;
    s32 y;

    ((struct AttachedObjHead *)obj)->kind = kind;
    kind -= 2;
    spriteId = gAttachedSpriteProtoTable[kind];
    setup_obj_10bc(obj->unk44, 0, spriteId, 1, -1, -1, -1, -1);
    sprite = obj->unk44;
    ((struct AttachedObjHead *)obj)->facing = ((u32)src->unk24 << 29) >> 29;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + ((struct AttachedObjHead *)obj)->facing];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    obj_load_record(sprite, anim, -1, 0, 0);
    obj_queue_update(obj->unk44);
    if (frame != 0)
    {
        obj->unk3E = frame;
        while (frame >= obj->unk44[SPRITE_FRAME_COUNT])
            frame -= obj->unk44[SPRITE_FRAME_COUNT];
        obj_load_record(obj->unk44, anim, frame, 0, 0);
    }
    ((struct SpriteFlags11 *)obj->unk44)->bit6 = flipped;

    /* start position: the source object's, plus the kind's z offset */
    x = src->unkC;
    obj->unk18 = x;
    obj->unk8 = x;
    y = src->unk10;
    obj->unk1C = y;
    obj->unkC = y;
    obj->unk10 = obj->unk20 = src->unk14;
    obj->unk14 = ((struct AttachedObjBox *)obj)->z0 = src->unk18 + gAttachedSpriteZOffsetTable[kind];

    /* hit box: six 6-bit extents packed into the part shape row */
    shape = &gPartShapeRow00[*(u16 *)(obj->unk44 + 0x16) * 7];
    ((struct AttachedObjBox *)obj)->unk38 = ((((shape[0] >> 3) << 1) & 0x3F) + 2) * 0x100;
    ((struct AttachedObjBox *)obj)->unk3A = ((((shape[0] << 3) | (shape[1] >> 5)) & 0x3F) + 1) * 0x100;
    ((struct AttachedObjBox *)obj)->unk3C = ((((shape[1] << 1) | (shape[2] >> 7)) & 0x3F) + 1) * 0x100;
    obj->unk32 = ((((shape[2] >> 2) << 1) & 0x3F) + 2) * 0x100;
    ((struct AttachedObjBox *)obj)->unk34 = ((((shape[2] << 4) | (shape[3] >> 4)) & 0x3F) + 1) * 0x100;
    ((struct AttachedObjBox *)obj)->unk36 = ((((shape[3] << 2) | (shape[4] >> 6)) & 0x3F) + 1) * 0x100;

    /* speed along the facing direction, and the distance limit */
    obj->unk28 = gAttachedSpriteSpeedTable[kind];
    obj->unk2A = ((s16)obj->unk28 * gDirectionStepVectors[((struct AttachedObjHead *)obj)->facing * 2]) / 256;
    obj->unk2C = ((s16)obj->unk28 * gDirectionStepVectors[((struct AttachedObjHead *)obj)->facing * 2 + 1]) / 256;
    obj->unk30 = gAttachedSpriteLimitTable[kind] * 0x100;
    obj->unk8 = x + gAttachedSpriteOffsetTable[kind * 16 + ((struct AttachedObjHead *)obj)->facing * 2];
    obj->unkC = y + gAttachedSpriteOffsetTable[kind * 16 + ((struct AttachedObjHead *)obj)->facing * 2 + 1];
    ((struct AttachedObjHead *)obj)->prio = (((struct AttachedObjHead *)obj)->facing >= 3 && ((struct AttachedObjHead *)obj)->facing <= 5) ? 0xD : 0xE;
    obj->unk40 = src->layer290;
    ((struct AttachedObjHead *)obj)->flip = gSpriteFlipTable[kind];
    ((struct AttachedObjHead *)obj)->active = 1;
    obj->unk2E = 0;
    obj->unk2 = 0;
    obj->unk48 = src;
}

// One frame of a flying projectile (active while flag 0x40 of unk0 is set). Its sprite plays
// animation N while flying and N + 5 once it hits: when that impact animation is flagged done
// (sprite byte 0x12, bit 0x20) the projectile turns itself off. Otherwise it moves by its velocity,
// is removed once it has flown past its range, and switches to the impact animation when it hits
// a wall or something it collides with (low bits of unk2).
void obj_advance_step(struct TileObj *obj, void *list, u32 count)
{
    u8 *sprite;
    s32 frame;
    u32 travelled;

    if ((obj->unk0 & 0x40) != 0)
    {
        sprite = obj->unk44;
        if (sprite[0x21] > 4)
        {
            if ((sprite[0x12] & 0x20) != 0)
                ((struct ObjFlags0 *)obj)->bit6 = 0;
        }
        else if ((obj->unk0 & 0x38) == 0x20)
        {
            obj_load_record(sprite, sprite[0x21] + 5, 0, 0, 0);
            resolve_obj_overlap(obj, list, count);
        }
        else
        {
            obj->unk8 += obj->unk2A;
            obj->unkC += obj->unk2C;
            travelled = obj->unk28;
            travelled += obj->unk2E;
            obj->unk2E = travelled;
            if ((u16)travelled > obj->unk30)
            {
                obj_release_oam(obj);
            }
            else
            {
                resolve_obj_overlap(obj, list, count);
                if ((u8)obj_snap_to_tile_walls(obj) != 0 || (obj->unk2 & 0xF) != 0)
                {
                    obj_load_record(obj->unk44, obj->unk44[0x21] + 5, 0, 0, 0);
                    if (obj->unk3E != 0)
                    {
                        /* start offset unk3E, wrapped to the animation's frame count */
                        frame = obj->unk3E;
                        while (frame >= obj->unk44[0x25])
                        {
                            frame -= obj->unk44[0x25];
                        }
                        obj_load_record(obj->unk44, obj->unk44[0x21], frame, 0, 0);
                    }
                    ((struct SpriteFlags12 *)obj->unk44)->mode = 2;
                }
                sweep_obj_motion(obj);
            }
        }
    }
}

NONMATCH("asm/code_0804D100/update_footprint_level.s", void update_footprint_level(struct TileObj *obj))
{
    s32 x;
    s32 y;
    s32 i;
    s32 x1;
    s32 top;
    s32 level;
    s32 low;
    u32 lv;
    u8 *tile;

    x = obj->unk8 / 0x1000;
    y = obj->unkC / 0x1000;
    tile = (u8 *)tile_ptr_at(obj->unk40, x, y);
    if (obj->unk1 & 0x40)
    {
        level = (*(u32 *)tile << 4) >> 30;
    }
    else
    {
        level = (*(u32 *)tile << 6) >> 30;
        i = (obj->unk8 - 0x800) / 0x1000;
        x1 = (obj->unk8 + 0x700) / 0x1000;
        for (; i <= x1; i++)
        {
            tile = (u8 *)tile_ptr_at(obj->unk40, i, y);
            if ((tile[2] & 0xF0) == 0)
            {
                lv = (*(u32 *)tile << 6) >> 30;
                if (lv > level)
                {
                    level = lv;
                    x = i;
                }
            }
            if (tile[3] & 0x10)
                break;
        }
        y = obj->unkC / 0x1000;
        top = (obj->unkC - obj->unk14) / 0x1000;
        do
        {
            y--;
            tile = (u8 *)tile_ptr_at(obj->unk40, x, y);
            low = (*(u32 *)tile << 6) >> 30;
            if (level > low)
                level = low;
        } while (y > top - 1);
    }
    obj->unk44[0x1F] = (obj->unk44[0x1F] & ~3) | level;
}
END_NONMATCH

/* Returns the first 11-byte entry of the table whose box contains the object's point (only for
 * objects of kind 0x60), or 0 if none does. A zero-height entry only matches when the object
 * has no z offset. */
u8 *find_entry_containing(struct TileObj *obj, u8 *table)
{
    s32 pointX;
    s32 pointY;
    s32 pointZ;
    u16 marginX;
    s32 extraY;
    s32 entryCount;
    s32 i;
    s32 x0;
    s32 x1;
    s32 xe;
    s32 y0;
    s32 y1;
    s32 yh;
    s32 z0;
    s32 z1;
    s32 zMax;
    s32 zh;
    u8 *entry;

    if ((obj->unk0 & TILE_KIND_MASK) == 0x60)
    {
        pointX = obj->unk8 / 0x100;
        pointY = obj->unkC / 0x100;
        pointZ = (obj->unk10 + obj->unk14) / 0x100;
        marginX = obj->unk32 >> 8;
        extraY = *(u16 *)((u8 *)obj + 0x36) >> 8;
        entryCount = table[4];
        entry = table - ((table[6] << 8) | table[5]);
        for (i = 0; i < entryCount; i++, entry += 11)
        {
            x0 = entry[0] << 4;
            x1 = x0 + (entry[2] << 4);
            xe = x1 - 1;
            y0 = entry[1] << 4;
            y1 = y0 + (entry[3] << 4);
            yh = y1 - 1;
            z0 = (entry[4] & 0x7F) << 3;
            zh = entry[5] & 0x7F;
            zMax = 0xFF << 3;
            if (zh != 0x7F)
                zMax = zh << 3;
            z1 = z0 + zMax;
            if ((entry[6] & 3) == 0)
            {
                x0 -= marginX >> 1;
                xe += marginX >> 1;
                y0 -= 1;
                yh = y1 + (extraY - 2);
            }
            else
            {
                x0 += 4;
                xe = x1 - 5;
                y0 += 7;
            }
            if (pointX < x0 || pointX > xe || pointY < y0 || pointY > yh || pointZ < z0 || pointZ > z1)
                continue;
            if (zMax == 0 && obj->unk14 != 0)
                continue;
            return entry;
        }
    }
    return 0;
}

NONMATCH("asm/code_0804D100/resolve_obj_overlap.s", void resolve_obj_overlap(struct TileObj *obj, struct TileObj **list, s32 count))
{
  struct TileObj *other;
  struct TileObj *next;
  s32 left;
  s32 top;
  s32 z;
  s32 i;
  s32 depth;
  u16 w;
  u16 d;
  u16 h;
  s32 myD;
  u16 myH;
  u16 myW;
  s32 lo;
  s32 hi;
  s32 oy;
  s32 dy;
  s32 oSx;
  s32 sx;
  s32 sy;
  s32 oSy;
  s32 half;
  u32 dir;
  u8 hit;
  u8 push;
  left = obj->unk8 - (((struct AttachedObjBox *) obj)->unk38 >> 1);
  top = obj->unkC;
  z = obj->unk10 + obj->unk14;
  for (i = (!(other->unk216 & 0x20)) * 0; i < count; i++, list++)
  {
    other = *list;
    depth = 0;
    while (1)
    {
      if (((((struct TileObj *) obj->unk48)->unk54 != other->unk54) && (other->unk20C & 1)) && (!(other->unk216 & 0x20)))
      {
        w = other->unk272;
        d = other->unk276;
        h = other->unk274;
        myD = ((struct AttachedObjBox *) obj)->unk3C;
        myH = ((struct AttachedObjBox *) obj)->unk3A;
        lo = other->unkC - (w >> 1);
        myW = ((struct AttachedObjBox *) obj)->unk38;
        if (lo < left)
        {
          hi = lo + w;
          lo = left;
        }
        else
        {
          hi = left + myW;
        }
        if ((hi - lo) > 0)
        {
          oy = other->unk10;
          if (oy > top)
          {
            dy = top - (oy - d);
          }
          else
          {
            dy = oy - (top - myD);
          }
          if (dy > 0)
          {
            lo = other->unk14 + other->unk18;
            if (lo <= z)
            {
              hi = lo + h;
              lo = z;
            }
            else
            {
              hi = z + myH;
            }
            if ((hi - lo) > 0)
            {
              oSx = other->unk34;
              sy = obj->unk1C - (myD / 2);
              oSy = other->unk38 - (d >> 1);
              sx = obj->unk18;
              if ((sx == oSx) && (sy == oSy))
              {
                dir = ((struct ObjFlags1 *) obj)->facing;
                if (dir < 2)
                {
                  hit = 1;
                  push = 4;
                }
                else
                  if (dir < 3)
                {
                  hit = 8;
                  push = 2;
                }
                else
                  if (dir < 6)
                {
                  hit = 4;
                  push = 1;
                }
                else
                  if (dir < 7)
                {
                  hit = 2;
                  push = 8;
                }
                else
                {
                  hit = 1;
                  push = 4;
                }
              }
              else
              {
                half = (myD + d) >> 1;
                if ((sy < (oSy + half)) && (sy > (oSy - half)))
                {
                  if (sx < other->unkC)
                  {
                    hit = 2;
                    push = 8;
                    if ((other->unk20C & 0x20) && ((struct ObjFlags1 *) obj)->solid)
                    {
                      obj->unk8 = myW;
                      obj->unk8 = other->unkC - ((obj->unk8 + other->unk272) >> 1);
                    }
                  }
                  else
                  {
                    hit = 8;
                    push = 2;
                    if ((other->unk20C & 0x20) && ((struct ObjFlags1 *) obj)->solid)
                    {
                      obj->unk8 = other->unkC + ((myW + other->unk272) >> 1);
                    }
                  }
                }
                else
                  if (sy > (other->unk10 - (myD / 2)))
                {
                  hit = 1;
                  push = 4;
                  if ((other->unk20C & 0x20) && ((struct ObjFlags1 *) obj)->solid)
                  {
                    obj->unkC = oy + ((struct AttachedObjBox *) obj)->unk3C;
                  }
                }
                else
                {
                  hit = 4;
                  push = 1;
                  if ((other->unk20C & 0x20) && ((struct ObjFlags1 *) obj)->solid)
                  {
                    obj->unkC = oy - other->unk276;
                  }
                }
              }
              if ((other->unk20C & 0x20) && ((struct ObjFlags1 *) obj)->solid)
              {
                ((struct HitBits2 *) obj)->hit |= hit;
                ((struct PushBits24 *) (&other->unk24))->push |= push;
              }
              if (((((struct TileObj *) obj->unk48)->unk350 & 0xF) == 0) || (!(((struct TileObj *) obj->unk48)->unk350 & 0x40)))
              {
                ((struct TileObj *) obj->unk48)->unk350 |= 0x40;
                ((struct OwnerContact *) obj->unk48)->id = other->unk54;
                ((struct OwnerContact *) obj->unk48)->linked = depth;
                ((struct HitBits350 *) (&((struct TileObj *) obj->unk48)->unk350))->hit |= hit;
                ((struct TileObj *) obj->unk48)->unk342 = (((u32) obj->unk0) << 26) >> 29;
              }
            }
          }
        }
      }
      if ((other->unk20E & 0x38) != 0x18)
      {
        break;
      }
      next = other->unk344;
      if ((next == NULL) || (!(next->unk20C & 1)))
      {
        break;
      }
      other = next;
      if ((++depth) > 1)
      {
        break;
      }
    }

  }

}
END_NONMATCH
