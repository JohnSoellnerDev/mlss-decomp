#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x0E];
    u16 unkE;
    u8 filler10[0x11 - 0x10];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 layer;
};

struct HeroMirrorBits
{
    u8 unk0 : 6;
    u8 flip : 1;
    u8 unk7 : 1;
};

struct HeroFlagBits
{
    u8 unk0 : 5;
    u8 active : 1;
    u8 unk6 : 2;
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
    u8 high : 1;
};

struct HeroSpan
{
    s16 a;
    s16 b;
};

struct HeroData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 poseIndex;
    u8 filler0EE[0xF6 - 0xEE];
    s16 unkF6;
    u8 filler0F8[0x111 - 0xF8];
    u8 unk111;
    u8 filler112[0x114 - 0x112];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags11E;
};

struct HeroBody
{
    struct HeroBody *next;
    u8 filler04[0x08 - 0x04];
    struct HeroSprite *sprite;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler1C[0x24 - 0x1C];
    u16 count;
    u8 filler26[0x28 - 0x26];
    struct HeroData *data;
    struct HeroBody *partner;
    struct HeroBody *child;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x47 - 0x44];
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    s16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 height;
    u8 filler94[0xAC - 0x94];
    s16 step;
    u16 timer;
    u8 filler0B0[0xC3 - 0xB0];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 filler0C6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
};

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

struct KeyState
{
    u8 filler0[0x3E];
    u16 pressed;
};

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 filler0B[0x0C - 0x0B];
    u8 view;
    u8 filler0D[0x0E - 0x0D];
    u8 unk0E;
    u8 filler0F[0x70 - 0x0F];
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroBody *layers;
    u8 filler7C[0x24C - 0x7C];
    void *focus24C;
};

struct WorldModeHigh
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

struct WorldModeLow
{
    u8 lo2 : 2;
    u8 g23 : 2;
    u8 hi4 : 4;
} __attribute__((packed));

extern struct World *gWorld;
extern u8 *gParty;
extern struct KeyState gSys;

static inline void *focus_obj(void)
{
    return gWorld->focus24C;
}

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit 3: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

void step_motion(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void obj_release(void *obj);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void enter_finish_rebuild(struct HeroBody *body);
void set_motion_start(struct HeroBody *body, u32 speed);
void schedule_pose_task(struct HeroBody *obj);
void state_stack_advance_progress(struct HeroBody *body);
void resolve_contact_action(struct HeroBody *a, struct HeroBody *b, u32 c, u32 d, u32 e);
s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
struct HeroBody *obj_spawn_linked(struct HeroBody *parent, u32 kind, u32 value);

void hero_a_step16_when_b_idle(struct HeroBody *body);
void hero_pair_place_both_finish_sprite(struct HeroBody *body);
void hero_pair_place_both_finish_sprite_alt(struct HeroBody *body);
void hero_pair_place_both_tracked(struct HeroBody *body);
void hero_b_spawn_child_chain(struct HeroBody *body);
void hero_b_place_at_a_height(struct HeroBody *body);
void hero_b_link_partner_step16(struct HeroBody *body);
void hero_b_step_keys_d4a18(struct HeroBody *body);
void hero_a_mode_place_finish(struct HeroBody *body);
void hero_b_window_d5114(struct HeroBody *body);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void hero_b_step_window_d3c38(struct HeroBody *body);
void hero_b_end_a(struct HeroBody *body);
u32 find_frame_entry(struct HeroBody *obj, u32 index);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void hero_pair_place_both_finish_adv(struct HeroBody *body);
void hero_b_child_align_finish(struct HeroBody *body);
void hero_pair_anim_place_b_at_partner(struct HeroBody *body);

/* Once hero B's animation has finished, frees hero A's child object, clears slot 0x38, and
 * (when hero B is drawn) starts its stand action 0x2009 in sprite mode 1, then waits in
 * hero_pair_place_both_finish_sprite_alt. */
void hero_b_finish_child_anim9(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        obj_release(body_a->child);
        set_slot_value(0x38, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            sprite_set_action(body_b, 0, 0x2009, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_pair_place_both_finish_sprite_alt;
    }
}

/* Waits for hero B's animation to finish: then releases hero A's child, clears slot 0x38, sets B's
 * sprite to action 0x2009 if B is drawn, and moves this body on to hero_pair_place_both_finish_sprite. */
void hero_b_finish_child_anim9_alt(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        obj_release(body_a->child);
        set_slot_value(0x38, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            sprite_set_action(body_b, 0, 0x2009, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_pair_place_both_finish_sprite;
    }
}

/* Hero A's step once its flag 0x20 is set: when it is in a hold or release mode (mode & 6 is 2 or 4), resets
 * its sprite to action 0 with no image override, clears the mirror flip and the sprite mode, then hands
 * this body over to hero_a_step16_when_b_idle. */
void hero_a_anim_reset_mirror(struct HeroBody *body)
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
        body->state = hero_a_step16_when_b_idle;
    }
}

/* Starts a hero pair like hero_pair_start: the pose value comes from the party entry of the body's pose
 * index, both hero bodies (A and B) share the partner and animation and get their counters and frame
 * scale reset, then the state moves to hero_pair_place_both_tracked. Schedules the partner's pose task. */
u32 hero_pair_start_with_pose(struct HeroBody *body)
{
    struct HeroData *data;
    u8 *record;
    struct HeroBody *hero_a_body;
    struct HeroBody *hero_b_body;
    struct HeroBody *partner;
    void *anim;

    record = gParty - ((((body->data->poseIndex << 4) - body->data->poseIndex) << 2) + 0x3C);
    data = body->data;
    data->poseValue = *(u16 *)(record + 0x2A);
    hero_a_body = &gWorld->heroA->body;
    hero_b_body = &gWorld->heroB->body;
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
    body->state = hero_pair_place_both_tracked;
    hero_b_body->count = 0;
    hero_a_body->count = 0;
    schedule_pose_task(partner);
    return 1;
}

struct PoseByte47
{
    u8 low6 : 6;
    u8 hi2 : 2;
} __attribute__((packed));

struct PoseByte49
{
    u32 low2 : 2;
    u32 high6 : 6;
} __attribute__((packed));

/*
 * Cutscene step: copies bit 0 of party flags 0x47 and 0x49 into world mode
 * bits 6-7, then sends hero A to (+0x40, +0x6E) and hero B to (+0x1E, +0x6E)
 * from the focus object's last position (speed 0x200), each with its walk
 * action (0x2002 with no pose, else 0x204F) and facing along its span.
 * Hero A's state ends and it rebuilds; the body goes on to hero_b_end_a.
 * Each hero is only touched while its mode is 2 or 4.
 */
void hero_pair_place_both_tracked(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;
    struct HeroSprite *sprite;
    struct HeroSpan *span;

    world->unk0E = 7;
    /* world mode bits 6-7 from the low bits of the party flags at 0x47 and 0x49 */
    ((struct WorldModeHigh *)&gWorld->modeByte)->hi2 =
        (((struct PoseByte47 *)&gParty[0x47])->low6 & 1)
        + (((struct PoseByte49 *)&gParty[0x49])->high6 & 1) * 2;
    set_slot_value(0x53, -1);

    /* hero A */
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        place_targets(body_a, (s16)obj_last_x(focus_obj()) + 0x40,
                      (s16)obj_last_y(focus_obj()) + 0x6E, 0, -1);
        set_motion_start(body_a, 0x200);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->data->poseIndex == -1)
            sprite_set_action(body_a, 0, 0x2002, 0);
        else
            sprite_set_action(body_a, 0, 0x204F, 0);
        sprite = body_a->sprite;
        {
            s32 flip = 0;

            span = &body_a->span;
            if (span->a >= span->b)
                flip = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
        }
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        body_a->state = 0;
        enter_finish_rebuild(body_a);
    }

    /* hero B */
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        place_targets(body_b, (s16)obj_last_x(focus_obj()) + 0x1E,
                      (s16)obj_last_y(focus_obj()) + 0x6E, 0, -1);
        set_motion_start(body_b, 0x200);
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        if (body_b->data->poseIndex == -1)
            sprite_set_action(body_b, 0, 0x2002, 0);
        else
            sprite_set_action(body_b, 0, 0x204F, 0);
        sprite = body_b->sprite;
        {
            s32 flip = 0;

            span = &body_b->span;
            if (span->a >= span->b)
                flip = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
        }
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    body->state = hero_b_end_a;
}

/* Step 16 of hero B, once hero A is free: if B is in one of its two walking modes (mode & 6 of 2 or 4)
   it restarts B's move at rate 0x4000 / 0x10 from progress 0 and clears its active flag; this body then
   moves on to hero_b_spawn_child_chain. */
void hero_b_step16_when_a_free(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct Hero *hero_b = gWorld->heroB;

    if (hero_a->body.state == 0)
    {
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            hero_b->body.rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            hero_b->body.progress = 0;
            ((struct HeroFlagBits *)&hero_b->body.flags)->active = 0;
        }
        body->state = hero_b_spawn_child_chain;
    }
}

/*
 * Cutscene step: waits until hero B's motion is done (flags bit 5, set by
 * state_stack_advance_progress), then sets slot 0x87, gives hero B action
 * 0x2055 and spawns two linked objects next to it: object 0x208B at
 * (+18 px, +14 px Z) drawn 3 below hero B, and a child of that with action
 * 0x20B9 another 16 px up in Z, drawn 2 above hero B. Hero B then starts a
 * new 120-frame motion and the body goes on to hero_b_step_window_d3c38.
 * Hero B is only touched while its mode is 2 or 4.
 */
void hero_b_spawn_child_chain(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *spawned;

    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x87, -1);
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            sprite_set_action(body_b, 0, 0x2055, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }

        /* first object: beside hero B, drawn just behind it (positions are 8.8 fixed point) */
        spawned = obj_spawn_linked(body_b, 0x208B, 0);
        spawned->flags |= 4;
        spawned->sprite->unkE = body_b->sprite->unkE - 3;
        spawned->flags |= 1;
        spawned->posX += 0x1200;
        spawned->posZ += 0xE00;

        /* second object, linked to the first: drawn just in front of hero B */
        spawned = obj_spawn_linked(spawned, 0, 0);
        sprite_set_action(spawned, 0, 0x20B9, 0);
        spawned->posZ += 0x1000;
        ((struct HeroSpriteBits *)&spawned->sprite->flags)->mode = 0;
        spawned->flags |= 4;
        spawned->sprite->unkE = body_b->sprite->unkE + 2;
        {
            s32 flags = spawned->flags;
            spawned->flags = 1 | flags;
        }

        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x78);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body_b->timer = body_b->timer & 0xFFF;
        body->state = hero_b_step_window_d3c38;
    }
}

static inline void world_mode_set_bit5(void)
{
    struct WorldModeHigh *bits = (struct WorldModeHigh *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 2;
}

static inline u32 world_mode_bit2(void)
{
    return (((struct WorldModeLow *)&gWorld->modeByte)->g23 & ~2) != 0;
}

/* Previous step within x and progress at least x (x clamped to 0..0x7FFF). */
static inline u32 step_reached(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (a->step <= x)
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

/* Progress at least lo and previous step within hi (both clamped, lo at most hi). */
static inline u32 step_in_window(struct HeroBody *a, s32 lo, s32 hi)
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
        t = a->step;
        r = 1;
        if (t <= hi)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* Half frame value for the three body chains, layer 8 for every listed sprite. */
static inline void frames_half(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->layer = 8;
        p = p->next;
    }
}

/* Full frame value for the three body chains, layer 0x10 for every listed sprite. */
static inline void frames_full(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->layer = 0x10;
        p = p->next;
    }
}

/* Hero B steps through the window: frame and layer values when the progress passes the first mark,
   a body part and pose on the B key, the timer mode at the end of the step, then the child sprite,
   the release of the child chain and the walk back to hero A. */
void hero_b_step_window_d3c38(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 stepMark;
    s32 stepEnd;
    s32 rate;
    s32 leadStep;
    s32 windowLo;
    s32 timerMode;
    u32 modeBits;
    void (*fn)(struct HeroBody *);

    body_a = &gWorld->heroA->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    stepMark = 0x4000;
    stepEnd = 0x4000;
    state_stack_advance_progress(body_b);
    rate = body_b->rate;
    leadStep = stepMark - rate * 30;
    stepMark -= ((((rate << 1) + rate) << 2) + rate) << 1;
    windowLo = stepMark;

    if (body_b->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }

    if ((body_b->timer >> 12) != 0)
        goto finish;

    if (step_reached(body_b, leadStep))
    {
        if ((gWorld->view & 8) != 0)
            frames_half(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, stepMark, stepEnd))
    {
        set_body_part(body_b, 2, 0, -0x28, 0);
        if ((gSys.pressed & 2) != 0)
        {
            body_set_pose(3, body_b, 0, -0x3C);
            obj_free_parts(body_b);
            world_mode_set_bit5();
            if (!world_mode_bit2())
            {
                if ((gWorld->view & 8) != 0)
                    frames_full(body_a, body_b, partner);
                else
                    frames_full(body_a, body_b, partner);
                display_flush();
            }
            body_b->timer = (body_b->timer & 0xFFF) | 0x2000;
        }
    }

    if ((body_b->timer >> 12) != 0)
        goto finish;

    if (step_reached(body_b, stepEnd))
    {
        world_mode_set_bit5();
        body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
        if ((gWorld->view & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_b);
        goto finish;
    }

    if (body_b->progress > stepEnd)
        goto finish;

    if ((gSys.pressed & 3) == 0)
        goto finish;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto finish;

    body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
    if ((gWorld->view & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts(body_b);
    body_set_pose(6, body_b, 0, -0x3C);

finish:
    timerMode = body_b->timer >> 12;
    if (timerMode != 0 && step_in_window(body_b, windowLo, stepEnd) && timerMode > 1)
    {
        body_b->timer &= 0xFFF;
        fn = hero_b_child_align_finish;
        body->state = fn;
        fn(body);
        return;
    }

    if (step_reached(body_b, stepMark))
    {
        set_slot_value(0x156, -1);
        if ((body_b->child->mode & 6) == 2 || (body_b->child->mode & 6) == 4)
        {
            sprite_set_action(body_b->child, 1, 0x208B, 0);
            ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 1;
        }
    }

    if ((body_b->timer >> 12) == 1)
        ((struct HeroFlagBits *)&body_b->flags)->active = 1;

    if ((body_b->flags & 0x20) == 0)
        return;

    obj_release(body_b->child->child);
    obj_release(body_b->child);
    set_slot_value(0x9B, -1);
    modeBits = body_b->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        sprite_set_action(body_b, 3, 0x2055, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    modeBits = body_b->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        place_targets(body_b, body_a->targetX / 0x100 + body_a->ofsX - 0x14, body_a->targetY / 0x100 + body_a->ofsY, 0, -1);
        set_motion_start(body_b, 0x200);
    }
    body->state = hero_pair_anim_place_b_at_partner;
}
