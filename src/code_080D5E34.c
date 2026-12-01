#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x06];
    s16 scale;
    u8 filler8[0x11 - 0x08];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 layer;
    u8 unk21;
};

struct HeroSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct HeroData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 pose;
    u8 filler0EE[0xF6 - 0xEE];
    s16 displayTimer;
    u8 filler0F8[0x110 - 0xF8];
    u8 flags110;
    u8 flags111;
};

struct HeroMirrorBits
{
    u8 unk0 : 6;
    u8 flip : 1;
    u8 unk7 : 1;
};

struct HeroCcBits
{
    u8 low : 7;
    u8 high : 1;
};

struct HeroFlagBits
{
    u8 unk0 : 5;
    u8 active : 1;
    u8 unk6 : 2;
};

struct HeroSpan
{
    s16 a;
    s16 b;
};

struct HeroBody
{
    struct HeroBody *link; /* next entry when listed in World.layerList */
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
    u8 filler70[0x75 - 0x70];
    u8 order;
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    s16 rate;
    u16 speed;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 height;
    s32 unk94;
    s32 unk98;
    u8 filler9C[0xAC - 0x9C];
    s16 prevProgress;
    u16 timer;
    u8 filler0B0[0xC3 - 0xB0];
    s8 ofsX;
    s8 ofsY;
    u8 filler0C5[0xCA - 0xC5];
    u16 scale;
    u8 cc;
};

struct ListNode
{
    struct ListNode *next;
    u8 filler4[0x08 - 0x04];
    struct HeroSprite *sprite;
};

struct KeyPad
{
    u8 filler0[0x3E];
    u16 keys;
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
    u8 viewByte;
    u8 filler0D[0x58 - 0x0D];
    struct Hero *objList[6];
    struct Hero *heroA;
    struct Hero *heroB;
    struct ListNode *layerList;
    u8 filler7C[0x24C - 0x7C];
    void *trackedObj;
};

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20

extern struct World *gWorld;
extern const u8 gRoom149Layer1[];
extern struct KeyPad gSys;

void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void step_motion(struct HeroBody *body);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct HeroBody *body, u32 speed);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);

void hero_pair_b_window_5f5c(struct HeroBody *body);
void hero_pair_place_both_finish_adv_alt(struct HeroBody *body);
void enter_finish_rebuild(struct HeroBody *body);
void state_stack_advance_progress(struct HeroBody *body);
void step_motion_scaled(struct HeroBody *body);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void set_motion_speed_aux(struct HeroBody *body, u32 speed, u32 aux);
void hero_b_remove_child_fx(struct HeroBody *body);
void hero_b_link_ready_objs(struct HeroBody *body);
void obj_release(void *obj);
void resolve_contact_action(struct HeroBody *a, struct HeroBody *b, u32 c, u32 d, const u8 *e);

static inline void *tracked_obj(void)
{
    return gWorld->trackedObj;
}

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

/* Bits 2-3 of the world's mode byte other than those in key are set. */
static inline u32 world_mode_other_keys(u32 key)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~key) != 0;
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
    if (a->prevProgress <= x)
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
        t = a->prevProgress;
        r = 1;
        if (t <= hi)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* Dimmed values for the three body chains, layer 8 for every listed sprite. */
static inline void frames_dim(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->speed = 0x80;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->speed = 0x80;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->speed = 0x80;
        p = p->child;
    }
    p = (struct HeroBody *)gWorld->layerList;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->layer = 8;
        p = p->link;
    }
}

/* Full values for the three body chains, layer 0x10 for every listed sprite. */
static inline void frames_full(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->speed = 0x100;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->speed = 0x100;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->speed = 0x100;
        p = p->child;
    }
    p = (struct HeroBody *)gWorld->layerList;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->layer = 0x10;
        p = p->link;
    }
}

/*
 * Spawns effect 0x2F7D at the owner, puts hero B (if active) and its child into action 4, sends
 * an active hero B to (0xA0, 0x73, 0x55) from the object the camera follows (gWorld->trackedObj)
 * with height 0x5C and motion offsets 0x433, and goes on to hero_pair_b_window_5f5c.
 */
void hero_b_fx_place_tracked(struct HeroBody *owner)
{
    struct Hero *heroB = gWorld->heroB;
    struct HeroBody *bodyB = &heroB->body;
    s32 x;
    s32 y;

    effect_spawn_at(0x2F7D, owner->posX / 0x100, owner->posY / 0x100, owner->posZ / 0x100, owner);
    if (HERO_MODE_ACTIVE(heroB->body.mode))
    {
        sprite_set_action(bodyB, 4, 0x2066, 0);
        ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 1;
    }
    if (bodyB->child != 0)
    {
        sprite_set_action(bodyB->child, 4, 0x2095, 0);
        ((struct HeroSpriteBits *)&bodyB->child->sprite->flags)->mode = 0;
    }
    ((struct HeroSpriteBits *)&bodyB->child->sprite->flags)->mode = 1;
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        x = (s16)obj_last_x(tracked_obj()) + 0xA0;
        y = (s16)obj_last_y(tracked_obj()) + 0x73;
        place_targets(bodyB, x, y, 0x55, -1);
        {
            u16 height = 0x5C;
            bodyB->height = height;
        }
        set_motion_offsets(bodyB, 0x433);
    }
    bodyB->timer &= 0xFFF;
    owner->state = hero_pair_b_window_5f5c;
}

/*
 * Hero B's pair window: each frame it steps hero B and its child, grows hero A's sprite
 * to full scale, and while the window is open (progress between lead6 and end) waits for
 * the A/B keys (gSys.keys bits 1-2). A key press plays the pair frames and sets the
 * timer's high nibble; once the window passes it moves to hero_b_remove_child_fx or to
 * hero_b_link_ready_objs (when progress is done).
 */
void hero_pair_b_window_5f5c(struct HeroBody *owner)
{
    struct Hero *hero_a;
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 rate;
    s32 lead_far;
    s32 near_edge;
    s32 lead_near;
    s32 end;
    u16 scale;

    hero_a = gWorld->heroA;
    a_body = &hero_a->body;
    b_body = &gWorld->heroB->body;
    partner = owner->partner;
    step_motion(b_body);
    b_body->child->posX = b_body->posX;
    b_body->child->posY = b_body->posY;
    b_body->child->posZ = b_body->posZ;

    scale = a_body->sprite->scale;
    if (a_body->sprite->scale <= 0xFF)
    {
        a_body->sprite->scale = scale + 0x10;
        if (a_body->sprite->scale > 0xFF)
        {
            a_body->sprite->scale = 0x100;
            if (HERO_MODE_ACTIVE(hero_a->body.mode))
            {
                sprite_set_action(a_body, 0, -1, 0);
                ((struct HeroMirrorBits *)&a_body->sprite->mirror)->flip = 0;
                ((struct HeroSpriteBits *)&a_body->sprite->flags)->mode = 0;
            }
        }
    }

    rate = b_body->rate;
    lead_far = -((rate << 3) + rate) + 0x4000;
    lead_near = 0x4000 - rate * 6;
    near_edge = lead_near;
    end = rate * 10 + 0x4000;
    if (b_body->progress < end)
        ((struct HeroFlagBits *)&b_body->flags)->active = 0;

    if ((b_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, lead_far))
    {
        if ((gWorld->viewByte & 8) != 0)
            frames_dim(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b_body, near_edge, end))
    {
        set_body_part(b_body, 2, 0x18, 0, 0);
        if ((gSys.keys & 2) != 0)
        {
            body_set_pose(2, b_body, 0x2E, 0);
            obj_free_parts(b_body);
            world_mode_set_bit5();
            if (!world_mode_other_keys(2))
            {
                if ((gWorld->viewByte & 8) != 0)
                    frames_full(a_body, b_body, partner);
                else
                    frames_full(a_body, b_body, partner);
                display_flush();
            }
            b_body->timer = (b_body->timer & 0xFFF) | 0x2000;
        }
    }

    if ((b_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, end))
    {
        world_mode_set_bit5();
        b_body->timer = (b_body->timer & 0xFFF) | 0x1000;
        if ((gWorld->viewByte & 8) != 0)
            frames_full(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        display_flush();
        obj_free_parts(b_body);
        goto after_zero;
    }

    if (b_body->progress > end)
        goto after_zero;

    if ((gSys.keys & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_other_keys(2))
        goto after_zero;

    b_body->timer = (b_body->timer & 0xFFF) | 0x1000;
    if ((gWorld->viewByte & 8) != 0)
        frames_full(a_body, b_body, partner);
    else
        frames_full(a_body, b_body, partner);
    display_flush();
    obj_free_parts(b_body);
    body_set_pose(6, b_body, 0x2E, 0);

after_zero:
    {
        s32 tmode = b_body->timer >> 12;
        if (tmode != 0 && step_in_window(b_body, lead_near, end) && tmode > 1)
        {
            void (*fn)(struct HeroBody *);

            b_body->timer &= 0xFFF;
            fn = hero_b_remove_child_fx;
            owner->state = fn;
            fn(owner);
            return;
        }
    }

    if (step_reached(b_body, near_edge))
    {
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            sprite_set_action(b_body, 7, 0x2066, 0);
            ((struct HeroSpriteBits *)&b_body->sprite->flags)->mode = 0;
        }
        if (b_body->child != 0)
        {
            sprite_set_action(b_body->child, 7, 0x2095, 0);
            ((struct HeroSpriteBits *)&b_body->child->sprite->flags)->mode = 0;
        }
    }

    if ((b_body->flags & 0x20) != 0)
    {
        set_slot_value(0x11F, -1);
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            sprite_set_action(b_body, 10, 0x2066, 0);
            ((struct HeroSpriteBits *)&b_body->sprite->flags)->mode = 1;
        }
        if (b_body->child != 0)
        {
            sprite_set_action(b_body->child, 10, 0x2095, 0);
            ((struct HeroSpriteBits *)&b_body->child->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            place_targets(b_body, b_body->targetX / 0x100 + b_body->ofsX, b_body->targetY / 0x100 + b_body->ofsY, 0, -1);
            set_motion_speed_aux(b_body, 0, 0x100);
        }
        owner->state = hero_b_link_ready_objs;
    }
}

/*
 * State: hero B moves and carries its child object along. When the move is done the child is
 * released, both take pose 0xB, every active target in the object list that isn't excluded
 * (flags110 bit 5) is hit (with effect 0x6D4 where it shows one), and B starts a 32-step motion
 * for hero_pair_place_both_finish_adv_alt.
 */
void hero_b_link_ready_objs(struct HeroBody *owner)
{
    struct Hero *heroB = gWorld->heroB;
    struct HeroBody *bodyB = &heroB->body;
    s32 i;

    step_motion_scaled(bodyB);
    bodyB->child->posX = bodyB->posX;
    bodyB->child->posY = bodyB->posY;
    bodyB->child->posZ = bodyB->posZ;
    if ((bodyB->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x9B, -1);
        obj_release(bodyB->child);
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            sprite_set_action(bodyB, 0xB, 0x2066, 0);
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if (bodyB->child != 0)
        {
            sprite_set_action(bodyB->child, 0xB, 0x2095, 0);
            ((struct HeroSpriteBits *)&bodyB->child->sprite->flags)->mode = 0;
        }
        for (i = 0; i < 6; i++)
        {
            struct Hero *target = gWorld->objList[i];
            struct HeroBody *targetBody = &target->body;

            if ((targetBody->mode & 6) == 4)
            {
                if ((targetBody->data->flags110 & 0x20) == 0)
                {
                    ((struct HeroCcBits *)&bodyB->cc)->low = 0x1E;
                    bodyB->scale = 0xCC;
                    resolve_contact_action(bodyB, targetBody, 0, 0, gRoom149Layer1 + 0x20D);
                    bodyB->count = bodyB->count + 1;
                    if (targetBody->data->displayTimer > 0 || (targetBody->data->flags111 & 2) != 0)
                    {
                        s32 fxX = targetBody->targetX / 0x100 + targetBody->ofsX;
                        s32 fxY = targetBody->targetY / 0x100 + targetBody->ofsY;

                        effect_spawn_at(0x6D4, fxX, fxY, 0, targetBody);
                    }
                }
            }
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            /* progress runs to 0x4000 in 0x20 steps */
            bodyB->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x20);
            bodyB->progress = 0;
            /* clears HERO_FLAG_PROGRESS_DONE */
            ((struct HeroFlagBits *)&bodyB->flags)->active = 0;
        }
        owner->state = hero_pair_place_both_finish_adv_alt;
    }
}

/* Advances hero B's motion; once it is done, sends both heroes back to their
   home targets, puts them in their idle pose facing along their span and
   hands each one over to the finish-rebuild state. */
void hero_pair_place_both_finish_adv_alt(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            place_targets(body_a, body_a->data->targetX / 0x100, body_a->data->targetY / 0x100,
                body_a->data->targetH / 0x100, -1);
            set_motion_start(body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->data->pose == -1)
                sprite_set_action(body_a, 0, 0x2002, 0);
            else
                sprite_set_action(body_a, 0, 0x204F, 0);
            {
                struct HeroSprite *sprite = body_a->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &body_a->span;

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
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, body_b->data->targetX / 0x100, body_b->data->targetY / 0x100,
                body_b->data->targetH / 0x100, -1);
            set_motion_start(body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->pose == -1)
                sprite_set_action(body_b, 0, 0x2002, 0);
            else
                sprite_set_action(body_b, 0, 0x204F, 0);
            {
                struct HeroSprite *sprite = body_b->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &body_b->span;

                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = NULL;
            enter_finish_rebuild(body_b);
        }
    }
}
