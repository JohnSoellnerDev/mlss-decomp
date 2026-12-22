/* Hit boxes, zone levels and entry contacts: box table lookup, zone offsets, anim code reset,
 * overlap test and push-out. */

#include "global.h"
#include "struct/bit6_byte.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"
#include "struct/sprite.h"
#include "field/obj_entry_update.h"
#include "struct/slot_buf.h"
#include "struct/flag7_byte.h"
#include "struct/field_obj.h"
#include "field/obj_boxes.h"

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

extern u8 *gAttachedSpriteCodePtrTable[];

/* FieldObj.flags20C: bit 0 set while the unit takes part in contacts, bit 5 when it pushes the
   units it runs into, bit 6 when they can push it. */
struct PushBits
{
    u8 active : 1;
    u8 lo4 : 4;
    u8 pushes : 1;
    u8 pushable : 1;
    u8 bit7 : 1;
} __attribute__((packed));

/* FieldObj.flags20D bits 0 and 1: pushed by and pushing the units of flags20E bits 3-5. */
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

/* FieldObj.flags24: bits 0-2 the facing, bits 3-6 the sides it was pushed from (1, 2, 4, 8). */
struct SideBits24
{
    u32 dir : 3;
    u32 side : 4;
    u32 hi1 : 1;
} __attribute__((packed));

/* FieldObj.flags25: bit 1 set when it touched another unit, bit 2 when that one was an object
   with flags20E bits 3-5 set. */
struct TouchBits25
{
    u8 lo1 : 1;
    u8 touched : 1;
    u8 touchedObj : 1;
    u8 rest : 5;
} __attribute__((packed));

/* FieldObj.flags24 read as a halfword: bits 7-8 how it touches the unit above or below it
   (1: from below, 2: on top of it). */
struct VertBits24
{
    u32 lo : 7;
    u32 vert : 2;
    u32 hi : 7;
} __attribute__((packed, aligned(2)));

/* The bottom of the unit's box: unk14, moved by unk18 while that is above 0 (or below 0 while
   unk40 is too). */
static inline s32 obj_box_bottom(struct FieldObj *obj)
{
    s32 z = obj->posZ;

    if (obj->zOffset > 0 || (obj->zOffset < 0 && obj->prev.zOffset < 0))
        z += obj->zOffset;
    return z;
}

/* The objects in obj_resolve_entry_contacts' list: one with flags20E bits 3-5 == 3 carries
   another one at 0x344. */
struct ContactLink
{
    u8 filler0[0x344];
    struct FieldObj *next;
};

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

void sync_levels_with_list(struct FieldObj *obj, struct FieldObj **list, s32 count)
{
    s32 i;

    if (obj->flags.bytes.b216 & 0x20)
        return;
    if ((*(u32 *)&obj->flags.bytes.b20C & 0x02001000) != 0x02001000)
        return;
    for (i = 0; i < count; i++, list++)
    {
        struct FieldObj *other = *list;
        s32 x;
        s32 halfW;
        s32 y;

        if (obj->index == other->index)
            continue;
        if (other->flags.bytes.b216 & 0x20)
            continue;
        if ((*(u32 *)&other->flags.bytes.b20C & 0x02001000) != 0x02001000)
            continue;
        x = obj->screenX;
        halfW = obj->spriteWidth >> 1;
        if (x - halfW >= other->screenX + (other->spriteWidth >> 1))
            continue;
        if (x + halfW <= other->screenX - (other->spriteWidth >> 1))
            continue;
        y = obj->sprite->y;
        if (y >= other->sprite->y + other->spriteHeight)
            continue;
        if (y <= other->sprite->y - other->spriteHeight)
            continue;
        if ((obj->posY / 0x100 >= other->posY / 0x100 ||
             obj->posZ + obj->zOffset >= other->posZ + other->zOffset + other->boxHeight) &&
            !(obj->u.bro.touch.bytes.b352 & 0x40))
        {
            if (y - 0x10 < other->sprite->y &&
                obj->sprite->unk1F.bits.prio1 > other->sprite->unk1F.bits.prio1)
                obj->sprite->unk1F.bits.prio1 = other->sprite->unk1F.bits.prio1;
            if (obj->sprite->y - obj->spriteHeight < other->sprite->y - 0x10 &&
                obj->sprite->unk1F.bits.prio0 > other->sprite->unk1F.bits.prio0)
                obj->sprite->unk1F.bits.prio0 = other->sprite->unk1F.bits.prio0;
            if (obj->sprite->y - 0x10 > other->sprite->y &&
                obj->sprite->unk1F.bits.prio0 > other->sprite->unk1F.bits.prio1)
                obj->sprite->unk1F.bits.prio0 = other->sprite->unk1F.bits.prio1;
            if (obj->sprite->y < other->sprite->y &&
                obj->sprite->unk1F.bits.prio1 > other->sprite->unk1F.bits.prio0)
                obj->sprite->unk1F.bits.prio1 = other->sprite->unk1F.bits.prio0;
            if ((*(u32 *)&obj->flags.bytes.b214 & 0x1E000) == (*(u32 *)&other->flags.bytes.b214 & 0x1E000) &&
                obj->sprite->unkE >= other->sprite->unkE)
                obj->sprite->unkE = other->sprite->unkE - 1;
        }
        else
        {
            if (other->sprite->y - 0x10 < obj->sprite->y &&
                other->sprite->unk1F.bits.prio1 > obj->sprite->unk1F.bits.prio1)
            {
                other->sprite->unk1F.bits.prio1 = obj->sprite->unk1F.bits.prio1;
                ((struct Bit0Byte *)&other->flags.bytes.b217)->bit0 = 1;
            }
            if (other->sprite->y - other->spriteHeight < obj->sprite->y - 0x10 &&
                other->sprite->unk1F.bits.prio0 > obj->sprite->unk1F.bits.prio0)
            {
                other->sprite->unk1F.bits.prio0 = obj->sprite->unk1F.bits.prio0;
                ((struct Bit0Byte *)&other->flags.bytes.b217)->bit0 = 1;
            }
            if (other->sprite->y - 0x10 > obj->sprite->y &&
                other->sprite->unk1F.bits.prio0 > obj->sprite->unk1F.bits.prio1)
            {
                other->sprite->unk1F.bits.prio0 = obj->sprite->unk1F.bits.prio1;
                ((struct Bit0Byte *)&other->flags.bytes.b217)->bit0 = 1;
            }
            if (other->sprite->y < obj->sprite->y &&
                other->sprite->unk1F.bits.prio1 > obj->sprite->unk1F.bits.prio0)
            {
                other->sprite->unk1F.bits.prio1 = obj->sprite->unk1F.bits.prio0;
                ((struct Bit0Byte *)&other->flags.bytes.b217)->bit0 = 1;
            }
            if ((*(u32 *)&other->flags.bytes.b214 & 0x1E000) == (*(u32 *)&obj->flags.bytes.b214 & 0x1E000) &&
                other->sprite->unkE >= obj->sprite->unkE)
                other->sprite->unkE = obj->sprite->unkE - 1;
        }
    }
}

/* Finds the first hit box in boxTable (11-byte entries) that the unit obj
   stands inside, in pixels. Boxes whose flags & 3 is 0 widen by the unit's
   footprint (unitW, unitH). Returns the box, or 0 when the unit is in none. */
u8 *find_table_entry(struct FieldObj *obj, u8 *boxTable)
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

    if ((*(u32 *)&obj->flags.bytes.b20C & 0x01000001) == 0x01000001)
    {
        unitX = obj->posX / 0x100;
        unitY = obj->posY / 0x100;
        unitZ = (obj->posZ + obj->zOffset) / 0x100;
        unitW = obj->tileBoxWidth >> 8;
        unitH = obj->tileBoxDepth >> 8;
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
            if (unitX < left || unitX > lastX || unitY < top || unitY > lastY || unitZ < zBase ||
                unitZ > zTop)
                continue;
            if (zSpan == 0 && obj->zOffset > 0)
                continue;
            return box;
        }
    }
    return NULL;
}

struct ZoneEntry *find_zone_offset(struct FieldObj *obj, struct ZoneEntry *e, s32 *outX, s32 *outY,
                                   ByteArg groundedArg, ByteArg useDirArg)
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

    if (grounded && obj->zOffset != 0)
        return NULL;
    if (e == NULL)
        return NULL;
    w = obj->u.bro.zoneWidth;
    x0 = obj->posX - ((w >> 1) << 8);
    x1 = x0 + ((w - 1) << 8);
    if (x0 < 0 || y0 < 0)
        return NULL;
    y0 = obj->posY - ((obj->u.bro.zoneHeight - 1) << 8);
    y1 = y0 + ((obj->u.bro.zoneHeight - 1) << 8);
    mask = 0;
    z = obj->posZ / 0x1000;

    tile_query(obj->map, x0, y0, &outA, &outB, &outC, (u8)0, (u8)((obj->flags.bytes.b20D >> 3) & 1));
    if (z == outA / 0x1000 || (outC != -1 && z == outC / 0x1000))
        mask |= 1;
    tile_query(obj->map, x1, y0, &outA, &outB, &outC, (u8)0, (u8)((obj->flags.bytes.b20D >> 3) & 1));
    if (z == outA / 0x1000 || (outC != -1 && z == outC / 0x1000))
        mask |= 2;
    tile_query(obj->map, x0, y1, &outA, &outB, &outC, (u8)0, (u8)((obj->flags.bytes.b20D >> 3) & 1));
    if (z == outA / 0x1000 || (outC != -1 && z == outC / 0x1000))
        mask |= 4;
    tile_query(obj->map, x1, y1, &outA, &outB, &outC, (u8)0, (u8)((obj->flags.bytes.b20D >> 3) & 1));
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
        dir = &gTableDirClass[(u32)obj->touch.bytes.b24 << 29 >> 29];
    for (;;)
    {
        if ((u32)x0 >= e->x0 && (u32)x1 <= e->x1 && (u32)y0 >= e->y0 && (u32)y1 <= e->y1 &&
            ((u32)obj->touch.bytes.b26 << 30 >> 31) == e->layer)
        {
            if (useDir)
            {
                k = e->dir;
                for (j = 0; j < 3; j++)
                {
                    if (dir[j] == k)
                    {
                        *outX = obj->posX - (e->x0 << 12);
                        *outY = obj->posY - (e->y0 << 12);
                        return e;
                    }
                }
            }
            else
            {
                *outX = obj->posX - (e->x0 << 12);
                *outY = obj->posY - (e->y0 << 12);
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
 * for its current state (unit->action) in the table of its side of the pair
 * (bit 7 of flags352), or uses 2 when flags351 bit 7 is set, and stores the
 * code's bits one by one in flags352 bits 0-5.
 */
void obj_reset_anim_code(struct FieldObj *unit)
{
    u8 code;
    s32 one;

    obj_reset_link_fields(unit);
    ((struct Flag7Byte *)&unit->u.bro.contact.byte)->lo7 = 0x7F;
    ((struct Bit6Byte *)&unit->u.bro.touch.bytes.b350)->bit6 = 0;
    ((struct Flag7Byte *)&unit->u.bro.contact.byte)->bit7 = 0;
    ((struct Lo4Hi2Byte *)&unit->u.bro.touch.bytes.b350)->lo4 = 0;
    ((struct Lo4Hi2Byte *)&unit->u.bro.touch.bytes.b350)->hi2 = 0;
    unit->u.bro.blockIndex = 0xFF;
    unit->u.bro.contactKind = 0;
    unit->u.bro.unk342 = 0xFF;
    ((struct Bit6Byte *)&unit->u.bro.touch.bytes.b353)->bit6 = 0;
    if (unit->u.bro.touch.bytes.b351 & 0x80)
        code = 2;
    else
        code = gAttachedSpriteCodePtrTable[(unit->u.bro.touch.bytes.b352 >> 7) ^ 1][((s16)unit->action)];
    one = 1;
    ((struct Bits6Low *)&unit->u.bro.touch.bytes.b352)->b0 = code & one;
    code >>= 1;
    ((struct Bits6Low *)&unit->u.bro.touch.bytes.b352)->b1 = code & one;
    code >>= 1;
    ((struct Bits6Low *)&unit->u.bro.touch.bytes.b352)->b2 = code & one;
    code >>= 1;
    ((struct Bits6Low *)&unit->u.bro.touch.bytes.b352)->b3 = code & one;
    code >>= 1;
    ((struct Bits6Low *)&unit->u.bro.touch.bytes.b352)->b4 = code & one;
    code >>= 1;
    ((struct Bits6Low *)&unit->u.bro.touch.bytes.b352)->b5 = code & one;
}

void obj_resolve_entry_contacts(struct FieldObj *obj, struct FieldObj **list, s32 count, u8 flag)
{
    s32 left;
    s32 top;
    s32 z;
    u16 best;

    if (!(obj->flags.bytes.b20C & 1))
        return;
    if (obj->flags.bytes.b216 & 0x20)
        return;
    if (!(((struct Pushable20C *)&obj->flags.bytes.b20C)->pushable |
          ((struct Pushable20D *)(union FieldObjFlags20DByte *)&obj->flags.bytes.b20D)->pushable))
        return;
    left = obj->posX - (obj->boxWidth >> 1);
    top = obj->posY;
    z = obj->posZ;
    if (obj->zOffset > 0 || (obj->zOffset < 0 && obj->prev.zOffset < 0))
        z += obj->zOffset;
    best = (obj->linkIndex != -1)
               ? obj->posZ + obj->zOffset - (list[obj->linkIndex]->posZ + list[obj->linkIndex]->zOffset)
               : 0;
    {
        s32 n;
        struct FieldObj *e;

        n = (obj->flags.bytes.b20D & 1) ? count : 2;
        for (; n != 0; n--, list++)
        {
            e = *list;
            if (obj->index != e->index && (flag == 0 || (e->flags.bytes.b210 & 0x20)))
            {
                s32 hops;
                u32 push;
                u32 pushed;
                struct FieldObj *next;

                hops = 0;
                while (1)
                {
                    if (!(e->flags.bytes.b20C & 1))
                        goto skip;
                    if ((e->flags.bytes.b216 & 0x20) && e->index != obj->prev.standingOn)
                        goto skip;
                    if (e->prev.standingOn == obj->index)
                        goto skip;
                    if (!(e->flags.bytes.b20E & 0x38))
                    {
                        push = ((struct PushBits *)&obj->flags.bytes.b20C)->pushable &
                               ((struct PushBits *)&e->flags.bytes.b20C)->pushes;
                        pushed = ((struct PushBits *)&e->flags.bytes.b20C)->pushable &
                                 ((struct PushBits *)&obj->flags.bytes.b20C)->pushes;
                    }
                    else
                    {
                        push = ((struct PushBits20D *)(union FieldObjFlags20DByte *)&obj->flags.bytes.b20D)
                                   ->pushable &
                               ((struct PushBits *)&e->flags.bytes.b20C)->pushes;
                        pushed = ((struct PushBits *)&e->flags.bytes.b20C)->pushable &
                                 ((struct PushBits20D *)(union FieldObjFlags20DByte *)&obj->flags.bytes.b20D)
                                     ->pushes;
                    }
                    if (push)
                    {
                        s32 ew, eh, eyo, ow, oh, oyo;
                        s32 ex, ey, ez, ox, oy, oz;
                        s32 dx, dy, dz;

                        ew = e->boxWidth;
                        ex = e->posX - (e->boxWidth >> 1);
                        ow = obj->boxWidth;
                        ox = left;
                        if (ex < ox)
                            dx = ex + ew - ox;
                        else
                            dx = ow + ox - ex;
                        if (dx <= 0)
                            goto skip;
                        eyo = e->boxOfsY;
                        eh = e->boxDepth;
                        ey = e->posY + eyo;
                        oyo = obj->boxOfsY;
                        oh = obj->boxDepth;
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
                            dz = ez + e->boxHeight - oz;
                            if (dz <= 0 && ez + e->boxHeight >= obj->posZ &&
                                (obj->linkIndex == -1 || -dz < (s16)best))
                            {
                                best = -dz;
                                obj->linkIndex = e->index;
                            }
                        }
                        else
                        {
                            dz = oz + obj->boxHeight - ez;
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
                            if (obj->prev.standingOn == e->index)
                            {
                                vert = 2;
                                evert = 1;
                            }
                            else if (obj->prev.posZ + obj->prev.zOffset + obj->boxHeight <= ez)
                            {
                                vert = 1;
                                evert = 2;
                            }
                            else if (obj->prev.posZ + obj->prev.zOffset >= ez + e->boxHeight)
                            {
                                vert = 2;
                                evert = 1;
                            }
                            if ((e->flags.bytes.b20E & 0x80) && vert == 2)
                            {
                                if (obj->prev.standingOn != e->index)
                                    obj->zOffset = (obj->zOffset + dz) & ~0xFF;
                                obj->linkIndex = e->index;
                                obj->standingOn = e->index;
                                best = 0;
                                if (obj->move.bytes.b2B5 & 8)
                                    obj_stop_motion(obj);
                                else if (obj->jumpFrame >= 0)
                                    obj_reset_move_state(obj);
                            }
                            else if (vert == 1)
                            {
                                if ((*(u16 *)&obj->prev.touch.bytes.b24 & 0x180) != 0x80 &&
                                    e->prev.standingOn != obj->index)
                                {
                                    obj->zOffset -= dz;
                                    if (obj->jumpFrame >= 0 && obj->speedZ > 0)
                                        obj->speedZ = -obj->speedZ;
                                }
                            }
                            else
                            {
                                kind = 0;
                                if (!(e->flags.bytes.b20E & 0x80))
                                {
                                    if (ez <= oz && obj->prev.zOffset > 0)
                                    {
                                        ew =
                                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ew * dz, e->boxHeight);
                                        ex = e->posX - ew / 2;
                                        eh =
                                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(eh * dz, e->boxHeight);
                                        eyo = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(eyo * dz,
                                                                                         e->boxHeight);
                                        ey = e->posY + eyo;
                                        kind = 1;
                                    }
                                    else if (vert == 0 && oz <= ez && e->prev.zOffset > 0)
                                    {
                                        ow = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ow * dz,
                                                                                        obj->boxHeight);
                                        ox = obj->posX - ow / 2;
                                        oh = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(oh * dz,
                                                                                        obj->boxHeight);
                                        oyo = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(oyo * dz,
                                                                                         obj->boxHeight);
                                        oy = obj->posY + oyo;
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
                                sx = obj->prev.posX;
                                esx = e->prev.posX;
                                sy = obj->prev.posY;
                                esy = e->prev.posY;
                                if (sx == esx && sy == esy)
                                {
                                    dir = ((struct SideBits24 *)&obj->touch.bytes.b24)->dir;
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
                                        s32 ob = obj->prev.posZ + obj->prev.zOffset;
                                        s32 eb = e->prev.posZ + e->prev.zOffset;
                                        s32 d = eb + e->boxHeight - ob;

                                        eh2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->boxDepth * d,
                                                                                         e->boxHeight);
                                        eyo2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->boxOfsY * d,
                                                                                          e->boxHeight);
                                    }
                                    else if (kind == 2)
                                    {
                                        s32 ob = obj->prev.posZ + obj->prev.zOffset;
                                        s32 eb = e->prev.posZ + e->prev.zOffset;
                                        s32 d = ob + obj->boxHeight - eb;

                                        oh2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->boxDepth * d,
                                                                                         obj->boxHeight);
                                        oyo2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->boxOfsY * d,
                                                                                          obj->boxHeight);
                                    }
                                    if (sy + oyo2 - oh2 < esy + eyo2 && sy + oyo2 > esy + eyo2 - eh2)
                                    {
                                        if (obj->prev.posX < e->prev.posX)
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
                                    else if (obj->prev.posY > e->prev.posY)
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
                                    if (obj->posX < obj->prev.posX || (kind == 1 && obj->prev.zOffset > 0))
                                    {
                                        s32 lim, pos;

                                        if (pushed || ((obj->flags.bytes.b20D & 0x40) &&
                                                       (obj->zOffset > 0 || obj->prev.zOffset > 0)))
                                            lim = e->posX + ((e->boxWidth + obj->boxWidth) >> 1);
                                        else
                                            lim = obj->prev.posX;
                                        pos = e->posX + (ew + ow) / 2;
                                        if (pos > lim)
                                            pos = lim;
                                        if (pos > obj->posX)
                                            obj->posX = pos;
                                    }
                                }
                                else if (side == 2)
                                {
                                    if (obj->posX > obj->prev.posX || (kind == 1 && obj->prev.zOffset > 0))
                                    {
                                        s32 lim, pos;

                                        if (pushed || ((obj->flags.bytes.b20D & 0x40) &&
                                                       (obj->zOffset > 0 || obj->prev.zOffset > 0)))
                                            lim = e->posX - ((e->boxWidth + obj->boxWidth) >> 1);
                                        else
                                            lim = obj->prev.posX;
                                        pos = e->posX - (ew + ow) / 2;
                                        if (pos < lim)
                                            pos = lim;
                                        if (pos < obj->posX)
                                            obj->posX = pos;
                                    }
                                }
                                else if (side == 1)
                                {
                                    if (obj->posY < obj->prev.posY || (kind == 1 && obj->prev.zOffset > 0))
                                    {
                                        s32 lim, pos;

                                        if (pushed || ((obj->flags.bytes.b20D & 0x40) &&
                                                       (obj->zOffset > 0 || obj->prev.zOffset > 0)))
                                            lim = e->posY + (e->boxOfsY + obj->boxDepth - obj->boxOfsY);
                                        else
                                            lim = obj->prev.posY;
                                        pos = e->posY + (eyo + oh - oyo);
                                        if (pos > lim)
                                            pos = lim;
                                        if (pos > obj->posY)
                                            obj->posY = pos;
                                    }
                                }
                                else
                                {
                                    if (obj->posY > obj->prev.posY || (kind == 1 && obj->prev.zOffset > 0))
                                    {
                                        s32 lim, pos;

                                        if (pushed || ((obj->flags.bytes.b20D & 0x40) &&
                                                       (obj->zOffset > 0 || obj->prev.zOffset > 0)))
                                            lim = e->posY + (e->boxOfsY - e->boxDepth - obj->boxOfsY);
                                        else
                                            lim = obj->prev.posY;
                                        pos = e->posY + (eyo - eh - oyo);
                                        if (pos < lim)
                                            pos = lim;
                                        if (pos < obj->posY)
                                            obj->posY = pos;
                                    }
                                }
                            }
                            if (push)
                            {
                                ((struct SideBits24 *)&obj->touch.bytes.b24)->side |= side;
                                ((struct VertBits24 *)&obj->touch.bytes.b24)->vert |= vert;
                                if ((s8)((u8)obj->touchedIndex) == -1)
                                    obj->touchedIndex = e->index;
                                if (!(e->flags.bytes.b20E & 0x38))
                                    ((struct TouchBits25 *)&obj->touch.bytes.b25)->touched = 1;
                                else
                                    ((struct TouchBits25 *)&obj->touch.bytes.b25)->touchedObj = 1;
                            }
                            if (pushed)
                            {
                                ((struct SideBits24 *)&e->touch.bytes.b24)->side |= eside;
                                ((struct VertBits24 *)&e->touch.bytes.b24)->vert |= evert;
                                if ((s8)((u8)obj->touchedIndex) == -1)
                                    obj->touchedIndex = e->index;
                                ((struct TouchBits25 *)&e->touch.bytes.b25)->touched = 1;
                            }
                        }
                    }
                skip:
                    if ((e->flags.bytes.b20E & 0x38) != 0x18)
                        break;
                    next = ((struct ContactLink *)e)->next;
                    if (next == NULL || !(next->flags.bytes.b20C & 1))
                        break;
                    e = next;
                    if (++hops > 1)
                        break;
                }
            }
        }
    }
    if ((obj->touch.bytes.b24 & 0x78) && (obj->move.bytes.b2B5 & 7) && (obj->move.bytes.b2B6 & 0x40))
    {
        obj_finish_move_step(obj);
        obj_stop_motion(obj);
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
