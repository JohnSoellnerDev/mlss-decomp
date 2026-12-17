#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_child.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "struct/sys.h"
#include "hero/world_mode.h"

extern struct Sys gSys;

extern struct World *gWorld;
extern u8 *gParty;



/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)


/* The span's start is at or past its end. */
static inline u32 span_done(struct HeroSpan *span)
{
    return span->a >= span->b;
}

/* Hero A releases its body: it copies the body's step, rate and progress, then (while the mode bits
   0xC0 are set) runs its step window, where the A key sets the top nibble of its timer (a pending
   command, low 12 bits kept). A pending command of 2 hands the hero on to hero_a_place_targets_anim5
   or body_step_if_near_hero_a. Once the body's flag 0x20 is set, the contact is dropped, the body is
   released, and both heroes get their targets, sprite actions and finish rebuild again. */
void hero_a_release_body_cf9f4(struct HeroBody *body)
{
    s32 stepLo;
    s32 stepLoAfter;
    s32 stepEnd;
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 rate;
    s32 leadStep;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    stepEnd = 0x4000;
    step_motion((struct Actor *)body);
    HERO_WORK(body_a)->step = HERO_WORK(body)->step;
    body_a->motionStart = body->motionStart;
    body_a->progress = body->progress;

    if ((gWorld->mode.byte & 0xC0) != 0)
    {
        rate = (s16)body_a->motionStart;
        leadStep = rate * 2;
        stepLo = rate << 2;
        stepLoAfter = stepLo;
        stepEnd = rate * 9;

        if (body_a->progress < stepEnd)
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;

        if ((HERO_WORK(body_a)->timing >> 12) != 0)
            goto after_zero;

        if (step_reached(body_a, leadStep))
        {
            if ((gWorld->flagsC.byte & 8) != 0)
                body_speed_30(body_a, body_b, partner);
            else
                body_speed_100(body_a, body_b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(body_a, stepLo, stepEnd))
        {
            set_body_part((struct SpriteObj *)body_a, 0xFF000001, 0x18, -0x18, 0);
            if ((gSys.keys[1].pressed & 1) != 0)
            {
                body_set_pose(7, body_a, 0x20, -0x20);
                obj_free_parts((struct SpriteObj *)body_a);
                world_mode_set_bit4();
                if (!world_mode_bit3())
                {
                    if ((gWorld->flagsC.byte & 8) != 0)
                        body_speed_100(body_a, body_b, partner);
                    else
                        body_speed_100(body_a, body_b, partner);
                    display_flush();
                }
                HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x2000;
            }
        }

        if ((HERO_WORK(body_a)->timing >> 12) != 0)
            goto after_zero;

        if (step_reached(body_a, stepEnd))
        {
            world_mode_set_bit4();
            HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x1000;
            if ((gWorld->flagsC.byte & 8) != 0)
                body_speed_100(body_a, body_b, partner);
            else
                body_speed_100(body_a, body_b, partner);
            display_flush();
            obj_free_parts((struct SpriteObj *)body_a);
            goto after_zero;
        }

        if (body_a->progress > stepEnd)
            goto after_zero;

        if ((gSys.keys[1].pressed & 0xFF000001) == 0)
        {
            if ((gSys.keys[1].pressed & 3) == 0)
                goto after_zero;
        }

        world_mode_set_bit4();
        if ((gWorld->mode.bits.m2 & 0xFFFFFE) != 0)
            goto after_zero;

        HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        body_set_pose(6, body_a, 0x20, -0x20);

    after_zero:
        {
            s32 timerMode = HERO_WORK(body_a)->timing >> 12;

            if (timerMode != 0 && step_in_window(body_a, stepLoAfter, stepEnd) && timerMode == 2)
            {
                if (HERO_MODE_ACTIVE(body->mode))
                    body->state = (void (*)(struct HeroBody *))body_step_if_near_hero_a;
                if (HERO_MODE_ACTIVE(body_a->mode))
                    body_a->state = hero_a_place_targets_anim5;
                return;
            }
        }
    }

    if (body_a->paramA0 > 0)
    {
        if (step_reached(body, stepEnd) && body->paramA8 != 0)
        {
            body->paramA8 = 0;
            if (HERO_MODE_ACTIVE(body_a->mode))
                body_a->state = hero_a_spawn_linked_child;
        }
    }

    if ((body->flags & 0x20) == 0)
        return;

    set_slot_value(0x63, -1);
    ((struct HeroCcBits *)&body->cc)->low = 0x28;
    body->scale = 0x100;
    resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)partner, 0, 0, 0x0413428C);
    body->count++;
    if (partner->part->hp > 0 || (partner->part->unk111 & 2))
        effect_spawn_at(0x6A, partner->baseX / 0x100 + partner->ofsX, partner->baseY / 0x100 + partner->ofsY, 0, (struct Actor *)partner);
    obj_release((struct PoolObj *)body);
    if (body_a->child != 0)
        return;
    if (body_a->paramA0 > 0)
        return;

    ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 0;
    if (partner->part->hp == 0)
        obj_stop((struct Actor *)partner);

    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        place_targets((struct Actor *)body_b, body_b->part->targetX / 0x100, body_b->part->targetY / 0x100, body_b->part->targetH / 0x100, -1);
        set_motion_start((struct Actor *)body_b, 0x400);
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        struct HeroSpan *span;

        if (body_b->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = (span = &HERO_WORK(body_b)->span)->a >= span->b;
        body_b->sprite->flags.bits.mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        body_b->state = 0;
        enter_finish_rebuild((struct Actor *)body_b);
    }

    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        place_targets((struct Actor *)body_a, body_a->part->targetX / 0x100, body_a->part->targetY / 0x100, body_a->part->targetH / 0x100, -1);
        set_motion_start((struct Actor *)body_a, 0x400);
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        struct HeroSpan *span;

        if (body_a->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = (span = &HERO_WORK(body_a)->span)->a >= span->b;
        body_a->sprite->flags.bits.mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        body_a->state = 0;
        enter_finish_rebuild((struct Actor *)body_a);
    }
}
