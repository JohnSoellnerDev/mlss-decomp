#ifndef GUARD_STRUCT_CT_OBJ_H
#define GUARD_STRUCT_CT_OBJ_H

#include "global.h"

struct CtObj
{
    u8 filler0;
    s8 unk1;
    u8 unk2;
    u8 filler3;
    s16 mode4;
    u8 filler6[0xC - 0x6];
    s32 x;
    s32 y;
    s32 z;
    s32 zStep;
    u8 filler1C[0x26 - 0x1C];
    u8 bits26;
    u8 filler27[0x2C - 0x27];
    s16 unk2C;
    u8 filler2E[0x34 - 0x2E];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 zVel;
    u8 filler44[0x4E - 0x44];
    u8 bits4E;
    u8 filler4F[0x54 - 0x4F];
    u8 group;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 type20E;
    u8 flags20F;
    u8 filler210[0x214 - 0x210];
    u16 bits214;
    u8 flags216;
    u8 filler217[0x239 - 0x217];
    u8 unk239;
    u8 filler23A[0x23E - 0x23A];
    s16 unk23E;
    u8 filler240[0x242 - 0x240];
    u16 unk242;
    u16 unk244;
    u8 filler246[0x258 - 0x246];
    s32 unk258;
    s32 unk25C;
    s16 unk260;
    u8 filler262[0x270 - 0x262];
    s16 offsetY;
    u16 width;
    u8 filler274[0x276 - 0x274];
    u16 height;
    u8 filler278[0x284 - 0x278];
    s32 boxX;
    s32 boxY;
    s32 boxZ;
    u8 filler290[0x294 - 0x290];
    struct CtSprite *sprite294;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;
    u8 filler2B6[0x338 - 0x2B6];
    struct CtVtable *vt338;
    u8 link;
    u8 link33D;
    u8 filler33E[0x340 - 0x33E];
    u8 state;
    u8 prevState;
    s8 unk342;
    u8 filler343;
    struct CtObj *partner;
    u8 filler348[0x350 - 0x348];
    u8 mask350;
    u8 filler351;
    u8 mode352;
    u8 flags353;
    u8 filler354;
    u8 count355;
    u8 filler356[0x358 - 0x356];
    u8 flags358;
    u8 flags359;
    u8 filler35A;
    u8 flags35B;
    s32 unk35C;
    u8 filler360[0x368 - 0x360];
    struct CtAnim *anim368;
    struct CtAux *aux36C;
    u8 filler370[0x388 - 0x370];
    struct CtObj *held388;
};

#endif // GUARD_STRUCT_CT_OBJ_H
