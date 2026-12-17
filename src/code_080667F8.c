#include "global.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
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
    struct ActorPose *pose;
    void **link;
};

struct ActorObj
{
    u8 filler0[0x04];
    struct ActorNode *node;
    struct ActorPose *pose;
    /* the next object's chainNext field (a chain linked through +0xC), NULL at the end; each
       link's posX/posY/posH follow it (obj_fan_out_children walks it as s32 words) */
    void *chainNext;
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x28 - 0x1C];
    struct ActorPart *part;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActorObj *);
    u8 filler50[0x54 - 0x50];
    void (*handler54)(struct ActorObj *);
    s32 (*handler58)(struct ActorObj *, u32);
    s32 (*handler5C)(struct ActorObj *, s32, s32);
    s32 (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    s32 link;
    u8 filler70[0x74 - 0x70];
    u8 byte74;
    u8 byte75;
    u8 filler76;
    u8 mode;
    u8 dir;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x9C - 0x90];
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 paramA8;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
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

extern u32 gUnk_03000E3C;

/* Spawns the trailing pair for an object whose pose has flag 8: a child (sprite 0x4092, or 0x4093
 * when param9C is set) that is linked into the owner's chain, and a tail (0x4094) that follows the
 * child through a chain of five sprite nodes. The object then hands over to obj_owner_slot_action. */
void obj_spawn_pair_child(struct ActorObj *obj)
{
    struct ActorObj *child;
    struct ActorObj *tail;
    struct ActorNode *node;
    void **chainLink;
    void **nextLink;
    s32 i;

    if (!(obj->pose->flags & 8))
        return;
    if (obj->param9C == 0)
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
    else
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
    if (obj->param9C == 0)
        child = (struct ActorObj *)obj_spawn((struct PoolObj *)obj->part, 0x4092, obj->baseX / 0x100 - 0xF, obj->baseY / 0x100 + 2,
                          obj->baseH / 0x100 + 0x13, ((u32)obj->pose->unk11 << 25) >> 31, 1);
    else
        child = (struct ActorObj *)obj_spawn((struct PoolObj *)obj->part, 0x4093, obj->baseX / 0x100 - 0xF, obj->baseY / 0x100 + 2,
                          obj->baseH / 0x100 + 0x13, ((u32)obj->pose->unk11 << 25) >> 31, 1);
    if (obj->paramA0 == 1)
        obj->child->child = child;
    else
        obj->child = child;
    ((struct ActorFlags78 *)&child->dir)->kind = 1;
    ((struct ActorFlags77 *)child)->bit6_2 = ((struct ActorFlags77 *)obj)->bit6_2;
    ((struct ActorFlags77 *)child)->bit5_2 = ((struct ActorFlags77 *)obj)->bit5_2;
    child->handler68 = (void (*)(struct ActorObj *))on_arrive;
    child->link = obj->link;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
    child->handler5C = (s32 (*)(struct ActorObj *, s32, s32))obj_query_contact_action1;
    child->byte74 = obj->byte74;
    child->state = obj_motion_init_600;

    tail = (struct ActorObj *)obj_spawn((struct PoolObj *)obj->part, 0x4094, obj->baseX / 0x100 - 9, obj->baseY / 0x100 + 2,
                     obj->baseH / 0x100 + 0x10, ((u32)obj->pose->unk11 << 25) >> 31, 1);
    child->child = tail;
    ((struct ActorFlags78 *)&tail->dir)->kind = 0;
    ((struct ActorFlags77 *)tail)->bit6_2 = ((struct ActorFlags77 *)obj)->bit6_2;
    ((struct ActorFlags77 *)tail)->bit5_2 = ((struct ActorFlags77 *)obj)->bit5_2;
    tail->handler68 = (void (*)(struct ActorObj *))on_arrive;
    tail->link = obj->link;
    tail->owner = child;
    tail->byte74 = obj->byte74;
    tail->state = obj_fan_out_children;
    chainLink = &tail->chainNext;
    node = (struct ActorNode *)sprite_node_take();
    tail->node = node;
    node->pose = tail->pose;
    node->link = chainLink;
    for (i = 0; i < 5; i++)
    {
        nextLink = (void **)sprite_node_alloc(tail->posX, tail->posY, tail->posH);
        *chainLink = nextLink;
        chainLink = nextLink;
    }
    *chainLink = 0;
    tail->dx = tail->baseX / 0x100;
    tail->dy = tail->baseY / 0x100;
    tail->dh = tail->baseH / 0x100;
    tail->targetX = child->baseX;
    tail->targetY = child->baseY;
    tail->targetH = child->baseH;
    obj->state = obj_owner_slot_action;
    if (obj->paramA0 == 0)
        set_slot_value(0x12B, -1);
    else
        set_slot_value(0x12B, -1);
}

/* Remembers the start point (dx, dy, dh, in px) and moves obj at speed 0x600 to its owner's part,
 * 2 units further in Y and 16 px (0x1000, 24.8) higher, as an absolute target. The child is put on
 * obj, and obj_track_child_timer keeps it there until obj arrives. */
void obj_motion_init_600(struct ActorObj *obj)
{
    u8 *flags;

    obj->dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->dh = obj->baseH / 0x100;
    obj->targetX = obj->owner->part->targetX;
    obj->targetY = obj->owner->part->targetY + 2;
    obj->targetH = obj->owner->part->targetH + 0x1000;
    flags = &obj->flags;
    *flags |= ACTOR_FLAG_ABS_TARGET;
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posH);
    obj->state = obj_track_child_timer;
}

/* Keeps the child on obj while the timer runs down. When it expires, hands obj's link to the
 * part's object (with on_arrive as its arrival handler). If the part's unkF6 is 0, that object
 * stops and obj and its child are released; otherwise obj moves back to its start point
 * (dx, dy, dh) at speed 0x600 and obj_track_child_then_finish releases them on arrival. */
void obj_child_timer_finish(struct ActorObj *obj)
{
    struct ActorObj *partObj;
    u8 *flags;

    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posH);
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        partObj = (struct ActorObj *)((u8 *)obj->part + 8);
        partObj->handler68 = (void (*)(struct ActorObj *))on_arrive;
        partObj->link = obj->link;
        obj->link = 0;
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
            obj->targetH = obj->dh << 8;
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
void obj_fan_out_children(struct ActorObj *obj)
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
    endH = obj->targetH;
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
    offset_three_words_camera((u32)(&screenX), (u32)(&screenY), (u32)(&screenH), 0);

    startX = obj->dx << 8;
    startY = obj->dy << 8;
    startH = obj->dh << 8;
    spanX = endX - startX;
    spanY = endY - startY;
    spanH = endH - startH;

    /* link[0] is chainNext, link[1-3] the link's posX, posY, posH */
    link = (s32 *)&obj->chainNext;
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
s32 obj_query_contact_action1(struct ActorObj *obj, struct ActorObj *owner, s32 kind)
{
    s32 result = query_contact((struct Actor *)obj, (struct Actor *)owner, kind);
    if (result != 0)
    {
        return result;
    }
    resolve_contact_action((struct PartnerObj *)owner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posH / 0x100,
                           owner->part->slot != -1 ? 0x13 : 0x12);
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->timer = 8;
    obj->state = obj_child_timer_finish;
    return 0;
}

/* Stores the object's movement target position: x, y and height. */
void obj_set_target_xyh(struct ActorObj *obj, s32 x, s32 y, s32 h)
{
    obj->targetX = x;
    obj->targetY = y;
    obj->targetH = h;
}

/* Moves the child object to this object's position each frame; once the index reaches 0, releases both the child and this object. */
void obj_track_child_then_finish(struct ActorObj *obj)
{
    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posH);
    if (obj->index == 0)
    {
        obj_release((struct PoolObj *)obj->child);
        obj_release((struct PoolObj *)obj);
    }
}

/* Keeps obj's child on obj while obj moves. Once obj's index is 0 (it has arrived), starts the 0x1E-tick
 * timer that ends in obj_child_timer_finish. */
void obj_track_child_timer(struct ActorObj *obj)
{
    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posH);
    if (obj->index == 0)
    {
        obj->timer = 0x1E;
        obj->state = obj_child_timer_finish;
    }
}

/* Looks for the object's child in its slot: the grandchild when paramA0 is 1, else the child. Once that is
 * gone, frees slot 0x114 and plays action 8 (variant 0) or 0xC, then moves on to obj_active_motion_14c_b. */
void obj_owner_slot_action(struct ActorObj *obj)
{
    struct ActorObj *target;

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
void obj_wait_slots_action(struct ActorObj *obj)
{
    if (obj->index == 0)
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
s32 obj_check_owner_slot_a0_1(struct ActorObj *obj)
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
s32 obj_check_owner_slot_a0_0(struct ActorObj *obj)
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
void part_hook_next(struct ActorObj *obj)
{
    obj->handler54 = obj_spawn_effect_child;
}

/* Once the actor's pose has flag 8 set, it switches to sprite action 0xD and starts a motion at
   speed 0x14C to its base point (dx, dy in pixels, target height baseH; flags 0x20 set), then
   waits idle. */
void obj_active_motion_14c_b(struct ActorObj *obj)
{
    u8 *flags;
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->targetX = obj->dx << 8;
        obj->targetY = obj->dy << 8;
        obj->targetH = obj->baseH;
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
void obj_active_action_6_or_a(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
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
void obj_idle_check_motion(struct ActorObj *obj)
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
void obj_spawn_effect_child(struct ActorObj *obj)
{
    struct ActorObj *child = (struct ActorObj *)obj_spawn_linked((struct PoolObj *)obj, 0x4095, (struct PoolObj *)0);
    u8 *childFlags;
    s32 flags;
    s32 count;
    childFlags = &child->flags;
    flags = *childFlags;
    flags |= 1;
    flags |= 8;
    *childFlags = flags;
    count = obj->byte75;
    child->byte75 = count - 2;
    sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
    obj->state = 0;
}

/* Chain step: when the object's index is 0, plays animation action 0 and moves to wait_for_index. */
void obj_index_wait_idle_action0(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct ActorObj *))wait_for_index;
    }
}

void obj_spawn_part_start(struct ActorObj *obj)
{
    struct ActorObj *child;
    struct ActorObj *a;
    struct ActorPart *bPart;
    struct ActorPart *part;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 half;
    s32 curve;
    u32 one;

    if (!(obj->pose->flags & 8))
        return;
    sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
    effect_spawn_at(0xCFA, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    child = (struct ActorObj *)obj_spawn((struct PoolObj *)obj->part, 0x407F, obj->posX / 0x100 - 6, obj->posY / 0x100,
                      obj->posH / 0x100 + 0xC, ((u32)obj->pose->unk11 << 25) >> 31, one = 1);
    if (obj->child != NULL)
    {
        ((struct ActorFlags78 *)&child->dir)->kind = 1;
        ((struct ActorFlags77 *)child)->bit6_2 = ((struct ActorFlags77 *)obj)->bit6_2;
        ((struct ActorFlags77 *)child)->bit5_2 = ((struct ActorFlags77 *)obj)->bit5_2;
    }
    else
    {
        ((struct ActorFlags78 *)&child->dir)->kind = 1;
        ((struct ActorFlags77 *)child)->bit6_2 = ((struct ActorFlags77 *)obj)->bit6_2;
        ((struct ActorFlags77 *)child)->bit5_2 = ((struct ActorFlags77 *)obj)->bit5_2;
    }
    child->handler68 = (void (*)(struct ActorObj *))on_arrive;
    do {
        child->link = obj->link;
        child->owner = obj->owner;
    } while (0);
    obj_list_push_default((struct SpriteObj *)child);
    child->byte74 = obj->byte74;
    child->handler58 = (s32 (*)(struct ActorObj *, u32))obj_link_place_remove;
    child->handler5C = 0;
    child->handler60 = 0;
    child->dx = child->baseX / 0x100;
    child->dy = child->baseY / 0x100;
    child->dh = child->baseH / 0x100;
    a = (struct ActorObj *)(gWorld->heroA + 8);
    bPart = ((struct ActorObj *)(gWorld->heroB + 8))->part;
    if (bPart->slot >= 0 || a->part->slot >= 0)
    {
        part = a->part;
        if (part->slot < 0)
        {
            dx = part->targetX + 0x2800 - (child->dx << 8);
            dy = part->targetY - (child->dy << 8);
        }
        else
        {
            dx = bPart->targetX + 0x2800 - (child->dx << 8);
            dy = bPart->targetY - (child->dy << 8);
        }
    }
    else
    {
        dx = gArcSpanX[obj->paramA0 & one] - (child->dx << 8);
        dy = gArcSpanY[obj->paramA0 & one] - (child->dy << 8);
    }
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    duration = dist / 0x1CC;
    half = duration / 2;
    curve = 0x800 / (half * half);
    if (curve == 1)
        curve = 2;
    child->param9C = -curve;
    child->paramA0 = duration;
    child->paramA4 = dx;
    child->paramA8 = dy;
    child->timer = 0;
    child->targetH = 8;
    child->state = (void (*)(struct ActorObj *))part_arc_move;
    obj->state = (void (*)(struct ActorObj *))obj_start_countdown_action9;
    set_slot_value(0x128, -1);
}
