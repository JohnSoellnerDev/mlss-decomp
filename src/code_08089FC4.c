#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 cmd;
    u8 unk21;
};

struct PoseFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 high : 5;
};

struct Flags79Bits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 high : 2;
};

struct Flags77Bits
{
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 high : 1;
};

struct ActorPart
{
    u8 filler0[0x40];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler1[0xB4 - 0x4C];
    u16 unkB4;
    u8 filler2[0xD8 - 0xB6];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler3[0xEC - 0xE4];
    s16 slot;
    u8 filler4[0xF6 - 0xEE];
    s16 timerF6;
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
    void (*savedState)(struct ActorObj *);
    u8 filler54[0x58 - 0x54];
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
    u8 filler90[0x94 - 0x90];
                s32 acc94; /* gravity: added to dh every frame of a jump or drift */
      s32 unk98;
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 paramA8;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

void sound_stop_song(u32 song);
void set_slot_value(u32 id, s32 value);
u32 lookup_link_slot(struct ActorObj *obj, u32 a, u32 b);
u32 lookup_part(struct ActorObj *obj, u32 a, u32 b);
u32 partner_link_update(struct ActorObj *obj, u32 partner, u32 mode);
void motion_timed(struct ActorObj *obj, u32 kind, u32 value);
void obj_list_push_default(struct ActorObj *obj);
void on_arrive(struct ActorObj *obj);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void spawn_pose_child(struct ActorObj *obj);
void setup_motion_from_owner(struct ActorObj *obj);
void wait_for_index(struct ActorObj *obj);
void obj_release(struct ActorObj *obj);
void start_motion(struct ActorObj *obj);
u32 jump_velocity(s16 *dx, s16 *dy, s16 *dh, s32 dX, s32 dY, s32 dH, s32 a, s32 b, s32 c, s32 d);
void begin_countdown(struct ActorObj *obj);
void obj_stop(struct ActorObj *obj);
void obj_list_remove(struct ActorObj *obj);
void start_jump(struct ActorObj *obj);
void set_cur_flags_both(s32 flags);
void await_child_pose(struct ActorObj *obj);
void turn_and_arrive(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void approach_target(struct ActorObj *obj);
s32 move_step(s16 *outX, s16 *outY, s16 *outH, s32 dx, s32 dy, s32 dh, s32 speed);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
u32 lookup_slot(struct ActorObj *obj, u32 slot);
u32 query_contact(struct ActorObj *obj, u32 other, u32 kind);
void fly_step_cull(struct ActorObj *obj);

void timed_move_3800(struct ActorObj *obj);
void set_target_from_records(struct ActorObj *obj);
void spawn_child_with_offsets(struct ActorObj *obj);
void offset_and_move_child(struct ActorObj *obj);
void contact_step_79e4(struct ActorObj *obj);
void contact_step_75bc(struct ActorObj *obj);
void tick_timer_then_move(struct ActorObj *obj);
void setup_motion_with_callbacks(struct ActorObj *obj);
void timed_move_3400(struct ActorObj *obj);
void drift_step(struct ActorObj *obj);
void wait_then_spawn_part(struct ActorObj *obj);
void drift_settle(struct ActorObj *obj);
void wait_then_spawn_part_short(struct ActorObj *obj);
void drift_settle_short(struct ActorObj *obj);
void count_down_then_idle(struct ActorObj *obj);
void bounce_step(struct ActorObj *obj);
s32 part_step_start_drift(struct ActorObj *obj);
u32 find_link_slot_6c(struct ActorObj *obj, u32 a, u32 b);
u32 find_part_6c(struct ActorObj *obj, u32 a, u32 b);
u32 link_pair_6c(struct ActorObj *obj, u32 a, u32 b);
s32 enter_start_move_3400(struct ActorObj *obj);
void height_step_finish(struct ActorObj *obj);
void hit_react(struct ActorObj *obj);
void wait_pose_then_index(struct ActorObj *obj);
void start_motion_by_owner_slot(struct ActorObj *obj);
s32 part_step_set_target(struct ActorObj *obj);
s32 part_step_start_move_3800(struct ActorObj *obj);
s32 part_step_start_move_2800(struct ActorObj *obj);
u32 approach_slot(struct ActorObj *obj, u32 other);
u32 approach_contact(struct ActorObj *obj, u32 other, u32 kind);
void slide_x_timed(struct ActorObj *obj);
void on_arrive_if_posed(struct ActorObj *obj);
s32 arm_spawn_after_motion(struct ActorObj *obj);
s32 part_step_start_move_3000(struct ActorObj *obj);
s32 part_step_move_toward_owner(struct ActorObj *obj);
s32 part_step_clear_state(struct ActorObj *obj);
s32 part_step_noop(struct ActorObj *obj);
s32 part_step_prep_idle(struct ActorObj *obj);
void start_drift(struct ActorObj *obj);
void start_move_3400(struct ActorObj *obj);
void owner_slot_actions(struct ActorObj *obj);
void start_move_3800(struct ActorObj *obj);
void start_move_2800(struct ActorObj *obj);
void slide_left_cull(struct ActorObj *obj);
void start_move_3000(struct ActorObj *obj);
void move_toward_owner(struct ActorObj *obj);
void state_clear_0808a8c8(struct ActorObj *obj);
void noop_state_b(struct ActorObj *obj);
void prep_idle(struct ActorObj *obj);
void arm_timed_motion_art3(struct ActorObj *obj);
void arm_callbacks_then_jump(struct ActorObj *obj);
void arm_callbacks_then_countdown(struct ActorObj *obj);
u32 find_link_slot_81(struct ActorObj *obj, u32 a, u32 b);
u32 find_part_81(struct ActorObj *obj, u32 a, u32 b);
u32 link_pair_81(struct ActorObj *obj, u32 a, u32 b);
void arm_timed_motion_art6(struct ActorObj *obj);
void noop_state(struct ActorObj *obj);
void prepare_jump(struct ActorObj *obj);
void spawn_child_405a(struct ActorObj *obj);
void finish_child_and_move(struct ActorObj *obj);
void spawn_child_4059(struct ActorObj *obj);
void spawn_child_4059_b(struct ActorObj *obj);
void release_then_move(struct ActorObj *obj);

/* Flight step for a drifting part: adds its vertical speed (dh, which gravity acc94 changes each frame) and
   moves it by its X and Y speeds. Once it reaches the target height it snaps onto the target, takes action 4,
   and waits 0x20 frames before wait_then_spawn_part_short. */
void drift_settle(struct ActorObj *obj)
{
    obj->dh += obj->acc94;
    obj->posX += obj->dx;
    obj->posY += obj->dy;
    obj->posH += obj->dh;
    if (obj->targetH >= obj->posH)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posH = obj->targetH;
        obj->timer = 0x20;
        obj->state = wait_then_spawn_part_short;
    }
}

/* Counts the timer down (set by drift_settle on landing). Then the object takes pose 3 and jumps
   from its base position to 2 px past its owner's part's target (jump_velocity arc with 0x400 and
   gravity 0x200), plays sound 0x8D and flies there in drift_settle_short. */
void wait_then_spawn_part_short(struct ActorObj *obj)
{
    s32 left = obj->timer - 1;

    obj->timer = left;
    if ((s16)left <= 0)
    {
        struct ActorObj *owner;

        sprite_set_action(obj, 3, 0, 0);
        owner = obj->owner;
        obj->targetX = owner->part->targetX + 0x200;
        obj->targetY = owner->part->targetY;
        obj->targetH = owner->part->targetH;
        obj->acc94 = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                   obj->targetY - obj->baseY, obj->targetH - obj->baseH,
                                   0x400, 0x200, 0x100, 0);
        set_slot_value(0x8D, -1);
        obj->state = drift_settle_short;
    }
}

void drift_settle_short(struct ActorObj *obj)
{
    /* One drift frame: applies gravity to the vertical speed and moves the object by
       its velocity. Once it has fallen to its target height, snaps onto the target,
       takes action 4 and counts down 0xA frames before going idle. */
    obj->dh += obj->acc94;
    obj->posX += obj->dx;
    obj->posY += obj->dy;
    obj->posH += obj->dh;
    if (obj->targetH >= obj->posH)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posH = obj->targetH;
        obj->timer = 0xA;
        obj->state = count_down_then_idle;
    }
}

/* Counts obj->timer down once per frame. When it reaches zero, plays action 2, clears
   the pose's mode bits and moves on to wait_for_index. */
void count_down_then_idle(struct ActorObj *obj)
{
    s32 timer;

    timer = obj->timer - 1;
    obj->timer = timer;
    if ((s16)timer <= 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 0;
        obj->state = wait_for_index;
    }
}

/* One bounce frame: gravity (acc94) adds to the vertical speed dh, and the object rises or falls by it.
   When it comes down to its target height, it lands (action 4), counts its bounce in unk98, waits 8
   frames and then hands over to wait_then_spawn_part. */
void bounce_step(struct ActorObj *obj)
{
    obj->dh += obj->acc94;
    obj->posH += obj->dh;
    if (obj->targetH >= obj->posH)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->posH = obj->targetH;
        obj->unk98++;
        obj->timer = 8;
        obj->state = wait_then_spawn_part;
    }
}

/* Part step: switches the object to start_drift, which sets up the drift jump on the next frame. Returns 1 (step done). */
s32 part_step_start_drift(struct ActorObj *obj)
{
    obj->state = start_drift;
    return 1;
}

/* Stops song 0x6C, then returns the object's link slot (lookup_link_slot). Used as an object callback. */
u32 find_link_slot_6c(struct ActorObj *obj, u32 a, u32 b)
{
    sound_stop_song(0x6C);
    return lookup_link_slot(obj, a, b);
}

/* Stops song 0x6C, then returns the part that lookup_part finds for obj with the given a and b. */
u32 find_part_6c(struct ActorObj *obj, u32 a, u32 b)
{
    sound_stop_song(0x6C);
    return lookup_part(obj, a, b);
}

/* Stops song 0x6C, then links obj with a and b through partner_link_update. */
u32 link_pair_6c(struct ActorObj *obj, u32 a, u32 b)
{
    sound_stop_song(0x6C);
    return partner_link_update(obj, a, b);
}

/* Arms the state that starts the 0x3400 move (start_move_3400); returns 1 (done). */
s32 enter_start_move_3400(struct ActorObj *obj)
{
    obj->state = start_move_3400;
    return 1;
}

void height_step_finish(struct ActorObj *obj)
{
    /* Moves the object's height by its velocity (dh, with a fall correction
       from dy and baseH); when index is 0 it hands the record's partner to
       on_arrive and releases this object. */
    u16 *heightVel = (u16 *)&obj->dh;
    s32 delta;
    s32 index;

    delta = obj->dy - obj->baseH;
    if (delta < 0)
    {
        delta += 7;
    }
    *heightVel += delta >> 3;
    obj->posH += (s16)*heightVel;
    index = obj->index;
    if (index == 0)
    {
        struct ActorObj *partner = (struct ActorObj *)((u8 *)obj->part + 8);

        partner->handler68 = on_arrive;
        partner->unk6C = obj->unk6C;
        obj->unk6C = index;
        if (partner->part->timerF6 != 0)
        {
            partner->state = wait_pose_then_index;
            sprite_set_action(partner, 6, 0, 0);
        }
        else
        {
            obj_stop(partner);
        }
        obj_release(obj);
    }
}

/* Reacts to a hit: clears the object's index and timer and hands it to tick_timer_then_move. */
void hit_react(struct ActorObj *obj)
{
    obj->index = 0;
    obj->state = tick_timer_then_move;
    obj->timer = 0;
}

/* Once obj's pose has finished its animation (pose flag 8), obj waits for its index. */
void wait_pose_then_index(struct ActorObj *obj)
{
    struct ActorPose *pose = obj->pose;
    if (pose->flags & 8)
    {
        obj->state = wait_for_index;
    }
}

/* For the first object of its owner (index 0): starts a timed motion of kind 2 - (the owner part's slot),
   runs owner_slot_actions after it, and plays sound 0x62 at the current volume. */
void start_motion_by_owner_slot(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        struct ActorObj *owner = obj->owner;

        obj->timer = obj->paramA0;
        motion_timed(obj, 2 - owner->part->slot, 0);
        obj->savedState = owner_slot_actions;
        set_slot_value(0x62, -1);
    }
}

/* Step handler: switch the object to set_target_from_records, which picks its
 * target position from the owner's part records. Returns 1 so the step runs once. */
s32 part_step_set_target(struct ActorObj *obj)
{
    obj->state = set_target_from_records;
    return 1;
}

/* Part step: hands the object over to start_move_3800 (the 0x3800 offset move) and returns 1 (step done). */
s32 part_step_start_move_3800(struct ActorObj *obj)
{
    obj->state = start_move_3800;
    return 1;
}

/* Part step: hands the object over to start_move_2800 (the 0x2800 offset move) and returns 1 (step done). */
s32 part_step_start_move_2800(struct ActorObj *obj)
{
    obj->state = start_move_2800;
    return 1;
}

/* Looks up other's slot for obj. If nothing was found (0), obj starts flying: its horizontal
 * speed is halved, dy and dh are cleared, it plays action 1 and moves to fly_step_cull.
 * Returns the lookup result. */
u32 approach_slot(struct ActorObj *obj, u32 other)
{
    u32 found = lookup_slot(obj, other);

    if (found == 0)
    {
        obj->state = fly_step_cull;
        obj->dx /= 2;
        obj->dy = found;
        obj->dh = found;
        sprite_set_action(obj, 1, 0, 0);
    }
    return found;
}

/* Contact handler: returns query_contact's result. When there is no contact (0), the object switches to
   fly_step_cull, halves its dx, stops its dy and dh, and plays sprite action 1. */
u32 approach_contact(struct ActorObj *obj, u32 other, u32 kind)
{
    u32 contact = query_contact(obj, other, kind);

    if (contact == 0)
    {
        obj->state = fly_step_cull;
        obj->dx /= 2;
        obj->dy = contact;
        obj->dh = contact;
        sprite_set_action(obj, 1, 0, 0);
    }
    return contact;
}

/* Slides the actor's X by its dx offset from the base position, counts the timer down, and once it runs out hands over to slide_left_cull. */
void slide_x_timed(struct ActorObj *obj)
{
    s32 timer;

    obj->posX = obj->baseX + obj->dx;
    timer = obj->timer - 1;
    obj->timer = timer;
    if ((s16)timer <= 0)
    {
        obj->state = slide_left_cull;
    }
}

/* Once the pose's animation is over (flags bit 3 set), runs on_arrive. Otherwise does nothing and is called again. */
void on_arrive_if_posed(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        on_arrive(obj);
    }
}

/* Starts a 16-frame timed motion (motion_timed mode 2) and saves spawn_pose_child as the state to
 * run when it ends. Returns 1 to report that the object was armed. */
s32 arm_spawn_after_motion(struct ActorObj *obj)
{
    obj->timer = 0x10;
    motion_timed(obj, 2, 0);
    obj->savedState = spawn_pose_child;
    return 1;
}

/* Part step: hands the object over to start_move_3000 (the 0x3000 offset move) and returns 1 (step done). */
s32 part_step_start_move_3000(struct ActorObj *obj)
{
    obj->state = start_move_3000;
    return 1;
}

/* Part step: sets the object's timer to 16 and moves it on to move_toward_owner. Returns 1 (step done). */
s32 part_step_move_toward_owner(struct ActorObj *obj)
{
    obj->timer = 0x10;
    obj->state = move_toward_owner;
    return 1;
}

/* Part step: hands the object to state_clear_0808a8c8, which clears its state for good. Returns 1 (step done). */
s32 part_step_clear_state(struct ActorObj *obj)
{
    obj->state = state_clear_0808a8c8;
    return 1;
}

/* Part step: hands the object over to noop_state_b, which does nothing (the object idles); returns 1. */
s32 part_step_noop(struct ActorObj *obj)
{
    obj->state = noop_state_b;
    return 1;
}

/* Part step: switches the actor to prep_idle, the idle state that readies it for the next move; returns 1 (step done). */
s32 part_step_prep_idle(struct ActorObj *obj)
{
    obj->state = prep_idle;
    return 1;
}

/* Starts the drift: aims the actor at a point 0x3000 to the side of its owner's
 * part, computes the jump velocity from its base position toward that point,
 * plays sound slot 0x8D and hands over to drift_step. */
void start_drift(struct ActorObj *obj)
{
    struct ActorObj *owner = obj->owner;

    obj->targetX = owner->part->targetX + 0x3000;
    obj->targetY = owner->part->targetY;
    obj->targetH = obj->part->targetH;
    obj->acc94 = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                               obj->targetY - obj->baseY, obj->targetH - obj->baseH, 0x400, 0x400, 0x100, 0);
    set_slot_value(0x8D, -1);
    obj->state = drift_step;
}

/* Starts the object moving 0x3400 to the right of its owner's part target at a speed of 0x600,
 * switches it to sprite action 2, sets slot 0x6C to -1, and waits in arm_timed_motion_art3. */
void start_move_3400(struct ActorObj *obj)
{
    struct ActorObj *owner = obj->owner;

    obj->targetX = owner->part->targetX + 0x3400;
    obj->targetY = owner->part->targetY;
    obj->targetH = owner->part->targetH;
    ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 2, 0, 0);
    set_slot_value(0x6C, -1);
    obj->state = arm_timed_motion_art3;
}

/* Saved state set by start_motion_by_owner_slot. Sets action 7 when the owner's part slot is -1 and
   action 8 when it is -2, then hands the object on to spawn_child_with_offsets. */
void owner_slot_actions(struct ActorObj *obj)
{
    struct ActorObj *owner = obj->owner;

    if (owner->part->slot == -1)
    {
        sprite_set_action(obj, 7, 0, 0);
    }
    if (owner->part->slot == -2)
    {
        sprite_set_action(obj, 8, 0, 0);
    }
    obj->state = spawn_child_with_offsets;
}

/* Starts this actor's move to a point 0x3800 (56 px) right of its owner's part target, level with it, at speed
 * 0x400. Plays action 2 and clears slot 0x81, then hands over to arm_callbacks_then_jump. */
void start_move_3800(struct ActorObj *obj)
{
    struct ActorObj *owner = obj->owner;

    obj->targetX = owner->part->targetX + 0x3800;
    obj->targetY = owner->part->targetY;
    obj->targetH = owner->part->targetH;
    ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 2, 0, 0);
    set_slot_value(0x81, -1);
    obj->state = arm_callbacks_then_jump;
}

/*
 * Starts the move to the owner's part, offset 0x2800 along x: targets the part's position, sets the
 * motion speed (0x400), starts the motion, plays action 2, clears slot 0x81 and moves on to
 * arm_callbacks_then_countdown.
 */
void start_move_2800(struct ActorObj *obj)
{
    struct ActorObj *owner = obj->owner;

    obj->targetX = owner->part->targetX + 0x2800;
    obj->targetY = owner->part->targetY;
    obj->targetH = owner->part->targetH;
    ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 2, 0, 0);
    set_slot_value(0x81, -1);
    obj->state = arm_callbacks_then_countdown;
}

// Flight step for a flying object: move it by its speed, pull its height down
// (gravity), and release it once it leaves the camera's visible area.
void fly_step_cull(struct ActorObj *obj)
{
    s32 camPos[3];
    s32 coord;

    obj->posX = obj->baseX + obj->dx;
    obj->posH = obj->baseH + obj->dh;
    obj->dh -= 0x5E;
    coord = obj->posX;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    camPos[0] = coord >> 8;
    coord = obj->posY;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    camPos[1] = coord >> 8;
    coord = obj->posH;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    camPos[2] = coord >> 8;
    offset_three_words_camera(&camPos[0], &camPos[1], &camPos[2], 0);
    if (camPos[1] > 0x110)
    {
        obj_release(obj);
    }
    else if (camPos[0] < -16)
    {
        obj_release(obj);
    }
}

/* Slides the object 8 units left per frame (dx), converts its position to screen pixels
   (rounding negatives up before the shift by 8), and releases it once it is past the left edge. */
void slide_left_cull(struct ActorObj *obj)
{
    s32 screen[3];
    s32 pos;

    obj->dx -= 8;
    pos = obj->baseX + obj->dx;
    obj->posX = pos;
    if (pos < 0)
    {
        pos += 0xFF;
    }
    screen[0] = pos >> 8;
    pos = obj->posY;
    if (pos < 0)
    {
        pos += 0xFF;
    }
    screen[1] = pos >> 8;
    pos = obj->posH;
    if (pos < 0)
    {
        pos += 0xFF;
    }
    screen[2] = pos >> 8;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    if (screen[0] < -16)
    {
        obj_release(obj);
    }
}

/* Starts the object moving 0x3000 to the right of its owner's part target at a speed of 0x200,
 * switches it to sprite action 2, sets slot 0x81 to -1, and waits in arm_timed_motion_art6. */
void start_move_3000(struct ActorObj *obj)
{
    struct ActorObj *owner = obj->owner;

    obj->targetX = owner->part->targetX + 0x3000;
    obj->targetY = owner->part->targetY;
    obj->targetH = owner->part->targetH;
    ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 2, 0, 0);
    set_slot_value(0x81, -1);
    obj->state = arm_timed_motion_art6;
}

/* Sets the object's height from its part's target, then steps it at speed 0x300 toward its
   owner's position relative to the object's base. It then plays sprite action 2, joins the
   default object list and moves on to approach_target. */
void move_toward_owner(struct ActorObj *obj)
{
    struct ActorPart *part = obj->part;
    struct ActorObj *owner = obj->owner;

    obj->posH = part->targetH;
    move_step(&obj->dx, &obj->dy, &obj->dh, owner->posX - obj->baseX, owner->posY - obj->baseY,
              owner->posH - obj->baseH, 0x300);
    sprite_set_action(obj, 2, 0, 0);
    obj_list_push_default(obj);
    obj->state = approach_target;
}

/* Clears the object's state for good: with no state set, the object's per-frame step does nothing. */
void state_clear_0808a8c8(struct ActorObj *obj)
{
    obj->state = 0;
}

/* Idle state, the second copy: does nothing each frame, so the object stays put until its next state is set. */
void noop_state_b(struct ActorObj *obj)
{
}

/* Adds the object to the default object list and sets its state to noop_state (it does nothing until the next state is set). */
void prep_idle(struct ActorObj *obj)
{
    obj_list_push_default(obj);
    obj->state = noop_state;
}

/* For the index-zero object: sets the timer to 30, starts sprite action 3 with no timed motion, and saves setup_motion_with_callbacks as the next state. */
void arm_timed_motion_art3(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        obj->timer = 0x1E;
        motion_timed(obj, 3, 0);
        obj->savedState = setup_motion_with_callbacks;
    }
}

/* Arms the actor's three callbacks (link, part lookup, link-slot lookup) and then starts its jump,
 * but only for actor index 0: it puts the actor on the active list, sets a zero-duration timed motion
 * (action 3), and leaves prepare_jump as the next state. */
void arm_callbacks_then_jump(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        obj_list_push_default(obj);
        obj->handler58 = (void (*)(struct ActorObj *))link_pair_81;
        obj->handler5C = (void (*)(struct ActorObj *))find_part_81;
        obj->handler60 = (void (*)(struct ActorObj *))find_link_slot_81;
        obj->timer = obj->param9C;
        motion_timed(obj, 3, 0);
        obj->savedState = prepare_jump;
    }
}

/* Once the object is at its place (index 0): pushes it to the default object list, installs the link,
   part and link-slot handlers (each stops song 0x81), starts a 3-step timed motion with the object's
   param9C as its timer, and moves on to begin_countdown. */
void arm_callbacks_then_countdown(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        obj_list_push_default(obj);
        obj->handler58 = (void (*)(struct ActorObj *))link_pair_81;
        obj->handler5C = (void (*)(struct ActorObj *))find_part_81;
        obj->handler60 = (void (*)(struct ActorObj *))find_link_slot_81;
        obj->timer = obj->param9C;
        motion_timed(obj, 3, 0);
        obj->savedState = begin_countdown;
    }
}

/* Stops song 0x81, then looks up the link slot for obj with lookup_link_slot. */
u32 find_link_slot_81(struct ActorObj *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return lookup_link_slot(obj, a, b);
}

/* Stops song 0x81, then looks up obj's part for a and b through lookup_part. */
u32 find_part_81(struct ActorObj *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return lookup_part(obj, a, b);
}

/* Stops song 0x81, then links the object with its partner (partner_link_update). Used as an object callback. */
u32 link_pair_81(struct ActorObj *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return partner_link_update(obj, a, b);
}

/* For index-0 actors: plays sprite action 6 and arms a 24-frame timer. When the timer runs out
 * (timed_motion_done), the actor goes to setup_motion_from_owner. */
void arm_timed_motion_art6(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        obj->timer = 0x18;
        motion_timed(obj, 6, 0);
        obj->savedState = setup_motion_from_owner;
    }
}

/* Idle state: does nothing each frame. An object parks here until its next state is set. */
void noop_state(struct ActorObj *obj)
{
}

/* Readies the object's jump: its target becomes an offset of 0x3400 (8.8) from its owner's part target,
   at the owner's Y and the object's base height. The motion runs for paramA0 frames, the object takes action 4,
   and the jump itself begins in start_jump. */
void prepare_jump(struct ActorObj *obj)
{
    struct ActorObj *owner = obj->owner;

    obj->state = start_jump;
    obj->targetX = owner->part->targetX + 0x3400;
    obj->targetY = owner->part->targetY;
    obj->targetH = obj->baseH;
    ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
    obj->motionSpeed = obj->paramA0 << 8;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 4, 0, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 0;
    obj->state = start_jump;
}
