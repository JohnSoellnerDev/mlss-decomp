#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/key_state.h"
#include "struct/action_bits.h"
#include "struct/hold_actor.h"
#include "struct/pose_flag_bits.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_orbit.h"
#include "system/agb_main.h"
#include "struct/sys.h"

extern struct Sys gSys;

struct LockBits
{
    u8 low : 2;
    u8 bit2 : 1;
    u8 high : 5;
};


extern struct WorldMode *gWorld;

extern const u8 gAnim284[];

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
            if ((gWorld->mode & 0xF0) == 0x10)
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
