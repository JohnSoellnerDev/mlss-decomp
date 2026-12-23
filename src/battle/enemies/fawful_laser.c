/* Attack of Fawful: he hangs a block (a robot's head) over each hero, which keeps them from jumping, and sweeps
 * a laser over the ground after a countdown. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/fawful.h"
#include "battle/enemies/fawful_laser.h"
#include "battle/enemies/shot.h"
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

enum LaserAction
{
    LASER_GROWS = 0,
    LASER_SHINES = 1,
    LASER_FADES = 2
};

/* A robot's head with jets */
enum LaserBlockAction
{
    LASER_BLOCK_HOVERS = 0,
    LASER_BLOCK_IS_HIT = 1, /* its jets are out */
    LASER_BLOCK_FLIES = 2
};

enum FawfulLaserSprite
{
    SPRITE_LASER = 0x4145, /* one link of it */
    SPRITE_LASER_END = 0x4146, /* the bright one at Fawful */
    SPRITE_LASER_BLOCK = 0x4147
};

enum FawfulLaserEffect
{
    EFFECT_LASER_GATHERS = 0x227F, /* particles, while the numbers count down */
    EFFECT_LASER_DARKENS = 0x2291, /* the screen gets dark */
    EFFECT_LASER_SHOT = 0x229B,
    EFFECT_LASER_BLOCK_BREAKS = 0x22AB
};

#define SE_FAWFUL_LASER 0xD2

/* ActorPart.enemyState: the blocks fly off once the laser is over. */
enum FawfulLaserState
{
    LASER_IS_OVER = 0,
    LASER_IS_ON = 1
};

#define ANGLE_REACHED FULL_SPIN /* in place of the goal; no goal is that big */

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
            struct Actor *child = actor_spawn_child(obj, SPRITE_LASER_BLOCK, NULL);

            PLAY_LOOP(child, LASER_BLOCK_FLIES);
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
    obj->part->enemyState = LASER_IS_ON;
    PLAY_ONCE(obj, FAWFUL_CALLS_BLOCKS);
    obj->state = fawful_laser_add_clock;
}

void fawful_laser_add_clock(struct Actor *obj)
{
    if (obj->part->body.work.laserSweep.blocks == 0)
    {
        struct Actor *child = actor_spawn_child(obj, SPRITE_NUMBER, NULL);

        child->flags.noShadow = 1;
        child->drawDepth = obj->drawDepth - 1;
        child->posX += PIXELS(32);
        child->posZ += PIXELS(32);
        sprite_set_action(child, 5, 0, 0); /* the number 5 */
        child->sprite->oam.flipX = 0;
        sprite_set_action(obj, FAWFUL_WAITS, 0, 0);
        obj->timer = 0;
        obj->work.laserCountdown.effectTimer = 20;
        obj->sprite->flags.mode = ANIM_LOOP;
        obj->state = fawful_laser_count_down;
    }
}

void fawful_laser_count_down(struct Actor *obj)
{
    if (obj->work.laserCountdown.effectTimer > 0)
    {
        obj->work.laserCountdown.effectTimer--;
        if (obj->work.laserCountdown.effectTimer == 0)
        {
            obj->work.laserCountdown.effectTimer = 20;
            effect_spawn_at(EFFECT_LASER_GATHERS, BASE_PX(obj), obj);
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
            effect_spawn_at(EFFECT_LASER_DARKENS, BASE_PX(obj), obj);
            PLAY_LOOP(obj, FAWFUL_CHARGES_LASER);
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
        effect_spawn_at(EFFECT_LASER_SHOT, BASE_PX(obj), obj);
        child = obj->child;
        child->posX = obj->posX;
        child->posY = obj->posY;
        child->posZ = obj->posZ;
        sprite_set_action(child, LASER_GROWS, SPRITE_LASER_END, 0);
        child->sprite->flags.mode = ANIM_HOLD_LAST;
        child->state = sweep_laser_grow;
        play_sound(SE_FAWFUL_LASER, -1);
        child = actor_spawn_child(child, SPRITE_LASER, NULL);
        child->flags.noShadow = 1;
        PLAY_ONCE(child, LASER_GROWS);
        prev = ACTOR_NODE(child);
        DRAW_AT_NODES(child);
        for (i = 0; i < 12; i++)
        {
            prev->next = sprite_node_alloc(child->posX, child->posY, child->posZ);
            prev = prev->next;
        }
        prev->next = NULL;
        PLAY_LOOP(obj, FAWFUL_SHOOTS_LASER);
        obj->state = fawful_laser_watch;
    }
}

void laser_block_start(struct Actor *obj)
{
    path_set_end(obj, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                 (obj->target->part->id == PART_ID_MARIO) ? 34 : 38, 0x100);
    path_set_speed(obj, 0x300);
    play_sound(SE_COMES_DOWN, -1);
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = laser_block_touch;
    obj->touchFlags.hitOnce = 0;
    obj->touchFlags.skipHurt = 0;
    obj->u.dx = obj->work.laserSweep.hits;
    PLAY_LOOP(obj, LASER_BLOCK_HOVERS);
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
            sprite_set_action(obj, LASER_BLOCK_HOVERS, 0, 0);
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
    struct Actor *hero;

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
            sprite_set_action(obj, LASER_BLOCK_HOVERS, 0, 0);
        }
    }
    hero = obj->target;
    if (hero->mode.side == SIDE_HERO && hero->sprite->anim == HERO_LAND)
    {
        sprite_set_action(hero, HERO_STAND, 0, 0);
        hero->state = NULL;
    }
    if (obj->part->enemyState == LASER_IS_OVER)
    {
        contact_list_remove(obj);
        path_set_end(obj, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), 160, 0x100);
        path_set_speed(obj, 0x400);
        PLAY_LOOP(obj, LASER_BLOCK_FLIES);
        play_sound(SE_COMES_DOWN, -1);
        obj->state = laser_block_leave;
    }
}

s32 laser_block_touch(struct Actor *obj, struct Actor *hitter, s32 face)
{
    hitter->dh = 0;
    if (obj->u.dx > 0)
        obj->u.dx -= 1;
    if (obj->u.dx == 0)
    {
        effect_spawn_at(EFFECT_LASER_BLOCK_BREAKS, BASE_PX(obj), NULL);
        play_sound(SE_BUMP, -1);
        actor_release(obj);
        return -2;
    }
    obj->dh = PIXELS(3);
    obj->work.laserBlock.rise = PIXELS(3);
    PLAY_LOOP(obj, LASER_BLOCK_IS_HIT);
    play_sound(SE_KNOCK, -1);
    return 0;
}

void sweep_laser_grow(struct Actor *obj)
{
    struct Actor *child;

    obj->dh = 0;
    obj->work.sweepLaser.angle = ANGLE_TO_SPIN(gLaserBeamAngles);
    sweep_laser_stretch(obj);
    if (obj->child->sprite->flags.animDone)
    {
        PLAY_LOOP(obj, LASER_SHINES);
        child = obj->child;
        PLAY_LOOP(child, LASER_SHINES);
        obj->state = sweep_laser_wait;
        obj->timer = gLaserBeamWaits[obj->dh];
        sweep_laser_wait(obj);
    }
}

/* Turns from one of gLaserBeamAngles to the next, five times (dh counts them). It hurts a hero less than 13
 * pixels up who is close to the line. */
void sweep_laser_sweep(struct Actor *obj)
{
    s32 step = gLaserBeamSpeeds[obj->dh];
    s8 *angles = &gLaserBeamAngles;
    s32 next = obj->dh + 1;
    s32 goal = ANGLE_TO_SPIN(angles[next]);
    s32 angle = obj->work.sweepLaser.angle + step;
    s32 i;
    struct Actor *child;
    s32 toX;
    s32 toY;
    s32 toZ;
    s32 distance; /* of the hero from the line, in 1/8 pixels */

    if ((goal - angle) * step <= 0)
    {
        angle = goal;
        goal = ANGLE_REACHED;
    }
    obj->work.sweepLaser.angle = angle;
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
                distance = ((toX - fromX) * (gSineTable[(angle / 0x100) & 0xFF] / 0x40) +
                            (toY - fromY) * (gCosineTable[(angle / 0x100) & 0xFF] / 0x40)) /
                           0x2000;
                if (distance * distance < 64 * 64)
                    enemy_attack_hit(obj, hero, FACE_UNKNOWN);
            }
        }
    }
    if (goal == ANGLE_REACHED)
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
            obj->part->enemyState = LASER_IS_OVER;
            PLAY_ONCE(obj, LASER_FADES);
            child = obj->child;
            PLAY_ONCE(child, LASER_FADES);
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
        node->x = baseX + DIV(dx * step, 24);
        node->y = baseY + DIV(dy * step, 24);
        node->z = baseZ + DIV(dz * step, 24);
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
    if (obj->part->enemyState == LASER_IS_OVER)
    {
        PLAY_LOOP(obj, FAWFUL_ENDS_LASER);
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
        sprite_set_action(obj, FAWFUL_STANDS, -1, 0);
        obj->state = NULL;
    }
}
