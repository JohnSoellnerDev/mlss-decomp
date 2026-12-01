#include "global.h"
#include "ram_routines.h"

struct LayoutNode
{
    struct LayoutNode *next;
    s32 x;
    s32 y;
    s32 z;
};

struct LayoutOffsets
{
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
};

struct ActionPart
{
    u8 filler0[0x14];
    struct LayoutOffsets offs;
    u8 filler24[0x38 - 0x24];
    struct LayoutNode *unk38;
    u8 filler3C[0x7D - 0x3C];
    u8 unk7D;
    u8 filler7E[0xD8 - 0x7E];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler0E4[0xEC - 0xE4];
    s16 kind;
    u8 filler0EE[0x113 - 0xEE];
    u8 animFlag113;
    u8 filler114[0x11E - 0x114];
    u16 flags;
};

struct ActionRecord
{
    u8 filler0[0x12];
    u8 flags;
    u8 filler13[0x16 - 0x13];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 filler1F;
    u8 display;
    u8 unk21;
    u8 filler22;
    u8 unk23;
};

struct ActionFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 high : 4;
};

struct ActionObj
{
    u8 filler0[0x08];
    struct ActionRecord *record;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posZ;
    s16 unk1C;
    s16 unk1E;
    u8 filler20[0x28 - 0x20];
    struct ActionPart *part;
    struct ActionObj *owner;
    struct ActionObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActionObj *);
    u8 filler50[0x58 - 0x50];
    void *callback58;
    void *callback5C;
    void (*handler)(struct ActionObj *);
    u8 filler64[0x75 - 0x64];
    u8 timer;
    u8 ownerFlags;
    u8 markerFlags;
    u8 filler78;
    u8 childFlags;
    u8 filler7A[0x7C - 0x7A];
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
    s32 link;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler90[0x92 - 0x90];
    u16 effectCount;
    s32 accum;
    s32 effectTimer;
    s32 variant;
    s32 scale;
    s32 display;
    s32 level;
    s16 counter;
    s16 dirX;
    s16 dirY;
    s16 steps;
};

struct AngleStep
{
    u16 step;
    u8 filler2[6];
};

extern const struct AngleStep gAngleStepTable[];
extern const u16 gWaveSlotTable[];

u8 step_motion(struct ActionObj *obj);
void sprite_set_action(struct ActionObj *obj, s32 action, u32 arg, u32 extra);
void sound_stop_song(u32 song);
void obj_release(struct ActionObj *obj);
void set_slot_value(u32 id, s32 value);
void place_targets(struct ActionObj *obj, s32 x, s32 y, s32 z, s32 extra);
void set_motion_start(struct ActionObj *obj, s32 speed);
void set_motion_from_value(struct ActionObj *obj, s32 value);
void obj_anim_4_or_7_if_active(struct ActionObj *obj);
void obj_anim_10_or_11_if_active(struct ActionObj *obj);
void obj_anim_15_or_16(struct ActionObj *obj);
void obj_anim_11_or_12(struct ActionObj *obj);
void obj_stop_anim_if_active(struct ActionObj *obj);
void obj_spawn_part_chain(struct ActionObj *obj);
void obj_motion_then_place_part(struct ActionObj *obj);
void obj_place_at_scene_offset(struct ActionObj *obj);
void node_chain_obj_release_when_idle(struct ActionObj *obj);
u32 callback_return_1(void);
u32 callback_return_0(void);
void obj_link_or_cancel(struct ActionObj *obj);
void obj_wait_motion_then_flags(struct ActionObj *obj);
void obj_wave_step_a(struct ActionObj *obj);
void obj_list_push_default(struct ActionObj *obj);
u8 candidates_advance_progress(struct ActionObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActionObj *owner);

/* Places the object on its owner's part target (whole pixels, lifted 4 units), starts a motion at speed 0x300,
 * sets the wait timer from the part's unk7D, and moves on to the state that plays the part once it has arrived. */
void obj_place_at_owner_target(struct ActionObj *obj)
{
    struct ActionPart *part = obj->owner->part;

    place_targets(obj, part->targetX / 0x100, part->targetY / 0x100, part->targetZ / 0x100 + 4, 0x100);
    set_motion_start(obj, 0x300);
    obj->timer = part->unk7D - 1;
    obj_list_push_default(obj);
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
        sprite_set_action(obj, anim, 0, 0);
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

    if (step_motion(obj) == 0)
    {
        sprite_set_action(obj, 1, 0, 0);
        set_motion_from_value(obj, 4);
        partKind = -obj->owner->part->kind;
        effectId = 0x20CD;
        if (partKind != 1)
        {
            effectId += 8;
        }
        effect_spawn_at(effectId, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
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
    sprite_set_action(obj, anim, 0, 0);
    ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
    obj->state = obj_anim_10_or_11_if_active;
}

/* Once the record's animation has played out (flag 0x08), hands the object back to its default action
 * and clears its state. */
void obj_stop_anim_if_active(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        sprite_set_action(obj, -1, -1, 0);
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
    sprite_set_action(obj, anim, 0, 0);
    ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
    obj->state = obj_anim_4_or_7_if_active;
    set_slot_value(0x89, -1);
}

/* Once candidates_advance_progress is done, places obj at its part's base position in pixels (offset -0x1B, +2 and +0xF), sets the motion speed to 0x600, sets action 0, hands over to node_chain_obj_release_when_idle and stops song 0x41. */
void obj_place_at_scene_offset(struct ActionObj *obj)
{
    struct ActionObj *src;

    if (candidates_advance_progress(obj) == 0)
    {
        src = (struct ActionObj *)((u8 *)obj->part + 8);
        place_targets(obj, src->baseX / 0x100 - 0x1B, src->baseY / 0x100 + 2, src->baseZ / 0x100 + 0xF, 0x100);
        set_motion_start(obj, 0x600);
        sprite_set_action(obj, 0, 0, 0);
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
        sprite_set_action(obj, anim, 0, 0);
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
        sprite_set_action(obj, anim, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        obj->state = obj_spawn_part_chain;
        sound_stop_song(0x89);
    }
}

/* State handler: steps obj's motion. Once the motion has stopped (step_motion returns 0), releases the child, then obj. */
void node_chain_obj_release_when_idle(struct ActionObj *obj)
{
    if (step_motion(obj) == 0)
    {
        obj_release(obj->child);
        obj_release(obj);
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
        place_targets(obj, 0x60 - obj->dirX / 2, 0x6C, 0, 0x100);
        set_motion_start(obj, 0x300);
        sprite_set_action(obj, 0xA, 0, 0);
        effect_spawn_at(0x2669, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = obj_wait_motion_then_flags;
    }
}

/* Waits for the object's motion to finish, then starts its wave: puts it on the active list, sets its
 * callbacks and handler, zeroes the wave counters, sets the accumulator from the variant's angle step and
 * starts the first wave's song. */
void obj_wait_motion_then_flags(struct ActionObj *obj)
{
    u8 inMotion = step_motion(obj);
    s32 *accum;
    u16 angleStep;

    if (inMotion == 0)
    {
        obj_list_push_default(obj);
        obj->callback58 = (void *)callback_return_0;
        obj->handler = obj_link_or_cancel;
        obj->effectTimer = 0;
        accum = &obj->accum;
        angleStep = gAngleStepTable[obj->variant].step;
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
