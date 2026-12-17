#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/key_state.h"
#include "struct/hold_actor.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_orbit.h"
#include "struct/sys.h"

extern struct Sys gSys;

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
