#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 byte11;
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 busy;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
};

struct ActorPoseFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 high : 5;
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
    u8 filler50[0x54 - 0x50];
    void (*savedState)(struct ActorObj *);
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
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
    s32 spawnLeft;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

u32 is_state_busy(void);
u32 mt19937_next(void);
u32 rand_below(u32 n, u32 r);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 id, s32 value);
void obj_list_push_default(struct ActorObj *obj);
void obj_wait_target_h800_motion(struct ActorObj *obj);
void obj_target_motion_action8_notify(struct ActorObj *obj);
void obj_list_remove(struct ActorObj *obj);
void start_motion(struct ActorObj *obj);
void obj_release(struct ActorObj *obj);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
u32 jump_velocity(s16 *dx, s16 *dy, s16 *dh, s32 dX, s32 dY, s32 dH, s32 a, s32 b, s32 c, s32 d);
void obj_spawn_aimed_child_pair(struct ActorObj *obj);
void move_step(s16 *x, s16 *y, s16 *h, s32 dX, s32 dY, s32 dH, s32 tempo);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_begin_fall_to_owner_alt(struct ActorObj *obj);
void obj_slot_found_recoil_kids(struct ActorObj *obj);
void obj_pose_active_idle_arrive(struct ActorObj *obj);
void sound_stop_song(u32 song);
void on_arrive(struct ActorObj *obj);
void wait_for_index(struct ActorObj *obj);
u32 partner_link_update(struct ActorObj *obj, u32 partner, u32 mode);
u32 lookup_part(struct ActorObj *obj, u32 a, u32 b);
void release_object_data(struct ActorPart *data);

void obj_link_partner_span_start(struct ActorObj *obj);
void obj_anim3_timer24_then_next(struct ActorObj *obj);
void obj_list_setup_anim7(struct ActorObj *obj);
u32 part_lookup_clear_81(struct ActorObj *obj, u32 a, u32 b);
u32 part_unlink_clear_81(struct ActorObj *obj, u32 a, u32 b);
void obj_begin_part_to_owner_x52(struct ActorObj *obj);
void obj_settle_step_roll_bounces(struct ActorObj *obj);
void obj_settle_wait_bounce(struct ActorObj *obj);
void obj_settle_step_land_then_bce4(struct ActorObj *obj);
void obj_wait_timer_hop_then_bd88(struct ActorObj *obj);
void obj_settle_step_land_then_be2c(struct ActorObj *obj);
void obj_wait_timer_release_hop_then_bed0(struct ActorObj *obj);
void obj_settle_step_land_arrive(struct ActorObj *obj);
void obj_settle_step(struct ActorObj *obj);
void obj_begin_settle(struct ActorObj *obj);
u32 part_step_obj_wait_free_then_ba20(struct ActorObj *obj);
void obj_wait_free_then_ba20(struct ActorObj *obj);
void obj_wait_then_follow_owner(struct ActorObj *obj);
void obj_wait_then_follow_owner_speed(struct ActorObj *obj);
void obj_wait_index_then_move_to_data(struct ActorObj *obj);
void obj_drop_until_ground(struct ActorObj *obj);
void obj_wait_then_move_to_edge(struct ActorObj *obj);
void obj_wait_then_place_at_owner(struct ActorObj *obj);
void obj_setup_move_to_data(struct ActorObj *obj);
u32 obj_await_part(struct ActorObj *obj, u32 a, u32 b);
void obj_await_part_done(struct ActorObj *obj);
void obj_wait_index_release_11a(struct ActorObj *obj);
void obj_wait_index_action3_timer(struct ActorObj *obj);
u32 sprite_state_chain_a(struct ActorObj *obj);
u32 sprite_state_chain_b(struct ActorObj *obj);
u32 sprite_state_random_chain_a(struct ActorObj *obj);
void obj_wait_index_pose_toggle(struct ActorObj *obj);
void obj_wait_free_then_begin_drop(struct ActorObj *obj);
void obj_wait_free_then_action2_slot(struct ActorObj *obj);
void obj_begin_drop(struct ActorObj *obj);
void obj_action2_slot_then_wait(struct ActorObj *obj);
void obj_random_move_start(struct ActorObj *obj);
void obj_wait_then_move_screen(struct ActorObj *obj);
void obj_wait_index_then_slot84(struct ActorObj *obj);
void obj_wait_index_release_data(struct ActorObj *obj);
u32 sprite_state_step_b(struct ActorObj *obj);
void obj_timer_compute_step(struct ActorObj *obj);
void move_states_obj_move_toward_target(struct ActorObj *obj);
void obj_pose_active_attach_unlink(struct ActorObj *obj);
void obj_wait_index_then_release_move(struct ActorObj *obj);
void obj_wait_index_go_idle(struct ActorObj *obj);
u32 obj_unlink_part(struct ActorObj *obj, u32 a, u32 b);
void obj_pose_active_release_move(struct ActorObj *obj);
void actor_return_to_base_steps(struct ActorObj *obj);
u32 sprite_state_chain_c(struct ActorObj *obj);
u32 sub_080DCCA8(struct ActorObj *obj);
u32 sprite_state_random_chain_b(struct ActorObj *obj);
void obj_wait_free_then_move_d(struct ActorObj *obj);
void obj_wait_index_pose_update(struct ActorObj *obj);
void obj_wait_free_then_cd90(struct ActorObj *obj);
void obj_move_to_owner_x52(struct ActorObj *obj);
void obj_move_to_owner_x32_slot(struct ActorObj *obj);
void obj_wait_index_action7(struct ActorObj *obj);
void obj_wait_index_action3_pose(struct ActorObj *obj);
void move_states_obj_timer_action8(struct ActorObj *obj);
void obj_pose_active_action4(struct ActorObj *obj);
void obj_screen_cull_step(struct ActorObj *obj);
void obj_drop_land_stop(struct ActorObj *obj);
void obj_drop_clamp_to_limit(struct ActorObj *obj);

/* Waits for the object at index 0: plays animation 5, sets slot 0x84 to -1, and after a 0x20-frame timer
   moves on to obj_wait_then_move_screen. */
void obj_wait_index_then_slot84(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        set_slot_value(0x84, -1);
        obj->timer = 0x20;
        obj->state = obj_wait_then_move_screen;
    }
}

/* Once obj's index is 0, releases obj's data and then calls on_arrive(obj). */
void obj_wait_index_release_data(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        release_object_data(obj->data);
        on_arrive(obj);
    }
}

/* Step: switches the object to obj_random_move_start, which starts a random move; returns 1 (step done). */
u32 sprite_state_step_b(struct ActorObj *obj)
{
    obj->state = obj_random_move_start;
    return 1;
}

/* Counts the timer down; when it runs out, starts a sway around the base position along the line to
 * the owner's target: the phase (dx) runs from +0x200 down to -0x200 by a step (dy) that gets smaller
 * the farther away the owner's target is (about 2 + distance / 0x80 frames). */
void obj_timer_compute_step(struct ActorObj *obj)
{
    struct ActorPart *ownerData;
    s32 quarterX;
    s32 quarterY;
    s32 quarterH;
    s32 quarterDist;
    s32 span;

    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetH = obj->baseH;
        ownerData = obj->owner->data;
        quarterX = (ownerData->targetX - obj->baseX) / 4;
        quarterY = (ownerData->targetY - obj->baseY) / 4;
        quarterH = (ownerData->targetH - obj->baseH) / 4;
        /* gMathRoutines starts with the integer square root */
        quarterDist = ((s32 (*)(s32))gMathRoutines)(quarterX * quarterX + quarterY * quarterY + quarterH * quarterH);
        span = (quarterDist << 3) + (obj->dx = 0x200);
        /* rounded -0x40000 / span */
        obj->dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((span >> 1) - 0x40000, span);
        obj->savedState = actor_return_to_base_steps;
        sprite_set_action(obj, 5, 0, 0);
        obj->state = move_states_obj_move_toward_target;
    }
}

/* The sway obj_timer_compute_step starts: advances the offset (dx) by its step (dy) and places
 * the object that far from its base position along the line to the owner's target (8.8 units);
 * once the offset has run down to -0x200, plays action 6 and hands over to
 * obj_pose_active_release_move. */
void move_states_obj_move_toward_target(struct ActorObj *obj)
{
    s16 x;
    s16 y;
    s16 h;
    struct ActorPart *ownerData;
    s16 *offset = &obj->dx;

    *offset = *offset + obj->dy;
    move_step(&x, &y, &h, (ownerData = obj->owner->data)->targetX - obj->targetX, ownerData->targetY - obj->targetY, obj->owner->data->targetH - obj->targetH, *offset);
    obj->posX = obj->baseX + x;
    obj->posY = obj->baseY + y;
    obj->posH = obj->baseH + h;
    if (*offset <= -0x200)
    {
        sprite_set_action(obj, 6, 0, 0);
        ((struct ActorPoseFlagBits *)&obj->pose->flags)->mode = 1;
        obj->state = obj_pose_active_release_move;
    }
}

/*
 * When the pose has flag 0x08, the object attaches to its owner's part: it joins the default
 * list, unlinks the part when its handler runs, takes the owner part's target position and
 * raises flags bit 0x20. Then it starts motion at speed 0x200 with action 9, plays slot 0x81,
 * waits 2 frames and moves to obj_wait_index_then_release_move.
 */
void obj_pose_active_attach_unlink(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        struct ActorPart *ownerPart;
        u8 *flags;

        obj_list_push_default(obj);
        obj->handler58 = (void (*)(struct ActorObj *))obj_unlink_part;
        obj->targetX = (ownerPart = obj->owner->data)->targetX;
        obj->targetY = ownerPart->targetY;
        obj->targetH = ownerPart->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 9, 0, 0);
        set_slot_value(0x81, -1);
        obj->timer = 2;
        obj->state = obj_wait_index_then_release_move;
    }
}

/* Object 0 of its group waits on its timer. When the timer runs out it leaves the object list, stops
 * song 0x81 and starts a move to its owner's target, 52 px to the right (0x3400, 8.8 units), with
 * flags bit 5 set. Then it goes to obj_wait_index_go_idle. */
void obj_wait_index_then_release_move(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        struct ActorPart *ownerData;
        u8 *flags;

        obj->timer--;
        if ((s16)obj->timer < 0)
        {
            obj_list_remove(obj);
            sound_stop_song(0x81);
            obj->targetX = (ownerData = obj->owner->data)->targetX + 0x3400;
            obj->targetY = ownerData->targetY;
            obj->targetH = ownerData->targetH;
            flags = &obj->flags;
            *flags |= 0x20;
            obj->motionSpeed = 0x600;
            obj->motionStart = index;
            start_motion(obj);
            sprite_set_action(obj, 2, 0, 0);
            obj->state = obj_wait_index_go_idle;
        }
    }
}

/* State handler: once the object's index has reached zero, it goes back to wait_for_index (idle).
   Does nothing while the index is set. */
void obj_wait_index_go_idle(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        obj->state = wait_for_index;
    }
}

/* Runs partner_link_update for the object and then stops song 0x81; returns the link result. */
u32 obj_unlink_part(struct ActorObj *obj, u32 partner, u32 mode)
{
    u32 result = partner_link_update(obj, partner, mode);
    sound_stop_song(0x81);
    return result;
}

// Releases an object whose pose has flag 8 set: takes it off the active list, moves it
// to its part's target position, marks it (flags bit 5), gives it the 0x600 motion speed
// and switches it to the pose-update wait state.
void obj_pose_active_release_move(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        struct ActorPart *part;
        u8 *flags;

        obj_list_remove(obj);
        obj->targetX = (part = obj->data)->targetX;
        obj->targetY = part->targetY;
        obj->targetH = part->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x600;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_wait_index_pose_update;
    }
}

/* Sets the actor's horizontal speed to -100 (0xFF9C) and hands it to move_states_obj_move_toward_target, which walks it back to its base. */
void actor_return_to_base_steps(struct ActorObj *obj)
{
    obj->dx = 0xFF9C;
    obj->state = move_states_obj_move_toward_target;
}

/* Step: switches the object to obj_wait_free_then_move_d, which waits until it is free and then moves; returns 1 (step done). */
u32 sprite_state_chain_c(struct ActorObj *obj)
{
    obj->state = obj_wait_free_then_move_d;
    return 1;
}

/* Step: switches the object to obj_wait_free_then_cd90, which waits until no state is busy before
 * it moves to the owner's x32 slot. Returns 1. */
u32 sub_080DCCA8(struct ActorObj *obj)
{
    obj->state = obj_wait_free_then_cd90;
    return 1;
}

/* Coin flip between two wait-until-free states: obj_wait_free_then_cd90 and obj_wait_free_then_move_d.
 * Always returns 1. */
u32 sprite_state_random_chain_b(struct ActorObj *obj)
{
    u32 seed = mt19937_next();

    if (rand_below(1, seed) != 0)
    {
        obj->state = obj_wait_free_then_cd90;
    }
    else
    {
        obj->state = obj_wait_free_then_move_d;
    }
    return 1;
}

/* Waits until the world is free (is_state_busy() is 0), then moves the object onto its owner (obj_move_to_owner_x52). */
void obj_wait_free_then_move_d(struct ActorObj *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = obj_move_to_owner_x52;
    }
}

/* Waits until the object's index reaches 0, then runs its on_arrive handler. */
void obj_wait_index_pose_update(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        on_arrive(obj);
    }
}

/* Waits until no state is busy (is_state_busy() == 0), then moves the object on to obj_move_to_owner_x32_slot. */
void obj_wait_free_then_cd90(struct ActorObj *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = obj_move_to_owner_x32_slot;
    }
}

/* Starts a motion that takes the object to the owner's target point, offset 0x3400 in x (the owner's
   data holds the target), at speed 0x400 and with the flags' bit 5 set; afterwards the object waits in
   obj_wait_index_action7. */
void obj_move_to_owner_x52(struct ActorObj *obj)
{
    struct ActorPart *ownerData;
    u8 *flags;

    obj->targetX = (ownerData = obj->owner->data)->targetX + 0x3400;
    obj->targetY = ownerData->targetY;
    obj->targetH = ownerData->targetH;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion(obj);
    obj->state = obj_wait_index_action7;
}

/* Starts the object moving to a point 0x2000 right of its owner's part target (the owner's slot 0x81
 * is cleared here), then switches to obj_wait_index_action3_pose. */
void obj_move_to_owner_x32_slot(struct ActorObj *obj)
{
    struct ActorPart *ownerPart;
    u8 *flags;

    obj->targetX = (ownerPart = obj->owner->data)->targetX + 0x2000;
    obj->targetY = ownerPart->targetY;
    obj->targetH = ownerPart->targetH;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion(obj);
    set_slot_value(0x81, -1);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = obj_wait_index_action3_pose;
}

/* Waits while the object's index is not 0. Once it is 0: plays action 7, sets a 0x20-frame timer and
 * moves on to move_states_obj_timer_action8. */
void obj_wait_index_action7(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->timer = 0x20;
        obj->state = move_states_obj_timer_action8;
    }
}

/* Waiting for index 0: switch the sprite to action 3, set the pose's mode to 1,
 * queue the object on the default list and move on to obj_pose_active_action4. */
void obj_wait_index_action3_pose(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        ((struct ActorPoseFlagBits *)&obj->pose->flags)->mode = 1;
        obj_list_push_default(obj);
        obj->state = obj_pose_active_action4;
    }
}

/* Counts the wait timer down; when it runs out, plays sprite action 8 and moves
   on to obj_pose_active_attach_unlink. */
void move_states_obj_timer_action8(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = obj_pose_active_attach_unlink;
    }
}

/* While the pose's timed flag (0x8) is set, plays action 4, queues sound 0x62 through
   set_slot_value, sets the timer to 32 and moves on to obj_timer_compute_step. */
void obj_pose_active_action4(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 4, 0, 0);
        set_slot_value(0x62, -1);
        obj->timer = 0x20;
        obj->state = obj_timer_compute_step;
    }
}

/* Moves the object one step: its offset from its base grows 4 px a frame, to the left when the pose is mirrored
 * (byte11 bit 6, 0x40), to the right otherwise. Once it is 16 px past the left edge of the screen it is released. */
void obj_screen_cull_step(struct ActorObj *obj)
{
    s32 screen[3];

    obj->dx += 4;
    if (obj->pose->byte11 & 0x40)
    {
        obj->posX = obj->baseX - obj->dx;
    }
    else
    {
        obj->posX = obj->baseX + obj->dx;
    }
    screen[0] = obj->posX / 0x100;
    screen[1] = obj->posY / 0x100;
    screen[2] = obj->posH / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    if (screen[0] <= -0x10)
    {
        obj_release(obj);
    }
}

/* Drops the object towards its base point: the x/y offsets lose 3/256 each frame, the height
   offset moves by dhStep. Once it is down to the base height it fires its aimed shot pair
   (obj_spawn_aimed_child_pair), takes action 0xC and keeps falling to the ground in
   obj_drop_clamp_to_limit. */
void obj_drop_land_stop(struct ActorObj *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->dh <= 0)
    {
        obj_spawn_aimed_child_pair(obj);
        obj->childValue = 0;
        sprite_set_action(obj, 0xC, 0, 0);
        ((struct ActorPoseFlagBits *)&obj->pose->flags)->mode = 1;
        obj->state = obj_drop_clamp_to_limit;
    }
}

/* One frame of a falling object: damps its x and y speed by 0xFD/256, adds the gravity step to
 * its drop speed, moves it, and when it reaches the ground height, stops it there and plays
 * its arrival action. */
void obj_drop_clamp_to_limit(struct ActorObj *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->posH <= obj->ground)
    {
        obj->posH = obj->ground;
        sprite_set_action(obj, 0, 0, 0);
        on_arrive(obj);
    }
}
