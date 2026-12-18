/* Bros charge moves: random-jump orbit, charge-release and hold-decay wind-up, release,
 * orbiting child and jump arc. */

#include "global.h"
#include "struct/actor.h"
#include "struct/flags79_bits.h"
#include "struct/actor_data.h"
#include "struct/action_bits.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/actor_flags77_byte.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/pose_bits.h"
#include "struct/obj_flag_bits.h"
#include "struct/pose_flag_bits.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_charge.h"
#include "hero/bros_orbit.h"
#include "system/agb_main.h"
#include "structs.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

extern struct World *gWorld;

extern struct Sys gSys;

extern const u8 gAnim278[];
extern const u8 gAnim284[];
extern const u8 gAnim374[];
extern u8 *gParty;
#define ACTOR_ACTION_MASK 0x38  /* Actor.flags76 bits 3-5: set when the action must end */
#define ANIM_ORBIT_CHARGE 0x2025 /* sprite_set_action arg: the orbit's charge animation (frames 0-3) */
#define ANIM_ORBIT_WINDUP 0x2054 /* sprite_set_action arg: the second orbit's wind-up animation (frames 0-3) */
#define MARIO_ANIM_BASE 0x2000   /* sprite_set_action arg: Mario's battle animation set */
#define LUIGI_ANIM_BASE 0x204D   /* sprite_set_action arg: Luigi's battle animation set */
#define PARTY_HERO_SIZE 0x3C     /* one hero's record in gParty: Mario's at 0, Luigi's at 0x3C */
#define HERO_SLOT_MARIO -1       /* ActorData + 0xEC: which hero the actor is */
#define HERO_SLOT_LUIGI -2
#define HERO_ACTION_WIND_UP 4    /* crouch before the jump */
#define HERO_ACTION_JUMP 5
#define HERO_ACTION_FALL 6
#define HERO_ACTION_LAND 8

/* Pose.mode */
#define POSE_MODE_LOOP 0
#define POSE_MODE_HOLD_LAST 1


/*
 * Mario's jump after a random wait (slot HERO_SLOT_MARIO of random_jump_dispatch_slot_random_jump):
 * switches to Mario's animation table (gAnim278), copies the u16 at 0x2A of his gParty record into
 * his ActorData + 0x114, then crouches in a loop for 4-9 frames (random_jump_timer_arc_e) before
 * random_jump_start_jump_arc_e takes off. The arc starts (isqrt(0x689E40) - 0x58) / 2 above its base.
 * Returns 1 (handled).
 */
u32 random_jump_a(struct Actor *obj)
{
    s32 waitFrames;
    s32 root;
    s32 (*isqrt)(u32);
    u8 *hero;

    obj->anim = gAnim278;
    hero = gParty;
    obj->flags77.bits.unk77_6 = 0;
    obj->flags77.bits.unk77_5 = 0;
    obj->part->damageScale = *(u16 *)(hero + 0x2A);
    waitFrames = rand_below(6, mt19937_next()) + 4;
    if (waitFrames != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_WIND_UP, MARIO_ANIM_BASE, 0);
        obj->sprite->flags.bits.mode = POSE_MODE_LOOP;
        obj->param9C = waitFrames;
        obj->state = random_jump_timer_arc_e;
    }
    else
    {
        obj->state = random_jump_start_jump_arc_e;
    }
    isqrt = (s32 (*)(u32))gMathRoutines; /* gMathRoutines starts with the integer square root */
    root = isqrt(0x00689E40);
    obj->dh = (root - 0x58) / 2;
    return 1;
}

/*
 * Luigi's jump after a random wait (slot HERO_SLOT_LUIGI of random_jump_dispatch_slot_random_jump):
 * switches to Luigi's animation table (gAnim374), copies the u16 at 0x2A of his gParty record into
 * his ActorData + 0x114, then crouches in a loop for 10-31 frames (random_jump_timer_arc_f) before
 * random_jump_start_jump_arc_f takes off. The arc starts (isqrt(0x559440) - 0x48) / 2 above its base.
 * Returns 1 (handled).
 */
u32 random_jump_b(struct Actor *obj)
{
    s32 waitFrames;
    s32 root;
    s32 (*isqrt)(u32);
    u8 *hero;

    obj->anim = gAnim374;
    hero = gParty + PARTY_HERO_SIZE;
    obj->flags77.bits.unk77_6 = 0;
    obj->flags77.bits.unk77_5 = 0;
    obj->part->damageScale = *(u16 *)(hero + 0x2A);
    waitFrames = rand_below(22, mt19937_next()) + 10;
    if (waitFrames != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_WIND_UP, LUIGI_ANIM_BASE, 0);
        obj->sprite->flags.bits.mode = POSE_MODE_LOOP;
        obj->param9C = waitFrames;
        obj->state = random_jump_timer_arc_f;
    }
    else
    {
        obj->state = random_jump_start_jump_arc_f;
    }
    isqrt = (s32 (*)(u32))gMathRoutines; /* gMathRoutines starts with the integer square root */
    root = isqrt(0x00559440);
    obj->dh = (root - 0x48) / 2;
    return 1;
}

/* Starts the random-jump orbit move: spawns the orbiting child at obj's base point (in whole
 * pixels), in action mode 3 with its box bytes (unk44-unk49: -10, 8, -10, 10, -12, 4), phase 2,
 * aiming at obj's base X and its own base height, with animation gAnim284, on_arrive as its
 * callback and visible. Then resets the step, clears slot value 0x7C and runs the first wind-up
 * frame (random_jump_orbit_step_a). */
void random_jump_spawn_orbit_child_a(struct Actor *obj)
{
    struct Actor *child;
    u8 *act;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, 0, 1);
    obj->child = child;
    act = (u8 *)&child->mode;
    *act = *act | 6; // action mode 3
    child->unk44 = 0xF6;
    child->unk45 = 8;
    child->unk46 = 0xF6;
    child->unk47 = 0xA;
    child->unk48 = 0xF4;
    child->unk49 = 4;
    child->flags77.bits.phase = 2;
    child->targetX = obj->baseX;
    child->targetZ = child->baseZ;
    child->anim = gAnim284;
    act = (u8 *)&child->mode;
    *act = *act | 0x40;
    child->handler68 = on_arrive;
    ((struct Flags79Bits *)&child->flags)->bit0 = 1;
    obj->timer = 0;
    set_slot_value(0x7C, -1);
    random_jump_orbit_step_a(obj);
}

/* Orbit a, charging: while the actor's buttons stay held, step counts up and the charge animation
 * moves on a frame every 3 steps; at step 12 action 1 plays and random_jump_orbit_hold_a takes
 * over. Letting go earlier hands step * 2 to random_jump_orbit_step_b, which rewinds the charge.
 * Any action bits end the action. */
void random_jump_orbit_step_a(struct Actor *obj)
{
    u32 action;
    struct Sys *sys;

    obj->state = random_jump_orbit_step_a;
    action = obj->mode & ACTOR_ACTION_MASK;
    if (action != 0)
    {
        end_action(obj);
        return;
    }
    if ((s16)obj->timer == 0)
        sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_CHARGE, 0);
    if ((s16)obj->timer == 3)
        sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_CHARGE, 1);
    if ((s16)obj->timer == 6)
        sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_CHARGE, 2);
    if ((s16)obj->timer == 9)
        sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_CHARGE, 3);
    if ((s16)obj->timer != 12)
    {
        sys = &gSys;
        if ((sys->keys[1].held & obj->paramA8) == 0)
        {
            obj->timer = (s16)obj->timer * 2;
            obj->state = random_jump_orbit_step_b;
            return;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->sprite->flags.bits.mode = 0;
        obj->timer = action; /* 0 */
        obj->state = random_jump_orbit_hold_a;
    }
    obj->sprite->flags.bits.bit4 = 1;
    obj->timer++;
}

/*
 * The button was let go before the charge finished (random_jump_orbit_step_a doubled step):
 * counts step down by 3 a frame, rewinding the charge animation through frames 2, 1, 0. Once
 * step drops below 0, plays action 4 once (held on its last frame) and ends the action when it
 * is done (random_jump_end_action_if_pose_visible).
 */
void random_jump_orbit_step_b(struct Actor *obj)
{
    u8 *poseFlags;

    obj->state = random_jump_orbit_step_b;
    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    if ((s16)obj->timer < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->sprite->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 0xA);
        obj->sprite->flags.bits.bit4 = 0;
        obj->state = random_jump_end_action_if_pose_visible;
    }
    else
    {
        if ((s16)obj->timer <= 5)
        {
            if (obj->sprite->frame != 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
            }
        }
        else if ((s16)obj->timer <= 11)
        {
            if (obj->sprite->frame > 1)
            {
                sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
            }
        }
        else if ((s16)obj->timer <= 17)
        {
            if (obj->sprite->frame > 2)
            {
                sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
            }
        }
        /* pose->hold = 1 */
        poseFlags = (u8 *)obj->sprite + 0x12;
        *poseFlags = *poseFlags | 0x10;
        obj->timer = obj->timer - 3;
    }
}

/* Charge state after random_jump_orbit_step_a: while the attack's button (obj->paramA8, matched against
 * the held keys at gSys + 0x3C) stays down, step counts up and the pose's hold flag goes off after 24
 * frames. Letting go waits a random 10..31 frames (orbit_timer_a) before the orbit starts. Held past 49
 * frames the charge fails (action 5); data kind 0x1E instead waits there until gWorld[9]'s high nibble
 * is 1, then cancels with action 4. */
void random_jump_orbit_hold_a(struct Actor *obj)
{
    u32 held;
    struct Sys *sys;

    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    sys = &gSys;
    held = sys->keys[1].held & obj->paramA8;
    if (held == 0)
    {
        obj->param9C = rand_below(0x16, mt19937_next()) + 10;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->sprite->flags.bits.mode = 0;
        obj->state = orbit_timer_a;
        obj->timer = 0;
        return;
    }
    if ((s16)obj->timer > 49)
    {
        if (obj->part->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                obj->sprite->flags.bits.mode = 1;
                obj->sprite->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 10);
            }
            else
            {
                obj->timer = 50;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            obj->sprite->flags.bits.mode = 1;
        }
        obj->sprite->flags.bits.bit4 = 0;
        obj->state = random_jump_end_action_if_pose_visible;
        return;
    }
    if ((s16)obj->timer > 24)
    {
        obj->sprite->flags.bits.bit4 = 0;
    }
    obj->timer = obj->timer + 1;
}

/* One frame of orbit a: swings the child around a circle of radius 22 above obj's base point
 * (angle += angleSpeed, speed bent towards obj's facing), steps obj's animation 0x2025 through
 * frames 1-5, and at step 7 releases the child and goes on to random_jump_orbit_end_a. */
void random_jump_orbit_circle_a(struct Actor *obj)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;
    const s16 *cosTable;

    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    child = obj->child;
    ((struct ActionBits *)&child->mode)->mode = 1;
    child->paramA0 += child->paramA4;
    tableIdx = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(child->paramA0, 360);
    cosTable = gCosineTable;
    child->posX = obj->baseX + (cosTable[tableIdx & 0xFF] / 64) * 22;
    centerH = obj->baseZ + 0x1600;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 22;
    if (obj->sprite->mirror & 0x40)
        child->paramA4 += 0xC00;
    else
        child->paramA4 -= 0xC00;
    if ((s16)obj->timer == 2)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 1);
    if ((s16)obj->timer == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 2);
    if ((s16)obj->timer == 4)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 3);
    if ((s16)obj->timer == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 4);
    if ((s16)obj->timer == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 5);
    if ((s16)obj->timer == 7)
    {
        ((struct ActionBits *)&child->mode)->mode = 3;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->sprite->flags.bits.bit4 = 0;
        obj->sprite->flags.bits.mode = 0;
        obj->timer = 0;
        obj->state = random_jump_orbit_end_a;
        if (obj->part != NULL)
            ((struct ActorData *)obj->part)->lock = 1;
    }
    else
    {
        obj->sprite->flags.bits.bit4 = 1;
        obj->timer++;
    }
}

/* Starts the second random-jump orbit move: spawns the orbiting child at obj's base point (in whole
 * pixels), in action mode 3 with its box bytes (unk44-unk49: -10, 8, -10, 10, -12, 4), phase 2,
 * aiming at obj's base X and its own base height, with animation gAnim284, on_arrive as its
 * callback and visible. Then resets the step, clears slot value 0x7C and runs the first wind-up
 * frame (random_jump_orbit_step_c). */
void random_jump_spawn_orbit_child_b(struct Actor *obj)
{
    struct Actor *child;
    u8 *act;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, 0, 1);
    obj->child = child;
    act = (u8 *)&child->mode;
    *act = *act | 6; // action mode 3
    child->unk44 = 0xF6;
    child->unk45 = 8;
    child->unk46 = 0xF6;
    child->unk47 = 0xA;
    child->unk48 = 0xF4;
    child->unk49 = 4;
    child->flags77.bits.phase = 2;
    child->targetX = obj->baseX;
    child->targetZ = child->baseZ;
    child->anim = gAnim284;
    act = (u8 *)&child->mode;
    *act = *act | 0x40;
    child->handler68 = on_arrive;
    ((struct Flags79Bits *)&child->flags)->bit0 = 1;
    obj->timer = 0;
    set_slot_value(0x7C, -1);
    random_jump_orbit_step_c(obj);
}

/* Orbit b wind-up: while the actor's buttons (the held keys at gSys + 0x3C) stay down, step counts
 * up and shows wind-up frames 0-3 of animation 0x2054 every 2 steps. At step 8 the wind-up is
 * complete and random_jump_orbit_hold_b takes over; letting go earlier hands step * 3 to
 * random_jump_orbit_step_d, which winds the animation back down. Any action bits end the action. */
void random_jump_orbit_step_c(struct Actor *obj)
{
    u32 action;
    struct Sys *sys;

    obj->state = random_jump_orbit_step_c;
    action = obj->mode & ACTOR_ACTION_MASK;
    if (action != 0)
    {
        end_action(obj);
        return;
    }
          if ((s16)obj->timer == 0)
          sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_WINDUP, 0);
      if ((s16)obj->timer == 2)
          sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_WINDUP, 1);
      if ((s16)obj->timer == 4)
          sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_WINDUP, 2);
      if ((s16)obj->timer == 6)
          sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_WINDUP, 3);
    if ((s16)obj->timer != 8)
    {
        sys = &gSys;
        if ((sys->keys[1].held & obj->paramA8) == 0)
        {
            /* let go early: wind back down */
            obj->timer = (s16)obj->timer * 3;
            obj->state = random_jump_orbit_step_d;
            return;
        }
    }
    else
    {
        /* fully wound up */
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->sprite->flags.bits.mode = 0;
        obj->timer = action;
        obj->state = random_jump_orbit_hold_b;
    }
    obj->sprite->flags.bits.bit4 = 1;
    obj->timer++;
}

/* Orbit b, button let go during the wind-up (random_jump_orbit_step_c multiplied step by 3): plays
 * the wind-up frames of animation 0x2054 back to frame 0, two steps a frame, then cancels with
 * action 4 (speed 0xC0 / 12) and ends once that pose has finished. */
void random_jump_orbit_step_d(struct Actor *obj)
{
    u8 *poseFlags;

    obj->state = random_jump_orbit_step_d;
    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    if ((s16)obj->timer < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->sprite->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 12);
        obj->sprite->flags.bits.bit4 = 0;
        obj->state = random_jump_end_action_if_pose_visible;
    }
    else
    {
        if ((s16)obj->timer <= 5)
        {
            if (obj->sprite->frame != 0)
                sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_WINDUP, 0);
        }
        else if ((s16)obj->timer <= 11)
        {
            if (obj->sprite->frame > 1)
                sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_WINDUP, 1);
        }
        else if ((s16)obj->timer <= 17)
        {
            if (obj->sprite->frame > 2)
                sprite_set_action((struct SpriteObj *)obj, 0, ANIM_ORBIT_WINDUP, 2);
        }
        /* pose->hold = 1 */
        poseFlags = (u8 *)obj->sprite + 0x12;
        *poseFlags = *poseFlags | 0x10;
        obj->timer = obj->timer - 2;
    }
}

/* Orbit b, holding: while the actor's buttons stay held, counts obj->timer up (the pose stops
 * holding after step 0x17). Letting go waits 8-13 frames in orbit_timer_b, then swings the child.
 * Held past step 0x26 the jump ends instead: data kind 0x1E waits until gWorld[9]'s high nibble is
 * 1 and then plays action 4 (result 0xC0 / 12), any other kind plays action 5. */
void random_jump_orbit_hold_b(struct Actor *obj)
{
    u32 held;
    struct Sys *sys;

    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    sys = &gSys;
    held = sys->keys[1].held & obj->paramA8;
    if (held == 0)
    {
        obj->param9C = rand_below(6, mt19937_next()) + 8;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->sprite->flags.bits.mode = 0;
        obj->state = orbit_timer_b;
        obj->timer = 0;
        return;
    }
    if ((s16)obj->timer > 0x26)
    {
        if (obj->part->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                obj->sprite->flags.bits.mode = 1;
                obj->sprite->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 0xC);
            }
            else
            {
                obj->timer = 0x27;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            obj->sprite->flags.bits.mode = 1;
        }
        obj->sprite->flags.bits.bit4 = 0;
        obj->state = random_jump_end_action_if_pose_visible;
        return;
    }
    if ((s16)obj->timer > 0x17)
    {
        obj->sprite->flags.bits.bit4 = 0;
    }
    obj->timer = obj->timer + 1;
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (angle += angleSpeed, speed bent towards obj's facing), steps obj's animation 0x2054 through
 * frames 1-5, and at step 9 releases the child and goes on to random_jump_orbit_end_b. */
void random_jump_orbit_circle_b(struct Actor *obj)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;
    const s16 *cosTable;

    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    child = obj->child;
    ((struct ActionBits *)&child->mode)->mode = 1;
    child->paramA0 += child->paramA4;
    tableIdx = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(child->paramA0, 360);
    cosTable = gCosineTable;
    child->posX = obj->baseX + (cosTable[tableIdx & 0xFF] / 64) * 24;
    centerH = obj->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if (obj->sprite->mirror & 0x40)
        child->paramA4 += 0x998;
    else
        child->paramA4 -= 0x998;
                  if ((s16)obj->timer == 3)
          sprite_set_action((struct SpriteObj *)obj, 2, ANIM_ORBIT_WINDUP, 1);
    if ((s16)obj->timer == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, ANIM_ORBIT_WINDUP, 2);
    if ((s16)obj->timer == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, ANIM_ORBIT_WINDUP, 3);
    if ((s16)obj->timer == 7)
        sprite_set_action((struct SpriteObj *)obj, 2, ANIM_ORBIT_WINDUP, 4);
    if ((s16)obj->timer == 8)
        sprite_set_action((struct SpriteObj *)obj, 2, ANIM_ORBIT_WINDUP, 5);
    if ((s16)obj->timer == 9)
    {
        ((struct ActionBits *)&child->mode)->mode = 3;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->sprite->flags.bits.mode = 0;
        obj->sprite->flags.bits.bit4 = 0;
        obj->timer = 0;
        obj->state = random_jump_orbit_end_b;
        if (obj->part != NULL)
            ((struct ActorData *)obj->part)->lock = 1;
    }
    else
    {
        obj->sprite->flags.bits.bit4 = 1;
        obj->timer++;
    }
}

/* Last part of random jump orbit b: unlocks the actor's data, ends the action at once when flags76
 * bits 3-5 are set, and otherwise counts the steps and ends the action after step 23. */
void random_jump_orbit_end_b(struct Actor *obj)
{
    struct ActorData *data;
    u16 prevStep;

    data = (struct ActorData *)obj->part;
    if (data != 0)
    {
        data->lock = 0;
    }
    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    prevStep = obj->timer;
    obj->timer = prevStep + 1;
    if ((s16)prevStep > 0x17)
    {
        end_action(obj);
    }
}

/* Orbit step, timer phase: ends the action when its flags say so, otherwise counts the timer down. When the timer runs out, the orbiting child starts a half turn (0xB400 at speed 0xA00), the actor takes sprite action 2, its pose gets the hold bit, and the orbit moves on to random_jump_orbit_circle_b. */
void orbit_timer_b(struct Actor *obj)
{
    struct Actor *child;
    u8 *poseByte;

    if (obj->mode & ACTOR_ACTION_MASK)
    {
        end_action(obj);
        return;
    }
    if (obj->param9C > 0)
    {
        obj->param9C = obj->param9C - 1;
        return;
    }
    child = obj->child;
    child->paramA0 = 0xB400;
    child->paramA4 = 0xA00;
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    poseByte = (u8 *)obj->sprite + 0x12;
    *poseByte = *poseByte | 0x10;
    obj->state = random_jump_orbit_circle_b;
}

/* Each frame of the orbit's end: frees the actor's data lock, ends the action when the
 * action-end bits are set, and otherwise counts the step and ends the action after 20. */
void random_jump_orbit_end_a(struct Actor *obj)
{
    struct ActorData *data;
    u16 step;

    data = (struct ActorData *)obj->part;
    if (data != 0)
    {
        data->lock = 0;
    }
    if (obj->mode & ACTOR_ACTION_MASK)
    {
        end_action(obj);
        return;
    }
    step = obj->timer;
    obj->timer = step + 1;
    if ((s16)step > 0x13)
    {
        end_action(obj);
    }
}

/* Counts down the orbit timer, then sends the child into its orbit and switches the object to the
   circling state. Ends the action when the object's flags say so. */
void orbit_timer_a(struct Actor *obj)
{
    struct Actor *child;
    u8 *poseFlags;

    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    if (obj->param9C > 0)
    {
        obj->param9C = obj->param9C - 1;
        return;
    }
    child = obj->child;
    child->paramA0 = 0xB400;
    child->paramA4 = -0x1CC;
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    poseFlags = (u8 *)obj->sprite + 0x12;
    *poseFlags = *poseFlags | 0x10;
    obj->state = random_jump_orbit_circle_a;
}

/* Ends the action when one of its sub-action bits (ACTOR_ACTION_MASK) is set, or once the pose's
 * animation has reached its end (pose->visible, set at the end of a hold-last-frame animation). */
void random_jump_end_action_if_pose_visible(struct Actor *obj)
{
    if (obj->mode & ACTOR_ACTION_MASK)
    {
        end_action(obj);
    }
    else if (obj->sprite->flags.bits.animDone)
    {
        end_action(obj);
    }
}

/* Set up a hero's random jump: clear its two switches, copy the u16 at +0x2C of its gParty record
   (the record index is the bitwise NOT of data.slot) into the data's slot value, then hand over to
   random_jump_dispatch_slot_spawn with end_action as the callback. Returns 1. */
u32 random_jump_setup_slot_spawn(struct Actor *obj)
{
    s32 partyIndex;
    u32 *slotValue;
    u8 *member;

    obj->flags77.bits.unk77_6 = 0;
    obj->flags77.bits.unk77_5 = 0;
    slotValue = (u32 *)&obj->part->damageScale;
    member = gParty;
    partyIndex = ~obj->part->slot;
    member = member + 0x3C * partyIndex;
    *slotValue = *(u16 *)(member + 0x2C);
    obj->state = random_jump_dispatch_slot_spawn;
    obj->handler68 = end_action;
    return 1;
}

/* Starts Luigi's random jump: sets slot 0x2B to -1, plays the jump animation holding its last frame,
 * launches the actor upward at speed 0x48, then hands over to the orbit's rise state. */
void random_jump_start_jump_arc_f(struct Actor *obj)
{
    set_slot_value(0x2B, -1);
    obj->dhStep = -0x48;
    sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_JUMP, LUIGI_ANIM_BASE, 0);
    obj->sprite->flags.bits.mode = POSE_MODE_HOLD_LAST;
    obj->state = hold_orbit_arc_rise_f;
}

void random_jump_timer_arc_f(struct Actor *obj)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    obj->param9C = obj->param9C - 1;
    if (obj->param9C <= 0)
    {
        obj->sprite->animSpeed = 0x10;
        random_jump_start_jump_arc_f(obj);
    }
}

/* Starts the jump arc: sets slot 0x2B to -1, gives the actor an upward speed of -0x58, plays action 5
 * (param 0x2000), sets its pose mode to 1, then goes on to hold_orbit_arc_rise_e. */
void random_jump_start_jump_arc_e(struct Actor *obj)
{
    set_slot_value(0x2B, -1);
    obj->dhStep = -0x58;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    obj->sprite->flags.bits.mode = 1;
    obj->state = hold_orbit_arc_rise_e;
}

/* Counts the crouch timer down one frame; when it runs out, sets the pose result to 0x10 and starts the random jump. */
void random_jump_timer_arc_e(struct Actor *obj)
{
    obj->param9C = obj->param9C - 1;
    if (obj->param9C <= 0)
    {
        obj->sprite->animSpeed = 0x10;
        random_jump_start_jump_arc_e(obj);
    }
}

/* Starts the random jump of the hero this actor stands for (its slot in ActorData + 0xEC): Mario
   (HERO_SLOT_MARIO) or Luigi (HERO_SLOT_LUIGI). Then on_arrive runs when the jump ends. */
u32 random_jump_dispatch_slot_random_jump(struct Actor *obj)
{
    s16 slot;

    slot = ((struct ActorData *)obj->part)->partner;
    if (slot == HERO_SLOT_MARIO)
    {
        random_jump_a(obj);
    }
    else if (slot == HERO_SLOT_LUIGI)
    {
        random_jump_b(obj);
    }
    obj->handler68 = on_arrive;
    return 1;
}

/* Spawns the orbit child for the hero this actor stands for: Mario (HERO_SLOT_MARIO) uses the _a
 * variant, anyone else the _b one. */
void random_jump_dispatch_slot_spawn(struct Actor *obj)
{
    if (((struct ActorData *)obj->part)->partner == HERO_SLOT_MARIO)
    {
        random_jump_spawn_orbit_child_a(obj);
    }
    else
    {
        random_jump_spawn_orbit_child_b(obj);
    }
}

/* Rise of a Luigi orbit jump arc: each frame adds speed to dh (the height offset above baseH) and
 * sets h = baseH + dh. Once dh is 0 or below, the hero lands in arc_land_f; if it doesn't park in a
 * slot it starts the fall animation, holds its last frame and sets phase 1. */
void hold_orbit_arc_rise_f(struct Actor *obj)
{
    obj->dh = obj->dh + obj->dhStep;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh <= 0)
    {
        obj->state = arc_land_f;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_FALL, LUIGI_ANIM_BASE, 0);
            obj->sprite->flags.bits.mode = POSE_MODE_HOLD_LAST;
            obj->flags77.bits.phase = 1;
        }
    }
}

/* Rising part of a held orbit jump: the vertical speed (dh) grows by speed each frame and the
 * height follows it. When dh is no longer positive the apex is past: the arc switches to
 * hold_orbit_arc_land_e, unless try_park_in_slot takes the actor. Otherwise it plays action 6
 * and sets the pose and phase flags. */
void hold_orbit_arc_rise_e(struct Actor *obj)
{
    obj->dh = obj->dh + obj->dhStep;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh <= 0)
    {
        obj->state = (void (*)(struct Actor *))hold_orbit_arc_land_e;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
            obj->sprite->flags.bits.mode = 1;
            obj->flags77.bits.phase = 1;
        }
    }
}

/* A jump's landing: gravity pulls the actor down each frame until its feet reach the floor,
   then it plays the landing action and hands over to finish_if_pose_visible_g. */
void arc_land_f(struct Actor *obj)
{
    obj->dh = obj->dh + obj->dhStep;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ <= ((struct ActorData *)obj->part)->ground)
    {
        obj->flags77.bits.phase = 0;
        obj->posZ = ((struct ActorData *)obj->part)->ground;
        sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_LAND, LUIGI_ANIM_BASE, 0);
        obj->sprite->flags.bits.mode = POSE_MODE_HOLD_LAST;
        obj->state = (void (*)(struct Actor *))finish_if_pose_visible_g;
    }
}

#define POSE_ANIM_DONE 0x08 // Pose.flags: the current animation has finished
/* obj->action bits that interrupt a move in progress (it then calls end_action) */
#define OBJ_ACTION_INTERRUPT 0x38
/* sprite_set_action animation of the charge wind-up (frames 0-3) */
#define ANIM_CHARGE_WINDUP 0x2025

struct Obj
{
    u8 filler0[0x08];
    struct Sprite *pose;
    u8 filler0C[0x04];
    s32 x;
    u8 filler14[0x04];
    s32 h;
    u8 filler1C[0x0C];
    struct ActorPart *data;
    u8 filler2C[0x04];
    struct Obj *child;
    u8 filler34[0x04];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 shape[0x06];
    u8 filler4A[0x02];
    void (*state)(struct Obj *);
    u8 filler50[0x18];
    u32 callback;
    u32 anim;
    u8 filler70[0x06];
    u8 action;
    u8 flags;
    u8 filler78;
    u8 flags79;
    u8 filler7A[0x0A];
    u32 target;
    u8 filler88[0x04];
    u32 target2;
    u8 filler90[0x04];
    s32 speed;
    u8 filler98[0x04];
    u32 timer;
    u32 angle;
    s32 velocity;
    u32 buttons;
    s16 step;
    u8 fillerAE[0x04];
    u16 dh;
};


/* Landing part of a jump arc for the hold/release family: each frame adds speed to dh and sets
   h = baseH + dh, until h reaches the ground. Then it plays landing action 8 with pose mode 1 and
   waits for the pose to show the landing (finish_if_pose_visible_h). */
void hold_orbit_arc_land_e(struct Obj *obj)
{
    s32 newH;
    struct Sprite *pose;

    obj->dh += obj->speed;
    newH = obj->baseH + (s16)obj->dh;
    obj->h = newH;
    if (newH <= obj->data->targetH)
    {
        ((struct ObjFlagBits *)&obj->flags)->phase = 0;
        obj->h = obj->data->targetH;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        pose = obj->pose;
        ((struct PoseBits *)&pose->flags.byte)->mode = 1;
        obj->state = finish_if_pose_visible_h;
    }
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the actor stops here. */
void finish_if_pose_visible_g(struct Obj *obj)
{
    if (obj->pose->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Waits for the landing pose's animation to finish, then plays sprite action 0 (arg 0x2000) and clears the state so the object stops here. */
void finish_if_pose_visible_h(struct Obj *obj)
{
    if (obj->pose->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Starts the jump of the hero in slot -1 (party entry 0; _b is entry 1): copies the party entry's
   u16 at 0x2A into data->slotValue, then waits a random 8-15 frames in action 4
   (timer_start_jump_b) before charge_release_start_jump_arc_b jumps off at speed -0x58. dh gets
   (sqrt(0x6E1E40) - 0x58) / 2, using the RAM copy of the square root routine. */
s32 hold_orbit_random_pause_jump_a(struct Obj *obj)
{
    struct Sprite *pose;
    struct ActorPart *data;
    u8 *party;
    u32 delay;
    void (*next)(struct Obj *);
    u32 (*sqrt)(u32);
    s32 root;

    obj->anim = (u32)gAnim278;
    party = gParty; /* entry 0 */
    ((struct ObjFlagBits *)&obj->flags)->switchB = 0;
    ((struct ObjFlagBits *)&obj->flags)->switchA = 0;
    data = obj->data;
    data->damageScale = *(u16 *)(party + 0x2A);
    delay = rand_below(8, mt19937_next()) + 8;
    if (delay != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
        pose = obj->pose;
        ((struct PoseBits *)&pose->flags.byte)->mode = 0;
        obj->timer = delay;
        next = timer_start_jump_b;
    }
    else
    {
        next = charge_release_start_jump_arc_b;
    }
    obj->state = next;
    sqrt = (u32 (*)(u32))gMathRoutines;
    root = sqrt(0x006E1E40);
    obj->dh = (root - 0x58) / 2;
    return 1;
}

/* Starts the jump of the hero in slot -2 (party entry 1; _a is entry 0): copies the party entry's
   u16 at 0x2A into data->slotValue, then waits a random 10-31 frames in action 4
   (timer_start_jump_a) before charge_release_start_jump_arc_a jumps off at speed -0x48. dh gets
   (sqrt(0x5A1440) - 0x48) / 2, using the RAM copy of the square root routine. */
s32 hold_orbit_random_pause_jump_b(struct Obj *obj)
{
    struct Sprite *pose;
    struct ActorPart *data;
    u8 *party;
    u32 delay;
    void (*next)(struct Obj *);
    u32 (*sqrt)(u32);
    s32 root;

    obj->anim = (u32)gAnim374;
    party = gParty;
    party += 0x3C; /* entry 1 */
    ((struct ObjFlagBits *)&obj->flags)->switchB = 0;
    ((struct ObjFlagBits *)&obj->flags)->switchA = 0;
    data = obj->data;
    data->damageScale = *(u16 *)(party + 0x2A);
    delay = rand_below(0x16, mt19937_next()) + 0xA;
    if (delay != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
        pose = obj->pose;
        ((struct PoseBits *)&pose->flags.byte)->mode = 0;
        obj->timer = delay;
        next = timer_start_jump_a;
    }
    else
    {
        next = charge_release_start_jump_arc_a;
    }
    obj->state = next;
    sqrt = (u32 (*)(u32))gMathRoutines;
    root = sqrt(0x005A1440);
    obj->dh = (root - 0x48) / 2;
    return 1;
}

/* Start of hold orbit b: spawns the child the actor holds at its base position in pixels (action
 * mode 3, hit box x -10/8, y -10/10, h -12/4, animation gAnim284, on_arrive when it lands), plays
 * sound 0x7C and runs the charge wind-up, hold_charge_a, from step 0. */
void hold_orbit_spawn_orbit_child_b(struct Obj *obj)
{
    struct Obj *child;
    struct ActorPart *data;
    s32 x;
    s32 y;
    s32 h;
    u8 *flags;

    data = obj->data;
    x = obj->baseX / 256;
    y = obj->baseY / 256;
    h = obj->baseH / 256;
    child = (struct Obj *)obj_spawn((struct PoolObj *)data, 0, x, y, h, 0, 1);
    obj->child = child;
    flags = &child->action;
    *flags = *flags | 6; /* action mode 3 */
    child->shape[0] = -10;
    child->shape[1] = 8;
    child->shape[2] = -10;
    child->shape[3] = 10;
    child->shape[4] = -12;
    child->shape[5] = 4;
    ((struct ObjFlagBits *)&child->flags)->phase = 2;
    child->target = obj->baseX;
    child->target2 = child->baseH;
    child->anim = (u32)gAnim284;
    *flags = *flags | 0x40;
    child->callback = (u32)on_arrive;
    flags = &child->flags79;
    *flags = *flags | 1;
    obj->step = 0;
    set_slot_value(0x7C, -1);
    hold_charge_a(obj);
}

/*
 * Charge a, winding up: while the attack's buttons stay held, shows frames 0-3 of sprite 0x2025
 * (one every 2 frames, the pose frozen on it). At step 8 it is fully charged: action 1 loops and
 * charge_release_hold_idle_a takes over. Let go earlier: step is doubled and
 * charge_release_hold_release_a rewinds the charge. Interrupt bits end the action.
 */
void hold_charge_a(struct Obj *obj)
{
    u32 interrupt;

    obj->state = hold_charge_a;
    interrupt = obj->action & OBJ_ACTION_INTERRUPT;
    if (interrupt != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    if (obj->step == 0)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
    if (obj->step == 2)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
    if (obj->step == 4)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
    if (obj->step == 6)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 3);
    if (obj->step != 8)
    {
        if ((gSys.keys[1].held & obj->buttons) == 0)
        {
            obj->step *= 2;
            obj->state = charge_release_hold_release_a;
            return;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 0; /* loop */
        obj->step = interrupt; /* 0: counts the frames held from now on */
        obj->state = charge_release_hold_idle_a;
    }
    ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 1;
    obj->step++;
}

/*
 * The button was let go before the charge finished (hold_charge_a doubled step): counts step
 * down by 2 a frame, rewinding the charge animation through frames 2, 1, 0. Once step drops
 * below 0, plays action 4 once (held on its last frame) and ends the action when it is done
 * (charge_release_end_action_if_busy).
 */
void charge_release_hold_release_a(struct Obj *obj)
{
    u32 action;

    obj->state = charge_release_hold_release_a;
    action = obj->action & 0x38;
    if (action != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    if (obj->step < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 1;
        obj->pose->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 8);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        obj->state = charge_release_end_action_if_busy;
        return;
    }
    if (obj->step <= 3)
    {
        if (obj->pose->frame != 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
    }
    else if (obj->step <= 7)
    {
        if (obj->pose->frame > 1)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
    }
    else if (obj->step <= 11)
    {
        if (obj->pose->frame > 2)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
    }
    ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 1;
    obj->step -= 2;
}

/* Fully charged (after hold_charge_a), button still held; step counts the frames held. Interrupted
   (action bits 0x38): ends the action. Button released: waits 10-14 frames with action 6, then
   charge_release_timer_start_orbit_a swings the child. Held past 49 frames: kind 0x1E plays
   action 4 (result 0xC0 / 8) only while gWorld[9]'s high nibble is 1 and otherwise keeps waiting;
   other kinds play action 5. Either way it ends with charge_release_end_action_if_busy. The pose's
   busy bit is cleared after 25 frames held. */
void charge_release_hold_idle_a(struct Obj *obj)
{
    u32 action;
    u32 held;

    action = obj->action & 0x38;
    if (action != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    held = gSys.keys[1].held & obj->buttons;
    if (held == 0)
    {
        obj->timer = rand_below(5, mt19937_next()) + 0xA;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 0;
        obj->state = charge_release_timer_start_orbit_a;
        obj->step = held;
        return;
    }
    if (obj->step > 0x31)
    {
        if (obj->data->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 1;
                obj->pose->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 8);
            }
            else
            {
                obj->step = 0x32;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 1;
        }
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        obj->state = charge_release_end_action_if_busy;
    }
    else
    {
        if (obj->step > 0x18)
            ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        obj->step++;
    }
}

/* One frame of orbit a: swings the child around a circle of radius 22 above obj's base point
 * (angle += velocity, velocity bent towards obj's facing), steps obj's animation 0x2025 through
 * frames 1-5, and at step 7 releases the child and goes on to step_end_action_b. */
void charge_release_orbit_circle_a(struct Obj *obj)
{
    struct Obj *child;
    u32 tableIdx;
    s32 centerH;
    const s16 *cosTable;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    child = obj->child;
    ((struct PoseBits *)&child->action)->mode = 1;
    child->angle += child->velocity;
    tableIdx = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(child->angle, 360);
    cosTable = gCosineTable;
    child->x = obj->baseX + (cosTable[tableIdx & 0xFF] / 64) * 22;
    centerH = obj->baseH + 0x1600;
    child->h = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 22;
    if ((obj->pose->mirror & 0x40) != 0)
        child->velocity += 0xC00;
    else
        child->velocity -= 0xC00;
    if (obj->step == 2)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 1);
    if (obj->step == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 2);
    if (obj->step == 4)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 3);
    if (obj->step == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 4);
    if (obj->step == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 5);
    if (obj->step == 7)
    {
        ((struct PoseBits *)&child->action)->mode = 3;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 0;
        obj->step = 0;
        obj->state = step_end_action_b;
        if (obj->data != 0)
            ((struct DataLockBits *)&obj->data->unk111)->locked = 1;
    }
    else
    {
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 1;
        obj->step++;
    }
}

// Starts the charge-release move: spawns the orbiting child at obj's base point (in whole
// pixels), in action mode 3 with its box bytes (shape: -10, 8, -10, 10, -12, 4), phase 2, aiming
// (target, target2) at obj's base X and its own base height, with animation gAnim284 and
// on_arrive as its callback. Then resets the step, clears slot value 0x7C and runs the first
// wind-up frame (charge_release_hold_step_a).
void charge_release_spawn_orbit_child_a(struct Obj *obj)
{
    struct Obj *child;
    u8 *act;

    child = (struct Obj *)obj_spawn((struct PoolObj *)obj->data, 0, obj->baseX / 256, obj->baseY / 256, obj->baseH / 256, 0, 1);
    obj->child = child;
    act = &child->action;
    *act = *act | 6; // action mode 3
    child->shape[0] = 0xF6;
    child->shape[1] = 8;
    child->shape[2] = 0xF6;
    child->shape[3] = 0xA;
    child->shape[4] = 0xF4;
    child->shape[5] = 4;
    ((struct ObjFlagBits *)&child->flags)->phase = 2;
    child->target = obj->baseX;
    child->target2 = child->baseH;
    child->anim = (u32)gAnim284;
    *act = *act | 0x40;
    child->callback = (u32)on_arrive;
    act = &child->flags79;
    *act = *act | 1;
    obj->step = 0;
    set_slot_value(0x7C, -1);
    charge_release_hold_step_a(obj);
}

/* Charge b, winding up while the actor's buttons are held: steps animation 0x2054 through frames
 * 0-3 every 3 frames. Let go early: step becomes frames held * 3 and hold_release_b rewinds it.
 * Fully wound (step 12): plays action 1 looping and goes on to charge_release_hold_idle_b.
 * Action bits OBJ_ACTION_INTERRUPT end the move. */
void charge_release_hold_step_a(struct Obj *obj)
{
    u32 interrupt;

    obj->state = charge_release_hold_step_a;
    interrupt = obj->action & OBJ_ACTION_INTERRUPT;
    if (interrupt != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    if (obj->step == 0)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
    if (obj->step == 3)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
    if (obj->step == 6)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
    if (obj->step == 9)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 3);
    if (obj->step != 12)
    {
        if ((gSys.keys[1].held & obj->buttons) == 0)
        {
            obj->step *= 3;
            obj->state = hold_release_b;
            return;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 0;
        obj->step = interrupt; /* 0 */
        obj->state = charge_release_hold_idle_b;
    }
    ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 1;
    obj->step++;
}

/* Charge b let go before it was fully wound up (charge_release_hold_step_a sets step = frames
 * held * 3): plays animation 0x2054's wind-up frames 2, 1, 0 back in reverse, 3 steps per frame,
 * while the pose has that many frames. Once step drops below 0, plays action 4 (result 0xC0 / 12)
 * and ends with charge_release_end_action_if_busy. Action bits 0x38 interrupt it. */
void hold_release_b(struct Obj *obj)
{
    u32 interrupt;

    obj->state = hold_release_b;
    interrupt = obj->action & 0x38;
    if (interrupt != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    if (obj->step < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 1;
        obj->pose->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 12);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        obj->state = charge_release_end_action_if_busy;
        return;
    }
    if (obj->step <= 8)
    {
        if (obj->pose->frame != 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
    }
    else if (obj->step <= 17)
    {
        if (obj->pose->frame > 1)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
    }
    else if (obj->step <= 26)
    {
        if (obj->pose->frame > 2)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
    }
    ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 1;
    obj->step -= 3;
}

/* Charge b, holding: while the actor's buttons stay held, counts obj->step up (the pose stops
 * being busy after step 0x1D). Letting go waits 10-14 frames in charge_release_timer_start_orbit_b.
 * Held past step 0x2C the move ends: data kind 0x1E waits until gWorld[9]'s high nibble is 1 and
 * then plays action 4 (result 0xC0 / 12), any other kind plays action 5. */
void charge_release_hold_idle_b(struct Obj *obj)
{
    u32 action;
    u32 held;

    action = obj->action & 0x38;
    if (action != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    held = gSys.keys[1].held & obj->buttons;
    if (held == 0)
    {
        obj->timer = rand_below(5, mt19937_next()) + 0xA;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 0;
        obj->state = charge_release_timer_start_orbit_b;
        obj->step = held;
        return;
    }
    if (obj->step > 0x2C)
    {
        if (obj->data->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 1;
                obj->pose->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 0xC);
            }
            else
            {
                obj->step = 0x2D;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 1;
        }
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        obj->state = charge_release_end_action_if_busy;
    }
    else
    {
        if (obj->step > 0x1D)
            ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        obj->step++;
    }
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (angle += velocity, velocity bent towards obj's facing), steps obj's animation 0x2054 through
 * frames 1-5, and at step 9 releases the child and goes on to step_end_action_a. */
void charge_release_orbit_circle_b(struct Obj *obj)
{
    struct Obj *child;
    const s16 *cosTable;
    u32 tableIdx;
    s32 centerH;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    child = obj->child;
    ((struct PoseBits *)&child->action)->mode = 1;
    child->angle += child->velocity;
    tableIdx = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(child->angle, 360);
    cosTable = gCosineTable;
    child->x = obj->baseX + (cosTable[tableIdx & 0xFF] / 64) * 24;
    centerH = obj->baseH + 0x1A00;
    child->h = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if ((obj->pose->mirror & 0x40) != 0)
        child->velocity += 0x998;
    else
        child->velocity -= 0x998;
    if (obj->step == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 1);
    if (obj->step == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 2);
    if (obj->step == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 3);
    if (obj->step == 7)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 4);
    if (obj->step == 8)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 5);
    if (obj->step == 9)
    {
        ((struct PoseBits *)&child->action)->mode = 3;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 0;
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        obj->step = 0;
        obj->state = step_end_action_a;
        if (obj->data != 0)
            ((struct DataLockBits *)&obj->data->unk111)->locked = 1;
    }
    else
    {
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 1;
        obj->step++;
    }
}

/* Ending state of the step-based orbit: unlocks the object's data, then ends the action at once if an action kind
 * was set (action bits 3-5, the action was interrupted), otherwise after 24 frames of step counting. */
void step_end_action_a(struct Obj *obj)
{
    struct ActorPart *data;
    u16 previousStep;

    data = obj->data;
    if (data != 0)
    {
        ((struct DataLockBits *)&data->unk111)->locked = 0;
    }
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else
    {
        previousStep = obj->step;
        obj->step = previousStep + 1;
        if ((s16)previousStep > 0x17)
        {
            end_action((struct Actor *)obj);
        }
    }
}

/* After a release: ends the action if one is still running, counts the timer down, and once it
 * runs out starts the orbit: the child spins at angle 0xB400 with velocity 0xA00, action 2
 * plays, the pose gets the hold flag (0x10) and the state moves to charge_release_orbit_circle_b. */
void charge_release_timer_start_orbit_b(struct Obj *obj)
{
    struct Sprite *pose;
    s32 flags;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else if ((s32)obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        obj->child->angle = 0xB400;
        obj->child->velocity = 0xA00;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        pose = obj->pose;
        flags = pose->flags.byte;
        flags |= 0x10;
        pose->flags.byte = flags;
        obj->state = charge_release_orbit_circle_b;
    }
}

/* End of a step whose action runs up to step 0x13: unlocks the object's data, then ends the action at once
   if its action has flags 0x38 set; otherwise advances obj->step and ends the action once the step passes 0x13. */
void step_end_action_b(struct Obj *obj)
{
    struct ActorPart *data;
    u16 prevStep;

    data = obj->data;
    if (data != 0)
    {
        ((struct DataLockBits *)&data->unk111)->locked = 0;
    }
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else
    {
        prevStep = obj->step;
        obj->step = prevStep + 1;
        if ((s16)prevStep > 0x13)
        {
            end_action((struct Actor *)obj);
        }
    }
}

/* Waits out the release timer after the charge button was let go (set by charge_release_hold_idle_a). An
 * interrupted action ends the action. Otherwise the timer counts down, and once it reaches zero the child
 * is swung (angle 0xB400, velocity -0x1CC), action 2 starts, the pose gets flag 0x10 and the state moves on
 * to charge_release_orbit_circle_a. */
void charge_release_timer_start_orbit_a(struct Obj *obj)
{
    struct Sprite *pose;
    s32 flags;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else if ((s32)obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        obj->child->angle = 0xB400;
        obj->child->velocity = -0x1CC;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        pose = obj->pose;
        flags = pose->flags.byte;
        flags |= 0x10;
        pose->flags.byte = flags;
        obj->state = charge_release_orbit_circle_a;
    }
}

/* Ends the object's current action when an interrupting action bit (OBJ_ACTION_INTERRUPT) is set, or
     when its pose is flagged POSE_ANIM_DONE. Last step of the charge/release state chain. */
void charge_release_end_action_if_busy(struct Obj *obj)
{
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else if (obj->pose->flags.byte & 8)
    {
        end_action((struct Actor *)obj);
    }
}

/* Clears the object's two switch flags, copies the 16-bit value at offset 0x2C of its party entry (entry
 * ~slot in gParty, 0x3C bytes each) into the data's slot value, then moves the object on to
 * charge_release_dispatch_slot_spawn. Returns 1. */
s32 charge_release_setup_slot_state(struct Obj *obj)
{
    struct ActorPart *data;
    u32 *slotValue;
    u8 *list;
    u8 *entry;
    s32 index;

    ((struct ObjFlagBits *)&obj->flags)->switchB = 0;
    ((struct ObjFlagBits *)&obj->flags)->switchA = 0;
    data = obj->data;
    slotValue = &data->damageScale;
    list = gParty;
    index = ~data->slot;
    entry = list + index * 0x3C;
    *slotValue = *(u16 *)(entry + 0x2C);
    obj->state = charge_release_dispatch_slot_spawn;
    obj->callback = (u32)end_action;
    return 1;
}

/* Charge release: sets slot 0x2B to -1, launches the object upward at speed -0x48, plays action 5 and
 * moves it into charge_release_arc_rise_a. */
void charge_release_start_jump_arc_a(struct Obj *obj)
{
    struct Sprite *pose;

    set_slot_value(0x2B, -1);
    obj->speed = -0x48;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    pose = obj->pose;
    ((struct PoseBits *)&pose->flags.byte)->mode = 1;
    obj->state = charge_release_arc_rise_a;
}

/* Counts the timer down one frame. When it runs out, sets the pose result to 0x10 and starts the charged jump off the ground. */
void timer_start_jump_a(struct Obj *obj)
{
    s32 timer;

    timer = obj->timer - 1;
    obj->timer = timer;
    if (timer <= 0)
    {
        obj->pose->animSpeed = 0x10;
        charge_release_start_jump_arc_a(obj);
    }
}

/* Starts the jump after a charge release: plays sound 0x2B, launches the object
   upward at speed -0x58, switches it to action 5, sets its pose mode, and moves
   it on to the rise phase of the arc. */
void charge_release_start_jump_arc_b(struct Obj *obj)
{
    struct Sprite *pose;

    set_slot_value(0x2B, -1);
    obj->speed = -0x58;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    pose = obj->pose;
    ((struct PoseBits *)&pose->flags.byte)->mode = 1;
    obj->state = charge_release_arc_rise_b;
}

/* Counts obj->timer down one frame at a time. When it runs out, sets the pose result to 0x10 and starts the charge-release jump arc. */
void timer_start_jump_b(struct Obj *obj)
{
    s32 remaining;

    remaining = obj->timer - 1;
    obj->timer = remaining;
    if (remaining <= 0)
    {
        obj->pose->animSpeed = 0x10;
        charge_release_start_jump_arc_b(obj);
    }
}

/* Starts a random jump for an object by its slot: slot -1 and -2 each pick their own random pause-jump
   helper, other slots do nothing. The object's callback is set to on_arrive, and it returns 1. */
s32 charge_release_dispatch_slot_random_jump(struct Obj *obj)
{
    s32 slot;

    slot = obj->data->slot;
    if (slot == -1)
    {
        hold_orbit_random_pause_jump_a(obj);
    }
    else if (slot == -2)
    {
        hold_orbit_random_pause_jump_b(obj);
    }
    obj->callback = (u32)on_arrive;
    return 1;
}

/* Picks the spawn step by the party slot: slot -1 (the first hero) spawns its orbit child via hold_orbit_spawn_orbit_child_b, any other slot via charge_release_spawn_orbit_child_a. */
void charge_release_dispatch_slot_spawn(struct Obj *obj)
{
    if (obj->data->slot == -1)
    {
        hold_orbit_spawn_orbit_child_b(obj);
    }
    else
    {
        charge_release_spawn_orbit_child_a(obj);
    }
}

/*
 * Rising half of a charge-release jump arc: adds the speed to the vertical offset dh and sets the
 * height above the base. Once the arc peaks (dh <= 0) it switches to landing, and unless the object
 * parks in a slot it plays action 6 (sprite 0x204D), sets the pose mode to 1 and the phase to 1.
 */
void charge_release_arc_rise_a(struct Obj *obj)
{
    struct Sprite *pose;

    obj->dh += obj->speed;
    obj->h = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = charge_release_arc_land_a;
        if (!try_park_in_slot((struct Actor *)obj))
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
            pose = obj->pose;
            ((struct PoseBits *)&pose->flags.byte)->mode = 1;
            ((struct ObjFlagBits *)&obj->flags)->phase = 1;
        }
    }
}

/* Rising part of a charge release jump: the vertical speed (dh) grows by speed each frame and
 * the height follows it. When dh is no longer positive the apex is past: the arc switches to
 * charge_release_arc_land_b, unless try_park_in_slot takes the actor. Otherwise it plays
 * action 6 and sets the pose and phase flags. */
void charge_release_arc_rise_b(struct Obj *obj)
{
    struct Sprite *pose;

    obj->dh += obj->speed;
    obj->h = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = charge_release_arc_land_b;
        if (!try_park_in_slot((struct Actor *)obj))
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
            pose = obj->pose;
            ((struct PoseBits *)&pose->flags.byte)->mode = 1;
            ((struct ObjFlagBits *)&obj->flags)->phase = 1;
        }
    }
}

/* One frame of the arc's fall: dh gains speed and the height follows baseH + dh. Once the height
   reaches data->ground, the object lands: phase 0, height snapped to the ground, sprite action 8
   (part 0x204D), pose mode 1, and the state waits for the pose to show
   (charge_release_finish_if_pose_visible_a). */
void charge_release_arc_land_a(struct Obj *obj)
{
    s32 height;

    obj->dh += obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->h = height;
    if (height <= obj->data->targetH)
    {
        ((struct ObjFlagBits *)&obj->flags)->phase = 0;
        obj->h = obj->data->targetH;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
        ((struct PoseBits *)&obj->pose->flags.byte)->mode = 1;
        obj->state = charge_release_finish_if_pose_visible_a;
    }
}

/* Falls along the arc each frame (dh gains speed). When the height reaches the ground, it snaps
   to the ground, clears the phase, plays the landing action 8 and waits for the pose to show it. */
void charge_release_arc_land_b(struct Obj *obj)
{
    s32 height;

    obj->dh += obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->h = height;
    if (height <= obj->data->targetH)
    {
        ((struct ObjFlagBits *)&obj->flags)->phase = 0;
        obj->h = obj->data->targetH;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        ((struct PoseBits *)&obj->pose->flags.byte)->mode = 1;
        obj->state = charge_release_finish_if_pose_visible_b;
    }
}

/* Waits for the landing pose's animation to finish (POSE_FLAG_ANIM_DONE), then sets the object back
 * to its standing image 0x204D (action 0) and clears its state so it stops waiting. */
void charge_release_finish_if_pose_visible_a(struct Obj *obj)
{
    if (obj->pose->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Waits for the landing pose's animation to finish (POSE_FLAG_ANIM_DONE), then plays action 0
 * with 0x2000 and clears the state so it stops waiting. */
void charge_release_finish_if_pose_visible_b(struct Obj *obj)
{
    if (obj->pose->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Start of charge-release orbit c: spawns the child the actor holds at its base position in pixels
 * (action mode 3, hit box x -10/8, y -10/10, h -12/4, animation gAnim284, on_arrive when it lands),
 * clears slot value 0x7C and runs the charge wind-up, hold_charge_b, from step 0. */
void charge_release_spawn_orbit_child_c(struct Obj *obj)
{
    struct Obj *child;
    struct ActorPart *data;
    s32 x;
    s32 y;
    s32 h;
    u8 *flags;

    data = obj->data;
    x = obj->baseX / 256;
    y = obj->baseY / 256;
    h = obj->baseH / 256;
    child = (struct Obj *)obj_spawn((struct PoolObj *)data, 0, x, y, h, 0, 1);
    obj->child = child;
    flags = &child->action;
    *flags = *flags | 6; /* action mode 3 */
    child->shape[0] = -10;
    child->shape[1] = 8;
    child->shape[2] = -10;
    child->shape[3] = 10;
    child->shape[4] = -12;
    child->shape[5] = 4;
    ((struct ObjFlagBits *)&child->flags)->phase = 2;
    child->target = obj->baseX;
    child->target2 = child->baseH;
    child->anim = (u32)gAnim284;
    *flags = *flags | 0x40;
    child->callback = (u32)on_arrive;
    flags = &child->flags79;
    *flags = *flags | 1;
    obj->step = 0;
    set_slot_value(0x7C, -1);
    hold_charge_b(obj);
}

/*
 * Charge b, winding up (same as hold_charge_a): while the attack's buttons stay held, shows frames
 * 0-3 of the wind-up animation, one every 2 frames, the pose frozen on it. At step 8 it is fully
 * charged: action 1 loops and hold_decay_hold_idle_a takes over. Let go earlier: step is doubled
 * and hold_release_c rewinds the charge. Interrupt bits end the action.
 */
void hold_charge_b(struct Obj *obj)
{
    u32 interrupt;

    obj->state = hold_charge_b;
    interrupt = obj->action & OBJ_ACTION_INTERRUPT;
    if (interrupt != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    if (obj->step == 0)
        sprite_set_action((struct SpriteObj *)obj, 0, ANIM_CHARGE_WINDUP, 0);
    if (obj->step == 2)
        sprite_set_action((struct SpriteObj *)obj, 0, ANIM_CHARGE_WINDUP, 1);
    if (obj->step == 4)
        sprite_set_action((struct SpriteObj *)obj, 0, ANIM_CHARGE_WINDUP, 2);
    if (obj->step == 6)
        sprite_set_action((struct SpriteObj *)obj, 0, ANIM_CHARGE_WINDUP, 3);
    if (obj->step != 8)
    {
        if ((gSys.keys[1].held & obj->buttons) == 0)
        {
            obj->step *= 2;
            obj->state = hold_release_c;
            return;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 0; /* loop */
        obj->step = interrupt; /* 0: counts the frames held from now on */
        obj->state = hold_decay_hold_idle_a;
    }
    ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 1;
    obj->step++;
}

/* Button let go during hold_charge_b's wind-up (which doubled step): plays the wind-up frames of
 * animation 0x2025 back to frame 0, two steps a frame, then cancels with action 4 (speed 0xC0 / 8)
 * and ends the action once that pose is done (hold_decay_end_action_if_busy). */
void hold_release_c(struct Obj *obj)
{
    u32 cancelBits;

    obj->state = hold_release_c;
    cancelBits = obj->action & 0x38;
    if (cancelBits != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    if (obj->step < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 1;
        obj->pose->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 8);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        obj->state = (void (*)(struct Obj *))hold_decay_end_action_if_busy;
        return;
    }
    if (obj->step <= 3)
    {
        if (obj->pose->frame != 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
    }
    else if (obj->step <= 7)
    {
        if (obj->pose->frame > 1)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
    }
    else if (obj->step <= 11)
    {
        if (obj->pose->frame > 2)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
    }
    ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 1;
    obj->step -= 2;
}

// Charge state after hold_charge_b: while the attack's button stays held, step counts up and the pose's
// busy flag goes off after 24 frames. Letting go waits a random 10..14 frames
// (hold_decay_timer_start_orbit_a) before the orbit starts. Held past 49 frames the charge fails
// (action 5); data kind 0x1E instead waits there until gWorld[9]'s high nibble is 1, then cancels with
// action 4.
void hold_decay_hold_idle_a(struct Obj *obj)
{
    u32 action;
    u32 held;

    action = obj->action & 0x38;
    if (action != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    held = gSys.keys[1].held & obj->buttons;
    if (held == 0)
    {
        obj->timer = rand_below(5, mt19937_next()) + 10;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 0;
        obj->state = (void (*)(struct Obj *))hold_decay_timer_start_orbit_a;
        obj->step = held;
        return;
    }
    if (obj->step > 49)
    {
        if (obj->data->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 1;
                obj->pose->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 8);
            }
            else
            {
                obj->step = 50;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 1;
        }
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        obj->state = (void (*)(struct Obj *))hold_decay_end_action_if_busy;
    }
    else
    {
        if (obj->step > 24)
            ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        obj->step++;
    }
}

/* One frame of the hold-decay orbit: swings the child around a circle of radius 22 above obj's base
 * point (angle += velocity, velocity bent towards obj's facing), steps obj's animation 0x2025 through
 * frames 1-5, and at step 7 releases the child and goes on to step_end_action_19. Same as
 * charge_release_orbit_circle_a apart from the next state. */
void hold_decay_orbit_step_a(struct Obj *obj)
{
    struct Obj *child;
    const s16 *cosTable;
    u32 tableIdx;
    s32 centerH;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    child = obj->child;
    ((struct PoseBits *)&child->action)->mode = 1;
    child->angle += child->velocity;
    tableIdx = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(child->angle, 360);
    cosTable = gCosineTable;
    child->x = obj->baseX + (cosTable[tableIdx & 0xFF] / 64) * 22;
    centerH = obj->baseH + 0x1600;
    child->h = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 22;
    if ((obj->pose->mirror & 0x40) != 0)
        child->velocity += 0xC00;
    else
        child->velocity -= 0xC00;
    if (obj->step == 2)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 1);
    if (obj->step == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 2);
    if (obj->step == 4)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 3);
    if (obj->step == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 4);
    if (obj->step == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 5);
    if (obj->step == 7)
    {
        ((struct PoseBits *)&child->action)->mode = 3;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 0;
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->mode = 0;
        obj->step = 0;
        obj->state = (void (*)(struct Obj *))step_end_action_19;
        if (obj->data != 0)
            ((struct DataLockBits *)&obj->data->unk111)->locked = 1;
    }
    else
    {
        ((struct PoseFlagBits *)&obj->pose->flags.byte)->hold = 1;
        obj->step++;
    }
}

// Starts the hold-decay move: spawns the orbiting child at obj's base point (in whole pixels),
// in action mode 3 with its box bytes (shape: -10, 8, -10, 10, -12, 4), phase 2, aiming
// (target, target2) at obj's base X and its own base height, with animation gAnim284 and
// on_arrive as its callback. Then resets the step, clears slot value 0x7C and runs the first
// wind-up frame (hold_decay_hold_step_a).
void hold_decay_spawn_orbit_child(struct Obj *obj)
{
    struct Obj *child;
    u8 *act;

    child = (struct Obj *)obj_spawn((struct PoolObj *)obj->data, 0, obj->baseX / 256, obj->baseY / 256, obj->baseH / 256, 0, 1);
    obj->child = child;
    act = &child->action;
    *act = *act | 6; // action mode 3
    child->shape[0] = 0xF6;
    child->shape[1] = 8;
    child->shape[2] = 0xF6;
    child->shape[3] = 0xA;
    child->shape[4] = 0xF4;
    child->shape[5] = 4;
    ((struct ObjFlagBits *)&child->flags)->phase = 2;
    child->target = obj->baseX;
    child->target2 = child->baseH;
    child->anim = (u32)gAnim284;
    *act = *act | 0x40;
    child->callback = (u32)on_arrive;
    act = &child->flags79;
    *act = *act | 1;
    obj->step = 0;
    set_slot_value(0x7C, -1);
    hold_decay_hold_step_a((struct Actor *)obj);
}

struct PoseMode
{
    u8 filler0[0x12];
    u8 unk12_0 : 1;
    u8 mode : 2;        /* at the animation's end: 0 loop, 1 hold the last frame, 2 stop */
    u8 unk12_3 : 1;     /* set when the animation has reached its end */
    u8 hold : 1;        /* freezes the animation on its current frame */
    u8 unk12_5 : 3;
};

/*
 * Charge wind-up: while the actor's buttons stay held, step counts up and shows charge frames 0-3
 * of animation 0x2054 every 3 steps. At step 12 the charge is complete (action 1) and
 * hold_decay_hold_idle_b takes over; letting go earlier hands step * 3 to
 * hold_decay_hold_release_a, which rewinds the animation. Any action bits end the action.
 */
void hold_decay_hold_step_a(struct Actor *obj)
{
    u32 action;

    obj->state = hold_decay_hold_step_a;
    action = obj->mode & 0x38;
    if (action != 0)
    {
        end_action(obj);
        return;
    }
    if ((s16)obj->timer == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
    }
    if ((s16)obj->timer == 3)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
    }
    if ((s16)obj->timer == 6)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
    }
    if ((s16)obj->timer == 9)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 3);
    }
    if ((s16)obj->timer != 12)
    {
        if ((gSys.keys[1].held & obj->paramA8) == 0)
        {
            /* let go early: rewind the charge */
            obj->timer = (s16)obj->timer * 3;
            obj->state = hold_decay_hold_release_a;
            return;
        }
    }
    else
    {
        /* fully charged */
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        ((struct PoseMode *)obj->sprite)->mode = 0;
        obj->timer = action;
        obj->state = hold_decay_hold_idle_b;
    }
    ((struct PoseMode *)obj->sprite)->hold = 1;
    obj->timer++;
}

/*
 * The button was let go before the charge finished (hold_decay_hold_step_a tripled step): counts
 * step down by 3 a frame, rewinding the charge animation (0x2054) through frames 2, 1, 0. Once
 * step drops below 0, plays action 4 once (held on its last frame) and ends the action when it
 * is done (hold_decay_end_action_if_busy).
 */
void hold_decay_hold_release_a(struct Actor *obj)
{
    u32 action;

    obj->state = hold_decay_hold_release_a;
    action = obj->mode & 0x38;
    if (action != 0)
    {
        end_action(obj);
        return;
    }
    if ((s16)obj->timer < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        ((struct PoseMode *)obj->sprite)->mode = 1;
        obj->sprite->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 0xC);
        ((struct PoseMode *)obj->sprite)->hold = 0;
        obj->state = hold_decay_end_action_if_busy;
        return;
    }
    if ((s16)obj->timer <= 8)
    {
        if (obj->sprite->frame != 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
        }
    }
    else if ((s16)obj->timer <= 17)
    {
        if (obj->sprite->frame > 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
        }
    }
    else if ((s16)obj->timer <= 26)
    {
        if (obj->sprite->frame > 2)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
        }
    }
    ((struct PoseMode *)obj->sprite)->hold = 1;
    obj->timer -= 3;
}

/* Variant b, holding: while the actor's buttons stay held, counts obj->step up (the pose stops
 * holding after step 0x1D). Letting go waits 10-14 frames in hold_decay_timer_start_orbit_b.
 * Held past step 0x2C the move ends: data kind 0x1E waits until gWorld[9]'s high nibble is 1 and
 * then plays action 4 (result 0xC0 / 12), any other kind plays action 5. */
void hold_decay_hold_idle_b(struct Actor *obj)
{
    u32 held;
    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    held = gSys.keys[1].held & obj->paramA8;
    if (held == 0)
    {
        obj->param9C = rand_below(5, mt19937_next()) + 10;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        ((struct PoseMode *)obj->sprite)->mode = 0;
        obj->state = hold_decay_timer_start_orbit_b;
        obj->timer = held;
        return;
    }
    if ((s16)obj->timer > 0x2C)
    {
        if (obj->part->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseMode *)obj->sprite)->mode = 1;
                obj->sprite->animSpeed = MATH_ROUTINE(u8 (*)(u32, u32), iwram_div)(0xC0, 0xC);
            }
            else
            {
                obj->timer = 0x2D;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            ((struct PoseMode *)obj->sprite)->mode = 1;
        }
        ((struct PoseMode *)obj->sprite)->hold = 0;
        obj->state = hold_decay_end_action_if_busy;
    }
    else
    {
        if ((s16)obj->timer > 0x1D)
        {
            ((struct PoseMode *)obj->sprite)->hold = 0;
        }
        obj->timer++;
    }
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (angle += angleSpeed, speed bent towards obj's facing), steps obj's animation 0x2054 through
 * frames 1-5, and at step 9 releases the child and goes on to step_end_action_23. */
void hold_decay_orbit_step_b(struct Actor *obj)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;
    const s16 *cosTable;

    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    child = obj->child;
    ((struct ActionBits *)child)->unk76 = 1;
    child->paramA0 += child->paramA4;
    tableIdx = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(child->paramA0, 360);
    cosTable = gCosineTable;
    child->posX = obj->baseX + (cosTable[tableIdx & 0xFF] / 64) * 24;
    centerH = obj->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if (obj->sprite->mirror & 0x40)
        child->paramA4 += 0x998;
    else
        child->paramA4 -= 0x998;
    if ((s16)obj->timer == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 1);
    if ((s16)obj->timer == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 2);
    if ((s16)obj->timer == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 3);
    if ((s16)obj->timer == 7)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 4);
    if ((s16)obj->timer == 8)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 5);
    if ((s16)obj->timer == 9)
    {
        ((struct ActionBits *)child)->unk76 = 3;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseMode *)obj->sprite)->mode = 0;
        ((struct PoseMode *)obj->sprite)->hold = 0;
        obj->timer = 0;
        obj->state = step_end_action_23;
        if (obj->part != NULL)
            ((struct DataLockBits *)&obj->part->unk111)->locked = 1;
    }
    else
    {
        ((struct PoseMode *)obj->sprite)->hold = 1;
        obj->timer++;
    }
}

/* Waiting state after the orbit's release: unlocks the actor's data, then counts obj->step up.
 * Any action bits end the action at once; otherwise it ends once step passes 0x17 (24 steps). */
void step_end_action_23(struct Actor *obj)
{
    struct ActorPart *data;
    u16 step;

    data = obj->part;
    if (data != 0)
    {
        ((struct DataLockBits *)&data->unk111)->locked = 0;
    }
    if (obj->mode & 0x38)
    {
        end_action(obj);
    }
    else
    {
        step = obj->timer;
        obj->timer = step + 1;
        if ((s16)step > 0x17)
        {
            end_action(obj);
        }
    }
}

/* After the release, counts down obj->timer (10-14 frames). Any action bits end the action. When the timer runs out,
   the child is set to orbit from 180 degrees at angle speed 0xA00, the pose is held, and the actor moves on to
   hold_decay_orbit_step_b. */
void hold_decay_timer_start_orbit_b(struct Actor *obj)
{
    struct Actor *child;

    if (obj->mode & 0x38)
    {
        end_action(obj);
    }
    else if (obj->param9C > 0)
    {
        obj->param9C--;
    }
    else
    {
        child = obj->child;
        child->paramA0 = 0xB400;
        child->paramA4 = 0xA00;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        ((struct PoseMode *)obj->sprite)->hold = 1;
        obj->state = hold_decay_orbit_step_b;
    }
}

/* Ending state of the step-based orbit (the 19-frame variant): unlocks the object's data, then ends the action at once
 * if an action kind was set (action bits 3-5, the action was interrupted), otherwise after 20 frames of step counting. */
void step_end_action_19(struct Actor *obj)
{
    struct ActorPart *data;
    u16 previousStep;

    data = obj->part;
    if (data != 0)
    {
        ((struct DataLockBits *)&data->unk111)->locked = 0;
    }
    if (obj->mode & 0x38)
    {
        end_action(obj);
    }
    else
    {
        previousStep = obj->timer;
        obj->timer = previousStep + 1;
        if ((s16)previousStep > 0x13)
        {
            end_action(obj);
        }
    }
}

/* Counts the timer down; an interrupt (action bits 0x38) ends the action. When it runs out, the
   orbiting child starts half a turn round (angle 0xB400) with a falling angle speed, the pose is
   held, and the actor goes to hold_decay_orbit_step_a. */
void hold_decay_timer_start_orbit_a(struct Actor *obj)
{
    struct Actor *child;

    if (obj->mode & 0x38)
    {
        end_action(obj);
    }
    else if (obj->param9C > 0)
    {
        obj->param9C--;
    }
    else
    {
        child = obj->child;
        child->paramA0 = 0xB400;
        child->paramA4 = -0x1CC;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        ((struct PoseMode *)obj->sprite)->hold = 1;
        obj->state = (void (*)(struct Actor *))hold_decay_orbit_step_a;
    }
}

/* Ends the hold-decay action when it has been interrupted (action bits 3-5 set) or when the pose's animation has reached its end (visible). */
void hold_decay_end_action_if_busy(struct Actor *obj)
{
    if (obj->mode & 0x38)
    {
        end_action(obj);
    }
    else if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        end_action(obj);
    }
}

/* Parks the actor in its party slot: clears its flag bits, copies the party member's value at +0x2C
   (the member is gParty entry ~slot, 0x3C bytes each) into data->slotValue, and sets the
   spawn-and-decay state. Always returns 1. */
u32 hold_decay_setup_slot_state(struct Actor *obj)
{
    struct ActorPart *data;
    u32 *slotValue;
    u8 *member;

    obj->flags77.bits.unk77_6 = 0;
    obj->flags77.bits.unk77_5 = 0;
    data = obj->part;
    slotValue = &data->damageScale;
    member = gParty;
    member += (~data->slot) * 0x3C;
    *slotValue = *(u16 *)(member + 0x2C);
    obj->state = hold_decay_dispatch_slot_spawn;
    obj->handler68 = end_action;
    return 1;
}

/* Starts the random pause-jump for the slot in obj->data: slot -1 uses hold_decay_random_pause_jump_b,
   slot -2 uses hold_decay_random_pause_jump_a. Either way the object's callback becomes on_arrive. */
u32 hold_decay_dispatch_slot_pause_jump(struct Actor *obj)
{
    s16 slot = obj->part->slot;

    if (slot == -1)
    {
        hold_decay_random_pause_jump_b(obj);
    }
    else if (slot == -2)
    {
        hold_decay_random_pause_jump_a(obj);
    }
    obj->handler68 = on_arrive;
    return 1;
}

/* Spawns the orbit child for the actor's slot: slot -1 is the lead member (charge_release_spawn_orbit_child_c), any other slot the second one (hold_decay_spawn_orbit_child). */
void hold_decay_dispatch_slot_spawn(struct Actor *obj)
{
    if (obj->part->slot == -1)
    {
        charge_release_spawn_orbit_child_c((struct Obj *)obj);
    }
    else
    {
        hold_decay_spawn_orbit_child((struct Obj *)obj);
    }
}

u32 hold_decay_random_pause_jump_a(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct ActorPart *data;

    obj->anim = gAnim374;
    member = gParty;
    member += 0x3C; /* entry 1 */
    obj->flags77.bits.unk77_6 = 0;
    obj->flags77.bits.unk77_5 = 0;
    data = obj->part;
    data->damageScale = *(u16 *)(member + 0x2A);
    delay = rand_below(5, mt19937_next()) + 10;
    if (delay != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
        ((struct PoseMode *)obj->sprite)->mode = 0; /* loop the wait animation */
        obj->param9C = delay;
        obj->state = hold_decay_jump_timer_arc_a;
    }
    else
    {
        obj->state = hold_decay_start_jump_arc_a;
    }
    return 1;
}

/* Starts a hold-decay jump for the second party slot (member 0, Mario's entry in gParty): copies its
   value into the data, then pauses for a random 2-7 frames (hold_decay_jump_timer_arc_b) before the
   jump arc. With a zero pause it goes straight to hold_decay_start_jump_arc_b. */
u32 hold_decay_random_pause_jump_b(struct Actor *obj)
{
    s32 delay;
    u8 *member;
    struct ActorPart *data;

    obj->anim = gAnim278;
    member = gParty;
    obj->flags77.bits.unk77_6 = 0;
    obj->flags77.bits.unk77_5 = 0;
    data = obj->part;
    data->damageScale = *(u16 *)(member + 0x2A);
    delay = rand_below(6, mt19937_next()) + 2;
    if (delay != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
        ((struct PoseMode *)obj->sprite)->mode = 0; /* loop the wait animation */
        obj->param9C = delay;
        obj->state = hold_decay_jump_timer_arc_b;
    }
    else
    {
        obj->state = hold_decay_start_jump_arc_b;
    }
    return 1;
}

/* Starts the arc-a jump after a hold decays: clears switch 0x2B, sets the vertical speed to -0x48
   and the height to (sqrt(0x5A1440) - 0x48) / 2, sets the pose to action 5 at 0x204D with mode 1,
   and moves on to hold_decay_arc_rise_a. */
void hold_decay_start_jump_arc_a(struct Actor *obj)
{
    s32 len;
    s32 (*isqrt)(u32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(u32))gMathRoutines;
    len = isqrt(0x005A1440);
    obj->dh = (len - 0x48) / 2;
    obj->dhStep = -0x48;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseMode *)obj->sprite)->mode = 1;
    obj->state = hold_decay_arc_rise_a;
}

/* Counts the timer down one frame. When it runs out, sets the pose result to 0x10 and starts the arc-a jump
   after the hold decays. */
void hold_decay_jump_timer_arc_a(struct Actor *obj)
{
    obj->param9C--;
    if (obj->param9C <= 0)
    {
        obj->sprite->animSpeed = 0x10;
        hold_decay_start_jump_arc_a(obj);
    }
}

/* Starts the arc-b jump after a hold decays: clears switch 0x2B, sets the vertical speed to -0x58
   and the height to (sqrt(0x6E1E40) - 0x58) / 2, sets the pose to action 5 at 0x2000 with mode 1,
   and moves on to hold_decay_arc_rise_b. */
void hold_decay_start_jump_arc_b(struct Actor *obj)
{
    s32 len;
    s32 (*isqrt)(u32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(u32))gMathRoutines;
    len = isqrt(0x006E1E40);
    obj->dh = (len - 0x58) / 2;
    obj->dhStep = -0x58;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseMode *)obj->sprite)->mode = 1;
    obj->state = hold_decay_arc_rise_b;
}

void hold_decay_jump_timer_arc_b(struct Actor *obj)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    obj->param9C--;
    if (obj->param9C <= 0)
    {
        obj->sprite->animSpeed = 0x10;
        hold_decay_start_jump_arc_b(obj);
    }
}

/* One frame of the rising hold-decay jump arc (variant a, lands with sprite image 0x204D): adds the
   speed to dh and moves the height to match. Once dh reaches zero the object switches to
   hold_decay_arc_land_a, parks in a free slot if it can, otherwise it plays sprite action 6 and is
   marked in phase 1. */
void hold_decay_arc_rise_a(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posZ = obj->baseZ + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_decay_arc_land_a;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
            ((struct PoseMode *)obj->sprite)->mode = 1;
            obj->flags77.bits.phase = 1;
        }
    }
}

/* Rises along the decay arc: adds the speed to the vertical offset dh and sets the height from it.
   When dh reaches zero, switches to hold_decay_arc_land_b, unless try_park_in_slot parks the actor;
   otherwise starts action 6 with the 0x2000 argument, sets the pose mode to 1 and the phase to 1. */
void hold_decay_arc_rise_b(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posZ = obj->baseZ + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_decay_arc_land_b;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
            ((struct PoseMode *)obj->sprite)->mode = 1;
            obj->flags77.bits.phase = 1;
        }
    }
}

/* Landing step of a hold-decay jump: the fall speed is added to the height offset dh. When the actor
 * reaches the ground it snaps onto it, plays the landing action (0x204D) and waits for the pose to be visible. */
void hold_decay_arc_land_a(struct Actor *obj)
{
    s32 height;

    obj->dh += obj->dhStep;
    height = obj->baseZ + (s16)obj->dh;
    obj->posZ = height;
    if (height <= obj->part->targetH)
    {
        obj->flags77.bits.phase = 0;
        obj->posZ = obj->part->targetH;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
        ((struct PoseMode *)obj->sprite)->mode = 1;
        obj->state = hold_decay_finish_if_pose_visible_a;
    }
}

/* Landing part of the decay arc: each frame adds speed to dh and sets h = baseH + dh, until h reaches
   the ground. Then it plays landing action 8 with pose mode 1 and waits for the pose to show the
   landing (hold_decay_finish_if_pose_visible_b). */
void hold_decay_arc_land_b(struct Actor *obj)
{
    s32 newH;

    obj->dh += obj->dhStep;
    newH = obj->baseZ + (s16)obj->dh;
    obj->posZ = newH;
    if (newH <= obj->part->targetH)
    {
        obj->flags77.bits.phase = 0;
        obj->posZ = obj->part->targetH;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        ((struct PoseMode *)obj->sprite)->mode = 1;
        obj->state = hold_decay_finish_if_pose_visible_b;
    }
}

/* Once the pose's animation is done (POSE_ANIM_DONE), plays sprite action 0 with image 0x204D and
 * clears the state so the actor stops here. */
void hold_decay_finish_if_pose_visible_a(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Once the pose shows the landing (POSE_ANIM_DONE), plays sprite action 0 with image 0x2000 and
   clears the state so the actor stops here. Second half of hold_decay_arc_land_b. */
void hold_decay_finish_if_pose_visible_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}
