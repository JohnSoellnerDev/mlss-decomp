/* What a bro touches: the zones and exits of the room, the objects he runs into, and the order in which
 * objects are drawn. */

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

extern u8 *gAttachedSpriteCodePtrTable[];

/* The bottom of the unit's box: posZ, moved by zOffset while that is above 0 (or below 0 while it was in the
 * last frame too). */
static inline s32 obj_box_bottom(struct FieldObj *obj)
{
    s32 z = obj->posZ;

    if (obj->zOffset > 0 || (obj->zOffset < 0 && obj->prev.zOffset < 0))
        z += obj->zOffset;
    return z;
}

extern const u16 gTableCornerMask;
extern const u8 gTableDirClass[];

/* Brings the object's sprite into the right order with those it covers: both halves take the priority of the
 * one they stand behind or in front of. */
void obj_sort_among(struct FieldObj *obj, struct FieldObj **list, s32 count)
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
        if ((TO_PIXELS(obj->posY) >= TO_PIXELS(other->posY) ||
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
struct RoomZone *bro_find_zone(struct FieldObj *bro, struct RoomZoneTable *table)
{
    s32 unitX;
    s32 unitY;
    s32 unitZ;
    u16 unitW;
    s32 unitH;
    s32 zoneCount;
    s32 i;
    s32 lastY;
    s32 zBase;
    s32 zTop;
    s32 zSpan;
    s32 zHeight;
    struct RoomZone *zone;

    if (bro->active && bro->interacts)
    {
        unitX = TO_PIXELS(bro->posX);
        unitY = TO_PIXELS(bro->posY);
        unitZ = TO_PIXELS(bro->posZ + bro->zOffset);
        unitW = bro->tileBoxWidth >> 8;
        unitH = bro->tileBoxDepth >> 8;
        zoneCount = table->count;
        zone = (struct RoomZone *)((u8 *)table - ((table->offset[1] << 8) | table->offset[0]));
        for (i = 0; i < zoneCount; i++, zone++)
        {
            s32 left = CELL_PIXELS(zone->cellX);
            s32 right = left + CELL_PIXELS(zone->width);
            s32 lastX = right - 1;
            s32 top = CELL_PIXELS(zone->cellY);
            s32 bottom = top + CELL_PIXELS(zone->depth);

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
            if (zSpan == 0 && bro->zOffset > 0)
                continue;
            return zone;
        }
    }
    return NULL;
}

/* Finds the exit the bro stands in with his whole width, on the floor if `grounded` and facing its way if
 * useDir; outX and outY get his place in it. (y0 is tested before it is set.) */
struct RoomExit *bro_find_exit(struct FieldObj *bro, struct RoomExit *e, s32 *outX, s32 *outY,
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
    s32 j;
    u32 w;

    if (grounded && bro->zOffset != 0)
        return NULL;
    if (e == NULL)
        return NULL;
    w = bro->u.bro.zoneWidth;
    x0 = bro->posX - PIXELS(w >> 1);
    x1 = x0 + PIXELS(w - 1);
    if (x0 < 0 || y0 < 0)
        return NULL;
    y0 = bro->posY - PIXELS(bro->u.bro.zoneHeight - 1);
    y1 = y0 + PIXELS(bro->u.bro.zoneHeight - 1);
    mask = 0;
    z = TO_CELL(bro->posZ);

    map_tile_heights(bro->map, x0, y0, &outA, &outB, &outC, (u8)0, (u8)(bro->stoppedByTiles != 0));
    if (z == TO_CELL(outA) || (outC != -1 && z == TO_CELL(outC)))
        mask |= 1;
    map_tile_heights(bro->map, x1, y0, &outA, &outB, &outC, (u8)0, (u8)(bro->stoppedByTiles != 0));
    if (z == TO_CELL(outA) || (outC != -1 && z == TO_CELL(outC)))
        mask |= 2;
    map_tile_heights(bro->map, x0, y1, &outA, &outB, &outC, (u8)0, (u8)(bro->stoppedByTiles != 0));
    if (z == TO_CELL(outA) || (outC != -1 && z == TO_CELL(outC)))
        mask |= 4;
    map_tile_heights(bro->map, x1, y1, &outA, &outB, &outC, (u8)0, (u8)(bro->stoppedByTiles != 0));
    if (z == TO_CELL(outA) || (outC != -1 && z == TO_CELL(outC)))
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
        dir = &gTableDirClass[bro->dir];
    for (;;)
    {
        if ((u32)x0 >= e->left && (u32)x1 <= e->right && (u32)y0 >= e->top && (u32)y1 <= e->bottom &&
            obj_on_upper_floor(bro) == e->upperFloor)
        {
            if (useDir)
            {
                u32 k = e->dir;

                for (j = 0; j < 3; j++)
                {
                    if (dir[j] == k)
                    {
                        *outX = bro->posX - CELLS(e->left);
                        *outY = bro->posY - CELLS(e->top);
                        return e;
                    }
                }
            }
            else
            {
                *outX = bro->posX - CELLS(e->left);
                *outY = bro->posY - CELLS(e->top);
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

/* Forgets what the bro touches, and looks up what he can touch while he does what he does now. */
void bro_clear_contacts(struct FieldObj *bro)
{
    u8 code;
    u8 one;

    obj_clear_contacts(bro);
    bro->u.bro.contactIndex = 0x7F;
    bro->u.bro.contactByShot = 0;
    bro->u.enemy.statePending = 0;
    bro->u.bro.sides = 0;
    bro->u.bro.kind = 0;
    bro->u.bro.blockIndex = 0xFF;
    bro->u.bro.contactTrigger = 0;
    bro->u.bro.contactTool = 0xFF;
    bro->u.bro.inZone = 0;
    if (bro->u.bro.onlyMeetsBoards)
        code = 2;
    else
        code = gAttachedSpriteCodePtrTable[(FIELD_OBJ_BYTE(bro, 0x352) >> 7) ^ 1][bro->action];
    one = 1;
    bro->u.bro.meetsChars = code & one;
    code >>= 1;
    bro->u.bro.meetsBoards = code & one;
    code >>= 1;
    bro->u.bro.meetsBlocks = code & one;
    code >>= 1;
    bro->u.bro.meetsEnemies = code & one;
    code >>= 1;
    bro->u.bro.unk352_4 = code & one;
    code >>= 1;
    bro->u.bro.unk352_5 = code & one;
}

/* obj_resolve_contacts for a bro. Also goes through the bodies of the enemies, and notes who he touches and
 * how. */
void bro_resolve_contacts(struct FieldObj *bro, struct FieldObj **list, s32 count, u8 flag)
{
    s32 left;
    s32 top;
    s32 z;
    s16 best;
    u32 byBros;

    if (!bro->active)
        return;
    if (bro->disabled)
        return;
    byBros = bro->stoppedByBros;

    if (!(byBros | bro->stoppedByObjs))
        return;
    left = bro->posX - (bro->boxWidth >> 1);
    top = bro->posY;
    z = bro->posZ;
    if (bro->zOffset > 0 || (bro->zOffset < 0 && bro->prev.zOffset < 0))
        z += bro->zOffset;
    best = (bro->linkIndex != -1)
               ? bro->posZ + bro->zOffset - (list[bro->linkIndex]->posZ + list[bro->linkIndex]->zOffset)
               : 0;
    {
        s32 n = bro->stoppedByObjs ? count : 2;
        struct FieldObj *e;

        for (; n != 0; n--, list++)
        {
            e = *list;
            if (bro->index != e->index && (flag == 0 || e->stopsBuried))
            {
                s32 hops = 0;
                u32 push;
                u32 pushed;

                while (1)
                {
                    if (e->active && (!e->disabled || e->index == bro->prev.standingOn) &&
                        e->prev.standingOn != bro->index)
                    {
                        if (!e->type)
                        {
                            push = bro->stoppedByBros & e->solidToBros;
                            pushed = e->stoppedByBros & bro->solidToBros;
                        }
                        else
                        {
                            push = bro->stoppedByObjs & e->solidToBros;
                            pushed = e->stoppedByBros & bro->solidToObjs;
                        }
                        if (push)
                        {
                            s32 ew, eh, eyo, ow, oh, oyo;
                            s32 ex, ey, ez, ox, oy, oz;
                            s32 dx, dy, dz;

                            ew = e->boxWidth;
                            ex = e->posX - (e->boxWidth >> 1);
                            ow = bro->boxWidth;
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
                                oyo = bro->boxOfsY;
                                oh = bro->boxDepth;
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
                                        if (dz <= 0 && ez + e->boxHeight >= bro->posZ &&
                                            (bro->linkIndex == -1 || -dz < best))
                                        {
                                            best = -dz;
                                            bro->linkIndex = e->index;
                                        }
                                    }
                                    else
                                    {
                                        dz = oz + bro->boxHeight - ez;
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
                                        if (bro->prev.standingOn == e->index)
                                        {
                                            vert = 2;
                                            evert = 1;
                                        }
                                        else if (bro->prev.posZ + bro->prev.zOffset + bro->boxHeight <= ez)
                                        {
                                            vert = 1;
                                            evert = 2;
                                        }
                                        else if (bro->prev.posZ + bro->prev.zOffset >= ez + e->boxHeight)
                                        {
                                            vert = 2;
                                            evert = 1;
                                        }
                                        if (e->standable && vert == 2)
                                        {
                                            if (bro->prev.standingOn != e->index)
                                                bro->zOffset = (bro->zOffset + dz) & ~0xFF;
                                            bro->linkIndex = e->index;
                                            bro->standingOn = e->index;
                                            best = 0;
                                            if (bro->moveHeld)
                                                obj_end_jump(bro);
                                            else if (bro->jumpFrame >= 0)
                                                obj_reset_jump(bro);
                                        }
                                        else if (vert == 1)
                                        {
                                            if (bro->prev.objContact != 1 && e->prev.standingOn != bro->index)
                                            {
                                                bro->zOffset -= dz;
                                                if (bro->jumpFrame >= 0 && bro->speedZ > 0)
                                                    bro->speedZ = -bro->speedZ;
                                            }
                                        }
                                        else
                                        {
                                            kind = 0;
                                            if (!e->standable)
                                            {
                                                if (ez <= oz && bro->prev.zOffset > 0)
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
                                                    ow = DIV(ow * dz, bro->boxHeight);
                                                    ox = bro->posX - ow / 2;
                                                    oh = DIV(oh * dz, bro->boxHeight);
                                                    oyo = DIV(oyo * dz, bro->boxHeight);
                                                    oy = bro->posY + oyo;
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
                                            sx = bro->prev.posX;
                                            esx = e->prev.posX;
                                            sy = bro->prev.posY;
                                            esy = e->prev.posY;
                                            if (sx == esx && sy == esy)
                                            {
                                                dir = bro->dir;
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
                                                    s32 ob = bro->prev.posZ + bro->prev.zOffset;
                                                    s32 d =
                                                        e->prev.posZ + e->prev.zOffset + e->boxHeight - ob;

                                                    eh2 = DIV(e->boxDepth * d, e->boxHeight);
                                                    eyo2 = DIV(e->boxOfsY * d, e->boxHeight);
                                                }
                                                else if (kind == 2)
                                                {
                                                    s32 ob = bro->prev.posZ + bro->prev.zOffset;
                                                    s32 eb = e->prev.posZ + e->prev.zOffset;
                                                    s32 d = ob + bro->boxHeight - eb;

                                                    oh2 = DIV(bro->boxDepth * d, bro->boxHeight);
                                                    oyo2 = DIV(bro->boxOfsY * d, bro->boxHeight);
                                                }
                                                if (sy + oyo2 - oh2 < esy + eyo2 &&
                                                    sy + oyo2 > esy + eyo2 - eh2)
                                                {
                                                    if (bro->prev.posX < e->prev.posX)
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
                                                else if (bro->prev.posY > e->prev.posY)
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
                                                if (bro->posX < bro->prev.posX ||
                                                    (kind == 1 && bro->prev.zOffset > 0))
                                                {
                                                    s32 lim, pos;

                                                    if (pushed ||
                                                        (bro->followsFloor &&
                                                         (bro->zOffset > 0 || bro->prev.zOffset > 0)))
                                                        lim = e->posX + ((e->boxWidth + bro->boxWidth) >> 1);
                                                    else
                                                        lim = bro->prev.posX;
                                                    pos = e->posX + (ew + ow) / 2;
                                                    if (pos > lim)
                                                        pos = lim;
                                                    if (pos > bro->posX)
                                                        bro->posX = pos;
                                                }
                                            }
                                            else if (side == 2)
                                            {
                                                if (bro->posX > bro->prev.posX ||
                                                    (kind == 1 && bro->prev.zOffset > 0))
                                                {
                                                    s32 lim, pos;

                                                    if (pushed ||
                                                        (bro->followsFloor &&
                                                         (bro->zOffset > 0 || bro->prev.zOffset > 0)))
                                                        lim = e->posX - ((e->boxWidth + bro->boxWidth) >> 1);
                                                    else
                                                        lim = bro->prev.posX;
                                                    pos = e->posX - (ew + ow) / 2;
                                                    if (pos < lim)
                                                        pos = lim;
                                                    if (pos < bro->posX)
                                                        bro->posX = pos;
                                                }
                                            }
                                            else if (side == 1)
                                            {
                                                if (bro->posY < bro->prev.posY ||
                                                    (kind == 1 && bro->prev.zOffset > 0))
                                                {
                                                    s32 lim, pos;

                                                    if (pushed ||
                                                        (bro->followsFloor &&
                                                         (bro->zOffset > 0 || bro->prev.zOffset > 0)))
                                                        lim = e->posY +
                                                              (e->boxOfsY + bro->boxDepth - bro->boxOfsY);
                                                    else
                                                        lim = bro->prev.posY;
                                                    pos = e->posY + (eyo + oh - oyo);
                                                    if (pos > lim)
                                                        pos = lim;
                                                    if (pos > bro->posY)
                                                        bro->posY = pos;
                                                }
                                            }
                                            else if (bro->posY > bro->prev.posY ||
                                                     (kind == 1 && bro->prev.zOffset > 0))
                                            {
                                                s32 lim, pos;

                                                if (pushed || (bro->followsFloor &&
                                                               (bro->zOffset > 0 || bro->prev.zOffset > 0)))
                                                    lim = e->posY + (e->boxOfsY - e->boxDepth - bro->boxOfsY);
                                                else
                                                    lim = bro->prev.posY;
                                                pos = e->posY + (eyo - eh - oyo);
                                                if (pos < lim)
                                                    pos = lim;
                                                if (pos < bro->posY)
                                                    bro->posY = pos;
                                            }
                                        }
                                        if (push)
                                        {
                                            bro->objSides |= side;
                                            bro->objContact |= vert;
                                            if (bro->touchedIndex == -1)
                                                bro->touchedIndex = e->index;
                                            if (!e->type)
                                                bro->touchedBro = 1;
                                            else
                                                bro->touchedObj = 1;
                                        }
                                        if (pushed)
                                        {
                                            e->objSides |= eside;
                                            e->objContact |= evert;
                                            if (bro->touchedIndex == -1)
                                                bro->touchedIndex = e->index;
                                            e->touchedBro = 1;
                                        }
                                    }
                                }
                            }
                        }
                    }
                skip:
                    if (e->type != FIELD_OBJ_ENEMY)
                        break;
                    if (e->u.enemy.body == NULL || !e->u.enemy.body->active)
                        break;
                    e = e->u.enemy.body;
                    if (++hops > 1)
                        break;
                }
            }
        }
    }
    if (bro->objSides && bro->moveMode && bro->moveStopsAtObjs)
    {
        obj_end_move(bro);
        obj_end_jump(bro);
    }
}

/* Works out on which side the bro touches `other` (1, 2, 4, 8) and whether from below or above (0x10, 0x20),
 * keeps both and returns them; 0 when the boxes do not touch. */
u8 bro_touches_obj(struct FieldObj *bro, struct FieldObj *other)
{
    s32 aw, ad, ah;
    u16 bw, bd, bh;
    s32 left, limX, ox, top, limY, oy, z, zd, limZ, oz;
    s32 kind, zlo, bx34, yA, yB, sum;

    if (other->active && !other->disabled && other->touchable)
    {
        aw = bro->boxWidth;
        ad = bro->boxDepth;
        ah = bro->boxHeight;
        bw = other->boxWidth;
        bd = other->boxDepth;
        bh = other->boxHeight;

        left = other->posX - (bw >> 1);
        limX = bro->boxX;
        if (left < limX)
            ox = left + bw - limX;
        else
            ox = limX + aw - left;
        if (ox >= 0)
        {
            top = other->posY + other->boxOfsY;
            limY = bro->boxY;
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
                limZ = bro->boxZ;
                if (z <= limZ)
                    oz = z + bh - limZ;
                else
                    oz = limZ + ah - z;
                if (oz >= 0)
                {
                    u8 bits = 0;

                    kind = 0;
                    if (bro->prev.standingOn == other->index)
                        kind = 2;
                    else if (ox > 0 && oy > 0)
                    {
                        zlo = bro->prev.posZ + bro->prev.zOffset;
                        if (zlo + ah <= z)
                            kind = 1;
                        else if (zlo >= z + bh)
                            kind = 2;
                    }

                    bx34 = other->prev.posX;
                    yA = bro->prev.posY + bro->boxOfsY - ad / 2;
                    yB = other->prev.posY + other->boxOfsY - (bd >> 1);
                    if (bro->prev.posX == bx34 && yA == yB)
                    {
                        u32 facing = bro->dir;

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
                            if (bro->prev.posX < other->posX)
                                bits |= 2;
                            else
                                bits |= 8;
                        }
                        else if (yA > top - ad / 2)
                            bits |= 1;
                        else
                            bits |= 4;
                    }

                    bro->u.bro.contactIndex = other->index;
                    bro->u.bro.sides = bits;
                    bro->u.bro.kind = kind;
                    return bits | (kind << 4);
                }
            }
        }
    }
    return 0;
}

/* Is the bro inside the box of `other`, which stops him? */
u8 bro_overlaps_obj(struct FieldObj *bro, struct FieldObj *other)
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
    if (bro->standingOn == other->index)
        return 0;

    aw = bro->boxWidth;
    ad = bro->boxDepth;
    ah = bro->boxHeight;
    bw = other->boxWidth;
    bd = other->boxDepth;
    bh = other->boxHeight;

    left = other->posX - (bw >> 1);
    limX = bro->boxX;
    if (left < limX)
        ox = left + bw - limX;
    else
        ox = limX + aw - left;
    if (ox <= 0)
        return 0;

    top = other->posY + other->boxOfsY;
    limY = bro->boxY;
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
    limZ = bro->boxZ;
    if (z <= limZ)
        oz = z + bh - limZ;
    else
        oz = limZ + ah - z;
    if (oz <= 0)
        return 0;
    return 1;
}
