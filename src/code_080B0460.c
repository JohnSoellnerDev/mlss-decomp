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
    u8 kind;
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
    u8 fillerE4[0xEC - 0xE4];
    s16 pose;
    u8 fillerEE[0xF6 - 0xEE];
    s16 unkF6;
    u8 fillerF8[0x111 - 0xF8];
    u8 flags111;
    u8 filler112[0x114 - 0x112];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags;
};

struct HeroBody
{
    struct HeroBody *link; /* next entry when listed in World.sprites */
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
    u8 filler54[0x75 - 0x54];
    u8 order;
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    s16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    s16 spanA;
    s16 spanB;
    u8 filler88[0x92 - 0x88];
    s16 height;
    s32 ratioLo;
    s32 ratioHi;
    u8 filler9C[0xAC - 0x9C];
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
};

struct HeroMirrorBits
{
    u8 unk0 : 6;
    u8 mirror : 1;
    u8 unk7 : 1;
};

/* An entry of World.sprites */
struct HeroSpriteLink
{
    struct HeroSpriteLink *next;
    u8 filler4[0x08 - 0x04];
    struct HeroSprite *sprite;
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
    struct HeroSpriteLink *sprites;
};

extern struct World *gWorld;

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

struct HeroDataFlagBits
{
    u8 unk0 : 1;
    u8 partnerLinked : 1;
    u8 unk2 : 6;
};

struct HeroFlagBits
{
    u8 unk0 : 5;
    u8 active : 1;
    u8 unk6 : 2;
};

struct CcBits
{
    u8 lo7 : 7;
    u8 top : 1;
};

extern u8 gSys[];

struct HeroKeys3E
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

s32 resolve_contact_action(struct HeroBody *a, struct HeroBody *b, s32 x, s32 y, u32 code);
void obj_release(struct HeroBody *obj);
void obj_slot_update(struct HeroBody *body);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void hero_b_steps(struct HeroBody *body);
void hero_b_set_take_target_state(struct HeroBody *body);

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
    p = (struct HeroBody *)gWorld->sprites;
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
    p = (struct HeroBody *)gWorld->sprites;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->link;
    }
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

static inline void world_mode_set_bit4(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 1;
}

/* Bits 2-3 of the world's mode byte other than those in key are set. */
static inline u32 world_mode_other_keys(u32 key)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~key) != 0;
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
    p = (struct HeroBody *)gWorld->sprites;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 4;
        p = p->link;
    }
}

void set_slot_value(u32 id, s32 value);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void set_motion_start(struct HeroBody *body, u32 speed);
void enter_finish_rebuild(struct HeroBody *body);
void step_motion(struct HeroBody *body);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct HeroBody *owner);

void hero_b_step_threshold_b05dc(struct HeroBody *body);
void hero_b_wait_ratio_then_fx(struct HeroBody *body);
void pair_end_place_both_a(struct HeroBody *body);
void hero_b_step_reach_13a4(struct HeroBody *body);

/* Body state: once hero A's sprite animation is done (sprite flag 8), put both heroes into
 * action 5, set B 0xA to the right of and 6 above A with A's draw order, and send B quickly
 * (speed 0x600) to its partner (0x18 to the left, 12 below its offset Z); then go on with
 * hero_b_step_threshold_b05dc. */
void hero_b_to_partner_fast(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = world->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    s32 x;
    s32 y;
    s32 z;

    if ((body_a->sprite->flags & 8) != 0)
    {
        set_slot_value(0xA7, -1);
        if (body_a->next->sprite->kind != 3)
            sprite_set_action(body_a->next, 3, 0, 0);
        body_b->order = body_a->order;
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action(body_a, 5, 0x2032, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action(body_b, 5, 0x2061, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        /* positions are 24.8 fixed point */
        body_b->posX = body_a->targetX + 0xA00;
        body_b->targetX = body_b->posX;
        body_b->posY = body_a->targetY;
        body_b->targetY = body_b->posY;
        body_b->posZ = body_a->targetZ + 0x600;
        body_b->targetZ = body_b->posZ;
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = partner->targetX / 0x100 + partner->ofsX - 0x18;
            y = partner->targetY / 0x100 + partner->ofsY;
            z = partner->targetZ / 0x100 + partner->ofsZ - 0xC;
            place_targets(body_b, x, y, z, -1);
            set_motion_start(body_b, 0x600);
        }
        body_b->timer = body_b->timer & 0xFFF;
        body->state = hero_b_step_threshold_b05dc;
    }
}

// Hero B's step threshold: B moves on along its step. Near the end (lead8, lead6) it frames the
// pair and shows the cursor tiles, and while B is in the lead6 window pressing A ends the pose
// (action 2) and sets the timer to 0x2000. At the end of the step, or when the pose is finished
// by a button press, the timer goes to 0x1000 and B's action 6 plays. If the timer is 2 after
// that, hero A's next object is released, B's contact is resolved and its effect spawns, and B
// goes on to hero_b_steps. Otherwise the same work runs with the other contact action and goes
// on to hero_b_set_take_target_state.
void hero_b_step_threshold_b05dc(struct HeroBody *body)
{
    struct Hero *heroA;
    struct HeroBody *body_a;
    struct Hero *heroB;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead8;
    s32 lead6;
    s32 link;
    s32 x;
    s32 y;
    s32 z;

    heroA = gWorld->heroA;
    body_a = &heroA->body;
    heroB = gWorld->heroB;
    body_b = &heroB->body;
    partner = body->partner;
    end = 0x4000;
    full = 0x4000;
    step_motion(body_b);
    rate = heroB->body.rate;
    lead8 = end - (rate << 3);
    lead6 = end - (((rate << 1) + rate) << 1);

    if (body_b->progress < end)
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;

    if ((body_b->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, lead8))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_soft(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, lead6, end))
    {
        set_body_part(body_b, 2, 0x18, 0, 0);
        if ((((struct HeroKeys3E *)gSys)->keys & 2) != 0)
        {
            body_set_pose(2, body_b, 0x2E, 0);
            obj_free_parts(body_b);
            world_mode_set_bit5();
            if (!world_mode_bit2_or_more())
            {
                if ((gWorld->flagsC & 8) != 0)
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

    if (step_reached(body_b, end))
    {
        world_mode_set_bit5();
        body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_b);
        goto after_zero;
    }

    if (body_b->progress > end)
        goto after_zero;

    if ((((struct HeroKeys3E *)gSys)->keys & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2_or_more())
        goto after_zero;

    body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts(body_b);
    body_set_pose(6, body_b, 0x2E, 0);

after_zero:
    {
        s32 tmode = body_b->timer >> 12;

        if (tmode != 0 && step_in_window(body_b, full, end) && tmode == 2)
        {
            obj_release(body_a->next);
            if (HERO_MODE_ACTIVE(body_b->mode))
            {
                sprite_set_action(body_b, 0xD, 0x2061, 0);
                ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
            }
            ((struct HeroDataFlagBits *)&partner->data->flags111)->partnerLinked = 1;
            ((struct CcBits *)&body_b->cc)->lo7 = 0;
            body_b->scale = 0x100;
            resolve_contact_action(body_b, partner, 0, 0, 0x040317A8);
            body_b->count++;
            if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
            {
                x = partner->targetX / 0x100 + partner->ofsX;
                y = partner->targetY / 0x100 + partner->ofsY;
                z = partner->targetZ / 0x100;
                z += partner->ofsZ;
                effect_spawn_at(0x2E47, x, y, z, partner);
            }
            if (HERO_MODE_ACTIVE(body->mode))
                body->state = hero_b_steps;
            return;
        }
    }

    if ((body_b->flags & 0x20) == 0)
        return;
    set_slot_value(0x63, -1);
    obj_release(body_a->next);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action(body_b, 6, 0x2061, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    ((struct CcBits *)&body_b->cc)->lo7 = 0;
    body_b->scale = 0x100;
    link = resolve_contact_action(body_b, partner, 0, 0, 0x040216A8);
    body_b->count++;
    if (link == 1)
    {
        obj_slot_update(body_b);
        return;
    }
    if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
    {
        x = partner->targetX / 0x100 + partner->ofsX;
        y = partner->targetY / 0x100 + partner->ofsY;
        z = partner->targetZ / 0x100;
        z += partner->ofsZ;
        effect_spawn_at(0x70B, x, y, z, partner);
    }
    if (HERO_MODE_ACTIVE(body->mode))
        body->state = hero_b_set_take_target_state;
}

/* Body state: once hero B's animation ends, plays sound 0x2B and (if B is active, mode 2 or 4)
 * sends B in an arc 0x10 above its target to 0x3C px left of its target plus offsets, on the
 * ground (speed 0x600), and starts B's action 5 (art 0x2000, or 0x204D when B has a pose).
 * Then goes on with hero_b_wait_ratio_then_fx. */
void hero_b_take_target_pose(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    s32 x;
    s32 y;

    if ((body_b->sprite->flags & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = body_b->targetX / 0x100 + body_b->ofsX - 0x3C;
            y = body_b->targetY / 0x100 + body_b->ofsY;
            place_targets(body_b, x, y, 0, -1);
            body_b->height = body_b->targetZ / 0x100 + 0x10;
            set_motion_offsets(body_b, 0x600);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->pose == -1)
                sprite_set_action(body_b, 5, 0x2000, 0);
            else
                sprite_set_action(body_b, 5, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_wait_ratio_then_fx;
    }
}

/* Body state: steps hero B's motion. When the threshold (ratioHi << 14) / ratioLo lies between B's
 * step and progress, B (in mode 2 or 4) switches to action 6. Once B's motion sets flag 0x20, sets
 * slot 0x2E, puts B into action 8, spawns effect 0x1E at B's position and goes on with
 * pair_end_place_both_a. */
void hero_b_wait_ratio_then_fx(struct HeroBody *body)
{
    register struct Hero *hero_b asm("r5");
    struct HeroBody *body_b;
    s32 inRange;
    register s32 ratio asm("r2");
    s32 progress;
    s32 ratioLo;
    s32 ratioHi;

    hero_b = gWorld->heroB;
    body_b = &hero_b->body;
    step_motion(body_b);
    ratioLo = hero_b->body.ratioLo;
    ratioHi = hero_b->body.ratioHi;
    ratio = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ratioHi << 14, ratioLo);
    if (hero_b->body.step <= ratio)
    {
        register s16 *progressPtr asm("r0") = &hero_b->body.progress;

        progress = *progressPtr;
        inRange = 1;
        if (progress >= ratio)
            goto in_range_done;
    }
    inRange = 0;
in_range_done:
    if (inRange)
    {
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->pose == -1)
            {
                sprite_set_action(body_b, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action(body_b, 6, 0x204D, 0);
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
    }
    if (body_b->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->pose == -1)
            {
                sprite_set_action(body_b, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action(body_b, 8, 0x204D, 0);
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        /* positions are 24.8 fixed point */
        effect_spawn_at(0x1E, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
        body->state = pair_end_place_both_a;
    }
}

/*
 * Hero pair state: once hero B's sprite has finished its animation (sprite flag 8), clears slot
 * 0x53 and, for hero B and then hero A (each only in mode 2 or 4), sends the hero to its data's
 * target position (8.8 fixed point, speed 0x400), sets the standing action (0x2002, or 0x204F when
 * it has a pose), faces it along its span, clears its sprite mode and hands it to
 * enter_finish_rebuild.
 */
void pair_end_place_both_a(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = world->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    s16 *span;
    s32 mirror;

    if ((body_b->sprite->flags & 8) != 0)
    {
        set_slot_value(0x53, -1);

        /* hero B */
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            data = body_b->data;
            place_targets(body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->pose == -1)
                sprite_set_action(body_b, 0, 0x2002, 0);
            else
                sprite_set_action(body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            mirror = 0;
            span = &body_b->spanA;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirrorFlags)->mirror = mirror;
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = 0;
            enter_finish_rebuild(body_b);
        }

        /* hero A */
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            data = body_a->data;
            place_targets(body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->data->pose == -1)
                sprite_set_action(body_a, 0, 0x2002, 0);
            else
                sprite_set_action(body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            mirror = 0;
            span = &body_a->spanA;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirrorFlags)->mirror = mirror;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild(body_a);
        }
    }
}

/* Once hero B's animation is done: hero B jumps to 0x20 pixels beside hero A and hero A jumps onto
   hero B's head (0x18 above it), each only while still in play; hero B then plays action 1 and the
   state goes on to hero_b_step_reach_13a4. */
void hero_pair_place_b_beside_a(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *heroA = world->heroA;
    struct HeroBody *bodyA = &heroA->body;
    struct Hero *heroB = world->heroB;
    struct HeroBody *bodyB = &heroB->body;

    if ((bodyB->sprite->flags & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        if ((heroB->body.mode & 6) == 2 || (heroB->body.mode & 6) == 4)
        {
            place_targets(bodyB, bodyA->targetX / 0x100 + heroA->body.ofsX + 0x20,
                          bodyA->targetY / 0x100 + heroA->body.ofsY, 0, -1);
            heroB->body.height = bodyB->targetZ / 0x100 + 0x20;
            set_motion_offsets(bodyB, 0x399);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            u16 arcHeight;

            place_targets(bodyA, bodyB->targetX / 0x100 + bodyB->ofsX,
                          bodyB->targetY / 0x100 + bodyB->ofsY, bodyB->targetZ / 0x100 + 0x18, -1);
            arcHeight = 0x20;
            bodyA->height = arcHeight;
            set_motion_offsets(bodyA, 0x600);
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            sprite_set_action(bodyB, 1, 0x2061, 0);
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 1;
        }
        bodyB->timer = bodyB->timer & 0xFFF;
        body->state = hero_b_step_reach_13a4;
    }
}

void obj_stop(struct HeroBody *obj);
void hero_a_start_anim_2032(struct HeroBody *body);
/* Hero B's step, while the mode bits 6-7 are set: the step ends at ratioHi * 0x4000 / ratioLo, and inside
   the window before that end the A/B keys (both 0xFF000001 and 3) set hero B's timing (mode 2) and the
   pose of hero A. Once hero B's flag 0x20 is set, both heroes' targets are placed, their animations
   started and both bodies go on in enter_finish_rebuild. */
void hero_b_step_reach_13a4(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct Hero *hero_b;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 step_end;
    s32 window_lo;
    s32 rate;
    s32 lead4;
    s32 window_lo2;

    body_a = &gWorld->heroA->body;
    hero_b = gWorld->heroB;
    body_b = &hero_b->body;
    partner = body->partner;
    window_lo = 0x4000;
    window_lo2 = 0x4000;
    step_end = 0x4000;
    step_motion(body_b);
    if ((gWorld->modeByte & 0xC0) != 0)
    {
        step_end = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(hero_b->body.ratioHi << 14, hero_b->body.ratioLo);
        rate = hero_b->body.rate;
        lead4 = step_end - (rate << 2);
        window_lo = step_end - (rate << 1);
        window_lo2 = window_lo;
        step_end += ((rate << 1) + rate) << 1;

        if (body_b->progress < step_end)
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;

        if ((body_b->timer >> 12) != 0)
            goto after_zero;

        if (step_reached(body_b, lead4))
        {
            if ((gWorld->flagsC & 8) != 0)
                frames_dim(body_a, body_b, partner);
            else
                frames_full(body_a, body_b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(body_b, window_lo, step_end))
        {
            set_body_part(body_a, 0xFF000001, 8, -0x28, 0);
            if ((((struct HeroKeys3E *)gSys)->keys & 1) != 0)
            {
                body_set_pose(7, body_a, 8, -0x28);
                obj_free_parts(body_a);
                world_mode_set_bit4();
                if (!world_mode_other_keys(1))
                {
                    if ((gWorld->flagsC & 8) != 0)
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

        if (step_reached(body_b, step_end))
        {
            world_mode_set_bit4();
            body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
            if ((gWorld->flagsC & 8) != 0)
                frames_full(body_a, body_b, partner);
            else
                frames_full(body_a, body_b, partner);
            display_flush();
            obj_free_parts(body_a);
            goto after_zero;
        }

        if (body_b->progress > step_end)
            goto after_zero;

        if ((((struct HeroKeys3E *)gSys)->keys & 0xFF000001) == 0)
        {
            if ((((struct HeroKeys3E *)gSys)->keys & 3) == 0)
                goto after_zero;
        }

        world_mode_set_bit4();
        if (world_mode_other_keys(0xFF000001))
            goto after_zero;

        body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_a);
        body_set_pose(6, body_a, 8, -0x28);

    after_zero:
        {
            s32 timing_mode = body_b->timer >> 12;

            if (timing_mode != 0 && step_in_window(body_b, window_lo2, step_end) && timing_mode > 1)
            {
                void (*fn)(struct HeroBody *);

                body_b->timer &= 0xFFF;
                fn = hero_a_start_anim_2032;
                body->state = fn;
                fn(body);
                return;
            }
        }
    }

    if (step_reached_exit(body_b, window_lo))
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 0x10, 0x2061, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action(body_a, 0xC, 0x2032, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
    }
    if (step_reached(body_b, step_end))
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 1, 0x2061, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action(body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirrorFlags)->mirror = 0;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
    }

    if ((body_b->flags & 0x20) != 0)
    {
        struct HeroData *data;
        struct HeroSprite *sprite;
        s16 *span;
        s32 mirror;

        set_slot_value(0x2E, -1);
        ((struct HeroDataFlagBits *)&partner->data->flags111)->partnerLinked = 0;
        if (partner->data->unkF6 == 0)
            obj_stop(partner);
        set_slot_value(0x53, -1);

        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            data = body_b->data;
            place_targets(body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->pose == -1)
                sprite_set_action(body_b, 0, 0x2002, 0);
            else
                sprite_set_action(body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            mirror = 0;
            span = &body_b->spanA;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirrorFlags)->mirror = mirror;
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            enter_finish_rebuild(body_b);
        }

        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->data;
            place_targets(body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->data->pose == -1)
                sprite_set_action(body_a, 0, 0x2002, 0);
            else
                sprite_set_action(body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            mirror = 0;
            span = &body_a->spanA;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirrorFlags)->mirror = mirror;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            enter_finish_rebuild(body_a);
        }
    }
}
