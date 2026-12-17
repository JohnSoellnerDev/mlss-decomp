#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite_node.h"
#include "struct/actor_part.h"
#include "struct/actor_flag_bits.h"
#include "struct/sprite_flag_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "actor/actor_candidates.h"
#include "actor/companion_hero_seek.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"

struct Actor;

struct Hero
{
    u8 filler0[0x08];
    struct Actor body;
};

extern struct World *gWorld;


/* Once the motion has started (flags bit 5 set), spawns the rising child (art 0x40C2) linked
   to the partner and starts its rise. A body with an effect gives up its handle and active flag,
   then moves on to choose_hero_target. */
void spawn_child_anim(struct Actor *body)
{
    struct Actor *partner = body->owner;
    struct Actor *child;
    void (*riseAnim)(struct Actor *body);

    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40C2, (struct PoolObj *)partner);
        riseAnim = rise_anim1;
        child->state = (void (*))riseAnim;
        riseAnim(child);
        if (body->part->hp != 0)
        {
            body->motionStart = 0x4000;
            body->progress = 0;
            ((struct ActorFlagBits *)&body->flags)->bit5 = 0;
        }
        body->state = (void (*))(void (*))choose_hero_target;
    }
}

/* Once the body's link timer has run out, or its sprite has bit 3 set, clear slot 0x65 and
 * start the follow animation: anim 3 when the partner is hero A, anim 6 otherwise. Either
 * way the sprite's mode is set to 1 and the state becomes start_anim_by_partner. */
void follow_hero_anim(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *partner = body->owner;

    if ((u32)body->param9C == 0 || (((struct ActorSprite *)body->sprite)->flags & 0x8))
    {
        set_slot_value(0x65, -1);
        if (partner == hero_a)
        {
            sprite_set_action((struct SpriteObj *)body, 3, 0x40BF, 0);
            ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
            body->state = (void (*))(void (*))start_anim_by_partner;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body, 6, 0x40BF, 0);
            ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
            body->state = (void (*))(void (*))start_anim_by_partner;
        }
    }
}
