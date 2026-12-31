/* The solo jump of Luigi (gLuigiSoloAttacks[0]). A press just before the landing makes the hit a good one. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/bros/hero_moves.h"
#include "struct/party.h"
#include "battle/bros/solo_jump.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

static void luigi_jump_step_forward(struct Actor *self);
static void luigi_jump_arrive(struct Actor *self);
static void luigi_jump_wind_up(struct Actor *self);
static void luigi_jump_leap(struct Actor *self);
static void luigi_jump_fly(struct Actor *self);
static void luigi_jump_weak_pause(struct Actor *self);
static void luigi_jump_weak_bounce(struct Actor *self);
static void luigi_jump_weak_land(struct Actor *self);
static void luigi_jump_weak_return(struct Actor *self);
static void luigi_jump_good_hit(struct Actor *self);
static void luigi_jump_good_pause(struct Actor *self);
static void luigi_jump_good_bounce(struct Actor *self);
static void luigi_jump_good_land(struct Actor *self);
static void luigi_jump_good_end(struct Actor *self);
static void luigi_jump_target_hit(struct Actor *self);
static void luigi_jump_target_sink(struct Actor *self);
static void luigi_jump_target_return(struct Actor *self);

u32 luigi_jump_start(struct Actor *self)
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
    self->state = luigi_jump_step_forward;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void luigi_jump_step_forward(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = 0xA000 / 100;
        self->sprite->animSpeed = 160 * 16 / 100;
    }

    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = 0x2800 / 100;
        self->sprite->animSpeed = 40 * 16 / 100;
    }

    effect_spawn_at(EFFECT_JUMP_PUFF, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                    luigi->posZ / ONE_PIXEL, luigi);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        struct ActorPart *part = luigi->part;

        path_set_end(luigi, part->homeX / ONE_PIXEL + 35, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL,
                     -1);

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

    self->state = luigi_jump_arrive;
}

static void luigi_jump_arrive(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    if (luigi->arrived)
    {
        luigi->path_start(2);

        self->state = luigi_jump_wind_up;
    }
}

static void luigi_jump_wind_up(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_WIND_UP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_WIND_UP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = luigi_jump_leap;
    }
}

static void luigi_jump_leap(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ,
                         -1);

            path_set_height_over(luigi, target, 42);
            path_set_jump_speed(luigi, 0x680);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = luigi_jump_fly;
    }
}

static void luigi_jump_fly(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pathEnd;
    s32 pressEnd;
    s32 perFrame;
    s32 result;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    pathEnd = PATH_END;

    path_step(luigi);
    perFrame = luigi->motionStart;
    pressStart -= perFrame * 8;
    pressEnd = perFrame * 4 + pathEnd;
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

    s32 timing = luigi->timing >> 12;

    if (timing != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd) && timing > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = luigi_jump_good_hit;
        self->state(self);

        return;
    }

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

    if (luigi->step_reached(pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (luigi->step_reached(PATH_END))
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STOMP, SPRITE_LUIGI, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (target->baseZ > 8 * ONE_PIXEL)
        {
            target->target = self;
            if (target->side == SIDE_HERO || target->side == SIDE_ENEMY)
                target->state = luigi_jump_target_hit;
        }
    }

    if (!luigi->arrived)
        return;

    play_sound(SE_STOMP, -1);
    luigi->statusArg = 0;
    luigi->statusExtra = 0x100;

    result = bro_attack_hit(luigi, target, 0, 0,
                            HIT_LUIGI | HIT_JUMP | HIT_SOLO | (0 << 8) | HIT_AS_JUMP | HIT_REACHES |
                                HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    luigi->count++;

    if (result == ATTACK_ON_SPIKES)
        hero_start_return(luigi);
    else
        self->state = luigi_jump_weak_pause;
}

static void luigi_jump_weak_pause(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
    {
        luigi->path_start(0);

        self->state = luigi_jump_weak_bounce;
    }
}

static void luigi_jump_weak_bounce(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX - 56,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 16;
            path_set_jump_speed(luigi, 0x600);
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = luigi_jump_weak_land;
    }
}

static void luigi_jump_weak_land(struct Actor *self)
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
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_BACKWARDS, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_FALL_FLAT, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        self->state = luigi_jump_weak_return;
    }
}

static void luigi_jump_weak_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x399);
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
            path_set_speed(luigi, 0x399);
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

static void luigi_jump_good_hit(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *target;
    s32 result;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    if (target->state == NULL && target->baseZ > 8 * ONE_PIXEL)
    {
        target->target = self;
        if (target->side == SIDE_HERO || target->side == SIDE_ENEMY)
            target->state = luigi_jump_target_hit;
    }

    play_sound(SE_HIT, -1);
    luigi->statusArg = 0;
    luigi->statusExtra = 0x100;

    result = bro_attack_hit(luigi, target, 0, 0,
                            HIT_LUIGI | HIT_JUMP | HIT_SOLO | (1 << 8) | HIT_AS_JUMP | HIT_REACHES |
                                HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    luigi->count++;

    if (result == ATTACK_ON_SPIKES)
        hero_start_return(luigi);
    else
        self->state = luigi_jump_good_pause;
}

static void luigi_jump_good_pause(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
    {
        luigi->path_start(6);

        self->state = luigi_jump_good_bounce;
    }
}

static void luigi_jump_good_bounce(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                         luigi->part->homeZ / ONE_PIXEL, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 26;
            path_set_jump_speed(luigi, 0x880);
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = luigi_jump_good_land;
    }
}

static void luigi_jump_good_land(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)))
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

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

    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_LAND, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_LANDING, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        self->state = luigi_jump_good_end;
    }
}

static void luigi_jump_good_end(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STAND, OWN_SPRITE, 0);
            luigi->sprite->flipX = 0;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        self->state = NULL;
        self->drawGroup = 0;
    }
}

static void luigi_jump_target_hit(struct Actor *self)
{
    self->dh = -0x1B3;
    self->state = luigi_jump_target_sink;
}

static void luigi_jump_target_sink(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    self->dh += 0x26;
    if (self->dh < 0)
    {
        self->posZ += self->dh;
        if (target->baseZ == target->posZ)
            target->posZ = target->baseZ + self->dh;
        return;
    }

    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
    {
        struct ActorPart *home = self->part;
        path_set_end(self, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL, -1);
        path_set_speed(self, 0x100);
    }

    self->state = luigi_jump_target_return;
}

static void luigi_jump_target_return(struct Actor *self)
{
    path_step(self);
    if (self->arrived)
    {
        self->state = NULL;
        self->drawGroup = 0;
    }
}
