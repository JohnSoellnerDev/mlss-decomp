#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite_entry.h"
#include "struct/actor_part.h"
#include "struct/cc_bits.h"
#include "struct/orbit_node.h"
#include "struct/body_flag_bits.h"
#include "struct/sprite_mirror_byte.h"
#include "struct/world.h"
#include "actor/ellipse_group.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_to_partner.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "hero/world_mode.h"
#include "struct/actor.h"
#include "hero/body_steps.h"

extern struct Sys gSys;

struct OrbitFlagBits
{
    u8 lo7 : 7;
    u8 bit7 : 1;
} __attribute__((packed));

struct BodyFlag0Bits
{
    u8 bit0 : 1;
    u8 hi : 7;
};

/* A body's trail of sprite nodes (sprite_node_take). */
struct NodeList
{
    u8 filler0[4];
    struct SpriteEntry *sprite;
    struct OrbitNode *head;
};

extern struct World *gWorld;
extern u8 *gParty;
extern u8 gEllipseStepScript[];

/* An orbiting body keeps its angle in targetX (8.8 fixed point, 256 = a full turn), its angular
   speed in targetY and its radius in targetZ. */

struct PoseTable
{
    u8 filler0[0x2A];
    u16 value2A;
};

/* from + delta * step / 5 */
static inline s32 lerp_fifths(s32 from, s32 delta, s32 step)
{
    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(delta * step, 5) + from;
}

void set_motion_from_value(struct Actor *body, u32 value);
extern s32 step_motion(struct Actor *body);
struct Actor;
u32 state_stack_advance_progress(struct Actor *obj);
void enter_finish_rebuild(struct Actor *body);
void set_motion_start(struct Actor *body, u32 speed);
struct Actor;
void place_targets(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed);
void set_motion_offsets(struct Actor *obj, u32 value);
void schedule_pose_task(struct Actor *body);

static inline void copy_sprite_unk4(struct Actor *body, struct Actor *head)
{
    struct SpriteEntry *bodySpr;
    struct SpriteEntry *childSpr;
    struct SpriteEntry *headSpr;

    bodySpr = (struct SpriteEntry *)body->sprite;
    childSpr = (struct SpriteEntry *)body->child->sprite;
    headSpr = (struct SpriteEntry *)head->sprite;
    childSpr->unk4 = headSpr->unk4;
    bodySpr->unk4 = headSpr->unk4;
}

static inline void copy_sprite_unk6(struct Actor *body, struct Actor *head)
{
    struct SpriteEntry *bodySpr;
    struct SpriteEntry *childSpr;
    struct SpriteEntry *headSpr;

    bodySpr = (struct SpriteEntry *)body->sprite;
    childSpr = (struct SpriteEntry *)body->child->sprite;
    headSpr = (struct SpriteEntry *)head->sprite;
    childSpr->unk6 = headSpr->unk6;
    bodySpr->unk6 = headSpr->unk6;
}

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
