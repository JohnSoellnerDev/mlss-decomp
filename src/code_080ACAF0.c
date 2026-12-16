#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit 3: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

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

void hero_a_active_copy_pos_fx(struct HeroBody *body);
void hero_a_step_16_b_idle_alt(struct HeroBody *body);
void hero_b_active_place_at_a_pose(struct HeroBody *body);
void hero_b_pose_anim(struct HeroBody *body);
void noop_state_080acec0(struct HeroBody *body);
void hero_b_on_object(struct HeroBody *body);

/*
 * Once hero A's animation has finished (sound 0x53), sends hero B and then hero A back to
 * their home positions (data->target) at speed 0x400, each in its standing pose (0x2002, or
 * 0x204F when it has a pose index) facing the way its span says, and leaves both waiting in
 * enter_finish_rebuild for the walk to end.
 */
void active_targets_hero_pair_place_finish_b(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = world->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    struct HeroSpan *span;
    s32 flip;

    if ((body_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);

        /* hero B */
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            data = body_b->data;
            place_targets(body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action(body_b, 0, 0x2002, 0);
            else
                sprite_set_action(body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                flip = 0;
                span = &body_b->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            enter_finish_rebuild(body_b);
        }

        /* hero A */
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->data;
            place_targets(body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action(body_a, 0, 0x2002, 0);
            else
                sprite_set_action(body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                flip = 0;
                span = &body_a->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            enter_finish_rebuild(body_a);
        }
    }
}

/* Advances hero B's motion. When that motion has finished (flags 0x20), hero A is handed over to
 * hero_a_active_copy_pos_fx if it is drawn (active), and hero B's state is cleared. */
void hero_b_active_hand_over(void)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
            body_a->state = hero_a_active_copy_pos_fx;
        body_b->state = 0;
    }
}

/* Ready step of hero A's chain: when hero B is in a pose-animation mode (mode bits 1-2 are 1 or 2,
   i.e. mode & 6 is 2 or 4), B switches to hero_b_pose_anim; then this body goes to its no-op state. */
void hero_b_ready_chain(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        body_b->state = hero_b_pose_anim;
    body->state = noop_state_080acec0;
}

/* Steps hero B's body. Once its progress passes 0x1FFF, plays sound 0x53; when
 * the body is in mode 2 or 4, switches its sprite to action 1 (0x205F) and sets
 * the sprite's flag bit 4, then returns the body to state 0. */
void hero_b_progress_end(void)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    step_motion(body_b);
    if (hero_b->body.progress > 0x1FFF)
    {
        set_slot_value(0x53, -1);
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            sprite_set_action(body_b, 1, 0x205F, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        ((struct HeroSpriteFlag4Bits *)&body_b->sprite->flags)->bit4 = 1;
        body_b->state = 0;
    }
}

/* Hero A's step: once its body has flag 0x20 set, a body in an active state (mode & 6 is 2 or 4)
 * drops back to action 0 with no mirror and mode 0, then the caller moves to hero_a_step_16_b_idle_alt. */
void hero_a_active_clear_anim(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;

    step_motion(body_a);
    if ((hero_a->body.flags & 0x20) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            sprite_set_action(body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = hero_a_step_16_b_idle_alt;
    }
}

/* Hero B is drawn in its pose: restart its pose animation (image 0x2000, or 0x204D when it has
 * a pose index), set the sprite's mode to 1, and hand hero A's body over to place-at-pose. */
void hero_b_pose_anim(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    if (HERO_MODE_ACTIVE(hero_b->body.mode))
    {
        if (body_b->data->poseIndex == -1)
            sprite_set_action(body_b, 4, 0x2000, 0);
        else
            sprite_set_action(body_b, 4, 0x204D, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    body->state = hero_b_active_place_at_a_pose;
}

/* Empty hero state: does nothing. */
void noop_state_080acec0(struct HeroBody *body)
{
}

/*
 * Starts a hero pair in the current pose. Takes the pose's value from the party record (the
 * party entry for poseIndex), gives both heroes A and B the partner's pointer and anim, clears
 * their counters and sets their frame to 0x100, then moves the body to hero_b_on_object and
 * schedules the partner's pose task. Returns 1.
 */
u32 pair_start_pose(struct HeroBody *body)
{
    struct HeroData *data;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    void *anim;
    s32 poseIndex;
    u8 *partyRecord;
    struct World *world;
    u8 **party = &gParty;

    data = body->data;
    poseIndex = data->poseIndex;
    partyRecord = *party - (poseIndex * 60 + 0x3C);
    data->poseValue = *(u16 *)(partyRecord + 0x2A);
    world = gWorld;
    body_a = &world->heroA->body;
    body_b = &world->heroB->body;
    partner = body->partner;
    body_b->partner = partner;
    body_a->partner = partner;
    anim = body->anim;
    body_b->anim = anim;
    body_a->anim = anim;
    partner->unk50 = 0;
    body_b->unk50 = 0;
    body_a->unk50 = 0;
    partner->frame = 0x100;
    body_b->frame = 0x100;
    body_a->frame = 0x100;
    body->state = hero_b_on_object;
    body_b->count = 0;
    body_a->count = 0;
    schedule_pose_task(partner);
    return 1;
}
