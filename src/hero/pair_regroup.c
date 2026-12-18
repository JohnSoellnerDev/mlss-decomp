/* Pair regroup after a pair action, and the partner roulette where hero A picks a partner. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/world.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/obj_flags.h"
#include "struct/cc_bits.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/sprite_mirror_byte.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_regroup.h"
#include "hero/pair_to_partner.h"
#include "system/agb_main.h"
#include "hero/world_mode.h"
#include "hero/hero_inline.h"
#include "hero/body_steps.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "structs.h"
#include "gfx/sprite_list.h"
#include "hero.h"
#include "hero/body_speed.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

extern struct Sys gSys;

#define KEY_A 1
#define KEY_B 2

extern struct World *gWorld;

// World.flags: slow everything down while a timed press is due.
#define WORLD_SLOW_TIMING 8

// Actor.flags: the hero's motion has finished.
#define HERO_MOTION_DONE 0x20

// The top four bits of HeroWork.timing hold the result of a timed button press.
#define TIMING_PENDING 0
#define TIMING_MISSED  1
#define TIMING_HIT     2
#define TIMING_RESULT(timer) (((timer) >> 12) & 0xF)
#define WITH_TIMING_RESULT(timer, result) (((timer) & 0xFFF) | ((result) << 12))

// Actor.progress at which a jump lands.
#define STEP_LANDING 0x4000

// HeroSprite.flags: the current animation has finished.
#define HERO_SPRITE_ANIM_DONE 8

// Actor.mode: the hero is in play (bits 1-2 are 1 or 2).
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)


/* Step 16 of hero A, once hero B is idle: if A is in one of its two walking modes (mode & 6 is 2 or 4)
   it restarts its move at rate 0x4000 / 0x10 from progress 0 and clears its active flag; then this body
   moves on to hero_a_active_anims. */
void hero_a_step_16_b_idle(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    if ((void (*)(struct Actor *))body_b->state == 0)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_active_anims;
    }
}

// Steps hero A's motion; once it has finished, plays sound slot 0x65 and starts each hero in play
// on action 0 (A: 0x2032, B: 0x2061) with sprite mode 1, then goes on to hero_b_place_from_a.
void hero_a_active_anims(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    state_stack_advance_progress(body_a);
    if ((hero_a->body.flags & HERO_MOTION_DONE) != 0)
    {
        set_slot_value(0x65, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2032, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_b_place_from_a;
    }
}

// Once hero B's animation ends: if B is in play, it moves (speed 0x200) to 12 px right of hero A's
// target (A's sprite offsets added); then B's timed-press result is cleared and the body goes on
// to hero_b_step_end_d354.
void hero_b_place_from_a(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 x;
    s32 y;
    s32 z;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            x = body_a->baseX / 0x100 + body_a->ofsX + 0xC;
            y = body_a->baseY / 0x100 + body_a->ofsY;
            z = body_a->baseZ / 0x100;
            place_targets(body_b, x, y, z, -1);
            set_motion_start(body_b, 0x200);
        }
        HERO_WORK(body_b)->timing = WITH_TIMING_RESULT(HERO_WORK(body_b)->timing, TIMING_PENDING);
        body->state = (void (*)(struct Actor *))hero_b_step_end_d354;
    }
}

/* Slow frame values for the three body chains, 6 for every listed sprite. */
static inline void frames_slow(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    struct Actor *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 6;
        p = p->next;
    }
}

/* Full frame values for the three body chains, 0x10 for every listed sprite. */
static inline void frames_full(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    struct Actor *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 0x10;
        p = p->next;
    }
}

/* Hero B's jump with a timed press of A: seven frames before the landing the game slows down
   (with WORLD_SLOW_TIMING) and the prompt appears; from six frames before to four after it the
   A icon shows over hero A and A is a hit. Any press outside that window, B, or no press at all
   is a miss. A hit regroups the pair at the landing; after a miss hero B moves on to the
   tracked object. */
void hero_b_step_end_d354(struct Actor *body)
{
    struct Actor *body_a;
    struct Actor *body_b;
    struct Actor *partner;
    s32 windowEnd;
    s32 landing;
    s32 rate;
    s32 promptStart;
    s32 windowStart;
    void (*next)(struct Actor *);

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    windowEnd = STEP_LANDING;
    landing = STEP_LANDING;
    step_motion(body_b);
    rate = body_b->motionStart;
    promptStart = windowEnd + rate * -7;
    windowStart = windowEnd - (((rate << 1) + rate) << 1);
    windowEnd += rate << 2;

    if (body_b->progress < windowEnd)
    {
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }

    if (TIMING_RESULT(HERO_WORK(body_b)->timing) != TIMING_PENDING)
        goto judged;

    if (step_reached(body_b, promptStart))
    {
        if ((gWorld->flagsC.byte & WORLD_SLOW_TIMING) != 0)
            frames_slow(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, windowStart, windowEnd))
    {
        set_body_part((struct SpriteObj *)body_a, 1, 0, -0x28, 2);
        if ((gSys.keys[1].pressed & KEY_A) != 0)
        {
            body_set_pose(3, body_a, 0x18, -0x18);
            HERO_WORK(body_b)->timing = WITH_TIMING_RESULT(HERO_WORK(body_b)->timing, TIMING_HIT);
        }
    }

    if (TIMING_RESULT(HERO_WORK(body_b)->timing) != TIMING_PENDING)
        goto judged;

    /* the window has passed without a press */
    if (step_reached(body_b, windowEnd))
    {
        world_mode_set_bit4();
        HERO_WORK(body_b)->timing = WITH_TIMING_RESULT(HERO_WORK(body_b)->timing, TIMING_MISSED);
        if ((gWorld->flagsC.byte & WORLD_SLOW_TIMING) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        goto judged;
    }

    if (body_b->progress > windowEnd)
        goto judged;

    /* a press too early, or B */
    if ((gSys.keys[1].pressed & KEY_A) == 0)
        if ((gSys.keys[1].pressed & (KEY_A | KEY_B)) == 0)
            goto judged;

    world_mode_set_bit4();
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto judged;

    HERO_WORK(body_b)->timing = WITH_TIMING_RESULT(HERO_WORK(body_b)->timing, TIMING_MISSED);
    if ((gWorld->flagsC.byte & WORLD_SLOW_TIMING) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_a);
    body_set_pose(6, body_a, 0x18, -0x18);

judged:
    {
        s32 result = TIMING_RESULT(HERO_WORK(body_b)->timing);
        if (result != TIMING_PENDING && step_in_window(body_b, landing, windowEnd) && result > TIMING_MISSED)
        {
            HERO_WORK(body_b)->timing &= 0xFFF;
            next = pair_regroup;
            body->state = (void (*)(struct Actor *))next;
            next(body);
            return;
        }
    }

    if ((body_b->flags & HERO_MOTION_DONE) == 0)
        return;

    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 6, 0x2032, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 7, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_follow_tracked_object;
}

/* Waits for hero B's animation to finish, then moves B 16 px left, starts animation 0x2061 on it and sends
   it toward 24 px left of the tracked object's last position (at its sprite's y offset, 40 px up), then
   continues in hero_b_enter_side. */
void hero_b_follow_tracked_object(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 x;
    s32 y;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        s32 moved = body_b->posX - 0x1000;
        body_b->posX = moved;
        body_b->baseX = moved;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 8, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            s32 spriteOfsY = body_b->sprite->y;
            x = (s16)obj_last_x(tracked_obj()) - 0x18;
            y = (s16)obj_last_y(tracked_obj()) + spriteOfsY;
            place_targets(body_b, x, y, 0, -1);
            { u16 height = 0x28; body_b->arcHeight = height; }
            set_motion_offsets(body_b, 0x600);
        }
        body->state = (void (*)(struct Actor *))hero_b_enter_side;
    }
}


/*
 * Starts hero B's move at its target (body->partner). A target more than 45 px to B's left is out
 * of reach: B only steps 30 px left of its own point (place = 1). Otherwise B moves to the target's
 * point (place = 0). The motion (height 0x28, offsets 0x600) only starts when B stands on the field
 * (mode 2 or 4). Then hero_b_join_partner waits for it.
 */
void hero_b_place_beside_partner(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *target = body->owner;

    if ((target->posX - body_b->posX) / 0x10 < -0x2D0)
    {
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            place_targets(body_b, body_b->baseX / 0x100 + body_b->ofsX - 0x1E,
                          body_b->baseY / 0x100 + body_b->ofsY, 0, -1);
            {
                u16 height = 0x28;
                hero_b->body.arcHeight = height;
            }
            set_motion_offsets(body_b, 0x600);
        }
        body_b->param9C = 1;
    }
    else
    {
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            place_targets(body_b, target->baseX / 0x100 + target->ofsX,
                          target->baseY / 0x100 + target->ofsY,
                          target->baseZ / 0x100 + target->ofsZ, -1);
            {
                u16 height = 0x28;
                hero_b->body.arcHeight = height;
            }
            set_motion_offsets(body_b, 0x600);
        }
        body_b->param9C = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_join_partner;
}

/*
 * Hero B's state while it moves at its target (body->partner), set up by
 * hero_b_place_beside_partner. Once B's motion is done (flag 0x20): if the target was out of reach
 * (place != 0), effect 0x2FF9 and a retry (when this body stands on the field); otherwise B hits:
 * resolve_contact_action applies the attack, a target that survives (hp left, or flags111 bit 1)
 * gets effect 0x6E3, and B bounces off (action 0x2005, mirrored) into hero_b_set_fall_timers.
 */
void hero_b_join_partner(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *target = body->owner;
    struct ActorPart *targetData;
    u32 result;

    step_motion(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if (body_b->param9C != 0)
        {
            effect_spawn_at(0x2FF9, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
            set_slot_value(0x30, -1);
            if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
            {
                body->state = (void (*)(struct Actor *))hero_b_place_beside_partner;
            }
        }
        else
        {
            set_slot_value(0x63, -1);
            ((struct HeroCcBits *)&hero_b->body.cc)->low = 0;
            body_b->scale = 0x100;
            result = resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)target, 0, 0, 0x040210A8);
            body_b->count = body_b->count + 1;
            if (result == 1)
            {
                obj_slot_update(body_b);
            }
            else
            {
                targetData = target->part;
                if (targetData->hp > 0 || (targetData->unk111 & 2) != 0)
                {
                    s32 x = target->baseX / 0x100 + target->ofsX;
                    s32 y = target->baseY / 0x100 + target->ofsY;
                    s32 z = target->baseZ / 0x100 + target->ofsZ;
                    effect_spawn_at(0x6E3, x, y, z, target);
                }
                if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
                {
                    sprite_set_action((struct SpriteObj *)body_b, 0, 0x2005, 0);
                    body_b->sprite->flags.bits.mode = 1;
                }
                ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 1;
                body->state = (void (*)(struct Actor *))hero_b_set_fall_timers;
            }
        }
    }
}

/* Hero B bounces back off its target, set up by hero_b_set_fall_timers (both speeds 4 px):
   each frame its x speed shrinks to 0xDE/0x100 of itself and gravity takes 0.5 px off its upward
   speed. Once it has sunk 4 px below the ground it lands: sound 0x47, height and speeds cleared,
   the motion rate reset (when B stands on the field, mode 2 or 4), and the pair action goes on to
   pair_finish_and_rebuild. */
void hero_b_fall_and_land(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 slowed;

    slowed = (s16)HERO_WORK(body_b)->timing * 0xDE;
    if (slowed < 0)
        slowed += 0xFF;
    HERO_WORK(body_b)->timing = slowed >> 8;
    body_b->dh -= 0x80;
    body_b->posX += (s16)HERO_WORK(body_b)->timing;
    body_b->posZ += (s16)body_b->dh;
    if (body_b->posZ <= -0x400)
    {
        set_slot_value(0x47, -1);
        HERO_WORK(body_b)->timing = 0;
        body_b->dh = 0;
        body_b->posZ = 0;
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))pair_finish_and_rebuild;
    }
}

// Last state of the pair action, after hero B has fallen and landed: once B's motion is done
// (flag 0x20), each hero that stands on the field (mode 2 or 4), B first, walks back to its own
// target position, plays the standing action (animation 0x2002 without a pose, else 0x204F)
// facing along its span (mirrored when span.a >= span.b), and leaves the pair action through
// enter_finish_rebuild.
void pair_finish_and_rebuild(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Sprite *sprite;
    struct HeroSpan *span;

    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        body_b->posZ = 0;
        set_slot_value(0x53, -1);

        // Hero B.
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            place_targets(body_b, body_b->part->targetX / 0x100, body_b->part->targetY / 0x100,
                          body_b->part->targetH / 0x100, -1);
            set_motion_start(body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_b)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = 0;
            enter_finish_rebuild(body_b);
        }

        // Hero A.
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            place_targets(body_a, body_a->part->targetX / 0x100, body_a->part->targetY / 0x100,
                          body_a->part->targetH / 0x100, -1);
            set_motion_start(body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_a)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_a->sprite->flags.bits.mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild(body_a);
        }
    }
}

struct HeroLowFlagBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 unk3 : 5;
};
struct Sprite *find_lowest_order_pose(struct Actor *obj);

static inline void copy_pose_offsets(struct Actor *src, struct Actor *dst)
{
    dst->posX = src->posX + (((s8 *)src->part->ext)[4] << 8);
    dst->posY = src->posY + (((s8 *)src->part->ext)[5] << 8);
    dst->posZ = src->posZ + (((s8 *)src->part->ext)[6] << 8) - 0xC00;
}

/* Regroups the heroes after a pair action: puts hero B where hero A's target is, resets the frame of every
 * hero in the chain and of every linked object, rebuilds the place order of the party slots, and starts
 * the pair's action on hero A. */
void pair_regroup(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    struct Actor *node;
    struct WorldLink *entry;
    struct Actor *spawned;
    struct Actor *slot;
    u32 last_place;
    u32 place;
    s32 mode;

    effect_spawn_at(0x2FBA, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100 + 8, body_a);
    body_b->posX = body_a->baseX;
    body_b->posY = body_a->baseY;
    body_b->posZ = body_a->baseZ;
    body_b->drawDepth = body_a->drawDepth - 1;
    if (gWorld->flagsC.byte & 8)
    {
        for (node = body_a; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = body_b; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = partner; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (entry = (struct WorldLink *)gWorld->layers; entry != NULL; entry = entry->next)
        {
            if (entry->obj != NULL)
                ((struct ObjFlags *)entry->obj)->flags = 0x10;
        }
    }
    else
    {
        for (node = body_a; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = body_b; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = partner; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (entry = (struct WorldLink *)gWorld->layers; entry != NULL; entry = entry->next)
        {
            if (entry->obj != NULL)
                ((struct ObjFlags *)entry->obj)->flags = 0x10;
        }
    }
    spawned = (struct Actor *)obj_spawn_linked((struct PoolObj *)body_a, 0, (struct PoolObj *)0);
    ((struct HeroLowFlagBits *)&spawned->flags)->bit0 = 1;
    ((struct HeroLowFlagBits *)&spawned->flags)->bit2 = 1;
    last_place = partner->part->counter;
    place = last_place;
    body_a->param9C = last_place;
    body_a->paramA0 = 0;
    for (;;)
    {
        if (++place == 6)
            place = 0;
        if (place == partner->part->counter)
            break;
        slot = &gWorld->slots[place]->body;
        slot->param9C = -2;
        if ((slot->mode & 6) == 4 && !(slot->part->flags110 & 0x20))
        {
            gWorld->slots[last_place]->body.param9C = place;
            last_place = place;
            body_a->paramA0++;
        }
    }
    gWorld->slots[last_place]->body.param9C = -1;
    set_slot_value(0x116, -1);
    mode = body_a->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 2, 0x2032, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    mode = body_b->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 2, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 0;
    }
    body_b->param9C = body_a->param9C;
    body_b->paramA0 = 1;
    body_b->paramA4 = 1;
    body_b->paramA8 = 0x1400;
    body_a->owner = (&gWorld->slots[body_b->param9C]->body);
    copy_pose_offsets(body_a->owner, body_a->child);
    sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 0 : 2, 0x2093, 0);
    (body_a->child)->sprite->unkE = find_lowest_order_pose(body_a->child)->unkE - 2;
    body->state = (void (*)(struct Actor *))pair_action_a_start;
}

/*
 * First, slowest round of the partner roulette: the cursor blinks from slot to
 * slot (30 frames dark, 20 lit). Letting go of A stops it (on the lit slot, or a
 * miss when it's dark); after two laps both heroes take their next pose and the
 * faster round, pair_action_a_hold, takes over.
 */
void pair_action_a_start(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 remaining;
    s32 next_remaining;
    s32 *cursor_timer;
    s32 mode;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        if ((u32)body_b->paramA4 != 0)
        {
            body_set_pose(6, body_a, 0x16, -0x28);
            mode = body->mode & 6;
            if (mode == 2 || mode == 4)
                body->state = (void (*)(struct Actor *))pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, body_a, 0x16, -0x28);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
            body->state = (void (*)(struct Actor *))pair_action_b_follow_partner;
        return;
    }

    cursor_timer = &hero_b->body.paramA8;
    remaining = *cursor_timer;
    next_remaining = (gWorld->flagsC.byte & 8) ? remaining - 0xCC : remaining - 0x100;
    *cursor_timer = next_remaining;
    if (body_b->paramA8 > 0)
        return;

    /* blink off */
    if ((u32)body_b->paramA4 != 0)
    {
        body_b->paramA4 = 0;
        body_b->paramA8 = 0x1E00;
        sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 1 : 3, 0x2093, 0);
        return;
    }

    /* blink on, over the next slot of the ring (-1 ends a lap) */
    body_b->paramA4 = 1;
    body_b->paramA8 = 0x1400;
    sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 0 : 2, 0x2093, 0);
    body_b->param9C = gWorld->slots[body_b->param9C]->body.param9C;
    if (body_b->param9C == -1)
    {
        body_b->paramA0--;
        body_b->param9C = body_a->param9C;
    }
    body_a->owner = (&gWorld->slots[body_b->param9C]->body);
    copy_pose_offsets(body_a->owner, body_a->child);
    (body_a->child)->sprite->unkE = find_lowest_order_pose(body_a->child)->unkE - 2;
    if (body_b->paramA0 > 0)
        return;

    /* out of laps: next pose for both heroes, then the faster round */
    set_slot_value(0x116, -1);
    mode = body_a->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 3, 0x2032, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    mode = body_b->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 3, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 0;
    }
    body_b->paramA0 = 2;
    body_b->paramA8 = 0xF00;
    body->state = (void (*)(struct Actor *))pair_action_a_hold;
}

/* Pair action while hero A is the leader: releasing A drops both heroes into their poses and
   hands the body to the next pair state. While A is held, hero B's countdown timer runs down;
   each time it expires, B toggles between waiting and stepping to the next partner slot, and
   once B's counter runs out both heroes take their poses and the body moves to pair_action_pick_partner. */
void pair_action_a_hold(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 timer;
    s32 next_timer;
    s32 *cursor_timer;
    s32 mode;
    s8 pose_kind;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        if ((u32)body_b->paramA4 != 0)
        {
            body_set_pose(6, body_a, 0x16, -0x28);
            mode = body->mode & 6;
            if (mode == 2 || mode == 4)
                body->state = (void (*)(struct Actor *))pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, body_a, 0x16, -0x28);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
            body->state = (void (*)(struct Actor *))hero_b_to_partner_slow;
        return;
    }

    cursor_timer = &hero_b->body.paramA8;
    timer = *cursor_timer;
    next_timer = (gWorld->flagsC.byte & 8) ? timer - 0xCC : timer - 0x100;
    *cursor_timer = next_timer;
    if (body_b->paramA8 > 0)
        return;

    if ((u32)body_b->paramA4 != 0)
    {
        body_b->paramA4 = 0;
        body_b->paramA8 = 0x1400;
        sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 1 : 3, 0x2093, 0);
        return;
    }

    body_b->paramA4 = 1;
    body_b->paramA8 = 0xF00;
    sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 0 : 2, 0x2093, 0);
    body_b->param9C = gWorld->slots[body_b->param9C]->body.param9C;
    if (body_b->param9C == -1)
    {
        body_b->paramA0--;
        body_b->param9C = body_a->param9C;
    }
    body_a->owner = (&gWorld->slots[body_b->param9C]->body);
    copy_pose_offsets(body_a->owner, body_a->child);
    (body_a->child)->sprite->unkE = find_lowest_order_pose(body_a->child)->unkE - 2;
    if (body_b->paramA0 > 0)
        return;

    set_slot_value(0x116, -1);
    pose_kind = body_a->mode & 6;
    if (pose_kind == 2 || pose_kind == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 4, 0x2032, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    pose_kind = body_b->mode & 6;
    if (pose_kind == 2 || pose_kind == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 4, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 0;
    }
    body_a->drawDepth = body_b->drawDepth - 1;
    body_b->paramA0 = 5;
    body_b->paramA8 = 0x700;
    body->state = (void (*)(struct Actor *))pair_action_pick_partner;
}

/*
 * Last, slowest round of the partner roulette: the cursor blinks from slot to
 * slot. Letting go of A stops it (on the lit slot, or a miss when it's dark);
 * if A is held through every lap, a random occupied slot becomes the partner.
 */
void pair_action_pick_partner(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 remaining;
    s32 next_remaining;
    s32 *cursor_timer;
    s32 mode;
    s32 occupied;
    s32 i;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        if ((u32)body_b->paramA4 != 0)
        {
            body_set_pose(6, body_a, 0x16, -0x28);
            mode = body->mode & 6;
            if (mode == 2 || mode == 4)
                body->state = (void (*)(struct Actor *))pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, body_a, 0x16, -0x28);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
            body->state = (void (*)(struct Actor *))hero_b_to_partner_fast;
        return;
    }

    cursor_timer = &hero_b->body.paramA8;
    remaining = *cursor_timer;
    next_remaining = (gWorld->flagsC.byte & 8) ? remaining - 0xCC : remaining - 0x100;
    *cursor_timer = next_remaining;
    if (body_b->paramA8 > 0)
        return;

    /* blink off */
    if ((u32)body_b->paramA4 != 0)
    {
        body_b->paramA4 = 0;
        body_b->paramA8 = 0xA00;
        sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 1 : 3, 0x2093, 0);
        return;
    }

    /* blink on, over the next slot of the ring (-1 ends a lap) */
    body_b->paramA4 = 1;
    body_b->paramA8 = 0x700;
    sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 0 : 2, 0x2093, 0);
    body_b->param9C = gWorld->slots[body_b->param9C]->body.param9C;
    if (body_b->param9C == -1)
    {
        body_b->paramA0--;
        body_b->param9C = body_a->param9C;
    }
    body_a->owner = (&gWorld->slots[body_b->param9C]->body);
    copy_pose_offsets(body_a->owner, body_a->child);
    (body_a->child)->sprite->unkE = find_lowest_order_pose(body_a->child)->unkE - 2;
    if (body_b->paramA0 > 0)
        return;

    /* out of laps: pick an occupied slot at random (reservoir sampling) */
    obj_free_parts((struct SpriteObj *)body_a);
    display_flush();
    obj_release((struct PoolObj *)body_a->child);
    occupied = 0;
    for (i = 0; i < 6; i++)
    {
        struct Actor *slot = &gWorld->slots[i]->body;
        if (slot->param9C != -2)
        {
            occupied++;
            if (rand_below(occupied, mt19937_next()) == 0)
                body_a->owner = slot;
        }
    }
    body->state = (void (*)(struct Actor *))pair_action_b_follow_a;
}

/* Actor.flags bit step_motion sets when the body has reached its motion target. */
#define HERO_FLAG_MOTION_DONE 0x20




/* Softer frame values (0x66) for the three body chains, layer 6 for every listed sprite. */
static inline void frames_soft(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    struct Actor *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 6;
        p = p->next;
    }
}

/* Waits for hero A's current animation to finish, then starts the pair action: hero A's child
 * goes to action 2, hero A takes pose 5, hero B is placed 10 px right of and 6 px above hero A's
 * target, sound 0xA7 plays and hero B starts approaching its partner. */
void pair_action_b_follow_a(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (body_a->child != NULL && (body_a->child)->sprite->anim != 2)
            sprite_set_action((struct SpriteObj *)body_a->child, 2, 0, 0);
        body_b->drawDepth = body_a->drawDepth;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2032, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body_b->baseX = body_b->posX = body_a->baseX + 0xA00;
        body_b->baseY = body_b->posY = body_a->baseY;
        body_b->baseZ = body_b->posZ = body_a->baseZ + 0x600;
        set_slot_value(0xA7, -1);
        body->state = (void (*)(struct Actor *))pair_action_approach;
    }
}

/* Hero B walks toward its partner: while it is more than 45 px away, it aims 30 px closer and
 * settles; once close enough it aims at the partner itself and the pair action ends. */
void pair_action_approach(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 stepX;
    s32 stepY;
    s32 x;
    s32 y;

    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 0xC, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    /* distances in 1/16 px */
    dx = (partner->posX - body_b->posX) / 0x10;
    dy = (partner->posY - body_b->posY) / 0x10;
    dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy);
    if (dist > 0x2D0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            stepX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * 30, dist);
            stepY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * 30, dist);
            x = body_b->baseX / 0x100 + body_b->ofsX + stepX;
            y = body_b->baseY / 0x100 + body_b->ofsY + stepY;
            place_targets(body_b, x, y, 0, -1);
            {
                u16 height = 0x28;
                body_b->arcHeight = height;
            }
            set_motion_offsets(body_b, 0x600);
        }
    }
    else
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, partner->baseX / 0x100 + partner->ofsX,
                partner->baseY / 0x100 + partner->ofsY, 0, -1);
            {
                u16 height = 0x28;
                body_b->arcHeight = height;
            }
            set_motion_offsets(body_b, 0x600);
        }
        if (HERO_MODE_ACTIVE(body->mode))
            body->state = (void (*)(struct Actor *))hero_b_motion_end_edac;
        return;
    }
    body->state = (void (*)(struct Actor *))pair_action_settle;
}

/* One hop of hero B toward its partner: moves it along its jump, switches to the falling pose
   (action 0xB) on the frame it passes the top of the arc (step (unk98 << 14) / unk94), and to the
   landing pose (0xA) once it falls below height 0x2600. When it lands it plays sound 0x30 and
   effect 0x2FF9 there, and hands back to pair_action_approach for the next hop. */
void pair_action_settle(struct Actor *body)
{
    struct World *world = gWorld;
    struct ActorPart *hero_b = world->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    u32 at_peak;
    register s32 peak_step asm("r2");
    s32 mx;
    s32 my;
    s32 progress;

    step_motion(body_b);
    mx = (s32)body_b->dhStep;
    my = (s32)body_b->ground;
    peak_step = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(my << 14, mx);
    if (HERO_WORK(body_b)->step <= peak_step)
    {
        progress = body_b->progress;
        at_peak = 1;
        if (progress >= peak_step)
            goto done;
    }
    at_peak = 0;
done:
    if (at_peak)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xB, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
    }
    if (body_b->sprite->anim == 0xB && body_b->posZ <= 0x25FF)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xA, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
    }
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x30, -1);
        effect_spawn_at(0x2FF9, body_b->posX / 0x100, body_b->posY / 0x100,
            body_b->posZ / 0x100, body_b);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xB, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body->mode))
            body->state = (void (*)(struct Actor *))pair_action_approach;
    }
}

/* Called when hero B's motion ends: re-targets the motion and sprite of both heroes, releases the contact,
 * and sends both heroes back to the finish-rebuild state. */
void hero_b_motion_end_edac(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = world->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    struct ActorPart *motion;
    register s32 ratio asm("r2");
    u32 in_range;
    s32 span_x;
    s32 span_y;
    s32 progress;
    s32 linked;
    s32 px;
    s32 py;
    s32 pz;
    s16 *span_p;

    step_motion(body_b);
    span_x = (s32)body_b->dhStep;
    span_y = (s32)body_b->ground;
    ratio = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(span_y << 14, span_x);
    if (HERO_WORK(body_b)->step <= ratio)
    {
        progress = body_b->progress;
        in_range = 1;
        if (progress >= ratio)
            goto done;
    }
    in_range = 0;
done:
    if (in_range)
    {
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xB, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
    }
    if (body_b->sprite->anim == 0xB && body_b->posZ <= 0x25FF)
    {
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xA, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
    }
    if ((body_b->flags & 0x20) == 0)
        return;
    set_slot_value(0x55, -1);
    obj_release((struct PoolObj *)body_a->child);
    ((struct CcBits *)&body_b->cc)->lo7 = 0;
    body_b->scale = 0x100;
    linked = resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040211A8);
    body_b->count++;
    if (linked == 1)
    {
        obj_slot_update(body_b);
        return;
    }
    if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
    {
        px = partner->baseX / 0x100 + partner->ofsX;
        py = partner->baseY / 0x100 + partner->ofsY;
        pz = partner->baseZ / 0x100 + partner->ofsZ;
        effect_spawn_at(0x6E3, px, py, pz, partner);
    }
    set_slot_value(0x53, -1);
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        motion = body_b->part;
        place_targets(body_b, motion->targetX / 0x100, motion->targetY / 0x100,
            motion->targetH / 0x100, -1);
        set_motion_start(body_b, 0x400);
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        if (body_b->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        ((struct SpriteMirrorByte *)&body_b->sprite->mirror)->mirror =
            (span_p = &HERO_WORK(body_b)->span.a)[0] >= span_p[1];
        body_b->sprite->flags.bits.mode = 0;
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        body_b->state = 0;
        enter_finish_rebuild(body_b);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        motion = body_a->part;
        place_targets(body_a, motion->targetX / 0x100, motion->targetY / 0x100,
            motion->targetH / 0x100, -1);
        set_motion_start(body_a, 0x400);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        ((struct SpriteMirrorByte *)&body_a->sprite->mirror)->mirror =
            (span_p = &HERO_WORK(body_a)->span.a)[0] >= span_p[1];
        body_a->sprite->flags.bits.mode = 0;
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        body_a->state = 0;
        enter_finish_rebuild(body_a);
    }
}

/* Waits for hero A's sprite to finish (flags bit 3). Then plays slot 0xA7, gives A's child action 3,
 * puts hero B 10 px beside and 6 px above hero A (positions are 24.8), and walks it at speed 0x380
 * to 24 px left of / 12 px below the partner; the next state is hero_b_walk_to_partner_then_pair_af2bc. */
void pair_action_b_follow_partner(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0xA7, -1);
        if ((body_a->child)->sprite->anim != 3)
            sprite_set_action((struct SpriteObj *)body_a->child, 3, 0, 0);
        body_b->drawDepth = body_a->drawDepth;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2032, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body_b->baseX = body_b->posX = body_a->baseX + 0xA00;
        body_b->baseY = body_b->posY = body_a->baseY;
        body_b->baseZ = body_b->posZ = body_a->baseZ + 0x600;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, partner->baseX / 0x100 + partner->ofsX - 0x18,
                partner->baseY / 0x100 + partner->ofsY,
                partner->baseZ / 0x100 + partner->ofsZ - 0xC, -1);
            set_motion_start(body_b, 0x380);
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_b_walk_to_partner_then_pair_af2bc;
    }
}

/* Hero B walks toward its partner, then pairs with it: the mirror of hero_a_walk_to_partner_then_pair.
 * Each frame it steps B and draws both heroes; a key press in the window (keys & 2) sets B's timer
 * phase (1 = reached the end, 2 = key pressed). Phase 2 makes B join its partner (a partner-linked
 * flag, contact action 0x040313A8 and effect 0x2E10) and moves on to hero_b_steps. Once B is grounded
 * (flags bit 0x20) it takes the other contact action (0x040212A8, effect 0x6E3) and moves on to
 * hero_b_set_take_target_state. */
void hero_b_walk_to_partner_then_pair_af2bc(struct Actor *body)
{
    struct Actor *body_a;
    struct ActorPart *hero_b;
    struct Actor *body_b;
    struct Actor *partner;
    s32 end;
    s32 full_progress;
    s32 rate;
    s32 lead_step_10;
    s32 lead_step_8;
    s32 spawn_x;
    s32 spawn_y;
    s32 spawn_z;

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    partner = body->owner;
    end = 0x4000;
    full_progress = 0x4000;
    step_motion(body_b);
    rate = (s16)hero_b->body.motionStart;
    lead_step_10 = end - (((rate << 2) + rate) << 1);
    lead_step_8 = end - (rate << 3);

    if (body_b->progress < end)
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;

    if ((HERO_WORK(body_b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, lead_step_10))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            frames_soft(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, lead_step_8, end))
    {
        set_body_part((struct SpriteObj *)body_b, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(2, body_b, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)body_b);
            world_mode_set_bit5();
            if (!world_mode_bit2())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(body_b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, end))
    {
        world_mode_set_bit5();
        HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        goto after_zero;
    }

    if (body_b->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;

    HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_b);
    body_set_pose(6, body_b, 0x2E, 0);

after_zero:
    {
        s32 timer_mode = HERO_WORK(body_b)->timing >> 12;

        if (timer_mode != 0 && step_in_window(body_b, full_progress, end) && timer_mode == 2)
        {
            obj_release((struct PoolObj *)body_a->child);
            if (HERO_MODE_ACTIVE(body_b->mode))
            {
                sprite_set_action((struct SpriteObj *)body_b, 0xD, 0x2061, 0);
                body_b->sprite->flags.bits.mode = 1;
            }
            ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 1;
            ((struct CcBits *)&body_b->cc)->lo7 = 0;
            body_b->scale = 0x100;
            resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040313A8);
            body_b->count++;
            if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
            {
                spawn_x = partner->baseX / 0x100 + partner->ofsX;
                spawn_y = partner->baseY / 0x100 + partner->ofsY;
                spawn_z = partner->baseZ / 0x100;
                spawn_z += partner->ofsZ;
                effect_spawn_at(0x2E10, spawn_x, spawn_y, spawn_z, partner);
            }
            if (HERO_MODE_ACTIVE(body->mode))
                body->state = (void (*)(struct Actor *))hero_b_steps;
            return;
        }
    }

    if ((body_b->flags & 0x20) == 0)
        return;
    set_slot_value(0x63, -1);
    obj_release((struct PoolObj *)body_a->child);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 6, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    {
        s32 link_result;

        ((struct CcBits *)&body_b->cc)->lo7 = 0;
        body_b->scale = 0x100;
        link_result = resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040212A8);
        body_b->count++;
        if (link_result == 1)
        {
            obj_slot_update(body_b);
            return;
        }
    }
    if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
    {
        spawn_x = partner->baseX / 0x100 + partner->ofsX;
        spawn_y = partner->baseY / 0x100 + partner->ofsY;
        spawn_z = partner->baseZ / 0x100;
        spawn_z += partner->ofsZ;
        effect_spawn_at(0x6E3, spawn_x, spawn_y, spawn_z, partner);
    }
    if (HERO_MODE_ACTIVE(body->mode))
        body->state = (void (*)(struct Actor *))hero_b_set_take_target_state;
}

/* Like pair_action_b_follow_partner, at speed 0x480: once hero A's animation is done, plays sound 0xA7,
 * gives A's child action 3, puts hero B 10 px beside and 6 px above hero A (positions are 24.8), and
 * walks it to 24 px left of / 12 px below the partner; the next state is hero_b_step_threshold_fc4c. */
void hero_b_to_partner_slow(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;

    if (body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE)
    {
        set_slot_value(0xA7, -1);
        if ((body_a->child)->sprite->anim != 3)
            sprite_set_action((struct SpriteObj *)body_a->child, 3, 0, 0);
        body_b->drawDepth = body_a->drawDepth;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2032, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body_b->baseX = body_b->posX = body_a->baseX + (10 << 8);
        body_b->baseY = body_b->posY = body_a->baseY;
        body_b->baseZ = body_b->posZ = body_a->baseZ + (6 << 8);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, partner->baseX / 0x100 + partner->ofsX - 24,
                partner->baseY / 0x100 + partner->ofsY,
                partner->baseZ / 0x100 + partner->ofsZ - 12, -1);
            set_motion_start(body_b, 0x480);
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_b_step_threshold_fc4c;
    }
}

/* Hero B steps toward its partner: its progress advances, and inside the window the B key sets the top
   nibble of its timer (a pending command, low 12 bits kept). A pending command of 2 releases its child
   and links it to the partner, with a spark effect when the partner's flags allow it, then hero B moves
   on to hero_b_steps. Once its step flag (0x20) is set, the link is made the same way and hero B goes
   to hero_b_set_take_target_state. */
void hero_b_step_threshold_fc4c(struct Actor *body)
{
    struct ActorPart *hero_a;
    struct Actor *body_a;
    struct ActorPart *hero_b;
    struct Actor *body_b;
    struct Actor *partner;
    s32 step_end;
    s32 step_mid;
    s32 rate;
    s32 lead_step;
    s32 window_lo;
    s32 link_result;
    s32 spawn_x;
    s32 spawn_y;
    s32 spawn_z;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    partner = body->owner;
    step_end = 0x4000;
    step_mid = 0x4000;
    step_motion(body_b);
    rate = (s16)hero_b->body.motionStart;
    lead_step = step_end - (((rate << 2) + rate) << 1);
    window_lo = step_end - (rate << 3);

    if (body_b->progress < step_end)
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;

    if ((HERO_WORK(body_b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, lead_step))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            frames_soft(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, window_lo, step_end))
    {
        set_body_part((struct SpriteObj *)body_b, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(2, body_b, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)body_b);
            world_mode_set_bit5();
            if (!world_mode_bit2())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(body_b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, step_end))
    {
        world_mode_set_bit5();
        HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        goto after_zero;
    }

    if (body_b->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;

    HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_b);
    body_set_pose(6, body_b, 0x2E, 0);

after_zero:
    {
        s32 timer_mode = HERO_WORK(body_b)->timing >> 12;

        if (timer_mode != 0 && step_in_window(body_b, step_mid, step_end) && timer_mode == 2)
        {
            obj_release((struct PoolObj *)body_a->child);
            if (HERO_MODE_ACTIVE(body_b->mode))
            {
                sprite_set_action((struct SpriteObj *)body_b, 0xD, 0x2061, 0);
                body_b->sprite->flags.bits.mode = 1;
            }
            ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 1;
            ((struct CcBits *)&body_b->cc)->lo7 = 0;
            body_b->scale = 0x100;
            resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040315A8);
            body_b->count++;
            if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
            {
                spawn_x = partner->baseX / 0x100 + partner->ofsX;
                spawn_y = partner->baseY / 0x100 + partner->ofsY;
                spawn_z = partner->baseZ / 0x100;
                spawn_z += partner->ofsZ;
                effect_spawn_at(0x2E29, spawn_x, spawn_y, spawn_z, partner);
            }
            if (HERO_MODE_ACTIVE(body->mode))
                body->state = (void (*)(struct Actor *))hero_b_steps;
            return;
        }
    }

    if ((body_b->flags & 0x20) == 0)
        return;
    set_slot_value(0x63, -1);
    obj_release((struct PoolObj *)body_a->child);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 6, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    ((struct CcBits *)&body_b->cc)->lo7 = 0;
    body_b->scale = 0x100;
    link_result = resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040214A8);
    body_b->count++;
    if (link_result == 1)
    {
        obj_slot_update(body_b);
        return;
    }
    if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
    {
        spawn_x = partner->baseX / 0x100 + partner->ofsX;
        spawn_y = partner->baseY / 0x100 + partner->ofsY;
        spawn_z = partner->baseZ / 0x100;
        spawn_z += partner->ofsZ;
        effect_spawn_at(0x6F7, spawn_x, spawn_y, spawn_z, partner);
    }
    if (HERO_MODE_ACTIVE(body->mode))
        body->state = (void (*)(struct Actor *))hero_b_set_take_target_state;
}

/* Body state: once hero A's sprite animation is done (sprite flag 8), put both heroes into
 * action 5, set B 0xA to the right of and 6 above A with A's draw order, and send B quickly
 * (speed 0x600) to its partner (0x18 to the left, 12 below its offset Z); then go on with
 * hero_b_step_threshold_b05dc. */
void hero_b_to_partner_fast(struct Actor *body)
{
    struct World *world = gWorld;
    struct ActorPart *hero_a = world->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = world->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    s32 x;
    s32 y;
    s32 z;

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0xA7, -1);
        if ((body_a->child)->sprite->anim != 3)
            sprite_set_action((struct SpriteObj *)body_a->child, 3, 0, 0);
        body_b->drawDepth = body_a->drawDepth;
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2032, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        /* positions are 24.8 fixed point */
        body_b->posX = body_a->baseX + 0xA00;
        body_b->baseX = body_b->posX;
        body_b->posY = body_a->baseY;
        body_b->baseY = body_b->posY;
        body_b->posZ = body_a->baseZ + 0x600;
        body_b->baseZ = body_b->posZ;
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = partner->baseX / 0x100 + partner->ofsX - 0x18;
            y = partner->baseY / 0x100 + partner->ofsY;
            z = partner->baseZ / 0x100 + partner->ofsZ - 0xC;
            place_targets(body_b, x, y, z, -1);
            set_motion_start(body_b, 0x600);
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_b_step_threshold_b05dc;
    }
}

// Hero B's step threshold: B moves on along its step. Near the end (lead8, lead6) it frames the
// pair and shows the cursor tiles, and while B is in the lead6 window pressing A ends the pose
// (action 2) and sets the timer to 0x2000. At the end of the step, or when the pose is finished
// by a button press, the timer goes to 0x1000 and B's action 6 plays. If the timer is 2 after
// that, hero A's next object is released, B's contact is resolved and its effect spawns, and B
// goes on to hero_b_steps. Otherwise the same work runs with the other contact action and goes
// on to hero_b_set_take_target_state.
void hero_b_step_threshold_b05dc(struct Actor *body)
{
    struct ActorPart *heroA;
    struct Actor *body_a;
    struct ActorPart *heroB;
    struct Actor *body_b;
    struct Actor *partner;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead8;
    s32 lead6;
    s32 link;
    s32 x;
    s32 y;
    s32 z;

    heroA = gWorld->slots[HERO_SLOT_A];
    body_a = &heroA->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    body_b = &heroB->body;
    partner = body->owner;
    end = 0x4000;
    full = 0x4000;
    step_motion(body_b);
    rate = (s16)heroB->body.motionStart;
    lead8 = end - (rate << 3);
    lead6 = end - (((rate << 1) + rate) << 1);

    if (body_b->progress < end)
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;

    if ((HERO_WORK(body_b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, lead8))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_40(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, lead6, end))
    {
        set_body_part((struct SpriteObj *)body_b, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(2, body_b, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)body_b);
            world_mode_set_bit5();
            if (!world_mode_bit2())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(body_b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, end))
    {
        world_mode_set_bit5();
        HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        goto after_zero;
    }

    if (body_b->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;

    HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_b);
    body_set_pose(6, body_b, 0x2E, 0);

after_zero:
    {
        s32 tmode = HERO_WORK(body_b)->timing >> 12;

        if (tmode != 0 && step_in_window(body_b, full, end) && tmode == 2)
        {
            obj_release((struct PoolObj *)body_a->child);
            if (HERO_MODE_ACTIVE(body_b->mode))
            {
                sprite_set_action((struct SpriteObj *)body_b, 0xD, 0x2061, 0);
                body_b->sprite->flags.bits.mode = 1;
            }
            ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 1;
            ((struct CcBits *)&body_b->cc)->lo7 = 0;
            body_b->scale = 0x100;
            resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040317A8);
            body_b->count++;
            if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
            {
                x = partner->baseX / 0x100 + partner->ofsX;
                y = partner->baseY / 0x100 + partner->ofsY;
                z = partner->baseZ / 0x100;
                z += partner->ofsZ;
                effect_spawn_at(0x2E47, x, y, z, partner);
            }
            if (HERO_MODE_ACTIVE(body->mode))
                body->state = (void (*)(struct Actor *))hero_b_steps;
            return;
        }
    }

    if ((body_b->flags & 0x20) == 0)
        return;
    set_slot_value(0x63, -1);
    obj_release((struct PoolObj *)body_a->child);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 6, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    ((struct CcBits *)&body_b->cc)->lo7 = 0;
    body_b->scale = 0x100;
    link = resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040216A8);
    body_b->count++;
    if (link == 1)
    {
        obj_slot_update(body_b);
        return;
    }
    if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
    {
        x = partner->baseX / 0x100 + partner->ofsX;
        y = partner->baseY / 0x100 + partner->ofsY;
        z = partner->baseZ / 0x100;
        z += partner->ofsZ;
        effect_spawn_at(0x70B, x, y, z, partner);
    }
    if (HERO_MODE_ACTIVE(body->mode))
        body->state = (void (*)(struct Actor *))hero_b_set_take_target_state;
}
