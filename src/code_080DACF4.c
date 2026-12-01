#include "global.h"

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

struct ActorDirBits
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
    s16 dx; /* hop velocity: X and Y offsets, damped by 0xFD/0x100 per frame */
    s16 dy;
    s16 dh; /* hop velocity: height, gained by dhStep (gravity) each frame */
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
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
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

// The child takes over bits 5 and 6 of the parent's flag byte at +0x77.
static inline void copy_flags77_bits(struct ActorObj *obj, struct ActorObj *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
}

// Once the pose's animation has finished (flags bit 3), throws child object 0x4138 from
// the object's hand at its owner's target: the child gets a jump velocity aimed at that
// point (0x0A units in front, 4 below) and falls until it lands (anim_steps_obj_fall_step).
// The object plays action 3 and sound 0x117, then waits in obj_pose_update_if_active_c.
void obj_spawn_child_part(struct ActorObj *obj)
{
    s32 aimHOfs = 4;
    s32 aimXOfs = 0xA;
    struct ActorObj *child;
    struct ActorPart *target;

    if (obj->pose->flags & 0x08)
    {
        child = obj_spawn(obj->data, 0x4138, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 - 1,
                          obj->baseH / 0x100 + 0x14, ((u32)obj->pose->byte11 << 25) >> 31, 1);
        obj->child = child;
        ((struct ActorDirBits *)&child->dir)->kind = 1;
        copy_flags77_bits(obj, child);
        child->state = anim_steps_obj_fall_step;
        child->handler68 = on_arrive;
        child->childValue = obj->childValue;
        child->owner = obj->owner;
        obj_list_push_default(child);
        child->handler60 = (void (*)(struct ActorObj *))obj_start_move_if_zero_b;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->unkA8 = obj->unkA8;
        child->byte74 = 0xFF;
        sprite_set_action(child, 0, 0, 0);

        // The child lands at the height of the owner's target and flies there.
        child->ground = obj->owner->data->targetH;
        target = obj->owner->data;
        child->dhStep = jump_velocity(&child->dx, &child->dy, &child->dh,
                                      target->targetX - (child->baseX - aimXOfs),
                                      target->targetY - child->baseY,
                                      child->ground - (child->baseH - aimHOfs),
                                      0x5C00, 0x466, 0x100, 0);
        obj->childValue = 0;
        sprite_set_action(obj, 3, 0, 0);
        pose_set_mode_2(obj);
        set_slot_value(0x117, -1);
        obj->state = obj_pose_update_if_active_c;
    }
}

/* One frame of a falling hop (set up by jump_velocity): adds dhStep to the height velocity dh, places
   the object at its base point plus the hop offsets, and releases it once it is falling and at or
   below its ground height. */
void anim_steps_obj_fall_step(struct ActorObj *obj)
{
    s16 *dyPtr;
    s16 *dhPtr;
    u16 dxCopy = obj->dx;

    obj->dx = dxCopy;
    dyPtr = &obj->dy;
    dhPtr = &obj->dh;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + *dyPtr;
    obj->posH = obj->baseH + *dhPtr;
    if (obj->dh <= 0 && obj->posH <= obj->ground)
    {
        obj->posH = obj->ground;
        obj_release(obj);
    }
}

// Jump step that throws a child: the object moves by its offsets (dx, dy damped by 0xFD/0x100,
// dh pulled by dhStep each frame), and at the top of the jump (dh <= 0) it throws a child
// object 0x4138 at its owner's target. The child gets a jump velocity aimed at that point
// (0x0A units in front, 4 units below) and falls until it lands; the object plays action 5
// and keeps falling (obj_damp_step_limit).
void obj_damp_and_spawn_child(struct ActorObj *obj)
{
    struct ActorObj *child;
    struct ActorPart *part;
    s32 *ground;
    s32 aimHOfs = 4;
    s32 aimXOfs = 0xA;

    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->dh <= 0)
    {
        part = obj->data;
        child = obj_spawn(part, 0x4138, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 - 1,
                          obj->baseH / 0x100 + 0x14, ((u32)obj->pose->byte11 << 25) >> 31, 1);
        obj->child = child;
        ((struct ActorDirBits *)&child->dir)->kind = 1;
        copy_flags77_bits(obj, child);
        child->state = obj_fall_step_b;
        child->handler68 = on_arrive;
        child->childValue = obj->childValue;
        child->owner = obj->owner;
        obj_list_push_default(child);
        child->handler60 = (void (*)(struct ActorObj *))obj_start_move_if_zero_b;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->unkA8 = obj->unkA8;
        child->byte74 = 0xFF;
        sprite_set_action(child, 0, 0, 0);

        // The child lands at the height of the owner's target and flies there.
        ground = &child->ground;
        part = obj->owner->data;
        *ground = part->targetH;
        child->dhStep = jump_velocity(&child->dx, &child->dy, &child->dh,
                                      part->targetX - (child->baseX - aimXOfs),
                                      part->targetY - child->baseY,
                                      child->ground - (child->baseH - aimHOfs),
                                      0x5C00, 0x466, 0x100, 0);
        obj->childValue = 0;
        sprite_set_action(obj, 5, 0, 0);
        pose_set_mode_2(obj);
        set_slot_value(0x117, -1);
        obj->state = obj_damp_step_limit;
    }
}

/* One frame of a hop that has been launched and is coming down: damps the X/Y velocities,
 * applies gravity to the height and places the object. When it reaches the part's target
 * height it snaps there and hands over to obj_pose_update_if_active_b. */
void obj_damp_step_limit(struct ActorObj *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->dh <= 0 && obj->posH <= obj->data->targetH)
    {
        obj->posH = obj->data->targetH;
        obj->state = obj_pose_update_if_active_b;
    }
}

/* One frame of a falling child (launched by the parent's hop, see obj_damp_step_limit for the hop itself):
 * applies gravity (dhStep) to the height offset dh, places the object at base + offset, and once dh has come
 * back to zero and the object is at or below its ground height, it snaps to the ground and is released. */
void obj_fall_step_b(struct ActorObj *obj)
{
    s16 *dyField;
    s16 *dhField;
    u16 dxValue = obj->dx;

    obj->dx = dxValue;
    dyField = &obj->dy;
    dhField = &obj->dh;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + *dyField;
    obj->posH = obj->baseH + *dhField;
    if (obj->dh <= 0 && obj->posH <= obj->ground)
    {
        obj->posH = obj->ground;
        obj_release(obj);
    }
}

/* Once the object's pose has its done bit (0x08) set, runs on_arrive for the object. */
void obj_pose_update_if_active_b(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        on_arrive(obj);
    }
}

/* Calls on_arrive for the object when its pose's animation has ended (pose flags bit 3). */
void obj_pose_update_if_active_c(struct ActorObj *obj)
{
    if (obj->pose->flags & 0x08)
    {
        on_arrive(obj);
    }
}

/* Looks up slot's result for obj. When it is 0, the hop stops: dx reverses and halves (a bounce), dy and
 * dh are cleared, obj moves on to anim_steps_obj_move_step_b and its sprite action is cancelled (-1).
 * Returns the lookup result. */
u32 obj_start_move_if_zero_b(struct ActorObj *obj, u32 slot)
{
    u32 result = lookup_slot(obj, slot);

    if (result == 0)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = result;
        obj->dh = result;
        obj->state = anim_steps_obj_move_step_b;
        sprite_set_action(obj, -1, 0, 0);
    }
    return result;
}

/* Step: switches the object to obj_start_timed_motion_4, which runs timed motion 4; returns 1 (step done). */
u32 obj_to_start_timed_motion_4(struct ActorObj *obj)
{
    obj->state = obj_start_timed_motion_4;
    return 1;
}

/* Step: switches the object to obj_start_timed_motion_2, which runs timed motion 2; returns 1 (step done). */
u32 obj_to_start_timed_motion_2(struct ActorObj *obj)
{
    obj->state = obj_start_timed_motion_2;
    return 1;
}

/* Random choice of the object's next timed motion: sets the state to obj_start_timed_motion_2 or
 * obj_start_timed_motion_4, from one mt19937 roll. Returns 1. */
u32 obj_random_timed_motion_pick(struct ActorObj *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
    {
        obj->state = obj_start_timed_motion_2;
    }
    else
    {
        obj->state = obj_start_timed_motion_4;
    }
    return 1;
}

/* Starts motion 4 (table 0x1B) with a 0x30-frame timer, and sets handler50 to obj_create_part_notify_then_state,
   the step that launches the object. */
void obj_start_timed_motion_4(struct ActorObj *obj)
{
    obj->timer = 0x30;
    motion_timed(obj, 4, 0x1B);
    obj->handler50 = obj_create_part_notify_then_state;
}

/* Starts motion 2 (table 0x1B) with a 0x30-frame timer; when the timer runs out, the object moves to
 * obj_action2_pose2_then_spawn. */
void obj_start_timed_motion_2(struct ActorObj *obj)
{
    obj->timer = 0x30;
    motion_timed(obj, 2, 0x1B);
    obj->handler50 = obj_action2_pose2_then_spawn;
}

/* One frame of a falling object: moves X and height by their speeds (height speed drops by 0x5E
   each frame), converts the 1/256-pixel position to screen pixels, and releases the object once it
   has left the left edge (x < -16) or the bottom (y > 272). */
void anim_steps_obj_move_step_b(struct ActorObj *obj)
{
    s32 pos[3];
    s32 coord;

    obj->posX = obj->baseX + obj->dx;
    obj->posH = obj->baseH + obj->dh;
    obj->dh -= 0x5E;
    coord = obj->posX;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    pos[0] = coord >> 8;
    coord = obj->posY;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    pos[1] = coord >> 8;
    coord = obj->posH;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    pos[2] = coord >> 8;
    offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
    if (pos[0] < -16 || pos[1] > 272)
    {
        obj_release(obj);
    }
}

/* Launches the object: jump_velocity sets its dh step from the dx/dy/dh velocity, sound 0x69 plays,
 * the sprite switches to action 4 and mode 2, then obj_damp_and_spawn_child takes over. */
void obj_create_part_notify_then_state(struct ActorObj *obj)
{
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, 0x1400, 0x499, 0xFD, 0);
    set_slot_value(0x69, -1);
    sprite_set_action(obj, 4, 0, 0);
    pose_set_mode_2(obj);
    obj->state = obj_damp_and_spawn_child;
}

/* Starts action 2 with the pose in mode 2, then waits in obj_spawn_child_part until the pose's
 * animation is done and the child can be thrown. */
void obj_action2_pose2_then_spawn(struct ActorObj *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    pose_set_mode_2(obj);
    obj->state = obj_spawn_child_part;
}

/* Counts the timer down while the actor waits. When it runs out, the actor joins the default list and
 * moves to its owner's target, 0x800 above it, then waits 8 frames before the next motion step. */
void obj_wait_target_h800_motion(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj_list_push_default(obj);
        obj->targetX = obj->owner->data->targetX;
        obj->targetY = obj->owner->data->targetY;
        obj->targetH = obj->owner->data->targetH + 0x800;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = obj_index_timer_motion_b;
    }
}

// Only the object with index 0 runs this: counts its timer down; when it goes negative the object
// takes a target 0x2800 to the right of its owner's data, starts a motion at speed 0x400 with action 2,
// and moves to obj_index_prep_a_motion_part_b.
void obj_index_timer_motion_b(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s16)timer < 0)
        {
            obj->targetX = obj->owner->data->targetX + 0x2800;
            obj->targetY = obj->owner->data->targetY;
            obj->targetH = obj->data->targetH;
            ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion(obj);
            sprite_set_action(obj, 2, 0, 0);
            obj->state = obj_index_prep_a_motion_part_b;
        }
    }
}

// Counts the timer down; when it goes negative the object takes its target from its owner's
// data, starts a motion at speed 0x200 with action 8, turns the slot value off, sets the
// timer to 0x18 and moves to obj_index_timer_motion_c.
void obj_target_motion_action8_notify(struct ActorObj *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj->targetX = obj->owner->data->targetX;
        obj->targetY = obj->owner->data->targetY;
        obj->targetH = obj->owner->data->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 8, 0, 0);
        set_slot_value(0x81, -1);
        obj->timer = 0x18;
        obj->state = obj_index_timer_motion_c;
    }
}

/* For the lead part (index 0): counts down obj->timer, and when it runs out stops the song and sends
 * the object toward its owner's target, 40 px to the side (0x2800 in 1/256 px), then waits for the
 * prep state to finish. */
void obj_index_timer_motion_c(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s16)timer < 0)
        {
            sound_stop_song(0x81);
            obj->targetX = obj->owner->data->targetX + 0x2800;
            obj->targetY = obj->owner->data->targetY;
            obj->targetH = obj->owner->data->targetH;
            ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion(obj);
            sprite_set_action(obj, 2, 0, 0);
            obj->state = obj_index_prep_a_motion_part;
        }
    }
}

/* Once obj's index is 0: takes obj off the object list, moves it to its data's target at speed 0x600
 * (flags bit 5 set), starts action 2 and goes on to obj_pose_update_if_index_zero. */
void obj_index_prep_a_motion_part(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        obj_list_remove(obj);
        obj->targetX = obj->data->targetX;
        obj->targetY = obj->data->targetY;
        obj->targetH = obj->data->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x600;
        obj->motionStart = index;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_pose_update_if_index_zero;
    }
}

// For the first part (index 0): takes the object off the list, copies the part's target position,
// marks it active (flag bit 5), starts a motion at speed 0x600 and plays action 2. Then it waits
// in obj_pose_update_if_index_zero_b.
void obj_index_prep_a_motion_part_b(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        obj_list_remove(obj);
        obj->targetX = obj->data->targetX;
        obj->targetY = obj->data->targetY;
        obj->targetH = obj->data->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x600;
        obj->motionStart = index;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_pose_update_if_index_zero_b;
    }
}

/* Step: switches the object to obj_wait_ready_notify_8d_then_state, which waits until no state is
 * busy, then sends slot 0x8D its notice. Returns 1. */
u32 obj_to_wait_ready_notify_8d(struct ActorObj *obj)
{
    obj->state = obj_wait_ready_notify_8d_then_state;
    return 1;
}

/* Step handler: switch the object to obj_wait_ready_notify_8d_then_state_b,
 * which waits until ready, sends notify 0x8d, then moves to state B.
 * Returns 1 so the step runs once. */
u32 obj_to_wait_ready_notify_8d_b(struct ActorObj *obj)
{
    obj->state = obj_wait_ready_notify_8d_then_state_b;
    return 1;
}

/* Picks at random which of the two notify-then-wait states the object enters next; always returns 1. */
u32 obj_random_notify_pick(struct ActorObj *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
    {
        obj->state = obj_wait_ready_notify_8d_then_state_b;
    }
    else
    {
        obj->state = obj_wait_ready_notify_8d_then_state;
    }
    return 1;
}

/* Once the object's index is 0, runs its arrival handler (on_arrive); otherwise does nothing. */
void obj_pose_update_if_index_zero(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        on_arrive(obj);
    }
}

/* Waits while the world is busy (is_state_busy). Once it is free, sends slot 0x8D its -1 value
 * (set_slot_value) and moves the object on to obj_target_part_motion_speed5. */
void obj_wait_ready_notify_8d_then_state(struct ActorObj *obj)
{
    if (!is_state_busy())
    {
        set_slot_value(0x8D, -1);
        obj->state = obj_target_part_motion_speed5;
    }
}

/* State: once the actor's index reaches 0 (it has arrived), finishes it through on_arrive.
 * Otherwise does nothing and waits. */
void obj_pose_update_if_index_zero_b(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        on_arrive(obj);
    }
}

/* Waits until no state is busy. Then sets slot 0x8D to -1 and moves on to obj_target_part_motion_speed2. */
void obj_wait_ready_notify_8d_then_state_b(struct ActorObj *obj)
{
    if (!is_state_busy())
    {
        set_slot_value(0x8D, -1);
        obj->state = obj_target_part_motion_speed2;
    }
}

/* Aims the object at its owner's target (X offset by 0x2800, the 40-pixel side step), sets flag bit 5 and a
 * motion speed of 0x500, starts the motion, switches to sprite action 2 and moves on to
 * obj_link_partner_span_start. */
void obj_target_part_motion_speed5(struct ActorObj *obj)
{
    obj->targetX = obj->owner->data->targetX + 0x2800;
    obj->targetY = obj->owner->data->targetY;
    obj->targetH = obj->data->targetH;
    ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x500;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = obj_link_partner_span_start;
}

/* Aims obj at its owner's target, 0x2800 to the side, starts a slow motion
 * (speed 0x200) with the flag 0x20 set, puts the sprite in action 2, and then
 * waits 24 frames in obj_anim3_timer24_then_next. */
void obj_target_part_motion_speed2(struct ActorObj *obj)
{
    obj->targetX = obj->owner->data->targetX + 0x2800;
    obj->targetY = obj->owner->data->targetY;
    obj->targetH = obj->data->targetH;
    ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = obj_anim3_timer24_then_next;
}
