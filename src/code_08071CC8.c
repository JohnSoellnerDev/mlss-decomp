#include "global.h"
#include "structs.h"
#include "struct/wave_obj.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/speed_move.h"
#include "actor/wave.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "menu/char_menu.h"
#include "system/agb_main.h"
#include "struct/world.h"

extern struct World *gWorld;

struct Bits7F
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};


u32 mt19937_next(void);

extern const u8 gStepSequenceTable[];
extern u32 gUnk_03000E3C;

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
        effect_spawn_at(0x21C6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct ActorObj *)obj);
        shooter = ((struct WaveObj *)gWorld->slots[0]);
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
        effect_spawn_at(0x21E9, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct ActorObj *)obj);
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
    effect_spawn_at(0x21E1, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct ActorObj *)obj);
    obj->param0 = 0x300; /* upward speed */
    obj->param4 = 0x33;  /* gravity */
    obj->counter = 1;
    obj->state = accelerate_height;
    return 0;
}
