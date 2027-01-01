/* Attack of Fawful: he hangs a block (a robot's head) over each hero, which keeps them from jumping, and
 * sweeps a laser over the ground after a countdown. */

#include "global.h"
#include "battle/actor.h"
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
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Fawful's sweeping laser; blocks is his, hits and rise belong to a block, angle to the beam */
enum LaserSweepWork
{
    LASER_SWEEP_HITS,
    LASER_SWEEP_BLOCKS = 3 /* that have not come down yet */
};

enum LaserCountdownWork
{
    LASER_COUNTDOWN_EFFECT_TIMER = 3 /* frames until the next particles, once the blocks are there */
};

enum LaserBlockWork
{
    LASER_BLOCK_RISE = 3 /* added to its height every frame */
};

enum SweepLaserWork
{
    SWEEP_LASER_ANGLE = 3 /* 8.8, 256 for a full turn */
};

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
    SPRITE_LASER = 0x4145,     /* one link of it */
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

s16 gLaserBeamSpeeds[] = {
#include "data/battle/enemies/fawful_laser/gLaserBeamSpeeds.inc"
};

s8 gLaserBeamAngles[] = {
#include "data/battle/enemies/fawful_laser/gLaserBeamAngles.inc"
};

s8 gLaserBeamWaits[] = {
#include "data/battle/enemies/fawful_laser/gLaserBeamWaits.inc"
};

static void fawful_laser_add_clock(Actor *obj);
static void fawful_laser_count_down(Actor *obj);
static void fawful_laser_shoot(Actor *obj);
static void laser_block_start(Actor *obj);
static void laser_block_come_down(Actor *obj);
static void laser_block_hover(Actor *obj);
static s32 laser_block_touch(Actor *obj, Actor *hitter, s32 face);

static void sweep_laser_grow(Actor *obj);
static void sweep_laser_stretch(Actor *obj);
static void fawful_laser_watch(Actor *obj);
static void fawful_laser_end(Actor *obj);
static void laser_block_leave(Actor *obj);
static void sweep_laser_wait(Actor *obj);
static void sweep_laser_fade(Actor *obj);

static void fawful_laser_add_blocks(Actor *obj)
{
    obj->part->body.work[LASER_SWEEP_BLOCKS] = 0;

    for (s32 i = SLOT_MARIO; i <= SLOT_LUIGI; i++)
    {
        Actor *hero = &gWorld->slots[i]->body;

        if (hero->side == SIDE_HERO)
        {
            Actor *child = actor_spawn_child(obj, SPRITE_LASER_BLOCK, NULL);

            sprite_set_action(child, LASER_BLOCK_FLIES, SAME_SPRITE, 0);
            child->sprite->endMode = ANIM_LOOP;
            child->noShadow = 1;
            child->drawDepth = hero->drawDepth - 1;

            child->pos.x = hero->baseX;
            child->pos.y = hero->baseY;
            child->pos.z = 160 * ONE_PIXEL;
            child->target = hero;
            child->state = laser_block_start;
            obj->part->body.work[LASER_SWEEP_BLOCKS]++;
        }
    }

    obj->part->enemyState = LASER_IS_ON;
    sprite_set_action(obj, FAWFUL_CALLS_BLOCKS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = fawful_laser_add_clock;
}

/* ==========================================================================
 * Fawful's laser: the clock and the countdown
 * ========================================================================== */

static void fawful_laser_add_clock(Actor *obj)
{
    if (obj->part->body.work[LASER_SWEEP_BLOCKS] == 0)
    {
        Actor *child = actor_spawn_child(obj, SPRITE_NUMBER, NULL);

        child->noShadow = 1;
        child->drawDepth = obj->drawDepth - 1;
        child->pos.x += 32 * ONE_PIXEL;
        child->pos.z += 32 * ONE_PIXEL;
        sprite_set_action(child, 5, SAME_SPRITE, 0); /* the number 5 */
        child->sprite->flipX = 0;

        sprite_set_action(obj, FAWFUL_WAITS, SAME_SPRITE, 0);
        obj->timer = 0;
        obj->work[LASER_COUNTDOWN_EFFECT_TIMER] = 20;
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = fawful_laser_count_down;
    }
}

/* The countdown of the laser: the clock counts down once every 50 frames, then Fawful charges and fires
 * the laser. */
static void fawful_laser_count_down(Actor *obj)
{
    /* a gathering effect every 20 frames */
    if (obj->work[LASER_COUNTDOWN_EFFECT_TIMER] > 0)
    {
        obj->work[LASER_COUNTDOWN_EFFECT_TIMER]--;

        if (obj->work[LASER_COUNTDOWN_EFFECT_TIMER] == 0)
        {
            obj->work[LASER_COUNTDOWN_EFFECT_TIMER] = 20;
            effect_spawn_at(EFFECT_LASER_GATHERS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        }
    }

    /* every 50 frames the clock moves one step */
    if (++obj->timer > 49)
    {
        obj->timer = 0;

        /* the clock has a step left: it counts down */
        if (obj->child->sprite->anim != 0)
        {
            sprite_set_action(obj->child, obj->child->sprite->anim - 1, SAME_SPRITE, 0);
            play_sound(SE_COUNT_DOWN, -1);
        }
        else
        {
            /* the count is over: the clock goes and Fawful charges the laser */
            sprite_hide(obj->child->sprite);
            effect_spawn_at(EFFECT_LASER_DARKENS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
            sprite_set_action(obj, FAWFUL_CHARGES_LASER, SAME_SPRITE, 0);
            obj->sprite->endMode = ANIM_LOOP;
            obj->state = fawful_laser_shoot;
        }
    }
}

/* The beam is an actor for its bright end, and that one's child is the chain of 13 points it is drawn
 * with. */
static void fawful_laser_shoot(Actor *obj)
{
    /* the beam starts when Fawful's shot animation is over */
    if (obj->sprite->animDone)
    {
        /* the shot effect is shown at Fawful's place */
        effect_spawn_at(EFFECT_LASER_SHOT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        Actor *child = obj->child;
        child->pos.x = obj->pos.x;
        child->pos.y = obj->pos.y;
        child->pos.z = obj->pos.z;
        sprite_set_action(child, LASER_GROWS, SPRITE_LASER_END, 0);
        child->sprite->endMode = ANIM_HOLD_LAST;

        child->state = sweep_laser_grow;
        play_sound(SE_FAWFUL_LASER, -1);
        child = actor_spawn_child(child, SPRITE_LASER, NULL);
        child->noShadow = 1;
        sprite_set_action(child, LASER_GROWS, SAME_SPRITE, 0);
        child->sprite->endMode = ANIM_HOLD_LAST;

        SpriteNode *prev = &child->pos;
        child->node = draw_node_take();
        child->node->sprite = child->sprite;
        child->node->chain = &child->pos;

        for (s32 i = 0; i < 12; i++)
        {
            prev->next = sprite_node_alloc(child->pos.x, child->pos.y, child->pos.z);
            prev = prev->next;
        }

        /* the chain ends here; Fawful loops his shooting pose, then watches the beam */
        prev->next = NULL;
        sprite_set_action(obj, FAWFUL_SHOOTS_LASER, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = fawful_laser_watch;
    }
}

/* ==========================================================================
 * Blocks that fall, hover and leave
 * ========================================================================== */

static void laser_block_start(Actor *obj)
{
    path_set_end(obj, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                 (obj->target->part->id == PART_ID_MARIO) ? 34 : 38, 0x100);
    path_set_speed(obj, 0x300);
    play_sound(SE_COMES_DOWN, -1);

    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = laser_block_touch;
    obj->hitOnce = 0;
    obj->skipHurt = 0;
    obj->dx = obj->work[LASER_SWEEP_HITS];
    sprite_set_action(obj, LASER_BLOCK_HOVERS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    obj->state = laser_block_come_down;
}

static void laser_block_come_down(Actor *obj)
{
    u8 moving = path_step(obj);

    if (obj->work[LASER_BLOCK_RISE] != 0)
    {
        obj->dh -= 160;
        obj->work[LASER_BLOCK_RISE] += obj->dh;

        if (obj->work[LASER_BLOCK_RISE] <= 0)
        {
            obj->work[LASER_BLOCK_RISE] = 0;
            obj->dh = 0;
            sprite_set_action(obj, LASER_BLOCK_HOVERS, SAME_SPRITE, 0);
        }

        obj->pos.z += obj->work[LASER_BLOCK_RISE];
    }

    if (moving == 0)
    {
        obj->part->body.work[LASER_SWEEP_BLOCKS]--;
        obj->state = laser_block_hover;
    }
}

/* A laser block hovers in the air above the hero until the laser is over; then it leaves. */
static void laser_block_hover(Actor *obj)
{
    if (obj->baseZ > (obj->targetZ >> 16) * ONE_PIXEL || obj->dh > 0)
    {
        if (obj->work[LASER_BLOCK_RISE] != 0)
        {
            obj->pos.z += obj->work[LASER_BLOCK_RISE];
            obj->work[LASER_BLOCK_RISE] = 0;
        }

        /* the block sinks toward its hover height */
        obj->dh -= 160;
        obj->pos.z += obj->dh;

        /* the block has reached its hover height */
        if (obj->pos.z <= (obj->targetZ >> 16) * ONE_PIXEL)
        {
            obj->dh = 0;
            obj->pos.z = (obj->targetZ >> 16) * ONE_PIXEL;
            sprite_set_action(obj, LASER_BLOCK_HOVERS, SAME_SPRITE, 0);
        }
    }

    /* a hero who is landing stands up */
    Actor *hero = obj->target;
    if (hero->side == SIDE_HERO && hero->sprite->anim == HERO_LAND)
    {
        sprite_set_action(hero, HERO_STAND, SAME_SPRITE, 0);
        hero->state = NULL;
    }

    /* the laser is over: the block leaves */
    if (obj->part->enemyState == LASER_IS_OVER)
    {
        contact_list_remove(obj);
        path_set_end(obj, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, 160, 0x100);
        path_set_speed(obj, 0x400);
        sprite_set_action(obj, LASER_BLOCK_FLIES, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;

        play_sound(SE_COMES_DOWN, -1);
        obj->state = laser_block_leave;
    }
}

static s32 laser_block_touch(Actor *obj, Actor *hitter, s32 face)
{
    hitter->dh = 0;
    if (obj->dx > 0)
        obj->dx -= 1;

    if (obj->dx == 0)
    {
        effect_spawn_at(EFFECT_LASER_BLOCK_BREAKS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, NULL);
        play_sound(SE_BUMP, -1);
        actor_release(obj);
        return -2;
    }

    obj->dh = 3 * ONE_PIXEL;
    obj->work[LASER_BLOCK_RISE] = 3 * ONE_PIXEL;
    sprite_set_action(obj, LASER_BLOCK_IS_HIT, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    play_sound(SE_KNOCK, -1);
    return 0;
}

/* ==========================================================================
 * The beam that sweeps across
 * ========================================================================== */

static void sweep_laser_grow(Actor *obj)
{
    obj->dh = 0;
    obj->work[SWEEP_LASER_ANGLE] = gLaserBeamAngles[0] * 0x100;
    sweep_laser_stretch(obj);

    if (obj->child->sprite->animDone)
    {
        sprite_set_action(obj, LASER_SHINES, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        Actor *child = obj->child;
        sprite_set_action(child, LASER_SHINES, SAME_SPRITE, 0);
        child->sprite->endMode = ANIM_LOOP;

        obj->state = sweep_laser_wait;
        obj->timer = gLaserBeamWaits[obj->dh];
        sweep_laser_wait(obj);
    }
}

/* Turns from one of gLaserBeamAngles to the next, five times (dh counts them). It hurts a hero less than 13
 * pixels up who is close to the line. */
static void sweep_laser_sweep(Actor *obj)
{
    s32 step = gLaserBeamSpeeds[obj->dh];
    s32 goal = gLaserBeamAngles[obj->dh + 1] * 0x100;
    s32 angle = obj->work[SWEEP_LASER_ANGLE] + step;
    s32 distance; /* of the hero from the line, in 1/8 pixels */

    /* the beam reaches the next angle; the goal is then reached */
    if ((goal - angle) * step <= 0)
    {
        angle = goal;
        goal = ANGLE_REACHED;
    }

    /* the beam is turned to this angle */
    obj->work[SWEEP_LASER_ANGLE] = angle;
    sweep_laser_stretch(obj);

    /* each hero in the battle is checked against the beam */
    for (s32 i = SLOT_MARIO; i <= SLOT_LUIGI; i++)
    {
        Actor *hero = &gWorld->slots[i]->body;

        if (hero->side == SIDE_HERO)
        {
            /* only a hero who is not held and at most 12 pixels up is hurt */
            if (hero->hold == 0 && hero->baseZ <= 12 * ONE_PIXEL)
            {
                s32 fromX = obj->baseX;
                s32 fromY = obj->baseY;
                s32 fromZ = obj->baseZ;

                gWorld->battleMap->world_to_screen(&fromX, &fromY, &fromZ, 0);
                s32 toX = hero->baseX;
                s32 toY = hero->baseY - 20 * ONE_PIXEL;
                s32 toZ = 0;
                gWorld->battleMap->world_to_screen(&toX, &toY, &toZ, 0);

                /* the distance of the hero from the beam's line */
                distance = ((toX - fromX) * (gSineTable[(angle / 256) & 0xFF] / 64) +
                            (toY - fromY) * (gCosineTable[(angle / 256) & 0xFF] / 64)) /
                           0x2000;
                if (distance * distance < 64 * 64)
                    enemy_attack_hit(obj, hero, FACE_UNKNOWN);
            }
        }
    }

    /* the beam has reached its angle: it waits, then turns on */
    if (goal == ANGLE_REACHED)
    {
        /* one of the five turns is done */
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
            /* the fifth turn is done: the laser is over */
            obj->part->enemyState = LASER_IS_OVER;
            sprite_set_action(obj, LASER_FADES, SAME_SPRITE, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;

            Actor *child = obj->child;
            sprite_set_action(child, LASER_FADES, SAME_SPRITE, 0);
            child->sprite->endMode = ANIM_HOLD_LAST;
            obj->state = sweep_laser_fade;
        }
    }
}

static void sweep_laser_stretch(Actor *obj)
{
    s32 angle = obj->work[SWEEP_LASER_ANGLE];
    Actor *child = obj->child;
    SpriteNode *node;
    s32 step;

    child->sprite->rotation = angle;
    s32 baseX = obj->baseX;
    s32 baseY = obj->baseY;
    s32 baseZ = obj->baseZ;

    s32 dx = -(gCosineTable[(angle / 256) & 0xFF] / 64) * 320;
    s32 dy = gSineTable[(angle / 256) & 0xFF] / 64 * 320;
    s32 dz = 0;

    for (node = &child->pos, step = 1; node != NULL; node = node->next, step += 2)
    {
        node->x = baseX + DIV(dx * step, 24);
        node->y = baseY + DIV(dy * step, 24);
        node->z = baseZ + DIV(dz * step, 24);
    }
}

/* ==========================================================================
 * Laser blocks and the watch over the laser
 * ========================================================================== */

/* The argument: how often a block has to be hit until it is gone. */
bool fawful_laser(Actor *obj)
{
    obj->state = fawful_laser_add_blocks;
    return true;
}

static void fawful_laser_watch(Actor *obj)
{
    if (obj->part->enemyState == LASER_IS_OVER)
    {
        sprite_set_action(obj, FAWFUL_ENDS_LASER, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->state = fawful_laser_end;
    }
}

static void fawful_laser_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FAWFUL_STANDS, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}

static void laser_block_leave(Actor *obj)
{
    if (path_step(obj) == 0)
        actor_release(obj);
}

static void sweep_laser_wait(Actor *obj)
{
    if (obj->timer > 0)
        obj->timer -= 1;
    else
        obj->state = sweep_laser_sweep;
}

static void sweep_laser_fade(Actor *obj)
{
    sweep_laser_stretch(obj);

    if (obj->child->sprite->animDone)
    {
        sound_stop_song(SE_FAWFUL_LASER);
        actor_release(obj->child);
        actor_release(obj);
    }
}
