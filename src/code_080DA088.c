#include "global.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 busy;
};

/* ActorPose.flags: the current animation has ended */
#define POSE_FLAG_ANIM_END 8

struct ActorPoseFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 high : 5;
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
    s32 paramA8;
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

// One frame of a falling bounce: adds the vertical speed to dh and places the object at its base
// plus (dx, dy, dh). When it reaches the ground it lands there and jumps again (jump_velocity)
// toward its owner's part target, whose height becomes the new ground; obj_place_finish then
// lands it for good.
void obj_retarget_c(struct ActorObj *obj)
{
    struct ActorPart *target;
    s32 targetH;

    *(u16 *)&obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->posH <= obj->ground)
    {
        obj->posH = obj->ground;
        target = obj->owner->data;
        obj->ground = (targetH = target->targetH);
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, target->targetX - obj->baseX,
                                    target->targetY - obj->baseY, targetH - obj->baseH, 0x1400, 0x4CC, 0xFD, 0);
        obj->state = obj_place_finish;
    }
}

/* Last step of an object's placement: advances its fall offset, sets its position from the base
   position, and when it reaches the ground spawns the landing effect at its base spot, clears
   slot 0xAD and releases the object. */
void obj_place_finish(struct ActorObj *obj)
{
    s32 height;

    *(u16 *)&obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    height = obj->baseH + obj->dh;
    obj->posH = height;
    if (height <= obj->ground)
    {
        obj->posH = obj->ground;
        effect_spawn_at(0xC6E, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj->owner);
        set_slot_value(0xAD, -1);
        obj_release(obj);
    }
}

/* Once the current animation has ended, the object has arrived: calls on_arrive. */
void obj_pose_update_b(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_END)
    {
        on_arrive(obj);
    }
}

// Landing step of an owner-moved object: puts it on the default object list, plays action 6, sets
// pose link mode 2 and then waits for the spawn to finish in obj_create_part_then_action3.
void owner_moves_obj_prepare_b(struct ActorObj *obj)
{
    obj_list_push_default(obj);
    sprite_set_action(obj, 6, 0, 0);
    pose_set_mode_2(obj);
    obj->state = obj_create_part_then_action3;
}

/* Once the object's pose animation has finished (POSE_ANIM_DONE), runs the object's arrival handler. */
void obj_pose_update_if_active(struct ActorObj *obj)
{
            if (obj->pose->flags & POSE_FLAG_ANIM_END)
    {
        on_arrive(obj);
    }
}

/* Looks up the slot for obj (lookup_slot). When that returns 0, halves the object's x speed,
 * stops its y and height speed, starts the move steps (anim_steps_obj_move_step) and releases
 * the sprite action. Returns the lookup result. */
u32 obj_start_move_if_zero(struct ActorObj *obj, u32 slot)
{
    u32 result = lookup_slot(obj, slot);

    if (result == 0)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        obj->state = anim_steps_obj_move_step;
        sprite_set_action(obj, -1, 0, 0);
    }
    return result;
}

/* Step: switches the object to obj_wait_ready_then_anim, which waits until no state is busy
 * before it starts the animation. Returns 1. */
u32 obj_to_wait_ready_then_anim(struct ActorObj *obj)
{
    obj->state = obj_wait_ready_then_anim;
    return 1;
}

/* Step handler: switch the object to obj_wait_ready_then_anim_b, which waits
 * until it is ready and then plays animation B. Returns 1 so the step runs once. */
u32 obj_to_wait_ready_then_anim_b(struct ActorObj *obj)
{
    obj->state = obj_wait_ready_then_anim_b;
    return 1;
}

/* Looks for a visible slot of kind 0x16 and keeps its index in paramA4 (-1 if there is none). The
   object then waits for the slot's anim when one was found, and for the plain ready anim otherwise. */
u32 obj_choose_state_by_query(struct ActorObj *obj)
{
    s32 slot = find_slot_by_kind(0x16);

    obj->paramA4 = slot;
    if (slot >= 0)
    {
        obj->state = obj_wait_ready_then_anim_b;
    }
    else
    {
        obj->state = obj_wait_ready_then_anim;
    }
    return 1;
}

/* Once the object is no longer busy, moves it on to obj_anim_2_6_step_a. */
void obj_wait_ready_then_anim(struct ActorObj *obj)
{
    if (!is_state_busy())
    {
        obj->state = obj_anim_2_6_step_a;
    }
}

// Starts a jump toward the target height from the data table when the pose's flag bit 3 is set:
// the new ground becomes that height, jump_velocity computes the arc from the base height to it,
// and the object plays action 3 and moves by obj_move_clamp_b until it lands.
void obj_create_part_then_action3(struct ActorObj *obj)
{
    s32 targetH;

    if (obj->pose->flags & 8)
    {
        obj->ground = (targetH = obj->data->targetH);
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, targetH - obj->baseH, 0x1400, 0x4CC, 0x104, 0);
        sprite_set_action(obj, 3, 0, 0);
        obj->state = obj_move_clamp_b;
    }
}

/* Waits until no state is busy (is_state_busy), then moves the object on to obj_anim_2_6_step_b. */
void obj_wait_ready_then_anim_b(struct ActorObj *obj)
{
    if (!is_state_busy())
    {
        obj->state = obj_anim_2_6_step_b;
    }
}

/* One frame of an animated object's move: advances its position by its speed and gravity (dh -= 0x5E),
 * converts x, y and height to whole pixels (rounding negatives toward zero), applies the camera
 * offset and releases the object once it has gone past the left or bottom edge of the screen. */
void anim_steps_obj_move_step(struct ActorObj *obj)
{
    s32 screenPos[3];
    s32 coord;

    obj->posX = obj->baseX + obj->dx;
    obj->posH = obj->baseH + obj->dh;
    obj->dh -= 0x5E;
    coord = obj->posX;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    screenPos[0] = coord >> 8;
    coord = obj->posY;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    screenPos[1] = coord >> 8;
    coord = obj->posH;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    screenPos[2] = coord >> 8;
    offset_three_words_camera(&screenPos[0], &screenPos[1], &screenPos[2], 0);
    if (screenPos[0] < -16 || screenPos[1] > 272)
    {
        obj_release(obj);
    }
}
