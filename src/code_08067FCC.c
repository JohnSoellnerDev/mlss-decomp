#include "global.h"
#include "ram_routines.h"

struct Pose
{
    u8 filler0[0xC];
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags;
};

struct ActorData
{
    u8 filler0[0x38];
    struct Actor *ref38;
    u8 filler3C[0xD8 - 0x3C];
    s32 targetX;
    s32 targetY;
    u8 fillerE0[0xEC - 0xE0];
    s16 slot;
};

struct Actor
{
    u8 filler0[0x8];
    struct Pose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x28 - 0x1C];
    struct ActorData *data;
    struct Actor *owner;
    struct Actor *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct Actor *);
    u8 filler50[0x58 - 0x50];
    u32 (*cb58)();
    u32 (*cb5C)();
    u32 (*cb60)();
    u8 filler64[0x68 - 0x64];
    void (*callback68)(struct Actor *);
    u32 link;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 filler75[0x77 - 0x75];
    u8 flags77;
    u8 flags78;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    u32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x9C - 0x90];
    s32 param9C;    // arc flight: height curve (negative); else a mode / spin value
    s32 paramA0;    // arc flight: its length in frames
    s32 paramA4;    // arc flight: x distance to the target (8.8)
    s32 paramA8;    // arc flight: y distance to the target (8.8)
    u16 timer;      // arc flight: frames flown
    u16 dx;         // arc flight: start x, y, h in whole units
    s16 dy;
    s16 dh;
};

void sprite_set_action(struct Actor *obj, u32 action, u32 arg, u32 extra);
u32 is_state_busy(void);
void wait_for_index(struct Actor *obj);
void obj_release(struct Actor *obj);
void partner_link_update(struct Actor *obj, struct Actor *other, u32 kind);
void start_motion(struct Actor *obj);
void set_slot_value(u32 id, u32 value);
void sound_stop_song(u32 song);
void sprite_entry_update(struct Pose *pose);
u32 lookup_link_slot(struct Actor *obj, u32 key);
void obj_list_push_default(struct Actor *obj);
struct Actor *obj_spawn(struct ActorData *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void on_arrive(struct Actor *obj);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct Actor *owner);

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

static inline void inherit_flags_77(struct Actor *parent, struct Actor *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)parent)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)parent)->bit5;
}

static inline s32 base_to_px(s32 v)
{
    if (v < 0)
    {
        v += 0xFF;
    }
    return v >> 8;
}

void obj_aim_at_owner_then_wait(struct Actor *obj);
void obj_follow_owner_step(struct Actor *obj);
void obj_drift_step(struct Actor *obj);
u32 actor_arc_flight_callback(struct Actor *obj);
u32 obj_find_link_or_wait(struct Actor *obj, u32 key);
void obj_timer_remove(struct Actor *obj);
void obj_child_lost_recover(struct Actor *obj);
void actor_landing_idle(struct Actor *obj);
void obj_restart_follow(struct Actor *obj);
u32 obj_owner_slot_mode2(struct Actor *obj);
u32 obj_owner_slot_mode1(struct Actor *obj);
u32 obj_owner_slot_mode0(struct Actor *obj);
void obj_count_then_wait(struct Actor *obj);
void obj_wait_free_action2_follow(struct Actor *obj);
void obj_fall_bounce_step(struct Actor *obj);
void obj_spawn_arc_child(struct Actor *obj);
void obj_child_arc_land(struct Actor *obj);
u32 obj_owner_check_place(struct Actor *obj, struct Actor *other);
void obj_idle_when_pose_active(struct Actor *obj);

/* Flies the object back along its arc (see obj_spawn_arc_child), one frame per call with the
 * timer counting down: x and y go linearly from the start toward the target, the height follows
 * the parabola param9C * (timer - duration / 2)^2 on top of the start height + 0x30. Past the
 * start it plays action 7 and waits in wait_for_index. */
void obj_drift_step(struct Actor *obj)
{
    obj->x = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
    obj->y = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
    {
        s32 fromPeak = (s16)obj->timer - obj->paramA0 / 2;
        s32 fromPeakSq = fromPeak * fromPeak;
        s32 drop = obj->param9C * fromPeakSq;
        s32 peakH = ((s16)obj->dh << 8) + 0x3000;
        obj->h = drop + peakH;
    }
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = wait_for_index;
    }
}

/* cb58 hook of an arc-flying actor: a flight never catches anything, so it always reports -1 (no contact). */
u32 actor_arc_flight_callback(struct Actor *obj)
{
    return -1;
}

/* Returns the object's link slot if lookup_link_slot finds one. Otherwise the object waits: it plays
   sprite action 1, starts a 20-frame countdown in targetX (obj_count_then_wait) and returns 0. */
u32 obj_find_link_or_wait(struct Actor *obj, u32 key)
{
    u32 found = lookup_link_slot(obj, key);
    u32 result;
    if (found == 0)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->index = found;
        obj->targetX = 0x14;
        obj->state = obj_count_then_wait;
        result = 0;
    }
    else
    {
        result = found;
    }
    return result;
}

/* Counts the object's timer down a frame; once it runs out, the object is released. */
void obj_timer_remove(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        obj_release(obj);
    }
}

/* Once the object's child is gone: stops song 0x83, resets the owner's state, refreshes both poses,
 * plays sprite action 6, counts the timer down, unlinks from the owner, and drifts on. */
void obj_child_lost_recover(struct Actor *obj)
{
    if (obj->child == 0)
    {
        sound_stop_song(0x83);
        obj->owner->state = 0;
        sprite_entry_update(obj->pose);
        sprite_entry_update(obj->owner->pose);
        sprite_set_action(obj, 6, 0, 0);
        obj->timer--;
        partner_link_update(obj, obj->owner, 0xFF);
        obj->state = obj_drift_step;
    }
}

/* Idle state for an actor that has just landed: does nothing each frame until the owner changes its state. */
void actor_landing_idle(struct Actor *obj)
{
}

/* For the first actor of a follow chain (index 0): aims it at its owner's target, 22 px to the
 * right (8.8 fixed point), sets the follow flag and restarts its motion with the follow step. */
void obj_restart_follow(struct Actor *obj)
{
    u32 index = obj->index;
    if (index == 0)
    {
        u8 *flags;
        obj->targetX = obj->owner->data->targetX + 0x1600;
        obj->targetY = obj->owner->data->targetY;
        obj->targetH = obj->baseH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = index;
        start_motion(obj);
        obj->state = obj_follow_owner_step;
    }
}

u32 obj_owner_slot_mode2(struct Actor *obj)
{
    /* Mode 2: store it in paramA0, record in param9C whether the owner's data
       has a slot (1) or none (0, slot == -1), then wait for the owner to free up
       in obj_wait_free_action2_follow. Returns 1. */
    obj->paramA0 = 2;
    if (obj->owner->data->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_wait_free_action2_follow;
    return 1;
}

/* Mode 1 of the owner-slot check: param9C records whether the owner has a slot (1) or not (0),
   then the object follows its owner in action 2. Returns 1. */
u32 obj_owner_slot_mode1(struct Actor *obj)
{
    obj->paramA0 = 1;
    if (obj->owner->data->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_wait_free_action2_follow;
    return 1;
}

/* Mode 0 of the owner-slot check: paramA0 = 0, and param9C records whether the owner has a slot
 * (1) or not (0, slot == -1). Then moves on to obj_wait_free_action2_follow. Returns 1. */
u32 obj_owner_slot_mode0(struct Actor *obj)
{
    obj->paramA0 = 0;
    if (obj->owner->data->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_wait_free_action2_follow;
    return 1;
}

/* Counts down the frames left in obj->targetX; when none are left, sets the target height to 0x300
 * and moves on to obj_fall_bounce_step. */
void obj_count_then_wait(struct Actor *obj)
{
    s32 remaining = obj->targetX - 1;
    obj->targetX = remaining;
    if (remaining <= 0)
    {
        obj->targetH = 0x300;
        obj->state = obj_fall_bounce_step;
    }
}

/* Waits until the world is no longer busy (is_state_busy), then starts sprite action 2
   and hands the object to obj_aim_at_owner_then_wait. */
void obj_wait_free_action2_follow(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_aim_at_owner_then_wait;
    }
}

/* One frame of a falling bounce: moves right by 0x200, drops the height h by the fall speed
   targetH, which gains gravity 0x66 each frame; on touching the ground (h <= 0) it lands and waits. */
void obj_fall_bounce_step(struct Actor *obj)
{
    obj->x += 0x200;
    obj->h -= obj->targetH;
    obj->targetH += 0x66;
    if (obj->h <= 0)
    {
        obj->h = 0;
        obj->state = wait_for_index;
    }
}

/* Once the object's animation ends (pose flag 8): plays action 4 and effect 0x1092 and throws
 * a child object 0x4106 to 0x36 units right of its owner's target. The child flies along a
 * parabola (obj_child_arc_land) that lasts one frame per 2 units of distance and peaks 0x30
 * units high, spinning by the object's param9C each frame. */
void obj_spawn_arc_child(struct Actor *obj)
{
    struct Actor *child;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 half;
    s32 curve;

    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 4, 0, 0);
        effect_spawn_at(0x1092, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        child = obj_spawn(obj->data, 0x4106, obj->baseX / 0x100 - 0x12, obj->baseY / 0x100,
                          obj->baseH / 0x100 + 0x10, ((u32)obj->pose->unk11 << 25) >> 31, 1);
        obj->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        inherit_flags_77(obj, child);
        child->callback68 = on_arrive;
        child->link = obj->link;
        child->owner = obj->owner;
        obj_list_push_default(child);
        child->cb60 = obj_owner_check_place;
        child->tag = obj->tag;
        child->timer = 0;

        // Start (dx, dy, dh, whole units) and target (8.8 fixed point) of the flight.
        child->targetX = obj->owner->data->targetX + 0x3600;
        child->targetY = obj->owner->data->targetY;
        child->targetH = child->baseH;
        child->dx = child->baseX / 0x100;
        child->dy = child->baseY / 0x100;
        child->dh = child->baseH / 0x100;
        dx = child->targetX - ((s16)child->dx << 8);
        dy = child->targetY - (child->dy << 8);
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);

        // Height = 0x30 - curve * (timer - duration / 2)^2, so curve = 0x30 / half^2.
        duration = dist / 0x200;
        half = duration / 2;
        curve = 0x3000 / (half * half);
        if (curve == 1)
        {
            curve = 2;
        }
        child->param9C = -curve;
        child->paramA0 = duration;
        child->paramA4 = dx;
        child->paramA8 = dy;
        child->timer = 0;
        child->state = obj_child_arc_land;
        child->targetH = obj->param9C; // spin per frame while in flight
        set_slot_value(0x57, -1);
        obj->state = obj_idle_when_pose_active;
    }
}
