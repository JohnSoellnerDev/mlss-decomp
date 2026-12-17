#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/jitter_place.h"
#include "hero/pair_anim_start.h"
#include "hero/sprite_fx.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "struct/sys.h"

extern struct Sys gSys;

extern struct World *gWorld;
extern u8 *gParty;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit the motion steppers set once the body has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20



/* Advances hero A's progress; once its motion-done flag (0x20) is set, sets slot 0xAF to -1, starts
   action 0x2024 when hero A is in move mode 2 or 4 (and sets the sprite's mode to 1), then hands the
   state over to hero_a_rate_anim. */
void hero_a_active_anim_24(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    state_stack_advance_progress((struct Actor *)body_a);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2024, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_a_rate_anim;
    }
}

/* Runs hero A's motion. Once it has ended (flags 0x20), a hero A whose mode is 2 or 4 gets the standing
 * action 0 back, unflipped and in mode 0, and the body goes on to hero_a_rate_wait. */
void hero_a_active_anim_none(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    step_motion((struct Actor *)body_a);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = hero_a_rate_wait;
    }
}

/* Waits until the body's linked next state (unkA8) is set, the state a partner was handed over with.
 * If there is none, clears the body's flag bit1 in the data and stops the body when its unkF6 is 0;
 * otherwise the body moves on to that linked state. */
void owner_take_link_state(struct HeroBody *body)
{
    s32 link;

    link = body->unkA8;
    if (link == 0)
    {
        ((struct HeroFlag111Bits *)&body->data->flags111)->bit1 = 0;
        if (body->data->unkF6 == 0)
            obj_stop((struct Actor *)body);
        else
            body->state = (void (*)(struct HeroBody *))link;
    }
}

/* Sets up a hero pair like the other pair_* starters: the pose value comes from the party entry of
 * the pose index, both hero bodies (A and B) share the partner and animation and get their counters and
 * scale reset, then the state moves to hero_pair_place_finish_ab. Schedules the partner's pose task. */
u32 hero_pair_setup(struct HeroBody *body)
{
    struct HeroData *data;
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *hero_a_body;
    struct HeroBody *hero_b_body;
    struct HeroBody *partner;
    void *anim;
    u8 **party;
    u8 *entry;
    s32 pose;

    party = &gParty;
    data = body->data;
    pose = data->poseIndex;
    entry = *party - ((((pose << 4) - pose) << 2) + 0x3C);
    data->poseValue = *(u16 *)(entry + 0x2A);
    hero_a = gWorld->slots[HERO_SLOT_A];
    hero_a_body = &hero_a->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    hero_b_body = &hero_b->body;
    partner = body->partner;
    hero_b_body->partner = partner;
    hero_a_body->partner = partner;
    anim = body->anim;
    hero_b_body->anim = anim;
    hero_a_body->anim = anim;
    partner->unk50 = 0;
    hero_b_body->unk50 = 0;
    hero_a_body->unk50 = 0;
    partner->frame = 0x100;
    hero_b_body->frame = 0x100;
    hero_a_body->frame = 0x100;
    body->state = hero_pair_place_finish_ab;
    hero_b_body->count = 0;
    hero_a_body->count = 0;
    schedule_pose_task((struct Actor *)partner);
    return 1;
}

/* Ends a paired move: sets world state 5 and its mode bits from two party flags, then puts each
 * hero still in body mode 2 or 4 back beside its data's target point (A at +8,+16, B at -10,-16),
 * starts its stand animation (0x2034 for A, 0x2063 for B) and finishes A's move, before handing
 * body over to hero_b_step_active_to_176c. */
void hero_pair_place_finish_ab(struct HeroBody *body)
{
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroBody *bodyA;
    struct HeroBody *bodyB;
    struct HeroData *data;
    s32 none;
    s32 x;
    s32 y;
    s32 z;

    gWorld->unk0E = 5;
    /* world mode bits 6-7 from a party flag bit at 0x46 and one at 0x48 */
    gWorld->mode.bits.hi2 =
        (((struct PartyByteA *)&gParty[0x46])->high6 & 1)
        + ((((u32)*(u16 *)(gParty + 0x48) << 22) >> 26) & 1) * 2;
    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    none = -1;
    set_slot_value(0x88, none);
    if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
    {
        data = bodyA->data;
        x = data->targetX / 0x100 + 8;
        y = data->targetY / 0x100 + 0x10;
        z = data->targetH / 0x100;
        place_targets((struct Actor *)bodyA, x, y, z, none);
        set_motion_start((struct Actor *)bodyA, 0x200);
    }
    if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2034, 0);
        ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
    }
    if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
    {
        bodyA->state = 0;
        enter_finish_flag((struct Actor *)bodyA);
    }
    if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
    {
        data = bodyB->data;
        x = data->targetX / 0x100 - 0xA;
        y = data->targetY / 0x100 - 0x10;
        z = data->targetH / 0x100;
        place_targets((struct Actor *)bodyB, x, y, z, -1);
        set_motion_start((struct Actor *)bodyB, 0x200);
    }
    if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2063, 0);
        ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
    }
    body->state = hero_b_step_active_to_176c;
}
