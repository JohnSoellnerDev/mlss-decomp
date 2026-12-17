#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_scan.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "struct/sys.h"

extern struct Sys gSys;

extern struct World *gWorld;


/* Hero B steps: frame and layer values when the step starts, a body part and pose on the B key
   inside the window, the reached step or the A/B keys end it; then the rate for the next state. */
void hero_b_step_c94a0(struct HeroBody *body)
{
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_start;
    u32 mode_bits;
    void (*fn)(struct HeroBody *);

    a_body = &gWorld->slots[HERO_SLOT_A]->body;
    b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    step_end = 0x4000;
    step_start = 0;
    state_stack_advance_progress((struct Actor *)b_body);

    if (b_body->progress < step_end)
    {
        ((struct HeroActiveBits *)&b_body->flags)->active = 0;
    }

    if ((b_body->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, step_start))
    {
        if ((gWorld->flagsC & 8) != 0)
            body_speed_40(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b_body, step_start, step_end))
    {
        set_body_part((struct SpriteObj *)b_body, 2, 0, 0x14, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(3, b_body, 0, -0x28);
            obj_free_parts((struct SpriteObj *)b_body);
            world_mode_or2();
            if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) == 0)
            {
                if ((gWorld->flagsC & 8) != 0)
                    body_speed_100(a_body, b_body, partner);
                else
                    body_speed_100(a_body, b_body, partner);
                display_flush();
            }
            b_body->unkAE = (b_body->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((b_body->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, step_end))
    {
        world_mode_or2();
        b_body->unkAE = (b_body->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            body_speed_100(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)b_body);
        goto after_zero;
    }

    if (b_body->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_or2();
    if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) != 0)
        goto after_zero;

    b_body->unkAE = (b_body->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)b_body);
    body_set_pose(6, b_body, 0, -0x28);

after_zero:
    {
        /* a timer mode above 1 inside the window starts the step-2 animation */
        s32 timer_mode = b_body->unkAE >> 12;
        if (timer_mode != 0 && step_in_window(b_body, step_start, step_end) && timer_mode > 1)
        {
            b_body->unkAE &= 0xFFF;
            fn = hero_b_anim_start_step2;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((b_body->flags & 0x20) == 0)
        return;

    mode_bits = b_body->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        sprite_set_action((struct SpriteObj *)b_body, 6, 0x2063, 0);
        ((struct HeroSpriteBits *)&b_body->sprite->flags)->mode = 1;
    }
    mode_bits = b_body->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        b_body->handle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 7);
        b_body->progress = 0;
        ((struct HeroActiveBits *)&b_body->flags)->active = 0;
    }
    body->state = hero_b_active_fx_a_anim;
}

