#ifndef GUARD_STRUCT_MENU_OBJ_H
#define GUARD_STRUCT_MENU_OBJ_H

#include "global.h"

/* A shop menu screen (menu_screen_init in code_0812A8F8): flagsBD set lists the stage's items
 * (flagsBE bit 0 for the gear and badge lists), clear lists the bros' items. */
struct MenuObj
{
    u8 state0;
    u8 filler1[0x8 - 0x1];
    struct MenuTask *task;
    u8 fillerC[0x14 - 0xC];
    struct MenuObj *parent14;
    const void *vtable;
    u8 cursor1C;
    u8 state1D;
    u8 filler1E[0x20 - 0x1E];
    struct MenuObj *child20;
    void *child24;
    void *anim28;
    struct MenuSprite *cursor2C;
    struct MenuSprite *hand30;
    u16 unk34;
    u8 filler36[0x38 - 0x36];
    void *block38;
    struct MenuKeys *keys3C;
    u8 *unk40; /* entries of the list: ids, bit 7 marks a new one */
    u8 *unk44;
    u8 *unk48;
    void (*callback)(struct MenuObj *);
    u16 *unk50;
    u16 *unk54; /* per entry: a second value (the price box shows it divided by 4) */
    u16 *unk58; /* per entry: its price */
    u8 filler5C[0x68 - 0x5C];
    s32 path68; /* start point of the hand's path */
    s32 path6C;
    s16 points70[6]; /* the hand's path: three points x, y */
    u16 vram7C[9]; /* VRAM offsets of the loaded tile maps */
    u16 keyMask8E;
    u8 repeatDelay90;
    u8 repeatRate91;
    u8 filler92[0x94 - 0x92];
    s32 size94;
    const void *data98;
    u8 *buf9C;
    s32 sizeA0;
    u16 vramA4;
    u16 dispcntA6;
    u16 countA8; /* entries */
    u16 countAA; /* items (the first entries) */
    u16 countAC; /* gRowTableC rows (the last entries) */
    u16 countAE; /* gRowTable rows (after the items) */
    u16 valueB0; /* menu_item_value of the entry under the cursor */
    u16 priceB2;
    u16 indexB4;
    u16 kindB6;
    u8 flagB8; /* menu_redraw_step */
    u8 stepB9;
    u8 unkBA;
    u8 modeBB; /* 1: hand moving, 2: hand animating */
    u8 broBC; /* the bro who tries the gear on (0xFF: none) */
    u8 flagsBD;
    u8 flagsBE;
    u8 newBF;
    u8 unkC0; /* gear screen: bits 0-6 the table (0 gRowTable, 1 gRowTableC), bit 7 chosen */
    u8 unkC1; /* gear screen: which of two tile maps is shown on BG1 */
    u8 amountC2; /* amount to buy or sell */
    u8 maxC3; /* the most that can be bought or sold */
    u8 cursorC4; /* bits 0-6: entry under the cursor, bit 7: choosing the amount */
    u8 rowC5; /* screen row of the cursor, 0-5 */
    u8 unkC6; /* gear screen: bits 0-6 the bro choice, bit 7 choosing the bro */
    u8 fillerC7;
};

#endif // GUARD_STRUCT_MENU_OBJ_H
