/* Attacks of Fawful (hangs a block over each hero, which keeps them from jumping, and sweeps a laser over the
 * ground after a countdown), Dry Bones (throws its head, which comes back) and the Koopalings (fireballs that
 * can be hit back). */

#include "global.h"
#include "struct/sprite_node.h"
#include "struct/actor.h"
#include "struct/world.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/sprite.h"
#include "struct/battle_sound.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/companion_jump_land.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "actor/actor_motion.h"
#include "globals.h"
#include "actor/actor_inline.h"
#include "actor/actor_shot.h"

extern s8 gLaserBeamAngles;
extern const s8 gLaserBeamWaits[];
extern const s16 gLaserBeamSpeeds[];

void fawful_laser_add_blocks(struct Actor *obj)
{
    s32 i;

    obj->part->body.work.laserSweep.blocks = 0;
    for (i = SLOT_MARIO; i <= SLOT_LUIGI; i++)
    {
        struct Actor *hero = &gWorld->slots[i]->body;

        if (hero->mode.bits.side == SIDE_HERO)
        {
            struct Actor *child = actor_spawn_child(obj, 0x4147, NULL);

            PLAY_LOOP(child, 2);
            child->flags.bits.noShadow = 1;
            child->drawDepth = hero->drawDepth - 1;
            child->posX = hero->baseX;
            child->posY = hero->baseY;
            child->posZ = 0xA000;
            child->target = hero;
            child->state = laser_block_start;
            obj->part->body.work.laserSweep.blocks++;
        }
    }
    obj->part->enemyState = 1;
    PLAY_ONCE(obj, 7);
    obj->state = fawful_laser_add_clock;
}

void fawful_laser_add_clock(struct Actor *obj)
{
    if (obj->part->body.work.laserSweep.blocks == 0)
    {
        struct Actor *child = actor_spawn_child(obj, 0x8031, NULL);

        child->flags.bits.noShadow = 1;
        child->drawDepth = obj->drawDepth - 1;
        child->posX += 0x2000;
        child->posZ += 0x2000;
        sprite_set_action(child, 5, 0, 0);
        child->sprite->oam.bits.flipX = 0;
        sprite_set_action(obj, 8, 0, 0);
        obj->timer = 0;
        obj->work.laserSweep.blocks = 0x14;
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        obj->state = fawful_laser_count_down;
    }
}

void fawful_laser_count_down(struct Actor *obj)
{
    if (obj->work.laserSweep.blocks > 0)
    {
        obj->work.laserSweep.blocks--;
        if (obj->work.laserSweep.blocks == 0)
        {
            obj->work.laserSweep.blocks = 20;
            effect_spawn_at(0x227F, BASE_PX(obj), obj);
        }
    }
    if (++obj->timer > 49)
    {
        obj->timer = 0;
        if (obj->child->sprite->anim != 0)
        {
            sprite_set_action(obj->child, obj->child->sprite->anim - 1, 0, 0);
            play_sound(0x10A, -1);
        }
        else
        {
            sprite_hide(obj->child->sprite);
            effect_spawn_at(0x2291, BASE_PX(obj), obj);
            PLAY_LOOP(obj, 9);
            obj->state = fawful_laser_shoot;
        }
    }
}

/* The beam is an actor for its bright end, and that one's child is the chain of 13 points it is drawn with. */
void fawful_laser_shoot(struct Actor *obj)
{
    struct Actor *child;
    struct SpriteNode *prev;
    struct SpriteNode *node;
    s32 i;

    if (obj->sprite->flags.bits.animDone)
    {
        effect_spawn_at(0x229B, BASE_PX(obj), obj);
        child = obj->child;
        child->posX = obj->posX;
        child->posY = obj->posY;
        child->posZ = obj->posZ;
        sprite_set_action(child, 0, 0x4146, 0);
        child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        child->state = sweep_laser_grow;
        play_sound(0xD2, -1);
        child = actor_spawn_child(child, 0x4145, NULL);
        child->flags.bits.noShadow = 1;
        PLAY_ONCE(child, 0);
        prev = ACTOR_NODE(child);
        DRAW_AT_NODES(child);
        for (i = 0; i < 12; i++)
        {
            prev->next = sprite_node_alloc(child->posX, child->posY, child->posZ);
            prev = prev->next;
        }
        prev->next = NULL;
        PLAY_LOOP(obj, 0xA);
        obj->state = fawful_laser_watch;
    }
}

void laser_block_start(struct Actor *obj)
{
    path_set_end(obj, obj->baseX / 0x100, obj->baseY / 0x100,
                 (obj->target->part->id == PART_ID_MARIO) ? 0x22 : 0x26, 0x100);
    path_set_speed(obj, 0x300);
    play_sound(0xA3, -1);
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = laser_block_touch;
    obj->touchFlags.bits.hitOnce = 0;
    obj->touchFlags.bits.skipHurt = 0;
    obj->u.dx = obj->work.laserSweep.hits;
    PLAY_LOOP(obj, 0);
    obj->state = laser_block_come_down;
}

void laser_block_come_down(struct Actor *obj)
{
    u8 moving = path_step(obj);

    if (obj->work.laserBlock.rise != 0)
    {
        obj->dh -= 0xA0;
        obj->work.laserBlock.rise += obj->dh;
        if (!(obj->work.laserBlock.rise > 0))
        {
            obj->work.laserBlock.rise = 0;
            obj->dh = 0;
            sprite_set_action(obj, 0, 0, 0);
        }
        obj->posZ += obj->work.laserBlock.rise;
    }
    if (moving == 0)
    {
        obj->part->body.work.laserSweep.blocks--;
        obj->state = laser_block_hover;
    }
}

void laser_block_hover(struct Actor *obj)
{
    struct Actor *partner;

    if (obj->baseZ > ((obj->targetZ >> 16) << 8) || obj->dh > 0)
    {
        if (obj->work.laserBlock.rise != 0)
        {
            obj->posZ += obj->work.laserBlock.rise;
            obj->work.laserBlock.rise = 0;
        }
        obj->dh -= 0xA0;
        obj->posZ += obj->dh;
        if (obj->posZ <= ((obj->targetZ >> 16) << 8))
        {
            obj->dh = 0;
            obj->posZ = (obj->targetZ >> 16) << 8;
            sprite_set_action(obj, 0, 0, 0);
        }
    }
    partner = obj->target;
    if (partner->mode.bits.side == SIDE_HERO && partner->sprite->anim == 8)
    {
        sprite_set_action(partner, 0, 0, 0);
        partner->state = NULL;
    }
    if (obj->part->enemyState == 0)
    {
        contact_list_remove(obj);
        path_set_end(obj, obj->baseX / 0x100, obj->baseY / 0x100, 0xA0, 0x100);
        path_set_speed(obj, 0x400);
        PLAY_LOOP(obj, 2);
        play_sound(0xA3, -1);
        obj->state = laser_block_leave;
    }
}

s32 laser_block_touch(struct Actor *obj, struct Actor *hitter, s32 kind)
{
    hitter->dh = 0;
    if (obj->u.dx > 0)
    {
        obj->u.dx -= 1;
    }
    if (obj->u.dx == 0)
    {
        effect_spawn_at(0x22AB, BASE_PX(obj), NULL);
        play_sound(0x55, -1);
        actor_release(obj);
        return -2;
    }
    obj->dh = 0x300;
    obj->work.laserBlock.rise = 0x300;
    PLAY_LOOP(obj, 1);
    play_sound(0x47, -1);
    return 0;
}

void sweep_laser_grow(struct Actor *obj)
{
    struct Actor *child;

    obj->dh = 0;
    obj->work.sweepLaser.angle = gLaserBeamAngles << 8;
    sweep_laser_stretch(obj);
    if (obj->child->sprite->flags.bits.animDone)
    {
        PLAY_LOOP(obj, 1);
        child = obj->child;
        PLAY_LOOP(child, 1);
        obj->state = sweep_laser_wait;
        obj->timer = gLaserBeamWaits[obj->dh];
        sweep_laser_wait(obj);
    }
}

/* Turns from one of gLaserBeamAngles to the next, five times. It hurts a hero less than 13 pixels up who is
 * close to the line. */
void sweep_laser_sweep(struct Actor *obj)
{
    s32 step = gLaserBeamSpeeds[obj->dh];
    s8 *startBytes = &gLaserBeamAngles;
    s32 nextSpeed = obj->dh + 1;
    s32 goal = startBytes[nextSpeed] << 8;
    s32 tick = obj->work.sweepLaser.angle + step;
    s32 i;
    struct Actor *child;
    s32 toX;
    s32 toY;
    s32 toZ;
    s32 dot;

    if ((goal - tick) * step <= 0)
    {
        tick = goal;
        goal = 0x10000;
    }
    obj->work.sweepLaser.angle = tick;
    sweep_laser_stretch(obj);
    for (i = SLOT_MARIO; i <= SLOT_LUIGI; i++)
    {
        struct Actor *hero = &gWorld->slots[i]->body;

        if (hero->mode.bits.side == SIDE_HERO)
        {
            if (hero->mode.bits.hold == 0 && hero->baseZ <= 0xC00)
            {
                s32 fromX = obj->baseX;
                s32 fromY = obj->baseY;
                s32 fromZ = obj->baseZ;

                battle_map_world_to_screen(gWorld->battleMap, &fromX, &fromY, &fromZ, 0);
                toX = hero->baseX;
                toY = hero->baseY - 0x1400;
                toZ = 0;
                battle_map_world_to_screen(gWorld->battleMap, &toX, &toY, &toZ, 0);
                dot = ((toX - fromX) * (gSineTable[(tick / 0x100) & 0xFF] / 0x40) +
                       (toY - fromY) * (gCosineTable[(tick / 0x100) & 0xFF] / 0x40)) /
                      0x2000;
                if (dot * dot <= 0xFFF)
                    enemy_attack_hit(obj, hero, 0xFF);
            }
        }
    }
    if (goal == 0x10000)
    {
        if (++obj->dh <= 4)
        {
            obj->state = sweep_laser_wait;
            obj->timer = gLaserBeamWaits[obj->dh];
            if (obj->timer > 0)
                obj->timer--;
            else
                obj->state = sweep_laser_sweep;
        }
        else
        {
            obj->part->enemyState = 0;
            PLAY_ONCE(obj, 2);
            child = obj->child;
            PLAY_ONCE(child, 2);
            obj->state = sweep_laser_fade;
        }
    }
}

void sweep_laser_stretch(struct Actor *obj)
{
    s32 angle = obj->work.sweepLaser.angle;
    struct Actor *child = obj->child;
    struct SpriteNode *node;
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 step;

    child->sprite->rotation = angle;
    baseX = obj->baseX;
    baseY = obj->baseY;
    baseZ = obj->baseZ;
    dx = -(gCosineTable[(angle / 0x100) & 0xFF] / 0x40) * 320;
    dy = (gSineTable[(angle / 0x100) & 0xFF] / 0x40) * 320;
    dz = 0;
    for (node = ACTOR_NODE(child), step = 1; node != NULL; node = node->next, step += 2)
    {
        node->x = baseX + DIV(dx * step, 0x18);
        node->y = baseY + DIV(dy * step, 0x18);
        node->z = baseZ + DIV(dz * step, 0x18);
    }
}

void sweep_laser_fade(struct Actor *obj)
{
    sweep_laser_stretch(obj);
    if (obj->child->sprite->flags.bits.animDone)
    {
        sound_stop_song(0xD2);
        actor_release(obj->child);
        actor_release(obj);
    }
}

void sweep_laser_wait(struct Actor *obj)
{
    if (obj->timer > 0)
    {
        obj->timer -= 1;
    }
    else
    {
        obj->state = sweep_laser_sweep;
    }
}

void laser_block_leave(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        actor_release(obj);
    }
}

void fawful_laser_watch(struct Actor *obj)
{
    if (obj->part->enemyState == 0)
    {
        PLAY_LOOP(obj, 0xB);
        obj->state = fawful_laser_end;
    }
}

/* The argument: how often a block has to be hit until it is gone. */
s32 fawful_laser(struct Actor *obj)
{
    obj->state = fawful_laser_add_blocks;
    return 1;
}

void fawful_laser_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, -1, 0);
        obj->state = NULL;
    }
}

/* It stands between the rows of the two heroes. */
void dry_bones_toss_head_approach(struct Actor *obj)
{
    AIM_BEFORE_HEROES(obj, obj->work.toss.distance);
    START_MOVE(obj, 0x600);
    sprite_set_action(obj, 0xF, 0, 0);
    obj->state = dry_bones_toss_head_aim;
}

/* The head slows down evenly and turns round at the hero. */
void dry_bones_toss_head_release(struct Actor *obj)
{
    struct Sprite *spr = obj->sprite;
    struct Actor *child;

    if (spr->flags.bits.animDone)
    {
        s32 art = obj->target->part->id == PART_ID_MARIO ? 0x4062 : 0x4063;

        child = actor_spawn(obj->part, art, obj->baseX / 0x100 - 0xA, obj->baseY / 0x100,
                            obj->baseZ / 0x100 + 0xD, spr->oam.bits.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 1);
        child->state = thrown_head_fly;
        child->onEnd = actor_end_attack;
        child->onHit = thrown_head_stop;
        child->attack = obj->attack;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_JUMP] = thrown_head_hit_by_jump;
        child->handlers[CONTACT_HAMMER] = thrown_head_hit_by_hammer;
        pass_work(child, obj);
        child->target = obj->target;
        THROW_AND_RETURN(child, obj->work.toss.speed);
        play_sound(0x89, -1);
        sprite_set_action(obj, 0x12, 0, 0);
        obj->attack = NULL;
        obj->state = NULL;
        obj->onEnd = NULL;
    }
}

void thrown_head_fly(struct Actor *obj)
{
    DRY_BONES_HEAD_FLY(obj, 0x13, dry_bones_toss_head_end);
}

s32 thrown_head_hit_by_jump(struct Actor *target, struct Actor *attacker, s32 kind)
{
    s32 contact = jump_contact_check(target, attacker, kind);

    if (contact == 0)
    {
        s32 damage = counter_damage(attacker, target, attacker->part->damageScale);

        hit_apply(attacker, target, damage, 0, attacker->posX / 0x100, attacker->posZ / 0x100, 0);
        thrown_head_stop(target);
        target->timer = 8;
    }
    return contact;
}

s32 thrown_head_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind)
{
    s32 slot = hammer_contact_check(obj, other, kind);

    if (slot == 0)
    {
        s32 damage = counter_damage(other, obj, other->part->damageScale);

        hit_apply(other, obj, damage, 0, other->posX / 0x100, other->posZ / 0x100, 0);
        thrown_head_stop(obj);
        obj->timer = 8;
    }
    return slot;
}

void thrown_head_wait(struct Actor *obj)
{
    if (obj->timer != 0)
    {
        obj->timer -= 1;
    }
    else if (obj->sprite->anim == 0)
    {
        struct ActorPart *part = obj->part;

        MOVE_TO(obj, part->body.baseX - 0xA00, part->body.baseY, part->body.baseZ + 0xD00, 0x400);
        obj->dy = part->body.baseZ + 0x680;
        obj->dh = 0;
        obj->state = thrown_head_return;
    }
}

void thrown_head_return(struct Actor *obj)
{
    u16 *fallSpeed = &obj->dh;

    *fallSpeed = (obj->dy - obj->baseZ) / 8 + *fallSpeed;
    obj->posZ += (s16)*fallSpeed;
    if (obj->motionLeft == 0)
    {
        DRY_BONES_CATCH_HEAD(obj, 0x13, dry_bones_toss_head_end);
    }
}

void thrown_head_stop(struct Actor *obj)
{
    obj->motionLeft = 0;
    obj->state = thrown_head_wait;
    obj->timer = 0;
}

void dry_bones_toss_head_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = enemy_go_home_when_there;
    }
}

void dry_bones_toss_head_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct Actor *partner = obj->target;

        PLAY_THEN(obj, 0xF - partner->part->id, obj->work.toss.delay, dry_bones_toss_head_swing);
        play_sound(0x62, -1);
    }
}

/* The arguments: speed of the head, frames before the throw, and how far away it stands. */
s32 dry_bones_toss_head(struct Actor *obj)
{
    obj->state = dry_bones_toss_head_approach;
    return 1;
}

void dry_bones_toss_head_swing(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    if (partner->part->id == PART_ID_MARIO)
    {
        sprite_set_action(obj, 0x14, 0, 0);
    }
    if (partner->part->id == PART_ID_LUIGI)
    {
        sprite_set_action(obj, 0x15, 0, 0);
    }
    obj->state = dry_bones_toss_head_release;
}

/* Where the tip of the wand is, in pixels from the Koopaling */
#define WAND_TIP_AT(obj, x, z) \
    {                          \
        (obj)->targetX = x;    \
        (obj)->targetY = 1;    \
        (obj)->targetZ = z;    \
    }

/* The target is used for the tip of the wand here, in pixels from the actor. */
void koopaling_fireball_raise_wand(struct Actor *obj)
{
    u32 type = SPRITE_ID(obj->sprite);

    if (type == 0x4018)
    {
        WAND_TIP_AT(obj, -1, 0x18);
    }
    else if (type == 0x401A)
    {
        WAND_TIP_AT(obj, -1, 0x13);
    }
    else if (type == 0x401E)
    {
        WAND_TIP_AT(obj, -3, 0x13);
    }
    else if (type == 0x401D)
    {
        WAND_TIP_AT(obj, -2, 0x1A);
    }
    else if (type == 0x401C)
    {
        WAND_TIP_AT(obj, -4, 0x16);
    }
    else if (type == 0x4019)
    {
        WAND_TIP_AT(obj, -3, 0x16);
    }
    else if (type == 0x401B)
    {
        WAND_TIP_AT(obj, -5, 0x15);
    }
    sprite_set_action(obj, 3, 0, 0);

    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->state = koopaling_fireball_charge;
}

void koopaling_fireball_charge(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        play_sound(0x116, -1);
        PLAY_LOOP(obj, 4);
        if (obj->part->hp != 0)
        {
            obj->motionStart = UDIV(0x4000, 0x3C);
            obj->progress = 0;
            obj->flags.bits.absTarget = 0;
        }
        obj->work.wand.effectTimer = 0;
        obj->state = koopaling_fireball_charging;
    }
}

void koopaling_fireball_charging(struct Actor *obj)
{
    path_advance_flagged(obj);
    obj->work.wand.effectTimer += 1;
    if (obj->work.wand.effectTimer > 12)
    {
        obj->work.wand.effectTimer = 0;
        effect_spawn_at(0x2622, obj->posX / 0x100 + obj->targetX, obj->posY / 0x100 + obj->targetY,
                        obj->posZ / 0x100 + obj->targetZ, obj);
    }
    if (obj->flags.motion.done)
    {
        play_sound(SE_ENEMY_SHOOT, -1);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = koopaling_fireball_shoot;
    }
}

void koopaling_fireball_shoot(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct Actor *shot;

        effect_spawn_at(0x263A, obj->posX / 0x100 + obj->targetX, obj->posY / 0x100 + obj->targetY,
                        obj->posZ / 0x100 + obj->targetZ, obj);
        shot = actor_spawn_child(obj, 0x4040, NULL);
        shot->posX += obj->targetX << 8;
        shot->posY += obj->targetY << 8;
        shot->posZ += obj->targetZ << 8;
        shot->showFlags.bits.shadow = 2;
        shot->state = wand_fireball_start;
        sprite_set_action(obj, 6, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = koopaling_fireball_end;
    }
}

void wand_fireball_start(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = wand_fireball_touch;
    obj->handlers[CONTACT_HAMMER] = wand_fireball_hit_by_hammer;
    if (obj->part->hp != 0)
    {
        s32 height = obj->work.wand.height;

        path_set_end(obj, partner->baseX / 0x100, partner->baseY / 0x100, height, -1);
        obj->arcHeight = obj->work.wand.arcHeight;
        path_set_jump_speed(obj, obj->work.wand.speed << 8);
    }
    obj->state = wand_fireball_fly;
}

void wand_fireball_fly_back(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    path_step(obj);
    if (obj->flags.motion.done)
    {
        struct Actor *member = obj->part->body.target;

        play_sound(SE_SHOT_BURST, -1);
        bro_attack_hit(member, partner, 0, 0,
                       (member->part->id != -1) ? HIT_LUIGI | HIT_HAMMER | HIT_COUNTER
                                                : HIT_MARIO | HIT_HAMMER | HIT_COUNTER);
        partner->jumpInit = 0x193;
        effect_spawn_at(0x2659, POS_PX(partner), partner);
        sprite_hide(obj->sprite);
        obj->state = wand_fireball_wait;
    }
}

void wand_fireball_wait(struct Actor *obj)
{
    if (obj->part->body.sprite->anim == 0)
    {
        actor_release(obj);
    }
}

void wand_fireball_fly(struct Actor *obj)
{
    path_step(obj);
    if (obj->flags.motion.done)
    {
        actor_release(obj);
    }
}

s32 wand_fireball_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind)
{
    s32 slot = hammer_contact_check(obj, other, kind);

    if (slot == 0)
    {
        effect_spawn_at(0x2661, POS_PX(obj), obj);
        contact_list_remove(obj);
        obj->target = &obj->part->body;
        obj->state = wand_fireball_turn_back;
    }
    return slot;
}

s32 wand_fireball_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 result = enemy_attack_hit(obj, partner, kind);
    effect_spawn_at(0x2651, POS_PX(obj), obj);
    actor_release(obj);
    return result;
}

void koopaling_fireball_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_LOOP(obj, 7);
        obj->state = NULL;
    }
}

/* The arguments: height it goes for, speed and height of the arc. */
s32 koopaling_fireball(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = koopaling_fireball_raise_wand;
    obj->motionSpeed = 0x100;
    return 1;
}

void wand_fireball_turn_back(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    if (obj->part->hp != 0)
    {
        u16 height;

        path_set_end(obj, partner->baseX / 0x100, partner->baseY / 0x100, 0x10, -1);
        height = 0x10;
        obj->arcHeight = height;
        path_set_jump_speed(obj, 0x600);
    }
    obj->state = wand_fireball_fly_back;
}
