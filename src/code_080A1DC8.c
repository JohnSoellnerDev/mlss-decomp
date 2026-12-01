#include "global.h"
#include "ram_routines.h"

struct BodyData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler0E4[0xEC - 0xE4];
    s16 pose;
    u8 filler0EE[0x114 - 0xEE];
    u32 poseVal;
    u8 filler118[0x11E - 0x118];
    u16 flags;
};

struct SpriteEntry
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
};

#define BODY_FLAG_MOTION_DONE 0x20 /* Body.flags: step_motion has reached the end of its motion */

/* Body.speedZ when a body starts its fall: -0x1B3 in 8.8 fixed point, eased back toward 0 each frame */
#define BODY_SPEED_Z_START 0xFE4D

struct Body
{
    u8 filler0[8];
    struct SpriteEntry *sprite;
    u8 filler0C[4];
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x24 - 0x1C];
    u16 count;
    u8 filler26[0x28 - 0x26];
    struct BodyData *data;
    struct Body *partner;
    u8 filler30[0x38 - 0x30];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x47 - 0x44];
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    u32 state;
    u32 slot50;
    u8 filler54[0x6C - 0x54];
    u32 anim;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 unk75;
    u8 mode;
    u8 unk77;
    u8 unk78;
    u8 flags;
    u16 rate;
    u16 speed;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    s16 spanA;
    s16 spanB;
    u8 filler88[0x92 - 0x88];
    u16 arc;
    s32 motionX;
    s32 motionY;
    u8 filler9C[0xAC - 0x9C];
    s16 stepLen;
    u16 timer;
    u8 fillerB0[0xB2 - 0xB0];
    u16 speedZ;
    u8 fillerB4[0xC3 - 0xB4];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 fillerC6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
};

struct SpriteMirrorByte
{
    u8 lo6 : 6;
    u8 mirror : 1;
    u8 hi : 1;
};

struct SpriteModeByte
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 active : 1;
    u8 hi : 4;
};

struct BodyFlagBits
{
    u8 lo5 : 5;
    u8 active : 1;
    u8 hi : 2;
};

struct Hero
{
    u8 filler0[8];
    struct Body body;
};

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 filler0B[0x70 - 0x0B];
    struct Hero *heroA;
    struct Hero *heroB;
};

extern struct World *gWorld;

void sprite_set_action(struct Body *body, u32 action, s32 arg, u32 extra);
void hero_b_advance_and_place(struct Body *body);
void set_slot_value(u32 id, s32 value);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct Body *owner);
void enter_finish_rebuild(struct Body *body);
void obj_slot_update(struct Body *body);
void set_motion_offsets(struct Body *body, u32 a);
s32 resolve_contact_action(struct Body *a, struct Body *b, u32 c, u32 d, u32 e);
struct CcBits
{
    u8 lo7 : 7;
    u8 top : 1;
};
void hero_a_link_when_ready(struct Body *body);
void hero_a_begin_step_rate6(struct Body *body);
void hero_a_place_at_data_target(struct Body *body);
void hero_pair_step_and_place(struct Body *body);
void hero_a_end_anim_clear(struct Body *body);
void hero_b_release(struct Body *body);
void hero_b_begin_step_rate2(struct Body *body);
void hero_b_advance_anim4(struct Body *body);
void hero_b_move_to_partner_target(struct Body *body);
void hero_b_step_end_fx(struct Body *body);
void hero_b_link_when_ready(struct Body *body);
void hero_b_begin_step_rate6(struct Body *body);
void hero_b_place_at_data_target(struct Body *body);
void hero_pair_meet(struct Body *body);
void hero_pair_place_both_finish_t399(void);

void step_motion(struct Body *body);
void state_stack_advance_progress(struct Body *body);
void step_motion_then_end(struct Body *body);
void enter_body_speed_z_step(struct Body *body);
void enter_body_fall_with_speed(struct Body *body);
void hero_a_begin_step(struct Body *body);
void body_step_then_end(struct Body *body);
void place_targets(struct Body *body, s32 x, s32 y, s32 z, s32 flag);
void set_motion_start(struct Body *body, u32 speed);
void body_fall_with_speed(struct Body *body);
void body_speed_z_step(struct Body *body);
void set_cur_flags_both(u32 value);

extern u8 gSys[];

struct SysKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
};

struct WorldModeBits
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

struct WorldMode2Bits
{
    u8 lo2 : 2;
    u8 g23 : 2;
    u8 hi4 : 4;
} __attribute__((packed));

static inline void world_mode_set_bit5(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 2;
}

static inline u32 world_mode_bit2(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~2) != 0;
}

/* Step length within x and progress at least x (x clamped to 0..0x7FFF). */
static inline u32 step_reached(struct Body *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (a->stepLen <= x)
    {
        t = a->progress;
        r = 1;
        if (t >= x)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* Step length within x and progress at least x (x not clamped). */
static inline u32 step_reached_at(struct Body *a, s32 x)
{
    u32 r;
    s32 t;

    if (a->stepLen > x)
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

/* Progress at least lo and step length within hi (clamped, lo at most hi). */
static inline u32 step_in_window(struct Body *a, s32 lo, s32 hi)
{
    u32 r;
    s32 t;

    if (lo < 0)
        lo = 0;
    if (hi < 0)
        hi = 0;
    if (lo > 0x4000)
        lo = 0x4000;
    if (hi > 0x7FFF)
        hi = 0x7FFF;
    if (hi < lo)
        lo = hi;
    if (a->progress >= lo)
    {
        t = a->stepLen;
        r = 1;
        if (t <= hi)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* State step for hero A: a partner that is idle (no state) and higher than 0x800 is linked back to
 * this body and, while it is on the field, sent into enter_body_speed_z_step. Then it resets slot
 * 0x63, clears hero A's cc bits and puts its scale back to 0x100 (1.0), and runs the contact action
 * (code 0x040A1100) against the partner: while that returns 1 hero A's slot keeps updating,
 * otherwise this body goes on in hero_a_begin_step_rate6. hero_b_link_when_ready is hero B's. */
void hero_a_link_when_ready(struct Body *body)
{
    struct Body *heroBody;
    struct Body *partner;
    s32 result;

    heroBody = &gWorld->heroA->body;
    partner = body->partner;
    if (partner->state == 0 && partner->targetZ > 0x800)
    {
        partner->partner = body;
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((partner->mode & 6) == 2 || (partner->mode & 6) == 4)
        {
            partner->state = (u32)enter_body_speed_z_step;
        }
    }
    set_slot_value(0x63, -1);
    ((struct CcBits *)&heroBody->cc)->lo7 = 0;
    heroBody->scale = 0x100;
    result = resolve_contact_action(heroBody, partner, 0, 0, 0x040A1100);
    heroBody->count++;
    if (result == 1)
    {
        obj_slot_update(heroBody);
    }
    else
    {
        body->state = (u32)hero_a_begin_step_rate6;
    }
}

/*
 * State step for hero A, once its sprite's flag 8 is set: if the hero is on the field (mode bits 1-2
 * are 2 or 4), resets its step rate to 0x4000 / 6 and its progress to 0, and clears its active flag.
 * Then goes on to hero_a_place_at_data_target.
 */
void hero_a_begin_step_rate6(struct Body *body)
{
    struct Hero *hero;

    hero = gWorld->heroA;
    if (hero->body.sprite->flags & 8)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 6);
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (u32)hero_a_place_at_data_target;
    }
}

/* State step for hero A: advances its progress, and once that step is done (flags bit 5) sends it,
 * while it is on the field, on an arc (peak its new target height + 0x16, motion 0x833) to the
 * target point its data holds; then hero_pair_step_and_place. */
void hero_a_place_at_data_target(struct Body *body)
{
    struct Hero *hero;
    struct Body *heroBody;
    struct BodyData *data;
    s32 term;
    s32 x;
    s32 y;
    s32 z;

    hero = gWorld->heroA;
    heroBody = &hero->body;
    state_stack_advance_progress(heroBody);
    if (hero->body.flags & 0x20)
    {
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            /* the data's target, from 8.8 fixed point to pixels */
            data = heroBody->data;
            term = data->targetX;
            if (term < 0)
                term += 0xff;
            x = term >> 8;
            term = data->targetY;
            if (term < 0)
                term += 0xff;
            y = term >> 8;
            term = data->targetZ;
            if (term < 0)
                term += 0xff;
            z = term >> 8;
            place_targets(heroBody, x, y, z, -1);
            term = heroBody->targetZ;
            if (term < 0)
                term += 0xff;
            heroBody->arc = (term >> 8) + 0x16;
            set_motion_offsets(heroBody, 0x833);
        }
        heroBody->timer &= 0xFFF;
        body->state = (u32)hero_pair_step_and_place;
    }
}

/*
 * State step for hero A, after its arc: steps its motion. When it has arrived (its progress reached the
 * end of the motion's ratio), hero B gets the pose and the target its data holds, and walks there. Once
 * hero A's step is done (flags bit 5), a spark effect plays at its position and the state moves on to
 * hero_a_end_anim_clear.
 */
void hero_pair_step_and_place(struct Body *body)
{
    struct Hero *hero_a;
    struct Body *hero_a_body;
    struct Body *hero_b_body;
    struct BodyData *data;
    register s32 ratio asm("r2");
    s32 motion_x;
    s32 motion_y;
    s32 arrived;
    s32 progress;
    s32 term;
    s32 x;
    s32 y;
    s32 z;
    s16 *span;

    hero_a = gWorld->heroA;
    hero_a_body = &hero_a->body;
    hero_b_body = &gWorld->heroB->body;
    step_motion(hero_a_body);
    motion_x = hero_a->body.motionX;
    motion_y = hero_a->body.motionY;
    ratio = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(motion_y << 14, motion_x);
    if (hero_a->body.stepLen <= ratio)
    {
        progress = hero_a->body.progress;
        arrived = 1;
        if (progress >= ratio)
            goto reached_done;
    }
    arrived = 0;
reached_done:
    if (arrived)
    {
        if ((hero_a_body->mode & 6) == 2 || (hero_a_body->mode & 6) == 4)
        {
            if (hero_a_body->data->pose == -1)
            {
                sprite_set_action(hero_a_body, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action(hero_a_body, 6, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&hero_a_body->sprite->flags)->mode = 1;
        }
        if ((hero_b_body->mode & 6) == 2 || (hero_b_body->mode & 6) == 4)
        {
            data = hero_b_body->data;
            term = data->targetX;
            if (term < 0)
                term += 0xff;
            x = term >> 8;
            term = data->targetY;
            if (term < 0)
                term += 0xff;
            y = term >> 8;
            term = data->targetZ;
            if (term < 0)
                term += 0xff;
            z = term >> 8;
            place_targets(hero_b_body, x, y, z, -1);
            set_motion_start(hero_b_body, 0x400);
        }
        if ((hero_b_body->mode & 6) == 2 || (hero_b_body->mode & 6) == 4)
        {
            if (hero_b_body->data->pose == -1)
            {
                sprite_set_action(hero_b_body, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action(hero_b_body, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&hero_b_body->sprite->unk11)->mirror = (span = &hero_b_body->spanA)[0] >= span[1];
            ((struct SpriteModeByte *)&hero_b_body->sprite->flags)->mode = 0;
        }
        if ((hero_b_body->mode & 6) == 2 || (hero_b_body->mode & 6) == 4)
        {
            hero_b_body->state = 0;
            enter_finish_rebuild(hero_b_body);
        }
    }
    if (hero_a_body->flags & 0x20)
    {
        if ((hero_a_body->mode & 6) == 2 || (hero_a_body->mode & 6) == 4)
        {
            if (hero_a_body->data->pose == -1)
            {
                sprite_set_action(hero_a_body, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action(hero_a_body, 8, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&hero_a_body->sprite->flags)->mode = 1;
        }
        x = hero_a_body->x;
        if (x < 0)
            x += 0xff;
        x >>= 8;
        y = hero_a_body->y;
        if (y < 0)
            y += 0xff;
        y >>= 8;
        z = hero_a_body->z;
        if (z < 0)
            z += 0xff;
        z >>= 8;
        effect_spawn_at(0x1E, x, y, z, hero_a_body);
        body->state = (u32)hero_a_end_anim_clear;
    }
}

/* Ends hero A's animation once its sprite reports the end (flag 8): a hero in mode 2 or 4 is
   stopped and its sprite's mirror and mode bits are cleared. Then this body's state and unk74 reset. */
void hero_a_end_anim_clear(struct Body *body)
{
    struct Hero *hero;
    struct Body *heroBody;

    hero = gWorld->heroA;
    heroBody = &hero->body;
    if (heroBody->sprite->flags & 8)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action(heroBody, 0, -1, 0);
            ((struct SpriteMirrorByte *)&heroBody->sprite->unk11)->mirror = 0;
            ((struct SpriteModeByte *)&heroBody->sprite->flags)->mode = 0;
        }
        body->state = 0;
        body->unk74 = 0;
    }
}

/* State set by enter_body_speed_z_step: the body is pushed down by speedZ (starts at -0x1B3, eased by
 * 0x26 a frame), and a partner resting at its target height is pushed down with it. Once speedZ is no
 * longer negative the body, while it is on the field, moves back (speed 0x100) to the target point its
 * data holds, then step_motion_then_end. */
void body_speed_z_step(struct Body *body)
{
    struct BodyData *data;
    struct Body *partner;
    s32 x;
    s32 y;
    s32 z;
    s32 term;

    partner = body->partner;
    body->speedZ += 0x26;
    if ((s16)body->speedZ < 0)
    {
        body->z += (s16)body->speedZ;
        if (partner->targetZ == partner->z)
        {
            partner->z = partner->targetZ + (s16)body->speedZ;
        }
        return;
    }
    /* mode bits 1-2 are 2 or 4 while the body is on the field */
    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        /* the data's target, from 8.8 fixed point to pixels */
        data = body->data;
        term = data->targetX;
        if (term < 0)
            term += 0xff;
        x = term >> 8;
        term = data->targetY;
        if (term < 0)
            term += 0xff;
        y = term >> 8;
        term = data->targetZ;
        if (term < 0)
            term += 0xff;
        z = term >> 8;
        place_targets(body, x, y, z, -1);
        set_motion_start(body, 0x100);
    }
    body->state = (u32)step_motion_then_end;
}

/* Steps the body's motion. Once the motion is done (BODY_FLAG_MOTION_DONE in flags), the body
 * leaves its state (state 0) and clears unk74. */
void step_motion_then_end(struct Body *body)
{
    step_motion(body);
    if (body->flags & BODY_FLAG_MOTION_DONE)
    {
        body->state = 0;
        body->unk74 = 0;
    }
}

/* Starts the fall: gives the body its starting speedZ and hands it to body_speed_z_step. */
void enter_body_speed_z_step(struct Body *body)
{
    body->speedZ = BODY_SPEED_Z_START;
    body->state = (u32)body_speed_z_step;
}

extern u8 *gParty;
void schedule_pose_task(struct Body *body);
void hero_b_place_with_effect(struct Body *body);
/* Starts a pose for the hero pair: takes the pose value from the party record the body's pose
 * selects (u16 at 0x2A), gives both heroes the body's partner, anim and speed 0x100 with a zero
 * slot50 and count, sets hero_b_place_with_effect as the state, and schedules the pose task. */
u32 hero_pair_setup_pose(struct Body *body)
{
    u8 **party = &gParty;
    struct BodyData *data = body->data;
    struct Body *partner;
    struct Body *body_a;
    struct Body *body_b;
    u32 anim;
    u8 *record;

    record = *party - (data->pose * 0x3C + 0x3C);
    data->poseVal = *(u16 *)(record + 0x2A);
    body_a = &gWorld->heroA->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    body_b->partner = partner;
    body_a->partner = partner;
    anim = body->anim;
    body_b->anim = anim;
    body_a->anim = anim;
    partner->slot50 = 0;
    body_b->slot50 = 0;
    body_a->slot50 = 0;
    partner->speed = 0x100;
    body_b->speed = 0x100;
    body_a->speed = 0x100;
    body->state = (u32)hero_b_place_with_effect;
    body_b->count = 0;
    body_a->count = 0;
    schedule_pose_task(partner);
    return 1;
}
// Pair-pose state: sets the pose's speed and sprite frame (data flag 0x400: fast, 0x800: slow),
// spawns effect 1 at hero B, and when hero B is in mode 2 or 4 sends it to 0x23 px right of its
// data target (speed 0x200) and starts its run animation, facing along spanA/spanB. Next state:
// hero_b_begin_step_rate2.
void hero_b_place_with_effect(struct Body *body)
{
    struct Hero *hero;
    struct Body *heroBody;
    struct BodyData *data;
    s32 t;
    s32 x;
    s32 y;
    s32 z;
    s16 *span;

    hero = gWorld->heroB;
    heroBody = &hero->body;
    if (body->data->flags & 0x400)
    {
        body->speed = 0x199;
        body->sprite->frame = 0x19;
    }
    if (body->data->flags & 0x800)
    {
        body->speed = 0x66;
        body->sprite->frame = 6;
    }
    x = heroBody->x;
    if (x < 0)
        x += 0xff;
    x >>= 8;
    y = heroBody->y;
    if (y < 0)
        y += 0xff;
    y >>= 8;
    z = heroBody->z;
    if (z < 0)
        z += 0xff;
    z >>= 8;
    effect_spawn_at(1, x, y, z, heroBody);
    if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
    {
        data = heroBody->data;
        t = data->targetX;
        if (t < 0)
            t += 0xff;
        x = (t >> 8) + 0x23;
        t = data->targetY;
        if (t < 0)
            t += 0xff;
        y = t >> 8;
        t = data->targetZ;
        if (t < 0)
            t += 0xff;
        z = t >> 8;
        place_targets(heroBody, x, y, z, -1);
        set_motion_start(heroBody, 0x200);
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        if (heroBody->data->pose == -1)
        {
            sprite_set_action(heroBody, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action(heroBody, 0, 0x204F, 0);
        }
        ((struct SpriteMirrorByte *)&heroBody->sprite->unk11)->mirror = (span = &heroBody->spanA)[0] >= span[1];
        ((struct SpriteModeByte *)&heroBody->sprite->flags)->mode = 0;
    }
    body->state = (u32)hero_b_begin_step_rate2;
}
/* Steps hero B's motion. When its flag 0x20 is set, a hero in mode 2 or 4 gets a half-speed rate
 * (0x4000 / 2), its progress is reset and its active bit cleared; then the body moves on to hero_b_advance_anim4. */
void hero_b_begin_step_rate2(struct Body *body)
{
    struct Hero *hero;

    hero = gWorld->heroB;
    step_motion(&hero->body);
    if (hero->body.flags & 0x20)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 2);
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (u32)hero_b_advance_anim4;
    }
}

/* Hero B's walk-in animation: once its motion ends, set the walk-in pose (pose -1 uses the plain action) and hand over to hero_b_move_to_partner_target. */
void hero_b_advance_anim4(struct Body *body)
{
    struct Hero *hero;
    struct Body *body_b;

    hero = gWorld->heroB;
    body_b = &hero->body;
    state_stack_advance_progress(body_b);
    if (hero->body.flags & 0x20)
    {
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->pose == -1)
            {
                sprite_set_action(body_b, 4, 0x2000, 0);
            }
            else
            {
                sprite_set_action(body_b, 4, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = (u32)hero_b_move_to_partner_target;
    }
}

void find_frame_entry(struct Body *body, u32 index);
void hero_b_move_to_partner_step(struct Body *body);
/*
 * Once hero B's animation has finished: plays sound 0x2B and sends hero B on an
 * arc onto its target (higher the higher the target stands), in its jump pose,
 * then hands over to hero_b_move_to_partner_step.
 */
void hero_b_move_to_partner_target(struct Body *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct Body *body_b = &hero_b->body;
    struct Body *target = body->partner;
    s32 term;
    s32 x;
    s32 y;
    s32 z;
    s32 height;

    /* sprite flags bit 3: the animation has finished */
    if ((body_b->sprite->flags & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = target->targetX / 0x100 + target->ofsX;
            y = target->targetY / 0x100 + target->ofsY;
            z = target->targetZ / 0x100 + target->ofsZ;
            place_targets(body_b, x, y, z, -1);
            /* the target's own body uses its offset, a part its current frame */
            if (target == (struct Body *)((u8 *)target->data + 8))
            {
                height = target->ofsZ;
            }
            else
            {
                find_frame_entry(target, 0);
                height = target->unk47;
            }
            /* + targetZ / 0x100 */
            term = target->targetZ;
            if (term < 0)
                term += 0xFF;
            height += term >> 8;
            /* the jump's peak: the target's height plus 0x6E4 / (height^2 / 0x40 + 0x2A) */
            term = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x6E4, (height * height) / 64 + 0x2A);
            height += term;
            body_b->arc = height;
            set_motion_offsets(body_b, 0x680);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->pose == -1)
                sprite_set_action(body_b, 5, 0x2000, 0);
            else
                sprite_set_action(body_b, 5, 0x204D, 0);
            ((struct SpriteModeByte *)&body_b->sprite->flags)->mode = 1;
        }
        body_b->timer = body_b->timer & 0xFFF;
        body->state = (u32)hero_b_move_to_partner_step;
    }
}
void hero_b_arm_full_step(struct Body *body);
/*
 * Step of hero B walking to its partner: B's body moves along the step window (lo..hi around the
 * 0x4000 midpoint); the walk and the key press set the body's timer, the flags and the sprite
 * action, and when B reaches the midpoint the partner is told to come in. When B's flag 0x20 is set,
 * the contact action runs and the body moves to its next state.
 */
void hero_b_move_to_partner_step(struct Body *body)
{
    struct Hero *hero;
    struct Body *heroBody;
    struct Body *partner;
    s32 lo;
    s32 mid;
    s32 hi;
    s32 rate;
    s32 result;

    hero = gWorld->heroB;
    heroBody = &hero->body;
    partner = body->partner;
    lo = 0x4000;
    mid = 0x4000;
    step_motion(heroBody);
    rate = (s16)hero->body.rate;
    lo -= rate * 8;
    hi = rate * 4 + mid;
    if (hero->body.progress < hi)
        ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.timer >> 12) != 0)
        goto after;
    if (step_in_window(&hero->body, lo, hi) && (((struct SysKeys3E *)gSys)->keys & 2))
        heroBody->timer = (heroBody->timer & 0xFFF) | 0x2000;
    if ((heroBody->timer >> 12) != 0)
        goto after;
    if (step_reached(heroBody, hi))
    {
        world_mode_set_bit5();
        heroBody->timer = (heroBody->timer & 0xFFF) | 0x1000;
        goto after;
    }
    if (heroBody->progress > hi)
        goto after;
    if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
        goto after;
    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after;
    heroBody->timer = (heroBody->timer & 0xFFF) | 0x1000;
after:
    {
        s32 tmode = heroBody->timer >> 12;

        if (tmode != 0 && step_in_window(heroBody, mid, hi) && tmode > 1)
        {
            void (*fn)(struct Body *);

            heroBody->timer &= 0xFFF;
            fn = hero_b_link_when_ready;
            body->state = (u32)fn;
            fn(body);
            return;
        }
    }
    {
        s32 dx = heroBody->motionX;
        s32 dy = heroBody->motionY;
        s32 peak = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 14, dx);

        if (step_reached_at(heroBody, peak) && ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4))
        {
            if (heroBody->data->pose == -1)
                sprite_set_action(heroBody, 6, 0x2000, 0);
            else
                sprite_set_action(heroBody, 6, 0x204D, 0);
            ((struct SpriteModeByte *)&heroBody->sprite->flags)->mode = 1;
        }
    }
    if (step_reached(heroBody, lo))
        set_cur_flags_both(0x40000000);
    if (step_reached(heroBody, 0x4000))
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action(heroBody, 7, 0x204D, 0);
            ((struct SpriteModeByte *)&heroBody->sprite->flags)->mode = 1;
        }
        if (partner->targetZ > 0x800)
        {
            partner->partner = body;
            if ((partner->mode & 6) == 2 || (partner->mode & 6) == 4)
                partner->state = (u32)enter_body_fall_with_speed;
        }
    }
    if ((heroBody->flags & 0x20) == 0)
        return;
    set_slot_value(0x2A, -1);
    ((struct CcBits *)&heroBody->cc)->lo7 = 0;
    heroBody->scale = 0x100;
    result = resolve_contact_action(heroBody, partner, 0, 0, 0x040A1001);
    heroBody->count++;
    if (result == 1)
        obj_slot_update(heroBody);
    else
        body->state = (u32)hero_b_arm_full_step;
}

/* Once hero B's sprite flag 8 is set: if its mode is 2 or 4, resets the step rate to 0x4000 and progress to 0 and clears the active bit; then moves the body on to hero_b_advance_and_place. Mirror of hero_a_arm_full_step. */
void hero_b_arm_full_step(struct Body *body)
{
    struct Hero *hero;

    hero = gWorld->heroB;
    if (hero->body.sprite->flags & 8)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.rate = 0x4000;
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (u32)hero_b_advance_and_place;
    }
}

/* State step for hero B: advances its progress, and once that step is done (flags bit 5)
 * sends it, while it is on the field, on an arc (peak its target height + 0x10, motion 0x600)
 * to 0x38 pixels left of its target at ground level (z 0); then hero_b_step_end_fx. */
void hero_b_advance_and_place(struct Body *body)
{
    struct Hero *hero;
    struct Body *heroBody;
    s32 term;
    s32 x;
    s32 y;

    hero = gWorld->heroB;
    heroBody = &hero->body;
    state_stack_advance_progress(heroBody);
    if (hero->body.flags & 0x20)
    {
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            /* targetX / 0x100, rounded towards 0 */
            term = heroBody->targetX;
            if (term < 0)
                term += 0xff;
            x = (term >> 8) + hero->body.ofsX - 0x38;
            y = heroBody->targetY;
            if (y < 0)
                y += 0xff;
            y >>= 8;
            y += hero->body.ofsY;
            place_targets(heroBody, x, y, 0, -1);
            term = heroBody->targetZ;
            if (term < 0)
                term += 0xff;
            hero->body.arc = (term >> 8) + 0x10;
            set_motion_offsets(heroBody, 0x600);
        }
        heroBody->timer &= 0xFFF;
        body->state = (u32)hero_b_step_end_fx;
    }
}

// State step for hero B: moves along its motion. Once the progress passes the point
// motionY / motionX (0x4000 = whole step) it switches to action 6, and when the motion ends
// (flags bit 5) it clears slot 0x2E, switches to action 0, spawns effect 0x33 at its position
// and the next state places both heroes.
void hero_b_step_end_fx(struct Body *body)
{
    struct Hero *hero;
    struct Body *heroBody;
    s32 reached;
    register s32 turnPoint asm("r2");
    s32 progress;
    s32 motionX;
    s32 motionY;

    hero = gWorld->heroB;
    heroBody = &hero->body;
    step_motion(heroBody);
    motionX = hero->body.motionX;
    motionY = hero->body.motionY;
    turnPoint = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(motionY << 14, motionX);
    if (hero->body.stepLen <= turnPoint)
    {
        progress = hero->body.progress;
        reached = 1;
        if (progress >= turnPoint)
            goto done;
    }
    reached = 0;
done:
    if (reached)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            if (heroBody->data->pose == -1)
            {
                sprite_set_action(heroBody, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action(heroBody, 6, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&heroBody->sprite->flags)->mode = 1;
        }
    }
    if (heroBody->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action(heroBody, 0, 0x2005, 0);
            ((struct SpriteModeByte *)&heroBody->sprite->flags)->mode = 1;
        }
        effect_spawn_at(0x33, heroBody->x / 0x100, heroBody->y / 0x100, heroBody->z / 0x100, heroBody);
        body->state = (u32)hero_pair_place_both_finish_t399;
    }
}
// Once hero B's sprite has flag 8 set, both heroes (each only in body mode 2 or 4) are put at
// their data's target (8.8 fixed point), start moving at speed 0x399, take the standing action
// (0x2002 unposed, 0x204F posed) facing along their span, and hand over to finish_rebuild_checked.
void hero_pair_place_both_finish_t399(void)
{
    struct Hero *heroA;
    struct Hero *heroB;
    struct Body *bodyA;
    struct Body *bodyB;
    struct BodyData *data;
    s32 t;
    s32 px;
    s32 py;
    s32 pz;
    s16 *span;

    heroA = gWorld->heroA;
    bodyA = &heroA->body;
    heroB = gWorld->heroB;
    bodyB = &heroB->body;
    if (bodyB->sprite->flags & 8)
    {
        // Hero A: place at the target and start moving.
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            data = bodyA->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            px = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            py = t >> 8;
            t = data->targetZ;
            if (t < 0)
                t += 0xff;
            pz = t >> 8;
            place_targets(bodyA, px, py, pz, -1);
            set_motion_start(bodyA, 0x399);
        }
        // Standing action, mirrored when spanA >= spanB.
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->data->pose == -1)
            {
                sprite_set_action(bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action(bodyA, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&bodyA->sprite->unk11)->mirror = (span = &bodyA->spanA)[0] >= span[1];
            ((struct SpriteModeByte *)&bodyA->sprite->flags)->mode = 0;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }

        // Hero B: the same.
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            data = bodyB->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            px = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            py = t >> 8;
            t = data->targetZ;
            if (t < 0)
                t += 0xff;
            pz = t >> 8;
            place_targets(bodyB, px, py, pz, -1);
            set_motion_start(bodyB, 0x399);
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->data->pose == -1)
            {
                sprite_set_action(bodyB, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action(bodyB, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&bodyB->sprite->unk11)->mirror = (span = &bodyB->spanA)[0] >= span[1];
            ((struct SpriteModeByte *)&bodyB->sprite->flags)->mode = 0;
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            bodyB->state = 0;
            enter_finish_rebuild(bodyB);
        }
    }
}

/* Hero B's hit on the target (body->partner): a target that is idle and more than 8 px up is
   linked back to this body and, if it is active (mode 2 or 4), knocked down (enter_body_fall_with_speed).
   Plays sound 0x63, resets hero B's cc bits and scale and resolves the contact (code 0x040A1101),
   counting it in hero B's count. Result 1 updates hero B's slot; anything else goes on to
   hero_b_begin_step_rate6. hero_a_link_when_ready is hero A's version. */
void hero_b_link_when_ready(struct Body *body)
{
    struct Body *hero;
    struct Body *target;
    s32 result;

    hero = &gWorld->heroB->body;
    target = body->partner;
    if (target->state == 0 && target->targetZ > 0x800)
    {
        target->partner = body;
        if ((target->mode & 6) == 2 || (target->mode & 6) == 4)
        {
            target->state = (u32)enter_body_fall_with_speed;
        }
    }
    set_slot_value(0x63, -1);
    ((struct CcBits *)&hero->cc)->lo7 = 0;
    hero->scale = 0x100;
    result = resolve_contact_action(hero, target, 0, 0, 0x040A1101);
    hero->count++;
    if (result == 1)
    {
        obj_slot_update(hero);
    }
    else
    {
        body->state = (u32)hero_b_begin_step_rate6;
    }
}

/* Hero B's sprite has flag 8 set: if he is in mode 2 or 4, his step starts at rate 0x4000 / 6 from progress 0,
   and his active bit is cleared. Either way the state moves on to hero_b_place_at_data_target. */
void hero_b_begin_step_rate6(struct Body *body)
{
    struct Hero *hero;

    hero = gWorld->heroB;
    if (hero->body.sprite->flags & 8)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 6);
            hero->body.progress = 0;
            ((struct BodyFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (u32)hero_b_place_at_data_target;
    }
}

/* Once hero B's current step ends (flags bit 5): if he is on the field (mode 1 or 2) he jumps back
   to his home point (data's target, 24.8 fixed point), arcing 26 px above it, at speed 0x880.
   The timer's top 4 bits are cleared and the state goes on with hero_pair_meet. */
void hero_b_place_at_data_target(struct Body *body)
{
    struct Hero *hero;
    struct Body *heroBody;
    struct BodyData *data;
    s32 fixed;
    s32 homeX;
    s32 homeY;
    s32 homeZ;

    hero = gWorld->heroB;
    heroBody = &hero->body;
    state_stack_advance_progress(heroBody);
    if (hero->body.flags & 0x20)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            data = heroBody->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xff;
            homeX = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xff;
            homeY = fixed >> 8;
            fixed = data->targetZ;
            if (fixed < 0)
                fixed += 0xff;
            homeZ = fixed >> 8;
            place_targets(heroBody, homeX, homeY, homeZ, -1);
            fixed = heroBody->targetZ;
            if (fixed < 0)
                fixed += 0xff;
            heroBody->arc = (fixed >> 8) + 26;
            set_motion_offsets(heroBody, 0x880);
        }
        heroBody->timer &= 0xFFF;
        body->state = (u32)hero_pair_meet;
    }
}

/* Steps hero B along its motion. When B reaches the meeting point, both heroes switch to their
   meeting actions and hero A is placed on B's target tile (its finish state is set). Once B's flag
   0x20 is set, an effect plays at B's tile and the body moves to hero_b_release. */
void hero_pair_meet(struct Body *body)
{
    struct Hero *hero;
    struct Body *bodyB;
    struct Body *bodyA;
    struct BodyData *data;
    register s32 ratio asm("r2");
    s32 motX;
    s32 motY;
    s32 arrived;
    s32 progress;
    s32 coord;
    s32 tileX;
    s32 tileY;
    s32 tileZ;
    s16 *span;

    bodyA = &gWorld->heroA->body;
    hero = gWorld->heroB;
    bodyB = &hero->body;
    step_motion(bodyB);
    motX = hero->body.motionX;
    motY = hero->body.motionY;
    ratio = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(motY << 14, motX);
    if (hero->body.stepLen <= ratio)
    {
        progress = hero->body.progress;
        arrived = 1;
        if (progress >= ratio)
            goto check;
    }
    arrived = 0;
check:
    if (arrived)
    {
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->data->pose == -1)
            {
                sprite_set_action(bodyB, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action(bodyB, 6, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&bodyB->sprite->flags)->mode = 1;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            data = bodyA->data;
            coord = data->targetX;
            if (coord < 0)
                coord += 0xff;
            tileX = coord >> 8;
            coord = data->targetY;
            if (coord < 0)
                coord += 0xff;
            tileY = coord >> 8;
            coord = data->targetZ;
            if (coord < 0)
                coord += 0xff;
            tileZ = coord >> 8;
            place_targets(bodyA, tileX, tileY, tileZ, -1);
            set_motion_start(bodyA, 0x400);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->data->pose == -1)
            {
                sprite_set_action(bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action(bodyA, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&bodyA->sprite->unk11)->mirror = (span = &bodyA->spanA)[0] >= span[1];
            ((struct SpriteModeByte *)&bodyA->sprite->flags)->mode = 0;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }
    }
    if (bodyB->flags & 0x20)
    {
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->data->pose == -1)
            {
                sprite_set_action(bodyB, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action(bodyB, 8, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&bodyB->sprite->flags)->mode = 1;
        }
        tileX = bodyB->x;
        if (tileX < 0)
            tileX += 0xff;
        tileX >>= 8;
        tileY = bodyB->y;
        if (tileY < 0)
            tileY += 0xff;
        tileY >>= 8;
        tileZ = bodyB->z;
        if (tileZ < 0)
            tileZ += 0xff;
        tileZ >>= 8;
        effect_spawn_at(0x1E, tileX, tileY, tileZ, bodyB);
        body->state = (u32)hero_b_release;
    }
}

/* Releases the link on hero B: if its sprite has bit 3 set, and its mode is 2 or 4 (held or stopped), resets
 * the hero's animation to action 0 and clears its mirror and sprite mode. Then clears this body's state and unk74. */
void hero_b_release(struct Body *body)
{
    struct Hero *hero;
    struct Body *heroBody;

    hero = gWorld->heroB;
    heroBody = &hero->body;
    if (heroBody->sprite->flags & 8)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action(heroBody, 0, -1, 0);
            ((struct SpriteMirrorByte *)&heroBody->sprite->unk11)->mirror = 0;
            ((struct SpriteModeByte *)&heroBody->sprite->flags)->mode = 0;
        }
        body->state = 0;
        body->unk74 = 0;
    }
}

/* State set by enter_body_fall_with_speed (twin of body_speed_z_step): the body is pushed down by
 * speedZ (starts at -0x1B3, eased by 0x26 a frame), and a partner resting at its target height is
 * pushed down with it. Once speedZ is no longer negative the body, while it is on the field, moves
 * back (speed 0x100) to the target point its data holds, then body_step_then_end. */
void body_fall_with_speed(struct Body *body)
{
    struct BodyData *data;
    struct Body *partner;
    s32 x;
    s32 y;
    s32 z;
    s32 term;

    partner = body->partner;
    body->speedZ += 0x26;
    if ((s16)body->speedZ < 0)
    {
        body->z += (s16)body->speedZ;
        if (partner->targetZ == partner->z)
        {
            partner->z = partner->targetZ + (s16)body->speedZ;
        }
        return;
    }
    /* mode bits 1-2 are 2 or 4 while the body is on the field */
    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        /* the data's target, from 8.8 fixed point to pixels */
        data = body->data;
        term = data->targetX;
        if (term < 0)
            term += 0xff;
        x = term >> 8;
        term = data->targetY;
        if (term < 0)
            term += 0xff;
        y = term >> 8;
        term = data->targetZ;
        if (term < 0)
            term += 0xff;
        z = term >> 8;
        place_targets(body, x, y, z, -1);
        set_motion_start(body, 0x100);
    }
    body->state = (u32)body_step_then_end;
}

/* Steps the body's motion each frame. Once its motion has reached the target (flag 0x20), clears the body's state and unk74 so it stops. */
void body_step_then_end(struct Body *body)
{
    step_motion(body);
    if (body->flags & 0x20)
    {
        body->state = 0;
        body->unk74 = 0;
    }
}

/* Starts the body falling: speedZ is set to -0x1B3 (0xFE4D as u16), then body_fall_with_speed eases it up each frame. */
void enter_body_fall_with_speed(struct Body *body)
{
    body->speedZ = 0xFE4D;
    body->state = (u32)body_fall_with_speed;
}

void hero_a_go_to_partner(struct Body *body);
/* Starts a hero pair: the body's pose value is taken from its party entry, both hero bodies (A and B)
 * get the same partner and animation, their slot50 and speed are reset, and the state moves on to
 * hero_a_go_to_partner. Schedules the partner's pose task. */
u32 hero_pair_start(struct Body *body)
{
    u8 **party = &gParty;
    struct BodyData *data = body->data;
    struct Body *partner;
    struct Body *hero_a_body;
    struct Body *hero_b_body;
    u32 anim;
    u8 *entry;

    entry = *party - (data->pose * 0x3C + 0x3C);
    data->poseVal = *(u16 *)(entry + 0x2A);
    hero_a_body = &gWorld->heroA->body;
    hero_b_body = &gWorld->heroB->body;
    partner = body->partner;
    hero_b_body->partner = partner;
    hero_a_body->partner = partner;
    anim = body->anim;
    hero_b_body->anim = anim;
    hero_a_body->anim = anim;
    partner->slot50 = 0;
    hero_b_body->slot50 = 0;
    hero_a_body->slot50 = 0;
    partner->speed = 0x100;
    hero_b_body->speed = 0x100;
    hero_a_body->speed = 0x100;
    body->state = (u32)hero_a_go_to_partner;
    hero_b_body->count = 0;
    hero_a_body->count = 0;
    schedule_pose_task(partner);
    return 1;
}
// Pair-pose state: sets the pose's speed and sprite frame (data flag 0x400: slow, 0x800: fast),
// plays sound 0x3F, and when hero A is in mode 2 or 4 sends it to 0x20 px left of the partner's
// target (plus the partner's x/y offsets, speed 0x300) and starts its run animation, facing along
// spanA/spanB. Next state: hero_a_begin_step.
void hero_a_go_to_partner(struct Body *body)
{
    struct Hero *hero;
    struct Body *heroBody;
    struct Body *partner;
    s32 t;
    s32 x;
    s32 y;
    s16 *span;

    hero = gWorld->heroA;
    heroBody = &hero->body;
    partner = body->partner;
    if (body->data->flags & 0x400)
    {
        body->speed = 0xCC;
        body->sprite->frame = 0xC;
    }
    if (body->data->flags & 0x800)
    {
        body->speed = 0x199;
        body->sprite->frame = 0x19;
    }
    set_slot_value(0x3F, -1);
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        /* 24.8 target to whole pixels */
        t = partner->targetX;
        if (t < 0)
            t += 0xff;
        x = (t >> 8) + partner->ofsX - 0x20;
        y = partner->targetY;
        if (y < 0)
            y += 0xff;
        y >>= 8;
        y += partner->ofsY;
        place_targets(heroBody, x, y, 0, -1);
        set_motion_start(heroBody, 0x300);
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        if (heroBody->data->pose == -1)
        {
            sprite_set_action(heroBody, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action(heroBody, 0, 0x204F, 0);
        }
        /* mirrored when spanA >= spanB */
        ((struct SpriteMirrorByte *)&heroBody->sprite->unk11)->mirror = (span = &heroBody->spanA)[0] >= span[1];
        ((struct SpriteModeByte *)&heroBody->sprite->flags)->mode = 0;
    }
    body->state = (u32)hero_a_begin_step;
}
