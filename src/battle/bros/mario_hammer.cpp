/* The solo hammer attack of Mario (gMarioSoloAttacks[1]): he walks up to the target, holds the hammer up and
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

static void mario_hammer_walk(struct Actor *self);
static void mario_hammer_arrive(struct Actor *self);
static void mario_hammer_raise(struct Actor *self);
static void mario_hammer_raised(struct Actor *self);
static void mario_hammer_hold(struct Actor *self);
static void mario_hammer_wait_press(struct Actor *self);
static void mario_hammer_weak_hit(struct Actor *self);
static void mario_hammer_weak_rest(struct Actor *self);
static void mario_hammer_weak_end(struct Actor *self);
static void mario_hammer_weak_return(struct Actor *self);
static void mario_hammer_good_swing(struct Actor *self);
static void mario_hammer_good_hit(struct Actor *self);
static void mario_hammer_good_rest(struct Actor *self);
static void mario_hammer_good_put_away(struct Actor *self);
static void mario_hammer_good_end(struct Actor *self);
static void mario_hammer_good_return(struct Actor *self);

u32 mario_hammer_start(struct Actor *self)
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
    self->state = mario_hammer_walk;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void mario_hammer_walk(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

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

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX - 32,
                     target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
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

    self->state = mario_hammer_arrive;
}

static void mario_hammer_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        mario->path_start(8);

        self->state = mario_hammer_raise;
    }
}

static void mario_hammer_raise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = mario_hammer_raised;
    }
}

static void mario_hammer_raised(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

    if (marioPart->body.sprite->animDone)
    {
        if (marioPart->body.side == SIDE_HERO || marioPart->body.side == SIDE_ENEMY)
        {
            marioPart->body.motionStart = DIV(PATH_END, 4);
            marioPart->body.progress = 0;
            marioPart->body.arrived = 0;
        }

        self->state = mario_hammer_hold;
    }
}

static void mario_hammer_hold(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        play_sound(SE_SOFT_LANDING, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->path_start(20);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = mario_hammer_wait_press;
    }
}

/* 20 frames to press A in; without a press the hammer drops by itself. */
static void mario_hammer_wait_press(struct Actor *self)
{
    struct Actor *mario;
    s32 pressEnd;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(mario);
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_in_window(pressStart, pressEnd) && (gSys.keys[1].pressed & A_BUTTON))
            (mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12));
        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= A_BUTTON;

                mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);
            }
            else if (mario->progress <= pressEnd &&
                     ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON))))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                    (mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12));
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = mario_hammer_good_swing;
        self->state(self);

        return;
    }

    if (!mario->arrived)
        return;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HAMMER_BREAK, SPRITE_MARIO_HAMMER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    mario->path_start(8);

    self->state = mario_hammer_weak_hit;
}

static void mario_hammer_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 chance = 0;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);

        mario->statusArg = chance;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_SOLO | (0 << 8) | HIT_AS_HAMMER | HIT_PIERCES |
                           HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        mario->count++;

        self->state = mario_hammer_weak_rest;
    }
}

static void mario_hammer_weak_rest(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        mario->path_start(15);

        self->state = mario_hammer_weak_end;
    }
}

static void mario_hammer_weak_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->path_start(2);

        self->state = mario_hammer_weak_return;
    }
}

static void mario_hammer_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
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

static void mario_hammer_good_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HAMMER_STRIKE, SPRITE_MARIO_HAMMER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    mario->path_start(1);

    self->state = mario_hammer_good_hit;
}

static void mario_hammer_good_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 chance = 0;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);

        mario->statusArg = chance;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_SOLO | (1 << 8) | HIT_AS_HAMMER | HIT_PIERCES |
                           HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        mario->count++;

        self->state = mario_hammer_good_rest;
    }
}

static void mario_hammer_good_rest(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_LEAN, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->path_start(18);

        self->state = mario_hammer_good_put_away;
    }
}

static void mario_hammer_good_put_away(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_PUT_AWAY, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = mario_hammer_good_end;
    }
}

static void mario_hammer_good_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->path_start(2);

        self->state = mario_hammer_good_return;
    }
}

static void mario_hammer_good_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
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
