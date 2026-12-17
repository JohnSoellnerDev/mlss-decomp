/* Hero jump arcs for the held-object fall, hold jumps and random jumps: rise, landing and finish
 * checks. */

#include "global.h"
#include "struct/key_state.h"
#include "struct/hold_actor.h"
#include "struct/pose_flag_bits.h"
#include "struct/actor_data.h"
#include "structs.h"
#include "ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_jump_arc.h"
#include "system/agb_main.h"
#include "hero/bros_orbit.h"
#include "struct/sys.h"

extern struct Sys gSys;

#define POSE_ANIM_DONE 0x08 // HoldPose.flags: the current animation has finished

extern u8 *gParty;
extern const u8 gAnim278[];
extern const u8 gAnim374[];

// Rising half of hero A's jump while holding something (images 0x2000, button A): the rise above
// baseH (dh) moves by the vertical speed each frame, and holding A eases the speed toward the fall
// speed -0x7A by 10/256 of the gap per frame instead of setting it at once. Once the rise is back at
// or below 0 it shows the falling action 6 in play mode 1 and goes on in fall_a.
void enter_fall_a(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if (gSys.keys[1].held & A_BUTTON)
    {
        obj->speed = obj->speed + ((-0x7A - obj->speed) * 10) / 256;
    }
    else
    {
        obj->speed = -0x7A;
    }
    if ((s16)obj->dh <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
        ((struct FlagsPhase *)&obj->flags)->phase = 1;
        obj->state = fall_a;
    }
}

/* Falling with the fall offset (dh) and speed of a held actor. While button A (keys bit 0) is
   held the speed eases toward -0x7A; released, it is -0x7A at once. On reaching the ground height
   it lands: phase 0, the landing sprite action, and the next state. */
void fall_a(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if (gSys.keys[1].held & A_BUTTON)
    {
        obj->speed = obj->speed + ((-0x7A - obj->speed) * 10) / 256;
    }
    else
    {
        obj->speed = -0x7A;
    }
    if (obj->height <= obj->data->ground)
    {
        ((struct FlagsPhase *)&obj->flags)->phase = 0;
        obj->height = obj->data->ground;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        obj->state = hold_orbit_finish_if_pose_visible_d;
    }
}

// Rising half of hero B's jump while holding something (images 0x204D, button B): the rise above
// baseH (dh) moves by the vertical speed each frame, and holding B eases the speed toward the fall
// speed -0x7A by 10/256 of the gap per frame instead of setting it at once. Once the rise is back at
// or below 0 it shows the falling action 6 in play mode 1 and goes on in fall_b.
void enter_fall_b(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if (gSys.keys[1].held & B_BUTTON)
    {
        obj->speed = obj->speed + ((-0x7A - obj->speed) * 10) / 256;
    }
    else
    {
        obj->speed = -0x7A;
    }
    if ((s16)obj->dh <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
        ((struct FlagsPhase *)&obj->flags)->phase = 1;
        obj->state = fall_b;
    }
}

/* One frame of a held object's fall under button B: it moves by its speed, and the speed
 * eases toward the terminal fall speed -0x7A while B is held (it snaps there when released).
 * On reaching the ground it plays the landing pose (0x204D) and switches to the
 * hold_orbit_finish_if_pose_visible_c state. */
void fall_b(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if (gSys.keys[1].held & B_BUTTON)
    {
        obj->speed = obj->speed + ((-0x7A - obj->speed) * 10) / 256;
    }
    else
    {
        obj->speed = -0x7A;
    }
    if (obj->height <= obj->data->ground)
    {
        ((struct FlagsPhase *)&obj->flags)->phase = 0;
        obj->height = obj->data->ground;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
        obj->state = hold_orbit_finish_if_pose_visible_c;
    }
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the actor stops here. */
void hold_orbit_finish_if_pose_visible_c(struct HoldActor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Once the object's pose is visible (pose flag 8), sets sprite action 0 with image 0x2000
   and clears the state, which ends the orbit step. */
void hold_orbit_finish_if_pose_visible_d(struct HoldActor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Starts the jump state that matches the actor's slot: slot -1 begins jump "d", slot -2
   begins jump "c" (other slots start nothing). Then the actor's callback becomes on_arrive. Returns 1. */
s32 dispatch_slot_jump(struct HoldActor *obj)
{
    if (obj->data->slot == -1)
    {
        slot_begin_d(obj);
    }
    else if (obj->data->slot == -2)
    {
        slot_begin_c(obj);
    }
    obj->callback = (void (*)(struct HoldActor *))on_arrive;
    return 1;
}

/* Starts the jump-arc state for a hold actor: its animation is gAnim374, the two flag bits 5-6 are
 * cleared, and its data's slotValue is the stat at +0x2A of the second bro's gParty record (0x3C in). */
s32 slot_begin_c(struct HoldActor *obj)
{
    u8 *bro;

    obj->anim = gAnim374;
    bro = gParty + 0x3C;
    ((struct FlagsSwitch *)&obj->flags)->bit6 = 0;
    ((struct FlagsSwitch *)&obj->flags)->bit5 = 0;
    obj->data->slotValue = *(u16 *)(bro + 0x2A);
    obj->state = hold_orbit_start_jump_arc_c;
    return 1;
}

/* Starts the "d" jump-orbit: sets its animation to gAnim278, clears the object's two switch bits,
   copies the party's u16 at 0x2A into its data's slot value, and moves to hold_orbit_start_jump_arc_d. */
s32 slot_begin_d(struct HoldActor *obj)
{
    u8 *entry;

    obj->anim = gAnim278;
    entry = gParty;
    ((struct FlagsSwitch *)&obj->flags)->bit6 = 0;
    ((struct FlagsSwitch *)&obj->flags)->bit5 = 0;
    obj->data->slotValue = *(u16 *)(entry + 0x2A);
    obj->state = hold_orbit_start_jump_arc_d;
    return 1;
}

/* Starts the arc-c jump after a hold: clears switch 0x2B, sets the jump's vertical speed to
   -0x48 and its height to (sqrt(0x3F1440) - 0x48) / 2, sets the pose to action 5 at 0x204D with
   mode 1, and moves on to hold_orbit_arc_rise_c. */
void hold_orbit_start_jump_arc_c(struct HoldActor *obj)
{
    s32 len;
    s32 (*isqrt)(u32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(u32))gMathRoutines;
    len = isqrt(0x003F1440);
    obj->dh = (len - 0x48) / 2;
    obj->speed = -0x48;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = hold_orbit_arc_rise_c;
}

/* Starts the first hold-orbit jump (variant D): clears slot 0x2B, sets dh to half the distance between the
 * integer square root of 0x4D1E40 (gMathRoutines) and 0x58, sets the upward speed to -0x58, plays action 5
 * with sprite offset 0x2000, sets the pose mode to 1 and moves the state to hold_orbit_arc_rise_d. */
void hold_orbit_start_jump_arc_d(struct HoldActor *obj)
{
    s32 startHeight;
    s32 (*isqrt)(u32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(u32))gMathRoutines;
    startHeight = isqrt(0x004D1E40);
    obj->dh = (startHeight - 0x58) / 2;
    obj->speed = -0x58;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = hold_orbit_arc_rise_d;
}

/* Rises along the orbit arc: adds the speed to the vertical offset dh and sets the height from it.
   When dh reaches zero, switches to hold_orbit_arc_land_c, unless try_park_in_slot parks the actor;
   otherwise starts action 6, sets the pose mode to 1 and the phase to 1. */
void hold_orbit_arc_rise_c(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_orbit_arc_land_c;
        if (!try_park_in_slot((struct Actor *)obj))
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct FlagsPhase *)&obj->flags)->phase = 1;
        }
    }
}

/* One frame of the rising hold-orbit arc: adds the speed to dh and moves the height to match.
   Once dh reaches zero the object lands: it parks in a free slot if it can, otherwise it plays
   sprite action 6 in hold mode 1 and is marked in phase 1. */
void hold_orbit_arc_rise_d(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_orbit_arc_land_d;
        if (!try_park_in_slot((struct Actor *)obj))
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct FlagsPhase *)&obj->flags)->phase = 1;
        }
    }
}

/* One frame of the falling end of the hold-orbit arc: adds the speed to the vertical offset dh and
 * sets the height from it. When the height reaches the ground, the actor snaps onto it, leaves the
 * arc phase (phase 0), plays sprite action 8 and waits in hold_orbit_finish_if_pose_visible_e. */
void hold_orbit_arc_land_c(struct HoldActor *obj)
{
    s32 height;

    obj->dh = obj->dh + obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->height = height;
    if (height <= obj->data->ground)
    {
        ((struct FlagsPhase *)&obj->flags)->phase = 0;
        obj->height = obj->data->ground;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
        obj->state = hold_orbit_finish_if_pose_visible_e;
    }
}

/* One frame of the landing: the vertical speed is added to dh and the height follows it. When
   the height reaches the ground, the phase is cleared, the object snaps onto the ground,
   plays action 8 and waits in finish_if_pose_visible_f. */
void hold_orbit_arc_land_d(struct HoldActor *obj)
{
    s32 height;

    obj->dh = obj->dh + obj->speed;
    height = obj->baseH + (s16)obj->dh;
    obj->height = height;
    if (height <= obj->data->ground)
    {
        ((struct FlagsPhase *)&obj->flags)->phase = 0;
        obj->height = obj->data->ground;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        obj->state = finish_if_pose_visible_f;
    }
}

/* Once the pose's animation is done (POSE_ANIM_DONE), plays sprite action 0 with image 0x204D and
 * clears the state so the actor stops here. */
void hold_orbit_finish_if_pose_visible_e(struct HoldActor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Waits for the pose's flag 8 (its animation has finished). Then plays action 0 with 0x2000 and
 * clears the state. */
void finish_if_pose_visible_f(struct HoldActor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Starts a random jump for the list slot the actor's data names: slot -1 uses
   random_jump_setup_list_slot_b, slot -2 uses random_jump_setup_list_slot_a. Any
   other slot does nothing here. Then the arrival callback is set to on_arrive. */
s32 dispatch_slot_list(struct HoldActor *obj)
{
    if (obj->data->slot == -1)
    {
        random_jump_setup_list_slot_b((struct Actor *)obj);
    }
    else if (obj->data->slot == -2)
    {
        random_jump_setup_list_slot_a((struct Actor *)obj);
    }
    obj->callback = (void (*)(struct HoldActor *))on_arrive;
    return 1;
}

/* The actor's animated sprite, stepped by sprite_step_e6a0. */
struct Pose
{
    u8 filler0[0x11];
    u8 turn;
    u8 unk12_0 : 1;
    u8 mode : 2;        /* at the animation's end: 0 loop, 1 hold the last frame, 2 stop */
    u8 visible : 1;     /* set when the animation has reached its end */
    u8 hold : 1;        /* freezes the animation on its current frame */
    u8 unk12_5 : 3;
    u8 filler13[0x20 - 0x13];
    u8 result;          /* animation speed per step */
    u8 filler21[0x23 - 0x21];
    u8 count;           /* current frame of the animation */
};

struct Actor
{
    u8 filler0[0x08];
    struct Pose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    u8 filler14[0x18 - 0x14];
    s32 h;
    u8 filler1C[0x28 - 0x1C];
    u8 *data;
    u8 filler2C[0x30 - 0x2C];
    struct Actor *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 unk44;
    u8 unk45;
    u8 unk46;
    u8 unk47;
    u8 unk48;
    u8 unk49;
    u8 filler4A[0x4C - 0x4A];
    void *state;
    u8 filler50[0x68 - 0x50];
    void *callback;
    const u8 *anim;
    u8 filler70[0x76 - 0x70];
    u8 flags76;
    u8 phase : 3;
    u8 unk77_3 : 2;
    u8 switch5 : 1;
    u8 switch6 : 1;
    u8 unk77_7 : 1;
    u8 filler78[0x79 - 0x78];
    u8 visible79 : 1;
    u8 unk79_1 : 7;
    u8 filler7A[0x84 - 0x7A];
    s32 targetX;
    u8 filler88[0x8C - 0x88];
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 speed;
    u8 filler98[0x9C - 0x98];
    s32 timer;
    s32 angle;
    s32 angleSpeed;
    u32 buttons;
    s16 step;
    u8 filler0AE[0xB2 - 0xAE];
    s16 dh;
};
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
#define POSE_MODE_HOLD_LAST 1


/* Starts the random jump for the list slot of Luigi (gParty's second hero record): uses the
 * animation gAnim374, copies his u16 at 0x2A into the actor's slotValue and sets the first jump state. */
u32 random_jump_setup_list_slot_a(struct Actor *obj)
{
    struct ActorData *data;
    u8 *luigi;

    obj->anim = gAnim374;
    luigi = gParty + PARTY_HERO_SIZE;
    obj->switch6 = 0;
    obj->switch5 = 0;
    data = (struct ActorData *)obj->data;
    data->slotValue = *(u16 *)(luigi + 0x2A);
    obj->state = random_jump_start_jump_arc_a;
    return 1;
}

/* Starts the random jump for the list slot of Mario (gParty's first hero record): uses the
 * animation gAnim278, copies his u16 at 0x2A into the actor's slotValue and sets the first jump state. */
u32 random_jump_setup_list_slot_b(struct Actor *obj)
{
    struct ActorData *data;
    u8 *mario;

    obj->anim = gAnim278;
    mario = gParty;
    obj->switch6 = 0;
    obj->switch5 = 0;
    data = (struct ActorData *)obj->data;
    data->slotValue = *(u16 *)(mario + 0x2A);
    obj->state = random_jump_start_jump_arc_b;
    return 1;
}

/* Starts the random jump's arc: silences slot 0x2B, computes the rise speed from the math routine's
   result, sets the sprite action and pose mode, and hands the object over to the rise state. */
void random_jump_start_jump_arc_a(struct Actor *obj)
{
    s32 riseTime;
    s32 (*mathFn)(u32);

    set_slot_value(0x2B, -1);
    mathFn = (s32 (*)(u32))gMathRoutines;
    riseTime = mathFn(0x0096F390);
    obj->dh = (riseTime - 0xAC) / 2;
          obj->speed = -0xAC;
      sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_JUMP, LUIGI_ANIM_BASE, 0);
      obj->pose->mode = POSE_MODE_HOLD_LAST;
      obj->state = random_jump_arc_rise_a;
}

/* Starts the rising half of the random jump (variant B): slot 0x2B is set to -1, the starting height
   is the integer square root of a fixed value (gMathRoutines), the object's dh is half the distance
   above that height, its speed is -0xBC, sprite action 5 starts, the pose is set to mode 1 and the
   state moves to random_jump_arc_rise_b. */
void random_jump_start_jump_arc_b(struct Actor *obj)
{
    s32 start;
    s32 (*fn)(u32);

    set_slot_value(0x2B, -1);
    fn = (s32 (*)(u32))gMathRoutines;
    start = fn(0x00A50A10);
    obj->dh = (start - 0xBC) / 2;
          obj->speed = -0xBC;
      sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_JUMP, MARIO_ANIM_BASE, 0);
      obj->pose->mode = POSE_MODE_HOLD_LAST;
      obj->state = random_jump_arc_rise_b;
}

/* Rising part of a random jump: the vertical speed (dh) grows by speed each frame and the height
 * follows it. When dh is no longer positive the apex is past: the arc switches to
 * random_jump_arc_land_a, unless try_park_in_slot takes the actor. Otherwise it plays action 6
 * and sets the pose and phase flags. */
void random_jump_arc_rise_a(struct Actor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->h = obj->baseH + obj->dh;
    if (obj->dh <= 0)
    {
        obj->state = random_jump_arc_land_a;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
            obj->pose->mode = 1;
            obj->phase = 1;
        }
    }
}

/* Rising part of a random jump: dh (height above baseH) changes by speed each frame. When it
 * reaches zero the actor switches to random_jump_arc_land_b, unless try_park_in_slot takes it.
 * Otherwise it plays the fall action and holds the pose's last frame. */
void random_jump_arc_rise_b(struct Actor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->h = obj->baseH + obj->dh;
    if (obj->dh <= 0)
    {
        obj->state = random_jump_arc_land_b;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_FALL, 0x2000, 0);
            obj->pose->mode = POSE_MODE_HOLD_LAST;
            obj->phase = 1;
        }
    }
}

/* One frame of the landing part of the random jump arc (the _a variant uses sprite image 0x204D):
   adds the speed to dh and moves the height to match. When the height reaches the ground it clears
   phase, snaps to the ground, plays sprite action 8 and waits for the pose to show its flag
   (random_jump_finish_if_pose_visible_a). */
void random_jump_arc_land_a(struct Actor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->h = obj->baseH + obj->dh;
    if (obj->h <= ((struct ActorData *)obj->data)->ground)
    {
        obj->phase = 0;
        obj->h = ((struct ActorData *)obj->data)->ground;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
        obj->state = random_jump_finish_if_pose_visible_a;
    }
}

/* One step of the falling part of a random jump: adds the speed to the fall offset dh and sets the
   height. At the ground it lands (phase 0), snaps to the floor and plays the landing action, then waits
   in random_jump_finish_if_pose_visible_b. */
void random_jump_arc_land_b(struct Actor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->h = obj->baseH + obj->dh;
    if (obj->h <= ((struct ActorData *)obj->data)->ground)
    {
        obj->phase = 0;
        obj->h = ((struct ActorData *)obj->data)->ground;
        sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_LAND, 0x2000, 0);
        obj->state = random_jump_finish_if_pose_visible_b;
    }
}

/* Landing wait of the _a jump: once the pose's animation has reached its end (visible), plays sprite action 0 with image 0x204D and drops the state. */
void random_jump_finish_if_pose_visible_a(struct Actor *obj)
{
    if (obj->pose->visible)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Once the pose's animation has ended (pose->visible), starts idle action 0 with sprite arg 0x2000
   and clears the state. */
void random_jump_finish_if_pose_visible_b(struct Actor *obj)
{
    if (obj->pose->visible)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Starts a hero actor's hold, chosen by which hero the actor is: Mario (HERO_SLOT_MARIO) uses
 * begin_hold_b, Luigi (HERO_SLOT_LUIGI) uses begin_hold_a. Then the actor's callback becomes on_arrive. */
u32 dispatch_slot_begin_hold(struct Actor *obj)
{
    s16 slot;

    slot = ((struct ActorData *)obj->data)->partner;
    if (slot == HERO_SLOT_MARIO)
    {
        begin_hold_b(obj);
    }
    else if (slot == HERO_SLOT_LUIGI)
    {
        begin_hold_a(obj);
    }
    obj->callback = on_arrive;
    return 1;
}

/* Starts the hold for a hero: takes the hero's party value into the actor's slot value, clears the two
   switches, plays the wind-up in Luigi's animation set and hands over to random_jump_timer_arc_c. */
u32 begin_hold_a(struct Actor *obj)
{
    u8 *entry;

    obj->anim = gAnim374;
    entry = gParty + PARTY_HERO_SIZE;
    obj->switch6 = 0;
    obj->switch5 = 0;
    ((struct ActorData *)obj->data)->slotValue = *(u16 *)(entry + 0x2A);
    sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_WIND_UP, LUIGI_ANIM_BASE, 0);
    obj->pose->result = 0x60;
    obj->timer = 1;
    obj->state = random_jump_timer_arc_c;
    return 1;
}

/* Starts the hold b step: sets the hold animation (gAnim278), clears the switches, copies the lead
 * party member's u16 at 0x2A into the actor's data at 0x114, plays action 4 at 0x2000, sets the pose
 * result to 0x60 and a one-frame timer, then moves on to random_jump_timer_arc_d. */
u32 begin_hold_b(struct Actor *obj)
{
    u8 *lead;

    obj->anim = gAnim278;
    lead = gParty;
    obj->switch6 = 0;
    obj->switch5 = 0;
    *(u32 *)(obj->data + 0x114) = *(u16 *)(lead + 0x2A);
    sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
    obj->pose->result = 0x60;
    obj->timer = 1;
    obj->state = random_jump_timer_arc_d;
    return 1;
}

/* Wind-up state: counts the actor's timer down one frame at a time. When it runs out, sets the pose
 * animation speed to 0x10 and starts the jump arc (random_jump_start_jump_arc_c). */
void random_jump_timer_arc_c(struct Actor *obj)
{
    obj->timer = obj->timer - 1;
    if (obj->timer <= 0)
    {
        obj->pose->result = 0x10;
        random_jump_start_jump_arc_c(obj);
    }
}

/* Counts the jump timer down one frame; when it runs out, sets the pose result to 0x10 and starts jump arc d. */
void random_jump_timer_arc_d(struct Actor *obj)
{
    obj->timer = obj->timer - 1;
    if (obj->timer <= 0)
    {
        obj->pose->result = 0x10;
        random_jump_start_jump_arc_d(obj);
    }
}

/* Starts the random jump's arc (variant c): silences slot 0x2B, computes the rise speed from the math
   routine's result, sets the sprite action and pose mode, and hands the object over to the rise state. */
void random_jump_start_jump_arc_c(struct Actor *obj)
{
    s32 riseTime;
    s32 (*mathFn)(u32);

    set_slot_value(0x2B, -1);
    mathFn = (s32 (*)(u32))gMathRoutines;
    riseTime = mathFn(0x0025A739);
    obj->dh = (riseTime - 0x2B) / 2;
    obj->speed = -0x2B;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    obj->pose->mode = 1;
    obj->state = random_jump_arc_rise_c;
}

/* Starts the rising half of the random jump (variant D): slot 0x2B is set to -1, the starting height
   is the integer square root of a fixed value (gMathRoutines), the object's dh is half the distance
   above that height, its speed is -0x2F, sprite action 5 starts, the pose is set to mode 1 and the
   state moves to random_jump_arc_rise_d. */
void random_jump_start_jump_arc_d(struct Actor *obj)
{
    s32 start;
    s32 (*fn)(u32);

    set_slot_value(0x2B, -1);
    fn = (s32 (*)(u32))gMathRoutines;
    start = fn(0x002928A1);
    obj->dh = (start - 0x2F) / 2;
    obj->speed = -0x2F;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    obj->pose->mode = 1;
    obj->state = random_jump_arc_rise_d;
}

/* One frame of the rising random-jump arc, the variant that lands with sprite image 0x204D (the _d
   variant uses 0x2000): adds the speed to dh and moves the height to match. Once dh reaches zero the
   object lands: it switches to random_jump_arc_land_c, parks in a free slot if it can, otherwise it
   plays sprite action 6 and is marked in phase 1. */
void random_jump_arc_rise_c(struct Actor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->h = obj->baseH + obj->dh;
    if (obj->dh <= 0)
    {
        obj->state = random_jump_arc_land_c;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
            obj->pose->mode = 1;
            obj->phase = 1;
        }
    }
}

/* One frame of the rising random-jump arc: adds the speed to dh and moves the height to match.
   Once dh reaches zero the object lands: it parks in a free slot if it can, otherwise it plays
   sprite action 6 and is marked in phase 1. */
void random_jump_arc_rise_d(struct Actor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->h = obj->baseH + obj->dh;
    if (obj->dh <= 0)
    {
        obj->state = random_jump_arc_land_d;
        if ((u8)try_park_in_slot(obj) == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
            obj->pose->mode = 1;
            obj->phase = 1;
        }
    }
}

/* One frame of a random jump's arc coming down: the vertical speed (dh) is added to the height above
 * the base. When the height reaches the floor stored at data+0xE0, the arc stops, the object plays
 * action 8 (with sound 0x204D) and moves on to random_jump_finish_if_pose_visible_c. */
void random_jump_arc_land_c(struct Actor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->h = obj->baseH + obj->dh;
    if (obj->h <= ((struct ActorData *)obj->data)->ground)
    {
        obj->phase = 0;
        obj->h = ((struct ActorData *)obj->data)->ground;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
        obj->state = random_jump_finish_if_pose_visible_c;
    }
}

/* Landing step of a random jump (variant d, Mario's animation base): adds speed to dh and moves the
 * height to match. Once the height reaches the floor (ActorData.ground) the actor lands: its phase is
 * cleared, it snaps to the floor, plays the landing action and hands over to
 * random_jump_finish_if_pose_visible_d. */
void random_jump_arc_land_d(struct Actor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->h = obj->baseH + obj->dh;
    if (obj->h <= ((struct ActorData *)obj->data)->ground)
    {
        obj->phase = 0;
        obj->h = ((struct ActorData *)obj->data)->ground;
        sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_LAND, MARIO_ANIM_BASE, 0);
        obj->state = random_jump_finish_if_pose_visible_d;
    }
}

/* Luigi's landing finish: once the landing animation's pose has ended, plays the stand action
 * (sprite_set_action action 0) on Luigi's animation set and returns the state to idle. */
void random_jump_finish_if_pose_visible_c(struct Actor *obj)
{
    if (obj->pose->visible)
    {
        sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_STAND, LUIGI_ANIM_BASE, 0);
        obj->state = 0;
    }
}

/* Mario's landing finish: once the landing animation's pose has ended, plays the stand action
 * (HERO_ACTION_STAND) on Mario's animation set and returns the state to idle. */
void random_jump_finish_if_pose_visible_d(struct Actor *obj)
{
    if (obj->pose->visible)
    {
        sprite_set_action((struct SpriteObj *)obj, HERO_ACTION_STAND, MARIO_ANIM_BASE, 0);
        obj->state = 0;
    }
}
