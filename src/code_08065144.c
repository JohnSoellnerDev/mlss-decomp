#include "global.h"

struct ActorPose
{
    u8 filler0[0x0C];
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags;
};

struct Flags79Bits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 high : 2;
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
u32 is_state_busy(struct ActorObj *obj);
void start_motion(struct ActorObj *obj);
void sound_stop_song(u32 song);
void wait_for_index(struct ActorObj *obj);
extern u32 gUnk_03000E18;
extern s32 gUnk_03000E60;
extern s32 gUnk_03000E64;
u32 poll_spline_path(u32 buf, s32 *x, s32 *h);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void heap_free_b(u32 ptr);
void obj_timer_start_motion(struct ActorObj *obj);
void obj_move_step_d(struct ActorObj *obj);
void obj_glide_step_finish(struct ActorObj *obj);
void obj_wait_flag_then_cull(struct ActorObj *obj);
void parts_obj_pose_active_idle(struct ActorObj *obj);
void parts_obj_wait_ready_action2(struct ActorObj *obj);
void obj_active_place_then_wait(struct ActorObj *obj);
void parts_obj_spawn_child_b(struct ActorObj *obj);
void obj_timer_spawn_child_a(struct ActorObj *obj);

/* Moves the object along its spline path: while poll_spline_path has a point (gUnk_03000E60/E64), takes it as the
   object's position and offsets the camera-relative position; when the path is done, frees its record (gUnk_03000E18)
   and switches the object to its timer motion. */
void obj_poll_buffer_or_free(struct ActorObj *obj)
{
    s32 pos[3];

    obj->pose->unkC += 0x1000;
    if ((u8)poll_spline_path(gUnk_03000E18, &gUnk_03000E60, &gUnk_03000E64) == 1)
    {
        obj->posX = gUnk_03000E60;
        obj->posH = gUnk_03000E64;
        pos[0] = obj->posX / 0x100;
        pos[1] = obj->posY / 0x100;
        pos[2] = obj->posH / 0x100 + 0x20;
        offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
    }
    else
    {
        heap_free_b(gUnk_03000E18);
        obj->timer = 0;
        obj->state = obj_timer_start_motion;
    }
}

/* Each frame advances the pose's unkC by 0x1000 and counts obj->timer down. When it runs out, the
 * object moves to its part's target at speed 0x900 from 0, sets flags79 bit 5 and moves on to
 * obj_wait_flag_then_cull. */
void obj_timer_start_motion(struct ActorObj *obj)
{
    s32 remaining;

    obj->pose->unkC += 0x1000;
    remaining = obj->timer;
    remaining--;
    obj->timer = remaining;
    if ((remaining << 16) <= 0)
    {
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetH = obj->part->targetH;
        ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
        obj->motionSpeed = 0x900;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = obj_wait_flag_then_cull;
    }
}

/*
 * Spinning object (pose->unkC turns 0x1000 a frame) that waits while it is below 8 px of height
 * and its timer runs; then it slides with x speed param9C (subtracted from posX), keeping posY on
 * the line through (targetX, targetY) with slope dy / dx. Above 8 px it rises or falls by
 * paramA0 under gravity 0x2C. Within 0x5E px of the owner's part target it brakes and turns back
 * (speed down 0x19 a frame, to -0x280 at most). Once it passes targetX, its part's unkB4 is set
 * and the object is released. (24.8 fixed point.)
 */
void obj_wait_then_slide_and_finish(struct ActorObj *obj)
{
    obj->pose->unkC += 0x1000;
    if (obj->posH <= 0x7FF && *(s16 *)&obj->timer != 0)
    {
        obj->timer--;
    }
    else
    {
        obj->posX -= obj->param9C;
        obj->posY = (obj->dy * ((obj->posX - obj->targetX) << 8)) / (obj->dx << 8) + obj->targetY;
        if (obj->posH > 0x800)
        {
            obj->posH += obj->paramA0;
            obj->paramA0 -= 0x2C;
        }
        if (obj->posX - obj->owner->part->targetX <= 0x5DFF)
        {
            obj->param9C -= 0x19;
        }
        if (obj->param9C < -0x280)
        {
            obj->param9C = -0x280;
        }
        if (obj->posX > obj->targetX)
        {
            obj->part->unkB4 = 1;
            obj_release(obj);
        }
    }
}

/* Spinning object (pose->unkC turns 0x1000 a frame) sliding left with x speed param9C, keeping
   posY on the line through (targetX, targetY) with slope dy / dx and sinking 0xE6 a frame down to
   8 px. Within 0x5E px of the owner's part target it brakes (speed down 0x11 a frame). At 64 px
   from the left it gets a y speed paramA0 of 0x60 towards y = 0x68 px and turns back in
   obj_move_step_d. (24.8 fixed point.) */
void obj_move_step_c(struct ActorObj *obj)
{
    s32 x;

    obj->pose->unkC += 0x1000;
    x = obj->posX - obj->param9C;
    obj->posX = x;
    obj->posY = (obj->dy * ((x - obj->targetX) << 8)) / (obj->dx << 8) + obj->targetY;
    x -= obj->owner->part->targetX;
    if (x <= 0x5DFF)
    {
        obj->param9C -= 0x11;
    }
    if (obj->posH > 0x800)
    {
        obj->posH -= 0xE6;
    }
    if (obj->posX <= 0x3FFF)
    {
        if (obj->posY > 0x6800)
        {
            obj->paramA0 = -0x60;
        }
        else
        {
            obj->paramA0 = 0x60;
        }
        obj->state = obj_move_step_d;
    }
}

/* One frame of the glide's last leg: turns the pose's angle (unkC), moves the actor by its horizontal speed
 * (param9C, slowing by 0x11 a frame) and its vertical speed (paramA0). Once posX passes 0x4000 it sets dx/dy to
 * the per-step fraction of the path from the base to the target and hands over to obj_glide_step_finish. */
void obj_move_step_d(struct ActorObj *obj)
{
    obj->pose->unkC += 0x1000;
    obj->posX -= obj->param9C;
    obj->param9C -= 0x11;
    obj->posY += obj->paramA0;
    if (obj->posX > 0x4000)
    {
        obj->dx = (obj->targetX - obj->baseX) / 0x100;
        obj->dy = (obj->targetY - obj->baseY) / 0x100;
        obj->state = obj_glide_step_finish;
    }
}

/* One glide frame of the final stretch of a flight: spins the pose (unkC += 0x1000), moves the object
 * left by param9C, which shrinks by 0x11 each frame, and puts its y on the line through the target
 * (slope dy/dx). It rises 0xE6 a frame while it is at or below 0xFFF. Once it is past the target's
 * x, the part is marked done (unkB4 = 1) and the object is released. */
void obj_glide_step_finish(struct ActorObj *obj)
{
    obj->pose->unkC += 0x1000;
    obj->posX -= obj->param9C;
    obj->posY = (obj->dy * ((obj->posX - obj->targetX) << 8)) / (obj->dx << 8) + obj->targetY;
    obj->param9C -= 0x11;
    if (obj->posH <= 0xFFF)
    {
        obj->posH += 0xE6;
    }
    if (obj->posX > obj->targetX)
    {
        obj->part->unkB4 = 1;
        obj_release(obj);
    }
}

/* Advances the pose's 16-bit angle by 0x1000 each frame. The index-zero object marks its part as done (unkB4 = 1) and is released. */
void obj_wait_flag_then_cull(struct ActorObj *obj)
{
    obj->pose->unkC += 0x1000;
    if (obj->index == 0)
    {
        obj->part->unkB4 = 1;
        obj_release(obj);
    }
}

/* Counts down obj->timer while the actor waits. On the last frame (timer 1) it stops song 0x117 and
 * starts the leave action (7, or 0xB when paramA0 is set); before that it plays the waiting action (8,
 * or 0xC when paramA0 is set). Then the state moves on to parts_obj_pose_active_idle. */
void obj_wait_then_state_5619(struct ActorObj *obj)
{
    s16 frames = *(s16 *)&obj->timer;

    if (frames != 0)
    {
        if (frames == 1)
        {
            if (obj->paramA0 == 0)
            {
                sound_stop_song(0x117);
                sprite_set_action(obj, 7, 0, 0);
            }
            else
            {
                sound_stop_song(0x117);
                sprite_set_action(obj, 0xB, 0, 0);
            }
        }
        else
        {
            if (obj->paramA0 == 0)
            {
                sprite_set_action(obj, 8, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 0xC, 0, 0);
            }
        }
        obj->state = parts_obj_pose_active_idle;
    }
}

/* State: once the pose's animation has ended (flag 8), starts action 5, or action 9 when paramA0 is
 * set, then goes on to parts_obj_spawn_child_b. */
void obj_pose_active_action5_or_9(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        if (obj->paramA0 == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 9, 0, 0);
        }
        obj->state = parts_obj_spawn_child_b;
    }
}

u32 obj_check_flag_a0_zero(struct ActorObj *obj)
{
    /* Clear paramA0, then record whether the owner's part has no slot (-1) in
       param9C, and move the object on to parts_obj_wait_ready_action2. Returns 1. */
    obj->paramA0 = 0;
    if (obj->owner->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = parts_obj_wait_ready_action2;
    return 1;
}

/* Sets paramA0 to 1 and param9C to 0 when the owner part has no link slot (slot == -1), otherwise
 * to 1; then waits in parts_obj_wait_ready_action2. Always returns 1. */
u32 obj_check_flag_a0_one(struct ActorObj *obj)
{
    obj->paramA0 = 1;
    if (obj->owner->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = parts_obj_wait_ready_action2;
    return 1;
}

/* While the object's pose has flag 8 set, plays sprite action 0 and moves it to wait_for_index. */
void parts_obj_pose_active_idle(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Once the world is free (is_state_busy() is 0), plays sprite action 2 and moves on to obj_active_place_then_wait. */
void parts_obj_wait_ready_action2(struct ActorObj *obj)
{
    if (is_state_busy(obj) == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_active_place_then_wait;
    }
}

/* State: once obj's animation ends (pose flag 8), starts action 3, spawns effect 0xEDB where obj is
 * and effect 0xEEA 0x30 px right of its owner's part target (0x48 px above obj), sets the timer to
 * 0x4A, plays sound 0x10C and goes on to obj_timer_spawn_child_a. */
void obj_pose_active_place_sprite_a(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0xEDB, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->timer = 0x4A;
        effect_spawn_at(0xEEA, obj->owner->part->targetX / 0x100 + 0x30, obj->owner->part->targetY / 0x100,
                        obj->baseH / 0x100 + 0x48, obj);
        obj->timer = 0x4A;
        set_slot_value(0x10C, -1); /* plays sound 0x10C */
        obj->state = obj_timer_spawn_child_a;
    }
}
