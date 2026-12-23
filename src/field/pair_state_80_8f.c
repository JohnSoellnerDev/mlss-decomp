/* The hammer on a brother before its technique is learned: he is flat for a while and complains. */

#include "global.h"
#include "field/bros.h"
#include "struct/room.h"
#include "hero/hero_follow.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "field/pair_state_80_8f.h"
#include "struct/vtable.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_sprite.h"

/* The size of the bro who has been hit, for each frame: x in 16ths, y as in bros_step_squash */
struct RampEntry
{
    s8 scale4;
    s8 scale6;
} __attribute__((packed));

extern struct RampEntry gSquashLuigiSizes[];
extern struct RampEntry gSquashMarioSizes[];

/* The one behind hits the other with the hammer although he does not know a technique for it: the other is
 * flat for a while. */
void bros_start_squash(struct Room *room)
{
    bros_stop(room, 1, 1);
    bros_update_buttons(room, 1);

    if (room->front->index == 0)
    {
        room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_SQUASH_MARIO;
        room->back->action = room->front->action = BRO_SQUASH_MARIO_SWING;
    }
    else
    {
        room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_SQUASH_LUIGI;
        room->back->action = room->front->action = BRO_SQUASH_LUIGI_SWING;
    }
    BROS_ENGAGE(room);
    room->back->shadowOnGround = 1;
    room->back->airborne = 1;
    room->back->u.bro.onTileCorners = 1;
    room->maySwitch = 0;
    room->inAction = 1;
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, room->back->index == 0 ? BRO_SPRITE_MARIO_HAMMER : BRO_SPRITE_LUIGI_HAMMER);
    obj_jump_to_height(
        room->back,
        TO_PIXELS(room->front->posZ + room->front->zOffset - (room->back->posZ + room->back->zOffset)) + 0x10,
        BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    room->timer = 0;
    room->soundTimer = 0x1E;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* One frame of it, for both bros' variants. */
void bros_step_squash(struct Room *room)
{
    if ((room->back->action >= BRO_SQUASH_LUIGI_SWING && room->back->action <= BRO_SQUASH_LUIGI_RECOVER) ||
        (room->back->action >= BRO_SQUASH_MARIO_SWING && room->back->action <= BRO_SQUASH_MARIO_RECOVER))
    {
        u8 group = room->front->index;
        s32 divisor;
        s32 rampEnd = 0x30;
        struct RampEntry *table = gSquashLuigiSizes;

        if (group == 0)
            table = gSquashMarioSizes;
        divisor = 0x24;
        if (group == 0)
            divisor = 0x20;
        room->front->sprite->scaleX = table[room->timer].scale4 << 4;
        room->front->sprite->scaleY = (table[room->timer].scale6 << 8) / divisor;
        room->front->spriteOfsY = room->front->sprite->scaleY > 0xFF ? 0 : -1;
        if (room->timer < rampEnd)
            room->timer++;
    }

    switch (room->back->action)
    {
    case BRO_SQUASH_LUIGI_SWING:
    case BRO_SQUASH_MARIO_SWING:
        obj_step_jump(room->back);
        if (!room->noCombos)
        {
            s32 topA;

            if (room->back->posZ + room->back->zOffset < (topA = room->front->posZ + room->front->zOffset))
                room->back->zOffset = topA - room->back->posZ;
        }

        if (!room->back->sprite->flags.bits.animDone)
            break;
        room->front->action++;
        room->back->action++;
        room->pauseTimer = 0x10;
        room->back->state = OBJ_STATE_STILL;
        room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    case BRO_SQUASH_LUIGI_PAUSE:
    case BRO_SQUASH_MARIO_PAUSE:
        if (--room->pauseTimer == 0)
        {
            room->front->action++;
            room->back->action++;
            room->back->state = OBJ_STATE_STILL;
        }
        break;
    case BRO_SQUASH_LUIGI_LIFT:
    case BRO_SQUASH_MARIO_LIFT:

        room->back->zOffset += 0x400;
        if ((room->pauseTimer += 0x400) > 0x11FF)
        {
            room->front->action++;
            room->back->action++;
            room->back->state = OBJ_STATE_PLAY;
            room->back->sprite->animSpeed = 0xF0;
        }
        break;
    case BRO_SQUASH_LUIGI_RECOVER:
    case BRO_SQUASH_MARIO_RECOVER:

        if (room->back->state == OBJ_STATE_STILL)
        {
            obj_step_jump(room->back);
            if (!room->noCombos)
            {
                s32 z = room->back->posZ;
                s32 topA;

                if (z + room->back->zOffset < (topA = room->front->posZ + room->front->zOffset))
                {
                    room->back->zOffset = topA - z;
                    room->back->jumpFrame = -1;
                }
            }
        }
        else if (room->back->sprite->frame == 0)
        {
            room->back->state = OBJ_STATE_STILL;
            bro_set_sprite(room->back, BRO_SPRITE_NORMAL(room->back));
            room->back->shadowOnGround = 0;
            obj_jump_at_speed(room->back, 0, -1, -1);
            room->back->jumpStartZ = room->front->posZ;
        }

        if (room->timer != 0x30)
            break;
        if (room->back->jumpFrame != -1)
            break;
        room->front->action++;
        room->back->action++;
        room->back->shadowOnGround = 0;
        room->maySwitch = 1;
        room->front->sprite->scaleX = 0x100;
        room->front->sprite->scaleY = 0x100;
        room->front->spriteOfsY = 0;
        room->back->state = OBJ_STATE_TURN_WALK;
        room->front->state = OBJ_STATE_TURN_WALK;

        if (room->back->index == 0)
        {
            bro_set_sprite(room->back, BRO_SPRITE_MARIO);
            bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
        }
        else
        {
            bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
            bro_set_sprite(room->front, BRO_SPRITE_MARIO);
        }
        room->timer = 8;
        break;
    case BRO_SQUASH_LUIGI_WAIT:
    case BRO_SQUASH_MARIO_WAIT:
        if (--room->timer == 0)
        {
            room->front->action++;
            room->back->action++;
            room->front->dir += 4;
            obj_jump_at_speed(room->front, 0x27A, 0x75, -1);
            room->front->state = OBJ_STATE_PLAY;
        }
        break;
    case BRO_SQUASH_LUIGI_TURN:
    case BRO_SQUASH_MARIO_TURN:
    {
        s32 entry;

        obj_step_jump(room->front);
        obj_check_move_end(room->front);
        bro_settle_on_floor(room->front, room->entries, 0, 0);
        if ((entry = room->front->jumpFrame) != -1)
            break;
        room->front->action++;
        room->back->action++;
        bro_set_sprite(room->front,
                       room->front->index == 0 ? BRO_SPRITE_MARIO_COMPLAIN : BRO_SPRITE_LUIGI_COMPLAIN);
        room->timer = 0x3C;
        play_sound(room->front->index == 0 ? 0xF0 : 0xFE, entry);
        break;
    }
    case BRO_SQUASH_LUIGI_COMPLAIN:
    case BRO_SQUASH_MARIO_COMPLAIN:
        if (--room->timer == 0)
        {
            room->back->state = room->front->state = OBJ_STATE_TURN_WALK;

            if (room->back->index == 0)
            {
                bro_set_sprite(room->back, BRO_SPRITE_MARIO);
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
            }
            else
            {
                bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
                bro_set_sprite(room->front, BRO_SPRITE_MARIO);
            }
            room->back->followsFloor = 0;
            if (!room->noCombos)
            {
                obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(room->front->posX),
                                        TO_PIXELS(room->front->posY), TO_PIXELS(room->front->posZ),
                                        room->back->moveSpeed);
            }
            room->front->action++;
            room->back->action++;
        }
        break;
    case BRO_SQUASH_LUIGI_BACK:
    case BRO_SQUASH_MARIO_BACK:
        if (!((bro_is_stuck(room, room->back) ||
               (room->back->zOffset != 0 && room->back->standingOn == -1)) &&
              obj_move_running(room->back)))
        {
            if (obj_move_running(room->back) == 1)
            {
                BRO_SNAP_TO_PIXEL(room->back);
            }
            obj_end_move(room->back);
            room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_NORMAL;
            room->back->action = room->front->action = ACTION_STAND;
            room->back->u.bro.joined = room->front->u.bro.joined = 0;
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
            room->back->airborne = 0;
            room->back->followsFloor = 1;
            room->back->u.bro.onTileCorners = 0;
            room->inAction = 0;
            room->flying = 0;
            bros_line_up(room, 0);
        }
        else
        {
            obj_step_move(room->back, room->entries);
            obj_check_move_end(room->back);
            bro_settle_on_floor(room->back, room->entries, 0, 0);
        }
        break;
    }

    if (--room->soundTimer == 0)
        play_sound(0xD6, -1);
}
