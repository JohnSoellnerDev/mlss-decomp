#include "global.h"

struct WavePose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
};

struct WavePart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
    u8 filler0EE[0xF6 - 0xEE];
    s16 cursorX;
    s16 cursorY;
};

struct WaveObj
{
    u8 filler0[0x8];
    struct WavePose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x28 - 0x1C];
    struct WavePart *part;
    struct WaveObj *owner;
    struct WavePart *link;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct WaveObj *);
    u8 filler50[0x58 - 0x50];
    void (*cb58)(struct WaveObj *);
    void (*cb5C)(struct WaveObj *);
    void (*cb60)(struct WaveObj *);
    u8 filler64[0x68 - 0x64];
    void (*cb68)(struct WaveObj *);
    s32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 unk75;
    u8 filler76[0x79 - 0x76];
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    u8 filler7E[0x7F - 0x7E];
    u8 unk7F;
    u32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;    /* start_motion's target height; while throwing, the launches still to come */
    u8 filler90[0x9C - 0x90];
    s32 counter;
    s32 param0;
    s32 param4;
    s32 select;
    s16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
    u16 unkB4;
    s16 unkB6;
    u16 unkB8;
    s16 unkBA;
};

void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
void obj_release(void *obj);
void start_motion(struct WaveObj *obj);
void obj_index_wait_end(struct WaveObj *obj);
void random_launch_step(struct WaveObj *obj);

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
            obj->targetH--;
            if (obj->targetH <= 0)
            {
                sprite_set_action(obj, 0x28, 0, 0);
                obj->targetX = obj->part->targetX;
                obj->targetY = obj->part->targetY;
                obj->targetH = obj->part->targetH;
                obj->motionSpeed = 0x180;
                flags = &obj->flags;
                *flags |= 0x20; /* start_motion: targetX/Y/H are a position, not an offset */
                obj->motionStart = 0;
                start_motion(obj);
                next = obj_index_wait_end;
            }
            else
            {
                sprite_set_action(obj, 0x25, 0, 0);
                next = random_launch_step;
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
        obj_release(obj);
    }
    else if (obj->timer >= obj->param0 / 2 && obj->h <= 0)
    {
        obj->h = 0;
        obj->timer = 0;
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
    }
}
