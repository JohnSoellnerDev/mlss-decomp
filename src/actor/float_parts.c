/* Attacks of Mecha-Blooper (launches the parts it is made of as Bullet Bills), Clumph (hits the ground, which
 * sends out a half ring of dust) and Jojora (freezes the heroes). */

#include "global.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "struct/sprite_node.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sys.h"
#include "actor/actor_candidates.h"
#include "actor/float_parts.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "globals.h"
#include "actor/actor_inline.h"

static inline void *world_focus(struct World *world)
{
    return world->battleMap;
}

/* Pushes a new sprite part, placed at the body's target, onto the front of its part list. */
static inline void body_push_part(struct Actor *body)
{
    struct SpriteNode *node = sprite_node_alloc(body->baseX, body->baseY, body->baseZ);
    struct SpriteNode *head = body->nodes;
    node->next = head;
    body->nodes = node;
}

extern const s8 gChildChainOffsetTable[];

/* Adds one of the five parts, which are drawn one behind the other. */
#define ADD_PART(body, set, order)             \
    part = actor_spawn_child(body, set, NULL); \
    part->flags.bits.noShadow = 1;             \
    part->flags.bits.attached = 1;             \
    part->drawDepth = (body)->drawDepth - (order);

void mecha_blooper_add_parts(struct Actor *body)
{
    struct Actor *part;

    ADD_PART(body, 0x40EA, 1);
    ADD_PART(body, 0x40EB, 2);
    ADD_PART(body, 0x40EC, 3);
    ADD_PART(body, 0x40ED, 4);
    ADD_PART(body, 0x40EE, 5);
}

/* Takes the last part that is still in place. */
void mecha_blooper_launch_part(struct Actor *body)
{
    struct Actor *child;
    const s8 *table;
    const s8 *cursor;
    const s8 *row1;
    s32 offset;
    s32 b1;
    s32 b2;
    s32 b3;
    u32 *srcTime;
    u32 *srcA0;
    u32 *srcA4;

    if (body->sprite->flags.bits.animDone)
    {
        if (body->child == NULL)
        {
            body->state = mecha_blooper_rebuild_start;
        }
        else
        {
            sprite_set_action(body, 3, -1, 0);
            body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            sprite_copy_pose_to_ring(body);
            child = body->child;
            srcTime = &body->work.args.delay;
            srcA0 = &body->work.args.speed;
            srcA4 = &body->work.args.x;
            table = gChildChainOffsetTable;
            cursor = table;
            offset = 0;
            for (;;)
            {
                if (child->child == NULL || child->child->state != NULL)
                {
                    b1 = cursor[0];
                    row1 = table + 1;
                    b2 = *(const s8 *)(offset + (u32)row1);
                    b3 = cursor[2];
                    child->posX += (b1 << 8);
                    child->posY += (b2 << 8);
                    child->posZ += (b3 << 8);
                    effect_spawn_at(0xE82, child->posX / 0x100, child->posY / 0x100, child->posZ / 0x100,
                                    child);
                    play_sound(0x86, -1);
                    child->flags.bits.attached = 0;
                    sprite_set_action(child, 0, 0x40EF, 0);
                    child->sprite->flags.bits.mode = ANIM_LOOP;
                    child->target = body->target;
                    child->work.args.delay = *srcTime;
                    child->work.args.speed = *srcA0;
                    child->work.args.x = *srcA4;
                    child->attack = body->attack;
                    child->flags.bits.noShadow = 0;
                    child->showFlags.bits.shadow = 2;
                    child->savedState = NULL;
                    child->state = bullet_bill_rise;
                    child->motionSpeed = 0x100;
                    body->state = mecha_blooper_launch_end;
                    return;
                }
                cursor += 3;
                offset += 3;
                child = child->child;
            }
        }
    }
}

void bullet_bill_get_ready(struct Actor *body)
{
    s32 toFocus;

    path_step(body);
    if (body->work.wand.effectTimer++ > 5)
    {
        body->work.wand.effectTimer = 0;
        effect_spawn_at(0xE89, POS_PX(body), body);
    }
    if (body->flags.motion.done)
    {
        contact_list_add_enemy(body);
        body->handlers[1] = bullet_bill_hit_by_jump;
        body->handlers[2] = bullet_bill_hit_by_hammer;
        body->u.dx = 0xFE00;
        if (body->part->hp != 0)
        {
            toFocus = (battle_map_camera_x(world_focus(gWorld))) - body->baseX / 0x100;
            path_set_end(body, body->baseX / 0x100 + toFocus, body->baseY / 0x100, body->baseZ / 0x100, -1);
            path_set_accel(body, 0x100, 0xC);
        }
        body->state = bullet_bill_launched;
    }
}

/* The last one ends the attack. */
void bullet_bill_launched(struct Actor *body)
{
    struct Actor *member;

    path_accel_step(body);
    if (body->work.wand.effectTimer++ > 5)
    {
        body->work.wand.effectTimer = 0;
        effect_spawn_at(0xE89, POS_PX(body), body);
    }
    if (body->flags.motion.done)
    {
        member = body->part->body.child;
        while (1)
        {
            if (member == NULL)
            {
                sprite_set_action(&body->part->body, 0, 0, 0);
                break;
            }
            if (member != body && member->state != NULL)
            {
                break;
            }
            member = member->child;
        }
        actor_release(body);
    }
}

void mecha_blooper_rebuild_start(struct Actor *body)
{
    body->state = mecha_blooper_grow_parts;
}

/* Only when all parts are gone. */
u32 mecha_blooper_rebuild(struct Actor *body)
{
    if (body->child != NULL)
    {
        return 0;
    }
    body->state = mecha_blooper_rebuild_start;
    return 1;
}

void bullet_bill_rise(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (body->part->hp != 0)
    {
        path_set_end(body, partner->baseX / 0x100 + 0x48, partner->baseY / 0x100, 0x14, -1);
        path_set_speed(body, 0x200);
    }
    body->work.wand.effectTimer = 0;
    body->state = bullet_bill_get_ready;
}

void mecha_blooper_launch_end(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        body->state = NULL;
    }
}

/* The arguments go to the Bullet Bill. */
u32 mecha_blooper_launch(struct Actor *body)
{
    body->state = mecha_blooper_launch_start;
    return 1;
}

u32 bullet_bill_launch(struct Actor *body)
{
    body->savedState = NULL;
    body->state = bullet_bill_rise;
    body->motionSpeed = 0x100;
    return 1;
}

void mecha_blooper_init(struct Actor *body)
{
    body->onHit = mecha_blooper_set_up;
}

void mecha_blooper_grow_parts(struct Actor *body)
{
    mecha_blooper_add_parts(body);
    sprite_set_action(body, 4, -1, 0);
    body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sprite_copy_pose_to_ring(body);
    play_sound(0x122, -1);
    body->state = mecha_blooper_rebuild_end;
}

void mecha_blooper_launch_start(struct Actor *body)
{
    sprite_set_action(body, 2, -1, 0);
    body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    body->state = mecha_blooper_launch_part;
}

void mecha_blooper_set_up(struct Actor *body)
{
    body->drawDepth += 5;
    mecha_blooper_add_parts(body);
    sprite_set_action(body, 0, 0, 0);
    body->state = NULL;
}

void mecha_blooper_rebuild_end(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 0, 0, 0);
        body->state = NULL;
    }
}

/* The club hits the ground: a ring of dust (first actor and its nodes) spreads from there. */
#define CLUMPH_HIT_GROUND(body, setNo, radiusStep, dust, addDust, dustState, endState)                  \
    {                                                                                                   \
        s32 i;                                                                                          \
        struct Actor *child;                                                                            \
                                                                                                        \
        if (body->sprite->flags.bits.animDone)                                                          \
        {                                                                                               \
            play_sound(0x8B, -1);                                                                       \
            play_sound(0x8C, -1);                                                                       \
            sprite_set_action(body, 7, 0, 0);                                                           \
            effect_spawn_at(0x1E47, BASE_PX(body), body);                                               \
            child = actor_spawn(body->part, setNo, body->baseX / 0x100 - 0x15, body->baseY / 0x100 + 1, \
                                body->baseZ / 0x100, 1, 1);                                             \
            child->child = body->child;                                                                 \
            body->child = child;                                                                        \
            child->flags.bits.noShadow = 1;                                                             \
            child->work.circle.radius = 0;                                                              \
            DRAW_AT_NODES(child);                                                                       \
            share_attack(child, body);                                                                  \
            child->targetX = child->posX;                                                               \
            child->targetY = child->posY;                                                               \
            child->u.dx = radiusStep;                                                                   \
            for (i = 0; i < dust; i++)                                                                  \
                addDust(child);                                                                         \
            child->state = dustState;                                                                   \
            body->state = endState;                                                                     \
        }                                                                                               \
    }

void clumph_quake_hit(struct Actor *body)
{
    CLUMPH_HIT_GROUND(body, 0x410C, 0x14, 5, body_push_part, quake_dust_spread, clumph_quake_end);
}

/* The button of the hero the data belongs to. */
#define HERO_BUTTON(data) (((data)->id == PART_ID_MARIO) ? A_BUTTON : B_BUTTON)

/* Hurts a hero the ring just passes: within 8 pixels of its radius and less than 8 pixels up. */
#define QUAKE_HURT(body, hero, radius)                                          \
    dx = ((hero)->baseX - (body)->targetX) / 0x100;                             \
    dy = ((hero)->baseY - (body)->targetY) / 0x100;                             \
    dist = SQRT(dx * dx + dy * (dy * 4));                                       \
    if (dist - 8 < (radius) && (radius) < dist + 8 && (hero)->baseZ <= 0x7FF && \
        ((hero)->mode.bits.side == SIDE_HERO && !(hero)->mode.bits.hurt))       \
        enemy_attack_hit(body, hero, 0xFF);

/* Moves the clouds of a quake, which form a half ring of the given number, and ends it when none is on the screen. */
#define QUAKE_SPREAD(body, accel, count)                                            \
    struct SpriteNode *node;                                                        \
    struct SpriteNode *prev;                                                        \
    struct Actor *hero;                                                             \
    struct ActorPart *other;                                                        \
    s32 visible;                                                                    \
    s32 i;                                                                          \
    s32 radius;                                                                     \
    s32 dx;                                                                         \
    s32 dy;                                                                         \
    s32 dist;                                                                       \
    (body)->u.dx += (accel);                                                        \
    (body)->work.circle.radius += (body)->u.dx;                                     \
    radius = (body)->work.circle.radius / 0x100;                                    \
    node = ACTOR_NODE(body);                                                        \
    prev = node;                                                                    \
    visible = 0;                                                                    \
    for (i = 0; node != NULL; i++, prev = node, node = node->next)                  \
    {                                                                               \
        s32 angle = DIV((i * 3) << 5, count) + 0x50;                                \
        s32 x = (body)->targetX + (gCosineTable[angle & 0xFF] / 0x40) * radius;     \
        s32 y = (body)->targetY + ((gSineTable[angle & 0xFF] / 0x40) * radius) / 2; \
        if ((battle_map_camera_x(gWorld->battleMap) << 8) - 0x1000 < x &&           \
            (battle_map_camera_x(gWorld->battleMap) << 8) + 0x10000 > x &&          \
            battle_map_camera_y(gWorld->battleMap) << 8 < y &&                      \
            (battle_map_camera_y(gWorld->battleMap) << 8) + 0xC000 > y)             \
            visible |= 1;                                                           \
        node->x = x;                                                                \
        node->y = y;                                                                \
        if (y > 0x9600)                                                             \
            node->flags.bits.hidden = 1;                                            \
        if (node->y <= 0x4000)                                                      \
        {                                                                           \
            prev->next = NULL;                                                      \
            while (node != NULL)                                                    \
                node = sprite_node_release(node);                                   \
            break;                                                                  \
        }                                                                           \
    }                                                                               \
    hero = (body)->target;                                                          \
    QUAKE_HURT(body, hero, radius);                                                 \
    other = other_active_hero(hero->part);                                          \
    if (other != NULL)                                                              \
    {                                                                               \
        hero = &other->body;                                                        \
        QUAKE_HURT(body, hero, radius);                                             \
    }                                                                               \
    if (visible == 0)                                                               \
        actor_release(body);

/* Six clouds on a half ring that grows faster and faster. It hurts a hero whose distance is within 8 pixels of
 * the radius unless they are 8 pixels up. */
void quake_dust_spread(struct Actor *body)
{
    QUAKE_SPREAD(body, 0x23, 6);
}

static inline void push_node_part(struct Actor *child)
{
    struct SpriteNode *node;

    node = sprite_node_alloc(child->baseX, child->baseY, child->baseZ);
    node->next = child->nodes;
    child->nodes = node;
}

void clumph_slow_quake_hit(struct Actor *body)
{
    CLUMPH_HIT_GROUND(body, 0x403D, 2, 3, push_node_part, slow_quake_dust_spread, clumph_slow_quake_end);
}

/* The same with four clouds. */
void slow_quake_dust_spread(struct Actor *body)
{
    QUAKE_SPREAD(body, 5, 4);
}

void clumph_slow_quake_end(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        actor_end_attack(body);
    }
}

s32 clumph_slow_quake(struct Actor *body)
{
    body->state = clumph_slow_quake_start;
    return 1;
}

void clumph_quake_end(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        actor_end_attack(body);
    }
}

s32 clumph_quake(struct Actor *body)
{
    body->state = clumph_quake_start;
    return 1;
}

void clumph_init(struct Actor *body)
{
    body->onHit = clumph_add_club;
}

void clumph_slow_quake_start(struct Actor *body)
{
    play_sound(0xAF, -1);
    sprite_set_action(body, 4, 0, 0);
    effect_spawn_at(0x1E3D, BASE_PX(body), body);
    body->state = clumph_slow_quake_raise;
}

void clumph_quake_start(struct Actor *body)
{
    play_sound(0xAF, -1);
    sprite_set_action(body, 4, 0, 0);
    effect_spawn_at(0x1E3D, BASE_PX(body), body);
    body->state = clumph_quake_raise;
}

void clumph_add_club(struct Actor *body)
{
    struct Actor *child = actor_spawn_child(body, 0x4109, NULL);

    child->flags.bits.noShadow = 1;
    child->flags.bits.attached = 1;
    child->drawDepth = 0xFF;
    sprite_set_action(body, 0, 0, 0);
    body->state = NULL;
}

#define CLUMPH_HOLD_CLUB(body, frames, nextState)             \
    {                                                         \
        if (body->sprite->flags.bits.animDone)                \
        {                                                     \
            sprite_set_action(body, 0, 0x410A, 0);            \
            sprite_set_action(body->child, 0, 0x410B, 0);     \
            body->sprite->flags.bits.mode = ANIM_LOOP;        \
            body->child->sprite->flags.bits.mode = ANIM_LOOP; \
            body->timer = frames;                             \
            body->state = nextState;                          \
        }                                                     \
    }

void clumph_slow_quake_raise(struct Actor *body)
{
    CLUMPH_HOLD_CLUB(body, 0x32, clumph_slow_quake_wait);
}

void clumph_quake_raise(struct Actor *body)
{
    CLUMPH_HOLD_CLUB(body, 0, clumph_quake_wait);
}

#define CLUMPH_WAIT_TO_SLAM(body, nextState)              \
    {                                                     \
        if (body->timer > 0)                              \
        {                                                 \
            body->timer--;                                \
        }                                                 \
        else                                              \
        {                                                 \
            sprite_set_action(body, 0, 0x4108, 0);        \
            sprite_set_action(body->child, 6, 0x4109, 0); \
            body->state = nextState;                      \
        }                                                 \
    }

void clumph_slow_quake_wait(struct Actor *body)
{
    CLUMPH_WAIT_TO_SLAM(body, clumph_slow_quake_hit);
}

void clumph_quake_wait(struct Actor *body)
{
    CLUMPH_WAIT_TO_SLAM(body, clumph_quake_hit);
}

void jojora_breath_walk(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    s32 y;

    heroA = &gWorld->slots[SLOT_MARIO]->body;
    heroB = &gWorld->slots[SLOT_LUIGI]->body;
    sprite_set_action(body, 8, 0, 0);
    if (heroA->mode.bits.side != SIDE_HERO)
    {
        y = heroB->baseY / 0x100;
    }
    else if (heroB->mode.bits.side != SIDE_HERO)
    {
        y = heroA->baseY / 0x100;
    }
    else
    {
        y = (heroA->baseY + heroB->baseY) / 0x200;
    }
    path_set_end(body, body->target->baseX / 0x100 + 0x38, y, 0, 0x100);
    path_set_speed(body, 0x180);
    play_sound(0x99, -1);
    body->state = jojora_breath_inhale;
}

void jojora_breath_blow(struct Actor *body)
{
    struct Actor *hero;
    struct Actor *child;
    s32 slot;

    if (body->sprite->flags.bits.animDone && body->sprite->anim == 9)
    {
        PLAY_LOOP(body, 10);
    }
    if (--body->timer <= 0)
    {
        for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
        {
            hero = &gWorld->slots[slot]->body;
            if (hero->mode.bits.side == SIDE_HERO)
            {
                child = actor_spawn_child(hero, 0x208E, NULL);
                child->flags.bits.noShadow = 1;
                child->drawDepth = hero->drawDepth - 1;
                child->sprite->scaleY = 2;
                child->state = ice_block_grow;
            }
        }
        body->timer = 0x82;
        body->state = jojora_breath_end;
    }
}

/* Hurts every hero whose ice has reached its full height. */
void jojora_breath_end(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *hero;
    struct Actor *attachment;
    s32 slot;

    if (--body->timer > 0)
    {
        heroA = &gWorld->slots[SLOT_MARIO]->body;
        heroB = &gWorld->slots[SLOT_LUIGI]->body;
        if (heroA->mode.bits.side == SIDE_HERO && heroA->child->state != NULL)
        {
            return;
        }
        if (heroB->mode.bits.side == SIDE_HERO && heroB->child->state != NULL)
        {
            return;
        }
    }
    sprite_set_action(body, 0xB, 0, 0);
    for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
    {
        hero = &gWorld->slots[slot]->body;
        if (hero->mode.bits.side == SIDE_HERO)
        {
            hero->mode.bits.hold = 0;
            attachment = hero->child;
            if (attachment != NULL)
            {
                if (attachment->sprite->scaleY == 0x100)
                {
                    effect_spawn_at(0xE8, BASE_PX(attachment), hero);
                    enemy_attack_hit(body, hero, 0xFF);
                }
                else
                {
                    effect_spawn_at(0xDF, BASE_PX(attachment), hero);
                }
                if (hero->child != NULL)
                {
                    actor_release(hero->child);
                }
            }
        }
    }
    body->state = enemy_go_home_when_there;
}

/* Each press of the hero's button takes away 24 of the 256 and makes the hero hop. */
void ice_block_grow(struct Actor *body)
{
    struct ActorPart *hero;
    u16 scale;
    s32 fullScale;
    u32 button;

    body->posX = body->part->body.posX;
    body->posY = body->part->body.posY;
    body->posZ = body->part->body.posZ;
    body->sprite->scaleY += 4;
    scale = body->sprite->scaleY;
    if (body->sprite->scaleY > (fullScale = 0x100))
    {
        body->sprite->scaleY = fullScale;
        body->state = NULL;
        return;
    }
    hero = body->part;
    button = HERO_BUTTON(hero);
    if ((gSys.keys[1].pressed & button) == 0)
    {
        return;
    }
    if ((hero->status & STATUS_NO_TURN) != 0)
    {
        return;
    }
    body->sprite->scaleY = scale - 0x18;
    if (body->sprite->scaleY <= 0)
    {
        body->sprite->scaleY = 2;
    }
    effect_spawn_at(0xDF, BASE_PX(body), body);
    path_set_end(body, POS_PX(body), fullScale);
    body->part->body.mode.bits.hold = 0;
    sprite_set_action(&body->part->body, 5, 0, 0);
    body->part->body.mode.bits.hold = 1;
    body->part->body.posZ = body->posZ += 0x200;
    body->state = ice_block_land;
}

void ice_block_land(struct Actor *body)
{
    s32 height;
    struct ActorPart *data;

    height = body->posZ - 0xCC;
    if (height < 0)
        height = 0;
    data = body->part;
    body->posZ = height;
    data->body.posZ = height;
    if (height == 0)
    {
        data->body.mode.bits.hold = 0;
        sprite_set_action(&body->part->body, 0, 0, 0);
        body->part->body.mode.bits.hold = 1;
        body->state = ice_block_grow;
    }
}

void jojora_breath_inhale(struct Actor *body)
{
    if (path_step(body) == 0)
    {
        sprite_set_action(body, 9, 0, 0);
        play_sound(0x118, -1);
        play_sound(0x127, -1);
        effect_spawn_at(0x1E8A, BASE_PX(body), body);
        body->timer = 0x96;
        body->state = jojora_breath_blow;
    }
}

u32 jojora_breath(struct Actor *body)
{
    s32 slot;

    for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
    {
        if (gWorld->slots[slot]->body.mode.bits.side == SIDE_HERO)
        {
            gWorld->slots[slot]->body.mode.bits.hold = 1;
        }
    }
    body->state = jojora_breath_walk;
}
