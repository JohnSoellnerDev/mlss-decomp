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
void bros_start_hand_no_effect(struct Room *room)
{
    bros_stop(room, 1, 1);
    bros_update_buttons(room, 1);

    if (room->front->index == 0)
    {
        BROS_SET_ACTION(room, BRO_MINI_HAND_CHARGE);
    }
    else
    {
        BROS_SET_ACTION(room, BRO_BARREL_HAND_CHARGE);
    }

    BROS_ENGAGE(room);
    room->back->airborne = 1;
    room->back->u.bro.onTileCorners = 1;
    bro_attach_glow(room->back, GLOW_BEHIND);
    room->timer = 0;
    room->inAction = 1;
    room->flying = 1;

    room->front->dir = room->back->dir;
    room->back->state = OBJ_STATE_TURN_PLAY;

    bro_set_sprite(room->back, room->front->index == 0 ? BRO_SPRITE_LUIGI_HAND : BRO_SPRITE_MARIO_HAND);
    play_sound(HAND_SOUND_CHARGE(room->back), -1);
}

extern const struct ComboGlowStep gIdleHandChargeSteps[];
extern const struct ComboGlowStep gIdleBurnChargeSteps[];

/* One frame of it, for both bros' variants. */
void bros_step_hand_no_effect(struct Room *room)
{
    switch (room->back->action)
    {
    case BRO_BARREL_HAND_CHARGE:
    case BRO_MINI_HAND_CHARGE:
        if (room->timer < HAND_CHARGE_FRAMES)
        {
            const struct ComboGlowStep *step;
            s32 i;
            s32 count;

            room->timer++;
            count = 4;
            if (room->back->action == BRO_BURN_LUIGI_CHARGE)
                step = gIdleBurnChargeSteps;
            else
                step = gIdleHandChargeSteps;
            for (i = 0; i < count; i++, step++)
            {
                if (step->frame == room->timer)
                {
                    sprite_set_anim(room->back->u.bro.attached, step->anim, 0, NULL, 0);
                    room->front->animSpeed = room->front->sprite->animSpeed = step->frontAnimSpeed;
                    if (room->timer == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(HAND_SOUND_CHARGE(room->back));
                        play_sound(HAND_SOUND_READY(room->back), -1);
                    }
                }
            }
        }
        if (room->keys->held & room->back->u.bro.button->key)
            break;
        if (room->timer < HAND_CHARGE_FRAMES)
        {
            sound_stop_song(HAND_SOUND_CHARGE(room->back));
            sprite_delist(room->back->u.bro.attached);
            room->back->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(room->back, room->front->index == 0 ? BRO_SPRITE_LUIGI : BRO_SPRITE_MARIO);
            room->back->followsFloor = 0;
            BACK_BRO_WALK_TO_FRONT(room, TO_PIXELS(room->front->posZ), room->back->moveSpeed);
            /* to the last step */
            room->back->action += 3;
            room->front->action += 3;
        }
        else
        {
            sound_stop_song(HAND_SOUND_READY(room->back));
            room->back->action++;
            room->front->action++;
            OBJ_CALL(room->back, syncFacing, 1);
            room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            play_sound(HAND_SOUND_THROW(room->back), -1);
        }
        break;
    case BRO_BARREL_HAND_THROW:
    case BRO_MINI_HAND_THROW:
        if (room->back->sprite->flags.bits.animDone)
        {
            room->timer = 40;
            room->back->state = OBJ_STATE_STILL;
            room->back->action++;
            room->front->action++;
            BRO_THROW_GLOW(room->back);
        }
        break;
    case BRO_BARREL_HAND_FLAME:
    case BRO_MINI_HAND_FLAME:
        if (room->back->u.bro.attached->anim == GLOW_THROWN &&
            room->back->u.bro.attached->flags.bits.animDone)
            sprite_set_anim(room->back->u.bro.attached, GLOW_OUT, 0, NULL, 0);
        if (room->timer != 0 && --room->timer == 0)
        {
            sprite_delist(room->back->u.bro.attached);
            room->back->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(room->back, room->front->index == 0 ? BRO_SPRITE_LUIGI : BRO_SPRITE_MARIO);
            BACK_BRO_WALK_TO_FRONT(room, 0, room->back->moveSpeed);
            room->back->action++;
            room->front->action++;
            sound_stop_song(HAND_SOUND_CHARGE(room->back));
        }
        break;
    case BRO_BARREL_HAND_BACK:
    case BRO_MINI_HAND_BACK:
        if (BRO_IS_CLEAR(room, room->back))
        {
            BRO_STOP_ON_PIXEL(room->back);
            BROS_SET_ACTION(room, ACTION_STAND);
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
            room->back->u.bro.joined = room->front->u.bro.joined = 0;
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
}
