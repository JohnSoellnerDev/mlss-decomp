/* Frame-4 step of the pair and the start of its state 0x3B. */

#include "global.h"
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
#include "struct/hit_entry.h"
#include "field/pair_frame4_step.h"
#include "struct/sys.h"
#include "globals.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* the gravity of a pair jump, halved under water */
#define PAIR_JUMP_GRAVITY 0xEE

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

/* One frame of the spin jump (BRO_SPIN_JUMP and on), also on a peg and in a whirlwind. */
void bros_step_spin_jump(struct Room *obj)
{
    u32 pad;

    switch (obj->back->action)
    {
    case BRO_SPIN_ON_UP:
    case BRO_SPIN_ON_DOWN:
    case BRO_SPIN_BLOCKED_UP:
    case BRO_SPIN_BLOCKED_DOWN:
    case BRO_SPIN_OFF_UP:
    case BRO_SPIN_OFF_DOWN:
        obj_step_jump(obj->back);
        obj_step_move(obj->back, obj->entries);
        if (obj->fastMoves)
        {
            obj_step_jump(obj->back);
            obj_step_move(obj->back, obj->entries);
        }
        break;
    case BRO_SPIN_READY:
    {
        u8 dir;

        pad = (obj->keys->held & DPAD_ANY) >> 4;
        dir = gDpadHeadingTable[pad];
        if (dir == 0xFF)
            break;
        obj->front->heading = dir;
        obj->savedDir = dir >> 5;
        break;
    }
    case BRO_SPIN_LIFT:
        obj->front->zOffset += 0x200;
        break;
    case BRO_SPIN_FLY:
        obj->flightTime--;
        front_bro_steer(obj, obj->keys);
        bro_step_motion(obj->front, obj->entries);
        if (obj->front->speedX != 0 || obj->front->speedY != 0)
            obj->savedDir = obj->front->heading >> 5;
        break;
    case BRO_SPIN_FALL:
        obj_step_jump(obj->front);
        break;
    case BRO_SPIN_TO_PEG:
        obj_step_move(obj->front, obj->entries);
        break;
    case BRO_SPIN_FROM_PEG:
        obj->flightTime--;
    case BRO_SPIN_ON_PEG:
        pad = (obj->keys->held & DPAD_ANY) >> 4;
        if (gTileCodeOffsets[pad * 2] != 0 || gTileCodeOffsets[pad * 2 + 1] != 0)
        {
            obj->spinPad = pad;
            obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
        }
        if (obj->back->action == BRO_SPIN_FROM_PEG)
        {
            obj->front->speedX = obj->front->moveSpeed * gTileCodeOffsets[obj->spinPad * 2] / 256;
            obj->front->speedY = obj->front->moveSpeed * gTileCodeOffsets[obj->spinPad * 2 + 1] / 256;
            bro_step_motion(obj->front, obj->entries);
        }
        break;
    case BRO_SPIN_TO_WHIRL:
        obj_step_move(obj->front, obj->entries);
        break;
    case BRO_SPIN_WHIRL_GLIDE:
        front_bro_steer(obj, obj->keys);
        bro_step_motion(obj->front, obj->entries);
        if (obj->front->speedX != 0 || obj->front->speedY != 0)
            obj->savedDir = obj->front->heading >> 5;
        break;
    }

    bro_resolve_room_contacts(obj, obj->front);
    obj_check_move_end(obj->front);

    OBJ_CALL(obj->front, stopAtTiles);
    if (obj->front->action != BRO_SPIN_LIFT)
        bro_settle_on_floor(obj->front, obj->entries, 0, 0);

    if ((obj->back->action >= BRO_SPIN_READY && obj->back->action <= BRO_SPIN_FALL) ||
        (obj->back->action >= BRO_SPIN_TO_PEG && obj->back->action <= BRO_SPIN_FROM_PEG) ||
        (obj->back->action >= BRO_SPIN_TO_WHIRL && obj->back->action <= BRO_SPIN_WHIRL_GLIDE))
    {
        if (obj->back->action > BRO_SPIN_READY)
        {
            if (--obj->spinTimer == 0)
            {
                obj->front->dir++;
                if (obj->back->action > BRO_SPIN_FROM_PEG)
                {
                    obj->spinTimer = 2;
                }
                else
                {
                    obj->spinTimer = obj->front->action > BRO_SPIN_TO_PEG ? 1 : 2;
                    obj->spinTimer <<= obj->underwater;
                }
            }
        }
        obj->back->onUpperFloor = obj->front->onUpperFloor;
        obj->back->heading = obj->front->heading;
        obj->back->dir = obj->front->dir;
        obj->back->posX = obj->front->posX;
        obj->back->posY = obj->front->posY;
        obj->back->posZ = obj->front->posZ;
        obj->back->zOffset = obj->front->zOffset + 0x2000;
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
    case BRO_SPIN_ON_UP:
        if (obj->back->speedZ < 0)
        {
            if (HIT_ABOVE(obj->back))
            {
                u16 frames;

                obj->back->action = obj->front->action = BRO_SPIN_BLOCKED_DOWN;
                frames = obj->back->moveTime;
                obj_end_move(obj->back);
                obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0, frames);
                obj->back->state = 2;
            }
            else
            {
                obj->back->action = obj->front->action = BRO_SPIN_ON_DOWN;
            }
        }
        if (obj->back->action == BRO_SPIN_BLOCKED_DOWN)
            break;
        if (!obj->back->objSides && !obj->back->tileSides)
            break;
        obj->back->action = obj->front->action = BRO_SPIN_BLOCKED_UP;
        obj_end_move(obj->back);
        break;
    case BRO_SPIN_ON_DOWN:
        if (obj_move_running(obj->back))
            break;
        obj->back->shadowKind = 0;
        obj->back->action = obj->front->action = BRO_SPIN_READY;
        break;
    case BRO_SPIN_READY:
        if (obj->fastMoves || room_test_keys(obj, 0))
        {
            obj_jump_to_height(obj->back, 4, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
            obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0,
                                    obj->underwater ? 0xE : 8);
            obj->back->shadowKind = 1;
            obj->back->state = 2;
            obj->front->heading = obj->front->dir << 5;
            obj->front->state = 3;
            obj->back->linkIndex = obj->front->linkIndex;
            obj->back->action = obj->front->action = BRO_SPIN_OFF_UP;
            play_sound(0x2B, -1);
        }
        else if (room_test_keys(obj, 1))
        {
            obj->spinTimer = 2 << obj->underwater;
            obj->spinZ = obj->front->posZ + obj->front->zOffset + 0xC00;
            obj->front->followsFloor = 0;
            obj->back->u.bro.canTurn = obj->front->u.bro.canTurn = 0;
            obj->back->u.bro.slowdown = obj->front->u.bro.slowdown = 0;
            obj->back->state = obj->front->state = 2;
            obj->back->action = obj->front->action = BRO_SPIN_LIFT;
            play_sound(0x5D, -1);
        }
        break;
    case BRO_SPIN_LIFT:
    {
        s32 z = obj->front->posZ;

        if (z + obj->front->zOffset < obj->spinZ)
            break;
        obj->front->zOffset = obj->spinZ - z;
        obj->flightTime = 0x30 << ROOM_UNDERWATER_U32(obj);
        obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
        obj->front->jumpStartZ = obj->front->posZ;
        obj->front->jumpStartOffset = obj->front->zOffset;
        obj->front->moveSpeed = 0x200 >> ROOM_UNDERWATER_U32(obj);
        obj->front->boxHeight = obj->front->boxHeight + obj->back->boxHeight - 0x800;
        obj->front->tileBoxHeight = obj->front->tileBoxHeight + obj->back->tileBoxHeight - 0x800;
        obj->back->action = obj->front->action = BRO_SPIN_FLY;
        break;
    }
    case BRO_SPIN_FROM_PEG:
        if (obj->front->u.bro.contactIndex == -1)
        {
            obj->back->autoPriority = 1;
            obj->front->autoPriority = 1;
        }
    case BRO_SPIN_FLY:
        if (!obj->fastMoves && (s8)obj->flightTime != 0)
            break;
        obj->front->followsFloor = 1;
        obj->front->moveSpeed = obj->walkSpeed;
        obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
        obj->back->action = obj->front->action = BRO_SPIN_FALL;
        break;
    case BRO_SPIN_FALL:
    case BRO_SPIN_WHIRL_GLIDE:
    {
        s32 x;
        s32 y;
        s32 baseY;
        s32 vy;
        u32 dir;

        if (obj->front->jumpFrame != -1)
            break;
        if (obj->front->standingOn != -1 && obj->entries[obj->front->standingOn]->type == 3)
            break;

        obj->back->dir = obj->front->dir = obj->savedDir;

        obj->back->heading = obj->front->heading = obj->savedDir << 5;
        bro_update_slowdown(obj->front);
        x = obj->back->posX / 0x100 + gDirVectors[(dir = obj->back->dir, dir ^= 4) * 2] / 16;
        vy = gDirVectors[dir * 2 + 1];
        baseY = obj->back->posY / 0x100;
        if (obj->front->u.bro.slowdown)
            y = baseY + vy / 32;
        else
            y = baseY + vy / 16;
        obj_jump_to_height(obj->back, 4, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
        obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, x, y, 0, obj->underwater ? 0xE : 8);
        obj->back->shadowKind = 1;
        obj->back->u.bro.canTurn = obj->front->u.bro.canTurn = 1;
        obj->back->speedX = obj->back->speedY = 0;
        obj->front->speedX = obj->front->speedY = 0;
        obj->front->boxHeight = obj->front->boxHeight - obj->back->boxHeight + 0x800;
        obj->front->tileBoxHeight = obj->front->tileBoxHeight - obj->back->tileBoxHeight + 0x800;
        obj->front->heading = obj->front->dir << 5;
        obj->front->state = 3;
        obj->back->linkIndex = obj->front->linkIndex;
        obj->back->action = obj->front->action = BRO_SPIN_OFF_UP;
        play_sound(0x2B, -1);
        break;
    }
    case BRO_SPIN_BLOCKED_UP:
        if (obj->back->speedZ < 0)
        {
            obj_end_move(obj->back);
            obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0,
                                    obj->underwater ? 0xE : 8);
            obj->back->state = 2;
        }
    case BRO_SPIN_OFF_UP:
        if (obj->back->speedZ < 0)
        {
            obj->back->action++;
            obj->front->action++;
        }
    case BRO_SPIN_BLOCKED_DOWN:
    case BRO_SPIN_OFF_DOWN:
    {
        u8 turn;
        u32 zero;

        if (!obj->orderSwitched && obj_compare_depth(obj->back, obj->front))
        {
            obj->back->posX = obj->back->prev.posX & ~0xFF;
            obj->back->posY = obj->back->prev.posY & ~0xFF;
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
        if (obj->back->action == BRO_SPIN_OFF_DOWN)
            turn = 1;
        obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = zero = 0;
        obj->back->action = obj->front->action = zero;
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
    case BRO_SPIN_TO_PEG:
        if (obj_move_running(obj->front))
            break;
        obj->back->action = obj->front->action = BRO_SPIN_ON_PEG;
        obj->flightTime = 0x14;
        obj->spinTimer = 1;
        break;
    case BRO_SPIN_ON_PEG:
        if ((gSys.keys[0].pressed & 0xF0) == 0)
            break;
        obj->back->action = obj->front->action = BRO_SPIN_FROM_PEG;
        obj->front->moveSpeed = 0x300 >> obj->underwater;
        obj->flightTime = 0x40;
        sound_stop_song(0x8E);
        play_sound(0x5D, -1);
        break;
    case BRO_SPIN_TO_WHIRL:
        if (obj_move_running(obj->front))
            break;
        obj->back->action = obj->front->action = BRO_SPIN_WHIRL_UP;
        obj->timer = 8;
        obj->whirlSpeed = 0x80;
        break;
    case BRO_SPIN_WHIRL_UP:
        obj->front->zOffset += obj->whirlSpeed;
        if (obj->front->posZ + obj->front->zOffset >= obj->spinZ)
        {
            obj->back->action = obj->front->action = BRO_SPIN_WHIRL_GLIDE;
            obj->front->followsFloor = 1;
            obj->entries[obj->spinEntry]->autoPriority = 1;
            obj->entries[obj->spinEntry]->updateLevels = 1;
            obj->back->autoPriority = 1;
            obj->front->autoPriority = 1;
            obj_jump_at_speed(obj->front, 0x11A, 10, -1);
            obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
            break;
        }
        if (obj->whirlSpeed > 0x1FF)
            break;
        if (--obj->timer != 0)
            break;
        switch (obj->whirlSpeed)
        {
        case 0x80:
            obj->whirlSpeed = 0x100;
            break;
        case 0x100:
            obj->whirlSpeed = 0x200;
            break;
        }
        obj->timer = 8;
        break;
    }
}

/* Mario hits Luigi into the ground with the hammer. */
void bros_start_bury(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    pair_shift_advance(obj, 1);
    obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_UNDERGROUND;
    obj->back->action = obj->front->action = BRO_BURY_SWING;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    /* A's flags */
    obj->front->u.bro.underground = 1;
    obj->front->airborne = 1;
    obj->front->passesHardFloor = 0;
    obj->front->passesLedges = 0;
    /* B's flags */
    obj->back->shadowOnGround = 1;
    obj->back->airborne = 1;
    obj->back->u.bro.onTileCorners = 1;
    /* the pair's flags */
    obj->maySwitch = 0;
    obj->inAction = 1;
    /* B starts its move */
    obj->back->state = 4;
    bro_set_sprite(obj->back, 0x1025);
    obj_jump_to_height(obj->back, 0x10, 0xEE >> obj->underwater, obj->walkSpeed);
    obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->front->u.bro.button->savedPos[0] = obj->front->u.bro.button->listPos[0];
    obj->front->u.bro.button->listPos[0] = 0;
    obj->pairMove = PAIR_MOVE_UNDERGROUND;
    play_sound(0x3C, -1);
    obj->soundTimer = !obj->underwater ? 0xA : 0x14;
}
