/* Thunder Bros. (gLuigiBrosAttacks[6]): Luigi charges himself (B), jumps off Mario's head at the target (B)
 * and strikes; with a press at the right time he rises above the enemies and strikes them all. When the
 * charge fails, both get the shock. A during the jump starts the advanced form (thunder_adv_*): Mario steps
 * aside and bats the glowing Luigi at the target with his hammer (A). When Luigi strikes it in time (B) it
 * is blown off its place, else he slides through under it and only tosses it up. Luigi's child is the
 * spark, later the glow around him. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/hero_inline.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/pair_start.h"
#include "battle/bros/thunder_bros.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* The glow around Luigi (his child) plays the action, too. */
#define THUNDER_GLOW_PLAY(luigi, action)                                   \
    if ((luigi)->child != NULL)                                            \
    {                                                                      \
        sprite_set_action((luigi)->child, action, SPRITE_THUNDER_GLOW, 0); \
        (luigi)->child->sprite->flags.bits.mode = ANIM_LOOP;               \
    }

/* The charged Luigi plays an action once, or over and over. */
#define THUNDER_PLAY_ONCE(luigi, action)                 \
    HERO_PLAY_ONCE(luigi, action, SPRITE_LUIGI_THUNDER); \
    THUNDER_GLOW_PLAY(luigi, action)
#define THUNDER_PLAY_LOOP(luigi, action)                 \
    HERO_PLAY_LOOP(luigi, action, SPRITE_LUIGI_THUNDER); \
    THUNDER_GLOW_PLAY(luigi, action)

/* Starts a bros move with thunder_bros_line_up. */
u32 thunder_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, thunder_bros_line_up);
    return 1;
}

void thunder_bros_line_up(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    gWorld->brosMove = BROS_THUNDER;
    gWorld->mode.bits.advance = (gParty->bros[1].hintHand & 1) + (gParty->bros[1].advancedHand & 1) * 2;
    play_sound(SE_BRO_HURRY, -1);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, battle_map_camera_x(battle_map()) + 0x40,
                     battle_map_camera_y(battle_map()) + 0x6E, 0, -1);
        path_set_speed(mario, 0x200);
    }
    HERO_REST_AND_END(mario);

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, battle_map_camera_x(battle_map()) + 0x1E,
                     battle_map_camera_y(battle_map()) + 0x6E, 0, -1);
        path_set_speed(luigi, 0x200);
    }
    HERO_REST(luigi);
    self->state = thunder_bros_luigi_back;
}

void thunder_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == NULL)
    {
        HERO_START_PATH(luigi, 0x10);
        self->state = thunder_bros_spark;
    }
}

void thunder_bros_spark(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *spawned;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x87, -1);
        HERO_PLAY_ONCE(luigi, 0, SPRITE_LUIGI_HAND);
        spawned = actor_spawn_child(luigi, SPRITE_SPARK, NULL);
        spawned->flags.bits.ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth - 3;
        spawned->flags.bits.noShadow = 1;
        spawned->posX += 0x1200;
        spawned->posZ += 0xE00;
        spawned = actor_spawn_child(spawned, 0, NULL);
        sprite_set_action(spawned, 0, 0x20B9, 0);
        spawned->posZ += 0x1000;
        spawned->sprite->flags.bits.mode = ANIM_LOOP;
        spawned->flags.bits.ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth + 2;
        spawned->flags.bits.noShadow = 1;

        HERO_START_PATH(luigi, 0x78);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = thunder_bros_charge;
    }
}

void thunder_bros_charge(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 goOnFrom;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    pressEnd = PATH_END;
    path_advance_flagged(luigi);
    perFrame = luigi->motionStart;
    slowStart = pressStart - perFrame * 30;
    pressStart -= (((perFrame * 2 + perFrame) << 2) + perFrame) << 1;
    goOnFrom = pressStart;

    TIMED_PRESS(luigi, slowStart, 50, pressStart, pressEnd, luigi, B_BUTTON, 0, -0x28, 3, 0, -0x3C, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, thunder_bros_glow)

    if (step_reached(luigi, pressStart))
    {
        play_sound(0x156, -1);
        if (ACTOR_ACTIVE(luigi->child))
        {
            sprite_set_action(luigi->child, 1, SPRITE_SPARK, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }

    if (TIMING_RESULT(luigi) == TIMING_MISSED)
        luigi->flags.bits.absTarget = 1;

    if (!luigi->flags.motion.done)
        return;

    actor_release(luigi->child->child);
    actor_release(luigi->child);
    play_sound(0x9B, -1);
    HERO_PLAY_ONCE(luigi, 3, SPRITE_LUIGI_HAND);
    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_X(mario) - 0x14, AIM_Y(mario), 0, -1);
        path_set_speed(luigi, 0x200);
    }
    self->state = thunder_bros_missed_touch;
}

/* Luigi has shocked himself and staggers into Mario, then both into the target. */
void thunder_bros_missed_touch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_PLAY_LOOP(mario, 0, SPRITE_MARIO_THUNDER);
        HERO_PLAY_LOOP(luigi, 4, SPRITE_LUIGI_HAND);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 10, AIM_Y(target), 0, -1);
            path_set_speed(luigi, 0x200);
        }
        self->state = thunder_bros_missed_hit;
    }
}

void thunder_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->posX += luigi->posX - luigi->baseX;
    mario->posY += luigi->posY - luigi->baseY;
    mario->posZ += luigi->posZ - luigi->baseZ;
    if (luigi->flags.motion.done)
    {
        play_sound(SE_HIT, -1);
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_THUNDER | HIT_PIERCES |
                       HIT_POPUP_ON_GROUND);
        SPAWN_HIT_EFFECT_AT(0x6C4, target, 0, 0);
        HERO_START_PATH(luigi, 0x10);
        self->state = thunder_bros_missed_return;
    }
}

void thunder_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(SE_BRO_HURRY, -1);

        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void thunder_bros_glow(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    actor_release(luigi->child->child);
    PUT_AT_ACTOR(luigi->child, luigi);
    THUNDER_PLAY_ONCE(luigi, 1);
    self->state = thunder_bros_jump_on_mario;
}

void thunder_bros_jump_on_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 height;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        THUNDER_PLAY_ONCE(luigi, 2);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(mario) - 12, -1);
            if (mario == &mario->part->body)
                height = mario->ofsZ;
            else
            {
                actor_load_touch_box(mario, 0);
                height = mario->boxMaxZ;
            }
            height += mario->baseZ / 0x100;
            height = height + DIV(0x400, (height * height) / 64 + 0x20);
            luigi->arcHeight = height;
            path_set_jump_speed(luigi, 0x400);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = thunder_bros_mario_fall;
    }
}

/* Until Luigi comes down on Mario, A starts the advanced form. */
void thunder_bros_mario_fall(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 perFrame;
    s32 pressStart;
    s32 goOnFrom;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(luigi);
    PUT_AT_ACTOR(luigi->child, luigi);

    if (gWorld->mode.bits.advance != ADVANCE_NONE)
    {
        perFrame = luigi->motionStart;
        /* both marks lie 26 frames before the end of the path */
        goOnFrom = pressEnd + perFrame * -26;
        pressStart = pressEnd + perFrame * -26;
        pressEnd -= perFrame * 14;

        if (actor_progress(luigi) < pressEnd)
            luigi->flags.bits.absTarget = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (gWorld->mode.bits.advance != ADVANCE_NONE && step_reached(luigi, goOnFrom))
            {
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_30(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                bros_dim_background(0x4C, 0xC);
            }
            PRESS_WINDOW_ADVANCE(luigi, pressStart, pressEnd, -22, 0, 8, -0x28, mario, luigi, target);
            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                PRESS_MISSED(luigi, pressEnd, mario, A_BUTTON, 8, -0x28, mario, luigi, target);
            }
        }
        ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, thunder_adv_start)

        if (!step_reached(luigi, pressEnd))
            return;
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = thunder_bros_mario_bounce;
}

void thunder_bros_mario_bounce(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    struct Actor *child;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 goOnFrom;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(luigi);
    child = luigi->child;
    PUT_AT_ACTOR(child, luigi);
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 8;
    pressStart = pressEnd - perFrame * 4;
    goOnFrom = pressEnd - perFrame * 4;
    pressEnd += perFrame * 8;

    TIMED_PRESS(luigi, slowStart, 30, pressStart, pressEnd, luigi, B_BUTTON, 0x18, 0, 1, 0x2E, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, thunder_bros_high_jump)

    if (luigi->posZ < luigi->baseZ && luigi->posZ < mario->posZ + (mario->ofsZ << 8))
    {
        if (mario->sprite->scaleY == 0x100)
        {
            THUNDER_PLAY_ONCE(luigi, 3);
            HERO_PLAY_LOOP(mario, 0, SPRITE_MARIO_THUNDER);
        }
        mario->sprite->scaleY = DIV(luigi->posZ, mario->posZ / 0x100 + mario->ofsZ);
    }

    if (luigi->flags.motion.done)
    {
        play_sound(SE_BRO_JUMP, -1);
        THUNDER_PLAY_ONCE(luigi, 4);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 0x10, AIM_Y(target), AIM_Z(target), -1);
            JUMP_ON_TOP(luigi, target, 32, 0x500);
        }
        self->state = thunder_bros_weak_hit;
    }
}

void thunder_bros_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    PUT_AT_ACTOR(luigi->child, luigi);
    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 0x10;
        if (mario->sprite->scaleY > 0xFF)
        {
            mario->sprite->scaleY = 0x100;
            HERO_STAND(mario);
        }
    }
    if (luigi->flags.motion.done)
    {
        actor_release(luigi->child);
        play_sound(SE_BRO_BUMP, -1);
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_THUNDER | HIT_PIERCES |
                       HIT_REACHES | HIT_LOWERS_DEF | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0x6C4, target, 0, 0);
        THUNDER_PLAY_ONCE(luigi, 5);
        self->state = thunder_bros_weak_hop;
    }
}

void thunder_bros_weak_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        THUNDER_PLAY_ONCE(luigi, 6);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 0x18, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, luigi->baseZ / 0x100 + 0xC, 0x400);
        }
        luigi->motionStart = 0x2E8; /* 0x4000 / 22 */
        self->state = thunder_bros_weak_return;
    }
}

void thunder_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(SE_BRO_HURRY, -1);
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void thunder_bros_high_jump(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(0x2F7D, POS_PX(self), self);
    THUNDER_PLAY_ONCE(luigi, 4);
    luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, battle_map_camera_x(battle_map()) + 0xA0,
                     battle_map_camera_y(battle_map()) + 0x73, 0x55, -1);
        SET_JUMP_ARC(luigi, 0x5C, 0x433);
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = thunder_bros_high_rise;
}

void thunder_bros_high_rise(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 goOnFrom;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(luigi);
    PUT_AT_ACTOR(luigi->child, luigi);

    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 0x10;
        if (mario->sprite->scaleY > 0xFF)
        {
            mario->sprite->scaleY = 0x100;
            HERO_STAND(mario);
        }
    }

    perFrame = luigi->motionStart;
    slowStart = -(perFrame * 9) + 0x4000;
    goOnFrom = PATH_END - perFrame * 6;
    pressStart = goOnFrom;
    pressEnd = perFrame * 10 + PATH_END;
    TIMED_PRESS(luigi, slowStart, 50, pressStart, pressEnd, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, thunder_bros_strike)

    if (step_reached(luigi, pressStart))
    {
        THUNDER_PLAY_LOOP(luigi, 7);
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x11F, -1);
        THUNDER_PLAY_ONCE(luigi, 10);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi), AIM_Y(luigi), 0, -1);
            path_set_accel(luigi, 0, 0x100);
        }
        self->state = thunder_bros_fizzled_hit;
    }
}

/* Too late: Luigi falls to the ground, which still hits all enemies, only weaker. */
void thunder_bros_fizzled_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 i;

    path_accel_step(luigi);
    PUT_AT_ACTOR(luigi->child, luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x9B, -1);
        actor_release(luigi->child);
        THUNDER_PLAY_LOOP(luigi, 0xB);
        for (i = 0; i < 6; i++)
        {
            struct Actor *targetBody = &gWorld->slots[i]->body;

            if (targetBody->mode.bits.side == SIDE_ENEMY && !targetBody->part->attackFlags.bits.untargetable)
            {
                SET_HIT_STATUS(luigi, 0x1E, 0xCC);
                bro_attack_hit(luigi, targetBody, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_THUNDER |
                                   HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->count++;
                SPAWN_HIT_EFFECT_AT(0x6D4, targetBody, 0, 0);
            }
        }
        HERO_START_PATH(luigi, 0x20);
        self->state = thunder_bros_fizzled_return;
    }
}

void thunder_bros_fizzled_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(SE_BRO_HURRY, -1);
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void thunder_bros_strike(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x15E, -1);
    THUNDER_PLAY_ONCE(luigi, 8);
    actor_release(luigi->child);
    effect_spawn_at(0x69F, POS_PX(luigi), luigi);
    self->state = thunder_bros_strike_wait;
}

void thunder_bros_strike_wait(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(luigi, 0xE);
        self->state = thunder_bros_strike_all;
    }
}

void thunder_bros_strike_all(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;
    s32 i;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        for (i = 0; i < 6; i++)
        {
            target = &gWorld->slots[i]->body;
            if (target->mode.bits.side == SIDE_ENEMY && !target->part->attackFlags.bits.untargetable)
            {
                SET_HIT_STATUS(luigi, 0x55, 0xC0);
                bro_attack_hit(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_THUNDER |
                                   HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->count++;
                SPAWN_HIT_EFFECT_AT(0, target, 0, 0);
            }
        }
        THUNDER_PLAY_LOOP(luigi, 9);
        HERO_START_PATH(luigi, 0x20);
        self->state = thunder_bros_strike_fall;
    }
}

void thunder_bros_strike_fall(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_ACT_ONCE(luigi, HERO_JUMP);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 0x28, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, luigi->baseZ / 0x100 + 2, 0x600);
        }
        self->state = thunder_bros_strike_return;
    }
}

void thunder_bros_strike_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(SE_BRO_FALL, -1);
        play_sound(SE_BRO_HURRY, -1);
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void thunder_adv_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario) - 0x1E, AIM_Y(mario), 0, -1);
        path_set_speed(mario, 0x300);
    }
    HERO_REST(mario);
    mario->sprite->oam.bits.flipX = 0;
    HERO_END(mario);
    self->state = thunder_adv_luigi_lands;
}

void thunder_adv_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        play_sound(SE_BRO_FALL, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->motionStart = DIV(PATH_END, 0x20);
            luigi->progress = 0; /* 0 */
            luigi->flags.bits.absTarget = 0;
        }
        HERO_PLAY_ONCE(mario, 0, SPRITE_MARIO_HAMMER);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = thunder_adv_swing;
    }
}

void thunder_adv_swing(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 goOnFrom;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    pressEnd = PATH_END;
    path_advance_flagged(luigi);
    perFrame = luigi->motionStart;
    slowStart = pressStart - perFrame * 14;
    pressStart -= perFrame * 12;
    goOnFrom = pressStart;

    TIMED_PRESS(luigi, slowStart, 30, pressStart, pressEnd, mario, A_BUTTON, -8, -0x24, 1, 0x2E, -8, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, thunder_adv_bat)

    if (step_reached(luigi, pressStart) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_LOOP(mario, 1, SPRITE_MARIO_HAMMER);
    }

    if (!luigi->flags.motion.done)
        return;

    play_sound(SE_BRO_SWING, -1);
    HERO_PLAY_ONCE(mario, 3, SPRITE_MARIO_HAMMER);
    HERO_START_PATH(luigi, 6);
    self->state = thunder_adv_weak_start;
}

void thunder_adv_weak_start(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x11F, -1);
        THUNDER_PLAY_LOOP(luigi, 0xE);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 10, AIM_Y(target), 0, -1);
            path_set_speed(luigi, 0x300);
        }
        self->state = thunder_adv_weak_hit;
    }
}

void thunder_adv_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    PUT_AT_ACTOR(luigi->child, luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(SE_BRO_BUMP, -1);
        actor_release(luigi->child);
        SET_HIT_STATUS(luigi, 0, 0xE6);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_THUNDER | HIT_PIERCES |
                           HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
        luigi->count++;
        SPAWN_HIT_EFFECT_AT(0x6C4, target, 0, 0);
        THUNDER_PLAY_ONCE(luigi, 0xF);
        self->state = thunder_adv_weak_wait;
    }
}

void thunder_adv_weak_wait(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(luigi, 0x10);
        self->state = thunder_adv_weak_return;
    }
}

void thunder_adv_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(SE_BRO_HURRY, -1);
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void thunder_adv_bat(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(0x2FE6, POS_PX(self), self);
    HERO_PLAY_ONCE(mario, 2, SPRITE_MARIO_HAMMER);
    THUNDER_PLAY_ONCE(luigi, 0xC);
    luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = thunder_adv_bat_wait;
}

void thunder_adv_bat_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_STAND(mario);
        HERO_START_PATH(luigi, 10);
        self->state = thunder_adv_launch;
    }
}

void thunder_adv_launch(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 x;
    s32 y;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x41, -1);
        THUNDER_PLAY_LOOP(luigi, 0xD);
        if (ACTOR_ACTIVE(luigi))
        {
            x = target->baseX / 0x100;
            x += target->ofsX;
            y = target->baseY / 0x100;
            y += target->ofsY;
            path_set_end(luigi, x, y, 0, -1);
            path_set_speed(luigi, 0x300);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = thunder_adv_fly;
    }
}

void thunder_adv_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    struct Actor *child;
    s32 pressEnd;
    s32 pressStart;
    s32 perFrame;
    s32 slowStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pressStart = PATH_END;
    path_step(luigi);
    child = luigi->child;
    PUT_AT_ACTOR(child, luigi);
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 4;
    pressEnd += perFrame * 10;

    TIMED_PRESS(luigi, slowStart, 25, pressStart, pressEnd, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, pressStart, pressEnd, thunder_adv_blast)

    if (!luigi->flags.motion.done)
        return;

    play_sound(0x9B, -1);
    if (target->baseZ == 0 && ACTOR_ACTIVE(target))
        target->state = thunder_adv_enemy_tossed;
    THUNDER_PLAY_ONCE(luigi, 0x12);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    HERO_START_PATH(luigi, 8);
    target->work.partner.joined = 1;
    self->state = thunder_adv_toss_rise;
}

/* Luigi rises under the target and tosses it up as soon as he reaches it. */
void thunder_adv_toss_rise(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (target->work.partner.joined != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        ACTOR_ACTIVE(target))
        target->state = thunder_adv_enemy_tossed;
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 24, AIM_Y(target), 0, -1);
            luigi->arcHeight = 0x20; /* arc height */
            path_set_jump_speed(luigi, 0x600);
        }
        THUNDER_PLAY_ONCE(luigi, 0x13);
        self->state = thunder_adv_toss_fly;
    }
}

void thunder_adv_toss_fly(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    PUT_AT_ACTOR(luigi->child, luigi);
    if (target->work.partner.joined != 0 && target->baseZ < luigi->posZ + luigi->ofsZ && ACTOR_ACTIVE(target))
        target->state = thunder_adv_enemy_tossed;
    if (luigi->flags.motion.done)
    {
        play_sound(0x65, -1);
        HERO_PLAY_ONCE(luigi, 0, SPRITE_LUIGI_STUMBLE);
        self->state = thunder_adv_toss_return;
    }
}

void thunder_adv_toss_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s16 *facing;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        actor_release(luigi->child);
        play_sound(SE_BRO_HURRY, -1);

        HERO_GO_HOME(mario, 0x400);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = (facing = (s16 *)&mario->targetX)[0] >= facing[1];
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(mario);

        HERO_GO_HOME(luigi, 0x400);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = (facing = (s16 *)&luigi->targetX)[0] >= facing[1];
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(luigi);
    }
}

/* The state of the target: it gets the hit and flies back to its place. An enemy that hammers can't hit stays
 * where it is. */
void thunder_adv_enemy_tossed(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *hitObj = self;
    struct ActorPart *part;
    struct ActorPart *head;

    if (self->part->template->reaction.byte & REACTION_AVOIDS_HAMMER)
    {
        self->state = NULL;
        return;
    }
    self->part->battleFlags.bits.bit3 = 1;
    self->part->battleFlags.bits.staysUp = 1;
    SET_HIT_STATUS(luigi, 0x46, 0xCC);
    bro_attack_hit(luigi, self, 0, 0,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_THUNDER | HIT_PIERCES |
                       HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
    luigi->count++;
    SPAWN_HIT_EFFECT_AT(0x6C4, self, 0, 0);
    self->work.partner.joined = 0;
    head = self->part;
    if (head->link != NULL)
    {
        struct ActorPart *root;

        self->state = NULL;
        root = head;
        while (!root->template->status.bits.mainPart)
            root = root->link;
        self = &root->body;
        root->body.motionSpeed = hitObj->motionSpeed;
    }
    self->target = hitObj;
    if (ACTOR_ACTIVE(self))
    {
        part = self->part;
        path_set_end(self, HOME_PX(part), -1);
        SET_JUMP_ARC(self, self->part->homeZ / 0x100 + 0x30, 0x600);
    }
    self->state = thunder_adv_tossed_land;
}

void thunder_adv_blast(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    play_sound(0x15E, -1);
    actor_release(luigi->child);
    if (ACTOR_ACTIVE(target))
        target->state = thunder_adv_enemy_blasted;
    effect_spawn_at(0x6AF, POS_PX(luigi), luigi);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    THUNDER_PLAY_ONCE(luigi, 0x10);
    self->state = thunder_adv_blast_hop;
}

void thunder_adv_blast_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        THUNDER_PLAY_ONCE(luigi, 0x11);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 24, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, 0x30, 0x600);
        }
        self->state = thunder_adv_blast_land;
    }
}

void thunder_adv_blast_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(SE_BRO_FALL, -1);
        effect_spawn_at(0x1E, POS_PX(luigi), luigi);
        HERO_ACT_ONCE(luigi, HERO_LAND);
        luigi->sprite->oam.bits.flipX = 1;
        self->state = thunder_adv_blast_return;
    }
}

void thunder_adv_blast_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s16 *span;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);

        HERO_GO_HOME(mario, 0x400);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = (span = (s16 *)&mario->targetX)[0] >= span[1];
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(mario);

        HERO_GO_HOME(luigi, 0x400);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = (span = (s16 *)&luigi->targetX)[0] >= span[1];
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(luigi);
    }
}

void thunder_adv_enemy_blasted(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *hitObj = self;
    struct ActorPart *part;

    if (self->part->template->reaction.byte & REACTION_AVOIDS_HAMMER)
    {
        SET_HIT_STATUS(luigi, 0x48, 0xF3);
        bro_attack_hit(luigi, self, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_THUNDER | HIT_PIERCES |
                           HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
        luigi->count++;
        SPAWN_HIT_EFFECT_AT(0x6C4, self, 0, 0);
        self->state = NULL;
        return;
    }
    self->part->battleFlags.bits.staysUp = 1;
    SET_HIT_STATUS(luigi, 0x48, 0xF3);
    bro_attack_hit(luigi, self, 0, 0,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_THUNDER | HIT_PIERCES |
                       HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
    luigi->count++;
    SPAWN_HIT_EFFECT_AT(0x6C4, self, 0, 0);

    if (self->part->link != NULL)
    {
        struct ActorPart *walk;

        self->state = NULL;
        walk = self->part;
        while (!walk->template->status.bits.mainPart)
            walk = walk->link;
        self = &walk->body;
        walk->body.motionSpeed = hitObj->motionSpeed;
    }
    self->target = hitObj;
    if (ACTOR_ACTIVE(self))
    {
        part = self->part;
        path_set_end(self, HOME_PX(part), -1);
        SET_JUMP_ARC(self, self->part->homeZ / 0x100 + 0x40, 0x580);
    }
    self->state = thunder_adv_blasted_land;
}

void thunder_adv_blasted_land(struct Actor *self)
{
    struct Actor *target = self->target;

    path_step(self);
    if (self->flags.motion.done)
    {
        play_sound(SE_BRO_FALL, -1);
        self->state = NULL;
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);
        else
            target->state = NULL;
    }
}

void thunder_adv_tossed_land(struct Actor *self)
{
    struct Actor *target = self->target;

    path_step(self);
    if (self->flags.motion.done)
    {
        play_sound(SE_BRO_FALL, -1);
        self->state = NULL;
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);
        else
            target->state = NULL;
    }
}

void thunder_adv_luigi_lands(struct Actor *obj)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *body = &luigiPart->body;

    path_jump_step(body);
    body->child->posX = body->posX;
    body->child->posY = body->posY;
    body->child->posZ = body->posZ;
    if (luigiPart->body.flags.motion.done)
        obj->state = thunder_adv_wait_mario;
}

void thunder_bros_luigi_back(struct Actor *obj)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, -1, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        obj->state = thunder_bros_wait_mario;
    }
}
