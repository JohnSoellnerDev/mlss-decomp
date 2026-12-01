#include "global.h"
#include "ram_routines.h"

#define POSE_ANIM_DONE 0x08 /* ActorPose.flags: the current animation has finished */

struct ActorPose
{
    u8 filler0[0x0C];
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags; /* bit 3 (0x8): the pose's animation has played out */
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
    u8 filler2[0x11E - 0xEE];
    u16 unk11E;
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
    s32 (*handler5C)(struct ActorObj *);
    s32 (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    s32 link;
    u8 filler70[0x74 - 0x70];
    u8 byte74;
    u8 byte75;
    u8 filler76;
    u8 mode;
    u8 dir;
    u8 flags;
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

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

struct Flags79Bit0
{
    u8 bit0 : 1;
    u8 unk1 : 7;
};

struct PoseBits6
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 high : 1;
} __attribute__((packed));

struct Flags79Bit5
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 high2 : 2;
};

/* The child takes over bits 5 and 6 of the parent's flag byte at +0x77. */
static inline void copy_flags77_bits(struct ActorObj *obj, struct ActorObj *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
}

/* The spawned child takes over the kind and two flag bits of its parent. */
static inline void obj_child_flags(struct ActorObj *obj, struct ActorObj *child, u32 kind)
{
    ((struct Flags78Bits *)&child->dir)->kind = kind >> 5;
    copy_flags77_bits(obj, child);
}

s32 is_state_busy(void);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 part, u32 extra);
void set_slot_value(u32 id, s32 value);
void obj_release(struct ActorObj *obj);
void wait_for_index(struct ActorObj *obj);
void map_obj_wait_action2(struct ActorObj *obj);
void map_obj_place_at_base(struct ActorObj *obj);
void map_obj_place_owner_sprite(struct ActorObj *obj);
void obj_pose_active_action0_clear(struct ActorObj *obj);
void obj_pose_active_choose_motion(struct ActorObj *obj);
void pose_steps_obj_wait_ready_action2_b(struct ActorObj *obj);
void sound_stop_song(u32 song);
void map_obj_action5_spawn(struct ActorObj *obj);
void pose_steps_obj_pose_active_spawn_child(struct ActorObj *obj);
void obj_pose_active_action0c_timer8(struct ActorObj *obj);
void obj_pose_active_action8(struct ActorObj *obj);
void obj_pose_active_timer4_action9(struct ActorObj *obj);
void obj_pose_active_action6_timer1(struct ActorObj *obj);
void obj_pose_active_aim_part_action3(struct ActorObj *obj);
void obj_pos_x_dec_then_cull(struct ActorObj *obj);
void obj_pose_active_callback_clear_link(struct ActorObj *obj);
void obj_pose_active_action2(struct ActorObj *obj);
void obj_pose_active_timer_action7_effect(struct ActorObj *obj);
void obj_wait_ready_action2_external(struct ActorObj *obj);
void pose_steps_obj_pose_active_timer_action_d(struct ActorObj *obj);
void pose_steps_obj_index_zero_action4(struct ActorObj *obj);
s32 obj_query_link_slot_wait(struct ActorObj *obj);
void obj_timer_down_then_idle(struct ActorObj *obj);
void obj_pose_active_action5(struct ActorObj *obj);
void obj_pose_active_timer_action_a(struct ActorObj *obj);
void obj_pose_active_spawn_child_b(struct ActorObj *obj);
void obj_move_and_cull(struct ActorObj *obj);
void start_motion(struct ActorObj *obj);
void obj_list_push_default(struct ActorObj *obj);
u32 lookup_link_slot(struct ActorObj *obj);
s32 query_contact(struct ActorObj *obj);
u32 partner_link_update(struct ActorObj *obj, u32 partner, u32 mode);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
u32 effect_from_table_obj(struct ActorObj *obj, u32 id);
extern u32 gUnk_03000E3C;
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void map_obj_action4_wait(struct ActorObj *obj);
void map_obj_settle_count(struct ActorObj *obj);
void obj_index_zero_reset_x(struct ActorObj *obj);
void obj_list_remove(struct ActorObj *obj);
void obj_advance_x_until_param(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void on_arrive(struct ActorObj *obj);
void obj_pose_active_action1_timer8(struct ActorObj *obj);
void obj_index_zero_setup_action4(struct ActorObj *obj);
void obj_index_zero_slot_action4(struct ActorObj *obj);
void obj_index_zero_slot_action4_b(struct ActorObj *obj);
s32 obj_query_part_start_motion(struct ActorObj *obj);
void obj_part_ba_zero_finish(struct ActorObj *obj);
void obj_slide_step_then_wrap(struct ActorObj *obj);
s32 obj_query_part_place_and_finish(struct ActorObj *obj);
s32 obj_place_sprite_1118_and_finish(struct ActorObj *obj, u32 a);
void map_obj_spawn_child(struct ActorObj *obj);
void obj_timer_down_action7_then_idle(struct ActorObj *obj);
void obj_arc_step_timer(struct ActorObj *obj);
void obj_drift_fast(struct ActorObj *obj);
void obj_drift_slow(struct ActorObj *obj);
s32 obj_query_part_settle(struct ActorObj *obj);
void obj_pose_active_action5_then_spawn(struct ActorObj *obj);

/* Waits while query_contact reports a contact (returns it). Otherwise the object leaves its
   list and starts an absolute motion to its stored target (param9C/paramA0) at speed 0x300,
   with sprite action 7, and then runs obj_index_zero_reset_x. Returns 0. */
s32 obj_query_part_start_motion(struct ActorObj *obj)
{
    s32 found;

    found = query_contact(obj);
    if (found != 0)
        return found;
    obj_list_remove(obj);
    ((struct PoseBits6 *)&obj->pose->unk11)->bit6 = 0;
    obj->targetX = obj->param9C;
    obj->targetY = obj->paramA0;
    ((struct Flags79Bit5 *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x300;
    obj->motionStart = found;
    start_motion(obj);
    sprite_set_action(obj, 7, 0, 0);
    obj->state = obj_index_zero_reset_x;
    return 0;
}

/* State step for the effect object: releases it once its part's valueBA counter has run down to 0. */
void obj_part_ba_zero_finish(struct ActorObj *obj)
{
    if (obj->part->valueBA == 0)
    {
        obj_release(obj);
    }
}

/* Slides obj left: dx (its leftward speed) grows by 0x10, or 0x13 when dy is 0, and posX moves by
 * dx each frame. Once posX passes param9C the object stops there, loses its dh, plays action 8 and
 * its state becomes obj_pose_active_callback_clear_link. */
void obj_advance_x_until_param(struct ActorObj *obj)
{
    if (obj->dy != 0)
    {
        *(u16 *)&obj->dx += 0x10;
    }
    else
    {
        *(u16 *)&obj->dx += 0x13;
    }
    obj->posX -= obj->dx;
    if (obj->posX < obj->param9C)
    {
        obj->dh = 0;
        obj->posX = obj->param9C;
        sprite_set_action(obj, 8, 0, 0);
        obj->state = obj_pose_active_callback_clear_link;
    }
}

/* Once the pose's animation has played out, plays action 5 and moves on to
 * pose_steps_obj_pose_active_spawn_child, which launches the child. */
void obj_pose_active_action5_then_spawn(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = pose_steps_obj_pose_active_spawn_child;
    }
}

/* Sets up a slow drift that follows the owner's part target, then waits for the ready action. Same as
   obj_setup_owner_target_drift, but with dy 1, which makes the object drift slowly (obj_drift_slow). */
s32 unknown_part_steps_08060620(struct ActorObj *obj)
{
    obj->dx = 0x100;
    obj->targetX = obj->owner->part->targetX;
    obj->targetY = obj->owner->part->targetY;
    obj->param9C = obj->posX;
    obj->paramA0 = obj->posY;
    obj->dy = 1;
    obj->state = obj_wait_ready_action2_external;
    return 1;
}

/* Starts a drift toward the owner part's target: the object keeps its current position as its
   stored home (param9C / paramA0), moves at x speed 0x100 and no y speed, and then waits for the
   ready action 2 handler. Always returns 1. */
s32 obj_setup_owner_target_drift(struct ActorObj *obj)
{
    obj->dx = 0x100;
    obj->targetX = obj->owner->part->targetX;
    obj->targetY = obj->owner->part->targetY;
    obj->param9C = obj->posX;
    obj->paramA0 = obj->posY;
    obj->dy = 0;
    obj->state = obj_wait_ready_action2_external;
    return 1;
}

/* Moves a flying object one frame: its height drops by 0x20 (gravity) and it is released once it is past
   the bottom edge (screen y above 0x110) or the left edge (screen x below -0x10). */
void obj_move_and_cull(struct ActorObj *obj)
{
    s32 sx;
    s32 sy;
    s32 sz;

    obj->posX = obj->baseX - obj->dx;
    obj->posH = obj->baseH - obj->dh;
    obj->dh += 0x20;
    sx = obj->posX / 0x100;
    sy = obj->posY / 0x100;
    sz = obj->posH / 0x100;
    offset_three_words_camera(&sx, &sy, &sz, 0);
    if (sy > 0x110)
    {
        obj_release(obj);
    }
    else if (sx < -0x10)
    {
        obj_release(obj);
    }
}

/* Object state after obj_query_part_start_motion has started its move: once the object is back at
   index 0, parks it at its target column (param9C): sets pose flag 0x40, zeroes dh, plays sprite
   action 8 and hands over to obj_pose_active_callback_clear_link. */
void obj_index_zero_reset_x(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        s32 poseBits = obj->pose->unk11;

        poseBits |= 0x40;
        obj->pose->unk11 = poseBits;
        obj->dh = 0;
        obj->posX = obj->param9C;
        sprite_set_action(obj, 8, 0, 0);
        obj->state = obj_pose_active_callback_clear_link;
    }
}

/* Once the pose's animation has finished (POSE_ANIM_DONE), runs the object's on-arrive handler (handler68,
   if one is set) and clears its link. */
void obj_pose_active_callback_clear_link(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        void (*onArrive)(struct ActorObj *) = obj->handler68;

        if (onArrive != 0)
        {
            onArrive(obj);
        }
        obj->link = 0;
    }
}

/* Waits until the world is free (is_state_busy() is 0), then sets the sprite to action 2 and moves on to map_obj_place_owner_sprite. */
void obj_wait_ready_action2_external(struct ActorObj *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = map_obj_place_owner_sprite;
    }
}

/* Actor state: once the pose's flag 8 is set, moves towards a spot next to the owner's part chosen by the
 * mode in param9C (0: 0x18 px ahead, 1: 0x40 px ahead, 2: at its x one row further), plays sound 0x5C and
 * continues with the state for that mode. */
void obj_pose_active_choose_motion(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        struct ActorPart *ownerPart;
        s32 mode;
        void (*nextState)(struct ActorObj *);

        switch (obj->param9C)
        {
        case 0:
            obj->targetX = (ownerPart = obj->owner->part)->targetX + 0x1800;
            obj->targetY = ownerPart->targetY - 2;
            obj->targetH = ownerPart->targetH;
            break;
        case 1:
            obj->targetX = (ownerPart = obj->owner->part)->targetX + 0x4000;
            obj->targetY = ownerPart->targetY - 2;
            obj->targetH = ownerPart->targetH;
            break;
        case 2:
            obj->targetX = (ownerPart = obj->owner->part)->targetX;
            obj->targetY = ownerPart->targetY + 2;
            obj->targetH = ownerPart->targetH;
            break;
        }
        ((struct Flags79Bit5 *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 3, 0, 0);
        mode = obj->param9C;
        if (mode == 0)
        {
            set_slot_value(0x5C, -1);
            nextState = obj_index_zero_setup_action4;
        }
        else if (mode == 1)
        {
            set_slot_value(0x5C, -1);
            nextState = obj_index_zero_slot_action4_b;
        }
        else
        {
            set_slot_value(0x5C, -1);
            nextState = obj_index_zero_slot_action4;
        }
        obj->state = nextState;
    }
}

/* Actor state: once the pose's flag 8 (animation done) is set, plays action 0xB and fires a projectile
 * (type 0x410E) 16 px left of and 8 px above its base. The projectile flies left from
 * obj_pose_active_action1_timer8, shares the actor's link, owner and byte74, and bursts with effect
 * 0x1118 on a hit or 0x110F when it finds no contact. Plays sound 0x114, then aims with
 * obj_pose_active_aim_part_action3. */
void obj_pose_active_spawn_child_b(struct ActorObj *obj)
{
    struct ActorObj *shot;

    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        shot = obj_spawn(obj->part, 0x410E, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100,
                         obj->baseH / 0x100 + 8, ((struct PoseBits6 *)&obj->pose->unk11)->bit6, 1);
        obj->child = shot;
        ((struct Flags79Bit0 *)&shot->flags)->bit0 = 1;
        copy_flags77_bits(obj, shot);
        shot->state = obj_pose_active_action1_timer8;
        shot->handler68 = on_arrive;
        shot->link = obj->link;
        shot->owner = obj->owner;
        obj_list_push_default(shot);
        shot->handler58 = obj_place_sprite_1118_and_finish;
        shot->handler5C = obj_query_part_place_and_finish;
        shot->byte74 = obj->byte74;
        set_slot_value(0x114, -1);
        obj->state = obj_pose_active_aim_part_action3;
    }
}

/* Handler of a shot in flight (handler5C): while query_contact finds something, returns the contact. Once it
 * finds none, plays the miss effect (0x110F) at the shot's base and releases it, returning 0. */
s32 obj_query_part_place_and_finish(struct ActorObj *obj)
{
    s32 contact = query_contact(obj);
    s32 ret;

    if (contact == 0)
    {
        effect_spawn_at(0x110F, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj_release(obj);
        ret = 0;
    }
    else
    {
        ret = contact;
    }
    return ret;
}

/* Shot handler: links the partner with mode 0xFF, spawns effect 0x1118 at the object's
   position (base position in whole pixels), then releases the object. Returns 0. */
s32 obj_place_sprite_1118_and_finish(struct ActorObj *obj, u32 partner)
{
    partner_link_update(obj, partner, 0xFF);
    effect_spawn_at(0x1118, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    obj_release(obj);
    return 0;
}

/* Moves the object 0x166 units left each frame. When its pose has flag 8 set, the object switches to
   action 1 with a timer of 8 and to obj_pos_x_dec_then_cull, which keeps moving it left until it
   is off the screen and releases it. */
void obj_pose_active_action1_timer8(struct ActorObj *obj)
{
    obj->posX -= 0x166;
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->timer = 8;
        obj->state = obj_pos_x_dec_then_cull;
    }
}

/* For the object in index slot 0: stop song 0x5C, switch to sprite action 4 and move on to obj_pose_active_action0c_timer8. */
void obj_index_zero_slot_action4(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x5C);
        sprite_set_action(obj, 4, 0, 0);
        obj->state = obj_pose_active_action0c_timer8;
    }
}

/* Runs for the object in slot 0: stops song 0x5C, sets sprite action 4 and moves on to obj_pose_active_action8. */
void obj_index_zero_slot_action4_b(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x5C);
        sprite_set_action(obj, 4, 0, 0);
        obj->state = obj_pose_active_action8;
    }
}

/* Aim step of an active pose, run when the pose's flag 0x8 is set: the object takes the
   aim target from its part, switches to sprite action 3 and starts a motion at speed 0x180
   towards it. The state then moves on to pose_steps_obj_index_zero_action4. */
void obj_pose_active_aim_part_action3(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetH = obj->part->targetH;
        ((struct Flags79Bit5 *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = pose_steps_obj_index_zero_action4;
    }
}

/* Setup step for an object at index 0: stops song 0x5C, puts the object on the default list, makes
 * obj_query_link_slot_wait its handler, switches to sprite action 4 and moves on to
 * obj_pose_active_action5. Other objects are left alone. */
void obj_index_zero_setup_action4(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x5C);
        obj_list_push_default(obj);
        obj->handler60 = obj_query_link_slot_wait;
        sprite_set_action(obj, 4, 0, 0);
        obj->state = obj_pose_active_action5;
    }
}

/* Returns the object's link slot. When none is free (slot 0), the object clears its index,
   switches to action 1 and waits 30 frames before going idle; it returns 0 then. */
s32 obj_query_link_slot_wait(struct ActorObj *obj)
{
    s32 slot = lookup_link_slot(obj);
    s32 result;

    if (slot == 0)
    {
        obj->index = slot;
        sprite_set_action(obj, 1, 0, 0);
        obj->timer = 0x1E;
        obj->state = obj_timer_down_then_idle;
        result = 0;
    }
    else
    {
        result = slot;
    }
    return result;
}

/* Step handler: sets the object's param9C mode to 2 and switches it to the ready-wait state
 * (pose_steps_obj_wait_ready_action2_b). Returns 1 (step done). Its siblings use modes 1 and 0. */
s32 unknown_part_steps_08060bd8(struct ActorObj *obj)
{
    obj->param9C = 2;
    obj->state = pose_steps_obj_wait_ready_action2_b;
    return 1;
}

/* Puts the object into wait mode 1 (param9C = 1) and hands it to pose_steps_obj_wait_ready_action2_b. Returns 1. */
s32 pose_steps_obj_wait_mode1(struct ActorObj *obj)
{
    obj->param9C = 1;
    obj->state = pose_steps_obj_wait_ready_action2_b;
    return 1;
}

/* Step handler: sets the object's param9C wait mode to 0 and switches it to the ready-wait state
 * (pose_steps_obj_wait_ready_action2_b). Returns 1 (step done). */
s32 pose_steps_obj_wait_mode0(struct ActorObj *obj)
{
    obj->param9C = 0;
    obj->state = pose_steps_obj_wait_ready_action2_b;
    return 1;
}

/* Moves the object left by 0x166 (posX is 8.8 fixed point, so x >> 8 is whole pixels) and
 * releases it once it is 32 pixels past the left edge. */
void obj_pos_x_dec_then_cull(struct ActorObj *obj)
{
    s32 oldX = obj->posX;
    s32 x = obj->posX = oldX + -0x166;

    if (x < 0)
        x = oldX - 0x67;
    if ((x >> 8) <= -0x20)
        obj_release(obj);
}
