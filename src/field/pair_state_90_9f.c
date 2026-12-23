/* Firebrand on Luigi or Thunderhand on Mario before the technique is learned: he jumps and complains. */

#include "global.h"
#include "field/bros.h"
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
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"

/* The one behind charges his hand for longer: he burns or zaps the other. */
void bros_start_burn(struct Room *room)
{
    bros_stop(room, 1, 1);
    bros_update_buttons(room, 1);

    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_BURN_LUIGI;
    room->back->action = room->front->action = BRO_BURN_LUIGI_CHARGE;
    BROS_ENGAGE(room);
    room->back->airborne = 1;
    room->back->u.bro.onTileCorners = 1;
    bro_attach_glow(room->back, GLOW_BEHIND);

    room->timer = 0;
    room->maySwitch = 0;
    room->inAction = 1;
    room->front->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->front, BRO_SPRITE_LUIGI_GETS_BURNT);
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_MARIO_HAND);
    room->front->animSpeed = room->front->sprite->animSpeed = 8;
    play_sound(SOUND_FIRE_CHARGE, -1);
}

/* The same with Mario behind. */
void bros_start_zap(struct Room *room)
{
    bros_stop(room, 1, 1);
    bros_update_buttons(room, 1);

    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_ZAP_MARIO;
    room->back->action = room->front->action = BRO_ZAP_MARIO_CHARGE;
    BROS_ENGAGE(room);
    room->back->airborne = 1;
    room->back->u.bro.onTileCorners = 1;
    bro_attach_glow(room->back, GLOW_BEHIND);

    room->timer = 0;
    room->maySwitch = 0;
    room->inAction = 1;
    room->front->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->front, BRO_SPRITE_MARIO_GETS_ZAPPED);
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_LUIGI_HAND);
    play_sound(SOUND_THUNDER_CHARGE, -1);
}

extern const struct ComboGlowStep gBurnChargeSteps[];
extern const struct ComboGlowStep gZapChargeSteps[];

/* One frame of it, for both bros' variants: charging until the button is let go, then what it does to the
 * other. */
void bros_step_burn(struct Room *room)
{
    s32 finished = 0;

    bro_resolve_room_contacts(room, room->front);
    bro_resolve_room_contacts(room, room->back);
    switch (room->back->action)
    {
    case BRO_BURN_LUIGI_CHARGE:
    case BRO_ZAP_MARIO_CHARGE:

        if (room->timer < HAND_CHARGE_FRAMES)
        {
            const struct ComboGlowStep *entry;
            s32 i;
            s32 count;

            room->timer++;
            count = 4;
            if (room->back->action == BRO_BURN_LUIGI_CHARGE)
                entry = gBurnChargeSteps;
            else
                entry = gZapChargeSteps;
            for (i = 0; i < count; i++, entry++)
            {
                if (entry->frame == room->timer)
                {
                    sprite_set_anim(room->back->u.bro.attached, entry->anim, 0, NULL, 0);
                    room->front->animSpeed = room->front->sprite->animSpeed = entry->frontAnimSpeed;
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
            finished = 1;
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
    case BRO_BURN_LUIGI_THROW:
    case BRO_ZAP_MARIO_THROW:

        if (room->back->sprite->flags.bits.animDone)
        {
            room->back->state = OBJ_STATE_STILL;
            room->back->action++;
            room->front->action++;
            sprite_set_anim(room->back->u.bro.attached, GLOW_THROWN, 0, NULL, 0);
            room->back->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        }
        break;
    case BRO_BURN_LUIGI_FLAME:
    case BRO_ZAP_MARIO_FLAME:
        if (room->back->u.bro.attached->anim != GLOW_THROWN ||
            !room->back->u.bro.attached->flags.bits.animDone)
            break;
        room->front->action++;
        room->back->action++;
        bro_set_sprite(room->front,
                       room->front->index == 0 ? BRO_SPRITE_MARIO_ZAPPED : BRO_SPRITE_LUIGI_BURNS);
        sprite_delist(room->back->u.bro.attached);
        room->front->animSpeed = room->front->sprite->animSpeed = room->animSpeed;
        obj_jump_at_speed(room->front, 0x52C, 0x75, -1);
        play_sound(room->front->index == 0 ? 0x11 : 0x23, -1);
        break;
    case BRO_BURN_LUIGI_JUMP:
    case BRO_ZAP_MARIO_JUMP:
        obj_step_jump(room->front);
        obj_check_move_end(room->front);
        bro_settle_on_floor(room->front, room->entries, 0, 0);
        if (room->front->jumpFrame == -1)
        {
            room->front->action++;
            room->back->action++;
            room->back->state = OBJ_STATE_TURN_WALK;
            room->front->state = OBJ_STATE_TURN_WALK;
            if (room->front->index == 0)
            {
                bro_set_sprite(room->front, BRO_SPRITE_MARIO);
                bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
            }
            else
            {
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
                bro_set_sprite(room->back, BRO_SPRITE_MARIO);
            }
            room->timer = 8;
        }
        break;
    case BRO_BURN_LUIGI_WAIT:
    case BRO_ZAP_MARIO_WAIT:
        if (--room->timer == 0)
        {
            room->front->dir += 4;
            obj_jump_at_speed(room->front, 0x27A, 0x75, -1);
            room->front->state = OBJ_STATE_PLAY;
            room->front->action++;
            room->back->action++;
        }
        break;
    case BRO_BURN_LUIGI_TURN:
    case BRO_ZAP_MARIO_TURN:
        obj_step_jump(room->front);
        obj_check_move_end(room->front);
        bro_settle_on_floor(room->front, room->entries, 0, 0);
        if (room->front->jumpFrame == -1)
        {
            bro_set_sprite(room->front,
                           room->front->index == 0 ? BRO_SPRITE_MARIO_COMPLAIN : BRO_SPRITE_LUIGI_COMPLAIN);
            room->front->action++;
            room->back->action++;
            room->timer = 0x3C;
            sound_stop_song(HAND_SOUND_THROW(room->back));
            play_sound(room->front->index == 0 ? 0xF0 : 0xFE, -1);
        }
        break;
    case BRO_BURN_LUIGI_COMPLAIN:
    case BRO_ZAP_MARIO_COMPLAIN:
        if (--room->timer == 0)
            finished = 1;
        break;
    case BRO_BURN_LUIGI_BACK:
    case BRO_ZAP_MARIO_BACK:
        if ((bro_is_stuck(room, room->back) == 0 &&
             (room->back->zOffset == 0 || room->back->standingOn != -1)) ||
            obj_move_running(room->back) == 0)
        {
            if (obj_move_running(room->back) == 1)
            {
                BRO_SNAP_TO_PIXEL(room->back);
            }
            obj_end_move(room->back);
            room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_NORMAL;
            room->back->action = room->front->action = ACTION_STAND;
            BROS_RELEASE(room);
            room->back->airborne = 0;
            room->back->followsFloor = 1;
            room->back->u.bro.onTileCorners = 0;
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

    if (finished)
    {
        room->maySwitch = 1;
        room->inAction = 0;
        if (room->front->index == 0)
            room->front->action = room->back->action = BRO_ZAP_MARIO_BACK;
        else
            room->front->action = room->back->action = BRO_BURN_LUIGI_BACK;
        room->back->state = OBJ_STATE_TURN_WALK;
        room->front->state = OBJ_STATE_TURN_WALK;
        if (room->front->index == 0)
        {
            bro_set_sprite(room->front, BRO_SPRITE_MARIO);
            bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
        }
        else
        {
            bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
            bro_set_sprite(room->back, BRO_SPRITE_MARIO);
        }
        sprite_delist(room->back->u.bro.attached);
        room->front->animSpeed = room->front->sprite->animSpeed = room->animSpeed;
        room->back->followsFloor = 0;
        if (!room->noCombos)
            obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(room->front->posX),
                                    TO_PIXELS(room->front->posY), TO_PIXELS(room->front->posZ),
                                    room->walkSpeed);
    }
}
