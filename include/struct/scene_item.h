#ifndef GUARD_STRUCT_SCENE_ITEM_H
#define GUARD_STRUCT_SCENE_ITEM_H

#include "global.h"
#include "structs.h"
#include "struct/scene_entry_id_word.h"

struct SceneItem
{
    u8 filler0[0x54 - 0x0];
    u8 index54;
    u8 filler55[0x20C - 0x55];
    struct Bits8 bits20C;
    u8 filler20D[0x20F - 0x20D];
    struct Bits8 bits20F;
    struct Bits8 bits210;
    u8 filler211[0x22C - 0x211];
    struct SceneEntryIdWord bits22C;
    u8 filler230[0x239 - 0x230];
    u8 mode239;
    u8 filler23A[0x338 - 0x23A];
    struct EntClass *info;
    u8 flags33C;
    u8 filler33D[0x344 - 0x33D];
    struct SceneItem *child;
    u8 filler348[0x352 - 0x348];
    struct Bits8 bits352;
    u8 filler353[0x368 - 0x353];
    u32 ptr368;
};

#endif // GUARD_STRUCT_SCENE_ITEM_H
