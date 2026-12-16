#ifndef GUARD_STRUCT_SCENE_WORLD_H
#define GUARD_STRUCT_SCENE_WORLD_H

#include "global.h"

struct SceneWorld
{
    u8 filler0[0x40 - 0x0];
    u32 unk40;
    u8 filler44[0x58 - 0x44];
    u8 *unk58;
    u8 filler5C[0x70 - 0x5C];
    u8 *cand70;
    u8 *cand74;
    u8 filler78[0x80 - 0x78];
    struct SceneObj *unk80;
    struct SceneObj *unk84;
};

#endif // GUARD_STRUCT_SCENE_WORLD_H
