#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/mode_bits.h"
#include "struct/sprite_flag_bits.h"
#include "struct/byte_bit7.h"
#include "struct/sprite_node.h"
#include "struct/body_ground.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "actor/companion_jump_land.h"
#include "actor/float_parts.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "struct/sys.h"
#include "struct/world.h"

extern struct World *gWorld;

extern struct Sys gSys;

#define ACTOR_SPRITE_ANIM_DONE 8 // ActorSprite.flags: the current animation has finished

struct PartNode
{
    struct PartNode *next;
    s32 x;
    s32 y;
    s32 z;
    u8 filler10[0x1B - 0x10];
    u8 flags1B;
};

struct ActorPart;
struct Actor;

typedef void (*BodyFunc)(struct Actor *body);
/* Called by partner_link_update when `attacker` hits `body` */
typedef s32 (*BodyHitFunc)(struct Actor *body, struct Actor *attacker);

struct SpriteByte11Bits
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 high : 1;
};

struct UnkFlagBits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 high : 1;
};

/* Actor.mode bits 1-2 == 1: the hero is standing on the field */
#define HERO_ON_FIELD(mode) ((6 & (mode)) == 2)

/* ActorData.poseOfs is -1 for the hero driven by the A button, else the B button */
#define HERO_BUTTON(data) (((data)->partner == -1) ? A_BUTTON : B_BUTTON)

extern s8 gPairStartByte;
extern const s8 gPairCountTable[];
extern const s16 gStepSpeedTable[];

static inline void push_node_part(struct Actor *child)
{
    struct SpriteNode *node;

    node = sprite_node_alloc(child->baseX, child->baseY, child->baseZ);
    node->next = child->nodes;
    child->nodes = node;
}

/* Spawns a linked object 0x4147 above each hero standing on the field (at its target, height 0xA0,
 * partnered to the hero, going on to pose_offset_place) and counts them in data->childCount, which
 * each one counts down when it lands. Sets data->flag113, plays action 7 and waits in
 * spawn_pending_child for them all. */
void spawn_hero_children(struct Actor *body)
{
    struct Actor *hero;
    struct Actor *child;
    u8 *flagsPtr;
    s32 flags;
    s32 i;

    body->part->body.paramA8 = 0;
    for (i = HERO_SLOT_A; i <= HERO_SLOT_B; i++)
    {
        hero = (struct Actor *)((u8 *)gWorld->slots[i] + 8);
        if (HERO_ON_FIELD(hero->mode))
        {
            child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x4147, (struct PoolObj *)0);
            sprite_set_action((struct SpriteObj *)child, 2, 0, 0);
            ((struct SpriteFlagBits *)&((struct ActorSprite *)child->sprite)->flags)->mode = 0;
            flagsPtr = &child->flags;
            flags = *flagsPtr;
            flags |= 1;
            *flagsPtr = flags;
            child->drawDepth = hero->drawDepth - 1;
            child->posX = hero->baseX;
            child->posY = hero->baseY;
            child->posZ = 0xA000;
            child->owner = hero;
            child->state = (void (*))pose_offset_place;
            body->part->body.paramA8++;
        }
    }
    body->part->heldItem = 1;
    sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
    ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
    body->state = (void (*))spawn_pending_child;
}

/* If the body has no child yet, spawns a linked child (object 0x8031) offset by (+0x2000, +0x2000),
 * sets its action, then puts the body into action 8 and its timed_child_effects state for 20 frames. */
void spawn_pending_child(struct Actor *body)
{
    struct Actor *child;
    s32 childCount;
    u8 *flagsPtr;
    s32 flags;

    childCount = body->part->body.paramA8;
    if (childCount == 0)
    {
        child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x8031, (struct PoolObj *)0);
        flagsPtr = &child->flags;
        flags = *flagsPtr;
        flags |= 1;
        *flagsPtr = flags;
        child->drawDepth = body->drawDepth - 1;
        child->posX += 0x2000;
        child->posZ += 0x2000;
        sprite_set_action((struct SpriteObj *)child, 5, 0, 0);
        ((struct SpriteByte11Bits *)&((struct ActorSprite *)child->sprite)->unk11)->bit6 = 0;
        sprite_set_action((struct SpriteObj *)body, 8, 0, 0);
        body->timer = childCount;
        body->paramA8 = 0x14;
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
        body->state = (void (*))timed_child_effects;
    }
}

/* State after spawn_pending_child: spawns effect 0x227F at the target every 20 frames, and every
 * 50 frames counts the child's shown number (its sprite's current action) down by one with sound
 * 0x10A. Once it reaches 0 the child is detached, effect 0x2291 plays, this body plays action 9
 * and goes on to spawn_twelve_parts. */
void timed_child_effects(struct Actor *body)
{
    s32 frames;

    if (body->paramA8 > 0)
    {
        body->paramA8--;
        if (body->paramA8 == 0)
        {
            body->paramA8 = 20;
            effect_spawn_at(0x227F, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        }
    }
    frames = body->timer + 1;
    body->timer = frames;
    if ((s16)frames > 49)
    {
        body->timer = 0;
        if (((struct ActorSprite *)(body->child)->sprite)->kind != 0)
        {
            sprite_set_action((struct SpriteObj *)body->child, ((struct ActorSprite *)(body->child)->sprite)->kind - 1, 0, 0);
            set_slot_value(0x10A, -1);
        }
        else
        {
            obj_detach_active((struct ActorSprite *)(body->child)->sprite);
            effect_spawn_at(0x2291, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
            sprite_set_action((struct SpriteObj *)body, 9, 0, 0);
            ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
            body->state = (void (*))spawn_twelve_parts;
        }
    }
}

/*
 * Once the current animation ends (sprite flag 8): effect 0x229B, the child moves to this body's
 * spot and starts pair motion (action 0, 0x4146), sound 0xD2, and a linked object 0x4145 is spawned
 * from the child with a chain of 12 part nodes at its position; this body then plays action 0xA.
 */
void spawn_twelve_parts(struct Actor *body)
{
    struct Actor *child;
    struct PartNode *prev;
    struct PartNode *node;
    struct SpriteNode *headNode;
    u8 *flagsPtr;
    s32 flags;
    s32 i;

    if ((((struct ActorSprite *)body->sprite)->flags & 8) != 0)
    {
        effect_spawn_at(0x229B, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        child = body->child;
        child->posX = body->posX;
        child->posY = body->posY;
        child->posZ = body->posZ;
        sprite_set_action((struct SpriteObj *)child, 0, 0x4146, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)child->sprite)->flags)->mode = 1;
        child->state = (void (*))start_pair_motion;
        set_slot_value(0xD2, -1);
        child = (struct Actor *)obj_spawn_linked((struct PoolObj *)child, 0x4145, (struct PoolObj *)0);
        flagsPtr = &child->flags;
        flags = *flagsPtr;
        flags |= 1;
        *flagsPtr = flags;
        sprite_set_action((struct SpriteObj *)child, 0, 0, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)child->sprite)->flags)->mode = 1;
        prev = (struct PartNode *)&child->nodes;
        headNode = sprite_node_take();
        child->node = headNode;
        headNode->callback = (void (*))child->sprite;
        headNode->unk8 = &child->nodes;
        for (i = 0; i < 12; i++)
        {
            node = (struct PartNode *)sprite_node_alloc(child->posX, child->posY, child->posZ);
            prev->next = node;
            prev = node;
        }
        prev->next = 0;
        sprite_set_action((struct SpriteObj *)body, 0xA, 0, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
        body->state = (void (*))(void (*))anim_b_then_wait;
    }
}

/* State of the 0x4147 child spawn_hero_children drops above each hero: it flies down to just over its
 * hero's head (height 0x22 over the A-button hero, 0x26 over the other) with sound 0xA3, joins the
 * active list so tick_timer_or_remove handles the hits it takes (vspeed counts them down from the
 * value in height), and goes on to focus_follow_fall_step. */
void pose_offset_place(struct Actor *body)
{
    place_targets(body, body->baseX / 0x100, body->baseY / 0x100,
                  ((body->owner)->part->slot == -1) ? 0x22 : 0x26, 0x100);
    set_motion_start(body, 0x300);
    set_slot_value(0xA3, -1); /* plays sound 0xA3 */
    obj_list_push_default((struct SpriteObj *)body);
    body->handler58 = tick_timer_or_remove;
    ((struct UnkFlagBits *)&body->flags77.byte)->bit6 = 0;
    ((struct UnkFlagBits *)&body->flags77.byte)->bit5 = 0;
    body->dx = body->param9C;
    sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
    ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
    body->state = (void (*))focus_follow_fall_step;
}

/* Bounce step while the body is in the air: step_motion moves it along, and while its tick is set
 * gravity pulls the speed down and the tick follows it, which moves the body's height. When the tick
 * falls to zero the body lands and goes idle. Once step_motion reports the motion over, it drops the
 * partner count and hands over to body_fall_and_land. */
void focus_follow_fall_step(struct Actor *body)
{
    u8 moving;

    moving = step_motion(body);
    if (body->paramA8 != 0)
    {
        body->dh = body->dh - 0xA0;
        body->paramA8 = body->paramA8 + (s16)body->dh;
        if (!(body->paramA8 > 0))
        {
            body->paramA8 = 0;
            body->dh = 0;
            sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
        }
        body->posZ += body->paramA8;
    }
    if (moving == 0)
    {
        body->part->body.paramA8--;
        body->state = (void (*))body_fall_and_land;
    }
}

/* Falls under gravity (0xA0 per frame, 8.8) until the body reaches its floor height, then idles; stops the
   partner's kind-8 animation; once the record's flag113 is clear, moves the body to height 0xA0 above its
   target position with action 2 and continues in step_motion_or_remove. */
void body_fall_and_land(struct Actor *body)
{
    struct Actor *partner;
    struct BodyGround *ground;

    ground = (struct BodyGround *)&body->targetZ;
    if (body->baseZ > ((s32)ground->floorZ << 8) || (s16)body->dh > 0)
    {
        if (body->paramA8 != 0)
        {
            body->posZ += body->paramA8;
            body->paramA8 = 0;
        }
        body->dh = body->dh - 0xA0;
        body->posZ += (s16)body->dh;
        if (body->posZ <= ((s32)ground->floorZ << 8))
        {
            body->dh = 0;
            body->posZ = (s32)ground->floorZ << 8;
            sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
        }
    }
    partner = body->owner;
    if ((partner->mode & 6) == 2 && ((struct ActorSprite *)partner->sprite)->kind == 8)
    {
        sprite_set_action((struct SpriteObj *)partner, 0, 0, 0);
        partner->state = (void (*))NULL;
    }
    if (body->part->heldItem == 0)
    {
        obj_list_remove((struct SpriteObj *)body);
        place_targets(body, body->baseX / 0x100, body->baseY / 0x100, 0xA0, 0x100);
        set_motion_start(body, 0x400);
        sprite_set_action((struct SpriteObj *)body, 2, 0, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
        set_slot_value(0xA3, -1);
        body->state = (void (*))(void (*))step_motion_or_remove;
    }
}

/* onHit handler of the 0x4147 block pose_offset_place puts over a hero's head, when `hitter` hits
 * it: stops the hitter's vertical speed and counts the hit off (vspeed holds the hits left). The
 * last hit breaks it (effect 0x22AB where it stands, sound 0x55) and releases it: returns -2.
 * Otherwise it bounces up (speed and tick 0x300) with action 1 and sound 0x47: returns 0. */
s32 tick_timer_or_remove(struct Actor *body, struct Actor *hitter)
{
    u16 hitsLeft;

    hitter->dh = 0;
    hitsLeft = body->dx;
    if ((s16)body->dx > 0)
    {
        body->dx = hitsLeft - 1;
    }
    if ((s16)body->dx == 0)
    {
        effect_spawn_at(0x22AB, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, 0);
        set_slot_value(0x55, -1); /* plays sound 0x55 */
        obj_release((struct PoolObj *)body);
        return -2;
    }
    body->dh = 0x300;
    body->paramA8 = 0x300;
    sprite_set_action((struct SpriteObj *)body, 1, 0, 0);
    ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
    set_slot_value(0x47, -1); /* plays sound 0x47 */
    return 0;
}

/* Starts a hero pair's motion: clears the speed, sets the tick from gPairStartByte, arranges
 * the child nodes and, once the child's sprite has its flag 8 set, puts both heroes in
 * animation 1 and starts the countdown to the next state (its length comes from
 * gPairCountTable[speed]). */
void start_pair_motion(struct Actor *body)
{
    struct Actor *child;
    u16 *speed;
    BodyFunc nextState;

    speed = &body->dh;
    *speed = 0;
    body->paramA8 = gPairStartByte << 8;
    arrange_child_nodes(body);
    if (((struct ActorSprite *)(body->child)->sprite)->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 1, 0, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
        child = body->child;
        sprite_set_action((struct SpriteObj *)child, 1, 0, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)child->sprite)->flags)->mode = 0;
        nextState = countdown_then_next_state;
        body->state = (void (*))nextState;
        body->timer = gPairCountTable[(s16)*speed];
        nextState(body);
    }
}

/* One frame of the approach: advances tick by the speed step. When the current segment's goal is
   reached it moves on to the next speed, counts down the wait, and after the last speed hands both
   heroes' sprites over to the arrange state. While a hero is on the field and lined up with the
   body, its partner link is updated. */
void approach_heroes_step(struct Actor *body)
{
    s32 step;
    s8 *startBytes;
    s32 nextSpeed;
    s32 goal;
    s32 tick;
    s32 i;
    u8 *partner;
    struct Actor *hero;
    struct Actor *child;
    s32 fromX;
    s32 fromY;
    s32 fromZ;
    s32 toX;
    s32 toY;
    s32 toZ;
    s32 dot;

    step = gStepSpeedTable[(s16)body->dh];
    startBytes = &gPairStartByte;
    nextSpeed = (s16)body->dh + 1;
    goal = startBytes[nextSpeed] << 8;
    tick = body->paramA8 + step;
    if ((goal - tick) * step <= 0)
    {
        tick = goal;
        goal = 0x10000;
    }
    body->paramA8 = tick;
    arrange_child_nodes(body);
    for (i = HERO_SLOT_A; i <= HERO_SLOT_B; i++)
    {
        partner = (u8 *)gWorld->slots[i];
        hero = (struct Actor *)(partner + 8);
        if (HERO_ON_FIELD(hero->mode))
        {
            if ((hero->mode & 0x38) == 0 && hero->baseZ <= 0xC00)
            {
                fromX = body->baseX;
                fromY = body->baseY;
                fromZ = body->baseZ;
                offset_three_words(gWorld->focus24C, &fromX, &fromY, &fromZ, 0);
                toX = hero->baseX;
                toY = hero->baseY - 0x1400;
                toZ = 0;
                offset_three_words(gWorld->focus24C, &toX, &toY, &toZ, 0);
                dot = ((toX - fromX) * (gSineTable[(tick / 0x100) & 0xFF] / 0x40)
                       + (toY - fromY) * (gCosineTable[(tick / 0x100) & 0xFF] / 0x40)) / 0x2000;
                if (dot * dot <= 0xFFF)
                    partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)hero, 0xFF);
            }
        }
    }
    if (goal == 0x10000)
    {
        body->dh++;
        if ((s16)body->dh <= 4)
        {
            body->state = (void (*))countdown_then_next_state;
            body->timer = gPairCountTable[(s16)body->dh];
            if ((s16)body->timer > 0)
                body->timer--;
            else
                body->state = (void (*))approach_heroes_step;
        }
        else
        {
            body->part->heldItem = 0;
            sprite_set_action((struct SpriteObj *)body, 2, 0, 0);
            ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
            child = body->child;
            sprite_set_action((struct SpriteObj *)child, 2, 0, 0);
            ((struct SpriteFlagBits *)&((struct ActorSprite *)child->sprite)->flags)->mode = 1;
            body->state = (void (*))arrange_child_or_remove;
        }
    }
}

/* Spreads the body's child part nodes out from the target point along a direction
 * given by body->tick (a 0x100-per-turn angle). Node i sits (2i+1) steps further out
 * than the last, so the parts fan out evenly on one line. */
void arrange_child_nodes(struct Actor *body)
{
    s32 angle;
    struct Actor *child;
    struct PartNode *node;
    s16 *cosTable;
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 step;

    angle = body->paramA8;
    child = body->child;
    ((struct ActorSprite *)child->sprite)->unkC = angle;
    baseX = body->baseX;
    baseY = body->baseY;
    baseZ = body->baseZ;
    cosTable = gCosineTable;
    dx = -(cosTable[(angle / 0x100) & 0xFF] / 0x40) * 320;
    dy = (gSineTable[(angle / 0x100) & 0xFF] / 0x40) * 320;
    dz = 0;
    for (node = (struct PartNode *)&child->nodes, step = 1; node != NULL; node = node->next, step += 2)
    {
        node->x = baseX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * step, 0x18);
        node->y = baseY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * step, 0x18);
        node->z = baseZ + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dz * step, 0x18);
    }
}

/* Lays out the child's parts for this step. Once the child's sprite animation has finished
 * (ACTOR_SPRITE_ANIM_DONE), stops song 0xD2 and releases the child and this body. */
void arrange_child_or_remove(struct Actor *body)
{
    arrange_child_nodes(body);
    if (((struct ActorSprite *)(body->child)->sprite)->flags & ACTOR_SPRITE_ANIM_DONE)
    {
        sound_stop_song(0xD2);
        obj_release((struct PoolObj *)body->child);
        obj_release((struct PoolObj *)body);
    }
}

/* Wait state of the approach: counts body->wait down one frame at a time, and once it has run out
 * switches the body to approach_heroes_step. */
void countdown_then_next_state(struct Actor *body)
{
    u16 frames = body->timer;

    if ((s16)body->timer > 0)
    {
        body->timer = frames - 1;
    }
    else
    {
        body->state = (void (*))approach_heroes_step;
    }
}

