#ifndef GUARD_STRUCT_TEXT_OBJ_H
#define GUARD_STRUCT_TEXT_OBJ_H

#include "global.h"
#include "struct/text_slot.h"

/* A text object (0x1BC bytes, init_text_obj): its 5 text boxes and the background layer they are
   drawn on. SlotState.unk4 points at it. */
struct TextObj
{
    struct TextSlot slots[5];
    u8 *textBlock;
    void *frameTiles;
    u16 *tileMap;       /* 32 tiles a row */
    u16 *bgCnt;         /* shadow BGxCNT of its background layer */
    u16 *bgHofs;        /* shadow BGxHOFS */
    u16 *bgVofs;        /* shadow BGxVOFS */
    u32 bufferOffset;   /* added to an address in the record region to get its copy in textBlock */
    u8 filler198[0x1B0 - 0x198];
    u16 unk1B0;
    u8 flags1B2;
    u8 unk1B3;
    u8 unk1B4;
    u8 unk1B5;          /* the slot whose text asked for a choice */
    u16 unk1B6_b0 : 1;
    u16 frame : 3;
    u16 unk1B6_b4 : 1;
    u16 unk1B6_b5 : 1;
    u16 unk1B6_b6 : 1;
    u16 bgLayer : 2;
    u16 palette : 4;
    u16 unk1B7_hi : 3;
    u8 unk1B8;
    u8 filler1B9[0x1BC - 0x1B9];
};

#endif // GUARD_STRUCT_TEXT_OBJ_H
