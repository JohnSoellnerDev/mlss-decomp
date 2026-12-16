#ifndef GUARD_STRUCT_SPRITE_NODE_H
#define GUARD_STRUCT_SPRITE_NODE_H

#include "global.h"

struct SpriteNode
{
    struct SpriteNode *next;
    void (*callback)(void *);
    struct SpriteNode **unk8;
    s32 z; /* sprite table key (tbl << 12 | index), as find_entry_code returns it */
    s16 vx;
    s16 vy;
    u16 vz;
    u8 filler16[0x38 - 0x16];
    struct SpriteObj *children;
    u8 filler3C[0xE4 - 0x3C];
    struct ImgEntry *imgEntry;
    u8 fillerE8[0xEC - 0xE8];
    s16 anim;
    u8 fillerEE[0xF0 - 0xEE];
    struct SpriteBlock *block;
    u8 fillerF4[0xF6 - 0xF4];
    s16 speed;
    s16 size;
    u8 fillerFA[0x11E - 0xFA];
    u16 flags;
};

#endif // GUARD_STRUCT_SPRITE_NODE_H
