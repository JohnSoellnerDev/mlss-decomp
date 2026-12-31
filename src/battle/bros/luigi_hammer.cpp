/* The solo hammer attack of Luigi (gLuigiSoloAttacks[1]): he walks up to the target, holds the hammer up and
 * swings it on the button. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "struct/party.h"
#include "battle/bros/solo_hammer.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/script.h"
#include "struct/world.h"
#include "system/sound.h"

static void luigi_hammer_walk(struct Actor *self);
static void luigi_hammer_arrive(struct Actor *self);
static void luigi_hammer_raise(struct Actor *self);
static void luigi_hammer_raised(struct Actor *self);
static void luigi_hammer_hold(struct Actor *self);
static void luigi_hammer_wait_press(struct Actor *self);
static void luigi_hammer_weak_hit(struct Actor *self);
static void luigi_hammer_weak_rest(struct Actor *self);
static void luigi_hammer_weak_end(struct Actor *self);
static void luigi_hammer_weak_return(struct Actor *self);
static void luigi_hammer_good_swing(struct Actor *self);
static void luigi_hammer_good_hit(struct Actor *self);
static void luigi_hammer_good_rest(struct Actor *self);
static void luigi_hammer_good_put_away(struct Actor *self);
static void luigi_hammer_good_end(struct Actor *self);
static void luigi_hammer_good_return(struct Actor *self);

u32 luigi_hammer_start(struct Actor *self)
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
    self->state = luigi_hammer_walk;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void luigi_hammer_walk(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = 0x5000 / 100;
        self->sprite->animSpeed = 80 * 16 / 100;
    }

    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = 0xA000 / 100;
        self->sprite->animSpeed = 160 * 16 / 100;
    }

    play_sound(SE_BRO_RUN, -1);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX - 40,
                     target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
        path_set_speed(luigi, 0x300);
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

    self->state = luigi_hammer_arrive;
}

static void luigi_hammer_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
    {
        luigi->path_start(11);

        self->state = luigi_hammer_raise;
    }
}

static void luigi_hammer_raise(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HAMMER_RAISE, SPRITE_LUIGI_HAMMER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = luigi_hammer_raised;
    }
}

static void luigi_hammer_raised(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(4);

        self->state = luigi_hammer_hold;
    }
}

static void luigi_hammer_hold(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        play_sound(SE_SOFT_LANDING, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HAMMER_HOLD, SPRITE_LUIGI_HAMMER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(20);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = luigi_hammer_wait_press;
    }
}

static void luigi_hammer_wait_press(struct Actor *self)
{
    struct Actor *luigi;
    s32 pressEnd;
    s32 pressStart;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(luigi);
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_in_window(pressStart, pressEnd) && (gSys.keys[1].pressed & B_BUTTON))
            (luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12));
        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;

                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);
            }
            else if (luigi->progress <= pressEnd &&
                     ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON))))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                    (luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12));
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = luigi_hammer_good_swing;
        self->state(self);

        return;
    }

    if (!luigi->arrived)
        return;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, HAMMER_BREAK, SPRITE_LUIGI_HAMMER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(8);

    self->state = luigi_hammer_weak_hit;
}

static void luigi_hammer_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 chance = 0;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);

        luigi->statusArg = chance;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_SOLO | (0 << 8) | HIT_AS_HAMMER | HIT_PIERCES |
                           HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        luigi->count++;

        self->state = luigi_hammer_weak_rest;
    }
}

static void luigi_hammer_weak_rest(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(15);

        self->state = luigi_hammer_weak_end;
    }
}

static void luigi_hammer_weak_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STAND, OWN_SPRITE, 0);
            luigi->sprite->flipX = 0;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(2);

        self->state = luigi_hammer_weak_return;
    }
}

static void luigi_hammer_weak_return(struct Actor *self)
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

static void luigi_hammer_good_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, HAMMER_STRIKE, SPRITE_LUIGI_HAMMER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(1);

    self->state = luigi_hammer_good_hit;
}

static void luigi_hammer_good_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 chance = 0;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);

        luigi->statusArg = chance;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_SOLO | (1 << 8) | HIT_AS_HAMMER | HIT_PIERCES |
                           HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        luigi->count++;

        self->state = luigi_hammer_good_rest;
    }
}

static void luigi_hammer_good_rest(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HAMMER_LEAN, SPRITE_LUIGI_HAMMER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(20);

        self->state = luigi_hammer_good_put_away;
    }
}

static void luigi_hammer_good_put_away(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HAMMER_PUT_AWAY, SPRITE_LUIGI_HAMMER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = luigi_hammer_good_end;
    }
}

static void luigi_hammer_good_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STAND, OWN_SPRITE, 0);
            luigi->sprite->flipX = 0;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->path_start(2);

        self->state = luigi_hammer_good_return;
    }
}

static void luigi_hammer_good_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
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
