#include "global.h"

#define POSE_FLAG_ANIM_DONE 0x08 // ActorPose.flags: the current animation has finished

struct ActorPose
{
    u8 filler0[0x11];
    u8 byte11;
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 busy;
};

struct ActorPoseFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 high : 5;
};

struct ActorFlagBits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 high : 2;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 fillerE4[0xEC - 0xE4];
    s16 targetIndex;
    u8 fillerEE[0xF6 - 0xEE];
    s16 unkF6;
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
    struct ActorPart *data;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActorObj *);
    void (*handler50)(struct ActorObj *);
    s32 savedState;
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    void (*handler64)(struct ActorObj *);
    void (*handler68)(struct ActorObj *);
    s32 childValue;
    u8 filler70[0x74 - 0x70];
    u8 byte74;
    u8 filler75[0x77 - 0x75];
    u8 mode;
    u8 dir;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    u16 progress;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 dhStep;
    s32 ground;
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 unkA8;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

u32 is_state_busy(void);
void on_arrive(struct ActorObj *obj);
void motion_timed(struct ActorObj *obj, u32 type, u32 value);
u32 lookup_part(struct ActorObj *obj, u32 a, u32 b);
u32 lookup_link_slot(struct ActorObj *obj, u32 slot);
void set_slot_value(u32 id, s32 value);
u32 effect_from_table_obj(struct ActorObj *obj, u32 id);
void obj_release(struct ActorObj *obj);
void sound_stop_song(u32 song);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct ActorObj *owner);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void start_motion(struct ActorObj *obj);
void obj_detach_active(struct ActorPose *pose);
void obj_move_clamp_b(struct ActorObj *obj);
void obj_link_partner_span_start(struct ActorObj *obj);
void obj_anim3_timer24_then_next(struct ActorObj *obj);
u32 jump_velocity(s16 *dx, s16 *dy, s16 *dh, s32 dX, s32 dY, s32 dH, s32 a, s32 b, s32 c, s32 d);
u32 lookup_slot(struct ActorObj *obj, u32 slot);
void obj_spawn_child_a(struct ActorObj *obj);
void owner_moves_obj_spawn_child_b(struct ActorObj *obj);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void obj_list_push_default(struct ActorObj *obj);
void obj_list_remove(struct ActorObj *obj);
s32 find_slot_by_kind(u32 kind);
u32 mt19937_next(void);
u32 rand_below(u32 n, u32 r);
void obj_retarget_c(struct ActorObj *obj);
void obj_place_finish(struct ActorObj *obj);
void obj_pose_update_b(struct ActorObj *obj);
void owner_moves_obj_prepare_b(struct ActorObj *obj);
void obj_pose_update_if_active(struct ActorObj *obj);
u32 obj_start_move_if_zero(struct ActorObj *obj, u32 slot);
u32 obj_choose_state_by_query(struct ActorObj *obj);
void obj_wait_ready_then_anim(struct ActorObj *obj);
void obj_create_part_then_action3(struct ActorObj *obj);
void obj_wait_ready_then_anim_b(struct ActorObj *obj);
void anim_steps_obj_move_step(struct ActorObj *obj);
void obj_anim_2_6_step_a(struct ActorObj *obj);
void obj_anim_2_6_step_b(struct ActorObj *obj);
void obj_anim_3_7_wait_a(struct ActorObj *obj);
void obj_anim_3_7_wait_b(struct ActorObj *obj);
void obj_anim_4_8_wait_a(struct ActorObj *obj);
void obj_anim_4_8_wait_b(struct ActorObj *obj);
void obj_load_target_motion(struct ActorObj *obj);
void obj_wait_then_effect(struct ActorObj *obj);
u32 obj_lookup_part_then_check(struct ActorObj *obj, u32 a, u32 b);
void obj_wait_then_state_78c(struct ActorObj *obj);
void obj_action2_notify_then_state(struct ActorObj *obj);
void obj_clear_timer_action2_notify(struct ActorObj *obj);
void obj_state_if_part_active(struct ActorObj *obj);
void obj_action_a_or_b_then_state(struct ActorObj *obj);
void obj_pose_reset_target_motion(struct ActorObj *obj);
void obj_pose_reset_target_motion_b(struct ActorObj *obj);
void obj_wait_then_notify_action2(struct ActorObj *obj);
void obj_state_when_pose_byte_zero(struct ActorObj *obj);
void obj_wait_index_then_anim3(struct ActorObj *obj);
void obj_wait_index_then_anim3_b(struct ActorObj *obj);
void obj_pose_reset_part_motion(struct ActorObj *obj);
void obj_to_load_target_if_active(struct ActorObj *obj);
void obj_to_state_aaa0_if_active(struct ActorObj *obj);
void obj_wait_index_notify_anim3(struct ActorObj *obj);
void obj_wait_prepare_action5_then_state(struct ActorObj *obj);
void obj_anim5_if_active_then_state(struct ActorObj *obj);
u32 obj_lookup_part_b(struct ActorObj *obj, u32 slot);
void obj_to_state_aba4_if_active(struct ActorObj *obj);
void obj_anim6_pose_update_if_active(struct ActorObj *obj);
void obj_wait_action6_then_state(struct ActorObj *obj);
void obj_wait_action7_then_state(struct ActorObj *obj);
void obj_to_state_ac38_if_active(struct ActorObj *obj);
void obj_wait_action8_notify_effect(struct ActorObj *obj);
void obj_clear_timer_to_acbc_if_active(struct ActorObj *obj);
void obj_wait_prep_a_action6_then_state(struct ActorObj *obj);
void obj_spawn_child_part(struct ActorObj *obj);
void anim_steps_obj_fall_step(struct ActorObj *obj);
void obj_damp_and_spawn_child(struct ActorObj *obj);
void obj_damp_step_limit(struct ActorObj *obj);
void obj_fall_step_b(struct ActorObj *obj);
void obj_pose_update_if_active_b(struct ActorObj *obj);
void obj_pose_update_if_active_c(struct ActorObj *obj);
u32 obj_start_move_if_zero_b(struct ActorObj *obj, u32 slot);
void obj_start_timed_motion_4(struct ActorObj *obj);
void obj_start_timed_motion_2(struct ActorObj *obj);
void anim_steps_obj_move_step_b(struct ActorObj *obj);
void obj_create_part_notify_then_state(struct ActorObj *obj);
void obj_action2_pose2_then_spawn(struct ActorObj *obj);
void obj_wait_target_h800_motion(struct ActorObj *obj);
void obj_index_timer_motion_b(struct ActorObj *obj);
void obj_target_motion_action8_notify(struct ActorObj *obj);
void obj_index_timer_motion_c(struct ActorObj *obj);
void obj_index_prep_a_motion_part(struct ActorObj *obj);
void obj_index_prep_a_motion_part_b(struct ActorObj *obj);
void obj_pose_update_if_index_zero(struct ActorObj *obj);
void obj_wait_ready_notify_8d_then_state(struct ActorObj *obj);
void obj_pose_update_if_index_zero_b(struct ActorObj *obj);
void obj_wait_ready_notify_8d_then_state_b(struct ActorObj *obj);
void obj_target_part_motion_speed5(struct ActorObj *obj);
void obj_target_part_motion_speed2(struct ActorObj *obj);

static inline void pose_set_mode_2(struct ActorObj *obj)
{
    ((struct ActorPoseFlagBits *)&obj->pose->flags)->mode = 1;
}

/* Sets the object's action to 2 when its owner has no target (targetIndex -1), otherwise 6, sets
 * its pose to hold the last frame (mode 1) and moves on to obj_anim_3_7_wait_a. */
void obj_anim_2_6_step_a(struct ActorObj *obj)
{
    sprite_set_action(obj, obj->owner->data->targetIndex == -1 ? 2 : 6, 0, 0);
    pose_set_mode_2(obj);
    obj->state = obj_anim_3_7_wait_a;
}

/* Sets the object's action to 2 when its owner has no target, otherwise 6,
   switches its pose to mode 2, and moves on to obj_anim_3_7_wait_b. */
void obj_anim_2_6_step_b(struct ActorObj *obj)
{
    sprite_set_action(obj, obj->owner->data->targetIndex == -1 ? 2 : 6, 0, 0);
    pose_set_mode_2(obj);
    obj->state = obj_anim_3_7_wait_b;
}

/* Once the pose's flag 0x08 is set, plays animation 3 (no target) or 7 (targeted), sets a
   24-frame timer and moves on to obj_anim_4_8_wait_a. */
void obj_anim_3_7_wait_a(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        sprite_set_action(obj, obj->owner->data->targetIndex == -1 ? 3 : 7, 0, 0);
        obj->timer = 0x18;
        obj->state = obj_anim_4_8_wait_a;
    }
}

/* Once the pose's animation has reached its end (flags bit 3), plays action 3 while the owner has no
   target (targetIndex -1) or action 7 when it has one, then waits 0x18 steps in obj_anim_4_8_wait_b. */
void obj_anim_3_7_wait_b(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        sprite_set_action(obj, obj->owner->data->targetIndex == -1 ? 3 : 7, 0, 0);
        obj->timer = 0x18;
        obj->state = obj_anim_4_8_wait_b;
    }
}

/* Count the object's timer down. When it runs out, play action 4 if the owner has no target
   index (-1), else action 8, set pose mode 2 and move on to owner_moves_obj_spawn_child_b. */
void obj_anim_4_8_wait_a(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sprite_set_action(obj, obj->owner->data->targetIndex == -1 ? 4 : 8, 0, 0);
        pose_set_mode_2(obj);
        obj->state = owner_moves_obj_spawn_child_b;
    }
}

/* Counts the object's timer down. When it runs out, plays action 4 if the owner has no target index
   (-1), else action 8, sets pose mode 2 and moves on to obj_spawn_child_a. */
void obj_anim_4_8_wait_b(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sprite_set_action(obj, obj->owner->data->targetIndex == -1 ? 4 : 8, 0, 0);
        pose_set_mode_2(obj);
        obj->state = obj_spawn_child_a;
    }
}

/* Waits on the timer; when it runs out, takes the target point from the owner's part data,
   starts the motion (speed 0x100) and moves on to obj_wait_then_effect. */
void obj_load_target_motion(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj->targetX = obj->owner->data->targetX;
        obj->targetY = obj->owner->data->targetY;
        obj->targetH = obj->owner->data->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = obj_wait_then_effect;
    }
}

/* For the first object of its group (index 0): counts the wait timer down; when it runs out, clears
   unkA8, plays animation 9, spawns effect 0x138A, sets slot 0xAF to -1, makes obj_lookup_part_then_check
   the object's handler, clears the saved state and timer, and moves on to obj_wait_then_state_78c. */
void obj_wait_then_effect(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s16)timer < 0)
        {
            obj->unkA8 = index;
            sprite_set_action(obj, 9, 0, 0);
            effect_from_table_obj(obj, 0x138A);
            set_slot_value(0xAF, -1);
            obj->handler5C = (void (*)(struct ActorObj *))obj_lookup_part_then_check;
            obj->savedState = index;
            obj->timer = index;
            obj->state = obj_wait_then_state_78c;
        }
    }
}

/* Looks up a and b on the linked object (kept at data + 0x08); when the lookup finds nothing (0), it
 * runs obj_state_if_part_active on that link. Returns the lookup result. */
u32 obj_lookup_part_then_check(struct ActorObj *obj, u32 a, u32 b)
{
    struct ActorObj *link = (struct ActorObj *)((u8 *)obj->data + 0x08);
    u32 found = lookup_part(link, a, b);

    if (found == 0)
    {
        obj_state_if_part_active(link);
    }
    return found;
}

/* Entry step: moves the actor into obj_action2_notify_then_state, which plays action 2 and then hands over to the pose reset. */
u32 obj_to_action2_notify_then_state(struct ActorObj *obj)
{
    obj->state = obj_action2_notify_then_state;
    return 1;
}

/* Switches the object to obj_clear_timer_action2_notify, the state that clears its timer and sends the action 2 notice. */
u32 obj_to_clear_timer_action2_notify(struct ActorObj *obj)
{
    obj->state = obj_clear_timer_action2_notify;
    return 1;
}

/* Sets the next state to obj_clear_timer_action2_notify, or with a 50% chance to obj_action2_notify_then_state, and returns 1. */
u32 obj_random_action2_or_clear(struct ActorObj *obj)
{
    obj->state = obj_clear_timer_action2_notify;
    if (rand_below(2, mt19937_next()) != 0)
    {
        obj->state = obj_action2_notify_then_state;
    }
    return 1;
}

/* Counts the object's timer down one frame. When it runs out, moves on to obj_action_a_or_b_then_state. */
void obj_wait_then_state_78c(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj->state = obj_action_a_or_b_then_state;
    }
}

/* Plays action 2, sends slot value 0x38 (-1), sets the pose to hold its last frame (mode 1, see
 * pose_set_mode_2) and moves on to obj_pose_reset_target_motion. */
void obj_action2_notify_then_state(struct ActorObj *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    set_slot_value(0x38, -1);
    pose_set_mode_2(obj);
    obj->state = obj_pose_reset_target_motion;
}

/* Clears the object's timer, plays action 2, sets slot 0x38 to -1 (no owner), sets the pose to
   hold its last frame (mode 1), and moves on to obj_pose_reset_target_motion_b. */
void obj_clear_timer_action2_notify(struct ActorObj *obj)
{
    obj->timer = 0;
    sprite_set_action(obj, 2, 0, 0);
    set_slot_value(0x38, -1);
    pose_set_mode_2(obj);
    obj->state = obj_pose_reset_target_motion_b;
}

/* If obj's data has its unkF6 flag set (the part is active), moves obj on to obj_state_when_pose_byte_zero. */
void obj_state_if_part_active(struct ActorObj *obj)
{
    if (obj->data->unkF6 != 0)
    {
        obj->state = obj_state_when_pose_byte_zero;
    }
}

/* While the pose's flag bit 3 is set: play action 0xA if unkA8 is set, else action 0xB with effect 0x13CA and
 * the part-lookup handler. Then wait 0x18 frames and move on to obj_wait_then_notify_action2. */
void obj_action_a_or_b_then_state(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        s32 flag = obj->unkA8;

        if (flag != 0)
        {
            sprite_set_action(obj, 0xA, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xB, 0, 0);
            effect_from_table_obj(obj, 0x13CA);
            obj->handler5C = (void (*)(struct ActorObj *))obj_lookup_part_then_check;
            obj->savedState = flag;
        }
        obj->timer = 0x18;
        obj->state = obj_wait_then_notify_action2;
    }
}

/* When the pose has flag 0x08: detach it, aim the target at the owner's target (X offset by 0x2000), set the motion speed to 0x200, start the motion and wait for index 3. */
void obj_pose_reset_target_motion(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        obj_detach_active(obj->pose);
        obj->targetX = obj->owner->data->targetX + 0x2000;
        obj->targetY = obj->owner->data->targetY;
        obj->targetH = obj->owner->data->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = obj_wait_index_then_anim3;
    }
}

/* If the pose has flag 0x08 set, takes the pose off the active list and moves obj to its owner's
   target (32 px to the right: 0x2000 in 24.8 fixed point), then starts the motion at speed 0x200
   and hands over to obj_wait_index_then_anim3_b. */
void obj_pose_reset_target_motion_b(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        obj_detach_active(obj->pose);
        obj->targetX = obj->owner->data->targetX + 0x2000;
        obj->targetY = obj->owner->data->targetY;
        obj->targetH = obj->owner->data->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = obj_wait_index_then_anim3_b;
    }
}

/* Counts the object's timer down one frame at a time. When it runs out, plays sound 0x38, switches to sprite
   action 2, sets pose mode 2 and moves on to obj_pose_reset_part_motion. */
void obj_wait_then_notify_action2(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        set_slot_value(0x38, -1);
        sprite_set_action(obj, 2, 0, 0);
        pose_set_mode_2(obj);
        obj->state = obj_pose_reset_part_motion;
    }
}

/* When the pose's busy flag is clear, zeroes the object's timer and moves it to
   obj_wait_then_notify_action2. */
void obj_state_when_pose_byte_zero(struct ActorObj *obj)
{
    u8 busy = obj->pose->busy;

    if (busy == 0)
    {
        obj->timer = busy;
        obj->state = obj_wait_then_notify_action2;
    }
}

/* Once the move has arrived (index 0), starts action 3, puts the object in link mode 2 (pose_set_mode_2)
 * and waits 8 frames in obj_to_load_target_if_active. */
void obj_wait_index_then_anim3(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        pose_set_mode_2(obj);
        obj->timer = 8;
        obj->state = obj_to_load_target_if_active;
    }
}

/* Once the object's index is 0, plays action 3, sets pose mode 2, waits 0x20 frames, then moves
   to obj_to_state_aaa0_if_active. */
void obj_wait_index_then_anim3_b(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        pose_set_mode_2(obj);
        obj->timer = 0x20;
        obj->state = obj_to_state_aaa0_if_active;
    }
}

/* Once the pose's animation is done (flags bit 3), detaches the pose and starts a move of the actor
   to its part's target position at speed 0x400, flags bit 5 set, then waits for that move to finish
   (obj_wait_index_notify_anim3). */
void obj_pose_reset_part_motion(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        obj_detach_active(obj->pose);
        obj->targetX = obj->data->targetX;
        obj->targetY = obj->data->targetY;
        obj->targetH = obj->data->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = obj_wait_index_notify_anim3;
    }
}

/* Once obj's pose has finished its animation (pose flag 8), obj moves on to obj_load_target_motion. */
void obj_to_load_target_if_active(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        obj->state = obj_load_target_motion;
    }
}

/* Once the object's pose has finished its animation (pose flag 8), moves on to obj_wait_prepare_action5_then_state. */
void obj_to_state_aaa0_if_active(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        obj->state = obj_wait_prepare_action5_then_state;
    }
}

/* Once the object's index is 0, plays sound 0xAF, starts sprite action 3, sets its pose to mode 2 and moves
 * on to obj_anim5_if_active_then_state. */
void obj_wait_index_notify_anim3(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        set_slot_value(0xAF, -1);
        sprite_set_action(obj, 3, 0, 0);
        pose_set_mode_2(obj);
        obj->state = obj_anim5_if_active_then_state;
    }
}

/* Counts the wait timer down. When it runs out, the actor goes back on the default list, its handlers
 * are set to the part lookups, it plays action 5 in pose mode 2 and moves on to obj_to_state_aba4_if_active. */
void obj_wait_prepare_action5_then_state(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj_list_push_default(obj);
        obj->handler5C = (void (*)(struct ActorObj *))obj_lookup_part_then_check;
        obj->handler60 = (void (*)(struct ActorObj *))obj_lookup_part_b;
        obj->handler64 = (void (*)(struct ActorObj *))obj_lookup_part_b;
        sprite_set_action(obj, 5, 0, 0);
        set_slot_value(0x38, -1);
        pose_set_mode_2(obj);
        obj->state = obj_to_state_aba4_if_active;
    }
}

/* Once the object's pose is active (flags bit 3), plays action 5, sets the pose to mode 2 and moves on to obj_anim6_pose_update_if_active. */
void obj_anim5_if_active_then_state(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        sprite_set_action(obj, 5, 0, 0);
        pose_set_mode_2(obj);
        obj->state = obj_anim6_pose_update_if_active;
    }
}

/* Looks up `slot` in the linked part at data+0x08. When the lookup returns 0, the linked part's state
   is updated if it is active (obj_state_if_part_active). Returns the lookup's result. */
u32 obj_lookup_part_b(struct ActorObj *obj, u32 slot)
{
    struct ActorObj *link = (struct ActorObj *)((u8 *)obj->data + 0x08);
    u32 result = lookup_link_slot(link, slot);

    if (result == 0)
    {
        obj_state_if_part_active(link);
    }
    return result;
}

/* Once the object's pose is shown (flags bit 3), moves on to obj_wait_action6_then_state. */
void obj_to_state_aba4_if_active(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        obj->state = obj_wait_action6_then_state;
    }
}

/* Once the object's pose animation has finished, switches it to action 6 and runs on_arrive. */
void obj_anim6_pose_update_if_active(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        sprite_set_action(obj, 6, 0, 0);
        on_arrive(obj);
    }
}

/* Counts the wait timer down; when it runs out, plays sprite action 6 and moves
   on to obj_wait_action7_then_state. */
void obj_wait_action6_then_state(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->timer = 0;
        obj->state = obj_wait_action7_then_state;
    }
}

/* Counts the timer down; when it runs below zero, plays action 7, sets pose mode 2, clears the timer
 * and goes on to obj_to_state_ac38_if_active. */
void obj_wait_action7_then_state(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        pose_set_mode_2(obj);
        obj->timer = 0;
        obj->state = obj_to_state_ac38_if_active;
    }
}

/* Once the pose's animation has finished (POSE_FLAG_ANIM_DONE), moves the object on to
 * obj_wait_action8_notify_effect. Does nothing while the animation is still playing. */
void obj_to_state_ac38_if_active(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        obj->state = obj_wait_action8_notify_effect;
    }
}

/* Counts the object's timer down; when it runs out, plays action 8, clears slot 0x83, sets the
 * pose to mode 2, starts effect 0x1349, switches the handler to obj_lookup_part_b, clears
 * savedState and moves on to obj_clear_timer_to_acbc_if_active. */
void obj_wait_action8_notify_effect(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        set_slot_value(0x83, -1);
        pose_set_mode_2(obj);
        effect_from_table_obj(obj, 0x1349);
        obj->handler60 = (void (*)(struct ActorObj *))obj_lookup_part_b;
        obj->savedState = 0;
        obj->state = obj_clear_timer_to_acbc_if_active;
    }
}

/* While the pose's flag 8 is set, clears the object's timer and moves it to obj_wait_prep_a_action6_then_state. */
void obj_clear_timer_to_acbc_if_active(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        obj->timer = 0;
        obj->state = obj_wait_prep_a_action6_then_state;
    }
}

/* Counts down the object's wait timer. When it runs out, takes the object off the active list,
 * switches it to action 6 and hands it to obj_wait_then_notify_action2 with an 8-frame timer. */
void obj_wait_prep_a_action6_then_state(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj_list_remove(obj);
        sprite_set_action(obj, 6, 0, 0);
        obj->timer = 8;
        obj->state = obj_wait_then_notify_action2;
    }
}
