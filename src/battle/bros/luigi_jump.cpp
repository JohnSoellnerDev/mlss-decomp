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
    target->motionSpeed = FIXED(1);
    luigi->motionSpeed = FIXED(1);
    mario->motionSpeed = FIXED(1);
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
        self->motionSpeed = FIXED(160) / 100;
        self->sprite->animSpeed = 160 * 16 / 100;
    }

    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = FIXED(40) / 100;
        self->sprite->animSpeed = 40 * 16 / 100;
    }

    effect_spawn_at(EFFECT_JUMP_PUFF, TO_PIXELS(luigi->posX), TO_PIXELS(luigi->posY), TO_PIXELS(luigi->posZ),
                    luigi);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        struct ActorPart *part = luigi->part;

        path_set_end(luigi, TO_PIXELS(part->homeX) + 35, TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ), -1);

        path_set_speed(luigi, FIXED(2));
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
            path_set_end(luigi, TO_PIXELS(target->baseX) + target->ofsX,
                         TO_PIXELS(target->baseY) + target->ofsY, TO_PIXELS(target->baseZ) + target->ofsZ,
                         -1);

            path_set_height_over(luigi, target, 42);
            path_set_jump_speed(luigi, FIXED(6.5));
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

        if (target->baseZ > PIXELS(8))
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
    luigi->statusExtra = FIXED(1);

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
            path_set_end(luigi, TO_PIXELS(luigi->baseX) + luigi->ofsX - 56,
                         TO_PIXELS(luigi->baseY) + luigi->ofsY, 0, -1);

            luigi->arcHeight = TO_PIXELS(luigi->baseZ) + 16;
            path_set_jump_speed(luigi, FIXED(6));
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

        effect_spawn_at(EFFECT_FALL_FLAT, TO_PIXELS(luigi->posX), TO_PIXELS(luigi->posY),
                        TO_PIXELS(luigi->posZ), luigi);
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
            path_set_end(mario, TO_PIXELS(home->homeX), TO_PIXELS(home->homeY), TO_PIXELS(home->homeZ), -1);
            path_set_speed(mario, FIXED(3.6));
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
            path_set_end(luigi, TO_PIXELS(home->homeX), TO_PIXELS(home->homeY), TO_PIXELS(home->homeZ), -1);
            path_set_speed(luigi, FIXED(3.6));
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
    if (target->state == NULL && target->baseZ > PIXELS(8))
    {
        target->target = self;
        if (target->side == SIDE_HERO || target->side == SIDE_ENEMY)
            target->state = luigi_jump_target_hit;
    }

    play_sound(SE_HIT, -1);
    luigi->statusArg = 0;
    luigi->statusExtra = FIXED(1);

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
            path_set_end(luigi, TO_PIXELS(luigi->part->homeX), TO_PIXELS(luigi->part->homeY),
                         TO_PIXELS(luigi->part->homeZ), -1);

            luigi->arcHeight = TO_PIXELS(luigi->baseZ) + 26;
            path_set_jump_speed(luigi, FIXED(8.5));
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
            path_set_end(mario, TO_PIXELS(home->homeX), TO_PIXELS(home->homeY), TO_PIXELS(home->homeZ), -1);
            path_set_speed(mario, FIXED(4));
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

        effect_spawn_at(EFFECT_LANDING, TO_PIXELS(luigi->posX), TO_PIXELS(luigi->posY),
                        TO_PIXELS(luigi->posZ), luigi);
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
    self->dh = -FIXED(1.7);
    self->state = luigi_jump_target_sink;
}

static void luigi_jump_target_sink(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    self->dh += FIXED(0.15);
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
        path_set_end(self, TO_PIXELS(home->homeX), TO_PIXELS(home->homeY), TO_PIXELS(home->homeZ), -1);
        path_set_speed(self, FIXED(1));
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
