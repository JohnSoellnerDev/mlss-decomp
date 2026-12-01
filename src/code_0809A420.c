#include "global.h"
#include "ram_routines.h"

struct HalfBit2
{
    u16 lo : 2;
    u16 bit2 : 1;
    u16 hi : 13;
};

struct HalfBit0
{
    u16 bit0 : 1;
    u16 hi : 15;
};

struct HeroSprite
{
    u16 unk0;
    s16 unk2;
    u8 filler04[0x0C - 0x04];
    u16 unkC;
    u16 unkE;
    u8 filler10[0x12 - 0x10];
    u8 flags;
    u8 filler13[0x16 - 0x13];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 filler1F[0x21 - 0x1F];
    u8 unk21;
};

/* A sprite attached to a body (kept in its unkA8), drawn at the body's sprite position. */
struct PoseTimer
{
    u16 unk0;                   /* screen x */
    u16 unk2;                   /* screen y */
    u8 filler4[0x0E - 0x04];
    u16 unkE;                   /* draw order, like HeroSprite.unkE */
};

/* HeroSprite.flags: the current animation has ended */
#define POSE_FLAG_ANIM_END 8

/* HeroSprite.unkE: a sprite's draw order; SPRITE_ORDER_DEFAULT unless placed against another. */
#define SPRITE_ORDER_DEFAULT 0x400

/* HeroBody.flags bit: state_stack_advance_progress has reached the end (progress > 0x3FFF) */
#define BODY_FLAG_PROGRESS_DONE 0x20
#define PROGRESS_FULL 0x4000

struct SpriteBit4
{
    u8 low : 4;
    u8 bit4 : 1;
    u8 high : 3;
};

struct ModeByte
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct BodyFlagBits
{
    u8 low : 5;
    u8 bit5 : 1;
    u8 high : 2;
};

/* HeroBody.style bits, read through the body pointer */
struct StyleBits
{
    u8 filler0[0x77];
    u8 low : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct LinkBits11
{
    u8 filler0[0x11];
    u8 lo2 : 2;
    u8 mode : 2;
    u8 hi : 4;
};

struct HeroBody;

typedef void (*BodyFunc)(struct HeroBody *);

struct BodyData
{
    u8 filler0[0xD8];
    s32 unkD8;
    s32 height;
    s32 unkE0;
    u8 filler0E4[0xEC - 0xE4];
    s16 poseOfs;
    u8 filler0EE[0xF6 - 0xEE];
    s16 hp;
};

struct HeroBody
{
    u8 filler0[0x08];
    struct HeroSprite *sprite;
    void **parts;   // list of extra sprite parts (each node starts with its next pointer)
    s32 x;
    s32 y;
    s32 z;
    s16 unk1C;
    s16 unk1E;
    u16 unk20;
    u8 filler22[0x28 - 0x22];
    struct BodyData *data;
    struct HeroBody *partner;
    struct HeroBody *child;
    u8 *unk34;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
    BodyFunc state;
          BodyFunc subState;  /* the state run_sub_state calls each frame */
    u8 filler54[0x58 - 0x54];
    BodyFunc unk58;
    BodyFunc unk5C;
    BodyFunc unk60;
    u8 filler64[0x68 - 0x64];
    BodyFunc spriteCallback;
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 filler75;
    u8 unk76;
    u8 style;
    u8 unk78;
    u8 flags;           /* BODY_FLAG_* */
    u16 progressStep;   /* added to progress each frame (scaled by unk7C / 0x100) */
    u16 unk7C;
    u16 progress;       /* state_stack_advance_progress: 0 up to 0x4000 */
    u8 filler80[0x84 - 0x80];
    s32 startX;
    s32 startY;
    s32 unk8C;
    u8 filler90[0x94 - 0x90];
    u32 unk94;
    u32 unk98;
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    s32 unkA8;
    u16 counter;
    s16 unkAE;
    s16 unkB0;
    u16 unkB2;
};

/* A sprite part in a trail's list. A body is a node too: HeroBody.parts is its next and x/y its
   position, so the list walk starts at &body->parts. */
struct TrailNode
{
    struct TrailNode *next;
    s32 x;
    s32 y;
};

void step_motion_scaled(struct HeroBody *body);
u32 partner_link_update(struct HeroBody *obj, struct HeroBody *partner, u32 mode);
u32 lookup_slot(struct HeroBody *body, u32 arg);
void obj_list_remove(struct HeroBody *body);
void step_motion(struct HeroBody *body);
void *spawn_obj_by_id(u32 id, u32 a, u32 b, u32 c);
void sprite_entry_update(void *node);
void obj_load_record(void *rec, u32 a, u32 b, u32 c, u32 d);
void change_item_count(u32 item, u32 count);
void set_slot_value(u32 id, s32 value);
u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
extern u16 gUnk_0200004A; /* WINOUT shadow in EWRAM (REG_BUF_WINOUT) */
extern u16 gUnk_02000052; /* BLDALPHA shadow in EWRAM (REG_BUF_BLDALPHA) */
extern const u16 gActionCodes[];
extern u32 gPoseTable[];

struct ModelCtx
{
    u8 filler0[0x28];
    u16 unk28;
    u16 unk2A;
};

extern struct ModelCtx *gModelCtx;
extern u8 *gWorkBuf;
extern u8 gUnk_02000460[];

struct Hero;

struct World
{
    u8 filler0[0x0C];
    u8 unkC;
    u8 filler0D[0x70 - 0x0D];
    struct Hero *heroA;
    struct Hero *heroB;
    u8 filler78[0x24C - 0x78];
    struct HeroBody *focus;
};

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

extern struct World *gWorld;

static inline void *focus_obj(void)
{
    return gWorld->focus;
}

void on_arrive(struct HeroBody *body);
void obj_list_push_default(struct HeroBody *body);
void task_create_list_48(void (*fn)(), struct HeroBody *body);
void update_layer_tiles(void);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void follow_hero_anim(struct HeroBody *body);
void spawn_child_anim(struct HeroBody *body);
void state_stack_advance_progress(struct HeroBody *body);
struct HeroBody *obj_spawn_linked(struct HeroBody *parent, u32 kind, u32 value);
void start_anim1(struct HeroBody *body);
void sprite_set_action(struct HeroBody *body, u32 action, u32 arg, u32 extra);
void obj_release(void *obj);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_speed_aux(struct HeroBody *body, u32 speed, u32 aux);
s32 obj_last_y(void *obj);
s32 obj_last_x(void *obj);
void set_motion_start(struct HeroBody *body, u32 value);
void obj_detach_active(void *obj);
void obj_release_node(void *node);
u32 lookup_part(struct HeroBody *body, u32 arg1, u32 arg2);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);
void approach_partner(struct HeroBody *body);
void focus_follow_step_toward_partner(struct HeroBody *body);

void spawn_trail_part(struct HeroBody *body);
void trail_follow_partner(struct HeroBody *body);
void begin_tile_update(struct HeroBody *body);
u32 lookup_part_or_wait(struct HeroBody *body, u32 arg1, u32 arg2);
u32 unknown_part_steps_0809a7dc(struct HeroBody *body);
u32 sub_0809A7E8(struct HeroBody *body);
u32 sub_0809A7F4(struct HeroBody *body);
void update_pose_if_shown(struct HeroBody *body);
void start_anim6_then_effect(struct HeroBody *body);
void start_approach_anim2(struct HeroBody *body);
void run_sub_state(struct HeroBody *body);
void reset_anim2_then_9c85(struct HeroBody *body);
void effect_0d26_then_wait(struct HeroBody *body);
void anim8_when_shown(struct HeroBody *body);
void anim9_when_shown(struct HeroBody *body);
void anim10_when_shown(struct HeroBody *body);
void spawn_child_pose(struct HeroBody *body);
void child_jump_to_pose(struct HeroBody *body);
void apply_velocity_step(struct HeroBody *body);
u32 try_lookup_slot(struct HeroBody *body, u32 arg);
u32 finish_and_remove(struct HeroBody *body);
void draw_if_visible(struct HeroBody *body);
void follow_focus_then_pose(struct HeroBody *body);
void update_pose_if_shown_b(struct HeroBody *body);
u32 set_pose_mode_6_or_7(struct HeroBody *body);
u32 set_pose_mode_0_or_1(struct HeroBody *body);
void move_and_remove_offscreen(struct HeroBody *body);
void anim2_then_play_flag1(struct HeroBody *body);
void play_anim_by_flag1(struct HeroBody *body);
void play_anim_by_flag2(struct HeroBody *body);
void spawn_two_children(struct HeroBody *body);
void update_pose_timers(struct HeroBody *body);
void init_random_timer(struct HeroBody *body);
void seek_hero(struct HeroBody *body);
void fall_and_release(struct HeroBody *body);
void place_at_focus_y(struct HeroBody *body);
void update_pair_link(struct HeroBody *body);
void hide_and_reset_slot(struct HeroBody *body);
void random_timers_init(struct HeroBody *body);
u32 part_step_start_anim_mode2(struct HeroBody *body);
void clear_state(struct HeroBody *body);
void start_anim_mode2(struct HeroBody *body);
void start_anim_mode3(struct HeroBody *body);
void start_anim4_fx(struct HeroBody *body);
void start_anim_by_hero(struct HeroBody *body);
void start_anim_by_partner(struct HeroBody *body);
void fx_then_stop(struct HeroBody *body);
void choose_hero_target(struct HeroBody *body);
void rise_stop(struct HeroBody *body);
void wait_child_gone(struct HeroBody *body);

struct HeroBody *obj_spawn(void *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void *sprite_node_alloc(s32 x, s32 y, s32 z);
/* Once the sprite's animation flag (bit 3) is set: switches to action 0xB, spawns effect 0xD5F at
   the target and a trail child up and to the left of it that gets the body's partner and 19
   sprite parts and follows the partner (trail_follow_partner). The body goes on to
   begin_tile_update, and sound 0x8C plays. */
void spawn_trail_part(struct HeroBody *body)
{
    struct HeroBody *trail;
    void **node;
    void *head;
    s32 i;

    if (body->sprite->flags & 0x8) {
        sprite_set_action(body, 0xB, 0, 0);
        effect_spawn_at(0xD5F, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        trail = obj_spawn(body->data, 0, body->targetX / 0x100 - 0x14, body->targetY / 0x100 - 8,
                          body->targetZ / 0x100, 1, 1);
        body->child = trail;
        trail->unk9C = 0;
        trail->unk6C = body->unk6C;
        trail->partner = body->partner;
        trail->startX = trail->x;
        trail->startY = trail->y;
        trail->unkAE = 0;
        for (i = 0; i < 19; i++)
        {
            node = sprite_node_alloc(trail->targetX, trail->targetY, trail->targetZ);
            head = trail->parts;
            *node = head;
            trail->parts = node;
        }
        trail->state = trail_follow_partner;
        body->state = begin_tile_update;
        set_slot_value(0x8C, -1); /* plays sound 0x8C */
    }
}

struct TrailNode *sprite_node_release(struct TrailNode *node);
struct Hero *active_candidate(struct BodyData *data);
void sound_stop_song(u32 song);
/* One frame of a trail's orbit around its start point: the radius (unk9C, 8.8) grows by its speed
   (unkAE, +0x14 a frame), and the trail nodes are laid out on an ellipse around the start, trimmed
   where a node's y reaches 0x4000. The body links to its partner (or the partner's active candidate)
   when the radius reaches the partner's distance, and is released once the radius passes 0xC7. */
void trail_follow_partner(struct HeroBody *body)
{
    struct TrailNode *node;
    struct TrailNode *prev;
    struct HeroBody *partner;
    struct Hero *cand;
    s32 *centerX;
    s32 *centerY;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *radiusSpeed;

    radiusSpeed = (u16 *)&body->unkAE;
    *radiusSpeed += 0x14;
    body->unk9C += body->unkAE;
    radius = body->unk9C / 0x100;
    node = (struct TrailNode *)&body->parts;
    prev = node;
    centerX = &body->startX;
    centerY = &body->startY;
    i = 0;
    while (node != 0)
    {
        angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i * 0x60, 0x14) + 0x50;
        node->x = body->startX + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = *centerY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = sprite_node_release(node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = body->partner;
    dxp = (partner->targetX - *centerX) / 0x100;
    dyp = (partner->targetY - *centerY) / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->targetZ >= 0 && partner->targetZ <= 0x7FF
        && (partner->unk76 & 0x80) == 0)
    {
        partner_link_update(body, partner, 0xFF);
    }
    cand = active_candidate(partner->data);
    if (cand != 0)
    {
        partner = &cand->body;
        dxp = (partner->targetX - *centerX) / 0x100;
        dyp = (partner->targetY - *centerY) / 0x100;
        dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->targetZ >= 0 && partner->targetZ <= 0x7FF
            && (cand->body.unk76 & 0x80) == 0)
        {
            partner_link_update(body, partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        sound_stop_song(0x8C);
        obj_release(body);
    }
}

/* Starts the tile update: restores OBJ palette 15 from the copy saved in gWorkBuf + 0x3CD0, saves the
 * model context's palette-owner mask (unk2A) in unk28 and sets every owner bit, starts update_layer_tiles
 * to put them back when the owner's trail ends, and moves the body on to update_pose_if_shown. */
void begin_tile_update(struct HeroBody *body)
{
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gUnk_02000460, gWorkBuf + 0x3CD0, 0x20);
    gModelCtx->unk28 = gModelCtx->unk2A;
    gModelCtx->unk2A |= 0xFFFF;
    task_create_list_48(update_layer_tiles, body);
    body->state = update_pose_if_shown;
}


/* Saves the hero's current state as its sub-state, then looks up the part. If nothing is found, the hero waits in
   run_sub_state, which keeps running the saved sub-state until the state changes. Returns the lookup result. */
u32 lookup_part_or_wait(struct HeroBody *body, u32 arg1, u32 arg2)
{
    u32 found;

    body->subState = body->state;
    found = lookup_part(body, arg1, arg2);
    if (found == 0)
        body->state = run_sub_state;
    return found;
}

/* Step that moves the hero body on to start_anim6_then_effect (sprite action 6, then its effect). Returns 1 (step done). */
u32 unknown_part_steps_0809a7dc(struct HeroBody *body)
{
    body->state = start_anim6_then_effect;
    return 1;
}

/* Hero step: switches the body to start_approach_anim2, which starts the approach animation (action 2) and then hands over to approach_partner; returns 1 (step done). */
u32 sub_0809A7E8(struct HeroBody *body)
{
    body->state = start_approach_anim2;
    return 1;
}

/* Entry step: moves the hero into reset_anim2_then_9c85, which plays sprite action 2 and resets the counter. */
u32 sub_0809A7F4(struct HeroBody *body)
{
    body->state = reset_anim2_then_9c85;
    return 1;
}

/* Hero step: once the hero's sprite has finished its animation (flag 8), the hero arrives. */
void update_pose_if_shown(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
        on_arrive(body);
}

/* Plays sprite action 6 on the body, then waits in effect_0d26_then_wait until the sprite is shown and spawns effect 0xD26. */
void start_anim6_then_effect(struct HeroBody *body)
{
    sprite_set_action(body, 6, 0, 0);
    body->state = effect_0d26_then_wait;
}

/* Starts approach_partner: plays action 2, resets the step counter and takes the body's current target
 * as the start of the walk. */
void start_approach_anim2(struct HeroBody *body)
{
    sprite_set_action(body, 2, 0, 0);
    body->counter = 0;
    body->startX = body->targetX;
    body->startY = body->targetY;
    body->state = approach_partner;
}

/* Runs the body's sub-state once a frame. When the body's state changes during that call, the new
   state becomes the sub-state and this function stays as the state. When the sprite's unk21 runs
   out, plays action 5 and hands control to the sub-state. */
void run_sub_state(struct HeroBody *body)
{
    BodyFunc prevState = body->state;

    if (body->subState != 0)
        body->subState(body);
    if (prevState != body->state)
    {
        body->subState = body->state;
        body->state = run_sub_state;
    }
    if (body->sprite->unk21 == 0)
    {
        sprite_set_action(body, 5, 0, 0);
        body->state = body->subState;
    }
}

/* Starts the approach animation (sprite action 2): the counter restarts, the start position is set
   to the target, and the state moves on to focus_follow_step_toward_partner. Same as start_approach_anim2. */
void reset_anim2_then_9c85(struct HeroBody *body)
{
    sprite_set_action(body, 2, 0, 0);
    body->counter = 0;
    body->startX = body->targetX;
    body->startY = body->targetY;
    body->state = focus_follow_step_toward_partner;
}

/* Once the sprite's flag 8 is set: plays action 7, spawns effect 0xD26 at the body's target position and waits in anim8_when_shown. */
void effect_0d26_then_wait(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 7, 0, 0);
        effect_spawn_at(0xD26, body->targetX / 0x100, body->targetY / 0x100,
                        body->targetZ / 0x100, body);
        body->state = anim8_when_shown;
    }
}

/* Waits until the body's sprite shows its pose (flag 8), then plays action 8 and moves on to
   anim9_when_shown. */
void anim8_when_shown(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 8, 0, 0);
        body->state = anim9_when_shown;
    }
}

/* Once the sprite's flag 8 is set (shown): plays action 9 and waits in anim10_when_shown. */
void anim9_when_shown(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 9, 0, 0);
        body->state = anim10_when_shown;
    }
}

/* Once the sprite has flag 8 (its animation has been shown), plays action 0xA of the launch
 * sequence (after anim9_when_shown) and hands over to spawn_trail_part. */
void anim10_when_shown(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 0xA, 0, 0);
        body->state = spawn_trail_part;
    }
}

/* When the body's sprite has flag 8, plays its launch action and effect at the target, spawns its child
   item (kind 0x40D7 for the special item, where unk9C < 0; otherwise one picked by unk9C's low bits),
   copies the body's settings into the child, and starts the child's hop to the pose. */
void spawn_child_pose(struct HeroBody *body)
{
    struct HeroBody *child;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;

    if (body->sprite->flags & 8)
    {
        if ((body->unk98 & 2) == 0)
            sprite_set_action(body, 6, 0, 0);
        else
            sprite_set_action(body, 8, 0, 0);
        body->state = update_pose_if_shown_b;
        if (body->unk9C < 0)
            effect_spawn_at(0xF69, body->targetX / 0x100, body->targetY / 0x100,
                            body->targetZ / 0x100, body);
        else
            effect_spawn_at(0xF75, body->targetX / 0x100, body->targetY / 0x100,
                            body->targetZ / 0x100, body);
        spawnX = body->targetX / 0x100 - 0x12;
        spawnY = body->targetY / 0x100 + 1;
        spawnZ = body->targetZ / 0x100 + 0x1D;
        if (body->unk9C < 0)
            child = obj_spawn(body->data, 0x40D7, spawnX, spawnY, spawnZ, 1, 1);
        else
            child = obj_spawn(body->data, (body->unk9C & 0x7F) + 0x4188, spawnX, spawnY, spawnZ, 1, 1);
        body->child = child;
        child->partner = body->partner;
        child->spriteCallback = on_arrive;
        child->unk6C = body->unk6C;
        obj_list_push_default(child);
        child->unk74 = 0xFF;
        ((struct StyleBits *)child)->bit6 = ((struct StyleBits *)body)->bit6;
        ((struct StyleBits *)child)->bit5 = ((struct StyleBits *)body)->bit5;
        child->unk9C = body->unk9C;
        child->unkA0 = body->unkA0;
        child->unkA4 = body->unkA4;
        child->unkA8 = body->unkA8;
        child->unk98 = body->unk98;
        if (body->unk9C < 0)
        {
            child->unk60 = (BodyFunc)try_lookup_slot;
            child->unk78 = (child->unk78 & 0x1F) | 0x20;
            set_slot_value(0x85, -1);
        }
        else
        {
            child->unk58 = (BodyFunc)finish_and_remove;
            child->unk5C = (BodyFunc)finish_and_remove;
            child->unk60 = (BodyFunc)try_lookup_slot;
            child->unk78 = (child->unk78 & 0x1F) | 0x20;
            set_slot_value(0x85, -1);
        }
        child_jump_to_pose(child);
    }
}

u32 jump_velocity(s16 *dx, s16 *dy, s16 *dh, s32 dX, s32 dY, s32 dH, s32 a, s32 b, s32 c, s32 d);
/* Starts a child item's hop toward its target pose. The launch point lies on the line from the target
   toward the partner, pushed out by the variant's arc bias; the peak height depends on the variant
   (unk98 & 3), and jump_velocity works out the launch velocity. apply_velocity_step flies it from there. */
void child_jump_to_pose(struct HeroBody *body)
{
    struct HeroBody *partner = body->partner;
    struct BodyData *partnerData = partner->data;
    s32 dx = (partnerData->unkD8 - body->targetX) / 4;
    s32 dy = (partnerData->height - body->targetY) / 4;
    s32 dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy);
    s32 arcBias;
    s32 peakZ;
    s32 riseHeight;
    s32 gravity;

    if ((body->unk98 & 4) == 0)
    {
        switch ((s32)body->unk98 & 3)
        {
        case 0:
            arcBias = -0x20;
            break;
        case 1:
            arcBias = -0x20;
            break;
        case 2:
            arcBias = 0;
            break;
        case 3:
            arcBias = 0;
            break;
        }
    }
    else
    {
        switch ((s32)body->unk98 & 3)
        {
        case 0:
            arcBias = 0x28;
            break;
        case 1:
            arcBias = 0x28;
            break;
        case 2:
            arcBias = 0x10;
            break;
        case 3:
            arcBias = 0x10;
            break;
        }
    }
    body->startX = body->targetX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * ((arcBias << 6) + dist), dist) * 4;
    body->startY = body->targetY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * ((arcBias << 6) + dist), dist) * 4;
    body->unk8C = partner->data->unkE0 + 0x400;
    switch ((s32)body->unk98 & 3)
    {
    case 0:
        peakZ = 0x38;
        break;
    case 1:
        peakZ = 0x38;
        break;
    case 2:
        peakZ = 0x28;
        break;
    case 3:
        peakZ = 0x28;
        break;
    }
    riseHeight = (peakZ << 8) - body->targetZ;
    if (riseHeight <= 0)
        riseHeight = 1;
    switch ((s32)body->unk98 & 3)
    {
    case 0:
        gravity = 0x500;
        break;
    case 1:
        gravity = 0x500;
        break;
    case 2:
        gravity = 0x400;
        break;
    case 3:
        gravity = 0x400;
        break;
    }
    body->unk94 = jump_velocity(&body->unkAE, &body->unkB0, (s16 *)&body->unkB2, body->startX - body->targetX,
                                body->startY - body->targetY, body->unk8C - body->targetZ, riseHeight, gravity, 0x100, 0);
    body->state = apply_velocity_step;
}

/* One frame of a spawned item's hop: adds gravity (unk94) to the z speed (unkB2), moves by the
   x/y/z speed (unkAE/unkB0/unkB2) and spins the sprite for the special kind (unk9C < 0). Landing on
   the ground height (unk8C) plays sound 0x6A; the first landing (bit 2 of unk98) restarts the jump
   from the start position, the second releases the item. */
void apply_velocity_step(struct HeroBody *body)
{
    body->unkB2 += body->unk94;
    body->x += body->unkAE;
    body->y += body->unkB0;
    body->z += (s16)body->unkB2;
    if (body->unk9C < 0)
        body->sprite->unkC += 0xA00;
    if (body->unk8C >= body->z)
    {
        /* the sprite's kind: unk16, plus the low 4 bits of unk1E as bits 12-15, plus 0x1000 */
        u32 spriteKind = body->sprite->unk16 | ((((u32)body->sprite->unk1E << 28) >> 16) + 0x1000);

        if (spriteKind == 0x40D7)
            set_slot_value(0x6A, -1);
        else
            set_slot_value(0x6A, -1);
        if (!(body->unk98 & 4))
        {
            body->unk98 |= 4;
            body->x = body->startX;
            body->y = body->startY;
            body->z = body->unk8C;
            body->state = child_jump_to_pose;
        }
        else
            obj_release(body);
    }
}


/* Looks up the body's slot. When there is none, the body is dropped: it moves off screen and
   removes itself (state move_and_remove_offscreen), its unkAE is halved, its unkB0 and unkB2 are
   cleared, and it leaves the object list. Returns 0 in either case. */
u32 try_lookup_slot(struct HeroBody *body, u32 arg)
{
    u32 found = lookup_slot(body, arg);

    if (found == 0)
    {
        body->state = move_and_remove_offscreen;
        body->unkAE = body->unkAE / 2;
        body->unkB0 = found;
        body->unkB2 = found;
        obj_list_remove(body);
    }
    return 0;
}


/* Last step of a hero body that has reached its target: gives the player back the item it carries
 * (the low 7 bits of unk9C), plays the effect at the target, sets slot 0x152 and releases the body. */
u32 finish_and_remove(struct HeroBody *body)
{
    change_item_count(body->unk9C & 0x7F, 1);
    effect_spawn_at(0xF93, body->targetX / 0x100, body->targetY / 0x100,
                    body->targetZ / 0x100, body);
    set_slot_value(0x152, -1);
    obj_release(body);
    return 0;
}


/* Once the sprite's current animation has ended, the body has arrived: calls on_arrive. */
void update_pose_if_shown_b(struct HeroBody *body)
{
    if (body->sprite->flags & POSE_FLAG_ANIM_END)
        on_arrive(body);
}

/* Sets the body to play its arrival animation (anim2_then_play_flag1) and its arrival handler (on_arrive).
   Its unk98 is 7 unless the partner has no pose offset (-1), in which case it is 6. Always returns 1. */
u32 set_pose_mode_6_or_7(struct HeroBody *body)
{
    body->state = anim2_then_play_flag1;
    body->spriteCallback = on_arrive;
    if (body->partner->data->poseOfs == -1)
        body->unk98 = 6;
    else
        body->unk98 = 7;
    return 1;
}


/* Sets the body to play its arrival animation (anim2_then_play_flag1). Its unk98 is 1 unless the
   partner has no pose offset (-1), in which case it is 0. Always returns 1. */
u32 set_pose_mode_0_or_1(struct HeroBody *body)
{
    u32 mode;

    body->state = anim2_then_play_flag1;
    body->spriteCallback = on_arrive;
    mode = 1;
    if (body->partner->data->poseOfs == -1)
        body->unk98 = 0;
    else
        body->unk98 = mode;
    return mode;
}


/* Moves a thrown body by its x and z speeds (z loses 0x5E a frame) and releases it once it is
 * below the bottom edge (screen y > 0x110) or left of the screen (screen x < -0x10). */
void move_and_remove_offscreen(struct HeroBody *body)
{
    s32 screen[3];

    body->x = body->targetX + body->unkAE;
    body->z = body->targetZ + (s16)body->unkB2;
    body->unkB2 -= 0x5E;
    screen[0] = body->x / 0x100;
    screen[1] = body->y / 0x100;
    screen[2] = body->z / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    if (screen[1] > 0x110)
        obj_release(body);
    else if (screen[0] < -0x10)
        obj_release(body);
}


/* Plays sprite action 2 on body, then moves body on to play_anim_by_flag1. */
void anim2_then_play_flag1(struct HeroBody *body)
{
    sprite_set_action(body, 2, 0, 0);
    body->state = play_anim_by_flag1;
}

/* Waits for the body's sprite flag 8 (set when its animation ends), then starts action 3, or 4 when
   unk98 bit 0 is set, plays sound 0x88 and hands over to play_anim_by_flag2. */
void play_anim_by_flag1(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        if (!(body->unk98 & 1))
            sprite_set_action(body, 3, 0, 0);
        else
            sprite_set_action(body, 4, 0, 0);
        set_slot_value(0x88, -1);
        body->state = play_anim_by_flag2;
    }
}


/* Once the body's sprite has reached the end of its animation (flags bit 3), plays action 5, or action 7
 * when unk98 bit 1 is set, then hands over to spawn_child_pose. */
void play_anim_by_flag2(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        if (!(body->unk98 & 2))
            sprite_set_action(body, 5, 0, 0);
        else
            sprite_set_action(body, 7, 0, 0);
        body->state = spawn_child_pose;
    }
}


/* Once start_anim4_fx's animation has finished: holds action 5 of 0x40BE and spawns two linked
 * children with art 0x40C0, one per hero (unk20 = 0 / 1), each starting on its hero's first pose
 * record in gPoseTable (rows of 18 pointers per hero) and running init_random_timer. Then plays sound
 * 0x15D, spawns effect 0x2C7D at the body and goes on to random_timers_init. */
void spawn_two_children(struct HeroBody *body)
{
    BodyFunc childInit;
    struct HeroBody *child;
    u32 childArt;

    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 5, 0x40BE, 0);
        ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        childArt = 0x40C0;

        child = obj_spawn_linked(body, childArt, 0);
        ((struct HalfBit0 *)&child->flags)->bit0 = 1;
        ((struct HalfBit2 *)&child->flags)->bit2 = 1;
        childInit = init_random_timer;
        child->state = childInit;
        childInit(child);
        child->unk34 = (u8 *)gPoseTable[0];          /* hero 0's first pose record */
        child->unk20 = 0;

        child = obj_spawn_linked(body, childArt, 0);
        ((struct HalfBit0 *)&child->flags)->bit0 = 1;
        ((struct HalfBit2 *)&child->flags)->bit2 = 1;
        child->state = childInit;
        childInit(child);
        child->unk34 = (u8 *)gPoseTable[18];         /* hero 1's first pose record */
        child->unk20 = 1;

        set_slot_value(0x15D, -1);
        effect_spawn_at(0x2C7D, body->x / 0x100, body->y / 0x100, body->z / 0x100, body);
        body->state = random_timers_init;
    }
}

/*
 * Idle loop of a body with up to two children (the child and its child); ends when there is no child.
 * Plays sound 0x15D every 30-69 frames and effect 0x2C7D every 50-59 frames. A child carrying an
 * attached sprite (unkA8) is drawn just in front of its partner with the attached sprite just behind
 * it, at the same spot. When only one of the two has one, the other is ordered against it by y; when
 * neither has one, both take SPRITE_ORDER_DEFAULT.
 */
void update_pose_timers(struct HeroBody *body)
{
    struct HeroBody *child;
    struct HeroBody *grand;
    struct PoseTimer *attached;
    s32 soundTimer;
    s32 placed;

    if (body->child == 0)
    {
        body->state = 0;
        return;
    }
    soundTimer = (u16)body->unkAE - 1;
    body->unkAE = soundTimer;
    if ((soundTimer << 16) < 0)
    {
        set_slot_value(0x15D, -1);
        body->unkAE = rand_below(40, mt19937_next()) + 30;
    }
    if (--body->unkA8 < 0)
    {
        effect_spawn_at(0x2C7D, body->x / 0x100, body->y / 0x100, body->z / 0x100, body);
        body->unkA8 = rand_below(10, mt19937_next()) + 50;
    }
    /* bit 0: the child was placed by its attached sprite, bit 1: the grandchild */
    placed = 0;
    child = body->child;
    attached = (struct PoseTimer *)child->unkA8;
    if (attached != 0)
    {
        u16 partnerOrder = child->partner->sprite->unkE;

        child->sprite->unkE = partnerOrder + 1;
        attached->unkE = partnerOrder - 1;
        attached->unk0 = child->sprite->unk0;
        attached->unk2 = child->sprite->unk2;
        placed = 1;
    }
    grand = body->child->child;
    if (grand != 0 && grand->unkA8 != 0)
    {
        struct PoseTimer *grandAttached = (struct PoseTimer *)grand->unkA8;
        u16 grandPartnerOrder = grand->partner->sprite->unkE;

        grand->sprite->unkE = grandPartnerOrder + 1;
        grandAttached->unkE = grandPartnerOrder - 1;
        grandAttached->unk0 = grand->sprite->unk0;
        grandAttached->unk2 = grand->sprite->unk2;
        placed |= 2;
    }
    switch (placed)
    {
    case 0:
        body->child->sprite->unkE = SPRITE_ORDER_DEFAULT;
        if (body->child->child != 0)
            body->child->child->sprite->unkE = SPRITE_ORDER_DEFAULT;
        break;
    case 1:
        if (body->child->child != 0)
        {
            if (body->child->y < body->child->child->y)
                body->child->child->sprite->unkE = body->child->sprite->unkE - 3;
            else
                body->child->child->sprite->unkE = body->child->sprite->unkE + 1;
        }
        break;
    case 2:
        if (body->child->child->y < body->child->y)
            body->child->sprite->unkE = body->child->child->sprite->unkE - 3;
        else
            body->child->sprite->unkE = body->child->child->sprite->unkE + 1;
        break;
    }
}


/* Sets the hero body up to wait: no partner, sprite action 0 with flags 0x40C0, mode 1, and a
   random timer in unk1C (0x14 plus a random value from mt19937). Its state becomes
   hide_and_reset_slot, with unk74 at 0x7F. */
void init_random_timer(struct HeroBody *body)
{
    body->partner = 0;
    body->unkA8 = 0;
    sprite_set_action(body, 0, 0x40C0, 0);
    ((struct ModeByte *)&body->sprite->flags)->mode = 1;
    body->unk1C = rand_below(0, mt19937_next()) + 0x14;
    body->unk1E = 0;
    body->unk74 = 0x7F;
    body->state = hide_and_reset_slot;
}


/* Looks for a free hero close to this body (in the two hero slots 6 and 7): when one is near enough and not yet attached, it pairs with the hero and spawns the link sprite. Without a partner, a body with the pose flag set rolls a new pose from its pose table, or starts its pose-change action once the countdown runs out. */
void seek_hero(struct HeroBody *body)
{
    s32 i;
    struct Hero *hero;
    struct HeroBody *heroBody;
    struct HeroSprite *link;
    u32 frame;
    u32 moveMode;

    if (body->partner != 0)
        return;
    step_motion(body);
    for (i = 0; i < 2; i++)
    {
        s32 dx;
        s32 dy;
        s32 dx16;
        s32 dy8;
        s32 dist;

        hero = ((struct { u8 filler0[0x58]; struct Hero *slots[8]; } *)gWorld)->slots[i + 6];
        heroBody = &hero->body;
        if ((heroBody->unk76 & 6) != 2)
            continue;
        if (heroBody->targetZ < 0)
            continue;
        dx = body->targetX - heroBody->targetX;
        if (dx < 0)
            dx += 0xF;
        dx16 = dx >> 4;
        dy = body->targetY - heroBody->targetY;
        if (dy < 0)
            dy += 7;
        dy8 = dy >> 3;
        dist = dx16 * dx16 + dy8 * dy8;
        if (dist > 0x6400 || heroBody->targetZ != 0)
            continue;
        if (heroBody->state == 0 || (s16)heroBody->unkB2 > 0)
            heroBody->unkB2 = 0;
        link = spawn_obj_by_id(0x40C1, 0, 2, 1);
        sprite_entry_update(link);
        frame = ((u8 *)body->sprite)[0x23] + 1;
        if (frame == ((u8 *)body->sprite)[0x25])
            frame = 0;
        obj_load_record(link, 0, frame, 0, 0);
        body->unkA8 = (s32)link;
        ((struct LinkBits11 *)link)->mode = 1;
        link->unk0 = body->sprite->unk0;
        link->unk2 = body->sprite->unk2;
        link->unkE = heroBody->sprite->unkE - 1;
        gUnk_02000052 = 0x1000;
        body->partner = heroBody;
        heroBody->partner = body;
        heroBody->unk7C = body->unk7C;
        moveMode = heroBody->unk76 & 6;
        if (moveMode == 2 || moveMode == 4)
            heroBody->state = fall_and_release;
        break;
    }
    if (body->flags & 0x20)
    {
        if (body->unk1C != 0)
        {
            u8 *poseList = body->unk34;
            u32 count = 1;

            if (poseList[3] != 0xFF)
            {
                u32 poseTable = (u32)gPoseTable;
                u8 *entry = poseList + 3;

                do
                {
                    u32 rnd = mt19937_next();

                    if (rand_below(count, rnd) == 0)
                    {
                        u32 poseOff = (*entry << 2) + (s16)body->unk20 * 0x48;
                        body->unk34 = (u8 *)*(u32 *)(poseOff + poseTable);
                    }
                    entry++;
                    count++;
                } while (*entry != 0xFF);
            }
            body->unk1C--;
            body->unk1E = 0;
            moveMode = body->unk76 & 6;
            if (moveMode == 2 || moveMode == 4)
                body->state = follow_focus_then_pose;
        }
        else
        {
            sprite_set_action(body, 2, 0x40C0, 0);
            ((struct ModeByte *)&body->sprite->flags)->mode = 1;
            body->state = draw_if_visible;
        }
    }
}

/* A hero dropped onto its partner falls under gravity (unkB2 is its fall speed). Once its sprite is
 * 0x20 below the partner's, both heroes are let go of: their sprites are detached from the active
 * list (both of them when the link flag in gWorld->unkC is set), the partner's attached sprite is
 * released, and the body switches to place_at_focus_y. */
void fall_and_release(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->heroA->body;
    struct HeroBody *heroB = &gWorld->heroB->body;
    struct HeroBody *partner = body->partner;

    body->z += (s16)body->unkB2;
    body->unkB2 -= 0x33;
    if (body->sprite->unk2 >= partner->sprite->unk2 + 0x20)
    {
        obj_detach_active(body->sprite);
        if (gWorld->unkC & 0x80)
        {
            struct HeroBody *otherHero = heroB;

            if (body != heroA)
                otherHero = heroA;
            obj_detach_active(otherHero->sprite);
        }
        obj_release_node((void *)partner->unkA8);
        partner->unkA8 = 0;
        body->partner = (struct HeroBody *)((u8 *)partner->data + 8);
        partner->partner = 0;
        body->state = place_at_focus_y;
    }
}


/* Waits until the partner's child is gone, then sets BLDALPHA (gUnk_02000052) to an even 8/8 blend,
   starts the body's idle action (gActionCodes row 1 when World.unkC bit 7, the two-hero mode, is set),
   lifts the body to the focus object's y plus its data height and, while it has HP, aims it at its
   current target before moving on to update_pair_link. */
void place_at_focus_y(struct HeroBody *body)
{
    struct World **pworld = &gWorld;
    struct World *world = *pworld;
    u32 spriteFlags;

    if (body->partner->child == NULL)
    {
        gUnk_02000052 = 0x808; /* EVB 8, EVA 8 */
        sprite_set_action(body, 0, gActionCodes[(world->unkC >> 7) * 18] + ~body->data->poseOfs, 0);
        spriteFlags = body->sprite->flags;
        body->sprite->flags = spriteFlags | 0x10;
        body->targetZ = body->z = ((s32)(obj_last_y((*pworld)->focus) << 16) >> 8) + body->data->height;
        if (body->data->hp != 0)
        {
            place_targets(body, body->targetX / 0x100, body->targetY / 0x100, 0, -1);
            set_motion_speed_aux(body, 0, 0x66);
        }
        body->state = update_pair_link;
    }
}


/* Body state that waits for its progress to finish, then links the body to its partner
   (partner_link_update with mode 0xFF) and switches the body to clear_state. */
void update_pair_link(struct HeroBody *body)
{
    struct HeroBody *partner = body->partner;

    step_motion_scaled(body);
    if (body->flags & BODY_FLAG_PROGRESS_DONE)
    {
        partner_link_update(partner, body, 0xFF);
        body->state = clear_state;
    }
}


/* Once the hero's sprite has finished its animation (flag 8), the hero's body is released. */
void draw_if_visible(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
        obj_release(body);
}

/* Places the body by the focused hero: while the body still has HP it goes to the focus's last
   position plus the x and y offsets in unk34 (bytes 1 and 2) and the motion is reset. Then its
   motion starts after (unk34 byte 0 << 2) frames and it goes on to seek_hero. */
void follow_focus_then_pose(struct HeroBody *body)
{
    struct World *world = gWorld;
    u8 *follow = body->unk34;

    if (body->data->hp != 0)
    {
        u8 offX = follow[1];
        u8 offY = follow[2];
        s32 x = (s16)obj_last_x(world->focus) + offX;
        s32 y = (s16)obj_last_y(focus_obj()) + offY;

        place_targets(body, x, y, 0, -1);
        set_motion_start(body, 0);
    }
    set_motion_start(body, follow[0] << 2);
    body->state = seek_hero;
}


/* If the body's sprite has flag bit 3 set, it gets action 1 (code 0x40C0) and its mode is
   cleared, slot 0x8C is set to -1, the window shadow gUnk_0200004A (WINOUT) becomes 0xC0FF,
   and the body goes on to follow_focus_then_pose. */
void hide_and_reset_slot(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 1, 0x40C0, 0);
        ((struct ModeByte *)&body->sprite->flags)->mode = 0;
        set_slot_value(0x8C, -1);
        gUnk_0200004A = 0xC0FF;
        body->state = follow_focus_then_pose;
    }
}


/* Once the body's sprite is idle (flags bit 3), sets it to sprite 0x40BE in mode 0 and picks
   two random pose timers: unkAE in 30..69 and unkA8 in 50..59. Then the body goes to
   update_pose_timers. */
void random_timers_init(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 0, 0x40BE, 0);
        ((struct ModeByte *)&body->sprite->flags)->mode = 0;
        body->unkAE = rand_below(0x28, mt19937_next()) + 0x1E;
        body->unkA8 = rand_below(0xA, mt19937_next()) + 0x32;
        body->state = update_pose_timers;
    }
}


/* Part step: resets the body's sub-state and its progress speed (unk7C, 0x100 = one step a frame), then starts the animation (start_anim_mode2). */
u32 part_step_start_anim_mode2(struct HeroBody *body)
{
    body->subState = 0;
    body->state = start_anim_mode2;
    body->unk7C = 0x100;
    return 1;
}

/* Body state that does nothing: clears body->state, so the body stops running a state function. */
void clear_state(struct HeroBody *body)
{
    body->state = 0;
}

/* Body state: plays action 2 of sprite 0x40BE, sets the sprite's mode to 1 and waits for the sprite to
 * finish in start_anim_mode3. */
void start_anim_mode2(struct HeroBody *body)
{
    sprite_set_action(body, 2, 0x40BE, 0);
    ((struct ModeByte *)&body->sprite->flags)->mode = 1;
    body->state = start_anim_mode3;
}


/* When the body's sprite has flag bit 3 set, starts action 3 (argument 0x40BE), sets the sprite's mode
 * to 1 and hands the body over to start_anim4_fx. */
void start_anim_mode3(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 3, 0x40BE, 0);
        ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        body->state = start_anim4_fx;
    }
}


/* Body state: once the current animation has finished (sprite flags bit 3), plays action 4, sets the
   sprite's mode to 1, spawns effect 0x11B8 at the body and hands the body to spawn_two_children. */
void start_anim4_fx(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 4, 0x40BE, 0);
        ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        effect_spawn_at(0x11B8, body->x / 0x100, body->y / 0x100, body->z / 0x100, body);
        body->state = spawn_two_children;
    }
}


/* Starts a hero body's animation: if its unk9C is set, plays action 2 when its partner is hero A and
 * action 5 otherwise (sprite mode 1). Then spawns effect 0x11E6 on the body and hands over to
 * follow_hero_anim. */
void start_anim_by_hero(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->heroA->body;
    struct HeroBody *partner = body->partner;

    if (body->unk9C != 0)
    {
        if (partner == heroA)
        {
            sprite_set_action(body, 2, 0x40BF, 0);
            ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        }
        else
        {
            sprite_set_action(body, 5, 0x40BF, 0);
            ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        }
    }
    effect_spawn_at(0x11E6, body->x / 0x100, body->y / 0x100, body->z / 0x100, body);
    body->state = follow_hero_anim;
}


/* Starts the attack or hit animation on the sprite that body's partner is pushing, when that sprite is active
 * and the partner is still alive: player A's partner plays action 4, anyone else's plays action 7. */
void start_anim_by_partner(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->heroA->body;
    struct HeroBody *partner = body->partner;

    if (body->sprite->flags & 8)
    {
        if (partner == heroA)
        {
            sprite_set_action(body, 4, 0x40BF, 0);
            ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        }
        else
        {
            sprite_set_action(body, 7, 0x40BF, 0);
            ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        }
        if (body->data->hp != 0)
        {
            body->progressStep = PROGRESS_FULL;
            body->progress = 0;
            ((struct BodyFlagBits *)&body->flags)->bit5 = 0; /* BODY_FLAG_PROGRESS_DONE */
        }
        body->state = fx_then_stop;
    }
}


/*
 * State after start_anim_by_partner: steps the timed progress; once it is done it spawns effect
 * 0x11F0 and, while the body still has HP, starts a new progress run of 40 frames, then goes on to
 * spawn_child_anim.
 */
void fx_then_stop(struct HeroBody *body)
{
    state_stack_advance_progress(body);
    if (body->flags & BODY_FLAG_PROGRESS_DONE)
    {
        effect_spawn_at(0x11F0, body->x / 0x100, body->y / 0x100, body->z / 0x100, body);
        if (body->data->hp != 0)
        {
            body->progressStep = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(PROGRESS_FULL, 40);
            body->progress = 0;
            ((struct BodyFlagBits *)&body->flags)->bit5 = 0; /* BODY_FLAG_PROGRESS_DONE */
        }
        body->state = spawn_child_anim;
    }
}


/* Steps the timed progress and, once a finished animation is due, goes back to action 0. When the
 * progress is done (flags bit 5) it turns to the other hero, if that one is still in play (unk76
 * mode 1): it becomes the partner and gets a linked 0x40C2 child that starts in rise_stop at once.
 * Either way wait_child_gone takes over. */
void choose_hero_target(struct HeroBody *body)
{
    u8 unused[4];
    struct HeroBody *heroA = &gWorld->heroA->body;
    struct HeroBody *heroB = &gWorld->heroB->body;
    struct HeroBody *target = body->partner;

    state_stack_advance_progress(body);
    if (body->sprite->unk21 != 0 && (body->sprite->flags & 8))
        sprite_set_action(body, 0, 0, 0);
    if (body->flags & 0x20)
    {
        if (target == heroA && ((struct ModeByte *)&heroB->unk76)->mode == 1)
            target = heroB;
        else if (target == heroB && ((struct ModeByte *)&heroA->unk76)->mode == 1)
            target = heroA;
        else
            target = 0;
        if (target != 0)
        {
            struct HeroBody *child;
            BodyFunc firstState;

            body->partner = target;
            child = obj_spawn_linked(body, 0x40C2, (u32)target);
            firstState = rise_stop;
            child->state = firstState;
            firstState(child);
        }
        body->state = wait_child_gone;
    }
}


/* End of a hero's rise: nudges y by 0x100 and sets z to the 0x2600 hover height. A living hero
   (data->hp != 0) restarts its progress, which runs over 24 frames, then it moves on to start_anim1. */
void rise_stop(struct HeroBody *body)
{
    body->y += 0x100;
    body->z = 0x2600;
    if (body->data->hp != 0)
    {
        body->progressStep = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(PROGRESS_FULL, 24);
        body->progress = 0;
        ((struct BodyFlagBits *)&body->flags)->bit5 = 0; /* BODY_FLAG_PROGRESS_DONE */
    }
    body->state = start_anim1;
}


/* Waits for the body's sprite to be set up (unk21 != 0) and its animation to end (flags bit 3), then
 * resets it to action 0. Once the body has no child left, it goes idle (state 0). */
void wait_child_gone(struct HeroBody *body)
{
    if (body->sprite->unk21 != 0)
    {
        if ((body->sprite->flags & 8) == 0)
            return;
        sprite_set_action(body, 0, 0, 0);
    }
    if (body->child == 0)
        body->state = 0;
}
