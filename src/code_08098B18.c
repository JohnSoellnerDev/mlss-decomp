#include "global.h"
#include "ram_routines.h"

/* sprite flags: the current animation has finished */
#define POSE_FLAG_ANIM_DONE 0x08

struct TileNode
{
    struct TileNode *next;
    s32 x;
    s32 y;
    s32 z;
};

struct TileList
{
    u8 filler0[0x0C];
    struct TileNode first;
};

struct HeroSprite
{
    s16 unk0;
    s16 unk2;
    u8 filler4[0x12 - 0x04];
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 unk21;
    u8 filler22[0x30 - 0x22];
    struct TileList *tiles;
};

struct HeroBody;
struct Hero;

struct HeroData
{
    struct Hero *first;
    u8 filler4[0xD8 - 0x04];
    s32 unkD8; /* drop_to_focus: the x it flies back in to and stops at */
    s32 unkDC; /* drop_to_focus: the y it flies back in at */
    u8 filler0E0[0x106 - 0xE0];
    s16 unk106;
    s16 unk108;
    u8 filler10A[0x110 - 0x10A];
    u8 unk110 : 5;
    u8 unk110_5 : 3;
};

struct ChildNode
{
    struct ChildNode *next;
};

struct ChildList
{
    u8 filler0[0x04];
    struct HeroSprite *sprite;
    struct ChildNode *head;
};

struct HeroBody
{
    u8 filler0[0x04];
    struct ChildList *list;
    struct HeroSprite *sprite;
    struct ChildNode *nodes;
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler1C[0x1E - 0x1C];
    s16 level;
    s16 unk20;
    u8 filler22[0x28 - 0x22];
    struct HeroData *data;
    struct HeroBody *partner;
    struct HeroBody *child;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct HeroBody *);
    u8 filler50[0x5C - 0x50];
    void (*unk5C)(struct HeroBody *);
    u32 unk60;
    u8 filler64[0x6C - 0x64];
    void *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 flags77;
    u8 unk78;
    u8 flags;
    u16 handle;
    u8 filler7C[0x7E - 0x7C];
    u16 unk7E;
    u8 filler80[0x84 - 0x80];
    s32 centerX;
    s32 centerY;
    u8 filler8C[0x9C - 0x8C];
    s32 phase;
    s32 clock;
    s32 repeats;
    u8 filler0A8[0xAC - 0xA8];
    s16 step;
    u16 timerE;
};

struct HeroFlag0Bits
{
    u8 bit0 : 1;
    u8 unk1 : 7;
};

struct HeroSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct Flags77Packed
{
    u8 unk0 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 unk7 : 1;
} __attribute__((packed));

struct DataLow5Packed
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

struct OrbitNode
{
    struct OrbitNode *next;
    s32 x;
    s32 y;
    s32 z;
    u8 filler10[0x1B - 0x10];
    u8 flags1B;
};

struct OrbitFlags
{
    u8 unk0 : 7;
    u8 bit7 : 1;
};

struct HeroFlags77Bits
{
    u8 unk0 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 unk7 : 1;
};

struct Hero
{
    struct Hero *next;
    u8 filler4[0x04];
    struct HeroBody body;
};

struct Part
{
    u8 filler0[0x14];
    u16 flags; /* bit n set: OBJ palette n belongs to this part */
};

struct Entry
{
    u8 filler0[0x10];
    struct Part *part;
};

struct SysHead0
{
    u16 unk0;
};

struct World
{
    u8 filler0[0x0C];
    u8 flags;
    u8 filler0D[0x58 - 0x0D];
    struct Entry *entries[6];
    struct Hero *heroA;
    struct Hero *heroB;
    u8 filler78[0x24C - 0x78];
    void *focus;
};

struct LayerCtx
{
    u8 filler0[0x0C];
    u16 cells[16];          /* owner of each OBJ palette: 0xFFFF free, 0x1FFF lent to place_layer_tile */
};

/* The task begin_tile_update starts for update_layer_tiles. */
struct LayerTileTask
{
    u8 filler0[4];
    u32 active;             /* 0 ends the task */
    struct HeroBody *owner;
};

extern struct World *gWorld;
extern u8 gSys[];
extern struct LayerCtx *gModelCtx;
extern u8 *gWorkBuf;
extern u8 gUnk_02000460[];
extern u8 gUnk_02000280[];         /* OBJ palette shadow: 16 palettes of 0x20 bytes */
extern const u16 gTileHalfTable[]; /* archive entry numbers of the pictures in gUnk_089F46B0 */
extern const u8 gUnk_089F46B0[];   /* picture archive: u32 offsets (from its start) to its entries */

struct SysKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
};

static inline void *focus_obj(void)
{
    return gWorld->focus;
}

void sprite_set_action(struct HeroBody *body, u32 action, u32 arg, u32 extra);
void on_arrive(struct HeroBody *body);
void obj_release(void *obj);
void step_motion(struct HeroBody *body);
void state_stack_advance_progress(struct HeroBody *body);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);
void set_slot_value(u32 id, s32 value);
struct HeroBody *obj_spawn(void *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void sprite_node_take_link(struct HeroBody *obj);
void sprite_nodes_fall(struct HeroBody *body);
s32 step_vector(u16 *outX, u16 *outY, s32 dx, s32 dy, s32 speed);
void obj_free_parts(struct HeroBody *body);
void obj_list_remove(void *obj);
void sound_stop_song(u32 song);
void refresh_slot_flags(void);
void place_layer_tile(s32 x, s32 y, s32 z, s32 flag, u32 tile);

void reset_follow_state(struct HeroBody *body);
void follow_focus_end(struct HeroBody *body);
void drop_child_when_empty(struct HeroBody *body);
struct ChildList *sprite_node_take(void);
struct ChildNode *sprite_node_alloc(s32 x, s32 y, s32 z);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
void spawn_fall_particle(struct HeroBody *body);
void follow_focus_wait(struct HeroBody *body);
void start_parts_after_16(struct HeroBody *body);
void orbit_nodes_a(struct HeroBody *body);
void drop_to_focus(struct HeroBody *body);
void drop_to_focus_b(struct HeroBody *body);
void orbit_nodes_b(struct HeroBody *body);
void orbit_nodes_c(struct HeroBody *body);
struct TileNode *sprite_node_release(struct TileNode *node);
void partner_link_update(struct HeroBody *body, struct HeroBody *other, u32 mode);
struct Hero *active_candidate(struct HeroData *data);
void pose_update_if_active_a(struct HeroBody *body);
void pose_update_if_active_b(struct HeroBody *body);
void pose_update_if_active_c(struct HeroBody *body);
void start_parts_after_32(struct HeroBody *body);
void follow_spawn_child(struct HeroBody *body);
void follow_focus_x(struct HeroBody *body);
s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct HeroBody *body, u32 speed);
void release_other_hero(struct HeroBody *body);
void prepare_follow_focus(struct HeroBody *body);
void follow_focus_settle(struct HeroBody *body);
void set_anim_12(struct HeroBody *body);
void anim_13_fx_then_spawn(struct HeroBody *body);
void set_anim_0f(struct HeroBody *body);
void anim_10_fx_then_child(struct HeroBody *body);
void set_anim_0c(struct HeroBody *body);
void anim_0d_fx_then_spawn_c(struct HeroBody *body);
void focus_follow_spawn_orbit_child_a(struct HeroBody *body);
void focus_follow_spawn_orbit_child_b(struct HeroBody *body);
void focus_follow_spawn_orbit_child_c(struct HeroBody *body);
u32 find_frame_entry(struct HeroBody *obj, u32 index);
void obj_list_push_default(struct HeroBody *body);
u32 lookup_part_or_wait(struct HeroBody *body, u32 arg1, u32 arg2);

/* If the body's sprite is visible (flag 8), spawns its follow child (object 0x2089) from
 * hero B's data, links it as body->child, and falls to the ground if its mode says it is
 * airborne. Then resets the body's follow state. */
void follow_spawn_child(struct HeroBody *body)
{
    struct HeroBody *hero_b = &gWorld->heroB->body;
    struct HeroBody *child;
    s32 childMode;

    if (body->sprite->flags & 8)
    {
        child = obj_spawn(hero_b->data, 0x2089, 0, -0x40, -1, 0, 1);
        sprite_set_action(child, 0, 0, 0);
        child->unk78 &= 0x1F;
        body->child = child;
        sprite_node_take_link(child);
        childMode = child->mode & 6;
        if (childMode == 2 || childMode == 4)
        {
            child->state = sprite_nodes_fall;
        }
        reset_follow_state(body);
    }
}

/*
 * Hero state, a button-mash push: shows the hero's button part above it (part 1 for hero A, 2 for
 * hero B) and drops a particle every 16-19 frames. The hero slides left towards body->phase, a limit
 * that creeps left by 0x19 a frame and jumps 4 pixels left each time its button (A for hero A, B for
 * hero B) is pressed. Once it reaches 12 pixels right of the focus object, it walks to 0x30 pixels
 * left of it and goes on to release_other_hero.
 */
void follow_focus_x(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *hero_a = &world->heroA->body;
    struct HeroBody *hero_b = &world->heroB->body;
    s32 particleDelay;
    s32 speed;
    s32 stopX;

    {
        s32 worldFlags = world->flags;

        world->flags = worldFlags | 0x10;
    }
    if (body == hero_a)
        set_body_part(body, 1, 0, -0x24, 1);
    else
        set_body_part(body, 2, 0, -0x24, 1);

    /* a falling particle every 16-19 frames */
    particleDelay = rand_below(4, mt19937_next()) + 0x10;
    if ((u32)particleDelay < (u32)body->clock)
    {
        body->clock = 0;
        spawn_fall_particle(body);
    }
    body->clock++;

    /* the hero's button pushes the limit 4 pixels further and plays the push action */
    if ((body == hero_a && (((struct SysKeys3E *)gSys)->keys & 1) != 0)
        || (body == hero_b && (((struct SysKeys3E *)gSys)->keys & 2) != 0))
    {
        body->phase -= 0x400;
        if (body->sprite->unk21 != 2)
            sprite_set_action(body, 2, 0, 0);
    }
    if (body->sprite->flags & 8)
        sprite_set_action(body, 1, 0, 0);
    body->phase -= 0x19;

    /* slide left, but not past the limit */
    speed = (s32)(((double)(body->data->unk106 / ((body->unk20 * 0x99) / 0x100)) + 1.2) * 256.0);
    body->posX -= speed;
    if (body->posX < body->phase)
        body->posX = body->phase;

    stopX = (s16)obj_last_x(focus_obj()) * 0x100 + 0xC00;
    if (stopX >= body->posX)
    {
        body->posX = stopX;
        obj_free_parts(body);
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
        {
            s32 offsetY = body->sprite->unk2;
            s32 x = (s16)obj_last_x(focus_obj()) - 0x30;
            s32 y = (s16)obj_last_y(focus_obj()) + offsetY;

            place_targets(body, x, y, 0, -1);
            set_motion_start(body, 0x200);
        }
        body->state = release_other_hero;
    }
}

// Hero state when a push is knocked back: frees the hero's parts, plays the knock-back action 3 and
// starts the hop's progress window (0 to 0x4000 in data->unk108 + 100 - level frames, or at once when
// that is 0). Picks 2-4 falling particles for follow_focus_wait, which runs the hop.
void prepare_follow_focus(struct HeroBody *body)
{
    struct FollowFlagBits
    {
        u8 unk0 : 5;
        u8 progressDone : 1;
        u8 unk6 : 2;
    };

    obj_free_parts(body);
    if (body == &gWorld->heroA->body)
    {
        sprite_set_action(body, 3, 0, 0);
    }
    else
    {
        sprite_set_action(body, 3, 0, 0);
    }
    ((struct HeroSpriteBits *)&body->sprite->flags)->mode = 1;
    /* on the field (mode bits 1-2 are 1 or 2) */
    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        s32 frames = body->data->unk108 + 100;

        body->handle = (frames != body->level)
            ? MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames - body->level)
            : 0x4000;
        body->unk7E = 0;
        ((struct FollowFlagBits *)&body->flags)->progressDone = 0;
    }
    body->clock = 0;
    body->repeats = rand_below(3, mt19937_next()) + 2;
    body->state = follow_focus_wait;
}

static inline void set_hero_anim(struct HeroBody *body, u32 anim)
{
    sprite_set_action(body, 1, anim, 0);
}

// Hero state after a push is knocked back (prepare_follow_focus): runs the knock-back hop and drops
// its 2-4 falling particles, one every 4-7 frames. When the hop ends (flags bit 5), the other hero
// is knocked back too if it is still pushing, this hero plays its push animation (0x2027 hero A,
// 0x2056 hero B), its limit restarts at targetX, and it goes back to pushing (follow_focus_x).
void follow_focus_wait(struct HeroBody *body)
{
    struct HeroBody *hero_a = &gWorld->heroA->body;
    struct HeroBody *hero_b = &gWorld->heroB->body;
    s32 delay;

    state_stack_advance_progress(body);
    if (body->repeats != 0)
    {
        delay = body->clock - 1;
        body->clock = delay;
        if (delay <= 0)
        {
            body->clock = rand_below(4, mt19937_next()) + 4;
            body->repeats--;
            spawn_fall_particle(body);
        }
    }
    if (body->flags & 0x20)
    {
        if (body == hero_a)
        {
            if (hero_b->state == follow_focus_x)
            {
                hero_b->state = prepare_follow_focus;
            }
        }
        if (body == hero_b)
        {
            if (hero_a->state == follow_focus_x)
            {
                hero_a->state = prepare_follow_focus;
            }
        }
        {
            struct World *world = gWorld;
            struct HeroBody *hero_a = &world->heroA->body;
            struct HeroBody *hero_b = &world->heroB->body;

            if (body == hero_a)
            {
                set_hero_anim(body, 0x2027);
            }
            if (body == hero_b)
            {
                set_hero_anim(body, 0x2056);
            }
        }
        ((struct HeroSpriteBits *)&body->sprite->flags)->mode = 0;
        body->phase = body->targetX;
        body->clock = 0;
        body->handle = 0;
        body->state = follow_focus_x;
    }
}

/* For a body in follow mode (mode & 6 is 2 or 4), sets its handle to 0x4000 / (target - level), where target
 * is data->unk108 + 100 (0x4000 when they are equal), clears unk7E and flags bit 5, then moves the body on
 * to follow_focus_end. */
void set_follow_handle(struct HeroBody *body)
{
    struct FollowFlagBits
    {
        u8 unk0 : 5;
        u8 bit5 : 1;
        u8 unk6 : 2;
    };

    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        s32 target = body->data->unk108 + 0x64;

        body->handle = (target != body->level)
            ? MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, target - body->level)
            : 0x4000;
        body->unk7E = 0;
        ((struct FollowFlagBits *)&body->flags)->bit5 = 0;
    }
    body->state = follow_focus_end;
}

/* Ends the approach to the focus: state_stack_advance_progress runs the motion, and once it finishes (flags bit 5)
 * the other hero, if it is still sliding in (follow_focus_x), is set to prepare_follow_focus. This hero then
 * moves on to follow_focus_settle. */
void follow_focus_end(struct HeroBody *body)
{
    struct HeroBody *hero_a = &gWorld->heroA->body;
    struct HeroBody *hero_b = &gWorld->heroB->body;

    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        if (body == hero_a)
        {
            if (hero_b->state == follow_focus_x)
            {
                hero_b->state = prepare_follow_focus;
            }
        }
        if (body == hero_b)
        {
            if (hero_a->state == follow_focus_x)
            {
                hero_a->state = prepare_follow_focus;
            }
        }
        body->state = follow_focus_settle;
    }
}

/* Ends a follow: hero A or B goes back to its idle action (0x2027 / 0x2056), its sprite's mode is
 * cleared to 0, and the body starts follow_focus_x from its targetX. */
void reset_follow_state(struct HeroBody *body)
{
    struct HeroBody *hero_a = &gWorld->heroA->body;
    struct HeroBody *hero_b = &gWorld->heroB->body;

    if (body == hero_a)
    {
        sprite_set_action(body, 1, 0x2027, 0);
    }
    if (body == hero_b)
    {
        sprite_set_action(body, 1, 0x2056, 0);
    }
    ((struct HeroSpriteBits *)&body->sprite->flags)->mode = 0;
    body->phase = body->targetX;
    body->clock = 0;
    body->handle = 0;
    body->state = follow_focus_x;
}

/*
 * Steps the hero's motion. When the body is flagged (0x20), the other hero is set back to following
 * (reset_follow_state if it is carrying a child, otherwise follow_focus_settle), and this body goes on
 * to drop_child_when_empty.
 */
void release_other_hero(struct HeroBody *body)
{
    struct HeroBody *hero_a = &gWorld->heroA->body;
    struct HeroBody *hero_b = &gWorld->heroB->body;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body == hero_a)
        {
            if (hero_b->state != 0)
            {
                if (hero_b->child != 0)
                {
                    reset_follow_state(hero_b);
                }
                else
                {
                    follow_focus_settle(hero_b);
                }
            }
        }
        if (body == hero_b)
        {
            if (hero_a->state != 0)
            {
                if (hero_a->child != 0)
                {
                    reset_follow_state(hero_a);
                }
                else
                {
                    follow_focus_settle(hero_a);
                }
            }
        }
        body->state = drop_child_when_empty;
    }
}

/* Hero state at the end of a follow move (see follow_focus_settle): steps the motion, and once the
 * body has arrived (flags 0x20) it resets the hero's action to 0 and goes on to follow_spawn_child. */
void end_hero_follow(struct HeroBody *body)
{
    struct HeroBody *hero_a = &gWorld->heroA->body;
    struct HeroBody *hero_b = &gWorld->heroB->body;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body == hero_a)
        {
            sprite_set_action(body, 0, 0, 0);
        }
        if (body == hero_b)
        {
            sprite_set_action(body, 0, 0, 0);
        }
        body->state = follow_spawn_child;
    }
}

/* Once a hero's child has no sprite nodes left in its list, releases the child, clears the
   hero's child pointer and stops its state handler. */
void drop_child_when_empty(struct HeroBody *body)
{
    struct HeroBody *child = body->child;
    struct ChildNode *head = child->list->head;
    struct ChildNode *afterHead = head->next;

    if (afterHead == 0)
    {
        obj_release(child);
        body->child = (struct HeroBody *)afterHead;
        body->state = (void (*)(struct HeroBody *))afterHead;
    }
}

static inline void push_sprite_node(struct HeroBody *child)
{
    struct ChildNode *node = sprite_node_alloc(child->targetX, child->targetY, child->targetZ);

    node->next = child->nodes;
    child->nodes = node;
}

/* Once action 0x13 (anim_13_fx_then_spawn) is done: sets slots 0x8B and 0x8C, plays action 0x14,
   spawns effect 0x28DF at the body's target point and an orbit object (0x403D) 50 px left of it.
   The orbit draws its own sprite plus a trail of 4 sprite nodes (taken from the node pool, all
   starting at its target point), circles around where it was spawned (orbit_nodes_a) and shares
   the body's anim and partner. The body then waits for the end of its animation
   (pose_update_if_active_a). Variant b (0x403C, 8 nodes) is focus_follow_spawn_orbit_child_b. */
void focus_follow_spawn_orbit_child_a(struct HeroBody *body)
{
    struct HeroBody *orbit;

    if (body->sprite->flags & 8)
    {
        set_slot_value(0x8B, -1);
        set_slot_value(0x8C, -1);
        sprite_set_action(body, 0x14, 0, 0);
        effect_spawn_at(0x28DF, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        orbit = obj_spawn(body->data, 0x403D, body->targetX / 0x100 - 0x32, body->targetY / 0x100, body->targetZ / 0x100, 1, 1);
        body->child = orbit;
        ((struct HeroFlag0Bits *)&orbit->flags)->bit0 = 1;
        orbit->phase = 0;
        orbit->list = sprite_node_take();
        orbit->list->sprite = orbit->sprite;
        orbit->list->head = (struct ChildNode *)&orbit->nodes;
        orbit->anim = body->anim;
        orbit->partner = body->partner;
        orbit->centerX = orbit->posX;
        orbit->centerY = orbit->posY;
        orbit->timerE = 0;
        push_sprite_node(orbit);
        push_sprite_node(orbit);
        push_sprite_node(orbit);
        push_sprite_node(orbit);
        orbit->state = orbit_nodes_a;
        body->state = pose_update_if_active_a;
    }
}

/* Angle of node i on an orbit of `count` nodes: 0x60/count apart, starting at 0x50. */
static inline s32 orbit_node_angle(s32 i, s32 count)
{
    return MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i * 0x60, count) + 0x50;
}

/* Advances the body's orbit and places its nodes on a ring around the centre, spaced 0x60/5 apart.
   A node that falls to 0x4000 or lower ends the chain and releases the rest. Then the partner (mode
   bit 7 clear) and the active candidate (mode & 0x86 == 2) each link to the body when they sit on the
   ring's band, and the body releases once the radius passes 0xC7. */
void orbit_nodes_a(struct HeroBody *body)
{
    struct OrbitNode *node;
    struct OrbitNode *prev;
    struct HeroBody *partner;
    struct Hero *cand;
    s32 *cx;
    s32 *cy;
    s32 radius;
    s32 i;
    s32 angle;
    s32 cosT;
    s32 sinT;
    s32 prod;
    s32 dx;
    s32 dy;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *timer;

    timer = &body->timerE;
    *timer += 0xC;
    body->phase += *(s16 *)&body->timerE;
    radius = body->phase / 0x100;
    node = (struct OrbitNode *)&body->nodes;
    prev = node;
    cx = &body->centerX;
    cy = &body->centerY;
    i = 0;
    while (node != 0)
    {
        angle = orbit_node_angle(i, 5);
        cosT = gCosineTable[angle & 0xFF];
        node->x = body->centerX + radius * (cosT / 0x40);
        sinT = gSineTable[angle & 0xFF];
        prod = radius * (sinT / 0x40);
        node->y = *cy + prod / 2;
        if (node->y > 0x8C00)
        {
            ((struct OrbitFlags *)&node->flags1B)->bit7 = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = (struct OrbitNode *)sprite_node_release((struct TileNode *)node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = body->partner;
    dx = partner->targetX - *cx;
    dxp = dx / 0x100;
    dy = partner->targetY - *cy;
    dyp = dy / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->targetZ >= 0 && partner->targetZ <= 0x7FF && (partner->mode & 0x80) == 0)
    {
        partner_link_update(body, partner, 0xFF);
    }
    cand = active_candidate(partner->data);
    if (cand != 0)
    {
        partner = &cand->body;
        dxp = (partner->targetX - *cx) / 0x100;
        dyp = (partner->targetY - *cy) / 0x100;
        dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->targetZ >= 0 && partner->targetZ <= 0x7FF && (partner->mode & 0x86) == 2)
        {
            partner_link_update(body, partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        obj_release(body);
    }
}

/* Waits for the sprite's current animation to finish (POSE_FLAG_ANIM_DONE), then hands the body to on_arrive. */
void pose_update_if_active_a(struct HeroBody *body)
{
    if (body->sprite->flags & POSE_FLAG_ANIM_DONE)
    {
        on_arrive(body);
    }
}

/* Entry step: moves the hero into the set_anim_12 state, which plays sprite action 0x12. */
u32 enter_set_anim_12(struct HeroBody *body)
{
    body->state = set_anim_12;
    return 1;
}

/* Plays sprite action 0x12 on body, then moves it on to anim_13_fx_then_spawn. */
void set_anim_12(struct HeroBody *body)
{
    sprite_set_action(body, 0x12, 0, 0);
    body->state = anim_13_fx_then_spawn;
}

/* Once the previous animation (action 0x12, set_anim_12) has ended: starts action 0x13, spawns effect
 * 0x2841 at the body's target point, sets slot 0x10C, and moves on to focus_follow_spawn_orbit_child_a,
 * which waits for action 0x13 to end. */
void anim_13_fx_then_spawn(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 0x13, 0, 0);
        effect_spawn_at(0x2841, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        set_slot_value(0x10C, -1);
        body->state = focus_follow_spawn_orbit_child_a;
    }
}

/* Once action 0x10 (anim_10_fx_then_child) is done: queues sounds 0x8B and 0x8C, plays action 0x11,
   spawns effect 0x28C6 at the body's target point and an orbit object (0x403C) 50 px left of it.
   The orbit draws its own sprite plus a trail of 8 sprite nodes from the node pool, circles around
   where it was spawned (orbit_nodes_b) and shares the body's anim and partner. The body then waits
   for the end of its animation (pose_update_if_active_b). Variant a: focus_follow_spawn_orbit_child_a. */
void focus_follow_spawn_orbit_child_b(struct HeroBody *body)
{
    struct HeroBody *orbit;
    s32 i;

    if (body->sprite->flags & 8)
    {
        set_slot_value(0x8B, -1);
        set_slot_value(0x8C, -1);
        sprite_set_action(body, 0x11, 0, 0);
        effect_spawn_at(0x28C6, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        orbit = obj_spawn(body->data, 0x403C, body->targetX / 0x100 - 0x32, body->targetY / 0x100, body->targetZ / 0x100, 1, 1);
        body->child = orbit;
        orbit->phase = 0;
        orbit->list = sprite_node_take();
        orbit->list->sprite = orbit->sprite;
        orbit->list->head = (struct ChildNode *)&orbit->nodes;
        orbit->anim = body->anim;
        orbit->partner = body->partner;
        orbit->centerX = orbit->posX;
        orbit->centerY = orbit->posY;
        orbit->timerE = 0;
        for (i = 0; i < 8; i++)
            push_sprite_node(orbit);
        orbit->state = orbit_nodes_b;
        body->state = pose_update_if_active_b;
    }
}

struct TileNode *sprite_node_release(struct TileNode *node);
void partner_link_update(struct HeroBody *body, struct HeroBody *other, u32 mode);
struct Hero *active_candidate(struct HeroData *data);
// Advances the body's orbit and places its nodes on a ring around the centre, spaced 0x60/9 apart.
// A node that falls to 0x4000 or lower ends the chain and releases the rest. Then the partner, or the
// active candidate, links to the body when it sits on the ring's band and the body releases once the
// radius passes 0xC7.
void orbit_nodes_b(struct HeroBody *body)
{
    struct OrbitNode *node;
    struct OrbitNode *prev;
    struct HeroBody *partner;
    struct Hero *cand;
    s32 *base;
    s32 *cx;
    s32 *cy;
    s32 radius;
    s32 i;
    s32 angle;
    s32 cosT;
    s32 sinT;
    s32 prod;
    s32 dx;
    s32 dy;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *timer;

    timer = &body->timerE;
    *timer += 0x19;
    body->phase += *(s16 *)&body->timerE;
    radius = body->phase / 0x100;
    node = (struct OrbitNode *)&body->nodes;
    prev = node;
    cx = &body->centerX;
    cy = &body->centerY;
    i = 0;
    while (node != 0)
    {
        angle = orbit_node_angle(i, 9);
        cosT = gCosineTable[angle & 0xFF];
        base = &body->centerX;
        node->x = *base + radius * (cosT / 0x40);
        sinT = gSineTable[angle & 0xFF];
        prod = radius * (sinT / 0x40);
        node->y = *cy + prod / 2;
        if (node->y > 0x8C00)
        {
            ((struct OrbitFlags *)&node->flags1B)->bit7 = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = (struct OrbitNode *)sprite_node_release((struct TileNode *)node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = body->partner;
    dx = partner->targetX - *cx;
    dxp = dx / 0x100;
    dy = partner->targetY - *cy;
    dyp = dy / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->targetZ >= 0 && partner->targetZ <= 0x7FF && (partner->mode & 0x80) == 0)
    {
        partner_link_update(body, partner, 0xFF);
    }
    cand = active_candidate(partner->data);
    if (cand != 0)
    {
        partner = &cand->body;
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->targetZ >= 0 && partner->targetZ <= 0x7FF && (partner->mode & 0x86) == 2)
        {
            partner_link_update(body, partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        obj_release(body);
    }
}

/* Hero step: once the hero's sprite has finished its animation (flag 8), the hero arrives. */
void pose_update_if_active_b(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        on_arrive(body);
    }
}

/* Switches the hero to set_anim_0f (plays sprite action 0xF on the next step); returns 1. */
u32 enter_set_anim_0f(struct HeroBody *body)
{
    body->state = set_anim_0f;
    return 1;
}

/* Plays sprite action 0xF on body, then moves body on to anim_10_fx_then_child. */
void set_anim_0f(struct HeroBody *body)
{
    sprite_set_action(body, 0xF, 0, 0);
    body->state = anim_10_fx_then_child;
}

/* Once the sprite's animation has finished (pose flag 8): starts action 0x10, spawns effect 0x2829 at the
 * body's target position, plays sound 0x10C and moves on to focus_follow_spawn_orbit_child_b. */
void anim_10_fx_then_child(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 0x10, 0, 0);
        effect_spawn_at(0x2829, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        set_slot_value(0x10C, -1);
        body->state = focus_follow_spawn_orbit_child_b;
    }
}

/* Once action 0xD (anim_0d_fx_then_spawn_c) is done: sets slots 0x8B and 0x8C, plays action 0xE,
   spawns effect 0x28AD at the body's target point and an orbit object (0x403C) 50 px left of it,
   with a trail of 8 sprite nodes starting at its target point. The orbit circles around where it
   was spawned (orbit_nodes_c) and shares the body's anim and partner; the body then waits for the
   end of its animation (pose_update_if_active_c). */
void focus_follow_spawn_orbit_child_c(struct HeroBody *body)
{
    struct HeroBody *orbit;
    s32 i;

    if (body->sprite->flags & 8)
    {
        set_slot_value(0x8B, -1);
        set_slot_value(0x8C, -1);
        sprite_set_action(body, 0xE, 0, 0);
        effect_spawn_at(0x28AD, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        orbit = obj_spawn(body->data, 0x403C, body->targetX / 0x100 - 0x32, body->targetY / 0x100, body->targetZ / 0x100, 1, 1);
        body->child = orbit;
        orbit->phase = 0;
        orbit->list = sprite_node_take();
        orbit->list->sprite = orbit->sprite;
        orbit->list->head = (struct ChildNode *)&orbit->nodes;
        orbit->anim = body->anim;
        orbit->partner = body->partner;
        orbit->centerX = orbit->posX;
        orbit->centerY = orbit->posY;
        orbit->timerE = 0;
        for (i = 0; i < 8; i++)
            push_sprite_node(orbit);
        orbit->state = orbit_nodes_c;
        body->state = pose_update_if_active_c;
    }
}

// Advances the body's orbit and places its nodes on a ring around the centre, spaced 0x60/9 apart.
// A node that falls to 0x4000 or lower ends the chain and releases the rest. Then the partner, or the
// active candidate, links to the body when it sits on the ring's band and the body releases once the
// radius passes 0xC7.
void orbit_nodes_c(struct HeroBody *body)
{
    struct OrbitNode *node;
    struct OrbitNode *prev;
    struct HeroBody *partner;
    struct Hero *cand;
    s32 *base;
    s32 *cx;
    s32 *cy;
    s32 radius;
    s32 i;
    s32 angle;
    s32 cosT;
    s32 sinT;
    s32 prod;
    s32 dx;
    s32 dy;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *timer;

    timer = &body->timerE;
    *timer += 0x19;
    body->phase += *(s16 *)&body->timerE;
    radius = body->phase / 0x100;
    node = (struct OrbitNode *)&body->nodes;
    prev = node;
    cx = &body->centerX;
    cy = &body->centerY;
    i = 0;
    while (node != 0)
    {
        angle = orbit_node_angle(i, 9);
        cosT = gCosineTable[angle & 0xFF];
        base = &body->centerX;
        node->x = *base + radius * (cosT / 0x40);
        sinT = gSineTable[angle & 0xFF];
        prod = radius * (sinT / 0x40);
        node->y = *cy + prod / 2;
        if (node->y > 0x8C00)
        {
            ((struct OrbitFlags *)&node->flags1B)->bit7 = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = (struct OrbitNode *)sprite_node_release((struct TileNode *)node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = body->partner;
    dx = partner->targetX - *cx;
    dxp = dx / 0x100;
    dy = partner->targetY - *cy;
    dyp = dy / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->targetZ >= 0 && partner->targetZ <= 0x7FF && (partner->mode & 0x80) == 0)
    {
        partner_link_update(body, partner, 0xFF);
    }
    cand = active_candidate(partner->data);
    if (cand != 0)
    {
        partner = &cand->body;
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->targetZ >= 0 && partner->targetZ <= 0x7FF && (partner->mode & 0x86) == 2)
        {
            partner_link_update(body, partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        obj_release(body);
    }
}

/* Once the sprite's animation has finished, the hero body arrives (on_arrive). */
void pose_update_if_active_c(struct HeroBody *body)
{
    if (body->sprite->flags & POSE_FLAG_ANIM_DONE)
    {
        on_arrive(body);
    }
}

/* Step handler: switch the hero to set_anim_0c, which plays the animation
 * for this state. Returns 1 so the step runs once. */
u32 enter_set_anim_0c(struct HeroBody *body)
{
    body->state = set_anim_0c;
    return 1;
}

/* Plays sprite action 0xC on the hero body, then hands it to anim_0d_fx_then_spawn_c. */
void set_anim_0c(struct HeroBody *body)
{
    sprite_set_action(body, 0xC, 0, 0);
    body->state = anim_0d_fx_then_spawn_c;
}

/* Once the sprite's flag 8 is set (animation reached its hit frame), plays action 0xD, spawns effect
   0x2811 at the body's target position, silences slot 0x10C, and moves on to focus_follow_spawn_orbit_child_c. */
void anim_0d_fx_then_spawn_c(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action(body, 0xD, 0, 0);
        effect_spawn_at(0x2811, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        set_slot_value(0x10C, -1);
        body->state = focus_follow_spawn_orbit_child_c;
    }
}

// Moves the body from 0x50 px left of its center toward its partner's target, 0x80 further
// each frame (step_vector gives the offset in quarter units and the distance). On arrival it
// plays sound 0xD5 and action 3, snaps 0x50 px right of the partner's target and goes on to
// start_parts_after_32.
void focus_follow_step_toward_partner(struct HeroBody *body)
{
    u16 *step = (u16 *)&body->step;
    s16 offset[2];
    s16 *offsetY;
    struct HeroBody *partner;
    s32 startX;
    s32 dist;
    s32 dx;
    s32 dy;

    *step += 1;
    offsetY = &offset[1];
    partner = body->partner;
    startX = body->centerX - 0x5000;
    dx = partner->targetX - startX;
    dy = partner->targetY - body->centerY;
    dist = step_vector((u16 *)&offset[0], (u16 *)offsetY, dx, dy, (s16)*step << 7);
    body->posX = body->centerX + (offset[0] << 2);
    body->posY = body->centerY + (*offsetY << 2);
    if (((s16)*step << 7) >= dist)
    {
        set_slot_value(0xD5, -1);
        sprite_set_action(body, 3, 0, 0);
        *step = 0;
        partner = body->partner;
        body->posX = partner->targetX + 0x5000;
        body->posY = partner->targetY;
        body->state = start_parts_after_32;
    }
}

/* After 32 steps, starts every part of the hero chain from the lead body's animation
 * and flags, then moves the lead body on to drop_to_focus. */
void start_parts_after_32(struct HeroBody *body)
{
    struct Hero *entry;
    struct HeroBody *part;

    if (++body->step > 0x1F)
    {
        sprite_set_action(body, 5, 0, 0);
        set_slot_value(0x11A, -1);
        entry = body->data->first;
        while (1)
        {
            part = &entry->body;
            find_frame_entry(part, 0);
            part->partner = body->partner;
            ((struct HeroFlags77Bits *)&part->flags77)->bit3 = 0;
            ((struct HeroFlags77Bits *)&part->flags77)->bit4 = 0;
            ((struct HeroFlags77Bits *)&part->flags77)->bit6 = ((struct Flags77Packed *)&body->flags77)->bit6;
            ((struct HeroFlags77Bits *)&part->flags77)->bit5 = ((struct Flags77Packed *)&body->flags77)->bit5;
            part->anim = body->anim;
            part->data->unk110 = body->data->unk110;
            part->phase = body->phase;
            part->clock = body->clock;
            part->repeats = body->repeats;
            obj_list_push_default(part);
            part->unk5C = (void (*)(struct HeroBody *))lookup_part_or_wait;
            part->unk60 = 0;
            if ((void *)entry == (void *)body->data)
                break;
            entry = entry->next;
        }
        body->step = 0;
        body->state = drop_to_focus;
    }
}

s32 obj_last_x(void *obj);
/* Flies the body left (0x2CC a frame) with effect 0xD1D every 6 frames. Once its sprite is past
 * the screen's left edge (x < -0x30) it jumps to 0x120 right of the focus object at y data->unkDC
 * and lets go of all its parts (off the update list, mode bit 6, partner and anim cleared). When
 * it is back at data->unkD8 it stops there, stops sound 0x11A and ends (state NULL). */
void drop_to_focus(struct HeroBody *body)
{
    struct Hero *node;
    struct HeroBody *part;
    u16 *counter;
    s32 stopX;
    s32 mode;
    s32 clear;
    s32 zero;

    body->posX -= 0x2CC;
    counter = (u16 *)&body->step;
    *counter += 1;
    if ((s16)*counter > 5)
    {
        *counter = 0;
        effect_spawn_at(0xD1D, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
    }
    if (body->sprite->unk0 < -0x30)
    {
        body->posX = ((s32)(s16)obj_last_x(gWorld->focus) << 8) + (0x120 << 8);
        body->posY = body->data->unkDC;
        /* the parts form a ring that ends at the body's own record */
        node = body->data->first;
        zero = 0;
        clear = ~0x40;
        for (;;)
        {
            part = &node->body;
            obj_list_remove(part);
            mode = part->mode;
            mode &= clear;
            part->mode = mode;
            part->partner = (struct HeroBody *)zero;
            part->anim = (void *)zero;
            if ((void *)node == (void *)body->data)
            {
                break;
            }
            node = node->next;
        }
    }
    if (body->targetX >= body->data->unkD8)
    {
        stopX = body->data->unkD8;
        if (stopX >= body->posX)
        {
            body->posX = stopX;
            sprite_set_action(body, -1, 0, 0);
            sound_stop_song(0x11A);
            body->state = 0;
        }
    }
}

extern u8 gSys[];
/* Loads picture gTileHalfTable[picture] (the next one when gSys[0x888] & 6) as a 16-colour palette
 * into OBJ palette (first palette of entry `entry`'s part) + entry, and marks that palette dirty
 * in gSys's u16 palette mask. */
void unknown_code_08099f58(s32 entry, s32 picture)
{
    s32 paletteMask;
    s32 palette;
    u16 archiveEntry;
    u8 *src;
    void (*copy)(u8 *, u8 *, u32);

    paletteMask = gWorld->entries[entry]->part->flags;
    palette = 0;
    while (((paletteMask >> palette) & 1) == 0)
        palette++;
    palette += entry;
    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    archiveEntry = gTileHalfTable[(gSys[0x888] & 6) != 0 ? picture + 1 : picture];
    src = (u8 *)gUnk_089F46B0 + *(u32 *)(gUnk_089F46B0 + (archiveEntry << 2));
    copy(src, gUnk_02000280 + (palette << 5), 0x20);
    *(u16 *)gSys |= 1 << palette;
}

/* approach_partner stops this far to the right of its partner's target. */
#define PARTNER_SIDE_OFFSET 0x5000
#define SE_PARTNER_ARRIVE 0xD5

/* State: walks the body from its start (centerX, centerY) in a straight line, 0x200 position units
 * further each frame, to the spot PARTNER_SIDE_OFFSET right of its partner's target. On arrival it
 * plays the arrival sound, switches to action 3, snaps there and goes on to start_parts_after_16. */
void approach_partner(struct HeroBody *body)
{
    u16 *frame = (u16 *)&body->step;
    s16 offset[2];
    s16 *offsetY;
    struct HeroBody *partner;
    s32 fromX;
    s32 distance;
    s32 dx;
    s32 dy;

    *frame += 1;
    offsetY = &offset[1];
    partner = body->partner;
    fromX = body->centerX - PARTNER_SIDE_OFFSET;
    dx = partner->targetX - fromX;
    dy = partner->targetY - body->centerY;
    /* step_vector works in quarter units: offset and distance are 1/4 of the real ones */
    distance = step_vector((u16 *)&offset[0], (u16 *)offsetY, dx, dy, (s16)*frame << 7);
    body->posX = body->centerX + (offset[0] << 2);
    body->posY = body->centerY + (*offsetY << 2);
    if (((s16)*frame << 7) >= distance)
    {
        set_slot_value(SE_PARTNER_ARRIVE, -1);
        sprite_set_action(body, 3, 0, 0);
        *frame = 0;
        partner = body->partner;
        body->posX = partner->targetX + PARTNER_SIDE_OFFSET;
        body->posY = partner->targetY;
        body->state = start_parts_after_16;
    }
}

/* Called each step of a hero's drop. After 16 steps the drop is over: the action is set to 5, the 0x11A slot is
   cleared, and every hero in the chain (from data->first to data) takes over its body part from this body: the
   part copies the body's partner, flags, animation and timing, joins the object list, and runs the lookup on
   each step. Then the body moves on to drop_to_focus_b. */
void start_parts_after_16(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *part;

    if (++body->step > 0x0F)
    {
        sprite_set_action(body, 5, 0, 0);
        set_slot_value(0x11A, -1);
        hero = body->data->first;
        while (1)
        {
            part = &hero->body;
            find_frame_entry(part, 0);
            part->partner = body->partner;
            ((struct HeroFlags77Bits *)&part->flags77)->bit3 = 0;
            ((struct HeroFlags77Bits *)&part->flags77)->bit4 = 0;
            ((struct HeroFlags77Bits *)&part->flags77)->bit6 = ((struct Flags77Packed *)&body->flags77)->bit6;
            ((struct HeroFlags77Bits *)&part->flags77)->bit5 = ((struct Flags77Packed *)&body->flags77)->bit5;
            part->anim = body->anim;
            part->data->unk110 = body->data->unk110;
            part->phase = body->phase;
            part->clock = body->clock;
            part->repeats = body->repeats;
            obj_list_push_default(part);
            part->unk5C = (void (*)(struct HeroBody *))lookup_part_or_wait;
            part->unk60 = 0;
            if ((void *)hero == (void *)body->data)
                break;
            hero = hero->next;
        }
        body->step = 0;
        body->state = drop_to_focus_b;
    }
}

/* The same as drop_to_focus, for the second sequence: flies the body left (0x2CC a frame) with
 * effect 0xD1D every 6 frames; once its sprite is past the screen's left edge (x < -0x30) it jumps
 * to 0x120 right of the focus object at y data->unkDC and lets go of all its parts. When it is
 * back at data->unkD8 it stops there, stops sound 0x11A and ends (state NULL). */
void drop_to_focus_b(struct HeroBody *body)
{
    struct Hero *node;
    struct HeroBody *part;
    u16 *counter;
    s32 stopX;
    s32 mode;
    s32 clear;
    s32 zero;

    body->posX -= 0x2CC;
    counter = (u16 *)&body->step;
    *counter += 1;
    if ((s16)*counter > 5)
    {
        *counter = 0;
        effect_spawn_at(0xD1D, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
    }
    if (body->sprite->unk0 < -0x30)
    {
        body->posX = ((s32)(s16)obj_last_x(gWorld->focus) << 8) + (0x120 << 8);
        body->posY = body->data->unkDC;
        /* the parts form a ring that ends at the body's own record */
        node = body->data->first;
        zero = 0;
        clear = ~0x40;
        for (;;)
        {
            part = &node->body;
            obj_list_remove(part);
            mode = part->mode;
            mode &= clear;
            part->mode = mode;
            part->partner = (struct HeroBody *)zero;
            part->anim = (void *)zero;
            if ((void *)node == (void *)body->data)
            {
                break;
            }
            node = node->next;
        }
    }
    if (body->targetX >= body->data->unkD8)
    {
        stopX = body->data->unkD8;
        if (stopX >= body->posX)
        {
            body->posX = stopX;
            sprite_set_action(body, -1, 0, 0);
            sound_stop_song(0x11A);
            body->state = NULL;
        }
    }
}

/*
 * Task started by begin_tile_update. While the owner has its trail object (owner->child),
 * redraws the background under the trail object and under each of its trail nodes as
 * sprites (place_layer_tile, two tiles each from tile 0x200). Once the trail is gone, it
 * restores OBJ palette 15 (gUnk_02000460, saved in gWorkBuf + 0x3CD0) and the palette
 * owners begin_tile_update changed, frees the palettes place_layer_tile borrowed, and ends.
 */
void update_layer_tiles(struct LayerTileTask *task)
{
    struct HeroBody *owner = task->owner;
    struct TileNode *node;
    u32 tile;
    s32 i;

    if (owner->child != 0)
    {
        refresh_slot_flags();
        tile = 0x200;
        /* the trail object itself starts like a node (its nodes, then its position) */
        node = (struct TileNode *)&owner->child->nodes;
        while (node != 0)
        {
            place_layer_tile(node->x / 0x100, node->y / 0x100, node->z / 0x100, 0, tile);
            tile += 2;
            node = node->next;
        }
    }
    else
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gWorkBuf + 0x3CD0, gUnk_02000460, 0x20);
        ((struct SysHead0 *)gSys)->unk0 |= 0x8000;
        gModelCtx->cells[15] = gModelCtx->cells[14];
        gModelCtx->cells[14] = gModelCtx->cells[13];
        for (i = 0; i < 15; i++)
        {
            if (gModelCtx->cells[i] == 0x1FFF)
            {
                gModelCtx->cells[i] = 0xFFFF;
            }
        }
        task->active = 0;
    }
}
