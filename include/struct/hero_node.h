#ifndef GUARD_STRUCT_HERO_NODE_H
#define GUARD_STRUCT_HERO_NODE_H

#include "global.h"

struct HeroNode
{
    u16 x;
    u16 y;
    u8 filler4[0x8 - 0x4];
    struct HeroSprite *sprite;
    u8 fillerC[0xE - 0xC];
    u16 z;
};

#endif // GUARD_STRUCT_HERO_NODE_H
