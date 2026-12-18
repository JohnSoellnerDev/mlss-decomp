/* Hero orbit moves: the child swung round the hero, the jump-orbit and hold-orbit states, with
 * their wind-up, release and landing. */

#include "global.h"
#include "struct/actor.h"
#include "struct/lo3_bits.h"
#include "struct/flags77_bits.h"
#include "struct/party_member.h"
#include "struct/pose_flag_bits.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "struct/actor_flags77_byte.h"
#include "struct/actor_part.h"
#include "struct/obj_flag_bits.h"
#include "struct/list_entry.h"
#include "struct/action_bits.h"
#include "struct/hold_actor.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_charge.h"
#include "hero/bros_jump_arc.h"
#include "hero/bros_orbit.h"
#include "hero/bros_random_pause.h"
#include "script/slot_values.h"
#include "system/agb_main.h"

extern struct World *gWorld;

extern struct Sys gSys;



typedef s32 (*MathFunc)(s32, s32);

extern const u8 gAnim284[];

struct WorldSlots
{
    u8 filler0[0x264];
    void (*savedState[2])(struct Actor *); /* each hero's state while it is parked (try_park_in_slot), by ~Data.slot */
};

/* Data.slot of the two heroes: the bitwise NOT of their gParty index */
#define HERO_INDEX_MARIO -1
extern u8 *gParty;



// Shared epilogue of an action: unlock the data slot, drop the child, reset the pose and
// return to action 0. Inlined into its callers (the argument order of the call differs from
// a plain call).
static inline void actor_end_action(struct Actor *obj)
{
    if (((struct ActBits *)&obj->mode)->mode == 1)
    {
        if (obj->part != NULL)
            ((struct DataLockBits *)&obj->part->unk111)->locked = 0;
        if (obj->child != NULL)
        {
            obj_release((struct PoolObj *)obj->child);
            obj->child = NULL;
        }
        ((struct PoseDirBits *)&obj->sprite->mirror)->turn = 0;
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->sprite->animSpeed = 0x10;
        sprite_set_action((struct SpriteObj *)obj, 0, -1, 0);
        obj->state = NULL;
    }
}

/*
 * Starts a hero's move with the handler for the battle's current mode and the hero's status:
 * gWorld flags0C bits 7 (0x80) and 4 (0x10) pick one of four handler sets, and within a set the
 * hero's status bits 0x400 / 0x800 (the two statuses that swap its sprite set) pick the variant.
 * The plain case sets up hero A's (slot -1) or hero B's (slot -2) move here and arrives through
 * on_arrive. Returns 1 (handled).
 */
s32 dispatch_slot_by_flags(struct Actor *hero)
{
    if ((gWorld->flagsC.byte & 0x80) != 0)
    {
        if ((gWorld->flagsC.byte & 0x10) != 0)
        {
            if ((hero->part->unk11E & 0x400) != 0)
                return dispatch_slot_random_jump_b(hero);
            if ((hero->part->unk11E & 0x800) != 0)
                return dispatch_slot_random_pause_jump(hero);
            return dispatch_slot_random_jump_a(hero);
        }
        if ((hero->part->unk11E & 0x400) != 0)
            return charge_release_dispatch_slot_random_jump((struct Obj *)hero);
        if ((hero->part->unk11E & 0x800) != 0)
            return hold_decay_dispatch_slot_pause_jump(hero);
        return random_jump_dispatch_slot_random_jump(hero);
    }
    if ((gWorld->flagsC.byte & 0x10) != 0)
    {
        if ((hero->part->unk11E & 0x400) != 0)
            return dispatch_slot_list((struct HoldActor *)hero);
        if ((hero->part->unk11E & 0x800) != 0)
            return dispatch_slot_begin_hold(hero);
        return dispatch_slot_jump((struct HoldActor *)hero);
    }
    if ((hero->part->unk11E & 0x400) != 0)
        return jump_orbit_dispatch_slot_pause_jump(hero);
    if ((hero->part->unk11E & 0x800) != 0)
        return dispatch_slot_hold((struct HoldActor *)hero);
    if (hero->part->slot == -1)
        jump_orbit_setup_list_slot_b(hero);
    else if (hero->part->slot == -2)
        jump_orbit_setup_list_slot_a(hero);
    hero->handler68 = on_arrive;
    return 1;
}

/* At the top of a hero's jump: a hero whose Data.kind is 0x1C and whose button is held (A for
   Mario, B for Luigi) hangs there: action 0xF for up to 12 frames, its current state saved in
   gWorld's savedState until slot_wait_then_resume brings it back. Returns 1 if the hero was parked. */
u8 try_park_in_slot(struct Actor *hero)
{
    if (hero->part->kind != 0x1C)
        return 0;
    if (hero->part->slot == HERO_INDEX_MARIO)
    {
        if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
            return 0;
        sprite_set_action((struct SpriteObj *)hero, 0xF, -1, 0);
    }
    else
    {
        if ((gSys.keys[1].held & B_BUTTON) == 0)
            return 0;
        sprite_set_action((struct SpriteObj *)hero, 0xF, -1, 0);
    }
    hero->timer = 0xC;
    gWorld->savedState[~hero->part->slot] = hero->state;
    hero->state = slot_wait_then_resume;
    return 1;
}

/* State of a hero parked by try_park_in_slot: waits while its button (A for Mario, B for Luigi)
   stays held, at most `timer` frames, then plays action 6 and goes back to the state it had. */
void slot_wait_then_resume(struct Actor *hero)
{
    u16 timer;
    s32 button;
    u16 held;

    timer = hero->timer;
    if ((s16)hero->timer > 0)
    {
        hero->timer = timer - 1;
        if (hero->part->slot == HERO_INDEX_MARIO)
        {
            held = gSys.keys[1].held;
            button = A_BUTTON;
        }
        else
        {
            held = gSys.keys[1].held;
            button = B_BUTTON;
        }
        if ((button & held) != 0)
            return;
    }
    sprite_set_action((struct SpriteObj *)hero, 6, -1, 0);
    ((struct PoseFlagBits *)&hero->sprite->flags.byte)->mode = 1;
    ((struct Lo3Bits *)&hero->flags77.byte)->lo3 = 1;
    {
        struct WorldSlots *world = (struct WorldSlots *)gWorld;

        hero->state = world->savedState[~hero->part->slot];
        world->savedState[~hero->part->slot] = 0;
    }
}

/*
 * Sets up a hero's orbit move with the handler for the battle's current mode and the hero's
 * status, like dispatch_slot_by_flags: gWorld flags0C bit 7 (0x80) picks the handler set, and the
 * hero's status bits 0x400 / 0x800 pick the variant. The plain case clears flags77 bits 5-6,
 * copies the u16 at 0x2C of the hero's gParty record (index ~slot) into its data's slotValue and
 * spawns the orbit child next (dispatch_slot_spawn_ext), ending through end_action. Returns 1.
 */
s32 setup_slot_by_flags(struct Actor *hero)
{
    if ((gWorld->flagsC.byte & 0x80) != 0)
    {
        if ((hero->part->unk11E & 0x400) != 0)
            return charge_release_setup_slot_state((struct Obj *)hero);
        if ((hero->part->unk11E & 0x800) != 0)
            return hold_decay_setup_slot_state(hero);
        return random_jump_setup_slot_spawn(hero);
    }
    if ((hero->part->unk11E & 0x400) != 0)
        return jump_orbit_setup_slot_spawn(hero);
    if ((hero->part->unk11E & 0x800) != 0)
        return list_slot_start((struct HoldActor *)hero);
    ((struct Flags77Bits *)&hero->flags77.byte)->bit6 = 0;
    ((struct Flags77Bits *)&hero->flags77.byte)->bit5 = 0;
    {
        u32 *dest;
        struct PartyMember *member;

        dest = &hero->part->damageScale;
        member = (struct PartyMember *)gParty;
        member += ~hero->part->slot;
        *dest = member->unk2C;
    }
    hero->state = dispatch_slot_spawn_ext;
    hero->handler68 = end_action;
    return 1;
}

/* Ends the actor's current action if its action kind is set. Returns 1 when an
   action was ended this call, 0 when there was none to end. */
s32 poll_action_end(struct Actor *obj)
{
    if (((struct ActBits *)&obj->mode)->kind == 0)
        return 0;
    actor_end_action(obj);
    return 1;
}

// Action state: waits for the pose's done flag (0x8, its animation has finished) and ends the
// action then, unless poll_action_end has already ended it because a cancel was requested.
void end_action_if_done(struct Actor *obj)
{
    if (poll_action_end(obj) == 0 && (obj->sprite->flags.byte & 8))
        actor_end_action(obj);
}

// Starts the first orbit move: spawns the orbiting child at obj's base point (in whole pixels),
// in action mode 3 with its box bytes (unk44-unk49: -10, 8, -10, 10, -12, 4), aiming at obj's base
// X and its own base height, with animation gAnim284 and on_arrive as its callback. Then resets
// the timer, clears slot value 0x7C and runs the first wind-up frame (orbit_slots_orbit_step_a).
void orbit_slots_spawn_orbit_child(struct Actor *obj)
{
    struct Actor *child;
    u8 *flags;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, 0, 1);
    obj->child = child;
    flags = &child->mode;
    *flags = *flags | 6; // ActBits.mode = 3
    child->unk44 = 0xF6;
    child->unk45 = 8;
    child->unk46 = 0xF6;
    child->unk47 = 0xA;
    child->unk48 = 0xF4;
    child->unk49 = 4;
    ((struct Lo3Bits *)&child->flags77.byte)->lo3 = 2;
    child->targetX = obj->baseX;
    child->targetZ = child->baseZ;
    child->anim = gAnim284;
    flags = &child->mode;
    *flags = *flags | 0x40;
    child->handler68 = on_arrive;
    flags = &child->flags;
    *flags = *flags | 1;
    obj->timer = 0;
    set_slot_value(0x7C, -1);
    orbit_slots_orbit_step_a(obj);
}

/* Charge wind-up, one frame (timer = frames so far): while the button (obj->mask) is held, steps
   animation 0x2025 through frames 0-3 (at timer 0, 2, 4 and 6) with the pose held, and at timer 7
   sets flag 0x40000000 in both of the current state's flag words. At timer 8 the wind-up is
   complete: action 1, timer reset and on to hold_then_orbit. Letting go earlier doubles the timer
   and hands over to orbit_slots_orbit_step_b, which winds back down. */
void orbit_slots_orbit_step_a(struct Actor *obj)
{
    s32 actionEnded;

    obj->state = orbit_slots_orbit_step_a;
    actionEnded = poll_action_end(obj);
    if (actionEnded == 0)
    {
        if ((s16)obj->timer == 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
        if ((s16)obj->timer == 2)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
        if ((s16)obj->timer == 4)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
        if ((s16)obj->timer == 6)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 3);
        if ((s16)obj->timer == 7)
            set_cur_flags_both(0x40000000);
        if ((s16)obj->timer != 8)
        {
            if ((gSys.keys[1].held & obj->paramA8) == 0)
            {
                /* let go too early */
                obj->timer = (s16)obj->timer * 2;
                obj->state = orbit_slots_orbit_step_b;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
            ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
            obj->timer = actionEnded;
            obj->state = hold_then_orbit;
        }
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 1;
        obj->timer++;
    }
}

/* Charge let go too early (after orbit_slots_orbit_step_a doubled the timer): winds animation 0x2025
   back down, the timer falling by 2 a frame and showing frame 2, 1, then 0 (only frames the wind-up
   reached), the pose held between steps. Once the timer runs out it plays action 4 once at frame
   time 0xC0 / 8 and ends the action when it is done. */
void orbit_slots_orbit_step_b(struct Actor *obj)
{
    s32 charge;
    u32 frameTime;

    obj->state = orbit_slots_orbit_step_b;
    if (poll_action_end(obj) != 0)
        return;
    charge = (s16)obj->timer;
    if (charge < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
        frameTime = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0xC0, 8);
        obj->sprite->animSpeed = frameTime;
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->state = end_action_if_done;
        return;
    }
    /* pose->count: the frame the wind-up got to */
    if (charge <= 3)
    {
        if (obj->sprite->frame != 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
    }
    else if (charge <= 7)
    {
        if (obj->sprite->frame > 1)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
    }
    else if (charge <= 11)
    {
        if (obj->sprite->frame > 2)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
    }
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 1;
    obj->timer -= 2;
}

/* Charge state after orbit_slots_orbit_step_a: while the button (obj->mask) is held the timer counts
   up and the pose's hold flag goes off after 24 frames. Letting go starts the orbit (child angle
   0xB400, speed -0x1CC; orbit_position_a). Held past 49 frames, the charge fails (action 5,
   set_cur_flags_both); data kind 0x1E instead waits there until gWorld[9]'s high nibble is 1, then
   cancels with action 4. */
void hold_then_orbit(struct Actor *obj)
{
    s32 held;

    if (poll_action_end(obj) != 0)
        return;
    held = gSys.keys[1].held & obj->paramA8;
    if (held == 0)
    {
        obj->param9C = 1;
        obj->child->paramA0 = 0xB400;
        obj->child->paramA4 = -0x1CC;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 1;
        obj->state = orbit_position_a;
        obj->timer = held;
        return;
    }
    if ((s16)obj->timer > 49)
    {
        if (obj->part->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
                obj->sprite->animSpeed = MATH_ROUTINE(MathFunc, iwram_div)(0xC0, 8);
                ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
                obj->state = end_action_if_done;
                return;
            }
            obj->timer = 50;
            return;
        }
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->state = end_action_if_done;
        set_cur_flags_both(0x40000000);
        return;
    }
    if ((s16)obj->timer > 24)
    {
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
    }
    obj->timer++;
}

/* One frame of orbit a: swings the child around a circle above obj's base point (child angle
 * unkA0 += its speed unkA4, the speed bent by 0xC00 towards obj's facing), steps obj's
 * animation 0x2025 through frames 1-5, and at step 7 releases the child (action mode 3),
 * locks obj's data and goes on to finish_orbit. */
void orbit_position_a(struct Actor *obj)
{
    struct Actor *child;
    s32 *angle;
    s32 *speed;
    const s16 *cosTable;
    const s16 *cosEntry;
    const s16 *sinEntry;
    s32 wrapped;
    s32 tableIdx;
    s32 cosScaled;
    s32 sinScaled;
    s32 centerH;

    if (poll_action_end(obj) != 0)
        return;
    child = obj->child;
    ((struct ActBits *)&child->mode)->mode = 1;
    angle = &child->paramA0;
    speed = &child->paramA4;
    *angle += *speed;
    wrapped = MATH_ROUTINE(MathFunc, iwram_div)(*angle, 360);
    cosTable = gCosineTable;
    tableIdx = wrapped & 0xFF;
    cosEntry = cosTable + tableIdx;
    cosScaled = *cosEntry / 64;
    child->posX = obj->baseX + cosScaled * 22;
    centerH = obj->baseZ + 0x1600;
    sinEntry = &gSineTable[tableIdx];
    sinScaled = *sinEntry / 64;
    child->posZ = centerH + sinScaled * 22;
    *speed = (obj->sprite->mirror & 0x40) != 0 ? *speed + 0xC00 : *speed - 0xC00;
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
        u8 *childAct;

        childAct = &child->mode;
        *childAct = *childAct | 6; // ActBits.mode = 3: release the child
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->timer = 0;
        obj->state = finish_orbit;
        if (obj->part != NULL)
            ((struct DataLockBits *)&obj->part->unk111)->locked = 1;
    }
    else
    {
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 1;
        obj->timer++;
    }
}

/* After orbit_position_a has thrown the child: unlocks obj's data again, then ends the action
 * once 24 more frames have passed (unless poll_action_end ends it first). */
void finish_orbit(struct Actor *obj)
{
    if (obj->part != NULL)
        ((struct DataLockBits *)&obj->part->unk111)->locked = 0;
    if (poll_action_end(obj) == 0 && (s16)obj->timer++ > 23)
        actor_end_action(obj);
}

/* Start of the second orbit move: spawns the child the actor holds at its base position (action
 * mode 3, hit box x -10/8, y -10/10, h -12/4, animation gAnim284, on_arrive when it lands), plays
 * sound 0x7C and runs the wind-up, orbit_slots_orbit_step_c, from frame 0. */
void orbit_slots_spawn_orbit_child_b(struct Actor *obj)
{
    struct Actor *child;
    u8 *flags;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, 0, 1);
    obj->child = child;
    flags = &child->mode;
    *flags = *flags | 6; /* ActBits.mode = 3 */
    child->unk44 = -10;
    child->unk45 = 8;
    child->unk46 = -10;
    child->unk47 = 10;
    child->unk48 = -12;
    child->unk49 = 4;
    ((struct Lo3Bits *)&child->flags77.byte)->lo3 = 2;
    child->targetX = obj->baseX;
    child->targetZ = child->baseZ;
    child->anim = gAnim284;
    flags = &child->mode;
    *flags = *flags | 0x40;
    child->handler68 = on_arrive;
    flags = &child->flags;
    *flags = *flags | 1;
    obj->timer = 0;
    set_slot_value(0x7C, -1);
    orbit_slots_orbit_step_c(obj);
}

/* Wind-up of the second orbit move (animation 0x2054): while the button (obj->mask) is held, the
   timer counts up and shows wind-up frames 0-3 every 3 frames (frame 11 sets the 0x40000000 flag).
   At frame 12 the wind-up is complete and hold_then_orbit_b takes over; letting go earlier hands the
   timer (scaled by 3) to orbit_slots_orbit_step_d, which winds the animation back down. */
void orbit_slots_orbit_step_c(struct Actor *obj)
{
    s32 actionEnded;

    obj->state = orbit_slots_orbit_step_c;
    actionEnded = poll_action_end(obj);
    if (actionEnded == 0)
    {
        if ((s16)obj->timer == 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
        if ((s16)obj->timer == 3)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
        if ((s16)obj->timer == 6)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
        if ((s16)obj->timer == 9)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 3);
        if ((s16)obj->timer == 11)
            set_cur_flags_both(0x40000000);
        if ((s16)obj->timer != 12)
        {
            if ((gSys.keys[1].held & obj->paramA8) == 0)
            {
                /* let go early: wind back down */
                obj->timer = (s16)obj->timer * 3;
                obj->state = orbit_slots_orbit_step_d;
                return;
            }
        }
        else
        {
            /* fully wound up */
            sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
            ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
            obj->timer = actionEnded;
            obj->state = hold_then_orbit_b;
        }
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 1;
        obj->timer++;
    }
}

/* Let-go state of orbit_slots_orbit_step_c's wind-up (timer = wind-up frames * 3): plays animation
   0x2054 back down, frame 2, 1 then 0 (each only if pose->count has it), as the timer counts down
   by 3 a frame. Past 0 the move is cancelled: action 4, pose mode 1 with result 0xC0 / 12, and
   end_action_if_done takes over. */
void orbit_slots_orbit_step_d(struct Actor *obj)
{
    s32 windup;
    u32 rate;

    obj->state = orbit_slots_orbit_step_d;
    if (poll_action_end(obj) != 0)
        return;
    windup = (s16)obj->timer;
    if (windup < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
        rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0xC0, 0xC);
        obj->sprite->animSpeed = rate;
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->state = end_action_if_done;
        return;
    }
    if (windup <= 8)
    {
        if (obj->sprite->frame != 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
    }
    else if (windup <= 17)
    {
        if (obj->sprite->frame > 1)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
    }
    else if (windup <= 26)
    {
        if (obj->sprite->frame > 2)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
    }
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 1;
    obj->timer -= 3;
}



#define ACT_MODE_MASK 0x06 // ActBits.mode
#define ACT_KIND_MASK 0x38 // ActBits.kind: set when the action is interrupted

#define POSE_HOLD_MASK 0x10 // PoseFlagBits.hold: keep the current animation frame
#define POSE_FLAG_ANIM_DONE 0x08 // Pose.flags: the current animation has finished
extern const u8 gAnim278[];
extern const u8 gAnim374[];



static inline void clear_switches(struct Actor *obj)
{
    ((struct ObjFlagBits *)&obj->flags77.byte)->switchB = 0;
    ((struct ObjFlagBits *)&obj->flags77.byte)->switchA = 0;
}

/* Waits while the button (keyMask) is held. On release it starts orbit b: the child starts half a
 * turn round at angle speed 0xA00 and obj goes on to orbit_position_b. Held for more than 0x2C
 * frames the move fails: kind 0x1E waits there unless world byte 9 has 1 in its upper nibble
 * (then action 4 with pose result 0xC0 / 12), any other kind takes action 5 and sets the both-heroes
 * flag 0x40000000. Past 0x1D frames the pose's hold bit is cleared. */
void hold_then_orbit_b(struct Actor *obj)
{
    u32 held;
    s16 *holdFrames;

    if (poll_action_end(obj) != 0)
        return;
    held = gSys.keys[1].held & (u32)obj->paramA8;
    if (held == 0)
    {
        obj->param9C = 1;
        obj->child->paramA0 = 0xB400;
        obj->child->paramA4 = 0xA00;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        *(u8 *)&obj->sprite->flags.byte |= 0x10; // PoseFlagBits.hold
        obj->state = orbit_position_b;
        obj->timer = held;
        return;
    }
    holdFrames = (s16 *)&obj->timer;
    if ((s16)*holdFrames > 0x2C)
    {
        if (obj->part->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
                obj->sprite->animSpeed = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 0xC);
                ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
                obj->state = end_action_if_done;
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
            ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
            ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
            obj->state = end_action_if_done;
            set_cur_flags_both(0x40000000);
        }
        return;
    }
    if ((s16)*holdFrames > 0x1D)
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
    obj->timer = obj->timer + 1;
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (child angle unkA0 += its speed unkA4, the speed bent towards obj's facing), steps obj's
 * animation 0x2054 through frames 1-5, and at step 9 releases the child (action mode 3), locks
 * obj's data and goes on to finish_orbit_b. */
void orbit_position_b(struct Actor *obj)
{
    struct Actor *child;
    const s16 *cosTable;
    s16 *stepp;
    u32 tableIdx;
    s32 angle;
    s32 centerH;

    if (poll_action_end(obj) != 0)
        return;
    child = obj->child;
    ((struct ActBits *)&child->mode)->mode = 1;
    child->paramA0 += child->paramA4;
    angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(child->paramA0, 360);
    cosTable = gCosineTable;
    tableIdx = angle & 0xFF;
    child->posX = obj->baseX + (cosTable[tableIdx] / 64) * 24;
    centerH = obj->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx] / 64) * 24;
    if (obj->sprite->mirror & 0x40)
        child->paramA4 += 0x998;
    else
        child->paramA4 += -0x998;
    stepp = (s16 *)&obj->timer;
    if (*stepp == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 1);
    if (*stepp == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 2);
    if (*stepp == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 3);
    if (*stepp == 7)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 4);
    if (*stepp == 8)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 5);
    if (*stepp == 9)
    {
        *(u8 *)&child->mode |= 6; // ActBits.mode = 3
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->timer = 0;
        obj->state = finish_orbit_b;
        if (obj->part != NULL)
            *(u8 *)&obj->part->unk111 |= 4; // DataLockBits.locked
        return;
    }
    *(u8 *)&obj->sprite->flags.byte |= 0x10; // PoseFlagBits.hold
    obj->timer = obj->timer + 1;
}

static inline void finish_pose_and_action(struct Actor *obj)
{
    ((struct PoseDirBits *)&obj->sprite->mirror)->turn = 0;
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
    obj->sprite->animSpeed = 0x10;
    sprite_set_action((struct SpriteObj *)obj, 0, -1, 0);
}

/* After orbit_position_b has thrown the child: unlocks obj's data again, then, once 28 more
 * frames have passed (unless poll_action_end ends it first), ends the action like
 * actor_end_action: drops the child, resets the pose and returns to action 0. */
void finish_orbit_b(struct Actor *obj)
{
    s32 ended;
    u16 step;

    if (obj->part != NULL)
        ((struct DataLockBits *)&obj->part->unk111)->locked = 0;
    ended = poll_action_end(obj);
    if (ended == 0)
    {
        step = obj->timer;
        obj->timer = step + 1;
        if ((s16)step > 0x1B)
        {
            if (((struct ActBits *)&obj->mode)->mode == 1)
            {
                if (obj->part != NULL)
                    ((struct DataLockBits *)&obj->part->unk111)->locked = 0;
                if (obj->child != NULL)
                {
                    obj_release((struct PoolObj *)obj->child);
                    obj->child = NULL;
                }
                finish_pose_and_action(obj);
                obj->state = NULL;
            }
        }
    }
}

// Rising half of hero A's jump (button A; enter_jump_arc_fall_b is hero B's with B): the rise above
// baseH (dh) moves by the vertical speed each frame, and holding A eases the speed toward the fall
// speed -0x7A by 10/256 of the gap per frame (a higher jump); without it the speed is -0x7A at once.
// Once back down at baseH it takes the falling action 6 (images 0x2000) in play mode 1, sets flag
// phase 1 and falls the rest of the way in jump_arc_fall_a.
void enter_jump_arc_fall_a(struct Actor *obj)
{
    u16 *rise;
    s32 *vspeed;
    s32 h;
    s32 next;
    s32 gap;

    rise = (u16 *)&obj->dh;
    vspeed = &obj->dhStep;
    obj->dh = *rise + *vspeed;
    h = obj->baseZ + obj->dh;
    obj->posZ = h;
    if (gSys.keys[1].held & A_BUTTON)
    {
        gap = -0x7A - *vspeed;
        next = *vspeed + (gap * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (obj->dh > 0)
        return;
    sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
    ((struct ObjFlagBits *)&obj->flags77.byte)->phase = 1;
    obj->state = jump_arc_fall_a;
}

// Falling half of hero A's jump (images 0x2000, button A; jump_arc_fall_b is hero B's with B):
// the rise above baseH (dh) moves by the vertical speed each frame. Holding A eases the speed
// toward the fall speed -0x7A by 10/256 of the gap per frame, a floatier fall; without it the
// speed is -0x7A at once. On reaching the ground it lands there with action 8 in play mode 1 and
// waits in jump_orbit_finish_if_pose_visible_e.
void jump_arc_fall_a(struct Actor *obj)
{
    u16 *rise;
    s32 *vspeed;
    s32 h;
    s32 next;
    s32 gap;

    rise = (u16 *)&obj->dh;
    vspeed = &obj->dhStep;
    obj->dh = *rise + *vspeed;
    h = obj->baseZ + obj->dh;
    obj->posZ = h;
    if (gSys.keys[1].held & A_BUTTON)
    {
        gap = -0x7A - *vspeed;
        next = *vspeed + (gap * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (obj->posZ > obj->part->targetH)
        return;
    ((struct ObjFlagBits *)&obj->flags77.byte)->phase = 0;
    obj->posZ = obj->part->targetH;
    sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
    obj->state = jump_orbit_finish_if_pose_visible_e;
}

// Rising half of hero B's jump (button B; enter_jump_arc_fall_a is hero A's with A): the rise above
// baseH (dh) moves by the vertical speed each frame, and holding B eases the speed toward the fall
// speed -0x7A by 10/256 of the gap per frame (a higher jump); without it the speed is -0x7A at once.
// Once back down at baseH it takes the falling action 6 (images 0x204D) in play mode 1, sets flag
// phase 1 and falls the rest of the way in jump_arc_fall_b.
void enter_jump_arc_fall_b(struct Actor *obj)
{
    u16 *rise;
    s32 *vspeed;
    s32 h;
    s32 next;
    s32 gap;

    rise = (u16 *)&obj->dh;
    vspeed = &obj->dhStep;
    obj->dh = *rise + *vspeed;
    h = obj->baseZ + obj->dh;
    obj->posZ = h;
    if (gSys.keys[1].held & B_BUTTON)
    {
        gap = -0x7A - *vspeed;
        next = *vspeed + (gap * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (obj->dh > 0)
        return;
    sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
    ((struct ObjFlagBits *)&obj->flags77.byte)->phase = 1;
    obj->state = jump_arc_fall_b;
}

// Falling half of hero B's jump (images 0x204D, button B; jump_arc_fall_a is hero A's with A):
// the rise above baseH (dh) moves by the vertical speed each frame. Holding B eases the speed
// toward the fall speed -0x7A by 10/256 of the gap per frame, a floatier fall; without it the
// speed is -0x7A at once. On reaching the ground it lands there with action 8 in play mode 1 and
// waits in finish_fall.
void jump_arc_fall_b(struct Actor *obj)
{
    u16 *rise;
    s32 *vspeed;
    s32 h;
    s32 next;
    s32 gap;

    rise = (u16 *)&obj->dh;
    vspeed = &obj->dhStep;
    obj->dh = *rise + *vspeed;
    h = obj->baseZ + obj->dh;
    obj->posZ = h;
    if (gSys.keys[1].held & B_BUTTON)
    {
        gap = -0x7A - *vspeed;
        next = *vspeed + (gap * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (obj->posZ > obj->part->targetH)
        return;
    ((struct ObjFlagBits *)&obj->flags77.byte)->phase = 0;
    obj->posZ = obj->part->targetH;
    sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
    obj->state = finish_fall;
}

/* Once the pose's animation has finished, plays sprite action 0 (with its arg) and clears the state so the actor stops here. */
void finish_fall(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Waits for the current pose's animation to finish (POSE_FLAG_ANIM_DONE), then starts idle action 0
   with sprite arg 0x2000 and clears the state. */
void jump_orbit_finish_if_pose_visible_e(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Spawns the orbit child for the actor's slot: slot -1 uses the first variant, any other slot the _b one. */
void dispatch_slot_spawn_ext(struct Actor *obj)
{
    if (obj->part->slot == -1)
        orbit_slots_spawn_orbit_child(obj);
    else
        orbit_slots_spawn_orbit_child_b(obj);
}

/* Ends an action in mode 1: unlocks the actor's data, releases its child, clears the pose's
   turn and hold bits, sets the pose result to 0x10 and returns the actor to sprite action 0
   with no state. */
void end_action(struct Actor *obj)
{
    if (((struct ActBits *)&obj->mode)->mode == 1)
    {
        if (obj->part != NULL)
            ((struct DataLockBits *)&obj->part->unk111)->locked = 0;
        if (obj->child != NULL)
        {
            obj_release((struct PoolObj *)obj->child);
            obj->child = NULL;
        }
        ((struct PoseDirBits *)&obj->sprite->mirror)->turn = 0;
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->sprite->animSpeed = 0x10;
        sprite_set_action((struct SpriteObj *)obj, 0, -1, 0);
        obj->state = 0;
    }
}

/* Starts the jump-orbit setup for slot A: uses the animation table gAnim374, clears the actor's
   switches, copies the slot's stat (party entry at +0x3C, value at +0x2A) into data->slotValue, and
   moves the actor on to jump_orbit_start_jump_arc_a. Returns 1. */
s32 jump_orbit_setup_list_slot_a(struct Actor *obj)
{
    struct ListEntry *entry;

    obj->anim = gAnim374;
    entry = (struct ListEntry *)(gParty + 0x3C);
    clear_switches(obj);
    obj->part->damageScale = entry->value;
    obj->state = jump_orbit_start_jump_arc_a;
    return 1;
}

/* Sets up the second jump-orbit actor: its animation is gAnim278, its data's slotValue is taken from
   the first party entry, and its height offset dh is half of the square root of 0x6E1E40 minus 0x58.
   The state moves on to jump_orbit_start_jump_arc_b. */
s32 jump_orbit_setup_list_slot_b(struct Actor *obj)
{
    u8 *party;
    s32 length;
    s32 (*isqrt)(s32);

    obj->anim = gAnim278;
    party = gParty;
    clear_switches(obj);
    obj->part->damageScale = ((struct ListEntry *)party)->value;
    obj->state = jump_orbit_start_jump_arc_b;
    isqrt = (s32 (*)(s32))gMathRoutines;
    length = isqrt(0x006E1E40);
    obj->dh = (length - 0x58) / 2;
    return 1;
}

/* Starts the jump arc: silences slot 0x2B, computes the arc's rise speed from the math routine's
   result, sets the sprite action and pose mode, and hands the object over to the rise state. */
void jump_orbit_start_jump_arc_a(struct Actor *obj)
{
    s32 riseTime;
    s32 (*mathFn)(s32);

    set_slot_value(0x2B, -1);
    mathFn = (s32 (*)(s32))gMathRoutines;
    riseTime = mathFn(0x005A1440);
    obj->dh = (riseTime - 0x48) / 2;
    obj->dhStep = -0x48;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
    obj->state = jump_orbit_arc_rise_a;
}

/* Starts the jump arc: plays sound 0x2B, sets the upward speed to -0x58, plays action 5, sets
 * the pose's mode to 1 and moves on to jump_orbit_arc_rise_b. */
void jump_orbit_start_jump_arc_b(struct Actor *obj)
{
    set_slot_value(0x2B, -1);
    obj->dhStep = -0x58;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
    obj->state = jump_orbit_arc_rise_b;
}

/* Rising part of a jump arc: dh (vertical speed) grows by speed each frame and the height follows
 * it. While dh is positive the actor keeps climbing. Once it is not, the apex is past and the arc
 * switches to jump_orbit_arc_land_a, unless try_park_in_slot takes the actor, in which case it
 * plays action 6 and sets the pose and phase flags. */
void jump_orbit_arc_rise_a(struct Actor *obj)
{
    u16 *dhp;
    s32 speed;
    s32 h;

    dhp = (u16 *)&obj->dh;
    speed = obj->dhStep;
    obj->dh = *dhp + speed;
    h = obj->baseZ + obj->dh;
    obj->posZ = h;
    if (obj->dh > 0)
        return;
    obj->state = jump_orbit_arc_land_a;
    if (try_park_in_slot(obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
        ((struct ObjFlagBits *)&obj->flags77.byte)->phase = 1;
    }
}

/* Rise of a jump arc: each frame adds speed to dh (the height offset above baseH) and sets
 * h = baseH + dh. While dh is above 0 the arc keeps rising. Otherwise it goes on to
 * jump_orbit_arc_land_b, and if the hero can't park in a slot it starts action 6 with pose mode 1
 * and phase 1. */
void jump_orbit_arc_rise_b(struct Actor *obj)
{
    u16 *dhPtr;
    s32 speed;
    s32 newH;

    dhPtr = (u16 *)&obj->dh;
    speed = obj->dhStep;
    obj->dh = *dhPtr + speed;
    newH = obj->baseZ + obj->dh;
    obj->posZ = newH;
    if (obj->dh > 0)
        return;
    obj->state = jump_orbit_arc_land_b;
    if (try_park_in_slot(obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
        ((struct ObjFlagBits *)&obj->flags77.byte)->phase = 1;
    }
}

/* Landing part of a jump arc: each frame adds speed to dh and sets h = baseH + dh, until h reaches the
   ground. Then it plays landing action 8 with pose mode 1 and waits for the pose to show the landing
   (jump_orbit_finish_if_pose_visible_a). */
void jump_orbit_arc_land_a(struct Actor *obj)
{
    u16 *dhPtr;
    s32 speed;
    s32 newH;

    dhPtr = (u16 *)&obj->dh;
    speed = obj->dhStep;
    *dhPtr = *dhPtr + speed;
    newH = obj->baseZ + obj->dh;
    obj->posZ = newH;
    if (newH <= obj->part->targetH)
    {
        ((struct ObjFlagBits *)&obj->flags77.byte)->phase = 0;
        obj->posZ = obj->part->targetH;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
        obj->state = jump_orbit_finish_if_pose_visible_a;
    }
}

/* Landing step of an orbit jump: add the fall speed to the height offset dh, then when the actor
 * reaches the ground, snap it onto it, play the landing action and hand over to the pose-visible check. */
void jump_orbit_arc_land_b(struct Actor *obj)
{
    u16 *dhPtr;
    s32 speed;
    s32 height;

    dhPtr = (u16 *)&obj->dh;
    speed = obj->dhStep;
    *dhPtr = *dhPtr + speed;
    height = obj->baseZ + obj->dh;
    obj->posZ = height;
    if (height <= obj->part->targetH)
    {
        ((struct ObjFlagBits *)&obj->flags77.byte)->phase = 0;
        obj->posZ = obj->part->targetH;
        sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
        obj->state = jump_orbit_finish_if_pose_visible_b;
    }
}

/* Waits for the landing pose's animation to finish (POSE_FLAG_ANIM_DONE), then sets the actor back
 * to its standing image 0x204D (action 0) and clears its state so it stops waiting. */
void jump_orbit_finish_if_pose_visible_a(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Once the pose's flag 8 is set (its animation has finished), plays action 0 with 0x2000 and
 * clears the state, which ends the jump-orbit sequence. */
void jump_orbit_finish_if_pose_visible_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

// Starts the jump orbit move: spawns the orbiting child at obj's base point (in whole pixels),
// in action mode 3 with its box bytes (unk44-unk49: -10, 8, -10, 10, -3, 3), phase 2, aiming at
// obj's base X and its own base height, with animation gAnim284 and on_arrive as its callback.
// Then resets the step, clears slot value 0x7C and runs the first wind-up frame (jump_orbit_step_a).
void jump_orbit_spawn_orbit_child_a(struct Actor *obj)
{
    struct Actor *child;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, 0, 1);
    obj->child = child;
    *(u8 *)&child->mode |= ACT_MODE_MASK; // ActBits.mode = 3
    child->unk44 = 0xF6;
    child->unk45 = 8;
    child->unk46 = 0xF6;
    child->unk47 = 0xA;
    child->unk48 = 0xFD;
    child->unk49 = 3;
    ((struct ObjFlagBits *)&child->flags77.byte)->phase = 2;
    child->targetX = obj->baseX;
    child->targetZ = child->baseZ;
    child->anim = gAnim284;
    *(u8 *)&child->mode |= 0x40;
    child->handler68 = on_arrive;
    *(u8 *)&child->flags |= 1;
    obj->timer = 0;
    set_slot_value(0x7C, -1);
    jump_orbit_step_a(obj);
}

/* Wind-up of jump orbit a while the button (keyMask) is held: steps animation 0x2025 through frames
 * 0-3 every 5 frames with the pose held. Fully wound up (20 frames) it takes action 1 and waits in
 * jump_orbit_hold_a; let go earlier, step becomes frames * 4 and jump_orbit_step_b winds it back
 * down. An interrupted action ends it at once. */
void jump_orbit_step_a(struct Actor *obj)
{
    s16 *windup;
    s32 kind;

    obj->state = jump_orbit_step_a;
    kind = obj->mode & ACT_KIND_MASK;
    if (kind != 0)
    {
        end_action(obj);
        return;
    }
    windup = (s16 *)&obj->timer;
    if ((s16)*windup == 0)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
    if ((s16)*windup == 5)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
    if ((s16)*windup == 10)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
    if ((s16)*windup == 15)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 3);
    if ((s16)*windup != 20)
    {
        if ((gSys.keys[1].held & (u32)obj->paramA8) == 0)
        {
            *windup = (s16)*windup * 4;
            obj->state = jump_orbit_step_b;
            return;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        *windup = kind; /* 0: jump_orbit_hold_a counts hold frames from here */
        obj->state = jump_orbit_hold_a;
    }
    *(u8 *)&obj->sprite->flags.byte |= POSE_HOLD_MASK;
    obj->timer = obj->timer + 1;
}

/* The button was let go while jump_orbit_step_a was charging (step = charge * 4): winds the charge
 * back down by 5 a frame, stepping animation 0x2025 back to frame 2, 1 and 0 as step falls below
 * 0x3C, 0x28 and 0x14, with the pose held. Once step is below 0 it takes action 4 (pose result
 * 0xC0 / 8), lets the pose go and ends in jump_orbit_end_action_if_pose_visible. An interrupted
 * action ends it at once. */
void jump_orbit_step_b(struct Actor *obj)
{
    s16 *step;

    obj->state = jump_orbit_step_b;
    if (obj->mode & ACT_KIND_MASK)
    {
        end_action(obj);
        return;
    }
    step = (s16 *)&obj->timer;
    if ((s16)*step < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->sprite->animSpeed = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 8);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if ((s16)*step <= 0x13)
    {
        if (obj->sprite->frame != 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
    }
    else if ((s16)*step <= 0x27)
    {
        if (obj->sprite->frame > 1)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
    }
    else if ((s16)*step <= 0x3B)
    {
        if (obj->sprite->frame > 2)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
    }
    *(u8 *)&obj->sprite->flags.byte |= 0x10; /* PoseFlagBits.hold */
    obj->timer = obj->timer - 5;
}

/* Waits while the button (keyMask) is held. On release it starts jump orbit a: the child starts
 * half a turn round at angle speed -0x1CC and obj goes on to jump_orbit_circle_a. Held for more
 * than 0x17 frames the move fails: kind 0x1E waits there unless world byte 9 has 1 in its upper
 * nibble (then action 4 with pose result 0xC0 / 8), any other kind takes action 5. Past 0x0B
 * frames the pose's hold bit is cleared. */
void jump_orbit_hold_a(struct Actor *obj)
{
    u32 held;
    s16 *holdFrames;

    if (obj->mode & ACT_KIND_MASK)
    {
        end_action(obj);
        return;
    }
    held = gSys.keys[1].held & (u32)obj->paramA8;
    if (held == 0)
    {
        obj->param9C = 1;
        obj->child->paramA0 = 0xB400;
        obj->child->paramA4 = -0x1CC;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        *(u8 *)&obj->sprite->flags.byte |= 0x10; // PoseFlagBits.hold
        obj->state = jump_orbit_circle_a;
        obj->timer = held;
        return;
    }
    holdFrames = (s16 *)&obj->timer;
    if ((s16)*holdFrames > 0x17)
    {
        if (obj->part->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
                obj->sprite->animSpeed = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 8);
            }
            else
            {
                obj->timer = 0x18;
                return;
            }
        }
        else
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if ((s16)*holdFrames > 0x0B)
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
    obj->timer = obj->timer + 1;
}

/* One frame of jump orbit a: swings the child around a circle of radius 22 above obj's base
 * point (child angle unkA0 += its speed unkA4, the speed bent by 0xC00 towards obj's facing),
 * steps obj's animation 0x2025 through frames 1-5, and at step 7 releases the child (action
 * mode 3), locks obj's data and goes on to jump_orbit_end_a. */
void jump_orbit_circle_a(struct Actor *obj)
{
    struct Actor *child;
    const s16 *cosTable;
    s16 *stepp;
    u32 tableIdx;
    s32 angle;
    s32 centerH;

    if (obj->mode & ACT_KIND_MASK)
    {
        end_action(obj);
        return;
    }
    child = obj->child;
    ((struct ActBits *)&child->mode)->mode = 1;
    child->paramA0 += child->paramA4;
    angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(child->paramA0, 360);
    cosTable = gCosineTable;
    tableIdx = angle & 0xFF;
    child->posX = obj->baseX + (cosTable[tableIdx] / 64) * 22;
    centerH = obj->baseZ + 0x1600;
    child->posZ = centerH + (gSineTable[tableIdx] / 64) * 22;
    if (obj->sprite->mirror & 0x40)
        child->paramA4 += 0xC00;
    else
        child->paramA4 += -0xC00;
    stepp = (s16 *)&obj->timer;
    if (*stepp == 2)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 1);
    if (*stepp == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 2);
    if (*stepp == 4)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 3);
    if (*stepp == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 4);
    if (*stepp == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 5);
    if (*stepp == 7)
    {
        *(u8 *)&child->mode |= ACT_MODE_MASK; // ActBits.mode = 3: release the child
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->timer = 0;
        obj->state = jump_orbit_end_a;
        if (obj->part != NULL)
            *(u8 *)&obj->part->unk111 |= 4; // DataLockBits.locked
        return;
    }
    *(u8 *)&obj->sprite->flags.byte |= 0x10; // PoseFlagBits.hold
    obj->timer = obj->timer + 1;
}

/* Start of jump orbit b: spawns the child the actor holds at its base position (action mode 3, hit
 * box x -10/8, y -10/10, h -3/3, target x/h = unk84/unk8C, animation gAnim284, on_arrive when it
 * lands), plays sound 0x7C and runs the wind-up, jump_orbit_step_c, from step 0. */
void jump_orbit_spawn_orbit_child_b(struct Actor *obj)
{
    struct Actor *child;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, 0, 1);
    obj->child = child;
    *(u8 *)&child->mode |= ACT_MODE_MASK; // ActBits.mode = 3
    child->unk44 = -10;
    child->unk45 = 8;
    child->unk46 = -10;
    child->unk47 = 10;
    child->unk48 = -3;
    child->unk49 = 3;
    ((struct ObjFlagBits *)&child->flags77.byte)->phase = 2;
    child->targetX = obj->baseX;
    child->targetZ = child->baseZ;
    child->anim = gAnim284;
    *(u8 *)&child->mode |= 0x40;
    child->handler68 = on_arrive;
    *(u8 *)&child->flags |= 1;
    obj->timer = 0;
    set_slot_value(0x7C, -1);
    jump_orbit_step_c(obj);
}

/* Wind-up of jump orbit b while the button (keyMask) is held: steps animation 0x2054 through frames
 * 0-3 every 8 frames with the pose held. Fully wound up (32 frames) it takes action 1 and waits in
 * jump_orbit_hold_b; let go earlier, step becomes frames * 6 and jump_orbit_step_d winds it back
 * down. An interrupted action ends it at once. */
void jump_orbit_step_c(struct Actor *obj)
{
    s16 *windup;
    s32 kind;

    obj->state = jump_orbit_step_c;
    kind = obj->mode & ACT_KIND_MASK;
    if (kind != 0)
    {
        end_action(obj);
        return;
    }
    windup = (s16 *)&obj->timer;
    if ((s16)*windup == 0)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
    if ((s16)*windup == 8)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
    if ((s16)*windup == 16)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
    if ((s16)*windup == 24)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 3);
    if ((s16)*windup != 32)
    {
        if ((gSys.keys[1].held & (u32)obj->paramA8) == 0)
        {
            *windup = (s16)*windup * 6;
            obj->state = jump_orbit_step_d;
            return;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        *windup = kind; /* 0: jump_orbit_hold_b counts hold frames from here */
        obj->state = jump_orbit_hold_b;
    }
    *(u8 *)&obj->sprite->flags.byte |= POSE_HOLD_MASK;
    obj->timer = obj->timer + 1;
}

/* Let-go state of jump_orbit_step_c's wind-up (step = wind-up frames * 6): plays animation 0x2054
   back down, frame 2, 1 then 0 (each only if pose->count has it), as step counts down by 8 a
   frame. Past 0 the move is cancelled with action 4 (pose result 0xC0 / 12) and
   jump_orbit_end_action_if_pose_visible takes over. An action kind (action bits 3-5) ends it. */
void jump_orbit_step_d(struct Actor *obj)
{
    s16 *pStep;

    obj->state = jump_orbit_step_d;
    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    pStep = (s16 *)&obj->timer;
    if ((s16)*pStep < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->sprite->animSpeed = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 0xC);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if ((s16)*pStep <= 0x2F)
    {
        if (obj->sprite->frame != 0)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
    }
    else if ((s16)*pStep <= 0x5F)
    {
        if (obj->sprite->frame > 1)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
    }
    else if ((s16)*pStep <= 0x8F)
    {
        if (obj->sprite->frame > 2)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
    }
    *(u8 *)&obj->sprite->flags.byte |= 0x10; /* PoseFlagBits.hold */
    obj->timer = obj->timer - 8;
}

/* Waits while the button (keyMask) is held. On release it starts jump orbit b: the child starts
 * half a turn round at angle speed 0xA00 and obj goes on to jump_orbit_circle_b. Held for more
 * than 0x15 frames the move fails: kind 0x1E waits there unless world byte 9 has 1 in its upper
 * nibble (then action 4 with pose result 0xC0 / 12), any other kind takes action 5. Past 0x0E
 * frames the pose's hold bit is cleared. */
void jump_orbit_hold_b(struct Actor *obj)
{
    u32 held;
    s16 *holdFrames;

    if (obj->mode & ACT_KIND_MASK)
    {
        end_action(obj);
        return;
    }
    held = gSys.keys[1].held & (u32)obj->paramA8;
    if (held == 0)
    {
        obj->param9C = 1;
        obj->child->paramA0 = 0xB400;
        obj->child->paramA4 = 0xA00;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        *(u8 *)&obj->sprite->flags.byte |= 0x10; // PoseFlagBits.hold
        obj->state = jump_orbit_circle_b;
        obj->timer = held;
        return;
    }
    holdFrames = (s16 *)&obj->timer;
    if ((s16)*holdFrames > 0x15)
    {
        if (obj->part->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
                obj->sprite->animSpeed = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 0xC);
            }
            else
            {
                obj->timer = 0x16;
                return;
            }
        }
        else
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->state = jump_orbit_end_action_if_pose_visible;
        return;
    }
    if ((s16)*holdFrames > 0x0E)
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
    obj->timer = obj->timer + 1;
}

/* One frame of orbit b: swings the child around a circle of radius 24 above obj's base point
 * (angle += angle speed, the speed bent towards obj's facing), steps obj's animation 0x2054
 * through frames 1-5, and at step 9 releases the child and goes on to jump_orbit_end_b. */
void jump_orbit_circle_b(struct Actor *obj)
{
    struct Actor *child;
    const s16 *cosTable;
    s16 *stepp;
    u32 tableIdx;
    s32 angleIdx;
    s32 centerH;

    if (obj->mode & 0x38)
    {
        end_action(obj);
        return;
    }
    child = obj->child;
    ((struct ActBits *)&child->mode)->mode = 1;
    child->paramA0 += child->paramA4;
    angleIdx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(child->paramA0, 360);
    cosTable = gCosineTable;
    tableIdx = angleIdx & 0xFF;
    child->posX = obj->baseX + (cosTable[tableIdx] / 64) * 24;
    centerH = obj->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx] / 64) * 24;
    if (obj->sprite->mirror & 0x40)
        child->paramA4 += 0x998;
    else
        child->paramA4 += -0x998;
    stepp = (s16 *)&obj->timer;
    if (*stepp == 3)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 1);
    if (*stepp == 5)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 2);
    if (*stepp == 6)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 3);
    if (*stepp == 7)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 4);
    if (*stepp == 8)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 5);
    if (*stepp == 9)
    {
        *(u8 *)&child->mode |= 6; /* ActBits.mode = 3: released */
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseFlagBits *)&obj->sprite->flags.byte)->hold = 0;
        obj->timer = 0;
        obj->state = jump_orbit_end_b;
        if (obj->part != NULL)
            *(u8 *)&obj->part->unk111 |= 4; /* DataLockBits.locked = 1 */
        return;
    }
    *(u8 *)&obj->sprite->flags.byte |= 0x10; /* PoseFlagBits.hold = 1 */
    obj->timer = obj->timer + 1;
}

/* Ends the jump-orbit action's second half: unlocks the object's data, then ends the action at once
 * when its action bits (0x38) are set. Otherwise it counts the step up and ends the action after 24 steps. */
void jump_orbit_end_b(struct Actor *obj)
{
    u16 step;

    if (obj->part != NULL)
        ((struct DataLockBits *)&obj->part->unk111)->locked = 0;
    if (obj->mode & 0x38)
        end_action(obj);
    else
    {
        step = obj->timer;
        obj->timer = step + 1;
        if ((s16)step > 0x17)
            end_action(obj);
    }
}

/* Ending state of a jump-orbit: unlocks the actor's data, then ends the action at once if an action kind was
 * set (the action was interrupted, ACT_KIND_MASK), otherwise after 20 frames of step counting. */
void jump_orbit_end_a(struct Actor *obj)
{
    u16 step;

    if (obj->part != NULL)
        ((struct DataLockBits *)&obj->part->unk111)->locked = 0;
    if (obj->mode & ACT_KIND_MASK)
        end_action(obj);
    else
    {
        step = obj->timer;
        obj->timer = step + 1;
        if ((s16)step > 0x13)
            end_action(obj);
    }
}

/* Ends the action when its action bits (0x38) are set, or when the pose's flag bit 8 is set. */
void jump_orbit_end_action_if_pose_visible(struct Actor *obj)
{
    if (obj->mode & 0x38)
        end_action(obj);
    else if (obj->sprite->flags.byte & 8)
        end_action(obj);
}

/* Starts the jump-orbit spawn: clears the switches, copies the u16 at +0x2C of this hero's
   gParty record (index ~slot) into data->slotValue, and sets the spawn dispatcher with end_action
   as the callback. */
s32 jump_orbit_setup_slot_spawn(struct Actor *obj)
{
    u32 *slotValue;
    u8 *party;
    struct ListEntry *member;

    clear_switches(obj);
    slotValue = &obj->part->damageScale;
    party = gParty;
    member = (struct ListEntry *)(party + (~obj->part->slot) * 0x3C);
    *slotValue = member->value2;
    obj->state = jump_orbit_dispatch_slot_spawn;
    obj->handler68 = end_action;
    return 1;
}

/* Starts the pause jump for the party member the actor's slot names: slot -1 is the lead member
   (pause_jump_a), slot -2 the second one (pause_jump_b). Then on_arrive runs when the jump ends. */
s32 jump_orbit_dispatch_slot_pause_jump(struct Actor *obj)
{
    s16 slot = obj->part->slot;

    if (slot == -1)
        pause_jump_a(obj);
    else if (slot == -2)
        pause_jump_b(obj);
    obj->handler68 = on_arrive;
    return 1;
}

/* Spawns the orbit child for the actor's slot: slot -1 is the lead member (spawn_orbit_child_a), any other slot the second one (spawn_orbit_child_b). */
void jump_orbit_dispatch_slot_spawn(struct Actor *obj)
{
    if (obj->part->slot == -1)
        jump_orbit_spawn_orbit_child_a(obj);
    else
        jump_orbit_spawn_orbit_child_b(obj);
}

/* Starts the pause jump: uses the animation table gAnim374, copies the slot value from the second
   party record (Luigi, 0x3C bytes each) into the actor's data, plays action 4 and arms the jump
   arc for 2 frames. */
s32 pause_jump_b(struct Actor *obj)
{
    struct ListEntry *entry;

    obj->anim = gAnim374;
    entry = (struct ListEntry *)(gParty + 0x3C);
    clear_switches(obj);
    obj->part->damageScale = entry->value;
    sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
    obj->sprite->animSpeed = 0x30;
    obj->param9C = 2;
    obj->state = jump_orbit_jump_timer_arc_a;
    return 1;
}

/* Starts the pause jump: sets the pause animation (gAnim278), clears the switches, copies the
   first party member's value into the actor's slot value, plays action 4 at 0x2000, and moves on
   to jump_orbit_jump_timer_arc_b for 2 frames. */
s32 pause_jump_a(struct Actor *obj)
{
    struct ListEntry *lead;

    obj->anim = gAnim278;
    lead = (struct ListEntry *)gParty;
    clear_switches(obj);
    obj->part->damageScale = lead->value;
    sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
    obj->sprite->animSpeed = 0x30;
    obj->param9C = 2;
    obj->state = jump_orbit_jump_timer_arc_b;
    return 1;
}

/* Jump-arc timer step: counts the actor's timer down one frame. When it reaches zero, sets the pose
   result to 0x10 and starts the jump arc (jump_orbit_start_jump_arc_c). */
void jump_orbit_jump_timer_arc_a(struct Actor *obj)
{
    s32 timer = obj->param9C - 1;

    obj->param9C = timer;
    if (timer <= 0)
    {
        obj->sprite->animSpeed = 0x10;
        jump_orbit_start_jump_arc_c(obj);
    }
}

/* Counts the pause jump's timer down; when it runs out, sets the pose result to 0x10 and starts the rising half of the orbit jump. */
void jump_orbit_jump_timer_arc_b(struct Actor *obj)
{
    s32 timer = obj->param9C - 1;

    obj->param9C = timer;
    if (timer <= 0)
    {
        obj->sprite->animSpeed = 0x10;
        jump_orbit_start_jump_arc_d(obj);
    }
}

/* Starts the rising half of the orbit jump: slot 0x2B is set to -1, the starting height is the
   integer square root of a fixed value (gMathRoutines), the object's dh is half the distance above
   that height, its speed is -0x90, sprite action 5 starts, the pose is set to mode 1 and the state
   moves to jump_orbit_arc_rise_c. */
void jump_orbit_start_jump_arc_c(struct Actor *obj)
{
    s32 start;
    s32 (*fn)(s32);

    set_slot_value(0x2B, -1);
    fn = (s32 (*)(s32))gMathRoutines;
    start = fn(0x00B45100);
    obj->dh = (start - 0x90) / 2;
    obj->dhStep = -0x90;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
    obj->state = (void (*)(struct Actor *))jump_orbit_arc_rise_c;
}

/* Starts the rising half of the orbit jump, the variant with the higher start: slot 0x2B is set to -1,
 * the starting height is the integer square root of a fixed value (gMathRoutines), the object's dh is
 * half the distance above that height, its speed is -0xB0, sprite action 5 starts, the pose is set to
 * mode 1 and the state moves to jump_orbit_arc_rise_d. */
void jump_orbit_start_jump_arc_d(struct Actor *obj)
{
    s32 startRoot;
    s32 (*isqrt)(s32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(s32))gMathRoutines;
    startRoot = isqrt(0x00DC7900);
    obj->dh = (startRoot - 0xB0) / 2;
    obj->dhStep = -0xB0;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 1;
    obj->state = (void (*)(struct Actor *))jump_orbit_arc_rise_d;
}

/* One frame of the rising jump arc, the variant that lands with sprite image 0x204D (the _d variant
   uses 0x2000): adds the speed to dh and moves the height to match. Once dh reaches zero the object
   lands: it switches to jump_orbit_arc_land_c, parks in a free slot if it can, otherwise it plays
   sprite action 6 in hold mode 1 and is marked in phase 1. */
void jump_orbit_arc_rise_c(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = jump_orbit_arc_land_c;
        if (!try_park_in_slot((struct Actor *)obj))
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct FlagsPhase *)&obj->flags)->phase = 1;
        }
    }
}

/* One frame of the rising jump arc: adds the speed to dh and moves the height to match. Once dh
   reaches zero the object lands: it parks in a free slot if it can, otherwise it plays sprite
   action 6 in hold mode 1 and is marked in phase 1. */
void jump_orbit_arc_rise_d(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = jump_orbit_arc_land_d;
        if (!try_park_in_slot((struct Actor *)obj))
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct FlagsPhase *)&obj->flags)->phase = 1;
        }
    }
}

/* One frame of the landing part of the jump arc (the _c variant uses sprite image 0x204D, _d uses
   0x2000): adds the speed to dh and moves the height to match. Once the height reaches the ground
   it clears phase, snaps to the ground and plays sprite action 8, then waits for the pose to show
   its flag (jump_orbit_finish_if_pose_visible_c). */
void jump_orbit_arc_land_c(struct HoldActor *obj)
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
        obj->state = jump_orbit_finish_if_pose_visible_c;
    }
}

/* Falls one step of the jump arc: adds the speed to the vertical offset and sets the height. When the
   actor reaches the ground it lands (phase 0), snaps to the ground height, plays action 8 and waits
   in jump_orbit_finish_if_pose_visible_d. */
void jump_orbit_arc_land_d(struct HoldActor *obj)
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
        obj->state = jump_orbit_finish_if_pose_visible_d;
    }
}

/* Once the pose's animation is done, plays sprite action 0 with image 0x204D and clears the state. */
void jump_orbit_finish_if_pose_visible_c(struct HoldActor *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Once the object's pose has the visible bit (8) set, switches to action 0 with flag 0x2000 and
 * clears the state, which ends this step. */
void jump_orbit_finish_if_pose_visible_d(struct HoldActor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}

/* Starts the orbit move: spawns the orbiting child at obj's base point (in whole pixels) in action
 * mode 3 with a collision box of x -10..8, y -10..10, h -3..3, aimed at obj's base X and its own base
 * height, with animation gAnim284 and on_arrive as its callback. Then resets the step, plays song
 * 0x7C at the current volume (song_play_with_volume, still named set_slot_value) and runs the first
 * wind-up frame (orbit_step_e). */
void jump_orbit_spawn_orbit_child_c(struct HoldActor *obj)
{
    struct HoldActor *child;

    child = (struct HoldActor *)obj_spawn((struct PoolObj *)obj->data, 0, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, 0, 1);
    obj->child = child;
    ((struct ActionBits *)&child->action)->mode = 3;
    child->unk44 = -10;
    child->unk45 = 8;
    child->unk46 = -10;
    child->unk47 = 10;
    child->unk48 = -3;
    child->unk49 = 3;
    ((struct FlagsPhase *)&child->flags)->phase = 2;
    child->targetX = obj->baseX;
    child->targetH = child->baseH;
    child->anim = gAnim284;
    ((struct ActionBit6 *)&child->action)->bit6 = 1;
    child->callback = (void (*)(struct HoldActor *))on_arrive;
    ((struct ChildFlagBits *)&child->childFlags)->first = 1;
    obj->step = 0;
    set_slot_value(0x7C, -1);
    orbit_step_e(obj);
}

/* Wind-up of the orbit move, one frame per call: ends the action if action bits 3-5 are set.
 * Otherwise shows wind-up frame `step` (0-3) of sprite 0x2025 while obj's buttons stay held (let
 * go: orbit_wait_c); at step 4 it plays action 1, restarts the step count and waits in hold_wait_a.
 * Holds the pose (pose flags bit 4) and advances the step. */
void orbit_step_e(struct HoldActor *obj)
{
    s16 *stepPtr;
    s32 interrupted;
    s32 step;

    obj->state = orbit_step_e;
    interrupted = obj->action & 0x38;
    if (interrupted != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    step = (s16)obj->step;
    stepPtr = (s16 *)&obj->step;
    if (step == 0)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
    if ((s16)*stepPtr == 1)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
    if ((s16)*stepPtr == 2)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
    if ((s16)*stepPtr == 3)
    {
        /* unused |step|, left over in the original */
        s32 magnitude = (s16)*stepPtr;
        if (magnitude < 0)
            magnitude = -magnitude;
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 3);
    }
    if ((s16)*stepPtr != 4)
    {
        if ((gSys.keys[1].held & obj->buttons) == 0)
        {
            obj->state = orbit_wait_c;
            return;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        *stepPtr = interrupted; /* 0; the increment below makes it 1 */
        obj->state = hold_wait_a;
    }
    ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
    (*stepPtr)++;
}

struct LockBits
{
    u8 low : 2;
    u8 bit2 : 1;
    u8 high : 5;
};

/* Buttons let go before the charge finished: winds animation 0x2025 back down, one step a frame,
 * showing frame 2, 1, then 0 (only frames the wind-up got to, pose->count), the pose held between
 * steps. When the steps run out it takes action 4 at frame time 0xC0 / 4 and goes on to
 * hold_release. */
void orbit_wait_c(struct HoldActor *obj)
{
    obj->state = orbit_wait_c;
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    if ((s16)obj->step < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 4);
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
        obj->state = hold_release;
        return;
    }
    else if ((s16)obj->step <= 0)
    {
        if (obj->pose->count != 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 0);
        }
    }
    else if ((s16)obj->step <= 1)
    {
        if (obj->pose->count > 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 1);
        }
    }
    else if ((s16)obj->step <= 2)
    {
        if (obj->pose->count > 2)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2025, 2);
        }
    }
    ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
    obj->step--;
}

/* Waits while the buttons are held. On release it starts orbit a: the child starts half a turn
 * round at angle speed -0x1CC and obj goes on to hold_orbit_circle_a. Held for more than 0x63
 * frames the move fails: kind 0x1E waits there unless world mode has 1 in its upper nibble (then
 * action 4 with pose result 0xC0 / 4), any other kind takes action 5; both go on to hold_release.
 * Past 0x31 frames the pose's hold bit is cleared. */
void hold_wait_a(struct HoldActor *obj)
{
    struct HoldActor *child;
    u32 held;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    held = gSys.keys[1].held & obj->buttons;
    if (held == 0)
    {
        obj->timer = 1;
        child = obj->child;
        child->childAngle = 0xB400;
        child->childSpeed = -0x1CC;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
        obj->state = hold_orbit_circle_a;
        obj->step = held;
        return;
    }
    if ((s16)obj->step > 0x63)
    {
        if (obj->data->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
                obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 4);
            }
            else
            {
                obj->step = 0x64;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
        obj->state = hold_release;
        return;
    }
    if ((s16)obj->step > 0x31)
    {
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
    }
    obj->step++;
}

/* One frame of orbit a: swings the child around a circle of radius 22 above obj's base point
 * (angle += childSpeed, the speed bent towards obj's facing), steps obj's animation 0x2025
 * through frames 1-5, and at step 7 releases the child and goes on to orbit_end_wait_a. */
void hold_orbit_circle_a(struct HoldActor *obj)
{
    struct HoldActor *child;
    u32 tableIdx;
    s32 centerH;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    child = obj->child;
    ((struct ActionBits *)&child->action)->mode = 1;
    child->childAngle += child->childSpeed;
    child->childX = obj->baseX + 22 * (gCosineTable[tableIdx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(child->childAngle, 360) & 0xFF] / 64);
    centerH = obj->baseH + 0x1600;
    child->height = centerH + 22 * (gSineTable[tableIdx] / 64);
    if (obj->pose->turn & 0x40)
    {
        child->childSpeed += 0xC00;
    }
    else
    {
        child->childSpeed += -0xC00;
    }
    if ((s16)obj->step == 2)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 1);
    }
    if ((s16)obj->step == 3)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 2);
    }
    if ((s16)obj->step == 4)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 3);
    }
    if ((s16)obj->step == 5)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 4);
    }
    if ((s16)obj->step == 6)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2025, 5);
    }
    if ((s16)obj->step == 7)
    {
        ((struct ActionBits *)&child->action)->mode = 3;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
        obj->step = 0;
        obj->state = orbit_end_wait_a;
        if (obj->data != 0)
        {
            ((struct LockBits *)&obj->data->lock)->bit2 = 1;
        }
    }
    else
    {
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
        obj->step++;
    }
}

/* Start of hold orbit a: spawns the child the actor holds at its base position (action mode 3, hit
 * box x -10/8, y -10/10, h -3/3, animation gAnim284, on_arrive when it lands), plays sound 0x7C and
 * runs the wind-up, orbit_start_a, from step 0. */
void hold_orbit_spawn_orbit_child_a(struct HoldActor *obj)
{
    struct HoldActor *child;

    child = (struct HoldActor *)obj_spawn((struct PoolObj *)obj->data, 0, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, 0, 1);
    obj->child = child;
    ((struct ActionBits *)&child->action)->mode = 3;
    child->unk44 = -10;
    child->unk45 = 8;
    child->unk46 = -10;
    child->unk47 = 10;
    child->unk48 = -3;
    child->unk49 = 3;
    ((struct FlagsPhase *)&child->flags)->phase = 2;
    child->targetX = obj->baseX;
    child->targetH = child->baseH;
    child->anim = gAnim284;
    ((struct ActionBit6 *)&child->action)->bit6 = 1;
    child->callback = (void (*)(struct HoldActor *))on_arrive;
    ((struct ChildFlagBits *)&child->childFlags)->first = 1;
    obj->step = 0;
    set_slot_value(0x7C, -1);
    orbit_start_a(obj);
}

/* Charge while the actor's button is held: ends the action if any of action bits 3-5 is set;
   otherwise steps through frames 0-3 of animation 0x2054 (one every 2 frames). Let go before step 8
   and it goes to hold_countdown_a; held to step 8, it switches to action 1 and waits in
   hold_wait_b. Each frame it keeps the pose held and advances step. */
void orbit_start_a(struct HoldActor *obj)
{
    u32 interrupt;
    s16 *step;

    obj->state = orbit_start_a;
    interrupt = obj->action & 0x38;
    if (interrupt != 0)
    {
        end_action((struct Actor *)obj);
        return;
    }
    step = (s16 *)&obj->step;
    if (*step == 0)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
    if (*step == 2)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
    if (*step == 4)
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
    if (*step == 6)
    {
        s32 absStep = *step; /* computed but unused */

        if (absStep < 0)
            absStep = -absStep;
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 3);
    }
    if ((s16)obj->step != 8)
    {
        if ((gSys.keys[1].held & obj->buttons) == 0)
        {
            obj->state = hold_countdown_a;
            return;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->step = interrupt;
        obj->state = hold_wait_b;
    }
    ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
    obj->step++;
}


#define POSE_ANIM_DONE 0x08 // HoldPose.flags: the current animation has finished

/* The buttons were let go during the wind-up (orbit_start_a): plays the wind-up frames of
 * animation 0x2054 back to frame 0, two steps a frame (only frames the pose has already
 * shown, pose->count), then cancels with action 4 (pose result 0xC0 / 6) and hands over to
 * hold_release. Any of action bits 3-5 cancels it (end_action). */
void hold_countdown_a(struct HoldActor *obj)
{
    obj->state = hold_countdown_a;
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    if ((s16)obj->step < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 6);
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
        obj->state = hold_release;
        return;
    }
    else if ((s16)obj->step <= 1)
    {
        if (obj->pose->count != 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 0);
        }
    }
    else if ((s16)obj->step <= 3)
    {
        if (obj->pose->count > 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 1);
        }
    }
    else if ((s16)obj->step <= 5)
    {
        if (obj->pose->count > 2)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2054, 2);
        }
    }
    ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
    obj->step -= 2;
}

/* Waits while the action's buttons are held, counting frames in step. Letting go starts the
 * child's spin (hold_orbit_circle_b: angle 0xB400, speed 0xA00, action 2). From frame 60 on the
 * pose stops holding its frame; after frame 89 the hold times out with action 5 and hold_release,
    * except for kind 0x1E: in world mode 0x1X it plays action 4 (pose result 0xC0 / 6), otherwise it
 * keeps waiting at frame 90. Any of action bits 3-5 cancels it (end_action). */
void hold_wait_b(struct HoldActor *obj)
{
    struct HoldActor *child;
    u32 heldButtons;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    heldButtons = gSys.keys[1].held & obj->buttons;
    if (heldButtons == 0)
    {
        obj->timer = 1;
        child = obj->child;
        child->childAngle = 0xB400;
        child->childSpeed = 0xA00;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
        obj->state = hold_orbit_circle_b;
        obj->step = heldButtons;
        return;
    }
    if ((s16)obj->step > 89)
    {
        if (obj->data->kind == 0x1E)
        {
            if ((gWorld->unk9 & 0xF0) == 0x10)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
                obj->pose->result = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC0, 6);
            }
            else
            {
                obj->step = 90;
                return;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
        obj->state = hold_release;
        return;
    }
    if ((s16)obj->step > 59)
    {
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
    }
    obj->step++;
}

/* One frame of the held child's spin: the child circles in the x/height plane around
   (baseX, baseH + 0x1A00), speeding up each frame in the direction the pose faces (pose->turn
   bit 6), while the holder's action-2 animation steps through frames 1-5 on steps 3 and 5-8.
   On step 9 the spin ends: the child switches to mode 3, the holder to action 3, and
   orbit_end_wait_b takes over. Any of action bits 3-5 cancels it (end_action). */
void hold_orbit_circle_b(struct HoldActor *obj)
{
    struct HoldActor *child;
    u32 angle;
    s32 centerH;

    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
        return;
    }
    child = obj->child;
    ((struct ActionBits *)&child->action)->mode = 1;
    child->childAngle += child->childSpeed;
    // childAngle / 360 is the angle in 256ths of a turn.
    child->childX = obj->baseX + 24 * (gCosineTable[angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(child->childAngle, 0x168) & 0xFF] / 64);
    centerH = obj->baseH + 0x1A00;
    child->height = centerH + 24 * (gSineTable[angle] / 64);
    if (obj->pose->turn & 0x40)
    {
        child->childSpeed += 0x998;
    }
    else
    {
        child->childSpeed += -0x998;
    }
    if ((s16)obj->step == 3)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 1);
    }
    if ((s16)obj->step == 5)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 2);
    }
    if ((s16)obj->step == 6)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 3);
    }
    if ((s16)obj->step == 7)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 4);
    }
    if ((s16)obj->step == 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0x2054, 5);
    }
    if ((s16)obj->step == 9)
    {
        ((struct ActionBits *)&child->action)->mode = 3;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 0;
        obj->step = 0;
        obj->state = orbit_end_wait_b;
        if (obj->data != 0)
        {
            ((struct DataLockBits *)&obj->data->lock)->locked = 1;
        }
    }
    else
    {
        ((struct PoseHoldBit *)&obj->pose->flags)->hold = 1;
        obj->step++;
    }
}

/* Last stage of an orbit hold, after the spin ended: clears the data's lock (set when the spin
 * ended), then counts 24 frames (0-23) before ending the action. Action bits 3-5 end it at once. */
void orbit_end_wait_b(struct HoldActor *obj)
{
    u16 frame;

    if (obj->data != 0)
    {
        ((struct DataLockBits *)&obj->data->lock)->locked = 0;
    }
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else
    {
        frame = obj->step;
        obj->step = frame + 1;
        if ((s16)frame > 0x17)
        {
            end_action((struct Actor *)obj);
        }
    }
}

/* Clears the data's lock, then either ends the action (when it has a sub-action bit set) or counts the
 * step up and ends the action once it passes 0x13. */
void orbit_end_wait_a(struct HoldActor *obj)
{
    u16 step;

    if (obj->data != 0)
    {
        ((struct DataLockBits *)&obj->data->lock)->locked = 0;
    }
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else
    {
        step = obj->step;
        obj->step = step + 1;
        if ((s16)step > 0x13)
        {
            end_action((struct Actor *)obj);
        }
    }
}

/* The hold has been let go: ends the action if one of the action's sub-action bits (action bits 3-5)
 * is set, or if the pose's flag bit 3 is set. */
void hold_release(struct HoldActor *obj)
{
    if (obj->action & 0x38)
    {
        end_action((struct Actor *)obj);
    }
    else if (obj->pose->flags & 8)
    {
        end_action((struct Actor *)obj);
    }
}

/* Starts the list slot action: clears the object's flags 5 and 6, copies the u16 at 0x2C of its party member's record
 * (gParty index ~slot, 0x3C bytes each) into its data's slotValue, then hands over to dispatch_slot_orbit and
 * end_action as the callback. Returns 1. */
s32 list_slot_start(struct HoldActor *obj)
{
    u32 *slotValue;
    u8 *member;

    ((struct FlagsSwitch *)&obj->flags)->bit6 = 0;
    ((struct FlagsSwitch *)&obj->flags)->bit5 = 0;
    slotValue = &obj->data->slotValue;
    member = gParty;
    member += (~obj->data->slot) * 0x3C;
    *slotValue = *(u16 *)(member + 0x2C);
    obj->state = dispatch_slot_orbit;
    obj->callback = (void (*)(struct HoldActor *))end_action;
    return 1;
}

/* Starts the hold for the slot in obj->data: slot -1 (party member 0) begins with slot_begin_b, slot -2
   (member 1) with slot_begin_a. Either way the object's callback becomes on_arrive. */
s32 dispatch_slot_hold(struct HoldActor *obj)
{
    if (obj->data->slot == -1)
    {
        slot_begin_b(obj);
    }
    else if (obj->data->slot == -2)
    {
        slot_begin_a(obj);
    }
    obj->callback = (void (*)(struct HoldActor *))on_arrive;
    return 1;
}

/* Spawns the orbit child for the object's slot: slot -1 (party member 0) uses the jump variant, any
 * other slot the hold variant. */
void dispatch_slot_orbit(struct HoldActor *obj)
{
    if (obj->data->slot == -1)
    {
        jump_orbit_spawn_orbit_child_c(obj);
    }
    else
    {
        hold_orbit_spawn_orbit_child_a(obj);
    }
}

/* Hold slot -2 (party member 1's record): set the hold animation, read the member's
   u16 at +0x2A into the data's slotValue, and start a 6-frame wait before the jump arc. */
s32 slot_begin_a(struct HoldActor *obj)
{
    u8 *member;

    obj->anim = gAnim374;
    member = gParty + 0x3C;
    ((struct FlagsSwitch *)&obj->flags)->bit6 = 0;
    ((struct FlagsSwitch *)&obj->flags)->bit5 = 0;
    obj->data->slotValue = *(u16 *)(member + 0x2A);
    sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
    obj->pose->result = 0x10;
    obj->timer = 6;
    obj->state = timer_wait_a;
    return 1;
}

/* Starts the slot jump: switches the actor to the pause animation (gAnim278), clears its
   bit5/bit6 switches, copies the u16 at +0x2A of gParty into data->slotValue, sets the
   pose result and waits 2 frames in timer_wait_b. */
s32 slot_begin_b(struct HoldActor *obj)
{
    u8 *party;

    obj->anim = gAnim278;
    party = gParty;
    ((struct FlagsSwitch *)&obj->flags)->bit6 = 0;
    ((struct FlagsSwitch *)&obj->flags)->bit5 = 0;
    obj->data->slotValue = *(u16 *)(party + 0x2A);
    sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
    obj->pose->result = 0x30;
    obj->timer = 2;
    obj->state = timer_wait_b;
    return 1;
}

/* Counts the timer down one frame. When it runs out, sets the pose result to 0x10 and starts the first hold-orbit jump. */
void timer_wait_a(struct HoldActor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if (timer <= 0)
    {
        obj->pose->result = 0x10;
        hold_orbit_start_jump_arc_a(obj);
    }
}

/* Counts obj->timer down one frame at a time. When it runs out, sets the pose result to 0x10 and starts the hold-orbit jump arc. */
void timer_wait_b(struct HoldActor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if (timer <= 0)
    {
        obj->pose->result = 0x10;
        hold_orbit_start_jump_arc_b(obj);
    }
}

/* Starts the first hold-orbit jump: clears slot 0x2B, sets the height offset dh to half of the square
   root of 0x2E4559 minus 0x25, and the upward speed to -0x25. It plays action 5 (sprite 0x204D), sets
   the pose mode to 1, and the state moves on to hold_orbit_arc_rise_a. */
void hold_orbit_start_jump_arc_a(struct HoldActor *obj)
{
    s32 length;
    s32 (*isqrt)(u32);

    set_slot_value(0x2B, -1);
    isqrt = (s32 (*)(u32))gMathRoutines;
    length = isqrt(0x002E4559);
    obj->dh = (length - 0x25) / 2;
    obj->speed = -0x25;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = hold_orbit_arc_rise_a;
}

/* Starts the rising half of the hold-orbit jump (variant B): slot 0x2B is set to -1, the starting
   height is the integer square root of a fixed value (gMathRoutines), the object's dh is half the
   distance above that height, its speed is -0x2C, sprite action 5 starts, the pose is set to mode 1
   and the state moves to hold_orbit_arc_rise_b. */
void hold_orbit_start_jump_arc_b(struct HoldActor *obj)
{
    s32 start;
    s32 (*fn)(u32);

    set_slot_value(0x2B, -1);
    fn = (s32 (*)(u32))gMathRoutines;
    start = fn(0x00318790);
    obj->dh = (start - 0x2C) / 2;
    obj->speed = -0x2C;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
    ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
    obj->state = hold_orbit_arc_rise_b;
}

/*
 * Rising half of a jump arc: adds the speed to the vertical offset dh and sets the height above
 * the base. Once the arc peaks (dh <= 0) it switches to landing, and unless the actor parks in a
 * slot it plays action 6 (sprite 0x204D), sets the pose mode to 1 and the actor's phase to 1.
 */
void hold_orbit_arc_rise_a(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_orbit_arc_land_a;
        if (!try_park_in_slot((struct Actor *)obj))
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct FlagsPhase *)&obj->flags)->phase = 1;
        }
    }
}

/* Rising phase of a hold-orbit jump: each frame adds speed to the height offset dh
 * (height = baseH + dh). When dh reaches zero the actor lands: it parks in its slot if
 * try_park_in_slot allows, otherwise it plays the landing action and switches the pose to mode 1. */
void hold_orbit_arc_rise_b(struct HoldActor *obj)
{
    obj->dh = obj->dh + obj->speed;
    obj->height = obj->baseH + (s16)obj->dh;
    if ((s16)obj->dh <= 0)
    {
        obj->state = hold_orbit_arc_land_b;
        if (!try_park_in_slot((struct Actor *)obj))
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 1;
            ((struct FlagsPhase *)&obj->flags)->phase = 1;
        }
    }
}

/* Falling step of an orbit arc: adds speed to the vertical speed dh and moves the actor to baseH + dh. On reaching the ground it stops the arc phase, snaps to the ground height, plays action 8 (sprite 0x204D) and waits in hold_orbit_finish_if_pose_visible_a. */
void hold_orbit_arc_land_a(struct HoldActor *obj)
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
        obj->state = hold_orbit_finish_if_pose_visible_a;
    }
}

/* One frame of the landing: the vertical speed is added to dh and the height follows it. When
   the height reaches the ground, the phase is cleared, the object snaps onto the ground,
   plays action 8 and waits in hold_orbit_finish_if_pose_visible_b. */
void hold_orbit_arc_land_b(struct HoldActor *obj)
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
        obj->state = hold_orbit_finish_if_pose_visible_b;
    }
}

void hold_orbit_finish_if_pose_visible_a(struct HoldActor *obj)
{
    /* Once the pose's animation is done, plays sprite action 0 with image 0x204D (the standing pose) and clears the state. */
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x204D, 0);
        obj->state = 0;
    }
}

/* Ends the hold once the pose's animation has finished: plays action 0x2000 and returns the actor to state 0. */
void hold_orbit_finish_if_pose_visible_b(struct HoldActor *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x2000, 0);
        obj->state = 0;
    }
}
