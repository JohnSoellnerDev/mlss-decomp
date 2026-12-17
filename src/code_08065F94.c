#include "global.h"
#include "struct/sprite.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/actor.h"
#include "actor/actor_candidates.h"
#include "actor/glide.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "struct/actor_part.h"
#include "actor/actor_inline.h"

/* Spawns object 0x40A4 just above this one and throws it in an arc to the owner's target X: the arc
   lasts one frame per 2 pixels of distance and peaks 0x3000 (48 pixels) above its start. The child
   shares the link and owner, and lands in obj_lift_step_finish. */
void obj_spawn_linked_child(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *walk;
    s32 offsetX;
    s32 rounded;
    s32 frames;
    s32 halfFrames;
    s32 curve;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40A4, obj->baseX / 0x100, obj->baseY / 0x100 + 2,
                      obj->baseZ / 0x100 + 0x20, ((u32)obj->sprite->mirror << 25) >> 31, 1);
    /* walks to the end of the child list (the result is unused) */
    walk = obj->child;
    if (walk != NULL)
    {
        do
        {
            walk = walk->child;
        } while (walk != NULL);
    }
    obj_child_flags(obj, child, 0x20);
    child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
    child->anim = (const u8 *)(s32)obj->anim;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
    child->handler60 = (void (*))(s32 (*))obj_lookup_slot_or_finish;
    child->drawGroup = obj->drawGroup;
    child->targetX = (obj->owner)->part->targetX;
    child->dx = child->baseX / 0x100;
    child->dh = child->baseZ / 0x100;
    offsetX = ((s32)child->dx << 8) - child->targetX;
    rounded = offsetX;
    if (offsetX < 0)
    {
        rounded = offsetX + 0x1FF;
    }
    frames = rounded >> 9;
    halfFrames = (frames + (s32)((u32)rounded >> 31)) >> 1;
    curve = 0x3000 / (halfFrames * halfFrames);
    if (curve == 1)
    {
        curve = 2;
    }
    child->param9C = -curve;
    child->paramA0 = frames;
    child->paramA4 = -offsetX;
    child->timer = 0;
    child->state = (void (*)(struct Actor *))obj_lift_step_finish;
}
