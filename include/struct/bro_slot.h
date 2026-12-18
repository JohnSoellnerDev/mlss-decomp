#ifndef GUARD_STRUCT_BRO_SLOT_H
#define GUARD_STRUCT_BRO_SLOT_H

#include "global.h"

/* One of the pair's two slots (SceneObj + 0x20C), one per bro; build_scene_children points
 * the bro's ptr368 at its own. */
struct BroSlot
{
    u8 unk0;
    u8 filler1;
    u8 unk2;
    u8 filler3;
    u16 unk4;
    u16 unk6;
    void *ptrA;
    void *ptrB;
    u8 unk10;
    u8 unk11;
    u8 unk12[4];
    u8 unk16 : 7;
    u8 flag16 : 1;
    u8 filler17;
};

#endif // GUARD_STRUCT_BRO_SLOT_H
