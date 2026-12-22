/* Attacks of the Chuckolator (a wave along the ground, a shot from one of its arms, a charge) and Mom Piranha
 * (a fireball, and lashes from close up). */

#include "global.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "struct/world.h"
#include "struct/battle_sound.h"
#include "actor/actor_motion.h"
#include "actor/partner_link.h"
#include "gfx/sprite_objects.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "actor/actor_inline.h"
#include "actor/actor_shot.h"
#include "system/ram_routines.h"
#include "globals.h"

/* No attack starts with this: the Chuckolator walks up to the hero before it sends the wave, and back
 * afterwards. */
void chuckolator_wave_walk(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x5000, obj->target->part->homeY, obj->baseZ, 0x100);
        obj->timer = 0xA;
        obj->state = chuckolator_wave_walk_on;
    }
}

void chuckolator_wave_release(struct Actor *obj)
{
    struct Actor *child;

    if ((++obj->timer) == 30)
        play_sound(0x125, -1);
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        effect_spawn_at(0xD7A, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
        child = actor_spawn(obj->part, 0x408A, obj->baseX / 256 - 17, obj->baseY / 256 + 2, obj->baseZ / 256,
                            obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->showFlags.bits.shadow = 4;
        child->work.velocity.x = obj->work.velocity.x;
        child->touchFlags.bits.hitOnce = obj->touchFlags.bits.hitOnce;
        child->touchFlags.bits.skipHurt = 0;
        SEND_SHOT(child, obj);
        child->handlers[CONTACT_BODY] = chuckolator_wave_touch;
        child->handlers[CONTACT_HAMMER] = chuckolator_wave_hit_by_hammer;
        child->drawGroup = obj->drawGroup;
        child->state = chuckolator_wave_roll;
        play_sound(0x58, -1);
        obj->state = chuckolator_wave_end;
    }
}

void chuckolator_wave_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void chuckolator_wave_walk_home(struct Actor *obj)
{
    struct Actor *child;

    if (--obj->timer <= 0)
    {
        effect_spawn_at(0xDB2, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
        obj->timer = 10;
    }
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        if (obj->work.velocity.y != 0)
        {
            child = actor_spawn(obj->part, 0x408A, 1, obj->baseY / 256 + 2, obj->baseZ / 256,
                                obj->sprite->oam.bits.flipX, 1);
            obj->child = child;
            child->showFlags.bits.shadow = 4;
            pass_hit_flags(child, obj);
            child->onEnd = actor_end_attack;
            share_attack(child, obj);
            child->targetX = obj->baseX;
            child->drawGroup = obj->drawGroup;
            child->state = chuckolator_wave_roll_home;
            obj->state = chuckolator_wave_wait_home;
        }
        else
        {
            obj->state = NULL;
        }
    }
}

/* u.dx, dy and dh: the point as far behind the hero as the muzzle is in front. */
void chuckolator_shoot_fire(struct Actor *obj)
{
    struct Actor *child;
    s32 pastX;
    s32 pastY;

    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, obj->work.turn.action + 3, 0, 0);
            effect_spawn_at(0xD92, BASE_PX(obj), obj);
        }
        else
        {
            sprite_set_action(obj, obj->work.turn.action + 6, 0, 0);
            effect_spawn_at(0xD9A, BASE_PX(obj), obj);
        }
        obj->state = chuckolator_shoot_end;
        if (obj->work.turn.side == 0)
        {
            child = actor_spawn(obj->part, 0x408B, obj->baseX / 0x100 - 0x40, obj->baseY / 0x100 + 2,
                                obj->baseZ / 0x100 + 0x30, obj->sprite->oam.bits.flipX, 1);
        }
        else
        {
            child = actor_spawn(obj->part, 0x408C, obj->baseX / 0x100 - 0x3C, obj->baseY / 0x100 + 2,
                                obj->baseZ / 0x100 + 0x1D, obj->sprite->oam.bits.flipX, 1);
        }
        obj->child = child;
        child->showFlags.bits.shadow = 2;
        child->touchFlags.bits.hitOnce = obj->touchFlags.bits.hitOnce;
        child->touchFlags.bits.skipHurt = 0;
        child->onEnd = actor_end_attack;
        share_attack(child, obj);
        child->drawGroup = obj->drawGroup;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_BODY] = chuckolator_shot_touch;
        child->handlers[CONTACT_JUMP] = chuckolator_shot_hit_by_jump;
        MOVE_TO(child, obj->target->part->homeX, obj->target->part->homeY, obj->baseZ, 0x300);
        child->state = chuckolator_shot_pass;
        pastY = obj->target->part->homeY - child->baseY;
        pastX = obj->target->part->homeX - child->baseX;
        child->dh = child->baseZ / 0x100;
        child->dy = (obj->target->part->homeY + pastY) / 0x100;
        child->u.dx = (obj->target->part->homeX + pastX) / 0x100;
        play_sound(SE_ENEMY_SHOOT, -1);
    }
}

void chuckolator_charge_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x4000, obj->target->part->homeY, obj->baseZ, 0x100);
        obj->timer = 0xA;
        play_sound(0x6C, -1);
        obj->state = chuckolator_charge_walk;
    }
}

void chuckolator_charge_walk(struct Actor *obj)
{
    TRAIL_EFFECT(obj, 0xDB2, 0xA);
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        obj->timer = 0x14;
        obj->state = chuckolator_charge_strike;
    }
}

void chuckolator_charge_strike(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x1000, obj->target->part->homeY, obj->baseZ, 0x200);
        obj->timer = 10;
        obj->state = chuckolator_charge_slide;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = chuckolator_charge_touch;
        obj->handlers[CONTACT_HAMMER] = chuckolator_hit_by_hammer;
        play_sound(SE_ENEMY_STRIKE, -1);
    }
}

void chuckolator_charge_slide(struct Actor *obj)
{
    TRAIL_EFFECT(obj, 0xDB2, 0xA);
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x14;
        obj->state = chuckolator_charge_go_home;
    }
}

void chuckolator_charge_go_home(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        MOVE_TO(obj, obj->part->homeX, obj->part->homeY, obj->baseZ, 0x400);
        obj->timer = 0xA;
        obj->state = chuckolator_charge_walk_home;
    }
}

s32 chuckolator_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 missed = enemy_hit_by_hammer(obj, partner, kind);

    if (missed != 0)
        return missed;
    sprite_set_action(obj, 1, 0, 0);
    obj->timer = 0x14;
    obj->motionLeft = missed;
    obj->state = chuckolator_charge_go_home;
    return 0;
}

s32 chuckolator_charge_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(obj, obj->target, 0xFF);
    sprite_set_action(obj, 5, 0, 0);
    MOVE_TO(obj, obj->part->homeX, obj->part->homeY, obj->baseZ, 0x400);
    obj->timer = 0xA;
    obj->state = chuckolator_charge_walk_home;
    return 0;
}

void chuckolator_charge_walk_home(struct Actor *obj)
{
    TRAIL_EFFECT(obj, 0xDBB, 0xA);
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

s32 chuckolator_shot_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind)
{
    u32 result = jump_contact_check(obj, other, kind);

    if (result != 0)
    {
        return result;
    }
    actor_release(obj);
    return 0;
}

s32 chuckolator_shot_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(obj, obj->target, 0xFF);
    return 0;
}

void chuckolator_shot_pass(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 1, 0, 0);
        MOVE_TO(obj, obj->u.dx << 8, obj->dy << 8, obj->dh << 8, 0x300);
        obj->state = chuckolator_shot_gone;
        play_sound(0xD5, -1);
    }
}

void chuckolator_shoot_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

s32 chuckolator_wave_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 missed = hammer_contact_check(obj, partner, kind);

    if (missed != 0)
    {
        return missed;
    }
    effect_spawn_at(0xD82, BASE_PX(obj), obj);
    actor_release(obj);
    sound_stop_song(0x58);
    return 0;
}

s32 chuckolator_wave_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(obj, obj->target, 0xFF);
    obj->state = chuckolator_wave_roll;
    return 0;
}

void chuckolator_wave_roll_home(struct Actor *obj)
{
    obj->posX -= obj->work.velocity.x;
    if (obj->posX <= obj->targetX)
    {
        actor_release(obj);
    }
}

void chuckolator_wave_roll(struct Actor *obj)
{
    obj->posX -= obj->work.velocity.x;
    if (obj->posX / 0x100 <= -0x40)
    {
        sound_stop_song(0x58);
        actor_release(obj);
    }
}

void chuckolator_wave_wait_home(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = chuckolator_wave_caught;
    }
}

void chuckolator_wave_walk_on(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(0xDB2, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
        obj->timer = 10;
    }
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = chuckolator_wave_release;
    }
}

u32 chuckolator_charge(struct Actor *obj)
{
    obj->state = chuckolator_charge_start;
    return 1;
}

/* turn.side is the hero it shoots at, turn.action the first of the seven pictures. */
u32 chuckolator_shoot(struct Actor *obj)
{
    if (obj->work.turn.time == 0)
    {
        obj->work.turn.action = 3;
    }
    else
    {
        obj->work.turn.action = 9;
    }
    SET_ATTACKED_HERO(obj->work.turn.side, obj);
    obj->state = chuckolator_shoot_start;
    return 1;
}

/* The argument is the speed of the wave (0: 1.5 pixels per frame). */
u32 chuckolator_wave(struct Actor *obj)
{
    if (obj->work.velocity.x == 0)
    {
        obj->work.velocity.x = 0x180;
    }
    obj->state = chuckolator_wave_start;
    return 1;
}

void chuckolator_charge_start(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->state = chuckolator_charge_approach;
}

void chuckolator_shot_gone(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        actor_release(obj);
    }
}

void chuckolator_shoot_start(struct Actor *obj)
{
    sprite_set_action(obj, obj->work.turn.action, 0, 0);
    play_sound(0x88, -1);
    obj->state = chuckolator_shoot_raise;
}

void chuckolator_wave_caught(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = NULL;
    }
}

void chuckolator_wave_start(struct Actor *obj)
{
    sprite_set_action(obj, 5, 0, 0);
    obj->state = chuckolator_wave_release;
    obj->timer = 0;
}

void chuckolator_shoot_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, obj->work.turn.action + 1, 0, 0);
        }
        else
        {
            sprite_set_action(obj, obj->work.turn.action + 4, 0, 0);
        }
        obj->state = chuckolator_shoot_aim;
    }
}

void chuckolator_shoot_aim(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, obj->work.turn.action + 2, 0, 0);
            obj->timer = 8;
            obj->state = chuckolator_shoot_fire;
        }
        else
        {
            sprite_set_action(obj, obj->work.turn.action + 5, 0, 0);
            obj->timer = 8;
            obj->state = chuckolator_shoot_fire;
        }
    }
}

/* Up above the hero, then straight down. */
void mom_piranha_fireball_spit(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        play_sound(0x86, -1);
        effect_spawn_at(0x1C07, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, 0x40D3, obj->baseX / 0x100, obj->baseY / 0x100 + 2,
                            obj->baseZ / 0x100 + 0x20, obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->showFlags.bits.shadow = 6;
        pass_hit_flags(child, obj);
        SEND_SHOT(child, obj);
        child->handlers[CONTACT_BODY] = mom_fireball_touch;
        child->handlers[CONTACT_HAMMER] = mom_fireball_hit_by_hammer;
        MOVE_TO(child, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ + 0x8000,
                0x400);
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
    struct Actor *enemy;
    struct Actor *body;
    u32 hit;
    s32 i;

    FLY_ARC(obj, 0x3800);
    if (obj->timer > obj->work.arc.frames)
    {
        effect_spawn_at(0x1C19, HOME_PX(obj->part), obj);
        body = &obj->part->body;
        hit = HIT_BY(obj->target) | HIT_HAMMER | HIT_COUNTER;
        for (i = 0; i < SLOT_MARIO; i++)
        {
            enemy = &gWorld->slots[i]->body;
            if (enemy->mode.bits.side == SIDE_ENEMY)
            {
                bro_attack_hit(body->target, enemy, enemy->posX / 0x100, enemy->posZ / 0x100, hit);
                sprite_set_action(enemy, 1, 0, 0);
            }
        }
        obj->targetX = 30;
        obj->state = mom_fireball_enemies_wait;
        obj->sprite->flags.bits.hidden = 1;
        obj->posX = 0x12C00;
        play_sound(0x40, -1);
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
        sound_stop_song(0x6C);
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xE, 0, 0);
        }
        obj->timer = 0;
        obj->state = mom_piranha_lash_ready;
    }
}

/* The child is a second picture that lies over Mom Piranha's. */
void mom_piranha_lash_ready(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        if (obj->work.turn.side == 0)
            sprite_set_action(obj, 7, 0, 0);
        else
            sprite_set_action(obj, 0xF, 0, 0);
        child = actor_spawn(obj->part, 0x40D0, BASE_PX(obj), obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->flags.bits.noShadow = 1;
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
        play_sound(0x119, -1);                                \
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
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        obj->touchFlags.bits.hitOnce = obj->touchFlags.bits.hitOnce;
        obj->touchFlags.bits.skipHurt = 0;
        obj->targetX = 0;
        LASH(obj, 9, 0x1534, 0x11, 0x159E);
        obj->state = mom_piranha_lash_swing_back;
    }
}

void mom_piranha_lash_second(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        obj->targetX = 1;
        LASH(obj, 0xB, 0x1569, 0x13, 0x15D3);
        obj->state = mom_piranha_lash_repeat;
    }
}

void mom_piranha_lash_repeat(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->work.turn.time > 0)
        {
            if (obj->work.turn.side == 0)
            {
                sprite_set_action(obj, 8, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 0x10, 0, 0);
            }
            obj->timer = 8;
            obj->state = mom_piranha_lash_first;
        }
        else
        {
            actor_release(obj->child);
            if (obj->work.turn.side == 0)
            {
                sprite_set_action(obj, 0xC, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 0x14, 0, 0);
            }
            obj->state = mom_piranha_lash_go_home;
        }
    }
}

void mom_piranha_lash_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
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
    {
        obj->state = mom_piranha_lash_swing_back;
    }
    else
    {
        obj->state = mom_piranha_lash_repeat;
    }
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
    if (obj->sprite->flags.bits.animDone)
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
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 8, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0x10, 0, 0);
        }
        obj->timer = 8;
        obj->state = mom_piranha_lash_first;
    }
}

s32 mom_fireball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = hammer_contact_check(obj, partner, kind);

    if (contact != 0)
    {
        return contact;
    }
    obj->state = mom_fireball_fly_back;
    return 0;
}

/* Bursts and hurts both heroes. */
s32 mom_fireball_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *mario;
    struct Actor *luigi;

    effect_spawn_at(0x1C19, HOME_PX(obj->target->part), obj);
    play_sound(0x40, -1);
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->mode.bits.side == SIDE_HERO)
    {
        enemy_attack_hit(obj, mario, 0xFF);
    }
    if (luigi->mode.bits.side == SIDE_HERO)
    {
        enemy_attack_hit(obj, luigi, 0xFF);
    }
    obj->state = NULL;
    actor_release(obj);
    return 0;
}

void mom_fireball_enemies_wait(struct Actor *obj)
{
    struct Actor *enemy;
    s32 i;

    if (--obj->targetX <= 0)
    {
        for (i = 0; i < SLOT_MARIO; i++)
        {
            enemy = &gWorld->slots[i]->body;
            if (enemy->mode.bits.side == SIDE_ENEMY)
            {
                if (enemy->part->hp != 0)
                {
                    sprite_set_action(enemy, 0, 0, 0);
                }
                else
                {
                    enemy_defeat(enemy);
                }
            }
        }
        obj->state = NULL;
        actor_release(obj);
    }
}

void mom_fireball_gone(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        actor_release(obj);
    }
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
    if (obj->sprite->flags.bits.animDone)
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
    MOVE_TO(obj, obj->baseX - 0x4800, obj->baseY, obj->baseZ, 0x180);
    obj->timer = 0xA;
    play_sound(0x6C, -1);
    obj->state = mom_piranha_lash_walk;
}

void mom_piranha_fireball_start(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->state = mom_piranha_fireball_inhale;
}

void mom_piranha_fireball_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        play_sound(0x10C, -1);
        effect_spawn_at(0x1BFE, BASE_PX(obj), obj);
        obj->state = mom_piranha_fireball_spit;
    }
}
