/* Puts the bros into a technique without its beginning (when a room is entered with it) and updates them
 * while they just walk. */

#include "global.h"
#include "struct/room.h"
#include "struct/stack_arg.h"
#include "field/obj_flags.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/pair_sub_actions.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "scene/entity_update.h"
#include "scene/pair_frame.h"
#include "scene/scene_sprites.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "field/obj_child_forward.h"
#include "field/obj_tile_collide.h"
#include "struct/sys.h"
#include "globals.h"
#include "struct/party.h"
#include "struct/bro_button.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_sprite.h"

/* Gives the bro's button a new set of actions; while he can talk or look at something, the new one comes next. */
#define BRO_SET_NEXT_ACTIONS(slot, set)                                         \
    if ((slot)->actionSet == ACTIONS_TALK || (slot)->actionSet == ACTIONS_LOOK) \
        (slot)->nextActionSet = (set);                                          \
    else                                                                        \
        (slot)->actionSet = (set)

static inline void bro_set_speed(struct FieldObj *sub, s32 speed)
{
    sub->savedMoveSpeed = speed;
    sub->moveSpeed = speed;
    sub->walkSpeed = speed;
}

static inline void sprite_reset_scale(struct Sprite *sprite)
{
    sprite->scaleY = 0x100;
    sprite->scaleX = 0x100;
}

/* Puts both bros into the state `mode` (enum PairMove): their sprites, speeds, buttons and what they can
 * pass. PAIR_MOVE_NONE ends all of it; with `unstick` the one behind is put onto the other if he is stuck
 * there. */
void bros_set_pair_move(struct Room *obj, u32 mode, u32 unstick)
{
    struct FieldObj *mario;
    struct FieldObj *luigi;
    u32 slots;
    u32 b4;

    obj->pairMove = mode;
    b4 = obj->together;
    obj->maySwitch = b4 ^ 1;
    obj->inAction = 0;
    obj->backApproaches = 0;
    obj->front->u.bro.drawnBelowAll = 0;
    if (obj->front->index == 0)
    {
        mario = obj->front;
        luigi = obj->back;
    }
    else
    {
        luigi = obj->front;
        mario = obj->back;
    }
    obj->waterShots = 0;
    bros_stop_hand_sounds(obj);
    switch (mode)
    {
    case PAIR_MOVE_NONE:
        if (unstick != 0 && bro_is_stuck(obj, obj->back))
        {
            obj->back->posX = obj->front->posX;
            obj->back->posY = obj->front->posY;
            obj->back->posZ = obj->front->posZ;
            obj->back->zOffset = obj->front->zOffset;
            obj->back->prev.posX = obj->front->prev.posX;
            obj->back->prev.posY = obj->front->prev.posY;
            obj->back->prev.posZ = obj->front->prev.posZ;
            obj->back->prev.zOffset = obj->front->prev.zOffset;
        }
        BRO_SET_NEXT_ACTIONS(obj->front->u.bro.button, ACTIONS_NORMAL);
        {
            struct FieldObj *sub = obj->front;
            sub->savedMoveSpeed = obj->walkSpeed;
            sub->moveSpeed = obj->walkSpeed;
            sub->walkSpeed = obj->walkSpeed;
        }
        obj->front->u.bro.joined = 0;
        obj->front->u.bro.busy = 0;
        obj->front->passesHardFloor = 1;
        obj->front->passesLedges = 1;
        obj->front->airborne = 0;
        obj->front->followsFloor = 1;
        bro_set_sprite(obj->front, BRO_SPRITE_NORMAL(obj->front));
        sprite_reset_scale(obj->front->sprite);
        obj->front->shadowOnGround = 0;
        obj->front->spriteOfsY = 0;
        obj->front->u.bro.mini = 0;
        obj->front->u.bro.underground = 0;
        obj->front->u.bro.waterFilled = 0;
        obj->front->u.bro.inBarrel = 0;
        obj->front->u.bro.onlyMeetsBoards = 0;
        obj->back->u.bro.insideObj = 0;
        obj->back->u.bro.onTileCorners = 0;
        if (obj->front->u.bro.button->savedPos[0] != -1)
        {
            obj->front->u.bro.button->listPos[0] = obj->front->u.bro.button->savedPos[0];
            obj->front->u.bro.button->savedPos[0] = -1;
        }
        obj->maySwitch = 1;
        obj->resumesPairMove = 0;
        BRO_SET_NEXT_ACTIONS(obj->back->u.bro.button, ACTIONS_NORMAL);
        obj->back->u.bro.joined = 0;
        obj->back->u.bro.busy = 0;
        obj->back->airborne = 0;
        obj->back->followsFloor = 1;
        bro_set_sprite(obj->back, BRO_SPRITE_NORMAL(obj->back));
        sprite_reset_scale(obj->back->sprite);
        obj->back->shadowOnGround = 0;
        obj->back->spriteOfsY = 0;
        obj->back->u.bro.onTileCorners = 0;
        if (obj->together)
        {
            if (obj->back->u.bro.button->savedPos[0] != -1)
            {
                obj->back->u.bro.button->listPos[0] = obj->back->u.bro.button->savedPos[0];
                obj->back->u.bro.button->savedPos[0] = -1;
            }
        }
        else if (obj->back->u.bro.button->savedPos[0] != -1)
        {
            obj->back->u.bro.button->savedPosB[0] = obj->back->u.bro.button->savedPos[0];
            obj->back->u.bro.button->savedPos[0] = -1;
        }
        obj->back->u.bro.mini = 0;
        obj->back->u.bro.underground = 0;
        obj->back->u.bro.waterFilled = 0;
        obj->back->u.bro.inBarrel = 0;
        obj->back->u.bro.onlyMeetsBoards = 0;
        if (obj->together)
        {
            struct FieldObj *sub = obj->back;
            sub->savedMoveSpeed = obj->walkSpeed;
            sub->moveSpeed = obj->walkSpeed;
            sub->walkSpeed = obj->walkSpeed;
        }
        break;
    case PAIR_MOVE_WATER:
        if (mario->u.bro.exhausted)
            bro_end_exhausted(mario);
        find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &slots, 0xC);
        BRO_SET_NEXT_ACTIONS(mario->u.bro.button, ACTIONS_WATER);
        bro_set_speed(mario, 0x100 >> obj->underwater);
        mario->u.bro.mini = 0;
        mario->u.bro.waterFilled = 1;
        bro_set_sprite(mario, BRO_SPRITE_MARIO_FULL);
        if (obj->waterShots == 0)
            obj->waterShots = 3;
        if (!obj->together && obj->leftBro == 31)
            bros_join(obj, 0);
        if (mario->u.bro.button->savedPos[0] == -1)
            mario->u.bro.button->savedPos[0] = mario->u.bro.button->listPos[0];
        mario->u.bro.button->listPos[0] = 0;
        BRO_SET_NEXT_ACTIONS(luigi->u.bro.button, ACTIONS_WATER);
        luigi->u.bro.underground = 0;
        luigi->u.bro.inBarrel = 0;
        luigi->u.bro.onlyMeetsBoards = 0;
        if (obj->together)
        {
            bro_set_speed(luigi, 0x100 >> obj->underwater);
        }
        break;
    case PAIR_MOVE_MINI:
        if (mario->u.bro.exhausted)
            bro_end_exhausted(mario);
        BRO_SET_NEXT_ACTIONS(mario->u.bro.button, ACTIONS_MINI);
        bro_set_speed(mario, 0x200 >> obj->underwater);
        mario->u.bro.mini = 1;
        mario->u.bro.waterFilled = 0;
        bro_set_sprite(mario, BRO_SPRITE_MINI_MARIO);
        BRO_SET_NEXT_ACTIONS(luigi->u.bro.button, ACTIONS_MINI);
        luigi->u.bro.underground = 0;
        luigi->u.bro.inBarrel = 0;
        luigi->u.bro.onlyMeetsBoards = 0;
        if (obj->together)
        {
            bro_set_speed(luigi, 0x200 >> obj->underwater);
        }
        break;
    case PAIR_MOVE_UNDERGROUND:
        if (luigi->u.bro.exhausted)
            bro_end_exhausted(luigi);
        BRO_SET_NEXT_ACTIONS(luigi->u.bro.button, ACTIONS_UNDERGROUND);
        bro_set_speed(luigi, 0x100 >> obj->underwater);
        bro_set_sprite(luigi, BRO_SPRITE_LUIGI_BURIED);
        luigi->u.bro.underground = 1;
        luigi->u.bro.inBarrel = 0;
        luigi->airborne = 1;
        luigi->passesHardFloor = 0;
        luigi->passesLedges = 0;
        luigi->u.bro.drawnBelowAll = 1;
        luigi->u.bro.onlyMeetsBoards = 0;
        if (obj->together || luigi->u.bro.leads)
        {
            if (luigi->u.bro.button->savedPos[0] == -1)
                luigi->u.bro.button->savedPos[0] = luigi->u.bro.button->listPos[0];
        }
        else
        {
            if (luigi->u.bro.button->savedPosB[0] != -1)
                luigi->u.bro.button->savedPos[0] = luigi->u.bro.button->savedPosB[0];
            luigi->u.bro.button->savedPosB[0] = luigi->u.bro.button->listPos[0];
        }
        luigi->u.bro.button->listPos[0] = 0;
        BRO_SET_NEXT_ACTIONS(mario->u.bro.button, ACTIONS_UNDERGROUND);
        mario->u.bro.mini = 0;
        mario->u.bro.waterFilled = 0;
        if (obj->together)
        {
            bro_set_speed(mario, 0x100 >> obj->underwater);
        }
        break;
    case PAIR_MOVE_BARREL:
        if (luigi->u.bro.exhausted)
            bro_end_exhausted(luigi);
        BRO_SET_NEXT_ACTIONS(luigi->u.bro.button, ACTIONS_BARREL);
        bro_set_speed(luigi, 0x100 >> obj->underwater);
        luigi->u.bro.underground = 0;
        luigi->u.bro.inBarrel = 1;
        luigi->u.bro.onlyMeetsBoards = 1;
        bro_set_sprite(luigi, BRO_SPRITE_LUIGI_BARREL);
        if (obj->together || luigi->u.bro.leads)
        {
            if (luigi->u.bro.button->savedPos[0] == -1)
                luigi->u.bro.button->savedPos[0] = luigi->u.bro.button->listPos[0];
        }
        else
        {
            if (luigi->u.bro.button->savedPosB[0] != -1)
                luigi->u.bro.button->savedPos[0] = luigi->u.bro.button->savedPosB[0];
            luigi->u.bro.button->savedPosB[0] = luigi->u.bro.button->listPos[0];
        }
        luigi->u.bro.button->listPos[0] = 0;
        BRO_SET_NEXT_ACTIONS(mario->u.bro.button, ACTIONS_BARREL);
        mario->u.bro.mini = 0;
        mario->u.bro.waterFilled = 0;
        if (obj->together)
        {
            bro_set_speed(mario, 0x100 >> obj->underwater);
        }
        break;
    }
    obj->flying = 0;
    obj->front->action = ACTION_STAND;
    obj->front->state = 3;
    if (obj->together || obj->back->action > BRO_HAND_FLAME)
    {
        obj->back->action = ACTION_STAND;
        obj->back->state = 3;
    }
    unlink_d54(obj->front->u.bro.attached);
    unlink_d54(obj->back->u.bro.attached);
    bro_update_button(obj, obj->front, 0, 0);
    bro_update_button(obj, obj->back, obj->together, 0);
    bros_line_up(obj, 0);
}

/* How much the stairs slow the bro behind down, so that he keeps up with the one in front. */
void back_bro_update_slowdown(struct Room *pair)
{
    u8 facing;

    facing = pair->back->heading >> 5;
    if (pair->front->u.bro.slowdown != 0)
    {
        if (pair->front->slopeDir == 3)
        {
            if (pair->front->u.bro.slowdown == 1)
            {
                if (pair->back->slopeDir == 3)
                {
                    if (pair->front->jumpFrame == -1)
                    {
                        if (facing == DIR8_LEFT || facing == DIR8_RIGHT)
                            pair->back->u.bro.slowdown = 0;
                        else
                            pair->back->u.bro.slowdown = 1;
                    }
                    else if (facing == DIR8_LEFT || facing == DIR8_RIGHT)
                    {
                        pair->back->u.bro.slowdown = pair->front->u.bro.slowdown;
                    }
                    else
                        pair->back->u.bro.slowdown = pair->front->u.bro.slowdown + 1;
                }
                else
                {
                    pair->back->u.bro.slowdown = 0;
                }
            }
            else if (pair->back->slopeDir == 3)
            {
                if (facing == DIR8_LEFT || facing == DIR8_RIGHT)
                    pair->back->u.bro.slowdown = 1;
                else
                    pair->back->u.bro.slowdown = 2;
            }
            else
            {
                pair->back->u.bro.slowdown = 1;
            }
        }
        else
        {
            pair->back->u.bro.slowdown = pair->front->u.bro.slowdown;
        }
    }
    else if (pair->back->slopeDir == 3)
    {
        if (facing == DIR8_LEFT || facing == DIR8_RIGHT)
        {
            pair->back->u.bro.slowdown = pair->front->u.bro.slowdown;
        }
        else
            pair->back->u.bro.slowdown = pair->front->u.bro.slowdown + 1;
    }
    else
    {
        pair->back->u.bro.slowdown = 0;
    }
}

/* A bro with at most 1 HP bends over while he stands still. */
void bros_update_exhausted(struct Room *pair)
{
    if (pair->front->u.bro.joined ||
        (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) !=
            (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN))
    {
        if (pair->front->u.bro.exhausted)
            bro_end_exhausted(pair->front);
        if (pair->back->u.bro.exhausted)
            bro_end_exhausted(pair->back);
    }
    else
    {
        if ((!pair->front->u.bro.mini && !pair->front->u.bro.underground && !pair->front->u.bro.waterFilled &&
             !pair->front->u.bro.inBarrel) &&
            pair->front->action == ACTION_STAND && gParty->bros[pair->front->index].hp <= 1)
            bro_start_exhausted(pair->front);
        else if (pair->front->u.bro.exhausted)
            bro_end_exhausted(pair->front);
        if ((!pair->back->u.bro.mini && !pair->back->u.bro.underground && !pair->back->u.bro.waterFilled &&
             !pair->back->u.bro.inBarrel) &&
            pair->back->action == ACTION_STAND && gParty->bros[pair->back->index].hp <= 1)
            bro_start_exhausted(pair->back);
        else if (pair->back->u.bro.exhausted)
            bro_end_exhausted(pair->back);
    }
}

u8 bro_check_exit(struct Room *room, struct FieldObj *bro, ByteArg engage, u8 zoneFlag, ByteArg flag2);

/* One frame of the bros while they do nothing together: buttons, walking, following and what they touch. */
void bros_step_walking(struct Room *room)
{
    s32 locked;
    s32 i;
    s32 first;
    s32 hit;
    u8 fell;
    s32 link;
    struct FieldObj **entries;

    if (test_flag(gSaveData->roomFlags, NULL, 0x2A2))
    {
        room->front->u.bro.button->blockReasons |= BLOCK_ALL;
        room->back->u.bro.button->blockReasons |= BLOCK_ALL;
    }
    else
    {
        room->front->u.bro.button->blockReasons = 0;
        room->back->u.bro.button->blockReasons = 0;
    }
    locked = room->entering != 0;
    if (room->phase != ROOM_IDLE)
    {
        if (room->entering)
        {
            bros_step_entering(room);
            if (!room->front->u.bro.offMap)
                bro_settle_on_floor(room->front, room->entries, 0, ROOM_ABOVE_WATER(room));
            if (room->together && !room->back->u.bro.offMap)
                bro_settle_on_floor(room->back, room->entries, 0, ROOM_ABOVE_WATER(room));
            if (room->back->prev.zOffset < 0 && room->back->zOffset == 0)
                room->back->zOffset = room->front->zOffset;
        }
        for (i = 2, entries = room->entries; i < room->entryCount; i++)
            obj_ride_platform(room->entries[i], room->entries);
        obj_update_entities(room);
        process_obj_entries(room);
        obj_ride_platform(entries[0], entries);
        obj_ride_platform(entries[1], entries);
    }
    if (room->underwater && !(room->front->moveMode || room->front->moveHeld) &&
        !(room->back->moveMode || room->back->moveHeld))
    {
        if (room->front->action <= ACTION_WALK)
            room->front->u.bro.maxZ = room->front->posZ + 0x1E00;
        if (room->back->action <= ACTION_WALK)
            room->back->u.bro.maxZ = room->back->posZ + 0x1E00;
        if (room->front->action == BRO_SWIM && room->back->action == BRO_SWIM)
        {
            room->front->walkSpeed = 0x200;
            room->back->walkSpeed = 0x200;
        }
        else if (room->front->action <= ACTION_WALK || room->back->action <= ACTION_WALK)
        {
            room->front->walkSpeed = 0x100;
            room->back->walkSpeed = 0x100;
        }
        if (room->front->moveSpeed < room->front->walkSpeed)
        {
            room->front->moveSpeed += 0x10;
            if (room->front->moveSpeed > room->front->walkSpeed)
                room->front->moveSpeed = room->front->walkSpeed;
        }
        else if (room->front->moveSpeed > room->front->walkSpeed)
        {
            room->front->moveSpeed -= 8;
            if (room->front->moveSpeed < room->front->walkSpeed)
                room->front->moveSpeed = room->front->walkSpeed;
        }
        room->back->moveSpeed = room->front->moveSpeed;
    }
    if ((room->phase >= ROOM_ENTER && room->phase <= ROOM_FILL_WATER) || room->phase == ROOM_BATTLE ||
        room->phase == ROOM_MENU || room->phase == ROOM_SAVE_MENU || room->phase == ROOM_MAP ||
        room->phase == ROOM_SHOP)
    {
        switch (room->front->action)
        {
        case BRO_HAMMER_SWING:
        case BRO_HAMMER_STOP_HIGH:
        case BRO_HAMMER_STOP_LOW:
        case BRO_HAMMER_HIT_HIGH:
        case BRO_HAMMER_HIT_LOW:
        case BRO_HAND_CHARGE:
        case BRO_HAND_THROW:
        case BRO_HAND_FLAME:
        case BRO_SPIT_ALL:
        case BRO_DIG_OUT:
        case BRO_DIG_OUT_JUMP:
        case BRO_BARREL_ENTER:
        case BRO_BARREL_ENTER_JUMP:
        case BRO_BARREL_BREAK:
            bro_step_action(room, room->front);
            break;
        default:
            front_bro_steer(room, room->keys);

            if (room->front->action == ACTION_FALL || room->front->action == BRO_SWIM)
            {
                s32 floor = room->underwater ? -0x200 : 0;

                if (floor != 0 && room->front->speedZ < floor)
                    room->front->speedZ = floor;
            }
            bro_step_motion(room->front, room->entries);
            if (room->front->action == BRO_SWIM && !(room->front->moveMode || room->front->moveHeld))
            {
                if (room->front->state == 4 && room->front->sprite->flags.bits.animDone &&
                    --room->front->u.bro.counter == 0)
                    room->front->state = 5;
                if (room->front->posZ + room->front->zOffset > room->front->u.bro.maxZ)
                    room->front->zOffset = room->front->u.bro.maxZ - room->front->posZ;
            }
            break;
        }
        if (!room->entering)
            bro_step_collisions(room, room->front);
        if (room->front->u.bro.mini && room->front->action <= BRO_SWIM)
        {
            hit = obj_find_hit_entry(room, room->front);
            if (hit != -1)
            {
                if (room->front->u.bro.attached->flags.bits.hidden ||
                    room->front->u.bro.attached->spriteId != 0x54)
                {
                    bro_attach_bean_sign(room->front);
                    serial_schedule(0, 0x1E, 0);
                }
                if (hit & 0x80)
                {
                    room->front->u.bro.attached->scaleX = 0xB3;
                    room->front->u.bro.attached->scaleY = 0xB3;
                }
                else
                {
                    room->front->u.bro.attached->scaleX = 0x100;
                    room->front->u.bro.attached->scaleY = 0x100;
                }
            }
            else
            {
                if (!room->front->u.bro.attached->flags.bits.hidden &&
                    room->front->u.bro.attached->spriteId == 0x54)
                {
                    unlink_d54(room->front->u.bro.attached);
                    serial_enter_phase_1();
                }
            }
        }
        room_mark_link(room, room->front);
        if (!room->entering)
        {
            if (!locked)
                bros_extend_trail(room);
            if (!room->entering && room->front->u.bro.canTurn && room->front->jumpFrame == -1 &&
                !room->front->moveMode)
                bro_update_slowdown(room->front);
        }
        if (room->together)
        {
            if (!(room->back->idOverridden || room->back->prevIdOverridden))
            {
                room->back->animSpeed = room->back->sprite->animSpeed =
                    (room->back->action == ACTION_WALK) ? (room->back->moveSpeed / 32) : room->animSpeed;
            }
        }
        switch (room->back->action)
        {
        case BRO_HAMMER_SWING:
        case BRO_HAMMER_STOP_HIGH:
        case BRO_HAMMER_STOP_LOW:
        case BRO_HAMMER_HIT_HIGH:
        case BRO_HAMMER_HIT_LOW:
        case BRO_HAND_CHARGE:
        case BRO_HAND_THROW:
        case BRO_HAND_FLAME:
        case BRO_SPIT_ALL:
        case BRO_DIG_OUT:
        case BRO_DIG_OUT_JUMP:
        case BRO_BARREL_ENTER:
        case BRO_BARREL_ENTER_JUMP:
        case BRO_BARREL_BREAK:
            bro_step_action(room, room->back);
            break;
        default:
            back_bro_follow_trail(room);

            if (room->back->action == ACTION_FALL || room->back->action == BRO_SWIM)
            {
                s32 floor = room->underwater ? -0x200 : 0;

                if (floor != 0 && room->back->speedZ < floor)
                    room->back->speedZ = floor;
            }
            bro_step_motion(room->back, room->entries);
            if (room->back->action == BRO_SWIM && !(room->back->moveMode || room->back->moveHeld))
            {
                if (room->back->state == 4 && room->back->sprite->flags.bits.animDone &&
                    --room->back->u.bro.counter == 0)
                    room->back->state = 5;
                if (room->back->posZ + room->back->zOffset > room->back->u.bro.maxZ)
                    room->back->zOffset = room->back->u.bro.maxZ - room->back->posZ;
            }
            break;
        }
        if (!room->together)
        {
            bro_step_collisions(room, room->back);
            if (!room->entering && room->back->u.bro.canTurn)
                bro_update_slowdown(room->back);
            bro_check_dig_out(room, room->front);
            bro_check_dig_out(room, room->back);
        }
        else if (!room->entering)
        {
            if (room->back->solidToBros || room->back->stoppedByBros)
            {
                OBJ_CALL(room->back, resolveContacts, &room->entries[room->leader], 1, 0);
            }
            if (room->pairMove == PAIR_MOVE_UNDERGROUND && room->charStart != 0)
            {
                OBJ_CALL(room->back, resolveContacts, &room->entries[room->charStart], room->charCount, 0);
            }
            if (room->boardStart != 0)
            {
                OBJ_CALL(room->back, resolveContacts, &room->entries[room->boardStart], room->boardCount, 0);
            }
            if (room->barrelStart != 0)
                first = room->barrelStart;
            else if (room->rockStart != 0)
                first = room->rockStart;
            else if (room->blockStart != 0)
                first = room->blockStart;
            else
                first = 0;
            if (first > 0)
            {
                OBJ_CALL(room->back, resolveContacts, &room->entries[first], room->entryCount - first, 0);
            }
            if (room->back->moveHeld && room->back->jumpFrame == -1)
            {
                obj_end_jump(room->back);
                room->back->moveSpeed = room->front->moveSpeed;
            }
            OBJ_CALL(room->back, stopAtTiles);
            fell = bros_limit_distance(room);
            bro_settle_on_floor(room->back, room->entries, 0, 0);
            if (!room->front->slopeDir && !room->back->slopeDir &&
                (room->front->prev.slopeDir == 3 || room->back->prev.slopeDir == 3))
            {
                room->back->posX = room->back->prev.posX;
                room->back->posY = room->back->prev.posY;
                bros_line_up(room, 0);
            }
            back_bro_update_slowdown(room);
            if (fell)
                room->back->zOffset = 0;
            if (room->catchUp && ((room->back->prev.zOffset == 0 && room->back->zOffset > 0 &&
                                   room->back->posZ + room->back->zOffset <= room->back->prev.posZ) ||
                                  room->front->posZ == room->back->posZ))
                room->catchUp = 0;
            if (room->together && !room->front->u.bro.queueing && room->back->jumpFrame == -1 &&
                room->front->posZ + room->front->zOffset < room->back->posZ + room->back->zOffset &&
                obj_compare_depth(room->front, room->back))
                room->catchUp = 1;
            bro_check_dig_out(room, room->front);
        }
        if (!(room->suspended || room->noContacts))
        {
            bro_update_contacts(room, room->front, room->changingPlaces != 0);
            bro_update_contacts(room, room->back, room->changingPlaces != 0);
        }
        if (room->phase == ROOM_PLAY && (room->joinsOnTouch && !room->together) &&
            room->pairMove != PAIR_MOVE_UNDERGROUND && !bro_in_mini_passage(room->back) &&
            (room->front->zOffset == 0 || room->front->standingOn != -1) &&
            (room->back->zOffset == 0 || room->back->standingOn != -1) &&
            (room->front->posZ + room->front->zOffset == room->back->posZ + room->back->zOffset ||
             (room->front->layers & room->back->layers) != 0))
        {
            link = room->front->u.bro.contactIndex;
            if (link == (room->leader ^ 1) && room->front->u.bro.prevContactIndex == link &&
                room->front->u.bro.contactTool == -1)
            {
                bro_restore_action_set(room->front);
                room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet;
                if (room->front->u.bro.button->savedPosB[0] != -1)
                {
                    room->front->u.bro.button->listPos[0] = room->front->u.bro.button->savedPosB[0];
                    room->front->u.bro.button->savedPosB[0] = 0xFF;
                }
                if (room->back->u.bro.button->savedPosB[0] != -1)
                {
                    room->back->u.bro.button->listPos[0] = room->back->u.bro.button->savedPosB[0];
                    room->back->u.bro.button->savedPosB[0] = 0xFF;
                }
                bros_stop(room, 1, 1);
                bros_join(room, 0);
            }
        }
        if (!room->changingPlaces && bro_check_exit(room, room->front, (u8)1, ROOM_ABOVE_WATER(room), (u8)0))
        {
            room->front->speedX = room->front->speedY = 0;
            room->back->speedX = room->back->speedY = 0;
        }
    }
    else
    {
        process_obj_entries(room);
        bro_restore_action_set(room->front);
        bro_restore_action_set(room->back);
    }
    if (room->front->action <= BRO_SWIM)
        bro_update_action(room->front, room->underwater != 0);
    if (room->back->action <= BRO_SWIM)
        bro_update_action(room->back, room->underwater != 0);
    if (room->underwater && room->together && !(room->front->moveMode || room->front->moveHeld) &&
        !(room->back->moveMode || room->back->moveHeld) && room->front->action <= ACTION_WALK &&
        room->back->action <= ACTION_WALK &&
        (room->front->prev.action == BRO_SWIM || room->back->prev.action == BRO_SWIM))
        bros_line_up(room, 0);
}

/* Stops the bro at the objects and tiles of the room and puts him on the floor. */
void bro_step_collisions(struct Room *room, struct FieldObj *bro)
{
    s32 firstIndex;

    if (bro->u.bro.underground)
    {
        if (bro->u.bro.partner != NULL)
        {
            OBJ_CALL(bro, resolveContacts, &bro->u.bro.partner, 1, 0);
        }
        OBJ_CALL(bro, resolveContacts, room->entries, room->entryCount, 1);
    }
    else
    {
        if (!room->changingPlaces && room->charStart != 0)
        {
            OBJ_CALL(bro, resolveContacts, &room->entries[room->charStart], room->charCount, 0);
        }
        if (room->boardStart != 0)
        {
            OBJ_CALL(bro, resolveContacts, &room->entries[room->boardStart], room->boardCount, 0);
        }
        if (room->enemyStart != 0 && bro->index == 1 && room->pairMove == PAIR_MOVE_BARREL)
            firstIndex = room->enemyStart;
        else if (room->barrelStart != 0)
            firstIndex = room->barrelStart;
        else if (room->rockStart != 0)
            firstIndex = room->rockStart;
        else if (room->blockStart != 0)
            firstIndex = room->blockStart;
        else
            firstIndex = 0;
        if (firstIndex > 0)
        {
            OBJ_CALL(bro, resolveContacts, &room->entries[firstIndex], room->entryCount - firstIndex, 0);
        }
    }
    obj_check_move_end(bro);
    OBJ_CALL(bro, stopAtTiles);
    bro_slip_around_corner(bro);
    bro_settle_on_floor(bro, room->entries, 0, 0);
}
