/* State machine of battle action parts: placing, arcs and throws, and their progress waits. */

#include "global.h"
#include "struct/action_record.h"
#include "struct/action_obj.h"
#include "struct/action_flag_bits.h"
#include "struct/action_part.h"
#include "struct/half_bit0.h"
#include "struct/half_bit4.h"
#include "battle/action_part_states.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "system/ram_routines.h"

/* State: once the record's animation ends, takes the owner's timer minus one and moves to the
 * owner's part target, 0x2A px right (variant set, then wait_move_then_place_base_b; its height
 * is divided by 0x1000, not 0x100) or 0x22 px right (wait_move_then_action_15), at speed `scale`.
 * Plays action 5, sets the record's display and plays sound 0x112. */
void start_part_place(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;
    if (rec->flags & 8)
    {
        struct ActionPart *ownerPart = obj->owner->part;
        struct ActionRecord *record;

        obj->timer = obj->owner->timer - 1;
        if (obj->variant != 0)
        {
            place_targets((struct Actor *)obj, ownerPart->targetX / 0x100 + 0x2A, ownerPart->targetY / 0x100,
                          ownerPart->targetZ / 0x1000, 0x100);
            obj->state = wait_move_then_place_base_b;
        }
        else
        {
            place_targets((struct Actor *)obj, ownerPart->targetX / 0x100 + 0x22, ownerPart->targetY / 0x100,
                          ownerPart->targetZ / 0x100, 0x100);
            obj->state = wait_move_then_action_15;
        }
        set_motion_start((struct Actor *)obj, obj->scale);
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        record = obj->record;
        record->display = obj->display;
        set_slot_value(0x112, -1);
    }
}

/* State: once the record's animation ends, moves to the owner's part target 0x22 px right, at speed
 * obj->scale (target pixels rounded toward zero). Plays action 5, sets the record's display, plays
 * sound 0x112 and waits in wait_move_then_action_15. */
void start_part_place_b(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;
    if (rec->flags & 8)
    {
        struct ActionPart *part = obj->owner->part;
        s32 fixed;
        s32 placeX;
        s32 placeY;
        s32 placeZ;
        struct ActionRecord *record;

        fixed = part->targetX;
        if (fixed < 0)
            fixed += 0xFF;
        placeX = (fixed >> 8) + 0x22;
        fixed = part->targetY;
        if (fixed < 0)
            fixed += 0xFF;
        placeY = fixed >> 8;
        fixed = part->targetZ;
        if (fixed < 0)
            fixed += 0xFF;
        placeZ = fixed >> 8;
        place_targets((struct Actor *)obj, placeX, placeY, placeZ, 0x100);
        set_motion_start((struct Actor *)obj, obj->scale);
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        record = obj->record;
        record->display = obj->display;
        set_slot_value(0x112, -1);
        obj->state = wait_move_then_action_15;
    }
}

/* State: once the record's animation ends, plays action 0x11 and spawns a child of kind 0x40E1
 * (0x40E0 for part kind 0x3C) on the ground under the owner, facing the way the record's bit 6
 * says. The child plays action 2, gets childFlags bit 0 and the owner's timer minus one; this
 * object then waits in wait_child_then_progress. */
void action_part_states_spawn_part_child(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;
    if (rec->flags & 8)
    {
        struct ActionObj *owner;
        struct ActionObj *child;
        s32 partKind;
        u32 childKind;
        s32 x;
        s32 y;

        sprite_set_action((struct SpriteObj *)obj, 0x11, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        owner = obj->owner;
        partKind = obj->part->kind;
        childKind = 0x40E1;
        if (partKind == 0x3C)
            childKind--;
        /* the owner's position in pixels (8.8 fixed point, rounded toward zero) */
        x = owner->posX / 0x100;
        y = owner->posY / 0x100;
        child = (struct ActionObj *)obj_spawn((struct PoolObj *)obj->part, childKind, x, y, 0, ((u32)obj->record->unk11 << 25) >> 31, 1);
        obj->child = child;
        sprite_set_action((struct SpriteObj *)child, 2, 0, 0);
        ((struct ActionFlagBits *)&child->record->flags)->mode = 1;
        ((struct ActionFlagBits *)&child->childFlags)->bit0 = 1;
        child->timer = owner->timer - 1;
        obj->state = wait_child_then_progress;
    }
}

/* State: keeps linked to the owner while it stands on the ground (owner flag 0x80 clear), and runs
 * the progress window. Once it ends, spawns effect 0x216E (0x2165 for part kind 0x3C) at the child's
 * base, releases the child, stops song 0x10F, moves to the part's target at speed 0x300, plays sound
 * 0x11B and waits in wait_move_then_clear. */
void wait_child_then_place(struct ActionObj *obj)
{
    struct ActionObj *owner = obj->owner;
    if ((owner->ownerFlags & 0x80) == 0)
    {
        if (owner->posZ == 0)
            partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)owner, 0xFF);
    }
    if (candidates_advance_progress((struct Actor *)obj) == 0)
    {
        struct ActionObj *child = obj->child;
        struct ActionPart *part;
        u32 effectId;
        s32 kind;
        s32 t;
        s32 x;
        s32 y;
        s32 z;

        kind = obj->part->kind;
        effectId = 0x216E;
        if (kind == 0x3C)
            effectId -= 9;
        /* child base in pixels (8.8 fixed point, rounded toward zero) */
        x = child->baseX;
        if (x < 0)
            x += 0xFF;
        x >>= 8;
        y = child->baseY;
        if (y < 0)
            y += 0xFF;
        y >>= 8;
        z = child->baseZ;
        if (z < 0)
            z += 0xFF;
        z >>= 8;
        effect_spawn_at(effectId, x, y, z, (struct Actor *)child);
        obj_release((struct PoolObj *)child);
        sound_stop_song(0x10F);
        part = obj->part;
        t = part->targetX;
        if (t < 0)
            t += 0xFF;
        x = t >> 8;
        t = part->targetY;
        if (t < 0)
            t += 0xFF;
        y = t >> 8;
        t = part->targetZ;
        if (t < 0)
            t += 0xFF;
        z = t >> 8;
        place_targets((struct Actor *)obj, x, y, z, 0x100);
        set_motion_start((struct Actor *)obj, 0x300);
        set_slot_value(0x11B, -1);
        obj->state = wait_move_then_clear;
    }
}

/* State: once the record's animation ends, takes the owner's timer minus one and moves to the
 * owner's part target, 0x2A px right (variant set, then wait_move_then_place_base) or 0x22 px
 * right (wait_move_then_start_progress), at speed `scale`. Plays action 5, sets the record's
 * display, plays sound 0x112, joins the update list and runs link_to_slot as its handler. */
void start_part_place_list(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;
    if (rec->flags & 8)
    {
        struct ActionPart *ownerPart = obj->owner->part;
        struct ActionRecord *record;

        obj->timer = obj->owner->timer - 1;
        if (obj->variant != 0)
        {
            place_targets((struct Actor *)obj, ownerPart->targetX / 0x100 + 0x2A, ownerPart->targetY / 0x100,
                          ownerPart->targetZ / 0x100, 0x100);
            obj->state = wait_move_then_place_base;
        }
        else
        {
            place_targets((struct Actor *)obj, ownerPart->targetX / 0x100 + 0x22, ownerPart->targetY / 0x100,
                          ownerPart->targetZ / 0x100, 0x100);
            obj->state = wait_move_then_start_progress;
        }
        set_motion_start((struct Actor *)obj, obj->scale);
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        record = obj->record;
        record->display = obj->display;
        set_slot_value(0x112, -1);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler = (void (*)(struct ActionObj *))link_to_slot;
    }
}

/* If the record's flag 8 is set, places obj on its owner's part: the move goes to the owner part's
 * target position (x shifted by 0x22), and once it has arrived the progress starts. */
void start_part_place_c(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;

    if (rec->flags & 8)
    {
        struct ActionPart *ownerPart = obj->owner->part;
        s32 t;
        s32 x;
        s32 y;
        s32 z;
        struct ActionRecord *record;

        t = ownerPart->targetX;
        if (t < 0)
            t += 0xFF;
        x = (t >> 8) + 0x22;
        t = ownerPart->targetY;
        if (t < 0)
            t += 0xFF;
        y = t >> 8;
        t = ownerPart->targetZ;
        if (t < 0)
            t += 0xFF;
        z = t >> 8;
        place_targets((struct Actor *)obj, x, y, z, 0x100);
        set_motion_start((struct Actor *)obj, obj->scale);
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        record = obj->record;
        record->display = obj->display;
        set_slot_value(0x112, -1);
        obj->state = wait_move_then_start_progress;
    }
}

static inline void place_left_targets(struct ActionObj *obj, s32 y, s32 z)
{
    place_targets((struct Actor *)obj, -0x20, y, z, 0x100);
}


/*
 * When the record's flags have 0x08 set, the object starts its offset effect: its left targets
 * go to the owner part's target Y and Z (8.8 values, rounded to whole pixels), it moves at speed
 * 0x300 with action 0xC and a timer one less than the owner's, and effect 0x1830 plays. Then it
 * plays slot 0x86 and moves to wait_move_then_place.
 */
void start_part_offset_effect(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;
    if (rec->flags & 8)
    {
        struct ActionPart *part = obj->owner->part;
        s32 pos;
        s32 y;
        s32 z;

        pos = part->targetY;
        if (pos < 0)
            pos += 0xFF;
        y = pos >> 8;
        pos = part->targetZ;
        if (pos < 0)
            pos += 0xFF;
        z = pos >> 8;
        place_left_targets(obj, y, z);
        set_motion_start((struct Actor *)obj, 0x300);
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        obj->timer = obj->owner->timer - 1;
        effect_from_table_obj((struct Actor *)obj, 0x1830);
        obj->handler = (void (*)(struct ActionObj *))action_handler_return_minus1;
        set_slot_value(0x86, -1);
        obj->state = wait_move_then_place;
    }
}

/* State: once the move off the left edge ends, leaves the update list and stops song 0x86, jumps
 * to x = 256 px (just past the right edge) at the part's target height, then walks back to the
 * part's target at speed 0x200 playing action 5, and waits in wait_move_then_action_8. */
void wait_move_then_place(struct ActionObj *obj)
{
    if (!step_motion((struct Actor *)obj))
    {
        struct ActionPart *part;
        s32 fixed;
        s32 x;
        s32 y;
        s32 z;
        struct ActionRecord *record;

        obj_list_remove((struct SpriteObj *)obj);
        sound_stop_song(0x86);
        part = obj->part;
        obj->posX = 256 << 8;
        obj->baseX = 256 << 8;
        fixed = part->targetY;
        obj->posY = fixed;
        obj->baseY = fixed;
        fixed = part->targetZ;
        obj->posZ = fixed;
        obj->baseZ = fixed;
        /* the part's target in pixels (8.8 fixed point, rounded toward zero) */
        fixed = part->targetX;
        if (fixed < 0)
            fixed += 0xFF;
        x = fixed >> 8;
        fixed = part->targetY;
        if (fixed < 0)
            fixed += 0xFF;
        y = fixed >> 8;
        fixed = part->targetZ;
        if (fixed < 0)
            fixed += 0xFF;
        z = fixed >> 8;
        place_targets((struct Actor *)obj, x, y, z, 0x100);
        set_motion_start((struct Actor *)obj, 0x200);
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        record = obj->record;
        record->display = obj->display;
        obj->state = wait_move_then_action_8;
    }
}


/* Action handler that ignores its object and returns -1 (no result). start_part_offset_effect installs it while the object's offset effect runs. */
u32 action_handler_return_minus1(void)
{
    return -1;
}

/* Looks up the link slot for obj. If it has one, returns it. Otherwise starts the 0x300 move
 * with action 1, clears obj->link and returns 0. */
s32 link_to_slot(struct ActionObj *obj)
{
    register s32 slot asm("r4") = lookup_link_slot(obj);
    if (slot != 0)
        return slot;
    set_motion_start((struct Actor *)obj, 0x300);
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->link = slot;
    return 0;
}

/* ActionRecord.flags: the current animation has finished. */
#define ACTION_RECORD_ANIM_DONE 0x08


/* Steps the object's motion; once it has finished, starts sprite action 8, sets the record's mode
 * bits to 1, and moves on to end_action_clear. Until then it does nothing. */
void wait_move_then_action_8(struct ActionObj *obj)
{
    if (step_motion((struct Actor *)obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        obj->state = end_action_clear;
    }
}

/* Waits while the object walks (step_motion) to its place; once it arrives, sets the record's mode to 1,
 * sets the motion to 0x28, stops song 0x112 and moves on to wait_progress_then_action_11. */
void wait_move_then_start_progress(struct ActionObj *obj)
{
    if (step_motion((struct Actor *)obj) == 0)
    {
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        set_motion_from_value((struct Actor *)obj, 0x28);
        sound_stop_song(0x112);
        obj->state = wait_progress_then_action_11;
    }
}

/* Waits while the object walks (step_motion) back to its base point; once it arrives, plays
 * action 6, sets the record's mode to 1, stops song 0x112, spawns effect 0x215C at the base
 * position (in whole pixels) and moves on to start_progress_30_then_wait. */
void wait_move_then_place_base(struct ActionObj *obj)
{
    if (step_motion((struct Actor *)obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        sound_stop_song(0x112);
        effect_spawn_at(0x215C, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, (struct Actor *)obj);
        obj->state = start_progress_30_then_wait;
    }
}

/* Waits while the object walks (step_motion); once it has arrived, ends the sprite action (-1),
 * stops song 0x11B and clears the state so the object does nothing more. */
void wait_move_then_clear(struct ActionObj *obj)
{
    u8 busy = step_motion((struct Actor *)obj);

    if (busy == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        sound_stop_song(0x11B);
        obj->state = 0;
    }
}

/* Waits until the child's record has flags bit 3 set; then resets the child's action, starts motion
 * 0xC on obj, sets slot 0x10F to -1 and moves on to wait_child_then_place. */
void wait_child_then_progress(struct ActionObj *obj)
{
    if (obj->child->record->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj->child, 0, 0, 0);
        set_motion_from_value((struct Actor *)obj, 0xC);
        set_slot_value(0x10F, -1);
        obj->state = wait_child_then_place;
    }
}

/* Waits for the object's step motion to finish, then starts action 0xF (its record's mode becomes 1),
 * stops song 0x112 and moves on to set_step_counter_12. */
void wait_move_then_action_15(struct ActionObj *obj)
{
    if (step_motion((struct Actor *)obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        sound_stop_song(0x112);
        obj->state = set_step_counter_12;
    }
}

/* Waits until the actor's motion is done, then sets action 6 and the record's mode to 1, stops song 0x112,
 * spawns effect 0x215C at the actor's base position, and moves on to start_progress_30_then_wait_b. */
void wait_move_then_place_base_b(struct ActionObj *obj)
{
    if (step_motion((struct Actor *)obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        sound_stop_song(0x112);
        effect_spawn_at(0x215C, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, (struct Actor *)obj);
        obj->state = start_progress_30_then_wait_b;
    }
}

/* Step handler: switch the object to start_action_2_then_wait, which starts
 * sprite action 2 and then waits in place. Returns 1 so the step runs once. */
u32 sprite_state_pair_a(struct ActionObj *obj)
{
    obj->state = start_action_2_then_wait;
    return 1;
}

/* Step handler: switch the object to start_action_2_then_wait_b, which starts sprite action 2,
 * sets the record's flag mode and waits for the object to be placed on its part. Returns 1 so the
 * step runs once. */
u32 sprite_state_pair_d(struct ActionObj *obj)
{
    obj->state = start_action_2_then_wait_b;
    return 1;
}

/* Ends an action once its animation is over (record flag 8): resets the sprite to the default action
 * (-1 mode, -1 image) and returns the object to idle (state 0). */
void end_action_clear(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = 0;
    }
}

/* Waits for candidates_advance_progress to finish. While the record's unk23 is 1, flag 0x10 is set on
 * the record first. When the progress is done: plays action 0xB, sets the record's mode to 1 and moves on
 * to start_part_offset_effect. */
void wait_progress_then_action_11(struct ActionObj *obj)
{
    s32 flags;

    if (obj->record->unk23 == 1)
    {
        flags = obj->record->flags;
        obj->record->flags = flags | 0x10;
    }
    if (candidates_advance_progress((struct Actor *)obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        obj->state = start_part_offset_effect;
    }
}

/* If the object's record has flag 8 set, plays action 0xE, sets the motion value to 0x1E and makes the
 * object wait in wait_progress_then_action_7 until that progress is reached. Does nothing otherwise. */
void start_progress_30_then_wait(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
        set_motion_from_value((struct Actor *)obj, 0x1E);
        obj->state = wait_progress_then_action_7;
    }
}

/* Starts sprite action 2 and sets the record's mode to 1, then moves on to start_place_on_part_44. */
void start_action_2_then_wait(struct ActionObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
    obj->state = start_place_on_part_44;
}

/* Once the record's animation is done (ACTION_RECORD_ANIM_DONE), sets the step counter to 12 and
 * moves on to count_down_then_action_16. Does nothing before that. */
void set_step_counter_12(struct ActionObj *obj)
{
    if (obj->record->flags & ACTION_RECORD_ANIM_DONE)
    {
        obj->counter = 0xC;
        obj->state = count_down_then_action_16;
    }
}

/* Once the record's flag 0x08 is set: plays action 14, sets motion value 30, then waits for the
 * progress to run out and moves on to action 7 (the _b variant of start_progress_30_then_wait). */
void start_progress_30_then_wait_b(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
        set_motion_from_value((struct Actor *)obj, 0x1E);
        obj->state = wait_progress_then_action_7_b;
    }
}

/* Starts action 2, sets the record's flag mode to 1, then waits in start_place_on_part_44_b. */
void start_action_2_then_wait_b(struct ActionObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
    obj->state = start_place_on_part_44_b;
}

/* Waits until candidates_advance_progress is done (it returns 0), then plays action 7, sets the
 * record's mode to 1 and moves on to start_part_place_c. */
void wait_progress_then_action_7(struct ActionObj *obj)
{
    if (candidates_advance_progress((struct Actor *)obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        obj->state = start_part_place_c;
    }
}

/*
 * Once the record's animation has finished, places the object on its owner
 * part's target point (offset 0x44 in x), starts the motion, switches to
 * action 3, plays sound 0x11B and waits for the move to end.
 */
void start_place_on_part_44(struct ActionObj *obj)
{
    if (obj->record->flags & ACTION_RECORD_ANIM_DONE)
    {
        struct ActionPart *part = obj->owner->part;

        place_targets((struct Actor *)obj, part->targetX / 0x100 + 0x44, part->targetY / 0x100, part->targetZ / 0x100, 0x100);
        set_motion_start((struct Actor *)obj, 0x280);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        set_slot_value(0x11B, -1);
        obj->state = wait_move_then_action_4;
    }
}

/* Counts obj->counter down one frame at a time. When it reaches zero, starts
 * animation 0x10 and hands the object over to action_part_states_spawn_part_child. */
void count_down_then_action_16(struct ActionObj *obj)
{
    u16 remaining = obj->counter;

    if (obj->counter != 0)
    {
        obj->counter = remaining - 1;
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        obj->state = action_part_states_spawn_part_child;
    }
}

/* Waits for candidates_advance_progress to finish; then plays sprite action 7, sets the record's
 * mode to 1 and moves on to start_part_place_b. */
void wait_progress_then_action_7_b(struct ActionObj *obj)
{
    if (candidates_advance_progress((struct Actor *)obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        obj->state = start_part_place_b;
    }
}

/* If the record has flag 8, places the object 0x44 pixels right of its owner's part target (in whole pixels),
 * starts a motion at speed 0x280, plays action 3, clears slot 0x11B and waits for the move to end. */
void start_place_on_part_44_b(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        struct ActionPart *part = obj->owner->part;

        place_targets((struct Actor *)obj, part->targetX / 0x100 + 0x44, part->targetY / 0x100, part->targetZ / 0x100, 0x100);
        set_motion_start((struct Actor *)obj, 0x280);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        set_slot_value(0x11B, -1);
        obj->state = wait_move_then_action_4_b;
    }
}

/* Waits for the actor's move to finish, then plays action 4, marks the record's mode as 1,
 * stops song 0x11B and moves on to start_part_place_list. */
void wait_move_then_action_4(struct ActionObj *obj)
{
    if (step_motion((struct Actor *)obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        sound_stop_song(0x11B);
        obj->state = start_part_place_list;
    }
}

/* Waits for the actor's move to finish, then plays action 4, marks the record's mode as 1,
 * stops song 0x11B and moves on to start_part_place. */
void wait_move_then_action_4_b(struct ActionObj *obj)
{
    if (step_motion((struct Actor *)obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        sound_stop_song(0x11B);
        obj->state = start_part_place;
    }
}

/* Once the current animation ends: plays action 3 and sets up an arc (arc_step) to the fixed point
 * (120, 108) px at height 64 px. The arc takes distance / 2 px steps; its height curve is
 * dz / steps^2 (at least 2, made positive), its direction the offset in whole pixels. Starts
 * sound 0x8A. */
void start_move_to_fixed_target(struct ActionObj *obj)
{
    s32 dx;
    s32 dy;
    s32 dz;
    s32 dist;
    s32 steps;
    s32 curve;
    s32 *level;

    if (obj->record->flags & ACTION_RECORD_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->targetX = 0x7800;
        obj->targetY = 0x6C00;
        obj->targetZ = 0x4000;
        dx = obj->targetX - obj->baseX;
        dy = obj->targetY - obj->baseY;
        dz = obj->targetZ - obj->baseZ;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy + dz * dz);
        steps = dist / 0x200;
        curve = dz / (steps * steps);
        level = &obj->level;
        if (curve <= 1)
        {
            if (curve < 0)
            {
                curve = -curve;
            }
            else
            {
                curve = 2;
            }
        }
        *level = curve;
        obj->dirX = dx / 0x100;
        obj->dirY = dy / 0x100;
        obj->steps = steps;
        obj->counter = 0;
        set_slot_value(0x8A, -1); /* plays sound 0x8A */
        obj->state = arc_step;
    }
}

/* Flies the object from its part's position toward the fixed point set up by
 * start_move_to_fixed_target: x/y move linearly by dir * counter / steps px, the height rises by
 * counter^2 * level. After `steps` frames it snaps to the target, plays action 4 (owner's part kind
 * -1) or 0x15, swaps sound 0x8A for 0x88 and hovers for 0x40 frames in ease_step. */
void arc_step(struct ActionObj *obj)
{
    s32 ownerKind;
    s32 action;
    s32 frame;

    obj->posX = ((obj->dirX * obj->counter) << 8) / obj->steps + obj->part->targetX;
    obj->posY = ((obj->dirY * obj->counter) << 8) / obj->steps + obj->part->targetY;
    obj->posZ = (obj->counter * obj->counter) * obj->level + obj->part->targetZ;
    frame = (u16)obj->counter;
    frame = frame + 1;
    obj->counter = frame;
    if ((s16)frame > obj->steps)
    {
        ownerKind = -obj->owner->part->kind;
        action = 4;
        if (ownerKind != 1)
        {
            action = 0x15;
        }
        sprite_set_action((struct SpriteObj *)obj, action, 0, 0);
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        obj->counter = 0x40; /* hover frames */
        sound_stop_song(0x8A);
        set_slot_value(0x88, -1); /* plays sound 0x88 */
        obj->state = ease_step;
    }
}

/* Hovers after arc_step: bobs the height along the sine table for `counter` frames (0x40), then
 * aims at the owner's part: start (unk1C/unk1E) and target positions, the per-step direction, the
 * step count (distance / 0x100) and the height curve (height / steps^2, at least 2), starts action 5
 * with the link callbacks and 3 effects every 4 frames, and swaps sound 0x88 for 0x10F. */
void ease_step(struct ActionObj *obj)
{
    struct ActionPart *dest;
    s32 counter;
    s32 height;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 steps;
    s32 curve;
    s32 *level;

    height = obj->baseZ + gSineTable[(obj->counter * 4) & 0xFF] / 0x100;
    obj->baseZ = height;
    obj->posZ = height;
    counter = (u16)obj->counter;
    counter = counter - 1;
    obj->counter = counter;
    if ((s16)counter == 0)
    {
        dest = obj->owner->part;
        obj->targetX = dest->targetX;
        obj->targetY = dest->targetY;
        obj->targetZ = dest->targetZ;
        obj->unk1C = obj->baseX;
        obj->unk1E = obj->baseY;
        dx = obj->targetX - obj->baseX;
        dy = obj->targetY - obj->baseY;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
        steps = dist / 0x100;
        curve = obj->baseZ / (steps * steps);
        level = &obj->level;
        if (curve <= 1)
        {
            if (curve < 0)
            {
                curve = -curve;
            }
            else
            {
                curve = 2;
            }
        }
        *level = curve;
        obj->dirX = dx / 0x100;
        obj->dirY = dy / 0x100;
        obj->steps = steps;
        obj->accum = 0;
        obj->counter = 0x100;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->callback58 = (void *)link_and_start_action_from_flags;
        obj->callback5C = (void *)mark_chain_then_state;
        obj->effectCount = 3;
        obj->effectTimer = 4;
        obj->state = timed_effect_then_step;
        sound_stop_song(0x88);
        set_slot_value(0x10F, -1);
    }
}

/* sprite id an ActionRecord shows: unk16 | (low nibble of unk1E) << 12, plus 0x1000 */
#define RECORD_SPRITE_ID(rec) ((rec)->unk16 | ((((u32)(rec)->unk1E << 28) >> 16) + 0x1000))
#define SPRITE_FLYER 0x4136       /* the object thrown in timed_effect_then_step */
#define SPRITE_FLYER_TRAIL 0x4137 /* the afterimages it leaves */
#define FLYER_TRAIL_INTERVAL 3    /* frames between afterimages */


/*
 * One frame of the object's throw: it flies along a parabola from (unk1C, unk1E), speeding up
 * each frame, and drops an afterimage every few frames while effectTimer lasts. Once it has
 * flown twice the distance to the apex, it reappears high above the right edge of the screen,
 * level with its part, and falls back onto it (start_move_to_part).
 */
void timed_effect_then_step(struct ActionObj *obj)
{
    struct ActionObj *trail;
    struct ActionRecord *rec;
    s32 left;
    s32 dist;
    s32 fromApex;
    u32 sprite;
    s32 anim;
    s32 *progress;
    s16 *apex;
    s32 speed;

    if (obj->effectTimer != 0)
    {
        left = (s16)(--obj->effectCount);
        if (left == 0)
        {
            trail = (struct ActionObj *)obj_spawn_linked((struct PoolObj *)obj, SPRITE_FLYER_TRAIL, (struct PoolObj *)0);
            ((struct HalfBit0 *)&trail->childFlags)->bit0 = 1;
            trail->level = left;
            trail->timer = obj->timer + 1;
            /* the afterimage copies the pose the flyer is showing */
            rec = obj->record;
            sprite = RECORD_SPRITE_ID(rec);
            if (sprite == SPRITE_FLYER)
            {
                anim = rec->unk21 + 2;
            }
            else
            {
                anim = 0;
            }
            sprite_set_action((struct SpriteObj *)trail, anim, 0, 0);
            trail->record->unk23 = obj->record->unk23;
            ((struct HalfBit4 *)&trail->record->flags)->bit4 = 1;
            trail->state = wait_progress_then_return_or_destroy;
            set_motion_from_value((struct Actor *)trail, 0xC);
            obj->effectCount = FLYER_TRAIL_INTERVAL;
            obj->effectTimer--;
        }
    }

    /* x, y move linearly with progress; height is level * (progress - apex)^2 */
    obj->posX = (obj->dirX * *(progress = &obj->accum)) / *(apex = &obj->steps) + obj->unk1C;
    obj->posY = (obj->dirY * *progress) / *apex + obj->unk1E;
    fromApex = *progress / 0x100 - *apex;
    dist = fromApex * fromApex;
    obj->posZ = obj->level * dist;
    speed = (u16)obj->counter + 20;
    obj->counter = speed;
    *progress += obj->counter;
    dist = *progress / 0x100;
    if (dist > *apex * 2)
    {
        obj->posX = obj->targetX = 256 << 8;
        obj->posY = obj->targetY = obj->part->targetY;
        obj->posZ = 300 << 8;
        sound_stop_song(0x10F);
        obj->state = start_move_to_part;
    }
}

/*
 * Waits until the object's child is gone, then sets up its fall onto its part
 * (linear_step_then_arrive): the ground distance to the part is covered at 3 px a frame, in
 * `steps` frames, and the height follows a parabola whose curve (level) is the height difference
 * over steps^2, made positive (0 and 1 become 2). The object leaves its object list.
 */
void start_move_to_part(struct ActionObj *obj)
{
    struct ActionPart *part;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 dist;
    s32 steps;
    s32 curve;
    s32 *level;

    if (obj->child == NULL)
    {
        part = obj->part;
        dx = part->targetX - obj->posX;
        dy = part->targetY - obj->posY;
        dz = part->targetZ - obj->posZ;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
        steps = dist / 0x300;
        curve = dz / (steps * steps);
        level = &obj->level;
        if (curve <= 1)
        {
            if (curve < 0)
            {
                curve = -curve;
            }
            else
            {
                curve = 2;
            }
        }
        *level = curve;
        obj->dirX = dx / 0x100;
        obj->dirY = dy / 0x100;
        obj->steps = steps;
        obj->counter = 0;
        obj_list_remove((struct SpriteObj *)obj);
        obj->state = linear_step_then_arrive;
    }
}

/*
 * State set by start_move_to_part: moves the object from (targetX, targetY) to its part in
 * `steps` frames, in a straight line on the ground while its height falls along a parabola
 * ((counter - steps)^2 * level above the part). On arrival it is placed on the part; if the part's
 * animFlag113 is set it plays action unk21 + 4, plays sound 0xA3 and waits in end_action_clear_b,
 * otherwise its action is cleared and it stops (state NULL).
 */
void linear_step_then_arrive(struct ActionObj *obj)
{
    struct ActionPart *part;
    s32 counter;
    s32 x;
    s32 y;
    s32 z;
    u8 animFlag;

    obj->posX = ((obj->dirX * obj->counter) << 8) / obj->steps + obj->targetX;
    obj->posY = ((obj->dirY * obj->counter) << 8) / obj->steps + obj->targetY;
    obj->posZ = ((obj->counter - obj->steps) * (obj->counter - obj->steps)) * obj->level + obj->part->targetZ;
    counter = (u16)obj->counter;
    counter = counter + 1;
    obj->counter = counter;
    if ((s16)counter > obj->steps)
    {
        part = obj->part;
        x = part->targetX;
        obj->baseX = x;
        obj->posX = x;
        y = part->targetY;
        obj->baseY = y;
        obj->posY = y;
        z = part->targetZ;
        obj->baseZ = z;
        obj->posZ = z;
        animFlag = part->animFlag113;
        if (animFlag != 0)
        {
            sprite_set_action((struct SpriteObj *)obj, obj->record->unk21 + 4, 0, 0);
            ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
            obj->state = end_action_clear_b;
            sound_stop_song(0xA3);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
            /* animFlag is 0 here: no state */
            obj->state = (void (*)(struct ActionObj *))(u32)animFlag;
        }
    }
}

/* State of a flyer afterimage (spawned by timed_effect_then_step): once its motion progress runs
 * out, an afterimage with level 0 jumps back to the flyer (the object at part + 8) while the flyer
 * is still short of its part's x: it takes the flyer's position, timer and pose and starts again.
 * Otherwise it is released. */
void wait_progress_then_return_or_destroy(struct ActionObj *obj)
{
    struct ActionObj *flyer;
    s32 recFlags;
    s32 x;
    s32 y;
    s32 z;
    u32 sprite;
    s32 anim;

    if (candidates_advance_progress((struct Actor *)obj) == 0)
    {
        flyer = (struct ActionObj *)((u8 *)obj->part + 8);
        if (obj->level == 0 && flyer->posX < flyer->part->targetX)
        {
            x = flyer->posX;
            obj->baseX = x;
            obj->posX = x;
            y = flyer->posY;
            obj->baseY = y;
            obj->posY = y;
            z = flyer->posZ;
            obj->baseZ = z;
            obj->posZ = z;
            obj->timer = obj->part->unk7D + 1; /* the flyer's timer + 1 */
            /* copy the pose the flyer is showing */
            sprite = RECORD_SPRITE_ID(flyer->record);
            if (sprite == SPRITE_FLYER)
            {
                anim = flyer->record->unk21 + 2;
            }
            else
            {
                anim = 0;
            }
            sprite_set_action((struct SpriteObj *)obj, anim, 0, 0);
            obj->record->unk23 = flyer->record->unk23;
            recFlags = obj->record->flags;
            obj->record->flags = recFlags | 0x10;
            set_motion_from_value((struct Actor *)obj, 0xC);
        }
        else
        {
            obj_release((struct PoolObj *)obj);
        }
    }
}

/* Links the object to its owner's partner, switches it to timed_effect_then_step, and, when a flag in the
 * part's top nibble (0xF000) is found, starts the action numbered by that flag and marks the part's animation
 * flag. Always returns 0. */
u32 link_and_start_action_from_flags(struct ActionObj *link)
{
  struct ActionObj *obj = link;
  struct ActionObj *owner = obj->owner;
  u16 *partFlags = &owner->part->flags11E;
  register u32 old asm("r0") = *partFlags;
  u32 mask = 0xF000;
  s32 activeBits = (mask & old) ^ 0xFFFF;
  u32 hit;
  u16 action;
  partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)owner, 0xFF);
  obj->state = timed_effect_then_step;
  mask &= *partFlags;
  activeBits &= mask;
  hit = ((u32) activeBits) << 16;
  if (hit)
  {
    activeBits = hit >> 28;
    action = 0;
    if (((s16) (1 ^ activeBits)) & 1)
    {
      s32 one;
      s32 shift;
      do
      {
        register s32 incr asm("r0") = 0x10000;
        shift = action << 16;
        shift += incr;
        action = ((u32) shift) >> 16;
      }
      while (((s16) (1 ^ (activeBits >> (shift >> 16)))) & ((unsigned long) 1));
    }
    sprite_set_action((struct SpriteObj *)obj, (s16) action, 0x4136, 0);
    obj->part->animFlag113 = 1;
    set_slot_value(0xA3, -1);
  }
  return 0;
}

/* Looks up the part for obj. If there is none, sets level 1 on every object down obj's child chain,
 * moves obj to countdown_anim_18 and stops song 0x10F. Returns the lookup result (0 on that path). */
u32 mark_chain_then_state(struct ActionObj *obj)
{
    struct ActionObj *node;
    u32 result;

    result = lookup_part(obj);
    if (result == 0)
    {
        for (node = obj->child; node != 0; node = node->child)
        {
            node->level = 1;
        }
        obj->state = countdown_anim_18;
        sound_stop_song(0x10F);
        result = 0;
    }
    return result;
}

/* Waiting state set by linear_step_then_arrive: once the record's bit 3 is set, stops the action
 * and drops the state. */
void end_action_clear_b(struct ActionObj *obj)
{
    if (((struct ActionFlagBits *)&obj->record->flags)->bit3)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = 0;
    }
}

/* Step: hands the object to hero_marker_begin, which starts the hero marker; returns 1 (step done). */
u32 sprite_state_pair_b(struct ActionObj *obj)
{
    obj->state = hero_marker_begin;
    return 1;
}

/* Enter step for a hero marker: hands the object to hero_marker_reset, which resets the marker; returns 1 (step done). */
u32 sprite_state_pair_e(struct ActionObj *obj)
{
    obj->state = hero_marker_reset;
    return 1;
}

/* Starts the hero marker: its action is 0xD minus the owner part's kind, the record goes to mode 1, song 0x119
 * starts, and the marker waits in hero_marker_arrive until its record reports arrival (flags bit 3). */
void hero_marker_begin(struct ActionObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, -obj->owner->part->kind + 0xD, 0, 0);
    ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
    set_slot_value(0x119, -1);
    obj->state = hero_marker_arrive;
}

/* Falls the object down by 0x200 per frame (posZ is its height). Once it reaches the ground (height <= 0), it
 * lands at 0 and moves to wait_for_index. */
void countdown_anim_18(struct ActionObj *obj)
{
    s32 remaining = obj->posZ - 0x200;

    obj->posZ = remaining;
    if (remaining <= 0)
    {
        obj->posZ = 0;
        obj->state = (void (*)(struct ActionObj *))wait_for_index;
    }
}

/* Resets a hero marker: plays action 2, sets its record's mode to 1, clears the part's animFlag113,
 * and moves on to start_move_to_fixed_target. */
void hero_marker_reset(struct ActionObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
    obj->part->animFlag113 = 0;
    obj->state = start_move_to_fixed_target;
}

/* Waits for the marker's record to report arrival (flags bit 3). Then it sets the marker's motion, snaps its base
 * and position to its owner part's target (offset +0x2000 in x and +0x800 in z), detaches it from the active
 * list, stops song 0x119 and moves on to obj_wait_motion_spawn_part. */
void hero_marker_arrive(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        set_motion_from_value((struct Actor *)obj, 0x20);
        obj->posX = obj->owner->part->targetX + 0x2000;
        obj->baseX = obj->posX;
        obj->posY = obj->owner->part->targetY;
        obj->baseY = obj->posY;
        obj->posZ = obj->owner->part->targetZ + 0x800;
        obj->baseZ = obj->posZ;
        obj_detach_active(obj->record);
        sound_stop_song(0x119);
        obj->state = obj_wait_motion_spawn_part;
    }
}

/* Waits while candidates_advance_progress reports busy. When it is done, plays action 0x10, updates
 * the record, sets its mode to 1, spawns effect 0x219E, adds the object to the default list, switches
 * its handler to obj_lookup_link_or_move, clears slot 0xD5 and moves on to obj_start_anim11_if_active. */
void obj_wait_motion_spawn_part(struct ActionObj *obj)
{
    u8 busy = candidates_advance_progress((struct Actor *)obj);

    if (busy == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
        sprite_entry_update((struct SpriteEnt *)obj->record);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        effect_spawn_at(0x219E, 0, 0, 0, (struct Actor *)(u32)busy);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler = (void (*)(struct ActionObj *))obj_lookup_link_or_move;
        set_slot_value(0xD5, -1);
        obj->state = obj_start_anim11_if_active;
    }
}

/* Returns the object's link slot when lookup_link_slot finds one. Otherwise the object starts moving at
 * speed 0x300, plays action 1, has its link cleared, and returns 0 so the caller waits. */
u32 obj_lookup_link_or_move(struct ActionObj *obj, struct Actor *b)
{
    register u32 slot asm("r4") = lookup_link_slot(obj, b);
    if (slot != 0)
        return slot;
    set_motion_start((struct Actor *)obj, 0x300);
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->link = slot;
    return 0;
}

/* If the record's flag 8 is set, starts action 0x11 with a 0x10 motion, stops song 0xD5, sets the timer
 * to one more than the owner's and hands over to obj_slide_in_from_left. */
void obj_start_anim11_if_active(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x11, 0, 0);
        set_motion_from_value((struct Actor *)obj, 0x10);
        obj->timer = obj->owner->timer + 1;
        sound_stop_song(0xD5);
        obj->state = obj_slide_in_from_left;
    }
}

/* Slide-in step: once candidates_advance_progress returns 0 (done), place the object 0x20 px left of
 * its base row and column, start the slide at speed 0x200 with action 0x12, set the record's mode to 1,
 * clear slot 0x83, and hand over to obj_fly_to_scene_target. */
void obj_slide_in_from_left(struct ActionObj *obj)
{
    if (candidates_advance_progress((struct Actor *)obj) == 0)
    {
        place_targets((struct Actor *)obj, -0x20, obj->baseY / 0x100, obj->baseZ / 0x100, 0x100);
        set_motion_start((struct Actor *)obj, 0x200);
        sprite_set_action((struct SpriteObj *)obj, 0x12, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        set_slot_value(0x83, -1);
        obj->state = obj_fly_to_scene_target;
    }
}

/*
 * Final step of a flying object: once its motion is done, it leaves the object list and is placed at
 * the part's scene target, with its target set to the same spot. It then shows action 3, stops song
 * 0x83, and moves on to obj_finish_when_idle.
 */
void obj_fly_to_scene_target(struct ActionObj *obj)
{
    struct ActionPart *part;
    s32 targetY;
    s32 targetZ;

    if (step_motion((struct Actor *)obj) == 0)
    {
        obj_list_remove((struct SpriteObj *)obj);
        part = obj->part;
        obj->posX = 0x10000;
        obj->baseX = 0x10000;
        targetY = part->targetY;
        obj->posY = targetY;
        obj->baseY = targetY;
        targetZ = part->targetZ;
        obj->posZ = targetZ;
        obj->baseZ = targetZ;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        place_targets((struct Actor *)obj, part->targetX / 0x100, part->targetY / 0x100, part->targetZ / 0x100, 0x100);
        set_motion_start((struct Actor *)obj, 0x300);
        sound_stop_song(0x83);
        obj->state = obj_finish_when_idle;
    }
}

/* Waits for a flying object's motion to end. While step_motion reports it moving, nothing happens. Once
 * it has stopped, the object drops its action (-1) and its state handler is cleared. */
void obj_finish_when_idle(struct ActionObj *obj)
{
    u8 moving = step_motion((struct Actor *)obj);

    if (moving == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = NULL;
    }
}
