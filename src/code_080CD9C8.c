#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/hero.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_child.h"
#include "hero/pair_scan.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/hero_inline.h"
#include "struct/sys.h"
#include "hero/world_mode.h"

extern struct Sys gSys;

/* Bits 1-2 of Actor.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* Actor.flags bit 5: state_stack_advance_progress has finished the current motion. */
#define HERO_FLAG_MOTION_DONE 0x20

/* HeroSprite.flags bit 3: the sprite's current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 0x08

/* Party flag bytes read as bits 0-5 and as bits 2-7 (see code_080D3644 PoseByte47/49) */
struct PartyFlagsLow6
{
    u8 low6 : 6;
    u8 hi2 : 2;
} __attribute__((packed));

struct PartyFlagsHigh6
{
    u32 low2 : 2;
    u32 high6 : 6;
} __attribute__((packed));

extern struct World *gWorld;
extern u8 *gParty;

/* Idle step: once hero B is idle, hero A (if on the field) restarts its rate and progress and loses its active flag, then hands the body to hero_a_spawn_child. */
void hero_a_step16_when_b_idle(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;

    if ((void (*)(struct Actor *))gWorld->slots[HERO_SLOT_B]->body.state == 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_spawn_child;
    }
}

/* State of a hero pair scene: advances hero A's motion; once it's done, plays sound 0xAF, puts A
 * in anim 0x2036 (when drawn) and spawns its linked child sprite 0x208A, drawn 3 above A
 * (sprite->unkE), 14 px further on X and 16 px higher. Then waits in hero_a_child_anim_then_done. */
void hero_a_spawn_child(struct Actor *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *child;

    state_stack_advance_progress(body_a);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2036, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body_a, 0x208A, (struct PoolObj *)0);
        ((struct HeroChildFlagBits *)&child->flags)->bit0 = 1;
        ((struct HeroChildFlagBits *)&child->flags)->bit2 = 1;
        child->sprite->unkE = body_a->sprite->unkE + 3;
        child->posX += 14 << 8;
        child->posZ += 16 << 8;
        body->state = (void (*)(struct Actor *))hero_a_child_anim_then_done;
    }
}

/* State of a hero pair scene: waits for hero A's animation to finish, then plays sound 0x158,
 * puts A (anim 0x2036) and its child sprite into action 1, starts an 80-frame motion for A,
 * clears unk9C/unkA0 and the timer's top 4 bits, and moves on to hero_a_press_pose_cdbd4. */
void hero_a_child_anim_then_done(struct Actor *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x158, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 1, 0x2036, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 80);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        sprite_set_action((struct SpriteObj *)body_a->child, 1, 0, 0);
        (body_a->child)->sprite->flags.bits.mode = 0;
        body_a->param9C = 0;
        body_a->paramA0 = 0;
        HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_a_press_pose_cdbd4;
    }
}

void hero_a_press_pose_cdbd4(struct Actor *body)
{
    struct Hero *hero_a;
    struct Actor *a;
    struct Actor *b;
    struct Actor *partner;
    s32 start;
    s32 full;

    hero_a = gWorld->slots[HERO_SLOT_A];
    a = &hero_a->body;
    b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    start = 0;
    full = 0x4000;
    state_stack_advance_progress(a);

    if (a->progress < full)
        ((struct HeroFlagBits *)&a->flags)->active = 0;

    if ((HERO_WORK(a)->timing >> 12) != 0)
        goto after_zero;

    {
        u32 r;
        s32 x = start;

        if (x < 0)
            x = 0;
        if (x > 0x7FFF)
            x = 0x7FFF;
        if (HERO_WORK(a)->step <= x)
        {
            s32 t = a->progress;

            r = 1;
            if (t >= x)
                goto reached;
        }
        r = 0;
    reached:
        if (r)
        {
            if ((gWorld->flagsC.byte & 8) != 0)
                body_speed_50(a, b, partner);
            else
                body_speed_100(a, b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }
    }

    if (step_in_window(a, start, full))
    {
        set_body_part((struct SpriteObj *)a, 1, 0x1E, 0, 1);
        if ((gSys.keys[1].pressed & 1) != 0)
            HERO_WORK(a)->timing = (HERO_WORK(a)->timing & 0xFFF) | 0x2000;
    }

    if ((HERO_WORK(a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(a, full))
    {
        world_mode_set_bit4();
        HERO_WORK(a)->timing = (HERO_WORK(a)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a);
        goto after_zero;
    }

    if (a->progress > full)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    HERO_WORK(a)->timing = (HERO_WORK(a)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a, b, partner);
    else
        body_speed_100(a, b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a);

after_zero:
    {
        s32 tmode = HERO_WORK(a)->timing >> 12;
        if (tmode != 0 && step_in_window(a, start, full) && tmode == 2)
        {
            s32 n = a->param9C++;
            s32 limit;
            if ((gWorld->flags2BF.byte & 0xC0) == 0)
                limit = 8 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x70, n + 0xF);
            else if ((gWorld->flags2BF.byte & 0xC0) == 0x40)
                limit = 0x14 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(400, n + 0x15);
            else
                limit = 0x1E - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(900, n + 0x1F);
            if (a->paramA0 < limit)
            {
                a->paramA0++;
                body_set_pose(3, a, 0, -0x20);
            }
            HERO_WORK(a)->timing &= 0xFFF;
        }
    }

    if ((a->flags & 0x20) != 0)
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a);
        if (a->paramA0 > 0)
        {
            b->paramA4 = 0;
            obj_release((struct PoolObj *)a->child);
            if (HERO_MODE_ACTIVE(a->mode))
                a->state = (void (*)(struct Actor *))hero_a_spawn_linked_child;
        }
        else
        {
            set_slot_value(0xAE, -1);
            if (HERO_MODE_ACTIVE(a->mode))
            {
                sprite_set_action((struct SpriteObj *)a, 2, 0x2036, 0);
                a->sprite->flags.bits.mode = 1;
            }
            sprite_set_action((struct SpriteObj *)a->child, 1, 0x2092, 0);
            ((struct HeroChildFlagBits *)&(a->child)->flags)->bit0 = 0;
            (a->child)->sprite->flags.bits.mode = 0;
            if (HERO_MODE_ACTIVE(a->child->mode))
            {
                struct Actor *child;
                u16 height;
                s32 dx = (b->posX - a->posX) / 0x200;
                place_targets(a->child, a->baseX / 0x100 + a->ofsX + dx,
                              a->baseY / 0x100 + a->ofsY, 0, -1);
                child = a->child;
                height = 0x28;
                child->arcHeight = height;
                set_motion_offsets(a->child, 0x500);
            }
            body->state = (void (*)(struct Actor *))hero_a_child_place_on_b;
        }
    }
}
