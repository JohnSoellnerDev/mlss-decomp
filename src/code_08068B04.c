#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/pose.h"
#include "struct/actor_data.h"
#include "struct/actor.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/arc_flight.h"
#include "actor/slide_drop.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"


static inline void inherit_flags_77(struct Actor *parent, struct Actor *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)parent)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)parent)->bit5;
}

static inline s32 base_to_px(s32 v)
{
    if (v < 0)
    {
        v += 0xFF;
    }
    return v >> 8;
}

// Once the state isn't busy: spawns a 0x412B child at x = 0x100 px, 2 px below and above the
// object, that slides left (actor_slide_left_to_target) until it is 0x22 px right of the object,
// then sets slot 0x81 (both paramA8 branches do the same) and waits for the child
// (obj_wait_child_then_place).
void obj_spawn_child_412b(struct Actor *obj)
{
    struct Actor *child;
    struct ActorData *part;
    u32 busy;

    busy = is_state_busy();
    if (busy == 0)
    {
        part = (struct ActorData *)obj->data;
        child = (struct Actor *)obj_spawn((struct PoolObj *)part, 0x412B, 0x100, obj->baseY / 0x100 + 2, obj->baseH / 0x100 + 2,
                          ((u32)obj->pose->flags11 << 25) >> 31, 1);
        obj->child = child;
        ((struct ObjFlags79Bit0 *)child)->bit0 = 1;
        inherit_flags_77(obj, child);
        child->callback = on_arrive;
        child->anim = obj->anim;
        child->owner = obj->owner;
        child->tag = obj->tag;
        child->targetX = obj->baseX + 0x2200;
        child->step = 0;
        child->state = (void (*)(struct Actor *))actor_slide_left_to_target;
        if (obj->buttons == 0)
        {
            set_slot_value(0x81, -1);
        }
        else
        {
            set_slot_value(0x81, -1);
        }
        obj->state = (void (*)(struct Actor *))obj_wait_child_then_place;
    }
}
