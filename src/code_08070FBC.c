#include "global.h"

struct WavePose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
};

/* WavePose.flags bit: the current animation has finished. */
#define POSE_FLAG_ANIM_DONE 0x08

struct WavePart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
    u8 filler0EE[0xF6 - 0xEE];
    s16 cursorX;
    s16 cursorY;
};

struct WaveObj
{
    u8 filler0[0x8];
    struct WavePose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x28 - 0x1C];
    struct WavePart *part;
    struct WaveObj *owner;
    struct WavePart *link;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct WaveObj *);
    u8 filler50[0x58 - 0x50];
    void (*cb58)(struct WaveObj *);
    void (*cb5C)(struct WaveObj *);
    void (*cb60)(struct WaveObj *);
    u8 filler64[0x68 - 0x64];
    void (*cb68)(struct WaveObj *);
    s32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 unk75;
    u8 filler76[0x79 - 0x76];
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    u8 filler7E[0x7F - 0x7E];
    u8 unk7F;
    u32 index;
    s32 targetX;
    s32 targetY;
    s32 phase;
    u8 filler90[0x9C - 0x90];
    s32 counter;
    s32 param0;
    s32 param4;
    s32 select;
    s16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
    u16 unkB4;
    s16 unkB6;
    u16 unkB8;
    s16 unkBA;
};

struct WaveWorld
{
    u8 filler0[0x18];
    u16 unk18;
    u8 filler1A[0x58 - 0x1A];
    struct WaveObj *slots[8];
};

void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
u32 partner_link_update(struct WaveObj *obj, struct WaveObj *owner, u32 flag);
void obj_detach_active(struct WavePose *pose);
void obj_list_remove(struct WaveObj *obj);
void obj_release(void *obj);
void release_object(struct WavePart *part);
void task_list_remove(struct WavePart *part);

extern u8 gUnk_03000E7C;
extern u8 gUnk_03000E7D;

void obj_wave_left(struct WaveObj *obj);
void obj_spawn_child_arc(struct WaveObj *obj);
void obj_spawn_child_seq(struct WaveObj *obj);
void obj_spawn_child_from_table(struct WaveObj *obj);
void obj_launch_to_target(struct WaveObj *obj);
void obj_countdown_place_and_setup(struct WaveObj *obj);
void obj_timer_release(struct WaveObj *obj);
void wave_obj_timer_spawn_effect(struct WaveObj *obj);
void random_launch_step(struct WaveObj *obj);
void wait_for_index(struct WaveObj *obj);
void obj_motion_start_15(struct WaveObj *obj);
void obj_motion_start_23(struct WaveObj *obj);
void obj_motion_start_2(struct WaveObj *obj);
void obj_action5_notify46(struct WaveObj *obj);
void obj_pose_idle_b(struct WaveObj *obj);
void obj_table_step(struct WaveObj *obj);
void obj_setup_motion_slot(struct WaveObj *obj);
void place_sprite_at_base(struct WaveObj *obj);
void obj_pose_action_6_finish(struct WaveObj *obj);
void obj_counter_next_target(struct WaveObj *obj);
void begin_anim_1d_when_active(struct WaveObj *obj);
void wait_slot_then_place(struct WaveObj *obj);
void actor_speed_move_idle(struct WaveObj *obj);
void obj_action5_next(struct WaveObj *obj);
void obj_pose_action_2b(struct WaveObj *obj);
void obj_pose_idle_c(struct WaveObj *obj);
void obj_index_action_18(struct WaveObj *obj);
void obj_idle_when_index_zero(struct WaveObj *obj);
void obj_motion_start_24(struct WaveObj *obj);
void obj_motion_start_prep(struct WaveObj *obj);
void anim25_when_idle(struct WaveObj *obj);
void start_anim_16_when_idle(struct WaveObj *obj);
void actor_wave_steps(struct WaveObj *obj);
void timer_then_anim5(struct WaveObj *obj);
void obj_land_random_target(struct WaveObj *obj);
void start_motion(struct WaveObj *obj);
void timer_then_release_part(struct WaveObj *obj);
void timer_then_anim7(struct WaveObj *obj);
void obj_timer_end_idle(struct WaveObj *obj);
void obj_gravity_bounce(struct WaveObj *obj);
void obj_load_table_entry(struct WaveObj *obj);
u32 obj_lookup_part_move(struct WaveObj *obj);
void obj_start_wave_left(struct WaveObj *obj);
void obj_count_down_exit(struct WaveObj *obj);
void obj_list_push_default(struct WaveObj *obj);
void effect_spawn_at(u32 effect, s32 x, s32 y, s32 h, struct WaveObj *owner);
u32 query_contact(struct WaveObj *obj);
u32 lookup_link_slot(struct WaveObj *obj);
u32 mt19937_next(void);
u32 finish_owner_pose(struct WaveObj *obj);
u32 obj_cb_link_or_wait(struct WaveObj *obj);

extern const u8 gStepSequenceTable[];
extern u32 gUnk_03000E3C;
extern struct WaveWorld *gWorld;
u32 lookup_slot(struct WaveObj *obj);
void sprite_entry_update(struct WavePose *pose);
void wait_timer_then_move(struct WaveObj *obj);
void wait_timer_then_place(struct WaveObj *obj);
void obj_wave_right(struct WaveObj *obj);
void release_part_when_idle(struct WaveObj *obj);
void anim7_then_idle(struct WaveObj *obj);
void accelerate_height(struct WaveObj *obj);
void obj_index_action_1c(struct WaveObj *obj);
void arm_slot_then_anim3(struct WaveObj *obj);
void obj_index_wait_end(struct WaveObj *obj);
u32 arm_wait(struct WaveObj *obj);
void remove_child_and_move(struct WaveObj *obj);
struct WaveObj *obj_spawn(struct WavePart *part, u32 kind, s32 x, s32 y, s32 h, s32 flag, u32 extra);
void on_arrive(struct WaveObj *obj);
void lookup_part_b_then_step(struct WaveObj *obj);
void move_by_velocity(struct WaveObj *obj);
u32 obj_setup_and_place(struct WaveObj *obj);
void handle_group_mode(struct WaveObj *obj);
void start_move_to_part_target(struct WaveObj *obj);
s32 menu_cursor_pos(s32 x, s32 y, u32 n);
s32 signed_byte_e4(void *part);
void popup_digit_spawn(s32 a, s32 b, s32 c, s32 d, u32 e);
void anim_bit1_chance(void *part, u32 chance);
u32 query_or_arm_wait(struct WaveObj *obj);

/* Queues the wave object's next step, obj_motion_start_23 (its motion start), and returns 1 (step done). */
u32 unknown_part_steps_08070fbc(struct WaveObj *obj)
{
    obj->state = obj_motion_start_23;
    return 1;
}

/* Step that starts a launch: if the counter is clear, sets it to 5, then moves the state on
 * to obj_launch_to_target. Returns 1. */
u32 obj_counter_init_5(struct WaveObj *obj)
{
    if (obj->counter == 0)
    {
        obj->counter = 5;
    }
    obj->state = obj_launch_to_target;
    return 1;
}

/* Part step: hands the object over to obj_motion_start_15 and reports 1 (done). */
u32 unknown_part_steps_08070fe8(struct WaveObj *obj)
{
    obj->state = obj_motion_start_15;
    return 1;
}

/* For the wave object that is the first of its group (index 0): aims it at the owner's part (x
   offset 0x3000), sets its phase to its base height and its motion speed, marks it moving (flags
   bit 5) and starts the motion; its next state is obj_motion_start_prep. */
void obj_setup_part_motion(struct WaveObj *obj)
{
    u8 *flags;
    s32 index = obj->index;

    if (index == 0)
    {
        obj->targetX = obj->owner->part->targetX + 0x3000;
        obj->targetY = obj->owner->part->targetY;
        obj->phase = obj->baseH;
        obj->motionSpeed = 0x280;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionStart = index;
        start_motion(obj);
        obj->state = obj_motion_start_prep;
    }
}

/* Lookup state: if no slot is taken, leaves the object list and starts the rightward wave
 * (obj_wave_right): stores the start cell (dx, dy) and the offsets from it to the target part,
 * advances the phase and switches state. Otherwise returns the lookup status unchanged. */
u32 obj_lookup_slot_start(struct WaveObj *obj)
{
    u32 slotStatus = lookup_slot(obj);

    if (slotStatus == 0)
    {
        obj_list_remove(obj);
        obj->dx = obj->x / 0x100;
        obj->dy = obj->y / 0x100;
        obj->param4 = obj->part->targetX - (obj->dx << 8);
        obj->select = obj->part->targetY - (obj->dy << 8);
        obj->phase += 0x3000;
        obj->state = obj_wave_right;
        return 0;
    }
    return slotStatus;
}

/* Unlinks the wave from its owner (partner_link_update mode 0xFF), then moves it to obj_wave_left. */
u32 obj_link_owner_go(struct WaveObj *obj)
{
    partner_link_update(obj, obj->owner, 0xFF);
    obj->state = obj_wave_left;
    return 0;
}

/* Part step: hands the wave to obj_action5_notify46 (action 5 and sound 0x46) and reports the step done (1). */
u32 unknown_part_steps_080710e8(struct WaveObj *obj)
{
    obj->state = obj_action5_notify46;
    return 1;
}

/* Start step of a wave object: the counter is 0 when its owner's part has no slot (slot -1), 1 when
   it has one. Then the phase is set to 0x300 and the object moves on to obj_gravity_bounce.
   Returns 1. */
u32 obj_slot_check_start(struct WaveObj *obj)
{
    s16 slot = obj->owner->part->slot;

    if (slot == -1)
    {
        obj->counter = 0;
    }
    else
    {
        obj->counter = 1;
    }
    obj->phase = 0x300;
    obj->state = obj_gravity_bounce;
    return 1;
}

/* Counts the wave object's timer down one frame. When it runs out, the object moves on to
 * obj_table_step to take the next step of the attack sequence. */
void obj_timer_then_table_step(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->state = obj_table_step;
    }
}

// Counts the wave object's timer down; when it runs out, the object moves on to obj_spawn_child_seq.
void obj_timer_to_f870(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->state = obj_spawn_child_seq;
    }
}

/* Moves the attack sequence on by one step (gUnk_03000E7D). Past step 3, or at the 0xFF end of the current
 * gStepSequenceTable row (gUnk_03000E7C, 6 bytes a row), the wave is sent off with action 8 and goes idle;
 * otherwise the next entry is loaded. */
void obj_table_step(struct WaveObj *obj)
{
    void (*next)(struct WaveObj *);

    gUnk_03000E7D++;
    if (gUnk_03000E7D > 3 || gStepSequenceTable[gUnk_03000E7C * 6 + gUnk_03000E7D] == 0xFF)
    {
        sprite_set_action(obj, 8, 0, 0);
        next = 0;
    }
    else
    {
        next = obj_load_table_entry;
    }
    obj->state = next;
}

/* Loads the current step of the wave sequence into obj: gStepSequenceTable[row gUnk_03000E7C,
   step gUnk_03000E7D] plus 1 becomes its counter, the object goes to obj_spawn_child_seq, and
   set_slot_value clears slot 0xD5 to -1. */
void obj_load_table_entry(struct WaveObj *obj)
{
    obj->param4 = 0;
    obj->select = 0;
    obj->counter = gStepSequenceTable[gUnk_03000E7D + gUnk_03000E7C * 6] + 1;
    obj->state = obj_spawn_child_seq;
    set_slot_value(0xD5, -1);
}

/* Counts the object's timer down. When it runs out, releases the linked object and steps through
 * gStepSequenceTable (row gUnk_03000E7C, 6 bytes a row, step gUnk_03000E7D): the next step's entry spawns
 * a child, while the end of the row (step past 3, or an 0xFF entry) restarts the step and loads the next table entry. */
void obj_timer_table_next(struct WaveObj *obj)
{
    void (*nextState)(struct WaveObj *);

    obj->timer--;
    if (obj->timer <= 0)
    {
        obj_release(obj->link);
        gUnk_03000E7D++;
        if (gUnk_03000E7D > 3 || gStepSequenceTable[gUnk_03000E7C * 6 + gUnk_03000E7D] == 0xFF)
        {
            gUnk_03000E7D = 0;
            nextState = obj_load_table_entry;
        }
        else
        {
            nextState = obj_spawn_child_from_table;
        }
        obj->state = nextState;
    }
}

/* Once the pose's animation has played out (pose flag 8), plays action 5 and goes on to
 * obj_pose_action_6_finish. */
void obj_pose_action_5(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = obj_pose_action_6_finish;
    }
}

/* Counts the object's timer down one frame; when it runs out, the object is released (obj_release). */
void obj_timer_finish(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj_release(obj);
    }
}

/* Once the pose's animation has finished (POSE_FLAG_ANIM_DONE), goes back to action 0 and clears the state. */
void obj_pose_idle(struct WaveObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Starts a wave's attack sequence: the object's counter picks the row of gStepSequenceTable
   (gUnk_03000E7C, 6 bytes a row), the step (gUnk_03000E7D) goes back to the first entry, and the object
   moves to obj_spawn_child_from_table. Returns 1 (done). */
u32 actor_wave_sequence_step(struct WaveObj *obj)
{
    gUnk_03000E7C = obj->counter;
    gUnk_03000E7D = 0;
    obj->state = obj_spawn_child_from_table;
    return 1;
}

/* param0 is 1 when the owner's part has a sound slot, 0 when its slot is -1 (none). Then the object
 * moves on to obj_motion_start_2. Returns 1 (done). */
u32 obj_slot_check_b(struct WaveObj *obj)
{
    s16 slot = obj->owner->part->slot;

    if (slot == -1)
    {
        obj->param0 = 0;
    }
    else
    {
        obj->param0 = 1;
    }
    obj->state = obj_motion_start_2;
    return 1;
}

/* Give a wave object its random starting offsets: while counter and param0 are both still zero,
   each is set to 0x60 + 16 * (random 0-3). Both are then shifted into 8.8 fixed point, the object
   moves on to obj_action5_next, and the call returns 1 (done). */
u32 obj_random_offsets(struct WaveObj *obj)
{
    if (obj->counter == 0 && obj->param0 == 0)
    {
        obj->counter = ((mt19937_next() & 3) << 4) + 0x60;
        obj->param0 = ((mt19937_next() & 3) << 4) + 0x60;
    }
    obj->counter <<= 8;
    obj->param0 <<= 8;
    obj->state = obj_action5_next;
    return 1;
}

/* Pose action 0x2B: once the pose's flag 8 is set, play sprite action 0x2B, spawn effect 0x201C at
 * the object's base position, and switch the object to its idle state. */
void obj_pose_action_2b(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0x2B, 0, 0);
        effect_spawn_at(0x201C, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->state = obj_pose_idle_c;
    }
}

/* First step of a move: plays action 0x23, aims the object at x = 0x8C << 9 on its base row, sets the
 * motion speed to 0x199 and the motion flag (0x20), starts the motion and hands over to obj_motion_start_24. */
void obj_motion_start_23(struct WaveObj *obj)
{
    u8 *flags;
    sprite_set_action(obj, 0x23, 0, 0);
    obj->targetX = 0x8C << 9;
    obj->targetY = obj->baseY;
    obj->phase = obj->baseH;
    obj->motionSpeed = 0x199;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = 0;
    start_motion(obj);
    obj->state = obj_motion_start_24;
    set_slot_value(0x11C, -1);
}

/* Waiting state of a wave object at index 0 of its group: stops song 0x11C, plays action 0x1C, and
 * then waits in begin_anim_1d_when_active. Other objects in the group do nothing. */
void obj_index_action_1c(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x11C);
        sprite_set_action(obj, 0x1C, 0, 0);
        obj->state = begin_anim_1d_when_active;
    }
}

/* Once the pose's animation has finished (POSE_FLAG_ANIM_DONE), plays sprite action 0 and clears the
   object's state to 0 (no state). */
void obj_pose_idle_b(struct WaveObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Clears the object's state, so it has no step to run (it sits idle). */
void actor_wave_steps(struct WaveObj *obj)
{
    obj->state = 0;
}

/* Starts motion 15: sprite action 0x15, moves towards (0xF0 << 7, 0xD0 << 7) at speed 0x100 from
   the object's base height, flags the motion (0x20), starts it, waits for idle to start anim 16,
   and clears slot 0x11C. */
void obj_motion_start_15(struct WaveObj *obj)
{
    u8 *flags;
    sprite_set_action(obj, 0x15, 0, 0);
    obj->targetX = 0xF0 << 7;
    obj->targetY = 0xD0 << 7;
    obj->phase = obj->baseH;
    obj->motionSpeed = 0x100;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = 0;
    start_motion(obj);
    obj->state = start_anim_16_when_idle;
    set_slot_value(0x11C, -1);
}

/* Motion setup for a wave object with index 0: it joins the default object list, takes the
   arm callbacks, aims at the owner part's Y with a fixed X of -0x2000, starts a motion at speed
   0x280 and then waits in release_part_when_idle until the part is free. */
void obj_motion_start_prep(struct WaveObj *obj)
{
    s32 index = obj->index;
    u8 *flags;

    if (index == 0)
    {
        obj_list_push_default(obj);
        obj->cb58 = (void (*)(struct WaveObj *))arm_wait;
        obj->cb5C = (void (*)(struct WaveObj *))query_or_arm_wait;
        obj->targetX = 0xFFFFE000;
        obj->targetY = obj->owner->part->targetY;
        obj->phase = obj->baseH;
        obj->motionSpeed = 0x280;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionStart = index;
        start_motion(obj);
        obj->state = release_part_when_idle;
    }
}

/* Plays action 5 and triggers sound 0x46 (set_slot_value with -1), then waits in place_sprite_at_base. */
void obj_action5_notify46(struct WaveObj *obj)
{
    sprite_set_action(obj, 5, 0, 0);
    set_slot_value(0x46, -1);
    obj->state = place_sprite_at_base;
}

/* One frame of a bouncing drop: the height h moves up by the vertical speed phase, and gravity
 * (0x80 a frame) lowers that speed. On landing (h <= 0) the bounce counter goes down: when no
 * bounces are left the speed is set to 0x300 for the last rise, otherwise the state moves on to
 * obj_start_wave_left. */
void obj_gravity_bounce(struct WaveObj *obj)
{
    obj->h += obj->phase;
    obj->phase -= 0x80;
    if (obj->h <= 0)
    {
        obj->h = 0;
        obj->counter--;
        if (obj->counter == 0)
        {
            obj->phase = 0x300;
        }
        else
        {
            obj->state = obj_start_wave_left;
        }
    }
}

// State: once the pose's done flag (0x8) is set, plays action 6 and effect 0x2061 at the object's
// base point, runs partner_link_update (mode 0xFF) and refreshes the owner's pose sprite, then
// hands the owner to wait_for_index and the object to anim7_then_idle.
void obj_pose_action_6_finish(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 6, 0, 0);
        set_slot_value(0x85, -1);
        effect_spawn_at(0x2061, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        partner_link_update(obj, obj->owner, 0xFF);
        sprite_entry_update(obj->owner->pose);
        obj->owner->state = wait_for_index;
        obj->state = anim7_then_idle;
    }
}

/* Plays action 2, moves the object 0x5000 right of its owner's part target (the same height) at
 * speed 0x180 from 0, sets flags bit 0x20, plays slot 0x11B and moves on to arm_slot_then_anim3. */
void obj_motion_start_2(struct WaveObj *obj)
{
    u8 *flags;

    sprite_set_action(obj, 2, 0, 0);
    obj->targetX = obj->owner->part->targetX + 0x5000;
    obj->targetY = obj->owner->part->targetY;
    obj->phase = obj->baseH;
    obj->motionSpeed = 0x180;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = 0;
    start_motion(obj);
    set_slot_value(0x11B, -1);
    obj->state = arm_slot_then_anim3;
}

/* Plays sprite action 5 on the object and moves it to obj_spawn_child_arc, which throws its child. */
void obj_action5_next(struct WaveObj *obj)
{
    sprite_set_action(obj, 5, 0, 0);
    obj->state = obj_spawn_child_arc;
}

/* Once the pose's flag 8 is set, plays sprite action 0 and clears the state so the object stops acting. */
void obj_pose_idle_c(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* For wave object 0 only: plays action 0x24 and starts its motion toward the fixed target
   (0xA800, 0x6800) at speed 0x199, then waits in anim25_when_idle. */
void obj_motion_start_24(struct WaveObj *obj)
{
    s32 index = obj->index;
    u8 *flags;

    if (index == 0)
    {
        sprite_set_action(obj, 0x24, 0, 0);
        obj->targetX = 0xA800;
        obj->targetY = 0x6800;
        obj->phase = obj->baseH;
        obj->motionSpeed = 0x199;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionStart = index;
        start_motion(obj);
        obj->state = anim25_when_idle;
    }
}

/* Once the object's pose has flag 0x8 set, starts sprite action 0x1D, sets a 5-frame timer and moves the
 * object to wave_obj_timer_spawn_effect. Does nothing while the flag is clear. */
void begin_anim_1d_when_active(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0x1D, 0, 0);
        obj->timer = 5;
        obj->state = wave_obj_timer_spawn_effect;
    }
}

/* State step for the wave object at index 0 of its group: stops song 0x11C, plays action 0x16, waits
 * 4 frames (timer) and then moves on to obj_timer_release. Other objects leave their state alone. */
void start_anim_16_when_idle(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x11C);
        sprite_set_action(obj, 0x16, 0, 0);
        obj->timer = 4;
        obj->state = obj_timer_release;
    }
}

/* Checks the object's contact. If there is one, returns it. Otherwise stops song 0xA7, starts action 4
 * and moves the object into wait_slot_then_place, arms slot 0x55 and returns 0. */
u32 query_or_arm_wait(struct WaveObj *obj)
{
    u32 contact = query_contact(obj);

    if (contact != 0)
    {
        return contact;
    }
    sound_stop_song(0xA7);
    sprite_set_action(obj, 4, 0x40E7, 0);
    obj->index = contact;
    obj->state = wait_slot_then_place;
    set_slot_value(0x55, -1);
    return 0;
}

u32 arm_wait(struct WaveObj *obj)
{
    /* Stops song 0xA7, starts sprite action 4, clears the index and moves the
       object into wait_slot_then_place, arming sound 0x55 on the way. Returns 0. */
    sound_stop_song(0xA7);
    sprite_set_action(obj, 4, 0x40E7, 0);
    obj->index = 0;
    obj->state = wait_slot_then_place;
    set_slot_value(0x55, -1);
    return 0;
}

/* Once the wave object's index is 0, stops song 0xA7, takes the object off the active list and releases its part. */
void release_part_when_idle(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0xA7);
        obj_list_remove(obj);
        release_object(obj->part);
        task_list_remove(obj->part);
    }
}

/* Puts the object's sprite down at its base: spawns effect 0x209E there, sets sprite action 2, starts the counter at 0x300 and param0 at 0x33, then hands over to obj_land_random_target. */
void place_sprite_at_base(struct WaveObj *obj)
{
    effect_spawn_at(0x209E, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    sprite_set_action(obj, 2, 0x40E7, 0);
    obj->counter = 0x300;
    obj->param0 = 0x33;
    obj->state = obj_land_random_target;
}

/* Once obj's current animation is over (pose flag 8), plays action 7, goes back to wait_for_index and
 * clears the owner's state. */
void anim7_then_idle(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = wait_for_index;
        obj->owner->state = 0;
    }
}

/* For the first wave object (index 0): stops song 0x11B, sets slot 0xD2, plays animation 3, sets
   timer and counter to 10, adds the object to the default list, installs finish_owner_pose and
   obj_cb_link_or_wait as its callbacks and goes on to obj_countdown_place_and_setup. */
void arm_slot_then_anim3(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x11B);
        set_slot_value(0xD2, -1);
        sprite_set_action(obj, 3, 0, 0);
        obj->timer = 10;
        obj->counter = 10;
        obj_list_push_default(obj);
        obj->cb58 = (void (*)(struct WaveObj *))finish_owner_pose;
        obj->cb60 = (void (*)(struct WaveObj *))obj_cb_link_or_wait;
        obj->state = obj_countdown_place_and_setup;
    }
}

/* Idle state of a wave object: once its slot is free (index 0), stops its song 0x11C, sets phase 0x14,
   plays action 0x25 and goes on to random_launch_step. */
void anim25_when_idle(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x11C);
        obj->phase = 0x14;
        sprite_set_action(obj, 0x25, 0, 0);
        obj->state = random_launch_step;
    }
}

/* Waits until the pose's flag 8 is set (the slot is ready), then spawns the placing effect at the object's base
   position, links it to its owner and sets a 5-frame timer before the part is released. */
void wait_slot_then_place(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        effect_spawn_at(0x207A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        partner_link_update(obj, obj->owner, 0xFF);
        obj->timer = 5;
        obj->state = timer_then_release_part;
    }
}

/* Callback for a wave object that waits for its link slot: while lookup_link_slot finds none, it stops
   song 0xD2, plays animation 1 and sets its target X to 0x3C, then moves itself to timer_then_anim7 and
   its owner to wait_for_index. Returns the slot otherwise. */
u32 obj_cb_link_or_wait(struct WaveObj *obj)
{
    u32 slot = lookup_link_slot(obj);

    if (slot == 0)
    {
        sound_stop_song(0xD2);
        sprite_set_action(obj, 1, 0, 0);
        obj->targetX = 0x3C;
        obj->state = timer_then_anim7;
        obj->owner->state = wait_for_index;
        return 0;
    }
    return slot;
}

/* Ends the owner's pose: stops song 0xD2, runs the owner's cb68 hook if it has one, makes the owner
 * idle, detaches the owner's pose from the active list, and sends this object on to its countdown state. */
u32 finish_owner_pose(struct WaveObj *obj)
{
    sound_stop_song(0xD2);
    if (obj->owner->cb68 != 0)
    {
        obj->owner->cb68(obj->owner);
    }
    obj->owner->state = actor_speed_move_idle;
    obj_detach_active(obj->owner->pose);
    obj->state = obj_countdown_place_and_setup;
    return 0;
}

/* Counts the wave object's timer down one frame. When it runs out, plays animation 7 and waits for its index. */
void timer_then_anim7(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Idle state for the owner's actor: does nothing, the owner waits for its pose to be released. */
void actor_speed_move_idle(struct WaveObj *obj)
{
}

/* Counts the timer down one frame. When it runs out, releases the wave's part object and removes it
 * from the task list. */
void timer_then_release_part(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        release_object(obj->part);
        task_list_remove(obj->part);
    }
}

/* Once the pose's flags bit 3 is set: spawns object 0x40B5 at the base point, mirrored like
   this one (pose unk11 bit 6), as obj->link; it takes over unk74 and unk75 - 1, gets flags bit 3
   and no state of its own. Both play action 2 (this one with sprite 0x40B4), the pose held by
   world slot 0 (the word at its +0x10) is detached, and start_move_to_part_target follows. */
void spawn_child_and_arm(struct WaveObj *obj)
{
    struct WaveObj *child;
    u8 *childFlags;

    if (obj->pose->flags & 8)
    {
        child = obj_spawn(obj->part, 0x40B5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, ((u32)obj->pose->unk11 << 25) >> 31, 1);
        obj->link = (struct WavePart *)child;
        child->unk74 = obj->unk74;
        child->unk75 = obj->unk75 - 1;
        childFlags = &child->flags;
        *childFlags |= 8;
        child->state = 0;
        sprite_set_action(obj, 2, 0x40B4, 0);
        sprite_set_action(obj->link, 2, 0, 0);
        obj_detach_active((void *)gWorld->slots[0]->x);
        obj->state = start_move_to_part_target;
    }
}

/* If the pose's flag 8 is set, aim the wave at the owner part's target (X offset 0xA000), start the motion and wait 8 frames before moving. */
void start_move_to_part_target(struct WaveObj *obj)
{
    u8 *flags;

    if (obj->pose->flags & 8)
    {
        set_slot_value(0x6C, -1);
        sprite_set_action(obj, 3, 0x40B4, 0);
        sprite_set_action(obj->link, 3, 0, 0);
        obj->targetX = obj->owner->part->targetX + 0xA000;
        obj->targetY = obj->owner->part->targetY;
        obj->phase = obj->baseH;
        obj->motionSpeed = 0x100;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 8;
        obj->state = wait_timer_then_move;
    }
}

/* Counts the wave object's timer down, spawning an effect at its base position each time it runs
   out and re-arming for 8 frames. When the wave's index reaches 0, it reloads the timer from its
   counter and moves to timer_then_anim5. */
void wait_timer_then_move(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        effect_spawn_at(0x21A6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->timer = 8;
    }
    if (obj->index == 0)
    {
        obj->timer = obj->counter;
        obj->state = timer_then_anim5;
    }
}
