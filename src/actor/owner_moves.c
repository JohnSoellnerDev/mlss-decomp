/* Hero B's last hit and knock-back of an actor, and the owner-moved object's jump, move and
 * spawn steps. */

#include "global.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/flags79_bits.h"
#include "struct/pose_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "actor/actor_motion.h"
#include "actor/owner_moves.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "hero/pair_tracked.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "structs.h"
#include "effect/particle_points.h"

struct Unk11Bits
{
    u8 low6 : 6;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct HighBitByte
{
    u8 low7 : 7;
    u8 high : 1;
};

struct Hero
{
    u8 filler0[0x08];
    struct Actor body;
    u8 filler0D8[0x110 - 0xD8];
    u8 unk110;
};

/* ActorObj.flags79 bit set once the current motion (or state-stack progress) has finished. */
#define HERO_FLAG_MOTION_DONE 0x20

extern struct World *gWorld;

/* Hero B's state after its hit: steps its body, copies the body's position to its child part, and
 * once the body's motion has finished moves on to hero_b_start_step32_then_next. */
void hero_b_copy_pos(struct Actor *actor)
{
    struct Hero *heroB = gWorld->slots[HERO_SLOT_B];
    struct Actor *body = &heroB->body;

    step_motion_checked(body);
    (body->child)->posX = body->posX;
    (body->child)->posY = body->posY;
    (body->child)->posZ = body->posZ;
    if (heroB->body.flags & HERO_FLAG_MOTION_DONE)
    {
        actor->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_b_start_step32_then_next;
    }
}

/* Runs hero B's motion step. Once the motion is done (flag 0x20), a hero in
 * action mode 2 or 4 goes back to its standing sprite action, its mirror and
 * sprite mode are cleared, and obj moves on to hero_b_step16_when_a_free. */
void hero_b_end_a(struct Actor *obj)
{
    struct Actor *body = &gWorld->slots[HERO_SLOT_B]->body;
    u32 mode;

    step_motion(body);
    if (body->flags & 0x20)
    {
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
        {
            sprite_set_action((struct SpriteObj *)body, 0, -1, 0);
            ((struct Unk11Bits *)&body->sprite->mirror)->b6 = 0;
            body->sprite->flags.bits.mode = 0;
        }
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_b_step16_when_a_free;
    }
}

/* Moves the object one frame along the jump obj_spawn_part started: the horizontal offsets from
   its base grow by 1/64 a frame and dh by the jump's per-frame change (partHandle). Once it comes
   down to its part's target height it lands there, waits param9C frames (motion_timed) and then
   goes on with obj_start_move_a. */
void obj_move_clamp_a(struct Actor *obj)
{
    obj->dx = obj->dx * 0x104 / 0x100;
    obj->dy = obj->dy * 0x104 / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ <= obj->part->targetH)
    {
        obj->posZ = obj->part->targetH;
        obj->timer = obj->param9C;
        motion_timed(obj, 3, 0);
        obj->savedState = (void (*)(struct Actor *))obj_start_move_a;
    }
}

/* Starts the move: plays slot sound 0x81 (volume unchanged), aims at the owner part's position and
 * the object's base height, sets a slow motion (speed 0x200) with animation 4, then waits 0x10 frames
 * in obj_timed_move_a. */
void obj_start_move_a(struct Actor *obj)
{
    set_slot_value(0x81, -1);
    obj->targetX = (obj->owner)->part->targetX;
    obj->targetY = (obj->owner)->part->targetY;
    obj->targetZ = (obj->owner)->part->targetH;
    obj->targetZ = obj->baseZ;
    ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
    obj->sprite->flags.bits.mode = 0;
    obj->timer = 0x10;
    obj->state = (void (*)(struct Actor *))obj_timed_move_a;
}

/* While the object's index is 0, counts its timer down; when it runs out the object leaves
   the list, turns the slot value off, starts moving 0x2800 to the right of its base at speed
   0x400 and switches to obj_wait_index_a with action 5. */
void obj_timed_move_a(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            obj_list_remove((struct SpriteObj *)obj);
            set_slot_value(0x81, -1);
            obj->targetX = obj->baseX + 0x2800;
            obj->targetY = obj->baseY;
            obj->targetZ = obj->baseZ;
            ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_wait_index_a;
        }
    }
}

/* For an object at index 0: stops song 0x81, plays action 2 and waits in wait_for_index. */
void obj_wait_index_a(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Part step: hands the object to obj_start_move_b, which starts its move toward the owner's part on the next frame. Returns 1 (step done). */
u32 part_step_obj_start_move_b(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_start_move_b;
    return 1;
}

/* Starts the object's move to the owner's part target (offset 0x2800 in X), at speed 0x200, then hands over to obj_spawn_part. */
void obj_start_move_b(struct Actor *obj)
{
    set_slot_value(0x81, -1);
    obj->targetX = (obj->owner)->part->targetX + 0x2800;
    obj->targetY = (obj->owner)->part->targetY;
    obj->targetZ = (obj->owner)->part->targetH;
    ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_spawn_part;
}

/* Second step of a part's spawn (index 0 only): stops song 0x81, plays slot 0x30, launches the part's
   jump with jump_velocity, adds it to the default object list and hands it to obj_move_clamp_a. */
void obj_spawn_part(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        sound_stop_song(0x81);
        set_slot_value(0x30, -1);
        obj->dhStep = jump_velocity((u16 *)(&obj->dx), (u16 *)(&obj->dy), (u16 *)(&obj->dh), 0, 0, 0, 0x1400, 0x4CC, 0x104, (s32 *)index);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*))obj_lookup_part;
        obj->handler60 = (void (*))obj_lookup_slot;
        obj->state = (void (*)(struct Actor *))obj_move_clamp_a;
    }
}

/* Stops song 0x81, then returns the link slot that lookup_link_slot finds for obj with the given a and b. */
u32 obj_lookup_slot(struct Actor *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return lookup_link_slot(obj, a, b);
}

/* Stops song 0x81 (the part spawn song), then links partner to obj through partner_link_update
   with the given mode. Set as handler58 of a part once it has spawned. */
u32 obj_lookup_part(struct Actor *obj, struct PartnerObj *partner, u32 mode)
{
    sound_stop_song(0x81);
    return partner_link_update((struct PartnerObj *)obj, partner, mode);
}

/* Once the current animation is done (pose flag 8), spawns a 0x4070 child 12 pixels above this object,
   wired like this one (owner, partner, params), and sends it on a jump a third of the way toward the
   owner's part target; obj_retarget_a takes it from there. This object then plays its follow-up action
   and waits in obj_pose_update_if_active. */
void obj_spawn_child_a(struct Actor *obj)
{
    struct Actor *child;
    struct ActorPart *ownerPart;
    s16 *dxp;
    s16 *dyp;
    s16 *dhp;
    s32 *limitp;
    s32 thirdX;
    s32 thirdY;

    if ((obj->sprite->flags.byte & 8) != 0)
    {
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4070, obj->baseX / 0x100, obj->baseY / 0x100,
                          obj->baseZ / 0x100 + 0xC, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
        child->state = (void (*)(struct Actor *))obj_retarget_a;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler60 = (void (*))(u32 (*)(struct Actor *, u32, u32))obj_start_move_if_zero;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        child->drawGroup = 0xFF;
        sprite_set_action((struct SpriteObj *)child, 2, 0, 0);
        /* the child lands at the owner's part height; jump a third of the way there */
        limitp = &child->ground;
        ownerPart = (obj->owner)->part;
        *limitp = ownerPart->targetH;
        dxp = &child->dx;
        dyp = &child->dy;
        dhp = &child->dh;
        thirdX = (ownerPart->targetX - child->baseX) / 3;
        thirdY = (ownerPart->targetY - child->baseY) / 3;
        child->dhStep = jump_velocity(dxp, dyp, dhp, thirdX, thirdY,
                                          *limitp - child->baseZ, 0x3C00, 0x4CC, 0xFD, 0);
        obj->anim = 0;
        sprite_set_action((struct SpriteObj *)obj, ((obj->owner)->part->slot == -1) ? 5 : 9, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = (void (*)(struct Actor *))obj_pose_update_if_active;
    }
}


/* Moves the jumping child of obj_spawn_child_a one frame (partHandle is the per-frame change of dh
 * that jump_velocity gave). When it comes down to limitH it bounces with sound 0x65 (set_slot_value):
 * a second jump (0x1400) half way toward the owner's part target, landing at that target's height,
 * and hands over to obj_handoff_b. Like obj_retarget_b, with a lower jump. */
void obj_retarget_a(struct Actor *obj)
{
    struct ActorPart *ownerPart;
    s32 landH;
    s32 halfX;
    s32 halfY;

    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        set_slot_value(0x65, -1);
        ownerPart = (obj->owner)->part;
        landH = ownerPart->targetH;
        obj->ground = landH;
        halfX = (ownerPart->targetX - obj->baseX) / 2;
        halfY = (ownerPart->targetY - obj->baseY) / 2;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, halfX, halfY, landH - obj->baseZ,
                                        0x1400, 0x4CC, 0xFD, 0);
        obj->state = (void (*)(struct Actor *))obj_handoff_b;
    }
}

/* Moves the jumping child one frame on the second jump obj_retarget_a started. When it comes down to
 * limitH it hands over to a real actor: places entry paramA4 of table 0x16, attaches it to the owner,
 * puts it in its default action at the landing spot with owner_moves_obj_prepare_b as its state,
 * marks the part (unkB0) and releases itself. */
void obj_handoff_b(struct Actor *obj)
{
    struct Hero *spawned;

    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        spawned = (struct Hero *)place_from_table(obj->paramA4, 0x16, 1);
        obj_attach((&spawned->body), obj->owner, 0);
        ((struct HighBitByte *)&spawned->unk110)->high = 1;
        sprite_set_action((struct SpriteObj *)(&spawned->body), 0, -1, 0);
        spawned->body.posX = obj->posX;
        spawned->body.posY = obj->posY;
        spawned->body.posZ = obj->posZ;
        spawned->body.state = (void (*)(struct Actor *))owner_moves_obj_prepare_b;
        obj->part->body.paramA8 = 1;
        obj_release((struct PoolObj *)obj);
    }
}

/* Moves the object one frame along the jump obj_create_part_then_action3 started: the horizontal
   offsets from its base grow by 1/64 a frame and dh by the jump's per-frame change (partHandle).
   Once it comes down to limitH (its data's target height) it lands there, waits param9C frames
   (motion_timed) and then goes on with obj_start_move_c. Like obj_move_clamp_a. */
void obj_move_clamp_b(struct Actor *obj)
{
    obj->dx = obj->dx * 0x104 / 0x100;
    obj->dy = obj->dy * 0x104 / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        obj->timer = obj->param9C;
        motion_timed(obj, 3, 0);
        obj->savedState = (void (*)(struct Actor *))obj_start_move_c;
    }
}

/* Starts the object moving toward its owner's part position and its own base height at speed 0x200,
 * plays action 4, then waits 16 frames in obj_timed_move_b. */
void obj_start_move_c(struct Actor *obj)
{
    obj->targetX = (obj->owner)->part->targetX;
    obj->targetY = (obj->owner)->part->targetY;
    obj->targetZ = (obj->owner)->part->targetH;
    obj->targetZ = obj->baseZ;
    ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
    obj->timer = 0x10;
    obj->state = (void (*)(struct Actor *))obj_timed_move_b;
}

/* Waits 16 frames (set by obj_start_move_c) once the object has arrived (index 0), then leaves its list and
 * moves 0x2800 px right of its base at speed 0x400, plays action 5 and waits for the move to end (wait_for_index). */
void obj_timed_move_b(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            obj_list_remove((struct SpriteObj *)obj);
            obj->targetX = obj->baseX + 0x2800;
            obj->targetY = obj->baseY;
            obj->targetZ = obj->baseZ;
            ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
        }
    }
}

/* Once the current animation is done (pose flag 8), spawns a 0x4070 child 12 pixels above this object,
   wired like this one (owner, partner, params), and sends it on a jump a third of the way toward the
   owner's part target; obj_retarget_b takes it from there. This object then plays its follow-up action
   and waits in obj_pose_update_b. Unlike obj_spawn_child_a, the jump height is measured from this
   object's limitH, not the child's. */
void owner_moves_obj_spawn_child_b(struct Actor *obj)
{
    struct Actor *child;
    struct ActorPart *ownerPart;
    s16 *dxp;
    s16 *dyp;
    s16 *dhp;
    s32 *limitp;
    s32 thirdX;
    s32 thirdY;

    if ((obj->sprite->flags.byte & 8) != 0)
    {
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4070, obj->baseX / 0x100, obj->baseY / 0x100,
                          obj->baseZ / 0x100 + 0xC, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
        child->state = (void (*)(struct Actor *))obj_retarget_b;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler60 = (void (*))(u32 (*)(struct Actor *, u32, u32))obj_start_move_if_zero;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        child->drawGroup = 0xFF;
        sprite_set_action((struct SpriteObj *)child, 2, 0, 0);
        /* the child lands at the owner's part height; jump a third of the way there */
        limitp = &child->ground;
        ownerPart = (obj->owner)->part;
        *limitp = ownerPart->targetH;
        dxp = &child->dx;
        dyp = &child->dy;
        dhp = &child->dh;
        thirdX = (ownerPart->targetX - child->baseX) / 3;
        thirdY = (ownerPart->targetY - child->baseY) / 3;
        child->dhStep = jump_velocity(dxp, dyp, dhp, thirdX, thirdY,
                                          obj->ground - child->baseZ, 0x3C00, 0x4CC, 0xFD, 0);
        obj->anim = 0;
        sprite_set_action((struct SpriteObj *)obj, ((obj->owner)->part->slot == -1) ? 5 : 9, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = (void (*)(struct Actor *))obj_pose_update_b;
    }
}

/* Moves the jumping child one frame (partHandle is the per-frame change of dh that jump_velocity gave).
   When it comes down to limitH it bounces with sound 0x65: a second, higher jump half way toward the
   owner's part target, landing at that target's height, then marks the part (unkB0) and hands over to
   obj_retarget_c. Like obj_retarget_a, with a 0x2800 jump instead of 0x1400. */
void obj_retarget_b(struct Actor *obj)
{
    struct ActorPart *ownerPart;
    s32 landH;
    s32 halfX;
    s32 halfY;

    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        set_slot_value(0x65, -1);
        ownerPart = (obj->owner)->part;
        landH = ownerPart->targetH;
        obj->ground = landH;
        halfX = (ownerPart->targetX - obj->baseX) / 2;
        halfY = (ownerPart->targetY - obj->baseY) / 2;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, halfX, halfY, landH - obj->baseZ,
                                        0x2800, 0x4CC, 0xFD, 0);
        obj->part->body.paramA8 = 1;
        obj->state = (void (*)(struct Actor *))obj_retarget_c;
    }
}

/* ActorPose.flags: the current animation has ended */
#define POSE_FLAG_ANIM_END 8

static inline void pose_set_mode_2(struct Actor *obj)
{
    obj->sprite->flags.bits.mode = 1;
}

// One frame of a falling bounce: adds the vertical speed to dh and places the object at its base
// plus (dx, dy, dh). When it reaches the ground it lands there and jumps again (jump_velocity)
// toward its owner's part target, whose height becomes the new ground; obj_place_finish then
// lands it for good.
void obj_retarget_c(struct Actor *obj)
{
    struct ActorPart *target;
    s32 targetH;

    *(u16 *)&obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        target = (obj->owner)->part;
        obj->ground = (targetH = target->targetH);
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, target->targetX - obj->baseX,
                                    target->targetY - obj->baseY, targetH - obj->baseZ, 0x1400, 0x4CC, 0xFD, 0);
        obj->state = (void (*)(struct Actor *))obj_place_finish;
    }
}

/* Last step of an object's placement: advances its fall offset, sets its position from the base
   position, and when it reaches the ground spawns the landing effect at its base spot, clears
   slot 0xAD and releases the object. */
void obj_place_finish(struct Actor *obj)
{
    s32 height;

    *(u16 *)&obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    height = obj->baseZ + obj->dh;
    obj->posZ = height;
    if (height <= obj->ground)
    {
        obj->posZ = obj->ground;
        effect_spawn_at(0xC6E, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj->owner);
        set_slot_value(0xAD, -1);
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the current animation has ended, the object has arrived: calls on_arrive. */
void obj_pose_update_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_END)
    {
        on_arrive(obj);
    }
}

// Landing step of an owner-moved object: puts it on the default object list, plays action 6, sets
// pose link mode 2 and then waits for the spawn to finish in obj_create_part_then_action3.
void owner_moves_obj_prepare_b(struct Actor *obj)
{
    obj_list_push_default((struct SpriteObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
    pose_set_mode_2(obj);
    obj->state = (void (*)(struct Actor *))obj_create_part_then_action3;
}

/* Once the object's pose animation has finished (POSE_ANIM_DONE), runs the object's arrival handler. */
void obj_pose_update_if_active(struct Actor *obj)
{
            if (obj->sprite->flags.byte & POSE_FLAG_ANIM_END)
    {
        on_arrive(obj);
    }
}

/* Looks up the slot for obj (lookup_slot). When that returns 0, halves the object's x speed,
 * stops its y and height speed, starts the move steps (anim_steps_obj_move_step) and releases
 * the sprite action. Returns the lookup result. */
u32 obj_start_move_if_zero(struct Actor *obj, struct Actor *slot)
{
    u32 result = lookup_slot(obj, slot);

    if (result == 0)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        obj->state = (void (*)(struct Actor *))anim_steps_obj_move_step;
        sprite_set_action((struct SpriteObj *)obj, -1, 0, 0);
    }
    return result;
}

/* Step: switches the object to obj_wait_ready_then_anim, which waits until no state is busy
 * before it starts the animation. Returns 1. */
u32 obj_to_wait_ready_then_anim(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_ready_then_anim;
    return 1;
}

/* Step handler: switch the object to obj_wait_ready_then_anim_b, which waits
 * until it is ready and then plays animation B. Returns 1 so the step runs once. */
u32 obj_to_wait_ready_then_anim_b(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_ready_then_anim_b;
    return 1;
}

/* Looks for a visible slot of kind 0x16 and keeps its index in paramA4 (-1 if there is none). The
   object then waits for the slot's anim when one was found, and for the plain ready anim otherwise. */
u32 obj_choose_state_by_query(struct Actor *obj)
{
    s32 slot = find_slot_by_kind(0x16);

    obj->paramA4 = slot;
    if (slot >= 0)
    {
        obj->state = (void (*)(struct Actor *))obj_wait_ready_then_anim_b;
    }
    else
    {
        obj->state = (void (*)(struct Actor *))obj_wait_ready_then_anim;
    }
    return 1;
}

/* Once the object is no longer busy, moves it on to obj_anim_2_6_step_a. */
void obj_wait_ready_then_anim(struct Actor *obj)
{
    if (!is_state_busy())
    {
        obj->state = (void (*)(struct Actor *))obj_anim_2_6_step_a;
    }
}

// Starts a jump toward the target height from the data table when the pose's flag bit 3 is set:
// the new ground becomes that height, jump_velocity computes the arc from the base height to it,
// and the object plays action 3 and moves by obj_move_clamp_b until it lands.
void obj_create_part_then_action3(struct Actor *obj)
{
    s32 targetH;

    if (obj->sprite->flags.byte & 8)
    {
        obj->ground = (targetH = obj->part->targetH);
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, targetH - obj->baseZ, 0x1400, 0x4CC, 0x104, 0);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_move_clamp_b;
    }
}

/* Waits until no state is busy (is_state_busy), then moves the object on to obj_anim_2_6_step_b. */
void obj_wait_ready_then_anim_b(struct Actor *obj)
{
    if (!is_state_busy())
    {
        obj->state = (void (*)(struct Actor *))obj_anim_2_6_step_b;
    }
}

/* One frame of an animated object's move: advances its position by its speed and gravity (dh -= 0x5E),
 * converts x, y and height to whole pixels (rounding negatives toward zero), applies the camera
 * offset and releases the object once it has gone past the left or bottom edge of the screen. */
void anim_steps_obj_move_step(struct Actor *obj)
{
    s32 screenPos[3];
    s32 coord;

    obj->posX = obj->baseX + obj->dx;
    obj->posZ = obj->baseZ + obj->dh;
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
    coord = obj->posZ;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    screenPos[2] = coord >> 8;
    offset_three_words_camera(&screenPos[0], &screenPos[1], &screenPos[2], 0);
    if (screenPos[0] < -16 || screenPos[1] > 272)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Sets the object's action to 2 when its owner has no target (targetIndex -1), otherwise 6, sets
 * its pose to hold the last frame (mode 1) and moves on to obj_anim_3_7_wait_a. */
void obj_anim_2_6_step_a(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, (obj->owner)->part->slot == -1 ? 2 : 6, 0, 0);
    pose_set_mode_2(obj);
    obj->state = (void (*)(struct Actor *))obj_anim_3_7_wait_a;
}

/* Sets the object's action to 2 when its owner has no target, otherwise 6,
   switches its pose to mode 2, and moves on to obj_anim_3_7_wait_b. */
void obj_anim_2_6_step_b(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, (obj->owner)->part->slot == -1 ? 2 : 6, 0, 0);
    pose_set_mode_2(obj);
    obj->state = (void (*)(struct Actor *))obj_anim_3_7_wait_b;
}

/* Once the pose's flag 0x08 is set, plays animation 3 (no target) or 7 (targeted), sets a
   24-frame timer and moves on to obj_anim_4_8_wait_a. */
void obj_anim_3_7_wait_a(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        sprite_set_action((struct SpriteObj *)obj, (obj->owner)->part->slot == -1 ? 3 : 7, 0, 0);
        obj->timer = 0x18;
        obj->state = (void (*)(struct Actor *))obj_anim_4_8_wait_a;
    }
}

/* Once the pose's animation has reached its end (flags bit 3), plays action 3 while the owner has no
   target (targetIndex -1) or action 7 when it has one, then waits 0x18 steps in obj_anim_4_8_wait_b. */
void obj_anim_3_7_wait_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        sprite_set_action((struct SpriteObj *)obj, (obj->owner)->part->slot == -1 ? 3 : 7, 0, 0);
        obj->timer = 0x18;
        obj->state = (void (*)(struct Actor *))obj_anim_4_8_wait_b;
    }
}

/* Count the object's timer down. When it runs out, play action 4 if the owner has no target
   index (-1), else action 8, set pose mode 2 and move on to owner_moves_obj_spawn_child_b. */
void obj_anim_4_8_wait_a(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, (obj->owner)->part->slot == -1 ? 4 : 8, 0, 0);
        pose_set_mode_2(obj);
        obj->state = (void (*)(struct Actor *))owner_moves_obj_spawn_child_b;
    }
}

/* Counts the object's timer down. When it runs out, plays action 4 if the owner has no target index
   (-1), else action 8, sets pose mode 2 and moves on to obj_spawn_child_a. */
void obj_anim_4_8_wait_b(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, (obj->owner)->part->slot == -1 ? 4 : 8, 0, 0);
        pose_set_mode_2(obj);
        obj->state = (void (*)(struct Actor *))obj_spawn_child_a;
    }
}
