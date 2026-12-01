#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x06];
    u16 scale;
    u8 filler08[0x11 - 0x08];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
    u8 unk21;
};

struct HeroMirrorBits
{
    u8 unk0 : 6;
    u8 flip : 1;
    u8 unk7 : 1;
};

struct HeroSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct HeroFlagBits
{
    u8 unk0 : 5;
    u8 active : 1;
    u8 unk6 : 2;
};

struct HeroCcBits
{
    u8 low : 7;
    u8 high : 1;
};

struct HeroFlag111Bits
{
    u8 unk0 : 1;
    u8 bit1 : 1;
    u8 unk2 : 6;
};

struct HeroSpan
{
    s16 a;
    s16 b;
};

struct HeroExt
{
    u8 filler0[0x04];
    s8 ofsA;
    s8 ofsB;
};

struct HeroData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    struct HeroExt *ext;
    u8 filler0E8[0xEC - 0xE8];
    s16 poseIndex;
    u8 filler0EE[0xF6 - 0xEE];
    s16 flagsF6;
    u8 filler0F8[0x110 - 0xF8];
    u8 flags110;
    u8 flags111;
    u8 filler112[0x114 - 0x112];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags11E;
};

struct HeroBody
{
    struct HeroBody *nodeLink; /* next entry when listed in World.nodes */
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
    u32 unk94;
    u32 unk98;
    s32 unk9C;      /* hero A in the pair slides: frames left before it ends */
    u32 link;       /* ... and the cursor art shown over hero B while it aims (0: none) */
    s32 unkA4;
    u8 filler0A8[0xAC - 0xA8];
    s16 step;
    u16 timer;      /* hero A in the pair slides: X velocity (s16, 1/256 px a frame) */
    s16 jitterY;    /* ... and Y velocity */
    u8 filler0B2[0xC3 - 0xB2];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 filler0C6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
    u8 filler0CD[0xD0 - 0xCD];
};

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
    u8 filler0D8[0xE4 - 0xD8];
    struct HeroExt *ext;
    u8 filler0E8[0x110 - 0xE8];
    u8 flags110;
};

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 filler0B;
    u8 flagsC;
    u8 filler0D[0x58 - 0x0D];
    struct Hero *objList[6];
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroBody *nodes;
    u8 filler7C[0x2BF - 0x7C];
    u8 unk2BF;
};

struct KeyState
{
    u8 filler0[0x3C];
    u16 held;
    u16 pressed;
};

extern struct World *gWorld;
extern struct KeyState gSys;

void set_slot_value(u32 id, s32 value);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_speed_aux(struct HeroBody *body, u32 speed, u32 aux);
void hero_pair_follow_ae14(struct HeroBody *body);
void state_stack_advance_progress(struct HeroBody *body);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void hero_pair_find_partner(struct HeroBody *body);
void hero_b_step_window_cb508(struct HeroBody *body);
void hero_b_sprite_active_place_finish(struct HeroBody *body);
void step_motion(struct HeroBody *body);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
void hero_pair_z_step_place_partner(struct HeroBody *body);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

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
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 3;
        p = p->nodeLink;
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
        p = p->nodeLink;
    }
}

/*
 * State: hero A's sprite grows back to full size (scale 0x100) by 0x10 a frame while hero B rises
 * a pixel a frame; once A is full size, B is back at Z 0. Then, in body modes 2 and 4, A starts
 * moving (from rest, accelerating by 0x33) to the partner's target plus its offsets, sound 0x8C
 * plays (sound_play: set_slot_value queues the song) and the state goes on to hero_pair_follow_ae14.
 */
void hero_pair_z_step_place_partner(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *heroA = &world->heroA->body;
    struct HeroBody *heroB = &world->heroB->body;
    struct HeroBody *partner = body->partner;
    u16 scale = heroA->sprite->scale;

    if ((s16)heroA->sprite->scale <= 0xFF)
    {
        heroA->sprite->scale = scale + 0x10;
        heroB->posZ += 0x100; /* 1 pixel */
        if ((s16)heroA->sprite->scale > 0x100)
        {
            heroA->sprite->scale = 0x100;
            heroB->posZ = 0;
        }
    }
    else
    {
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            s32 destX = partner->targetX / 0x100 + partner->ofsX;
            s32 destY = partner->targetY / 0x100 + partner->ofsY;
            place_targets(heroA, destX, destY, 0, -1);
            set_motion_speed_aux(heroA, 0, 0x33);
        }
        set_slot_value(0x8C, -1); /* play sound 0x8C at the current volume */
        body->state = hero_pair_follow_ae14;
    }
}

void step_motion_scaled(struct HeroBody *body);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void resolve_contact_action(struct HeroBody *a, struct HeroBody *b, u32 c, u32 d, u32 e);
u32 partner_scan_flags(struct HeroBody *body);
void sprite_objects_draw_obj_tiles(u32 col, u32 row);
void hero_a_jitter_dx_step_anim(struct HeroBody *body);
void hero_a_jitter_apply_partner(struct HeroBody *body);
/* Hero B follows hero A's position while the pair is linked. Each frame A counts down its press
   counter, playing the effects and poses at the first and last counts. When the counter runs out
   A settles and the pair's state moves on; otherwise the link is kept and the state moves to
   the apply step. */
void hero_pair_follow_ae14(struct HeroBody *body)
{
    struct Hero *hero = gWorld->heroA;
    struct HeroBody *body_a = &hero->body;
    struct HeroBody *body_b = &gWorld->heroB->body;
    struct HeroBody *partner = body->partner;
    struct HeroBody *other;
    s32 first;
    s32 last;
    s32 mode;
    s32 i;

    step_motion_scaled(body_a);
    body_b->posX = body_a->posX;
    body_b->posY = body_a->posY;
    body_b->posZ = body_a->posZ;
    if ((hero->body.flags & 0x20) == 0)
    {
        hero->body.timer = body_a->targetX - body_a->posX;
        hero->body.jitterY = body_a->targetY - body_a->posY;
    }
    if ((hero->body.flags & 0x20) == 0)
        return;

    effect_spawn_at(0x2FF9, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, body_a);
    hero->body.unkA4--;
    mode = gWorld->unk2BF & 0xC0;
    if (mode == 0)
    {
        first = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(3, 3);
        last = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(8, 3);
    }
    else if (mode == 0x40)
    {
        first = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(10, 3);
        last = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x16, 3);
    }
    else
    {
        first = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(13, 3);
        last = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x1C, 3);
    }
    if (body_a->unkA4 == last)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action(body_a, 1, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        sprite_set_action(body_b, body_a->sprite->unk21, 0, 0);
    }
    if (body_a->unkA4 == first)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action(body_a, 0, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        sprite_set_action(body_b, body_a->sprite->unk21, 0, 0);
    }
    set_slot_value(0x55, -1);
    i = 0;
    while (1)
    {
        other = &gWorld->objList[i]->body;
        if (other != partner && (other->mode & 6) == 4 && (other->data->flags110 & 0x20) == 0)
            break;
        if (++i >= 6)
        {
            ((struct HeroFlag111Bits *)&partner->data->flags111)->bit1 = 1;
            break;
        }
    }
    if (body_a->unkA4 <= 0)
        ((struct HeroFlag111Bits *)&partner->data->flags111)->bit1 = 1;
    body_set_pose(2, body_b, 0, -0x30);
    ((struct HeroCcBits *)&body_a->cc)->low = 0;
    body_a->scale = 0x100;
    resolve_contact_action(body_a, partner, 0, 0, 0x040301AB);
    body_a->count++;
    if (partner->data->flagsF6 > 0 || (partner->data->flags111 & 2))
    {
        switch (body->sprite->unk21)
        {
        case 0:
        {
            s32 x = partner->targetX / 0x100 + partner->ofsX;
            s32 y = partner->targetY / 0x100 + partner->ofsY;
            effect_spawn_at(0x2E65, x, y, 0, partner);
            break;
        }
        case 1:
        {
            s32 x = partner->targetX / 0x100 + partner->ofsX;
            s32 y = partner->targetY / 0x100 + partner->ofsY;
            effect_spawn_at(0x2E7A, x, y, 0, partner);
            break;
        }
        case 2:
        {
            s32 x = partner->targetX / 0x100 + partner->ofsX;
            s32 y = partner->targetY / 0x100 + partner->ofsY;
            effect_spawn_at(0x2E93, x, y, 0, partner);
            break;
        }
        default:
        {
            s32 x = partner->targetX / 0x100 + partner->ofsX;
            s32 y = partner->targetY / 0x100 + partner->ofsY;
            effect_spawn_at(0, x, y, 0, partner);
            break;
        }
        }
        if ((partner->data->flags111 & 2) && partner->data->flagsF6 <= 0)
            body_a->unkA4 = 0;
    }
    if (body_a->unkA4 <= 0)
    {
        body_a->unkA4 = 0;
        body_a->timer = -MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(((s16)body_a->timer / 64) * (s16)body_a->timer + body_a->jitterY * (body_a->jitterY / 64)) * 8;
        body_a->jitterY = 0;
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action(body_a, 9, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action(body_b, 9, 0x2064, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
            body->state = hero_a_jitter_dx_step_anim;
    }
    else
    {
        body_a->unk9C = 40;
        body_a->link = partner_scan_flags(body_b);
        if (body_a->link != 0)
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        body->state = hero_a_jitter_apply_partner;
    }
}

/*
 * State: hero A slides with hero B on top of it, its velocity decaying to 90% a frame. While a
 * cursor is shown over B, B aims (hero_pair_find_partner); a press of A, B or the D-pad hides the
 * cursor and makes B's target A's. When the slide's frames run out the cursor goes and, in body
 * modes 2 and 4, the state goes on to hero_pair_z_step_place_partner.
 */
void hero_a_jitter_apply_partner(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;

    if (body_a->link != 0)
    {
        set_body_part(body_b, body_a->link, 0, -0x30, 0);
    }
    /* timer and jitterY are the slide's X and Y velocity */
    body_a->timer = (s16)body_a->timer * 0xE6 / 0x100;
    body_a->jitterY = body_a->jitterY * 0xE6 / 0x100;
    body_a->posX += (s16)body_a->timer;
    body_b->posX = body_a->posX;
    body_a->posY += body_a->jitterY;
    body_b->posY = body_a->posY;
    if (body_a->link != 0)
    {
        hero_pair_find_partner(body_b);
        if ((gSys.held & 0xF3) != 0) /* A, B or the D-pad */
        {
            body_a->link = 0;
            if (body_a->partner != body_b->partner)
            {
                body_a->partner = body_b->partner;
            }
            obj_free_parts(body_b);
            display_flush();
        }
    }
    if (body_a->unk9C > 0)
    {
        body_a->unk9C--;
    }
    else
    {
        obj_free_parts(body_b);
        display_flush();
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
        {
            body->state = hero_pair_z_step_place_partner;
        }
    }
}


/*
 * Slides hero A, with hero B on top of it, along X: the velocity decays to 90% a frame, but
 * while 10% of the distance from A's target + 0x3C pixels to the partner's target is further
 * left, it moves half way there. Once A is down to under a pixel a frame it plays action 4
 * (0x2035) on A and action 8 (0x2053) on B, restarts B's motion (rate 0x4000 / 14), keeps B's
 * timer to 12 bits and goes on to hero_b_step_window_cb508. Actions only play in body modes 2
 * and 4.
 */
void hero_a_jitter_dx_step_anim(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;
    struct HeroBody *partner = body->partner;
    s32 stopX = body_a->targetX + 0x3C00;
    s32 pull = (partner->targetX - stopX) * 25 / 0x100;

    body_a->timer = (s16)body_a->timer * 0xE6 / 0x100;
    if (pull < (s16)body_a->timer)
    {
        body_a->timer = ((s16)body_a->timer + pull) / 2;
    }
    body_a->posX += (s16)body_a->timer;
    body_b->posX = body_a->posX;
    if ((s16)body_a->timer >= -256)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action(body_a, 4, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action(body_b, 8, 0x2053, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->rate = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(0x4000, 14);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body_b->timer = body_b->timer & 0xFFF;
        body->state = hero_b_step_window_cb508;
    }
}


void obj_stop(struct HeroBody *body);
void hero_b_step_in_range_pose_fx(struct HeroBody *body);
void hero_pair_prepare_anim(struct HeroBody *body);
void hero_a_active_place_target_anim(struct HeroBody *body);
/*
 * Hero B's step window: while B's progress sits inside the window (0 to 0x4000 of its step) it
 * frames the pair, shows the cursor tiles, and reads the pad. Pressing A or B ends the pose
 * (action 7 or 6), frees its parts and sets the timer to 0x1000 or 0x2000. When the window
 * ends or the pair finishes, hero A's slide is cancelled and B moves on to the place-target
 * and pose states (hero_b_step_in_range_pose_fx when done). A timer above 1 hands off to
 * hero_pair_prepare_anim.
 */
void hero_b_step_window_cb508(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct Hero *heroB;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 windowStart;
    s32 windowEnd;
    void (*nextState)(struct HeroBody *);

    body_a = &gWorld->heroA->body;
    heroB = gWorld->heroB;
    body_b = &heroB->body;
    partner = body->partner;
    windowStart = 0;
    windowEnd = 0x4000;
    state_stack_advance_progress(body_b);

    if ((gWorld->modeByte & 0xC0) != 0)
    {
        if (body_b->progress < windowEnd)
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;

        if ((body_b->timer >> 12) != 0)
            goto after_zero;

        if (step_reached(body_b, windowStart))
        {
            if ((gWorld->flagsC & 8) != 0)
                frames_win(body_a, body_b, partner);
            else
                frames_full(body_a, body_b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(body_b, windowStart, windowEnd))
        {
            set_body_part(body_b, 0xFF000002, -0x18, -0x30, 0);
            if ((gSys.pressed & 2) != 0)
            {
                body_set_pose(7, body_b, -0x2B, -0x28);
                obj_free_parts(body_b);
                world_mode_set_bit5();
                if (!world_mode_other_keys(2))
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

        if (step_reached(body_b, windowEnd))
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

        if (body_b->progress > windowEnd)
            goto after_zero;

        if ((gSys.pressed & 0xFF000002) == 0)
        {
            if ((gSys.pressed & 3) == 0)
                goto after_zero;
        }

        world_mode_set_bit5();
        if (world_mode_other_keys(0xFF000002))
            goto after_zero;

        body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_b);
        body_set_pose(6, body_b, -0x2B, -0x28);

    after_zero:
        {
            s32 tmode = body_b->timer >> 12;
            if (tmode != 0 && step_in_window(body_b, windowStart, windowEnd) && tmode > 1)
            {
                body_b->timer &= 0xFFF;
                nextState = hero_pair_prepare_anim;
                body->state = nextState;
                nextState(body);
                return;
            }
        }
    }

    if ((body_b->flags & 0x20) != 0)
    {
        ((struct HeroFlag111Bits *)&partner->data->flags111)->bit1 = 0;
        if (partner->data->flagsF6 == 0)
            obj_stop(partner);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->rate = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(0x4000, 10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
            body_a->state = hero_a_active_place_target_anim;
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, body_b->targetX / 0x100 + body_b->ofsX - 0x32, body_b->targetY / 0x100 + body_b->ofsY + 0x14, 0, -1);
            {
                u16 height = 0x28;
                body_b->height = height;
            }
            set_motion_offsets(body_b, 0x500);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action(body_b, 6, 0x2000, 0);
            else
                sprite_set_action(body_b, 6, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_step_in_range_pose_fx;
    }
}

// Moves hero B on along its motion. Once the motion's progress reaches the point
// (unk98 << 14) / unk94 (with step not past it) it plays action 6; when the motion ends it
// plays sound 0x2E and action 8, spawns effect 0x33 at hero B and goes on to
// hero_b_sprite_active_place_finish. The actions are only played in body modes 2 and 4.
void hero_b_step_in_range_pose_fx(struct HeroBody *body)
{
    register struct Hero *heroB asm("r5");
    struct HeroBody *bodyB;
    s32 reached;
    register s32 point asm("r2");
    s32 progress;
    s32 whole;
    s32 part;

    heroB = gWorld->heroB;
    bodyB = &heroB->body;
    step_motion(bodyB);
    whole = heroB->body.unk94;
    part = heroB->body.unk98;
    point = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(part << 14, whole);
    if (heroB->body.step <= point)
    {
        register s16 *progressp asm("r0") = &heroB->body.progress;

        progress = *progressp;
        reached = 1;
        if (progress >= point)
            goto reached_done;
    }
    reached = 0;
reached_done:
    if (reached)
    {
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->data->poseIndex == -1)
            {
                sprite_set_action(bodyB, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action(bodyB, 6, 0x204D, 0);
            }
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 1;
        }
    }
    if (bodyB->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->data->poseIndex == -1)
            {
                sprite_set_action(bodyB, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action(bodyB, 8, 0x204D, 0);
            }
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 1;
        }
        effect_spawn_at(0x33, bodyB->posX / 0x100, bodyB->posY / 0x100, bodyB->posZ / 0x100, bodyB);
        body->state = hero_b_sprite_active_place_finish;
    }
}
