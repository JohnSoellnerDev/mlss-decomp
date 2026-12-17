#include "global.h"
#include "ram_routines.h"
#include "struct/action_record.h"
#include "struct/action_obj.h"
#include "struct/action_flag_bits.h"
#include "struct/layout_node.h"
#include "struct/layout_offsets.h"
#include "struct/action_part.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "scene/scene_obj_states.h"

struct AngleStep
{
    u16 step[4]; /* per orbit slot (obj->dirY) */
};

extern const struct AngleStep gAngleStepTable[];
extern const u16 gWaveSlotTable[];

void sound_stop_song(u32 song);
void set_slot_value(u32 id, s32 value);
extern const u16 gLevelLimitTable[][4];
extern u8 *gWorld;

/* Once the orbit progress passes the current slot's limit, stops that slot's song, moves on to the
   next slot (starting its song) and takes the next slot's angle step, signed by the direction. */
static inline void wave_next_slot(struct ActionObj *obj, s32 progress)
{
    if (progress > (gLevelLimitTable[obj->variant][obj->dirY] << 8))
    {
        if (gWaveSlotTable[obj->dirY] != 0)
        {
            sound_stop_song(gWaveSlotTable[obj->dirY]);
        }
        obj->dirY++;
        if (gWaveSlotTable[obj->dirY] != 0)
        {
            set_slot_value(gWaveSlotTable[obj->dirY], -1);
        }
        obj->accum = gAngleStepTable[obj->variant].step[obj->dirY] * (obj->scale * 2 - 1);
    }
}

/* One frame of the wave's first phase: moves the wave along its orbit, places the next wave slot (the direction depends on the scale sign), and when the 16.16 timer wraps counts a wave cycle; after six cycles the wave is removed and hands over to obj_wave_step_b. Spawns the wave's ring effect every few frames. */
void obj_wave_step_a(struct ActionObj *obj)
{
    u32 effect;
    s32 angle;

    obj_update_orbit_pos((struct SceneObj *)obj);
    if (obj->scale != 0)
    {
        if (obj->dirY <= 2)
        {
            wave_next_slot(obj, (obj->counter << 16) + obj->effectTimer);
        }
    }
    else
    {
        if (obj->dirY <= 2)
        {
            wave_next_slot(obj, (obj->counter << 16) - obj->effectTimer);
        }
    }
    if ((u32)(obj->effectTimer + 0xFFFF) > 0x1FFFE)
    {
        obj->effectTimer -= obj->effectTimer / 0x10000 * 0x10000;
        obj->counter++;
        if (obj->counter > 5)
        {
            effect_spawn_at(0x2697, obj->dirX / 2 + 0x19, 0x6C, 0, NULL);
            obj_list_remove((struct SpriteObj *)obj);
            obj->level = 0;
            obj->counter = 0;
            obj->accum = (obj->scale * 2 - 1) * 0x300;
            ((struct ActionFlagBits *)&gWorld[0x2BF])->bit0 = 0;
            obj->state = (void (*)(struct ActionObj *))obj_wave_step_b;
            set_slot_value(0x116, -1);
        }
    }
    if (obj->motionSpeed == 0)
    {
        angle = (obj->effectTimer / 0x100) & 0xFF;
        effect = 0x2680;
        if (angle <= 0x7F)
        {
            effect -= 9;
        }
        effect_spawn_at(effect, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, (struct ActorObj *)obj);
        obj->motionSpeed = 4;
    }
    obj->motionSpeed--;
}
