/* Bros move timing and cutscene steps: pair pose start and clear, the A/B press windows, and
 * the step ends that set each pose. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/sys.h"
#include "struct/hero_span.h"
#include "struct/sprite.h"
#include "struct/hero_cc_bits.h"
#include "actor/actor_candidates.h"
#include "hero/bros_timing.h"
#include "ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_partner.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "gfx/model_parts.h"

extern struct World *gWorld;
extern u8 *gParty;

/* Starts a hero pair like hero_pair_start: the pose value comes from the party entry, both hero bodies
 * (A and B) share the partner and animation and get their counters and frame scale reset, then the
 * state moves to hero_pair_place_then_a_clear. Schedules the partner's pose task. */
s32 pair_start_pose_then_place(struct HeroBody *body)
{
    struct ActorPart *data;
    struct HeroBody *hero_a_body;
    struct HeroBody *hero_b_body;
    struct HeroBody *partner;
    const u8 *anim;
    s32 pose;
    u8 *record;
    struct World *world;
    u8 **party = &gParty;

    data = body->part;
    pose = data->slot;
    record = *party - (pose * 0x3C + 0x3C);
    data->damageScale = *(u16 *)(record + 0x2A);
    world = gWorld;
    hero_a_body = &world->slots[HERO_SLOT_A]->body;
    hero_b_body = &world->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    hero_b_body->owner = partner;
    hero_a_body->owner = partner;
    anim = body->anim;
    hero_b_body->anim = (void *)anim;
    hero_a_body->anim = (void *)anim;
    partner->unk50 = 0;
    hero_b_body->unk50 = 0;
    hero_a_body->unk50 = 0;
    partner->motionSpeed = 0x100;
    hero_b_body->motionSpeed = 0x100;
    hero_a_body->motionSpeed = 0x100;
    body->state = hero_pair_place_then_a_clear;
    hero_b_body->count = 0;
    hero_a_body->count = 0;
    schedule_pose_task((struct Actor *)partner);
    return 1;
}

extern struct Sys gSys;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20

/* Party record: five 6-bit flag sets from bit 12 of the word at +8; the fourth one straddles
   the two words. */
struct PartyFlags
{
    u8 filler0[0x08];
    u32 unk8 : 12;
    u32 set0 : 6;
    u32 set1 : 6;
    u32 set2 : 6;
    u32 set3 : 6 __attribute__((packed));
    u32 set4 : 6;
};



/* Cutscene step: copies bit 0 of party flag sets 0 and 3 into world mode bits 6-7, then sends
   hero B to 20 px right and 16 px up of its target and hero A to 34 px left and 16 px down of its
   own, each with its pose action (0x2002 with no pose, else 0x204F) and facing along its span.
   Hero B's state ends; the body goes on to hero_a_active_clear_anim. */
void hero_pair_place_then_a_clear(struct HeroBody *body)
{
    struct World *world;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct ActorPart *data;
    s16 *span;
    s32 x;
    s32 y;
    s32 z;
    u8 set0_bit;
    u32 set3_bit;
    u32 mode_bits;

    gWorld->unk0E = 0;
    world = gWorld;
    set0_bit = ((struct PartyFlags *)gParty)->set0 & 1;
    set3_bit = ((struct PartyFlags *)gParty)->set3 & 1;
    mode_bits = (set0_bit + (set3_bit << 1)) << 6;
    world->mode.byte = (world->mode.byte & 0x3F) | mode_bits;

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    set_slot_value(0x53, -1);

    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        data = body_b->part;
        x = data->targetX / 0x100 + 20;
        y = data->targetY / 0x100 - 16;
        z = data->targetH / 0x100;
        place_targets((struct Actor *)body_b, x, y, z, -1);
        set_motion_start((struct Actor *)body_b, 0x300);
    }

    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        if (body_b->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        }
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = (span = &HERO_WORK(body_b)->span.a)[0] >= span[1];
        body_b->sprite->flags.bits.mode = 0;
    }

    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        body_b->state = NULL;
        enter_finish_rebuild((struct Actor *)body_b);
    }

    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        data = body_a->part;
        x = data->targetX / 0x100 - 34;
        y = data->targetY / 0x100 + 16;
        z = data->targetH / 0x100;
        place_targets((struct Actor *)body_a, x, y, z, -1);
        set_motion_start((struct Actor *)body_a, 0x400);
    }

    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        }
        ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = (span = &HERO_WORK(body_a)->span.a)[0] >= span[1];
        body_a->sprite->flags.bits.mode = 0;
    }

    body->state = hero_a_active_clear_anim;
}

/* Idle step: once hero B is idle, hero A (if on the field) restarts its rate and progress and loses its active flag, then hands the body to hero_a_active_anims_pair. */
void hero_a_step_16_b_idle_alt(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;

    if (gWorld->slots[HERO_SLOT_B]->body.state == 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_a_active_anims_pair;
    }
}

/* Cutscene step: advances hero A's progress; once it is done, plays sound 0x88 (set_slot_value),
   starts action 0 on both heroes that are active (hero A art 0x202F, hero B art 0x205F, sprite
   mode 1) and goes on to hero_a_sprite_place_at_b. */
void hero_a_active_anims_pair(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x88, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x202F, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x205F, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = hero_a_sprite_place_at_b;
    }
}

/* Cutscene step: waits for hero A's sprite flag 8, then plays slot 0x2B, puts hero A 12 px above
   hero B's target (plus B's offsets) at height 0x2F with motion 0x466, gives it sprite action
   0x2030, clears its effect flag and press result, and goes on to hero_a_step_wait_press. */
void hero_a_sprite_place_at_b(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    s32 x;
    s32 y;
    s32 z;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            x = body_b->baseX / 0x100 + body_b->ofsX;
            y = body_b->baseY / 0x100 + body_b->ofsY;
            z = body_b->baseZ / 0x100 + body_b->ofsZ - 12;
            place_targets((struct Actor *)body_a, x, y, z, -1);
            {
                u16 height = 0x2F;
                hero_a->body.arcHeight = height;
            }
            set_motion_offsets((struct Actor *)body_a, 0x466);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xE, 0x2030, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body_a->param9C = 0;
        HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
        body->state = hero_a_step_wait_press;
    }
}

/* Hero A waits for the A button while stepping: frame values at the marks before the end of the
   step, pose 3 on a press inside the window, an effect at the end mark, flags and the sprite
   action at the full step, then the B sprite scale from the height difference. */
void hero_a_step_wait_press(struct HeroBody *body)
{
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 lead8;
    s32 near;
    s32 full;
    s32 rate;
    s32 end;
    s32 tmode;
    s32 ofs;

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    near = 0x4000;
    full = 0x4000;
    step_motion((struct Actor *)heroA);
    rate = (s16)heroA->motionStart;
    lead8 = near - (rate << 3);
    near -= rate << 2;
    end = (((rate << 1) + rate) << 1) + 0x4000;

    if (heroA->progress < end)
    {
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, lead8))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, near, end))
    {
        set_body_part((struct SpriteObj *)heroA, 1, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(3, heroA, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)heroA);
            world_mode_set_bit4();
            if ((gWorld->mode.bits.m2 & ~1) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(heroA, heroB, partner);
                else
                    body_speed_100(heroA, heroB, partner);
                display_flush();
            }
            HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, end))
    {
        world_mode_set_bit4();
        HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroA);
        goto after_zero;
    }

    if (heroA->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto after_zero;

    HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroA);
    body_set_pose(6, heroA, 0x2E, 0);

after_zero:
    tmode = HERO_WORK(heroA)->timing >> 12;
    if (tmode != 0 && step_in_window(heroA, full, end) && tmode == 2)
    {
        if (heroA->param9C == 0)
            effect_spawn_at(0x2F7D, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, (struct Actor *)heroA);
        heroA->param9C = 1;
    }

    if (step_reached(heroA, lead8))
        set_cur_flags_both(0x40000000);
    if (step_reached(heroA, near))
        set_cur_flags_both(0x40000000);
    if (step_reached(heroA, 0x4000))
    {
        set_slot_value(0x7C, -1);
        sprite_set_action((struct SpriteObj *)heroA, 1, 0x2030, 0);
        {
            u8 sprFlags = heroA->sprite->flags.byte;
            heroA->sprite->flags.byte = sprFlags | 0x10;
        }
    }

    ofs = heroB->ofsZ - 9;
    if (heroA->posZ < heroA->baseZ && heroA->posZ < heroB->posZ + (ofs << 8))
        heroB->sprite->scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(heroA->posZ, ofs);

    if ((heroA->flags & 0x20) != 0)
        body->state = hero_b_sprite_grow_a_place;
}

struct HeroSpriteFlagBits
{
    u8 unk0 : 4;
    u8 bit4 : 1;
    u8 unk5 : 3;
};
/* HeroBody.flags: set by state_stack_advance_progress once progress passes 0x3FFF */
#define HERO_MOTION_DONE 0x20



/* Grows hero B's sprite back to full size (0x10 a frame). Once it is full: if A's unk9C is 1, A goes
   on in hero_b_ready_a_place_anim; otherwise A takes jump frame 8, plays sound 0x2B and jumps in an
   arc onto this body's partner (the higher the partner's top, the higher the arc), and this body goes
   on in hero_a_step_end_82ec. */
void hero_b_sprite_grow_a_place(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->owner;
    u16 scale;
    s32 arcHeight;
    s32 sq;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    scale = body_b->sprite->scale;
    if ((s16)body_b->sprite->scale <= 255)
    {
        body_b->sprite->scale = scale + 0x10;
        if ((s16)body_b->sprite->scale <= 255)
            return;
        body_b->sprite->scale = 0x100;
    }
    body_b->sprite->scale = 0x100;
    if (body_a->param9C == 1)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
            body_a->state = hero_b_ready_a_place_anim;
        return;
    }
    body_a->sprite->flags.bits.bit4 = 0;
    body_a->sprite->animSpeed = 8;
    body_a->sprite->flags.bits.mode = 1;
    set_slot_value(0x2B, -1);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        // Land on the partner's target position (8.8 fixed point, rounded toward 0).
        tx = partner->baseX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + partner->ofsX;
        ty = partner->baseY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + partner->ofsY;
        z = partner->baseZ;
        if (z < 0)
            z += 0xFF;
        z = z >> 8;
        z += partner->ofsZ;
        place_targets((struct Actor *)body_a, x, y, z, -1);
        // The partner's top: its own z offset if it is its object's main body, else its frame's.
        if (partner == (struct HeroBody *)((u8 *)partner->part + 8))
        {
            arcHeight = partner->ofsZ;
        }
        else
        {
            find_frame_entry((struct FrameObj *)partner, 0);
            arcHeight = partner->unk47;
        }
        tz = partner->baseZ;
        if (tz < 0)
            tz += 0xFF;
        arcHeight += tz >> 8;
        sq = arcHeight * arcHeight;
        arcHeight += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0xE10, sq / 0x40 + 0x3C);
        body_a->arcHeight = arcHeight;
        set_motion_offsets((struct Actor *)body_a, 0x566);
    }
    HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
    body->state = hero_a_step_end_82ec;
}



/* step_reached with an early exit: the label in front of the second test keeps the progress
   address from being derived from the step address. */
static inline u32 step_reached_exit(struct HeroBody *a, s32 x)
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

/* Hero A's step end: moves hero A along its step, lights the frames of all three body chains as hero A
   nears the end of the step, lets the A key set the pose and hold the hero for the contact, and then
   resolves the contact with the partner inside the window [step_full, step_end]. Once the motion is
   done, the body goes on in hero_pair_finish_b_place_a_action. */
void hero_a_step_end_82ec(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_full;
    s32 rate;
    s32 lead10;
    s32 lead7;
    u32 contact_cb;
    s32 linked;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_end = 0x4000;
    step_full = 0x4000;
    step_motion((struct Actor *)body_a);
    rate = (s16)body_a->motionStart;
    lead10 = step_end - (((rate << 2) + rate) << 1);
    lead7 = step_end + rate * -7;
    step_end += (rate << 2) + rate;

    if (body_a->progress < step_end)
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;

    if ((HERO_WORK(body_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, lead10))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_30(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, lead7, step_end))
    {
        set_body_part((struct SpriteObj *)body_a, 1, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(1, body_a, -0x2A, 0);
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

    if (step_reached(body_a, step_end))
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

    if (body_a->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_a);
    body_set_pose(6, body_a, -0x2A, 0);

after_zero:
    {
        s32 timing_mode = HERO_WORK(body_a)->timing >> 12;

        if (timing_mode != 0 && step_in_window(body_a, step_full, step_end))
        {
            if (timing_mode > 1)
            {
                contact_cb = 0x040A1188;
                ((struct HeroCcBits *)&body_a->cc)->low = 0;
                body_a->scale = 0x100;
            }
            else
            {
                contact_cb = 0x040A1088;
                ((struct HeroCcBits *)&body_a->cc)->low = 0;
                body_a->scale = 0x100;
            }
            linked = resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, contact_cb);
            body_a->count++;
            if (!(contact_cb & 0x10000) && linked == 1)
            {
                obj_slot_update((struct Actor *)body_a);
                return;
            }
            if (timing_mode > 1)
                effect_spawn_at(0x2E10, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct Actor *)partner);
            else
                effect_spawn_at(0x6E3, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct Actor *)partner);
            HERO_WORK(body_a)->timing &= 0xFFF;
            ((struct HeroFlagBits *)&body_a->flags)->active = 1;
        }
    }

    if (step_reached(body_a, 0x4000))
    {
        set_slot_value(0x63, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 2, 0x2030, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
    }

    if ((body_a->flags & HERO_MOTION_DONE) != 0)
        body->state = (void (*)(struct HeroBody *))hero_pair_finish_b_place_a_action;
}

/* Once hero A's sprite sets flag bit 3: hero B (if active) walks back to its data's target position
   (speed 0x300), with its move animation (0x2002 for slot -1, else 0x204F), facing along its span,
   and goes on in enter_finish_rebuild. Sound 0x2B plays, and hero A (if active) jumps back to its
   data's target position in an arc 0x28 above its target height and starts action 4. */
void hero_pair_finish_b_place_a_action(void)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 tx;
    s32 ty;
    s32 th;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            // B's target position (8.8 fixed point, rounded toward 0).
            data = body_b->part;
            tx = data->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = tx >> 8;
            ty = data->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = ty >> 8;
            th = data->targetH;
            if (th < 0)
                th += 0xFF;
            h = th >> 8;
            place_targets((struct Actor *)body_b, x, y, h, -1);
            set_motion_start((struct Actor *)body_b, 0x300);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_b)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            enter_finish_rebuild((struct Actor *)body_b);
        }
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->part;
            tx = data->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = tx >> 8;
            ty = data->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = ty >> 8;
            th = data->targetH;
            if (th < 0)
                th += 0xFF;
            h = th >> 8;
            place_targets((struct Actor *)body_a, x, y, h, -1);
            // The arc peaks 0x28 above the target height.
            th = body_a->baseZ;
            if (th < 0)
                th += 0xFF;
            body_a->arcHeight = (th >> 8) + 0x28;
            set_motion_offsets((struct Actor *)body_a, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            start_action_4((struct Actor *)body_a);
        }
    }
}

/* Hero B (if active) goes on in hero_b_move_to_partner_pose. Sound 0x2B plays, and hero A (if active)
   jumps from where it is to its own target X/Y plus its offsets, at height 0, in an arc 0x32 above
   its target height, with action 3 (0x2030); this body goes on in hero_a_wait_reach_rate. */
void hero_b_ready_a_place_anim(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;

    if (HERO_MODE_ACTIVE(hero_b->body.mode))
    {
        body_b->state = hero_b_move_to_partner_pose;
    }
    set_slot_value(0x2B, -1);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        // A's own target position (8.8 fixed point, rounded toward 0) plus its offsets.
        tx = body_a->baseX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + body_a->ofsX;
        ty = body_a->baseY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + body_a->ofsY;
        place_targets((struct Actor *)body_a, x, y, 0, -1);
        // The arc peaks 0x32 above the target height.
        tz = body_a->baseZ;
        if (tz < 0)
            tz += 0xFF;
        body_a->arcHeight = (tz >> 8) + 0x32;
        set_motion_offsets((struct Actor *)body_a, 0x800);
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 3, 0x2030, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    body->state = hero_a_wait_reach_rate;
}

/* Hero A's jump: steps A along its arc and waits for the frame it passes the arc's peak. Then
   sound 0x62 plays, A (if active) starts a new progress over 12 frames, and this body goes on in
   hero_a_active_place_partner_z. */
void hero_a_wait_reach_rate(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    u16 rate;
    u32 arcSpeed;
    u32 arcPeak;
    register s32 peak asm("r2");
    u32 passedPeak;
    s32 progress;

    step_motion((struct Actor *)body_a);
    arcSpeed = hero_a->body.dhStep;
    arcPeak = hero_a->body.ground;
    peak = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(arcPeak << 14, arcSpeed);
    // The peak lies between the progress before this step and the progress after it.
    if (HERO_WORK(body_a)->step <= peak)
    {
        progress = body_a->progress;
        passedPeak = 1;
        if (progress >= peak)
            goto done;
    }
    passedPeak = 0;
done:
    if (passedPeak != 0)
    {
        set_slot_value(0x62, -1); /* plays sound 0x62 */
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 12);
            body_a->motionStart = rate;
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_a_active_place_partner_z;
    }
}

/* Advances hero A's current motion. Once it is done: if A is active on the field, A jumps onto this
   body's partner (the partner's target X/Y plus its offsets, keeping A's own height, in pixels rounded
   toward 0) in an arc 0x28 high; then this body goes on in hero_a_step_reach_input. */
void hero_a_active_place_partner_z(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->owner;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((hero_a->body.flags & HERO_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            tz = body_a->posZ;
            if (tz < 0)
                tz += 0xFF;
            z = tz >> 8;
            tx = partner->baseX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + partner->ofsX;
            ty = partner->baseY;
            if (ty < 0)
                ty += 0xFF;
            y = (ty >> 8) + partner->ofsY;
            place_targets((struct Actor *)body_a, x, y, z, -1);
            {
                u16 arcHeight = 0x28;
                body_a->arcHeight = arcHeight;
            }
            set_motion_offsets((struct Actor *)body_a, 0x533);
        }
        HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
        body->state = hero_a_step_reach_input;
    }
}

/* Hero A's step with the A/B keys: the step ends at arcPeak * 0x4000 / arcSpeed, and near its end the pose
   is set from the keys: A makes hero A's contact (action 7, timing mode 3), B makes hero B's (action 1,
   timing mode 2). Hero B's frames and the partner's sprite follow the step. When the motion is done,
   hero A goes on in hero_a_active_place_partner_aux. */
void hero_a_step_reach_input(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 step_end;
    s32 rate;
    s32 lead13;
    s32 lead10;
    s32 window_start;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_motion((struct Actor *)body_a);
    step_end = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(hero_a->body.ground << 14, hero_a->body.dhStep);
    rate = (s16)hero_a->body.motionStart;
    lead13 = step_end - ((((rate << 1) + rate) << 2) + rate);
    lead10 = step_end - (((rate << 2) + rate) << 1);
    window_start = lead10;
    step_end += rate << 3;

    if (body_a->progress < step_end)
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;

    if ((HERO_WORK(body_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, lead13))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_30(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, lead10, step_end))
    {
        set_body_part((struct SpriteObj *)body_b, 2, 0, -0x24, 0);
        if ((gWorld->mode.byte & 0xC0) == 0x80)
            set_body_part((struct SpriteObj *)body_a, 1, 0, -0x24, 0);
        else if ((gWorld->mode.byte & 0xC0) == 0x40)
            set_body_part((struct SpriteObj *)body_a, 0xFF000000, 0, -0x24, 0);
        if ((gWorld->mode.byte & 0xC0) != 0 && (gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(7, body_a, 0x16, 0);
            obj_free_parts((struct SpriteObj *)body_b);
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
            HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x3000;
        }
        else if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, body_b, 0x16, 0);
            obj_free_parts((struct SpriteObj *)body_b);
            obj_free_parts((struct SpriteObj *)body_a);
            world_mode_set_bit5();
            if (!world_mode_bit2())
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

    if (step_reached(body_a, step_end))
    {
        world_mode_set_bit5();
        HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        obj_free_parts((struct SpriteObj *)body_a);
        goto after_zero;
    }

    if (body_a->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;

    HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x1000;
    obj_free_parts((struct SpriteObj *)body_a);
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_b);
    body_set_pose(6, body_b, 0x16, 0);

after_zero:
    {
        s32 timing_mode = HERO_WORK(body_a)->timing >> 12;

        if (timing_mode != 0 && step_in_window(body_a, window_start, step_end))
        {
            if (timing_mode == 2)
            {
                void (*fn)(struct HeroBody *);

                HERO_WORK(body_a)->timing &= 0xFFF;
                fn = hero_b_ready_chain;
                body->state = fn;
                fn(body);
                return;
            }
            if (timing_mode == 3)
            {
                void (*fn)(struct HeroBody *);

                HERO_WORK(body_a)->timing &= 0xFFF;
                fn = hero_a_snap_to_b_target;
                body->state = fn;
                fn(body);
                return;
            }
        }
    }

    if (step_reached_exit(body_a, lead10))
    {
        set_cur_flags_both(0x40000000);
        body_b->sprite->flags.bits.bit4 = 0;
    }
    if (step_reached_exit(body_a, step_end))
        body_b->sprite->flags.bits.bit4 = 1;

    if ((body_a->flags & HERO_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        effect_spawn_at(0, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct Actor *)body_a);
        body->state = hero_a_active_place_partner_aux;
    }
}

/* Advances hero A's current motion. Once it is done: if A is active on the field, A starts a
 * move onto this body's partner (its target plus its x/y/z offsets, in pixels rounded toward 0)
 * with aux speed 0xC0; then this body goes on in hero_a_timing_window_9804. */
void hero_a_active_place_partner_aux(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->owner;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((hero_a->body.flags & HERO_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            tx = partner->baseX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + partner->ofsX;
            ty = partner->baseY;
            if (ty < 0)
                ty += 0xFF;
            y = (ty >> 8) + partner->ofsY;
            tz = partner->baseZ;
            if (tz < 0)
                tz += 0xFF;
            z = (tz >> 8) + partner->ofsZ;
            place_targets((struct Actor *)body_a, x, y, z, -1);
            set_motion_speed_aux((struct Actor *)body_a, 0, 0xC0);
        }
        HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
        body->state = hero_a_timing_window_9804;
    }
}

/* Hero A timing window: the window is set by the hero's rate; the A key inside it sets
   the pose and the timer, a reached step ends it. A timer mode in the window resolves the
   contact with the partner (a hard hit for mode above 1, a soft one otherwise), spawns
   its effect and sets the flag; a reached step plays the last animation. */
void hero_a_timing_window_9804(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_full;
    s32 rate;
    s32 lead_near;
    s32 lead_far;

    hero_a = gWorld->slots[HERO_SLOT_A];
    a_body = &hero_a->body;
    b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_end = 0x4000;
    step_full = 0x4000;
    step_motion_scaled((struct Actor *)a_body);
    rate = (s16)a_body->motionStart;
    lead_near = step_end - (((rate << 2) + rate) << 1);
    lead_far = step_end + rate * -7;
    step_end += (rate << 2) + rate;

    if (a_body->progress < step_end)
        ((struct HeroFlagBits *)&a_body->flags)->active = 0;

    if ((HERO_WORK(a_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, lead_near))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_40(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a_body, lead_far, step_end))
    {
        set_body_part((struct SpriteObj *)a_body, 1, -0x14, 0x14, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(1, a_body, -0x2A, 0x14);
            obj_free_parts((struct SpriteObj *)a_body);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(a_body, b_body, partner);
                else
                    body_speed_100(a_body, b_body, partner);
                display_flush();
            }
            HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(a_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, step_end))
    {
        world_mode_set_bit4();
        HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a_body);
        goto after_zero;
    }

    if (a_body->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a_body);
    body_set_pose(6, a_body, -0x2A, 0x14);

after_zero:
    {
        s32 timer_mode = HERO_WORK(a_body)->timing >> 12;
        u32 contact_cb;
        s32 link_result;

        if (timer_mode != 0 && step_in_window(a_body, step_full, step_end))
        {
            if (timer_mode > 1)
            {
                contact_cb = 0x040A1388;
                ((struct HeroCcBits *)&a_body->cc)->low = 0;
                a_body->scale = 0x100;
            }
            else
            {
                contact_cb = 0x040A1288;
                ((struct HeroCcBits *)&a_body->cc)->low = 0;
                a_body->scale = 0x100;
            }
            link_result = resolve_contact_action((struct PartnerObj *)a_body, (struct PartnerObj *)partner, 0, 0, contact_cb);
            a_body->count++;
            if (!(contact_cb & 0x10000) && link_result == 1)
            {
                obj_slot_update((struct Actor *)a_body);
                return;
            }
            if (timer_mode > 1)
                effect_spawn_at(0x2E29, a_body->posX / 0x100, a_body->posY / 0x100, a_body->posZ / 0x100, (struct Actor *)partner);
            else
                effect_spawn_at(0x6F7, a_body->posX / 0x100, a_body->posY / 0x100, a_body->posZ / 0x100, (struct Actor *)partner);
            HERO_WORK(a_body)->timing &= 0xFFF;
            ((struct HeroFlagBits *)&a_body->flags)->active = 1;
        }
    }

    if (step_reached(a_body, 0x4000))
    {
        set_slot_value(0x55, -1);
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            sprite_set_action((struct SpriteObj *)a_body, 4, 0x2030, 0);
            a_body->sprite->flags.bits.mode = 0;
        }
    }

    if ((a_body->flags & HERO_MOTION_DONE) != 0)
        body->state = hero_pair_finish_b_place_a_action_copy;
}

/* HeroSprite.flags bit: the current animation has finished. */
#define SPRITE_FLAG_ANIM_DONE 0x08


/* Waits for hero A's animation to end, then sends hero B back to its home target, puts it in its
   idle pose facing along its span and hands it over to the finish-rebuild state; plays sound 0x2B
   and sends hero A home in an arc 0x28 above its target, then starts A's action 4. */
void hero_pair_finish_b_place_a_action_copy(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    if ((body_a->sprite->flags.byte & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            // Home position, 8.8 fixed point rounded toward 0.
            data = body_b->part;
            tx = data->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = tx >> 8;
            ty = data->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = ty >> 8;
            tz = data->targetH;
            if (tz < 0)
                tz += 0xFF;
            z = tz >> 8;
            place_targets((struct Actor *)body_b, x, y, z, -1);
            set_motion_start((struct Actor *)body_b, 0x300);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                s32 flip = 0;
                struct HeroSpan *span = &HERO_WORK(body_b)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            enter_finish_rebuild((struct Actor *)body_b);
        }
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->part;
            tx = data->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = tx >> 8;
            ty = data->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = ty >> 8;
            tz = data->targetH;
            if (tz < 0)
                tz += 0xFF;
            z = tz >> 8;
            place_targets((struct Actor *)body_a, x, y, z, -1);
            tz = body_a->baseZ;
            if (tz < 0)
                tz += 0xFF;
            body_a->arcHeight = (tz >> 8) + 0x28;
            set_motion_offsets((struct Actor *)body_a, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            start_action_4((struct Actor *)body_a);
        }
    }
}

/* Sends hero B (if active) to the body's partner: to the partner's target plus its x/y offsets, at
   motion speed 0x200, and puts B in its idle pose (0x2002, or 0x204F when it has a pose index)
   facing along its span. Then waits in hero_b_progress_end. */
void hero_b_move_to_partner_pose(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->owner;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 tx;
    s32 ty;
    s32 x;
    s32 y;

    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        // Partner's target, 8.8 fixed point rounded toward 0, plus its offset.
        tx = partner->baseX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + partner->ofsX;
        ty = partner->baseY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + partner->ofsY;
        place_targets((struct Actor *)body_b, x, y, 0, -1);
        set_motion_start((struct Actor *)body_b, 0x200);
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        if (body_b->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        sprite = body_b->sprite;
        {
            s32 flip = 0;
            span = &HERO_WORK(body_b)->span;
            if (span->a >= span->b)
                flip = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
        }
        body_b->sprite->flags.bits.mode = 0;
    }
    body->state = (void (*)(struct HeroBody *))hero_b_progress_end;
}
