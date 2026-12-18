/* Flight, launch, landing and rest states of parts. */

#include "global.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/part.h"
#include "struct/flags76_bits.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/model_ctx.h"
#include "struct/part_obj.h"
#include "actor/actor_motion.h"
#include "actor/part_flight.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "system/agb_main.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"

// The spawned child takes over two flag bits of its parent.
static inline void part_child_flags(struct Part *obj, struct Part *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
}

/* Step: hands the part to motion_begin, which starts its first motion; returns 1 (step done). */
u32 set_state_motion_begin(struct Part *obj)
{
    obj->state = motion_begin;
    return 1;
}

/* Starts the first motion step: places the part at its link's base position (8.8 fixed point, converted
 * to whole units) plus 0x28 on the first axis, starts a 0x280 motion and moves on to motion_step_1. */
void motion_begin(struct Part *obj)
{
    place_targets((struct Actor *)obj, obj->link->baseA / 0x100 + 0x28, obj->link->baseB / 0x100, 0, 0x100);
    set_motion_start((struct Actor *)obj, 0x280);
    obj->state = motion_step_1;
}

/* Motion state 1: once step_motion reports the current move done, sets up the motion with value 0xA and moves on to motion_step_2. */
void motion_step_1(struct Part *obj)
{
    if (step_motion((struct Actor *)obj) == 0)
    {
        set_motion_from_value((struct Actor *)obj, 0xA);
        obj->state = motion_step_2;
    }
}

/* Second motion step: while the candidate search is still advancing, it does nothing. When the
   search is done, it sends the part to its link's base cell (in tiles), starts a 0x300 motion,
   returns it to the default object list and moves it on to motion_step_3. */
void motion_step_2(struct Part *obj)
{
    if (candidates_advance_progress((struct Actor *)obj) == 0)
    {
        place_targets((struct Actor *)obj, obj->link->baseA / 0x100, obj->link->baseB / 0x100, 0, 0x100);
        set_motion_start((struct Actor *)obj, 0x300);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->state = motion_step_3;
    }
}

/* Once the step finishes, the part is placed on its owner's home position (the owner's unkD8,
   unkDC and unkE0 are 8.8 fixed point, so /0x100 gives pixels), its motion starts at 0x380, it
   leaves the object list, and its state moves on to motion_end. */
void motion_step_3(struct Part *part)
{
    if (step_motion((struct Actor *)part) == 0)
    {
        place_targets((struct Actor *)part, part->owner->unkD8 / 0x100, part->owner->unkDC / 0x100, part->owner->unkE0 / 0x100, 0x100);
        set_motion_start((struct Actor *)part, 0x380);
        obj_list_remove((struct SpriteObj *)part);
        part->state = motion_end;
    }
}

/* Motion finisher: while step_motion reports the part still moving, does nothing; once it has
   stopped, resets its sprite action (-1, -1) and clears its state handler. */
void motion_end(struct Part *obj)
{
    u8 moving = step_motion((struct Actor *)obj);

    if (moving == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = 0;
    }
}

// When the current animation ends: takes action 7, plays sound 0x85 with effect 0x2177 and launches
// a shot (object 0x4103) that flies in a straight line from in front of obj to its target's spot,
// 6 px above the ground (part_flight_a); obj then rests (part_rest_idle_b).
void part_launch_a(struct Part *obj)
{
    struct Part *shot;
    struct Part *target;

    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        set_slot_value(0x85, -1);
        effect_spawn_at(0x2177, obj->baseA / 256, obj->baseB / 256 + 2, obj->baseH / 256, (struct Actor *)obj);
        shot = (struct Part *)obj_spawn((struct PoolObj *)obj->owner, 0x4103, obj->baseA / 256 - 0x11, obj->baseB / 256 + 5,
                         obj->baseH / 256 + 0x17, ((u32)obj->sprite->flags11 << 25) >> 31, 1);
        obj->next = shot;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        part_child_flags(obj, shot);
        shot->callback68 = (void (*)(struct Part *))on_arrive;
        shot->link6C = obj->link6C;
        target = obj->link;
        shot->link = target;
        ((struct Flags76Bits *)&target->flags76)->bit7 = 0;
        obj_list_push_default((struct SpriteObj *)shot);
        shot->handler5C = 0;
        shot->handler60 = 0;
        shot->handler64 = 0;
        shot->kind74 = 3;

        // During the flight velA/velB/velH hold the start point in pixels and
        // targetA/targetB/targetH the distance (1/256 px) from there to the target.
        shot->velA = shot->baseA / 256;
        shot->velB = shot->baseB / 256;
        shot->velH = shot->baseH / 256;
        shot->targetA = obj->link->owner->unkD8 - ((shot->velA - 4) << 8);
        shot->targetB = obj->link->owner->unkDC - (shot->velB << 8);
        shot->targetH = 0x600 - ((s16)shot->velH << 8);
        shot->state = part_flight_a;
        obj->state = part_rest_idle_b;
    }
}

// When the current animation ends: takes action 0xB, plays sound 0x62 with effect 0x217F and launches
// a shot (object 0x4104) that flies in a straight line from in front of obj towards its target's spot,
// 6 px above the ground (part_flight_b); obj then stops (part_stop).
void part_launch_b(struct Part *obj)
{
    struct Part *shot;

    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        set_slot_value(0x62, -1);
        effect_spawn_at(0x217F, obj->baseA / 256, obj->baseB / 256 + 2, obj->baseH / 256, (struct Actor *)obj);
        shot = (struct Part *)obj_spawn((struct PoolObj *)obj->owner, 0x4104, obj->baseA / 256 - 0x18, obj->baseB / 256 + 5,
                         obj->baseH / 256 + 0x1D, ((u32)obj->sprite->flags11 << 25) >> 31, 1);
        obj->next = shot;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        part_child_flags(obj, shot);
        shot->callback68 = (void (*)(struct Part *))on_arrive;
        shot->link6C = obj->link6C;
        shot->link = obj->link;
        obj_list_push_default((struct SpriteObj *)shot);
        shot->handler5C = 0;
        shot->handler60 = 0;
        shot->handler64 = 0;
        shot->kind74 = 3;

        // Start point in pixels, and the distance (1/256 px) from there to the target.
        shot->velA = shot->baseA / 256;
        shot->velB = shot->baseB / 256;
        shot->velH = shot->baseH / 256;
        shot->targetA = obj->link->owner->unkD8 - (shot->velA << 8);
        shot->targetB = obj->link->owner->unkDC - (shot->velB << 8);
        shot->targetH = 0x600 - ((s16)shot->velH << 8);
        shot->state = part_flight_b;
        obj->state = part_stop;
    }
}

// Flight of the shot part_launch_a fires: spins its sprite, moves 4 px a frame along A (towards
// lower A) and sets B and the height by linear interpolation from the start point (velA/velB/velH,
// in pixels) over the distance to the target (targetA/targetB/targetH). Once it has passed the
// target it plays sound 0xAD, bounces back up with a jump arc (gravity 0x400) and part_settle
// takes over.
void part_flight_a(struct Part *shot)
{
    shot->sprite->anim += 0x1200;
    shot->posA -= 0x400;
    shot->posB = ((shot->posA - (shot->velA << 8)) * shot->targetB) / shot->targetA + (shot->velB << 8);
    shot->height = ((shot->posA - (shot->velA << 8)) * shot->targetH) / shot->targetA + ((s16)shot->velH << 8);
    if (shot->posA < (shot->velA << 8) + shot->targetA)
    {
        set_slot_value(0xAD, -1);
        shot->stepH = jump_velocity(&shot->velA, &shot->velB, &shot->velH, -0xC800,
                                    -(shot->targetB * 0xC800) / shot->targetA, 0, 0x3000, 0x400, 0x100, 0);
        shot->state = part_settle;
    }
}

// Flight of the shot part_launch_b fires: spins its sprite, moves 2.5 px a frame along A (towards
// lower A) and sets B and the height by linear interpolation from the start point (velA/velB/velH,
// in pixels) over the distance to the target (targetA/targetB/targetH). Once it is down to 6 px
// above the ground it bounces off with a jump arc (gravity 0x280) and part_fall takes over.
void part_flight_b(struct Part *shot)
{
    shot->sprite->anim += 0x1000;
    shot->posA -= 0x280;
    shot->posB = ((shot->posA - (shot->velA << 8)) * shot->targetB) / shot->targetA + (shot->velB << 8);
    shot->height = ((shot->posA - (shot->velA << 8)) * shot->targetH) / shot->targetA + ((s16)shot->velH << 8);
    if (shot->height <= 0x5FF)
    {
        shot->stepH = jump_velocity(&shot->velA, &shot->velB, &shot->velH, -0xA000,
                                    -(shot->targetB * 0xA000) / shot->targetA, 0, 0x3800, 0x280, 0x100, 0);
        shot->state = part_fall;
    }
}

// Flight of part_launch_b's shot after it bounces off (part_flight_b): spins its sprite and follows
// its jump arc. Once it is off screen (A below -16 px) it plays sound 0x62 and comes back in at
// A = 256 px, at its owner's B and height (the owner is a bro whose body is at +8, so its position
// is at +0x40/+0x44/+0x48), on a jump arc (gravity 0x280) that ends 23 px in front of the owner.
// It then leaves the object list and part_sink takes over.
void part_fall(struct Part *shot)
{
    shot->sprite->anim += 0x1000;
    shot->velH += shot->stepH;
    shot->posA += shot->velA;
    shot->posB += shot->velB;
    shot->height += (s16)shot->velH;
    if (shot->posA < -0x1000)
    {
        set_slot_value(0x62, -1);
        shot->posA = 0x10000;
        shot->posB = shot->owner->unk44;
        shot->height = shot->owner->unk48;
        shot->stepH = jump_velocity(&shot->velA, &shot->velB, &shot->velH, shot->owner->baseH - 0xE900,
                                    0x500, 0x2300, 0x4000, 0x280, 0x100, 0);
        obj_list_remove((struct SpriteObj *)shot);
        shot->state = part_sink;
    }
}


struct Flags11Bits
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* Sinks a part one frame: animates its sprite, steps its velocities and height, and once posA reaches the owner's
   base height + 0x1700 it plays sound 0xAE, sets the owner's sprite to action 0xD, clears bit 6 of the flags at 0x11
   of the record at owner->posA, makes the owner rest (part_rest_idle) and releases the part. */
void part_sink(struct Part *part)
{
    part->sprite->anim += 0x1000;
    part->velH += part->stepH;
    part->posA += part->velA;
    part->posB += part->velB;
    part->height += (s16)part->velH;
    if (part->posA <= part->owner->baseH + 0x1700)
    {
        set_slot_value(0xAE, -1);
        sprite_set_action((struct SpriteObj *)((u8 *)part->owner + 8), 0xD, 0, 0);
        ((struct Flags11Bits *)((u8 *)part->owner->posA + 0x11))->bit6 = 0;
        part->owner->ownerState = part_rest_idle;
        obj_release((struct PoolObj *)part);
    }
}



/* Settling part: steps its sprite animation, adds the gravity step (stepH) to its vertical
   velocity and moves it by its velocities, and releases it once posA has gone below -0x1000. */
void part_settle(struct Part *obj)
{
    obj->sprite->anim += 0x1200;
    obj->velH += obj->stepH;
    obj->posA += obj->velA;
    obj->posB += obj->velB;
    obj->height += (s16)obj->velH;
    if (obj->posA < -4096)
    {
        obj_release((struct PoolObj *)obj);
    }
}

void part_rest_idle(struct Part *obj)
{
    /* Once the part's sprite reports its idle bit (flags12 bit 3), stop the sprite's motion and wait for the next index. */
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Part *))wait_for_index;
    }
}

/* Stop state: once the sprite's animation has ended (flags12 bit 3), resets the sprite to action 0 and
 * clears the state so the part does nothing more. */
void part_stop(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Once the part's sprite is active (flags12 bit 3), plays action 0 with its default image and moves on
 * to wait_for_index, where the part rests until its index is set. */
void part_rest_idle_b(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Part *))wait_for_index;
    }
}

/* Step: switches the part to part_wait_ready_8, which waits for the game state to be free and then plays sprite
 * action 8; returns 1 (step done). */
u32 set_state_part_wait_ready_8(struct Part *obj)
{
    obj->state = part_wait_ready_8;
    return 1;
}

/* Step: switches the part to part_wait_ready_4, which waits for the game state to be free and then plays sprite
   action 4; returns 1 (step done). */
u32 set_state_part_wait_ready_4(struct Part *obj)
{
    obj->state = part_wait_ready_4;
    return 1;
}

/* Wait state of a part set by set_state_part_wait_ready_8: holds until is_state_busy() clears, then
 * plays sprite action 8 and moves on to part_hold_start. */
void part_wait_ready_8(struct Part *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = part_hold_start;
    }
}

/* Once the game state is no longer busy, plays action 4 on the part and moves it on to part_hold_from_9c. */
void part_wait_ready_4(struct Part *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = part_hold_from_9c;
    }
}

/* If the part's sprite is active (flags12 bit 3), play action 9 and arm a
 * 60-frame timer; part_countdown_a then plays action 10 and moves on to
 * part_launch_b when it runs out. */
void part_hold_start(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        obj->timer = 0x3C;
        obj->state = part_countdown_a;
    }
}

/* Once the part's sprite animation has finished (flags12 bit 3), starts action 5, loads the hold timer
 * from flag9C, clears slot 0xA0 and moves on to part_countdown_b. */
void part_hold_from_9c(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->timer = obj->flag9C;
        set_slot_value(0xA0, -1);
        obj->state = part_countdown_b;
    }
}

/* Counts the part's hold timer down; when it runs out, plays action 10, clears slot 0x9F and
 * moves on to part_launch_b. */
void part_countdown_a(struct Part *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        set_slot_value(0x9F, -1);
        obj->state = part_launch_b;
    }
}

/* Counts the part's timer down; when it runs out, plays action 6 and moves on to part_launch_a,
 * which fires the shot. */
void part_countdown_b(struct Part *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->state = part_launch_a;
    }
}

/*
 * Waiting part state while its sprite's flag 8 is set: the sprite's frame counter (frame20) ticks up
 * to 0x20 while the timer runs. When the timer runs out it resets the frame to 0x10, stops song 0x117,
 * plays the closing action (8 when flag9C is set, else 5), clears slot value 0x8C and moves on to
 * part_launch_c.
 */
void part_anim_wait(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        obj->timer--;
        if ((s16)obj->timer > 0)
        {
            obj->sprite->frame20 += 1;
            if ((s8)obj->sprite->frame20 > 0x20)
            {
                obj->sprite->frame20 = 0x20;
            }
        }
        else
        {
            obj->sprite->frame20 = 0x10;
            sound_stop_song(0x117);
            if (obj->flag9C == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            }
            set_slot_value(0x8C, -1);
            obj->state = part_launch_c;
        }
    }
}

/* Once the wind-up animation is done: plays the throw animation, spawns shot object 0x4135
 * in front of the part (facing taken from its sprite), hooks it into the part's link and
 * aims it from just ahead of the part at the linked target's position, then waits. */
void part_launch_c(struct Part *obj)
{
    struct Part *shot;

    if (obj->sprite->flags12 & 8)
    {
        if (obj->flag9C == 0)
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        else
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        shot = (struct Part *)obj_spawn((struct PoolObj *)obj->owner, 0x4135, obj->baseA / 256 - 0x20, obj->baseB / 256 + 5,
                         obj->baseH / 256 + 0x14, ((u32)obj->sprite->flags11 << 25) >> 31, 1);
        obj->next = shot;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        part_child_flags(obj, shot);
        shot->callback68 = (void (*)(struct Part *))on_arrive;
        shot->link6C = obj->link6C;
        shot->link = obj->link;
        obj_list_push_default((struct SpriteObj *)shot);
        shot->handler5C = (void *)part_check_contact;
        shot->handler60 = (void *)part_check_contact;
        shot->kind74 = obj->kind74;
        shot->timer = 0;
        shot->flag9C = obj->flag9C;
        shot->limA0 = obj->limA0;
        shot->limA4 = obj->baseA + 0xFFFFE000;
        shot->countA8 = obj->baseB + 0x500;
        shot->targetA = obj->link->owner->unkD8;
        shot->targetB = obj->link->owner->unkDC;
        shot->state = part_track;
        shot->velA = 0x280;
        obj->state = part_owner_idle_b;
    }
}

extern struct Sys gSys;

/* The task part_setup_render starts (task_create_list_48) to run part_refresh_tiles. */
struct PartTileTask
{
    u8 filler0[4];
    u32 active;             /* 0 ends the task */
    struct Part *part;
};

extern u8 *gWorkBuf;
extern u8 gUnk_02000460[];
extern struct ModelCtx *gModelCtx;



/* State of the shot part_launch_c fires: each frame it moves velA left and takes the y on the line
 * from its launch point (limA4, countA8) to its target (targetA, targetB). Once it is more than 32 px
 * past the left edge of the screen it is put back at x 0xF600 by its owner, taken off the object list
 * and goes on to part_land_check. */
void part_track(struct Part *obj)
{
    s32 screen[3];
    s32 spanX = obj->limA4 - obj->targetA;
    s32 spanY = obj->countA8 - obj->targetB;
    register s16 *speed asm("r4") = &obj->velA;

    obj->posA -= *speed;
    obj->posB = (obj->posA - obj->limA4) * spanY / spanX + obj->countA8;
    screen[0] = obj->posA / 0x100;
    screen[1] = obj->posB / 0x100;
    screen[2] = obj->height / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    if (screen[0] < -0x20)
    {
        obj->posA = 0xF600;
        obj->posB = obj->owner->unk44 - 0x600;
        obj->height = obj->owner->unk48 + 0x2A00;
        obj_list_remove((struct SpriteObj *)obj);
        obj->state = part_land_check;
    }
}

/* Checks the part for contact. With nothing touched it lands: halves velA, clears velB and velH, sets
   its action to 1 and plays slot 0x11F, puts its owner in action 0xC and the watch state, and the part
   goes to part_offscreen. Returns the contact result (0 when it landed). */
u32 part_check_contact(struct Part *obj)
{
    u32 contact = query_contact(obj);
    u32 ret;

    if (contact == 0)
    {
        obj->velA = obj->velA / 2;
        obj->velB = contact;
        obj->velH = contact;
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        set_slot_value(0x11F, -1);
        sprite_set_action((struct SpriteObj *)(&obj->owner->sprite), 0xC, 0, 0);
        obj->owner->ownerState = part_owner_watch;
        obj->state = part_offscreen;
        ret = 0;
    }
    else
    {
        ret = contact;
    }
    return ret;
}

/* Falling part: each frame it drops posA by its velocity. Once posA is 10 pixels (0xA00 in 8.8) below
 * the owner's base height, the owner plays action 0xA, sets slot 0x2E to -1, goes idle, and the part is
 * released. */
void part_land_check(struct Part *part)
{
    part->posA -= part->velA;
    if (part->posA <= part->owner->baseH - 0xA00)
    {
        sprite_set_action((struct SpriteObj *)(&part->owner->sprite), 0xA, 0, 0);
        set_slot_value(0x2E, -1);
        part->owner->ownerState = part_owner_idle;
        obj_release((struct PoolObj *)part);
    }
}

/* Watches the part's sprite. While the sprite's flag bit 3 is clear, plays sound 0x7E when its animation
 * code (unk2C / 16) is 0x28. Once bit 3 is set the sprite is done: tells the owner (flag113), sets
 * flag bit 4 on the sprite and stops watching (state 0). */
void part_owner_watch(struct Part *obj)
{
    if ((obj->sprite->flags12 & 8) == 0)
    {
        if (obj->sprite->unk2C / 16 == 0x28)
        {
            set_slot_value(0x7E, -1);
        }
    }
    else
    {
        obj->owner->flag113 = 1;
        {
            u8 flags = obj->sprite->flags12;

            obj->sprite->flags12 = flags | 0x10;
        }
        obj->state = 0;
    }
}

/* Once the owner's sprite animation has finished (flags12 bit 3), plays action 0xD and moves on to
 * wait_for_index. */
void part_owner_idle(struct Part *owner)
{
    if (owner->sprite->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)owner, 0xD, 0, 0);
        owner->state = (void (*)(struct Part *))wait_for_index;
    }
}

/* Once the part's sprite animation has finished (flags12 bit 3), plays action 0xD and moves on to
 * part_unlinked_idle. */
void part_owner_idle_b(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->state = part_unlinked_idle;
    }
}

/* Clears the owner's flag113, sets flag9C from whether the linked part's owner has no
 * unkEC (-1 means none), then moves on to part_wait_ready_2. */
u32 part_check_link(struct Part *obj)
{
    obj->owner->flag113 = 0;
    if (obj->link->owner->unkEC == -1)
    {
        obj->flag9C = 0;
    }
    else
    {
        obj->flag9C = 1;
    }
    obj->state = part_wait_ready_2;
    return 1;
}

/*
 * Moves a flying part one frame: its position follows its base and velocity, and its vertical
 * velocity gains 0x20 each frame (gravity). Once its screen position is off the bottom edge (below
 * y 0x110) or the left edge (left of x -0x10), the part is released.
 */
void part_offscreen(struct Part *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    obj->posA = obj->baseA - obj->velA;
    obj->height = obj->baseH - (s16)obj->velH;
    obj->velH += 0x20;
    screenX = obj->posA / 0x100;
    screenY = obj->posB / 0x100;
    screenZ = obj->height / 0x100;
    offset_three_words_camera(&screenX, &screenY, &screenZ, 0);
    if (screenY > 0x110)
    {
        obj_release((struct PoolObj *)obj);
    }
    else if (screenX < -0x10)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Waits while the part is still in its list (next is set). Once it has been unlinked, plays action 0xD
 * and moves on to wait_for_index. */
void part_unlinked_idle(struct Part *obj)
{
    if (obj->next == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->state = (void (*)(struct Part *))wait_for_index;
    }
}

/* Waits until no state is busy, then starts the part's ready action (2) and moves on to part_setup_sprite. */
void part_wait_ready_2(struct Part *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = part_setup_sprite;
    }
}

/* Once the part's sprite animation has ended (flags12 bit 3), moves the part to the fixed targets
 * 0x8800 / 0x6800 at its base height, flags79 bit 5 set, speed 0x180, starts action 3, sets slot
 * value 0x6C to -1 and goes on to part_motion_wait. */
void part_setup_sprite(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        u8 *flags;
        obj->targetA = 0x8800;
        obj->targetB = 0x6800;
        obj->targetH = obj->baseH;
        flags = &obj->flags79;
        *flags |= 0x20;
        obj->size7C = 0x180;
        obj->step7A = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        set_slot_value(0x6c, -1);
        obj->state = part_motion_wait;
    }
}

/* Waits while the part's candidate (cand80) is still set. Once it is gone, stops the 0x6C song and
   starts the rest pose: action 4, or action 7 when flag9C is set. Sets a 10-frame timer, frame 0x10,
   and slot value 0x117 to -1, then goes on to part_anim_wait. */
void part_motion_wait(struct Part *obj)
{
    if (obj->cand80 == 0)
    {
        sound_stop_song(0x6C);
        if (obj->flag9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        }
        obj->timer = 0xA;
        obj->sprite->frame20 = 0x10;
        set_slot_value(0x117, -1);
        obj->state = part_anim_wait;
    }
}

/*
 * Falls under gravity (targetH is the vertical speed, stepH the gravity, all
 * 8.8 fixed point). On reaching the ground: spawns effect 0x273D and sets
 * slot 0x8B, spawns a chain object 20 px left and 8 px up of the base
 * position with 19 sprite nodes (run by part_update_nodes), then plays
 * action 0xF and goes on to part_setup_render.
 */
void part_fly_drop(struct Part *obj)
{
    struct Part *chain;
    struct SpriteNode *node;
    struct SpriteNode *head;
    u16 *timer;
    s32 i;

    obj->height += obj->targetH;
    obj->targetH -= obj->stepH;
    if (obj->height <= 0)
    {
        effect_spawn_at(0x273D, obj->baseA / 0x100, obj->baseB / 0x100 + 2, obj->baseH / 0x100, (struct Actor *)obj);
        set_slot_value(0x8B, -1);

        chain = (struct Part *)obj_spawn((struct PoolObj *)obj->owner, 0, obj->baseA / 0x100 - 0x14, obj->baseB / 0x100 - 8,
                          obj->baseH / 0x100, 1, 1);
        chain->next = obj->next;
        obj->next = chain;
        chain->limA4 = 0;
        chain->link6C = obj->link6C;
        chain->link = obj->link;
        chain->targetA = chain->posA;
        chain->targetB = chain->posB;
        chain->velA = 0;
        timer = &obj->timer;
        /* push 19 nodes, all at the chain's base position */
        for (i = 0; i < 19; i++)
        {
            node = sprite_node_alloc(chain->baseA, chain->baseB, chain->baseH);
            head = chain->spriteNodes;
            node->next = head;
            chain->spriteNodes = node;
        }
        chain->state = part_update_nodes;

        sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
        *timer = 1;
        obj->state = (void (*)(struct Part *))part_setup_render;
    }
}

/* Task started by part_setup_render. While the part has chain objects (part->next list), redraws
   the background under each chain and under each of its trail nodes as sprites (place_layer_tile,
   two tiles each from tile 0x200). Once the chains are gone, it restores OBJ palette 15
   (gUnk_02000460, saved in gWorkBuf + 0x3CD0) and the palette owners part_setup_render changed,
   frees the palettes place_layer_tile borrowed, and ends. */
void part_refresh_tiles(struct PartTileTask *task)
{
    struct Part *part;
    struct Part *chain;
    struct SpriteNode *node;
    u32 tile;
    s32 i;

    part = task->part;
    if (part->next != 0)
    {
        tile = 0x200;
        refresh_slot_flags();
        for (chain = part->next; chain != 0; chain = chain->next)
        {
            /* the chain itself starts like a node (spriteNodes, then its position) */
            for (node = (struct SpriteNode *)&chain->spriteNodes; node != 0; node = node->next)
            {
                place_layer_tile((s32)node->callback / 0x100, (s32)node->unk8 / 0x100, node->z / 0x100, 1, tile);
                tile += 2;
            }
        }
    }
    else
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gWorkBuf + 0x3CD0, gUnk_02000460, 0x20);
        gSys.objPalDirty |= 0x8000;
        gModelCtx->cells[15] = gModelCtx->cells[14];
        gModelCtx->cells[14] = gModelCtx->cells[13];
        for (i = 0; i < 15; i++)
        {
            if (gModelCtx->cells[i] == 0x1FFF)
            {
                gModelCtx->cells[i] = 0xFFFF;
            }
        }
        task->active = 0;
    }
}

/* After the drop, every limA0 frames (counted in countA8) spawns one more chain object 20 px left
   and 8 px up of the base position with 19 sprite nodes (run by part_update_nodes), counting the
   chains in timer; once timer passes flag9C, plays action 0x10 and goes on to wait_for_index. */
void part_spawn_timed(struct Part *obj)
{
    struct Part *chain;
    struct SpriteNode *node;
    struct SpriteNode *head;
    s32 i;

    obj->countA8 += 1;
    if (obj->countA8 >= obj->limA0)
    {
        obj->countA8 = 0;
        obj->timer += 1;
        if ((s16)obj->timer <= obj->flag9C)
        {
            chain = (struct Part *)obj_spawn((struct PoolObj *)obj->owner, 0, obj->baseA / 0x100 - 0x14, obj->baseB / 0x100 - 8,
                              obj->baseH / 0x100, 1, 1);
            chain->next = obj->next;
            obj->next = chain;
            chain->flag9C = 0;
            chain->limA0 = 0;
            chain->limA4 = 0;
            chain->link6C = obj->link6C;
            chain->link = obj->link;
            chain->targetA = chain->posA;
            chain->targetB = chain->posB;
            chain->velA = 0;
            /* push 19 nodes, all at the chain's base position */
            for (i = 0; i < 19; i++)
            {
                node = sprite_node_alloc(chain->baseA, chain->baseB, chain->baseH);
                head = chain->spriteNodes;
                node->next = head;
                chain->spriteNodes = node;
            }
            chain->state = part_update_nodes;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
            obj->state = (void (*)(struct Part *))wait_for_index;
        }
    }
}

/* One frame of a chain's orbit: its radius (flag9C, 8.8) grows by its speed (velA, +0x14 a frame),
   and the trail nodes are laid out on an ellipse around the orbit centre, trimmed where a node's y
   reaches 0x4000. The orbit links the object to its partner (or the partner's active candidate) when
   the radius reaches the partner's distance, and the object is released once the radius passes 0xC7. */
void part_update_nodes(struct Part *obj)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Part *partner;
    struct Part *cand;
    s32 *centerX;
    s32 *centerY;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *radiusSpeed;

    radiusSpeed = (u16 *)&obj->velA;
    *radiusSpeed += 0x14;
    obj->flag9C += obj->velA;
    radius = obj->flag9C / 0x100;
    node = (struct SpriteNode *)&obj->spriteNodes;
    prev = node;
    if (radius == 10)
    {
        set_slot_value(0x8C, -1);
    }
    centerX = &obj->targetA;
    centerY = &obj->targetB;
    i = 0;
    while (node != 0)
    {
        angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i * 0x60, 0x14) + 0x50;
        node->callback = (void (*))(obj->targetA + radius * (gCosineTable[angle & 0xFF] / 0x40));
        node->unk8 = (struct SpriteNode **)(*centerY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2);
        if ((s32)node->unk8 <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = (struct SpriteNode *)sprite_node_release(node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = obj->link;
    dxp = (partner->baseA - *centerX) / 0x100;
    dyp = (partner->baseB - *centerY) / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseH >= 0 && partner->baseH <= 0x7FF && obj->limA0 == 0)
    {
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)partner, 0xFF);
        obj->limA0 = 1;
    }
    cand = (struct Part *)active_candidate((struct Rec *)partner->owner);
    if (cand != 0)
    {
        partner = (struct Part *)((u8 *)cand + 8);
        dxp = (partner->baseA - *centerX) / 0x100;
        dyp = (partner->baseB - *centerY) / 0x100;
        dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseH >= 0 && partner->baseH <= 0x7FF && obj->limA4 == 0)
        {
            partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)partner, 0xFF);
            obj->limA4 = 1;
        }
    }
    if (radius > 0xC7)
    {
        obj_release((struct PoolObj *)obj);
    }
}
struct MotionObj
{
    u8 filler0[0x10];
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x79 - 0x1C];
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s16 motionProgress; /* how much of index one frame of motion_step covers */
    s32 index;          /* motion left to the target: 0 = arrived */
    s32 tgtX;           /* where the motion ends */
    s32 tgtY;
    s32 tgtH;
};

struct AppearObj
{
    u8 filler0[0x8];
    struct PartObj *unk08;
    u8 filler0C[0x10 - 0x0C];
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x28 - 0x1C];
    void *unk28;
    void *unk2C;
    u8 filler30[0x38 - 0x30];
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    void (*unk4C)(struct AppearObj *obj);
    u8 filler50[0x79 - 0x50];
    u8 unk79;
          u16 unk7A;
      u16 unk7C;
      s16 unk7E;
      u32 unk80;
    s32 unk84;
    s32 unk88;
    s32 unk8C;
    u8 filler90[0x92 - 0x90];
    u16 unk92;
    s32 unk94;
    s32 unk98;
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    s32 unkA8;
    u16 unkAC;
    u16 unkAE;
};


/* Once the object's pose shows (flag 8), plays action 0x10 and moves on to wait_for_index. */
void enter_wait_index_state(struct AppearObj *obj)
{
    if (obj->unk08->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
        obj->unk4C = (void (*)(struct AppearObj *))wait_for_index;
    }
}

// Starts the tile update: restores OBJ palette 15 from the copy saved in gWorkBuf + 0x3CD0, saves
// the model context's palette-owner mask (unk2A) in unk28 and sets every owner bit, then starts
// part_refresh_tiles and hands the object over to part_spawn_timed.
void part_setup_render(struct AppearObj *obj)
{
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gUnk_02000460, gWorkBuf + 0x3CD0, 0x20);
    gModelCtx->cells[14] = gModelCtx->cells[15];
    gModelCtx->cells[15] |= 0xFFFF;
    task_create_list_48(part_refresh_tiles, obj);
    obj->unk4C = (void (*)(struct AppearObj *))part_spawn_timed;
}

/* Fade step of an appearing part, once its record has flag 8 set (flags12 bit 3): while its counter
 * (unkAC) is below the target (unk9C), the part moves one step up (unk18 += 0x1000), plays action 0xC,
 * queues sound 0xD5 and goes on to part_fade_3. When the counter has reached the target it is
 * reset, plays action 0xE and goes on to part_fly_drop. */
void part_fade_2(struct AppearObj *obj)
{
    if (obj->unk08->flags12 & 8)
    {
        if ((s16)obj->unkAC < obj->unk9C)
        {
            obj->unk18 = obj->unk18 + 0x1000;
            sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
            set_slot_value(0xD5, -1);
            obj->unk4C = part_fade_3;
        }
        else
        {
            obj->unkAC = 0;
            sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
            obj->unk4C = (void (*)(struct AppearObj *))part_fly_drop;
        }
    }
}

/* Fade step that follows part_fade_2 while the part rises: each frame the record's fade counter (unk0C)
 * grows by 0x1400. After unkA4 frames the part has moved one step (unk18 -= 0x1000), one more step is
 * counted in unkAC, the fade counter and frame count are reset, action 0xD plays, and the part goes back
 * to part_fade_2. */
void part_fade_3(struct AppearObj *obj)
{
    obj->unk08->unkC = obj->unk08->unkC + 0x1400;
    obj->unkA8 = obj->unkA8 + 1;
    if (obj->unkA8 >= obj->unkA4)
    {
        obj->unkAC = obj->unkAC + 1;
        obj->unk08->unkC = 0;
        obj->unkA8 = 0;
        obj->unk18 = obj->unk18 + 0xFFFFF000;
        obj->unk4C = part_fade_2;
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
    }
}

/* Falling step of a dropping part. Its height (unk18) moves by the fall speed (unk8C), and the
 * speed drops by unk94 each frame. When the speed runs out, the part lands one 0x1000 step
 * lower, starts its 12-frame fade counter, plays action 0xC and sound 0xD5, and goes on to
 * part_fade_3. */
void part_drop_wait(struct AppearObj *obj)
{
    obj->unk18 = obj->unk18 + obj->unk8C;
    obj->unk8C = obj->unk8C - obj->unk94;
    if (obj->unk8C <= 0)
    {
        obj->unk18 = obj->unk18 + 0x1000;
        obj->unkA4 = 0xC;
        obj->unkA8 = 0;
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        set_slot_value(0xD5, -1);
        obj->unk4C = part_fade_3;
    }
}

/* When the pose's flag 0x08 is set: spawns effect 0x2734 at the object's position in pixels (y + 2), sets its unk8C and unk94 values, plays action 0xB, clears slot value 0x69 and hands over to part_drop_wait. */
void obj_appear_sprite(struct AppearObj *obj)
{
    if (obj->unk08->flags12 & 8)
    {
        effect_spawn_at(0x2734, obj->unk38 / 0x100, obj->unk3C / 0x100 + 2, obj->unk40 / 0x100, (struct Actor *)obj);
        obj->unk8C = 0x800;
        obj->unk94 = 0x80;
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        set_slot_value(0x69, -1);
        obj->unk4C = part_drop_wait;
    }
}

/* Init for an appear object with no pending entry (unk80 == 0): starts sprite action 0xA and sets its callback to obj_appear_sprite. */
void obj_init_unindexed(struct AppearObj *obj)
{
    if (obj->unk80 == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        obj->unk4C = obj_appear_sprite;
    }
}

/* When the game state is idle, starts the object's motion: target X (unkA4 in whole pixels, stored in 1/256
 * units), target Y 0x6A00, target height unk40, speed 0x280, then plays sprite action 9 and hands the object
 * over to obj_init_unindexed. */
void obj_start_motion_when_idle(struct AppearObj *obj)
{
    s32 busy = is_state_busy();
    s32 flags;
    if (busy == 0)
    {
        obj->unk84 = obj->unkA4 << 8;
        obj->unk88 = 0x6A00;
        obj->unk8C = obj->unk40;
        flags = obj->unk79;
        flags = flags | 0x20;
        obj->unk79 = flags;
        obj->unk7C = 0x280;
        obj->unk7A = busy;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        obj->unk4C = obj_init_unindexed;
    }
}

/* Arms an appearing object: on first use it gets a random timer (1-4, in unk9C) and the values 0x28 and 0x8C in
 * unkA0 and unkA4. Then it clears unkAC and hands the object to obj_start_motion_when_idle. Returns 1. */
u32 obj_randomize_timer(struct AppearObj *obj)
{
    if (obj->unk9C == 0)
    {
        obj->unk9C = (mt19937_next() & 3) + 1;
        obj->unkA0 = 0x28;
        obj->unkA4 = 0x8C;
    }
    obj->unkAC = 0;
    obj->unk4C = obj_start_motion_when_idle;
    return 1;
}
