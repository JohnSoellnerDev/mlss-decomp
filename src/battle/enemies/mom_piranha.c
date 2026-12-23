/* Attacks of Mom Piranha: a fireball, and lashes from close up. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/mom_piranha.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

#define EFFECT_FIREBALL_BURST 0x1C19

/* Up above the hero, then straight down. */
void mom_piranha_fireball_spit(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        play_sound(SE_ENEMY_FIRE, -1);
        effect_spawn_at(0x1C07, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, 0x40D3, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ) + 0x20, obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->showFlags.shadow = 6;
        pass_hit_flags(child, obj);
        SEND_SHOT(child, obj);
        child->handlers[CONTACT_BODY] = mom_fireball_touch;
        child->handlers[CONTACT_HAMMER] = mom_fireball_hit_by_hammer;
        MOVE_TO(child, obj->target->part->homeX, obj->target->part->homeY,
                obj->target->part->homeZ + PIXELS(128), 0x400);
        child->drawGroup = obj->drawGroup;
        child->state = mom_fireball_top;
        obj->state = mom_piranha_fireball_end;
    }
}

void mom_fireball_fall(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x166);
        obj->state = mom_fireball_gone;
    }
}

void mom_fireball_fly_back(struct Actor *obj)
{
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    ARC_FROM_BASE(obj);
    START_ARC(obj, 0x3800, 0x500);
    obj->timer = 0;
    obj->state = mom_fireball_return;
}

/* Hit with the hammer it goes back to Mom Piranha and hurts every enemy. */
void mom_fireball_return(struct Actor *obj)
{
    struct Actor *body;
    u32 hit;
    s32 i;

    FLY_ARC(obj, PIXELS(56));
    if (obj->timer > obj->work.arc.frames)
    {
        effect_spawn_at(EFFECT_FIREBALL_BURST, HOME_PX(obj->part), obj);
        body = &obj->part->body;
        hit = HIT_BY(obj->target) | HIT_HAMMER | HIT_COUNTER;
        for (i = 0; i < SLOT_MARIO; i++)
        {
            struct Actor *enemy = &gWorld->slots[i]->body;

            if (enemy->mode.side == SIDE_ENEMY)
            {
                bro_attack_hit(body->target, enemy, TO_PIXELS(enemy->posX), TO_PIXELS(enemy->posZ), hit);
                sprite_set_action(enemy, 1, 0, 0);
            }
        }
        obj->targetX = 30;
        obj->state = mom_fireball_enemies_wait;
        obj->sprite->flags.hidden = 1;
        obj->posX = PIXELS(300);
        play_sound(SE_BLAST, -1);
    }
}

void mom_piranha_lash_walk(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->timer = 0xA;
        effect_spawn_at(0x1C52, BASE_PX(obj), obj);
    }
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        if (obj->work.turn.side == 0)
            sprite_set_action(obj, 6, 0, 0);
        else
            sprite_set_action(obj, 0xE, 0, 0);
        obj->timer = 0;
        obj->state = mom_piranha_lash_ready;
    }
}

/* The child is a second picture that lies over Mom Piranha's. */
void mom_piranha_lash_ready(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if (obj->work.turn.side == 0)
            sprite_set_action(obj, 7, 0, 0);
        else
            sprite_set_action(obj, 0xF, 0, 0);
        child = actor_spawn(obj->part, 0x40D0, BASE_PX(obj), obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->flags.noShadow = 1;
        pass_hit_flags(child, obj);
        child->onEnd = actor_end_attack;
        share_attack(child, obj);
        child->drawDepth = obj->drawDepth + 1;
        obj->state = mom_piranha_lash_wind_up;
    }
}

/* One lash: the action of both her parts and what it hits with, for each side */
#define LASH(obj, leftAction, leftBox, rightAction, rightBox) \
    {                                                         \
        u32 effectId;                                         \
                                                              \
        play_sound(SE_VANISH, -1);                            \
        if (obj->work.turn.side == 0)                         \
        {                                                     \
            sprite_set_action(obj, leftAction, 0, 0);         \
            sprite_set_action(obj->child, leftAction, 0, 0);  \
            effectId = leftBox;                               \
        }                                                     \
        else                                                  \
        {                                                     \
            sprite_set_action(obj, rightAction, 0, 0);        \
            sprite_set_action(obj->child, rightAction, 0, 0); \
            effectId = rightBox;                              \
        }                                                     \
        gEffectFollower = actor_spawn_hitbox(obj, effectId);  \
        obj->handlers[CONTACT_BODY] = mom_piranha_lash_touch; \
    }

void mom_piranha_lash_first(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        obj->touchFlags.hitOnce = obj->touchFlags.hitOnce;
        obj->touchFlags.skipHurt = 0;
        obj->targetX = 0;
        LASH(obj, 9, 0x1534, 0x11, 0x159E);
        obj->state = mom_piranha_lash_swing_back;
    }
}

void mom_piranha_lash_second(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        obj->targetX = 1;
        LASH(obj, 0xB, 0x1569, 0x13, 0x15D3);
        obj->state = mom_piranha_lash_repeat;
    }
}

void mom_piranha_lash_repeat(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (--obj->work.turn.time > 0)
        {
            if (obj->work.turn.side == 0)
                sprite_set_action(obj, 8, 0, 0);
            else
                sprite_set_action(obj, 0x10, 0, 0);
            obj->timer = 8;
            obj->state = mom_piranha_lash_first;
        }
        else
        {
            actor_release(obj->child);
            if (obj->work.turn.side == 0)
                sprite_set_action(obj, 0xC, 0, 0);
            else
                sprite_set_action(obj, 0x14, 0, 0);
            obj->state = mom_piranha_lash_go_home;
        }
    }
}

void mom_piranha_lash_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        MOVE_HOME(obj, 0x180);
        obj->timer = 0xA;
        obj->state = mom_piranha_lash_walk_home;
    }
}

s32 mom_piranha_lash_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    effect_spawn_at(0x1C4A, BASE_PX(partner), obj);
    enemy_attack_hit(obj, partner, 0xFF);
    if (obj->targetX == 0)
        obj->state = mom_piranha_lash_swing_back;
    else
        obj->state = mom_piranha_lash_repeat;
    return 0;
}

void mom_piranha_lash_walk_home(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->timer = 0xA;
        effect_spawn_at(0x1C5B, BASE_PX(obj), obj);
    }
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void mom_piranha_lash_swing_back(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 0xA, 0, 0);
            sprite_set_action(obj->child, 0xA, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0x12, 0, 0);
            sprite_set_action(obj->child, 0x12, 0, 0);
        }
        obj->timer = 8;
        obj->state = mom_piranha_lash_second;
    }
}

void mom_piranha_lash_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.turn.side == 0)
            sprite_set_action(obj, 8, 0, 0);
        else
            sprite_set_action(obj, 0x10, 0, 0);
        obj->timer = 8;
        obj->state = mom_piranha_lash_first;
    }
}

s32 mom_fireball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = hammer_contact_check(obj, partner, kind);

    if (contact != 0)
        return contact;
    obj->state = mom_fireball_fly_back;
    return 0;
}

/* Bursts and hurts both heroes. */
s32 mom_fireball_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *mario;
    struct Actor *luigi;

    effect_spawn_at(EFFECT_FIREBALL_BURST, HOME_PX(obj->target->part), obj);
    play_sound(SE_BLAST, -1);
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->mode.side == SIDE_HERO)
        enemy_attack_hit(obj, mario, 0xFF);
    if (luigi->mode.side == SIDE_HERO)
        enemy_attack_hit(obj, luigi, 0xFF);
    obj->state = NULL;
    actor_release(obj);
    return 0;
}

void mom_fireball_enemies_wait(struct Actor *obj)
{
    s32 i;

    if (--obj->targetX <= 0)
    {
        for (i = 0; i < SLOT_MARIO; i++)
        {
            struct Actor *enemy = &gWorld->slots[i]->body;

            if (enemy->mode.side == SIDE_ENEMY)
            {
                if (enemy->part->hp != 0)
                    sprite_set_action(enemy, 0, 0, 0);
                else
                    enemy_defeat(enemy);
            }
        }
        obj->state = NULL;
        actor_release(obj);
    }
}

void mom_fireball_gone(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_release(obj);
}

void mom_fireball_top(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 8;
        obj->state = mom_fireball_fall;
    }
}

void mom_piranha_fireball_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

u32 mom_piranha_lash_other_hand(struct Actor *obj)
{
    obj->work.turn.side = 1;
    obj->state = mom_piranha_lash_approach;
    return 1;
}

/* turn.time, the argument, is how often it lashes twice; turn.side the leaf it uses. */
u32 mom_piranha_lash(struct Actor *obj)
{
    obj->work.turn.side = 0;
    obj->state = mom_piranha_lash_approach;
    return 1;
}

u32 mom_piranha_fireball(struct Actor *obj)
{
    obj->state = mom_piranha_fireball_start;
    return 1;
}

void mom_piranha_lash_approach(struct Actor *obj)
{
    sprite_set_action(obj, 5, 0, 0);
    MOVE_TO(obj, obj->baseX - PIXELS(72), obj->baseY, obj->baseZ, 0x180);
    obj->timer = 0xA;
    play_sound(SE_ENEMY_CHARGE, -1);
    obj->state = mom_piranha_lash_walk;
}

void mom_piranha_fireball_start(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->state = mom_piranha_fireball_inhale;
}

void mom_piranha_fireball_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        play_sound(SE_ENERGY_CHARGE, -1);
        effect_spawn_at(0x1BFE, BASE_PX(obj), obj);
        obj->state = mom_piranha_fireball_spit;
    }
}
