#ifndef GUARD_STRUCT_SENSOR_H
#define GUARD_STRUCT_SENSOR_H

#include "global.h"

struct Sensor
{
    u8 filler0[0x8 - 0x0];
    u8 unk8;
    s8 kind;
    u8 fillerA[0x18 - 0xA];
    u16 unk18;
    u16 unk1A;
};

/* The actor's sensor area at Actor + 0x100: pixel bounds of the box the active entry must stand in. */
struct SensorBox
{
    u8 filler0[0x10 - 0x0];
    s16 unk10; /* unk10..unk16: the enemy's zone, left, top, right, bottom in 16 px tiles */
    s16 unk12;
    s16 unk14;
    s16 unk16;
    s16 unk18;
    s16 unk1A;
    s16 unk1C;
    u8 filler1E[0x38 - 0x1E];
    u16 minY;
    u16 maxY;
    u16 minX;
    u16 maxX;
};

#endif // GUARD_STRUCT_SENSOR_H
