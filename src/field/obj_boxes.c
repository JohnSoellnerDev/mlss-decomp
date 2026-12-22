/* Hit boxes, zone levels and entry contacts: box table lookup, zone offsets, anim code reset,
 * overlap test and push-out. */

#include "global.h"
#include "struct/stack_arg.h"
#include "system/ram_routines.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"
#include "struct/sprite.h"
#include "field/obj_entry_update.h"
#include "struct/field_obj.h"
#include "field/obj_boxes.h"
#include "struct/room.h"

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

extern u8 *gAttachedSpriteCodePtrTable[];

/* The bottom of the unit's box: posZ, moved by zOffset while that is above 0 (or below 0 while
   unk40 is too). */
static inline s32 obj_box_bottom(struct FieldObj *obj)
{
    s32 z = obj->posZ;

    if (obj->zOffset > 0 || (obj->zOffset < 0 && obj->prev.zOffset < 0))
        z += obj->zOffset;
    return z;
}

extern const u16 gTableCornerMask;
extern const u8 gTableDirClass[];

void sync_levels_with_list(struct FieldObj *obj, struct FieldObj **list, s32 count)
{
    s32 i;

    if (obj->disabled)
        return;
    if (!obj->autoPriority || !obj->visible)
        return;
    for (i = 0; i < count; i++, list++)
    {
        struct FieldObj *other = *list;
        s32 x;
        s32 halfW;
        s32 y;

        if (obj->index == other->index)
            continue;
        if (other->disabled)
            continue;
        if (!other->autoPriority || !other->visible)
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
            !obj->u.bro.drawnBelowAll)
        {
            if (y - 0x10 < other->sprite->y &&
                obj->sprite->priority.bits.prio1 > other->sprite->priority.bits.prio1)
                obj->sprite->priority.bits.prio1 = other->sprite->priority.bits.prio1;
            if (obj->sprite->y - obj->spriteHeight < other->sprite->y - 0x10 &&
                obj->sprite->priority.bits.prio0 > other->sprite->priority.bits.prio0)
                obj->sprite->priority.bits.prio0 = other->sprite->priority.bits.prio0;
            if (obj->sprite->y - 0x10 > other->sprite->y &&
                obj->sprite->priority.bits.prio0 > other->sprite->priority.bits.prio1)
                obj->sprite->priority.bits.prio0 = other->sprite->priority.bits.prio1;
            if (obj->sprite->y < other->sprite->y &&
                obj->sprite->priority.bits.prio1 > other->sprite->priority.bits.prio0)
                obj->sprite->priority.bits.prio1 = other->sprite->priority.bits.prio0;
            if (obj->depthLayer == other->depthLayer && obj->sprite->depth >= other->sprite->depth)
                obj->sprite->depth = other->sprite->depth - 1;
        }
        else
        {
            if (other->sprite->y - 0x10 < obj->sprite->y &&
                other->sprite->priority.bits.prio1 > obj->sprite->priority.bits.prio1)
            {
                other->sprite->priority.bits.prio1 = obj->sprite->priority.bits.prio1;
                other->updateLevels = 1;
            }
            if (other->sprite->y - other->spriteHeight < obj->sprite->y - 0x10 &&
                other->sprite->priority.bits.prio0 > obj->sprite->priority.bits.prio0)
            {
                other->sprite->priority.bits.prio0 = obj->sprite->priority.bits.prio0;
                other->updateLevels = 1;
            }
            if (other->sprite->y - 0x10 > obj->sprite->y &&
                other->sprite->priority.bits.prio0 > obj->sprite->priority.bits.prio1)
            {
                other->sprite->priority.bits.prio0 = obj->sprite->priority.bits.prio1;
                other->updateLevels = 1;
            }
            if (other->sprite->y < obj->sprite->y &&
                other->sprite->priority.bits.prio1 > obj->sprite->priority.bits.prio0)
            {
                other->sprite->priority.bits.prio1 = obj->sprite->priority.bits.prio0;
                other->updateLevels = 1;
            }
            if (other->depthLayer == obj->depthLayer && other->sprite->depth >= obj->sprite->depth)
                other->sprite->depth = obj->sprite->depth - 1;
        }
    }
}

/* Finds the first zone the bro is in, in pixels. Zones that only need to be touched grow by the size of his
 * feet. Returns NULL when he is in none. */
struct RoomZone *find_table_entry(struct FieldObj *obj, struct RoomZoneTable *table)
{
    s32 unitX;
    s32 unitY;
    s32 unitZ;
    u16 unitW;
    s32 unitH;
    s32 zoneCount;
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
    struct RoomZone *zone;

    if (obj->active && obj->interacts)
    {
        unitX = obj->posX / 0x100;
        unitY = obj->posY / 0x100;
        unitZ = (obj->posZ + obj->zOffset) / 0x100;
        unitW = obj->tileBoxWidth >> 8;
        unitH = obj->tileBoxDepth >> 8;
        zoneCount = table->count;
        zone = (struct RoomZone *)((u8 *)table - ((table->offset[1] << 8) | table->offset[0]));
        for (i = 0; i < zoneCount; i++, zone++)
        {
            left = zone->cellX << 4;
            right = left + (zone->width << 4);
            lastX = right - 1;
            top = zone->cellY << 4;
            bottom = top + (zone->depth << 4);
            lastY = bottom - 1;
            zBase = (zone->z & ZONE_SIZE_MASK) << 3;
            zHeight = zone->height & ZONE_SIZE_MASK;
            zSpan = 0xFF << 3;
            if (zHeight != 0x7F)
                zSpan = zHeight << 3;
            zTop = zBase + zSpan;
            if (ZONE_TRIGGER(zone) == ZONE_TOUCH)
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
            return zone;
        }
    }
    return NULL;
}

struct RoomExit *find_zone_offset(struct FieldObj *obj, struct RoomExit *e, s32 *outX, s32 *outY,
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

    tile_query(obj->map, x0, y0, &outA, &outB, &outC, (u8)0, (u8)(obj->stoppedByTiles != 0));
    if (z == outA / 0x1000 || (outC != -1 && z == outC / 0x1000))
        mask |= 1;
    tile_query(obj->map, x1, y0, &outA, &outB, &outC, (u8)0, (u8)(obj->stoppedByTiles != 0));
    if (z == outA / 0x1000 || (outC != -1 && z == outC / 0x1000))
        mask |= 2;
    tile_query(obj->map, x0, y1, &outA, &outB, &outC, (u8)0, (u8)(obj->stoppedByTiles != 0));
    if (z == outA / 0x1000 || (outC != -1 && z == outC / 0x1000))
        mask |= 4;
    tile_query(obj->map, x1, y1, &outA, &outB, &outC, (u8)0, (u8)(obj->stoppedByTiles != 0));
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
        dir = &gTableDirClass[obj->dir];
    for (;;)
    {
        if ((u32)x0 >= e->left && (u32)x1 <= e->right && (u32)y0 >= e->top && (u32)y1 <= e->bottom &&
            ((u32)FIELD_OBJ_BYTE(obj, 0x26) << 30 >> 31) == e->upperFloor)
        {
            if (useDir)
            {
                k = e->dir;
                for (j = 0; j < 3; j++)
                {
                    if (dir[j] == k)
                    {
                        *outX = obj->posX - (e->left << 12);
                        *outY = obj->posY - (e->top << 12);
                        return e;
                    }
                }
            }
            else
            {
                *outX = obj->posX - (e->left << 12);
                *outY = obj->posY - (e->top << 12);
                return e;
            }
        }
        if (!e->last)
        {
            e++;
            continue;
        }
        break;
    }
    return NULL;
}

/*
 * Resets the unit's link and animation fields, then looks up the 6-bit code
 * for its current state (unit->action) in the table of its side of the pair
 * (leads), or uses 2 when onlyMeetsBoards is set, and stores the
 * code's bits one by one in flags352 bits 0-5.
 */
void obj_reset_anim_code(struct FieldObj *unit)
{
    u8 code;
    s32 one;

    obj_reset_link_fields(unit);
    unit->u.bro.contactIndex = 0x7F;
    unit->u.bro.contactByShot = 0;
    unit->u.enemy.statePending = 0;
    unit->u.bro.sides = 0;
    unit->u.bro.kind = 0;
    unit->u.bro.blockIndex = 0xFF;
    unit->u.bro.contactKind = 0;
    unit->u.bro.contactTool = 0xFF;
    unit->u.bro.inZone = 0;
    if (unit->u.bro.onlyMeetsBoards)
        code = 2;
    else
        code = gAttachedSpriteCodePtrTable[(FIELD_OBJ_BYTE(unit, 0x352) >> 7) ^ 1][(s16)unit->action];
    one = 1;
    ((struct Bits6Low *)&FIELD_OBJ_BYTE(unit, 0x352))->b0 = code & one;
    code >>= 1;
    unit->u.bro.meetsBoards = code & one;
    code >>= 1;
    unit->u.bro.meetsBlocks = code & one;
    code >>= 1;
    unit->u.bro.meetsEnemies = code & one;
    code >>= 1;
    unit->u.bro.unk352_4 = code & one;
    code >>= 1;
    unit->u.bro.unk352_5 = code & one;
}

void obj_resolve_entry_contacts(struct FieldObj *obj, struct FieldObj **list, s32 count, u8 flag)
{
    s32 left;
    s32 top;
    s32 z;
    s16 best;
    u32 byBros;

    if (!obj->active)
        return;
    if (obj->disabled)
        return;
    byBros = obj->stoppedByBros;

    if (!(byBros | obj->stoppedByObjs))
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

        n = obj->stoppedByObjs ? count : 2;
        for (; n != 0; n--, list++)
        {
            e = *list;
            if (obj->index != e->index && (flag == 0 || e->unk210_5))
            {
                s32 hops;
                u32 push;
                u32 pushed;
                struct FieldObj *next;

                hops = 0;
                while (1)
                {
                    if (e->active && (!e->disabled || e->index == obj->prev.standingOn) &&
                        e->prev.standingOn != obj->index)
                    {
                        if (!e->type)
                        {
                            push = obj->stoppedByBros & e->solidToBros;
                            pushed = e->stoppedByBros & obj->solidToBros;
                        }
                        else
                        {
                            push = obj->stoppedByObjs & e->solidToBros;
                            pushed = e->stoppedByBros & obj->solidToObjs;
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
                            if (dx > 0)
                            {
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
                                if (dy > 0)
                                {
                                    oz = z;
                                    ez = obj_box_bottom(e);
                                    if (ez <= oz)
                                    {
                                        dz = ez + e->boxHeight - oz;
                                        if (dz <= 0 && ez + e->boxHeight >= obj->posZ &&
                                            (obj->linkIndex == -1 || -dz < best))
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
                                        if (e->standable && vert == 2)
                                        {
                                            if (obj->prev.standingOn != e->index)
                                                obj->zOffset = (obj->zOffset + dz) & ~0xFF;
                                            obj->linkIndex = e->index;
                                            obj->standingOn = e->index;
                                            best = 0;
                                            if (obj->moveHeld)
                                                obj_stop_motion(obj);
                                            else if (obj->jumpFrame >= 0)
                                                obj_reset_move_state(obj);
                                        }
                                        else if (vert == 1)
                                        {
                                            if (obj->prev.objContact != 1 && e->prev.standingOn != obj->index)
                                            {
                                                obj->zOffset -= dz;
                                                if (obj->jumpFrame >= 0 && obj->speedZ > 0)
                                                    obj->speedZ = -obj->speedZ;
                                            }
                                        }
                                        else
                                        {
                                            kind = 0;
                                            if (!e->standable)
                                            {
                                                if (ez <= oz && obj->prev.zOffset > 0)
                                                {
                                                    ew = DIV(ew * dz, e->boxHeight);
                                                    ex = e->posX - ew / 2;
                                                    eh = DIV(eh * dz, e->boxHeight);
                                                    eyo = DIV(eyo * dz, e->boxHeight);
                                                    ey = e->posY + eyo;
                                                    kind = 1;
                                                }
                                                else if (vert == 0 && oz <= ez && e->prev.zOffset > 0)
                                                {
                                                    ow = DIV(ow * dz, obj->boxHeight);
                                                    ox = obj->posX - ow / 2;
                                                    oh = DIV(oh * dz, obj->boxHeight);
                                                    oyo = DIV(oyo * dz, obj->boxHeight);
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
                                                dir = obj->dir;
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

                                                    eh2 = DIV(e->boxDepth * d, e->boxHeight);
                                                    eyo2 = DIV(e->boxOfsY * d, e->boxHeight);
                                                }
                                                else if (kind == 2)
                                                {
                                                    s32 ob = obj->prev.posZ + obj->prev.zOffset;
                                                    s32 eb = e->prev.posZ + e->prev.zOffset;
                                                    s32 d = ob + obj->boxHeight - eb;

                                                    oh2 = DIV(obj->boxDepth * d, obj->boxHeight);
                                                    oyo2 = DIV(obj->boxOfsY * d, obj->boxHeight);
                                                }
                                                if (sy + oyo2 - oh2 < esy + eyo2 &&
                                                    sy + oyo2 > esy + eyo2 - eh2)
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
                                                if (obj->posX < obj->prev.posX ||
                                                    (kind == 1 && obj->prev.zOffset > 0))
                                                {
                                                    s32 lim, pos;

                                                    if (pushed ||
                                                        (obj->followsFloor &&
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
                                                if (obj->posX > obj->prev.posX ||
                                                    (kind == 1 && obj->prev.zOffset > 0))
                                                {
                                                    s32 lim, pos;

                                                    if (pushed ||
                                                        (obj->followsFloor &&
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
                                                if (obj->posY < obj->prev.posY ||
                                                    (kind == 1 && obj->prev.zOffset > 0))
                                                {
                                                    s32 lim, pos;

                                                    if (pushed ||
                                                        (obj->followsFloor &&
                                                         (obj->zOffset > 0 || obj->prev.zOffset > 0)))
                                                        lim = e->posY +
                                                              (e->boxOfsY + obj->boxDepth - obj->boxOfsY);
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
                                                if (obj->posY > obj->prev.posY ||
                                                    (kind == 1 && obj->prev.zOffset > 0))
                                                {
                                                    s32 lim, pos;

                                                    if (pushed ||
                                                        (obj->followsFloor &&
                                                         (obj->zOffset > 0 || obj->prev.zOffset > 0)))
                                                        lim = e->posY +
                                                              (e->boxOfsY - e->boxDepth - obj->boxOfsY);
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
                                            obj->objSides |= side;
                                            obj->objContact |= vert;
                                            if (obj->touchedIndex == -1)
                                                obj->touchedIndex = e->index;
                                            if (!e->type)
                                                obj->touchedBro = 1;
                                            else
                                                obj->touchedObj = 1;
                                        }
                                        if (pushed)
                                        {
                                            e->objSides |= eside;
                                            e->objContact |= evert;
                                            if (obj->touchedIndex == -1)
                                                obj->touchedIndex = e->index;
                                            e->touchedBro = 1;
                                        }
                                    }
                                }
                            }
                        }
                    }
                skip:
                    if (e->type != 3)
                        break;
                    next = e->u.enemy.body;
                    if (next == NULL || !next->active)
                        break;
                    e = next;
                    if (++hops > 1)
                        break;
                }
            }
        }
    }
    if (obj->objSides && obj->moveMode && obj->moveStopsAtObjs)
    {
        obj_finish_move_step(obj);
        obj_stop_motion(obj);
    }
}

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
u8 obj_push_out(struct FieldObj *obj, struct FieldObj *other)
{
    s32 aw, ad, ah;
    u16 bw, bd, bh;
    s32 left, limX, ox, top, limY, oy, z, zd, limZ, oz;
    s32 kind, zlo, bx34, yA, yB, sum;
    u8 bits;
    u32 facing;

    if (other->active && !other->disabled && other->touchable)
    {
        aw = obj->boxWidth;
        ad = obj->boxDepth;
        ah = obj->boxHeight;
        bw = other->boxWidth;
        bd = other->boxDepth;
        bh = other->boxHeight;

        left = other->posX - (bw >> 1);
        limX = obj->boxX;
        if (left < limX)
            ox = left + bw - limX;
        else
            ox = limX + aw - left;
        if (ox >= 0)
        {
            top = other->posY + other->boxOfsY;
            limY = obj->boxY;
            if (top > limY)
                oy = limY - (top - bd);
            else
                oy = top - (limY - ad);
            if (oy >= 0 && (oy != 0 || ox != 0))
            {
                z = other->posZ;
                zd = other->zOffset;
                if (zd > 0 || (zd < 0 && other->prev.zOffset < 0))
                    z += zd;
                limZ = obj->boxZ;
                if (z <= limZ)
                    oz = z + bh - limZ;
                else
                    oz = limZ + ah - z;
                if (oz >= 0)
                {
                    bits = 0;
                    kind = 0;
                    if (obj->prev.standingOn == other->index)
                        kind = 2;
                    else if (ox > 0 && oy > 0)
                    {
                        zlo = obj->prev.posZ + obj->prev.zOffset;
                        if (zlo + ah <= z)
                            kind = 1;
                        else if (zlo >= z + bh)
                            kind = 2;
                    }

                    bx34 = other->prev.posX;
                    yA = obj->prev.posY + obj->boxOfsY - ad / 2;
                    yB = other->prev.posY + other->boxOfsY - (bd >> 1);
                    if (obj->prev.posX == bx34 && yA == yB)
                    {
                        facing = obj->dir;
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
                            if (obj->prev.posX < other->posX)
                                bits |= 2;
                            else
                                bits |= 8;
                        }
                        else if (yA > top - ad / 2)
                            bits |= 1;
                        else
                            bits |= 4;
                    }

                    obj->u.bro.contactIndex = other->index;
                    ((struct HitKind350 *)&FIELD_OBJ_BYTE(obj, 0x350))->dir = bits;
                    obj->u.bro.kind = kind;
                    return bits | (kind << 4);
                }
            }
        }
    }
    return 0;
}

/* Returns 1 when the boxes of obj and other overlap in x, y and z, 0 otherwise. other has to be
 * active (bits 0 and 5 of unk20C set, disabled clear) and in another group than obj. */
u8 objects_overlap(struct FieldObj *obj, struct FieldObj *other)
{
    s32 aw, ad, ah, bd, bh;
    u32 bw;
    s32 left, limX, ox, top, limY, oy, z, zd, limZ, oz;

    if (!other->active)
        return 0;
    if (other->disabled)
        return 0;
    if (!other->solidToBros)
        return 0;
    if (obj->standingOn == other->index)
        return 0;

    aw = obj->boxWidth;
    ad = obj->boxDepth;
    ah = obj->boxHeight;
    bw = other->boxWidth;
    bd = other->boxDepth;
    bh = other->boxHeight;

    left = other->posX - (bw >> 1);
    limX = obj->boxX;
    if (left < limX)
        ox = left + bw - limX;
    else
        ox = limX + aw - left;
    if (ox <= 0)
        return 0;

    top = other->posY + other->boxOfsY;
    limY = obj->boxY;
    if (top > limY)
        oy = limY - (top - bd);
    else
        oy = top - (limY - ad);
    if (oy <= 0)
        return 0;

    z = other->posZ;
    zd = other->zOffset;
    if (zd > 0 || (zd < 0 && other->prev.zOffset < 0))
        z += zd;
    limZ = obj->boxZ;
    if (z <= limZ)
        oz = z + bh - limZ;
    else
        oz = limZ + ah - z;
    if (oz <= 0)
        return 0;
    return 1;
}
