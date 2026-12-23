/* Attack of Fawful: he hangs a block over each hero, which keeps them from jumping, and sweeps a laser over
 * the ground after a countdown. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/fawful_laser.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define SE_FAWFUL_LASER 0xD2
#define SE_LASER_BLOCK 0xA3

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

        if (hero->mode.side == SIDE_HERO)
        {
            struct Actor *child = actor_spawn_child(obj, 0x4147, NULL);

            PLAY_LOOP(child, 2);
            child->flags.noShadow = 1;
            child->drawDepth = hero->drawDepth - 1;
            child->posX = hero->baseX;
            child->posY = hero->baseY;
            child->posZ = PIXELS(160);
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

        child->flags.noShadow = 1;
        child->drawDepth = obj->drawDepth - 1;
        child->posX += PIXELS(32);
        child->posZ += PIXELS(32);
        sprite_set_action(child, 5, 0, 0);
        child->sprite->oam.flipX = 0;
        sprite_set_action(obj, 8, 0, 0);
        obj->timer = 0;
        obj->work.laserSweep.blocks = 0x14;
        obj->sprite->flags.mode = ANIM_LOOP;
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
            play_sound(SE_COUNT_DOWN, -1);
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

/* The beam is an actor for its bright end, and that one's child is the chain of 13 points it is drawn
 * with. */
void fawful_laser_shoot(struct Actor *obj)
{
    struct Actor *child;
    struct SpriteNode *prev;
    struct SpriteNode *node;
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        effect_spawn_at(0x229B, BASE_PX(obj), obj);
        child = obj->child;
        child->posX = obj->posX;
        child->posY = obj->posY;
        child->posZ = obj->posZ;
        sprite_set_action(child, 0, 0x4146, 0);
        child->sprite->flags.mode = ANIM_HOLD_LAST;
        child->state = sweep_laser_grow;
        play_sound(SE_FAWFUL_LASER, -1);
        child = actor_spawn_child(child, 0x4145, NULL);
        child->flags.noShadow = 1;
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
    path_set_end(obj, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                 (obj->target->part->id == PART_ID_MARIO) ? 0x22 : 0x26, 0x100);
    path_set_speed(obj, 0x300);
    play_sound(SE_LASER_BLOCK, -1);
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = laser_block_touch;
    obj->touchFlags.hitOnce = 0;
    obj->touchFlags.skipHurt = 0;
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

    if (obj->baseZ > PIXELS(PATH_TO(obj->targetZ)) || obj->dh > 0)
    {
        if (obj->work.laserBlock.rise != 0)
        {
            obj->posZ += obj->work.laserBlock.rise;
            obj->work.laserBlock.rise = 0;
        }
        obj->dh -= 0xA0;
        obj->posZ += obj->dh;
        if (obj->posZ <= PIXELS(PATH_TO(obj->targetZ)))
        {
            obj->dh = 0;
            obj->posZ = PIXELS(PATH_TO(obj->targetZ));
            sprite_set_action(obj, 0, 0, 0);
        }
    }
    partner = obj->target;
    if (partner->mode.side == SIDE_HERO && partner->sprite->anim == 8)
    {
        sprite_set_action(partner, 0, 0, 0);
        partner->state = NULL;
    }
    if (obj->part->enemyState == 0)
    {
        contact_list_remove(obj);
        path_set_end(obj, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), 0xA0, 0x100);
        path_set_speed(obj, 0x400);
        PLAY_LOOP(obj, 2);
        play_sound(SE_LASER_BLOCK, -1);
        obj->state = laser_block_leave;
    }
}

s32 laser_block_touch(struct Actor *obj, struct Actor *hitter, s32 kind)
{
    hitter->dh = 0;
    if (obj->u.dx > 0)
        obj->u.dx -= 1;
    if (obj->u.dx == 0)
    {
        effect_spawn_at(0x22AB, BASE_PX(obj), NULL);
        play_sound(SE_BUMP, -1);
        actor_release(obj);
        return -2;
    }
    obj->dh = PIXELS(3);
    obj->work.laserBlock.rise = 0x300;
    PLAY_LOOP(obj, 1);
    play_sound(SE_KNOCK, -1);
    return 0;
}

void sweep_laser_grow(struct Actor *obj)
{
    struct Actor *child;

    obj->dh = 0;
    obj->work.sweepLaser.angle = gLaserBeamAngles << 8;
    sweep_laser_stretch(obj);
    if (obj->child->sprite->flags.animDone)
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

        if (hero->mode.side == SIDE_HERO)
        {
            if (hero->mode.hold == 0 && hero->baseZ <= PIXELS(12))
            {
                s32 fromX = obj->baseX;
                s32 fromY = obj->baseY;
                s32 fromZ = obj->baseZ;

                battle_map_world_to_screen(gWorld->battleMap, &fromX, &fromY, &fromZ, 0);
                toX = hero->baseX;
                toY = hero->baseY - PIXELS(20);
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
    if (obj->child->sprite->flags.animDone)
    {
        sound_stop_song(SE_FAWFUL_LASER);
        actor_release(obj->child);
        actor_release(obj);
    }
}

void sweep_laser_wait(struct Actor *obj)
{
    if (obj->timer > 0)
        obj->timer -= 1;
    else
        obj->state = sweep_laser_sweep;
}

void laser_block_leave(struct Actor *obj)
{
    if (path_step(obj) == 0)
        actor_release(obj);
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
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, -1, 0);
        obj->state = NULL;
    }
}
