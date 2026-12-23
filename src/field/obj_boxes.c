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

/* What a bro can touch during each action (enum BroAction), for the one in front and the one behind: bits for
 * FieldObjBro.meetsChars and the ones after it */
extern u8 *gAttachedSpriteCodePtrTable[];
#define MEETS_BOARDS 2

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

/* The height of the lower part of a sprite, which has a priority of its own (prio1) */
#define LOWER_PART 16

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
        s32 halfWidth;
        s32 y;

        if (obj->index == other->index)
            continue;
        if (other->disabled)
            continue;
        if (!other->autoPriority || !other->visible)
            continue;
        x = obj->screenX;
        halfWidth = obj->spriteWidth >> 1;
        if (x - halfWidth >= other->screenX + (other->spriteWidth >> 1))
            continue;
        if (x + halfWidth <= other->screenX - (other->spriteWidth >> 1))
            continue;
        y = obj->sprite->y;
        if (y >= other->sprite->y + other->spriteHeight)
            continue;
        if (y <= other->sprite->y - other->spriteHeight)
            continue;
        if ((TO_PIXELS(obj->posY) >= TO_PIXELS(other->posY) ||
             OBJ_Z(obj) >= OBJ_Z(other) + other->boxHeight) &&
            !obj->u.bro.drawnBelowAll)
        {
            if (y - LOWER_PART < other->sprite->y &&
                obj->sprite->priority.bits.prio1 > other->sprite->priority.bits.prio1)
                obj->sprite->priority.bits.prio1 = other->sprite->priority.bits.prio1;
            if (obj->sprite->y - obj->spriteHeight < other->sprite->y - LOWER_PART &&
                obj->sprite->priority.bits.prio0 > other->sprite->priority.bits.prio0)
                obj->sprite->priority.bits.prio0 = other->sprite->priority.bits.prio0;
            if (obj->sprite->y - LOWER_PART > other->sprite->y &&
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
            if (other->sprite->y - LOWER_PART < obj->sprite->y &&
                other->sprite->priority.bits.prio1 > obj->sprite->priority.bits.prio1)
            {
                other->sprite->priority.bits.prio1 = obj->sprite->priority.bits.prio1;
                other->updateLevels = 1;
            }
            if (other->sprite->y - other->spriteHeight < obj->sprite->y - LOWER_PART &&
                other->sprite->priority.bits.prio0 > obj->sprite->priority.bits.prio0)
            {
                other->sprite->priority.bits.prio0 = obj->sprite->priority.bits.prio0;
                other->updateLevels = 1;
            }
            if (other->sprite->y - LOWER_PART > obj->sprite->y &&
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
    s32 x;
    s32 y;
    s32 z;
    u16 width;
    s32 depth;
    s32 zoneCount;
    s32 i;
    s32 lastY;
    s32 zoneBottom;
    s32 zoneTop;
    s32 zoneHeight;
    s32 height;
    struct RoomZone *zone;

    if (bro->active && bro->interacts)
    {
        x = TO_PIXELS(bro->posX);
        y = TO_PIXELS(bro->posY);
        z = TO_PIXELS(OBJ_Z(bro));
        width = bro->tileBoxWidth >> 8;
        depth = bro->tileBoxDepth >> 8;
        zoneCount = table->count;
        /* the zones are before the table */
        zone = (struct RoomZone *)((u8 *)table - ((table->offset[1] << 8) | table->offset[0]));
        for (i = 0; i < zoneCount; i++, zone++)
        {
            s32 firstX = CELL_PIXELS(zone->cellX);
            s32 right = firstX + CELL_PIXELS(zone->width);
            s32 lastX = right - 1;
            s32 firstY = CELL_PIXELS(zone->cellY);
            s32 bottom = firstY + CELL_PIXELS(zone->depth);

            lastY = bottom - 1;
            zoneBottom = (zone->z & ZONE_SIZE_MASK) * 8;
            height = zone->height & ZONE_SIZE_MASK;
            zoneHeight = 0xFF * 8;
            if (height != ZONE_ENDLESS)
                zoneHeight = height * 8;
            zoneTop = zoneBottom + zoneHeight;
            if (ZONE_TRIGGER(zone) == ZONE_TOUCH)
            {
                firstX -= width >> 1;
                lastX += width >> 1;
                firstY -= 1;
                lastY = bottom + (depth - 2);
            }
            else
            {
                firstX += 4;
                lastX = right - 5;
                firstY += 7;
            }
            if (x < firstX || x > lastX || y < firstY || y > lastY || z < zoneBottom || z > zoneTop)
                continue;
            if (zoneHeight == 0 && bro->zOffset > 0)
                continue;
            return zone;
        }
    }
    return NULL;
}

/* The corners of the bro's feet that are on the ground */
enum FeetCorner
{
    CORNER_BACK_LEFT = 1,
    CORNER_BACK_RIGHT = 2,
    CORNER_FRONT_LEFT = 4,
    CORNER_FRONT_RIGHT = 8,
    ALL_CORNERS = 15
};

#define TEST_CORNER(x, y, corner)                                                         \
    map_tile_heights(bro->map, x, y, &floor, &blockBottom, &blockTop, (u8)0,              \
                     (u8)(bro->stoppedByTiles != 0));                                     \
    if (cellZ == TO_CELL(floor) || (blockTop != NO_HEIGHT && cellZ == TO_CELL(blockTop))) \
        corners |= corner;

/* Finds the exit the bro stands in with his whole width, on the floor if `grounded` and facing its way if
 * useDir; offsetX and offsetY get his place in it. (`back` is tested before it is set.) */
struct RoomExit *bro_find_exit(struct FieldObj *bro, struct RoomExit *exit, s32 *offsetX, s32 *offsetY,
                               ByteArg groundedArg, ByteArg useDirArg)
{
    u32 grounded = groundedArg.value;
    u32 useDir = useDirArg.value;
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 left;
    s32 right;
    s32 back;
    s32 front;
    u8 corners;
    s32 cellZ;
    const u8 *dirs;
    s32 i;
    u32 width;

    if (grounded && bro->zOffset != 0)
        return NULL;
    if (exit == NULL)
        return NULL;
    width = bro->u.bro.zoneWidth;
    left = bro->posX - PIXELS(width >> 1);
    right = left + PIXELS(width - 1);
    if (left < 0 || back < 0)
        return NULL;
    back = bro->posY - PIXELS(bro->u.bro.zoneHeight - 1);
    front = back + PIXELS(bro->u.bro.zoneHeight - 1);
    corners = 0;
    /* which corners are on the height he is at */
    cellZ = TO_CELL(bro->posZ);

    TEST_CORNER(left, back, CORNER_BACK_LEFT);
    TEST_CORNER(right, back, CORNER_BACK_RIGHT);
    TEST_CORNER(left, front, CORNER_FRONT_LEFT);
    TEST_CORNER(right, front, CORNER_FRONT_RIGHT);

    /* not only two corners across from each other, or three */
    if (!((gTableCornerMask >> corners) & 1))
        return NULL;

    /* the cells he stands on */
    left /= ONE_CELL;
    right /= ONE_CELL;
    back /= ONE_CELL;
    front /= ONE_CELL;
    switch (corners)
    {
    case CORNER_BACK_LEFT:
        right = left;
        front = back;
        break;
    case CORNER_BACK_RIGHT:
        left = right;
        back = front;
        break;
    case CORNER_BACK_LEFT | CORNER_BACK_RIGHT:
        front = back;
        break;
    case CORNER_FRONT_LEFT:
        right = left;
        back = front;
        break;
    case CORNER_BACK_LEFT | CORNER_FRONT_LEFT:
        right = left;
        break;
    case CORNER_FRONT_RIGHT:
        left = right;
        back = front;
        break;
    case CORNER_BACK_RIGHT | CORNER_FRONT_RIGHT:
        left = right;
        break;
    case CORNER_FRONT_LEFT | CORNER_FRONT_RIGHT:
        back = front;
        break;
    case ALL_CORNERS:
        break;
    }

    if (useDir)
        dirs = &gTableDirClass[bro->dir];
    for (;;)
    {
        if ((u32)left >= exit->left && (u32)right <= exit->right && (u32)back >= exit->top &&
            (u32)front <= exit->bottom && obj_on_upper_floor(bro) == exit->upperFloor)
        {
            if (useDir)
            {
                u32 exitDir = exit->dir;

                for (i = 0; i < 3; i++)
                {
                    if (dirs[i] == exitDir)
                    {
                        *offsetX = bro->posX - CELLS(exit->left);
                        *offsetY = bro->posY - CELLS(exit->top);
                        return exit;
                    }
                }
            }
            else
            {
                *offsetX = bro->posX - CELLS(exit->left);
                *offsetY = bro->posY - CELLS(exit->top);
                return exit;
            }
        }
        if (!exit->last)
        {
            exit++;
            continue;
        }
        break;
    }
    return NULL;
}

/* Forgets what the bro touches, and looks up what he can touch while he does what he does now. */
void bro_clear_contacts(struct FieldObj *bro)
{
    u8 kinds;
    u8 one;

    obj_clear_contacts(bro);
    bro->u.bro.contactIndex = -1;
    bro->u.bro.contactByShot = 0;
    bro->u.bro.contactChild = 0;
    bro->u.bro.sides = 0;
    bro->u.bro.kind = 0;
    bro->u.bro.blockIndex = -1;
    bro->u.bro.contactTrigger = 0;
    bro->u.bro.contactTool = TOOL_NONE;
    bro->u.bro.inZone = 0;
    if (bro->u.bro.onlyMeetsBoards)
        kinds = MEETS_BOARDS;
    else
        kinds = gAttachedSpriteCodePtrTable[BRO_PLACE(bro)][bro->action];
    one = 1;
    bro->u.bro.meetsChars = kinds & one;
    kinds >>= 1;
    bro->u.bro.meetsBoards = kinds & one;
    kinds >>= 1;
    bro->u.bro.meetsBlocks = kinds & one;
    kinds >>= 1;
    bro->u.bro.meetsEnemies = kinds & one;
    kinds >>= 1;
    bro->u.bro.unk352_4 = kinds & one;
    kinds >>= 1;
    bro->u.bro.unk352_5 = kinds & one;
}

/* How far two boxes go into each other, 0 or less if they do not touch: from left to right, and from the back to
 * the front, which is where the position of an object is */
#define OVERLAP_X(overlap, left, width, otherLeft, otherWidth) \
    if ((otherLeft) < (left))                                  \
        overlap = (otherLeft) + (otherWidth) - (left);         \
    else                                                       \
        overlap = (left) + (width) - (otherLeft);

#define OVERLAP_Y(overlap, front, depth, otherFront, otherDepth) \
    if ((otherFront) > (front))                                  \
        overlap = (front) - ((otherFront) - (otherDepth));       \
    else                                                         \
        overlap = (otherFront) - ((front) - (depth));

/* Whose box is smaller the higher the other one touches it */
enum Tapers
{
    TAPERS_NONE,
    TAPERS_OTHER,
    TAPERS_BRO
};

/* Puts the bro who went that way (LESS: `<` to the left and the back) back to `edge`: no further than where he
 * came from, unless he pushes the other one as well or is in the air, then up to `limit`. */
#define STOP_BRO_AT(pos, LESS, MORE, limit, edge)                                             \
    if (bro->pos LESS bro->prev.pos || (tapers == TAPERS_OTHER && bro->prev.zOffset > 0))     \
    {                                                                                         \
        s32 furthest, stop;                                                                   \
                                                                                              \
        if (stopsOther || (bro->followsFloor && (bro->zOffset > 0 || bro->prev.zOffset > 0))) \
            furthest = limit;                                                                 \
        else                                                                                  \
            furthest = bro->prev.pos;                                                         \
        stop = edge;                                                                          \
        if (stop MORE furthest)                                                               \
            stop = furthest;                                                                  \
        if (stop MORE bro->pos)                                                               \
            bro->pos = stop;                                                                  \
    }

/* obj_resolve_contacts for a bro. Also goes through the bodies of the enemies, and notes who he touches and
 * how. */
void bro_resolve_contacts(struct FieldObj *bro, struct FieldObj **list, s32 count, u8 buried)
{
    s32 boxLeft;
    s32 posY;
    s32 bottom;
    s16 nearestBelow;
    u32 byBros;

    if (!bro->active)
        return;
    if (bro->disabled)
        return;
    byBros = bro->stoppedByBros;

    if (!(byBros | bro->stoppedByObjs))
        return;
    boxLeft = bro->posX - (bro->boxWidth >> 1);
    posY = bro->posY;
    bottom = bro->posZ;
    if (bro->zOffset > 0 || (bro->zOffset < 0 && bro->prev.zOffset < 0))
        bottom += bro->zOffset;
    /* how far below him the object is that he would land on */
    nearestBelow = bro->linkIndex != -1 ? OBJ_Z(bro) - OBJ_Z(list[bro->linkIndex]) : 0;
    {
        s32 remaining = bro->stoppedByObjs ? count : 2;
        struct FieldObj *other;

        for (; remaining != 0; remaining--, list++)
        {
            other = *list;
            if (bro->index != other->index && (buried == 0 || other->stopsBuried))
            {
                s32 bodies = 0;
                u32 stopsBro;
                u32 stopsOther;

                while (1)
                {
                    if (other->active && (!other->disabled || other->index == bro->prev.standingOn) &&
                        other->prev.standingOn != bro->index)
                    {
                        if (other->type == FIELD_OBJ_BRO)
                        {
                            stopsBro = bro->stoppedByBros & other->solidToBros;
                            stopsOther = other->stoppedByBros & bro->solidToBros;
                        }
                        else
                        {
                            stopsBro = bro->stoppedByObjs & other->solidToBros;
                            stopsOther = other->stoppedByBros & bro->solidToObjs;
                        }
                        if (stopsBro)
                        {
                            s32 otherWidth, otherDepth, otherOfsY, broWidth, broDepth, broOfsY;
                            s32 otherLeft, otherFront, otherBottom, broLeft, broFront, broBottom;
                            s32 overlapX, overlapY, overlapZ;

                            otherWidth = other->boxWidth;
                            otherLeft = other->posX - (other->boxWidth >> 1);
                            broWidth = bro->boxWidth;
                            broLeft = boxLeft;
                            OVERLAP_X(overlapX, broLeft, broWidth, otherLeft, otherWidth);
                            if (overlapX > 0)
                            {
                                otherOfsY = other->boxOfsY;
                                otherDepth = other->boxDepth;
                                otherFront = other->posY + otherOfsY;
                                broOfsY = bro->boxOfsY;
                                broDepth = bro->boxDepth;
                                broFront = posY + broOfsY;
                                OVERLAP_Y(overlapY, broFront, broDepth, otherFront, otherDepth);
                                if (overlapY > 0)
                                {
                                    broBottom = bottom;
                                    otherBottom = obj_box_bottom(other);
                                    if (otherBottom <= broBottom)
                                    {
                                        overlapZ = otherBottom + other->boxHeight - broBottom;
                                        if (overlapZ <= 0 && otherBottom + other->boxHeight >= bro->posZ &&
                                            (bro->linkIndex == -1 || -overlapZ < nearestBelow))
                                        {
                                            nearestBelow = -overlapZ;
                                            bro->linkIndex = other->index;
                                        }
                                    }
                                    else
                                    {
                                        overlapZ = broBottom + bro->boxHeight - otherBottom;
                                    }
                                    if (overlapZ >= 0)
                                    {
                                        s32 broSide, otherSide, contact, otherContact, tapers;
                                        s32 prevX, otherPrevX, prevY, otherPrevY;
                                        u32 dir;

                                        /* above or below: as it was in the last frame */
                                        broSide = 0;
                                        otherSide = 0;
                                        contact = 0;
                                        otherContact = 0;
                                        if (bro->prev.standingOn == other->index)
                                        {
                                            contact = OBJ_BELOW;
                                            otherContact = OBJ_ABOVE;
                                        }
                                        else if (bro->prev.posZ + bro->prev.zOffset + bro->boxHeight <=
                                                 otherBottom)
                                        {
                                            contact = OBJ_ABOVE;
                                            otherContact = OBJ_BELOW;
                                        }
                                        else if (bro->prev.posZ + bro->prev.zOffset >=
                                                 otherBottom + other->boxHeight)
                                        {
                                            contact = OBJ_BELOW;
                                            otherContact = OBJ_ABOVE;
                                        }
                                        if (other->standable && contact == OBJ_BELOW)
                                        {
                                            if (bro->prev.standingOn != other->index)
                                                bro->zOffset = WHOLE_PIXELS(bro->zOffset + overlapZ);
                                            bro->linkIndex = other->index;
                                            bro->standingOn = other->index;
                                            nearestBelow = 0;
                                            if (bro->moveHeld)
                                                obj_end_jump(bro);
                                            else if (bro->jumpFrame >= 0)
                                                obj_reset_jump(bro);
                                        }
                                        else if (contact == OBJ_ABOVE)
                                        {
                                            if (bro->prev.objContact != OBJ_ABOVE &&
                                                other->prev.standingOn != bro->index)
                                            {
                                                bro->zOffset -= overlapZ;
                                                if (bro->jumpFrame >= 0 && bro->speedZ > 0)
                                                    bro->speedZ = -bro->speedZ;
                                            }
                                        }
                                        else
                                        {
                                            /* beside it. What cannot be stood on tapers off towards its
                                             * top when one of the two comes from above */
                                            tapers = TAPERS_NONE;
                                            if (!other->standable)
                                            {
                                                if (otherBottom <= broBottom && bro->prev.zOffset > 0)
                                                {
                                                    otherWidth = DIV(otherWidth * overlapZ, other->boxHeight);
                                                    otherLeft = other->posX - otherWidth / 2;
                                                    otherDepth = DIV(otherDepth * overlapZ, other->boxHeight);
                                                    otherOfsY = DIV(otherOfsY * overlapZ, other->boxHeight);
                                                    otherFront = other->posY + otherOfsY;
                                                    tapers = TAPERS_OTHER;
                                                }
                                                else if (contact == 0 && broBottom <= otherBottom &&
                                                         other->prev.zOffset > 0)
                                                {
                                                    broWidth = DIV(broWidth * overlapZ, bro->boxHeight);
                                                    broLeft = bro->posX - broWidth / 2;
                                                    broDepth = DIV(broDepth * overlapZ, bro->boxHeight);
                                                    broOfsY = DIV(broOfsY * overlapZ, bro->boxHeight);
                                                    broFront = bro->posY + broOfsY;
                                                    tapers = TAPERS_BRO;
                                                }
                                                if (tapers != TAPERS_NONE)
                                                {
                                                    OVERLAP_X(overlapX, broLeft, broWidth, otherLeft,
                                                              otherWidth);
                                                    if (overlapX <= 0)
                                                        goto skip;
                                                    OVERLAP_Y(overlapY, broFront, broDepth, otherFront,
                                                              otherDepth);
                                                    if (overlapY <= 0)
                                                        goto skip;
                                                }
                                            }
                                            /* the side: from where they were in the last frame, or from
                                             * the direction if that was the same place (for left and
                                             * right it is the wrong one) */
                                            prevX = bro->prev.posX;
                                            otherPrevX = other->prev.posX;
                                            prevY = bro->prev.posY;
                                            otherPrevY = other->prev.posY;
                                            if (prevX == otherPrevX && prevY == otherPrevY)
                                            {
                                                dir = bro->dir;
                                                if (dir <= DIR8_UP_RIGHT)
                                                {
                                                    broSide = OBJ_SIDE_UP;
                                                    otherSide = OBJ_SIDE_DOWN;
                                                }
                                                else if (dir <= DIR8_RIGHT)
                                                {
                                                    broSide = OBJ_SIDE_LEFT;
                                                    otherSide = OBJ_SIDE_RIGHT;
                                                }
                                                else if (dir <= DIR8_DOWN_LEFT)
                                                {
                                                    broSide = OBJ_SIDE_DOWN;
                                                    otherSide = OBJ_SIDE_UP;
                                                }
                                                else if (dir <= DIR8_LEFT)
                                                {
                                                    broSide = OBJ_SIDE_RIGHT;
                                                    otherSide = OBJ_SIDE_LEFT;
                                                }
                                                else
                                                {
                                                    broSide = OBJ_SIDE_UP;
                                                    otherSide = OBJ_SIDE_DOWN;
                                                }
                                            }
                                            else
                                            {
                                                s32 prevDepth = broDepth;
                                                s32 otherPrevDepth = otherDepth;
                                                s32 prevOfsY = broOfsY;
                                                s32 otherPrevOfsY = otherOfsY;

                                                if (tapers == TAPERS_OTHER)
                                                {
                                                    s32 prevBottom = bro->prev.posZ + bro->prev.zOffset;
                                                    s32 prevOverlapZ = other->prev.posZ +
                                                                       other->prev.zOffset +
                                                                       other->boxHeight - prevBottom;

                                                    otherPrevDepth =
                                                        DIV(other->boxDepth * prevOverlapZ, other->boxHeight);
                                                    otherPrevOfsY =
                                                        DIV(other->boxOfsY * prevOverlapZ, other->boxHeight);
                                                }
                                                else if (tapers == TAPERS_BRO)
                                                {
                                                    s32 prevBottom = bro->prev.posZ + bro->prev.zOffset;
                                                    s32 otherPrevBottom =
                                                        other->prev.posZ + other->prev.zOffset;
                                                    s32 prevOverlapZ =
                                                        prevBottom + bro->boxHeight - otherPrevBottom;

                                                    prevDepth =
                                                        DIV(bro->boxDepth * prevOverlapZ, bro->boxHeight);
                                                    prevOfsY =
                                                        DIV(bro->boxOfsY * prevOverlapZ, bro->boxHeight);
                                                }
                                                if (prevY + prevOfsY - prevDepth <
                                                        otherPrevY + otherPrevOfsY &&
                                                    prevY + prevOfsY >
                                                        otherPrevY + otherPrevOfsY - otherPrevDepth)
                                                {
                                                    if (bro->prev.posX < other->prev.posX)
                                                    {
                                                        broSide = OBJ_SIDE_RIGHT;
                                                        otherSide = OBJ_SIDE_LEFT;
                                                    }
                                                    else
                                                    {
                                                        broSide = OBJ_SIDE_LEFT;
                                                        otherSide = OBJ_SIDE_RIGHT;
                                                    }
                                                }
                                                else if (bro->prev.posY > other->prev.posY)
                                                {
                                                    broSide = OBJ_SIDE_UP;
                                                    otherSide = OBJ_SIDE_DOWN;
                                                }
                                                else
                                                {
                                                    broSide = OBJ_SIDE_DOWN;
                                                    otherSide = OBJ_SIDE_UP;
                                                }
                                            }
                                            /* back to the edge of the other */
                                            if (broSide == OBJ_SIDE_LEFT)
                                            {
                                                STOP_BRO_AT(posX, <, >,
                                                            other->posX +
                                                                ((other->boxWidth + bro->boxWidth) >> 1),
                                                            other->posX + (otherWidth + broWidth) / 2);
                                            }
                                            else if (broSide == OBJ_SIDE_RIGHT)
                                            {
                                                STOP_BRO_AT(posX, >, <,
                                                            other->posX -
                                                                ((other->boxWidth + bro->boxWidth) >> 1),
                                                            other->posX - (otherWidth + broWidth) / 2);
                                            }
                                            else if (broSide == OBJ_SIDE_UP)
                                            {
                                                STOP_BRO_AT(posY, <, >,
                                                            other->posY + (other->boxOfsY + bro->boxDepth -
                                                                           bro->boxOfsY),
                                                            other->posY + (otherOfsY + broDepth - broOfsY));
                                            }
                                            else
                                                STOP_BRO_AT(posY, >, <,
                                                            other->posY + (other->boxOfsY - other->boxDepth -
                                                                           bro->boxOfsY),
                                                            other->posY + (otherOfsY - otherDepth - broOfsY));
                                        }
                                        if (stopsBro)
                                        {
                                            bro->objSides |= broSide;
                                            bro->objContact |= contact;
                                            if (bro->touchedIndex == -1)
                                                bro->touchedIndex = other->index;
                                            if (other->type == FIELD_OBJ_BRO)
                                                bro->touchedBro = 1;
                                            else
                                                bro->touchedObj = 1;
                                        }
                                        if (stopsOther)
                                        {
                                            other->objSides |= otherSide;
                                            other->objContact |= otherContact;
                                            if (bro->touchedIndex == -1)
                                                bro->touchedIndex = other->index;
                                            other->touchedBro = 1;
                                        }
                                    }
                                }
                            }
                        }
                    }
                skip: /* then the body of the enemy */
                    if (other->type != FIELD_OBJ_ENEMY)
                        break;
                    if (other->u.enemy.body == NULL || !other->u.enemy.body->active)
                        break;
                    other = other->u.enemy.body;
                    if (++bodies > 1)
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

/* Works out on which side the bro touches `other` (enum FieldObjSide) and whether he is below or above it (enum
 * ObjContact, in bits 4 and 5), keeps both and returns them; 0 when the boxes do not touch. */
u8 bro_touches_obj(struct FieldObj *bro, struct FieldObj *other)
{
    s32 width, depth, height;
    u16 otherWidth, otherDepth, otherHeight;
    s32 otherLeft, left, overlapX, otherFront, front, overlapY, otherBottom, zOffset, bottom, overlapZ;
    s32 contact, prevBottom, otherPrevX, prevMiddle, otherPrevMiddle, reach;

    if (other->active && !other->disabled && other->touchable)
    {
        width = bro->boxWidth;
        depth = bro->boxDepth;
        height = bro->boxHeight;
        otherWidth = other->boxWidth;
        otherDepth = other->boxDepth;
        otherHeight = other->boxHeight;

        otherLeft = other->posX - (otherWidth >> 1);
        left = bro->boxX;
        OVERLAP_X(overlapX, left, width, otherLeft, otherWidth);
        if (overlapX >= 0)
        {
            otherFront = other->posY + other->boxOfsY;
            front = bro->boxY;
            OVERLAP_Y(overlapY, front, depth, otherFront, otherDepth);
            if (overlapY >= 0 && (overlapY != 0 || overlapX != 0))
            {
                otherBottom = other->posZ;
                zOffset = other->zOffset;
                if (zOffset > 0 || (zOffset < 0 && other->prev.zOffset < 0))
                    otherBottom += zOffset;
                bottom = bro->boxZ;
                if (otherBottom <= bottom)
                    overlapZ = otherBottom + otherHeight - bottom;
                else
                    overlapZ = bottom + height - otherBottom;
                if (overlapZ >= 0)
                {
                    u8 sides = 0;

                    contact = 0;
                    if (bro->prev.standingOn == other->index)
                        contact = OBJ_BELOW;
                    else if (overlapX > 0 && overlapY > 0)
                    {
                        prevBottom = bro->prev.posZ + bro->prev.zOffset;
                        if (prevBottom + height <= otherBottom)
                            contact = OBJ_ABOVE;
                        else if (prevBottom >= otherBottom + otherHeight)
                            contact = OBJ_BELOW;
                    }

                    otherPrevX = other->prev.posX;
                    prevMiddle = bro->prev.posY + bro->boxOfsY - depth / 2;
                    otherPrevMiddle = other->prev.posY + other->boxOfsY - (otherDepth >> 1);
                    if (bro->prev.posX == otherPrevX && prevMiddle == otherPrevMiddle)
                    {
                        u32 facing = bro->dir;

                        if (facing <= DIR8_UP_RIGHT)
                            sides |= OBJ_SIDE_UP;
                        else if (facing <= DIR8_RIGHT)
                            sides |= OBJ_SIDE_LEFT;
                        else if (facing <= DIR8_DOWN_LEFT)
                            sides |= OBJ_SIDE_DOWN;
                        else if (facing <= DIR8_LEFT)
                            sides |= OBJ_SIDE_RIGHT;
                        else
                            sides |= OBJ_SIDE_UP;
                    }
                    else
                    {
                        reach = (depth + otherDepth) >> 1;
                        if (prevMiddle < otherPrevMiddle + reach && prevMiddle > otherPrevMiddle - reach)
                        {
                            if (bro->prev.posX < other->posX)
                                sides |= OBJ_SIDE_RIGHT;
                            else
                                sides |= OBJ_SIDE_LEFT;
                        }
                        else if (prevMiddle > otherFront - depth / 2)
                            sides |= OBJ_SIDE_UP;
                        else
                            sides |= OBJ_SIDE_DOWN;
                    }

                    bro->u.bro.contactIndex = other->index;
                    bro->u.bro.sides = sides;
                    bro->u.bro.kind = contact;
                    return sides | (contact << 4);
                }
            }
        }
    }
    return 0;
}

/* Is the bro inside the box of `other`, which stops him? */
u8 bro_overlaps_obj(struct FieldObj *bro, struct FieldObj *other)
{
    s32 width, depth, height, otherDepth, otherHeight;
    u32 otherWidth;
    s32 otherLeft, left, overlapX, otherFront, front, overlapY, otherBottom, zOffset, bottom, overlapZ;

    if (!other->active)
        return 0;
    if (other->disabled)
        return 0;
    if (!other->solidToBros)
        return 0;
    if (bro->standingOn == other->index)
        return 0;

    width = bro->boxWidth;
    depth = bro->boxDepth;
    height = bro->boxHeight;
    otherWidth = other->boxWidth;
    otherDepth = other->boxDepth;
    otherHeight = other->boxHeight;

    otherLeft = other->posX - (otherWidth >> 1);
    left = bro->boxX;
    OVERLAP_X(overlapX, left, width, otherLeft, otherWidth);
    if (overlapX <= 0)
        return 0;

    otherFront = other->posY + other->boxOfsY;
    front = bro->boxY;
    OVERLAP_Y(overlapY, front, depth, otherFront, otherDepth);
    if (overlapY <= 0)
        return 0;

    otherBottom = other->posZ;
    zOffset = other->zOffset;
    if (zOffset > 0 || (zOffset < 0 && other->prev.zOffset < 0))
        otherBottom += zOffset;
    bottom = bro->boxZ;
    if (otherBottom <= bottom)
        overlapZ = otherBottom + otherHeight - bottom;
    else
        overlapZ = bottom + height - otherBottom;
    if (overlapZ <= 0)
        return 0;
    return 1;
}
