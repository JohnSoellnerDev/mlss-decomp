#include "global.h"

struct ActorPose
{
    u8 filler0[0x0C];
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags;
};

/* ActorPose.flags: the current animation has finished */
#define POSE_FLAG_ANIM_DONE 0x08

struct Flags77Bits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 high : 1;
};

struct Flags79Bits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 high : 2;
};

struct PoseBits
{
    u8 low : 1;
    u8 mode : 2;
    u8 high : 5;
};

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
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 counter;
    u8 filler76[0x77 - 0x76];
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
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 paramA8;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 id, s32 value);
void obj_release(struct ActorObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
u32 effect_from_table_obj(struct ActorObj *obj, u32 id);
u32 is_state_busy(struct ActorObj *obj);
u32 lookup_slot(struct ActorObj *obj);
u32 lookup_part(struct ActorObj *obj);
void start_motion(struct ActorObj *obj);
void sound_stop_song(u32 song);
void wait_for_index(struct ActorObj *obj);
void obj_query_part_action3(struct ActorObj *obj);
void obj_pose_active_effect_c(struct ActorObj *obj);
extern u32 gUnk_03000E3C;
u32 query_contact(struct ActorObj *obj);

void obj_timer_effect_b(struct ActorObj *obj);
void obj_action7_wait(struct ActorObj *obj);
void obj_wait_ready_action3(struct ActorObj *obj);
void obj_effect_action_c(struct ActorObj *obj);
void obj_countdown_then_action1(struct ActorObj *obj);
void obj_pose_active_action0_ext(struct ActorObj *obj);
void parts_obj_pose_active_timer_action_d(struct ActorObj *obj);
void obj_spawn_part_sprite(struct ActorObj *obj);
void obj_slide_step_then_cull(struct ActorObj *obj);
void parts_obj_spawn_child_launch(struct ActorObj *obj);
void obj_update_position_timer(struct ActorObj *obj);
u32 obj_slot_check_action1(struct ActorObj *obj);
void obj_pose_active_stop(struct ActorObj *obj);
u32 obj_query_part_then_state(struct ActorObj *obj);
u32 obj_lookup_slot_then_state(struct ActorObj *obj);
void obj_pose_active_action0_next(struct ActorObj *obj);
u32 parts_obj_start_wait_place_sprite(struct ActorObj *obj);
u32 obj_start_choose_zero(struct ActorObj *obj);
u32 obj_start_restart_action6(struct ActorObj *obj);
u32 obj_start_choose_one(struct ActorObj *obj);
u32 obj_start_action3_zero(struct ActorObj *obj);
void obj_move_xh_then_cull(struct ActorObj *obj);
void obj_restart_action6(struct ActorObj *obj);
void parts_obj_wait_ready_place_sprite(struct ActorObj *obj);
void parts_obj_fall_step(struct ActorObj *obj);
void obj_place_sprite_and_finish(struct ActorObj *obj);
void actor_parts_steps(struct ActorObj *obj);
void obj_action3_restart_spawn(struct ActorObj *obj);
void obj_wait_ready_choose_state(struct ActorObj *obj);
void obj_timer_up_then_idle(struct ActorObj *obj);
void obj_pose_active_action3(struct ActorObj *obj);
void parts_obj_pose_active_clear_state(struct ActorObj *obj);
void obj_active_place_then_wait(struct ActorObj *obj);
void parts_obj_spawn_child_b(struct ActorObj *obj);
void unknown_code_08065044(struct ActorObj *obj);
void obj_poll_buffer_or_free(struct ActorObj *obj);
void obj_timer_start_motion(struct ActorObj *obj);
void obj_wait_then_slide_and_finish(struct ActorObj *obj);
void obj_move_step_c(struct ActorObj *obj);
void obj_move_step_d(struct ActorObj *obj);
void obj_glide_step_finish(struct ActorObj *obj);
void obj_wait_flag_then_cull(struct ActorObj *obj);
void obj_wait_then_state_5619(struct ActorObj *obj);
void obj_pose_active_action5_or_9(struct ActorObj *obj);
u32 obj_check_flag_a0_zero(struct ActorObj *obj);
u32 obj_check_flag_a0_one(struct ActorObj *obj);
void parts_obj_pose_active_idle(struct ActorObj *obj);
void parts_obj_wait_ready_action2(struct ActorObj *obj);
void obj_pose_active_place_sprite_a(struct ActorObj *obj);
void obj_timer_spawn_child_a(struct ActorObj *obj);
void obj_timer_spawn_child_b(struct ActorObj *obj);
void obj_timer_spawn_effect_place(struct ActorObj *obj);
u32 obj_lookup_place_cull(struct ActorObj *obj);
void obj_pose_active_finish(struct ActorObj *obj);
void obj_pose_active_effect_b(struct ActorObj *obj);
u32 obj_lookup_slot_then_state_bc0(struct ActorObj *obj);
void obj_move_place_cull(struct ActorObj *obj);
void obj_no_sprite_idle(struct ActorObj *obj);

/* State of the shot thrown at the owner's part (set up in code_08064310.c): spins its sprite (pose
 * unkC += 0x400) and flies along an arc, timer frames in. X and Y go linearly from the start
 * (dx, dy) by the span paramA4/paramA8 over paramA0 frames; the height is the parabola
 * param9C * (timer - paramA0 / 2)^2 on top of the start height plus 0x40 pixels. Released once the
 * height reaches 0. */
void obj_update_position_timer(struct ActorObj *shot)
{
    s32 fromMiddle;
    s32 arc;
    s32 base;

    shot->pose->unkC += 0x400;
    shot->posX = (shot->paramA4 * *(s16 *)&shot->timer) / shot->paramA0 + (shot->dx << 8);
    shot->posY = (shot->paramA8 * *(s16 *)&shot->timer) / shot->paramA0 + (shot->dy << 8);
    fromMiddle = *(s16 *)&shot->timer - shot->paramA0 / 2;
    arc = fromMiddle * fromMiddle;
    arc = shot->param9C * arc;
    base = shot->dh << 8;
    base += 0x4000;
    shot->posH = arc + base;
    shot->timer++;
    if (shot->posH <= 0)
    {
        obj_release(shot);
    }
}

/* Looks up the object's slot. While the slot is found (nonzero), returns it. Otherwise plays action 1
 * on the object, moves on to obj_move_xh_then_cull and returns 0. */
u32 obj_slot_check_action1(struct ActorObj *obj)
{
    u32 result = lookup_slot(obj);

    if (result != 0)
    {
        return result;
    }
    sprite_set_action(obj, 1, 0, 0);
    obj->state = obj_move_xh_then_cull;
    return 0;
}

/* When the pose's flags have 0x08 set, puts the sprite into action 0 and clears the object's state. */
void obj_pose_active_stop(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Checks the object for contact (query_contact). If something is found, returns it. Otherwise the
 * object starts falling (parts_obj_fall_step) and returns 0. */
u32 obj_query_part_then_state(struct ActorObj *obj)
{
    u32 result = query_contact(obj);

    if (result != 0)
    {
        return result;
    }
    obj->state = parts_obj_fall_step;
    return 0;
}

/* Looks the object up in its slot. If the slot is found, returns the result. If not, the object
   is put in the place-sprite state and finishes with 0. */
u32 obj_lookup_slot_then_state(struct ActorObj *obj)
{
    u32 result = lookup_slot(obj);

    if (result != 0)
    {
        return result;
    }
    obj->state = obj_place_sprite_and_finish;
    return 0;
}

/* Once the pose's animation has played out (pose flag 8), plays action 0 and hands the object
 * over to actor_parts_steps. */
void obj_pose_active_action0_next(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = actor_parts_steps;
    }
}

/* Switches the part to its wait-until-ready state (parts_obj_wait_ready_place_sprite); returns 1. */
u32 parts_obj_start_wait_place_sprite(struct ActorObj *obj)
{
    obj->state = parts_obj_wait_ready_place_sprite;
    return 1;
}

/* Sets the choice (param9C) to 0 and hands the object to obj_wait_ready_choose_state, which then picks
 * the next action. The sibling obj_start_choose_one sets it to 1. */
u32 obj_start_choose_zero(struct ActorObj *obj)
{
    obj->param9C = 0;
    obj->state = obj_wait_ready_choose_state;
    return 1;
}

/* Switches the actor to the state that restarts its action 6 (obj_restart_action6) and returns 1 (done). */
u32 obj_start_restart_action6(struct ActorObj *obj)
{
    obj->state = obj_restart_action6;
    return 1;
}

/* Starts the choose-one wait: sets param9C to 1 and hands the object to obj_wait_ready_choose_state. Returns 1. */
u32 obj_start_choose_one(struct ActorObj *obj)
{
    obj->param9C = 1;
    obj->state = obj_wait_ready_choose_state;
    return 1;
}

/* Starts action 3 with wait mode 0 (param9C): sets param9C to 0 and hands the object to
 * obj_action3_restart_spawn. Returns 1. */
u32 obj_start_action3_zero(struct ActorObj *obj)
{
    obj->param9C = 0;
    obj->state = obj_action3_restart_spawn;
    return 1;
}

/* State of a falling object that drifts sideways: each frame it moves 0x200 along X and drops
 * 0x380 in height. Once its height reaches 0 or below, the object is released. */
void obj_move_xh_then_cull(struct ActorObj *obj)
{
    obj->posX += 0x200;
    obj->posH -= 0x380;
    if (obj->posH <= 0)
    {
        obj_release(obj);
    }
}

/* Starts sprite action 6 on the object and moves it to the parts_obj_spawn_child_launch state. */
void obj_restart_action6(struct ActorObj *obj)
{
    sprite_set_action(obj, 6, 0, 0);
    obj->state = parts_obj_spawn_child_launch;
}

/* Once the world is free (is_state_busy() is 0), puts the object's sprite in action 5, marks its pose
 * mode 1, spawns effect 0x1089 at its base position and hands over to obj_timer_up_then_idle. */
void parts_obj_wait_ready_place_sprite(struct ActorObj *obj)
{
    u32 busy = is_state_busy(obj);

    if (busy == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        ((struct PoseBits *)&obj->pose->flags)->mode = 1;
        effect_spawn_at(0x1089, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->timer = busy;
        obj->state = obj_timer_up_then_idle;
    }
}

/* One step of a falling part: moves it left and down (8.8 fixed point). It is released once it
   has landed (height at or below 0) or has left the screen on the left; the two checks use
   the position before the step where the new one is negative, to match the original's edge
   handling. */
void parts_obj_fall_step(struct ActorObj *obj)
{
    s32 prevX = obj->posX;
    s32 x = prevX - 0x219;
    s32 prevH;
    s32 h;
    s32 xCheck;
    s32 hCheck;

    obj->posX = x;
    prevH = obj->posH;
    h = prevH - 0x100;
    obj->posH = h;
    xCheck = x;
    if (xCheck < 0)
    {
        xCheck = prevX - 0x11A;
    }
    if ((xCheck >> 8) > -0x20)
    {
        hCheck = h;
        if (hCheck < 0)
        {
            hCheck = prevH - 1;
        }
        if ((hCheck >> 8) > 0)
        {
            return;
        }
    }
    obj_release(obj);
}

/* Last state of a placed sprite: spawns effect 0x1081 at its base point (the base is 8.8 fixed point, so
 * divided by 0x100 for pixels), then releases the object. */
void obj_place_sprite_and_finish(struct ActorObj *obj)
{
    effect_spawn_at(0x1081, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    obj_release(obj);
}

/* Final state of a parts object: clears its state so the object's update does nothing further. */
void actor_parts_steps(struct ActorObj *obj)
{
    obj->state = 0;
}

/* Switches the object to sprite action 3 and makes its next state obj_spawn_part_sprite. */
void obj_action3_restart_spawn(struct ActorObj *obj)
{
    sprite_set_action(obj, 3, 0, 0);
    obj->state = obj_spawn_part_sprite;
}

/* Waits until the world is free (is_state_busy(obj) is 0), then starts the ready action (2) and sets the pose mode to 1.
 * It then goes to the clear-state handler when param9C is 0, or sets slot 0xAF to -1 and goes to action 3. */
void obj_wait_ready_choose_state(struct ActorObj *obj)
{
    if (is_state_busy(obj) == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        ((struct PoseBits *)&obj->pose->flags)->mode = 1;
        if (obj->param9C == 0)
        {
            obj->state = parts_obj_pose_active_clear_state;
        }
        else
        {
            set_slot_value(0xAF, -1);
            obj->state = obj_pose_active_action3;
        }
    }
}

/* Counts the object's timer up one frame. On the 15th frame it plays sound 0xB5 (set_slot_value with
 * -1 queues the sound), and once the pose's flag 8 is set it clears the state, so the object idles. */
void obj_timer_up_then_idle(struct ActorObj *obj)
{
    s32 timer = obj->timer;

    timer++;
    obj->timer = timer;
    if (((timer << 16) >> 16) == 0xF)
    {
        set_slot_value(0xB5, -1);
    }
    if (obj->pose->flags & 8)
    {
        obj->state = 0;
    }
}

/* When the pose's flag bit 3 is set, switches the sprite to action 3 and starts obj_spawn_part_sprite. */
void obj_pose_active_action3(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->state = obj_spawn_part_sprite;
    }
}

/* Once the pose's animation has finished, clears the object's state (state 0). */
void parts_obj_pose_active_clear_state(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        obj->state = 0;
    }
}

/* Actor state: once the current animation has ended (pose flag 8) it plays action 3 with effect
   0x1284 at its base position (param9C == 0) or action 4 with effect 0x128D (param9C != 0),
   plays sound 0x28 (set_slot_value queues the song, -1 keeps the volume) and goes on with
   obj_pose_active_action5_or_9. */
void obj_active_place_then_wait(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action(obj, 3, 0, 0);
            effect_spawn_at(0x1284, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        }
        else
        {
            sprite_set_action(obj, 4, 0, 0);
            effect_spawn_at(0x128D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        }
        // both variants play the same sound
        if (obj->paramA0 == 0)
        {
            set_slot_value(0x28, -1);
        }
        else
        {
            set_slot_value(0x28, -1);
        }
        obj->state = obj_pose_active_action5_or_9;
    }
}
