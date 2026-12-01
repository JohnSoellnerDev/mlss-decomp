#include "global.h"
#include "ram_routines.h"

struct Pose
{
    u8 filler0[0xC];
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags;
};

struct ActorData
{
    u8 filler0[0x38];
    struct Actor *ref38;
    u8 filler3C[0xD8 - 0x3C];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 fillerE4[0xEC - 0xE4];
    s16 slot;
    u8 fillerEE[0x11E - 0xEE];
    u16 modeBits;
};

struct Actor
{
    u8 filler0[0x8];
    struct Pose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x28 - 0x1C];
    struct ActorData *data;
    struct Actor *owner;
    struct Actor *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct Actor *);
    u8 filler50[0x58 - 0x50];
    u32 (*cb58)();
    u32 (*cb5C)();
    u32 (*cb60)();
    u8 filler64[0x68 - 0x64];
    void (*callback68)(struct Actor *);
    u32 link;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 filler75[0x77 - 0x75];
    u8 flags77;
    u8 flags78;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    u32 index;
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

void sprite_set_action(struct Actor *obj, u32 action, u32 arg, u32 extra);
u32 is_state_busy(void);
void wait_for_index(struct Actor *obj);
void obj_release(struct Actor *obj);
void partner_link_update(struct Actor *obj, struct Actor *other, u32 kind);
void start_motion(struct Actor *obj);
void set_slot_value(u32 id, u32 value);
void sound_stop_song(u32 song);
u32 mt19937_next(void);
void obj_spawn_part_start(struct Actor *obj);
void obj_list_push_default(struct Actor *obj);
struct Actor *obj_spawn(struct ActorData *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void on_arrive(struct Actor *obj);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct Actor *owner);
void obj_detach_active(struct Pose *pose);

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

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

void obj_countdown_step(struct Actor *obj);
void obj_wait_free_action2_drop(struct Actor *obj);
void obj_action11_then_idle(struct Actor *obj);
void obj_begin_drop_motion(struct Actor *obj);
void obj_wait_index_then_action(struct Actor *obj);
void obj_timer_random_jump(struct Actor *obj);
void obj_reset_to_spawn(struct Actor *obj);
void obj_wait_slot_then_follow(struct Actor *obj);
void obj_follow_owner_step(struct Actor *obj);
void part_arc_land_spawn(struct Actor *obj);
u32 actor_arc_flight_callback(struct Actor *obj);
u32 obj_find_link_or_wait(struct Actor *obj, u32 key);
void obj_timer_remove(struct Actor *obj);
void obj_child_lost_recover(struct Actor *obj);
void actor_landing_idle(struct Actor *obj);
void obj_restart_follow(struct Actor *obj);

/* Flies the part along a parabolic arc (paramA0 frames, paramA4/paramA8 the total X/Y travel,
   param9C the curve, targetH the apex height). On landing it plays sound 0x7C and either
   disappears once it is past the left edge or starts a small 8-pixel hop to the left. */
void part_arc_move(struct Actor *obj)
{
    s32 fromApex;
    s32 frames;
    s32 halfFrames;
    s32 curve;

    obj->x = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s32)obj->dx << 8);
    obj->y = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s32)obj->dy << 8);
    fromApex = (s16)obj->timer - obj->paramA0 / 2;
    obj->h = (fromApex * fromApex) * obj->param9C + ((s32)obj->targetH << 8) + ((s32)obj->dh << 8);
    obj->timer++;
    if (obj->h < 0)
    {
        obj->h = 0;
        set_slot_value(0x7C, -1);
        if (base_to_px(obj->x) < -0x20)
        {
            obj_release(obj);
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
            obj->paramA8 = 0;
            obj->timer = 0;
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
    partner_link_update(obj, other, 0xFF);
    x = base_to_px(obj->baseX);
    y = base_to_px(obj->baseY);
    h = base_to_px(obj->baseH);
    effect_spawn_at(id, x, y, h, obj);
    obj_release(obj);
    return 0;
}

/* Once the pose's active flag (bit 3) is set, plays action 9, sets the timer to 2 and moves on to
   obj_countdown_step. */
void obj_start_countdown_action9(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->timer = 2;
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
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            obj->paramA0++;
            obj->paramA4--;
            if (obj->paramA4 > 0)
            {
                sprite_set_action(obj, 7, 0, 0);
                obj->state = obj_spawn_part_start;
            }
            else
            {
                sprite_set_action(obj, 0xA, 0, 0);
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
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_begin_drop_motion;
    }
}

/* While the object's pose has flag 8 set, plays sprite action 0xB and waits for the index state. */
void obj_action11_then_idle(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0xB, 0, 0);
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
        start_motion(obj);
        sprite_set_action(obj, 3, 0, 0);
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
            sprite_set_action(obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 5, 0, 0);
        }
        obj->timer = 4;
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
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action(obj, 6, 0, 0);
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
        sprite_set_action(obj, 7, 0, 0);
        obj->state = obj_spawn_part_start;
    }
}

/* When the pose is active (flag 8), walks the part from its base height to 0x38 px right of its owner's
 * target point, plays action 3, starts slot 0x11C and hands over to obj_wait_slot_then_follow. */
void obj_aim_at_owner_then_wait(struct Actor *obj)
{
    if (obj->pose->flags & 8)
    {
        u8 *flagsPtr;
        obj->targetX = obj->owner->data->targetX + 0x3800;
        obj->targetY = obj->owner->data->targetY;
        obj->targetH = obj->baseH;
        flagsPtr = &obj->flags;
        *flagsPtr |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 3, 0, 0);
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
        sprite_set_action(obj, 4, 0, 0);
        obj->targetX = obj->owner->data->targetX + 0x1600;
        obj->targetY = obj->owner->data->targetY;
        obj->targetH = obj->baseH;
        flags = &obj->flags;
        *flags |= 0x20; /* target is absolute, not relative to the current position */
        obj->motionSpeed = 0x200;
        obj->motionStart = framesLeft;
        start_motion(obj);
        obj_list_push_default(obj);
        obj->cb58 = actor_arc_flight_callback;
        obj->cb60 = obj_find_link_or_wait;
        obj->timer = (mt19937_next() & 3) + 1;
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
        obj->timer--;
        if ((s16)obj->timer < 0)
        {
            s32 toTargetX;
            s32 toTargetY;
            s32 dist;
            s32 distPx;
            s32 halfDist;
            s32 curve;

            sprite_set_action(obj, 5, 0, 0);
            obj->targetH = obj->param9C;
            obj->targetX = obj->owner->data->targetX;
            obj->targetY = obj->owner->data->targetY;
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
            obj->paramA8 = toTargetY;
            obj->timer = index;
            obj->state = part_arc_land_spawn;
        }
        else
        {
            u32 rnd;
            u8 *flagsPtr;

            rnd = mt19937_next();
            obj->targetX = obj->owner->data->targetX + 0x2600 + ((rnd & 0x1D) << 8);
            obj->targetY = obj->owner->data->targetY;
            obj->targetH = obj->baseH;
            flagsPtr = &obj->flags;
            *flagsPtr |= 0x20;
            obj->motionSpeed = 0x200;
            obj->motionStart = index;
            start_motion(obj);
            obj->state = obj_restart_follow;
        }
    }
}

static inline struct Actor *spawn_land_child(struct Actor *obj, struct ActorData *ownerData, u32 kind, s32 sp8)
{
    struct ActorData *part = obj->data;
    return obj_spawn(part, kind, base_to_px(ownerData->targetX), base_to_px(ownerData->targetY),
                     base_to_px(ownerData->targetH), ((u32)obj->pose->unk11 << 25) >> 31, sp8);
}

static inline void land_effect(struct Actor *obj, struct Actor *child, u32 id)
{
    s32 x = base_to_px(child->baseX);
    s32 y = base_to_px(child->baseY);
    s32 h = base_to_px(child->baseH);
    effect_spawn_at(id, x, y, h, obj);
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

    obj->x = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s32)obj->dx << 8);
    obj->y = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s32)obj->dy << 8);
    fromApex = (s16)obj->timer - obj->paramA0 / 2;
    apexHeight = 0x3000;
    obj->h = (fromApex * fromApex) * obj->param9C + (((s32)obj->dh << 8) + apexHeight);
    obj->timer++;
    if ((s16)obj->timer >= obj->paramA0 / 2)
    {
        if (obj->h <= 0x1000)
        {
            if (obj->owner->callback68 != 0)
            {
                obj->owner->callback68(obj->owner);
            }
            owner = obj->owner;
            owner->state = actor_landing_idle;
            ownerData = owner->data;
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
            child->callback68 = on_arrive;
            child->link = obj->link;
            child->owner = obj->owner;
            child->tag = obj->tag;
            child->timer = 30;
            child->state = obj_timer_remove;
            obj_detach_active(obj->pose);
            obj_detach_active(obj->owner->pose);
            obj->state = obj_child_lost_recover;
            set_slot_value(0x83, -1);
        }
    }
}
