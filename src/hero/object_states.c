/* Hero B's object-link states: the timed partner place, the walk back home, and its hits and
 * knock-backs on linked objects. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/sprite.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/hero_span.h"
#include "struct/sys.h"
#include "struct/hero_cc_bits.h"
#include "system/ram_routines.h"
#include "actor/owner_moves.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "structs.h"

extern struct World *gWorld;

// Sets the top two bits of the world's mode byte, then (when hero A is in mode 2 or 4) sends
// hero A 30 px back from its target point at speed 0x300 in its idle pose, facing right, and
// lets it finish its turn. Hero B copies positions next (hero_b_copy_pos).
void hero_a_mode_place_finish(struct Actor *body)
{
    struct Actor *body_a;
    s32 worldMode;

    worldMode = gWorld->mode.byte;
    worldMode |= 0xC0;
    gWorld->mode.byte = worldMode;
    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        place_targets(body_a, body_a->baseX / 0x100 + body_a->ofsX - 0x1E,
                      body_a->baseY / 0x100 + body_a->ofsY, 0, -1);
        set_motion_start(body_a, 0x300);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        {
            struct Sprite *sprite;
            s16 *span;
            s32 mirror;

            /* face by its span: mirrored unless span.a < span.b */
            sprite = body_a->sprite;
            mirror = 0;
            span = &HERO_WORK(body_a)->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
        }
        body_a->sprite->flags.bits.mode = 0;
    }
    ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        body_a->state = 0;
        enter_finish_rebuild(body_a);
    }
    body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_b_copy_pos;
}

/* Waits until hero A has finished its turn (no state left). Then plays sound 0x2E, starts hero B's
   timed progress over 32 frames and hero A's action 0x2024 (each only if that hero can still act),
   and moves on to hero_b_step_window_d72e4. */
void hero_b_start_step32_then_next(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    u32 stateA = (u32)(void (*)(struct Actor *))body_a->state;

    if (stateA == 0)
    {
        set_slot_value(0x2E, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x20);
            body_b->progress = stateA; /* 0 */
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_b_step_window_d72e4;
    }
}

extern struct Sys gSys;


/* Hero B steps through the window: frame and layer values when the progress passes the first mark,
   a body part and pose for hero A on the A key, the timer mode at the end of the step, then the
   next state. */
void hero_b_step_window_d72e4(struct Actor *body)
{
    struct Actor *a;
    struct Actor *b;
    struct Actor *partner;
    s32 mark;
    s32 full;
    s32 rate;
    s32 lead14;
    s32 lead12;
    s32 tmode;
    u32 modeBits;
    void (*fn)(struct Actor *);

    a = &gWorld->slots[HERO_SLOT_A]->body;
    b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    mark = 0x4000;
    full = 0x4000;
    state_stack_advance_progress(b);
    rate = (s16)b->motionStart;
    lead14 = mark - rate * 14;
    mark -= rate * 12;
    lead12 = mark;

    if (b->progress < full)
    {
        ((struct HeroFlagBits *)&b->flags)->active = 0;
    }

    /* The marks before the end of the step only count while no timer mode is set. */
    do
    {
        if ((HERO_WORK(b)->timing >> 12) != 0)
            break;

        if (step_reached(b, lead14))
        {
            if ((gWorld->flagsC.byte & 8) != 0)
                body_speed_30(a, b, partner);
            else
                body_speed_100(a, b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(b, mark, full))
        {
            set_body_part((struct SpriteObj *)a, 1, -8, -0x24, 0);
            if ((gSys.keys[1].pressed & 1) != 0)
            {
                body_set_pose(1, a, 0x2E, -8);
                obj_free_parts((struct SpriteObj *)a);
                world_mode_set_bit4();
                if (!world_mode_bit3())
                {
                    if ((gWorld->flagsC.byte & 8) != 0)
                        body_speed_100(a, b, partner);
                    else
                        body_speed_100(a, b, partner);
                    display_flush();
                }
                HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x2000;
            }
        }
    } while (0);

    if ((HERO_WORK(b)->timing >> 12) != 0)
        goto finish;

    if (step_reached(b, full))
    {
        world_mode_set_bit4();
        HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a);
        goto finish;
    }

    if (b->progress > full)
        goto finish;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto finish;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto finish;

    HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a, b, partner);
    else
        body_speed_100(a, b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a);
    body_set_pose(6, a, 0x2E, -8);

finish:
    tmode = HERO_WORK(b)->timing >> 12;
    if (tmode != 0 && step_in_window(b, lead12, full) && tmode > 1)
    {
        HERO_WORK(b)->timing &= 0xFFF;
        fn = hero_pair_spawn_fx_anim_next;
        body->state = (void (*)(struct Actor *))fn;
        fn(body);
        return;
    }

    if (step_reached(b, mark))
    {
        modeBits = a->mode & 6;
        if (modeBits == 2 || modeBits == 4)
        {
            sprite_set_action((struct SpriteObj *)a, 1, 0x2024, 0);
            a->sprite->flags.bits.mode = 0;
        }
    }

    if ((b->flags & 0x20) == 0)
        return;

    set_slot_value(0xAF, -1);
    modeBits = a->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        sprite_set_action((struct SpriteObj *)a, 3, 0x2024, 0);
        a->sprite->flags.bits.mode = 1;
    }
    modeBits = b->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 6);
        b->progress = 0;
        ((struct HeroFlagBits *)&b->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_active_place_at_partner;
}

#define HERO_SPRITE_ANIM_DONE 8 // HeroSprite.flags: the current animation has finished

// Actor.mode: the body is shown and can be animated.
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)
extern const u8 gRoom149Layer1[];


/* Advances hero B's state-stack progress. When its motion ends: plays sound slot 0x11F, hero B (if on
 * the field) and its child take action 0xE, and hero B walks to 10 px left of the partner's target
 * point (plus the partner's offset) at speed 0x300; then the child-carrying step follows. */
void hero_b_active_place_at_partner(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;

    state_stack_advance_progress(body_b);
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x11F, -1);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xE, 0x2066, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if (body_b->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body_b->child, 0xE, 0x2095, 0);
            (body_b->child)->sprite->flags.bits.mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            place_targets(body_b, partner->baseX / 0x100 + partner->ofsX - 10,
                          partner->baseY / 0x100 + partner->ofsY, 0, -1);
            set_motion_start(body_b, 0x300);
        }
        body->state = (void (*)(struct Actor *))hero_b_link_partner_child_fx;
    }
}

// State step for hero B carrying its child object: the child follows hero B while it moves. When the
// motion ends it releases the child, resolves the contact with the partner, spawns effect 0x6C4 on
// the partner if it is still showing (or flag bit 1 of +0x111), and both switch to action 0xF.
// The contact flags word is a ROM constant the symbols take for gRoom149Layer1 + 0x40D.
void hero_b_link_partner_child_fx(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;
    s32 x;
    s32 y;

    step_motion(body_b);
    (body_b->child)->posX = body_b->posX;
    (body_b->child)->posY = body_b->posY;
    (body_b->child)->posZ = body_b->posZ;
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x55, -1);
        obj_release((struct PoolObj *)body_b->child);
        ((struct HeroCcBits *)&body_b->cc)->low = 0;
        body_b->scale = 0xE6;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, (s32)(gRoom149Layer1 + 0x40D));
        body_b->count++;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            x = partner->baseX / 0x100 + partner->ofsX;
            y = partner->baseY / 0x100 + partner->ofsY;
            effect_spawn_at(0x6C4, x, y, 0, partner);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xF, 0x2066, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        if (body_b->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body_b->child, 0xF, 0x2095, 0);
            (body_b->child)->sprite->flags.bits.mode = 0;
        }
        body->state = (void (*)(struct Actor *))hero_b_sprite_active_start_step16;
    }
}

/* Once hero B's sprite animation is done: if hero B is shown and can be animated, restart its
 * motion (rate and progress) and clear the progress-done flag. Then the state moves on to
 * hero_pair_active_place_a_finish. */
void hero_b_sprite_active_start_step16(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];

    if ((hero_b->body.sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            hero_b->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            hero_b->body.progress = 0;
            ((struct HeroFlagBits *)&hero_b->body.flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_pair_active_place_a_finish;
    }
}

/* Advances hero B's state-stack progress. When its motion ends: plays sound slot 0x53, and each
   hero in turn (A, then B) walks back to its home spot (its data's target, in 1/256 pixels), takes
   its idle action facing along its span, and clears its state to enter the finish rebuild. */
void hero_pair_active_place_a_finish(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct ActorPart *data;

    state_stack_advance_progress(body_b);
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x53, -1);
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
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
            {
                struct Sprite *sprite;
                s16 *span;
                s32 mirror;

                sprite = body_a->sprite;
                mirror = 0;
                span = &HERO_WORK(body_a)->span.a;
                if (span[0] >= span[1])
                    mirror = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            }
            body_a->sprite->flags.bits.mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_a);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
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
            {
                struct Sprite *sprite;
                s16 *span;
                s32 mirror;

                sprite = body_b->sprite;
                mirror = 0;
                span = &HERO_WORK(body_b)->span.a;
                if (span[0] >= span[1])
                    mirror = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_b);
        }
    }
}

/* Pair-move step: spawns effect 0x2FE6 at body's position (in pixels), hero A (if on the field)
   takes action 2 (animation 0x2024) and hero B action 0xC (0x2066), both with sprite mode 1, and
   B's child takes action 0xC (0x2095). The child's sprite mode then ends up 1 either way (the game
   writes it even when B has no child). hero_b_sprite_idle_start_step10 follows. */
void hero_pair_spawn_fx_anim_next(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;

    effect_spawn_at(0x2FE6, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
    /* mode bits 1-2 are 2 or 4 while the body is on the field */
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 2, 0x2024, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 0xC, 0x2066, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    if (body_b->child != NULL)
    {
        sprite_set_action((struct SpriteObj *)body_b->child, 0xC, 0x2095, 0);
        (body_b->child)->sprite->flags.bits.mode = 0;
    }
    (body_b->child)->sprite->flags.bits.mode = 1;
    body->state = (void (*)(struct Actor *))hero_b_sprite_idle_start_step10;
}

/* Once hero A's animation finishes: hero A goes back to its unmirrored idle action (0), hero B
 * starts a 10-frame progress run (rate 0x4000 / 10), and hero_b_active_partner_anim_place takes over. */
void hero_b_sprite_idle_start_step10(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0xFFFFFFFF, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 10);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_b_active_partner_anim_place;
    }
}

/* Pair-move state: advances hero B's motion. When it ends (flag 0x20): plays sound slot 0x41,
   hero B (if on the field) and its child take action 0xD, hero B walks to the partner's target
   spot plus its offsets (in pixels) at speed 0x300, the low 12 bits of B's timer are cleared and
   hero_b_step_d8164 takes over. */
void hero_b_active_partner_anim_place(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;
    s32 x;
    s32 y;

    state_stack_advance_progress(body_b);
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x41, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xD, 0x2066, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if (body_b->child != NULL)
        {
            sprite_set_action((struct SpriteObj *)body_b->child, 0xD, 0x2095, 0);
            (body_b->child)->sprite->flags.bits.mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = partner->baseX / 0x100;
            x += partner->ofsX;
            y = partner->baseY / 0x100;
            y += partner->ofsY;
            place_targets(body_b, x, y, 0, -1);
            set_motion_start(body_b, 0x300);
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_b_step_d8164;
    }
}


/* Hero B steps: its chain follows its position, frame and layer values at the marks around the
   end of the step, a body part and pose on the B key, then the link states for both heroes. */
void hero_b_step_d8164(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    struct Actor *child;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead;
    void (*nextState)(struct Actor *);

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    stepEnd = 0x4000;
    stepStart = 0x4000;
    step_motion(heroB);
    child = heroB->child;
    child->posX = heroB->posX;
    child->posY = heroB->posY;
    child->posZ = heroB->posZ;
    rate = (s16)heroB->motionStart;
    lead = stepEnd - (rate << 2);
    stepEnd += ((rate << 2) + rate) << 1;

    if (heroB->progress < stepEnd)
    {
        ((struct HeroActiveBits *)&heroB->flags)->active = 0;
    }

    if ((HERO_WORK(heroB)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroB, lead))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_25(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroB, stepStart, stepEnd))
    {
        set_body_part((struct SpriteObj *)heroB, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(2, heroB, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)heroB);
            world_mode_set_bit5();
            if ((gWorld->mode.bits.m2 & ~2) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(heroA, heroB, partner);
                else
                    body_speed_100(heroA, heroB, partner);
                display_flush();
            }
            HERO_WORK(heroB)->timing = (HERO_WORK(heroB)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(heroB)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroB, stepEnd))
    {
        world_mode_set_bit5();
        HERO_WORK(heroB)->timing = (HERO_WORK(heroB)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroB);
        goto after_zero;
    }

    if (heroB->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    HERO_WORK(heroB)->timing = (HERO_WORK(heroB)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroB);
    body_set_pose(6, heroB, 0x2E, 0);

after_zero:
    {
        s32 timerMode = HERO_WORK(heroB)->timing >> 12;
        if (timerMode != 0 && step_in_window(heroB, stepStart, stepEnd) && timerMode > 1)
        {
            HERO_WORK(heroB)->timing &= 0xFFF;
            nextState = (void (*)(struct Actor *))hero_b_unlink_a;
            body->state = (void (*)(struct Actor *))nextState;
            nextState(body);
            return;
        }
    }

    if ((heroB->flags & 0x20) == 0)
        return;

    set_slot_value(0x9B, -1);
    if (partner->baseZ == 0)
    {
        if ((partner->mode & 6) == 2 || (partner->mode & 6) == 4)
            partner->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_b_link_a;
    }
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroB, 0x12, 0x2066, 0);
        heroB->sprite->flags.bits.mode = 1;
    }
    if (heroB->child != 0)
    {
        sprite_set_action((struct SpriteObj *)heroB->child, 0x12, 0x2095, 0);
        (heroB->child)->sprite->flags.bits.mode = 0;
    }
    heroB->drawGroup = 0;
    heroB->drawDepth = 0;
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        heroB->motionStart = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 8);
        heroB->progress = 0;
        ((struct HeroActiveBits *)&heroB->flags)->active = 0;
    }
    partner->paramA8 = 1;
    body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_b_partner_place_height;
}

struct PartBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct Unk11Bits
{
    u8 low6 : 6;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct HighBitByte
{
    u8 low7 : 7;
    u8 high : 1;
};

struct Unk111Bit3
{
    u8 low3 : 3;
    u8 b3 : 1;
    u8 high4 : 4;
};

struct ActorInfo
{
    u8 filler0[0x1C];
    u8 flags1C; // 0x80: the root part of a linked actor
    u8 flags1D; // 0x10: can't be knocked back
};

/* ActorObj.flags79 bit set once the current motion (or state-stack progress) has finished. */
#define HERO_FLAG_MOTION_DONE 0x20

/* sprite_set_action arguments for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F
extern u8 gRoom149Layer0[];
extern u8 gText[];



/*
 * Hero B state: advances B's progress and, once obj's owner has a partner and B has risen above the
 * owner's base height (progress * B's height offset), links the owner (hero_b_link_a). When B's
 * motion is done, B jumps in an arc 0x20 high (speed 0x600) to the owner's base spot plus its
 * offsets (24 pixels to the left), B and its child take action 0x13 (0x2066 and 0x2095) and obj
 * moves on to hero_b_follow_child_pos_then_next.
 */
void hero_b_partner_place_height(struct Actor *obj)
{
    struct Actor *body = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *owner = obj->owner;
    u32 mode;

    state_stack_advance_progress(body);
    if ((struct Actor *)owner->paramA8 != 0 && (owner->baseZ << 6) < body->ofsZ * body->progress)
    {
        if (HERO_MODE_ACTIVE(owner->mode))
        {
            owner->state = (void (*)(struct Actor *))hero_b_link_a;
        }
    }
    if (body->flags & HERO_FLAG_MOTION_DONE)
    {
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            place_targets(body, owner->baseX / 0x100 + owner->ofsX - 24,
                          owner->baseY / 0x100 + owner->ofsY, 0, -1);
            body->arcHeight = 0x20; /* arc height */
            set_motion_offsets(body, 0x600);
        }
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            sprite_set_action((struct SpriteObj *)body, 0x13, 0x2066, 0);
            body->sprite->flags.bits.mode = 1;
        }
        if (body->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body->child, 0x13, 0x2095, 0);
            (body->child)->sprite->flags.bits.mode = 0;
        }
        obj->state = (void (*)(struct Actor *))hero_b_follow_child_pos_then_next;
    }
}

/*
 * Hero B state: steps B's jump while carrying its child along (the child takes B's position).
 * Once obj's owner has a partner and B is above the owner's base height, links the owner
 * (hero_b_link_a). When the jump has landed, plays sound 0x65, B takes action 0 (0x2005) and
 * obj moves on to hero_pair_active_finish_both.
 */
void hero_b_follow_child_pos_then_next(struct Actor *obj)
{
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *owner = obj->owner;
    u32 mode;

    step_motion(heroB);
    (heroB->child)->posX = heroB->posX;
    (heroB->child)->posY = heroB->posY;
    (heroB->child)->posZ = heroB->posZ;
    if ((struct Actor *)owner->paramA8 != 0 && owner->baseZ < heroB->posZ + heroB->ofsZ)
    {
        mode = owner->mode & 6;
        if (mode == 2 || mode == 4)
        {
            owner->state = (void (*)(struct Actor *))hero_b_link_a;
        }
    }
    if (heroB->flags & HERO_FLAG_MOTION_DONE)
    {
        set_slot_value(0x65, -1);
        mode = heroB->mode & 6;
        if (mode == 2 || mode == 4)
        {
            sprite_set_action((struct SpriteObj *)heroB, 0, 0x2005, 0);
            heroB->sprite->flags.bits.mode = 1;
        }
        obj->state = (void (*)(struct Actor *))hero_pair_active_finish_both;
    }
}

/*
 * Hero pair state: once hero B's pose has finished (pose flag 8), releases B's child, clears slot
 * 0x53 and, for hero A and then hero B (each only in mode 2 or 4), sends the hero to its part's
 * target position (8.8 fixed point, speed 0x400), sets the standing action (0x2002, or 0x204F
 * when it has a slot), faces it along the two halves of its targetX word, clears its pose mode
 * and hands it to enter_finish_rebuild.
 */
void hero_pair_active_finish_both(struct Actor *obj)
{
    struct ActorPart *heroA;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct ActorPart *part;
    s16 *facing;
    s32 fixed;
    s32 x;
    s32 y;
    s32 h;

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    bodyB = &gWorld->slots[HERO_SLOT_B]->body;
    if (bodyB->sprite->flags.byte & 8)
    {
        obj_release((struct PoolObj *)bodyB->child);
        set_slot_value(0x53, -1);

        /* hero A */
        if ((heroA->body.mode & 6) == 2 || (heroA->body.mode & 6) == 4)
        {
            part = bodyA->part;
            fixed = part->targetX;
            if (fixed < 0)
                fixed += 0xff;
            x = fixed >> 8;
            fixed = part->targetY;
            if (fixed < 0)
                fixed += 0xff;
            y = fixed >> 8;
            fixed = part->targetH;
            if (fixed < 0)
                fixed += 0xff;
            h = fixed >> 8;
            place_targets(bodyA, x, y, h, -1);
            set_motion_start(bodyA, 0x400);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND_POSED, 0);
            }
            ((struct Unk11Bits *)&bodyA->sprite->mirror)->b6 = (facing = (s16 *)&bodyA->targetX)[0] >= facing[1];
            bodyA->sprite->flags.bits.mode = 0;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }

        /* hero B */
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            part = bodyB->part;
            fixed = part->targetX;
            if (fixed < 0)
                fixed += 0xff;
            x = fixed >> 8;
            fixed = part->targetY;
            if (fixed < 0)
                fixed += 0xff;
            y = fixed >> 8;
            fixed = part->targetH;
            if (fixed < 0)
                fixed += 0xff;
            h = fixed >> 8;
            place_targets(bodyB, x, y, h, -1);
            set_motion_start(bodyB, 0x400);
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND_POSED, 0);
            }
            ((struct Unk11Bits *)&bodyB->sprite->mirror)->b6 = (facing = (s16 *)&bodyB->targetX)[0] >= facing[1];
            bodyB->sprite->flags.bits.mode = 0;
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            bodyB->state = 0;
            enter_finish_rebuild(bodyB);
        }
    }
}

/* Hero B's hit lands on obj: unless obj's actor can't be knocked back, marks its part as hit by B
 * and knocked back, resolves the hit (kind 0x46, value 0xCC), counts it on B and, while the actor
 * is still alive or knocked back, spawns effect 0x6C4 at it. Then the actor's root part (obj, or
 * for a multi-part actor the part flagged as root, which takes obj's motion speed) jumps back to
 * its target position in an arc 0x30 above it and stops in obj_stop_b. */
void hero_b_link_a(struct Actor *obj)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *body = &hero->body;
    struct Actor *hitObj = obj;
    struct ActorPart *part;
    struct ActorPart *head;

    if (obj->part->info->flags1D & 0x10)
    {
        obj->state = 0;
        return;
    }
    ((struct Unk111Bit3 *)&obj->part->unk111)->b3 = 1;
    ((struct PartBits *)&obj->part->unk111)->b1 = 1;
    ((struct HighBitByte *)&hero->body.cc)->low7 = 0x46;
    hero->body.scale = 0xCC;
    resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)obj, 0, 0, (u32)(gRoom149Layer0 + 0x59));
    body->count++;
    head = obj->part;
    if (head->hp > 0 || (head->unk111 & 2) != 0)
    {
        s32 x = obj->baseX / 0x100 + obj->ofsX;
        s32 y = obj->baseY / 0x100 + obj->ofsY;
        effect_spawn_at(0x6C4, x, y, 0, obj);
    }
    obj->paramA8 = 0;
    head = obj->part;
    if (head->link != 0)
    {
        struct ActorPart *root;
        obj->state = 0;
        root = head;
        while ((root->info->flags1C & 0x80) == 0)
        {
            root = root->link;
        }
        obj = (struct Actor *)((u8 *)root + 8);
        root->body.motionSpeed = hitObj->motionSpeed;
    }
    obj->owner = hitObj;
    if (HERO_MODE_ACTIVE(obj->mode))
    {
        part = obj->part;
        place_targets(obj, part->targetX / 0x100, part->targetY / 0x100, part->targetH / 0x100, -1);
        obj->arcHeight = obj->part->targetH / 0x100 + 0x30;
        set_motion_offsets(obj, 0x600);
    }
    obj->state = (void (*)(struct Actor *))obj_stop_b;
}

/* Ends hero B's link with the actor obj is attached to: plays sound 0x15E, releases B's child object,
   switches the owner (while active) to hero_b_link_b, spawns effect 0x6AF at B, clears B's tag and
   counter bytes, starts action 0x10 on B (0x2066) and its child (0x2095), and moves on to
   hero_b_active_a. */
void hero_b_unlink_a(struct Actor *obj)
{
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *owner = obj->owner;
    u32 mode;

    set_slot_value(0x15E, -1);
    obj_release((struct PoolObj *)heroB->child);
    mode = owner->mode & 6;
    if (mode == 2 || mode == 4)
    {
        owner->state = (void (*)(struct Actor *))hero_b_link_b;
    }
    effect_spawn_at(0x6AF, heroB->posX / 0x100, heroB->posY / 0x100, heroB->posZ / 0x100, heroB);
    heroB->drawGroup = 0;
    heroB->drawDepth = 0;
    mode = heroB->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)heroB, 0x10, 0x2066, 0);
        heroB->sprite->flags.bits.mode = 1;
    }
    if (heroB->child != 0)
    {
        sprite_set_action((struct SpriteObj *)heroB->child, 0x10, 0x2095, 0);
        (heroB->child)->sprite->flags.bits.mode = 0;
    }
    obj->state = (void (*)(struct Actor *))hero_b_active_a;
}

/*
 * Hero B state: once B's pose animation has played out, B (while active) and its child take
 * action 0x11 (0x2066 and 0x2095), B jumps in an arc 0x30 high (speed 0x600) to its own base
 * spot plus its offsets (24 pixels to the left), and obj moves on to hero_b_flagged_a.
 */
void hero_b_active_a(struct Actor *obj)
{
    struct Actor *body = &gWorld->slots[HERO_SLOT_B]->body;
    u32 mode;
    u16 arcHeight;

    if (body->sprite->flags.byte & HERO_SPRITE_ANIM_DONE)
    {
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            sprite_set_action((struct SpriteObj *)body, 0x11, 0x2066, 0);
            body->sprite->flags.bits.mode = 1;
        }
        if (body->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body->child, 0x11, 0x2095, 0);
            (body->child)->sprite->flags.bits.mode = 0;
        }
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            place_targets(body, body->baseX / 0x100 + body->ofsX - 24,
                          body->baseY / 0x100 + body->ofsY, 0, -1);
            arcHeight = 0x30;
            body->arcHeight = arcHeight;
            set_motion_offsets(body, 0x600);
        }
        obj->state = (void (*)(struct Actor *))hero_b_flagged_a;
    }
}

/*
 * Hero B state: moves B along its jump (from hero_b_active_a). Once it has landed, plays sound
 * 0x2E and spawns effect 0x1E at B, gives B (while active) action 8 (0x2000, or 0x204D for the
 * other hero's sprite set), turns it to face the other way (pose bit 6), and moves obj on to
 * heroes_step.
 */
void hero_b_flagged_a(struct Actor *obj)
{
    struct Actor *body = &gWorld->slots[HERO_SLOT_B]->body;
    u32 mode;

    step_motion(body);
    if (body->flags & HERO_FLAG_MOTION_DONE)
    {
        set_slot_value(0x2E, -1);
        effect_spawn_at(0x1E, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            if (body->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)body, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)body, 8, 0x204D, 0);
            }
            body->sprite->flags.bits.mode = 1;
        }
        ((struct Unk11Bits *)&body->sprite->mirror)->b6 = 1;
        obj->state = (void (*)(struct Actor *))heroes_step;
    }
}

/*
 * Hero pair state: once hero B's pose animation has played out, plays sound 0x53 and sends hero A
 * and then hero B (each only while active) to the rest position in its part (8.8 fixed point, speed
 * 0x400), gives it the standing action, faces it along its move, clears its pose mode and hands it
 * to enter_finish_rebuild.
 */
void heroes_step(struct Actor *obj)
{
    struct ActorPart *heroA;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct ActorPart *part;
    s16 *span;
    s32 fixed;
    s32 x;
    s32 y;
    s32 h;

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    bodyB = &gWorld->slots[HERO_SLOT_B]->body;
    if (bodyB->sprite->flags.byte & HERO_SPRITE_ANIM_DONE)
    {
        set_slot_value(0x53, -1);

        /* hero A */
        if (HERO_MODE_ACTIVE(heroA->body.mode))
        {
            part = bodyA->part;
            fixed = part->targetX;
            if (fixed < 0)
                fixed += 0xff;
            x = fixed >> 8;
            fixed = part->targetY;
            if (fixed < 0)
                fixed += 0xff;
            y = fixed >> 8;
            fixed = part->targetH;
            if (fixed < 0)
                fixed += 0xff;
            h = fixed >> 8;
            place_targets(bodyA, x, y, h, -1);
            set_motion_start(bodyA, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND_POSED, 0);
            }
            /* mirror unless the move goes right (low half of targetX = start x, high half = target x) */
            ((struct Unk11Bits *)&bodyA->sprite->mirror)->b6 = (span = (s16 *)&bodyA->targetX)[0] >= span[1];
            bodyA->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }

        /* hero B */
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            part = bodyB->part;
            fixed = part->targetX;
            if (fixed < 0)
                fixed += 0xff;
            x = fixed >> 8;
            fixed = part->targetY;
            if (fixed < 0)
                fixed += 0xff;
            y = fixed >> 8;
            fixed = part->targetH;
            if (fixed < 0)
                fixed += 0xff;
            h = fixed >> 8;
            place_targets(bodyB, x, y, h, -1);
            set_motion_start(bodyB, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            if (bodyB->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND_POSED, 0);
            }
            ((struct Unk11Bits *)&bodyB->sprite->mirror)->b6 = (span = (s16 *)&bodyB->targetX)[0] >= span[1];
            bodyB->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->state = 0;
            enter_finish_rebuild(bodyB);
        }
    }
}

/* Hero B's second hit on target: resolves the hit (kind 0x48, value 0xF3), counts it and
   spawns the hit effect. Unless the target can't be knocked back, its root part is then
   knocked back home in an arc, and obj_stop_a waits for it to land. */
void hero_b_link_b(struct Actor *target)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *body = &hero->body;
    struct Actor *hitObj = target;
    struct ActorPart *part;
    struct ActorPart *head;

    if (target->part->info->flags1D & 0x10)
    {
        ((struct HighBitByte *)&hero->body.cc)->low7 = 0x48;
        hero->body.scale = 0xF3;
        resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)target, 0, 0, (u32)(gText + 0x5F065));
        body->count++;
        head = target->part;
        if (head->hp > 0 || (head->unk111 & 2) != 0)
        {
            s32 x = target->baseX / 0x100 + target->ofsX;
            s32 y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x6C4, x, y, 0, target);
        }
        target->state = 0;
        return;
    }
    ((struct PartBits *)&target->part->unk111)->b1 = 1;
    ((struct HighBitByte *)&hero->body.cc)->low7 = 0x48;
    hero->body.scale = 0xF3;
    resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)target, 0, 0, (u32)(gText + 0x5F065));
    body->count++;
    head = target->part;
    if (head->hp > 0 || (head->unk111 & 2) != 0)
    {
        s32 x = target->baseX / 0x100 + target->ofsX;
        s32 y = target->baseY / 0x100 + target->ofsY;
        effect_spawn_at(0x6C4, x, y, 0, target);
    }

    /* A multi-part actor moves as a whole: knock back its root part instead. */
    if (target->part->link != 0)
    {
        struct ActorPart *walk;
        target->state = 0;
        walk = target->part;
        while ((walk->info->flags1C & 0x80) == 0)
        {
            walk = walk->link;
        }
        target = (struct Actor *)((u8 *)walk + 8);
        walk->body.motionSpeed = hitObj->motionSpeed;
    }
    target->owner = hitObj;
    if ((target->mode & 6) == 2 || (target->mode & 6) == 4)
    {
        part = target->part;
        place_targets(target, part->targetX / 0x100, part->targetY / 0x100, part->targetH / 0x100, -1);
        target->arcHeight = target->part->targetH / 0x100 + 0x40;
        set_motion_offsets(target, 0x580);
    }
    target->state = (void (*)(struct Actor *))obj_stop_a;
}

/* Steps a knocked-back part as it lands home (see hero_b_link_b). When its flag 0x20 is set, it
 * clears slot 0x2E and its state, then frees its owner's part from the knockback (bit 1 of unk111):
 * the owner stops if the part is finished (unkF6 == 0), otherwise only the owner's state is reset. */
void obj_stop_a(struct Actor *obj)
{
    struct Actor *owner = obj->owner;
    step_motion(obj);
    if (obj->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        obj->state = 0;
        ((struct PartBits *)&owner->part->unk111)->b1 = 0;
        if (owner->part->hp == 0)
        {
            obj_stop(owner);
        }
        else
        {
            owner->state = 0;
        }
    }
}

/* Steps the object's motion. When its flag 0x20 is set (it has finished), clears slot 0x2E, drops
 * its state, clears bit 1 of its owner's part, and stops the owner, or only resets the owner's
 * state when the part's flag 0xF6 is set. */
void obj_stop_b(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    step_motion(obj);
    if (obj->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        obj->state = 0;
        ((struct PartBits *)&owner->part->unk111)->b1 = 0;
        if (owner->part->hp == 0)
        {
            obj_stop(owner);
        }
        else
        {
            owner->state = 0;
        }
    }
}
