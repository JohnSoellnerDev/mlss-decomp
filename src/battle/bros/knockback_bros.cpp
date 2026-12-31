/* Knockback Bros. (gLuigiBrosAttacks[3]): Luigi hammers Mario flat (B), bats him at the target (B), and Mario
 * kicks himself off it (A). A while Mario is flat starts the advanced form, in which Luigi bats him back
 * time and again, in rounds of A and B with ever other windows. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_engine.h"
#include "system/interwork_glue.h"
#include "math/mt19937.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/knockback_bros.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

/* Mario's kicks, for PICK_NEXT_WINDOW */
extern const s8 gKnockbackKickFirst[];

extern const s8 gKnockbackKickRange[];

/* The most rounds of the advanced form at each Bros. level (0: no limit) */
extern const u8 gKnockbackMaxRounds[];

/* Luigi's blows, for PICK_NEXT_WINDOW */
extern const s8 gKnockbackBatFirst[];

extern const s8 gKnockbackBatRange[];

static void knockback_bros_line_up(struct Actor *self);
static void knockback_bros_luigi_arrive(struct Actor *self);
static void knockback_bros_wait_mario(struct Actor *self);
static void knockback_bros_get_ready(struct Actor *self);
static void knockback_bros_raise_hammer(struct Actor *self);
static void knockback_bros_hammer_mario(struct Actor *self);
static void knockback_bros_missed_start(struct Actor *self);
static void knockback_bros_missed_swing(struct Actor *self);
static void knockback_bros_missed_push(struct Actor *self);
static void knockback_bros_missed_hit(struct Actor *self);
static void knockback_bros_missed_recoil(struct Actor *self);
static void knockback_bros_missed_fall(struct Actor *self);
static void knockback_bros_missed_land(struct Actor *self);
static void knockback_bros_missed_return(struct Actor *self);
static void knockback_bros_strike(struct Actor *self);
static void knockback_bros_strike_wait(struct Actor *self);
static void knockback_bros_flatten(struct Actor *self);
static void knockback_bros_draw_back(struct Actor *self);
static void knockback_bros_swing(struct Actor *self);
static void knockback_bros_bat(struct Actor *self);
static void knockback_bros_weak_fly(struct Actor *self);
static void knockback_bros_weak_hit(struct Actor *self);
static void knockback_bros_weak_land(struct Actor *self);
static void knockback_bros_weak_return(struct Actor *self);
static void knockback_adv_start(struct Actor *self);
static void knockback_adv_draw_back(struct Actor *self);
static void knockback_adv_swing(struct Actor *self);
static void knockback_adv_bat(struct Actor *self);
static void knockback_adv_weak_hit(struct Actor *self);
static void knockback_adv_weak_land(struct Actor *self);
static void knockback_adv_weak_return(struct Actor *self);
static void knockback_bros_shoot(struct Actor *self);
static void knockback_bros_fly(struct Actor *self);
static void knockback_bros_fly_on(struct Actor *self);
static void knockback_bros_land(struct Actor *self);
static void knockback_bros_return(struct Actor *self);
static void knockback_adv_shoot(struct Actor *self);
static void knockback_adv_fly(struct Actor *self);
static void knockback_adv_fly_on(struct Actor *self);
static void knockback_adv_short_recoil(struct Actor *self);
static void knockback_adv_short_land(struct Actor *self);
static void knockback_adv_short_return(struct Actor *self);
static void knockback_adv_kick(struct Actor *self);
static void knockback_adv_rebound(struct Actor *self);
static void knockback_adv_bat_back(struct Actor *self);
static void knockback_adv_drop_return(struct Actor *self);
static void knockback_adv_shoot_again(struct Actor *self);
static void knockback_adv_shoot_wait(struct Actor *self);
static void knockback_adv_fly_again(struct Actor *self);
static void knockback_adv_fly_on_again(struct Actor *self);
static void knockback_adv_finish(struct Actor *self);
static void knockback_adv_finish_recoil(struct Actor *self);
static void knockback_adv_finish_land(struct Actor *self);
static void knockback_adv_finish_return(struct Actor *self);

/* The first state of Knockback Bros. */
u32 knockback_bros_start(struct Actor *self)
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
    self->state = knockback_bros_line_up;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void knockback_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_KNOCKBACK;
    gWorld->advance =
        (gParty->bros[PARTY_LUIGI].hintHammer & 1) + (gParty->bros[PARTY_LUIGI].advancedHammer & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_WIND_UP, -1);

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

    self->state = knockback_bros_luigi_arrive;
}

static void knockback_bros_luigi_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
        self->state = knockback_bros_wait_mario;
}

static void knockback_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        luigi->path_start(16);

        self->state = knockback_bros_get_ready;
    }
}

static void knockback_bros_get_ready(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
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

        self->state = knockback_bros_raise_hammer;
    }
}

static void knockback_bros_raise_hammer(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_KNOCKBACK_HOLD, SPRITE_LUIGI_KNOCKBACK, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(20);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_bros_hammer_mario;
    }
}

static void knockback_bros_hammer_mario(struct Actor *self)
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
            body_speed_slow(mario, luigi, target, 20);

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
        self->state = knockback_bros_strike;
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

    self->state = knockback_bros_missed_start;
}

/* Luigi knocks Mario over, then sideways into the target. */
static void knockback_bros_missed_start(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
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
        self->state = knockback_bros_missed_swing;
    }
}

static void knockback_bros_missed_swing(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
    {
        play_sound(SE_SWING, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_KNOCKBACK_SWING_HANDLE, SPRITE_LUIGI_KNOCKBACK, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->path_start(35);

        self->state = knockback_bros_missed_push;
    }
}

static void knockback_bros_missed_push(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        effect_spawn_at(EFFECT_NONE, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX - 10,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
            path_set_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_STAGGER, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = knockback_bros_missed_hit;
    }
}

static void knockback_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);

        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | (0 << 8) | HIT_PIERCES | HIT_REACHES |
                           HIT_POPUP_ON_GROUND);
        mario->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX + 4;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_WEAK_HIT, aimX, aimY, 16, target);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_FALL_FLAT, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = knockback_bros_missed_recoil;
    }
}

static void knockback_bros_missed_recoil(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->animDone)
    {
        if (mario->baseZ == 0)
        {
            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
                mario->state = knockback_bros_missed_return;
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
            self->state = knockback_bros_missed_fall;
        }
    }
}

static void knockback_bros_missed_fall(struct Actor *self)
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
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_FALL_FLAT, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        self->state = knockback_bros_missed_land;
    }
}

static void knockback_bros_missed_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = knockback_bros_missed_return;
    }
}

static void knockback_bros_missed_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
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

static void knockback_bros_strike(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_KNOCKBACK_POUND, SPRITE_LUIGI_KNOCKBACK, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(2);

    self->state = knockback_bros_strike_wait;
}

static void knockback_bros_strike_wait(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_SOFT_LANDING, -1);
        mario->path_start(24);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_bros_flatten;
    }
}

/* Mario shrinks flat; meanwhile A starts the advanced form. */
static void knockback_bros_flatten(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 pressStart;
    s32 full;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    pressStart = 0;
    full = PATH_END;
    path_advance_flagged(mario);
    mario->sprite->scaleY = 0x110 - mario->progress / 64;

    if (gWorld->advance != ADVANCE_NONE)
    {
        if (mario->progress < end)
            mario->arrived = 0;

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (gWorld->advance != ADVANCE_NONE && mario->step_reached(0))
            {
                body_speed_slow(mario, luigi, target, 20);

                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            /* The window in which Mario's button leads on in the advanced form */
            if (mario->step_in_window(pressStart, full))
            {
                /* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else only a glimpse */
                if (gWorld->advance == ADVANCE_KNOWN)
                    hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);
                else if (gWorld->advance == ADVANCE_HINT)
                    hero_show_button(mario, BUTTON_IF_LEARNT, 24, 0, BUTTON_TAP);

                if (gSys.keys[1].pressed & A_BUTTON)
                {
                    battle_word_show(WORD_ADVANCE, mario, 22, 0);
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
                if (mario->step_reached(end))
                {
                    gWorld->pressDone |= A_BUTTON;

                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                }
                else if (mario->progress <= end)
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
                            battle_word_show(WORD_MISS, mario, 22, 0);
                        }
                    }
                }
            }
        }

        s32 result = mario->timing >> 12;

        if (result != TIMING_PENDING && mario->step_in_window(pressStart, full) && result > TIMING_MISSED)
        {
            mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = knockback_adv_start;
            self->state(self);

            return;
        }
    }

    if (!mario->arrived)
        return;

    mario->sprite->scaleY = 0x100;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_KNOCKBACK_FLATTENED, SPRITE_MARIO_KNOCKBACK, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_KNOCKBACK_LIFT, SPRITE_LUIGI_KNOCKBACK, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = knockback_bros_draw_back;
}

static void knockback_bros_draw_back(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_KNOCKBACK_TURN, SPRITE_LUIGI_KNOCKBACK, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = knockback_bros_swing;
    }
}

static void knockback_bros_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_SWING, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_KNOCKBACK_BAT_AGAIN, SPRITE_LUIGI_KNOCKBACK, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->path_start(10);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = knockback_bros_bat;
    }
}

static void knockback_bros_bat(struct Actor *self)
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

    path_advance_flagged(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 8;
    pressEnd += perFrame * 2;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 20, 0, BUTTON_TAP);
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
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 0, -40);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_bros_shoot;
        self->state(self);

        return;
    }

    if (!mario->arrived)
        return;

    play_sound(SE_HAMMER_HIT, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX - 10,
                     target->baseY / ONE_PIXEL + target->ofsY + 3,
                     target->baseZ / ONE_PIXEL + target->ofsZ - 21, -1);

        path_set_height_over(mario, target, -5);
        path_set_jump_speed(mario, 0x600);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = knockback_bros_weak_fly;
}

static void knockback_bros_weak_fly(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = knockback_bros_weak_hit;
    }
}

static void knockback_bros_weak_hit(struct Actor *self)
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
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | (1 << 8) | HIT_PIERCES | HIT_REACHES |
                           HIT_POPUP_ON_BODY);
        mario->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX + 4;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_WEAK_HIT, aimX, aimY, 16, target);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *part = mario->part;

            path_set_end(mario, part->homeX / ONE_PIXEL + 9, part->homeY / ONE_PIXEL + 16,
                         part->homeZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 32;
            path_set_jump_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = knockback_bros_weak_land;
    }
}

static void knockback_bros_weak_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = knockback_bros_weak_return;
    }
}

static void knockback_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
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

static void knockback_adv_start(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    mario->sprite->scaleY = 0x100;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_KNOCKBACK_BOUNCE, SPRITE_MARIO_KNOCKBACK, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_KNOCKBACK_LIFT, SPRITE_LUIGI_KNOCKBACK, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = knockback_adv_draw_back;
}

static void knockback_adv_draw_back(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_KNOCKBACK_TURN, SPRITE_LUIGI_KNOCKBACK, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = knockback_adv_swing;
    }
}

static void knockback_adv_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_SWING, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_KNOCKBACK_BAT_AGAIN, SPRITE_LUIGI_KNOCKBACK, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->path_start(10);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = knockback_adv_bat;
    }
}

static void knockback_adv_bat(struct Actor *self)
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

    path_advance_flagged(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 8;
    pressEnd += perFrame * 2;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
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
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 0, -40);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_adv_shoot;
        self->state(self);

        return;
    }

    if (!mario->arrived)
        return;

    play_sound(SE_HAMMER_HIT, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX - 10,
                     target->baseY / ONE_PIXEL + target->ofsY + 3,
                     target->baseZ / ONE_PIXEL + target->ofsZ - 21, -1);
        path_set_speed(mario, 0x600);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    self->state = knockback_adv_weak_hit;
}

static void knockback_adv_weak_hit(struct Actor *self)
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
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | (1 << 8) | HIT_PIERCES | HIT_REACHES |
                           HIT_POPUP_ON_BODY);
        mario->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX + 6;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_WEAK_HIT_2, aimX, aimY, 20, target);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *part = mario->part;

            path_set_end(mario, part->homeX / ONE_PIXEL + 9, part->homeY / ONE_PIXEL + 16,
                         part->homeZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 32;
            path_set_jump_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = knockback_adv_weak_land;
    }
}

static void knockback_adv_weak_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = knockback_adv_weak_return;
    }
}

static void knockback_adv_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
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

static void knockback_bros_shoot(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    effect_spawn_at(EFFECT_HIT_BRO, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                    mario->posZ / ONE_PIXEL + 8, mario);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX - 10,
                     target->baseY / ONE_PIXEL + target->ofsY + 3,
                     target->baseZ / ONE_PIXEL + target->ofsZ - 21, -1);

        path_set_height_over(mario, target, 12);
        path_set_jump_speed(mario, 0x600);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = knockback_bros_fly;
}

/* The press can already come while Mario still unrolls ... */
static void knockback_bros_fly(struct Actor *self)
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

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 6;
    pressEnd += perFrame * 4;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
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
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY) |
                  (3 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY) |
                  (2 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }

        contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GREAT_HIT_2, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_2, mario->posX / ONE_PIXEL + 4, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL + 20, target);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        mario->arrived = 1;
    }

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_bros_fly_on;
    }
}

/* ... or in the rest of the flight. */
static void knockback_bros_fly_on(struct Actor *self)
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

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 6;
    pressEnd += perFrame * 4;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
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
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY) |
                  (3 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY) |
                  (2 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }

        contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GREAT_HIT_2, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_2, mario->posX / ONE_PIXEL + 4, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL + 20, target);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        mario->arrived = 1;
    }

    if (mario->step_reached(PATH_END))
        play_sound(SE_BUMP, -1);

    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *part = mario->part;

            path_set_end(mario, part->homeX / ONE_PIXEL + 9, part->homeY / ONE_PIXEL + 16,
                         part->homeZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 32;
            path_set_jump_speed(mario, 0x400);
        }

        self->state = knockback_bros_land;
    }
}

static void knockback_bros_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = knockback_bros_return;
    }
}

static void knockback_bros_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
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

/* A random number between two of the bounds, whichever of them is the lower one. */
static s32 rand_between_bounds(const s8 *bounds, s32 a, s32 b)
{
    s32 start;

    if (bounds[a] < bounds[b])
        start = bounds[a] + rand_below(bounds[b] - bounds[a], mt19937_next());
    else
        start = bounds[b] + rand_below(bounds[a] - bounds[b], mt19937_next());

    return start;
}

static void knockback_adv_shoot(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;

    /* When the button of the next round has to be pressed (dy: from this frame on, dh: up to this one): fixed for the
     * first rounds, random after */
    s32 round = mario->timing & 0xFFF;

    if (round < 4)
    {
        mario->dy = gKnockbackKickFirst[round * 2];
        mario->dh = gKnockbackKickFirst[(mario->timing & 0xFFF) * 2 + 1];
    }
    else
    {
        const s8 *bounds = gKnockbackKickRange;

        marioPart->body.dy = rand_between_bounds(bounds, 0, 2);
        mario->dh = rand_between_bounds(bounds, 1, 3);
    }

    effect_spawn_at(EFFECT_HIT_BRO, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                    mario->posZ / ONE_PIXEL + 8, mario);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX - 10,
                     target->baseY / ONE_PIXEL + target->ofsY + 3,
                     target->baseZ / ONE_PIXEL + target->ofsZ - 21, -1);
        path_set_speed(mario, 0x600);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = knockback_adv_fly;
}

static void knockback_adv_fly(struct Actor *self)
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

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, 20, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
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
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_adv_kick;
        self->state(self);

        return;
    }

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_adv_fly_on;
    }
}

static void knockback_adv_fly_on(struct Actor *self)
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

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    pathEnd = PATH_END;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, 20, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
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
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_adv_kick;
        self->state(self);

        return;
    }

    if (mario->step_reached(PATH_END))
        play_sound(SE_BUMP, -1);

    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);

        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | (4 << 8) | HIT_PIERCES | HIT_REACHES |
                           HIT_POPUP_ON_BODY);
        mario->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX + 6;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_WEAK_HIT_3, aimX, aimY, 20, target);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_TUCK, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = knockback_adv_short_recoil;
    }
}

static void knockback_adv_short_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *part = mario->part;

            path_set_end(mario, part->homeX / ONE_PIXEL + 9, part->homeY / ONE_PIXEL + 16,
                         part->homeZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 32;
            path_set_jump_speed(mario, 0x400);
        }

        self->state = knockback_adv_short_land;
    }
}

static void knockback_adv_short_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = knockback_adv_short_return;
    }
}

static void knockback_adv_short_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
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

/* Mario kicks himself off the target; picks the window for Luigi's next blow. */
static void knockback_adv_kick(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;

    target->part->staysUp = 1;
    mario->timing++;

    do
    {
        s32 round = mario->timing & 0xFFF;

        if (round < 5)
        {
            mario->dy = gKnockbackBatFirst[round * 2];
            mario->dh = gKnockbackBatFirst[(mario->timing & 0xFFF) * 2 + 1];
        }
        else
        {
            const s8 *bounds = gKnockbackBatRange;

            marioPart->body.dy = rand_between_bounds(bounds, 0, 2);
            mario->dh = rand_between_bounds(bounds, 1, 3);
        }
    } while (0);

    mario->statusArg = 0;
    mario->statusExtra = 0x100;

    bro_attack_hit(mario, target, 0, 0,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | (5 << 8) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_BODY);
    mario->count++;

    if (target->part->hp > 0 || target->part->staysUp)
    {
        s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
        s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

        effect_spawn_at(EFFECT_GREAT_HIT_3, aimX, aimY, 0, target);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_KNOCKBACK_TUCK, SPRITE_MARIO_KNOCKBACK, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = knockback_adv_rebound;
}

/* Back to Luigi, unless these were the most rounds this Bros. level allows (0: no end) */
static void knockback_adv_rebound(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    s32 limit;

    if (mario->sprite->animDone)
    {
        limit = gKnockbackMaxRounds[gWorld->brosLevel];
        if (limit != 0 && limit <= (mario->timing & 0xFFF))
        {
            if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
                self->state = knockback_adv_finish;
        }
        else
        {
            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            {
                struct ActorPart *part = mario->part;

                path_set_end(mario, part->homeX / ONE_PIXEL + 9, part->homeY / ONE_PIXEL + 16,
                             part->homeZ / ONE_PIXEL, -1);

                mario->arcHeight = mario->baseZ / ONE_PIXEL + 32;
                path_set_jump_speed(mario, 0x400);
            }

            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            {
                sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
                mario->sprite->endMode = ANIM_LOOP;
            }

            mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = knockback_adv_bat_back;
        }
    }
}

static void knockback_adv_bat_back(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 oldMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;

    path_step(mario);
    oldMode = (mario->timing >> 12) & 0xF;
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 20;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    pathEnd = PATH_END;

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (((mario->timing >> 12) & 0xF) == 0)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, -24, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 0, -40);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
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
                gWorld->pressDone |= B_BUTTON;

                mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(luigi);
            }
            else if (mario->progress <= pressEnd)
            {
                if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
                {
                    gWorld->pressDone |= B_BUTTON;

                    if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                    {
                        mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                        body_speed_slow(mario, luigi, target, 100);

                        bros_undim_background();
                        hero_hide_button(luigi);
                        battle_word_show(WORD_MISS, luigi, 0, -40);
                    }
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_adv_shoot_again;
        self->state(self);

        return;
    }

    if (mario->timing >> 12 == TIMING_MISSED && mario->timing >> 12 != oldMode &&
        mario->progress < pressEnd && (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY))
    {
        sprite_set_action(luigi, LUIGI_KNOCKBACK_LOSE_HAMMER, SPRITE_LUIGI_KNOCKBACK, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (mario->arrived)
    {
        play_sound(SE_BALL_LOST, -1);
        target->part->staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);

        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->path_start(47);

        self->state = knockback_adv_drop_return;
    }
}

static void knockback_adv_drop_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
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

static void knockback_adv_shoot_again(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    s32 round = mario->timing & 0xFFF;

    if (round < 4)
    {
        mario->dy = gKnockbackKickFirst[round * 2];
        mario->dh = gKnockbackKickFirst[(mario->timing & 0xFFF) * 2 + 1];
    }
    else
    {
        const s8 *bounds = gKnockbackKickRange;

        marioPart->body.dy = rand_between_bounds(bounds, 0, 2);
        mario->dh = rand_between_bounds(bounds, 1, 3);
    }

    effect_spawn_at(EFFECT_HIT_BRO, mario->posX / ONE_PIXEL - 4, mario->posY / ONE_PIXEL,
                    mario->posZ / ONE_PIXEL, mario);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_KNOCKBACK_BAT, SPRITE_LUIGI_KNOCKBACK, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(4);

    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

    self->state = knockback_adv_shoot_wait;
}

static void knockback_adv_shoot_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    path_step(mario);

    if (luigi->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX - 10,
                         target->baseY / ONE_PIXEL + target->ofsY + 3,
                         target->baseZ / ONE_PIXEL + target->ofsZ - 21, -1);
            path_set_speed(mario, 0x600);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_adv_fly_again;
    }
}

static void knockback_adv_fly_again(struct Actor *self)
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

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 12;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, 20, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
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
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_adv_kick;
        self->state(self);

        return;
    }

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_adv_fly_on_again;
    }
}

static void knockback_adv_fly_on_again(struct Actor *self)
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

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 12;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, 20, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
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
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = knockback_adv_kick;
        self->state(self);

        return;
    }

    if (mario->arrived)
    {
        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | (4 << 8) | HIT_PIERCES | HIT_REACHES |
                           HIT_POPUP_ON_BODY);
        mario->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX + 4;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_WEAK_HIT_3, aimX, aimY, 24, target);
        }

        self->state = knockback_adv_finish;
    }
}

static void knockback_adv_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    target->part->staysUp = 0;
    if (target->part->hp == 0)
        enemy_defeat(target);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_KNOCKBACK_TUCK, SPRITE_MARIO_KNOCKBACK, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = knockback_adv_finish_recoil;
}

static void knockback_adv_finish_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *part = mario->part;

            path_set_end(mario, part->homeX / ONE_PIXEL + 9, part->homeY / ONE_PIXEL + 16,
                         part->homeZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 32;
            path_set_jump_speed(mario, 0x400);
        }

        self->state = knockback_adv_finish_land;
    }
}

static void knockback_adv_finish_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = knockback_adv_finish_return;
    }
}

static void knockback_adv_finish_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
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
