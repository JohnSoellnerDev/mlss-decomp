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
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

void hermie_slam_wait(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        sound_stop_song(0x7C);
        if (obj->work.turn.action != 0)
        {
            if (obj->work.turn.side == 0)
                sprite_set_action(obj, 9, 0, 0);
            else
                sprite_set_action(obj, 0xF, 0, 0);
            obj->state = hermie_slam_switch;
        }
        else
        {
            if (obj->work.turn.side == 0)
                sprite_set_action(obj, 0x1E, 0, 0);
            else
                sprite_set_action(obj, 0x1F, 0, 0);
            obj->timer = 3;
            obj->state = hermie_slam_strike;
        }
    }
}

void hermie_slam_strike(struct Actor *obj)
{
    u32 effectId;

    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        play_sound(0x44, -1);
        obj->work.turn.time = 0;
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 0xA, 0, 0);
            effectId = 0x163A;
        }
        else
        {
            sprite_set_action(obj, 0x10, 0, 0);
            effectId = 0x16BC;
        }
        gEffectFollower = actor_spawn_hitbox(obj, effectId);
        obj->touchFlags.bits.hitOnce = 1;
        obj->handlers[CONTACT_BODY] = hermie_claw_touch;
        obj->handlers[CONTACT_JUMP] = hermie_claw_hit_by_jump;
        obj->sprite->animSpeed = obj->work.turn.speed;
        obj->state = hermie_slam_follow_through;
    }
}

void hermie_spit_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

        if (!(gWorld->slots[SLOT_LUIGI]->body.mode.bits.side == SIDE_HERO ||
              marioPart->body.mode.bits.side == SIDE_HERO))
        {
            sprite_set_action(obj, 0, 0, 0);
            obj->state = NULL;
        }
        else
        {
            sprite_set_action(obj, 0x16, 0, 0);
            effect_spawn_at(0x1DF0, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
            shot = actor_spawn(obj->part, 0x4101, obj->baseX / 256 - 26, obj->baseY / 256 + 2,
                               obj->baseZ / 256 + 11, obj->sprite->oam.bits.flipX, 1);
            obj->child = shot;
            shot->showFlags.bits.shadow = 2;
            shot->touchFlags.bits.hitOnce = obj->touchFlags.bits.hitOnce;
            shot->touchFlags.bits.skipHurt = 0;
            shot->onEnd = actor_end_attack;
            share_attack(shot, obj);
            shot->drawGroup = obj->drawGroup;
            contact_list_add_enemy(shot);
            shot->handlers[CONTACT_BODY] = hermie_shot_touch;
            shot->handlers[CONTACT_HAMMER] = hermie_shot_hit_by_hammer;
            shot->state = hermie_shot_aim;
            shot->work.bob.speed = obj->work.spit.speed;
            sprite_set_action(shot, 1, 0, 0);
            shot->dh = 0;
            play_sound(0x12B, -1);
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
            if (mario->mode.bits.side == SIDE_HERO)
                found = 1;
        }
        else if (luigi->mode.bits.side == SIDE_HERO)
            found = 1;
        if (luigi->mode.bits.side != SIDE_HERO && mario->mode.bits.side != SIDE_HERO)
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
    obj->u.dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->targetZ = obj->baseZ;
    obj->work.bob.phase = 0;
    obj->state = hermie_shot_fly;
}

/* On a line through the hero, bobbing up and down. */
void hermie_shot_fly(struct Actor *obj)
{
    s32 offsetY;

    obj->posX -= obj->work.bob.speed;
    offsetY = ((obj->posX - (obj->u.dx << 8)) * obj->targetY) / obj->targetX;
    obj->posY = offsetY + (obj->dy << 8);
    obj->posZ = obj->targetZ + (gSineTable[(u8)obj->work.bob.phase] / 0x40 << 3);
    obj->work.bob.phase += mt19937_next() & 7;
    if (obj->sprite->flags.bits.animDone && obj->dh == 0)
    {
        obj->dh++;
        sprite_set_action(obj, 0, 0, 0);
    }
    if (obj->posX / 0x100 <= -0x20)
        actor_release(obj);
}

s32 hermie_shot_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return smash_shot(obj, partner, kind, 0x1DF8);
}

s32 hermie_shot_touch(struct Actor *obj, struct Actor *other, s32 kind)
{
    effect_spawn_at(0x1E01, BASE_PX(obj), obj);
    enemy_attack_hit(obj, other, 0xFF);
    actor_release(obj);
    return 0;
}

void hermie_spit_next(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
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
s32 hermie_claw_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind)
{
    struct ActorPart *part;
    struct Actor *claw;
    u32 contact = jump_contact_check(obj, other, kind);

    if (contact != 0)
        return contact;
    if (obj->work.turn.side == 0)
        part = gWorld->slots[2];
    else
        part = gWorld->slots[1];
    claw = &part->body;
    bro_attack_hit(other, claw, claw->posX / 0x100, claw->posZ / 0x100, HIT_BY(other) | HIT_COUNTER);
    return 0;
}

s32 hermie_claw_touch(struct Actor *obj, struct Actor *other, s32 kind)
{
    obj->work.turn.time = 1;
    enemy_attack_hit(obj, other, 0xFF);
    return 0;
}

void hermie_slam_follow_through(struct Actor *obj)
{
    u32 effectId;

    if (obj->sprite->flags.bits.animDone)
    {
        obj->sprite->animSpeed = 0x10;
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 0xC, 0, 0);
            effectId = 0x1660;
        }
        else
        {
            sprite_set_action(obj, 0x12, 0, 0);
            effectId = 0x16E2;
        }
        gEffectFollower = actor_spawn_hitbox(obj, effectId);
        obj->handlers[CONTACT_BODY] = hermie_claw_touch;
        obj->handlers[CONTACT_JUMP] = hermie_claw_hit_by_jump;
        obj->state = hermie_slam_end;
    }
}

/* Lowers the claw it has shown and takes the other one. */
void hermie_slam_switch(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->work.turn.side = (obj->work.turn.side + 1) & 1;
        obj->work.turn.time = 0;
        obj->work.turn.action = 0;
        if (obj->work.turn.side == 0)
            sprite_set_action(obj, 7, 0, 0);
        else
            sprite_set_action(obj, 0xD, 0, 0);
        obj->state = hermie_slam_raise;
    }
}

void hermie_slam_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.turn.side == 0)
            sprite_set_action(obj, 8, 0, 0);
        else
            sprite_set_action(obj, 0xE, 0, 0);
        obj->timer = obj->work.turn.time;
        play_sound(0x7C, -1);
        obj->state = hermie_slam_wait;
    }
}

/* The arguments: how many shots (0: chosen by chance), their speed and the pause between them. */
u32 hermie_spit(struct Actor *obj)
{
    s32 prevCount = obj->work.spit.shots;

    if (obj->work.spit.shots == 0)
    {
        obj->work.spit.shots = mt19937_next() % 5;
        obj->work.spit.speed = 0x100;
        obj->work.spit.pause = prevCount;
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
    obj->work.turn.side = 1;
    obj->state = hermie_slam_start;
    return 1;
}

/* The arguments: frames until the slam, the speed of its animation, and whether it switches claws first. */
u32 hermie_slam(struct Actor *obj)
{
    SLAM_DEFAULT_ARGS(obj);
    obj->work.turn.side = 0;
    obj->state = hermie_slam_start;
    return 1;
}

void hermie_spit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 0x15, 0, 0);
        obj->state = hermie_spit_shoot;
    }
}

void hermie_spit_start(struct Actor *obj)
{
    sprite_set_action(obj, 0x14, 0, 0);
    effect_spawn_at(0x1DE6, BASE_PX(obj), obj);
    obj->state = hermie_spit_open;
}

void hermie_slam_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = NULL;
    }
}

void hermie_slam_start(struct Actor *obj)
{
    if (obj->work.turn.side == 0)
        sprite_set_action(obj, 7, 0, 0);
    else
        sprite_set_action(obj, 0xD, 0, 0);
    obj->state = hermie_slam_raise;
}

void hermie_spit_open(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x15, 0, 0);
        obj->state = hermie_spit_shoot;
    }
}
