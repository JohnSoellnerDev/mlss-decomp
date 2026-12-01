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

extern u32 gUnk_03000E18;
extern s16 gUnk_03000E48[][2];
extern const s16 gAnimOffsetTableA[][4][2];
extern const s16 gAnimTableSpeed[];
extern const u8 gHeapTagAnimBuf[];
void *heap_alloc2(u32 size, u32 a, const void *tag, u32 c);
void *clear_anim_record(void *block);
void init_anim_record(u32 rec, void *points, u16 count, s16 c);
void obj_poll_anim(struct ActorObj *obj);
/* Starts the object's animation: a new anim record (gUnk_03000E18) is set up with five points, the base
 * position (in 1/256 units) and four points offset from the owner's part target, picked by paramA8. The
 * object then polls that record in obj_poll_anim. */
void obj_alloc_anim(struct ActorObj *obj)
{
    s32 i;

    gUnk_03000E18 = (u32)clear_anim_record(heap_alloc2(0x10, 0, gHeapTagAnimBuf, 0));
    gUnk_03000E48[0][0] = obj->baseX / 0x100;
    gUnk_03000E48[0][1] = obj->baseY / 0x100;
    for (i = 1; i <= 4; i++)
    {
        gUnk_03000E48[i][0] = obj->owner->part->targetX / 0x100 + gAnimOffsetTableA[obj->paramA8][i - 1][0];
        gUnk_03000E48[i][1] = obj->owner->part->targetY / 0x100 + gAnimOffsetTableA[obj->paramA8][i - 1][1];
    }
    init_anim_record(gUnk_03000E18, gUnk_03000E48, 5, gAnimTableSpeed[obj->paramA8]);
    obj->state = obj_poll_anim;
}
