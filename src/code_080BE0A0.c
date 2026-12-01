#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x11];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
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

struct HeroDataFlagBits
{
    u8 unk0 : 1;
    u8 bit1 : 1;
    u8 unk2 : 6;
};

struct HeroSlot
{
    u8 filler0[0x1C];
    u8 bits1C;
    u8 bits1D;
};

struct Hero;

struct HeroData
{
    struct Hero *first;
    u8 filler4[0xD8 - 0x04];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 poseIndex;
    u8 filler0EE[0xF0 - 0xEE];
    struct HeroSlot *slot;
    u8 filler0F4[0xF6 - 0xF4];
    s16 flagsF6;
    u8 filler0F8[0x111 - 0xF8];
    u8 flags111;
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
    u8 filler44[0x4C - 0x44];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 unk75;
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    s16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 unk92;
    u32 wideLo;
    u32 wideHi;
    u8 filler9C[0xA8 - 0x9C];
    u32 link;
    s16 step;
    u16 timer;
    s16 randX;
    s16 randY;
    u8 filler0B4[0xC3 - 0xB4];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 filler0C6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
};

struct Hero
{
    struct Hero *next;
    u8 filler4[0x08 - 0x04];
    struct HeroBody body;
    u8 filler0D8[0xF0 - 0xD8];
    struct HeroSlot *slot;
};

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 filler0B[0x0C - 0x0B];
    u8 flags;
    u8 filler0D[0x70 - 0x0D];
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroBody *layers;
    u8 filler7C[0x24C - 0x7C];
    void *trackedObj;
};

struct HeroWorldModeBits
{
    u8 lo2 : 2;
    u8 m2 : 2;
    u8 mode : 2;
    u8 hi2 : 2;
} __attribute__((packed));

struct HeroSysKeys
{
    u8 filler0[0x3E];
    u16 keys;
};

extern struct World *gWorld;
extern u8 gSys[];

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSlot.bits1C: this part is the main part of a multi-part object */
#define HERO_SLOT_MAIN_PART 0x80

/* HeroSprite.flags bit: the current animation has finished. */
#define SPRITE_FLAG_ANIM_DONE 0x08

static inline void *world_tracked_obj(void)
{
    return gWorld->trackedObj;
}

static inline void world_mode_or1(void)
{
    ((struct HeroWorldModeBits *)&gWorld->modeByte)->mode |= 1;
}

static inline void world_mode_or2(void)
{
    ((struct HeroWorldModeBits *)&gWorld->modeByte)->mode |= 2;
}

/* Step length within x and progress at least x (x clamped to 0..0x7FFF). */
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

/* Progress at least lo and step length within hi (both clamped, lo at most hi). */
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

/* Near frame values for the three body chains, sprite frame 4 for every listed layer. */
static inline void frames_near(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x40;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x40;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x40;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 4;
        p = p->next;
    }
}

/* Full frame values for the three body chains, sprite frame 0x10 for every listed layer. */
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
            p->sprite->frame = 0x10;
        p = p->next;
    }
}

void state_stack_advance_progress(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void step_motion(struct HeroBody *body);
void step_motion_scaled(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct HeroBody *body, u32 speed);
void set_motion_speed_aux(struct HeroBody *body, u32 speed, u32 aux);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void enter_finish_rebuild(struct HeroBody *body);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
void body_set_pose(u32 art, struct HeroBody *body, u32 x, u32 y);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 x, u32 y);

void hero_a_hand_over(struct HeroBody *body);
void hero_a_place_pose_finish_2(struct HeroBody *body);
void hero_a_active_slot_pose_anim_2(struct HeroBody *body);
void hero_a_place_pose_finish_3(struct HeroBody *body);
void hero_a_join_partner_next(struct HeroBody *body);
void hero_a_height_decay_next(struct HeroBody *body);
void hero_a_random_jitter_rate_next(struct HeroBody *body);
void hero_b_step_place_pose_finish(struct HeroBody *body);
void hero_wait_then_hand_over(struct HeroBody *body);
void hero_a_timer_step_080be698(struct HeroBody *body);
void hero_a_step_wait_f5c8(struct HeroBody *body);
void hero_b_follow_partner_offset(struct HeroBody *body);
void hero_b_ratio_release_a(struct HeroBody *body);
void step_end_and_partner_next(struct HeroBody *body);
void resolve_contact_action(struct HeroBody *member, struct HeroBody *partner, s32 a, s32 b, s32 code);
extern const u8 gUnk_0800E210[];

/* HeroBody.timer: bits 0-11 count the frames in the current state. */
struct HeroTimerBits
{
    u16 frame : 12;
    u16 rest : 4;
} __attribute__((packed, aligned(2)));

/* A jitter offset pair (x, y). */
struct JitterPair
{
    s8 x;
    s8 y;
} __attribute__((packed));

/* Plays hero A's pose animation step; once its progress is done (flags bit 0x20) it clears slot
 * 0x2E's value and, for the two pose modes (mode & 6 == 2 or 4), starts the pose action on its
 * sprite (the pose index -1 picks the plain action 0x2000), marks the sprite, and moves the body
 * on to hero_a_place_pose_finish_2. */
void hero_a_active_slot_pose_anim(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;

    step_motion_scaled(body_a);
    if ((body_a->flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action(body_a, 8, 0x2000, 0);
            else
                sprite_set_action(body_a, 8, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_a_place_pose_finish_2;
    }
}

/* State: once hero A's animation ends, sends A back to its home spot (speed 0x400), gives it its
   idle pose (art 0x2002, or 0x204F when it has a pose) mirrored unless span.a < span.b, and
   hands it to enter_finish_rebuild. */
void hero_a_place_pose_finish_2(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    struct HeroSpan *span;
    s32 tx;
    s32 ty;
    s32 th;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            // Home position, 8.8 fixed point rounded toward 0.
            data = body_a->data;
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
            place_targets(body_a, x, y, h, -1);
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
                s32 flip = 0;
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

/*
 * Hero B links up with the partner: the partner can't be defeated by the hit (flags111 bit 1)
 * and is marked linked, and a partner already on the ground (targetZ 0) moves on to
 * hero_a_join_partner_next. Hero B gets effect 0x5DF at its position and, while active, plays
 * action 0x2062 and starts an 8-frame motion. The next state is hero_b_follow_partner_offset.
 */
void hero_b_link_partner_fx_rate(struct HeroBody *body)
{
    struct HeroBody *body_b = &gWorld->heroB->body;
    struct HeroBody *partner = body->partner;

    ((struct HeroDataFlagBits *)&partner->data->flags111)->bit1 = 1;
    partner->link = 1;
    if (partner->targetZ == 0)
    {
        if (HERO_MODE_ACTIVE(partner->mode))
            partner->state = hero_a_join_partner_next;
    }
    effect_spawn_at(0x5DF, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action(body_b, 4, 0x2062, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    body_b->unk74 = 0;
    body_b->unk75 = 0;
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        /* progress runs from 0 to 0x4000 in 8 frames */
        body_b->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    body->state = hero_b_follow_partner_offset;
}

/* Advances hero B's motion progress. While the partner is linked, it moves on to
 * hero_a_join_partner_next (if active) once hero B's z offset scaled by the progress
 * (ofsZ * progress / 0x4000) passes the partner's height. When the motion is done (flags bit 5),
 * hero B (if active) heads for the partner's position plus the partner's offset and plays
 * action 5, and the step continues with hero_b_ratio_release_a. */
void hero_b_follow_partner_offset(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;

    state_stack_advance_progress(body_b);
    if (partner->link != 0)
    {
        if ((partner->targetZ << 6) < hero_b->body.ofsZ * hero_b->body.progress)
        {
            if (HERO_MODE_ACTIVE(partner->mode))
                partner->state = hero_a_join_partner_next;
        }
    }
    if ((body_b->flags & 0x20) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, partner->targetX / 0x100 + partner->ofsX, partner->targetY / 0x100 + partner->ofsY, 0, -1);
            body_b->unk92 = 0x20;
            set_motion_offsets(body_b, 0x600);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action(body_b, 5, 0x2000, 0);
            else
                sprite_set_action(body_b, 5, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_ratio_release_a;
    }
}

/* Each frame: steps hero B, and when its progress reaches the release point
 * (wideHi << 14 / wideLo), drops the partner link and sets B's release pose.
 * Once B is grounded (flags bit 0x20), it returns A to its idle action and
 * hands this body over to hero_a_timer_step_080be698. */
void hero_b_ratio_release_a(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    u32 wide_lo;
    u32 wide_hi;
    u32 *partner_link;
    s32 reached;
    s32 release_step;
    s32 top_z;
    s32 progress;

    step_motion(body_b);
    wide_lo = hero_b->body.wideLo;
    wide_hi = hero_b->body.wideHi;
    release_step = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(wide_hi << 14, wide_lo);
    if (hero_b->body.step > release_step)
        reached = FALSE;
    else
    {
        progress = hero_b->body.progress;
        reached = TRUE;
        if (progress < release_step)
            reached = FALSE;
    }
    partner_link = &partner->link;
    if (reached != FALSE)
    {
        if (*partner_link != 0)
        {
            *partner_link = 0;
            body_set_pose(6, body_b, 0x2E, 8);
            ((struct HeroDataFlagBits *)&partner->data->flags111)->bit1 = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action(body_b, 6, 0x2000, 0);
            else
                sprite_set_action(body_b, 6, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
    }
    if (*partner_link != 0)
    {
        top_z = body_b->posZ + body_b->ofsZ;
        if (partner->targetZ < top_z)
        {
            if (HERO_MODE_ACTIVE(partner->mode))
                partner->state = hero_a_join_partner_next;
        }
    }
    if ((body_b->flags & 0x20) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action(body_a, 1, 0x2024, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xA);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body_a->timer &= 0xFFF;
        body->state = hero_a_timer_step_080be698;
    }
}

void hero_a_effect_link_rate_next(struct HeroBody *body);
void hero_b_start_anim_f(struct HeroBody *body);
void hero_a_place_offset_speed(struct HeroBody *body);
/* Per frame while hero A is in its timed phase (entered from hero_b_ratio_release_a): steps A's
 * progress, redraws both heroes until A reaches the end point (0x4000), and watches the player's keys
 * and the world mode. The top 4 bits of body_a->timer hold the phase: 1 = reached the end, 2 = a key
 * was pressed; a phase above 1 hands over to hero_a_effect_link_rate_next. When A is grounded
 * (flags bit 0x20), it hands the body on to hero_a_place_offset_speed. */
void hero_a_timer_step_080be698(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 end;
    s32 start;
    void (*fn)(struct HeroBody *);

    body_a = &gWorld->heroA->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    end = 0x4000;
    start = 0;
    state_stack_advance_progress(body_a);

    if (body_a->progress < end)
    {
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;
    }

    if ((body_a->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, start))
    {
        if ((gWorld->flags & 8) != 0)
            frames_near(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, start, end))
    {
        set_body_part(body_a, 1, -0x18, 0, 0);
        if ((((struct HeroSysKeys *)gSys)->keys & 1) != 0)
        {
            body_set_pose(1, body_a, -0x2A, 0x10);
            obj_free_parts(body_a);
            world_mode_or1();
            if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~1) == 0)
            {
                if ((gWorld->flags & 8) != 0)
                    frames_full(body_a, body_b, partner);
                else
                    frames_full(body_a, body_b, partner);
                display_flush();
            }
            body_a->timer = (body_a->timer & 0xFFF) | 0x2000;
        }
    }

    if ((body_a->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, end))
    {
        world_mode_or1();
        body_a->timer = (body_a->timer & 0xFFF) | 0x1000;
        if ((gWorld->flags & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_a);
        goto after_zero;
    }

    if (body_a->progress > end)
        goto after_zero;

    if ((((struct HeroSysKeys *)gSys)->keys & 1) == 0 && (*(u16 *)(gSys + 0x3E) & 3) == 0)
        goto after_zero;

    world_mode_or1();
    if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~1) != 0)
        goto after_zero;

    body_a->timer = (body_a->timer & 0xFFF) | 0x1000;
    if ((gWorld->flags & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts(body_a);
    body_set_pose(6, body_a, -0x2A, 0x10);

after_zero:
    {
        s32 timer_mode = body_a->timer >> 12;
        if (timer_mode != 0 && step_in_window(body_a, start, end) && timer_mode > 1)
        {
            body_a->timer &= 0xFFF;
            fn = hero_a_effect_link_rate_next;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((body_a->flags & 0x20) == 0)
        return;

    if (HERO_MODE_ACTIVE(body_b->mode))
        body_b->state = hero_b_start_anim_f;
    body = body_a;
    if (HERO_MODE_ACTIVE(body->mode))
    {
        sprite_set_action(body, 9, 0x2024, 0);
        ((struct HeroSpriteBits *)&body->sprite->flags)->mode = 1;
    }
    body->state = hero_a_place_offset_speed;
}

/* State: once hero A's animation ends, sends A (while on the field) from where it stands to its
   point plus its own offset (ofsX, ofsY) at height 0, starting at speed 0 with acceleration 0x66,
   plays action 6 (art 0x2000, or 0x204D when it has a pose) and goes on to
   hero_a_active_slot_pose_anim_2. */
void hero_a_place_offset_speed(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;

    if ((body_a->sprite->flags & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            place_targets(body_a, body_a->targetX / 0x100 + hero_a->body.ofsX, body_a->targetY / 0x100 + hero_a->body.ofsY, 0, -1);
            set_motion_speed_aux(body_a, 0, 0x66);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action(body_a, 6, 0x2000, 0);
            else
                sprite_set_action(body_a, 6, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_a_active_slot_pose_anim_2;
    }
}

/* Hero A's pose animation step: once Hero A's motion finishes (flag 0x20), clears slot 0x2E,
 * sets its sprite action (pose 8, with a different arg when the data has no pose index), marks
 * the sprite's mode bits when the mode is 2 or 4, and advances to the pose-finish state. */
void hero_a_active_slot_pose_anim_2(struct HeroBody *body)
{
    struct HeroBody *hero_a = &gWorld->heroA->body;

    step_motion_scaled(hero_a);
    if ((hero_a->flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            if (hero_a->data->poseIndex == -1)
                sprite_set_action(hero_a, 8, 0x2000, 0);
            else
                sprite_set_action(hero_a, 8, 0x204D, 0);
            ((struct HeroSpriteBits *)&hero_a->sprite->flags)->mode = 1;
        }
        body->state = hero_a_place_pose_finish_3;
    }
}

/*
 * Pair-move state after hero_a_active_slot_pose_anim_2 (same as hero_a_place_pose_finish_2):
 * once hero A's animation has finished and while it is on the field, it heads back to its
 * record's target (24.8 fixed point, rounded toward zero to whole units) at speed 0x400, takes
 * action 0 (0x2002, or 0x204F when it has a pose), faces along its span and ends the move
 * through enter_finish_rebuild.
 */
void hero_a_place_pose_finish_3(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    struct HeroSpan *span;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->data;
            fixedX = data->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = fixedX >> 8;
            fixedY = data->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = fixedY >> 8;
            fixedH = data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            h = fixedH >> 8;
            place_targets(body_a, x, y, h, -1);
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
                s32 flip = 0;
                span = &body_a->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = NULL;
            enter_finish_rebuild(body_a);
        }
    }
}

/* Hero A takes the joined object as its partner: unless the object's slot forbids it, play
 * the join effects, find the object's main part if it has several, link it to the joined body,
 * send it back to its home position and continue with step_end_and_partner_next. */
void hero_a_join_partner_next(struct HeroBody *joined)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->heroB->body;
    struct HeroBody *owner;
    struct Hero *part;
    s32 flags;
    void (*next)(struct HeroBody *);

    if ((joined->data->slot->bits1D & 0x10) != 0)
    {
        next = 0;
    }
    else
    {
        body_set_pose(2, body_b, 0x2E, 8);
        owner = joined;
        set_slot_value(0x114, -1);
        flags = joined->data->flags111;
        joined->data->flags111 = flags | 8;
        ((struct HeroCcBits *)&body_a->cc)->low = 0;
        body_a->scale = 0x100;
        resolve_contact_action(body_a, joined, 0, 0, (s32)(gUnk_0800E210 + 0x237A));
        body_a->count++;
        if (joined->data->flagsF6 > 0 || (joined->data->flags111 & 2) != 0)
        {
            s32 fx = joined->targetX / 0x100 + joined->ofsX;
            s32 fy = joined->targetY / 0x100 + joined->ofsY;
            effect_spawn_at(0x2E93, fx, fy, 0x16, joined);
        }
        joined->link = 0;
        if (joined->data->first != 0)
        {
            /* a multi-part object: data->first starts its list of parts */
            joined->state = 0;
            part = (struct Hero *)joined->data;
            if ((part->slot->bits1C & HERO_SLOT_MAIN_PART) == 0)
            {
                do
                {
                    part = part->next;
                } while ((part->slot->bits1C & HERO_SLOT_MAIN_PART) == 0);
            }
            joined = &part->body;
            joined->frame = owner->frame;
        }
        joined->partner = owner;
        if (HERO_MODE_ACTIVE(joined->mode))
        {
            place_targets(joined, joined->data->targetX / 0x100, joined->data->targetY / 0x100, joined->data->targetH / 0x100, -1);
            joined->unk92 = joined->data->targetH / 0x100 + 0x60;
            set_motion_offsets(joined, 0x600);
        }
        next = step_end_and_partner_next;
    }
    joined->state = next;
}

/* Once hero B's sprite animation has finished (sprite flags bit 3), shifts hero B 0x20 pixels
 * along x, then (if active) sends it toward the tracked object's last position (x + 0x110,
 * y + its own target y), plays the standing pose (action 0) facing along its span and
 * continues with hero_b_step_place_pose_finish. */
void hero_b_shift_place_pose_next(struct HeroBody *self)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body = &hero_b->body;
    struct HeroSprite *sprite;
    struct HeroSpan *span;
    s32 target_y;
    s32 x;
    s32 y;

    if ((body->sprite->flags & 8) != 0)
    {
        body->targetX += 0x20 << 8;
        body->posX = body->targetX;
        if (HERO_MODE_ACTIVE(body->mode))
        {
            target_y = body->targetY;
            if (target_y < 0)
                target_y += 0xFF;
            target_y = target_y >> 8;
            x = (s16)obj_last_x(world_tracked_obj()) + 0x110;
            y = (s16)obj_last_y(world_tracked_obj()) + target_y;
            place_targets(body, x, y, 0, -1);
            set_motion_start(body, 0x400);
        }
        if (HERO_MODE_ACTIVE(body->mode))
        {
            if (body->data->poseIndex == -1)
                sprite_set_action(body, 0, 0x2002, 0);
            else
                sprite_set_action(body, 0, 0x204F, 0);
            sprite = body->sprite;
            {
                s32 flip = 0;
                span = &body->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body->mode))
            body->state = hero_b_step_place_pose_finish;
    }
}

/* Hero A links up with the partner: the partner is marked linked, effect 0x2FE6 appears beside hero A
 * (x + 0x1C, z + 0x10) and, while active, hero A plays action 2 (art 0x2025) and starts a 5-frame
 * motion. The next state is hero_a_height_decay_next, which lowers hero A to the ground. */
void hero_a_effect_link_rate_next(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;

    body->partner->link = 1;
    effect_spawn_at(0x2FE6, body_a->posX / 0x100 + 0x1C, body_a->posY / 0x100, body_a->posZ / 0x100 + 0x10, body_a);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action(body_a, 2, 0x2025, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        /* progress runs from 0 to 0x4000 in 5 frames */
        body_a->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 5);
        body_a->progress = 0;
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;
    }
    body->state = hero_a_height_decay_next;
}

/* Lowers hero A to the ground over its progress run (set up by hero_a_effect_link_rate_next): each
 * frame its height is scaled by the share of the run still left, so it falls in a straight line
 * and lands when the run ends. Then sound 0x7D plays, hero B (while active) plays action 1
 * (art 0x2062), and the next state is hero_a_random_jitter_rate_next. */
void hero_a_height_decay_next(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct HeroBody *body_b = &gWorld->heroB->body;
    s32 remain;
    s32 newZ;

    state_stack_advance_progress(body_a);
    /* progress still to go to 0x4000; last frame there was `rate` more */
    remain = 0x4000 - body_a->progress;
    if (remain >= 0 && body_a->posZ != 0)
    {
        newZ = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(body_a->posZ * remain, remain + body_a->rate);
    }
    else
    {
        newZ = 0;
    }
    body_a->posZ = newZ;
    /* flags bit 5: the progress run has finished */
    if (body_a->flags & 0x20)
    {
        set_slot_value(0x7D, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 1, 0x2062, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_a_random_jitter_rate_next;
    }
}

extern s8 gTimerX[][2];
extern s8 gTimerRange[];
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
NONMATCH("asm/code_080BE0A0/hero_a_random_jitter_rate_next.s", void hero_a_random_jitter_rate_next(struct HeroBody *body))
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    u16 frame;
    s32 jitterX;
    s32 jitterY;

    if ((body_a->sprite->flags & 8) != 0)
    {
        frame = hero_a->body.timer;
        frame &= 0xFFF;
        if (frame <= 3)
        {
            hero_a->body.randX = gTimerX[frame][0];
            hero_a->body.randY = gTimerX[hero_a->body.timer & 0xFFF][1];
        }
        else
        {
            s8 *box = gTimerRange;

            if (box[0] < box[2])
                jitterX = box[0] + rand_below(box[2] - box[0], mt19937_next());
            else
                jitterX = box[2] + rand_below(box[0] - box[2], mt19937_next());
            hero_a->body.randX = jitterX;

            if (box[1] < box[3])
                jitterY = box[1] + rand_below(box[3] - box[1], mt19937_next());
            else
                jitterY = box[3] + rand_below(box[1] - box[3], mt19937_next());
            body_a->randY = jitterY;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->rate = body_a->randX != 0 ? MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, body_a->randX) : 0x4000;
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_wait_then_hand_over;
    }
}
END_NONMATCH

/* Hero B's wait step. Pressing A or B while it's active hands over to hero A. Once B's partner is idle and
 * high enough, hero A's timer is cleared and B moves on to hero_a_step_wait_f5c8. */
void hero_wait_then_hand_over(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct HeroBody *partner = body->partner;
    u8 *sys;
    s32 randY;
    s32 partnerHeight;

    sys = gSys;
    if ((*(u16 *)(sys + 0x3E) & 3) != 0)
    {
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
            body->state = hero_a_hand_over;
    }
    if (partner->state != 0)
    {
        if (partner->targetZ < partner->posZ)
            return;
        randY = body_a->randY;
        partnerHeight = partner->posZ;
        if (partnerHeight < 0)
            partnerHeight += 0xFF;
        partnerHeight = partnerHeight >> 8;
        if (randY < partnerHeight)
            return;
    }
    body_a->timer &= 0xFFF;
    body->state = hero_a_step_wait_f5c8;
}

void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 x, u32 y);
void link_partner_and_hero_b(struct HeroBody *body);
/* Hero A waits at its step: it plays the wait frames, takes the link/hand-over keys, and once the timer's mode says so it switches the body to link_partner_and_hero_b or hero_a_hand_over. */
void hero_a_step_wait_f5c8(struct HeroBody *body)
{
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 stepEnd;
    s32 stepStart;
    u32 modeBits;
    void (*handler)(struct HeroBody *);

    heroA = &gWorld->heroA->body;
    heroB = &gWorld->heroB->body;
    partner = body->partner;
    stepEnd = 0x4000;
    stepStart = 0;
    state_stack_advance_progress(heroA);

    if (heroA->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }

    if ((heroA->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, stepStart))
    {
        if ((gWorld->flags & 8) != 0)
            frames_near(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, stepStart, stepEnd))
    {
        set_body_part(heroB, 2, 0x18, 0, 0);
        if ((((struct HeroSysKeys *)gSys)->keys & 2) != 0)
        {
            obj_free_parts(heroB);
            world_mode_or2();
            if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) == 0)
            {
                if ((gWorld->flags & 8) != 0)
                    frames_full(heroA, heroB, partner);
                else
                    frames_full(heroA, heroB, partner);
                display_flush();
            }
            heroA->timer = (heroA->timer & 0xFFF) | 0x2000;
        }
    }

    if ((heroA->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, stepEnd))
    {
        world_mode_or2();
        heroA->timer = (heroA->timer & 0xFFF) | 0x1000;
        if ((gWorld->flags & 8) != 0)
            frames_full(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        display_flush();
        obj_free_parts(heroB);
        goto after_zero;
    }

    if (heroA->progress > stepEnd)
        goto after_zero;

    if ((((struct HeroSysKeys *)gSys)->keys & 3) == 0)
        goto after_zero;

    world_mode_or2();
    if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) != 0)
        goto after_zero;

    heroA->timer = (heroA->timer & 0xFFF) | 0x1000;
    if ((gWorld->flags & 8) != 0)
        frames_full(heroA, heroB, partner);
    else
        frames_full(heroA, heroB, partner);
    display_flush();
    obj_free_parts(heroB);

after_zero:
    {
        s32 timerMode = heroA->timer >> 12;
        if (timerMode != 0 && step_in_window(heroA, stepStart, stepEnd) && timerMode > 1)
        {
            heroA->timer &= 0xFFF;
            handler = link_partner_and_hero_b;
            body->state = handler;
            handler(body);
            return;
        }
    }

    if ((heroA->flags & 0x20) == 0)
        return;

    modeBits = heroA->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        heroA->rate = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 1);
        heroA->progress = 0;
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }
    body->state = hero_a_hand_over;
}
