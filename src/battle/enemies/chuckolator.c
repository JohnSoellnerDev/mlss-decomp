/* Attacks of the Chuckolator: a wave along the ground, a shot from one of its arms, a charge. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/chuckolator.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

#define SPRITE_CHUCKOLATOR_WAVE 0x408A

#define EFFECT_CHUCKOLATOR_STEP 0xDB2

/* No attack starts with this: the Chuckolator walks up to the hero before it sends the wave, and back
 * afterwards. */
void chuckolator_wave_walk(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(80), obj->target->part->homeY, obj->baseZ, 0x100);
        obj->timer = 0xA;
        obj->state = chuckolator_wave_walk_on;
    }
}

void chuckolator_wave_release(struct Actor *obj)
{
    struct Actor *child;

    if ((++obj->timer) == 30)
        play_sound(0x125, -1);
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        effect_spawn_at(0xD7A, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
        child = actor_spawn(obj->part, SPRITE_CHUCKOLATOR_WAVE, obj->baseX / 256 - 17, obj->baseY / 256 + 2,
                            obj->baseZ / 256, obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->showFlags.shadow = 4;
        child->work.velocity.x = obj->work.velocity.x;
        child->touchFlags.hitOnce = obj->touchFlags.hitOnce;
        child->touchFlags.skipHurt = 0;
        SEND_SHOT(child, obj);
        child->handlers[CONTACT_BODY] = chuckolator_wave_touch;
        child->handlers[CONTACT_HAMMER] = chuckolator_wave_hit_by_hammer;
        child->drawGroup = obj->drawGroup;
        child->state = chuckolator_wave_roll;
        play_sound(SE_GROUND_WAVE, -1);
        obj->state = chuckolator_wave_end;
    }
}

void chuckolator_wave_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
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
        effect_spawn_at(EFFECT_CHUCKOLATOR_STEP, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
        obj->timer = 10;
    }
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        if (obj->work.velocity.y != 0)
        {
            child = actor_spawn(obj->part, SPRITE_CHUCKOLATOR_WAVE, 1, obj->baseY / 256 + 2, obj->baseZ / 256,
                                obj->sprite->oam.flipX, 1);
            obj->child = child;
            child->showFlags.shadow = 4;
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

    if (obj->sprite->flags.animDone && --obj->timer <= 0)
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
            child = actor_spawn(obj->part, 0x408B, TO_PIXELS(obj->baseX) - 0x40, TO_PIXELS(obj->baseY) + 2,
                                TO_PIXELS(obj->baseZ) + 0x30, obj->sprite->oam.flipX, 1);
        else
            child = actor_spawn(obj->part, 0x408C, TO_PIXELS(obj->baseX) - 0x3C, TO_PIXELS(obj->baseY) + 2,
                                TO_PIXELS(obj->baseZ) + 0x1D, obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->showFlags.shadow = 2;
        child->touchFlags.hitOnce = obj->touchFlags.hitOnce;
        child->touchFlags.skipHurt = 0;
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
        child->dh = TO_PIXELS(child->baseZ);
        child->dy = TO_PIXELS(obj->target->part->homeY + pastY);
        child->u.dx = TO_PIXELS(obj->target->part->homeX + pastX);
        play_sound(SE_ENEMY_SHOOT, -1);
    }
}

void chuckolator_charge_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(64), obj->target->part->homeY, obj->baseZ, 0x100);
        obj->timer = 0xA;
        play_sound(SE_ENEMY_CHARGE, -1);
        obj->state = chuckolator_charge_walk;
    }
}

void chuckolator_charge_walk(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_CHUCKOLATOR_STEP, 0xA);
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        obj->timer = 0x14;
        obj->state = chuckolator_charge_strike;
    }
}

void chuckolator_charge_strike(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(16), obj->target->part->homeY, obj->baseZ, 0x200);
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
    TRAIL_EFFECT(obj, EFFECT_CHUCKOLATOR_STEP, 0xA);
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
        return result;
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
        MOVE_TO(obj, PIXELS(obj->u.dx), PIXELS(obj->dy), PIXELS(obj->dh), 0x300);
        obj->state = chuckolator_shot_gone;
        play_sound(SE_APPARITION, -1);
    }
}

void chuckolator_shoot_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

s32 chuckolator_wave_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 missed = hammer_contact_check(obj, partner, kind);

    if (missed != 0)
        return missed;
    effect_spawn_at(0xD82, BASE_PX(obj), obj);
    actor_release(obj);
    sound_stop_song(SE_GROUND_WAVE);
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
        actor_release(obj);
}

void chuckolator_wave_roll(struct Actor *obj)
{
    obj->posX -= obj->work.velocity.x;
    if (TO_PIXELS(obj->posX) <= -0x40)
    {
        sound_stop_song(SE_GROUND_WAVE);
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
        effect_spawn_at(EFFECT_CHUCKOLATOR_STEP, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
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
        obj->work.turn.action = 3;
    else
        obj->work.turn.action = 9;
    SET_ATTACKED_HERO(obj->work.turn.side, obj);
    obj->state = chuckolator_shoot_start;
    return 1;
}

/* The argument is the speed of the wave (0: 1.5 pixels per frame). */
u32 chuckolator_wave(struct Actor *obj)
{
    if (obj->work.velocity.x == 0)
        obj->work.velocity.x = 0x180;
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
        actor_release(obj);
}

void chuckolator_shoot_start(struct Actor *obj)
{
    sprite_set_action(obj, obj->work.turn.action, 0, 0);
    play_sound(SE_WIND_UP, -1);
    obj->state = chuckolator_shoot_raise;
}

void chuckolator_wave_caught(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        obj->state = NULL;
}

void chuckolator_wave_start(struct Actor *obj)
{
    sprite_set_action(obj, 5, 0, 0);
    obj->state = chuckolator_wave_release;
    obj->timer = 0;
}

void chuckolator_shoot_raise(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.turn.side == 0)
            sprite_set_action(obj, obj->work.turn.action + 1, 0, 0);
        else
            sprite_set_action(obj, obj->work.turn.action + 4, 0, 0);
        obj->state = chuckolator_shoot_aim;
    }
}

void chuckolator_shoot_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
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
