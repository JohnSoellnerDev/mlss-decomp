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
#include "struct/actor.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_child.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "hero/hero_inline.h"
#include "struct/sys.h"

extern struct Sys gSys;

extern struct World *gWorld;



struct HeroBit0
{
    u8 bit0 : 1;
    u8 unk1 : 7;
} __attribute__((packed));

/* Hero A's child steps through a window: speed and layer changes at the first mark, a body part
   and the B key for hero B inside the window, the end mark, then hero B's pose or the next state. */
void hero_a_child_window_eb9c(struct Actor *body)
{
    struct Actor *hero_a;
    struct Actor *hero_b;
    struct Actor *partner;
    s32 step_end;
    s32 rate;
    s32 lead24;
    s32 lead22;
    s32 mid;
    u32 mode_bits;

    hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_end = 0x4000;
    step_motion(hero_a->child);
    rate = (s16)(hero_a->child)->motionStart;
    lead24 = step_end - rate * 24;
    lead22 = step_end - (rate * 12 - rate) * 2;
    mid = lead22;
    step_end -= rate * 9;

    if ((hero_a->child)->progress < step_end)
    {
        ((struct HeroActiveBits *)&(hero_a->child)->flags)->active = 0;
    }

    if ((HERO_WORK(hero_a->child)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a->child, lead24))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_50(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(hero_a->child, mid, step_end))
    {
        set_body_part((struct SpriteObj *)hero_b, 2, 0, -0x28, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            obj_free_parts((struct SpriteObj *)hero_b);
            world_mode_set_bit5();
            if ((gWorld->mode.bits.m2 & ~2) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(hero_a, hero_b, partner);
                else
                    body_speed_100(hero_a, hero_b, partner);
                display_flush();
            }
            HERO_WORK(hero_a->child)->timing &= 0xFFF;
            HERO_WORK(hero_a->child)->timing |= 0x2000;
        }
    }

    if ((HERO_WORK(hero_a->child)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a->child, step_end))
    {
        world_mode_set_bit5();
        HERO_WORK(hero_a->child)->timing &= 0xFFF;
        HERO_WORK(hero_a->child)->timing |= 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)hero_b);
        goto after_zero;
    }

    if ((hero_a->child)->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 2) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    HERO_WORK(hero_a->child)->timing &= 0xFFF;
    HERO_WORK(hero_a->child)->timing |= 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(hero_a, hero_b, partner);
    else
        body_speed_100(hero_a, hero_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)hero_b);

after_zero:
    {
        s32 timer_mode = HERO_WORK(hero_a->child)->timing >> 12;

        if (timer_mode != 0 && step_in_window(hero_a->child, lead22, step_end) && timer_mode == 2)
        {
            if ((s32)hero_b->paramA4 <= 1)
            {
                hero_b->paramA4++;
                body_set_pose(1, hero_b, 0, -0x28);
            }
            else
            {
                body_set_pose(2, hero_b, 0, -0x28);
            }
            hero_a->state = 0;
            if (((hero_a->child)->mode & 6) == 2 || ((hero_a->child)->mode & 6) == 4)
                (hero_a->child)->state = (void (*)(struct Actor *))hero_b_anim_and_step_rate8;
            return;
        }
    }

    if (((hero_a->child)->flags & 0x20) == 0)
        return;

    sprite_set_action((struct SpriteObj *)hero_a->child, 0, 0, 0);
    ((struct HeroBit0 *)&(hero_a->child)->flags)->bit0 = 1;
    (hero_a->child)->sprite->flags.bits.mode = 0;
    (hero_a->child)->drawDepth = hero_b->drawDepth - 1;
    set_slot_value(0x104, -1);
    mode_bits = hero_b->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        sprite_set_action((struct SpriteObj *)hero_b, 0, 0x2065, 0);
        hero_b->sprite->flags.bits.mode = 0;
    }
    mode_bits = hero_b->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        hero_b->motionStart = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 0x1E);
        hero_b->progress = 0;
        ((struct HeroActiveBits *)&hero_b->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_follow_tracked_place;
}

/* Advances hero B's motion until it's done (flags bit 5). Then plays sound 0xA7 and, if hero B is in
   mode 2 or 4, gives it sprite action 0x2065 and starts it (speed 0x380) toward 16 pixels left of
   the tracked object's last position, its Y shifted by hero B's own Y; then moves on to
   hero_b_match_partner. */
void hero_b_follow_tracked_place(struct Actor *body)
{
    struct Hero *heroB = gWorld->slots[HERO_SLOT_B];
    struct Actor *bodyB = &heroB->body;
    s32 x;
    s32 y;

    state_stack_advance_progress(bodyB);
    if ((bodyB->flags & 0x20) != 0)
    {
        set_slot_value(0xA7, -1);
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)bodyB, 1, 0x2065, 0);
            bodyB->sprite->flags.bits.mode = 0;
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            s32 ownY = bodyB->posY / 0x100;
            x = (s16)obj_last_x(tracked_obj()) - 0x10;
            y = (s16)obj_last_y(tracked_obj()) + ownY;
            place_targets(bodyB, x, y, 0, -1);
            set_motion_start(bodyB, 0x380);
        }
        body->state = (void (*)(struct Actor *))hero_b_match_partner;
    }
}
