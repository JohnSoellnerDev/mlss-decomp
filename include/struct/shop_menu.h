#ifndef GUARD_STRUCT_SHOP_MENU_H
#define GUARD_STRUCT_SHOP_MENU_H

#include "global.h"
#include "struct/task.h"

struct TileHeap;

struct KeyRecord;
struct MenuScript;
struct PaletteFader;
struct Sprite;

/* The room for entries in the list of what the bros can sell */
#define SELL_LIST_SIZE 256

/* Rows of the list on the screen */
#define SHOP_ROWS 6

/* ShopMenu.pick and broPick: the entry has been chosen */
#define SHOP_CHOSEN         0x80
#define SHOP_PICK(menu)     ((menu)->pick & 0x7F)
#define SHOP_BRO_PICK(menu) ((menu)->broPick & 0x7F)
#define SHOP_GEAR(entry)    ((entry) & 0x7F)

/* ShopMenu.entries: the bros have not seen it yet. SHOP_ENTRY is the item or gear under the cursor. */
#define SHOP_ENTRY_NEW   0x80
#define SHOP_ENTRY(menu) SHOP_GEAR((menu)->entries[SHOP_PICK(menu)])

/* What an entry of the sell list is: the items come first, then the pants, then the badges. */
#define IS_ITEM_ENTRY(menu, i) ((i) < (menu)->itemCount)
#define IS_PANTS_ENTRY(menu, i) \
    ((menu)->itemCount <= (i) && (i) < (menu)->itemCount + (menu)->pantsCount && (menu)->pantsCount != 0)
#define IS_BADGE_ENTRY(menu, i) \
    ((menu)->itemCount + (menu)->pantsCount <= (i) && (i) < (menu)->count && (menu)->badgeCount != 0)

#define IS_GEAR_SHOP(menu) ((menu)->shop & 1)

/* GearRow.wearers */
#define WEARER_MARIO 1
#define WEARER_LUIGI 2
#define WEARERS_BOTH (WEARER_MARIO | WEARER_LUIGI)

/* Draws the list and the question again; the description follows in the next frame. */
#define SHOP_REDRAW(menu)             \
    (menu)->redraw = SHOP_TEXTS_DRAW; \
    (menu)->redrawStep = 1;

/* ShopMenu.redraw */
enum ShopTextsStep
{
    SHOP_TEXTS_DRAW = 1,
    SHOP_TEXTS_FREE = 2,
    SHOP_TEXTS_ALLOC = 3
};

/* ShopMenu.handState: the hand carries what was bought to the bag or to the bro */
enum ShopHandState
{
    HAND_IDLE,
    HAND_FLIES,
    HAND_ARRIVES /* its animation at the end */
};

/* ShopMenu.maps */
enum ShopMap
{
    SHOP_MAP_BACKGROUND,
    SHOP_MAP_BUY_ITEMS,
    SHOP_MAP_GEAR, /* choosing pants or badges */
    SHOP_MAP_GEAR_LIST,
    SHOP_MAP_LIST_STATS, /* one per bro, below an open list */
    SHOP_MAP_STATS = 6,  /* one per bro */
    SHOP_MAP_SELL = 8,
    SHOP_MAPS
};

/* ShopMenu.task.state */
enum ShopState
{
    SHOP_BUILD_LISTS,
    SHOP_LOAD_SPRITES,
    SHOP_COPY_SPRITES,
    SHOP_INIT_SPRITES,
    SHOP_MAKE_SPRITES,
    SHOP_INIT_TEXTS,
    SHOP_LOAD_TILES,
    SHOP_COPY_TILES,
    SHOP_LOAD_MAPS,
    SHOP_INIT_BGS,

    SHOP_WAIT_UNPACK,
    SHOP_FADE_IN,
    SHOP_WAIT_FADE_IN,

    SHOP_SELL,
    SHOP_BUY_ITEMS,
    SHOP_BUY_GEAR,

    SHOP_FADE_OUT,
    SHOP_CLOSE
};

#define NO_SHOP_BRO 0xFF /* ShopMenu.bro */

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
    u16 *textMap;              /* tilemap of the texts */
    struct KeyRecord *keySettings;

    /* ids of the list's entries, bit 7 marks a new one: items, gPantsTable rows, gBadgeTable rows */
    u8 *entries;

    u8 *badges; /* the gBadgeTable rows */
    u8 *pants;  /* the gPantsTable rows */
    u16 *badgePrices;
    u16 *pantsPrices;
    u16 *basePrices; /* per entry: its price in the table (the shop pays a quarter of it) */
    u16 *prices;
    u8 *description; /* text buffers (shop_texts_step) */
    u8 *list;
    u8 *question;

    s32 handX; /* 24.8 fixed point */
    s32 handY;
    s16 handPath[3][2];
    u16 maps[9];      /* VRAM offsets of the tilemaps, bits 11-15: screen block */
    u16 savedKeyMask; /* the key settings from before the menu was opened */
    u8 savedKeyDelay;
    u8 savedKeyInterval;
    u8 filler92[0x94 - 0x92];

    s32 gfxSize;        /* size of the unpacked graphics in work */
    const void *packed; /* ROM data being unpacked */
    u8 *unpacked;
    s32 mapSize; /* size of the unpacked tilemap */
    u16 vramEnd; /* VRAM offset after the graphics loaded so far */
    u16 dispcnt;

    u16 count;      /* entries */
    u16 itemCount;  /* items (the first entries) */
    u16 badgeCount; /* gBadgeTable rows (the last entries) */
    u16 pantsCount; /* gPantsTable rows (after the items) */
    u16 rate;       /* shop_price of the entry under the cursor */
    u16 price;      /* price of the chosen entry */
    u16 rateClass;  /* index byte of the entry under the cursor */
    u16 wearers;    /* gear: who can wear the entry under the cursor (3: both, also for items) */

    u8 redraw; /* enum ShopTextsStep */
    u8 redrawStep;
    u8 greeting;  /* the text box shows the text for entering the shop */
    u8 handState; /* enum ShopHandState */
    u8 bro;       /* the bro who tries the gear on, NO_SHOP_BRO */
    u8 buying;    /* 0: the bros sell */
    u8 shop;      /* row of the goods list, bit 0: a gear shop */
    u8 newGoods;  /* the shop has goods the bros have not seen */
    u8 gearList;  /* gear shop: bits 0-6 the list (0 gPantsTable, 1 gBadgeTable), bit 7 chosen */
    u8 statsBro;  /* gear shop: which of two tilemaps is shown on BG1 */
    u8 amount;    /* to buy or sell */
    u8 amountMax;

    u8 pick;    /* bits 0-6: entry under the cursor, bit 7: chosen */
    u8 row;     /* screen row of the cursor, 0-5 */
    u8 broPick; /* gear shop: bits 0-6 the bro under the cursor, bit 7 choosing the bro */
    u8 fillerC7;
};

extern const u8 gClassShopDrawTask[];

#endif /* GUARD_STRUCT_SHOP_MENU_H */
