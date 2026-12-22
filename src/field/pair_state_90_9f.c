/* Pair linked-part setup and the B-part sequence for states 0x90 to 0x9F. */

#include "global.h"
#include "struct/room.h"
#include "field/obj_motion.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_90_9f.h"
#include "struct/vtable.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_slot.h"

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

void pair_state_90_start(struct Room *obj)
{
    struct FieldObj *a;
    u8 *fa;
    u8 *fb;
    u8 *spr;
    u16 zero;
    u32 prio;

    update_pair_facing(obj, 1, 1);
    pair_shift_advance(obj, 1);

    fb = (u8 *)(obj->subB)->u.bro.slot;
    fa = (u8 *)(obj->subA)->u.bro.slot;
    zero = 0;
    fa[0] = 0x10;
    fb[0] = 0x10;
    obj->subB->action = obj->subA->action = BRO_BURN_LUIGI_CHARGE;
    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    obj->subB->airborne = 1;
    obj->subB->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->subB, 2);

    obj->timer26E = zero;
    obj->maySwitch = 0;
    obj->inAction = 1;
    obj->subA->state = 4;
    bro_set_sprite(obj->subA, 0x104D);
    obj->subB->state = 4;
    bro_set_sprite(obj->subB, 0x1026);
    a = obj->subA;
    spr = &a->sprite->animSpeed;
    prio = 8;
    *spr = prio;
    a->animSpeed = prio;
    play_sound(0x157, -1);
}

/* Sets up a pair of linked parts (obj->subA left, obj->subB right) when the pair
   starts: both show frame 0x11 and the same state, get the same flags, the right part
   gets its aux sprite, maySwitch is cleared, both parts get their object
   ids (0x1034 left, 0x1040 right), and slot 0x87 is set to -1. */
void pair_start_linked_parts(struct Room *obj)
{
    u8 *leftFrames;
    u8 *rightFrames;
    u16 zero;

    update_pair_facing(obj, 1, 1);
    pair_shift_advance(obj, 1);

    rightFrames = (u8 *)(obj->subB)->u.bro.slot;
    leftFrames = (u8 *)(obj->subA)->u.bro.slot;
    zero = 0;
    leftFrames[0] = 0x11;
    rightFrames[0] = 0x11;
    obj->subB->action = obj->subA->action = BRO_ZAP_MARIO_CHARGE;
    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    obj->subB->airborne = 1;
    obj->subB->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->subB, 2);

    obj->timer26E = zero;
    obj->maySwitch = 0;
    obj->inAction = 1;
    obj->subA->state = 4;
    bro_set_sprite(obj->subA, 0x1034);
    obj->subB->state = 4;
    bro_set_sprite(obj->subB, 0x1040);
    play_sound(0x87, -1);
}

extern const u16 gTableEntries90[];
extern const u16 gTableEntries98[];

/* One frame of the pair's sequence for states 0x90-0x9F. SubA and subB are the two bros. States 0x90/0x98
 * play the timed table steps (timer26E counts to 60 ticks) and end on a held key or the timeout; the other
 * states wait for each part's sprite or motion to finish, then move on. */
void pair_b_state_90_9f_step(struct Room *obj)
{
    s32 finished = 0;

    pair_call_entry_routine(obj, obj->subA);
    pair_call_entry_routine(obj, obj->subB);
    switch (obj->subB->action)
    {
    case BRO_BURN_LUIGI_CHARGE:
    case BRO_ZAP_MARIO_CHARGE:

        if (obj->timer26E < 0x3C)
        {
            const u16 *entry;
            s32 i;
            s32 count;

            obj->timer26E++;
            count = 4;
            if (obj->subB->action == BRO_BURN_LUIGI_CHARGE)
                entry = gTableEntries90;
            else
                entry = gTableEntries98;
            for (i = 0; i < count; i++, entry += 3)
            {
                if (entry[0] == obj->timer26E)
                {
                    obj_load_record(obj->subB->u.bro.attached, entry[1], 0, NULL, 0);
                    obj->subA->animSpeed = obj->subA->sprite->animSpeed = entry[2];
                    if (obj->timer26E == 0x3B)
                    {
                        sound_stop_song(obj->subB->index == 0 ? 0x157 : 0x87);
                        play_sound(obj->subB->index == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        if (obj->keys->held & obj->subB->u.bro.slot->button)
            break;
        if (obj->timer26E < 0x3C)
        {
            sound_stop_song(obj->subB->index == 0 ? 0x157 : 0x87);
            finished = 1;
        }
        else
        {
            sound_stop_song(obj->subB->index == 0 ? 0x158 : 0x156);
            obj->subB->action++;
            obj->subA->action++;
            OBJ_CALL(obj->subB, syncFacing, 1);
            obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            play_sound(obj->subB->index == 0 ? 0x9C : 0x9A, -1);
        }
        break;
    case BRO_BURN_LUIGI_THROW:
    case BRO_ZAP_MARIO_THROW:

        if (obj->subB->sprite->flags.bits.animDone)
        {
            obj->subB->state = 0;
            obj->subB->action++;
            obj->subA->action++;
            obj_load_record(obj->subB->u.bro.attached, 5, 0, NULL, 0);
            obj->subB->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        }
        break;
    case BRO_BURN_LUIGI_FLAME:
    case BRO_ZAP_MARIO_FLAME:
    {
        u8 *rec = (u8 *)obj->subB->u.bro.attached;

        if (rec[0x21] != 5 || !(rec[0x12] & 8))
            break;
        obj->subA->action++;
        obj->subB->action++;
        bro_set_sprite(obj->subA, obj->subA->index == 0 ? 0x1035 : 0x104E);
        unlink_d54(obj->subB->u.bro.attached);
        obj->subA->animSpeed = obj->subA->sprite->animSpeed = obj->animSpeed;
        obj_init_motion(obj->subA, 0x52C, 0x75, -1);
        play_sound(obj->subA->index == 0 ? 0x11 : 0x23, -1);
        break;
    }
    case BRO_BURN_LUIGI_JUMP:
    case BRO_ZAP_MARIO_JUMP:
    {
        struct FieldObj **slotA = &obj->subA;

        motion_obj_step_motion(*slotA);
        obj_check_move_end(*slotA);
        update_linked_pos(*slotA, obj->entries, 0, 0);
        if ((*slotA)->jumpFrame == -1)
        {
            (*slotA)->action++;
            obj->subB->action++;
            obj->subB->state = 3;
            (*slotA)->state = 3;
            if ((*slotA)->index == 0)
            {
                bro_set_sprite(*slotA, 0x1001);
                bro_set_sprite(obj->subB, 0x1002);
            }
            else
            {
                bro_set_sprite(*slotA, 0x1002);
                bro_set_sprite(obj->subB, 0x1001);
            }
            obj->timer26E = 8;
        }
        break;
    }
    case BRO_BURN_LUIGI_WAIT:
    case BRO_ZAP_MARIO_WAIT:
        if (--obj->timer26E == 0)
        {
            obj->subA->dir += 4;
            obj_init_motion(obj->subA, 0x27A, 0x75, -1);
            obj->subA->state = 1;
            obj->subA->action++;
            obj->subB->action++;
        }
        break;
    case BRO_BURN_LUIGI_TURN:
    case BRO_ZAP_MARIO_TURN:
    {
        struct FieldObj **slotA = &obj->subA;

        motion_obj_step_motion(*slotA);
        obj_check_move_end(*slotA);
        update_linked_pos(*slotA, obj->entries, 0, 0);
        if ((*slotA)->jumpFrame == -1)
        {
            bro_set_sprite(*slotA, (*slotA)->index == 0 ? 0x1066 : 0x1084);
            (*slotA)->action++;
            obj->subB->action++;
            obj->timer26E = 0x3C;
            sound_stop_song(obj->subB->index == 0 ? 0x9C : 0x9A);
            play_sound((*slotA)->index == 0 ? 0xF0 : 0xFE, -1);
        }
        break;
    }
    case BRO_BURN_LUIGI_COMPLAIN:
    case BRO_ZAP_MARIO_COMPLAIN:
        if (--obj->timer26E == 0)
            finished = 1;
        break;
    case BRO_BURN_LUIGI_BACK:
    case BRO_ZAP_MARIO_BACK:
    {
        struct FieldObj **slotB = &obj->subB;

        if ((overlaps_entry_lists(obj, *slotB) == 0 &&
             ((*slotB)->zOffset == 0 || (*slotB)->standingOn != -1)) ||
            obj_move_running(*slotB) == 0)
        {
            if (obj_move_running(obj->subB) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_end_move(obj->subB);
            obj->subB->u.bro.slot->actionSet = obj->subA->u.bro.slot->actionSet = ACTIONS_NORMAL;
            obj->subB->action = obj->subA->action = ACTION_STAND;
            obj->subB->u.bro.joined = obj->subA->u.bro.joined = 0;
            obj->subB->u.bro.busy = obj->subA->u.bro.busy = 0;
            obj->subB->airborne = 0;
            obj->subB->followsFloor = 1;
            obj->subB->u.bro.onTileCorners = 0;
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

    if (finished)
    {
        obj->maySwitch = 1;
        obj->inAction = 0;
        if (obj->subA->index == 0)
            obj->subA->action = obj->subB->action = BRO_ZAP_MARIO_BACK;
        else
            obj->subA->action = obj->subB->action = BRO_BURN_LUIGI_BACK;
        obj->subB->state = 3;
        obj->subA->state = 3;
        if (obj->subA->index == 0)
        {
            bro_set_sprite(obj->subA, 0x1001);
            bro_set_sprite(obj->subB, 0x1002);
        }
        else
        {
            bro_set_sprite(obj->subA, 0x1002);
            bro_set_sprite(obj->subB, 0x1001);
        }
        unlink_d54(obj->subB->u.bro.attached);
        obj->subA->animSpeed = obj->subA->sprite->animSpeed = obj->animSpeed;
        obj->subB->followsFloor = 0;
        if (!obj->noCombos)
            obj_start_straight_move(obj->subB, 1, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100,
                                    obj->subA->posZ / 0x100, obj->move100);
    }
}
