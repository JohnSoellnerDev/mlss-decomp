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
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 paramA8;
    u16 timer;
    u16 dx;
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
void obj_list_push_default(struct Actor *obj);
struct Actor *obj_spawn(struct ActorData *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void on_arrive(struct Actor *obj);
void actor_slide_left_to_target(struct Actor *obj);
void obj_wait_child_then_place(struct Actor *obj);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct Actor *owner);
u32 query_contact(struct Actor *obj, u32 a, u32 b);

struct ObjFlags79Bit0
{
    u8 filler0[0x79];
    u8 bit0 : 1;
    u8 rest : 7;
};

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

void obj_spawn_arc_child(struct Actor *obj);
void obj_timer_dx_steps(struct Actor *obj);
u32 obj_contact_callback(struct Actor *obj, u32 a, u32 b);
u32 obj_link_owner_callback(struct Actor *obj);
void obj_drift_left_child(struct Actor *obj);
void obj_wait_index_then_dx(struct Actor *obj);
void obj_drift_by_target_x(struct Actor *obj);
void obj_fall_and_remove(struct Actor *obj);
void obj_place_sprite_and_remove(struct Actor *obj);
void obj_dx_timer_then_action7(struct Actor *obj);
void obj_remove_callback(struct Actor *obj);
void obj_wait_free_action2_arc(struct Actor *obj);
void obj_pose_then_spawn_arc(struct Actor *obj);

// Flight of a child thrown by obj_spawn_arc_child: over paramA0 frames it moves in a straight line
// from (dx, dy) by (paramA4, paramA8) and along a parabola that peaks 0x30 units above dh, spinning
// its pose by targetH each frame. Once it is down to 8 units it lands next to its owner's target
// with effect 0x10A5 and action 1, and drifts left faster the faster it spun.
void obj_child_arc_land(struct Actor *obj)
{
    s32 fromMid;
    s32 drop;
    s32 peakH;
    u32 effect;
    s32 px;
    s32 py;
    s32 ph;

    obj->pose->unkC += obj->targetH;
    obj->x = obj->paramA4 * (s16)obj->timer / obj->paramA0 + ((s16)obj->dx << 8);
    obj->y = obj->paramA8 * (s16)obj->timer / obj->paramA0 + ((s16)obj->dy << 8);
    fromMid = (s16)obj->timer - obj->paramA0 / 2;
    drop = (fromMid * fromMid) * obj->param9C;
    peakH = ((s16)obj->dh << 8) + 0x3000;
    obj->h = drop + peakH;
    obj->timer++;
    if (base_to_px(obj->h) <= 8)
    {
        obj->h = 8;
        obj->y = obj->owner->data->targetY + 2;
        effect = 0x10A5;
        px = base_to_px(obj->baseX);
        py = base_to_px(obj->baseY);
        ph = base_to_px(obj->baseH);
        effect_spawn_at(effect, px, py, ph, obj);
        sprite_set_action(obj, 1, 0, 0);
        ((struct ObjFlags79Bit0 *)obj)->bit0 = 1;
        switch (obj->targetH)
        {
        case 0:
            obj->targetX = 0x99;
            break;
        case 1:
            obj->targetX = 0x180;
            break;
        default:
            obj->targetX = 0x300;
            break;
        }
        obj->state = obj_drift_by_target_x;
        set_slot_value(0x3B, -1);
    }
}

// When the state is free, starts the object's wait-for-input action: sets action 5 aimed at
// the owner's target, flags it, starts its motion and switches it to obj_wait_index_then_dx.
void obj_wait_free_action5(struct Actor *obj)
{
    s32 busy = is_state_busy();
    if (busy == 0)
    {
        u8 *flags;
        sprite_set_action(obj, 5, 0, 0);
        obj->targetX = obj->owner->data->targetX + 0x3800;
        obj->targetY = obj->owner->data->targetY;
        obj->targetH = obj->baseH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = busy;
        start_motion(obj);
        obj->timer = obj->param9C;
        set_slot_value(0x81, -1);
        obj->state = obj_wait_index_then_dx;
    }
}

/* When the pose's flag 8 is set, the actor plays its action and spawns an effect, then appends a new
   child (0x4107) at the end of its child chain. The child gets the owner's link and drifts left. */
void obj_spawn_child_append(struct Actor *obj)
{
    struct Actor *spawned;
    struct Actor *tail;
    struct ActorData *data;

    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 8, 0, 0);
        effect_spawn_at(0x10B5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        data = obj->data;
        spawned = obj_spawn(data, 0x4107, obj->baseX / 0x100 - 0x12, obj->baseY / 0x100,
                            obj->baseH / 0x100 + 4, ((u32)obj->pose->unk11 << 25) >> 31, 1);
        /* the walk always ends at NULL, so the store below goes to address 0x30, as in the original */
        tail = obj->child;
        if (tail != 0)
        {
            do
            {
                tail = tail->child;
            } while (tail != 0);
        }
        tail->child = spawned;
        ((struct Flags78Bits *)&spawned->flags78)->kind = 1;
        inherit_flags_77(obj, spawned);
        spawned->callback68 = on_arrive;
        spawned->link = obj->link;
        spawned->owner = obj->owner;
        obj_list_push_default(spawned);
        spawned->cb58 = obj_link_owner_callback;
        spawned->cb5C = obj_contact_callback;
        spawned->tag = obj->tag;
        spawned->state = obj_drift_left_child;
        obj->dx = obj->paramA0;
        set_slot_value(0x85, -1);
        obj->state = obj_timer_dx_steps;
    }
}

/* Plays the wait animation while dx counts down: when dx runs out, the timer ticks. While the
   timer is left, it plays action 7 and goes on to obj_spawn_child_append; when the timer is
   used up it plays action 9 and waits for the index to reach zero (wait_for_index). */
void obj_timer_dx_steps(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        if ((s16)obj->timer == 0)
        {
            goto wait_state;
        }
        sprite_set_action(obj, 6, 0, 0);
    }
    obj->dx--;
    if ((s16)obj->dx > 0)
    {
        return;
    }
    obj->timer--;
    if ((s16)obj->timer > 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = obj_spawn_child_append;
        return;
    }
wait_state:
    sprite_set_action(obj, 9, 0, 0);
    obj->state = wait_for_index;
}

// Contact callback: if query_contact returns nothing (0), the actor starts falling and removes itself,
// with effect 0x10C6 spawned at its base point. Otherwise returns query_contact's answer.
u32 obj_contact_callback(struct Actor *obj, u32 a, u32 b)
{
    u32 result = query_contact(obj, a, b);

    if (result != 0)
    {
        return result;
    }
    obj->state = obj_fall_and_remove;
    {
        u32 effect = 0x10C6;
        s32 x = base_to_px(obj->baseX);
        s32 y = base_to_px(obj->baseY);
        s32 h = base_to_px(obj->baseH);

        effect_spawn_at(effect, x, y, h, obj);
    }
    return 0;
}

// Unlinks the object from its owner (partner link 0xFF), then sets its state to place its sprite
// and remove it. Returns 0.
u32 obj_link_owner_callback(struct Actor *obj)
{
    partner_link_update(obj, obj->owner, 0xFF);
    obj->state = obj_place_sprite_and_remove;
    return 0;
}

/* Drifts the object left by 0x133 (8.8 fixed point) per frame, wrapping back by 0x34 when it goes negative; releases it once it is 32 pixels off the left edge. */
void obj_drift_left_child(struct Actor *obj)
{
    s32 x;
    s32 oldX = obj->x;

    x = oldX + -0x133;
    obj->x = x;
    if (x < 0)
    {
        x = oldX - 0x34;
    }
    oldX = x >> 8;
    if (oldX <= -0x20)
    {
        obj_release(obj);
    }
}

/* Waits until the object's index reaches 0, then switches the sprite to action 6, takes the jump arc's
   height curve (param9C) as its dx and hands over to obj_dx_timer_then_action7. */
void obj_wait_index_then_dx(struct Actor *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->dx = obj->param9C;
        obj->state = obj_dx_timer_then_action7;
    }
}

/* Returns 1 while other is not this object's reference (data->ref38). Once it is, spawns effect 0x10AD
 * at the object's base position, switches the object to obj_remove_callback and returns 0. */
u32 obj_owner_check_place(struct Actor *obj, struct Actor *other)
{
    u32 result;
    if (other != other->data->ref38)
    {
        result = 1;
    }
    else
    {
        u32 id = 0x10AD;
        s32 x = base_to_px(obj->baseX);
        s32 y = base_to_px(obj->baseY);
        s32 h = base_to_px(obj->baseH);
        effect_spawn_at(id, x, y, h, obj);
        obj->state = obj_remove_callback;
        result = 0;
    }
    return result;
}

/* Drift step: obj->x becomes its offset from targetX (x - targetX, stored back in obj->x). The object is
 * released once that offset puts it more than 32 pixels past the left edge. */
void obj_drift_by_target_x(struct Actor *obj)
{
    s32 x = obj->x - obj->targetX;
    obj->x = x;
    if (x < 0)
    {
        x += 0xFF;
    }
    if ((x >> 8) < -0x20)
    {
        obj_release(obj);
    }
}

// While the object's pose has flag 0x08 set, the object moves to wait_for_index. Does nothing while the flag is clear.
void obj_idle_when_pose_active(struct Actor *obj)
{
    if (obj->pose->flags & 0x08)
    {
        obj->state = wait_for_index;
    }
}

/* Starts the curve when the object has no curve counter yet: sets it to 2 and paramA0 to 1. Then moves
 * on to obj_wait_free_action5. Always returns 1. */
u32 obj_init_curve_then_action5(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 2;
        obj->paramA0 = 1;
    }
    obj->state = obj_wait_free_action5;
    return 1;
}

/* Enters the arc wait state: obj_wait_free_action2_arc runs next (it waits until the object is free, then plays action 2). Returns 1 (step done). */
u32 obj_arc_init_wait(struct Actor *obj)
{
    obj->state = obj_wait_free_action2_arc;
    return 1;
}

/* Falls the actor: moves it left by 0x133 and down by 0x200 each frame, and releases it once it
   is off the left edge or has dropped to the floor. */
void obj_fall_and_remove(struct Actor *obj)
{
    s32 xOld = obj->x;
    s32 xNew = xOld - 0x133;
    s32 hOld;
    s32 hNew;
    s32 xChk;
    s32 hChk;

    obj->x = xNew;
    hOld = obj->h;
    hNew = hOld - 0x200;
    obj->h = hNew;
    xChk = xNew;
    if (xChk < 0)
    {
        xChk = xOld - 0x34;
    }
    if ((xChk >> 8) > -0x20)
    {
        hChk = hNew;
        if (hChk < 0)
        {
            hChk = hOld - 0x101;
        }
        if ((hChk >> 8) > 0)
        {
            return;
        }
    }
    obj_release(obj);
}

/* Spawns effect 0x10BE at the object's base position (in pixels), owned by the object, then
   releases the object. */
void obj_place_sprite_and_remove(struct Actor *obj)
{
    u32 effect = 0x10BE;
    s32 x = base_to_px(obj->baseX);
    s32 y = base_to_px(obj->baseY);
    s32 h = base_to_px(obj->baseH);

    effect_spawn_at(effect, x, y, h, obj);
    obj_release(obj);
}

void obj_dx_timer_then_action7(struct Actor *obj)
{
    /* While the pose's timed flag (0x8) is set, count dx down. When it reaches
       zero, switch the sprite to action 7 and move on to obj_spawn_child_append. */
    if (obj->pose->flags & 8)
    {
        obj->dx--;
        if ((s16)obj->dx <= 0)
        {
            sprite_set_action(obj, 7, 0, 0);
            obj->state = obj_spawn_child_append;
        }
    }
}

/* State handler that releases the object (obj_release); set by obj_owner_check_place once the owner is gone. */
void obj_remove_callback(struct Actor *obj)
{
    obj_release(obj);
}

/* Waits until the world is free (is_state_busy() is 0), then starts the ready action (2) and moves
 * the object's state on to obj_pose_then_spawn_arc. */
void obj_wait_free_action2_arc(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_pose_then_spawn_arc;
    }
}

/* When the pose's flag bit 3 is set, switches the sprite to action 3 and starts obj_spawn_arc_child. */
void obj_pose_then_spawn_arc(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->state = obj_spawn_arc_child;
    }
}

// Once the state isn't busy: spawns a 0x412B child at x = 0x100 px, 2 px below and above the
// object, that slides left (actor_slide_left_to_target) until it is 0x22 px right of the object,
// then sets slot 0x81 (both paramA8 branches do the same) and waits for the child
// (obj_wait_child_then_place).
void obj_spawn_child_412b(struct Actor *obj)
{
    struct Actor *child;
    struct ActorData *part;
    u32 busy;

    busy = is_state_busy();
    if (busy == 0)
    {
        part = obj->data;
        child = obj_spawn(part, 0x412B, 0x100, obj->baseY / 0x100 + 2, obj->baseH / 0x100 + 2,
                          ((u32)obj->pose->unk11 << 25) >> 31, 1);
        obj->child = child;
        ((struct ObjFlags79Bit0 *)child)->bit0 = 1;
        inherit_flags_77(obj, child);
        child->callback68 = on_arrive;
        child->link = obj->link;
        child->owner = obj->owner;
        child->tag = obj->tag;
        child->targetX = obj->baseX + 0x2200;
        child->timer = 0;
        child->state = actor_slide_left_to_target;
        if (obj->paramA8 == 0)
        {
            set_slot_value(0x81, -1);
        }
        else
        {
            set_slot_value(0x81, -1);
        }
        obj->state = obj_wait_child_then_place;
    }
}
