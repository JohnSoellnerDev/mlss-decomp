#ifndef GUARD_STRUCT_RESULT_OWNER_H
#define GUARD_STRUCT_RESULT_OWNER_H

#include "global.h"

struct Figure;
struct ModeBlock;
struct Sprite;

/* Task owner used by battle result screen and hero stat-up state machines. */
struct ResultOwner
{
    u32 unk0;
    void (*state)(struct ResultOwner *);
    struct Sprite *sprite;
    struct ActorPart *fig;
    s16 timer;
    s16 posX;
    s16 posY;
    s16 index;
    s16 scrollStep;
    u8 filler1A[0x38 - 0x1A];
    s32 baseX;
    s32 baseY;
    u8 filler40[0x6C - 0x40];
    struct ModeBlock *block;
};

#endif /* GUARD_STRUCT_RESULT_OWNER_H */
