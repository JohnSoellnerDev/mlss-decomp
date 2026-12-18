/* Starts the pair pose and the hero A rate and move steps that lead into the pair's sprite
 * effects. */

#include "global.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/hero_work.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "struct/hero_span.h"
#include "struct/hero_cc_bits.h"
#include "actor/actor_candidates.h"
#include "hero/pair_anim_start.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/sprite_fx.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"

extern struct World *gWorld;
extern u8 *gParty;

/* Starts the pose for both heroes of the pair: reads the pose value from the party record, gives the
   partner and both heroes the same animation, partner and frame, and resets their counters. Then it
   hands over to hero_pair_place_mirror and schedules the partner's pose task. Returns 1. */
s32 hero_pair_start_c(struct Actor *body)
{
    struct ActorPart *data;
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    const u8 *anim;
    s32 pose;
    u8 *poseRecord;
    struct World *world;
    u8 **party = &gParty;

    data = body->part;
    pose = data->slot;
    poseRecord = *party - (pose * 60 + 0x3C);
    data->damageScale = *(u16 *)(poseRecord + 0x2A);
    world = gWorld;
    heroA = &world->slots[HERO_SLOT_A]->body;
    heroB = &world->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    heroB->owner = partner;
    heroA->owner = partner;
    anim = body->anim;
    heroB->anim = (const u8 *)(void *)anim;
    heroA->anim = (const u8 *)(void *)anim;
    partner->savedState = 0;
    heroB->savedState = 0;
    heroA->savedState = 0;
    partner->motionSpeed = 0x100;
    heroB->motionSpeed = 0x100;
    heroA->motionSpeed = 0x100;
    body->state = (void (*)(struct Actor *))hero_pair_place_mirror;
    heroB->count = 0;
    heroA->count = 0;
    schedule_pose_task(partner);
    return 1;
}

extern struct Sys gSys;

/* HeroSprite.flags: the current animation has finished */
#define HERO_SPRITE_ANIM_DONE 8


/*
 * Ends a pair move: sets the world mode bits from the party flags, then, once each hero's
 * animation has ended ((mode & 6) is 2 or 4), sends hero B and hero A back to their data
 * targets (B 0x14 right and 0x10 up, A 0x14 left and 0x10 down), gives them the standing
 * pose and faces them by their span. Hero B's state is finished; this body goes on with
 * hero_a_active_anim_none.
 */
void hero_pair_place_mirror(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct ActorPart *data;
    s16 *span;

    gWorld->unk0E = 2;
    /* world mode bits 6-7 from a party flag bit at 0xA and one at 0xC */
    gWorld->mode.bits.hi2 =
        (((struct PartyByteA *)&gParty[0xA])->high6 & 1)
        + ((((u32)*(u16 *)(gParty + 0xC) << 22) >> 26) & 1) * 2;
    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    set_slot_value(0x53, -1);

    /* hero B: back to its target, standing, facing by its span, finished */
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        data = heroB->part;
        place_targets(heroB, data->targetX / 0x100 + 0x14, data->targetY / 0x100 - 0x10, data->targetH / 0x100, -1);
        set_motion_start(heroB, 0x200);
    }
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        if (heroB->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)heroB, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)heroB, 0, 0x204F, 0);
        }
        ((struct HeroMirrorBits *)&heroB->sprite->mirror)->flip = (span = &HERO_WORK(heroB)->span.a)[0] >= span[1];
        heroB->sprite->flags.bits.mode = 0;
    }
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        heroB->state = 0;
        enter_finish_rebuild(heroB);
    }

    /* hero A: back to its target, standing, facing by its span */
    if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
    {
        data = heroA->part;
        place_targets(heroA, data->targetX / 0x100 - 0x14, data->targetY / 0x100 + 0x10, data->targetH / 0x100, -1);
        set_motion_start(heroA, 0x200);
    }
    if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
    {
        if (heroA->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)heroA, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)heroA, 0, 0x204F, 0);
        }
        ((struct HeroMirrorBits *)&heroA->sprite->mirror)->flip = (span = &HERO_WORK(heroA)->span.a)[0] >= span[1];
        heroA->sprite->flags.bits.mode = 0;
    }
    body->state = (void (*)(struct Actor *))hero_a_active_anim_none;
}

/* Waits for hero B to go idle, then (if A is in one of its two walking modes, mode & 6 of 2 or 4)
   restarts A's move at rate 0x4000 / 0x10 from progress 0 and clears its active flag; this body then
   moves on to hero_a_active_anim_24. */
void hero_a_rate_wait(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *bodyA = &world->slots[HERO_SLOT_A]->body;
    struct Actor *bodyB = &world->slots[HERO_SLOT_B]->body;
    u32 bStateValue = (u32)(void (*)(struct Actor *))bodyB->state;

    if (bStateValue == 0)
    {
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            bodyA->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            bodyA->progress = bStateValue;
            ((struct HeroFlagBits *)&bodyA->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_active_anim_24;
    }
}

/*
 * Hero A state: waits for hero A's animation to finish, then (if hero A is shown, mode & 6 == 2
 * or 4) starts action 1 and a 20-frame progress run (rate 0x4000 / 20), clears the timer mode
 * and hands over to hero_a_move_ba294.
 */
void hero_a_rate_anim(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *heroA = &hero->body;

    if ((heroA->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 1, 0x2024, 0);
            heroA->sprite->flags.bits.mode = 0;
        }
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            heroA->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            heroA->progress = 0;
            ((struct HeroFlagBits *)&heroA->flags)->active = 0;
        }
        HERO_WORK(heroA)->timing &= 0xFFF;
        body->state = (void (*)(struct Actor *))hero_a_move_ba294;
    }
}

/* Hero A moves: frame and layer values when the step starts, a body part and pose for hero A on
   the A key inside the step window, the timer mode at the end of the step, then the link state or
   the animations for both heroes and an effect at hero A. */
void hero_a_move_ba294(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    s32 stepStart;
    s32 stepEnd;
    void (*nextState)(struct Actor *);

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    stepStart = 0;
    stepEnd = 0x4000;
    state_stack_advance_progress(heroA);

    if (heroA->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, stepStart))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, stepStart, stepEnd))
    {
        set_body_part((struct SpriteObj *)heroA, 1, 0, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(3, heroA, 0x16, 0);
            obj_free_parts((struct SpriteObj *)heroA);
            world_mode_set_bit4();
            if ((gWorld->mode.bits.m2 & ~1) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(heroA, heroB, partner);
                else
                    body_speed_100(heroA, heroB, partner);
                display_flush();
            }
            HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, stepEnd))
    {
        world_mode_set_bit4();
        HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroA);
        goto after_zero;
    }

    if (heroA->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;

    world_mode_set_bit4();
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto after_zero;

    HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroA);
    body_set_pose(6, heroA, 0x16, 0);

after_zero:
    {
        s32 timerMode = HERO_WORK(heroA)->timing >> 12;
        if (timerMode != 0 && step_in_window(heroA, stepStart, stepEnd) && timerMode > 1)
        {
            HERO_WORK(heroA)->timing &= 0xFFF;
            nextState = hero_pair_fx_anim_a_b;
            body->state = (void (*)(struct Actor *))nextState;
            nextState(body);
            return;
        }
    }

    if ((heroA->flags & 0x20) == 0)
        return;

    set_slot_value(0x7E, -1);
    if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroA, 9, 0x2024, 0);
        heroA->sprite->flags.bits.mode = 1;
    }
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroB, 6, 0x2062, 0);
        heroB->sprite->flags.bits.mode = 1;
    }
    effect_spawn_at(0, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, heroB);
    body->state = (void (*)(struct Actor *))hero_pair_anim_start;
}

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* Actor.flags bit set once the body's current motion has finished. */
#define HERO_FLAG_MOTION_DONE 0x20




/* Hero pair state: once hero A's animation has finished, sets slot 0xAF (set_slot_value), starts
   A's action 2 of 0x2033 and B's action 7 of 0x2062 (each only while active, sprite mode 1) and
   goes on to hero_b_sprite_fx_partner_target. */
void hero_pair_anim_start(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 2, 0x2033, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 7, 0x2062, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_b_sprite_fx_partner_target;
    }
}

/* State after hero_pair_anim_start: once hero B's animation has finished, plays sound 0x7E
   (set_slot_value), spawns effect 0 at B's feet, switches B to action 8 of 0x2062 and sends
   it towards the partner's spot (8 to its left, height 8) at speed 0x200, then goes on to
   hero_b_active_link_partner. */
void hero_b_sprite_fx_partner_target(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x7E, -1);
        /* positions are 24.8 fixed point */
        effect_spawn_at(0, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 8, 0x2062, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, partner->baseX / 0x100 + partner->ofsX - 8, partner->baseY / 0x100 + partner->ofsY, 8, -1);
            set_motion_start(body_b, 0x200);
        }
        body->state = (void (*)(struct Actor *))hero_b_active_link_partner;
    }
}

/* Moves hero B towards the partner set up by hero_b_sprite_fx_partner_target. Once the motion
   is done: slot 0x63, resets B's scale, resolves B's contact with the partner and counts it,
   spawns effect 0x6E3 at the partner (height 20) if its data has flagsF6 > 0 or flags111 bit 1,
   plays B's action 9 of 0x2062 and goes on to hero_b_sprite_place_height. */
void hero_b_active_link_partner(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;
    struct ActorPart *partnerData;
    s32 fxX;
    s32 fxY;

    step_motion(body_b);
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroCcBits *)&body_b->cc)->low = 0;
        body_b->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x0403208A);
        body_b->count++;
        partnerData = partner->part;
        if (partnerData->hp > 0 || (partnerData->unk111 & 2) != 0)
        {
            /* partner's spot, 24.8 fixed point to whole units */
            fxX = partner->baseX / 0x100 + partner->ofsX;
            fxY = partner->baseY / 0x100 + partner->ofsY;
            effect_spawn_at(0x6E3, fxX, fxY, 20, partner);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 9, 0x2062, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        body->state = (void (*)(struct Actor *))hero_b_sprite_place_height;
    }
}

/* State after hero_b_active_link_partner: once hero B's animation has finished, sends B on a hop to
   12 px left of its own spot (height its z + 4, motion 0x500), plays action 0 of 0x2005 and goes on
   to hero_b_active_fx, which waits for the landing. */
void hero_b_sprite_place_height(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            /* 24.8 fixed point to whole units */
            place_targets(body_b, body_b->baseX / 0x100 + body_b->ofsX - 0xC, body_b->baseY / 0x100 + body_b->ofsY, 0, -1);
            body_b->arcHeight = body_b->baseZ / 0x100 + 4;
            set_motion_offsets(body_b, 0x500);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2005, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_b_active_fx;
    }
}

/* Once hero B's animation has finished, sends each active hero (B first, then A) back to its home
   spot, gives it its idle pose facing along its span, and hands it to enter_finish_rebuild. */
void hero_pair_place_finish_b_sprite(void)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 flip;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            /* home position, 24.8 fixed point to whole units */
            data = body_b->part;
            place_targets(body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                flip = 0;
                span = &HERO_WORK(body_b)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_b);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->part;
            place_targets(body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                flip = 0;
                span = &HERO_WORK(body_a)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_a);
        }
    }
}

/* Hero pair state: hero A (while active) plays action 2 with animation 0x2024 and hero B action 1
   with 0x2062, both in sprite mode 1; spawns effect 0x2FE6 owned by hero B at hero A's position
   moved 24 px in x and height, then goes on with hero_a_wait_visible_anim_24. */
void hero_pair_fx_anim_a_b(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;

    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 2, 0x2024, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 1, 0x2062, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    effect_spawn_at(0x2FE6, body_a->posX / 0x100 + 0x18, body_a->posY / 0x100, body_a->posZ / 0x100 + 0x18, body_b);
    body->state = (void (*)(struct Actor *))hero_a_wait_visible_anim_24;
}
