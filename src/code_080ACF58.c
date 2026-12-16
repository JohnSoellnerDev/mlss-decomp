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

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

extern struct World *gWorld;
extern u8 *gParty;

void state_stack_advance_progress(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void step_motion(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct HeroBody *body, u32 speed);
void enter_finish_rebuild(struct HeroBody *body);
void schedule_pose_task(struct HeroBody *obj);
void set_motion_speed_aux(struct HeroBody *body, u32 speed, u32 aux);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
u32 find_frame_entry(struct HeroBody *obj, u32 index);
s32 resolve_contact_action(struct HeroBody *body, struct HeroBody *partner, u32 a, u32 b, u32 cb);
void obj_slot_update(struct HeroBody *obj);

void hero_a_active_copy_pos_fx(struct HeroBody *body);
void hero_a_step_16_b_idle_alt(struct HeroBody *body);
void hero_b_active_place_at_a_pose(struct HeroBody *body);

void hero_a_link_to_partner_fx(struct HeroBody *body);
void hero_a_active_set_targets(struct HeroBody *body);
void hero_a_active_fx_mirror(struct HeroBody *body);
void hero_pair_place_finish_sprite(struct HeroBody *body);
void hero_a_on_partner(struct HeroBody *body);
void hero_a_active_step_12(struct HeroBody *body);
void hero_a_active_follow_b_aux(struct HeroBody *body);
void hero_a_step_threshold_c16c(struct HeroBody *body);
void hero_a_sprite_set_targets(struct HeroBody *body);
void hero_a_step_stage_fx(struct HeroBody *body);
void active_targets_hero_pair_place_finish_b(struct HeroBody *body);

void hero_b_pose_anim(struct HeroBody *body);
void noop_state_080acec0(struct HeroBody *body);
void hero_b_on_object(struct HeroBody *body);

s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
void hero_a_stop_anim(struct HeroBody *body);

static inline void *tracked_obj(void)
{
    return gWorld->focus24C;
}

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/*
 * Hero state: the heroes reached the tracked object. Copies two party flags
 * (bit 13 and bit 31 of the party word at +8) into the top two bits of the
 * world's mode byte and clears slot 0x53. Each hero whose mode is 2 or 4 is
 * sent to a spot below the tracked object (hero B at +0x50, hero A at +0x28
 * in X, both +0x6E in Y), plays action 0x2002 (no pose) or 0x204F and faces
 * along its span; hero B then drops its state and rebuilds. This body then
 * waits in hero_a_stop_anim.
 */
void hero_b_on_object(struct HeroBody *body)
{
    struct World *world;
    struct HeroBody *bodyA;
    struct HeroBody *bodyB;
    s16 *span;
    u32 fieldLow;
    u32 fieldHigh;
    u8 flagBit13;
    u32 flagBit31;
    u32 modeBits;

    gWorld->unk0E = 1;
    world = gWorld;
    flagBit13 = ((*(u32 *)(gParty + 8) << 14) >> 27) & 1;
    fieldLow = gParty[0xB] >> 6;
    fieldHigh = gParty[0xC];
    flagBit31 = ((((fieldHigh & 0xF) << 2) | fieldLow) >> 1) & 1;
    modeBits = (flagBit13 + (flagBit31 << 1)) << 6;
    world->modeByte = (world->modeByte & 0x3F) | modeBits;
    bodyA = &gWorld->heroA->body;
    bodyB = &gWorld->heroB->body;
    set_slot_value(0x53, -1);

    /* hero B: walk to the object, play the arrive action and rebuild */
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        place_targets(bodyB, (s16)obj_last_x(tracked_obj()) + 0x50, (s16)obj_last_y(tracked_obj()) + 0x6E, 0, -1);
        set_motion_start(bodyB, 0x200);
    }
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        if (bodyB->data->poseIndex == -1)
            sprite_set_action(bodyB, 0, 0x2002, 0);
        else
            sprite_set_action(bodyB, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = (span = (s16 *)&bodyB->span)[0] >= span[1];
        ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
    }
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        bodyB->state = 0;
        enter_finish_rebuild(bodyB);
    }

    /* hero A: walk to the object and play the arrive action */
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        place_targets(bodyA, (s16)obj_last_x(tracked_obj()) + 0x28, (s16)obj_last_y(tracked_obj()) + 0x6E, 0, -1);
        set_motion_start(bodyA, 0x200);
    }
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        if (bodyA->data->poseIndex == -1)
            sprite_set_action(bodyA, 0, 0x2002, 0);
        else
            sprite_set_action(bodyA, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = (span = (s16 *)&bodyA->span)[0] >= span[1];
        ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
    }
    body->state = hero_a_stop_anim;
}
