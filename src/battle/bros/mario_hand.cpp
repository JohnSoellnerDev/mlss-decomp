/* The solo hand attack of Mario, his Firebrand (gMarioSoloAttacks[2]). The flame charges over his hand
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

static void mario_hand_walk(struct Actor *self);
static void mario_hand_raise(struct Actor *self);
static void mario_hand_charge(struct Actor *self);
static void mario_hand_charged(struct Actor *self);
static void mario_hand_weak_throw(struct Actor *self);
static void mario_hand_weak_hit(struct Actor *self);
static void mario_hand_weak_rest(struct Actor *self);
static void mario_hand_weak_end(struct Actor *self);
static void mario_hand_weak_return(struct Actor *self);
static void mario_hand_good_throw(struct Actor *self);
static void mario_hand_good_hit(struct Actor *self);
static void mario_hand_good_rest(struct Actor *self);
static void mario_hand_good_end(struct Actor *self);
static void mario_hand_good_return(struct Actor *self);

s32 mario_hand_start(struct Actor *self)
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
    self->state = mario_hand_walk;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

/* The weight changes the speed at random here: 0.4 to 0.7 times the normal one when Mario is heavy, 1.5 to
 * 1.8 times when he is light. */
static void mario_hand_walk(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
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

    self->state = mario_hand_raise;
}

static void mario_hand_raise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_HAND_CHARGE, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAND_RAISE, SPRITE_MARIO_HAND, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->handLight = sprite_create(SPRITE_FLAME, HAND_LIGHT_GROW, 2, 1);
        mario->path_start(70);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = mario_hand_charge;
    }
}

/* The first 70 frames: a press is too early and hits weakly. */
static void mario_hand_charge(struct Actor *self)
{
    struct Actor *mario;
    struct Sprite *node;
    s32 pressEnd;
    s32 pressStart;
    struct Sprite *spr;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(mario);
    node = mario->handLight;
    sprite_show(node);
    node->x = mario->sprite->x + 20;
    node->y = mario->sprite->y - 14;
    node->depth = mario->sprite->depth - 1;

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
        self->state = mario_hand_weak_throw;
        self->state(self);

        return;
    }

    if (!mario->arrived)
        return;

    play_sound(SE_HAND_FULL, -1);
    spr = mario->handLight;
    sprite_set_anim(spr, HAND_LIGHT_FULL, -1, NULL, 0);
    spr->endMode = ANIM_LOOP;
    mario->path_start(120);

    mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);

    self->state = mario_hand_charged;
}

/* The flame has its full size: 120 frames to press A in. */
static void mario_hand_charged(struct Actor *self)
{
    struct Actor *mario;
    struct Sprite *node;
    s32 pressEnd;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(mario);
    node = mario->handLight;
    sprite_show(node);
    node->x = mario->sprite->x + 20;
    node->y = mario->sprite->y - 14;
    node->depth = mario->sprite->depth - 1;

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
        self->state = mario_hand_good_throw;
        self->state(self);

        return;
    }

    if (mario->arrived)
        self->state = mario_hand_weak_throw;
}

static void mario_hand_weak_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    play_sound(SE_SHOT_BURST, -1);
    hidden_sprite_release(mario->handLight);
    mario->handLight = NULL;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HAND_FAIL, SPRITE_MARIO_HAND, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    mario->path_start(2);

    self->state = mario_hand_weak_hit;
}

static void mario_hand_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target;

    target = self->target;
    path_advance_flagged(mario);
    if (mario->arrived)
    {
        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_SOLO | (0 << 8) | HIT_FIRE | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        mario->count++;

        self->state = mario_hand_weak_rest;
    }
}

static void mario_hand_weak_rest(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        mario->path_start(15);

        self->state = mario_hand_weak_end;
    }
}

static void mario_hand_weak_end(struct Actor *self)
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

        self->state = mario_hand_weak_return;
    }
}

static void mario_hand_weak_return(struct Actor *self)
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

static void mario_hand_good_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    play_sound(SE_FIRE_BALL, -1);
    hidden_sprite_release(mario->handLight);
    mario->handLight = NULL;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HAND_THROW, SPRITE_MARIO_HAND, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    mario->path_start(2);

    self->state = mario_hand_good_hit;
}

static void mario_hand_good_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target;

    target = self->target;
    path_advance_flagged(mario);
    if (mario->arrived)
    {
        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_SOLO | (1 << 8) | HIT_FIRE | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        mario->count++;

        self->state = mario_hand_good_rest;
    }
}

static void mario_hand_good_rest(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        mario->path_start(18);

        self->state = mario_hand_good_end;
    }
}

static void mario_hand_good_end(struct Actor *self)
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

        self->state = mario_hand_good_return;
    }
}

static void mario_hand_good_return(struct Actor *self)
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
