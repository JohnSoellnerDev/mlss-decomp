#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x06];
    s16 scale;
    u8 filler8[0x11 - 0x08];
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
};

struct HeroBody
{
    struct HeroBody *link; /* next entry when listed in World.nodes */
    u8 filler4[0x08 - 0x04];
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
    struct HeroBody *chain;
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
    const u8 *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    s16 spanA;
    s16 spanB;
    u8 filler88[0x92 - 0x88];
    s16 height;
    u32 arcSpeed; /* how fast the jump arc is crossed (set by set_motion_offsets) */
    u32 arcPeak;  /* the arc peaks at progress arcPeak * 0x4000 / arcSpeed */
    u8 filler9C[0xAC - 0x9C];
    s16 step;
    u16 timer;
              u8 fillerB0[0xB2 - 0xB0];
    u16 unkB2;
    u8 fillerB4[0xC3 - 0xB4];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 fillerC6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
};

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit 3: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* HeroBody.flags bit 5: the body's motion has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

struct World
{
    u8 filler0[0x0A];
    u8 mode;
    u8 filler0B;
    u8 flagsC;
    u8 filler0D;
    u8 unk0E;
    u8 filler0F[0x70 - 0x0F];
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroBody *nodes;
};

extern struct World *gWorld;
extern u8 *gParty;

struct HeroCcBits
{
    u8 low : 7;
    u8 high : 1;
};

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
void start_action_4(struct HeroBody *body);
void set_cur_flags_both(u32 value);
void set_motion_speed_aux(struct HeroBody *body, u32 speed, u32 aux);
void hero_b_go_to_a_speed(struct HeroBody *body);
void hero_a_place_at_b(struct HeroBody *body);

static inline void world_mode_set_bit5(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->mode;
    bits->f45 = bits->f45 | 2;
}

static inline u32 world_mode_bit2_or_more(void)
{
    return (((struct WorldMode2Bits *)&gWorld->mode)->g23 & ~2) != 0;
}

static inline void world_mode_set_bit4(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->mode;
    bits->f45 = bits->f45 | 1;
}

static inline u32 world_mode_bit3(void)
{
    return (((struct WorldMode2Bits *)&gWorld->mode)->g23 & ~1) != 0;
}

/* Where on the jump's arc (in progress units, 0x4000 = landing) the mark at total out of dist is. */
static inline s32 arc_mark(s32 dist, s32 total)
{
    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(total << 14, dist);
}

/* step_reached without the clamps, for a mark already in range. */
static inline u32 step_reached_at(struct HeroBody *a, s32 x)
{
    register u32 r asm("r1");
    s32 t;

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

/* Dimmed frame values (0x4C) for the three body chains, layer 4 for every listed sprite. */
static inline void frames_dim(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->chain;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->chain;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->chain;
    }
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 4;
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
        p = p->chain;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->chain;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->chain;
    }
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->link;
    }
}

/* Party record flags at +0x44: five 6-bit flag sets from bit 12 of the word; the fourth one
   straddles the two words. */
struct PartyFlags44
{
    u8 filler0[0x44];
    u32 unk44 : 12;
    u32 set0 : 6;
    u32 set1 : 6;
    u32 set2 : 6;
    u32 set3 : 6 __attribute__((packed));
    u32 set4 : 6;
};

void step_motion(struct HeroBody *body);
void step_motion_scaled(struct HeroBody *body);
void set_slot_value(u32 id, s32 value);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void set_motion_start(struct HeroBody *body, u32 speed);
void enter_finish_rebuild(struct HeroBody *body);
void obj_detach_active(struct HeroSprite *sprite);
void obj_release(struct HeroBody *obj);
void release_slot4_tiles(void);
u32 find_frame_entry(struct HeroBody *obj, u32 index);
void schedule_pose_task(struct HeroBody *partner);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);

void hero_pair_finish(struct HeroBody *body);
void body_set_target_offset(struct HeroBody *body);
void body_step_reset_pose(struct HeroBody *body);
void hero_a_start_anim_2032(struct HeroBody *body);
void hero_b_steps(struct HeroBody *body);
void hero_b_set_take_target_state(struct HeroBody *body);
void hero_b_set_fall_timers(struct HeroBody *body);
void hero_b_enter_side(struct HeroBody *body);
void hero_a_stop_anim(struct HeroBody *body);
void hero_pair_end_when_idle(struct HeroBody *body);
void hero_a_anim_2032_sprite(struct HeroBody *body);
u32 pair_arrive_hero_pair_start_b(struct HeroBody *body);
void hero_pair_place_offset(struct HeroBody *body);
void hero_b_begin_step_16(struct HeroBody *body);
void hero_b_anim_on_sprite(struct HeroBody *body);
void hero_b_go_to_a_target(struct HeroBody *body);
void hero_b_step_window_4008(struct HeroBody *body);
void hero_b_step_scaled(struct HeroBody *body);
void hero_b_go_to_partner_height(struct HeroBody *body);
void hero_b_partner_height_4c48(struct HeroBody *body);

void hero_pair_place_b_beside_a(struct HeroBody *body);
void hero_b_take_target_pose(struct HeroBody *body);
void hero_b_fall_and_land(struct HeroBody *body);
void hero_a_step_16_b_idle(struct HeroBody *body);
void hero_a_copy_partner_pos(struct HeroBody *body);
void hero_b_advance_anim(struct HeroBody *body);
void hero_b_stop_anim(struct HeroBody *body);
void hero_b_place_beside_partner(struct HeroBody *body);

/*
 * Once hero B's animation has finished (sound 0x53), sends hero B and then hero A back to
 * their home positions (data->target, in pixels) at speed 0x400, each in its standing pose
 * (0x2002, or 0x204F when it has a pose) facing the way its span says, and leaves both
 * waiting in enter_finish_rebuild for the walk to end.
 */
void hero_pair_finish(struct HeroBody *body)
{
    struct HeroBody *bodyA;
    struct Hero *heroB;
    struct HeroBody *bodyB;
    struct HeroData *data;
    s32 t;
    s32 homeX;
    s32 homeY;
    s32 homeH;
    s16 *span;

    bodyA = &gWorld->heroA->body;
    heroB = gWorld->heroB;
    bodyB = &heroB->body;
    if (bodyB->sprite->flags & HERO_SPRITE_ANIM_DONE)
    {
        set_slot_value(0x53, -1);

        /* hero B */
        if (HERO_MODE_ACTIVE(heroB->body.mode))
        {
            data = bodyB->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets(bodyB, homeX, homeY, homeH, -1);
            set_motion_start(bodyB, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            if (bodyB->data->pose == -1)
            {
                sprite_set_action(bodyB, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action(bodyB, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyB->sprite->mirrorFlags)->mirror = (span = &bodyB->spanA)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->state = 0;
            enter_finish_rebuild(bodyB);
        }

        /* hero A */
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            data = bodyA->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets(bodyA, homeX, homeY, homeH, -1);
            set_motion_start(bodyA, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->data->pose == -1)
            {
                sprite_set_action(bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action(bodyA, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyA->sprite->mirrorFlags)->mirror = (span = &bodyA->spanA)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }
    }
}

/* For an active body (HERO_MODE_ACTIVE), sets its targets to its whole-pixel target position plus its sprite
 * offset (the x target 30 px further left), sets its height to the target z plus 40 px and starts its motion
 * offsets at speed 0x600. Then the body moves on to body_step_reset_pose. */
void body_set_target_offset(struct HeroBody *body)
{
    s32 roundX;
    s32 roundY;
    s32 roundZ;
    s32 spotX;
    s32 spotY;

    if (HERO_MODE_ACTIVE(body->mode))
    {
        roundX = body->targetX;
        if (roundX < 0)
        {
            roundX += 0xff;
        }
        spotX = (roundX >> 8) + body->ofsX - 0x1e;
        roundY = body->targetY;
        if (roundY < 0)
        {
            roundY += 0xff;
        }
        spotY = (roundY >> 8) + body->ofsY;
        place_targets(body, spotX, spotY, 0, -1);
        roundZ = body->targetZ;
        if (roundZ < 0)
        {
            roundZ += 0xff;
        }
        body->height = (roundZ >> 8) + 0x28;
        set_motion_offsets(body, 0x600);
    }
    body->state = body_step_reset_pose;
}

/* Steps the body's motion each frame. Once its motion has reached the target (HERO_FLAG_MOTION_DONE),
 * releases the sprite from the active list and moves on to hero_pair_end_when_idle. */
void body_step_reset_pose(struct HeroBody *body)
{
    step_motion(body);
    if ((body->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        obj_detach_active(body->sprite);
        body->state = hero_pair_end_when_idle;
    }
}

/* Starts hero A's 0x2032 animation: sets two top bits of the world mode, then, if hero A's body is
   drawn, starts its action 8 and sets its sprite mode. The body then moves to
   hero_a_anim_2032_sprite, which waits for the animation to finish. */
void hero_a_start_anim_2032(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *bodyA;

    {
        s32 mode = world->mode;

        mode |= 0xC0;
        world->mode = mode;
    }
    bodyA = &gWorld->heroA->body;
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        sprite_set_action(bodyA, 8, 0x2032, 0);
        ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 1;
    }
    body->state = hero_a_anim_2032_sprite;
}

/* Sets the body's state to hero_pair_place_b_beside_a, which places hero B beside hero A. */
void hero_b_steps(struct HeroBody *body)
{
    body->state = hero_pair_place_b_beside_a;
}

/* Sets the body's state to hero_b_take_target_pose, which has hero B take its target pose. */
void hero_b_set_take_target_state(struct HeroBody *body)
{
    body->state = hero_b_take_target_pose;
}

/* Sets up hero B's fall: its timer and fall speed (unkB2) both get 0x400, then the body goes on to
 * hero_b_fall_and_land. */
void hero_b_set_fall_timers(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_b = &world->heroB->body;

    body_b->timer = 0x400;
    body_b->unkB2 = 0x400;
    body->state = hero_b_fall_and_land;
}

/*
 * Hero A's step while hero B walks in beside its partner. Moves hero B; once its flag 0x20 is
 * set (it has arrived), spawns the landing effect, plays sound 0x30, shifts hero B 0x120 px
 * right of its spot, lands it at the partner's height, and hands hero A to hero_b_place_beside_partner.
 */
void hero_b_enter_side(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *heroB = &world->heroB->body;
    struct HeroBody *partner = body->partner;

    step_motion(heroB);
    if ((heroB->flags & 0x20) != 0)
    {
        effect_spawn_at(0x2FF9, heroB->x / 0x100, heroB->y / 0x100, heroB->z / 0x100, heroB);
        set_slot_value(0x30, -1);
        heroB->x += 0x12000;
        heroB->targetX = heroB->x;
        heroB->targetY = heroB->y = partner->y;
        body->state = hero_b_place_beside_partner;
    }
}

/* Runs while the body waits on hero A: steps hero A's motion, and once its flag 0x20 is set, stops
   its animation if it is in mode 2 or 4 (back to the idle frame, no mirror) and moves on to
   hero_a_step_16_b_idle. */
void hero_a_stop_anim(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *heroA = &world->heroA->body;

    step_motion(heroA);
    if ((heroA->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            sprite_set_action(heroA, 0, -1, 0);
            ((struct HeroMirrorBits *)&heroA->sprite->mirrorFlags)->mirror = 0;
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
        }
        body->state = hero_a_step_16_b_idle;
    }
}

/* Waits as the pair's last state. Once neither hero has a state left (both are idle), it frees the
 * slot-4 tiles and releases this body. */
void hero_pair_end_when_idle(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;

    if (body_a->state == 0 && body_b->state == 0)
    {
        release_slot4_tiles();
        obj_release(body);
    }
}

/*
 * State while hero B steps and hero A plays the 0x2032 animation. Once hero A's sprite flag
 * bit 3 is set, the slot value 0x53 is cleared, hero A switches to action 9 with sprite mode 1
 * if its mode field (bits 1-2) is 1 or 2, and the state moves on to hero_a_copy_partner_pos.
 */
void hero_a_anim_2032_sprite(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;

    step_motion(body_b);
    if ((body_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action(body_a, 9, 0x2032, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_a_copy_partner_pos;
    }
}

/* Hero pair start: the pair takes the pose value from its party record, shares the body's partner, anim and frame speed, zeroes the counts, then moves to hero_pair_place_offset and schedules the pose task. */
u32 pair_arrive_hero_pair_start_b(struct HeroBody *body)
{
    struct HeroData *data;
    u8 *poseRecord;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    const u8 *anim;

    poseRecord = gParty - ((((body->data->pose << 4) - body->data->pose) << 2) + 0x3C);
    data = body->data;
    data->poseValue = *(u16 *)(poseRecord + 0x2A);
    body_a = &gWorld->heroA->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    body_b->partner = partner;
    body_a->partner = partner;
    anim = body->anim;
    body_b->anim = anim;
    body_a->anim = anim;
    partner->unk50 = 0;
    body_b->unk50 = 0;
    body_a->unk50 = 0;
    partner->frame = 0x100;
    body_b->frame = 0x100;
    body_a->frame = 0x100;
    body->state = hero_pair_place_offset;
    body_b->count = 0;
    body_a->count = 0;
    schedule_pose_task(partner);
    return 1;
}

/* Sets up both heroes after a pair placement: flags the party bits into the world mode, places
 * each hero that is in a placed state at its target (heroA offset +8/+16, heroB offset -20/-16),
 * starts its motion, picks the stand or pose animation and mirror flag, then hands heroB to its
 * stop-animation state. */
void hero_pair_place_offset(struct HeroBody *body)
{
    struct World *world;
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroData *data;
    s16 *span;
    s32 x;
    s32 y;
    s32 z;
    u8 set0_bit;
    u32 set3_bit;
    u32 mode_bits;

    gWorld->unk0E = 4;
    world = gWorld;
    set0_bit = ((struct PartyFlags44 *)gParty)->set0 & 1;
    set3_bit = ((struct PartyFlags44 *)gParty)->set3 & 1;
    mode_bits = (set0_bit + (set3_bit << 1)) << 6;
    world->mode = (world->mode & 0x3F) | mode_bits;

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    body_b = &gWorld->heroB->body;
    set_slot_value(0x53, -1);

    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        data = body_a->data;
        x = data->targetX / 0x100 + 8;
        y = data->targetY / 0x100 + 0x10;
        z = data->targetH / 0x100;
        place_targets(body_a, x, y, z, -1);
        set_motion_start(body_a, 0x300);
    }

    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        if (body_a->data->pose == -1)
        {
            sprite_set_action(body_a, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action(body_a, 0, 0x204F, 0);
        }
        ((struct HeroMirrorBits *)&body_a->sprite->mirrorFlags)->mirror = (span = &body_a->spanA)[0] >= span[1];
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }

    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        body_a->state = NULL;
        enter_finish_rebuild(body_a);
    }

    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        data = body_b->data;
        x = data->targetX / 0x100 - 0x14;
        y = data->targetY / 0x100 - 0x10;
        z = data->targetH / 0x100;
        place_targets(body_b, x, y, z, -1);
        set_motion_start(body_b, 0x400);
    }

    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        if (body_b->data->pose == -1)
        {
            sprite_set_action(body_b, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action(body_b, 0, 0x204F, 0);
        }
        ((struct HeroMirrorBits *)&body_b->sprite->mirrorFlags)->mirror = (span = &body_b->spanA)[0] >= span[1];
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }

    body->state = hero_b_stop_anim;
}

/* Step 16 of hero B's sequence: once hero A has no state set (state 0), B's drawn body gets a new rate of 0x4000 / 0x10
   and progress 0, its motion-done flag is cleared, and B moves on to hero_b_advance_anim. */
void hero_b_begin_step_16(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;
    s32 a_state = (s32)body_a->state;

    if (a_state == 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_b->progress = a_state;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = hero_b_advance_anim;
    }
}

/* Once hero B's sprite has finished its animation: sets B's standing animation (0x2000 if its data has no
   pose, else 0x204D) when B is on the field or in mode 4, then moves on to hero_b_go_to_a_target. */
void hero_b_anim_on_sprite(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_b = &world->heroB->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->pose == -1)
                sprite_set_action(body_b, 4, 0x2000, 0);
            else
                sprite_set_action(body_b, 4, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_go_to_a_target;
    }
}

/* Once hero B's animation is done: plays sound 0x2B and sends B in a jump (action 5) at height 0x40
 * to hero A's target plus A's offset, then waits in hero_b_step_window_4008. */
void hero_b_go_to_a_target(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;
    s32 x;
    s32 y;
    u16 jumpHeight;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            x = body_a->targetX / 0x100 + body_a->ofsX;
            y = body_a->targetY / 0x100 + body_a->ofsY;
            place_targets(body_b, x, y, 0x3C, -1);
            jumpHeight = 0x40;
            body_b->height = jumpHeight;
            set_motion_offsets(body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->pose == -1)
                sprite_set_action(body_b, 5, 0x2000, 0);
            else
                sprite_set_action(body_b, 5, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body_b->timer = body_b->timer & 0xFFF;
        body->state = hero_b_step_window_4008;
    }
}

/*
 * Hero B's step window: each frame it steps hero B and, when its arc mark is reached, clears
 * sound 0x88 and resets hero A's action. While the window is open (progress between lead4 and
 * end) it waits for a held key (keys bits 1-2) to pick a pose and play the pair frames; the
 * timer's high nibble records the choice and sets the next state (hero_b_go_to_a_speed or
 * hero_a_place_at_b). Once motion is done it aims hero B at hero A and moves to hero_b_step_scaled.
 */
void hero_b_step_window_4008(struct HeroBody *owner)
{
    struct Hero *hero_b;
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 end;
    s32 rate;
    s32 lead_far;
    s32 lead_mid;
    s32 near_edge;

    a_body = &gWorld->heroA->body;
    hero_b = gWorld->heroB;
    b_body = &hero_b->body;
    partner = owner->partner;
    step_motion(b_body);
    if (step_reached_at(&hero_b->body, arc_mark(hero_b->body.arcSpeed, hero_b->body.arcPeak)))
    {
        set_slot_value(0x88, -1);
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            sprite_set_action(a_body, 0, 0x2031, 0);
            ((struct HeroSpriteBits *)&a_body->sprite->flags)->mode = 0;
        }
    }
    rate = (s16)b_body->rate;
    lead_far = rate * -8 + 0x4000;
    lead_mid = 0x4000 - rate * 4;
    near_edge = lead_mid;
    end = rate * 10 + 0x4000;

    if (b_body->progress < end)
        ((struct HeroFlagBits *)&b_body->flags)->active = 0;

    if ((b_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, lead_far))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_dim(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b_body, lead_mid, end))
    {
        u32 kind;

        set_body_part(b_body, 2, 0x18, 0, 0);
        kind = gWorld->mode & 0xC0;
        if (kind == 0x80)
            set_body_part(a_body, 1, 0x18, 0, 0);
        else if (kind == 0x40)
            set_body_part(a_body, 0xFF000000, 0x18, 0, 0);

        if ((gWorld->mode & 0xC0) != 0 && (((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(7, a_body, 0x2E, 0);
            obj_free_parts(b_body);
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
            b_body->timer = (b_body->timer & 0xFFF) | 0x3000;
        }
        else if ((((struct SysKeys3E *)gSys)->keys & 2) != 0)
        {
            body_set_pose(3, b_body, 0x2E, 0);
            obj_free_parts(b_body);
            obj_free_parts(a_body);
            world_mode_set_bit5();
            if (!world_mode_bit2_or_more())
            {
                if ((gWorld->flagsC & 8) != 0)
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
        if ((gWorld->flagsC & 8) != 0)
            frames_full(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        display_flush();
        obj_free_parts(b_body);
        obj_free_parts(a_body);
        goto after_zero;
    }

    if (b_body->progress > end)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2_or_more())
        goto after_zero;

    b_body->timer = (b_body->timer & 0xFFF) | 0x1000;
    obj_free_parts(a_body);
    if ((gWorld->flagsC & 8) != 0)
        frames_full(a_body, b_body, partner);
    else
        frames_full(a_body, b_body, partner);
    display_flush();
    obj_free_parts(b_body);
    body_set_pose(6, b_body, 0x2E, 0);

after_zero:
    {
        s32 tmode = b_body->timer >> 12;

        if (tmode != 0 && step_in_window(b_body, near_edge, end))
        {
            if (tmode == 2)
            {
                void (*fn)(struct HeroBody *);

                b_body->timer &= 0xFFF;
                fn = hero_b_go_to_a_speed;
                owner->state = fn;
                fn(owner);
                return;
            }
            if (tmode == 3)
            {
                void (*fn)(struct HeroBody *);

                b_body->timer &= 0xFFF;
                fn = hero_a_place_at_b;
                owner->state = fn;
                fn(owner);
                return;
            }
        }
    }

    if (step_reached(b_body, lead_mid))
    {
        set_cur_flags_both(0x40000000);
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            sprite_set_action(b_body, 0, 0x2060, 0);
            ((struct HeroSpriteBits *)&b_body->sprite->flags)->mode = 0;
        }
    }
    if (step_reached(b_body, end))
        set_cur_flags_both(0x40000000);

    if ((b_body->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            place_targets(b_body, a_body->targetX / 0x100 + a_body->ofsX, a_body->targetY / 0x100 + a_body->ofsY,
                          a_body->targetZ / 0x100 + a_body->ofsZ - 12, -1);
            set_motion_speed_aux(b_body, 0, 0x33);
        }
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            if (b_body->data->pose == -1)
                sprite_set_action(b_body, 6, 0x2000, 0);
            else
                sprite_set_action(b_body, 6, 0x204D, 0);
            ((struct HeroSpriteBits *)&b_body->sprite->flags)->mode = 1;
        }
        b_body->timer &= 0xFFF;
        owner->state = hero_b_step_scaled;
    }
}

/* Moves hero B down onto hero A's head: while B is below A's top (A's ofsZ), A's sprite is squashed
 * to B's height (scale 0x100 = full size, sound 0x7C when it starts). Once B's motion is done, B
 * takes pose 4 and goes on to hero_b_go_to_partner_height. */
void hero_b_step_scaled(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;
    s32 bZ;
    s32 aTop;

    step_motion_scaled(body_b);
    bZ = body_b->z / 0x100;
    aTop = body_a->ofsZ;
    if (bZ < aTop)
    {
        if (body_a->sprite->scale == 0x100)
            set_slot_value(0x7C, -1);
        body_a->sprite->scale = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(bZ << 8, aTop);
    }
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->pose == -1)
                sprite_set_action(body_b, 4, 0x2000, 0);
            else
                sprite_set_action(body_b, 4, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_go_to_partner_height;
    }
}

/* Once hero B's animation is done: plays sound 0x2B and sends B in a jump (action 5) to its partner's
 * target, arcing a bit above the partner's top (its ofsZ, or the frame height of a non-hero partner). */
void hero_b_go_to_partner_height(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_b = &world->heroB->body;
    struct HeroBody *partner = body->partner;
    s32 t;
    s32 x;
    s32 y;
    s32 z;
    s32 height;

    if (body_b->sprite->flags & HERO_SPRITE_ANIM_DONE)
    {
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            x = partner->targetX / 0x100 + partner->ofsX;
            y = partner->targetY / 0x100 + partner->ofsY;
            z = partner->targetZ / 0x100 + partner->ofsZ;
            place_targets(body_b, x, y, z, -1);
            if (partner == (struct HeroBody *)((u8 *)partner->data + 8))
            {
                height = partner->ofsZ;
            }
            else
            {
                find_frame_entry(partner, 0);
                height = partner->unk47;
            }
            t = partner->targetZ;
            if (t < 0)
                t += 0xFF;
            height += t >> 8;
            /* the arc's extra height: 3600 / (height^2 / 64 + 60) */
            t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0xE10, (height * height) / 64 + 0x3C);
            height += t;
            body_b->height = height;
            set_motion_offsets(body_b, 0x600);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->pose == -1)
                sprite_set_action(body_b, 5, 0x2000, 0);
            else
                sprite_set_action(body_b, 5, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body_b->timer = body_b->timer & 0xFFF;
        body->state = hero_b_partner_height_4c48;
    }
}

/* Steps hero B's partner-height move. Hero B's motion advances each frame; at the trigger steps it draws
 * the frames, and a key press inside the window (or reaching its end) starts the contact action. Once the
 * motion is done, both heroes get their sprite actions, mirror flags and poses back. */
void hero_b_partner_height_4c48(struct HeroBody *body)
{
    struct HeroBody *bodyA;
    struct Hero *heroB;
    struct HeroBody *bodyB;
    struct HeroBody *partner;
    s32 endStep;
    s32 fullStep;
    s32 rate;
    s32 lead10;
    s32 lead7;
    u32 actionCode;
    s32 linkResult;
    u16 spriteScale;
    u32 arcSpeed;
    u32 arcPeak;
    s32 peak;
    u32 passed;
    s32 progress;

    bodyA = &gWorld->heroA->body;
    heroB = gWorld->heroB;
    bodyB = &heroB->body;
    partner = body->partner;
    endStep = 0x4000;
    fullStep = 0x4000;
    step_motion(bodyB);
    rate = (s16)heroB->body.rate;
    lead10 = endStep - (((rate << 2) + rate) << 1);
    lead7 = endStep + rate * -7;
    endStep += (rate << 2) + rate;

    if (bodyB->progress < endStep)
        ((struct HeroFlagBits *)&bodyB->flags)->active = 0;

    if ((bodyB->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(bodyB, lead10))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_dim(bodyA, bodyB, partner);
        else
            frames_full(bodyA, bodyB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(bodyB, lead7, endStep))
    {
        set_body_part(bodyB, 2, 0x18, 0, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 2) != 0)
        {
            body_set_pose(1, bodyB, -0x2A, 0);
            obj_free_parts(bodyB);
            world_mode_set_bit5();
            if (!world_mode_bit2_or_more())
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(bodyA, bodyB, partner);
                else
                    frames_full(bodyA, bodyB, partner);
                display_flush();
            }
            bodyB->timer = (bodyB->timer & 0xFFF) | 0x2000;
        }
    }

    if ((bodyB->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(bodyB, endStep))
    {
        world_mode_set_bit5();
        bodyB->timer = (bodyB->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(bodyA, bodyB, partner);
        else
            frames_full(bodyA, bodyB, partner);
        display_flush();
        obj_free_parts(bodyB);
        goto after_zero;
    }

    if (bodyB->progress > endStep)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2_or_more())
        goto after_zero;

    bodyB->timer = (bodyB->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(bodyA, bodyB, partner);
    else
        frames_full(bodyA, bodyB, partner);
    display_flush();
    obj_free_parts(bodyB);
    body_set_pose(6, bodyB, -0x2A, 0);

after_zero:
    {
        s32 timerMode = bodyB->timer >> 12;

        if (timerMode != 0 && step_in_window(bodyB, fullStep, endStep))
        {
            if (timerMode > 1)
            {
                actionCode = 0x040A1189;
                ((struct HeroCcBits *)&bodyB->cc)->low = 0;
                bodyB->scale = 0x100;
            }
            else
            {
                actionCode = 0x040A1089;
                ((struct HeroCcBits *)&bodyB->cc)->low = 0;
                bodyB->scale = 0x100;
            }
            linkResult = resolve_contact_action(bodyB, partner, 0, 0, actionCode);
            bodyB->count++;
            if (!(actionCode & 0x10000) && linkResult == 1)
            {
                obj_slot_update(bodyB);
                return;
            }
            if (timerMode > 1)
                effect_spawn_at(0x2E10, bodyB->x / 0x100, bodyB->y / 0x100, bodyB->z / 0x100, partner);
            else
                effect_spawn_at(0x6E3, bodyB->x / 0x100, bodyB->y / 0x100, bodyB->z / 0x100, partner);
            bodyB->timer &= 0xFFF;
            ((struct HeroFlagBits *)&bodyB->flags)->active = 1;
        }
    }

    spriteScale = bodyA->sprite->scale;
    if (bodyA->sprite->scale <= 0xFF)
    {
        bodyA->sprite->scale = spriteScale + 8;
        if (bodyA->sprite->scale > 0x100)
            bodyA->sprite->scale = 0x100;
    }

    arcSpeed = bodyB->arcSpeed;
    arcPeak = bodyB->arcPeak;
    peak = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(arcPeak << 14, arcSpeed);
    // The arc's peak lies between the progress before this step and after it.
    if (bodyB->step > peak)
    {
        passed = 0;
        goto fail;
    }
    progress = bodyB->progress;
    passed = 1;
    if (progress >= peak)
        goto done;
fail:
    passed = 0;
done:
    if (passed)
    {
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            if (bodyB->data->pose == -1)
                sprite_set_action(bodyB, 6, 0x2000, 0);
            else
                sprite_set_action(bodyB, 6, 0x204D, 0);
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 1;
        }
    }

    if (step_reached(bodyB, 0x4000))
    {
        set_slot_value(0x55, -1);
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            sprite_set_action(bodyB, 6, 0x2060, 0);
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
    }

    if ((bodyB->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        struct HeroData *data;
        struct HeroSprite *sprite;
        s16 *span;
        s32 mirror;

        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            data = bodyA->data;
            place_targets(bodyA, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start(bodyA, 0x300);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->data->pose == -1)
                sprite_set_action(bodyA, 0, 0x2002, 0);
            else
                sprite_set_action(bodyA, 0, 0x204F, 0);
            sprite = bodyA->sprite;
            mirror = 0;
            span = &bodyA->spanA;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirrorFlags)->mirror = mirror;
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            data = bodyB->data;
            place_targets(bodyB, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            bodyB->height = bodyB->targetZ / 0x100 + 0x28;
            set_motion_offsets(bodyB, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->state = 0;
            start_action_4(bodyB);
        }
    }
}
