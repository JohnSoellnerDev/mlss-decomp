#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 byte11; /* POSE_MIRROR: the sprite faces the other way */
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 busy;
};

#define POSE_MIRROR 0x40 /* ActorPose.byte11 bit 6 */

#define SFX_HOP 0x8D       /* set_slot_value id: the obj's hop sound */
#define HOP_DAMPING 0xFD   /* jump_velocity damp: X/Y offsets shrink by 0xFD/0x100 per frame */

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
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
u32 lookup_link_slot(struct ActorObj *obj, u32 a, u32 b);
void release_object_data(struct ActorPart *data);

void obj_link_partner_span_start(struct ActorObj *obj);
void obj_anim3_timer24_then_next(struct ActorObj *obj);
void obj_list_setup_anim7(struct ActorObj *obj);
u32 obj_cb_lookup_link_slot(struct ActorObj *obj, u32 a, u32 b);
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

/* For the first object of a link pair: starts its move 0x2800 to the right of the owner's
   target (same height), at motion speed 0x500, with sprite action 6, and hands over to
   obj_list_setup_anim7. Other objects of the pair are left alone. */
void obj_link_partner_span_start(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        struct ActorPart *data;
        u8 *flags;

        set_slot_value(SFX_HOP, -1);
        obj->targetX = (data = obj->owner->data)->targetX + 0x2800;
        obj->targetY = data->targetY;
        obj->targetH = data->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x500;
        obj->motionStart = index;
        start_motion(obj);
        sprite_set_action(obj, 6, 0, 0);
        obj->state = obj_list_setup_anim7;
    }
}

/* For the first object in its chain (index 0): plays sprite action 3, sets the timer to 24 frames,
   and waits in obj_wait_target_h800_motion until it runs out. */
void obj_anim3_timer24_then_next(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->timer = 0x18;
        obj->state = obj_wait_target_h800_motion;
    }
}

/* Stage 7 of a link pair's first object: sets slot 0x2E to -1, adds the object to the active list,
   installs its three callbacks (two song-0x81 stop wrappers and obj_cb_lookup_link_slot), plays
   sprite action 7 and waits 0x10 frames before obj_target_motion_action8_notify takes over. */
void obj_list_setup_anim7(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        set_slot_value(0x2E, -1);
        obj_list_push_default(obj);
        obj->handler58 = (void (*)(struct ActorObj *))part_unlink_clear_81;
        obj->handler5C = (void (*)(struct ActorObj *))part_lookup_clear_81;
        obj->handler60 = (void (*)(struct ActorObj *))obj_cb_lookup_link_slot;
        sprite_set_action(obj, 7, 0, 0);
        obj->timer = 0x10;
        obj->state = obj_target_motion_action8_notify;
    }
}

/* Stops song 0x81, then looks up the link slot for obj with lookup_link_slot. */
u32 obj_cb_lookup_link_slot(struct ActorObj *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return lookup_link_slot(obj, a, b);
}

/* Stops song 0x81, then looks up the object's part (lookup_part). Used as an object callback. */
u32 part_lookup_clear_81(struct ActorObj *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return lookup_part(obj, a, b);
}

/* Stops song 0x81, then calls partner_link_update(obj, a, b) and returns its result. */
u32 part_unlink_clear_81(struct ActorObj *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return partner_link_update(obj, a, b);
}

/* Starts the obj's hop to 52 pixels right of its owner's part target, landing at that target's
   height (jump_velocity, damping HOP_DAMPING), with the hop sound and sprite action 2; the hop
   itself goes on in obj_settle_step_roll_bounces. */
void obj_begin_part_to_owner_x52(struct ActorObj *obj)
{
    struct ActorPart *ownerData;
    s32 groundH;

    obj->targetX = (ownerData = obj->owner->data)->targetX + 0x3400;
    obj->targetY = ownerData->targetY;
    obj->targetH = (groundH = ownerData->targetH);
    obj->ground = groundH;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                obj->targetY - obj->baseY, groundH - obj->baseH, 0x400, 0x400,
                                HOP_DAMPING, 0);
    set_slot_value(SFX_HOP, -1);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = obj_settle_step_roll_bounces;
}

/* One frame of the obj's hop toward its owner: scales its X/Y offsets by 0xFD/0x100, adds dhStep to
 * its height offset and moves it to base + offsets. Once it falls to the ground it lands there with
 * sprite action 4, picks 0-2 extra hops (spawnLeft), waits 8 frames and goes on in
 * obj_settle_wait_bounce. */
void obj_settle_step_roll_bounces(struct ActorObj *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->dh <= 0 && obj->posH <= obj->ground)
    {
        obj->posH = obj->ground;
        sprite_set_action(obj, 4, 0, 0);
        obj->spawnLeft = rand_below(3, mt19937_next());
        obj->timer = 8;
        obj->state = obj_settle_wait_bounce;
    }
}

/* State after the obj landed: waits out its timer, then hops in place again (obj_begin_settle)
 * while spawnLeft, the random number of extra hops left, lasts. After the last one it rejoins the
 * default object list and hops halfway to its owner's position (jump_velocity with 1/2 the
 * distance, damping 0xFD/0x100 per frame), with sound 0x8D and sprite action 3. */
void obj_settle_wait_bounce(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *ownerData;
        s32 groundH;

        obj->spawnLeft--;
        if (obj->spawnLeft >= 0)
        {
            obj->state = obj_begin_settle;
        }
        else
        {
            obj_list_push_default(obj);
            obj->targetX = (ownerData = obj->owner->data)->targetX;
            obj->targetY = ownerData->targetY;
            obj->targetH = (groundH = ownerData->targetH);
            obj->ground = groundH;
            obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, (obj->targetX - obj->baseX) / 2,
                                        (obj->targetY - obj->baseY) / 2, (groundH - obj->baseH) / 2, 0x800, 0x200,
                                        0xFD, 0);
            set_slot_value(SFX_HOP, -1);
              sprite_set_action(obj, 3, 0, 0);
              obj->state = obj_settle_step_land_then_bce4;
        }
    }
}

/* One frame of the obj's first half-way hop toward its owner: damps its X/Y offsets by 0xFD/0x100,
 * adds dhStep to its height offset and moves it to base + offsets. Once it falls to the ground it
 * lands there with sprite action 4, waits 8 frames and hops the rest of the way in
 * obj_wait_timer_hop_then_bd88. */
void obj_settle_step_land_then_bce4(struct ActorObj *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->dh <= 0 && obj->posH <= obj->ground)
    {
        obj->posH = obj->ground;
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = obj_wait_timer_hop_then_bd88;
    }
}

/* State after the obj landed halfway (obj_settle_step_land_then_bce4): waits out its timer, then
 * hops the rest of the way onto its owner's position (jump_velocity, damping 0xFD/0x100 per
 * frame) with sound 0x8D and sprite action 3, and flies on in obj_settle_step_land_then_be2c. */
void obj_wait_timer_hop_then_bd88(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *ownerData;
        s32 groundH;

        obj->targetX = (ownerData = obj->owner->data)->targetX;
        obj->targetY = ownerData->targetY;
        obj->targetH = (groundH = ownerData->targetH);
        obj->ground = groundH;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                    obj->targetY - obj->baseY, groundH - obj->baseH, 0x800, 0x200, 0xFD, 0);
        set_slot_value(SFX_HOP, -1);
          sprite_set_action(obj, 3, 0, 0);
          obj->state = obj_settle_step_land_then_be2c;
    }
}

/* One frame of the obj's hop onto its owner's position: damps its X/Y offsets by 0xFD/0x100, adds
 * dhStep to its height offset and moves it to base + offsets. Once it falls to the ground it lands
 * there with sprite action 4, waits 16 frames and hops back to its own target point in
 * obj_wait_timer_release_hop_then_bed0. */
void obj_settle_step_land_then_be2c(struct ActorObj *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->dh <= 0 && obj->posH <= obj->ground)
    {
        obj->posH = obj->ground;
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 0x10;
        obj->state = obj_wait_timer_release_hop_then_bed0;
    }
}

/* State after the obj landed on its owner (obj_settle_step_land_then_be2c): waits out its timer,
 * then leaves the object list and hops back to its own target point (its ActorPart's target
 * X/Y/H) with the hop sound and sprite action 2; obj_settle_step_land_arrive flies it there. */
void obj_wait_timer_release_hop_then_bed0(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *part;
        s32 groundH;

        obj_list_remove(obj);
        obj->targetX = (part = obj->data)->targetX;
        obj->targetY = part->targetY;
        obj->targetH = (groundH = part->targetH);
        obj->ground = groundH;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                    obj->targetY - obj->baseY, groundH - obj->baseH, 0x400, 0x400,
                                    HOP_DAMPING, 0);
        set_slot_value(SFX_HOP, -1);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_settle_step_land_arrive;
    }
}

/* One settle step of a bouncing object: damps its horizontal and vertical speed
 * by 0xFD/256, adds the height step, moves it from its base position, and calls
 * on_arrive once it is falling and at or below the ground. */
void obj_settle_step_land_arrive(struct ActorObj *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->dh <= 0 && obj->posH <= obj->ground)
    {
        on_arrive(obj);
    }
}

/* One frame of a settling hop: damps the X/Y offsets by HOP_DAMPING/0x100, steps the height by dhStep and places
   the actor at its base plus the offsets. Once it is back on the ground, it waits 8 frames in obj_settle_wait_bounce. */
void obj_settle_step(struct ActorObj *obj)
{
    obj->dx = obj->dx * HOP_DAMPING / 0x100;
    obj->dy = obj->dy * HOP_DAMPING / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->dh <= 0 && obj->posH <= obj->ground)
    {
        obj->timer = 8;
        obj->state = obj_settle_wait_bounce;
    }
}

// Starts the object settling onto its base point: it hops to the base height on a jump arc
// (damped by HOP_DAMPING), makes the sound 0x8D and plays action 3, then runs obj_settle_step.
void obj_begin_settle(struct ActorObj *obj)
{
    s32 groundH;

    obj->targetX = obj->baseX;
    obj->targetY = obj->baseY;
    obj->targetH = (groundH = obj->baseH);
    obj->ground = groundH;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY, groundH - obj->baseH, 0xC00, 0x200, HOP_DAMPING, 0);
    set_slot_value(SFX_HOP, -1);
    sprite_set_action(obj, 3, 0, 0);
    obj->state = obj_settle_step;
}

/* Part step: switches the object to obj_wait_free_then_ba20, which waits until no state is busy and
 * then moves it on to obj_begin_part_to_owner_x52. Returns 1. */
u32 part_step_obj_wait_free_then_ba20(struct ActorObj *obj)
{
    obj->state = obj_wait_free_then_ba20;
    return 1;
}

/* Waits until no state is busy (is_state_busy is 0), then moves the object on to obj_begin_part_to_owner_x52. */
void obj_wait_free_then_ba20(struct ActorObj *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = obj_begin_part_to_owner_x52;
    }
}

/* Wait state: counts the timer down, and when it runs out takes the owner's part target (offset 0x2C00
 * in X), sets the object moving at speed 0x400 and switches to obj_wait_index_action3_timer. */
void obj_wait_then_follow_owner(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *ownerPart;
        u8 *flags;

        obj->targetX = (ownerPart = obj->owner->data)->targetX + 0x2C00;
        obj->targetY = ownerPart->targetY;
        obj->targetH = ownerPart->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_wait_index_action3_timer;
    }
}

/* Counts the wait timer down. When it runs out, the actor joins the default list, takes its owner's
 * target position, sets flag 0x20, and moves at its own speed param (param9C, in 8.8 fixed point)
 * for 8 frames before the next state. */
void obj_wait_then_follow_owner_speed(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *data;
        u8 *flags;

        obj_list_push_default(obj);
        obj->targetX = (data = obj->owner->data)->targetX;
        obj->targetY = data->targetY;
        obj->targetH = data->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = obj->param9C << 8;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = obj_wait_index_then_move_to_data;
    }
}

/* Waits while the object is index 0, counting its timer down. When the timer runs out it leaves the object
   list, moves to its data's target position, starts the 0x600 motion with flag 0x20 set, plays action 5
   and waits for the 0x11A release (obj_wait_index_release_11a). */
void obj_wait_index_then_move_to_data(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        struct ActorPart *data;
        u8 *flags;

        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            obj_list_remove(obj);
            obj->targetX = (data = obj->data)->targetX;
            obj->targetY = data->targetY;
            obj->targetH = data->targetH;
            flags = &obj->flags;
            *flags |= 0x20;
            obj->motionSpeed = 0x600;
            obj->motionStart = index;
            start_motion(obj);
            sprite_set_action(obj, 5, 0, 0);
            obj->state = obj_wait_index_release_11a;
        }
    }
}

/* State: each frame shrink the horizontal offset from the base point by 0xFD/0x100 and add dhStep
 * to the height offset. On reaching the ground: snap to it, play action 2, flip the sprite, start
 * sound 0x11A (play_song_at_volume, keeping the volume), and wait 32 frames in obj_wait_then_move_to_edge. */
void obj_drop_until_ground(struct ActorObj *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posH = obj->baseH + obj->dh;
    if (obj->posH <= obj->ground)
    {
        struct ActorPose *pose;
        s32 attr;
        s32 mirror;
        s32 rest;

        obj->posH = obj->ground;
        sprite_set_action(obj, 2, 0, 0);
        /* toggle POSE_MIRROR */
        pose = obj->pose;
        attr = pose->byte11;
        mirror = ((u32)attr << 25) >> 31;
        mirror = mirror ^ 1;
        mirror = mirror << 6;
        rest = ~POSE_MIRROR & attr;
        rest = rest | mirror;
        pose->byte11 = rest;
        set_slot_value(0x11A, -1);
        obj->timer = 32;
        obj->state = obj_wait_then_move_to_edge;
    }
}

// Counts the timer down; when it runs out the object takes its target from the owner's data,
// fixes targetX at 0x11000, flags itself, starts a motion at the speed in paramA4 and moves
// on to obj_wait_then_place_at_owner with the timer at 0x14.
void obj_wait_then_move_to_edge(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *ownerData;
        u8 *flags;

        obj->targetX = (ownerData = obj->owner->data)->targetX + (obj->param9C << 8);
        obj->targetY = ownerData->targetY;
        obj->targetH = ownerData->targetH;
        obj->targetX = 0x11000;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = obj->paramA4 << 8;
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 0x14;
        obj->state = obj_wait_then_place_at_owner;
    }
}

/* State: once the move to the edge has ended (index 0) and 20 more frames have passed, joins the
 * object list (handler obj_await_part), reappears paramA0 px right of the owner's target point and
 * walks (action 4) to 4 px right of it at speed paramA4, then goes on with obj_setup_move_to_data. */
void obj_wait_then_place_at_owner(struct ActorObj *obj)
{
    s32 moving = obj->index;

    if (moving == 0)
    {
        struct ActorPart *data;
        u8 *flags;
        s32 startX;
        s32 startY;
        s32 startH;

        obj->timer--;
        if ((s16)obj->timer < 0)
        {
            obj_list_push_default(obj);
            obj->handler5C = (void (*)(struct ActorObj *))obj_await_part;
            data = obj->owner->data;
            startX = data->targetX + (obj->paramA0 << 8);
            obj->baseX = startX;
            obj->posX = startX;
            startY = data->targetY;
            obj->baseY = startY;
            obj->posY = startY;
            startH = data->targetH;
            obj->baseH = startH;
            obj->posH = startH;
            obj->targetX = data->targetX + 0x400;
            obj->targetY = data->targetY;
            obj->targetH = data->targetH;
            flags = &obj->flags;
            *flags |= 0x20; /* moving */
            obj->motionSpeed = obj->paramA4 << 8;
            obj->motionStart = moving;
            start_motion(obj);
            sprite_set_action(obj, 4, 0, 0);
            obj->state = obj_setup_move_to_data;
        }
    }
}

/* State: once the object has finished its move (motion index 0), takes it off the object list,
   sends it to its data part's target point as an absolute move at speed 0x400, plays action 2 and
   hands over to obj_wait_index_pose_toggle. */
void obj_setup_move_to_data(struct ActorObj *obj)
{
    s32 motion = obj->index;

    if (motion == 0)
    {
        struct ActorPart *part;
        u8 *flags;

        obj_list_remove(obj);
        obj->targetX = (part = obj->data)->targetX;
        obj->targetY = part->targetY;
        obj->targetH = part->targetH;
        flags = &obj->flags;
        *flags |= 0x20; /* absolute target */
        obj->motionSpeed = 0x400;
        obj->motionStart = motion;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_wait_index_pose_toggle;
    }
}

/* Looks up part (a, b) for obj. Saves obj's current state; if the lookup finds nothing (result 0), parks obj in obj_await_part_done until its pose is no longer busy. Returns the lookup result. */
u32 obj_await_part(struct ActorObj *obj, u32 a, u32 b)
{
    u32 result;

    obj->savedState = obj->state;
    result = lookup_part(obj, a, b);
    if (result == 0)
    {
        obj->state = obj_await_part_done;
    }
    return result;
}

/* Waits until the pose is no longer busy, then plays sprite action 2 and resumes the state the object
 * had before it started waiting (savedState). */
void obj_await_part_done(struct ActorObj *obj)
{
    if (obj->pose->busy == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj->savedState;
    }
}

/* Once the actor is first in its index slot, stops song 0x11A and hands the actor to on_arrive.
 * Other actors do nothing. */
void obj_wait_index_release_11a(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x11A);
        on_arrive(obj);
    }
}

/* Waiting state for the first object of a link pair: plays sprite action 3, arms the timer with
   paramA0 frames, then moves to obj_wait_then_follow_owner_speed. Other objects are left alone. */
void obj_wait_index_action3_timer(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->timer = obj->paramA0;
        obj->state = obj_wait_then_follow_owner_speed;
    }
}

/* Entry step: moves the actor into obj_wait_free_then_begin_drop, which waits until the state is free and then starts the drop. */
u32 sprite_state_chain_a(struct ActorObj *obj)
{
    obj->state = obj_wait_free_then_begin_drop;
    return 1;
}

/* Part step: switches the object to obj_wait_free_then_action2_slot, which waits until the object is not busy before it moves on. Returns 1 (step done). */
u32 sprite_state_chain_b(struct ActorObj *obj)
{
    obj->state = obj_wait_free_then_action2_slot;
    return 1;
}

/* Random follow-up to a sprite state: sets obj's next state to one of two waits (action 2 in a free
 * slot, or begin drop), chosen by a random draw. */
u32 sprite_state_random_chain_a(struct ActorObj *obj)
{
    u32 rnd = mt19937_next();

    if (rand_below(1, rnd) != 0)
    {
        obj->state = obj_wait_free_then_action2_slot;
    }
    else
    {
        obj->state = obj_wait_free_then_begin_drop;
    }
    return 1;
}

/* Waits for motion index 0, then stops song 0x11A and sets POSE_MIRROR to the inverse of bit 7 of the pose's
 * byte11 (mirrored while bit 7 is clear), and hands over to on_arrive. */
void obj_wait_index_pose_toggle(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        struct ActorPose *pose;
        s32 flags;
        s32 mirrorBit;
        s32 newFlags;

        sound_stop_song(0x11A);
        pose = obj->pose;
        flags = pose->byte11;
        mirrorBit = ((u32)flags << 25) >> 31;
        mirrorBit = mirrorBit ^ 1;
        mirrorBit = mirrorBit << 6;
        newFlags = ~POSE_MIRROR & flags;
        newFlags = newFlags | mirrorBit;
        pose->byte11 = newFlags;
        on_arrive(obj);
    }
}

/* Waits until no state is busy (is_state_busy() == 0), then moves the object on to obj_begin_drop. */
void obj_wait_free_then_begin_drop(struct ActorObj *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = obj_begin_drop;
    }
}

/* Waits until no state is busy (is_state_busy is 0), then moves the object on to obj_action2_slot_then_wait. */
void obj_wait_free_then_action2_slot(struct ActorObj *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = obj_action2_slot_then_wait;
    }
}

/* Starts a drop onto the target's ground height: records that height, computes the fall
 * (jump_velocity with no X/Y travel, air time 0x1400, gravity 0x4CC, HOP_DAMPING), plays the
 * slot 0x30 effect, then hands over to obj_drop_until_ground. */
void obj_begin_drop(struct ActorObj *obj)
{
    s32 ground_h;

    obj->ground = (ground_h = obj->data->targetH);
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, ground_h - obj->baseH, 0x1400, 0x4CC, HOP_DAMPING, 0);
    set_slot_value(0x30, -1);
    obj->state = obj_drop_until_ground;
}

/* Starts the actor's action 2 with sound 0x11A (slot value -1), then waits 0x30 frames in
 * obj_wait_then_follow_owner. */
void obj_action2_slot_then_wait(struct ActorObj *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    set_slot_value(0x11A, -1);
    obj->timer = 0x30;
    obj->state = obj_wait_then_follow_owner;
}
