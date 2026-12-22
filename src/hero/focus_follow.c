/* Hero focus follow: the orbit-node and animation chain around the focus, and the walk toward
 * the partner with its focus drops. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sys.h"
#include "struct/obj_list_head.h"
#include "struct/actor_touch_flags.h"
#include "gfx/archive.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/focus_follow.h"
#include "system/agb_main.h"
#include "globals.h"
#include "actor/actor_inline.h"

struct TileNode
{
    struct TileNode *next;
    s32 x;
    s32 y;
    s32 z;
};

/* The task begin_tile_update starts for update_layer_tiles. */
struct LayerTileTask
{
    u8 filler0[4];
    u32 active;             /* 0 ends the task */
    struct Actor *owner;
};

static inline void push_sprite_node(struct Actor *self)
{
    struct SpriteNode *node = sprite_node_alloc(self->baseX, self->baseY, self->baseZ);

    node->next = self->nodes;
    self->nodes = node;
}

/* Once action 0x13 (anim_13_fx_then_spawn) is done: sets slots 0x8B and 0x8C, plays action 0x14,
   spawns effect 0x28DF at the body's target point and an orbit object (0x403D) 50 px left of it.
   The orbit draws its own sprite plus a trail of 4 sprite nodes (taken from the node pool, all
   starting at its target point), circles around where it was spawned (orbit_nodes_a) and shares
   the body's anim and partner. The body then waits for the end of its animation
   (pose_update_if_active_a). Variant b (0x403C, 8 nodes) is focus_follow_spawn_orbit_child_b. */
void focus_follow_spawn_orbit_child_a(struct Actor *self)
{
    s32 i;
    struct Actor *orbit;

    if (self->sprite->flags.bits.animDone)
    {
        play_sound(0x8B, -1);
        play_sound(0x8C, -1);
        sprite_set_action(self, 0x14, 0, 0);
        effect_spawn_at(0x28DF, BASE_PX(self), self);
        orbit = obj_spawn(self->part, 0x403D, self->baseX / 0x100 - 0x32, self->baseY / 0x100,
                          self->baseZ / 0x100, 1, 1);
        self->child = orbit;
        orbit->flags.bits.noShadow = 1;
        orbit->work.circle.radius = 0;
        orbit->node = draw_node_take();
        orbit->node->sprite = orbit->sprite;
        orbit->node->chain = ACTOR_NODE(orbit);
        orbit->attack = self->attack;
        orbit->target = self->target;
        orbit->targetX = orbit->posX;
        orbit->targetY = orbit->posY;
        orbit->u.dx = 0;
        for (i = 0; i < 4; i++)
            push_sprite_node(orbit);
        orbit->state = orbit_nodes_a;
        self->state = pose_update_if_active_a;
    }
}

/* Angle of node i on an orbit of `count` nodes: 0x60/count apart, starting at 0x50. */
static inline s32 orbit_node_angle(s32 i, s32 count)
{
    return DIV(i * 0x60, count) + 0x50;
}

/* Advances the body's orbit and places its nodes on a ring around the centre, spaced 0x60/5 apart.
   A node that falls to 0x4000 or lower ends the chain and releases the rest. Then the partner (mode
   bit 7 clear) and the active candidate (mode & 0x86 == 2) each link to the body when they sit on the
   ring's band, and the body releases once the radius passes 0xC7. */
void orbit_nodes_a(struct Actor *self)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *partner;
    struct ActorPart *cand;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;

    self->u.dx += 0xC;
    self->work.circle.radius += self->u.dx;
    radius = self->work.circle.radius / 0x100;
    node = ACTOR_NODE(self);
    prev = node;
    i = 0;
    while (node != NULL)
    {
        angle = orbit_node_angle(i, 5);
        node->x = self->targetX + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = self->targetY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y > 0x8C00)
        {
            node->flags.bits.hidden = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = NULL;
            while (node != NULL)
            {
                node = sprite_node_release(node);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = self->target;
    dxp = (partner->baseX - self->targetX) / 0x100;
    dyp = (partner->baseY - self->targetY) / 0x100;
    dist = SQRT(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF &&
        !partner->mode.bits.hurt)
    {
        partner_link_update(self, partner, 0xFF);
    }
    cand = other_active_hero(partner->part);
    if (cand != NULL)
    {
        partner = &cand->body;
        dxp = (partner->baseX - self->targetX) / 0x100;
        dyp = (partner->baseY - self->targetY) / 0x100;
        dist = SQRT(dxp * dxp + dyp * (dyp << 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF &&
            (partner->mode.bits.side == SIDE_HERO && !partner->mode.bits.hurt))
        {
            partner_link_update(self, partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        obj_release(self);
    }
}

/* Waits for the sprite's current animation to finish (SPRITE_ANIM_DONE), then hands the body to
 * actor_end_attack. */
void pose_update_if_active_a(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        actor_end_attack(self);
    }
}

/* Entry step: moves the hero into the set_anim_12 state, which plays sprite action 0x12. */
u32 enter_set_anim_12(struct Actor *self)
{
    self->state = set_anim_12;
    return 1;
}

/* Plays sprite action 0x12 on body, then moves it on to anim_13_fx_then_spawn. */
void set_anim_12(struct Actor *self)
{
    sprite_set_action(self, 0x12, 0, 0);
    self->state = anim_13_fx_then_spawn;
}

/* Once the previous animation (action 0x12, set_anim_12) has ended: starts action 0x13, spawns effect
 * 0x2841 at the body's target point, sets slot 0x10C, and moves on to focus_follow_spawn_orbit_child_a,
 * which waits for action 0x13 to end. */
void anim_13_fx_then_spawn(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 0x13, 0, 0);
        effect_spawn_at(0x2841, BASE_PX(self), self);
        play_sound(0x10C, -1);
        self->state = focus_follow_spawn_orbit_child_a;
    }
}

/* Once action 0x10 (anim_10_fx_then_child) is done: queues sounds 0x8B and 0x8C, plays action 0x11,
   spawns effect 0x28C6 at the body's target point and an orbit object (0x403C) 50 px left of it.
   The orbit draws its own sprite plus a trail of 8 sprite nodes from the node pool, circles around
   where it was spawned (orbit_nodes_b) and shares the body's anim and partner. The body then waits
   for the end of its animation (pose_update_if_active_b). Variant a: focus_follow_spawn_orbit_child_a. */
void focus_follow_spawn_orbit_child_b(struct Actor *self)
{
    struct Actor *orbit;
    s32 i;

    if (self->sprite->flags.bits.animDone)
    {
        play_sound(0x8B, -1);
        play_sound(0x8C, -1);
        sprite_set_action(self, 0x11, 0, 0);
        effect_spawn_at(0x28C6, BASE_PX(self), self);
        orbit = obj_spawn(self->part, 0x403C, self->baseX / 0x100 - 0x32, self->baseY / 0x100,
                          self->baseZ / 0x100, 1, 1);
        self->child = orbit;
        orbit->work.circle.radius = 0;
        orbit->node = draw_node_take();
        orbit->node->sprite = orbit->sprite;
        orbit->node->chain = ACTOR_NODE(orbit);
        orbit->attack = self->attack;
        orbit->target = self->target;
        orbit->targetX = orbit->posX;
        orbit->targetY = orbit->posY;
        orbit->u.dx = 0;
        for (i = 0; i < 8; i++)
            push_sprite_node(orbit);
        orbit->state = orbit_nodes_b;
        self->state = pose_update_if_active_b;
    }
}

// Advances the body's orbit and places its nodes on a ring around the centre, spaced 0x60/9 apart.
// A node that falls to 0x4000 or lower ends the chain and releases the rest. Then the partner, or the
// active candidate, links to the body when it sits on the ring's band and the body releases once the
// radius passes 0xC7.
void orbit_nodes_b(struct Actor *self)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *partner;
    struct ActorPart *cand;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;

    self->u.dx += 0x19;
    self->work.circle.radius += self->u.dx;
    radius = self->work.circle.radius / 0x100;
    node = ACTOR_NODE(self);
    prev = node;
    i = 0;
    while (node != NULL)
    {
        angle = orbit_node_angle(i, 9);
        node->x = self->targetX + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = self->targetY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y > 0x8C00)
        {
            node->flags.bits.hidden = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = NULL;
            while (node != NULL)
            {
                node = sprite_node_release(node);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = self->target;
    dxp = (partner->baseX - self->targetX) / 0x100;
    dyp = (partner->baseY - self->targetY) / 0x100;
    dist = SQRT(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF &&
        !partner->mode.bits.hurt)
    {
        partner_link_update(self, partner, 0xFF);
    }
    cand = other_active_hero(partner->part);
    if (cand != NULL)
    {
        partner = &cand->body;
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF &&
            (partner->mode.bits.side == SIDE_HERO && !partner->mode.bits.hurt))
        {
            partner_link_update(self, partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        obj_release(self);
    }
}

/* Hero step: once the hero's sprite has finished its animation, the hero arrives. */
void pose_update_if_active_b(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        actor_end_attack(self);
    }
}

/* Switches the hero to set_anim_0f (plays sprite action 0xF on the next step); returns 1. */
u32 enter_set_anim_0f(struct Actor *self)
{
    self->state = set_anim_0f;
    return 1;
}

/* Plays sprite action 0xF on body, then moves body on to anim_10_fx_then_child. */
void set_anim_0f(struct Actor *self)
{
    sprite_set_action(self, 0xF, 0, 0);
    self->state = anim_10_fx_then_child;
}

/* Once the sprite's animation has finished: starts action 0x10, spawns effect 0x2829 at the body's target
 * position, plays sound 0x10C and moves on to focus_follow_spawn_orbit_child_b. */
void anim_10_fx_then_child(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 0x10, 0, 0);
        effect_spawn_at(0x2829, BASE_PX(self), self);
        play_sound(0x10C, -1);
        self->state = focus_follow_spawn_orbit_child_b;
    }
}

/* Once action 0xD (anim_0d_fx_then_spawn_c) is done: sets slots 0x8B and 0x8C, plays action 0xE,
   spawns effect 0x28AD at the body's target point and an orbit object (0x403C) 50 px left of it,
   with a trail of 8 sprite nodes starting at its target point. The orbit circles around where it
   was spawned (orbit_nodes_c) and shares the body's anim and partner; the body then waits for the
   end of its animation (pose_update_if_active_c). */
void focus_follow_spawn_orbit_child_c(struct Actor *self)
{
    struct Actor *orbit;
    s32 i;

    if (self->sprite->flags.bits.animDone)
    {
        play_sound(0x8B, -1);
        play_sound(0x8C, -1);
        sprite_set_action(self, 0xE, 0, 0);
        effect_spawn_at(0x28AD, BASE_PX(self), self);
        orbit = obj_spawn(self->part, 0x403C, self->baseX / 0x100 - 0x32, self->baseY / 0x100,
                          self->baseZ / 0x100, 1, 1);
        self->child = orbit;
        orbit->work.circle.radius = 0;
        orbit->node = draw_node_take();
        orbit->node->sprite = orbit->sprite;
        orbit->node->chain = ACTOR_NODE(orbit);
        orbit->attack = self->attack;
        orbit->target = self->target;
        orbit->targetX = orbit->posX;
        orbit->targetY = orbit->posY;
        orbit->u.dx = 0;
        for (i = 0; i < 8; i++)
            push_sprite_node(orbit);
        orbit->state = orbit_nodes_c;
        self->state = pose_update_if_active_c;
    }
}

// Advances the body's orbit and places its nodes on a ring around the centre, spaced 0x60/9 apart.
// A node that falls to 0x4000 or lower ends the chain and releases the rest. Then the partner, or the
// active candidate, links to the body when it sits on the ring's band and the body releases once the
// radius passes 0xC7.
void orbit_nodes_c(struct Actor *self)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *partner;
    struct ActorPart *cand;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;

    self->u.dx += 0x19;
    self->work.circle.radius += self->u.dx;
    radius = self->work.circle.radius / 0x100;
    node = ACTOR_NODE(self);
    prev = node;
    i = 0;
    while (node != NULL)
    {
        angle = orbit_node_angle(i, 9);
        node->x = self->targetX + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = self->targetY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y > 0x8C00)
        {
            node->flags.bits.hidden = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = NULL;
            while (node != NULL)
            {
                node = sprite_node_release(node);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = self->target;
    dxp = (partner->baseX - self->targetX) / 0x100;
    dyp = (partner->baseY - self->targetY) / 0x100;
    dist = SQRT(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF &&
        !partner->mode.bits.hurt)
    {
        partner_link_update(self, partner, 0xFF);
    }
    cand = other_active_hero(partner->part);
    if (cand != NULL)
    {
        partner = &cand->body;
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF &&
            (partner->mode.bits.side == SIDE_HERO && !partner->mode.bits.hurt))
        {
            partner_link_update(self, partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        obj_release(self);
    }
}

/* Once the sprite's animation has finished, the hero body arrives (actor_end_attack). */
void pose_update_if_active_c(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        actor_end_attack(self);
    }
}

/* Step handler: switch the hero to set_anim_0c, which plays the animation
 * for this state. Returns 1 so the step runs once. */
u32 enter_set_anim_0c(struct Actor *self)
{
    self->state = set_anim_0c;
    return 1;
}

/* Plays sprite action 0xC on the hero body, then hands it to anim_0d_fx_then_spawn_c. */
void set_anim_0c(struct Actor *self)
{
    sprite_set_action(self, 0xC, 0, 0);
    self->state = anim_0d_fx_then_spawn_c;
}

/* Once the sprite's animation has ended, plays action 0xD, spawns effect 0x2811 at the body's target
 * position, silences slot 0x10C, and moves on to focus_follow_spawn_orbit_child_c. */
void anim_0d_fx_then_spawn_c(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 0xD, 0, 0);
        effect_spawn_at(0x2811, BASE_PX(self), self);
        play_sound(0x10C, -1);
        self->state = focus_follow_spawn_orbit_child_c;
    }
}

// Moves the body from 0x50 px left of its center toward its partner's target, 0x80 further
// each frame (set_velocity_2d gives the offset in quarter units and the distance). On arrival it
// plays sound 0xD5 and action 3, snaps 0x50 px right of the partner's target and goes on to
// start_parts_after_32.
void focus_follow_step_toward_partner(struct Actor *self)
{
    s16 offset[2];
    s16 *offsetY;
    struct Actor *target;
    s32 startX;
    s32 dist;

    self->timer += 1;
    offsetY = &offset[1];
    target = self->target;
    startX = self->targetX - 0x5000;
    dist = set_velocity_2d(&offset[0], offsetY, target->baseX - startX, target->baseY - self->targetY,
                           self->timer << 7);
    self->posX = self->targetX + (offset[0] << 2);
    self->posY = self->targetY + (*offsetY << 2);
    if ((self->timer << 7) >= dist)
    {
        play_sound(0xD5, -1);
        sprite_set_action(self, 3, 0, 0);
        self->timer = 0;
        target = self->target;
        self->posX = target->baseX + 0x5000;
        self->posY = target->baseY;
        self->state = start_parts_after_32;
    }
}

/* After 32 steps, starts every part of the hero chain from the lead body's animation
 * and flags, then moves the lead body on to drop_to_focus. */
void start_parts_after_32(struct Actor *self)
{
    struct ActorPart *entry;
    struct Actor *part;

    if (++self->timer > 0x1F)
    {
        sprite_set_action(self, 5, 0, 0);
        play_sound(0x11A, -1);
        entry = self->part->link;
        while (1)
        {
            part = &entry->body;
            find_frame_entry(part, 0);
            part->target = self->target;
            part->touchFlags.bits.hitMario = 0;
            part->touchFlags.bits.hitLuigi = 0;
            pass_hit_flags(part, self);
            part->attack = self->attack;
            part->part->attackFlags.bits.attack = self->part->attackFlags.bits.attack;
            part->work.vars[0] = self->work.vars[0];
            part->work.vars[1] = self->work.vars[1];
            part->work.vars[2] = self->work.vars[2];
            contact_list_add_enemy(part);
            part->handlers[1] = lookup_part_or_wait;
            part->handlers[2] = NULL;
            if (entry == self->part)
                break;
            entry = entry->link;
        }
        self->timer = 0;
        self->state = drop_to_focus;
    }
}

/* Flies the body left (0x2CC a frame) with effect 0xD1D every 6 frames. Once its sprite is past the screen's
 * left edge (x < -0x30) it jumps to 0x120 right of the focus object at y data->homeY and lets go of all its
 * parts (off the update list, mode bit 6, partner and anim cleared). When it is back at data->homeX it stops
 * there, stops sound 0x11A and ends (state NULL). */
void drop_to_focus(struct Actor *self)
{
    struct ActorPart *node;
    struct Actor *part;
    s32 stopX;
    s32 clear;

    self->posX -= 0x2CC;
    self->timer += 1;
    if (self->timer > 5)
    {
        self->timer = 0;
        effect_spawn_at(0xD1D, BASE_PX(self), self);
    }
    if (self->sprite->x < -0x30)
    {
        self->posX = (battle_map_camera_x(gWorld->battleMap) << 8) + (0x120 << 8);
        self->posY = self->part->homeY;
        /* the parts form a ring that ends at the self's own record */
        node = self->part->link;
        clear = ~0x40;
        for (;;)
        {
            part = &node->body;
            contact_list_remove(part);

            part->mode.bits.noContact = 0;
            part->target = 0;
            part->attack = 0;
            if (node == self->part)
            {
                break;
            }
            node = node->link;
        }
    }
    if (self->baseX >= self->part->homeX)
    {
        stopX = self->part->homeX;
        if (stopX >= self->posX)
        {
            self->posX = stopX;
            sprite_set_action(self, -1, 0, 0);
            sound_stop_song(0x11A);
            self->state = NULL;
        }
    }
}

/* Loads picture gPictureOffsets[picture] (the next one when gSys.gbPlayer is set) as a 16-colour palette
 * into OBJ palette (first palette of entry `entry`'s part) + entry, and marks that palette dirty
 * in gSys.objPalDirty. */
void load_obj_palette_picture(s32 entry, s32 picture)
{
    s32 paletteMask;
    s32 palette;

    paletteMask = gWorld->slots[entry]->body.sprite->palMask; /* bit n set: OBJ palette n is the sprite's */
    palette = 0;
    while (((paletteMask >> palette) & 1) == 0)
        palette++;
    palette += entry;
    MEM_COPY(picture_entry(gPictureOffsets[gSys.gbPlayer != 0 ? picture + 1 : picture]), OBJ_PALETTE(palette),
             0x20);
    gSys.objPalDirty |= 1 << palette;
}

/* approach_partner stops this far to the right of its partner's target. */
#define PARTNER_SIDE_OFFSET 0x5000
#define SE_PARTNER_ARRIVE 0xD5

/* State: walks the body from its start (centerX, centerY) in a straight line, 0x200 position units
 * further each frame, to the spot PARTNER_SIDE_OFFSET right of its partner's target. On arrival it
 * plays the arrival sound, switches to action 3, snaps there and goes on to start_parts_after_16. */
void approach_partner(struct Actor *self)
{
    s16 offset[2];
    s16 *offsetY;
    struct Actor *target;
    s32 fromX;
    s32 distance;

    self->timer += 1;
    offsetY = &offset[1];
    target = self->target;
    fromX = self->targetX - PARTNER_SIDE_OFFSET;
    /* set_velocity_2d works in quarter units: offset and distance are 1/4 of the real ones */
    distance = set_velocity_2d(&offset[0], offsetY, target->baseX - fromX, target->baseY - self->targetY,
                               self->timer << 7);
    self->posX = self->targetX + (offset[0] << 2);
    self->posY = self->targetY + (*offsetY << 2);
    if ((self->timer << 7) >= distance)
    {
        play_sound(SE_PARTNER_ARRIVE, -1);
        sprite_set_action(self, 3, 0, 0);
        self->timer = 0;
        target = self->target;
        self->posX = target->baseX + PARTNER_SIDE_OFFSET;
        self->posY = target->baseY;
        self->state = start_parts_after_16;
    }
}

/* Called each step of a hero's drop. After 16 steps the drop is over: the action is set to 5, the 0x11A slot is
   cleared, and every hero in the chain (from data->first to data) takes over its body part from this body: the
   part copies the body's partner, flags, animation and timing, joins the object list, and runs the lookup on
   each step. Then the body moves on to drop_to_focus_b. */
void start_parts_after_16(struct Actor *self)
{
    struct ActorPart *hero;
    struct Actor *part;

    if (++self->timer > 0x0F)
    {
        sprite_set_action(self, 5, 0, 0);
        play_sound(0x11A, -1);
        hero = self->part->link;
        while (1)
        {
            part = &hero->body;
            find_frame_entry(part, 0);
            part->target = self->target;
            part->touchFlags.bits.hitMario = 0;
            part->touchFlags.bits.hitLuigi = 0;
            pass_hit_flags(part, self);
            part->attack = self->attack;
            part->part->attackFlags.bits.attack = self->part->attackFlags.bits.attack;
            part->work.vars[0] = self->work.vars[0];
            part->work.vars[1] = self->work.vars[1];
            part->work.vars[2] = self->work.vars[2];
            contact_list_add_enemy(part);
            part->handlers[1] = lookup_part_or_wait;
            part->handlers[2] = NULL;
            if (hero == self->part)
                break;
            hero = hero->link;
        }
        self->timer = 0;
        self->state = drop_to_focus_b;
    }
}

/* The same as drop_to_focus, for the second sequence: flies the body left (0x2CC a frame) with effect 0xD1D
 * every 6 frames; once its sprite is past the screen's left edge (x < -0x30) it jumps to 0x120 right of the
 * focus object at y data->homeY and lets go of all its parts. When it is back at data->homeX it stops there,
 * stops sound 0x11A and ends (state NULL). */
void drop_to_focus_b(struct Actor *self)
{
    struct ActorPart *node;
    struct Actor *part;
    s32 stopX;
    s32 clear;

    self->posX -= 0x2CC;
    self->timer += 1;
    if (self->timer > 5)
    {
        self->timer = 0;
        effect_spawn_at(0xD1D, BASE_PX(self), self);
    }
    if (self->sprite->x < -0x30)
    {
        self->posX = (battle_map_camera_x(gWorld->battleMap) << 8) + (0x120 << 8);
        self->posY = self->part->homeY;
        /* the parts form a ring that ends at the self's own record */
        node = self->part->link;
        clear = ~0x40;
        for (;;)
        {
            part = &node->body;
            contact_list_remove(part);

            part->mode.bits.noContact = 0;
            part->target = 0;
            part->attack = 0;
            if (node == self->part)
            {
                break;
            }
            node = node->link;
        }
    }
    if (self->baseX >= self->part->homeX)
    {
        stopX = self->part->homeX;
        if (stopX >= self->posX)
        {
            self->posX = stopX;
            sprite_set_action(self, -1, 0, 0);
            sound_stop_song(0x11A);
            self->state = NULL;
        }
    }
}

/*
 * Task started by begin_tile_update. While the owner has its trail object (owner->child),
 * redraws the background under the trail object and under each of its trail nodes as
 * sprites (place_layer_tile, two tiles each from tile 0x200). Once the trail is gone, it
 * restores OBJ palette 15 (saved in gWorkBuf->savedPalettes[15]) and the palette
 * owners begin_tile_update changed, frees the palettes place_layer_tile borrowed, and ends.
 */
void update_layer_tiles(struct LayerTileTask *task)
{
    struct Actor *owner = task->owner;
    struct TileNode *node;
    u32 tile;
    s32 i;

    if (owner->child != NULL)
    {
        layer_tile_find_free_palettes();
        tile = 0x200;
        /* the trail object itself starts like a node (its nodes, then its position) */
        for (node = (struct TileNode *)&owner->child->nodes; node != NULL; node = node->next)
        {
            place_layer_tile(node->x / 0x100, node->y / 0x100, node->z / 0x100, 0, tile);
            tile += 2;
        }
    }
    else
    {
        MEM_COPY(gWorkBuf->savedPalettes[15], OBJ_PALETTE(15), 0x20);
        gSys.objPalDirty |= 0x8000;
        gModelCtx->palSlots[15] = gModelCtx->palSlots[14];
        gModelCtx->palSlots[14] = gModelCtx->palSlots[13];
        for (i = 0; i < 15; i++)
        {
            if (gModelCtx->palSlots[i] == 0x1FFF)
            {
                gModelCtx->palSlots[i] = 0xFFFF;
            }
        }
        task->active = 0;
    }
}

typedef void (*BodyFunc)(struct Actor *);

/* Once the sprite's animation has ended: switches to action 0xB, spawns effect 0xD5F at the target and a
 * trail child up and to the left of it that gets the body's partner and 19 sprite parts and follows the
 * partner (trail_follow_partner). The body goes on to begin_tile_update, and sound 0x8C plays. */
void spawn_trail_part(struct Actor *self)
{
    struct Actor *trail;
    struct SpriteNode *node;
    s32 i;

    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 0xB, 0, 0);
        effect_spawn_at(0xD5F, BASE_PX(self), self);
        trail = obj_spawn(self->part, 0, self->baseX / 0x100 - 0x14, self->baseY / 0x100 - 8,
                          self->baseZ / 0x100, 1, 1);
        self->child = trail;
        trail->work.circle.radius = 0;
        trail->attack = self->attack;
        trail->target = self->target;
        trail->targetX = trail->posX;
        trail->targetY = trail->posY;
        trail->u.dx = 0;
        for (i = 0; i < 19; i++)
        {
            node = sprite_node_alloc(trail->baseX, trail->baseY, trail->baseZ);
            node->next = trail->nodes;
            trail->nodes = node;
        }
        trail->state = trail_follow_partner;
        self->state = begin_tile_update;
        play_sound(0x8C, -1); /* plays sound 0x8C */
    }
}

/* One frame of a trail's orbit around its start point: the radius (circle.radius, 8.8) grows by its speed
   (dx, +0x14 a frame), and the trail nodes are laid out on an ellipse around the start, trimmed
   where a node's y reaches 0x4000. The body links to its partner (or the partner's active candidate)
   when the radius reaches the partner's distance, and is released once the radius passes 0xC7. */
void trail_follow_partner(struct Actor *self)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *partner;
    struct ActorPart *cand;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;

    self->u.dx += 0x14;
    self->work.circle.radius += self->u.dx;
    radius = self->work.circle.radius / 0x100;
    node = ACTOR_NODE(self);
    prev = node;
    i = 0;
    while (node != NULL)
    {
        angle = DIV(i * 0x60, 0x14) + 0x50;
        node->x = self->targetX + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = self->targetY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y <= 0x4000)
        {
            prev->next = NULL;
            while (node != NULL)
            {
                node = sprite_node_release(node);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = self->target;
    dxp = (partner->baseX - self->targetX) / 0x100;
    dyp = (partner->baseY - self->targetY) / 0x100;
    dist = SQRT(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF &&
        !partner->mode.bits.hurt)
    {
        partner_link_update(self, partner, 0xFF);
    }
    cand = other_active_hero(partner->part);
    if (cand != NULL)
    {
        partner = &cand->body;
        dxp = (partner->baseX - self->targetX) / 0x100;
        dyp = (partner->baseY - self->targetY) / 0x100;
        dist = SQRT(dxp * dxp + dyp * (dyp << 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF &&
            !cand->body.mode.bits.hurt)
        {
            partner_link_update(self, partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        sound_stop_song(0x8C);
        obj_release(self);
    }
}

/* Starts the tile update: restores OBJ palette 15 from the copy saved in gWorkBuf->savedPalettes[15], saves
 * who uses OBJ palette 15 and marks it as used by all, starts update_layer_tiles to put them back when the
 * owner's trail ends, and moves the body on to update_pose_if_shown. */
void begin_tile_update(struct Actor *self)
{
    MEM_COPY(OBJ_PALETTE(15), gWorkBuf->savedPalettes[15], 0x20);
    gModelCtx->palSlots[14] = gModelCtx->palSlots[15];
    gModelCtx->palSlots[15] |= 0xFFFF;
    draw_task_add(update_layer_tiles, self);
    self->state = update_pose_if_shown;
}

/* Saves the hero's current state as its sub-state, then looks up the part. If nothing is found, the hero waits in
   run_sub_state, which keeps running the saved sub-state until the state changes. Returns the lookup result. */
s32 lookup_part_or_wait(struct Actor *body, struct Actor *partner, s32 kind)
{
    u32 found;

    body->savedState = body->state;
    found = enemy_hit_by_jump(body, partner, kind);
    if (found == 0)
        body->state = run_sub_state;
    return found;
}

/* Step that moves the hero body on to start_anim6_then_effect (sprite action 6, then its effect). Returns
 * 1 (step done). */
u32 hero_step_start_anim6(struct Actor *self)
{
    self->state = start_anim6_then_effect;
    return 1;
}

/* Hero step: switches the body to start_approach_anim2, which starts the approach animation (action 2) and
 * then hands over to approach_partner; returns 1 (step done). */
u32 hero_step_start_approach(struct Actor *self)
{
    self->state = start_approach_anim2;
    return 1;
}

/* Entry step: moves the hero into reset_anim2_then_9c85, which plays sprite action 2 and resets the
 * counter. */
u32 hero_step_reset_anim2(struct Actor *self)
{
    self->state = reset_anim2_then_9c85;
    return 1;
}

/* Hero step: once the hero's sprite has finished its animation, the hero arrives. */
void update_pose_if_shown(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
        actor_end_attack(self);
}

/* Plays sprite action 6 on the body, then waits in effect_0d26_then_wait until the sprite is shown and
 * spawns effect 0xD26. */
void start_anim6_then_effect(struct Actor *self)
{
    sprite_set_action(self, 6, 0, 0);
    self->state = effect_0d26_then_wait;
}

/* Starts approach_partner: plays action 2, resets the step counter and takes the body's current target
 * as the start of the walk. */
void start_approach_anim2(struct Actor *self)
{
    sprite_set_action(self, 2, 0, 0);
    self->timer = 0;
    self->targetX = self->baseX;
    self->targetY = self->baseY;
    self->state = approach_partner;
}

/* Runs the body's sub-state once a frame. When the body's state changes during that call, the new state
 * becomes the sub-state and this function stays as the state. When the sprite's anim runs out, plays action 5
 * and hands control to the sub-state. */
void run_sub_state(struct Actor *self)
{
    BodyFunc prevState = self->state;

    if (self->savedState != NULL)
        self->savedState(self);
    if (prevState != self->state)
    {
        self->savedState = self->state;
        self->state = run_sub_state;
    }
    if (self->sprite->anim == 0)
    {
        sprite_set_action(self, 5, 0, 0);
        self->state = self->savedState;
    }
}

/* Starts the approach animation (sprite action 2): the counter restarts, the start position is set
   to the target, and the state moves on to focus_follow_step_toward_partner. Same as start_approach_anim2. */
void reset_anim2_then_9c85(struct Actor *self)
{
    sprite_set_action(self, 2, 0, 0);
    self->timer = 0;
    self->targetX = self->baseX;
    self->targetY = self->baseY;
    self->state = focus_follow_step_toward_partner;
}

/* Once the sprite's animation has ended: plays action 7, spawns effect 0xD26 at the body's target position
 * and waits in anim8_when_shown. */
void effect_0d26_then_wait(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 7, 0, 0);
        effect_spawn_at(0xD26, BASE_PX(self), self);
        self->state = anim8_when_shown;
    }
}

/* Waits until the body's sprite shows its pose, then plays action 8 and moves on to anim9_when_shown. */
void anim8_when_shown(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 8, 0, 0);
        self->state = anim9_when_shown;
    }
}

/* Once the sprite's animation has ended: plays action 9 and waits in anim10_when_shown. */
void anim9_when_shown(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 9, 0, 0);
        self->state = anim10_when_shown;
    }
}

/* Once the sprite's animation has ended, plays action 0xA of the launch sequence (after anim9_when_shown) and
 * hands over to spawn_trail_part. */
void anim10_when_shown(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 0xA, 0, 0);
        self->state = spawn_trail_part;
    }
}
