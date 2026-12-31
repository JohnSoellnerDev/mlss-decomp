/* The solo hand attack of Luigi, his Thunderhand (gLuigiSoloAttacks[2]). The spark charges over his hand
 * (Actor.handLight); a press once it is full makes a strong hit. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "struct/party.h"
#include "battle/bros/solo_hand.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/sound.h"

static void luigi_hand_walk(struct Actor *self);
static void luigi_hand_raise(struct Actor *self);
static void luigi_hand_charge(struct Actor *self);
static void luigi_hand_charged(struct Actor *self);
static void luigi_hand_weak_throw(struct Actor *self);
static void luigi_hand_weak_hit(struct Actor *self);
static void luigi_hand_weak_rest(struct Actor *self);
static void luigi_hand_weak_end(struct Actor *self);
static void luigi_hand_weak_return(struct Actor *self);
static void luigi_hand_good_throw(struct Actor *self);
static void luigi_hand_good_hit(struct Actor *self);
static void luigi_hand_good_rest(struct Actor *self);
static void luigi_hand_good_end(struct Actor *self);
static void luigi_hand_good_return(struct Actor *self);

s32 luigi_hand_start(struct Actor *self)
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
    self->state = luigi_hand_walk;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void luigi_hand_walk(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = (rand_below(4, mt19937_next()) * 0.1 + 0.4) * 256;
        self->sprite->animSpeed = (rand_below(4, mt19937_next()) * 0.1 + 0.4) * 16;
    }

    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = (rand_below(4, mt19937_next()) * 0.1 + 1.5) * 256;
        self->sprite->animSpeed = (rand_below(4, mt19937_next()) * 0.1 + 1.5) * 16;
    }

    play_sound(SE_BRO_RUN, -1);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX - 32,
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

    self->state = luigi_hand_raise;
}

static void luigi_hand_raise(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_THUNDER_SPARK, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HAND_RAISE, SPRITE_LUIGI_HAND, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->handLight = sprite_create(SPRITE_SPARK, HAND_LIGHT_GROW, 2, 1);
        luigi->path_start(82);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = luigi_hand_charge;
    }
}

static void luigi_hand_charge(struct Actor *self)
{
    struct Actor *luigi;
    struct Sprite *node;
    s32 pressEnd;
    s32 pressStart;
    struct Sprite *rec;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(luigi);
    node = luigi->handLight;
    sprite_show(node);
    node->x = luigi->sprite->x + 20;
    node->y = luigi->sprite->y - 14;
    node->depth = luigi->sprite->depth - 1;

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
        self->state = luigi_hand_weak_throw;
        self->state(self);

        return;
    }

    if (!luigi->arrived)
        return;

    play_sound(SE_THUNDER_READY, -1);
    rec = luigi->handLight;

    sprite_set_anim(rec, HAND_LIGHT_FULL, -1, NULL, 0);
    rec->endMode = ANIM_LOOP;
    luigi->path_start(120);

    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

    self->state = luigi_hand_charged;
}

static void luigi_hand_charged(struct Actor *self)
{
    struct Actor *luigi;
    struct Sprite *node;
    s32 pressEnd;
    s32 pressStart;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(luigi);
    node = luigi->handLight;
    sprite_show(node);
    node->x = luigi->sprite->x + 20;
    node->y = luigi->sprite->y - 14;
    node->depth = luigi->sprite->depth - 1;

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
        self->state = luigi_hand_good_throw;
        self->state(self);

        return;
    }

    if (luigi->arrived)
        self->state = luigi_hand_weak_throw;
}

static void luigi_hand_weak_throw(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    sound_stop_song(SE_THUNDER_SPARK);
    sound_stop_song(SE_THUNDER_READY);
    play_sound(SE_THUNDER_BOLT, -1);
    hidden_sprite_release(luigi->handLight);
    luigi->handLight = NULL;
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, HAND_FAIL, SPRITE_LUIGI_HAND, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(8);

    self->state = luigi_hand_weak_hit;
}

static void luigi_hand_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;

    target = self->target;
    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_SOLO | (0 << 8) | HIT_THUNDER | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        luigi->count++;

        self->state = luigi_hand_weak_rest;
    }
}

static void luigi_hand_weak_rest(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(15);

        self->state = luigi_hand_weak_end;
    }
}

static void luigi_hand_weak_end(struct Actor *self)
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

        self->state = luigi_hand_weak_return;
    }
}

static void luigi_hand_weak_return(struct Actor *self)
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

static void luigi_hand_good_throw(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    sound_stop_song(SE_THUNDER_READY);
    play_sound(SE_THUNDER_THROW, -1);
    hidden_sprite_release(luigi->handLight);
    luigi->handLight = NULL;
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, HAND_THROW, SPRITE_LUIGI_HAND, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->path_start(1);

    self->state = luigi_hand_good_hit;
}

static void luigi_hand_good_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;

    target = self->target;
    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_SOLO | (1 << 8) | HIT_THUNDER | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        luigi->count++;

        self->state = luigi_hand_good_rest;
    }
}

static void luigi_hand_good_rest(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(18);

        self->state = luigi_hand_good_end;
    }
}

static void luigi_hand_good_end(struct Actor *self)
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

        self->state = luigi_hand_good_return;
    }
}

static void luigi_hand_good_return(struct Actor *self)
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
