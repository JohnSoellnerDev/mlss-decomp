#include "global.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xF6 - 0xE4];
    s16 unkF6;
    u8 filler0F8[0x111 - 0xF8];
    u8 flags111;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void actor_wait_then_action_d(struct ActorObj *obj);

/* When the actor's pose has flag 0x8 set, starts its action: action 0xC when paramA8 (the jump's
 * distance in Y) is 0, else action 0xF. The timer is set to 1 and the next state waits for it. */
void actor_begin_action_c_or_f(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        if (obj->paramA8 == 0)
        {
            sprite_set_action(obj, 0xC, 0, 0);
            obj->timer = 1;
        }
        else
        {
            sprite_set_action(obj, 0xF, 0, 0);
            obj->timer = 1;
        }
        obj->state = actor_wait_then_action_d;
    }
}
