/* Fire Bros. (gMarioBrosAttacks[6]): Mario loads fireballs by mashing A and throws them to Luigi, who hammers
 * them at the target (B); without any, or when Luigi misses, his backside catches fire and he runs into the
 * target. In the advanced form Mario stands behind the target, catches the balls Luigi hits (A) and throws
 * them back, so that they pile up to one big ball, which he hammers down on the target (A). Mario's child
 * is the newest ball; the *_ball_* states belong to a ball (self), the others to Mario. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/bros/fire_bros.h"
#include "system/interwork_glue.h"
#include "math/mt19937.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define EFFECT_FIRE_RING 0x3002 /* behind the big fire ball */

static void fire_bros_line_up(struct Actor *self);
static void fire_bros_mario_arrive(struct Actor *self);
static void fire_bros_wait_luigi(struct Actor *self);
static void fire_bros_light(struct Actor *self);
static void fire_bros_get_ready(struct Actor *self);
static void fire_bros_load(struct Actor *self);
static void fire_bros_unloaded_hop(struct Actor *self);
static void fire_bros_unloaded_catch(struct Actor *self);
static void fire_bros_unloaded_burn(struct Actor *self);
static void fire_bros_unloaded_run(struct Actor *self);
static void fire_bros_unloaded_hit(struct Actor *self);
static void fire_bros_unloaded_stop(struct Actor *self);
static void fire_bros_unloaded_return(struct Actor *self);
static void fire_bros_throw(struct Actor *self);
static void fire_bros_strike(struct Actor *self);
static void fire_bros_missed_burn(struct Actor *self);
static void fire_bros_missed_run(struct Actor *self);
static void fire_bros_missed_hit(struct Actor *self);
static void fire_bros_missed_stop(struct Actor *self);
static void fire_bros_missed_return(struct Actor *self);
static void fire_bros_ball_swing(struct Actor *self);
static void fire_bros_ball_launch(struct Actor *self);
static void fire_bros_ball_fly(struct Actor *self);
static void fire_adv_ball_reach_mario(struct Actor *self);
static void fire_adv_ball_join(struct Actor *self);
static void fire_adv_ball_rest(struct Actor *self);
static void fire_adv_ball_grown(struct Actor *self);
static void fire_adv_ball_rest_wait(struct Actor *self);
static void fire_adv_start(struct Actor *self);
static void fire_adv_land(struct Actor *self);
static void fire_adv_throw(struct Actor *self);
static void fire_adv_strike(struct Actor *self);
static void fire_adv_missed_burn(struct Actor *self);
static void fire_adv_missed_fall(struct Actor *self);
static void fire_adv_missed_return(struct Actor *self);
static void fire_adv_missed_ball_launch(struct Actor *self);
static void fire_adv_missed_ball_hit(struct Actor *self);
static void fire_adv_missed_ball_end(struct Actor *self);
static void fire_adv_ball_swing(struct Actor *self);
static void fire_adv_ball_launch(struct Actor *self);
static void fire_adv_ball_fly(struct Actor *self);
static void fire_bros_ball_end(struct Actor *self);
static void fire_adv_jump_on_luigi(struct Actor *self);
static void fire_adv_jump_to_ball(struct Actor *self);
static void fire_adv_final_swing(struct Actor *self);
static void fire_adv_weak_hang(struct Actor *self);
static void fire_adv_weak_fall(struct Actor *self);
static void fire_adv_weak_return(void);
static void fire_adv_weak_ball_drop(struct Actor *self);
static void fire_adv_weak_ball_bounce(struct Actor *self);
static void fire_adv_weak_ball_hit(struct Actor *self);
static void fire_adv_good_strike(struct Actor *self);
static void fire_adv_good_hang(struct Actor *self);
static void fire_adv_good_fall(struct Actor *self);
static void fire_adv_good_return(void);
static void fire_adv_good_ball_launch(struct Actor *self);
static void fire_adv_good_ball_hit(struct Actor *self);

/* The first state of Fire Bros. */
u32 fire_bros_start(struct Actor *self)
{
    struct BroStats *stats = gParty->bros - (self->part->id + 1);
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    self->part->damageScale = stats->jumpScale;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    luigi->target = target;
    mario->target = target;
    mario->attack = luigi->attack = self->attack;
    target->savedState = NULL;
    luigi->savedState = NULL;
    mario->savedState = NULL;
    target->motionSpeed = 0x100;
    luigi->motionSpeed = 0x100;
    mario->motionSpeed = 0x100;
    self->state = fire_bros_line_up;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void fire_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    gWorld->brosMove = BROS_FIRE;
    gWorld->advance =
        (gParty->bros[PARTY_MARIO].hintHand & 1) + (gParty->bros[PARTY_MARIO].advancedHand & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    play_sound(SE_BRO_HURRY, -1);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end_on_screen(luigi, 12, 100, 0);
        path_set_speed(luigi, 0x200);
    }

    luigi->targetY = ((target->baseY / ONE_PIXEL) << 16) | ((luigi->baseY / ONE_PIXEL) & 0xFFFF);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        luigi->sprite->flipX =
            ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
        luigi->sprite->endMode = ANIM_LOOP;
    }

    luigi->walk_to_end();

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end_on_screen(mario, 80, 100, 0);
        path_set_speed(mario, 0x200);
    }

    mario->targetY = ((target->baseY / ONE_PIXEL) << 16) | ((mario->baseY / ONE_PIXEL) & 0xFFFF);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        mario->sprite->flipX =
            ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
        mario->sprite->endMode = ANIM_LOOP;
    }

    self->state = fire_bros_mario_arrive;
}

static void fire_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = fire_bros_wait_luigi;
    }
}

static void fire_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        mario->path_start(16);

        self->state = fire_bros_light;
    }
}

static void fire_bros_light(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *child;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        play_sound(SE_SWING, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_FIRE_RAISE_HAND, SPRITE_MARIO_FIRE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        child = actor_spawn_child(mario, SPRITE_FLAME, NULL);
        child->noShadow = 1;
        child->ownDepth = 1;
        child->sprite->depth = mario->sprite->depth + 3;
        child->posX += 14 * ONE_PIXEL;
        child->posZ += 16 * ONE_PIXEL;

        self->state = fire_bros_get_ready;
    }
}

static void fire_bros_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_HAND_FULL, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_FIRE_HOLD, SPRITE_MARIO_FIRE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->path_start(80);

        sprite_set_action(mario->child, HAND_LIGHT_FULL, SAME_SPRITE, 0);
        mario->child->sprite->endMode = ANIM_LOOP;

        mario->work[PRESS_HITS] = 0;
        mario->work[1] = 0;
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = fire_bros_load;
    }
}

/* Each press of A counts, but the balls it loads get ever more expensive. */
static void fire_bros_load(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pressEnd;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = 0;
    pressEnd = PATH_END;
    path_advance_flagged(mario);

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 50);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* The window before a run of presses: the first one only counts as a hit, and the button stays on the screen */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 30, 0, BUTTON_MASH);
            if (gSys.keys[1].pressed & A_BUTTON)
                (mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12));
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= A_BUTTON;

                mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(mario);
            }
            else if (mario->progress <= pressEnd)
            {
                if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
                {
                    gWorld->pressDone |= A_BUTTON;

                    if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                    {
                        mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                        body_speed_slow(mario, luigi, target, 100);

                        bros_undim_background();
                        hero_hide_button(mario);
                    }
                }
            }
        }
    }

    result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result == TIMING_HIT)
    {
        s32 n = mario->work[PRESS_HITS]++;
        s32 limit;

        if (gWorld->brosLevel == 0)
            limit = 8 - DIV(112, n + 15);
        else if (gWorld->brosLevel == 1)
            limit = 20 - DIV(400, n + 21);
        else
            limit = 30 - DIV(900, n + 31);

        if (mario->work[PRESS_SHOTS] < limit)
        {
            mario->work[PRESS_SHOTS]++;
            battle_word_show(WORD_OK, mario, 0, -32);
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
    }

    if (mario->arrived)
    {
        body_speed_slow(mario, luigi, target, 100);

        bros_undim_background();

        hero_hide_button(mario);
        if (mario->work[PRESS_SHOTS] > 0)
        {
            luigi->work[PRESS_STAGE] = 0;
            actor_release(mario->child);
            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
                mario->state = fire_bros_throw;
        }
        else
        {
            play_sound(SE_TAKE_HOLD, -1);
            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            {
                sprite_set_action(mario, MARIO_FIRE_THROW, SPRITE_MARIO_FIRE, 0);
                mario->sprite->endMode = ANIM_HOLD_LAST;
            }

            sprite_set_action(mario->child, FIRE_BALL_FLY, SPRITE_FIRE_BALL, 0);
            mario->child->noShadow = 0;
            mario->child->sprite->endMode = ANIM_LOOP;

            if (mario->child->side == SIDE_HERO || mario->child->side == SIDE_ENEMY)
            {
                s32 dx = (luigi->posX - mario->posX) / 0x200;

                path_set_end(mario->child, mario->baseX / ONE_PIXEL + mario->ofsX + dx,
                             mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);

                struct Actor *ball = mario->child;
                u16 peak = 40;

                ball->arcHeight = peak;
                path_set_jump_speed(mario->child, 0x500);
            }

            self->state = fire_bros_unloaded_hop;
        }
    }
}

/* No ball: the flame hops over to Luigi and sets him on fire. */
static void fire_bros_unloaded_hop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario->child);
    if (mario->child->arrived)
    {
        play_sound(SE_FIRE_BALL, -1);

        if (mario->child->side == SIDE_HERO || mario->child->side == SIDE_ENEMY)
        {
            path_set_end(mario->child, luigi->baseX / ONE_PIXEL + luigi->ofsX + 6,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 12, -1);

            struct Actor *ball = mario->child;
            u16 peak = 40;

            ball->arcHeight = peak;
            path_set_jump_speed(mario->child, 0x500);
        }

        self->state = fire_bros_unloaded_catch;
    }
}

static void fire_bros_unloaded_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario->child);
    if (mario->child->arrived)
    {
        sprite_set_action(mario->child, FIRE_BALL_BURN, SAME_SPRITE, 0);
        mario->child->noShadow = 0;
        mario->child->sprite->endMode = ANIM_LOOP;
        mario->child->drawDepth = luigi->drawDepth - 1;
        play_sound(SE_BURNT, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_FIRE_NOTICE, SPRITE_LUIGI_FIRE, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(30);

        self->state = fire_bros_unloaded_burn;
    }
}

static void fire_bros_unloaded_burn(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_DIVE, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_FIRE_PANIC, SPRITE_LUIGI_FIRE, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            s32 offsetY = luigi->sprite->y;

            path_set_end_on_screen(luigi, -16, offsetY, 0);
            path_set_speed(luigi, 0x380);
        }

        self->state = fire_bros_unloaded_run;
    }
}

static void fire_bros_unloaded_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;

    if (luigi->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_FIRE_LOOK_ROUND, SPRITE_MARIO_FIRE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->posX += 270 * ONE_PIXEL;
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;
        mario->child->posX += 270 * ONE_PIXEL;
        mario->child->posY = target->posY;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX + 8,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
            path_set_speed(luigi, 0x380);
        }

        self->state = fire_bros_unloaded_hit;
    }
}

static void fire_bros_unloaded_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;

    if (luigi->arrived)
    {
        play_sound(SE_BUMP, -1);

        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | (0 << 8) | HIT_PIERCES | HIT_POPUP_ON_GROUND);
        luigi->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_FIRE_HIT_BIG, aimX, aimY, 0, target);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_FIRE_RUN, SPRITE_LUIGI_FIRE, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = fire_bros_unloaded_stop;
    }
}

static void fire_bros_unloaded_stop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        actor_release(mario->child);
        play_sound(SE_ENEMY_DIG, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_FORWARDS, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = fire_bros_unloaded_return;
    }
}

static void fire_bros_unloaded_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            luigi->sprite->flipX =
                ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            mario->sprite->flipX =
                ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->walk_to_end();
    }
}

static void fire_bros_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *child;

    self->target->part->staysUp = 1;

    mario->work[PRESS_SHOTS]--;
    child = actor_spawn_child(mario, 0, NULL);
    child->drawDepth = mario->drawDepth + 1;
    child->posX += 14 * ONE_PIXEL;
    child->posZ += 16 * ONE_PIXEL;
    child->noShadow = 0;
    child->ownDepth = 1;
    child->sprite->depth = mario->sprite->depth - 3;
    play_sound(SE_FIRE_BALL, -1);
    if (child->side == SIDE_HERO || child->side == SIDE_ENEMY)
    {
        sprite_set_action(child, FIRE_BALL_FLY, SPRITE_FIRE_BALL, 0);
        child->sprite->endMode = ANIM_LOOP;
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_FIRE_THROW, SPRITE_MARIO_FIRE, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (mario->child->side == SIDE_HERO || mario->child->side == SIDE_ENEMY)
    {
        path_set_end(mario->child, luigi->baseX / ONE_PIXEL + luigi->ofsX + 6,
                     luigi->baseY / ONE_PIXEL + luigi->ofsY, 12, -1);

        struct Actor *ball = mario->child;
        u16 peak = 100;

        ball->arcHeight = peak;
        path_set_jump_speed(mario->child, 0x400);
    }

    mario->child->timing = (mario->child->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = fire_bros_strike;
}

static void fire_bros_strike(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 goOnFrom;
    s32 pressStart;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;

    path_step(mario->child);
    perFrame = mario->child->motionStart;
    slowStart = pressEnd - perFrame * 24;
    goOnFrom = pressEnd - (perFrame * 12 - perFrame) * 2;
    pressStart = goOnFrom;
    pressEnd -= perFrame * 9;

    if (mario->child->progress < pressEnd)
        mario->child->arrived = 0;

    if (mario->child->timing >> 12 == TIMING_PENDING)
    {
        if (mario->child->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->child->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 0, -40, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                (void)0;
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }

                mario->child->timing = (mario->child->timing & 0xFFF) | (TIMING_PENDING << 12);
                mario->child->timing |= TIMING_HIT << 12;
            }
        }

        if (mario->child->timing >> 12 == TIMING_PENDING)
        {
            if (mario->child->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;

                mario->child->timing = (mario->child->timing & 0xFFF) | (TIMING_PENDING << 12);
                mario->child->timing |= TIMING_MISSED << 12;

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(luigi);
            }
            else if (mario->child->progress <= pressEnd && (gSys.keys[1].pressed & B_BUTTON))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->child->timing = (mario->child->timing & 0xFFF) | (TIMING_PENDING << 12);
                    mario->child->timing |= TIMING_MISSED << 12;

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    (void)0;
                }
            }
        }
    }

    result = mario->child->timing >> 12;

    if (result != TIMING_PENDING && mario->child->step_in_window(goOnFrom, pressEnd) && result == TIMING_HIT)
    {
        if (luigi->work[PRESS_STAGE] <= 1)
        {
            luigi->work[PRESS_STAGE]++;
            battle_word_show(WORD_GOOD, luigi, 0, -40);
        }
        else
        {
            battle_word_show(WORD_GREAT, luigi, 0, -40);
        }

        mario->state = NULL;
        if (mario->child->side == SIDE_HERO || mario->child->side == SIDE_ENEMY)
            mario->child->state = fire_bros_ball_swing;
        return;
    }

    if (!mario->child->arrived)
        return;

    sprite_set_action(mario->child, FIRE_BALL_BURN, SAME_SPRITE, 0);
    mario->child->noShadow = 1;
    mario->child->sprite->endMode = ANIM_LOOP;
    mario->child->drawDepth = luigi->drawDepth - 1;
    play_sound(SE_BURNT, -1);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_FIRE_NOTICE, SPRITE_LUIGI_FIRE, 0);
        luigi->sprite->endMode = ANIM_LOOP;
    }

    luigi->path_start(30);

    self->state = fire_bros_missed_burn;
}

static void fire_bros_missed_burn(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_DIVE, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_FIRE_PANIC, SPRITE_LUIGI_FIRE, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end_on_screen(luigi, -16, luigi->posY / ONE_PIXEL, 0);
            path_set_speed(luigi, 0x380);
        }

        self->state = fire_bros_missed_run;
    }
}

static void fire_bros_missed_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;

    if (luigi->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_FIRE_LOOK_ROUND, SPRITE_MARIO_FIRE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->posX += 270 * ONE_PIXEL;
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;
        mario->child->posX += 270 * ONE_PIXEL;
        mario->child->posY = target->posY;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX + 8,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
            path_set_speed(luigi, 0x380);
        }

        self->state = fire_bros_missed_hit;
    }
}

static void fire_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;

    if (luigi->arrived)
    {
        target->part->staysUp = 0;
        play_sound(SE_HIT, -1);

        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | (1 << 8) | HIT_PIERCES | HIT_POPUP_ON_GROUND);
        luigi->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_FIRE_HIT_BIG, aimX, aimY, 0, target);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_FIRE_RUN, SPRITE_LUIGI_FIRE, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = fire_bros_missed_stop;
    }
}

static void fire_bros_missed_stop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        actor_release(mario->child);
        play_sound(SE_ENEMY_DIG, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_FORWARDS, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = fire_bros_missed_return;
    }
}

static void fire_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            luigi->sprite->flipX =
                ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            mario->sprite->flipX =
                ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->walk_to_end();
    }
}

/* Luigi swings his hammer at the ball. */
static void fire_bros_ball_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_SWING, -1);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(8);

    self->state = fire_bros_ball_launch;
}

static void fire_bros_ball_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    path_step(self);

    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
        {
            path_set_end(self, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY,
                         target->baseZ / ONE_PIXEL + target->ofsZ - 10, -1);

            path_set_height_over(self, target, 32);
            path_set_jump_speed(self, 0x800);
        }

        self->sprite->flipX = 1;
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->work[PRESS_WAITING] = 1;
        self->timing = (self->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = fire_bros_ball_fly;
    }
}

/* The ball flies to the target; A starts the advanced form. Mario throws the next ball while this one is on
 * its way. */
static void fire_bros_ball_fly(struct Actor *self)
{
    s32 pressStart;
    s32 goOnFrom;
    s32 pressEnd;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 perFrame;
    s32 slowStart;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(self);
    mario->timer = self->timer;
    mario->motionStart = self->motionStart;
    mario->progress = self->progress;

    if (gWorld->advance != ADVANCE_NONE)
    {
        perFrame = mario->motionStart;
        slowStart = perFrame * 2;
        pressStart = perFrame * 4;
        goOnFrom = pressStart;
        pressEnd = perFrame * 9;

        if (mario->progress < pressEnd)
            mario->arrived = 0;

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (mario->step_reached(slowStart))
            {
                body_speed_slow(mario, luigi, target, 30);

                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            if (mario->step_in_window(pressStart, pressEnd))
            {
                hero_show_button(mario, PRESS_KEY_A_OR_BOTH, 24, -24, BUTTON_TAP);
                if (gSys.keys[1].pressed & A_BUTTON)
                {
                    battle_word_show(WORD_ADVANCE, mario, 32, -32);
                    hero_hide_button(mario);
                    gWorld->pressDone |= A_BUTTON;

                    if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                    {
                        body_speed_slow(mario, luigi, target, 100);

                        bros_undim_background();
                    }
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
                }
            }

            if (mario->timing >> 12 == TIMING_PENDING)
            {
                if (mario->step_reached(pressEnd))
                {
                    gWorld->pressDone |= PRESS_KEY_A_OR_BOTH;

                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                }
                else if (mario->progress <= pressEnd)
                {
                    if ((gSys.keys[1].pressed & PRESS_KEY_A_OR_BOTH) ||
                        (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
                    {
                        gWorld->pressDone |= PRESS_KEY_A_OR_BOTH;

                        if ((gWorld->pressOpen & ~PRESS_KEY_A_OR_BOTH) == 0)
                        {
                            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                            body_speed_slow(mario, luigi, target, 100);

                            bros_undim_background();
                            hero_hide_button(mario);
                            battle_word_show(WORD_MISS, mario, 32, -32);
                        }
                    }
                }
            }
        }

        result = mario->timing >> 12;

        if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, pressEnd) && result == TIMING_HIT)
        {
            if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
                self->state = fire_adv_ball_reach_mario;
            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
                mario->state = fire_adv_start;
            return;
        }
    }

    if (mario->work[PRESS_SHOTS] > 0 && self->step_reached(pressEnd) && self->work[PRESS_WAITING] != 0)
    {
        self->work[PRESS_WAITING] = 0;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            mario->state = fire_bros_throw;
    }

    if (!self->arrived)
        return;

    play_sound(SE_HIT, -1);
    self->statusArg = 40;
    self->statusExtra = 0x100;

    bro_attack_hit(self, target, 0, 0,
                   HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | (2 << 8) | HIT_FIRE | HIT_PIERCES | HIT_REACHES |
                       HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
    self->count++;
    if (target->part->hp > 0 || target->part->staysUp)
    {
        s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
        s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

        effect_spawn_at(EFFECT_FIRE_HIT, aimX, aimY, 0, target);
    }

    actor_release(self);

    if (mario->child != NULL)
        return;
    if (mario->work[PRESS_SHOTS] > 0)
        return;

    target->part->staysUp = 0;
    if (target->part->hp == 0)
        enemy_defeat(target);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        struct ActorPart *home = luigi->part;
        path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL, -1);
        path_set_speed(luigi, 0x400);
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        luigi->sprite->flipX =
            ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
        luigi->sprite->endMode = ANIM_LOOP;
    }

    luigi->walk_to_end();

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        struct ActorPart *home = mario->part;
        path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL, -1);
        path_set_speed(mario, 0x400);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        mario->sprite->flipX =
            ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
        mario->sprite->endMode = ANIM_LOOP;
    }

    mario->walk_to_end();
}

static void fire_adv_ball_reach_mario(struct Actor *self)
{
    struct Actor *mario;
    s32 ax;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    ax = mario->posX;
    if (self->posX < ax - 8 * ONE_PIXEL ||
        (mario->posZ + mario->ofsZ * ONE_PIXEL < self->posZ && ax + 8 * ONE_PIXEL < self->posX))
    {
        path_step(self);
        return;
    }

    play_sound(SE_FIRE_BALL, -1);
    self->state = fire_adv_ball_join;
}

/* The ball floats up over Mario and joins the one that waits there: every second ball lets it grow by one
 * picture. */
static void fire_adv_ball_join(struct Actor *self)
{
    struct Actor *node = &gWorld->slots[SLOT_MARIO]->body;
    void (*next)(struct Actor *);

    self->posX = (self->posX * 230 + node->posX * 26) / 256;
    self->posY = (self->posY * 230 + node->posY * 26) / 256;
    self->posZ = (self->posZ * 230 + 80 * ONE_PIXEL * 26) / 256;
    if (self->baseZ + 128 < self->posZ)
        return;

    play_sound(SE_CHARGE_UP, -1);
    self->posZ -= 3 * ONE_PIXEL;

    /* the ball that is up there is Mario's oldest child, the last one in the chain */
    for (;;)
    {
        node = node->child;
        if (node->child == NULL)
            break;
    }

    if (self != node)
    {
        actor_release(self);
        self = node;
    }
    else
    {
        self->work[0] = 0;
    }

    self->work[0]++;
    if (!(self->work[0] & 1) || self->sprite->anim >= FIRE_BALL_BIGGEST)
    {
        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            next = fire_adv_ball_rest;
        else
            return;
    }
    else
    {
        self->shadow = DIV(self->work[0], 3);
        sprite_set_action(self, self->sprite->anim + 1, SAME_SPRITE, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;

        next = fire_adv_ball_grown;
    }

    self->state = next;
}

static void fire_adv_ball_rest(struct Actor *self)
{
    self->path_start(8);

    self->state = fire_adv_ball_rest_wait;
}

static void fire_adv_ball_grown(struct Actor *self)
{
    struct Sprite *sprite;

    sprite = self->sprite;
    if (sprite->animDone)
    {
        sprite_set_action(self, sprite->anim + 1, SAME_SPRITE, 0);
        self->sprite->endMode = ANIM_LOOP;

        self->state = NULL;
    }
}

static void fire_adv_ball_rest_wait(struct Actor *self)
{
    path_advance_flagged(self);
    if (self->arrived)
        self->state = NULL;
}

static void fire_adv_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX, mario->baseY / ONE_PIXEL + mario->ofsY, 0,
                     -1);

        u16 peak = 20;

        mario->arcHeight = peak;
        path_set_jump_speed(mario, 0x800);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, HERO_JUMP, SPRITE_MARIO, 0);
        else
            sprite_set_action(mario, HERO_JUMP, SPRITE_LUIGI, 0);

        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    mario->sprite->flipX = 1;
    self->state = fire_adv_land;
}

static void fire_adv_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_LANDING, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STAND, OWN_SPRITE, 0);
            luigi->sprite->flipX = 0;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->sprite->flipX = 1;

        self->state = fire_adv_throw;
    }
}

static void fire_adv_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *spawned;
    struct Actor *newest;

    if (mario->work[PRESS_SHOTS] <= 0)
    {
        if (mario->child->state == NULL && (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
            mario->state = fire_adv_jump_on_luigi;
    }
    else
    {
        play_sound(SE_FIRE_BALL, -1);
        mario->work[PRESS_SHOTS]--;

        spawned = actor_spawn_child(mario, SPRITE_FLAME, NULL);
        spawned->posX += 14 * ONE_PIXEL;
        spawned->posZ += 16 * ONE_PIXEL;
        spawned->noShadow = 0;
        spawned->ownDepth = 1;
        spawned->sprite->depth = mario->sprite->depth - 3;
        if (spawned->side == SIDE_HERO || spawned->side == SIDE_ENEMY)
        {
            sprite_set_action(spawned, FIRE_BALL_FLY, SPRITE_FIRE_BALL, 0);
            spawned->sprite->endMode = ANIM_LOOP;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_FIRE_THROW, SPRITE_MARIO_FIRE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->sprite->flipX = 0;
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        newest = mario->child;
        if (newest->side == SIDE_HERO || newest->side == SIDE_ENEMY)
        {
            path_set_end(newest, luigi->baseX / ONE_PIXEL + luigi->ofsX + 6,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 12, -1);

            struct Actor *ball = mario->child;
            u16 peak = 100;

            ball->arcHeight = peak;
            path_set_jump_speed(mario->child, 0x400);
        }

        mario->child->timing = (mario->child->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = fire_adv_strike;
    }
}

static void fire_adv_strike(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 goOnFrom;
    s32 pressStart;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;

    path_step(mario->child);
    perFrame = mario->child->motionStart;
    slowStart = pressEnd - perFrame * 24;
    goOnFrom = pressEnd - (perFrame * 12 - perFrame) * 2;
    pressStart = goOnFrom;
    pressEnd -= perFrame * 9;

    if (mario->child->progress < pressEnd)
        mario->child->arrived = 0;

    if (mario->child->timing >> 12 == TIMING_PENDING)
    {
        if (mario->child->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->child->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 0, -40, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 0, -40);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }

                mario->child->timing = (mario->child->timing & 0xFFF) | (TIMING_PENDING << 12);
                mario->child->timing |= TIMING_HIT << 12;
            }
        }

        if (mario->child->timing >> 12 == TIMING_PENDING)
        {
            if (mario->child->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;

                mario->child->timing = (mario->child->timing & 0xFFF) | (TIMING_PENDING << 12);
                mario->child->timing |= TIMING_MISSED << 12;

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(luigi);
            }
            else if (mario->child->progress <= pressEnd && (gSys.keys[1].pressed & B_BUTTON))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->child->timing = (mario->child->timing & 0xFFF) | (TIMING_PENDING << 12);
                    mario->child->timing |= TIMING_MISSED << 12;

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 0, -40);
                }
            }
        }
    }

    result = mario->child->timing >> 12;

    if (result != TIMING_PENDING && mario->child->step_in_window(goOnFrom, pressEnd) && result == TIMING_HIT)
    {
        if (luigi->work[PRESS_STAGE] <= 1)
        {
            luigi->work[PRESS_STAGE]++;
            battle_word_show(WORD_GOOD, luigi, 0, -40);
        }
        else
        {
            battle_word_show(WORD_GREAT, luigi, 0, -40);
        }

        mario->state = NULL;
        if (mario->child->side == SIDE_HERO || mario->child->side == SIDE_ENEMY)
            mario->child->state = fire_adv_ball_swing;
        return;
    }

    if (!mario->child->arrived)
        return;

    play_sound(SE_BURNT, -1);
    sprite_set_action(mario->child, FIRE_BALL_BURN, SAME_SPRITE, 0);
    mario->child->noShadow = 1;
    mario->child->sprite->endMode = ANIM_LOOP;
    mario->child->drawDepth = luigi->drawDepth - 1;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_FIRE_CROUCH, SPRITE_MARIO_FIRE, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_FIRE_RUN_SMOKING, SPRITE_LUIGI_FIRE, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = fire_adv_missed_burn;
}

/* Luigi missed: the big ball falls down on Mario, who hits it on to the target. */
static void fire_adv_missed_burn(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_CLASH, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STAND, SPRITE_LUIGI, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        actor_release(mario->child);
        if (mario->child->side == SIDE_HERO || mario->child->side == SIDE_ENEMY)
        {
            path_set_end(mario->child, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, (mario->baseZ / ONE_PIXEL) + 8, -1);
            path_set_accel(mario->child, 0, 0x66);
        }

        self->state = fire_adv_missed_fall;
    }
}

static void fire_adv_missed_fall(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario->child);
    if (mario->child->arrived)
    {
        play_sound(SE_FIRE_BALL, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_FIRE_BURNT, SPRITE_MARIO_FIRE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (mario->child->side == SIDE_HERO || mario->child->side == SIDE_ENEMY)
            mario->child->state = fire_adv_missed_ball_launch;
        self->state = fire_adv_missed_return;
    }
}

static void fire_adv_missed_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (!mario->sprite->animDone)
        return;
    if (mario->child != NULL)
        return;

    play_sound(SE_BRO_HURRY, -1);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        struct ActorPart *home = luigi->part;
        path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL, -1);
        path_set_speed(luigi, 0x400);
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        luigi->sprite->flipX =
            ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
        luigi->sprite->endMode = ANIM_LOOP;
    }

    luigi->walk_to_end();

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        struct ActorPart *home = mario->part;
        path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL, -1);
        path_set_speed(mario, 0x400);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        mario->sprite->flipX =
            ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
        mario->sprite->endMode = ANIM_LOOP;
    }

    mario->walk_to_end();
}

static void fire_adv_missed_ball_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct Actor *child = mario->child;

    if (child->side == SIDE_HERO || child->side == SIDE_ENEMY)
    {
        path_set_end(child, target->baseX / ONE_PIXEL + target->ofsX,
                     target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ - 8,
                     -1);

        struct Actor *ball = mario->child;
        u16 peak = 32;

        ball->arcHeight = peak;
        path_set_jump_speed(mario->child, 0x800);
    }

    self->state = fire_adv_missed_ball_hit;
}

static void fire_adv_missed_ball_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(mario->child);
    if (mario->child->arrived)
    {
        target->part->staysUp = 0;
        play_sound(SE_BUMP, -1);
        mario->child->statusArg = 70;
        mario->child->statusExtra = 0x100;
        bro_attack_hit(mario->child, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | (3 << 8) | HIT_FIRE | HIT_PIERCES |
                           HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);

        mario->child->count++;
        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_FIRE_HIT_BIG, aimX, aimY, 0, target);
        }

        self->state = fire_adv_missed_ball_end;
    }
}

static void fire_adv_missed_ball_end(struct Actor *self)
{
    actor_release(gWorld->slots[SLOT_MARIO]->body.child);
}

static void fire_adv_ball_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_SWING, -1);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(8);

    self->state = fire_adv_ball_launch;
}

static void fire_adv_ball_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    path_step(self);

    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
        {
            path_set_end(self, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY,
                         target->baseZ / ONE_PIXEL + target->ofsZ - 10, -1);

            path_set_height_over(self, target, 32);
            path_set_jump_speed(self, 0x800);
        }

        self->sprite->flipX = 1;
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->work[PRESS_WAITING] = 1;
        self->timing = (self->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = fire_adv_ball_fly;
    }
}

static void fire_adv_ball_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 goOnFrom;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_step(self);
    mario->timer = self->timer;
    mario->motionStart = self->motionStart;
    mario->progress = self->progress;
    perFrame = mario->motionStart;
    slowStart = perFrame * 2;
    pressStart = perFrame * 4;
    goOnFrom = pressStart;
    pressEnd = perFrame * 9;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, -24, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, 32, -32);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 32, -32);
                }
            }
        }
    }

    result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, pressEnd) && result == TIMING_HIT)
    {
        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = fire_adv_ball_reach_mario;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            mario->state = fire_adv_start;
        return;
    }

    if (self->step_reached(pressEnd) && self->work[PRESS_WAITING] != 0)
    {
        self->work[PRESS_WAITING] = 0;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            mario->state = fire_adv_throw;
    }

    if (!self->arrived)
        return;

    play_sound(SE_HIT, -1);
    self->statusArg = 40;
    self->statusExtra = 0x100;

    bro_attack_hit(self, target, 0, 0,
                   HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | (2 << 8) | HIT_FIRE | HIT_PIERCES | HIT_REACHES |
                       HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
    self->count++;
    if (target->part->hp > 0 || target->part->staysUp)
    {
        s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
        s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

        effect_spawn_at(EFFECT_FIRE_HIT, aimX, aimY, 0, target);
    }

    self->state = fire_bros_ball_end;
}

static void fire_bros_ball_end(struct Actor *self)
{
    actor_release(self);
}

/* All balls are up: Mario jumps off Luigi's head up to the big ball. */
static void fire_adv_jump_on_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_BRO_JUMP, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, HERO_JUMP, SPRITE_MARIO, 0);
        else
            sprite_set_action(mario, HERO_JUMP, SPRITE_LUIGI, 0);

        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    mario->sprite->flipX = 1;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, luigi->baseX / ONE_PIXEL + luigi->ofsX, luigi->baseY / ONE_PIXEL + luigi->ofsY,
                     luigi->baseZ / ONE_PIXEL + luigi->ofsZ - 20, -1);

        path_set_height_over(mario, luigi, 2);
        path_set_jump_speed(mario, 0x500);
    }

    self->state = fire_adv_jump_to_ball;
}

static void fire_adv_jump_to_ball(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s32 squashHeight;
    s32 zA;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(mario);
    squashHeight = luigi->ofsZ - 4;
    zA = mario->posZ;
    if (zA < mario->baseZ && zA < luigi->posZ + squashHeight * ONE_PIXEL)
        luigi->sprite->scaleY = DIV(zA, squashHeight);

    if (mario->arrived)
    {
        play_sound(SE_BRO_JUMP, -1);
        mario->sprite->flipX = 0;

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->child->baseX / ONE_PIXEL + mario->child->ofsX - 20,
                         mario->child->baseY / ONE_PIXEL + mario->child->ofsY,
                         mario->child->baseZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->child->baseZ / ONE_PIXEL + 2;
            path_set_jump_speed(mario, 0x500);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_FIRE_LEAN_BACK, SPRITE_MARIO_FIRE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = fire_adv_final_swing;
    }
}

static void fire_adv_final_swing(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    struct Actor *child;
    s32 pressStart;
    s32 perFrame;
    s32 slowStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(mario);

    if (luigi->sprite->scaleY < 0x100)
    {
        luigi->sprite->scaleY += 16;
        if (luigi->sprite->scaleY > 0x100)
            luigi->sprite->scaleY = 0x100;
    }

    perFrame = mario->motionStart;
    slowStart = -(perFrame << 2) + PATH_END;
    pressStart = PATH_END;
    pressEnd = pressStart + perFrame * 8;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 32, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 46, 0);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 46, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = fire_adv_good_strike;
        self->state(self);

        return;
    }

    if (mario->step_reached(pressStart) && (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
    {
        sprite_set_action(mario, MARIO_FIRE_WIND_UP, SPRITE_MARIO_FIRE, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (!mario->arrived)
        return;

    play_sound(SE_WIND_UP, -1);
    child = mario->child;
    if (child->side == SIDE_HERO || child->side == SIDE_ENEMY)
        child->state = fire_adv_weak_ball_drop;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_FIRE_SLAP, SPRITE_MARIO_FIRE, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    self->state = fire_adv_weak_hang;
}

static void fire_adv_weak_hang(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);
            path_set_accel(mario, 0, 0x66);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_FIRE_MISS, SPRITE_MARIO_FIRE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = fire_adv_weak_fall;
    }
}

static void fire_adv_weak_fall(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_accel_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_FIRE_MISS_FALL, SPRITE_MARIO_FIRE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = (void(*))fire_adv_weak_return;
    }
}

static void fire_adv_weak_return(void)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            luigi->sprite->flipX =
                ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            mario->sprite->flipX =
                ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->walk_to_end();
    }
}

/* The ball bounces on the ground halfway to the target. */
static void fire_adv_weak_ball_drop(struct Actor *self)
{
    s32 midX;
    struct Actor *target;

    target = self->target;

    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
    {
        midX = ((target->baseX + self->baseX) / ONE_PIXEL + target->ofsX) / 2;
        path_set_end(self, midX, ((target->baseY + self->baseY) / ONE_PIXEL + target->ofsY) / 2, 0, -1);

        self->arcHeight = self->baseZ / ONE_PIXEL + 2;
        path_set_jump_speed(self, 0x300);
    }

    self->state = fire_adv_weak_ball_bounce;
}

static void fire_adv_weak_ball_bounce(struct Actor *self)
{
    struct Actor *target = self->target;

    path_step(self);
    if (self->arrived)
    {
        play_sound(SE_FIRE_BALL, -1);

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
        {
            s32 clearance;

            path_set_end(self, ((target->baseX + self->baseX) / ONE_PIXEL + target->ofsX) / 2,
                         ((target->baseY + self->baseY) / ONE_PIXEL + target->ofsY) / 2, 0, -1);
            clearance = (80 - (target->posZ / ONE_PIXEL + target->ofsZ)) / 2;

            path_set_height_over(self, target, clearance);
            path_set_jump_speed(self, 0x500);
        }

        self->state = fire_adv_weak_ball_hit;
    }
}

static void fire_adv_weak_ball_hit(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    path_step(self);
    if (self->arrived)
    {
        target->part->staysUp = 0;
        play_sound(SE_BUMP, -1);
        self->statusArg = 25;
        self->statusExtra = 0x100;

        bro_attack_hit(self, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | (4 << 8) | HIT_FIRE | HIT_PIERCES |
                           HIT_REACHES | HIT_POISONS | HIT_POPUP_ON_BODY);
        self->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            switch (self->sprite->anim - 3)
            {
            case 0:
            case 2:
            case 4:
            case 6:
            case 8:

                effect_spawn_at(EFFECT_FIRE_HIT_BIG, target->baseX / ONE_PIXEL + target->ofsX,
                                target->baseY / ONE_PIXEL + target->ofsY, 0, target);

                break;
            default:

                s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
                s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

                effect_spawn_at(0, aimX, aimY, 0, target);

                break;
            }
        }

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = fire_bros_ball_end;
    }
}

static void fire_adv_good_strike(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *childBody;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    play_sound(SE_ENEMY_SHOOT, -1);
    childBody = mario->child;
    if (childBody->side == SIDE_HERO || childBody->side == SIDE_ENEMY)
        childBody->state = fire_adv_good_ball_launch;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_FIRE_SLAP, SPRITE_MARIO_FIRE, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    self->state = fire_adv_good_hang;
}

static void fire_adv_good_hang(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);
            path_set_accel(mario, 0, 0x66);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_FIRE_HANG, SPRITE_MARIO_FIRE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = fire_adv_good_fall;
    }
}

static void fire_adv_good_fall(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_accel_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_LANDING, -1);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_LAND, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = (void(*))fire_adv_good_return;
    }
}

static void fire_adv_good_return(void)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            luigi->sprite->flipX =
                ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            mario->sprite->flipX =
                ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->walk_to_end();
    }
}

static void fire_adv_good_ball_launch(struct Actor *self)
{
    struct Actor *target = self->target;

    switch (self->sprite->anim)
    {
    case 3:
        effect_spawn_at(EFFECT_FIRE_RING, self->posX / ONE_PIXEL, self->posY / ONE_PIXEL,
                        self->posZ / ONE_PIXEL, self);
        break;
    case 5:
        effect_spawn_at(EFFECT_FIRE_RING, self->posX / ONE_PIXEL, self->posY / ONE_PIXEL,
                        self->posZ / ONE_PIXEL, self);
        break;
    case 7:
        effect_spawn_at(EFFECT_FIRE_RING, self->posX / ONE_PIXEL, self->posY / ONE_PIXEL,
                        self->posZ / ONE_PIXEL, self);
        break;
    case 9:
        effect_spawn_at(EFFECT_FIRE_RING, self->posX / ONE_PIXEL, self->posY / ONE_PIXEL,
                        self->posZ / ONE_PIXEL, self);
        break;
    case 11:
        effect_spawn_at(EFFECT_FIRE_RING, self->posX / ONE_PIXEL, self->posY / ONE_PIXEL,
                        self->posZ / ONE_PIXEL, self);
        break;
    default:
        effect_spawn_at(EFFECT_NONE, self->posX / ONE_PIXEL, self->posY / ONE_PIXEL, self->posZ / ONE_PIXEL,
                        self);
        break;
    }

    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
    {
        path_set_end(self, target->baseX / ONE_PIXEL + target->ofsX - 8,
                     target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ - 8,
                     -1);
        path_set_accel(self, 0x500, 0x33);
    }

    self->state = fire_adv_good_ball_hit;
}

static void fire_adv_good_ball_hit(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    path_accel_step(self);
    if (self->arrived)
    {
        target->part->staysUp = 0;
        play_sound(SE_FLARE, -1);
        self->statusArg = 95;
        self->statusExtra = 0x100;

        bro_attack_hit(self, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | (5 << 8) | HIT_FIRE | HIT_PIERCES |
                           HIT_REACHES | HIT_POISONS | HIT_POPUP_ON_BODY);
        self->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            switch (self->sprite->anim)
            {
            case 3:

            {
                s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
                s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

                effect_spawn_at(EFFECT_BURNING_BRO_HIT, aimX, aimY, 0, target);
            }

            break;
            case 5:

            {
                s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
                s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

                effect_spawn_at(EFFECT_BURNING_BRO_HIT_2, aimX, aimY, 0, target);
            }

            break;
            case 7:

            {
                s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
                s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

                effect_spawn_at(EFFECT_BURNING_BRO_HIT_3, aimX, aimY, 0, target);
            }

            break;
            case 9:

            {
                s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
                s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

                effect_spawn_at(EFFECT_BURNING_BRO_HIT_4, aimX, aimY, 0, target);
            }

            break;
            case 11:

            {
                s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
                s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

                effect_spawn_at(EFFECT_BURNING_BRO_HIT_5, aimX, aimY, 0, target);
            }

            break;
            default:

                s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
                s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

                effect_spawn_at(0, aimX, aimY, 0, target);

                break;
            }
        }

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = fire_bros_ball_end;
    }
}
