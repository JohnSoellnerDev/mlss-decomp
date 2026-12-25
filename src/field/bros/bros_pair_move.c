/* The update of the bros while they do something together: which step runs, how it is broken off, and their
 * buttons. */

#include "global.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_walls.h"
#include "field/bros/bros.h"
#include "field/bros/bros_barrel.h"
#include "field/bros/bros_burn.h"
#include "field/bros/bros_bury.h"
#include "field/bros/bros_dash.h"
#include "field/bros/bros_high_jump.h"
#include "field/bros/bros_mini.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_spin_jump.h"
#include "field/bros/bros_squash.h"
#include "field/bros/bros_surf.h"
#include "field/bros/bros_sync.h"
#include "field/bros/bros_walk.h"
#include "field/bros/bros_water.h"
#include "field/obj.h"
#include "field/obj_state.h"
#include "field/room_sprites.h"
#include "field/room_update.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/vtable.h"
#include "system/dma_queue.h"

/* One frame of the bros while they do something together: the step of what they do, then what they touch,
 * stand on and look like. */
void bros_update(struct Room *room)
{
    s32 i;

    if (room->phase != ROOM_IDLE)
    {
        for (i = 2; i < room->entryCount; i++)
            obj_ride_platform(room->entries[i], room->entries);

        room_step_contacts(room);
        room_step_entries(room);

        for (i = 0; i < 2; i++)
            obj_ride_platform(room->entries[i], room->entries);

        if (room->backApproaches)
        {
            bros_start_tool_technique(room);
        }
        else
        {
            switch (room->front->u.bro.button->actionSet)
            {
            case ACTIONS_HIGH_JUMP:
                bros_step_high_jump(room);
                break;
            case ACTIONS_SPIN_JUMP:
                bros_step_spin_jump(room);
                break;
            case ACTIONS_WATER:
                bros_step_water(room);
                break;
            case ACTIONS_UNDERGROUND:
            case ACTIONS_UNDERGROUND_TALK:
                bros_step_bury(room);
                break;

            case ACTIONS_BARREL:
                bros_step_barrel(room);
                break;
            case ACTIONS_BARREL_RIDE:
                bros_step_barrel_ride(room);
                break;
            case ACTIONS_MINI:
                bros_step_mini(room);
                break;
            case ACTIONS_DASH:
                bros_step_dash(room);
                break;
            case ACTIONS_SYNC:
                bros_step_sync(room);
                break;

            case ACTIONS_SQUASH_LUIGI:
            case ACTIONS_SQUASH_MARIO:
                bros_step_squash(room);
                break;
            case ACTIONS_BURN_LUIGI:
            case ACTIONS_ZAP_MARIO:
                bros_step_burn(room);
                break;
            case ACTIONS_SURF_READY:
            case ACTIONS_SURF:
                bros_step_surf(room);
                break;
            }
        }

        if (room->phase <= ROOM_PLAY && (!room->suspended && !room->noContacts))
        {
            bro_update_contacts(room, room->front, 0);
            bro_update_contacts(room, room->back, 0);
        }
        else
        {
            bro_restore_action_set(room->front);
            bro_restore_action_set(room->back);
        }
    }
}

/* With `unstick` the one behind is put onto the other's spot if he is stuck in something. */
#define BACK_BRO_UNSTICK(room)                                    \
    if (unstick && bro_is_stuck(room, (room)->back))              \
    {                                                             \
        BACK_BRO_PUT_ONTO_FRONT(room);                            \
        (room)->back->prev.posX = (room)->front->prev.posX;       \
        (room)->back->prev.posY = (room)->front->prev.posY;       \
        (room)->back->prev.posZ = (room)->front->prev.posZ;       \
        (room)->back->prev.zOffset = (room)->front->prev.zOffset; \
    }

/* Ends what the bros do together and has them stand up normally: mini Mario grows again with `miniOnly` 1,
 * every other technique ends with 0. */
void bros_end_pair_move(struct Room *room, u32 miniOnly, u32 unstick)
{
    if (miniOnly == 1)
    {
        if (room->pairMove != PAIR_MOVE_MINI)
            return;

        room->fastMoves = 1;
        room->front->u.bro.busy = 1;
        room->back->u.bro.busy = 1;

        if (room->back->action > BRO_MINI_HAND_BACK)
            return;

        BACK_BRO_UNSTICK(room);
        bros_start_resize(room);
        return;
    }

    if (room->pairMove == PAIR_MOVE_MINI)
        return;
    if (room->front->u.bro.button->actionSet <= ACTIONS_LOOK)
        return;

    room->fastMoves = 1;
    room->front->u.bro.busy = 1;
    room->back->u.bro.busy = 1;

    switch (room->pairMove)
    {
    case PAIR_MOVE_NONE:
    case PAIR_MOVE_MINI:
        break;

    case PAIR_MOVE_WATER:
        if (!room->front->u.bro.joined)
            bro_start_spit_out(room, room->front);
        break;

    case PAIR_MOVE_UNDERGROUND:
        BACK_BRO_UNSTICK(room);
        if (!((room->entries[1]->action >= BRO_BURIED_JUMP_ON_UP &&
               room->entries[1]->action <= BRO_BURIED_JUMP_OFF_DOWN) ||
              (room->entries[1]->action >= BRO_BURY_SWING && room->entries[1]->action <= BRO_BURY_BACK)))
        {
            bro_dig_out(room, room->entries[1]);
        }

        if (room->entries[0]->active)
        {
            BRO_END_TOOL(room->entries[0]);
        }
        break;

    case PAIR_MOVE_BARREL:
        if (room->front->action < BRO_BARREL_SWING || room->front->action > BRO_BARREL_BACK)
        {
            if (room->front->u.bro.button->actionSet == ACTIONS_BARREL_RIDE)
                bros_start_barrel_dismount(room);
            else
                bro_break_barrel(room, room->entries[1]);
        }
        break;

    case PAIR_MOVE_DASH:
    case PAIR_MOVE_SYNC:
        STOP_HAND_SOUNDS();
        break;
    }
}

extern const s16 gFrontBroCorners[];
extern const u8 gButtonBlockMasks[];

/* What the one behind cannot do to the one in front */
#define BLOCK_COMBOS(room, what) ((room)->back->u.bro.button->blockReasons |= (what))

/* The button of a bro is blocked if one of the reasons counts for its action; it then gets the cross. */
#define CHECK_BUTTON(room, who, masks)                                                          \
    {                                                                                           \
        blockedBy = masks;                                                                      \
        (who)->u.bro.button->blocked = 0;                                                       \
                                                                                                \
        if (blockedBy & (who)->u.bro.button->blockReasons)                                      \
        {                                                                                       \
            if (!(who)->u.bro.button->prevBlocked)                                              \
            {                                                                                   \
                dma_copy_or_queue(BUTTON_CROSS((room)->gfx->tiles[4]), BUTTON_CROSS_TILES(who), \
                                  4 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);                     \
            }                                                                                   \
                                                                                                \
            (who)->u.bro.button->blocked = 1;                                                   \
        }                                                                                       \
    }

/* Works out what the bros cannot do now, from where the one behind stands and from the tiles there, and
 * blocks the buttons for it. A button that has just been blocked or freed gets its icon redrawn. */
void bros_check_buttons(struct Room *room)
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    struct MapTile *tile;
    u32 corner;

    if (room->front->u.bro.joined)
        return;

    if (obj_compare_depth(room->front, room->back) != 0 || room->front->slopeDir || room->back->slopeDir)
        BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);

    if (obj_compare_depth(room->front, room->back) != 0 && OBJ_Z(room->front) != OBJ_Z(room->back))
        BLOCK_COMBOS(room, BLOCK_JUMP_COMBO);
    if (room->front->index == 1 && room->front->standingOn != -1)
        BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO);
    if (bro_in_mini_passage(room->front))
        BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO);

    if (!room->front->u.bro.underground)
    {
        if (room->front->dir != room->back->dir)
        {
            BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
        }
        else
        {
            /* the hammer and the hand only reach him right in front */
            switch (room->front->dir)
            {
            case DIR8_UP:
                if (WHOLE_PIXELS(room->front->posX) != WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) + ONE_CELL > WHOLE_PIXELS(room->back->posY))
                {
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                }
                break;

            case DIR8_UP_RIGHT:
                if (WHOLE_PIXELS(room->front->posX) - PIXELS(12) < WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) + PIXELS(12) > WHOLE_PIXELS(room->back->posY))
                {
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                }
                break;

            case DIR8_RIGHT:
                if (WHOLE_PIXELS(room->front->posY) != WHOLE_PIXELS(room->back->posY) ||
                    WHOLE_PIXELS(room->front->posX) - ONE_CELL < WHOLE_PIXELS(room->back->posX))
                {
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                }
                break;

            case DIR8_DOWN_RIGHT:
                if (WHOLE_PIXELS(room->front->posX) - PIXELS(12) < WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) - PIXELS(12) < WHOLE_PIXELS(room->back->posY))
                {
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                }
                break;

            case DIR8_DOWN:
                if (WHOLE_PIXELS(room->front->posX) != WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) - ONE_CELL < WHOLE_PIXELS(room->back->posY))
                {
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                }
                break;

            case DIR8_DOWN_LEFT:
                if (WHOLE_PIXELS(room->front->posX) + PIXELS(12) > WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) - PIXELS(12) < WHOLE_PIXELS(room->back->posY))
                {
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                }
                break;

            case DIR8_LEFT:
                if (WHOLE_PIXELS(room->front->posY) != WHOLE_PIXELS(room->back->posY) ||
                    WHOLE_PIXELS(room->front->posX) + ONE_CELL > WHOLE_PIXELS(room->back->posX))
                {
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                }
                break;

            case DIR8_UP_LEFT:
                if (WHOLE_PIXELS(room->front->posX) + PIXELS(12) > WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) + PIXELS(12) > WHOLE_PIXELS(room->back->posY))
                {
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                }
                break;
            }
        }
    }

    /* not on slopes; and Mario cannot be driven into anything but plain ground */
    for (corner = 0; corner < 4; corner++)
    {
        tile = map_tile_heights(room->map, room->front->posX + gFrontBroCorners[corner * 2],
                                room->front->posY + gFrontBroCorners[corner * 2 + 1], &floor, &blockBottom,
                                &blockTop, false, (bool)(room->front->stoppedByTiles != 0));

        if (room->front->posZ == floor)
        {
            if (MAP_TILE_FLOOR_SLOPE(tile) >= TILE_RISES_RIGHT)
                BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);

            if (room->pairMove == PAIR_MOVE_NONE && room->front->index == 1 &&
                tile->floorSlope == TILE_HARD && tile->kind == TILE_KIND_HARD)
            {
                BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO);
            }
        }
        else if (room->front->posZ == blockTop)
        {
            if (MAP_TILE_BLOCK_SHAPE(tile) >= TILE_RISES_RIGHT &&
                MAP_TILE_BLOCK_SHAPE(tile) <= TILE_RISES_BACK)
            {
                BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
            }

            if (room->pairMove == PAIR_MOVE_NONE && room->front->index == 1 && tile->kind == TILE_KIND_HARD &&
                tile->blockShape == TILE_HARD)
            {
                BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO);
            }
        }
        else if (room->pairMove == PAIR_MOVE_NONE && room->front->index == 1)
        {
            BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO);
        }
    }

    if (room->entering)
    {
        room->front->u.bro.button->blocked = 0;
        room->back->u.bro.button->blocked = 0;
    }
    else
    {
        u8 blockedBy;

        CHECK_BUTTON(room, room->front, gButtonBlockMasks[room->front->u.bro.button->action * 2]);
        CHECK_BUTTON(room, room->back,
                     gButtonBlockMasks[room->back->u.bro.button->action * 2 + room->together]);
    }
}

/* Lets a bro run into the characters and blocks of the room: the entries from charStart (only the leading
 * one) and those from boardStart on. */
void bro_resolve_room_contacts(struct Room *room, struct FieldObj *bro)
{
    s32 start;

    if (room->charStart != 0 && bro->u.bro.leads)
        start = room->charStart;
    else if (room->boardStart != 0)
        start = room->boardStart;
    else
        start = 0;

    if (start > 0)
        OBJ_CALL(bro, resolveContacts, &room->entries[start], room->entryCount - start, 0);

    if (room->barrelStart != 0)
        start = room->barrelStart;
    else if (room->rockStart != 0)
        start = room->rockStart;
    else if (room->blockStart != 0)
        start = room->blockStart;
    else
        start = 0;

    if (start > 0)
        OBJ_CALL(bro, resolveContacts, &room->entries[start], room->entryCount - start, 0);
}
