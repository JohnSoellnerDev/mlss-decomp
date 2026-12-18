/* Part actors: spawn and fall of part sprites, their timers, and the throw of spinning
 * projectiles at the owner's part. */

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/spline_path.h"
#include "struct/flags78_bits.h"
#include "struct/actor_flags77_byte.h"
#include "struct/flags79_bits.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "actor/parts.h"
#include "effect/particle_points.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "actor/actor_inline.h"
#include "system/link_window.h"
#include "actor/actor_motion.h"
#include "globals.h"

struct PoseScale
{
    u8 filler0[0x04];
    u16 scaleX;
    u16 scaleY;
};

/* Once the current animation has finished: play action 4 with effect 0x1079 and launch a 0x40F1
   projectile from in front of the object. Variant 0 (param9C) is half size, plays sound 0x113 and
   checks for a hit through handler5C; variant 1 is full size, plays 0x114 and checks through
   handler60. The projectile flies towards the owner's target along a straight line
   (obj_slide_step_then_cull), starting from its spawn point (paramA0/paramA4). */
void obj_spawn_part_sprite(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        effect_spawn_at(0x1079, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        if (obj->param9C == 0)
        {
            set_slot_value(0x113, -1);
            shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40F1, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                             obj->baseZ / 0x100 + 0xA, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
            ((struct PoseScale *)shot->sprite)->scaleX = 0x80;
            ((struct PoseScale *)shot->sprite)->scaleY = 0x80;
            obj->child = shot;
            obj_child_flags(obj, shot, 0x20);
            shot->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            shot->anim = (const u8 *)(s32)obj->anim;
            shot->owner = obj->owner;
            obj_list_push_default((struct SpriteObj *)shot);
            shot->handler5C = (void (*)(struct Actor *))obj_query_part_then_state;
        }
        else
        {
            set_slot_value(0x114, -1);
            shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40F1, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                             obj->baseZ / 0x100 + 0x10, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
            ((struct PoseScale *)shot->sprite)->scaleX = 0x100;
            ((struct PoseScale *)shot->sprite)->scaleY = 0x100;
            obj->child = shot;
            obj_child_flags(obj, shot, 0x20);
            shot->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            shot->anim = (const u8 *)(s32)obj->anim;
            shot->owner = obj->owner;
            obj_list_push_default((struct SpriteObj *)shot);
            shot->handler60 = (void (*)(struct Actor *))obj_lookup_slot_then_state;
        }
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        sprite_set_action((struct SpriteObj *)shot, 1, 0, 0);
        shot->dx = 1;
        shot->targetX = (obj->owner)->part->targetX - shot->baseX;
        shot->targetY = (obj->owner)->part->targetY - shot->baseY;
        shot->param9C = obj->param9C;
        shot->paramA0 = shot->baseX;
        shot->paramA4 = shot->baseY;
        shot->state = (void (*)(struct Actor *))obj_slide_step_then_cull;
        obj->state = (void (*)(struct Actor *))obj_pose_active_action0_next;
    }
}

void obj_slide_step_then_cull(struct Actor *obj)
{
    s32 xPixels;
    s32 offsetX;

    /* Slides the object one step left, puts its Y on the line from its start to its target, and releases it once it is well off the left edge. */
    if (obj->sprite->flags.byte & 8)
    {
        if (obj->dx != 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
            obj->dx = 0;
        }
    }
    if (obj->param9C == 0)
        obj->posX += -0x219;
    else
        obj->posX += -0x133;
    offsetX = obj->baseX - obj->paramA0;
    obj->posY = obj->paramA4 + offsetX * obj->targetY / obj->targetX;
    xPixels = obj->posX;
    if (xPixels < 0)
        xPixels += 0xFF;
    if ((xPixels >> 8) < -0x20)
        obj_release((struct PoolObj *)obj);
}

/*
 * Once obj's pose is done, throws a spinning projectile (object 0x40F2) from just in front of obj
 * at the owner's part: the child flies a parabola (obj_update_position_timer) from its spawn point to
 * 8 pixels right of the part's target, one frame per pixel of distance, peaking 0x40 pixels above
 * the start at half time, and is released when it lands. obj then waits in obj_pose_active_stop.
 */
void parts_obj_spawn_child_launch(struct Actor *obj)
{
    struct Actor *shot;
    s32 spanX;
    s32 spanY;
    s32 root;
    s32 duration;
    s32 halfTime;
    s32 steepness;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40F2, obj->baseX / 0x100 - 9, obj->baseY / 0x100,
                         obj->baseZ / 0x100 + 0xF, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
        obj->child = shot;
        obj_child_flags(obj, shot, 0x20);
        shot->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        shot->anim = (const u8 *)(s32)obj->anim;
        shot->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)shot);
        shot->handler60 = (void (*)(struct Actor *))obj_slot_check_action1;
        shot->drawGroup = obj->drawGroup;

        /* aim at the owner's part; dx/dy/dh keep the start in pixels */
        shot->targetX = (obj->owner)->part->targetX + 0x800;
        shot->targetY = (obj->owner)->part->targetY;
        shot->targetZ = shot->baseZ;
        shot->dx = shot->baseX / 0x100;
        shot->dy = shot->baseY / 0x100;
        shot->dh = shot->baseZ / 0x100;
        spanX = shot->targetX - ((s32)shot->dx << 8);
        spanY = shot->targetY - ((s32)shot->dy << 8);
        /* gMathRoutines starts with the integer square root */
        root = ((s32 (*)(s32))gMathRoutines)(spanX * spanX + spanY * spanY);
        duration = root / 0x100;
        halfTime = duration / 2;
        steepness = 0x4000 / (halfTime * halfTime);
        if (steepness == 1)
            steepness = 2;
        shot->param9C = -steepness; /* curvature of the arc */
        shot->paramA0 = duration;
        shot->paramA4 = spanX;
        shot->paramA8 = spanY;
        shot->timer = 0;
        shot->state = (void (*)(struct Actor *))obj_update_position_timer;
        set_slot_value(0x128, -1);
        obj->state = (void (*)(struct Actor *))obj_pose_active_stop;
    }
}

/* ActorPose.flags: the current animation has finished */
#define POSE_FLAG_ANIM_DONE 0x08



/* State of the shot thrown at the owner's part (set up in actor/chain.c): spins its sprite (pose
 * unkC += 0x400) and flies along an arc, timer frames in. X and Y go linearly from the start
 * (dx, dy) by the span paramA4/paramA8 over paramA0 frames; the height is the parabola
 * param9C * (timer - paramA0 / 2)^2 on top of the start height plus 0x40 pixels. Released once the
 * height reaches 0. */
void obj_update_position_timer(struct Actor *shot)
{
    s32 fromMiddle;
    s32 arc;
    s32 base;

    shot->sprite->rotation += 0x400;
    shot->posX = (shot->paramA4 * *(s16 *)&shot->timer) / shot->paramA0 + (shot->dx << 8);
    shot->posY = (shot->paramA8 * *(s16 *)&shot->timer) / shot->paramA0 + (shot->dy << 8);
    fromMiddle = *(s16 *)&shot->timer - shot->paramA0 / 2;
    arc = fromMiddle * fromMiddle;
    arc = shot->param9C * arc;
    base = shot->dh << 8;
    base += 0x4000;
    shot->posZ = arc + base;
    shot->timer++;
    if (shot->posZ <= 0)
    {
        obj_release((struct PoolObj *)shot);
    }
}

/* Looks up the object's slot. While the slot is found (nonzero), returns it. Otherwise plays action 1
 * on the object, moves on to obj_move_xh_then_cull and returns 0. */
u32 obj_slot_check_action1(struct Actor *obj)
{
    u32 result = lookup_slot(obj);

    if (result != 0)
    {
        return result;
    }
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_move_xh_then_cull;
    return 0;
}

/* When the pose's flags have 0x08 set, puts the sprite into action 0 and clears the object's state. */
void obj_pose_active_stop(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Checks the object for contact (query_contact). If something is found, returns it. Otherwise the
 * object starts falling (parts_obj_fall_step) and returns 0. */
u32 obj_query_part_then_state(struct Actor *obj)
{
    u32 result = query_contact(obj);

    if (result != 0)
    {
        return result;
    }
    obj->state = (void (*)(struct Actor *))parts_obj_fall_step;
    return 0;
}

/* Looks the object up in its slot. If the slot is found, returns the result. If not, the object
   is put in the place-sprite state and finishes with 0. */
u32 obj_lookup_slot_then_state(struct Actor *obj)
{
    u32 result = lookup_slot(obj);

    if (result != 0)
    {
        return result;
    }
    obj->state = (void (*)(struct Actor *))obj_place_sprite_and_finish;
    return 0;
}

/* Once the pose's animation has played out (pose flag 8), plays action 0 and hands the object
 * over to actor_parts_steps. */
void obj_pose_active_action0_next(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))actor_parts_steps;
    }
}

/* Switches the part to its wait-until-ready state (parts_obj_wait_ready_place_sprite); returns 1. */
u32 parts_obj_start_wait_place_sprite(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))parts_obj_wait_ready_place_sprite;
    return 1;
}

/* Sets the choice (param9C) to 0 and hands the object to obj_wait_ready_choose_state, which then picks
 * the next action. The sibling obj_start_choose_one sets it to 1. */
u32 obj_start_choose_zero(struct Actor *obj)
{
    obj->param9C = 0;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_choose_state;
    return 1;
}

/* Switches the actor to the state that restarts its action 6 (obj_restart_action6) and returns 1 (done). */
u32 obj_start_restart_action6(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_restart_action6;
    return 1;
}

/* Starts the choose-one wait: sets param9C to 1 and hands the object to obj_wait_ready_choose_state. Returns 1. */
u32 obj_start_choose_one(struct Actor *obj)
{
    obj->param9C = 1;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_choose_state;
    return 1;
}

/* Starts action 3 with wait mode 0 (param9C): sets param9C to 0 and hands the object to
 * obj_action3_restart_spawn. Returns 1. */
u32 obj_start_action3_zero(struct Actor *obj)
{
    obj->param9C = 0;
    obj->state = (void (*)(struct Actor *))obj_action3_restart_spawn;
    return 1;
}

/* State of a falling object that drifts sideways: each frame it moves 0x200 along X and drops
 * 0x380 in height. Once its height reaches 0 or below, the object is released. */
void obj_move_xh_then_cull(struct Actor *obj)
{
    obj->posX += 0x200;
    obj->posZ -= 0x380;
    if (obj->posZ <= 0)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Starts sprite action 6 on the object and moves it to the parts_obj_spawn_child_launch state. */
void obj_restart_action6(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
    obj->state = (void (*)(struct Actor *))parts_obj_spawn_child_launch;
}

/* Once the world is free (is_state_busy() is 0), puts the object's sprite in action 5, marks its pose
 * mode 1, spawns effect 0x1089 at its base position and hands over to obj_timer_up_then_idle. */
void parts_obj_wait_ready_place_sprite(struct Actor *obj)
{
    u32 busy = is_state_busy();

    if (busy == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        effect_spawn_at(0x1089, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = busy;
        obj->state = (void (*)(struct Actor *))obj_timer_up_then_idle;
    }
}

/* One step of a falling part: moves it left and down (8.8 fixed point). It is released once it
   has landed (height at or below 0) or has left the screen on the left; the two checks use
   the position before the step where the new one is negative, to match the original's edge
   handling. */
void parts_obj_fall_step(struct Actor *obj)
{
    s32 prevX = obj->posX;
    s32 x = prevX - 0x219;
    s32 prevH;
    s32 h;
    s32 xCheck;
    s32 hCheck;

    obj->posX = x;
    prevH = obj->posZ;
    h = prevH - 0x100;
    obj->posZ = h;
    xCheck = x;
    if (xCheck < 0)
    {
        xCheck = prevX - 0x11A;
    }
    if ((xCheck >> 8) > -0x20)
    {
        hCheck = h;
        if (hCheck < 0)
        {
            hCheck = prevH - 1;
        }
        if ((hCheck >> 8) > 0)
        {
            return;
        }
    }
    obj_release((struct PoolObj *)obj);
}

/* Last state of a placed sprite: spawns effect 0x1081 at its base point (the base is 8.8 fixed point, so
 * divided by 0x100 for pixels), then releases the object. */
void obj_place_sprite_and_finish(struct Actor *obj)
{
    effect_spawn_at(0x1081, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj_release((struct PoolObj *)obj);
}

/* Final state of a parts object: clears its state so the object's update does nothing further. */
void actor_parts_steps(struct Actor *obj)
{
    obj->state = 0;
}

/* Switches the object to sprite action 3 and makes its next state obj_spawn_part_sprite. */
void obj_action3_restart_spawn(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_spawn_part_sprite;
}

/* Waits until the world is free (is_state_busy(obj) is 0), then starts the ready action (2) and sets the pose mode to 1.
 * It then goes to the clear-state handler when param9C is 0, or sets slot 0xAF to -1 and goes to action 3. */
void obj_wait_ready_choose_state(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        if (obj->param9C == 0)
        {
            obj->state = (void (*)(struct Actor *))parts_obj_pose_active_clear_state;
        }
        else
        {
            set_slot_value(0xAF, -1);
            obj->state = (void (*)(struct Actor *))obj_pose_active_action3;
        }
    }
}

/* Counts the object's timer up one frame. On the 15th frame it plays sound 0xB5 (set_slot_value with
 * -1 queues the sound), and once the pose's flag 8 is set it clears the state, so the object idles. */
void obj_timer_up_then_idle(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer++;
    obj->timer = timer;
    if (((timer << 16) >> 16) == 0xF)
    {
        set_slot_value(0xB5, -1);
    }
    if (obj->sprite->flags.byte & 8)
    {
        obj->state = 0;
    }
}

/* When the pose's flag bit 3 is set, switches the sprite to action 3 and starts obj_spawn_part_sprite. */
void obj_pose_active_action3(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_spawn_part_sprite;
    }
}

/* Once the pose's animation has finished, clears the object's state (state 0). */
void parts_obj_pose_active_clear_state(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        obj->state = 0;
    }
}

/* Actor state: once the current animation has ended (pose flag 8) it plays action 3 with effect
   0x1284 at its base position (param9C == 0) or action 4 with effect 0x128D (param9C != 0),
   plays sound 0x28 (set_slot_value queues the song, -1 keeps the volume) and goes on with
   obj_pose_active_action5_or_9. */
void obj_active_place_then_wait(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
            effect_spawn_at(0x1284, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
            effect_spawn_at(0x128D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        // both variants play the same sound
        if (obj->paramA0 == 0)
        {
            set_slot_value(0x28, -1);
        }
        else
        {
            set_slot_value(0x28, -1);
        }
        obj->state = (void (*)(struct Actor *))obj_pose_active_action5_or_9;
    }
}




/*
 * Once the object's current animation has finished: play its throw action (6, or 0xA when
 * paramA0 is set), spawn the projectile sprite 0x40F6 in front of it, which inherits the
 * object's flags, owner and tag, and send it flying along a line (dx, dy is its slope):
 * towards the owner's target position with a wait first (paramA0 == 0), or towards
 * X = 0x40 at speed 0x480 otherwise. Plays sound 0x117 (set_slot_value queues the song).
 */
void parts_obj_spawn_child_b(struct Actor *obj)
{
    struct Actor *shot;
    s32 variant;

    if (obj->sprite->flags.byte & 8)
    {
        if (obj->paramA0 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        }
        obj->sprite->flags.bits.mode = 1;
        obj->timer = 0;
        shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40F6, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                         obj->baseZ / 0x100 + 0x20, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = shot;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        shot->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
        shot->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        shot->anim = (const u8 *)(s32)obj->anim;
        shot->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)shot);
        shot->drawGroup = obj->drawGroup;
        variant = obj->paramA0;
        if (variant == 0)
        {
            shot->dx = (shot->baseX - (obj->owner)->part->targetX) / 0x100;
            shot->dy = (shot->baseY - (obj->owner)->part->targetY) / 0x100;
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->param9C = 0x500;
            shot->timer = variant;
            shot->paramA0 = 0x500;
            shot->state = (void (*)(struct Actor *))obj_wait_then_slide_and_finish;
            set_slot_value(0x117, -1);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)shot, 1, 0, 0);
            shot->dx = (shot->baseX - 0x4000) / 0x100;
            shot->dy = (shot->baseY - (obj->owner)->part->targetY) / 0x100;
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->param9C = 0x480;
            shot->state = (void (*)(struct Actor *))obj_move_step_c;
            set_slot_value(0x117, -1);
        }
        obj->state = (void (*)(struct Actor *))obj_wait_then_state_5619;
    }
}

extern s16 gPartsNodePosTable[][2];
extern const s16 gPartsPointOffsets[][2];
extern const u8 gTagBtsl[];

/* Starts the object's animation like obj_alloc_anim: a new anim record (gBuildAnimRecord) with five points,
 * the base position and four points offset from the owner's part target along gPartsPointOffsets, at speed
 * 0x300. The object then polls it in obj_poll_buffer_or_free. */
void obj_setup_point_buffer(struct Actor *obj)
{
    s32 i;

    gBuildAnimRecord = clear_anim_record(heap_alloc2(0x10, 0, gTagBtsl, 0));
    gPartsNodePosTable[0][0] = obj->baseX / 0x100;
    gPartsNodePosTable[0][1] = obj->baseZ / 0x100;
    for (i = 1; i <= 4; i++)
    {
        gPartsNodePosTable[i][0] = (obj->owner)->part->targetX / 0x100 + gPartsPointOffsets[i - 1][0];
        gPartsNodePosTable[i][1] = (obj->owner)->part->targetH / 0x100 + gPartsPointOffsets[i - 1][1];
    }
    init_anim_record(gBuildAnimRecord, gPartsNodePosTable, 5, 0x300);
    obj->state = (void (*)(struct Actor *))obj_poll_buffer_or_free;
}
extern s32 gSplineTrackX;
extern s32 gSplineTrackZ;

/* Moves the object along its spline path: while poll_spline_path has a point (gSplineTrackX/E64), takes it as the
   object's position and offsets the camera-relative position; when the path is done, frees its record (gBuildAnimRecord)
   and switches the object to its timer motion. */
void obj_poll_buffer_or_free(struct Actor *obj)
{
    s32 pos[3];

    obj->sprite->rotation += 0x1000;
    if (poll_spline_path(gBuildAnimRecord, &gSplineTrackX, &gSplineTrackZ) == 1)
    {
        obj->posX = gSplineTrackX;
        obj->posZ = gSplineTrackZ;
        pos[0] = obj->posX / 0x100;
        pos[1] = obj->posY / 0x100;
        pos[2] = obj->posZ / 0x100 + 0x20;
        offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
    }
    else
    {
        heap_free_b(gBuildAnimRecord);
        obj->timer = 0;
        obj->state = (void (*)(struct Actor *))obj_timer_start_motion;
    }
}

/* Each frame advances the pose's unkC by 0x1000 and counts obj->timer down. When it runs out, the
 * object moves to its part's target at speed 0x900 from 0, sets flags79 bit 5 and moves on to
 * obj_wait_flag_then_cull. */
void obj_timer_start_motion(struct Actor *obj)
{
    s32 remaining;

    obj->sprite->rotation += 0x1000;
    remaining = obj->timer;
    remaining--;
    obj->timer = remaining;
    if ((remaining << 16) <= 0)
    {
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x900;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_wait_flag_then_cull;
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
void obj_wait_then_slide_and_finish(struct Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    if (obj->posZ <= 0x7FF && *(s16 *)&obj->timer != 0)
    {
        obj->timer--;
    }
    else
    {
        obj->posX -= obj->param9C;
        obj->posY = (obj->dy * ((obj->posX - obj->targetX) << 8)) / (obj->dx << 8) + obj->targetY;
        if (obj->posZ > 0x800)
        {
            obj->posZ += obj->paramA0;
            obj->paramA0 -= 0x2C;
        }
        if (obj->posX - (obj->owner)->part->targetX <= 0x5DFF)
        {
            obj->param9C -= 0x19;
        }
        if (obj->param9C < -0x280)
        {
            obj->param9C = -0x280;
        }
        if (obj->posX > obj->targetX)
        {
            obj->part->body.timer = 1;
            obj_release((struct PoolObj *)obj);
        }
    }
}

/* Spinning object (pose->unkC turns 0x1000 a frame) sliding left with x speed param9C, keeping
   posY on the line through (targetX, targetY) with slope dy / dx and sinking 0xE6 a frame down to
   8 px. Within 0x5E px of the owner's part target it brakes (speed down 0x11 a frame). At 64 px
   from the left it gets a y speed paramA0 of 0x60 towards y = 0x68 px and turns back in
   obj_move_step_d. (24.8 fixed point.) */
void obj_move_step_c(struct Actor *obj)
{
    s32 x;

    obj->sprite->rotation += 0x1000;
    x = obj->posX - obj->param9C;
    obj->posX = x;
    obj->posY = (obj->dy * ((x - obj->targetX) << 8)) / (obj->dx << 8) + obj->targetY;
    x -= (obj->owner)->part->targetX;
    if (x <= 0x5DFF)
    {
        obj->param9C -= 0x11;
    }
    if (obj->posZ > 0x800)
    {
        obj->posZ -= 0xE6;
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
        obj->state = (void (*)(struct Actor *))obj_move_step_d;
    }
}

/* One frame of the glide's last leg: turns the pose's angle (unkC), moves the actor by its horizontal speed
 * (param9C, slowing by 0x11 a frame) and its vertical speed (paramA0). Once posX passes 0x4000 it sets dx/dy to
 * the per-step fraction of the path from the base to the target and hands over to obj_glide_step_finish. */
void obj_move_step_d(struct Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    obj->posX -= obj->param9C;
    obj->param9C -= 0x11;
    obj->posY += obj->paramA0;
    if (obj->posX > 0x4000)
    {
        obj->dx = (obj->targetX - obj->baseX) / 0x100;
        obj->dy = (obj->targetY - obj->baseY) / 0x100;
        obj->state = (void (*)(struct Actor *))obj_glide_step_finish;
    }
}

/* One glide frame of the final stretch of a flight: spins the pose (unkC += 0x1000), moves the object
 * left by param9C, which shrinks by 0x11 each frame, and puts its y on the line through the target
 * (slope dy/dx). It rises 0xE6 a frame while it is at or below 0xFFF. Once it is past the target's
 * x, the part is marked done (unkB4 = 1) and the object is released. */
void obj_glide_step_finish(struct Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    obj->posX -= obj->param9C;
    obj->posY = (obj->dy * ((obj->posX - obj->targetX) << 8)) / (obj->dx << 8) + obj->targetY;
    obj->param9C -= 0x11;
    if (obj->posZ <= 0xFFF)
    {
        obj->posZ += 0xE6;
    }
    if (obj->posX > obj->targetX)
    {
        obj->part->body.timer = 1;
        obj_release((struct PoolObj *)obj);
    }
}

/* Advances the pose's 16-bit angle by 0x1000 each frame. The index-zero object marks its part as done (unkB4 = 1) and is released. */
void obj_wait_flag_then_cull(struct Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    if (obj->motionLeft == 0)
    {
        obj->part->body.timer = 1;
        obj_release((struct PoolObj *)obj);
    }
}

/* Counts down obj->timer while the actor waits. On the last frame (timer 1) it stops song 0x117 and
 * starts the leave action (7, or 0xB when paramA0 is set); before that it plays the waiting action (8,
 * or 0xC when paramA0 is set). Then the state moves on to parts_obj_pose_active_idle. */
void obj_wait_then_state_5619(struct Actor *obj)
{
    s16 frames = *(s16 *)&obj->timer;

    if (frames != 0)
    {
        if (frames == 1)
        {
            if (obj->paramA0 == 0)
            {
                sound_stop_song(0x117);
                sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
            }
            else
            {
                sound_stop_song(0x117);
                sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
            }
        }
        else
        {
            if (obj->paramA0 == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
            }
        }
        obj->state = (void (*)(struct Actor *))parts_obj_pose_active_idle;
    }
}

/* State: once the pose's animation has ended (flag 8), starts action 5, or action 9 when paramA0 is
 * set, then goes on to parts_obj_spawn_child_b. */
void obj_pose_active_action5_or_9(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        if (obj->paramA0 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        }
        obj->state = (void (*)(struct Actor *))parts_obj_spawn_child_b;
    }
}

u32 obj_check_flag_a0_zero(struct Actor *obj)
{
    /* Clear paramA0, then record whether the owner's part has no slot (-1) in
       param9C, and move the object on to parts_obj_wait_ready_action2. Returns 1. */
    obj->paramA0 = 0;
    if ((obj->owner)->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = (void (*)(struct Actor *))parts_obj_wait_ready_action2;
    return 1;
}

/* Sets paramA0 to 1 and param9C to 0 when the owner part has no link slot (slot == -1), otherwise
 * to 1; then waits in parts_obj_wait_ready_action2. Always returns 1. */
u32 obj_check_flag_a0_one(struct Actor *obj)
{
    obj->paramA0 = 1;
    if ((obj->owner)->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = (void (*)(struct Actor *))parts_obj_wait_ready_action2;
    return 1;
}

/* While the object's pose has flag 8 set, plays sprite action 0 and moves it to wait_for_index. */
void parts_obj_pose_active_idle(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Once the world is free (is_state_busy() is 0), plays sprite action 2 and moves on to obj_active_place_then_wait. */
void parts_obj_wait_ready_action2(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_active_place_then_wait;
    }
}

/* State: once obj's animation ends (pose flag 8), starts action 3, spawns effect 0xEDB where obj is
 * and effect 0xEEA 0x30 px right of its owner's part target (0x48 px above obj), sets the timer to
 * 0x4A, plays sound 0x10C and goes on to obj_timer_spawn_child_a. */
void obj_pose_active_place_sprite_a(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        effect_spawn_at(0xEDB, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0x4A;
        effect_spawn_at(0xEEA, (obj->owner)->part->targetX / 0x100 + 0x30, (obj->owner)->part->targetY / 0x100,
                        obj->baseZ / 0x100 + 0x48, obj);
        obj->timer = 0x4A;
        set_slot_value(0x10C, -1); /* plays sound 0x10C */
        obj->state = (void (*)(struct Actor *))obj_timer_spawn_child_a;
    }
}




/* Counts the timer down; when it runs out, switches to action 4 and throws a child sprite (kind 0x40DC)
   from 0x30 px right of the owner's target point, 0x48 px above this object. The child takes over the
   parent's handlers and owner, arcs left towards its own spawn point (obj_move_place_cull) and the parent
   plays song 0x10F (set_slot_value queues a song; -1 keeps the volume) and waits without a sprite. */
void obj_timer_spawn_child_a(struct Actor *obj)
{
    struct Actor *child;

    if ((s16)--obj->timer > 0)
        return;
    sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40DC, (obj->owner)->part->targetX / 256 + 0x30, (obj->owner)->part->targetY / 256,
                      obj->baseZ / 256 + 0x48, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
    obj->child = child;
    obj_child_flags(obj, child, 0x40);
    child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
    child->anim = (const u8 *)(s32)obj->anim;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
    child->handler60 = (void (*)(struct Actor *))obj_lookup_slot_then_state_bc0;
    child->targetX = child->baseX;
    child->targetZ = child->baseZ;
    child->state = (void (*)(struct Actor *))obj_move_place_cull;
    set_slot_value(0x10F, -1);
    obj->state = (void (*)(struct Actor *))obj_no_sprite_idle_b;
}

/* Counts the timer down; when it runs out, spawns a child sprite (kind 0x40DD) at the owner's
   target point, 2 px lower, at this object's height and facing its way. The child takes over the
   parent's handlers and owner and, 8 frames after its pose ends, starts its effect
   (obj_timer_spawn_effect_place); the parent plays sound 0x8C (set_slot_value queues a song; -1
   keeps the volume) and waits for the child to go (obj_no_sprite_idle). */
void obj_timer_spawn_child_b(struct Actor *obj)
{
    struct Actor *child;

    if ((s16)--obj->timer > 0)
        return;
    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40DD, (obj->owner)->part->targetX / 256, (obj->owner)->part->targetY / 256 + 2,
                      obj->baseZ / 256, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
    obj->child = child;
    obj_child_flags(obj, child, 0x20);
    child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
    child->anim = (const u8 *)(s32)obj->anim;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
    child->timer = 8;
    child->state = (void (*)(struct Actor *))obj_timer_spawn_effect_place;
    set_slot_value(0x8C, -1);
    obj->state = (void (*)(struct Actor *))obj_no_sprite_idle;
}

/* While the pose's flag 8 is set, counts the object's timer down; when it runs out, plays action 1, spawns the placement effects, hands the object to obj_lookup_place_cull and moves to obj_pose_active_effect_b. */
void obj_timer_spawn_effect_place(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
            gEffectFollower = effect_from_table_obj(obj, 0x14F2);
            obj->handler5C = (void (*)(struct Actor *))obj_lookup_place_cull;
            effect_spawn_at(0xF16, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            obj->state = (void (*)(struct Actor *))obj_pose_active_effect_b;
        }
    }
}

/* Checks the object's contact (query_contact). If there is none, spawns effect 0xF24 at the object's
   base position, releases the object and puts it in its finish pose. Returns the contact result. */
u32 obj_lookup_place_cull(struct Actor *obj)
{
    u32 contact = query_contact(obj);

    if (contact == 0)
    {
        effect_spawn_at(0xF24, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj_release((struct PoolObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_pose_active_finish;
    }
    return contact;
}

/* Once the pose's animation is over (flags bit 3 set), releases the object. */
void obj_pose_active_finish(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* When the object's pose has flag 8 set, plays action 2, spawns effect 0x1509 (kept in
   gEffectFollower) and switches to the state that waits on that effect (obj_pose_active_effect_c). */
void obj_pose_active_effect_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        gEffectFollower = effect_from_table_obj(obj, 0x1509);
        obj->handler5C = (void (*)(struct Actor *))obj_query_part_action3;
        obj->state = (void (*)(struct Actor *))obj_pose_active_effect_c;
    }
}

/* Returns the object's slot if lookup_slot finds one. Otherwise moves the object to
   obj_place_sprite_finish_b and returns 0. */
u32 obj_lookup_slot_then_state_bc0(struct Actor *obj, struct Actor *partner)
{
    u32 slot = lookup_slot(obj, partner);

    if (slot != 0)
    {
        return slot;
    }
    obj->state = (void (*)(struct Actor *))obj_place_sprite_finish_b;
    return 0;
}

/* Moves a dropping object one frame: it drifts left (posX -= 0xE6) and its height falls with the square
   of its horizontal distance to targetX (17 per px squared). Once the height reaches 2047 or below it
   spawns effect 0xF08 at its base position and is released. */
void obj_move_place_cull(struct Actor *obj)
{
    s32 dxPx;
    s32 height;
    s32 distSq;
    s32 drop;

    obj->sprite->rotation += 0x200;
    obj->posX -= 0xE6;
    dxPx = obj->posX - obj->targetX;
    if (dxPx < 0)
        dxPx += 0xFF;
    dxPx >>= 8;
    distSq = dxPx * dxPx;
    drop = distSq * 17;
    height = obj->targetZ - drop;
    obj->posZ = height;
    if (height <= 2047)
    {
        effect_spawn_at(0xF08, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj_release((struct PoolObj *)obj);
    }
}

/* State handler: once the object's child is gone, resets its sprite action and moves to wait_for_index. */
void obj_no_sprite_idle(struct Actor *obj)
{
    if (obj->child == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

#define EFFECT_ACTIVE_BURST 0x230A /* effect_spawn_at type played when the object's place is reached */

/* Effect 0x151D spawned by obj_pose_active_effect_c; the effect's object is kept here. */

/* Once the object has no child left, plays sprite action 0 (idle) and moves it to wait_for_index. */
void obj_no_sprite_idle_b(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Part step: hands the object over to obj_wait_ready_action2_c and reports 1 (done). */
s32 obj_part_step_wait_ready_c(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_ready_action2_c;
    return 1;
}

/* Part step: hands a gliding object to glide_obj_wait_ready_action2 and reports the step done (1). */
s32 glide_obj_part_step_wait_ready(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))glide_obj_wait_ready_action2;
    return 1;
}

/* Queries contact for obj; when there is none (result 0), switches the sprite to action 3 and moves on to obj_pose_active_finish. Returns the query result. */
s32 obj_query_part_action3(struct Actor *obj, s32 a, s32 b)
{
    s32 result = query_contact(obj, a, b);
    if (result == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_finish;
    }
    return result;
}

/* Once the pose reports flag 8, switches to sprite action 3, starts effect 0x151D (kept in
   gEffectFollower), makes the contact query the object's handler and moves on to
   obj_pose_active_finish. */
void obj_pose_active_effect_c(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        gEffectFollower = effect_from_table_obj(obj, 0x151D);
        obj->handler5C = (void (*))obj_query_contact;
        obj->state = (void (*)(struct Actor *))obj_pose_active_finish;
    }
}

/* Finishes a placed sprite: sets slot 0xAD to -1, spawns effect 0xEFF at the object's tile
   position (base x/y/h in 8.8 fixed point, shifted down to whole units), then frees the object. */
void obj_place_sprite_finish_b(struct Actor *obj)
{
    set_slot_value(0xAD, -1);
    effect_spawn_at(0xEFF, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj_release((struct PoolObj *)obj);
}

/* Chain step: once the object is no longer busy, plays animation action 2 and moves to obj_active_place_wait. */
void obj_wait_ready_action2_c(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_active_place_wait;
    }
}

/* Waits until the world is free (is_state_busy() is 0), then starts the ready action (2) on the
 * glide object and moves its state on to obj_pose_active_place_sprite_a. */
void glide_obj_wait_ready_action2(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_place_sprite_a;
    }
}

/* Contact handler (handler5C) for an object: passes the query_contact result for the other object and kind back to the caller. */
s32 obj_query_contact(struct Actor *obj, s32 other, s32 kind)
{
    return query_contact(obj, other, kind);
}

/* Once the object's pose reports flag 8, switches it to sprite action 3, plays the burst effect,
   sets a 0x4A-frame timer, clears slot 0x119 and moves on to obj_timer_spawn_child_b. */
void obj_active_place_wait(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        effect_spawn_at(EFFECT_ACTIVE_BURST, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0x4A;
        set_slot_value(0x119, -1);
        obj->state = (void (*)(struct Actor *))obj_timer_spawn_child_b;
    }
}
