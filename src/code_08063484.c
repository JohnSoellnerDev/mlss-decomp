#include "global.h"
#include "structs.h"
#include "struct/sprite.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/chain.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "actor/actor_inline.h"

/* ActorPose.flags bit: the current animation has finished. */
#define POSE_FLAG_ANIM_DONE 0x08

static inline void set_rebuild_flag(struct Actor *obj)
{
    u8 *flags = &obj->flags;

    *flags = *flags | 0x20;
}

u32 mt19937_next(void);

/* Per-frame update of a chained effect object: while its owner is not hidden (unk76 bit 7) and has
   no height, it is linked to the owner (partner_link_update). Its timer counts down, and when it
   reaches zero the object's part timer is cleared if the part has no child, and the object is released. */
void obj_chain_cull(struct Actor *obj)
{
    s32 t;

    if ((((obj->owner)->mode & 0x80) == 0) && (obj->owner)->posZ == 0)
    {
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    }
    t = obj->timer;
    obj->timer = t - 1;
    if ((t << 16) <= 0)
    {
        if (obj->part->sub8.child == 0)
        {
            obj->part->sub8.timer = 0;
        }
        obj_release((struct PoolObj *)obj);
    }
}

/* Waits until the object's child has finished, then stops song 0x10B and sets sprite action 0xD. One
 * placement is used up (paramA0 counts the placements left): with more to go it waits 12 frames
 * and places again, otherwise it goes idle. */
void obj_chain_wait(struct Actor *obj)
{
    if (obj->child == 0)
    {
        sound_stop_song(0x10B);
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->paramA0--;
        if (obj->paramA0 > 0)
        {
            obj->timer = 0xC;
            obj->state = (void (*)(struct Actor *))obj_timer_place_a;
        }
        else
        {
            obj->state = (void (*)(struct Actor *))obj_action_e_idle;
        }
    }
}

/* Records in param9C whether the owner's part has a slot (slot != -1), marks the object as one step
   from placing (paramA0 = 1) and moves it to obj_place_and_notify. */
u32 obj_check_target_slot(struct Actor *obj)
{
    if ((obj->owner)->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->paramA0 = 1;
    obj->state = (void (*)(struct Actor *))obj_place_and_notify;
    return 1;
}

/* Random wait step: param9C is 0 when the owner's part has no slot (slot -1), 1 otherwise. paramA0 gets a
   random 2 or 3, and the object waits for the ready action 2 state. */
u32 unknown_code_0806355c(struct Actor *obj)
{
    if ((obj->owner)->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->paramA0 = (mt19937_next() & 1) + 2;
    obj->state = (void (*)(struct Actor *))chain_obj_wait_ready_action2;
    return 1;
}

/* Plays sprite action 0xE on obj and moves it to wait_for_index. */
void obj_action_e_idle(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
}

/* Counts the object's place timer down one frame at a time. When it runs out, plays
 * sprite action 0xA, spawns effect 0x105D at the object's base (in 0x100 units), and
 * moves on to obj_pose_action_b. */
void obj_timer_place_a(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        effect_spawn_at(0x105D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_pose_action_b;
    }
}

/* When the pose's flag bit 3 is set, switches the sprite to action 0xB and starts obj_begin_chain. */
void obj_pose_action_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_begin_chain;
    }
}

/* Once the pose has flag 8 set: plays sprite action 0xA, spawns effect 0x105D at the object's base
 * position (0x100 units), starts sound 0x10A at its last volume, and moves on to obj_pose_action_b. */
void obj_place_and_notify(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        effect_spawn_at(0x105D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        set_slot_value(0x10A, -1);
        obj->state = (void (*)(struct Actor *))obj_pose_action_b;
    }
}

/* Chain step: waits until the object is no longer busy, then plays animation action 2 and moves to obj_motion_fast_start. */
void chain_obj_wait_ready_action2(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_motion_fast_start;
    }
}

/* Once the actor's pose has finished its animation, sends it on a fast motion to the fixed
   target (0x7000, 0x6800) and sets the state that waits for it to arrive. */
void obj_motion_fast_start(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        obj->targetX = 0x7000;
        obj->targetY = 0x6800;
        obj->targetZ = obj->baseZ;
        set_rebuild_flag(obj);
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = (void (*)(struct Actor *))chain_obj_index_wait_action4;
    }
}

/* Waiting for the chain: once the object's index reaches 0, it plays action 4 (or 7 when param9C
 * is set) and hands over to the timer state. */
void chain_obj_index_wait_action4(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        }
        obj->state = (void (*)(struct Actor *))obj_timer_action5;
    }
}

/* When the pose's flag 8 is set, plays action 5 (action 8 if param9C is set), waits 30
   frames, then hands over to obj_timer_action6. */
void obj_timer_action5(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        }
        obj->timer = 0x1E;
        obj->state = (void (*)(struct Actor *))obj_timer_action6;
    }
}

/* Counts the object's timer down one frame at a time. When it runs out, plays sprite action 6
 * (action 9 if param9C is set) and moves on to obj_place_and_notify. */
void obj_timer_action6(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        }
        obj->state = (void (*)(struct Actor *))obj_place_and_notify;
    }
}

/* Once the current animation ends: action 7, effect 0x12AB at the base point, and spawns child
   object 0x40F4 12 px left of, 2 px below and 16 px above it, facing the same way. The child
   inherits the owner, tag, flags and paramA8, gets its contact handlers and starts in
   obj_alloc_anim; sound 0x11C plays and obj idles in obj_idle_action8. */
void obj_spawn_child_11c(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        effect_spawn_at(0x12AB, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40F4, obj->baseX / 0x100 - 12, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 16, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
        obj->child = child;
        obj_child_flags(obj, child, 0x20);
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(u32)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler58 = (void (*)(struct Actor *))obj_unlink_end;
        child->handler5C = (void (*)(struct Actor *))obj_query_part3;
        child->drawGroup = obj->drawGroup;
        child->timer = 0;
        child->paramA8 = obj->paramA8;
        child->state = (void (*)(struct Actor *))obj_alloc_anim;
        set_slot_value(0x11C, -1);
        obj->state = (void (*)(struct Actor *))obj_idle_action8;
    }
}
