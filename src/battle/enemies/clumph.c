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

/* Pushes a new sprite part, placed at the object's target, onto the front of its part list. */
static inline void body_push_part(struct Actor *obj)
{
    struct SpriteNode *node = sprite_node_alloc(obj->baseX, obj->baseY, obj->baseZ);
    struct SpriteNode *head = obj->nodes;

    node->next = head;
    obj->nodes = node;
}

/* The club hits the ground: a ring of dust (first actor and its nodes) spreads from there. */
#define CLUMPH_HIT_GROUND(obj, spikesSprite, radiusStep, dust, addDust, dustState, endState) \
    {                                                                                        \
        s32 i;                                                                               \
        struct Actor *child;                                                                 \
                                                                                             \
        if (obj->sprite->flags.animDone)                                                     \
        {                                                                                    \
            play_sound(SE_THUD, -1);                                                         \
            play_sound(SE_QUAKE, -1);                                                        \
            PLAY(obj, CLUMPH_STANDS_UP);                                                     \
            effect_spawn_at(EFFECT_CLUMPH_STRIKES, BASE_PX(obj), obj);                       \
            child = actor_spawn(obj->part, spikesSprite, TO_PIXELS(obj->baseX) - 21,         \
                                TO_PIXELS(obj->baseY) + 1, TO_PIXELS(obj->baseZ), 1, 1);     \
            child->child = obj->child;                                                       \
            obj->child = child;                                                              \
            child->flags.noShadow = 1;                                                       \
            child->work.circle.radius = 0;                                                   \
            DRAW_AT_NODES(child);                                                            \
            share_attack(child, obj);                                                        \
            child->targetX = child->posX;                                                    \
            child->targetY = child->posY;                                                    \
            child->u.dx = radiusStep;                                                        \
                                                                                             \
            for (i = 0; i < dust; i++)                                                       \
                addDust(child);                                                              \
                                                                                             \
            child->state = dustState;                                                        \
            obj->state = endState;                                                           \
        }                                                                                    \
    }

void clumph_quake_hit(struct Actor *obj)
{
    CLUMPH_HIT_GROUND(obj, SPRITE_CLUMPH_YELLOW_SPIKES, 20, 5, body_push_part, quake_dust_spread,
                      clumph_quake_end);
}

/* Hurts a hero the ring just passes: within 8 pixels of its radius and less than 8 pixels up. */
#define QUAKE_HURT(obj, hero, radius)                                              \
    dx = TO_PIXELS((hero)->baseX - (obj)->targetX);                                \
    dy = TO_PIXELS((hero)->baseY - (obj)->targetY);                                \
    dist = SQRT(dx * dx + dy * (dy * 4));                                          \
    if (dist - 8 < (radius) && (radius) < dist + 8 && (hero)->baseZ < PIXELS(8) && \
        ((hero)->mode.side == SIDE_HERO && !(hero)->mode.hurt))                    \
    {                                                                              \
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);                                 \
    }

/* Moves the clouds of a quake, which form a half ring of the given number, and ends it when none is on the
 * screen. */
#define QUAKE_SPREAD(obj, accel, count)                                         \
    struct SpriteNode *node;                                                    \
    struct SpriteNode *prev;                                                    \
    struct Actor *hero;                                                         \
    struct ActorPart *other;                                                    \
    s32 visible;                                                                \
    s32 i;                                                                      \
    s32 radius;                                                                 \
    s32 dx;                                                                     \
    s32 dy;                                                                     \
    s32 dist;                                                                   \
                                                                                \
    (obj)->u.dx += (accel);                                                     \
    (obj)->work.circle.radius += (obj)->u.dx;                                   \
    radius = TO_PIXELS((obj)->work.circle.radius);                              \
                                                                                \
    node = ACTOR_NODE(obj);                                                     \
    prev = node;                                                                \
    visible = 0;                                                                \
    for (i = 0; node != NULL; i++, prev = node, node = node->next)              \
    {                                                                           \
        s32 angle = DIV(i * 96, count) + 80;                                    \
        s32 x = (obj)->targetX + COSINE(angle) * radius;                        \
        s32 y = (obj)->targetY + (SINE(angle) * radius) / 2;                    \
                                                                                \
        if (PIXELS(battle_map_camera_x(gWorld->battleMap)) - PIXELS(16) < x &&  \
            PIXELS(battle_map_camera_x(gWorld->battleMap)) + PIXELS(256) > x && \
            PIXELS(battle_map_camera_y(gWorld->battleMap)) < y &&               \
            PIXELS(battle_map_camera_y(gWorld->battleMap)) + PIXELS(192) > y)   \
        {                                                                       \
            visible |= 1;                                                       \
        }                                                                       \
                                                                                \
        node->x = x;                                                            \
        node->y = y;                                                            \
        if (y > PIXELS(150))                                                    \
            node->flags.hidden = 1;                                             \
                                                                                \
        if (node->y <= PIXELS(64))                                              \
        {                                                                       \
            prev->next = NULL;                                                  \
            while (node != NULL)                                                \
                node = sprite_node_release(node);                               \
            break;                                                              \
        }                                                                       \
    }                                                                           \
                                                                                \
    hero = (obj)->target;                                                       \
    QUAKE_HURT(obj, hero, radius);                                              \
                                                                                \
    other = other_active_hero(hero->part);                                      \
    if (other != NULL)                                                          \
    {                                                                           \
        hero = &other->body;                                                    \
        QUAKE_HURT(obj, hero, radius);                                          \
    }                                                                           \
                                                                                \
    if (visible == 0)                                                           \
        actor_release(obj);

/* Six clouds on a half ring that grows faster and faster. It hurts a hero whose distance is within 8 pixels
 * of the radius unless they are 8 pixels up. */
void quake_dust_spread(struct Actor *obj)
{
    QUAKE_SPREAD(obj, 35, 6);
}

static inline void push_node_part(struct Actor *child)
{
    struct SpriteNode *node;

    node = sprite_node_alloc(child->baseX, child->baseY, child->baseZ);
    node->next = child->nodes;
    child->nodes = node;
}

void clumph_slow_quake_hit(struct Actor *obj)
{
    CLUMPH_HIT_GROUND(obj, SPRITE_PINK_SPIKES, 2, 3, push_node_part, slow_quake_dust_spread,
                      clumph_slow_quake_end);
}

/* The same with four clouds. */
void slow_quake_dust_spread(struct Actor *obj)
{
    QUAKE_SPREAD(obj, 5, 4);
}

void clumph_slow_quake_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

s32 clumph_slow_quake(struct Actor *obj)
{
    obj->state = clumph_slow_quake_start;
    return 1;
}

void clumph_quake_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

s32 clumph_quake(struct Actor *obj)
{
    obj->state = clumph_quake_start;
    return 1;
}

void clumph_init(struct Actor *obj)
{
    obj->onHit = clumph_add_club;
}

void clumph_slow_quake_start(struct Actor *obj)
{
    play_sound(SE_SWING, -1);
    PLAY(obj, CLUMPH_RAISES_CLUB);
    effect_spawn_at(EFFECT_CLUMPH_RAISES_CLUB, BASE_PX(obj), obj);
    obj->state = clumph_slow_quake_raise;
}

void clumph_quake_start(struct Actor *obj)
{
    play_sound(SE_SWING, -1);
    PLAY(obj, CLUMPH_RAISES_CLUB);
    effect_spawn_at(EFFECT_CLUMPH_RAISES_CLUB, BASE_PX(obj), obj);
    obj->state = clumph_quake_raise;
}

void clumph_add_club(struct Actor *obj)
{
    struct Actor *child = actor_spawn_child(obj, SPRITE_CLUMPH_CLUB, NULL);

    child->flags.noShadow = 1;
    child->flags.attached = 1;
    child->drawDepth = -1;
    PLAY(obj, CLUMPH_STANDS);

    obj->state = NULL;
}

#define CLUMPH_HOLD_CLUB(obj, frames, nextState)                                  \
    {                                                                             \
        if (obj->sprite->flags.animDone)                                          \
        {                                                                         \
            PLAY_SPRITE(obj, CLUMPH_FLASHES, SPRITE_CLUMPH_FLASHING);             \
            PLAY_SPRITE(obj->child, CLUMPH_FLASHES, SPRITE_CLUMPH_CLUB_FLASHING); \
            obj->sprite->flags.mode = ANIM_LOOP;                                  \
            obj->child->sprite->flags.mode = ANIM_LOOP;                           \
            obj->timer = frames;                                                  \
                                                                                  \
            obj->state = nextState;                                               \
        }                                                                         \
    }

void clumph_slow_quake_raise(struct Actor *obj)
{
    CLUMPH_HOLD_CLUB(obj, 50, clumph_slow_quake_wait);
}

void clumph_quake_raise(struct Actor *obj)
{
    CLUMPH_HOLD_CLUB(obj, 0, clumph_quake_wait);
}

#define CLUMPH_WAIT_TO_SLAM(obj, nextState)                              \
    {                                                                    \
        if (obj->timer > 0)                                              \
        {                                                                \
            obj->timer--;                                                \
        }                                                                \
        else                                                             \
        {                                                                \
            PLAY_SPRITE(obj, CLUMPH_STANDS, SPRITE_CLUMPH);              \
            PLAY_SPRITE(obj->child, CLUMPH_STRIKES, SPRITE_CLUMPH_CLUB); \
            obj->state = nextState;                                      \
        }                                                                \
    }

void clumph_slow_quake_wait(struct Actor *obj)
{
    CLUMPH_WAIT_TO_SLAM(obj, clumph_slow_quake_hit);
}

void clumph_quake_wait(struct Actor *obj)
{
    CLUMPH_WAIT_TO_SLAM(obj, clumph_quake_hit);
}
