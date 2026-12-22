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
void bros_start_burn(struct Room *obj)
{
    struct FieldObj *a;
    u8 *fa;
    u8 *fb;
    u8 *spr;
    u16 zero;
    u32 prio;

    bros_stop(obj, 1, 1);
    bros_update_buttons(obj, 1);

    fb = (u8 *)(obj->back)->u.bro.button;
    fa = (u8 *)(obj->front)->u.bro.button;
    zero = 0;
    fa[0] = 0x10;
    fb[0] = 0x10;
    obj->back->action = obj->front->action = BRO_BURN_LUIGI_CHARGE;
    BROS_ENGAGE(obj);
    obj->back->airborne = 1;
    obj->back->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->back, 2);

    obj->timer = zero;
    obj->maySwitch = 0;
    obj->inAction = 1;
    obj->front->state = 4;
    bro_set_sprite(obj->front, BRO_SPRITE_LUIGI_GETS_BURNT);
    obj->back->state = 4;
    bro_set_sprite(obj->back, BRO_SPRITE_MARIO_HAND);
    a = obj->front;
    spr = &a->sprite->animSpeed;
    prio = 8;
    *spr = prio;
    a->animSpeed = prio;
    play_sound(SOUND_FIRE_CHARGE, -1);
}

/* The same with Mario behind. */
void bros_start_zap(struct Room *obj)
{
    u8 *leftFrames;
    u8 *rightFrames;
    u16 zero;

    bros_stop(obj, 1, 1);
    bros_update_buttons(obj, 1);

    rightFrames = (u8 *)(obj->back)->u.bro.button;
    leftFrames = (u8 *)(obj->front)->u.bro.button;
    zero = 0;
    leftFrames[0] = 0x11;
    rightFrames[0] = 0x11;
    obj->back->action = obj->front->action = BRO_ZAP_MARIO_CHARGE;
    BROS_ENGAGE(obj);
    obj->back->airborne = 1;
    obj->back->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->back, 2);

    obj->timer = zero;
    obj->maySwitch = 0;
    obj->inAction = 1;
    obj->front->state = 4;
    bro_set_sprite(obj->front, BRO_SPRITE_MARIO_GETS_ZAPPED);
    obj->back->state = 4;
    bro_set_sprite(obj->back, BRO_SPRITE_LUIGI_HAND);
    play_sound(SOUND_THUNDER_CHARGE, -1);
}

extern const struct ComboGlowStep gBurnChargeSteps[];
extern const struct ComboGlowStep gZapChargeSteps[];

/* One frame of it, for both bros' variants: charging until the button is let go, then what it does to the
 * other. */
void bros_step_burn(struct Room *obj)
{
    s32 finished = 0;

    bro_resolve_room_contacts(obj, obj->front);
    bro_resolve_room_contacts(obj, obj->back);
    switch (obj->back->action)
    {
    case BRO_BURN_LUIGI_CHARGE:
    case BRO_ZAP_MARIO_CHARGE:

        if (obj->timer < HAND_CHARGE_FRAMES)
        {
            const struct ComboGlowStep *entry;
            s32 i;
            s32 count;

            obj->timer++;
            count = 4;
            if (obj->back->action == BRO_BURN_LUIGI_CHARGE)
                entry = gBurnChargeSteps;
            else
                entry = gZapChargeSteps;
            for (i = 0; i < count; i++, entry++)
            {
                if (entry->frame == obj->timer)
                {
                    sprite_set_anim(obj->back->u.bro.attached, entry->anim, 0, NULL, 0);
                    obj->front->animSpeed = obj->front->sprite->animSpeed = entry->frontAnimSpeed;
                    if (obj->timer == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(HAND_SOUND_CHARGE(obj->back));
                        play_sound(HAND_SOUND_READY(obj->back), -1);
                    }
                }
            }
        }
        if (obj->keys->held & obj->back->u.bro.button->key)
            break;
        if (obj->timer < HAND_CHARGE_FRAMES)
        {
            sound_stop_song(HAND_SOUND_CHARGE(obj->back));
            finished = 1;
        }
        else
        {
            sound_stop_song(HAND_SOUND_READY(obj->back));
            obj->back->action++;
            obj->front->action++;
            OBJ_CALL(obj->back, syncFacing, 1);
            obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            play_sound(HAND_SOUND_THROW(obj->back), -1);
        }
        break;
    case BRO_BURN_LUIGI_THROW:
    case BRO_ZAP_MARIO_THROW:

        if (obj->back->sprite->flags.bits.animDone)
        {
            obj->back->state = 0;
            obj->back->action++;
            obj->front->action++;
            sprite_set_anim(obj->back->u.bro.attached, GLOW_THROWN, 0, NULL, 0);
            obj->back->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        }
        break;
    case BRO_BURN_LUIGI_FLAME:
    case BRO_ZAP_MARIO_FLAME:
    {
        struct Sprite *glow = obj->back->u.bro.attached;

        if (glow->anim != GLOW_THROWN || !glow->flags.bits.animDone)
            break;
        obj->front->action++;
        obj->back->action++;
        bro_set_sprite(obj->front, obj->front->index == 0 ? BRO_SPRITE_MARIO_ZAPPED : BRO_SPRITE_LUIGI_BURNS);
        unlink_d54(obj->back->u.bro.attached);
        obj->front->animSpeed = obj->front->sprite->animSpeed = obj->animSpeed;
        obj_jump_at_speed(obj->front, 0x52C, 0x75, -1);
        play_sound(obj->front->index == 0 ? 0x11 : 0x23, -1);
        break;
    }
    case BRO_BURN_LUIGI_JUMP:
    case BRO_ZAP_MARIO_JUMP:
    {
        struct FieldObj **slotA = &obj->front;

        obj_step_jump(*slotA);
        obj_check_move_end(*slotA);
        bro_settle_on_floor(*slotA, obj->entries, 0, 0);
        if ((*slotA)->jumpFrame == -1)
        {
            (*slotA)->action++;
            obj->back->action++;
            obj->back->state = 3;
            (*slotA)->state = 3;
            if ((*slotA)->index == 0)
            {
                bro_set_sprite(*slotA, BRO_SPRITE_MARIO);
                bro_set_sprite(obj->back, BRO_SPRITE_LUIGI);
            }
            else
            {
                bro_set_sprite(*slotA, BRO_SPRITE_LUIGI);
                bro_set_sprite(obj->back, BRO_SPRITE_MARIO);
            }
            obj->timer = 8;
        }
        break;
    }
    case BRO_BURN_LUIGI_WAIT:
    case BRO_ZAP_MARIO_WAIT:
        if (--obj->timer == 0)
        {
            obj->front->dir += 4;
            obj_jump_at_speed(obj->front, 0x27A, 0x75, -1);
            obj->front->state = 1;
            obj->front->action++;
            obj->back->action++;
        }
        break;
    case BRO_BURN_LUIGI_TURN:
    case BRO_ZAP_MARIO_TURN:
    {
        struct FieldObj **slotA = &obj->front;

        obj_step_jump(*slotA);
        obj_check_move_end(*slotA);
        bro_settle_on_floor(*slotA, obj->entries, 0, 0);
        if ((*slotA)->jumpFrame == -1)
        {
            bro_set_sprite(*slotA,
                           (*slotA)->index == 0 ? BRO_SPRITE_MARIO_COMPLAIN : BRO_SPRITE_LUIGI_COMPLAIN);
            (*slotA)->action++;
            obj->back->action++;
            obj->timer = 0x3C;
            sound_stop_song(HAND_SOUND_THROW(obj->back));
            play_sound((*slotA)->index == 0 ? 0xF0 : 0xFE, -1);
        }
        break;
    }
    case BRO_BURN_LUIGI_COMPLAIN:
    case BRO_ZAP_MARIO_COMPLAIN:
        if (--obj->timer == 0)
            finished = 1;
        break;
    case BRO_BURN_LUIGI_BACK:
    case BRO_ZAP_MARIO_BACK:
    {
        struct FieldObj **slotB = &obj->back;

        if ((bro_is_stuck(obj, *slotB) == 0 && ((*slotB)->zOffset == 0 || (*slotB)->standingOn != -1)) ||
            obj_move_running(*slotB) == 0)
        {
            if (obj_move_running(obj->back) == 1)
            {
                BRO_SNAP_TO_PIXEL(obj->back);
            }
            obj_end_move(obj->back);
            obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_NORMAL;
            obj->back->action = obj->front->action = ACTION_STAND;
            BROS_RELEASE(obj);
            obj->back->airborne = 0;
            obj->back->followsFloor = 1;
            obj->back->u.bro.onTileCorners = 0;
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

    if (finished)
    {
        obj->maySwitch = 1;
        obj->inAction = 0;
        if (obj->front->index == 0)
            obj->front->action = obj->back->action = BRO_ZAP_MARIO_BACK;
        else
            obj->front->action = obj->back->action = BRO_BURN_LUIGI_BACK;
        obj->back->state = 3;
        obj->front->state = 3;
        if (obj->front->index == 0)
        {
            bro_set_sprite(obj->front, BRO_SPRITE_MARIO);
            bro_set_sprite(obj->back, BRO_SPRITE_LUIGI);
        }
        else
        {
            bro_set_sprite(obj->front, BRO_SPRITE_LUIGI);
            bro_set_sprite(obj->back, BRO_SPRITE_MARIO);
        }
        unlink_d54(obj->back->u.bro.attached);
        obj->front->animSpeed = obj->front->sprite->animSpeed = obj->animSpeed;
        obj->back->followsFloor = 0;
        if (!obj->noCombos)
            obj_start_straight_move(obj->back, MOVE_BY_SPEED, 0, obj->front->posX / 0x100,
                                    obj->front->posY / 0x100, obj->front->posZ / 0x100, obj->walkSpeed);
    }
}
