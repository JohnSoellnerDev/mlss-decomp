/* Wave actors: arc throws and spawn sequences, leftward and rightward waves, random launches
 * and the wave's cleanup. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/pose_bits.h"
#include "struct/wave_obj.h"
#include "system/ram_routines.h"
#include "actor/wave.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "menu/char_menu.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "structs.h"
#include "actor/actor_candidates.h"
#include "battle/battle_display.h"
#include "system/mt19937.h"

extern struct World *gWorld;

struct ObjBits78
{
    u8 low5 : 5;
    u8 top3 : 3;
};

extern u8 gUnk_03000E7C;
extern u8 gUnk_03000E7D;
extern const u8 gStepSequenceTable[];


static inline s32 arc_px(s32 v)
{
    if (v < 0)
    {
        v += 0xFF;
    }
    return v >> 8;
}

/*
 * On the pose's event flag (8): play action 6 and effect 0x2041, spawn object 0x40E3 16 pixels left
 * of the base (with this object's bytes 0x74-0x75 and facing), and throw it in a 44-frame arc that
 * peaks 64 pixels up to the point (param9C, paramA0) this object holds; then idle.
 */
void obj_spawn_child_arc(struct Actor *obj)
{
    struct Actor *child;
    s32 distX;
    s32 distY;
    s32 facing;
    s32 frames;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        effect_spawn_at(0x2041, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40E3, obj->baseX / 0x100 - 16, obj->baseY / 0x100,
                          obj->baseZ / 0x100, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        child->drawGroup = obj->drawGroup;
        child->drawDepth = obj->drawDepth;
        facing = obj->flags78 >> 5;
        ((struct ObjBits78 *)&child->flags78)->top3 = facing;
        child->state = (void (*)(struct Actor *))obj_arc_step_clamped;
        child->targetX = obj->param9C;
        child->targetY = obj->paramA0;
        child->targetZ = 0;
        child->dx = arc_px(child->posX);
        child->dy = arc_px(child->posY);
        child->dh = arc_px(child->posZ);
        distX = child->targetX - ((s16)child->dx << 8);
        distY = child->targetY - ((s16)child->dy << 8);
        MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distX * distX + distY * distY); /* result unused */
        frames = 44;
        child->param9C = -33;
        child->paramA0 = frames;
        child->paramA4 = distX;
        child->paramA8 = distY;
        child->timer = 0;
        set_slot_value(0x13B, -1);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_pose_idle;
    }
}

/*
 * One frame of a thrown object's flight (set up by obj_spawn_child_arc): X and Y move linearly from
 * the start (dx, dy) by the distance (paramA4, paramA8) over paramA0 frames, and the height follows a
 * parabola, curvature param9C, that peaks 64 pixels above dh halfway through. X and Y stop at the
 * target. Once past the peak and back on the ground it plays effect 0x2049 and sound 0x65
 * (set_slot_value queues a song at a volume) and waits 32 frames in obj_timer_finish.
 */
void obj_arc_step_clamped(struct Actor *obj)
{
    s32 newX;
    s32 fromPeak;
    s32 height;
    s32 peakHeight;

    newX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
    obj->posX = newX;
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
    fromPeak = (s16)obj->timer - obj->paramA0 / 2;
    height = fromPeak * fromPeak;
    height = height * obj->param9C;
    peakHeight = ((s16)obj->dh << 8) + 0x4000;
    obj->posZ = height + peakHeight;
    if (newX <= obj->targetX)
    {
        obj->posX = obj->targetX;
    }
    if (obj->targetY > ((s16)obj->dy << 8))
    {
        if (obj->posY >= obj->targetY)
        {
            obj->posY = obj->targetY;
        }
    }
    else if (obj->posY <= obj->targetY)
    {
        obj->posY = obj->targetY;
    }
    obj->timer++;
    if ((s16)obj->timer >= obj->paramA0 / 2)
    {
        if (obj->posZ <= 0)
        {
            effect_spawn_at(0x2049, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            set_slot_value(0x65, -1);
            obj->posZ = 0;
            obj->timer = 32;
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_timer_finish;
        }
    }
}

/*
 * HP drain: pushes the owner right each frame (unless its pose flag 0x20 is set) and spawns effect
 * 0x202E every 10 frames. After the animation has ended `timer` times it plays action 4 and heals
 * its part by 60% of the damage its attack (link power * 0.4 * powScale) does against the owner's
 * defense (* 0.2 * defScale), at least 1, shows the HP gained and goes to obj_pose_action_5.
 * menu_cursor_pos(points, max, amount) adds amount to points, at most max.
 */
void obj_countdown_place_and_setup(struct Actor *obj)
{
    struct Actor *owner;
    struct ActorPart *part;
    struct ActorPart *ownerPart;
    s32 t;
    s32 power;
    s32 powScale;
    s32 defense;
    s32 defScale;
    s32 damage;
    s32 defense51;
    s32 defense3;
    s32 heal;
    s32 newHp;
    s32 popupZ;
    s32 gained;

    if (!((obj->owner)->sprite->flags.byte & 0x20))
    {
        (obj->owner)->posX += 0x100;
    }
    obj->param9C--;
    if (obj->param9C <= 0)
    {
        effect_spawn_at(0x202E, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->param9C = 10;
    }
    if (obj->sprite->flags.byte & 8)
    {
        t = obj->timer - 1;
        obj->timer = t;
        if ((t << 16) <= 0)
        {
            set_slot_value(0xD5, -1);
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
            effect_spawn_at(0x2059, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            owner = obj->owner;
            power = ((struct Sprite *)(s32)obj->anim)->rotation;
            part = obj->part;
            powScale = part->powScale;
            ownerPart = owner->part;
            defense = ownerPart->defense;
            defScale = ownerPart->defScale;
            damage = power * 102;
            damage = arc_px(damage * powScale);
            defense3 = (defense << 1) + defense;
            defense51 = defense3 + (defense3 << 4);
            damage = damage - arc_px(defScale * defense51);
            damage = arc_px(damage);
            if (damage <= 0)
            {
                damage = 1;
            }
            heal = (((damage << 4) - damage) << 2) / 100; /* 60% */
            newHp = menu_cursor_pos(part->hp, part->maxHp, heal);
            popupZ = signed_byte_e4((struct PartObj *)obj->part);
            gained = newHp - obj->part->hp;
            popup_digit_spawn(gained, arc_px(obj->baseX), arc_px(obj->baseY), popupZ, 1);
            obj->part->hp = newHp;
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_pose_action_5;
        }
    }
}

/*
 * One step of the attack sequence: gStepSequenceTable row gUnk_03000E7C (6 bytes a row), step
 * gUnk_03000E7D, names the target slot. Spawns object 0x40E8 at that target's position (4 pixels
 * lower) with no state of its own, plays action 0xA on a target above y 0x68 (else action 8) and
 * waits 18 frames in obj_timer_table_next, which moves on to the next step.
 */
void obj_spawn_child_from_table(struct Actor *obj)
{
    struct Actor *target;
    struct Actor *child;
    struct ActorPart *part;
    s32 slot;

    slot = gStepSequenceTable[gUnk_03000E7D + gUnk_03000E7C * 6];
    target = (struct Actor *)((u8 *)gWorld->slots[slot + 6] + 8);
    part = obj->part;
    child = (struct Actor *)obj_spawn((struct PoolObj *)part, 0x40E8, target->part->targetX / 0x100,
                      target->part->targetY / 0x100 + 4, target->part->targetH / 0x100,
                      ((u32)obj->sprite->mirror << 25) >> 31, 1);
    obj->child = child;
    child->drawGroup = obj->drawGroup;
    child->drawDepth = obj->drawDepth;
    *(u8 *)&child->flags |= 1;
    child->state = (void (*)(struct Actor *))NULL;
    if (target->part->targetY < 0x6800)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
    }
    obj->timer = 18;
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_timer_table_next;
}

/* One step of a spawner's sequence: plays its action, and when its param A8 is set, spawns a child that
   flies from the spawner to the matching partner's part (the partner picked by the spawner's sequence
   position). Then it advances the sequence counters, and hands over to the table step after two passes. */
void obj_spawn_child_seq(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *partner_b;
    struct Actor *partner_a;
    struct ActorPart *src;
    struct ActorPart *part;
    s32 pick;
    s32 dx;
    s32 dy;
    s32 steps;
    s32 half;
    s32 factor;

    sprite_set_action((struct SpriteObj *)obj, obj->paramA4 + 8, 0, 0);
    obj->timer = 2;
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_timer_to_f870;
    if (obj->paramA8 != 0)
    {
        pick = 0;
        if (obj->paramA4 == 0)
        {
            if (obj->param9C == 0 || obj->param9C == 2)
            {
                pick = 2;
            }
        }
        else if (obj->paramA4 == 2 && (u32)obj->param9C <= 1)
        {
            pick = 1;
        }
        if (pick != 0)
        {
            partner_a = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_A] + 8);
            partner_b = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_B] + 8);
            part = obj->part;
            child = (struct Actor *)obj_spawn((struct PoolObj *)part, 0x40E5, obj->baseX / 0x100 - 8, obj->baseY / 0x100,
                              obj->baseZ / 0x100 + 0x18, ((u32)obj->sprite->mirror << 25) >> 31, 1);
            obj->child = child;
            child->drawGroup = obj->drawGroup;
            child->drawDepth = obj->drawDepth;
            ((struct ObjBits78 *)&child->flags78)->top3 = obj->flags78 >> 5;
            child->state = (void (*)(struct Actor *))obj_arc_to_base_sprite;
            if (pick == 1)
            {
                child->targetX = (src = partner_a->part)->targetX + 0x800;
                child->targetY = src->targetY + 0x300;
                child->targetZ = src->targetH;
            }
            else
            {
                child->targetX = (src = partner_b->part)->targetX + 0x1000;
                child->targetY = src->targetY;
                child->targetZ = src->targetH;
            }
            child->dx = arc_px(child->posX);
            child->dy = arc_px(child->posY);
            child->dh = arc_px(child->posZ);
            dx = child->targetX - ((s16)child->dx << 8);
            dy = child->targetY - ((s16)child->dy << 8);
            steps = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy) / 0x180;
            half = steps / 2;
            factor = 0x3000 / (half * half);
            if (factor == 1)
            {
                factor = 2;
            }
            child->param9C = -factor;
            child->paramA0 = steps;
            child->paramA4 = dx;
            child->paramA8 = dy;
            child->timer = 0;
            child->targetZ = 0;
            child->targetX = pick;
            child->anim = (const u8 *)(s32)obj->anim;
            effect_spawn_at(0x2061, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            set_slot_value(0x85, -1);
        }
    }
    if (obj->paramA0 == 0)
    {
        obj->paramA4++;
        if (obj->paramA4 > 9)
        {
            obj->paramA4 = 0;
            obj->paramA8++;
            if (obj->paramA8 > 1)
            {
                obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_timer_then_table_step;
            }
        }
    }
    else
    {
        obj->paramA4--;
        if (obj->paramA4 < 0)
        {
            obj->paramA4 = 9;
        }
        if (obj->paramA4 == 0)
        {
            obj->paramA8++;
            if (obj->paramA8 > 1)
            {
                obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_timer_then_table_step;
            }
        }
    }
}

/*
 * Thrown-object state set up by obj_spawn_child_seq: spins the sprite (targetH is the spin angle, +0x400 a
 * frame) and moves it along a parabola from its start (dx, dy, dh in pixels) by the distance
 * (paramA4, paramA8) over paramA0 frames, param9C being the (negative) curvature and the peak 0x30 pixels up.
 * Once past the peak and on the ground: sound 0x9C, effect 0x2069, action 0 with sprite 0x40E6,
 * and obj_link_then_finish after 14 frames.
 */
void obj_arc_to_base_sprite(struct Actor *obj)
{
    s32 newX;
    s32 fromPeak;
    s32 height;
    s32 startHeight;

    obj->sprite->rotation = obj->targetZ;
    obj->targetZ += 0x400;
    newX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
    obj->posX = newX;
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
    fromPeak = (s16)obj->timer - obj->paramA0 / 2;
    height = fromPeak * fromPeak;
    height = height * obj->param9C;
    startHeight = ((s16)obj->dh << 8) + 0x3000;
    obj->posZ = height + startHeight;
    obj->timer++;
    if ((s16)obj->timer >= obj->paramA0 / 2)
    {
        if (obj->posZ <= 0)
        {
            obj->posZ = 0;
            set_slot_value(0x9C, -1);
            effect_spawn_at(0x2069, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            obj->dx = 0;
            obj->sprite->rotation = 0;
            sprite_set_action((struct SpriteObj *)obj, 0, 0x40E6, 0);
            obj->timer = 0xE;
            obj->state = (void (*)(struct Actor *))obj_link_then_finish;
        }
    }
}


/*
 * Waits on the partner in party slot targetX + 5 (its actor body, 8 bytes into the slot's entry): once that
 * partner's state at +0x18 is idle, links to it one time (dx is set after the link). Then counts the timer
 * down; when it runs out, spawns effect 0x2071 at the actor's position and releases the actor.
 */
void obj_link_then_finish(struct Actor *obj)
{
    struct Actor *partner = (struct Actor *)((u8 *)gWorld->slots[obj->targetX + 5] + 8);

    if (*(s32 *)((u8 *)partner + 0x18) == 0)
    {
        if (obj->dx == 0)
        {
            partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)partner, 0xFF);
            obj->dx = 1;
        }
    }
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x2071, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj_release((struct PoolObj *)obj);
    }
}


/* Starts the leftward wave: keeps the object's cell-aligned position, aims it at the owner's part
 * (the offsets from that cell to the target are stored for the wave's movement), and switches to obj_wave_left. */
void obj_start_wave_left(struct Actor *obj)
{
    obj->dx = obj->posX / 0x100;
    obj->dy = obj->posY / 0x100;
    obj->paramA4 = (obj->owner)->part->targetX - (obj->dx << 8);
    obj->paramA8 = (obj->owner)->part->targetY - (obj->dy << 8);
    sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
    obj->posZ = 0x1000;
    obj_list_push_default((struct SpriteObj *)obj);
    obj->handler58 = (void (*)(struct Actor *))obj_link_owner_go;
    obj->handler60 = (void (*)(struct Actor *))obj_lookup_slot_start;
    set_slot_value(0x6C, -1);
    obj->state = (void (*)(struct Actor *))obj_wave_left;
}


/* State set by obj_start_wave_left: the object glides left along the straight line from its start
   pixel (dx, dy) to its owner's spot (slope paramA8 / paramA4), bobbing around height 0xE00 on a
   wave whose phase is targetH (8.8, 0x100 per cycle). It moves faster (and the wave runs faster) in
   the first half of each cycle. Once it is 32 px off the left edge it leaves the object list,
   reappears at x = 256 on its own spot's row and goes on to obj_wave_left_to_target. */
void obj_wave_left(struct Actor *obj)
{
    obj->posZ = 0xE00 - (gSineTable[((obj->targetZ / 0x100) - 0x40) & 0xFF] / 0x40) * 2;
    if ((u32)((obj->targetZ / 0x100) & 0x7F) <= 0x3F)
    {
        obj->posX += -0x199;
        obj->targetZ += 0x400;
    }
    else
    {
        obj->posX += -0x133;
        obj->targetZ += 0x300;
    }
    /* positions are 24.8 fixed point */
    obj->posY = obj->paramA8 * (obj->posX - (obj->dx << 8)) / obj->paramA4 + (obj->dy << 8);
    obj->sprite->rotation = obj->targetZ;
    if (obj->posX / 0x100 <= -0x20)
    {
        obj_list_remove((struct SpriteObj *)obj);
        obj->posX = 0x10000;
        obj->posY = obj->part->targetY;
        obj->state = (void (*)(struct Actor *))obj_wave_left_to_target;
        obj->targetZ = 0xF000;
    }
}


/* State set by obj_wave_left once the object has come back in from the right edge: it glides left
 * along its own spot's row, bobbing around height 0xE00 on the same wave (phase targetH, 8.8,
 * 0x100 per cycle; faster in the first half of each cycle). Once it reaches its part's target x it
 * snaps onto it and goes on to obj_wave_rise_stop. */
void obj_wave_left_to_target(struct Actor *obj)
{
    obj->posZ = 0xE00 - (gSineTable[((obj->targetZ / 0x100) - 0x40) & 0xFF] / 0x40) * 2;
    if ((u32)((obj->targetZ / 0x100) & 0x7F) <= 0x3F)
    {
        obj->posX += -0x199;
        obj->targetZ += 0x400;
    }
    else
    {
        obj->posX += -0x133;
        obj->targetZ += 0x300;
    }
    obj->sprite->rotation = obj->targetZ;
    if (obj->posX <= obj->part->targetX)
    {
        obj->posX = obj->part->targetX;
        obj->state = (void (*)(struct Actor *))obj_wave_rise_stop;
    }
}


/* Raises the wave's target height by 4 pixels (8.8 fixed point) a frame and sets its height from the sine
   table. When the target height stops rising, the wave ends its action and stops its sound. */
void obj_wave_rise_stop(struct Actor *obj)
{
    s32 prevHeight = obj->targetZ & 0xFF00;
    s32 sine;

    obj->targetZ += 0x400;
    obj->sprite->rotation = obj->targetZ;
    sine = gSineTable[((obj->targetZ / 0x100) - 0x40) & 0xFF];
    obj->posZ = 0xE00 - (sine / 0x40) * 2;
    if ((obj->targetZ & 0xFF00) <= prevHeight)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->posZ = 0;
        obj->sprite->rotation = 0;
        obj->state = 0;
        sound_stop_song(0x6C);
    }
}


/* State set by obj_lookup_slot_start: the mirror of obj_wave_left. The object glides right along
   the straight line from its start pixel (dx, dy) to its own spot (paramA4, paramA8 is the span),
   bobbing around height 0xE00 on a wave whose phase targetH now runs backwards. It moves faster in
   the first half of each cycle and, once it reaches its spot, snaps onto it and goes on to
   obj_wave_fall_stop. */
void obj_wave_right(struct Actor *obj)
{
    obj->posZ = 0xE00 - (gSineTable[((obj->targetZ / 0x100) - 0x40) & 0xFF] / 0x40) * 2;
    if ((u32)((obj->targetZ / 0x100) & 0x7F) <= 0x3F)
    {
        obj->posX += 0x600;
        obj->targetZ += -0xC00;
    }
    else
    {
        obj->posX += 0x400;
        obj->targetZ += -0x900;
    }
    /* y follows the line: spanY * (x - startX) / spanX + startY, all 24.8 fixed point */
    obj->posY = obj->paramA8 * (obj->posX - (obj->dx << 8)) / obj->paramA4 + (obj->dy << 8);
    obj->sprite->rotation = obj->targetZ;
    if (obj->posX >= obj->part->targetX)
    {
        obj->posX = obj->part->targetX;
        obj->posY = obj->part->targetY;
        obj->state = (void (*)(struct Actor *))obj_wave_fall_stop;
    }
}


/* One step of a wave's fall: lowers targetH by 0x0C00, sets the pose phase and
 * the sprite's height offset (posH) from the sine table. When the high byte of
 * the height wraps around (did not drop), the fall is over: action 0, state 0. */
void obj_wave_fall_stop(struct Actor *obj)
{
    s32 prevHeight = obj->targetZ & 0xFF00;
    s32 sine;

    obj->targetZ += -0xC00;
    obj->sprite->rotation = obj->targetZ;
    sine = gSineTable[((obj->targetZ / 0x100) - 0x40) & 0xFF];
    obj->posZ = 0xE00 - (sine / 0x40) * 2;
    if ((obj->targetZ & 0xFF00) >= prevHeight)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->posZ = 0;
        obj->sprite->rotation = 0;
        obj->state = 0;
    }
}


/* Falls under gravity (param9C is the vertical speed, paramA0 the gravity). On landing it plays
   action 3, then heads for a spot 64 px right of its owner, on the row of one of the two heroes
   picked at random, plays sound 0xA7 and goes on to obj_setup_part_motion. */
void obj_land_random_target(struct Actor *obj)
{
    struct Actor *heroA;
    struct Actor *heroB;

    obj->posZ += obj->param9C;
    obj->param9C -= obj->paramA0;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action((struct SpriteObj *)obj, 3, 0x40E7, 0);
        /* gWorld->partners[6] and [7] are the two heroes; their actor body sits 8 bytes in */
        heroA = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_A] + 8);
        heroB = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_B] + 8);
        if (mt19937_next() & 1)
        {
            obj->targetY = heroA->part->targetY;
        }
        else
        {
            obj->targetY = heroB->part->targetY;
        }
        obj->targetX = (obj->owner)->part->targetX + 0x4000;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x280;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        set_slot_value(0xA7, -1);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_setup_part_motion;
    }
}


/* Release timer: while the pose's flag 8 is set, counts obj->timer down. At zero it plays the release
   action (3 when the part has no slot, 0x21 otherwise), clears the pose's bit6, restarts the timer at
   60 frames and hands over to obj_timer_to_move. */
void obj_timer_release(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            if ((obj->owner)->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0x21, 0, 0);
            }
            ((struct PoseBits *)&obj->sprite->mirror)->bit6 = 0;
            obj->timer = 0x3C;
            obj->state = (void (*)(struct Actor *))obj_timer_to_move;
        }
    }
}


/* Counts the actor's wait timer down. When it runs out, the actor leaves its
 * anchor point: it marks its pose, stops the sound slot, starts the fall
 * animation, records its base position as the start of the move, and
 * computes the target offset from the owner, then switches to obj_fall_to_ground. */
void obj_timer_to_move(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        *(u8 *)&obj->sprite->mirror |= 0x40;
        set_slot_value(0x11C, -1);
        sprite_set_action((struct SpriteObj *)obj, 0x17, 0, 0);
        obj->param9C = obj->baseX;
        obj->paramA0 = obj->baseY;
        obj->paramA4 = 0;
        obj->targetX = obj->baseX - (obj->owner)->posX;
        obj->targetY = (obj->owner)->posY - obj->baseY;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))obj_setup_wait_target;
        obj->handler60 = (void (*)(struct Actor *))obj_lookup_part_setup;
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_fall_to_ground;
    }
}


/* Plays action 0x19 and sets up a jump from where the obj is to the fixed point (0x70, 0x68) for
   obj_move_by_path: one frame per 2.5 pixels of ground distance, and a height arc factor that peaks
   0x30 pixels above the start halfway through (at least 2 in size). param9C is kept in targetH
   until the obj lands. */
void obj_launch_to_target(struct Actor *obj)
{
    s32 distX;
    s32 distY;
    s32 frames;
    s32 halfFrames;
    s32 arcFactor;

    sprite_set_action((struct SpriteObj *)obj, 0x19, 0, 0);
    obj->targetZ = obj->param9C;
    obj->targetX = 0x70 << 8;
    obj->targetY = 0x68 << 8;
    obj->dx = obj->posX / 0x100;
    obj->dy = obj->posY / 0x100;
    obj->dh = obj->posZ / 0x100;
    distX = obj->targetX - (obj->dx << 8);
    distY = obj->targetY - (obj->dy << 8);
    frames = (s32)MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(distX * distX + distY * distY) / 0x280; /* 2.5 px per frame */
    halfFrames = frames / 2;
    arcFactor = 0x3000 / (halfFrames * halfFrames);
    if (arcFactor == 1)
    {
        arcFactor = 2;
    }
    obj->param9C = -arcFactor;
    obj->paramA0 = frames;
    obj->paramA4 = distX;
    obj->paramA8 = distY;
    obj->timer = 0;
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_move_by_path;
}

struct ModeBits
{
    u8 low : 5;
    u8 bit5 : 1;
    u8 rest : 2;
};

/*
 * One frame of the jump set up by obj_launch_to_target: x and y move in a straight line from the
 * start (dx, dy) by (paramA4, paramA8) over paramA0 frames, and the height follows a parabola
 * (param9C < 0) that peaks 0x3000 above the start half way through. Once past the peak and back on
 * the ground it lands: action 0x1A, sound 0xA3, dust effect 0x2001, param9C gets back the count
 * saved in targetH, and the next state is obj_random_pick_start.
 */
void obj_move_by_path(struct Actor *obj)
{
    s32 fromPeak;
    s32 fromPeakSq;
    s32 peakHeight = 0x3000;

    /* timer: frames since the launch; paramA0: frames the whole jump takes */
    obj->posX = (obj->paramA4 * (s16)obj->timer / obj->paramA0) + (obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer / obj->paramA0) + (obj->dy << 8);
    fromPeak = (s16)obj->timer - obj->paramA0 / 2;
    fromPeakSq = fromPeak * fromPeak;
    obj->posZ = obj->param9C * fromPeakSq + ((obj->dh << 8) + peakHeight);
    obj->timer++;
    if ((s16)obj->timer >= obj->paramA0 / 2)
    {
        if (obj->posZ <= 0)
        {
            obj->posZ = 0;
            sprite_set_action((struct SpriteObj *)obj, 0x1A, 0, 0);
            set_slot_value(0xA3, -1);
            effect_spawn_at(0x2001, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            obj->param9C = obj->targetZ;
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_random_pick_start;
        }
    }
}

/* State: at the end of each loop of the pose's animation, counts timer down. When it runs out,
 * plays action 0x1E and sound 0xAF, spawns effect 0x200A at the base position (in pixels), starts
 * table effect 0x17D2 (kept in gEffectFollower), hooks obj_notify_and_show and obj_lookup_part_move
 * and goes on to obj_count_down_exit. */
void wave_obj_timer_spawn_effect(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0x1E, 0, 0);
            set_slot_value(0xAF, -1);
            effect_spawn_at(0x200A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            gEffectFollower = effect_from_table_obj(obj, 0x17D2);
            obj->handler58 = (void (*)(struct Actor *))obj_notify_and_show;
            obj->handler60 = (void (*)(struct Actor *))obj_lookup_part_move;
            obj->state = (void (*)(struct Actor *))obj_count_down_exit;
        }
    }
}

/* Once the object's pose animation is done, counts down its param9C repeats. When none are left it
   plays action 0x20 and waits for its index; otherwise it plays action 0x1F and starts a move to
   (0x70, 0x68) px at its base height, to be counted again by obj_index_zero_count. */
void obj_count_down_exit(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->param9C--;
        if (obj->param9C <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0x20, 0, 0);
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0x1F, 0, 0);
            obj->targetX = 0x7000;
            obj->targetY = 0x6800;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x100;
            *(u8 *)&obj->flags |= 0x20;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_index_zero_count;
        }
    }
}

/* One step of a random launch: when the pose has flag 8, plays the launch action, rolls one of six
 * kinds (weighted 10/60/5/10/5/10 percent), spawns the matching child at the actor's position, aims it
 * at a partner on a random side (sides 0-1 for kinds 0-3, 2-3 for kinds 4-5), and sets its arc from
 * the distance. The actor then goes to pose action 0x27. */
void random_launch_step(struct Actor *obj)
{
    struct Actor *launched;
    struct Actor *target;
    u32 kind;
    u8 side;
    s32 slot;
    u8 roll;
    s32 deltaX;
    s32 deltaY;
    s32 dist;
    s32 frames;
    s32 halfFrames;
    s32 arc;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x26, 0, 0);
        set_slot_value(0x128, -1);
        roll = mt19937_next() % 100;
        if (roll < 10)
            kind = 0;
        else if (roll < 70)
            kind = 1;
        else if (roll < 75)
            kind = 2;
        else if (roll < 85)
            kind = 3;
        else if (roll < 90)
            kind = 4;
        else
            kind = 5;

        switch (kind)
        {
        case 0:
            launched = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4188, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100,
                              ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
            break;
        case 1:
            launched = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x2089, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100,
                              ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
            break;
        case 2:
        case 4:
            launched = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40B1, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100,
                              ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
            break;
        case 3:
        case 5:
            launched = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40B2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100,
                              ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
            break;
        }
        launched->drawGroup = obj->drawGroup;
        launched->drawDepth = obj->drawDepth;
        launched->flags78 = (launched->flags78 & 0x1F) | 0x20;

        if (kind < 4)
            side = mt19937_next() % 2;
        else
            side = mt19937_next() % 2 + 2;

        slot = 6;
        target = (struct Actor *)((u8 *)gWorld->slots[slot | side] + 8);
        launched->targetX = target->part->targetX;
        launched->targetY = target->part->targetY;
        launched->dx = launched->baseX / 0x100;
        launched->dy = launched->baseY / 0x100;
        launched->dh = launched->baseZ / 0x100;
        deltaX = launched->targetX - ((s32)launched->dx << 8);
        deltaY = launched->targetY - ((s32)launched->dy << 8);
        dist = ((s32 (*)(s32))gMathRoutines)(deltaX * deltaX + deltaY * deltaY);

        switch (side)
        {
        case 0:
            dist = dist * 2 / 3;
            deltaX = deltaX * 2 / 3;
            deltaY = deltaY * 2 / 3;
            break;
        case 1:
            dist = dist * 2 / 3;
            deltaX = deltaX * 2 / 3;
            deltaY = deltaY * 2 / 3;
            break;
        case 2:
            dist = dist / 3;
            deltaX = deltaX / 3;
            deltaY = deltaY / 3;
            break;
        default:
            dist = dist / 3;
            deltaX = deltaX / 3;
            deltaY = deltaY / 3;
            break;
        }

        frames = dist / 0x233;
        halfFrames = frames / 2;
        switch (side)
        {
        case 0:
            arc = 0x4000 / (halfFrames * halfFrames);
            launched->targetY = 0x4000;
            break;
        case 1:
            arc = 0x4000 / (halfFrames * halfFrames);
            launched->targetY = 0x4000;
            break;
        case 2:
            arc = 0x400 / (halfFrames * halfFrames);
            launched->targetY = 0x400;
            break;
        default:
            arc = 0x400 / (halfFrames * halfFrames);
            launched->targetY = 0x400;
            break;
        }
        if (arc == 1)
            arc = 2;
        launched->param9C = -arc;
        launched->paramA0 = frames;
        launched->paramA4 = deltaX;
        launched->paramA8 = deltaY;
        launched->timer = 0;
        launched->targetX = dist;
        launched->targetZ = kind;
        launched->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_move_by_velocity_b;
        launched->anim = (const u8 *)(s32)obj->anim;
        launched->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        launched->flags77.bits.unk77_6 = 1;
        launched->flags77.bits.unk77_5 = 0;
        obj_list_push_default((struct SpriteObj *)launched);
        launched->handler5C = launched->handler58 = (void (*)(struct Actor *))wave_obj_dispatch_by_mode;
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))obj_pose_action_27;
    }
}


/* State after a launch (random_launch_step), once the animation has finished and the timer has run
 * out: with launches left it winds up again (action 0x25) and launches the next one; after the last
 * one it plays action 0x28 and moves at speed 0x180 back to its part's target point, which
 * obj_index_wait_end waits out. targetH counts the launches until it becomes the target height. */
void obj_counter_next_target(struct WaveObj *obj)
{
    void (*next)(struct WaveObj *);
    u8 *flags;

    if (obj->pose->flags & 8)
    {
        obj->timer--;
        if (obj->timer <= 0)
        {
            obj->phase--;
            if (obj->phase <= 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 0x28, 0, 0);
                obj->targetX = obj->part->targetX;
                obj->targetY = obj->part->targetY;
                obj->phase = obj->part->targetH;
                obj->motionSpeed = 0x180;
                flags = &obj->flags;
                *flags |= 0x20; /* start_motion: targetX/Y/H are a position, not an offset */
                obj->motionStart = 0;
                start_motion((struct MotionObj *)obj);
                next = obj_index_wait_end;
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0x25, 0, 0);
                next = (void (*)(struct WaveObj *))random_launch_step;
            }
            obj->state = next;
        }
    }
}

/* One frame of a bouncing hop: x and y go linearly from the hop's start (dx, dy) by (param4,
 * select) over param0 frames, the height follows a parabola (counter * frames-from-middle squared,
 * peaking targetY above dh). Gone once it is 32 pixels past the left edge; landing (height back
 * to 0 after the middle) starts the next hop from the base point. */
void obj_move_by_velocity_b(struct WaveObj *obj)
{
    s32 fromMiddle;

    obj->x = (obj->param4 * obj->timer) / obj->param0 + (obj->dx << 8);
    obj->y = (obj->select * obj->timer) / obj->param0 + (obj->dy << 8);
    fromMiddle = obj->timer - obj->param0 / 2;
    obj->h = (fromMiddle * fromMiddle) * obj->counter + obj->targetY + (obj->dh << 8);
    obj->timer++;
    if (obj->x / 0x100 < -32)
    {
        obj_release((struct PoolObj *)obj);
    }
    else if (obj->timer >= obj->param0 / 2 && obj->h <= 0)
    {
        obj->h = 0;
        obj->timer = 0;
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
    }
}

/*
 * Contact handler: what `item` does to the unit it touches depends on its phase field.
 * 0 heals the unit 8 HP (part->cursorX, at most part->cursorY) and pops up the amount healed,
 * 1 sets gWorld->unk18, 2 rolls anim_bit1_chance(200) on it, anything else is a plain hit.
 * The item is released either way.
 */
s32 wave_obj_dispatch_by_mode(struct WaveObj *item, struct WaveObj *unit)
{
    s32 kind = item->phase;
    s32 hp;
    s32 popupKind;

    switch (kind)
    {
    case 0:
        hp = menu_cursor_pos(unit->part->cursorX, unit->part->cursorY, 8);
        popupKind = signed_byte_e4((struct PartObj *)unit->part);
        popup_digit_spawn(hp - unit->part->cursorX, unit->baseX / 0x100, unit->baseY / 0x100, popupKind, 1);
        unit->part->cursorX = hp;
        effect_spawn_at(0xF93, unit->baseX / 0x100, unit->baseY / 0x100, unit->baseH / 0x100, (struct Actor *)unit);
        break;
    case 1:
        gWorld->unk18 = kind;
        effect_spawn_at(0x2375, unit->baseX / 0x100, unit->baseY / 0x100, unit->baseH / 0x100, (struct Actor *)unit);
        set_slot_value(0x2C, -1);
        break;
    case 2:
        anim_bit1_chance((struct AnimObj *)unit->part, 200);
        effect_spawn_at(0x2396, unit->baseX / 0x100, unit->baseY / 0x100, unit->baseH / 0x100, (struct Actor *)unit);
        set_slot_value(0xA0, -1);
        break;
    default:
        partner_link_update((struct PartnerObj *)item, (struct PartnerObj *)unit, 0xFF);
        effect_spawn_at(0x2381, unit->baseX / 0x100, unit->baseY / 0x100, unit->baseH / 0x100, (struct Actor *)unit);
        obj_list_remove((struct SpriteObj *)item);
        break;
    }
    obj_release((struct PoolObj *)item);
    return -1;
}

/* Waiting to finish: once the object's index reaches 0, it plays action 0x29 (or 0x2A when select
 * is 0) and moves on to the pose state obj_pose_action_2b. */
void obj_index_wait_end(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        if (obj->select != 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0x29, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0x2A, 0, 0);
        }
        obj->state = obj_pose_action_2b;
    }
}

/* Once the pose's flag bit 8 is set, switches the wave object to action 0x27, sets its timer to 1 and
   hands over to obj_counter_next_target. */
void obj_pose_action_27(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x27, 0, 0);
        obj->timer = 1;
        obj->state = obj_counter_next_target;
    }
}

/*
 * Starts the object moving to its part's target at speed 0x180. Does nothing and returns the
 * link lookup's result when the object already has a link slot; otherwise returns 0 with the
 * object in its move action, switching to obj_idle_when_index_zero when the motion ends.
 */
u32 obj_lookup_part_move(struct WaveObj *obj)
{
    u8 *flags;
    u32 linkResult = lookup_link_slot(obj);

    if (linkResult != 0)
    {
        return linkResult;
    }
    sprite_set_action((struct SpriteObj *)obj, 0x20, 0, 0);
    obj->targetX = obj->part->targetX;
    obj->targetY = obj->part->targetY;
    obj->phase = obj->part->targetH;
    obj->motionSpeed = 0x180;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = linkResult;
    start_motion((struct MotionObj *)obj);
    obj->state = obj_idle_when_index_zero;
    return 0;
}

/* Clears slot 0x12B, links obj with the other wave object, spawns effect 0x2012 at obj's base
 * position (in tiles), then switches obj to obj_count_down_exit. */
u32 obj_notify_and_show(struct WaveObj *obj, struct WaveObj *other)
{
    set_slot_value(0x12B, -1);
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)other, 0xFF);
    effect_spawn_at(0x2012, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct Actor *)obj);
    obj->state = (void (*)(struct WaveObj *))obj_count_down_exit;
    return 0;
}

/*
 * When the wave object's index is 0, put its sprite into action 0 and clear its state
 * handler, so the object stops running the state it was in.
 */
void obj_idle_when_index_zero(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* When the object's index is 0, counts one more in its select field and moves it on to obj_setup_motion_slot. */
void obj_index_zero_count(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        obj->select++;
        obj->state = obj_setup_motion_slot;
    }
}

/* Starts the motion toward the object in world slot 6 or 7 (picked by the select bit): the target is
 * that object's link target, 0x2000 px to the right, at speed 0x180. Then plays sound 0x11C (the
 * current one) and waits in obj_index_action_1c. */
void obj_setup_motion_slot(struct WaveObj *obj)
{
    struct WaveObj *slotObj = (struct WaveObj *)gWorld->slots[HERO_SLOT_A + (obj->select & 1)];
    u8 *flags;

    obj->targetX = slotObj->link->targetX + 0x2000;
    obj->targetY = slotObj->link->targetY;
    obj->phase = obj->baseH;
    obj->motionSpeed = 0x180;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    set_slot_value(0x11C, -1);
    obj->state = obj_index_action_1c;
}

/* Once the pose has flag 8 set, picks at random which of world slots 6 and 7 (obj->select) this wave
 * object will go to: plays action 0x1B, clears gEffectFollower, sets the callbacks and hands over to
 * obj_setup_motion_slot. */
void obj_random_pick_start(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x1B, 0, 0);
        obj->select = mt19937_next() & 1;
        gEffectFollower = 0;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->cb60 = (void (*)(struct WaveObj *))obj_lookup_part_move;
        obj->state = obj_setup_motion_slot;
    }
}

/* Starts the wave object's move to its part's target, unless lookup_link_slot finds a link first
   (its result is returned then). Stops song 0x11C, sets the move speed to 0x280 and flags bit 0x20. */
u32 obj_lookup_part_setup(struct WaveObj *obj)
{
    u8 *flags;
    u32 result = lookup_link_slot(obj);

    if (result != 0)
    {
        return result;
    }
    sound_stop_song(0x11C);
    obj->targetX = obj->part->targetX;
    obj->targetY = obj->part->targetY;
    obj->phase = obj->part->targetH;
    obj->motionSpeed = 0x280;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = result;
    start_motion((struct MotionObj *)obj);
    obj->state = obj_index_action_18;
    return 0;
}

/* Handler setup for waiting at the target: clears the link to partner (mode 0xFF), takes obj off the
 * object list, puts it at its owner part's target x, plays action 8 and waits 2 frames in
 * obj_timer_end_idle. Returns 0. */
u32 obj_setup_wait_target(struct WaveObj *obj, struct WaveObj *partner)
{
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)partner, 0xFF);
    obj_list_remove((struct SpriteObj *)obj);
    obj->x = obj->owner->part->targetX;
    sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
    obj->timer = 2;
    obj->state = obj_timer_end_idle;
    return 0;
}

void obj_timer_end_idle(struct WaveObj *obj)
{
    /* Counts the timer down while the pose is active; at zero it plays sprite action
       0x15 and clears the state, so the object stops running its handler. */
    if (obj->pose->flags & 8)
    {
        obj->timer--;
        if (obj->timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0x15, 0, 0);
            obj->state = 0;
        }
    }
}

/* Only the wave object with index 0 starts action 0x18 (its wave animation), then moves its state on
 * to obj_pose_idle_b. Other indices do nothing. */
void obj_index_action_18(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x18, 0, 0);
        obj->state = obj_pose_idle_b;
    }
}


/* Moves the wave object along its fall: the fall speed (param4) grows by 0x1CC a frame and x and y
   follow it (x is in 1/256 px). Once x has gone 32 px past its start, song 0x11C stops, the object
   snaps to x 0x12C00 and its part's target y, and it goes back to actor_wave_steps. */
void obj_fall_to_ground(struct WaveObj *obj)
{
    s32 fallX;

    obj->param4 += 0x1CC;
    fallX = obj->counter - obj->param4;
    obj->x = fallX;
    obj->y = obj->param0 + (obj->targetY * obj->param4) / obj->targetX;
    if ((fallX / 0x100) <= -0x20)
    {
        sound_stop_song(0x11C);
        obj->x = 0x12C00;
        obj->y = obj->part->targetY;
        obj->state = actor_wave_steps;
    }
}

/* WavePose.flags bit: the current animation has finished. */
#define POSE_FLAG_ANIM_DONE 0x08

/* Queues the wave object's next step, obj_motion_start_23 (its motion start), and returns 1 (step done). */
u32 unknown_part_steps_08070fbc(struct WaveObj *obj)
{
    obj->state = obj_motion_start_23;
    return 1;
}

/* Step that starts a launch: if the counter is clear, sets it to 5, then moves the state on
 * to obj_launch_to_target. Returns 1. */
u32 obj_counter_init_5(struct WaveObj *obj)
{
    if (obj->counter == 0)
    {
        obj->counter = 5;
    }
    obj->state = (void (*)(struct WaveObj *))obj_launch_to_target;
    return 1;
}

/* Part step: hands the object over to obj_motion_start_15 and reports 1 (done). */
u32 unknown_part_steps_08070fe8(struct WaveObj *obj)
{
    obj->state = obj_motion_start_15;
    return 1;
}

/* For the wave object that is the first of its group (index 0): aims it at the owner's part (x
   offset 0x3000), sets its phase to its base height and its motion speed, marks it moving (flags
   bit 5) and starts the motion; its next state is obj_motion_start_prep. */
void obj_setup_part_motion(struct WaveObj *obj)
{
    u8 *flags;
    s32 index = obj->index;

    if (index == 0)
    {
        obj->targetX = obj->owner->part->targetX + 0x3000;
        obj->targetY = obj->owner->part->targetY;
        obj->phase = obj->baseH;
        obj->motionSpeed = 0x280;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        obj->state = obj_motion_start_prep;
    }
}

/* Lookup state: if no slot is taken, leaves the object list and starts the rightward wave
 * (obj_wave_right): stores the start cell (dx, dy) and the offsets from it to the target part,
 * advances the phase and switches state. Otherwise returns the lookup status unchanged. */
u32 obj_lookup_slot_start(struct WaveObj *obj)
{
    u32 slotStatus = lookup_slot(obj);

    if (slotStatus == 0)
    {
        obj_list_remove((struct SpriteObj *)obj);
        obj->dx = obj->x / 0x100;
        obj->dy = obj->y / 0x100;
        obj->param4 = obj->part->targetX - (obj->dx << 8);
        obj->select = obj->part->targetY - (obj->dy << 8);
        obj->phase += 0x3000;
        obj->state = (void (*)(struct WaveObj *))obj_wave_right;
        return 0;
    }
    return slotStatus;
}

/* Unlinks the wave from its owner (partner_link_update mode 0xFF), then moves it to obj_wave_left. */
u32 obj_link_owner_go(struct WaveObj *obj)
{
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    obj->state = (void (*)(struct WaveObj *))obj_wave_left;
    return 0;
}

/* Part step: hands the wave to obj_action5_notify46 (action 5 and sound 0x46) and reports the step done (1). */
u32 unknown_part_steps_080710e8(struct WaveObj *obj)
{
    obj->state = obj_action5_notify46;
    return 1;
}

/* Start step of a wave object: the counter is 0 when its owner's part has no slot (slot -1), 1 when
   it has one. Then the phase is set to 0x300 and the object moves on to obj_gravity_bounce.
   Returns 1. */
u32 obj_slot_check_start(struct WaveObj *obj)
{
    s16 slot = obj->owner->part->slot;

    if (slot == -1)
    {
        obj->counter = 0;
    }
    else
    {
        obj->counter = 1;
    }
    obj->phase = 0x300;
    obj->state = obj_gravity_bounce;
    return 1;
}

/* Counts the wave object's timer down one frame. When it runs out, the object moves on to
 * obj_table_step to take the next step of the attack sequence. */
void obj_timer_then_table_step(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->state = obj_table_step;
    }
}

// Counts the wave object's timer down; when it runs out, the object moves on to obj_spawn_child_seq.
void obj_timer_to_f870(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj->state = (void (*)(struct WaveObj *))obj_spawn_child_seq;
    }
}

/* Moves the attack sequence on by one step (gUnk_03000E7D). Past step 3, or at the 0xFF end of the current
 * gStepSequenceTable row (gUnk_03000E7C, 6 bytes a row), the wave is sent off with action 8 and goes idle;
 * otherwise the next entry is loaded. */
void obj_table_step(struct WaveObj *obj)
{
    void (*next)(struct WaveObj *);

    gUnk_03000E7D++;
    if (gUnk_03000E7D > 3 || gStepSequenceTable[gUnk_03000E7C * 6 + gUnk_03000E7D] == 0xFF)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        next = 0;
    }
    else
    {
        next = obj_load_table_entry;
    }
    obj->state = next;
}

/* Loads the current step of the wave sequence into obj: gStepSequenceTable[row gUnk_03000E7C,
   step gUnk_03000E7D] plus 1 becomes its counter, the object goes to obj_spawn_child_seq, and
   set_slot_value clears slot 0xD5 to -1. */
void obj_load_table_entry(struct WaveObj *obj)
{
    obj->param4 = 0;
    obj->select = 0;
    obj->counter = gStepSequenceTable[gUnk_03000E7D + gUnk_03000E7C * 6] + 1;
    obj->state = (void (*)(struct WaveObj *))obj_spawn_child_seq;
    set_slot_value(0xD5, -1);
}

/* Counts the object's timer down. When it runs out, releases the linked object and steps through
 * gStepSequenceTable (row gUnk_03000E7C, 6 bytes a row, step gUnk_03000E7D): the next step's entry spawns
 * a child, while the end of the row (step past 3, or an 0xFF entry) restarts the step and loads the next table entry. */
void obj_timer_table_next(struct WaveObj *obj)
{
    void (*nextState)(struct WaveObj *);

    obj->timer--;
    if (obj->timer <= 0)
    {
        obj_release((struct PoolObj *)obj->link);
        gUnk_03000E7D++;
        if (gUnk_03000E7D > 3 || gStepSequenceTable[gUnk_03000E7C * 6 + gUnk_03000E7D] == 0xFF)
        {
            gUnk_03000E7D = 0;
            nextState = obj_load_table_entry;
        }
        else
        {
            nextState = (void (*)(struct WaveObj *))obj_spawn_child_from_table;
        }
        obj->state = nextState;
    }
}

/* Once the pose's animation has played out (pose flag 8), plays action 5 and goes on to
 * obj_pose_action_6_finish. */
void obj_pose_action_5(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = obj_pose_action_6_finish;
    }
}

/* Counts the object's timer down one frame; when it runs out, the object is released (obj_release). */
void obj_timer_finish(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the pose's animation has finished (POSE_FLAG_ANIM_DONE), goes back to action 0 and clears the state. */
void obj_pose_idle(struct WaveObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Starts a wave's attack sequence: the object's counter picks the row of gStepSequenceTable
   (gUnk_03000E7C, 6 bytes a row), the step (gUnk_03000E7D) goes back to the first entry, and the object
   moves to obj_spawn_child_from_table. Returns 1 (done). */
u32 actor_wave_sequence_step(struct WaveObj *obj)
{
    gUnk_03000E7C = obj->counter;
    gUnk_03000E7D = 0;
    obj->state = (void (*)(struct WaveObj *))obj_spawn_child_from_table;
    return 1;
}

/* param0 is 1 when the owner's part has a sound slot, 0 when its slot is -1 (none). Then the object
 * moves on to obj_motion_start_2. Returns 1 (done). */
u32 obj_slot_check_b(struct WaveObj *obj)
{
    s16 slot = obj->owner->part->slot;

    if (slot == -1)
    {
        obj->param0 = 0;
    }
    else
    {
        obj->param0 = 1;
    }
    obj->state = obj_motion_start_2;
    return 1;
}

/* Give a wave object its random starting offsets: while counter and param0 are both still zero,
   each is set to 0x60 + 16 * (random 0-3). Both are then shifted into 8.8 fixed point, the object
   moves on to obj_action5_next, and the call returns 1 (done). */
u32 obj_random_offsets(struct WaveObj *obj)
{
    if (obj->counter == 0 && obj->param0 == 0)
    {
        obj->counter = ((mt19937_next() & 3) << 4) + 0x60;
        obj->param0 = ((mt19937_next() & 3) << 4) + 0x60;
    }
    obj->counter <<= 8;
    obj->param0 <<= 8;
    obj->state = obj_action5_next;
    return 1;
}

/* Pose action 0x2B: once the pose's flag 8 is set, play sprite action 0x2B, spawn effect 0x201C at
 * the object's base position, and switch the object to its idle state. */
void obj_pose_action_2b(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x2B, 0, 0);
        effect_spawn_at(0x201C, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct Actor *)obj);
        obj->state = obj_pose_idle_c;
    }
}

/* First step of a move: plays action 0x23, aims the object at x = 0x8C << 9 on its base row, sets the
 * motion speed to 0x199 and the motion flag (0x20), starts the motion and hands over to obj_motion_start_24. */
void obj_motion_start_23(struct WaveObj *obj)
{
    u8 *flags;
    sprite_set_action((struct SpriteObj *)obj, 0x23, 0, 0);
    obj->targetX = 0x8C << 9;
    obj->targetY = obj->baseY;
    obj->phase = obj->baseH;
    obj->motionSpeed = 0x199;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->state = obj_motion_start_24;
    set_slot_value(0x11C, -1);
}

/* Waiting state of a wave object at index 0 of its group: stops song 0x11C, plays action 0x1C, and
 * then waits in begin_anim_1d_when_active. Other objects in the group do nothing. */
void obj_index_action_1c(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x11C);
        sprite_set_action((struct SpriteObj *)obj, 0x1C, 0, 0);
        obj->state = begin_anim_1d_when_active;
    }
}

/* Once the pose's animation has finished (POSE_FLAG_ANIM_DONE), plays sprite action 0 and clears the
   object's state to 0 (no state). */
void obj_pose_idle_b(struct WaveObj *obj)
{
    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Clears the object's state, so it has no step to run (it sits idle). */
void actor_wave_steps(struct WaveObj *obj)
{
    obj->state = 0;
}

/* Starts motion 15: sprite action 0x15, moves towards (0xF0 << 7, 0xD0 << 7) at speed 0x100 from
   the object's base height, flags the motion (0x20), starts it, waits for idle to start anim 16,
   and clears slot 0x11C. */
void obj_motion_start_15(struct WaveObj *obj)
{
    u8 *flags;
    sprite_set_action((struct SpriteObj *)obj, 0x15, 0, 0);
    obj->targetX = 0xF0 << 7;
    obj->targetY = 0xD0 << 7;
    obj->phase = obj->baseH;
    obj->motionSpeed = 0x100;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->state = start_anim_16_when_idle;
    set_slot_value(0x11C, -1);
}

/* Motion setup for a wave object with index 0: it joins the default object list, takes the
   arm callbacks, aims at the owner part's Y with a fixed X of -0x2000, starts a motion at speed
   0x280 and then waits in release_part_when_idle until the part is free. */
void obj_motion_start_prep(struct WaveObj *obj)
{
    s32 index = obj->index;
    u8 *flags;

    if (index == 0)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->cb58 = (void (*)(struct WaveObj *))arm_wait;
        obj->cb5C = (void (*)(struct WaveObj *))query_or_arm_wait;
        obj->targetX = 0xFFFFE000;
        obj->targetY = obj->owner->part->targetY;
        obj->phase = obj->baseH;
        obj->motionSpeed = 0x280;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        obj->state = release_part_when_idle;
    }
}

/* Plays action 5 and triggers sound 0x46 (set_slot_value with -1), then waits in place_sprite_at_base. */
void obj_action5_notify46(struct WaveObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
    set_slot_value(0x46, -1);
    obj->state = place_sprite_at_base;
}

/* One frame of a bouncing drop: the height h moves up by the vertical speed phase, and gravity
 * (0x80 a frame) lowers that speed. On landing (h <= 0) the bounce counter goes down: when no
 * bounces are left the speed is set to 0x300 for the last rise, otherwise the state moves on to
 * obj_start_wave_left. */
void obj_gravity_bounce(struct WaveObj *obj)
{
    obj->h += obj->phase;
    obj->phase -= 0x80;
    if (obj->h <= 0)
    {
        obj->h = 0;
        obj->counter--;
        if (obj->counter == 0)
        {
            obj->phase = 0x300;
        }
        else
        {
            obj->state = (void (*)(struct WaveObj *))obj_start_wave_left;
        }
    }
}

// State: once the pose's done flag (0x8) is set, plays action 6 and effect 0x2061 at the object's
// base point, runs partner_link_update (mode 0xFF) and refreshes the owner's pose sprite, then
// hands the owner to wait_for_index and the object to anim7_then_idle.
void obj_pose_action_6_finish(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        set_slot_value(0x85, -1);
        effect_spawn_at(0x2061, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct Actor *)obj);
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
        sprite_entry_update((struct SpriteEnt *)obj->owner->pose);
        obj->owner->state = (void (*)(struct WaveObj *))wait_for_index;
        obj->state = anim7_then_idle;
    }
}

/* Plays action 2, moves the object 0x5000 right of its owner's part target (the same height) at
 * speed 0x180 from 0, sets flags bit 0x20, plays slot 0x11B and moves on to arm_slot_then_anim3. */
void obj_motion_start_2(struct WaveObj *obj)
{
    u8 *flags;

    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->targetX = obj->owner->part->targetX + 0x5000;
    obj->targetY = obj->owner->part->targetY;
    obj->phase = obj->baseH;
    obj->motionSpeed = 0x180;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    set_slot_value(0x11B, -1);
    obj->state = arm_slot_then_anim3;
}

/* Plays sprite action 5 on the object and moves it to obj_spawn_child_arc, which throws its child. */
void obj_action5_next(struct WaveObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
    obj->state = (void (*)(struct WaveObj *))obj_spawn_child_arc;
}

/* Once the pose's flag 8 is set, plays sprite action 0 and clears the state so the object stops acting. */
void obj_pose_idle_c(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* For wave object 0 only: plays action 0x24 and starts its motion toward the fixed target
   (0xA800, 0x6800) at speed 0x199, then waits in anim25_when_idle. */
void obj_motion_start_24(struct WaveObj *obj)
{
    s32 index = obj->index;
    u8 *flags;

    if (index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x24, 0, 0);
        obj->targetX = 0xA800;
        obj->targetY = 0x6800;
        obj->phase = obj->baseH;
        obj->motionSpeed = 0x199;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        obj->state = anim25_when_idle;
    }
}

/* Once the object's pose has flag 0x8 set, starts sprite action 0x1D, sets a 5-frame timer and moves the
 * object to wave_obj_timer_spawn_effect. Does nothing while the flag is clear. */
void begin_anim_1d_when_active(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x1D, 0, 0);
        obj->timer = 5;
        obj->state = (void (*)(struct WaveObj *))wave_obj_timer_spawn_effect;
    }
}

/* State step for the wave object at index 0 of its group: stops song 0x11C, plays action 0x16, waits
 * 4 frames (timer) and then moves on to obj_timer_release. Other objects leave their state alone. */
void start_anim_16_when_idle(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x11C);
        sprite_set_action((struct SpriteObj *)obj, 0x16, 0, 0);
        obj->timer = 4;
        obj->state = (void (*)(struct WaveObj *))obj_timer_release;
    }
}

/* Checks the object's contact. If there is one, returns it. Otherwise stops song 0xA7, starts action 4
 * and moves the object into wait_slot_then_place, arms slot 0x55 and returns 0. */
u32 query_or_arm_wait(struct WaveObj *obj)
{
    u32 contact = query_contact(obj);

    if (contact != 0)
    {
        return contact;
    }
    sound_stop_song(0xA7);
    sprite_set_action((struct SpriteObj *)obj, 4, 0x40E7, 0);
    obj->index = contact;
    obj->state = wait_slot_then_place;
    set_slot_value(0x55, -1);
    return 0;
}

u32 arm_wait(struct WaveObj *obj)
{
    /* Stops song 0xA7, starts sprite action 4, clears the index and moves the
       object into wait_slot_then_place, arming sound 0x55 on the way. Returns 0. */
    sound_stop_song(0xA7);
    sprite_set_action((struct SpriteObj *)obj, 4, 0x40E7, 0);
    obj->index = 0;
    obj->state = wait_slot_then_place;
    set_slot_value(0x55, -1);
    return 0;
}

/* Once the wave object's index is 0, stops song 0xA7, takes the object off the active list and releases its part. */
void release_part_when_idle(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0xA7);
        obj_list_remove((struct SpriteObj *)obj);
        release_object((struct SpriteEntry *)obj->part);
        task_list_remove((struct RingNode *)obj->part);
    }
}

/* Puts the object's sprite down at its base: spawns effect 0x209E there, sets sprite action 2, starts the counter at 0x300 and param0 at 0x33, then hands over to obj_land_random_target. */
void place_sprite_at_base(struct WaveObj *obj)
{
    effect_spawn_at(0x209E, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct Actor *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0x40E7, 0);
    obj->counter = 0x300;
    obj->param0 = 0x33;
    obj->state = (void (*)(struct WaveObj *))obj_land_random_target;
}

/* Once obj's current animation is over (pose flag 8), plays action 7, goes back to wait_for_index and
 * clears the owner's state. */
void anim7_then_idle(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = (void (*)(struct WaveObj *))wait_for_index;
        obj->owner->state = 0;
    }
}

/* For the first wave object (index 0): stops song 0x11B, sets slot 0xD2, plays animation 3, sets
   timer and counter to 10, adds the object to the default list, installs finish_owner_pose and
   obj_cb_link_or_wait as its callbacks and goes on to obj_countdown_place_and_setup. */
void arm_slot_then_anim3(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x11B);
        set_slot_value(0xD2, -1);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->timer = 10;
        obj->counter = 10;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->cb58 = (void (*)(struct WaveObj *))finish_owner_pose;
        obj->cb60 = (void (*)(struct WaveObj *))obj_cb_link_or_wait;
        obj->state = (void (*)(struct WaveObj *))obj_countdown_place_and_setup;
    }
}

/* Idle state of a wave object: once its slot is free (index 0), stops its song 0x11C, sets phase 0x14,
   plays action 0x25 and goes on to random_launch_step. */
void anim25_when_idle(struct WaveObj *obj)
{
    if (obj->index == 0)
    {
        sound_stop_song(0x11C);
        obj->phase = 0x14;
        sprite_set_action((struct SpriteObj *)obj, 0x25, 0, 0);
        obj->state = (void (*)(struct WaveObj *))random_launch_step;
    }
}

/* Waits until the pose's flag 8 is set (the slot is ready), then spawns the placing effect at the object's base
   position, links it to its owner and sets a 5-frame timer before the part is released. */
void wait_slot_then_place(struct WaveObj *obj)
{
    if (obj->pose->flags & 8)
    {
        effect_spawn_at(0x207A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct Actor *)obj);
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
        obj->timer = 5;
        obj->state = timer_then_release_part;
    }
}

/* Callback for a wave object that waits for its link slot: while lookup_link_slot finds none, it stops
   song 0xD2, plays animation 1 and sets its target X to 0x3C, then moves itself to timer_then_anim7 and
   its owner to wait_for_index. Returns the slot otherwise. */
u32 obj_cb_link_or_wait(struct WaveObj *obj, struct Actor *b)
{
    u32 slot = lookup_link_slot(obj, b);

    if (slot == 0)
    {
        sound_stop_song(0xD2);
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->targetX = 0x3C;
        obj->state = timer_then_anim7;
        obj->owner->state = (void (*)(struct WaveObj *))wait_for_index;
        return 0;
    }
    return slot;
}

/* Ends the owner's pose: stops song 0xD2, runs the owner's cb68 hook if it has one, makes the owner
 * idle, detaches the owner's pose from the active list, and sends this object on to its countdown state. */
u32 finish_owner_pose(struct WaveObj *obj)
{
    sound_stop_song(0xD2);
    if (obj->owner->cb68 != 0)
    {
        obj->owner->cb68(obj->owner);
    }
    obj->owner->state = actor_speed_move_idle;
    obj_detach_active(obj->owner->pose);
    obj->state = (void (*)(struct WaveObj *))obj_countdown_place_and_setup;
    return 0;
}

/* Counts the wave object's timer down one frame. When it runs out, plays animation 7 and waits for its index. */
void timer_then_anim7(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = (void (*)(struct WaveObj *))wait_for_index;
    }
}

/* Idle state for the owner's actor: does nothing, the owner waits for its pose to be released. */
void actor_speed_move_idle(struct WaveObj *obj)
{
}

/* Counts the timer down one frame. When it runs out, releases the wave's part object and removes it
 * from the task list. */
void timer_then_release_part(struct WaveObj *obj)
{
    obj->timer--;
    if (obj->timer <= 0)
    {
        release_object((struct SpriteEntry *)obj->part);
        task_list_remove((struct RingNode *)obj->part);
    }
}
