#include "global.h"
#include "structs.h"
#include "struct/wave_obj.h"
#include "actor/actor_motion.h"
#include "actor/wave.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"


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
