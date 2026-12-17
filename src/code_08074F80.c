#include "global.h"
#include "structs.h"
#include "struct/sprite.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/obj_flag_bits.h"
#include "struct/scene_world.h"
#include "struct/actor.h"
#include "struct/sprite_node.h"
#include "actor/actor_motion.h"
#include "actor/anchor_slide.h"
#include "actor/place_steps.h"
#include "battle/battle_display.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "actor/actor_candidates.h"

extern struct World *gWorld;

extern u16 gUnk_03000E80[];
extern u16 gUnk_03000E98[];
extern s16 gSineTable[];
extern s16 gCosineTable[];

u32 mt19937_next(void);

/* State: every 8 frames spawns the phase's effect at the base (phase 0: 0x242B, phase 1: 0x2434,
   phase 2: both). Once the pose's animation has finished, counts targetX down; at 0 stops song
   0x6C, plays the phase's action (4, 8 or 0xC) and goes on to spawn_phase_child. */
void place_parts_by_phase_then_wait(struct Actor *obj)
{
    s32 timer;
    s32 wait;
    timer = obj->timer - 1;
    obj->timer = timer;
    if ((s16)timer <= 0) {
        if (obj->dx == 0 || obj->dx == 2) {
            effect_spawn_at(0x242B, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        /* phase 1 or 2 */
        if ((u16)(obj->dx - 1) <= 1) {
            effect_spawn_at(0x2434, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->timer = 8;
    }
    if (obj->sprite->flags.byte & 8) {
        wait = obj->targetX - 1;
        obj->targetX = wait;
        if (wait <= 0) {
            sound_stop_song(0x6C);
            switch (obj->dx) {
            case 0:
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                break;
            case 1:
                sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
                break;
            default:
                sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
                break;
            }
            obj->state = (void (*)(struct Actor *))(void (*))spawn_phase_child;
        }
    }
}

/*
 * Starts the pose of a phase-based placement: phase 0 or 2 spawns the first child (approach_then_place_a),
 * phase 1 or 2 spawns the second one (approach_then_place_b, chained in front of it), each with a dust
 * effect, a random 4-in-10 variant and a target at the matching slot.
 */
void spawn_phase_child(struct Actor *obj)
{
    struct Actor *first;
    struct Actor *second;
    struct Actor *child;

    if (obj->sprite->flags.byte & 8)
    {
        switch (obj->dx)
        {
        case 0:
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            break;
        case 1:
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
            break;
        default:
            sprite_set_action((struct SpriteObj *)obj, 13, 0, 0);
            break;
        }
        set_slot_value(0x119, -1);
        if (mt19937_next() % 10 < 4)
            obj->dy = 1;
        else
            obj->dy = 0;
        first = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_A] + 8);
        second = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_B] + 8);
        if (obj->dx == 0 || obj->dx == 2)
        {
            s32 heightBias;

            effect_spawn_at(0x23A9, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            heightBias = 0;
            if (obj->dy != 0)
            {
                child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4053, obj->baseX / 0x100 - 0x1D, obj->baseY / 0x100 - 6,
                                  obj->baseZ / 0x100, ((u32)obj->sprite->mirror << 25) >> 31, 1);
                child->param9C = 1;
            }
            else
            {
                child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4051, obj->baseX / 0x100 - 0x1D, obj->baseY / 0x100 - 6,
                                  obj->baseZ / 0x100, ((u32)obj->sprite->mirror << 25) >> 31, 1);
                child->param9C = 0;
                heightBias = 0xC00;
            }
            child->state = (void (*)(struct Actor *))(void (*))approach_then_place_a;
            obj->child = child;
            ((struct Flags78Bits *)&child->flags78)->kind = 1;
            child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
            child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
            child->handler68 = (void (*)(struct Actor *))(void (*))on_arrive;
            child->anim = (const u8 *)(s32)obj->anim;
            child->owner = obj->owner;
            obj_list_push_default((struct SpriteObj *)child);
            child->handler60 = (void (*))lookup_slot_place_finish;
            child->paramA0 = obj->param9C;
            child->targetX = obj->posX - 0x2000;
            child->targetY = first->part->targetY;
            child->targetZ = obj->posZ + heightBias;
            ((struct ObjFlagBits *)&child->flags)->switchA = 1;
            child->motionSpeed = child->paramA0;
            child->motionStart = 0;
            start_motion((struct MotionObj *)child);
            child->timer = 10;
        }
        if (obj->dx == 1 || obj->dx == 2)
        {
            s32 heightBias;

            effect_spawn_at(0x23B6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            heightBias = 0;
            if (obj->dy != 0)
            {
                child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4054, obj->baseX / 0x100, obj->baseY / 0x100 + 3,
                                  obj->baseZ / 0x100, ((u32)obj->sprite->mirror << 25) >> 31, 1);
                child->param9C = 1;
            }
            else
            {
                child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4052, obj->baseX / 0x100, obj->baseY / 0x100 + 3,
                                  obj->baseZ / 0x100, ((u32)obj->sprite->mirror << 25) >> 31, 1);
                child->param9C = 0;
                heightBias = 0xC00;
            }
            child->state = (void (*)(struct Actor *))(void (*))approach_then_place_b;
            child->child = obj->child;
            obj->child = child;
            ((struct Flags78Bits *)&child->flags78)->kind = 1;
            child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
            child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
            child->handler68 = (void (*)(struct Actor *))(void (*))on_arrive;
            child->anim = (const u8 *)(s32)obj->anim;
            child->owner = obj->owner;
            obj_list_push_default((struct SpriteObj *)child);
            child->handler60 = (void (*))lookup_slot_place_finish;
            child->paramA0 = obj->param9C;
            child->targetX = obj->posX - 0x3000;
            child->targetY = second->part->targetY;
            child->targetZ = obj->posZ + heightBias;
            ((struct ObjFlagBits *)&child->flags)->switchA = 1;
            child->motionSpeed = child->paramA0;
            child->motionStart = 0;
            start_motion((struct MotionObj *)child);
            child->timer = 10;
        }
        obj->state = (void (*)(struct Actor *))(void (*))stop_when_pose_active_d;
        set_slot_value(0x8C, -1);
    }
}
