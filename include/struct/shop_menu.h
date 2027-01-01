#ifndef GUARD_STRUCT_SHOP_MENU_H
#define GUARD_STRUCT_SHOP_MENU_H

#include "global.h"
#include "struct/task.h"

class ShopDrawTask;
class SplinePath;
class TileHeap;

struct KeyRecord;
class MenuScript;
class PaletteFader;
struct Sprite;

/* The room for entries in the list of what the bros can sell */
#define SELL_LIST_SIZE 256

/* Rows of the list on the screen */
#define SHOP_ROWS 6

/* ShopMenu.pick and broPick: the entry has been chosen */
#define SHOP_CHOSEN     0x80
#define SHOP_INDEX_MASK 0x7F /* the rest: the entry or bro under the cursor */

/* ShopMenu.entries: the bros have not seen it yet */
#define SHOP_ENTRY_NEW     0x80
#define SHOP_ENTRY_ID_MASK 0x7F /* the rest: the id */

/* GearRow.wearers */
#define WEARER_MARIO 1
#define WEARER_LUIGI 2
#define WEARERS_BOTH (WEARER_MARIO | WEARER_LUIGI)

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

/* The menu of a shop (ShopMenu()): lists the shop's goods, or what the bros can sell. */
class ShopMenu : public Task
{
public:
    /* The objects that draw the shop */
    ShopDrawTask *drawTask;
    PaletteFader *fader; /* fades the palettes */
    MenuScript *script;
    SplinePath *spline; /* path of the hand (SplinePath::start) */
    Sprite *cursor;
    Sprite *hand;
    TileHeap *textHeap; /* the text buffers come from it */
    u16 *textMap;       /* tilemap of the texts */
    KeyRecord *keySettings;

    /* ids of the list's entries, bit 7 marks a new one: items, gPantsTable rows, gBadgeTable rows */
    u8 *entries;

    u8 *badges; /* the gBadgeTable rows */
    u8 *pants;  /* the gPantsTable rows */
    u16 *badgePrices;
    u16 *pantsPrices;
    u16 *basePrices; /* per entry: its price in the table (the shop pays a quarter of it) */
    u16 *prices;
    u8 *description; /* text buffers (ShopMenu::texts_step) */
    u8 *list;
    u8 *question;

    /* The hand and the saved key settings */
    s32 handX; /* 24.8 fixed point */
    s32 handY;
    s16 handPath[3][2];
    u16 maps[9];      /* VRAM offsets of the tilemaps, bits 11-15: screen block */
    u16 savedKeyMask; /* the key settings from before the menu was opened */
    u8 savedKeyDelay;
    u8 savedKeyInterval;
    u8 filler92[0x94 - 0x92];

    /* Graphics loaded for the shop */
    s32 gfxSize;        /* size of the unpacked graphics in work */
    const void *packed; /* ROM data being unpacked */
    u8 *unpacked;
    s32 mapSize; /* size of the unpacked tilemap */
    u16 vramEnd; /* VRAM offset after the graphics loaded so far */
    u16 dispcnt;

    /* Counts and prices */
    u16 count;      /* entries */
    u16 itemCount;  /* items (the first entries) */
    u16 badgeCount; /* gBadgeTable rows (the last entries) */
    u16 pantsCount; /* gPantsTable rows (after the items) */
    u16 rate;       /* ShopMenu::get_price of the entry under the cursor */
    u16 price;      /* price of the chosen entry */
    u16 rateClass;  /* index byte of the entry under the cursor */
    u16 wearers;    /* gear: who can wear the entry under the cursor (3: both, also for items) */

    /* The state of the menu */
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

    /* The cursor and the bros' picks */
    u8 pick;    /* bits 0-6: entry under the cursor, bit 7: chosen */
    u8 row;     /* screen row of the cursor, 0-5 */
    u8 broPick; /* gear shop: bits 0-6 the bro under the cursor, bit 7 choosing the bro */
    u8 fillerC7;

    ShopMenu(u32 prio, const char *tag, u32 buying, u32 shop, s32 neg);
    ~ShopMenu();
    virtual void run();

    /* Input in the three shops */
    u8 sell_input();
    u8 buy_input();
    u8 gear_input();

    /* Drawing the menu */
    void make_sprites();
    u16 *draw(u16 *oam);
    void texts_step();

    /* Prices and the list of what the bros sell */
    u16 get_price(u16 price, u8 rateClass, u8 wearers, u8 selling);
    void sell_rate_update();
    void sell_list_fill();

    /* Fading in and out */
    void fade_in();
    void fade_out();
    bool is_fading();
};

#endif /* GUARD_STRUCT_SHOP_MENU_H */
