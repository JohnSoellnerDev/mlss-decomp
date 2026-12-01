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
    struct HeroBody *link; /* the next entry of World.layers */
    u8 filler04[0x08 - 0x04];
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
    s16 progress;
    u8 filler80[0x84 - 0x80];
    s16 spanA; /* the current jump's start and end X in pixels (step_motion_checked) */
    s16 spanB;
    u8 filler88[0x92 - 0x88];
    s16 height;
    u8 filler94[0xAC - 0x94];
    s16 step;
    u16 timer;
    u8 filler_B0[0xC3 - 0xB0];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 filler_C6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
};

/* HeroSprite.flags: its animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* HeroBody.mode bits 1-2 say where it is: 2 or 4 = on the field. */
#define HERO_ON_FIELD(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
    u8 filler_D8[0x110 - 0xD8];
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
    struct HeroBody *layers;
};

extern struct World *gWorld;
extern u8 *gParty;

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

/* State: once hero B's animation has finished, and if it is on the field, gives it action 0xB with
   animation 0x204D and sets up its jump home: targets its data's position (in pixels), with an arc
   32 pixels above the target's height (motion offsets 0x700). Continues in hero_b_step_slot_anim. */
void hero_b_place_at_target(struct HeroBody *body)
{
    struct Hero *hero = gWorld->heroB;
    struct HeroBody *heroB = &hero->body;
    struct HeroData *data;
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 t;

    if ((heroB->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_ON_FIELD(hero->body.mode))
        {
            sprite_set_action(heroB, 0xB, 0x204D, 0);
            ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 1;
        }
        if (HERO_ON_FIELD(heroB->mode))
        {
            data = heroB->data;
            t = data->targetX;
            if (t < 0)
                t += 0xFF;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xFF;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xFF;
            homeZ = t >> 8;
            place_targets(heroB, homeX, homeY, homeZ, -1);
            t = heroB->targetZ;
            if (t < 0)
                t += 0xFF;
            heroB->height = (t >> 8) + 0x20;
            set_motion_offsets(heroB, 0x700);
        }
        body->state = hero_b_step_slot_anim;
    }
}

/*
 * Steps hero B's jump. When it lands (flag 0x20, set by step_motion_checked) it plays sound 0x53
 * and, if hero B is on the field (mode 2 or 4), jumps back to its home position (its data's target)
 * at speed 0x400, with action 0 and animation 0x2002 (0x204F when its data has a pose), facing the
 * way it jumps; then it clears its state and rebuilds.
 */
void hero_b_pair_finish(void)
{
    struct Hero *hero = gWorld->heroB;
    struct HeroBody *body = &hero->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    u8 *mode;
    s16 *jumpX;
    s32 mirror;
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 t;

    step_motion_checked(body);
    if ((hero->body.flags & 0x20) != 0)
    {
        set_slot_value(0x53, -1);
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            data = body->data;
            t = data->targetX;
            if (t < 0)
                t += 0xFF;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xFF;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xFF;
            homeZ = t >> 8;
            place_targets(body, homeX, homeY, homeZ, -1);
            set_motion_start(body, 0x400);
        }
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
        {
            if (body->data->pose == -1)
                sprite_set_action(body, 0, 0x2002, 0);
            else
                sprite_set_action(body, 0, 0x204F, 0);
            sprite = body->sprite;
            /* face left unless the jump goes right */
            mirror = 0;
            jumpX = &body->spanA;
            if (!(jumpX[0] < jumpX[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirrorFlags)->mirror = mirror;
            ((struct HeroSpriteBits *)&body->sprite->flags)->mode = 0;
        }
        mode = &body->mode;
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            body->state = 0;
            enter_finish_rebuild(body);
        }
    }
}

/*
 * Picks a new target for hero A: one of the six enemy slots, chosen uniformly at random
 * (reservoir sampling) among those on the field (mode 4), not flagged 0x20 and not the
 * current target's owner. Plays sound 0x2B (set_slot_value queues the song), then starts
 * hero A's jump onto the target: lands on its position plus its offsets, and the arc's
 * height grows with the target's height. Continues in hero_a_approach_91e0.
 */
void hero_a_pick_partner(struct HeroBody *body)
{
    struct HeroBody *hero_a = &gWorld->heroA->body;
    struct HeroBody *target = body->partner;
    struct World *world;
    struct Hero *enemy;
    u8 *mode;
    s8 *ofs_z;
    u32 candidates = 0;
    s32 index;
    s32 next;
    s32 x;
    s32 y;
    s32 z;
    s32 height;
    s32 t;

    for (index = 0; index < 6; index += 2)
    {
        enemy = gWorld->list[index];
        if ((enemy->body.mode & 6) == 4 && (enemy->flags110 & 0x20) == 0
            && enemy != (struct Hero *)body->partner->data)
        {
            candidates++;
            if (rand_below(candidates, mt19937_next()) == 0)
                target = &enemy->body;
        }
        next = index + 1;
        enemy = gWorld->list[next];
        if ((enemy->body.mode & 6) == 4 && (enemy->flags110 & 0x20) == 0
            && enemy != (struct Hero *)body->partner->data)
        {
            candidates++;
            if (rand_below(candidates, mt19937_next()) == 0)
                target = &enemy->body;
        }
    }
    body->partner = target;
    set_slot_value(0x2B, -1);
    if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
    {
        sprite_set_action(hero_a, 0xC, 0x2000, 0);
        ((struct HeroSpriteBits *)&hero_a->sprite->flags)->mode = 0;
    }
    mode = &hero_a->mode;
    if ((*mode & 6) == 2 || (*mode & 6) == 4)
    {
        {
            s32 tx = target->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + target->ofsX;
        }
        t = target->targetY;
        if (t < 0)
            t += 0xFF;
        y = (t >> 8) + target->ofsY;
        z = target->targetZ;
        if (z < 0)
            z += 0xFF;
        z >>= 8;
        ofs_z = &target->ofsZ;
        z += *ofs_z;
        place_targets(hero_a, x, y, z, -1);
        /* the target's own height: its Z offset if it is its owner's main body, else its frame's */
        if (target == (struct HeroBody *)((u8 *)target->data + 8))
        {
            height = *ofs_z;
        }
        else
        {
            find_frame_entry(target, 0);
            height = target->unk47;
        }
        t = target->targetZ;
        if (t < 0)
            t += 0xFF;
        height += t >> 8;
        t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x6E4, (height * height) / 64 + 0x2A);
        height += t;
        hero_a->height = height;
        set_motion_offsets(hero_a, 0x500);
    }
    hero_a->timer &= 0xFFF;
    body->state = hero_a_approach_91e0;
}

struct SysKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
};

extern u8 gSys[];

struct StepWorldMode
{
    u8 low2 : 2;
    u8 mid2 : 2;
    u8 mode : 2;
    u8 high2 : 2;
} __attribute__((packed));

struct StepCcBits
{
    u8 low : 7;
    u8 high : 1;
} __attribute__((packed));

void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
s32 resolve_contact_action(struct HeroBody *body, struct HeroBody *partner, u32 a, u32 b, u32 cb);
void obj_slot_update(struct HeroBody *obj);

/* Step has not passed the mark x (clamped to 0..0x7FFF) and the progress has reached it. */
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

/* Progress at or past lo and step not past hi (both clamped, lo at most 0x4000 and hi). */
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
    p = gWorld->layers;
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
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->link;
    }
}

static inline void world_mode_or1(void)
{
    ((struct StepWorldMode *)&gWorld->mode)->mode |= 1;
}

void hero_a_approach_91e0(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *a;
    struct HeroBody *b;
    struct HeroBody *partner;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead12;
    s32 lead8;

    hero = gWorld->heroA;
    a = &hero->body;
    b = &gWorld->heroB->body;
    partner = body->partner;
    end = 0x4000;
    step_motion(a);
    if ((partner->mode & 6) == 6)
    {
        if ((gWorld->flags & 8) != 0)
            frames_full(a, b, partner);
        else
            frames_full(a, b, partner);
        display_flush();
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
            a->state = (void (*)(struct HeroBody *))hero_a_pair_finish;
        return;
    }

    full = 0x4000;
    rate = (s16)a->rate;
    lead12 = full + rate * -12;
    lead8 = full + rate * -8;
    end -= rate * -2;

    if (a->progress < end)
        ((struct HeroFlagBits *)&a->flags)->active = 0;

    if ((a->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(a, lead12))
    {
        if ((gWorld->flags & 8) != 0)
            frames_win(a, b, partner);
        else
            frames_full(a, b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a, lead8, end))
    {
        set_body_part(a, 1, 0x18, 0, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(2, a, 0x2E, 0);
            obj_free_parts(a);
            world_mode_or1();
            if ((((struct StepWorldMode *)&gWorld->mode)->mid2 & ~1) == 0)
            {
                if ((gWorld->flags & 8) != 0)
                    frames_full(a, b, partner);
                else
                    frames_full(a, b, partner);
                display_flush();
            }
            a->timer = (a->timer & 0xFFF) | 0x2000;
        }
    }

    if ((a->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(a, end))
    {
        world_mode_or1();
        a->timer = (a->timer & 0xFFF) | 0x1000;
        if ((gWorld->flags & 8) != 0)
            frames_full(a, b, partner);
        else
            frames_full(a, b, partner);
        display_flush();
        obj_free_parts(a);
        goto after_zero;
    }

    if (a->progress > end)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 1) == 0)
    {
        if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
            goto after_zero;
    }

    world_mode_or1();
    if ((((struct StepWorldMode *)&gWorld->mode)->mid2 & ~1) != 0)
        goto after_zero;

    a->timer = (a->timer & 0xFFF) | 0x1000;
    if ((gWorld->flags & 8) != 0)
        frames_full(a, b, partner);
    else
        frames_full(a, b, partner);
    display_flush();
    obj_free_parts(a);
    body_set_pose(6, a, 0x2E, 0);

after_zero:
    {
        s32 tmode = a->timer >> 12;
        u32 cb;
        s32 link;

        if (tmode != 0 && step_in_window(a, full, end))
        {
            if (tmode > 1)
            {
                cb = 0x040A1A89;
                ((struct StepCcBits *)&a->cc)->low = 0;
                a->scale = 0x100;
            }
            else
            {
                cb = 0x040A1989;
                ((struct StepCcBits *)&a->cc)->low = 0;
                a->scale = 0x100;
            }
            link = resolve_contact_action(a, partner, 0, 0, cb);
            a->count++;
            if (!(cb & 0x10000) && link == 1)
            {
                obj_slot_update(a);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E29, a->x / 0x100, a->y / 0x100, a->z / 0x100, partner);
            else
                effect_spawn_at(0x6E3, a->x / 0x100, a->y / 0x100, a->z / 0x100, partner);
            a->timer &= 0xFFF;
            ((struct HeroFlagBits *)&a->flags)->active = 1;
        }
    }

    if (((struct HeroFlagBits *)&a->flags)->active == 0)
        return;
    set_slot_value(0x55, -1);
    if ((a->mode & 6) == 2 || (a->mode & 6) == 4)
    {
        sprite_set_action(a, 7, 0x2000, 0);
        ((struct HeroSpriteBits *)&a->sprite->flags)->mode = 1;
    }
    body->state = hero_a_place_at_target;
}
