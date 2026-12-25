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
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* The glow around Luigi (his child) plays the action, too. */
#define THUNDER_GLOW_PLAY(luigi, action)                               \
    if ((luigi)->child != NULL)                                        \
    {                                                                  \
        PLAY_SPRITE_LOOP((luigi)->child, action, SPRITE_THUNDER_GLOW); \
    }

/* The charged Luigi plays an action once, or over and over. */
#define THUNDER_PLAY_ONCE(luigi, action)                 \
    HERO_PLAY_ONCE(luigi, action, SPRITE_LUIGI_THUNDER); \
    THUNDER_GLOW_PLAY(luigi, action)

#define THUNDER_PLAY_LOOP(luigi, action)                 \
    HERO_PLAY_LOOP(luigi, action, SPRITE_LUIGI_THUNDER); \
    THUNDER_GLOW_PLAY(luigi, action)

/* ==========================================================================
 * The normal form
 * ========================================================================== */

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
    gWorld->mode.advance =
        (gParty->bros[PARTY_LUIGI].hintHand & 1) + (gParty->bros[PARTY_LUIGI].advancedHand & 1) * 2;
    play_sound(SE_BRO_HURRY, -1);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, battle_map_camera_x(battle_map()) + 64, battle_map_camera_y(battle_map()) + 110,
                     0, -1);
        path_set_speed(mario, FIXED(2));
    }

    HERO_WALK_AND_END(mario);

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, battle_map_camera_x(battle_map()) + 30, battle_map_camera_y(battle_map()) + 110,
                     0, -1);
        path_set_speed(luigi, FIXED(2));
    }

    HERO_WALK(luigi);
    self->state = thunder_bros_luigi_back;
}

void thunder_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == NULL)
    {
        HERO_START_PATH(luigi, 16);
        self->state = thunder_bros_spark;
    }
}

void thunder_bros_spark(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *spawned;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_THUNDER_SPARK, -1);
        HERO_PLAY_ONCE(luigi, HAND_RAISE, SPRITE_LUIGI_HAND);

        spawned = actor_spawn_child(luigi, SPRITE_SPARK, NULL);
        spawned->flags.ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth - 3;
        spawned->flags.noShadow = 1;
        spawned->posX += PIXELS(18);
        spawned->posZ += PIXELS(14);

        spawned = actor_spawn_child(spawned, 0, NULL);
        PLAY_SPRITE(spawned, ONLY_ACTION, SPRITE_SPARK_RAYS);
        spawned->posZ += PIXELS(16);
        spawned->sprite->flags.mode = ANIM_LOOP;
        spawned->flags.ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth + 2;
        spawned->flags.noShadow = 1;

        HERO_START_PATH(luigi, 120);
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

    TIMED_PRESS(luigi, slowStart, 50, pressStart, pressEnd, luigi, B_BUTTON, 0, -40, WORD_OK, 0, -60, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, thunder_bros_glow)

    if (step_reached(luigi, pressStart))
    {
        play_sound(SE_THUNDER_READY, -1);
        if (ACTOR_ACTIVE(luigi->child))
        {
            PLAY_SPRITE_ONCE(luigi->child, HAND_LIGHT_FULL, SPRITE_SPARK);
        }
    }

    if (TIMING_RESULT(luigi) == TIMING_MISSED)
        luigi->flags.arrived = 1;

    if (!luigi->flags.arrived)
        return;

    actor_release(luigi->child->child);
    actor_release(luigi->child);
    play_sound(SE_THUNDER_BOLT, -1);

    HERO_PLAY_ONCE(luigi, LUIGI_HAND_REACH_OVER, SPRITE_LUIGI_HAND);
    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_X(mario) - 20, AIM_Y(mario), 0, -1);
        path_set_speed(luigi, FIXED(2));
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
    if (luigi->flags.arrived)
    {
        HERO_PLAY_LOOP(mario, MARIO_THUNDER_SHOCKED, SPRITE_MARIO_THUNDER);
        HERO_PLAY_LOOP(luigi, LUIGI_HAND_SHOCK, SPRITE_LUIGI_HAND);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 10, AIM_Y(target), 0, -1);
            path_set_speed(luigi, FIXED(2));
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

    if (luigi->flags.arrived)
    {
        play_sound(SE_HIT, -1);
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_THUNDER | HIT_PIERCES |
                       HIT_POPUP_ON_GROUND);
        SPAWN_HIT_EFFECT_AT(EFFECT_THUNDER_HIT, target, 0, 0);
        HERO_START_PATH(luigi, 16);

        self->state = thunder_bros_missed_return;
    }
}

void thunder_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_BRO_HURRY, -1);

        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void thunder_bros_glow(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    actor_release(luigi->child->child);
    PUT_AT_ACTOR(luigi->child, luigi);
    THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_GLOW);
    self->state = thunder_bros_jump_on_mario;
}

void thunder_bros_jump_on_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 height;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_STEP_UP);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(mario) - 12, -1);
            if (mario == &mario->part->body)
            {
                height = mario->ofsZ;
            }
            else
            {
                actor_load_touch_box(mario, 0);
                height = mario->boxMaxZ;
            }

            height += TO_PIXELS(mario->baseZ);
            height = height + DIV(1024, (height * height) / 64 + 32);
            luigi->arcHeight = height;
            path_set_jump_speed(luigi, FIXED(4));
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

    if (gWorld->mode.advance != ADVANCE_NONE)
    {
        perFrame = luigi->motionStart;

        /* both marks lie 26 frames before the end of the path */
        goOnFrom = pressEnd + perFrame * -26;
        pressStart = pressEnd + perFrame * -26;
        pressEnd -= perFrame * 14;

        if (actor_progress(luigi) < pressEnd)
            luigi->flags.arrived = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (gWorld->mode.advance != ADVANCE_NONE && step_reached(luigi, goOnFrom))
            {
                if (gWorld->brosFlags.slowPress)
                    body_speed_30(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);

                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            PRESS_WINDOW_ADVANCE(luigi, pressStart, pressEnd, -22, 0, 8, -40, mario, luigi, target);
            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                PRESS_MISSED(luigi, pressEnd, mario, A_BUTTON, 8, -40, mario, luigi, target);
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

    TIMED_PRESS(luigi, slowStart, 30, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, WORD_GOOD, 46, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, thunder_bros_high_jump)

    if (luigi->posZ < luigi->baseZ && luigi->posZ < mario->posZ + PIXELS(mario->ofsZ))
    {
        if (mario->sprite->scaleY == FIXED(1))
        {
            THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_STAND);
            HERO_PLAY_LOOP(mario, MARIO_THUNDER_SHOCKED, SPRITE_MARIO_THUNDER);
        }

        mario->sprite->scaleY = DIV(luigi->posZ, TO_PIXELS(mario->posZ) + mario->ofsZ);
    }

    if (luigi->flags.arrived)
    {
        play_sound(SE_BRO_JUMP, -1);
        THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_LEAP);
        luigi->sprite->flags.mode = ANIM_HOLD_LAST;
        luigi->child->sprite->flags.mode = ANIM_HOLD_LAST;

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 16, AIM_Y(target), AIM_Z(target), -1);
            JUMP_ON_TOP(luigi, target, 32, FIXED(5));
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

    if (mario->sprite->scaleY < FIXED(1))
    {
        mario->sprite->scaleY += FIXED(0.0625);
        if (mario->sprite->scaleY >= FIXED(1))
        {
            mario->sprite->scaleY = FIXED(1);
            HERO_STAND(mario);
        }
    }

    if (luigi->flags.arrived)
    {
        actor_release(luigi->child);
        play_sound(SE_BUMP, -1);
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_THUNDER | HIT_PIERCES |
                       HIT_REACHES | HIT_LOWERS_DEF | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(EFFECT_THUNDER_HIT, target, 0, 0);
        THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_DIVE);

        self->state = thunder_bros_weak_hop;
    }
}

void thunder_bros_weak_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_DIVE_OFF);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 24, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(luigi->baseZ) + 12, FIXED(4));
        }

        luigi->motionStart = PATH_END / 22;
        self->state = thunder_bros_weak_return;
    }
}

void thunder_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void thunder_bros_high_jump(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(EFFECT_ON_BRO, POS_PX(self), self);
    THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_LEAP);
    luigi->child->sprite->flags.mode = ANIM_HOLD_LAST;

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, battle_map_camera_x(battle_map()) + 160, battle_map_camera_y(battle_map()) + 115,
                     85, -1);
        SET_JUMP_ARC(luigi, 92, FIXED(4.2));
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

    if (mario->sprite->scaleY < FIXED(1))
    {
        mario->sprite->scaleY += FIXED(0.0625);
        if (mario->sprite->scaleY >= FIXED(1))
        {
            mario->sprite->scaleY = FIXED(1);
            HERO_STAND(mario);
        }
    }

    perFrame = luigi->motionStart;
    slowStart = -(perFrame * 9) + PATH_END;
    goOnFrom = PATH_END - perFrame * 6;
    pressStart = goOnFrom;
    pressEnd = perFrame * 10 + PATH_END;
    TIMED_PRESS(luigi, slowStart, 50, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, WORD_GREAT, 46, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, thunder_bros_strike)

    if (step_reached(luigi, pressStart))
    {
        THUNDER_PLAY_LOOP(luigi, LUIGI_THUNDER_HOVER);
    }

    if (luigi->flags.arrived)
    {
        play_sound(SE_CLASH, -1);
        THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_RISE);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi), AIM_Y(luigi), 0, -1);
            path_set_accel(luigi, 0, FIXED(1));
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
    if (luigi->flags.arrived)
    {
        play_sound(SE_THUNDER_BOLT, -1);
        actor_release(luigi->child);
        THUNDER_PLAY_LOOP(luigi, LUIGI_THUNDER_SHOCKED);

        for (i = 0; i < 6; i++)
        {
            struct Actor *targetBody = &gWorld->slots[i]->body;

            if (targetBody->mode.side == SIDE_ENEMY && !targetBody->part->attackFlags.untargetable)
            {
                SET_HIT_STATUS(luigi, 30, FIXED(0.8));
                bro_attack_hit(luigi, targetBody, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_THUNDER |
                                   HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->count++;
                SPAWN_HIT_EFFECT_AT(EFFECT_THUNDER_HITS_ALL, targetBody, 0, 0);
            }
        }

        HERO_START_PATH(luigi, 32);
        self->state = thunder_bros_fizzled_return;
    }
}

void thunder_bros_fizzled_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void thunder_bros_strike(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_LIGHTNING, -1);
    THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_THROW);
    actor_release(luigi->child);
    effect_spawn_at(EFFECT_LIGHTNING_DOWN, POS_PX(luigi), luigi);

    self->state = thunder_bros_strike_wait;
}

void thunder_bros_strike_wait(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_START_PATH(luigi, 14);
        self->state = thunder_bros_strike_all;
    }
}

void thunder_bros_strike_all(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;
    s32 i;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        for (i = 0; i < 6; i++)
        {
            target = &gWorld->slots[i]->body;
            if (target->mode.side == SIDE_ENEMY && !target->part->attackFlags.untargetable)
            {
                SET_HIT_STATUS(luigi, 85, FIXED(0.75));
                bro_attack_hit(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_THUNDER |
                                   HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->count++;
                SPAWN_HIT_EFFECT_AT(0, target, 0, 0);
            }
        }

        THUNDER_PLAY_LOOP(luigi, LUIGI_THUNDER_THROW_ON);
        HERO_START_PATH(luigi, 32);
        self->state = thunder_bros_strike_fall;
    }
}

void thunder_bros_strike_fall(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        HERO_ACT_ONCE(luigi, HERO_JUMP);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 40, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(luigi->baseZ) + 2, FIXED(6));
        }

        self->state = thunder_bros_strike_return;
    }
}

void thunder_bros_strike_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        play_sound(SE_BRO_HURRY, -1);
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

/* ==========================================================================
 * The advanced form
 * ========================================================================== */

void thunder_adv_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->mode.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario) - 30, AIM_Y(mario), 0, -1);
        path_set_speed(mario, FIXED(3));
    }

    HERO_WALK(mario);
    mario->sprite->oam.flipX = 0;
    HERO_END(mario);
    self->state = thunder_adv_luigi_lands;
}

void thunder_adv_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_START_PATH(luigi, 32);
        HERO_PLAY_ONCE(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER);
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

    TIMED_PRESS(luigi, slowStart, 30, pressStart, pressEnd, mario, A_BUTTON, -8, -36, WORD_GOOD, 46, -8,
                mario, luigi, target);
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, thunder_adv_bat)

    if (step_reached(luigi, pressStart) && ACTOR_ACTIVE(mario))
    {
        PLAY_SPRITE_LOOP(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER);
    }

    if (!luigi->flags.arrived)
        return;

    play_sound(SE_SWING, -1);
    HERO_PLAY_ONCE(mario, HAMMER_BREAK, SPRITE_MARIO_HAMMER);
    HERO_START_PATH(luigi, 6);
    self->state = thunder_adv_weak_start;
}

void thunder_adv_weak_start(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_CLASH, -1);
        THUNDER_PLAY_LOOP(luigi, LUIGI_THUNDER_STUMBLE);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 10, AIM_Y(target), 0, -1);
            path_set_speed(luigi, FIXED(3));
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
    if (luigi->flags.arrived)
    {
        play_sound(SE_BUMP, -1);
        actor_release(luigi->child);
        SET_HIT_STATUS(luigi, 0, FIXED(0.9));
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_THUNDER | HIT_PIERCES |
                           HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
        luigi->count++;
        SPAWN_HIT_EFFECT_AT(EFFECT_THUNDER_HIT, target, 0, 0);
        THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_FALL_FLAT);

        self->state = thunder_adv_weak_wait;
    }
}

void thunder_adv_weak_wait(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_START_PATH(luigi, 16);
        self->state = thunder_adv_weak_return;
    }
}

void thunder_adv_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void thunder_adv_bat(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(EFFECT_HIT_BRO, POS_PX(self), self);
    HERO_PLAY_ONCE(mario, HAMMER_STRIKE, SPRITE_MARIO_HAMMER);
    THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_POUNDED_IN);
    luigi->child->sprite->flags.mode = ANIM_HOLD_LAST;
    self->state = thunder_adv_bat_wait;
}

void thunder_adv_bat_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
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
    if (luigi->flags.arrived)
    {
        play_sound(SE_BURROW, -1);
        THUNDER_PLAY_LOOP(luigi, LUIGI_THUNDER_IN_GROUND);
        if (ACTOR_ACTIVE(luigi))
        {
            x = TO_PIXELS(target->baseX);
            x += target->ofsX;
            y = TO_PIXELS(target->baseY);
            y += target->ofsY;

            path_set_end(luigi, x, y, 0, -1);
            path_set_speed(luigi, FIXED(3));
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

    TIMED_PRESS(luigi, slowStart, 25, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, WORD_GREAT, 46, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, pressStart, pressEnd, thunder_adv_blast)

    if (!luigi->flags.arrived)
        return;

    play_sound(SE_THUNDER_BOLT, -1);
    if (target->baseZ == 0 && ACTOR_ACTIVE(target))
        target->state = thunder_adv_enemy_tossed;

    THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_POP_OUT_SHOCKED);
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
    {
        target->state = thunder_adv_enemy_tossed;
    }

    if (luigi->flags.arrived)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 24, AIM_Y(target), 0, -1);
            luigi->arcHeight = 32;
            path_set_jump_speed(luigi, FIXED(6));
        }

        THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_RISE_SHOCKED);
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

    if (luigi->flags.arrived)
    {
        play_sound(SE_LANDING, -1);
        HERO_PLAY_ONCE(luigi, ONLY_ACTION, SPRITE_LUIGI_STUMBLE);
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
    if (luigi->sprite->flags.animDone)
    {
        actor_release(luigi->child);
        play_sound(SE_BRO_HURRY, -1);

        HERO_GO_HOME(mario, FIXED(4));
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_WALK(mario);
            mario->sprite->oam.flipX = (facing = (s16 *)&mario->targetX)[0] >= facing[1];
            mario->sprite->flags.mode = ANIM_LOOP;
        }

        HERO_END(mario);

        HERO_GO_HOME(luigi, FIXED(4));
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_WALK(luigi);
            luigi->sprite->oam.flipX = (facing = (s16 *)&luigi->targetX)[0] >= facing[1];
            luigi->sprite->flags.mode = ANIM_LOOP;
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

    if (self->part->template->reaction & AVOIDS_HAMMER)
    {
        self->state = NULL;
        return;
    }

    self->part->battleFlags.tossed = 1;
    self->part->battleFlags.staysUp = 1;
    SET_HIT_STATUS(luigi, 70, FIXED(0.8));
    bro_attack_hit(luigi, self, 0, 0,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_THUNDER | HIT_PIERCES |
                       HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
    luigi->count++;
    SPAWN_HIT_EFFECT_AT(EFFECT_THUNDER_HIT, self, 0, 0);
    self->work.partner.joined = 0;

    head = self->part;
    if (head->link != NULL)
    {
        struct ActorPart *root;

        self->state = NULL;
        root = head;
        while (!(root->template->status & IS_MAIN_PART))
            root = root->link;

        self = &root->body;
        root->body.motionSpeed = hitObj->motionSpeed;
    }

    self->target = hitObj;

    if (ACTOR_ACTIVE(self))
    {
        part = self->part;
        path_set_end(self, HOME_PX(part), -1);
        SET_JUMP_ARC(self, TO_PIXELS(self->part->homeZ) + 48, FIXED(6));
    }

    self->state = thunder_adv_tossed_land;
}

void thunder_adv_blast(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    play_sound(SE_LIGHTNING, -1);
    actor_release(luigi->child);
    if (ACTOR_ACTIVE(target))
        target->state = thunder_adv_enemy_blasted;

    effect_spawn_at(EFFECT_LIGHTNING_UP, POS_PX(luigi), luigi);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_POP_OUT);

    self->state = thunder_adv_blast_hop;
}

void thunder_adv_blast_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        THUNDER_PLAY_ONCE(luigi, LUIGI_THUNDER_JUMP);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 24, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, 48, FIXED(6));
        }

        self->state = thunder_adv_blast_land;
    }
}

void thunder_adv_blast_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(luigi), luigi);
        HERO_ACT_ONCE(luigi, HERO_LAND);
        luigi->sprite->oam.flipX = 1;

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
    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);

        HERO_GO_HOME(mario, FIXED(4));
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_WALK(mario);
            mario->sprite->oam.flipX = (span = (s16 *)&mario->targetX)[0] >= span[1];
            mario->sprite->flags.mode = ANIM_LOOP;
        }

        HERO_END(mario);

        HERO_GO_HOME(luigi, FIXED(4));
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_WALK(luigi);
            luigi->sprite->oam.flipX = (span = (s16 *)&luigi->targetX)[0] >= span[1];
            luigi->sprite->flags.mode = ANIM_LOOP;
        }

        HERO_END(luigi);
    }
}

void thunder_adv_enemy_blasted(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *hitObj = self;
    struct ActorPart *part;

    if (self->part->template->reaction & AVOIDS_HAMMER)
    {
        SET_HIT_STATUS(luigi, 72, FIXED(0.95));
        bro_attack_hit(luigi, self, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_THUNDER | HIT_PIERCES |
                           HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
        luigi->count++;
        SPAWN_HIT_EFFECT_AT(EFFECT_THUNDER_HIT, self, 0, 0);

        self->state = NULL;
        return;
    }

    self->part->battleFlags.staysUp = 1;
    SET_HIT_STATUS(luigi, 72, FIXED(0.95));
    bro_attack_hit(luigi, self, 0, 0,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_THUNDER | HIT_PIERCES |
                       HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
    luigi->count++;
    SPAWN_HIT_EFFECT_AT(EFFECT_THUNDER_HIT, self, 0, 0);

    if (self->part->link != NULL)
    {
        struct ActorPart *walk;

        self->state = NULL;
        walk = self->part;
        while (!(walk->template->status & IS_MAIN_PART))
            walk = walk->link;

        self = &walk->body;
        walk->body.motionSpeed = hitObj->motionSpeed;
    }

    self->target = hitObj;

    if (ACTOR_ACTIVE(self))
    {
        part = self->part;
        path_set_end(self, HOME_PX(part), -1);
        SET_JUMP_ARC(self, TO_PIXELS(self->part->homeZ) + 64, FIXED(5.5));
    }

    self->state = thunder_adv_blasted_land;
}

void thunder_adv_blasted_land(struct Actor *self)
{
    struct Actor *target = self->target;

    path_step(self);
    if (self->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        self->state = NULL;
        target->part->battleFlags.staysUp = 0;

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
    if (self->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        self->state = NULL;
        target->part->battleFlags.staysUp = 0;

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

    if (luigiPart->body.flags.arrived)
        obj->state = thunder_adv_wait_mario;
}

void thunder_bros_luigi_back(struct Actor *obj)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            PLAY_SPRITE(luigi, HERO_STAND, OWN_SPRITE);
            luigi->sprite->oam.flipX = 0;
            luigi->sprite->flags.mode = ANIM_LOOP;
        }

        obj->state = thunder_bros_wait_mario;
    }
}
