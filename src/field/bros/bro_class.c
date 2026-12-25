/* Where a bro differs from the base class of the map objects. */

#include "global.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_walls.h"
#include "field/bros/bros.h"
#include "field/obj.h"
#include "field/obj_state.h"
#include "struct/bro_action.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"

extern const u8 gFacingTable[]; /* FieldObjBro.slowdown by direction and FieldObj.slopeDir */

/* The number of the link the object stands on (TILE_SECRET), -1 if none. */
s32 obj_link_on_floor(struct FieldObj *obj)
{
    if (obj->tile->floorSlope == TILE_SECRET || obj->tile->blockShape == TILE_SECRET)
        return obj->tile->layers;
    return -1;
}

/* Puts the bro on the floor, then works out his height in the draw order: on top of what he stands on, until
 * he is above it. */
void bro_settle_on_floor(struct FieldObj *bro, struct FieldObj **entries, u32 cellStep, u32 force)
{
    struct FieldObj *below;
    s32 depth;

    bro_settle_on_tiles(bro, cellStep, force);
    below = NULL;

    if (bro->linkIndex != -1)
    {
        below = entries[bro->linkIndex];
        if (bro->posZ >= OBJ_Z(below) + below->boxHeight)
        {
            bro->prev.standingOn = -1;
            bro->standingOn = -1;
            bro->linkIndex = -1;
            below = NULL;
        }
    }

    depth = bro->posZ;
    if (below != NULL)
        depth += below->zOffset + below->boxHeight;
    bro->depth = depth;
}

/* obj_stop_at_tiles for a bro, who can stand on the corners of tiles during a technique. */
u8 bro_stop_at_tiles(struct FieldObj *bro)
{
    u8 stoppedSides = 0;

    if (bro->active && bro->stoppedByTiles && bro->u.bro.onTileCorners == 0u)
    {
        bro->u.bro.slideX = bro->posX;
        bro->u.bro.slideY = bro->posY;
        stoppedSides = obj_stop_at_tiles(bro);
    }

    return stoppedSides;
}

/* How much the stairs slow the bro down, by his direction. */
void bro_update_slowdown(struct FieldObj *bro)
{
    if (bro->jumpFrame == -1 && bro->moveMode == 0)
    {
        u32 slowdown = gFacingTable[(bro->heading >> 5) * 4 + bro->slopeDir];

        bro->u.bro.slowdown = slowdown;
    }
}

/* Ends talking or looking: the bro's button gets back the actions and the choice it had before. */
void bro_restore_action_set(struct FieldObj *bro)
{
    if (bro->u.bro.button->savedPos[1] != -1)
    {
        bro->u.bro.button->actionSet = bro->u.bro.button->nextActionSet;
        bro->u.bro.button->listPos[!bro->u.bro.leads] = bro->u.bro.button->savedPos[1];
        bro->u.bro.button->savedPos[1] = -1;
    }
}

/* Puts the hammer away. */
void bro_end_hammer(struct FieldObj *bro)
{
    u32 spriteId;

    bro->state = OBJ_STATE_TURN_WALK;

    if (bro->index == 0)
    {
        if (bro->u.bro.mini)
            spriteId = BRO_SPRITE_MINI_MARIO;
        else
            spriteId = BRO_SPRITE_MARIO;
    }
    else
    {
        spriteId = BRO_SPRITE_LUIGI;
    }

    bro_set_sprite(bro, spriteId);
    bro->action = ACTION_STAND;
    bro->shadowOnGround = 0;
}

/* The bro bends over (bro_end_exhausted). */
void bro_start_exhausted(struct FieldObj *bro)
{
    u32 spriteId;

    bro->state = OBJ_STATE_TURN_PLAY;

    if (bro->index == 0)
        spriteId = BRO_SPRITE_MARIO_EXHAUSTED;
    else
        spriteId = BRO_SPRITE_LUIGI_EXHAUSTED;

    bro_set_sprite(bro, spriteId);
    bro->u.bro.exhausted = 1;
}

/* obj_set_table_sprite for a bro, who puts away the tool he is using. */
void bro_set_table_sprite(struct FieldObj *bro, u8 tableIndex)
{
    u32 state = bro->state;
    u32 dir = bro->dir;

    BRO_END_TOOL(bro);
    bro->state = state;
    bro->dir = dir;
    obj_set_table_sprite(bro, tableIndex);
}

/* The same for obj_override_table_sprite. */
void bro_override_table_sprite(struct FieldObj *bro, u8 tableIndex)
{
    u32 state = bro->state;
    u32 dir = bro->dir;

    BRO_END_TOOL(bro);
    bro->state = state;
    bro->dir = dir;
    obj_override_table_sprite(bro, tableIndex);
}

/* Moves the bro by his speed, and up or down if he jumps. */
void bro_step_motion(struct FieldObj *bro, struct FieldObj **entries)
{
    if (bro->active != 0)
    {
        if (bro->moveMode == 0)
        {
            bro->posX += bro->speedX;
            bro->posY += bro->speedY;
        }

        if (!bro->jumpRuns)
            obj_step_jump(bro);
    }
}
