#include "global.h"
#include "struct/spline_path.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "actor/actor_motion.h"
#include "actor/pose_steps.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "battle/partner_contact.h"
#include "actor/actor_candidates.h"
#include "struct/actor_part.h"

u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
/* Heap-allocated spline path record, its current X and Y (see obj_poll_anim_buffer). */
extern struct SplinePath *gUnk_03000E18;
extern s32 gUnk_03000E1C;
extern s32 gUnk_03000E20;

/* State after obj_index_zero_action5_timer2: once the current animation has ended (pose flag 8) and
 * the timer runs out, plays action 6 and sound 0x11D and swoops at 3 px a frame toward the owner's
 * part's target, 16 pixels below the height saved in dh (dh then keeps the height it starts from).
 * Goes on to obj_index_zero_set_motion. */
void obj_timer_expired_set_motion(struct Actor *obj)
{
    s32 timer;
    s32 flags;

    if (obj->sprite->flags.byte & 8)
    {
        timer = obj->timer;
        timer--;
        obj->timer = timer;
        if ((s16)timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
            obj->targetX = (obj->owner)->part->targetX;
            obj->targetY = (obj->owner)->part->targetY;
            obj->targetZ = (obj->dh - 0x10) << 8;
            obj->dh = obj->posZ / 0x100;
            flags = obj->flags;
            flags |= 0x20;
            obj->flags = flags;
            obj->motionSpeed = 0x300;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
            obj->state = (void (*)(struct Actor *))obj_index_zero_set_motion;
            set_slot_value(0x11D, -1); /* plays sound 0x11D */
        }
    }
}

/* For the first object in its chain (index 0): plays action 7, moves the target to the owner's part
   target (height from dh), sets flag 0x20, starts a motion at speed 0x100, and hands over to
   obj_index_zero_set_motion_b. */
void obj_index_zero_set_motion(struct Actor *obj)
{
    s32 index = obj->motionLeft;
    s32 flags;

    if (index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->targetX = (obj->owner)->part->targetX;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->dh << 8;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionSpeed = 0x100;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_zero_set_motion_b;
    }
}

/* Moves the object one frame along its spline path (the anim record in gUnk_03000E18, see poll_spline_path) and
 * copies the path's current position (gUnk_03000E1C / gUnk_03000E20) to the object. When the path has ended, the
 * record is freed and the object switches to obj_index_zero_action5_timer2. */
void obj_poll_anim_buffer(struct Actor *obj)
{
    u8 running = poll_spline_path(gUnk_03000E18, &gUnk_03000E1C, &gUnk_03000E20);

    if (running == 1)
    {
        obj->posX = gUnk_03000E1C;
        obj->posY = gUnk_03000E20;
    }
    else
    {
        obj->posX = gUnk_03000E1C;
        obj->posY = gUnk_03000E20;
        heap_free_b(gUnk_03000E18);
        obj->state = (void (*)(struct Actor *))obj_index_zero_action5_timer2;
    }
}

/* Counts obj->timer down one frame. When it runs out, obj plays action 7 and goes back to wait_for_index. */
void obj_timer_down_action7_then_idle(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((s16)timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Picks offset row 2 for the object (paramA8, an index into the offset tables) and moves on to
 * obj_wait_ready_setup_offsets. Returns 1 (done). Its sibling sub_08061438 picks row 1. */
s32 unknown_code_08061424(struct Actor *obj)
{
    obj->paramA8 = 2;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_setup_offsets;
    return 1;
}

/* Sets the object's offset row to 1 (paramA8, an index into the offset tables) and moves on to
 * obj_wait_ready_setup_offsets. Returns 1 (done). */
s32 sub_08061438(struct Actor *obj)
{
    obj->paramA8 = 1;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_setup_offsets;
    return 1;
}

/* Picks a random offset row for the object (paramA8, 0-2, as an index into the offset tables) and
 * moves on to obj_wait_ready_setup_offsets. Returns 1 (done). */
s32 obj_choose_random_param_a8(struct Actor *obj)
{
    obj->paramA8 = rand_below(3, mt19937_next());
    obj->state = (void (*)(struct Actor *))obj_wait_ready_setup_offsets;
    return 1;
}

/* Part step: hands the object to obj_wait_ready_setup_motion and reports the step done (1). */
s32 unknown_part_steps_08061474(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_ready_setup_motion;
    return 1;
}

/* For the object with index 0: play action 8, set its target from dx/dy/dh (8.8 fixed point), set
 * flags bit 0x20, start a motion at speed 0x200 and move on to obj_index_zero_action9_then_idle. */
void obj_index_zero_set_motion_b(struct Actor *obj)
{
    s32 index = obj->motionLeft;
    s32 flags;

    if (index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->targetX = obj->dx << 8;
        obj->targetY = obj->dy << 8;
        obj->targetZ = obj->dh << 8;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionSpeed = 0x200;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_zero_action9_then_idle;
    }
}

/* For the object with index 0 only: starts action 5, sets a 2-frame timer and moves on to
   obj_timer_expired_set_motion. */
void obj_index_zero_action5_timer2(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->timer = 2;
        obj->state = (void (*)(struct Actor *))obj_timer_expired_set_motion;
    }
}

/* Once the world is free (is_state_busy() is 0), puts the actor on the default list, makes the
   slot lookup its handler, converts its 8.8 position to whole pixels (dh/dx/dy), starts sprite
   action 2 and waits in the pose-placement state. */
void obj_wait_ready_setup_offsets(struct Actor *obj)
{
    if (!is_state_busy())
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler60 = (void (*))obj_lookup_slot_free_heap_then_wait;
        obj->dh = obj->posZ / 0x100;
        obj->dx = obj->posX / 0x100;
        obj->dy = obj->posY / 0x100;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_action3_place;
    }
}

/* Looks up the object's slot. If it has one, returns it. Otherwise frees the anim record
   (gUnk_03000E18), resolves the contact with the owner, and starts the timer that waits for the next try. */
s32 obj_lookup_slot_free_heap_then_wait(struct Actor *obj, struct Actor *partner)
{
    u32 found;
    struct Actor *owner;

    found = lookup_slot(obj, partner);
    if (found != 0)
    {
        return found;
    }
    heap_free_b(gUnk_03000E18);
    owner = obj->owner;
    resolve_contact_action((struct PartnerObj *)owner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posZ / 0x100,
                           (owner->part->slot != -1) ? 0x13 : 0x12);
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->timer = 0x20;
    obj->state = (void (*)(struct Actor *))obj_timer_down_action4_then_idle;
    return 0;
}

/* Pose-steps state: for the object with index 0, plays sprite action 9 and goes back to wait_for_index
 * (idle until the index reaches zero). Other indices do nothing. */
void obj_index_zero_action9_then_idle(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* When the actor's pose has flag 8 set, plays action 3, spawns effect 0x124C at the actor's
   position, sets its target height to its base height and hands over to actor_pose_steps. */
void obj_pose_active_action3_place(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        effect_spawn_at(0x124C, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->targetZ = obj->baseZ;
        obj->state = (void (*)(struct Actor *))actor_pose_steps;
    }
}

/* Counts the object's timer down one frame. When it runs out, plays action 4 and waits for its index. */
void obj_timer_down_action4_then_idle(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((s16)timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Clears the actor's timer and hands it on to obj_timer_end_build_anim_record. obj_pose_active_action3_place
 * sets this state once the placement effect is spawned. */
void actor_pose_steps(struct Actor *obj)
{
    obj->timer = 0;
    obj->state = (void (*)(struct Actor *))obj_timer_end_build_anim_record;
}
