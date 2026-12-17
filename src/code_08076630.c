#include "global.h"

#include "actor.h"
#include "actor/place_steps.h"

/* Shrinks the object's pose a step at a time and releases the object once its index runs out.
   At timer 2, paramA0 drops by 0x600 and the pose's +0xC field takes the new value. While paramA4 is
   positive it drops by 8 each frame and is copied to the pose's +4 and +6 fields. */
void shrink_then_finish(struct ActorObj *obj)
{
    struct ActorPose *pose;

    if (obj->param9C == 2)
    {
        obj->paramA0 += -0x600;
        obj->pose->unkC = obj->paramA0;
    }
    if (obj->paramA4 > 0)
    {
        obj->paramA4 -= 8;
        pose = obj->pose;
        pose->unk4 = pose->unk6 = obj->paramA4;
    }
    if (obj->index == 0)
    {
        obj_release(obj);
    }
}
