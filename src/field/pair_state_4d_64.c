/* Pair starts for states 0x61 and 0x4D and the timed join of B onto A. */

#include "global.h"
#include "struct/room.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_4d_64.h"
#include "struct/vtable.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct Room *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((which & 2) != 0)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, obj->together, 0);
    }
}

/* Starts the pair's state 0x61 (bro 0 leads) or 0x4D (bro 1 leads) for both bros: steps A's
   animation, marks both parts busy, attaches B's aux sprite, copies B's low cell bits to A, then
   gives B its animation id and plays the leading bro's sound (0x157 or 0x87). */
void init_sub_pair(struct Room *obj)
{
    update_pair_facing(obj, 1, 1);
    pair_shift_advance(obj, 1);

    if (obj->subA->index == 0)
    {
        obj->subB->action = obj->subA->action = BRO_MINI_HAND_CHARGE;
    }
    else
    {
        obj->subB->action = obj->subA->action = BRO_BARREL_HAND_CHARGE;
    }

    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    obj->subB->airborne = 1;
    obj->subB->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->subB, 2);
    obj->timer26E = 0;
    obj->inAction = 1;
    obj->flying = 1;

    obj->subA->dir = obj->subB->dir;
    obj->subB->state = 4;

    bro_set_sprite(obj->subB, obj->subA->index == 0 ? 0x1040 : 0x1026);
    play_sound(obj->subB->index == 0 ? 0x157 : 0x87, -1); /* plays a sound */
}

extern const u16 gTableEntriesOther4d[];
extern const u16 gTableEntries904d[];

/* Pair states 0x4D-0x50 (and 0x61-0x64): the timed join of part B onto part A. While the timer (timer26E)
 * runs it plays the table of effects, then moves B onto A and, once B has arrived, finishes the join and
 * hands the pair back to the normal states. */
void pair_b_state_4d_64_step(struct Room *pair)
{
    switch (pair->subB->action)
    {
    case BRO_BARREL_HAND_CHARGE:
    case BRO_MINI_HAND_CHARGE:

        if (pair->timer26E < 0x3C)
        {
            const u16 *entry;
            s32 i;
            s32 count;

            pair->timer26E++;
            count = 4;
            if (pair->subB->action == BRO_BURN_LUIGI_CHARGE)
                entry = gTableEntries904d;
            else
                entry = gTableEntriesOther4d;
            for (i = 0; i < count; i++, entry += 3)
            {
                if (entry[0] == pair->timer26E)
                {
                    obj_load_record(pair->subB->u.bro.attached, entry[1], 0, NULL, 0);
                    pair->subA->animSpeed = pair->subA->sprite->animSpeed = entry[2];
                    if (pair->timer26E == 0x3B)
                    {
                        sound_stop_song(pair->subB->index == 0 ? 0x157 : 0x87);
                        play_sound(pair->subB->index == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        if (pair->keys->held & pair->subB->u.bro.slot->button)
            break;
        if (pair->timer26E < 0x3C)
        {
            sound_stop_song(pair->subB->index == 0 ? 0x157 : 0x87);
            unlink_d54(pair->subB->u.bro.attached);
            pair->subB->state = 3;
            bro_set_sprite(pair->subB, pair->subA->index == 0 ? 0x1002 : 0x1001);
            pair->subB->followsFloor = 0;
            obj_start_straight_move(pair->subB, 1, 0, pair->subA->posX / 0x100, pair->subA->posY / 0x100,
                                    pair->subA->posZ / 0x100, pair->subB->moveSpeed);
            pair->subB->action += 3;
            pair->subA->action += 3;
        }
        else
        {
            sound_stop_song(pair->subB->index == 0 ? 0x158 : 0x156);
            pair->subB->action++;
            pair->subA->action++;
            OBJ_CALL(pair->subB, syncFacing, 1);
            pair->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            play_sound(pair->subB->index == 0 ? 0x9C : 0x9A, -1);
        }
        break;
    case BRO_BARREL_HAND_THROW:
    case BRO_MINI_HAND_THROW:

        if (pair->subB->sprite->flags.bits.animDone)
        {
            pair->timer26E = 0x28;
            pair->subB->state = 0;
            pair->subB->action++;
            pair->subA->action++;
            obj_load_record(pair->subB->u.bro.attached, 5, 0, NULL, 0);
            pair->subB->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        }
        break;
    case BRO_BARREL_HAND_FLAME:
    case BRO_MINI_HAND_FLAME:

        if (pair->subB->u.bro.attached->anim == 5 && pair->subB->u.bro.attached->flags.bits.animDone)
            obj_load_record(pair->subB->u.bro.attached, 6, 0, NULL, 0);
        if (pair->timer26E != 0 && --pair->timer26E == 0)
        {
            unlink_d54(pair->subB->u.bro.attached);
            pair->subB->state = 3;
            bro_set_sprite(pair->subB, pair->subA->index == 0 ? 0x1002 : 0x1001);
            obj_start_straight_move(pair->subB, 1, 0, pair->subA->posX / 0x100, pair->subA->posY / 0x100, 0,
                                    pair->subB->moveSpeed);
            pair->subB->action++;
            pair->subA->action++;
            sound_stop_song(pair->subB->index == 0 ? 0x157 : 0x87);
        }
        break;
    case BRO_BARREL_HAND_BACK:
    case BRO_MINI_HAND_BACK:
    {
        struct FieldObj **slot = &pair->subB;

        if ((overlaps_entry_lists(pair, *slot) == 0 &&
             ((*slot)->zOffset == 0 || (*slot)->standingOn != -1)) ||
            obj_move_running(*slot) == 0)
        {
            struct FieldObj **slotB;

            slotB = &pair->subB;
            if (obj_move_running(*slotB) == 1)
            {
                pair->subB->posX &= ~0xFF;
                pair->subB->posY &= ~0xFF;
            }
            obj_end_move(*slotB);
            (*slotB)->action = pair->subA->action = ACTION_STAND;
            (*slotB)->u.bro.busy = pair->subA->u.bro.busy = 0;
            (*slotB)->u.bro.joined = pair->subA->u.bro.joined = 0;
            (*slotB)->airborne = 0;
            (*slotB)->followsFloor = 1;
            (*slotB)->u.bro.onTileCorners = 0;
            pair->inAction = 0;
            pair->flying = 0;
            pair_turn_and_sample(pair, 0);
        }
        else
        {
            obj_step_move(*slot, pair->entries);
            obj_check_move_end(*slot);
            update_linked_pos(*slot, pair->entries, 0, 0);
        }
        break;
    }
    }
}
