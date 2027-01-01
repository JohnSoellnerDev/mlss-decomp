/* Attacks of Hermie III: he slams a claw, or spits shots. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/hermie.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum SpitWork
{
    SPIT_SHOTS,
    SPIT_SPEED,
    SPIT_PAUSE /* frames between them */
};

/* bobs up and down on its way */
enum BobWork
{
    BOB_SPEED,
    BOB_PHASE /* 256 for a full turn */
};

/* All parts of Hermie, his claws too, play the action with the same number. */
enum HermieAction
{
    HERMIE_STANDS = 0,
    HERMIE_FAR_CLAW_REACHES_OUT = 7,
    HERMIE_FAR_CLAW_OPENS = 8,
    HERMIE_FAR_CLAW_DRAWS_BACK = 9,
    HERMIE_FAR_CLAW_STRIKES = 10,
    HERMIE_FAR_CLAW_SNAPS = 12, /* then it goes back */

    HERMIE_NEAR_CLAW_REACHES_OUT = 13,
    HERMIE_NEAR_CLAW_OPENS = 14,
    HERMIE_NEAR_CLAW_DRAWS_BACK = 15,
    HERMIE_NEAR_CLAW_STRIKES = 16,
    HERMIE_NEAR_CLAW_SNAPS = 18,

    HERMIE_STANDS_STILL = 20, /* one picture, before he spits */
    HERMIE_STRETCHES_UP = 21,
    HERMIE_SPITS = 22,
    HERMIE_FAR_CLAW_WINDS_UP = 30,
    HERMIE_NEAR_CLAW_WINDS_UP = 31
};

enum HermieShotAction
{
    HERMIE_SHOT_FLIES = 0,
    HERMIE_SHOT_APPEARS = 1
};

/* work[TURN_SIDE]: the claw he strikes with */
enum HermieClaw
{
    CLAW_FAR = 0,
    CLAW_NEAR = 1
};

/* Rows for actor_spawn_hitbox */
enum HermieHitbox
{
    HITBOX_HERMIE_FAR_CLAW_STRIKES = 0x163A,
    HITBOX_HERMIE_FAR_CLAW_SNAPS = 0x1660,
    HITBOX_HERMIE_NEAR_CLAW_STRIKES = 0x16BC,
    HITBOX_HERMIE_NEAR_CLAW_SNAPS = 0x16E2
};

enum HermieEffect
{
    EFFECT_HERMIE_SPIT_START = 0x1DE6, /* the screen gets dark for a moment */
    EFFECT_HERMIE_SPITS = 0x1DF0,
    EFFECT_HERMIE_SHOT_SMASHED = 0x1DF8, /* four puffs of pink smoke */
    EFFECT_HERMIE_SHOT_HITS = 0x1E01     /* the same */
};

#define SPRITE_HERMIE_SHOT     0x4101 /* a pink ball */
#define SE_HERMIE_CLAW_STRIKES 0x44

static void hermie_slam_strike(Actor *obj);
static void hermie_slam_start(Actor *obj);
static void hermie_shot_aim(Actor *obj);
static void hermie_shot_fly(Actor *obj);
static void hermie_slam_raise(Actor *obj);
static void hermie_slam_switch(Actor *obj);
static void hermie_slam_follow_through(Actor *obj);
static void hermie_slam_end(Actor *obj);

static s32 hermie_claw_touch(Actor *obj, Actor *other, s32 face);
static s32 hermie_claw_hit_by_jump(Actor *obj, Actor *other, s32 face);
static void hermie_spit_start(Actor *obj);
static void hermie_spit_open(Actor *obj);
static void hermie_spit_next(Actor *obj);
static void hermie_spit_wait(Actor *obj);
static s32 hermie_shot_touch(Actor *obj, Actor *other, s32 face);
static s32 hermie_shot_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

static void hermie_slam_wait(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sound_stop_song(SE_SOFT_LANDING);

        if (obj->work[TURN_ACTION] != 0)
        {
            if (obj->work[TURN_SIDE] == CLAW_FAR)
                sprite_set_action(obj, HERMIE_FAR_CLAW_DRAWS_BACK, SAME_SPRITE, 0);
            else
                sprite_set_action(obj, HERMIE_NEAR_CLAW_DRAWS_BACK, SAME_SPRITE, 0);

            obj->state = hermie_slam_switch;
        }
        else
        {
            if (obj->work[TURN_SIDE] == CLAW_FAR)
                sprite_set_action(obj, HERMIE_FAR_CLAW_WINDS_UP, SAME_SPRITE, 0);
            else
                sprite_set_action(obj, HERMIE_NEAR_CLAW_WINDS_UP, SAME_SPRITE, 0);

            obj->timer = 3;
            obj->state = hermie_slam_strike;
        }
    }
}

/* ==========================================================================
 * Hermie's claws: the slam
 * ========================================================================== */

/* Hermie's claw strikes once its slam animation is done and its timer has run out; the near or the far
 * claw has its own hit box. */
static void hermie_slam_strike(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        u32 hitbox;

        /* the claw strikes with a sound */
        play_sound(SE_HERMIE_CLAW_STRIKES, -1);
        obj->work[TURN_TIME] = 0;

        /* the far claw or the near claw, as the turn says */
        if (obj->work[TURN_SIDE] == CLAW_FAR)
        {
            sprite_set_action(obj, HERMIE_FAR_CLAW_STRIKES, SAME_SPRITE, 0);
            hitbox = HITBOX_HERMIE_FAR_CLAW_STRIKES;
        }
        else
        {
            sprite_set_action(obj, HERMIE_NEAR_CLAW_STRIKES, SAME_SPRITE, 0);
            hitbox = HITBOX_HERMIE_NEAR_CLAW_STRIKES;
        }

        /* the hit box follows the claw */
        gEffectFollower = actor_spawn_hitbox(obj, hitbox);
        obj->hitOnce = 1;
        obj->handlers[CONTACT_BODY] = hermie_claw_touch;
        obj->handlers[CONTACT_JUMP] = hermie_claw_hit_by_jump;
        obj->sprite->animSpeed = obj->work[TURN_SPEED];
        obj->state = hermie_slam_follow_through;
    }
}

/* The arguments: frames until the slam, the speed of its animation, and whether it switches claws first. */
bool hermie_slam(Actor *obj)
{
    /* What the attack does when its script gives it no arguments */
    if (obj->work[TURN_TIME] == 0 && obj->work[TURN_SPEED] == 0 && obj->work[TURN_ACTION] == 0)
    {
        obj->work[TURN_TIME] = 8;
        obj->work[TURN_SPEED] = 16;
        obj->work[TURN_ACTION] = 0;
    }

    obj->work[TURN_SIDE] = CLAW_FAR;
    obj->state = hermie_slam_start;
    return true;
}

bool hermie_slam_other_claw(Actor *obj)
{
    /* What the attack does when its script gives it no arguments */
    if (obj->work[TURN_TIME] == 0 && obj->work[TURN_SPEED] == 0 && obj->work[TURN_ACTION] == 0)
    {
        obj->work[TURN_TIME] = 8;
        obj->work[TURN_SPEED] = 16;
        obj->work[TURN_ACTION] = 0;
    }

    obj->work[TURN_SIDE] = CLAW_NEAR;
    obj->state = hermie_slam_start;
    return true;
}

static void hermie_slam_start(Actor *obj)
{
    if (obj->work[TURN_SIDE] == CLAW_FAR)
        sprite_set_action(obj, HERMIE_FAR_CLAW_REACHES_OUT, SAME_SPRITE, 0);
    else
        sprite_set_action(obj, HERMIE_NEAR_CLAW_REACHES_OUT, SAME_SPRITE, 0);

    obj->state = hermie_slam_raise;
}

/* ==========================================================================
 * Spitting shots at the heroes
 * ========================================================================== */

/* Hermie spits at a hero who is still up; when both are out of the fight, it stands still. */
static void hermie_spit_shoot(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

        /* both heroes are out of the fight: Hermie stands */
        if (gWorld->slots[SLOT_LUIGI]->body.side != SIDE_HERO && marioPart->body.side != SIDE_HERO)
        {
            sprite_set_action(obj, HERMIE_STANDS, SAME_SPRITE, 0);
            obj->state = NULL;
        }
        else
        {
            Actor *shot;

            /* Hermie spits: the spit animation starts and a shot is made */
            sprite_set_action(obj, HERMIE_SPITS, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_HERMIE_SPITS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);

            /* the shot is a new actor, linked to Hermie */
            shot =
                actor_spawn(obj->part, SPRITE_HERMIE_SHOT, obj->baseX / ONE_PIXEL - 26,
                            obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 11, obj->sprite->flipX, 1);
            obj->child = shot;

            /* the shot hurts like Hermie does */
            shot->shadow = 2;
            shot->hitOnce = obj->hitOnce;
            shot->skipHurt = 0;
            shot->onEnd = actor_end_attack;
            shot->attack = obj->attack;
            shot->target = obj->target;

            shot->drawGroup = obj->drawGroup;
            contact_list_add_enemy(shot);
            shot->handlers[CONTACT_BODY] = hermie_shot_touch;
            shot->handlers[CONTACT_HAMMER] = hermie_shot_hit_by_hammer;

            /* the shot aims at a hero who is still up */
            shot->state = hermie_shot_aim;
            shot->work[BOB_SPEED] = obj->work[SPIT_SPEED];
            sprite_set_action(shot, HERMIE_SHOT_APPEARS, SAME_SPRITE, 0);
            shot->dh = 0;
            play_sound(SE_HEAVY_BLOW, -1);
            obj->state = hermie_spit_next;
        }
    }
}

/* Picks one of the heroes who are still up. */
static void hermie_shot_aim(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 found = 0;
    s32 pick;

    do
    {
        /* a random pick: Mario or Luigi */
        pick = mt19937_next() & 1;
        if (pick == 0)
        {
            if (mario->side == SIDE_HERO)
                found = 1;
        }
        else if (luigi->side == SIDE_HERO)
        {
            found = 1;
        }

        /* both heroes are out of the fight: the shot has no one to aim at and goes away */
        if (luigi->side != SIDE_HERO && mario->side != SIDE_HERO)
        {
            actor_release(obj);
            return;
        }
    } while (found == 0);

    if (pick == 0)
    {
        obj->targetX = mario->part->homeX - obj->baseX;
        obj->targetY = mario->part->homeY - obj->baseY;
    }
    else
    {
        obj->targetX = luigi->part->homeX - obj->baseX;
        obj->targetY = luigi->part->homeY - obj->baseY;
    }

    /* the shot flies from its base to the chosen hero's home place */
    obj->dx = obj->baseX / ONE_PIXEL;
    obj->dy = obj->baseY / ONE_PIXEL;
    obj->targetZ = obj->baseZ;
    obj->work[BOB_PHASE] = 0;
    obj->state = hermie_shot_fly;
}

/* On a line through the hero, bobbing up and down. dh is 1 once it has appeared. */
static void hermie_shot_fly(Actor *obj)
{
    obj->pos.x -= obj->work[BOB_SPEED];
    s32 offsetY = ((obj->pos.x - obj->dx * ONE_PIXEL) * obj->targetY) / obj->targetX;
    obj->pos.y = offsetY + obj->dy * ONE_PIXEL;
    obj->pos.z = obj->targetZ + ((gSineTable[obj->work[BOB_PHASE] & 0xFF] / 64) << 3);
    obj->work[BOB_PHASE] += mt19937_next() & 7;

    if (obj->sprite->animDone && obj->dh == 0)
    {
        obj->dh++;
        sprite_set_action(obj, HERMIE_SHOT_FLIES, SAME_SPRITE, 0);
    }

    if (obj->pos.x / ONE_PIXEL <= -32)
        actor_release(obj);
}

/* The arguments: how many shots (0: chosen by chance), their speed and the pause between them. */
bool hermie_spit(Actor *obj)
{
    s32 given = obj->work[SPIT_SHOTS];

    if (given == 0)
    {
        obj->work[SPIT_SHOTS] = mt19937_next() % 5;
        obj->work[SPIT_SPEED] = 0x100;
        obj->work[SPIT_PAUSE] = given;
    }

    obj->state = hermie_spit_start;
    return true;
}

/* ==========================================================================
 * The slam: raising, switching and following through
 * ========================================================================== */

static void hermie_slam_raise(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[TURN_SIDE] == CLAW_FAR)
            sprite_set_action(obj, HERMIE_FAR_CLAW_OPENS, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, HERMIE_NEAR_CLAW_OPENS, SAME_SPRITE, 0);

        obj->timer = obj->work[TURN_TIME];
        play_sound(SE_SOFT_LANDING, -1);
        obj->state = hermie_slam_wait;
    }
}

/* Lowers the claw it has shown and takes the other one. */
static void hermie_slam_switch(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->work[TURN_SIDE] = (obj->work[TURN_SIDE] + 1) & 1;
        obj->work[TURN_TIME] = 0;
        obj->work[TURN_ACTION] = 0;
        hermie_slam_start(obj);
    }
}

static void hermie_slam_follow_through(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        u32 hitbox;

        obj->sprite->animSpeed = 16;

        if (obj->work[TURN_SIDE] == CLAW_FAR)
        {
            sprite_set_action(obj, HERMIE_FAR_CLAW_SNAPS, SAME_SPRITE, 0);
            hitbox = HITBOX_HERMIE_FAR_CLAW_SNAPS;
        }
        else
        {
            sprite_set_action(obj, HERMIE_NEAR_CLAW_SNAPS, SAME_SPRITE, 0);
            hitbox = HITBOX_HERMIE_NEAR_CLAW_SNAPS;
        }

        gEffectFollower = actor_spawn_hitbox(obj, hitbox);
        obj->handlers[CONTACT_BODY] = hermie_claw_touch;
        obj->handlers[CONTACT_JUMP] = hermie_claw_hit_by_jump;
        obj->state = hermie_slam_end;
    }
}

static void hermie_slam_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HERMIE_STANDS, SAME_SPRITE, 0);
        obj->sprite->animSpeed = 16;
        obj->state = NULL;
    }
}

static s32 hermie_claw_touch(Actor *obj, Actor *other, s32 face)
{
    obj->work[TURN_TIME] = 1;
    enemy_attack_hit(obj, other, FACE_UNKNOWN);
    return 0;
}

/* The damage goes to the claw's own body. */
static s32 hermie_claw_hit_by_jump(Actor *obj, Actor *other, s32 face)
{
    ActorPart *part;
    u32 contact = jump_contact_check(obj, other, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    if (obj->work[TURN_SIDE] == CLAW_FAR)
        part = gWorld->slots[2];
    else
        part = gWorld->slots[1];

    Actor *claw = &part->body;
    bro_attack_hit(other, claw, claw->pos.x / ONE_PIXEL, claw->pos.z / ONE_PIXEL,
                   (other->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_COUNTER);
    return CONTACT_PARRIED;
}

static void hermie_spit_start(Actor *obj)
{
    sprite_set_action(obj, HERMIE_STANDS_STILL, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_HERMIE_SPIT_START, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = hermie_spit_open;
}

static void hermie_spit_open(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HERMIE_STRETCHES_UP, SAME_SPRITE, 0);
        obj->state = hermie_spit_shoot;
    }
}

static void hermie_spit_next(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HERMIE_STANDS, SAME_SPRITE, 0);

        if (--obj->work[SPIT_SHOTS] <= 0)
        {
            obj->state = NULL;
        }
        else
        {
            obj->timer = obj->work[SPIT_PAUSE];
            obj->state = hermie_spit_wait;
        }
    }
}

static void hermie_spit_wait(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, HERMIE_STRETCHES_UP, SAME_SPRITE, 0);
        obj->state = hermie_spit_shoot;
    }
}

static s32 hermie_shot_touch(Actor *obj, Actor *other, s32 face)
{
    effect_spawn_at(EFFECT_HERMIE_SHOT_HITS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    enemy_attack_hit(obj, other, FACE_UNKNOWN);
    actor_release(obj);
    return 0;
}

/* A hammer breaks the shot. Returns what hammer_contact_check does. */
static s32 hermie_shot_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    effect_spawn_at(EFFECT_HERMIE_SHOT_SMASHED, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);
    return CONTACT_PARRIED;
}
