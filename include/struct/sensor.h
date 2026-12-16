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

#endif // GUARD_STRUCT_SENSOR_H
