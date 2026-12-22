/* Swing Bros. (gMarioBrosAttacks[1]): Luigi runs to Mario, who grabs him (A) and swings him round while A is
 * held; letting go throws him at the marked enemy, and B on arrival makes it a good hit. Starts in
 * bros_walk_partner.c, ends in pair_to_partner.c. */

#include "global.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/battle_sound.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_regroup.h"
#include "hero/pair_to_partner.h"
#include "system/agb_main.h"
#include "hero/world_mode.h"
#include "hero/hero_inline.h"
#include "hero/body_steps.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "hero/body_speed.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "actor/actor_inline.h"

void swing_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        HERO_START_PATH(mario, 0x10);
        self->state = swing_bros_get_ready;
    }
}

void swing_bros_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x65, -1);
        HERO_PLAY_ONCE(mario, 0, SPRITE_MARIO_SWING);
        HERO_PLAY_ONCE(luigi, 0, SPRITE_LUIGI_SWING);
        self->state = swing_bros_luigi_run;
    }
}

void swing_bros_luigi_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario) + 0xC, AIM_Y(mario), mario->baseZ / 0x100, -1);
            path_set_speed(luigi, 0x200);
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
    {
        luigi->flags.bits.absTarget = 0;
    }

    if ((TIMING_RESULT(luigi) & 0xF) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, slowStart, 40, mario, luigi, target);
        if (step_in_window(luigi, pressStart, pressEnd))
        {
            hero_show_button(mario, 1, 0, -0x28, 2);
            if ((gSys.keys[1].pressed & A_BUTTON) != 0)
            {
                battle_word_show(3, mario, 0x18, -0x18);
                SET_TIMING_RESULT(luigi, TIMING_HIT);
            }
        }

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_MISSED(luigi, pressEnd, mario, A_BUTTON, 0x18, -0x18, mario, luigi, target);
        }
    }
    ON_GOOD_PRESS(luigi, pathEnd, pressEnd, swing_bros_spin_start)

    if (!luigi->flags.motion.done)
        return;

    HERO_PLAY_ONCE(mario, 6, SPRITE_MARIO_SWING);
    HERO_PLAY_LOOP(luigi, 7, SPRITE_LUIGI_SWING);
    self->state = swing_bros_missed_fall;
}

/* Mario did not grab Luigi, who stumbles out of the picture ... */
void swing_bros_missed_fall(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        s32 moved = luigi->posX - 0x1000;
        luigi->posX = moved;
        luigi->baseX = moved;
        HERO_PLAY_LOOP(luigi, 8, SPRITE_LUIGI_SWING);
        if (ACTOR_ACTIVE(luigi))
        {
            s32 spriteOfsY = luigi->sprite->y;
            path_set_end(luigi, battle_map_camera_x(battle_map()) - 0x18,
                         battle_map_camera_y(battle_map()) + spriteOfsY, 0, -1);
            SET_JUMP_ARC(luigi, 0x28, 0x600);
        }
        self->state = swing_bros_missed_fly;
    }
}

/* ... and hops at the target from the other side, 30 px at a time. */
void swing_bros_missed_aim(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if ((target->posX - luigi->posX) / 0x10 < -0x2D0)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 0x1E, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, 0x28, 0x600);
        }
        luigi->work.vars[0] = 1;
    }
    else
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            SET_JUMP_ARC(luigi, 0x28, 0x600);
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
    if (luigi->flags.motion.done)
    {
        if (luigi->work.vars[0] != 0)
        {
            effect_spawn_at(0x2FF9, POS_PX(luigi), luigi);
            play_sound(0x30, -1);
            if (ACTOR_ACTIVE(self))
            {
                self->state = swing_bros_missed_aim;
            }
        }
        else
        {
            play_sound(SE_HIT, -1);
            SET_HIT_STATUS(luigi, 0, 0x100);
            result = bro_attack_hit(luigi, target, 0, 0,
                                    HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(0) |
                                        HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
            luigi->count++;
            if (result == 1)
            {
                hero_start_return(luigi);
            }
            else
            {
                SPAWN_HIT_EFFECT(0x6E3, target);
                HERO_PLAY_ONCE(luigi, 0, SPRITE_LUIGI_STUMBLE);
                luigi->sprite->oam.bits.flipX = 1;
                self->state = swing_bros_missed_hit;
            }
        }
    }
}

void swing_bros_missed_recoil(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    luigi->u.dx = (luigi->u.dx * 0xDE) / 0x100;
    luigi->dh -= 0x80;
    luigi->posX += luigi->u.dx;
    luigi->posZ += luigi->dh;
    if (luigi->posZ <= -0x400)
    {
        play_sound(0x47, -1);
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
    if (luigi->flags.motion.done)
    {
        luigi->posZ = 0;
        play_sound(SE_BRO_HURRY, -1);

        HERO_RETURN_HOME(luigi, 0x400);

        HERO_RETURN_HOME(mario, 0x400);
    }
}

static inline void copy_pose_offsets(struct Actor *src, struct Actor *dst)
{
    dst->posX = src->posX + src->part->setup->ofsX * 0x100;
    dst->posY = src->posY + src->part->setup->ofsY * 0x100;
    dst->posZ = src->posZ + src->part->setup->ofsZ * 0x100 - 0xC00;
}

/* Links the enemies that can be thrown at in a ring (work.queue.next, -2 = not in it, -1 = last) for the marker
 * to go round, starting with the chosen target. */
void swing_bros_spin_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *spawned;
    struct Actor *slot;
    u32 lastPlace;
    u32 place;

    effect_spawn_at(0x2FBA, POS_PX(mario) + 8, mario);
    luigi->posX = mario->baseX;
    luigi->posY = mario->baseY;
    luigi->posZ = mario->baseZ;
    luigi->drawDepth = mario->drawDepth - 1;
    body_speed_reset(mario, luigi, target);
    spawned = actor_spawn_child(mario, 0, NULL);
    spawned->flags.bits.noShadow = 1;
    spawned->flags.bits.ownDepth = 1;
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
        if (slot->mode.bits.side == SIDE_ENEMY && !slot->part->attackFlags.bits.untargetable)
        {
            gWorld->slots[lastPlace]->body.work.queue.next = place;
            lastPlace = place;
            mario->work.queue.turns++;
        }
    }
    gWorld->slots[lastPlace]->body.work.queue.next = -1;
    play_sound(0x116, -1);
    HERO_PLAY_LOOP(mario, 2, SPRITE_MARIO_SWING);
    HERO_PLAY_LOOP(luigi, 2, SPRITE_LUIGI_SWING);
    luigi->work.queue.next = mario->work.queue.next;
    luigi->work.queue.turns = 1;
    luigi->work.queue.tooSoon = 1;
    luigi->work.queue.frames = 0x1400;
    mario->target = &gWorld->slots[luigi->work.queue.next]->body;
    copy_pose_offsets(mario->target, mario->child);
    sprite_set_action(mario->child, gWorld->brosFlags.bits.showButtons ? 0 : 2, SPRITE_SWING_MARKER, 0);
    mario->child->sprite->depth = enemy_front_sprite(mario->child)->depth - 2;
    self->state = swing_bros_spin_slow;
}

/* While A is held Mario swings Luigi, and the marker goes from enemy to enemy. For `badFrames` letting go is too
 * soon, then for `goodFrames` it throws Luigi (state `throw`). The code after the macro runs when all turns are
 * over. */
#define SWING_BROS_SPIN(self, mario, luigi, badFrames, goodFrames, throw)                                  \
    {                                                                                                      \
        if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)                                              \
        {                                                                                                  \
            bros_undim_background();                                                                       \
            hero_hide_button(mario);                                                                       \
            if ((luigi)->work.queue.tooSoon)                                                               \
            {                                                                                              \
                battle_word_show(6, mario, 0x16, -0x28);                                                   \
                if (ACTOR_ACTIVE(self))                                                                    \
                    (self)->state = swing_bros_slip_throw;                                                 \
                return;                                                                                    \
            }                                                                                              \
            battle_word_show(1, mario, 0x16, -0x28);                                                       \
            if (ACTOR_ACTIVE(self))                                                                        \
                (self)->state = throw;                                                                     \
            return;                                                                                        \
        }                                                                                                  \
        (luigi)->work.queue.frames -= gWorld->brosFlags.bits.slowPress ? 0xCC : 0x100;                     \
        if ((luigi)->work.queue.frames > 0)                                                                \
            return;                                                                                        \
        if ((luigi)->work.queue.tooSoon)                                                                   \
        {                                                                                                  \
            (luigi)->work.queue.tooSoon = 0;                                                               \
            (luigi)->work.queue.frames = goodFrames;                                                       \
            sprite_set_action((mario)->child, gWorld->brosFlags.bits.showButtons ? 1 : 3,                  \
                              SPRITE_SWING_MARKER, 0);                                                     \
            return;                                                                                        \
        }                                                                                                  \
        (luigi)->work.queue.tooSoon = 1;                                                                   \
        (luigi)->work.queue.frames = badFrames;                                                            \
        sprite_set_action((mario)->child, gWorld->brosFlags.bits.showButtons ? 0 : 2, SPRITE_SWING_MARKER, \
                          0);                                                                              \
        (luigi)->work.queue.next = gWorld->slots[(luigi)->work.queue.next]->body.work.queue.next;          \
        if ((luigi)->work.queue.next == -1)                                                                \
        {                                                                                                  \
            (luigi)->work.queue.turns--;                                                                   \
            (luigi)->work.queue.next = (mario)->work.queue.next;                                           \
        }                                                                                                  \
        (mario)->target = &gWorld->slots[(luigi)->work.queue.next]->body;                                  \
        copy_pose_offsets((mario)->target, (mario)->child);                                                \
        (mario)->child->sprite->depth = enemy_front_sprite((mario)->child)->depth - 2;                     \
        if ((luigi)->work.queue.turns > 0)                                                                 \
            return;                                                                                        \
    }

void swing_bros_spin_slow(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    SWING_BROS_SPIN(self, mario, luigi, 0x1400, 0x1E00, swing_bros_throw_slow);

    play_sound(0x116, -1);
    HERO_PLAY_LOOP(mario, 3, SPRITE_MARIO_SWING);
    HERO_PLAY_LOOP(luigi, 3, SPRITE_LUIGI_SWING);
    luigi->work.queue.turns = 2;
    luigi->work.queue.frames = 0xF00;
    self->state = swing_bros_spin_medium;
}

void swing_bros_spin_medium(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s8 poseKind;

    SWING_BROS_SPIN(self, mario, luigi, 0xF00, 0x1400, swing_bros_throw_medium);

    play_sound(0x116, -1);
    HERO_PLAY_LOOP(mario, 4, SPRITE_MARIO_SWING);
    poseKind = luigi->mode.byte & MODE_SIDE;
    if (poseKind == 2 || poseKind == 4)
    {
        ACTOR_PLAY_LOOP(luigi, 4, SPRITE_LUIGI_SWING);
    }
    mario->drawDepth = luigi->drawDepth - 1;
    luigi->work.queue.turns = 5;
    luigi->work.queue.frames = 0x700;
    self->state = swing_bros_spin_fast;
}

/* Holding on for too long throws Luigi at any of the enemies. */
void swing_bros_spin_fast(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 occupied;
    s32 i;

    SWING_BROS_SPIN(self, mario, luigi, 0x700, 0xA00, swing_bros_throw_fast);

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

    if (mario->sprite->flags.bits.animDone)
    {
        if (mario->child != NULL && mario->child->sprite->anim != 2)
            sprite_set_action(mario->child, 2, 0, 0);
        luigi->drawDepth = mario->drawDepth;
        HERO_PLAY_ONCE(mario, 5, SPRITE_MARIO_SWING);
        luigi->baseX = luigi->posX = mario->baseX + 0xA00;
        luigi->baseY = luigi->posY = mario->baseY;
        luigi->baseZ = luigi->posZ = mario->baseZ + 0x600;
        play_sound(0xA7, -1);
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

    HERO_PLAY_ONCE(luigi, 0xC, SPRITE_LUIGI_SWING);
    /* distances in 1/16 px */
    dx = (target->posX - luigi->posX) / 0x10;
    dy = (target->posY - luigi->posY) / 0x10;
    dist = SQRT(dx * dx + dy * dy);
    if (dist > 0x2D0)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            stepX = DIV(dx * 30, dist);
            stepY = DIV(dy * 30, dist);
            path_set_end(luigi, AIM_X(luigi) + stepX, AIM_Y(luigi) + stepY, 0, -1);
            SET_JUMP_ARC(luigi, 0x28, 0x600);
        }
    }
    else
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target), AIM_Y(target), 0, -1);
            SET_JUMP_ARC(luigi, 0x28, 0x600);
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
    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        ACTOR_PLAY_ONCE(luigi, 0xB, SPRITE_LUIGI_SWING);
    }
    if (luigi->sprite->anim == 0xB && luigi->posZ <= 0x25FF && ACTOR_ACTIVE(luigi))
    {
        ACTOR_PLAY_ONCE(luigi, 0xA, SPRITE_LUIGI_SWING);
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x30, -1);
        effect_spawn_at(0x2FF9, POS_PX(luigi), luigi);
        HERO_PLAY_ONCE(luigi, 0xB, SPRITE_LUIGI_SWING);
        if (ACTOR_ACTIVE(self))
            self->state = swing_bros_slip_aim;
    }
}

void swing_bros_slip_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 linked;

    path_step(luigi);
    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        ACTOR_PLAY_ONCE(luigi, 0xB, SPRITE_LUIGI_SWING);
    }
    if (luigi->sprite->anim == 0xB && luigi->posZ <= 0x25FF && ACTOR_ACTIVE(luigi))
    {
        ACTOR_PLAY_ONCE(luigi, 0xA, SPRITE_LUIGI_SWING);
    }
    if (!luigi->flags.motion.done)
        return;
    play_sound(SE_BRO_BUMP, -1);
    actor_release(mario->child);
    SET_HIT_STATUS(luigi, 0, 0x100);
    linked = bro_attack_hit(luigi, target, 0, 0,
                            HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(1) | HIT_AS_JUMP |
                                HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->count++;
    if (linked == 1)
    {
        hero_start_return(luigi);
        return;
    }
    SPAWN_HIT_EFFECT(0x6E3, target);
    play_sound(SE_BRO_HURRY, -1);
    HERO_RETURN_HOME(luigi, 0x400);
    HERO_RETURN_HOME(mario, 0x400);
}

/* Mario lets go of Luigi, who flies at the target */
#define SWING_BROS_THROW(self, speed, next)                                                        \
    {                                                                                              \
        struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;                                    \
        struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;                                    \
        struct Actor *target = (self)->target;                                                     \
                                                                                                   \
        if (mario->sprite->flags.bits.animDone)                                                    \
        {                                                                                          \
            play_sound(0xA7, -1);                                                                  \
            if (mario->child->sprite->anim != 3)                                                   \
                sprite_set_action(mario->child, 3, 0, 0);                                          \
            luigi->drawDepth = mario->drawDepth;                                                   \
            HERO_PLAY_ONCE(mario, 5, SPRITE_MARIO_SWING);                                          \
            HERO_PLAY_ONCE(luigi, 5, SPRITE_LUIGI_SWING);                                          \
            luigi->baseX = luigi->posX = mario->baseX + 0xA00;                                     \
            luigi->baseY = luigi->posY = mario->baseY;                                             \
            luigi->baseZ = luigi->posZ = mario->baseZ + 0x600;                                     \
            if (ACTOR_ACTIVE(luigi))                                                               \
            {                                                                                      \
                path_set_end(luigi, AIM_X(target) - 0x18, AIM_Y(target), AIM_Z(target) - 0xC, -1); \
                path_set_speed(luigi, speed);                                                      \
            }                                                                                      \
            SET_TIMING_RESULT(luigi, TIMING_PENDING);                                              \
            (self)->state = next;                                                                  \
        }                                                                                          \
    }

/* Luigi in the air: B on time, from `pressLead` frames before the target on, makes him kick it (goodStep) and bounce
 * off it; else he bumps into it (badStep) */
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
        s32 hurt;                                                                                           \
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
        if (luigi->progress < end)                                                                          \
            luigi->flags.bits.absTarget = 0;                                                                \
        if (TIMING_RESULT(luigi) == TIMING_PENDING)                                                         \
        {                                                                                                   \
            PRESS_SLOW_DOWN(luigi, slowStart, 40, mario, luigi, target);                                    \
            PRESS_WINDOW(luigi, pressStart, end, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi,        \
                         target);                                                                           \
        }                                                                                                   \
        if (TIMING_RESULT(luigi) == TIMING_PENDING)                                                         \
        {                                                                                                   \
            PRESS_MISSED(luigi, end, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);                       \
        }                                                                                                   \
        press = TIMING_RESULT(luigi);                                                                       \
        if (GOOD_PRESS_IN(press, luigi, arrival, end))                                                      \
        {                                                                                                   \
            actor_release(mario->child);                                                                    \
            HERO_PLAY_ONCE(luigi, 0xD, SPRITE_LUIGI_SWING);                                                 \
            target->part->battleFlags.bits.staysUp = 1;                                                     \
            SET_HIT_STATUS(luigi, 0, 0x100);                                                                \
            bro_attack_hit(luigi, target, 0, 0,                                                             \
                           HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (goodStep) | HIT_AS_JUMP | \
                               HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);                              \
            luigi->count++;                                                                                 \
            SPAWN_HIT_EFFECT(goodEffect, target);                                                           \
            if (ACTOR_ACTIVE(self))                                                                         \
                (self)->state = swing_bros_good_hit;                                                        \
            return;                                                                                         \
        }                                                                                                   \
        if (!luigi->flags.motion.done)                                                                      \
            return;                                                                                         \
        play_sound(SE_HIT, -1);                                                                             \
        actor_release(mario->child);                                                                        \
        HERO_PLAY_ONCE(luigi, 6, SPRITE_LUIGI_SWING);                                                       \
        SET_HIT_STATUS(luigi, 0, 0x100);                                                                    \
        hurt = bro_attack_hit(luigi, target, 0, 0,                                                          \
                              HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (badStep) |             \
                                  HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);                           \
        luigi->count++;                                                                                     \
        if (hurt == 1)                                                                                      \
        {                                                                                                   \
            hero_start_return(luigi);                                                                       \
            return;                                                                                         \
        }                                                                                                   \
        SPAWN_HIT_EFFECT(badEffect, target);                                                                \
        if (ACTOR_ACTIVE(self))                                                                             \
            (self)->state = swing_bros_weak_hit;                                                            \
    }

void swing_bros_throw_slow(struct Actor *self)
{
    SWING_BROS_THROW(self, 0x380, swing_bros_fly_slow);
}

void swing_bros_fly_slow(struct Actor *self)
{
    SWING_BROS_FLY(self, 10, 8, HIT_STEP(2), HIT_STEP(3), 0x6E3, 0x2E10);
}

void swing_bros_throw_medium(struct Actor *self)
{
    SWING_BROS_THROW(self, 0x480, swing_bros_fly_medium);
}

void swing_bros_fly_medium(struct Actor *self)
{
    SWING_BROS_FLY(self, 10, 8, HIT_STEP(4), HIT_STEP(5), 0x6F7, 0x2E29);
}

void swing_bros_throw_fast(struct Actor *self)
{
    SWING_BROS_THROW(self, 0x600, swing_bros_fly_fast);
}

void swing_bros_fly_fast(struct Actor *self)
{
    SWING_BROS_FLY(self, 8, 6, HIT_STEP(6), HIT_STEP(7), 0x70B, 0x2E47);
}
