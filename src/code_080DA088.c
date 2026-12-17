#include "global.h"
#include "structs.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/anim_steps.h"
#include "actor/owner_moves.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"

/* ActorPose.flags: the current animation has ended */
#define POSE_FLAG_ANIM_END 8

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

u32 mt19937_next(void);
u32 rand_below(u32 n, u32 r);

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
        target = obj->owner->part;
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
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the current animation has ended, the object has arrived: calls on_arrive. */
void obj_pose_update_b(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_END)
    {
        on_arrive((struct Actor *)obj);
    }
}

// Landing step of an owner-moved object: puts it on the default object list, plays action 6, sets
// pose link mode 2 and then waits for the spawn to finish in obj_create_part_then_action3.
void owner_moves_obj_prepare_b(struct ActorObj *obj)
{
    obj_list_push_default((struct SpriteObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
    pose_set_mode_2(obj);
    obj->state = obj_create_part_then_action3;
}

/* Once the object's pose animation has finished (POSE_ANIM_DONE), runs the object's arrival handler. */
void obj_pose_update_if_active(struct ActorObj *obj)
{
            if (obj->pose->flags & POSE_FLAG_ANIM_END)
    {
        on_arrive((struct Actor *)obj);
    }
}

/* Looks up the slot for obj (lookup_slot). When that returns 0, halves the object's x speed,
 * stops its y and height speed, starts the move steps (anim_steps_obj_move_step) and releases
 * the sprite action. Returns the lookup result. */
u32 obj_start_move_if_zero(struct ActorObj *obj, u32 slot)
{
    u32 result = lookup_slot((struct Actor *)obj, (struct Actor *)slot);

    if (result == 0)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        obj->state = anim_steps_obj_move_step;
        sprite_set_action((struct SpriteObj *)obj, -1, 0, 0);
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
        obj->ground = (targetH = obj->part->targetH);
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, targetH - obj->baseH, 0x1400, 0x4CC, 0x104, 0);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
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
    offset_three_words_camera((u32)(&screenPos[0]), (u32)(&screenPos[1]), (u32)(&screenPos[2]), 0);
    if (screenPos[0] < -16 || screenPos[1] > 272)
    {
        obj_release((struct PoolObj *)obj);
    }
}
