#include "global.h"
#include "ram_routines.h"
#include "action_obj.h"

/* sprite id an ActionRecord shows: unk16 | (low nibble of unk1E) << 12, plus 0x1000 */
#define RECORD_SPRITE_ID(rec) ((rec)->unk16 | ((((u32)(rec)->unk1E << 28) >> 16) + 0x1000))
#define SPRITE_FLYER 0x4136       /* the object thrown in timed_effect_then_step */
#define SPRITE_FLYER_TRAIL 0x4137 /* the afterimages it leaves */
#define FLYER_TRAIL_INTERVAL 3    /* frames between afterimages */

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
void wait_for_index(struct ActionObj *obj);
void set_slot_value(u32 id, s32 value);
void place_targets(struct ActionObj *obj, s32 x, s32 y, s32 z, s32 extra);
void set_motion_start(struct ActionObj *obj, s32 speed);
void set_motion_from_value(struct ActionObj *obj, s32 value);
void obj_detach_active(struct ActionRecord *record);
void action_part_states_spawn_part_child(struct ActionObj *obj);
void start_action_2_then_wait(struct ActionObj *obj);
void start_action_2_then_wait_b(struct ActionObj *obj);
void start_place_on_part_44(struct ActionObj *obj);
void start_place_on_part_44_b(struct ActionObj *obj);
void start_move_to_fixed_target(struct ActionObj *obj);
void count_down_then_action_16(struct ActionObj *obj);
void hero_marker_begin(struct ActionObj *obj);
void hero_marker_reset(struct ActionObj *obj);
void hero_marker_arrive(struct ActionObj *obj);
void obj_anim_4_or_7_if_active(struct ActionObj *obj);
void obj_anim_10_or_11_if_active(struct ActionObj *obj);
void obj_anim_15_or_16(struct ActionObj *obj);
void obj_anim_11_or_12(struct ActionObj *obj);
void obj_wait_motion_spawn_part(struct ActionObj *obj);
void obj_stop_anim_if_active(struct ActionObj *obj);
void obj_spawn_part_chain(struct ActionObj *obj);
void obj_start_anim11_if_active(struct ActionObj *obj);
void obj_slide_in_from_left(struct ActionObj *obj);
u32 obj_lookup_link_or_move(struct ActionObj *obj);
void obj_fly_to_scene_target(struct ActionObj *obj);
void obj_finish_when_idle(struct ActionObj *obj);
void obj_motion_then_place_part(struct ActionObj *obj);
void obj_place_at_scene_offset(struct ActionObj *obj);
void node_chain_obj_release_when_idle(struct ActionObj *obj);
void obj_list_remove(struct ActionObj *obj);
u32 callback_return_1(void);
u32 callback_return_0(void);
void obj_link_or_cancel(struct ActionObj *obj);
void obj_wait_motion_then_flags(struct ActionObj *obj);
void obj_wave_step_a(struct ActionObj *obj);
void arc_step(struct ActionObj *obj);
void linear_step_then_arrive(struct ActionObj *obj);
void ease_step(struct ActionObj *obj);
void timed_effect_then_step(struct ActionObj *obj);
struct ActionObj *obj_spawn_linked(struct ActionObj *parent, u32 kind, u32 value);
void wait_progress_then_return_or_destroy(struct ActionObj *obj);
void start_move_to_part(struct ActionObj *obj);
u32 mark_chain_then_state(struct ActionObj *obj);
u32 partner_link_update(struct ActionObj *obj, struct ActionObj *partner, u32 mode);
void end_action_clear_b(struct ActionObj *obj);
void sprite_entry_update(struct ActionRecord *record);
void obj_list_push_default(struct ActionObj *obj);
void countdown_anim_18(struct ActionObj *obj);
void set_step_counter_12(struct ActionObj *obj);
void end_action_clear(struct ActionObj *obj);
void wait_progress_then_action_11(struct ActionObj *obj);
void wait_progress_then_action_7(struct ActionObj *obj);
void wait_progress_then_action_7_b(struct ActionObj *obj);
void start_progress_30_then_wait(struct ActionObj *obj);
void start_progress_30_then_wait_b(struct ActionObj *obj);
void wait_child_then_place(struct ActionObj *obj);
void start_part_offset_effect(struct ActionObj *obj);
void start_part_place_b(struct ActionObj *obj);
void start_part_place_c(struct ActionObj *obj);
void start_part_place_list(struct ActionObj *obj);
void start_part_place(struct ActionObj *obj);
void wait_move_then_action_4(struct ActionObj *obj);
void wait_move_then_action_4_b(struct ActionObj *obj);
u8 candidates_advance_progress(struct ActionObj *obj);
u32 lookup_part(struct ActionObj *obj);
u32 lookup_link_slot(struct ActionObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActionObj *owner);

/*
 * One frame of the object's throw: it flies along a parabola from (unk1C, unk1E), speeding up
 * each frame, and drops an afterimage every few frames while effectTimer lasts. Once it has
 * flown twice the distance to the apex, it reappears high above the right edge of the screen,
 * level with its part, and falls back onto it (start_move_to_part).
 */
void timed_effect_then_step(struct ActionObj *obj)
{
    struct ActionObj *trail;
    struct ActionRecord *rec;
    s32 left;
    s32 dist;
    s32 fromApex;
    u32 sprite;
    s32 anim;
    s32 *progress;
    s16 *apex;
    s32 speed;

    if (obj->effectTimer != 0)
    {
        left = (s16)(--obj->effectCount);
        if (left == 0)
        {
            trail = obj_spawn_linked(obj, SPRITE_FLYER_TRAIL, 0);
            ((struct HalfBit0 *)&trail->childFlags)->bit0 = 1;
            trail->level = left;
            trail->timer = obj->timer + 1;
            /* the afterimage copies the pose the flyer is showing */
            rec = obj->record;
            sprite = RECORD_SPRITE_ID(rec);
            if (sprite == SPRITE_FLYER)
            {
                anim = rec->unk21 + 2;
            }
            else
            {
                anim = 0;
            }
            sprite_set_action(trail, anim, 0, 0);
            trail->record->unk23 = obj->record->unk23;
            ((struct HalfBit4 *)&trail->record->flags)->bit4 = 1;
            trail->state = wait_progress_then_return_or_destroy;
            set_motion_from_value(trail, 0xC);
            obj->effectCount = FLYER_TRAIL_INTERVAL;
            obj->effectTimer--;
        }
    }

    /* x, y move linearly with progress; height is level * (progress - apex)^2 */
    obj->posX = (obj->dirX * *(progress = &obj->accum)) / *(apex = &obj->steps) + obj->unk1C;
    obj->posY = (obj->dirY * *progress) / *apex + obj->unk1E;
    fromApex = *progress / 0x100 - *apex;
    dist = fromApex * fromApex;
    obj->posZ = obj->level * dist;
    speed = (u16)obj->counter + 20;
    obj->counter = speed;
    *progress += obj->counter;
    dist = *progress / 0x100;
    if (dist > *apex * 2)
    {
        obj->posX = obj->targetX = 256 << 8;
        obj->posY = obj->targetY = obj->part->targetY;
        obj->posZ = 300 << 8;
        sound_stop_song(0x10F);
        obj->state = start_move_to_part;
    }
}

/*
 * Waits until the object's child is gone, then sets up its fall onto its part
 * (linear_step_then_arrive): the ground distance to the part is covered at 3 px a frame, in
 * `steps` frames, and the height follows a parabola whose curve (level) is the height difference
 * over steps^2, made positive (0 and 1 become 2). The object leaves its object list.
 */
void start_move_to_part(struct ActionObj *obj)
{
    struct ActionPart *part;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 dist;
    s32 steps;
    s32 curve;
    s32 *level;

    if (obj->child == NULL)
    {
        part = obj->part;
        dx = part->targetX - obj->posX;
        dy = part->targetY - obj->posY;
        dz = part->targetZ - obj->posZ;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
        steps = dist / 0x300;
        curve = dz / (steps * steps);
        level = &obj->level;
        if (curve <= 1)
        {
            if (curve < 0)
            {
                curve = -curve;
            }
            else
            {
                curve = 2;
            }
        }
        *level = curve;
        obj->dirX = dx / 0x100;
        obj->dirY = dy / 0x100;
        obj->steps = steps;
        obj->counter = 0;
        obj_list_remove(obj);
        obj->state = linear_step_then_arrive;
    }
}

/*
 * State set by start_move_to_part: moves the object from (targetX, targetY) to its part in
 * `steps` frames, in a straight line on the ground while its height falls along a parabola
 * ((counter - steps)^2 * level above the part). On arrival it is placed on the part; if the part's
 * animFlag113 is set it plays action unk21 + 4, plays sound 0xA3 and waits in end_action_clear_b,
 * otherwise its action is cleared and it stops (state NULL).
 */
void linear_step_then_arrive(struct ActionObj *obj)
{
    struct ActionPart *part;
    s32 counter;
    s32 x;
    s32 y;
    s32 z;
    u8 animFlag;

    obj->posX = ((obj->dirX * obj->counter) << 8) / obj->steps + obj->targetX;
    obj->posY = ((obj->dirY * obj->counter) << 8) / obj->steps + obj->targetY;
    obj->posZ = ((obj->counter - obj->steps) * (obj->counter - obj->steps)) * obj->level + obj->part->targetZ;
    counter = (u16)obj->counter;
    counter = counter + 1;
    obj->counter = counter;
    if ((s16)counter > obj->steps)
    {
        part = obj->part;
        x = part->targetX;
        obj->baseX = x;
        obj->posX = x;
        y = part->targetY;
        obj->baseY = y;
        obj->posY = y;
        z = part->targetZ;
        obj->baseZ = z;
        obj->posZ = z;
        animFlag = part->animFlag113;
        if (animFlag != 0)
        {
            sprite_set_action(obj, obj->record->unk21 + 4, 0, 0);
            ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
            obj->state = end_action_clear_b;
            sound_stop_song(0xA3);
        }
        else
        {
            sprite_set_action(obj, -1, -1, 0);
            /* animFlag is 0 here: no state */
            obj->state = (void (*)(struct ActionObj *))(u32)animFlag;
        }
    }
}

/* State of a flyer afterimage (spawned by timed_effect_then_step): once its motion progress runs
 * out, an afterimage with level 0 jumps back to the flyer (the object at part + 8) while the flyer
 * is still short of its part's x: it takes the flyer's position, timer and pose and starts again.
 * Otherwise it is released. */
void wait_progress_then_return_or_destroy(struct ActionObj *obj)
{
    struct ActionObj *flyer;
    s32 recFlags;
    s32 x;
    s32 y;
    s32 z;
    u32 sprite;
    s32 anim;

    if (candidates_advance_progress(obj) == 0)
    {
        flyer = (struct ActionObj *)((u8 *)obj->part + 8);
        if (obj->level == 0 && flyer->posX < flyer->part->targetX)
        {
            x = flyer->posX;
            obj->baseX = x;
            obj->posX = x;
            y = flyer->posY;
            obj->baseY = y;
            obj->posY = y;
            z = flyer->posZ;
            obj->baseZ = z;
            obj->posZ = z;
            obj->timer = obj->part->unk7D + 1; /* the flyer's timer + 1 */
            /* copy the pose the flyer is showing */
            sprite = RECORD_SPRITE_ID(flyer->record);
            if (sprite == SPRITE_FLYER)
            {
                anim = flyer->record->unk21 + 2;
            }
            else
            {
                anim = 0;
            }
            sprite_set_action(obj, anim, 0, 0);
            obj->record->unk23 = flyer->record->unk23;
            recFlags = obj->record->flags;
            obj->record->flags = recFlags | 0x10;
            set_motion_from_value(obj, 0xC);
        }
        else
        {
            obj_release(obj);
        }
    }
}

/* Links the object to its owner's partner, switches it to timed_effect_then_step, and, when a flag in the
 * part's top nibble (0xF000) is found, starts the action numbered by that flag and marks the part's animation
 * flag. Always returns 0. */
u32 link_and_start_action_from_flags(struct ActionObj *link)
{
  register struct ActionObj *obj asm("r6") = link;
  struct ActionObj *owner = obj->owner;
  u16 *partFlags = &owner->part->flags;
  register u32 old asm("r0") = *partFlags;
  register u32 mask asm("r4") = 0xF000;
  register s32 activeBits asm("r5") = (mask & old) ^ 0xFFFF;
  register u32 hit asm("r0");
  register u16 action asm("r3");
  partner_link_update(obj, owner, 0xFF);
  obj->state = timed_effect_then_step;
  mask &= *partFlags;
  activeBits &= mask;
  hit = ((u32) activeBits) << 16;
  if (hit)
  {
    activeBits = hit >> 28;
    action = 0;
    if (((s16) (1 ^ activeBits)) & 1)
    {
      register s32 one asm("r2");
      register s32 shift asm("r1");
      do
      {
        register s32 incr asm("r0") = 0x10000;
        shift = action << 16;
        shift += incr;
        action = ((u32) shift) >> 16;
      }
      while (((s16) (1 ^ (activeBits >> (shift >> 16)))) & ((unsigned long) 1));
    }
    sprite_set_action(obj, (s16) action, 0x4136, 0);
    obj->part->animFlag113 = 1;
    set_slot_value(0xA3, -1);
  }
  return 0;
}

/* Looks up the part for obj. If there is none, sets level 1 on every object down obj's child chain,
 * moves obj to countdown_anim_18 and stops song 0x10F. Returns the lookup result (0 on that path). */
u32 mark_chain_then_state(struct ActionObj *obj)
{
    struct ActionObj *node;
    u32 result;

    result = lookup_part(obj);
    if (result == 0)
    {
        for (node = obj->child; node != 0; node = node->child)
        {
            node->level = 1;
        }
        obj->state = countdown_anim_18;
        sound_stop_song(0x10F);
        result = 0;
    }
    return result;
}

/* Waiting state set by linear_step_then_arrive: once the record's bit 3 is set, stops the action
 * and drops the state. */
void end_action_clear_b(struct ActionObj *obj)
{
    if (((struct ActionFlagBits *)&obj->record->flags)->bit3)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = 0;
    }
}

/* Step: hands the object to hero_marker_begin, which starts the hero marker; returns 1 (step done). */
u32 sprite_state_pair_b(struct ActionObj *obj)
{
    obj->state = hero_marker_begin;
    return 1;
}

/* Enter step for a hero marker: hands the object to hero_marker_reset, which resets the marker; returns 1 (step done). */
u32 sprite_state_pair_e(struct ActionObj *obj)
{
    obj->state = hero_marker_reset;
    return 1;
}

/* Starts the hero marker: its action is 0xD minus the owner part's kind, the record goes to mode 1, song 0x119
 * starts, and the marker waits in hero_marker_arrive until its record reports arrival (flags bit 3). */
void hero_marker_begin(struct ActionObj *obj)
{
    sprite_set_action(obj, -obj->owner->part->kind + 0xD, 0, 0);
    ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
    set_slot_value(0x119, -1);
    obj->state = hero_marker_arrive;
}

/* Falls the object down by 0x200 per frame (posZ is its height). Once it reaches the ground (height <= 0), it
 * lands at 0 and moves to wait_for_index. */
void countdown_anim_18(struct ActionObj *obj)
{
    s32 remaining = obj->posZ - 0x200;

    obj->posZ = remaining;
    if (remaining <= 0)
    {
        obj->posZ = 0;
        obj->state = wait_for_index;
    }
}

/* Resets a hero marker: plays action 2, sets its record's mode to 1, clears the part's animFlag113,
 * and moves on to start_move_to_fixed_target. */
void hero_marker_reset(struct ActionObj *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
    obj->part->animFlag113 = 0;
    obj->state = start_move_to_fixed_target;
}

/* Waits for the marker's record to report arrival (flags bit 3). Then it sets the marker's motion, snaps its base
 * and position to its owner part's target (offset +0x2000 in x and +0x800 in z), detaches it from the active
 * list, stops song 0x119 and moves on to obj_wait_motion_spawn_part. */
void hero_marker_arrive(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        set_motion_from_value(obj, 0x20);
        obj->posX = obj->owner->part->targetX + 0x2000;
        obj->baseX = obj->posX;
        obj->posY = obj->owner->part->targetY;
        obj->baseY = obj->posY;
        obj->posZ = obj->owner->part->targetZ + 0x800;
        obj->baseZ = obj->posZ;
        obj_detach_active(obj->record);
        sound_stop_song(0x119);
        obj->state = obj_wait_motion_spawn_part;
    }
}

/* Waits while candidates_advance_progress reports busy. When it is done, plays action 0x10, updates
 * the record, sets its mode to 1, spawns effect 0x219E, adds the object to the default list, switches
 * its handler to obj_lookup_link_or_move, clears slot 0xD5 and moves on to obj_start_anim11_if_active. */
void obj_wait_motion_spawn_part(struct ActionObj *obj)
{
    u8 busy = candidates_advance_progress(obj);

    if (busy == 0)
    {
        sprite_set_action(obj, 0x10, 0, 0);
        sprite_entry_update(obj->record);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        effect_spawn_at(0x219E, 0, 0, 0, (struct ActionObj *)(u32)busy);
        obj_list_push_default(obj);
        obj->handler = (void (*)(struct ActionObj *))obj_lookup_link_or_move;
        set_slot_value(0xD5, -1);
        obj->state = obj_start_anim11_if_active;
    }
}

/* Returns the object's link slot when lookup_link_slot finds one. Otherwise the object starts moving at
 * speed 0x300, plays action 1, has its link cleared, and returns 0 so the caller waits. */
u32 obj_lookup_link_or_move(struct ActionObj *obj)
{
    register u32 slot asm("r4") = lookup_link_slot(obj);
    if (slot != 0)
        return slot;
    set_motion_start(obj, 0x300);
    sprite_set_action(obj, 1, 0, 0);
    obj->link = slot;
    return 0;
}

/* If the record's flag 8 is set, starts action 0x11 with a 0x10 motion, stops song 0xD5, sets the timer
 * to one more than the owner's and hands over to obj_slide_in_from_left. */
void obj_start_anim11_if_active(struct ActionObj *obj)
{
    if (obj->record->flags & 8)
    {
        sprite_set_action(obj, 0x11, 0, 0);
        set_motion_from_value(obj, 0x10);
        obj->timer = obj->owner->timer + 1;
        sound_stop_song(0xD5);
        obj->state = obj_slide_in_from_left;
    }
}

/* Slide-in step: once candidates_advance_progress returns 0 (done), place the object 0x20 px left of
 * its base row and column, start the slide at speed 0x200 with action 0x12, set the record's mode to 1,
 * clear slot 0x83, and hand over to obj_fly_to_scene_target. */
void obj_slide_in_from_left(struct ActionObj *obj)
{
    if (candidates_advance_progress(obj) == 0)
    {
        place_targets(obj, -0x20, obj->baseY / 0x100, obj->baseZ / 0x100, 0x100);
        set_motion_start(obj, 0x200);
        sprite_set_action(obj, 0x12, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        set_slot_value(0x83, -1);
        obj->state = obj_fly_to_scene_target;
    }
}

/*
 * Final step of a flying object: once its motion is done, it leaves the object list and is placed at
 * the part's scene target, with its target set to the same spot. It then shows action 3, stops song
 * 0x83, and moves on to obj_finish_when_idle.
 */
void obj_fly_to_scene_target(struct ActionObj *obj)
{
    struct ActionPart *part;
    s32 targetY;
    s32 targetZ;

    if (step_motion(obj) == 0)
    {
        obj_list_remove(obj);
        part = obj->part;
        obj->posX = 0x10000;
        obj->baseX = 0x10000;
        targetY = part->targetY;
        obj->posY = targetY;
        obj->baseY = targetY;
        targetZ = part->targetZ;
        obj->posZ = targetZ;
        obj->baseZ = targetZ;
        sprite_set_action(obj, 3, 0, 0);
        place_targets(obj, part->targetX / 0x100, part->targetY / 0x100, part->targetZ / 0x100, 0x100);
        set_motion_start(obj, 0x300);
        sound_stop_song(0x83);
        obj->state = obj_finish_when_idle;
    }
}

/* Waits for a flying object's motion to end. While step_motion reports it moving, nothing happens. Once
 * it has stopped, the object drops its action (-1) and its state handler is cleared. */
void obj_finish_when_idle(struct ActionObj *obj)
{
    u8 moving = step_motion(obj);

    if (moving == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}

struct ActionObj *obj_spawn(struct ActionPart *part, u32 kind, s32 x, s32 y, s32 z, u32 flip, u32 one);
struct SpriteTake *sprite_node_take(void);
struct LayoutNode *sprite_node_alloc(s32 x, s32 y, s32 z);
void obj_place_at_owner_target(struct ActionObj *obj);
void obj_layout_node_chain(struct ActionObj *obj);
void obj_anim_6_or_9_unless_held(struct ActionObj *obj);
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
        sprite_set_action(obj, (-obj->owner->part->kind != 1) ? 8 : 5, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        companion = obj_spawn_linked(obj, (-obj->owner->part->kind != 1) ? 0x40A8 : 0x40A7, 0);
        companion->posX = companion->baseX = obj->baseX - 0x1B00;
        companion->posY = companion->baseY = obj->baseY + 0x200;
        companion->posZ = companion->baseZ = obj->baseZ + 0xF00;
        companion->timer = obj->timer - 1;
        companion->state = obj_place_at_owner_target;
        ((struct Bits78 *)&companion->filler78)->hi3 = 1;
        chainObj = obj_spawn(obj->part, 0x40A9, obj->baseX / 0x100 - 0xE, obj->baseY / 0x100 - 1,
                             obj->baseZ / 0x100 + 0x10, ((u32)obj->record->unk11 << 25) >> 31, 1);
        companion->child = chainObj;
        sprite_set_action(chainObj, 0, 0, 0);
        chainObj->state = obj_layout_node_chain;
        ((struct Bits78 *)&chainObj->filler78)->hi3 = 0;
        /* obj->chain is the list head: treat its address as a node whose next is the head */
        tail = (struct LayoutNode *)&chainObj->chain;
        take = sprite_node_take();
        chainObj->take = take;
        take->record = chainObj->record;
        take->pos = tail;
        for (i = 0; i < 5; i++)
        {
            node = sprite_node_alloc(chainObj->posX, chainObj->posY, chainObj->posZ);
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
    register struct LayoutNode *start asm("r4");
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
    start = (struct LayoutNode *)&part->offs;
    anchor = (struct LayoutOffsets *)((u8 *)part->unk38 + 0xC);
    baseX = start->x - 0xE00;
    targetY = start->y;
    baseY = targetY - 0x100;
    baseZ = start->z + 0x1000;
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
