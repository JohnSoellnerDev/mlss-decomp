/* Hit boxes, zone levels and entry contacts: box table lookup, zone offsets, anim code reset,
 * overlap test and push-out. */

#include "global.h"
#include "struct/bit6_byte.h"
#include "structs.h"
#include "ram_routines.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"

struct SlotBuf
{
    u8 value;
    u8 prev;
    u8 filler2[0x0E];
    u8 pair[2];
    u8 unk12;
    s8 unk13;
    u8 filler14[2];
    u8 unk16;
};

struct Flag7Byte
{
    u8 lo7 : 7;
    u8 bit7 : 1;
};

struct Bits6Low
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 rest : 2;
};

struct Lo4Hi2Byte
{
    u8 lo4 : 4;
    u8 hi2 : 2;
    u8 rest : 2;
};

struct SpriteObj
{
    u16 posX;
    u16 posY;
    u8 filler4[0xA];
    u16 unkE;
    u8 filler10;
    u8 flags11;
    u8 flags12;
    u8 filler13[0x1C - 0x13];
    u16 unk1C;
    u8 unk1E;
    u8 flags1F;
};

/* SpriteObj.flags1F as sync_levels_with_list reads it: two 2-bit layer levels, byte-wide. */
struct LevelBits
{
    u8 lo : 2;
    u8 hi : 2;
    u8 rest : 4;
} __attribute__((packed));
#define SPRITE_LEVELS(sprite) ((struct LevelBits *)&(sprite)->flags1F)

struct UnitObj
{
    s8 unk0;            /* variant54 of the first unit it touched (-1: none), see obj_resolve_entry_contacts */
    u8 unk1;            /* variant54 of the unit it stands on */
    u8 filler2[4 - 2];
    s16 state4;
    s16 unk6;           /* x in pixels (sync_levels_with_list compares it) */
    u8 filler8[0xC - 8];
    s32 x;
    s32 y;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 flags24;
    u8 flags25;
    u8 flags26;         /* bit 1: the layer the unit is on (find_zone_offset) */
    u8 filler27[0x29 - 0x27];
    s8 unk29;
    u8 filler2A[0x2C - 0x2A];
    s16 unk2C;
    u8 filler2E[0x34 - 0x2E];
    s32 unk34;          /* where it is heading (x, y) */
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    u16 unk4C;
    u8 filler4E[0x54 - 0x4E];
    u8 variant54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 filler20F;
    u8 flags210;
    u8 filler211;
    u8 flags212;
    u8 filler213;
    u8 bits214;
    u8 filler215;
    u8 flags216;        /* bit 7: id218 is one of the default sprites (0x1001, 0x1002, 0x1028) */
    u8 flags217;        /* bit 0: sync_levels_with_list changed its sub's layer bits */
    u16 id218;          /* body sprite id, loaded into sub by obj_set_id */
    u8 filler21A[0x21E - 0x21A];
    u16 pos21E;
    u8 filler220[0x238 - 0x220];
    s8 link238;         /* list index of the unit it stands on (-1: none) */
    u8 filler239[0x242 - 0x239];
    s16 unk242;
    s16 unk244;
    u8 filler246[0x258 - 0x246];
    s32 unk258;
    s32 counter25C;
    u8 filler260[0x264 - 0x260];
    s16 unk264;
    s16 unk266;
    u8 filler268[0x26C - 0x268];
    u16 entryKey;       /* 0xFFFF while entry26E is free */
    u8 entry26E;        /* palette slot in entryTable the sprite holds (0xFF: none) */
    u8 filler26F;
    s16 unk270;         /* box: y offset, width, height and depth (8.8) */
    u16 width272;
    u16 unk274;         /* height added to unk14 + unk18 when comparing levels */
    u16 unk276;
    u16 unk278;
    u8 filler27A[2];
    u16 unk27C;
    u8 filler27E[0x282 - 0x27E];
    u8 width282;        /* overlap box width in pixels (sync_levels_with_list) */
    u8 depth283;        /* overlap box depth in pixels */
    u8 filler284[0x290 - 0x284];
    u8 *layer290;       /* the map its tiles are read from (tile_query) */
    struct SpriteObj *sub;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;
    u8 flags2B6;
    u8 filler2B7[0x334 - 0x2B7];
    void *entryTable;
    u8 filler338[0x33C - 0x338];
    u8 unk33C;
    u8 filler33D;
    u8 unk33E;
    u8 filler33F;
    u8 unk340;
    u8 filler341;
    u8 unk342;
    u8 filler343[0x346 - 0x343];
    u8 width346;        /* box size in pixels (positions are 8.8) */
    u8 depth347;
    u8 filler348[0x350 - 0x348];
    u8 flags350;
    u8 flags351;
    u8 flags352;        /* bits 0-5: the state's code from gAttachedSpriteCodePtrTable; bit 7: which of the pair */
    u8 flags353;
    u8 filler354;
    u8 flags355;
    u16 unk356;
    u8 flags358;
    u8 flags359;
    u8 flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct SlotBuf *slots;
    struct SpriteObj *aux36C;
    u16 auxId370;
    s8 auxOfs372;
    s8 auxOfs373;
    s8 auxOfs374;
};

extern u8 *gAttachedSpriteCodePtrTable[];

/* UnitObj.flags20C: bit 0 set while the unit takes part in contacts, bit 5 when it pushes the
   units it runs into, bit 6 when they can push it. */
struct PushBits
{
    u8 active : 1;
    u8 lo4 : 4;
    u8 pushes : 1;
    u8 pushable : 1;
    u8 bit7 : 1;
} __attribute__((packed));

/* UnitObj.flags20D bits 0 and 1: pushed by and pushing the units of flags20E bits 3-5. */
struct PushBits20D
{
    u8 pushable : 1;
    u8 pushes : 1;
    u8 rest : 6;
} __attribute__((packed));

/* The same bits as obj_resolve_entry_contacts' entry check reads them: can anything push the
   unit at all (flags20C bit 6 or flags20D bit 0)? */
struct Pushable20C
{
    u32 lo6 : 6;
    u32 pushable : 1;
    u32 bit7 : 1;
} __attribute__((packed));

struct Pushable20D
{
    u32 pushable : 1;
    u32 rest : 7;
} __attribute__((packed));

/* UnitObj.flags24: bits 0-2 the facing, bits 3-6 the sides it was pushed from (1, 2, 4, 8). */
struct SideBits24
{
    u32 dir : 3;
    u32 side : 4;
    u32 hi1 : 1;
} __attribute__((packed));

/* UnitObj.flags25: bit 1 set when it touched another unit, bit 2 when that one was an object
   with flags20E bits 3-5 set. */
struct TouchBits25
{
    u8 lo1 : 1;
    u8 touched : 1;
    u8 touchedObj : 1;
    u8 rest : 5;
} __attribute__((packed));

/* UnitObj.flags24 read as a halfword: bits 7-8 how it touches the unit above or below it
   (1: from below, 2: on top of it). */
struct VertBits24
{
    u32 lo : 7;
    u32 vert : 2;
    u32 hi : 7;
} __attribute__((packed, aligned(2)));

/* The bottom of the unit's box: unk14, moved by unk18 while that is above 0 (or below 0 while
   unk40 is too). */
static inline s32 obj_box_bottom(struct UnitObj *obj)
{
    s32 z = obj->unk14;

    if (obj->unk18 > 0 || (obj->unk18 < 0 && obj->unk40 < 0))
        z += obj->unk18;
    return z;
}

/* The objects in obj_resolve_entry_contacts' list: one with flags20E bits 3-5 == 3 carries
   another one at 0x344. */
struct ContactLink
{
    u8 filler0[0x344];
    struct UnitObj *next;
};

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
void *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, ByteArg flag);

/* One zone of a table find_zone_offset searches: a box in tiles, the layer it is on and the
   direction class it wants; flagsA bit 1 marks the table's last entry. */
struct ZoneEntry
{
    u8 x0;
    u8 y0;
    u8 x1;
    u8 y1;
    u8 bit0 : 1;
    u8 dir : 3;
    u8 layer : 1;
    u8 rest : 3;
    u8 filler5[5];
    u8 flagsA;
    u8 fillerB;
};

extern const u16 gTableCornerMask;
extern const u8 gTableDirClass[];
void sync_levels_with_list(struct UnitObj *obj, struct UnitObj **list, s32 count)
{
    s32 i;

    if (obj->flags216 & 0x20)
        return;
    if ((*(u32 *)&obj->flags20C & 0x02001000) != 0x02001000)
        return;
    for (i = 0; i < count; i++, list++)
    {
        struct UnitObj *other = *list;
        s32 x;
        s32 halfW;
        s32 y;

        if (obj->variant54 == other->variant54)
            continue;
        if (other->flags216 & 0x20)
            continue;
        if ((*(u32 *)&other->flags20C & 0x02001000) != 0x02001000)
            continue;
        x = obj->unk6;
        halfW = obj->width282 >> 1;
        if (x - halfW >= other->unk6 + (other->width282 >> 1))
            continue;
        if (x + halfW <= other->unk6 - (other->width282 >> 1))
            continue;
        y = (s16)obj->sub->posY;
        if (y >= (s16)other->sub->posY + other->depth283)
            continue;
        if (y <= (s16)other->sub->posY - other->depth283)
            continue;
        if ((obj->y / 0x100 >= other->y / 0x100
             || obj->unk14 + obj->unk18 >= other->unk14 + other->unk18 + other->unk274)
            && !(obj->flags352 & 0x40))
        {
            if (y - 0x10 < (s16)other->sub->posY && SPRITE_LEVELS(obj->sub)->hi > SPRITE_LEVELS(other->sub)->hi)
                SPRITE_LEVELS(obj->sub)->hi = SPRITE_LEVELS(other->sub)->hi;
            if ((s16)obj->sub->posY - obj->depth283 < (s16)other->sub->posY - 0x10
                && SPRITE_LEVELS(obj->sub)->lo > SPRITE_LEVELS(other->sub)->lo)
                SPRITE_LEVELS(obj->sub)->lo = SPRITE_LEVELS(other->sub)->lo;
            if ((s16)obj->sub->posY - 0x10 > (s16)other->sub->posY
                && SPRITE_LEVELS(obj->sub)->lo > SPRITE_LEVELS(other->sub)->hi)
                SPRITE_LEVELS(obj->sub)->lo = SPRITE_LEVELS(other->sub)->hi;
            if ((s16)obj->sub->posY < (s16)other->sub->posY
                && SPRITE_LEVELS(obj->sub)->hi > SPRITE_LEVELS(other->sub)->lo)
                SPRITE_LEVELS(obj->sub)->hi = SPRITE_LEVELS(other->sub)->lo;
            if ((*(u32 *)&obj->bits214 & 0x1E000) == (*(u32 *)&other->bits214 & 0x1E000)
                && obj->sub->unkE >= other->sub->unkE)
                obj->sub->unkE = other->sub->unkE - 1;
        }
        else
        {
            if ((s16)other->sub->posY - 0x10 < (s16)obj->sub->posY
                && SPRITE_LEVELS(other->sub)->hi > SPRITE_LEVELS(obj->sub)->hi)
            {
                SPRITE_LEVELS(other->sub)->hi = SPRITE_LEVELS(obj->sub)->hi;
                ((struct Bit0Byte *)&other->flags217)->bit0 = 1;
            }
            if ((s16)other->sub->posY - other->depth283 < (s16)obj->sub->posY - 0x10
                && SPRITE_LEVELS(other->sub)->lo > SPRITE_LEVELS(obj->sub)->lo)
            {
                SPRITE_LEVELS(other->sub)->lo = SPRITE_LEVELS(obj->sub)->lo;
                ((struct Bit0Byte *)&other->flags217)->bit0 = 1;
            }
            if ((s16)other->sub->posY - 0x10 > (s16)obj->sub->posY
                && SPRITE_LEVELS(other->sub)->lo > SPRITE_LEVELS(obj->sub)->hi)
            {
                SPRITE_LEVELS(other->sub)->lo = SPRITE_LEVELS(obj->sub)->hi;
                ((struct Bit0Byte *)&other->flags217)->bit0 = 1;
            }
            if ((s16)other->sub->posY < (s16)obj->sub->posY
                && SPRITE_LEVELS(other->sub)->hi > SPRITE_LEVELS(obj->sub)->lo)
            {
                SPRITE_LEVELS(other->sub)->hi = SPRITE_LEVELS(obj->sub)->lo;
                ((struct Bit0Byte *)&other->flags217)->bit0 = 1;
            }
            if ((*(u32 *)&other->bits214 & 0x1E000) == (*(u32 *)&obj->bits214 & 0x1E000)
                && other->sub->unkE >= obj->sub->unkE)
                other->sub->unkE = obj->sub->unkE - 1;
        }
    }
}

/* Finds the first hit box in boxTable (11-byte entries) that the unit obj
   stands inside, in pixels. Boxes whose flags & 3 is 0 widen by the unit's
   footprint (unitW, unitH). Returns the box, or 0 when the unit is in none. */
u8 *find_table_entry(struct UnitObj *obj, u8 *boxTable)
{
    s32 unitX;
    s32 unitY;
    s32 unitZ;
    u16 unitW;
    s32 unitH;
    s32 boxCount;
    s32 i;
    s32 left;
    s32 right;
    s32 lastX;
    s32 top;
    s32 bottom;
    s32 lastY;
    s32 zBase;
    s32 zTop;
    s32 zSpan;
    s32 zHeight;
    u8 *box;

    if ((*(u32 *)&obj->flags20C & 0x01000001) == 0x01000001)
    {
        unitX = obj->x / 0x100;
        unitY = obj->y / 0x100;
        unitZ = (obj->unk14 + obj->unk18) / 0x100;
        unitW = obj->unk278 >> 8;
        unitH = obj->unk27C >> 8;
        /* boxTable[4]: box count; boxTable[5..6]: offset back to the first box */
        boxCount = boxTable[4];
        box = boxTable - ((boxTable[6] << 8) | boxTable[5]);
        for (i = 0; i < boxCount; i++, box += 11)
        {
            left = box[0] << 4;
            right = left + (box[2] << 4);
            lastX = right - 1;
            top = box[1] << 4;
            bottom = top + (box[3] << 4);
            lastY = bottom - 1;
            zBase = (box[4] & 0x7F) << 3;
            zHeight = box[5] & 0x7F;
            zSpan = 0xFF << 3;
            if (zHeight != 0x7F)
                zSpan = zHeight << 3;
            zTop = zBase + zSpan;
            if ((box[6] & 3) == 0)
            {
                left -= unitW >> 1;
                lastX += unitW >> 1;
                top -= 1;
                lastY = bottom + (unitH - 2);
            }
            else
            {
                left += 4;
                lastX = right - 5;
                top += 7;
            }
            if (unitX < left || unitX > lastX || unitY < top || unitY > lastY || unitZ < zBase || unitZ > zTop)
                continue;
            if (zSpan == 0 && obj->unk18 > 0)
                continue;
            return box;
        }
    }
    return 0;
}

struct ZoneEntry *find_zone_offset(struct UnitObj *obj, struct ZoneEntry *e, s32 *outX, s32 *outY, ByteArg groundedArg, ByteArg useDirArg)
{
    u32 grounded = groundedArg.value;
    u32 useDir = useDirArg.value;
    s32 outA;
    s32 outB;
    s32 outC;
    s32 x0;
    s32 x1;
    s32 y0;
    s32 y1;
    u8 mask;
    s32 z;
    const u8 *dir;
    u32 k;
    s32 j;
    u32 w;

    if (grounded && obj->unk18 != 0)
        return NULL;
    if (e == NULL)
        return NULL;
    w = obj->width346;
    x0 = obj->x - ((w >> 1) << 8);
    x1 = x0 + ((w - 1) << 8);
    if (x0 < 0 || y0 < 0)
        return NULL;
    y0 = obj->y - ((obj->depth347 - 1) << 8);
    y1 = y0 + ((obj->depth347 - 1) << 8);
    mask = 0;
    z = obj->unk14 / 0x1000;

    tile_query(obj->layer290, x0, y0, &outA, &outB, &outC, (u8)0, (u8)((obj->flags20D >> 3) & 1));
    if (z == outA / 0x1000 || (outC != -1 && z == outC / 0x1000))
        mask |= 1;
    tile_query(obj->layer290, x1, y0, &outA, &outB, &outC, (u8)0, (u8)((obj->flags20D >> 3) & 1));
    if (z == outA / 0x1000 || (outC != -1 && z == outC / 0x1000))
        mask |= 2;
    tile_query(obj->layer290, x0, y1, &outA, &outB, &outC, (u8)0, (u8)((obj->flags20D >> 3) & 1));
    if (z == outA / 0x1000 || (outC != -1 && z == outC / 0x1000))
        mask |= 4;
    tile_query(obj->layer290, x1, y1, &outA, &outB, &outC, (u8)0, (u8)((obj->flags20D >> 3) & 1));
    if (z == outA / 0x1000 || (outC != -1 && z == outC / 0x1000))
        mask |= 8;

    if (!((gTableCornerMask >> mask) & 1))
        return NULL;

    x0 /= 0x1000;
    x1 /= 0x1000;
    y0 /= 0x1000;
    y1 /= 0x1000;
    switch (mask)
    {
    case 1:
        x1 = x0;
        y1 = y0;
        break;
    case 2:
        x0 = x1;
        y0 = y1;
        break;
    case 3:
        y1 = y0;
        break;
    case 4:
        x1 = x0;
        y0 = y1;
        break;
    case 5:
        x1 = x0;
        break;
    case 8:
        x0 = x1;
        y0 = y1;
        break;
    case 10:
        x0 = x1;
        break;
    case 12:
        y0 = y1;
        break;
    case 15:
        break;
    }

    if (useDir)
        dir = &gTableDirClass[(u32)obj->flags24 << 29 >> 29];
    for (;;)
    {
        if ((u32)x0 >= e->x0 && (u32)x1 <= e->x1 && (u32)y0 >= e->y0 && (u32)y1 <= e->y1
            && ((u32)obj->flags26 << 30 >> 31) == e->layer)
        {
            if (useDir)
            {
                k = e->dir;
                for (j = 0; j < 3; j++)
                {
                    if (dir[j] == k)
                    {
                        *outX = obj->x - (e->x0 << 12);
                        *outY = obj->y - (e->y0 << 12);
                        return e;
                    }
                }
            }
            else
            {
                *outX = obj->x - (e->x0 << 12);
                *outY = obj->y - (e->y0 << 12);
                return e;
            }
        }
        if (e->flagsA & 2)
            goto not_found;
        e++;
    }
not_found:
    return NULL;
}

/*
 * Resets the unit's link and animation fields, then looks up the 6-bit code
 * for its current state (unit->state4) in the table of its side of the pair
 * (bit 7 of flags352), or uses 2 when flags351 bit 7 is set, and stores the
 * code's bits one by one in flags352 bits 0-5.
 */
void obj_reset_anim_code(struct UnitObj *unit)
{
    u8 code;
    s32 one;

    obj_reset_link_fields((struct FieldObj *)unit);
    ((struct Flag7Byte *)&unit->unk33C)->lo7 = 0x7F;
    ((struct Bit6Byte *)&unit->flags350)->bit6 = 0;
    ((struct Flag7Byte *)&unit->unk33C)->bit7 = 0;
    ((struct Lo4Hi2Byte *)&unit->flags350)->lo4 = 0;
    ((struct Lo4Hi2Byte *)&unit->flags350)->hi2 = 0;
    unit->unk33E = 0xFF;
    unit->unk340 = 0;
    unit->unk342 = 0xFF;
    ((struct Bit6Byte *)&unit->flags353)->bit6 = 0;
    if (unit->flags351 & 0x80)
        code = 2;
    else
        code = gAttachedSpriteCodePtrTable[(unit->flags352 >> 7) ^ 1][unit->state4];
    one = 1;
    ((struct Bits6Low *)&unit->flags352)->b0 = code & one;
    code >>= 1;
    ((struct Bits6Low *)&unit->flags352)->b1 = code & one;
    code >>= 1;
    ((struct Bits6Low *)&unit->flags352)->b2 = code & one;
    code >>= 1;
    ((struct Bits6Low *)&unit->flags352)->b3 = code & one;
    code >>= 1;
    ((struct Bits6Low *)&unit->flags352)->b4 = code & one;
    code >>= 1;
    ((struct Bits6Low *)&unit->flags352)->b5 = code & one;
}

void obj_resolve_entry_contacts(struct UnitObj *obj, struct UnitObj **list, s32 count, u8 flag)
{
    s32 left;
    s32 top;
    s32 z;
    u16 best;

    if (!(obj->flags20C & 1))
        return;
    if (obj->flags216 & 0x20)
        return;
    if (!(((struct Pushable20C *)&obj->flags20C)->pushable | ((struct Pushable20D *)&obj->flags20D)->pushable))
        return;
    left = obj->x - (obj->width272 >> 1);
    top = obj->y;
    z = obj->unk14;
    if (obj->unk18 > 0 || (obj->unk18 < 0 && obj->unk40 < 0))
        z += obj->unk18;
    best = (obj->link238 != -1)
        ? obj->unk14 + obj->unk18 - (list[obj->link238]->unk14 + list[obj->link238]->unk18)
        : 0;
    {
        s32 n;
        struct UnitObj *e;

        n = (obj->flags20D & 1) ? count : 2;
        for (; n != 0; n--, list++)
        {
            e = *list;
            if (obj->variant54 != e->variant54 && (flag == 0 || (e->flags210 & 0x20)))
            {
                s32 hops;
                u32 push;
                u32 pushed;
                struct UnitObj *next;

                hops = 0;
                while (1)
                {
                    if (!(e->flags20C & 1))
                        goto skip;
                    if ((e->flags216 & 0x20) && e->variant54 != obj->unk29)
                        goto skip;
                    if (e->unk29 == obj->variant54)
                        goto skip;
                    if (!(e->flags20E & 0x38))
                    {
                        push = ((struct PushBits *)&obj->flags20C)->pushable & ((struct PushBits *)&e->flags20C)->pushes;
                        pushed = ((struct PushBits *)&e->flags20C)->pushable & ((struct PushBits *)&obj->flags20C)->pushes;
                    }
                    else
                    {
                        push = ((struct PushBits20D *)&obj->flags20D)->pushable & ((struct PushBits *)&e->flags20C)->pushes;
                        pushed = ((struct PushBits *)&e->flags20C)->pushable & ((struct PushBits20D *)&obj->flags20D)->pushes;
                    }
                    if (push)
                    {
                        s32 ew, eh, eyo, ow, oh, oyo;
                        s32 ex, ey, ez, ox, oy, oz;
                        s32 dx, dy, dz;

                        ew = e->width272;
                        ex = e->x - (e->width272 >> 1);
                        ow = obj->width272;
                        ox = left;
                        if (ex < ox)
                            dx = ex + ew - ox;
                        else
                            dx = ow + ox - ex;
                        if (dx <= 0)
                            goto skip;
                        eyo = e->unk270;
                        eh = e->unk276;
                        ey = e->y + eyo;
                        oyo = obj->unk270;
                        oh = obj->unk276;
                        oy = top + oyo;
                        if (ey > oy)
                            dy = oy - (ey - eh);
                        else
                            dy = ey - (oy - oh);
                        if (dy <= 0)
                            goto skip;
                        oz = z;
                        ez = obj_box_bottom(e);
                        if (ez <= oz)
                        {
                            dz = ez + e->unk274 - oz;
                            if (dz <= 0 && ez + e->unk274 >= obj->unk14
                                && (obj->link238 == -1 || -dz < (s16)best))
                            {
                                best = -dz;
                                obj->link238 = e->variant54;
                            }
                        }
                        else
                        {
                            dz = oz + obj->unk274 - ez;
                        }
                        if (dz >= 0)
                        {
                            s32 side, eside, vert, evert, kind;
                            s32 sx, esx, sy, esy;
                            u32 dir;

                            side = 0;
                            eside = 0;
                            vert = 0;
                            evert = 0;
                            if (obj->unk29 == e->variant54)
                            {
                                vert = 2;
                                evert = 1;
                            }
                            else if (obj->unk3C + obj->unk40 + obj->unk274 <= ez)
                            {
                                vert = 1;
                                evert = 2;
                            }
                            else if (obj->unk3C + obj->unk40 >= ez + e->unk274)
                            {
                                vert = 2;
                                evert = 1;
                            }
                            if ((e->flags20E & 0x80) && vert == 2)
                            {
                                if (obj->unk29 != e->variant54)
                                    obj->unk18 = (obj->unk18 + dz) & ~0xFF;
                                obj->link238 = e->variant54;
                                obj->unk1 = e->variant54;
                                best = 0;
                                if (obj->flags2B5 & 8)
                                    obj_stop_motion((struct FieldObj *)obj);
                                else if (obj->counter25C >= 0)
                                    obj_reset_move_state((struct FieldObj *)obj);
                            }
                            else if (vert == 1)
                            {
                                if ((obj->unk4C & 0x180) != 0x80 && e->unk29 != obj->variant54)
                                {
                                    obj->unk18 -= dz;
                                    if (obj->counter25C >= 0 && obj->unk258 > 0)
                                        obj->unk258 = -obj->unk258;
                                }
                            }
                            else
                            {
                                kind = 0;
                                if (!(e->flags20E & 0x80))
                                {
                                    if (ez <= oz && obj->unk40 > 0)
                                    {
                                        ew = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ew * dz, e->unk274);
                                        ex = e->x - ew / 2;
                                        eh = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(eh * dz, e->unk274);
                                        eyo = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(eyo * dz, e->unk274);
                                        ey = e->y + eyo;
                                        kind = 1;
                                    }
                                    else if (vert == 0 && oz <= ez && e->unk40 > 0)
                                    {
                                        ow = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ow * dz, obj->unk274);
                                        ox = obj->x - ow / 2;
                                        oh = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(oh * dz, obj->unk274);
                                        oyo = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(oyo * dz, obj->unk274);
                                        oy = obj->y + oyo;
                                        kind = 2;
                                    }
                                    if (kind != 0)
                                    {
                                        if (ex < ox)
                                            dx = ex + ew - ox;
                                        else
                                            dx = ow + ox - ex;
                                        if (dx <= 0)
                                            goto skip;
                                        if (ey > oy)
                                            dy = oy - (ey - eh);
                                        else
                                            dy = ey - (oy - oh);
                                        if (dy <= 0)
                                            goto skip;
                                    }
                                }
                                sx = obj->unk34;
                                esx = e->unk34;
                                sy = obj->unk38;
                                esy = e->unk38;
                                if (sx == esx && sy == esy)
                                {
                                    dir = ((struct SideBits24 *)&obj->flags24)->dir;
                                    if (dir < 2)
                                    {
                                        side = 1;
                                        eside = 4;
                                    }
                                    else if (dir < 3)
                                    {
                                        side = 8;
                                        eside = 2;
                                    }
                                    else if (dir < 6)
                                    {
                                        side = 4;
                                        eside = 1;
                                    }
                                    else if (dir < 7)
                                    {
                                        side = 2;
                                        eside = 8;
                                    }
                                    else
                                    {
                                        side = 1;
                                        eside = 4;
                                    }
                                }
                                else
                                {
                                    s32 oh2 = oh;
                                    s32 eh2 = eh;
                                    s32 oyo2 = oyo;
                                    s32 eyo2 = eyo;

                                    if (kind == 1)
                                    {
                                        s32 ob = obj->unk3C + obj->unk40;
                                        s32 eb = e->unk3C + e->unk40;
                                        s32 d = eb + e->unk274 - ob;

                                        eh2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk276 * d, e->unk274);
                                        eyo2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk270 * d, e->unk274);
                                    }
                                    else if (kind == 2)
                                    {
                                        s32 ob = obj->unk3C + obj->unk40;
                                        s32 eb = e->unk3C + e->unk40;
                                        s32 d = ob + obj->unk274 - eb;

                                        oh2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unk276 * d, obj->unk274);
                                        oyo2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unk270 * d, obj->unk274);
                                    }
                                    if (sy + oyo2 - oh2 < esy + eyo2 && sy + oyo2 > esy + eyo2 - eh2)
                                    {
                                        if (obj->unk34 < e->unk34)
                                        {
                                            side = 2;
                                            eside = 8;
                                        }
                                        else
                                        {
                                            side = 8;
                                            eside = 2;
                                        }
                                    }
                                    else if (obj->unk38 > e->unk38)
                                    {
                                        side = 1;
                                        eside = 4;
                                    }
                                    else
                                    {
                                        side = 4;
                                        eside = 1;
                                    }
                                }
                                if (side == 8)
                                {
                                    if (obj->x < obj->unk34 || (kind == 1 && obj->unk40 > 0))
                                    {
                                        s32 lim, pos;

                                        if (pushed || ((obj->flags20D & 0x40) && (obj->unk18 > 0 || obj->unk40 > 0)))
                                            lim = e->x + ((e->width272 + obj->width272) >> 1);
                                        else
                                            lim = obj->unk34;
                                        pos = e->x + (ew + ow) / 2;
                                        if (pos > lim)
                                            pos = lim;
                                        if (pos > obj->x)
                                            obj->x = pos;
                                    }
                                }
                                else if (side == 2)
                                {
                                    if (obj->x > obj->unk34 || (kind == 1 && obj->unk40 > 0))
                                    {
                                        s32 lim, pos;

                                        if (pushed || ((obj->flags20D & 0x40) && (obj->unk18 > 0 || obj->unk40 > 0)))
                                            lim = e->x - ((e->width272 + obj->width272) >> 1);
                                        else
                                            lim = obj->unk34;
                                        pos = e->x - (ew + ow) / 2;
                                        if (pos < lim)
                                            pos = lim;
                                        if (pos < obj->x)
                                            obj->x = pos;
                                    }
                                }
                                else if (side == 1)
                                {
                                    if (obj->y < obj->unk38 || (kind == 1 && obj->unk40 > 0))
                                    {
                                        s32 lim, pos;

                                        if (pushed || ((obj->flags20D & 0x40) && (obj->unk18 > 0 || obj->unk40 > 0)))
                                            lim = e->y + (e->unk270 + obj->unk276 - obj->unk270);
                                        else
                                            lim = obj->unk38;
                                        pos = e->y + (eyo + oh - oyo);
                                        if (pos > lim)
                                            pos = lim;
                                        if (pos > obj->y)
                                            obj->y = pos;
                                    }
                                }
                                else
                                {
                                    if (obj->y > obj->unk38 || (kind == 1 && obj->unk40 > 0))
                                    {
                                        s32 lim, pos;

                                        if (pushed || ((obj->flags20D & 0x40) && (obj->unk18 > 0 || obj->unk40 > 0)))
                                            lim = e->y + (e->unk270 - e->unk276 - obj->unk270);
                                        else
                                            lim = obj->unk38;
                                        pos = e->y + (eyo - eh - oyo);
                                        if (pos < lim)
                                            pos = lim;
                                        if (pos < obj->y)
                                            obj->y = pos;
                                    }
                                }
                            }
                            if (push)
                            {
                                ((struct SideBits24 *)&obj->flags24)->side |= side;
                                ((struct VertBits24 *)&obj->flags24)->vert |= vert;
                                if (obj->unk0 == -1)
                                    obj->unk0 = e->variant54;
                                if (!(e->flags20E & 0x38))
                                    ((struct TouchBits25 *)&obj->flags25)->touched = 1;
                                else
                                    ((struct TouchBits25 *)&obj->flags25)->touchedObj = 1;
                            }
                            if (pushed)
                            {
                                ((struct SideBits24 *)&e->flags24)->side |= eside;
                                ((struct VertBits24 *)&e->flags24)->vert |= evert;
                                if (obj->unk0 == -1)
                                    obj->unk0 = e->variant54;
                                ((struct TouchBits25 *)&e->flags25)->touched = 1;
                            }
                        }
                    }
                skip:
                    if ((e->flags20E & 0x38) != 0x18)
                        break;
                    next = ((struct ContactLink *)e)->next;
                    if (next == NULL || !(next->flags20C & 1))
                        break;
                    e = next;
                    if (++hops > 1)
                        break;
                }
            }
        }
    }
    if ((obj->flags24 & 0x78) && (obj->flags2B5 & 7) && (obj->flags2B6 & 0x40))
    {
        obj_finish_move_step((struct FieldObj *)obj);
        obj_stop_motion((struct FieldObj *)obj);
    }
}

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
struct HitKind350
{
    u16 dir : 4;
    u16 kind : 2;
    u16 rest : 2;
};

/* Works out on which side the box of obj touches the box of other (bits 0-3: 1, 2, 4 or 8)
 * and how (bits 4-5: 0, 1 or 2), stores both in unk350 and returns them, or 0 when the boxes
 * do not touch. */
u8 obj_push_out(struct BoxObj *obj, struct BoxObj *other)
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
                    ((struct HitKind350 *)&obj->unk350)->dir = bits;
                    ((struct HitKind350 *)&obj->unk350)->kind = kind;
                    return bits | (kind << 4);
                }
            }
        }
    }
    return 0;
}

/* Returns 1 when the boxes of obj and other overlap in x, y and z, 0 otherwise. other has to be
 * active (bits 0 and 5 of unk20C set, bit 5 of unk216 clear) and in another group than obj. */
u8 objects_overlap(struct BoxObj *obj, struct BoxObj *other)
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
