#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x06];
    s16 scale;
    u8 filler08[0x11 - 0x08];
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

struct HeroSpriteFlagBits
{
    u8 unk0 : 4;
    u8 bit4 : 1;
    u8 unk5 : 3;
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
    u8 filler0EE[0x114 - 0xEE];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags11E;
};

struct HeroBody
{
    struct HeroBody *link; /* next entry when listed in World.nodes */
    u8 filler4[0x08 - 0x04];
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
    struct HeroBody *next;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x47 - 0x44];
    s8 ofsAlt;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 height;
    u32 arcSpeed; /* how fast the jump arc is crossed (set by set_motion_offsets) */
    u32 arcPeak;  /* the arc peaks at progress arcPeak * 0x4000 / arcSpeed */
    u32 unk9C;
    u8 filler0A0[0xAC - 0xA0];
    s16 step; /* progress before the last step_motion */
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

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 filler0B;
    u8 flagsC;
    u8 filler0D[0x70 - 0x0D];
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroBody *nodes;
};

extern struct World *gWorld;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)
/* HeroBody.flags: set by state_stack_advance_progress once progress passes 0x3FFF */
#define HERO_MOTION_DONE 0x20

void state_stack_advance_progress(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void step_motion(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct HeroBody *body, u32 speed);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void set_motion_speed_aux(struct HeroBody *body, u32 speed, u32 aux);
void enter_finish_rebuild(struct HeroBody *body);
void start_action_4(struct HeroBody *body);
u32 find_frame_entry(struct HeroBody *obj, u32 index);

void hero_a_step_end_82ec(struct HeroBody *body);
void hero_b_ready_a_place_anim(struct HeroBody *body);
void hero_a_wait_reach_rate(struct HeroBody *body);
void hero_a_active_place_partner_z(struct HeroBody *body);
void hero_a_step_reach_input(struct HeroBody *body);
void hero_a_timing_window_9804(struct HeroBody *body);
void hero_b_move_to_partner_pose(struct HeroBody *body);

/* Grows hero B's sprite back to full size (0x10 a frame). Once it is full: if A's unk9C is 1, A goes
   on in hero_b_ready_a_place_anim; otherwise A takes jump frame 8, plays sound 0x2B and jumps in an
   arc onto this body's partner (the higher the partner's top, the higher the arc), and this body goes
   on in hero_a_step_end_82ec. */
void hero_b_sprite_grow_a_place(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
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
    if (body_b->sprite->scale <= 255)
    {
        body_b->sprite->scale = scale + 0x10;
        if (body_b->sprite->scale <= 255)
            return;
        body_b->sprite->scale = 0x100;
    }
    body_b->sprite->scale = 0x100;
    if (body_a->unk9C == 1)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
            body_a->state = hero_b_ready_a_place_anim;
        return;
    }
    ((struct HeroSpriteFlagBits *)&body_a->sprite->flags)->bit4 = 0;
    body_a->sprite->frame = 8;
    ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
    set_slot_value(0x2B, -1);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        // Land on the partner's target position (8.8 fixed point, rounded toward 0).
        tx = partner->targetX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + partner->ofsX;
        ty = partner->targetY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + partner->ofsY;
        z = partner->targetZ;
        if (z < 0)
            z += 0xFF;
        z = z >> 8;
        z += partner->ofsZ;
        place_targets(body_a, x, y, z, -1);
        // The partner's top: its own z offset if it is its object's main body, else its frame's.
        if (partner == (struct HeroBody *)((u8 *)partner->data + 8))
        {
            arcHeight = partner->ofsZ;
        }
        else
        {
            find_frame_entry(partner, 0);
            arcHeight = partner->ofsAlt;
        }
        tz = partner->targetZ;
        if (tz < 0)
            tz += 0xFF;
        arcHeight += tz >> 8;
        sq = arcHeight * arcHeight;
        arcHeight += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0xE10, sq / 0x40 + 0x3C);
        body_a->height = arcHeight;
        set_motion_offsets(body_a, 0x566);
    }
    body_a->timer = body_a->timer & 0xFFF;
    body->state = hero_a_step_end_82ec;
}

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

void set_body_part(struct HeroBody *body, u32 kind, s32 x, s32 y, s32 arg5);
void body_set_pose(u32 kind, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
s32 resolve_contact_action(struct HeroBody *body, struct HeroBody *partner, u32 a, u32 b, u32 cb);
void obj_slot_update(struct HeroBody *obj);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);
void hero_pair_finish_b_place_a_action();

static inline void world_mode_set_bit4(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 1;
}

static inline u32 world_mode_bit3(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~1) != 0;
}

static inline void world_mode_set_bit5(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 2;
}

static inline u32 world_mode_bit2_or_more(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~2) != 0;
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
    if (a->step > x)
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

/* Dimmed frame values (0x4C) for the three body chains, layer 4 for every listed sprite. */
static inline void frames_dim(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->next;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->next;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->next;
    }
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 4;
        p = p->link;
    }
}

/* Softer frame values (0x66) for the three body chains, layer 6 for every listed sprite. */
static inline void frames_soft(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->next;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->next;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->next;
    }
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 6;
        p = p->link;
    }
}

/* Full frame values for the three body chains, layer 0x10 for every listed sprite. */
static inline void frames_full(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->next;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->next;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->next;
    }
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->link;
    }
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

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    step_end = 0x4000;
    step_full = 0x4000;
    step_motion(body_a);
    rate = (s16)body_a->rate;
    lead10 = step_end - (((rate << 2) + rate) << 1);
    lead7 = step_end + rate * -7;
    step_end += (rate << 2) + rate;

    if (body_a->progress < step_end)
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;

    if ((body_a->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, lead10))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_dim(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, lead7, step_end))
    {
        set_body_part(body_a, 1, 0x18, 0, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(1, body_a, -0x2A, 0);
            obj_free_parts(body_a);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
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

    if (step_reached(body_a, step_end))
    {
        world_mode_set_bit4();
        body_a->timer = (body_a->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_a);
        goto after_zero;
    }

    if (body_a->progress > step_end)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 1) == 0)
    {
        if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    body_a->timer = (body_a->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts(body_a);
    body_set_pose(6, body_a, -0x2A, 0);

after_zero:
    {
        s32 timing_mode = body_a->timer >> 12;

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
            linked = resolve_contact_action(body_a, partner, 0, 0, contact_cb);
            body_a->count++;
            if (!(contact_cb & 0x10000) && linked == 1)
            {
                obj_slot_update(body_a);
                return;
            }
            if (timing_mode > 1)
                effect_spawn_at(0x2E10, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, partner);
            else
                effect_spawn_at(0x6E3, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, partner);
            body_a->timer &= 0xFFF;
            ((struct HeroFlagBits *)&body_a->flags)->active = 1;
        }
    }

    if (step_reached(body_a, 0x4000))
    {
        set_slot_value(0x63, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action(body_a, 2, 0x2030, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
    }

    if ((body_a->flags & HERO_MOTION_DONE) != 0)
        body->state = hero_pair_finish_b_place_a_action;
}

/* Once hero A's sprite sets flag bit 3: hero B (if active) walks back to its data's target position
   (speed 0x300), with its move animation (0x2002 for slot -1, else 0x204F), facing along its span,
   and goes on in enter_finish_rebuild. Sound 0x2B plays, and hero A (if active) jumps back to its
   data's target position in an arc 0x28 above its target height and starts action 4. */
void hero_pair_finish_b_place_a_action(void)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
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
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            // B's target position (8.8 fixed point, rounded toward 0).
            data = body_b->data;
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
            place_targets(body_b, x, y, h, -1);
            set_motion_start(body_b, 0x300);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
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
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            enter_finish_rebuild(body_b);
        }
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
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
            // The arc peaks 0x28 above the target height.
            th = body_a->targetZ;
            if (th < 0)
                th += 0xFF;
            body_a->height = (th >> 8) + 0x28;
            set_motion_offsets(body_a, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            start_action_4(body_a);
        }
    }
}

/* Hero B (if active) goes on in hero_b_move_to_partner_pose. Sound 0x2B plays, and hero A (if active)
   jumps from where it is to its own target X/Y plus its offsets, at height 0, in an arc 0x32 above
   its target height, with action 3 (0x2030); this body goes on in hero_a_wait_reach_rate. */
void hero_b_ready_a_place_anim(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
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
        tx = body_a->targetX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + body_a->ofsX;
        ty = body_a->targetY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + body_a->ofsY;
        place_targets(body_a, x, y, 0, -1);
        // The arc peaks 0x32 above the target height.
        tz = body_a->targetZ;
        if (tz < 0)
            tz += 0xFF;
        body_a->height = (tz >> 8) + 0x32;
        set_motion_offsets(body_a, 0x800);
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action(body_a, 3, 0x2030, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    body->state = hero_a_wait_reach_rate;
}

/* Hero A's jump: steps A along its arc and waits for the frame it passes the arc's peak. Then
   sound 0x62 plays, A (if active) starts a new progress over 12 frames, and this body goes on in
   hero_a_active_place_partner_z. */
void hero_a_wait_reach_rate(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    u16 rate;
    u32 arcSpeed;
    u32 arcPeak;
    register s32 peak asm("r2");
    u32 passedPeak;
    s32 progress;

    step_motion(body_a);
    arcSpeed = hero_a->body.arcSpeed;
    arcPeak = hero_a->body.arcPeak;
    peak = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(arcPeak << 14, arcSpeed);
    // The peak lies between the progress before this step and the progress after it.
    if (body_a->step <= peak)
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
            body_a->rate = rate;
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
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->partner;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    state_stack_advance_progress(body_a);
    if ((hero_a->body.flags & HERO_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            tz = body_a->posZ;
            if (tz < 0)
                tz += 0xFF;
            z = tz >> 8;
            tx = partner->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + partner->ofsX;
            ty = partner->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = (ty >> 8) + partner->ofsY;
            place_targets(body_a, x, y, z, -1);
            {
                u16 arcHeight = 0x28;
                body_a->height = arcHeight;
            }
            set_motion_offsets(body_a, 0x533);
        }
        body_a->timer = body_a->timer & 0xFFF;
        body->state = hero_a_step_reach_input;
    }
}

void set_cur_flags_both(u32 value);
void hero_b_ready_chain(struct HeroBody *body);
void hero_a_snap_to_b_target(struct HeroBody *body);
void hero_a_active_place_partner_aux(struct HeroBody *body);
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

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    step_motion(body_a);
    step_end = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(hero_a->body.arcPeak << 14, hero_a->body.arcSpeed);
    rate = (s16)hero_a->body.rate;
    lead13 = step_end - ((((rate << 1) + rate) << 2) + rate);
    lead10 = step_end - (((rate << 2) + rate) << 1);
    window_start = lead10;
    step_end += rate << 3;

    if (body_a->progress < step_end)
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;

    if ((body_a->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, lead13))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_dim(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, lead10, step_end))
    {
        set_body_part(body_b, 2, 0, -0x24, 0);
        if ((gWorld->modeByte & 0xC0) == 0x80)
            set_body_part(body_a, 1, 0, -0x24, 0);
        else if ((gWorld->modeByte & 0xC0) == 0x40)
            set_body_part(body_a, 0xFF000000, 0, -0x24, 0);
        if ((gWorld->modeByte & 0xC0) != 0 && (((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(7, body_a, 0x16, 0);
            obj_free_parts(body_b);
            obj_free_parts(body_a);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(body_a, body_b, partner);
                else
                    frames_full(body_a, body_b, partner);
                display_flush();
            }
            body_a->timer = (body_a->timer & 0xFFF) | 0x3000;
        }
        else if ((((struct SysKeys3E *)gSys)->keys & 2) != 0)
        {
            body_set_pose(1, body_b, 0x16, 0);
            obj_free_parts(body_b);
            obj_free_parts(body_a);
            world_mode_set_bit5();
            if (!world_mode_bit2_or_more())
            {
                if ((gWorld->flagsC & 8) != 0)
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

    if (step_reached(body_a, step_end))
    {
        world_mode_set_bit5();
        body_a->timer = (body_a->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_b);
        obj_free_parts(body_a);
        goto after_zero;
    }

    if (body_a->progress > step_end)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2_or_more())
        goto after_zero;

    body_a->timer = (body_a->timer & 0xFFF) | 0x1000;
    obj_free_parts(body_a);
    if ((gWorld->flagsC & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts(body_b);
    body_set_pose(6, body_b, 0x16, 0);

after_zero:
    {
        s32 timing_mode = body_a->timer >> 12;

        if (timing_mode != 0 && step_in_window(body_a, window_start, step_end))
        {
            if (timing_mode == 2)
            {
                void (*fn)(struct HeroBody *);

                body_a->timer &= 0xFFF;
                fn = hero_b_ready_chain;
                body->state = fn;
                fn(body);
                return;
            }
            if (timing_mode == 3)
            {
                void (*fn)(struct HeroBody *);

                body_a->timer &= 0xFFF;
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
        ((struct HeroSpriteFlagBits *)&body_b->sprite->flags)->bit4 = 0;
    }
    if (step_reached_exit(body_a, step_end))
        ((struct HeroSpriteFlagBits *)&body_b->sprite->flags)->bit4 = 1;

    if ((body_a->flags & HERO_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        effect_spawn_at(0, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, body_a);
        body->state = hero_a_active_place_partner_aux;
    }
}

/* Advances hero A's current motion. Once it is done: if A is active on the field, A starts a
 * move onto this body's partner (its target plus its x/y/z offsets, in pixels rounded toward 0)
 * with aux speed 0xC0; then this body goes on in hero_a_timing_window_9804. */
void hero_a_active_place_partner_aux(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->partner;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    state_stack_advance_progress(body_a);
    if ((hero_a->body.flags & HERO_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            tx = partner->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + partner->ofsX;
            ty = partner->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = (ty >> 8) + partner->ofsY;
            tz = partner->targetZ;
            if (tz < 0)
                tz += 0xFF;
            z = (tz >> 8) + partner->ofsZ;
            place_targets(body_a, x, y, z, -1);
            set_motion_speed_aux(body_a, 0, 0xC0);
        }
        body_a->timer = body_a->timer & 0xFFF;
        body->state = hero_a_timing_window_9804;
    }
}

void step_motion_scaled(struct HeroBody *body);
void hero_pair_finish_b_place_a_action_copy(struct HeroBody *body);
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

    hero_a = gWorld->heroA;
    a_body = &hero_a->body;
    b_body = &gWorld->heroB->body;
    partner = body->partner;
    step_end = 0x4000;
    step_full = 0x4000;
    step_motion_scaled(a_body);
    rate = (s16)a_body->rate;
    lead_near = step_end - (((rate << 2) + rate) << 1);
    lead_far = step_end + rate * -7;
    step_end += (rate << 2) + rate;

    if (a_body->progress < step_end)
        ((struct HeroFlagBits *)&a_body->flags)->active = 0;

    if ((a_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, lead_near))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_soft(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a_body, lead_far, step_end))
    {
        set_body_part(a_body, 1, -0x14, 0x14, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(1, a_body, -0x2A, 0x14);
            obj_free_parts(a_body);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(a_body, b_body, partner);
                else
                    frames_full(a_body, b_body, partner);
                display_flush();
            }
            a_body->timer = (a_body->timer & 0xFFF) | 0x2000;
        }
    }

    if ((a_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, step_end))
    {
        world_mode_set_bit4();
        a_body->timer = (a_body->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        display_flush();
        obj_free_parts(a_body);
        goto after_zero;
    }

    if (a_body->progress > step_end)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 1) == 0)
    {
        if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    a_body->timer = (a_body->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(a_body, b_body, partner);
    else
        frames_full(a_body, b_body, partner);
    display_flush();
    obj_free_parts(a_body);
    body_set_pose(6, a_body, -0x2A, 0x14);

after_zero:
    {
        s32 timer_mode = a_body->timer >> 12;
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
            link_result = resolve_contact_action(a_body, partner, 0, 0, contact_cb);
            a_body->count++;
            if (!(contact_cb & 0x10000) && link_result == 1)
            {
                obj_slot_update(a_body);
                return;
            }
            if (timer_mode > 1)
                effect_spawn_at(0x2E29, a_body->posX / 0x100, a_body->posY / 0x100, a_body->posZ / 0x100, partner);
            else
                effect_spawn_at(0x6F7, a_body->posX / 0x100, a_body->posY / 0x100, a_body->posZ / 0x100, partner);
            a_body->timer &= 0xFFF;
            ((struct HeroFlagBits *)&a_body->flags)->active = 1;
        }
    }

    if (step_reached(a_body, 0x4000))
    {
        set_slot_value(0x55, -1);
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            sprite_set_action(a_body, 4, 0x2030, 0);
            ((struct HeroSpriteBits *)&a_body->sprite->flags)->mode = 0;
        }
    }

    if ((a_body->flags & HERO_MOTION_DONE) != 0)
        body->state = hero_pair_finish_b_place_a_action_copy;
}
