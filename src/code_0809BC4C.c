#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite_node.h"
#include "struct/actor_data.h"
#include "struct/actor_flag_bits.h"
#include "struct/sprite_flag_bits.h"
#include "struct/world.h"
#include "struct/actor_body.h"

struct ActorBody;

struct Hero
{
    u8 filler0[0x08];
    struct ActorBody body;
};

extern struct World *gWorld;

void sprite_set_action(struct ActorBody *body, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void state_stack_advance_progress(struct ActorBody *body);
void rise_anim1(struct ActorBody *body);
void choose_hero_target(struct ActorBody *body);
void start_anim_by_partner(struct ActorBody *body);
struct ActorBody *obj_spawn_linked(struct ActorBody *body, u32 art, struct ActorBody *partner);

/* Once the motion has started (flags bit 5 set), spawns the rising child (art 0x40C2) linked
   to the partner and starts its rise. A body with an effect gives up its handle and active flag,
   then moves on to choose_hero_target. */
void spawn_child_anim(struct ActorBody *body)
{
    struct ActorBody *partner = body->partner;
    struct ActorBody *child;
    void (*riseAnim)(struct ActorBody *body);

    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        child = obj_spawn_linked(body, 0x40C2, partner);
        riseAnim = rise_anim1;
        child->state = riseAnim;
        riseAnim(child);
        if (body->data->effect != 0)
        {
            body->handle = 0x4000;
            body->handleB = 0;
            ((struct ActorFlagBits *)&body->flags)->bit5 = 0;
        }
        body->state = choose_hero_target;
    }
}

/* Once the body's link timer has run out, or its sprite has bit 3 set, clear slot 0x65 and
 * start the follow animation: anim 3 when the partner is hero A, anim 6 otherwise. Either
 * way the sprite's mode is set to 1 and the state becomes start_anim_by_partner. */
void follow_hero_anim(struct ActorBody *body)
{
    struct ActorBody *hero_a = &gWorld->heroA->body;
    struct ActorBody *partner = body->partner;

    if (body->timeLink == 0 || (body->sprite->flags & 0x8))
    {
        set_slot_value(0x65, -1);
        if (partner == hero_a)
        {
            sprite_set_action(body, 3, 0x40BF, 0);
            ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
            body->state = start_anim_by_partner;
        }
        else
        {
            sprite_set_action(body, 6, 0x40BF, 0);
            ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
            body->state = start_anim_by_partner;
        }
    }
}
