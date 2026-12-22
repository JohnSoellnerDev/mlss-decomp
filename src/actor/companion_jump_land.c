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

void fawful_laser_add_blocks(struct Actor *body)
{
    struct Actor *hero;
    struct Actor *child;
    s32 i;

    body->part->body.work.laserSweep.blocks = 0;
    for (i = SLOT_MARIO; i <= SLOT_LUIGI; i++)
    {
        hero = &gWorld->slots[i]->body;
        if (hero->mode.bits.side == SIDE_HERO)
        {
            child = actor_spawn_child(body, 0x4147, NULL);
            PLAY_LOOP(child, 2);
            child->flags.bits.noShadow = 1;
            child->drawDepth = hero->drawDepth - 1;
            child->posX = hero->baseX;
            child->posY = hero->baseY;
            child->posZ = 0xA000;
            child->target = hero;
            child->state = laser_block_start;
            body->part->body.work.laserSweep.blocks++;
        }
    }
    body->part->enemyState = 1;
    PLAY_ONCE(body, 7);
    body->state = fawful_laser_add_clock;
}

void fawful_laser_add_clock(struct Actor *body)
{
    struct Actor *child;

    if (body->part->body.work.laserSweep.blocks == 0)
    {
        child = actor_spawn_child(body, 0x8031, NULL);
        child->flags.bits.noShadow = 1;
        child->drawDepth = body->drawDepth - 1;
        child->posX += 0x2000;
        child->posZ += 0x2000;
        sprite_set_action(child, 5, 0, 0);
        child->sprite->oam.bits.flipX = 0;
        sprite_set_action(body, 8, 0, 0);
        body->timer = 0;
        body->work.laserSweep.blocks = 0x14;
        body->sprite->flags.bits.mode = ANIM_LOOP;
        body->state = fawful_laser_count_down;
    }
}

void fawful_laser_count_down(struct Actor *body)
{
    if (body->work.laserSweep.blocks > 0)
    {
        body->work.laserSweep.blocks--;
        if (body->work.laserSweep.blocks == 0)
        {
            body->work.laserSweep.blocks = 20;
            effect_spawn_at(0x227F, BASE_PX(body), body);
        }
    }
    if (++body->timer > 49)
    {
        body->timer = 0;
        if (body->child->sprite->anim != 0)
        {
            sprite_set_action(body->child, body->child->sprite->anim - 1, 0, 0);
            play_sound(0x10A, -1);
        }
        else
        {
            sprite_hide(body->child->sprite);
            effect_spawn_at(0x2291, BASE_PX(body), body);
            PLAY_LOOP(body, 9);
            body->state = fawful_laser_shoot;
        }
    }
}

/* The beam is an actor for its bright end, and that one's child is the chain of 13 points it is drawn with. */
void fawful_laser_shoot(struct Actor *body)
{
    struct Actor *child;
    struct SpriteNode *prev;
    struct SpriteNode *node;
    s32 i;

    if (body->sprite->flags.bits.animDone)
    {
        effect_spawn_at(0x229B, BASE_PX(body), body);
        child = body->child;
        child->posX = body->posX;
        child->posY = body->posY;
        child->posZ = body->posZ;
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
        PLAY_LOOP(body, 0xA);
        body->state = fawful_laser_watch;
    }
}

void laser_block_start(struct Actor *body)
{
    path_set_end(body, body->baseX / 0x100, body->baseY / 0x100,
                 (body->target->part->id == PART_ID_MARIO) ? 0x22 : 0x26, 0x100);
    path_set_speed(body, 0x300);
    play_sound(0xA3, -1);
    contact_list_add_enemy(body);
    body->handlers[CONTACT_BODY] = laser_block_touch;
    body->touchFlags.bits.hitOnce = 0;
    body->touchFlags.bits.skipHurt = 0;
    body->u.dx = body->work.laserSweep.hits;
    PLAY_LOOP(body, 0);
    body->state = laser_block_come_down;
}

void laser_block_come_down(struct Actor *body)
{
    u8 moving;

    moving = path_step(body);
    if (body->work.laserBlock.rise != 0)
    {
        body->dh = body->dh - 0xA0;
        body->work.laserBlock.rise = body->work.laserBlock.rise + body->dh;
        if (!(body->work.laserBlock.rise > 0))
        {
            body->work.laserBlock.rise = 0;
            body->dh = 0;
            sprite_set_action(body, 0, 0, 0);
        }
        body->posZ += body->work.laserBlock.rise;
    }
    if (moving == 0)
    {
        body->part->body.work.laserSweep.blocks--;
        body->state = laser_block_hover;
    }
}

void laser_block_hover(struct Actor *body)
{
    struct Actor *partner;

    if (body->baseZ > ((body->targetZ >> 16) << 8) || body->dh > 0)
    {
        if (body->work.laserBlock.rise != 0)
        {
            body->posZ += body->work.laserBlock.rise;
            body->work.laserBlock.rise = 0;
        }
        body->dh = body->dh - 0xA0;
        body->posZ += body->dh;
        if (body->posZ <= ((body->targetZ >> 16) << 8))
        {
            body->dh = 0;
            body->posZ = (body->targetZ >> 16) << 8;
            sprite_set_action(body, 0, 0, 0);
        }
    }
    partner = body->target;
    if (partner->mode.bits.side == SIDE_HERO && partner->sprite->anim == 8)
    {
        sprite_set_action(partner, 0, 0, 0);
        partner->state = NULL;
    }
    if (body->part->enemyState == 0)
    {
        contact_list_remove(body);
        path_set_end(body, body->baseX / 0x100, body->baseY / 0x100, 0xA0, 0x100);
        path_set_speed(body, 0x400);
        PLAY_LOOP(body, 2);
        play_sound(0xA3, -1);
        body->state = laser_block_leave;
    }
}

s32 laser_block_touch(struct Actor *body, struct Actor *hitter, s32 kind)
{
    hitter->dh = 0;
    if (body->u.dx > 0)
    {
        body->u.dx = body->u.dx - 1;
    }
    if (body->u.dx == 0)
    {
        effect_spawn_at(0x22AB, BASE_PX(body), NULL);
        play_sound(0x55, -1);
        actor_release(body);
        return -2;
    }
    body->dh = 0x300;
    body->work.laserBlock.rise = 0x300;
    PLAY_LOOP(body, 1);
    play_sound(0x47, -1);
    return 0;
}

void sweep_laser_grow(struct Actor *body)
{
    struct Actor *child;

    body->dh = 0;
    body->work.sweepLaser.angle = gLaserBeamAngles << 8;
    sweep_laser_stretch(body);
    if (body->child->sprite->flags.bits.animDone)
    {
        PLAY_LOOP(body, 1);
        child = body->child;
        PLAY_LOOP(child, 1);
        body->state = sweep_laser_wait;
        body->timer = gLaserBeamWaits[body->dh];
        sweep_laser_wait(body);
    }
}

/* Turns from one of gLaserBeamAngles to the next, five times. It hurts a hero less than 13 pixels up who is
 * close to the line. */
void sweep_laser_sweep(struct Actor *body)
{
    s32 step;
    s8 *startBytes;
    s32 nextSpeed;
    s32 goal;
    s32 tick;
    s32 i;
    struct Actor *hero;
    struct Actor *child;
    s32 fromX;
    s32 fromY;
    s32 fromZ;
    s32 toX;
    s32 toY;
    s32 toZ;
    s32 dot;

    step = gLaserBeamSpeeds[body->dh];
    startBytes = &gLaserBeamAngles;
    nextSpeed = body->dh + 1;
    goal = startBytes[nextSpeed] << 8;
    tick = body->work.sweepLaser.angle + step;
    if ((goal - tick) * step <= 0)
    {
        tick = goal;
        goal = 0x10000;
    }
    body->work.sweepLaser.angle = tick;
    sweep_laser_stretch(body);
    for (i = SLOT_MARIO; i <= SLOT_LUIGI; i++)
    {
        hero = &gWorld->slots[i]->body;
        if (hero->mode.bits.side == SIDE_HERO)
        {
            if (hero->mode.bits.hold == 0 && hero->baseZ <= 0xC00)
            {
                fromX = body->baseX;
                fromY = body->baseY;
                fromZ = body->baseZ;
                battle_map_world_to_screen(gWorld->battleMap, &fromX, &fromY, &fromZ, 0);
                toX = hero->baseX;
                toY = hero->baseY - 0x1400;
                toZ = 0;
                battle_map_world_to_screen(gWorld->battleMap, &toX, &toY, &toZ, 0);
                dot = ((toX - fromX) * (gSineTable[(tick / 0x100) & 0xFF] / 0x40) +
                       (toY - fromY) * (gCosineTable[(tick / 0x100) & 0xFF] / 0x40)) /
                      0x2000;
                if (dot * dot <= 0xFFF)
                    enemy_attack_hit(body, hero, 0xFF);
            }
        }
    }
    if (goal == 0x10000)
    {
        if (++body->dh <= 4)
        {
            body->state = sweep_laser_wait;
            body->timer = gLaserBeamWaits[body->dh];
            if (body->timer > 0)
                body->timer--;
            else
                body->state = sweep_laser_sweep;
        }
        else
        {
            body->part->enemyState = 0;
            PLAY_ONCE(body, 2);
            child = body->child;
            PLAY_ONCE(child, 2);
            body->state = sweep_laser_fade;
        }
    }
}

void sweep_laser_stretch(struct Actor *body)
{
    s32 angle;
    struct Actor *child;
    struct SpriteNode *node;
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 step;

    angle = body->work.sweepLaser.angle;
    child = body->child;
    child->sprite->rotation = angle;
    baseX = body->baseX;
    baseY = body->baseY;
    baseZ = body->baseZ;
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

void sweep_laser_fade(struct Actor *body)
{
    sweep_laser_stretch(body);
    if (body->child->sprite->flags.bits.animDone)
    {
        sound_stop_song(0xD2);
        actor_release(body->child);
        actor_release(body);
    }
}

void sweep_laser_wait(struct Actor *body)
{
    if (body->timer > 0)
    {
        body->timer = body->timer - 1;
    }
    else
    {
        body->state = sweep_laser_sweep;
    }
}

void laser_block_leave(struct Actor *body)
{
    if (path_step(body) == 0)
    {
        actor_release(body);
    }
}

void fawful_laser_watch(struct Actor *body)
{
    if (body->part->enemyState == 0)
    {
        PLAY_LOOP(body, 0xB);
        body->state = fawful_laser_end;
    }
}

/* The argument: how often a block has to be hit until it is gone. */
s32 fawful_laser(struct Actor *body)
{
    body->state = fawful_laser_add_blocks;
    return 1;
}

void fawful_laser_end(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 0, -1, 0);
        body->state = NULL;
    }
}

/* It stands between the rows of the two heroes. */
void dry_bones_toss_head_approach(struct Actor *body)
{
    AIM_BEFORE_HEROES(body, body->work.toss.distance);
    START_MOVE(body, 0x600);
    sprite_set_action(body, 0xF, 0, 0);
    body->state = dry_bones_toss_head_aim;
}

/* The head slows down evenly and turns round at the hero. */
void dry_bones_toss_head_release(struct Actor *body)
{
    struct Sprite *spr = body->sprite;
    struct Actor *child;
    s32 art;

    if (spr->flags.bits.animDone)
    {
        art = body->target->part->id == PART_ID_MARIO ? 0x4062 : 0x4063;
        child = actor_spawn(body->part, art, body->baseX / 0x100 - 0xA, body->baseY / 0x100,
                            body->baseZ / 0x100 + 0xD, spr->oam.bits.flipX, 1);
        body->child = child;
        obj_child_flags(body, child, 1);
        child->state = thrown_head_fly;
        child->onEnd = actor_end_attack;
        child->onHit = thrown_head_stop;
        child->attack = body->attack;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_JUMP] = thrown_head_hit_by_jump;
        child->handlers[CONTACT_HAMMER] = thrown_head_hit_by_hammer;
        pass_work(child, body);
        child->target = body->target;
        THROW_AND_RETURN(child, body->work.toss.speed);
        play_sound(0x89, -1);
        sprite_set_action(body, 0x12, 0, 0);
        body->attack = NULL;
        body->state = NULL;
        body->onEnd = NULL;
    }
}

void thrown_head_fly(struct Actor *body)
{
    DRY_BONES_HEAD_FLY(body, 0x13, dry_bones_toss_head_end);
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

s32 thrown_head_hit_by_hammer(struct Actor *body, struct Actor *other, s32 kind)
{
    s32 slot = hammer_contact_check(body, other, kind);

    if (slot == 0)
    {
        s32 damage = counter_damage(other, body, other->part->damageScale);

        hit_apply(other, body, damage, 0, other->posX / 0x100, other->posZ / 0x100, 0);
        thrown_head_stop(body);
        body->timer = 8;
    }
    return slot;
}

void thrown_head_wait(struct Actor *body)
{
    if (body->timer != 0)
    {
        body->timer = body->timer - 1;
    }
    else if (body->sprite->anim == 0)
    {
        struct ActorPart *data = body->part;

        MOVE_TO(body, data->body.baseX - 0xA00, data->body.baseY, data->body.baseZ + 0xD00, 0x400);
        body->dy = data->body.baseZ + 0x680;
        body->dh = 0;
        body->state = thrown_head_return;
    }
}

void thrown_head_return(struct Actor *body)
{
    u16 *fallSpeed = &body->dh;

    *fallSpeed = (body->dy - body->baseZ) / 8 + *fallSpeed;
    body->posZ += (s16)*fallSpeed;
    if (body->motionLeft == 0)
    {
        DRY_BONES_CATCH_HEAD(body, 0x13, dry_bones_toss_head_end);
    }
}

void thrown_head_stop(struct Actor *body)
{
    body->motionLeft = 0;
    body->state = thrown_head_wait;
    body->timer = 0;
}

void dry_bones_toss_head_end(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        body->state = enemy_go_home_when_there;
    }
}

void dry_bones_toss_head_aim(struct Actor *body)
{
    if (body->motionLeft == 0)
    {
        struct Actor *partner = body->target;

        PLAY_THEN(body, 0xF - partner->part->id, body->work.toss.delay, dry_bones_toss_head_swing);
        play_sound(0x62, -1);
    }
}

/* The arguments: speed of the head, frames before the throw, and how far away it stands. */
s32 dry_bones_toss_head(struct Actor *body)
{
    body->state = dry_bones_toss_head_approach;
    return 1;
}

void dry_bones_toss_head_swing(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (partner->part->id == PART_ID_MARIO)
    {
        sprite_set_action(body, 0x14, 0, 0);
    }
    if (partner->part->id == PART_ID_LUIGI)
    {
        sprite_set_action(body, 0x15, 0, 0);
    }
    body->state = dry_bones_toss_head_release;
}

/* Where the tip of the wand is, in pixels from the Koopaling */
#define WAND_TIP_AT(body, x, z) \
    {                           \
        (body)->targetX = x;    \
        (body)->targetY = 1;    \
        (body)->targetZ = z;    \
    }

/* The target is used for the tip of the wand here, in pixels from the actor. */
void koopaling_fireball_raise_wand(struct Actor *body)
{
    u32 type = SPRITE_ID(body->sprite);

    if (type == 0x4018)
    {
        WAND_TIP_AT(body, -1, 0x18);
    }
    else if (type == 0x401A)
    {
        WAND_TIP_AT(body, -1, 0x13);
    }
    else if (type == 0x401E)
    {
        WAND_TIP_AT(body, -3, 0x13);
    }
    else if (type == 0x401D)
    {
        WAND_TIP_AT(body, -2, 0x1A);
    }
    else if (type == 0x401C)
    {
        WAND_TIP_AT(body, -4, 0x16);
    }
    else if (type == 0x4019)
    {
        WAND_TIP_AT(body, -3, 0x16);
    }
    else if (type == 0x401B)
    {
        WAND_TIP_AT(body, -5, 0x15);
    }
    sprite_set_action(body, 3, 0, 0);

    body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    body->state = koopaling_fireball_charge;
}

void koopaling_fireball_charge(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        play_sound(0x116, -1);
        PLAY_LOOP(body, 4);
        if (body->part->hp != 0)
        {
            body->motionStart = UDIV(0x4000, 0x3C);
            body->progress = 0;
            body->flags.bits.absTarget = 0;
        }
        body->work.wand.effectTimer = 0;
        body->state = koopaling_fireball_charging;
    }
}

void koopaling_fireball_charging(struct Actor *body)
{
    path_advance_flagged(body);
    body->work.wand.effectTimer += 1;
    if (body->work.wand.effectTimer > 12)
    {
        body->work.wand.effectTimer = 0;
        effect_spawn_at(0x2622, body->posX / 0x100 + body->targetX, body->posY / 0x100 + body->targetY,
                        body->posZ / 0x100 + body->targetZ, body);
    }
    if (body->flags.motion.done)
    {
        play_sound(SE_ENEMY_SHOOT, -1);
        sprite_set_action(body, 5, 0, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        body->state = koopaling_fireball_shoot;
    }
}

void koopaling_fireball_shoot(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        struct Actor *shot;

        effect_spawn_at(0x263A, body->posX / 0x100 + body->targetX, body->posY / 0x100 + body->targetY,
                        body->posZ / 0x100 + body->targetZ, body);
        shot = actor_spawn_child(body, 0x4040, NULL);
        shot->posX += body->targetX << 8;
        shot->posY += body->targetY << 8;
        shot->posZ += body->targetZ << 8;
        shot->showFlags.bits.shadow = 2;
        shot->state = wand_fireball_start;
        sprite_set_action(body, 6, 0, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        body->state = koopaling_fireball_end;
    }
}

void wand_fireball_start(struct Actor *body)
{
    struct Actor *partner = body->target;

    contact_list_add_enemy(body);
    body->handlers[CONTACT_BODY] = wand_fireball_touch;
    body->handlers[CONTACT_HAMMER] = wand_fireball_hit_by_hammer;
    if (body->part->hp != 0)
    {
        s32 height = body->work.wand.height;

        path_set_end(body, partner->baseX / 0x100, partner->baseY / 0x100, height, -1);
        body->arcHeight = body->work.wand.arcHeight;
        path_set_jump_speed(body, body->work.wand.speed << 8);
    }
    body->state = wand_fireball_fly;
}

void wand_fireball_fly_back(struct Actor *body)
{
    struct Actor *partner = body->target;

    path_step(body);
    if (body->flags.motion.done)
    {
        struct Actor *member = body->part->body.target;

        play_sound(SE_SHOT_BURST, -1);
        bro_attack_hit(member, partner, 0, 0,
                       (member->part->id != -1) ? HIT_LUIGI | HIT_HAMMER | HIT_COUNTER
                                                : HIT_MARIO | HIT_HAMMER | HIT_COUNTER);
        partner->jumpInit = 0x193;
        effect_spawn_at(0x2659, POS_PX(partner), partner);
        sprite_hide(body->sprite);
        body->state = wand_fireball_wait;
    }
}

void wand_fireball_wait(struct Actor *body)
{
    if (body->part->body.sprite->anim == 0)
    {
        actor_release(body);
    }
}

void wand_fireball_fly(struct Actor *body)
{
    path_step(body);
    if (body->flags.motion.done)
    {
        actor_release(body);
    }
}

s32 wand_fireball_hit_by_hammer(struct Actor *body, struct Actor *other, s32 kind)
{
    s32 slot = hammer_contact_check(body, other, kind);

    if (slot == 0)
    {
        effect_spawn_at(0x2661, POS_PX(body), body);
        contact_list_remove(body);
        body->target = &body->part->body;
        body->state = wand_fireball_turn_back;
    }
    return slot;
}

s32 wand_fireball_touch(struct Actor *body, struct Actor *partner, s32 kind)
{
    s32 result = enemy_attack_hit(body, partner, kind);
    effect_spawn_at(0x2651, POS_PX(body), body);
    actor_release(body);
    return result;
}

void koopaling_fireball_end(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        PLAY_LOOP(body, 7);
        body->state = NULL;
    }
}

/* The arguments: height it goes for, speed and height of the arc. */
s32 koopaling_fireball(struct Actor *body)
{
    body->savedState = NULL;
    body->state = koopaling_fireball_raise_wand;
    body->motionSpeed = 0x100;
    return 1;
}

void wand_fireball_turn_back(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (body->part->hp != 0)
    {
        u16 height;

        path_set_end(body, partner->baseX / 0x100, partner->baseY / 0x100, 0x10, -1);
        height = 0x10;
        body->arcHeight = height;
        path_set_jump_speed(body, 0x600);
    }
    body->state = wand_fireball_fly_back;
}
