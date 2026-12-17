#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/key_state.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_partner.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "struct/sys.h"

extern struct Sys gSys;

extern struct World *gWorld;


/* Hero A follows the partner: hero B's sprite scale from hero A's height, frame and layer values
   at the marks of the step, hero B's pose on the keys, then hero A is placed on the partner. */
void hero_pair_follow_step(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 zLimit;
    s32 rate;
    s32 leadStep;
    s32 nearMark;
    s32 stepNear;
    s32 stepEnd;
    s32 height;
    u32 modeBits;
    u32 modeB;

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    step_motion((struct Actor *)body_a);

    zLimit = body_b->ofsZ - 0xC;
    if (body_a->posZ / 0x100 < zLimit)
    {
        if ((s16)body_b->sprite->scale == 0x100)
            set_slot_value(0x7C, -1);
        body_b->sprite->scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(body_a->posZ, zLimit);
    }

    rate = (s16)body_a->handle;
    leadStep = -(rate << 3) + 0x4000;
    nearMark = 0x4000 - rate * 6;
    stepNear = nearMark;
    stepEnd = rate * 4 + 0x4000;
    if (body_a->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;
    }

    if ((body_a->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, leadStep))
    {
        if ((gWorld->flagsC & 8) != 0)
            body_speed_20(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, stepNear, stepEnd))
    {
        set_body_part((struct SpriteObj *)body_b, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, body_b, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)body_b);
            world_mode_or2();
            if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) == 0)
            {
                if ((gWorld->flagsC & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((body_a->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, stepEnd))
    {
        world_mode_or2();
        body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        goto after_zero;
    }

    if (body_a->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_or2();
    if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) != 0)
        goto after_zero;

    body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_b);
    body_set_pose(6, body_b, 0x2E, 0);

after_zero:
    {
        s32 timerMode = body_a->unkAE >> 12;
        if (timerMode != 0 && step_in_window(body_a, nearMark, stepEnd) && timerMode > 1)
        {
            void (*fn)(struct HeroBody *);

            body_a->unkAE &= 0xFFF;
            fn = hero_a_on_partner;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((body_a->flags & 0x20) == 0)
        return;

    set_slot_value(0x30, -1);
    modeBits = body_a->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        place_targets((struct Actor *)body_a, partner->targetX / 0x100 + partner->ofsX - 8, partner->targetY / 0x100 + partner->ofsY,
                      partner->targetZ / 0x100 + partner->ofsZ - 8, -1);
        if (partner == &((struct Hero *)partner->data)->body)
            height = partner->ofsZ;
        else
        {
            find_frame_entry((struct FrameObj *)partner, 0);
            height = partner->unk47;
        }
        height += partner->targetZ / 0x100;
        height += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x1000, height * height / 0x40 + 0x40);
        body_a->height = height;
        set_motion_offsets((struct Actor *)body_a, 0x600);
    }
    modeBits = body_a->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 0xC, 0x2000, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    modeB = body_b->mode & 6;
    if (modeB == 2 || modeB == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 7, 0x205F, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    body->state = hero_a_link_to_partner_fx;
}
