#include "global.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"
#include "actor/actor_motion.h"
#include "actor/jump.h"
#include "actor/partner_link.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_objects.h"
#include "struct/actor_part.h"
#include "actor/actor_candidates.h"


u32 mt19937_next(void);

/* Pose active, move-to-owner step: once the pose's animation has finished (flags & 8), starts
   action 4 and moves the actor to the owner's part, offset 0x5000 in x, at the same height as
   the base. Then waits 10 frames in actor_timed_effect_then_child. */
void unknown_code_0806b1d8(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->targetX = obj->owner->part->targetX + 0x5000;
        obj->targetY = obj->owner->part->targetY;
        obj->targetH = obj->baseH;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 0xA;
        obj->state = actor_timed_effect_then_child;
    }
}
