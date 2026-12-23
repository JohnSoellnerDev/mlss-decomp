/* Attacks of Hermie III: he slams a claw, or spits shots. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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

/* ActorWork.turn.side: the claw he strikes with */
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
    EFFECT_HERMIE_SHOT_HITS = 0x1E01 /* the same */
};

#define SPRITE_HERMIE_SHOT 0x4101 /* a pink ball */

#define SE_HERMIE_CLAW_STRIKES 0x44

void hermie_slam_wait(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sound_stop_song(SE_SOFT_LANDING);
        if (obj->work.turn.action != 0)
        {
            if (obj->work.turn.side == CLAW_FAR)
                sprite_set_action(obj, HERMIE_FAR_CLAW_DRAWS_BACK, 0, 0);
            else
                sprite_set_action(obj, HERMIE_NEAR_CLAW_DRAWS_BACK, 0, 0);
            obj->state = hermie_slam_switch;
        }
        else
        {
            if (obj->work.turn.side == CLAW_FAR)
                sprite_set_action(obj, HERMIE_FAR_CLAW_WINDS_UP, 0, 0);
            else
                sprite_set_action(obj, HERMIE_NEAR_CLAW_WINDS_UP, 0, 0);
            obj->timer = 3;
            obj->state = hermie_slam_strike;
        }
    }
}

void hermie_slam_strike(struct Actor *obj)
{
    u32 hitbox;

    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        play_sound(SE_HERMIE_CLAW_STRIKES, -1);
        obj->work.turn.time = 0;
        if (obj->work.turn.side == CLAW_FAR)
        {
            sprite_set_action(obj, HERMIE_FAR_CLAW_STRIKES, 0, 0);
            hitbox = HITBOX_HERMIE_FAR_CLAW_STRIKES;
        }
        else
        {
            sprite_set_action(obj, HERMIE_NEAR_CLAW_STRIKES, 0, 0);
            hitbox = HITBOX_HERMIE_NEAR_CLAW_STRIKES;
        }
        gEffectFollower = actor_spawn_hitbox(obj, hitbox);
        obj->touchFlags.hitOnce = 1;
        obj->handlers[CONTACT_BODY] = hermie_claw_touch;
        obj->handlers[CONTACT_JUMP] = hermie_claw_hit_by_jump;
        obj->sprite->animSpeed = obj->work.turn.speed;
        obj->state = hermie_slam_follow_through;
    }
}

void hermie_spit_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

        if (!(gWorld->slots[SLOT_LUIGI]->body.mode.side == SIDE_HERO ||
              marioPart->body.mode.side == SIDE_HERO))
        {
            sprite_set_action(obj, HERMIE_STANDS, 0, 0);
            obj->state = NULL;
        }
        else
        {
            sprite_set_action(obj, HERMIE_SPITS, 0, 0);
            effect_spawn_at(EFFECT_HERMIE_SPITS, BASE_PX(obj), obj);
            shot =
                actor_spawn(obj->part, SPRITE_HERMIE_SHOT, TO_PIXELS(obj->baseX) - 26,
                            TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 11, obj->sprite->oam.flipX, 1);
            obj->child = shot;
            shot->showFlags.shadow = 2;
            shot->touchFlags.hitOnce = obj->touchFlags.hitOnce;
            shot->touchFlags.skipHurt = 0;
            shot->onEnd = actor_end_attack;
            share_attack(shot, obj);
            shot->drawGroup = obj->drawGroup;
            contact_list_add_enemy(shot);
            shot->handlers[CONTACT_BODY] = hermie_shot_touch;
            shot->handlers[CONTACT_HAMMER] = hermie_shot_hit_by_hammer;
            shot->state = hermie_shot_aim;
            shot->work.bob.speed = obj->work.spit.speed;
            sprite_set_action(shot, HERMIE_SHOT_APPEARS, 0, 0);
            shot->dh = 0;
            play_sound(SE_HEAVY_BLOW, -1);
            obj->state = hermie_spit_next;
        }
    }
}

/* Picks one of the heroes who are still up. */
void hermie_shot_aim(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 found = 0;
    s32 pick;

    do
    {
        pick = mt19937_next() & 1;
        if (pick == 0)
        {
            if (mario->mode.side == SIDE_HERO)
                found = 1;
        }
        else if (luigi->mode.side == SIDE_HERO)
            found = 1;
        if (luigi->mode.side != SIDE_HERO && mario->mode.side != SIDE_HERO)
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
    obj->u.dx = TO_PIXELS(obj->baseX);
    obj->dy = TO_PIXELS(obj->baseY);
    obj->targetZ = obj->baseZ;
    obj->work.bob.phase = 0;
    obj->state = hermie_shot_fly;
}

/* On a line through the hero, bobbing up and down. dh is 1 once it has appeared. */
void hermie_shot_fly(struct Actor *obj)
{
    s32 offsetY;

    obj->posX -= obj->work.bob.speed;
    offsetY = ((obj->posX - PIXELS(obj->u.dx)) * obj->targetY) / obj->targetX;
    obj->posY = offsetY + PIXELS(obj->dy);
    obj->posZ = obj->targetZ + (gSineTable[(u8)obj->work.bob.phase] / 0x40 << 3);
    obj->work.bob.phase += mt19937_next() & 7;
    if (obj->sprite->flags.animDone && obj->dh == 0)
    {
        obj->dh++;
        sprite_set_action(obj, HERMIE_SHOT_FLIES, 0, 0);
    }
    if (TO_PIXELS(obj->posX) <= -0x20)
        actor_release(obj);
}

s32 hermie_shot_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    return smash_shot(obj, partner, face, EFFECT_HERMIE_SHOT_SMASHED);
}

s32 hermie_shot_touch(struct Actor *obj, struct Actor *other, s32 face)
{
    effect_spawn_at(EFFECT_HERMIE_SHOT_HITS, BASE_PX(obj), obj);
    enemy_attack_hit(obj, other, FACE_UNKNOWN);
    actor_release(obj);
    return 0;
}

void hermie_spit_next(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, HERMIE_STANDS, 0, 0);
        if (--obj->work.spit.shots <= 0)
        {
            obj->state = NULL;
        }
        else
        {
            obj->timer = obj->work.spit.pause;
            obj->state = hermie_spit_wait;
        }
    }
}

/* The damage goes to the claw's own body. */
s32 hermie_claw_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face)
{
    struct ActorPart *part;
    struct Actor *claw;
    u32 contact = jump_contact_check(obj, other, face);

    if (contact != CONTACT_PARRIED)
        return contact;
    if (obj->work.turn.side == CLAW_FAR)
        part = gWorld->slots[2];
    else
        part = gWorld->slots[1];
    claw = &part->body;
    bro_attack_hit(other, claw, TO_PIXELS(claw->posX), TO_PIXELS(claw->posZ), HIT_BY(other) | HIT_COUNTER);
    return CONTACT_PARRIED;
}

s32 hermie_claw_touch(struct Actor *obj, struct Actor *other, s32 face)
{
    obj->work.turn.time = 1;
    enemy_attack_hit(obj, other, FACE_UNKNOWN);
    return 0;
}

void hermie_slam_follow_through(struct Actor *obj)
{
    u32 hitbox;

    if (obj->sprite->flags.animDone)
    {
        obj->sprite->animSpeed = 0x10;
        if (obj->work.turn.side == CLAW_FAR)
        {
            sprite_set_action(obj, HERMIE_FAR_CLAW_SNAPS, 0, 0);
            hitbox = HITBOX_HERMIE_FAR_CLAW_SNAPS;
        }
        else
        {
            sprite_set_action(obj, HERMIE_NEAR_CLAW_SNAPS, 0, 0);
            hitbox = HITBOX_HERMIE_NEAR_CLAW_SNAPS;
        }
        gEffectFollower = actor_spawn_hitbox(obj, hitbox);
        obj->handlers[CONTACT_BODY] = hermie_claw_touch;
        obj->handlers[CONTACT_JUMP] = hermie_claw_hit_by_jump;
        obj->state = hermie_slam_end;
    }
}

/* Lowers the claw it has shown and takes the other one. */
void hermie_slam_switch(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->work.turn.side = (obj->work.turn.side + 1) & 1;
        obj->work.turn.time = 0;
        obj->work.turn.action = 0;
        if (obj->work.turn.side == CLAW_FAR)
            sprite_set_action(obj, HERMIE_FAR_CLAW_REACHES_OUT, 0, 0);
        else
            sprite_set_action(obj, HERMIE_NEAR_CLAW_REACHES_OUT, 0, 0);
        obj->state = hermie_slam_raise;
    }
}

void hermie_slam_raise(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.turn.side == CLAW_FAR)
            sprite_set_action(obj, HERMIE_FAR_CLAW_OPENS, 0, 0);
        else
            sprite_set_action(obj, HERMIE_NEAR_CLAW_OPENS, 0, 0);
        obj->timer = obj->work.turn.time;
        play_sound(SE_SOFT_LANDING, -1);
        obj->state = hermie_slam_wait;
    }
}

/* The arguments: how many shots (0: chosen by chance), their speed and the pause between them. */
u32 hermie_spit(struct Actor *obj)
{
    s32 given = obj->work.spit.shots;

    if (obj->work.spit.shots == 0)
    {
        obj->work.spit.shots = mt19937_next() % 5;
        obj->work.spit.speed = 0x100;
        obj->work.spit.pause = given;
    }
    obj->state = hermie_spit_start;
    return 1;
}

/* What the attack does when its script gives it no arguments */
#define SLAM_DEFAULT_ARGS(obj)                                                                   \
    {                                                                                            \
        if (obj->work.turn.time == 0 && obj->work.turn.speed == 0 && obj->work.turn.action == 0) \
        {                                                                                        \
            obj->work.turn.time = 8;                                                             \
            obj->work.turn.speed = 0x10;                                                         \
            obj->work.turn.action = 0;                                                           \
        }                                                                                        \
    }

u32 hermie_slam_other_claw(struct Actor *obj)
{
    SLAM_DEFAULT_ARGS(obj);
    obj->work.turn.side = CLAW_NEAR;
    obj->state = hermie_slam_start;
    return 1;
}

/* The arguments: frames until the slam, the speed of its animation, and whether it switches claws first. */
u32 hermie_slam(struct Actor *obj)
{
    SLAM_DEFAULT_ARGS(obj);
    obj->work.turn.side = CLAW_FAR;
    obj->state = hermie_slam_start;
    return 1;
}

void hermie_spit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, HERMIE_STRETCHES_UP, 0, 0);
        obj->state = hermie_spit_shoot;
    }
}

void hermie_spit_start(struct Actor *obj)
{
    sprite_set_action(obj, HERMIE_STANDS_STILL, 0, 0);
    effect_spawn_at(EFFECT_HERMIE_SPIT_START, BASE_PX(obj), obj);
    obj->state = hermie_spit_open;
}

void hermie_slam_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, HERMIE_STANDS, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = NULL;
    }
}

void hermie_slam_start(struct Actor *obj)
{
    if (obj->work.turn.side == CLAW_FAR)
        sprite_set_action(obj, HERMIE_FAR_CLAW_REACHES_OUT, 0, 0);
    else
        sprite_set_action(obj, HERMIE_NEAR_CLAW_REACHES_OUT, 0, 0);
    obj->state = hermie_slam_raise;
}

void hermie_spit_open(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, HERMIE_STRETCHES_UP, 0, 0);
        obj->state = hermie_spit_shoot;
    }
}
