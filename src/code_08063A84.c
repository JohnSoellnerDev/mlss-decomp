#include "global.h"
#include "ram_routines.h"

struct ActorDesc
{
    u8 filler0[0x0C];
    u8 order;
};

struct ActorPose
{
    u8 filler0[0x0C];
    u16 counter0C;
    u8 filler0E[0x11 - 0x0E];
    u8 flip;
    u8 flags;
};

struct ActorObj
{
    u8 filler0[0x04];
    struct ActorDesc *desc;
    struct ActorPose *pose;
    u8 filler0C[0x10 - 0x0C];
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
    u8 filler50[0x58 - 0x50];
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 counter;
    u8 unk76;
    u8 flags77;
    u8 flags78;
    u8 flags79;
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

/* The part holds a nested object at +0x08 with the same layout as struct ActorObj. */
struct ActorPart
{
    u8 filler0[0x08];
    struct ActorObj sub8;
    u8 filler0BC[0xD8 - 0xBC];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
    u8 filler0EE[0xF6 - 0xEE];
    s16 unkF6;
};

/* Sets flag 0x20 of flags79: start_motion's target is an absolute position, not an offset from the actor. */
static inline void set_motion_absolute(struct ActorObj *obj)
{
    u8 *flags = &obj->flags79;

    *flags = *flags | 0x20;
}

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

struct PoseBits6
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 high : 1;
} __attribute__((packed));

// The child takes over bits 5 and 6 of the flag byte at +0x7F of its part.
static inline void copy_part_flags(struct ActorObj *child, struct ActorPart *part)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)&part->sub8)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)&part->sub8)->bit5;
}

// The spawned child takes over the kind and two flag bits of its parent.
static inline void obj_child_flags(struct ActorObj *obj, struct ActorObj *child, u32 kind)
{
    ((struct Flags78Bits *)&child->flags78)->kind = kind >> 5;
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
}

void obj_wait_ready_action3(struct ActorObj *obj);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void sound_stop_song(u32 song);
void wait_for_index(struct ActorObj *obj);
u32 query_contact(struct ActorObj *obj);
u32 is_state_busy(struct ActorObj *obj);
u32 partner_link_update(struct ActorObj *obj, struct ActorObj *partner, u32 mode);
void obj_wait_ready_action2_next(struct ActorObj *obj);
void obj_action3_place_sprite(struct ActorObj *obj);
void obj_begin_chain(struct ActorObj *obj);
void obj_motion_fast_start(struct ActorObj *obj);
void obj_free_place_remove(struct ActorObj *obj);
void obj_free_clear_remove(struct ActorObj *obj);
void chain_obj_spawn_child_launch(struct ActorObj *obj);
void obj_begin_move_fixed_x(struct ActorObj *obj);
void obj_notify_action5_or_7(struct ActorObj *obj);
void obj_timer_action6_or_8(struct ActorObj *obj);
void chain_obj_index_wait_action4(struct ActorObj *obj);
void obj_pose_action_b(struct ActorObj *obj);
void chain_obj_wait_ready_action2(struct ActorObj *obj);
void obj_begin_linked_wait(struct ActorObj *obj);
void obj_timer_action_a_idle(struct ActorObj *obj);
void obj_timer_action5(struct ActorObj *obj);
void obj_timer_action6(struct ActorObj *obj);
void obj_timer_action6_spawn(struct ActorObj *obj);
void obj_spawn_child_11c(struct ActorObj *obj);
void obj_wait_ready_place(struct ActorObj *obj);
void obj_timer_place_a(struct ActorObj *obj);
void obj_action_e_idle(struct ActorObj *obj);
void obj_place_and_notify(struct ActorObj *obj);
void obj_release(struct ActorObj *obj);
void obj_index_wait_action5(struct ActorObj *obj);
void obj_motion_slow_start(struct ActorObj *obj);
void obj_timer_effect_b(struct ActorObj *obj);
void obj_action7_wait(struct ActorObj *obj);
void obj_arc_motion_step(struct ActorObj *obj);
void obj_counter_release(struct ActorObj *obj);
void obj_index_action5(struct ActorObj *obj);
void obj_list_remove(struct ActorObj *obj);
void obj_list_push_default(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_alloc_anim(struct ActorObj *obj);
u32 obj_query_part3(struct ActorObj *obj);
u32 obj_unlink_end(struct ActorObj *obj);
void obj_idle_action8(struct ActorObj *obj);
s32 chain_metric(struct ActorObj *obj);
void obj_list_push_arg(struct ActorObj *obj, u32 arg);
void obj_chain_cull(struct ActorObj *obj);
void chain_link_end(struct ActorObj *obj);
u32 obj_lookup_action1(struct ActorObj *obj, struct ActorObj *partner);
void obj_action_a_timer(struct ActorObj *obj);
void obj_sync_target_place(struct ActorObj *obj);
extern u8 gSys[];
u8 poll_spline_path(u32 buf, s32 *x, s32 *h);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
extern s32 gUnk_03000E40;
extern s32 gUnk_03000E44;
void obj_stop(struct ActorObj *obj);
void on_arrive(struct ActorObj *obj);
void heap_free_b(void *p);
extern u32 gUnk_03000E18;
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
void set_slot_value(u32 id, s32 value);
void start_motion(struct ActorObj *obj);
u32 lookup_slot(struct ActorObj *obj, struct ActorObj *partner);
void resolve_contact_action(struct ActorObj *owner, struct ActorObj *obj, u32 a, u32 b, u32 code);
u32 mt19937_next(void);

void obj_poll_anim(struct ActorObj *obj)
{
    s32 screen[3];
    s32 x;
    s32 y;

    /* Each frame takes the next point of the object's path (gUnk_03000E18, the anim
       record) into the object's position and places it on screen; when the path is
       done, frees the record and releases the object. */
    if (poll_spline_path(gUnk_03000E18, &gUnk_03000E40, &gUnk_03000E44) == 1)
    {
        x = gUnk_03000E40;
        obj->posX = x;
        y = gUnk_03000E44;
        obj->posY = y;
        screen[0] = x / 0x100;
        screen[1] = y / 0x100;
        screen[2] = obj->posH / 0x100;
        offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    }
    else
    {
        heap_free_b((void *)gUnk_03000E18);
        obj_release(obj);
    }
}

/* Contact handler (handler5C) of a child object: while query_contact finds a contact, returns it. Otherwise the
 * object switches to obj_free_place_remove, stops song 0x11C and returns 0. */
u32 obj_query_part3(struct ActorObj *obj)
{
    u32 contact = query_contact(obj);

    if (contact != 0)
    {
        return contact;
    }
    obj->state = obj_free_place_remove;
    sound_stop_song(0x11C);
    return 0;
}

/* End step of a child that was linked to its owner: unlinks it (partner_link_update mode 0xFF), switches it
 * to obj_free_clear_remove and stops the sound it played (song 0x11C). */
u32 obj_unlink_end(struct ActorObj *obj)
{
    partner_link_update(obj, obj->owner, 0xFF);
    obj->state = obj_free_clear_remove;
    sound_stop_song(0x11C);
    return 0;
}

/* Idle step for an object whose pose has flag 0x8 set: sets slot 0xD8 to -1, starts sprite action 8 and
 * moves the object to wait_for_index. Does nothing while the flag is clear. */
void obj_idle_action8(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        set_slot_value(0xD8, -1);
        sprite_set_action(obj, 8, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Starts the object's random action: param9C is 0 when its owner part has no slot (slot -1), 1 otherwise, and
 * paramA8 is a random 0-2. Then it waits for its place (obj_wait_ready_place). Returns 1 (done). */
u32 obj_random_action(struct ActorObj *obj)
{
    if (obj->owner->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->paramA8 = mt19937_next() % 3;
    obj->state = obj_wait_ready_place;
    return 1;
}

/* Ends the object's path animation once it has reached its place: spawns effect 0x12CD at its base
 * position (in whole units, /0x100), frees the path's anim record (gUnk_03000E18) and releases the object. */
void obj_free_place_remove(struct ActorObj *obj)
{
    effect_spawn_at(0x12CD, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    heap_free_b((void *)gUnk_03000E18);
    obj_release(obj);
}

/* Ends the object's path animation: spawns effect 0x12CD at its base position (in whole units, /0x100),
 * frees the path's anim record (gUnk_03000E18), and releases the object. */
void obj_free_clear_remove(struct ActorObj *obj)
{
    effect_spawn_at(0x12CD, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    obj->state = 0;
    heap_free_b((void *)gUnk_03000E18);
    obj_release(obj);
}

/* Waits until the object is no longer busy, then plays its place-ready action and effect (0x12A3 at its
 * base position, in 1/256 px units) and moves it on to obj_motion_slow_start. */
void obj_wait_ready_place(struct ActorObj *obj)
{
    if (is_state_busy(obj) == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        effect_spawn_at(0x12A3, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->state = obj_motion_slow_start;
    }
}

/* Once the pose has its flag 8 set, plays action 3 and starts a slow move (speed 0x200) to the fixed
 * point (0xC0, 0xD0) at the object's base height; then waits in obj_index_wait_action5. */
void obj_motion_slow_start(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->targetX = 0xC0 << 7;
        obj->targetY = 0xD0 << 7;
        obj->targetH = obj->baseH;
        set_motion_absolute(obj);
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = obj_index_wait_action5;
    }
}

/* Waiting state of the first object in a chain: once its index is 0, it plays action 4 or 5 (by
 * param9C) and moves on to obj_timer_action6_spawn after one frame. */
void obj_index_wait_action5(struct ActorObj *obj)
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
        obj->timer = 1;
        obj->state = obj_timer_action6_spawn;
    }
}

/* Counts the object's timer down each frame; when it runs out, plays action 6
   and sound 0xAE, then hands the object over to obj_spawn_child_11c. */
void obj_timer_action6_spawn(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            sprite_set_action(obj, 6, 0, 0);
            set_slot_value(0xAE, -1);
            obj->state = obj_spawn_child_11c;
        }
    }
}

/*
 * If the object's pose has flag 0x08 set, the object follows its owner's part: it moves to the
 * part's target plus (0x2000, 0x100), keeps its height, starts a motion at speed 0x100 and
 * action 4, sets slot 0x58 (on either side of the if/else), and moves to state obj_index_action5.
 */
void obj_motion_from_owner(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        struct ActorObj *owner = obj->owner;

        obj->targetX = owner->part->targetX + 0x2000;
        obj->targetY = owner->part->targetY + 0x100;
        obj->targetH = obj->baseH;
        set_motion_absolute(obj);
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 4, 0, 0);
        if (obj->param9C == 0)
        {
            set_slot_value(0x58, -1);
        }
        else
        {
            set_slot_value(0x58, -1);
        }
        obj->state = obj_index_action5;
    }
}

/* Waits for the pose's event flag (bit 3). With param9C == 0 the object hops 64 px to the left: it
   spawns a stand-in child (type 0x40F8) that flies there on a parabola 48 px high, spinning a quarter
   turn, hides itself off the map and waits for the child to land (obj_sync_target_place); sound 0x57.
   Otherwise it shows effect 0x129B, plays action 8 and goes on with obj_action_a_timer; sound 0x38. */
void chain_obj_spawn_child_launch(struct ActorObj *obj)
{
    struct ActorObj *child;
    s32 deltaX;
    s32 deltaY;
    s32 distance;
    s32 frames;
    s32 curve;

    if (obj->pose->flags & 8)
    {
        if (obj->param9C == 0)
        {
            effect_spawn_at(0x1296, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseH / 0x100, obj);
            child = obj_spawn(obj->part, 0x40F8, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100,
                              ((struct PoseBits6 *)&obj->pose->flip)->bit6, 1);
            obj->child = child;
            obj_child_flags(obj, child, 0x20);
            child->handler68 = on_arrive;
            child->unk6C = obj->unk6C;
            child->owner = obj->owner;
            obj_list_push_default(child);
            child->handler60 = (void (*)(struct ActorObj *))obj_lookup_action1;
            child->tag = obj->tag;
            child->posH = obj->posH + 0x800;
            child->baseH = child->posH;
            /* fly 64 px to the left, starting from its whole-pixel position */
            child->targetX = child->baseX - 0x4000;
            child->targetY = child->baseY;
            child->targetH = child->baseH;
            child->dx = child->baseX / 0x100;
            child->dy = child->baseY / 0x100;
            child->dh = child->baseH / 0x100;
            deltaX = child->targetX - ((s16)child->dx << 8);
            deltaY = child->targetY - ((s16)child->dy << 8);
            /* gMathRoutines starts with the integer square root */
            distance = ((s32 (*)(s32))gMathRoutines)(deltaX * deltaX + deltaY * deltaY);
            frames = distance / 0x133;
            /* height = 0x3000 - curve * (t - frames / 2)^2 (obj_arc_motion_step) */
            curve = 0x3000 / ((frames / 2) * (frames / 2));
            if (curve == 1)
                curve = 2;
            child->param9C = -curve;
            child->paramA0 = frames;
            child->paramA4 = deltaX;
            child->paramA8 = deltaY;
            child->timer = 0;
            child->state = obj_arc_motion_step;
            /* spin speed: a quarter turn over the flight */
            child->targetH = 0x4000 / frames;
            /* hide off the map until the child has landed */
            obj->targetX = obj->posX - 0x4000;
            obj->targetY = obj->posY;
            obj->posX = 0x10000;
            obj->baseX = 0x10000;
            obj->posY = 0x10000;
            obj->baseY = 0x10000;
            obj->state = obj_sync_target_place;
            set_slot_value(0x57, -1);
        }
        else
        {
            effect_spawn_at(0x129B, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseH / 0x100, obj);
            sprite_set_action(obj, 8, 0, 0);
            obj->state = obj_action_a_timer;
            set_slot_value(0x38, -1);
        }
    }
}

/* One frame of the parabolic flight set up by chain_obj_spawn_child_launch: spins the pose by
   targetH, moves linearly from the start pixel (dx, dy) by (paramA4, paramA8) over paramA0 frames,
   and sets the height to dh + 0x3000 + param9C * (t - frames / 2)^2 (param9C < 0, so it peaks
   mid-flight). On landing it plays sound 0x45 and removes and frees itself. */
void obj_arc_motion_step(struct ActorObj *obj)
{
    s32 fromMid;
    s32 drop;
    s32 peakH;

    obj->pose->counter0C += obj->targetH;
    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
    fromMid = (s16)obj->timer - obj->paramA0 / 2;
    drop = (fromMid * fromMid) * obj->param9C;
    peakH = ((s16)obj->dh << 8) + 0x3000;
    obj->posH = drop + peakH;
    obj->timer++;
    if ((s16)obj->timer > obj->paramA0)
    {
        set_slot_value(0x45, -1);
        obj_list_remove(obj);
        obj_release(obj);
    }
}

/* Looks up the contact slot between obj and partner. If none is found, the
 * partner is told to resolve the contact (action 0x13 when its slot is set,
 * 0x12 otherwise), obj switches to action 1, and obj waits 0x1E frames in
 * obj_counter_release before it moves on. */
u32 obj_lookup_action1(struct ActorObj *obj, struct ActorObj *partner)
{
    u32 status = lookup_slot(obj, partner);

    if (status != 0)
    {
        return status;
    }
    resolve_contact_action(partner, obj, obj->posX / 0x100, obj->posH / 0x100,
                           partner->part->slot != -1 ? 0x13 : 0x12);
    sprite_set_action(obj, 1, 0, 0);
    obj->targetX = 0x1E;
    obj->state = obj_counter_release;
    return 0;
}

void obj_action_a_timer(struct ActorObj *obj)
{
    /* Once the pose's active flag is set, play sprite action 0xA and wait 3 ticks
       in obj_timer_effect_b before the effect goes off. */
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->timer = 3;
        obj->state = obj_timer_effect_b;
    }
}

/* State while the object hides off the map: once its stand-in child has landed (no child left),
 * moves the object to its target spot, shows the landing effect and switches to action 6 and state obj_action7_wait. */
void obj_sync_target_place(struct ActorObj *obj)
{
    s32 landX;
    s32 landY;

    if (obj->child == 0)
    {
        landX = obj->targetX;
        obj->posX = landX;
        obj->baseX = landX;
        landY = obj->targetY;
        obj->posY = landY;
        obj->baseY = landY;
        effect_spawn_at(0x1296, landX / 0x100, landY / 0x100 + 2, obj->baseH / 0x100, obj);
        sprite_set_action(obj, 6, 0, 0);
        obj->state = obj_action7_wait;
    }
}

/* Once the object is index 0 of its chain, plays sprite action 5 and moves on to chain_obj_spawn_child_launch. */
void obj_index_action5(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = chain_obj_spawn_child_launch;
    }
}

/* Step handler: sets the object's param9C wait mode to 1 and switches it to the ready-wait state
 * (obj_wait_ready_action3). Returns 1 (step done). */
u32 unknown_part_steps_08064288(struct ActorObj *obj)
{
    obj->param9C = 1;
    obj->state = obj_wait_ready_action3;
    return 1;
}

/* Sets the object's wait mode (param9C) to 0 and moves it on to obj_wait_ready_action3. Returns 1 (step done). */
u32 sub_0806429C(struct ActorObj *obj)
{
    obj->param9C = 0;
    obj->state = obj_wait_ready_action3;
    return 1;
}

/* Counts down obj's wait (targetX) one frame at a time. When it runs out, the object's sub-part takes over
 * the arrival handler and its pending flag (unk6C). If the part's unkF6 is set, the object goes back to
 * obj_arc_motion_step with action 0; otherwise the sub-part stops and the object is released. */
void obj_counter_release(struct ActorObj *obj)
{
    s32 counter = obj->targetX - 1;

    obj->targetX = counter;
    if (counter <= 0)
    {
        struct ActorObj *sub = &obj->part->sub8;

        sub->handler68 = on_arrive;
        sub->unk6C = obj->unk6C;
        obj->unk6C = 0;
        if (sub->part->unkF6 != 0)
        {
            sprite_set_action(obj, 0, 0, 0);
            obj->state = obj_arc_motion_step;
        }
        else
        {
            obj_stop(sub);
            obj_release(obj);
        }
    }
}
