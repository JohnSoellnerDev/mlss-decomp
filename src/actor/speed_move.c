/* Speed-move actors: spawn of slot sprites, timed hops and falls, scroll-outs, and the start of
 * the anchor slide. */

#include "global.h"
#include "struct/wave_obj.h"
#include "struct/world.h"
#include "struct/flags79_bits.h"
#include "struct/flags77_bits.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "structs.h"
#include "actor/actor_motion.h"
#include "actor/speed_move.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "system/ram_routines.h"
#include "battle/battle_display.h"
#include "system/mt19937.h"

extern struct World *gWorld;

/* Once the pose's flags bit 3 is set: spawns object 0x40B5 at the base point, mirrored like
   this one (pose unk11 bit 6), as obj->link; it takes over unk74 and unk75 - 1, gets flags bit 3
   and no state of its own. Both play action 2 (this one with sprite 0x40B4), the pose held by
   world slot 0 (the word at its +0x10) is detached, and start_move_to_part_target follows. */
void spawn_child_and_arm(struct WaveObj *obj)
{
    struct WaveObj *child;
    u8 *childFlags;

    if (obj->pose->flags & 8)
    {
        child = (struct WaveObj *)obj_spawn((struct PoolObj *)obj->part, 0x40B5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, ((u32)obj->pose->unk11 << 25) >> 31, 1);
        obj->link = (struct WavePart *)child;
        child->unk74 = obj->unk74;
        child->unk75 = obj->unk75 - 1;
        childFlags = &child->flags;
        *childFlags |= 8;
        child->state = 0;
        sprite_set_action((struct SpriteObj *)obj, 2, 0x40B4, 0);
        sprite_set_action((struct SpriteObj *)obj->link, 2, 0, 0);
        obj_detach_active((void *)((struct WaveObj *)gWorld->slots[0])->x);
        obj->state = start_move_to_part_target;
    }
}

/* If the pose's flag 8 is set, aim the wave at the owner part's target (X offset 0xA000), start the motion and wait 8 frames before moving. */
void start_move_to_part_target(struct WaveObj *obj)
{
    u8 *flags;

    if (obj->pose->flags & 8)
    {
        set_slot_value(0x6C, -1);
        sprite_set_action((struct SpriteObj *)obj, 3, 0x40B4, 0);
        sprite_set_action((struct SpriteObj *)obj->link, 3, 0, 0);
        obj->targetX = obj->owner->part->targetX + 0xA000;
        obj->targetY = obj->owner->part->targetY;
        obj->phase = obj->baseH;
        obj->motionSpeed = 0x100;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 8;
        obj->state = wait_timer_then_move;
    }
}

/* Counts the wave object's timer down, spawning an effect at its base position each time it runs
   out and re-arming for 8 frames. When the wave's index reaches 0, it reloads the timer from its
   counter and moves to timer_then_anim5. */
void wait_timer_then_move(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        effect_spawn_at(0x21A6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct Actor *)obj);
        obj->timer = 8;
    }
    if (obj->index == 0)
    {
        obj->timer = obj->counter;
        obj->state = (void (*)(struct WaveObj *))timer_then_anim5;
    }
}

struct Bits7F
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* When obj's pose has flag 8 set, launches the slot sprite: the link sprite and obj switch to their
   hit poses, the song stops, and the first world slot's child (shot) is set up to fly from obj
   towards the target's x, with a parabola whose start speed and height come from the distance. */
void spawn_slot_sprite(struct WaveObj *obj)
{
    struct WaveObj *shooter;
    struct WaveObj *shot;
    s32 timerStart;
    u8 poseFlags;
    s32 dx;
    s32 speed;
    s32 half;
    s32 ratio;
    register s32 mask asm("r0");

    poseFlags = obj->pose->flags;
    mask = 8;
    timerStart = mask;
    mask &= poseFlags;
    if (mask != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0x40B4, 0);
        sprite_set_action((struct SpriteObj *)obj->link, 6, 0, 0);
        sound_stop_song(0x6C);
        effect_spawn_at(0x21C6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct Actor *)obj);
        shooter = (struct WaveObj *)gWorld->slots[0];
        shot = (struct WaveObj *)((u8 *)shooter + 8);
        sprite_entry_update((struct SpriteEnt *)shot->pose);
        sprite_set_action((struct SpriteObj *)shot, 2, 0x40AE, 0);
        shot->x = obj->x - 0x2000;
        shot->y = obj->y;
        shot->h = obj->h + 0x800;
        shot->state = move_by_velocity;
        ((struct Bits7F *)&shooter->unk7F)->bit6 = 0;
        ((struct Bits7F *)&shooter->unk7F)->bit5 = 0;
        shot->cb68 = (void (*)(struct WaveObj *))on_arrive;
        shot->unk6C = obj->unk6C;
        shot->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)shot);
        shot->cb58 = (void (*)(struct WaveObj *))obj_setup_and_place;
        shot->cb60 = (void (*)(struct WaveObj *))lookup_part_b_then_step;
        shooter->param4 = 0;
        shooter->unkB8 = timerStart;
        obj->state = handle_group_mode;
        shooter->phase = obj->owner->part->targetX + 0x800;
        shooter->unkB6 = shot->x / 0x100;
        shooter->unkBA = shot->h / 0x100;
        dx = (shooter->unkB6 << 8) - shooter->phase;
        speed = dx / 0x166;
        half = speed / 2;
        ratio = 0x4000 / (half * half);
        if (ratio == 1)
        {
            ratio = 2;
        }
        *(s32 *)&shooter->dy = -ratio;
        shooter->select = speed;
        *(s32 *)&shooter->timer = -dx;
        shooter->unkB4 = 0;
        set_slot_value(0x8C, -1);
    }
}

/* After spawn_slot_sprite threw the slot-0 object, waits for its result (param4 of gWorld->slots[0],
   0 while it is still flying). 1: plays action 7 (0x40B4) on the actor and on what it carries, and
   remove_child_and_move drops it once that animation ends. Anything else: drops what it carries at
   once, plays action 2 (0x40B3) and moves back to its part's target (phase is the target height)
   at speed 0x200, then waits in wait_for_index. */
void handle_group_mode(struct WaveObj *obj)
{
    s32 result = ((struct WaveObj *)gWorld->slots[0])->param4;
    u8 *flags;

    if (result != 0)
    {
        if (result == 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0x40B4, 0);
            sprite_set_action((struct SpriteObj *)obj->link, 7, 0, 0);
            obj->state = (void (*)(struct WaveObj *))remove_child_and_move;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 2, 0x40B3, 0);
            obj_release((struct PoolObj *)obj->link);
            obj->targetX = obj->part->targetX;
            obj->targetY = obj->part->targetY;
            obj->phase = obj->baseH;
            obj->motionSpeed = 0x200;
            flags = &obj->flags;
            *flags |= 0x20;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
            obj->state = (void (*)(struct WaveObj *))wait_for_index;
        }
    }
}

/* Arc step of the object spawn_slot_sprite throws: over param0 frames, x goes linearly from dx
   (whole pixels) by param4, and the height follows a parabola that starts and ends at dh and peaks
   0x40 pixels higher halfway (select is the negative curvature). dy counts down alongside.
   On landing: action 0 (0x40AA), counter 2, then waits in wait_for_index. */
void move_by_velocity(struct WaveObj *obj)
{
    s32 fromMid;
    s32 fromMidSq;
    s32 drop;
    s32 peakH;

    obj->dy--;
    obj->x = (obj->param4 * obj->timer) / obj->param0 + (obj->dx << 8);
    fromMid = obj->timer - obj->param0 / 2;
    fromMidSq = fromMid * fromMid;
    drop = obj->select * fromMidSq;
    peakH = (obj->dh << 8) + 0x4000;
    obj->h = drop + peakH;
    obj->timer++;
    if (obj->timer >= obj->param0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x40AA, 0);
        obj->counter = 2;
        obj->state = (void (*)(struct WaveObj *))wait_for_index;
    }
}

/* One frame of a fall under speed: the height moves by param0 and param0 loses param4 (gravity). On
 * reaching the ground (h <= 0) the object lands on action 4, takes its owner's unk75 and its part's
 * target, aims at its base height and moves on to wait_timer_then_place after 8 frames. */
void accelerate_height(struct WaveObj *obj)
{
    u8 *flags;

    obj->h += obj->param0;
    obj->param0 -= obj->param4;
    if (obj->h <= 0)
    {
        obj->h = 0;
        sprite_set_action((struct SpriteObj *)obj, 4, 0x40AE, 0);
        obj->unk75 = obj->owner->unk75;
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->phase = obj->baseH;
        obj->motionSpeed = 0x200;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 8;
        obj->state = wait_timer_then_place;
    }
}

/* State after landing: every 8 frames it spawns effect 0x21E9 at the object's base position and
 * restarts the timer. Once the object's motion has arrived (index 0), it switches to action 0x40AA
 * and goes back to state 0. */
void wait_timer_then_place(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        effect_spawn_at(0x21E9, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct Actor *)obj);
        obj->timer = 8;
    }
    if (obj->index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x40AA, 0);
        obj->state = 0;
    }
}

/* Hit callback (cb58) of the thrown object: takes it off the object list and puts it at the
   position of the one it hit (obj->owner), deals the hit (partner_link_update), plays sound 0x55
   (set_slot_value is song play), draws it 2 layers in front of the target, spawns effect 0x21E1 and
   bounces it up (speed 0x300 in param0, gravity 0x33 in param4) with accelerate_height. */
u32 obj_setup_and_place(struct WaveObj *obj)
{
    obj_list_remove((struct SpriteObj *)obj);
    obj->x = obj->owner->part->targetX;
    obj->y = obj->owner->part->targetY;
    obj->h = obj->owner->part->targetH;
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    set_slot_value(0x55, -1);
    obj->unk75 = obj->owner->unk75 - 2;
    sprite_set_action((struct SpriteObj *)obj, 3, 0x40AE, 0);
    effect_spawn_at(0x21E1, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct Actor *)obj);
    obj->param0 = 0x300; /* upward speed */
    obj->param4 = 0x33;  /* gravity */
    obj->counter = 1;
    obj->state = accelerate_height;
    return 0;
}

/* flags79 bit 5: start_motion takes targetX/Y/H as an absolute point (else as an offset from
   posX/Y/H) and clears the bit again */
#define MOTION_TARGET_ABSOLUTE 0x20
/* pose->flags bit 3: the current animation has finished */
#define POSE_ANIM_DONE 8



/* Drops the object onto its owner's depth layer and resets its motion: it snaps the
   height to 0, takes the target point from its part, and starts a short motion
   toward that point, then waits for the timer before placing it. */
void reset_height_motion(struct Actor *obj)
{
    struct ActorPart *part;
    s32 flags;

    obj->posZ = 0;
    sprite_set_action((struct SpriteObj *)obj, 5, 0x40AE, 0);
    obj->drawDepth = (obj->owner)->drawDepth;
    obj->targetX = (part = obj->part)->targetX;
    obj->targetY = part->targetY;
    obj->targetZ = obj->posZ;
    obj->motionSpeed = 0x200;
    flags = obj->flags;
    flags |= MOTION_TARGET_ABSOLUTE;
    obj->flags = flags;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->timer = 8;
    obj->param9C = 2;
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_timer_then_place;
}

/* Once the current animation has finished (pose flag 8): hides the first partner (it reappears in
 * anim_track_slot), spawns the 0x40B8 child at the object's base point, facing the same way, one
 * layer in front and without a state of its own, plays action 2 on both (the object with sprite
 * 0x40B7), spawns effect 0x21F2 and goes on to count_dx_and_notify with dx cleared. */
void spawn_child_and_place(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *partner;
    s32 zero;

    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        partner = (struct Actor *)((u8 *)gWorld->slots[0] + 8);
        obj_detach_active(partner->sprite);
        /* bit 6 of pose->unk11: facing (mirrored) */
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40B8, obj->baseX / 0x100, obj->baseY / 0x100,
                          obj->baseZ / 0x100, (((u32)obj->sprite->mirror << 25) >> 31), 1);
        obj->child = child;
        child->drawGroup = obj->drawGroup;
        zero = 0;
        child->drawDepth = obj->drawDepth - 1;
        ((struct Flags79Bits *)&child->flags)->bit3 = 1;
        child->state = (void (*)(struct Actor *))(void (*)(struct Actor *))zero;
        sprite_set_action((struct SpriteObj *)obj, 2, 0x40B7, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 2, 0, 0);
        effect_spawn_at(0x21F2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))count_dx_and_notify;
        obj->dx = zero;
    }
}

/* Once the current animation has finished: plays action 4 on the object (sprite 0x40B7) and its
 * child, spawns effect 0x21FB at the base point, starts a move at speed 0x500 to the fixed point
 * (0xA000, 0x6800, 0xA000), plays sound 0x69 and goes on to timer_30_when_idle. */
void place_and_move_fixed(struct Actor *obj)
{
    s32 flags;

    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0x40B7, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 4, 0, 0);
        effect_spawn_at(0x21FB, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->targetX = 0xA000;
        obj->targetY = 0x6800;
        obj->targetZ = 0xA000;
        obj->motionSpeed = 0x500;
        flags = obj->flags;
        flags |= MOTION_TARGET_ABSOLUTE;
        obj->flags = flags;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        set_slot_value(0x69, -1);
        obj->state = (void (*)(struct Actor *))timer_30_when_idle;
    }
}

/* Counts the timer down (set by timer_30_when_idle). When it runs out: action 5 on the object (sprite
 * 0x40B7) and its child, fall speed 0x66 growing by 0x33 per frame (param9C/paramA0), and a 0x40BB
 * rider is spawned at the base point as the child's child, facing the same way, ten layers in front
 * and without a state of its own. Then the object falls in obj_fall_and_split. */
void timer_spawn_grandchild(struct Actor *obj)
{
    struct Actor *rider;

    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0x40B7, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 5, 0, 0);
        obj->param9C = 0x66;
        obj->paramA0 = 0x33;
        /* bit 6 of pose->unk11: facing (mirrored) */
        rider = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40BB, obj->baseX / 0x100, obj->baseY / 0x100,
                          obj->baseZ / 0x100, (((u32)obj->sprite->mirror << 25) >> 31), 1);
        (obj->child)->child = rider;
        rider->drawGroup = obj->drawGroup;
        rider->drawDepth = obj->drawDepth + 10;
        ((struct Flags79Bits *)&rider->flags)->bit3 = 0;
        rider->state = (void (*)(struct Actor *))NULL;
        obj->state = (void (*)(struct Actor *))obj_fall_and_split;
    }
}

/* Drops the object by its fall speed (param9C, growing by paramA0 each frame) with its
   grandchild riding 0x10 above it. On landing: sound 0x40, two impact effects, and the
   object splits into four 0x40BA pieces that slide off sideways (param9C: 0 left, 1 right;
   paramA0: slide speed). The first pair waits 60 frames, the second goes at once; the two
   left pieces can hit things. */
void obj_fall_and_split(struct Actor *obj)
{
    struct Actor *leftA;
    struct Actor *rightA;
    struct Actor *leftB;
    struct Actor *rightB;

    ((obj->child)->child)->posZ = obj->posZ + 0x1000;
    obj->posZ -= obj->param9C;
    obj->param9C += obj->paramA0;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        set_slot_value(0x40, -1);
        obj_release((struct PoolObj *)(obj->child)->child);
        sprite_set_action((struct SpriteObj *)obj, 6, 0x40B7, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 6, 0, 0);
        effect_spawn_at(0x2204, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        effect_spawn_at(0x220C, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        obj->timer = 0x14;

        leftA = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40BA, obj->posX / 0x100, obj->posY / 0x100,
                          obj->posZ / 0x100, 1, 1);
        (obj->child)->child = leftA;
        leftA->drawGroup = obj->drawGroup;
        leftA->drawDepth = 0x7F;
        leftA->param9C = 0;
        leftA->paramA0 = 0;
        ((struct Flags79Bits *)&leftA->flags)->bit0 = 1;
        leftA->flags77.bits.unk77_6 = 0;
        leftA->flags77.bits.unk77_5 = 0;
        leftA->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        leftA->anim = (const u8 *)(s32)obj->anim;
        leftA->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)leftA);
        leftA->handler58 = (void (*))bind_part_then_step;
        leftA->handler5C = 0;
        leftA->timer = 0x3C;
        leftA->state = (void (*)(struct Actor *))timer_then_step_2b35;

        rightA = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40BA, obj->posX / 0x100, obj->posY / 0x100,
                           obj->posZ / 0x100, 0, 1);
        leftA->child = rightA;
        rightA->drawGroup = obj->drawGroup;
        rightA->drawDepth = 0x7F;
        rightA->param9C = 1;
        rightA->paramA0 = 0;
        rightA->timer = 0x3C;
        rightA->state = (void (*)(struct Actor *))timer_then_step_2b35;

        leftB = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40BA, obj->posX / 0x100, obj->posY / 0x100,
                          obj->posZ / 0x100, 1, 1);
        rightA->child = leftB;
        leftB->drawGroup = obj->drawGroup;
        leftB->drawDepth = 0x7F;
        leftB->param9C = 0;
        leftB->paramA0 = 0x33;
        leftB->sprite->unk04 = 0x80;
        ((struct Flags79Bits *)&leftB->flags)->bit0 = 1;
        leftB->state = (void (*)(struct Actor *))scroll_obj_out;
        leftB->flags77.bits.unk77_6 = 0;
        leftB->flags77.bits.unk77_5 = 0;
        leftB->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        leftB->anim = (const u8 *)(s32)obj->anim;
        leftB->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)leftB);
        leftB->handler58 = (void (*))roll_action_chance;
        leftB->handler5C = 0;

        rightB = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40BA, obj->posX / 0x100, obj->posY / 0x100,
                           obj->posZ / 0x100, 0, 1);
        leftB->child = rightB;
        rightB->drawGroup = obj->drawGroup;
        rightB->drawDepth = 0x7F;
        rightB->param9C = 1;
        rightB->paramA0 = 0x33;
        rightB->state = (void (*)(struct Actor *))scroll_obj_out;
        rightB->sprite->unk04 = 0x80;
        obj->state = (void (*)(struct Actor *))anim_track_slot;
    }
}

/*
 * Once the current animation has finished and the timer has run out, the first partner
 * reappears at this object's position (sprite 0x40AA) and both jump back to their own part's
 * target on a parabola 0x30 pixels high: the partner at 0x66 and this object at 0x180 per
 * frame (action 7, landing in move_by_speed_then_land). For each jump param9C holds the
 * parabola's (negative) coefficient, paramA0 its length in frames, paramA4/paramA8 the
 * distance to cover and dx/dy/dh the start position in pixels.
 */
void anim_track_slot(struct Actor *obj)
{
    struct Actor *partner;
    s32 distX;
    s32 distY;
    s32 partnerDistX;
    s32 partnerDistY;
    s32 dist;
    s32 frames;
    s32 half;
    s32 coef;

    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            partner = (struct Actor *)((u8 *)gWorld->slots[0] + 8);
            sprite_entry_update((struct SpriteEnt *)partner->sprite);
            partner->posX = obj->posX;
            partner->posY = obj->posY;
            partner->posZ = obj->posZ;
            sprite_set_action((struct SpriteObj *)partner, 0, 0x40AA, 0);
            partner->state = (void (*)(struct Actor *))move_by_speed_xy;
            partner->targetX = partner->part->targetX;
            partner->targetY = partner->part->targetY;
            partner->dx = partner->posX / 0x100;
            partner->dy = partner->posY / 0x100;
            partner->dh = partner->posZ / 0x100;
            partnerDistX = partner->targetX - (partner->dx << 8);
            partnerDistY = partner->targetY - (partner->dy << 8);
            dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(partnerDistX * partnerDistX + partnerDistY * partnerDistY);
            frames = dist / 0x66;
            half = frames / 2;
            /* starts and ends at the base height, 0x3000 above it halfway */
            coef = 0x3000 / (half * half);
            if (coef == 1)
            {
                coef = 2;
            }
            partner->param9C = -coef;
            partner->paramA0 = frames;
            partner->paramA4 = partnerDistX;
            partner->paramA8 = partnerDistY;
            partner->timer = 0;

            sprite_set_action((struct SpriteObj *)obj, 7, 0x40B7, 0);
            sprite_set_action((struct SpriteObj *)obj->child, 7, 0, 0);
            obj->targetX = obj->part->targetX;
            obj->targetY = obj->part->targetY;
            obj->dx = obj->posX / 0x100;
            obj->dy = obj->posY / 0x100;
            obj->dh = obj->posZ / 0x100;
            distX = obj->targetX - (obj->dx << 8);
            distY = obj->targetY - (obj->dy << 8);
            dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distX * distX + distY * distY);
            frames = dist / 0x180;
            half = frames / 2;
            coef = 0x3000 / (half * half);
            if (coef == 1)
            {
                coef = 2;
            }
            obj->param9C = -coef;
            obj->paramA0 = frames;
            obj->paramA4 = distX;
            obj->paramA8 = distY;
            obj->timer = 0;
            obj->state = (void (*)(struct Actor *))move_by_speed_then_land;
        }
    }
}

/* One frame of the partner's jump that anim_track_slot set up: moves linearly from the start
 * (dx, dy) by (paramA4, paramA8) over paramA0 frames, on a parabola (coefficient param9C < 0)
 * 0x30 px above the start height dh at its middle. Once past the middle and down to the ground,
 * it lands on its part's target height and stops (state = 0). Positions are 24.8 fixed point. */
void move_by_speed_xy(struct Actor *obj)
{
    s32 fromMiddle;
    s32 arc;
    s32 peakH;

    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + (obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + (obj->dy << 8);
    fromMiddle = (s16)obj->timer - obj->paramA0 / 2;
    arc = fromMiddle * fromMiddle * obj->param9C;
    peakH = (obj->dh << 8) + 0x3000;
    obj->posZ = arc + peakH;
    obj->timer++;
    if ((s16)obj->timer >= obj->paramA0 / 2)
    {
        if (obj->posZ <= 0)
        {
            obj->posZ = obj->part->targetH;
            obj->state = 0;
        }
    }
}

/* One frame of the jump anim_track_slot set up: moves linearly from the start (dx, dy) by
 * (paramA4, paramA8) over paramA0 frames, on a parabola (coefficient param9C) 0x30 px above the
 * start height at its middle. Once past the middle and down to the ground, it lands on its
 * part's target height, spawns effect 0x2214 there, shows sprite 0x40B3, releases its child and
 * waits (wait_for_index). */
void move_by_speed_then_land(struct Actor *obj)
{
    s32 fromMiddle;
    s32 h;
    s32 peakH;
    s32 groundH;

    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + (obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + (obj->dy << 8);
    fromMiddle = (s16)obj->timer - obj->paramA0 / 2;
    h = fromMiddle * fromMiddle * obj->param9C;
    peakH = (obj->dh << 8) + 0x3000;
    obj->posZ = h + peakH;
    obj->timer++;
    if ((s16)obj->timer >= obj->paramA0 / 2)
    {
        if (obj->posZ <= 0)
        {
            groundH = obj->part->targetH;
            obj->posZ = groundH;
            effect_spawn_at(0x2214, obj->posX / 0x100, obj->posY / 0x100, groundH / 0x100, obj);
            sprite_set_action((struct SpriteObj *)obj, 0, 0x40B3, 0);
            obj_release((struct PoolObj *)obj->child);
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
        }
    }
}

/* Scrolls the object off-screen: its speed (paramA0) grows by 0x14 a frame. With param9C 0 it moves
   left and is unlinked once it is 0x20 pixels past the left edge; otherwise it moves right and is
   released past pixel 0xFF. Positions are in 1/256 pixel. */
void scroll_obj_out(struct Actor *obj)
{
    s32 speed = obj->paramA0 + 0x14;
    s32 posX;
    s32 screenX;

    obj->paramA0 = speed;
    if (obj->param9C == 0)
    {
        posX = obj->posX - speed;
        obj->posX = posX;
        if (posX < 0)
        {
            posX += 0xFF;
        }
        screenX = posX >> 8;
        if (screenX > -0x20)
        {
            goto done;
        }
        obj_list_remove((struct SpriteObj *)obj);
    }
    else
    {
        posX = obj->posX + speed;
        obj->posX = posX;
        if (posX < 0)
        {
            posX += 0xFF;
        }
        if ((posX >> 8) <= 0xFF)
        {
            goto done;
        }
    }
    obj_release((struct PoolObj *)obj);
done:;
}

/* Each frame the object rolls a 50% chance (roll 0..50 of 0..99). On a hit, the target's
   part gets its bit-200 animation step and the target's sprite action is reset to 0. Either
   way the object then switches to scroll_obj_out. */
u32 roll_action_chance(struct Actor *obj, struct Actor *target)
{
    u8 roll;

    roll = mt19937_next() % 100;
    if (roll <= 50 && target->part->hp != 0)
    {
        anim_bit200_step((struct AnimObj *)target->part, 200);
        sprite_set_action((struct SpriteObj *)target, 0, 0, 0);
    }
    obj->state = (void (*)(struct Actor *))scroll_obj_out;
}


/* Binds the object to a part with partner_link_update, then makes scroll_obj_out_and_free its next state. */
u32 bind_part_then_step(struct Actor *obj, struct PartnerObj *part)
{
    u32 result = partner_link_update((struct PartnerObj *)obj, part, 0xFF);
    obj->state = (void (*)(struct Actor *))scroll_obj_out_and_free;
    return result;
}

/* Scrolls the object off the screen: its speed (paramA0) grows by 0x14 each frame, and it moves
 * left (param9C == 0) or right by that speed. Once it is past the screen edge, it is removed from
 * the object list and freed. */
void scroll_obj_out_and_free(struct Actor *obj)
{
    s32 speed = obj->paramA0 + 0x14;
    s32 newX;
    s32 screenX;

    obj->paramA0 = speed;
    if (obj->param9C == 0)
    {
        newX = obj->posX - speed;
        obj->posX = newX;
        if (newX < 0)
        {
            newX += 0xFF;
        }
        screenX = newX >> 8;
        if (screenX > -0x20)
        {
            goto done;
        }
    }
    else
    {
        newX = obj->posX + speed;
        obj->posX = newX;
        if (newX < 0)
        {
            newX += 0xFF;
        }
        if ((newX >> 8) <= 0xFF)
        {
            goto done;
        }
    }
    obj_list_remove((struct SpriteObj *)obj);
    obj_release((struct PoolObj *)obj);
done:;
}

/* Counts the actor's timer down one frame; once it reaches zero, the actor moves to
 * scroll_obj_out_and_free, which scrolls it off screen and frees it. */
void timer_then_step_2b35(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        obj->state = (void (*)(struct Actor *))scroll_obj_out_and_free;
    }
}

/* Once the object is index 0 of its group, starts its 30-frame timer and moves on to
   timer_spawn_grandchild, which counts the timer down. */
void timer_30_when_idle(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 30;
        obj->state = (void (*)(struct Actor *))timer_spawn_grandchild;
    }
}

/* Counts the frames in dx. At frame 20 and 70 it sets the slot flags 0x6C and 0xA7 for the
 * game's sound/event code. Once the pose's animation is done it plays action 3 on the actor
 * and its child, stops song 0x6C and hands over to place_and_move_fixed. */
void count_dx_and_notify(struct Actor *obj)
{
    obj->dx++;
    if ((s16)obj->dx == 0x46)
    {
        set_slot_value(0xA7, -1);
    }
    if ((s16)obj->dx == 0x14)
    {
        set_slot_value(0x6C, -1);
    }
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0x40B7, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 3, 0, 0);
        obj->state = (void (*)(struct Actor *))place_and_move_fixed;
        sound_stop_song(0x6C);
    }
}

/* Returns the object's link slot when lookup_link_slot finds one. Otherwise the object sets its target
 * height to 0x300, moves on to reset_height_motion and returns 0. */
u32 lookup_part_b_then_step(struct Actor *obj)
{
    u32 slot = lookup_link_slot(obj);
    if (slot == 0)
    {
        obj->targetZ = 0x300;
        obj->state = (void (*)(struct Actor *))reset_height_motion;
        return 0;
    }
    return slot;
}

/* If the pose's flag 0x08 is set, releases the child and moves the actor to its part's target position
 * (height from the base), then waits for the next index. */
void remove_child_and_move(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        struct ActorPart *part;
        s32 flags;

        sprite_set_action((struct SpriteObj *)obj, 2, 0x40B3, 0);
        obj_release((struct PoolObj *)obj->child);
        obj->targetX = (part = obj->part)->targetX;
        obj->targetY = part->targetY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x200;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* While the pose's flag 8 is set, counts the actor's timer down; at zero, plays action 5
   on the actor (with 0x40B4) and on its child, then hands over to spawn_slot_sprite. */
void timer_then_anim5(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0x40B4, 0);
            sprite_set_action((struct SpriteObj *)obj->child, 5, 0, 0);
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))spawn_slot_sprite;
        }
    }
}

/* Arms the state that follows the slot after its action 0x2F plays (slot_anim_2f_then_follow); returns 1 (done). */
s32 arm_slot_anim_2f_then_follow(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))slot_anim_2f_then_follow;
    return 1;
}

/* Puts the actor into the slot-animation state that runs the 0x2f animation, then the 0x2e0d step. Returns 1. */
s32 arm_slot_anim_2f_then_step_2e0d(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))slot_anim_2f_then_step_2e0d;
    return 1;
}

/* Plays action 0x2F on the first partner's actor body (partners[0] + 8), then hands obj to
 * slot_follow_move. */
void slot_anim_2f_then_follow(struct Actor *obj)
{
    struct Actor *slot = (struct Actor *)((u8 *)gWorld->slots[0] + 8);

    sprite_set_action((struct SpriteObj *)slot, 0x2F, 0, 0);
    obj->state = (void (*)(struct Actor *))slot_follow_move;
}

/* Plays sprite action 0x2F on the first partner's sprite (the partner block at +8),
   then moves the object on to slide_to_anchor_start. */
void slot_anim_2f_then_step_2e0d(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)((u8 *)gWorld->slots[0] + 8), 0x2F, 0, 0);
    obj->state = (void (*)(struct Actor *))slide_to_anchor_start;
}

/* Once the first partner's pose has its flag 8 set (its animation is done), sends obj to a point 0x4000
   to the right of that partner's slot, at speed 0x100 with flag 0x20 in flags79; the slot changes to
   action 0x30 and obj to action 2, and obj then waits in action16_when_index_zero. */
void slot_follow_move(struct Actor *obj)
{
    struct Actor *slot = (struct Actor *)((u8 *)gWorld->slots[0] + 8);
    s32 flags;

    if (slot->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)slot, 0x30, 0, 0);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->targetX = slot->posX + 0x4000;
        obj->targetY = slot->posY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x100;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))action16_when_index_zero;
    }
}

/* Once the first partner (gWorld->partners[0]) is in its pose (flag 8), makes it play action 0x30 and
 * this object action 2, then slides this object to 64 px right of the partner, at its height, and
 * waits in begin_fx_wait. */
void slide_to_anchor_start(struct Actor *obj)
{
    struct Actor *partner = (struct Actor *)((u8 *)gWorld->slots[0] + 8);
    s32 flags;

    if (partner->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)partner, 0x30, 0, 0);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->targetX = partner->posX + 0x4000;
        obj->targetY = partner->posY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x100;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))begin_fx_wait;
    }
}

/* State that waits for obj->index to reach 0. Then the sprite plays action 0x16 and the object moves on
 * to spawn_child_and_place. */
void action16_when_index_zero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x16, 0, 0);
        obj->state = (void (*)(struct Actor *))spawn_child_and_place;
    }
}

/* First step of the effect wait: once the index has run out, plays effect 0x2222 at the
 * actor's base position, then moves on to advance_offset_then_notify. */
void begin_fx_wait(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x13, 0, 0);
        effect_spawn_at(0x2222, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))advance_offset_then_notify;
        obj->dx = index;
    }
}

/* Counts obj->dx up by one each call. At 55 it clears slot 0x9D. Once the pose is done, obj plays
   action 0x14, its partner (gWorld->partners[0]) plays action 0 with 0x40AE, and the state moves
   on to pose_action15_then_exit. */
void advance_offset_then_notify(struct Actor *obj)
{
    obj->dx++;
    if ((s16)obj->dx == 0x37)
    {
        set_slot_value(0x9D, -1);
    }
    if (obj->sprite->flags.byte & 8)
    {
        struct Actor *partner = (struct Actor *)((u8 *)gWorld->slots[0] + 8);

        sprite_set_action((struct SpriteObj *)obj, 0x14, 0, 0);
        sprite_set_action((struct SpriteObj *)partner, 0, 0x40AE, 0);
        obj->state = (void (*)(struct Actor *))pose_action15_then_exit;
    }
}

/* Once the pose's flag 8 is set, switches the sprite to action 0x15 and hands the object over to spawn_child_and_arm. */
void pose_action15_then_exit(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x15, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))spawn_child_and_arm;
    }
}
