/* Cyclone Bros. (gLuigiBrosAttacks[4]): Luigi hammers Mario flat (B) and jumps on him; mashing A during the
 * jump winds Mario up. Then the two spin from enemy to enemy, each hit costing one turn of the winding, and
 * the D-pad picks the next enemy. The advanced form ends with a last blow (B, then A). */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/bros/cyclone_bros.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

static void cyclone_bros_line_up(struct Actor *self);
static void cyclone_bros_luigi_arrive(struct Actor *self);
static void cyclone_bros_wait_mario(struct Actor *self);
static void cyclone_bros_get_ready(struct Actor *self);
static void cyclone_bros_raise_hammer(struct Actor *self);
static void cyclone_bros_hammer_mario(struct Actor *self);
static void cyclone_bros_missed_start(struct Actor *self);
static void cyclone_bros_missed_swing(struct Actor *self);
static void cyclone_bros_missed_push(struct Actor *self);
static void cyclone_bros_missed_hit(struct Actor *self);
static void cyclone_bros_missed_recoil(struct Actor *self);
static void cyclone_bros_missed_fall(struct Actor *self);
static void cyclone_bros_missed_land(struct Actor *self);
static void cyclone_bros_missed_return(struct Actor *self);
static void cyclone_bros_strike(struct Actor *self);
static void cyclone_bros_strike_wait(struct Actor *self);
static void cyclone_bros_flatten(struct Actor *self);
static void cyclone_bros_wind_up(struct Actor *self);
static void cyclone_bros_unroll(struct Actor *self);
static void cyclone_bros_spin(struct Actor *self);
static void cyclone_bros_pick_next(struct Actor *self);
static void cyclone_bros_slow_down(struct Actor *self);
static void cyclone_bros_dizzy(struct Actor *self);
static void cyclone_bros_luigi_fall(struct Actor *self);
static void cyclone_bros_luigi_return(struct Actor *self);
static void cyclone_bros_mario_drop(struct Actor *self);
static void cyclone_bros_mario_land(struct Actor *self);
static void cyclone_bros_mario_return(struct Actor *self);
static void cyclone_bros_pick_target(struct Actor *self);
static u32 cyclone_bros_target_keys(struct Actor *self);
static void cyclone_adv_start(struct Actor *self);
static void cyclone_adv_get_ready(struct Actor *self);
static void cyclone_adv_swing(struct Actor *self);
static void cyclone_adv_weak_hit(struct Actor *self);
static void cyclone_adv_weak_return(struct Actor *self);
static void cyclone_adv_good_swing(struct Actor *self);
static void cyclone_adv_good_hit(struct Actor *self);
static void cyclone_adv_good_return(struct Actor *self);

/* The first state of Cyclone Bros. */
u32 cyclone_bros_start(struct Actor *self)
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
    self->state = cyclone_bros_line_up;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void cyclone_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_CYCLONE;
    gWorld->advance = ((gParty->bros[PARTY_LUIGI].hintHammer >> 1) & 1) +
                      ((gParty->bros[PARTY_LUIGI].advancedHammer >> 1) & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    luigi->drawDepth = mario->drawDepth - 16;
    play_sound(SE_BRO_HURRY, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        struct ActorPart *part = mario->part;

        path_set_end(mario, part->homeX / ONE_PIXEL + 8, part->homeY / ONE_PIXEL + 16,
                     part->homeZ / ONE_PIXEL, -1);

        path_set_speed(mario, 0x200);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, KNOCKBACK_SPIN_OVER, SPRITE_MARIO_KNOCKBACK, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        mario->state = NULL;
        actor_finish_path(mario);
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        struct ActorPart *part = luigi->part;

        path_set_end(luigi, part->homeX / ONE_PIXEL - 10, part->homeY / ONE_PIXEL - 16,
                     part->homeZ / ONE_PIXEL, -1);

        path_set_speed(luigi, 0x200);
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, KNOCKBACK_SPIN_OVER, SPRITE_LUIGI_KNOCKBACK, 0);
        luigi->sprite->endMode = ANIM_LOOP;
    }

    self->state = cyclone_bros_luigi_arrive;
}

static void cyclone_bros_luigi_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
        self->state = cyclone_bros_wait_mario;
}

static void cyclone_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        luigi->path_start(16);

        self->state = cyclone_bros_get_ready;
    }
}

static void cyclone_bros_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_SWING, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_KNOCKBACK_WHIRL, SPRITE_LUIGI_KNOCKBACK, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = cyclone_bros_raise_hammer;
    }
}

static void cyclone_bros_raise_hammer(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_WIND_UP, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_KNOCKBACK_HOLD, SPRITE_LUIGI_KNOCKBACK, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(20);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = cyclone_bros_hammer_mario;
    }
}

static void cyclone_bros_hammer_mario(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(luigi);

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 40);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 0, 20, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_OK, luigi, 0, -40);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 0, -40);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = cyclone_bros_strike;
        self->state(self);

        return;
    }

    if (!luigi->arrived)
        return;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_KNOCKBACK_BREAK, SPRITE_LUIGI_KNOCKBACK, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(7);

    self->state = cyclone_bros_missed_start;
}

/* Luigi knocks Mario over, then sideways into the target. */
static void cyclone_bros_missed_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_COWER, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_NONE, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        self->state = cyclone_bros_missed_swing;
    }
}

static void cyclone_bros_missed_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_SWING, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_KNOCKBACK_SWING_HANDLE, SPRITE_LUIGI_KNOCKBACK, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->path_start(35);

        self->state = cyclone_bros_missed_push;
    }
}

static void cyclone_bros_missed_push(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        effect_spawn_at(EFFECT_NONE, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX - 10,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL, -1);
            path_set_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_STAGGER, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = cyclone_bros_missed_hit;
    }
}

static void cyclone_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);

        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | (0 << 8) | HIT_PIERCES |
                           HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(0, aimX, aimY, 0, target);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_FALL_FLAT, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = cyclone_bros_missed_recoil;
    }
}

static void cyclone_bros_missed_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->baseZ == 0)
        {
            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
                mario->state = cyclone_bros_missed_return;
        }
        else
        {
            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            {
                path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX - 58,
                             mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);

                mario->arcHeight = mario->baseZ / ONE_PIXEL + 8;
                path_set_jump_speed(mario, 0x500);
            }

            mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = cyclone_bros_missed_fall;
        }
    }
}

static void cyclone_bros_missed_fall(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    s32 whole = mario->dhStep;
    s32 rise = mario->ground;
    if (mario->step_reached_at(DIV(rise << 14, whole)) &&
        (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_FALL_FLAT, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        self->state = cyclone_bros_missed_land;
    }
}

static void cyclone_bros_missed_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = cyclone_bros_missed_return;
    }
}

static void cyclone_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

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

static void cyclone_bros_strike(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_KNOCKBACK_POUND, SPRITE_LUIGI_KNOCKBACK, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(2);

    self->state = cyclone_bros_strike_wait;
}

static void cyclone_bros_strike_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        effect_spawn_at(EFFECT_HIT_BRO, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        play_sound(SE_SOFT_LANDING, -1);
        mario->path_start(24);

        self->state = cyclone_bros_flatten;
    }
}

static void cyclone_bros_flatten(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);

    /* 0x100 is normal size */
    mario->sprite->scaleY = 0x110 - mario->progress / 64;

    if (mario->arrived)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 6, -1);

            u16 peak = 60;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x399);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HAMMER_WAIT, SPRITE_LUIGI_HAMMER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        mario->sprite->scaleY = 0x100;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, CYCLONE_SPIN, SPRITE_MARIO_CYCLONE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        effect_spawn_at(EFFECT_BOUNCE, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        mario->work[PRESS_HITS] = 0;
        mario->work[PRESS_STAGE] = 1;
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = cyclone_bros_wind_up;
    }
}

/* Luigi's jump onto the flat Mario. Each press of A counts, but the turns it winds up get ever more expensive
 * and end at 3, 6 or 9 by the level of the attack. */
static void cyclone_bros_wind_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pressEnd;
    s32 result;
    s32 limit;
    s32 firstMark;
    s32 secondMark;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = 0;
    pressEnd = PATH_END;
    path_step(luigi);

    if (luigi->posZ < luigi->baseZ && luigi->posZ / ONE_PIXEL < 16)
        mario->sprite->scaleY = DIV(luigi->posZ, 16);

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(0))
        {
            body_speed_slow(mario, luigi, target, 40);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* The window before a run of presses: the first one only counts as a hit, and the button stays on the screen */
        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 22, 0, BUTTON_MASH);
            if (gSys.keys[1].pressed & A_BUTTON)
                (luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12));
        }

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(pressEnd))
            {
                gWorld->pressDone |= A_BUTTON;

                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(mario);
            }
            else if (luigi->progress <= pressEnd)
            {
                if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
                {
                    gWorld->pressDone |= A_BUTTON;

                    if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                    {
                        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                        body_speed_slow(mario, luigi, target, 100);

                        bros_undim_background();
                        hero_hide_button(mario);
                    }
                }
            }
        }
    }

    result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result == TIMING_HIT)
    {
        mario->work[PRESS_HITS]++;
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

        if (gWorld->brosLevel == 0)
        {
            limit = 3 - DIV(60, mario->work[PRESS_HITS] + 20);
            if (limit > 3)
                limit = 3;

            firstMark = DIV(3, 3);
            secondMark = DIV(3 * 2 + 2, 3);
        }
        else if (gWorld->brosLevel == 1)
        {
            limit = 10 - DIV(200, mario->work[PRESS_HITS] + 20);
            if (limit > 6)
                limit = 6;

            firstMark = DIV(6, 3);
            secondMark = DIV(6 * 2 + 2, 3);
        }
        else
        {
            limit = 13 - DIV(260, mario->work[PRESS_HITS] + 20);
            if (limit > 9)
                limit = 9;

            firstMark = DIV(9, 3);
            secondMark = DIV(9 * 2 + 2, 3);
        }

        if (mario->work[PRESS_STAGE] < limit + 1)
        {
            mario->work[PRESS_STAGE]++;
            battle_word_show(WORD_GOOD, mario, 22, -24);
            if (mario->work[PRESS_STAGE] == firstMark + 1)
            {
                effect_spawn_at(EFFECT_BOUNCE, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                                mario->posZ / ONE_PIXEL, mario);
                if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
                {
                    sprite_set_action(mario, CYCLONE_SPIN_FAST, SPRITE_MARIO_CYCLONE, 0);
                    mario->sprite->endMode = ANIM_LOOP;
                }
            }

            if (mario->work[PRESS_STAGE] == secondMark + 1)
            {
                effect_spawn_at(EFFECT_BOUNCE, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                                mario->posZ / ONE_PIXEL, mario);
                if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
                {
                    sprite_set_action(mario, CYCLONE_SPIN_FASTEST, SPRITE_MARIO_CYCLONE, 0);
                    mario->sprite->endMode = ANIM_LOOP;
                }
            }
        }
    }

    if (luigi->arrived)
    {
        body_speed_slow(mario, luigi, target, 100);

        bros_undim_background();
        hero_hide_button(mario);
        luigi->posZ = mario->posZ - ((0x100 - mario->sprite->scaleY) << 4);
        sprite_set_action(luigi, mario->sprite->anim, SPRITE_LUIGI_CYCLONE, mario->sprite->frame);

        luigi->sprite->endMode = ANIM_LOOP;
        self->state = cyclone_bros_unroll;
    }
}

static void cyclone_bros_unroll(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->scaleY < 0x100)
    {
        mario->sprite->scaleY += 0x10;
        luigi->posZ += ONE_PIXEL; /* 1 pixel */

        if (mario->sprite->scaleY > 0x100)
        {
            mario->sprite->scaleY = 0x100;
            luigi->posZ = 0;
        }
    }
    else
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
            path_set_accel(mario, 0, 0x33);
        }

        play_sound(SE_QUAKE, -1);
        self->state = cyclone_bros_spin;
    }
}

/* The flight to the target and the hit. When no other enemy can be attacked, or the turns are over, the
 * target stays up even without HP. */
static void cyclone_bros_spin(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *other;
    s32 first;
    s32 last;
    s32 i;

    path_accel_step(mario);

    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ;
    if (!mario->arrived)
    {
        mario->dx = mario->baseX - mario->posX;
        mario->dy = mario->baseY - mario->posY;
    }

    if (!mario->arrived)
        return;

    effect_spawn_at(EFFECT_BOUNCE, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL, mario->posZ / ONE_PIXEL,
                    mario);
    mario->work[PRESS_STAGE]--;

    if (gWorld->brosLevel == 0)
    {
        first = DIV(3, 3);
        last = DIV(3 * 2 + 2, 3);
    }
    else if (gWorld->brosLevel == 1)
    {
        first = DIV(10, 3);
        last = DIV(10 * 2 + 2, 3);
    }
    else
    {
        first = DIV(13, 3);
        last = DIV(13 * 2 + 2, 3);
    }

    if (mario->work[PRESS_STAGE] == last)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, CYCLONE_SPIN_FAST, SPRITE_MARIO_CYCLONE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        sprite_set_action(luigi, mario->sprite->anim, SAME_SPRITE, 0);
    }

    if (mario->work[PRESS_STAGE] == first)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, CYCLONE_SPIN, SPRITE_MARIO_CYCLONE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        sprite_set_action(luigi, mario->sprite->anim, SAME_SPRITE, 0);
    }

    play_sound(SE_BUMP, -1);
    i = 0;
    while (1)
    {
        other = &gWorld->slots[i]->body;
        if (other != target && other->side == SIDE_ENEMY && !other->part->untargetable)
            break;

        if (++i >= 6)
        {
            target->part->staysUp = 1;
            break;
        }
    }

    if (mario->work[PRESS_STAGE] <= 0)
        target->part->staysUp = 1;

    battle_word_show(WORD_GREAT, luigi, 0, -48);

    mario->statusArg = 0;
    mario->statusExtra = 0x100;

    bro_attack_hit(mario, target, 0, 0,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | (1 << 8) | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
    mario->count++;

    if (target->part->hp > 0 || target->part->staysUp)
    {
        switch (self->sprite->anim)
        {
        case 0:

        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_GREAT_HIT, aimX, aimY, 0, target);
        }

        break;
        case 1:

        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_GREAT_HIT_2, aimX, aimY, 0, target);
        }

        break;
        case 2:

        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_GREAT_HIT_3, aimX, aimY, 0, target);
        }

        break;
        default:

            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(0, aimX, aimY, 0, target);

            break;
        }

        if (target->part->staysUp && target->part->hp <= 0)
            mario->work[PRESS_STAGE] = 0;
    }

    if (mario->work[PRESS_STAGE] <= 0)
    {
        mario->work[PRESS_STAGE] = 0;
        mario->dx = -gSqrt((mario->dx / 64) * mario->dx + mario->dy * (mario->dy / 64)) * 8;
        mario->dy = 0;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, CYCLONE_SPIN_SLOW, SPRITE_MARIO_CYCLONE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, CYCLONE_SPIN_SLOW, SPRITE_LUIGI_CYCLONE, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = cyclone_bros_slow_down;
    }
    else
    {
        mario->work[PRESS_HITS] = 40;
        mario->work[1] = cyclone_bros_target_keys(luigi);
        if (mario->work[1] != 0)
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        self->state = cyclone_bros_pick_next;
    }
}

/* They drift back from the hit, slower and slower, while the D-pad picks the next target. */
static void cyclone_bros_pick_next(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->work[1] != 0)
        hero_show_button(luigi, mario->work[1], 0, -48, BUTTON_TAP);

    mario->dx = mario->dx * 230 / 256;
    mario->dy = mario->dy * 230 / 256;
    mario->posX += mario->dx;
    luigi->posX = mario->posX;
    mario->posY += mario->dy;
    luigi->posY = mario->posY;

    if (mario->work[1] != 0)
    {
        cyclone_bros_pick_target(luigi);

        if ((gSys.keys[1].held & (A_BUTTON | B_BUTTON | DPAD_ANY)) != 0)
        {
            mario->work[1] = 0;
            if (mario->target != luigi->target)
                mario->target = luigi->target;

            hero_hide_button(luigi);
            bros_undim_background();
        }
    }

    if (mario->work[0] > 0)
    {
        mario->work[0]--;
    }
    else
    {
        hero_hide_button(luigi);
        bros_undim_background();
        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = cyclone_bros_unroll;
    }
}

static void cyclone_bros_slow_down(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 stopX = mario->baseX + 60 * ONE_PIXEL;
    s32 pull = (target->baseX - stopX) * 25 / 256;

    mario->dx = mario->dx * 230 / 256;
    if (pull < mario->dx)
        mario->dx = (mario->dx + pull) / 2;
    mario->posX += mario->dx;
    luigi->posX = mario->posX;

    if (mario->dx >= -256)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, CYCLONE_STOP, SPRITE_MARIO_CYCLONE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_HAMMER_SLOW_DOWN, SPRITE_LUIGI_HAMMER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(14);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = cyclone_bros_dizzy;
    }
}

/* Both are dizzy; in the advanced form B starts the last blow. */
static void cyclone_bros_dizzy(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = 0;
    pressEnd = PATH_END;
    path_advance_flagged(luigi);

    if (gWorld->advance != ADVANCE_NONE)
    {
        if (luigi->progress < pressEnd)
            luigi->arrived = 0;

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(pressStart))
            {
                body_speed_slow(mario, luigi, target, 20);

                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            if (luigi->step_in_window(pressStart, pressEnd))
            {
                hero_show_button(luigi, PRESS_KEY_B_OR_BOTH, -24, -48, BUTTON_TAP);
                if (gSys.keys[1].pressed & B_BUTTON)
                {
                    battle_word_show(WORD_ADVANCE, luigi, -43, -40);
                    hero_hide_button(luigi);
                    gWorld->pressDone |= B_BUTTON;

                    if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                    {
                        body_speed_slow(mario, luigi, target, 100);

                        bros_undim_background();
                    }
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
                }
            }

            if (luigi->timing >> 12 == TIMING_PENDING)
            {
                if (luigi->step_reached(pressEnd))
                {
                    gWorld->pressDone |= PRESS_KEY_B_OR_BOTH;

                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                }
                else if (luigi->progress <= pressEnd)
                {
                    if ((gSys.keys[1].pressed & PRESS_KEY_B_OR_BOTH) ||
                        (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
                    {
                        gWorld->pressDone |= PRESS_KEY_B_OR_BOTH;

                        if ((gWorld->pressOpen & ~PRESS_KEY_B_OR_BOTH) == 0)
                        {
                            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                            body_speed_slow(mario, luigi, target, 100);

                            bros_undim_background();
                            hero_hide_button(luigi);
                            battle_word_show(WORD_MISS, luigi, -43, -40);
                        }
                    }
                }
            }
        }

        s32 result = luigi->timing >> 12;

        if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
        {
            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = cyclone_adv_start;
            self->state(self);

            return;
        }
    }

    if (luigi->arrived)
    {
        target->part->staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);

        mario->path_start(10);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            mario->state = cyclone_bros_mario_drop;

        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX - 50,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY + 20, 0, -1);

            u16 peak = 40;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x500);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = cyclone_bros_luigi_fall;
    }
}

static void cyclone_bros_luigi_fall(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)) &&
        (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY))
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_LAND, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_FALL_FLAT, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        self->state = cyclone_bros_luigi_return;
    }
}

static void cyclone_bros_luigi_return(struct Actor *self)
{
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
    }
}

static void cyclone_bros_mario_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX - 30,
                         mario->baseY / ONE_PIXEL + mario->ofsY - 10, 0, -1);

            u16 peak = 36;

            mario->arcHeight = peak;
            path_set_jump_speed(mario, 0x480);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, CYCLONE_SPIN, SPRITE_MARIO_CYCLONE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = cyclone_bros_mario_land;
    }
}

static void cyclone_bros_mario_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, CYCLONE_STRETCH, SPRITE_MARIO_CYCLONE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = cyclone_bros_mario_return;
    }
}

static void cyclone_bros_mario_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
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

/* Moves self's target to the nearest enemy in the direction held on the D-pad; without a target, any
 * enemy. */
static void cyclone_bros_pick_target(struct Actor *self)
{
    struct Actor *target = self->target;
    s32 along;
    s32 across;
    s32 fromX;
    s32 fromY;
    s32 bestScore;
    s32 slot;

    if (target == NULL || target->side != SIDE_ENEMY)
    {
        u32 seen = 0;
        s32 k;

        for (k = 0; k < 6; k++)
        {
            struct Actor *cand = &gWorld->slots[k]->body;

            if (cand->side == SIDE_ENEMY && !cand->part->untargetable)
            {
                seen++;
                if (rand_below(seen, mt19937_next()) == 0)
                    self->target = cand;
            }
        }
    }
    else
    {
        if ((gSys.keys[1].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) == 0)
            return;

        fromX = target->baseX / ONE_PIXEL + target->part->setup->ofsX;
        fromY = target->baseY / ONE_PIXEL + target->part->setup->ofsY;
        bestScore = S32_MAX;
        for (slot = 0; slot <= 5; slot++)
        {
            struct ActorPart *obj = gWorld->slots[slot];
            s32 dpad = gSys.keys[1].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN);

            switch (dpad)
            {
            case DPAD_UP:
                along = fromY - (obj->body.baseY / ONE_PIXEL + obj->setup->ofsY);
                across = obj->body.baseX / ONE_PIXEL + obj->setup->ofsX - fromX;
                break;

            case DPAD_DOWN:
                along = obj->body.baseY / ONE_PIXEL + obj->setup->ofsY - fromY;
                across = obj->body.baseX / ONE_PIXEL + obj->setup->ofsX - fromX;
                break;

            case DPAD_LEFT:
                along = fromX - (obj->body.baseX / ONE_PIXEL + obj->setup->ofsX);
                across = obj->body.baseY / ONE_PIXEL + obj->setup->ofsY - fromY;
                break;

            case DPAD_RIGHT:
                along = obj->body.baseX / ONE_PIXEL + obj->setup->ofsX - fromX;
                across = obj->body.baseY / ONE_PIXEL + obj->setup->ofsY - fromY;
                break;
            }

            if (!obj->untargetable && obj->body.side == SIDE_ENEMY)
            {
                s32 score = along * along + across * across;

                if (along > 0)
                {
                    score = DIV(score, along);
                    if (bestScore > score)
                    {
                        bestScore = score;
                        self->target = &obj->body;
                    }
                }
            }
        }
    }
}

/* The D-pad keys that lead from self's target to another enemy */
static u32 cyclone_bros_target_keys(struct Actor *self)
{
    u32 keys = 0;
    struct Actor *best = self->target;
    s32 fromX = best->baseX / ONE_PIXEL + best->part->setup->ofsX;
    s32 fromY = best->baseY / ONE_PIXEL + best->part->setup->ofsY;
    s32 bestScore;

    bestScore = S32_MAX;
    best = self->target;
    for (s32 i = 0; i < 6; i++)
    {
        struct ActorPart *cand = gWorld->slots[i];
        s32 ahead = fromY - (cand->body.baseY / ONE_PIXEL + cand->setup->ofsY);
        s32 side = cand->body.baseX / ONE_PIXEL + cand->setup->ofsX - fromX;
        s32 score;

        if (cand->untargetable)
            continue;
        if (cand->body.side != SIDE_ENEMY)
            continue;

        score = ahead * ahead + side * side;
        if (ahead <= 0)
            continue;

        score = DIV(score, ahead);
        if (bestScore <= score)
            continue;

        bestScore = score;
        best = &cand->body;
    }

    if (best != self->target)
        keys |= DPAD_UP;

    bestScore = S32_MAX;
    best = self->target;
    for (s32 i = 0; i < 6; i++)
    {
        struct ActorPart *cand = gWorld->slots[i];
        s32 ahead = cand->body.baseY / ONE_PIXEL + cand->setup->ofsY - fromY;
        s32 side = cand->body.baseX / ONE_PIXEL + cand->setup->ofsX - fromX;
        s32 score;

        if (cand->untargetable)
            continue;
        if (cand->body.side != SIDE_ENEMY)
            continue;

        score = ahead * ahead + side * side;
        if (ahead <= 0)
            continue;

        score = DIV(score, ahead);
        if (bestScore <= score)
            continue;

        bestScore = score;
        best = &cand->body;
    }

    if (best != self->target)
        keys |= DPAD_DOWN;

    bestScore = S32_MAX;
    best = self->target;
    for (s32 i = 0; i < 6; i++)
    {
        struct ActorPart *cand = gWorld->slots[i];
        s32 ahead = fromX - (cand->body.baseX / ONE_PIXEL + cand->setup->ofsX);
        s32 side = cand->body.baseY / ONE_PIXEL + cand->setup->ofsY - fromY;
        s32 score;

        if (cand->untargetable)
            continue;
        if (cand->body.side != SIDE_ENEMY)
            continue;

        score = ahead * ahead + side * side;
        if (ahead <= 0)
            continue;

        score = DIV(score, ahead);
        if (bestScore <= score)
            continue;

        bestScore = score;
        best = &cand->body;
    }

    if (best != self->target)
        keys |= DPAD_LEFT;

    bestScore = S32_MAX;
    best = self->target;
    for (s32 i = 0; i < 6; i++)
    {
        struct ActorPart *cand = gWorld->slots[i];
        s32 ahead = cand->body.baseX / ONE_PIXEL + cand->setup->ofsX - fromX;
        s32 side = cand->body.baseY / ONE_PIXEL + cand->setup->ofsY - fromY;
        s32 score;

        if (cand->untargetable)
            continue;
        if (cand->body.side != SIDE_ENEMY)
            continue;

        score = ahead * ahead + side * side;
        if (ahead <= 0)
            continue;

        score = DIV(score, ahead);
        if (bestScore <= score)
            continue;

        bestScore = score;
        best = &cand->body;
    }

    if (best != self->target)
        keys |= DPAD_RIGHT;

    return keys;
}

static void cyclone_adv_start(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    mario->drawDepth = luigi->drawDepth - 8;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, CYCLONE_LIFT, SPRITE_MARIO_CYCLONE, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, CYCLONE_LIFT, SPRITE_LUIGI_CYCLONE, 0);
        luigi->sprite->endMode = ANIM_LOOP;
    }

    self->state = cyclone_adv_get_ready;
}

static void cyclone_adv_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_WIND_UP, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, CYCLONE_HOLD_UP, SPRITE_MARIO_CYCLONE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, CYCLONE_HOLD_UP, SPRITE_LUIGI_CYCLONE, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(10);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = cyclone_adv_swing;
    }
}

static void cyclone_adv_swing(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = 0;
    pressEnd = PATH_END;
    path_advance_flagged(luigi);

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, -28, -12, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, -40, -24);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (luigi->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, -40, -24);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = cyclone_adv_good_swing;
        self->state(self);

        return;
    }

    if (luigi->arrived)
    {
        play_sound(SE_MISS, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, CYCLONE_POUND_BREAK, SPRITE_MARIO_CYCLONE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, CYCLONE_POUND_BREAK, SPRITE_LUIGI_CYCLONE, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->path_start(16);

        self->state = cyclone_adv_weak_hit;
    }
}

static void cyclone_adv_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_HIT, -1);
        target->part->staysUp = 0;

        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | (2 << 8) | HIT_AS_HAMMER |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_PUFF_RING_HIT, aimX, aimY, 16, target);
        }

        luigi->path_start(20);

        self->state = cyclone_adv_weak_return;
    }
}

static void cyclone_adv_weak_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->arrived)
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

static void cyclone_adv_good_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, CYCLONE_POUND, SPRITE_MARIO_CYCLONE, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, CYCLONE_POUND, SPRITE_LUIGI_CYCLONE, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(8);

    self->state = cyclone_adv_good_hit;
}

static void cyclone_adv_good_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    u32 effectId;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_BUMP, -1);
        target->part->staysUp = 0;
        luigi->statusArg = 80;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | (3 << 8) | HIT_AS_HAMMER |
                           HIT_PIERCES | HIT_REACHES | HIT_DOWNS | HIT_POPUP_ON_BODY);
        luigi->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 x = target->baseX / ONE_PIXEL + target->ofsX;
            s32 y = target->baseY / ONE_PIXEL + target->ofsY;
            u32 kind = target->part->tmpl->status >> 4;

            effectId = EFFECT_GREAT_HIT_LAST;
            if (kind == 0)
                effectId -= EFFECT_GREAT_HIT_LAST - EFFECT_GREAT_HIT_3;
            effect_spawn_at(effectId, x, y, 0, target);
        }

        luigi->path_start(20);

        self->state = cyclone_adv_good_return;
    }
}

static void cyclone_adv_good_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->arrived)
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
