/* Thunder Bros. (gLuigiBrosAttacks[6]): Luigi charges himself (B), jumps off Mario's head at the target (B)
 * and strikes; with a press at the right time he rises above the enemies and strikes them all. When the
 * charge fails, both get the shock. A during the jump starts the advanced form (thunder_adv_*): Mario steps
 * aside and bats the glowing Luigi at the target with his hammer (A). When Luigi strikes it in time (B) it
 * is blown off its place, else he slides through under it and only tosses it up. Luigi's child is the
 * spark, later the glow around him. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "struct/sound_ids.h"
#include "system/interwork_glue.h"
#include "math/mt19937.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/thunder_bros.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

static void thunder_bros_line_up(Actor *self);
static void thunder_bros_luigi_back(Actor *obj);
static void thunder_bros_wait_mario(Actor *self);
static void thunder_bros_spark(Actor *self);
static void thunder_bros_charge(Actor *self);
static void thunder_bros_missed_touch(Actor *self);
static void thunder_bros_missed_hit(Actor *self);
static void thunder_bros_missed_return(Actor *self);

static void thunder_bros_glow(Actor *self);
static void thunder_bros_jump_on_mario(Actor *self);
static void thunder_bros_mario_fall(Actor *self);
static void thunder_bros_mario_bounce(Actor *self);
static void thunder_bros_weak_hit(Actor *self);
static void thunder_bros_weak_hop(Actor *self);
static void thunder_bros_weak_return(Actor *self);
static void thunder_bros_high_jump(Actor *self);

static void thunder_bros_high_rise(Actor *self);
static void thunder_bros_fizzled_hit(Actor *self);
static void thunder_bros_fizzled_return(Actor *self);
static void thunder_bros_strike(Actor *self);
static void thunder_bros_strike_wait(Actor *self);
static void thunder_bros_strike_all(Actor *self);
static void thunder_bros_strike_fall(Actor *self);
static void thunder_bros_strike_return(Actor *self);

static void thunder_adv_start(Actor *self);
static void thunder_adv_luigi_lands(Actor *obj);
static void thunder_adv_wait_mario(Actor *self);
static void thunder_adv_swing(Actor *self);
static void thunder_adv_weak_start(Actor *self);
static void thunder_adv_weak_hit(Actor *self);
static void thunder_adv_weak_wait(Actor *self);
static void thunder_adv_weak_return(Actor *self);

static void thunder_adv_bat(Actor *self);
static void thunder_adv_bat_wait(Actor *self);
static void thunder_adv_launch(Actor *self);
static void thunder_adv_fly(Actor *self);
static void thunder_adv_toss_rise(Actor *self);
static void thunder_adv_toss_fly(Actor *self);
static void thunder_adv_toss_return(Actor *self);

static void thunder_adv_enemy_tossed(Actor *self);
static void thunder_adv_tossed_land(Actor *self);
static void thunder_adv_blast(Actor *self);
static void thunder_adv_blast_hop(Actor *self);
static void thunder_adv_blast_land(Actor *self);
static void thunder_adv_blast_return(Actor *self);
static void thunder_adv_enemy_blasted(Actor *self);
static void thunder_adv_blasted_land(Actor *self);

/* ==========================================================================
 * Starting the thunder move
 * ========================================================================== */

/* Starts a bros move with thunder_bros_line_up. */
bool thunder_bros_start(Actor *self)
{
    BroStats *stats = hero_stats(self);

    self->part->damageScale = stats->jumpScale;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    luigi->target = target;

    mario->target = target;
    mario->attack = luigi->attack = self->attack;
    target->savedState = NULL;
    luigi->savedState = NULL;
    mario->savedState = NULL;

    target->motionSpeed = Q8(1.0);
    luigi->motionSpeed = Q8(1.0);
    mario->motionSpeed = Q8(1.0);
    self->state = thunder_bros_line_up;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

/* Mario and Luigi walk to their places for the thunder move. */
static void thunder_bros_line_up(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    gWorld->brosMove = BROS_THUNDER;

    /* the level of the advanced form, from what Luigi knows of it */
    gWorld->advance =
        (gParty->bros[PARTY_LUIGI].hintHand & 1) + (gParty->bros[PARTY_LUIGI].advancedHand & 1) * 2;
    play_sound(SE_BRO_HURRY, -1);

    /* Mario walks to his place on the screen */
    if (IN_PLAY(mario))
    {
        mario->set_end_on_screen(64, 110, 0);
        path_set_speed(mario, Q8(2.0));
    }

    HERO_WALK(mario);
    mario->walk_to_end();

    /* Luigi walks to his place too */
    if (IN_PLAY(luigi))
    {
        luigi->set_end_on_screen(30, 110, 0);
        path_set_speed(luigi, Q8(2.0));
    }

    HERO_WALK(luigi);
    self->state = thunder_bros_luigi_back;
}

static void thunder_bros_luigi_back(Actor *obj)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        HERO_STAND_STILL(luigi);
        obj->state = thunder_bros_wait_mario;
    }
}

static void thunder_bros_wait_mario(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == NULL)
    {
        luigi->path_start(16);
        self->state = thunder_bros_spark;
    }
}

/* ==========================================================================
 * Charging the lightning in Luigi's hand
 * ========================================================================== */

/* Luigi reaches his place and his hand starts to spark. */
static void thunder_bros_spark(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    /* when Luigi is in place, the spark appears in his hand */
    if (luigi->arrived)
    {
        play_sound(SE_THUNDER_SPARK, -1);
        HERO_PLAY(luigi, HAND_RAISE, SPRITE_LUIGI_HAND, ANIM_HOLD_LAST);

        /* the spark sits in Luigi's hand */
        Actor *spawned = actor_spawn_child(luigi, SPRITE_SPARK, NULL);
        spawned->ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth - 3;
        spawned->noShadow = 1;
        spawned->pos.x += 18 * ONE_PIXEL;
        spawned->pos.z += 14 * ONE_PIXEL;

        /* rays flash around the spark */
        spawned = actor_spawn_child(spawned, 0, NULL);
        sprite_set_action(spawned, ONLY_ACTION, SPRITE_SPARK_RAYS, 0);
        spawned->pos.z += 16 * ONE_PIXEL;
        spawned->sprite->endMode = ANIM_LOOP;
        spawned->ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth + 2;
        spawned->noShadow = 1;

        /* Luigi goes on along his way: the charge begins */
        luigi->path_start(120);
        luigi->timing &= 0xFFF;
        self->state = thunder_bros_charge;
    }
}

/* Luigi rubs his hand until it is full of lightning. B in time charges it, too early or too late he shocks
 * himself. */
static void thunder_bros_charge(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressStart = PATH_END;
    s32 pressEnd = PATH_END;

    /* B counts from 26 steps before the end of his way; the slow motion starts 4 steps earlier */
    path_advance_flagged(luigi);
    s32 perFrame = luigi->motionStart;
    s32 slowStart = pressStart + perFrame * -30;
    pressStart += perFrame * -26;
    s32 goOnFrom = pressStart;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    /* the time for B has come: slow motion, and the button shows */
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 0, -40, BUTTON_TAP);

            /* B in time */
            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_OK, luigi, 0, -60);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        /* no B until the end */
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            /* B too early, or the wrong button */
            if ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 0, -60);
                }
            }
        }
    }

    /* charged: his hand begins to glow */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = thunder_bros_glow;
        self->state(self);
        return;
    }

    if (luigi->step_reached(pressStart))
    {
        play_sound(SE_THUNDER_READY, -1);
        HERO_PLAY(luigi->child, HAND_LIGHT_FULL, SPRITE_SPARK, ANIM_HOLD_LAST);
    }

    /* missed: the spark is gone, he gets the shock and staggers to Mario */
    if (luigi->timing >> 12 == TIMING_MISSED)
        luigi->arrived = 1;
    if (!luigi->arrived)
        return;

    /* the spark and its rays go away and the bolt goes off */
    actor_release(luigi->child->child);
    actor_release(luigi->child);
    play_sound(SE_THUNDER_BOLT, -1);

    HERO_PLAY(luigi, LUIGI_HAND_REACH_OVER, SPRITE_LUIGI_HAND, ANIM_HOLD_LAST);
    HERO_GO_TO(luigi, mario->aim_x() - 20, mario->aim_y(), 0, Q8(2.0));
    self->state = thunder_bros_missed_touch;
}

/* Luigi has shocked himself and staggers into Mario, then both into the target. */
static void thunder_bros_missed_touch(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    if (luigi->arrived)
    {
        HERO_PLAY(mario, MARIO_THUNDER_SHOCKED, SPRITE_MARIO_THUNDER, ANIM_LOOP);
        HERO_PLAY(luigi, LUIGI_HAND_SHOCK, SPRITE_LUIGI_HAND, ANIM_LOOP);
        HERO_GO_TO(luigi, target->aim_x() - 10, target->aim_y(), 0, Q8(2.0));
        self->state = thunder_bros_missed_hit;
    }
}

/* Mario is carried along with Luigi; when they arrive, the thunder hit lands on the target. */
static void thunder_bros_missed_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);
    mario->pos.x += luigi->pos.x - luigi->baseX;
    mario->pos.y += luigi->pos.y - luigi->baseY;
    mario->pos.z += luigi->pos.z - luigi->baseZ;

    if (luigi->arrived)
    {
        play_sound(SE_HIT, -1);
        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);

        /* the thunder hit goes into the target */
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(THUNDER_HIT_MISSED) | HIT_THUNDER |
                           HIT_PIERCES | HIT_POPUP_ON_GROUND);
        luigi->pos.count++;

        /* the flash shows only while the target is still there */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_THUNDER_HIT, target->aim_x(), target->aim_y(), 0, target);
        }

        /* Luigi steps back on his path */
        luigi->path_start(16);
        self->state = thunder_bros_missed_return;
    }
}

static void thunder_bros_missed_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void thunder_bros_glow(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    actor_release(luigi->child->child);
    luigi->child->pos.x = luigi->pos.x;
    luigi->child->pos.y = luigi->pos.y;
    luigi->child->pos.z = luigi->pos.z;
    HERO_PLAY(luigi, LUIGI_THUNDER_GLOW, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_GLOW, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    self->state = thunder_bros_jump_on_mario;
}

/* ==========================================================================
 * Luigi jumps on Mario and bounces off
 * ========================================================================== */

/* Luigi jumps up onto Mario once his step-up animation has ended. */
static void thunder_bros_jump_on_mario(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        /* the jump starts */
        play_sound(SE_BRO_JUMP, -1);
        HERO_PLAY(luigi, LUIGI_THUNDER_STEP_UP, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_STEP_UP, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        /* the jump goes over Mario */
        if (IN_PLAY(luigi))
        {
            path_set_end(luigi, mario->aim_x(), mario->aim_y(), mario->aim_z() - 12, -1);
            luigi->jump_over(mario, 32);
            path_set_jump_speed(luigi, Q8(4.0));
        }

        luigi->timing &= 0xFFF;
        self->state = thunder_bros_mario_fall;
    }
}

/* Until Luigi comes down on Mario, A starts the advanced form. */
static void thunder_bros_mario_fall(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;

    /* Luigi falls, and his glow follows him */
    path_step(luigi);
    luigi->child->pos.x = luigi->pos.x;
    luigi->child->pos.y = luigi->pos.y;
    luigi->child->pos.z = luigi->pos.z;

    /* the A button window exists only when the advanced form is hinted or known */
    if (gWorld->advance != ADVANCE_NONE)
    {
        s32 pressStart;
        s16 perFrame = luigi->motionStart;

        /* both marks lie 26 frames before the end of the path */
        s32 goOnFrom = pressEnd + perFrame * -26;

        pressStart = pressEnd + perFrame * -26;
        pressEnd -= perFrame * 14;
        if (luigi->progress < pressEnd)
            luigi->arrived = 0;

        /* as long as the press is still open */
        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            /* the slow motion and the dimmed background start */
            if (gWorld->advance != ADVANCE_NONE && luigi->step_reached(goOnFrom))
            {
                body_speed_slow(mario, luigi, target, 30);
                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            /* The window in which Mario's button leads on in the advanced form */
            if (luigi->step_in_window(pressStart, pressEnd))
            {
                /* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else
                 * only a glimpse */
                if (gWorld->advance == ADVANCE_KNOWN)
                    hero_show_button(mario, A_BUTTON, -22, 0, BUTTON_TAP);
                else if (gWorld->advance == ADVANCE_HINT)
                    hero_show_button(mario, BUTTON_IF_LEARNED, -22, 0, BUTTON_TAP);

                /* A in time: the word ADVANCE appears and Luigi is charged */
                if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
                {
                    battle_word_show(WORD_ADVANCE, mario, 8, -40);
                    hero_hide_button(mario);
                    gWorld->pressDone |= A_BUTTON;

                    if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                    {
                        body_speed_slow(mario, luigi, target, 100);
                        bros_undim_background();
                    }

                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_HIT << 12;
                }
            }

            if (luigi->timing >> 12 == TIMING_PENDING)
            {
                /* the window is over without an A press: it is missed */
                if (luigi->step_reached(pressEnd))
                {
                    gWorld->pressDone |= A_BUTTON;
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                    hero_hide_button(mario);
                }
                else if (luigi->progress <= pressEnd)
                {
                    if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                        (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
                    {
                        gWorld->pressDone |= A_BUTTON;

                        if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                        {
                            luigi->timing &= 0xFFF;
                            luigi->timing |= TIMING_MISSED << 12;
                            body_speed_slow(mario, luigi, target, 100);

                            bros_undim_background();
                            hero_hide_button(mario);
                            battle_word_show(WORD_MISS, mario, 8, -40);
                        }
                    }
                }
            }
        }

        /* a press in time: Luigi goes on into the advanced form */
        s32 result = luigi->timing >> 12;
        if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
        {
            luigi->timing &= 0xFFF;
            self->state = thunder_adv_start;
            self->state(self);
            return;
        }

        /* Luigi keeps falling until the end of his path */
        if (!luigi->step_reached(pressEnd))
            return;
    }

    /* no advanced form: the bounce on Mario follows */
    luigi->timing &= 0xFFF;
    self->state = thunder_bros_mario_bounce;
}

/* Luigi bounces off Mario's head, and Mario gets a shock. B in time leads to the high jump; otherwise
 * Luigi jumps on to the target. */
static void thunder_bros_mario_bounce(Actor *self)
{
    s32 pressStart;
    s32 goOnFrom;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;

    path_step(luigi);
    luigi->child->pos.x = luigi->pos.x;
    luigi->child->pos.y = luigi->pos.y;
    luigi->child->pos.z = luigi->pos.z;

    /* the slow motion starts 8 steps before the end; B counts from 4 steps before to 8 steps after */
    s32 perFrame = luigi->motionStart;
    s32 slowStart = pressEnd + perFrame * -8;
    goOnFrom = pressStart = pressEnd + perFrame * -4;
    pressEnd += perFrame * 8;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            /* the B button shows over Luigi */
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            /* B in time: the word GOOD appears and Luigi is charged */
            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 46, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        /* the window is over without B: it is missed */
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            /* B too early, or the wrong button */
            if ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    /* in time: Luigi goes on to the high jump */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = thunder_bros_high_jump;
        self->state(self);
        return;
    }

    /* Luigi comes down on Mario: Mario gets a shock and is pressed down. */
    if (luigi->pos.z < luigi->baseZ && luigi->pos.z < mario->pos.z + mario->ofsZ * ONE_PIXEL)
    {
        if (mario->sprite->scaleY == Q8(1.0))
        {
            HERO_PLAY(luigi, LUIGI_THUNDER_STAND, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

            if (luigi->child != NULL)
            {
                sprite_set_action(luigi->child, LUIGI_THUNDER_STAND, SPRITE_THUNDER_GLOW, 0);
                luigi->child->sprite->endMode = ANIM_LOOP;
            }

            HERO_PLAY(mario, MARIO_THUNDER_SHOCKED, SPRITE_MARIO_THUNDER, ANIM_LOOP);
        }

        mario->sprite->scaleY = DIV(luigi->pos.z, mario->pos.z / ONE_PIXEL + mario->ofsZ);
    }

    /* Luigi has landed: he leaps on toward the target */
    if (luigi->arrived)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_PLAY(luigi, LUIGI_THUNDER_LEAP, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_LEAP, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        luigi->sprite->endMode = ANIM_HOLD_LAST;
        luigi->child->sprite->endMode = ANIM_HOLD_LAST;

        if (IN_PLAY(luigi))
        {
            path_set_end(luigi, target->aim_x() - 16, target->aim_y(), target->aim_z(), -1);
            luigi->jump_over(target, 32);
            path_set_jump_speed(luigi, Q8(5.0));
        }

        self->state = thunder_bros_weak_hit;
    }
}

/* ==========================================================================
 * The weak hit and the high jump
 * ========================================================================== */

/* Mario stands up again while Luigi hits the target with thunder, which lowers its defense. */
static void thunder_bros_weak_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);
    luigi->child->pos.x = luigi->pos.x;
    luigi->child->pos.y = luigi->pos.y;
    luigi->child->pos.z = luigi->pos.z;

    /* Mario stands up again, a little each frame */
    if (mario->sprite->scaleY < Q8(1.0))
    {
        mario->sprite->scaleY += Q8(0.0625);

        if (mario->sprite->scaleY >= Q8(1.0))
        {
            mario->sprite->scaleY = Q8(1.0);
            HERO_STAND_STILL(mario);
        }
    }

    /* Luigi arrives: the thunder hit goes into the target */
    if (luigi->arrived)
    {
        actor_release(luigi->child);
        play_sound(SE_BUMP, -1);
        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(THUNDER_HIT_WEAK) | HIT_THUNDER |
                           HIT_PIERCES | HIT_REACHES | HIT_LOWERS_DEF | HIT_POPUP_ON_BODY);
        luigi->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_THUNDER_HIT, target->aim_x(), target->aim_y(), 0, target);
        }

        /* Luigi dives after the hit */
        HERO_PLAY(luigi, LUIGI_THUNDER_DIVE, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_DIVE, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        self->state = thunder_bros_weak_hop;
    }
}

static void thunder_bros_weak_hop(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_PLAY(luigi, LUIGI_THUNDER_DIVE_OFF, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_DIVE_OFF, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        HERO_JUMP_TO(luigi, luigi->aim_x() - 24, luigi->aim_y(), 0, luigi->baseZ / ONE_PIXEL + 12, Q8(4.0));
        luigi->motionStart = PATH_END / 22;
        self->state = thunder_bros_weak_return;
    }
}

static void thunder_bros_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void thunder_bros_high_jump(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(EFFECT_ON_BRO, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL, self->pos.z / ONE_PIXEL,
                    self);
    HERO_PLAY(luigi, LUIGI_THUNDER_LEAP, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_LEAP, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    luigi->child->sprite->endMode = ANIM_HOLD_LAST;

    if (IN_PLAY(luigi))
    {
        luigi->set_end_on_screen(160, 115, 85);
        luigi->set_peak(92);
        path_set_jump_speed(luigi, Q8(4.2));
    }

    luigi->timing &= 0xFFF;
    self->state = thunder_bros_high_rise;
}

/* Luigi hovers in the air over the target. B in time makes him strike; too late he rises and falls down
 * again. */
static void thunder_bros_high_rise(Actor *self)
{
    s32 pressStart;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);
    luigi->child->pos.x = luigi->pos.x;
    luigi->child->pos.y = luigi->pos.y;
    luigi->child->pos.z = luigi->pos.z;

    if (mario->sprite->scaleY < Q8(1.0))
    {
        mario->sprite->scaleY += Q8(0.0625);

        if (mario->sprite->scaleY >= Q8(1.0))
        {
            mario->sprite->scaleY = Q8(1.0);
            HERO_STAND_STILL(mario);
        }
    }

    /* the slow motion starts 9 steps before the end; B counts from 6 steps before the end to 10 after */
    s32 perFrame = luigi->motionStart;
    s32 slowStart = -(perFrame * 9) + PATH_END;
    s32 goOnFrom = PATH_END + perFrame * -6;
    pressStart = goOnFrom;
    s32 pressEnd = perFrame * 10 + PATH_END;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* the B button shows over Luigi */
        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            /* B in time: the word GREAT appears and Luigi is charged */
            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 46, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            /* B too early, or the wrong button */
            if ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    /* in time: Luigi strikes from the air */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = thunder_bros_strike;
        self->state(self);
        return;
    }

    /* Luigi starts to hover */
    if (luigi->step_reached(pressStart))
    {
        HERO_PLAY(luigi, LUIGI_THUNDER_HOVER, SPRITE_LUIGI_THUNDER, ANIM_LOOP);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_HOVER, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }
    }

    /* the window is over: Luigi rises, then falls to the ground */
    if (luigi->arrived)
    {
        play_sound(SE_CLASH, -1);
        HERO_PLAY(luigi, LUIGI_THUNDER_RISE, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_RISE, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        if (IN_PLAY(luigi))
        {
            path_set_end(luigi, luigi->aim_x(), luigi->aim_y(), 0, -1);
            path_set_accel(luigi, 0, Q8(1.0));
        }

        self->state = thunder_bros_fizzled_hit;
    }
}

/* Too late: Luigi falls to the ground, which still hits all enemies, only weaker. */
static void thunder_bros_fizzled_hit(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_accel_step(luigi);
    luigi->child->pos.x = luigi->pos.x;
    luigi->child->pos.y = luigi->pos.y;
    luigi->child->pos.z = luigi->pos.z;

    /* when Luigi lands: the bolt sounds, the spark is released and he is shocked */
    if (luigi->arrived)
    {
        play_sound(SE_THUNDER_BOLT, -1);
        actor_release(luigi->child);
        HERO_PLAY(luigi, LUIGI_THUNDER_SHOCKED, SPRITE_LUIGI_THUNDER, ANIM_LOOP);

        /* a charge that is still attached glows with him */
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_SHOCKED, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        /* the bolt hits every enemy that can be targeted */
        for (s32 i = 0; i < 6; i++)
        {
            Actor *targetBody = &gWorld->slots[i]->body;

            if (targetBody->side == SIDE_ENEMY && !targetBody->part->untargetable)
            {
                luigi->statusArg = 30;
                luigi->statusExtra = Q8(0.8);
                bro_attack_hit(luigi, targetBody, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(THUNDER_HIT_FIZZLED) |
                                   HIT_THUNDER | HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->pos.count++;

                if (targetBody->part->hp > 0 || targetBody->part->staysUp)
                {
                    effect_spawn_at(EFFECT_THUNDER_HITS_ALL, targetBody->aim_x(), targetBody->aim_y(), 0,
                                    targetBody);
                }
            }
        }

        /* then Luigi starts his way back */
        luigi->path_start(32);
        self->state = thunder_bros_fizzled_return;
    }
}

static void thunder_bros_fizzled_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

/* ==========================================================================
 * The strike on all enemies
 * ========================================================================== */

static void thunder_bros_strike(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_LIGHTNING, -1);
    HERO_PLAY(luigi, LUIGI_THUNDER_THROW, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_THROW, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    actor_release(luigi->child);
    effect_spawn_at(EFFECT_LIGHTNING_DOWN, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                    luigi->pos.z / ONE_PIXEL, luigi);
    self->state = thunder_bros_strike_wait;
}

static void thunder_bros_strike_wait(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(14);
        self->state = thunder_bros_strike_all;
    }
}

/* When Luigi lands his strike, the thunder hits every enemy that can be hit. */
static void thunder_bros_strike_all(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        /* each enemy that can be hit gets the thunder */
        for (s32 i = 0; i < 6; i++)
        {
            Actor *target = &gWorld->slots[i]->body;

            if (target->side == SIDE_ENEMY && !target->part->untargetable)
            {
                luigi->statusArg = 85;
                luigi->statusExtra = Q8(0.75);
                bro_attack_hit(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(THUNDER_HIT_STRIKE_ALL) |
                                   HIT_THUNDER | HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->pos.count++;

                if (target->part->hp > 0 || target->part->staysUp)
                {
                    effect_spawn_at(0, target->aim_x(), target->aim_y(), 0, target);
                }
            }
        }

        HERO_PLAY(luigi, LUIGI_THUNDER_THROW_ON, SPRITE_LUIGI_THUNDER, ANIM_LOOP);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_THROW_ON, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(32);
        self->state = thunder_bros_strike_fall;
    }
}

static void thunder_bros_strike_fall(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_ACT(luigi, HERO_JUMP);
        HERO_JUMP_TO(luigi, luigi->aim_x() - 40, luigi->aim_y(), 0, luigi->baseZ / ONE_PIXEL + 2, Q8(6.0));
        self->state = thunder_bros_strike_return;
    }
}

static void thunder_bros_strike_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

/* ==========================================================================
 * Advanced form: Mario's hammer sends Luigi flying
 * ========================================================================== */

static void thunder_adv_start(Actor *self)
{
    gWorld->advance = ADVANCE_RUNNING;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    HERO_GO_TO(mario, mario->aim_x() - 30, mario->aim_y(), 0, Q8(3.0));

    HERO_WALK(mario);
    mario->sprite->flipX = 0;
    mario->walk_to_end();
    self->state = thunder_adv_luigi_lands;
}

static void thunder_adv_luigi_lands(Actor *obj)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_jump_step(luigi);
    luigi->child->pos.x = luigi->pos.x;
    luigi->child->pos.y = luigi->pos.y;
    luigi->child->pos.z = luigi->pos.z;

    if (luigi->arrived)
        obj->state = thunder_adv_wait_mario;
}

static void thunder_adv_wait_mario(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        play_sound(SE_FALL_FLAT, -1);
        luigi->path_start(32);
        HERO_PLAY(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
        luigi->timing &= 0xFFF;
        self->state = thunder_adv_swing;
    }
}

/* Mario swings his hammer at Luigi. A in time makes the swing good; otherwise Luigi's hit is weak. */
static void thunder_adv_swing(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressStart = PATH_END;

    path_advance_flagged(luigi);
    s32 perFrame = luigi->motionStart;
    s32 slowStart = pressStart + perFrame * -14;
    s32 goOnFrom = pressStart + perFrame * -12;
    pressStart += perFrame * -12;
    s32 pressEnd = PATH_END;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        /* the slow motion starts 14 steps before the end of his way */
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            /* the A button shows over Mario */
            hero_show_button(mario, A_BUTTON, -8, -36, BUTTON_TAP);

            /* A in time: the word GOOD appears, and the swing is good */
            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, 46, -8);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        /* the window is over without A: it is missed */
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (luigi->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 46, -8);
                }
            }
        }
    }

    /* a press in time: Luigi is batted on */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = thunder_adv_bat;
        self->state(self);
        return;
    }

    /* Mario lifts the hammer */
    if (luigi->step_reached(pressStart) && IN_PLAY(mario))
    {
        sprite_set_action(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (!luigi->arrived)
        return;

    /* the swing comes down and Luigi is sent off on his path */
    play_sound(SE_SWING, -1);
    HERO_PLAY(mario, HAMMER_BREAK, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
    luigi->path_start(6);
    self->state = thunder_adv_weak_start;
}

static void thunder_adv_weak_start(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_CLASH, -1);
        HERO_PLAY(luigi, LUIGI_THUNDER_STUMBLE, SPRITE_LUIGI_THUNDER, ANIM_LOOP);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_STUMBLE, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        HERO_GO_TO(luigi, target->aim_x() - 10, target->aim_y(), 0, Q8(3.0));
        self->state = thunder_adv_weak_hit;
    }
}

/* Luigi is sent off by the weak swing, hits the target and falls flat on the ground. */
static void thunder_adv_weak_hit(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);
    luigi->child->pos.x = luigi->pos.x;
    luigi->child->pos.y = luigi->pos.y;
    luigi->child->pos.z = luigi->pos.z;

    /* Luigi reaches the target and hits it */
    if (luigi->arrived)
    {
        play_sound(SE_BUMP, -1);
        actor_release(luigi->child);
        luigi->statusArg = 0;
        luigi->statusExtra = Q8(0.9);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(THUNDER_HIT_ADV_WEAK) |
                           HIT_THUNDER | HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
        luigi->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_THUNDER_HIT, target->aim_x(), target->aim_y(), 0, target);
        }

        HERO_PLAY(luigi, LUIGI_THUNDER_FALL_FLAT, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_FALL_FLAT, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        self->state = thunder_adv_weak_wait;
    }
}

static void thunder_adv_weak_wait(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(16);
        self->state = thunder_adv_weak_return;
    }
}

static void thunder_adv_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void thunder_adv_bat(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(EFFECT_HIT_BRO, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL, self->pos.z / ONE_PIXEL,
                    self);
    HERO_PLAY(mario, HAMMER_STRIKE, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
    HERO_PLAY(luigi, LUIGI_THUNDER_POUNDED_IN, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_POUNDED_IN, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    luigi->child->sprite->endMode = ANIM_HOLD_LAST;
    self->state = thunder_adv_bat_wait;
}

static void thunder_adv_bat_wait(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_STAND_STILL(mario);
        luigi->path_start(10);
        self->state = thunder_adv_launch;
    }
}

/* ==========================================================================
 * Advanced form: Luigi flies under the ground
 * ========================================================================== */

/* Luigi burrows into the ground and heads for the place under the target. */
static void thunder_adv_launch(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_GRIND, -1);
        HERO_PLAY(luigi, LUIGI_THUNDER_IN_GROUND, SPRITE_LUIGI_THUNDER, ANIM_LOOP);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_IN_GROUND, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        if (IN_PLAY(luigi))
        {
            /* his way ends where the target stands on the ground */
            s32 x = target->baseX / ONE_PIXEL;

            x += target->ofsX;
            s32 y = target->baseY / ONE_PIXEL;
            y += target->ofsY;
            path_set_end(luigi, x, y, 0, -1);
            path_set_speed(luigi, Q8(3.0));
        }

        luigi->timing &= 0xFFF;
        self->state = thunder_adv_fly;
    }
}

/* Luigi flies under the ground to the target; B in time makes a blast, otherwise he pops out and tosses
 * the enemy. */
static void thunder_adv_fly(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pressStart = PATH_END;

    path_step(luigi);
    luigi->child->pos.x = luigi->pos.x;
    luigi->child->pos.y = luigi->pos.y;
    luigi->child->pos.z = luigi->pos.z;

    /* the slow motion starts 4 steps before the end; B counts for 10 steps after the end */
    s32 perFrame = luigi->motionStart;
    s32 slowStart = pressEnd + perFrame * -4;
    pressEnd += perFrame * 10;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 25);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            /* B in time: the word GREAT appears and Luigi is charged */
            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 46, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    /* a press in time: Luigi goes on to the blast */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = thunder_adv_blast;
        self->state(self);
        return;
    }

    if (!luigi->arrived)
        return;

    /* Luigi pops out of the ground with the thunder */
    play_sound(SE_THUNDER_BOLT, -1);

    /* an enemy that stands on the ground is tossed up */
    if (target->baseZ == 0 && IN_PLAY(target))
        target->state = thunder_adv_enemy_tossed;

    HERO_PLAY(luigi, LUIGI_THUNDER_POP_OUT_SHOCKED, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_POP_OUT_SHOCKED, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    luigi->path_start(8);
    target->work[PARTNER_JOINED] = 1;
    self->state = thunder_adv_toss_rise;
}

/* ==========================================================================
 * Advanced form: tossing or blasting the enemy
 * ========================================================================== */

/* Luigi rises under the target and tosses it up as soon as he reaches it. */
static void thunder_adv_toss_rise(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(luigi);

    if (target->work[PARTNER_JOINED] != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        IN_PLAY(target))
    {
        target->state = thunder_adv_enemy_tossed;
    }

    if (luigi->arrived)
    {
        HERO_JUMP_TO(luigi, target->aim_x() - 24, target->aim_y(), 0, 32, Q8(6.0));
        HERO_PLAY(luigi, LUIGI_THUNDER_RISE_SHOCKED, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_RISE_SHOCKED, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        self->state = thunder_adv_toss_fly;
    }
}

static void thunder_adv_toss_fly(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);
    luigi->child->pos.x = luigi->pos.x;
    luigi->child->pos.y = luigi->pos.y;
    luigi->child->pos.z = luigi->pos.z;

    if (target->work[PARTNER_JOINED] != 0 && target->baseZ < luigi->pos.z + luigi->ofsZ && IN_PLAY(target))
        target->state = thunder_adv_enemy_tossed;

    if (luigi->arrived)
    {
        play_sound(SE_LANDING, -1);
        HERO_PLAY(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_BACKWARDS, ANIM_HOLD_LAST);
        self->state = thunder_adv_toss_return;
    }
}

static void thunder_adv_toss_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        actor_release(luigi->child);
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

/* The state of the target: it gets the hit and flies back to its place. An enemy that hammers can't hit stays
 * where it is. */
static void thunder_adv_enemy_tossed(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *hitObj = self;

    if (self->part->tmpl->reaction & AVOIDS_HAMMER)
    {
        self->state = NULL;
        return;
    }

    /* the enemy is flagged as tossed and stays up */
    self->part->tossed = 1;
    self->part->staysUp = 1;

    /* the hit that tosses the enemy */
    luigi->statusArg = 70;
    luigi->statusExtra = Q8(0.8);
    bro_attack_hit(luigi, self, 0, 0,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(THUNDER_HIT_ADV_TOSS) | HIT_THUNDER |
                       HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
    luigi->pos.count++;

    if (self->part->hp > 0 || self->part->staysUp)
    {
        effect_spawn_at(EFFECT_THUNDER_HIT, self->aim_x(), self->aim_y(), 0, self);
    }

    self->work[PARTNER_JOINED] = 0;

    /* an enemy made of several parts: its main part flies back */
    if (self->part->link != NULL)
    {
        self->state = NULL;
        ActorPart *root = self->part;
        while (!(root->tmpl->status & IS_MAIN_PART))
            root = root->link;

        self = &root->body;
        root->body.motionSpeed = hitObj->motionSpeed;
    }

    self->target = hitObj;

    /* it flies back to its place */
    if (IN_PLAY(self))
    {
        ActorPart *part = self->part;

        path_set_end(self, part->homeX / ONE_PIXEL, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL, -1);
        self->set_peak(self->part->homeZ / ONE_PIXEL + 48);
        path_set_jump_speed(self, Q8(6.0));
    }

    self->state = thunder_adv_tossed_land;
}

static void thunder_adv_tossed_land(Actor *self)
{
    Actor *target = self->target;

    path_step(self);

    if (self->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        self->state = NULL;
        target->part->staysUp = 0;

        if (target->part->hp == 0)
            enemy_defeat(target);
        else
            target->state = NULL;
    }
}

static void thunder_adv_blast(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    play_sound(SE_LIGHTNING, -1);
    actor_release(luigi->child);
    if (IN_PLAY(target))
        target->state = thunder_adv_enemy_blasted;

    effect_spawn_at(EFFECT_LIGHTNING_UP, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                    luigi->pos.z / ONE_PIXEL, luigi);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    HERO_PLAY(luigi, LUIGI_THUNDER_POP_OUT, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_POP_OUT, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    self->state = thunder_adv_blast_hop;
}

static void thunder_adv_blast_hop(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_PLAY(luigi, LUIGI_THUNDER_JUMP, SPRITE_LUIGI_THUNDER, ANIM_HOLD_LAST);

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_JUMP, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        HERO_JUMP_TO(luigi, luigi->aim_x() - 24, luigi->aim_y(), 0, 48, Q8(6.0));
        self->state = thunder_adv_blast_land;
    }
}

static void thunder_adv_blast_land(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);

        HERO_ACT(luigi, HERO_LAND);
        luigi->sprite->flipX = 1;
        self->state = thunder_adv_blast_return;
    }
}

static void thunder_adv_blast_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

/* The blast hits an enemy with thunder. An enemy that avoids hammers only takes the hit and stays where it
 * is. */
static void thunder_adv_enemy_blasted(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *hitObj = self;

    if (self->part->tmpl->reaction & AVOIDS_HAMMER)
    {
        luigi->statusArg = 72;
        luigi->statusExtra = Q8(0.95);
        bro_attack_hit(luigi, self, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(THUNDER_HIT_ADV_BLAST) |
                           HIT_THUNDER | HIT_PIERCES | HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
        luigi->pos.count++;

        if (self->part->hp > 0 || self->part->staysUp)
        {
            effect_spawn_at(EFFECT_THUNDER_HIT, self->aim_x(), self->aim_y(), 0, self);
        }

        self->state = NULL;
        return;
    }

    /* the enemy stays up while it is hit */
    self->part->staysUp = 1;
    luigi->statusArg = 72;
    luigi->statusExtra = Q8(0.95);
    bro_attack_hit(luigi, self, 0, 0,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(THUNDER_HIT_ADV_BLAST) | HIT_THUNDER |
                       HIT_PIERCES | HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
    luigi->pos.count++;

    if (self->part->hp > 0 || self->part->staysUp)
    {
        effect_spawn_at(EFFECT_THUNDER_HIT, self->aim_x(), self->aim_y(), 0, self);
    }

    if (self->part->link != NULL)
    {
        self->state = NULL;
        ActorPart *walk = self->part;
        while (!(walk->tmpl->status & IS_MAIN_PART))
            walk = walk->link;

        self = &walk->body;
        walk->body.motionSpeed = hitObj->motionSpeed;
    }

    self->target = hitObj;

    /* it flies back to its place in a higher arc */
    if (IN_PLAY(self))
    {
        ActorPart *part = self->part;

        path_set_end(self, part->homeX / ONE_PIXEL, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL, -1);
        self->set_peak(self->part->homeZ / ONE_PIXEL + 64);
        path_set_jump_speed(self, Q8(5.5));
    }

    self->state = thunder_adv_blasted_land;
}

static void thunder_adv_blasted_land(Actor *self)
{
    Actor *target = self->target;

    path_step(self);

    if (self->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        self->state = NULL;
        target->part->staysUp = 0;

        if (target->part->hp == 0)
            enemy_defeat(target);
        else
            target->state = NULL;
    }
}
