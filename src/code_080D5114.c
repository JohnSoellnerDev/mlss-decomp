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
    struct HeroBody *next; /* next entry when listed in World.layerList */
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
    s8 ofsZ;
    u8 filler0C6[0xCA - 0xC6];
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

extern struct World *gWorld;
extern struct KeyPad gSys;

void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void step_motion(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
u32 find_frame_entry(struct HeroBody *obj, u32 index);
void hero_b_fx_place_tracked(struct HeroBody *body);
void hero_b_link_partner_after_a(struct HeroBody *body);

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

struct HeroWorldModeBits
{
    u8 lo2 : 2;
    u8 m2 : 2;
    u8 mode : 2;
    u8 hi2 : 2;
} __attribute__((packed));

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

/* Window frame values for the three body chains, layer 4 for every listed sprite. */
static inline void frames_win(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->speed = 0x4C;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->speed = 0x4C;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->speed = 0x4C;
        p = p->child;
    }
    p = (struct HeroBody *)gWorld->layerList;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->layer = 4;
        p = p->next;
    }
}

/* Full frame values for the three body chains, layer 0x10 for every listed sprite. */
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
        p = p->next;
    }
}

/* Hero B moves in its window: its child follows its position and the step's progress advances. The B
   key sets the top nibble of its timer (a pending command, low 12 bits kept), and a pending command
   above 1 hands over to hero_b_fx_place_tracked. While hero B is below hero A's height its sprite scale
   follows the height gap. Once its step flag (0x20) is set, the sprites take their actions, hero B is
   placed at the partner's target, and it moves on to hero_b_link_partner_after_a. */
void hero_b_window_d5114(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    struct HeroBody *child;
    s32 stepEnd;
    s32 rate;
    s32 leadStep;
    s32 windowLo;
    s32 windowMid;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    s32 height;
    void (*fn)(struct HeroBody *);

    body_a = &gWorld->heroA->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    stepEnd = 0x4000;
    step_motion(body_b);
    child = body_b->child;
    child->posX = body_b->posX;
    child->posY = body_b->posY;
    child->posZ = body_b->posZ;
    rate = body_b->rate;
    leadStep = stepEnd - (rate << 3);
    windowLo = stepEnd - (rate << 2);
    windowMid = stepEnd - (rate << 2);
    stepEnd += rate << 3;

    if (body_b->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }

    if ((body_b->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, leadStep))
    {
        if ((gWorld->viewByte & 8) != 0)
            frames_win(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, windowLo, stepEnd))
    {
        set_body_part(body_b, 2, 0x18, 0, 0);
        if ((gSys.keys & 2) != 0)
        {
            body_set_pose(1, body_b, 0x2E, 0);
            obj_free_parts(body_b);
            world_mode_or2();
            if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) == 0)
            {
                if ((gWorld->viewByte & 8) != 0)
                    frames_full(body_a, body_b, partner);
                else
                    frames_full(body_a, body_b, partner);
                display_flush();
            }
            body_b->timer = (body_b->timer & 0xFFF) | 0x2000;
        }
    }

    if ((body_b->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, stepEnd))
    {
        world_mode_or2();
        body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
        if ((gWorld->viewByte & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_b);
        goto after_zero;
    }

    if (body_b->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys & 3) == 0)
        goto after_zero;

    world_mode_or2();
    if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) != 0)
        goto after_zero;

    body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
    if ((gWorld->viewByte & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts(body_b);
    body_set_pose(6, body_b, 0x2E, 0);

after_zero:
    {
        s32 timerMode = body_b->timer >> 12;
        if (timerMode != 0 && step_in_window(body_b, windowMid, stepEnd) && timerMode > 1)
        {
            body_b->timer &= 0xFFF;
            fn = hero_b_fx_place_tracked;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if (body_b->posZ < body_b->targetZ && body_b->posZ < body_a->posZ + (body_a->ofsZ << 8))
    {
        if (body_a->sprite->scale == 0x100)
        {
            if (HERO_MODE_ACTIVE(body_b->mode))
            {
                sprite_set_action(body_b, 3, 0x2066, 0);
                ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
            }
            if (body_b->child != 0)
            {
                sprite_set_action(body_b->child, 3, 0x2095, 0);
                ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 0;
            }
            if (HERO_MODE_ACTIVE(body_a->mode))
            {
                sprite_set_action(body_a, 0, 0x2037, 0);
                ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
            }
        }
        body_a->sprite->scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(body_b->posZ, body_a->posZ / 0x100 + body_a->ofsZ);
    }

    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 4, 0x2066, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if (body_b->child != 0)
        {
            sprite_set_action(body_b->child, 4, 0x2095, 0);
            ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 0;
        }
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 1;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            targetX = partner->targetX / 0x100 + partner->ofsX - 0x10;
            targetY = partner->targetY / 0x100 + partner->ofsY;
            targetZ = partner->targetZ / 0x100 + partner->ofsZ;
            place_targets(body_b, targetX, targetY, targetZ, -1);
            if ((u8 *)partner == (u8 *)partner->data + 8)
            {
                height = partner->ofsZ;
            }
            else
            {
                find_frame_entry(partner, 0);
                height = partner->unk47;
            }
            height += partner->targetZ / 0x100;
            height += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x400, height * height / 0x40 + 0x20);
            body_b->height = height;
            set_motion_offsets(body_b, 0x500);
        }
        body->state = hero_b_link_partner_after_a;
    }
}
