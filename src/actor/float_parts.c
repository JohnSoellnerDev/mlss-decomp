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

/* Pushes a new sprite part, placed at the object's target, onto the front of its part list. */
static inline void body_push_part(struct Actor *obj)
{
    struct SpriteNode *node = sprite_node_alloc(obj->baseX, obj->baseY, obj->baseZ);
    struct SpriteNode *head = obj->nodes;
    node->next = head;
    obj->nodes = node;
}

extern const s8 gMechaBlooperPartOffsets[][3];

/* Adds one of the five parts, which are drawn one behind the other. */
#define ADD_PART(obj, set, order)             \
    part = actor_spawn_child(obj, set, NULL); \
    part->flags.bits.noShadow = 1;            \
    part->flags.bits.attached = 1;            \
    part->drawDepth = (obj)->drawDepth - (order);

void mecha_blooper_add_parts(struct Actor *obj)
{
    struct Actor *part;

    ADD_PART(obj, 0x40EA, 1);
    ADD_PART(obj, 0x40EB, 2);
    ADD_PART(obj, 0x40EC, 3);
    ADD_PART(obj, 0x40ED, 4);
    ADD_PART(obj, 0x40EE, 5);
}

/* Takes the last part that is still in place. */
void mecha_blooper_launch_part(struct Actor *obj)
{
    struct Actor *child;
    s32 i;

    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->child == NULL)
        {
            obj->state = mecha_blooper_rebuild_start;
        }
        else
        {
            sprite_set_action(obj, 3, -1, 0);
            obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            sprite_copy_pose_to_ring(obj);
            i = 0;
            for (child = obj->child; TRUE; child = child->child)
            {
                if (child->child == NULL || child->child->state != NULL)
                {
                    s32 x = gMechaBlooperPartOffsets[i][0];
                    s32 y = gMechaBlooperPartOffsets[i][1];
                    s32 z = gMechaBlooperPartOffsets[i][2];

                    child->posX += x << 8;
                    child->posY += y << 8;
                    child->posZ += z << 8;
                    effect_spawn_at(0xE82, POS_PX(child), child);
                    play_sound(0x86, -1);
                    child->flags.bits.attached = 0;
                    sprite_set_action(child, 0, 0x40EF, 0);
                    child->sprite->flags.bits.mode = ANIM_LOOP;
                    child->target = obj->target;
                    child->work.args.delay = obj->work.args.delay;
                    child->work.args.speed = obj->work.args.speed;
                    child->work.args.x = obj->work.args.x;
                    child->attack = obj->attack;
                    child->flags.bits.noShadow = 0;
                    child->showFlags.bits.shadow = 2;
                    child->savedState = NULL;
                    child->state = bullet_bill_rise;
                    child->motionSpeed = 0x100;
                    obj->state = mecha_blooper_launch_end;
                    break;
                }
                i++;
            }
        }
    }
}

void bullet_bill_get_ready(struct Actor *obj)
{
    path_step(obj);
    if (obj->work.wand.effectTimer++ > 5)
    {
        obj->work.wand.effectTimer = 0;
        effect_spawn_at(0xE89, POS_PX(obj), obj);
    }
    if (obj->flags.motion.done)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = bullet_bill_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = bullet_bill_hit_by_hammer;
        obj->u.dx = 0xFE00;
        if (obj->part->hp != 0)
        {
            s32 toFocus = (battle_map_camera_x(world_focus(gWorld))) - obj->baseX / 0x100;

            path_set_end(obj, obj->baseX / 0x100 + toFocus, obj->baseY / 0x100, obj->baseZ / 0x100, -1);
            path_set_accel(obj, 0x100, 0xC);
        }
        obj->state = bullet_bill_launched;
    }
}

/* The last one ends the attack. */
void bullet_bill_launched(struct Actor *obj)
{
    struct Actor *member;

    path_accel_step(obj);
    if (obj->work.wand.effectTimer++ > 5)
    {
        obj->work.wand.effectTimer = 0;
        effect_spawn_at(0xE89, POS_PX(obj), obj);
    }
    if (obj->flags.motion.done)
    {
        for (member = obj->part->body.child;; member = member->child)
        {
            if (member == NULL)
            {
                sprite_set_action(&obj->part->body, 0, 0, 0);
                break;
            }
            if (member != obj && member->state != NULL)
            {
                break;
            }
        }
        actor_release(obj);
    }
}

void mecha_blooper_rebuild_start(struct Actor *obj)
{
    obj->state = mecha_blooper_grow_parts;
}

/* Only when all parts are gone. */
u32 mecha_blooper_rebuild(struct Actor *obj)
{
    if (obj->child != NULL)
    {
        return 0;
    }
    obj->state = mecha_blooper_rebuild_start;
    return 1;
}

void bullet_bill_rise(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    if (obj->part->hp != 0)
    {
        path_set_end(obj, partner->baseX / 0x100 + 0x48, partner->baseY / 0x100, 0x14, -1);
        path_set_speed(obj, 0x200);
    }
    obj->work.wand.effectTimer = 0;
    obj->state = bullet_bill_get_ready;
}

void mecha_blooper_launch_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = NULL;
    }
}

/* The arguments go to the Bullet Bill. */
u32 mecha_blooper_launch(struct Actor *obj)
{
    obj->state = mecha_blooper_launch_start;
    return 1;
}

u32 bullet_bill_launch(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = bullet_bill_rise;
    obj->motionSpeed = 0x100;
    return 1;
}

void mecha_blooper_init(struct Actor *obj)
{
    obj->onHit = mecha_blooper_set_up;
}

void mecha_blooper_grow_parts(struct Actor *obj)
{
    mecha_blooper_add_parts(obj);
    sprite_set_action(obj, 4, -1, 0);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sprite_copy_pose_to_ring(obj);
    play_sound(0x122, -1);
    obj->state = mecha_blooper_rebuild_end;
}

void mecha_blooper_launch_start(struct Actor *obj)
{
    sprite_set_action(obj, 2, -1, 0);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->state = mecha_blooper_launch_part;
}

void mecha_blooper_set_up(struct Actor *obj)
{
    obj->drawDepth += 5;
    mecha_blooper_add_parts(obj);
    sprite_set_action(obj, 0, 0, 0);
    obj->state = NULL;
}

void mecha_blooper_rebuild_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

/* The club hits the ground: a ring of dust (first actor and its nodes) spreads from there. */
#define CLUMPH_HIT_GROUND(obj, setNo, radiusStep, dust, addDust, dustState, endState)                \
    {                                                                                                \
        s32 i;                                                                                       \
        struct Actor *child;                                                                         \
                                                                                                     \
        if (obj->sprite->flags.bits.animDone)                                                        \
        {                                                                                            \
            play_sound(0x8B, -1);                                                                    \
            play_sound(0x8C, -1);                                                                    \
            sprite_set_action(obj, 7, 0, 0);                                                         \
            effect_spawn_at(0x1E47, BASE_PX(obj), obj);                                              \
            child = actor_spawn(obj->part, setNo, obj->baseX / 0x100 - 0x15, obj->baseY / 0x100 + 1, \
                                obj->baseZ / 0x100, 1, 1);                                           \
            child->child = obj->child;                                                               \
            obj->child = child;                                                                      \
            child->flags.bits.noShadow = 1;                                                          \
            child->work.circle.radius = 0;                                                           \
            DRAW_AT_NODES(child);                                                                    \
            share_attack(child, obj);                                                                \
            child->targetX = child->posX;                                                            \
            child->targetY = child->posY;                                                            \
            child->u.dx = radiusStep;                                                                \
            for (i = 0; i < dust; i++)                                                               \
                addDust(child);                                                                      \
            child->state = dustState;                                                                \
            obj->state = endState;                                                                   \
        }                                                                                            \
    }

void clumph_quake_hit(struct Actor *obj)
{
    CLUMPH_HIT_GROUND(obj, 0x410C, 0x14, 5, body_push_part, quake_dust_spread, clumph_quake_end);
}

/* The button of the hero the data belongs to. */
#define HERO_BUTTON(data) (((data)->id == PART_ID_MARIO) ? A_BUTTON : B_BUTTON)

/* Hurts a hero the ring just passes: within 8 pixels of its radius and less than 8 pixels up. */
#define QUAKE_HURT(obj, hero, radius)                                           \
    dx = ((hero)->baseX - (obj)->targetX) / 0x100;                              \
    dy = ((hero)->baseY - (obj)->targetY) / 0x100;                              \
    dist = SQRT(dx * dx + dy * (dy * 4));                                       \
    if (dist - 8 < (radius) && (radius) < dist + 8 && (hero)->baseZ <= 0x7FF && \
        ((hero)->mode.bits.side == SIDE_HERO && !(hero)->mode.bits.hurt))       \
        enemy_attack_hit(obj, hero, 0xFF);

/* Moves the clouds of a quake, which form a half ring of the given number, and ends it when none is on the screen. */
#define QUAKE_SPREAD(obj, accel, count)                                            \
    struct SpriteNode *node;                                                       \
    struct SpriteNode *prev;                                                       \
    struct Actor *hero;                                                            \
    struct ActorPart *other;                                                       \
    s32 visible;                                                                   \
    s32 i;                                                                         \
    s32 radius;                                                                    \
    s32 dx;                                                                        \
    s32 dy;                                                                        \
    s32 dist;                                                                      \
    (obj)->u.dx += (accel);                                                        \
    (obj)->work.circle.radius += (obj)->u.dx;                                      \
    radius = (obj)->work.circle.radius / 0x100;                                    \
    node = ACTOR_NODE(obj);                                                        \
    prev = node;                                                                   \
    visible = 0;                                                                   \
    for (i = 0; node != NULL; i++, prev = node, node = node->next)                 \
    {                                                                              \
        s32 angle = DIV(i * 0x60, count) + 0x50;                                   \
        s32 x = (obj)->targetX + (gCosineTable[angle & 0xFF] / 0x40) * radius;     \
        s32 y = (obj)->targetY + ((gSineTable[angle & 0xFF] / 0x40) * radius) / 2; \
        if ((battle_map_camera_x(gWorld->battleMap) << 8) - 0x1000 < x &&          \
            (battle_map_camera_x(gWorld->battleMap) << 8) + 0x10000 > x &&         \
            battle_map_camera_y(gWorld->battleMap) << 8 < y &&                     \
            (battle_map_camera_y(gWorld->battleMap) << 8) + 0xC000 > y)            \
            visible |= 1;                                                          \
        node->x = x;                                                               \
        node->y = y;                                                               \
        if (y > 0x9600)                                                            \
            node->flags.bits.hidden = 1;                                           \
        if (node->y <= 0x4000)                                                     \
        {                                                                          \
            prev->next = NULL;                                                     \
            while (node != NULL)                                                   \
                node = sprite_node_release(node);                                  \
            break;                                                                 \
        }                                                                          \
    }                                                                              \
    hero = (obj)->target;                                                          \
    QUAKE_HURT(obj, hero, radius);                                                 \
    other = other_active_hero(hero->part);                                         \
    if (other != NULL)                                                             \
    {                                                                              \
        hero = &other->body;                                                       \
        QUAKE_HURT(obj, hero, radius);                                             \
    }                                                                              \
    if (visible == 0)                                                              \
        actor_release(obj);

/* Six clouds on a half ring that grows faster and faster. It hurts a hero whose distance is within 8 pixels of
 * the radius unless they are 8 pixels up. */
void quake_dust_spread(struct Actor *obj)
{
    QUAKE_SPREAD(obj, 0x23, 6);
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
    CLUMPH_HIT_GROUND(obj, 0x403D, 2, 3, push_node_part, slow_quake_dust_spread, clumph_slow_quake_end);
}

/* The same with four clouds. */
void slow_quake_dust_spread(struct Actor *obj)
{
    QUAKE_SPREAD(obj, 5, 4);
}

void clumph_slow_quake_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_end_attack(obj);
    }
}

s32 clumph_slow_quake(struct Actor *obj)
{
    obj->state = clumph_slow_quake_start;
    return 1;
}

void clumph_quake_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_end_attack(obj);
    }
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
    play_sound(0xAF, -1);
    sprite_set_action(obj, 4, 0, 0);
    effect_spawn_at(0x1E3D, BASE_PX(obj), obj);
    obj->state = clumph_slow_quake_raise;
}

void clumph_quake_start(struct Actor *obj)
{
    play_sound(0xAF, -1);
    sprite_set_action(obj, 4, 0, 0);
    effect_spawn_at(0x1E3D, BASE_PX(obj), obj);
    obj->state = clumph_quake_raise;
}

void clumph_add_club(struct Actor *obj)
{
    struct Actor *child = actor_spawn_child(obj, 0x4109, NULL);

    child->flags.bits.noShadow = 1;
    child->flags.bits.attached = 1;
    child->drawDepth = 0xFF;
    sprite_set_action(obj, 0, 0, 0);
    obj->state = NULL;
}

#define CLUMPH_HOLD_CLUB(obj, frames, nextState)             \
    {                                                        \
        if (obj->sprite->flags.bits.animDone)                \
        {                                                    \
            sprite_set_action(obj, 0, 0x410A, 0);            \
            sprite_set_action(obj->child, 0, 0x410B, 0);     \
            obj->sprite->flags.bits.mode = ANIM_LOOP;        \
            obj->child->sprite->flags.bits.mode = ANIM_LOOP; \
            obj->timer = frames;                             \
            obj->state = nextState;                          \
        }                                                    \
    }

void clumph_slow_quake_raise(struct Actor *obj)
{
    CLUMPH_HOLD_CLUB(obj, 0x32, clumph_slow_quake_wait);
}

void clumph_quake_raise(struct Actor *obj)
{
    CLUMPH_HOLD_CLUB(obj, 0, clumph_quake_wait);
}

#define CLUMPH_WAIT_TO_SLAM(obj, nextState)              \
    {                                                    \
        if (obj->timer > 0)                              \
        {                                                \
            obj->timer--;                                \
        }                                                \
        else                                             \
        {                                                \
            sprite_set_action(obj, 0, 0x4108, 0);        \
            sprite_set_action(obj->child, 6, 0x4109, 0); \
            obj->state = nextState;                      \
        }                                                \
    }

void clumph_slow_quake_wait(struct Actor *obj)
{
    CLUMPH_WAIT_TO_SLAM(obj, clumph_slow_quake_hit);
}

void clumph_quake_wait(struct Actor *obj)
{
    CLUMPH_WAIT_TO_SLAM(obj, clumph_quake_hit);
}

void jojora_breath_walk(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 y;

    sprite_set_action(obj, 8, 0, 0);
    if (mario->mode.bits.side != SIDE_HERO)
    {
        y = luigi->baseY / 0x100;
    }
    else if (luigi->mode.bits.side != SIDE_HERO)
    {
        y = mario->baseY / 0x100;
    }
    else
    {
        y = (mario->baseY + luigi->baseY) / 0x200;
    }
    path_set_end(obj, obj->target->baseX / 0x100 + 0x38, y, 0, 0x100);
    path_set_speed(obj, 0x180);
    play_sound(0x99, -1);
    obj->state = jojora_breath_inhale;
}

void jojora_breath_blow(struct Actor *obj)
{
    s32 slot;

    if (obj->sprite->flags.bits.animDone && obj->sprite->anim == 9)
    {
        PLAY_LOOP(obj, 10);
    }
    if (--obj->timer <= 0)
    {
        for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
        {
            struct Actor *hero = &gWorld->slots[slot]->body;

            if (hero->mode.bits.side == SIDE_HERO)
            {
                struct Actor *child = actor_spawn_child(hero, 0x208E, NULL);

                child->flags.bits.noShadow = 1;
                child->drawDepth = hero->drawDepth - 1;
                child->sprite->scaleY = 2;
                child->state = ice_block_grow;
            }
        }
        obj->timer = 0x82;
        obj->state = jojora_breath_end;
    }
}

/* Hurts every hero whose ice has reached its full height. */
void jojora_breath_end(struct Actor *obj)
{
    struct Actor *attachment;
    s32 slot;

    if (--obj->timer > 0)
    {
        struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
        struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

        if (mario->mode.bits.side == SIDE_HERO && mario->child->state != NULL)
        {
            return;
        }
        if (luigi->mode.bits.side == SIDE_HERO && luigi->child->state != NULL)
        {
            return;
        }
    }
    sprite_set_action(obj, 0xB, 0, 0);
    for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
    {
        struct Actor *hero = &gWorld->slots[slot]->body;

        if (hero->mode.bits.side == SIDE_HERO)
        {
            hero->mode.bits.hold = 0;
            attachment = hero->child;
            if (attachment != NULL)
            {
                if (attachment->sprite->scaleY == 0x100)
                {
                    effect_spawn_at(0xE8, BASE_PX(attachment), hero);
                    enemy_attack_hit(obj, hero, 0xFF);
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
    obj->state = enemy_go_home_when_there;
}

/* Each press of the hero's button takes away 24 of the 256 and makes the hero hop. */
void ice_block_grow(struct Actor *obj)
{
    struct ActorPart *hero;
    u16 scale;
    s32 fullScale;
    u32 button;

    obj->posX = obj->part->body.posX;
    obj->posY = obj->part->body.posY;
    obj->posZ = obj->part->body.posZ;
    obj->sprite->scaleY += 4;
    scale = obj->sprite->scaleY;
    if (obj->sprite->scaleY > (fullScale = 0x100))
    {
        obj->sprite->scaleY = fullScale;
        obj->state = NULL;
        return;
    }
    hero = obj->part;
    button = HERO_BUTTON(hero);
    if ((gSys.keys[1].pressed & button) == 0)
    {
        return;
    }
    if ((hero->status & STATUS_NO_TURN) != 0)
    {
        return;
    }
    obj->sprite->scaleY = scale - 0x18;
    if (obj->sprite->scaleY <= 0)
    {
        obj->sprite->scaleY = 2;
    }
    effect_spawn_at(0xDF, BASE_PX(obj), obj);
    path_set_end(obj, POS_PX(obj), fullScale);
    obj->part->body.mode.bits.hold = 0;
    sprite_set_action(&obj->part->body, 5, 0, 0);
    obj->part->body.mode.bits.hold = 1;
    obj->part->body.posZ = obj->posZ += 0x200;
    obj->state = ice_block_land;
}

void ice_block_land(struct Actor *obj)
{
    s32 height = obj->posZ - 0xCC;
    struct ActorPart *part;

    if (height < 0)
        height = 0;
    part = obj->part;
    obj->posZ = height;
    part->body.posZ = height;
    if (height == 0)
    {
        part->body.mode.bits.hold = 0;
        sprite_set_action(&obj->part->body, 0, 0, 0);
        obj->part->body.mode.bits.hold = 1;
        obj->state = ice_block_grow;
    }
}

void jojora_breath_inhale(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        play_sound(0x118, -1);
        play_sound(0x127, -1);
        effect_spawn_at(0x1E8A, BASE_PX(obj), obj);
        obj->timer = 0x96;
        obj->state = jojora_breath_blow;
    }
}

u32 jojora_breath(struct Actor *obj)
{
    s32 slot;

    for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
    {
        if (gWorld->slots[slot]->body.mode.bits.side == SIDE_HERO)
        {
            gWorld->slots[slot]->body.mode.bits.hold = 1;
        }
    }
    obj->state = jojora_breath_walk;
}
