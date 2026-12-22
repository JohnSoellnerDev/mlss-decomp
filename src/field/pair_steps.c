/* Pair state starts for jump, lift, slot and climb states, with the pair tick and its layer
 * helpers. */

#include "global.h"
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

struct FieldObj;

/* One frame of the bros while they do something together: the step of what they do, then what they touch,
 * stand on and look like. */
void bros_update(struct Room *obj)
{
    s32 i;

    if (obj->phase != ROOM_IDLE)
    {
        for (i = 2; i < obj->entryCount; i++)
            obj_ride_platform(obj->entries[i], obj->entries);
        obj_update_entities(obj);
        process_obj_entries(obj);
        for (i = 0; i < 2; i++)
            obj_ride_platform(obj->entries[i], obj->entries);
        if (obj->backApproaches)
            bros_start_tool_technique(obj);
        else
        {
            switch (obj->front->u.bro.button->actionSet)
            {
            case ACTIONS_HIGH_JUMP:
                bros_step_high_jump(obj);
                break;
            case ACTIONS_SPIN_JUMP:
                bros_step_spin_jump(obj);
                break;
            case ACTIONS_WATER:
                bros_step_water(obj);
                break;
            case ACTIONS_UNDERGROUND:
            case ACTIONS_UNDERGROUND_TALK:
                bros_step_bury(obj);
                break;
            case ACTIONS_BARREL:
                bros_step_barrel(obj);
                break;
            case ACTIONS_BARREL_RIDE:
                bros_step_barrel_ride(obj);
                break;
            case ACTIONS_MINI:
                bros_step_mini(obj);
                break;
            case ACTIONS_DASH:
                bros_step_dash(obj);
                break;
            case ACTIONS_SYNC:
                bros_step_sync(obj);
                break;
            case ACTIONS_SQUASH_LUIGI:
            case ACTIONS_SQUASH_MARIO:
                bros_step_squash(obj);
                break;
            case ACTIONS_BURN_LUIGI:
            case ACTIONS_ZAP_MARIO:
                bros_step_burn(obj);
                break;
            case ACTIONS_SURF_READY:
            case ACTIONS_SURF:
                bros_step_surf(obj);
                break;
            }
        }
        if (obj->phase <= ROOM_PLAY && (!obj->suspended && !obj->noContacts))
        {
            bro_update_contacts(obj, obj->front, 0);
            bro_update_contacts(obj, obj->back, 0);
        }
        else
        {
            bro_restore_action_set(obj->front);
            bro_restore_action_set(obj->back);
        }
    }
}

/* Ends what the bros do together and has them stand up normally. Phase 0 does it for every technique, phase
 * 1 only for mini Mario. With `unstick` the one behind is put onto the other's spot if he is stuck in
 * something there. */
void bros_end_pair_move(struct Room *pair, u32 phase, u32 snapStuck)
{
    if (phase == 1)
    {
        if (pair->pairMove != PAIR_MOVE_MINI)
            return;
        pair->fastMoves = 1;
        pair->front->u.bro.busy = 1;
        pair->back->u.bro.busy = 1;
        if (pair->back->action > BRO_MINI_HAND_BACK)
            return;
        if (snapStuck != 0 && bro_is_stuck(pair, pair->back))
        {
            pair->back->posX = pair->front->posX;
            pair->back->posY = pair->front->posY;
            pair->back->posZ = pair->front->posZ;
            pair->back->zOffset = pair->front->zOffset;
            pair->back->prev.posX = pair->front->prev.posX;
            pair->back->prev.posY = pair->front->prev.posY;
            pair->back->prev.posZ = pair->front->prev.posZ;
            pair->back->prev.zOffset = pair->front->prev.zOffset;
        }
        bros_start_resize(pair);
        return;
    }
    if (pair->pairMove == PAIR_MOVE_MINI)
        return;
    if (pair->front->u.bro.button->actionSet <= ACTIONS_LOOK)
        return;
    pair->fastMoves = 1;
    pair->front->u.bro.busy = 1;
    pair->back->u.bro.busy = 1;
    switch (pair->pairMove)
    {
    case PAIR_MOVE_NONE:
    case PAIR_MOVE_MINI:
        break;
    case PAIR_MOVE_WATER:
        if (!pair->front->u.bro.joined)
            bro_start_spit_out(pair, pair->front);
        break;
    case PAIR_MOVE_UNDERGROUND:
        if (snapStuck != 0 && bro_is_stuck(pair, pair->back))
        {
            pair->back->posX = pair->front->posX;
            pair->back->posY = pair->front->posY;
            pair->back->posZ = pair->front->posZ;
            pair->back->zOffset = pair->front->zOffset;
            pair->back->prev.posX = pair->front->prev.posX;
            pair->back->prev.posY = pair->front->prev.posY;
            pair->back->prev.posZ = pair->front->prev.posZ;
            pair->back->prev.zOffset = pair->front->prev.zOffset;
        }
        if (!((pair->entries[1]->action >= BRO_BURIED_JUMP_ON_UP &&
               pair->entries[1]->action <= BRO_BURIED_JUMP_OFF_DOWN) ||
              (pair->entries[1]->action >= BRO_BURY_SWING && pair->entries[1]->action <= BRO_BURY_BACK)))
            bro_dig_out(pair, pair->entries[1]);
        if (pair->entries[0]->active)
        {
            if (pair->entries[0]->action >= BRO_HAMMER_SWING &&
                pair->entries[0]->action <= BRO_HAMMER_HIT_LOW)
                bro_end_hammer(pair->entries[0]);
            else if (pair->entries[0]->action >= BRO_HAND_CHARGE &&
                     pair->entries[0]->action <= BRO_HAND_FLAME)
                bro_end_hand(pair->entries[0]);
        }
        break;
    case PAIR_MOVE_BARREL:
        if (pair->front->action < BRO_BARREL_SWING || pair->front->action > BRO_BARREL_BACK)
        {
            if (pair->front->u.bro.button->actionSet == ACTIONS_BARREL_RIDE)
                bros_start_barrel_dismount(pair);
            else
                bro_break_barrel(pair, pair->entries[1]);
        }
        break;
    case PAIR_MOVE_DASH:
    case PAIR_MOVE_SYNC:
        sound_stop_song(0x157);
        sound_stop_song(0x87);
        sound_stop_song(0xDB);
        sound_stop_song(0xDA);
        sound_stop_song(0xDA);
        break;
    }
}

extern const s16 gProbeOffsets083a1288[];
extern const u8 gFrameMaskTable[];

/* Works out what the bros cannot do now, from where the one behind stands and from the tiles there, and
 * blocks the buttons for it. A button that has just been blocked or freed gets its icon redrawn. */
void bros_check_buttons(struct Room *obj)
{
    s32 probeLevelA;
    s32 probeLevelB;
    s32 probeLevelC;
    struct MapTile *tile;
    u32 probe;
    u8 blockedBy;

    if (obj->front->u.bro.joined)
        return;
    if (obj_compare_depth(obj->front, obj->back) != 0 || obj->front->slopeDir || obj->back->slopeDir)
        obj->back->u.bro.button->blockReasons |= 0x60;
    if (obj_compare_depth(obj->front, obj->back) != 0 &&
        obj->front->posZ + obj->front->zOffset != obj->back->posZ + obj->back->zOffset)
        obj->back->u.bro.button->blockReasons |= 0x10;
    if (obj->front->index == 1 && obj->front->standingOn != -1)
        obj->back->u.bro.button->blockReasons |= 0x20;
    if (bro_in_mini_passage(obj->front))
        obj->back->u.bro.button->blockReasons |= 0x20;
    if (!obj->front->u.bro.underground)
    {
        if (obj->front->dir != obj->back->dir)
        {
            obj->back->u.bro.button->blockReasons |= 0x60;
        }
        else
        {
            switch (obj->front->dir)
            {
            case 0:
                if ((obj->front->posX & ~0xFF) != (obj->back->posX & ~0xFF) ||
                    (obj->front->posY & ~0xFF) + 0x1000 > (obj->back->posY & ~0xFF))
                    obj->back->u.bro.button->blockReasons |= 0x60;
                break;
            case 1:
                if ((obj->front->posX & ~0xFF) - 0xC00 < (obj->back->posX & ~0xFF) ||
                    (obj->front->posY & ~0xFF) + 0xC00 > (obj->back->posY & ~0xFF))
                    obj->back->u.bro.button->blockReasons |= 0x60;
                break;
            case 2:
                if ((obj->front->posY & ~0xFF) != (obj->back->posY & ~0xFF) ||
                    (obj->front->posX & ~0xFF) - 0x1000 < (obj->back->posX & ~0xFF))
                    obj->back->u.bro.button->blockReasons |= 0x60;
                break;
            case 3:
                if ((obj->front->posX & ~0xFF) - 0xC00 < (obj->back->posX & ~0xFF) ||
                    (obj->front->posY & ~0xFF) - 0xC00 < (obj->back->posY & ~0xFF))
                    obj->back->u.bro.button->blockReasons |= 0x60;
                break;
            case 4:
                if ((obj->front->posX & ~0xFF) != (obj->back->posX & ~0xFF) ||
                    (obj->front->posY & ~0xFF) - 0x1000 < (obj->back->posY & ~0xFF))
                    obj->back->u.bro.button->blockReasons |= 0x60;
                break;
            case 5:
                if ((obj->front->posX & ~0xFF) + 0xC00 > (obj->back->posX & ~0xFF) ||
                    (obj->front->posY & ~0xFF) - 0xC00 < (obj->back->posY & ~0xFF))
                    obj->back->u.bro.button->blockReasons |= 0x60;
                break;
            case 6:
                if ((obj->front->posY & ~0xFF) != (obj->back->posY & ~0xFF) ||
                    (obj->front->posX & ~0xFF) + 0x1000 > (obj->back->posX & ~0xFF))
                    obj->back->u.bro.button->blockReasons |= 0x60;
                break;
            case 7:
                if ((obj->front->posX & ~0xFF) + 0xC00 > (obj->back->posX & ~0xFF) ||
                    (obj->front->posY & ~0xFF) + 0xC00 > (obj->back->posY & ~0xFF))
                    obj->back->u.bro.button->blockReasons |= 0x60;
                break;
            }
        }
    }

    for (probe = 0; probe < 4; probe++)
    {
        tile = map_tile_heights(obj->map, obj->front->posX + gProbeOffsets083a1288[probe * 2],
                                obj->front->posY + gProbeOffsets083a1288[probe * 2 + 1], &probeLevelA,
                                &probeLevelB, &probeLevelC, (u8)0, (u8)(obj->front->stoppedByTiles != 0));
        if (obj->front->posZ == probeLevelA)
        {
            if (MAP_TILE_FLOOR_SLOPE(tile) > 3)
                obj->back->u.bro.button->blockReasons |= 0x60;
            if (obj->pairMove == PAIR_MOVE_NONE && obj->front->index == 1 && tile->floorSlope == 1 &&
                tile->kind == 1)
                obj->back->u.bro.button->blockReasons |= 0x20;
        }
        else if (obj->front->posZ == probeLevelC)
        {
            if (MAP_TILE_BLOCK_SHAPE(tile) >= 4 && MAP_TILE_BLOCK_SHAPE(tile) <= 6)
                obj->back->u.bro.button->blockReasons |= 0x60;
            if (obj->pairMove == PAIR_MOVE_NONE && obj->front->index == 1 && tile->kind == 1 &&
                tile->blockShape == 1)
                obj->back->u.bro.button->blockReasons |= 0x20;
        }
        else
        {
            if (obj->pairMove == PAIR_MOVE_NONE && obj->front->index == 1)
                obj->back->u.bro.button->blockReasons |= 0x20;
        }
    }

    if (obj->entering)
    {
        obj->front->u.bro.button->blocked = 0;
        obj->back->u.bro.button->blocked = 0;
    }
    else
    {
        blockedBy = gFrameMaskTable[obj->front->u.bro.button->action * 2];
        obj->front->u.bro.button->blocked = 0;
        if (blockedBy & obj->front->u.bro.button->blockReasons)
        {
            if (!obj->front->u.bro.button->prevBlocked)
                dma_copy_or_queue(obj->gfx->tiles[4]->dst + 0x1100,
                                  (void *)(0x06010FC0 + (obj->front->index << 10)), 0x80, 0x20, 0);
            obj->front->u.bro.button->blocked = 1;
        }
        blockedBy = gFrameMaskTable[obj->back->u.bro.button->action * 2 + obj->together];
        obj->back->u.bro.button->blocked = 0;
        if (blockedBy & obj->back->u.bro.button->blockReasons)
        {
            if (!obj->back->u.bro.button->prevBlocked)
                dma_copy_or_queue(obj->gfx->tiles[4]->dst + 0x1100,
                                  (void *)(0x06010FC0 + (obj->back->index << 10)), 0x80, 0x20, 0);
            obj->back->u.bro.button->blocked = 1;
        }
    }
}

/* Lets a bro run into the characters and blocks of the room: the entries from charStart (only the leading
 * one) and those from boardStart on. */
void bro_resolve_room_contacts(struct Room *obj, struct FieldObj *sub)
{
    s32 start;
    u8 *index;
    u8 value;

    if (obj->charStart != 0 && sub->u.bro.leads)
        start = obj->charStart;
    else
    {
        index = &obj->boardStart;
        value = *index;
        start = 0;
        if (value != 0)
            start = value;
    }

    if (start > 0)
    {
        OBJ_CALL(sub, resolveContacts, &obj->entries[start], obj->entryCount - start, 0);
    }
    index = &obj->barrelStart;
    if (*index != 0)
        start = *index;
    else
    {
        index = &obj->rockStart;
        if (*index != 0)
            start = *index;
        else
        {
            index = &obj->blockStart;
            if (*index != 0)
                start = *index;
            else
                start = 0;
        }
    }

    if (start > 0)
    {
        OBJ_CALL(sub, resolveContacts, &obj->entries[start], obj->entryCount - start, 0);
    }
}

/* What every technique starts with: the bro behind looks the way the other does, both lose their buttons for
 * the time. */
static inline void pair_start_begin(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    bro_restore_action_set(obj->front);
    bro_update_button(obj, obj->front, 0, 0);
    obj->orderSwitched = 0;
}

/* High jump: Mario jumps onto Luigi, who throws him up. */
void bros_start_high_jump(struct Room *obj)
{
    s32 maxHeight;
    s32 jumpHeight;

    pair_start_begin(obj);
    obj->returnX = obj->back->posX / 0x100;
    obj->returnY = obj->back->posY / 0x100;
    obj->back->posX &= ~0xFF;
    obj->back->posY &= ~0xFF;
    obj->back->prev.posX = obj->back->posX;
    obj->back->prev.posY = obj->back->posY;
    /* B snaps onto A when it is within 4 pixels. */
    if (obj->back->posX >= obj->front->posX - 0x400 && obj->back->posX <= obj->front->posX + 0x400 &&
        obj->back->posY >= obj->front->posY - 0x400 && obj->back->posY <= obj->front->posY + 0x400)
    {
        obj->back->posX = obj->front->posX;
        obj->back->posY = obj->front->posY;
    }
    obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_HIGH_JUMP;
    obj->back->action = obj->front->action = BRO_HIGH_JUMP_ON_UP;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    /* The jump is 0x20 high, more when A stands higher on a shared layer. */
    maxHeight = 0x20;
    if (obj->front->posZ > obj->back->posZ)
    {
        if (obj->front->layers & obj->back->layers)
            maxHeight = obj->front->posZ - obj->back->posZ + 0x20;
    }
    jumpHeight =
        ((obj->front->posZ + obj->front->zOffset) - (obj->back->posZ + obj->back->zOffset)) / 0x100 + 0x20;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;
    /* under water: halves the gravity and stretches the jump from 8 to 14 frames. */
    obj_jump_to_height(obj->back, jumpHeight, 0xEE >> obj->underwater, obj->walkSpeed);
    obj_start_straight_move(obj->back, 2, 0, obj->front->posX / 0x100, obj->front->posY / 0x100, 0,
                            obj->underwater ? 0xE : 8);
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* the gravity of a pair jump, halved under water */
#define PAIR_JUMP_GRAVITY 0xEE

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    bro_restore_action_set(obj->front);
    bro_update_button(obj, obj->front, 0, 0);
}

extern const s8 gHopCurveHeights[];

/* One frame of the high jump (BRO_HIGH_JUMP and on). */
void bros_step_high_jump(struct Room *obj)
{
    s32 h;
    u16 frames;
    s32 x;
    s32 y;
    s32 dy;
    u32 dir;
    u32 turn;
    s8 c;

    switch (obj->back->action)
    {
    case BRO_HIGH_JUMP_ON_UP:
    case BRO_HIGH_JUMP_ON_DOWN:
    case BRO_HIGH_JUMP_BLOCKED_UP:
    case BRO_HIGH_JUMP_BLOCKED_DOWN:
    case BRO_HIGH_JUMP_HOP_UP:
    case BRO_HIGH_JUMP_HOP_DOWN:
    case BRO_HIGH_JUMP_OFF_UP:
    case BRO_HIGH_JUMP_OFF_DOWN:
        obj_step_jump(obj->back);
        obj_step_move(obj->back, obj->entries);
        if (obj->fastMoves)
        {
            obj_step_jump(obj->back);
            obj_step_move(obj->back, obj->entries);
        }
        break;
    case BRO_HIGH_JUMP_SPRING:
    case BRO_HIGH_JUMP_MISSED:
    case BRO_HIGH_JUMP_LEAVE:
        h = gHopCurveHeights[obj->curveStep] << 8;
        obj->back->posZ = obj->front->posZ;
        obj->back->zOffset = obj->front->zOffset + h - 0x400;
        obj->front->sprite->scaleY = h / 32;
        break;
    case BRO_HIGH_JUMP_FLY_UP:
    case BRO_HIGH_JUMP_FLY_DOWN:
        front_bro_steer(obj, obj->keys);
        bro_step_motion(obj->front, obj->entries);
        break;
    }
    bro_resolve_room_contacts(obj, obj->front);
    obj_check_move_end(obj->front);
    OBJ_CALL(obj->front, stopAtTiles);
    bro_settle_on_floor(obj->front, obj->entries, 0, 0);
    if (obj->back->action >= BRO_HIGH_JUMP_FLY_UP && obj->back->action <= BRO_HIGH_JUMP_FLY_DOWN)
    {
        obj->back->onUpperFloor = obj->front->onUpperFloor;
        obj->back->heading = obj->front->heading;
        obj->back->posX = obj->front->posX;
        obj->back->posY = obj->front->posY;
        obj->back->posZ = obj->front->posZ;
        obj->back->zOffset = obj->front->zOffset + 0x1C00;
        obj->back->cellX = obj->front->cellX;
        obj->back->cellY = obj->front->cellY;
    }
    else
    {
        bro_resolve_room_contacts(obj, obj->back);
        obj_check_move_end(obj->back);
        OBJ_CALL(obj->back, stopAtTiles);
        bro_settle_on_floor(obj->back, obj->entries, 0, 0);
    }
    switch (obj->back->action)
    {
    case BRO_HIGH_JUMP_ON_UP:
        if (obj->back->speedZ < 0)
        {
            if (HIT_ABOVE(obj->back))
            {
                obj->back->action = obj->front->action = BRO_HIGH_JUMP_BLOCKED_DOWN;
                frames = obj->back->moveTime;
                obj_end_move(obj->back);
                obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0, frames);
                obj->back->state = 2;
            }
            else
            {
                obj->back->action = obj->front->action = BRO_HIGH_JUMP_ON_DOWN;
            }
        }
        if (obj->back->action == BRO_HIGH_JUMP_BLOCKED_DOWN)
            break;
        if (!(obj->back->objSides || obj->back->tileSides))
            break;
        obj->back->action = obj->front->action = BRO_HIGH_JUMP_BLOCKED_UP;
        obj_end_move(obj->back);
        break;
    case BRO_HIGH_JUMP_ON_DOWN:
        if (obj_move_running(obj->back))
            break;
        if (!bro_hits_tile(obj->back))
        {
            obj->back->action = obj->front->action = BRO_HIGH_JUMP_SPRING;
        }
        else
        {
            obj->back->action = obj->front->action = BRO_HIGH_JUMP_LEAVE;
        }
        obj->front->spriteOfsY = 0xFF;
        obj->back->shadowKind = 0;
        obj->curveStep = 0;
        obj->back->heading = obj->front->heading;
        obj->back->dir = obj->front->dir;
        obj->back->onUpperFloor = obj->front->onUpperFloor;
        obj->back->posX = obj->front->posX;
        obj->back->posY = obj->front->posY;
        break;
    case BRO_HIGH_JUMP_SPRING:
        if (obj->fastMoves || room_test_keys(obj, 0) || HIT_ABOVE(obj->back))
        {
            obj->back->action = obj->front->action = BRO_HIGH_JUMP_LEAVE;
        }
        else if (room_test_keys(obj, 1))
        {
            if ((u8)(obj->curveStep - 4) <= 0x11)
            {
                u16 zero;

                obj->back->zOffset = obj->front->zOffset + 0x1C00;
                zero = 0;
                obj->front->sprite->scaleY = 0x100;
                obj->front->spriteOfsY = zero;
                obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
                obj->front->posX &= 0xFFFFFF00;
                obj->front->posY &= 0xFFFFFF00;
                obj->front->prev.posX = obj->front->posX;
                obj->front->prev.posY = obj->front->posY;
                if (obj->underwater)
                {
                    obj_jump_at_speed(obj->front, 0x3E8, 0x20, -1);
                    obj->front->moveSpeed = 0x80;
                }
                else
                {
                    obj_jump_at_speed(obj->front, 0x75E, 0x75, -1);
                    obj->front->moveSpeed = 0x100;
                }
                obj->front->boxHeight = obj->front->boxHeight + obj->back->boxHeight - 0x800;
                obj->front->tileBoxHeight = obj->front->tileBoxHeight + obj->back->tileBoxHeight - 0x800;
                obj->front->sprite->scaleX = 0x100;
                obj->back->action = obj->front->action = BRO_HIGH_JUMP_FLY_UP;
                play_sound(0xAC, -1);
            }
            else
            {
                obj->back->action = obj->front->action = BRO_HIGH_JUMP_MISSED;
            }
        }
    case BRO_HIGH_JUMP_MISSED:
    case BRO_HIGH_JUMP_LEAVE:
        if ((u8)++obj->curveStep != 0x19)
            break;
        if (obj->back->action == BRO_HIGH_JUMP_LEAVE)
        {
            obj_jump_to_height(obj->back, 4, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
            obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0,
                                    obj->underwater ? 16 : 10);
            obj->front->spriteOfsY = 0;
            obj->back->shadowKind = 1;
            obj->back->state = 2;
            obj->back->action = obj->front->action = BRO_HIGH_JUMP_OFF_UP;
            play_sound(0x2B, -1);
        }
        else
        {
            if (obj->underwater)
                obj_jump_at_speed(obj->back, 0x387, 0x35, -1);
            else
                obj_jump_at_speed(obj->back, 0x52C, 0x75, -1);
            obj->back->action = obj->front->action = BRO_HIGH_JUMP_HOP_UP;
            play_sound(0x2B, -1);
        }
        break;
    case BRO_HIGH_JUMP_HOP_UP:
        if (obj->back->speedZ > 0)
            break;
        obj->back->action = obj->front->action = BRO_HIGH_JUMP_HOP_DOWN;
        break;
    case BRO_HIGH_JUMP_HOP_DOWN:

        if (obj->back->zOffset > obj->front->zOffset + 0x1C00)
            break;
        obj->back->action = obj->front->action = BRO_HIGH_JUMP_SPRING;
        obj->curveStep = 0;
        break;
    case BRO_HIGH_JUMP_FLY_UP:
        if (HIT_ABOVE(obj->back))
        {
            obj->front->zOffset = obj->back->zOffset - 0x1C00;
            obj->front->speedZ = -obj->front->speedZ;
        }
        if (obj->front->speedZ < 0)
        {
            obj->back->action = obj->front->action = BRO_HIGH_JUMP_FLY_DOWN;
        }
    case BRO_HIGH_JUMP_FLY_DOWN:
        if (obj->front->jumpFrame != -1)
            break;
        c = obj->front->standingOn;

        if (c != -1 && obj->entries[c]->type == 3)
            break;
        obj->front->posX &= 0xFFFFFF00;
        obj->front->posY &= 0xFFFFFF00;
        obj->back->posX &= 0xFFFFFF00;
        obj->back->posY &= 0xFFFFFF00;
        x = obj->back->posX / 0x100 + gDirVectors[(dir = obj->back->dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = obj->back->posY / 0x100 + (obj->front->u.bro.slowdown ? dy / 32 : dy / 16);
        obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
        {
            struct FieldObj *b = obj->back;

            b->speedY = 0;
            b->speedX = 0;
        }
        {
            struct FieldObj *a = obj->front;

            a->speedY = 0;
            a->speedX = 0;
        }
        obj->front->moveSpeed = obj->walkSpeed;
        obj_jump_to_height(obj->back, 4, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
        obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, x, y, 0, obj->underwater ? 14 : 8);
        obj->back->shadowKind = 1;
        obj->back->state = 2;
        obj->front->boxHeight = obj->front->boxHeight - obj->back->boxHeight + 0x800;
        obj->front->tileBoxHeight = obj->front->tileBoxHeight - obj->back->tileBoxHeight + 0x800;
        obj->back->linkIndex = obj->front->linkIndex;
        obj->back->action = obj->front->action = BRO_HIGH_JUMP_OFF_UP;
        play_sound(0x2B, -1);
        break;
    case BRO_HIGH_JUMP_BLOCKED_UP:
        if (obj->back->speedZ < 0)
        {
            obj_end_move(obj->back);
            obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0,
                                    obj->underwater ? 14 : 8);
            obj->back->state = 2;
        case BRO_HIGH_JUMP_OFF_UP:
            if (obj->back->speedZ < 0)
            {
                obj->back->action++;
                obj->front->action++;
            }
        case BRO_HIGH_JUMP_BLOCKED_DOWN:
        case BRO_HIGH_JUMP_OFF_DOWN:
        }
        if (!obj->orderSwitched && obj_compare_depth(obj->back, obj->front))
        {
            obj->back->posX = obj->back->prev.posX & 0xFFFFFF00;
            obj->back->posY = obj->back->prev.posY & 0xFFFFFF00;
            obj->back->zOffset += obj->back->posZ;
            obj->back->posZ = obj->back->prev.posZ;
            obj->back->zOffset -= obj->back->posZ;
            obj_end_move(obj->back);
            obj->back->linkIndex = obj->back->u.bro.prevLinkIndex;
            obj->orderSwitched = 1;
        }
        if (obj->back->jumpFrame != -1)
            break;
        turn = 0;
        if ((obj->back)->action == BRO_HIGH_JUMP_OFF_DOWN)
            turn = 1;
        {
            u8 *bState = (u8 *)(obj->back)->u.bro.button;
            s32 zero;

            obj->front->u.bro.button->actionSet = zero = 0;
            *bState = zero;
            obj->back->action = obj->front->action = zero;
        }
        obj->back->u.bro.joined = obj->front->u.bro.joined = 0;
        obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
        obj->back->state = 3;
        obj_end_move(obj->back);
        obj->back->heading = obj->back->dir << 5;
        obj->inAction = 0;
        if (turn)
            bros_line_up(obj, 0);
        break;
    }
}

/* Luigi jumps onto Mario to press the water out of him. */
void bros_start_spray(struct Room *obj)
{
    pair_start_begin(obj);
    obj->returnX = obj->back->posX / 0x100;
    obj->returnY = obj->back->posY / 0x100;
    obj->back->action = obj->front->action = BRO_SPRAY_ON_UP;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj_jump_to_height(obj->back, (obj->front->posZ - obj->back->posZ) / 0x100 + 32,
                       PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
    obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->front->posX / 0x100, obj->front->posY / 0x100,
                            0, obj->underwater ? 16 : 10);
    {
        struct FieldObj *a;
        struct Sprite *aSprite;
        struct Sprite *bSprite;
        u8 value;

        a = obj->front;
        aSprite = a->sprite;
        bSprite = obj->back->sprite;
        value = obj->animSpeed;
        obj->back->animSpeed = bSprite->animSpeed = value;
        a->animSpeed = aSprite->animSpeed = value;
    }
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

/* Luigi hits Mario with the hammer so that he spits the water out. */
void bros_start_spit(struct Room *obj)
{
    pair_start_anim(obj);
    obj->back->shadowOnGround = 1;
    obj->back->action = obj->front->action = BRO_SPIT_SWING;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj->back->airborne = 1;
    obj->back->u.bro.onTileCorners = 0;
    obj->back->state = 4;
    bro_set_sprite(obj->back, 0x103F);
    obj_jump_to_height(obj->back, 16, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
    {
        struct FieldObj *a;
        struct Sprite *aSprite;
        struct Sprite *bSprite;
        u8 value;

        a = obj->front;
        aSprite = a->sprite;
        bSprite = obj->back->sprite;
        value = obj->animSpeed;
        obj->back->animSpeed = bSprite->animSpeed = value;
        a->animSpeed = aSprite->animSpeed = value;
    }
    obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->inAction = 1;
    play_sound(0x3C, -1);
}

/* Mario spits everything out because he has had enough, or because something else begins. */
void bros_start_spit_out(struct Room *obj)
{
    pair_start_anim(obj);
    obj->back->action = obj->front->action = BRO_SPIT_ALL;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj->back->state = 4;
    bro_set_sprite(obj->back, 0x1041);
    obj->front->state = 4;
    bro_set_sprite(obj->front, 0x1030);
    {
        struct FieldObj *a;
        struct Sprite *aSprite;
        struct Sprite *bSprite;
        u8 value;

        a = obj->front;
        aSprite = a->sprite;
        bSprite = obj->back->sprite;
        value = obj->animSpeed;
        obj->back->animSpeed = bSprite->animSpeed = value;
        a->animSpeed = aSprite->animSpeed = value;
    }
    shot_start(obj->shots[0], 4, obj->front, 0);
    obj->timer = 70;
    obj->inAction = 1;
    play_sound(0x56, -1);
}

/* The same for one bro on his own. */
void bro_start_spit_out(struct Room *pair, struct FieldObj *sub)
{
    bros_stop(pair, 1, 1);
    sub->action = BRO_SPIT_ALL;
    sub->u.bro.busy = 1;
    sub->spriteOfsY = 0;
    sub->state = 4;
    bro_set_sprite(sub, 0x1030);
    sub->animSpeed = sub->sprite->animSpeed = pair->animSpeed;
    shot_start(pair->shots[0], 4, pair->front, 0);
    sub->u.bro.counter = 70;
    pair->inAction = 1;
    play_sound(0x56, -1);
}

/* For the scripts: what comes out of the bros' shot now. 0 nothing, 1 only the action runs, 2-4 by the kind
 * of the first shot that flies. */
u32 bros_shot_state(struct Room *pair)
{
    s32 slot;

    for (slot = 0; slot < 8; slot++)
    {
        if (pair->shots[slot]->active)
            return pair->shots[slot]->kind == 2 ? 2 : pair->shots[slot]->kind == 3 ? 3 : 4;
    }
    return pair->pairMove == PAIR_MOVE_WATER;
}

extern const u16 gSpriteAnimTable2e3a[];
extern const u16 gStepTable2e3a[];

/* One frame of drinking, spraying and spitting (BRO_SPRAY to BRO_SPIT_OUT). */
void bros_step_water(struct Room *obj)
{
    s32 h;
    u32 turn;

    if (obj->back->action == BRO_SPIT_ALL)
    {
        if (--obj->timer != 0)
            return;
        {
            struct BroButtonState *slotB = obj->back->u.bro.button;

            obj->front->u.bro.button->actionSet = ACTIONS_NORMAL;
            slotB->actionSet = ACTIONS_NORMAL;
        }
        obj->back->action = obj->front->action = ACTION_STAND;
        {
            struct FieldObj *b = obj->back;
            struct FieldObj *a = obj->front;

            b->moveSpeed = a->moveSpeed = obj->walkSpeed;
            b->walkSpeed = a->walkSpeed = obj->walkSpeed;
        }
        obj->back->u.bro.joined = obj->front->u.bro.joined = 0;
        obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
        obj->front->u.bro.waterFilled = 0;
        obj->pairMove = PAIR_MOVE_NONE;
        obj->maySwitch = 1;
        obj->inAction = 0;
        obj->back->state = 3;
        bro_set_sprite(obj->back, 0x1002);
        obj->front->state = 3;
        bro_set_sprite(obj->front, 0x1001);
        obj->front->u.bro.button->listPos[0] = obj->front->u.bro.button->savedPos[0];
        obj->front->u.bro.button->savedPos[0] = 0xFF;
        bro_update_button(obj, obj->front, 0, 0);
        shot_end(obj->shots[0]);
        bros_line_up(obj, 0);
        return;
    }
    if (obj->back->action >= BRO_SPIT_SWING && obj->back->action <= BRO_SPIT_BACK)
    {
        obj_check_move_end(obj->front);
        switch (obj->back->action)
        {
        case BRO_SPIT_SWING:
            obj_step_jump(obj->back);
            if (obj->fastMoves)
                obj_step_jump(obj->back);
            if (!obj->noCombos)
            {
                if (obj->back->posZ + obj->back->zOffset < obj->front->posZ + obj->front->zOffset)
                    obj->back->zOffset = obj->front->posZ + obj->front->zOffset - obj->back->posZ;
            }

            if (obj->back->sprite->frameTime <= (u32)obj->animSpeed)
            {
                obj->front->sprite->scaleY = gSpriteAnimTable2e3a[obj->back->sprite->frame];
                if (obj->back->sprite->frame == 4)
                {
                    obj->waterShots--;
                    shot_start(obj->shots[obj->waterShots], 3, obj->front, 0);
                    play_sound(0x57, -1);
                }
            }
            if (!obj->back->sprite->flags.bits.animDone)
                return;
            obj->timer = 0x14;

            obj_load_record(obj->back->sprite, obj->back->sprite->anim + 5, 0, NULL, 0);
            obj->back->action = obj->front->action = BRO_SPIT_PAUSE;
            return;
        case BRO_SPIT_PAUSE:
            if ((obj->timer -= 1 << obj->fastMoves) > 0)
                return;
            obj->timer = 0;
            obj->front->sprite->scaleY = 0x100;
            obj->back->state = 3;
            bro_set_sprite(obj->back, 0x1002);
            if (!obj->noCombos)
                obj_start_straight_move(obj->back, MOVE_BY_SPEED, 0, obj->front->posX / 0x100,
                                        obj->front->posY / 0x100, obj->front->posZ / 0x100, obj->walkSpeed);
            obj->back->action = obj->front->action = BRO_SPIT_BACK;
            obj->back->shadowOnGround = 0;
            if (obj->waterShots != 0)
                return;
            bro_set_sprite(obj->front, 0x1001);
            obj->front->sprite->scaleY = 0x100;
            return;
        case BRO_SPIT_BACK:
            if ((bro_is_stuck(obj, obj->back) == 0 && obj->back->zOffset == 0) ||
                obj_move_running(obj->back) == 0)
            {
                if (obj_move_running(obj->back) == 1)
                {
                    obj->back->posX &= 0xFFFFFF00;
                    obj->back->posY &= 0xFFFFFF00;
                }
                obj_end_move(obj->back);
                obj->back->action = obj->front->action = ACTION_STAND;
                obj->back->u.bro.joined = obj->front->u.bro.joined = 0;
                obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
                obj->back->airborne = 0;
                obj->back->followsFloor = 1;
                obj->back->u.bro.onTileCorners = 0;
                bros_line_up(obj, 0);
                obj->inAction = 0;
                if (obj->waterShots == 0)
                {
                    {
                        struct BroButtonState *slotB = obj->back->u.bro.button;

                        obj->front->u.bro.button->actionSet = ACTIONS_NORMAL;
                        slotB->actionSet = ACTIONS_NORMAL;
                    }
                    {
                        struct FieldObj *b = obj->back;
                        struct FieldObj *a = obj->front;

                        b->savedMoveSpeed = a->savedMoveSpeed = obj->walkSpeed;
                        b->moveSpeed = a->moveSpeed = obj->walkSpeed;
                        b->walkSpeed = a->walkSpeed = obj->walkSpeed;
                    }
                    obj->front->u.bro.waterFilled = 0;
                    obj->front->u.bro.button->listPos[0] = obj->front->u.bro.button->savedPos[0];
                    obj->front->u.bro.button->savedPos[0] = 0xFF;
                    bro_update_button(obj, obj->front, 0, 0);
                    obj->maySwitch = 1;
                    obj->pairMove = PAIR_MOVE_NONE;
                }
                else if (obj->fastMoves)
                    bro_start_spit_out(obj, obj->front);
            }
            else
            {
                obj_step_move(obj->back, obj->entries);
                obj_check_move_end(obj->back);
                bro_settle_on_floor(obj->back, obj->entries, 0, 0);
            }
            return;
        }
        return;
    }
    switch (obj->back->action)
    {
    case BRO_SPRAY_ON_UP:
    case BRO_SPRAY_ON_DOWN:
    case BRO_SPRAY_BLOCKED_UP:
    case BRO_SPRAY_BLOCKED_DOWN:
    case BRO_SPRAY_OFF_UP:
    case BRO_SPRAY_OFF_DOWN:
        obj_step_jump(obj->back);
        obj_step_move(obj->back, obj->entries);
        if (obj->fastMoves)
        {
            obj_step_jump(obj->back);
            obj_step_move(obj->back, obj->entries);
        }
        break;
    case BRO_SPRAY_PRESS:
        obj->curveStep--;
        obj->timer--;
        if (obj->curveStep >= 0)
        {
            h = gStepTable2e3a[(8 - obj->curveStep) * 2] << 8;
            obj->back->zOffset = h - 0x400;
            obj->front->sprite->scaleY = h / 32;
            obj->front->sprite->scaleX = gStepTable2e3a[(8 - obj->curveStep) * 2 + 1];
        }
        break;
    case BRO_SPRAY_OUT:
        obj->timer--;
        break;
    case BRO_SPRAY_STRETCH:
        obj->curveStep++;
        h = gStepTable2e3a[(8 - obj->curveStep) * 2] << 8;
        obj->back->zOffset = h - 0x400;
        obj->front->sprite->scaleY = h / 32;
        obj->front->sprite->scaleX = gStepTable2e3a[(8 - obj->curveStep) * 2 + 1];
        break;
    }
    bro_resolve_room_contacts(obj, obj->front);
    obj_check_move_end(obj->front);
    OBJ_CALL(obj->front, stopAtTiles);
    bro_settle_on_floor(obj->front, obj->entries, 0, 0);
    bro_resolve_room_contacts(obj, obj->back);
    obj_check_move_end(obj->back);
    OBJ_CALL(obj->back, stopAtTiles);
    bro_settle_on_floor(obj->back, obj->entries, 0, 0);
    switch (obj->back->action)
    {
    case BRO_SPRAY_ON_UP:
        if (obj->back->speedZ < 0)
        {
            if (HIT_ABOVE(obj->back))
            {
                u16 frames;

                obj->back->action = obj->front->action = BRO_SPRAY_BLOCKED_DOWN;
                frames = obj->back->moveTime;
                obj_end_move(obj->back);
                obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0, frames);
                obj->back->state = 2;
            }
            else
            {
                obj->back->action = obj->front->action = BRO_SPRAY_ON_DOWN;
            }
        }
        if (obj->back->action == BRO_SPRAY_BLOCKED_DOWN)
            break;
        if (!(obj->back->objSides || obj->back->tileSides))
            break;
        obj->back->action = obj->front->action = BRO_SPRAY_BLOCKED_UP;
        obj_end_move(obj->back);
        break;
    case BRO_SPRAY_ON_DOWN:
        if (obj_move_running(obj->back))
            break;
        obj->back->action = obj->front->action = BRO_SPRAY_PRESS;
        obj->curveStep = 8;
        obj->back->heading = obj->front->heading;
        obj->back->dir = obj->front->dir;
        obj->soundTimer = 4;
        break;
    case BRO_SPRAY_PRESS:
        if (--obj->soundTimer == 0)
            play_sound(0x56, -1);
        if (obj->curveStep >= 0)
            break;
        obj->back->action = obj->front->action = BRO_SPRAY_OUT;
        obj->waterShots = 0;
        obj->timer = 0x3C;
        break;
    case BRO_SPRAY_OUT:
        if (obj->timer < 0)
        {
            obj->maySwitch = 1;
            bro_set_sprite(obj->front, 0x1001);
            obj->front->spriteKind = 0x1001;
            obj->front->idOverridden = 0;
            obj->front->stateChanged = 0;
            obj->back->action = obj->front->action = BRO_SPRAY_STRETCH;
            break;
        }
        shot_start(obj->shots[obj->waterShots], 2, obj->front, obj->timer / 4);
        obj->waterShots++;
        break;
    case BRO_SPRAY_STRETCH:
        if (obj->curveStep != 8)
            break;
        obj_jump_to_height(obj->back, 4, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
        obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0,
                                obj->underwater ? 16 : 10);
        obj->back->state = 2;
        obj->back->action = obj->front->action = BRO_SPRAY_OFF_UP;
        break;
    case BRO_SPRAY_BLOCKED_UP:
        if (obj->back->speedZ < 0)
        {
            obj_end_move(obj->back);
            obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0,
                                    obj->underwater ? 14 : 8);
            obj->back->state = 2;
        case BRO_SPRAY_OFF_UP:
            if (obj->back->speedZ < 0)
            {
                obj->back->action++;
                obj->front->action++;
            }
        case BRO_SPRAY_BLOCKED_DOWN:
        case BRO_SPRAY_OFF_DOWN:
        }
        if (!obj->orderSwitched && obj_compare_depth(obj->back, obj->front))
        {
            obj->back->posX = obj->back->prev.posX;
            obj->back->posY = obj->back->prev.posY;
            obj->back->posZ = obj->back->prev.posZ;
            obj->back->zOffset = obj->back->prev.zOffset;
            obj_end_move(obj->back);
            obj->orderSwitched = 1;
        }
        if (obj->back->jumpFrame != -1)
            break;
        if (obj->back->action == BRO_SPRAY_OFF_DOWN)
        {
            {
                struct BroButtonState *slotB = obj->back->u.bro.button;

                obj->front->u.bro.button->actionSet = ACTIONS_NORMAL;
                slotB->actionSet = ACTIONS_NORMAL;
            }
            {
                struct FieldObj *b = obj->back;
                struct FieldObj *a = obj->front;

                b->moveSpeed = a->moveSpeed = obj->walkSpeed;
                b->walkSpeed = a->walkSpeed = obj->walkSpeed;
            }
            obj->front->u.bro.waterFilled = 0;
            obj->front->u.bro.button->listPos[0] = obj->front->u.bro.button->savedPos[0];
            obj->front->u.bro.button->savedPos[0] = 0xFF;
            bro_update_button(obj, obj->front, 0, 0);
            obj->waterShots = 0;
            obj->pairMove = PAIR_MOVE_NONE;
            turn = 1;
        }
        else
            turn = 0;
        obj->back->action = obj->front->action = ACTION_STAND;
        obj->back->u.bro.joined = obj->front->u.bro.joined = 0;
        obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
        obj->back->state = 3;
        obj_end_move(obj->back);
        obj->back->heading = obj->back->dir << 5;
        obj->inAction = 0;
        if (turn)
            bros_line_up(obj, 0);
        if (obj->fastMoves)
            bro_start_spit_out(obj, obj->front);
        break;
    }
}

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct Room *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        bro_restore_action_set(obj->front);
        bro_update_button(obj, obj->front, 0, 0);
    }
    if ((which & 2) != 0)
    {
        bro_restore_action_set(obj->back);
        bro_update_button(obj, obj->back, obj->together, 0);
    }
}

/* The entry that the slot byte of a sub object selects. */
static inline struct FieldObj *pair_slot_entry(struct Room *obj, struct FieldObj *sub)
{
    return obj->entries[sub->u.bro.contactIndex];
}

/* Spin jump: Luigi jumps over to Mario and whirls him around. */
void bros_start_spin_jump(struct Room *obj)
{
    s32 maxHeight;
    s32 jumpHeight;

    bros_stop(obj, 1, 1);
    pair_shift_advance(obj, 1);
    obj->orderSwitched = 0;
    obj->returnX = obj->back->posX / 0x100;
    obj->returnY = obj->back->posY / 0x100;
    obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_SPIN_JUMP;
    obj->back->action = obj->front->action = BRO_SPIN_ON_UP;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj->spinPad = 0;
    obj->savedDir = obj->front->dir;

    maxHeight = 0x24;
    if (obj->front->posZ + obj->front->zOffset > obj->back->posZ + obj->back->zOffset)
    {
        /* the layers the object stands on */
        if (obj->front->layers & obj->back->layers)
            maxHeight = obj->front->posZ - obj->back->posZ + 0x24;
    }
    jumpHeight =
        ((obj->front->posZ + obj->front->zOffset) - (obj->back->posZ + obj->back->zOffset)) / 0x100 + 0x24;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    obj_jump_to_height(obj->back, jumpHeight, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
    obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->front->posX / 0x100, obj->front->posY / 0x100,
                            0, obj->underwater ? 0xE : 8);
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

/* While the bros spin low enough over the peg they touch they go on turning on it. */
void bros_spin_onto_peg(struct Room *obj)
{
    struct FieldObj *entry;
    s32 heightA;
    s32 entryHeight;
    s32 reach;

    if (obj->front->action != BRO_SPIN_FLY && obj->front->action != BRO_SPIN_FROM_PEG)
        return;
    heightA = (obj->front->posZ + obj->front->zOffset) / 0x100;
    entry = pair_slot_entry(obj, obj->front);
    entryHeight = entry->posZ + entry->zOffset;
    if (entryHeight < 0)
        entryHeight += 0xFF;
    entryHeight >>= 8;
    reach = heightA + 8;
    if (reach < entryHeight)
        return; /* the entry is more than 8 pixels above A */
    if (reach - 0x10 > entryHeight)
        return; /* A is more than 8 pixels above the entry */
    obj->back->action = obj->front->action = BRO_SPIN_TO_PEG;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    /* A moves to the entry's x/y, keeping its own height */
    entry = pair_slot_entry(obj, obj->front);
    obj_start_straight_move(obj->front, MOVE_BY_SPEED, 0, entry->posX / 0x100, entry->posY / 0x100,
                            (obj->front->posZ + obj->front->zOffset) / 0x100, 0);
    obj->iconsForce = 1;
    obj->front->stoppedByObjs = 1;
    obj->front->autoPriority = 0;
    /* A takes the entry's base layer, B the layer the entry is drawn on */
    {
        struct Sprite *sprite = obj->front->sprite;
        sprite->priority.bits.prio0 = sprite->priority.bits.prio1 =
            pair_slot_entry(obj, obj->front)->sprite->priority.bits.prio1;
    }
    obj->back->autoPriority = 0;
    {
        struct Sprite *sprite = obj->back->sprite;
        sprite->priority.bits.prio0 = sprite->priority.bits.prio1 =
            pair_slot_entry(obj, obj->front)->sprite->priority.bits.prio0;
    }
    sound_stop_song(0x5D);
    play_sound(0x8E, -1);
}

/* A whirlwind takes the spinning bros up; it carries them 0x60 pixels high. */
void bros_spin_into_whirl(struct Room *obj)
{
    struct FieldObj *entry;
    s32 slot;

    if ((obj->front->action < BRO_SPIN_READY || obj->front->action > BRO_SPIN_FALL) &&
        obj->front->action != BRO_SPIN_WHIRL_GLIDE)
        return;
    slot = obj->front->u.bro.contactIndex;
    entry = obj->entries[slot];
    obj->spinEntry = slot;
    obj->spinZ = entry->posZ + entry->zOffset + 0x6000;
    obj->back->action = obj->front->action = BRO_SPIN_TO_WHIRL;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    /* A moves to the entry's x/y, keeping its own height */
    obj_start_straight_move(obj->front, 1, 0, entry->posX / 0x100, entry->posY / 0x100,
                            (obj->front->posZ + obj->front->zOffset) / 0x100, 0);
    obj->iconsForce = 1;
    obj->spinTimer = 2;
    obj->front->stoppedByObjs = 1;
    obj->front->autoPriority = 0;
    /* A and B are drawn on the entry's layer */
    obj->front->sprite->priority.bits.prio0 = obj->front->sprite->priority.bits.prio1 =
        entry->sprite->priority.bits.prio1;
    obj->back->autoPriority = 0;
    obj->back->sprite->priority.bits.prio0 = obj->back->sprite->priority.bits.prio1 =
        entry->sprite->priority.bits.prio1;
    /* and the entry one layer below */
    entry->sprite->priority.bits.prio0 = entry->sprite->priority.bits.prio1 - 1;
    entry->autoPriority = 0;
    obj->front->followsFloor = 0;
    obj->back->state = obj->front->state = 2;
}
