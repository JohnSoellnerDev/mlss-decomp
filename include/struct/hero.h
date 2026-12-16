#ifndef GUARD_STRUCT_HERO_H
#define GUARD_STRUCT_HERO_H

#include "global.h"
#include "struct/hero_body.h"

struct Hero
{
    struct Hero *next;
    u32 exp : 24;
    u32 hi4 : 8;
    struct HeroBody body;
    u8 fillerD8[0xE4 - 0xD8];
    struct HeroExt *ext;
    u8 fillerE8[0xF0 - 0xE8];
    struct HeroSlot *slot;
    u8 fillerF4[0x110 - 0xF4];
    u8 flags110;
    u8 filler111[0x114 - 0x111];
};

#endif // GUARD_STRUCT_HERO_H
