#include "global.h"
#include "ram_routines.h"

#define POSE_ANIM_DONE 0x08 // ActorPose.flags: the current animation has finished

struct ActorPose
{
    u8 filler0[0x11];
    u8 byte11;
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 busy;
    u8 filler22[0x23 - 0x22];
    u8 record23;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 partner;
    u8 filler0EE[0x113 - 0xEE];
    u8 unk113;
};

struct ActorPoseFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 high : 5;
};

struct SpriteNode
{
    struct SpriteNode *next;
    u32 unk4;
    u32 unk8;
    u32 unkC;
};

struct ActorObj
{
    u8 filler0[0x04];
    struct SpriteNode *node4;
    struct ActorPose *pose;
    struct SpriteNode *node0C;
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x22 - 0x1C];
    u16 fxLife;
    u8 filler24[0x28 - 0x24];
    struct ActorPart *data;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x47 - 0x44];
    s8 unk47;
    u8 filler48[0x4C - 0x48];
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
    u8 filler90[0x92 - 0x90];
    s16 unk92;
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
    u8 filler0B4[0xC3 - 0xB4];
    s8 unkC3;
    s8 unkC4;
    s8 unkC5;
};

u32 is_state_busy(void);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void on_arrive(struct ActorObj *obj);
void obj_active_part_action_e_then_d43c(struct ActorObj *obj);
void obj_active_action_e_then_d090(struct ActorObj *obj);
void obj_active_pair_action_c_then_e2f8(struct ActorObj *obj);
void obj_pose_active_idle_arrive_b(struct ActorObj *obj);
void obj_float_offscreen_finish(struct ActorObj *obj);
void move_states_obj_pose_active_spawn_child(struct ActorObj *obj);
void set_slot_value(u32 id, s32 value);
u32 jump_velocity(s16 *dx, s16 *dy, s16 *dh, s32 dX, s32 dY, s32 dH, s32 a, s32 b, s32 c, s32 d);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
void obj_active_drop_to_ground_then_cf58(struct ActorObj *obj);
void obj_active_action_b_then_e2b4(struct ActorObj *obj);
void obj_drop_land_stop(struct ActorObj *obj);
void obj_drop_land_spawn_child(struct ActorObj *obj);
u32 mt19937_next(void);
u32 rand_below(u32 n, u32 r);
void obj_release(struct ActorObj *obj);
void obj_spawn_aimed_child_pair(struct ActorObj *obj);
u32 lookup_slot(struct ActorObj *obj, u32 slot);
void obj_active_spawn_then_e1fc(struct ActorObj *obj);
void obj_active_spawn_then_e278(struct ActorObj *obj);

static inline void pose_set_mode_one(struct ActorObj *obj)
{
    ((struct ActorPoseFlagBits *)&obj->pose->flags)->mode = 1;
}

static inline void obj_base_effect(struct ActorObj *obj)
{
    effect_spawn_at(0xCAC, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 + 1, obj->baseH / 0x100 + 0x10, obj->owner);
}

void obj_wait_free_then_df7c(struct ActorObj *obj);
void obj_wait_free_then_dfa8(struct ActorObj *obj);
void obj_wait_free_then_dfd4(struct ActorObj *obj);
void obj_wait_free_then_e000(struct ActorObj *obj);
void obj_action_d_pose_mode1_then_e02c(struct ActorObj *obj);
void obj_action_d_pose_mode1_then_e0b4(struct ActorObj *obj);
void obj_action_9_pose_mode1_then_e104(struct ActorObj *obj);
void obj_action_9_pose_mode1_then_e180(struct ActorObj *obj);

/* Idle wait of an object that has just been sent to action 15 (see move_states_obj_pose_active_spawn_child):
 * once the pose's animation has finished (POSE_ANIM_DONE), plays standing action 0 and hands the object
 * to on_arrive. */
void obj_pose_active_idle_arrive(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0, 0);
        on_arrive(obj);
    }
}

/* One frame of a floating object: moves X and height by their speeds (height speed drops by 0x5E
 * each frame), converts the 1/256-pixel position to screen pixels, and releases the object once it
 * has left the left edge (x < -16) or the bottom (y > 272). */
void obj_float_offscreen_finish(struct ActorObj *obj)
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

/* Looks for a free slot for obj. If none is found (result 0), the object recoils: its horizontal
 * speed reverses at half strength, its vertical speed and height speed stop, its child gets an
 * 8-frame timer, and it switches to obj_float_offscreen_finish. Returns the lookup result. */
u32 obj_slot_found_recoil_kids(struct ActorObj *obj, u32 slot)
{
    u32 found = lookup_slot(obj, slot);

    if (found == 0)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = found;
        obj->dh = found;
        if (obj->child != 0)
        {
            obj->child->timer = 8;
        }
        obj->state = obj_float_offscreen_finish;
        sprite_set_action(obj, 0, 0, 0);
    }
    return found;
}

/* Entry step: moves the actor into obj_wait_free_then_df7c, which waits until the state is free and then runs the action-d pose. */
u32 sprite_state_chain_d(struct ActorObj *obj)
{
    obj->state = obj_wait_free_then_df7c;
    return 1;
}

/* Step: switches the object to obj_wait_free_then_dfa8, which waits for the object to be free before its next move; returns 1 (step done). */
u32 sub_080DDE9C(struct ActorObj *obj)
{
    obj->state = obj_wait_free_then_dfa8;
    return 1;
}

/* Step handler: switch the object to obj_wait_free_then_dfd4, which waits until
 * the world is no longer busy and then runs obj_action_9_pose_mode1_then_e104.
 * Returns 1 so the step runs once. */
u32 sub_080DDEA8(struct ActorObj *obj)
{
    obj->state = obj_wait_free_then_dfd4;
    return 1;
}

/* Step: switches the object to obj_wait_free_then_e000, which waits for the object to be free before its next move; returns 1 (step done). */
u32 sub_080DDEB4(struct ActorObj *obj)
{
    obj->state = obj_wait_free_then_e000;
    return 1;
}

/* Picks one of the four wait-until-free states at random (0-3) and makes it the object's next state;
 * each of them then plays its own pose chain once the state is free. */
u32 obj_random_wait_free_pick(struct ActorObj *obj)
{
    void (*nextState)(struct ActorObj *);
    u32 choice = rand_below(4, mt19937_next());

    switch (choice)
    {
    case 0:
        nextState = obj_wait_free_then_e000;
        break;
    case 1:
        nextState = obj_wait_free_then_dfd4;
        break;
    case 2:
        nextState = obj_wait_free_then_dfa8;
        break;
    case 3:
        nextState = obj_wait_free_then_df7c;
        break;
    default:
        return 1;
    }
    obj->state = nextState;
    return 1;
}

/* While the state is not busy (is_state_busy() is 0), moves obj on to obj_action_d_pose_mode1_then_e02c. */
void obj_wait_free_then_df7c(struct ActorObj *obj)
{
    if (!is_state_busy())
    {
        obj->state = obj_action_d_pose_mode1_then_e02c;
    }
}

/* Waits while the state is busy (is_state_busy); once it is free, moves obj on to obj_action_d_pose_mode1_then_e0b4. */
void obj_wait_free_then_dfa8(struct ActorObj *obj)
{
    if (!is_state_busy())
    {
        obj->state = obj_action_d_pose_mode1_then_e0b4;
    }
}

void obj_wait_free_then_dfd4(struct ActorObj *obj)
{
    /* Waits while the world is busy; once it is free, the object moves on to its next state. */
    if (!is_state_busy())
    {
        obj->state = obj_action_9_pose_mode1_then_e104;
    }
}

/* Waits until no state is busy, then moves the object on to obj_action_9_pose_mode1_then_e180. */
void obj_wait_free_then_e000(struct ActorObj *obj)
{
    if (!is_state_busy())
    {
        obj->state = obj_action_9_pose_mode1_then_e180;
    }
}

/* Starts action 0xD with its default image, sets the pose to hold its last frame (mode 1), and waits
 * in obj_active_part_action_e_then_d43c until the pose has finished. */
void obj_action_d_pose_mode1_then_e02c(struct ActorObj *obj)
{
    sprite_set_action(obj, 0xD, 0, 0);
    pose_set_mode_one(obj);
    obj->state = obj_active_part_action_e_then_d43c;
}

/* Starts action 0xD with the pose in mode 1 (hold the last frame), then hands over to
 * obj_active_action_e_then_d090. */
void obj_action_d_pose_mode1_then_e0b4(struct ActorObj *obj)
{
    sprite_set_action(obj, 0xD, 0, 0);
    pose_set_mode_one(obj);
    obj->state = obj_active_action_e_then_d090;
}

/* Plays action 9, sets the pose to mode 1, and moves on to obj_active_spawn_then_e1fc to wait for
 * the spawn step. */
void obj_action_9_pose_mode1_then_e104(struct ActorObj *obj)
{
    sprite_set_action(obj, 9, 0, 0);
    pose_set_mode_one(obj);
    obj->state = obj_active_spawn_then_e1fc;
}

/* Starts action 9 with the pose in mode one, then waits in obj_active_spawn_then_e278 until the
 * pose's animation is done. */
void obj_action_9_pose_mode1_then_e180(struct ActorObj *obj)
{
    sprite_set_action(obj, 9, 0, 0);
    pose_set_mode_one(obj);
    obj->state = obj_active_spawn_then_e278;
}

/* Landing step for an active part whose pose has flag 8 set: starts a jump (velocity table
 * args 0x1400, 0x4CC, 0xFD) with the object's dx/dy/dh, plays slot 0x69 and slot 0x117 with
 * value -1, switches the sprite to action 0xE in mode one, and hands over to
 * obj_drop_land_spawn_child. */
void obj_active_part_action_e_then_d43c(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, 0x1400, 0x4CC, 0xFD, 0);
        set_slot_value(0x69, -1);
        sprite_set_action(obj, 0xE, 0, 0);
        pose_set_mode_one(obj);
        set_slot_value(0x117, -1);
        obj->state = obj_drop_land_spawn_child;
    }
}

/* Once the pose has flag 8 set, plays action 0xE, sets the pose mode to 1, clears slot 0x117 and
 * leaves two children to spawn (spawnLeft), then hands over to move_states_obj_pose_active_spawn_child. */
void obj_active_action_e_then_d090(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0xE, 0, 0);
        pose_set_mode_one(obj);
        set_slot_value(0x117, -1);
        obj->spawnLeft = 2;
        obj->state = move_states_obj_pose_active_spawn_child;
    }
}

/* Once the pose's animation has finished (pose flag 8): spawns the base effect (0xCAC) at the
 * object's base position, plays sound 0x9D, switches the sprite to action 0xA in pose mode one,
 * and hands over to obj_active_drop_to_ground_then_cf58. */
void obj_active_spawn_then_e1fc(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        obj_base_effect(obj);
        set_slot_value(0x9D, -1);
        sprite_set_action(obj, 0xA, 0, 0);
        pose_set_mode_one(obj);
        obj->state = obj_active_drop_to_ground_then_cf58;
    }
}

/* Once the actor's pose has flag 8 set, runs the spawn step: the base effect, sprite action 0xA, slot 0x9D
 * cleared, the pose switched to mode one, and then the state moves on to obj_active_action_b_then_e2b4. */
void obj_active_spawn_then_e278(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        obj_base_effect(obj);
        sprite_set_action(obj, 0xA, 0, 0);
        set_slot_value(0x9D, -1);
        pose_set_mode_one(obj);
        obj->state = obj_active_action_b_then_e2b4;
    }
}

/* Starts the actor's drop toward the ground (only when its pose has flag 8): the ground height
 * is the owner's target height, the drop is a jump with the table's gravity/velocity constants,
 * then the actor plays sprite action 0xB and waits in obj_drop_land_stop until it lands. */
void obj_active_drop_to_ground_then_cf58(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        obj->ground = obj->data->targetH;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, 0x1400, 0x4CC, 0xFD, 0);
        sprite_set_action(obj, 0xB, 0, 0);
        pose_set_mode_one(obj);
        obj->state = obj_drop_land_stop;
    }
}

/* Once the actor's pose animation has finished (POSE_ANIM_DONE), plays sprite action 0xB, switches the
 * pose to mode one and moves on to obj_active_pair_action_c_then_e2f8. */
void obj_active_action_b_then_e2b4(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        pose_set_mode_one(obj);
        obj->state = obj_active_pair_action_c_then_e2f8;
    }
}

/* Runs when the current pose finishes: spawns the aimed child pair, plays action 0xC,
 * then hands the actor over to the idle-arrive state. */
void obj_active_pair_action_c_then_e2f8(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        obj_spawn_aimed_child_pair(obj);
        obj->childValue = 0;
        sprite_set_action(obj, 0xC, 0, 0);
        pose_set_mode_one(obj);
        obj->state = obj_pose_active_idle_arrive_b;
    }
}

/* Once the pose is done (POSE_ANIM_DONE), sets sprite action 0 back to idle and calls on_arrive.
 * Ends the state set by obj_active_pair_action_c_then_e2f8. */
void obj_pose_active_idle_arrive_b(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0, 0, 0);
        on_arrive(obj);
    }
}
