#include "global.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/hero_node.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_node_carry.h"
#include "hero/bros_timing.h"
#include "hero/bros_walk_partner.h"
#include "system/agb_main.h"

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20

/* sprite_set_action arguments for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F

/* HeroBody.rate that takes progress from 0 to 0x4000 in `frames` frames. */
#define HERO_RATE_FRAMES(frames) MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames)

extern struct World *gWorld;
extern u8 *gParty;

/* Starts a hero pair like hero_pair_start: the pose value comes from the party entry, both hero bodies
 * (A and B) share the partner and animation and get their counters and frame scale reset, then the
 * state moves to hero_pair_place_then_a_clear. Schedules the partner's pose task. */
s32 pair_start_pose_then_place(struct HeroBody *body)
{
    struct HeroData *data;
    struct HeroBody *hero_a_body;
    struct HeroBody *hero_b_body;
    struct HeroBody *partner;
    const u8 *anim;
    s32 pose;
    u8 *record;
    struct World *world;
    u8 **party = &gParty;

    data = body->data;
    pose = data->poseIndex;
    record = *party - (pose * 0x3C + 0x3C);
    data->poseValue = *(u16 *)(record + 0x2A);
    world = gWorld;
    hero_a_body = &world->slots[HERO_SLOT_A]->body;
    hero_b_body = &world->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    hero_b_body->partner = partner;
    hero_a_body->partner = partner;
    anim = body->anim;
    hero_b_body->anim = (void *)anim;
    hero_a_body->anim = (void *)anim;
    partner->unk50 = 0;
    hero_b_body->unk50 = 0;
    hero_a_body->unk50 = 0;
    partner->frame = 0x100;
    hero_b_body->frame = 0x100;
    hero_a_body->frame = 0x100;
    body->state = hero_pair_place_then_a_clear;
    hero_b_body->count = 0;
    hero_a_body->count = 0;
    schedule_pose_task((struct Actor *)partner);
    return 1;
}
