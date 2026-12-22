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
        child->node = draw_node_take();
        child->node->sprite = child->sprite;
        child->node->chain = ACTOR_NODE(child);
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
    body->handlers[0] = laser_block_touch;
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
                    partner_link_update(body, hero, 0xFF);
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
    struct Actor *partner = body->target;
    struct ActorPart *data = partner->part;
    struct ActorPart *second;
    struct ActorPart *first;

    if (data->id == PART_ID_MARIO)
    {
        first = data;
        second = data + 1;
    }
    else if (data->id == PART_ID_LUIGI)
    {
        first = data - 1;
        second = data;
    }
    if (first->id != 0)
    {
        if (second->id != 0)
        {
            body->targetX = (first->homeX + second->homeX) / 2 + body->work.toss.distance * 0x100;
            body->targetY = (first->homeY + second->homeY) / 2 + 0x200;
        }
        else
        {
            body->targetX = first->body.baseX + body->work.toss.distance * 0x100;
            body->targetY = first->body.baseY + 0x200;
        }
    }
    else
    {
        body->targetX = second->body.baseX + body->work.toss.distance * 0x100;
        body->targetY = second->body.baseY + 0x200;
    }
    body->targetZ = partner->part->homeZ;
    START_MOVE(body, 0x600);
    sprite_set_action(body, 0xF, 0, 0);
    body->state = dry_bones_toss_head_aim;
}

/* The head slows down evenly and turns round at the hero. */
void dry_bones_toss_head_release(struct Actor *body)
{
    struct Sprite *spr = body->sprite;
    struct Actor *child;
    struct ActorPart *partnerData;
    s32 pose;
    s32 minusOne;
    s32 art;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 distance;

    if (spr->flags.bits.animDone)
    {
        pose = body->target->part->id;
        minusOne = -1;
        art = 0x4063;
        if (pose == minusOne)
        {
            art--;
        }
        child = actor_spawn(body->part, art, body->baseX / 0x100 - 0xA, body->baseY / 0x100,
                            body->baseZ / 0x100 + 0xD, spr->oam.bits.flipX, 1);
        body->child = child;
        obj_child_flags(body, child, 1);
        child->state = thrown_head_fly;
        child->handler68 = actor_end_attack;
        child->handler54 = thrown_head_stop;
        child->attack = body->attack;
        contact_list_add_enemy(child);
        child->handlers[1] = thrown_head_hit_by_jump;
        child->handlers[2] = thrown_head_hit_by_hammer;
        pass_work(child, body);
        child->target = body->target;
        partnerData = child->target->part;
        dx = (partnerData->homeX - child->baseX) / 4;
        dy = (partnerData->homeY - child->baseY) / 4;
        dz = (partnerData->homeZ - child->baseZ + 0x800) / 4;
        distance = SQRT(dx * dx + dy * dy + dz * dz);
        child->u.dx = body->work.toss.speed;
        child->dy = stop_accel(child->u.dx, distance * 4);
        play_sound(0x89, minusOne);
        sprite_set_action(body, 0x12, 0, 0);
        body->attack = NULL;
        body->state = NULL;
        body->handler68 = NULL;
    }
}

void thrown_head_fly(struct Actor *body)
{
    struct ActorPart *data = body->part;
    struct Actor *partner = body->target;
    s16 *speed = &body->u.dx;
    s16 offsetX;
    s16 offsetY;
    s16 offsetZ;
    s32 aimHeight = 0x500;

    *speed += body->dy;
    set_velocity_3d(&offsetX, &offsetY, &offsetZ, partner->part->homeX - data->body.baseX,
                    partner->part->homeY - data->body.baseY,
                    partner->part->homeZ - (data->body.baseZ + aimHeight), *speed);
    body->posX = body->baseX + offsetX;
    body->posY = body->baseY + offsetY;
    body->posZ = body->baseZ + offsetZ;
    if (*speed <= -body->work.toss.speed)
    {
        struct Actor *owner = &data->body;

        owner->state = dry_bones_toss_head_end;
        owner->handler68 = actor_end_attack;
        owner->attack = body->attack;
        sprite_set_action(owner, 0x13, 0, 0);
        body->attack = NULL;
        actor_release(body);
    }
}

s32 thrown_head_hit_by_jump(struct Actor *target, struct Actor *attacker, s32 kind)
{
    s32 contact = jump_contact_check(target, attacker, kind);

    if (contact == 0)
    {
        s32 damage = counter_damage(attacker, target, attacker->part->damageScale);

        apply_partner_effect(attacker, target, damage, 0, attacker->posX / 0x100, attacker->posZ / 0x100, 0);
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

        apply_partner_effect(other, body, damage, 0, other->posX / 0x100, other->posZ / 0x100, 0);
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
        struct Actor *linked = &body->part->body;

        linked->handler68 = actor_end_attack;
        linked->attack = body->attack;
        body->attack = NULL;
        if (linked->part->hp != 0)
        {
            linked->state = dry_bones_toss_head_end;
            sprite_set_action(linked, 0x13, 0, 0);
        }
        else
        {
            enemy_defeat(linked);
        }
        actor_release(body);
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

/* The target is used for the tip of the wand here, in pixels from the actor. */
void koopaling_fireball_raise_wand(struct Actor *body)
{
    u32 type = SPRITE_ID(body->sprite);

    if (type == 0x4018)
    {
        body->targetX = -1;
        body->targetY = 1;
        body->targetZ = 0x18;
    }
    else if (type == 0x401A)
    {
        body->targetX = -1;
        body->targetY = 1;
        body->targetZ = 0x13;
    }
    else if (type == 0x401E)
    {
        body->targetX = -3;
        body->targetY = 1;
        body->targetZ = 0x13;
    }
    else if (type == 0x401D)
    {
        body->targetX = -2;
        body->targetY = 1;
        body->targetZ = 0x1A;
    }
    else if (type == 0x401C)
    {
        body->targetX = -4;
        body->targetY = 1;
        body->targetZ = 0x16;
    }
    else if (type == 0x4019)
    {
        body->targetX = -3;
        body->targetY = 1;
        body->targetZ = 0x16;
    }
    else if (type == 0x401B)
    {
        body->targetX = -5;
        body->targetY = 1;
        body->targetZ = 0x15;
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
        play_sound(0x85, -1);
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
    body->handlers[0] = wand_fireball_touch;
    body->handlers[2] = wand_fireball_hit_by_hammer;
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

        play_sound(0xAD, -1);
        resolve_contact_action(member, partner, 0, 0,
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
    s32 result = partner_link_update(body, partner, kind);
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
        u16 offset;

        path_set_end(body, partner->baseX / 0x100, partner->baseY / 0x100, 0x10, -1);
        offset = 0x10;
        body->arcHeight = offset;
        path_set_jump_speed(body, 0x600);
    }
    body->state = wand_fireball_fly_back;
}
