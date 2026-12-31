/* Attacks of Clumph: he hits the ground, which sends out a half ring of dust. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/clumph.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Of the body and the club: an action that one of them gets is played by both. */
enum ClumphAction
{
    CLUMPH_STANDS = 0,
    CLUMPH_RAISES_CLUB = 4,
    CLUMPH_STRIKES = 6,
    CLUMPH_STANDS_UP = 7
};

/* The sprites that flash while he holds the club up have only this one. */
#define CLUMPH_FLASHES 0

enum ClumphSprite
{
    SPRITE_CLUMPH = 0x4108,
    SPRITE_CLUMPH_CLUB = 0x4109,
    SPRITE_CLUMPH_FLASHING = 0x410A,
    SPRITE_CLUMPH_CLUB_FLASHING = 0x410B,
    SPRITE_CLUMPH_YELLOW_SPIKES = 0x410C
};

enum ClumphEffect
{
    EFFECT_CLUMPH_RAISES_CLUB = 0x1E3D, /* the picture gets dark */
    EFFECT_CLUMPH_STRIKES = 0x1E47      /* the map shakes */
};

static void quake_dust_spread(struct Actor *obj);
static void slow_quake_dust_spread(struct Actor *obj);
static void clumph_add_club(struct Actor *obj);
static void clumph_quake_start(struct Actor *obj);
static void clumph_quake_raise(struct Actor *obj);
static void clumph_quake_wait(struct Actor *obj);
static void clumph_quake_end(struct Actor *obj);
static void clumph_slow_quake_start(struct Actor *obj);
static void clumph_slow_quake_raise(struct Actor *obj);
static void clumph_slow_quake_wait(struct Actor *obj);
static void clumph_slow_quake_end(struct Actor *obj);

/* New spikes start as a circle of radius 0 around the place where they come up */
static void clumph_spikes_init(struct Actor *spikes, struct Actor *obj)
{
    spikes->child = obj->child;
    obj->child = spikes;
    spikes->noShadow = 1;
    spikes->work[CIRCLE_RADIUS] = 0;

    spikes->node = draw_node_take();
    spikes->node->sprite = spikes->sprite;
    spikes->node->chain = (struct SpriteNode *)&spikes->nodes;

    spikes->attack = obj->attack;
    spikes->target = obj->target;

    spikes->targetX = spikes->posX;
    spikes->targetY = spikes->posY;
}

static void clumph_quake_hit(struct Actor *obj)
{
    s32 i;
    struct Actor *child;

    if (obj->sprite->animDone)
    {
        play_sound(SE_THUD, -1);
        play_sound(SE_QUAKE, -1);
        sprite_set_action(obj, CLUMPH_STANDS_UP, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_CLUMPH_STRIKES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        child = actor_spawn(obj->part, SPRITE_CLUMPH_YELLOW_SPIKES, obj->baseX / ONE_PIXEL - 21,
                            obj->baseY / ONE_PIXEL + 1, obj->baseZ / ONE_PIXEL, 1, 1);
        clumph_spikes_init(child, obj);
        child->dx = 20;

        for (i = 0; i < 5; i++)
        {
            struct SpriteNode *node = sprite_node_alloc(child->baseX, child->baseY, child->baseZ);
            struct SpriteNode *head = child->nodes;
            node->next = head;
            child->nodes = node;
        }

        child->state = quake_dust_spread;
        obj->state = clumph_quake_end;
    }
}

/* Six clouds on a half ring that grows faster and faster. It hurts a hero whose distance is within 8 pixels
 * of the radius unless they are 8 pixels up. */
static void quake_dust_spread(struct Actor *obj)
{
    /* Moves the clouds of a quake, which form a half ring of the given number, and ends it when none is on the screen. */
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *hero;
    struct ActorPart *other;
    s32 visible;
    s32 i;
    s32 radius;
    s32 dx;
    s32 dy;
    s32 dist;

    obj->dx += 35;
    obj->work[CIRCLE_RADIUS] += obj->dx;
    radius = obj->work[CIRCLE_RADIUS] / ONE_PIXEL;

    node = (struct SpriteNode *)&obj->nodes;
    prev = node;
    visible = 0;
    for (i = 0; node != NULL; i++, prev = node, node = node->next)
    {
        s32 angle = DIV(i * 96, 6) + 80;
        s32 x = obj->targetX + gCosineTable[angle & 0xFF] / 64 * radius;
        s32 y = obj->targetY + (gSineTable[angle & 0xFF] / 64 * radius) / 2;

        if (gWorld->battleMap->camera_x() * ONE_PIXEL - 16 * ONE_PIXEL < x &&
            gWorld->battleMap->camera_x() * ONE_PIXEL + 256 * ONE_PIXEL > x &&
            gWorld->battleMap->camera_y() * ONE_PIXEL < y &&
            gWorld->battleMap->camera_y() * ONE_PIXEL + 192 * ONE_PIXEL > y)
        {
            visible |= 1;
        }

        node->x = x;
        node->y = y;
        if (y > 150 * ONE_PIXEL)
            node->hidden = 1;

        if (node->y <= 64 * ONE_PIXEL)
        {
            prev->next = NULL;
            while (node != NULL)
                node = sprite_node_release(node);
            break;
        }
    }

    hero = obj->target;

    /* Hurts a hero the ring just passes: within 8 pixels of its radius and less than 8 pixels up. */
    dx = (hero->baseX - obj->targetX) / ONE_PIXEL;
    dy = (hero->baseY - obj->targetY) / ONE_PIXEL;
    dist = gSqrt(dx * dx + dy * (dy * 4));
    if (dist - 8 < radius && radius < dist + 8 && hero->baseZ < 8 * ONE_PIXEL &&
        (hero->side == SIDE_HERO && !hero->hurt))
    {
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);
    }

    other = other_active_hero(hero->part);
    if (other != NULL)
    {
        hero = &other->body;

        /* Hurts a hero the ring just passes: within 8 pixels of its radius and less than 8 pixels up. */
        dx = (hero->baseX - obj->targetX) / ONE_PIXEL;
        dy = (hero->baseY - obj->targetY) / ONE_PIXEL;
        dist = gSqrt(dx * dx + dy * (dy * 4));
        if (dist - 8 < radius && radius < dist + 8 && hero->baseZ < 8 * ONE_PIXEL &&
            (hero->side == SIDE_HERO && !hero->hurt))
        {
            enemy_attack_hit(obj, hero, FACE_UNKNOWN);
        }
    }

    if (visible == 0)
        actor_release(obj);
}

static void clumph_slow_quake_hit(struct Actor *obj)
{
    s32 i;
    struct Actor *child;

    if (obj->sprite->animDone)
    {
        play_sound(SE_THUD, -1);
        play_sound(SE_QUAKE, -1);
        sprite_set_action(obj, CLUMPH_STANDS_UP, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_CLUMPH_STRIKES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        child = actor_spawn(obj->part, SPRITE_PINK_SPIKES, obj->baseX / ONE_PIXEL - 21,
                            obj->baseY / ONE_PIXEL + 1, obj->baseZ / ONE_PIXEL, 1, 1);
        clumph_spikes_init(child, obj);
        child->dx = 2;

        for (i = 0; i < 3; i++)
        {
            struct SpriteNode *node;
            node = sprite_node_alloc(child->baseX, child->baseY, child->baseZ);
            node->next = child->nodes;
            child->nodes = node;
        }

        child->state = slow_quake_dust_spread;
        obj->state = clumph_slow_quake_end;
    }
}

/* The same with four clouds. */
static void slow_quake_dust_spread(struct Actor *obj)
{
    /* Moves the clouds of a quake, which form a half ring of the given number, and ends it when none is on the screen. */
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *hero;
    struct ActorPart *other;
    s32 visible;
    s32 i;
    s32 radius;
    s32 dx;
    s32 dy;
    s32 dist;

    obj->dx += 5;
    obj->work[CIRCLE_RADIUS] += obj->dx;
    radius = obj->work[CIRCLE_RADIUS] / ONE_PIXEL;

    node = (struct SpriteNode *)&obj->nodes;
    prev = node;
    visible = 0;
    for (i = 0; node != NULL; i++, prev = node, node = node->next)
    {
        s32 angle = DIV(i * 96, 4) + 80;
        s32 x = obj->targetX + gCosineTable[angle & 0xFF] / 64 * radius;
        s32 y = obj->targetY + (gSineTable[angle & 0xFF] / 64 * radius) / 2;

        if (gWorld->battleMap->camera_x() * ONE_PIXEL - 16 * ONE_PIXEL < x &&
            gWorld->battleMap->camera_x() * ONE_PIXEL + 256 * ONE_PIXEL > x &&
            gWorld->battleMap->camera_y() * ONE_PIXEL < y &&
            gWorld->battleMap->camera_y() * ONE_PIXEL + 192 * ONE_PIXEL > y)
        {
            visible |= 1;
        }

        node->x = x;
        node->y = y;
        if (y > 150 * ONE_PIXEL)
            node->hidden = 1;

        if (node->y <= 64 * ONE_PIXEL)
        {
            prev->next = NULL;
            while (node != NULL)
                node = sprite_node_release(node);
            break;
        }
    }

    hero = obj->target;

    /* Hurts a hero the ring just passes: within 8 pixels of its radius and less than 8 pixels up. */
    dx = (hero->baseX - obj->targetX) / ONE_PIXEL;
    dy = (hero->baseY - obj->targetY) / ONE_PIXEL;
    dist = gSqrt(dx * dx + dy * (dy * 4));
    if (dist - 8 < radius && radius < dist + 8 && hero->baseZ < 8 * ONE_PIXEL &&
        (hero->side == SIDE_HERO && !hero->hurt))
    {
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);
    }

    other = other_active_hero(hero->part);
    if (other != NULL)
    {
        hero = &other->body;

        /* Hurts a hero the ring just passes: within 8 pixels of its radius and less than 8 pixels up. */
        dx = (hero->baseX - obj->targetX) / ONE_PIXEL;
        dy = (hero->baseY - obj->targetY) / ONE_PIXEL;
        dist = gSqrt(dx * dx + dy * (dy * 4));
        if (dist - 8 < radius && radius < dist + 8 && hero->baseZ < 8 * ONE_PIXEL &&
            (hero->side == SIDE_HERO && !hero->hurt))
        {
            enemy_attack_hit(obj, hero, FACE_UNKNOWN);
        }
    }

    if (visible == 0)
        actor_release(obj);
}

void clumph_init(struct Actor *obj)
{
    obj->onHit = clumph_add_club;
}

static void clumph_add_club(struct Actor *obj)
{
    struct Actor *child = actor_spawn_child(obj, SPRITE_CLUMPH_CLUB, NULL);

    child->noShadow = 1;
    child->attached = 1;
    child->drawDepth = -1;
    sprite_set_action(obj, CLUMPH_STANDS, SAME_SPRITE, 0);

    obj->state = NULL;
}

s32 clumph_quake(struct Actor *obj)
{
    obj->state = clumph_quake_start;
    return 1;
}

static void clumph_quake_start(struct Actor *obj)
{
    play_sound(SE_SWING, -1);
    sprite_set_action(obj, CLUMPH_RAISES_CLUB, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_CLUMPH_RAISES_CLUB, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = clumph_quake_raise;
}

static void clumph_quake_raise(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CLUMPH_FLASHES, SPRITE_CLUMPH_FLASHING, 0);
        sprite_set_action(obj->child, CLUMPH_FLASHES, SPRITE_CLUMPH_CLUB_FLASHING, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->child->sprite->endMode = ANIM_LOOP;
        obj->timer = 0;

        obj->state = clumph_quake_wait;
    }
}

static void clumph_quake_wait(struct Actor *obj)
{
    if (obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        sprite_set_action(obj, CLUMPH_STANDS, SPRITE_CLUMPH, 0);
        sprite_set_action(obj->child, CLUMPH_STRIKES, SPRITE_CLUMPH_CLUB, 0);
        obj->state = clumph_quake_hit;
    }
}

static void clumph_quake_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

s32 clumph_slow_quake(struct Actor *obj)
{
    obj->state = clumph_slow_quake_start;
    return 1;
}

static void clumph_slow_quake_start(struct Actor *obj)
{
    play_sound(SE_SWING, -1);
    sprite_set_action(obj, CLUMPH_RAISES_CLUB, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_CLUMPH_RAISES_CLUB, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = clumph_slow_quake_raise;
}

static void clumph_slow_quake_raise(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CLUMPH_FLASHES, SPRITE_CLUMPH_FLASHING, 0);
        sprite_set_action(obj->child, CLUMPH_FLASHES, SPRITE_CLUMPH_CLUB_FLASHING, 0);
        obj->sprite->endMode = ANIM_LOOP;
        obj->child->sprite->endMode = ANIM_LOOP;
        obj->timer = 50;

        obj->state = clumph_slow_quake_wait;
    }
}

static void clumph_slow_quake_wait(struct Actor *obj)
{
    if (obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        sprite_set_action(obj, CLUMPH_STANDS, SPRITE_CLUMPH, 0);
        sprite_set_action(obj->child, CLUMPH_STRIKES, SPRITE_CLUMPH_CLUB, 0);
        obj->state = clumph_slow_quake_hit;
    }
}

static void clumph_slow_quake_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}
