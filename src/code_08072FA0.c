#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x0C];
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler1[0xEC - 0xE4];
    s16 unkEC;
    u8 filler2[0xF6 - 0xEE];
    s16 unkF6;
};

struct ActorWorld
{
    u8 filler0[0x58];
    u8 *partners[8];
};

extern struct ActorWorld *gWorld;

struct Flags77Bits
{
    u8 low : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 high : 1;
};

struct Flags79Bits
{
    u8 bit0 : 1;
    u8 low : 2;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct Flags76Bits
{
    u8 low : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct ChainNode
{
    struct ChainNode *next;
    s32 x;
    s32 y;
    s32 h;
};

#define EFFECT_SLIDE_TRAIL 0x2276 /* effect_spawn_at type left behind every 5 frames of a dive */

extern u16 gUnk_03000E80[];
extern u16 gUnk_03000E98[];

struct ActorObj
{
    u8 filler0[0x08];
    struct ActorPose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x28 - 0x1C];
    struct ActorPart *part;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActorObj *);
    u8 filler50[0x58 - 0x50];
    void (*handler58)(struct ActorObj *);
    u8 filler5C[0x60 - 0x5C];
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 group;
    u8 depth;
    u8 flags76;
    u8 flags77;
    u8 flags78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x9C - 0x90];
    s32 param9C; /* slides (prepare_slide_timing, start_slide_to_owner): height arc factor per step² */
    s32 paramA0; /* slides: number of steps */
    s32 paramA4; /* slides: X distance to cover (1/256 px) */
    s32 paramA8; /* slides: Y distance to cover (1/256 px) */
    u16 timer;   /* slides: current step */
    u16 dx;      /* slides: start X, Y and height in whole pixels */
    s16 dy;
    s16 dh;
};

u32 sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
u32 partner_link_update(struct ActorObj *obj, u32 partner, u32 mode);
u32 lookup_link_slot(struct ActorObj *obj);
u32 mt19937_next(void);
void anim_bit200_step(struct ActorPart *part, u32 value);
void set_slot_value(u32 id, s32 value); /* plays sound/song id (queue_song_play); -1 keeps the volume */
void sound_stop_song(u32 song);
void obj_list_remove(struct ActorObj *obj);
void obj_release(struct ActorObj *obj);
void obj_list_push_default(struct ActorObj *obj);
void lookup_then_slide(struct ActorObj *obj);
void spawn_child_and_arm(struct ActorObj *obj);
void spawn_slot_sprite(struct ActorObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
void start_motion(struct ActorObj *obj);
void wait_for_index(struct ActorObj *obj);
void finish_when_index_zero(struct ActorObj *obj);
void wait_timer_then_place(struct ActorObj *obj);
void link_owner_then_wait(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_detach_active(struct ActorPose *pose);
void resolve_contact_action(struct ActorObj *owner, struct ActorObj *obj, s32 a, s32 b, u32 code);
void wait_counter_then_finish(struct ActorObj *obj);
void notify_when_index_zero(struct ActorObj *obj);

void reset_height_motion(struct ActorObj *obj);
void spawn_child_and_place(struct ActorObj *obj);
void place_and_move_fixed(struct ActorObj *obj);
void timer_spawn_grandchild(struct ActorObj *obj);
void obj_fall_and_split(struct ActorObj *obj);
void anim_track_slot(struct ActorObj *obj);
void move_by_speed_xy(struct ActorObj *obj);
void move_by_speed_then_land(struct ActorObj *obj);
void scroll_obj_out(struct ActorObj *obj);
u32 roll_action_chance(struct ActorObj *obj, struct ActorObj *target);
u32 bind_part_then_step(struct ActorObj *obj, u32 part);
void scroll_obj_out_and_free(struct ActorObj *obj);
void timer_then_step_2b35(struct ActorObj *obj);
void timer_30_when_idle(struct ActorObj *obj);
void count_dx_and_notify(struct ActorObj *obj);
u32 lookup_part_b_then_step(struct ActorObj *obj);
void remove_child_and_move(struct ActorObj *obj);
void timer_then_anim5(struct ActorObj *obj);
s32 arm_slot_anim_2f_then_follow(struct ActorObj *obj);
s32 arm_slot_anim_2f_then_step_2e0d(struct ActorObj *obj);
void slot_anim_2f_then_follow(struct ActorObj *obj);
void slot_anim_2f_then_step_2e0d(struct ActorObj *obj);
void slot_follow_move(struct ActorObj *obj);
void slide_to_anchor_start(struct ActorObj *obj);
void action16_when_index_zero(struct ActorObj *obj);
void begin_fx_wait(struct ActorObj *obj);
void advance_offset_then_notify(struct ActorObj *obj);
void pose_action15_then_exit(struct ActorObj *obj);
void spawn_child_at_base(struct ActorObj *obj);
void timer_then_target_from_owner(struct ActorObj *obj);
void prepare_slide_timing(struct ActorObj *obj);
void slide_step(struct ActorObj *obj);
void wait_timer_then_settle(struct ActorObj *obj);
void start_slide_to_owner(struct ActorObj *obj);
void slide_step_with_pose(struct ActorObj *obj);
void hover_bob_step(struct ActorObj *obj);
void settle_to_data_target(struct ActorObj *obj);
void step_child_chain(struct ActorObj *obj);
void step_child_chain_b(struct ActorObj *obj);

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

struct Flags79Bit5
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 rest : 2;
};

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

void notify_effect_unlink_finish(struct ActorObj *obj);
void lookup_then_notify(struct ActorObj *obj);
void settle_to_owner_data(struct ActorObj *obj);
void pose_action0_then_idle(struct ActorObj *obj);
void on_arrive(struct ActorObj *obj);

/* State: once the current animation is over (pose flag 8), plays action 3, spawns effect 0x2266 at the
   obj's base and a 0x4144 child 0x20 above it, facing the same way. The child keeps the obj's flags,
   owner and group, moves (speed 0x400) to the obj's position raised by 0x80 pixels and then settles on
   its owner's data (settle_to_owner_data). Plays sound 0x10B; the obj goes on to pose_action0_then_idle. */
void spawn_child_at_base(struct ActorObj *obj)
{
    struct ActorObj *child;

    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0x2266, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        /* the last argument but one: the pose's mirror bit (bit 6 of unk11) */
        child = obj_spawn(obj->part, 0x4144, obj->baseX / 0x100, obj->baseY / 0x100,
                          obj->baseH / 0x100 + 0x20, ((u32)obj->pose->unk11 << 25) >> 31, 1);
        obj->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 3;
        ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
        ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
        child->handler68 = on_arrive;
        child->unk6C = obj->unk6C;
        child->owner = obj->owner;
        obj_list_push_default(child);
        child->handler58 = notify_effect_unlink_finish;
        child->handler60 = lookup_then_notify;
        /* move to the obj's position, 0x80 pixels higher */
        child->targetX = obj->posX;
        child->targetY = obj->posY;
        child->targetH = obj->posH + 0x8000;
        ((struct Flags79Bit5 *)&child->flags79)->bit5 = 1;
        child->motionSpeed = 0x400;
        child->motionStart = 0;
        start_motion(child);
        child->group = obj->group;
        child->state = settle_to_owner_data;
        set_slot_value(0x10B, -1);
        obj->state = pose_action0_then_idle;
    }
}

/* Counts the timer down; when it runs out, takes the owner's part position as the target, starts
   the dive motion (speed 0x280) with the trail flag set, and moves on to finish_when_index_zero. */
void timer_then_target_from_owner(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        struct ActorPart *ownerPart;
        s32 flags;

        sprite_set_action(obj, 1, 0, 0);
        obj->targetX = (ownerPart = obj->owner->part)->targetX;
        obj->targetY = ownerPart->targetY;
        obj->targetH = ownerPart->targetH;
        flags = obj->flags79;
        flags |= 0x20;
        obj->flags79 = flags;
        obj->motionSpeed = 0x280;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = finish_when_index_zero;
    }
}

/* Plays action 2 and sets up a jump from the obj's base (dx, dy, dh) to its part's target for
   slide_step: one step per 4 pixels of ground distance, and a height arc factor that peaks 0x30
   pixels above the start halfway through (at least 2 in size). */
void prepare_slide_timing(struct ActorObj *obj)
{
    s32 distX;
    s32 distY;
    s32 dist;
    s32 steps;
    s32 halfSteps;
    s32 arcFactor;

    sprite_set_action(obj, 2, 0, 0);
    obj->targetX = obj->part->targetX;
    obj->targetY = obj->part->targetY;
    obj->targetH = obj->part->targetH;
    obj->dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->dh = obj->baseH / 0x100;
    distX = obj->targetX - ((s16)obj->dx << 8);
    distY = obj->targetY - ((s16)obj->dy << 8);
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(distX * distX + distY * distY);
    if (dist < 0)
    {
        dist += 0x3FF;
    }
    steps = dist >> 10; /* 4 px (0x400 in 1/256 px) per step */
    halfSteps = steps / 2;
    arcFactor = 0x3000 / (halfSteps * halfSteps);
    if (arcFactor == 1)
    {
        arcFactor = 2;
    }
    obj->param9C = -arcFactor;
    obj->paramA0 = steps;
    obj->paramA4 = distX;
    obj->paramA8 = distY;
    obj->timer = 0;
    obj->state = slide_step;
}

/* State set by prepare_slide_timing: spins the pose and moves the obj one step along a jump arc
   from its start (dx, dy, dh) to its part's target, peaking 0x30 pixels above the start. After the
   last step: plays sound 0xCC, spawns effect 0x226E at the part's target, makes the part's object
   react to the hit (contact action 0x13, or 0x12 when its owner's part has unkEC == -1) and play
   action 1, then moves the obj off screen and waits 30 frames (wait_counter_then_finish). */
void slide_step(struct ActorObj *obj)
{
    struct ActorPart *part;
    struct ActorObj *hitObj;
    struct ActorObj *hitOwner;
    s32 fromMid;
    s32 arc;
    s32 base;

    obj->pose->unkC += 0x400;
    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
    fromMid = (s16)obj->timer - obj->paramA0 / 2;
    arc = fromMid * fromMid * obj->param9C;
    base = (s16)obj->dh << 8;
    base += 0x3000;
    obj->posH = arc + base;
    obj->timer++;
    if ((s16)obj->timer > obj->paramA0)
    {
        set_slot_value(0xCC, -1);
        part = obj->part;
        effect_spawn_at(0x226E, part->targetX / 0x100, part->targetY / 0x100,
                        part->targetH / 0x100, obj);
        /* the object the part embeds at +8 */
        hitObj = (struct ActorObj *)((u8 *)obj->part + 8);
        hitOwner = hitObj->owner;
        resolve_contact_action(hitOwner, hitObj, hitObj->posX / 0x100, hitObj->posH / 0x100,
                               hitOwner->part->unkEC != -1 ? 0x13 : 0x12);
        sprite_set_action(hitObj, 1, 0, 0);
        obj->targetX = 30; /* frames for wait_counter_then_finish */
        obj->state = wait_counter_then_finish;
        obj->posX = 300 << 8; /* off screen */
    }
}

/* Counts the actor's timer down while its pose is ready (pose flag 8). When it runs out, the actor
   goes to action 4, sets its target to its own position lifted 0x80 px, starts the settle motion
   (flags79 bit 5, speed 0x400) and waits for its index to reach zero (notify_when_index_zero). */
void wait_timer_then_settle(struct ActorObj *obj)
{
    s32 flags79;

    if (obj->pose->flags & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action(obj, 4, 0, 0);
            obj->targetX = obj->posX;
            obj->targetY = obj->posY;
            obj->targetH = obj->posH + 0x8000;
            flags79 = obj->flags79;
            flags79 |= 0x20;
            obj->flags79 = flags79;
            obj->motionSpeed = 0x400;
            obj->motionStart = 0;
            start_motion(obj);
            set_slot_value(0xD3, -1);
            obj->state = notify_when_index_zero;
        }
    }
}

/* Plays action 5 and sets up a dive from the obj's base (dx, dy, dh) down to its owner's part target:
   one step per 3 pixels of ground distance, with a height arc factor that brings the height from dh to 0
   over those steps (at least 2). Keeps param9C in targetH until the dive ends, clears flags77 bits 5-6,
   puts the obj back on the default list (handler60 = lookup_then_slide) and goes on to
   slide_step_with_pose, with targetX as its 5-frame trail-effect countdown. */
void start_slide_to_owner(struct ActorObj *obj)
{
    struct ActorPart *part;
    s32 distX;
    s32 distY;
    s32 steps;
    s32 arcFactor;

    sprite_set_action(obj, 5, 0, 0);
    obj->targetH = obj->param9C;
    obj->dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->dh = obj->baseH / 0x100;
    part = obj->owner->part;
    distX = part->targetX - ((s16)obj->dx << 8);
    distY = part->targetY - ((s16)obj->dy << 8);
    steps = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distX * distX + distY * distY) / 0x300;
    arcFactor = ((s16)obj->dh << 8) / (steps * steps);
    if (arcFactor == 1)
    {
        arcFactor = 2;
    }
    obj->param9C = arcFactor;
    obj->paramA0 = steps;
    obj->paramA4 = distX;
    obj->paramA8 = distY;
    obj->timer = 0;
    ((struct Flags77Bits *)&obj->flags77)->bit6 = 0;
    ((struct Flags77Bits *)&obj->flags77)->bit5 = 0;
    obj_list_push_default(obj);
    obj->handler60 = lookup_then_slide;
    obj->state = slide_step_with_pose;
    obj->targetX = 5;
}

/* One step of the dive start_slide_to_owner set up: leaves a trail effect every 5 frames, turns the
 * pose by up to a quarter turn, moves X and Y linearly and the height along a parabola down to 0.
 * After the last step it restores param9C from targetH and goes on to hover_bob_step at angle
 * 0xC000. */
void slide_step_with_pose(struct ActorObj *obj)
{
    struct ActorPose *pose;
    s32 stepsLeft;

    obj->targetX--;
    if (obj->targetX <= 0)
    {
        effect_spawn_at(EFFECT_SLIDE_TRAIL, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->targetX = 5;
    }
    pose = obj->pose;
    pose->unkC = (-((s16)obj->timer << 14)) / obj->paramA0;
    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
    stepsLeft = (s16)obj->timer - obj->paramA0;
    obj->posH = (stepsLeft * stepsLeft) * obj->param9C;
    obj->timer++;
    if ((s16)obj->timer > obj->paramA0)
    {
        obj->timer = 0xC000;
        obj->paramA0 = 0;
        obj->param9C = obj->targetH;
        obj->state = hover_bob_step;
    }
}

/* Not matching yet: two instructions are in a different order. The original sets `none` (-1 in r7)
 * before it stores the new timer; here that set comes after the store (the 0 in r8 comes from the
 * timer store's read-modify-write and is already in place). The value has to be computed before
 * `none = -1` but stored after it, without a zero extension. Only a second store of the same value
 * after `none = -1` does that (`obj->timer &= 0xFFFF;` or `obj->timer = obj->timer;`, the first store
 * is then dropped as dead), and that statement does nothing. Ruled out: u16/s16/s32 locals (the
 * local gets zero-extended, or the add uses an SImode constant), `& 0xFFFF` on an s32 local, union
 * and struct locals, 16-bit bit-field views, a u16-returning inline helper, inline angle setters
 * taking the angle or a delta, chained stores into the pose or a local, `none = -1` before the
 * decrement. */
NONMATCH("asm/code_08072FA0/hover_bob_step.s", void hover_bob_step(struct ActorObj *obj))
{
    struct ActorPart *part;
    s32 tgtX;
    s32 tgtY;
    s32 tgtH;
    s32 none;
    u16 now;

    obj->targetX--;
    if (obj->targetX <= 0)
    {
        effect_spawn_at(0x2276, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->targetX = 5;
    }
    obj->timer -= 0x180;
    none = -1;
    obj->pose->unkC = obj->timer;
    part = obj->owner->part;
    tgtX = part->targetX;
    tgtY = part->targetY;
    tgtH = part->targetH + 0x4800;
    obj->posY = tgtY;
    obj->posX = tgtX + (gCosineTable[((s16)obj->timer / 0x100) & 0xFF] / 0x40) * 144;
    obj->posH = tgtH + (gSineTable[((s16)obj->timer / 0x100) & 0xFF] / 0x40) * 72;
    now = obj->timer;
    if (now > 0x8000)
    {
        obj->paramA0 = 1;
    }
    if (now <= 0x3FFF && obj->paramA0 != 0)
    {
        if (((struct Flags76Bits *)&obj->owner->flags76)->mode != 1)
        {
            set_slot_value(0xD3, none);
            sprite_set_action(obj, 4, 0, 0);
            obj->pose->unkC = 0;
        }
        else
        {
            obj->paramA0 = 0;
            if (--obj->param9C > 0)
            {
                set_slot_value(0x10E, none);
                return;
            }
            set_slot_value(0xD3, none);
            sprite_set_action(obj, 4, 0, 0);
            obj->pose->unkC = 0;
        }
        obj->state = wait_for_index;
    }
}
END_NONMATCH

/* State: spins the pose (angle pose->unkC += 0x800 a frame) until index drops to 0, then plays
   action 1 at a half turn (0x8000), moves (speed 0x500) to 0x20 px above its part's target, plays
   sound 0x8B and goes on to link_owner_then_wait. */
void settle_to_data_target(struct ActorObj *obj)
{
    struct ActorPart *part;
    s32 index;
    s32 flags;

    obj->timer += 0x800;
    obj->pose->unkC = obj->timer;
    index = obj->index;
    if (index == 0)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->pose->unkC = 0x8000;
        obj->targetX = (part = obj->part)->targetX;
        obj->targetY = part->targetY;
        obj->targetH = part->targetH + 0x2000;
        flags = obj->flags79;
        flags |= 0x20;
        obj->flags79 = flags;
        obj->motionSpeed = 0x500;
        obj->motionStart = index;
        start_motion(obj);
        set_slot_value(0x8B, -1);
        obj->state = link_owner_then_wait;
    }
}

/* Moves obj's chain of sprite nodes (the list at +0x0C) along the line from its target to
   (dx, dy, dh + 8) px. Node i sits at gUnk_03000E80[i] / 256 of the way and advances 12/256 a
   frame; past the end its progress goes back to 0 and obj->timer is set to 1. Nodes with no
   progress are parked off screen (0x100 px). */
void step_child_chain(struct ActorObj *obj)
{
    struct ChainNode *node = (struct ChainNode *)((u8 *)obj + 0x0C);
    s32 dX = ((s16)obj->dx << 8) - obj->targetX;
    s32 dY = ((s16)obj->dy << 8) - obj->targetY;
    s32 dH = (((s16)obj->dh + 8) << 8) - obj->targetH;
    s32 unit = 0x100;
    s32 i = 0;

    while (node != 0)
    {
        if (gUnk_03000E80[i] != 0)
        {
            s32 progress;

            node->x = obj->targetX + (gUnk_03000E80[i] * dX) / unit;
            node->y = obj->targetY + (gUnk_03000E80[i] * dY) / unit;
            node->h = obj->targetH + (gUnk_03000E80[i] * dH) / unit;
            progress = gUnk_03000E80[i] + 0xC;
            gUnk_03000E80[i] = progress;
            if ((u16)progress > 0xFF)
            {
                gUnk_03000E80[i] = 0;
                obj->timer = 1;
            }
        }
        else
        {
            node->x = 0x10000;
            node->y = 0x10000;
            node->h = 0x10000;
        }
        node = node->next;
        i++;
    }
}

/* Like step_child_chain, with the second progress table: moves obj's chain of sprite nodes (the
   list at +0x0C) along the line from its target to (dx, dy, dh + 8) px. Node i sits at
   gUnk_03000E98[i] / 256 of the way and advances 12/256 a frame; past the end its progress goes
   back to 0 and obj->timer is set to 1. Nodes with no progress are parked off screen (0x100 px). */
void step_child_chain_b(struct ActorObj *obj)
{
    struct ChainNode *node = (struct ChainNode *)((u8 *)obj + 0x0C);
    s32 dX = ((s16)obj->dx << 8) - obj->targetX;
    s32 dY = ((s16)obj->dy << 8) - obj->targetY;
    s32 dH = (((s16)obj->dh + 8) << 8) - obj->targetH;
    s32 unit = 0x100;
    s32 i = 0;

    while (node != 0)
    {
        if (gUnk_03000E98[i] != 0)
        {
            s32 progress;

            node->x = obj->targetX + (gUnk_03000E98[i] * dX) / unit;
            node->y = obj->targetY + (gUnk_03000E98[i] * dY) / unit;
            node->h = obj->targetH + (gUnk_03000E98[i] * dH) / unit;
            progress = gUnk_03000E98[i] + 0xC;
            gUnk_03000E98[i] = progress;
            if ((u16)progress > 0xFF)
            {
                gUnk_03000E98[i] = 0;
                obj->timer = 1;
            }
        }
        else
        {
            node->x = 0x10000;
            node->y = 0x10000;
            node->h = 0x10000;
        }
        node = node->next;
        i++;
    }
}
