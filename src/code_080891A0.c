#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/pose.h"
#include "struct/rec.h"
#include "struct/actor.h"

void sprite_set_action(struct Actor *obj, u32 action, u32 arg, u32 extra);
void start_motion(struct Actor *obj);
void obj_list_remove(struct Actor *obj);
void obj_list_push_default(struct Actor *obj);
void sound_stop_song(u32 song);
void set_slot_value(u32 id, s32 value);
void wait_for_index(struct Actor *obj);
void countdown_then_move_2800(struct Actor *obj);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct Actor *owner);
void timed_move_3000(struct Actor *obj);
void timed_move_3800(struct Actor *obj);
void state_stack_fall_step(struct Actor *obj);

/* Starts a motion toward the owner's data target at speed 0x200, with the rebuild flag set. It also sets the timer from
   unk9C, adds the object to the default list, plays action 7, clears the pose mode, stops song 0x81, sets slot 0x83 to -1,
   and then waits in timed_move_3000. */
void setup_motion_from_owner(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->targetX = ((struct Rec *)owner->data)->targetX;
    obj->targetY = ((struct Rec *)owner->data)->targetY;
    obj->targetH = obj->baseH;
    ((struct FlagsBits *)&obj->flags)->rebuild = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);
    obj->step = obj->param9C;
    obj_list_push_default(obj);
    sprite_set_action(obj, 7, 0, 0);
    ((struct PoseFlagsBits *)&obj->pose->flags)->mode = 0;
    sound_stop_song(0x81);
    set_slot_value(0x83, -1);
    obj->state = timed_move_3000;
}

/* Counts down the actor's timer while it waits at index 0. When it runs out, the actor leaves its
 * list and moves 0x3000 along X from its base position, then waits for its index. */
void timed_move_3000(struct Actor *obj)
{
    u32 index = obj->index;

    if (index == 0)
    {
        obj->step--;
        if ((s16)obj->step <= 0)
        {
            obj_list_remove(obj);
            obj->targetX = obj->baseX + 0x3000;
            obj->targetY = obj->baseY;
            obj->targetH = obj->baseH;
            ((struct FlagsBits *)&obj->flags)->rebuild = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion(obj);
            sprite_set_action(obj, 2, 0, 0);
            ((struct PoseFlagsBits *)&obj->pose->flags)->mode = 0;
            obj->state = wait_for_index;
        }
    }
}

struct Actor *obj_spawn(void *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void slide_x_timed(struct Actor *obj);
void approach_contact(struct Actor *obj);
void approach_slot(struct Actor *obj);
void on_arrive(struct Actor *obj);
void on_arrive_if_posed(struct Actor *obj);

/*
 * Spawns object 0x4004 32 px behind and 14 px above the actor's base position (mirrored like the
 * actor's pose), hands it the actor's link, owner, flags77 bits 5/6 and parameters, and lets it
 * slide 1 px left before slide_left_cull takes over. Plays effect 0xBDA at the actor, switches it
 * to action 3 and waits in on_arrive_if_posed.
 */
void spawn_pose_child(struct Actor *obj)
{
    struct Actor *child;

    /* positions are 24.8 fixed point; spawning works in whole pixels. The 6th argument is the
       pose's mirror bit (flags11 bit 6). */
    child = obj_spawn(obj->data, 0x4004, obj->baseX / 0x100 - 0x20, obj->baseY / 0x100,
                      obj->baseH / 0x100 + 0xE, ((u32)obj->pose->flags11 << 25) >> 31, 1);
    obj->child = child;
    ((struct Flags78Bits *)&child->flags78)->kind = 1;
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
    child->state = slide_x_timed;
    child->callback = on_arrive;
    child->anim = obj->anim;
    child->owner = obj->owner;
    obj_list_push_default(child);
    child->field5C = (s32)approach_contact;
    child->cb60 = (u32 (*)())approach_slot;
    child->dx = -0x100;
    child->step = 0;
    child->param9C = obj->param9C;
    child->paramA0 = obj->paramA0;
    child->paramA4 = obj->paramA4;
    child->buttons = obj->buttons;
    child->tag = 0xFF;
    effect_spawn_at(0xBDA, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    sprite_set_action(obj, 3, 0, 0);
    obj->anim = 0;
    obj->state = on_arrive_if_posed;
}

/*
 * Starts the wait before the actor's walk to the owner's data target: sets the motion (speed
 * angleOfs px per frame, rebuild flag), plays action 4, sets the countdown timer to 16 and hands
 * over to countdown_then_move_2800.
 */
void begin_countdown(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->state = countdown_then_move_2800;
    obj->targetX = ((struct Rec *)owner->data)->targetX;
    obj->targetY = ((struct Rec *)owner->data)->targetY;
    obj->targetH = obj->baseH;
    ((struct FlagsBits *)&obj->flags)->rebuild = 1;
    obj->motionSpeed = obj->paramA0 << 8;
    obj->motionStart = 0;
    start_motion(obj);
    obj->step = 0x10;
    sprite_set_action(obj, 4, 0, 0);
    ((struct PoseFlagsBits *)&obj->pose->flags)->mode = 0;
    obj->state = countdown_then_move_2800;
}

/*
 * Once the actor is first in its index (index 0), counts timer down. When it runs out, stops song
 * 0x81, takes the actor off the object list and walks it 0x2800 along X (speed 0x400) with action 2.
 * The pose's mode is cleared and the actor waits in wait_for_index.
 */
void countdown_then_move_2800(struct Actor *obj)
{
    u32 index = obj->index;

    if (index == 0)
    {
        obj->step--;
        if ((s16)obj->step <= 0)
        {
            sound_stop_song(0x81);
            obj_list_remove(obj);
            obj->targetX = obj->baseX + 0x2800;
            obj->targetY = obj->baseY;
            obj->targetH = obj->baseH;
            ((struct FlagsBits *)&obj->flags)->rebuild = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion(obj);
            sprite_set_action(obj, 2, 0, 0);
            ((struct PoseFlagsBits *)&obj->pose->flags)->mode = 0;
            obj->state = wait_for_index;
        }
    }
}

/* Starts a jump for the first actor of a group (index 0; other indices do nothing): aims it 0x3000 to the
   right of its owner's target point, rebuilds its motion, gives it an upward speed of 0x300, plays action 5,
   stops song 0x81, sets slot 0x84 to -1, and hands over to state_stack_fall_step. */
void start_jump(struct Actor *obj)
{
    u32 index = obj->index;

    if (index == 0)
    {
        struct Actor *owner = obj->owner;

        obj->targetX = ((struct Rec *)owner->data)->targetX + 0x3000;
        obj->targetY = ((struct Rec *)owner->data)->targetY;
        obj->targetH = obj->baseH;
        ((struct FlagsBits *)&obj->flags)->rebuild = 1;
        obj->motionSpeed = index;
        obj->motionStart = obj->paramA4;
        start_motion(obj);
        obj->dh = 0x300;
        sprite_set_action(obj, 5, 0, 0);
        sound_stop_song(0x81);
        set_slot_value(0x84, -1);
        obj->state = state_stack_fall_step;
    }
}

/*
 * The jump started by start_jump: each frame gravity (0x5E) is taken off the vertical speed dh
 * and the height follows it, not going below the floor (data->targetH). Once the jump's move has
 * ended (index 0), the actor lands, heads back to its owner's spot at angleOfs px per frame with
 * action 4 and sound 0x81, and goes on with timed_move_3800.
 */
void state_stack_fall_step(struct Actor *obj)
{
    struct Rec *data = (struct Rec *)obj->data;
    u16 *vspeed = (u16 *)&obj->dh;
    u32 index;

    *vspeed = *vspeed - 0x5E;
    obj->h += obj->dh;
    if (obj->h < data->targetH)
        obj->h = data->targetH;
    index = obj->index;
    if (index == 0)
    {
        struct Actor *owner = obj->owner;

        *vspeed = index; // 0
        obj->h = ((struct Rec *)obj->data)->targetH;
        obj->targetX = ((struct Rec *)owner->data)->targetX;
        obj->targetY = ((struct Rec *)owner->data)->targetY;
        obj->targetH = obj->baseH;
        ((struct FlagsBits *)&obj->flags)->rebuild = 1;
        obj->motionSpeed = obj->paramA0 << 8;
        obj->motionStart = index; // 0
        start_motion(obj);
        sprite_set_action(obj, 4, 0, 0);
        set_slot_value(0x81, -1); // plays sound 0x81
        obj->state = timed_move_3800;
    }
}
