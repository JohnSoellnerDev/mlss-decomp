/* The spin jump, and the start of burying Luigi. */

#include "global.h"
#include "field/bros.h"
#include "struct/room.h"
#include "struct/vtable.h"
#include "field/pair_steps.h"
#include "hero/hero_follow.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "scene/entity_update.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "struct/bean_spot.h"
#include "field/pair_frame4_step.h"
#include "struct/sys.h"
#include "globals.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_sprite.h"

/* One frame of the spin jump, also on a peg and in a whirlwind. */
void bros_step_spin_jump(struct Room *room)
{
    u32 pad;

    switch (room->back->action)
    {
    case BRO_SPIN_ON_UP:
    case BRO_SPIN_ON_DOWN:
    case BRO_SPIN_BLOCKED_UP:
    case BRO_SPIN_BLOCKED_DOWN:
    case BRO_SPIN_OFF_UP:
    case BRO_SPIN_OFF_DOWN:
        back_bro_step_jump(room);
        break;
    case BRO_SPIN_READY:
    {
        u8 dir;

        pad = (room->keys->held & DPAD_ANY) >> 4;
        dir = gDpadHeadingTable[pad];
        if (dir == 0xFF)
            break;
        room->front->heading = dir;
        room->savedDir = dir >> 5;
        break;
    }
    case BRO_SPIN_LIFT:
        room->front->zOffset += 0x200;
        break;
    case BRO_SPIN_FLY:
        room->flightTime--;
        front_bro_steer(room, room->keys);
        bro_step_motion(room->front, room->entries);
        if (room->front->speedX != 0 || room->front->speedY != 0)
            room->savedDir = room->front->heading >> 5;
        break;
    case BRO_SPIN_FALL:
        obj_step_jump(room->front);
        break;
    case BRO_SPIN_TO_PEG:
        obj_step_move(room->front, room->entries);
        break;
    case BRO_SPIN_FROM_PEG:
        room->flightTime--;
    case BRO_SPIN_ON_PEG:
        pad = (room->keys->held & DPAD_ANY) >> 4;
        if (gTileCodeOffsets[pad * 2] != 0 || gTileCodeOffsets[pad * 2 + 1] != 0)
        {
            room->spinPad = pad;
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
        }
        if (room->back->action == BRO_SPIN_FROM_PEG)
        {
            room->front->speedX = room->front->moveSpeed * gTileCodeOffsets[room->spinPad * 2] / 256;
            room->front->speedY = room->front->moveSpeed * gTileCodeOffsets[room->spinPad * 2 + 1] / 256;
            bro_step_motion(room->front, room->entries);
        }
        break;
    case BRO_SPIN_TO_WHIRL:
        obj_step_move(room->front, room->entries);
        break;
    case BRO_SPIN_WHIRL_GLIDE:
        front_bro_steer(room, room->keys);
        bro_step_motion(room->front, room->entries);
        if (room->front->speedX != 0 || room->front->speedY != 0)
            room->savedDir = room->front->heading >> 5;
        break;
    }

    bro_resolve_room_contacts(room, room->front);
    obj_check_move_end(room->front);

    OBJ_CALL(room->front, stopAtTiles);
    if (room->front->action != BRO_SPIN_LIFT)
        bro_settle_on_floor(room->front, room->entries, 0, 0);

    if ((room->back->action >= BRO_SPIN_READY && room->back->action <= BRO_SPIN_FALL) ||
        (room->back->action >= BRO_SPIN_TO_PEG && room->back->action <= BRO_SPIN_FROM_PEG) ||
        (room->back->action >= BRO_SPIN_TO_WHIRL && room->back->action <= BRO_SPIN_WHIRL_GLIDE))
    {
        if (room->back->action > BRO_SPIN_READY && --room->spinTimer == 0)
        {
            room->front->dir++;
            if (room->back->action > BRO_SPIN_FROM_PEG)
            {
                room->spinTimer = 2;
            }
            else
            {
                room->spinTimer = room->front->action > BRO_SPIN_TO_PEG ? 1 : 2;
                room->spinTimer <<= room->underwater;
            }
        }
        room->back->onUpperFloor = room->front->onUpperFloor;
        room->back->heading = room->front->heading;
        room->back->dir = room->front->dir;
        room->back->posX = room->front->posX;
        room->back->posY = room->front->posY;
        room->back->posZ = room->front->posZ;
        room->back->zOffset = room->front->zOffset + 0x2000;
        room->back->cellX = room->front->cellX;
        room->back->cellY = room->front->cellY;
    }
    else
    {
        BRO_SETTLE_IN_ROOM(room, room->back);
    }

    switch (room->back->action)
    {
    case BRO_SPIN_ON_UP:
        BACK_BRO_CHECK_JUMP_ONTO(room, BRO_SPIN_ON_DOWN, BRO_SPIN_BLOCKED_UP, BRO_SPIN_BLOCKED_DOWN);
        break;
    case BRO_SPIN_ON_DOWN:
        if (obj_move_running(room->back))
            break;
        room->back->shadowKind = 0;
        BROS_SET_ACTION(room, BRO_SPIN_READY);
        break;
    case BRO_SPIN_READY:
        if (room->fastMoves || room_test_keys(room, KEYS_FRONT_BUTTON))
        {
            BACK_BRO_JUMP_BACK(room, 4, 8);
            room->back->shadowKind = 1;
            room->back->state = OBJ_STATE_WALK;
            room->front->heading = DIR8_HEADING(room->front->dir);
            room->front->state = OBJ_STATE_TURN_WALK;
            room->back->linkIndex = room->front->linkIndex;
            BROS_SET_ACTION(room, BRO_SPIN_OFF_UP);
            play_sound(SOUND_BRO_JUMP, -1);
        }
        else if (room_test_keys(room, KEYS_BACK_BUTTON))
        {
            room->spinTimer = 2 << room->underwater;
            room->spinZ = OBJ_Z(room->front) + 0xC00;
            room->front->followsFloor = 0;
            room->back->u.bro.canTurn = room->front->u.bro.canTurn = 0;
            room->back->u.bro.slowdown = room->front->u.bro.slowdown = 0;
            room->back->state = room->front->state = OBJ_STATE_WALK;
            BROS_SET_ACTION(room, BRO_SPIN_LIFT);
            play_sound(SOUND_SPIN, -1);
        }
        break;
    case BRO_SPIN_LIFT:
        if (OBJ_Z(room->front) < room->spinZ)
            break;
        room->front->zOffset = room->spinZ - room->front->posZ;
        room->flightTime = 0x30 << ROOM_UNDERWATER_U32(room);
        room->back->u.bro.busy = room->front->u.bro.busy = 0;
        room->front->jumpStartZ = room->front->posZ;
        room->front->jumpStartOffset = room->front->zOffset;
        room->front->moveSpeed = 0x200 >> ROOM_UNDERWATER_U32(room);
        BROS_JOIN_BOXES(room);
        BROS_SET_ACTION(room, BRO_SPIN_FLY);
        break;
    case BRO_SPIN_FROM_PEG:
        if (room->front->u.bro.contactIndex == -1)
        {
            room->back->autoPriority = 1;
            room->front->autoPriority = 1;
        }
    case BRO_SPIN_FLY:
        if (!room->fastMoves && (s8)room->flightTime != 0)
            break;
        room->front->followsFloor = 1;
        room->front->moveSpeed = room->walkSpeed;
        room->back->u.bro.busy = room->front->u.bro.busy = 1;
        BROS_SET_ACTION(room, BRO_SPIN_FALL);
        break;
    case BRO_SPIN_FALL:
    case BRO_SPIN_WHIRL_GLIDE:
    {
        s32 x;
        s32 y;
        s32 baseY;
        s32 vy;
        u32 dir;

        if (room->front->jumpFrame != -1)
            break;
        if (room->front->standingOn != -1 && room->entries[room->front->standingOn]->type == FIELD_OBJ_ENEMY)
            break;

        room->back->dir = room->front->dir = room->savedDir;

        room->back->heading = room->front->heading = DIR8_HEADING(room->savedDir);
        bro_update_slowdown(room->front);
        x = TO_PIXELS(room->back->posX) + gDirVectors[(dir = room->back->dir, dir ^= 4) * 2] / 16;
        vy = gDirVectors[dir * 2 + 1];
        baseY = TO_PIXELS(room->back->posY);
        if (room->front->u.bro.slowdown)
            y = baseY + vy / 32;
        else
            y = baseY + vy / 16;
        obj_jump_to_height(room->back, 4, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
        obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, x, y, 0, JUMP_FRAMES(room, 8));
        room->back->shadowKind = 1;
        room->back->u.bro.canTurn = room->front->u.bro.canTurn = 1;
        room->back->speedX = room->back->speedY = 0;
        room->front->speedX = room->front->speedY = 0;
        BROS_PART_BOXES(room);
        room->front->heading = DIR8_HEADING(room->front->dir);
        room->front->state = OBJ_STATE_TURN_WALK;
        room->back->linkIndex = room->front->linkIndex;
        BROS_SET_ACTION(room, BRO_SPIN_OFF_UP);
        play_sound(SOUND_BRO_JUMP, -1);
        break;
    }
    case BRO_SPIN_BLOCKED_UP:
        if (room->back->speedZ < 0)
        {
            obj_end_move(room->back);
            obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, room->returnX, room->returnY, 0,
                                    JUMP_FRAMES(room, 8));
            room->back->state = OBJ_STATE_WALK;
        }
    case BRO_SPIN_OFF_UP:
        if (room->back->speedZ < 0)
        {
            room->back->action++;
            room->front->action++;
        }
    case BRO_SPIN_BLOCKED_DOWN:
    case BRO_SPIN_OFF_DOWN:
    {
        u8 turn;

        if (!room->orderSwitched && obj_compare_depth(room->back, room->front))
        {
            BACK_BRO_UNDO_STEP_AT_HEIGHT(room);
            obj_end_move(room->back);
            room->back->linkIndex = room->back->u.bro.prevLinkIndex;
            room->orderSwitched = 1;
        }
        if (room->back->jumpFrame != -1)
            break;
        turn = 0;
        if (room->back->action == BRO_SPIN_OFF_DOWN)
            turn = 1;
        BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
        BROS_LAND(room);
        if (turn)
            bros_line_up(room, 0);
        break;
    }
    case BRO_SPIN_TO_PEG:
        if (obj_move_running(room->front))
            break;
        BROS_SET_ACTION(room, BRO_SPIN_ON_PEG);
        room->flightTime = 0x14;
        room->spinTimer = 1;
        break;
    case BRO_SPIN_ON_PEG:
        if ((gSys.keys[0].pressed & 0xF0) == 0)
            break;
        BROS_SET_ACTION(room, BRO_SPIN_FROM_PEG);
        room->front->moveSpeed = 0x300 >> room->underwater;
        room->flightTime = 0x40;
        sound_stop_song(SOUND_PEG);
        play_sound(SOUND_SPIN, -1);
        break;
    case BRO_SPIN_TO_WHIRL:
        if (obj_move_running(room->front))
            break;
        BROS_SET_ACTION(room, BRO_SPIN_WHIRL_UP);
        room->timer = 8;
        room->whirlSpeed = 0x80;
        break;
    case BRO_SPIN_WHIRL_UP:
        room->front->zOffset += room->whirlSpeed;
        if (OBJ_Z(room->front) >= room->spinZ)
        {
            BROS_SET_ACTION(room, BRO_SPIN_WHIRL_GLIDE);
            room->front->followsFloor = 1;
            room->entries[room->spinEntry]->autoPriority = 1;
            room->entries[room->spinEntry]->updateLevels = 1;
            room->back->autoPriority = 1;
            room->front->autoPriority = 1;
            obj_jump_at_speed(room->front, 0x11A, 10, -1);
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
            break;
        }
        if (room->whirlSpeed > 0x1FF)
            break;
        if (--room->timer != 0)
            break;
        switch (room->whirlSpeed)
        {
        case 0x80:
            room->whirlSpeed = 0x100;
            break;
        case 0x100:
            room->whirlSpeed = 0x200;
            break;
        }
        room->timer = 8;
        break;
    }
}

/* Mario hits Luigi into the ground with the hammer. */
void bros_start_bury(struct Room *room)
{
    bros_stop(room, 1, 1);
    bros_update_buttons(room, 1);
    BROS_SET_BUTTONS(room, ACTIONS_UNDERGROUND);
    BROS_SET_ACTION(room, BRO_BURY_SWING);
    BROS_ENGAGE(room);
    room->front->u.bro.underground = 1;
    room->front->airborne = 1;
    room->front->passesHardFloor = 0;
    room->front->passesLedges = 0;
    room->back->shadowOnGround = 1;
    room->back->airborne = 1;
    room->back->u.bro.onTileCorners = 1;
    room->maySwitch = 0;
    room->inAction = 1;
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_MARIO_HAMMER);
    obj_jump_to_height(room->back, 0x10, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    room->front->u.bro.button->savedPos[0] = room->front->u.bro.button->listPos[0];
    room->front->u.bro.button->listPos[0] = 0;
    room->pairMove = PAIR_MOVE_UNDERGROUND;
    play_sound(SOUND_HAMMER_SWING, -1);
    room->soundTimer = !room->underwater ? 0xA : 0x14;
}
