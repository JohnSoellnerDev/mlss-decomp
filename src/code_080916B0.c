#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/flags79_bits.h"
#include "ram_routines.h"
#include "struct/actor_data.h"
#include "struct/action_bits.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_charge.h"
#include "hero/bros_jump_arc.h"
#include "hero/bros_orbit.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/sprite.h"

extern struct World *gWorld;

extern struct Sys gSys;

extern const u8 gAnim278[];
extern const u8 gAnim284[];
extern const u8 gAnim374[];
extern u8 *gParty;

#define SYS_HELD_KEYS 0x3C      /* gSys: u16, the keys held this frame */
#define ACTOR_ACTION_MASK 0x38  /* Actor.flags76 bits 3-5: set when the action must end */
#define ANIM_ORBIT_CHARGE 0x2025 /* sprite_set_action arg: the orbit's charge animation (frames 0-3) */
#define ANIM_ORBIT_WINDUP 0x2054 /* sprite_set_action arg: the second orbit's wind-up animation (frames 0-3) */
#define MARIO_ANIM_BASE 0x2000   /* sprite_set_action arg: Mario's battle animation set */
#define LUIGI_ANIM_BASE 0x204D   /* sprite_set_action arg: Luigi's battle animation set */
#define PARTY_HERO_SIZE 0x3C     /* one hero's record in gParty: Mario's at 0, Luigi's at 0x3C */
#define HERO_SLOT_MARIO -1       /* ActorData + 0xEC: which hero the actor is */
#define HERO_SLOT_LUIGI -2

/* sprite_set_action actions of a hero's jump */
#define HERO_ACTION_STAND 0
#define HERO_ACTION_WIND_UP 4    /* crouch before the jump */
#define HERO_ACTION_JUMP 5
#define HERO_ACTION_FALL 6
#define HERO_ACTION_LAND 8

/* Pose.mode */
#define POSE_MODE_LOOP 0
#define POSE_MODE_HOLD_LAST 1

u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);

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
