#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler1[0xEC - 0xE4];
    s16 slot;
    u8 filler2[0x11E - 0xEE];
    u16 unk11E;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 id, s32 value);
void obj_list_push_default(struct ActorObj *obj);
void on_arrive(struct ActorObj *obj);
u32 obj_lookup_part_to_drift(struct ActorObj *obj, u32 arg);
void obj_wave_drift(struct ActorObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
void obj_timer_clear_slot_action6_alt(struct ActorObj *obj);

/*
 * Once the pose's flags bit 3 is set, counts timer down; at 0 plays action 5 and sound 0xD2,
 * sets handler68 to on_arrive and handler58 to obj_lookup_part_to_drift, clears mode bits 5-6,
 * pushes the object on the default list and starts the swing of obj_wave_drift: the x radius
 * (targetX) is the distance from baseX to the centre (80 px when dx is set, else 48 px), the
 * y radius (targetY) 18, phase 0, first effect in 10 frames.
 */
void obj_timer_exit_left(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        u16 *timer;
        s32 left;

        left = --obj->timer << 16;
        timer = &obj->timer;
        if (left <= 0)
        {
            sprite_set_action(obj, 5, 0, 0);
            set_slot_value(0xD2, -1);
            obj->handler68 = on_arrive;
            ((struct ActorModeBits *)&obj->flags77)->bit6 = 0;
            ((struct ActorModeBits *)&obj->flags77)->bit5 = 0;
            obj_list_push_default(obj);
            obj->handler58 = (void (*)(struct ActorObj *))obj_lookup_part_to_drift;
            if (obj->dx != 0)
            {
                obj->targetX = (obj->baseX - 0x5000) / 0x100;
            }
            else
            {
                obj->targetX = (obj->baseX - 0x3000) / 0x100;
            }
            obj->targetY = 18;
            obj->targetH = 0;
            *timer = 10;
            obj->state = obj_wave_drift;
        }
    }
}

/*
 * Swings the object around a centre on an ellipse: x = centre + cos * targetX,
 * y = 108 px + sin * targetY (sine table 1.0 = 0x1000, positions 8.8 fixed point),
 * the low byte of phase being the angle; the centre is x 80 px when dx is set, else
 * 48 px. Every 10 frames spawns effect 0x20F5 (phase past 0x80) or 0x20EC at the base.
 * phase grows by paramA4 per frame; once |phase| passes paramA0 * 256 the object
 * stops at x 120 px (dx set) or 88 px, y 108 px, and waits 45 frames in
 * obj_timer_clear_slot_action6_alt.
 */
void obj_wave_drift(struct ActorObj *obj)
{
    s32 remaining;
    s32 limit;

    remaining = --obj->timer << 16;
    if (remaining <= 0)
    {
        if (obj->targetH > 0x80)
        {
            effect_spawn_at(0x20F5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        }
        else
        {
            effect_spawn_at(0x20EC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        }
        obj->timer = 10;
    }

    if (obj->dx != 0)
    {
        obj->posX = (gCosineTable[*(u8 *)&obj->targetH] / 0x40) * obj->targetX + 0x5000;
    }
    else
    {
        obj->posX = (gCosineTable[*(u8 *)&obj->targetH] / 0x40) * obj->targetX + 0x3000;
    }
    obj->posY = (gSineTable[*(u8 *)&obj->targetH] / 0x40) * obj->targetY + 0x6C00;

    obj->targetH += obj->paramA4;
    limit = obj->paramA0 << 8;
    if (obj->targetH > limit || obj->targetH < -limit)
    {
        if (obj->dx != 0)
        {
            obj->posX = 0x7800;
        }
        else
        {
            obj->posX = 0x5800;
        }
        obj->posY = 0x6C00;
        obj->timer = 0x2D;
        obj->state = obj_timer_clear_slot_action6_alt;
    }
}
