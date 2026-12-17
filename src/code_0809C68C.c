#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/actor_data.h"
#include "struct/actor_flag_bits.h"
#include "struct/sprite_flag_bits.h"
#include "struct/world.h"
#include "struct/sprite_node.h"
#include "struct/actor_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "actor/companion_hero_seek.h"
#include "actor/float_parts.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"

struct ActorBody;

extern struct World *gWorld;

static inline void *world_focus(struct World *world)
{
    return world->focus24C;
}


/* Pushes a new sprite part, placed at the body's target, onto the front of its part list. */
static inline void body_push_part(struct ActorBody *body)
{
    struct SpriteNode *node = sprite_node_alloc(body->targetX, body->targetY, body->targetZ);
    struct SpriteNode *head = body->parts;
    node->next = head;
    body->parts = node;
}
extern const s8 gChildChainOffsetTable[];
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

/* Per-frame update while the actor is being released: steps its motion and, once its release
 * flag (0x20) is set, detaches the partner, puts the release effect on the focus object (when
 * the data asks for one) and switches to the off-screen state. */
void release_fx_a(struct ActorBody *body)
{
    struct World **world = &gWorld;
    struct ActorBody *partner = body->partner;

    step_motion((struct Actor *)body);
    if (body->flags & 0x20)
    {
        if (partner != NULL)
        {
            obj_list_push_arg((struct SpriteObj *)body, 0);
        }
        if (body->data->effect != 0)
        {
            s32 fx_x = (s16)obj_last_x(world_focus(*world)) + 0x36;
            s32 fx_y = (s16)obj_last_y(world_focus(*world)) + 0x5c;
            place_targets((struct Actor *)body, fx_x, fx_y, 10, -1);
            set_motion_start((struct Actor *)body, 0x2c0);
        }
        body->state = check_offscreen_b;
    }
}

/* Puts the body 256 px right of the focus object's last x, 120 px up (z), and, while its data has
   an effect, sends it at speed 0x140 to (focus x + 210, focus y + 124) at height 60. Plays sounds
   0x88 and 0x8D (set_slot_value), then waits in fx_only_b. */
void set_focus_pos_b(struct ActorBody *body)
{
    s32 x;
    s32 y;
    s32 startX;
    s32 keepVolume;

    /* positions are 24.8 fixed point */
    startX = (s16)obj_last_x(gWorld->focus24C) * 0x100 + 0x10000;
    body->x = startX;
    body->targetX = startX;
    body->z = 0x7800;
    body->targetZ = 0x7800;
    if (body->data->effect != 0)
    {
        x = (s16)obj_last_x(gWorld->focus24C) + 0xD2;
        y = (s16)obj_last_y(gWorld->focus24C) + 0x7C;
        place_targets((struct Actor *)body, x, y, 0x3C, -1);
        set_motion_start((struct Actor *)body, 0x140);
    }
    keepVolume = -1;
    set_slot_value(0x88, keepVolume);
    set_slot_value(0x8D, keepVolume);
    body->state = fx_only_b;
}

void release_fx_b(struct ActorBody *body)
{
    struct World **world = &gWorld;
    struct ActorBody *partner = body->partner;

    /* Steps the effect. Once its release flag (0x20) is set, it notifies the partner if there is one, moves to the spot over the focus if it has an effect, then hands over to check_offscreen. */
    step_motion((struct Actor *)body);
    if (body->flags & 0x20)
    {
        if (partner != NULL)
        {
            obj_list_push_arg((struct SpriteObj *)body, 0);
        }
        if (body->data->effect != 0)
        {
            s32 spotX = (s16)obj_last_x(world_focus(*world)) + 0x28;
            s32 spotY = (s16)obj_last_y(world_focus(*world)) + 0x7c;
            place_targets((struct Actor *)body, spotX, spotY, 10, -1);
            set_motion_start((struct Actor *)body, 0x2c0);
        }
        body->state = check_offscreen;
    }
}

/* Puts the body 256 px right of the focus object's last x, 120 px up (z), and, while its data has
   an effect, sends it at speed 0xC0 to (focus x + 217, focus y + 108) at height 60. Plays sounds
   0x88 and 0x8D (set_slot_value), then flies on in fx_only_a. */
void set_focus_pos_c(struct ActorBody *body)
{
    s32 x;
    s32 y;
    s32 startX;
    s32 keepVolume;

    /* positions are 24.8 fixed point */
    startX = (s16)obj_last_x(gWorld->focus24C) * 0x100 + 0x10000;
    body->x = startX;
    body->targetX = startX;
    body->z = 0x7800;
    body->targetZ = 0x7800;
    if (body->data->effect != 0)
    {
        x = (s16)obj_last_x(gWorld->focus24C) + 0xD9;
        y = (s16)obj_last_y(gWorld->focus24C) + 0x6C;
        place_targets((struct Actor *)body, x, y, 0x3C, -1);
        set_motion_start((struct Actor *)body, 0xC0);
    }
    keepVolume = -1;
    set_slot_value(0x88, keepVolume);
    set_slot_value(0x8D, keepVolume);
    body->state = fx_only_a;
}

/* Steps the body's motion. While its flag 0x20 is set, it places the effect at the focus's last position
 * (offset to the effect's spot), starts its motion, and then follows the focus while the effect plays. */
void fx_only_a(struct ActorBody *body)
{
    struct World **world = &gWorld;

    step_motion((struct Actor *)body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            s32 x = (s16)obj_last_x(world_focus(*world)) + 0xb1;
            s32 y = (s16)obj_last_y(world_focus(*world)) + 0x6c;
            place_targets((struct Actor *)body, x, y, 0x18, -1);
            set_motion_start((struct Actor *)body, 0x100);
        }
        body->state = follow_focus_while_effect;
    }
}

/* Steps the body's motion, then releases the body once its sprite's offset plus unk45 is no longer
   positive (the sprite has gone off screen). */
void check_offscreen(struct ActorBody *body)
{
    step_motion_d((struct Actor *)body);
    if (body->sprite->unk0 + body->unk45 <= 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Steps the body's motion. Once its flag 0x20 is set, and its data has an effect, places it at the focus
 * object's last position plus (0xAA, 0x7C), then waits in place_on_focus_a. */
void fx_only_b(struct ActorBody *body)
{
    struct World **world = &gWorld;
    s32 focusX;
    s32 focusY;

    step_motion((struct Actor *)body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            focusX = (s16)obj_last_x(world_focus(*world)) + 0xaa;
            focusY = (s16)obj_last_y(world_focus(*world)) + 0x7c;
            place_targets((struct Actor *)body, focusX, focusY, 0x18, -1);
            set_motion_start((struct Actor *)body, 0x180);
        }
        body->state = place_on_focus_a;
    }
}

/* Steps the body's motion, then releases the body once its sprite position plus unk45 is
   at or past the screen edge (<= 0). Same as check_offscreen. */
void check_offscreen_b(struct ActorBody *body)
{
    step_motion_d((struct Actor *)body);
    if (body->sprite->unk0 + body->unk45 <= 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Steps the effect's motion. When it has finished and its data asks for an effect, it places the effect
   targets at the focus object's last position (offset +0xB8, +0x5C), starts a 0x180 motion, then hands
   over to place_on_focus_b. */
void fx_only_c(struct ActorBody *body)
{
    struct World **world = &gWorld;
    s32 focusX;
    s32 focusY;

    step_motion((struct Actor *)body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            focusX = (s16)obj_last_x(world_focus(*world)) + 0xb8;
            focusY = (s16)obj_last_y(world_focus(*world)) + 0x5c;
            place_targets((struct Actor *)body, focusX, focusY, 0x18, -1);
            set_motion_start((struct Actor *)body, 0x180);
        }
        body->state = place_on_focus_b;
    }
}

/* Final state of a body whose child has gone: releases its data object and removes that object from the task list. */
void free_data_done(struct ActorBody *body)
{
    if (body->child == 0)
    {
        release_object((struct SpriteEntry *)body->data);
        task_list_remove((struct RingNode *)body->data);
    }
}

/* Part step: switches the body to set_anim_0b_mode1 at normal speed (0x100) and returns 1 to say it changed state. */
u32 part_step_set_anim_0b_mode1(struct ActorBody *body)
{
    body->unk50 = 0;
    body->state = set_anim_0b_mode1;
    body->unk7C = 0x100;
    return 1;
}

/* Follows the focus while the body's flag 0x20 is set: if its data has an effect, places the body's targets
 * at the focus's last position (+137, +108) and starts a motion at speed 0x140. Then the body moves on to
 * place_on_focus_c. */
void follow_focus_while_effect(struct ActorBody *body)
{
    struct World **world = &gWorld;
    s32 spotX;
    s32 spotY;

    step_motion((struct Actor *)body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            spotX = (s16)obj_last_x(world_focus(*world)) + 0x89;
            spotY = (s16)obj_last_y(world_focus(*world)) + 0x6c;
            place_targets((struct Actor *)body, spotX, spotY, 10, -1);
            set_motion_start((struct Actor *)body, 0x140);
        }
        body->state = place_on_focus_c;
    }
}

/* Steps the body's motion. While its flag 0x20 is set, it places the effect at the focus's last position
 * (offset to the effect's spot), starts its motion, and then hands the body to release_fx_b. */
void place_on_focus_a(struct ActorBody *body)
{
    struct World **worldRef = &gWorld;
    s32 x;
    s32 y;

    step_motion((struct Actor *)body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            x = (s16)obj_last_x(world_focus(*worldRef)) + 0x82;
            y = (s16)obj_last_y(world_focus(*worldRef)) + 0x7c;
            place_targets((struct Actor *)body, x, y, 10, -1);
            set_motion_start((struct Actor *)body, 0x200);
        }
        body->state = release_fx_b;
    }
}

/* Steps the body's motion. Once its flag 0x20 is set, and its data has an effect, places it at the
 * focus object's last position plus (0x90, 0x5C) and sets its motion speed to 0x200. Then waits in
 * release_fx_a. */
void place_on_focus_b(struct ActorBody *body)
{
    struct World **world = &gWorld;
    s32 targetX;
    s32 targetY;

    step_motion((struct Actor *)body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            targetX = (s16)obj_last_x(world_focus(*world)) + 0x90;
            targetY = (s16)obj_last_y(world_focus(*world)) + 0x5c;
            place_targets((struct Actor *)body, targetX, targetY, 10, -1);
            set_motion_start((struct Actor *)body, 0x200);
        }
        body->state = release_fx_a;
    }
}

/* Starts action 0xB on the body's sprite (key 0x40BF), sets the sprite's flag mode to 1, and hands the
 * body to anim_0c_fx_at_pos, which waits for the animation to end. */
void set_anim_0b_mode1(struct ActorBody *body)
{
    sprite_set_action((struct SpriteObj *)body, 0xB, 0x40BF, 0);
    ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
    body->state = anim_0c_fx_at_pos;
}

/* Steps the body's motion. Once its flag 0x20 is set, and its data has an effect, places it at the focus
 * object's last position plus (0x2F, 0x6C), then waits in remove_when_expired. */
void place_on_focus_c(struct ActorBody *body)
{
    struct World **worldPtr = &gWorld;
    s32 focusX;
    s32 focusY;

    step_motion((struct Actor *)body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            focusX = (s16)obj_last_x(world_focus(*worldPtr)) + 0x2F;
            focusY = (s16)obj_last_y(world_focus(*worldPtr)) + 0x6C;
            place_targets((struct Actor *)body, focusX, focusY, 10, -1);
            set_motion_start((struct Actor *)body, 0x14C);
        }
        body->state = remove_when_expired;
    }
}

void anim_0c_fx_at_pos(struct ActorBody *body)
{
    /* Once the sprite's animation is over (flag 8), takes action 0xC, switches the
       sprite to mode 1, sets slot 0xD5 to -1, plays effect 0x1B78 at the body's
       position, then goes on to start_wander_timers. */
    if (body->sprite->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 0xC, 0x40BF, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
        set_slot_value(0xD5, -1);
        effect_spawn_at(0x1B78, body->x / 0x100, body->y / 0x100, body->z / 0x100, (struct ActorObj *)body);
        body->state = start_wander_timers;
    }
}

/* Steps the body's motion each frame. Releases the body once its sprite's unk0 plus the body's
 * unk45 (its remaining lifetime) is 0 or less. */
void remove_when_expired(struct ActorBody *body)
{
    step_motion_d((struct Actor *)body);
    if (body->sprite->unk0 + body->unk45 <= 0)
    {
        obj_release((struct PoolObj *)body);
    }
}
