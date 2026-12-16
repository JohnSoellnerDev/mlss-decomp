#include "global.h"
#include "structs.h"
#include "struct/wave_obj.h"

void sound_stop_song(u32 song);
void actor_wave_steps(struct WaveObj *obj);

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
