#ifndef GUARD_STRUCT_STATUS_OBJ_H
#define GUARD_STRUCT_STATUS_OBJ_H

#include "global.h"
#include "struct/spline_path.h"
#include "struct/status_group.h"
#include "struct/task.h"

/* The status screen task (status_obj_init). */
struct StatusObj
{
    struct Task task;
    u16 flag0 : 1; /* scrolls the screen */
    u16 flag1 : 1; /* plays the text track */
    u16 flag2 : 1; /* the path of sprite 1 is done */
    u16 flag3 : 1; /* window 0 follows sprite 1 */
    u16 flag4 : 1; /* the windows follow sprite 1 vertically */
    u16 flag5 : 1; /* the sprite of the menu is allocated */
    u16 group6 : 6;
    u16 rest12 : 4;
    u16 mapLayout;
    u8 filler20[0x22 - 0x20];
    u8 unk22;
    u8 mode23;
    s16 timer24;
    u16 timerLen26;
    u16 unk28;
    u16 objBusy[56];
    u8 filler9A[0x9C - 0x9A];
    s32 objX[56];
    s32 objY[56];
    s32 unk25C;
    s32 unk260;
    u16 trackIdx;
    u16 trackWait;
    u16 packedSize;
    u8 filler26A[0x26C - 0x26A];
    u8 *packed;
    u8 *banks[4];
    u16 *langTiles;
    void *driver;
    u8 *gfx;
    u8 *gfxAligned;
    void *small;
    u8 palSlot[2];
    u16 palCount[2];
    u16 palLen[2];
    u8 filler29E[0x2A0 - 0x29E];
    u16 *palSrc[2];
    struct SplinePath animRecord;
    void *menu;
    struct MenuMap *map;
    void *ptr2C0;
    u16 palCur[2][16];
    u16 tick;
    u8 filler306[0x308 - 0x306];
    struct StatusRec *curRec;
    struct StatusGroup groups[48];
    struct Sprite *objs[56];
};

#endif // GUARD_STRUCT_STATUS_OBJ_H
