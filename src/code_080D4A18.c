#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "hero/pair_tracked.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"

extern struct World *gWorld;
extern u8 gSys[];


/* Per frame while hero B is in its key-driven phase: steps B, moves its child body along with it, and
 * when world mode bits 6-7 are set, watches two step marks 26 steps before B's end. At the first mark it
 * draws the frames and, for the matching mode (0x80 or 0x40), places hero A's body part. The A key (or
 * the B key pair) sets a pose on hero A and flags B's timer; reaching the end moves B on to
 * hero_b_window_d5114. The top 4 bits of body->timer hold the phase; a phase above 1 hands over to
 * hero_a_mode_place_finish. */
void hero_b_step_keys_d4a18(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    struct HeroBody *child;
    s32 end;
    s32 rate;
    s32 lead_part;
    s32 lead;
    u32 side_mode;
    void (*fn)(struct HeroBody *);

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    end = 0x4000;
    step_motion((struct Actor *)body_b);
    child = body_b->child;
    child->posX = body_b->posX;
    child->posY = body_b->posY;
    child->posZ = body_b->posZ;

    if ((gWorld->modeByte & 0xC0) == 0)
        goto finish;

    rate = (s16)body_b->handle;
    /* both marks lie 26 steps before the end of the step */
    lead = 0x4000 + rate * -26;
    lead_part = 0x4000 + rate * -26;
    end -= rate * 14;

    if (body_b->progress < end)
    {
        ((struct HeroActiveBits *)&body_b->flags)->active = 0;
    }

    if ((body_b->unkAE >> 12) != 0)
        goto after_zero;

    if ((gWorld->modeByte & 0xC0) != 0 && step_reached(body_b, lead))
    {
        if ((gWorld->flagsC & 8) != 0)
            body_speed_30(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, lead_part, end))
    {
        side_mode = gWorld->modeByte & 0xC0;
        if (side_mode == 0x80)
            set_body_part((struct SpriteObj *)body_a, 1, -22, 0, 0);
        else if (side_mode == 0x40)
            set_body_part((struct SpriteObj *)body_a, 0xFF000000, -22, 0, 0);
        if ((((struct HeroSysKeys *)gSys)->keys & 1) != 0)
        {
            body_set_pose(7, body_a, 8, -0x28);
            obj_free_parts((struct SpriteObj *)body_a);
            world_mode_or1();
            if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~1) == 0)
            {
                if ((gWorld->flagsC & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((body_b->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, end))
    {
        world_mode_or1();
        body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        goto after_zero;
    }

    if (body_b->progress > end)
        goto after_zero;

    if ((((struct HeroSysKeys *)gSys)->keys & 1) == 0)
        if ((((struct HeroSysKeys *)gSys)->keys & 3) == 0)
            goto after_zero;

    world_mode_or1();
    if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~1) != 0)
        goto after_zero;

    body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_a);
    body_set_pose(6, body_a, 8, -0x28);

after_zero:
    {
        s32 timer_mode = body_b->unkAE >> 12;
        if (timer_mode != 0 && step_in_window(body_b, lead, end) && timer_mode > 1)
        {
            body_b->unkAE &= 0xFFF;
            fn = hero_a_mode_place_finish;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if (!step_reached(body_b, end))
        return;

finish:
    body_b->unkAE &= 0xFFF;
    body->state = hero_b_window_d5114;
}
