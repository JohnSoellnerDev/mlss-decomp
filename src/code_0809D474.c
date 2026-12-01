#include "global.h"
#include "ram_routines.h"

struct ByteBit0
{
    u8 bit0 : 1;
    u8 hi : 7;
};

struct ByteBit7
{
    u8 low7 : 7;
    u8 bit7 : 1;
};

struct ActorSprite
{
    s16 unk0;
    u8 filler2[0x6 - 0x2];
    s16 scale; /* 0x100 = full size */
    u8 filler8[0xC - 0x8];
    s16 unkC;
    u8 filler0E[0x11 - 0xE];
    u8 unk11;
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 kind;
};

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

struct SpriteNode
{
    struct SpriteNode *next;
    struct ActorSprite *sprite;
    struct SpriteNode **link;
};

struct ActorData;
struct ActorBody;

typedef void (*BodyFunc)(struct ActorBody *body);
/* Called by partner_link_update when `attacker` hits `body` */
typedef s32 (*BodyHitFunc)(struct ActorBody *body, struct ActorBody *attacker);

struct BodyGround
{
    s16 unk0;
    s16 floorZ; /* height in pixels the body lands on */
};

struct ActorBody
{
    u8 filler0[0x04];
    struct SpriteNode *node;
    struct ActorSprite *sprite;
    struct SpriteNode *parts;
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x28 - 0x1C];
    struct ActorData *data;
    struct ActorBody *partner;
    struct ActorBody *child;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
    BodyFunc state;
    u8 filler50[0x54 - 0x50];
    BodyFunc subState;
    BodyHitFunc onHit; /* set by obj_list_push_default */
    u8 filler5C[0x6C - 0x5C];
    s32 unk6C;
    u8 filler70[0x75 - 0x70];
    u8 index;
    u8 mode;
    u8 unk77;
    u8 filler78;
    u8 flags;
    u8 filler7A[0x84 - 0x7A];
    s32 baseX;
    s32 baseY;
    struct BodyGround ground;
    u8 filler90[0x9C - 0x90];
    s32 height;
    u8 fillerA0[0xA8 - 0xA0];
    s32 tick;
    u16 wait;
    s16 vspeed;
    u8 fillerB0[0xB2 - 0xB0];
    u16 speed; /* vertical speed, 8.8 fixed point; gravity takes 0xA0 off it each frame */
};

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

struct SpriteFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct ModeBits
{
    u8 low : 3;
    u8 mode : 3;
    u8 high : 2;
};

struct SysKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
};

struct World
{
    u8 filler0[0x58];
    u8 *partners[8];
    u8 filler78[0x24C - 0x78];
    void *focus24C;
};

extern struct World *gWorld;

/* gWorld->partners[6] and [7] are the two heroes; their actor body sits 8 bytes in */
#define HERO_SLOT_A 6
#define HERO_SLOT_B 7
/* ActorBody.mode bits 1-2 == 1: the hero is standing on the field */
#define HERO_ON_FIELD(mode) ((6 & (mode)) == 2)

struct ActorData
{
    u8 filler0[0x08];
    u8 filler08[0x18 - 0x08];
    s32 x; /* 8.8 fixed point */
    s32 y;
    s32 z;
    u8 filler24[0x38 - 0x24];
    struct ActorBody *members;
    u8 filler3C[0x44 - 0x3C];
    s32 unk44;
    u8 filler48[0x7E - 0x48];
    u8 mode7E;
    u8 filler7F[0xB0 - 0x7F];
    s32 childCount;
    u8 fillerB4[0xEC - 0xB4];
    s16 poseOfs;
    u8 fillerEE[0xF6 - 0xEE];
    s16 effect;
    u8 fillerF8[0x113 - 0xF8];
    u8 flag113;
    u8 filler114[0x11E - 0x114];
    u16 flags11E;
};

/* ActorData.poseOfs is -1 for the hero driven by the A button, else the B button */
#define HERO_BUTTON(data) (((data)->poseOfs == -1) ? A_BUTTON : B_BUTTON)

void on_arrive(struct ActorBody *body);
void sprite_set_action(struct ActorBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorBody *owner);
struct ActorBody *obj_spawn_linked(struct ActorBody *parent, u32 kind, u32 value);
void float_parts_spawn_part_child(struct ActorBody *body);
void spawn_small_child(struct ActorBody *body);
void start_anim4_fx_a(struct ActorBody *body);
void start_anim4_fx_b(struct ActorBody *body);
void spawn_child_and_stop(struct ActorBody *body);
void start_pair_anims_a(struct ActorBody *body);
void start_pair_anims_b(struct ActorBody *body);
void pair_wait_then_spawn_small(struct ActorBody *body);
void pair_wait_then_spawn_part(struct ActorBody *body);
void approach_heroes_step(struct ActorBody *body);
void arrange_child_nodes(struct ActorBody *body);
void slide_and_settle(struct ActorBody *body);
void obj_release(struct ActorBody *obj);
void body_fall_and_land(struct ActorBody *body);
void timed_child_effects(struct ActorBody *body);
struct SpriteNode *sprite_node_take(void);
struct SpriteNode *sprite_node_alloc(s32 x, s32 y, s32 z);
struct ActorBody *obj_spawn(struct ActorData *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void orbit_parts_gentle(struct ActorBody *body);
void pose_update_a(struct ActorBody *body);
void focus_follow_fall_step(struct ActorBody *body);
void step_motion_or_remove(struct ActorBody *body);
void obj_list_remove(struct ActorBody *obj);
void spawn_twelve_parts(struct ActorBody *body);
void pose_offset_place(struct ActorBody *body);
void start_pair_motion(struct ActorBody *body);
void anim_b_then_wait(struct ActorBody *body);
void wait_for_index(struct ActorBody *body);
u32 partner_link_update(struct ActorBody *obj, struct ActorBody *partner, u32 mode);
void spawn_pending_child(struct ActorBody *body);
extern u8 gSys[];
void lower_height_then_slide(struct ActorBody *body);
void obj_detach_active(struct ActorSprite *pose);
void place_targets(struct ActorBody *obj, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct ActorBody *obj, s32 a);
void obj_list_push_default(struct ActorBody *obj);
s32 tick_timer_or_remove(struct ActorBody *body, struct ActorBody *other);
void countdown_then_next_state(struct ActorBody *body);
extern s8 gPairStartByte;
extern const s8 gPairCountTable[];
extern const s16 gStepSpeedTable[];
void arrange_child_or_remove(struct ActorBody *body);
void offset_three_words(void *camera, s32 *a, s32 *b, s32 *c, u32 hide);
u32 step_motion(struct ActorBody *obj);
void hero_helper_spawn(struct ActorBody *body);
void place_by_heroes(struct ActorBody *body);
void hero_pair_link(struct ActorBody *body);
void step_then_effect(struct ActorBody *body);
void sound_stop_song(u32 song);
s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
struct PartNode *sprite_node_release(struct PartNode *node);
struct ActorData *active_candidate(struct ActorData *data);

/* Float parts falling: the parts sit on a ring around the body's base, the ring's radius being the body's height,
 * which falls under gravity. Parts that reach the ground are released from the list; a part on screen keeps the
 * body alive, and when the heroes' link is due at this height the partner (or its candidate) is linked to it. */
void orbit_parts_falling(struct ActorBody *body)
{
    struct PartNode *part;
    struct PartNode *prev;
    struct ActorBody *partner;
    struct ActorBody *cand;
    struct ActorData *cand_data;
    s32 on_screen;
    s32 part_index;
    s32 height_px;
    s32 angle;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 x;
    s32 y;

    body->vspeed += 0x23;
    body->height += body->vspeed;
    height_px = body->height / 0x100;
    part = (struct PartNode *)&body->parts;
    prev = part;
    on_screen = 0;
    part_index = 0;
    while (part != 0)
    {
        angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((part_index * 3) << 5, 6) + 0x50;
        x = body->baseX + height_px * (gCosineTable[angle & 0xFF] / 0x40);
        y = body->baseY + (height_px * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if ((((s16)obj_last_x(gWorld->focus24C) << 8) - 0x1000) < x
            && (((s16)obj_last_x(gWorld->focus24C) << 8) + 0x10000) > x
            && ((s16)obj_last_y(gWorld->focus24C) << 8) < y
            && (((s16)obj_last_y(gWorld->focus24C) << 8) + 0xC000) > y)
        {
            on_screen |= 1;
        }
        part->x = x;
        part->y = y;
        if (y > 0x9600)
        {
            ((struct ByteBit7 *)&part->flags1B)->bit7 = 1;
        }
        // Landed on the floor: cut the list here and release the rest of the parts.
        if (part->y <= 0x4000)
        {
            prev->next = 0;
            if (part != 0)
            {
                do
                {
                    part = sprite_node_release(part);
                } while (part != 0);
            }
            break;
        }
        part_index++;
        prev = part;
        part = part->next;
    }
    partner = body->partner;
    dx = (partner->targetX - body->baseX) / 0x100;
    dy = (partner->targetY - body->baseY) / 0x100;
    dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
    if (dist - 8 < height_px && height_px < dist + 8 && partner->targetZ <= 0x7FF && (partner->mode & 0x86) == 2)
    {
        partner_link_update(body, partner, 0xFF);
    }
    cand_data = active_candidate(partner->data);
    if (cand_data != 0)
    {
        cand = (struct ActorBody *)((u8 *)cand_data + 8);
        dx = (cand->targetX - body->baseX) / 0x100;
        dy = (cand->targetY - body->baseY) / 0x100;
        dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
        if (dist - 8 < height_px && height_px < dist + 8 && cand->targetZ <= 0x7FF && (cand->mode & 0x86) == 2)
        {
            partner_link_update(body, cand, 0xFF);
        }
    }
    if (on_screen == 0)
    {
        obj_release(body);
    }
}

static inline void push_node_part(struct ActorBody *child)
{
    struct SpriteNode *node;

    node = sprite_node_alloc(child->targetX, child->targetY, child->targetZ);
    node->next = child->parts;
    child->parts = node;
}

/* Once the current animation is done: queues sounds 0x8B and 0x8C, plays action 7, spawns effect
   0x1E47 at the body's target point and an orbit object (0x403D) 21 px left of it, put at the head
   of the body's child chain. The orbit draws its own sprite plus a trail of 3 sprite nodes, circles
   slowly (vspeed 2) around where it was spawned (orbit_parts_gentle) and shares the body's unk6C and
   partner. The body then waits for the end of its animation (pose_update_a). */
void spawn_small_child(struct ActorBody *body)
{
    struct ActorBody *orbit;
    s32 minusOne;

    if ((body->sprite->flags & 8) != 0)
    {
        minusOne = -1;
        set_slot_value(0x8B, minusOne);
        set_slot_value(0x8C, minusOne);
        sprite_set_action(body, 7, 0, 0);
        effect_spawn_at(0x1E47, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        orbit = obj_spawn(body->data, 0x403D, body->targetX / 0x100 - 0x15, body->targetY / 0x100 + 1,
                          body->targetZ / 0x100, 1, 1);
        orbit->child = body->child;
        body->child = orbit;
        ((struct ByteBit0 *)&orbit->flags)->bit0 = 1;
        orbit->height = 0;
        orbit->node = sprite_node_take();
        orbit->node->sprite = orbit->sprite;
        orbit->node->link = &orbit->parts;
        orbit->unk6C = body->unk6C;
        orbit->partner = body->partner;
        orbit->baseX = orbit->x;
        orbit->baseY = orbit->y;
        orbit->vspeed = 2;
        push_node_part(orbit);
        push_node_part(orbit);
        push_node_part(orbit);
        orbit->state = orbit_parts_gentle;
        body->state = pose_update_a;
    }
}

/* Swings the body's parts around its base at a height that rises each frame, drops parts that
   fall below the screen's top limit, links the body with its partner (or a candidate) when they
   meet, and releases the body once no part is on the focus screen. */
void orbit_parts_gentle(struct ActorBody *body)
{
    struct PartNode *node;
    struct PartNode *prev;
    struct ActorBody *partner;
    struct ActorBody *cand;
    struct ActorData *candData;
    s32 on_screen;
    s32 part_index;
    s32 height_px;
    s32 angle;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 x;
    s32 y;

    body->vspeed += 5;
    body->height += body->vspeed;
    height_px = body->height / 0x100;
    node = (struct PartNode *)&body->parts;
    prev = node;
    on_screen = 0;
    part_index = 0;
    for (; node != 0; part_index++, prev = node, node = node->next)
    {
        angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((part_index * 3) << 5, 4) + 0x50;
        x = body->baseX + (gCosineTable[angle & 0xFF] / 0x40) * height_px;
        y = body->baseY + ((gSineTable[angle & 0xFF] / 0x40) * height_px) / 2;
        if ((((s16)obj_last_x(gWorld->focus24C) << 8) - 0x1000) < x
            && (((s16)obj_last_x(gWorld->focus24C) << 8) + 0x10000) > x
            && ((s16)obj_last_y(gWorld->focus24C) << 8) < y
            && (((s16)obj_last_y(gWorld->focus24C) << 8) + 0xC000) > y)
        {
            on_screen |= 1;
        }
        node->x = x;
        node->y = y;
        if (y > 0x9600)
        {
            ((struct ByteBit7 *)&node->flags1B)->bit7 = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = sprite_node_release(node);
                } while (node != 0);
            }
            break;
        }
    }
    partner = body->partner;
    dx = (partner->targetX - body->baseX) / 0x100;
    dy = (partner->targetY - body->baseY) / 0x100;
    dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
    if (dist - 8 < height_px && height_px < dist + 8 && partner->targetZ <= 0x7FF && (partner->mode & 0x86) == 2)
    {
        partner_link_update(body, partner, 0xFF);
    }
    candData = active_candidate(partner->data);
    if (candData != 0)
    {
        cand = (struct ActorBody *)((u8 *)candData + 8);
        dx = (cand->targetX - body->baseX) / 0x100;
        dy = (cand->targetY - body->baseY) / 0x100;
        dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
        if (dist - 8 < height_px && height_px < dist + 8 && cand->targetZ <= 0x7FF && (candData->mode7E & 0x86) == 2)
        {
            partner_link_update(body, cand, 0xFF);
        }
    }
    if (on_screen == 0)
    {
        obj_release(body);
    }
}

/* Waits for the actor's sprite animation to finish (ACTOR_SPRITE_ANIM_DONE), then hands the body to on_arrive. */
void pose_update_a(struct ActorBody *body)
{
    if (body->sprite->flags & ACTOR_SPRITE_ANIM_DONE)
    {
        on_arrive(body);
    }
}

/* Step handler: switch the body to start_anim4_fx_a, which starts animation 4
 * and its effect. Returns 1 so the step runs once. */
s32 enter_start_anim4_fx_a(struct ActorBody *body)
{
    body->state = start_anim4_fx_a;
    return 1;
}

/* Arrival check for a body: once its sprite's current animation has finished, run on_arrive. */
void pose_update_b(struct ActorBody *body)
{
    if (body->sprite->flags & ACTOR_SPRITE_ANIM_DONE)
    {
        on_arrive(body);
    }
}

/* Step: switches the body to start_anim4_fx_b (its next state) and returns 1. */
s32 enter_start_anim4_fx_b(struct ActorBody *body)
{
    body->state = start_anim4_fx_b;
    return 1;
}

/* Sets the body's sub-state to spawn_child_and_stop, which spawns the child and then stops. */
void set_sub_state_spawn_child(struct ActorBody *body)
{
    body->subState = spawn_child_and_stop;
}

/* Clears sound slot 0xAF, starts action 4, spawns effect 0x1E3D at the body's target
   position, and moves the body on to start_pair_anims_a. */
void start_anim4_fx_a(struct ActorBody *body)
{
    set_slot_value(0xAF, -1);
    sprite_set_action(body, 4, 0, 0);
    effect_spawn_at(0x1E3D, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
    body->state = start_pair_anims_a;
}

/* Plays the anim-4 burst effect at the body's target point (targets are 8.8 fixed point,
 * so /0x100 gives pixels), then hands the body to start_pair_anims_b. The _a variant does the
 * same and hands over to start_pair_anims_a. */
void start_anim4_fx_b(struct ActorBody *body)
{
    set_slot_value(0xAF, -1);
    sprite_set_action(body, 4, 0, 0);
    effect_spawn_at(0x1E3D, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
    body->state = start_pair_anims_b;
}

/* Spawns the 0x4109 animation child of body, sets its flags 1 and 8, and marks it with index 0xFF. Then
   body goes back to action 0 and clears its state. */
void spawn_child_and_stop(struct ActorBody *body)
{
    struct ActorBody *child = obj_spawn_linked(body, 0x4109, 0);
    u8 *flagsPtr;
    s32 flags;

    flagsPtr = &child->flags;
    flags = *flagsPtr;
    flags |= 1;
    flags |= 8;
    *flagsPtr = flags;
    child->index = 0xFF;
    sprite_set_action(body, 0, 0, 0);
    body->state = 0;
}

/* Starts the pair's animations once the body's sprite has finished (flag bit 3): animation 0x410A on the body and 0x410B on its child, both with their mode bits cleared, then waits 50 frames before pair_wait_then_spawn_small. */
void start_pair_anims_a(struct ActorBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 0, 0x410A, 0);
        sprite_set_action(body->child, 0, 0x410B, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
        ((struct SpriteFlagBits *)&body->child->sprite->flags)->mode = 0;
        body->wait = 0x32;
        body->state = pair_wait_then_spawn_small;
    }
}

/* Once the body's sprite has its flag 8 set, starts the pair's animations (0x410A on the body, 0x410B
   on its child), clears the mode bits of both sprites and moves on to pair_wait_then_spawn_part with
   no wait. start_pair_anims_a does the same with a 0x32-frame wait before spawning the small child. */
void start_pair_anims_b(struct ActorBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 0, 0x410A, 0);
        sprite_set_action(body->child, 0, 0x410B, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
        ((struct SpriteFlagBits *)&body->child->sprite->flags)->mode = 0;
        body->wait = 0;
        body->state = pair_wait_then_spawn_part;
    }
}

/* Counts body->wait down one frame at a time. When it runs out, starts the 0x4108 animation on the body and 0x4109 on its child, then switches to spawn_small_child. */
void pair_wait_then_spawn_small(struct ActorBody *body)
{
    u16 frames = body->wait;

    if ((s16)body->wait > 0)
    {
        body->wait = frames - 1;
    }
    else
    {
        sprite_set_action(body, 0, 0x4108, 0);
        sprite_set_action(body->child, 6, 0x4109, 0);
        body->state = spawn_small_child;
    }
}

/* Counts body->wait down one frame at a time. When it runs out, sets the body and its child's
   sprite actions and switches to float_parts_spawn_part_child. */
void pair_wait_then_spawn_part(struct ActorBody *body)
{
    u16 wait = body->wait;

    if ((s16)body->wait > 0)
    {
        body->wait = wait - 1;
    }
    else
    {
        sprite_set_action(body, 0, 0x4108, 0);
        sprite_set_action(body->child, 6, 0x4109, 0);
        body->state = float_parts_spawn_part_child;
    }
}

/* Plays action 8 and starts a move to 0x38 px right of the partner, at the y of the hero
 * standing on the field (halfway between both when both are), then plays slot 0x99 and
 * goes on to step_then_effect. */
void place_by_heroes(struct ActorBody *body)
{
    struct ActorBody *heroA;
    struct ActorBody *heroB;
    struct ActorBody *partner;
    s32 y;
    s32 sumY;

    heroA = (struct ActorBody *)(gWorld->partners[HERO_SLOT_A] + 8);
    heroB = (struct ActorBody *)(gWorld->partners[HERO_SLOT_B] + 8);
    sprite_set_action(body, 8, 0, 0);
    if (!HERO_ON_FIELD(heroA->mode))
    {
        y = heroB->targetY / 0x100;
    }
    else if (!HERO_ON_FIELD(heroB->mode))
    {
        y = heroA->targetY / 0x100;
    }
    else
    {
        /* the midpoint, in pixels */
        sumY = heroA->targetY + heroB->targetY;
        if (sumY < 0)
        {
            sumY += 0x1FF;
        }
        y = sumY >> 9;
    }
    partner = body->partner;
    place_targets(body, partner->targetX / 0x100 + 0x38, y, 0, 0x100);
    set_motion_start(body, 0x180);
    set_slot_value(0x99, -1);
    body->state = step_then_effect;
}

/* Counts down body->wait. When it runs out, every hero on the field gets a linked
 * helper child (0x208E) that slides in and settles; then it waits 0x82 frames and
 * hands over to hero_pair_link. A special-sprite exit (kind 9) is reset first. */
void hero_helper_spawn(struct ActorBody *body)
{
    struct ActorBody *hero;
    struct ActorBody *child;
    u8 *flagsPtr;
    s32 flags;
    s32 waitTicks;
    s32 slot;

    if ((body->sprite->flags & 8) != 0 && body->sprite->kind == 9)
    {
        sprite_set_action(body, 10, 0, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
    }
    waitTicks = body->wait;
    waitTicks--;
    body->wait = waitTicks;
    if ((s16)waitTicks <= 0)
    {
        for (slot = HERO_SLOT_A; slot <= HERO_SLOT_B; slot++)
        {
            hero = (struct ActorBody *)(gWorld->partners[slot] + 8);
            if (HERO_ON_FIELD(hero->mode))
            {
                child = obj_spawn_linked(hero, 0x208E, 0);
                flagsPtr = &child->flags;
                flags = *flagsPtr;
                flags |= 1;
                *flagsPtr = flags;
                child->index = hero->index - 1;
                child->sprite->scale = 2;
                child->state = slide_and_settle;
            }
        }
        body->wait = 0x82;
        body->state = hero_pair_link;
    }
}

/*
 * Waits until the timer runs out, or until every on-field hero's attachment (spawned by
 * hero_helper_spawn) has finished growing, then removes those attachments with a burst
 * effect. A fully grown one (scale 0x100) also links to its hero via partner_link_update.
 */
void hero_pair_link(struct ActorBody *body)
{
    struct ActorBody *heroA;
    struct ActorBody *heroB;
    struct ActorBody *hero;
    struct ActorBody *attachment;
    s32 timer;
    s32 slot;

    timer = body->wait;
    timer--;
    body->wait = timer;
    if ((s16)timer > 0)
    {
        heroA = (struct ActorBody *)(gWorld->partners[HERO_SLOT_A] + 8);
        heroB = (struct ActorBody *)(gWorld->partners[HERO_SLOT_B] + 8);
        /* keep waiting while an attachment is still growing */
        if (HERO_ON_FIELD(heroA->mode) && heroA->child->state != 0)
        {
            return;
        }
        if (HERO_ON_FIELD(heroB->mode) && heroB->child->state != 0)
        {
            return;
        }
    }
    sprite_set_action(body, 0xB, 0, 0);
    for (slot = HERO_SLOT_A; slot <= HERO_SLOT_B; slot++)
    {
        hero = (struct ActorBody *)(gWorld->partners[slot] + 8);
        if (HERO_ON_FIELD(hero->mode))
        {
            ((struct ModeBits *)&hero->mode)->mode = 0;
            attachment = hero->child;
            if (attachment != 0)
            {
                if (attachment->sprite->scale == 0x100)
                {
                    effect_spawn_at(0xE8, attachment->targetX / 0x100, attachment->targetY / 0x100, attachment->targetZ / 0x100, hero);
                    partner_link_update(body, hero, 0xFF);
                }
                else
                {
                    effect_spawn_at(0xDF, attachment->targetX / 0x100, attachment->targetY / 0x100, attachment->targetZ / 0x100, hero);
                }
                if (hero->child != 0)
                {
                    obj_release(hero->child);
                }
            }
        }
    }
    body->state = wait_for_index;
}

/*
 * Attachment grow state: a hero's attachment (spawned by hero_helper_spawn) follows the hero and
 * grows by 4 a frame until full size, then stops. Each press of that hero's button (while
 * flags11E & 0x300 is clear) shrinks it by 0x18 with a puff effect and makes the hero hop;
 * lower_height_then_slide lands the hero and comes back here.
 */
void slide_and_settle(struct ActorBody *body)
{
    struct ActorData *hero;
    u16 scale;
    s32 fullScale;
    u32 button;

    body->x = body->data->x;
    body->y = body->data->y;
    body->z = body->data->z;
    body->sprite->scale += 4;
    scale = body->sprite->scale;
    if ((s16)body->sprite->scale > (fullScale = 0x100))
    {
        body->sprite->scale = fullScale;
        body->state = 0;
        return;
    }
    hero = body->data;
    button = HERO_BUTTON(hero);
    if ((((struct SysKeys3E *)gSys)->keys & button) == 0)
    {
        return;
    }
    if ((hero->flags11E & 0x300) != 0)
    {
        return;
    }
    body->sprite->scale = scale - 0x18;
    if ((s16)body->sprite->scale <= 0)
    {
        body->sprite->scale = 2;
    }
    effect_spawn_at(0xDF, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
    place_targets(body, body->x / 0x100, body->y / 0x100, body->z / 0x100, fullScale);
    /* the hero hops: action 5, lifted by 2 pixels */
    ((struct ModeBits *)&body->data->mode7E)->mode = 0;
    sprite_set_action((struct ActorBody *)((u8 *)body->data + 8), 5, 0, 0);
    ((struct ModeBits *)&body->data->mode7E)->mode = 1;
    body->data->z = (body->z += 0x200);
    body->state = lower_height_then_slide;
}
/* Drops the body by 0xCC per frame, never below the ground (z 0), and keeps its data's z in step. On
 * landing, the data's mode is cleared, action 0 is started on the sprite at +8 of the data, the mode is
 * set back to 1, and the body moves on to slide_and_settle. */
void lower_height_then_slide(struct ActorBody *body)
{
    s32 height;
    struct ActorData *data;

    height = body->z - 0xCC;
    if (height < 0)
        height = 0;
    data = body->data;
    body->z = height;
    data->z = height;
    if (height == 0)
    {
        ((struct ModeBits *)&data->mode7E)->mode = 0;
        sprite_set_action((struct ActorBody *)((u8 *)body->data + 8), 0, 0, 0);
        ((struct ModeBits *)&body->data->mode7E)->mode = 1;
        body->state = slide_and_settle;
    }
}

/* A helper that has finished its move to the target: when step_motion reports it done, plays action 9,
 * sets the two slot values 0x118 and 0x127 to -1, spawns landing effect 0x1E8A at the target and waits 150
 * frames before hero_helper_spawn takes over. */
void step_then_effect(struct ActorBody *body)
{
    if ((u8)step_motion(body) == 0)
    {
        sprite_set_action(body, 9, 0, 0);
        set_slot_value(0x118, -1);
        set_slot_value(0x127, -1);
        effect_spawn_at(0x1E8A, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        body->wait = 0x96;
        body->state = hero_helper_spawn;
    }
}

/* Puts each hero that is standing on the field back into mode 1 (standing), then hands the
 * body over to place_by_heroes. */
u32 reset_heroes_mode(struct ActorBody *body)
{
    struct ActorBody *hero;
    s32 slot;

    for (slot = HERO_SLOT_A; slot <= HERO_SLOT_B; slot++)
    {
        hero = (struct ActorBody *)(gWorld->partners[slot] + 8);
        if (HERO_ON_FIELD(hero->mode))
        {
            ((struct ModeBits *)&hero->mode)->mode = 1;
        }
    }
    body->state = place_by_heroes;
}

/* Spawns a linked object 0x4147 above each hero standing on the field (at its target, height 0xA0,
 * partnered to the hero, going on to pose_offset_place) and counts them in data->childCount, which
 * each one counts down when it lands. Sets data->flag113, plays action 7 and waits in
 * spawn_pending_child for them all. */
void spawn_hero_children(struct ActorBody *body)
{
    struct ActorBody *hero;
    struct ActorBody *child;
    u8 *flagsPtr;
    s32 flags;
    s32 i;

    body->data->childCount = 0;
    for (i = HERO_SLOT_A; i <= HERO_SLOT_B; i++)
    {
        hero = (struct ActorBody *)(gWorld->partners[i] + 8);
        if (HERO_ON_FIELD(hero->mode))
        {
            child = obj_spawn_linked(body, 0x4147, 0);
            sprite_set_action(child, 2, 0, 0);
            ((struct SpriteFlagBits *)&child->sprite->flags)->mode = 0;
            flagsPtr = &child->flags;
            flags = *flagsPtr;
            flags |= 1;
            *flagsPtr = flags;
            child->index = hero->index - 1;
            child->x = hero->targetX;
            child->y = hero->targetY;
            child->z = 0xA000;
            child->partner = hero;
            child->state = pose_offset_place;
            body->data->childCount++;
        }
    }
    body->data->flag113 = 1;
    sprite_set_action(body, 7, 0, 0);
    ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
    body->state = spawn_pending_child;
}

/* If the body has no child yet, spawns a linked child (object 0x8031) offset by (+0x2000, +0x2000),
 * sets its action, then puts the body into action 8 and its timed_child_effects state for 20 frames. */
void spawn_pending_child(struct ActorBody *body)
{
    struct ActorBody *child;
    s32 childCount;
    u8 *flagsPtr;
    s32 flags;

    childCount = body->data->childCount;
    if (childCount == 0)
    {
        child = obj_spawn_linked(body, 0x8031, 0);
        flagsPtr = &child->flags;
        flags = *flagsPtr;
        flags |= 1;
        *flagsPtr = flags;
        child->index = body->index - 1;
        child->x += 0x2000;
        child->z += 0x2000;
        sprite_set_action(child, 5, 0, 0);
        ((struct SpriteByte11Bits *)&child->sprite->unk11)->bit6 = 0;
        sprite_set_action(body, 8, 0, 0);
        body->wait = childCount;
        body->tick = 0x14;
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
        body->state = timed_child_effects;
    }
}

/* State after spawn_pending_child: spawns effect 0x227F at the target every 20 frames, and every
 * 50 frames counts the child's shown number (its sprite's current action) down by one with sound
 * 0x10A. Once it reaches 0 the child is detached, effect 0x2291 plays, this body plays action 9
 * and goes on to spawn_twelve_parts. */
void timed_child_effects(struct ActorBody *body)
{
    s32 frames;

    if (body->tick > 0)
    {
        body->tick--;
        if (body->tick == 0)
        {
            body->tick = 20;
            effect_spawn_at(0x227F, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        }
    }
    frames = body->wait + 1;
    body->wait = frames;
    if ((s16)frames > 49)
    {
        body->wait = 0;
        if (body->child->sprite->kind != 0)
        {
            sprite_set_action(body->child, body->child->sprite->kind - 1, 0, 0);
            set_slot_value(0x10A, -1);
        }
        else
        {
            obj_detach_active(body->child->sprite);
            effect_spawn_at(0x2291, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
            sprite_set_action(body, 9, 0, 0);
            ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
            body->state = spawn_twelve_parts;
        }
    }
}

/*
 * Once the current animation ends (sprite flag 8): effect 0x229B, the child moves to this body's
 * spot and starts pair motion (action 0, 0x4146), sound 0xD2, and a linked object 0x4145 is spawned
 * from the child with a chain of 12 part nodes at its position; this body then plays action 0xA.
 */
void spawn_twelve_parts(struct ActorBody *body)
{
    struct ActorBody *child;
    struct PartNode *prev;
    struct PartNode *node;
    struct SpriteNode *headNode;
    u8 *flagsPtr;
    s32 flags;
    s32 i;

    if ((body->sprite->flags & 8) != 0)
    {
        effect_spawn_at(0x229B, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        child = body->child;
        child->x = body->x;
        child->y = body->y;
        child->z = body->z;
        sprite_set_action(child, 0, 0x4146, 0);
        ((struct SpriteFlagBits *)&child->sprite->flags)->mode = 1;
        child->state = start_pair_motion;
        set_slot_value(0xD2, -1);
        child = obj_spawn_linked(child, 0x4145, 0);
        flagsPtr = &child->flags;
        flags = *flagsPtr;
        flags |= 1;
        *flagsPtr = flags;
        sprite_set_action(child, 0, 0, 0);
        ((struct SpriteFlagBits *)&child->sprite->flags)->mode = 1;
        prev = (struct PartNode *)&child->parts;
        headNode = sprite_node_take();
        child->node = headNode;
        headNode->sprite = child->sprite;
        headNode->link = &child->parts;
        for (i = 0; i < 12; i++)
        {
            node = (struct PartNode *)sprite_node_alloc(child->x, child->y, child->z);
            prev->next = node;
            prev = node;
        }
        prev->next = 0;
        sprite_set_action(body, 0xA, 0, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
        body->state = anim_b_then_wait;
    }
}

/* State of the 0x4147 child spawn_hero_children drops above each hero: it flies down to just over its
 * hero's head (height 0x22 over the A-button hero, 0x26 over the other) with sound 0xA3, joins the
 * active list so tick_timer_or_remove handles the hits it takes (vspeed counts them down from the
 * value in height), and goes on to focus_follow_fall_step. */
void pose_offset_place(struct ActorBody *body)
{
    place_targets(body, body->targetX / 0x100, body->targetY / 0x100,
                  (body->partner->data->poseOfs == -1) ? 0x22 : 0x26, 0x100);
    set_motion_start(body, 0x300);
    set_slot_value(0xA3, -1); /* plays sound 0xA3 */
    obj_list_push_default(body);
    body->onHit = tick_timer_or_remove;
    ((struct UnkFlagBits *)&body->unk77)->bit6 = 0;
    ((struct UnkFlagBits *)&body->unk77)->bit5 = 0;
    body->vspeed = body->height;
    sprite_set_action(body, 0, 0, 0);
    ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
    body->state = focus_follow_fall_step;
}

/* Bounce step while the body is in the air: step_motion moves it along, and while its tick is set
 * gravity pulls the speed down and the tick follows it, which moves the body's height. When the tick
 * falls to zero the body lands and goes idle. Once step_motion reports the motion over, it drops the
 * partner count and hands over to body_fall_and_land. */
void focus_follow_fall_step(struct ActorBody *body)
{
    u8 moving;

    moving = step_motion(body);
    if (body->tick != 0)
    {
        body->speed = body->speed - 0xA0;
        body->tick = body->tick + (s16)body->speed;
        if (!(body->tick > 0))
        {
            body->tick = 0;
            body->speed = 0;
            sprite_set_action(body, 0, 0, 0);
        }
        body->z += body->tick;
    }
    if (moving == 0)
    {
        body->data->childCount--;
        body->state = body_fall_and_land;
    }
}

/* Falls under gravity (0xA0 per frame, 8.8) until the body reaches its floor height, then idles; stops the
   partner's kind-8 animation; once the record's flag113 is clear, moves the body to height 0xA0 above its
   target position with action 2 and continues in step_motion_or_remove. */
void body_fall_and_land(struct ActorBody *body)
{
    struct ActorBody *partner;
    struct BodyGround *ground;

    ground = &body->ground;
    if (body->targetZ > ((s32)ground->floorZ << 8) || (s16)body->speed > 0)
    {
        if (body->tick != 0)
        {
            body->z += body->tick;
            body->tick = 0;
        }
        body->speed = body->speed - 0xA0;
        body->z += (s16)body->speed;
        if (body->z <= ((s32)ground->floorZ << 8))
        {
            body->speed = 0;
            body->z = (s32)ground->floorZ << 8;
            sprite_set_action(body, 0, 0, 0);
        }
    }
    partner = body->partner;
    if ((partner->mode & 6) == 2 && partner->sprite->kind == 8)
    {
        sprite_set_action(partner, 0, 0, 0);
        partner->state = NULL;
    }
    if (body->data->flag113 == 0)
    {
        obj_list_remove(body);
        place_targets(body, body->targetX / 0x100, body->targetY / 0x100, 0xA0, 0x100);
        set_motion_start(body, 0x400);
        sprite_set_action(body, 2, 0, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
        set_slot_value(0xA3, -1);
        body->state = step_motion_or_remove;
    }
}

/* onHit handler of the 0x4147 block pose_offset_place puts over a hero's head, when `hitter` hits
 * it: stops the hitter's vertical speed and counts the hit off (vspeed holds the hits left). The
 * last hit breaks it (effect 0x22AB where it stands, sound 0x55) and releases it: returns -2.
 * Otherwise it bounces up (speed and tick 0x300) with action 1 and sound 0x47: returns 0. */
s32 tick_timer_or_remove(struct ActorBody *body, struct ActorBody *hitter)
{
    u16 hitsLeft;

    hitter->speed = 0;
    hitsLeft = body->vspeed;
    if ((s16)body->vspeed > 0)
    {
        body->vspeed = hitsLeft - 1;
    }
    if ((s16)body->vspeed == 0)
    {
        effect_spawn_at(0x22AB, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, 0);
        set_slot_value(0x55, -1); /* plays sound 0x55 */
        obj_release(body);
        return -2;
    }
    body->speed = 0x300;
    body->tick = 0x300;
    sprite_set_action(body, 1, 0, 0);
    ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
    set_slot_value(0x47, -1); /* plays sound 0x47 */
    return 0;
}

/* Starts a hero pair's motion: clears the speed, sets the tick from gPairStartByte, arranges
 * the child nodes and, once the child's sprite has its flag 8 set, puts both heroes in
 * animation 1 and starts the countdown to the next state (its length comes from
 * gPairCountTable[speed]). */
void start_pair_motion(struct ActorBody *body)
{
    struct ActorBody *child;
    u16 *speed;
    BodyFunc nextState;

    speed = &body->speed;
    *speed = 0;
    body->tick = gPairStartByte << 8;
    arrange_child_nodes(body);
    if (body->child->sprite->flags & 8)
    {
        sprite_set_action(body, 1, 0, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
        child = body->child;
        sprite_set_action(child, 1, 0, 0);
        ((struct SpriteFlagBits *)&child->sprite->flags)->mode = 0;
        nextState = countdown_then_next_state;
        body->state = nextState;
        body->wait = gPairCountTable[(s16)*speed];
        nextState(body);
    }
}

/* One frame of the approach: advances tick by the speed step. When the current segment's goal is
   reached it moves on to the next speed, counts down the wait, and after the last speed hands both
   heroes' sprites over to the arrange state. While a hero is on the field and lined up with the
   body, its partner link is updated. */
void approach_heroes_step(struct ActorBody *body)
{
    s32 step;
    s8 *startBytes;
    s32 nextSpeed;
    s32 goal;
    s32 tick;
    s32 i;
    u8 *partner;
    struct ActorBody *hero;
    struct ActorBody *child;
    s32 fromX;
    s32 fromY;
    s32 fromZ;
    s32 toX;
    s32 toY;
    s32 toZ;
    s32 dot;

    step = gStepSpeedTable[(s16)body->speed];
    startBytes = &gPairStartByte;
    nextSpeed = (s16)body->speed + 1;
    goal = startBytes[nextSpeed] << 8;
    tick = body->tick + step;
    if ((goal - tick) * step <= 0)
    {
        tick = goal;
        goal = 0x10000;
    }
    body->tick = tick;
    arrange_child_nodes(body);
    for (i = HERO_SLOT_A; i <= HERO_SLOT_B; i++)
    {
        partner = gWorld->partners[i];
        hero = (struct ActorBody *)(partner + 8);
        if (HERO_ON_FIELD(hero->mode))
        {
            if ((hero->mode & 0x38) == 0 && hero->targetZ <= 0xC00)
            {
                fromX = body->targetX;
                fromY = body->targetY;
                fromZ = body->targetZ;
                offset_three_words(gWorld->focus24C, &fromX, &fromY, &fromZ, 0);
                toX = hero->targetX;
                toY = hero->targetY - 0x1400;
                toZ = 0;
                offset_three_words(gWorld->focus24C, &toX, &toY, &toZ, 0);
                dot = ((toX - fromX) * (gSineTable[(tick / 0x100) & 0xFF] / 0x40)
                       + (toY - fromY) * (gCosineTable[(tick / 0x100) & 0xFF] / 0x40)) / 0x2000;
                if (dot * dot <= 0xFFF)
                    partner_link_update(body, hero, 0xFF);
            }
        }
    }
    if (goal == 0x10000)
    {
        body->speed++;
        if ((s16)body->speed <= 4)
        {
            body->state = countdown_then_next_state;
            body->wait = gPairCountTable[(s16)body->speed];
            if ((s16)body->wait > 0)
                body->wait--;
            else
                body->state = approach_heroes_step;
        }
        else
        {
            body->data->flag113 = 0;
            sprite_set_action(body, 2, 0, 0);
            ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
            child = body->child;
            sprite_set_action(child, 2, 0, 0);
            ((struct SpriteFlagBits *)&child->sprite->flags)->mode = 1;
            body->state = arrange_child_or_remove;
        }
    }
}

/* Spreads the body's child part nodes out from the target point along a direction
 * given by body->tick (a 0x100-per-turn angle). Node i sits (2i+1) steps further out
 * than the last, so the parts fan out evenly on one line. */
void arrange_child_nodes(struct ActorBody *body)
{
    s32 angle;
    struct ActorBody *child;
    struct PartNode *node;
    s16 *cosTable;
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 step;

    angle = body->tick;
    child = body->child;
    child->sprite->unkC = angle;
    baseX = body->targetX;
    baseY = body->targetY;
    baseZ = body->targetZ;
    cosTable = gCosineTable;
    dx = -(cosTable[(angle / 0x100) & 0xFF] / 0x40) * 320;
    dy = (gSineTable[(angle / 0x100) & 0xFF] / 0x40) * 320;
    dz = 0;
    for (node = (struct PartNode *)&child->parts, step = 1; node != NULL; node = node->next, step += 2)
    {
        node->x = baseX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * step, 0x18);
        node->y = baseY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * step, 0x18);
        node->z = baseZ + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dz * step, 0x18);
    }
}

/* Lays out the child's parts for this step. Once the child's sprite animation has finished
 * (ACTOR_SPRITE_ANIM_DONE), stops song 0xD2 and releases the child and this body. */
void arrange_child_or_remove(struct ActorBody *body)
{
    arrange_child_nodes(body);
    if (body->child->sprite->flags & ACTOR_SPRITE_ANIM_DONE)
    {
        sound_stop_song(0xD2);
        obj_release(body->child);
        obj_release(body);
    }
}

/* Wait state of the approach: counts body->wait down one frame at a time, and once it has run out
 * switches the body to approach_heroes_step. */
void countdown_then_next_state(struct ActorBody *body)
{
    u16 frames = body->wait;

    if ((s16)body->wait > 0)
    {
        body->wait = frames - 1;
    }
    else
    {
        body->state = approach_heroes_step;
    }
}

