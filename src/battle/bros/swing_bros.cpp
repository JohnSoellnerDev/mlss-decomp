/* Swing Bros. (gMarioBrosAttacks[1]): Luigi runs to Mario, who grabs him (A) and swings him round while A is
 * held; letting go throws him at the marked enemy, and B on arrival makes it a good hit. In the advanced
 * form Mario jumps after him, and both drop on the target and squash it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/swing_bros.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum MashWork
{
    MASH_PRESSES,
    MASH_BUTTON, /* the next one to press, A and B in turn */
    MASH_LANDED = 3
};

/* Luigi, after a bad throw */
enum MissWork
{
    MISS_HOPS_ON /* another hop follows this one */
};

/* the enemies a bros attack hits one after the other */
enum QueueWork
{
    QUEUE_NEXT, /* World.slots index, -1: none */
    QUEUE_TURNS,
    QUEUE_TOO_SOON, /* letting go of the button now makes a bad throw */
    QUEUE_FRAMES    /* 8.8, until that changes */
};

#define EFFECT_SWING_TURN 0x2FBA

static void swing_bros_line_up(Actor *self);
static void swing_bros_mario_arrive(Actor *self);
static void swing_bros_wait_luigi(Actor *self);
static void swing_bros_get_ready(Actor *self);
static void swing_bros_luigi_run(Actor *self);
static void swing_bros_grab(Actor *self);
static void swing_bros_missed_fall(Actor *self);
static void swing_bros_missed_fly(Actor *self);

static void swing_bros_missed_aim(Actor *self);
static void swing_bros_missed_hop(Actor *self);
static void swing_bros_missed_hit(Actor *self);
static void swing_bros_missed_recoil(Actor *self);
static void swing_bros_missed_return(Actor *self);
static void swing_bros_spin_start(Actor *self);
static void swing_bros_spin_slow(Actor *self);
static void swing_bros_spin_medium(Actor *self);
static void swing_bros_spin_fast(Actor *self);

static void swing_bros_slip_throw(Actor *self);
static void swing_bros_slip_aim(Actor *self);
static void swing_bros_slip_hop(Actor *self);
static void swing_bros_slip_hit(Actor *self);
static void swing_bros_throw_slow(Actor *self);
static void swing_bros_fly_slow(Actor *self);
static void swing_bros_weak_hit(Actor *self);
static void swing_bros_good_hit(Actor *self);

static void swing_bros_throw_medium(Actor *self);
static void swing_bros_fly_medium(Actor *self);
static void swing_bros_throw_fast(Actor *self);
static void swing_bros_fly_fast(Actor *self);
static void swing_bros_weak_bounce(Actor *self);
static void swing_bros_weak_land(Actor *self);
static void swing_bros_weak_return(Actor *self);

static void swing_adv_jump(Actor *self);
static void swing_adv_grab(Actor *self);
static void swing_adv_grab_start(Actor *self);
static void swing_adv_whirl(Actor *self);
static void swing_adv_catch(Actor *self);
static void swing_adv_hover(Actor *self);
static void swing_adv_drop(Actor *self);
static void swing_adv_squash(Actor *self);

static void swing_adv_weak_hit(Actor *self);
static void swing_adv_weak_bounce(Actor *self);
static void swing_adv_weak_return(Actor *self);
static void swing_adv_shake_start(Actor *self);
static void swing_adv_shake(Actor *self);
static void swing_adv_good_bounce(Actor *self);
static void swing_adv_good_return(Actor *self);
static void swing_item_jump(Actor *self);
static void swing_item_fly(Actor *self);
static void swing_item_end(Actor *self);

bool swing_bros_start(Actor *self)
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
    self->state = swing_bros_line_up;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

/* ==========================================================================
 * Swing Bros: the bros walk in for the swing
 * ========================================================================== */

/* The bros walk in for a swing: Luigi walks to his place, and Mario walks to his. */
static void swing_bros_line_up(Actor *self)
{
    gWorld->brosMove = BROS_SWING;

    /* the advanced form: hinted or known, from what the bros have learned */
    gWorld->advance = ((gParty->bros[PARTY_MARIO].hintJump >> 1) & 1) +
                      ((gParty->bros[PARTY_MARIO].advancedJump >> 1) & 1) * 2;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    /* Luigi walks to his place on the screen */
    if (IN_PLAY(luigi))
    {
        luigi->set_end_on_screen(80, 110, 0);
        path_set_speed(luigi, Q8(2.0));
    }

    HERO_WALK(luigi);
    luigi->walk_to_end();

    /* Mario walks to his place on the screen */
    if (IN_PLAY(mario))
    {
        mario->set_end_on_screen(40, 110, 0);
        path_set_speed(mario, Q8(2.0));
    }

    HERO_WALK(mario);
    self->state = swing_bros_mario_arrive;
}

static void swing_bros_mario_arrive(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        HERO_STAND_STILL(mario);
        self->state = swing_bros_wait_luigi;
    }
}

static void swing_bros_wait_luigi(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        mario->path_start(16);
        self->state = swing_bros_get_ready;
    }
}

static void swing_bros_get_ready(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        play_sound(SE_LANDING, -1);
        HERO_PLAY(mario, MARIO_SWING_REACH, SPRITE_MARIO_SWING, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, LUIGI_SWING_LEAP, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
        self->state = swing_bros_luigi_run;
    }
}

static void swing_bros_luigi_run(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_GO_TO(luigi, mario->aim_x() + 12, mario->aim_y(), mario->baseZ / ONE_PIXEL, Q8(2.0));
        luigi->timing &= 0xFFF;
        self->state = swing_bros_grab;
    }
}

/* ==========================================================================
 * Swing Bros: Mario's grab and the miss
 * ========================================================================== */

/* Luigi runs up to Mario; without A in time he runs past him. */
static void swing_bros_grab(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(luigi);
    s32 perFrame = luigi->motionStart;
    s32 slowStart = pressEnd + perFrame * -7;
    s32 pressStart = pressEnd + perFrame * -6;
    pressEnd += perFrame * 4;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    /* the A window: from 6 steps before the end to 4 after */
    if (((luigi->timing >> 12) & 0xF) == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window Mario's A button shows */
        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, -40, BUTTON_HOLD);

            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) != 0)
            {
                battle_word_show(WORD_OK, mario, 24, -24);
                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_HIT << 12;
            }
        }

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            /* no press until the end: Luigi misses */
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
                        battle_word_show(WORD_MISS, mario, 24, -24);
                    }
                }
            }
        }
    }

    /* a good press: Luigi is grabbed, and the spin starts */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = swing_bros_spin_start;
        self->state(self);
        return;
    }

    if (!luigi->arrived)
        return;

    /* Luigi runs past: Mario misses, and Luigi crashes */
    HERO_PLAY(mario, MARIO_SWING_MISS, SPRITE_MARIO_SWING, ANIM_HOLD_LAST);
    HERO_PLAY(luigi, LUIGI_SWING_CRASH, SPRITE_LUIGI_SWING, ANIM_LOOP);
    self->state = swing_bros_missed_fall;
}

/* Mario did not grab Luigi, who stumbles out of the picture ... */
static void swing_bros_missed_fall(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->baseX = luigi->pos.x -= 16 * ONE_PIXEL;
        HERO_PLAY(luigi, LUIGI_SWING_SIT_DAZED, SPRITE_LUIGI_SWING, ANIM_LOOP);

        if (IN_PLAY(luigi))
        {
            s32 spriteOfsY = luigi->sprite->y;

            luigi->set_end_on_screen(-24, spriteOfsY, 0);
            luigi->set_peak(40);
            path_set_jump_speed(luigi, Q8(6.0));
        }

        self->state = swing_bros_missed_fly;
    }
}

/* Off the screen on the left Luigi comes back in from the right. */
static void swing_bros_missed_fly(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    if (luigi->arrived)
    {
        effect_spawn_at(EFFECT_BOUNCE, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);
        play_sound(SE_HOP, -1);
        luigi->pos.x += 288 * ONE_PIXEL;
        luigi->baseX = luigi->pos.x;
        luigi->baseY = luigi->pos.y = target->pos.y;
        self->state = swing_bros_missed_aim;
    }
}

/* ... and hops at the target from the other side, 30 px at a time. */
static void swing_bros_missed_aim(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if ((target->pos.x - luigi->pos.x) / 16 < -720)
    {
        HERO_JUMP_TO(luigi, luigi->aim_x() - 30, luigi->aim_y(), 0, 40, Q8(6.0));
        luigi->work[MISS_HOPS_ON] = 1;
    }
    else
    {
        HERO_JUMP_TO(luigi, target->aim_x(), target->aim_y(), target->aim_z(), 40, Q8(6.0));
        luigi->work[MISS_HOPS_ON] = 0;
    }

    self->state = swing_bros_missed_hop;
}

/* Luigi hops at the target from the side; on the last hop he hits it and is hurt backwards. */
static void swing_bros_missed_hop(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    if (luigi->arrived)
    {
        /* more hops to come: a bounce, then another aim */
        if (luigi->work[MISS_HOPS_ON] != 0)
        {
            effect_spawn_at(EFFECT_BOUNCE, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                            luigi->pos.z / ONE_PIXEL, luigi);
            play_sound(SE_HOP, -1);
            if (IN_PLAY(self))
                self->state = swing_bros_missed_aim;
        }
        else
        {
            play_sound(SE_HIT, -1);
            luigi->statusArg = 0;
            luigi->statusExtra = Q8(1.0);

            u32 result = bro_attack_hit(luigi, target, 0, 0,
                                        HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND |
                                            HIT_GRADE(SWING_HIT_MISSED) | HIT_AS_JUMP | HIT_REACHES |
                                            HIT_POPUP_ON_BODY);
            luigi->pos.count++;

            /* on spikes Luigi goes back home */
            if (result == ATTACK_ON_SPIKES)
            {
                hero_start_return(luigi);
            }
            else
            {
                /* the weak-hit effect if the target is still up */
                if (target->part->hp > 0 || target->part->staysUp)
                {
                    effect_spawn_at(EFFECT_WEAK_HIT, target->aim_x(), target->aim_y(), target->aim_z(),
                                    target);
                }

                /* Luigi is hurt backwards, and his picture is flipped */
                HERO_PLAY(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_BACKWARDS, ANIM_HOLD_LAST);
                luigi->sprite->flipX = 1;
                self->state = swing_bros_missed_hit;
            }
        }
    }
}

static void swing_bros_missed_hit(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    luigi->dx = 0x400;
    luigi->dh = 4 * ONE_PIXEL;
    self->state = swing_bros_missed_recoil;
}

static void swing_bros_missed_recoil(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    luigi->dx = (luigi->dx * 222) / 256;
    luigi->dh -= 0x80;
    luigi->pos.x += luigi->dx;
    luigi->pos.z += luigi->dh;

    if (luigi->pos.z <= -4 * ONE_PIXEL)
    {
        play_sound(SE_KNOCK, -1);
        luigi->dx = 0;
        luigi->dh = 0;
        luigi->pos.z = 0;
        luigi->path_start(8);
        self->state = swing_bros_missed_return;
    }
}

static void swing_bros_missed_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        luigi->pos.z = 0;
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

/* ==========================================================================
 * Swing Bros: the spin round the enemies
 * ========================================================================== */

/* Links the enemies that can be thrown at in a ring (work[QUEUE_NEXT], -2 = not in it, -1 = last) for the
 * marker to go round, starting with the chosen target. */
static void swing_bros_spin_start(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    /* the swing turns: the swing effect appears on Mario */
    effect_spawn_at(EFFECT_SWING_TURN, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                    mario->pos.z / ONE_PIXEL + 8, mario);

    /* Luigi is put at Mario's place, and holds on */
    luigi->pos.x = mario->baseX;
    luigi->pos.y = mario->baseY;
    luigi->pos.z = mario->baseZ;
    luigi->drawDepth = mario->drawDepth - 1;
    body_speed_slow(mario, luigi, target, 100);

    /* the aim marker is made as Mario's child */
    Actor *spawned = actor_spawn_child(mario, 0, NULL);
    spawned->noShadow = 1;
    spawned->ownDepth = 1;

    u32 lastPlace = target->part->slot;
    u32 place = lastPlace;
    mario->work[QUEUE_NEXT] = lastPlace;
    mario->work[QUEUE_TURNS] = 0;

    /* the ring: only enemies that can be targeted join it */
    for (;;)
    {
        if (++place == 6)
            place = 0;
        if (place == target->part->slot)
            break;

        Actor *slot = &gWorld->slots[place]->body;
        slot->work[QUEUE_NEXT] = -2;

        if (slot->side == SIDE_ENEMY && !slot->part->untargetable)
        {
            gWorld->slots[lastPlace]->body.work[QUEUE_NEXT] = place;
            lastPlace = place;
            mario->work[QUEUE_TURNS]++;
        }
    }

    /* the last enemy of the ring ends the ring */
    gWorld->slots[lastPlace]->body.work[QUEUE_NEXT] = -1;
    play_sound(SE_SPIN, -1);
    HERO_PLAY(mario, SWING_SPIN, SPRITE_MARIO_SWING, ANIM_LOOP);
    HERO_PLAY(luigi, SWING_SPIN, SPRITE_LUIGI_SWING, ANIM_LOOP);

    /* Luigi starts at the chosen target */
    luigi->work[QUEUE_NEXT] = mario->work[QUEUE_NEXT];
    luigi->work[QUEUE_TURNS] = 1;
    luigi->work[QUEUE_TOO_SOON] = 1;
    luigi->work[QUEUE_FRAMES] = 0x1400;

    /* the marker sits on the enemy Luigi aims at */
    mario->target = &gWorld->slots[luigi->work[QUEUE_NEXT]]->body;
    mario->child->pos.x = mario->target->pos.x + mario->target->part->setup->ofsX * ONE_PIXEL;
    mario->child->pos.y = mario->target->pos.y + mario->target->part->setup->ofsY * ONE_PIXEL;
    mario->child->pos.z =
        mario->target->pos.z + mario->target->part->setup->ofsZ * ONE_PIXEL - 12 * ONE_PIXEL;
    sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_WITH_BUTTON : SWING_MARKER_CIRCLE,
                      SPRITE_SWING_MARKER, 0);
    mario->child->sprite->depth = enemy_front_sprite(mario->child)->depth - 2;

    self->state = swing_bros_spin_slow;
}

/* Luigi swings round Mario: when A is let go he is thrown at the marked enemy, or slips if too soon. */
static void swing_bros_spin_slow(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* A let go: the throw or the slip */
    if (!(gSys.keys[KEY_SLOT_GAME].held & A_BUTTON))
    {
        bros_undim_background();
        hero_hide_button(mario);

        if (luigi->work[QUEUE_TOO_SOON])
        {
            battle_word_show(WORD_MISS, mario, 22, -40);
            if (IN_PLAY(self))
                self->state = swing_bros_slip_throw;

            return;
        }

        /* let go in time: the good throw */
        battle_word_show(WORD_GOOD, mario, 22, -40);
        if (IN_PLAY(self))
            self->state = swing_bros_throw_slow;

        return;
    }

    /* the marker's timer runs down; the slow setting makes it run a bit slower */
    luigi->work[QUEUE_FRAMES] -= gWorld->slowPress ? Q8(0.8) : Q8(1.0);
    if (luigi->work[QUEUE_FRAMES] > 0)
        return;

    if (luigi->work[QUEUE_TOO_SOON])
    {
        luigi->work[QUEUE_TOO_SOON] = 0;
        luigi->work[QUEUE_FRAMES] = 0x1E00;
        sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_NOW_WITH_BUTTON : SWING_MARKER_NOW,
                          SPRITE_SWING_MARKER, 0);
        return;
    }

    /* the marker goes on round the ring to the next enemy */
    luigi->work[QUEUE_TOO_SOON] = 1;
    luigi->work[QUEUE_FRAMES] = 0x1400;
    sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_WITH_BUTTON : SWING_MARKER_CIRCLE,
                      SPRITE_SWING_MARKER, 0);
    luigi->work[QUEUE_NEXT] = gWorld->slots[luigi->work[QUEUE_NEXT]]->body.work[QUEUE_NEXT];

    if (luigi->work[QUEUE_NEXT] == -1)
    {
        luigi->work[QUEUE_TURNS]--;
        luigi->work[QUEUE_NEXT] = mario->work[QUEUE_NEXT];
    }

    mario->target = &gWorld->slots[luigi->work[QUEUE_NEXT]]->body;
    mario->child->pos.x = mario->target->pos.x + mario->target->part->setup->ofsX * ONE_PIXEL;
    mario->child->pos.y = mario->target->pos.y + mario->target->part->setup->ofsY * ONE_PIXEL;
    mario->child->pos.z =
        mario->target->pos.z + mario->target->part->setup->ofsZ * ONE_PIXEL - 12 * ONE_PIXEL;
    mario->child->sprite->depth = enemy_front_sprite(mario->child)->depth - 2;

    if (luigi->work[QUEUE_TURNS] > 0)
        return;

    /* the last turn is done: the spin gets faster */
    play_sound(SE_SPIN, -1);
    HERO_PLAY(mario, SWING_SPIN_FAST, SPRITE_MARIO_SWING, ANIM_LOOP);
    HERO_PLAY(luigi, SWING_SPIN_FAST, SPRITE_LUIGI_SWING, ANIM_LOOP);
    luigi->work[QUEUE_TURNS] = 2;
    luigi->work[QUEUE_FRAMES] = 0xF00;
    self->state = swing_bros_spin_medium;
}

/* Luigi swings faster round the ring: letting go throws him at the marked enemy, or he slips if too soon. */
static void swing_bros_spin_medium(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* A let go: the throw or the slip */
    if (!(gSys.keys[KEY_SLOT_GAME].held & A_BUTTON))
    {
        bros_undim_background();
        hero_hide_button(mario);

        if (luigi->work[QUEUE_TOO_SOON])
        {
            battle_word_show(WORD_MISS, mario, 22, -40);
            if (IN_PLAY(self))
                self->state = swing_bros_slip_throw;

            return;
        }

        /* let go in time: the good throw */
        battle_word_show(WORD_GOOD, mario, 22, -40);
        if (IN_PLAY(self))
            self->state = swing_bros_throw_medium;

        return;
    }

    /* the marker's timer runs down */
    luigi->work[QUEUE_FRAMES] -= gWorld->slowPress ? Q8(0.8) : Q8(1.0);
    if (luigi->work[QUEUE_FRAMES] > 0)
        return;

    /* the marker shows that the time to let go has come */
    if (luigi->work[QUEUE_TOO_SOON])
    {
        luigi->work[QUEUE_TOO_SOON] = 0;
        luigi->work[QUEUE_FRAMES] = 0x1400;
        sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_NOW_WITH_BUTTON : SWING_MARKER_NOW,
                          SPRITE_SWING_MARKER, 0);
        return;
    }

    luigi->work[QUEUE_TOO_SOON] = 1;
    luigi->work[QUEUE_FRAMES] = 0xF00;
    sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_WITH_BUTTON : SWING_MARKER_CIRCLE,
                      SPRITE_SWING_MARKER, 0);
    luigi->work[QUEUE_NEXT] = gWorld->slots[luigi->work[QUEUE_NEXT]]->body.work[QUEUE_NEXT];

    if (luigi->work[QUEUE_NEXT] == -1)
    {
        luigi->work[QUEUE_TURNS]--;
        luigi->work[QUEUE_NEXT] = mario->work[QUEUE_NEXT];
    }

    mario->target = &gWorld->slots[luigi->work[QUEUE_NEXT]]->body;
    mario->child->pos.x = mario->target->pos.x + mario->target->part->setup->ofsX * ONE_PIXEL;
    mario->child->pos.y = mario->target->pos.y + mario->target->part->setup->ofsY * ONE_PIXEL;
    mario->child->pos.z =
        mario->target->pos.z + mario->target->part->setup->ofsZ * ONE_PIXEL - 12 * ONE_PIXEL;
    mario->child->sprite->depth = enemy_front_sprite(mario->child)->depth - 2;

    if (luigi->work[QUEUE_TURNS] > 0)
        return;

    /* the last turn is done: the spin gets faster */
    play_sound(SE_SPIN, -1);
    HERO_PLAY(mario, SWING_SPIN_FASTEST, SPRITE_MARIO_SWING, ANIM_LOOP);
    HERO_PLAY(luigi, SWING_SPIN_FASTEST, SPRITE_LUIGI_SWING, ANIM_LOOP);
    u8 depth = luigi->drawDepth - 1;
    mario->drawDepth = depth;

    /* five more turns, at the fastest speed */
    luigi->work[QUEUE_TURNS] = 5;
    luigi->work[QUEUE_FRAMES] = 0x700;
    self->state = swing_bros_spin_fast;
}

/* Holding on for too long throws Luigi at any of the enemies. */
static void swing_bros_spin_fast(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* A let go: the throw or the slip */
    if (!(gSys.keys[KEY_SLOT_GAME].held & A_BUTTON))
    {
        bros_undim_background();
        hero_hide_button(mario);

        if (luigi->work[QUEUE_TOO_SOON])
        {
            battle_word_show(WORD_MISS, mario, 22, -40);
            if (IN_PLAY(self))
                self->state = swing_bros_slip_throw;

            return;
        }

        battle_word_show(WORD_GOOD, mario, 22, -40);
        if (IN_PLAY(self))
            self->state = swing_bros_throw_fast;

        return;
    }

    /* the marker's timer runs down */
    luigi->work[QUEUE_FRAMES] -= gWorld->slowPress ? Q8(0.8) : Q8(1.0);
    if (luigi->work[QUEUE_FRAMES] > 0)
        return;

    /* the marker shows that the time to let go has come */
    if (luigi->work[QUEUE_TOO_SOON])
    {
        luigi->work[QUEUE_TOO_SOON] = 0;
        luigi->work[QUEUE_FRAMES] = 0xA00;
        sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_NOW_WITH_BUTTON : SWING_MARKER_NOW,
                          SPRITE_SWING_MARKER, 0);
        return;
    }

    /* the marker goes on round the ring to the next enemy */
    luigi->work[QUEUE_TOO_SOON] = 1;
    luigi->work[QUEUE_FRAMES] = 0x700;
    sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_WITH_BUTTON : SWING_MARKER_CIRCLE,
                      SPRITE_SWING_MARKER, 0);
    luigi->work[QUEUE_NEXT] = gWorld->slots[luigi->work[QUEUE_NEXT]]->body.work[QUEUE_NEXT];

    if (luigi->work[QUEUE_NEXT] == -1)
    {
        luigi->work[QUEUE_TURNS]--;
        luigi->work[QUEUE_NEXT] = mario->work[QUEUE_NEXT];
    }

    mario->target = &gWorld->slots[luigi->work[QUEUE_NEXT]]->body;
    mario->child->pos.x = mario->target->pos.x + mario->target->part->setup->ofsX * ONE_PIXEL;
    mario->child->pos.y = mario->target->pos.y + mario->target->part->setup->ofsY * ONE_PIXEL;
    mario->child->pos.z =
        mario->target->pos.z + mario->target->part->setup->ofsZ * ONE_PIXEL - 12 * ONE_PIXEL;
    mario->child->sprite->depth = enemy_front_sprite(mario->child)->depth - 2;

    if (luigi->work[QUEUE_TURNS] > 0)
        return;

    /* out of laps: pick an occupied slot at random (reservoir sampling) */
    hero_hide_button(mario);
    bros_undim_background();
    actor_release(mario->child);
    s32 occupied = 0;

    for (s32 i = 0; i < 6; i++)
    {
        Actor *slot = &gWorld->slots[i]->body;

        if (slot->work[QUEUE_NEXT] != -2)
        {
            occupied++;
            if (rand_below(occupied, mt19937_next()) == 0)
                mario->target = slot;
        }
    }

    self->state = swing_bros_slip_throw;
}

/* ==========================================================================
 * Swing Bros: slipping off and landing on the target
 * ========================================================================== */

/* Mario let go at the wrong moment: Luigi lands on his feet and hops to the target. */
static void swing_bros_slip_throw(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        if (mario->child != NULL && mario->child->sprite->anim != SWING_MARKER_CIRCLE)
            sprite_set_action(mario->child, SWING_MARKER_CIRCLE, SAME_SPRITE, 0);

        luigi->drawDepth = mario->drawDepth;
        HERO_PLAY(mario, SWING_THROW, SPRITE_MARIO_SWING, ANIM_HOLD_LAST);

        luigi->baseX = luigi->pos.x = mario->baseX + 10 * ONE_PIXEL;
        luigi->baseY = luigi->pos.y = mario->baseY;
        luigi->baseZ = luigi->pos.z = mario->baseZ + 6 * ONE_PIXEL;
        play_sound(SE_DIVE, -1);
        self->state = swing_bros_slip_aim;
    }
}

/* Luigi, having slipped, aims a jump at the target: far away he hops closer, near he jumps onto it. */
static void swing_bros_slip_aim(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    /* Luigi's picture shows him slipping down */
    HERO_PLAY(luigi, LUIGI_SWING_SLIP_DOWN, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);

    /* distances in 1/16 px */
    s32 dx = (target->pos.x - luigi->pos.x) / 16;

    s32 dy = (target->pos.y - luigi->pos.y) / 16;
    s32 dist = gSqrt(dx * dx + dy * dy);

    /* far away: a jump 30 pixels toward the target */
    if (dist > 720)
    {
        if (IN_PLAY(luigi))
        {
            s32 stepX = DIV(dx * 30, dist);
            s32 stepY = DIV(dy * 30, dist);

            path_set_end(luigi, luigi->aim_x() + stepX, luigi->aim_y() + stepY, 0, -1);
            luigi->set_peak(40);
            path_set_jump_speed(luigi, Q8(6.0));
        }
    }
    else
    {
        /* near: Luigi jumps straight onto the target */
        HERO_JUMP_TO(luigi, target->aim_x(), target->aim_y(), 0, 40, Q8(6.0));
        if (IN_PLAY(self))
            self->state = swing_bros_slip_hit;

        return;
    }

    self->state = swing_bros_slip_hop;
}

/* Luigi hops through the air toward the target, and when he lands he aims again. */
static void swing_bros_slip_hop(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    /* at the top of the hop the picture changes to level */
    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)) && IN_PLAY(luigi))
    {
        sprite_set_action(luigi, LUIGI_SWING_SLIP_LEVEL, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->sprite->anim == LUIGI_SWING_SLIP_LEVEL && luigi->pos.z < 38 * ONE_PIXEL && IN_PLAY(luigi))
    {
        sprite_set_action(luigi, LUIGI_SWING_SLIP_UP, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    /* Luigi lands with a hop and a bounce effect */
    if (luigi->arrived)
    {
        play_sound(SE_HOP, -1);
        effect_spawn_at(EFFECT_BOUNCE, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);
        HERO_PLAY(luigi, LUIGI_SWING_SLIP_LEVEL, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);

        if (IN_PLAY(self))
            self->state = swing_bros_slip_aim;
    }
}

/* Luigi lands on the target after the slip and hits it; then both bros walk home. */
static void swing_bros_slip_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)) && IN_PLAY(luigi))
    {
        sprite_set_action(luigi, LUIGI_SWING_SLIP_LEVEL, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->sprite->anim == LUIGI_SWING_SLIP_LEVEL && luigi->pos.z < 38 * ONE_PIXEL && IN_PLAY(luigi))
    {
        sprite_set_action(luigi, LUIGI_SWING_SLIP_UP, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (!luigi->arrived)
        return;

    /* the bump: the marker goes, and Luigi's hit is made */
    play_sound(SE_BUMP, -1);
    actor_release(mario->child);
    luigi->statusArg = 0;
    luigi->statusExtra = Q8(1.0);

    s32 result =
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_GRADE(SWING_HIT_SLIP) |
                           HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->pos.count++;

    /* spikes send Luigi back home */
    if (result == ATTACK_ON_SPIKES)
    {
        hero_start_return(luigi);
        return;
    }

    /* the weak-hit effect if the target is still up */
    if (target->part->hp > 0 || target->part->staysUp)
    {
        effect_spawn_at(EFFECT_WEAK_HIT, target->aim_x(), target->aim_y(), target->aim_z(), target);
    }

    /* both bros walk home */
    play_sound(SE_BRO_HURRY, -1);
    HERO_GO_HOME(luigi, Q8(4.0));
    HERO_WALK(luigi);
    luigi->walk_to_end();

    HERO_GO_HOME(mario, Q8(4.0));
    HERO_WALK(mario);
    mario->walk_to_end();
}

static void swing_bros_throw_slow(Actor *self)
{
    /* Mario lets go of Luigi, who flies at the target */
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        play_sound(SE_DIVE, -1);
        if (mario->child->sprite->anim != SWING_MARKER_NOW)
            sprite_set_action(mario->child, SWING_MARKER_NOW, SAME_SPRITE, 0);

        luigi->drawDepth = mario->drawDepth;
        HERO_PLAY(mario, SWING_THROW, SPRITE_MARIO_SWING, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, SWING_THROW, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
        luigi->baseX = luigi->pos.x = mario->baseX + 10 * ONE_PIXEL;
        luigi->baseY = luigi->pos.y = mario->baseY;
        luigi->baseZ = luigi->pos.z = mario->baseZ + 6 * ONE_PIXEL;

        HERO_GO_TO(luigi, target->aim_x() - 24, target->aim_y(), target->aim_z() - 12, Q8(3.5));
        luigi->timing &= 0xFFF;
        self->state = swing_bros_fly_slow;
    }
}

/* ==========================================================================
 * Swing Bros: Luigi's flights at the target
 * ========================================================================== */

/* Luigi flies at the target from the slow spin: a press of B in time makes a great hit, else a weak one. */
static void swing_bros_fly_slow(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 end = PATH_END;
    s32 arrival = PATH_END;

    path_step(luigi);
    s32 rate = luigi->motionStart;
    s32 slowStart = end - rate * 10;
    s32 pressStart = end - rate * 8;

    if (luigi->progress < end)
        luigi->arrived = 0;

    /* the B window: from 8 steps before the end to the end */
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the B button shows for Luigi */
        if (luigi->step_in_window(pressStart, end))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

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
        /* no press until the end: a miss */
        if (luigi->step_reached(end))
        {
            gWorld->pressDone |= B_BUTTON;
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= end)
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

    s32 press = luigi->timing >> 12;

    /* a good press: Luigi flips off with a great hit, and the target stays up */
    if (press != TIMING_PENDING && luigi->step_in_window(arrival, end) && press == TIMING_HIT)
    {
        actor_release(mario->child);
        HERO_PLAY(luigi, LUIGI_SWING_FLIP_OFF, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
        target->part->staysUp = 1;

        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_GRADE(SWING_HIT_SLOW_GREAT) |
                           HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_GOOD_HIT, target->aim_x(), target->aim_y(), target->aim_z(), target);
        }

        if (IN_PLAY(self))
            self->state = swing_bros_good_hit;

        return;
    }

    if (!luigi->arrived)
        return;

    /* no good press: Luigi kicks off with a weak hit */
    play_sound(SE_HIT, -1);
    actor_release(mario->child);
    HERO_PLAY(luigi, LUIGI_SWING_KICK_OFF, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
    luigi->statusArg = 0;
    luigi->statusExtra = Q8(1.0);

    s32 result =
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_GRADE(SWING_HIT_SLOW_WEAK) |
                           HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->pos.count++;

    if (result == ATTACK_ON_SPIKES)
    {
        hero_start_return(luigi);
        return;
    }

    if (target->part->hp > 0 || target->part->staysUp)
    {
        effect_spawn_at(EFFECT_WEAK_HIT, target->aim_x(), target->aim_y(), target->aim_z(), target);
    }

    if (IN_PLAY(self))
        self->state = swing_bros_weak_hit;
}

static void swing_bros_weak_hit(Actor *self)
{
    self->state = swing_bros_weak_bounce;
}

static void swing_bros_good_hit(Actor *self)
{
    self->state = swing_adv_jump;
}

static void swing_bros_throw_medium(Actor *self)
{
    /* Mario lets go of Luigi, who flies at the target */
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        play_sound(SE_DIVE, -1);
        if (mario->child->sprite->anim != SWING_MARKER_NOW)
            sprite_set_action(mario->child, SWING_MARKER_NOW, SAME_SPRITE, 0);

        luigi->drawDepth = mario->drawDepth;
        HERO_PLAY(mario, SWING_THROW, SPRITE_MARIO_SWING, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, SWING_THROW, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
        luigi->baseX = luigi->pos.x = mario->baseX + 10 * ONE_PIXEL;
        luigi->baseY = luigi->pos.y = mario->baseY;
        luigi->baseZ = luigi->pos.z = mario->baseZ + 6 * ONE_PIXEL;

        HERO_GO_TO(luigi, target->aim_x() - 24, target->aim_y(), target->aim_z() - 12, Q8(4.5));
        luigi->timing &= 0xFFF;
        self->state = swing_bros_fly_medium;
    }
}

/* Luigi flies at the target from the medium spin: a press of B in time makes a great hit. */
static void swing_bros_fly_medium(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 end = PATH_END;
    s32 arrival = PATH_END;

    path_step(luigi);
    s32 rate = luigi->motionStart;
    s32 slowStart = end - rate * 10;
    s32 pressStart = end - rate * 8;

    if (luigi->progress < end)
        luigi->arrived = 0;

    /* the B window: from 8 steps before the end to the end */
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the B button shows for Luigi */
        if (luigi->step_in_window(pressStart, end))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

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
        /* no press until the end: a miss */
        if (luigi->step_reached(end))
        {
            gWorld->pressDone |= B_BUTTON;
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= end)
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

    s32 press = luigi->timing >> 12;

    /* a good press: Luigi flips off with a great hit */
    if (press != TIMING_PENDING && luigi->step_in_window(arrival, end) && press == TIMING_HIT)
    {
        actor_release(mario->child);
        HERO_PLAY(luigi, LUIGI_SWING_FLIP_OFF, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
        target->part->staysUp = 1;

        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND |
                           HIT_GRADE(SWING_HIT_MEDIUM_GREAT) | HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES |
                           HIT_POPUP_ON_BODY);
        luigi->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_GOOD_HIT_2, target->aim_x(), target->aim_y(), target->aim_z(), target);
        }

        if (IN_PLAY(self))
            self->state = swing_bros_good_hit;

        return;
    }

    if (!luigi->arrived)
        return;

    /* no good press: Luigi kicks off with a weak hit */
    play_sound(SE_HIT, -1);
    actor_release(mario->child);
    HERO_PLAY(luigi, LUIGI_SWING_KICK_OFF, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
    luigi->statusArg = 0;
    luigi->statusExtra = Q8(1.0);

    s32 result =
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND |
                           HIT_GRADE(SWING_HIT_MEDIUM_WEAK) | HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->pos.count++;

    if (result == ATTACK_ON_SPIKES)
    {
        hero_start_return(luigi);
        return;
    }

    if (target->part->hp > 0 || target->part->staysUp)
    {
        effect_spawn_at(EFFECT_WEAK_HIT_2, target->aim_x(), target->aim_y(), target->aim_z(), target);
    }

    if (IN_PLAY(self))
        self->state = swing_bros_weak_hit;
}

static void swing_bros_throw_fast(Actor *self)
{
    /* Mario lets go of Luigi, who flies at the target */
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        play_sound(SE_DIVE, -1);
        if (mario->child->sprite->anim != SWING_MARKER_NOW)
            sprite_set_action(mario->child, SWING_MARKER_NOW, SAME_SPRITE, 0);

        luigi->drawDepth = mario->drawDepth;
        HERO_PLAY(mario, SWING_THROW, SPRITE_MARIO_SWING, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, SWING_THROW, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
        luigi->baseX = luigi->pos.x = mario->baseX + 10 * ONE_PIXEL;
        luigi->baseY = luigi->pos.y = mario->baseY;
        luigi->baseZ = luigi->pos.z = mario->baseZ + 6 * ONE_PIXEL;

        HERO_GO_TO(luigi, target->aim_x() - 24, target->aim_y(), target->aim_z() - 12, Q8(6.0));
        luigi->timing &= 0xFFF;
        self->state = swing_bros_fly_fast;
    }
}

/* Luigi flies at the target from the fast spin: a press of B in time makes a great hit, else a weak one. */
static void swing_bros_fly_fast(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 end = PATH_END;
    s32 arrival = PATH_END;

    path_step(luigi);
    s32 rate = luigi->motionStart;
    s32 slowStart = end - rate * 8;
    s32 pressStart = end - rate * 6;

    if (luigi->progress < end)
        luigi->arrived = 0;

    /* the B window: from 6 steps before the end to the end */
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the B button shows for Luigi */
        if (luigi->step_in_window(pressStart, end))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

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
        /* no press until the end: a miss */
        if (luigi->step_reached(end))
        {
            gWorld->pressDone |= B_BUTTON;
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= end)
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

    s32 press = luigi->timing >> 12;

    /* a good press: Luigi flips off with a great hit */
    if (press != TIMING_PENDING && luigi->step_in_window(arrival, end) && press == TIMING_HIT)
    {
        actor_release(mario->child);
        HERO_PLAY(luigi, LUIGI_SWING_FLIP_OFF, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
        target->part->staysUp = 1;

        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_GRADE(SWING_HIT_FAST_GREAT) |
                           HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_GOOD_HIT_3, target->aim_x(), target->aim_y(), target->aim_z(), target);
        }

        if (IN_PLAY(self))
            self->state = swing_bros_good_hit;

        return;
    }

    if (!luigi->arrived)
        return;

    /* no good press: Luigi kicks off with a weak hit */
    play_sound(SE_HIT, -1);
    actor_release(mario->child);
    HERO_PLAY(luigi, LUIGI_SWING_KICK_OFF, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
    luigi->statusArg = 0;
    luigi->statusExtra = Q8(1.0);

    s32 result =
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_GRADE(SWING_HIT_FAST_WEAK) |
                           HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->pos.count++;

    if (result == ATTACK_ON_SPIKES)
    {
        hero_start_return(luigi);
        return;
    }

    if (target->part->hp > 0 || target->part->staysUp)
    {
        effect_spawn_at(EFFECT_WEAK_HIT_3, target->aim_x(), target->aim_y(), target->aim_z(), target);
    }

    if (IN_PLAY(self))
        self->state = swing_bros_weak_hit;
}

static void swing_bros_weak_bounce(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_TO(luigi, luigi->aim_x() - 60, luigi->aim_y(), 0, luigi->baseZ / ONE_PIXEL + 16, Q8(6.0));
        HERO_ACT(luigi, HERO_JUMP);
        self->state = swing_bros_weak_land;
    }
}

static void swing_bros_weak_land(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)) && IN_PLAY(luigi))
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
        HERO_ACT(luigi, HERO_LAND);
        effect_spawn_at(EFFECT_LANDING, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);
        self->state = swing_bros_weak_return;
    }
}

static void swing_bros_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

/* ==========================================================================
 * Advanced form: Luigi jumps and grabs Mario
 * ========================================================================== */

static void swing_adv_jump(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_TO(luigi, mario->aim_x() + 32, mario->aim_y(), 0, luigi->baseZ / ONE_PIXEL + 32, Q8(3.6));
        HERO_JUMP_TO(mario, luigi->aim_x(), luigi->aim_y(), luigi->baseZ / ONE_PIXEL + 24, 32, Q8(6.0));

        HERO_PLAY(luigi, LUIGI_SWING_FLY, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
        luigi->timing &= 0xFFF;
        self->state = swing_adv_grab;
    }
}

/* Both are in the air; the normal attack ends here with Luigi's landing. */
static void swing_adv_grab(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressStart = PATH_END;
    s32 pathEnd = PATH_END;
    s32 pressEnd = PATH_END;
    path_step(luigi);

    /* the advanced grab is only there when the advanced form is known or hinted */
    if (gWorld->advance != ADVANCE_NONE)
    {
        pressEnd = DIV(luigi->ground << 14, luigi->dhStep);
        s32 perFrame = luigi->motionStart;
        s32 slowStart = pressEnd + perFrame * -4;
        pressStart = pressEnd + perFrame * -2;
        pathEnd = pressStart;
        pressEnd += perFrame * 6;
        if (luigi->progress < pressEnd)
            luigi->arrived = 0;

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(slowStart))
            {
                body_speed_slow(mario, luigi, target, 30);
                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            /* in the window Mario's button shows, for A or for A and B together */
            if (luigi->step_in_window(pressStart, pressEnd))
            {
                hero_show_button(mario, PRESS_KEY_A_OR_BOTH, 8, -40, BUTTON_TAP);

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
                /* no press until the end: a miss */
                if (luigi->step_reached(pressEnd))
                {
                    gWorld->pressDone |= PRESS_KEY_A_OR_BOTH;
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                    hero_hide_button(mario);
                }
                else if (luigi->progress <= pressEnd)
                {
                    if ((gSys.keys[KEY_SLOT_GAME].pressed & PRESS_KEY_A_OR_BOTH) ||
                        (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
                    {
                        gWorld->pressDone |= PRESS_KEY_A_OR_BOTH;

                        if ((gWorld->pressOpen & ~PRESS_KEY_A_OR_BOTH) == 0)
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

        s32 result = luigi->timing >> 12;

        /* a good press: the grab goes on with the whirl */
        if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
        {
            luigi->timing &= 0xFFF;
            self->state = swing_adv_grab_start;
            self->state(self);
            return;
        }
    }

    /* Luigi reaches down and Mario reaches up */
    if (luigi->step_reached(pressStart))
    {
        HERO_PLAY(luigi, LUIGI_SWING_REACH_DOWN, SPRITE_LUIGI_SWING, ANIM_LOOP);
        HERO_PLAY(mario, MARIO_SWING_REACH_UP, SPRITE_MARIO_SWING, ANIM_LOOP);
    }

    /* Luigi flies, and Mario stands still */
    if (luigi->step_reached(pressEnd))
    {
        HERO_PLAY(luigi, LUIGI_SWING_FLY, SPRITE_LUIGI_SWING, ANIM_HOLD_LAST);
        HERO_STAND_STILL(mario);
    }

    if (luigi->arrived)
    {
        /* Luigi lands: the target is no longer held up, and it is defeated if it has no hp */
        play_sound(SE_FALL_FLAT, -1);
        target->part->staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);

        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

static void swing_adv_grab_start(Actor *self)
{
    gWorld->advance = ADVANCE_RUNNING;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    HERO_PLAY(mario, MARIO_SWING_STRETCH, SPRITE_MARIO_SWING, ANIM_HOLD_LAST);
    self->state = swing_adv_whirl;
}

static void swing_adv_whirl(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(&gWorld->slots[SLOT_LUIGI]->body);

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_PLAY(mario, MARIO_SWING_TRAIL, SPRITE_MARIO_SWING, ANIM_HOLD_LAST);
        self->state = swing_adv_catch;
    }
}

static void swing_adv_catch(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(mario);
    path_step(luigi);

    if (mario->pos.x >= luigi->pos.x)
    {
        play_sound(SE_TAKE_HOLD, -1);
        HERO_PLAY(mario, MARIO_SWING_AIR_SPIN_FAST, SPRITE_MARIO_SWING, ANIM_LOOP);
        HERO_PLAY(luigi, LUIGI_SWING_AIR_SPIN_FAST, SPRITE_LUIGI_SWING, ANIM_LOOP);

        mario->targetX = target->pos.x + target->ofsX * ONE_PIXEL;
        mario->targetY = target->pos.y + target->ofsY * ONE_PIXEL;
        mario->targetZ = target->pos.z + target->ofsZ * ONE_PIXEL + 48 * ONE_PIXEL;
        mario->pos.swingTurnDue = true;
        self->state = swing_adv_hover;
    }
}

/* Mario, whirling Luigi round, drifts until he is above the target. */
static void swing_adv_hover(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 easedX = (mario->pos.x * 230 + mario->targetX * 26) / 256;
    s32 easedY = (mario->pos.y * 230 + mario->targetY * 26) / 256;

    /* Mario drifts toward the spot above the target and rises a pixel each frame */
    mario->pos.x += (easedX - mario->baseX + mario->dx) / 2;
    mario->pos.y += (easedY - mario->baseY + mario->dy) / 2;
    mario->pos.z += ONE_PIXEL;

    luigi->pos.x = mario->pos.x;
    luigi->pos.y = mario->pos.y;
    luigi->pos.z = mario->pos.z;
    mario->dx = mario->pos.x - mario->baseX;
    mario->dy = mario->pos.y - mario->baseY;

    s32 dist = gSqrt(mario->dx * mario->dx + mario->dy * mario->dy);

    /* near the end of the drift, the swing turn effect shows once */
    if (dist < 0x10 && mario->pos.swingTurnDue)
    {
        mario->pos.swingTurnDue = false;
        effect_spawn_at(EFFECT_SWING_TURN, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL - 14, mario);
    }

    /* almost there: both spin in the air, and Mario is aimed to drop onto the target */
    if (dist < 9)
    {
        play_sound(SE_HEAVE, -1);
        HERO_PLAY(mario, MARIO_SWING_AIR_SPIN, SPRITE_MARIO_SWING, ANIM_LOOP);
        HERO_PLAY(luigi, LUIGI_SWING_AIR_SPIN, SPRITE_LUIGI_SWING, ANIM_LOOP);

        mario->dh = mario->pos.z - mario->baseZ;
        mario->targetZ = target->pos.z + target->ofsZ * ONE_PIXEL;
        mario->work[MASH_LANDED] = 1;
        self->state = swing_adv_drop;
    }
}

/* A press during the drop is too early and forfeits the item. */
static void swing_adv_drop(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->work[MASH_LANDED] != 0 && (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)) != 0)
    {
        battle_word_show(WORD_MISS, luigi, 22, 0);
        mario->work[MASH_LANDED] = 0;
    }

    mario->dh = (mario->dh * Q8(0.85) - (s32)(0.3 * 0x10000)) / 256;
    mario->pos.z += mario->dh;
    luigi->pos.z = mario->pos.z;

    if (mario->targetZ >= mario->pos.z)
    {
        luigi->path_start(11);
        mario->work[MASH_PRESSES] = 0;
        mario->work[MASH_BUTTON] = 1;
        mario->dh /= 2;
        luigi->timing &= 0xFFF;
        self->state = swing_adv_squash;
    }
}

/* ==========================================================================
 * Advanced form: Mario's press squashes the target
 * ========================================================================== */

/* They press the target flat; the first press of A or B in time goes on with the shaking. */
static void swing_adv_squash(Actor *self)
{
    s32 newVel;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pressStart = 0;
    s32 pathEnd = PATH_END;

    path_advance_flagged(luigi);
    s32 vel = mario->dh;

    /* Mario's speed drops each frame, by half once the target is squashed */
    if (target->sprite->scaleY < Q8(0.625))
        newVel = vel / 2;
    else
        newVel = vel * 243 / 256;

    mario->dh = newVel;
    mario->pos.z += mario->dh;
    luigi->pos.z = mario->pos.z;
    target->sprite->scaleY = DIV(luigi->pos.z - target->pos.z, target->ofsZ);

    /* the presses count once Mario has landed */
    if (mario->work[MASH_LANDED] != 0)
    {
        if (luigi->progress < pressEnd)
            luigi->arrived = 0;

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(0))
            {
                body_speed_slow(mario, luigi, target, 60);
                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            /* A or B shows for Luigi: a press in the window is a hit */
            if (luigi->step_in_window(pressStart, pathEnd))
            {
                hero_show_button(luigi, A_BUTTON | B_BUTTON, 0, -16, BUTTON_MASH);

                if ((gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)) != 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_HIT << 12;
                }
            }

            if (luigi->timing >> 12 == TIMING_PENDING)
            {
                if (luigi->step_reached(pressEnd))
                {
                    gWorld->pressDone |= A_BUTTON | B_BUTTON;
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                    hero_hide_button(luigi);
                }
                else if (luigi->progress <= pressEnd &&
                         (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)) != 0)
                {
                    gWorld->pressDone |= A_BUTTON | B_BUTTON;

                    if ((gWorld->pressDone & ~(A_BUTTON | B_BUTTON)) == 0)
                    {
                        luigi->timing &= 0xFFF;
                        luigi->timing |= TIMING_MISSED << 12;
                        body_speed_slow(mario, luigi, target, 100);
                        bros_undim_background();
                        hero_hide_button(luigi);
                    }
                }
            }
        }

        s32 result = luigi->timing >> 12;
        if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
        {
            luigi->timing &= 0xFFF;
            self->state = swing_adv_shake_start;
            self->state(self);
            return;
        }
    }

    /* the mash alternates: the next press has to be the other button */
    if (luigi->timing >> 12 == TIMING_HIT &&
        (gSys.keys[KEY_SLOT_GAME].pressed & mario->work[MASH_BUTTON]) != 0)
    {
        mario->work[MASH_PRESSES]++;
        mario->work[MASH_BUTTON] ^= A_BUTTON | B_BUTTON;
    }

    if (luigi->arrived)
        self->state = swing_adv_weak_hit;
}

/* Luigi hits the squashed target weakly once its picture is over, and both bros jump off it. */
static void swing_adv_weak_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_HIT, -1);

        /* The enemy is hit; both heroes jump off it, Luigi to the right and Mario mirroring him to the left */
        target->part->staysUp = 0;
        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_GRADE(SWING_HIT_ADV) |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->pos.count++;

        /* the weak-hit effect while the target is still up */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_WEAK_HIT_3, target->aim_x(), target->aim_y(), target->aim_z(), target);
        }

        /* the jump off the target */
        HERO_ACT(mario, HERO_JUMP);
        HERO_ACT(luigi, HERO_JUMP);
        luigi->sprite->flipX = 1;
        HERO_JUMP_TO(luigi, luigi->aim_x() + 40, luigi->aim_y(), 0, luigi->baseZ / ONE_PIXEL + 40, Q8(6.0));
        mario->targetX = mario->pos.x;
        self->state = swing_adv_weak_bounce;
    }
}

/* Both bros are in the air after the jump: Mario mirrors Luigi on the other side of the target until they
 * land. */
static void swing_adv_weak_bounce(Actor *self)
{
    /* The jump off the enemy, which goes back to its height */
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    /* the target stands up again, step by step */
    if (target->sprite->scaleY < Q8(1.0))
    {
        target->sprite->scaleY += 8;
        if (target->sprite->scaleY > Q8(1.0))
            target->sprite->scaleY = Q8(1.0);
    }

    mario->pos.x = mario->targetX * 2 - luigi->pos.x;
    mario->pos.y = luigi->pos.y;
    mario->pos.z = luigi->pos.z;

    /* at the top of the jump both fall */
    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)))
    {
        HERO_ACT(mario, HERO_FALL);
        HERO_ACT(luigi, HERO_FALL);
    }

    if (luigi->arrived)
    {
        /* both land: a sound, and the target is back to full height */
        play_sound(SE_FALL_FLAT, -1);
        target->sprite->scaleY = Q8(1.0);
        effect_spawn_at(EFFECT_LANDING, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);

        HERO_ACT(mario, HERO_LAND);
        HERO_ACT(luigi, HERO_LAND);
        self->state = swing_adv_weak_return;
    }
}

static void swing_adv_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

static void swing_adv_shake_start(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if ((gSys.keys[KEY_SLOT_GAME].pressed & mario->work[MASH_BUTTON]) != 0)
    {
        mario->work[MASH_PRESSES]++;
        mario->work[MASH_BUTTON] ^= A_BUTTON | B_BUTTON;
    }

    if (mario->sprite->animDone)
    {
        mario->path_start(80);
        self->state = swing_adv_shake;
    }
}

/* ==========================================================================
 * Advanced form: shaking the target for items
 * ========================================================================== */

/* Enough presses of A and B in turn make the target drop one of its two items, once per battle. The more
 * likely it drops them at all, the fewer presses it takes. */
static void swing_adv_shake(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(mario);

    PartTemplate *drops = target->part->tmpl;

    /* the two items of the target, with their weights */
    s32 weightTotal = drops->dropWeight1 + drops->dropWeight0;
    if (weightTotal != 0 && (gSys.keys[KEY_SLOT_GAME].pressed & mario->work[MASH_BUTTON]) != 0)
    {
        mario->work[MASH_PRESSES]++;
        mario->work[MASH_BUTTON] ^= A_BUTTON | B_BUTTON;

        /* the presses needed go down with the bros' level */
        u8 phase[3] = { 15, 10, 8 };
        if (target->part->turns.dropState == 0 &&
            DIV(phase[gWorld->brosLevel] * 8, weightTotal + 4) < mario->work[MASH_PRESSES])
        {
            u32 itemId;

            mario->work[MASH_BUTTON] = 0;
            body_speed_slow(mario, luigi, target, 100);
            hero_hide_button(luigi);
            bros_undim_background();
            battle_word_show(WORD_GREAT, mario, 40, -24);

            /* the item is chosen at random, by the weights */
            if (drops->dropWeight0 <= rand_below(weightTotal, mt19937_next()))
                itemId = drops->dropItem1;
            else
                itemId = drops->dropItem0;

            battle_change_goods(itemId, 1);
            target->part->turns.dropState = 1;
            u32 fxId = 0;

            /* the kind of item: goods, a badge, or pants, each with its own picture and text */
            u32 itemKind = itemId >> 7;
            if (itemKind == GOODS_ITEM)
            {
                fxId = gItemTable[itemId & 0x7F].icon + SPRITE_ITEM;
                info_line_show(*gItemTable[itemId & 0x7F].names[gSys.lang]);
                play_sound(SE_ITEM_USED, -1);
            }
            else if (itemKind == GOODS_BADGE)
            {
                fxId = SPRITE_STOLEN_BADGE;
                info_line_show(*gBadgeTable[itemId & 0x7F].names[gSys.lang]);
                play_sound(SE_ITEM_USED, -1);
            }
            else if (itemKind == GOODS_PANTS)
            {
                fxId = SPRITE_STOLEN_PANTS;
                info_line_show(*gPantsTable[itemId & 0x7F].names[gSys.lang]);
                play_sound(SE_ITEM_USED, -1);
            }

            if (fxId != 0)
            {
                Actor *fxObj = actor_spawn_child(mario, fxId, NULL);

                fxObj->pos.x = target->pos.x + target->ofsX * ONE_PIXEL;
                fxObj->pos.y = target->pos.y + target->ofsY * ONE_PIXEL;
                fxObj->pos.z = target->pos.z + target->ofsZ * ONE_PIXEL;
                fxObj->shadow = 1;

                if (IN_PLAY(fxObj))
                    fxObj->state = swing_item_jump;
            }
        }
    }

    if (mario->arrived)
    {
        /* the shaking is over: a bump, and a strong hit on the target */
        play_sound(SE_BUMP, -1);
        body_speed_slow(mario, luigi, target, 100);
        hero_hide_button(luigi);
        bros_undim_background();

        /* The enemy is hit; both heroes jump off it, Luigi to the right and Mario mirroring him to the left */
        target->part->staysUp = 0;
        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_GRADE(SWING_HIT_ADV) |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_GOOD_HIT_3, target->aim_x(), target->aim_y(), target->aim_z(), target);
        }

        HERO_ACT(mario, HERO_JUMP);
        HERO_ACT(luigi, HERO_JUMP);
        luigi->sprite->flipX = 1;
        HERO_JUMP_TO(luigi, luigi->aim_x() + 40, luigi->aim_y(), 0, luigi->baseZ / ONE_PIXEL + 40, Q8(6.0));
        mario->targetX = mario->pos.x;
        self->state = swing_adv_good_bounce;
    }
}

/* Both bros are in the air after a good shaking: Mario mirrors Luigi on the other side until they land. */
static void swing_adv_good_bounce(Actor *self)
{
    /* The jump off the enemy, which goes back to its height */
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    /* the target stands up again */
    if (target->sprite->scaleY < Q8(1.0))
    {
        target->sprite->scaleY += 8;
        if (target->sprite->scaleY > Q8(1.0))
            target->sprite->scaleY = Q8(1.0);
    }

    mario->pos.x = mario->targetX * 2 - luigi->pos.x;
    mario->pos.y = luigi->pos.y;
    mario->pos.z = luigi->pos.z;

    /* at the top of the jump both fall */
    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)))
    {
        HERO_ACT(mario, HERO_FALL);
        HERO_ACT(luigi, HERO_FALL);
    }

    if (luigi->arrived)
    {
        /* both land: a sound, and the target is back to full height */
        play_sound(SE_FALL_FLAT, -1);
        target->sprite->scaleY = Q8(1.0);
        effect_spawn_at(EFFECT_LANDING, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);

        HERO_ACT(mario, HERO_LAND);
        HERO_ACT(luigi, HERO_LAND);
        self->state = swing_adv_good_return;
    }
}

static void swing_adv_good_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

static void swing_item_jump(Actor *self)
{
    HERO_JUMP_TO(self, self->aim_x() - 30, self->aim_y(), 0, self->baseZ / ONE_PIXEL + 40, Q8(6.0));
    self->state = swing_item_fly;
}

static void swing_item_fly(Actor *self)
{
    path_step(self);

    if (self->arrived)
    {
        sprite_hide(self->sprite);
        self->state = swing_item_end;
    }
}

static void swing_item_end(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == NULL && luigi->state == NULL)
    {
        info_line_release();
        actor_release(self);
    }
}
