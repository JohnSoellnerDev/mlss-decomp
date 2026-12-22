/* Pair object mode setting and the per-frame update of its two sub-objects and of one room sub-
 * object. */

#include "global.h"
#include "struct/room.h"
#include "struct/lo3_bits.h"
#include "struct/bro_stats.h"
#include "struct/sys_keys78.h"
#include "structs.h"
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
#include "struct/ct_list_method.h"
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
    obj->unk209_5 = 0;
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
        obj->subA->unk210_1 = 1;
        obj->subA->passesLedges = 1;
        obj->subA->airborne = 0;
        obj->subA->followsFloor = 1;
        obj_set_id(obj->subA, obj->subA->index == 0 ? 0x1001 : 0x1002);
        unit_reset_scale(obj->subA->sprite);
        obj->subA->shadowOnGround = 0;
        obj->subA->spriteOfsY = 0;
        obj->subA->u.bro.mini = 0;
        obj->subA->u.bro.underground = 0;
        obj->subA->u.bro.waterFilled = 0;
        obj->subA->u.bro.inBarrel = 0;
        obj->subA->u.bro.onlyMeetsBoards = 0;
        obj->subB->u.bro.unk35A_0 = 0;
        obj->subB->u.bro.onTileCorners = 0;
        if (obj->subA->u.bro.slot->savedPos[0] != -1)
        {
            obj->subA->u.bro.slot->listPos[0] = obj->subA->u.bro.slot->savedPos[0];
            obj->subA->u.bro.slot->savedPos[0] = -1;
        }
        obj->maySwitch = 1;
        obj->unk20B_4 = 0;
        BRO_SLOT_SET_ACTIONS(obj->subB->u.bro.slot, 0);
        obj->subB->u.bro.joined = 0;
        obj->subB->u.bro.busy = 0;
        obj->subB->airborne = 0;
        obj->subB->followsFloor = 1;
        obj_set_id(obj->subB, obj->subB->index == 0 ? 0x1001 : 0x1002);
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
        else
        {
            if (obj->subB->u.bro.slot->savedPos[0] != -1)
            {
                obj->subB->u.bro.slot->savedPosB[0] = obj->subB->u.bro.slot->savedPos[0];
                obj->subB->u.bro.slot->savedPos[0] = -1;
            }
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
            obj_update_stage3_id(unit0);
        find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &slots, 0xC);
        BRO_SLOT_SET_ACTIONS(unit0->u.bro.slot, 5);
        unit_set_speed(unit0, 0x100 >> obj->underwater);
        unit0->u.bro.mini = 0;
        unit0->u.bro.waterFilled = 1;
        obj_set_id(unit0, 0x102E);
        if (obj->waterShots == 0)
            obj->waterShots = 3;
        if (!(obj->together) && obj->leftBro == 31)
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
            obj_update_stage3_id(unit0);
        BRO_SLOT_SET_ACTIONS(unit0->u.bro.slot, 0xB);
        unit_set_speed(unit0, 0x200 >> obj->underwater);
        unit0->u.bro.mini = 1;
        unit0->u.bro.waterFilled = 0;
        obj_set_id(unit0, 0x1028);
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
            obj_update_stage3_id(unit1);
        BRO_SLOT_SET_ACTIONS(unit1->u.bro.slot, 6);
        unit_set_speed(unit1, 0x100 >> obj->underwater);
        obj_set_id(unit1, 0x1043);
        unit1->u.bro.underground = 1;
        unit1->u.bro.inBarrel = 0;
        unit1->airborne = 1;
        unit1->unk210_1 = 0;
        unit1->passesLedges = 0;
        unit1->u.bro.drawnBelowAll = 1;
        unit1->u.bro.onlyMeetsBoards = 0;
        if ((obj->together) || unit1->u.bro.leads)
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
            obj_update_stage3_id(unit1);
        BRO_SLOT_SET_ACTIONS(unit1->u.bro.slot, 9);
        unit_set_speed(unit1, 0x100 >> obj->underwater);
        unit1->u.bro.underground = 0;
        unit1->u.bro.inBarrel = 1;
        unit1->u.bro.onlyMeetsBoards = 1;
        obj_set_id(unit1, 0x1046);
        if ((obj->together) || unit1->u.bro.leads)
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
    obj->unk20A_3 = 0;
    obj->subA->action = 0;
    obj->subA->state = 3;
    if ((obj->together) || (s16)obj->subB->action > 12)
    {
        obj->subB->action = 0;
        obj->subB->state = 3;
    }
    unlink_d54(obj->subA->u.bro.attached);
    unlink_d54(obj->subB->u.bro.attached);
    advance_anim_frame(obj, obj->subA, 0, 0);
    advance_anim_frame(obj, obj->subB, obj->together, 0);
    pair_turn_and_sample(obj, 0);
}

struct SyncMode
{
    u8 lo5 : 5;
    u8 mode : 3;
} __attribute__((packed));

/* Sets the second sub-object's sel (+0x353 bits 4-5) from the first one's. A first with sel 1-3
 * that isn't in pose 3 (+0x26 bits 2-3) passes its sel on unchanged. Otherwise, if the second is
 * in pose 3, it gets a base (0 for sel 0, or sel 1 with unk25C == -1; 1 for the rest) plus 1
 * unless it faces direction 2 or 6 (+2 bits 5-7, 8-way); if not, it gets 0 for sel 0-1 and 1
 * for sel 2-3. */
void sync_mode_353(struct Room *pair)
{
    struct FieldObj *second;
    struct FieldObj *first;
    u16 sel;
    u8 facing;

    second = pair->subB;
    facing = ((struct SyncMode *)&second->heading)->mode;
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
                    else
                    {
                        if (facing == 6 || facing == 2)
                        {
                            sel = first->u.bro.slowdown;
                            second->u.bro.slowdown = sel;
                        }
                        else
                            second->u.bro.slowdown = first->u.bro.slowdown + 1;
                    }
                }
                else
                {
                    second->u.bro.slowdown = 0;
                }
            }
            else
            {
                if (second->slopeDir == 3)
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
        }
        else
        {
            sel = first->u.bro.slowdown;
            second->u.bro.slowdown = sel;
        }
    }
    else
    {
        if (second->slopeDir == 3)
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
}

// Per-frame step for the pair's two sub-objects. While joined is clear and the A, B and
// D-pad keys are all enabled in gSys, a sub-object that is idle (flags35B bits 3-6 clear, unk4 0,
// party member unkE <= 1) is put into state 4. Any other sub-object with exhausted set gets
// its stage-3 id update instead.
void update_sub_objects(struct Room *pair)
{
    if (pair->subA->u.bro.joined ||
        (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) !=
            (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN))
    {
        if (pair->subA->u.bro.exhausted)
            obj_update_stage3_id(pair->subA);
        if (pair->subB->u.bro.exhausted)
            obj_update_stage3_id(pair->subB);
    }
    else
    {
        if ((!pair->subA->u.bro.mini && !pair->subA->u.bro.underground && !pair->subA->u.bro.waterFilled &&
             !pair->subA->u.bro.inBarrel) &&
            ((s16)pair->subA->action) == 0 && gParty->bros[pair->subA->index].hp <= 1)
            obj_start_state_4(pair->subA);
        else if (pair->subA->u.bro.exhausted)
            obj_update_stage3_id(pair->subA);
        if ((!pair->subB->u.bro.mini && !pair->subB->u.bro.underground && !pair->subB->u.bro.waterFilled &&
             !pair->subB->u.bro.inBarrel) &&
            ((s16)pair->subB->action) == 0 && gParty->bros[pair->subB->index].hp <= 1)
            obj_start_state_4(pair->subB);
        else if (pair->subB->u.bro.exhausted)
            obj_update_stage3_id(pair->subB);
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
        room->subA->u.bro.slot->unk16 |= 0x7F;
        room->subB->u.bro.slot->unk16 |= 0x7F;
    }
    else
    {
        room->subA->u.bro.slot->unk16 = 0;
        room->subB->u.bro.slot->unk16 = 0;
    }
    locked = room->entering != 0;
    if (room->phase != ROOM_IDLE)
    {
        if (room->entering)
        {
            update_sub_pair(room);
            if (!room->subA->u.bro.offMap)
                update_linked_pos(room->subA, room->entries, 0, ((ROOM_BYTE(room, 0xFB) >> 2) ^ 1) & 1);
            if ((room->together) && !room->subB->u.bro.offMap)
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
    if (room->underwater)
    {
        if (!(room->subA->moveMode || room->subA->moveHeld) &&
            !(room->subB->moveMode || room->subB->moveHeld))
        {
            if (((s16)room->subA->action) <= 1)
                room->subA->u.bro.maxZ = room->subA->posZ + 0x1E00;
            if (((s16)room->subB->action) <= 1)
                room->subB->u.bro.maxZ = room->subB->posZ + 0x1E00;
            if (((s16)room->subA->action) == 4 && ((s16)room->subB->action) == 4)
            {
                room->subA->walkSpeed = 0x200;
                room->subB->walkSpeed = 0x200;
            }
            else if (((s16)room->subA->action) <= 1 || ((s16)room->subB->action) <= 1)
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
    }
    if ((room->phase >= ROOM_ENTER && room->phase <= ROOM_FILL_WATER) || room->phase == ROOM_BATTLE ||
        room->phase == ROOM_MENU || room->phase == ROOM_FLAG || room->phase == ROOM_SIGN ||
        room->phase == ROOM_SCENE_MODE2)
    {
        switch ((s16)room->subA->action)
        {
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
        case 58:
        case 62:
        case 63:
        case 70:
        case 71:
        case 72:
            update_sub_state(room, (struct FieldObj *)room->subA);
            break;
        default:
            follow_obj_move_step(room, ((struct FieldObj *)room->keys));
            {
                struct FieldObj *s = room->subA;

                if (s->action == 3 || s->action == 4)
                {
                    s32 floor = (room->underwater) ? -0x200 : 0;

                    if (floor != 0 && s->speedZ < floor)
                        s->speedZ = floor;
                }
            }
            child_forward_obj_step_motion(room->subA, room->entries);
            if (((s16)room->subA->action) == 4 && !(room->subA->moveMode || room->subA->moveHeld))
            {
                if (room->subA->state == 4 && room->subA->sprite->flags.bits.animDone &&
                    --room->subA->u.bro.counter == 0)
                    room->subA->state = 5;
                if (room->subA->posZ + room->subA->zOffset > room->subA->u.bro.maxZ)
                    room->subA->zOffset = room->subA->u.bro.maxZ - room->subA->posZ;
            }
            break;
        }
        if (!(room->entering))
            update_sub_frame(room, room->subA);
        if (room->subA->u.bro.mini && ((s16)room->subA->action) <= 4)
        {
            hit = obj_find_hit_entry(room, (struct Desc *)room->subA);
            if (hit != -1)
            {
                if (room->subA->u.bro.attached->flags.bits.refresh ||
                    room->subA->u.bro.attached->spriteId != 0x54)
                {
                    obj_setup_aux_1054(room->subA);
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
        if (!(room->entering))
        {
            if (!locked)
                queue_sub_motion(room);
            if (!(room->entering) && room->subA->u.bro.canTurn && room->subA->jumpFrame == -1 &&
                !room->subA->moveMode)
                update_facing_bits(room->subA);
        }
        if (room->together)
        {
            struct FieldObj *s = room->subB;

            if (!(s->idOverridden || s->prevIdOverridden))
            {
                struct Sprite *spr = s->sprite;

                s->animSpeed = spr->animSpeed =
                    (((s16)s->action) == 1) ? (s->moveSpeed / 32) : room->animSpeed;
            }
        }
        switch ((s16)room->subB->action)
        {
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
        case 58:
        case 62:
        case 63:
        case 70:
        case 71:
        case 72:
            update_sub_state(room, (struct FieldObj *)room->subB);
            break;
        default:
            anchor_frame_update(room);
            {
                struct FieldObj *s = room->subB;

                if (s->action == 3 || s->action == 4)
                {
                    s32 floor = (room->underwater) ? -0x200 : 0;

                    if (floor != 0 && s->speedZ < floor)
                        s->speedZ = floor;
                }
            }
            child_forward_obj_step_motion(room->subB, room->entries);
            if (((s16)room->subB->action) == 4 && !(room->subB->moveMode || room->subB->moveHeld))
            {
                if (room->subB->state == 4 && room->subB->sprite->flags.bits.animDone &&
                    --room->subB->u.bro.counter == 0)
                    room->subB->state = 5;
                if (room->subB->posZ + room->subB->zOffset > room->subB->u.bro.maxZ)
                    room->subB->zOffset = room->subB->u.bro.maxZ - room->subB->posZ;
            }
            break;
        }
        if (!(room->together))
        {
            update_sub_frame(room, room->subB);
            if (!(room->entering) && room->subB->u.bro.canTurn)
                update_facing_bits(room->subB);
            scan_ledge_contact(room, room->subA);
            scan_ledge_contact(room, room->subB);
        }
        else if (!(room->entering))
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
                obj_stop_motion(room->subB);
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
            if ((room->catchUp) && ((room->subB->prev.zOffset == 0 && room->subB->zOffset > 0 &&
                                     room->subB->posZ + room->subB->zOffset <= room->subB->prev.posZ) ||
                                    room->subA->posZ == room->subB->posZ))
                room->catchUp = 0;
            if ((room->together) && !room->subA->u.bro.queueing && room->subB->jumpFrame == -1 &&
                room->subA->posZ + room->subA->zOffset < room->subB->posZ + room->subB->zOffset &&
                obj_compare_depth(room->subA, room->subB))
                room->catchUp = 1;
            scan_ledge_contact(room, room->subA);
        }
        if (!((room->unkF9_4 || room->unkF9_5)))
        {
            obj_update_contacts(room, room->subA, room->changingPlaces != 0);
            obj_update_contacts(room, room->subB, room->changingPlaces != 0);
        }
        if (room->phase == ROOM_PLAY && (room->unk208_3 && !room->together) &&
            room->pairMove != PAIR_MOVE_UNDERGROUND && !obj_on_tile_18((struct TileObj *)room->subB) &&
            (room->subA->zOffset == 0 || room->subA->standingOn != -1) &&
            (room->subB->zOffset == 0 || room->subB->standingOn != -1) &&
            (room->subA->posZ + room->subA->zOffset == room->subB->posZ + room->subB->zOffset ||
             (room->subA->layers & room->subB->layers) != 0))
        {
            s32 other;

            link = room->subA->u.bro.contactIndex;
            other = room->leader;
            if (link == (other ^ 1) && room->subA->u.bro.prevContactIndex == link &&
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
        if (!(room->changingPlaces) &&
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
    if (((s16)room->subA->action) <= 4)
        flags_obj_update_stage(room->subA, room->underwater != 0);
    if (((s16)room->subB->action) <= 4)
        flags_obj_update_stage(room->subB, room->underwater != 0);
    if ((room->underwater) && (room->together) && !(room->subA->moveMode || room->subA->moveHeld) &&
        !(room->subB->moveMode || room->subB->moveHeld) && ((s16)room->subA->action) <= 1 &&
        ((s16)room->subB->action) <= 1 && (room->subA->prev.action == 4 || room->subB->prev.action == 4))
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
        {
            OBJ_CALL(bro, resolveContacts, room->entries, room->entryCount, 1);
        }
    }
    else
    {
        if (!(room->changingPlaces) && room->charStart != 0)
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
    obj_advance_motion(bro);
    {
        OBJ_CALL(bro, stepTowardGoal);
    }
    snap_to_tile_edge((struct TileObj *)bro);
    update_linked_pos(bro, room->entries, 0, 0);
}
