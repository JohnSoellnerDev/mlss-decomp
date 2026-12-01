#include "global.h"

/* ActorPose.flags bit: the current animation has finished. */
#define POSE_FLAG_ANIM_DONE 0x08

struct ActorPose
{
    u8 filler0[0x04];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x0C - 0x08];
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags;
};

struct ActorPart
{
    u8 filler0[0xB4];
    u8 flagB4;
    u8 fillerB5[0xBA - 0xB5];
    s16 valueBA;
    u8 fillerBC[0xD8 - 0xBC];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler1[0xEC - 0xE4];
    s16 slot;
    u8 filler2[0xF6 - 0xEE];
    s16 cursorX;
    s16 cursorY;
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
    s32 (*handler58)(struct ActorObj *, u32);
    s32 (*handler5C)(struct ActorObj *, u32, u32);
    s32 (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*callback)(struct ActorObj *);
    s32 link;
    u8 filler70[0x77 - 0x70];
    u8 flags77;
    u8 filler78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x9C - 0x90];
    s32 timer;
    s32 paramA0;
    s32 paramA4;
    s32 paramA8;
    s16 wait;
    s16 phase;
    s16 linkB0;
    u16 linkB2;
};

struct ActorFlags79
{
    u8 bit0 : 1;
    u8 unk1 : 4;
    u8 bit5 : 1;
    u8 unk6 : 2;
};

struct ActorFlags77
{
    u8 unk0 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 unk7 : 1;
};

struct ActorCand
{
    u8 filler0[0x08];
    struct ActorObj obj;
};

struct ActorCands
{
    u8 filler0[0x58];
    u32 actors[6];
    struct ActorCand *cand70;
    struct ActorCand *cand74;
    u8 filler78[0x24C - 0x78];
    u32 item;
};

extern struct ActorCands *gWorld;

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
u32 partner_link_update(struct ActorObj *obj, u32 partner, u32 mode);
void start_motion(struct ActorObj *obj);
void effect_spawn_at(u32 effect, s32 x, s32 y, s32 h, struct ActorObj *owner);
u32 lookup_part(struct ActorObj *obj, u32 a, u32 b);
u32 lookup_link_slot(struct ActorObj *obj);
void obj_list_remove(struct ActorObj *obj);
void add_obj_target_offset(u32 item, s32 a, s32 b);
void set_obj_target(u32 item, s32 a, s32 b);
void on_arrive(struct ActorObj *obj);
void obj_list_push_default(struct ActorObj *obj);
s32 lookup_part_then_wait(struct ActorObj *obj, u32 a, u32 b);
s32 unlink_then_move_end(struct ActorObj *obj, u32 partner);
void drift_then_wait_index(struct ActorObj *obj);
void drift_back_then_index(struct ActorObj *obj);
void stop_when_pose_active_c(struct ActorObj *obj);
void stop_when_pose_active_b(struct ActorObj *obj);
void child_gone_place_notify(struct ActorObj *obj);
void pose_action5_prep_then_effect(struct ActorObj *obj);
void phase_wait_idle(struct ActorObj *obj);
s32 lookup_part_b_then_prep(struct ActorObj *obj);
void keep_index_then_wait(struct ActorObj *obj);
s32 unlink_then_step_64c8(struct ActorObj *obj, u32 partner);
void place_then_start_move(struct ActorObj *obj);
void pose_action7_place_then_move(struct ActorObj *obj);
void loop_targets_then_move(struct ActorObj *obj);
void action_move_speed300_then_wait(struct ActorObj *obj);
void move_speed280_then_wait(struct ActorObj *obj);
void menu_cursor_place_step(struct ActorObj *obj);
void effect_timer_step(struct ActorObj *obj);
void pose_start_move_then_wait(struct ActorObj *obj);

/* State: once obj's animation ends (pose flag 8), lifts it 12 px (posH += 0xC00), starts action 0xB
 * and sound 0x8C (stopped again in drift_then_wait_index), and starts a move at speed 0x380 to its
 * owner's part target, 12 px up (flags79 bit 5 set). Then pushes obj on the object list with the
 * handlers unlink_then_move_end / lookup_part_then_wait, clears timer (the pose value
 * drift_then_wait_index raises), waits 10 frames before its first trail effect and goes on to
 * drift_then_wait_index. */
void place_then_start_move(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        obj->posH += 0xC00;
        sprite_set_action(obj, 0xB, 0, 0);
        set_slot_value(0x8C, -1); /* plays sound 0x8C */
        obj->targetX = obj->owner->part->targetX;
        obj->targetY = obj->owner->part->targetY;
        obj->targetH = obj->owner->part->targetH + 0xC00;
        ((struct ActorFlags79 *)&obj->flags79)->bit5 = 1;
        obj->motionSpeed = 0x380;
        obj->motionStart = 0;
        start_motion(obj);
        obj_list_push_default(obj);
        obj->handler58 = unlink_then_move_end;
        obj->handler5C = lookup_part_then_wait;
        obj->timer = 0;
        obj->wait = 10;
        obj->state = drift_then_wait_index;
    }
}

/* Each frame raises obj's timer by 0x1000 and stores it in the pose's unkC. Every 10 frames of obj->wait
 * it spawns trail effect 0x2490 at the object's base point, 12 px up. The object at index 0 stops sound 0x8C,
 * waits 16 frames and goes on to move_speed280_then_wait. */
void drift_then_wait_index(struct ActorObj *obj)
{
    obj->timer += 0x1000;
    obj->pose->unkC = obj->timer;
    obj->wait--;
    if (obj->wait <= 0)
    {
        effect_spawn_at(0x2490, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100 - 0xC, obj);
        obj->wait = 0xA;
    }
    if (obj->index == 0)
    {
        sound_stop_song(0x8C);
        obj->wait = 0x10;
        obj->state = move_speed280_then_wait;
    }
}

/* State: counts obj->wait down; when it reaches zero, moves obj to its part's target, lifted 12 px
 * (targetH += 0xC00), sets flags79 bit 5 and starts the motion at speed 0x280. Then waits 10 frames
 * and goes on to drift_back_then_index. */
void move_speed280_then_wait(struct ActorObj *obj)
{
    s32 flags;

    obj->wait--;
    if (obj->wait <= 0)
    {
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetH = obj->part->targetH + 0xC00;
        flags = obj->flags79;
        flags |= 0x20;
        obj->flags79 = flags;
        obj->motionSpeed = 0x280;
        obj->motionStart = 0;
        start_motion(obj);
        obj->wait = 0xA;
        obj->state = drift_back_then_index;
    }
}

/* Each frame, drifts obj's timer back by 0x1000 and copies it into the pose's unkC. Every 10 frames
   (wait counts down) it spawns effect 0x2499 at the base, 12 pixels lower. Once obj->index runs out,
   it lands: height and pose offset go to 0, the sprite plays action 0xC, and it moves on to
   stop_when_pose_active_b. */
void drift_back_then_index(struct ActorObj *obj)
{
    s32 index;

    obj->timer += -0x1000;
    obj->pose->unkC = obj->timer;
    obj->wait--;
    if (obj->wait <= 0)
    {
        effect_spawn_at(0x2499, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100 - 0xC, obj);
        obj->wait = 0xA;
    }
    index = obj->index;
    if (index == 0)
    {
        obj->posH = index;
        obj->pose->unkC = index;
        sprite_set_action(obj, 0xC, 0, 0);
        obj->state = stop_when_pose_active_b;
    }
}

// Counts obj->wait down. When it runs out, plays action 0xD, moves the object to its part's
// target at motion speed 0x300 (flags bit 5 set) and switches to keep_index_then_wait.
void action_move_speed300_then_wait(struct ActorObj *obj)
{
    s32 flags;

    obj->wait--;
    if (obj->wait <= 0)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetH = obj->part->targetH;
        flags = obj->flags79;
        flags |= 0x20;
        obj->flags79 = flags;
        obj->motionSpeed = 0x300;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = keep_index_then_wait;
    }
}

/* While the actor's index is 0, plays action 0 and drops the state, so the actor waits there. */
void keep_index_then_wait(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Returns the part lookup's result when it is nonzero. Otherwise it stops song 0x8C, puts the object into
   sprite action 1 and into action_move_speed300_then_wait with a 30-frame wait, and returns 0. */
s32 lookup_part_then_wait(struct ActorObj *obj, u32 a, u32 b)
{
    s32 slot = lookup_part(obj, a, b);

    if (slot != 0)
    {
        return slot;
    }
    sound_stop_song(0x8C);
    obj->posH = slot;
    obj->pose->unkC = slot;
    sprite_set_action(obj, 1, 0, 0);
    obj->wait = 0x1E;
    obj->state = action_move_speed300_then_wait;
    return 0;
}

/* Stops song 0x8C, unlinks obj from partner (mode 0xFF), clears its wait and hands it to
 * move_speed280_then_wait. */
s32 unlink_then_move_end(struct ActorObj *obj, u32 partner)
{
    sound_stop_song(0x8C);
    partner_link_update(obj, partner, 0xFF);
    obj->wait = 0;
    obj->state = move_speed280_then_wait;
    return 0;
}

/* Once the pose's animation has finished (POSE_FLAG_ANIM_DONE), plays sprite action 0 and clears the
   object's state to 0 (no state). */
void stop_when_pose_active_b(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Returns the object's link slot if lookup_link_slot finds one. Otherwise it leaves the object list,
 * plays action 1, waits 30 frames and hands over to loop_targets_then_move, returning 0. */
s32 lookup_part_b_then_prep(struct ActorObj *obj)
{
    u32 slot = lookup_link_slot(obj);

    if (slot != 0)
    {
        return slot;
    }
    obj_list_remove(obj);
    sprite_set_action(obj, 1, 0, 0);
    obj->wait = 0x1E;
    obj->state = loop_targets_then_move;
    return 0;
}

/* Unlinks the object from partner (partner_link_update, mode 0xFF), then switches it to
 * pose_action7_place_then_move. */
s32 unlink_then_step_64c8(struct ActorObj *obj, u32 partner)
{
    partner_link_update(obj, partner, 0xFF);
    obj->state = pose_action7_place_then_move;
    return 0;
}

void stop_when_pose_active_c(struct ActorObj *obj)
{
    /* Waits until the current pose animation has finished; then stops the sprite and returns the object to idle (state 0). */
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Once the pose is ready (flag 8): plays sprite action 7, clears slot 0x12B, spawns the placement
 * effect at the object's base, and moves on to pose_start_move_then_wait. */
void pose_action7_place_then_move(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action(obj, 7, 0, 0);
        set_slot_value(0x12B, -1);
        effect_spawn_at(0x2479, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->state = pose_start_move_then_wait;
    }
}

/* Once the actor's pose has its 0x08 flag set, starts action 5 with a 4-frame wait, clears its
 * flags77 bits 5 and 6, sets the arrive callback and the lookup handler, and moves to effect_timer_step. */
void pose_action5_prep_then_effect(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->wait = 4;
        ((struct ActorFlags77 *)&obj->flags77)->bit6 = 0;
        ((struct ActorFlags77 *)&obj->flags77)->bit5 = 0;
        obj->callback = on_arrive;
        obj_list_push_default(obj);
        obj->handler60 = lookup_part_b_then_prep;
        obj->state = effect_timer_step;
    }
}

/* Idle state of an item marker: moves the item one unit right each frame while obj->phase counts
 * down. When the count runs out it puts the item back at the origin and clears obj's state. */
void phase_wait_idle(struct ActorObj *obj)
{
    add_obj_target_offset(gWorld->item, 1, 0);
    obj->phase--;
    if (obj->phase <= 0)
    {
        set_obj_target(gWorld->item, 0, 0);
        obj->state = 0;
    }
}

/* Last state of the thrower after its loops run out (see periodic_spawn_step). It waits here until
 * the item it threw last is gone (obj->child is 0). Then it plays the pose 0x10 action, goes on to
 * menu_cursor_place_step, spawns effect 0x23DE at its base position and plays sound 0x46. */
void child_gone_place_notify(struct ActorObj *obj)
{
    if (obj->child == 0)
    {
        sprite_set_action(obj, 0x10, 0, 0);
        obj->state = menu_cursor_place_step;
        effect_spawn_at(0x23DE, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        set_slot_value(0x46, -1);
    }
}
