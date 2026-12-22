/* Pair starts for states 0x80 and 0x88 and the B-part ramp steps for states 0x80 to 0x8F. */

#include "global.h"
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

/* Per tick of timer26E: A's sprite scale (x: entry << 4, y: (entry << 8) / divisor). */
struct RampEntry
{
    s8 scale4;
    s8 scale6;
} __attribute__((packed));

extern struct RampEntry gRampTableGroupNonzero[];
extern struct RampEntry gRampTableGroupZero[];

/* Steps the state slots and the animation of A (which bit 0) and/or B (which 2 or 3). */
static inline void pair_shift_advance(struct Room *obj, u8 which)
{
    if (which & 1)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if (which > 1)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, obj->together, 0);
    }
}

/* Starts the pair's state 0x88 (bro 0 in front) or 0x80: both parts show frame 0x0F or 0x0E and get the busy
 * flags, B gets its id (0x1025 or 0x103F) and jumps onto A, slot 0x3C is set and timer272 starts at 30. */
void pair_state_80_start(struct Room *obj)
{
    update_pair_facing(obj, 1, 1);
    pair_shift_advance(obj, 1);

    if (obj->subA->index == 0)
    {
        obj->subB->u.bro.slot->actionSet = obj->subA->u.bro.slot->actionSet = ACTIONS_SQUASH_MARIO;
        obj->subB->action = obj->subA->action = BRO_SQUASH_MARIO_SWING;
    }
    else
    {
        obj->subB->u.bro.slot->actionSet = obj->subA->u.bro.slot->actionSet = ACTIONS_SQUASH_LUIGI;
        obj->subB->action = obj->subA->action = BRO_SQUASH_LUIGI_SWING;
    }
    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    obj->subB->shadowOnGround = 1;
    obj->subB->airborne = 1;
    obj->subB->u.bro.onTileCorners = 1;
    obj->maySwitch = 0;
    obj->inAction = 1;
    obj->subB->state = 4;
    bro_set_sprite(obj->subB, obj->subB->index == 0 ? 0x1025 : 0x103F);
    motion_obj_set_move_target(
        obj->subB,
        (obj->subA->posZ + obj->subA->zOffset - (obj->subB->posZ + obj->subB->zOffset)) / 0x100 + 0x10,
        0xEE >> obj->underwater, obj->move100);
    obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->timer26E = 0;
    obj->timer272 = 0x1E;
    play_sound(0x3C, -1);
}

/* One frame of B's states 0x80-0x8F (0x80-0x87 and 0x88-0x8F run the same steps): in the first four states
 * A's sprite is scaled from a ramp table while timer26E counts up to 48. Then B lifts onto A, waits, rises,
 * settles on A and both bros get their ids; A jumps off and B follows until the pair stops. timer272 counts
 * down and sets slot 0xD6 when it runs out. */
void pair_b_state_80_8f(struct Room *obj)
{
    if ((obj->subB->action >= BRO_SQUASH_LUIGI_SWING && obj->subB->action <= BRO_SQUASH_LUIGI_RECOVER) ||
        (obj->subB->action >= BRO_SQUASH_MARIO_SWING && obj->subB->action <= BRO_SQUASH_MARIO_RECOVER))
    {
        u8 group = obj->subA->index;
        struct RampEntry *table;
        s32 divisor;
        s32 rampEnd = 0x30;

        table = gRampTableGroupNonzero;
        if (group == 0)
            table = gRampTableGroupZero;
        divisor = 0x24;
        if (group == 0)
            divisor = 0x20;
        obj->subA->sprite->scaleX = table[obj->timer26E].scale4 << 4;
        obj->subA->sprite->scaleY = (table[obj->timer26E].scale6 << 8) / divisor;
        obj->subA->spriteOfsY = obj->subA->sprite->scaleY > 0xFF ? 0 : -1;
        if (obj->timer26E < rampEnd)
            obj->timer26E++;
    }

    switch (obj->subB->action)
    {
    case BRO_SQUASH_LUIGI_SWING:
    case BRO_SQUASH_MARIO_SWING:
    {
        struct FieldObj **slotB = &obj->subB;

        motion_obj_step_motion(*slotB);
        if (!obj->noCombos)
        {
            s32 z = (*slotB)->posZ;
            s32 topA;

            if (z + (*slotB)->zOffset < (topA = obj->subA->posZ + obj->subA->zOffset))
                (*slotB)->zOffset = topA - z;
        }

        if (!obj->subB->sprite->flags.bits.animDone)
            break;
        obj->subA->action++;
        obj->subB->action++;
        obj->count270 = 0x10;
        obj->subB->state = 0;
        obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    }
    case BRO_SQUASH_LUIGI_PAUSE:
    case BRO_SQUASH_MARIO_PAUSE:
        if (--obj->count270 == 0)
        {
            obj->subA->action++;
            obj->subB->action++;
            obj->subB->state = 0;
        }
        break;
    case BRO_SQUASH_LUIGI_LIFT:
    case BRO_SQUASH_MARIO_LIFT:

        obj->subB->zOffset += 0x400;
        if ((obj->count270 += 0x400) > 0x11FF)
        {
            obj->subA->action++;
            obj->subB->action++;
            obj->subB->state = 1;
            obj->subB->sprite->animSpeed = 0xF0;
        }
        break;
    case BRO_SQUASH_LUIGI_RECOVER:
    case BRO_SQUASH_MARIO_RECOVER:

        if (obj->subB->state == 0)
        {
            motion_obj_step_motion(obj->subB);
            if (!obj->noCombos)
            {
                s32 z = obj->subB->posZ;
                s32 topA;

                if (z + obj->subB->zOffset < (topA = obj->subA->posZ + obj->subA->zOffset))
                {
                    obj->subB->zOffset = topA - z;
                    obj->subB->jumpFrame = -1;
                }
            }
        }
        else if (obj->subB->sprite->frame == 0)
        {
            obj->subB->state = 0;
            bro_set_sprite(obj->subB, obj->subB->index == 0 ? 0x1001 : 0x1002);
            obj->subB->shadowOnGround = 0;
            obj_init_motion(obj->subB, 0, -1, -1);
            obj->subB->jumpStartZ = obj->subA->posZ;
        }

        if (obj->timer26E != 0x30)
            break;
        if (obj->subB->jumpFrame != -1)
            break;
        obj->subA->action++;
        obj->subB->action++;
        obj->subB->shadowOnGround = 0;
        obj->maySwitch = 1;
        obj->subA->sprite->scaleX = 0x100;
        obj->subA->sprite->scaleY = 0x100;
        obj->subA->spriteOfsY = 0;
        obj->subB->state = 3;
        obj->subA->state = 3;

        if (obj->subB->index == 0)
        {
            bro_set_sprite(obj->subB, 0x1001);
            bro_set_sprite(obj->subA, 0x1002);
        }
        else
        {
            bro_set_sprite(obj->subB, 0x1002);
            bro_set_sprite(obj->subA, 0x1001);
        }
        obj->timer26E = 8;
        break;
    case BRO_SQUASH_LUIGI_WAIT:
    case BRO_SQUASH_MARIO_WAIT:
        if (--obj->timer26E == 0)
        {
            obj->subA->action++;
            obj->subB->action++;
            obj->subA->dir += 4;
            obj_init_motion(obj->subA, 0x27A, 0x75, -1);
            obj->subA->state = 1;
        }
        break;
    case BRO_SQUASH_LUIGI_TURN:
    case BRO_SQUASH_MARIO_TURN:
    {
        struct FieldObj **slotA = &obj->subA;
        s32 entry;

        motion_obj_step_motion(*slotA);
        obj_check_move_end(*slotA);
        update_linked_pos(*slotA, obj->entries, 0, 0);
        if ((entry = (*slotA)->jumpFrame) != -1)
            break;
        (*slotA)->action++;
        obj->subB->action++;
        bro_set_sprite(*slotA, (*slotA)->index == 0 ? 0x1066 : 0x1084);
        obj->timer26E = 0x3C;
        play_sound((*slotA)->index == 0 ? 0xF0 : 0xFE, entry);
        break;
    }
    case BRO_SQUASH_LUIGI_COMPLAIN:
    case BRO_SQUASH_MARIO_COMPLAIN:
        if (--obj->timer26E == 0)
        {
            obj->subB->state = obj->subA->state = 3;

            if (obj->subB->index == 0)
            {
                bro_set_sprite(obj->subB, 0x1001);
                bro_set_sprite(obj->subA, 0x1002);
            }
            else
            {
                bro_set_sprite(obj->subB, 0x1002);
                bro_set_sprite(obj->subA, 0x1001);
            }
            obj->subB->followsFloor = 0;
            if (!obj->noCombos)
            {
                obj_start_straight_move(obj->subB, 1, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100,
                                        obj->subA->posZ / 0x100, obj->subB->moveSpeed);
            }
            obj->subA->action++;
            obj->subB->action++;
        }
        break;
    case BRO_SQUASH_LUIGI_BACK:
    case BRO_SQUASH_MARIO_BACK:
    {
        struct FieldObj **slotB = &obj->subB;

        if (!((overlaps_entry_lists(obj, *slotB) || ((*slotB)->zOffset != 0 && (*slotB)->standingOn == -1)) &&
              obj_move_running(*slotB)))
        {
            struct FieldObj **slotB2 = &obj->subB;
            u8 *fa;
            u8 *fb;
            u16 zero;

            if (obj_move_running(*slotB2) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_end_move(*slotB2);
            fb = (u8 *)(*slotB2)->u.bro.slot;
            fa = (u8 *)obj->subA->u.bro.slot;
            zero = 0;
            fa[0] = zero;
            fb[0] = zero;
            (*slotB2)->action = obj->subA->action = zero;
            (*slotB2)->u.bro.joined = obj->subA->u.bro.joined = 0;
            (*slotB2)->u.bro.busy = obj->subA->u.bro.busy = 0;
            (*slotB2)->airborne = 0;
            (*slotB2)->followsFloor = 1;
            (*slotB2)->u.bro.onTileCorners = 0;
            obj->inAction = 0;
            obj->flying = 0;
            pair_turn_and_sample(obj, 0);
        }
        else
        {
            obj_step_move(*slotB, obj->entries);
            obj_check_move_end(*slotB);
            update_linked_pos(*slotB, obj->entries, 0, 0);
        }
        break;
    }
    }

    if (--obj->timer272 == 0)
        play_sound(0xD6, -1);
}
