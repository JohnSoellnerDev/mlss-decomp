#include "global.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"
#include "struct/flags79_bits.h"
#include "struct/actor_world.h"
#include "struct/flags77_bits.h"
#include "struct/chain_node.h"
#include "actor/actor_motion.h"
#include "actor/anchor_slide.h"
#include "actor/speed_move.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler1[0xEC - 0xE4];
    s16 unkEC;
    u8 filler2[0xF6 - 0xEE];
    s16 unkF6;
};

extern struct ActorWorld *gWorld;

extern u16 gUnk_03000E80[];
extern u16 gUnk_03000E98[];

u32 lookup_link_slot(struct ActorObj *obj);
u32 mt19937_next(void);
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
void wait_for_index(struct ActorObj *obj);


/* Binds the object to a part with partner_link_update, then makes scroll_obj_out_and_free its next state. */
u32 bind_part_then_step(struct ActorObj *obj, u32 part)
{
    u32 result = partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)part, 0xFF);
    obj->state = scroll_obj_out_and_free;
    return result;
}

/* Scrolls the object off the screen: its speed (paramA0) grows by 0x14 each frame, and it moves
 * left (param9C == 0) or right by that speed. Once it is past the screen edge, it is removed from
 * the object list and freed. */
void scroll_obj_out_and_free(struct ActorObj *obj)
{
    s32 speed = obj->paramA0 + 0x14;
    s32 newX;
    s32 screenX;

    obj->paramA0 = speed;
    if (obj->param9C == 0)
    {
        newX = obj->posX - speed;
        obj->posX = newX;
        if (newX < 0)
        {
            newX += 0xFF;
        }
        screenX = newX >> 8;
        if (screenX > -0x20)
        {
            goto done;
        }
    }
    else
    {
        newX = obj->posX + speed;
        obj->posX = newX;
        if (newX < 0)
        {
            newX += 0xFF;
        }
        if ((newX >> 8) <= 0xFF)
        {
            goto done;
        }
    }
    obj_list_remove((struct SpriteObj *)obj);
    obj_release((struct PoolObj *)obj);
done:;
}

/* Counts the actor's timer down one frame; once it reaches zero, the actor moves to
 * scroll_obj_out_and_free, which scrolls it off screen and frees it. */
void timer_then_step_2b35(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        obj->state = scroll_obj_out_and_free;
    }
}

/* Once the object is index 0 of its group, starts its 30-frame timer and moves on to
   timer_spawn_grandchild, which counts the timer down. */
void timer_30_when_idle(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        obj->timer = 30;
        obj->state = timer_spawn_grandchild;
    }
}

/* Counts the frames in dx. At frame 20 and 70 it sets the slot flags 0x6C and 0xA7 for the
 * game's sound/event code. Once the pose's animation is done it plays action 3 on the actor
 * and its child, stops song 0x6C and hands over to place_and_move_fixed. */
void count_dx_and_notify(struct ActorObj *obj)
{
    obj->dx++;
    if ((s16)obj->dx == 0x46)
    {
        set_slot_value(0xA7, -1);
    }
    if ((s16)obj->dx == 0x14)
    {
        set_slot_value(0x6C, -1);
    }
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0x40B7, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 3, 0, 0);
        obj->state = place_and_move_fixed;
        sound_stop_song(0x6C);
    }
}

/* Returns the object's link slot when lookup_link_slot finds one. Otherwise the object sets its target
 * height to 0x300, moves on to reset_height_motion and returns 0. */
u32 lookup_part_b_then_step(struct ActorObj *obj)
{
    u32 slot = lookup_link_slot(obj);
    if (slot == 0)
    {
        obj->targetH = 0x300;
        obj->state = reset_height_motion;
        return 0;
    }
    return slot;
}

/* If the pose's flag 0x08 is set, releases the child and moves the actor to its part's target position
 * (height from the base), then waits for the next index. */
void remove_child_and_move(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        struct ActorPart *part;
        s32 flags;

        sprite_set_action((struct SpriteObj *)obj, 2, 0x40B3, 0);
        obj_release((struct PoolObj *)obj->child);
        obj->targetX = (part = obj->part)->targetX;
        obj->targetY = part->targetY;
        obj->targetH = obj->baseH;
        obj->motionSpeed = 0x200;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = wait_for_index;
    }
}

/* While the pose's flag 8 is set, counts the actor's timer down; at zero, plays action 5
   on the actor (with 0x40B4) and on its child, then hands over to spawn_slot_sprite. */
void timer_then_anim5(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0x40B4, 0);
            sprite_set_action((struct SpriteObj *)obj->child, 5, 0, 0);
            obj->state = (void (*)(struct ActorObj *))spawn_slot_sprite;
        }
    }
}

/* Arms the state that follows the slot after its action 0x2F plays (slot_anim_2f_then_follow); returns 1 (done). */
s32 arm_slot_anim_2f_then_follow(struct ActorObj *obj)
{
    obj->state = slot_anim_2f_then_follow;
    return 1;
}

/* Puts the actor into the slot-animation state that runs the 0x2f animation, then the 0x2e0d step. Returns 1. */
s32 arm_slot_anim_2f_then_step_2e0d(struct ActorObj *obj)
{
    obj->state = slot_anim_2f_then_step_2e0d;
    return 1;
}

/* Plays action 0x2F on the first partner's actor body (partners[0] + 8), then hands obj to
 * slot_follow_move. */
void slot_anim_2f_then_follow(struct ActorObj *obj)
{
    struct ActorObj *slot = (struct ActorObj *)(gWorld->partners[0] + 8);

    sprite_set_action((struct SpriteObj *)slot, 0x2F, 0, 0);
    obj->state = slot_follow_move;
}

/* Plays sprite action 0x2F on the first partner's sprite (the partner block at +8),
   then moves the object on to slide_to_anchor_start. */
void slot_anim_2f_then_step_2e0d(struct ActorObj *obj)
{
    sprite_set_action((struct SpriteObj *)(gWorld->partners[0] + 8), 0x2F, 0, 0);
    obj->state = slide_to_anchor_start;
}

/* Once the first partner's pose has its flag 8 set (its animation is done), sends obj to a point 0x4000
   to the right of that partner's slot, at speed 0x100 with flag 0x20 in flags79; the slot changes to
   action 0x30 and obj to action 2, and obj then waits in action16_when_index_zero. */
void slot_follow_move(struct ActorObj *obj)
{
    struct ActorObj *slot = (struct ActorObj *)(gWorld->partners[0] + 8);
    s32 flags;

    if (slot->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)slot, 0x30, 0, 0);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->targetX = slot->posX + 0x4000;
        obj->targetY = slot->posY;
        obj->targetH = obj->baseH;
        obj->motionSpeed = 0x100;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = action16_when_index_zero;
    }
}

/* Once the first partner (gWorld->partners[0]) is in its pose (flag 8), makes it play action 0x30 and
 * this object action 2, then slides this object to 64 px right of the partner, at its height, and
 * waits in begin_fx_wait. */
void slide_to_anchor_start(struct ActorObj *obj)
{
    struct ActorObj *partner = (struct ActorObj *)(gWorld->partners[0] + 8);
    s32 flags;

    if (partner->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)partner, 0x30, 0, 0);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->targetX = partner->posX + 0x4000;
        obj->targetY = partner->posY;
        obj->targetH = obj->baseH;
        obj->motionSpeed = 0x100;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = begin_fx_wait;
    }
}

/* State that waits for obj->index to reach 0. Then the sprite plays action 0x16 and the object moves on
 * to spawn_child_and_place. */
void action16_when_index_zero(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x16, 0, 0);
        obj->state = spawn_child_and_place;
    }
}

/* First step of the effect wait: once the index has run out, plays effect 0x2222 at the
 * actor's base position, then moves on to advance_offset_then_notify. */
void begin_fx_wait(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x13, 0, 0);
        effect_spawn_at(0x2222, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->state = advance_offset_then_notify;
        obj->dx = index;
    }
}

/* Counts obj->dx up by one each call. At 55 it clears slot 0x9D. Once the pose is done, obj plays
   action 0x14, its partner (gWorld->partners[0]) plays action 0 with 0x40AE, and the state moves
   on to pose_action15_then_exit. */
void advance_offset_then_notify(struct ActorObj *obj)
{
    obj->dx++;
    if ((s16)obj->dx == 0x37)
    {
        set_slot_value(0x9D, -1);
    }
    if (obj->pose->flags & 8)
    {
        struct ActorObj *partner = (struct ActorObj *)(gWorld->partners[0] + 8);

        sprite_set_action((struct SpriteObj *)obj, 0x14, 0, 0);
        sprite_set_action((struct SpriteObj *)partner, 0, 0x40AE, 0);
        obj->state = pose_action15_then_exit;
    }
}

/* Once the pose's flag 8 is set, switches the sprite to action 0x15 and hands the object over to spawn_child_and_arm. */
void pose_action15_then_exit(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x15, 0, 0);
        obj->state = (void (*)(struct ActorObj *))spawn_child_and_arm;
    }
}
