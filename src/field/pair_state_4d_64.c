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
        bro_restore_action_set(obj->front);
        bro_update_button(obj, obj->front, 0, 0);
    }
    if ((which & 2) != 0)
    {
        bro_restore_action_set(obj->back);
        bro_update_button(obj, obj->back, obj->together, 0);
    }
}

/* A hand technique the bros do not know yet: they touch each other, and nothing happens. */
void bros_start_hand_no_effect(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    pair_shift_advance(obj, 1);

    if (obj->front->index == 0)
    {
        obj->back->action = obj->front->action = BRO_MINI_HAND_CHARGE;
    }
    else
    {
        obj->back->action = obj->front->action = BRO_BARREL_HAND_CHARGE;
    }

    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj->back->airborne = 1;
    obj->back->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->back, 2);
    obj->timer = 0;
    obj->inAction = 1;
    obj->flying = 1;

    obj->front->dir = obj->back->dir;
    obj->back->state = 4;

    bro_set_sprite(obj->back, obj->front->index == 0 ? 0x1040 : 0x1026);
    play_sound(obj->back->index == 0 ? 0x157 : 0x87, -1); /* plays a sound */
}

extern const u16 gTableEntriesOther4d[];
extern const u16 gTableEntries904d[];

/* One frame of it, for both bros' variants. */
void bros_step_hand_no_effect(struct Room *pair)
{
    switch (pair->back->action)
    {
    case BRO_BARREL_HAND_CHARGE:
    case BRO_MINI_HAND_CHARGE:

        if (pair->timer < 0x3C)
        {
            const u16 *entry;
            s32 i;
            s32 count;

            pair->timer++;
            count = 4;
            if (pair->back->action == BRO_BURN_LUIGI_CHARGE)
                entry = gTableEntries904d;
            else
                entry = gTableEntriesOther4d;
            for (i = 0; i < count; i++, entry += 3)
            {
                if (entry[0] == pair->timer)
                {
                    sprite_set_anim(pair->back->u.bro.attached, entry[1], 0, NULL, 0);
                    pair->front->animSpeed = pair->front->sprite->animSpeed = entry[2];
                    if (pair->timer == 0x3B)
                    {
                        sound_stop_song(pair->back->index == 0 ? 0x157 : 0x87);
                        play_sound(pair->back->index == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        if (pair->keys->held & pair->back->u.bro.button->key)
            break;
        if (pair->timer < 0x3C)
        {
            sound_stop_song(pair->back->index == 0 ? 0x157 : 0x87);
            unlink_d54(pair->back->u.bro.attached);
            pair->back->state = 3;
            bro_set_sprite(pair->back, pair->front->index == 0 ? 0x1002 : 0x1001);
            pair->back->followsFloor = 0;
            obj_start_straight_move(pair->back, 1, 0, pair->front->posX / 0x100, pair->front->posY / 0x100,
                                    pair->front->posZ / 0x100, pair->back->moveSpeed);
            pair->back->action += 3;
            pair->front->action += 3;
        }
        else
        {
            sound_stop_song(pair->back->index == 0 ? 0x158 : 0x156);
            pair->back->action++;
            pair->front->action++;
            OBJ_CALL(pair->back, syncFacing, 1);
            pair->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            play_sound(pair->back->index == 0 ? 0x9C : 0x9A, -1);
        }
        break;
    case BRO_BARREL_HAND_THROW:
    case BRO_MINI_HAND_THROW:

        if (pair->back->sprite->flags.bits.animDone)
        {
            pair->timer = 0x28;
            pair->back->state = 0;
            pair->back->action++;
            pair->front->action++;
            sprite_set_anim(pair->back->u.bro.attached, 5, 0, NULL, 0);
            pair->back->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        }
        break;
    case BRO_BARREL_HAND_FLAME:
    case BRO_MINI_HAND_FLAME:

        if (pair->back->u.bro.attached->anim == 5 && pair->back->u.bro.attached->flags.bits.animDone)
            sprite_set_anim(pair->back->u.bro.attached, 6, 0, NULL, 0);
        if (pair->timer != 0 && --pair->timer == 0)
        {
            unlink_d54(pair->back->u.bro.attached);
            pair->back->state = 3;
            bro_set_sprite(pair->back, pair->front->index == 0 ? 0x1002 : 0x1001);
            obj_start_straight_move(pair->back, 1, 0, pair->front->posX / 0x100, pair->front->posY / 0x100, 0,
                                    pair->back->moveSpeed);
            pair->back->action++;
            pair->front->action++;
            sound_stop_song(pair->back->index == 0 ? 0x157 : 0x87);
        }
        break;
    case BRO_BARREL_HAND_BACK:
    case BRO_MINI_HAND_BACK:
    {
        struct FieldObj **slot = &pair->back;

        if ((bro_is_stuck(pair, *slot) == 0 && ((*slot)->zOffset == 0 || (*slot)->standingOn != -1)) ||
            obj_move_running(*slot) == 0)
        {
            struct FieldObj **slotB;

            slotB = &pair->back;
            if (obj_move_running(*slotB) == 1)
            {
                pair->back->posX &= ~0xFF;
                pair->back->posY &= ~0xFF;
            }
            obj_end_move(*slotB);
            (*slotB)->action = pair->front->action = ACTION_STAND;
            (*slotB)->u.bro.busy = pair->front->u.bro.busy = 0;
            (*slotB)->u.bro.joined = pair->front->u.bro.joined = 0;
            (*slotB)->airborne = 0;
            (*slotB)->followsFloor = 1;
            (*slotB)->u.bro.onTileCorners = 0;
            pair->inAction = 0;
            pair->flying = 0;
            bros_line_up(pair, 0);
        }
        else
        {
            obj_step_move(*slot, pair->entries);
            obj_check_move_end(*slot);
            bro_settle_on_floor(*slot, pair->entries, 0, 0);
        }
        break;
    }
    }
}
