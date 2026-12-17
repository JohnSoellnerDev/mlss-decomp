/* Side-walk actors: walks by side, the pair motion and partner pose, fall and launch steps, and
 * drifts off the left edge. */

#include "global.h"
#include "struct/actor.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/flags79_bits.h"
#include "struct/actor_world.h"
#include "struct/flags77_bits.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "struct/actor_flag_bits.h"
#include "ram_routines.h"
#include "actor/actor_motion.h"
#include "actor/side_walk.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "structs.h"

extern struct World *gWorld;

/* pose->flags: the current animation has finished */
#define POSE_ANIM_DONE 8


u32 mt19937_next(void);


/* Counts the timer down once per finished animation. When it runs out: stops the sound started in
   obj_side_action_timer (0x7C), then either turns to the other side (paramA4 set: action 9, or 0xF
   on side 1, then obj_flip_side_walk) or winds up the attack (action 0x1E / 0x1F, three more
   animations, then actor_spawn_effect_set_cmd). paramA8 is the side the actor is on. */
void actor_wait_then_side_action(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            sound_stop_song(0x7C);
            if (obj->paramA4 != 0)
            {
                if (obj->paramA8 == 0)
                {
                    sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
                }
                else
                {
                    sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
                }
                obj->state = (void (*)(struct Actor *))obj_flip_side_walk;
            }
            else
            {
                if (obj->paramA8 == 0)
                {
                    sprite_set_action((struct SpriteObj *)obj, 0x1E, 0, 0);
                }
                else
                {
                    sprite_set_action((struct SpriteObj *)obj, 0x1F, 0, 0);
                }
                obj->timer = 3;
                obj->state = (void (*)(struct Actor *))actor_spawn_effect_set_cmd;
            }
        }
    }
}

// Counts the timer down once per finished animation. When it runs out: plays sound slot 0x44,
// clears param9C, starts the side's attack action (0xA / effect 0x163A, or 0x10 / effect 0x16BC
// when paramA8 is set), installs the link/contact handlers, passes paramA0 on as the pose
// command and hands over to obj_start_effect_by_side.
void actor_spawn_effect_set_cmd(struct Actor *obj)
{
    u32 effectId;

    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            set_slot_value(0x44, -1);
            obj->param9C = 0;
            if (obj->paramA8 == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
                effectId = 0x163A;
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
                effectId = 0x16BC;
            }
            gEffectFollower = effect_from_table_obj(obj, effectId);
            obj->flags77.bits.unk77_6 = 1;
            obj->handler58 = (void (*)(struct Actor *))actor_set_speed_link;
            obj->handler5C = (void (*)(struct Actor *))actor_link_contact_partner;
            obj->sprite->animSpeed = obj->paramA0;
            obj->state = (void (*)(struct Actor *))obj_start_effect_by_side;
        }
    }
}

#define HERO_MODE_OFFSET 0x7E
struct HeroModeBits
{
    u8 low : 1;
    u8 mode : 2;
    u8 high : 5;
};
#define HERO_MODE_ON_FIELD 1 /* standing in battle, can be targeted */

#define EFFECT_SHOT_FIRE 0x1DF0
#define SPRITE_WAVE_SHOT 0x4101
#define SLOT_SHOT_FIRED 0x12B

/*
 * Once the wind-up animation ends: if either hero is on the field, fire a wavy shot at them
 * (it picks its target in actor_random_partner_link) and count it off in
 * actor_countdown_then_timer; with no hero left to hit, go idle.
 */
void actor_spawn_lift_child(struct Actor *obj)
{
    struct ActorWorld *world;
    u8 *heroA;
    u8 *heroB;
    struct Actor *shot;
    void (*next)(struct Actor *);

    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        world = (struct ActorWorld *)gWorld;
        heroA = world->partners[HERO_SLOT_A];
        heroB = world->partners[HERO_SLOT_B];
        if (!(((struct HeroModeBits *)(heroB + HERO_MODE_OFFSET))->mode == HERO_MODE_ON_FIELD
              || ((struct HeroModeBits *)(heroA + HERO_MODE_OFFSET))->mode == HERO_MODE_ON_FIELD))
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
            next = NULL;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0x16, 0, 0);
            effect_spawn_at(EFFECT_SHOT_FIRE, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
            /* the shot leaves from the actor's mouth, facing the way the pose faces */
            shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, SPRITE_WAVE_SHOT, obj->baseX / 256 - 26, obj->baseY / 256 + 2,
                             obj->baseZ / 256 + 11, ((u32)obj->sprite->mirror << 25) >> 31, 1);
            obj->child = shot;
            ((struct Flags78Bits *)&shot->flags78)->kind = 2;
            shot->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
            shot->flags77.bits.unk77_5 = 0;
            shot->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            shot->anim = (const u8 *)(s32)obj->anim;
            shot->owner = obj->owner;
            shot->drawGroup = obj->drawGroup;
            obj_list_push_default((struct SpriteObj *)shot);
            shot->handler58 = (void (*)(struct Actor *))actor_link_and_release;        /* on hit */
            shot->handler60 = (void (*)(struct Actor *))actor_vanish_if_slot_missing;
            shot->state = (void (*)(struct Actor *))actor_random_partner_link;
            shot->param9C = obj->paramA0; /* the shot's speed */
            sprite_set_action((struct SpriteObj *)shot, 1, 0, 0);
            shot->dh = 0;
            set_slot_value(SLOT_SHOT_FIRED, -1);
            next = actor_countdown_then_timer;
        }
        obj->state = (void (*)(struct Actor *))next;
    }
}

/* Picks one of the two heroes at random (coin 0: hero A, else hero B) to link this
 * object to, retrying until the chosen hero or the other one is on the field. If
 * neither hero is on the field the object releases itself. The object then targets
 * that hero's part and starts actor_linear_wave_step. */
void actor_random_partner_link(struct Actor *obj)
{
    s32 anyOnField;
    s32 pick;
    struct HeroModeBits *modeA;
    u8 *heroA;
    u8 *heroB;
    struct Actor *baseA;
    struct Actor *baseB;

    heroA = (u8 *)gWorld->slots[HERO_SLOT_A];
    baseA = (struct Actor *)(heroA + 8);
    heroB = (u8 *)gWorld->slots[HERO_SLOT_B];
    baseB = (struct Actor *)(heroB + 8);
    anyOnField = 0;
    modeA = (struct HeroModeBits *)(heroA + HERO_MODE_OFFSET);
    do
    {
        pick = mt19937_next() & 1;
        if (pick == 0)
        {
            if (modeA->mode == HERO_MODE_ON_FIELD)
                anyOnField = 1;
        }
        else
        {
            if (((struct HeroModeBits *)((u8 *)baseB + 0x76))->mode == HERO_MODE_ON_FIELD)
                anyOnField = 1;
        }
        if (((struct HeroModeBits *)((u8 *)baseB + 0x76))->mode != HERO_MODE_ON_FIELD
            && modeA->mode != HERO_MODE_ON_FIELD)
        {
            obj_release((struct PoolObj *)obj);
            return;
        }
    } while (anyOnField == 0);
    if (pick == 0)
    {
        obj->targetX = baseA->part->targetX - obj->baseX;
        obj->targetY = baseA->part->targetY - obj->baseY;
    }
    else
    {
        obj->targetX = baseB->part->targetX - obj->baseX;
        obj->targetY = baseB->part->targetY - obj->baseY;
    }
    obj->dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->targetZ = obj->baseZ;
    obj->paramA0 = 0;
    obj->state = (void (*)(struct Actor *))actor_linear_wave_step;
}

/* Per-frame step of the wave shot: moves left by its speed (param9C) along the line from its
 * start (dx, dy, in pixels) towards the target (slope targetY / targetX), bobs its height
 * around targetH by sine(paramA0) / 8 with a random phase step of 0..7, switches to action 0
 * once its first animation ends (dh marks that), and is released 32 pixels past the left edge. */
void actor_linear_wave_step(struct Actor *obj)
{
    s32 travelX;
    s32 offsetY;
    s32 sine;
    u16 switched;
    s32 *baseH;
    s32 *phase;

    obj->posX = obj->posX - obj->param9C;
    travelX = obj->posX - (obj->dx << 8);
    offsetY = (travelX * obj->targetY) / obj->targetX;
    obj->posY = offsetY + (obj->dy << 8);
    baseH = &obj->targetZ;
    sine = gSineTable[(u8)obj->paramA0];
    phase = &obj->paramA0;
    if (sine < 0)
    {
        sine += 0x3F;
    }
    obj->posZ = *baseH + ((sine >> 6) << 3);
    *phase += mt19937_next() & 7;
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        switched = obj->dh;
        if (obj->dh == 0)
        {
            obj->dh = switched + 1;
            sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        }
    }
    if (obj->posX / 0x100 <= -0x20)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Looks up the object against its partner. If there is no match, the object vanishes: effect 0x1DF8 is
 * spawned at its base point, the object is released and 0 is returned. Otherwise the lookup result
 * is returned. */
u32 actor_vanish_if_slot_missing(struct Actor *obj, u32 slot)
{
    u32 status = lookup_slot(obj, slot);
    if (status == 0)
    {
        effect_spawn_at(0x1DF8, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj_release((struct PoolObj *)obj);
        return 0;
    }
    return status;
}

/* Spawns effect 0x1E01 at the actor's base position, links it to the other entry
   (with link byte 0xFF), then releases the actor. Returns 0. */
u32 actor_link_and_release(struct Actor *obj, struct PartnerObj *other)
{
    effect_spawn_at(0x1E01, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    partner_link_update((struct PartnerObj *)obj, other, 0xFF);
    obj_release((struct PoolObj *)obj);
    return 0;
}

/* When the pose reports flag 8: sprite action 0, then one count down of param9C. While counts
   are left it waits paramA4 frames in obj_timer_action15; when none are left the object's
   state is cleared, which ends its sequence. */
void actor_countdown_then_timer(struct Actor *obj)
{
    void (*nextState)(struct Actor *);

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->param9C--;
        if (obj->param9C <= 0)
        {
            nextState = 0;
        }
        else
        {
            obj->timer = obj->paramA4;
            nextState = obj_timer_action15;
        }
        obj->state = (void (*)(struct Actor *))nextState;
    }
}

/* Returns query_contact's result if there was contact. Otherwise `other` reacts to the party
   partner picked by obj->paramA8 (gWorld->partners[2], or [1]): action 0x11 when `other` has a
   part slot, else 0x10. Returns 0. */
u32 actor_link_contact_partner(struct Actor *obj, struct Actor *other, u32 arg)
{
    u8 *entry;
    struct Actor *partner;
    u32 result;

    result = query_contact(obj, other, arg);
    if (result != 0)
    {
        return result;
    }
    if (obj->paramA8 == 0)
    {
        entry = (u8 *)gWorld->slots[2];
    }
    else
    {
        entry = (u8 *)gWorld->slots[1];
    }
    partner = (struct Actor *)(entry + 8);
    resolve_contact_action((struct PartnerObj *)other, (struct PartnerObj *)partner, partner->posX / 0x100, partner->posZ / 0x100,
                           other->part->slot != -1 ? 0x11 : 0x10);
    return 0;
}

/* Links the object to the partner it was handed (partner_link_update with mode 0xFF, no effect)
   and sets param9C; returns 0. */
u32 actor_set_speed_link(struct Actor *obj, struct PartnerObj *other)
{
    obj->param9C = 1;
    partner_link_update((struct PartnerObj *)obj, other, 0xFF);
    return 0;
}

// Starts the effect for the object's side (paramA8): side 0 plays action 0xC with effect
// 0x1660, the other side plays action 0x12 with effect 0x16E2. The effect's object is kept
// in gEffectFollower; the object then uses the speed and contact handlers and waits to stop.
void obj_start_effect_by_side(struct Actor *obj)
{
    u32 effectId;

    if (obj->sprite->flags.byte & 8)
    {
        obj->sprite->animSpeed = 0x10;
        if (obj->paramA8 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
            effectId = 0x1660;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0x12, 0, 0);
            effectId = 0x16E2;
        }
        gEffectFollower = effect_from_table_obj(obj, effectId);
        obj->handler58 = (void (*)(struct Actor *))actor_set_speed_link;
        obj->handler5C = (void (*)(struct Actor *))actor_link_contact_partner;
        obj->state = (void (*)(struct Actor *))obj_stop_clear_state;
    }
}

/*
 * When the pose flag 8 is set, flips the object to its other side (paramA8 toggles between 0 and
 * 1), clears its walk offsets (param9C, paramA4), plays the walk for that side (action 7 or 0xD),
 * and waits in obj_side_action_timer.
 */
void obj_flip_side_walk(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->paramA8 = (obj->paramA8 + 1) & 1;
        obj->param9C = 0;
        obj->paramA4 = 0;
        if (obj->paramA8 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        }
        obj->state = (void (*)(struct Actor *))obj_side_action_timer;
    }
}

/* Once the pose flag 8 is set: plays action 8 (paramA8 == 0) or 0xE, loads the wait timer from
 * param9C, sets slot 0x7C and moves on to actor_wait_then_side_action. */
void obj_side_action_timer(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        if (obj->paramA8 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
        }
        obj->timer = obj->param9C;
        set_slot_value(0x7C, -1);
        obj->state = (void (*)(struct Actor *))actor_wait_then_side_action;
    }
}

/* When param9C is still 0, picks a random count from 0 to 4 for it, sets paramA0 to 0x100 and keeps the
   old count (0) in paramA4. Then the actor moves on to obj_place_sprite_at_base. */
u32 obj_pick_random_count(struct Actor *obj)
{
    s32 prevCount = obj->param9C;

    if (obj->param9C == 0)
    {
        obj->param9C = mt19937_next() % 5;
        obj->paramA0 = 0x100;
        obj->paramA4 = prevCount;
    }
    obj->state = (void (*)(struct Actor *))obj_place_sprite_at_base;
    return 1;
}

/* Starts the walk on side 1 (paramA8 = 1). When the count and both of its position counters are still
   clear, it first seeds them (param9C = 8, paramA0 = 0x10), then hands over to obj_walk_by_side. */
u32 obj_start_count_side1(struct Actor *obj)
{
    if (obj->param9C == 0 && obj->paramA0 == 0 && obj->paramA4 == 0)
    {
        obj->param9C = 8;
        obj->paramA0 = 0x10;
        obj->paramA4 = 0;
    }
    obj->paramA8 = 1;
    obj->state = (void (*)(struct Actor *))obj_walk_by_side;
    return 1;
}

/* Starts the walk on side 0 (paramA8 = 0). If no walk is running (param9C, paramA0 and paramA4 are all
   0), it sets up a new count of 8 steps; then the object goes to obj_walk_by_side. Returns 1. */
u32 obj_start_count_side0(struct Actor *obj)
{
    if (obj->param9C == 0 && obj->paramA0 == 0 && obj->paramA4 == 0)
    {
        obj->param9C = 8;
        obj->paramA0 = 0x10;
        obj->paramA4 = 0;
    }
    obj->paramA8 = 0;
    obj->state = (void (*)(struct Actor *))obj_walk_by_side;
    return 1;
}

/* Counts obj->timer down one frame. When it runs out, obj plays action 0x15 and goes on to
 * actor_spawn_lift_child. */
void obj_timer_action15(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x15, 0, 0);
        obj->state = (void (*)(struct Actor *))actor_spawn_lift_child;
    }
}

/* Plays sprite action 0x14, spawns effect 0x1DE6 at the object's base position (8.8 fixed point, so the
 * whole-unit coordinates are /0x100), and moves on to obj_pose_action15. */
void obj_place_sprite_at_base(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0x14, 0, 0);
    effect_spawn_at(0x1DE6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj->state = (void (*)(struct Actor *))obj_pose_action15;
}

/* Once the pose's flag 8 is set, stops the object: sprite action 0, pose command 0x10, and no state handler. */
void obj_stop_clear_state(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = 0;
    }
}

/* Starts the walk for the object's current side (paramA8: 0 plays action 7, 1 plays action 0xD),
 * then waits in obj_side_action_timer for the pose to finish. */
void obj_walk_by_side(struct Actor *obj)
{
    if (obj->paramA8 == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
    }
    obj->state = (void (*)(struct Actor *))obj_side_action_timer;
}

/* When the pose's flag bit 3 is set, switches the sprite to action 0x15 and starts actor_spawn_lift_child. */
void obj_pose_action15(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x15, 0, 0);
        obj->state = (void (*)(struct Actor *))actor_spawn_lift_child;
    }
}

/*
 * State: falls, with targetX as the height's speed and targetH as gravity. On landing plays
 * action 3 and moves (speed 0x200, at base height) to (0x78, 0x6C) px with dx = 1 when either
 * hero's part has a slot (>= 0), else to (0x58, 0x6C) with dx = 0. Plays sound 0x81 and goes on
 * to obj_index_zero_action4_exit.
 */
void obj_fall_and_launch(struct Actor *obj)
{
    struct Actor *heroA;
    struct ActorPart *heroBPart;

    obj->posZ += obj->targetX;
    obj->targetX -= obj->targetZ;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        heroA = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_A] + 8);
        heroBPart = *(struct ActorPart **)((u8 *)gWorld->slots[HERO_SLOT_B] + 0x30);
        if (heroBPart->slot >= 0 || heroA->part->slot >= 0)
        {
            obj->dx = 1;
            obj->targetX = 0x7800;
            obj->targetY = 0x6C00;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x200;
            ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
        }
        else
        {
            obj->dx = 0;
            obj->targetX = 0x5800;
            obj->targetY = 0x6C00;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x200;
            ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
        }
        obj->state = (void (*)(struct Actor *))obj_index_zero_action4_exit;
        set_slot_value(0x81, -1);
    }
}

/*
 * Once the pose's flags bit 3 is set, counts timer down; at 0 plays action 5 and sound 0xD2,
 * sets handler68 to on_arrive and handler58 to obj_lookup_part_to_drift, clears mode bits 5-6,
 * pushes the object on the default list and starts the swing of obj_wave_drift: the x radius
 * (targetX) is the distance from baseX to the centre (80 px when dx is set, else 48 px), the
 * y radius (targetY) 18, phase 0, first effect in 10 frames.
 */
void obj_timer_exit_left(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        u16 *timer;
        s32 left;

        left = --obj->timer << 16;
        timer = &obj->timer;
        if (left <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            set_slot_value(0xD2, -1);
            obj->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            obj->flags77.bits.unk77_6 = 0;
            obj->flags77.bits.unk77_5 = 0;
            obj_list_push_default((struct SpriteObj *)obj);
            obj->handler58 = (void (*)(struct Actor *))obj_lookup_part_to_drift;
            if (obj->dx != 0)
            {
                obj->targetX = (obj->baseX - 0x5000) / 0x100;
            }
            else
            {
                obj->targetX = (obj->baseX - 0x3000) / 0x100;
            }
            obj->targetY = 18;
            obj->targetZ = 0;
            *timer = 10;
            obj->state = (void (*)(struct Actor *))obj_wave_drift;
        }
    }
}

/*
 * Swings the object around a centre on an ellipse: x = centre + cos * targetX,
 * y = 108 px + sin * targetY (sine table 1.0 = 0x1000, positions 8.8 fixed point),
 * the low byte of phase being the angle; the centre is x 80 px when dx is set, else
 * 48 px. Every 10 frames spawns effect 0x20F5 (phase past 0x80) or 0x20EC at the base.
 * phase grows by paramA4 per frame; once |phase| passes paramA0 * 256 the object
 * stops at x 120 px (dx set) or 88 px, y 108 px, and waits 45 frames in
 * obj_timer_clear_slot_action6_alt.
 */
void obj_wave_drift(struct Actor *obj)
{
    s32 remaining;
    s32 limit;

    remaining = --obj->timer << 16;
    if (remaining <= 0)
    {
        if (obj->targetZ > 0x80)
        {
            effect_spawn_at(0x20F5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        else
        {
            effect_spawn_at(0x20EC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->timer = 10;
    }

    if (obj->dx != 0)
    {
        obj->posX = (gCosineTable[*(u8 *)&obj->targetZ] / 0x40) * obj->targetX + 0x5000;
    }
    else
    {
        obj->posX = (gCosineTable[*(u8 *)&obj->targetZ] / 0x40) * obj->targetX + 0x3000;
    }
    obj->posY = (gSineTable[*(u8 *)&obj->targetZ] / 0x40) * obj->targetY + 0x6C00;

    obj->targetZ += obj->paramA4;
    limit = obj->paramA0 << 8;
    if (obj->targetZ > limit || obj->targetZ < -limit)
    {
        if (obj->dx != 0)
        {
            obj->posX = 0x7800;
        }
        else
        {
            obj->posX = 0x5800;
        }
        obj->posY = 0x6C00;
        obj->timer = 0x2D;
        obj->state = (void (*)(struct Actor *))obj_timer_clear_slot_action6_alt;
    }
}

/* ActorPose.flags: the current animation has finished. */
#define POSE_FLAG_ANIM_DONE 0x08

/* ActorObj.flags: targetX/targetY/phase are absolute, not relative to the position
   (read and cleared by start_motion). */
#define ACTOR_FLAG_ABS_TARGET 0x20

/* A hero (Mario or Luigi): his actor starts 8 bytes in. */
struct Hero
{
    u8 filler0[0x08];
    struct Actor body;
};

/* Falls one frame (targetX is the height speed, phase the gravity). On landing: plays action 3,
   walks to x 0x8000 if either hero's part has a slot (dx 1) or else to 0x6800 (dx 0), at y 0x6C00,
   starts sound 0x81 and waits in side_walk_obj_index_zero_action4 for the walk to end. */
void obj_fall_and_launch_b(struct Actor *obj)
{
    u8 *flags;
    struct Actor *heroA;
    struct Actor *heroB;

    obj->posZ += obj->targetX;
    obj->targetX -= obj->targetZ;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        heroA = &gWorld->slots[HERO_SLOT_A]->body;
        heroB = &gWorld->slots[HERO_SLOT_B]->body;
        if (heroB->part->slot >= 0 || heroA->part->slot >= 0)
        {
            obj->dx = 1;
            obj->targetX = 0x8000;
            obj->targetY = 0x6C00;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x200;
            flags = &obj->flags;
            *flags |= ACTOR_FLAG_ABS_TARGET;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
        }
        else
        {
            obj->dx = 0;
            obj->targetX = 0x6800;
            obj->targetY = 0x6C00;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x200;
            flags = &obj->flags;
            *flags |= ACTOR_FLAG_ABS_TARGET;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
        }
        obj->state = (void (*)(struct Actor *))side_walk_obj_index_zero_action4;
        set_slot_value(0x81, -1);
    }
}

/*
 * Starts the object's first motion: it heads for a target chosen by param9C (Y) and dx (X), in absolute
 * coordinates, at speed paramA4. The timer is set to 10 and the state moves on to obj_timer_sprite_move_1.
 */
void obj_start_motion_timer(struct Actor *obj)
{
    obj->paramA8 = 0;
    if (obj->param9C != 0)
    {
        obj->targetY = 0x5A00;
    }
    else
    {
        obj->targetY = 0x7E00;
    }
    if (obj->dx != 0)
    {
        obj->targetX = 0x4800;
    }
    else
    {
        obj->targetX = 0x3000;
    }
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = obj->paramA4;
    {
        u8 *flags = &obj->flags;
        *flags |= ACTOR_FLAG_ABS_TARGET;
    }
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->timer = 10;
    obj->state = (void (*)(struct Actor *))obj_timer_sprite_move_1;
}

/* Second leg of the loop started by obj_start_motion_timer: leaves effect 0x2122 every 10 frames
 * and, once the current walk is done (index 0), walks (side 1) to x 40 px (dx set) or -8 px,
 * y 108 px, at paramA4 speed, then goes on with obj_timer_sprite_move_2. */
void obj_timer_sprite_move_1(struct Actor *obj)
{
    u16 *effectTimer = &obj->timer;
    u8 *flags;

    (*effectTimer)--;
    if ((s16)*effectTimer <= 0)
    {
        effect_spawn_at(0x2122, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        *effectTimer = 10;
    }
    if (obj->motionLeft == 0)
    {
        obj->paramA8 = 1;
        obj->targetY = 0x6C00;
        if (obj->dx != 0)
        {
            obj->targetX = 0x2800;
        }
        else
        {
            obj->targetX = -0x800;
        }
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = obj->paramA4;
        flags = &obj->flags;
        *flags |= ACTOR_FLAG_ABS_TARGET;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_timer_sprite_move_2;
    }
}

/* Third leg of the loop started by obj_start_motion_timer: leaves effect 0x2122 every 10 frames
 * and, once the current walk is done (index 0), walks (side 2) to x 72 px (dx set) or 48 px,
 * y 126 px (param9C set) or 90 px, at paramA4 speed, then goes on with obj_timer_sprite_move_3. */
void obj_timer_sprite_move_2(struct Actor *obj)
{
    u16 *effectTimer = &obj->timer;
    u8 *flags;

    (*effectTimer)--;
    if ((s16)*effectTimer <= 0)
    {
        effect_spawn_at(0x2122, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        *effectTimer = 10;
    }
    if (obj->motionLeft == 0)
    {
        obj->paramA8 = 2;
        if (obj->param9C != 0)
        {
            obj->targetY = 0x7E00;
        }
        else
        {
            obj->targetY = 0x5A00;
        }
        if (obj->dx != 0)
        {
            obj->targetX = 0x4800;
        }
        else
        {
            obj->targetX = 0x3000;
        }
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = obj->paramA4;
        flags = &obj->flags;
        *flags |= ACTOR_FLAG_ABS_TARGET;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_timer_sprite_move_3;
    }
}

/* Fourth leg of the loop started by obj_start_motion_timer: leaves effect 0x212B every 10 frames
 * and, once the current walk is done (index 0), walks (side 3) to x 128 px (dx set) or 104 px,
 * y 108 px, at paramA4 speed, then goes on with obj_timer_sprite_countdown. */
void obj_timer_sprite_move_3(struct Actor *obj)
{
    u16 *effectTimer = &obj->timer;
    u8 *flags;

    (*effectTimer)--;
    if ((s16)*effectTimer <= 0)
    {
        effect_spawn_at(0x212B, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        *effectTimer = 10;
    }
    if (obj->motionLeft == 0)
    {
        obj->paramA8 = 3;
        obj->targetY = 0x6C00;
        if (obj->dx != 0)
        {
            obj->targetX = 0x8000;
        }
        else
        {
            obj->targetX = 0x6800;
        }
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = obj->paramA4;
        flags = &obj->flags;
        *flags |= ACTOR_FLAG_ABS_TARGET;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_timer_sprite_countdown;
    }
}

/* Counts the object's timer down. Every time it reaches zero, spawns effect 0x212B and restarts it at 10 frames.
   The first object of its group (index 0) also counts paramA0 down, one run per pass, and once that runs out
   sets the timer to 0x2D and moves on to obj_timer_clear_slot_action6. */
void obj_timer_sprite_countdown(struct Actor *obj)
{
    u16 *timer = &obj->timer;

    (*timer)--;
    if ((s16)*timer <= 0)
    {
        effect_spawn_at(0x212B, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        *timer = 10;
    }
    if (obj->motionLeft == 0)
    {
        obj->paramA0--;
        if (obj->paramA0 > 0)
        {
            obj_start_motion_timer(obj);
        }
        else
        {
            obj->timer = 0x2D;
            obj->state = (void (*)(struct Actor *))obj_timer_clear_slot_action6;
        }
    }
}

/* Index-0 walker that has reached the end of its walk: stops the walk song, switches the sprite to
   action 4 and sets a 4-frame timer before moving on to obj_timer_action5_setup. */
void side_walk_obj_index_zero_action4(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->timer = 4;
        obj->state = (void (*)(struct Actor *))obj_timer_action5_setup;
    }
}

/* Links obj to arg with mode 0xFF, then hands obj over to obj_wave_drift. Always returns 0. */
u32 obj_lookup_part_to_drift(struct Actor *obj, struct PartnerObj *arg)
{
    partner_link_update((struct PartnerObj *)obj, arg, 0xFF);
    obj->state = (void (*)(struct Actor *))obj_wave_drift;
    return 0;
}

/* Counts the object's timer down one frame; when it runs out, stops song 0xD2, switches the sprite to
   action 6 and waits for the object's index to come up. */
void obj_timer_clear_slot_action6(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sound_stop_song(0xD2);
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Counts the object's timer down one frame; when it runs out, stops song 0xD2, switches the sprite to
   action 6 and waits for the object's index to come up. */
void obj_timer_clear_slot_action6_alt(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sound_stop_song(0xD2);
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Exit step for an object with index 0: stops song 0x81, starts sprite action 4, sets timer to 4 and
 * moves the object to obj_timer_exit_left. Does nothing when the index is not 0. */
void obj_index_zero_action4_exit(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->timer = 4;
        obj->state = (void (*)(struct Actor *))obj_timer_exit_left;
    }
}

/* On first use (paramA0 == 0) picks a random side in param9C, sets paramA0 to 2 and paramA4 to 0x280,
   then moves the object to obj_action2_then_fall_d70c. */
u32 obj_random_side_init_a(struct Actor *obj)
{
    if (obj->paramA0 == 0)
    {
        obj->param9C = mt19937_next() & 1;
        obj->paramA0 = 2;
        obj->paramA4 = 0x280;
    }
    obj->state = (void (*)(struct Actor *))obj_action2_then_fall_d70c;
    return 1;
}

/* On first use (paramA0 == 0) picks a random side (param9C) and sets the step count to 3 and
   the speed to 2; a left-side actor gets the negated speed. Then hands over to
   obj_action2_then_fall_d408. */
u32 obj_random_side_init_b(struct Actor *obj)
{
    if (obj->paramA0 == 0)
    {
        obj->param9C = mt19937_next() & 1;
        obj->paramA0 = 3;
        obj->paramA4 = 2;
    }
    if (obj->param9C != 0)
    {
        obj->paramA4 = -obj->paramA4;
    }
    obj->state = (void (*)(struct Actor *))obj_action2_then_fall_d408;
    return 1;
}

/* Once the pose's animation has finished, counts the timer down. At zero it plays sound 0xD2, plays
   action 5, clears mode bits 5 and 6, adds the object to the default list, sets its handlers
   (on_arrive, obj_lookup_part_pick_state) and moves to obj_start_motion_timer. */
void obj_timer_action5_setup(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            set_slot_value(0xD2, -1); /* plays sound 0xD2 */
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            obj->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            obj->flags77.bits.unk77_6 = 0;
            obj->flags77.bits.unk77_5 = 0;
            obj_list_push_default((struct SpriteObj *)obj);
            obj->handler58 = (void (*)(struct Actor *))obj_lookup_part_pick_state;
            obj->state = (void (*)(struct Actor *))obj_start_motion_timer;
        }
    }
}

/* Starts a fall: plays action 2, sets the fall speed (targetX) to 0x300 and gravity (phase) to 0x33,
   then hands the object to obj_fall_and_launch_b. */
void obj_action2_then_fall_d70c(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->targetX = 0x300;
    obj->targetZ = 0x33;
    obj->state = (void (*)(struct Actor *))obj_fall_and_launch_b;
}

/* Plays sprite action 2, sets the target x to 0x300 and the phase to 0x33 (the fall's
 * length), then moves on to obj_fall_and_launch. */
void obj_action2_then_fall_d408(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->targetX = 0x300;
    obj->targetZ = 0x33;
    obj->state = (void (*)(struct Actor *))obj_fall_and_launch;
}

/* Links the actor to the part found by the lookup (partner_link_update, mode 0xFF), then goes on
   to the move state for its side: sides 0 to 2 each have their own move state, any other side
   goes straight to the countdown. Always returns 0. */
u32 obj_lookup_part_pick_state(struct Actor *obj, struct PartnerObj *part)
{
    partner_link_update((struct PartnerObj *)obj, part, 0xFF);
    switch (obj->paramA8)
    {
    case 0:
        obj->state = (void (*)(struct Actor *))obj_timer_sprite_move_1;
        break;
    case 1:
        obj->state = (void (*)(struct Actor *))obj_timer_sprite_move_2;
        break;
    case 2:
        obj->state = (void (*)(struct Actor *))obj_timer_sprite_move_3;
        break;
    default:
        obj->state = (void (*)(struct Actor *))obj_timer_sprite_countdown;
        break;
    }
    return 0;
}

/* Starts the pair's motion: clears the effect slot gEffectFollower, copies byte74 from the owner to the object
   and its kind sprite, sets both to action 3, aims the object 0x1000 to the right of its base point, starts
   the motion at speed 0x100, and hands over to obj_wait_30_when_index_zero. */
void obj_init_pair_motion(struct Actor *obj)
{
    u8 *flags;

    gEffectFollower = 0;
    obj->drawGroup = (obj->owner)->drawGroup;
    (obj->child)->drawGroup = (obj->owner)->drawGroup;
    sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    sprite_set_action((struct SpriteObj *)obj->child, 3, 0, 0);
    obj->targetX = obj->baseX + 0x1000;
    obj->targetY = obj->baseY;
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = 0x100;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->state = (void (*)(struct Actor *))obj_wait_30_when_index_zero;
}

/* Counts the timer down. When it runs out, plays action 4 on the object and its child, sends the object
 * 0x6800 right of its owner's part target (absolute, at the owner's height) at speed 0x100, and waits in
 * obj_anim5_when_index_zero. */
void obj_timer_follow_owner(struct Actor *obj)
{
    u8 *flags;

    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 4, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + 0x6800;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x100;
        flags = &obj->flags;
        *flags |= ACTOR_FLAG_ABS_TARGET;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        set_slot_value(0x6C, -1);
        obj->state = (void (*)(struct Actor *))obj_anim5_when_index_zero;
    }
}

/* State: once the current animation has finished, counts the timer down; at zero both sprites take
   action 7, arriving calls on_arrive, effect 0x178E is spawned (gEffectFollower), and obj walks with
   actor_side_walk_steps to 0x18 pixels right of the owner's part's target at speed 0x199, then keeps
   the effect on itself (obj_effect_sync_bytes). */
void side_walk_obj_timer_spawn_effect(struct Actor *obj)
{
    u8 *mode;
    u8 *flags;

    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
            sprite_set_action((struct SpriteObj *)obj->child, 7, 0, 0);
            mode = &obj->flags77.byte;
            *mode |= 0x40;
            *mode |= 0x20;
            obj->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            gEffectFollower = effect_from_table_obj(obj, 0x178E);
            obj->handler58 = (void (*)(struct Actor *))actor_side_walk_steps;
            obj->paramA8 = 0;
            obj->targetX = (obj->owner)->part->targetX + 0x1800;
            obj->targetY = (obj->owner)->part->targetY;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x199;
            flags = &obj->flags;
            *flags |= ACTOR_FLAG_ABS_TARGET;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
            obj->state = (void (*)(struct Actor *))obj_effect_sync_bytes;
        }
    }
}

/* Copies obj's position onto the effect object in gEffectFollower, sets obj's byte75 to its owner's minus
 * 1 and its kind's byte75 to the owner's plus 5. For index 0 it resets both to the owner's value (kind:
 * plus 1) and switches to obj_setup_partner_pose. */
void obj_effect_sync_bytes(struct Actor *obj)
{
    struct Actor *effect = gEffectFollower;

    effect->posX = obj->posX;
    effect->posY = obj->posY;
    effect->posZ = obj->posZ;
    obj->drawDepth = (obj->owner)->drawDepth - 1;
    (obj->child)->drawDepth = (obj->owner)->drawDepth + 5;
    if (obj->motionLeft == 0)
    {
        obj->drawDepth = (obj->owner)->drawDepth;
        (obj->child)->drawDepth = (obj->owner)->drawDepth + 1;
        obj->state = (void (*)(struct Actor *))obj_setup_partner_pose;
    }
}

/*
 * State: on side 0, both sprites take action 9 and walk (speed 0x300) to the
 * part's target, then reset once the index is zero. Otherwise the owner runs
 * its handler and goes back to walking idle, and obj and its second sprite
 * (obj->kind) take the pose picked by paramA0 (zero or not), param9C (the
 * random 0/1 choice) and whether the owner's part has bits 0-1 of 0x11E set,
 * with effect 0x1F5B (paramA0 zero) or 0x1F74; then the owner is released.
 */
void obj_setup_partner_pose(struct Actor *obj)
{
    struct Actor *owner;
    u32 ownerFlagged;
    u8 *flags;

    if (obj->paramA8 == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 9, 0, 0);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        obj->motionSpeed = 0x300;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_reset_when_index_zero;
        return;
    }
    if ((void (*)(struct Actor *))(obj->owner)->handler68 != 0)
    {
        ((void (*)(struct Actor *))(obj->owner)->handler68)(obj->owner);
    }
    owner = obj->owner;
    owner->state = (void (*)(struct Actor *))actor_side_walk_idle;
    ownerFlagged = (owner->part->unk11E & 3) != 0;
    obj_detach_active(owner->sprite);
    if (obj->paramA0 == 0)
    {
        if (obj->param9C == 0)
        {
            if (ownerFlagged != 0)
            {
                sprite_set_action((struct SpriteObj *)obj->child, 0, 0x411F, 0);
                sprite_set_action((struct SpriteObj *)obj, 0, 0x411E, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj->child, 0, 0x4117, 0);
                sprite_set_action((struct SpriteObj *)obj, 0, 0x4116, 0);
            }
        }
        else
        {
            if (ownerFlagged != 0)
            {
                sprite_set_action((struct SpriteObj *)obj->child, 0, 0x4123, 0);
                sprite_set_action((struct SpriteObj *)obj, 0, 0x4122, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj->child, 0, 0x411B, 0);
                sprite_set_action((struct SpriteObj *)obj, 0, 0x411A, 0);
            }
        }
        effect_spawn_at(0x1F5B, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    }
    else
    {
        if (obj->param9C == 0)
        {
            if (ownerFlagged != 0)
            {
                sprite_set_action((struct SpriteObj *)obj->child, 0, 0x4121, 0);
                sprite_set_action((struct SpriteObj *)obj, 0, 0x4120, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj->child, 0, 0x4119, 0);
                sprite_set_action((struct SpriteObj *)obj, 0, 0x4118, 0);
            }
        }
        else
        {
            if (ownerFlagged != 0)
            {
                sprite_set_action((struct SpriteObj *)obj->child, 0, 0x4125, 0);
                sprite_set_action((struct SpriteObj *)obj, 0, 0x4124, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj->child, 0, 0x411D, 0);
                sprite_set_action((struct SpriteObj *)obj, 0, 0x411C, 0);
            }
        }
        effect_spawn_at(0x1F74, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    }
    set_slot_value(0xAE, -1);
    obj->state = (void (*)(struct Actor *))obj_owner_release_motion;
}

/* State after obj_setup_partner_pose: once the animation ends, releases the owner (stops its
   state and unlinks it), plays the release animation on both sprites (the pair picked by the
   random param9C), then switches them to action 9 and walks back to the part's target. */
void obj_owner_release_motion(struct Actor *obj)
{
    u8 *flags;

    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_entry_update((struct SpriteEnt *)(obj->owner)->sprite);
        (obj->owner)->state = 0;
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x4112, 0);
            sprite_set_action((struct SpriteObj *)obj->child, 0, 0x4113, 0);
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
            sprite_set_action((struct SpriteObj *)obj->child, 9, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0x4114, 0);
            sprite_set_action((struct SpriteObj *)obj->child, 0, 0x4115, 0);
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
            sprite_set_action((struct SpriteObj *)obj->child, 9, 0, 0);
        }
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        obj->motionSpeed = 0x300;
        flags = &obj->flags;
        *flags |= ACTOR_FLAG_ABS_TARGET;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_reset_when_index_zero;
    }
}

/*
 * State: puts obj and its second sprite in the owner's draw group, at the owner's depth and one
 * above it, plays action 0xA (or 0xB when paramA0 is set) on both with effect 0x1F8D (0x1F95) at
 * the base position, plays sound 0x88, then waits in obj_move_to_base_right.
 */
void obj_copy_bytes_sprite_88(struct Actor *obj)
{
    obj->drawGroup = (obj->owner)->drawGroup;
    (obj->child)->drawGroup = (obj->owner)->drawGroup;
    obj->drawDepth = (obj->owner)->drawDepth;
    (obj->child)->drawDepth = (obj->owner)->drawDepth + 1;
    if (obj->paramA0 == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 0xA, 0, 0);
        effect_spawn_at(0x1F8D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 0xB, 0, 0);
        effect_spawn_at(0x1F95, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    }
    set_slot_value(0x88, -1); /* plays sound 0x88 */
    obj->state = (void (*)(struct Actor *))obj_move_to_base_right;
}

/* Once the current pose is done (pose flag 8): lets go of the partner sprite (obj->kind), picks
   one of four sprite actions 0x4126-0x4129 by param9C and paramA0, lifts obj 0x30 pixels onto its
   owner's line with an upward speed of 3 (in phase), saves the top 3 bits of dir in dx and faces
   it 3, puts it on the list and hands over to obj_drift_up_until_height. */
void obj_pose_release_partner(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        register u32 action asm("r2");

        obj_detach_active((obj->child)->sprite);
        ((struct ActorFlagBits *)&(obj->child)->flags)->bit3 = 0;
        if (obj->paramA0 == 0)
        {
            if (obj->param9C == 0)
                action = 0x4126;
            else
                action = 0x4128;
        }
        else
        {
            if (obj->param9C == 0)
                action = 0x4127;
            else
                action = 0x4129;
        }
        sprite_set_action((struct SpriteObj *)obj, 0, action, 0);
        obj->posY = (obj->owner)->part->targetY;
        obj->posZ += 0x3000;
        obj->dh = 0;
        obj->targetZ = 0x300; /* upward speed, slowed by 0x33 a frame */
        obj->dx = obj->flags78 >> 5; /* obj_aim_at_owner puts it back */
        ((struct ActorFlagBits *)&obj->flags)->bit0 = 0;
        obj->flags78 = (obj->flags78 & 0x1F) | 0x60;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))obj_owner_callback_step;
        obj->handler60 = (void (*)(struct Actor *))obj_lookup_slot_step;
        obj->state = (void (*)(struct Actor *))obj_drift_up_until_height;
    }
}

/* Drifts the object left at 3 px a frame while it rises: its vertical speed (phase) falls by 0x33 a
   frame, and its sprite turns (pose unkC). Once posH reaches 0x3000 it starts songs 0x8B and 0x6C,
   spawns effect 0x1FC7 at its base and hands over to obj_timer_drift_left_exit with a 10-frame timer. */
void obj_drift_up_until_height(struct Actor *obj)
{
    obj->posX += -0x300;
    obj->posZ += obj->targetZ;
    obj->targetZ -= 0x33;
    obj->sprite->rotation += 0x100;
    if (obj->posZ <= 0x3000)
    {
        set_slot_value(0x8B, -1);
        set_slot_value(0x6C, -1);
        effect_spawn_at(0x1FC7, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->posZ = 0x3000;
        obj->timer = 10;
        obj->state = (void (*)(struct Actor *))obj_timer_drift_left_exit;
    }
}

/* Drifts the object off the left edge at 3 px a frame, spinning its sprite and spawning effect 0x1FDC
   below it every 10 frames; an idle owner is pushed along with it. Once 64 px past the edge it stops
   song 0x6C, starts song 0x40 (set_slot_value queues a song; -1 keeps the volume), spawns effect 0x1FCF
   and hands over to obj_aim_at_owner. */
void obj_timer_drift_left_exit(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x1FDC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 - 0x30, obj);
        obj->timer = 10;
    }
    obj->drawDepth = (obj->owner)->drawDepth + 5;
    obj->posX += -0x300;
    obj->sprite->rotation += 0x100;
    if ((void (*)(struct Actor *))(obj->owner)->state == actor_side_walk_idle)
    {
        (obj->owner)->posX += -0x300;
    }
    if (obj->posX / 0x100 <= -0x40)
    {
        sound_stop_song(0x6C);
        set_slot_value(0x40, -1);
        effect_spawn_at(0x1FCF, 0, ((obj->child)->child)->baseY / 0x100, ((obj->child)->child)->baseZ / 0x100 - 0x30, obj);
        obj->state = (void (*)(struct Actor *))obj_aim_at_owner;
    }
}

/* Sets up the throw of the owner onto its part's target: moves the low 3 bits of dx into the top
   3 bits of dir, takes the object off the list, saves param9C in phase (obj_arc_land puts it back),
   records the owner's start (dx, dy, dh in pixels) and the 8.8 distance to the target, and sizes the
   arc: one frame per 0x380 of distance (sqrt from the IWRAM math routines) and a curve param9C that
   peaks 0x3000 above the start halfway through. Then hands over to obj_arc_land. */
void obj_aim_at_owner(struct Actor *obj)
{
    s16 *dxField;
    u8 *dirField;
    s32 *savedParam;
    s32 *curve;
    s32 deltaX;
    s32 deltaY;
    s32 frames;
    s32 halfFrames;
    s32 steep;
    s32 facing;

    dxField = &obj->dx;
    facing = (u8)*dxField;
    dirField = &obj->flags78;
    facing = facing << 5;
    *dirField = (*dirField & 0x1F) | facing;
    ((struct ActorFlagBits *)&obj->flags)->bit0 = 0;
    obj_list_remove((struct SpriteObj *)obj);
    savedParam = &obj->targetZ;
    curve = &obj->param9C;
    *savedParam = *curve;
    obj->targetX = (obj->owner)->part->targetX;
    obj->targetY = (obj->owner)->part->targetY;
    obj->dx = (obj->owner)->posX / 0x100;
    obj->dy = (obj->owner)->posY / 0x100;
    obj->dh = (obj->owner)->posZ / 0x100;
    deltaX = obj->targetX - (obj->dx << 8);
    deltaY = obj->targetY - (obj->dy << 8);
    /* gMathRoutines + 0 is the square root */
    frames = ((s32 (*)(s32))gMathRoutines)(deltaX * deltaX + deltaY * deltaY) / 0x380;
    halfFrames = frames / 2;
    steep = 0x3000 / (halfFrames * halfFrames);
    if (steep == 1)
    {
        steep = 2;
    }
    *curve = -steep;
    obj->paramA0 = frames;
    obj->paramA4 = deltaX;
    obj->paramA8 = deltaY;
    obj->timer = 0;
    obj->state = (void (*)(struct Actor *))obj_arc_land;
}

/* State set up by obj_aim_at_owner: carries the owner along a parabola from its start (dx, dy, dh in pixels)
   by (paramA4, paramA8) over paramA0 frames, with param9C as the (negative) curve; once past the apex and
   back on the ground, the owner lands, both sprites get their landing actions and this object walks to its
   part's target, then waits in obj_sync_child_reset. */
void obj_arc_land(struct Actor *obj)
{
    struct Actor *owner;
    s32 fromApex;
    s32 drop;
    s32 apexH;

    owner = obj->owner;
    owner->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
    owner->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
    fromApex = (s16)obj->timer - obj->paramA0 / 2;
    drop = (fromApex * fromApex) * obj->param9C;
    apexH = ((s16)obj->dh << 8) + 0x3000;
    owner->posZ = drop + apexH;
    obj->timer++;
    if ((s16)obj->timer >= obj->paramA0 / 2)
    {
        if ((obj->owner)->posZ <= 0)
        {
            /* landed: restore the value obj_aim_at_owner saved in phase */
            (obj->owner)->posZ = (obj->owner)->part->targetH;
            obj->param9C = obj->targetZ;
            (obj->owner)->state = 0;
            partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
            sprite_entry_update((struct SpriteEnt *)(obj->child)->sprite);
            if (obj->param9C == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 0, 0x4112, 0);
                sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
                sprite_set_action((struct SpriteObj *)obj->child, 0xE, 0, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0, 0x4114, 0);
                sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
                sprite_set_action((struct SpriteObj *)obj->child, 0xE, 0, 0);
            }
            obj->sprite->rotation = 0;
            /* place this object and its kind at x = 300 on the part's line */
            obj->posX = 0x12C00;
            obj->posY = obj->part->targetY;
            obj->posZ = obj->part->targetH;
            (obj->child)->posX = 0x12C00;
            (obj->child)->posY = obj->posY;
            (obj->child)->posZ = obj->posZ;
            ((struct ActorFlagBits *)&(obj->child)->flags)->bit3 = 1;
            obj->drawGroup = (obj->owner)->drawGroup;
            (obj->child)->drawGroup = (obj->owner)->drawGroup;
            obj->drawDepth = (obj->owner)->drawDepth;
            (obj->child)->drawDepth = (obj->owner)->drawDepth + 1;
            /* then move to the part's target */
            obj->targetX = obj->part->targetX;
            obj->targetY = obj->part->targetY;
            obj->targetZ = obj->part->targetH;
            obj->motionSpeed = 0x180;
            ((struct ActorModeBits *)&obj->flags)->bit5 = 1;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
            obj->state = (void (*)(struct Actor *))obj_sync_child_reset;
        }
    }
}


/* the last effect object spawned by effect_from_table_obj (game symbol gEffectFollower) */

/* One frame of the jump set up by obj_arc_start: x and y move linearly from the start over
 * paramA0 frames, the height follows a parabola peaking 0x28 px above the start at half time.
 * obj->kind (the shadow/second part) follows. Past the peak, landing (height <= 0) ends the jump. */
void obj_arc_step(struct Actor *obj)
{
    s32 x;
    s32 h;
    s32 peakH;

    x = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + (obj->dx << 8);
    obj->posX = x;
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + (obj->dy << 8);
    h = (((s16)obj->timer - obj->paramA0 / 2) * ((s16)obj->timer - obj->paramA0 / 2)) * obj->param9C;
    peakH = (obj->dh << 8) + 0x2800;
    h += peakH;
    obj->posZ = h;
    (obj->child)->posX = x;
    (obj->child)->posY = obj->posY;
    (obj->child)->posZ = obj->posZ;
    obj->timer++;
    if ((s16)obj->timer >= obj->paramA0 / 2)
    {
        if (obj->posZ <= 0)
        {
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
        }
    }
}

/*
 * Launches obj on a parabolic jump from where it stands to its part's target: spawns the take-off
 * effect, picks the jump animation (param9C chooses the variant), copies the owner's layer bytes,
 * then sets up obj_arc_step. dx/dy/dh hold the start in pixels, paramA4/side the distance to cover,
 * paramA0 the flight time (one frame per 2.5 pixels) and param9C the (negative) curvature that makes
 * the arc peak 0x28 pixels above the start at half time.
 */
void obj_arc_start(struct Actor *obj)
{
    u8 *companionFlags;
    struct ActorPart *part;
    s32 *curvature;
    s32 *targetH;
    s32 *targetX;
    s32 *targetY;
    s32 duration;
    s32 halfTime;
    s32 steepness;
    s32 spanX;
    s32 spanY;

    effect_spawn_at(0x1FCF, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 - 0x30, obj);
    sprite_entry_update((struct SpriteEnt *)(obj->child)->sprite);
    companionFlags = &(obj->child)->flags;
    *companionFlags |= 8;
    if (obj->param9C == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x4112, 0);
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 1, 0, 0);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x4114, 0);
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 1, 0, 0);
    }
    obj->sprite->rotation = 0;
    obj->drawGroup = (obj->owner)->drawGroup;
    (obj->child)->drawGroup = (obj->owner)->drawGroup;
    obj->drawDepth = (obj->owner)->drawDepth;
    (obj->child)->drawDepth = (obj->owner)->drawDepth + 1;

    /* start 0x30 pixels lower, but not below the ground */
    obj->posZ -= 0x3000;
    if (obj->posZ < 0)
    {
        obj->posZ = 0;
    }

    targetX = &obj->targetX;
    part = obj->part;
    *targetX = part->targetX;
    targetY = &obj->targetY;
    *targetY = part->targetY;
    targetH = &obj->targetZ;
    *targetH = part->targetH;

    obj->dx = obj->posX / 0x100;
    obj->dy = obj->posY / 0x100;
    obj->dh = obj->posZ / 0x100;
    spanX = *targetX - (obj->dx << 8);
    spanY = *targetY - (obj->dy << 8);
    /* gMathRoutines starts with the integer square root */
    duration = ((s32 (*)(s32))gMathRoutines)(spanX * spanX + spanY * spanY) / 0x280;
    halfTime = duration / 2;
    steepness = 0x2800 / (halfTime * halfTime);
    if (steepness == 1)
    {
        steepness = 2;
    }
    curvature = &obj->param9C;
    *curvature = -steepness;
    obj->paramA0 = duration;
    obj->paramA4 = spanX;
    obj->paramA8 = spanY;
    obj->timer = 0;
    obj->state = (void (*)(struct Actor *))obj_arc_step;
}

/*
 * Starts the move to the right of the owner's part: copies the owner's bytes 74/75, plays action 3,
 * aims 0x1800 (24 px) right of the part's target at the same height, starts the motion, clears slot
 * 0x99 and waits in obj_prepare_when_index_clear.
 */
void obj_start_move_right(struct Actor *obj)
{
    u8 *flags;

    obj->drawGroup = (obj->owner)->drawGroup;
    obj->drawDepth = (obj->owner)->drawDepth - 5;
    sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    obj->targetX = (obj->owner)->part->targetX + 0x1800;
    obj->targetY = (obj->owner)->part->targetY;
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = 0x199;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    set_slot_value(0x99, -1);
    obj->state = (void (*)(struct Actor *))obj_prepare_when_index_clear;
}

/*
 * Once obj's pose is done and its timer has run out: takes obj off the active list, hands the
 * owner back to actor_side_walk_idle (after its handler68), plays action 6, spawns effect 0x1EC0 and
 * a companion object 0x4111 (kept in obj->kind) at the owner's part, which copies obj's layer bytes
 * and flag bits and removes itself when its pose ends. obj then moves to 0x40 pixels right of the
 * part and waits in obj_idle_when_active.
 */
void obj_wait_then_spawn_child(struct Actor *obj)
{
    struct Actor *companion;

    if (obj->sprite->flags.byte & 8)
    {
        if ((s16)--obj->timer > 0)
        {
            return;
        }
        obj_list_remove((struct SpriteObj *)obj);
        if ((void (*)(struct Actor *))(obj->owner)->handler68 != 0)
        {
            ((void (*)(struct Actor *))(obj->owner)->handler68)(obj->owner);
        }
        (obj->owner)->state = (void (*)(struct Actor *))actor_side_walk_idle;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        effect_spawn_at(0x1EC0, (obj->owner)->part->targetX / 0x100, (obj->owner)->part->targetY / 0x100,
                        (obj->owner)->part->targetH / 0x100, obj);
        /* pose->unk11 bit 6 is passed on as the spawn's facing */
        companion = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4111, (obj->owner)->part->targetX / 0x100,
                              (obj->owner)->part->targetY / 0x100, (obj->owner)->part->targetH / 0x100,
                              ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = companion;
        companion->drawGroup = obj->drawGroup;
        companion->drawDepth = obj->drawDepth;
        ((struct ActorFlagBits *)&companion->flags)->bit0 = 1;
        companion->state = (void (*)(struct Actor *))obj_finish_if_active;
        companion->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        companion->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
        companion->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        companion->anim = (const u8 *)(s32)obj->anim;
        companion->owner = obj->owner;
        gEffectFollower = effect_from_table_obj(companion, 0x173E);
        companion->handler60 = 0;

        /* walk to 0x40 pixels right of the owner's part */
        obj->targetX = (obj->owner)->part->targetX + 0x4000;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x199;
        ((struct ActorModeBits *)&obj->flags)->bit5 = 1;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        set_slot_value(0x98, -1);
        obj->state = (void (*)(struct Actor *))obj_idle_when_active;
    }
}

/* State step: releases the object once its pose's flag 0x8 is set. */
void obj_finish_if_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* While the object's pose flag 8 is set, clears the owner's state, plays action 7 and waits in
   wait_for_index. */
void obj_idle_when_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        (obj->owner)->state = 0;
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* When this object's index has reached 0, stops the song and slot 0x118, plays the
   object's action 4, and switches to the spawn step (obj_anim5_then_spawn). */
void obj_prepare_when_index_clear(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x99);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj_list_push_default((struct SpriteObj *)obj);
        set_slot_value(0x118, -1);
        obj->state = (void (*)(struct Actor *))obj_anim5_then_spawn;
    }
}

/* Looks up the slot. If nothing is found, moves the object to obj_arc_start, stops song 0x6C,
   sets slot value 0x40 to -1 and returns 0; otherwise returns the found slot. */
u32 obj_lookup_slot_step(struct Actor *obj, struct Actor *slot)
{
    u32 found = lookup_slot(obj, slot);

    if (found == 0)
    {
        obj->state = (void (*)(struct Actor *))obj_arc_start;
        sound_stop_song(0x6C);
        set_slot_value(0x40, -1);
        return 0;
    }
    return found;
}

/* Runs the owner's handler68 callback if it has one, sends the owner to actor_side_walk_idle, and
   moves this object on to obj_timer_drift_left_exit. Returns 0. */
u32 obj_owner_callback_step(struct Actor *obj)
{
    void (*callback)(struct Actor *) = (void (*)(struct Actor *))(obj->owner)->handler68;

    if (callback != 0)
    {
        callback(obj->owner);
    }
    (obj->owner)->state = (void (*)(struct Actor *))actor_side_walk_idle;
    obj->state = (void (*)(struct Actor *))obj_timer_drift_left_exit;
    return 0;
}

/* Starts the actor's move to the right of its base point (only when its pose has flag 8):
   both sprites switch to action 0xC, the motion targets base + 0x8000, and the state
   becomes obj_place_at_base_when_index_zero, which finishes the placement. */
void obj_move_to_base_right(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 0xC, 0, 0);
        obj->targetX = obj->baseX + 0x8000;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x200;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        set_slot_value(0x6C, -1);
        obj->state = (void (*)(struct Actor *))obj_place_at_base_when_index_zero;
    }
}

/* Starts the object's side walk: sets paramA8 to 1 and index to 0, then hands over to
 * obj_effect_sync_bytes. */
u32 actor_side_walk_steps(struct Actor *obj)
{
    obj->paramA8 = 1;
    obj->motionLeft = 0;
    obj->state = (void (*)(struct Actor *))obj_effect_sync_bytes;
    return 0;
}


/* Copies the object's position (x, y, height) to its child. For the first object of the group (index 0)
 * it also clears both objects' state, so they stop following their state handlers. */
void obj_sync_child_reset(struct Actor *obj)
{
    struct Actor *child = obj->child;

    child->posX = obj->posX;
    child->posY = obj->posY;
    child->posZ = obj->posZ;
    if (obj->motionLeft == 0)
    {
        obj->state = 0;
        child->state = 0;
    }
}


/* When the object's index has reached 0, clears its state and its child's state. */
void obj_reset_when_index_zero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = 0;
        (obj->child)->state = 0;
    }
}


/* Idle state for an actor after its side walk: does nothing each frame. obj_owner_callback_step sends the owner here. */
void actor_side_walk_idle(struct Actor *obj)
{
}


/* For the leader (index 0): stops sound 0x6C, switches it and its child to action 5, then moves on to
 * obj_anim6_wait4. Other objects in the group do nothing here. */
void obj_anim5_when_index_zero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 5, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_anim6_wait4;
    }
}


/* Once the actor's index is 0, waits 30 frames (timer), then hands over to obj_timer_follow_owner. */
void obj_wait_30_when_index_zero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        obj->state = (void (*)(struct Actor *))obj_timer_follow_owner;
    }
}


/* Part step: hands the object to obj_move_to_part_x_offset (walk to the owner's part, 56 px right) and reports the step done (1). */
u32 obj_step_move_to_part_x(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_move_to_part_x_offset;
    return 1;
}


/* Step handler: switches the actor to obj_start_move_right and returns 1 (done). */
u32 obj_step_start_move_right(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_start_move_right;
    return 1;
}


/* Records in paramA0 whether the owner's part has a slot (-1 means none), then
   hands the object to obj_copy_bytes_sprite_88. Returns 1. */
u32 obj_store_owner_slot_flag(struct Actor *obj)
{
    s32 slot = (obj->owner)->part->slot;

    if (slot == -1)
    {
        obj->paramA0 = 0;
    }
    else
    {
        obj->paramA0 = 1;
    }
    obj->state = (void (*)(struct Actor *))obj_copy_bytes_sprite_88;
    return 1;
}


/* Stores whether the owner's part has a slot: paramA0 = 0 if the slot is -1 (none), else 1. Then
 * moves on to obj_init_pair_motion. Returns 1. */
u32 obj_store_owner_slot_flag_alt(struct Actor *obj)
{
    s32 slot = (obj->owner)->part->slot;

    if (slot == -1)
    {
        obj->paramA0 = 0;
    }
    else
    {
        obj->paramA0 = 1;
    }
    obj->state = (void (*)(struct Actor *))obj_init_pair_motion;
    return 1;
}


/* Sets the object's hook so that on its next step it spawns the next pair's child (obj_spawn_child_4115). */
void part_hook_next_pair(struct Actor *obj)
{
    obj->handler54 = obj_spawn_child_4115;
}


/* Installs obj_spawn_child_4113 as the actor's per-frame handler, so the child is spawned on the next update. */
void part_hook_spawn_4113(struct Actor *obj)
{
    obj->handler54 = obj_spawn_child_4113;
}


/* Sets the actor to walk to its owner part's target, offset 0x3800 to the right
   (56 px in 8.8 fixed point), at speed 0x180, with the target taken as absolute. */
void obj_move_to_part_x_offset(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
    obj->targetX = (obj->owner)->part->targetX + 0x3800;
    obj->targetY = (obj->owner)->part->targetY;
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = 0x180;
    *(u8 *)&obj->flags |= 0x20;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->state = (void (*)(struct Actor *))obj_place_sprite_anim9;
}


/* Once the pose's active flag (bit 3) is set, plays action 5, sets the timer to 10 and moves on to
   obj_wait_then_spawn_child. */
void obj_anim5_then_spawn(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->timer = 0xA;
        obj->state = (void (*)(struct Actor *))obj_wait_then_spawn_child;
    }
}


/* When this actor is the first of its group (index 0), puts it and its child into action 0xD, stops
 * song 0x6C, clears slot 0x8C, spawns effect 0x1FA6 at the base position (in pixels) and moves on to
 * obj_pose_release_partner. */
void obj_place_at_base_when_index_zero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 0xD, 0, 0);
        sound_stop_song(0x6C);
        set_slot_value(0x8C, -1);
        effect_spawn_at(0x1FA6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_pose_release_partner;
    }
}


/* When the pose's animation has finished (pose flags bit 3), starts action 6 on the actor
 * and its child and waits 4 frames before side_walk_obj_timer_spawn_effect. */
void obj_anim6_wait4(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 6, 0, 0);
        obj->timer = 4;
        obj->state = (void (*)(struct Actor *))side_walk_obj_timer_spawn_effect;
    }
}


/* Spawns child art 0x4115 linked to obj, sets the child's flags 0 and 3, passes on obj's spawn
 * generation (byte75) plus one, then resets obj to action 0 with no state. */
void obj_spawn_child_4115(struct Actor *obj)
{
    struct Actor *child;

    child = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0x4115, (struct PoolObj *)0);
    *(u8 *)&child->flags |= 1;
    *(u8 *)&child->flags |= 8;
    child->drawDepth = obj->drawDepth + 1;
    sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
    obj->state = 0;
}


/* Spawns child object 0x4113 linked to obj, sets flags 1 and 8 on it, gives it obj's byte75 + 1,
 * then puts obj back to action 0 with no next state. */
void obj_spawn_child_4113(struct Actor *obj)
{
    struct Actor *child;

    child = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0x4113, (struct PoolObj *)0);
    *(u8 *)&child->flags |= 1;
    *(u8 *)&child->flags |= 8;
    child->drawDepth = obj->drawDepth + 1;
    sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
    obj->state = 0;
}


/* For the object in slot 0: plays sprite action 9 and the effect 0x1E8A at its base position, then moves it on
 * to obj_anim_a_wait60 to wait out the animation. */
void obj_place_sprite_anim9(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        effect_spawn_at(0x1E8A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_anim_a_wait60;
    }
}


/* Once the object's pose has flag 0x8 set, starts sprite action 0xA, sets a 60-frame timer (0x3C) and
 * moves the object to obj_countdown_then_anim_b. Does nothing while the flag is clear. */
void obj_anim_a_wait60(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        obj->timer = 0x3C;
        obj->state = (void (*)(struct Actor *))obj_countdown_then_anim_b;
    }
}


/* While the pose's timed flag (0x8) is set, count obj->timer down. When it reaches
   zero, switch the sprite to action 0xB and move on to wait_for_index. */
void obj_countdown_then_anim_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
        }
    }
}
