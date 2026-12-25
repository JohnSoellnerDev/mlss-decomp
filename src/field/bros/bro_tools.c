/* What a bro's hammer and hand hit. */

#include "global.h"
#include "field/bros/bro_tools.h"
#include "field/room_sprites.h"
#include "struct/bro_button.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/sprite.h"

struct MapTile;

struct FieldMap;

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

/* The areas the hammer and the hand reach, one for enemies and one for other objects: for each direction
 * left, right, back and front, from the bro's position */
extern const s16 gBoxOffsetTable[][32];

#define TOOL_BOX_ENEMIES gBoxOffsetTable[tool * 2]
#define TOOL_BOX_OBJS    gBoxOffsetTable[tool * 2 + 1]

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
                                          \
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
                                          \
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
bool bro_tool_hits_obj(struct FieldObj *bro, u32 tool, struct FieldObj **list, u32 count)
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
        return false;

    TOOL_REACH(bro->sprite->frame)

    enemyLeft = bro->posX + TOOL_BOX_ENEMIES[(dir = bro->dir) * 4];
    enemyRight = bro->posX + TOOL_BOX_ENEMIES[dir * 4 + 1];
    enemyBack = bro->posY + TOOL_BOX_ENEMIES[dir * 4 + 2];
    enemyFront = bro->posY + TOOL_BOX_ENEMIES[dir * 4 + 3];

    objLeft = bro->posX + TOOL_BOX_OBJS[dir * 4];
    objRight = bro->posX + TOOL_BOX_OBJS[dir * 4 + 1];
    objBack = bro->posY + TOOL_BOX_OBJS[dir * 4 + 2];
    objFront = bro->posY + TOOL_BOX_OBJS[dir * 4 + 3];

    broZ = OBJ_Z(bro);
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
                    s32 otherZ = OBJ_Z(other);

                    if (reachBottom < otherZ + other->boxHeight && reachTop > otherZ)
                    {
                        if (bro->stoppedByObjs &
                            (tool == TOOL_HAMMER ? other->savedSolidToBros : other->solidToBros))
                        {
                            bro->objSides |= gDirFrontSides[bro->dir];
                        }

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
                            return true;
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

    return false;
}

extern const s16 gProbeRows[][8][6];
extern const u8 gShotProbePoints[];

/* Does the bro's hammer or hand hit a wall? The hammer passes some tiles (TILE_KIND_HAMMER_PASSES), by their
 * layers. */
bool bro_tool_hits_tile(struct FieldObj *bro, u32 tool)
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
        return false;

    offsets = gProbeRows[tool][bro->dir];
    TOOL_REACH(sprite_frame(bro->sprite))

    reachTop += bro->posZ;
    reachBottom += bro->posZ;
    for (i = 0; i <= 8; i++)
    {
        s32 x = bro->posX + offsets[gShotProbePoints[i * 2]];
        s32 y = bro->posY + offsets[gShotProbePoints[i * 2 + 1]];

        tile = TILE_QUERY(bro->map, x, y, &floor, &blockBottom, &blockTop, true,
                          (bool)(bro->stoppedByTiles != 0));

        if (reachBottom <= floor)
        {
            /* Byte-wide "flip then mask" test of the first layer bit: its 1 shares one hoisted register with
               the byte arguments of map_tile_heights above. */
            if (tool != TOOL_HAMMER || tile->kind != TILE_KIND_HAMMER_PASSES || ((tile->layers ^ 1) & 1))
                return true;
        }
        else if (blockBottom >= 0 && reachBottom <= blockTop && reachTop > blockBottom &&
                 (!(tile->openTop & (bro->stoppedByTiles & 1)) ||
                  tile->floor + tile->height + tile->top != 0) &&
                 (tool != TOOL_HAMMER || tile->kind != TILE_KIND_HAMMER_PASSES || !(tile->layers & 2)))
        {
            return true;
        }
    }

    return false;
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
                {
                    overlapRight = left + width;
                }

                if (overlapRight - overlapLeft > 0)
                {
                    s32 otherFront = other->posY + other->boxOfsY;

                    if (otherFront > front)
                        overlapY = front - (otherFront - otherDepth);
                    else
                        overlapY = otherFront - (front - depth);

                    if (overlapY > 0)
                    {
                        s32 above = OBJ_Z(other) - bro->posZ;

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
