#include "global.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
};

u32 mt19937_next(void);
u32 rand_below(u32 n, u32 rnd);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 id, s32 value);
void set_world_flag0(u8 flag);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void start_motion(struct ActorObj *obj);
void obj_random_move_b(struct ActorObj *obj);
void obj_wait_index_then_slot84(struct ActorObj *obj);
void obj_wait_index_release_data(struct ActorObj *obj);

/*
 * State: clears world flag 0, plays action 2 and mirrors the sprite, then on a coin flip
 * (rand_below(1) is 0 or 1) either goes on to obj_random_move_b, or starts a move at speed 0x400
 * to the right, to the point at screen X 0x110 (just off the right edge) at the data's height and
 * depth, and goes on to obj_wait_index_release_data.
 */
void obj_random_move_start(struct ActorObj *obj)
{
    struct ActorPart *data;
    u8 *flags;
    s32 screenX;
    s32 screenY;
    s32 screenH;
    s32 v;
    s32 dist;
    s32 coin;
    struct ActorPose *pose;
    s32 poseFlags;
    s32 mirror;
    s32 cleared;

    set_world_flag0(0);
    sprite_set_action(obj, 2, 0, 0);
    /* toggle the sprite's mirror bit (byte11 bit 6) */
    pose = obj->pose;
    poseFlags = pose->unk11;
    mirror = ((u32)poseFlags << 25) >> 31;
    mirror = mirror ^ 1;
    mirror = mirror << 6;
    cleared = -0x41 & poseFlags;
    cleared = cleared | mirror;
    pose->unk11 = cleared;
    set_slot_value(0x82, -1);
    coin = rand_below(1, mt19937_next());
    if (coin != 0)
    {
        obj->state = obj_random_move_b;
    }
    else
    {
        /* the data's target, in pixels, on the screen */
        data = obj->part;
        v = data->targetX;
        if (v < 0)
        {
            v += 0xff;
        }
        screenX = v >> 8;
        v = data->targetY;
        if (v < 0)
        {
            v += 0xff;
        }
        screenY = v >> 8;
        v = data->targetH;
        if (v < 0)
        {
            v += 0xff;
        }
        screenH = v >> 8;
        offset_three_words_camera(&screenX, &screenY, &screenH, 0);
        dist = 0x110 - screenX;
        obj->targetX = obj->part->targetX + dist * 0x100;
        obj->targetY = obj->part->targetY;
        obj->targetH = obj->part->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x400;
        obj->motionStart = coin;
        start_motion(obj);
        obj->state = obj_wait_index_release_data;
    }
}

/*
 * State: starts a move at speed 0x400 to a random point to the right of the data's target, at most as
 * far as the screen's right edge (screen X 0xF0), at the data's height and depth, and goes on to
 * obj_wait_index_then_slot84.
 */
void obj_random_move_b(struct ActorObj *obj)
{
    struct ActorPart *data;
    u8 *flags;
    s32 screenX;
    s32 screenY;
    s32 screenH;
    s32 v;
    s32 maxDist;

    /* the data's target, in pixels, on the screen */
    data = obj->part;
    v = data->targetX;
    if (v < 0)
    {
        v += 0xff;
    }
    screenX = v >> 8;
    v = data->targetY;
    if (v < 0)
    {
        v += 0xff;
    }
    screenY = v >> 8;
    v = data->targetH;
    if (v < 0)
    {
        v += 0xff;
    }
    screenH = v >> 8;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);
    maxDist = 0xf0 - screenX;
    obj->targetX = obj->part->targetX + rand_below(maxDist, mt19937_next()) * 0x100;
    obj->targetY = obj->part->targetY;
    obj->targetH = obj->part->targetH;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion(obj);
    obj->state = obj_wait_index_then_slot84;
}

/*
 * State: waits until the timer goes negative, then starts a move at speed 0x400 to the right, to the
 * point at screen X 0x110 (just off the right edge) at the data's height and depth, plays action 2
 * and goes on to obj_wait_index_release_data.
 */
void obj_wait_then_move_screen(struct ActorObj *obj)
{
    struct ActorPart *data;
    u8 *flags;
    s32 screenX;
    s32 screenY;
    s32 screenH;
    s32 v;
    s32 dist;

    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        /* the data's target, in pixels, on the screen */
        data = obj->part;
        v = data->targetX;
        if (v < 0)
        {
            v += 0xff;
        }
        screenX = v >> 8;
        v = data->targetY;
        if (v < 0)
        {
            v += 0xff;
        }
        screenY = v >> 8;
        v = data->targetH;
        if (v < 0)
        {
            v += 0xff;
        }
        screenH = v >> 8;
        offset_three_words_camera(&screenX, &screenY, &screenH, 0);
        dist = 0x110 - screenX;
        obj->targetX = obj->part->targetX + dist * 0x100;
        obj->targetY = obj->part->targetY;
        obj->targetH = obj->part->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_wait_index_release_data;
    }
}
