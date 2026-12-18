#ifndef GUARD_STRUCT_SLOT_OBJECT_ENTRY_H
#define GUARD_STRUCT_SLOT_OBJECT_ENTRY_H

#include "global.h"

struct Sprite;

/* One of a script owner's 12 slot objects (ObjList.slots), 0x40 bytes. */
struct SlotObjectEntry
{
    struct Sprite *obj; /* its sprite */
    u8 filler4[0xF - 0x4];
    u8 spriteByte20; /* copy of the sprite's animSpeed (default 0x10) */
    u16 : 3;
    u16 spriteBits0 : 2; /* copies of the sprite's priority bits unk1F.prio0..prio3 (default 1) */
    u16 spriteBits2 : 2;
    u16 spriteBits4 : 2;
    u16 spriteBits6 : 2;
    u16 spriteAttr0E; /* copy of the sprite's unkE (default 0x8000) */
    s32 xFix; /* position, 8.8 fixed point */
    s32 yFix;
    u8 filler1C[0x3A - 0x1C];
    u16 moveSpeed; /* tween_move_to's speed (8.8 pixels per frame) when a move gives none */
    u8 flag0 : 1;
    u8 flagsRest : 7;
    u8 unk3D;
    u8 filler3E[0x40 - 0x3E];
};

#endif // GUARD_STRUCT_SLOT_OBJECT_ENTRY_H
