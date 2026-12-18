/* Companion jump and landing: the parts' hops toward the partner, their contact effects and
 * group motion. */

#include "global.h"
#include "struct/sprite_flag_bits.h"
#include "struct/sprite_node.h"
#include "struct/body_ground.h"
#include "struct/actor.h"
#include "struct/world.h"
#include "struct/actor_part.h"
#include "struct/actor_flags77_byte.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/sprite.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "actor/companion_jump_land.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "actor/actor_motion.h"

extern struct World *gWorld;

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

typedef void (*BodyFunc)(struct Actor *body);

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

extern s8 gPairStartByte;
extern const s8 gPairCountTable[];
extern const s16 gStepSpeedTable[];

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


/* Advances the body's motion one step; once step_motion reports it has finished (returns 0), the body is released. */
void step_motion_or_remove(struct Actor *body)
{
    if ((u8)step_motion(body) == 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Plays action 0xB on the body when its data's unk113 is 0, clears the sprite's mode bits (1-2) and
   leaves the body waiting in stop_anim_when_shown. */
void anim_b_then_wait(struct Actor *body)
{
    if (body->part->heldItem == 0)
    {
        s32 bits;
        s32 flags;
        struct Sprite *spr;

        sprite_set_action((struct SpriteObj *)body, 0xB, 0, 0);
        spr = (struct Sprite *)body->sprite;
        flags = spr->flags.byte;
        bits = -7;
        bits &= flags;
        spr->flags.byte = bits;
        body->state = (void (*))(u32)(void *)stop_anim_when_shown;
    }
}

/* Part step: hands the body to spawn_hero_children, which spawns the hero's child objects. Returns 1 (step done). */
s32 part_step_spawn_hero_children(struct Actor *body)
{
    body->state = (void (*))(u32)(void *)spawn_hero_children;
    return 1;
}

/* Waits until the body's sprite is shown (flag 8), then starts idle action 0 (sprite arg -1) and clears
   the state. */
void stop_anim_when_shown(struct Actor *body)
{
    if ((((struct Sprite *)body->sprite)->flags.byte & 8) != 0)
    {
        sprite_set_action((struct SpriteObj *)body, 0, -1, 0);
        body->state = 0;
    }
}

/* The partner's data is one of a pair (0x130 bytes apart). Sends the body (speed 0x600) to 2 below
   and unkA4 pixels beside the middle of the pair's home spots when both are filled, or to the one
   filled entry's position, at the partner's home height; then starts action 0xF and goes on with
   start_timed_motion_if_free. */
void move_between_poses(struct Actor *body)
{
    struct Actor *partner = body->owner;
    struct ActorPart *data = partner->part;
    struct ActorPart *second;
    struct ActorPart *first;

    if (data->slot == -1)
    {
        first = data;
        second = (struct ActorPart *)((u8 *)data + 0x130);
    }
    else if (data->slot == -2)
    {
        first = (struct ActorPart *)((u8 *)data - 0x130);
        second = data;
    }
    if (first->slot != 0)
    {
        if (second->slot != 0)
        {
            body->targetX = (first->targetX + second->targetX) / 2 + body->paramA4 * 0x100;
            body->targetY = (first->targetY + second->targetY) / 2 + 0x200;
        }
        else
        {
            body->targetX = first->body.baseX + body->paramA4 * 0x100;
            body->targetY = first->body.baseY + 0x200;
        }
    }
    else
    {
        body->targetX = second->body.baseX + body->paramA4 * 0x100;
        body->targetY = second->body.baseY + 0x200;
    }
    body->targetZ = partner->part->targetH;
    *((u8 *)body + 0x79) |= 0x20;
    body->motionSpeed = 0x600;
    body->motionStart = 0;
    start_motion((struct MotionObj *)body);
    sprite_set_action((struct SpriteObj *)body, 0xF, 0, 0);
    body->state = (void (*))(u32)(void *)start_timed_motion_if_free;
}

/* If the body's sprite has flag 8, spawns a child part that jumps toward the partner: the child
 * copies the body's callbacks and flags, its jump speed comes from the distance to the partner, and
 * the body is reset to idle with the child linked to it. */
void spawn_child_part(struct Actor *body)
{
    struct Sprite *spr = (struct Sprite *)body->sprite;
    struct Actor *child;
    struct Actor *partner;
    struct ActorPart *partnerData;
    s32 pose;
    s32 minusOne;
    s32 art;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 distance;
    s32 jumpDX;
    s32 span;
    s32 (*divide)(s32, s32);

    if ((spr->flags.byte & 8) != 0)
    {
        pose = (body->owner)->part->slot;
        minusOne = -1;
        art = 0x4063;
        if (pose == minusOne)
        {
            art--;
        }
        child = (struct Actor *)obj_spawn((struct PoolObj *)body->part, art,
                          body->baseX / 0x100 - 0xA,
                          body->baseY / 0x100,
                          body->baseZ / 0x100 + 0xD,
                          ((u32)spr->mirror << 25) >> 31, 1);
        body->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)body)->bit6;
        ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)body)->bit5;
        child->state = (void (*))(u32)(void *)companion_jump_land_step_toward_partner;
        child->handler68 = (void *)on_arrive;
        child->handler54 = (void *)reset_to_counter_state;
        child->anim = (const u8 *)(u32)body->anim;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler5C = (void *)contact_effect;
        child->handler60 = (void *)slot_contact_effect;
        child->param9C = body->param9C;
        child->paramA0 = body->paramA0;
        child->paramA4 = body->paramA4;
        child->paramA8 = body->paramA8;
        partner = body->owner;
        child->owner = partner;
        partnerData = partner->part;
        dx = (partnerData->targetX - child->baseX) / 4;
        dy = (partnerData->targetY - child->baseY) / 4;
        dz = (partnerData->targetH - child->baseZ + 0x800) / 4;
        distance = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy + dz * dz);
        child->dx = body->param9C;
        jumpDX = (s16)child->dx;
        span = jumpDX + (distance << 3);
        divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        child->dy = divide(-jumpDX * jumpDX + span / 2, span);
        set_slot_value(0x89, minusOne);
        sprite_set_action((struct SpriteObj *)body, 0x12, 0, 0);
        body->anim = 0;
        body->state = 0;
        body->handler68 = 0;
    }
}

/* One frame of a part's jump toward the partner's home spot: adds the acceleration jumpDY to the
   speed jumpDX and places the body that far (move_step) from its target position, in the direction
   of the partner's home spot seen from 0x500 above the data's position. Once the speed has come down
   to -unk9C (the launch speed, negated) it lands: the body inside the data (at +8) takes over unk6C,
   plays action 0x13 and waits in set_state_when_shown, and this part is released. */
void companion_jump_land_step_toward_partner(struct Actor *body)
{
    struct ActorPart *data = body->part;
    struct Actor *partner = body->owner;
    s16 *speed = &body->dx;
    s16 offsetX;
    s16 offsetY;
    s16 offsetZ;
    s32 aimHeight = 0x500;

    *speed += body->dy;
    move_step(&offsetX, &offsetY, &offsetZ,
              partner->part->targetX - data->body.baseX,
              partner->part->targetY - data->body.baseY,
              partner->part->targetH - (data->body.baseZ + aimHeight),
              *speed);
    body->posX = body->baseX + offsetX;
    body->posY = body->baseY + offsetY;
    body->posZ = body->baseZ + offsetZ;
    if (*speed <= -body->param9C)
    {
        struct Actor *owner = (struct Actor *)((u8 *)data + 8);

        owner->state = (void (*))(u32)(void *)set_state_when_shown;
        owner->handler68 = (void *)on_arrive;
        owner->anim = (const u8 *)(u32)body->anim;
        sprite_set_action((struct SpriteObj *)owner, 0x13, 0, 0);
        body->anim = 0;
        obj_release((struct PoolObj *)body);
    }
}


/* Hit from `attacker` on `target`: if query_contact reports a hit (0), the damage is
   (pow * 0.4 * powScale - defense * 0.2 * defScale) / 2, times the attacker's damageScale when that is
   above 1.0, and at least 1. It's dealt through apply_partner_effect at the attacker's position, and the
   target is stunned for 8 frames. Returns query_contact's result. */
s32 contact_effect(struct Actor *target, struct Actor *attacker, s32 arg)
{
    s32 contact = query_contact(target, attacker, arg);

    if (contact == 0)
    {
        struct ActorPart *attackerData = attacker->part;
        s32 damageScale = (u32)attackerData->damageScale;
        s32 pow = attackerData->power;
        u16 powScale = attackerData->powScale;
        struct ActorPart *targetData = target->part;
        s32 defense = targetData->defense;
        u16 defScale = targetData->defScale;
        s32 product;
        s32 damage;
        s32 defensePart;

        damage = pow * 0x66;
        product = damage * powScale;
        if (product < 0)
        {
            product += 0xFF;
        }
        damage = product >> 8;
        defensePart = defense * 3;
        defensePart = defensePart + (defensePart << 4);
        product = defScale * defensePart;
        if (product < 0)
        {
            product += 0xFF;
        }
        damage -= product >> 8;
        damage /= 2;
        if (damageScale > 0x100)
        {
            s32 scaled = damageScale * damage;

            damage = scaled;
            if (damage < 0)
            {
                scaled = damage + 0xFFFF;
            }
            damage = scaled >> 16;
        }
        else
        {
            s32 scaled = damage;

            if (damage < 0)
            {
                scaled += 0xFF;
            }
            damage = scaled >> 8;
        }
        if (damage <= 1)
        {
            damage = 1;
        }
        apply_partner_effect((struct PartnerObj *)attacker, (struct PartnerObj *)target, damage, 0, attacker->posX / 0x100, attacker->posZ / 0x100, 0);
        reset_to_counter_state(target);
        target->timer = 8;
    }
    return contact;
}

/* Contact handler: when other hits body (lookup_slot returns 0), deals other's damage to body:
   (pow * 0.4 * powScale - defense * 0.2 * defScale) / 2, times other's damageScale when it's above
   1.0, at least 1. Then body goes back to its counter state for 8 frames. Returns lookup_slot's result. */
s32 slot_contact_effect(struct Actor *body, struct Actor *other)
{
    s32 slot = lookup_slot(body, other);

    if (slot == 0)
    {
        struct ActorPart *attacker = other->part;
        s32 damageScale = (u32)attacker->damageScale;
        s32 pow = attacker->power;
        u16 powScale = attacker->powScale;
        struct ActorPart *defender = body->part;
        s32 defense = defender->defense;
        u16 defScale = defender->defScale;
        s32 product;
        s32 damage;
                  s32 defensePart;

          damage = pow * 0x66;
          product = damage * powScale;
          if (product < 0)
          {
              product += 0xFF;
          }
          damage = product >> 8;
          defensePart = defense * 3;
          defensePart = defensePart + (defensePart << 4);
          product = defScale * defensePart;
        if (product < 0)
        {
            product += 0xFF;
        }
        damage -= product >> 8;
        damage /= 2;
        if (damageScale > 0x100)
        {
            s32 scaled = damageScale * damage;

            damage = scaled;
            if (damage < 0)
            {
                scaled = damage + 0xFFFF;
            }
            damage = scaled >> 16;
        }
        else
        {
            s32 scaled = damage;

            if (damage < 0)
            {
                scaled += 0xFF;
            }
            damage = scaled >> 8;
        }
        if (damage <= 1)
        {
            damage = 1;
        }
        apply_partner_effect((struct PartnerObj *)other, (struct PartnerObj *)body, damage, 0, other->posX / 0x100, other->posZ / 0x100, 0);
        reset_to_counter_state(body);
        body->timer = 8;
    }
    return slot;
}

/* Counts body->counter down to zero. Once it is zero and the sprite is idle (state 0), the body
   gets its landing point from its group's position, starts its motion and turns into
   fall_step_then_remove. */
void counter_then_begin_motion(struct Actor *body)
{
    u16 waitFrames = body->timer;

    if ((s16)body->timer != 0)
    {
        body->timer = waitFrames - 1;
    }
    else
    {
        u8 spriteState = ((struct Sprite *)body->sprite)->anim;

        if (spriteState == 0)
        {
            struct ActorPart *data = body->part;
            s32 flags;

            body->targetX = data->body.baseX - 0xA00;
            body->targetY = data->body.baseY;
            body->targetZ = data->body.baseZ + 0xD00;
            flags = body->flags;
            flags |= 0x20;
            body->flags = flags;
            body->motionSpeed = 0x400;
            body->motionStart = spriteState;
            start_motion((struct MotionObj *)body);
            body->dy = data->body.baseZ + 0x680;
            body->dh = spriteState;
            body->state = (void (*))(u32)(void *)fall_step_then_remove;
        }
    }
}

/* One frame of a falling body: its fall speed (unkB2) eases toward the target height and is added to posZ.
   Once the fall ends (unk80 is 0), the linked body (at body->data + 8) takes over with on_arrive and either
   shows its landing pose or stops, and this body is released. */
void fall_step_then_remove(struct Actor *body)
{
    u16 *fallSpeed = &body->dh;
    s32 heightGap = body->dy - body->baseZ;
    u32 pending;

    if (heightGap < 0)
    {
        heightGap += 7;
    }
    *fallSpeed = (heightGap >> 3) + *fallSpeed;
    body->posZ += (s16)*fallSpeed;
    pending = body->motionLeft;
    if (pending == 0)
    {
        struct Actor *linked = (struct Actor *)((u8 *)body->part + 8);

        linked->handler68 = (void *)on_arrive;
        linked->anim = body->anim;
        body->anim = (const u8 *)pending;
        if (linked->part->hp != 0)
        {
            linked->state = (void (*))(u32)(void *)set_state_when_shown;
            sprite_set_action((struct SpriteObj *)linked, 0x13, 0, 0);
        }
        else
        {
            obj_stop(linked);
        }
        obj_release((struct PoolObj *)body);
    }
}

/* Clears the body's unk80, then sets it to wait out its counter before counter_then_begin_motion starts the motion. */
void reset_to_counter_state(struct Actor *body)
{
    body->motionLeft = 0;
    body->state = (void (*))(u32)(void *)counter_then_begin_motion;
    body->timer = 0;
}

/* Once body's sprite has finished its animation (flag 8), body waits for its index. */
void set_state_when_shown(struct Actor *body)
{
    if ((((struct Sprite *)body->sprite)->flags.byte & 8) != 0)
    {
        body->state = (void (*))(u32)(void *)wait_for_index;
    }
}

/* When the body is free (unk80 == 0), starts a timed motion whose action mirrors the partner's
 * pose (0xF - pose), sets the counter from unkA0, switches the state to anim_by_partner_pose and
 * sets slot 0x62 to -1. */
void start_timed_motion_if_free(struct Actor *body)
{
    if ((u32)body->motionLeft == 0)
    {
        struct Actor *partner = body->owner;

        body->timer = (u32)body->paramA0;
        motion_timed(body, 0xF - partner->part->slot, 0);
        body->savedState = (void (*)(struct Actor *))(u32)(void *)anim_by_partner_pose;
        set_slot_value(0x62, -1);
    }
}

/* Step: switches the body to move_between_poses, which moves it to the spot between its partner's
 * two poses. Returns 1. */
s32 part_step_move_between_poses(struct Actor *body)
{
    body->state = (void (*))(u32)(void *)move_between_poses;
    return 1;
}

/* Plays action 0x14 or 0x15 on the body when its partner's pose is -1 or -2 (no other pose
   changes anything), then moves the body on to spawn_child_part. */
void anim_by_partner_pose(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (partner->part->slot == -1)
    {
        sprite_set_action((struct SpriteObj *)body, 0x14, 0, 0);
    }
    if (partner->part->slot == -2)
    {
        sprite_set_action((struct SpriteObj *)body, 0x15, 0, 0);
    }
    body->state = (void (*))(u32)(void *)spawn_child_part;
}

// Picks where effect 0x2622 appears relative to the body (landX/Y/Z, in pixels) from its object
// type 0x4018-0x401E, then plays action 3 with sprite mode 1 and waits in anim4_with_effect_rate.
void anim_by_sprite_key(struct Actor *body)
{
    struct Sprite *sprite = (struct Sprite *)body->sprite;
    /* object type: key16 with bank (b1E & 0xF) + 1 in bits 12-15 */
    u32 type = sprite->key16 | ((((u32)sprite->b1E << 28) >> 16) + 0x1000);
    s32 newFlags;
    s32 oldFlags;
    struct Sprite *spr;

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
    sprite_set_action((struct SpriteObj *)body, 3, 0, 0);

    /* sprite mode (flags bits 1-2) = 1 */
    spr = (struct Sprite *)body->sprite;
    oldFlags = spr->flags.byte;
    newFlags = ~6;
    newFlags &= oldFlags;
    newFlags |= 2;
    spr->flags.byte = newFlags;
    body->state = (void (*))(u32)(void *)anim4_with_effect_rate;
}

/* Sprite.flags: the current animation has finished */
#define SPRITE_FLAG_ANIM_DONE 0x08
u8 step_motion(struct Actor *obj);
u32 lookup_slot();
void place_targets(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed);
void set_motion_offsets(struct Actor *obj, u32 value);
u32 state_stack_advance_progress(struct Actor *obj);

/* Actor.flags: step_motion has reached the end of its motion */
#define BODY_FLAG_MOTION_DONE 0x20

/* Once the sprite's flag 8 is set, stops the slot-0x116 effect, plays action 4 and clears the sprite's mode.
   If the part has a timed effect (unkF6), it starts a 0x4000 / 60 step rate and clears the flag bit 5.
   Then it clears the counter and hands over to advance_and_fx_when_ready. */
void anim4_with_effect_rate(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        set_slot_value(0x116, -1);
        sprite_set_action((struct SpriteObj *)body, 4, 0, 0);
        body->sprite->flags.bits.mode = 0;
        if (body->part->hp != 0)
        {
            body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x3C);
            body->progress = 0;
            ((struct FlagBit5 *)&body->flags)->bit5 = 0;
        }
        body->paramA8 = 0;
        body->state = advance_and_fx_when_ready;
    }
}

/* State after anim4_with_effect_rate: steps the body's motion (state_stack_advance_progress) and
 * every 13 frames (unkA8 counts them) spawns effect 0x2622 at its position plus its
 * (landX, landY, landZ) pixel offset. Once the motion is done (flags bit 5) it plays sound 0x85,
 * starts action 5 in sprite mode 1 and goes on to spawn_effect_child. */
void advance_and_fx_when_ready(struct Actor *body)
{
    state_stack_advance_progress(body);
    body->paramA8 += 1;
    if (body->paramA8 > 12)
    {
        body->paramA8 = 0;
        effect_spawn_at(0x2622, body->posX / 0x100 + body->targetX, body->posY / 0x100 + body->targetY,
                        body->posZ / 0x100 + body->targetZ, body);
    }
    if ((body->flags & 0x20) != 0)
    {
        s32 bits;
        s32 flags;
        struct Sprite *sprite;

        set_slot_value(0x85, -1);
        sprite_set_action((struct SpriteObj *)body, 5, 0, 0);
        /* sprite mode (flags bits 1-2) = 1 */
        sprite = body->sprite;
        flags = sprite->flags.byte;
        bits = ~6;
        bits &= flags;
        bits |= 2;
        sprite->flags.byte = bits;
        body->state = (void *)spawn_effect_child;
    }
}

/* State: once the animation ends, fires the shot: effect 0x263A at the body's position plus its
 * (landX, landY, landZ) pixel offset, and a linked object 0x4040 moved to the same point, with
 * flags78 bits 5-7 = 2, that runs setup_group_motion (it flies to the partner). The body then plays
 * action 6 in sprite mode 1 and waits in anim7_when_shown. */
void spawn_effect_child(struct Actor *body)
{
    if ((body->sprite->flags.byte & 8) != 0)
    {
        struct Actor *shot;
        s32 bits;
        s32 flags;
        struct Sprite *sprite;

        effect_spawn_at(0x263A, body->posX / 0x100 + body->targetX, body->posY / 0x100 + body->targetY,
                        body->posZ / 0x100 + body->targetZ, body);
        shot = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x4040, (struct PoolObj *)0);
        shot->posX += body->targetX << 8;
        shot->posY += body->targetY << 8;
        shot->posZ += body->targetZ << 8;
        shot->flags78 = (shot->flags78 & 0x1F) | 0x40;
        shot->state = (void *)setup_group_motion;
        sprite_set_action((struct SpriteObj *)body, 6, 0, 0);
        /* sprite mode (flags bits 1-2) = 1 */
        sprite = body->sprite;
        flags = sprite->flags.byte;
        bits = -7;
        bits &= flags;
        bits |= 2;
        sprite->flags.byte = bits;
        body->state = (void *)anim7_when_shown;
    }
}

/* Sets a body up as a member of a moving group: its removal and detach callbacks, then, when the
   member has targets, places them on the partner's position and starts the group's motion. */
void setup_group_motion(struct Actor *body)
{
    struct Actor *partner = body->owner;

    obj_list_push_default((struct SpriteObj *)body);
    body->handler58 = (void *)link_partner_effect_remove;
    body->handler60 = (void *)slot_effect_then_detach;
    if (body->part->hp != 0)
    {
        s32 height = body->param9C;

        place_targets(body, partner->baseX / 0x100, partner->baseY / 0x100, height, -1);
        body->arcHeight = body->paramA4;
        set_motion_offsets(body, body->paramA0 << 8);
    }
    body->state = (void *)step_then_remove_if_flagged;
}

/* Last leg of the shot (after group_targets_then_step): steps its motion toward the partner, and once
 * it arrives (flags bit 5) plays sound 0xAD, makes the data's member resolve the hit on the partner
 * (contact code 0x13 if the member's pose is set, else 0x12), sets the partner's unkB8 to 0x193,
 * spawns effect 0x2659 at the partner, hides its own sprite and waits in remove_when_group_idle. */
void step_and_detach_child(struct Actor *body)
{
    struct Actor *partner = body->owner;

    step_motion(body);
    if ((body->flags & 0x20) != 0)
    {
        struct Actor *member = body->part->body.owner;
        s32 minusOne = -1;

        set_slot_value(0xAD, minusOne);
        resolve_contact_action((struct PartnerObj *)member, (struct PartnerObj *)partner, 0, 0, (member->part->slot != minusOne) ? 0x13 : 0x12);
        partner->jumpInit = 0x193;
        effect_spawn_at(0x2659, partner->posX / 0x100, partner->posY / 0x100, partner->posZ / 0x100, partner);
        obj_detach_active(body->sprite);
        body->state = (void *)remove_when_group_idle;
    }
}

/* Releases the body once its data group has gone idle (group state 0). */
void remove_when_group_idle(struct Actor *body)
{
    if (((struct Sprite *)body->part->body.sprite)->anim == 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Steps the body's motion one frame. Once the motion is done (BODY_FLAG_MOTION_DONE), the body is released. */
void step_then_remove_if_flagged(struct Actor *body)
{
    step_motion(body);
    if ((body->flags & BODY_FLAG_MOTION_DONE) != 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Looks up body's slot against other. When the slot is 0 the body is done with its slot: it plays
   effect 0x2661 at its position (in whole pixels), leaves the object list and moves on to
   group_targets_then_step. Returns the slot. */
s32 slot_effect_then_detach(struct Actor *body, struct Actor *other)
{
    s32 slot = lookup_slot(body, other);

    if (slot == 0)
    {
        effect_spawn_at(0x2661, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        obj_list_remove((struct SpriteObj *)body);
        body->owner = (struct Actor *)((u8 *)body->part + 8);
        body->state = (void *)group_targets_then_step;
    }
    return slot;
}

/* Links the body to its partner, spawns effect 0x2651 at the body's position (in whole pixels),
   then releases the body. Returns the partner link's result. */
s32 link_partner_effect_remove(struct Actor *body, struct PartnerObj *partner, u32 mode)
{
    s32 result = partner_link_update((struct PartnerObj *)body, partner, mode);
    effect_spawn_at(0x2651, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
    obj_release((struct PoolObj *)body);
    return result;
}

/* Once the body's sprite has finished its animation, starts action 7 (the
 * follow-on animation), switches the sprite back to mode 0 and returns the
 * body to state 0. */
void anim7_when_shown(struct Actor *body)
{
    if (body->sprite->flags.byte & SPRITE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
        body->sprite->flags.bits.mode = 0;
        body->state = 0;
    }
}

/* Hands the body over to anim_by_sprite_key: clears its counter (unk50), sets unk7C to 0x100 and
   returns 1 for the caller. */
s32 enter_anim_by_sprite_key(struct Actor *body)
{
    body->savedState = 0;
    body->state = (void *)anim_by_sprite_key;
    body->motionSpeed = 0x100;
    return 1;
}

/* If the body's data flag unkF6 is set, places the body's targets at the partner's target point
   (16 px up, then sets the motion offsets). Then the body goes on to step_and_detach_child. */
void group_targets_then_step(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (body->part->hp != 0)
    {
        u16 offset;

        place_targets(body, partner->baseX / 0x100, partner->baseY / 0x100, 0x10, -1);
        offset = 0x10;
        body->arcHeight = offset;
        set_motion_offsets(body, 0x600);
    }
    body->state = (void *)step_and_detach_child;
}
