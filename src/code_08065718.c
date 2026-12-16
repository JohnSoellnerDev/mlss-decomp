#include "global.h"
#include "structs.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"

struct ActorPart
{
    u8 filler0[0xB4];
    u16 unkB4;
    u8 filler1[0xD8 - 0xB6];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler2[0xEC - 0xE4];
    s16 slot;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 id, s32 value);
void obj_release(struct ActorObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
u32 effect_from_table_obj(struct ActorObj *obj, u32 id);
u32 lookup_slot(struct ActorObj *obj);
void wait_for_index(struct ActorObj *obj);
void obj_query_part_action3(struct ActorObj *obj);
void obj_pose_active_effect_c(struct ActorObj *obj);
extern u32 gUnk_03000E3C;
void obj_place_sprite_finish_b(struct ActorObj *obj);
u32 query_contact(struct ActorObj *obj);

/* Forward declarations for states this file hands to each other before they are defined. */
u32 obj_lookup_place_cull(struct ActorObj *obj);
void obj_pose_active_finish(struct ActorObj *obj);
void obj_pose_active_effect_b(struct ActorObj *obj);
u32 obj_lookup_slot_then_state_bc0(struct ActorObj *obj);
void obj_move_place_cull(struct ActorObj *obj);
void obj_no_sprite_idle(struct ActorObj *obj);
void obj_timer_spawn_effect_place(struct ActorObj *obj);

struct ActorObj *obj_spawn(struct ActorPart *part, u32 kind, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_list_push_default(struct ActorObj *obj);
void on_arrive(struct ActorObj *obj);
void obj_no_sprite_idle_b(struct ActorObj *obj);

// The spawned child takes over the kind and two flag bits of its parent.
static inline void obj_child_flags(struct ActorObj *obj, struct ActorObj *child, u32 kind)
{
    ((struct Flags78Bits *)&child->dir)->kind = kind >> 5;
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
}

/* Counts the timer down; when it runs out, switches to action 4 and throws a child sprite (kind 0x40DC)
   from 0x30 px right of the owner's target point, 0x48 px above this object. The child takes over the
   parent's handlers and owner, arcs left towards its own spawn point (obj_move_place_cull) and the parent
   plays song 0x10F (set_slot_value queues a song; -1 keeps the volume) and waits without a sprite. */
void obj_timer_spawn_child_a(struct ActorObj *obj)
{
    struct ActorObj *child;

    if ((s16)--obj->timer > 0)
        return;
    sprite_set_action(obj, 4, 0, 0);
    child = obj_spawn(obj->part, 0x40DC, obj->owner->part->targetX / 256 + 0x30, obj->owner->part->targetY / 256,
                      obj->baseH / 256 + 0x48, ((struct PoseBits6 *)&obj->pose->unk11)->bit6, 1);
    obj->child = child;
    obj_child_flags(obj, child, 0x40);
    child->handler68 = on_arrive;
    child->unk6C = (u32)obj->unk6C;
    child->owner = obj->owner;
    obj_list_push_default(child);
    child->handler60 = (void (*)(struct ActorObj *))obj_lookup_slot_then_state_bc0;
    child->targetX = child->baseX;
    child->targetH = child->baseH;
    child->state = obj_move_place_cull;
    set_slot_value(0x10F, -1);
    obj->state = obj_no_sprite_idle_b;
}

/* Counts the timer down; when it runs out, spawns a child sprite (kind 0x40DD) at the owner's
   target point, 2 px lower, at this object's height and facing its way. The child takes over the
   parent's handlers and owner and, 8 frames after its pose ends, starts its effect
   (obj_timer_spawn_effect_place); the parent plays sound 0x8C (set_slot_value queues a song; -1
   keeps the volume) and waits for the child to go (obj_no_sprite_idle). */
void obj_timer_spawn_child_b(struct ActorObj *obj)
{
    struct ActorObj *child;

    if ((s16)--obj->timer > 0)
        return;
    child = obj_spawn(obj->part, 0x40DD, obj->owner->part->targetX / 256, obj->owner->part->targetY / 256 + 2,
                      obj->baseH / 256, ((struct PoseBits6 *)&obj->pose->unk11)->bit6, 1);
    obj->child = child;
    obj_child_flags(obj, child, 0x20);
    child->handler68 = on_arrive;
    child->unk6C = (u32)obj->unk6C;
    child->owner = obj->owner;
    obj_list_push_default(child);
    child->timer = 8;
    child->state = obj_timer_spawn_effect_place;
    set_slot_value(0x8C, -1);
    obj->state = obj_no_sprite_idle;
}

/* While the pose's flag 8 is set, counts the object's timer down; when it runs out, plays action 1, spawns the placement effects, hands the object to obj_lookup_place_cull and moves to obj_pose_active_effect_b. */
void obj_timer_spawn_effect_place(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            sprite_set_action(obj, 1, 0, 0);
            gUnk_03000E3C = effect_from_table_obj(obj, 0x14F2);
            obj->handler5C = (void (*)(struct ActorObj *))obj_lookup_place_cull;
            effect_spawn_at(0xF16, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
            obj->state = obj_pose_active_effect_b;
        }
    }
}

/* Checks the object's contact (query_contact). If there is none, spawns effect 0xF24 at the object's
   base position, releases the object and puts it in its finish pose. Returns the contact result. */
u32 obj_lookup_place_cull(struct ActorObj *obj)
{
    u32 contact = query_contact(obj);

    if (contact == 0)
    {
        effect_spawn_at(0xF24, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj_release(obj);
        obj->state = obj_pose_active_finish;
    }
    return contact;
}

/* Once the pose's animation is over (flags bit 3 set), releases the object. */
void obj_pose_active_finish(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        obj_release(obj);
    }
}

/* When the object's pose has flag 8 set, plays action 2, spawns effect 0x1509 (kept in
   gUnk_03000E3C) and switches to the state that waits on that effect (obj_pose_active_effect_c). */
void obj_pose_active_effect_b(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 2, 0, 0);
        gUnk_03000E3C = effect_from_table_obj(obj, 0x1509);
        obj->handler5C = obj_query_part_action3;
        obj->state = obj_pose_active_effect_c;
    }
}

/* Returns the object's slot if lookup_slot finds one. Otherwise moves the object to
   obj_place_sprite_finish_b and returns 0. */
u32 obj_lookup_slot_then_state_bc0(struct ActorObj *obj)
{
    u32 slot = lookup_slot(obj);

    if (slot != 0)
    {
        return slot;
    }
    obj->state = obj_place_sprite_finish_b;
    return 0;
}

/* Moves a dropping object one frame: it drifts left (posX -= 0xE6) and its height falls with the square
   of its horizontal distance to targetX (17 per px squared). Once the height reaches 2047 or below it
   spawns effect 0xF08 at its base position and is released. */
void obj_move_place_cull(struct ActorObj *obj)
{
    s32 dxPx;
    s32 height;
    s32 distSq;
    s32 drop;

    obj->pose->unkC += 0x200;
    obj->posX -= 0xE6;
    dxPx = obj->posX - obj->targetX;
    if (dxPx < 0)
        dxPx += 0xFF;
    dxPx >>= 8;
    distSq = dxPx * dxPx;
    drop = distSq * 17;
    height = obj->targetH - drop;
    obj->posH = height;
    if (height <= 2047)
    {
        effect_spawn_at(0xF08, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj_release(obj);
    }
}

/* State handler: once the object's child is gone, resets its sprite action and moves to wait_for_index. */
void obj_no_sprite_idle(struct ActorObj *obj)
{
    if (obj->child == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = wait_for_index;
    }
}
