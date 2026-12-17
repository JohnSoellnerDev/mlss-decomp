#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "actor/chain.h"
#include "system/agb_main.h"
#include "struct/actor.h"
#include "struct/actor_part.h"

extern u32 gUnk_03000E18;
extern s16 gUnk_03000E48[][2];
extern const s16 gAnimOffsetTableA[][4][2];
extern const s16 gAnimTableSpeed[];
extern const u8 gHeapTagAnimBuf[];
void *clear_anim_record(void *block);
void init_anim_record(u32 rec, void *points, u16 count, s16 c);
/* Starts the object's animation: a new anim record (gUnk_03000E18) is set up with five points, the base
 * position (in 1/256 units) and four points offset from the owner's part target, picked by paramA8. The
 * object then polls that record in obj_poll_anim. */
void obj_alloc_anim(struct Actor *obj)
{
    s32 i;

    gUnk_03000E18 = (u32)clear_anim_record(heap_alloc2(0x10, 0, gHeapTagAnimBuf, 0));
    gUnk_03000E48[0][0] = obj->baseX / 0x100;
    gUnk_03000E48[0][1] = obj->baseY / 0x100;
    for (i = 1; i <= 4; i++)
    {
        gUnk_03000E48[i][0] = (obj->owner)->part->targetX / 0x100 + gAnimOffsetTableA[obj->paramA8][i - 1][0];
        gUnk_03000E48[i][1] = (obj->owner)->part->targetY / 0x100 + gAnimOffsetTableA[obj->paramA8][i - 1][1];
    }
    init_anim_record(gUnk_03000E18, gUnk_03000E48, 5, gAnimTableSpeed[obj->paramA8]);
    obj->state = (void (*)(struct Actor *))obj_poll_anim;
}
