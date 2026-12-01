#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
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

extern u32 gUnk_03000E3C;

void obj_release(struct ActorObj *obj);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 arg, u32 extra);
void sound_stop_song(u32 song);
void set_slot_value(u32 id, s32 value);
void start_motion(struct ActorObj *obj);
u32 mt19937_next(void);
u32 effect_from_table_obj(struct ActorObj *obj, u32 id);
u32 lookup_slot(struct ActorObj *obj, u32 slot);
u32 lookup_part(struct ActorObj *obj, u32 a, u32 b);
u32 lookup_link_slot(struct ActorObj *obj);
u32 query_contact(struct ActorObj *obj, u32 a, u32 b);
u32 is_state_busy(struct ActorObj *obj);
u32 partner_link_update(struct ActorObj *obj, struct ActorObj *partner, u32 mode);
void wait_for_index(struct ActorObj *obj);
void actor_stop_when_pose_active(struct ActorObj *obj);
void actor_wait_ready_show_sprite(struct ActorObj *obj);
void actor_fly_then_land_ext(struct ActorObj *obj);
void actor_move_countdown_next(struct ActorObj *obj);
void actor_drift_left_release(struct ActorObj *obj);
void obj_set_action2_then_state(struct ActorObj *obj);
void jump_obj_wait_ready_action2(struct ActorObj *obj);
void obj_pose_active_move_to_owner(struct ActorObj *obj);
void obj_pose_active_move_to_base(struct ActorObj *obj);
void obj_timer_effect_then_state(struct ActorObj *obj);
void obj_timer_arc_setup(struct ActorObj *obj);
void obj_arc_descend(struct ActorObj *obj);
void obj_fall_to_idle(struct ActorObj *obj);
void obj_index_zero_timer(struct ActorObj *obj);
void obj_index_zero_timer30(struct ActorObj *obj);
void obj_timer_action6_idle(struct ActorObj *obj);
void obj_wait_busy_then_state(struct ActorObj *obj);
void obj_counter_motion_to_owner(struct ActorObj *obj);
void obj_timer_move_then_sprite(struct ActorObj *obj);
void obj_timer_move_part_target(struct ActorObj *obj);
void obj_timer_move_sprite(struct ActorObj *obj);
void obj_timer_place_sprite_then_wait(struct ActorObj *obj);
void obj_index_zero_random_wait(struct ActorObj *obj);
void obj_timer_place_sprite_index(struct ActorObj *obj);
void obj_timer_place_sprite_index_zero(struct ActorObj *obj);
void obj_spawn_part_child(struct ActorObj *obj);
void obj_index_zero_slot_timer(struct ActorObj *obj);
u32 obj_link_other_then_idle(struct ActorObj *obj, struct ActorObj *partner);
u32 obj_notify_lookup_part(struct ActorObj *obj, u32 a, u32 b);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct ActorObj *owner);
void obj_list_push_default(struct ActorObj *obj);
s32 resolve_contact_action(struct ActorObj *owner, struct ActorObj *obj, s32 a, s32 b, u32 code);
void actor_release_when_free(struct ActorObj *obj);
void actor_timed_effect_then_child(struct ActorObj *obj);
void obj_land_pose_link(struct ActorObj *obj);
void obj_jump_arc_fly(struct ActorObj *obj);
void jump_obj_pose_active_idle(struct ActorObj *obj);
void obj_index_zero_clear_state(struct ActorObj *obj);
u32 obj_link_owner_then_descend(struct ActorObj *obj);
u32 obj_lookup_part_then_wait(struct ActorObj *obj, u32 a, u32 b);
void obj_list_remove(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void on_arrive(struct ActorObj *obj);
void jump_obj_pose_active_clear_state(struct ActorObj *obj);

/* Knocked out of a hop (its child was hit): drifts right 0x133 a frame while the height follows
   the vertical speed (param9C) and the gravity (paramA0) slows it. On the ground: plays the
   landing action and effect for its sprite variant (targetY 1: Mario's, action 8 and effect
   0x1D82; otherwise Luigi's, action 0xA and effect 0x1D90) at its base position, then waits in
   obj_land_pose_link. */
void jump_obj_fall_step(struct ActorObj *obj)
{
    if (obj->posH > 0)
    {
        obj->posX += 0x133;
        obj->posH += obj->param9C;
        obj->param9C -= obj->paramA0;
    }
    else
    {
        obj->posH = 0;
        if (obj->targetY == 1)
        {
            sprite_set_action(obj, 8, 0, 0);
            effect_spawn_at(0x1D82, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        }
        else
        {
            sprite_set_action(obj, 0xA, 0, 0);
            effect_spawn_at(0x1D90, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        }
        obj->state = obj_land_pose_link;
    }
}

/* Once the landed pose is ready (flag 8): links the object to its owner's contact (kind 0x13 when the
 * owner's part has a slot, else 0x12), plays sprite action 6, and waits for the index. */
void obj_land_pose_link(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        struct ActorObj *owner = obj->owner;

        resolve_contact_action(owner, obj, obj->posX / 0x100, obj->posH / 0x100,
                               owner->part->slot != -1 ? 0x13 : 0x12);
        sprite_set_action(obj, 6, 0x4071, 0);
        obj->state = wait_for_index;
    }
}

/* Returns the slot lookup_slot finds for obj. If there is none, sets obj's param9C to 1 and returns 0. */
u32 obj_find_slot(struct ActorObj *obj, u32 slot)
{
    u32 found = lookup_slot(obj, slot);

    if (found != 0)
    {
        return found;
    }
    obj->param9C = 1;
    return 0;
}

/* Once the current animation has ended (pose flag 8), starts idle action 0 (sprite 0x4071) and
   moves on to wait_for_index. */
void jump_obj_pose_active_idle(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0, 0x4071, 0);
        obj->state = wait_for_index;
    }
}

/* Checks the object for contact with other (query_contact, kind). If something is found, returns it.
 * Otherwise the object waits for its index (wait_for_index) and returns 0. */
u32 obj_query_part_then_idle(struct ActorObj *obj, u32 other, u32 kind)
{
    u32 result = query_contact(obj, other, kind);

    if (result != 0)
    {
        return result;
    }
    obj->state = wait_for_index;
    return 0;
}

/* Unlinks obj from its owner (partner_link_update mode 0xFF), then moves obj on to obj_index_zero_timer. */
u32 obj_link_owner_then_wait(struct ActorObj *obj)
{
    partner_link_update(obj, obj->owner, 0xFF);
    obj->state = obj_index_zero_timer;
    return 0;
}

/* Idle state for an object with index 0: once it has been picked, it switches its sprite to
 * action 6 and waits in wait_for_index. */
void obj_index_zero_idle(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Waiting state for the index-0 object: once it is picked, it starts a 12-frame timer and moves on
 * to obj_timer_effect_then_state. Other objects stay put. */
void obj_index_zero_timer(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        obj->timer = 0xC;
        obj->state = obj_timer_effect_then_state;
    }
}

/* For the index-0 object: stops song 0x81, picks a random target between paramA0 and paramA4
 * into paramA8, and moves on to obj_counter_motion_to_owner. */
void obj_pick_random_target(struct ActorObj *obj)
{
    s32 range;
    u32 roll;

    if (obj->index == 0)
    {
        sound_stop_song(0x81);
        range = obj->paramA4 - obj->paramA0;
        roll = mt19937_next();
        obj->paramA8 = obj->paramA0 + roll % range;
        obj->state = obj_counter_motion_to_owner;
    }
}

/* Records in param9C whether the owner's part holds a slot (1) or none (0, slot == -1), then moves the
 * object to actor_wait_ready_show_sprite. Always returns 1. */
u32 obj_check_owner_slot(struct ActorObj *obj)
{
    if (obj->owner->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = actor_wait_ready_show_sprite;
    return 1;
}

/* First-run setup for a random step sequence: when param9C is unset, picks 1-4 (mt19937 & 3 + 1) and sets
   the 20 and 60 frame counters (paramA0, paramA4). Then the object waits in obj_wait_busy_then_state. */
u32 obj_init_random_steps(struct ActorObj *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = (mt19937_next() & 3) + 1;
        obj->paramA0 = 0x14;
        obj->paramA4 = 0x3C;
    }
    obj->state = obj_wait_busy_then_state;
    return 1;
}

/* Counts the object's timer down one frame. When it runs out: sets action 5, spawns effect 0x1810
 * (kept in gUnk_03000E3C), moves on to actor_move_countdown_next and queues sound 0xAF. */
void obj_timer_effect_then_state(struct ActorObj *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        gUnk_03000E3C = effect_from_table_obj(obj, 0x1810);
        obj->state = actor_move_countdown_next;
        set_slot_value(0xAF, -1);
    }
}

/* Counts down paramA8 each frame. When it runs out, the counter sprite switches to action 4 and
 * starts moving to a spot 0x1600 to the right of its owner's part target, at the owner's
 * target Y and its base height, then waits in obj_index_zero_timer. */
void obj_counter_motion_to_owner(struct ActorObj *obj)
{
    s32 timer = obj->paramA8;

    timer--;
    obj->paramA8 = timer;
    if (timer <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->targetX = obj->owner->part->targetX + 0x1600;
        obj->targetY = obj->owner->part->targetY;
        obj->targetH = obj->baseH;
        *(u8 *)&obj->flags79 |= 0x20;
        obj->motionSpeed = 0x199;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = obj_index_zero_timer;
    }
}

/* Waits until the world is free (is_state_busy is 0), then starts the hop: sprite action 2, height speed 0x300
 * (targetH), gravity 0x66 (paramA8). The state then becomes actor_fly_then_land_ext. */
void obj_wait_busy_then_state(struct ActorObj *obj)
{
    if (is_state_busy(obj) == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->targetH = 0x300;
        obj->paramA8 = 0x66;
        obj->state = actor_fly_then_land_ext;
    }
}

/* Once the pose is active (flags & 8), starts the object's motion to its owner's part target, paramA4 px
 * to the side (<< 8 for 1/256 px), at height baseH and speed 0x200, then waits in obj_index_zero_random_wait.
 * Sound slot 0x81 is set to its current volume (-1) at the same time. */
void obj_pose_active_move_to_owner(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->targetX = obj->owner->part->targetX + (obj->paramA4 << 8);
        obj->targetY = obj->owner->part->targetY;
        obj->targetH = obj->baseH;
        *(u8 *)&obj->flags79 |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = obj_index_zero_random_wait;
        set_slot_value(0x81, -1);
    }
}

/* Counts the object's timer down; when it runs out, the object starts moving to its owner's part
 * (a 0x800 offset to the right), switches to action 5 and hands over to the idle state. */
void obj_timer_move_then_sprite(struct ActorObj *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->targetX = obj->owner->part->targetX + 0x800;
        obj->targetY = obj->owner->part->targetY;
        obj->targetH = obj->baseH;
        *(u8 *)&obj->flags79 |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        obj_list_push_default(obj);
        obj->handler58 = (void (*)(struct ActorObj *))obj_link_other_then_idle;
        obj->handler5C = (void (*)(struct ActorObj *))obj_notify_lookup_part;
        obj->state = obj_index_zero_slot_timer;
        set_slot_value(0x81, -1);
    }
}

/* Counts the timer down; when it runs out, plans a parabolic jump from the current position to the
   owner's part target: duration = horizontal distance / speed (param9C), height curve = baseH / duration^2,
   then hands over to obj_arc_descend and plays sound 0x111 (set_slot_value queues a song). */
void obj_timer_arc_setup(struct ActorObj *obj)
{
    s32 timer = obj->timer;
    s32 spanX;
    s32 spanY;
    s32 dist;
    s32 duration;
    s32 curve;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->targetX = obj->owner->part->targetX;
        obj->targetY = obj->owner->part->targetY;
        obj->targetH = obj->owner->part->targetH;
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        obj->dh = obj->baseH / 0x100;
        spanX = obj->targetX - (obj->dx << 8);
        spanY = obj->targetY - (obj->dy << 8);
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(spanX * spanX + spanY * spanY);
        duration = dist / obj->param9C;
        curve = obj->baseH / (duration * duration);
        if (curve == 1)
        {
            curve = 2;
        }
        obj->param9C = curve;
        obj->paramA0 = duration;
        obj->paramA4 = spanX;
        obj->paramA8 = spanY;
        obj->timer = 0;
        *(u8 *)&obj->flags77 |= 0x40;
        obj_list_push_default(obj);
        obj->handler58 = (void (*)(struct ActorObj *))obj_link_owner_then_descend;
        obj->handler5C = (void (*)(struct ActorObj *))obj_lookup_part_then_wait;
        obj->state = obj_arc_descend;
        set_slot_value(0x111, -1);
    }
}

/* Flies the arc obj_timer_arc_setup planned: x/y move linearly by (paramA4, paramA8) per paramA0
 * frames from (dx, dy), and the height is param9C * (t - paramA0)^2, so the object comes down on
 * the target at t = paramA0 and swings back up past it. After 2 * paramA0 frames it leaves the
 * update list, re-enters from x = 0x100 at its part's target y and height, moves (speed 0x180)
 * onto its part's target, stops sound 0x111 and waits in obj_index_zero_clear_state. */
void obj_arc_descend(struct ActorObj *obj)
{
    obj->posX = (obj->paramA4 * *(s16 *)&obj->timer) / obj->paramA0 + (obj->dx << 8);
    obj->posY = (obj->paramA8 * *(s16 *)&obj->timer) / obj->paramA0 + (obj->dy << 8);
    obj->posH = ((*(s16 *)&obj->timer - obj->paramA0) * (*(s16 *)&obj->timer - obj->paramA0)) * obj->param9C;
    obj->timer++;
    if (*(s16 *)&obj->timer > obj->paramA0 * 2)
    {
        obj_list_remove(obj);
        obj->posX = 0x100 << 8;
        obj->posY = obj->part->targetY;
        obj->posH = obj->part->targetH;
        sprite_set_action(obj, 5, 0, 0);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetH = obj->part->targetH;
        *(u8 *)&obj->flags79 |= 0x20;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = obj_index_zero_clear_state;
        sound_stop_song(0x111);
    }
}

/* Stops song 0x111, then looks up the part for obj. If it is found, returns it. Otherwise the object
   falls to idle (obj_fall_to_idle) and 0 is returned. */
u32 obj_lookup_part_then_wait(struct ActorObj *obj, u32 a, u32 b)
{
    u32 result;

    sound_stop_song(0x111);
    result = lookup_part(obj, a, b);
    if (result != 0)
    {
        return result;
    }
    obj->state = obj_fall_to_idle;
    return 0;
}

/* Links obj to its owner (partner_link_update mode 0xFF), then hands obj over to obj_arc_descend. */
u32 obj_link_owner_then_descend(struct ActorObj *obj)
{
    partner_link_update(obj, obj->owner, 0xFF);
    obj->state = obj_arc_descend;
    return 0;
}

/* Falls one step: lowers the object's height (posH) by 0x200 a frame. When it reaches the ground (0 or
   below) it lands at height 0 and moves to wait_for_index. */
void obj_fall_to_idle(struct ActorObj *obj)
{
    obj->posH += -0x200;
    if (obj->posH <= 0)
    {
        obj->posH = 0;
        obj->state = wait_for_index;
    }
}

/* An object with index 0 stops: its sprite goes to action 0, and its state handler is cleared (0 stored as the state). */
void obj_index_zero_clear_state(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = (void (*)(struct ActorObj *))index;
    }
}

/* Sets the object's state to obj_set_action2_then_state (plays sprite action 2 on the next step); returns 1. */
u32 unknown_part_steps_0806affc(struct ActorObj *obj)
{
    obj->state = obj_set_action2_then_state;
    return 1;
}

/* Stops song 0x81, then returns the result of lookup_part for obj with the same a and b. */
u32 obj_notify_lookup_part(struct ActorObj *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return lookup_part(obj, a, b);
}

/* Stops the current song, links the partner to this object, then moves to wait_for_index. Always returns 0. */
u32 obj_link_other_then_idle(struct ActorObj *obj, struct ActorObj *partner)
{
    sound_stop_song(0x81);
    partner_link_update(obj, partner, 0xFF);
    obj->state = wait_for_index;
    return 0;
}

/* For the index-0 object of a slot: stops the slot's song (0x81), then starts the 0xFF-frame countdown
   in obj_timer_action6_idle. */
void obj_index_zero_slot_timer(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x81);
        obj->timer = 0xFF;
        obj->state = obj_timer_action6_idle;
    }
}

/* For the object at index 0: stops song 0x81, switches to sprite action 4 and waits a random
   time, param9C plus a random amount below paramA0 frames, before obj_timer_move_then_sprite. */
void obj_index_zero_random_wait(struct ActorObj *obj)
{
    s32 minWait;
    u32 rnd;

    if (obj->index == 0)
    {
        sound_stop_song(0x81);
        sprite_set_action(obj, 4, 0, 0);
        rnd = mt19937_next();
        minWait = obj->param9C;
        obj->timer = minWait + rnd % obj->paramA0;
        obj->state = obj_timer_move_then_sprite;
    }
}

/* Part step that has nothing to do: always reports the step as done (returns 1). */
u32 unknown_part_steps_0806b0c0(void)
{
    return 1;
}

/* Switches the jump object to its wait-until-ready state for action 2 (jump_obj_wait_ready_action2); returns 1. */
u32 sub_0806B0C4(struct ActorObj *obj)
{
    obj->state = jump_obj_wait_ready_action2;
    return 1;
}

/* Plays sprite action 2, then moves the object to obj_pose_active_move_to_base. */
void obj_set_action2_then_state(struct ActorObj *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->state = obj_pose_active_move_to_base;
}

/* Counts obj->timer down one frame. When it runs out, obj plays action 6 and goes back to wait_for_index. */
void obj_timer_action6_idle(struct ActorObj *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Waits until no state is busy (is_state_busy), then starts sprite action 2 (the ready pose) and moves
 * on to obj_pose_active_move_to_owner. */
void jump_obj_wait_ready_action2(struct ActorObj *obj)
{
    if (is_state_busy(obj) == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_pose_active_move_to_owner;
    }
}

/* If the pose's flag 0x08 is set, sends the actor back to its base position (plus 0x8000 in height)
 * with its own motion and then waits on a timer; the slot 0x112 sound is cleared on the way. */
void obj_pose_active_move_to_base(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetH = obj->baseH + 0x8000;
        *(u8 *)&obj->flags79 |= 0x20;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = obj_index_zero_timer30;
        set_slot_value(0x112, -1);
    }
}

/* For the lead object (index 0): starts a 30-frame timer and moves its state on to
 * obj_timer_arc_setup. Other indices do nothing. */
void obj_index_zero_timer30(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        obj->timer = 0x1E;
        obj->state = obj_timer_arc_setup;
    }
}

/* Pose active, move-to-owner step: once the pose's animation has finished (flags & 8), starts
   action 4 and moves the actor to the owner's part, offset 0x5000 in x, at the same height as
   the base. Then waits 10 frames in actor_timed_effect_then_child. */
void unknown_code_0806b1d8(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->targetX = obj->owner->part->targetX + 0x5000;
        obj->targetY = obj->owner->part->targetY;
        obj->targetH = obj->baseH;
        *(u8 *)&obj->flags79 |= 0x20;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 0xA;
        obj->state = actor_timed_effect_then_child;
    }
}
