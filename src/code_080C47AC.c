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

/* A walk's X range in pixels, as place_targets packs it into the body at 0x84. */
struct HeroSpan
{
    s16 a; /* start X (where the body was) */
    s16 b; /* target X */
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
    u8 flags111;
    u8 filler112[0x114 - 0x112];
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
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x75 - 0x70];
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
    u16 height;
    u8 filler94[0xAC - 0x94];
    s16 step;
    u16 timer;
    s16 jitterX;
    s16 jitterY;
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
    u8 filler0[0x08];
    struct HeroBody body;
};

struct HeroNode
{
    struct HeroNode *next;
    u8 filler4[0x08 - 0x04];
    struct HeroSprite *sprite;
};

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 filler0B;
    u8 flagsC;
    u8 filler0D;
    u8 byte0E;
    u8 filler0F[0x70 - 0x0F];
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroNode *nodes;
};

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.timer bits 0-11 count how often the current move has repeated; the upper bits are flags. */
#define HERO_TIMER_COUNT_MASK 0xFFF

extern struct World *gWorld;
extern u8 gSys[];
/* (x, y) jitter of hero A for the first repeats, indexed by the repeat count. */
extern s8 gJitterTable1[];
/* Box for the later repeats' random jitter: two corners (x0, y0, x1, y1). */
extern s8 gJitterRange1[];

u32 mt19937_next(void);
u32 rand_below(u32 range, u32 rnd);
void hero_a_step_window_c491c(struct HeroBody *body);
void hero_a_jitter_step_5ca4(struct HeroBody *body);
void hero_pair_place_and_finish_alt3(struct HeroBody *body);
void step_motion(struct HeroBody *body);
void set_slot_value(u32 id, s32 value);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void set_motion_start(struct HeroBody *body, u32 speed);
void enter_finish_rebuild(struct HeroBody *body);
u32 find_frame_entry(struct HeroBody *obj, u32 index);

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

struct SysKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
};

static inline void world_mode_set_bit4(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 1;
}

static inline u32 world_mode_bit3(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~1) != 0;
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

/* Window frame values for the three body chains, layer 3 for every listed sprite. */
static inline void frames_win(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->next;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->next;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->next;
    }
    p = (struct HeroBody *)gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 3;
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
    p = (struct HeroBody *)gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->link;
    }
}

/* Spawns effect 0x2FE6 at hero A and sends hero A jumping (speed 0x600, pose 0x2034) to just beside and
   below the partner's top; the jump's height is the partner's top height plus 0x90 / (h * h / 0x40 + 12).
   Clears hero A's flag bits above the repeat count, then goes on to hero_a_step_window_c491c. */
void hero_a_place_on_partner_offset(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->partner;
    s32 height;

    effect_spawn_at(0x2FE6, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100 + 8, body_a);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        place_targets(body_a,
                      (partner->targetX / 0x100) + partner->ofsX - 10,
                      (partner->targetY / 0x100) + partner->ofsY + 3,
                      (partner->targetZ / 0x100) + partner->ofsZ - 0x15,
                      -1);
        /* the partner's own top: its offset when it is its data's main body, else its frame's */
        if (partner == (struct HeroBody *)((u8 *)partner->data + 8))
        {
            height = partner->ofsZ;
        }
        else
        {
            find_frame_entry(partner, 0);
            height = partner->unk47;
        }
        height += partner->targetZ / 0x100;
        height += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x90, (height * height) / 0x40 + 0xc);
        body_a->height = height;
        set_motion_offsets(body_a, 0x600);
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action(body_a, 4, 0x2034, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    body_a->timer &= HERO_TIMER_COUNT_MASK;
    body->state = hero_a_step_window_c491c;
}

void set_body_part(struct HeroBody *body, u32 kind, s32 x, s32 y, s32 arg5);
void body_set_pose(u32 kind, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
s32 resolve_contact_action(struct HeroBody *body, struct HeroBody *partner, u32 a, u32 b, u32 cb);
void obj_slot_update(struct HeroBody *obj);
void hero_a_step_pose_c5054(struct HeroBody *body);
void hero_a_active_fx_anim_ready_b(struct HeroBody *body);

/* Reset the contact bits and scale, then start the contact action on the partner. */
static inline s32 link_partner(struct HeroBody *a, struct HeroBody *partner, u32 cb)
{
    ((struct HeroCcBits *)&a->cc)->low = 0;
    a->scale = 0x100;
    return resolve_contact_action(a, partner, 0, 0, cb);
}

/* Hero A steps through the timing window: frames and poses change at the window marks,
   the A key in the window sets a pose, a window hit links the partner and spawns an effect,
   then the sprite's end flag moves the hero to its next state. */
void hero_a_step_window_c491c(struct HeroBody *body)
{
    struct Hero *heroAObj;
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead10;
    s32 lead6;
    u32 cb;
    s32 link;

    heroAObj = gWorld->heroA;
    heroA = &heroAObj->body;
    heroB = &gWorld->heroB->body;
    partner = body->partner;
    end = 0x4000;
    full = 0x4000;
    step_motion(heroA);
    rate = heroA->rate;
    lead10 = end - (((rate << 2) + rate) << 1);
    lead6 = end - (((rate << 1) + rate) << 1);
    end += rate << 2;

    if (heroA->progress < end)
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;

    if ((heroA->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, lead10))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_win(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, lead6, end))
    {
        set_body_part(heroA, 1, 0x18, 0, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(2, heroA, 0x14, -0x14);
            obj_free_parts(heroA);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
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

    if (step_reached(heroA, end))
    {
        world_mode_set_bit4();
        heroA->timer = (heroA->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        display_flush();
        obj_free_parts(heroA);
        goto after_zero;
    }

    if (heroA->progress > end)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 1) == 0)
    {
        if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    heroA->timer = (heroA->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(heroA, heroB, partner);
    else
        frames_full(heroA, heroB, partner);
    display_flush();
    obj_free_parts(heroA);
    body_set_pose(6, heroA, 0x14, -0x14);

after_zero:
    {
        s32 tmode = heroA->timer >> 12;

        if (tmode != 0 && step_in_window(heroA, full, end))
        {
            if (tmode > 1)
            {
                cb = 0x0403038B;
                link = link_partner(heroA, partner, cb);
            }
            else
            {
                cb = 0x0403028B;
                link = link_partner(heroA, partner, cb);
            }
            heroA->count++;
            if (!(cb & 0x10000) && link == 1)
            {
                obj_slot_update(heroA);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E7A, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, partner);
            else
                effect_spawn_at(0x6F7, heroA->posX / 0x100 + 4, heroA->posY / 0x100, heroA->posZ / 0x100 + 0x14, partner);
            heroA->timer &= 0xFFF;
            ((struct HeroFlagBits *)&heroA->flags)->active = 1;
        }
    }

    if ((heroA->sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            sprite_set_action(heroA, 5, 0x2034, 0);
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
        }
        heroA->timer &= 0xFFF;
        body->state = hero_a_step_pose_c5054;
    }
}

/* Hero A step with pose: the marks of the step set the window for hero A's pose on the A key, then
   at the end of the step it links the partner, sets hero A's pose and place targets, and hands
   over to hero_a_active_fx_anim_ready_b. */
void hero_a_step_pose_c5054(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead10;
    s32 lead6;
    u32 linkCb;
    s32 linked;

    hero_a = gWorld->heroA;
    heroA = &hero_a->body;
    heroB = &gWorld->heroB->body;
    partner = body->partner;
    stepEnd = 0x4000;
    stepStart = 0x4000;
    step_motion(heroA);
    rate = heroA->rate;
    lead10 = stepEnd - (((rate << 2) + rate) << 1);
    lead6 = stepEnd - (((rate << 1) + rate) << 1);
    stepEnd += rate << 2;

    if (heroA->progress < stepEnd)
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;

    if ((heroA->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, lead10))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_win(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, lead6, stepEnd))
    {
        set_body_part(heroA, 1, 0x18, 0, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(2, heroA, 0x14, -0x14);
            obj_free_parts(heroA);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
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
        world_mode_set_bit4();
        heroA->timer = (heroA->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        display_flush();
        obj_free_parts(heroA);
        goto after_zero;
    }

    if (heroA->progress > stepEnd)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 1) == 0)
    {
        if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    heroA->timer = (heroA->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(heroA, heroB, partner);
    else
        frames_full(heroA, heroB, partner);
    display_flush();
    obj_free_parts(heroA);
    body_set_pose(6, heroA, 0x14, -0x14);

after_zero:
    {
        s32 tmode = heroA->timer >> 12;

        if (tmode != 0 && step_in_window(heroA, stepStart, stepEnd))
        {
            if (tmode > 1)
            {
                linkCb = 0x0403038B;
                linked = link_partner(heroA, partner, linkCb);
            }
            else
            {
                linkCb = 0x0403028B;
                linked = link_partner(heroA, partner, linkCb);
            }
            heroA->count++;
            if (!(linkCb & 0x10000) && linked == 1)
            {
                obj_slot_update(heroA);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E7A, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, partner);
            else
                effect_spawn_at(0x6F7, heroA->posX / 0x100 + 4, heroA->posY / 0x100, heroA->posZ / 0x100 + 0x14, partner);
            heroA->timer &= 0xFFF;
            ((struct HeroFlagBits *)&heroA->flags)->active = 1;
        }
    }

    if (step_reached(heroA, 0x4000))
        set_slot_value(0x55, -1);

    if ((heroA->flags & 0x20) != 0)
    {
        set_slot_value(0x63, -1);
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            sprite_set_action(heroA, 5, 0x2034, 0);
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            struct HeroData *data = heroA->data;

            place_targets(heroA, data->targetX / 0x100 + 9, data->targetY / 0x100 + 0x10, data->targetH / 0x100, -1);
            heroA->height = heroA->targetZ / 0x100 + 0x20;
            set_motion_offsets(heroA, 0x400);
        }
        body->state = hero_a_active_fx_anim_ready_b;
    }
}

/* Attack step: runs hero A's motion; once it has arrived, plays sound 0x2E, spawns effect 0x1E at
 * hero A, starts its action 7 (art 0x2034) if it can still act, and moves on to
 * hero_pair_place_and_finish_alt3. */
void hero_a_active_fx_anim_ready_b(struct HeroBody *body)
{
    struct Hero *hero = gWorld->heroA;
    struct HeroBody *body_a = &hero->body;
    s32 x;
    s32 y;
    s32 z;

    step_motion(body_a);
    if ((hero->body.flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        x = body_a->posX / 0x100;
        y = body_a->posY / 0x100;
        z = body_a->posZ / 0x100;
        effect_spawn_at(0x1E, x, y, z, body_a);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action(body_a, 7, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_pair_place_and_finish_alt3;
    }
}

/*
 * State handler: once hero A's sprite animation has finished, send both heroes (A first,
 * then B) walking back to the home positions stored in their HeroData at speed 0x400.
 * Each hero on the field gets the walk action (0x204F if it has a pose, else 0x2002),
 * faces the way it walks, and then hands over to the finish-rebuild state.
 */
void hero_pair_place_and_finish_alt3(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroData *home;
    struct HeroSprite *sprite;
    struct HeroSpan *walk;
    s32 face_left;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags & 8) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            home = body_a->data;
            x = home->targetX / 0x100;
            y = home->targetY / 0x100;
            h = home->targetH / 0x100;
            place_targets(body_a, x, y, h, -1);
            set_motion_start(body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action(body_a, 0, 0x2002, 0);
            else
                sprite_set_action(body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            face_left = 0;
            walk = &body_a->span;
            if (walk->a >= walk->b)
                face_left = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = face_left;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild(body_a);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            home = body_b->data;
            x = home->targetX / 0x100;
            y = home->targetY / 0x100;
            h = home->targetH / 0x100;
            place_targets(body_b, x, y, h, -1);
            set_motion_start(body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action(body_b, 0, 0x2002, 0);
            else
                sprite_set_action(body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            face_left = 0;
            walk = &body_b->span;
            if (walk->a >= walk->b)
                face_left = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = face_left;
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = 0;
            enter_finish_rebuild(body_b);
        }
    }
}

/* Gives hero A its jitter for this repeat (from gJitterTable1 for the first four, random within
   gJitterRange1 after that), spawns effect 0x2FE6 at hero A, moves hero A to just beside and below
   the partner's top and gives it pose 0x2034, then goes on to hero_a_jitter_step_5ca4. */
void hero_a_jitter_place_near_partner(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->partner;
    s32 repeat;
    s32 jitter_x;
    s32 jitter_y;

    repeat = body_a->timer & HERO_TIMER_COUNT_MASK;
    if (repeat <= 3)
    {
        hero_a->body.jitterX = gJitterTable1[repeat * 2];
        hero_a->body.jitterY = gJitterTable1[(body_a->timer & HERO_TIMER_COUNT_MASK) * 2 + 1];
    }
    else
    {
        s8 *box = gJitterRange1;

        if (box[0] < box[2])
            jitter_x = box[0] + rand_below(box[2] - box[0], mt19937_next());
        else
            jitter_x = box[2] + rand_below(box[0] - box[2], mt19937_next());
        hero_a->body.jitterX = jitter_x;

        if (box[1] < box[3])
            jitter_y = box[1] + rand_below(box[3] - box[1], mt19937_next());
        else
            jitter_y = box[3] + rand_below(box[1] - box[3], mt19937_next());
        body_a->jitterY = jitter_y;
    }
    effect_spawn_at(0x2FE6, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100 + 8, body_a);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        place_targets(body_a,
                      (partner->targetX / 0x100) + partner->ofsX - 10,
                      (partner->targetY / 0x100) + partner->ofsY + 3,
                      (partner->targetZ / 0x100) + partner->ofsZ - 0x15,
                      -1);
        set_motion_start(body_a, 0x600);
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action(body_a, 4, 0x2034, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    body_a->timer = body_a->timer & HERO_TIMER_COUNT_MASK;
    body->state = hero_a_jitter_step_5ca4;
}

void hero_a_jitter_link_partner(struct HeroBody *body);
void hero_pair_timer_pose_6344(struct HeroBody *body);
/* Hero A's jitter step: its progress advances, and inside the jittered window (stepLo..stepEnd) the
   keys set the top nibble of its timer, a pending command (low 12 bits kept). A pending command with a
   high enough value links it to its partner (hero_a_jitter_link_partner); otherwise the step ends and
   the hero switches to the timer pose state. */
void hero_a_jitter_step_5ca4(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 stepEnd;
    s32 stepMid;
    s32 rate;
    s32 leadStep;
    s32 stepLo;
    void (*fn)(struct HeroBody *);

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    stepEnd = 0x4000;
    stepMid = 0x4000;
    step_motion(body_a);
    rate = body_a->rate;
    leadStep = stepEnd - (((rate << 2) + rate) << 1);
    stepLo = body_a->jitterX * rate + stepEnd;
    stepEnd += body_a->jitterY * rate;

    if (body_a->progress < stepEnd)
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;

    if ((body_a->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, leadStep))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_win(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, stepLo, stepEnd))
    {
        set_body_part(body_a, 1, 0, 0x14, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(2, body_a, 0x14, -0x14);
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

    if (step_reached(body_a, stepEnd))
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

    if (body_a->progress > stepEnd)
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
    body_set_pose(6, body_a, 0x14, -0x14);

after_zero:
    {
        s32 timerMode = body_a->timer >> 12;
        if (timerMode != 0 && step_in_window(body_a, stepMid, stepEnd) && timerMode > 1)
        {
            body_a->timer &= 0xFFF;
            fn = hero_a_jitter_link_partner;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((body_a->sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action(body_a, 5, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body_a->timer &= 0xFFF;
        body->state = hero_pair_timer_pose_6344;
    }
}
