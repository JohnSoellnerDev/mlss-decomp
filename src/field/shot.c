/* The shots on the map (fireballs, sparks, water): their start, flight and end. */

#include "global.h"
#include "field/field_map_load.h"
#include "field/obj.h"
#include "field/room_sprites.h"
#include "field/shot.h"
#include "field/tile_stop.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/water_shot.h"

struct MapTile;

struct FieldMap;

/* gFrameAttrTable row for eight directions with mirrored ones sharing frames
   (see obj_set_dir_anim): frame in bits 0-6, drawn flipped in bit 7. */
#define FRAME_ATTR_8DIR_MIRRORED 0x20

extern const u16 gAttachedSpriteProtoTable[];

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
    obj_palettes_load(0, PALETTES_WATER, 0, 0, 0, &paletteSlots, 12);
    sprite = sprite_new(0, spriteId, 1, -1, -1, -1, -1);
    shot->sprite = sprite;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + shot->dir];
    anim = FRAME_ANIM(attr);
    flipped = FRAME_FLIPPED(attr);
    sprite_set_anim(sprite, anim, -1, NULL, 0);

    sprite_enlist(shot->sprite);
    if (shot->startFrame != 0)
    {
        s32 frame = shot->startFrame;

        WRAP_FRAME(frame, shot->sprite);
        sprite_set_anim(shot->sprite, anim, frame, NULL, 0);
    }

    shot->sprite->oam.flipX = flipped;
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
    anim = FRAME_ANIM(attr);
    flipped = FRAME_FLIPPED(attr);
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    sprite_enlist(shot->sprite);

    if (frame != 0)
    {
        shot->startFrame = frame;
        WRAP_FRAME(frame, shot->sprite);
        sprite_set_anim(shot->sprite, anim, frame, NULL, 0);
    }

    shot->sprite->oam.flipX = flipped;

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
    shot->depthLayer = (shot->dir >= DIR8_DOWN_RIGHT && shot->dir <= DIR8_DOWN_LEFT) ? 13 : 14;

    shot->map = bro->map;
    shot->solid = gSpriteFlipTable[kind];
    shot->active = 1;
    shot->travelled = 0;
    shot->objSides = 0;
    shot->tileSides = 0;
    shot->owner = bro;
}

/* One frame of a shot. Animation n + 5 is the splash of animation n; when it has ended the shot is no longer
 * active. Kind 4 splashes at once, the others fly until they hit something or reach their range. */
void shot_step(struct WaterShot *shot, struct FieldObj **list, u32 count)
{
    s32 frame;

    if (shot->active)
    {
        if (shot->sprite->anim >= SHOT_SPLASH)
        {
            if (shot->sprite->flags.hidden)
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
            {
                shot_end(shot);
            }
            else
            {
                shot_resolve_contacts(shot, list, count);
                if (shot_stop_at_tiles(shot) != 0 || shot->objSides != 0u)
                {
                    sprite_set_anim(shot->sprite, shot->sprite->anim + SHOT_SPLASH, 0, NULL, 0);
                    if (shot->startFrame != 0)
                    {
                        frame = shot->startFrame;
                        WRAP_FRAME(frame, shot->sprite);
                        sprite_set_anim(shot->sprite, shot->sprite->anim, frame, NULL, 0);
                    }

                    shot->sprite->flags.mode = ANIM_VANISH;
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

    shot->sprite->priority.prio0 = prio;
}

/* Returns the first zone that contains a shot of kind TOOL_SPIT_ALL, or NULL. A zone without a height only
 * counts when the shot is on the ground. */
struct RoomZone *shot_find_zone(struct WaterShot *shot, struct RoomZoneTable *table)
{
    s32 pointX;
    s32 pointY;
    s32 pointZ;
    u16 width;
    s32 depth;
    s32 zoneCount;
    s32 i;
    s32 front;
    s32 bottom;
    s32 top;
    s32 height;
    s32 eighths;
    struct RoomZone *zone;

    if (shot->active && shot->kind == TOOL_SPIT_ALL)
    {
        pointX = TO_PIXELS(shot->posX);
        pointY = TO_PIXELS(shot->posY);
        pointZ = TO_PIXELS(OBJ_Z(shot));
        width = TO_PIXELS(shot->tileBoxWidth);

        depth = TO_PIXELS(shot->tileBoxDepth);
        zoneCount = table->count;
        zone = FIRST_ZONE(table);
        for (i = 0; i < zoneCount; i++, zone++)
        {
            s32 left = CELL_PIXELS(zone->cellX);
            s32 rightEnd = left + CELL_PIXELS(zone->width);
            s32 right = rightEnd - 1;
            s32 back = CELL_PIXELS(zone->cellY);
            s32 frontEnd = back + CELL_PIXELS(zone->depth);

            front = frontEnd - 1;
            bottom = (zone->z & ZONE_SIZE_MASK) << 3;
            eighths = zone->height & ZONE_SIZE_MASK;
            height = 255 << 3;

            if (eighths != ZONE_ENDLESS)
                height = eighths << 3;
            top = bottom + height;

            if (ZONE_TRIGGER(zone) == ZONE_TOUCH)
            {
                left -= width >> 1;
                right += width >> 1;
                back -= 1;
                front = frontEnd + (depth - 2);
            }
            else
            {
                left += 4;
                right = rightEnd - 5;
                back += 7;
            }

            if (pointX < left || pointX > right || pointY < back || pointY > front || pointZ < bottom ||
                pointZ > top)
            {
                continue;
            }

            if (height == 0 && shot->zOffset != 0)
                continue;
            return zone;
        }
    }

    return NULL;
}

/* Stops the shot at the first object it hits; one that puts up a script gets it as the leading bro's
 * touch. */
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
    bottom = OBJ_Z(shot);
    for (i = 0; i < count; i++, list++)
    {
        other = *list;
        for (part = 0; part <= 1; part++)
        {
            if (shot->owner->index != other->index && other->active && !other->disabled)
            {
                otherWidth = other->boxWidth;

                otherDepth = other->boxDepth;
                otherHeight = other->boxHeight;
                shotWidth = shot->boxWidth;
                shotDepth = shot->boxDepth;
                shotHeight = shot->boxHeight;

                start = otherWidth / 2;
                start = other->posX - start;
                if (start < left)
                {
                    end = start + otherWidth;
                    start = left;
                }
                else
                {
                    end = left + shotWidth;
                }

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
                        start = OBJ_Z(other);
                        if (start <= bottom)
                        {
                            end = start + otherHeight;
                            start = bottom;
                        }
                        else
                        {
                            end = bottom + shotHeight;
                        }

                        if (end - start > 0)
                        {
                            otherPrevX = other->prev.posX;
                            prevMiddle = shot->prevY - (shotDepth / 2);
                            otherPrevMiddle = other->prev.posY - (otherDepth / 2);
                            prevX = shot->prevX;
                            if (prevX == otherPrevX && prevMiddle == otherPrevMiddle)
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
                                halfDepths = (shotDepth + otherDepth) / 2;
                                if (prevMiddle < otherPrevMiddle + halfDepths &&
                                    prevMiddle > otherPrevMiddle - halfDepths)
                                {
                                    if (prevX < other->posX)
                                    {
                                        side = OBJ_SIDE_RIGHT;
                                        otherSide = OBJ_SIDE_LEFT;

                                        if (other->solidToBros && shot->solid)
                                        {
                                            shot->posX =
                                                other->posX - ((shot->boxWidth + other->boxWidth) / 2);
                                        }
                                    }
                                    else
                                    {
                                        side = OBJ_SIDE_LEFT;
                                        otherSide = OBJ_SIDE_RIGHT;

                                        if (other->solidToBros && shot->solid)
                                        {
                                            shot->posX =
                                                other->posX + ((shot->boxWidth + other->boxWidth) / 2);
                                        }
                                    }
                                }
                                else if (prevMiddle > otherFront - (shotDepth / 2))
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

                            if (shot->owner->u.bro.sides == 0 || !shot->owner->u.bro.contactByShot)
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

            if (other->type != FIELD_OBJ_ENEMY || other->u.enemy.body == NULL || !other->u.enemy.body->active)
                break;
            other = other->u.enemy.body;
        }
    }
}

/* The steps for each of the eight directions of the flight */
extern const s8 gWallSnapCommandTable[];

#define NOTE_STOP(side) obj->tileSides |= side
#define SLIDE_POS(pos)  ((pos) & ~0xFF)

#define SHOT_TILE_HEIGHTS(col, row) shot_tile_heights(obj, col, row, &floor, &blockBottom, &blockTop)

/* The floor of the cell is higher than the shot was and is. */
#define SHOT_FLOOR_STOPS (floor > obj->prevZ && floor > bottom)

#define SHOT_PREV_TOP (obj->prevZ + obj->prevZOffset + obj->tileBoxHeight)

/* The shot is or was below or above the block of the cell. */
#define SHOT_CLEARS_BLOCK                                                                           \
    (blockBottom < 0 || blockBottom >= top || blockTop <= bottom || blockBottom >= SHOT_PREV_TOP || \
     blockTop <= obj->prevZ)

#define TILE_STOPS_SHOTS(tile) \
    ((tile)->kind != TILE_KIND_SHOTS_PASS && (tile)->kind != TILE_KIND_LEDGE_SHOTS_PASS)

/* Stops the shot at the walls it has flown into since the last frame, or lets it slide along slanted corners,
 * and notes the sides in tileSides, which it returns. It works like obj_stop_at_tiles. */
u8 shot_stop_at_tiles(struct WaterShot *obj)
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 prevLeft;
    s32 prevRight;
    s32 prevBack;
    s32 prevFront;
    s32 prevTop;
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

    prevLeft = obj->prevX - obj->tileBoxWidth / 2;
    prevRight = prevLeft + obj->tileBoxWidth;
    prevBack = obj->prevY - (obj->tileBoxDepth - ONE_PIXEL);
    prevFront = obj->prevY + ONE_PIXEL;
    prevTop = obj->prevZ + obj->prevZOffset + obj->tileBoxHeight;
    left = obj->posX - obj->tileBoxWidth / 2;
    right = left + obj->tileBoxWidth;
    back = obj->posY - (obj->tileBoxDepth - ONE_PIXEL);
    front = back + obj->tileBoxDepth;

    bottom = OBJ_Z(obj);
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
                s32 i = TO_CELL(prevLeft);
                s32 row = TO_CELL(prevBack) - pass;
                s32 last = TO_CELL(prevRight - ONE_PIXEL);

                for (; i <= last; i++)
                {
                    s32 blockLeft;
                    s32 blockRight;
                    s32 blockFront;
                    s32 solid;
                    struct MapTile *tile = SHOT_TILE_HEIGHTS(i, row);

                    if (pass && SHOT_FLOOR_STOPS && CELLS(row + 1) > back)
                    {
                        STOP_BACK_AT(CELLS(row + 1));
                        break;
                    }

                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) < BLOCK_BACK_HALF)
                        continue;
                    if (SHOT_CLEARS_BLOCK)
                        continue;

                    blockLeft = CELLS(i);
                    blockRight = CELLS(i + 1);
                    blockFront = CELLS(row + 1);

                    if (tile->blockShape == BLOCK_BACK_LEFT && i == TO_CELL(prevLeft))
                    {
                        SLIDE_BACK_AT_LEFT();
                    }
                    else if (tile->blockShape == BLOCK_BACK_RIGHT && i == last)
                    {
                        SLIDE_BACK_AT_RIGHT();
                    }
                    else if (TILE_STOPS_SHOTS(tile))
                    {
                        solid = pass;

                        switch (MAP_TILE_BLOCK_SHAPE(tile))
                        {
                        case BLOCK_BACK_HALF:
                            blockFront -= ONE_CELL / 2;
                            break;
                        case BLOCK_RIGHT_HALF:
                            blockLeft += ONE_CELL / 2;
                            break;
                        case BLOCK_LEFT_HALF:
                            blockRight -= ONE_CELL / 2;
                            solid = true;
                            /* fallthrough */
                        case BLOCK_FRONT_HALF:
                        default:
                            if (!solid)
                                continue;
                        }

                        if (CROSSES_X(blockLeft, blockRight) && blockFront <= prevBack && blockFront > back)
                        {
                            STOP_BACK_AT(blockFront);
                        }
                    }
                }
                break;
            }

            case STEP_FRONT:
            {
                s32 i = TO_CELL(prevLeft);
                s32 row = TO_CELL(prevFront - ONE_PIXEL) + pass;
                s32 last = TO_CELL(prevRight - ONE_PIXEL);

                for (; i <= last; i++)
                {
                    s32 blockLeft;
                    s32 blockRight;
                    s32 blockBack;
                    s32 solid;
                    struct MapTile *tile = SHOT_TILE_HEIGHTS(i, row);

                    if (pass && SHOT_FLOOR_STOPS && CELLS(row) < front)
                    {
                        STOP_FRONT_AT(CELLS(row));
                        break;
                    }

                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) < BLOCK_BACK_HALF)
                        continue;
                    if (SHOT_CLEARS_BLOCK)
                        continue;

                    blockLeft = CELLS(i);
                    blockRight = CELLS(i + 1);
                    blockBack = CELLS(row);

                    if (tile->blockShape == BLOCK_FRONT_LEFT && i == TO_CELL(prevLeft))
                    {
                        SLIDE_FRONT_AT_LEFT();
                    }
                    else if (tile->blockShape == BLOCK_FRONT_RIGHT && i == last)
                    {
                        SLIDE_FRONT_AT_RIGHT();
                    }
                    else if (TILE_STOPS_SHOTS(tile))
                    {
                        solid = pass;

                        switch (MAP_TILE_BLOCK_SHAPE(tile))
                        {
                        case BLOCK_FRONT_HALF:
                            blockBack += ONE_CELL / 2;
                            break;
                        case BLOCK_RIGHT_HALF:
                            blockLeft += ONE_CELL / 2;
                            break;
                        case BLOCK_LEFT_HALF:
                            blockRight -= ONE_CELL / 2;
                            solid = true;
                            /* fallthrough */
                        case BLOCK_BACK_HALF:
                        default:
                            if (!solid)
                                continue;
                        }

                        if (CROSSES_X(blockLeft, blockRight) && blockBack >= prevFront && blockBack < front)
                        {
                            STOP_FRONT_AT(blockBack);
                        }
                    }
                }
                break;
            }

            case STEP_LEFT:
            {
                s32 col = TO_CELL(prevLeft) - pass;
                s32 i = TO_CELL(prevBack);
                s32 last = TO_CELL(prevFront - ONE_PIXEL);

                for (; i <= last; i++)
                {
                    s32 blockBack;
                    s32 blockFront;
                    s32 blockRight;
                    s32 solid;
                    struct MapTile *tile = SHOT_TILE_HEIGHTS(col, i);

                    if (pass && SHOT_FLOOR_STOPS && CELLS(col + 1) > left)
                    {
                        STOP_LEFT_AT(CELLS(col + 1));
                        break;
                    }

                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) < BLOCK_BACK_HALF)
                        continue;
                    if (SHOT_CLEARS_BLOCK)
                        continue;

                    blockBack = CELLS(i);
                    blockFront = CELLS(i + 1);
                    blockRight = CELLS(col + 1);

                    if (tile->blockShape == BLOCK_BACK_LEFT && i == TO_CELL(prevBack))
                    {
                        SLIDE_LEFT_AT_BACK();
                    }
                    else if (tile->blockShape == BLOCK_FRONT_LEFT && i == last)
                    {
                        SLIDE_LEFT_AT_FRONT();
                    }
                    else if (TILE_STOPS_SHOTS(tile))
                    {
                        solid = pass;

                        switch (MAP_TILE_BLOCK_SHAPE(tile))
                        {
                        case BLOCK_BACK_HALF:
                            blockFront -= ONE_CELL / 2;
                            break;
                        case BLOCK_FRONT_HALF:
                            blockBack += ONE_CELL / 2;
                            break;
                        case BLOCK_LEFT_HALF:
                            blockRight -= ONE_CELL / 2;
                            solid = true;
                            /* fallthrough */
                        case BLOCK_RIGHT_HALF:
                        default:
                            if (!solid)
                                continue;
                        }

                        if (CROSSES_Y(blockBack, blockFront) && blockRight <= prevLeft && blockRight > left)
                        {
                            STOP_LEFT_AT(blockRight);
                        }
                    }
                }
                break;
            }

            case STEP_RIGHT:
            {
                s32 col = TO_CELL(prevRight - ONE_PIXEL) + pass;
                s32 i = TO_CELL(prevBack);
                s32 last = TO_CELL(prevFront - ONE_PIXEL);

                for (; i <= last; i++)
                {
                    s32 blockBack;
                    s32 blockFront;
                    s32 blockLeft;
                    s32 solid;
                    struct MapTile *tile = SHOT_TILE_HEIGHTS(col, i);

                    if (pass && SHOT_FLOOR_STOPS && CELLS(col) < right)
                    {
                        STOP_RIGHT_AT(CELLS(col));
                        break;
                    }

                    if (!pass && MAP_TILE_BLOCK_SHAPE(tile) < BLOCK_BACK_HALF)
                        continue;
                    if (SHOT_CLEARS_BLOCK)
                        continue;

                    blockBack = CELLS(i);
                    blockFront = CELLS(i + 1);
                    blockLeft = CELLS(col);

                    if (tile->blockShape == BLOCK_BACK_RIGHT && i == TO_CELL(prevBack))
                    {
                        SLIDE_RIGHT_AT_BACK();
                    }
                    else if (tile->blockShape == BLOCK_FRONT_RIGHT && i == last)
                    {
                        SLIDE_RIGHT_AT_FRONT();
                    }
                    else if (TILE_STOPS_SHOTS(tile))
                    {
                        solid = pass;

                        switch (MAP_TILE_BLOCK_SHAPE(tile))
                        {
                        case BLOCK_BACK_HALF:
                            blockFront -= ONE_CELL / 2;
                            break;
                        case BLOCK_FRONT_HALF:
                            blockBack += ONE_CELL / 2;
                            break;
                        case BLOCK_RIGHT_HALF:
                            blockLeft += ONE_CELL / 2;
                            solid = true;
                            /* fallthrough */
                        default:
                            if (!solid)
                                continue;
                        }

                        if (CROSSES_Y(blockBack, blockFront) && blockLeft >= prevRight && blockLeft < right)
                        {
                            STOP_RIGHT_AT(blockLeft);
                        }
                    }
                }
                break;
            }

            case STEP_BACK_LEFT:
            {
                s32 prevCol = TO_CELL(prevLeft);
                s32 col = prevCol - 1;
                s32 prevRow = TO_CELL(prevBack);
                s32 row = prevRow - 1;

                if (CELLS(prevCol) > left && CELLS(prevRow) > back)
                {
                    SHOT_TILE_HEIGHTS(col, row);

                    if (SHOT_FLOOR_STOPS)
                    {
                        STOP_BACK_AT(CELLS(prevRow));
                    }
                    else if (blockBottom >= 0 && blockBottom < SHOT_PREV_TOP && blockTop > obj->prevZ &&
                             blockBottom < top && blockTop > bottom && CELLS(row + 1) > back)
                    {
                        STOP_BACK_AT(CELLS(row + 1));
                    }
                }
                break;
            }

            case STEP_BACK_RIGHT:
            {
                s32 col = TO_CELL(prevRight - ONE_PIXEL) + 1;
                s32 prevRow = TO_CELL(prevBack);
                s32 row = prevRow - 1;

                if (CELLS(col) < right && CELLS(prevRow) > back)
                {
                    SHOT_TILE_HEIGHTS(col, row);

                    if (SHOT_FLOOR_STOPS)
                    {
                        STOP_BACK_AT(CELLS(prevRow));
                    }
                    else if (blockBottom >= 0 && blockBottom < SHOT_PREV_TOP && blockTop > obj->prevZ &&
                             blockBottom < top && blockTop > bottom && CELLS(row + 1) > back)
                    {
                        STOP_BACK_AT(CELLS(row + 1));
                    }
                }
                break;
            }

            case STEP_FRONT_LEFT:
            {
                s32 prevCol = TO_CELL(prevLeft);
                s32 col = prevCol - 1;
                s32 row = TO_CELL(prevFront - ONE_PIXEL) + 1;

                if (CELLS(prevCol) > left && CELLS(row) < front)
                {
                    SHOT_TILE_HEIGHTS(col, row);

                    if (SHOT_FLOOR_STOPS)
                    {
                        STOP_FRONT_AT(CELLS(row));
                    }
                    else if (blockBottom >= 0 && blockBottom < SHOT_PREV_TOP && blockTop > obj->prevZ &&
                             blockBottom < top && blockTop > bottom && CELLS(row) < front)
                    {
                        STOP_FRONT_AT(CELLS(row));
                    }
                }
                break;
            }

            case STEP_FRONT_RIGHT:
            {
                s32 col = TO_CELL(prevRight - ONE_PIXEL) + 1;
                s32 row = TO_CELL(prevFront - ONE_PIXEL) + 1;

                if (CELLS(col) < right && CELLS(row) < front)
                {
                    SHOT_TILE_HEIGHTS(col, row);

                    if (SHOT_FLOOR_STOPS)
                    {
                        STOP_FRONT_AT(CELLS(row));
                    }
                    else if (blockBottom >= 0 && blockBottom < SHOT_PREV_TOP && blockTop > obj->prevZ &&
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
    {
        return;
    }

    ceilZ = MAX_HEIGHT;
    blockZ = 0;
    shotZ = OBJ_Z(shot);
    tile = *TILE_QUERY(shot->map, shot->posX, shot->posY, &floor, &blockBottom, &blockTop, true, true);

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
               shot->posY - (shot->tileBoxDepth - ONE_PIXEL), &floor, &blockBottom, &blockTop, false, true);
    if (blockBottom >= 0 && ceilZ > blockBottom)
        ceilZ = blockBottom;
    if (ceilZ == MAX_HEIGHT)
        ceilZ = 0;

    height = shotZ;
    onBlock = false;

    if (blockZ > 0)
    {
        if (floorZ >= blockZ)
        {
            if (floorZ > height)
                onBlock = true;
        }
        else if (blockZ <= height)
        {
            onBlock = true;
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
struct MapTile *shot_tile_heights(struct WaterShot *shot, s32 x, s32 y, s32 *floor, s32 *blockBottom,
                                  s32 *blockTop)
{
    struct MapTile *tile = field_map_tile_at(shot->map, (s16)x, (s16)y);
    s32 z = TILE_HEIGHT(tile, floor);

    *floor = z;

    if (tile->top != 0)
    {
        s32 blockZ = z + TILE_HEIGHT(tile, height);

        *blockBottom = blockZ;
        *blockTop = blockZ + TILE_HEIGHT(tile, top);
    }
    else
    {
        *blockTop = NO_HEIGHT;
        *blockBottom = NO_HEIGHT;
    }

    return tile;
}

/* Places the shot's sprite on the screen. */
void shot_place_sprite(struct WaterShot *shot, s16 camX, s16 camY)
{
    shot->sprite->x = TO_PIXELS(shot->posX) - camX;
    shot->sprite->y = TO_PIXELS(shot->posY - shot->posZ - shot->zOffset) - camY;
    shot->sprite->depth = DEPTH_ON_MAP(shot->depthLayer, shot->posY);
}

/* Ends the shot and takes its sprite off the list. */
void shot_end(struct WaterShot *shot)
{
    sprite_delist(shot->sprite);
    shot->active = 0;
}

/* Keeps this frame's position for the next one. */
void shot_store_previous(struct WaterShot *shot)
{
    shot->prevX = shot->posX;
    shot->prevY = shot->posY;
    shot->prevZ = shot->posZ;
    shot->prevZOffset = shot->zOffset;
}

/* Constructor of shot number `slot`. */
struct WaterShot *shot_init(struct WaterShot *shot, u32 slot)
{
    shot->slot = slot;
    return shot;
}
