#ifndef GUARD_STRUCT_SCENE_SLOT_H
#define GUARD_STRUCT_SCENE_SLOT_H

#include "global.h"

/* One entry of a zone list: the object it tests, its flags, its box and the list entry
 * it's tied to (index), plus a second box with its own index (the oriented test). */
struct SceneSlot
{
    struct FieldObj *obj;
    u16 unk4;
    u16 unk6;
    u8 filler8[0xB - 0x8];
    u8 flags; /* bit 1: use the list's lead entry when index is negative */
    s16 box[6];
    s8 index; /* 0-1: a list entry; negative: the list's active entry */
    u8 filler19[0x1C - 0x19];
    s16 orientedBox[6];
    s8 orientedIndex;
    u8 filler29[0x2C - 0x29];
};

#endif // GUARD_STRUCT_SCENE_SLOT_H
