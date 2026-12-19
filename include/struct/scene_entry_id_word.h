#ifndef GUARD_STRUCT_SCENE_ENTRY_ID_WORD_H
#define GUARD_STRUCT_SCENE_ENTRY_ID_WORD_H

#include "global.h"

struct SceneEntryIdWord
{
    u32 lo : 10;
    u32 id : 12;
    u32 hi : 10;
};

#endif // GUARD_STRUCT_SCENE_ENTRY_ID_WORD_H
