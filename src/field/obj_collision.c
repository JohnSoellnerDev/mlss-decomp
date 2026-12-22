/* Object contact scans, attached sprite setup, projectile step, overlap resolution, wall snapping
 * and motion sweep across tiles. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/sprite_flags12.h"
#include "struct/tile_obj.h"
#include "struct/sprite_flags11.h"
#include "struct/bit6_bits.h"
#include "struct/slot_state.h"
#include "struct/obj_vtable.h"
#include "structs.h"
#include "field/map_loader.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "globals.h"

/* TileObj.unk0: bit 6 set when the object has a real sprite; bits 3-5 its kind
   (kind - 2 indexes gAttachedSpriteProtoTable). TileObj.unk1 bits 3-5: its facing. */
#define TILE_OBJ_HAS_SPRITE 0x40

/* Bits 3-6 of a map tile's first byte (tile_ptr_at): the tile's kind. */
#define TILE_KIND_MASK 0x78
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

/* Inlined copy of obj_shift_state_slots for a TileObj's unk368 slots. */
static inline void tile_obj_shift_slots(struct TileObj *obj)
{
    if (((struct ContactSprite *)obj->unk368)->unk13 != -1)
    {
        ((struct ContactSprite *)obj->unk368)->unk0 = ((struct ContactSprite *)obj->unk368)->unk1;
        ((struct ContactSprite *)obj->unk368)->unk10[(obj->unk352 >> 7) ^ 1] =
            ((struct ContactSprite *)obj->unk368)->unk13;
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

/* resolve_obj_overlap: the contact it records on its owner (TileObj.unk48) in unk33C, as
   obj_scan_contacts does: the contact's unk54 in bits 0-6; bit 7 set when it was reached through
   the unk344 link of the listed object. */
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

u8 *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, ByteArg flag);
extern const u16 gAttachedSpriteProtoTable[];

/* TileObj.unk350 as u32 bit fields: bits 0-3 the sides hit (see HitBits350). */
struct HitBits350W
{
    u32 hit : 4;
    u32 hi4 : 4;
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
u8 find_obj_contact(struct TileObj *obj, u32 mode, struct TileObj **list, u32 count)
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

    if (mode != 1 && !((obj->flags35B & 8) && obj->unk294[0x23] > 2 && obj->unk294[0x23] <= 4) &&
        !(obj->unk294[0x23] == 3 || obj->unk294[0x23] == 4))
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
            if (cur->unk54 == obj->unk54 || !(cur->unk20C.byte & 1) || (cur->unk216 & 0x20) ||
                (cur->unk20E & 0x38) == 0x30 || !(cur->unk20C.byte & 0xA0))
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

            if (obj->unk20D.bits.b0 & (mode == 0 ? cur->unk210.bits.b4 : cur->unk20C.bits.b5))
                ((struct PushBits24 *)&obj->unk24)->push |=
                    gDirBits23b8[((struct PushBits24 *)&obj->unk24)->lo3];
            if (((u32)cur->unk20C.byte << 25 >> 31) & ((u32)obj->unk20D.byte << 30 >> 31))
                ((struct PushBits24 *)&(*list)->unk24)->push |=
                    gDirBits23c0[((struct PushBits24 *)&obj->unk24)->lo3];
            if ((obj->unk20F & 1) && (((u32)obj->unk20D.byte << 31 >> 31) & (cur->unk20C.byte >> 7)) &&
                (obj->unk350 & 0xF) == 0)
            {
                obj->unk33C.bits.id = cur->unk54;
                obj->unk33C.bits.linked = depth;
                ((struct HitBits350W *)&obj->unk350)->hit =
                    gDirBits23b8[((struct PushBits24 *)&obj->unk24)->lo3];
                obj->unk342 = mode;
            }
            if (mode == 0 ? (cur->unk210.byte & 0x10) : (cur->unk20C.byte & 0x20))
                return 1;
        skip:
            if ((cur->unk20E & 0x38) != 0x18)
                goto next;
            child = cur->unk344;
            if (child == NULL)
                goto next;
            if (!(child->unk20C.byte & 1))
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

u8 probe_obj_cells(struct TileObj *obj, u32 mode)
{
    const s16 *rows;
    s32 zHi;
    s32 zLo;
    s32 outA;
    s32 outB;
    s32 outC;
    u32 i;
    struct ProbeTile *tile;
    s32 x;
    s32 y;

    if (mode != 1 && !((obj->flags35B & 8) && obj->unk294[0x23] > 2 && obj->unk294[0x23] <= 4) &&
        !(obj->unk294[0x23] == 3 || obj->unk294[0x23] == 4))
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
    for (i = 0; i <= 8; i++)
    {
        x = obj->unkC + rows[gProbeOffsets083a2488[i * 2]];
        y = obj->unk10 + rows[gProbeOffsets083a2488[i * 2 + 1]];
        tile = (struct ProbeTile *)tile_query(obj->layer290, x, y, &outA, &outB, &outC, (u8)1,
                                              (u8)((obj->unk20D.byte >> 3) & 1));
        if (zLo <= outA)
        {
            /* Byte-wide "flip then mask" test of unk29 bit 0: its 1 shares one hoisted register with
               the byte arguments of tile_query above. */
            if (mode != 0 || (*(u8 *)tile & TILE_KIND_MASK) != 0x40 || ((u8)(tile->unk29 ^ 1) & 1))
                return 1;
        }
        else
        {
            if (outB >= 0 && zLo <= outC && zHi > outB &&
                (!(tile->high & (((u32)obj->unk20D.byte << 28) >> 31)) ||
                 tile->floor + tile->height + tile->top != 0) &&
                (mode != 0 || (*(u32 *)tile & 0x40000078) != 0x40000040))
                return 1;
        }
    }
    return 0;
}

void obj_scan_contacts(struct TileObj *obj, struct TileObj **list, s32 count)
{
    struct TileObj *other;
    struct TileObj *found;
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
    for (i = 0; i < count; i++, list++)
    {
        other = *list;
        depth = 0;
        while (1)
        {
            if ((other->unk20C.byte & 0x81) == 0x81)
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
                        if ((other->unk20C.byte & 0x20) ? (dz <= 0x2800) : (dz <= 0))
                        {
                            obj->unk33E = other->unk54;
                            found = other;
                            if (((((u32)other->unk20C.byte) << 28) >> 29) > 1)
                            {
                                obj->unk33C.bits.id = other->unk54;
                                obj->unk33C.bits.linked = depth;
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
            if ((other->unk20C.byte & 1) == 0U)
                break;
            if ((++depth) > 1)
                break;
        }
    }
    tile_obj_shift_slots(obj);
    if (found != NULL && !(found->unk20D.byte & 4))
        ((struct ContactSprite *)obj->unk368)->lo7_16 |= 1;
}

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
        obj->unk44 = (u8 *)create_obj_de4(0, -1, 1, -1, -1, -1, -1);
        return;
    }
    spriteId = gAttachedSpriteProtoTable[((flags << 26) >> 29) - 2];
    find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &paletteSlots, 0xc);
    sprite = (u8 *)create_obj_de4(0, spriteId, 1, -1, -1, -1, -1);
    obj->unk44 = sprite;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + ((((u32)obj->unk1) << 26) >> 29)];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    obj_load_record((struct Sprite *)sprite, anim, -1, NULL, 0);
    obj_queue_update((struct Sprite *)obj->unk44);
    if (obj->unk3E != 0)
    {
        frame = obj->unk3E;
        while (frame >= obj->unk44[SPRITE_FRAME_COUNT])
        {
            frame -= obj->unk44[SPRITE_FRAME_COUNT];
        }
        obj_load_record((struct Sprite *)obj->unk44, anim, frame, NULL, 0);
    }
    ((struct SpriteFlags11 *)obj->unk44)->mirror = flipped;
}

extern const s16 gAttachedSpriteZOffsetTable[];
extern const u8 gPartShapeRow00[];
extern const u16 gAttachedSpriteSpeedTable[];
extern const s16 gDirectionStepVectors[];
extern const s16 gAttachedSpriteLimitTable[];
extern const s16 gAttachedSpriteOffsetTable[];
extern const u8 gSpriteFlipTable[];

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
    setup_obj_10bc((struct Sprite *)obj->unk44, 0, spriteId, 1, -1, -1, -1, -1);
    sprite = obj->unk44;
    ((struct AttachedObjHead *)obj)->facing = ((u32)src->unk24 << 29) >> 29;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + ((struct AttachedObjHead *)obj)->facing];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    obj_load_record((struct Sprite *)sprite, anim, -1, NULL, 0);
    obj_queue_update((struct Sprite *)obj->unk44);
    if (frame != 0)
    {
        obj->unk3E = frame;
        while (frame >= obj->unk44[SPRITE_FRAME_COUNT])
            frame -= obj->unk44[SPRITE_FRAME_COUNT];
        obj_load_record((struct Sprite *)obj->unk44, anim, frame, NULL, 0);
    }
    ((struct SpriteFlags11 *)obj->unk44)->mirror = flipped;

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
    obj->unk2C =
        ((s16)obj->unk28 * gDirectionStepVectors[((struct AttachedObjHead *)obj)->facing * 2 + 1]) / 256;
    obj->unk30 = gAttachedSpriteLimitTable[kind] * 0x100;
    obj->unk8 = x + gAttachedSpriteOffsetTable[kind * 16 + ((struct AttachedObjHead *)obj)->facing * 2];
    obj->unkC = y + gAttachedSpriteOffsetTable[kind * 16 + ((struct AttachedObjHead *)obj)->facing * 2 + 1];
    ((struct AttachedObjHead *)obj)->prio =
        (((struct AttachedObjHead *)obj)->facing >= 3 && ((struct AttachedObjHead *)obj)->facing <= 5) ? 0xD
                                                                                                       : 0xE;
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
            obj_load_record((struct Sprite *)sprite, sprite[0x21] + 5, 0, NULL, 0);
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
                if (obj_snap_to_tile_walls(obj) != 0 || (obj->unk2 & 0xF) != 0)
                {
                    obj_load_record((struct Sprite *)obj->unk44, obj->unk44[0x21] + 5, 0, NULL, 0);
                    if (obj->unk3E != 0)
                    {
                        /* start offset unk3E, wrapped to the animation's frame count */
                        frame = obj->unk3E;
                        while (frame >= obj->unk44[0x25])
                        {
                            frame -= obj->unk44[0x25];
                        }
                        obj_load_record((struct Sprite *)obj->unk44, obj->unk44[0x21], frame, NULL, 0);
                    }
                    ((struct SpriteFlags12 *)obj->unk44)->unk12 = 2;
                }
                sweep_obj_motion(obj);
            }
        }
    }
}

void update_footprint_level(struct TileObj *obj)
{
    s32 x;
    s32 y;
    s32 i;
    s32 x1;
    s32 end;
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
                    if (tile[3] & 0x10)
                        break;
                }
            }
        }
        y = obj->unkC / 0x1000;
        end = (obj->unkC - obj->unk14) / 0x1000 - 1;
        do
        {
            y--;
            tile = (u8 *)tile_ptr_at(obj->unk40, x, y);
            low = (*(u32 *)tile << 6) >> 30;
            if (level > low)
                level = low;
            if (y <= end)
                break;
        } while (1);
    }
    ((struct SpriteFlags1F *)obj->unk44)->lo2 = level;
}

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
    return NULL;
}

void resolve_obj_overlap(struct TileObj *obj, struct TileObj **list, s32 count)
{
    struct TileObj *other;
    struct TileObj *next;
    s32 left;
    s32 top;
    s32 z;
    s32 i;
    s32 depth;
    s32 oy2;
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
    left = obj->unk8 - (((struct AttachedObjBox *)obj)->unk38 >> 1);
    top = obj->unkC;
    z = obj->unk10 + obj->unk14;
    for (i = 0; i < count; i++, list++)
    {
        other = *list;
        depth = 0;
    again:
        if (((((struct TileObj *)obj->unk48)->unk54 != other->unk54) && (other->unk20C.byte & 1)) &&
            (!(other->unk216 & 0x20)))
        {
            w = other->unk272;
            d = other->unk276;
            h = other->unk274;
            myW = ((struct AttachedObjBox *)obj)->unk38;
            myD = ((struct AttachedObjBox *)obj)->unk3C;
            myH = ((struct AttachedObjBox *)obj)->unk3A;
            lo = w >> 1;
            lo = other->unkC - lo;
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
                oy2 = oy;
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
                            dir = ((struct ObjFlags1 *)obj)->facing;
                            if (dir < 2)
                            {
                                hit = 1;
                                push = 4;
                            }
                            else if (dir < 3)
                            {
                                hit = 8;
                                push = 2;
                            }
                            else if (dir < 6)
                            {
                                hit = 4;
                                push = 1;
                            }
                            else if (dir < 7)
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
                                    if ((other->unk20C.byte & 0x20) && ((struct ObjFlags1 *)obj)->solid)
                                    {
                                        obj->unk8 =
                                            other->unkC -
                                            ((((struct AttachedObjBox *)obj)->unk38 + other->unk272) >> 1);
                                    }
                                }
                                else
                                {
                                    hit = 8;
                                    push = 2;
                                    if ((other->unk20C.byte & 0x20) && ((struct ObjFlags1 *)obj)->solid)
                                    {
                                        obj->unk8 =
                                            other->unkC +
                                            ((((struct AttachedObjBox *)obj)->unk38 + other->unk272) >> 1);
                                    }
                                }
                            }
                            else if (sy > (oy2 - (myD / 2)))
                            {
                                hit = 1;
                                push = 4;
                                if ((other->unk20C.byte & 0x20) && ((struct ObjFlags1 *)obj)->solid)
                                {
                                    obj->unkC = oy + ((struct AttachedObjBox *)obj)->unk3C;
                                }
                            }
                            else
                            {
                                hit = 4;
                                push = 1;
                                if ((other->unk20C.byte & 0x20) && ((struct ObjFlags1 *)obj)->solid)
                                {
                                    obj->unkC = oy - other->unk276;
                                }
                            }
                        }
                        if ((other->unk20C.byte & 0x20) && ((struct ObjFlags1 *)obj)->solid)
                        {
                            ((struct HitBits2 *)obj)->hit |= hit;
                            ((struct PushBits24 *)(&other->unk24))->push |= push;
                        }
                        if (((((struct TileObj *)obj->unk48)->unk350 & 0xF) == 0) ||
                            (!(((struct TileObj *)obj->unk48)->unk350 & 0x40)))
                        {
                            ((struct TileObj *)obj->unk48)->unk350 |= 0x40;
                            ((struct OwnerContact *)obj->unk48)->id = other->unk54;
                            ((struct OwnerContact *)obj->unk48)->linked = depth;
                            ((struct HitBits350 *)(&((struct TileObj *)obj->unk48)->unk350))->hit |= hit;
                            ((struct TileObj *)obj->unk48)->unk342 = (((u32)obj->unk0) << 26) >> 29;
                        }
                    }
                }
            }
        }
        if ((other->unk20E & 0x38) == 0x18)
        {
            next = other->unk344;
            if ((next != NULL) && (next->unk20C.byte & 1))
            {
                other = next;
                if ((++depth) <= 1)
                {
                    goto again;
                }
            }
        }
    }
}

/* TileObj.unk2: low nibble kept, high nibble = the sides (1, 2, 4, 8) obj_snap_to_tile_walls pushed it off.
 * Byte 2 of a map cell: low nibble = the cell's shape (12-15 are the slopes). */
struct Nibbles
{
    u8 lo : 4;
    u8 hi : 4;
} __attribute__((packed));

/* cell_offsets as obj_snap_to_tile_walls calls it: coordinates passed as plain ints. */
typedef u8 *(*CellOffsetsFn)(struct TileObj *obj, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC);
/* Per facing (4 bytes each): the sides to test, -1-terminated; 4-7 are the corners. */
extern const s8 gWallSnapCommandTable[];

u8 obj_snap_to_tile_walls(struct TileObj *obj)
{
    s32 hA, hB, hC;
    s32 prevLeft, prevRight, prevTop, prevBottom, prevZLo, prevZHi;
    s32 left, right, top, bottom, zLo, zHi, dir, pass;
    const s8 *cmd;
    s32 mask, x, y;
    s32 c;
    u8 b1 = obj->unk1;
    if (!(b1 & 0x80))
        return ((struct Nibbles *)&obj->unk2)->hi;
    prevLeft = obj->unk18 - *(u16 *)((u8 *)obj + 0x32) / 2;
    prevRight = prevLeft + *(u16 *)((u8 *)obj + 0x32);
    prevTop = obj->unk1C - (*(u16 *)((u8 *)obj + 0x36) - 0x100);
    prevBottom = obj->unk1C + 0x100;
    prevZLo = obj->unk20 + *&obj->unk24;
    prevZHi = prevZLo + *(u16 *)&obj->unk34;
    left = obj->unk8 - *(u16 *)((u8 *)obj + 0x32) / 2;
    right = left + *(u16 *)((u8 *)obj + 0x32);
    top = obj->unkC - (*(u16 *)((u8 *)obj + 0x36) - 0x100);
    bottom = top + *(u16 *)((u8 *)obj + 0x36);
    zLo = obj->unk10 + obj->unk14;
    zHi = zLo + *(u16 *)&obj->unk34;
    dir = ((u32)b1 << 26) >> 29;
    for (pass = 0; pass < 2; pass++)
    {
        cmd = &gWallSnapCommandTable[dir * 4];
        do
        {
            x = obj->unk8;
            y = obj->unkC;
            mask = 0;
            c = *cmd++;
            if (c > 3 && (pass == 0 || ((struct Nibbles *)&obj->unk2)->hi != 0))
                break;
            switch (c)
            {
            case 0:
            {
                s32 tx = prevLeft / 4096, ty = prevTop / 4096 - pass, end = (prevRight - 256) / 4096;
                for (; tx <= end; tx++)
                {
                    s32 l, r, b, flag;
                    u8 *tile;
                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass && hA > obj->unk20 && hA > zLo && ((ty + 1) << 12) > top)
                    {
                        y = ((ty + 1) << 12) + (*(u16 *)((u8 *)obj + 0x36) - 256);
                        mask |= 2;
                        ((struct Nibbles *)&obj->unk2)->hi |= 1;
                        break;
                    }
                    if (!pass && ((*(u32 *)tile << 12) >> 28) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo ||
                        hB >= (obj->unk20 + *(s32 *)&obj->unk24 + *(u16 *)&obj->unk34) || hC <= obj->unk20)
                        continue;
                    l = tx << 12;
                    r = (tx + 1) << 12;
                    b = (ty + 1) << 12;
                    if (((struct Nibbles *)&tile[2])->lo == 14 && tx == prevLeft / 4096)
                    {
                        s32 t, dx, dy;
                        if (b - top - (left - l) <= 0)
                            continue;
                        t = b - 4096;
                        dx = left - l;
                        dy = top - t;
                        x = dx + (4096 - dx - dy) / 2 + l + (*(u16 *)((u8 *)obj + 0x32) >> 1);
                        x &= ~255;
                        y = (dy + (4096 - dy - dx) / 2 + t + (*(u16 *)((u8 *)obj + 0x36) - 256)) & ~255;
                        mask = 3;
                        ((struct Nibbles *)&obj->unk2)->hi |= 1;
                    }
                    else if (((struct Nibbles *)&tile[2])->lo == 12 && tx == end)
                    {
                        s32 t, rr, dy;
                        if (b - top - (r - right) <= 0)
                            continue;
                        t = b - 4096;
                        rr = right - l;
                        dy = top - t;
                        x = dy + (rr - dy) / 2 + l - (*(u16 *)((u8 *)obj + 0x32) >> 1);
                        x &= ~255;
                        y = (rr + (dy - rr) / 2 + t + (*(u16 *)((u8 *)obj + 0x36) - 256)) & ~255;
                        mask = 3;
                        ((struct Nibbles *)&obj->unk2)->hi |= 1;
                    }
                    else if ((tile[0] & 120) != 48 && (tile[0] & 120) != 56)
                    {
                        flag = pass;
                        switch ((*(u32 *)tile << 12) >> 28)
                        {
                        case 8:
                            b -= 2048;
                            break;
                        case 10:
                            l += 2048;
                            break;
                        case 11:
                            r -= 2048;
                            flag = 1;
                        case 9:
                        default:
                            if (!flag)
                                continue;
                        }
                        if (((l < prevRight && r > left) || (r > prevLeft && l < right)) && b <= prevTop &&
                            b > top)
                        {
                            y = b + (*(u16 *)((u8 *)obj + 0x36) - 256);
                            mask |= 2;
                            ((struct Nibbles *)&obj->unk2)->hi |= 1;
                        }
                    }
                }
                break;
            }
            case 1:
            {
                s32 tx = prevLeft / 4096, ty = (prevBottom - 256) / 4096 + pass,
                    end = (prevRight - 256) / 4096;
                for (; tx <= end; tx++)
                {
                    s32 l, r, t, flag;
                    u8 *tile;
                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass && hA > obj->unk20 && hA > zLo && (ty << 12) < bottom)
                    {
                        y = (ty << 12) - 256;
                        mask |= 2;
                        ((struct Nibbles *)&obj->unk2)->hi |= 4;
                        break;
                    }
                    if (!pass && ((*(u32 *)tile << 12) >> 28) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo ||
                        hB >= (obj->unk20 + *(s32 *)&obj->unk24 + *(u16 *)&obj->unk34) || hC <= obj->unk20)
                        continue;
                    l = tx << 12;
                    r = (tx + 1) << 12;
                    t = ty << 12;
                    if (((struct Nibbles *)&tile[2])->lo == 15 && tx == prevLeft / 4096)
                    {
                        s32 a = bottom - t, d = left - l;
                        if (a - d <= 0)
                            continue;
                        x = a + (d - a) / 2 + l + (*(u16 *)((u8 *)obj + 0x32) >> 1);
                        x &= ~255;
                        y = (d + (a - d) / 2 + t - 256) & ~255;
                        mask = 3;
                        ((struct Nibbles *)&obj->unk2)->hi |= 4;
                    }
                    else if (((struct Nibbles *)&tile[2])->lo == 13 && tx == end)
                    {
                        s32 a = bottom - t, g;
                        if (a - (r - right) <= 0)
                            continue;
                        g = right - l;
                        x = g + (4096 - g - a) / 2 + l - (*(u16 *)((u8 *)obj + 0x32) >> 1);
                        x &= ~255;
                        y = (a + (4096 - a - g) / 2 + t - 256) & ~255;
                        mask = 3;
                        ((struct Nibbles *)&obj->unk2)->hi |= 4;
                    }
                    else if ((tile[0] & 120) != 48 && (tile[0] & 120) != 56)
                    {
                        flag = pass;
                        switch ((*(u32 *)tile << 12) >> 28)
                        {
                        case 9:
                            t += 2048;
                            break;
                        case 10:
                            l += 2048;
                            break;
                        case 11:
                            r -= 2048;
                            flag = 1;
                        case 8:
                        default:
                            if (!flag)
                                continue;
                        }
                        if (((l < prevRight && r > left) || (r > prevLeft && l < right)) && t >= prevBottom &&
                            t < bottom)
                        {
                            y = t - 256;
                            mask |= 2;
                            ((struct Nibbles *)&obj->unk2)->hi |= 4;
                        }
                    }
                }
                break;
            }
            case 2:
            {
                s32 tx = prevLeft / 4096 - pass, ty = prevTop / 4096, end = (prevBottom - 256) / 4096;
                for (; ty <= end; ty++)
                {
                    s32 t, b, r, flag;
                    u8 *tile;
                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass && hA > obj->unk20 && hA > zLo && ((tx + 1) << 12) > left)
                    {
                        x = ((tx + 1) << 12) + (*(u16 *)((u8 *)obj + 0x32) >> 1);
                        mask |= 1;
                        ((struct Nibbles *)&obj->unk2)->hi |= 8;
                        break;
                    }
                    if (!pass && ((*(u32 *)tile << 12) >> 28) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo ||
                        hB >= (obj->unk20 + *(s32 *)&obj->unk24 + *(u16 *)&obj->unk34) || hC <= obj->unk20)
                        continue;
                    t = ty << 12;
                    b = (ty + 1) << 12;
                    r = (tx + 1) << 12;
                    if (((struct Nibbles *)&tile[2])->lo == 14 && ty == prevTop / 4096)
                    {
                        s32 l, dx, dy;
                        if (r - left - (top - t) <= 0)
                            continue;
                        l = r - 4096;
                        dx = left - l;
                        dy = top - t;
                        x = dx + (4096 - dx - dy) / 2 + (*(u16 *)((u8 *)obj + 0x32) >> 1) + l;
                        x &= ~255;
                        y = dy + (4096 - dy - dx) / 2 + (*(u16 *)((u8 *)obj + 0x36) - 256) + t;
                        y &= ~255;
                        mask = 3;
                        ((struct Nibbles *)&obj->unk2)->hi |= 8;
                    }
                    else if (((struct Nibbles *)&tile[2])->lo == 15 && ty == end)
                    {
                        s32 l, dx, a;
                        if (r - left - (b - bottom) <= 0)
                            continue;
                        l = r - 4096;
                        dx = left - l;
                        a = bottom - t;
                        x = a + (dx - a) / 2 + l + (*(u16 *)((u8 *)obj + 0x32) >> 1);
                        x &= ~255;
                        y = (dx + (a - dx) / 2 + t - 256) & ~255;
                        mask = 3;
                        ((struct Nibbles *)&obj->unk2)->hi |= 8;
                    }
                    else if ((tile[0] & 120) != 48 && (tile[0] & 120) != 56)
                    {
                        flag = pass;
                        switch ((*(u32 *)tile << 12) >> 28)
                        {
                        case 8:
                            b -= 2048;
                            break;
                        case 9:
                            t += 2048;
                            break;
                        case 11:
                            r -= 2048;
                            flag = 1;
                        case 10:
                        default:
                            if (!flag)
                                continue;
                        }
                        if (((t < prevBottom && b > top) || (b > prevTop && t < bottom)) && r <= prevLeft &&
                            r > left)
                        {
                            x = r + (*(u16 *)((u8 *)obj + 0x32) >> 1);
                            mask |= 1;
                            ((struct Nibbles *)&obj->unk2)->hi |= 8;
                        }
                    }
                }
                break;
            }
            case 3:
            {
                s32 tx = (prevRight - 256) / 4096 + pass, ty = prevTop / 4096,
                    end = (prevBottom - 256) / 4096;
                for (; ty <= end; ty++)
                {
                    s32 t, b, l, flag;
                    u8 *tile;
                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass && hA > obj->unk20 && hA > zLo && (tx << 12) < right)
                    {
                        x = (tx << 12) - (*(u16 *)((u8 *)obj + 0x32) >> 1);
                        mask |= 1;
                        ((struct Nibbles *)&obj->unk2)->hi |= 2;
                        break;
                    }
                    if (!pass && ((*(u32 *)tile << 12) >> 28) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo ||
                        hB >= (obj->unk20 + *(s32 *)&obj->unk24 + *(u16 *)&obj->unk34) || hC <= obj->unk20)
                        continue;
                    t = ty << 12;
                    b = (ty + 1) << 12;
                    l = tx << 12;
                    if (((struct Nibbles *)&tile[2])->lo == 12 && ty == prevTop / 4096)
                    {
                        s32 rr = right - l, dy = top - t;
                        if (rr - dy <= 0)
                            continue;
                        x = dy + (rr - dy) / 2 + l - (*(u16 *)((u8 *)obj + 0x32) >> 1);
                        x &= ~255;
                        y = (rr + (dy - rr) / 2 + t + (*(u16 *)((u8 *)obj + 0x36) - 256)) & ~255;
                        mask = 3;
                        ((struct Nibbles *)&obj->unk2)->hi |= 2;
                    }
                    else if (((struct Nibbles *)&tile[2])->lo == 13 && ty == end)
                    {
                        s32 rr = right - l, a;
                        if (rr - (b - bottom) <= 0)
                            continue;
                        a = bottom - t;
                        x = rr + (4096 - rr - a) / 2 + l - (*(u16 *)((u8 *)obj + 0x32) >> 1);
                        x &= ~255;
                        y = (a + (4096 - a - rr) / 2 + t - 256) & ~255;
                        mask = 3;
                        ((struct Nibbles *)&obj->unk2)->hi |= 2;
                    }
                    else if ((tile[0] & 120) != 48 && (tile[0] & 120) != 56)
                    {
                        flag = pass;
                        switch ((*(u32 *)tile << 12) >> 28)
                        {
                        case 8:
                            b -= 2048;
                            break;
                        case 9:
                            t += 2048;
                            break;
                        case 10:
                            l += 2048;
                            flag = 1;
                        default:
                            if (!flag)
                                continue;
                        }
                        if (((t < prevBottom && b > top) || (b > prevTop && t < bottom)) && l >= prevRight &&
                            l < right)
                        {
                            x = l - (*(u16 *)((u8 *)obj + 0x32) >> 1);
                            mask |= 1;
                            ((struct Nibbles *)&obj->unk2)->hi |= 2;
                        }
                    }
                }
                break;
            }
            case 4:
            {
                s32 cx = prevLeft / 4096, tx = cx - 1, cy = prevTop / 4096, ty = cy - 1;
                if ((cx << 12) > left && (cy << 12) > top)
                {
                    ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (hA > obj->unk20 && hA > zLo)
                    {
                        y = (cy << 12) + (*(u16 *)((u8 *)obj + 0x36) - 256);
                        mask |= 2;
                        ((struct Nibbles *)&obj->unk2)->hi |= 1;
                    }
                    else if (hB >= 0 && hB < (obj->unk20 + *(s32 *)&obj->unk24 + *(u16 *)&obj->unk34) &&
                             hC > obj->unk20 && hB < zHi && hC > zLo && ((ty + 1) << 12) > top)
                    {
                        y = ((ty + 1) << 12) + (*(u16 *)((u8 *)obj + 0x36) - 256);
                        mask |= 2;
                        ((struct Nibbles *)&obj->unk2)->hi |= 1;
                    }
                }
                break;
            }
            case 5:
            {
                s32 tx = (prevRight - 256) / 4096 + 1, cy = prevTop / 4096, ty = cy - 1;
                if ((tx << 12) < right && (cy << 12) > top)
                {
                    ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (hA > obj->unk20 && hA > zLo)
                    {
                        y = (cy << 12) + (*(u16 *)((u8 *)obj + 0x36) - 256);
                        mask |= 2;
                        ((struct Nibbles *)&obj->unk2)->hi |= 1;
                    }
                    else if (hB >= 0 && hB < (obj->unk20 + *(s32 *)&obj->unk24 + *(u16 *)&obj->unk34) &&
                             hC > obj->unk20 && hB < zHi && hC > zLo && ((ty + 1) << 12) > top)
                    {
                        y = ((ty + 1) << 12) + (*(u16 *)((u8 *)obj + 0x36) - 256);
                        mask |= 2;
                        ((struct Nibbles *)&obj->unk2)->hi |= 1;
                    }
                }
                break;
            }
            case 6:
            {
                s32 cx = prevLeft / 4096, tx = cx - 1, ty = (prevBottom - 256) / 4096 + 1;
                if ((cx << 12) > left && (ty << 12) < bottom)
                {
                    ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (hA > obj->unk20 && hA > zLo)
                    {
                        y = (ty << 12) - 256;
                        mask |= 2;
                        ((struct Nibbles *)&obj->unk2)->hi |= 4;
                    }
                    else if (hB >= 0 && hB < (obj->unk20 + *(s32 *)&obj->unk24 + *(u16 *)&obj->unk34) &&
                             hC > obj->unk20 && hB < zHi && hC > zLo && (ty << 12) < bottom)
                    {
                        y = (ty << 12) - 256;
                        mask |= 2;
                        ((struct Nibbles *)&obj->unk2)->hi |= 4;
                    }
                }
                break;
            }
            case 7:
            {
                s32 tx = (prevRight - 256) / 4096 + 1, ty = (prevBottom - 256) / 4096 + 1;
                if ((tx << 12) < right && (ty << 12) < bottom)
                {
                    ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (hA > obj->unk20 && hA > zLo)
                    {
                        y = (ty << 12) - 256;
                        mask |= 2;
                        ((struct Nibbles *)&obj->unk2)->hi |= 4;
                    }
                    else if (hB >= 0 && hB < (obj->unk20 + *(s32 *)&obj->unk24 + *(u16 *)&obj->unk34) &&
                             hC > obj->unk20 && hB < zHi && hC > zLo && (ty << 12) < bottom)
                    {
                        y = (ty << 12) - 256;
                        mask |= 2;
                        ((struct Nibbles *)&obj->unk2)->hi |= 4;
                    }
                }
                break;
            }
            }
            if (mask & 1)
            {
                obj->unk8 = x;
                left = x - *(u16 *)((u8 *)obj + 0x32) / 2;
                right = left + *(u16 *)((u8 *)obj + 0x32);
            }
            if (mask & 2)
            {
                obj->unkC = y;
                top = y - (*(u16 *)((u8 *)obj + 0x36) - 256);
                bottom = top + *(u16 *)((u8 *)obj + 0x36);
            }
        } while (*cmd != -1);
    }
    return ((struct Nibbles *)&obj->unk2)->hi;
}

/*
 * Settles an object after it moved from its previous position (unk18..unk24) to its new one (unk8..unk14) across
 * the tile map. The tiles under the object give the height of the ground it can stand on (groundZ) and the lowest
 * ceiling above it (ceilZ). If the ground under it is between its old and new feet, it lands on that ground;
 * otherwise it stays at its own base height. Its height (unk14) is clamped to zero and the landed flag is set.
 */
void sweep_obj_motion(struct TileObj *obj)
{
    s32 hits[4];
    s32 groundZ;
    s32 ceilZ;
    s32 baseZ;
    s32 headZ;
    u8 *tile;
    u32 cell;
    u32 kind;
    u8 landed;

    if (obj->unk8 == obj->unk18 && obj->unkC == obj->unk1C && obj->unk10 == obj->unk20 &&
        obj->unk14 == *(s32 *)&obj->unk24)
        return;
    ceilZ = 0xFFFFFF;
    groundZ = 0;
    {
        register s32 z asm("r1") = obj->unk10;
        hits[3] = z + obj->unk14;
    }
    tile = tile_query(obj->unk40, obj->unk8, obj->unkC, &hits[0], &hits[1], &hits[2], (u8)1, (u8)1);
    cell = *(u32 *)tile;
    if (hits[2] >= 0)
    {
        kind = (cell << 12) >> 28;
        if (kind == 6)
            kind = 0;
    }
    baseZ = hits[0];
    if (groundZ < hits[2])
        groundZ = hits[2];
    tile_query(obj->unk40, obj->unk8 + ((*(u16 *)((u8 *)obj + 0x32) >> 1) - 0x100),
               obj->unkC - (*(u16 *)((u8 *)obj + 0x36) - 0x100), &hits[0], &hits[1], &hits[2], (u8)0, (u8)1);
    if (hits[1] >= 0 && ceilZ > hits[1])
        ceilZ = hits[1];
    if (ceilZ == 0xFFFFFF)
        ceilZ = 0;
    headZ = hits[3];
    landed = FALSE;
    if (groundZ > 0)
    {
        if (baseZ >= groundZ)
        {
            if (baseZ > headZ)
                landed = TRUE;
        }
        else if (groundZ <= headZ)
        {
            landed = TRUE;
        }
    }
    if (landed)
    {
        obj->unk14 = headZ - groundZ;
        if (obj->unk14 < 0)
            obj->unk14 = 0;
        obj->unk10 = groundZ;
        ((struct Bit6Bits *)&obj->unk1)->bit6 = 1;
    }
    else
    {
        obj->unk14 = headZ - baseZ;
        if (obj->unk14 < 0)
            obj->unk14 = 0;
        obj->unk10 = baseZ;
        if (baseZ + obj->unk14 < 0)
        {
            obj->unk14 = 0;
            obj->unk10 = 0;
        }
        ((struct Bit6Bits *)&obj->unk1)->bit6 = 0;
    }
}

/* Looks up the map cell at (x, y) and writes three offsets taken from its 32-bit word: nibble 0 (bits
 * 20-23), nibble 1 (bits 16-19) and nibble 2 (bits 8-11), each times 0x800 and doubled when bit 31 is
 * set. outB and outC are only set when bits 20-23 are non-zero; otherwise both are -1. Returns the cell. */
u8 *cell_offsets(struct TileObj *obj, s16 x, s16 y, u32 *outA, u32 *outB, u32 *outC)
{
    u8 *cell = (u8 *)tile_ptr_at(obj->unk40, x, y);
    u32 offA = (((*(u32 *)cell << 20) >> 28) << 11) << (*(u32 *)cell >> 31);

    *outA = offA;
    if ((cell[2] & 0xF0) != 0)
    {
        u32 offB = offA + ((((*(u32 *)cell << 16) >> 28) << 11) << (*(u32 *)cell >> 31));

        *outB = offB;
        *outC = offB + ((((*(u32 *)cell << 8) >> 28) << 11) << (*(u32 *)cell >> 31));
    }
    else
    {
        *outC = -1;
        *outB = -1;
    }
    return cell;
}
