/* Object contact scans, attached sprite setup, projectile step, overlap resolution, wall snapping
 * and motion sweep across tiles. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/field_obj.h"
#include "struct/water_shot.h"
#include "struct/bro_button.h"
#include "struct/vtable.h"
#include "struct/stack_arg.h"
#include "field/map_loader.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "globals.h"
#include "struct/map_tile.h"
#include "struct/room.h"

struct MapTile;

struct FieldMap;

/* gFrameAttrTable row for eight directions with mirrored ones sharing frames
   (see obj_set_dir_anim): frame in bits 0-6, drawn flipped in bit 7. */
#define FRAME_ATTR_8DIR_MIRRORED 0x20

/* Inlined copy of bro_restore_action_set. */
static inline void bro_shift_slots(struct FieldObj *obj)
{
    if (obj->u.bro.button->savedPos[1] != -1)
    {
        obj->u.bro.button->actionSet = obj->u.bro.button->nextActionSet;
        obj->u.bro.button->listPos[!obj->u.bro.leads] = obj->u.bro.button->savedPos[1];
        obj->u.bro.button->savedPos[1] = -1;
    }
}

struct MapTile *map_tile_heights(struct FieldMap *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC,
                                 SlotFlagArg adjust, ByteArg flag);
extern const u16 gAttachedSpriteProtoTable[];

/* bro_tool_hits_obj: per mode two boxes (rows mode * 2 and mode * 2 + 1), per direction
   (dir * 4) the x0, x1, y0, y1 offsets from the object's position. */
extern const s16 gBoxOffsetTable[][32];
extern const u8 gDirFrontSides[];
extern const u8 gDirRearSides[];

/* whether an area overlaps the ground area of an object */
static inline s32 area_hits_obj(struct FieldObj *obj, s32 left, s32 right, s32 top, s32 bottom)
{
    u32 width = obj->boxWidth;
    s32 objLeft = obj->posX - (width >> 1);
    s32 objTop;

    if (left >= (s32)(objLeft + width) || right <= objLeft)
        return 0;
    objTop = obj->posY + obj->boxOfsY;
    if (top <= objTop - obj->boxDepth || bottom >= objTop)
        return 0;
    return 1;
}

/* Looks for an object that the bro's hammer (tool 0) or hand (1) reaches, in front of him or, for enemies, a
 * little further. The hammer only hits while its sprite comes down. Returns 1 when it is stopped by the
 * object. */
u8 bro_tool_hits_obj(struct FieldObj *obj, u32 mode, struct FieldObj **list, u32 count)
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
    u32 pushes;
    u32 dir;
    struct FieldObj *cur;

    if (mode != 1 && !(obj->u.bro.mini && obj->sprite->frame > 2 && obj->sprite->frame <= 4) &&
        !(obj->sprite->frame == 3 || obj->sprite->frame == 4))
        return 0;
    if (mode == 0)
    {
        if (obj->u.bro.mini)
        {
            switch (obj->sprite->frame)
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
            switch (obj->sprite->frame)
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
    else if (obj->u.bro.mini)
    {
        zMax = 0x1000;
        zMin = 0x100;
    }
    else
    {
        zMax = 0x2000;
        zMin = 0x100;
    }

    aLeft = obj->posX + gBoxOffsetTable[mode * 2][(dir = obj->dir) * 4 + 0];
    aRight = obj->posX + gBoxOffsetTable[mode * 2][dir * 4 + 1];
    aTop = obj->posY + gBoxOffsetTable[mode * 2][dir * 4 + 2];
    aBottom = obj->posY + gBoxOffsetTable[mode * 2][dir * 4 + 3];
    bLeft = obj->posX + gBoxOffsetTable[mode * 2 + 1][dir * 4 + 0];
    bRight = obj->posX + gBoxOffsetTable[mode * 2 + 1][dir * 4 + 1];
    bTop = obj->posY + gBoxOffsetTable[mode * 2 + 1][dir * 4 + 2];
    bBottom = obj->posY + gBoxOffsetTable[mode * 2 + 1][dir * 4 + 3];
    baseZ = obj->posZ + obj->zOffset;
    zMax += baseZ;
    zMin += baseZ;

    for (remaining = count; remaining != 0; remaining--, list++)
    {
        cur = *list;
        depth = 0;
        while (1)
        {
            if (cur->index != obj->index && cur->active && !cur->disabled && cur->type != FIELD_OBJ_SCREEN &&
                (cur->solidToBros || cur->touchable))
            {
                if (cur->type == FIELD_OBJ_ENEMY ? area_hits_obj(cur, aLeft, aRight, aTop, aBottom)
                                                 : area_hits_obj(cur, bLeft, bRight, bTop, bBottom))
                {
                    curZ = cur->posZ + cur->zOffset;
                    if (zMin < curZ + cur->boxHeight && zMax > curZ)
                    {
                        if (obj->stoppedByObjs & (mode == 0 ? cur->savedSolidToBros : cur->solidToBros))
                            obj->objSides |= gDirFrontSides[obj->dir];
                        pushes = cur->stoppedByBros;
                        if (pushes & obj->solidToObjs)
                            (*list)->objSides |= gDirRearSides[obj->dir];
                        if (obj->interacts)
                        {
                            u32 stops = obj->stoppedByObjs;

                            if ((stops & cur->touchable) && obj->u.bro.sides == 0)
                            {
                                obj->u.bro.contactIndex = cur->index;
                                obj->u.bro.contactChild = depth;
                                obj->u.bro.sides = gDirFrontSides[obj->dir];
                                obj->u.bro.contactTool = mode;
                            }
                        }
                        if (mode == 0 ? cur->savedSolidToBros : cur->solidToBros)
                            return 1;
                    }
                }
            }
            if (cur->type != FIELD_OBJ_ENEMY)
                break;
            if (cur->u.enemy.body == NULL || !cur->u.enemy.body->active)
                break;
            cur = cur->u.enemy.body;
            if (++depth > 1)
                break;
        }
    }
    return 0;
}

extern const s16 gProbeRows[][8][6];
extern const u8 gShotProbePoints[];

/* Does the bro's hammer or hand hit a wall? The hammer passes the tiles of kind 8 at the layers it can
 * break. */
u8 bro_tool_hits_tile(struct FieldObj *obj, u32 mode)
{
    const s16 *rows;
    s32 zHi;
    s32 zLo;
    s32 outA;
    s32 outB;
    s32 outC;
    u32 i;
    struct MapTile *tile;
    s32 x;
    s32 y;

    if (mode != 1 && !(obj->u.bro.mini && obj->sprite->frame > 2 && obj->sprite->frame <= 4) &&
        !(obj->sprite->frame == 3 || obj->sprite->frame == 4))
        return 0;
    rows = gProbeRows[mode][obj->dir];
    if (mode == 0)
    {
        if (obj->u.bro.mini)
        {
            switch (sprite_frame(obj->sprite))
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
            switch (sprite_frame(obj->sprite))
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
    else if (obj->u.bro.mini)
    {
        zHi = 0x1000;
        zLo = 0x100;
    }
    else
    {
        zHi = 0x2000;
        zLo = 0x100;
    }
    zHi += obj->posZ;
    zLo += obj->posZ;
    for (i = 0; i <= 8; i++)
    {
        x = obj->posX + rows[gShotProbePoints[i * 2]];
        y = obj->posY + rows[gShotProbePoints[i * 2 + 1]];
        tile = map_tile_heights(obj->map, x, y, &outA, &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
        if (zLo <= outA)
        {
            /* Byte-wide "flip then mask" test of the first layer bit: its 1 shares one hoisted register with
               the byte arguments of map_tile_heights above. */
            if (mode != 0 || tile->kind != 8 || ((tile->layers ^ 1) & 1))
                return 1;
        }
        else if (outB >= 0 && zLo <= outC && zHi > outB &&
                 (!(tile->openTop & (obj->stoppedByTiles & 1)) ||
                  tile->floor + tile->height + tile->top != 0) &&
                 (mode != 0 || tile->kind != 8 || !(tile->layers & 2)))
            return 1;
    }
    return 0;
}

/* Looks for something above the buried bro. He cannot come out there unless it allows it. */
void bro_scan_objs_above(struct FieldObj *obj, struct FieldObj **list, s32 count)
{
    struct FieldObj *other;
    struct FieldObj *found;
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

    left = obj->posX - (obj->boxWidth >> 1);
    bottom = obj->posY + obj->boxOfsY;
    found = NULL;
    for (i = 0; i < count; i++, list++)
    {
        other = *list;
        depth = 0;
        while (1)
        {
            if (other->active && other->touchable)
            {
                w = other->boxWidth;
                d = other->boxDepth;
                myW = obj->boxWidth;
                myD = obj->boxDepth;
                oLeft = w;
                oLeft = other->posX - (oLeft >> 1);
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
                    oBottom = other->posY + other->boxOfsY;
                    if (oBottom > bottom)
                        dy = bottom - (oBottom - d);
                    else
                        dy = oBottom - (bottom - myD);
                    if (dy > 0)
                    {
                        dz = (other->posZ + other->zOffset) - obj->posZ;
                        if (other->solidToBros ? (dz <= 0x2800) : (dz <= 0))
                        {
                            obj->u.bro.blockIndex = other->index;
                            found = other;
                            if (other->contactKind > 1)
                            {
                                obj->u.bro.contactIndex = other->index;
                                obj->u.bro.contactChild = depth;
                            }
                            break;
                        }
                    }
                }
            }
            if (other->type != FIELD_OBJ_ENEMY)
                break;
            other = other->u.enemy.body;
            if (other == NULL)
                break;
            if (!other->active)
                break;
            if ((++depth) > 1)
                break;
        }
    }
    bro_shift_slots(obj);
    if (found != NULL && !found->allowsActions)
        obj->u.bro.button->blockReasons |= BLOCK_JUMP;
}

/* Gives the shot a new sprite after a menu or battle, an empty one while it is not active. The sprite's
 * colours use palette slot 12; the animation goes by the direction. */
void shot_create_sprite(struct WaterShot *obj)
{
    u32 paletteSlots;
    struct Sprite *sprite;
    u32 spriteId;
    u32 anim;
    s32 frame;
    u32 flipped;
    u8 attr;

    if (!obj->active)
    {
        obj->sprite = create_obj_de4(0, -1, 1, -1, -1, -1, -1);
        return;
    }
    spriteId = gAttachedSpriteProtoTable[obj->kind - 2];
    find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &paletteSlots, 0xc);
    sprite = create_obj_de4(0, spriteId, 1, -1, -1, -1, -1);
    obj->sprite = sprite;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + obj->dir];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    obj_queue_update(obj->sprite);
    if (obj->startFrame != 0)
    {
        frame = obj->startFrame;
        while (frame >= obj->sprite->frameCount)
        {
            frame -= obj->sprite->frameCount;
        }
        sprite_set_anim(obj->sprite, anim, frame, NULL, 0);
    }
    obj->sprite->oam.flip.x = flipped;
}

extern const s16 gAttachedSpriteZOffsetTable[];
extern const u8 gPartShapeRow00[];
extern const u16 gAttachedSpriteSpeedTable[];
extern const s16 gDirectionStepVectors[];
extern const s16 gAttachedSpriteLimitTable[];
extern const s16 gAttachedSpriteOffsetTable[];
extern const u8 gSpriteFlipTable[];

/* Starts a shot of the given kind from the bro src, in the direction the bro faces. */
void shot_start(struct WaterShot *obj, u32 kind, struct FieldObj *src, s32 frame)
{
    struct Sprite *sprite;
    const u8 *shape;
    u32 spriteId;
    u32 anim;
    u32 flipped;
    u8 attr;
    s32 x;
    s32 y;

    obj->kind = kind;
    kind -= 2;
    spriteId = gAttachedSpriteProtoTable[kind];
    setup_obj_10bc(obj->sprite, 0, spriteId, 1, -1, -1, -1, -1);
    sprite = obj->sprite;
    obj->dir = src->dir;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + obj->dir];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    obj_queue_update(obj->sprite);
    if (frame != 0)
    {
        obj->startFrame = frame;
        while (frame >= obj->sprite->frameCount)
            frame -= obj->sprite->frameCount;
        sprite_set_anim(obj->sprite, anim, frame, NULL, 0);
    }
    obj->sprite->oam.flip.x = flipped;

    /* start position: the source object's, plus the kind's z offset */
    x = src->posX;
    obj->prevX = x;
    obj->posX = x;
    y = src->posY;
    obj->prevY = y;
    obj->posY = y;
    obj->posZ = obj->prevZ = src->posZ;
    obj->zOffset = obj->prevZOffset = src->zOffset + gAttachedSpriteZOffsetTable[kind];

    /* hit box: six 6-bit extents packed into the part shape row */
    shape = &gPartShapeRow00[obj->sprite->spriteId * 7];
    obj->boxWidth = ((((shape[0] >> 3) << 1) & 0x3F) + 2) * 0x100;
    obj->boxHeight = ((((shape[0] << 3) | (shape[1] >> 5)) & 0x3F) + 1) * 0x100;
    obj->boxDepth = ((((shape[1] << 1) | (shape[2] >> 7)) & 0x3F) + 1) * 0x100;
    obj->tileBoxWidth = ((((shape[2] >> 2) << 1) & 0x3F) + 2) * 0x100;
    obj->tileBoxHeight = ((((shape[2] << 4) | (shape[3] >> 4)) & 0x3F) + 1) * 0x100;
    obj->tileBoxDepth = ((((shape[3] << 2) | (shape[4] >> 6)) & 0x3F) + 1) * 0x100;

    /* speed along the facing direction, and the distance limit */
    obj->speed = gAttachedSpriteSpeedTable[kind];
    obj->speedX = ((s16)obj->speed * gDirectionStepVectors[obj->dir * 2]) / 256;
    obj->speedY = ((s16)obj->speed * gDirectionStepVectors[obj->dir * 2 + 1]) / 256;
    obj->range = gAttachedSpriteLimitTable[kind] * 0x100;
    obj->posX = x + gAttachedSpriteOffsetTable[kind * 16 + obj->dir * 2];
    obj->posY = y + gAttachedSpriteOffsetTable[kind * 16 + obj->dir * 2 + 1];
    obj->depthLayer = (obj->dir >= 3 && obj->dir <= 5) ? 0xD : 0xE;
    obj->map = src->map;
    obj->solid = gSpriteFlipTable[kind];
    obj->active = 1;
    obj->travelled = 0;
    obj->objSides = 0;
    obj->tileSides = 0;
    obj->owner = src;
}

/* One frame of a shot. Animation n + 5 is the splash of animation n; when it has ended the shot is no longer
 * active. Kind 4 splashes at once, the others fly until they hit something or reach their range. */
void shot_step(struct WaterShot *obj, struct FieldObj **list, u32 count)
{
    s32 frame;
    u32 travelled;

    if (obj->active)
    {
        if (obj->sprite->anim > 4)
        {
            if ((obj->sprite->flags.byte & 0x20) != 0)
                obj->active = 0;
        }
        else if (obj->kind == 4)
        {
            sprite_set_anim(obj->sprite, obj->sprite->anim + 5, 0, NULL, 0);
            shot_resolve_contacts(obj, list, count);
        }
        else
        {
            obj->posX += obj->speedX;
            obj->posY += obj->speedY;
            travelled = obj->speed;
            travelled += obj->travelled;
            obj->travelled = travelled;
            if ((u16)travelled > obj->range)
            {
                shot_end(obj);
            }
            else
            {
                shot_resolve_contacts(obj, list, count);
                if (shot_stop_at_tiles(obj) != 0 || (((u8 *)obj)[2] & 0xF) != 0 /* objSides */)
                {
                    sprite_set_anim(obj->sprite, obj->sprite->anim + 5, 0, NULL, 0);
                    if (obj->startFrame != 0)
                    {
                        /* wrapped to the animation's length */
                        frame = obj->startFrame;
                        while (frame >= obj->sprite->frameCount)
                        {
                            frame -= obj->sprite->frameCount;
                        }
                        sprite_set_anim(obj->sprite, obj->sprite->anim, frame, NULL, 0);
                    }
                    obj->sprite->flags.bits.mode = ANIM_VANISH;
                }
                shot_settle_on_tiles(obj);
            }
        }
    }
}

/* Takes the priority of the shot's sprite from the map, as obj_update_priority does. */
void shot_update_priority(struct WaterShot *obj)
{
    s32 x;
    s32 y;
    s32 i;
    s32 x1;
    s32 end;
    s32 level;
    s32 low;
    u32 lv;
    struct MapTile *tile;

    x = obj->posX / 0x1000;
    y = obj->posY / 0x1000;
    tile = field_map_tile_at(obj->map, x, y);
    if (obj->onUpperFloor)
    {
        level = tile->prioTop;
    }
    else
    {
        level = tile->prio;
        i = (obj->posX - 0x800) / 0x1000;
        x1 = (obj->posX + 0x700) / 0x1000;
        for (; i <= x1; i++)
        {
            tile = field_map_tile_at(obj->map, i, y);
            if (tile->top == 0)
            {
                lv = tile->prio;
                if (lv > level)
                {
                    level = lv;
                    x = i;
                    if (tile->prioFinal)
                        break;
                }
            }
        }
        y = obj->posY / 0x1000;
        end = (obj->posY - obj->zOffset) / 0x1000 - 1;
        do
        {
            y--;
            tile = field_map_tile_at(obj->map, x, y);
            low = tile->prio;
            if (level > low)
                level = low;
            if (y <= end)
                break;
        } while (1);
    }
    obj->sprite->priority.bits.prio0 = level;
}

/* Returns the first zone that contains a shot of kind 4, or NULL. A zone without a height only counts when the
 * shot is on the ground. */
struct RoomZone *shot_find_zone(struct WaterShot *obj, struct RoomZoneTable *table)
{
    s32 pointX;
    s32 pointY;
    s32 pointZ;
    u16 marginX;
    s32 extraY;
    s32 zoneCount;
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
    struct RoomZone *zone;

    if (obj->active && obj->kind == 4)
    {
        pointX = obj->posX / 0x100;
        pointY = obj->posY / 0x100;
        pointZ = (obj->posZ + obj->zOffset) / 0x100;
        marginX = obj->tileBoxWidth >> 8;
        extraY = obj->tileBoxDepth >> 8;
        zoneCount = table->count;
        zone = (struct RoomZone *)((u8 *)table - ((table->offset[1] << 8) | table->offset[0]));
        for (i = 0; i < zoneCount; i++, zone++)
        {
            x0 = zone->cellX << 4;
            x1 = x0 + (zone->width << 4);
            xe = x1 - 1;
            y0 = zone->cellY << 4;
            y1 = y0 + (zone->depth << 4);
            yh = y1 - 1;
            z0 = (zone->z & ZONE_SIZE_MASK) << 3;
            zh = zone->height & ZONE_SIZE_MASK;
            zMax = 0xFF << 3;
            if (zh != 0x7F)
                zMax = zh << 3;
            z1 = z0 + zMax;
            if (ZONE_TRIGGER(zone) == ZONE_TOUCH)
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
            if (zMax == 0 && obj->zOffset != 0)
                continue;
            return zone;
        }
    }
    return NULL;
}

/* Stops the shot at the first object it hits; one that puts up a script gets it as the leading bro's touch. */
void shot_resolve_contacts(struct WaterShot *obj, struct FieldObj **list, s32 count)
{
    struct FieldObj *other;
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
    left = obj->posX - (obj->boxWidth >> 1);
    top = obj->posY;
    z = obj->posZ + obj->zOffset;
    for (i = 0; i < count; i++, list++)
    {
        other = *list;
        depth = 0;
    again:
        if (((obj->owner->index != other->index) && other->active) && (!other->disabled))
        {
            w = other->boxWidth;
            d = other->boxDepth;
            h = other->boxHeight;
            myW = obj->boxWidth;
            myD = obj->boxDepth;
            myH = obj->boxHeight;
            lo = w >> 1;
            lo = other->posX - lo;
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
                oy = other->posY;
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
                    lo = other->posZ + other->zOffset;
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
                        oSx = other->prev.posX;
                        sy = obj->prevY - (myD / 2);
                        oSy = other->prev.posY - (d >> 1);
                        sx = obj->prevX;
                        if ((sx == oSx) && (sy == oSy))
                        {
                            dir = obj->dir;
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
                                if (sx < other->posX)
                                {
                                    hit = 2;
                                    push = 8;
                                    if (other->solidToBros && obj->solid)
                                    {
                                        obj->posX = other->posX - ((obj->boxWidth + other->boxWidth) >> 1);
                                    }
                                }
                                else
                                {
                                    hit = 8;
                                    push = 2;
                                    if (other->solidToBros && obj->solid)
                                    {
                                        obj->posX = other->posX + ((obj->boxWidth + other->boxWidth) >> 1);
                                    }
                                }
                            }
                            else if (sy > (oy2 - (myD / 2)))
                            {
                                hit = 1;
                                push = 4;
                                if (other->solidToBros && obj->solid)
                                {
                                    obj->posY = oy + obj->boxDepth;
                                }
                            }
                            else
                            {
                                hit = 4;
                                push = 1;
                                if (other->solidToBros && obj->solid)
                                {
                                    obj->posY = oy - other->boxDepth;
                                }
                            }
                        }
                        if (other->solidToBros && obj->solid)
                        {
                            obj->objSides |= hit;
                            other->objSides |= push;
                        }
                        if ((obj->owner->u.bro.sides == 0) || (!obj->owner->u.bro.contactByShot))
                        {
                            obj->owner->u.bro.contactByShot = 1;
                            obj->owner->u.bro.contactIndex = other->index;
                            obj->owner->u.bro.contactChild = depth;
                            obj->owner->u.bro.sides |= hit;
                            obj->owner->u.bro.contactTool = obj->kind;
                        }
                    }
                }
            }
        }
        if (other->type == FIELD_OBJ_ENEMY)
        {
            if ((other->u.enemy.body != NULL) && other->u.enemy.body->active)
            {
                other = other->u.enemy.body;
                if ((++depth) <= 1)
                {
                    goto again;
                }
            }
        }
    }
}

/* cell_offsets as shot_stop_at_tiles calls it: coordinates passed as plain ints. */
typedef struct MapTile *(*CellOffsetsFn)(struct WaterShot *obj, s32 x, s32 y, s32 *outA, s32 *outB,
                                         s32 *outC);
/* Per facing (4 bytes each): the sides to test, -1-terminated; 4-7 are the corners. */
extern const s8 gWallSnapCommandTable[];

/* Stops the shot at the first wall on its way. */
u8 shot_stop_at_tiles(struct WaterShot *obj)
{
    s32 hA, hB, hC;
    s32 prevLeft, prevRight, prevTop, prevBottom, prevZLo, prevZHi;
    s32 left, right, top, bottom, zLo, zHi, dir, pass;
    const s8 *cmd;
    s32 mask, x, y;
    s32 c;
    if (!obj->solid)
        return obj->tileSides;
    prevLeft = obj->prevX - obj->tileBoxWidth / 2;
    prevRight = prevLeft + obj->tileBoxWidth;
    prevTop = obj->prevY - (obj->tileBoxDepth - 0x100);
    prevBottom = obj->prevY + 0x100;
    prevZLo = obj->prevZ + obj->prevZOffset;
    prevZHi = prevZLo + obj->tileBoxHeight;
    left = obj->posX - obj->tileBoxWidth / 2;
    right = left + obj->tileBoxWidth;
    top = obj->posY - (obj->tileBoxDepth - 0x100);
    bottom = top + obj->tileBoxDepth;
    zLo = obj->posZ + obj->zOffset;
    zHi = zLo + obj->tileBoxHeight;
    dir = obj->dir;
    for (pass = 0; pass < 2; pass++)
    {
        cmd = &gWallSnapCommandTable[dir * 4];
        do
        {
            x = obj->posX;
            y = obj->posY;
            mask = 0;
            c = *cmd++;
            if (c > 3 && (pass == 0 || obj->tileSides != 0))
                break;
            switch (c)
            {
            case 0:
            {
                s32 tx = prevLeft / 4096, ty = prevTop / 4096 - pass, end = (prevRight - 256) / 4096;
                for (; tx <= end; tx++)
                {
                    s32 l, r, b, flag;
                    struct MapTile *tile;
                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass && hA > obj->prevZ && hA > zLo && ((ty + 1) << 12) > top)
                    {
                        y = ((ty + 1) << 12) + (obj->tileBoxDepth - 256);
                        mask |= 2;
                        obj->tileSides |= 1;
                        break;
                    }
                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo ||
                        hB >= (obj->prevZ + obj->prevZOffset + obj->tileBoxHeight) || hC <= obj->prevZ)
                        continue;
                    l = tx << 12;
                    r = (tx + 1) << 12;
                    b = (ty + 1) << 12;
                    if (tile->blockShape == 14 && tx == prevLeft / 4096)
                    {
                        s32 t, dx, dy;
                        if (b - top - (left - l) <= 0)
                            continue;
                        t = b - 4096;
                        dx = left - l;
                        dy = top - t;
                        x = dx + (4096 - dx - dy) / 2 + l + (obj->tileBoxWidth >> 1);
                        x &= ~255;
                        y = (dy + (4096 - dy - dx) / 2 + t + (obj->tileBoxDepth - 256)) & ~255;
                        mask = 3;
                        obj->tileSides |= 1;
                    }
                    else if (tile->blockShape == 12 && tx == end)
                    {
                        s32 t, rr, dy;
                        if (b - top - (r - right) <= 0)
                            continue;
                        t = b - 4096;
                        rr = right - l;
                        dy = top - t;
                        x = dy + (rr - dy) / 2 + l - (obj->tileBoxWidth >> 1);
                        x &= ~255;
                        y = (rr + (dy - rr) / 2 + t + (obj->tileBoxDepth - 256)) & ~255;
                        mask = 3;
                        obj->tileSides |= 1;
                    }
                    else if (tile->kind != 6 && tile->kind != 7)
                    {
                        flag = pass;
                        switch (MAP_TILE_BLOCK_SHAPE(tile))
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
                            y = b + (obj->tileBoxDepth - 256);
                            mask |= 2;
                            obj->tileSides |= 1;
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
                    struct MapTile *tile;
                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass && hA > obj->prevZ && hA > zLo && (ty << 12) < bottom)
                    {
                        y = (ty << 12) - 256;
                        mask |= 2;
                        obj->tileSides |= 4;
                        break;
                    }
                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo ||
                        hB >= (obj->prevZ + obj->prevZOffset + obj->tileBoxHeight) || hC <= obj->prevZ)
                        continue;
                    l = tx << 12;
                    r = (tx + 1) << 12;
                    t = ty << 12;
                    if (tile->blockShape == 15 && tx == prevLeft / 4096)
                    {
                        s32 a = bottom - t, d = left - l;
                        if (a - d <= 0)
                            continue;
                        x = a + (d - a) / 2 + l + (obj->tileBoxWidth >> 1);
                        x &= ~255;
                        y = (d + (a - d) / 2 + t - 256) & ~255;
                        mask = 3;
                        obj->tileSides |= 4;
                    }
                    else if (tile->blockShape == 13 && tx == end)
                    {
                        s32 a = bottom - t, g;
                        if (a - (r - right) <= 0)
                            continue;
                        g = right - l;
                        x = g + (4096 - g - a) / 2 + l - (obj->tileBoxWidth >> 1);
                        x &= ~255;
                        y = (a + (4096 - a - g) / 2 + t - 256) & ~255;
                        mask = 3;
                        obj->tileSides |= 4;
                    }
                    else if (tile->kind != 6 && tile->kind != 7)
                    {
                        flag = pass;
                        switch (MAP_TILE_BLOCK_SHAPE(tile))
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
                            obj->tileSides |= 4;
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
                    struct MapTile *tile;
                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass && hA > obj->prevZ && hA > zLo && ((tx + 1) << 12) > left)
                    {
                        x = ((tx + 1) << 12) + (obj->tileBoxWidth >> 1);
                        mask |= 1;
                        obj->tileSides |= 8;
                        break;
                    }
                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo ||
                        hB >= (obj->prevZ + obj->prevZOffset + obj->tileBoxHeight) || hC <= obj->prevZ)
                        continue;
                    t = ty << 12;
                    b = (ty + 1) << 12;
                    r = (tx + 1) << 12;
                    if (tile->blockShape == 14 && ty == prevTop / 4096)
                    {
                        s32 l, dx, dy;
                        if (r - left - (top - t) <= 0)
                            continue;
                        l = r - 4096;
                        dx = left - l;
                        dy = top - t;
                        x = dx + (4096 - dx - dy) / 2 + (obj->tileBoxWidth >> 1) + l;
                        x &= ~255;
                        y = dy + (4096 - dy - dx) / 2 + (obj->tileBoxDepth - 256) + t;
                        y &= ~255;
                        mask = 3;
                        obj->tileSides |= 8;
                    }
                    else if (tile->blockShape == 15 && ty == end)
                    {
                        s32 l, dx, a;
                        if (r - left - (b - bottom) <= 0)
                            continue;
                        l = r - 4096;
                        dx = left - l;
                        a = bottom - t;
                        x = a + (dx - a) / 2 + l + (obj->tileBoxWidth >> 1);
                        x &= ~255;
                        y = (dx + (a - dx) / 2 + t - 256) & ~255;
                        mask = 3;
                        obj->tileSides |= 8;
                    }
                    else if (tile->kind != 6 && tile->kind != 7)
                    {
                        flag = pass;
                        switch (MAP_TILE_BLOCK_SHAPE(tile))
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
                            x = r + (obj->tileBoxWidth >> 1);
                            mask |= 1;
                            obj->tileSides |= 8;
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
                    struct MapTile *tile;
                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass && hA > obj->prevZ && hA > zLo && (tx << 12) < right)
                    {
                        x = (tx << 12) - (obj->tileBoxWidth >> 1);
                        mask |= 1;
                        obj->tileSides |= 2;
                        break;
                    }
                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo ||
                        hB >= (obj->prevZ + obj->prevZOffset + obj->tileBoxHeight) || hC <= obj->prevZ)
                        continue;
                    t = ty << 12;
                    b = (ty + 1) << 12;
                    l = tx << 12;
                    if (tile->blockShape == 12 && ty == prevTop / 4096)
                    {
                        s32 rr = right - l, dy = top - t;
                        if (rr - dy <= 0)
                            continue;
                        x = dy + (rr - dy) / 2 + l - (obj->tileBoxWidth >> 1);
                        x &= ~255;
                        y = (rr + (dy - rr) / 2 + t + (obj->tileBoxDepth - 256)) & ~255;
                        mask = 3;
                        obj->tileSides |= 2;
                    }
                    else if (tile->blockShape == 13 && ty == end)
                    {
                        s32 rr = right - l, a;
                        if (rr - (b - bottom) <= 0)
                            continue;
                        a = bottom - t;
                        x = rr + (4096 - rr - a) / 2 + l - (obj->tileBoxWidth >> 1);
                        x &= ~255;
                        y = (a + (4096 - a - rr) / 2 + t - 256) & ~255;
                        mask = 3;
                        obj->tileSides |= 2;
                    }
                    else if (tile->kind != 6 && tile->kind != 7)
                    {
                        flag = pass;
                        switch (MAP_TILE_BLOCK_SHAPE(tile))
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
                            x = l - (obj->tileBoxWidth >> 1);
                            mask |= 1;
                            obj->tileSides |= 2;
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
                    if (hA > obj->prevZ && hA > zLo)
                    {
                        y = (cy << 12) + (obj->tileBoxDepth - 256);
                        mask |= 2;
                        obj->tileSides |= 1;
                    }
                    else if (hB >= 0 && hB < (obj->prevZ + obj->prevZOffset + obj->tileBoxHeight) &&
                             hC > obj->prevZ && hB < zHi && hC > zLo && ((ty + 1) << 12) > top)
                    {
                        y = ((ty + 1) << 12) + (obj->tileBoxDepth - 256);
                        mask |= 2;
                        obj->tileSides |= 1;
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
                    if (hA > obj->prevZ && hA > zLo)
                    {
                        y = (cy << 12) + (obj->tileBoxDepth - 256);
                        mask |= 2;
                        obj->tileSides |= 1;
                    }
                    else if (hB >= 0 && hB < (obj->prevZ + obj->prevZOffset + obj->tileBoxHeight) &&
                             hC > obj->prevZ && hB < zHi && hC > zLo && ((ty + 1) << 12) > top)
                    {
                        y = ((ty + 1) << 12) + (obj->tileBoxDepth - 256);
                        mask |= 2;
                        obj->tileSides |= 1;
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
                    if (hA > obj->prevZ && hA > zLo)
                    {
                        y = (ty << 12) - 256;
                        mask |= 2;
                        obj->tileSides |= 4;
                    }
                    else if (hB >= 0 && hB < (obj->prevZ + obj->prevZOffset + obj->tileBoxHeight) &&
                             hC > obj->prevZ && hB < zHi && hC > zLo && (ty << 12) < bottom)
                    {
                        y = (ty << 12) - 256;
                        mask |= 2;
                        obj->tileSides |= 4;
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
                    if (hA > obj->prevZ && hA > zLo)
                    {
                        y = (ty << 12) - 256;
                        mask |= 2;
                        obj->tileSides |= 4;
                    }
                    else if (hB >= 0 && hB < (obj->prevZ + obj->prevZOffset + obj->tileBoxHeight) &&
                             hC > obj->prevZ && hB < zHi && hC > zLo && (ty << 12) < bottom)
                    {
                        y = (ty << 12) - 256;
                        mask |= 2;
                        obj->tileSides |= 4;
                    }
                }
                break;
            }
            }
            if (mask & 1)
            {
                obj->posX = x;
                left = x - obj->tileBoxWidth / 2;
                right = left + obj->tileBoxWidth;
            }
            if (mask & 2)
            {
                obj->posY = y;
                top = y - (obj->tileBoxDepth - 256);
                bottom = top + obj->tileBoxDepth;
            }
        } while (*cmd != -1);
    }
    return obj->tileSides;
}

/*
 * Gives a shot that has moved its new ground: the top of the block below it (then it is on the upper floor)
 * or the floor of the cell.
 */
void shot_settle_on_tiles(struct WaterShot *obj)
{
    s32 hits[4];
    s32 groundZ;
    s32 ceilZ;
    s32 baseZ;
    s32 headZ;
    u32 cell;
    u32 kind;
    u8 landed;

    if (obj->posX == obj->prevX && obj->posY == obj->prevY && obj->posZ == obj->prevZ &&
        obj->zOffset == obj->prevZOffset)
        return;
    ceilZ = 0xFFFFFF;
    groundZ = 0;
    {
        register s32 z asm("r1") = obj->posZ;
        hits[3] = z + obj->zOffset;
    }
    cell = *(
        u32 *)(map_tile_heights(obj->map, obj->posX, obj->posY, &hits[0], &hits[1], &hits[2], (u8)1, (u8)1));
    if (hits[2] >= 0)
    {
        kind = (cell << 12) >> 28;
        if (kind == 6)
            kind = 0;
    }
    baseZ = hits[0];
    if (groundZ < hits[2])
        groundZ = hits[2];
    map_tile_heights(obj->map, obj->posX + ((obj->tileBoxWidth >> 1) - 0x100),
                     obj->posY - (obj->tileBoxDepth - 0x100), &hits[0], &hits[1], &hits[2], (u8)0, (u8)1);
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
        obj->zOffset = headZ - groundZ;
        if (obj->zOffset < 0)
            obj->zOffset = 0;
        obj->posZ = groundZ;
        obj->onUpperFloor = 1;
    }
    else
    {
        obj->zOffset = headZ - baseZ;
        if (obj->zOffset < 0)
            obj->zOffset = 0;
        obj->posZ = baseZ;
        if (baseZ + obj->zOffset < 0)
        {
            obj->zOffset = 0;
            obj->posZ = 0;
        }
        obj->onUpperFloor = 0;
    }
}

/* Looks up the map cell at (x, y) and writes three offsets taken from its 32-bit word: nibble 0 (bits
 * 20-23), nibble 1 (bits 16-19) and nibble 2 (bits 8-11), each times 0x800 and doubled when bit 31 is
 * set. outB and outC are only set when bits 20-23 are non-zero; otherwise both are -1. Returns the cell. */
struct MapTile *cell_offsets(struct WaterShot *obj, s16 x, s16 y, u32 *outA, u32 *outB, u32 *outC)
{
    struct MapTile *cell = field_map_tile_at(obj->map, x, y);
    u32 offA = (cell->floor << 11) << cell->doubled;

    *outA = offA;
    if (cell->top != 0)
    {
        u32 offB = offA + ((cell->height << 11) << cell->doubled);

        *outB = offB;
        *outC = offB + ((cell->top << 11) << cell->doubled);
    }
    else
    {
        *outC = -1;
        *outB = -1;
    }
    return cell;
}
