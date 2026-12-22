/* What a bro's hammer and hand hit, and the shots: their start, flight and end. */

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
#include "field/obj_entry_update.h"
#include "field/obj_motion.h"
#include "field/tile_stop.h"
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
    s32 baseZ;
    u32 pushes;
    u32 dir;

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
        struct FieldObj *cur = *list;
        s32 depth = 0;

        while (1)
        {
            if (cur->index != obj->index && cur->active && !cur->disabled && cur->type != FIELD_OBJ_SCREEN &&
                (cur->solidToBros || cur->touchable))
            {
                if (cur->type == FIELD_OBJ_ENEMY ? area_hits_obj(cur, aLeft, aRight, aTop, aBottom)
                                                 : area_hits_obj(cur, bLeft, bRight, bTop, bBottom))
                {
                    s32 curZ = cur->posZ + cur->zOffset;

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
        s32 x = obj->posX + rows[gShotProbePoints[i * 2]];
        s32 y = obj->posY + rows[gShotProbePoints[i * 2 + 1]];

        tile = TILE_QUERY(obj->map, x, y, &outA, &outB, &outC, (u8)1, (u8)(obj->stoppedByTiles != 0));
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
    s32 left = obj->posX - (obj->boxWidth >> 1);
    s32 bottom = obj->posY + obj->boxOfsY;
    struct FieldObj *found = NULL;
    s32 i;
    s32 oRight;
    s32 dy;

    for (i = 0; i < count; i++, list++)
    {
        struct FieldObj *other = *list;
        s32 depth = 0;

        while (1)
        {
            if (other->active && other->touchable)
            {
                u16 w = other->boxWidth;
                u16 d = other->boxDepth;
                u16 myW = obj->boxWidth;
                u16 myD = obj->boxDepth;
                s32 oLeft = w;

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
                    s32 oBottom = other->posY + other->boxOfsY;

                    if (oBottom > bottom)
                        dy = bottom - (oBottom - d);
                    else
                        dy = oBottom - (bottom - myD);
                    if (dy > 0)
                    {
                        s32 dz = (other->posZ + other->zOffset) - obj->posZ;

                        if (other->solidToBros ? (dz <= 0x2800) : (dz <= 0))
                        {
                            obj->u.bro.blockIndex = other->index;
                            found = other;
                            if (other->trigger > TRIGGER_TOUCHING)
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
    u16 paletteSlots;
    struct Sprite *sprite;
    u32 spriteId;
    u32 anim;
    u32 flipped;
    u8 attr;

    if (!obj->active)
    {
        obj->sprite = sprite_new(0, -1, 1, -1, -1, -1, -1);
        return;
    }
    spriteId = gAttachedSpriteProtoTable[obj->kind - 2];
    obj_palettes_load(0, 0x1004, 0, 0, 0, &paletteSlots, 0xc);
    sprite = sprite_new(0, spriteId, 1, -1, -1, -1, -1);
    obj->sprite = sprite;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + obj->dir];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    sprite_enlist(obj->sprite);
    if (obj->startFrame != 0)
    {
        s32 frame = obj->startFrame;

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
    sprite_change(obj->sprite, 0, spriteId, 1, -1, -1, -1, -1);
    sprite = obj->sprite;
    obj->dir = src->dir;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + obj->dir];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    sprite_enlist(obj->sprite);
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
    shape = &gPartShapeRow00[obj->sprite->spriteId * SIZE_ROW_LENGTH];
    obj->boxWidth = PIXELS(ROW_BOX_WIDTH(shape));
    obj->boxHeight = PIXELS(ROW_BOX_HEIGHT(shape));
    obj->boxDepth = PIXELS(ROW_BOX_DEPTH(shape));
    obj->tileBoxWidth = PIXELS(ROW_TILE_BOX_WIDTH(shape));
    obj->tileBoxHeight = PIXELS(ROW_TILE_BOX_HEIGHT(shape));
    obj->tileBoxDepth = PIXELS(ROW_TILE_BOX_DEPTH(shape));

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
    s32 x = TO_CELL(obj->posX);
    s32 y = TO_CELL(obj->posY);
    struct MapTile *tile = field_map_tile_at(obj->map, x, y);
    s32 i;
    s32 x1;
    s32 end;
    s32 level;
    s32 low;

    if (obj->onUpperFloor)
    {
        level = tile->prioTop;
    }
    else
    {
        level = tile->prio;
        i = TO_CELL(obj->posX - 0x800);
        x1 = TO_CELL(obj->posX + 0x700);
        for (; i <= x1; i++)
        {
            tile = field_map_tile_at(obj->map, i, y);
            if (tile->top == 0)
            {
                u32 lv = tile->prio;

                if (lv > level)
                {
                    level = lv;
                    x = i;
                    if (tile->prioFinal)
                        break;
                }
            }
        }
        y = TO_CELL(obj->posY);
        end = TO_CELL(obj->posY - obj->zOffset) - 1;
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
    s32 yh;
    s32 z0;
    s32 z1;
    s32 zMax;
    s32 zh;
    struct RoomZone *zone;

    if (obj->active && obj->kind == 4)
    {
        pointX = TO_PIXELS(obj->posX);
        pointY = TO_PIXELS(obj->posY);
        pointZ = TO_PIXELS(obj->posZ + obj->zOffset);
        marginX = obj->tileBoxWidth >> 8;
        extraY = obj->tileBoxDepth >> 8;
        zoneCount = table->count;
        zone = (struct RoomZone *)((u8 *)table - ((table->offset[1] << 8) | table->offset[0]));
        for (i = 0; i < zoneCount; i++, zone++)
        {
            s32 x0 = CELL_PIXELS(zone->cellX);
            s32 x1 = x0 + CELL_PIXELS(zone->width);
            s32 xe = x1 - 1;
            s32 y0 = CELL_PIXELS(zone->cellY);
            s32 y1 = y0 + CELL_PIXELS(zone->depth);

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
        if (other->type == FIELD_OBJ_ENEMY && (other->u.enemy.body != NULL) && other->u.enemy.body->active)
        {
            other = other->u.enemy.body;
            if ((++depth) <= 1)
            {
                goto again;
            }
        }
    }
}

/* The steps for each of the eight directions of the flight */
extern const s8 gWallSnapCommandTable[];

#define NOTE_STOP(side) obj->tileSides |= side
#define SLIDE_POS(pos) ((pos) & ~0xFF)

#define SHOT_TILE_HEIGHTS(col, row) cell_offsets(obj, col, row, &floor, &blockBottom, &blockTop)

/* The floor of the cell is higher than the shot was and is. */
#define SHOT_FLOOR_STOPS (floor > obj->prevZ && floor > bottom)

#define SHOT_OLD_TOP (obj->prevZ + obj->prevZOffset + obj->tileBoxHeight)

/* Stops the shot at the walls it has flown into since the last frame, or lets it slide along slanted corners, and notes
 * the sides in tileSides, which it returns. It works like obj_stop_at_tiles. */
u8 shot_stop_at_tiles(struct WaterShot *obj)
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 oldLeft;
    s32 oldRight;
    s32 oldBack;
    s32 oldFront;
    s32 oldBottom;
    s32 oldTop;
    s32 left;
    s32 right;
    s32 back;
    s32 front;
    s32 bottom;
    s32 top;
    s32 dir;
    s32 pass;

    if (!obj->solid)
        return obj->tileSides;

    oldLeft = obj->prevX - obj->tileBoxWidth / 2;
    oldRight = oldLeft + obj->tileBoxWidth;
    oldBack = obj->prevY - (obj->tileBoxDepth - ONE_PIXEL);
    oldFront = obj->prevY + ONE_PIXEL;
    oldBottom = obj->prevZ + obj->prevZOffset;
    oldTop = oldBottom + obj->tileBoxHeight;
    left = obj->posX - obj->tileBoxWidth / 2;
    right = left + obj->tileBoxWidth;
    back = obj->posY - (obj->tileBoxDepth - ONE_PIXEL);
    front = back + obj->tileBoxDepth;
    bottom = obj->posZ + obj->zOffset;
    top = bottom + obj->tileBoxHeight;
    dir = obj->dir;
    for (pass = 0; pass < 2; pass++)
    {
        const s8 *steps = &gWallSnapCommandTable[dir * 4];

        do
        {
            s32 stopX = obj->posX;
            s32 stopY = obj->posY;
            s32 stopped = 0;
            s32 step = *steps++;

            if (step > STEP_RIGHT && (pass == 0 || obj->tileSides != 0))
                break;
            switch (step)
            {
            case STEP_BACK:
            {
                s32 i = TO_CELL(oldLeft);
                s32 row = TO_CELL(oldBack) - pass;
                s32 last = TO_CELL(oldRight - ONE_PIXEL);

                for (; i <= last; i++)
                {
                    s32 x0;
                    s32 x1;
                    s32 y1;
                    s32 solid;
                    struct MapTile *tile = SHOT_TILE_HEIGHTS(i, row);

                    if (pass && SHOT_FLOOR_STOPS && CELLS(row + 1) > back)
                    {
                        STOP_BACK_AT(CELLS(row + 1));
                        break;
                    }
                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) < BLOCK_BACK_HALF)
                        continue;
                    if (blockBottom < 0 || blockBottom >= top || blockTop <= bottom ||
                        blockBottom >= SHOT_OLD_TOP || blockTop <= obj->prevZ)
                        continue;
                    x0 = CELLS(i);
                    x1 = CELLS(i + 1);
                    y1 = CELLS(row + 1);
                    if (tile->blockShape == BLOCK_BACK_LEFT && i == TO_CELL(oldLeft))
                    {
                        SLIDE_BACK_AT_LEFT();
                    }
                    else if (tile->blockShape == BLOCK_BACK_RIGHT && i == last)
                    {
                        SLIDE_BACK_AT_RIGHT();
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;
                        switch (MAP_TILE_BLOCK_SHAPE(tile))
                        {
                        case BLOCK_BACK_HALF:
                            y1 -= ONE_CELL / 2;
                            break;
                        case BLOCK_RIGHT_HALF:
                            x0 += ONE_CELL / 2;
                            break;
                        case BLOCK_LEFT_HALF:
                            x1 -= ONE_CELL / 2;
                            solid = TRUE;
                            /* fallthrough */
                        case BLOCK_FRONT_HALF:
                        default:
                            if (!solid)
                                continue;
                        }
                        if (CROSSES_X(x0, x1) && y1 <= oldBack && y1 > back)
                        {
                            STOP_BACK_AT(y1);
                        }
                    }
                }
                break;
            }
            case STEP_FRONT:
            {
                s32 i = TO_CELL(oldLeft);
                s32 row = TO_CELL(oldFront - ONE_PIXEL) + pass;
                s32 last = TO_CELL(oldRight - ONE_PIXEL);

                for (; i <= last; i++)
                {
                    s32 x0;
                    s32 x1;
                    s32 y0;
                    s32 solid;
                    struct MapTile *tile = SHOT_TILE_HEIGHTS(i, row);

                    if (pass && SHOT_FLOOR_STOPS && CELLS(row) < front)
                    {
                        STOP_FRONT_AT(CELLS(row));
                        break;
                    }
                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) < BLOCK_BACK_HALF)
                        continue;
                    if (blockBottom < 0 || blockBottom >= top || blockTop <= bottom ||
                        blockBottom >= SHOT_OLD_TOP || blockTop <= obj->prevZ)
                        continue;
                    x0 = CELLS(i);
                    x1 = CELLS(i + 1);
                    y0 = CELLS(row);
                    if (tile->blockShape == BLOCK_FRONT_LEFT && i == TO_CELL(oldLeft))
                    {
                        SLIDE_FRONT_AT_LEFT();
                    }
                    else if (tile->blockShape == BLOCK_FRONT_RIGHT && i == last)
                    {
                        SLIDE_FRONT_AT_RIGHT();
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;
                        switch (MAP_TILE_BLOCK_SHAPE(tile))
                        {
                        case BLOCK_FRONT_HALF:
                            y0 += ONE_CELL / 2;
                            break;
                        case BLOCK_RIGHT_HALF:
                            x0 += ONE_CELL / 2;
                            break;
                        case BLOCK_LEFT_HALF:
                            x1 -= ONE_CELL / 2;
                            solid = TRUE;
                            /* fallthrough */
                        case BLOCK_BACK_HALF:
                        default:
                            if (!solid)
                                continue;
                        }
                        if (CROSSES_X(x0, x1) && y0 >= oldFront && y0 < front)
                        {
                            STOP_FRONT_AT(y0);
                        }
                    }
                }
                break;
            }
            case STEP_LEFT:
            {
                s32 col = TO_CELL(oldLeft) - pass;
                s32 i = TO_CELL(oldBack);
                s32 last = TO_CELL(oldFront - ONE_PIXEL);

                for (; i <= last; i++)
                {
                    s32 y0;
                    s32 y1;
                    s32 x1;
                    s32 solid;
                    struct MapTile *tile = SHOT_TILE_HEIGHTS(col, i);

                    if (pass && SHOT_FLOOR_STOPS && CELLS(col + 1) > left)
                    {
                        STOP_LEFT_AT(CELLS(col + 1));
                        break;
                    }
                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) < BLOCK_BACK_HALF)
                        continue;
                    if (blockBottom < 0 || blockBottom >= top || blockTop <= bottom ||
                        blockBottom >= SHOT_OLD_TOP || blockTop <= obj->prevZ)
                        continue;
                    y0 = CELLS(i);
                    y1 = CELLS(i + 1);
                    x1 = CELLS(col + 1);
                    if (tile->blockShape == BLOCK_BACK_LEFT && i == TO_CELL(oldBack))
                    {
                        SLIDE_LEFT_AT_BACK();
                    }
                    else if (tile->blockShape == BLOCK_FRONT_LEFT && i == last)
                    {
                        SLIDE_LEFT_AT_FRONT();
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;
                        switch (MAP_TILE_BLOCK_SHAPE(tile))
                        {
                        case BLOCK_BACK_HALF:
                            y1 -= ONE_CELL / 2;
                            break;
                        case BLOCK_FRONT_HALF:
                            y0 += ONE_CELL / 2;
                            break;
                        case BLOCK_LEFT_HALF:
                            x1 -= ONE_CELL / 2;
                            solid = TRUE;
                            /* fallthrough */
                        case BLOCK_RIGHT_HALF:
                        default:
                            if (!solid)
                                continue;
                        }
                        if (CROSSES_Y(y0, y1) && x1 <= oldLeft && x1 > left)
                        {
                            STOP_LEFT_AT(x1);
                        }
                    }
                }
                break;
            }
            case STEP_RIGHT:
            {
                s32 col = TO_CELL(oldRight - ONE_PIXEL) + pass;
                s32 i = TO_CELL(oldBack);
                s32 last = TO_CELL(oldFront - ONE_PIXEL);

                for (; i <= last; i++)
                {
                    s32 y0;
                    s32 y1;
                    s32 x0;
                    s32 solid;
                    struct MapTile *tile = SHOT_TILE_HEIGHTS(col, i);

                    if (pass && SHOT_FLOOR_STOPS && CELLS(col) < right)
                    {
                        STOP_RIGHT_AT(CELLS(col));
                        break;
                    }
                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) < BLOCK_BACK_HALF)
                        continue;
                    if (blockBottom < 0 || blockBottom >= top || blockTop <= bottom ||
                        blockBottom >= SHOT_OLD_TOP || blockTop <= obj->prevZ)
                        continue;
                    y0 = CELLS(i);
                    y1 = CELLS(i + 1);
                    x0 = CELLS(col);
                    if (tile->blockShape == BLOCK_BACK_RIGHT && i == TO_CELL(oldBack))
                    {
                        SLIDE_RIGHT_AT_BACK();
                    }
                    else if (tile->blockShape == BLOCK_FRONT_RIGHT && i == last)
                    {
                        SLIDE_RIGHT_AT_FRONT();
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;
                        switch (MAP_TILE_BLOCK_SHAPE(tile))
                        {
                        case BLOCK_BACK_HALF:
                            y1 -= ONE_CELL / 2;
                            break;
                        case BLOCK_FRONT_HALF:
                            y0 += ONE_CELL / 2;
                            break;
                        case BLOCK_RIGHT_HALF:
                            x0 += ONE_CELL / 2;
                            solid = TRUE;
                            /* fallthrough */
                        default:
                            if (!solid)
                                continue;
                        }
                        if (CROSSES_Y(y0, y1) && x0 >= oldRight && x0 < right)
                        {
                            STOP_RIGHT_AT(x0);
                        }
                    }
                }
                break;
            }
            case STEP_BACK_LEFT:
            {
                s32 oldCol = TO_CELL(oldLeft);
                s32 col = oldCol - 1;
                s32 oldRow = TO_CELL(oldBack);
                s32 row = oldRow - 1;

                if (CELLS(oldCol) > left && CELLS(oldRow) > back)
                {
                    SHOT_TILE_HEIGHTS(col, row);
                    if (SHOT_FLOOR_STOPS)
                    {
                        STOP_BACK_AT(CELLS(oldRow));
                    }
                    else if (blockBottom >= 0 && blockBottom < SHOT_OLD_TOP && blockTop > obj->prevZ &&
                             blockBottom < top && blockTop > bottom && CELLS(row + 1) > back)
                    {
                        STOP_BACK_AT(CELLS(row + 1));
                    }
                }
                break;
            }
            case STEP_BACK_RIGHT:
            {
                s32 col = TO_CELL(oldRight - ONE_PIXEL) + 1;
                s32 oldRow = TO_CELL(oldBack);
                s32 row = oldRow - 1;

                if (CELLS(col) < right && CELLS(oldRow) > back)
                {
                    SHOT_TILE_HEIGHTS(col, row);
                    if (SHOT_FLOOR_STOPS)
                    {
                        STOP_BACK_AT(CELLS(oldRow));
                    }
                    else if (blockBottom >= 0 && blockBottom < SHOT_OLD_TOP && blockTop > obj->prevZ &&
                             blockBottom < top && blockTop > bottom && CELLS(row + 1) > back)
                    {
                        STOP_BACK_AT(CELLS(row + 1));
                    }
                }
                break;
            }
            case STEP_FRONT_LEFT:
            {
                s32 oldCol = TO_CELL(oldLeft);
                s32 col = oldCol - 1;
                s32 row = TO_CELL(oldFront - ONE_PIXEL) + 1;

                if (CELLS(oldCol) > left && CELLS(row) < front)
                {
                    SHOT_TILE_HEIGHTS(col, row);
                    if (SHOT_FLOOR_STOPS)
                    {
                        STOP_FRONT_AT(CELLS(row));
                    }
                    else if (blockBottom >= 0 && blockBottom < SHOT_OLD_TOP && blockTop > obj->prevZ &&
                             blockBottom < top && blockTop > bottom && CELLS(row) < front)
                    {
                        STOP_FRONT_AT(CELLS(row));
                    }
                }
                break;
            }
            case STEP_FRONT_RIGHT:
            {
                s32 col = TO_CELL(oldRight - ONE_PIXEL) + 1;
                s32 row = TO_CELL(oldFront - ONE_PIXEL) + 1;

                if (CELLS(col) < right && CELLS(row) < front)
                {
                    SHOT_TILE_HEIGHTS(col, row);
                    if (SHOT_FLOOR_STOPS)
                    {
                        STOP_FRONT_AT(CELLS(row));
                    }
                    else if (blockBottom >= 0 && blockBottom < SHOT_OLD_TOP && blockTop > obj->prevZ &&
                             blockBottom < top && blockTop > bottom && CELLS(row) < front)
                    {
                        STOP_FRONT_AT(CELLS(row));
                    }
                }
                break;
            }
            }
            if (stopped & STOPPED_X)
            {
                obj->posX = stopX;
                left = stopX - obj->tileBoxWidth / 2;
                right = left + obj->tileBoxWidth;
            }
            if (stopped & STOPPED_Y)
            {
                obj->posY = stopY;
                back = stopY - (obj->tileBoxDepth - ONE_PIXEL);
                front = back + obj->tileBoxDepth;
            }
        } while (*steps != STEPS_END);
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
    cell = *(u32 *)(TILE_QUERY(obj->map, obj->posX, obj->posY, &hits[0], &hits[1], &hits[2], (u8)1, (u8)1));
    if (hits[2] >= 0)
    {
        u32 kind = (cell << 12) >> 28;

        if (kind == 6)
            kind = 0;
    }
    baseZ = hits[0];
    if (groundZ < hits[2])
        groundZ = hits[2];
    TILE_QUERY(obj->map, obj->posX + ((obj->tileBoxWidth >> 1) - 0x100),
               obj->posY - (obj->tileBoxDepth - ONE_PIXEL), &hits[0], &hits[1], &hits[2], (u8)0, (u8)1);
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

/* The map cell at (x, y) and its heights: the floor, the upper floor and the ceiling, -1 for the last two if
 * there is no block in it. */
struct MapTile *cell_offsets(struct WaterShot *obj, s32 x, s32 y, s32 *floor, s32 *blockBottom, s32 *blockTop)
{
    struct MapTile *tile = field_map_tile_at(obj->map, (s16)x, (s16)y);
    s32 z = (tile->floor << 11) << tile->doubled;

    *floor = z;
    if (tile->top != 0)
    {
        s32 blockZ = z + ((tile->height << 11) << tile->doubled);

        *blockBottom = blockZ;
        *blockTop = blockZ + ((tile->top << 11) << tile->doubled);
    }
    else
    {
        *blockTop = NO_HEIGHT;
        *blockBottom = NO_HEIGHT;
    }
    return tile;
}
