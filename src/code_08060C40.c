#include "global.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"
#include "actor/actor_motion.h"
#include "actor/map_obj_orbit.h"
#include "actor/pose_steps.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"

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
    u8 filler2[0x11E - 0xEE];
    u16 unk11E;
};

void wait_for_index(struct ActorObj *obj);
u32 lookup_link_slot(struct ActorObj *obj);
s32 query_contact(struct ActorObj *obj);
u32 effect_from_table_obj(struct ActorObj *obj, u32 id);
/* The effect object most recently started by effect_from_table_obj (kept by the pose and jump states). */
extern u32 gUnk_03000E3C;
void on_arrive(struct ActorObj *obj);

/* Pose-active step: once the pose's flag bit 8 is set, switches the sprite to action 0xC, starts an
   8-frame timer and hands the object over to pose_steps_obj_pose_active_timer_action_d. */
void obj_pose_active_action0c_timer8(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        obj->timer = 8;
        obj->state = pose_steps_obj_pose_active_timer_action_d;
    }
}

/* Pose-active step: once the pose's flag bit 8 is set, switches the sprite to action 8 and
   hands the object over to obj_pose_active_timer4_action9. */
void obj_pose_active_action8(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = obj_pose_active_timer4_action9;
    }
}

/* Pose-steps state: for the object with index 0, plays sprite action 4 and hands the object over to
 * obj_pose_active_action0_clear. Other indices do nothing. */
void pose_steps_obj_index_zero_action4(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = obj_pose_active_action0_clear;
    }
}

/* While the object's pose has flag 8 set, plays sprite action 5 and moves it on to the action 6 timer state. */
void obj_pose_active_action5(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = obj_pose_active_action6_timer1;
    }
}

/* Waits until the world is free (is_state_busy() is 0), then starts the ready action (2) on the
 * object and moves its state on to obj_pose_active_choose_motion. */
void pose_steps_obj_wait_ready_action2_b(struct ActorObj *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = obj_pose_active_choose_motion;
    }
}

/* Counts the object's timer down one frame. Once it reaches zero, the object goes back to
 * wait_for_index. */
void obj_timer_down_then_idle(struct ActorObj *obj)
{
    s32 frames = obj->timer;

    frames--;
    obj->timer = frames;
    if ((s16)frames <= 0)
    {
        obj->state = wait_for_index;
    }
}

/* Counts down the object's timer while its pose is active. When it runs out, the object plays
 * sound 0x83, does action 0xD and moves on to obj_pose_active_action2. */
void pose_steps_obj_pose_active_timer_action_d(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((s16)timer < 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
            set_slot_value(0x83, -1);
            obj->state = obj_pose_active_action2;
        }
    }
}

/* While the pose's flag bit 3 is set, sets the timer to 4, plays action 9 and effect 0x10F5 at the
 * object's base position, and switches to obj_pose_active_timer_action_a. */
void obj_pose_active_timer4_action9(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        obj->timer = 4;
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        effect_spawn_at(0x10F5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->state = obj_pose_active_timer_action_a;
    }
}

/* When the pose's flags have 0x08 set, puts the sprite into action 0 and clears the object's state. */
void obj_pose_active_action0_clear(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Pose-active step: once the pose's flag bit 8 is set, switches the sprite to action 2 and hands
 * the object over to obj_pose_active_aim_part_action3. */
void obj_pose_active_action2(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = obj_pose_active_aim_part_action3;
    }
}

/* While the pose's flag 8 is set, plays action 6 and arms a 1-frame timer; the next state is
 * obj_pose_active_timer_action7_effect. */
void obj_pose_active_action6_timer1(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->timer = 1;
        obj->state = obj_pose_active_timer_action7_effect;
    }
}

/* While the pose's active flag (bit 3) is set, counts the object's timer down; when it runs out,
 * plays the spawn action, spawns effect 0x1107 at the object and moves on to obj_pose_active_spawn_child_b. */
void obj_pose_active_timer_action_a(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((s16)timer < 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
            effect_spawn_at(0x1107, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
            obj->state = obj_pose_active_spawn_child_b;
        }
    }
}

/* While the pose's active flag (bit 3) is set, counts the object's timer down; when it runs out,
 * plays action 7, starts effect 0x1428 (kept in gUnk_03000E3C), waits on the link slot, clears
 * slot 0x83 and moves on to obj_pose_active_action2. */
void obj_pose_active_timer_action7_effect(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((s16)timer < 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
            gUnk_03000E3C = effect_from_table_obj(obj, 0x1428);
            obj->handler60 = (void (*))obj_query_link_slot_wait;
            set_slot_value(0x83, -1);
            obj->state = obj_pose_active_action2;
        }
    }
}

/* Once no state is busy: joins the object list, plays sound 0xD8 and jumps (action 5, dust effect
 * 0x120A) to the owner's target X/Y at its own target height. The jump takes one frame per 2 px of
 * distance and peaks 16 px up (0x1000) halfway; obj_arc_step_timer flies it. */
void obj_wait_ready_setup_motion(struct ActorObj *obj)
{
    s32 busy = is_state_busy();

    if (busy == 0)
    {
        s32 distX;
        s32 distY;
        s32 dist;
        s32 frames;
        s32 curve;
        struct ActorObj *owner;

        obj_list_push_default((struct SpriteObj *)obj);
        set_slot_value(0xD8, -1);
        owner = obj->owner;
        obj->targetX = owner->part->targetX;
        obj->targetY = owner->part->targetY;
        obj->targetH = obj->part->targetH;
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        obj->dh = obj->baseH / 0x100;
        distX = obj->targetX - obj->baseX;
        distY = obj->targetY - obj->baseY;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distX * distX + distY * distY);
        if (dist < 0)
        {
            dist += 0x1FF;
        }
        frames = dist >> 9;
        curve = 0x1000 / ((frames / 2) * (frames / 2));
        if (curve == 1)
        {
            curve = 2;
        }
        obj->param9C = -curve;
        obj->paramA0 = frames;
        obj->paramA4 = distX;
        obj->paramA8 = distY;
        obj->timer = busy;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        effect_spawn_at(0x120A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->state = obj_arc_step_timer;
    }
}
