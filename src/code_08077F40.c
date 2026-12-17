#include "global.h"
#include "struct/sprite.h"
#include "struct/flag_bits.h"
#include "struct/flag_bits5.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "actor/actor_motion.h"
#include "actor/anim_sets.h"
#include "actor/link_anim.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "struct/actor_part.h"

/* ActorPose.flags bit 3: the current animation has finished. */
#define ACTOR_POSE_ANIM_DONE 0x08

struct Bits77
{
    u8 low : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Hero
{
    u8 filler0[0x08];
    struct Actor body;
};

extern struct World *gWorld;
extern u8 *gMathRoutines;
extern const s32 gAimTargetX[];
extern const s32 gAimTargetY[];
extern const s32 gSpawnTargetX[];
extern const s32 gSpawnTargetY[];

u32 mt19937_next(void);
u32 arc_tan2(s32 x, s32 y);

// Spawns effect `id` at the object's base position (each axis divided by 0x100).
static inline void place_effect_at_base(struct Actor *obj, u32 id)
{
    effect_spawn_at(id, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
}

/* Once the pose's animation is over (flag 8), counts obj->wait down. When it runs out: takes
   action 0xB, sets slot 0x89 to -1, places effect 0x2983 at the base, waits 0x3C more and moves
   on to link_actor_pair_start. */
void countdown_set_anim_0b_place_part(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
            set_slot_value(0x89, -1);
            place_effect_at_base(obj, 0x2983);
            obj->timer = 0x3C;
            obj->state = (void (*)(struct Actor *))link_actor_pair_start;
        }
    }
}
