#ifndef GUARD_STRUCT_MENU_SPRITE_OBJ_H
#define GUARD_STRUCT_MENU_SPRITE_OBJ_H

#include "global.h"

/* A menu object task (menu_objects.c, link_objects.c): a task with its class in vtable, a parent
 * and two children, a position and per-frame callbacks. */
struct MenuSpriteObj
{
    u8 filler0[0x8 - 0x0];
    struct MenuTask *task;
    u8 fillerC[0x14 - 0xC];
    struct MenuSpriteObj *parent14;
    const void *vtable;
    u8 cursor1C;
    u8 state1D;
    u8 filler1E[0x20 - 0x1E];
    struct MenuSpriteObj *child20;
    void *child24;
    struct MenuScene *scene;
    struct MenuEntry *entry;
    struct MenuOwner *owner;
    u8 filler34[0x38 - 0x34];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    void (*callback)(struct MenuSpriteObj *);
    void (*cb50)(struct MenuSpriteObj *);
    u8 filler54[0x76 - 0x54];
    u8 flags76;
    u8 filler77[0x9C - 0x77];
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    u8 fillerA8[0xAC - 0xA8];
    u16 timerAC;
    u16 stepAE;
};

#endif // GUARD_STRUCT_MENU_SPRITE_OBJ_H
