/* Pair object mode setting and the per-frame update of its two sub-objects and of one room sub-
 * object. */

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
#include "struct/bro_slot.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

/* Gives the bro's button a new set of actions; while set 1 or 2 is in use, the new one comes next. */
#define BRO_SLOT_SET_ACTIONS(slot, set)                   \
    if ((slot)->actionSet == 1 || (slot)->actionSet == 2) \
        (slot)->nextActionSet = (set);                    \
    else                                                  \
        (slot)->actionSet = (set)

static inline void unit_set_speed(struct FieldObj *sub, s32 speed)
{
    sub->savedMoveSpeed = speed;
    sub->moveSpeed = speed;
    sub->walkSpeed = speed;
}

/* Puts the unit's sprite back to its normal size. */
static inline void unit_reset_scale(struct Sprite *sprite)
{
    sprite->scaleY = 0x100;
    sprite->scaleX = 0x100;
}

void pair_set_mode(struct Room *obj, u32 mode, u32 flag)
{
    struct FieldObj *unit0;
    struct FieldObj *unit1;
    u32 slots;
    u32 b4;

    obj->pairMove = mode;
    b4 = obj->together;
    obj->maySwitch = b4 ^ 1;
    obj->inAction = 0;
    obj->subBApproaches = 0;
    obj->subA->u.bro.drawnBelowAll = 0;
    if (obj->subA->index == 0)
    {
        unit0 = obj->subA;
        unit1 = obj->subB;
    }
    else
    {
        unit1 = obj->subA;
        unit0 = obj->subB;
    }
    obj->waterShots = 0;
    reset_pair_slots(obj);
    switch (mode)
    {
    case 0:
        if (flag != 0 && overlaps_entry_lists(obj, obj->subB))
        {
            obj->subB->posX = obj->subA->posX;
            obj->subB->posY = obj->subA->posY;
            obj->subB->posZ = obj->subA->posZ;
            obj->subB->zOffset = obj->subA->zOffset;
            obj->subB->prev.posX = obj->subA->prev.posX;
            obj->subB->prev.posY = obj->subA->prev.posY;
            obj->subB->prev.posZ = obj->subA->prev.posZ;
            obj->subB->prev.zOffset = obj->subA->prev.zOffset;
        }
        BRO_SLOT_SET_ACTIONS(obj->subA->u.bro.slot, 0);
        {
            struct FieldObj *sub = obj->subA;
            sub->savedMoveSpeed = obj->move100;
            sub->moveSpeed = obj->move100;
            sub->walkSpeed = obj->move100;
        }
        obj->subA->u.bro.joined = 0;
        obj->subA->u.bro.busy = 0;
        obj->subA->passesHardFloor = 1;
        obj->subA->passesLedges = 1;
        obj->subA->airborne = 0;
        obj->subA->followsFloor = 1;
        bro_set_sprite(obj->subA, obj->subA->index == 0 ? 0x1001 : 0x1002);
        unit_reset_scale(obj->subA->sprite);
        obj->subA->shadowOnGround = 0;
        obj->subA->spriteOfsY = 0;
        obj->subA->u.bro.mini = 0;
        obj->subA->u.bro.underground = 0;
        obj->subA->u.bro.waterFilled = 0;
        obj->subA->u.bro.inBarrel = 0;
        obj->subA->u.bro.onlyMeetsBoards = 0;
        obj->subB->u.bro.insideObj = 0;
        obj->subB->u.bro.onTileCorners = 0;
        if (obj->subA->u.bro.slot->savedPos[0] != -1)
        {
            obj->subA->u.bro.slot->listPos[0] = obj->subA->u.bro.slot->savedPos[0];
            obj->subA->u.bro.slot->savedPos[0] = -1;
        }
        obj->maySwitch = 1;
        obj->resumesPairMove = 0;
        BRO_SLOT_SET_ACTIONS(obj->subB->u.bro.slot, 0);
        obj->subB->u.bro.joined = 0;
        obj->subB->u.bro.busy = 0;
        obj->subB->airborne = 0;
        obj->subB->followsFloor = 1;
        bro_set_sprite(obj->subB, obj->subB->index == 0 ? 0x1001 : 0x1002);
        unit_reset_scale(obj->subB->sprite);
        obj->subB->shadowOnGround = 0;
        obj->subB->spriteOfsY = 0;
        obj->subB->u.bro.onTileCorners = 0;
        if (obj->together)
        {
            if (obj->subB->u.bro.slot->savedPos[0] != -1)
            {
                obj->subB->u.bro.slot->listPos[0] = obj->subB->u.bro.slot->savedPos[0];
                obj->subB->u.bro.slot->savedPos[0] = -1;
            }
        }
        else if (obj->subB->u.bro.slot->savedPos[0] != -1)
        {
            obj->subB->u.bro.slot->savedPosB[0] = obj->subB->u.bro.slot->savedPos[0];
            obj->subB->u.bro.slot->savedPos[0] = -1;
        }
        obj->subB->u.bro.mini = 0;
        obj->subB->u.bro.underground = 0;
        obj->subB->u.bro.waterFilled = 0;
        obj->subB->u.bro.inBarrel = 0;
        obj->subB->u.bro.onlyMeetsBoards = 0;
        if (obj->together)
        {
            struct FieldObj *sub = obj->subB;
            sub->savedMoveSpeed = obj->move100;
            sub->moveSpeed = obj->move100;
            sub->walkSpeed = obj->move100;
        }
        break;
    case 1:
        if (unit0->u.bro.exhausted)
            bro_end_exhausted(unit0);
        find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &slots, 0xC);
        BRO_SLOT_SET_ACTIONS(unit0->u.bro.slot, 5);
        unit_set_speed(unit0, 0x100 >> obj->underwater);
        unit0->u.bro.mini = 0;
        unit0->u.bro.waterFilled = 1;
        bro_set_sprite(unit0, 0x102E);
        if (obj->waterShots == 0)
            obj->waterShots = 3;
        if (!obj->together && obj->leftBro == 31)
            follow_anchor(obj, 0);
        if (unit0->u.bro.slot->savedPos[0] == -1)
            unit0->u.bro.slot->savedPos[0] = unit0->u.bro.slot->listPos[0];
        unit0->u.bro.slot->listPos[0] = 0;
        BRO_SLOT_SET_ACTIONS(unit1->u.bro.slot, 5);
        unit1->u.bro.underground = 0;
        unit1->u.bro.inBarrel = 0;
        unit1->u.bro.onlyMeetsBoards = 0;
        if (obj->together)
        {
            unit_set_speed(unit1, 0x100 >> obj->underwater);
        }
        break;
    case 2:
        if (unit0->u.bro.exhausted)
            bro_end_exhausted(unit0);
        BRO_SLOT_SET_ACTIONS(unit0->u.bro.slot, 0xB);
        unit_set_speed(unit0, 0x200 >> obj->underwater);
        unit0->u.bro.mini = 1;
        unit0->u.bro.waterFilled = 0;
        bro_set_sprite(unit0, 0x1028);
        BRO_SLOT_SET_ACTIONS(unit1->u.bro.slot, 0xB);
        unit1->u.bro.underground = 0;
        unit1->u.bro.inBarrel = 0;
        unit1->u.bro.onlyMeetsBoards = 0;
        if (obj->together)
        {
            unit_set_speed(unit1, 0x200 >> obj->underwater);
        }
        break;
    case 3:
        if (unit1->u.bro.exhausted)
            bro_end_exhausted(unit1);
        BRO_SLOT_SET_ACTIONS(unit1->u.bro.slot, 6);
        unit_set_speed(unit1, 0x100 >> obj->underwater);
        bro_set_sprite(unit1, 0x1043);
        unit1->u.bro.underground = 1;
        unit1->u.bro.inBarrel = 0;
        unit1->airborne = 1;
        unit1->passesHardFloor = 0;
        unit1->passesLedges = 0;
        unit1->u.bro.drawnBelowAll = 1;
        unit1->u.bro.onlyMeetsBoards = 0;
        if (obj->together || unit1->u.bro.leads)
        {
            if (unit1->u.bro.slot->savedPos[0] == -1)
                unit1->u.bro.slot->savedPos[0] = unit1->u.bro.slot->listPos[0];
        }
        else
        {
            if (unit1->u.bro.slot->savedPosB[0] != -1)
                unit1->u.bro.slot->savedPos[0] = unit1->u.bro.slot->savedPosB[0];
            unit1->u.bro.slot->savedPosB[0] = unit1->u.bro.slot->listPos[0];
        }
        unit1->u.bro.slot->listPos[0] = 0;
        BRO_SLOT_SET_ACTIONS(unit0->u.bro.slot, 6);
        unit0->u.bro.mini = 0;
        unit0->u.bro.waterFilled = 0;
        if (obj->together)
        {
            unit_set_speed(unit0, 0x100 >> obj->underwater);
        }
        break;
    case 4:
        if (unit1->u.bro.exhausted)
            bro_end_exhausted(unit1);
        BRO_SLOT_SET_ACTIONS(unit1->u.bro.slot, 9);
        unit_set_speed(unit1, 0x100 >> obj->underwater);
        unit1->u.bro.underground = 0;
        unit1->u.bro.inBarrel = 1;
        unit1->u.bro.onlyMeetsBoards = 1;
        bro_set_sprite(unit1, 0x1046);
        if (obj->together || unit1->u.bro.leads)
        {
            if (unit1->u.bro.slot->savedPos[0] == -1)
                unit1->u.bro.slot->savedPos[0] = unit1->u.bro.slot->listPos[0];
        }
        else
        {
            if (unit1->u.bro.slot->savedPosB[0] != -1)
                unit1->u.bro.slot->savedPos[0] = unit1->u.bro.slot->savedPosB[0];
            unit1->u.bro.slot->savedPosB[0] = unit1->u.bro.slot->listPos[0];
        }
        unit1->u.bro.slot->listPos[0] = 0;
        BRO_SLOT_SET_ACTIONS(unit0->u.bro.slot, 9);
        unit0->u.bro.mini = 0;
        unit0->u.bro.waterFilled = 0;
        if (obj->together)
        {
            unit_set_speed(unit0, 0x100 >> obj->underwater);
        }
        break;
    }
    obj->flying = 0;
    obj->subA->action = ACTION_STAND;
    obj->subA->state = 3;
    if (obj->together || obj->subB->action > BRO_HAND_FLAME)
    {
        obj->subB->action = ACTION_STAND;
        obj->subB->state = 3;
    }
    unlink_d54(obj->subA->u.bro.attached);
    unlink_d54(obj->subB->u.bro.attached);
    advance_anim_frame(obj, obj->subA, 0, 0);
    advance_anim_frame(obj, obj->subB, obj->together, 0);
    pair_turn_and_sample(obj, 0);
}

/* Sets the second bro's slowdown from the first one's. A first with slowdown 1-3 that isn't on a
 * slope of direction 3 passes it on unchanged. Otherwise, if the second is on such a slope, it gets a
 * base (0 for 0, or 1 while no jump runs; 1 for the rest) plus 1 unless it heads in direction 2 or 6;
 * if not, it gets 0 for 0-1 and 1 for 2-3. */
void sync_mode_353(struct Room *pair)
{
    struct FieldObj *second;
    struct FieldObj *first;
    u16 sel;
    u8 facing;

    second = pair->subB;
    facing = second->heading >> 5;
    first = pair->subA;
    if (first->u.bro.slowdown != 0)
    {
        if (first->slopeDir == 3)
        {
            if (first->u.bro.slowdown == 1)
            {
                if (second->slopeDir == 3)
                {
                    if (first->jumpFrame == -1)
                    {
                        if (facing == 6 || facing == 2)
                            second->u.bro.slowdown = 0;
                        else
                            second->u.bro.slowdown = 1;
                    }
                    else if (facing == 6 || facing == 2)
                    {
                        sel = first->u.bro.slowdown;
                        second->u.bro.slowdown = sel;
                    }
                    else
                        second->u.bro.slowdown = first->u.bro.slowdown + 1;
                }
                else
                {
                    second->u.bro.slowdown = 0;
                }
            }
            else if (second->slopeDir == 3)
            {
                if (facing == 6 || facing == 2)
                    second->u.bro.slowdown = 1;
                else
                    second->u.bro.slowdown = 2;
            }
            else
            {
                second->u.bro.slowdown = 1;
            }
        }
        else
        {
            sel = first->u.bro.slowdown;
            second->u.bro.slowdown = sel;
        }
    }
    else if (second->slopeDir == 3)
    {
        if (facing == 6 || facing == 2)
        {
            sel = first->u.bro.slowdown;
            second->u.bro.slowdown = sel;
        }
        else
            second->u.bro.slowdown = first->u.bro.slowdown + 1;
    }
    else
    {
        second->u.bro.slowdown = 0;
    }
}

// Per-frame step for the pair's two sub-objects. While joined is clear and the A, B and
// D-pad keys are all enabled in gSys, a bro who is idle (not mini, underground, filled with water
// or in a barrel, action 0, at most 1 HP) is put into state 4. Any other sub-object with exhausted set gets
// its stage-3 id update instead.
void update_sub_objects(struct Room *pair)
{
    if (pair->subA->u.bro.joined ||
        (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) !=
            (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN))
    {
        if (pair->subA->u.bro.exhausted)
            bro_end_exhausted(pair->subA);
        if (pair->subB->u.bro.exhausted)
            bro_end_exhausted(pair->subB);
    }
    else
    {
        if ((!pair->subA->u.bro.mini && !pair->subA->u.bro.underground && !pair->subA->u.bro.waterFilled &&
             !pair->subA->u.bro.inBarrel) &&
            pair->subA->action == ACTION_STAND && gParty->bros[pair->subA->index].hp <= 1)
            obj_start_state_4(pair->subA);
        else if (pair->subA->u.bro.exhausted)
            bro_end_exhausted(pair->subA);
        if ((!pair->subB->u.bro.mini && !pair->subB->u.bro.underground && !pair->subB->u.bro.waterFilled &&
             !pair->subB->u.bro.inBarrel) &&
            pair->subB->action == ACTION_STAND && gParty->bros[pair->subB->index].hp <= 1)
            obj_start_state_4(pair->subB);
        else if (pair->subB->u.bro.exhausted)
            bro_end_exhausted(pair->subB);
    }
}

u8 try_engage_pair(struct Room *room, struct FieldObj *sub, ByteArg engage, u8 zoneFlag, ByteArg flag2);

void pair_frame_update(struct Room *room)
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
        room->subA->u.bro.slot->blockReasons |= 0x7F;
        room->subB->u.bro.slot->blockReasons |= 0x7F;
    }
    else
    {
        room->subA->u.bro.slot->blockReasons = 0;
        room->subB->u.bro.slot->blockReasons = 0;
    }
    locked = room->entering != 0;
    if (room->phase != ROOM_IDLE)
    {
        if (room->entering)
        {
            update_sub_pair(room);
            if (!room->subA->u.bro.offMap)
                update_linked_pos(room->subA, room->entries, 0, ((ROOM_BYTE(room, 0xFB) >> 2) ^ 1) & 1);
            if (room->together && !room->subB->u.bro.offMap)
                update_linked_pos(room->subB, room->entries, 0, ((ROOM_BYTE(room, 0xFB) >> 2) ^ 1) & 1);
            if (room->subB->prev.zOffset < 0 && room->subB->zOffset == 0)
                room->subB->zOffset = room->subA->zOffset;
        }
        for (i = 2, entries = room->entries; i < room->entryCount; i++)
            obj_try_ride_platform(room->entries[i], room->entries);
        obj_update_entities(room);
        process_obj_entries(room);
        obj_try_ride_platform(entries[0], entries);
        obj_try_ride_platform(entries[1], entries);
    }
    if (room->underwater && !(room->subA->moveMode || room->subA->moveHeld) &&
        !(room->subB->moveMode || room->subB->moveHeld))
    {
        if (room->subA->action <= ACTION_WALK)
            room->subA->u.bro.maxZ = room->subA->posZ + 0x1E00;
        if (room->subB->action <= ACTION_WALK)
            room->subB->u.bro.maxZ = room->subB->posZ + 0x1E00;
        if (room->subA->action == BRO_SWIM && room->subB->action == BRO_SWIM)
        {
            room->subA->walkSpeed = 0x200;
            room->subB->walkSpeed = 0x200;
        }
        else if (room->subA->action <= ACTION_WALK || room->subB->action <= ACTION_WALK)
        {
            room->subA->walkSpeed = 0x100;
            room->subB->walkSpeed = 0x100;
        }
        if (room->subA->moveSpeed < room->subA->walkSpeed)
        {
            room->subA->moveSpeed += 0x10;
            if (room->subA->moveSpeed > room->subA->walkSpeed)
                room->subA->moveSpeed = room->subA->walkSpeed;
        }
        else if (room->subA->moveSpeed > room->subA->walkSpeed)
        {
            room->subA->moveSpeed -= 8;
            if (room->subA->moveSpeed < room->subA->walkSpeed)
                room->subA->moveSpeed = room->subA->walkSpeed;
        }
        room->subB->moveSpeed = room->subA->moveSpeed;
    }
    if ((room->phase >= ROOM_ENTER && room->phase <= ROOM_FILL_WATER) || room->phase == ROOM_BATTLE ||
        room->phase == ROOM_MENU || room->phase == ROOM_SAVE_MENU || room->phase == ROOM_MAP ||
        room->phase == ROOM_SHOP)
    {
        switch (room->subA->action)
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
            update_sub_state(room, room->subA);
            break;
        default:
            follow_obj_move_step(room, room->keys);
            {
                struct FieldObj *s = room->subA;

                if (s->action == ACTION_FALL || s->action == BRO_SWIM)
                {
                    s32 floor = room->underwater ? -0x200 : 0;

                    if (floor != 0 && s->speedZ < floor)
                        s->speedZ = floor;
                }
            }
            child_forward_obj_step_motion(room->subA, room->entries);
            if (room->subA->action == BRO_SWIM && !(room->subA->moveMode || room->subA->moveHeld))
            {
                if (room->subA->state == 4 && room->subA->sprite->flags.bits.animDone &&
                    --room->subA->u.bro.counter == 0)
                    room->subA->state = 5;
                if (room->subA->posZ + room->subA->zOffset > room->subA->u.bro.maxZ)
                    room->subA->zOffset = room->subA->u.bro.maxZ - room->subA->posZ;
            }
            break;
        }
        if (!room->entering)
            update_sub_frame(room, room->subA);
        if (room->subA->u.bro.mini && room->subA->action <= BRO_SWIM)
        {
            hit = obj_find_hit_entry(room, room->subA);
            if (hit != -1)
            {
                if (room->subA->u.bro.attached->flags.bits.refresh ||
                    room->subA->u.bro.attached->spriteId != 0x54)
                {
                    bro_attach_bean_sign(room->subA);
                    serial_schedule(0, 0x1E, 0);
                }
                if (hit & 0x80)
                {
                    room->subA->u.bro.attached->scaleX = 0xB3;
                    room->subA->u.bro.attached->scaleY = 0xB3;
                }
                else
                {
                    room->subA->u.bro.attached->scaleX = 0x100;
                    room->subA->u.bro.attached->scaleY = 0x100;
                }
            }
            else
            {
                struct Sprite *aux = room->subA->u.bro.attached;

                if (!aux->flags.bits.refresh && aux->spriteId == 0x54)
                {
                    unlink_d54(aux);
                    serial_enter_phase_1();
                }
            }
        }
        mark_link_entry(room, room->subA);
        if (!room->entering)
        {
            if (!locked)
                queue_sub_motion(room);
            if (!room->entering && room->subA->u.bro.canTurn && room->subA->jumpFrame == -1 &&
                !room->subA->moveMode)
                update_facing_bits(room->subA);
        }
        if (room->together)
        {
            struct FieldObj *s = room->subB;

            if (!(s->idOverridden || s->prevIdOverridden))
            {
                s->animSpeed = s->sprite->animSpeed =
                    (s->action == ACTION_WALK) ? (s->moveSpeed / 32) : room->animSpeed;
            }
        }
        switch (room->subB->action)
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
            update_sub_state(room, room->subB);
            break;
        default:
            anchor_frame_update(room);
            {
                struct FieldObj *s = room->subB;

                if (s->action == ACTION_FALL || s->action == BRO_SWIM)
                {
                    s32 floor = room->underwater ? -0x200 : 0;

                    if (floor != 0 && s->speedZ < floor)
                        s->speedZ = floor;
                }
            }
            child_forward_obj_step_motion(room->subB, room->entries);
            if (room->subB->action == BRO_SWIM && !(room->subB->moveMode || room->subB->moveHeld))
            {
                if (room->subB->state == 4 && room->subB->sprite->flags.bits.animDone &&
                    --room->subB->u.bro.counter == 0)
                    room->subB->state = 5;
                if (room->subB->posZ + room->subB->zOffset > room->subB->u.bro.maxZ)
                    room->subB->zOffset = room->subB->u.bro.maxZ - room->subB->posZ;
            }
            break;
        }
        if (!room->together)
        {
            update_sub_frame(room, room->subB);
            if (!room->entering && room->subB->u.bro.canTurn)
                update_facing_bits(room->subB);
            scan_ledge_contact(room, room->subA);
            scan_ledge_contact(room, room->subB);
        }
        else if (!room->entering)
        {
            if (room->subB->solidToBros || room->subB->stoppedByBros)
            {
                struct FieldObj *s = room->subB;
                OBJ_CALL(s, resolveContacts, &room->entries[room->leader], 1, 0);
            }
            if (room->pairMove == PAIR_MOVE_UNDERGROUND && room->charStart != 0)
            {
                struct FieldObj *s = room->subB;
                OBJ_CALL(s, resolveContacts, &room->entries[room->charStart], room->charCount, 0);
            }
            if (room->boardStart != 0)
            {
                struct FieldObj *s = room->subB;
                OBJ_CALL(s, resolveContacts, &room->entries[room->boardStart], room->boardCount, 0);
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
                struct FieldObj *s = room->subB;
                OBJ_CALL(s, resolveContacts, &room->entries[first], room->entryCount - first, 0);
            }
            if (room->subB->moveHeld && room->subB->jumpFrame == -1)
            {
                obj_end_jump(room->subB);
                room->subB->moveSpeed = room->subA->moveSpeed;
            }
            {
                struct FieldObj *s = room->subB;
                OBJ_CALL(s, stepTowardGoal);
            }
            fell = obj_follow_step(room);
            update_linked_pos(room->subB, room->entries, 0, 0);
            if (!room->subA->slopeDir && !room->subB->slopeDir &&
                (room->subA->prev.slopeDir == 3 || room->subB->prev.slopeDir == 3))
            {
                room->subB->posX = room->subB->prev.posX;
                room->subB->posY = room->subB->prev.posY;
                pair_turn_and_sample(room, 0);
            }
            sync_mode_353(room);
            if (fell)
                room->subB->zOffset = 0;
            if (room->catchUp && ((room->subB->prev.zOffset == 0 && room->subB->zOffset > 0 &&
                                   room->subB->posZ + room->subB->zOffset <= room->subB->prev.posZ) ||
                                  room->subA->posZ == room->subB->posZ))
                room->catchUp = 0;
            if (room->together && !room->subA->u.bro.queueing && room->subB->jumpFrame == -1 &&
                room->subA->posZ + room->subA->zOffset < room->subB->posZ + room->subB->zOffset &&
                obj_compare_depth(room->subA, room->subB))
                room->catchUp = 1;
            scan_ledge_contact(room, room->subA);
        }
        if (!(room->suspended || room->noContacts))
        {
            obj_update_contacts(room, room->subA, room->changingPlaces != 0);
            obj_update_contacts(room, room->subB, room->changingPlaces != 0);
        }
        if (room->phase == ROOM_PLAY && (room->unk208_3 && !room->together) &&
            room->pairMove != PAIR_MOVE_UNDERGROUND && !obj_on_tile_18(room->subB) &&
            (room->subA->zOffset == 0 || room->subA->standingOn != -1) &&
            (room->subB->zOffset == 0 || room->subB->standingOn != -1) &&
            (room->subA->posZ + room->subA->zOffset == room->subB->posZ + room->subB->zOffset ||
             (room->subA->layers & room->subB->layers) != 0))
        {
            link = room->subA->u.bro.contactIndex;
            if (link == (room->leader ^ 1) && room->subA->u.bro.prevContactIndex == link &&
                room->subA->u.bro.contactTool == -1)
            {
                obj_shift_state_slots(room->subA);
                room->subB->u.bro.slot->actionSet = room->subA->u.bro.slot->actionSet;
                if (room->subA->u.bro.slot->savedPosB[0] != -1)
                {
                    room->subA->u.bro.slot->listPos[0] = room->subA->u.bro.slot->savedPosB[0];
                    room->subA->u.bro.slot->savedPosB[0] = 0xFF;
                }
                if (room->subB->u.bro.slot->savedPosB[0] != -1)
                {
                    room->subB->u.bro.slot->listPos[0] = room->subB->u.bro.slot->savedPosB[0];
                    room->subB->u.bro.slot->savedPosB[0] = 0xFF;
                }
                update_pair_facing(room, 1, 1);
                follow_anchor(room, 0);
            }
        }
        if (!room->changingPlaces &&
            try_engage_pair(room, room->subA, (u8)1, ((ROOM_BYTE(room, 0xFB) >> 2) ^ 1) & 1, (u8)0))
        {
            struct FieldObj *a = room->subA;
            struct FieldObj *b;

            a->speedY = 0;
            a->speedX = 0;
            b = room->subB;
            b->speedY = 0;
            b->speedX = 0;
        }
    }
    else
    {
        process_obj_entries(room);
        obj_shift_state_slots(room->subA);
        obj_shift_state_slots(room->subB);
    }
    if (room->subA->action <= BRO_SWIM)
        bro_update_action(room->subA, room->underwater != 0);
    if (room->subB->action <= BRO_SWIM)
        bro_update_action(room->subB, room->underwater != 0);
    if (room->underwater && room->together && !(room->subA->moveMode || room->subA->moveHeld) &&
        !(room->subB->moveMode || room->subB->moveHeld) && room->subA->action <= ACTION_WALK &&
        room->subB->action <= ACTION_WALK &&
        (room->subA->prev.action == BRO_SWIM || room->subB->prev.action == BRO_SWIM))
        pair_turn_and_sample(room, 0);
}

/* Refreshes one sub-object of a room for the frame: hands it the room's entry lists to
 * process (the held object first, when it's holding one), advances its motion and step,
 * then snaps it to the tile edge and updates its linked position. */
void update_sub_frame(struct Room *room, struct FieldObj *bro)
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
    OBJ_CALL(bro, stepTowardGoal);
    snap_to_tile_edge(bro);
    update_linked_pos(bro, room->entries, 0, 0);
}
