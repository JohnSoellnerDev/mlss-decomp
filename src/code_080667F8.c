#include "global.h"
#include "struct/actor.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/actor_world.h"
#include "struct/actor_flags77.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/arc_flight.h"
#include "actor/glide.h"
#include "actor/parts.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"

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
    s16 unkF6;
    u8 filler3[0x11E - 0xF8];
    u16 unk11E;
};

/* The sprite node an object draws with (sprite_node_take). */
struct ActorNode
{
    struct ActorNode *next;
    struct Sprite *pose;
    void **link;
};



// ActorObj.flags: targetX/targetY/targetH are absolute, not relative to the position
// (read and cleared by start_motion).
#define ACTOR_FLAG_ABS_TARGET 0x20

/* ActorObj.dir (+0x78) as bits. */
struct ActorFlags78
{
    u8 low5 : 5;
    u8 kind : 3;
};

/* gWorld's two heroes; each hero's ActorObj starts at +8. */
struct ActorHeroWorld
{
    u8 filler0[0x70];
    u8 *heroA;
    u8 *heroB;
};

extern struct ActorHeroWorld *gWorld;
extern s32 gArcSpanX[];
extern s32 gArcSpanY[];


/* Spawns the trailing pair for an object whose pose has flag 8: a child (sprite 0x4092, or 0x4093
 * when param9C is set) that is linked into the owner's chain, and a tail (0x4094) that follows the
 * child through a chain of five sprite nodes. The object then hands over to obj_owner_slot_action. */
void obj_spawn_pair_child(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *tail;
    struct ActorNode *node;
    void **chainLink;
    void **nextLink;
    s32 i;

    if (!(obj->sprite->flags.byte & 8))
        return;
    if (obj->param9C == 0)
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
    else
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
    if (obj->param9C == 0)
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4092, obj->baseX / 0x100 - 0xF, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 0x13, ((u32)obj->sprite->mirror << 25) >> 31, 1);
    else
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4093, obj->baseX / 0x100 - 0xF, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 0x13, ((u32)obj->sprite->mirror << 25) >> 31, 1);
    if (obj->paramA0 == 1)
        obj->child->child = child;
    else
        obj->child = child;
    ((struct ActorFlags78 *)&child->flags78)->kind = 1;
    ((struct ActorFlags77 *)child)->bit6_2 = ((struct ActorFlags77 *)obj)->bit6_2;
    ((struct ActorFlags77 *)child)->bit5_2 = ((struct ActorFlags77 *)obj)->bit5_2;
    child->handler68 = (void (*)(struct Actor *))on_arrive;
    child->anim = (const u8 *)(s32)obj->anim;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
    child->handler5C = (s32 (*)(struct Actor *, s32, s32))obj_query_contact_action1;
    child->drawGroup = obj->drawGroup;
    child->state = obj_motion_init_600;

    tail = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4094, obj->baseX / 0x100 - 9, obj->baseY / 0x100 + 2,
                     obj->baseZ / 0x100 + 0x10, ((u32)obj->sprite->mirror << 25) >> 31, 1);
    child->child = tail;
    ((struct ActorFlags78 *)&tail->flags78)->kind = 0;
    ((struct ActorFlags77 *)tail)->bit6_2 = ((struct ActorFlags77 *)obj)->bit6_2;
    ((struct ActorFlags77 *)tail)->bit5_2 = ((struct ActorFlags77 *)obj)->bit5_2;
    tail->handler68 = (void (*)(struct Actor *))on_arrive;
    tail->anim = (const u8 *)(s32)obj->anim;
    tail->owner = child;
    tail->drawGroup = obj->drawGroup;
    tail->state = obj_fan_out_children;
    chainLink = (void **)&tail->nodes;
    node = (struct ActorNode *)sprite_node_take();
    tail->node = (struct SpriteNode *)node;
    node->pose = tail->sprite;
    node->link = chainLink;
    for (i = 0; i < 5; i++)
    {
        nextLink = (void **)sprite_node_alloc(tail->posX, tail->posY, tail->posZ);
        *chainLink = nextLink;
        chainLink = nextLink;
    }
    *chainLink = 0;
    tail->dx = tail->baseX / 0x100;
    tail->dy = tail->baseY / 0x100;
    tail->dh = tail->baseZ / 0x100;
    tail->targetX = child->baseX;
    tail->targetY = child->baseY;
    tail->targetZ = child->baseZ;
    obj->state = obj_owner_slot_action;
    if (obj->paramA0 == 0)
        set_slot_value(0x12B, -1);
    else
        set_slot_value(0x12B, -1);
}

/* Remembers the start point (dx, dy, dh, in px) and moves obj at speed 0x600 to its owner's part,
 * 2 units further in Y and 16 px (0x1000, 24.8) higher, as an absolute target. The child is put on
 * obj, and obj_track_child_timer keeps it there until obj arrives. */
void obj_motion_init_600(struct Actor *obj)
{
    u8 *flags;

    obj->dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->dh = obj->baseZ / 0x100;
    obj->targetX = obj->owner->part->targetX;
    obj->targetY = obj->owner->part->targetY + 2;
    obj->targetZ = obj->owner->part->targetH + 0x1000;
    flags = &obj->flags;
    *flags |= ACTOR_FLAG_ABS_TARGET;
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posZ);
    obj->state = obj_track_child_timer;
}

/* Keeps the child on obj while the timer runs down. When it expires, hands obj's link to the
 * part's object (with on_arrive as its arrival handler). If the part's unkF6 is 0, that object
 * stops and obj and its child are released; otherwise obj moves back to its start point
 * (dx, dy, dh) at speed 0x600 and obj_track_child_then_finish releases them on arrival. */
void obj_child_timer_finish(struct Actor *obj)
{
    struct Actor *partObj;
    u8 *flags;

    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posZ);
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        partObj = (struct Actor *)((u8 *)obj->part + 8);
        partObj->handler68 = (void (*)(struct Actor *))on_arrive;
        partObj->anim = (const u8 *)(s32)obj->anim;
        obj->anim = 0;
        if (partObj->part->unkF6 == 0)
        {
            obj_stop((struct Actor *)partObj);
            obj_release((struct PoolObj *)obj->child);
            obj_release((struct PoolObj *)obj);
        }
        else
        {
            obj->targetX = obj->dx << 8;
            obj->targetY = obj->dy << 8;
            obj->targetZ = obj->dh << 8;
            flags = &obj->flags;
            *flags |= ACTOR_FLAG_ABS_TARGET;
            obj->motionSpeed = 0x600;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
            obj->state = obj_track_child_then_finish;
        }
    }
}

/* Spreads the chain of objects linked through chainNext (this object first) evenly along the line
 * from the start point (dx, dy, dh, in pixels) towards the target point 16 px right of
 * (targetX, targetY, targetH): the n-th link is put n/6 of the way there. The target is also
 * turned into screen coordinates (offset_three_words_camera), but that result goes unused. */
void obj_fan_out_children(struct Actor *obj)
{
    s32 endX;
    s32 endY;
    s32 endH;
    s32 screenX;
    s32 screenY;
    s32 screenH;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 spanX;
    s32 spanY;
    s32 spanH;
    s32 sumX;
    s32 sumY;
    s32 sumH;
    s32 *link;
    s32 t;

    endX = obj->targetX + 0x1000;
    endY = obj->targetY;
    endH = obj->targetZ;
    t = endX;
    if (endX < 0)
    {
        t = obj->targetX + 0x10FF;
    }
    screenX = t >> 8;
    t = endY;
    if (endY < 0)
    {
        t += 0xFF;
    }
    screenY = t >> 8;
    t = endH;
    if (endH < 0)
    {
        t += 0xFF;
    }
    screenH = t >> 8;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);

    startX = obj->dx << 8;
    startY = obj->dy << 8;
    startH = obj->dh << 8;
    spanX = endX - startX;
    spanY = endY - startY;
    spanH = endH - startH;

    /* link[0] is chainNext, link[1-3] the link's posX, posY, posH */
    link = (s32 *)&obj->nodes;
    if (link != NULL)
    {
        sumH = spanH;
        sumY = spanY;
        sumX = spanX;
        do
        {
            s32 x = sumX / 6 + startX;
            s32 y = sumY / 6 + startY;
            s32 h = sumH / 6 + startH;
            link[1] = x;
            link[2] = y;
            link[3] = h;
            link = (s32 *)*link;
            sumH += spanH;
            sumY += spanY;
            sumX += spanX;
        } while (link != NULL);
    }
}

/* Contact handler for kind 3: if query_contact refuses, pass its result on. Otherwise resolve the contact
 * on owner, play action 1, and start the 8-tick timer that ends in obj_child_timer_finish. */
s32 obj_query_contact_action1(struct Actor *obj, struct Actor *owner, s32 kind)
{
    s32 result = query_contact(obj, owner, kind);
    if (result != 0)
    {
        return result;
    }
    resolve_contact_action((struct PartnerObj *)owner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posZ / 0x100,
                           owner->part->slot != -1 ? 0x13 : 0x12);
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->timer = 8;
    obj->state = obj_child_timer_finish;
    return 0;
}

/* Stores the object's movement target position: x, y and height. */
void obj_set_target_xyh(struct Actor *obj, s32 x, s32 y, s32 h)
{
    obj->targetX = x;
    obj->targetY = y;
    obj->targetZ = h;
}

/* Moves the child object to this object's position each frame; once the index reaches 0, releases both the child and this object. */
void obj_track_child_then_finish(struct Actor *obj)
{
    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posZ);
    if (obj->motionLeft == 0)
    {
        obj_release((struct PoolObj *)obj->child);
        obj_release((struct PoolObj *)obj);
    }
}

/* Keeps obj's child on obj while obj moves. Once obj's index is 0 (it has arrived), starts the 0x1E-tick
 * timer that ends in obj_child_timer_finish. */
void obj_track_child_timer(struct Actor *obj)
{
    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posZ);
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        obj->state = obj_child_timer_finish;
    }
}

/* Looks for the object's child in its slot: the grandchild when paramA0 is 1, else the child. Once that is
 * gone, frees slot 0x114 and plays action 8 (variant 0) or 0xC, then moves on to obj_active_motion_14c_b. */
void obj_owner_slot_action(struct Actor *obj)
{
    struct Actor *target;

    if (obj->paramA0 == 1)
    {
        target = obj->child->child;
    }
    else
    {
        target = obj->child;
    }
    if (target == NULL)
    {
        set_slot_value(0x114, -1);
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        }
        obj->state = obj_active_motion_14c_b;
    }
}

/* Action for the object at index 0 (the one that waits on the slots): picks song 0x129 or 0x12A and sprite
 * action 5 or 9 by paramA0 and param9C, sets the slot value for paramA0 to -1, then moves the object on to
 * obj_active_action_6_or_a. Other objects are left alone. */
void obj_wait_slots_action(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->paramA0 == 0)
        {
            sound_stop_song(0x129);
        }
        else
        {
            sound_stop_song(0x12A);
        }
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        }
        obj->state = obj_active_action_6_or_a;
        if (obj->paramA0 == 0)
        {
            set_slot_value(0x123, -1);
        }
        else
        {
            set_slot_value(0x124, -1);
        }
    }
}

/* Sets paramA0 to 1, records in param9C whether the owner's part has a slot (slot != -1), and moves
   the object to obj_idle_check_motion. */
s32 obj_check_owner_slot_a0_1(struct Actor *obj)
{
    obj->paramA0 = 1;
    if (obj->owner->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_idle_check_motion;
    return 1;
}

/* Idle start for an object that follows its owner's part: paramA0 is cleared, and param9C is 0 when
   the owner's part has no slot (slot -1) and 1 when it has one. Then the object moves to
   obj_idle_check_motion. Returns 1. */
s32 obj_check_owner_slot_a0_0(struct Actor *obj)
{
    obj->paramA0 = 0;
    if (obj->owner->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_idle_check_motion;
    return 1;
}

/* Sets the object's hook (handler54) to obj_spawn_effect_child, which runs on the next step and
   spawns the linked effect child. */
void part_hook_next(struct Actor *obj)
{
    obj->handler54 = obj_spawn_effect_child;
}

/* Once the actor's pose has flag 8 set, it switches to sprite action 0xD and starts a motion at
   speed 0x14C to its base point (dx, dy in pixels, target height baseH; flags 0x20 set), then
   waits idle. */
void obj_active_motion_14c_b(struct Actor *obj)
{
    u8 *flags;
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->targetX = obj->dx << 8;
        obj->targetY = obj->dy << 8;
        obj->targetZ = obj->baseZ;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x14C;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = obj_index_wait_idle_action0;
    }
}

/* While the object's pose has flag 8, plays action 6 (or action 0xA when param9C is set, the other side)
   and moves the object on to obj_spawn_pair_child. */
void obj_active_action_6_or_a(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        }
        obj->state = obj_spawn_pair_child;
    }
}

/* Once no state is busy, starts the idle action (2) and sets the motion speed dx and dy to the
 * base position in whole pixels. If paramA0 is set, param9C flips between 0 and 1 on each start. */
void obj_idle_check_motion(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        if (obj->paramA0 != 0)
        {
            obj->param9C = (obj->param9C + 1) & 1;
        }
        obj->state = obj_active_motion_14c;
    }
}

/* Spawns the linked child 0x4095 of obj, sets bits 0 and 3 of its flags and gives it obj's byte75 minus 2,
   then sets obj's sprite action to 0 and clears its state. */
void obj_spawn_effect_child(struct Actor *obj)
{
    struct Actor *child = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0x4095, (struct PoolObj *)0);
    u8 *childFlags;
    s32 flags;
    s32 count;
    childFlags = &child->flags;
    flags = *childFlags;
    flags |= 1;
    flags |= 8;
    *childFlags = flags;
    count = obj->drawDepth;
    child->drawDepth = count - 2;
    sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
    obj->state = 0;
}

/* Chain step: when the object's index is 0, plays animation action 0 and moves to wait_for_index. */
void obj_index_wait_idle_action0(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))wait_for_index;
    }
}
