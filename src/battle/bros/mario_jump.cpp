/* The solo jump of Mario (gMarioSoloAttacks[0]). A press just before the landing makes the hit a good one. */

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

/* Actor.dh when a body starts its fall: -0x1B3 in 8.8 fixed point, eased back toward 0 each frame */
#define BODY_SPEED_Z_START -0x1B3

static void mario_jump_step_forward(struct Actor *self);
static void mario_jump_arrive(struct Actor *self);
static void mario_jump_wind_up(struct Actor *self);
static void mario_jump_leap(struct Actor *self);
static void mario_jump_fly(struct Actor *self);
static void mario_jump_weak_pause(struct Actor *self);
static void mario_jump_weak_bounce(struct Actor *self);
static void mario_jump_weak_land(struct Actor *self);
static void mario_jump_weak_return(struct Actor *self);
static void mario_jump_good_hit(struct Actor *self);
static void mario_jump_good_pause(struct Actor *self);
static void mario_jump_good_bounce(struct Actor *self);
static void mario_jump_good_land(struct Actor *self);
static void mario_jump_good_end(struct Actor *self);
static void mario_jump_target_hit(struct Actor *self);
static void mario_jump_target_sink(struct Actor *self);
static void mario_jump_target_return(struct Actor *self);

u32 mario_jump_start(struct Actor *self)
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
    self->state = mario_jump_step_forward;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void mario_jump_step_forward(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;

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

    effect_spawn_at(EFFECT_JUMP_PUFF, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                    mario->posZ / ONE_PIXEL, mario);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        struct ActorPart *part = mario->part;

        path_set_end(mario, part->homeX / ONE_PIXEL + 24, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL,
                     -1);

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

    self->state = mario_jump_arrive;
}

static void mario_jump_arrive(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (mario->arrived)
    {
        mario->path_start(2);

        self->state = mario_jump_wind_up;
    }
}

static void mario_jump_wind_up(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_advance_flagged(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_WIND_UP, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_WIND_UP, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = mario_jump_leap;
    }
}

static void mario_jump_leap(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ,
                         -1);

            path_set_height_over(mario, target, 38);
            path_set_jump_speed(mario, 0x680);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_JUMP, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = mario_jump_fly;
    }
}

/* On the way to the target, waiting for the A button. A target in the air (more than 8 px up) sinks under
 * Mario's weight. */
static void mario_jump_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;
    s32 pressStart;
    s32 pathEnd;
    s32 pressEnd;
    s32 perFrame;
    s32 result;
    s32 x;
    s32 dx;
    s32 dy;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    pressStart = PATH_END;
    pathEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    pressStart -= perFrame * 8;
    pressEnd = perFrame * 4 + pathEnd;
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

    s32 timing = mario->timing >> 12;

    if (timing != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && timing > TIMING_MISSED)

    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = mario_jump_good_hit;
        self->state(self);

        return;
    }

    x = pressStart;

    if (x < 0)
        x = 0;
    if (x > S16_MAX)
        x = S16_MAX;
    if (mario->step_reached_at(x))
        battle_raise_events(BATTLE_EVENT_CUE);

    dx = mario->dhStep;
    dy = mario->ground;

    x = DIV(dy << 14, dx);
    if (mario->step_reached_at(x) && (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (mario->step_reached(PATH_END))
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STOMP, SPRITE_MARIO, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (target->baseZ > 8 * ONE_PIXEL)
        {
            target->target = mario;
            if (target->side == SIDE_HERO || target->side == SIDE_ENEMY)
                target->state = mario_jump_target_hit;
        }
    }

    if (!mario->arrived)
        return;

    play_sound(SE_STOMP, -1);
    mario->statusArg = 0;
    mario->statusExtra = 0x100;

    result = bro_attack_hit(mario, target, 0, 0,
                            HIT_MARIO | HIT_JUMP | HIT_SOLO | (0 << 8) | HIT_AS_JUMP | HIT_REACHES |
                                HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    mario->count++;

    if (result == ATTACK_ON_SPIKES)
        hero_start_return(mario);
    else
        self->state = mario_jump_weak_pause;
}

static void mario_jump_weak_pause(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->animDone)
    {
        mario->path_start(0);

        self->state = mario_jump_weak_bounce;
    }
}

static void mario_jump_weak_bounce(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_advance_flagged(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX - 46,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 16;
            path_set_jump_speed(mario, 0x633);
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = mario_jump_weak_land;
    }
}

static void mario_jump_weak_land(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    s32 whole = mario->dhStep;
    s32 rise = mario->ground;
    if (mario->step_reached_at(DIV(rise << 14, whole)))
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }
    }

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_HURT_BACKWARDS, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_FALL_FLAT, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        self->state = mario_jump_weak_return;
    }
}

static void mario_jump_weak_return(struct Actor *self)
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
            path_set_speed(mario, 0x3CC);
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
            path_set_speed(luigi, 0x3CC);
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

static void mario_jump_good_hit(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    if (target->state == NULL && target->baseZ > 8 * ONE_PIXEL)
    {
        target->target = self;
        if (target->side == SIDE_HERO || target->side == SIDE_ENEMY)
            target->state = mario_jump_target_hit;
    }

    play_sound(SE_HIT, -1);
    mario->statusArg = 0;
    mario->statusExtra = 0x100;

    result = bro_attack_hit(mario, target, 0, 0,
                            HIT_MARIO | HIT_JUMP | HIT_SOLO | (1 << 8) | HIT_AS_JUMP | HIT_REACHES |
                                HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    mario->count++;

    if (result == ATTACK_ON_SPIKES)
        hero_start_return(mario);
    else
        self->state = mario_jump_good_pause;
}

static void mario_jump_good_pause(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->animDone)
    {
        mario->path_start(6);

        self->state = mario_jump_good_bounce;
    }
}

/* Mario jumps all the way back to his place. */
static void mario_jump_good_bounce(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_advance_flagged(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                         mario->part->homeZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 22;
            path_set_jump_speed(mario, 0x833);
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = mario_jump_good_land;
    }
}

/* Luigi goes home as soon as Mario starts to fall. */
static void mario_jump_good_land(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    s32 whole = mario->dhStep;
    s32 rise = mario->ground;
    if (mario->step_reached_at(DIV(rise << 14, whole)))
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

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

    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_LAND, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        self->state = mario_jump_good_end;
    }
}

static void mario_jump_good_end(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = NULL;
        self->drawGroup = 0;
    }
}

static void mario_jump_target_hit(struct Actor *self)
{
    self->dh = BODY_SPEED_Z_START;
    self->state = mario_jump_target_sink;
}

/* A target in the air sinks, ever slower, and an enemy it stands on with it; then it goes back to its
 * place. */
static void mario_jump_target_sink(struct Actor *self)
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

    self->state = mario_jump_target_return;
}

static void mario_jump_target_return(struct Actor *self)
{
    path_step(self);
    if (self->arrived)
    {
        self->state = NULL;
        self->drawGroup = 0;
    }
}
