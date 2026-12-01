#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u16 unk0;
    u16 unk2;
    u8 filler4[0x0E - 0x04];
    u16 unkE;
    u8 filler10[0x11 - 0x10];
    u8 mirrorFlags;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
};

struct HeroMirrorBits
{
    u8 unk0 : 6;
    u8 mirror : 1;
    u8 unk7 : 1;
};

struct HeroSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct HeroCcBits
{
    u8 low : 7;
    u8 bit7 : 1;
};

struct HeroFlagBits
{
    u8 unk0 : 5;
    u8 active : 1;
    u8 unk6 : 2;
};

struct HeroData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 fillerE4[0xEC - 0xE4];
    s16 pose;
    u8 fillerEE[0x114 - 0xEE];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags;
};

struct HeroBody
{
    u8 filler0[0x08];
    struct HeroSprite *sprite;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x24 - 0x1C];
    u16 count;
    u8 filler26[0x28 - 0x26];
    struct HeroData *data;
    struct HeroBody *partner;
    struct HeroBody *next;
    struct HeroNode *node;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x47 - 0x44];
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    const u8 *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    u16 progress;
    u8 filler80[0x84 - 0x80];
    s16 spanA;
    s16 spanB;
    u8 filler88[0x92 - 0x88];
    s16 height;
    u8 filler94[0xAC - 0x94];
    s16 step;
    u16 timer;
    u8 fillerB0[0xC3 - 0xB0];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 fillerC6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
};

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
    u8 fillerD8[0x110 - 0xD8];
    u8 flags110;
};

struct World
{
    u8 filler0[0x0A];
    u8 mode;
    u8 filler0B[0x0C - 0x0B];
    u8 flags;
    u8 filler0D[0x0E - 0x0D];
    u8 unk0E;
    u8 filler0F[0x58 - 0x0F];
    struct Hero *list[6];
    struct Hero *heroA;
    struct Hero *heroB;
};

extern struct World *gWorld;
extern u8 *gParty;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit set once the sprite's current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* HeroBody.flags bit the motion steppers set once the body has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20

/* sprite_set_action ids for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F

void state_stack_advance_progress(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void step_motion(struct HeroBody *body);
void set_slot_value(u32 id, s32 value);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void set_motion_start(struct HeroBody *body, u32 speed);
void step_motion_checked(struct HeroBody *body);
void enter_finish_rebuild(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void schedule_pose_task(struct HeroBody *partner);
void hero_a_stop_anim_if_active(struct HeroBody *body);
void hero_b_stop_anim_if_active(struct HeroBody *body);
void hero_b_anim_on_sprite(struct HeroBody *body);
void hero_b_begin_step_16(struct HeroBody *body);
void hero_a_go_to_b_target(struct HeroBody *body);
void hero_a_active_anim_24(struct HeroBody *body);
void hero_pair_place_mirror(struct HeroBody *body);
void hero_a_move_ba294(struct HeroBody *body);
void hero_a_place_at_target(struct HeroBody *body);
void hero_a_pair_finish(void);
void hero_a_approach_91e0(struct HeroBody *body);
void hero_a_step_slot_anim(struct HeroBody *body);
void hero_b_step_slot_anim(struct HeroBody *body);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
u32 find_frame_entry(struct HeroBody *obj, u32 index);

/* Hero A's state: once its current animation has finished, plays action 0xB and sets up a
   jump arc back to its home position (data->target), peaking 32 px above it, then lets
   hero_a_step_slot_anim fly the jump. */
void hero_a_place_at_target(struct HeroBody *body)
{
    struct Hero *hero = gWorld->heroA;
    struct HeroBody *hero_a = &hero->body;
    struct HeroData *data;
    s32 x;
    s32 y;
    s32 z;
    s32 t;

    if ((hero_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action(hero_a, 0xB, 0x2000, 0);
            ((struct HeroSpriteBits *)&hero_a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(hero_a->mode))
        {
            /* home position, 8.8 -> pixels */
            data = hero_a->data;
            t = data->targetX;
            if (t < 0)
                t += 0xFF;
            x = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xFF;
            y = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xFF;
            z = t >> 8;
            place_targets(hero_a, x, y, z, -1);
            t = hero_a->targetZ;
            if (t < 0)
                t += 0xFF;
            hero_a->height = (t >> 8) + 0x20;
            set_motion_offsets(hero_a, 0x700);
        }
        body->state = hero_a_step_slot_anim;
    }
}

/* Hero A's jump step: once A lands (step_motion_checked sets the motion-done flag), plays
   sound 0x53 and, while A is active, sends it back to its home position (data->target),
   makes it stand (mirrored unless spanA < spanB) and hands it to enter_finish_rebuild. */
void hero_a_pair_finish(void)
{
    struct Hero *hero = gWorld->heroA;
    struct HeroBody *hero_a = &hero->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    u8 *mode;
    s16 *span;
    s32 mirror;
    s32 x;
    s32 y;
    s32 z;
    s32 t;

    step_motion_checked(hero_a);
    if ((hero->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            /* home position, 8.8 -> pixels */
            data = hero_a->data;
            t = data->targetX;
            if (t < 0)
                t += 0xFF;
            x = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xFF;
            y = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xFF;
            z = t >> 8;
            place_targets(hero_a, x, y, z, -1);
            set_motion_start(hero_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(hero_a->mode))
        {
            if (hero_a->data->pose == -1)
                sprite_set_action(hero_a, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action(hero_a, 0, HERO_ACTION_STAND_POSED, 0);
            sprite = hero_a->sprite;
            mirror = 0;
            span = &hero_a->spanA;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirrorFlags)->mirror = mirror;
            ((struct HeroSpriteBits *)&hero_a->sprite->flags)->mode = 0;
        }
        mode = &hero_a->mode;
        if (HERO_MODE_ACTIVE(*mode))
        {
            hero_a->state = 0;
            enter_finish_rebuild(hero_a);
        }
    }
}

/* Steps hero A along its motion. When the motion is done it plays slot 0x2E, switches hero A to
   the 0xD action (in mode 1) if it is in one of the two active modes, and hands the state over to
   hero_a_stop_anim_if_active. */
void hero_a_step_slot_anim(struct HeroBody *body)
{
    struct Hero *heroA = gWorld->heroA;
    struct HeroBody *heroBody = &heroA->body;

    step_motion(heroBody);
    if ((heroA->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x2E, -1);
        if (HERO_MODE_ACTIVE(heroA->body.mode))
        {
            sprite_set_action(heroBody, 0xD, 0x2000, 0);
            ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 1;
        }
        body->state = hero_a_stop_anim_if_active;
    }
}

/* Steps hero B along its motion. When the motion is done it plays slot 0x2E, switches hero B to
   action 8 with image 0x204D (in mode 1) if it is in one of the two active modes, and hands the state
   over to hero_b_stop_anim_if_active. */
void hero_b_step_slot_anim(struct HeroBody *body)
{
    struct Hero *heroB = gWorld->heroB;
    struct HeroBody *heroBody = &heroB->body;

    step_motion(heroBody);
    if ((heroB->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x2E, -1);
        if (HERO_MODE_ACTIVE(heroB->body.mode))
        {
            sprite_set_action(heroBody, 8, 0x204D, 0);
            ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 1;
        }
        body->state = hero_b_stop_anim_if_active;
    }
}

/* Hero A's pose animation: while its body is active on the field, play the stand action
 * (0x2000 when the hero has no pose, otherwise 0x204D) and set the sprite's mode to 1.
 * Then hand the body over to hero_a_go_to_b_target. */
void hero_a_anim_by_pose(struct HeroBody *body)
{
    struct Hero *hero = gWorld->heroA;
    struct HeroBody *hero_body = &hero->body;

    if (HERO_MODE_ACTIVE(hero->body.mode))
    {
        if (hero_body->data->pose == -1)
            sprite_set_action(hero_body, 4, 0x2000, 0);
        else
            sprite_set_action(hero_body, 4, 0x204D, 0);
        ((struct HeroSpriteBits *)&hero_body->sprite->flags)->mode = 1;
    }
    body->state = hero_a_go_to_b_target;
}

/* Hero B's state: advances its state-stack progress. Once its motion has reached the target
 * (HERO_FLAG_MOTION_DONE), a body that is active on the field plays action 0x205E and holds
 * the last frame; then the body hands over to hero_b_anim_on_sprite. */
void hero_b_advance_anim(struct HeroBody *body)
{
    struct Hero *hero = gWorld->heroB;
    struct HeroBody *hero_b = &hero->body;

    state_stack_advance_progress(hero_b);
    if ((hero->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action(hero_b, 0, 0x205E, 0);
            ((struct HeroSpriteBits *)&hero_b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_anim_on_sprite;
    }
}

/* Runs hero B's motion step. Once the motion is done (flag 0x20), a hero in
 * action mode 2 or 4 goes back to its standing sprite action, its mirror and
 * sprite mode are cleared, and the body moves on to hero_b_begin_step_16. */
void hero_b_stop_anim(struct HeroBody *body)
{
    struct Hero *hero = gWorld->heroB;
    struct HeroBody *heroBody = &hero->body;

    step_motion(heroBody);
    if ((hero->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action(heroBody, 0, 0xFFFFFFFF, 0);
            ((struct HeroMirrorBits *)&heroBody->sprite->mirrorFlags)->mirror = 0;
            ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 0;
        }
        body->state = hero_b_begin_step_16;
    }
}

/* Once hero A's current animation has finished, puts its sprite back on action 0 (unmirrored, mode 0)
 * and clears its state. `body` is unused: the state callbacks all take it. */
void hero_a_stop_anim_if_active(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->heroA->body;

    if ((heroA->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        sprite_set_action(heroA, 0, 0xFFFFFFFF, 0);
        ((struct HeroMirrorBits *)&heroA->sprite->mirrorFlags)->mirror = 0;
        ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
        heroA->state = 0;
    }
}

/* Stops hero B's animation when its sprite is flagged as finished (bit 3): plays action 0 with no
   argument, clears the sprite's mirror and mode bits, and drops the body's state handler. */
void hero_b_stop_anim_if_active(struct HeroBody *body)
{
    struct HeroBody *heroB = &gWorld->heroB->body;

    if ((heroB->sprite->flags & 8) != 0)
    {
        sprite_set_action(heroB, 0, 0xFFFFFFFF, 0);
        ((struct HeroMirrorBits *)&heroB->sprite->mirrorFlags)->mirror = 0;
        ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 0;
        heroB->state = 0;
    }
}

/* Starts the pose for both heroes of the pair: reads the pose value from the party record, gives the
   partner and both heroes the same animation, partner and frame, and resets their counters. Then it
   hands over to hero_pair_place_mirror and schedules the partner's pose task. Returns 1. */
s32 hero_pair_start_c(struct HeroBody *body)
{
    struct HeroData *data;
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    const u8 *anim;
    s32 pose;
    u8 *poseRecord;
    struct World *world;
    u8 **party = &gParty;

    data = body->data;
    pose = data->pose;
    poseRecord = *party - (pose * 60 + 0x3C);
    data->poseValue = *(u16 *)(poseRecord + 0x2A);
    world = gWorld;
    heroA = &world->heroA->body;
    heroB = &world->heroB->body;
    partner = body->partner;
    heroB->partner = partner;
    heroA->partner = partner;
    anim = body->anim;
    heroB->anim = anim;
    heroA->anim = anim;
    partner->unk50 = 0;
    heroB->unk50 = 0;
    heroA->unk50 = 0;
    partner->frame = 0x100;
    heroB->frame = 0x100;
    heroA->frame = 0x100;
    body->state = hero_pair_place_mirror;
    heroB->count = 0;
    heroA->count = 0;
    schedule_pose_task(partner);
    return 1;
}
