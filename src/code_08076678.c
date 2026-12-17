#include "global.h"
#include "structs.h"
#include "struct/actor_pose.h"
#include "struct/actor_cands.h"
#include "struct/actor_obj.h"
#include "struct/actor_flags77.h"
#include "struct/actor_cand.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/anim_sets.h"
#include "actor/place_steps.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "menu/char_menu.h"

/* ActorPose.flags: the current animation has finished. */
#define POSE_ANIM_DONE 0x08

struct ActorPart
{
    u8 filler0[0xB4];
    u8 flagB4;
    u8 fillerB5[0xBA - 0xB5];
    s16 valueBA;
    u8 fillerBC[0xD8 - 0xBC];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler1[0xEC - 0xE4];
    s16 slot;
    u8 filler2[0xF6 - 0xEE];
    s16 cursorX;
    s16 cursorY;
};

extern struct ActorCands *gWorld;
extern u32 gUnk_03000E3C;

void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
void obj_release(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
s32 mt19937_next(void);


/* Counts the wait down; each time it runs out, spawns effect 0x23CC at the object's base position and
 * restarts the wait at 10. For index 0 it then switches to slide_finish_then_fire. */
void place_then_wait_slide_b(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x23CC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->timer = 0xA;
    }
    if (obj->index == 0)
    {
        obj->state = slide_finish_then_fire;
    }
}

/* Counts the wait down; each time it runs out, spawns effect 0x23CC at the object's base position and
 * restarts the wait at 10. For index 0 it then switches to slide_fire_then_finish. */
void place_then_wait_slide_a(struct ActorObj *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x23CC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->timer = 0xA;
    }
    if (obj->index == 0)
    {
        obj->state = slide_fire_then_finish;
    }
}

/* Looks for a slot for obj. If one is found it is returned. Otherwise the object ends: effect 0x2423
 * is spawned at its base position (in whole units, /0x100), song 0x8C stops, and the object is released. */
u32 lookup_slot_place_finish(struct ActorObj *obj, u32 slot)
{
    u32 found = lookup_slot((struct Actor *)obj, (struct Actor *)slot);

    if (found != 0)
    {
        return found;
    }
    effect_spawn_at(0x2423, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    obj_release(obj);
    sound_stop_song(0x8C);
    return 0;
}

/* Once the pose's animation has finished (its flags bit 0x08, ACTOR_POSE_ANIM_DONE), plays sprite
 * action 0 (idle) and clears the state, so the object stops running its state handler. */
void stop_when_pose_active_d(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Step: hands the object over to set_anim_0a_notify_af and reports 1 (done). */
s32 step_to_anim_0a(struct ActorObj *obj)
{
    obj->state = set_anim_0a_notify_af;
    return 1;
}

/* Arms the object for its placement: starts the 3-frame timer if it is idle,
 * records whether the owner's part has a slot (paramA8 = 1) or not (0), then
 * hands over to set_anim_02_place_part. */
s32 set_counter_by_owner_slot(struct ActorObj *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 3;
    }
    if (obj->owner->part->slot == -1)
    {
        obj->paramA8 = 0;
    }
    else
    {
        obj->paramA8 = 1;
    }
    obj->state = set_anim_02_place_part;
    return 1;
}

/* Moves the actor to the set_anim_0e_next state, which switches it to animation 0x0e. Returns 1. */
s32 step_to_anim_0e(struct ActorObj *obj)
{
    obj->state = set_anim_0e_next;
    return 1;
}

/* Sets the object's phase to 2 and moves it on to set_anim_by_phase_a (the phase-driven animation). Returns 1 (step done). */
s32 sub_0807680C(struct ActorObj *obj)
{
    obj->dx = 2;
    obj->state = set_anim_by_phase_a;
    return 1;
}

/* Starts the animation by phase 1 (phase = 1) and hands the object to set_anim_by_phase_a. Returns 1. */
s32 sub_08076820(struct ActorObj *obj)
{
    obj->dx = 1;
    obj->state = set_anim_by_phase_a;
    return 1;
}

/* Sets the animation phase to 0 (its siblings sub_08076820 and sub_0807680C set 1 and 2) and moves
 * on to set_anim_by_phase_a. Returns 1 (done). */
s32 sub_08076834(struct ActorObj *obj)
{
    obj->dx = 0;
    obj->state = set_anim_by_phase_a;
    return 1;
}

/* Plays sprite action 0xA and sound 0xAF (set_slot_value with -1), then hands over to place_then_start_move. */
void set_anim_0a_notify_af(struct ActorObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
    obj->state = place_then_start_move;
    set_slot_value(0xAF, -1);
}

/* Starts sprite action 2, sets slot 0x12B, spawns effect 0x243D at the object's base point (in whole
 * pixels), then moves on to start_move_then_wait_slot. */
void set_anim_02_place_part(struct ActorObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    set_slot_value(0x12B, -1);
    effect_spawn_at(0x243D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    obj->state = start_move_then_wait_slot;
}

/* Plays sprite action 0xE on obj, then moves it on to set_anim_0f_start_wait. */
void set_anim_0e_next(struct ActorObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
    obj->state = set_anim_0f_start_wait;
}

/* First step of the phase-driven animation: starts a 256-frame timer if none is running, plays the
 * action for the current phase (2, 6, or A for later phases), then moves on to set_anim_by_phase_b. */
void set_anim_by_phase_a(struct ActorObj *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 0x100;
    }
    switch (obj->dx)
    {
    case 0:
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        break;
    case 1:
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        break;
    default:
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        break;
    }
    obj->state = set_anim_by_phase_b;
}

/* If the object's pose has flag 8, starts animation 0xF (its sprite action) and waits 0x10 frames
   in the wait_phase_world_update state, with target X 0x32 and target height 0. The slot 0x157 is
   cleared to -1. */
void set_anim_0f_start_wait(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        set_slot_value(0x157, -1);
        sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
        obj->timer = 0x10;
        obj->targetX = 0x32;
        obj->targetH = 0;
        obj->state = wait_phase_world_update;
        obj->dx = 0x20;
    }
}

/* Once the actor's pose has finished its animation: plays sound 0x6C, switches to the action for the current
 * phase (3, 7, or 11 for later phases), sets the wait counter to 8 and moves on to place_parts_by_phase_then_wait.
 * The move target is taken from paramA0. */
void set_anim_by_phase_b(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        set_slot_value(0x6C, -1);
        switch (obj->dx)
        {
        case 0:
            sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
            break;
        case 1:
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
            break;
        default:
            sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
            break;
        }
        obj->targetX = obj->paramA0;
        obj->timer = 8;
        obj->state = place_parts_by_phase_then_wait;
    }
}

/* Wait state of a world-scrolling actor, one call per frame: scrolls the world item's target X left by 1,
 * counts obj->phase down, and once it reaches 0 hands the object over to periodic_spawn_step. */
void wait_phase_world_update(struct ActorObj *obj)
{
    add_obj_target_offset((struct MapObj *)gWorld->item, -1, 0);
    obj->dx--;
    if (obj->dx <= 0)
    {
        obj->state = periodic_spawn_step;
    }
}

/* Once the actor's animation is done: plays action 3 and spawns object 0x4047 0x28 above each bro's target
 * (gWorld->actors[6..7]), with action obj->timer and step_countdown_notify_or_place as its handler, linked into
 * obj's children, each with effect 0x24C2. Then sound 0x119 and set_anim_04_place_part. */
void spawn_actor_children(struct ActorObj *obj)
{
    struct ActorObj *children[2];
    struct ActorCand *bro;
    s32 i;

    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        for (i = 0; i < 2; i++)
        {
            bro = (struct ActorCand *)gWorld->actors[i + 6];
            children[i] = obj_spawn(obj->part, 0x4047, bro->obj.part->targetX / 0x100,
                                    bro->obj.part->targetY / 0x100, bro->obj.part->targetH / 0x100 + 0x28, 0, 1);
            sprite_set_action((struct SpriteObj *)children[i], obj->param9C, 0, 0);
            children[i]->child = obj->child;
            obj->child = children[i];
            ((struct ActorFlags79 *)&children[i]->flags)->bit0 = 1;
            ((struct ActorFlags77 *)&children[i]->flags77)->bit6 = 0;
            ((struct ActorFlags77 *)&children[i]->flags77)->bit5 = 0;
            children[i]->handler68 = (void (*)(struct ActorObj *))on_arrive;
            children[i]->unk6C = obj->unk6C;
            children[i]->owner = obj->owner;
            obj_list_push_default((struct SpriteObj *)children[i]);
            children[i]->handler58 = (void (*))(s32 (*)(struct ActorObj *, u32))step_countdown_notify_or_place;
            children[i]->timer = obj->param9C;
            children[i]->state = 0;
            effect_spawn_at(0x24C2, children[i]->posX / 0x100, children[i]->posY / 0x100,
                            children[i]->posH / 0x100, children[i]);
        }
        set_slot_value(0x119, -1);
        obj->state = set_anim_04_place_part;
    }
}
