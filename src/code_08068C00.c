#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xF6 - 0xE4];
    s16 unkF6;
    u8 filler0F8[0x111 - 0xF8];
    u8 flags111;
};

struct ActorFlags79Bits
{
    u8 bit0 : 1;
    u8 low : 2;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 high : 2;
};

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

struct ActorObj
{
    u8 filler0[0x08];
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
    void (*callback)(struct ActorObj *);
    s32 link;
    u8 filler70[0x74 - 0x70];
    u8 byte74;
    u8 filler75[0x77 - 0x75];
    u8 flags77;
    u8 flags78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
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

// The spawned child takes over two flag bits of its parent.
static inline void obj_child_flags(struct ActorObj *obj, struct ActorObj *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
}

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
void obj_release(struct ActorObj *obj);
void obj_list_push_default(struct ActorObj *obj);
void start_motion(struct ActorObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
u32 mt19937_next(void);
void on_arrive(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_spawn_child_412b(struct ActorObj *obj);
void actor_start_pair(struct ActorObj *obj);
void sprite_drop_left(struct ActorObj *obj);
void sprite_slide_left(struct ActorObj *obj);
void actor_wait_child_then_move(struct ActorObj *obj);
void actor_timed_restart(struct ActorObj *obj);
void actor_announce_then_act(struct ActorObj *obj);
void actor_setup_part_wait(struct ActorObj *obj);
void actor_begin_action_c_or_f(struct ActorObj *obj);
void part_drift_right(struct ActorObj *obj);

/* State: once the child's timer is set, stops song 0x81, plays action 2 and parks the child off
 * screen (x = 0x100 px). Remembers its base position (px) in dx/dy and moves, at speed 0x166 and
 * at its base height, to 0x30-0x5F px (random) right of the owner's part target. Plays sound
 * 0x11B and waits in actor_announce_then_act. Both variants (paramA8) do the same. */
void obj_wait_child_then_place(struct ActorObj *obj)
{
    if ((s16)obj->child->timer != 0)
    {
        if (obj->paramA8 == 0)
            sound_stop_song(0x81);
        else
            sound_stop_song(0x81);
        sprite_set_action(obj, 2, 0, 0);
        obj->child->posX = 0x10000;
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        {
            u32 random = mt19937_next();

            obj->targetX = obj->owner->part->targetX + (((random % 0x30) + 0x30) << 8);
            obj->targetY = obj->owner->part->targetY;
        }
        obj->targetH = obj->baseH;
        ((struct ActorFlags79Bits *)&obj->flags79)->bit5 = 1;
        obj->motionSpeed = 0x166;
        obj->motionStart = 0;
        start_motion(obj);
        if (obj->paramA8 == 0)
            set_slot_value(0x11B, -1);
        else
            set_slot_value(0x11B, -1);
        obj->state = actor_announce_then_act;
    }
}

/* State: counts frames in timer and plays sound 0x63 at frame 30 (variant 0) or 10 (variant 1,
 * paramA8). Once the pose has finished (flag 8): stops song 0x11B, starts action 3 (variant 0, one
 * pass) or action 6 (variant 1, 3 passes, counted down in timer), places the child 0x22 px right of
 * the base and goes on with actor_timed_restart. */
void obj_timer_wave_state(struct ActorObj *obj)
{
    s32 frame = obj->timer + 1;

    obj->timer = frame;

    if (obj->paramA8 == 0)
    {
        if ((s16)frame == 30)
            set_slot_value(0x63, -1);
    }
    else
    {
        if ((s16)frame == 10)
            set_slot_value(0x63, -1);
    }
    if (obj->pose->flags & 8)
    {
        s32 variant;

        if (obj->paramA8 == 0)
            sound_stop_song(0x11B);
        else
            sound_stop_song(0x11B);
        variant = obj->paramA8;
        if (variant == 0)
        {
            sprite_set_action(obj, 3, 0, 0);
            obj->timer = variant;
        }
        else
        {
            sprite_set_action(obj, 6, 0, 0);
            obj->timer = 3;
        }
        obj->child->posX = obj->baseX + (0x22 << 8);
        obj->child->posY = obj->baseY;
        obj->state = actor_timed_restart;
    }
}

/*
 * State: once the pose has finished (flag 8), play the attack for the
 * actor's variant (paramA8): spawn its effect at the base and a projectile
 * 0x17 px left, 1 px down and 0x10 up, linked after obj's child, that slides
 * left (variant 0: action 5, effect 0x1C73, object 0x412C, slot 0x85) or
 * drops left (variant 1: action 8, effect 0x1C7A, object 0x412D, slot 0x86).
 * Then wait for the child before moving.
 */
void actor_start_pair(struct ActorObj *obj)
{
    struct ActorObj *shot;

    if (obj->pose->flags & 8)
    {
        if (obj->paramA8 == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
            effect_spawn_at(0x1C73, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseH / 256, obj);
            shot = obj_spawn(obj->part, 0x412C, obj->baseX / 256 - 0x17, obj->baseY / 256 + 1,
                             obj->baseH / 256 + 0x10, ((u32)obj->pose->unk11 << 25) >> 31, 1);
            obj->child->child = shot;
            ((struct Flags78Bits *)&shot->flags78)->kind = 1;
            obj_child_flags(obj, shot);
            shot->callback = on_arrive;
            shot->link = obj->link;
            shot->owner = obj->owner;
            shot->byte74 = obj->byte74;
            obj_list_push_default(shot);
            shot->state = sprite_slide_left;
            set_slot_value(0x85, -1);
        }
        else
        {
            sprite_set_action(obj, 8, 0, 0);
            effect_spawn_at(0x1C7A, obj->baseX / 256, obj->baseY / 256, obj->baseH / 256, obj);
            shot = obj_spawn(obj->part, 0x412D, obj->baseX / 256 - 0x17, obj->baseY / 256 + 1,
                             obj->baseH / 256 + 0x10, ((u32)obj->pose->unk11 << 25) >> 31, 1);
            obj->child->child = shot;
            ((struct Flags78Bits *)&shot->flags78)->kind = 1;
            obj_child_flags(obj, shot);
            shot->callback = on_arrive;
            shot->link = obj->link;
            shot->owner = obj->owner;
            shot->byte74 = obj->byte74;
            obj_list_push_default(shot);
            shot->state = sprite_drop_left;
            set_slot_value(0x86, -1);
        }
        obj->state = actor_wait_child_then_move;
    }
}

/* Moves the sprite left (0x133 per frame) while its height falls by 0x100 per frame down to 0x800, where it
 * switches to action 1. The object is released once it is 32 pixels past the left edge. */
void sprite_drop_left(struct ActorObj *obj)
{
    s32 height;

    obj->posX += -0x133;
    height = obj->posH;
    if (height > 0x800)
    {
        height += -0x100;
        obj->posH = height;
        if (height <= 0x800)
        {
            obj->posH = 0x800;
            sprite_set_action(obj, 1, 0, 0);
        }
    }
    if (obj->posX / 0x100 <= -0x20)
        obj_release(obj);
}

/* Moves the sprite 0x233 (8.8 fixed point) to the left each frame, and releases it once its
   whole-pixel X is 32 or more pixels past the left edge. */
void sprite_slide_left(struct ActorObj *obj)
{
    s32 x = obj->posX + -0x233;

    obj->posX = x;
    if (x / 0x100 <= -0x20)
        obj_release(obj);
}

/* While the timer is 0, slides the object left by 0x200 a frame (posX is 8.8 fixed point). Once its
 * x is at or left of targetX, the timer is set to 1 and the slide stops. */
void actor_slide_left_to_target(struct ActorObj *obj)
{
    s16 timer = obj->timer;

    if (timer == 0)
    {
        s32 newX = obj->posX + -0x200;

        obj->posX = newX;
        if (obj->targetX >= newX)
            obj->timer = 1;
    }
}

/* Waits until the child has no child of its own, then resets the child's x, aims the actor at its
 * start point (dx, dy, baseH, in 8.8 fixed point) and starts the motion; then waits for the part to finish. */
void actor_wait_child_then_move(struct ActorObj *obj)
{
    u32 grandchild = (u32)obj->child->child;

    if (grandchild == 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->child->posX = 0x10000;
        obj->targetX = obj->dx << 8;
        obj->targetY = obj->dy << 8;
        obj->targetH = obj->baseH;
        ((struct ActorFlags79Bits *)&obj->flags79)->bit5 = 1;
        obj->motionSpeed = 0x166;
        obj->motionStart = grandchild;
        start_motion(obj);
        obj->state = actor_setup_part_wait;
    }
}

/* Once the pose's animation is done (pose flags bit 3), counts the timer down. When it runs out,
   plays sprite action 4 (or 7 when paramA8 is set) and goes on to actor_start_pair. */
void actor_timed_restart(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        s32 left = --obj->timer << 16;

        if (left <= 0)
        {
            if (obj->paramA8 == 0)
                sprite_set_action(obj, 4, 0, 0);
            else
                sprite_set_action(obj, 7, 0, 0);
            obj->state = actor_start_pair;
        }
    }
}

/* For the object at index 0: stops song 0x11B, starts action 0xB or 0xE depending on paramA8 (0 picks
 * 0xB), and switches to actor_begin_action_c_or_f. */
void actor_announce_then_act(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        if (obj->paramA8 == 0)
            sound_stop_song(0x11B);
        else
            sound_stop_song(0x11B);
        if (obj->paramA8 == 0)
            sprite_set_action(obj, 0xB, 0, 0);
        else
            sprite_set_action(obj, 0xE, 0, 0);
        obj->state = actor_begin_action_c_or_f;
    }
}

/* Mode 1 init: sets the paramA8 flag (obj_spawn_child_412b checks it to pick the
 * set_slot_value branch) and hands the actor over to obj_spawn_child_412b. Returns 1 (done). */
u32 unknown_part_steps_080691a8(struct ActorObj *obj)
{
    obj->paramA8 = 1;
    obj->state = obj_spawn_child_412b;
    return 1;
}

/* Mode 0 init: clears the paramA8 flag, and if no param9C mode is set yet, starts mode 2 with a 0x30 countdown in paramA0. Then hands the actor over to obj_spawn_child_412b. Returns 1 (done). */
u32 actor_init_mode0(struct ActorObj *obj)
{
    obj->paramA8 = 0;
    if (obj->param9C == 0)
    {
        obj->param9C = 2;
        obj->paramA0 = 0x30;
    }
    obj->state = obj_spawn_child_412b;
    return 1;
}

// First-part setup: plays action 0, puts the child 0x2200 right of the base position (same y)
// with part_drift_right as its state, then clears this object's state. Only runs for index 0.
void actor_setup_part_wait(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->child->posX = obj->baseX + 0x2200;
        obj->child->posY = obj->baseY;
        obj->child->state = part_drift_right;
        obj->state = 0;
    }
}
