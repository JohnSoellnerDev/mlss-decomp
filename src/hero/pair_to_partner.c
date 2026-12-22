/* agbcc: -fno-builtin */
/* The end of Swing Bros. after Luigi has hit the target (the start is in pair_regroup.c). In the advanced form
 * Mario jumps after him and catches him in the air (A), both drop on the target and squash it; pressing A and B
 * in turn then shakes an item out of it. */

#include <string.h>
#include "global.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_to_partner.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "script/slot_values.h"
#include "hero/pair_regroup.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/items.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "actor/actor_inline.h"

void swing_bros_weak_bounce(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 0x3C, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, luigi->baseZ / 0x100 + 0x10, 0x600);
        }
        HERO_ACT_ONCE(luigi, HERO_JUMP);
        self->state = swing_bros_weak_land;
    }
}

void swing_bros_weak_land(struct Actor *self)
{
    struct Actor *luigi;
    s32 inRange;
    s32 ratio;
    s32 progress;
    s32 ratioLo;
    s32 ratioHi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    ratioLo = luigi->dhStep;
    ratioHi = luigi->ground;
    ratio = DIV(ratioHi << 14, ratioLo);
    if (luigi->timer <= ratio)
    {
        progress = actor_progress(luigi);
        inRange = 1;
        if (progress >= ratio)
            goto in_range_done;
    }
    inRange = 0;
in_range_done:
    if (inRange && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_ACT_ONCE(luigi, HERO_LAND);
        effect_spawn_at(0x1E, POS_PX(luigi), luigi);
        self->state = swing_bros_weak_return;
    }
}

void swing_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);

        HERO_RETURN_HOME(luigi, 0x400);

        HERO_RETURN_HOME(mario, 0x400);
    }
}

void swing_adv_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario) + 0x20, AIM_Y(mario), 0, -1);
            SET_JUMP_ARC(luigi, luigi->baseZ / 0x100 + 0x20, 0x399);
        }
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(luigi), AIM_Y(luigi), luigi->baseZ / 0x100 + 0x18, -1);
            SET_JUMP_ARC(mario, 0x20, 0x600);
        }
        HERO_PLAY_ONCE(luigi, 1, 0x2061);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = swing_adv_grab;
    }
}

/* Both are in the air; the normal attack ends here with Luigi's landing. */
void swing_adv_grab(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 windowLo;
    s32 rate;
    s32 lead4;
    s32 windowLo2;
    s32 timingMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    windowLo = PATH_END;
    windowLo2 = PATH_END;
    stepEnd = PATH_END;
    path_step(luigi);
    if (gWorld->mode.bits.advance != ADVANCE_NONE)
    {
        stepEnd = DIV(luigi->ground << 14, luigi->dhStep);
        rate = luigi->motionStart;
        lead4 = stepEnd - (rate << 2);
        windowLo = stepEnd - (rate << 1);
        windowLo2 = windowLo;
        stepEnd += rate * 6;

        if (luigi->progress < stepEnd)
            luigi->flags.bits.absTarget = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_SLOW_DOWN(luigi, lead4, 30, mario, luigi, target);

            PRESS_WINDOW_SHOWN(luigi, windowLo, stepEnd, mario, PRESS_KEY_A_OR_BOTH, A_BUTTON, 8, -0x28, 7, 8,
                               -0x28, mario, luigi, target);

            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                PRESS_MISSED(luigi, stepEnd, mario, PRESS_KEY_A_OR_BOTH, 8, -0x28, mario, luigi, target);
            }
        }
        timingMode = TIMING_RESULT(luigi);

        if (timingMode != TIMING_PENDING && step_in_window(luigi, windowLo2, stepEnd) &&
            timingMode > TIMING_MISSED)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, swing_adv_grab_start);
            return;
        }
    }

    if (step_reached(luigi, windowLo))
    {
        HERO_PLAY_LOOP(luigi, 0x10, 0x2061);
        HERO_PLAY_LOOP(mario, 0xC, 0x2032);
    }
    if (step_reached(luigi, stepEnd))
    {
        HERO_PLAY_ONCE(luigi, 1, 0x2061);
        HERO_STAND(mario);
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);
        play_sound(0x53, -1);

        HERO_RETURN_HOME(luigi, 0x400);

        HERO_RETURN_HOME(mario, 0x400);
    }
}

void swing_adv_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    u32 highBits;
    u32 timer2;

    path_step(mario);
    path_step(luigi);
    if (mario->posX >= luigi->posX)
    {
        play_sound(0xAE, -1);
        HERO_PLAY_LOOP(mario, 0xB, 0x2032);
        HERO_PLAY_LOOP(luigi, 0xF, 0x2061);
        mario->targetX = target->posX + target->ofsX * 0x100;
        mario->targetY = target->posY + target->ofsY * 0x100;
        mario->targetZ = target->posZ + target->ofsZ * 0x100 + 0x3000;
        timer2 = mario->timer2;
        highBits = 0xFFFFF000;
        highBits &= timer2;
        mario->timer2 = highBits | 1;
        self->state = swing_adv_hover;
    }
}

/* Mario, whirling Luigi round, drifts until he is above the target. */
void swing_adv_hover(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 easedX;
    s32 easedY;
    s32 dist;

    easedX = (mario->posX * 0xE6 + mario->targetX * 0x1A) / 0x100;
    easedY = (mario->posY * 0xE6 + mario->targetY * 0x1A) / 0x100;

    mario->posX += (easedX - mario->baseX + mario->u.dx) / 2;
    mario->posY += (easedY - mario->baseY + mario->dy) / 2;
    mario->posZ += 0x100;
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ;
    mario->u.dx = mario->posX - mario->baseX;
    mario->dy = mario->posY - mario->baseY;

    dist = SQRT(mario->u.dx * mario->u.dx + mario->dy * mario->dy);
    if (dist < 0x10 && (mario->timer2 & 0xFFF))
    {
        u32 highBits = 0xFFFFF000;

        mario->timer2 &= highBits;
        effect_spawn_at(0x2FBA, mario->posX / 0x100, mario->posY / 0x100, mario->posZ / 0x100 - 14, mario);
    }
    if (dist < 9)
    {
        play_sound(0x8E, -1);
        HERO_PLAY_LOOP(mario, 0xA, 0x2032);
        HERO_PLAY_LOOP(luigi, 0xE, 0x2061);
        mario->dh = mario->posZ - mario->baseZ;
        mario->targetZ = target->posZ + target->ofsZ * 0x100;
        mario->work.mash.landed = 1;
        self->state = swing_adv_drop;
    }
}

/* A press during the drop is too early and forfeits the item. */
void swing_adv_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->work.mash.landed != 0 && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
    {
        battle_word_show(6, luigi, 0x16, 0);
        mario->work.mash.landed = 0;
    }
    mario->dh = (mario->dh * 217 - 0x4CCC) / 0x100;
    mario->posZ += mario->dh;
    luigi->posZ = mario->posZ;
    if (mario->targetZ >= mario->posZ)
    {
        HERO_START_PATH(luigi, 11);
        mario->work.mash.presses = 0;
        mario->work.mash.button = 1;
        mario->dh /= 2;
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = swing_adv_squash;
    }
}

/* They press the target flat; the first press of A or B in time goes on with the shaking. */
void swing_adv_squash(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 zero;
    s32 full;
    s32 vel;
    s32 newVel;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    zero = 0;
    full = PATH_END;
    path_advance_flagged(luigi);
    vel = mario->dh;
    if (target->sprite->scaleY < 0xA0)
        newVel = vel / 2;
    else
        newVel = vel * 0xF3 / 0x100;
    mario->dh = newVel;
    mario->posZ += mario->dh;
    luigi->posZ = mario->posZ;
    target->sprite->scaleY = DIV(luigi->posZ - target->posZ, target->ofsZ);

    if (mario->work.mash.landed != 0)
    {
        if (luigi->progress < end)
            luigi->flags.bits.absTarget = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_SLOW_DOWN(luigi, 0, 60, mario, luigi, target);

            if (step_in_window(luigi, zero, full))
            {
                hero_show_button(luigi, 3, 0, -0x10, 1);
                if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
                    SET_TIMING_RESULT(luigi, TIMING_HIT);
            }

            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                if (step_reached(luigi, end))
                {
                    gWorld->mode.bits.pressDone |= 3;
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    bros_undim_background();
                    hero_hide_button(luigi);
                }
                else if (luigi->progress <= end && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
                {
                    gWorld->mode.bits.pressDone |= 3;
                    if ((gWorld->mode.bits.pressDone & ~3) == 0)
                    {
                        SET_TIMING_RESULT(luigi, TIMING_MISSED);
                        body_speed_reset(mario, luigi, target);
                        bros_undim_background();
                        hero_hide_button(luigi);
                    }
                }
            }
        }
        tmode = TIMING_RESULT(luigi);

        if (tmode != TIMING_PENDING && step_in_window(luigi, full, end) && tmode > TIMING_MISSED)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, swing_adv_shake_start);
            return;
        }
    }
    if (TIMING_RESULT(luigi) == TIMING_HIT && (gSys.keys[1].pressed & mario->work.mash.button) != 0)
    {
        mario->work.mash.presses++;
        mario->work.mash.button ^= A_BUTTON | B_BUTTON;
    }
    if (luigi->flags.motion.done)
        self->state = swing_adv_weak_hit;
}

/* The enemy is hit; both heroes jump off it, Luigi to the right and Mario mirroring him to the left */
#define SWING_ADV_HIT(self, mario, luigi, target, effect, next)                                    \
    {                                                                                              \
        (target)->part->battleFlags.bits.staysUp = 0;                                              \
        SET_HIT_STATUS(luigi, 0, 0x100);                                                           \
        resolve_contact_action(luigi, target, 0, 0,                                                \
                               HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(8) | \
                                   HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);                 \
        (luigi)->count++;                                                                          \
        SPAWN_HIT_EFFECT(effect, target);                                                          \
        HERO_ACT_ONCE(mario, HERO_JUMP);                                                           \
        HERO_ACT_ONCE(luigi, HERO_JUMP);                                                           \
        (luigi)->sprite->oam.bits.flipX = 1;                                                       \
        if (ACTOR_ACTIVE(luigi))                                                                   \
        {                                                                                          \
            path_set_end(luigi, AIM_X(luigi) + 0x28, AIM_Y(luigi), 0, -1);                         \
            SET_JUMP_ARC(luigi, (luigi)->baseZ / 0x100 + 0x28, 0x600);                             \
        }                                                                                          \
        (mario)->targetX = (mario)->posX;                                                          \
        (self)->state = next;                                                                      \
    }

void swing_adv_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x63, -1);
        SWING_ADV_HIT(self, mario, luigi, target, 0x70B, swing_adv_weak_bounce);
    }
}

/* The jump off the enemy, which goes back to its height */
#define SWING_ADV_BOUNCE(self, next)                            \
    {                                                           \
        struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body; \
        struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body; \
        struct Actor *target = (self)->target;                  \
                                                                \
        path_step(luigi);                                       \
        if (target->sprite->scaleY <= 0xFF)                     \
        {                                                       \
            target->sprite->scaleY += 8;                        \
            if (target->sprite->scaleY > 0x100)                 \
                target->sprite->scaleY = 0x100;                 \
        }                                                       \
        mario->posX = mario->targetX * 2 - luigi->posX;         \
        mario->posY = luigi->posY;                              \
        mario->posZ = luigi->posZ;                              \
        if (arc_mark_reached(luigi))                            \
        {                                                       \
            HERO_ACT_ONCE(mario, HERO_FALL);                    \
            HERO_ACT_ONCE(luigi, HERO_FALL);                    \
        }                                                       \
        if (luigi->flags.motion.done)                           \
        {                                                       \
            play_sound(0x2E, -1);                               \
            target->sprite->scaleY = 0x100;                     \
            effect_spawn_at(0x1E, POS_PX(luigi), luigi);        \
            effect_spawn_at(0x1E, POS_PX(mario), mario);        \
            HERO_ACT_ONCE(mario, HERO_LAND);                    \
            HERO_ACT_ONCE(luigi, HERO_LAND);                    \
            (self)->state = next;                               \
        }                                                       \
    }

void swing_adv_weak_bounce(struct Actor *self)
{
    SWING_ADV_BOUNCE(self, swing_adv_weak_return);
}

void swing_adv_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void swing_adv_shake_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if ((gSys.keys[1].pressed & mario->work.mash.button) != 0)
    {
        mario->work.mash.presses++;
        mario->work.mash.button ^= A_BUTTON | B_BUTTON;
    }
    if (mario->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(mario, 0x50);
        self->state = swing_adv_shake;
    }
}

extern const u8 gSwingAdvPresses[];

/* Enough presses of A and B in turn make the target drop one of its two items, once per battle. The more likely
 * it drops them at all, the fewer presses it takes. */
void swing_adv_shake(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct PartTemplate *drops;
    struct Actor *fxObj;
    s32 weightTotal;
    u32 itemId;
    u32 itemKind;
    u32 fxId;
    u8 phase[3];

    path_advance_flagged(mario);
    drops = target->part->template;
    weightTotal = drops->dropWeight1 + drops->dropWeight0;
    if (weightTotal != 0 && (gSys.keys[1].pressed & mario->work.mash.button) != 0)
    {
        mario->work.mash.presses++;
        mario->work.mash.button ^= A_BUTTON | B_BUTTON;
        memcpy(phase, gSwingAdvPresses, 3);
        if (!target->part->turns.half.hi.bits.dropState &&
            DIV(phase[gWorld->turnFlags.bits.brosLevel] * 8, weightTotal + 4) < mario->work.mash.presses)
        {
            mario->work.mash.button = 0;
            body_speed_reset(mario, luigi, target);
            hero_hide_button(luigi);
            bros_undim_background();
            battle_word_show(2, mario, 0x28, -0x18);
            if (drops->dropWeight0 <= (u32)rand_below(weightTotal, mt19937_next()))
                itemId = drops->dropItem1;
            else
                itemId = drops->dropItem0;
            apply_slot_reward(itemId, 1);
            target->part->turns.bits.dropState = 1;
            fxId = 0;
            itemKind = itemId >> 7;
            if (itemKind == 4)
            {
                fxId = gItemTable[itemId & 0x7F].icon + 0x4188;
                show_slot4_text_left(*gItemTable[itemId & 0x7F].names[gSys.lang]);
                play_sound(0x67, -1);
            }
            else if (itemKind == 1)
            {
                fxId = 0x4193;
                show_slot4_text_left(*gRowTableC[itemId & 0x7F].names[gSys.lang]);
                play_sound(0x67, -1);
            }
            else if (itemKind == 2)
            {
                fxId = 0x4194;
                show_slot4_text_left(*gRowTable[itemId & 0x7F].names[gSys.lang]);
                play_sound(0x67, -1);
            }
            if (fxId != 0)
            {
                fxObj = obj_spawn_linked(mario, fxId, NULL);
                fxObj->posX = target->posX + target->ofsX * 0x100;
                fxObj->posY = target->posY + target->ofsY * 0x100;
                fxObj->posZ = target->posZ + target->ofsZ * 0x100;
                fxObj->showFlags.bits.shadow = 1;
                if (ACTOR_ACTIVE(fxObj))
                    fxObj->state = swing_item_jump;
            }
        }
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x55, -1);
        body_speed_reset(mario, luigi, target);
        hero_hide_button(luigi);
        bros_undim_background();
        SWING_ADV_HIT(self, mario, luigi, target, 0x2E47, swing_adv_good_bounce);
    }
}

void swing_adv_good_bounce(struct Actor *self)
{
    SWING_ADV_BOUNCE(self, swing_adv_good_return);
}

void swing_adv_good_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void swing_item_jump(struct Actor *self)
{
    if (ACTOR_ACTIVE(self))
    {
        path_set_end(self, AIM_X(self) - 0x1E, AIM_Y(self), 0, -1);
        SET_JUMP_ARC(self, self->baseZ / 0x100 + 0x28, 0x600);
    }
    self->state = swing_item_fly;
}

void swing_item_fly(struct Actor *self)
{
    path_step(self);
    if (self->flags.motion.done)
    {
        sprite_hide(self->sprite);
        self->state = swing_item_end;
    }
}

void swing_adv_grab_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    HERO_PLAY_ONCE(mario, 8, 0x2032);
    self->state = swing_adv_whirl;
}

void swing_bros_good_hit(struct Actor *self)
{
    self->state = swing_adv_jump;
}

void swing_bros_weak_hit(struct Actor *self)
{
    self->state = swing_bros_weak_bounce;
}

void swing_bros_missed_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    luigi->u.dx = 0x400;
    luigi->dh = 0x400;
    self->state = swing_bros_missed_recoil;
}

/* Off the screen on the left Luigi comes back in from the right. */
void swing_bros_missed_fly(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        effect_spawn_at(0x2FF9, POS_PX(luigi), luigi);
        play_sound(0x30, -1);
        luigi->posX += 0x12000;
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;
        self->state = swing_bros_missed_aim;
    }
}

void swing_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        HERO_STAND(mario);
        self->state = swing_bros_wait_luigi;
    }
}

void swing_item_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == NULL && luigi->state == NULL)
    {
        release_slot4_tiles();
        obj_release(self);
    }
}

void swing_adv_whirl(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(&gWorld->slots[SLOT_LUIGI]->body);
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_PLAY_ONCE(mario, 9, 0x2032);
        self->state = swing_adv_catch;
    }
}
