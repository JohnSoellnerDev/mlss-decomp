#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_flag_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "struct/sys.h"
#include "hero/world_mode.h"

extern struct Sys gSys;

extern struct World *gWorld;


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
