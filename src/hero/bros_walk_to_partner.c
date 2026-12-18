/* Hero A and B walking and jumping onto their partner's target, with the landing poses and the
 * body fall. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/sprite_entry.h"
#include "struct/actor_part.h"
#include "struct/cc_bits.h"
#include "struct/body_flag_bits.h"
#include "struct/sprite_mirror_byte.h"
#include "struct/world.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "struct/hero_span.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_to_partner.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "hero/world_mode.h"
#include "hero/body_steps.h"
#include "actor/actor_candidates.h"

extern struct Sys gSys;

extern struct World *gWorld;
extern u8 *gParty;

/* An orbiting body keeps its angle in targetX (8.8 fixed point, 256 = a full turn), its angular
   speed in targetY and its radius in targetZ. */

struct PoseTable
{
    u8 filler0[0x2A];
    u16 value2A;
};
u8 step_motion(struct Actor *obj);
u32 state_stack_advance_progress(struct Actor *obj);
void enter_finish_rebuild(struct Actor *body);
void set_motion_start(struct Actor *body, u32 speed);
void place_targets(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed);
void set_motion_offsets(struct Actor *obj, u32 value);
void schedule_pose_task(struct Actor *body);

/* Pairs hero A and hero B with the body's partner: they share its pose value, anim and speed, get count 0, then the body moves to hero_pose_and_fx and the partner's pose task is scheduled. */
u32 pair_heroes_with_partner(struct Actor *body)
{
    struct ActorPart *heroB;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct Actor *partner;
    u8 *poseEntry;
    u32 anim;

    poseEntry = gParty - (body->part->slot * 60 + 0x3C);
    body->part->damageScale = ((struct PoseTable *)poseEntry)->value2A;
    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    partner = body->owner;
    bodyB->owner = partner;
    bodyA->owner = partner;
    anim = (u32)body->anim;
    bodyB->anim = (const u8 *)anim;
    bodyA->anim = (const u8 *)anim;
    partner->savedState = 0;
    bodyB->savedState = 0;
    bodyA->savedState = 0;
    partner->motionSpeed = 0x100;
    bodyB->motionSpeed = 0x100;
    bodyA->motionSpeed = 0x100;
    body->state = (void (*))(u32)hero_pose_and_fx;
    bodyB->count = 0;
    bodyA->count = 0;
    schedule_pose_task(partner);
    return 1;
}

/*
 * Cutscene step: sets the body's playback speed from its data flags (0x400: 0x199
 * with sprite frame 25, 0x800: 0x66 with frame 6; 0x100 is normal), spawns effect 1
 * on hero A and walks hero A to 24 px right of its data target at speed 0x300, with
 * its walk action (0x2002 with no pose, else 0x204F) and facing the way it walks.
 * Hero A is only touched while its mode is 2 or 4. Goes on to hero_step_and_set_pose.
 */
void hero_pose_and_fx(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *bodyA;
    s16 *move_x;

    hero = gWorld->slots[HERO_SLOT_A];
    bodyA = &hero->body;
    if (body->part->unk11E & 0x400)
    {
        body->motionSpeed = 0x199;
        ((struct SpriteEntry *)body->sprite)->frame = 0x19;
    }
    if (body->part->unk11E & 0x800)
    {
        body->motionSpeed = 0x66;
        ((struct SpriteEntry *)body->sprite)->frame = 6;
    }
    effect_spawn_at(1, bodyA->posX / 0x100, bodyA->posY / 0x100, bodyA->posZ / 0x100, (struct Actor *)bodyA);
    if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
    {
        place_targets((struct Actor *)bodyA, bodyA->part->targetX / 0x100 + 0x18, bodyA->part->targetY / 0x100,
                      bodyA->part->targetH / 0x100, -1);
        set_motion_start(bodyA, 0x300);
    }
    if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
    {
        if (bodyA->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
        }
        /* face left when the walk goes towards smaller X */
        ((struct SpriteMirrorByte *)&((struct SpriteEntry *)bodyA->sprite)->unk11)->mirror = (move_x = &HERO_WORK(bodyA)->span.a)[0] >= move_x[1];
        ((struct SpriteModeByte *)&((struct SpriteEntry *)bodyA->sprite)->flags)->mode = 0;
    }
    body->state = (void (*))(u32)hero_step_and_set_pose;
}

/* Steps hero A's motion. When the motion has finished it, a hero whose mode is 2 or 4 (mode bits 1-2
   equal 1 or 2) gets a half-speed rate (0x4000 / 2), its progress is reset and its active flag cleared.
   The state then moves on to hero_advance_and_pose. */
void hero_step_and_set_pose(struct Actor *body)
{
    struct ActorPart *hero;

    hero = gWorld->slots[HERO_SLOT_A];
    step_motion(&hero->body);
    if (hero->body.flags & 0x20)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 2);
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*))(u32)hero_advance_and_pose;
    }
}

/* Advances hero A's state progress. Once hero A has its move flag set, it poses
 * hero A for the hand-off (image 0x2000 if its data has no pose, else 0x204D),
 * switches it to sprite mode 1 when it is in a mode-2 or mode-4 state, and sends
 * the calling body on to hero_a_move_to_partner_target. */
void hero_advance_and_pose(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;

    hero = gWorld->slots[HERO_SLOT_A];
    heroBody = &hero->body;
    state_stack_advance_progress((struct Actor *)heroBody);
    if (hero->body.flags & 0x20)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            if (heroBody->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)heroBody, 4, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)heroBody, 4, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 1;
        }
        body->state = (void (*))(u32)hero_a_move_to_partner_target;
    }
}

/*
 * Once hero A's animation has finished: plays sound 0x2B and sends hero A on an
 * arc onto its target (higher the higher the target stands), in its jump pose,
 * then hands over to hero_a_move_to_partner_step.
 */
void hero_a_move_to_partner_target(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroA;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;
    s32 height;

    hero = gWorld->slots[HERO_SLOT_A];
    heroA = &hero->body;
    target = body->owner;
    /* sprite flags bit 3: the animation has finished */
    if (((struct SpriteEntry *)heroA->sprite)->flags & 8)
    {
        set_slot_value(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            z = target->baseZ / 0x100 + target->ofsZ;
            place_targets((struct Actor *)heroA, x, y, z, -1);
            /* the target's own body uses its offset, a part its current frame */
            if ((u8 *)target == (u8 *)target->part + 8)
            {
                height = target->ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)target, 0);
                height = target->unk47;
            }
            height += target->baseZ / 0x100;
            /* the jump's peak: the target's height plus 0x5A4 / (height^2 / 0x40 + 0x26) */
            height += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x5A4, (height * height) / 0x40 + 0x26);
            heroA->arcHeight = height;
            set_motion_offsets((struct Actor *)heroA, 0x680);
        }
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            if (heroA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)heroA, 5, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)heroA, 5, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroA->sprite)->flags)->mode = 1;
        }
        heroA->dx &= 0xFFF;
        body->state = (void (*))(u32)hero_a_move_to_partner_step;
    }
}


void obj_slot_update(struct Actor *body);

/* Step length within x and progress at least x (x not clamped). */
static inline u32 step_reached_at(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if (HERO_WORK(a)->step > x)
    {
        r = 0;
        goto fail;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
fail:
    r = 0;
done:
    return r;
}

void hero_a_move_to_partner_step(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *a;
    struct Actor *partner;
    s32 lo;
    s32 end;
    s32 hi;
    s32 rate;
    s32 result;

    hero = gWorld->slots[HERO_SLOT_A];
    a = &hero->body;
    partner = body->owner;
    lo = 0x4000;
    end = 0x4000;
    step_motion(a);
    rate = (s16)hero->body.motionStart;
    lo -= rate * 8;
    hi = rate * 4 + end;
    if (hero->body.progress < hi)
        ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
    if (hero->body.dx >> 12 != 0)
        goto after;
    if (step_in_window(&hero->body, lo, hi) && (gSys.keys[1].pressed & 1))
        a->dx = ((u16)a->dx & 0xFFF) | 0x2000;
    if (a->dx >> 12 != 0)
        goto after;
    if (step_reached(a, hi))
    {
        world_mode_set_bit4();
        a->dx = ((u16)a->dx & 0xFFF) | 0x1000;
        goto after;
    }
    if (a->progress > hi)
        goto after;
    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after;
    }
    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after;
    a->dx = ((u16)a->dx & 0xFFF) | 0x1000;
after:
    {
        s32 tmode = (u16)a->dx >> 12;

        if (tmode != 0 && step_in_window(a, end, hi) && tmode > 1)
        {
            void (*fn)(struct Actor *);

            a->dx &= 0xFFF;
            fn = hero_a_link_when_ready;
            body->state = (void (*))(u32)fn;
            fn(body);
            return;
        }
    }
    {
        s32 x = lo;
        s32 dx;
        s32 dy;

        if (x < 0)
            x = 0;
        if (x > 0x7FFF)
            x = 0x7FFF;
        if (step_reached_at(a, x))
            set_cur_flags_both(0x40000000);
        dx = a->dhStep;
        dy = a->ground;
        x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 14, dx);
        if (step_reached_at(a, x) && ((a->mode & 6) == 2 || (a->mode & 6) == 4))
        {
            if (a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)a, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)a, 6, 0x204D, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)a->sprite)->flags)->mode = 1;
        }
    }
    if (step_reached(a, 0x4000))
    {
        if ((a->mode & 6) == 2 || (a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)a, 7, 0x2000, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)a->sprite)->flags)->mode = 1;
        }
        if (partner->baseZ > 0x800)
        {
            partner->owner = a;
            if ((partner->mode & 6) == 2 || (partner->mode & 6) == 4)
                partner->state = (void (*))(u32)enter_body_speed_z_step;
        }
    }
    if ((a->flags & 0x20) == 0)
        return;
    set_slot_value(0x2A, -1);
    ((struct CcBits *)&a->cc)->lo7 = 0;
    a->scale = 0x100;
    result = resolve_contact_action((struct PartnerObj *)a, (struct PartnerObj *)partner, 0, 0, 0x040A1000);
    a->count++;
    if (result == 1)
        obj_slot_update(a);
    else
        body->state = (void (*))(u32)hero_a_arm_full_step;
}

/* Once hero A's sprite is visible and hero A is in mode 2 or 4 (the mode bits 1-2),
   sets hero A's rate to full (0x4000), clears its progress and its active flag, then
   moves body on to hero_a_advance_and_place. */
void hero_a_arm_full_step(struct Actor *body)
{
    struct ActorPart *hero;

    hero = gWorld->slots[HERO_SLOT_A];
    if (((struct SpriteEntry *)hero->body.sprite)->flags & 8)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = 0x4000;
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*))(u32)hero_a_advance_and_place;
    }
}

/* State handler: advances hero A's progress; once it is done (flag 0x20), hero A (if on the field)
 * jumps to 0x2E px left of its own target X/Y plus its offsets, at height 0, in an arc 0x10 above
 * its target height (speed 0x633), and hero_a_step_end_fx takes over. */
void hero_a_advance_and_place(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroA;
    s32 x;
    s32 y;

    hero = gWorld->slots[HERO_SLOT_A];
    heroA = &hero->body;
    state_stack_advance_progress((struct Actor *)heroA);
    if (hero->body.flags & 0x20)
    {
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            x = heroA->baseX / 0x100 + hero->body.ofsX - 0x2E;
            y = heroA->baseY / 0x100 + hero->body.ofsY;
            place_targets((struct Actor *)heroA, x, y, 0, -1);
            heroA->arcHeight = heroA->baseZ / 0x100 + 0x10;
            set_motion_offsets((struct Actor *)heroA, 0x633);
        }
        heroA->dx &= 0xFFF;
        body->state = (void (*))(u32)hero_a_step_end_fx;
    }
}

/*
 * State handler: moves hero A along its jump arc. In the frame the arc passes its
 * apex, hero A switches to its falling pose (action 6); once it has landed it plays
 * sound 0x2E, takes its landing pose, spawns effect 0x33 where it stands and hands
 * over to hero_pair_place_finish_t3cc.
 */
void hero_a_step_end_fx(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroA;
    s32 passedApex;
    register s32 apex asm("r2");
    s32 progress;
    s32 span;
    s32 rise;

    hero = gWorld->slots[HERO_SLOT_A];
    heroA = &hero->body;
    step_motion(heroA);
    span = hero->body.dhStep;
    rise = hero->body.ground;
    /* the arc is highest where arcSpan * progress / 0x4000 == arcRise */
    apex = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(rise << 14, span);
    if ((s16)hero->body.timer <= apex)
    {
        progress = hero->body.progress;
        passedApex = 1;
        if (progress >= apex)
            goto done;
    }
    passedApex = 0;
done:
    if (passedApex)
    {
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            if (heroA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)heroA, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)heroA, 6, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroA->sprite)->flags)->mode = 1;
        }
    }
    /* flags bit 5: step_motion has reached the end of the motion */
    if (heroA->flags & 0x20)
    {
        set_slot_value(0x2E, -1); /* plays sound 0x2E */
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 0, 0x2004, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroA->sprite)->flags)->mode = 1;
        }
        effect_spawn_at(0x33, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, (struct Actor *)heroA);
        body->state = (void (*)(struct Actor *))(u32)hero_pair_place_finish_t3cc;
    }
}

/*
 * State handler: once hero A's sprite animation has finished, send both heroes (A first,
 * then B) walking back to the home positions stored in their BodyData at speed 0x3CC.
 * Each hero on the field gets the walk action (0x204F if it has a pose, else 0x2002),
 * faces the way it walks, and then hands over to the finish-rebuild state.
 */
void hero_pair_place_finish_t3cc(struct Actor *body)
{
    struct Actor *hero_a;
    struct Actor *hero_b;
    s16 *move_x;

    hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    if (((struct SpriteEntry *)hero_a->sprite)->flags & 8)
    {
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            place_targets((struct Actor *)hero_a, hero_a->part->targetX / 0x100, hero_a->part->targetY / 0x100,
                          hero_a->part->targetH / 0x100, -1);
            set_motion_start(hero_a, 0x3CC);
        }
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            if (hero_a->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)hero_a, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)hero_a, 0, 0x204F, 0);
            }
            /* face left when the walk goes towards smaller X */
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)hero_a->sprite)->unk11)->mirror = (move_x = &HERO_WORK(hero_a)->span.a)[0] >= move_x[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)hero_a->sprite)->flags)->mode = 0;
        }
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            hero_a->state = 0;
            enter_finish_rebuild(hero_a);
        }
        if ((hero_b->mode & 6) == 2 || (hero_b->mode & 6) == 4)
        {
            place_targets((struct Actor *)hero_b, hero_b->part->targetX / 0x100, hero_b->part->targetY / 0x100,
                          hero_b->part->targetH / 0x100, -1);
            set_motion_start(hero_b, 0x3CC);
        }
        if ((hero_b->mode & 6) == 2 || (hero_b->mode & 6) == 4)
        {
            if (hero_b->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)hero_b, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)hero_b, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)hero_b->sprite)->unk11)->mirror = (move_x = &HERO_WORK(hero_b)->span.a)[0] >= move_x[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)hero_b->sprite)->flags)->mode = 0;
        }
        if ((hero_b->mode & 6) == 2 || (hero_b->mode & 6) == 4)
        {
            hero_b->state = 0;
            enter_finish_rebuild(hero_b);
        }
    }
}

#define BODY_FLAG_MOTION_DONE 0x20 /* Actor.flags: step_motion has reached the end of its motion */

/* Actor.dh when a body starts its fall: -0x1B3 in 8.8 fixed point, eased back toward 0 each frame */
#define BODY_SPEED_Z_START 0xFE4D

/* State step for hero A: a partner that is idle (no state) and higher than 0x800 is linked back to
 * this body and, while it is on the field, sent into enter_body_speed_z_step. Then it resets slot
 * 0x63, clears hero A's cc bits and puts its scale back to 0x100 (1.0), and runs the contact action
 * (code 0x040A1100) against the partner: while that returns 1 hero A's slot keeps updating,
 * otherwise this body goes on in hero_a_begin_step_rate6. hero_b_link_when_ready is hero B's. */
void hero_a_link_when_ready(struct Actor *body)
{
    struct Actor *heroBody;
    struct Actor *partner;
    s32 result;

    heroBody = &gWorld->slots[HERO_SLOT_A]->body;
    partner = body->owner;
    if ((u32)partner->state == 0 && partner->baseZ > 0x800)
    {
        partner->owner = body;
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((partner->mode & 6) == 2 || (partner->mode & 6) == 4)
        {
            partner->state = (void (*))(u32)enter_body_speed_z_step;
        }
    }
    set_slot_value(0x63, -1);
    ((struct CcBits *)&heroBody->cc)->lo7 = 0;
    heroBody->scale = 0x100;
    result = resolve_contact_action((struct PartnerObj *)heroBody, (struct PartnerObj *)partner, 0, 0, 0x040A1100);
    heroBody->count++;
    if (result == 1)
    {
        obj_slot_update(heroBody);
    }
    else
    {
        body->state = (void (*))(u32)hero_a_begin_step_rate6;
    }
}

/*
 * State step for hero A, once its sprite's flag 8 is set: if the hero is on the field (mode bits 1-2
 * are 2 or 4), resets its step rate to 0x4000 / 6 and its progress to 0, and clears its active flag.
 * Then goes on to hero_a_place_at_data_target.
 */
void hero_a_begin_step_rate6(struct Actor *body)
{
    struct ActorPart *hero;

    hero = gWorld->slots[HERO_SLOT_A];
    if (((struct SpriteEntry *)hero->body.sprite)->flags & 8)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 6);
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*))(u32)hero_a_place_at_data_target;
    }
}

/* State step for hero A: advances its progress, and once that step is done (flags bit 5) sends it,
 * while it is on the field, on an arc (peak its new target height + 0x16, motion 0x833) to the
 * target point its data holds; then hero_pair_step_and_place. */
void hero_a_place_at_data_target(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    struct ActorPart *data;
    s32 term;
    s32 x;
    s32 y;
    s32 z;

    hero = gWorld->slots[HERO_SLOT_A];
    heroBody = &hero->body;
    state_stack_advance_progress(heroBody);
    if (hero->body.flags & 0x20)
    {
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            /* the data's target, from 8.8 fixed point to pixels */
            data = heroBody->part;
            term = data->targetX;
            if (term < 0)
                term += 0xff;
            x = term >> 8;
            term = data->targetY;
            if (term < 0)
                term += 0xff;
            y = term >> 8;
            term = data->targetH;
            if (term < 0)
                term += 0xff;
            z = term >> 8;
            place_targets(heroBody, x, y, z, -1);
            term = heroBody->baseZ;
            if (term < 0)
                term += 0xff;
            heroBody->arcHeight = (term >> 8) + 0x16;
            set_motion_offsets(heroBody, 0x833);
        }
        heroBody->dx &= 0xFFF;
        body->state = (void (*))(u32)hero_pair_step_and_place;
    }
}

/*
 * State step for hero A, after its arc: steps its motion. When it has arrived (its progress reached the
 * end of the motion's ratio), hero B gets the pose and the target its data holds, and walks there. Once
 * hero A's step is done (flags bit 5), a spark effect plays at its position and the state moves on to
 * hero_a_end_anim_clear.
 */
void hero_pair_step_and_place(struct Actor *body)
{
    struct ActorPart *hero_a;
    struct Actor *hero_a_body;
    struct Actor *hero_b_body;
    struct ActorPart *data;
    register s32 ratio asm("r2");
    s32 motion_x;
    s32 motion_y;
    s32 arrived;
    s32 progress;
    s32 term;
    s32 x;
    s32 y;
    s32 z;
    s16 *span;

    hero_a = gWorld->slots[HERO_SLOT_A];
    hero_a_body = &hero_a->body;
    hero_b_body = &gWorld->slots[HERO_SLOT_B]->body;
    step_motion(hero_a_body);
    motion_x = hero_a->body.dhStep;
    motion_y = hero_a->body.ground;
    ratio = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(motion_y << 14, motion_x);
    if ((s16)hero_a->body.timer <= ratio)
    {
        progress = hero_a->body.progress;
        arrived = 1;
        if (progress >= ratio)
            goto reached_done;
    }
    arrived = 0;
reached_done:
    if (arrived)
    {
        if ((hero_a_body->mode & 6) == 2 || (hero_a_body->mode & 6) == 4)
        {
            if (hero_a_body->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)hero_a_body, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)hero_a_body, 6, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)hero_a_body->sprite)->flags)->mode = 1;
        }
        if ((hero_b_body->mode & 6) == 2 || (hero_b_body->mode & 6) == 4)
        {
            data = hero_b_body->part;
            term = data->targetX;
            if (term < 0)
                term += 0xff;
            x = term >> 8;
            term = data->targetY;
            if (term < 0)
                term += 0xff;
            y = term >> 8;
            term = data->targetH;
            if (term < 0)
                term += 0xff;
            z = term >> 8;
            place_targets(hero_b_body, x, y, z, -1);
            set_motion_start(hero_b_body, 0x400);
        }
        if ((hero_b_body->mode & 6) == 2 || (hero_b_body->mode & 6) == 4)
        {
            if (hero_b_body->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)hero_b_body, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)hero_b_body, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)hero_b_body->sprite)->unk11)->mirror = (span = &HERO_WORK(hero_b_body)->span.a)[0] >= span[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)hero_b_body->sprite)->flags)->mode = 0;
        }
        if ((hero_b_body->mode & 6) == 2 || (hero_b_body->mode & 6) == 4)
        {
            hero_b_body->state = 0;
            enter_finish_rebuild(hero_b_body);
        }
    }
    if (hero_a_body->flags & 0x20)
    {
        if ((hero_a_body->mode & 6) == 2 || (hero_a_body->mode & 6) == 4)
        {
            if (hero_a_body->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)hero_a_body, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)hero_a_body, 8, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)hero_a_body->sprite)->flags)->mode = 1;
        }
        x = hero_a_body->posX;
        if (x < 0)
            x += 0xff;
        x >>= 8;
        y = hero_a_body->posY;
        if (y < 0)
            y += 0xff;
        y >>= 8;
        z = hero_a_body->posZ;
        if (z < 0)
            z += 0xff;
        z >>= 8;
        effect_spawn_at(0x1E, x, y, z, hero_a_body);
        body->state = (void (*)(struct Actor *))(u32)hero_a_end_anim_clear;
    }
}

/* Ends hero A's animation once its sprite reports the end (flag 8): a hero in mode 2 or 4 is
   stopped and its sprite's mirror and mode bits are cleared. Then this body's state and unk74 reset. */
void hero_a_end_anim_clear(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;

    hero = gWorld->slots[HERO_SLOT_A];
    heroBody = &hero->body;
    if (((struct SpriteEntry *)heroBody->sprite)->flags & 8)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, -1, 0);
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)heroBody->sprite)->unk11)->mirror = 0;
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 0;
        }
        body->state = 0;
        body->drawGroup = 0;
    }
}

/* State set by enter_body_speed_z_step: the body is pushed down by speedZ (starts at -0x1B3, eased by
 * 0x26 a frame), and a partner resting at its target height is pushed down with it. Once speedZ is no
 * longer negative the body, while it is on the field, moves back (speed 0x100) to the target point its
 * data holds, then step_motion_then_end. */
void body_speed_z_step(struct Actor *body)
{
    struct ActorPart *data;
    struct Actor *partner;
    s32 x;
    s32 y;
    s32 z;
    s32 term;

    partner = body->owner;
    body->dh += 0x26;
    if ((s16)body->dh < 0)
    {
        body->posZ += (s16)body->dh;
        if (partner->baseZ == partner->posZ)
        {
            partner->posZ = partner->baseZ + (s16)body->dh;
        }
        return;
    }
    /* mode bits 1-2 are 2 or 4 while the body is on the field */
    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        /* the data's target, from 8.8 fixed point to pixels */
        data = body->part;
        term = data->targetX;
        if (term < 0)
            term += 0xff;
        x = term >> 8;
        term = data->targetY;
        if (term < 0)
            term += 0xff;
        y = term >> 8;
        term = data->targetH;
        if (term < 0)
            term += 0xff;
        z = term >> 8;
        place_targets(body, x, y, z, -1);
        set_motion_start(body, 0x100);
    }
    body->state = (void (*))(u32)step_motion_then_end;
}

/* Steps the body's motion. Once the motion is done (BODY_FLAG_MOTION_DONE in flags), the body
 * leaves its state (state 0) and clears unk74. */
void step_motion_then_end(struct Actor *body)
{
    step_motion(body);
    if (body->flags & BODY_FLAG_MOTION_DONE)
    {
        body->state = 0;
        body->drawGroup = 0;
    }
}

/* Starts the fall: gives the body its starting speedZ and hands it to body_speed_z_step. */
void enter_body_speed_z_step(struct Actor *body)
{
    body->dh = BODY_SPEED_Z_START;
    body->state = (void (*))(u32)body_speed_z_step;
}
/* Starts a pose for the hero pair: takes the pose value from the party record the body's pose
 * selects (u16 at 0x2A), gives both heroes the body's partner, anim and speed 0x100 with a zero
 * slot50 and count, sets hero_b_place_with_effect as the state, and schedules the pose task. */
u32 hero_pair_setup_pose(struct Actor *body)
{
    u8 **party = &gParty;
    struct ActorPart *data = body->part;
    struct Actor *partner;
    struct Actor *body_a;
    struct Actor *body_b;
    u32 anim;
    u8 *record;

    record = *party - (data->slot * 0x3C + 0x3C);
    data->damageScale = *(u16 *)(record + 0x2A);
    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    body_b->owner = partner;
    body_a->owner = partner;
    anim = (u32)body->anim;
    body_b->anim = (const u8 *)anim;
    body_a->anim = (const u8 *)anim;
    partner->savedState = 0;
    body_b->savedState = 0;
    body_a->savedState = 0;
    partner->motionSpeed = 0x100;
    body_b->motionSpeed = 0x100;
    body_a->motionSpeed = 0x100;
    body->state = (void (*))(u32)hero_b_place_with_effect;
    body_b->count = 0;
    body_a->count = 0;
    schedule_pose_task(partner);
    return 1;
}
// Pair-pose state: sets the pose's speed and sprite frame (data flag 0x400: fast, 0x800: slow),
// spawns effect 1 at hero B, and when hero B is in mode 2 or 4 sends it to 0x23 px right of its
// data target (speed 0x200) and starts its run animation, facing along its span. Next state:
// hero_b_begin_step_rate2.
void hero_b_place_with_effect(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    struct ActorPart *data;
    s32 t;
    s32 x;
    s32 y;
    s32 z;
    s16 *span;

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    if (body->part->unk11E & 0x400)
    {
        body->motionSpeed = 0x199;
        ((struct SpriteEntry *)body->sprite)->frame = 0x19;
    }
    if (body->part->unk11E & 0x800)
    {
        body->motionSpeed = 0x66;
        ((struct SpriteEntry *)body->sprite)->frame = 6;
    }
    x = heroBody->posX;
    if (x < 0)
        x += 0xff;
    x >>= 8;
    y = heroBody->posY;
    if (y < 0)
        y += 0xff;
    y >>= 8;
    z = heroBody->posZ;
    if (z < 0)
        z += 0xff;
    z >>= 8;
    effect_spawn_at(1, x, y, z, heroBody);
    if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
    {
        data = heroBody->part;
        t = data->targetX;
        if (t < 0)
            t += 0xff;
        x = (t >> 8) + 0x23;
        t = data->targetY;
        if (t < 0)
            t += 0xff;
        y = t >> 8;
        t = data->targetH;
        if (t < 0)
            t += 0xff;
        z = t >> 8;
        place_targets(heroBody, x, y, z, -1);
        set_motion_start(heroBody, 0x200);
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        if (heroBody->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, 0x204F, 0);
        }
        ((struct SpriteMirrorByte *)&((struct SpriteEntry *)heroBody->sprite)->unk11)->mirror = (span = &HERO_WORK(heroBody)->span.a)[0] >= span[1];
        ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 0;
    }
    body->state = (void (*))(u32)hero_b_begin_step_rate2;
}
/* Steps hero B's motion. When its flag 0x20 is set, a hero in mode 2 or 4 gets a half-speed rate
 * (0x4000 / 2), its progress is reset and its active bit cleared; then the body moves on to hero_b_advance_anim4. */
void hero_b_begin_step_rate2(struct Actor *body)
{
    struct ActorPart *hero;

    hero = gWorld->slots[HERO_SLOT_B];
    step_motion((&hero->body));
    if (hero->body.flags & 0x20)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 2);
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*))(u32)hero_b_advance_anim4;
    }
}

/* Hero B's walk-in animation: once its motion ends, set the walk-in pose (pose -1 uses the plain action) and hand over to hero_b_move_to_partner_target. */
void hero_b_advance_anim4(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *body_b;

    hero = gWorld->slots[HERO_SLOT_B];
    body_b = &hero->body;
    state_stack_advance_progress(body_b);
    if (hero->body.flags & 0x20)
    {
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)body_b, 4, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)body_b, 4, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)body_b->sprite)->flags)->mode = 1;
        }
        body->state = (void (*))(u32)hero_b_move_to_partner_target;
    }
}

/*
 * Once hero B's animation has finished: plays sound 0x2B and sends hero B on an
 * arc onto its target (higher the higher the target stands), in its jump pose,
 * then hands over to hero_b_move_to_partner_step.
 */
void hero_b_move_to_partner_target(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *target = body->owner;
    s32 term;
    s32 x;
    s32 y;
    s32 z;
    s32 height;

    /* sprite flags bit 3: the animation has finished */
    if ((((struct SpriteEntry *)body_b->sprite)->flags & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            z = target->baseZ / 0x100 + target->ofsZ;
            place_targets(body_b, x, y, z, -1);
            /* the target's own body uses its offset, a part its current frame */
            if (target == (struct Actor *)((u8 *)target->part + 8))
            {
                height = target->ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)target, 0);
                height = target->unk47;
            }
            /* + targetZ / 0x100 */
            term = target->baseZ;
            if (term < 0)
                term += 0xFF;
            height += term >> 8;
            /* the jump's peak: the target's height plus 0x6E4 / (height^2 / 0x40 + 0x2A) */
            term = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x6E4, (height * height) / 64 + 0x2A);
            height += term;
            body_b->arcHeight = height;
            set_motion_offsets(body_b, 0x680);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)body_b->sprite)->flags)->mode = 1;
        }
        body_b->dx = body_b->dx & 0xFFF;
        body->state = (void (*))(u32)hero_b_move_to_partner_step;
    }
}
/*
 * Step of hero B walking to its partner: B's body moves along the step window (lo..hi around the
 * 0x4000 midpoint); the walk and the key press set the body's timer, the flags and the sprite
 * action, and when B reaches the midpoint the partner is told to come in. When B's flag 0x20 is set,
 * the contact action runs and the body moves to its next state.
 */
void hero_b_move_to_partner_step(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    struct Actor *partner;
    s32 lo;
    s32 mid;
    s32 hi;
    s32 rate;
    s32 result;

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    partner = body->owner;
    lo = 0x4000;
    mid = 0x4000;
    step_motion(heroBody);
    rate = (s16)hero->body.motionStart;
    lo -= rate * 8;
    hi = rate * 4 + mid;
    if (hero->body.progress < hi)
        ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
    if (hero->body.dx >> 12 != 0)
        goto after;
    if (step_in_window(&hero->body, lo, hi) && (gSys.keys[1].pressed & 2))
        heroBody->dx = ((u16)heroBody->dx & 0xFFF) | 0x2000;
    if (heroBody->dx >> 12 != 0)
        goto after;
    if (step_reached(heroBody, hi))
    {
        world_mode_set_bit5();
        heroBody->dx = ((u16)heroBody->dx & 0xFFF) | 0x1000;
        goto after;
    }
    if (heroBody->progress > hi)
        goto after;
    if ((gSys.keys[1].pressed & 3) == 0)
        goto after;
    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after;
    heroBody->dx = ((u16)heroBody->dx & 0xFFF) | 0x1000;
after:
    {
        s32 tmode = (u16)heroBody->dx >> 12;

        if (tmode != 0 && step_in_window(heroBody, mid, hi) && tmode > 1)
        {
            void (*fn)(struct Actor *);

            heroBody->dx &= 0xFFF;
            fn = hero_b_link_when_ready;
            body->state = (void (*))(u32)fn;
            fn(body);
            return;
        }
    }
    {
        s32 dx = heroBody->dhStep;
        s32 dy = heroBody->ground;
        s32 peak = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 14, dx);

        if (step_reached_at(heroBody, peak) && ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4))
        {
            if (heroBody->part->slot == -1)
                sprite_set_action((struct SpriteObj *)heroBody, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)heroBody, 6, 0x204D, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 1;
        }
    }
    if (step_reached(heroBody, lo))
        set_cur_flags_both(0x40000000);
    if (step_reached(heroBody, 0x4000))
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroBody, 7, 0x204D, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 1;
        }
        if (partner->baseZ > 0x800)
        {
            partner->owner = body;
            if ((partner->mode & 6) == 2 || (partner->mode & 6) == 4)
                partner->state = (void (*))(u32)enter_body_fall_with_speed;
        }
    }
    if ((heroBody->flags & 0x20) == 0)
        return;
    set_slot_value(0x2A, -1);
    ((struct CcBits *)&heroBody->cc)->lo7 = 0;
    heroBody->scale = 0x100;
    result = resolve_contact_action((struct PartnerObj *)heroBody, (struct PartnerObj *)partner, 0, 0, 0x040A1001);
    heroBody->count++;
    if (result == 1)
        obj_slot_update(heroBody);
    else
        body->state = (void (*))(u32)hero_b_arm_full_step;
}

/* Once hero B's sprite flag 8 is set: if its mode is 2 or 4, resets the step rate to 0x4000 and progress to 0 and clears the active bit; then moves the body on to hero_b_advance_and_place. Mirror of hero_a_arm_full_step. */
void hero_b_arm_full_step(struct Actor *body)
{
    struct ActorPart *hero;

    hero = gWorld->slots[HERO_SLOT_B];
    if (((struct SpriteEntry *)hero->body.sprite)->flags & 8)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = 0x4000;
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*))(u32)hero_b_advance_and_place;
    }
}

/* State step for hero B: advances its progress, and once that step is done (flags bit 5)
 * sends it, while it is on the field, on an arc (peak its target height + 0x10, motion 0x600)
 * to 0x38 pixels left of its target at ground level (z 0); then hero_b_step_end_fx. */
void hero_b_advance_and_place(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    s32 term;
    s32 x;
    s32 y;

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    state_stack_advance_progress(heroBody);
    if (hero->body.flags & 0x20)
    {
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            /* targetX / 0x100, rounded towards 0 */
            term = heroBody->baseX;
            if (term < 0)
                term += 0xff;
            x = (term >> 8) + hero->body.ofsX - 0x38;
            y = heroBody->baseY;
            if (y < 0)
                y += 0xff;
            y >>= 8;
            y += hero->body.ofsY;
            place_targets(heroBody, x, y, 0, -1);
            term = heroBody->baseZ;
            if (term < 0)
                term += 0xff;
            hero->body.arcHeight = (term >> 8) + 0x10;
            set_motion_offsets(heroBody, 0x600);
        }
        heroBody->dx &= 0xFFF;
        body->state = (void (*))(u32)hero_b_step_end_fx;
    }
}

// State step for hero B: moves along its motion. Once the progress passes the point
// motionY / motionX (0x4000 = whole step) it switches to action 6, and when the motion ends
// (flags bit 5) it clears slot 0x2E, switches to action 0, spawns effect 0x33 at its position
// and the next state places both heroes.
void hero_b_step_end_fx(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    s32 reached;
    register s32 turnPoint asm("r2");
    s32 progress;
    s32 motionX;
    s32 motionY;

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    step_motion(heroBody);
    motionX = hero->body.dhStep;
    motionY = hero->body.ground;
    turnPoint = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(motionY << 14, motionX);
    if ((s16)hero->body.timer <= turnPoint)
    {
        progress = hero->body.progress;
        reached = 1;
        if (progress >= turnPoint)
            goto done;
    }
    reached = 0;
done:
    if (reached)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            if (heroBody->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)heroBody, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)heroBody, 6, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 1;
        }
    }
    if (heroBody->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, 0x2005, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 1;
        }
        effect_spawn_at(0x33, heroBody->posX / 0x100, heroBody->posY / 0x100, heroBody->posZ / 0x100, heroBody);
        body->state = (void (*)(struct Actor *))(u32)hero_pair_place_both_finish_t399;
    }
}
// Once hero B's sprite has flag 8 set, both heroes (each only in body mode 2 or 4) are put at
// their data's target (8.8 fixed point), start moving at speed 0x399, take the standing action
// (0x2002 unposed, 0x204F posed) facing along their span, and hand over to finish_rebuild_checked.
void hero_pair_place_both_finish_t399(void)
{
    struct ActorPart *heroA;
    struct ActorPart *heroB;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct ActorPart *data;
    s32 t;
    s32 px;
    s32 py;
    s32 pz;
    s16 *span;

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    if (((struct SpriteEntry *)bodyB->sprite)->flags & 8)
    {
        // Hero A: place at the target and start moving.
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            data = bodyA->part;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            px = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            py = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            pz = t >> 8;
            place_targets(bodyA, px, py, pz, -1);
            set_motion_start(bodyA, 0x399);
        }
        // Standing action, mirrored when span.a >= span.b.
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)bodyA->sprite)->unk11)->mirror = (span = &HERO_WORK(bodyA)->span.a)[0] >= span[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)bodyA->sprite)->flags)->mode = 0;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }

        // Hero B: the same.
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            data = bodyB->part;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            px = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            py = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            pz = t >> 8;
            place_targets(bodyB, px, py, pz, -1);
            set_motion_start(bodyB, 0x399);
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)bodyB->sprite)->unk11)->mirror = (span = &HERO_WORK(bodyB)->span.a)[0] >= span[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)bodyB->sprite)->flags)->mode = 0;
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            bodyB->state = 0;
            enter_finish_rebuild(bodyB);
        }
    }
}

/* Hero B's hit on the target (body->partner): a target that is idle and more than 8 px up is
   linked back to this body and, if it is active (mode 2 or 4), knocked down (enter_body_fall_with_speed).
   Plays sound 0x63, resets hero B's cc bits and scale and resolves the contact (code 0x040A1101),
   counting it in hero B's count. Result 1 updates hero B's slot; anything else goes on to
   hero_b_begin_step_rate6. hero_a_link_when_ready is hero A's version. */
void hero_b_link_when_ready(struct Actor *body)
{
    struct Actor *hero;
    struct Actor *target;
    s32 result;

    hero = &gWorld->slots[HERO_SLOT_B]->body;
    target = body->owner;
    if ((u32)target->state == 0 && target->baseZ > 0x800)
    {
        target->owner = body;
        if ((target->mode & 6) == 2 || (target->mode & 6) == 4)
        {
            target->state = (void (*))(u32)enter_body_fall_with_speed;
        }
    }
    set_slot_value(0x63, -1);
    ((struct CcBits *)&hero->cc)->lo7 = 0;
    hero->scale = 0x100;
    result = resolve_contact_action((struct PartnerObj *)hero, (struct PartnerObj *)target, 0, 0, 0x040A1101);
    hero->count++;
    if (result == 1)
    {
        obj_slot_update(hero);
    }
    else
    {
        body->state = (void (*))(u32)hero_b_begin_step_rate6;
    }
}

/* Hero B's sprite has flag 8 set: if he is in mode 2 or 4, his step starts at rate 0x4000 / 6 from progress 0,
   and his active bit is cleared. Either way the state moves on to hero_b_place_at_data_target. */
void hero_b_begin_step_rate6(struct Actor *body)
{
    struct ActorPart *hero;

    hero = gWorld->slots[HERO_SLOT_B];
    if (((struct SpriteEntry *)hero->body.sprite)->flags & 8)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 6);
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*))(u32)hero_b_place_at_data_target;
    }
}

/* Once hero B's current step ends (flags bit 5): if he is on the field (mode 1 or 2) he jumps back
   to his home point (data's target, 24.8 fixed point), arcing 26 px above it, at speed 0x880.
   The timer's top 4 bits are cleared and the state goes on with hero_pair_meet. */
void hero_b_place_at_data_target(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    struct ActorPart *data;
    s32 fixed;
    s32 homeX;
    s32 homeY;
    s32 homeZ;

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    state_stack_advance_progress(heroBody);
    if (hero->body.flags & 0x20)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            data = heroBody->part;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xff;
            homeX = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xff;
            homeY = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xff;
            homeZ = fixed >> 8;
            place_targets(heroBody, homeX, homeY, homeZ, -1);
            fixed = heroBody->baseZ;
            if (fixed < 0)
                fixed += 0xff;
            heroBody->arcHeight = (fixed >> 8) + 26;
            set_motion_offsets(heroBody, 0x880);
        }
        heroBody->dx &= 0xFFF;
        body->state = (void (*))(u32)hero_pair_meet;
    }
}

/* Steps hero B along its motion. When B reaches the meeting point, both heroes switch to their
   meeting actions and hero A is placed on B's target tile (its finish state is set). Once B's flag
   0x20 is set, an effect plays at B's tile and the body moves to hero_b_release. */
void hero_pair_meet(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *bodyB;
    struct Actor *bodyA;
    struct ActorPart *data;
    register s32 ratio asm("r2");
    s32 motX;
    s32 motY;
    s32 arrived;
    s32 progress;
    s32 coord;
    s32 tileX;
    s32 tileY;
    s32 tileZ;
    s16 *span;

    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    hero = gWorld->slots[HERO_SLOT_B];
    bodyB = &hero->body;
    step_motion(bodyB);
    motX = hero->body.dhStep;
    motY = hero->body.ground;
    ratio = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(motY << 14, motX);
    if ((s16)hero->body.timer <= ratio)
    {
        progress = hero->body.progress;
        arrived = 1;
        if (progress >= ratio)
            goto check;
    }
    arrived = 0;
check:
    if (arrived)
    {
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 6, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)bodyB->sprite)->flags)->mode = 1;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            data = bodyA->part;
            coord = data->targetX;
            if (coord < 0)
                coord += 0xff;
            tileX = coord >> 8;
            coord = data->targetY;
            if (coord < 0)
                coord += 0xff;
            tileY = coord >> 8;
            coord = data->targetH;
            if (coord < 0)
                coord += 0xff;
            tileZ = coord >> 8;
            place_targets(bodyA, tileX, tileY, tileZ, -1);
            set_motion_start(bodyA, 0x400);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)bodyA->sprite)->unk11)->mirror = (span = &HERO_WORK(bodyA)->span.a)[0] >= span[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)bodyA->sprite)->flags)->mode = 0;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }
    }
    if (bodyB->flags & 0x20)
    {
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 8, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)bodyB->sprite)->flags)->mode = 1;
        }
        tileX = bodyB->posX;
        if (tileX < 0)
            tileX += 0xff;
        tileX >>= 8;
        tileY = bodyB->posY;
        if (tileY < 0)
            tileY += 0xff;
        tileY >>= 8;
        tileZ = bodyB->posZ;
        if (tileZ < 0)
            tileZ += 0xff;
        tileZ >>= 8;
        effect_spawn_at(0x1E, tileX, tileY, tileZ, bodyB);
        body->state = (void (*)(struct Actor *))(u32)hero_b_release;
    }
}

/* Releases the link on hero B: if its sprite has bit 3 set, and its mode is 2 or 4 (held or stopped), resets
 * the hero's animation to action 0 and clears its mirror and sprite mode. Then clears this body's state and unk74. */
void hero_b_release(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    if (((struct SpriteEntry *)heroBody->sprite)->flags & 8)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, -1, 0);
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)heroBody->sprite)->unk11)->mirror = 0;
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 0;
        }
        body->state = 0;
        body->drawGroup = 0;
    }
}

/* State set by enter_body_fall_with_speed (twin of body_speed_z_step): the body is pushed down by
 * speedZ (starts at -0x1B3, eased by 0x26 a frame), and a partner resting at its target height is
 * pushed down with it. Once speedZ is no longer negative the body, while it is on the field, moves
 * back (speed 0x100) to the target point its data holds, then body_step_then_end. */
void body_fall_with_speed(struct Actor *body)
{
    struct ActorPart *data;
    struct Actor *partner;
    s32 x;
    s32 y;
    s32 z;
    s32 term;

    partner = body->owner;
    body->dh += 0x26;
    if ((s16)body->dh < 0)
    {
        body->posZ += (s16)body->dh;
        if (partner->baseZ == partner->posZ)
        {
            partner->posZ = partner->baseZ + (s16)body->dh;
        }
        return;
    }
    /* mode bits 1-2 are 2 or 4 while the body is on the field */
    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        /* the data's target, from 8.8 fixed point to pixels */
        data = body->part;
        term = data->targetX;
        if (term < 0)
            term += 0xff;
        x = term >> 8;
        term = data->targetY;
        if (term < 0)
            term += 0xff;
        y = term >> 8;
        term = data->targetH;
        if (term < 0)
            term += 0xff;
        z = term >> 8;
        place_targets(body, x, y, z, -1);
        set_motion_start(body, 0x100);
    }
    body->state = (void (*))(u32)body_step_then_end;
}

/* Steps the body's motion each frame. Once its motion has reached the target (flag 0x20), clears the body's state and unk74 so it stops. */
void body_step_then_end(struct Actor *body)
{
    step_motion(body);
    if (body->flags & 0x20)
    {
        body->state = 0;
        body->drawGroup = 0;
    }
}

/* Starts the body falling: speedZ is set to -0x1B3 (0xFE4D as u16), then body_fall_with_speed eases it up each frame. */
void enter_body_fall_with_speed(struct Actor *body)
{
    body->dh = 0xFE4D;
    body->state = (void (*))(u32)body_fall_with_speed;
}
