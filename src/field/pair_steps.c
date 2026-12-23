/* The update of the bros while they do something together, with the high jump, the water that Mario drinks
 * and spits, and the start of the spin jump. */

#include "global.h"
#include "field/bros.h"
#include "struct/room.h"
#include "field/obj_child_forward.h"
#include "field/obj_motion.h"
#include "field/pair_ab_step.h"
#include "field/pair_frame4_step.h"
#include "field/pair_moves.h"
#include "field/pair_setup.h"
#include "field/pair_state_6c_76.h"
#include "field/pair_state_77_7f.h"
#include "field/pair_state_80_8f.h"
#include "field/pair_state_90_9f.h"
#include "field/pair_steps.h"
#include "hero/hero_follow.h"
#include "scene/entity_update.h"
#include "field/obj_tile_collide.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "struct/stack_arg.h"
#include "field/obj_collision.h"
#include "gfx/sprite_parts.h"
#include "field/obj_flags.h"
#include "field/obj_entry_update.h"
#include "globals.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/map_tile.h"
#include "struct/water_shot.h"
#include "struct/bro_sprite.h"

struct FieldObj;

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
            bros_start_tool_technique(room);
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

/* Ends what the bros do together and has them stand up normally. Phase 0 does it for every technique, phase
 * 1 only for mini Mario. With `unstick` the one behind is put onto the other's spot if he is stuck in
 * something there. */
void bros_end_pair_move(struct Room *room, u32 phase, u32 snapStuck)
{
    if (phase == 1)
    {
        if (room->pairMove != PAIR_MOVE_MINI)
            return;
        room->fastMoves = 1;
        room->front->u.bro.busy = 1;
        room->back->u.bro.busy = 1;
        if (room->back->action > BRO_MINI_HAND_BACK)
            return;
        if (snapStuck != 0 && bro_is_stuck(room, room->back))
        {
            BACK_BRO_PUT_ONTO_FRONT(room);
            room->back->prev.posX = room->front->prev.posX;
            room->back->prev.posY = room->front->prev.posY;
            room->back->prev.posZ = room->front->prev.posZ;
            room->back->prev.zOffset = room->front->prev.zOffset;
        }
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
        if (snapStuck != 0 && bro_is_stuck(room, room->back))
        {
            BACK_BRO_PUT_ONTO_FRONT(room);
            room->back->prev.posX = room->front->prev.posX;
            room->back->prev.posY = room->front->prev.posY;
            room->back->prev.posZ = room->front->prev.posZ;
            room->back->prev.zOffset = room->front->prev.zOffset;
        }
        if (!((room->entries[1]->action >= BRO_BURIED_JUMP_ON_UP &&
               room->entries[1]->action <= BRO_BURIED_JUMP_OFF_DOWN) ||
              (room->entries[1]->action >= BRO_BURY_SWING && room->entries[1]->action <= BRO_BURY_BACK)))
            bro_dig_out(room, room->entries[1]);
        if (room->entries[0]->active)
        {
            if (room->entries[0]->action >= BRO_HAMMER_SWING &&
                room->entries[0]->action <= BRO_HAMMER_HIT_LOW)
                bro_end_hammer(room->entries[0]);
            else if (room->entries[0]->action >= BRO_HAND_CHARGE &&
                     room->entries[0]->action <= BRO_HAND_FLAME)
                bro_end_hand(room->entries[0]);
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
        sound_stop_song(SOUND_FIRE_CHARGE);
        sound_stop_song(SOUND_THUNDER_CHARGE);
        sound_stop_song(SOUND_DASH);
        sound_stop_song(SOUND_SYNC);
        sound_stop_song(SOUND_SYNC);
        break;
    }
}

extern const s16 gFrontBroCorners[];
extern const u8 gButtonBlockMasks[];

/* Works out what the bros cannot do now, from where the one behind stands and from the tiles there, and
 * blocks the buttons for it. A button that has just been blocked or freed gets its icon redrawn. */
void bros_check_buttons(struct Room *room)
{
    s32 probeLevelA;
    s32 probeLevelB;
    s32 probeLevelC;
    struct MapTile *tile;
    u32 probe;

    if (room->front->u.bro.joined)
        return;
    if (obj_compare_depth(room->front, room->back) != 0 || room->front->slopeDir || room->back->slopeDir)
        room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
    if (obj_compare_depth(room->front, room->back) != 0 &&
        room->front->posZ + room->front->zOffset != room->back->posZ + room->back->zOffset)
        room->back->u.bro.button->blockReasons |= BLOCK_JUMP_COMBO;
    if (room->front->index == 1 && room->front->standingOn != -1)
        room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO;
    if (bro_in_mini_passage(room->front))
        room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO;
    if (!room->front->u.bro.underground)
    {
        if (room->front->dir != room->back->dir)
        {
            room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
        }
        else
        {
            switch (room->front->dir)
            {
            case 0:
                if ((room->front->posX & ~0xFF) != (room->back->posX & ~0xFF) ||
                    (room->front->posY & ~0xFF) + 0x1000 > (room->back->posY & ~0xFF))
                    room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                break;
            case 1:
                if ((room->front->posX & ~0xFF) - 0xC00 < (room->back->posX & ~0xFF) ||
                    (room->front->posY & ~0xFF) + 0xC00 > (room->back->posY & ~0xFF))
                    room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                break;
            case 2:
                if ((room->front->posY & ~0xFF) != (room->back->posY & ~0xFF) ||
                    (room->front->posX & ~0xFF) - 0x1000 < (room->back->posX & ~0xFF))
                    room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                break;
            case 3:
                if ((room->front->posX & ~0xFF) - 0xC00 < (room->back->posX & ~0xFF) ||
                    (room->front->posY & ~0xFF) - 0xC00 < (room->back->posY & ~0xFF))
                    room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                break;
            case 4:
                if ((room->front->posX & ~0xFF) != (room->back->posX & ~0xFF) ||
                    (room->front->posY & ~0xFF) - 0x1000 < (room->back->posY & ~0xFF))
                    room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                break;
            case 5:
                if ((room->front->posX & ~0xFF) + 0xC00 > (room->back->posX & ~0xFF) ||
                    (room->front->posY & ~0xFF) - 0xC00 < (room->back->posY & ~0xFF))
                    room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                break;
            case 6:
                if ((room->front->posY & ~0xFF) != (room->back->posY & ~0xFF) ||
                    (room->front->posX & ~0xFF) + 0x1000 > (room->back->posX & ~0xFF))
                    room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                break;
            case 7:
                if ((room->front->posX & ~0xFF) + 0xC00 > (room->back->posX & ~0xFF) ||
                    (room->front->posY & ~0xFF) + 0xC00 > (room->back->posY & ~0xFF))
                    room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                break;
            }
        }
    }

    for (probe = 0; probe < 4; probe++)
    {
        tile = map_tile_heights(room->map, room->front->posX + gFrontBroCorners[probe * 2],
                                room->front->posY + gFrontBroCorners[probe * 2 + 1], &probeLevelA,
                                &probeLevelB, &probeLevelC, (u8)0, (u8)(room->front->stoppedByTiles != 0));
        if (room->front->posZ == probeLevelA)
        {
            if (MAP_TILE_FLOOR_SLOPE(tile) > 3)
                room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
            if (room->pairMove == PAIR_MOVE_NONE && room->front->index == 1 && tile->floorSlope == 1 &&
                tile->kind == 1)
                room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO;
        }
        else if (room->front->posZ == probeLevelC)
        {
            if (MAP_TILE_BLOCK_SHAPE(tile) >= 4 && MAP_TILE_BLOCK_SHAPE(tile) <= 6)
                room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
            if (room->pairMove == PAIR_MOVE_NONE && room->front->index == 1 && tile->kind == 1 &&
                tile->blockShape == 1)
                room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO;
        }
        else if (room->pairMove == PAIR_MOVE_NONE && room->front->index == 1)
            room->back->u.bro.button->blockReasons |= BLOCK_HAMMER_COMBO;
    }

    if (room->entering)
    {
        room->front->u.bro.button->blocked = 0;
        room->back->u.bro.button->blocked = 0;
    }
    else
    {
        u8 blockedBy = gButtonBlockMasks[room->front->u.bro.button->action * 2];

        room->front->u.bro.button->blocked = 0;
        if (blockedBy & room->front->u.bro.button->blockReasons)
        {
            if (!room->front->u.bro.button->prevBlocked)
                dma_copy_or_queue(room->gfx->tiles[4]->dst + 0x1100,
                                  (void *)(0x06010FC0 + (room->front->index << 10)), 0x80, 0x20, 0);
            room->front->u.bro.button->blocked = 1;
        }
        blockedBy = gButtonBlockMasks[room->back->u.bro.button->action * 2 + room->together];
        room->back->u.bro.button->blocked = 0;
        if (blockedBy & room->back->u.bro.button->blockReasons)
        {
            if (!room->back->u.bro.button->prevBlocked)
                dma_copy_or_queue(room->gfx->tiles[4]->dst + 0x1100,
                                  (void *)(0x06010FC0 + (room->back->index << 10)), 0x80, 0x20, 0);
            room->back->u.bro.button->blocked = 1;
        }
    }
}

/* Lets a bro run into the characters and blocks of the room: the entries from charStart (only the leading
 * one) and those from boardStart on. */
void bro_resolve_room_contacts(struct Room *room, struct FieldObj *bro)
{
    s32 start;
    u8 *index;
    u8 value;

    if (room->charStart != 0 && bro->u.bro.leads)
        start = room->charStart;
    else
    {
        index = &room->boardStart;
        value = *index;
        start = 0;
        if (value != 0)
            start = value;
    }

    if (start > 0)
    {
        OBJ_CALL(bro, resolveContacts, &room->entries[start], room->entryCount - start, 0);
    }
    index = &room->barrelStart;
    if (*index != 0)
        start = *index;
    else
    {
        index = &room->rockStart;
        if (*index != 0)
            start = *index;
        else
        {
            index = &room->blockStart;
            if (*index != 0)
                start = *index;
            else
                start = 0;
        }
    }

    if (start > 0)
    {
        OBJ_CALL(bro, resolveContacts, &room->entries[start], room->entryCount - start, 0);
    }
}

/* What every technique starts with: the bro behind looks the way the other does, both lose their buttons for
 * the time. */
static inline void bros_begin_technique(struct Room *room)
{
    bros_stop(room, 1, 1);
    bro_restore_action_set(room->front);
    bro_update_button(room, room->front, 0, 0);
    room->orderSwitched = 0;
}

/* High jump: Mario jumps onto Luigi, who throws him up. */
void bros_start_high_jump(struct Room *room)
{
    s32 maxHeight;
    s32 jumpHeight;

    bros_begin_technique(room);
    room->returnX = TO_PIXELS(room->back->posX);
    room->returnY = TO_PIXELS(room->back->posY);
    BRO_SNAP_TO_PIXEL(room->back);
    room->back->prev.posX = room->back->posX;
    room->back->prev.posY = room->back->posY;
    if (room->back->posX >= room->front->posX - 0x400 && room->back->posX <= room->front->posX + 0x400 &&
        room->back->posY >= room->front->posY - 0x400 && room->back->posY <= room->front->posY + 0x400)
    {
        room->back->posX = room->front->posX;
        room->back->posY = room->front->posY;
    }
    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_HIGH_JUMP;
    room->back->action = room->front->action = BRO_HIGH_JUMP_ON_UP;
    BROS_ENGAGE(room);
    maxHeight = 0x20;
    if (room->front->posZ > room->back->posZ && room->front->layers & room->back->layers)
        maxHeight = room->front->posZ - room->back->posZ + 0x20;
    jumpHeight =
        TO_PIXELS((room->front->posZ + room->front->zOffset) - (room->back->posZ + room->back->zOffset)) +
        0x20;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;
    obj_jump_to_height(room->back, jumpHeight, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, TO_PIXELS(room->front->posX),
                            TO_PIXELS(room->front->posY), 0, room->underwater ? 0xE : 8);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

extern const s8 gHopCurveHeights[];

/* One frame of the high jump. */
void bros_step_high_jump(struct Room *room)
{
    s32 h;
    u16 frames;
    s32 x;
    s32 y;
    s32 dy;
    u32 dir;
    u32 turn;
    s8 c;

    switch (room->back->action)
    {
    case BRO_HIGH_JUMP_ON_UP:
    case BRO_HIGH_JUMP_ON_DOWN:
    case BRO_HIGH_JUMP_BLOCKED_UP:
    case BRO_HIGH_JUMP_BLOCKED_DOWN:
    case BRO_HIGH_JUMP_HOP_UP:
    case BRO_HIGH_JUMP_HOP_DOWN:
    case BRO_HIGH_JUMP_OFF_UP:
    case BRO_HIGH_JUMP_OFF_DOWN:
        back_bro_step_jump(room);
        break;
    case BRO_HIGH_JUMP_SPRING:
    case BRO_HIGH_JUMP_MISSED:
    case BRO_HIGH_JUMP_LEAVE:
        h = gHopCurveHeights[room->curveStep] << 8;
        room->back->posZ = room->front->posZ;
        room->back->zOffset = room->front->zOffset + h - 0x400;
        room->front->sprite->scaleY = h / 32;
        break;
    case BRO_HIGH_JUMP_FLY_UP:
    case BRO_HIGH_JUMP_FLY_DOWN:
        front_bro_steer(room, room->keys);
        bro_step_motion(room->front, room->entries);
        break;
    }
    BRO_SETTLE_IN_ROOM(room, room->front);
    if (room->back->action >= BRO_HIGH_JUMP_FLY_UP && room->back->action <= BRO_HIGH_JUMP_FLY_DOWN)
    {
        room->back->onUpperFloor = room->front->onUpperFloor;
        room->back->heading = room->front->heading;
        room->back->posX = room->front->posX;
        room->back->posY = room->front->posY;
        room->back->posZ = room->front->posZ;
        room->back->zOffset = room->front->zOffset + 0x1C00;
        room->back->cellX = room->front->cellX;
        room->back->cellY = room->front->cellY;
    }
    else
    {
        BRO_SETTLE_IN_ROOM(room, room->back);
    }
    switch (room->back->action)
    {
    case BRO_HIGH_JUMP_ON_UP:
        if (room->back->speedZ < 0)
        {
            if (HIT_ABOVE(room->back))
            {
                room->back->action = room->front->action = BRO_HIGH_JUMP_BLOCKED_DOWN;
                BACK_BRO_TURN_BACK(room);
            }
            else
            {
                room->back->action = room->front->action = BRO_HIGH_JUMP_ON_DOWN;
            }
        }
        if (room->back->action == BRO_HIGH_JUMP_BLOCKED_DOWN)
            break;
        if (!(room->back->objSides || room->back->tileSides))
            break;
        room->back->action = room->front->action = BRO_HIGH_JUMP_BLOCKED_UP;
        obj_end_move(room->back);
        break;
    case BRO_HIGH_JUMP_ON_DOWN:
        if (obj_move_running(room->back))
            break;
        if (!bro_hits_tile(room->back))
        {
            room->back->action = room->front->action = BRO_HIGH_JUMP_SPRING;
        }
        else
        {
            room->back->action = room->front->action = BRO_HIGH_JUMP_LEAVE;
        }
        room->front->spriteOfsY = 0xFF;
        room->back->shadowKind = 0;
        room->curveStep = 0;
        room->back->heading = room->front->heading;
        room->back->dir = room->front->dir;
        room->back->onUpperFloor = room->front->onUpperFloor;
        room->back->posX = room->front->posX;
        room->back->posY = room->front->posY;
        break;
    case BRO_HIGH_JUMP_SPRING:
        if (room->fastMoves || room_test_keys(room, KEYS_FRONT_BUTTON) || HIT_ABOVE(room->back))
        {
            room->back->action = room->front->action = BRO_HIGH_JUMP_LEAVE;
        }
        else if (room_test_keys(room, KEYS_BACK_BUTTON))
        {
            if ((u8)(room->curveStep - 4) <= 0x11)
            {
                room->back->zOffset = room->front->zOffset + 0x1C00;
                room->front->sprite->scaleY = 0x100;
                room->front->spriteOfsY = 0;
                room->back->u.bro.busy = room->front->u.bro.busy = 0;
                BRO_SNAP_TO_PIXEL(room->front);
                room->front->prev.posX = room->front->posX;
                room->front->prev.posY = room->front->posY;
                if (room->underwater)
                {
                    obj_jump_at_speed(room->front, 0x3E8, 0x20, -1);
                    room->front->moveSpeed = 0x80;
                }
                else
                {
                    obj_jump_at_speed(room->front, 0x75E, 0x75, -1);
                    room->front->moveSpeed = 0x100;
                }
                room->front->boxHeight = room->front->boxHeight + room->back->boxHeight - 0x800;
                room->front->tileBoxHeight = room->front->tileBoxHeight + room->back->tileBoxHeight - 0x800;
                room->front->sprite->scaleX = 0x100;
                room->back->action = room->front->action = BRO_HIGH_JUMP_FLY_UP;
                play_sound(0xAC, -1);
            }
            else
            {
                room->back->action = room->front->action = BRO_HIGH_JUMP_MISSED;
            }
        }
    case BRO_HIGH_JUMP_MISSED:
    case BRO_HIGH_JUMP_LEAVE:
        if ((u8)++room->curveStep != 0x19)
            break;
        if (room->back->action == BRO_HIGH_JUMP_LEAVE)
        {
            obj_jump_to_height(room->back, 4, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
            obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, room->returnX, room->returnY, 0,
                                    room->underwater ? 16 : 10);
            room->front->spriteOfsY = 0;
            room->back->shadowKind = 1;
            room->back->state = OBJ_STATE_WALK;
            room->back->action = room->front->action = BRO_HIGH_JUMP_OFF_UP;
            play_sound(SOUND_BRO_JUMP, -1);
        }
        else
        {
            if (room->underwater)
                obj_jump_at_speed(room->back, 0x387, 0x35, -1);
            else
                obj_jump_at_speed(room->back, 0x52C, 0x75, -1);
            room->back->action = room->front->action = BRO_HIGH_JUMP_HOP_UP;
            play_sound(SOUND_BRO_JUMP, -1);
        }
        break;
    case BRO_HIGH_JUMP_HOP_UP:
        if (room->back->speedZ > 0)
            break;
        room->back->action = room->front->action = BRO_HIGH_JUMP_HOP_DOWN;
        break;
    case BRO_HIGH_JUMP_HOP_DOWN:

        if (room->back->zOffset > room->front->zOffset + 0x1C00)
            break;
        room->back->action = room->front->action = BRO_HIGH_JUMP_SPRING;
        room->curveStep = 0;
        break;
    case BRO_HIGH_JUMP_FLY_UP:
        if (HIT_ABOVE(room->back))
        {
            room->front->zOffset = room->back->zOffset - 0x1C00;
            room->front->speedZ = -room->front->speedZ;
        }
        if (room->front->speedZ < 0)
        {
            room->back->action = room->front->action = BRO_HIGH_JUMP_FLY_DOWN;
        }
    case BRO_HIGH_JUMP_FLY_DOWN:
        if (room->front->jumpFrame != -1)
            break;
        c = room->front->standingOn;

        if (c != -1 && room->entries[c]->type == FIELD_OBJ_ENEMY)
            break;
        BRO_SNAP_TO_PIXEL(room->front);
        BRO_SNAP_TO_PIXEL(room->back);
        x = TO_PIXELS(room->back->posX) + gDirVectors[(dir = room->back->dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = TO_PIXELS(room->back->posY) + (room->front->u.bro.slowdown ? dy / 32 : dy / 16);
        room->back->u.bro.busy = room->front->u.bro.busy = 1;
        room->back->speedX = room->back->speedY = 0;
        room->front->speedX = room->front->speedY = 0;
        room->front->moveSpeed = room->walkSpeed;
        obj_jump_to_height(room->back, 4, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
        obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, x, y, 0, room->underwater ? 14 : 8);
        room->back->shadowKind = 1;
        room->back->state = OBJ_STATE_WALK;
        room->front->boxHeight = room->front->boxHeight - room->back->boxHeight + 0x800;
        room->front->tileBoxHeight = room->front->tileBoxHeight - room->back->tileBoxHeight + 0x800;
        room->back->linkIndex = room->front->linkIndex;
        room->back->action = room->front->action = BRO_HIGH_JUMP_OFF_UP;
        play_sound(SOUND_BRO_JUMP, -1);
        break;
    case BRO_HIGH_JUMP_BLOCKED_UP:
        if (room->back->speedZ < 0)
        {
            obj_end_move(room->back);
            obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, room->returnX, room->returnY, 0,
                                    room->underwater ? 14 : 8);
            room->back->state = OBJ_STATE_WALK;
        case BRO_HIGH_JUMP_OFF_UP:
            if (room->back->speedZ < 0)
            {
                room->back->action++;
                room->front->action++;
            }
        case BRO_HIGH_JUMP_BLOCKED_DOWN:
        case BRO_HIGH_JUMP_OFF_DOWN:
        }
        if (!room->orderSwitched && obj_compare_depth(room->back, room->front))
        {
            room->back->posX = room->back->prev.posX & 0xFFFFFF00;
            room->back->posY = room->back->prev.posY & 0xFFFFFF00;
            room->back->zOffset += room->back->posZ;
            room->back->posZ = room->back->prev.posZ;
            room->back->zOffset -= room->back->posZ;
            obj_end_move(room->back);
            room->back->linkIndex = room->back->u.bro.prevLinkIndex;
            room->orderSwitched = 1;
        }
        if (room->back->jumpFrame != -1)
            break;
        turn = 0;
        if ((room->back)->action == BRO_HIGH_JUMP_OFF_DOWN)
            turn = 1;
        room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_NORMAL;
        room->back->action = room->front->action = ACTION_STAND;
        BROS_RELEASE(room);
        room->back->state = OBJ_STATE_TURN_WALK;
        obj_end_move(room->back);
        room->back->heading = DIR8_HEADING(room->back->dir);
        room->inAction = 0;
        if (turn)
            bros_line_up(room, 0);
        break;
    }
}

/* Luigi jumps onto Mario to press the water out of him. */
void bros_start_spray(struct Room *room)
{
    bros_begin_technique(room);
    room->returnX = TO_PIXELS(room->back->posX);
    room->returnY = TO_PIXELS(room->back->posY);
    room->back->action = room->front->action = BRO_SPRAY_ON_UP;
    BROS_ENGAGE(room);
    obj_jump_to_height(room->back, TO_PIXELS(room->front->posZ - room->back->posZ) + 32,
                       BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, TO_PIXELS(room->front->posX),
                            TO_PIXELS(room->front->posY), 0, room->underwater ? 16 : 10);
    BROS_RESET_ANIM_SPEED(room);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* Luigi hits Mario with the hammer so that he spits the water out. */
void bros_start_spit(struct Room *room)
{
    bros_halt(room);
    room->back->shadowOnGround = 1;
    room->back->action = room->front->action = BRO_SPIT_SWING;
    BROS_ENGAGE(room);
    room->back->airborne = 1;
    room->back->u.bro.onTileCorners = 0;
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_LUIGI_HAMMER);
    obj_jump_to_height(room->back, 16, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    BROS_RESET_ANIM_SPEED(room);
    room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    room->inAction = 1;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* Mario spits everything out because he has had enough, or because something else begins. */
void bros_start_spit_out(struct Room *room)
{
    bros_halt(room);
    room->back->action = room->front->action = BRO_SPIT_ALL;
    BROS_ENGAGE(room);
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_LUIGI_WAITS_FOR_WATER);
    room->front->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->front, BRO_SPRITE_MARIO_SPIT);
    BROS_RESET_ANIM_SPEED(room);
    shot_start(room->shots[0], 4, room->front, 0);
    room->timer = 70;
    room->inAction = 1;
    play_sound(SOUND_SPRAY, -1);
}

/* The same for one bro on his own. */
void bro_start_spit_out(struct Room *room, struct FieldObj *bro)
{
    bros_stop(room, 1, 1);
    bro->action = BRO_SPIT_ALL;
    bro->u.bro.busy = 1;
    bro->spriteOfsY = 0;
    bro->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(bro, BRO_SPRITE_MARIO_SPIT);
    bro->animSpeed = bro->sprite->animSpeed = room->animSpeed;
    shot_start(room->shots[0], 4, room->front, 0);
    bro->u.bro.counter = 70;
    room->inAction = 1;
    play_sound(SOUND_SPRAY, -1);
}

/* For the scripts: what comes out of the bros' shot now. 0 nothing, 1 only the action runs, 2-4 by the kind
 * of the first shot that flies. */
u32 bros_shot_state(struct Room *room)
{
    s32 slot;

    for (slot = 0; slot < 8; slot++)
    {
        if (room->shots[slot]->active)
            return room->shots[slot]->kind == 2 ? 2 : room->shots[slot]->kind == 3 ? 3 : 4;
    }
    return room->pairMove == PAIR_MOVE_WATER;
}

extern const u16 gSpitHammerHeights[];
extern const u16 gSpraySizes[];

/* One frame of drinking, spraying and spitting. */
void bros_step_water(struct Room *room)
{
    s32 h;
    u32 turn;

    if (room->back->action == BRO_SPIT_ALL)
    {
        if (--room->timer != 0)
            return;
        room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_NORMAL;
        room->back->action = room->front->action = ACTION_STAND;
        BROS_RESET_SPEED(room);
        BROS_RELEASE(room);
        room->front->u.bro.waterFilled = 0;
        room->pairMove = PAIR_MOVE_NONE;
        room->maySwitch = 1;
        room->inAction = 0;
        room->back->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
        room->front->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->front, BRO_SPRITE_MARIO);
        room->front->u.bro.button->listPos[0] = room->front->u.bro.button->savedPos[0];
        room->front->u.bro.button->savedPos[0] = 0xFF;
        bro_update_button(room, room->front, 0, 0);
        shot_end(room->shots[0]);
        bros_line_up(room, 0);
        return;
    }
    if (room->back->action >= BRO_SPIT_SWING && room->back->action <= BRO_SPIT_BACK)
    {
        obj_check_move_end(room->front);
        switch (room->back->action)
        {
        case BRO_SPIT_SWING:
            obj_step_jump(room->back);
            if (room->fastMoves)
                obj_step_jump(room->back);
            if (!room->noCombos &&
                room->back->posZ + room->back->zOffset < room->front->posZ + room->front->zOffset)
                room->back->zOffset = room->front->posZ + room->front->zOffset - room->back->posZ;

            if (room->back->sprite->frameTime <= (u32)room->animSpeed)
            {
                room->front->sprite->scaleY = gSpitHammerHeights[room->back->sprite->frame];
                if (room->back->sprite->frame == 4)
                {
                    room->waterShots--;
                    shot_start(room->shots[room->waterShots], 3, room->front, 0);
                    play_sound(SOUND_SPLASH, -1);
                }
            }
            if (!room->back->sprite->flags.bits.animDone)
                return;
            room->timer = 0x14;

            sprite_set_anim(room->back->sprite, room->back->sprite->anim + 5, 0, NULL, 0);
            room->back->action = room->front->action = BRO_SPIT_PAUSE;
            return;
        case BRO_SPIT_PAUSE:
            if ((room->timer -= 1 << room->fastMoves) > 0)
                return;
            room->timer = 0;
            room->front->sprite->scaleY = 0x100;
            room->back->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
            if (!room->noCombos)
                obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(room->front->posX),
                                        TO_PIXELS(room->front->posY), TO_PIXELS(room->front->posZ),
                                        room->walkSpeed);
            room->back->action = room->front->action = BRO_SPIT_BACK;
            room->back->shadowOnGround = 0;
            if (room->waterShots != 0)
                return;
            bro_set_sprite(room->front, BRO_SPRITE_MARIO);
            room->front->sprite->scaleY = 0x100;
            return;
        case BRO_SPIT_BACK:
            if ((bro_is_stuck(room, room->back) == 0 && room->back->zOffset == 0) ||
                obj_move_running(room->back) == 0)
            {
                if (obj_move_running(room->back) == 1)
                {
                    BRO_SNAP_TO_PIXEL(room->back);
                }
                obj_end_move(room->back);
                room->back->action = room->front->action = ACTION_STAND;
                BROS_RELEASE(room);
                room->back->airborne = 0;
                room->back->followsFloor = 1;
                room->back->u.bro.onTileCorners = 0;
                bros_line_up(room, 0);
                room->inAction = 0;
                if (room->waterShots == 0)
                {
                    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet =
                        ACTIONS_NORMAL;
                    {
                        struct FieldObj *b = room->back;
                        struct FieldObj *a = room->front;

                        b->savedMoveSpeed = a->savedMoveSpeed = room->walkSpeed;
                        b->moveSpeed = a->moveSpeed = room->walkSpeed;
                        b->walkSpeed = a->walkSpeed = room->walkSpeed;
                    }
                    FRONT_BRO_LOSE_WATER(room);
                    room->maySwitch = 1;
                    room->pairMove = PAIR_MOVE_NONE;
                }
                else if (room->fastMoves)
                    bro_start_spit_out(room, room->front);
            }
            else
            {
                obj_step_move(room->back, room->entries);
                obj_check_move_end(room->back);
                bro_settle_on_floor(room->back, room->entries, 0, 0);
            }
            return;
        }
        return;
    }
    switch (room->back->action)
    {
    case BRO_SPRAY_ON_UP:
    case BRO_SPRAY_ON_DOWN:
    case BRO_SPRAY_BLOCKED_UP:
    case BRO_SPRAY_BLOCKED_DOWN:
    case BRO_SPRAY_OFF_UP:
    case BRO_SPRAY_OFF_DOWN:
        back_bro_step_jump(room);
        break;
    case BRO_SPRAY_PRESS:
        room->curveStep--;
        room->timer--;
        if (room->curveStep >= 0)
        {
            h = gSpraySizes[(8 - room->curveStep) * 2] << 8;
            room->back->zOffset = h - 0x400;
            room->front->sprite->scaleY = h / 32;
            room->front->sprite->scaleX = gSpraySizes[(8 - room->curveStep) * 2 + 1];
        }
        break;
    case BRO_SPRAY_OUT:
        room->timer--;
        break;
    case BRO_SPRAY_STRETCH:
        room->curveStep++;
        h = gSpraySizes[(8 - room->curveStep) * 2] << 8;
        room->back->zOffset = h - 0x400;
        room->front->sprite->scaleY = h / 32;
        room->front->sprite->scaleX = gSpraySizes[(8 - room->curveStep) * 2 + 1];
        break;
    }
    BRO_SETTLE_IN_ROOM(room, room->front);
    BRO_SETTLE_IN_ROOM(room, room->back);
    switch (room->back->action)
    {
    case BRO_SPRAY_ON_UP:
        if (room->back->speedZ < 0)
        {
            if (HIT_ABOVE(room->back))
            {
                u16 frames;

                room->back->action = room->front->action = BRO_SPRAY_BLOCKED_DOWN;
                BACK_BRO_TURN_BACK(room);
            }
            else
            {
                room->back->action = room->front->action = BRO_SPRAY_ON_DOWN;
            }
        }
        if (room->back->action == BRO_SPRAY_BLOCKED_DOWN)
            break;
        if (!(room->back->objSides || room->back->tileSides))
            break;
        room->back->action = room->front->action = BRO_SPRAY_BLOCKED_UP;
        obj_end_move(room->back);
        break;
    case BRO_SPRAY_ON_DOWN:
        if (obj_move_running(room->back))
            break;
        room->back->action = room->front->action = BRO_SPRAY_PRESS;
        room->curveStep = 8;
        room->back->heading = room->front->heading;
        room->back->dir = room->front->dir;
        room->soundTimer = 4;
        break;
    case BRO_SPRAY_PRESS:
        if (--room->soundTimer == 0)
            play_sound(SOUND_SPRAY, -1);
        if (room->curveStep >= 0)
            break;
        room->back->action = room->front->action = BRO_SPRAY_OUT;
        room->waterShots = 0;
        room->timer = 0x3C;
        break;
    case BRO_SPRAY_OUT:
        if (room->timer < 0)
        {
            room->maySwitch = 1;
            bro_set_sprite(room->front, BRO_SPRITE_MARIO);
            room->front->spriteKind = BRO_SPRITE_MARIO;
            room->front->idOverridden = 0;
            room->front->stateChanged = 0;
            room->back->action = room->front->action = BRO_SPRAY_STRETCH;
            break;
        }
        shot_start(room->shots[room->waterShots], 2, room->front, room->timer / 4);
        room->waterShots++;
        break;
    case BRO_SPRAY_STRETCH:
        if (room->curveStep != 8)
            break;
        obj_jump_to_height(room->back, 4, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
        obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, room->returnX, room->returnY, 0,
                                room->underwater ? 16 : 10);
        room->back->state = OBJ_STATE_WALK;
        room->back->action = room->front->action = BRO_SPRAY_OFF_UP;
        break;
    case BRO_SPRAY_BLOCKED_UP:
        if (room->back->speedZ < 0)
        {
            obj_end_move(room->back);
            obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, room->returnX, room->returnY, 0,
                                    room->underwater ? 14 : 8);
            room->back->state = OBJ_STATE_WALK;
        case BRO_SPRAY_OFF_UP:
            if (room->back->speedZ < 0)
            {
                room->back->action++;
                room->front->action++;
            }
        case BRO_SPRAY_BLOCKED_DOWN:
        case BRO_SPRAY_OFF_DOWN:
        }
        if (!room->orderSwitched && obj_compare_depth(room->back, room->front))
        {
            BACK_BRO_UNDO_STEP(room);
            obj_end_move(room->back);
            room->orderSwitched = 1;
        }
        if (room->back->jumpFrame != -1)
            break;
        if (room->back->action == BRO_SPRAY_OFF_DOWN)
        {
            room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_NORMAL;
            BROS_RESET_SPEED(room);
            FRONT_BRO_LOSE_WATER(room);
            room->waterShots = 0;
            room->pairMove = PAIR_MOVE_NONE;
            turn = 1;
        }
        else
            turn = 0;
        room->back->action = room->front->action = ACTION_STAND;
        BROS_RELEASE(room);
        room->back->state = OBJ_STATE_TURN_WALK;
        obj_end_move(room->back);
        room->back->heading = DIR8_HEADING(room->back->dir);
        room->inAction = 0;
        if (turn)
            bros_line_up(room, 0);
        if (room->fastMoves)
            bro_start_spit_out(room, room->front);
        break;
    }
}

static inline struct FieldObj *bro_touched_obj(struct Room *room, struct FieldObj *bro)
{
    return room->entries[bro->u.bro.contactIndex];
}

/* Spin jump: Luigi jumps over to Mario and whirls him around. */
void bros_start_spin_jump(struct Room *room)
{
    s32 maxHeight;
    s32 jumpHeight;

    bros_stop(room, 1, 1);
    bros_update_buttons(room, 1);
    room->orderSwitched = 0;
    room->returnX = TO_PIXELS(room->back->posX);
    room->returnY = TO_PIXELS(room->back->posY);
    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_SPIN_JUMP;
    room->back->action = room->front->action = BRO_SPIN_ON_UP;
    BROS_ENGAGE(room);
    room->spinPad = 0;
    room->savedDir = room->front->dir;

    maxHeight = 0x24;
    if (room->front->posZ + room->front->zOffset > room->back->posZ + room->back->zOffset)
    {
        /* the layers the object stands on */
        if (room->front->layers & room->back->layers)
            maxHeight = room->front->posZ - room->back->posZ + 0x24;
    }
    jumpHeight =
        TO_PIXELS((room->front->posZ + room->front->zOffset) - (room->back->posZ + room->back->zOffset)) +
        0x24;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    obj_jump_to_height(room->back, jumpHeight, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, TO_PIXELS(room->front->posX),
                            TO_PIXELS(room->front->posY), 0, room->underwater ? 0xE : 8);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* While the bros spin low enough over the peg they touch they go on turning on it. */
void bros_spin_onto_peg(struct Room *room)
{
    struct FieldObj *entry;
    s32 heightA;
    s32 entryHeight;
    s32 reach;

    if (room->front->action != BRO_SPIN_FLY && room->front->action != BRO_SPIN_FROM_PEG)
        return;
    heightA = TO_PIXELS(room->front->posZ + room->front->zOffset);
    entry = bro_touched_obj(room, room->front);
    entryHeight = entry->posZ + entry->zOffset;
    if (entryHeight < 0)
        entryHeight += 0xFF;
    entryHeight >>= 8;
    reach = heightA + 8;
    if (reach < entryHeight)
        return;
    if (reach - 0x10 > entryHeight)
        return;
    room->back->action = room->front->action = BRO_SPIN_TO_PEG;
    room->back->u.bro.busy = room->front->u.bro.busy = 1;
    entry = bro_touched_obj(room, room->front);
    obj_start_straight_move(room->front, MOVE_BY_SPEED, 0, TO_PIXELS(entry->posX), TO_PIXELS(entry->posY),
                            TO_PIXELS(room->front->posZ + room->front->zOffset), 0);
    room->iconsForce = 1;
    room->front->stoppedByObjs = 1;
    room->front->autoPriority = 0;
    /* the peg is drawn between the two */
    {
        struct Sprite *sprite = room->front->sprite;
        sprite->priority.bits.prio0 = sprite->priority.bits.prio1 =
            bro_touched_obj(room, room->front)->sprite->priority.bits.prio1;
    }
    room->back->autoPriority = 0;
    {
        struct Sprite *sprite = room->back->sprite;
        sprite->priority.bits.prio0 = sprite->priority.bits.prio1 =
            bro_touched_obj(room, room->front)->sprite->priority.bits.prio0;
    }
    sound_stop_song(SOUND_SPIN);
    play_sound(SOUND_PEG, -1);
}

/* A whirlwind takes the spinning bros up; it carries them 0x60 pixels high. */
void bros_spin_into_whirl(struct Room *room)
{
    struct FieldObj *entry;

    if ((room->front->action < BRO_SPIN_READY || room->front->action > BRO_SPIN_FALL) &&
        room->front->action != BRO_SPIN_WHIRL_GLIDE)
        return;
    entry = room->entries[room->front->u.bro.contactIndex];
    room->spinEntry = room->front->u.bro.contactIndex;
    room->spinZ = entry->posZ + entry->zOffset + 0x6000;
    room->back->action = room->front->action = BRO_SPIN_TO_WHIRL;
    room->back->u.bro.busy = room->front->u.bro.busy = 1;
    obj_start_straight_move(room->front, MOVE_BY_SPEED, 0, TO_PIXELS(entry->posX), TO_PIXELS(entry->posY),
                            TO_PIXELS(room->front->posZ + room->front->zOffset), 0);
    room->iconsForce = 1;
    room->spinTimer = 2;
    room->front->stoppedByObjs = 1;
    room->front->autoPriority = 0;
    room->front->sprite->priority.bits.prio0 = room->front->sprite->priority.bits.prio1 =
        entry->sprite->priority.bits.prio1;
    room->back->autoPriority = 0;
    room->back->sprite->priority.bits.prio0 = room->back->sprite->priority.bits.prio1 =
        entry->sprite->priority.bits.prio1;
    /* the whirlwind is drawn behind them */
    entry->sprite->priority.bits.prio0 = entry->sprite->priority.bits.prio1 - 1;
    entry->autoPriority = 0;
    room->front->followsFloor = 0;
    room->back->state = room->front->state = OBJ_STATE_WALK;
}
