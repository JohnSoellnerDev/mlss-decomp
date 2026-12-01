#include "global.h"
#include "ram_routines.h"

struct ActorSprite
{
    s16 unk0;
    u8 filler2[0x12 - 0x2];
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 kind;
};

struct SpriteFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct ActorBody;

struct SpriteNode
{
    struct SpriteNode *next;
    struct ActorSprite *sprite;
    struct SpriteNode **link;
};

struct ActorFlagBits
{
    u8 low : 5;
    u8 active : 1;
    u8 high : 2;
};

struct ActorFlagByte
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct ActorData
{
    u8 filler0[0x38];
    struct ActorBody *members;
    u8 filler3C[0xF6 - 0x3C];
    s16 effect;
};

struct ActorBody
{
    u8 filler0[0x04];
    struct SpriteNode *node;
    struct ActorSprite *sprite;
    struct SpriteNode *parts;
    s32 x;
    s32 y;
    s32 z;
    s16 timerA;
    s16 timerB;
    s16 timerC;
    u8 filler22[0x28 - 0x22];
    struct ActorData *data;
    struct ActorBody *partner;
    struct ActorBody *child;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x45 - 0x44];
    s8 unk45;
    u8 filler46[0x4C - 0x46];
    void (*state)(struct ActorBody *body);
    u32 unk50;
    void (*unk54)(struct ActorBody *body);
    u32 unk58;
    void (*unk5C)(struct ActorBody *body);
    void (*unk60)(struct ActorBody *body);
    u8 filler64[0x6C - 0x64];
    s32 unk6C;
    u8 filler70[0x75 - 0x70];
    u8 index;
    u8 mode;
    u8 filler77;
    u8 unk78;
    u8 flags;
    u16 handle;
    u16 unk7C;
    u16 handleB;
    u8 filler80[0x84 - 0x80];
    s32 baseX;
    s32 baseY;
    u8 filler8C[0x9C - 0x8C];
    u32 timeLink;
    u32 unkA0;
    u32 unkA4;
    s32 link;
    u8 fillerAC[0xAE - 0xAC];
    u16 vspeed;
};

struct Hero
{
    u8 filler0[0x08];
    struct ActorBody body;
};

struct World
{
    u8 filler0[0x70];
    struct Hero *heroA;
    struct Hero *heroB;
    u8 filler78[0x24C - 0x78];
    void *focus;
};

extern struct World *gWorld;

static inline void *world_focus(struct World *world)
{
    return world->focus;
}

void obj_release(void *obj);
void release_object(void *obj);
void task_list_remove(void *obj);
void sprite_set_action(struct ActorBody *body, u32 action, u32 arg, u32 extra);
void step_motion_d(struct ActorBody *body);
void apply_pose_to_parts(struct ActorBody *body);
void set_slot_value(u32 id, s32 value);
void state_stack_advance_progress(struct ActorBody *body);
void partner_link_update(struct ActorBody *body, struct ActorBody *partner, u32 mask);
void place_targets(struct ActorBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct ActorBody *body, u32 speed);
void start_anim_by_hero(struct ActorBody *body);
void fx_anim8(struct ActorBody *body);
void set_anim_0b_mode1(struct ActorBody *body);
void anim_0c_fx_at_pos(struct ActorBody *body);
void start_child_chain(struct ActorBody *body);
void spawn_five_children(struct ActorBody *body);
void anim_stop_if_sprite_active(struct ActorBody *body);
void draw_if_visible_b(struct ActorBody *body);
void draw_if_visible_c(struct ActorBody *body);
void draw_if_visible_d(struct ActorBody *body);
void fx_at_partner_a(struct ActorBody *body);
void fx_at_partner_b(struct ActorBody *body);
void fx_at_partner_link(struct ActorBody *body);
void float_above_focus(struct ActorBody *body);
void start_anim10(struct ActorBody *body);
void start_pose_4(struct ActorBody *body);
void start_pose_2(struct ActorBody *body);
void stop_after_index_bump(struct ActorBody *body);
void place_beside_partner(struct ActorBody *body);
void rise_anim1(struct ActorBody *body);
void link_anim3_a(struct ActorBody *body);
void link_anim3_b(struct ActorBody *body);
void start_anim1_b(struct ActorBody *body);
void start_anim9(struct ActorBody *body);
void start_wander_timers(struct ActorBody *body);
void attach_to_heroes(struct ActorBody *body);
void choose_hero_target(struct ActorBody *body);
void start_anim_by_partner(struct ActorBody *body);
struct ActorBody *obj_spawn_linked(struct ActorBody *body, u32 art, struct ActorBody *partner);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct ActorBody *owner);
void step_motion(struct ActorBody *body);
s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
void follow_focus_while_effect(struct ActorBody *body);
void place_on_focus_a(struct ActorBody *body);
void place_on_focus_b(struct ActorBody *body);
void place_on_focus_c(struct ActorBody *body);
void release_fx_a(struct ActorBody *body);
void release_fx_b(struct ActorBody *body);
void remove_when_expired(struct ActorBody *body);
void start_anim3_c(struct ActorBody *body);
void fx_only_a(struct ActorBody *body);
void fx_only_b(struct ActorBody *body);
void fx_only_c(struct ActorBody *body);
void check_offscreen_b(struct ActorBody *body);
void check_offscreen(struct ActorBody *body);
void obj_list_push_arg(struct ActorBody *obj, u32 arg);
void obj_detach_active(struct ActorSprite *sprite);
void wander_step(struct ActorBody *body);
void set_focus_pos_a(struct ActorBody *body);
struct ActorBody *obj_spawn(struct ActorData *data, u32 art, s32 x, s32 y, s32 z, u32 a, u32 b);
void *sprite_node_take(void);
void *sprite_node_alloc(s32 x, s32 y, s32 h);
void orbit_parts_falling(struct ActorBody *body);
void pose_update_b(struct ActorBody *body);

/* Pushes a new sprite part, placed at the body's target, onto the front of its part list. */
static inline void body_push_part(struct ActorBody *body)
{
    struct SpriteNode *node = sprite_node_alloc(body->targetX, body->targetY, body->targetZ);
    struct SpriteNode *head = body->parts;
    node->next = head;
    body->parts = node;
}
void set_focus_pos_b(struct ActorBody *body);
void set_focus_pos_c(struct ActorBody *body);
void free_data_done(struct ActorBody *body);
void rise_stop_b(struct ActorBody *body);
void wait_child_idle(struct ActorBody *body);
void step_motion_scaled(struct ActorBody *body);
void enter_start_pose_4(struct ActorBody *body);
void clear_state_if_sprite_active(struct ActorBody *body);
extern const s8 gChildChainOffsetTable[];
u32 mt19937_next(void);
void approach_contact(struct ActorBody *body);
void approach_slot(struct ActorBody *body);
void obj_list_push_default(struct ActorBody *obj);
void set_motion_speed_aux(struct ActorBody *body, u32 speed, u32 aux);
void draw_while_group_busy(struct ActorBody *body);
s32 rand_below(s32 range, u32 seed);

/* Per-frame update while the actor is being released: steps its motion and, once its release
 * flag (0x20) is set, detaches the partner, puts the release effect on the focus object (when
 * the data asks for one) and switches to the off-screen state. */
void release_fx_a(struct ActorBody *body)
{
    struct World **world = &gWorld;
    struct ActorBody *partner = body->partner;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (partner != NULL)
        {
            obj_list_push_arg(body, 0);
        }
        if (body->data->effect != 0)
        {
            s32 fx_x = (s16)obj_last_x(world_focus(*world)) + 0x36;
            s32 fx_y = (s16)obj_last_y(world_focus(*world)) + 0x5c;
            place_targets(body, fx_x, fx_y, 10, -1);
            set_motion_start(body, 0x2c0);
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
    startX = (s16)obj_last_x(gWorld->focus) * 0x100 + 0x10000;
    body->x = startX;
    body->targetX = startX;
    body->z = 0x7800;
    body->targetZ = 0x7800;
    if (body->data->effect != 0)
    {
        x = (s16)obj_last_x(gWorld->focus) + 0xD2;
        y = (s16)obj_last_y(gWorld->focus) + 0x7C;
        place_targets(body, x, y, 0x3C, -1);
        set_motion_start(body, 0x140);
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
    step_motion(body);
    if (body->flags & 0x20)
    {
        if (partner != NULL)
        {
            obj_list_push_arg(body, 0);
        }
        if (body->data->effect != 0)
        {
            s32 spotX = (s16)obj_last_x(world_focus(*world)) + 0x28;
            s32 spotY = (s16)obj_last_y(world_focus(*world)) + 0x7c;
            place_targets(body, spotX, spotY, 10, -1);
            set_motion_start(body, 0x2c0);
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
    startX = (s16)obj_last_x(gWorld->focus) * 0x100 + 0x10000;
    body->x = startX;
    body->targetX = startX;
    body->z = 0x7800;
    body->targetZ = 0x7800;
    if (body->data->effect != 0)
    {
        x = (s16)obj_last_x(gWorld->focus) + 0xD9;
        y = (s16)obj_last_y(gWorld->focus) + 0x6C;
        place_targets(body, x, y, 0x3C, -1);
        set_motion_start(body, 0xC0);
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

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            s32 x = (s16)obj_last_x(world_focus(*world)) + 0xb1;
            s32 y = (s16)obj_last_y(world_focus(*world)) + 0x6c;
            place_targets(body, x, y, 0x18, -1);
            set_motion_start(body, 0x100);
        }
        body->state = follow_focus_while_effect;
    }
}

/* Steps the body's motion, then releases the body once its sprite's offset plus unk45 is no longer
   positive (the sprite has gone off screen). */
void check_offscreen(struct ActorBody *body)
{
    step_motion_d(body);
    if (body->sprite->unk0 + body->unk45 <= 0)
    {
        obj_release(body);
    }
}

/* Steps the body's motion. Once its flag 0x20 is set, and its data has an effect, places it at the focus
 * object's last position plus (0xAA, 0x7C), then waits in place_on_focus_a. */
void fx_only_b(struct ActorBody *body)
{
    struct World **world = &gWorld;
    s32 focusX;
    s32 focusY;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            focusX = (s16)obj_last_x(world_focus(*world)) + 0xaa;
            focusY = (s16)obj_last_y(world_focus(*world)) + 0x7c;
            place_targets(body, focusX, focusY, 0x18, -1);
            set_motion_start(body, 0x180);
        }
        body->state = place_on_focus_a;
    }
}

/* Steps the body's motion, then releases the body once its sprite position plus unk45 is
   at or past the screen edge (<= 0). Same as check_offscreen. */
void check_offscreen_b(struct ActorBody *body)
{
    step_motion_d(body);
    if (body->sprite->unk0 + body->unk45 <= 0)
    {
        obj_release(body);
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

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            focusX = (s16)obj_last_x(world_focus(*world)) + 0xb8;
            focusY = (s16)obj_last_y(world_focus(*world)) + 0x5c;
            place_targets(body, focusX, focusY, 0x18, -1);
            set_motion_start(body, 0x180);
        }
        body->state = place_on_focus_b;
    }
}

/* Final state of a body whose child has gone: releases its data object and removes that object from the task list. */
void free_data_done(struct ActorBody *body)
{
    if (body->child == 0)
    {
        release_object(body->data);
        task_list_remove(body->data);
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

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            spotX = (s16)obj_last_x(world_focus(*world)) + 0x89;
            spotY = (s16)obj_last_y(world_focus(*world)) + 0x6c;
            place_targets(body, spotX, spotY, 10, -1);
            set_motion_start(body, 0x140);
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

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            x = (s16)obj_last_x(world_focus(*worldRef)) + 0x82;
            y = (s16)obj_last_y(world_focus(*worldRef)) + 0x7c;
            place_targets(body, x, y, 10, -1);
            set_motion_start(body, 0x200);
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

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            targetX = (s16)obj_last_x(world_focus(*world)) + 0x90;
            targetY = (s16)obj_last_y(world_focus(*world)) + 0x5c;
            place_targets(body, targetX, targetY, 10, -1);
            set_motion_start(body, 0x200);
        }
        body->state = release_fx_a;
    }
}

/* Starts action 0xB on the body's sprite (key 0x40BF), sets the sprite's flag mode to 1, and hands the
 * body to anim_0c_fx_at_pos, which waits for the animation to end. */
void set_anim_0b_mode1(struct ActorBody *body)
{
    sprite_set_action(body, 0xB, 0x40BF, 0);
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

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->data->effect != 0)
        {
            focusX = (s16)obj_last_x(world_focus(*worldPtr)) + 0x2F;
            focusY = (s16)obj_last_y(world_focus(*worldPtr)) + 0x6C;
            place_targets(body, focusX, focusY, 10, -1);
            set_motion_start(body, 0x14C);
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
        sprite_set_action(body, 0xC, 0x40BF, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
        set_slot_value(0xD5, -1);
        effect_spawn_at(0x1B78, body->x / 0x100, body->y / 0x100, body->z / 0x100, body);
        body->state = start_wander_timers;
    }
}

/* Steps the body's motion each frame. Releases the body once its sprite's unk0 plus the body's
 * unk45 (its remaining lifetime) is 0 or less. */
void remove_when_expired(struct ActorBody *body)
{
    step_motion_d(body);
    if (body->sprite->unk0 + body->unk45 <= 0)
    {
        obj_release(body);
    }
}

/* Spawns the five linked parts of this actor (object types 0x40EA-0x40EE, in order), each with
 * flags bits 0 and 3 set and an index 1 to 5 below the actor's own. */
void spawn_five_children(struct ActorBody *body)
{
    struct ActorBody *part;

    part = obj_spawn_linked(body, 0x40EA, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->index = body->index - 1;
    part = obj_spawn_linked(body, 0x40EB, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->index = body->index - 2;
    part = obj_spawn_linked(body, 0x40EC, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->index = body->index - 3;
    part = obj_spawn_linked(body, 0x40ED, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->index = body->index - 4;
    part = obj_spawn_linked(body, 0x40EE, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->index = body->index - 5;
}

/*
 * Starts a chain of children hanging off a body: once the body's sprite is flagged, it either starts its
 * own start pose (no child) or walks down the child list to the first child with no child of its own (or
 * whose child is idle), nudges that child's position by the chain offset table, spawns the effect there,
 * gives it the body's partner and timing values, and hands it the place_beside_partner state. The body then
 * waits for the sprite to go idle.
 */
void start_child_chain(struct ActorBody *body)
{
    struct ActorBody *child;
    const s8 *table;
    const s8 *cursor;
    const s8 *row1;
    s32 offset;
    s32 b1;
    s32 b2;
    s32 b3;
    s32 x;
    s32 y;
    s32 z;
    u32 *srcTime;
    u32 *srcA0;
    u32 *srcA4;
    u8 *bits;

    if (body->sprite->flags & 0x8)
    {
        if (body->child == NULL)
        {
            body->state = enter_start_pose_4;
        }
        else
        {
            sprite_set_action(body, 3, -1, 0);
            ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
            apply_pose_to_parts(body);
            child = body->child;
            srcTime = &body->timeLink;
            srcA0 = &body->unkA0;
            srcA4 = &body->unkA4;
            table = gChildChainOffsetTable;
            cursor = table;
            offset = 0;
            for (;;)
            {
                if (child->child == NULL || child->child->state != NULL)
                {
                    b1 = cursor[0];
                    row1 = table + 1;
                    b2 = *(const s8 *)(offset + (u32)row1);
                    b3 = cursor[2];
                    x = child->x + (b1 << 8);
                    child->x = x;
                    y = child->y + (b2 << 8);
                    child->y = y;
                    z = child->z + (b3 << 8);
                    child->z = z;
                    effect_spawn_at(0xE82, x / 0x100, y / 0x100, z / 0x100, child);
                    set_slot_value(0x86, -1);
                    ((struct ActorFlagByte *)&child->flags)->bit3 = 0;
                    sprite_set_action(child, 0, 0x40EF, 0);
                    ((struct SpriteFlagBits *)&child->sprite->flags)->mode = 0;
                    child->partner = body->partner;
                    child->timeLink = *srcTime;
                    child->unkA0 = *srcA0;
                    child->unkA4 = *srcA4;
                    child->unk6C = body->unk6C;
                    ((struct ActorFlagByte *)&child->flags)->bit0 = 0;
                    bits = &child->unk78;
                    *bits = (*bits & 0x1F) | 0x40;
                    child->unk50 = 0;
                    child->state = place_beside_partner;
                    child->unk7C = 0x100;
                    body->state = clear_state_if_sprite_active;
                    return;
                }
                cursor += 3;
                offset += 3;
                child = child->child;
            }
        }
    }
}

/* State after place_beside_partner: runs the body's motion, dropping effect 0xE89 at its position
   every 7 frames (link counts them). Once the motion is done (flags bit 5) it joins the object
   list with approach_contact / approach_slot as handlers and vspeed 0xFE00; if its data has an
   effect it then moves on to the world focus's x (same row and height) at speed 0x100. Goes on
   to draw_while_group_busy. */
void float_above_focus(struct ActorBody *body)
{
    s32 focusX;
    s32 destX;
    s32 toFocus;

    step_motion(body);
    if (body->link++ > 5)
    {
        body->link = 0;
        effect_spawn_at(0xE89, body->x / 0x100, body->y / 0x100, body->z / 0x100, body);
    }
    if (body->flags & 0x20)
    {
        obj_list_push_default(body);
        body->unk5C = approach_contact;
        body->unk60 = approach_slot;
        body->vspeed = 0xFE00;
        if (body->data->effect != 0)
        {
            /* positions are 24.8 fixed point */
            focusX = (s16)obj_last_x(world_focus(gWorld));
            toFocus = focusX - body->targetX / 0x100;
            destX = body->targetX / 0x100 + toFocus;
            place_targets(body, destX, body->targetY / 0x100, body->targetZ / 0x100, -1);
            set_motion_speed_aux(body, 0x100, 0xC);
        }
        body->state = draw_while_group_busy;
    }
}

/* Runs a member of an effect group. Each step moves it and drops effect 0xE89 at its position every
   7 frames. Once its flags bit 5 is set it stays until every other member of the group has gone idle
   (state 0), then resets the group's sprite to action 0 and releases this body. */
void draw_while_group_busy(struct ActorBody *body)
{
    struct ActorBody *member;

    step_motion_scaled(body);
    if (body->link++ > 5)
    {
        body->link = 0;
        effect_spawn_at(0xE89, body->x / 0x100, body->y / 0x100, body->z / 0x100, body);
    }
    if (body->flags & 0x20)
    {
        member = body->data->members;
        while (1)
        {
            if (member == 0)
            {
                sprite_set_action((struct ActorBody *)((u8 *)body->data + 8), 0, 0, 0);
                break;
            }
            if (member != body && member->state != 0)
            {
                break;
            }
            member = member->child;
        }
        obj_release(body);
    }
}

/* Enters the start_pose_4 state. Nothing else happens here: start_pose_4 does the work on its first run. */
void enter_start_pose_4(struct ActorBody *body)
{
    body->state = start_pose_4;
}

/* Waits for the body's child to be gone. While a child is still out, returns 0 and the body keeps
 * waiting. Once it is gone, moves the body to enter_start_pose_4 and returns 1. */
u32 check_child_gone(struct ActorBody *body)
{
    if (body->child != 0)
    {
        return 0;
    }
    body->state = enter_start_pose_4;
    return 1;
}

/* If the body's data has its effect flag set, places the body beside its partner (48 to the right of
 * the partner's x, the same y) and starts it moving at speed 0x200. Then clears link and hands the
 * body over to float_above_focus. */
void place_beside_partner(struct ActorBody *body)
{
    struct ActorBody *partner = body->partner;

    if (body->data->effect != 0)
    {
        place_targets(body, partner->targetX / 0x100 + 0x48, partner->targetY / 0x100, 0x14, -1);
        set_motion_start(body, 0x200);
    }
    body->link = 0;
    body->state = float_above_focus;
}

/* Drops the body's state once its sprite's animation has ended (sprite flags bit 3), so the next step can take over. */
void clear_state_if_sprite_active(struct ActorBody *body)
{
    if (body->sprite->flags & 0x8)
    {
        body->state = 0;
    }
}

/* Enter step: switches the body to start_pose_2, which sets sprite action 2 on the next frame. Returns 1 (step done). */
u32 enter_start_pose_2(struct ActorBody *body)
{
    body->state = start_pose_2;
    return 1;
}

/* Part step: resets the body's sub-state (unk50) and its progress speed (unk7C, 0x100 = one step a frame),
   then starts place_beside_partner. Returns 1. */
u32 enter_place_beside_partner(struct ActorBody *body)
{
    body->unk50 = 0;
    body->state = place_beside_partner;
    body->unk7C = 0x100;
    return 1;
}

/* Sets the body's state handler to stop_after_index_bump, which runs on later frames. */
void enter_stop_after_index_bump(struct ActorBody *body)
{
    body->unk54 = stop_after_index_bump;
}

/* Starts pose 4 of the body: spawns its five child parts, plays sprite action 4 (argument -1 for no value), sets
   sprite mode 1, applies the pose to the parts, clears slot 0x122 to -1, and waits in anim_stop_if_sprite_active. */
void start_pose_4(struct ActorBody *body)
{
    s32 minusOne;

    spawn_five_children(body);
    minusOne = -1;
    sprite_set_action(body, 4, minusOne, 0);
    ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
    apply_pose_to_parts(body);
    set_slot_value(0x122, minusOne);
    body->state = anim_stop_if_sprite_active;
}

/* Starts pose 2 of the body: plays sprite action 2 (argument -1 for no value), sets sprite mode 1,
   and hands over to start_child_chain. */
void start_pose_2(struct ActorBody *body)
{
    sprite_set_action(body, 2, -1, 0);
    ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
    body->state = start_child_chain;
}

/* Moves body->index on by 5, spawns the five child parts that spawn_five_children numbers below it, then plays sprite action 0 and clears the state so the body stops here. */
void stop_after_index_bump(struct ActorBody *body)
{
    body->index += 5;
    spawn_five_children(body);
    sprite_set_action(body, 0, 0, 0);
    body->state = 0;
}

void anim_stop_if_sprite_active(struct ActorBody *body)
{
    /* Waits for the sprite's animation to end (bit 3, "visible" in the pose flags); then stops the action and clears the state. */
    if (body->sprite->flags & 0x8)
    {
        sprite_set_action(body, 0, 0, 0);
        body->state = 0;
    }
}

/* Once the sprite's animation flag (bit 3) is set: plays sounds 0x8B and 0x8C, switches to action 7,
   spawns effect 0x1E47 at the target, and spawns a child (art 0x410C) just left of it that is
   pushed onto the body's child list, gets its own sprite node, the body's partner and five parts,
   and starts falling (orbit_parts_falling). The body itself goes on to pose_update_b. */
void float_parts_spawn_part_child(struct ActorBody *body)
{
    struct ActorBody *child;

    if (body->sprite->flags & 8)
    {
        set_slot_value(0x8B, -1);
        set_slot_value(0x8C, -1);
        sprite_set_action(body, 7, 0, 0);
        effect_spawn_at(0x1E47, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, body);
        child = obj_spawn(body->data, 0x410C, body->targetX / 0x100 - 0x15, body->targetY / 0x100 + 1, body->targetZ / 0x100, 1, 1);
        child->child = body->child;
        body->child = child;
        *((u8 *)child + 0x79) |= 1; /* child->flags */
        child->timeLink = 0;
        child->node = sprite_node_take();
        child->node->sprite = child->sprite;
        child->node->link = &child->parts;
        child->unk6C = body->unk6C;
        child->partner = body->partner;
        child->baseX = child->x;
        child->baseY = child->y;
        child->vspeed = 0x14;
        body_push_part(child);
        body_push_part(child);
        body_push_part(child);
        body_push_part(child);
        body_push_part(child);
        child->state = orbit_parts_falling;
        body->state = pose_update_b;
    }
}
