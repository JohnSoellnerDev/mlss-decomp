#ifndef GUARD_STRUCT_SHOP_MENU_H
#define GUARD_STRUCT_SHOP_MENU_H

#include "global.h"
#include "struct/task.h"

struct TileHeap;

struct KeyRecord;
struct MenuScript;
struct PaletteFader;
struct Sprite;

/* The menu of a shop (shop_menu_init): lists the shop's goods, or what the bros can sell. */
struct ShopMenu
{
    struct Task task;
    struct Task *drawTask;
    struct PaletteFader *fader; /* fades the palettes */
    struct MenuScript *script;
    void *spline; /* path of the hand (spline_path_start) */
    struct Sprite *cursor;
    struct Sprite *hand;
    struct TileHeap *textHeap; /* the text buffers come from it */
    u16 *textMap; /* tilemap of the texts */
    struct KeyRecord *keySettings;
    u8 *entries; /* ids of the list's entries, bit 7 marks a new one: items, gPantsTable rows, gBadgeTable rows */
    u8 *badges; /* the gBadgeTable rows */
    u8 *pants; /* the gPantsTable rows */
    u16 *badgePrices;
    u16 *pantsPrices;
    u16 *basePrices; /* per entry: its id halfword from the table (the price box shows it divided by 4) */
    u16 *prices;
    u8 *description; /* text buffers (shop_texts_step) */
    u8 *list;
    u8 *question;
    s32 handX; /* 24.8 fixed point */
    s32 handY;
    s16 handPath[3][2];
    u16 maps[9]; /* VRAM offsets of the tilemaps, bits 11-15: screen block */
    u16 savedKeyMask; /* the key settings from before the menu was opened */
    u8 savedKeyDelay;
    u8 savedKeyInterval;
    u8 filler92[0x94 - 0x92];
    s32 gfxSize; /* size of the unpacked graphics in work */
    const void *packed; /* ROM data being unpacked */
    u8 *unpacked;
    s32 mapSize; /* size of the unpacked tilemap */
    u16 vramEnd; /* VRAM offset after the graphics loaded so far */
    u16 dispcnt;
    u16 count; /* entries */
    u16 itemCount; /* items (the first entries) */
    u16 badgeCount; /* gBadgeTable rows (the last entries) */
    u16 pantsCount; /* gPantsTable rows (after the items) */
    u16 rate; /* shop_price of the entry under the cursor */
    u16 price; /* price of the chosen entry */
    u16 rateClass; /* index byte of the entry under the cursor */
    u16 wearers; /* gear: who can wear the entry under the cursor (3: both, also for items) */
    u8 redraw; /* 1: redraw the texts, 2: free their buffers, 3: allocate them */
    u8 redrawStep;
    u8 greeting; /* the text box shows the text for entering the shop */
    u8 handState; /* 1: moving, 2: animating */
    u8 bro; /* the bro who tries the gear on (0xFF: none) */
    u8 buying; /* 0: the bros sell */
    u8 shop; /* row of the goods list, bit 0: a gear shop */
    u8 newGoods; /* the shop has goods the bros have not seen */
    u8 gearList; /* gear shop: bits 0-6 the list (0 gPantsTable, 1 gBadgeTable), bit 7 chosen */
    u8 statsBro; /* gear shop: which of two tilemaps is shown on BG1 */
    u8 amount; /* to buy or sell */
    u8 amountMax;
    u8 pick; /* bits 0-6: entry under the cursor, bit 7: chosen */
    u8 row; /* screen row of the cursor, 0-5 */
    u8 broPick; /* gear shop: bits 0-6 the bro under the cursor, bit 7 choosing the bro */
    u8 fillerC7;
};

#endif // GUARD_STRUCT_SHOP_MENU_H
