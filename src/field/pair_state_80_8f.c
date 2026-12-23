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

/* The size of the bro who has been hit, for each frame: the width in 16ths, the height in parts of his own */
struct SquashSize
{
    s8 width;
    s8 height;
} __attribute__((packed));

extern struct SquashSize gSquashLuigiSizes[];
extern struct SquashSize gSquashMarioSizes[];

#define SQUASH_FRAMES 0x30
#define MARIO_HEIGHT 32
#define LUIGI_HEIGHT 36

/* Both go on with the next step (they run through the steps for Mario or through those for Luigi). */
#define NEXT_STEP(room)          \
    {                            \
        (room)->front->action++; \
        (room)->back->action++;  \
    }

/* The one behind hits the other with the hammer although he does not know a technique for it: the other is
 * flat for a while. */
void bros_start_squash(struct Room *room)
{
    bros_stop(room, 1, 1);
    bros_update_buttons(room, 1);

    if (room->front->index == 0)
    {
        BROS_SET_BUTTONS(room, ACTIONS_SQUASH_MARIO);
        BROS_SET_ACTION(room, BRO_SQUASH_MARIO_SWING);
    }
    else
    {
        BROS_SET_BUTTONS(room, ACTIONS_SQUASH_LUIGI);
        BROS_SET_ACTION(room, BRO_SQUASH_LUIGI_SWING);
    }
    BROS_ENGAGE(room);
    room->back->shadowOnGround = 1;
    room->back->airborne = 1;
    room->back->u.bro.onTileCorners = 1;
    room->maySwitch = 0;
    room->inAction = 1;
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, room->back->index == 0 ? BRO_SPRITE_MARIO_HAMMER : BRO_SPRITE_LUIGI_HAMMER);
    obj_jump_to_height(room->back, TO_PIXELS(OBJ_Z(room->front) - (OBJ_Z(room->back))) + 16,
                       BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    room->timer = 0;
    room->soundTimer = 30;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* One frame of it, for both bros' variants. */
void bros_step_squash(struct Room *room)
{
    if ((room->back->action >= BRO_SQUASH_LUIGI_SWING && room->back->action <= BRO_SQUASH_LUIGI_RECOVER) ||
        (room->back->action >= BRO_SQUASH_MARIO_SWING && room->back->action <= BRO_SQUASH_MARIO_RECOVER))
    {
        u8 flatBro = room->front->index;
        s32 ownHeight;
        s32 frames = SQUASH_FRAMES;
        struct SquashSize *sizes = gSquashLuigiSizes;
        if (flatBro == 0)
            sizes = gSquashMarioSizes;
        ownHeight = LUIGI_HEIGHT;
        if (flatBro == 0)
            ownHeight = MARIO_HEIGHT;
        room->front->sprite->scaleX = sizes[room->timer].width << 4;
        room->front->sprite->scaleY = (sizes[room->timer].height << 8) / ownHeight;
        room->front->spriteOfsY = room->front->sprite->scaleY > 0xFF ? 0 : -1;
        if (room->timer < frames)
            room->timer++;
    }

    switch (room->back->action)
    {
    case BRO_SQUASH_LUIGI_SWING:
    case BRO_SQUASH_MARIO_SWING:
        obj_step_jump(room->back);
        if (!room->noCombos)
        {
            s32 frontZ;

            if (OBJ_Z(room->back) < (frontZ = OBJ_Z(room->front)))
                room->back->zOffset = frontZ - room->back->posZ;
        }

        if (!room->back->sprite->flags.bits.animDone)
            break;
        NEXT_STEP(room);
        room->pauseTimer = 16;
        room->back->state = OBJ_STATE_STILL;
        room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    case BRO_SQUASH_LUIGI_PAUSE:
    case BRO_SQUASH_MARIO_PAUSE:
        if (--room->pauseTimer == 0)
        {
            NEXT_STEP(room);
            room->back->state = OBJ_STATE_STILL;
        }
        break;
    case BRO_SQUASH_LUIGI_LIFT:
    case BRO_SQUASH_MARIO_LIFT:
        room->back->zOffset += PIXELS(4);
        if ((room->pauseTimer += PIXELS(4)) >= PIXELS(18))
        {
            NEXT_STEP(room);
            room->back->state = OBJ_STATE_PLAY;
            room->back->sprite->animSpeed = ANIM_SPEED(15);
        }
        break;
    case BRO_SQUASH_LUIGI_RECOVER:
    case BRO_SQUASH_MARIO_RECOVER:
        /* he falls back down once the hammer is up */
        if (room->back->state == OBJ_STATE_STILL)
        {
            obj_step_jump(room->back);
            if (!room->noCombos)
            {
                s32 z = room->back->posZ;
                s32 frontZ;

                if (z + room->back->zOffset < (frontZ = OBJ_Z(room->front)))
                {
                    room->back->zOffset = frontZ - z;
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

        if (room->timer != SQUASH_FRAMES)
            break;
        if (room->back->jumpFrame != -1)
            break;
        NEXT_STEP(room);
        room->back->shadowOnGround = 0;
        room->maySwitch = 1;
        room->front->sprite->scaleX = SPRITE_FULL_SCALE;
        room->front->sprite->scaleY = SPRITE_FULL_SCALE;
        room->front->spriteOfsY = 0;
        room->back->state = OBJ_STATE_TURN_WALK;
        room->front->state = OBJ_STATE_TURN_WALK;

        BROS_SHOW_NORMAL(room->back, room->front);
        room->timer = 8;
        break;
    case BRO_SQUASH_LUIGI_WAIT:
    case BRO_SQUASH_MARIO_WAIT:
        if (--room->timer == 0)
        {
            NEXT_STEP(room);
            room->front->dir += 4;
            obj_jump_at_speed(room->front, 0x27A, DEFAULT_GRAVITY, -1);
            room->front->state = OBJ_STATE_PLAY;
        }
        break;
    case BRO_SQUASH_LUIGI_TURN:
    case BRO_SQUASH_MARIO_TURN:
    {
        s32 jumpFrame;

        obj_step_jump(room->front);
        obj_check_move_end(room->front);
        bro_settle_on_floor(room->front, room->entries, 0, 0);
        if ((jumpFrame = room->front->jumpFrame) != -1)
            break;
        NEXT_STEP(room);
        bro_set_sprite(room->front,
                       room->front->index == 0 ? BRO_SPRITE_MARIO_COMPLAIN : BRO_SPRITE_LUIGI_COMPLAIN);
        room->timer = 60;
        play_sound(room->front->index == 0 ? SOUND_MARIO_COMPLAINS : SOUND_LUIGI_COMPLAINS, jumpFrame);
        break;
    }
    case BRO_SQUASH_LUIGI_COMPLAIN:
    case BRO_SQUASH_MARIO_COMPLAIN:
        if (--room->timer == 0)
        {
            room->back->state = room->front->state = OBJ_STATE_TURN_WALK;

            BROS_SHOW_NORMAL(room->back, room->front);
            room->back->followsFloor = 0;
            if (!room->noCombos)
            {
                BACK_BRO_WALK_TO_FRONT(room, TO_PIXELS(room->front->posZ), room->back->moveSpeed);
            }
            NEXT_STEP(room);
        }
        break;
    case BRO_SQUASH_LUIGI_BACK:
    case BRO_SQUASH_MARIO_BACK:
        if (BRO_IS_CLEAR(room, room->back))
        {
            BRO_STOP_ON_PIXEL(room->back);
            BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
            BROS_SET_ACTION(room, ACTION_STAND);
            BROS_RELEASE(room);
            BRO_STAND_ON_FLOOR(room->back);
            room->inAction = 0;
            room->flying = 0;
            bros_line_up(room, 0);
        }
        else
        {
            BRO_WALK_ON(room, room->back);
        }
        break;
    }

    if (--room->soundTimer == 0)
        play_sound(SOUND_HAMMER_FLATTENS, -1);
}
