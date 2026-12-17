#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/model_ctx.h"
#include "struct/actor_part.h"
#include "struct/half_bit0.h"
#include "struct/trail_node.h"
#include "struct/body_flag_bits.h"
#include "struct/sprite_bit4.h"
#include "struct/world.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/companion_hero_seek.h"
#include "actor/companion_hop.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_parts.h"
#include "hero/focus_follow.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "hero/hero_inline.h"
#include "struct/actor.h"

struct Actor;

/* A sprite attached to a body (kept in its unkA8), drawn at the body's sprite position. */
struct PoseTimer
{
    u16 unk0;                   /* screen x */
    u16 unk2;                   /* screen y */
    u8 filler4[0x0E - 0x04];
    u16 unkE;                   /* draw order, like HeroSprite.unkE */
};

/* HeroSprite.flags: the current animation has ended */
#define POSE_FLAG_ANIM_END 8

/* HeroSprite.unkE: a sprite's draw order; SPRITE_ORDER_DEFAULT unless placed against another. */
#define SPRITE_ORDER_DEFAULT 0x400

/* Actor.flags bit: state_stack_advance_progress has reached the end (progress > 0x3FFF) */
#define BODY_FLAG_PROGRESS_DONE 0x20
#define PROGRESS_FULL 0x4000

struct ModeByte
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

/* Actor.flags77 bits, read through the body pointer */
struct StyleBits
{
    u8 filler0[0x77];
    u8 low : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct LinkBits11
{
    u8 filler0[0x11];
    u8 lo2 : 2;
    u8 mode : 2;
    u8 hi : 4;
};

struct Actor;

typedef void (*BodyFunc)(struct Actor *);

u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
extern u16 gUnk_0200004A; /* WINOUT shadow in EWRAM (REG_BUF_WINOUT) */
extern u16 gUnk_02000052; /* BLDALPHA shadow in EWRAM (REG_BUF_BLDALPHA) */
extern const u16 gActionCodes[];
extern u32 gPoseTable[];

extern struct ModelCtx *gModelCtx;
extern u8 *gWorkBuf;
extern u8 gUnk_02000460[];

struct Hero;

struct Hero
{
    u8 filler0[0x08];
    struct Actor body;
};

extern struct World *gWorld;

/* Once the sprite's animation flag (bit 3) is set: switches to action 0xB, spawns effect 0xD5F at
   the target and a trail child up and to the left of it that gets the body's partner and 19
   sprite parts and follows the partner (trail_follow_partner). The body goes on to
   begin_tile_update, and sound 0x8C plays. */
void spawn_trail_part(struct Actor *body)
{
    struct Actor *trail;
    void **node;
    void *head;
    s32 i;

    if (body->sprite->flags.byte & 0x8) {
        sprite_set_action((struct SpriteObj *)body, 0xB, 0, 0);
        effect_spawn_at(0xD5F, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        trail = (struct Actor *)obj_spawn((struct PoolObj *)body->part, 0, body->baseX / 0x100 - 0x14, body->baseY / 0x100 - 8,
                          body->baseZ / 0x100, 1, 1);
        body->child = trail;
        trail->param9C = 0;
        trail->anim = (const u8 *)(u32)body->anim;
        trail->owner = body->owner;
        trail->targetX = trail->posX;
        trail->targetY = trail->posY;
        trail->dx = 0;
        for (i = 0; i < 19; i++)
        {
            node = (void **)sprite_node_alloc(trail->baseX, trail->baseY, trail->baseZ);
            head = (void **)trail->nodes;
            *node = head;
            trail->nodes = (struct SpriteNode *)node;
        }
        trail->state = (void (*)(struct Actor *))trail_follow_partner;
        body->state = (void (*)(struct Actor *))begin_tile_update;
        set_slot_value(0x8C, -1); /* plays sound 0x8C */
    }
}

/* One frame of a trail's orbit around its start point: the radius (unk9C, 8.8) grows by its speed
   (unkAE, +0x14 a frame), and the trail nodes are laid out on an ellipse around the start, trimmed
   where a node's y reaches 0x4000. The body links to its partner (or the partner's active candidate)
   when the radius reaches the partner's distance, and is released once the radius passes 0xC7. */
void trail_follow_partner(struct Actor *body)
{
    struct TrailNode *node;
    struct TrailNode *prev;
    struct Actor *partner;
    struct Hero *cand;
    s32 *centerX;
    s32 *centerY;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *radiusSpeed;

    radiusSpeed = (u16 *)&body->dx;
    *radiusSpeed += 0x14;
    body->param9C += body->dx;
    radius = body->param9C / 0x100;
    node = (struct TrailNode *)&body->nodes;
    prev = node;
    centerX = &body->targetX;
    centerY = &body->targetY;
    i = 0;
    while (node != 0)
    {
        angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i * 0x60, 0x14) + 0x50;
        node->x = body->targetX + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = *centerY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = (struct TrailNode *)sprite_node_release((struct SpriteNode *)node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = body->owner;
    dxp = (partner->baseX - *centerX) / 0x100;
    dyp = (partner->baseY - *centerY) / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF
        && (partner->mode & 0x80) == 0)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    cand = (struct Hero *)active_candidate((struct Rec *)partner->part);
    if (cand != 0)
    {
        partner = &cand->body;
        dxp = (partner->baseX - *centerX) / 0x100;
        dyp = (partner->baseY - *centerY) / 0x100;
        dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF
            && (cand->body.mode & 0x80) == 0)
        {
            partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        sound_stop_song(0x8C);
        obj_release((struct PoolObj *)body);
    }
}

/* Starts the tile update: restores OBJ palette 15 from the copy saved in gWorkBuf + 0x3CD0, saves the
 * model context's palette-owner mask (unk2A) in unk28 and sets every owner bit, starts update_layer_tiles
 * to put them back when the owner's trail ends, and moves the body on to update_pose_if_shown. */
void begin_tile_update(struct Actor *body)
{
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gUnk_02000460, gWorkBuf + 0x3CD0, 0x20);
    gModelCtx->unk28 = gModelCtx->unk2A;
    gModelCtx->unk2A |= 0xFFFF;
    task_create_list_48(update_layer_tiles, body);
    body->state = (void (*)(struct Actor *))update_pose_if_shown;
}

/* Saves the hero's current state as its sub-state, then looks up the part. If nothing is found, the hero waits in
   run_sub_state, which keeps running the saved sub-state until the state changes. Returns the lookup result. */
u32 lookup_part_or_wait(struct Actor *body, struct Actor *arg1, u32 arg2)
{
    u32 found;

    body->savedState = (void (*)(struct Actor *))(BodyFunc)body->state;
    found = lookup_part(body, arg1, arg2);
    if (found == 0)
        body->state = (void (*)(struct Actor *))run_sub_state;
    return found;
}

/* Step that moves the hero body on to start_anim6_then_effect (sprite action 6, then its effect). Returns 1 (step done). */
u32 unknown_part_steps_0809a7dc(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))start_anim6_then_effect;
    return 1;
}

/* Hero step: switches the body to start_approach_anim2, which starts the approach animation (action 2) and then hands over to approach_partner; returns 1 (step done). */
u32 sub_0809A7E8(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))start_approach_anim2;
    return 1;
}

/* Entry step: moves the hero into reset_anim2_then_9c85, which plays sprite action 2 and resets the counter. */
u32 sub_0809A7F4(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))reset_anim2_then_9c85;
    return 1;
}

/* Hero step: once the hero's sprite has finished its animation (flag 8), the hero arrives. */
void update_pose_if_shown(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
        on_arrive(body);
}

/* Plays sprite action 6 on the body, then waits in effect_0d26_then_wait until the sprite is shown and spawns effect 0xD26. */
void start_anim6_then_effect(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 6, 0, 0);
    body->state = (void (*)(struct Actor *))effect_0d26_then_wait;
}

/* Starts approach_partner: plays action 2, resets the step counter and takes the body's current target
 * as the start of the walk. */
void start_approach_anim2(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 2, 0, 0);
    body->timer = 0;
    body->targetX = body->baseX;
    body->targetY = body->baseY;
    body->state = (void (*)(struct Actor *))approach_partner;
}

/* Runs the body's sub-state once a frame. When the body's state changes during that call, the new
   state becomes the sub-state and this function stays as the state. When the sprite's unk21 runs
   out, plays action 5 and hands control to the sub-state. */
void run_sub_state(struct Actor *body)
{
    BodyFunc prevState = (BodyFunc)body->state;

    if ((BodyFunc)body->savedState != 0)
        ((BodyFunc)body->savedState)(body);
    if (prevState != (BodyFunc)body->state)
    {
        body->savedState = (void (*)(struct Actor *))(BodyFunc)body->state;
        body->state = (void (*)(struct Actor *))run_sub_state;
    }
    if (body->sprite->anim == 0)
    {
        sprite_set_action((struct SpriteObj *)body, 5, 0, 0);
        body->state = (void (*)(struct Actor *))(BodyFunc)body->savedState;
    }
}

/* Starts the approach animation (sprite action 2): the counter restarts, the start position is set
   to the target, and the state moves on to focus_follow_step_toward_partner. Same as start_approach_anim2. */
void reset_anim2_then_9c85(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 2, 0, 0);
    body->timer = 0;
    body->targetX = body->baseX;
    body->targetY = body->baseY;
    body->state = (void (*)(struct Actor *))focus_follow_step_toward_partner;
}

/* Once the sprite's flag 8 is set: plays action 7, spawns effect 0xD26 at the body's target position and waits in anim8_when_shown. */
void effect_0d26_then_wait(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
        effect_spawn_at(0xD26, body->baseX / 0x100, body->baseY / 0x100,
                        body->baseZ / 0x100, body);
        body->state = (void (*)(struct Actor *))anim8_when_shown;
    }
}

/* Waits until the body's sprite shows its pose (flag 8), then plays action 8 and moves on to
   anim9_when_shown. */
void anim8_when_shown(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 8, 0, 0);
        body->state = (void (*)(struct Actor *))anim9_when_shown;
    }
}

/* Once the sprite's flag 8 is set (shown): plays action 9 and waits in anim10_when_shown. */
void anim9_when_shown(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 9, 0, 0);
        body->state = (void (*)(struct Actor *))anim10_when_shown;
    }
}

/* Once the sprite has flag 8 (its animation has been shown), plays action 0xA of the launch
 * sequence (after anim9_when_shown) and hands over to spawn_trail_part. */
void anim10_when_shown(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0xA, 0, 0);
        body->state = (void (*)(struct Actor *))spawn_trail_part;
    }
}
