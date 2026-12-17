/* Arc-flying actors: parabolic flights, landing and spawn of arc children, follow chains, and
 * falls with bounces. */

#include "global.h"
#include "struct/actor_pose.h"
#include "struct/actor_flags77.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/actor_data.h"
#include "struct/actor.h"
#include "struct/pose.h"
#include "ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/arc_flight.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "structs.h"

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

u32 mt19937_next(void);

static inline void inherit_flags_77(struct Actor *parent, struct Actor *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)parent)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)parent)->bit5;
}

static inline s32 base_to_px(s32 v)
{
    if (v < 0)
    {
        v += 0xFF;
    }
    return v >> 8;
}


/* Flies the part along a parabolic arc (paramA0 frames, paramA4/paramA8 the total X/Y travel,
   param9C the curve, targetH the apex height). On landing it plays sound 0x7C and either
   disappears once it is past the left edge or starts a small 8-pixel hop to the left. */
void part_arc_move(struct Actor *obj)
{
    s32 fromApex;
    s32 frames;
    s32 halfFrames;
    s32 curve;

    obj->posY = (obj->paramA4 * (s16)obj->step) / obj->paramA0 + ((s32)obj->dx << 8);
    obj->posZ = (obj->buttons * (s16)obj->step) / obj->paramA0 + ((s32)obj->dy << 8);
    fromApex = (s16)obj->step - obj->paramA0 / 2;
    obj->h = (fromApex * fromApex) * obj->param9C + ((s32)obj->targetH << 8) + ((s32)obj->dh << 8);
    obj->step++;
    if (obj->h < 0)
    {
        obj->h = 0;
        set_slot_value(0x7C, -1);
        if (base_to_px(obj->posY) < -0x20)
        {
            obj_release((struct PoolObj *)obj);
        }
        else
        {
            obj->dx = base_to_px(obj->baseX);
            obj->dy = base_to_px(obj->baseY);
            obj->dh = 0;
            obj->targetH = 2;
            /* square root routine: length of the 0x800 hop, over a speed of 0x299 per frame */
                          frames = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(0x400000) / 0x299;
            halfFrames = frames / 2;
            curve = (obj->targetH << 8) / (halfFrames * halfFrames);
            if (curve == 1)
            {
                curve = 2;
            }
            obj->param9C = -curve;
            obj->paramA0 = frames;
            obj->paramA4 = -0x800;
            obj->buttons = 0;
            obj->step = 0;
        }
    }
}

/* Ends a linked object: unlinks it from the partner, spawns effect 0xD0C at its position (base
   coordinates converted to pixels) and releases it. Returns 0. */
u32 obj_link_place_remove(struct Actor *obj, struct Actor *other)
{
    u32 id = 0xD0C;
    s32 x;
    s32 y;
    s32 h;
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)other, 0xFF);
    x = base_to_px(obj->baseX);
    y = base_to_px(obj->baseY);
    h = base_to_px(obj->baseH);
    effect_spawn_at(id, x, y, h, (struct ActorObj *)obj);
    obj_release((struct PoolObj *)obj);
    return 0;
}

/* Once the pose's active flag (bit 3) is set, plays action 9, sets the timer to 2 and moves on to
   obj_countdown_step. */
void obj_start_countdown_action9(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        obj->step = 2;
        obj->state = obj_countdown_step;
    }
}

/* Drop init, variant 1: marks the part as dropping (param9C = 1) and hands it to the wait-for-free-action state. */
u32 obj_drop_init_flag1(struct Actor *obj)
{
    obj->param9C = 1;
    obj->state = obj_wait_free_action2_drop;
    return 1;
}

/* Starts the drop with variant 0 (param9C = 0) and hands the object to obj_wait_free_action2_drop. Returns 1. */
u32 obj_drop_init_flag0(struct Actor *obj)
{
    obj->param9C = 0;
    obj->state = obj_wait_free_action2_drop;
    return 1;
}

/* Once the current animation has finished (pose flag 8), counts the timer down. When it runs out,
 * paramA0 goes up by one and paramA4 down by one: while paramA4 is still above 0 the object plays
 * action 7 and goes back to obj_spawn_part_start, otherwise it plays action 0xA and moves on to
 * obj_action11_then_idle. */
void obj_countdown_step(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        obj->step--;
        if ((s16)obj->step <= 0)
        {
            obj->paramA0++;
            obj->paramA4--;
            if (obj->paramA4 > 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
                obj->state = (void (*)(struct Actor *))obj_spawn_part_start;
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
                obj->state = obj_action11_then_idle;
            }
        }
    }
}

/* Waits until the world is free (is_state_busy() is 0), then starts the ready action (2) and moves
 * the object's state on to obj_begin_drop_motion, which makes it fall. */
void obj_wait_free_action2_drop(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = obj_begin_drop_motion;
    }
}

/* While the object's pose has flag 8 set, plays sprite action 0xB and waits for the index state. */
void obj_action11_then_idle(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        obj->state = wait_for_index;
    }
}

// Starts the drop: while the pose's active flag (bit 3) is set, aims the object at (0x7800, 0x6800)
// at its own height, marks it as moving (flags bit 5), starts the motion and the action 3 sprite,
// then waits for it in obj_wait_index_then_action.
void obj_begin_drop_motion(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        u8 *flags;
        obj->targetX = 0x7800;
        obj->targetY = 0x6800;
        obj->targetH = obj->baseH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = obj_wait_index_then_action;
    }
}

/* For the first object in its chain (index 0): plays action 4, or action 5 when param9C is set, with a 4-frame timer
 * before obj_timer_random_jump, and plays sound 0xD5. Other objects in the chain do nothing. */
void obj_wait_index_then_action(struct Actor *obj)
{
    if (obj->index == 0)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        obj->step = 4;
        obj->state = obj_timer_random_jump;
        set_slot_value(0xD5, -1);
    }
}

/* While the part's pose is flagged (bit 3), counts its timer down. When it runs out, the
   part is set to action 6, takes its stored param9C as paramA0, picks a random paramA4
   of 3 or 4, and goes back to waiting in obj_reset_to_spawn. */
void obj_timer_random_jump(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        obj->step--;
        if ((s16)obj->step <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
            obj->paramA0 = obj->param9C;
            obj->paramA4 = (mt19937_next() & 1) + 3;
            obj->state = obj_reset_to_spawn;
        }
    }
}

/* Once the pose's animation has played out (pose flag 8), plays action 7 and goes on to
 * obj_spawn_part_start. Reached from obj_timer_random_jump when the part's timer runs out. */
void obj_reset_to_spawn(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_spawn_part_start;
    }
}

/* When the pose is active (flag 8), walks the part from its base height to 0x38 px right of its owner's
 * target point, plays action 3, starts slot 0x11C and hands over to obj_wait_slot_then_follow. */
void obj_aim_at_owner_then_wait(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        u8 *flagsPtr;
        obj->targetX = ((struct ActorData *)obj->owner->data)->targetX + 0x3800;
        obj->targetY = ((struct ActorData *)obj->owner->data)->targetY;
        obj->targetH = obj->baseH;
        flagsPtr = &obj->flags;
        *flagsPtr |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = obj_wait_slot_then_follow;
        set_slot_value(0x11C, -1);
    }
}

/* Once the walk started by obj_aim_at_owner_then_wait has arrived (index counts its frames down to 0),
   stops that walk's song 0x11C, walks to 0x16 px right of the owner's target, joins the active
   object list with the arc-flight / link-lookup callbacks and waits 1-4 frames before following. */
void obj_wait_slot_then_follow(struct Actor *obj)
{
    u32 framesLeft = obj->index;
    if (framesLeft == 0)
    {
        u8 *flags;
        sound_stop_song(0x11C);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->targetX = ((struct ActorData *)obj->owner->data)->targetX + 0x1600;
        obj->targetY = ((struct ActorData *)obj->owner->data)->targetY;
        obj->targetH = obj->baseH;
        flags = &obj->flags;
        *flags |= 0x20; /* target is absolute, not relative to the current position */
        obj->motionSpeed = 0x200;
        obj->motionStart = framesLeft;
        start_motion((struct MotionObj *)obj);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->field58 = (s32)actor_arc_flight_callback;
        obj->cb60 = obj_find_link_or_wait;
        obj->step = (mt19937_next() & 3) + 1;
        obj->state = obj_follow_owner_step;
    }
}

/* Follow step of a part (index 0 only): once its timer runs out it flies in an arc from where it
   is to its owner's target point; until then it picks a random spot beside that target, moves
   there and goes back to following. */
void obj_follow_owner_step(struct Actor *obj)
{
    u32 index = obj->index;
    if (index == 0)
    {
        obj->step--;
        if ((s16)obj->step < 0)
        {
            s32 toTargetX;
            s32 toTargetY;
            s32 dist;
            s32 distPx;
            s32 halfDist;
            s32 curve;

            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            obj->targetH = obj->param9C;
            obj->targetX = ((struct ActorData *)obj->owner->data)->targetX;
            obj->targetY = ((struct ActorData *)obj->owner->data)->targetY;
            obj->dx = base_to_px(obj->baseX);
            obj->dy = base_to_px(obj->baseY);
            obj->dh = base_to_px(obj->baseH);
            toTargetX = obj->targetX - ((s32)obj->dx << 8);
            toTargetY = obj->targetY - ((s32)obj->dy << 8);
                          dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(toTargetX * toTargetX + toTargetY * toTargetY);
            if (dist < 0)
            {
                dist += 0xFF;
            }
            distPx = dist >> 8;
            halfDist = (s32)(distPx + ((u32)dist >> 31)) >> 1;
            curve = 0x3000 / (halfDist * halfDist);
            if (curve == 1)
            {
                curve = 2;
            }
            obj->param9C = -curve;
            obj->targetX = obj->paramA0;
            obj->paramA0 = distPx;
            obj->paramA4 = toTargetX;
            obj->buttons = toTargetY;
            obj->step = index;
            obj->state = part_arc_land_spawn;
        }
        else
        {
            u32 rnd;
            u8 *flagsPtr;

            rnd = mt19937_next();
            obj->targetX = ((struct ActorData *)obj->owner->data)->targetX + 0x2600 + ((rnd & 0x1D) << 8);
            obj->targetY = ((struct ActorData *)obj->owner->data)->targetY;
            obj->targetH = obj->baseH;
            flagsPtr = &obj->flags;
            *flagsPtr |= 0x20;
            obj->motionSpeed = 0x200;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            obj->state = obj_restart_follow;
        }
    }
}

static inline struct Actor *spawn_land_child(struct Actor *obj, struct ActorData *ownerData, u32 kind, s32 sp8)
{
    struct ActorData *part = (struct ActorData *)obj->data;
    return (struct Actor *)obj_spawn((struct PoolObj *)part, kind, base_to_px(ownerData->targetX), base_to_px(ownerData->targetY),
                     base_to_px(ownerData->ground), ((u32)obj->pose->flags11 << 25) >> 31, sp8);
}

static inline void land_effect(struct Actor *obj, struct Actor *child, u32 id)
{
    s32 x = base_to_px(child->baseX);
    s32 y = base_to_px(child->baseY);
    s32 h = base_to_px(child->baseH);
    effect_spawn_at(id, x, y, h, (struct ActorObj *)obj);
}

// Flies the part along a parabolic arc (timer frames out of paramA0, apex 0x3000 above
// the start) toward its owner's target. Once it comes down there, it spawns the landed
// child (kind chosen by variant, targetH and the owner's mode), plays its effect and
// hands the owner and the child over to their next states.
void part_arc_land_spawn(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *owner;
    struct ActorData *ownerData;
    s32 fromApex;
    s32 apexHeight;
    s32 variant;
    s32 ownerAltMode;

    obj->posY = (obj->paramA4 * (s16)obj->step) / obj->paramA0 + ((s32)obj->dx << 8);
    obj->posZ = (obj->buttons * (s16)obj->step) / obj->paramA0 + ((s32)obj->dy << 8);
    fromApex = (s16)obj->step - obj->paramA0 / 2;
    apexHeight = 0x3000;
    obj->h = (fromApex * fromApex) * obj->param9C + (((s32)obj->dh << 8) + apexHeight);
    obj->step++;
    if ((s16)obj->step >= obj->paramA0 / 2)
    {
        if (obj->h <= 0x1000)
        {
            if (obj->owner->callback != 0)
            {
                obj->owner->callback(obj->owner);
            }
            owner = obj->owner;
            owner->state = actor_landing_idle;
            ownerData = (struct ActorData *)owner->data;
            ownerAltMode = (ownerData->modeBits & 3) != 0;
            variant = obj->targetX;
            switch (variant)
            {
                case 0:
                    if (obj->targetH == 0)
                    {
                        if (ownerAltMode == 0)
                        {
                            child = spawn_land_child(obj, ownerData, 0x4096, 1);
                        }
                        else
                        {
                            child = spawn_land_child(obj, ownerData, 0x4098, 1);
                        }
                        land_effect(obj, child, 0x114F);
                    }
                    else
                    {
                        if (ownerAltMode == 0)
                        {
                            child = spawn_land_child(obj, ownerData, 0x4097, 1);
                        }
                        else
                        {
                            child = spawn_land_child(obj, ownerData, 0x4099, 1);
                        }
                        land_effect(obj, child, 0x115C);
                    }
                    break;
                case 1:
                    if (obj->targetH == 0)
                    {
                        if (ownerAltMode == 0)
                        {
                            child = spawn_land_child(obj, ownerData, 0x409A, variant);
                        }
                        else
                        {
                            child = spawn_land_child(obj, ownerData, 0x409C, variant);
                        }
                        land_effect(obj, child, 0x1172);
                    }
                    else
                    {
                        if (ownerAltMode == 0)
                        {
                            child = spawn_land_child(obj, ownerData, 0x409B, variant);
                        }
                        else
                        {
                            child = spawn_land_child(obj, ownerData, 0x409D, variant);
                        }
                        land_effect(obj, child, 0x117F);
                    }
                    break;
                case 2:
                    if (obj->targetH == 0)
                    {
                        if (ownerAltMode == 0)
                        {
                            child = spawn_land_child(obj, ownerData, 0x409E, 1);
                        }
                        else
                        {
                            child = spawn_land_child(obj, ownerData, 0x40A0, 1);
                        }
                        land_effect(obj, child, 0x1195);
                    }
                    else
                    {
                        if (ownerAltMode == 0)
                        {
                            child = spawn_land_child(obj, ownerData, 0x409F, 1);
                        }
                        else
                        {
                            child = spawn_land_child(obj, ownerData, 0x40A1, 1);
                        }
                        land_effect(obj, child, 0x11A2);
                    }
                    break;
                default:
                    break;
            }

            obj->child = child;
            ((struct Flags78Bits *)&child->flags78)->kind = 1;
            inherit_flags_77(obj, child);
            child->callback = on_arrive;
            child->anim = obj->anim;
            child->owner = obj->owner;
            child->tag = obj->tag;
            child->step = 30;
            child->state = obj_timer_remove;
            obj_detach_active(obj->pose);
            obj_detach_active(obj->owner->pose);
            obj->state = obj_child_lost_recover;
            set_slot_value(0x83, -1);
        }
    }
}


/* Flies the object back along its arc (see obj_spawn_arc_child), one frame per call with the
 * timer counting down: x and y go linearly from the start toward the target, the height follows
 * the parabola param9C * (timer - duration / 2)^2 on top of the start height + 0x30. Past the
 * start it plays action 7 and waits in wait_for_index. */
void obj_drift_step(struct Actor *obj)
{
    obj->posY = (obj->paramA4 * (s16)obj->step) / obj->paramA0 + ((s16)obj->dx << 8);
    obj->posZ = (obj->buttons * (s16)obj->step) / obj->paramA0 + ((s16)obj->dy << 8);
    {
        s32 fromPeak = (s16)obj->step - obj->paramA0 / 2;
        s32 fromPeakSq = fromPeak * fromPeak;
        s32 drop = obj->param9C * fromPeakSq;
        s32 peakH = ((s16)obj->dh << 8) + 0x3000;
        obj->h = drop + peakH;
    }
    obj->step--;
    if ((s16)obj->step < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = wait_for_index;
    }
}

/* cb58 hook of an arc-flying actor: a flight never catches anything, so it always reports -1 (no contact). */
u32 actor_arc_flight_callback(struct Actor *obj)
{
    return -1;
}

/* Returns the object's link slot if lookup_link_slot finds one. Otherwise the object waits: it plays
   sprite action 1, starts a 20-frame countdown in targetX (obj_count_then_wait) and returns 0. */
u32 obj_find_link_or_wait(struct Actor *obj, u32 key)
{
    u32 found = lookup_link_slot(obj, (struct Actor *)key);
    u32 result;
    if (found == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->index = found;
        obj->targetX = 0x14;
        obj->state = obj_count_then_wait;
        result = 0;
    }
    else
    {
        result = found;
    }
    return result;
}

/* Counts the object's timer down a frame; once it runs out, the object is released. */
void obj_timer_remove(struct Actor *obj)
{
    obj->step--;
    if ((s16)obj->step <= 0)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the object's child is gone: stops song 0x83, resets the owner's state, refreshes both poses,
 * plays sprite action 6, counts the timer down, unlinks from the owner, and drifts on. */
void obj_child_lost_recover(struct Actor *obj)
{
    if (obj->child == 0)
    {
        sound_stop_song(0x83);
        obj->owner->state = 0;
        sprite_entry_update((struct SpriteEnt *)obj->pose);
        sprite_entry_update((struct SpriteEnt *)obj->owner->pose);
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->step--;
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
        obj->state = obj_drift_step;
    }
}

/* Idle state for an actor that has just landed: does nothing each frame until the owner changes its state. */
void actor_landing_idle(struct Actor *obj)
{
}

/* For the first actor of a follow chain (index 0): aims it at its owner's target, 22 px to the
 * right (8.8 fixed point), sets the follow flag and restarts its motion with the follow step. */
void obj_restart_follow(struct Actor *obj)
{
    u32 index = obj->index;
    if (index == 0)
    {
        u8 *flags;
        obj->targetX = ((struct ActorData *)obj->owner->data)->targetX + 0x1600;
        obj->targetY = ((struct ActorData *)obj->owner->data)->targetY;
        obj->targetH = obj->baseH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        obj->state = obj_follow_owner_step;
    }
}

u32 obj_owner_slot_mode2(struct Actor *obj)
{
    /* Mode 2: store it in paramA0, record in param9C whether the owner's data
       has a slot (1) or none (0, slot == -1), then wait for the owner to free up
       in obj_wait_free_action2_follow. Returns 1. */
    obj->paramA0 = 2;
    if (((struct ActorData *)obj->owner->data)->partner == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_wait_free_action2_follow;
    return 1;
}

/* Mode 1 of the owner-slot check: param9C records whether the owner has a slot (1) or not (0),
   then the object follows its owner in action 2. Returns 1. */
u32 obj_owner_slot_mode1(struct Actor *obj)
{
    obj->paramA0 = 1;
    if (((struct ActorData *)obj->owner->data)->partner == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_wait_free_action2_follow;
    return 1;
}

/* Mode 0 of the owner-slot check: paramA0 = 0, and param9C records whether the owner has a slot
 * (1) or not (0, slot == -1). Then moves on to obj_wait_free_action2_follow. Returns 1. */
u32 obj_owner_slot_mode0(struct Actor *obj)
{
    obj->paramA0 = 0;
    if (((struct ActorData *)obj->owner->data)->partner == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_wait_free_action2_follow;
    return 1;
}

/* Counts down the frames left in obj->targetX; when none are left, sets the target height to 0x300
 * and moves on to obj_fall_bounce_step. */
void obj_count_then_wait(struct Actor *obj)
{
    s32 remaining = obj->targetX - 1;
    obj->targetX = remaining;
    if (remaining <= 0)
    {
        obj->targetH = 0x300;
        obj->state = obj_fall_bounce_step;
    }
}

/* Waits until the world is no longer busy (is_state_busy), then starts sprite action 2
   and hands the object to obj_aim_at_owner_then_wait. */
void obj_wait_free_action2_follow(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = obj_aim_at_owner_then_wait;
    }
}

/* One frame of a falling bounce: moves right by 0x200, drops the height h by the fall speed
   targetH, which gains gravity 0x66 each frame; on touching the ground (h <= 0) it lands and waits. */
void obj_fall_bounce_step(struct Actor *obj)
{
    obj->posY += 0x200;
    obj->h -= obj->targetH;
    obj->targetH += 0x66;
    if (obj->h <= 0)
    {
        obj->h = 0;
        obj->state = wait_for_index;
    }
}

/* Once the object's animation ends (pose flag 8): plays action 4 and effect 0x1092 and throws
 * a child object 0x4106 to 0x36 units right of its owner's target. The child flies along a
 * parabola (obj_child_arc_land) that lasts one frame per 2 units of distance and peaks 0x30
 * units high, spinning by the object's param9C each frame. */
void obj_spawn_arc_child(struct Actor *obj)
{
    struct Actor *child;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 half;
    s32 curve;

    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        effect_spawn_at(0x1092, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct ActorObj *)obj);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->data, 0x4106, obj->baseX / 0x100 - 0x12, obj->baseY / 0x100,
                          obj->baseH / 0x100 + 0x10, ((u32)obj->pose->flags11 << 25) >> 31, 1);
        obj->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        inherit_flags_77(obj, child);
        child->callback = on_arrive;
        child->anim = obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->cb60 = obj_owner_check_place;
        child->tag = obj->tag;
        child->step = 0;

        // Start (dx, dy, dh, whole units) and target (8.8 fixed point) of the flight.
        child->targetX = ((struct ActorData *)obj->owner->data)->targetX + 0x3600;
        child->targetY = ((struct ActorData *)obj->owner->data)->targetY;
        child->targetH = child->baseH;
        child->dx = child->baseX / 0x100;
        child->dy = child->baseY / 0x100;
        child->dh = child->baseH / 0x100;
        dx = child->targetX - ((s16)child->dx << 8);
        dy = child->targetY - (child->dy << 8);
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);

        // Height = 0x30 - curve * (timer - duration / 2)^2, so curve = 0x30 / half^2.
        duration = dist / 0x200;
        half = duration / 2;
        curve = 0x3000 / (half * half);
        if (curve == 1)
        {
            curve = 2;
        }
        child->param9C = -curve;
        child->paramA0 = duration;
        child->paramA4 = dx;
        child->buttons = dy;
        child->step = 0;
        child->state = obj_child_arc_land;
        child->targetH = obj->param9C; // spin per frame while in flight
        set_slot_value(0x57, -1);
        obj->state = obj_idle_when_pose_active;
    }
}


// Flight of a child thrown by obj_spawn_arc_child: over paramA0 frames it moves in a straight line
// from (dx, dy) by (paramA4, paramA8) and along a parabola that peaks 0x30 units above dh, spinning
// its pose by targetH each frame. Once it is down to 8 units it lands next to its owner's target
// with effect 0x10A5 and action 1, and drifts left faster the faster it spun.
void obj_child_arc_land(struct Actor *obj)
{
    s32 fromMid;
    s32 drop;
    s32 peakH;
    u32 effect;
    s32 px;
    s32 py;
    s32 ph;

    obj->pose->unkC += obj->targetH;
    obj->posY = obj->paramA4 * (s16)obj->step / obj->paramA0 + ((s16)obj->dx << 8);
    obj->posZ = obj->buttons * (s16)obj->step / obj->paramA0 + ((s16)obj->dy << 8);
    fromMid = (s16)obj->step - obj->paramA0 / 2;
    drop = (fromMid * fromMid) * obj->param9C;
    peakH = ((s16)obj->dh << 8) + 0x3000;
    obj->h = drop + peakH;
    obj->step++;
    if (base_to_px(obj->h) <= 8)
    {
        obj->h = 8;
        obj->posZ = ((struct ActorData *)obj->owner->data)->targetY + 2;
        effect = 0x10A5;
        px = base_to_px(obj->baseX);
        py = base_to_px(obj->baseY);
        ph = base_to_px(obj->baseH);
        effect_spawn_at(effect, px, py, ph, (struct ActorObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        ((struct ObjFlags79Bit0 *)obj)->bit0 = 1;
        switch (obj->targetH)
        {
        case 0:
            obj->targetX = 0x99;
            break;
        case 1:
            obj->targetX = 0x180;
            break;
        default:
            obj->targetX = 0x300;
            break;
        }
        obj->state = obj_drift_by_target_x;
        set_slot_value(0x3B, -1);
    }
}

// When the state is free, starts the object's wait-for-input action: sets action 5 aimed at
// the owner's target, flags it, starts its motion and switches it to obj_wait_index_then_dx.
void obj_wait_free_action5(struct Actor *obj)
{
    s32 busy = is_state_busy();
    if (busy == 0)
    {
        u8 *flags;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->targetX = ((struct ActorData *)obj->owner->data)->targetX + 0x3800;
        obj->targetY = ((struct ActorData *)obj->owner->data)->targetY;
        obj->targetH = obj->baseH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = busy;
        start_motion((struct MotionObj *)obj);
        obj->step = obj->param9C;
        set_slot_value(0x81, -1);
        obj->state = obj_wait_index_then_dx;
    }
}

/* When the pose's flag 8 is set, the actor plays its action and spawns an effect, then appends a new
   child (0x4107) at the end of its child chain. The child gets the owner's link and drifts left. */
void obj_spawn_child_append(struct Actor *obj)
{
    struct Actor *spawned;
    struct Actor *tail;
    struct ActorData *data;

    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        effect_spawn_at(0x10B5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, (struct ActorObj *)obj);
        data = (struct ActorData *)obj->data;
        spawned = (struct Actor *)obj_spawn((struct PoolObj *)data, 0x4107, obj->baseX / 0x100 - 0x12, obj->baseY / 0x100,
                            obj->baseH / 0x100 + 4, ((u32)obj->pose->flags11 << 25) >> 31, 1);
        /* the walk always ends at NULL, so the store below goes to address 0x30, as in the original */
        tail = obj->child;
        if (tail != 0)
        {
            do
            {
                tail = tail->child;
            } while (tail != 0);
        }
        tail->child = spawned;
        ((struct Flags78Bits *)&spawned->flags78)->kind = 1;
        inherit_flags_77(obj, spawned);
        spawned->callback = on_arrive;
        spawned->anim = obj->anim;
        spawned->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)spawned);
        spawned->field58 = (s32)obj_link_owner_callback;
        spawned->field5C = (s32)obj_contact_callback;
        spawned->tag = obj->tag;
        spawned->state = obj_drift_left_child;
        obj->dx = obj->paramA0;
        set_slot_value(0x85, -1);
        obj->state = obj_timer_dx_steps;
    }
}

/* Plays the wait animation while dx counts down: when dx runs out, the timer ticks. While the
   timer is left, it plays action 7 and goes on to obj_spawn_child_append; when the timer is
   used up it plays action 9 and waits for the index to reach zero (wait_for_index). */
void obj_timer_dx_steps(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        if ((s16)obj->step == 0)
        {
            goto wait_state;
        }
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
    }
    obj->dx--;
    if ((s16)obj->dx > 0)
    {
        return;
    }
    obj->step--;
    if ((s16)obj->step > 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = obj_spawn_child_append;
        return;
    }
wait_state:
    sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
    obj->state = wait_for_index;
}

// Contact callback: if query_contact returns nothing (0), the actor starts falling and removes itself,
// with effect 0x10C6 spawned at its base point. Otherwise returns query_contact's answer.
u32 obj_contact_callback(struct Actor *obj, u32 a, u32 b)
{
    u32 result = query_contact(obj, (struct Actor *)a, b);

    if (result != 0)
    {
        return result;
    }
    obj->state = obj_fall_and_remove;
    {
        u32 effect = 0x10C6;
        s32 x = base_to_px(obj->baseX);
        s32 y = base_to_px(obj->baseY);
        s32 h = base_to_px(obj->baseH);

        effect_spawn_at(effect, x, y, h, (struct ActorObj *)obj);
    }
    return 0;
}

// Unlinks the object from its owner (partner link 0xFF), then sets its state to place its sprite
// and remove it. Returns 0.
u32 obj_link_owner_callback(struct Actor *obj)
{
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    obj->state = obj_place_sprite_and_remove;
    return 0;
}

/* Drifts the object left by 0x133 (8.8 fixed point) per frame, wrapping back by 0x34 when it goes negative; releases it once it is 32 pixels off the left edge. */
void obj_drift_left_child(struct Actor *obj)
{
    s32 x;
    s32 oldX = obj->posY;

    x = oldX + -0x133;
    obj->posY = x;
    if (x < 0)
    {
        x = oldX - 0x34;
    }
    oldX = x >> 8;
    if (oldX <= -0x20)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Waits until the object's index reaches 0, then switches the sprite to action 6, takes the jump arc's
   height curve (param9C) as its dx and hands over to obj_dx_timer_then_action7. */
void obj_wait_index_then_dx(struct Actor *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->dx = obj->param9C;
        obj->state = obj_dx_timer_then_action7;
    }
}

/* Returns 1 while other is not this object's reference (data->ref38). Once it is, spawns effect 0x10AD
 * at the object's base position, switches the object to obj_remove_callback and returns 0. */
u32 obj_owner_check_place(struct Actor *obj, struct Actor *other)
{
    u32 result;
    if (other != (struct Actor *)((struct ActorData *)other->data)->members)
    {
        result = 1;
    }
    else
    {
        u32 id = 0x10AD;
        s32 x = base_to_px(obj->baseX);
        s32 y = base_to_px(obj->baseY);
        s32 h = base_to_px(obj->baseH);
        effect_spawn_at(id, x, y, h, (struct ActorObj *)obj);
        obj->state = obj_remove_callback;
        result = 0;
    }
    return result;
}

/* Drift step: obj->x becomes its offset from targetX (x - targetX, stored back in obj->x). The object is
 * released once that offset puts it more than 32 pixels past the left edge. */
void obj_drift_by_target_x(struct Actor *obj)
{
    s32 x = obj->posY - obj->targetX;
    obj->posY = x;
    if (x < 0)
    {
        x += 0xFF;
    }
    if ((x >> 8) < -0x20)
    {
        obj_release((struct PoolObj *)obj);
    }
}

// While the object's pose has flag 0x08 set, the object moves to wait_for_index. Does nothing while the flag is clear.
void obj_idle_when_pose_active(struct Actor *obj)
{
    if (obj->pose->flags & 0x08)
    {
        obj->state = wait_for_index;
    }
}

/* Starts the curve when the object has no curve counter yet: sets it to 2 and paramA0 to 1. Then moves
 * on to obj_wait_free_action5. Always returns 1. */
u32 obj_init_curve_then_action5(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 2;
        obj->paramA0 = 1;
    }
    obj->state = obj_wait_free_action5;
    return 1;
}

/* Enters the arc wait state: obj_wait_free_action2_arc runs next (it waits until the object is free, then plays action 2). Returns 1 (step done). */
u32 obj_arc_init_wait(struct Actor *obj)
{
    obj->state = obj_wait_free_action2_arc;
    return 1;
}

/* Falls the actor: moves it left by 0x133 and down by 0x200 each frame, and releases it once it
   is off the left edge or has dropped to the floor. */
void obj_fall_and_remove(struct Actor *obj)
{
    s32 xOld = obj->posY;
    s32 xNew = xOld - 0x133;
    s32 hOld;
    s32 hNew;
    s32 xChk;
    s32 hChk;

    obj->posY = xNew;
    hOld = obj->h;
    hNew = hOld - 0x200;
    obj->h = hNew;
    xChk = xNew;
    if (xChk < 0)
    {
        xChk = xOld - 0x34;
    }
    if ((xChk >> 8) > -0x20)
    {
        hChk = hNew;
        if (hChk < 0)
        {
            hChk = hOld - 0x101;
        }
        if ((hChk >> 8) > 0)
        {
            return;
        }
    }
    obj_release((struct PoolObj *)obj);
}

/* Spawns effect 0x10BE at the object's base position (in pixels), owned by the object, then
   releases the object. */
void obj_place_sprite_and_remove(struct Actor *obj)
{
    u32 effect = 0x10BE;
    s32 x = base_to_px(obj->baseX);
    s32 y = base_to_px(obj->baseY);
    s32 h = base_to_px(obj->baseH);

    effect_spawn_at(effect, x, y, h, (struct ActorObj *)obj);
    obj_release((struct PoolObj *)obj);
}

void obj_dx_timer_then_action7(struct Actor *obj)
{
    /* While the pose's timed flag (0x8) is set, count dx down. When it reaches
       zero, switch the sprite to action 7 and move on to obj_spawn_child_append. */
    if (obj->pose->flags & 8)
    {
        obj->dx--;
        if ((s16)obj->dx <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
            obj->state = obj_spawn_child_append;
        }
    }
}

/* State handler that releases the object (obj_release); set by obj_owner_check_place once the owner is gone. */
void obj_remove_callback(struct Actor *obj)
{
    obj_release((struct PoolObj *)obj);
}

/* Waits until the world is free (is_state_busy() is 0), then starts the ready action (2) and moves
 * the object's state on to obj_pose_then_spawn_arc. */
void obj_wait_free_action2_arc(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = obj_pose_then_spawn_arc;
    }
}

/* When the pose's flag bit 3 is set, switches the sprite to action 3 and starts obj_spawn_arc_child. */
void obj_pose_then_spawn_arc(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = obj_spawn_arc_child;
    }
}
