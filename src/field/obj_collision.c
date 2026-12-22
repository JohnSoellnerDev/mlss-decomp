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
static inline void bro_shift_slots(struct FieldObj *bro)
{
    if (bro->u.bro.button->savedPos[1] != -1)
    {
        bro->u.bro.button->actionSet = bro->u.bro.button->nextActionSet;
        bro->u.bro.button->listPos[!bro->u.bro.leads] = bro->u.bro.button->savedPos[1];
        bro->u.bro.button->savedPos[1] = -1;
    }
}

extern const u16 gAttachedSpriteProtoTable[];

/* The areas the hammer and the hand reach, one for enemies and one for other objects: for each direction left, right,
 * back and front, from the bro's position */
extern const s16 gBoxOffsetTable[][32];
#define TOOL_BOX_ENEMIES gBoxOffsetTable[tool * 2]
#define TOOL_BOX_OBJS gBoxOffsetTable[tool * 2 + 1]

extern const u8 gDirFrontSides[];
extern const u8 gDirRearSides[];

/* whether an area overlaps the ground area of an object */
static inline s32 area_hits_obj(struct FieldObj *other, s32 left, s32 right, s32 back, s32 front)
{
    u32 width = other->boxWidth;
    s32 objLeft = other->posX - (width >> 1);
    s32 objFront;

    if (left >= (s32)(objLeft + width) || right <= objLeft)
        return 0;
    objFront = other->posY + other->boxOfsY;
    if (back <= objFront - other->boxDepth || front >= objFront)
        return 0;
    return 1;
}

/* The hammer is not coming down (frames 3 and 4 of its sprite). */
#define HAMMER_IS_UP(bro)                                                             \
    (!((bro)->u.bro.mini && (bro)->sprite->frame > 2 && (bro)->sprite->frame <= 4) && \
     !((bro)->sprite->frame == 3 || (bro)->sprite->frame == 4))

/* From and to which height above the bro his tool reaches in frame `frame` of its sprite */
#define TOOL_REACH(frame)                 \
    if (tool == TOOL_HAMMER)              \
    {                                     \
        if (bro->u.bro.mini)              \
        {                                 \
            switch (frame)                \
            {                             \
            case 3:                       \
                reachTop = PIXELS(24);    \
                reachBottom = PIXELS(1);  \
                break;                    \
            case 4:                       \
                reachTop = PIXELS(16);    \
                reachBottom = 0;          \
                break;                    \
            }                             \
        }                                 \
        else                              \
        {                                 \
            switch (frame)                \
            {                             \
            case 3:                       \
                reachTop = PIXELS(40);    \
                reachBottom = PIXELS(16); \
                break;                    \
            case 4:                       \
                reachTop = PIXELS(16);    \
                reachBottom = 0;          \
                break;                    \
            }                             \
        }                                 \
    }                                     \
    else if (bro->u.bro.mini)             \
    {                                     \
        reachTop = PIXELS(16);            \
        reachBottom = PIXELS(1);          \
    }                                     \
    else                                  \
    {                                     \
        reachTop = PIXELS(32);            \
        reachBottom = PIXELS(1);          \
    }

/* Looks for an object that the bro's hammer or hand reaches, in front of him or, for enemies, a
 * little further. The hammer only hits while its sprite comes down. Returns 1 when it is stopped by the
 * object. */
u8 bro_tool_hits_obj(struct FieldObj *bro, u32 tool, struct FieldObj **list, u32 count)
{
    s32 reachTop;
    s32 reachBottom;
    s32 enemyLeft;
    s32 objLeft;
    s32 enemyRight;
    s32 objRight;
    s32 enemyBack;
    s32 objBack;
    s32 enemyFront;
    s32 objFront;
    s32 remaining;
    s32 broZ;
    u32 stopped;
    u32 dir;

    if (tool != TOOL_HAND && HAMMER_IS_UP(bro))
        return 0;
    TOOL_REACH(bro->sprite->frame)

    enemyLeft = bro->posX + TOOL_BOX_ENEMIES[(dir = bro->dir) * 4];
    enemyRight = bro->posX + TOOL_BOX_ENEMIES[dir * 4 + 1];
    enemyBack = bro->posY + TOOL_BOX_ENEMIES[dir * 4 + 2];
    enemyFront = bro->posY + TOOL_BOX_ENEMIES[dir * 4 + 3];
    objLeft = bro->posX + TOOL_BOX_OBJS[dir * 4];
    objRight = bro->posX + TOOL_BOX_OBJS[dir * 4 + 1];
    objBack = bro->posY + TOOL_BOX_OBJS[dir * 4 + 2];
    objFront = bro->posY + TOOL_BOX_OBJS[dir * 4 + 3];
    broZ = bro->posZ + bro->zOffset;
    reachTop += broZ;
    reachBottom += broZ;

    for (remaining = count; remaining != 0; remaining--, list++)
    {
        struct FieldObj *other = *list;
        s32 part = 0;

        while (1)
        {
            if (other->index != bro->index && other->active && !other->disabled &&
                other->type != FIELD_OBJ_SCREEN && (other->solidToBros || other->touchable))
            {
                if (other->type == FIELD_OBJ_ENEMY
                        ? area_hits_obj(other, enemyLeft, enemyRight, enemyBack, enemyFront)
                        : area_hits_obj(other, objLeft, objRight, objBack, objFront))
                {
                    s32 otherZ = other->posZ + other->zOffset;

                    if (reachBottom < otherZ + other->boxHeight && reachTop > otherZ)
                    {
                        if (bro->stoppedByObjs &
                            (tool == TOOL_HAMMER ? other->savedSolidToBros : other->solidToBros))
                            bro->objSides |= gDirFrontSides[bro->dir];
                        stopped = other->stoppedByBros;
                        if (stopped & bro->solidToObjs)
                            (*list)->objSides |= gDirRearSides[bro->dir];
                        if (bro->interacts)
                        {
                            u32 stops = bro->stoppedByObjs;

                            if ((stops & other->touchable) && bro->u.bro.sides == 0)
                            {
                                bro->u.bro.contactIndex = other->index;
                                bro->u.bro.contactChild = part;
                                bro->u.bro.sides = gDirFrontSides[bro->dir];
                                bro->u.bro.contactTool = tool;
                            }
                        }
                        if (tool == TOOL_HAMMER ? other->savedSolidToBros : other->solidToBros)
                            return 1;
                    }
                }
            }
            /* the second part of an enemy */
            if (other->type != FIELD_OBJ_ENEMY || other->u.enemy.body == NULL || !other->u.enemy.body->active)
                break;
            other = other->u.enemy.body;
            if (++part > 1)
                break;
        }
    }
    return 0;
}

extern const s16 gProbeRows[][8][6];
extern const u8 gShotProbePoints[];

/* Does the bro's hammer or hand hit a wall? The hammer passes some tiles
 * (TILE_KIND_HAMMER_PASSES), by their layers. */
u8 bro_tool_hits_tile(struct FieldObj *bro, u32 tool)
{
    const s16 *offsets;
    s32 reachTop;
    s32 reachBottom;
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    u32 i;
    struct MapTile *tile;

    if (tool != TOOL_HAND && HAMMER_IS_UP(bro))
        return 0;
    offsets = gProbeRows[tool][bro->dir];
    TOOL_REACH(sprite_frame(bro->sprite))
    reachTop += bro->posZ;
    reachBottom += bro->posZ;
    for (i = 0; i <= 8; i++)
    {
        s32 x = bro->posX + offsets[gShotProbePoints[i * 2]];
        s32 y = bro->posY + offsets[gShotProbePoints[i * 2 + 1]];

        tile = TILE_QUERY(bro->map, x, y, &floor, &blockBottom, &blockTop, (u8)1,
                          (u8)(bro->stoppedByTiles != 0));
        if (reachBottom <= floor)
        {
            /* Byte-wide "flip then mask" test of the first layer bit: its 1 shares one hoisted register with
               the byte arguments of map_tile_heights above. */
            if (tool != TOOL_HAMMER || tile->kind != TILE_KIND_HAMMER_PASSES || ((tile->layers ^ 1) & 1))
                return 1;
        }
        else if (blockBottom >= 0 && reachBottom <= blockTop && reachTop > blockBottom &&
                 (!(tile->openTop & (bro->stoppedByTiles & 1)) ||
                  tile->floor + tile->height + tile->top != 0) &&
                 (tool != TOOL_HAMMER || tile->kind != TILE_KIND_HAMMER_PASSES || !(tile->layers & 2)))
            return 1;
    }
    return 0;
}

/* Looks for something above the buried bro. He cannot come out there unless it allows it. */
void bro_scan_objs_above(struct FieldObj *bro, struct FieldObj **list, s32 count)
{
    s32 left = bro->posX - (bro->boxWidth >> 1);
    s32 front = bro->posY + bro->boxOfsY;
    struct FieldObj *found = NULL;
    s32 i;
    s32 overlapRight;
    s32 overlapY;

    for (i = 0; i < count; i++, list++)
    {
        struct FieldObj *other = *list;
        s32 part = 0;

        while (1)
        {
            if (other->active && other->touchable)
            {
                u16 otherWidth = other->boxWidth;
                u16 otherDepth = other->boxDepth;
                u16 width = bro->boxWidth;
                u16 depth = bro->boxDepth;
                s32 overlapLeft = otherWidth;

                overlapLeft = other->posX - (overlapLeft >> 1);
                if (overlapLeft < left)
                {
                    overlapRight = overlapLeft + otherWidth;
                    overlapLeft = left;
                }
                else
                    overlapRight = left + width;
                if (overlapRight - overlapLeft > 0)
                {
                    s32 otherFront = other->posY + other->boxOfsY;

                    if (otherFront > front)
                        overlapY = front - (otherFront - otherDepth);
                    else
                        overlapY = otherFront - (front - depth);
                    if (overlapY > 0)
                    {
                        s32 above = other->posZ + other->zOffset - bro->posZ;

                        if (other->solidToBros ? above <= PIXELS(40) : above <= 0)
                        {
                            bro->u.bro.blockIndex = other->index;
                            found = other;
                            if (other->trigger > TRIGGER_TOUCHING)
                            {
                                bro->u.bro.contactIndex = other->index;
                                bro->u.bro.contactChild = part;
                            }
                            break;
                        }
                    }
                }
            }
            /* the second part of an enemy */
            if (other->type != FIELD_OBJ_ENEMY)
                break;
            other = other->u.enemy.body;
            if (other == NULL || !other->active)
                break;
            if (++part > 1)
                break;
        }
    }
    bro_shift_slots(bro);
    if (found != NULL && !found->allowsActions)
        bro->u.bro.button->blockReasons |= BLOCK_JUMP;
}

/* A frame number wrapped to the length of the sprite's animation */
#define WRAP_FRAME(frame, sprite)         \
    while (frame >= (sprite)->frameCount) \
    frame -= (sprite)->frameCount

/* From the animation of a flying shot to that of its splash */
#define SHOT_SPLASH 5

/* Gives the shot a new sprite after a menu or battle, an empty one while it is not active. The sprite's
 * colours use palette slot 12; the animation goes by the direction. */
void shot_create_sprite(struct WaterShot *shot)
{
    u16 paletteSlots;
    struct Sprite *sprite;
    u32 spriteId;
    u32 anim;
    u32 flipped;
    u8 attr;

    if (!shot->active)
    {
        shot->sprite = sprite_new(0, -1, 1, -1, -1, -1, -1);
        return;
    }
    spriteId = gAttachedSpriteProtoTable[shot->kind - TOOL_SPRAY];
    obj_palettes_load(0, 0x1004, 0, 0, 0, &paletteSlots, 0xc);
    sprite = sprite_new(0, spriteId, 1, -1, -1, -1, -1);
    shot->sprite = sprite;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + shot->dir];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    sprite_enlist(shot->sprite);
    if (shot->startFrame != 0)
    {
        s32 frame = shot->startFrame;

        WRAP_FRAME(frame, shot->sprite);
        sprite_set_anim(shot->sprite, anim, frame, NULL, 0);
    }
    shot->sprite->oam.flip.x = flipped;
}

extern const s16 gAttachedSpriteZOffsetTable[];
extern const u8 gPartShapeRow00[];
extern const u16 gAttachedSpriteSpeedTable[];
extern const s16 gDirectionStepVectors[];
extern const s16 gAttachedSpriteLimitTable[];
extern const s16 gAttachedSpriteOffsetTable[];
extern const u8 gSpriteFlipTable[];

/* Starts a shot of the given kind from the bro src, in the direction the bro faces. */
void shot_start(struct WaterShot *shot, u32 kind, struct FieldObj *bro, s32 frame)
{
    struct Sprite *sprite;
    const u8 *shape;
    u32 spriteId;
    u32 anim;
    u32 flipped;
    u8 attr;
    s32 x;
    s32 y;

    shot->kind = kind;
    kind -= TOOL_SPRAY;
    spriteId = gAttachedSpriteProtoTable[kind];
    sprite_change(shot->sprite, 0, spriteId, 1, -1, -1, -1, -1);
    sprite = shot->sprite;
    shot->dir = bro->dir;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + shot->dir];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    sprite_enlist(shot->sprite);
    if (frame != 0)
    {
        shot->startFrame = frame;
        WRAP_FRAME(frame, shot->sprite);
        sprite_set_anim(shot->sprite, anim, frame, NULL, 0);
    }
    shot->sprite->oam.flip.x = flipped;

    /* it starts at the bro, a little above the ground */
    shot->posX = shot->prevX = x = bro->posX;
    shot->posY = shot->prevY = y = bro->posY;
    shot->posZ = shot->prevZ = bro->posZ;
    shot->zOffset = shot->prevZOffset = bro->zOffset + gAttachedSpriteZOffsetTable[kind];

    shape = &gPartShapeRow00[shot->sprite->spriteId * SIZE_ROW_LENGTH];
    shot->boxWidth = PIXELS(ROW_BOX_WIDTH(shape));
    shot->boxHeight = PIXELS(ROW_BOX_HEIGHT(shape));
    shot->boxDepth = PIXELS(ROW_BOX_DEPTH(shape));
    shot->tileBoxWidth = PIXELS(ROW_TILE_BOX_WIDTH(shape));
    shot->tileBoxHeight = PIXELS(ROW_TILE_BOX_HEIGHT(shape));
    shot->tileBoxDepth = PIXELS(ROW_TILE_BOX_DEPTH(shape));

    shot->speed = gAttachedSpriteSpeedTable[kind];
    shot->speedX = TO_PIXELS((s16)shot->speed * gDirectionStepVectors[shot->dir * 2]);
    shot->speedY = TO_PIXELS((s16)shot->speed * gDirectionStepVectors[shot->dir * 2 + 1]);
    shot->range = PIXELS(gAttachedSpriteLimitTable[kind]);
    shot->posX = x + gAttachedSpriteOffsetTable[kind * 16 + shot->dir * 2];
    shot->posY = y + gAttachedSpriteOffsetTable[kind * 16 + shot->dir * 2 + 1];
    shot->depthLayer = (shot->dir >= DIR8_DOWN_RIGHT && shot->dir <= DIR8_DOWN_LEFT) ? 0xD : 0xE;
    shot->map = bro->map;
    shot->solid = gSpriteFlipTable[kind];
    shot->active = 1;
    shot->travelled = 0;
    shot->objSides = 0;
    shot->tileSides = 0;
    shot->owner = bro;
}

/* WaterShot.objSides as a byte */
#define SHOT_OBJ_SIDES(shot) (((u8 *)(shot))[2] & 0xF)

/* One frame of a shot. Animation n + 5 is the splash of animation n; when it has ended the shot is no longer
 * active. Kind 4 splashes at once, the others fly until they hit something or reach their range. */
void shot_step(struct WaterShot *shot, struct FieldObj **list, u32 count)
{
    s32 frame;

    if (shot->active)
    {
        if (shot->sprite->anim >= SHOT_SPLASH)
        {
            if (shot->sprite->flags.bits.hidden)
                shot->active = 0;
        }
        else if (shot->kind == TOOL_SPIT_ALL)
        {
            sprite_set_anim(shot->sprite, shot->sprite->anim + SHOT_SPLASH, 0, NULL, 0);
            shot_resolve_contacts(shot, list, count);
        }
        else
        {
            shot->posX += shot->speedX;
            shot->posY += shot->speedY;
            shot->travelled += shot->speed;
            if (shot->travelled > shot->range)
                shot_end(shot);
            else
            {
                shot_resolve_contacts(shot, list, count);
                if (shot_stop_at_tiles(shot) != 0 || SHOT_OBJ_SIDES(shot) != 0)
                {
                    sprite_set_anim(shot->sprite, shot->sprite->anim + SHOT_SPLASH, 0, NULL, 0);
                    if (shot->startFrame != 0)
                    {
                        frame = shot->startFrame;
                        WRAP_FRAME(frame, shot->sprite);
                        sprite_set_anim(shot->sprite, shot->sprite->anim, frame, NULL, 0);
                    }
                    shot->sprite->flags.bits.mode = ANIM_VANISH;
                }
                shot_settle_on_tiles(shot);
            }
        }
    }
}

/* Takes the priority of the shot's sprite from the map, as obj_update_priority does. */
void shot_update_priority(struct WaterShot *shot)
{
    s32 x = TO_CELL(shot->posX);
    s32 y = TO_CELL(shot->posY);
    struct MapTile *tile = field_map_tile_at(shot->map, x, y);
    s32 i;
    s32 last;
    s32 lastRow;
    s32 prio;
    s32 tilePrio;

    if (shot->onUpperFloor)
    {
        prio = tile->prioTop;
    }
    else
    {
        prio = tile->prio;
        i = TO_CELL(shot->posX - PIXELS(8));
        last = TO_CELL(shot->posX + PIXELS(7));
        for (; i <= last; i++)
        {
            tile = field_map_tile_at(shot->map, i, y);
            if (tile->top == 0)
            {
                if ((u32)tile->prio > prio)
                {
                    prio = tile->prio;
                    x = i;
                    if (tile->prioFinal)
                        break;
                }
            }
        }
        y = TO_CELL(shot->posY);
        lastRow = TO_CELL(shot->posY - shot->zOffset) - 1;
        do
        {
            y--;
            tile = field_map_tile_at(shot->map, x, y);
            tilePrio = tile->prio;
            if (prio > tilePrio)
                prio = tilePrio;
            if (y <= lastRow)
                break;
        } while (1);
    }
    shot->sprite->priority.bits.prio0 = prio;
}

/* Returns the first zone that contains a shot of kind 4, or NULL. A zone without a height only counts when the
 * shot is on the ground. */
struct RoomZone *shot_find_zone(struct WaterShot *shot, struct RoomZoneTable *table)
{
    s32 pointX;
    s32 pointY;
    s32 pointZ;
    u16 width;
    s32 depth;
    s32 zoneCount;
    s32 i;
    s32 lastY;
    s32 bottom;
    s32 top;
    s32 height;
    s32 eighths;
    struct RoomZone *zone;

    if (shot->active && shot->kind == TOOL_SPIT_ALL)
    {
        pointX = TO_PIXELS(shot->posX);
        pointY = TO_PIXELS(shot->posY);
        pointZ = TO_PIXELS(shot->posZ + shot->zOffset);
        width = TO_PIXELS(shot->tileBoxWidth);
        depth = TO_PIXELS(shot->tileBoxDepth);
        zoneCount = table->count;
        zone = (struct RoomZone *)((u8 *)table - ((table->offset[1] << 8) | table->offset[0]));
        for (i = 0; i < zoneCount; i++, zone++)
        {
            s32 x0 = CELL_PIXELS(zone->cellX);
            s32 x1 = x0 + CELL_PIXELS(zone->width);
            s32 lastX = x1 - 1;
            s32 y0 = CELL_PIXELS(zone->cellY);
            s32 y1 = y0 + CELL_PIXELS(zone->depth);

            lastY = y1 - 1;
            bottom = (zone->z & ZONE_SIZE_MASK) << 3;
            eighths = zone->height & ZONE_SIZE_MASK;
            height = 0xFF << 3;
            if (eighths != 0x7F)
                height = eighths << 3;
            top = bottom + height;
            if (ZONE_TRIGGER(zone) == ZONE_TOUCH)
            {
                x0 -= width >> 1;
                lastX += width >> 1;
                y0 -= 1;
                lastY = y1 + (depth - 2);
            }
            else
            {
                x0 += 4;
                lastX = x1 - 5;
                y0 += 7;
            }
            if (pointX < x0 || pointX > lastX || pointY < y0 || pointY > lastY || pointZ < bottom ||
                pointZ > top)
                continue;
            if (height == 0 && shot->zOffset != 0)
                continue;
            return zone;
        }
    }
    return NULL;
}

/* Stops the shot at the first object it hits; one that puts up a script gets it as the leading bro's touch. */
void shot_resolve_contacts(struct WaterShot *shot, struct FieldObj **list, s32 count)
{
    struct FieldObj *other;
    s32 left;
    s32 front;
    s32 bottom;
    s32 i;
    s32 part;
    s32 otherFront;
    u16 otherWidth;
    u16 otherDepth;
    u16 otherHeight;
    s32 shotDepth;
    u16 shotHeight;
    u16 shotWidth;
    s32 start;
    s32 end;
    s32 otherY;
    s32 overlapY;
    s32 otherPrevX;
    s32 prevX;
    s32 prevMiddle;
    s32 otherPrevMiddle;
    s32 halfDepths;
    u32 dir;
    u8 side;
    u8 otherSide;
    left = shot->posX - (shot->boxWidth >> 1);
    front = shot->posY;
    bottom = shot->posZ + shot->zOffset;
    for (i = 0; i < count; i++, list++)
    {
        other = *list;
        part = 0;
    again:
        if (shot->owner->index != other->index && other->active && !other->disabled)
        {
            otherWidth = other->boxWidth;
            otherDepth = other->boxDepth;
            otherHeight = other->boxHeight;
            shotWidth = shot->boxWidth;
            shotDepth = shot->boxDepth;
            shotHeight = shot->boxHeight;
            start = otherWidth >> 1;
            start = other->posX - start;
            if (start < left)
            {
                end = start + otherWidth;
                start = left;
            }
            else
                end = left + shotWidth;
            if (end - start > 0)
            {
                otherY = other->posY;
                otherFront = otherY;
                if (otherY > front)
                    overlapY = front - (otherY - otherDepth);
                else
                    overlapY = otherY - (front - shotDepth);
                if (overlapY > 0)
                {
                    start = other->posZ + other->zOffset;
                    if (start <= bottom)
                    {
                        end = start + otherHeight;
                        start = bottom;
                    }
                    else
                        end = bottom + shotHeight;
                    if (end - start > 0)
                    {
                        otherPrevX = other->prev.posX;
                        prevMiddle = shot->prevY - (shotDepth / 2);
                        otherPrevMiddle = other->prev.posY - (otherDepth >> 1);
                        prevX = shot->prevX;
                        if ((prevX == otherPrevX) && (prevMiddle == otherPrevMiddle))
                        {
                            dir = shot->dir;
                            if (dir <= DIR8_UP_RIGHT)
                            {
                                side = OBJ_SIDE_UP;
                                otherSide = OBJ_SIDE_DOWN;
                            }
                            else if (dir <= DIR8_RIGHT)
                            {
                                side = OBJ_SIDE_LEFT;
                                otherSide = OBJ_SIDE_RIGHT;
                            }
                            else if (dir <= DIR8_DOWN_LEFT)
                            {
                                side = OBJ_SIDE_DOWN;
                                otherSide = OBJ_SIDE_UP;
                            }
                            else if (dir <= DIR8_LEFT)
                            {
                                side = OBJ_SIDE_RIGHT;
                                otherSide = OBJ_SIDE_LEFT;
                            }
                            else
                            {
                                side = OBJ_SIDE_UP;
                                otherSide = OBJ_SIDE_DOWN;
                            }
                        }
                        else
                        {
                            halfDepths = (shotDepth + otherDepth) >> 1;
                            if ((prevMiddle < (otherPrevMiddle + halfDepths)) &&
                                (prevMiddle > (otherPrevMiddle - halfDepths)))
                            {
                                if (prevX < other->posX)
                                {
                                    side = OBJ_SIDE_RIGHT;
                                    otherSide = OBJ_SIDE_LEFT;
                                    if (other->solidToBros && shot->solid)
                                        shot->posX = other->posX - ((shot->boxWidth + other->boxWidth) >> 1);
                                }
                                else
                                {
                                    side = OBJ_SIDE_LEFT;
                                    otherSide = OBJ_SIDE_RIGHT;
                                    if (other->solidToBros && shot->solid)
                                        shot->posX = other->posX + ((shot->boxWidth + other->boxWidth) >> 1);
                                }
                            }
                            else if (prevMiddle > (otherFront - (shotDepth / 2)))
                            {
                                side = OBJ_SIDE_UP;
                                otherSide = OBJ_SIDE_DOWN;
                                if (other->solidToBros && shot->solid)
                                    shot->posY = otherY + shot->boxDepth;
                            }
                            else
                            {
                                side = OBJ_SIDE_DOWN;
                                otherSide = OBJ_SIDE_UP;
                                if (other->solidToBros && shot->solid)
                                    shot->posY = otherY - other->boxDepth;
                            }
                        }
                        if (other->solidToBros && shot->solid)
                        {
                            shot->objSides |= side;
                            other->objSides |= otherSide;
                        }
                        if ((shot->owner->u.bro.sides == 0) || (!shot->owner->u.bro.contactByShot))
                        {
                            shot->owner->u.bro.contactByShot = 1;
                            shot->owner->u.bro.contactIndex = other->index;
                            shot->owner->u.bro.contactChild = part;
                            shot->owner->u.bro.sides |= side;
                            shot->owner->u.bro.contactTool = shot->kind;
                        }
                    }
                }
            }
        }
        /* the second part of an enemy */
        if (other->type == FIELD_OBJ_ENEMY && other->u.enemy.body != NULL && other->u.enemy.body->active)
        {
            other = other->u.enemy.body;
            if (++part <= 1)
                goto again;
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

#define MAX_HEIGHT 0xFFFFFF

/*
 * Gives a shot that has moved its new ground: the top of the block below it (then it is on the upper floor)
 * or the floor of the cell.
 */
void shot_settle_on_tiles(struct WaterShot *shot)
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 blockZ; /* the top of the block below the shot */
    s32 ceilZ;
    s32 floorZ;
    s32 shotZ;
    s32 height;
    struct MapTile tile;
    u8 onBlock;

    if (shot->posX == shot->prevX && shot->posY == shot->prevY && shot->posZ == shot->prevZ &&
        shot->zOffset == shot->prevZOffset)
        return;
    ceilZ = MAX_HEIGHT;
    blockZ = 0;
    shotZ = shot->posZ + shot->zOffset;
    tile = *TILE_QUERY(shot->map, shot->posX, shot->posY, &floor, &blockBottom, &blockTop, (u8)1, (u8)1);
    if (blockTop >= 0)
    {
        u32 shape = tile.blockShape;

        if (shape == TILE_RISES_BACK)
            shape = 0; /* not used */
    }
    floorZ = floor;
    if (blockZ < blockTop)
        blockZ = blockTop;
    TILE_QUERY(shot->map, shot->posX + ((shot->tileBoxWidth >> 1) - ONE_PIXEL),
               shot->posY - (shot->tileBoxDepth - ONE_PIXEL), &floor, &blockBottom, &blockTop, (u8)0, (u8)1);
    if (blockBottom >= 0 && ceilZ > blockBottom)
        ceilZ = blockBottom;
    if (ceilZ == MAX_HEIGHT)
        ceilZ = 0;
    height = shotZ;
    onBlock = FALSE;
    if (blockZ > 0)
    {
        if (floorZ >= blockZ)
        {
            if (floorZ > height)
                onBlock = TRUE;
        }
        else if (blockZ <= height)
        {
            onBlock = TRUE;
        }
    }
    if (onBlock)
    {
        shot->zOffset = height - blockZ;
        if (shot->zOffset < 0)
            shot->zOffset = 0;
        shot->posZ = blockZ;
        shot->onUpperFloor = 1;
    }
    else
    {
        shot->zOffset = height - floorZ;
        if (shot->zOffset < 0)
            shot->zOffset = 0;
        shot->posZ = floorZ;
        if (floorZ + shot->zOffset < 0)
        {
            shot->zOffset = 0;
            shot->posZ = 0;
        }
        shot->onUpperFloor = 0;
    }
}

/* The map cell at (x, y) and its heights: the floor, the upper floor and the ceiling, -1 for the last two if
 * there is no block in it. */
struct MapTile *cell_offsets(struct WaterShot *shot, s32 x, s32 y, s32 *floor, s32 *blockBottom,
                             s32 *blockTop)
{
    struct MapTile *tile = field_map_tile_at(shot->map, (s16)x, (s16)y);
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
