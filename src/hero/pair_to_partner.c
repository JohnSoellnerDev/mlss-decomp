/* agbcc: -fno-builtin */
/* Hero B walks to its partner, hero B lands beside hero A, and hero A copies the partner
 * position and drops onto it. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/hero_span.h"
#include "struct/hero_cc_bits.h"
#include "ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_to_partner.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "structs.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "script/slot_values.h"
#include "hero/pair_regroup.h"

extern struct Sys gSys;

extern struct World *gWorld;

/* Bits 1-2 of Actor.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)



/* step_reached with an early exit: the label in front of the second test keeps the progress
   address from being derived from the step address. */
static inline u32 step_reached_exit(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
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

/* Body state: once hero B's animation ends, plays sound 0x2B and (if B is active, mode 2 or 4)
 * sends B in an arc 0x10 above its target to 0x3C px left of its target plus offsets, on the
 * ground (speed 0x600), and starts B's action 5 (art 0x2000, or 0x204D when B has a pose).
 * Then goes on with hero_b_wait_ratio_then_fx. */
void hero_b_take_target_pose(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 x;
    s32 y;

    if ((body_b->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = body_b->baseX / 0x100 + body_b->ofsX - 0x3C;
            y = body_b->baseY / 0x100 + body_b->ofsY;
            place_targets(body_b, x, y, 0, -1);
            body_b->arcHeight = body_b->baseZ / 0x100 + 0x10;
            set_motion_offsets(body_b, 0x600);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_b_wait_ratio_then_fx;
    }
}

/* Body state: steps hero B's motion. When the threshold (ratioHi << 14) / ratioLo lies between B's
 * step and progress, B (in mode 2 or 4) switches to action 6. Once B's motion sets flag 0x20, sets
 * slot 0x2E, puts B into action 8, spawns effect 0x1E at B's position and goes on with
 * pair_end_place_both_a. */
void hero_b_wait_ratio_then_fx(struct Actor *body)
{
    struct ActorPart *hero_b;
    struct Actor *body_b;
    s32 inRange;
    s32 ratio;
    s32 progress;
    s32 ratioLo;
    s32 ratioHi;

    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    step_motion(body_b);
    ratioLo = hero_b->body.dhStep;
    ratioHi = hero_b->body.ground;
    ratio = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ratioHi << 14, ratioLo);
    if (HERO_WORK(&hero_b->body)->step <= ratio)
    {
        register s16 *progressPtr asm("r0") = &hero_b->body.progress;

        progress = *progressPtr;
        inRange = 1;
        if (progress >= ratio)
            goto in_range_done;
    }
    inRange = 0;
in_range_done:
    if (inRange)
    {
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x204D, 0);
            }
            body_b->sprite->flags.bits.mode = 1;
        }
    }
    if (body_b->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)body_b, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)body_b, 8, 0x204D, 0);
            }
            body_b->sprite->flags.bits.mode = 1;
        }
        /* positions are 24.8 fixed point */
        effect_spawn_at(0x1E, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
        body->state = (void (*)(struct Actor *))pair_end_place_both_a;
    }
}

/*
 * Hero pair state: once hero B's sprite has finished its animation (sprite flag 8), clears slot
 * 0x53 and, for hero B and then hero A (each only in mode 2 or 4), sends the hero to its data's
 * target position (8.8 fixed point, speed 0x400), sets the standing action (0x2002, or 0x204F when
 * it has a pose), faces it along its span, clears its sprite mode and hands it to
 * enter_finish_rebuild.
 */
void pair_end_place_both_a(struct Actor *body)
{
    struct World *world = gWorld;
    struct ActorPart *hero_a = world->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = world->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    s16 *span;
    s32 mirror;

    if ((body_b->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0x53, -1);

        /* hero B */
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            data = body_b->part;
            place_targets(body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            mirror = 0;
            span = &HERO_WORK(body_b)->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            body_b->sprite->flags.bits.mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = 0;
            enter_finish_rebuild(body_b);
        }

        /* hero A */
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            data = body_a->part;
            place_targets(body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            mirror = 0;
            span = &HERO_WORK(body_a)->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            body_a->sprite->flags.bits.mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild(body_a);
        }
    }
}

/* Once hero B's animation is done: hero B jumps to 0x20 pixels beside hero A and hero A jumps onto
   hero B's head (0x18 above it), each only while still in play; hero B then plays action 1 and the
   state goes on to hero_b_step_reach_13a4. */
void hero_pair_place_b_beside_a(struct Actor *body)
{
    struct World *world = gWorld;
    struct ActorPart *heroA = world->slots[HERO_SLOT_A];
    struct Actor *bodyA = &heroA->body;
    struct ActorPart *heroB = world->slots[HERO_SLOT_B];
    struct Actor *bodyB = &heroB->body;

    if ((bodyB->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        if ((heroB->body.mode & 6) == 2 || (heroB->body.mode & 6) == 4)
        {
            place_targets(bodyB, bodyA->baseX / 0x100 + heroA->body.ofsX + 0x20,
                          bodyA->baseY / 0x100 + heroA->body.ofsY, 0, -1);
            heroB->body.arcHeight = bodyB->baseZ / 0x100 + 0x20;
            set_motion_offsets(bodyB, 0x399);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            u16 arcHeight;

            place_targets(bodyA, bodyB->baseX / 0x100 + bodyB->ofsX,
                          bodyB->baseY / 0x100 + bodyB->ofsY, bodyB->baseZ / 0x100 + 0x18, -1);
            arcHeight = 0x20;
            bodyA->arcHeight = arcHeight;
            set_motion_offsets(bodyA, 0x600);
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)bodyB, 1, 0x2061, 0);
            bodyB->sprite->flags.bits.mode = 1;
        }
        HERO_WORK(bodyB)->timing = HERO_WORK(bodyB)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_b_step_reach_13a4;
    }
}

/* Hero B's step, while the mode bits 6-7 are set: the step ends at ratioHi * 0x4000 / ratioLo, and inside
   the window before that end the A/B keys (both 0xFF000001 and 3) set hero B's timing (mode 2) and the
   pose of hero A. Once hero B's flag 0x20 is set, both heroes' targets are placed, their animations
   started and both bodies go on in enter_finish_rebuild. */
void hero_b_step_reach_13a4(struct Actor *body)
{
    struct Actor *body_a;
    struct ActorPart *hero_b;
    struct Actor *body_b;
    struct Actor *partner;
    s32 step_end;
    s32 window_lo;
    s32 rate;
    s32 lead4;
    s32 window_lo2;

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    partner = body->owner;
    window_lo = 0x4000;
    window_lo2 = 0x4000;
    step_end = 0x4000;
    step_motion(body_b);
    if ((gWorld->mode.byte & 0xC0) != 0)
    {
        step_end = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((s32)hero_b->body.ground << 14, hero_b->body.dhStep);
        rate = (s16)hero_b->body.motionStart;
        lead4 = step_end - (rate << 2);
        window_lo = step_end - (rate << 1);
        window_lo2 = window_lo;
        step_end += ((rate << 1) + rate) << 1;

        if (body_b->progress < step_end)
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;

        if ((HERO_WORK(body_b)->timing >> 12) != 0)
            goto after_zero;

        if (step_reached(body_b, lead4))
        {
            if ((gWorld->flagsC.byte & 8) != 0)
                body_speed_30(body_a, body_b, partner);
            else
                body_speed_100(body_a, body_b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(body_b, window_lo, step_end))
        {
            set_body_part((struct SpriteObj *)body_a, 0xFF000001, 8, -0x28, 0);
            if ((gSys.keys[1].pressed & 1) != 0)
            {
                body_set_pose(7, body_a, 8, -0x28);
                obj_free_parts((struct SpriteObj *)body_a);
                world_mode_set_bit4();
                if (!world_mode_other_keys(1))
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
            world_mode_set_bit4();
            HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x1000;
            if ((gWorld->flagsC.byte & 8) != 0)
                body_speed_100(body_a, body_b, partner);
            else
                body_speed_100(body_a, body_b, partner);
            display_flush();
            obj_free_parts((struct SpriteObj *)body_a);
            goto after_zero;
        }

        if (body_b->progress > step_end)
            goto after_zero;

        if ((gSys.keys[1].pressed & 0xFF000001) == 0)
        {
            if ((gSys.keys[1].pressed & 3) == 0)
                goto after_zero;
        }

        world_mode_set_bit4();
        if (world_mode_other_keys(0xFF000001))
            goto after_zero;

        HERO_WORK(body_b)->timing = (HERO_WORK(body_b)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        body_set_pose(6, body_a, 8, -0x28);

    after_zero:
        {
            s32 timing_mode = HERO_WORK(body_b)->timing >> 12;

            if (timing_mode != 0 && step_in_window(body_b, window_lo2, step_end) && timing_mode > 1)
            {
                void (*fn)(struct Actor *);

                HERO_WORK(body_b)->timing &= 0xFFF;
                fn = hero_a_start_anim_2032;
                body->state = (void (*)(struct Actor *))fn;
                fn(body);
                return;
            }
        }
    }

    if (step_reached_exit(body_b, window_lo))
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0x10, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xC, 0x2032, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
    }
    if (step_reached(body_b, step_end))
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 1, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            body_a->sprite->flags.bits.mode = 0;
        }
    }

    if ((body_b->flags & 0x20) != 0)
    {
        struct ActorPart *data;
        struct Sprite *sprite;
        s16 *span;
        s32 mirror;

        set_slot_value(0x2E, -1);
        ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 0;
        if (partner->part->hp == 0)
            obj_stop(partner);
        set_slot_value(0x53, -1);

        if (HERO_MODE_ACTIVE(body_b->mode))
        {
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
            mirror = 0;
            span = &HERO_WORK(body_b)->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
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
            mirror = 0;
            span = &HERO_WORK(body_a)->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            enter_finish_rebuild(body_a);
        }
    }
}

/* sprite_set_action() arg for a hero whose pose is set (normal images), and for one with no pose (-1). */
#define HERO_ACTION_ARG_POSE 0x204D
#define HERO_ACTION_ARG_NO_POSE 0x2000

/* The two possible drops: their chance weights and the items they give (kind << 7 | index). */
struct HeroDrops
{
    u8 filler0[0x28];
    u16 weight0 : 5;
    u16 item0 : 11;
    u16 weight1 : 5;
    u16 item1 : 11;
};

/* gItemTable rows (0x10 bytes) and gRowTable / gRowTableC rows (0x14 bytes). */
struct HeroItemRow
{
    u8 filler0[0x02];
    u8 fx;
    u8 filler3[0x0C - 0x03];
    u32 **names;
};

struct HeroTextRow
{
    u32 **names;
    u8 filler4[0x14 - 0x04];
};

/* Actor.flags78 bits 5-7. */
struct Hero78Bits
{
    u8 lo : 5;
    u8 hi : 3;
};

/* HeroSprite.flags bit: the current animation has finished. */
#define SPRITE_FLAG_ANIM_DONE 0x08


/* Window frame values (0x99) for the three body chains, layer 9 for every listed sprite. */
static inline void frames_win(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    struct Actor *p;
    struct HeroLayer *l;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x99;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x99;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x99;
        p = p->child;
    }
    l = (struct HeroLayer *)gWorld->layers;
    while (l != 0)
    {
        if (l->sprite != 0)
            l->sprite->animSpeed = 9;
        l = l->next;
    }
}

/* Full frame values (0x100) for the three body chains, layer 0x10 for every listed sprite. */
static inline void frames_full(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    struct Actor *p;
    struct HeroLayer *l;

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
    l = (struct HeroLayer *)gWorld->layers;
    while (l != 0)
    {
        if (l->sprite != 0)
            l->sprite->animSpeed = 0x10;
        l = l->next;
    }
}

/* Pair-move state: steps both heroes until hero A has caught up with hero B (A's X at or past
   B's). Then both heroes still on the field take their jump actions, hero A's destination is
   set 0x30 units above the partner (its position plus its offsets), the low 12 bits of timer2
   (the effect-pending count) are set to 1 and hero_a_walk_toward_partner takes over. */
void hero_a_copy_partner_pos(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;
    u32 high_bits;
    u32 timer2;

    step_motion(body_a);
    step_motion(body_b);
    if (body_a->posX >= body_b->posX)
    {
        set_slot_value(0xAE, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xB, 0x2032, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xF, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        body_a->targetX = partner->posX + (partner->ofsX << 8);
        body_a->targetY = partner->posY + (partner->ofsY << 8);
        body_a->targetZ = partner->posZ + (partner->ofsZ << 8) + 0x3000;
        timer2 = body_a->timer2;
        high_bits = 0xFFFFF000;
        high_bits &= timer2;
        body_a->timer2 = high_bits | 1;
        body->state = (void (*)(struct Actor *))hero_a_walk_toward_partner;
    }
}

/* Pair-move state: eases hero A toward the destination hero_a_copy_partner_pos set
   (9/10 of its position plus 1/10 of the destination, averaged with its last offset),
   lifts it one unit a frame and carries hero B along. When the offset from its target
   gets short it spawns effect 0x2FBA once; when it is under 9 both heroes take their
   landing actions and hero A drops onto the partner (hero_a_drop_and_land_with_b). */
void hero_a_walk_toward_partner(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;
    s32 eased_x;
    s32 eased_y;
    s32 dist;

    eased_x = (body_a->posX * 0xE6 + body_a->targetX * 0x1A) / 0x100;
    eased_y = (body_a->posY * 0xE6 + body_a->targetY * 0x1A) / 0x100;

    body_a->posX += (eased_x - body_a->baseX + body_a->dx) / 2;
    body_a->posY += (eased_y - body_a->baseY + body_a->dy) / 2;
    body_a->posZ += 0x100;
    body_b->posX = body_a->posX;
    body_b->posY = body_a->posY;
    body_b->posZ = body_a->posZ;
    body_a->dx = body_a->posX - body_a->baseX;
    body_a->dy = body_a->posY - body_a->baseY;

    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(body_a->dx * body_a->dx
                                                  + body_a->dy * body_a->dy);
    if (dist < 0x10 && (body_a->timer2 & 0xFFF))
    {
        /* the low 12 bits are the "effect pending" count hero_a_copy_partner_pos set */
        u32 high_bits = 0xFFFFF000;

        body_a->timer2 &= high_bits;
        effect_spawn_at(0x2FBA, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100 - 14, body_a);
    }
    if (dist < 9)
    {
        set_slot_value(0x8E, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xA, 0x2032, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xE, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        body_a->dh = body_a->posZ - body_a->baseZ;
        body_a->targetZ = partner->posZ + (partner->ofsZ << 8);
        body_a->paramA8 = 1;
        body->state = (void (*)(struct Actor *))hero_a_drop_and_land_with_b;
    }
}

/* Pair-move state after hero_a_walk_toward_partner: hero A (carrying hero B along) falls onto
   the partner. Its vertical speed is damped to 217/256 and pulled down by gravity (0x4CCC/256)
   each frame. While the button window (link) is open, pressing A or B gives hero B pose 0x16
   once. When A reaches the height set on the partner it lands: hero B, if on the field, gets a
   new rate (0x4000 / 11) and its progress reset, A's speed is halved and hero_a_fall_settle_211c
   takes over. */
void hero_a_drop_and_land_with_b(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    s32 vel;

    if ((u32)body_a->paramA8 != 0)
    {
        if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
        {
            body_set_pose(6, body_b, 0x16, 0);
            body_a->paramA8 = 0;
        }
    }
    vel = body_a->dh * 217 - 0x4CCC;
    if (vel < 0)
        vel += 0xFF;
    body_a->dh = vel >> 8;
    body_a->posZ += body_a->dh;
    body_b->posZ = body_a->posZ;
    if (body_a->targetZ >= body_a->posZ)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 11);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body_a->param9C = 0;
        body_a->paramA0 = 1;
        body_a->dh = body_a->dh / 2;
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_a_fall_settle_211c;
    }
}

/* Hero A's fall-and-settle step: A drops with its velocity damped, the partner's sprite scale
   follows B's height, and once B's progress reaches the end the frames are drawn and the
   fall either ends (timer phase 1) or switches to the key-toggle state. */
void hero_a_fall_settle_211c(struct Actor *body)
{
    struct ActorPart *heroA;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct Actor *partner;
    s32 end;
    s32 zero;
    s32 full;
    s32 vel;
    s32 newVel;
    void (*fn)(struct Actor *);

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    bodyB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    end = 0x4000;
    zero = 0;
    full = 0x4000;
    state_stack_advance_progress(bodyB);
    vel = heroA->body.dh;
    if ((s16)partner->sprite->scale < 0xA0)
        newVel = vel / 2;
    else
        newVel = vel * 0xF3 / 0x100;
    bodyA->dh = newVel;
    bodyA->posZ += bodyA->dh;
    bodyB->posZ = bodyA->posZ;
    partner->sprite->scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(bodyB->posZ - partner->posZ, partner->ofsZ);

    if ((u32)bodyA->paramA8 == 0)
        goto flags;

    if (bodyB->progress < end)
        ((struct HeroFlagBits *)&bodyB->flags)->active = 0;

    if ((HERO_WORK(bodyB)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(bodyB, 0))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            frames_win(bodyA, bodyB, partner);
        else
            frames_full(bodyA, bodyB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(bodyB, zero, full))
    {
        set_body_part((struct SpriteObj *)bodyB, 3, 0, -0x10, 1);
        if ((gSys.keys[1].pressed & 3) != 0)
            HERO_WORK(bodyB)->timing = (HERO_WORK(bodyB)->timing & 0xFFF) | 0x2000;
    }

    if ((HERO_WORK(bodyB)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(bodyB, end))
    {
        gWorld->mode.bits.f45 |= 3;
        HERO_WORK(bodyB)->timing = (HERO_WORK(bodyB)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            frames_full(bodyA, bodyB, partner);
        else
            frames_full(bodyA, bodyB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)bodyB);
        goto after_zero;
    }

    if (bodyB->progress > end)
        goto after_zero;
    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;
    gWorld->mode.bits.f45 |= 3;
    if ((gWorld->mode.bits.f45 & ~3) != 0)
        goto after_zero;
    HERO_WORK(bodyB)->timing = (HERO_WORK(bodyB)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        frames_full(bodyA, bodyB, partner);
    else
        frames_full(bodyA, bodyB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)bodyB);

after_zero:
    {
        s32 tmode = HERO_WORK(bodyB)->timing >> 12;

        if (tmode != 0 && step_in_window(bodyB, full, end) && tmode > 1)
        {
            HERO_WORK(bodyB)->timing &= 0xFFF;
            fn = hero_a_key_toggle_step;
            body->state = (void (*)(struct Actor *))fn;
            fn(body);
            return;
        }
    }

flags:
    if ((HERO_WORK(bodyB)->timing >> 12) == 2 && (gSys.keys[1].pressed & (u32)bodyA->paramA0) != 0)
    {
        bodyA->param9C++;
        bodyA->paramA0 ^= 3;
    }
    if ((bodyB->flags & 0x20) != 0)
        body->state = (void (*)(struct Actor *))hero_b_bind_partner_fx;
}

/* Pair-action state: waits for hero B's sprite animation to finish (sprite flag 8), then
   ends the bind on the partner: runs contact script 0x040308A8 between B and the partner,
   spawns effect 0x70B on the partner if it is still showing or flagged, puts both heroes that
   stand on the field (mode 2 or 4) into action 5, mirrors B and sends it 0x28 units right and
   up, then hands over to hero_pair_scale_and_settle. */
void hero_b_bind_partner_fx(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = world->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    s32 fx_x;
    s32 fx_y;
    s32 fx_z;

    if ((body_b->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroFlag111Bits *)&partner->part->unk111)->bit1 = 0;
        ((struct HeroCcBits *)&body_b->cc)->low = 0;
        body_b->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040308A8);
        body_b->count++;

        /* Effect at the partner's position (8.8 fixed point plus its sprite offset). */
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            fx_x = partner->baseX / 0x100 + partner->ofsX;
            fx_y = partner->baseY / 0x100 + partner->ofsY;
            fx_z = partner->baseZ / 0x100 + partner->ofsZ;
            effect_spawn_at(0x70B, fx_x, fx_y, fx_z, partner);
        }

        /* Action 5 for each hero on the field: animation 0x2000 without a pose, else 0x204D. */
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 1;

        /* Hero B moves 0x28 units right of where it stands and 0x28 up. */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            place_targets(body_b, body_b->baseX / 0x100 + body_b->ofsX + 0x28,
                          body_b->baseY / 0x100 + body_b->ofsY, 0, -1);
            body_b->arcHeight = body_b->baseZ / 0x100 + 0x28;
            set_motion_offsets(body_b, 0x600);
        }
        body_a->targetX = body_a->posX;
        body->state = (void (*)(struct Actor *))hero_pair_scale_and_settle;
    }
}

/* Hero pair: grows the partner's sprite back to full scale (0x100), keeps hero A level with hero B
   beside it, and once hero B's step reaches its ratio, switches both heroes to their pose. When hero B
   is flagged (0x20) it sets the slot off, resets the sprite scale, spawns an effect on each hero and
   hands over to pair_end_place_both_b. */
void hero_pair_scale_and_settle(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = world->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    register s32 ratio asm("r2");
    s32 inRange;
    s32 progress;
    s32 ratioLo;
    s32 ratioHi;
    u16 scale;

    step_motion(body_b);
    scale = partner->sprite->scale;
    if ((s16)partner->sprite->scale <= 0xFF)
    {
        partner->sprite->scale = scale + 8;
        if ((s16)partner->sprite->scale > 0x100)
            partner->sprite->scale = 0x100;
    }
    body_a->posX = body_a->targetX * 2 - body_b->posX;
    body_a->posY = body_b->posY;
    body_a->posZ = body_b->posZ;
    ratioLo = body_b->dhStep;
    ratioHi = body_b->ground;
    ratio = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ratioHi << 14, ratioLo);

    if (HERO_WORK(body_b)->step <= ratio)
    {
        s16 *progressPtr = &body_b->progress;

        progress = *progressPtr;
        inRange = 1;
        if (progress >= ratio)
            goto in_range_done;
    }
    inRange = 0;
in_range_done:
    if (inRange)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 6, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
    }
    if ((body_b->flags & 0x20) != 0)
    {
        s32 noPose = -1;

        set_slot_value(0x2E, noPose);
        partner->sprite->scale = 0x100;
        effect_spawn_at(0x1E, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
        effect_spawn_at(0x1E, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, body_a);
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->part->slot == noPose)
                sprite_set_action((struct SpriteObj *)body_a, 8, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 8, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 8, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 8, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))pair_end_place_both_b;
    }
}

/* Waits for hero B's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void pair_end_place_both_b(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = world->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    u8 *mode;
    s16 *span;
    s32 mirror;
    s32 home_x;
    s32 home_y;
    s32 home_z;
    s32 fixed;

    if ((body_b->sprite->flags.byte & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            /* home position, 24.8 fixed point to whole units (rounding toward zero) */
            data = body_b->part;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            home_x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            home_y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            home_z = fixed >> 8;
            place_targets(body_b, home_x, home_y, home_z, -1);
            set_motion_start(body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            mirror = 0;
            span = &HERO_WORK(body_b)->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            body_b->sprite->flags.bits.mode = 0;
        }
        mode = &body_b->mode;
        if (HERO_MODE_ACTIVE(*mode))
        {
            body_b->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_b);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->part;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            home_x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            home_y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            home_z = fixed >> 8;
            place_targets(body_a, home_x, home_y, home_z, -1);
            set_motion_start(body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            mirror = 0;
            span = &HERO_WORK(body_a)->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            body_a->sprite->flags.bits.mode = 0;
        }
        mode = &body_a->mode;
        if (HERO_MODE_ACTIVE(*mode))
        {
            body_a->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_a);
        }
    }
}

/* Pair-move state: counts the button presses made in alternation (A, then B, then A...:
   pressMask flips between A_BUTTON and B_BUTTON) while hero A's animation plays. When the
   animation ends, hero A, if on the field, gets a new rate (0x4000 / 0x50) and its progress
   reset, and hero_pair_attach_2dac takes over. */
void hero_a_key_toggle_step(struct Actor *body)
{
    struct World *world = gWorld;
    struct ActorPart *hero_a = world->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    s32 rate;

    if ((gSys.keys[1].pressed & (u32)body_a->paramA0) != 0)
    {
        body_a->param9C++;
        body_a->paramA0 ^= A_BUTTON | B_BUTTON;
    }
    if ((body_a->sprite->flags.byte & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x50);
            body_a->motionStart = rate;
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_pair_attach_2dac;
    }
}

extern const u8 gAttachPhaseTable[];
extern const struct HeroItemRow gItemTable[];
extern const struct HeroTextRow gRowTable[];
extern const struct HeroTextRow gRowTableC[];
void *memcpy(void *dst, const void *src, unsigned long n);
u32 mt19937_next(void);
u32 rand_below(u32 n, u32 rnd);
/* Attach step of a hero pair: while A is pressed, body_a presses its way to the
   partner's drop, and when the press count is high enough the partner gives up
   an item (a reward for the slot machine), and the attach ends with the pair arriving. */
void hero_pair_attach_2dac(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;
    struct HeroDrops *drops;
    struct Actor *fx_obj;
    s32 weight_total;
    u32 item_id;
    u32 item_kind;
    u32 fx_id;
    s32 fx_x;
    s32 fx_y;
    s32 fx_z;
    u8 phase[3];

    state_stack_advance_progress(body_a);
    drops = (struct HeroDrops *)partner->part->info;
    weight_total = drops->weight1 + drops->weight0;
    if (weight_total != 0 && (gSys.keys[1].pressed & (u32)body_a->paramA0) != 0)
    {
        body_a->param9C++;
        body_a->paramA0 ^= A_BUTTON | B_BUTTON;
        memcpy(phase, gAttachPhaseTable, 3);
        if ((partner->part->dropState & 0x180) == 0
            && MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(phase[gWorld->flags2BF.byte >> 6] * 8, weight_total + 4) < (s32)(u32)body_a->param9C)
        {
            body_a->paramA0 = 0;
            if ((gWorld->flagsC.byte & 8) != 0)
                frames_full(body_a, body_b, partner);
            else
                frames_full(body_a, body_b, partner);
            obj_free_parts((struct SpriteObj *)body_b);
            display_flush();
            body_set_pose(2, body_a, 0x28, -0x18);
            /* roll the drop: weight0 is the common item, weight1 the rare one */
            if (drops->weight0 <= rand_below(weight_total, mt19937_next()))
                item_id = drops->item1;
            else
                item_id = drops->item0;
            apply_slot_reward(item_id, 1);
            partner->part->dropState = (partner->part->dropState & ~0x180) | 0x80;
            fx_id = 0;
            item_kind = item_id >> 7;
            if (item_kind == 4)
            {
                fx_id = gItemTable[item_id & 0x7F].fx + 0x4188;
                show_slot4_text_left((void *)(*gItemTable[item_id & 0x7F].names[gSys.lang]));
                set_slot_value(0x67, -1);
            }
            else if (item_kind == 1)
            {
                fx_id = 0x4193;
                show_slot4_text_left((void *)(*gRowTableC[item_id & 0x7F].names[gSys.lang]));
                set_slot_value(0x67, -1);
            }
            else if (item_kind == 2)
            {
                fx_id = 0x4194;
                show_slot4_text_left((void *)(*gRowTable[item_id & 0x7F].names[gSys.lang]));
                set_slot_value(0x67, -1);
            }
            if (fx_id != 0)
            {
                /* the item's effect object starts at the partner's position */
                fx_obj = (struct Actor *)obj_spawn_linked((struct PoolObj *)body_a, fx_id, (struct PoolObj *)0);
                fx_obj->posX = partner->posX + (partner->ofsX << 8);
                fx_obj->posY = partner->posY + (partner->ofsY << 8);
                fx_obj->posZ = partner->posZ + (partner->ofsZ << 8);
                ((struct Hero78Bits *)&fx_obj->flags78)->hi = 1;
                if (HERO_MODE_ACTIVE(fx_obj->mode))
                    fx_obj->state = (void (*)(struct Actor *))body_set_target_offset;
            }
        }
    }
    if ((body_a->flags & 0x20) != 0)
    {
        set_slot_value(0x55, -1);
        if ((gWorld->flagsC.byte & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        obj_free_parts((struct SpriteObj *)body_b);
        display_flush();
        ((struct HeroFlag111Bits *)&partner->part->unk111)->bit1 = 0;
        ((struct HeroCcBits *)&body_b->cc)->low = 0;
        body_b->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040308A8);
        body_b->count++;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            fx_x = partner->baseX / 0x100 + partner->ofsX;
            fx_y = partner->baseY / 0x100 + partner->ofsY;
            fx_z = partner->baseZ / 0x100 + partner->ofsZ;
            effect_spawn_at(0x2E47, fx_x, fx_y, fx_z, partner);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 1;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, body_b->baseX / 0x100 + body_b->ofsX + 0x28,
                          body_b->baseY / 0x100 + body_b->ofsY, 0, -1);
            body_b->arcHeight = body_b->baseZ / 0x100 + 0x28;
            set_motion_offsets(body_b, 0x600);
        }
        body_a->targetX = body_a->posX;
        body->state = (void (*)(struct Actor *))hero_pair_arrive;
    }
}

/* Pair step while hero A is brought in beside hero B: moves B, scales the partner's sprite back to full size,
 * mirrors A across B, and once B's approach ratio is reached switches both heroes to their landing action.
 * When B gets the arrival flag (0x20), spawns the landing effects on both and hands over to hero_pair_finish. */
void hero_pair_arrive(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = world->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    register s32 ratio asm("r2");
    s32 inRange;
    s32 progress;
    s32 ratioLo;
    s32 ratioHi;
    u16 scale;

    step_motion(body_b);
    scale = partner->sprite->scale;
    if ((s16)partner->sprite->scale <= 0xFF)
    {
        partner->sprite->scale = scale + 8;
        if ((s16)partner->sprite->scale > 0x100)
            partner->sprite->scale = 0x100;
    }
    body_a->posX = body_a->targetX * 2 - body_b->posX;
    body_a->posY = body_b->posY;
    body_a->posZ = body_b->posZ;
    ratioLo = body_b->dhStep;
    ratioHi = body_b->ground;
    ratio = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ratioHi << 14, ratioLo);

    if (HERO_WORK(body_b)->step <= ratio)
    {
        s16 *progressPtr = &body_b->progress;

        progress = *progressPtr;
        inRange = 1;
        if (progress >= ratio)
            goto in_range_done;
    }
    inRange = 0;
in_range_done:
    if (inRange)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 6, HERO_ACTION_ARG_NO_POSE, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 6, HERO_ACTION_ARG_POSE, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 6, HERO_ACTION_ARG_NO_POSE, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 6, HERO_ACTION_ARG_POSE, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
    }
    if ((body_b->flags & 0x20) != 0)
    {
        s32 minus1 = -1;

        set_slot_value(0x2E, minus1);
        partner->sprite->scale = 0x100;
        effect_spawn_at(0x1E, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
        effect_spawn_at(0x1E, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, body_a);
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->part->slot == minus1)
                sprite_set_action((struct SpriteObj *)body_a, 8, HERO_ACTION_ARG_NO_POSE, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 8, HERO_ACTION_ARG_POSE, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 8, HERO_ACTION_ARG_NO_POSE, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 8, HERO_ACTION_ARG_POSE, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_pair_finish;
    }
}

/* HeroSprite.flags bit 3: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* Actor.flags bit 5: the body's motion has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20




/*
 * Once hero B's animation has finished (sound 0x53), sends hero B and then hero A back to
 * their home positions (data->target, in pixels) at speed 0x400, each in its standing pose
 * (0x2002, or 0x204F when it has a pose) facing the way its span says, and leaves both
 * waiting in enter_finish_rebuild for the walk to end.
 */
void hero_pair_finish(struct Actor *body)
{
    struct Actor *bodyA;
    struct ActorPart *heroB;
    struct Actor *bodyB;
    struct ActorPart *data;
    s32 t;
    s32 homeX;
    s32 homeY;
    s32 homeH;
    s16 *span;

    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    if (bodyB->sprite->flags.byte & HERO_SPRITE_ANIM_DONE)
    {
        set_slot_value(0x53, -1);

        /* hero B */
        if (HERO_MODE_ACTIVE(heroB->body.mode))
        {
            data = bodyB->part;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets(bodyB, homeX, homeY, homeH, -1);
            set_motion_start(bodyB, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            if (bodyB->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = (span = &HERO_WORK(bodyB)->span.a)[0] >= span[1];
            bodyB->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->state = 0;
            enter_finish_rebuild(bodyB);
        }

        /* hero A */
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            data = bodyA->part;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets(bodyA, homeX, homeY, homeH, -1);
            set_motion_start(bodyA, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = (span = &HERO_WORK(bodyA)->span.a)[0] >= span[1];
            bodyA->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }
    }
}

/* For an active body (HERO_MODE_ACTIVE), sets its targets to its whole-pixel target position plus its sprite
 * offset (the x target 30 px further left), sets its height to the target z plus 40 px and starts its motion
 * offsets at speed 0x600. Then the body moves on to body_step_reset_pose. */
void body_set_target_offset(struct Actor *body)
{
    s32 roundX;
    s32 roundY;
    s32 roundZ;
    s32 spotX;
    s32 spotY;

    if (HERO_MODE_ACTIVE(body->mode))
    {
        roundX = body->baseX;
        if (roundX < 0)
        {
            roundX += 0xff;
        }
        spotX = (roundX >> 8) + body->ofsX - 0x1e;
        roundY = body->baseY;
        if (roundY < 0)
        {
            roundY += 0xff;
        }
        spotY = (roundY >> 8) + body->ofsY;
        place_targets(body, spotX, spotY, 0, -1);
        roundZ = body->baseZ;
        if (roundZ < 0)
        {
            roundZ += 0xff;
        }
        body->arcHeight = (roundZ >> 8) + 0x28;
        set_motion_offsets(body, 0x600);
    }
    body->state = (void (*)(struct Actor *))body_step_reset_pose;
}

/* Steps the body's motion each frame. Once its motion has reached the target (HERO_FLAG_MOTION_DONE),
 * releases the sprite from the active list and moves on to hero_pair_end_when_idle. */
void body_step_reset_pose(struct Actor *body)
{
    step_motion(body);
    if ((body->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        obj_detach_active(body->sprite);
        body->state = (void (*)(struct Actor *))hero_pair_end_when_idle;
    }
}

/* Starts hero A's 0x2032 animation: sets two top bits of the world mode, then, if hero A's body is
   drawn, starts its action 8 and sets its sprite mode. The body then moves to
   hero_a_anim_2032_sprite, which waits for the animation to finish. */
void hero_a_start_anim_2032(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *bodyA;

    {
        s32 mode = world->mode.byte;

        mode |= 0xC0;
        world->mode.byte = mode;
    }
    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        sprite_set_action((struct SpriteObj *)bodyA, 8, 0x2032, 0);
        bodyA->sprite->flags.bits.mode = 1;
    }
    body->state = (void (*)(struct Actor *))hero_a_anim_2032_sprite;
}

/* Sets the body's state to hero_pair_place_b_beside_a, which places hero B beside hero A. */
void hero_b_steps(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))hero_pair_place_b_beside_a;
}

/* Sets the body's state to hero_b_take_target_pose, which has hero B take its target pose. */
void hero_b_set_take_target_state(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))hero_b_take_target_pose;
}

/* Sets up hero B's fall: its timer and fall speed (unkB2) both get 0x400, then the body goes on to
 * hero_b_fall_and_land. */
void hero_b_set_fall_timers(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;

    HERO_WORK(body_b)->timing = 0x400;
    body_b->dh = 0x400;
    body->state = (void (*)(struct Actor *))hero_b_fall_and_land;
}

/*
 * Hero A's step while hero B walks in beside its partner. Moves hero B; once its flag 0x20 is
 * set (it has arrived), spawns the landing effect, plays sound 0x30, shifts hero B 0x120 px
 * right of its spot, lands it at the partner's height, and hands hero A to hero_b_place_beside_partner.
 */
void hero_b_enter_side(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *heroB = &world->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;

    step_motion(heroB);
    if ((heroB->flags & 0x20) != 0)
    {
        effect_spawn_at(0x2FF9, heroB->posX / 0x100, heroB->posY / 0x100, heroB->posZ / 0x100, heroB);
        set_slot_value(0x30, -1);
        heroB->posX += 0x12000;
        heroB->baseX = heroB->posX;
        heroB->baseY = heroB->posY = partner->posY;
        body->state = (void (*)(struct Actor *))hero_b_place_beside_partner;
    }
}

/* Runs while the body waits on hero A: steps hero A's motion, and once its flag 0x20 is set, stops
   its animation if it is in mode 2 or 4 (back to the idle frame, no mirror) and moves on to
   hero_a_step_16_b_idle. */
void hero_a_stop_anim(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *heroA = &world->slots[HERO_SLOT_A]->body;

    step_motion(heroA);
    if ((heroA->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            sprite_set_action((struct SpriteObj *)heroA, 0, -1, 0);
            ((struct HeroMirrorBits *)&heroA->sprite->mirror)->flip = 0;
            heroA->sprite->flags.bits.mode = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_step_16_b_idle;
    }
}

/* Waits as the pair's last state. Once neither hero has a state left (both are idle), it frees the
 * slot-4 tiles and releases this body. */
void hero_pair_end_when_idle(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;

    if ((void (*)(struct Actor *))body_a->state == 0 && (void (*)(struct Actor *))body_b->state == 0)
    {
        release_slot4_tiles();
        obj_release((struct PoolObj *)body);
    }
}

/*
 * State while hero B steps and hero A plays the 0x2032 animation. Once hero A's sprite flag
 * bit 3 is set, the slot value 0x53 is cleared, hero A switches to action 9 with sprite mode 1
 * if its mode field (bits 1-2) is 1 or 2, and the state moves on to hero_a_copy_partner_pos.
 */
void hero_a_anim_2032_sprite(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;

    step_motion(body_b);
    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 9, 0x2032, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_copy_partner_pos;
    }
}
