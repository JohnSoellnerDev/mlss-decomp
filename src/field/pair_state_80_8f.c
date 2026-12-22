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

/* Per tick of timer26E: A's sprite scale (x: entry << 4, y: (entry << 8) / divisor). */
struct RampEntry
{
    s8 scale4;
    s8 scale6;
} __attribute__((packed));

extern struct RampEntry gSquashLuigiSizes[];
extern struct RampEntry gSquashMarioSizes[];

/* The one behind hits the other with the hammer although he does not know a technique for it: the other is
 * flat for a while. */
void bros_start_squash(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    bros_update_buttons(obj, 1);

    if (obj->front->index == 0)
    {
        obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_SQUASH_MARIO;
        obj->back->action = obj->front->action = BRO_SQUASH_MARIO_SWING;
    }
    else
    {
        obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_SQUASH_LUIGI;
        obj->back->action = obj->front->action = BRO_SQUASH_LUIGI_SWING;
    }
    BROS_ENGAGE(obj);
    obj->back->shadowOnGround = 1;
    obj->back->airborne = 1;
    obj->back->u.bro.onTileCorners = 1;
    obj->maySwitch = 0;
    obj->inAction = 1;
    obj->back->state = 4;
    bro_set_sprite(obj->back, obj->back->index == 0 ? BRO_SPRITE_MARIO_HAMMER : BRO_SPRITE_LUIGI_HAMMER);
    obj_jump_to_height(
        obj->back,
        (obj->front->posZ + obj->front->zOffset - (obj->back->posZ + obj->back->zOffset)) / 0x100 + 0x10,
        BRO_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
    obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->timer = 0;
    obj->soundTimer = 0x1E;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* One frame of it, for both bros' variants. */
void bros_step_squash(struct Room *obj)
{
    if ((obj->back->action >= BRO_SQUASH_LUIGI_SWING && obj->back->action <= BRO_SQUASH_LUIGI_RECOVER) ||
        (obj->back->action >= BRO_SQUASH_MARIO_SWING && obj->back->action <= BRO_SQUASH_MARIO_RECOVER))
    {
        u8 group = obj->front->index;
        struct RampEntry *table;
        s32 divisor;
        s32 rampEnd = 0x30;

        table = gSquashLuigiSizes;
        if (group == 0)
            table = gSquashMarioSizes;
        divisor = 0x24;
        if (group == 0)
            divisor = 0x20;
        obj->front->sprite->scaleX = table[obj->timer].scale4 << 4;
        obj->front->sprite->scaleY = (table[obj->timer].scale6 << 8) / divisor;
        obj->front->spriteOfsY = obj->front->sprite->scaleY > 0xFF ? 0 : -1;
        if (obj->timer < rampEnd)
            obj->timer++;
    }

    switch (obj->back->action)
    {
    case BRO_SQUASH_LUIGI_SWING:
    case BRO_SQUASH_MARIO_SWING:
    {
        struct FieldObj **slotB = &obj->back;

        obj_step_jump(*slotB);
        if (!obj->noCombos)
        {
            s32 z = (*slotB)->posZ;
            s32 topA;

            if (z + (*slotB)->zOffset < (topA = obj->front->posZ + obj->front->zOffset))
                (*slotB)->zOffset = topA - z;
        }

        if (!obj->back->sprite->flags.bits.animDone)
            break;
        obj->front->action++;
        obj->back->action++;
        obj->pauseTimer = 0x10;
        obj->back->state = 0;
        obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    }
    case BRO_SQUASH_LUIGI_PAUSE:
    case BRO_SQUASH_MARIO_PAUSE:
        if (--obj->pauseTimer == 0)
        {
            obj->front->action++;
            obj->back->action++;
            obj->back->state = 0;
        }
        break;
    case BRO_SQUASH_LUIGI_LIFT:
    case BRO_SQUASH_MARIO_LIFT:

        obj->back->zOffset += 0x400;
        if ((obj->pauseTimer += 0x400) > 0x11FF)
        {
            obj->front->action++;
            obj->back->action++;
            obj->back->state = 1;
            obj->back->sprite->animSpeed = 0xF0;
        }
        break;
    case BRO_SQUASH_LUIGI_RECOVER:
    case BRO_SQUASH_MARIO_RECOVER:

        if (obj->back->state == 0)
        {
            obj_step_jump(obj->back);
            if (!obj->noCombos)
            {
                s32 z = obj->back->posZ;
                s32 topA;

                if (z + obj->back->zOffset < (topA = obj->front->posZ + obj->front->zOffset))
                {
                    obj->back->zOffset = topA - z;
                    obj->back->jumpFrame = -1;
                }
            }
        }
        else if (obj->back->sprite->frame == 0)
        {
            obj->back->state = 0;
            bro_set_sprite(obj->back, BRO_SPRITE_NORMAL(obj->back));
            obj->back->shadowOnGround = 0;
            obj_jump_at_speed(obj->back, 0, -1, -1);
            obj->back->jumpStartZ = obj->front->posZ;
        }

        if (obj->timer != 0x30)
            break;
        if (obj->back->jumpFrame != -1)
            break;
        obj->front->action++;
        obj->back->action++;
        obj->back->shadowOnGround = 0;
        obj->maySwitch = 1;
        obj->front->sprite->scaleX = 0x100;
        obj->front->sprite->scaleY = 0x100;
        obj->front->spriteOfsY = 0;
        obj->back->state = 3;
        obj->front->state = 3;

        if (obj->back->index == 0)
        {
            bro_set_sprite(obj->back, BRO_SPRITE_MARIO);
            bro_set_sprite(obj->front, BRO_SPRITE_LUIGI);
        }
        else
        {
            bro_set_sprite(obj->back, BRO_SPRITE_LUIGI);
            bro_set_sprite(obj->front, BRO_SPRITE_MARIO);
        }
        obj->timer = 8;
        break;
    case BRO_SQUASH_LUIGI_WAIT:
    case BRO_SQUASH_MARIO_WAIT:
        if (--obj->timer == 0)
        {
            obj->front->action++;
            obj->back->action++;
            obj->front->dir += 4;
            obj_jump_at_speed(obj->front, 0x27A, 0x75, -1);
            obj->front->state = 1;
        }
        break;
    case BRO_SQUASH_LUIGI_TURN:
    case BRO_SQUASH_MARIO_TURN:
    {
        struct FieldObj **slotA = &obj->front;
        s32 entry;

        obj_step_jump(*slotA);
        obj_check_move_end(*slotA);
        bro_settle_on_floor(*slotA, obj->entries, 0, 0);
        if ((entry = (*slotA)->jumpFrame) != -1)
            break;
        (*slotA)->action++;
        obj->back->action++;
        bro_set_sprite(*slotA, (*slotA)->index == 0 ? BRO_SPRITE_MARIO_COMPLAIN : BRO_SPRITE_LUIGI_COMPLAIN);
        obj->timer = 0x3C;
        play_sound((*slotA)->index == 0 ? 0xF0 : 0xFE, entry);
        break;
    }
    case BRO_SQUASH_LUIGI_COMPLAIN:
    case BRO_SQUASH_MARIO_COMPLAIN:
        if (--obj->timer == 0)
        {
            obj->back->state = obj->front->state = 3;

            if (obj->back->index == 0)
            {
                bro_set_sprite(obj->back, BRO_SPRITE_MARIO);
                bro_set_sprite(obj->front, BRO_SPRITE_LUIGI);
            }
            else
            {
                bro_set_sprite(obj->back, BRO_SPRITE_LUIGI);
                bro_set_sprite(obj->front, BRO_SPRITE_MARIO);
            }
            obj->back->followsFloor = 0;
            if (!obj->noCombos)
            {
                obj_start_straight_move(obj->back, MOVE_BY_SPEED, 0, obj->front->posX / 0x100,
                                        obj->front->posY / 0x100, obj->front->posZ / 0x100,
                                        obj->back->moveSpeed);
            }
            obj->front->action++;
            obj->back->action++;
        }
        break;
    case BRO_SQUASH_LUIGI_BACK:
    case BRO_SQUASH_MARIO_BACK:
    {
        struct FieldObj **slotB = &obj->back;

        if (!((bro_is_stuck(obj, *slotB) || ((*slotB)->zOffset != 0 && (*slotB)->standingOn == -1)) &&
              obj_move_running(*slotB)))
        {
            struct FieldObj **slotB2 = &obj->back;
            u8 *fa;
            u8 *fb;
            u16 zero;

            if (obj_move_running(*slotB2) == 1)
            {
                BRO_SNAP_TO_PIXEL(obj->back);
            }
            obj_end_move(*slotB2);
            fb = (u8 *)(*slotB2)->u.bro.button;
            fa = (u8 *)obj->front->u.bro.button;
            zero = 0;
            fa[0] = zero;
            fb[0] = zero;
            (*slotB2)->action = obj->front->action = zero;
            (*slotB2)->u.bro.joined = obj->front->u.bro.joined = 0;
            (*slotB2)->u.bro.busy = obj->front->u.bro.busy = 0;
            (*slotB2)->airborne = 0;
            (*slotB2)->followsFloor = 1;
            (*slotB2)->u.bro.onTileCorners = 0;
            obj->inAction = 0;
            obj->flying = 0;
            bros_line_up(obj, 0);
        }
        else
        {
            obj_step_move(*slotB, obj->entries);
            obj_check_move_end(*slotB);
            bro_settle_on_floor(*slotB, obj->entries, 0, 0);
        }
        break;
    }
    }

    if (--obj->soundTimer == 0)
        play_sound(0xD6, -1);
}
