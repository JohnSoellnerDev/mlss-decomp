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
#include "system/interwork_glue.h"
#include "math/mt19937.h"
#include "battle/bros/hero_moves.h"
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

static void thunder_bros_line_up(struct Actor *self);
static void thunder_bros_luigi_back(struct Actor *obj);
static void thunder_bros_wait_mario(struct Actor *self);
static void thunder_bros_spark(struct Actor *self);
static void thunder_bros_charge(struct Actor *self);
static void thunder_bros_missed_touch(struct Actor *self);
static void thunder_bros_missed_hit(struct Actor *self);
static void thunder_bros_missed_return(struct Actor *self);
static void thunder_bros_glow(struct Actor *self);
static void thunder_bros_jump_on_mario(struct Actor *self);
static void thunder_bros_mario_fall(struct Actor *self);
static void thunder_bros_mario_bounce(struct Actor *self);
static void thunder_bros_weak_hit(struct Actor *self);
static void thunder_bros_weak_hop(struct Actor *self);
static void thunder_bros_weak_return(struct Actor *self);
static void thunder_bros_high_jump(struct Actor *self);
static void thunder_bros_high_rise(struct Actor *self);
static void thunder_bros_fizzled_hit(struct Actor *self);
static void thunder_bros_fizzled_return(struct Actor *self);
static void thunder_bros_strike(struct Actor *self);
static void thunder_bros_strike_wait(struct Actor *self);
static void thunder_bros_strike_all(struct Actor *self);
static void thunder_bros_strike_fall(struct Actor *self);
static void thunder_bros_strike_return(struct Actor *self);
static void thunder_adv_start(struct Actor *self);
static void thunder_adv_luigi_lands(struct Actor *obj);
static void thunder_adv_wait_mario(struct Actor *self);
static void thunder_adv_swing(struct Actor *self);
static void thunder_adv_weak_start(struct Actor *self);
static void thunder_adv_weak_hit(struct Actor *self);
static void thunder_adv_weak_wait(struct Actor *self);
static void thunder_adv_weak_return(struct Actor *self);
static void thunder_adv_bat(struct Actor *self);
static void thunder_adv_bat_wait(struct Actor *self);
static void thunder_adv_launch(struct Actor *self);
static void thunder_adv_fly(struct Actor *self);
static void thunder_adv_toss_rise(struct Actor *self);
static void thunder_adv_toss_fly(struct Actor *self);
static void thunder_adv_toss_return(struct Actor *self);
static void thunder_adv_enemy_tossed(struct Actor *self);
static void thunder_adv_tossed_land(struct Actor *self);
static void thunder_adv_blast(struct Actor *self);
static void thunder_adv_blast_hop(struct Actor *self);
static void thunder_adv_blast_land(struct Actor *self);
static void thunder_adv_blast_return(struct Actor *self);
static void thunder_adv_enemy_blasted(struct Actor *self);
static void thunder_adv_blasted_land(struct Actor *self);

/* Starts a bros move with thunder_bros_line_up. */
u32 thunder_bros_start(struct Actor *self)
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
    self->state = thunder_bros_line_up;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void thunder_bros_line_up(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    gWorld->brosMove = BROS_THUNDER;
    gWorld->advance =
        (gParty->bros[PARTY_LUIGI].hintHand & 1) + (gParty->bros[PARTY_LUIGI].advancedHand & 1) * 2;
    play_sound(SE_BRO_HURRY, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end_on_screen(mario, 64, 110, 0);
        path_set_speed(mario, 0x200);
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
        path_set_end_on_screen(luigi, 30, 110, 0);
        path_set_speed(luigi, 0x200);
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

    self->state = thunder_bros_luigi_back;
}

static void thunder_bros_luigi_back(struct Actor *obj)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STAND, OWN_SPRITE, 0);
            luigi->sprite->flipX = 0;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        obj->state = thunder_bros_wait_mario;
    }
}

static void thunder_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == NULL)
    {
        luigi->path_start(16);

        self->state = thunder_bros_spark;
    }
}

static void thunder_bros_spark(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *spawned;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_THUNDER_SPARK, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HAND_RAISE, SPRITE_LUIGI_HAND, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        spawned = actor_spawn_child(luigi, SPRITE_SPARK, NULL);
        spawned->ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth - 3;
        spawned->noShadow = 1;
        spawned->posX += 18 * ONE_PIXEL;
        spawned->posZ += 14 * ONE_PIXEL;

        spawned = actor_spawn_child(spawned, 0, NULL);
        sprite_set_action(spawned, ONLY_ACTION, SPRITE_SPARK_RAYS, 0);
        spawned->posZ += 16 * ONE_PIXEL;
        spawned->sprite->endMode = ANIM_LOOP;
        spawned->ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth + 2;
        spawned->noShadow = 1;

        luigi->path_start(120);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = thunder_bros_charge;
    }
}

static void thunder_bros_charge(struct Actor *self)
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

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;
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
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_OK, luigi, 0, -60);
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
                    battle_word_show(WORD_MISS, luigi, 0, -60);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = thunder_bros_glow;
        self->state(self);

        return;
    }

    if (luigi->step_reached(pressStart))
    {
        play_sound(SE_THUNDER_READY, -1);
        if (luigi->child->side == SIDE_HERO || luigi->child->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi->child, HAND_LIGHT_FULL, SPRITE_SPARK, 0);
            luigi->child->sprite->endMode = ANIM_HOLD_LAST;
        }
    }

    if (luigi->timing >> 12 == TIMING_MISSED)
        luigi->arrived = 1;

    if (!luigi->arrived)
        return;

    actor_release(luigi->child->child);
    actor_release(luigi->child);
    play_sound(SE_THUNDER_BOLT, -1);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_HAND_REACH_OVER, SPRITE_LUIGI_HAND, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end(luigi, mario->baseX / ONE_PIXEL + mario->ofsX - 20,
                     mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);
        path_set_speed(luigi, 0x200);
    }

    self->state = thunder_bros_missed_touch;
}

/* Luigi has shocked himself and staggers into Mario, then both into the target. */
static void thunder_bros_missed_touch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_THUNDER_SHOCKED, SPRITE_MARIO_THUNDER, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_HAND_SHOCK, SPRITE_LUIGI_HAND, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX - 10,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
            path_set_speed(luigi, 0x200);
        }

        self->state = thunder_bros_missed_hit;
    }
}

static void thunder_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->posX += luigi->posX - luigi->baseX;
    mario->posY += luigi->posY - luigi->baseY;
    mario->posZ += luigi->posZ - luigi->baseZ;

    if (luigi->arrived)
    {
        play_sound(SE_HIT, -1);

        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | (0 << 8) | HIT_THUNDER | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        luigi->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_THUNDER_HIT, aimX, aimY, 0, target);
        }

        luigi->path_start(16);

        self->state = thunder_bros_missed_return;
    }
}

static void thunder_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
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

static void thunder_bros_glow(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    actor_release(luigi->child->child);

    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_THUNDER_GLOW, SPRITE_LUIGI_THUNDER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_GLOW, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    self->state = thunder_bros_jump_on_mario;
}

static void thunder_bros_jump_on_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_STEP_UP, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_STEP_UP, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, mario->baseZ / ONE_PIXEL + mario->ofsZ - 12,
                         -1);
            path_set_height_over(luigi, mario, 32);
            path_set_jump_speed(luigi, 0x400);
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = thunder_bros_mario_fall;
    }
}

/* Until Luigi comes down on Mario, A starts the advanced form. */
static void thunder_bros_mario_fall(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s16 perFrame;
    s32 pressStart;
    s32 goOnFrom;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(luigi);

    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;

    if (gWorld->advance != ADVANCE_NONE)
    {
        perFrame = luigi->motionStart;

        /* both marks lie 26 frames before the end of the path */
        goOnFrom = pressEnd + perFrame * -26;
        pressStart = pressEnd + perFrame * -26;
        pressEnd -= perFrame * 14;

        if (luigi->progress < pressEnd)
            luigi->arrived = 0;

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (gWorld->advance != ADVANCE_NONE && luigi->step_reached(goOnFrom))
            {
                body_speed_slow(mario, luigi, target, 30);

                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            /* The window in which Mario's button leads on in the advanced form */
            if (luigi->step_in_window(pressStart, pressEnd))
            {
                /* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else only a glimpse */
                if (gWorld->advance == ADVANCE_KNOWN)
                    hero_show_button(mario, A_BUTTON, -22, 0, BUTTON_TAP);
                else if (gWorld->advance == ADVANCE_HINT)
                    hero_show_button(mario, BUTTON_IF_LEARNT, -22, 0, BUTTON_TAP);

                if (gSys.keys[1].pressed & A_BUTTON)
                {
                    battle_word_show(WORD_ADVANCE, mario, 8, -40);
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
                            battle_word_show(WORD_MISS, mario, 8, -40);
                        }
                    }
                }
            }
        }

        s32 result = luigi->timing >> 12;

        if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
        {
            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = thunder_adv_start;
            self->state(self);

            return;
        }

        if (!luigi->step_reached(pressEnd))
            return;
    }

    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = thunder_bros_mario_bounce;
}

static void thunder_bros_mario_bounce(struct Actor *self)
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

    child->posX = luigi->posX;
    child->posY = luigi->posY;
    child->posZ = luigi->posZ;
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 8;
    pressStart = pressEnd - perFrame * 4;
    goOnFrom = pressEnd - perFrame * 4;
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
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 46, 0);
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
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = thunder_bros_high_jump;
        self->state(self);

        return;
    }

    if (luigi->posZ < luigi->baseZ && luigi->posZ < mario->posZ + mario->ofsZ * ONE_PIXEL)
    {
        if (mario->sprite->scaleY == 0x100)
        {
            if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
            {
                sprite_set_action(luigi, LUIGI_THUNDER_STAND, SPRITE_LUIGI_THUNDER, 0);
                luigi->sprite->endMode = ANIM_HOLD_LAST;
            }

            if (luigi->child != NULL)
            {
                sprite_set_action(luigi->child, LUIGI_THUNDER_STAND, SPRITE_THUNDER_GLOW, 0);
                luigi->child->sprite->endMode = ANIM_LOOP;
            }

            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            {
                sprite_set_action(mario, MARIO_THUNDER_SHOCKED, SPRITE_MARIO_THUNDER, 0);
                mario->sprite->endMode = ANIM_LOOP;
            }
        }

        mario->sprite->scaleY = DIV(luigi->posZ, mario->posZ / ONE_PIXEL + mario->ofsZ);
    }

    if (luigi->arrived)
    {
        play_sound(SE_BRO_JUMP, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_LEAP, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_LEAP, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        luigi->sprite->endMode = ANIM_HOLD_LAST;
        luigi->child->sprite->endMode = ANIM_HOLD_LAST;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX - 16,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ,
                         -1);

            path_set_height_over(luigi, target, 32);
            path_set_jump_speed(luigi, 0x500);
        }

        self->state = thunder_bros_weak_hit;
    }
}

static void thunder_bros_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);

    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;

    if (mario->sprite->scaleY < 0x100)
    {
        mario->sprite->scaleY += 0x10;
        if (mario->sprite->scaleY >= 0x100)
        {
            mario->sprite->scaleY = 0x100;

            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            {
                sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
                mario->sprite->flipX = 0;
                mario->sprite->endMode = ANIM_LOOP;
            }
        }
    }

    if (luigi->arrived)
    {
        actor_release(luigi->child);
        play_sound(SE_BUMP, -1);

        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | (1 << 8) | HIT_THUNDER | HIT_PIERCES |
                           HIT_REACHES | HIT_LOWERS_DEF | HIT_POPUP_ON_BODY);
        luigi->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_THUNDER_HIT, aimX, aimY, 0, target);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_DIVE, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_DIVE, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        self->state = thunder_bros_weak_hop;
    }
}

static void thunder_bros_weak_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_DIVE_OFF, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_DIVE_OFF, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX - 24,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 12;
            path_set_jump_speed(luigi, 0x400);
        }

        luigi->motionStart = PATH_END / 22;
        self->state = thunder_bros_weak_return;
    }
}

static void thunder_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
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

static void thunder_bros_high_jump(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(EFFECT_ON_BRO, self->posX / ONE_PIXEL, self->posY / ONE_PIXEL, self->posZ / ONE_PIXEL,
                    self);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_THUNDER_LEAP, SPRITE_LUIGI_THUNDER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_LEAP, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    luigi->child->sprite->endMode = ANIM_HOLD_LAST;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end_on_screen(luigi, 160, 115, 85);

        u16 peak = 92;

        luigi->arcHeight = peak;
        path_set_jump_speed(luigi, 0x433);
    }

    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = thunder_bros_high_rise;
}

static void thunder_bros_high_rise(struct Actor *self)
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

    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;

    if (mario->sprite->scaleY < 0x100)
    {
        mario->sprite->scaleY += 0x10;
        if (mario->sprite->scaleY >= 0x100)
        {
            mario->sprite->scaleY = 0x100;

            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            {
                sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
                mario->sprite->flipX = 0;
                mario->sprite->endMode = ANIM_LOOP;
            }
        }
    }

    perFrame = luigi->motionStart;
    slowStart = -(perFrame * 9) + PATH_END;
    goOnFrom = PATH_END - perFrame * 6;
    pressStart = goOnFrom;
    pressEnd = perFrame * 10 + PATH_END;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 46, 0);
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
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = thunder_bros_strike;
        self->state(self);

        return;
    }

    if (luigi->step_reached(pressStart))
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_HOVER, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_HOVER, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }
    }

    if (luigi->arrived)
    {
        play_sound(SE_CLASH, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_RISE, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_RISE, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);
            path_set_accel(luigi, 0, 0x100);
        }

        self->state = thunder_bros_fizzled_hit;
    }
}

/* Too late: Luigi falls to the ground, which still hits all enemies, only weaker. */
static void thunder_bros_fizzled_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 i;

    path_accel_step(luigi);

    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    if (luigi->arrived)
    {
        play_sound(SE_THUNDER_BOLT, -1);
        actor_release(luigi->child);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_SHOCKED, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_SHOCKED, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        for (i = 0; i < 6; i++)
        {
            struct Actor *targetBody = &gWorld->slots[i]->body;

            if (targetBody->side == SIDE_ENEMY && !targetBody->part->untargetable)
            {
                luigi->statusArg = 30;
                luigi->statusExtra = 0xCC;

                bro_attack_hit(luigi, targetBody, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | (2 << 8) | HIT_THUNDER | HIT_PIERCES |
                                   HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->count++;
                if (targetBody->part->hp > 0 || targetBody->part->staysUp)
                {
                    s32 aimX = targetBody->baseX / ONE_PIXEL + targetBody->ofsX;
                    s32 aimY = targetBody->baseY / ONE_PIXEL + targetBody->ofsY;

                    effect_spawn_at(EFFECT_THUNDER_HITS_ALL, aimX, aimY, 0, targetBody);
                }
            }
        }

        luigi->path_start(32);

        self->state = thunder_bros_fizzled_return;
    }
}

static void thunder_bros_fizzled_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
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

static void thunder_bros_strike(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_LIGHTNING, -1);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_THUNDER_THROW, SPRITE_LUIGI_THUNDER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_THROW, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    actor_release(luigi->child);
    effect_spawn_at(EFFECT_LIGHTNING_DOWN, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                    luigi->posZ / ONE_PIXEL, luigi);

    self->state = thunder_bros_strike_wait;
}

static void thunder_bros_strike_wait(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(14);

        self->state = thunder_bros_strike_all;
    }
}

static void thunder_bros_strike_all(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;
    s32 i;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        for (i = 0; i < 6; i++)
        {
            target = &gWorld->slots[i]->body;
            if (target->side == SIDE_ENEMY && !target->part->untargetable)
            {
                luigi->statusArg = 85;
                luigi->statusExtra = 0xC0;

                bro_attack_hit(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | (3 << 8) | HIT_THUNDER | HIT_PIERCES |
                                   HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->count++;
                if (target->part->hp > 0 || target->part->staysUp)
                {
                    s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
                    s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

                    effect_spawn_at(0, aimX, aimY, 0, target);
                }
            }
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_THROW_ON, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_THROW_ON, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(32);

        self->state = thunder_bros_strike_fall;
    }
}

static void thunder_bros_strike_fall(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX - 40,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 2;
            path_set_jump_speed(luigi, 0x600);
        }

        self->state = thunder_bros_strike_return;
    }
}

static void thunder_bros_strike_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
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

static void thunder_adv_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX - 30,
                     mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);
        path_set_speed(mario, 0x300);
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

    mario->sprite->flipX = 0;
    mario->walk_to_end();

    self->state = thunder_adv_luigi_lands;
}

static void thunder_adv_luigi_lands(struct Actor *obj)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_jump_step(luigi);
    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;

    if (luigi->arrived)
        obj->state = thunder_adv_wait_mario;
}

static void thunder_adv_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        play_sound(SE_FALL_FLAT, -1);
        luigi->path_start(32);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = thunder_adv_swing;
    }
}

static void thunder_adv_swing(struct Actor *self)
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

    path_advance_flagged(luigi);
    perFrame = luigi->motionStart;
    slowStart = pressStart - perFrame * 14;
    goOnFrom = pressStart + perFrame * -12;
    pressStart += perFrame * -12;
    pressEnd = PATH_END;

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
            hero_show_button(mario, A_BUTTON, -8, -36, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, 46, -8);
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
                    battle_word_show(WORD_MISS, mario, 46, -8);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = thunder_adv_bat;
        self->state(self);

        return;
    }

    if (luigi->step_reached(pressStart) && (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
    {
        sprite_set_action(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (!luigi->arrived)
        return;

    play_sound(SE_SWING, -1);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HAMMER_BREAK, SPRITE_MARIO_HAMMER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(6);

    self->state = thunder_adv_weak_start;
}

static void thunder_adv_weak_start(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_CLASH, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_STUMBLE, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_STUMBLE, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX - 10,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
            path_set_speed(luigi, 0x300);
        }

        self->state = thunder_adv_weak_hit;
    }
}

static void thunder_adv_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);

    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    if (luigi->arrived)
    {
        play_sound(SE_BUMP, -1);
        actor_release(luigi->child);
        luigi->statusArg = 0;
        luigi->statusExtra = 0xE6;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | (4 << 8) | HIT_THUNDER | HIT_PIERCES |
                           HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
        luigi->count++;
        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_THUNDER_HIT, aimX, aimY, 0, target);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_FALL_FLAT, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_FALL_FLAT, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        self->state = thunder_adv_weak_wait;
    }
}

static void thunder_adv_weak_wait(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(16);

        self->state = thunder_adv_weak_return;
    }
}

static void thunder_adv_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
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

static void thunder_adv_bat(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(EFFECT_HIT_BRO, self->posX / ONE_PIXEL, self->posY / ONE_PIXEL, self->posZ / ONE_PIXEL,
                    self);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HAMMER_STRIKE, SPRITE_MARIO_HAMMER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_THUNDER_POUNDED_IN, SPRITE_LUIGI_THUNDER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_POUNDED_IN, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    luigi->child->sprite->endMode = ANIM_HOLD_LAST;
    self->state = thunder_adv_bat_wait;
}

static void thunder_adv_bat_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(10);

        self->state = thunder_adv_launch;
    }
}

static void thunder_adv_launch(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 x;
    s32 y;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_BURROW, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_IN_GROUND, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_IN_GROUND, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            x = target->baseX / ONE_PIXEL;
            x += target->ofsX;
            y = target->baseY / ONE_PIXEL;
            y += target->ofsY;

            path_set_end(luigi, x, y, 0, -1);
            path_set_speed(luigi, 0x300);
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = thunder_adv_fly;
    }
}

static void thunder_adv_fly(struct Actor *self)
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

    child->posX = luigi->posX;
    child->posY = luigi->posY;
    child->posZ = luigi->posZ;
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 4;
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
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 46, 0);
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
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = thunder_adv_blast;
        self->state(self);

        return;
    }

    if (!luigi->arrived)
        return;

    play_sound(SE_THUNDER_BOLT, -1);
    if (target->baseZ == 0 && (target->side == SIDE_HERO || target->side == SIDE_ENEMY))
        target->state = thunder_adv_enemy_tossed;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_THUNDER_POP_OUT_SHOCKED, SPRITE_LUIGI_THUNDER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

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

/* Luigi rises under the target and tosses it up as soon as he reaches it. */
static void thunder_adv_toss_rise(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (target->work[PARTNER_JOINED] != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        (target->side == SIDE_HERO || target->side == SIDE_ENEMY))
    {
        target->state = thunder_adv_enemy_tossed;
    }

    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX - 24,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
            luigi->arcHeight = 32;
            path_set_jump_speed(luigi, 0x600);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_RISE_SHOCKED, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_RISE_SHOCKED, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        self->state = thunder_adv_toss_fly;
    }
}

static void thunder_adv_toss_fly(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);

    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    if (target->work[PARTNER_JOINED] != 0 && target->baseZ < luigi->posZ + luigi->ofsZ &&
        (target->side == SIDE_HERO || target->side == SIDE_ENEMY))
        target->state = thunder_adv_enemy_tossed;

    if (luigi->arrived)
    {
        play_sound(SE_LANDING, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_BACKWARDS, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = thunder_adv_toss_return;
    }
}

static void thunder_adv_toss_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s16 *facing;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
    {
        actor_release(luigi->child);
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

            mario->sprite->flipX = (facing = (s16 *)&mario->targetX)[0] >= facing[1];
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

            luigi->sprite->flipX = (facing = (s16 *)&luigi->targetX)[0] >= facing[1];
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();
    }
}

/* The state of the target: it gets the hit and flies back to its place. An enemy that hammers can't hit stays
 * where it is. */
static void thunder_adv_enemy_tossed(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *hitObj = self;
    struct ActorPart *part;
    struct ActorPart *head;

    if (self->part->tmpl->reaction & AVOIDS_HAMMER)
    {
        self->state = NULL;
        return;
    }

    self->part->tossed = 1;
    self->part->staysUp = 1;
    luigi->statusArg = 70;
    luigi->statusExtra = 0xCC;

    bro_attack_hit(luigi, self, 0, 0,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | (5 << 8) | HIT_THUNDER | HIT_PIERCES |
                       HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
    luigi->count++;
    if (self->part->hp > 0 || self->part->staysUp)
    {
        s32 aimX = self->baseX / ONE_PIXEL + self->ofsX;
        s32 aimY = self->baseY / ONE_PIXEL + self->ofsY;

        effect_spawn_at(EFFECT_THUNDER_HIT, aimX, aimY, 0, self);
    }

    self->work[PARTNER_JOINED] = 0;

    head = self->part;
    if (head->link != NULL)
    {
        struct ActorPart *root;

        self->state = NULL;
        root = head;
        while (!(root->tmpl->status & IS_MAIN_PART))
            root = root->link;

        self = &root->body;
        root->body.motionSpeed = hitObj->motionSpeed;
    }

    self->target = hitObj;

    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
    {
        part = self->part;
        path_set_end(self, part->homeX / ONE_PIXEL, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL, -1);

        self->arcHeight = self->part->homeZ / ONE_PIXEL + 48;
        path_set_jump_speed(self, 0x600);
    }

    self->state = thunder_adv_tossed_land;
}

static void thunder_adv_tossed_land(struct Actor *self)
{
    struct Actor *target = self->target;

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

static void thunder_adv_blast(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    play_sound(SE_LIGHTNING, -1);
    actor_release(luigi->child);
    if (target->side == SIDE_HERO || target->side == SIDE_ENEMY)
        target->state = thunder_adv_enemy_blasted;

    effect_spawn_at(EFFECT_LIGHTNING_UP, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                    luigi->posZ / ONE_PIXEL, luigi);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_THUNDER_POP_OUT, SPRITE_LUIGI_THUNDER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, LUIGI_THUNDER_POP_OUT, SPRITE_THUNDER_GLOW, 0);
        luigi->child->sprite->endMode = ANIM_LOOP;
    }

    self->state = thunder_adv_blast_hop;
}

static void thunder_adv_blast_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_THUNDER_JUMP, SPRITE_LUIGI_THUNDER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, LUIGI_THUNDER_JUMP, SPRITE_THUNDER_GLOW, 0);
            luigi->child->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX - 24,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            u16 peak = 48;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x600);
        }

        self->state = thunder_adv_blast_land;
    }
}

static void thunder_adv_blast_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_LAND, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->sprite->flipX = 1;

        self->state = thunder_adv_blast_return;
    }
}

static void thunder_adv_blast_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s16 *span;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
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

            mario->sprite->flipX = (span = (s16 *)&mario->targetX)[0] >= span[1];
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

            luigi->sprite->flipX = (span = (s16 *)&luigi->targetX)[0] >= span[1];
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();
    }
}

static void thunder_adv_enemy_blasted(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *hitObj = self;
    struct ActorPart *part;

    if (self->part->tmpl->reaction & AVOIDS_HAMMER)
    {
        luigi->statusArg = 72;
        luigi->statusExtra = 0xF3;

        bro_attack_hit(luigi, self, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | (6 << 8) | HIT_THUNDER | HIT_PIERCES |
                           HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
        luigi->count++;
        if (self->part->hp > 0 || self->part->staysUp)
        {
            s32 aimX = self->baseX / ONE_PIXEL + self->ofsX;
            s32 aimY = self->baseY / ONE_PIXEL + self->ofsY;

            effect_spawn_at(EFFECT_THUNDER_HIT, aimX, aimY, 0, self);
        }

        self->state = NULL;
        return;
    }

    self->part->staysUp = 1;
    luigi->statusArg = 72;
    luigi->statusExtra = 0xF3;

    bro_attack_hit(luigi, self, 0, 0,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | (6 << 8) | HIT_THUNDER | HIT_PIERCES |
                       HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
    luigi->count++;
    if (self->part->hp > 0 || self->part->staysUp)
    {
        s32 aimX = self->baseX / ONE_PIXEL + self->ofsX;
        s32 aimY = self->baseY / ONE_PIXEL + self->ofsY;

        effect_spawn_at(EFFECT_THUNDER_HIT, aimX, aimY, 0, self);
    }

    if (self->part->link != NULL)
    {
        struct ActorPart *walk;

        self->state = NULL;
        walk = self->part;
        while (!(walk->tmpl->status & IS_MAIN_PART))
            walk = walk->link;

        self = &walk->body;
        walk->body.motionSpeed = hitObj->motionSpeed;
    }

    self->target = hitObj;

    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
    {
        part = self->part;
        path_set_end(self, part->homeX / ONE_PIXEL, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL, -1);

        self->arcHeight = self->part->homeZ / ONE_PIXEL + 64;
        path_set_jump_speed(self, 0x580);
    }

    self->state = thunder_adv_blasted_land;
}

static void thunder_adv_blasted_land(struct Actor *self)
{
    struct Actor *target = self->target;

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
