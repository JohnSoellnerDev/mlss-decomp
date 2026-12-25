/* The high jump: Mario jumps onto Luigi, who throws him up. */

#include "global.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_walls.h"
#include "field/bros/bros.h"
#include "field/bros/bros_high_jump.h"
#include "field/bros/bros_walk.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_update.h"
#include "struct/bro_action.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* High jump: Mario jumps onto Luigi, who throws him up. */
void bros_start_high_jump(struct Room *room)
{
    s32 maxHeight;
    s32 jumpHeight;

    bros_halt(room);
    room->orderSwitched = 0;
    BACK_BRO_NOTE_RETURN(room);
    BACK_BRO_STAND_FOR_JUMP(room);
    BROS_SET_BUTTONS(room, ACTIONS_HIGH_JUMP);
    BROS_SET_ACTION(room, BRO_HIGH_JUMP_ON_UP);
    BROS_ENGAGE(room);

    /* 32 pixels higher than the other stands */
    maxHeight = 32;
    if (room->front->posZ > room->back->posZ && room->front->layers & room->back->layers)
        maxHeight = room->front->posZ - room->back->posZ + 32;

    jumpHeight = TO_PIXELS((OBJ_Z(room->front)) - (OBJ_Z(room->back))) + 32;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;
    BACK_BRO_JUMP_ONTO_FRONT(room, jumpHeight, 8);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

extern const s8 gHopCurveHeights[]; /* of the one below, HOP_STEPS frames */

#define HOP_STEPS 25

/* One frame of the high jump. */
void bros_step_high_jump(struct Room *room)
{
    s32 x;
    s32 y;
    s32 dy;
    u32 dir;
    u32 cameDown;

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
    { /* the one below goes down and up like a spring */
        s32 height = PIXELS(gHopCurveHeights[room->curveStep]);

        room->back->posZ = room->front->posZ;
        room->back->zOffset = room->front->zOffset + height - PIXELS(4);
        room->front->sprite->scaleY = height / 32;
        break;
    }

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
        BACK_BRO_RIDE(room, CARRY_HEIGHT);
    }
    else
    {
        BRO_SETTLE_IN_ROOM(room, room->back);
    }

    switch (room->back->action)
    {
    case BRO_HIGH_JUMP_ON_UP:
        BACK_BRO_CHECK_JUMP_ONTO(room, BRO_HIGH_JUMP_ON_DOWN, BRO_HIGH_JUMP_BLOCKED_UP,
                                 BRO_HIGH_JUMP_BLOCKED_DOWN);
        break;

    case BRO_HIGH_JUMP_ON_DOWN:
        if (obj_move_running(room->back))
            break;

        if (!bro_hits_tile(room->back))
        {
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_SPRING);
        }
        else
        {
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_LEAVE);
        }

        room->front->spriteOfsY = -1;
        room->back->shadowKind = SHADOW_NONE;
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
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_LEAVE);
        }
        else if (room_test_keys(room, KEYS_BACK_BUTTON))
        {
            /* not in the first and last 4 steps */
            if (room->curveStep >= 4 && room->curveStep <= HOP_STEPS - 4)
            {
                room->back->zOffset = room->front->zOffset + CARRY_HEIGHT;
                room->front->sprite->scaleY = FIXED(1);
                room->front->spriteOfsY = 0;
                room->back->u.bro.busy = room->front->u.bro.busy = 0;

                BRO_SNAP_TO_PIXEL(room->front);
                room->front->prev.posX = room->front->posX;
                room->front->prev.posY = room->front->posY;

                if (room->underwater)
                {
                    obj_jump_at_speed(room->front, FIXED(3.91), FIXED(0.125), -1);
                    room->front->moveSpeed = FIXED(0.5);
                }
                else
                {
                    obj_jump_at_speed(room->front, FIXED(7.37), DEFAULT_GRAVITY, -1);
                    room->front->moveSpeed = FIXED(1);
                }

                BROS_JOIN_BOXES(room);
                room->front->sprite->scaleX = FIXED(1);
                BROS_SET_ACTION(room, BRO_HIGH_JUMP_FLY_UP);
                play_sound(SOUND_HIGH_JUMP, -1);
            }
            else
            {
                BROS_SET_ACTION(room, BRO_HIGH_JUMP_MISSED);
            }
        }

    /* fall through */
    case BRO_HIGH_JUMP_MISSED:
    case BRO_HIGH_JUMP_LEAVE:
        if ((u8)++room->curveStep != HOP_STEPS)
            break;

        if (room->back->action == BRO_HIGH_JUMP_LEAVE)
        {
            BACK_BRO_JUMP_BACK(room, 4, 10);
            room->front->spriteOfsY = 0;
            room->back->shadowKind = SHADOW_SMALL;
            room->back->state = OBJ_STATE_WALK;
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_OFF_UP);
            play_sound(SOUND_BRO_JUMP, -1);
        }
        else
        {
            if (room->underwater)
                obj_jump_at_speed(room->back, FIXED(3.53), FIXED(0.21), -1);
            else
                obj_jump_at_speed(room->back, DEFAULT_JUMP_SPEED, DEFAULT_GRAVITY, -1);

            BROS_SET_ACTION(room, BRO_HIGH_JUMP_HOP_UP);
            play_sound(SOUND_BRO_JUMP, -1);
        }
        break;

    case BRO_HIGH_JUMP_HOP_UP:
        if (room->back->speedZ > 0)
            break;
        BROS_SET_ACTION(room, BRO_HIGH_JUMP_HOP_DOWN);
        break;

    case BRO_HIGH_JUMP_HOP_DOWN:

        if (room->back->zOffset > room->front->zOffset + CARRY_HEIGHT)
            break;

        BROS_SET_ACTION(room, BRO_HIGH_JUMP_SPRING);
        room->curveStep = 0;
        break;

    case BRO_HIGH_JUMP_FLY_UP: /* he above hits his head: both fall */
        if (HIT_ABOVE(room->back))
        {
            room->front->zOffset = room->back->zOffset - CARRY_HEIGHT;
            room->front->speedZ = -room->front->speedZ;
        }

        if (room->front->speedZ < 0)
        {
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_FLY_DOWN);
        }

    /* fall through */
    case BRO_HIGH_JUMP_FLY_DOWN:
        if (room->front->jumpFrame != -1)
            break;
        if (room->front->standingOn != -1 && room->entries[room->front->standingOn]->type == FIELD_OBJ_ENEMY)
            break;

        BRO_SNAP_TO_PIXEL(room->front);
        BRO_SNAP_TO_PIXEL(room->back); /* the one behind jumps down behind the other */
        x = TO_PIXELS(room->back->posX) + gDirVectors[(dir = room->back->dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = TO_PIXELS(room->back->posY) + (room->front->u.bro.slowdown ? dy / 32 : dy / 16);

        room->back->u.bro.busy = room->front->u.bro.busy = 1;
        room->back->speedX = room->back->speedY = 0;
        room->front->speedX = room->front->speedY = 0;
        room->front->moveSpeed = room->walkSpeed;
        obj_jump_to_height(room->back, 4, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);

        obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, x, y, 0, JUMP_FRAMES(room, 8));
        room->back->shadowKind = SHADOW_SMALL;
        room->back->state = OBJ_STATE_WALK;
        BROS_PART_BOXES(room);
        room->back->linkIndex = room->front->linkIndex;
        BROS_SET_ACTION(room, BRO_HIGH_JUMP_OFF_UP);
        play_sound(SOUND_BRO_JUMP, -1);
        break;

    case BRO_HIGH_JUMP_BLOCKED_UP:
        BACK_BRO_FALL_BACK(room);
        /* fall through */

    case BRO_HIGH_JUMP_OFF_UP:
        if (room->back->speedZ < 0)
        {
            BROS_NEXT_ACTION(room->back, room->front);
        }
        /* fall through */

    case BRO_HIGH_JUMP_BLOCKED_DOWN:
    case BRO_HIGH_JUMP_OFF_DOWN:
        if (!room->orderSwitched && obj_compare_depth(room->back, room->front))
        {
            BACK_BRO_UNDO_STEP_AT_HEIGHT(room);
            obj_end_move(room->back);
            room->back->linkIndex = room->back->u.bro.prevLinkIndex;
            room->orderSwitched = 1;
        }

        if (room->back->jumpFrame != -1)
            break;

        cameDown = room->back->action == BRO_HIGH_JUMP_OFF_DOWN;
        BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
        BROS_LAND(room);

        if (cameDown)
            bros_line_up(room, 0);
        break;
    }
}
