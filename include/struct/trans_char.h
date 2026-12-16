#ifndef GUARD_STRUCT_TRANS_CHAR_H
#define GUARD_STRUCT_TRANS_CHAR_H

#include "global.h"

struct TransChar
{
    struct SpriteObj *sprite;
    s32 posX;
    s32 posY;
    s32 prevX;
    s32 prevY;
    s16 speedX;
    u8 filler16[0x18 - 0x16];
    u16 vspd;
    u8 filler1A[0x24 - 0x1A];
    u8 state;
    u8 unk25;
    u8 filler26[0x30 - 0x26];
    const struct TransClass *klass;
    u8 filler34[0x36 - 0x34];
    u16 flags36;
    u8 filler38[0x44 - 0x38];
    s32 groundY; /* the view's ground height under posX, 8.8 (transition_setup) */
};

#endif // GUARD_STRUCT_TRANS_CHAR_H
