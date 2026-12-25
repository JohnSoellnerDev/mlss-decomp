/* Swing Bros. (gMarioBrosAttacks[1]): Luigi runs to Mario, who grabs him (A) and swings him round while A is
 * held; letting go throws him at the marked enemy, and B on arrival makes it a good hit. In the advanced
 * form Mario jumps after him, and both drop on the target and squash it. */

#include <string.h>

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/hero_inline.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/pair_start.h"
#include "battle/bros/swing_bros.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/menu_sound.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define EFFECT_SWING_TURN 0x2FBA

/* ==========================================================================
 * The normal form
 * ========================================================================== */

u32 swing_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, swing_bros_line_up);
    return 1;
}

void swing_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_SWING;
    gWorld->mode.advance = ((gParty->bros[PARTY_MARIO].hintJump >> 1) & 1) +
                           (((u32)gParty->bros[PARTY_MARIO].advancedJump >> 1) & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, battle_map_camera_x(battle_map()) + 80, battle_map_camera_y(battle_map()) + 110,
                     0, -1);
        path_set_speed(luigi, FIXED(2));
    }

    HERO_WALK_AND_END(luigi);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, battle_map_camera_x(battle_map()) + 40, battle_map_camera_y(battle_map()) + 110,
                     0, -1);
        path_set_speed(mario, FIXED(2));
    }

    HERO_WALK(mario);
    self->state = swing_bros_mario_arrive;
}

void swing_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        HERO_START_PATH(mario, 16);
        self->state = swing_bros_get_ready;
    }
}

void swing_bros_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_LANDING, -1);
        HERO_PLAY_ONCE(mario, MARIO_SWING_REACH, SPRITE_MARIO_SWING);
        HERO_PLAY_ONCE(luigi, LUIGI_SWING_LEAP, SPRITE_LUIGI_SWING);
        self->state = swing_bros_luigi_run;
    }
}

void swing_bros_luigi_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario) + 12, AIM_Y(mario), TO_PIXELS(mario->baseZ), -1);
            path_set_speed(luigi, FIXED(2));
        }

        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = swing_bros_grab;
    }
}

/* Luigi runs up to Mario; without A in time he runs past him. */
void swing_bros_grab(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_step(luigi);
    perFrame = luigi->motionStart;
    slowStart = pressEnd + perFrame * -7;
    pressStart = pressEnd - perFrame * 6;
    pressEnd += perFrame * 4;

    if (luigi->progress < pressEnd)
        luigi->flags.arrived = 0;

    if ((TIMING_RESULT(luigi) & 0xF) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, slowStart, 40, mario, luigi, target);
        if (step_in_window(luigi, pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, -40, BUTTON_HOLD);
            if ((gSys.keys[1].pressed & A_BUTTON) != 0)
            {
                battle_word_show(WORD_OK, mario, 24, -24);
                SET_TIMING_RESULT(luigi, TIMING_HIT);
            }
        }

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_MISSED(luigi, pressEnd, mario, A_BUTTON, 24, -24, mario, luigi, target);
        }
    }

    ON_GOOD_PRESS(luigi, pathEnd, pressEnd, swing_bros_spin_start)

    if (!luigi->flags.arrived)
        return;

    HERO_PLAY_ONCE(mario, MARIO_SWING_MISS, SPRITE_MARIO_SWING);
    HERO_PLAY_LOOP(luigi, LUIGI_SWING_CRASH, SPRITE_LUIGI_SWING);
    self->state = swing_bros_missed_fall;
}

/* Mario did not grab Luigi, who stumbles out of the picture ... */
void swing_bros_missed_fall(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        s32 moved = luigi->posX - PIXELS(16);

        luigi->posX = moved;
        luigi->baseX = moved;

        HERO_PLAY_LOOP(luigi, LUIGI_SWING_SIT_DAZED, SPRITE_LUIGI_SWING);
        if (ACTOR_ACTIVE(luigi))
        {
            s32 spriteOfsY = luigi->sprite->y;

            path_set_end(luigi, battle_map_camera_x(battle_map()) - 24,
                         battle_map_camera_y(battle_map()) + spriteOfsY, 0, -1);
            SET_JUMP_ARC(luigi, 40, FIXED(6));
        }

        self->state = swing_bros_missed_fly;
    }
}

/* ... and hops at the target from the other side, 30 px at a time. */
void swing_bros_missed_aim(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if ((target->posX - luigi->posX) / 16 < -720)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 30, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, 40, FIXED(6));
        }

        luigi->work.vars[0] = 1;
    }
    else
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            SET_JUMP_ARC(luigi, 40, FIXED(6));
        }

        luigi->work.vars[0] = 0;
    }

    self->state = swing_bros_missed_hop;
}

void swing_bros_missed_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    u32 result;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        if (luigi->work.vars[0] != 0)
        {
            effect_spawn_at(EFFECT_BOUNCE, POS_PX(luigi), luigi);
            play_sound(SE_HOP, -1);
            if (ACTOR_ACTIVE(self))
                self->state = swing_bros_missed_aim;
        }
        else
        {
            play_sound(SE_HIT, -1);

            SET_HIT_STATUS(luigi, 0, FIXED(1));
            result = bro_attack_hit(luigi, target, 0, 0,
                                    HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(0) |
                                        HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
            luigi->count++;

            if (result == ATTACK_ON_SPIKES)
            {
                hero_start_return(luigi);
            }
            else
            {
                SPAWN_HIT_EFFECT(EFFECT_WEAK_HIT, target);
                HERO_PLAY_ONCE(luigi, ONLY_ACTION, SPRITE_LUIGI_STUMBLE);
                luigi->sprite->oam.flipX = 1;
                self->state = swing_bros_missed_hit;
            }
        }
    }
}

void swing_bros_missed_recoil(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    luigi->u.dx = (luigi->u.dx * 222) / 256;
    luigi->dh -= FIXED(0.5);
    luigi->posX += luigi->u.dx;

    luigi->posZ += luigi->dh;
    if (luigi->posZ <= -PIXELS(4))
    {
        play_sound(SE_KNOCK, -1);
        luigi->u.dx = 0;
        luigi->dh = 0;
        luigi->posZ = 0;
        HERO_START_PATH(luigi, 8);

        self->state = swing_bros_missed_return;
    }
}

void swing_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        luigi->posZ = 0;
        play_sound(SE_BRO_HURRY, -1);

        HERO_RETURN_HOME(luigi, FIXED(4));

        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

static inline void copy_pose_offsets(struct Actor *src, struct Actor *dst)
{
    dst->posX = src->posX + PIXELS(src->part->setup->ofsX);
    dst->posY = src->posY + PIXELS(src->part->setup->ofsY);
    dst->posZ = src->posZ + PIXELS(src->part->setup->ofsZ) - PIXELS(12);
}

/* Links the enemies that can be thrown at in a ring (work.queue.next, -2 = not in it, -1 = last) for the
 * marker to go round, starting with the chosen target. */
void swing_bros_spin_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *spawned;
    struct Actor *slot;
    u32 lastPlace;
    u32 place;

    effect_spawn_at(EFFECT_SWING_TURN, POS_PX(mario) + 8, mario);

    luigi->posX = mario->baseX;
    luigi->posY = mario->baseY;
    luigi->posZ = mario->baseZ;
    luigi->drawDepth = mario->drawDepth - 1;
    body_speed_reset(mario, luigi, target);
    spawned = actor_spawn_child(mario, 0, NULL);
    spawned->flags.noShadow = 1;
    spawned->flags.ownDepth = 1;

    lastPlace = target->part->slot;
    place = lastPlace;
    mario->work.queue.next = lastPlace;
    mario->work.queue.turns = 0;

    for (;;)
    {
        if (++place == 6)
            place = 0;
        if (place == target->part->slot)
            break;

        slot = &gWorld->slots[place]->body;
        slot->work.queue.next = -2;

        if (slot->mode.side == SIDE_ENEMY && !slot->part->attackFlags.untargetable)
        {
            gWorld->slots[lastPlace]->body.work.queue.next = place;
            lastPlace = place;
            mario->work.queue.turns++;
        }
    }

    gWorld->slots[lastPlace]->body.work.queue.next = -1;
    play_sound(SE_SPIN, -1);
    HERO_PLAY_LOOP(mario, SWING_SPIN, SPRITE_MARIO_SWING);
    HERO_PLAY_LOOP(luigi, SWING_SPIN, SPRITE_LUIGI_SWING);

    luigi->work.queue.next = mario->work.queue.next;
    luigi->work.queue.turns = 1;
    luigi->work.queue.tooSoon = 1;
    luigi->work.queue.frames = FIXED(20);
    mario->target = &gWorld->slots[luigi->work.queue.next]->body;

    copy_pose_offsets(mario->target, mario->child);
    PLAY_SPRITE(mario->child, gWorld->brosFlags.showButtons ? SWING_MARKER_WITH_BUTTON : SWING_MARKER_CIRCLE,
                SPRITE_SWING_MARKER);
    mario->child->sprite->depth = enemy_front_sprite(mario->child)->depth - 2;

    self->state = swing_bros_spin_slow;
}

/* While A is held Mario swings Luigi, and the marker goes from enemy to enemy. For `badFrames` letting go is
 * too soon, then for `goodFrames` it throws Luigi (state `throw`). The code after the macro runs when all
 * turns are over. */
#define SWING_BROS_SPIN(self, mario, luigi, badFrames, goodFrames, throw)                           \
    {                                                                                               \
        if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)                                       \
        {                                                                                           \
            bros_undim_background();                                                                \
            hero_hide_button(mario);                                                                \
                                                                                                    \
            if ((luigi)->work.queue.tooSoon)                                                        \
            {                                                                                       \
                battle_word_show(WORD_MISS, mario, 22, -40);                                        \
                if (ACTOR_ACTIVE(self))                                                             \
                    (self)->state = swing_bros_slip_throw;                                          \
                return;                                                                             \
            }                                                                                       \
                                                                                                    \
            battle_word_show(WORD_GOOD, mario, 22, -40);                                            \
            if (ACTOR_ACTIVE(self))                                                                 \
                (self)->state = throw;                                                              \
            return;                                                                                 \
        }                                                                                           \
                                                                                                    \
        (luigi)->work.queue.frames -= gWorld->brosFlags.slowPress ? FIXED(0.8) : FIXED(1);          \
        if ((luigi)->work.queue.frames > 0)                                                         \
            return;                                                                                 \
        if ((luigi)->work.queue.tooSoon)                                                            \
        {                                                                                           \
            (luigi)->work.queue.tooSoon = 0;                                                        \
            (luigi)->work.queue.frames = goodFrames;                                                \
            PLAY_SPRITE_FROM((mario)->child,                                                        \
                             gWorld->brosFlags.showButtons ? SWING_MARKER_NOW_WITH_BUTTON           \
                                                           : SWING_MARKER_NOW,                      \
                             SPRITE_SWING_MARKER, 0);                                               \
            return;                                                                                 \
        }                                                                                           \
                                                                                                    \
        (luigi)->work.queue.tooSoon = 1;                                                            \
        (luigi)->work.queue.frames = badFrames;                                                     \
        PLAY_SPRITE((mario)->child,                                                                 \
                    gWorld->brosFlags.showButtons ? SWING_MARKER_WITH_BUTTON : SWING_MARKER_CIRCLE, \
                    SPRITE_SWING_MARKER);                                                           \
                                                                                                    \
        (luigi)->work.queue.next = gWorld->slots[(luigi)->work.queue.next]->body.work.queue.next;   \
        if ((luigi)->work.queue.next == -1)                                                         \
        {                                                                                           \
            (luigi)->work.queue.turns--;                                                            \
            (luigi)->work.queue.next = (mario)->work.queue.next;                                    \
        }                                                                                           \
                                                                                                    \
        (mario)->target = &gWorld->slots[(luigi)->work.queue.next]->body;                           \
        copy_pose_offsets((mario)->target, (mario)->child);                                         \
        (mario)->child->sprite->depth = enemy_front_sprite((mario)->child)->depth - 2;              \
                                                                                                    \
        if ((luigi)->work.queue.turns > 0)                                                          \
            return;                                                                                 \
    }

void swing_bros_spin_slow(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    SWING_BROS_SPIN(self, mario, luigi, FIXED(20), FIXED(30), swing_bros_throw_slow);

    play_sound(SE_SPIN, -1);
    HERO_PLAY_LOOP(mario, SWING_SPIN_FAST, SPRITE_MARIO_SWING);
    HERO_PLAY_LOOP(luigi, SWING_SPIN_FAST, SPRITE_LUIGI_SWING);
    luigi->work.queue.turns = 2;
    luigi->work.queue.frames = FIXED(15);

    self->state = swing_bros_spin_medium;
}

void swing_bros_spin_medium(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    u8 depth;

    SWING_BROS_SPIN(self, mario, luigi, FIXED(15), FIXED(20), swing_bros_throw_medium);

    play_sound(SE_SPIN, -1);
    HERO_PLAY_LOOP(mario, SWING_SPIN_FASTEST, SPRITE_MARIO_SWING);
    HERO_PLAY_LOOP(luigi, SWING_SPIN_FASTEST, SPRITE_LUIGI_SWING);
    depth = luigi->drawDepth - 1;
    mario->drawDepth = depth;
    luigi->work.queue.turns = 5;
    luigi->work.queue.frames = FIXED(7);

    self->state = swing_bros_spin_fast;
}

/* Holding on for too long throws Luigi at any of the enemies. */
void swing_bros_spin_fast(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 occupied;
    s32 i;

    SWING_BROS_SPIN(self, mario, luigi, FIXED(7), FIXED(10), swing_bros_throw_fast);

    /* out of laps: pick an occupied slot at random (reservoir sampling) */
    hero_hide_button(mario);
    bros_undim_background();
    actor_release(mario->child);

    occupied = 0;
    for (i = 0; i < 6; i++)
    {
        struct Actor *slot = &gWorld->slots[i]->body;

        if (slot->work.queue.next != -2)
        {
            occupied++;
            if (rand_below(occupied, mt19937_next()) == 0)
                mario->target = slot;
        }
    }

    self->state = swing_bros_slip_throw;
}

/* Mario let go at the wrong moment: Luigi lands on his feet and hops to the target. */
void swing_bros_slip_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        if (mario->child != NULL && mario->child->sprite->anim != SWING_MARKER_CIRCLE)
            PLAY(mario->child, SWING_MARKER_CIRCLE);

        luigi->drawDepth = mario->drawDepth;
        HERO_PLAY_ONCE(mario, SWING_THROW, SPRITE_MARIO_SWING);
        luigi->baseX = luigi->posX = mario->baseX + PIXELS(10);
        luigi->baseY = luigi->posY = mario->baseY;
        luigi->baseZ = luigi->posZ = mario->baseZ + PIXELS(6);
        play_sound(SE_DIVE, -1);

        self->state = swing_bros_slip_aim;
    }
}

void swing_bros_slip_aim(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 stepX;
    s32 stepY;

    HERO_PLAY_ONCE(luigi, LUIGI_SWING_SLIP_DOWN, SPRITE_LUIGI_SWING);

    /* distances in 1/16 px */
    dx = (target->posX - luigi->posX) / 16;
    dy = (target->posY - luigi->posY) / 16;

    dist = SQRT(dx * dx + dy * dy);
    if (dist > 720)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            stepX = DIV(dx * 30, dist);
            stepY = DIV(dy * 30, dist);
            path_set_end(luigi, AIM_X(luigi) + stepX, AIM_Y(luigi) + stepY, 0, -1);
            SET_JUMP_ARC(luigi, 40, FIXED(6));
        }
    }
    else
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target), AIM_Y(target), 0, -1);
            SET_JUMP_ARC(luigi, 40, FIXED(6));
        }

        if (ACTOR_ACTIVE(self))
            self->state = swing_bros_slip_hit;
        return;
    }

    self->state = swing_bros_slip_hop;
}

void swing_bros_slip_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (arc_top_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        PLAY_SPRITE_ONCE(luigi, LUIGI_SWING_SLIP_LEVEL, SPRITE_LUIGI_SWING);
    }

    if (luigi->sprite->anim == LUIGI_SWING_SLIP_LEVEL && luigi->posZ < PIXELS(38) && ACTOR_ACTIVE(luigi))
    {
        PLAY_SPRITE_ONCE(luigi, LUIGI_SWING_SLIP_UP, SPRITE_LUIGI_SWING);
    }

    if (luigi->flags.arrived)
    {
        play_sound(SE_HOP, -1);
        effect_spawn_at(EFFECT_BOUNCE, POS_PX(luigi), luigi);
        HERO_PLAY_ONCE(luigi, LUIGI_SWING_SLIP_LEVEL, SPRITE_LUIGI_SWING);

        if (ACTOR_ACTIVE(self))
            self->state = swing_bros_slip_aim;
    }
}

void swing_bros_slip_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 result;

    path_step(luigi);
    if (arc_top_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        PLAY_SPRITE_ONCE(luigi, LUIGI_SWING_SLIP_LEVEL, SPRITE_LUIGI_SWING);
    }

    if (luigi->sprite->anim == LUIGI_SWING_SLIP_LEVEL && luigi->posZ < PIXELS(38) && ACTOR_ACTIVE(luigi))
    {
        PLAY_SPRITE_ONCE(luigi, LUIGI_SWING_SLIP_UP, SPRITE_LUIGI_SWING);
    }

    if (!luigi->flags.arrived)
        return;

    play_sound(SE_BUMP, -1);
    actor_release(mario->child);
    SET_HIT_STATUS(luigi, 0, FIXED(1));
    result = bro_attack_hit(luigi, target, 0, 0,
                            HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(1) | HIT_AS_JUMP |
                                HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->count++;

    if (result == ATTACK_ON_SPIKES)
    {
        hero_start_return(luigi);
        return;
    }

    SPAWN_HIT_EFFECT(EFFECT_WEAK_HIT, target);
    play_sound(SE_BRO_HURRY, -1);
    HERO_RETURN_HOME(luigi, FIXED(4));
    HERO_RETURN_HOME(mario, FIXED(4));
}

/* Mario lets go of Luigi, who flies at the target */
#define SWING_BROS_THROW(self, speed, next)                                                     \
    {                                                                                           \
        struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;                                 \
        struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;                                 \
        struct Actor *target = (self)->target;                                                  \
                                                                                                \
        if (mario->sprite->flags.animDone)                                                      \
        {                                                                                       \
            play_sound(SE_DIVE, -1);                                                            \
            if (mario->child->sprite->anim != SWING_MARKER_NOW)                                 \
                PLAY(mario->child, SWING_MARKER_NOW);                                           \
                                                                                                \
            luigi->drawDepth = mario->drawDepth;                                                \
            HERO_PLAY_ONCE(mario, SWING_THROW, SPRITE_MARIO_SWING);                             \
            HERO_PLAY_ONCE(luigi, SWING_THROW, SPRITE_LUIGI_SWING);                             \
            luigi->baseX = luigi->posX = mario->baseX + PIXELS(10);                             \
            luigi->baseY = luigi->posY = mario->baseY;                                          \
            luigi->baseZ = luigi->posZ = mario->baseZ + PIXELS(6);                              \
                                                                                                \
            if (ACTOR_ACTIVE(luigi))                                                            \
            {                                                                                   \
                path_set_end(luigi, AIM_X(target) - 24, AIM_Y(target), AIM_Z(target) - 12, -1); \
                path_set_speed(luigi, speed);                                                   \
            }                                                                                   \
                                                                                                \
            SET_TIMING_RESULT(luigi, TIMING_PENDING);                                           \
            (self)->state = next;                                                               \
        }                                                                                       \
    }

/* Luigi in the air: B on time, from `pressLead` frames before the target on, makes him kick it (goodStep) and
 * bounce off it; else he bumps into it (badStep) */
#define SWING_BROS_FLY(self, slowLead, pressLead, badStep, goodStep, badEffect, goodEffect)                 \
    {                                                                                                       \
        struct Actor *mario;                                                                                \
        struct Actor *luigi;                                                                                \
        struct Actor *target;                                                                               \
        s32 end;                                                                                            \
        s32 arrival;                                                                                        \
        s32 rate;                                                                                           \
        s32 slowStart;                                                                                      \
        s32 pressStart;                                                                                     \
        s32 press;                                                                                          \
        s32 result;                                                                                         \
                                                                                                            \
        mario = &gWorld->slots[SLOT_MARIO]->body;                                                           \
        luigi = &gWorld->slots[SLOT_LUIGI]->body;                                                           \
        target = (self)->target;                                                                            \
        end = PATH_END;                                                                                     \
        arrival = PATH_END;                                                                                 \
        path_step(luigi);                                                                                   \
        rate = luigi->motionStart;                                                                          \
        slowStart = end - rate * (slowLead);                                                                \
        pressStart = end - rate * (pressLead);                                                              \
                                                                                                            \
        if (luigi->progress < end)                                                                          \
            luigi->flags.arrived = 0;                                                                       \
                                                                                                            \
        if (TIMING_RESULT(luigi) == TIMING_PENDING)                                                         \
        {                                                                                                   \
            PRESS_SLOW_DOWN(luigi, slowStart, 40, mario, luigi, target);                                    \
            PRESS_WINDOW(luigi, pressStart, end, luigi, B_BUTTON, 24, 0, WORD_GREAT, 46, 0, mario, luigi,   \
                         target);                                                                           \
        }                                                                                                   \
                                                                                                            \
        if (TIMING_RESULT(luigi) == TIMING_PENDING)                                                         \
        {                                                                                                   \
            PRESS_MISSED(luigi, end, luigi, B_BUTTON, 46, 0, mario, luigi, target);                         \
        }                                                                                                   \
                                                                                                            \
        press = TIMING_RESULT(luigi);                                                                       \
        if (GOOD_PRESS_IN(press, luigi, arrival, end))                                                      \
        {                                                                                                   \
            actor_release(mario->child);                                                                    \
            HERO_PLAY_ONCE(luigi, LUIGI_SWING_FLIP_OFF, SPRITE_LUIGI_SWING);                                \
            target->part->battleFlags.staysUp = 1;                                                          \
            SET_HIT_STATUS(luigi, 0, FIXED(1));                                                             \
            bro_attack_hit(luigi, target, 0, 0,                                                             \
                           HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (goodStep) | HIT_AS_JUMP | \
                               HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);                              \
            luigi->count++;                                                                                 \
            SPAWN_HIT_EFFECT(goodEffect, target);                                                           \
                                                                                                            \
            if (ACTOR_ACTIVE(self))                                                                         \
                (self)->state = swing_bros_good_hit;                                                        \
            return;                                                                                         \
        }                                                                                                   \
                                                                                                            \
        if (!luigi->flags.arrived)                                                                          \
            return;                                                                                         \
                                                                                                            \
        play_sound(SE_HIT, -1);                                                                             \
        actor_release(mario->child);                                                                        \
        HERO_PLAY_ONCE(luigi, LUIGI_SWING_KICK_OFF, SPRITE_LUIGI_SWING);                                    \
        SET_HIT_STATUS(luigi, 0, FIXED(1));                                                                 \
        result = bro_attack_hit(luigi, target, 0, 0,                                                        \
                                HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (badStep) |           \
                                    HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);                         \
        luigi->count++;                                                                                     \
                                                                                                            \
        if (result == ATTACK_ON_SPIKES)                                                                     \
        {                                                                                                   \
            hero_start_return(luigi);                                                                       \
            return;                                                                                         \
        }                                                                                                   \
                                                                                                            \
        SPAWN_HIT_EFFECT(badEffect, target);                                                                \
        if (ACTOR_ACTIVE(self))                                                                             \
            (self)->state = swing_bros_weak_hit;                                                            \
    }

void swing_bros_throw_slow(struct Actor *self)
{
    SWING_BROS_THROW(self, FIXED(3.5), swing_bros_fly_slow);
}

void swing_bros_fly_slow(struct Actor *self)
{
    SWING_BROS_FLY(self, 10, 8, HIT_STEP(2), HIT_STEP(3), EFFECT_WEAK_HIT, EFFECT_GOOD_HIT);
}

void swing_bros_throw_medium(struct Actor *self)
{
    SWING_BROS_THROW(self, FIXED(4.5), swing_bros_fly_medium);
}

void swing_bros_fly_medium(struct Actor *self)
{
    SWING_BROS_FLY(self, 10, 8, HIT_STEP(4), HIT_STEP(5), EFFECT_WEAK_HIT_2, EFFECT_GOOD_HIT_2);
}

void swing_bros_throw_fast(struct Actor *self)
{
    SWING_BROS_THROW(self, FIXED(6), swing_bros_fly_fast);
}

void swing_bros_fly_fast(struct Actor *self)
{
    SWING_BROS_FLY(self, 8, 6, HIT_STEP(6), HIT_STEP(7), EFFECT_WEAK_HIT_3, EFFECT_GOOD_HIT_3);
}

void swing_bros_weak_bounce(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 60, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(luigi->baseZ) + 16, FIXED(6));
        }

        HERO_ACT_ONCE(luigi, HERO_JUMP);
        self->state = swing_bros_weak_land;
    }
}

void swing_bros_weak_land(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    if (arc_top_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    if (luigi->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_ACT_ONCE(luigi, HERO_LAND);
        effect_spawn_at(EFFECT_LANDING, POS_PX(luigi), luigi);
        self->state = swing_bros_weak_return;
    }
}

void swing_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);

        HERO_RETURN_HOME(luigi, FIXED(4));

        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

/* ==========================================================================
 * The advanced form
 * ========================================================================== */

void swing_adv_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario) + 32, AIM_Y(mario), 0, -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(luigi->baseZ) + 32, FIXED(3.6));
        }

        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(luigi), AIM_Y(luigi), TO_PIXELS(luigi->baseZ) + 24, -1);
            SET_JUMP_ARC(mario, 32, FIXED(6));
        }

        HERO_PLAY_ONCE(luigi, LUIGI_SWING_FLY, SPRITE_LUIGI_SWING);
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
    s32 pressEnd;
    s32 pressStart;
    s32 perFrame;
    s32 slowStart;
    s32 pathEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    pathEnd = PATH_END;
    pressEnd = PATH_END;
    path_step(luigi);

    if (gWorld->mode.advance != ADVANCE_NONE)
    {
        pressEnd = DIV(luigi->arcBend << 14, luigi->dhStep);
        perFrame = luigi->motionStart;
        slowStart = pressEnd - perFrame * 4;
        pressStart = pressEnd - perFrame * 2;
        pathEnd = pressStart;
        pressEnd += perFrame * 6;

        if (luigi->progress < pressEnd)
            luigi->flags.arrived = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_SLOW_DOWN(luigi, slowStart, 30, mario, luigi, target);

            PRESS_WINDOW_SHOWN(luigi, pressStart, pressEnd, mario, PRESS_KEY_A_OR_BOTH, A_BUTTON, 8, -40,
                               WORD_ADVANCE, 8, -40, mario, luigi, target);

            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                PRESS_MISSED(luigi, pressEnd, mario, PRESS_KEY_A_OR_BOTH, 8, -40, mario, luigi, target);
            }
        }

        ON_GOOD_PRESS(luigi, pathEnd, pressEnd, swing_adv_grab_start)
    }

    if (step_reached(luigi, pressStart))
    {
        HERO_PLAY_LOOP(luigi, LUIGI_SWING_REACH_DOWN, SPRITE_LUIGI_SWING);
        HERO_PLAY_LOOP(mario, MARIO_SWING_REACH_UP, SPRITE_MARIO_SWING);
    }

    if (step_reached(luigi, pressEnd))
    {
        HERO_PLAY_ONCE(luigi, LUIGI_SWING_FLY, SPRITE_LUIGI_SWING);
        HERO_STAND(mario);
    }

    if (luigi->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        target->part->battleFlags.staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);

        play_sound(SE_BRO_HURRY, -1);

        HERO_RETURN_HOME(luigi, FIXED(4));

        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void swing_adv_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(mario);
    path_step(luigi);
    if (mario->posX >= luigi->posX)
    {
        play_sound(SE_TAKE_HOLD, -1);
        HERO_PLAY_LOOP(mario, MARIO_SWING_AIR_SPIN_FAST, SPRITE_MARIO_SWING);
        HERO_PLAY_LOOP(luigi, LUIGI_SWING_AIR_SPIN_FAST, SPRITE_LUIGI_SWING);

        mario->targetX = target->posX + PIXELS(target->ofsX);
        mario->targetY = target->posY + PIXELS(target->ofsY);
        mario->targetZ = target->posZ + PIXELS(target->ofsZ) + PIXELS(48);
        mario->swingTurnDue = true;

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

    easedX = A_TENTH_NEARER(mario->posX, mario->targetX);
    easedY = A_TENTH_NEARER(mario->posY, mario->targetY);

    mario->posX += (easedX - mario->baseX + mario->u.dx) / 2;
    mario->posY += (easedY - mario->baseY + mario->dy) / 2;
    mario->posZ += ONE_PIXEL;
    PUT_AT_ACTOR(luigi, mario);
    mario->u.dx = mario->posX - mario->baseX;
    mario->dy = mario->posY - mario->baseY;

    dist = SQRT(mario->u.dx * mario->u.dx + mario->dy * mario->dy);
    if (dist < 0x10 && mario->swingTurnDue)
    {
        mario->swingTurnDue = false;
        effect_spawn_at(EFFECT_SWING_TURN, POS_PX(mario) - 14, mario);
    }

    if (dist < 9)
    {
        play_sound(SE_HEAVE, -1);
        HERO_PLAY_LOOP(mario, MARIO_SWING_AIR_SPIN, SPRITE_MARIO_SWING);
        HERO_PLAY_LOOP(luigi, LUIGI_SWING_AIR_SPIN, SPRITE_LUIGI_SWING);
        mario->dh = mario->posZ - mario->baseZ;
        mario->targetZ = target->posZ + PIXELS(target->ofsZ);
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
        battle_word_show(WORD_MISS, luigi, 22, 0);
        mario->work.mash.landed = 0;
    }

    mario->dh = (mario->dh * FIXED(0.85) - (s32)(0.3 * 0x10000)) / 256;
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
    s32 pressEnd;
    s32 pressStart;
    s32 pathEnd;
    s32 vel;
    s32 newVel;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pressStart = 0;
    pathEnd = PATH_END;
    path_advance_flagged(luigi);
    vel = mario->dh;

    if (target->sprite->scaleY < FIXED(0.625))
        newVel = vel / 2;
    else
        newVel = vel * 243 / 256;

    mario->dh = newVel;
    mario->posZ += mario->dh;
    luigi->posZ = mario->posZ;
    target->sprite->scaleY = DIV(luigi->posZ - target->posZ, target->ofsZ);

    if (mario->work.mash.landed != 0)
    {
        if (luigi->progress < pressEnd)
            luigi->flags.arrived = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_SLOW_DOWN(luigi, 0, 60, mario, luigi, target);

            if (step_in_window(luigi, pressStart, pathEnd))
            {
                hero_show_button(luigi, A_BUTTON | B_BUTTON, 0, -16, BUTTON_MASH);
                if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
                    SET_TIMING_RESULT(luigi, TIMING_HIT);
            }

            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                if (step_reached(luigi, pressEnd))
                {
                    gWorld->mode.pressDone |= A_BUTTON | B_BUTTON;
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    bros_undim_background();
                    hero_hide_button(luigi);
                }
                else if (luigi->progress <= pressEnd && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
                {
                    gWorld->mode.pressDone |= A_BUTTON | B_BUTTON;
                    if ((gWorld->mode.pressDone & ~(A_BUTTON | B_BUTTON)) == 0)
                    {
                        SET_TIMING_RESULT(luigi, TIMING_MISSED);
                        body_speed_reset(mario, luigi, target);
                        bros_undim_background();
                        hero_hide_button(luigi);
                    }
                }
            }
        }

        ON_GOOD_PRESS(luigi, pathEnd, pressEnd, swing_adv_shake_start)
    }

    if (TIMING_RESULT(luigi) == TIMING_HIT && (gSys.keys[1].pressed & mario->work.mash.button) != 0)
    {
        mario->work.mash.presses++;
        mario->work.mash.button ^= A_BUTTON | B_BUTTON;
    }

    if (luigi->flags.arrived)
        self->state = swing_adv_weak_hit;
}

/* The enemy is hit; both heroes jump off it, Luigi to the right and Mario mirroring him to the left */
#define SWING_ADV_HIT(self, mario, luigi, target, effect, next)                                          \
    {                                                                                                    \
        (target)->part->battleFlags.staysUp = 0;                                                         \
        SET_HIT_STATUS(luigi, 0, FIXED(1));                                                              \
        bro_attack_hit(luigi, target, 0, 0,                                                              \
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(8) | HIT_PIERCES | \
                           HIT_REACHES | HIT_POPUP_ON_BODY);                                             \
        (luigi)->count++;                                                                                \
        SPAWN_HIT_EFFECT(effect, target);                                                                \
        HERO_ACT_ONCE(mario, HERO_JUMP);                                                                 \
        HERO_ACT_ONCE(luigi, HERO_JUMP);                                                                 \
        (luigi)->sprite->oam.flipX = 1;                                                                  \
                                                                                                         \
        if (ACTOR_ACTIVE(luigi))                                                                         \
        {                                                                                                \
            path_set_end(luigi, AIM_X(luigi) + 40, AIM_Y(luigi), 0, -1);                                 \
            SET_JUMP_ARC(luigi, TO_PIXELS((luigi)->baseZ) + 40, FIXED(6));                               \
        }                                                                                                \
                                                                                                         \
        (mario)->targetX = (mario)->posX;                                                                \
        (self)->state = next;                                                                            \
    }

void swing_adv_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_HIT, -1);
        SWING_ADV_HIT(self, mario, luigi, target, EFFECT_WEAK_HIT_3, swing_adv_weak_bounce);
    }
}

/* The jump off the enemy, which goes back to its height */
#define SWING_ADV_BOUNCE(self, next)                               \
    {                                                              \
        struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;    \
        struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;    \
        struct Actor *target = (self)->target;                     \
                                                                   \
        path_step(luigi);                                          \
                                                                   \
        if (target->sprite->scaleY < FIXED(1))                     \
        {                                                          \
            target->sprite->scaleY += 8;                           \
            if (target->sprite->scaleY > FIXED(1))                 \
                target->sprite->scaleY = FIXED(1);                 \
        }                                                          \
                                                                   \
        mario->posX = mario->targetX * 2 - luigi->posX;            \
        mario->posY = luigi->posY;                                 \
        mario->posZ = luigi->posZ;                                 \
                                                                   \
        if (arc_top_reached(luigi))                                \
        {                                                          \
            HERO_ACT_ONCE(mario, HERO_FALL);                       \
            HERO_ACT_ONCE(luigi, HERO_FALL);                       \
        }                                                          \
                                                                   \
        if (luigi->flags.arrived)                                  \
        {                                                          \
            play_sound(SE_FALL_FLAT, -1);                          \
            target->sprite->scaleY = FIXED(1);                     \
            effect_spawn_at(EFFECT_LANDING, POS_PX(luigi), luigi); \
            effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario); \
            HERO_ACT_ONCE(mario, HERO_LAND);                       \
            HERO_ACT_ONCE(luigi, HERO_LAND);                       \
            (self)->state = next;                                  \
        }                                                          \
    }

void swing_adv_weak_bounce(struct Actor *self)
{
    SWING_ADV_BOUNCE(self, swing_adv_weak_return);
}

void swing_adv_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_RETURN_HOME(luigi, FIXED(4));
        HERO_RETURN_HOME(mario, FIXED(4));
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

    if (mario->sprite->flags.animDone)
    {
        HERO_START_PATH(mario, 80);
        self->state = swing_adv_shake;
    }
}

extern const u8 gSwingAdvPresses[];

/* Enough presses of A and B in turn make the target drop one of its two items, once per battle. The more
 * likely it drops them at all, the fewer presses it takes. */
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
        if (target->part->turns.dropState == 0u &&
            DIV(phase[gWorld->turnFlags.brosLevel] * 8, weightTotal + 4) < mario->work.mash.presses)
        {
            mario->work.mash.button = 0;
            body_speed_reset(mario, luigi, target);
            hero_hide_button(luigi);
            bros_undim_background();
            battle_word_show(WORD_GREAT, mario, 40, -24);

            if (drops->dropWeight0 <= (u32)rand_below(weightTotal, mt19937_next()))
                itemId = drops->dropItem1;
            else
                itemId = drops->dropItem0;

            battle_change_goods(itemId, 1);
            target->part->turns.dropState = 1;
            fxId = 0;

            itemKind = GOODS_KIND(itemId);
            if (itemKind == GOODS_ITEM)
            {
                fxId = gItemTable[GOODS_NUMBER(itemId)].icon + SPRITE_ITEM;
                info_line_show(*gItemTable[GOODS_NUMBER(itemId)].names[gSys.lang]);
                play_sound(SE_ITEM_USED, -1);
            }
            else if (itemKind == GOODS_BADGE)
            {
                fxId = SPRITE_STOLEN_BADGE;
                info_line_show(*gBadgeTable[GOODS_NUMBER(itemId)].names[gSys.lang]);
                play_sound(SE_ITEM_USED, -1);
            }
            else if (itemKind == GOODS_PANTS)
            {
                fxId = SPRITE_STOLEN_PANTS;
                info_line_show(*gPantsTable[GOODS_NUMBER(itemId)].names[gSys.lang]);
                play_sound(SE_ITEM_USED, -1);
            }

            if (fxId != 0)
            {
                fxObj = actor_spawn_child(mario, fxId, NULL);
                fxObj->posX = target->posX + PIXELS(target->ofsX);
                fxObj->posY = target->posY + PIXELS(target->ofsY);
                fxObj->posZ = target->posZ + PIXELS(target->ofsZ);
                fxObj->showFlags.shadow = 1;

                if (ACTOR_ACTIVE(fxObj))
                    fxObj->state = swing_item_jump;
            }
        }
    }

    if (mario->flags.arrived)
    {
        play_sound(SE_BUMP, -1);
        body_speed_reset(mario, luigi, target);
        hero_hide_button(luigi);
        bros_undim_background();
        SWING_ADV_HIT(self, mario, luigi, target, EFFECT_GOOD_HIT_3, swing_adv_good_bounce);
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

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_RETURN_HOME(luigi, FIXED(4));
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

/* ==========================================================================
 * Items, and short steps of both forms
 * ========================================================================== */

void swing_item_jump(struct Actor *self)
{
    if (ACTOR_ACTIVE(self))
    {
        path_set_end(self, AIM_X(self) - 30, AIM_Y(self), 0, -1);
        SET_JUMP_ARC(self, TO_PIXELS(self->baseZ) + 40, FIXED(6));
    }

    self->state = swing_item_fly;
}

void swing_item_fly(struct Actor *self)
{
    path_step(self);
    if (self->flags.arrived)
    {
        sprite_hide(self->sprite);
        self->state = swing_item_end;
    }
}

void swing_adv_grab_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->mode.advance = ADVANCE_RUNNING;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    HERO_PLAY_ONCE(mario, MARIO_SWING_STRETCH, SPRITE_MARIO_SWING);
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

    luigi->u.dx = FIXED(4);
    luigi->dh = PIXELS(4);
    self->state = swing_bros_missed_recoil;
}

/* Off the screen on the left Luigi comes back in from the right. */
void swing_bros_missed_fly(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        effect_spawn_at(EFFECT_BOUNCE, POS_PX(luigi), luigi);
        play_sound(SE_HOP, -1);
        luigi->posX += PIXELS(288);
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;

        self->state = swing_bros_missed_aim;
    }
}

void swing_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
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
        info_line_release();
        actor_release(self);
    }
}

void swing_adv_whirl(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(&gWorld->slots[SLOT_LUIGI]->body);

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_PLAY_ONCE(mario, MARIO_SWING_TRAIL, SPRITE_MARIO_SWING);
        self->state = swing_adv_catch;
    }
}
