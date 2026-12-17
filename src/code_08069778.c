#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"
#include "struct/obj_flags77.h"
#include "struct/actor_cands.h"
#include "actor/actor_motion.h"
#include "actor/jump.h"
#include "actor/slide_drop.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "struct/actor_part.h"
#include "struct/world.h"

extern struct World *gWorld;

/* ActorPose.flags bit 3: the current animation has finished. */
#define ACTOR_POSE_ANIM_DONE 0x08

u32 mt19937_next(void);

/* The hop actor_wait_ready_then_fly starts (height speed paramA4, gravity paramA8). On landing it
 * plays action 3 and walks at speed 0x100 to where it attacks from: param9C px beside the owner's
 * part when aimed (obj->dx == 0), else the fixed spot (param9C, paramA0). Sound 0x81 starts and
 * actor_wait_index_action4 waits for it to arrive. */
void actor_land_and_move(struct ActorObj *obj)
{
    obj->posH += obj->paramA4;
    obj->paramA4 -= obj->paramA8;
    if (obj->posH <= 0)
    {
        obj->posH = 0;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        if (obj->dx == 0)
        {
            obj->targetX = obj->owner->part->targetX + (obj->param9C << 8);
            obj->targetY = obj->owner->part->targetY;
            obj->motionSpeed = 0x100;
        }
        else
        {
            obj->targetX = obj->param9C;
            obj->targetY = obj->paramA0;
            obj->motionSpeed = 0x100;
        }
        obj->targetH = obj->baseH;
        ((struct ActorFlags79Bits *)&obj->flags)->bit5 = 1;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 20;
        obj->state = actor_wait_index_action4;
        /* both aim modes use the same sound */
        if (obj->dx == 0)
            set_slot_value(0x81, -1);
        else
            set_slot_value(0x81, -1);
    }
}

/* Wind-up before the actor's flight: counts timer down once per finished animation (action 4), then
 * takes the flight action 5 and starts moving: aimed (obj->dx == 0) at the owner's part at speed
 * paramA0, else to the fixed spot x = 48 px on its own row at speed 0x200. Its trail effect fires every
 * 15 frames, an aimed flight stops at a slot it hits (actor_lookup_slot_wait), and the flight itself
 * runs in actor_wait_index_action6 with sound 0x81 playing. */
void actor_start_motion_wait(struct ActorObj *obj)
{
    if (obj->pose->flags & ACTOR_POSE_ANIM_DONE)
    {
        s32 loopsLeft = --obj->timer << 16;

        if (loopsLeft <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            if (obj->dx == 0)
            {
                obj->targetX = obj->owner->part->targetX;
                obj->targetY = obj->owner->part->targetY;
                obj->motionSpeed = obj->paramA0;
            }
            else
            {
                obj->targetX = 0x3000;
                obj->targetY = obj->baseY;
                obj->motionSpeed = 0x200;
            }
            obj->motionStart = 0;
            obj->targetH = obj->baseH;
            ((struct ActorFlags79Bits *)&obj->flags)->bit5 = 1;
            start_motion((struct MotionObj *)obj);
            obj_list_push_default((struct SpriteObj *)obj);
            obj->handler58 = 0;
            obj->timer = 15;
            if (obj->dx == 0)
                obj->handler60 = (void (*)(struct ActorObj *))actor_lookup_slot_wait;
            obj->state = actor_wait_index_action6;
            if (obj->dx == 0)
                set_slot_value(0x81, -1);
            else
                set_slot_value(0x81, -1);
        }
    }
}

/* Actor flight state (started by actor_start_motion_wait, its flight sound 0x81 looping). obj->dx is
 * the aim mode: 0 flies at the owner's part, 1 to a fixed spot. Aimed at the part, the actor drops out
 * of the flight (actor_fall_place_sprite, action 7) once the part's flags111 bit 2 is set. Every 15
 * frames it leaves effect 0x1C9F behind. When the motion has arrived (index 0) it plays action 6,
 * swaps the flight sound for 0x40 (aimed) or 0xCC (fixed spot) and hits in actor_link_partners_jump. */
void actor_wait_index_action6(struct ActorObj *obj)
{
    s16 aimMode = obj->dx;

    if (aimMode == 0 && (obj->owner->part->unk111 & 4))
    {
        obj->state = actor_fall_place_sprite;
        obj->paramA4 = 0x280; /* upward speed */
        obj->paramA8 = 0x66;  /* gravity */
        obj->index = aimMode;
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        sound_stop_song(0x81);
        return;
    }
    {
        s32 framesLeft = --obj->timer << 16;

        if (framesLeft <= 0)
        {
            effect_spawn_at(0x1C9F, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
            obj->timer = 15;
        }
    }
    if (obj->index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        ((struct PoseModeBits *)&obj->pose->flags)->mode = 2;
        obj->state = actor_link_partners_jump;
        if (obj->dx == 0)
        {
            sound_stop_song(0x81);
            set_slot_value(0x40, -1);
        }
        else
        {
            sound_stop_song(0x81);
            set_slot_value(0xCC, -1);
        }
    }
}

/* Hit state after actor_wait_index_action6: once the sprite's animation has ended (pose flag 8), the
 * actor hits its target with partner_link_update: the owner when aimed at it (obj->dx == 0), else
 * both heroes (gWorld + 0x70 / 0x74) whose part has a non-zero unkF6. Then it spawns its impact
 * effect (0x1C8A aimed, 0x1CB1 fixed spot) 2 px below itself and waits 20 frames in
 * actor_timeout_release before it is removed. */
void actor_link_partners_jump(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        if (obj->dx == 0)
        {
            partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
        }
        else
        {
            struct ActorCands *world = (struct ActorCands *)gWorld;
            struct ActorObj *heroA = (struct ActorObj *)((u8 *)world->cand70 + 8);
            struct ActorObj *heroB = (struct ActorObj *)((u8 *)world->cand74 + 8);

            if (heroA->part->unkF6 != 0)
                partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)heroA, 0xFF);
            if (heroB->part->unkF6 != 0)
                partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)heroB, 0xFF);
        }
        if (obj->dx == 0)
            effect_spawn_at(0x1C8A, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseH / 0x100, obj);
        else
            effect_spawn_at(0x1CB1, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseH / 0x100, obj);
        obj->timer = 20;
        obj->state = actor_timeout_release;
    }
}

void actor_fall_place_sprite(struct ActorObj *obj)
{
    /* One step of a fall: moves the object left by 0x80 and its height by the fall speed paramA4, which
       drops by paramA8 each step. On reaching the ground it spawns effect 0x1CA8 at its base cell, plays
       sprite action 8 and goes to actor_action9_idle. */
    obj->posX -= 0x80;
    obj->posH += obj->paramA4;
    obj->paramA4 -= obj->paramA8;
    if (obj->posH <= 0)
    {
        obj->posH = 0;
        effect_spawn_at(0x1CA8, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseH / 0x100, obj);
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = actor_action9_idle;
    }
}

/* Looks the actor's slot up. If there is none, the actor has arrived: stops its flight sound (0x81) and
 * switches to actor_wait_index_action6 at index 0. Returns the slot found, or 0. */
u32 actor_lookup_slot_wait(struct ActorObj *obj, struct Actor *partner)
{
    u32 found = lookup_slot(obj, partner);

    if (found == 0)
    {
        if (obj->dx == 0)
            sound_stop_song(0x81);
        else
            sound_stop_song(0x81);
        obj->index = 0;
        obj->state = actor_wait_index_action6;
        return 0;
    }
    return found;
}

/* Counts the actor's timer down one frame; when it runs out, releases its part and removes it from the task list. */
void actor_timeout_release(struct ActorObj *obj)
{
    s32 framesLeft = --obj->timer << 16;

    if (framesLeft > 0)
        return;
    release_object((struct SpriteEntry *)obj->part);
    task_list_remove((struct RingNode *)obj->part);
}

/* For the object at index 0: stops song 0x81, plays sprite action 4, sets a 4-frame timer, and
 * waits for the motion to start (actor_start_motion_wait). The dx tests have identical branches;
 * the original's code needs them. */
void actor_wait_index_action4(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        if (obj->dx == 0)
            sound_stop_song(0x81);
        else
            sound_stop_song(0x81);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        if (obj->dx == 0)
            obj->timer = 4;
        else
            obj->timer = 4;
        obj->state = actor_start_motion_wait;
    }
}

/* Sets dx to 1 (the flag actor_init_pose_wait clears) and moves the actor on to actor_wait_ready_then_fly. Returns 1. */
u32 unknown_part_steps_08069c48(struct ActorObj *obj)
{
    obj->dx = 1;
    obj->state = actor_wait_ready_then_fly;
    return 1;
}

/* Sets up the pose's default param9C (0x48) and paramA0 (0x200) if they are still zero, clears dx,
 * and makes the actor wait until it is ready, then fly (actor_wait_ready_then_fly). */
u32 actor_init_pose_wait(struct ActorObj *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 0x48;
        obj->paramA0 = 0x200;
    }
    obj->dx = 0;
    obj->state = actor_wait_ready_then_fly;
    return 1;
}

/* When the pose's flag bit 3 is set, switches the sprite to action 9 and waits for the index (wait_for_index). */
void actor_action9_idle(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        obj->state = (void (*)(struct ActorObj *))wait_for_index;
    }
}

/* Waits until the actor is not busy, then starts its hop: action 2, height speed paramA4 = 0x300,
 * gravity paramA8 = 0x66. The state moves to actor_land_and_move, which runs once the hop lands. */
void actor_wait_ready_then_fly(struct ActorObj *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->paramA4 = 0x300;
        obj->paramA8 = 0x66;
        obj->state = actor_land_and_move;
    }
}
