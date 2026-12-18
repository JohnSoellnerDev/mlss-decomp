/* Scene object state handlers: node chains, waves and orbits, placement on owners, and thrown-
 * object flights. */

#include "global.h"
#include "struct/action_obj.h"
#include "struct/action_part.h"
#include "struct/actor_part.h"
#include "struct/layout_node.h"
#include "struct/layout_offsets.h"
#include "struct/action_flag_bits.h"
#include "struct/action_record.h"
#include "struct/angle_step.h"
#include "struct/world.h"
#include "struct/figure.h"
#include "struct/stage_bits.h"
#include "struct/owner.h"
#include "struct/sprite.h"
#include "struct/sprite_flags11.h"
#include "action_obj.h"
#include "gfx/sprite_objects.h"
#include "scene/scene_obj_states.h"
#include "gfx/sprite_list.h"
#include "effect/particle_points.h"
#include "actor/actor_candidates.h"
#include "system/agb_main.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "struct/world_entry.h"
#include "struct/kind_bits.h"
#include "struct/scene.h"
#include "struct/actor.h"

/* Once the current animation ends: plays animation 5 or 8 (by the owner's part kind), spawns the
 * companion object 0x40A7/0x40A8 next to obj, and object 0x40A9 with a chain of 5 layout nodes
 * that obj_layout_node_chain spreads out each frame. */
void obj_spawn_part_chain(struct ActionObj *obj)
{
    struct ActionObj *companion;
    struct ActionObj *chainObj;
    struct SpriteTake *take;
    struct LayoutNode *tail;
    struct LayoutNode *node;
    s32 i;

    if (obj->record->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, (-obj->owner->part->kind != 1) ? 8 : 5, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        companion = (struct ActionObj *)obj_spawn_linked((struct PoolObj *)obj, (-obj->owner->part->kind != 1) ? 0x40A8 : 0x40A7, (struct PoolObj *)0);
        companion->posX = companion->baseX = obj->baseX - 0x1B00;
        companion->posY = companion->baseY = obj->baseY + 0x200;
        companion->posZ = companion->baseZ = obj->baseZ + 0xF00;
        companion->timer = obj->timer - 1;
        companion->state = obj_place_at_owner_target;
        ((struct Bits78 *)&companion->filler78)->hi3 = 1;
        chainObj = (struct ActionObj *)obj_spawn((struct PoolObj *)obj->part, 0x40A9, obj->baseX / 0x100 - 0xE, obj->baseY / 0x100 - 1,
                             obj->baseZ / 0x100 + 0x10, ((u32)obj->record->unk11 << 25) >> 31, 1);
        companion->child = chainObj;
        sprite_set_action((struct SpriteObj *)chainObj, 0, 0, 0);
        chainObj->state = obj_layout_node_chain;
        ((struct Bits78 *)&chainObj->filler78)->hi3 = 0;
        /* obj->chain is the list head: treat its address as a node whose next is the head */
        tail = (struct LayoutNode *)&chainObj->chain;
        take = (struct SpriteTake *)sprite_node_take();
        chainObj->take = take;
        take->record = chainObj->record;
        take->pos = tail;
        for (i = 0; i < 5; i++)
        {
            node = (struct LayoutNode *)sprite_node_alloc(chainObj->posX, chainObj->posY, chainObj->posZ);
            tail->next = node;
            tail = node;
        }
        tail->next = NULL;
        obj->state = obj_anim_6_or_9_unless_held;
    }
}

/* Places the nodes of the chain at obj+0xC evenly on the line from the part's start point (shifted by a
 * fixed offset) to its anchor: node k sits (k + 1) sixths of the way there. */
void obj_layout_node_chain(struct ActionObj *obj)
{
    struct ActionPart *part;
    struct LayoutOffsets *anchor;
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    s32 targetY;
    s32 stepX;
    s32 stepY;
    s32 stepZ;
    struct LayoutNode *node;
    s32 accX;
    s32 accY;
    s32 accZ;

    part = obj->part;
    node = (struct LayoutNode *)&part->offs;
    anchor = (struct LayoutOffsets *)((u8 *)part->unk38 + 0xC);
    baseX = node->x - 0xE00;
    targetY = node->y;
    baseY = targetY - 0x100;
    baseZ = node->z + 0x1000;
    stepX = anchor->unk4 - baseX;
    targetY += 0x100;
    stepY = anchor->unk8 - targetY;
    stepZ = anchor->unkC - baseZ;
    node = (struct LayoutNode *)((u8 *)obj + 0xC);
    if (node != 0)
    {
        accZ = stepZ;
        accY = stepY;
        accX = stepX;
        do
        {
            node->x = accX / 6 + baseX;
            node->y = accY / 6 + baseY;
            node->z = accZ / 6 + baseZ;
            node = node->next;
            accZ += stepZ;
            accY += stepY;
            accX += stepX;
        } while (node != 0);
    }
}

extern const struct AngleStep gAngleStepTable[];
extern const u16 gWaveSlotTable[];


/* Places the object on its owner's part target (whole pixels, lifted 4 units), starts a motion at speed 0x300,
 * sets the wait timer from the part's unk7D, and moves on to the state that plays the part once it has arrived. */
void obj_place_at_owner_target(struct ActionObj *obj)
{
    struct ActionPart *part = obj->owner->part;

    place_targets((struct Actor *)obj, part->targetX / 0x100, part->targetY / 0x100, part->targetZ / 0x100 + 4, 0x100);
    set_motion_start((struct Actor *)obj, 0x300);
    obj->timer = part->unk7D - 1;
    obj_list_push_default((struct SpriteObj *)obj);
    obj->callback5C = (void *)callback_return_1;
    obj->state = obj_motion_then_place_part;
    set_slot_value(0x89, -1);
}

/* While the object has no child, plays animation 6 (or 9 when the owner part's kind is not 1), holds the
 * last frame and hands over to obj_stop_anim_if_active. Does nothing while a child is attached. */
void obj_anim_6_or_9_unless_held(struct ActionObj *obj)
{
    if (obj->child == 0)
    {
        s32 kind = -obj->owner->part->kind;
        s32 anim = 6;

        if (kind != 1)
        {
            anim = 9;
        }
        sprite_set_action((struct SpriteObj *)obj, anim, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        obj->state = obj_stop_anim_if_active;
    }
}

/* Picks the object's next state from its variant: obj_anim_11_or_12 when variant is nonzero, otherwise
 * obj_anim_15_or_16. Stores it in obj->state and returns 1. */
u32 obj_choose_state_by_stored_x(struct ActionObj *obj)
{
    s32 variant = obj->variant;
    void (*next)(struct ActionObj *) = obj_anim_15_or_16;

    if (variant != 0)
    {
        next = obj_anim_11_or_12;
    }
    obj->state = next;
    return 1;
}

/* Callback that always answers 1 (done). Used as the object's callback5C when nothing else needs doing. */
u32 callback_return_1(void)
{
    return 1;
}

/*
 * Once the object's motion has finished: sets action 1, moves it to the
 * place-at-scene-offset state, and spawns its landing effect (0x20CD, plus 8
 * unless the part kind is 1). Stops song 0x89 and plays sound 0x41.
 */
void obj_motion_then_place_part(struct ActionObj *obj)
{
    u32 effectId;
    s32 partKind;

    if (step_motion((struct Actor *)obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        set_motion_from_value((struct Actor *)obj, 4);
        partKind = -obj->owner->part->kind;
        effectId = 0x20CD;
        if (partKind != 1)
        {
            effectId += 8;
        }
        effect_spawn_at(effectId, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, (struct Actor *)obj);
        obj->state = obj_place_at_scene_offset;
        sound_stop_song(0x89);
        set_slot_value(0x41, -1);
    }
}

/* Plays action 0x11, or 0x12 when the owner part's kind is not 1 (kind is negated, as the original does),
 * marks the record's animation as running and moves on to obj_anim_10_or_11_if_active. */
void obj_anim_11_or_12(struct ActionObj *obj)
{
    s32 negKind = -obj->owner->part->kind;
    s32 anim = 0x11;

    if (negKind != 1)
    {
        anim = 0x12;
    }
    sprite_set_action((struct SpriteObj *)obj, anim, 0, 0);
    ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
    obj->state = obj_anim_10_or_11_if_active;
}

/* Once the record's animation has played out (flag 0x08), hands the object back to its default action
 * and clears its state. */
void obj_stop_anim_if_active(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = 0;
    }
}

/* Starts the object's action 0xF, or 0x10 when the owner part's kind is not 1 (kind is
 * negated, as the original does), marks the record's animation as running, switches to
 * obj_anim_4_or_7_if_active and sets slot 0x89 to -1. */
void obj_anim_15_or_16(struct ActionObj *obj)
{
    s32 kind = -obj->owner->part->kind;
    s32 anim = 0xF;

    if (kind != 1)
    {
        anim = 0x10;
    }
    sprite_set_action((struct SpriteObj *)obj, anim, 0, 0);
    ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
    obj->state = obj_anim_4_or_7_if_active;
    set_slot_value(0x89, -1);
}

/* Once candidates_advance_progress is done, places obj at its part's base position in pixels (offset -0x1B, +2 and +0xF), sets the motion speed to 0x600, sets action 0, hands over to node_chain_obj_release_when_idle and stops song 0x41. */
void obj_place_at_scene_offset(struct ActionObj *obj)
{
    struct ActionObj *src;

    if (candidates_advance_progress((struct Actor *)obj) == 0)
    {
        src = (struct ActionObj *)((u8 *)obj->part + 8);
        place_targets((struct Actor *)obj, src->baseX / 0x100 - 0x1B, src->baseY / 0x100 + 2, src->baseZ / 0x100 + 0xF, 0x100);
        set_motion_start((struct Actor *)obj, 0x600);
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = node_chain_obj_release_when_idle;
        sound_stop_song(0x41);
    }
}

/* Once the record's flag bit 3 is set, plays action 0xA when the owner's part kind is -1, else 0xB,
   sets the record's mode to 1 and moves on to obj_stop_anim_if_active. */
void obj_anim_10_or_11_if_active(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        s32 negKind = -obj->owner->part->kind;
        s32 anim = 0xA;

        if (negKind != 1)
        {
            anim = 0xB;
        }
        sprite_set_action((struct SpriteObj *)obj, anim, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        obj->state = obj_stop_anim_if_active;
    }
}

/* Once the record's active flag (bit 3) is set, plays action 4 when the owner's part kind is -1, else
   action 7, marks the record's mode as 1, moves on to obj_spawn_part_chain and stops song 0x89. */
void obj_anim_4_or_7_if_active(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        s32 kind = -obj->owner->part->kind;
        s32 anim = 4;

        if (kind != 1)
        {
            anim = 7;
        }
        sprite_set_action((struct SpriteObj *)obj, anim, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        obj->state = obj_spawn_part_chain;
        sound_stop_song(0x89);
    }
}

/* State handler: steps obj's motion. Once the motion has stopped (step_motion returns 0), releases the child, then obj. */
void node_chain_obj_release_when_idle(struct ActionObj *obj)
{
    if (step_motion((struct Actor *)obj) == 0)
    {
        obj_release((struct PoolObj *)obj->child);
        obj_release((struct PoolObj *)obj);
    }
}

/* When the object's record has flag 8 set, places it on the targets at column 0x60 - dirX/2
 * and row 0x6C (dirX is 23), starts its motion, plays action 10, spawns effect 0x2669 at
 * its base position and waits for the motion to finish (obj_wait_motion_then_flags). */
void obj_place_at_slot_offset(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        obj->dirX = 0x17;
        obj->dirY = 0;
        place_targets((struct Actor *)obj, 0x60 - obj->dirX / 2, 0x6C, 0, 0x100);
        set_motion_start((struct Actor *)obj, 0x300);
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        effect_spawn_at(0x2669, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, (struct Actor *)obj);
        obj->state = obj_wait_motion_then_flags;
    }
}

/* Waits for the object's motion to finish, then starts its wave: puts it on the active list, sets its
 * callbacks and handler, zeroes the wave counters, sets the accumulator from the variant's angle step and
 * starts the first wave's song. */
void obj_wait_motion_then_flags(struct ActionObj *obj)
{
    u8 inMotion = step_motion((struct Actor *)obj);
    s32 *accum;
    u16 angleStep;

    if (inMotion == 0)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->callback58 = (void *)callback_return_0;
        obj->handler = (void (*)(struct ActionObj *))obj_link_or_cancel;
        obj->effectTimer = 0;
        accum = &obj->accum;
        angleStep = gAngleStepTable[obj->variant].step[0];
        *accum = angleStep * (obj->scale * 2 - 1);
        obj->dirY = 0;
        obj->motionSpeed = 0;
        obj->counter = 0;
        obj->state = obj_wave_step_a;
        if (gWaveSlotTable[0] != 0)
        {
            set_slot_value(gWaveSlotTable[0], -1);
        }
    }
}


extern const u16 gLevelLimitTable[][4];

/* Once the orbit progress passes the current slot's limit, stops that slot's song, moves on to the
   next slot (starting its song) and takes the next slot's angle step, signed by the direction. */
static inline void wave_next_slot(struct ActionObj *obj, s32 progress)
{
    if (progress > (gLevelLimitTable[obj->variant][obj->dirY] << 8))
    {
        if (gWaveSlotTable[obj->dirY] != 0)
        {
            sound_stop_song(gWaveSlotTable[obj->dirY]);
        }
        obj->dirY++;
        if (gWaveSlotTable[obj->dirY] != 0)
        {
            set_slot_value(gWaveSlotTable[obj->dirY], -1);
        }
        obj->accum = gAngleStepTable[obj->variant].step[obj->dirY] * (obj->scale * 2 - 1);
    }
}

/* One frame of the wave's first phase: moves the wave along its orbit, places the next wave slot (the direction depends on the scale sign), and when the 16.16 timer wraps counts a wave cycle; after six cycles the wave is removed and hands over to obj_wave_step_b. Spawns the wave's ring effect every few frames. */
void obj_wave_step_a(struct ActionObj *obj)
{
    u32 effect;
    s32 angle;

    obj_update_orbit_pos((struct Actor *)obj);
    if (obj->scale != 0)
    {
        if (obj->dirY <= 2)
        {
            wave_next_slot(obj, (obj->counter << 16) + obj->effectTimer);
        }
    }
    else
    {
        if (obj->dirY <= 2)
        {
            wave_next_slot(obj, (obj->counter << 16) - obj->effectTimer);
        }
    }
    if ((u32)(obj->effectTimer + 0xFFFF) > 0x1FFFE)
    {
        obj->effectTimer -= obj->effectTimer / 0x10000 * 0x10000;
        obj->counter++;
        if (obj->counter > 5)
        {
            effect_spawn_at(0x2697, obj->dirX / 2 + 0x19, 0x6C, 0, NULL);
            obj_list_remove((struct SpriteObj *)obj);
            obj->level = 0;
            obj->counter = 0;
            obj->accum = (obj->scale * 2 - 1) * 0x300;
            gWorld->flags2BF.bits.bit0 = 0;
            obj->state = (void (*)(struct ActionObj *))obj_wave_step_b;
            set_slot_value(0x116, -1);
        }
    }
    if (obj->motionSpeed == 0)
    {
        angle = (obj->effectTimer / 0x100) & 0xFF;
        effect = 0x2680;
        if (angle <= 0x7F)
        {
            effect -= 9;
        }
        effect_spawn_at(effect, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, (struct Actor *)obj);
        obj->motionSpeed = 4;
    }
    obj->motionSpeed--;
}

struct SpriteUnk11Bits
{
    u8 unk0 : 6;
    u8 bit6 : 1;
    u8 unk7 : 1;
};

struct SceneSignedCount
{
    u8 filler0[0x75];
    s8 count;
};


extern u32 gNodeChainStepTable[];
extern u32 gNodeChainSceneScale[];
extern u16 gNodeChainSpriteScale[];
extern u16 gPhaseLevelTable[];
extern const u16 gPhaseChanceTable[];


/* Orbit step: moves obj along its orbit (obj_update_orbit_pos). Each full lap (ground past
   +-0x10000) wraps the angle, counts the lap in timer (after two it moves on to
   obj_start_scene_move) and stops the song gWaveSlotTable gives for dy. On the first frame it
   sets the world's link callback to obj_anim1_for_slot. Every 6 frames it spawns effect 0x2677 on
   the first half of the circle (angle 0-0x7F) or 0x2680 on the second. */
void obj_wave_step_b(struct Actor *obj)
{
    u32 effect;
    s32 angle;

    obj_update_orbit_pos(obj);
    if ((u32)(obj->ground + 0xFFFF) > 0x1FFFE)
    {
        obj->ground -= obj->ground / 0x10000 * 0x10000;
        obj->timer++;
        if ((s16)obj->timer > 1)
        {
            obj->state = obj_start_scene_move;
        }
        if (gWaveSlotTable[obj->dy] != 0)
        {
            sound_stop_song(gWaveSlotTable[obj->dy]);
        }
    }
    if (obj->paramA8 == 0)
    {
        world_set_link_callback(obj_anim1_for_slot);
        obj->paramA8 = 1;
    }
    if (obj->motionSpeed == 0)
    {
        angle = (obj->ground / 0x100) & 0xFF;
        effect = 0x2680;
        if (angle <= 0x7F)
        {
            effect -= 9;
        }
        effect_spawn_at(effect, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->motionSpeed = 6; /* effect countdown */
    }
    obj->motionSpeed--;
}

/* Places obj on its orbit for this frame and advances ground by dhStep: an ellipse 0x30 px wide
   and 0x24 px high around (centerX, 0x6C), its center X swinging by dx px between 0x19 and 0x30
   as the angle goes round. */
void obj_update_orbit_pos(struct Actor *obj)
{
    s32 angle;
    s32 centerX;

    angle = (obj->ground / 0x100) & 0xFF;
    centerX = (angle - 0x40) & 0xFF;
    if (centerX <= 0x7F)
    {
        centerX = (obj->dx * (centerX & 0xFF)) / 0x80 + 0x19;
    }
    else
    {
        centerX = 0x30 - (obj->dx * ((centerX - 0x80) & 0xFF)) / 0x80;
    }
    obj->posX = (gCosineTable[angle] / 0x40) * 0x30 + (centerX << 8);
    obj->posY = (gSineTable[angle] / 0x40) * 0x24 + 0x6C00;
    obj->ground += obj->dhStep;
}

/* Once the object's sprite has finished its animation (flags12 bit 3), counts its phase down. While
 * phases are left, spawns effect 0x2700 at the object's position every 1000 frames (timer 0x3E7);
 * when the phase runs out, switches it to action 5 in sprite mode 1 and hands over to
 * obj_anim6_spawn_child. */
void obj_countdown_then_place(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->paramA8--;
        if (obj->paramA8 != 0)
        {
            if ((s16)obj->timer == 0)
            {
                effect_spawn_at(0x2700, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
                obj->timer = 0x3E7;
            }
            obj->timer--;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            obj->sprite->flags.bits.mode = 1;
            obj->state = obj_anim6_spawn_child;
        }
    }
}

struct Flag79Low
{
    u8 bit0 : 1;
    u8 rest : 7;
};

/*
 * Once the sprite's current animation has ended: plays action 6 (mode 1), spawns effect 0x270E on
 * the object and a linked child 0x4040 4 px left, 1 px down and 20 px up from where it appears. The
 * child's level comes from gPhaseLevelTable[phase] (bits 5-7 of flags78 = level - 1; level 0 sets bit
 * 0 of flags instead); it then goes to its spot by the owner (obj_place_by_owner_kind). Plays
 * sound 0x85; the object waits in obj_anim_d_if_active.
 */
void obj_anim6_spawn_child(struct Actor *obj)
{
    struct Actor *child;
    s32 x;
    s32 y;
    s32 z;

    /* bit 3 of flags12: the animation has ended */
    if (obj->sprite->flags.bits.animDone != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        effect_spawn_at(0x270E, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        child = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0x4040, (struct PoolObj *)0);
        /* positions are in 1/256 pixels */
        x = child->baseX - 0x400;
        child->baseX = x;
        child->posX = x;
        y = child->baseY + 0x100;
        child->baseY = y;
        child->posY = y;
        z = child->baseZ + 0x1400;
        child->baseZ = z;
        child->posZ = z;
        if (gPhaseLevelTable[obj->paramA8] != 0)
        {
            ((struct StageBits *)&child->flags78)->hi3 = gPhaseLevelTable[obj->paramA8] - 1;
        }
        else
        {
            ((struct Flag79Low *)&child->flags)->bit0 = 1;
        }
        obj_list_push_default((struct SpriteObj *)child);
        child->handler60 = (void *)obj_lookup_slot_or_place;
        child->state = obj_place_by_owner_kind;
        obj->state = obj_anim_d_if_active;
        set_slot_value(0x85, -1);
    }
}

/*
 * Waits for the part obj holds to land: once the part has reached its X target and its motion
 * progress (0 to 0x4000) is within four steps of the end, rolls 0-99 against
 * gPhaseChanceTable[phase]. Below it, obj throws again (action 0xF, mode 1, next phase,
 * obj_spawn_and_place_part); otherwise it misses (obj_link_owner_part). Holding nothing, obj goes
 * back to obj_place_scene_target.
 */
void obj_random_chance_or_wait(struct Actor *obj)
{
    struct Actor *part;

    part = obj->child;
    if (part == NULL)
    {
        obj->state = obj_place_scene_target;
        return;
    }
    if (part->baseX > part->posX)
    {
        return;
    }
    /* still more than four steps of motion to go */
    if ((0x4000 - part->progress) > ((part->motionStart * part->motionSpeed / 0x100) << 2))
    {
        return;
    }
    if ((u32)rand_below(100, mt19937_next()) < gPhaseChanceTable[obj->paramA8])
    {
        sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = obj_spawn_and_place_part;
        obj->paramA8++;
    }
    else
    {
        obj->state = obj_link_owner_part;
    }
}

/*
 * Throws a part (chosen by obj_random_chance_or_wait): plays action 0x10 (mode 1) and takes the part
 * the object holds, or spawns a linked 0x4040 part 4 px right, 1 px down and 40 px up from where it
 * appears, its level from gPhaseLevelTable[phase] (bits 5-7 of flags78 = level - 1; level 0 sets bit 0
 * of flags instead). The part is listed and goes to its spot by the owner (obj_place_by_owner_kind);
 * spawns effect 0x2716 on the object, plays sound 0x6A, and the object waits in obj_anim_d_if_active.
 */
void obj_spawn_and_place_part(struct Actor *obj)
{
    struct Actor *part;
    s32 x;
    s32 y;
    s32 z;

    sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
    obj->sprite->flags.bits.mode = 1;
    part = obj->child;
    if (part == NULL)
    {
        part = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0x4040, (struct PoolObj *)0);
        /* positions are in 1/256 pixels */
        x = part->baseX + 0x400;
        part->baseX = x;
        part->posX = x;
        y = part->baseY + 0x100;
        part->baseY = y;
        part->posY = y;
        z = part->baseZ + 0x2800;
        part->baseZ = z;
        part->posZ = z;
        if (gPhaseLevelTable[obj->paramA8] != 0)
        {
            ((struct StageBits *)&part->flags78)->hi3 = gPhaseLevelTable[obj->paramA8] - 1;
        }
        else
        {
            ((struct Flag79Low *)&part->flags)->bit0 = 1;
        }
    }
    obj_list_push_default((struct SpriteObj *)part);
    part->handler60 = (void *)obj_lookup_slot_or_place;
    effect_spawn_at(0x2716, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    part->state = obj_place_by_owner_kind;
    obj->state = obj_anim_d_if_active;
    set_slot_value(0x6A, -1);
}

/* A thrown part's first step: it flies to its owner's data target, 8 px left of it and 16 px
   up, at the chain speed for its kind (data->body.paramA8) with an arc of 0x50. The kind's tables also
   give data->unk124 and both sprite scales (unk4, unk6). Sets sprite bit 6 of unk11, then the
   part counts down in obj_phase_countdown. */
void obj_place_by_owner_kind(struct Actor *part)
{
    struct ActorPart *ownerData;
    struct Sprite *sprite;
    u32 kind;

    ownerData = part->owner->part;
    kind = part->part->body.paramA8;
    /* positions are in 1/256 pixels */
    place_targets(part, ownerData->targetX / 0x100 - 8, ownerData->targetY / 0x100, ownerData->targetH / 0x100 + 0x10, -1);
    set_step_and_offsets(part, gNodeChainStepTable[kind], 0x50);
    part->part->unk124 = gNodeChainSceneScale[kind];
    sprite = part->sprite;
    sprite->scale = gNodeChainSpriteScale[kind];
    sprite->unk04 = gNodeChainSpriteScale[kind];
    ((struct SpriteUnk11Bits *)&part->sprite->mirror)->bit6 = 1;
    part->paramA8 = 0;
    part->state = obj_phase_countdown;
}

/* Hit callback (handler60) of a thrown part: when `hitter` strikes it from the front (lookup_slot
   returns 0), the part flies back to its thrower's spot (4 px right, 1 px down and 40 px up from the
   object embedded at data + 8) at the chain speed for its kind, effect 0x2661 appears on the hitter,
   sprite bit 6 of unk11 is cleared and the part counts down in obj_phase_countdown. Returns
   lookup_slot's result. */
u32 obj_lookup_slot_or_place(struct Actor *part, struct Actor *hitter)
{
    u32 result;

    result = lookup_slot(part, hitter);
    if (result == 0)
    {
        struct ActorPart *data = part->part;
        struct Actor *thrower = (struct Actor *)((u8 *)data + 8);

        /* positions are in 1/256 pixels */
        place_targets(part, thrower->baseX / 0x100 + 4, thrower->baseY / 0x100 + 1, thrower->baseZ / 0x100 + 0x28, -1);
        set_step_and_offsets(part, gNodeChainStepTable[data->body.paramA8], 0x50);
        effect_spawn_at(0x2661, hitter->baseX / 0x100, hitter->baseY / 0x100, hitter->baseZ / 0x100, hitter);
        ((struct SpriteUnk11Bits *)&part->sprite->mirror)->bit6 = 0;
        part->paramA8 = result;
        part->state = obj_phase_countdown;
    }
    return result;
}

/* Once obj's animation has finished (sprite flags bit 3), starts its action 0xC and throws a
   linked pair (obj_spawn_two_linked) at each of the two objects at gWorld+0x80/+0x84 that is in
   mode 2: with both active, one pair goes at the first (offset -8,-2, motion b) and one at the
   second (8,2, motion a); with only one active, one pair goes at it. Then resets the timer, moves
   on to obj_anim_d_if_timer and plays sound 0x10E (set_slot_value). */
void obj_anim_c_link_pair(struct Actor *obj)
{
    struct Figure *first;
    struct Figure *second;
    u32 firstMode;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        first = gWorld->fig[0];
        second = gWorld->fig[1];
        firstMode = first->ctrl & 6;
        if (firstMode == 2)
        {
            if ((second->ctrl & 6) == 2)
            {
                obj_spawn_two_linked(obj, first->sprite, -8, -2, 10, firstMode, obj_place_owner_target_b);
                obj_spawn_two_linked(obj, second->sprite, 8, 2, 10, firstMode, obj_place_owner_target_a);
            }
            else
            {
                obj_spawn_two_linked(obj, first->sprite, 8, 2, 10, firstMode, obj_place_owner_target_a);
            }
        }
        else
        {
            obj_spawn_two_linked(obj, second->sprite, -8, -2, 10, 2, obj_place_owner_target_b);
        }
        obj->timer = 0;
        obj->state = obj_anim_d_if_timer;
        set_slot_value(0x10E, -1);
    }
}

/* Waiting state: eases the object's blend level toward its owner's count (two steps away, on the side
 * given by phase). When the blend reaches zero, the object is removed from the list and the owner's
 * mode counter drops by one. */
void obj_wait_blend_then_detach(struct Actor *obj)
{
    s32 count;
    s32 level;

    if ((obj->sprite->flags.byte & 0xE) == 0xA)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler5C = (void *)partner_link_update;
    }
    count = ((struct SceneSignedCount *)obj->owner)->count;
    if (obj->paramA8 != 0)
        level = count - 2;
    else
        level = count + 2;
    obj->drawDepth = level;
    if ((u8)obj_blend_position(obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj_list_remove((struct SpriteObj *)obj);
        obj->part->heldItem--;
        obj->state = obj_wait_scene_mode;
    }
}

/* Scene wait: while the scene's unkB4 flag is 0, counts the object's timer down and sets the flag to 1 when it
 * runs out. Once the flag is 1 nothing happens. Any other value starts action 3, sets the sprite's mode to 1,
 * plays sound 0x88 and moves to obj_start_anim4_if_active. */
void obj_wait_scene_b4_then_anim4(struct Actor *obj)
{
    if ((s16)obj->part->body.timer == 1)
    {
        return;
    }
    if ((s16)obj->part->body.timer == 0)
    {
        obj->timer--;
        if ((s16)obj->timer == 0)
        {
            obj->part->body.timer = 1;
        }
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = obj_start_anim4_if_active;
        set_slot_value(0x88, -1);
    }
}

/* Spawns the two halves (0x4041 and 0x4042) of a linked pair at the first one's spawn point moved
   by (dx, dy, dz) px, both owned by `owner` and running `state`. Half B draws one layer above
   obj and half A one below (phase 0 and 1); obj's data counts both as alive. A nonzero level
   is stored (minus 1) in half B's level bits. */
void obj_spawn_two_linked(struct Actor *obj, void *owner, s32 dx, s32 dy, s32 dz, s32 level, void *state)
{
    struct Actor *childA;
    struct Actor *childB;
    struct Sprite *spriteA;
    struct Sprite *spriteB;
    u16 ofsX;
    u16 ofsY;
    u16 ofsZ;
    u16 stage;
    s32 x;
    s32 y;
    s32 z;

    ofsX = dx;
    ofsY = dy;
    ofsZ = dz;
    stage = level;
    childA = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0x4041, (struct PoolObj *)0);
    childB = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0x4042, (struct PoolObj *)0);
    /* (s16)ofs << 8: whole pixels to 8.8 */
    x = childA->baseX + ((s32)(ofsX << 16) >> 8);
    childA->baseX = x;
    childB->baseX = x;
    childA->posX = x;
    childB->posX = x;
    y = childA->baseY + ((s32)(ofsY << 16) >> 8);
    childA->baseY = y;
    childB->baseY = y;
    childA->posY = y;
    childB->posY = y;
    z = childA->baseZ + ((s32)(ofsZ << 16) >> 8);
    childA->baseZ = z;
    childB->baseZ = z;
    childA->posZ = z;
    childB->posZ = z;
    childA->owner = (struct Actor *)owner;
    childB->owner = (struct Actor *)owner;
    spriteB = childB->sprite;
    spriteA = childA->sprite;
    spriteA->flags.bits.mode = 1;
    spriteB->flags.bits.mode = 1;
    childA->state = (void (*)(struct Actor *))state;
    childB->state = (void (*)(struct Actor *))state;
    /* draw layer */
    childB->drawDepth = obj->drawDepth + 1;
    childA->drawDepth = obj->drawDepth - 1;
    childB->paramA8 = 0;
    childA->paramA8 = 1;
    obj->part->heldItem += 2;
    if (stage != 0)
    {
        ((struct StageBits *)&childB->flags78)->hi3 = stage - 1;
    }
    else
    {
        ((struct Flag79Low *)&childB->flags)->bit0 = 1;
    }
    ((struct Flag79Low *)&childB->flags)->bit0 = 1;
}

/* Clamps the Y key pair (obj + 0x88, low / high s16 halves) with clamp_reflect_offsets (the result
   goes to arcHeight, the two offsets to dhStep / ground) and sets the step speed from the length of the
   X / clamped Y / Z vector: (speed << 6) / length, rounded, or 0x4000 for length 0. Clears bit 5 of
   flags. */
void obj_set_motion_from_keys(struct Actor *obj, u32 speed, u32 b)
{
    s32 out1;
    s32 out2;
    s32 x;
    s32 y;
    u32 clamped;
    s32 spanX;
    s32 spanZ;
    s32 first;
    s32 lenSq;
    s32 len;

    x = (s16)obj->targetY << 8;
    y = (s16)(obj->targetY >> 16) << 8;
    clamped = clamp_reflect_offsets(&out1, &out2, x, y, b << 8);
    obj->arcHeight = clamped;
    b = (s16)clamped;
    {
        s32 key = obj->targetX;
        s32 hi = key >> 16;
        s16 lo = key;
        spanX = hi - lo;
    }
    {
        s32 key = obj->targetZ;
        s32 hi = key >> 16;
        s16 lo = key;
        spanZ = hi - lo;
    }
    first = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((out1 * ((s32)b - (s16)obj->targetY)) / 0x40) * out1, out2 * (out2 / 0x40));
    lenSq = spanX * spanX + first * first + spanZ * spanZ;
    len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(lenSq);
    obj->motionStart = len != 0 ? MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((speed << 6) + len / 2, len) : 0x4000;
    ((struct SceneFlag79Bits *)&obj->flags)->bit5 = 0;
    obj->dhStep = out1;
    obj->ground = out2;
}


/* One step of obj's motion: progress (0 to 0x4000) grows by motionStart * motionSpeed / 0x100 and the
   position moves from the start point (low halves of targetX/88/8C, pixels) to the end point (high
   halves), y on a parabola (parabola_height) when ground is set. Past 0x3FFF obj snaps to the
   end point, gets flag 0x79 bit 5 (motion done) and 0 is returned; 1 while it is still moving. */
u32 obj_blend_position(struct Actor *obj)
{
    s32 prev;
    s32 progress;

    prev = obj->progress;
    progress = prev + (obj->motionStart * obj->motionSpeed) / 0x100;
    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress <= 0x3FFF)
    {
        /* end * t + start * (1 - t), to 1/0x100 pixels */
        obj->posX = ((obj->targetX >> 16) * progress + (s16)obj->targetX * (0x4000 - progress)) / 0x40;
        obj->posZ = ((obj->targetZ >> 16) * progress + (s16)obj->targetZ * (0x4000 - progress)) / 0x40;
        if (obj->ground == 0)
        {
            obj->posY = ((obj->targetY >> 16) * progress + (s16)obj->targetY * (0x4000 - progress)) / 0x40;
        }
        else
        {
            obj->posY = parabola_height(progress, obj->dhStep, obj->ground, (s16)obj->arcHeight << 8);
        }
        return 1;
    }
    obj->posX = (s16)(obj->targetX >> 16) << 8;
    obj->posY = (s16)(obj->targetY >> 16) << 8;
    obj->posZ = (s16)(obj->targetZ >> 16) << 8;
    ((struct SceneFlag79Bits *)&obj->flags)->bit5 = 1;
    return 0;
}

/* If the object's sprite is active (flags12 bit 3), play action 4 and arm a
 * 32-frame timer; obj_timer_anim5 then plays action 5 when it runs out. */
void obj_start_anim4_if_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->timer = 0x20;
        obj->state = obj_timer_anim5;
    }
}

/* Waits while the scene's mode byte is nonzero; once it is 0, waits 16 frames and then runs obj_wait_scene_b4_then_anim4. */
void obj_wait_scene_mode(struct Actor *obj)
{
    if (obj->part->heldItem == 0)
    {
        obj->timer = 0x10;
        obj->state = obj_wait_scene_b4_then_anim4;
    }
}

/* Places obj at its owner's target point (x and y in whole pixels, z from obj's own position), starts
   the motion from keys 0x380 / 0xA4 and waits in obj_wait_blend_then_detach. The _b variant uses
   motion keys 0x280 / 0x3C. */
void obj_place_owner_target_a(struct Actor *obj)
{
    place_targets(obj, obj->owner->part->targetX / 0x100, obj->owner->part->targetY / 0x100, obj->baseZ / 0x100, 0x100);
    obj_set_motion_from_keys(obj, 0x380, 0xA4);
    obj->state = obj_wait_blend_then_detach;
}

/* Places the object at its owner's target point (targets are 8.8 fixed point, so /0x100 gives
 * pixels; the object keeps its own Z), starts a 0x280-speed move of 0x3C frames, and then waits
 * for the blend to finish and detaches. The _a variant moves at 0x380 for 0xA4 frames. */
void obj_place_owner_target_b(struct Actor *obj)
{
    place_targets(obj, obj->owner->part->targetX / 0x100, obj->owner->part->targetY / 0x100, obj->baseZ / 0x100, 0x100);
    obj_set_motion_from_keys(obj, 0x280, 0x3C);
    obj->state = obj_wait_blend_then_detach;
}

/* While the object's timer is running, switches it to action 0xD, holds the sprite's last frame
 * (mode 1) and moves on to obj_anim_stop_timer_up. Does nothing when the timer is zero. */
void obj_anim_d_if_timer(struct Actor *obj)
{
    if ((s16)obj->timer != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = obj_anim_stop_timer_up;
    }
}

/* Counts the scene object's phase down each frame. Phase 0 spawns effect 0x264C at the object's position (in 0x100 units,
   one unit less in y and z) and restarts the count at 4. Once the object's motion is done (flags bit 5), it is
   released and its state cleared. */
void obj_phase_countdown(struct Actor *obj)
{
    if (obj->paramA8 == 0)
    {
        effect_spawn_at(0x264C, obj->baseX / 0x100, obj->baseY / 0x100 - 1, obj->baseZ / 0x100 - 1, obj);
        obj->paramA8 = 4;
    }
    obj->paramA8--;
    step_motion(obj);
    if (obj->flags & 0x20)
    {
        obj_release((struct PoolObj *)obj);
        obj->state = 0;
    }
}

/* Once the world's unk40 flag is clear, places the object on the scene's target point (the data's
 * target in pixels), starts its motion and action 2, and hands it on to obj_release_when_idle_a.
 * It also clears slot 0x11B. */
void obj_place_scene_target(struct Actor *obj)
{
    if (gWorld->unk40 == 0)
    {
        place_targets(obj, obj->part->targetX / 0x100, obj->part->targetY / 0x100, obj->part->targetH / 0x100, 0x100);
        set_motion_start(obj, 0x400);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = obj_release_when_idle_a;
        set_slot_value(0x11B, -1);
    }
}

/* Once the object is no longer held, resolves its contact with its owner (code 0x13 when the
 * owner's slot is set, else 0x12), sets its jumpInit timer to 0x1B45 and moves it on to
 * obj_place_scene_target. Plays song 0xAD at its last volume. */
void obj_link_owner_part(struct Actor *obj)
{
    if (obj->child == 0)
    {
        resolve_contact_action((struct PartnerObj *)obj->owner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posZ / 0x100, obj->owner->part->slot != -1 ? 0x13 : 0x12);
        obj->jumpInit = 0x1B45;
        obj->state = obj_place_scene_target;
        set_slot_value(0xAD, -1);
    }
}

/* Once the object's sprite is active (flags12 bit 3), plays action 0xD, sets the sprite's mode to 1 and moves
   on to obj_anim_e_if_active. */
void obj_anim_d_if_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = obj_anim_e_if_active;
    }
}

/* Plays action 1 on the scene object with the image that matches its slot (0x2057 unless the slot
 * is -1, which uses 0x2028), then makes the state a no-op. */
void obj_anim1_for_slot(struct Actor *obj)
{
    if (-obj->part->slot != 1)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0x2057, 0);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0x2028, 0);
    }
    obj->state = callback_noop;
}

/* Sets the link callback of the world's two figures (gWorld->fig[0] and fig[1], if any) that are in motion state 2
 * (bits 1-2 of ctrl); the others keep their callback. */
void world_set_link_callback(void (*callback)(struct Actor *obj))
{
    struct Figure *linked = gWorld->fig[0];
    if ((linked->ctrl & 6) == 2)
    {
        linked->linkCallback = callback;
    }
    linked = gWorld->fig[1];
    if (linked != 0 && (linked->ctrl & 6) == 2)
    {
        linked->linkCallback = callback;
    }
}

/* Returns the link slot that obj can use. When there is none, obj's state becomes obj_place_scene_anim_c
 * (it is placed in the scene instead) and 0 is returned. */
u32 obj_link_or_cancel(struct Actor *obj)
{
    u32 slot = lookup_link_slot(obj);
    if (slot != 0)
    {
        return slot;
    }
    obj->state = obj_place_scene_anim_c;
    return 0;
}

/* Empty callback for a scene object's handler slot: does nothing and returns 0. */
u32 callback_return_0(struct Actor *obj)
{
    return 0;
}

/* Starts the scene move: sets the target to the data's target position (16.16 fixed point, so
 * divided by 0x100 to whole pixels), starts the motion at rate 0x300, resets the phase and hands
 * over to obj_idle_anim_b_part. */
void obj_start_scene_move(struct Actor *obj)
{
    place_targets(obj, obj->part->targetX / 0x100, obj->part->targetY / 0x100, obj->part->targetH / 0x100, 0x100);
    set_motion_start(obj, 0x300);
    obj->paramA8 = 0;
    obj->state = obj_idle_anim_b_part;
}

/* State entry: switches the object to obj_place_fixed_a and clears the scene's mode byte
 * (data->heldItem), then returns 1 to go on. */
u32 sprite_state_pair_c(struct Actor *obj)
{
    obj->state = obj_place_fixed_a;
    obj->part->heldItem = 0;
    return 1;
}

u32 obj_start_stored_xy(struct Actor *obj)
{
    /* Step handler: hands the object over to obj_place_stored_xy at normal speed (0x100). */
    obj->state = obj_place_stored_xy;
    obj->motionSpeed = 0x100;
    return 1;
}

/* Entry step: moves the actor into obj_anim9_slot_value, which plays sprite action 9 and clears slot 0x86. */
u32 obj_start_anim9(struct Actor *obj)
{
    obj->state = obj_anim9_slot_value;
    return 1;
}

/* Counts the object's timer down. When it reaches zero, starts animation 5, sets the sprite's mode
 * bits to 1, moves on to obj_anim6_owner_flag and sets slot 0xA3 to -1. */
void obj_timer_anim5(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = obj_anim6_owner_flag;
        set_slot_value(0xA3, -1);
    }
}

/* Once the sprite's flag 8 is set (its animation has finished), counts the timer up, stops the
 * sprite's action (-1) and moves the object to obj_place_scene_hold. */
void obj_anim_stop_timer_up(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->timer++;
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = obj_place_scene_hold;
    }
}

/* Sends obj to the fixed spot (138, 108) at height 0, starts its motion at speed 0x380 and plays
   action 0xA. Then it waits in obj_idle_anim_b and clears slot 0x11B. */
void obj_place_fixed_a(struct Actor *obj)
{
    place_targets(obj, 0x8A, 0x6C, 0, 0x100);
    set_motion_start(obj, 0x380);
    sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
    obj->state = obj_idle_anim_b;
    set_slot_value(0x11B, -1);
}

/* Steps the object's motion (step_motion returns 1 while it is still moving). Once the motion is done,
   clears the sprite action, drops the state handler and stops song 0x11B. */
void obj_release_when_idle_a(struct Actor *obj)
{
    u8 moving = step_motion(obj);
    if (moving == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = 0;
        sound_stop_song(0x11B);
    }
}

/* Once the object's sprite is active (flags12 bit 3), plays action 0xE with its default image and moves
 * on to obj_random_chance_or_wait. */
void obj_anim_e_if_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
        obj->state = obj_random_chance_or_wait;
    }
}

/* Scene state: places the object at the position stored in its param9C/paramA0 words, starts its motion
 * at 0x300, plays action 2, sets slot 0x11B to -1, and moves on to obj_idle_anim_3. */
void obj_place_stored_xy(struct Actor *obj)
{
    place_targets(obj, obj->param9C, obj->paramA0, 0, 0x100);
    set_motion_start(obj, 0x300);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = obj_idle_anim_3;
    set_slot_value(0x11B, -1);
}

/* Idle state: does nothing each frame. obj_anim1_for_slot parks the object here after it starts its animation. */
void callback_noop(struct Actor *obj)
{
}

/* Scene state: places the object at its data's target point (each coordinate divided by 0x100),
   sets its motion start to 0x300, plays action 0xC, and moves on to obj_release_when_idle_c. */
void obj_place_scene_anim_c(struct Actor *obj)
{
    place_targets(obj, obj->part->targetX / 0x100, obj->part->targetY / 0x100, obj->part->targetH / 0x100, 0x100);
    set_motion_start(obj, 0x300);
    sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
    obj->state = obj_release_when_idle_c;
}

/* Once the object's step motion has finished, it switches to action 0xB and spawns effect 0x2689 at its
 * position. The first time it gets here (while the world is not busy) it registers obj_detach_from_scene as
 * the world's link callback, then waits in obj_wait_world_then_flags. */
void obj_idle_anim_b_part(struct Actor *obj)
{
    if (step_motion(obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        if (gWorld->unk40 == 0)
        {
            if (obj->paramA8 == 0)
            {
                world_set_link_callback(obj_detach_from_scene);
                obj->paramA8 = 1;
            }
        }
        effect_spawn_at(0x2689, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = obj_wait_world_then_flags;
    }
}

/* Plays sprite animation 9 on obj, switches it to obj_place_at_slot_offset, and plays sound 0x86. */
void obj_anim9_slot_value(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_place_at_slot_offset;
    set_slot_value(0x86, -1);
}

/* Once the sprite's flags12 bit 3 is set, starts action 6 and sets the sprite's mode to 1. Then sets
 * bit 7 of the owner's mode to whether the owner's data key (unkF6) is zero, and moves the object on
 * to obj_move_toward_owner. */
void obj_anim6_owner_flag(struct Actor *obj)
{
    struct Actor *owner;
    u8 *ownerFlags;
    s32 flag;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        owner = obj->owner;
        flag = 0;
        if (owner->part->hp == 0)
        {
            flag = 1;
        }
        ownerFlags = &owner->mode;
        flag = flag << 7;
        *ownerFlags = (*ownerFlags & 0x7F) | flag;
        obj->state = obj_move_toward_owner;
    }
}

/* If nothing holds this object, place it at its target (the data's targets are 8.8 fixed point,
 * so divide by 0x100 for pixels), start its move, play its action 0xA, and hand it over to
 * obj_release_when_idle_b. */
void obj_place_scene_hold(struct Actor *obj)
{
    if (obj->child == 0)
    {
        place_targets(obj, obj->part->targetX / 0x100, obj->part->targetY / 0x100, obj->part->targetH / 0x100, 0x100);
        set_motion_start(obj, 0x400);
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        obj->state = obj_release_when_idle_b;
        set_slot_value(0x11B, -1);
    }
}

/* Waits for the object's step motion to finish. Then it plays action 0xB, sets the sprite's mode
 * to 1, hands over to obj_anim_c_link_pair and stops song 0x11B (the one obj_place_fixed_a started). */
void obj_idle_anim_b(struct Actor *obj)
{
    if (step_motion(obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = obj_anim_c_link_pair;
        sound_stop_song(0x11B);
    }
}

/* Idle step 3 of a scene object: while its motion runs it does nothing; once step_motion is done it plays
   sprite action 3, sets the sprite's mode to 1, hands over to obj_place_part_timer and stops song 0x11B. */
void obj_idle_anim_3(struct Actor *obj)
{
    if (step_motion(obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = obj_place_part_timer;
        sound_stop_song(0x11B);
    }
}

/* Detaches the object from the scene: stops its sprite action, clears its state and unlinks it from
 * the world's link list (partner_link_update with 0xFF). Also the world's link callback once the
 * world is free (see obj_wait_world_then_flags). */
void obj_detach_from_scene(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
    obj->state = 0;
    partner_link_update((struct PartnerObj *)((u8 *)gWorld->slots[0] + 8), (struct PartnerObj *)obj, 0xFF);
}

/* Steps the object's motion; once the motion has finished, drops its sprite action and state. */
void obj_release_when_idle_c(struct Actor *obj)
{
    u8 moving = step_motion(obj);
    if (moving == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = 0;
    }
}

/* Waits in the idle-after-motion state. obj->phase bit 0 means obj_detach_from_scene is registered as the
   world's link callback (done once the world is free); bit 1 means the sprite's finished flag (8) was
   seen and action -1 was set. With both set (phase 3), the object clears its state. */
void obj_wait_world_then_flags(struct Actor *obj)
{
    if (gWorld->unk40 == 0)
    {
        if (((u8)(obj->paramA8 ^ 1) & 1) != 0)
        {
            world_set_link_callback(obj_detach_from_scene);
            obj->paramA8 |= 1;
        }
    }
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->paramA8 |= 2;
    }
    if (obj->paramA8 > 2)
    {
        obj->state = 0;
    }
}

/* Follows the owner: while the owner is not flagged 0x80 and is at or above this object, links it to the owner
   (partner_link_update, value 0xFF). When this object's sprite has finished, spawns effect 0x2764 where it is,
   releases it and plays sounds 0x88 and 0xA3. */
void obj_move_toward_owner(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    if ((owner->mode & 0x80) == 0)
    {
        if (owner->baseZ <= obj->baseZ)
        {
            partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)owner, 0xFF);
        }
    }
    if (obj->sprite->flags.byte & 8)
    {
        effect_spawn_at(0x2764, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj_release((struct PoolObj *)obj);
        set_slot_value(0x88, -1);
        set_slot_value(0xA3, -1);
    }
}

/* Steps the object's motion (step_motion returns 1 while it is still moving). Once the motion is done,
   clears the sprite action, drops the state handler and stops song 0x11B. */
void obj_release_when_idle_b(struct Actor *obj)
{
    u8 moving = step_motion(obj);
    if (moving == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = 0;
        sound_stop_song(0x11B);
    }
}

/* Once the part's sprite has its flag 8 set (its animation has reached the end), the part plays
 * action 4 and spawns effect 0x2700 at its own tile position (positions are 8.8 fixed point, so
 * they divide by 0x100). Then it starts counting down in obj_countdown_then_place and sets slot
 * 0x116 to -1. */
void obj_place_part_timer(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        effect_spawn_at(0x2700, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0;
        obj->paramA8 = 4;
        obj->state = obj_countdown_then_place;
        set_slot_value(0x116, -1);
    }
}

/* Starts obj's move (speed 0x100, action 0x19) to a spot beside its owner's target position:
 * 0x2E pixels right and 2 up when obj's data modeByte is set, 0x40 pixels right otherwise.
 * The spot's x is kept in dx, and obj_track_scene_part runs the move. */
void obj_set_scene_state(struct Actor *obj)
{
    struct ActorPart *ownerData;

    ownerData = obj->owner->part;
    if (obj->part->heldItem != 0)
    {
        obj->dx = ownerData->targetX / 0x100 + 0x2E;
        place_targets(obj, ownerData->targetX / 0x100 + 0x2E, ownerData->targetY / 0x100 - 2, ownerData->targetH / 0x100, 0x100);
    }
    else
    {
        obj->dx = ownerData->targetX / 0x100 + 0x40;
        place_targets(obj, ownerData->targetX / 0x100 + 0x40, ownerData->targetY / 0x100, ownerData->targetH / 0x100, 0x100);
    }
    set_motion_start(obj, 0x100);
    sprite_set_action((struct SpriteObj *)obj, 0x19, 0, 0);
    obj->paramA8 = 0;
    obj->state = obj_track_scene_part;
}

/* Runs the move obj_set_scene_state started: while obj's x still differs from its move's packed x
 * (targetX, compared above the low byte), it leaves a trail effect every 10 frames, 0x297A left of
 * the destination x (dx) and 0x2971 from there on. When step_motion finishes the move, obj
 * starts action modeByte + 4 and waits in obj_anim_mode5_timer3. */
void obj_track_scene_part(struct Actor *obj)
{
    s32 trailEffect;

    if ((obj->targetX & 0xFFFFFF00) != (obj->baseX & 0xFFFFFF00))
    {
        if (obj->paramA8 == 0)
        {
            if (obj->baseX / 0x100 < obj->dx)
            {
                trailEffect = 0x297A;
            }
            else
            {
                trailEffect = 0x2971;
            }
            effect_spawn_at(trailEffect, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            obj->paramA8 = 10;
        }
        obj->paramA8--;
    }
    if (step_motion(obj) == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, obj->part->heldItem + 4, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = (void (*)(struct Actor *))obj_anim_mode5_timer3;
    }
}

/* Once the sprite's animation has finished, counts the timer down. At zero it starts animation 6 for the object's mode, spawns the matching effect (0x18A6, or 0x18BA when mode is not 0), stops song 0x8A, sets slot 0x119 and moves on to obj_place_part_mode_anim7. */
void obj_timer_anim_6(struct Actor *obj)
{
    s32 modeByte;
    s32 effectId;

    if (obj->sprite->flags.byte & 8)
    {
        obj->timer--;
        if ((s16)obj->timer == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, obj->part->heldItem + 6, 0, 0);
            obj->sprite->flags.bits.mode = 1;
            obj->sprite->animSpeed = 6;
            modeByte = obj->part->heldItem;
            effectId = 0x18A6;
            if (modeByte != 0)
            {
                effectId += 0x14;
            }
            effect_from_table_obj(obj, effectId);
            obj->handler60 = obj_link_flag_set;
            obj->state = obj_place_part_mode_anim7;
            sound_stop_song(0x8A);
            set_slot_value(0x119, -1);
        }
    }
}

/* Scene object after obj_timer_anim_6, once its sprite is shown (flags12 bit 3): plays action
 * modeByte + 7, spawns effect 0x27F5 at its position (0x2803 when modeByte is set), clears slot 0x55
 * and goes on to obj_scene_move_or_stop. */
void obj_place_part_mode_anim7(struct Actor *obj)
{
    s32 mode;
    s32 effect;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, obj->part->heldItem + 7, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->sprite->animSpeed = 0x10;
        mode = obj->part->heldItem;
        effect = 0x27F5;
        if (mode != 0)
        {
            effect += 0xE;
        }
        effect_spawn_at(effect, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = obj_scene_move_or_stop;
        set_slot_value(0x55, -1);
    }
}

/*
 * When the sprite's flags12 has 0x08 set: if param9C is set, the object moves to its data's
 * target (rounded to whole pixels, scale 0x100) at speed 0x200 with action 0x19 and waits in
 * obj_phase_wait_idle. Otherwise it stops (action -1) and clears its state.
 */
void obj_scene_move_or_stop(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        if (obj->param9C != 0)
        {
            place_targets(obj, obj->part->targetX / 0x100, obj->part->targetY / 0x100, obj->part->targetH / 0x100, 0x100);
            set_motion_start(obj, 0x200);
            sprite_set_action((struct SpriteObj *)obj, 0x19, 0, 0);
            obj->paramA8 = 0;
            obj->state = (void (*)(struct Actor *))obj_phase_wait_idle;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
            obj->state = 0;
        }
    }
}

#define EFFECT_MOTION_TRAIL 0x297A /* effect_spawn_at type left behind every 10 frames of a motion */

struct ListItem
{
    u8 filler0[0x04];
    struct Sprite *sprite;
    u8 filler8[0xD8 - 0x08];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 fillerE4[0x110 - 0xE4];
    u8 flags110;
};

struct ItemFlags110
{
    u8 filler0[0x110];
    u8 lo6 : 6;
    u8 mirror : 1;
    u8 bit7 : 1;
};



/* Throw: once the windup animation ends (sprite event flag 8), plays action 0x18 and spawns
 * the thrown object 0x403E 12 px back, 2 px down and 48 px up from the thrower (positions are
 * 24.8 fixed point). It flies to the scene target (obj_setup_motion_from_scene) and checks
 * contact through obj_query_contact_step. Also spawns effect 0x28F8 and plays sound 0xA0. */
void obj_spawn_child(struct Actor *obj)
{
    struct Actor *thrown;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x18, 0, 0);
        thrown = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0x403E, (struct PoolObj *)0);
        thrown->baseX = thrown->baseX - 0xC00;
        thrown->posX = thrown->baseX;
        thrown->baseY = thrown->baseY + 0x200;
        thrown->posY = thrown->baseY;
        thrown->baseZ = thrown->baseZ + 0x3000;
        thrown->posZ = thrown->baseZ;
        thrown->motionSpeed = 0x100;
        thrown->state = (void (*)(struct Actor *))obj_setup_motion_from_scene;
        ((struct KindBits *)&thrown->flags78)->kind = 2;
        obj_list_push_default((struct SpriteObj *)thrown);
        thrown->handler5C = (void (*)(struct Actor *))obj_query_contact_step;
        effect_spawn_at(0x28F8, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_stop_anim_clear_cb;
        set_slot_value(0xA0, -1);
    }
}

/* Starts a thrown object's flight (spawned by obj_spawn_child) to the target of its scene's
 * owner: lands at the target's x/y at height 8, starting from the object's current spot. The flight
 * takes one frame per 1.8 px of ground distance (frames in dh, the whole-pixel dx/dy
 * in slot/dy, the start in rate/Y/Z), with a vertical speed of 4 px in arcHeight; phase gets
 * baseZ / frames^2, at least 2 in magnitude. Then obj_motion_step_a flies it frame by frame. */
void obj_setup_motion_from_scene(struct Actor *obj)
{
    struct ActorPart *target;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 frames;
    s32 fall;
    s32 *phase;

    target = obj->part->body.owner->part;
    obj->targetX = target->targetX;
    obj->targetY = target->targetY;
    obj->targetZ = 0x800;
    obj->rate = obj->baseX / 0x100;
    obj->unk1E = obj->baseY / 0x100;
    obj->subTimer = obj->baseZ / 0x100;
    dx = obj->targetX - obj->baseX;
    dy = obj->targetY - obj->baseY;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    frames = dist / 0x1CC;
    fall = obj->baseZ / (frames * frames);
    phase = (s32 *)&obj->paramA8;
    if (fall <= 1)
    {
        if (fall < -1)
            *phase = -fall;
        else
            *phase = 2;
    }
    else
    {
        *phase = fall;
    }
    obj->dx = dx / 0x100;
    obj->dy = dy / 0x100;
    obj->dh = frames;
    obj->timer = 0;
    obj->arcHeight = 0x400;
    obj->drawDepth = ((struct WorldEntry *)target)->level7D - 10;
    obj->state = (void (*)(struct Actor *))obj_motion_step_a;
}

/* One frame of a thrown object's flight (set up by obj_setup_motion_from_scene): x/y move in a
 * straight line from rate/unk1E by slot/dy over dh frames, the height rises by
 * arcHeight under gravity 0xCC a frame, and the sprite spins (unkC += 0xB4C). On reaching height 8 px it
 * bounces back up at 2/3 of its speed with sound 0x2F; once it is 32 px past the screen's left edge
 * it is released. */
void obj_motion_step_a(struct Actor *obj)
{
    obj->posX = (((s32)obj->dx * (s16)obj->timer) << 8) / obj->dh + ((s32)obj->rate << 8);
    obj->posY = (((s32)obj->dy * (s16)obj->timer) << 8) / obj->dh + ((s32)(s16)obj->unk1E << 8);
    obj->posZ += *(s16 *)&obj->arcHeight;
    obj->arcHeight = (u16)obj->arcHeight - 0xCC;
    obj->sprite->rotation += 0xB4C;
    obj->timer += 1;
    if (obj->posZ <= 0x800)
    {
        obj->posZ = 0x800;
        *(s16 *)&obj->arcHeight = (-((*(s16 *)&obj->arcHeight) << 8)) / 0x180;
        set_slot_value(0x2F, -1);
    }
    if (obj->posX / 0x100 <= -0x20)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* One frame of a thrown object's flight back:
 * x/y move in a straight line from rate/unk1E by slot/dy over dh frames, the sprite
 * spins back (unkC -= 0xB4C) and the timer counts up. On the last frame it lands on targetX/targetY and
 * hands over to obj_place_sprite_part. */
void obj_motion_step_b(struct Actor *obj)
{
    obj->posX = (((s32)obj->dx * (s16)obj->timer) << 8) / obj->dh + ((s32)obj->rate << 8);
    obj->posY = (((s32)obj->dy * (s16)obj->timer) << 8) / obj->dh + ((s32)(s16)obj->unk1E << 8);
    obj->sprite->rotation -= 0xB4C;
    obj->timer++;
    if (obj->dh <= (s16)obj->timer)
    {
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->state = (void (*)(struct Actor *))obj_place_sprite_part;
    }
}

/* Last step of a thrown object's flight back (obj_motion_step_b): the world slot param9C names gets
 * its part back. The part's object (embedded at +8 of the slot's item) takes the item's mirror bit
 * and its target spot, stops its animation (action -1) and refreshes its sprite. Then effect 0x2900
 * appears on the thrown object, it is released, and sound 0xAD plays. */
void obj_place_sprite_part(struct Actor *obj)
{
    struct ListItem *item;
    struct Actor *part;
    s32 none;

    item = (struct ListItem *)gWorld->slots[obj->param9C];
    part = (struct Actor *)&item->filler8;
    ((struct SpriteFlags11 *)item->sprite)->mirror = ((struct ItemFlags110 *)item)->mirror;
    part->posX = item->targetX;
    part->posY = item->targetY;
    part->posZ = item->targetZ;
    none = -1;
    sprite_set_action((struct SpriteObj *)part, none, none, 0);
    sprite_entry_update((struct SpriteEnt *)part->sprite);
    effect_spawn_at(0x2900, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj_release((struct PoolObj *)obj);
    obj->state = NULL;
    set_slot_value(0xAD, none);
}

/* Contact callback of a thrown child object: returns query_contact's result while it has one.
   Otherwise the object is put on the ground (height 0x800, no vertical speed) and, for slots
   above 2, a part is placed into its slot from the world's motion table; the object then flies
   from its position to that part's target in a straight line (one step per 0x280 of distance,
   in 24.8 fixed point) through obj_motion_step_b. */
u32 obj_query_contact_step(struct Actor *obj, struct Actor *other, u32 kind)
{
    struct Actor *part;
    u8 *table;
    struct MotionEntry *motion;
    s32 slot;
    s32 dx;
    s32 dy;
    s32 steps;
    s32 q;
    s32 *phase;
    u32 contact;
    s32 dist;

    contact = query_contact(obj, other, kind);
    if (contact != 0)
    {
        return contact;
    }
    obj->posZ = 0x800;
    obj->arcHeight = contact;
    slot = obj->param9C;
    if (slot > 2)
    {
        table = gWorld->unk1C;
        motion = &((struct MotionEntry (*)[6])gRomMotionTable[0])[table[1]][slot];
        part = (struct Actor *)place_part_in_slot(slot, *(u16 *)(table + (slot << 2) + 8),
            motion->x, motion->y, motion->z, motion->flag, contact);
        ((u8 *)part)[0x7E] |= 6;
        gWorld->unk5 -= 1;
        obj->targetX = ((struct ListItem *)part)->targetX;
        obj->targetY = ((struct ListItem *)part)->targetY;
        obj->targetZ = ((struct ListItem *)part)->targetZ;
        obj->rate = obj->baseX / 0x100;
        obj->unk1E = obj->baseY / 0x100;
        dx = obj->targetX - obj->baseX;
        dy = obj->targetY - obj->baseY;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
        steps = dist / 0x280;
        q = obj->baseZ / (steps * steps);
        phase = (s32 *)&obj->paramA8;
        if (q <= 1)
        {
            if (q < -1)
                *phase = -q;
            else
                *phase = 2;
        }
        else
        {
            *phase = q;
        }
        obj->dx = dx / 0x100;
        obj->dy = dy / 0x100;
        obj->dh = steps;
        obj->timer = 0;
        obj->part->heldItem = 1;
        obj->state = (void (*)(struct Actor *))obj_motion_step_b;
    }
    return 0;
}

/* Callback: when the sprite's mode has bit 3 (0x8) set, stops the object's animation and clears its callback. */
void obj_stop_anim_clear_cb(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = NULL;
    }
}

/* Looks for a link slot between obj and other. If there is none, marks other's part as busy (bit 7 of its
   body's mode and bit 5 of its flags77), sends obj to obj_scene_move_or_stop to wait, and returns 0; otherwise
   returns the slot it found. */
u32 obj_link_flag_set(struct Actor *obj, struct Actor *other)
{
    s32 frame = 0x10;
    u32 slot;
    u8 *part;

    slot = lookup_link_slot(obj, other);
    if (slot == 0)
    {
        part = (u8 *)other->part;
        *(part + 0x7E) |= 0x80; /* body.mode */
        *(part + 0x7F) |= 0x20; /* body.flags77 */
        obj->state = (void (*)(struct Actor *))obj_scene_move_or_stop;
        obj->sprite->animSpeed = frame;
        return 0;
    }
    return slot;
}

/* Waits out a motion. While it runs, the object leaves a trail effect every 10 frames; when the
   motion ends it goes back to its default sprite action and drops its callback. */
void obj_phase_wait_idle(struct Actor *obj)
{
    u32 moving;

    if ((u32)obj->paramA8 == 0)
    {
        effect_spawn_at(EFFECT_MOTION_TRAIL, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->paramA8 = 10;
    }
    obj->paramA8 -= 1;
    moving = step_motion(obj);
    if (moving == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = NULL;
    }
}

/* Once the sprite's mode bit 3 is set: starts the action for the scene's mode (+ 5), sets the
 * timer to 3, moves on to obj_timer_anim_6 and sets slot 0x8A to -1. */
void obj_anim_mode5_timer3(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, obj->part->heldItem + 5, 0, 0);
        obj->timer = 3;
        obj->state = (void (*)(struct Actor *))obj_timer_anim_6;
        set_slot_value(0x8A, -1);
    }
}

/* Sprite state step: switches the object's callback to obj_anim_slot_15_16, clears the scene's mode
 * to 0, and returns 1 for the caller's state machine. */
u32 sprite_state_chain_f(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_anim_slot_15_16;
    obj->part->heldItem = 0;
    return 1;
}

/* Sprite state: hands the object over to obj_set_scene_state and puts its scene into mode 4. Returns 1. */
u32 sprite_state_scene_mode4(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_set_scene_state;
    obj->part->heldItem = 4;
    return 1;
}

/* Scene state 0: hands the object to obj_set_scene_state each frame and sets its scene's mode to 0. Returns 1. */
u32 sprite_state_scene_mode0(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_set_scene_state;
    obj->part->heldItem = 0;
    return 1;
}

/* Plays animation 0x16 when the owner's target has its slot bit set (the inverted slot is non-zero),
 * otherwise 0x15, holds it for 2 frames and then runs obj_timer_countdown_anim17. */
void obj_anim_slot_15_16(struct Actor *obj)
{
    u32 slot = (u16)~((struct Owner *)obj->owner)->entry->slot;
    u32 anim;

    anim = 0x15;
    if (slot != 0)
    {
        anim = 0x16;
    }
    sprite_set_action((struct SpriteObj *)obj, anim, 0, 0);
    obj->timer = 2;
    obj->state = (void (*)(struct Actor *))obj_timer_countdown_anim17;
}

/* Once the sprite's mode bit 3 is set (its animation is playing), counts obj->timer down to zero,
   then starts animation 0x17, sets the sprite mode to 1 and hands the object over to obj_spawn_child. */
void obj_timer_countdown_anim17(struct Actor *obj)
{
    u16 timer;

    if (obj->sprite->flags.byte & 8)
    {
        timer = (s16)obj->timer;
        if ((s16)obj->timer != 0)
        {
            obj->timer = timer - 1;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0x17, 0, 0);
            obj->sprite->flags.bits.mode = 1;
            obj->state = (void (*)(struct Actor *))obj_spawn_child;
        }
    }
}
