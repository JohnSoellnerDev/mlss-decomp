#include "global.h"
#include "structs.h"
#include "struct/sprite_flags12.h"
#include "struct/tile_obj.h"
#include "struct/sprite_flags11.h"
#include "field/map_loader.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "field/obj_tile_collide.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"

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

/* Inlined copy of obj_shift_state_slots (code_0804EA7C.c) for a TileObj's unk368 slots. */
static inline void tile_obj_shift_slots(struct TileObj *obj)
{
    if (((struct ContactSprite *)obj->unk368)->unk13 != -1)
    {
        ((struct ContactSprite *)obj->unk368)->unk0 = ((struct ContactSprite *)obj->unk368)->unk1;
        ((struct ContactSprite *)obj->unk368)->unk10[(obj->unk352 >> 7) ^ 1] = ((struct ContactSprite *)obj->unk368)->unk13;
        ((struct ContactSprite *)obj->unk368)->unk13 = -1;
    }
}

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
    u32 hit : 4;
    u32 hi4 : 4;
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
    u32 hit : 4;
    u32 hi4 : 4;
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
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
u8 *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, ByteArg flag);
extern const u16 gAttachedSpriteProtoTable[];
extern const u8 gFrameAttrTable[];

/* Returns 1 when the object (with unk54 0 and flags35B bit 3 set) stands on a map tile of kind 0x18,
   either the one at its spot (unk34, unk38) or the one at the far edge of its box (unk38 - unk27C).
   Positions are 8.8 and tiles 16 px, so / 0x1000 gives tile coordinates. */
u8 obj_on_tile_18(struct TileObj *obj)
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
u8 obj_tile_corners_check(struct TileObj *obj)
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

s32 snap_to_tile_edge(struct TileObj *obj)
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
    union { u8 raw; struct { u8 lo : 3; u8 dir : 4; u8 hi : 1; } __attribute__((packed)) bits; } __attribute__((packed)) move;
    u32 nibble;
    u32 bit;
    u32 left;
    u8 dirs;

    move.raw = obj->unk25;
    if (move.bits.dir == 0)
        return -1;
    if ((0x78 & obj->unk4C) != 0)
        return -1;
    if (obj->unk242 != 0 && obj->unk244 != 0)
        return -1;

    bit = 1;
    left = 4;
    dirs = (((u32)move.raw << 25) >> 28) & bit;
    nibble = ((u32)move.raw << 25) >> 28;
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

extern const s16 gProbeRows[][8][6];
extern const u8 gProbeOffsets083a2488[];

extern const s16 gAttachedSpriteZOffsetTable[];
extern const u8 gPartShapeRow00[];
extern const u16 gAttachedSpriteSpeedTable[];
extern const s16 gDirectionStepVectors[];
extern const s16 gAttachedSpriteLimitTable[];
extern const s16 gAttachedSpriteOffsetTable[];
extern const u8 gSpriteFlipTable[];
