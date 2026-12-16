#ifndef GUARD_STRUCT_BODY_DATA_H
#define GUARD_STRUCT_BODY_DATA_H

#include "global.h"

struct BodyData
{
    u8 filler0[0x10 - 0x0];
    struct Sprite *group;
    u8 filler14[0x34 - 0x14];
    struct Body *member;
    struct Body *leader;
    u8 filler3C[0x40 - 0x3C];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler4C[0xD8 - 0x4C];
    s32 targetX; /* limitX, height, targetH: the home spot (x, y, height), 24.8 fixed point */
    s32 targetY;
    s32 targetZ;
    u8 fillerE4[0xEC - 0xE4];
    s16 pose; /* -1 / -2: first / second of a pair of BodyData 0x130 bytes apart; 0: empty */
    u8 fillerEE[0xF6 - 0xEE];
    s16 hp;
    u8 fillerF8[0x102 - 0xF8];
    s16 pow; /* attack */
    s16 defense; /* subtracted in the damage formula */
    u8 filler106[0x10A - 0x106];
    u16 powScale; /* attack multiplier, 0x100 = 1.0 */
    u16 defScale; /* defense multiplier, 0x100 = 1.0 */
    u8 filler10E[0x111 - 0x10E];
    u8 flags111;
    u8 filler112;
    u8 unk113;
    u32 poseVal; /* damage multiplier, 0x100 = 1.0; only used above 1.0 */
    u8 filler118[0x11E - 0x118];
    u16 flags;
};

#endif // GUARD_STRUCT_BODY_DATA_H
