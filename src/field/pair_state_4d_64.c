/* Firebrand or Thunderhand on a brother in a barrel or on mini Mario: it is charged and let go but does
 * nothing. */

#include "global.h"
#include "field/bros.h"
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
#include "struct/bro_sprite.h"

/* A hand technique the bros do not know yet: they touch each other, and nothing happens. */
void bros_start_hand_no_effect(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    bros_update_buttons(obj, 1);

    if (obj->front->index == 0)
    {
        obj->back->action = obj->front->action = BRO_MINI_HAND_CHARGE;
    }
    else
    {
        obj->back->action = obj->front->action = BRO_BARREL_HAND_CHARGE;
    }

    BROS_ENGAGE(obj);
    obj->back->airborne = 1;
    obj->back->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->back, GLOW_BEHIND);
    obj->timer = 0;
    obj->inAction = 1;
    obj->flying = 1;

    obj->front->dir = obj->back->dir;
    obj->back->state = OBJ_STATE_TURN_PLAY;

    bro_set_sprite(obj->back, obj->front->index == 0 ? BRO_SPRITE_LUIGI_HAND : BRO_SPRITE_MARIO_HAND);
    play_sound(HAND_SOUND_CHARGE(obj->back), -1);
}

extern const struct ComboGlowStep gIdleHandChargeSteps[];
extern const struct ComboGlowStep gIdleBurnChargeSteps[];

/* One frame of it, for both bros' variants. */
void bros_step_hand_no_effect(struct Room *pair)
{
    switch (pair->back->action)
    {
    case BRO_BARREL_HAND_CHARGE:
    case BRO_MINI_HAND_CHARGE:

        if (pair->timer < HAND_CHARGE_FRAMES)
        {
            const struct ComboGlowStep *entry;
            s32 i;
            s32 count;

            pair->timer++;
            count = 4;
            if (pair->back->action == BRO_BURN_LUIGI_CHARGE)
                entry = gIdleBurnChargeSteps;
            else
                entry = gIdleHandChargeSteps;
            for (i = 0; i < count; i++, entry++)
            {
                if (entry->frame == pair->timer)
                {
                    sprite_set_anim(pair->back->u.bro.attached, entry->anim, 0, NULL, 0);
                    pair->front->animSpeed = pair->front->sprite->animSpeed = entry->frontAnimSpeed;
                    if (pair->timer == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(HAND_SOUND_CHARGE(pair->back));
                        play_sound(HAND_SOUND_READY(pair->back), -1);
                    }
                }
            }
        }
        if (pair->keys->held & pair->back->u.bro.button->key)
            break;
        if (pair->timer < HAND_CHARGE_FRAMES)
        {
            sound_stop_song(HAND_SOUND_CHARGE(pair->back));
            sprite_delist(pair->back->u.bro.attached);
            pair->back->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(pair->back, pair->front->index == 0 ? BRO_SPRITE_LUIGI : BRO_SPRITE_MARIO);
            pair->back->followsFloor = 0;
            obj_start_straight_move(pair->back, MOVE_BY_SPEED, 0, TO_PIXELS(pair->front->posX),
                                    TO_PIXELS(pair->front->posY), TO_PIXELS(pair->front->posZ),
                                    pair->back->moveSpeed);
            pair->back->action += 3;
            pair->front->action += 3;
        }
        else
        {
            sound_stop_song(HAND_SOUND_READY(pair->back));
            pair->back->action++;
            pair->front->action++;
            OBJ_CALL(pair->back, syncFacing, 1);
            pair->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            play_sound(HAND_SOUND_THROW(pair->back), -1);
        }
        break;
    case BRO_BARREL_HAND_THROW:
    case BRO_MINI_HAND_THROW:

        if (pair->back->sprite->flags.bits.animDone)
        {
            pair->timer = 0x28;
            pair->back->state = OBJ_STATE_STILL;
            pair->back->action++;
            pair->front->action++;
            sprite_set_anim(pair->back->u.bro.attached, GLOW_THROWN, 0, NULL, 0);
            pair->back->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        }
        break;
    case BRO_BARREL_HAND_FLAME:
    case BRO_MINI_HAND_FLAME:

        if (pair->back->u.bro.attached->anim == GLOW_THROWN &&
            pair->back->u.bro.attached->flags.bits.animDone)
            sprite_set_anim(pair->back->u.bro.attached, GLOW_OUT, 0, NULL, 0);
        if (pair->timer != 0 && --pair->timer == 0)
        {
            sprite_delist(pair->back->u.bro.attached);
            pair->back->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(pair->back, pair->front->index == 0 ? BRO_SPRITE_LUIGI : BRO_SPRITE_MARIO);
            obj_start_straight_move(pair->back, MOVE_BY_SPEED, 0, TO_PIXELS(pair->front->posX),
                                    TO_PIXELS(pair->front->posY), 0, pair->back->moveSpeed);
            pair->back->action++;
            pair->front->action++;
            sound_stop_song(HAND_SOUND_CHARGE(pair->back));
        }
        break;
    case BRO_BARREL_HAND_BACK:
    case BRO_MINI_HAND_BACK:
        if ((bro_is_stuck(pair, pair->back) == 0 &&
             (pair->back->zOffset == 0 || pair->back->standingOn != -1)) ||
            obj_move_running(pair->back) == 0)
        {
            if (obj_move_running(pair->back) == 1)
            {
                BRO_SNAP_TO_PIXEL(pair->back);
            }
            obj_end_move(pair->back);
            pair->back->action = pair->front->action = ACTION_STAND;
            pair->back->u.bro.busy = pair->front->u.bro.busy = 0;
            pair->back->u.bro.joined = pair->front->u.bro.joined = 0;
            pair->back->airborne = 0;
            pair->back->followsFloor = 1;
            pair->back->u.bro.onTileCorners = 0;
            pair->inAction = 0;
            pair->flying = 0;
            bros_line_up(pair, 0);
        }
        else
        {
            obj_step_move(pair->back, pair->entries);
            obj_check_move_end(pair->back);
            bro_settle_on_floor(pair->back, pair->entries, 0, 0);
        }
        break;
    }
}
