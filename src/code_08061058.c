#include "global.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"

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
    u8 filler2[0x11E - 0xEE];
    u16 unk11E;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 id, s32 value);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
void obj_timer_down_action7_then_idle(struct ActorObj *obj);

/* One frame of a jump along an arc: x and y go linearly from the start point by (paramA4,
 * paramA8) over paramA0 frames, the height follows a parabola around its middle frame. When the
 * arc is over it plays sound 0xD8, lands (action 6, effect 0x120A at the base point) and waits 18
 * frames in obj_timer_down_action7_then_idle. */
void obj_arc_step_timer(struct ActorObj *obj)
{
    s32 hOffset = 0x1000;
    s32 fromMiddle;
    s32 fromMiddleSq;

    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
    fromMiddle = (s16)obj->timer - obj->paramA0 / 2;
    fromMiddleSq = fromMiddle * fromMiddle;
    obj->posH = obj->param9C * fromMiddleSq + ((s16)obj->dh * 0x100 + hOffset);
    obj->timer++;
    if ((s16)obj->timer > obj->paramA0)
    {
        set_slot_value(0xD8, -1);
        obj->timer = 18;
        sprite_set_action(obj, 6, 0, 0);
        effect_spawn_at(0x120A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->state = obj_timer_down_action7_then_idle;
    }
}

/* gUnk_03000E18: the anim record the build path is played from (gBuildAnimRecord). */
extern u32 gUnk_03000E18;
/* gUnk_03000E28: the path's 5 points as (x, y) pixel pairs (gBuildAnimPoints). */
extern s16 gUnk_03000E28[][2];
extern const s16 gAnimOffsetTable[][4][2];
extern const u8 gHeapTagAnimRecord[];
void *heap_alloc2(u32 size, u32 a, const void *tag, u32 c);
void *clear_anim_record(void *block);
void init_anim_record(u32 rec, void *points, u16 count, s16 c);
void obj_poll_anim_buffer(struct ActorObj *obj);
/* Runs when the object's build timer runs out: sets up the 5-point path (its own base point, then four points
 * around its owner's target, offset by gAnimOffsetTable) in gUnk_03000E28, starts it on a new anim record in
 * gUnk_03000E18, and switches the object to polling that record. */
void obj_timer_end_build_anim_record(struct ActorObj *obj)
{
    s32 i;

    if ((s16)--obj->timer <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->paramA4 = 0;
        set_slot_value(0xD8, -1);
        gUnk_03000E18 = (u32)clear_anim_record(heap_alloc2(0x10, 0, gHeapTagAnimRecord, 0));
        gUnk_03000E28[0][0] = obj->baseX / 0x100;
        gUnk_03000E28[0][1] = obj->baseY / 0x100;
        for (i = 1; i <= 4; i++)
        {
            gUnk_03000E28[i][0] = obj->owner->part->targetX / 0x100 + gAnimOffsetTable[obj->paramA8][i - 1][0];
            gUnk_03000E28[i][1] = obj->owner->part->targetY / 0x100 + gAnimOffsetTable[obj->paramA8][i - 1][1];
        }
        init_anim_record(gUnk_03000E18, gUnk_03000E28, 5, 0x100);
        obj->state = obj_poll_anim_buffer;
    }
}
