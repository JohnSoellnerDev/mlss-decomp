/* agbcc: -fno-builtin */
/* The menu of a shop: selling, buying items, and buying gear, which a bro can put on at once. */

#include <string.h>
#include "global.h"
#include "struct/shop_menu.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/text_obj.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/palette_fader.h"
#include "struct/task.h"
#include "system/link_window.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "menu/menu_draw.h"
#include "menu/char_menu.h"
#include "menu/menu_objects.h"
#include "menu/shop.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/script_owner.h"
#include "scene/sprite_nodes.h"
#include "system/save_game.h"
#include "text/text_window.h"
#include "menu/menu_screen.h"
#include "system/agb_main.h"
#include "agb/libagbsyscall.h"
#include "struct/items.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/menu_sound.h"
#include "struct/sprite.h"

#define KEYS_ALL 0x3FF /* all 10 GBA buttons */

/* The y of the cursor on the first row of the list, in a shop for items and in one for gear */
#define SHOP_LIST_Y 0x1C
#define GEAR_LIST_Y 0xC
/* The y of the cursor on "pants" and "badges", and its x on the answers below the list */
#define SHOP_TAB_Y(list) ((list) * 24 + 0x2B)
#define SHOP_BRO_X(i) ((i) * 62 + 0x18)

/* What the input functions return when the shop is to close */
#define SHOP_LEAVE 2

#define SHOP_CURSOR_TO_ROW(menu, y0) \
    (menu)->cursor->x = 0x24;        \
    (menu)->cursor->y = (menu)->row * 11 + (y0);

/* The cursor moves in the list, which wraps around; a list longer than the screen scrolls when the cursor is on its
 * first or last row. */
#define SHOP_LIST_UP(menu)                                               \
    if ((menu)->pick == 0)                                               \
        (menu)->pick = (menu)->count - 1;                                \
    else                                                                 \
        (menu)->pick--;                                                  \
    if ((menu)->count <= SHOP_ROWS && (menu)->pick == (menu)->count - 1) \
        (menu)->row = (menu)->count - 1;                                 \
    else if ((menu)->row != 0)                                           \
        (menu)->row--;

#define SHOP_LIST_DOWN(menu)                             \
    if ((menu)->pick == (menu)->count - 1)               \
        (menu)->pick = 0;                                \
    else                                                 \
        (menu)->pick++;                                  \
    if ((menu)->count <= SHOP_ROWS && (menu)->pick == 0) \
        (menu)->row = 0;                                 \
    else if ((menu)->row != SHOP_ROWS - 1)               \
        (menu)->row++;

/* Up and Down change the amount between 1 and amountMax. */
#define SHOP_AMOUNT_INPUT(menu, keys)             \
    if ((keys)->fired & DPAD_UP)                  \
    {                                             \
        if (++(menu)->amount > (menu)->amountMax) \
            (menu)->amount = 1;                   \
    }                                             \
    else if ((keys)->fired & DPAD_DOWN)           \
    {                                             \
        if (--(menu)->amount == 0)                \
            (menu)->amount = (menu)->amountMax;   \
    }                                             \
    else                                          \
    {                                             \
        return 0;                                 \
    }                                             \
    play_sound(SE_MENU_MOVE, -1);

/* B leaves the choice of the amount, or of what to do with the gear: back to the list. */
#define SHOP_AMOUNT_CLOSE(menu)           \
    (menu)->pick &= 0x7F;                 \
    (menu)->amount = 1;                   \
    SHOP_CURSOR_TO_ROW(menu, SHOP_LIST_Y) \
    SHOP_REDRAW(menu)                     \
    play_sound(SE_MENU_BACK, -1);

#define SHOP_GEAR_UNCHOOSE(menu)                                               \
    (menu)->pick &= 0x7F;                                                      \
    REG_BUF_BG1CNT = SHOP_BGCNT(menu, SHOP_MAP_LIST_STATS + (menu)->statsBro); \
    SHOP_CURSOR_TO_ROW(menu, GEAR_LIST_Y)                                      \
    SHOP_REDRAW(menu)                                                          \
    play_sound(SE_MENU_BACK, -1);

/* All the pieces of gear `id` that are left are worn. */
#define NONE_TO_SELL(owned, worn, id)                              \
    ((owned)[id] == 0 ||                                           \
     ((owned)[id] == 2 && gParty->bros[0].gear[worn] == (id) &&    \
      gParty->bros[0].gear[worn] == gParty->bros[1].gear[worn]) || \
     ((owned)[id] == 1 && (gParty->bros[0].gear[worn] == (id) || gParty->bros[1].gear[worn] == (id))))

/* What is worn is not for sale. */
#define SHOP_MAY_SELL(menu, owned, worn, id) \
    (menu)->amountMax = (owned)[id];         \
    if (gParty->bros[0].gear[worn] == (id))  \
        (menu)->amountMax--;                 \
    if (gParty->bros[1].gear[worn] == (id))  \
    (menu)->amountMax--

/* The hand flies in a curve; it starts at the row of the entry. */
#define SHOP_HAND_START(menu, y0)                                     \
    spline_path_start((menu)->spline, (menu)->handPath[0], 3, 0xA00); \
    (menu)->handX = 0x1C00;                                           \
    (menu)->handY = ((menu)->row * 11 + (y0)) << 8;

#define SHOP_HAND_TO_BAG(menu, y0)                    \
    (menu)->handState = HAND_FLIES;                   \
    (menu)->handPath[0][0] = 0x1C;                    \
    (menu)->handPath[0][1] = (menu)->row * 11 + (y0); \
    (menu)->handPath[2][0] = 0xC0;                    \
    (menu)->handPath[2][1] = 0x2C;                    \
    (menu)->handPath[1][0] = 0xC0;                    \
    (menu)->handPath[1][1] = (menu)->row * 11 + (y0); \
    SHOP_HAND_START(menu, y0)

/* The entry in the first row of the screen (the list wraps around) */
#define SHOP_FIRST_ROW(menu, i)          \
    (i) = SHOP_PICK(menu) - (menu)->row; \
    if ((i) < 0)                         \
    (i) = (menu)->count + SHOP_PICK(menu) - (menu)->row

/* The control register of a background that shows one of the shop's maps (screen block, priority 2) */
#define SHOP_BGCNT(menu, map) (((menu)->maps[map] >> 11) << 8 | 2)
#define SHOP_INIT_BGCNT(menu, map) ((((menu)->maps[map] >> 11) & 0x1F) << 8 | 2)

/* The discount for a piece of gear, by who can wear it */
#define SHOP_GEAR_RATE_UPDATE(menu, gear)                \
    if (GEAR_LIST(menu) != GEAR_PANTS)                   \
    {                                                    \
        (menu)->wearers = WEARERS_BOTH;                  \
        (menu)->rateClass = gBadgeTable[gear].rateClass; \
    }                                                    \
    else                                                 \
    {                                                    \
        (menu)->wearers = gPantsTable[gear].wearers;     \
        (menu)->rateClass = gPantsTable[gear].rateClass; \
    }                                                    \
    (menu)->rate = shop_price(menu, 0, (menu)->rateClass, (menu)->wearers, 0);

/* The goods of the four kinds of shops. An entry < 0 starts the goods of the next stage of the story; in a gear shop
 * bit 7 marks a badge. */
struct ShopGoods
{
    const s16 *list[4];
};

#define IS_BADGE_GOODS(entry) (((entry) >> 7) == 1)

/* The stage of the story the goods depend on (1-5), and whether a shop has something new since */
#define FLAG_SHOP_STAGE(stage) (0x227 + (stage))
#define FLAG_SHOP_NEW_GOODS(shop) (0x237 + (shop))

extern const u8 gClassShopMenu[];
extern const u8 gHeapTagShopDrawTask[];
extern const u8 gHeapTagShopFader[];
extern const u8 gHeapTagShopHandPath[];

/* Opens the menu of a shop, for buying or selling. It changes the repeat of the keys until it is closed. */
struct ShopMenu *shop_menu_init(struct ShopMenu *menu, u32 prio, const u8 *tag, u32 buying, u32 shop, s32 neg)
{
    struct Task *subTask;
    struct PaletteFader *menuBlock;

    task_insert(&menu->task, prio, tag);
    menu->task.vtable = gClassShopMenu;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    menu->keySettings = &gSys.keys[1];
    menu->savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;
    menu->savedKeyDelay = menu->keySettings->delay;
    menu->savedKeyInterval = menu->keySettings->interval;
    menu->keySettings->delay = 10;
    menu->keySettings->interval = 8;
    menu->buying = buying;
    menu->shop = shop;
    subTask = heap_new(sizeof(struct Task), 0, gHeapTagShopDrawTask, 1);
    task_insert(subTask, 8, gHeapTagShopDrawTask);
    subTask->vtable = gClassShopDrawTask;
    menu->drawTask = subTask;
    menuBlock = heap_new(sizeof(struct PaletteFader), 0, gHeapTagShopFader, 1);
    menu->fader = palette_fader_init(menuBlock, 8, gHeapTagShopFader, 8);
    menu->spline = spline_path_clear(heap_new(0x10, 0, gHeapTagShopHandPath, 1));
    menu->drawTask->parent = &menu->task;
    menu->fader->task.parent = &menu->task;
    return menu;
}

void shop_menu_destroy(struct ShopMenu *menu, u32 mode)
{
    void *last;

    menu->task.vtable = gClassShopMenu;
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    dma_cancel_request(0x0600D000);
    sprites_free();
    if (menu->script != NULL)
    {
        menu_script_destroy(menu->script, 3);
    }
    if (menu->textMap != NULL)
    {
        heap_delete_array(menu->textMap);
    }
    if (menu->buying == 0)
    {
        if (menu->prices != NULL)
        {
            heap_delete_array(menu->prices);
        }
        if (menu->basePrices != NULL)
        {
            heap_delete_array(menu->basePrices);
        }
        last = menu->entries;
        if (last != NULL)
        {
            heap_delete_array(last);
        }
    }
    else if (IS_GEAR_SHOP(menu))
    {
        if (menu->pantsPrices != NULL)
        {
            heap_delete_array(menu->pantsPrices);
        }
        if (menu->badgePrices != NULL)
        {
            heap_delete_array(menu->badgePrices);
        }
        if (menu->pants != NULL)
        {
            heap_delete_array(menu->pants);
        }
        last = menu->badges;
        if (last != NULL)
        {
            heap_delete_array(last);
        }
    }
    else
    {
        if (menu->prices != NULL)
        {
            heap_delete_array(menu->prices);
        }
        last = menu->entries;
        if (last != NULL)
        {
            heap_delete_array(last);
        }
    }
    heap_delete(menu->spline);
    menu->spline = NULL;
    if (menu->fader != NULL)
    {
        palette_fader_destroy(menu->fader, 3);
    }
    menu->fader = NULL;
    if (menu->drawTask != NULL)
    {
        task_remove(menu->drawTask, 3);
    }
    menu->drawTask = NULL;
    task_remove(&menu->task, mode);
}

extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gHeapTagSellEntries[];
extern const u8 gHeapTagSellBasePrices[];
extern const u8 gHeapTagSellPrices[];
extern const u8 gHeapTagShopItems[];
extern const u8 gHeapTagShopItemPrices[];
extern const u8 gHeapTagShopBadges[];
extern const u8 gHeapTagShopPants[];
extern const u8 gHeapTagShopBadgePrices[];
extern const u8 gHeapTagShopPantsPrices[];
extern const u8 gHeapTagShopTextMap[];
extern const u8 gHeapTagShopUnpack[];
extern const u8 gHeapTagShopScript[];
extern const struct ShopGoods gShopGoods;
extern const u8 gShopMapGfx[];
extern const u8 gShopGearOrderSizes[];

void shop_menu_step(struct ShopMenu *menu)
{
    switch (menu->task.state)
    {
    case SHOP_BUILD_LISTS:
    {
        s32 stop;
        s32 last;
        s32 k;
        s32 j;
        struct ShopGoods tables;

        gSys.palMask = 0;
        menu->redraw = 0;
        menu->redrawStep = 0;
        if (menu->buying == 0)
            menu->greeting = 0;
        else
            menu->greeting = 1;
        menu->gearList = 0;
        menu->statsBro = 0;
        menu->count = 0;
        menu->badgeCount = 0;
        menu->pantsCount = 0;
        menu->pick = 0;
        menu->row = 0;
        menu->price = 0;
        menu->amount = 1;
        if (GAME_FLAG(FLAG_SHOP_NEW_GOODS(menu->shop)))
        {
            menu->newGoods = 1;
            set_flag(gGameVars->roomFlags, NULL, FLAG_SHOP_NEW_GOODS(menu->shop), 0);
        }
        else
        {
            menu->newGoods = 0;
        }
        menu->rateClass = 0;
        menu->wearers = WEARERS_BOTH;
        menu->rate = 0;
        if (menu->buying == 0)
        {
            menu->entries = heap_new_array(0x100, 1, gHeapTagSellEntries, 1);
            menu->basePrices = heap_new_array(0x200, 1, gHeapTagSellBasePrices, 1);
            menu->prices = heap_new_array(0x200, 1, gHeapTagSellPrices, 1);
            shop_sell_list_fill(menu);
            shop_sell_rate_update(menu);
        }
        else
        {
            stop = -1;
            last = stop;
            tables = gShopGoods;
            for (k = 5; k > 0; k--)
            {
                if (GAME_FLAG(FLAG_SHOP_STAGE(k)))
                {
                    if (k == 5)
                        stop = -100;
                    else
                        stop = -(k + 1);
                    break;
                }
            }
            for (j = 0; tables.list[menu->shop][j] != stop;)
            {
                if (tables.list[menu->shop][j] > -1)
                {
                    menu->count++;
                    if (IS_GEAR_SHOP(menu))
                    {
                        if (IS_BADGE_GOODS(tables.list[menu->shop][j]))
                            menu->badgeCount++;
                        else
                            menu->pantsCount++;
                    }
                }
                else
                {
                    last = tables.list[menu->shop][j];
                }
                j++;
                if (tables.list[menu->shop][j] < stop)
                    break;
            }
            if (IS_GEAR_SHOP(menu))
            {
                s32 nC = 0;
                s32 nB = 0;
                s32 mark = 0;

                menu->badges = heap_new_array(menu->count, 1, gHeapTagShopBadges, 1);
                menu->pants = heap_new_array(menu->count, 1, gHeapTagShopPants, 1);
                menu->badgePrices = heap_new_array(menu->count * 2, 1, gHeapTagShopBadgePrices, 1);
                menu->pantsPrices = heap_new_array(menu->count * 2, 1, gHeapTagShopPantsPrices, 1);
                for (j = 0; tables.list[menu->shop][j] != stop; j++)
                {
                    if (tables.list[menu->shop][j] > -1)
                    {
                        if (IS_BADGE_GOODS(tables.list[menu->shop][j]))
                        {
                            menu->badges[nC] = tables.list[menu->shop][j] & 0x7F;
                            menu->badgePrices[nC] =
                                shop_price(menu, gBadgeTable[menu->badges[nC]].price,
                                           gBadgeTable[menu->badges[nC]].rateClass, WEARERS_BOTH, 0);
                            if (mark)
                                menu->badges[nC] |= SHOP_ENTRY_NEW;
                            nC++;
                        }
                        else
                        {
                            menu->pants[nB] = tables.list[menu->shop][j] & 0x7F;
                            menu->pantsPrices[nB] = shop_price(menu, gPantsTable[menu->pants[nB]].price,
                                                               gPantsTable[menu->pants[nB]].rateClass,
                                                               gPantsTable[menu->pants[nB]].wearers, 0);
                            if (mark)
                                menu->pants[nB] |= SHOP_ENTRY_NEW;
                            nB++;
                        }
                    }
                    else
                    {
                        if (tables.list[menu->shop][j] < stop)
                            break;
                        if (stop != -1 && tables.list[menu->shop][j] == last && menu->newGoods)
                            mark = 1;
                    }
                }
            }
            else
            {
                s32 n = 0;
                s32 mark = 0;

                menu->entries = heap_new_array(menu->count, 1, gHeapTagShopItems, 1);
                menu->prices = heap_new_array(menu->count * 2, 1, gHeapTagShopItemPrices, 1);
                for (j = 0; tables.list[menu->shop][j] != stop; j++)
                {
                    if (tables.list[menu->shop][j] > -1)
                    {
                        menu->entries[n] = tables.list[menu->shop][j] & 0x7F;
                        menu->prices[n] = shop_price(menu, gItemTable[menu->entries[n]].price,
                                                     gItemTable[menu->entries[n]].rateClass, WEARERS_BOTH, 0);
                        if (mark)
                            menu->entries[n] |= SHOP_ENTRY_NEW;
                        n++;
                    }
                    else
                    {
                        if (tables.list[menu->shop][j] < stop)
                            break;
                        if (stop != -1 && tables.list[menu->shop][j] == last && menu->newGoods)
                            mark = 1;
                    }
                }
                menu->rate = shop_price(menu, 0, gItemTable[SHOP_ENTRY(menu)].rateClass, WEARERS_BOTH, 0);
            }
        }
        menu->broPick = 0;
        menu->textMap = heap_new_array(0x800, 1, gHeapTagShopTextMap, 1);
        dma_copy_or_queue(menu->textMap, (void *)0x0600D000, 0x800, 0x20, 1);
        menu->task.state = SHOP_LOAD_SPRITES;
        break;
    }
    case SHOP_LOAD_SPRITES:
        gUnpackMode = NULL;
        gSys.palMask = 0;
        menu->packed = menu_gfx_get(0, NULL);
        menu->gfxSize = read_packed_length(menu->packed);
        menu->unpacked = heap_alloc_block(1, menu->gfxSize, gHeapTagShopUnpack);
        gRamDecompressRoutine(menu->packed, menu->unpacked);
        menu->packed = menu_gfx_get(gSys.lang + 1, NULL);
        unpack_to(menu->packed, menu->unpacked + 0x1400, 0);
        menu->task.state = SHOP_COPY_SPRITES;
        break;
    case SHOP_COPY_SPRITES:
        CpuCopy32(menu->unpacked, (void *)0x06010400, menu->gfxSize);
        heap_free(menu->unpacked);
        menu->task.state = SHOP_INIT_SPRITES;
        break;
    case SHOP_INIT_SPRITES:
        sprites_init(menu->gfxSize + 0x400, 0, 0, 0);
        menu->task.state = SHOP_MAKE_SPRITES;
        break;
    case SHOP_MAKE_SPRITES:
        shop_sprites_init(menu);
        menu->task.state = SHOP_INIT_TEXTS;
        break;
    case SHOP_INIT_TEXTS:
        menu->script = menu_script_init(heap_new(sizeof(struct MenuScript), 0, gHeapTagShopScript, 0), 7,
                                        gHeapTagShopScript);
        menu->script->task.parent = &menu->task;
        MEM_FILL(0, (void *)0x06008000, 0x4000);
        menu->textHeap =
            menu_script_init_text(menu->script, 0, 0xF, 0x06008000, 0x4B00, menu->textMap, 0, 0x7000, 0xF, 1);
        menu->redraw = SHOP_TEXTS_ALLOC;
        shop_texts_step(menu);
        menu->task.state = SHOP_LOAD_TILES;
        break;
    case SHOP_LOAD_TILES:
        menu->vramEnd = 0;
        menu->packed = menu_gfx_get(0x31, NULL);
        menu->mapSize = read_packed_length(menu->packed);
        menu->unpacked = heap_alloc_block(1, menu->mapSize, gHeapTagShopUnpack);
        gRamDecompressRoutine(menu->packed, menu->unpacked);
        menu->task.state = SHOP_COPY_TILES;
        break;
    case SHOP_COPY_TILES:
        CpuCopy32(menu->unpacked, (void *)(menu->vramEnd + 0x06000000), menu->mapSize);
        heap_free(menu->unpacked);
        menu->vramEnd += menu->mapSize;
        if (MOD(menu->vramEnd, 0x800) != 0)
            menu->vramEnd = DIV(menu->vramEnd, 0x800) * 0x800 + 0x800;
        menu->task.state = SHOP_LOAD_MAPS;
        break;
    case SHOP_LOAD_MAPS:
    {
        s32 i;

        {
            u8 ids[9];

            memcpy(ids, gShopMapGfx + 1, 9);
            for (i = 0; i < 9; i++)
            {
                menu->packed = menu_gfx_get(ids[i], NULL);
                menu->maps[i] = menu->vramEnd;
                MEM_FILL(0, (void *)(menu->vramEnd + 0x06000000), 0x800);
                menu->mapSize = unpack_to(menu->packed, (void *)(menu->vramEnd + 0x06000000), 0);
                menu->vramEnd += menu->mapSize;
                if (MOD(menu->vramEnd, 0x800) != 0)
                    menu->vramEnd = DIV(menu->vramEnd, 0x800) * 0x800 + 0x800;
            }
            menu->task.state = SHOP_INIT_BGS;
        }
        break;
    }
    case SHOP_INIT_BGS:
    {
        s32 len;

        if (gSys.gbPlayer == 0)
            menu->packed = menu_gfx_get(0x32, &len);
        else
            menu->packed = menu_gfx_get(0x33, &len);
        CpuCopy32(menu->packed, BG_PALETTE(0), len);
        gSys.bgPalDirty = 0xFFFF;
        REG_BUF_BG0VOFS = REG_BUF_BG1HOFS = 0;
        REG_BUF_BG1VOFS = REG_BUF_BG2HOFS = 0;
        REG_BUF_BG2VOFS = REG_BUF_BG3HOFS = 0;
        REG_BUF_BG3VOFS = REG_BUF_BG3VOFS = 0;
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        REG_BUF_BG3CNT = SHOP_INIT_BGCNT(menu, SHOP_MAP_BACKGROUND);
        if (menu->buying == 0)
        {
            REG_BUF_BG2CNT = SHOP_INIT_BGCNT(menu, SHOP_MAP_SELL);
            menu->dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        }
        else if (IS_GEAR_SHOP(menu))
        {
            REG_BUF_BG2CNT = SHOP_INIT_BGCNT(menu, SHOP_MAP_GEAR);
            REG_BUF_BG1CNT = SHOP_INIT_BGCNT(menu, SHOP_MAP_STATS);
            menu->dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON |
                            DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        }
        else
        {
            REG_BUF_BG2CNT = SHOP_INIT_BGCNT(menu, SHOP_MAP_BUY_ITEMS);
            menu->dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        }
        REG_BUF_DISPCNT = menu->dispcnt;
        menu->task.state = SHOP_WAIT_UNPACK;
        break;
    }
    case SHOP_WAIT_UNPACK:
        if (gUnpackQueueCount != 0)
            break;
        gUnpackMode = decompress_routine_tail;
        menu->redraw = SHOP_TEXTS_DRAW;
        menu->task.state = SHOP_FADE_IN;
        break;
    case SHOP_FADE_IN:
        shop_fade_in(menu);
        menu->task.state = SHOP_WAIT_FADE_IN;
        break;
    case SHOP_WAIT_FADE_IN:
        if (shop_is_fading(menu) != 0)
            break;
        if (menu->buying == 0)
            menu->task.state = SHOP_SELL;
        else if (IS_GEAR_SHOP(menu))
            menu->task.state = SHOP_BUY_GEAR;
        else
            menu->task.state = SHOP_BUY_ITEMS;
        break;
    case SHOP_SELL:
    {
        u8 result = shop_sell_input(menu);

        if (result == 1)
            break;
        if (result == SHOP_LEAVE)
            menu->task.state = SHOP_FADE_OUT;
        break;
    }
    case SHOP_BUY_ITEMS:
    {
        u8 result = 0;

        if (menu->handState == HAND_FLIES)
        {
            if (spline_path_step(menu->spline, &menu->handX, &menu->handY) == 0)
            {
                sprite_set_anim(menu->hand, 6, -1, NULL, 0);
                sprite_turn_on(menu->hand);
                menu->hand->flags.bits.mode = ANIM_VANISH;
                menu->redraw = SHOP_TEXTS_DRAW;
                menu->handState = HAND_ARRIVES;
                if (gParty->items[SHOP_ENTRY(menu)] == 0xFF)
                    gParty->items[SHOP_ENTRY(menu)] = menu->amount;
                else
                    gParty->items[SHOP_ENTRY(menu)] += menu->amount;
                gParty->coins -= menu->price * menu->amount;
                menu->pick &= 0x7F;
                menu->amount = 1;
                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (menu->handState == HAND_ARRIVES)
        {
            if (menu->hand->flags.bits.animDone)
            {
                menu->handState = HAND_IDLE;
                sprite_turn_on(menu->cursor);
                SHOP_CURSOR_TO_ROW(menu, SHOP_LIST_Y)
            }
        }
        else
        {
            result = shop_buy_input(menu);
        }
        if (result == 1)
            break;
        if (result == SHOP_LEAVE)
            menu->task.state = SHOP_FADE_OUT;
        break;
    }
    case SHOP_BUY_GEAR:
    {
        u8 result = 0;

        if (menu->handState == HAND_FLIES)
        {
            if (spline_path_step(menu->spline, &menu->handX, &menu->handY) == 0)
            {
                u8 counts[2];
                u8 *owned[2];
                u8 *slots[2];
                u8 *p;
                s32 k;

                memcpy(counts, gShopGearOrderSizes, 2);
                owned[0] = gParty->pantsCount;
                owned[1] = gParty->badgeCount;
                slots[0] = gParty->pantsOrder;
                slots[1] = gParty->badgeOrder;
                sprite_set_anim(menu->hand, 6, -1, NULL, 0);
                sprite_turn_on(menu->hand);
                if (menu->bro != 0xFF)
                {
                    menu->hand->x = 0x14;
                    menu->hand->y = 0x4C;
                }
                else
                {
                    menu->hand->x = 0xC0;
                    menu->hand->y = 0x2C;
                }
                menu->hand->flags.bits.mode = ANIM_VANISH;
                SHOP_REDRAW(menu)
                menu->handState = HAND_ARRIVES;
                p = owned[GEAR_LIST(menu)] + (SHOP_ENTRY(menu));
                if (*p == 0xFF)
                {
                    *p = 1;
                    for (k = 0; k < counts[GEAR_LIST(menu)]; k++)
                    {
                        if (slots[GEAR_LIST(menu)][k] == 0xFF)
                        {
                            slots[GEAR_LIST(menu)][k] = SHOP_ENTRY(menu);
                            break;
                        }
                    }
                }
                else
                {
                    *p += 1;
                }
                gParty->coins -= menu->prices[SHOP_PICK(menu)];
                if (menu->bro != 0xFF)
                {
                    gear_equip(GEAR_LIST(menu), SHOP_ENTRY(menu), menu->bro, 0);
                    menu->entries[SHOP_PICK(menu)] &= 0x7F;
                }
                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (menu->handState == HAND_ARRIVES)
        {
            if (menu->hand->flags.bits.animDone)
            {
                menu->broPick = 0;
                menu->pick &= 0x7F;
                REG_BUF_BG1CNT = SHOP_BGCNT(menu, SHOP_MAP_LIST_STATS + menu->statsBro);
                menu->handState = HAND_IDLE;
                sprite_turn_on(menu->cursor);
                SHOP_CURSOR_TO_ROW(menu, GEAR_LIST_Y)
                SHOP_REDRAW(menu)
            }
        }
        else
        {
            result = shop_gear_input(menu);
        }
        if (result == 1)
            break;
        if (result == SHOP_LEAVE)
            menu->task.state = SHOP_FADE_OUT;
        break;
    }
    case SHOP_FADE_OUT:
        shop_fade_out(menu);
        menu->task.state = SHOP_CLOSE;
        break;
    case SHOP_CLOSE:
    {
        u8 busy = shop_is_fading(menu);

        if (busy == 0)
        {
            BG_PALETTE(0)[0] = 0;
            gSys.bgPalDirty = 1;
            gSys.keyMask = menu->savedKeyMask;
            menu->keySettings->delay = menu->savedKeyDelay;
            menu->keySettings->interval = menu->savedKeyInterval;
            if (menu != NULL)
                shop_menu_destroy(menu, 3);
            task_resume(menu->task.parent);
        }
        break;
    }
    }
}

/* The sell list. A asks how many to sell, then sells them; what has run out leaves the list. Returns SHOP_LEAVE when B
   closes the shop or nothing is left to sell. */
u8 shop_sell_input(struct ShopMenu *menu)
{
    struct KeyRecord *keys;
    u16 up;

    if (menu->pick & SHOP_CHOSEN)
    {
        struct KeyRecord *input;

        if (menu->keySettings->pressed & A_BUTTON)
        {
            u16 *lists[3];
            s32 total;
            s32 list;
            s32 i;

            total = menu->count;
            list = 0;
            if (IS_ITEM_ENTRY(menu, SHOP_PICK(menu)))
            {
                gParty->items[menu->entries[SHOP_PICK(menu)]] -= menu->amount;
                if (gParty->items[menu->entries[SHOP_PICK(menu)]] == 0)
                    list = 1;
            }
            else if (IS_PANTS_ENTRY(menu, SHOP_PICK(menu)))
            {
                gParty->pantsCount[menu->entries[SHOP_PICK(menu)]] -= menu->amount;
                if (NONE_TO_SELL(gParty->pantsCount, WORN_PANTS, menu->entries[SHOP_PICK(menu)]))
                    list = 2;
            }
            else if (IS_BADGE_ENTRY(menu, SHOP_PICK(menu)))
            {
                gParty->badgeCount[menu->entries[SHOP_PICK(menu)]] -= menu->amount;
                if (NONE_TO_SELL(gParty->badgeCount, WORN_BADGE, menu->entries[SHOP_PICK(menu)]))
                    list = 3;
            }
            gParty->coins += menu->price * menu->amount;
            if (gParty->coins > 9999)
                gParty->coins = 9999;
            menu->price = 0;
            play_sound(SE_ITEM_USED, -1);
            if (list != 0)
            {
                lists[0] = &menu->itemCount;
                lists[1] = &menu->pantsCount;
                lists[2] = &menu->badgeCount;
                for (i = SHOP_PICK(menu); i < menu->count - 1; i++)
                {
                    menu->entries[i] = menu->entries[i + 1];
                    menu->basePrices[i] = menu->basePrices[i + 1];
                    menu->prices[i] = menu->prices[i + 1];
                }
                menu->entries[menu->count - 1] = 0xFF;
                menu->basePrices[menu->count - 1] = 0xFFFF;
                menu->prices[menu->count - 1] = 0xFFFF;
                (*lists[list - 1])--;
                menu->count--;
            }
            if (menu->count == 0)
            {
                sprite_turn_off(menu->cursor);
                return SHOP_LEAVE;
            }
            if (total == 7 && menu->count == 6)
            {
                menu->pick = 0;
                menu->row = 0;
            }
            else
            {
                menu->pick &= 0x7F;
                if (menu->count - 1 < menu->pick)
                {
                    menu->pick = menu->count - 1;
                    if (menu->count - 1 <= 5 && menu->pick < menu->row)
                        menu->row = menu->pick;
                }
            }
            menu->amount = 1;
            SHOP_CURSOR_TO_ROW(menu, SHOP_LIST_Y)
            SHOP_REDRAW(menu)
        }
        input = menu->keySettings;
        if (input->pressed & B_BUTTON)
        {
            SHOP_AMOUNT_CLOSE(menu)
            return 0;
        }
        SHOP_AMOUNT_INPUT(menu, input)
        return 0;
    }

    keys = menu->keySettings;
    if (keys->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return SHOP_LEAVE;
    }
    if (keys->pressed & A_BUTTON)
    {
        menu->amount = 1;
        if (IS_ITEM_ENTRY(menu, menu->pick))
        {
            menu->amountMax = gParty->items[menu->entries[menu->pick]];
            menu->price = menu->prices[menu->pick];
        }
        else if (IS_PANTS_ENTRY(menu, menu->pick))
        {
            SHOP_MAY_SELL(menu, gParty->pantsCount, WORN_PANTS, menu->entries[menu->pick]);
            menu->price = menu->prices[menu->pick];
        }
        else if (IS_BADGE_ENTRY(menu, menu->pick))
        {
            SHOP_MAY_SELL(menu, gParty->badgeCount, WORN_BADGE, menu->entries[menu->pick]);
            menu->price = menu->prices[menu->pick];
        }
        menu->pick |= SHOP_CHOSEN;
        menu->cursor->x = 0xA4;
        menu->cursor->y = 0x72;
        menu->greeting = 0;
        SHOP_REDRAW(menu)
        play_sound(SE_MENU_CONFIRM, -1);
        return 0;
    }
    up = keys->fired & DPAD_UP;
    if (up)
    {
        SHOP_LIST_UP(menu)
    }
    else if (keys->fired & DPAD_DOWN)
    {
        SHOP_LIST_DOWN(menu)
    }
    else
    {
        return 0;
    }
    menu->cursor->y = menu->row * 11 + SHOP_LIST_Y;
    play_sound(SE_MENU_MOVE, -1);
    shop_sell_rate_update(menu);
    SHOP_REDRAW(menu)
    return 0;
}

/* The list of an item shop. A asks how many to buy (99 of a kind at most), then the hand carries them to the bag. */
u8 shop_buy_input(struct ShopMenu *menu)
{
    struct KeyRecord *keys;
    u16 up;

    if (menu->pick & SHOP_CHOSEN)
    {
        struct KeyRecord *input;

        if (menu->keySettings->pressed & A_BUTTON)
        {
            SHOP_HAND_TO_BAG(menu, SHOP_LIST_Y - 4)
            play_sound(SE_MENU_CONFIRM, -1);
            sprite_turn_off(menu->cursor);
        }
        input = menu->keySettings;
        if (input->pressed & B_BUTTON)
        {
            SHOP_AMOUNT_CLOSE(menu)
            return 0;
        }
        SHOP_AMOUNT_INPUT(menu, input)
        return 0;
    }

    keys = menu->keySettings;
    if (keys->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return SHOP_LEAVE;
    }
    if (keys->pressed & A_BUTTON)
    {
        u16 price = menu->prices[menu->pick];
        u16 most = UDIV(gParty->coins, price);
        u8 owned;

        if (gParty->items[SHOP_ENTRY(menu)] != 99 && price <= gParty->coins)
        {
            menu->amount = 1;
            if (most > 99)
                most = 99;
            if (gParty->items[SHOP_ENTRY(menu)] != 0xFF)
            {
                owned = gParty->items[SHOP_ENTRY(menu)];
                if (owned + most > 99)
                    most = 99 - owned;
            }
            menu->amountMax = most;
            menu->price = price;
            menu->pick |= SHOP_CHOSEN;
            menu->cursor->x = 0xA4;
            menu->cursor->y = 0x72;
            menu->greeting = 0;
            SHOP_REDRAW(menu)
            play_sound(SE_MENU_CONFIRM, -1);
            return 0;
        }
        else
        {
            play_sound(SE_MENU_INVALID, -1);
            return 0;
        }
    }
    up = keys->fired & DPAD_UP;
    if (up)
    {
        SHOP_LIST_UP(menu)
        menu->cursor->y = menu->row * 11 + SHOP_LIST_Y;
        menu->rate = shop_price(menu, 0, gItemTable[SHOP_ENTRY(menu)].rateClass, WEARERS_BOTH, 0);
        SHOP_REDRAW(menu)
        play_sound(SE_MENU_MOVE, -1);
    }
    else if (keys->fired & DPAD_DOWN)
    {
        SHOP_LIST_DOWN(menu)
        menu->cursor->y = menu->row * 11 + SHOP_LIST_Y;
        menu->rate = shop_price(menu, 0, gItemTable[SHOP_ENTRY(menu)].rateClass, WEARERS_BOTH, 0);
        SHOP_REDRAW(menu)
        play_sound(SE_MENU_MOVE, -1);
    }
    return 0;
}

/* The gear shop: first the kind of gear, then the list, then whether to buy it and who puts it on (or nobody). The hand
   carries it there. L and R show the stats of the other bro. */
u8 shop_gear_input(struct ShopMenu *menu)
{
    struct Room *room = (struct Room *)menu->task.parent;
    u8 *carried[2];
    u32 chosen;

    carried[0] = gParty->pantsCount;
    carried[1] = gParty->badgeCount;
    if (menu->gearList & GEAR_LIST_OPEN)
    {
        if (menu->broPick & SHOP_CHOSEN)
        {
            if (menu->keySettings->pressed & A_BUTTON)
            {
                if (GEAR_LIST(menu) != GEAR_PANTS)
                {
                    if (!room->together && !room->switching)
                    {
                        if (!(menu->broPick & 0x7F))
                            menu->bro = room->leader;
                        else
                            menu->bro = 0xFF;
                    }
                    else if ((menu->broPick & 0x7F) == 2)
                        menu->bro = 0xFF;
                    else
                        menu->bro = menu->broPick & 0x7F;
                }
                else if (!room->together && !room->switching)
                {
                    if (!(menu->broPick & 0x7F))
                        menu->bro = room->leader;
                    else
                        menu->bro = 0xFF;
                }
                else
                {
                    u8 bro = menu->broPick & 0x7F;
                    u8 wearers = gPantsTable[SHOP_ENTRY(menu)].wearers;

                    if (bro != (wearers + 1) >> 1)
                    {
                        if (wearers == 3)
                            menu->bro = bro;
                        else
                            menu->bro = wearers - 1;
                    }
                    else
                        menu->bro = 0xFF;
                }
                menu->handState = HAND_FLIES;
                menu->handPath[0][0] = 0x1C;
                menu->handPath[0][1] = menu->row * 11 + 8;
                if (menu->bro != 0xFF)
                {
                    menu->handPath[2][0] = 0x10;
                    menu->handPath[2][1] = 0x48;
                    menu->handPath[1][0] = 0;
                    menu->handPath[1][1] = DIV(menu->handPath[0][1] + menu->handPath[2][1], 2);
                    play_sound(SE_MENU_CONFIRM, -1);
                }
                else
                {
                    menu->handPath[2][0] = 0xC0;
                    menu->handPath[2][1] = 0x2C;
                    menu->handPath[1][0] = 0xC0;
                    menu->handPath[1][1] = menu->row * 11 + 8;
                    play_sound(SE_MENU_BACK, -1);
                }
                spline_path_start(menu->spline, menu->handPath[0], 3, 0xA00);
                menu->handX = 0x1C00;
                menu->handY = (menu->row * 11 + 8) << 8;
                sprite_turn_off(menu->cursor);
            }
            else if (menu->keySettings->pressed & B_BUTTON)
            {
                menu->bro = 0xFF;
                SHOP_HAND_TO_BAG(menu, GEAR_LIST_Y - 4)
                sprite_turn_off(menu->cursor);
                play_sound(SE_MENU_BACK, -1);
            }
            else if (menu->keySettings->pressed & DPAD_LEFT)
            {
                if (menu->broPick & 0x7F)
                {
                    menu->broPick--;
                    menu->cursor->x = SHOP_BRO_X(menu->broPick & 0x7F);
                }
                play_sound(SE_MENU_MOVE, -1);
            }
            else if (menu->keySettings->pressed & DPAD_RIGHT)
            {
                if (GEAR_LIST(menu) != GEAR_PANTS)
                {
                    if (!room->together && !room->switching)
                    {
                        if ((menu->broPick & 0x7F) != 1)
                        {
                            menu->broPick++;
                            menu->cursor->x = SHOP_BRO_X(menu->broPick & 0x7F);
                        }
                    }
                    else if ((menu->broPick & 0x7F) != 2)
                    {
                        menu->broPick++;
                        menu->cursor->x = SHOP_BRO_X(menu->broPick & 0x7F);
                    }
                }
                else if (!room->together && !room->switching &&
                         (gPantsTable[SHOP_ENTRY(menu)].wearers >> room->leader) & 1)
                {
                    if ((menu->broPick & 0x7F) != 1)
                    {
                        menu->broPick++;
                        menu->cursor->x = SHOP_BRO_X(menu->broPick & 0x7F);
                    }
                }
                else if ((menu->broPick & 0x7F) != (gPantsTable[SHOP_ENTRY(menu)].wearers + 1) >> 1)
                {
                    menu->broPick++;
                    menu->cursor->x = SHOP_BRO_X(menu->broPick & 0x7F);
                }
                play_sound(SE_MENU_MOVE, -1);
            }
        }
        else if ((chosen = menu->pick & SHOP_CHOSEN) != 0)
        {
            struct KeyRecord *input = menu->keySettings;
            u16 keys = input->pressed;

            if (keys & B_BUTTON)
            {
                SHOP_GEAR_UNCHOOSE(menu)
            }
            else if (keys & A_BUTTON)
            {
                if (menu->broPick != 0)
                {
                    SHOP_GEAR_UNCHOOSE(menu)
                }
                else
                {
                    if (!room->together && !room->switching && !GEAR_LIST(menu) &&
                        !((gPantsTable[SHOP_ENTRY(menu)].wearers >> room->leader) & 1))
                    {
                        menu->bro = 0xFF;
                        SHOP_HAND_TO_BAG(menu, GEAR_LIST_Y - 4)
                        sprite_turn_off(menu->cursor);
                    }
                    else
                    {
                        menu->broPick = SHOP_CHOSEN;
                        menu->cursor->x = SHOP_BRO_X(0);
                        SHOP_REDRAW(menu)
                    }
                    play_sound(SE_MENU_CONFIRM, -1);
                }
            }
            else if (input->fired & DPAD_LEFT)
            {
                if (menu->broPick == 1)
                {
                    menu->broPick = 0;
                    menu->cursor->x = SHOP_BRO_X(0);
                }
                play_sound(SE_MENU_MOVE, -1);
            }
            else if (input->fired & DPAD_RIGHT)
            {
                if (menu->broPick == 0)
                {
                    menu->broPick = 1;
                    menu->cursor->x = SHOP_BRO_X(1);
                }
                play_sound(SE_MENU_MOVE, -1);
            }
        }
        else
        {
            struct KeyRecord *input;
            u16 up;

            if (menu->keySettings->pressed & B_BUTTON)
            {
                menu->gearList &= 0x7F;
                menu->cursor->x = 0x24;
                menu->cursor->y = SHOP_TAB_Y(menu->gearList);
                REG_BUF_BG2CNT = SHOP_BGCNT(menu, SHOP_MAP_GEAR);
                REG_BUF_BG1CNT = SHOP_BGCNT(menu, SHOP_MAP_STATS + menu->statsBro);
                SHOP_REDRAW(menu)
                menu->greeting = 1;
                play_sound(SE_MENU_BACK, -1);
            }
            input = menu->keySettings;
            if (input->pressed & A_BUTTON)
            {
                if (carried[GEAR_LIST(menu)][menu->entries[menu->pick] & 0x7F] != 9 &&
                    menu->prices[menu->pick] <= gParty->coins)
                {
                    menu->broPick = chosen;
                    menu->pick |= SHOP_CHOSEN;
                    menu->cursor->x = SHOP_BRO_X(menu->broPick);
                    menu->cursor->y = 0x7E;
                    REG_BUF_BG1CNT = SHOP_BGCNT(menu, SHOP_MAP_STATS + menu->statsBro);
                    SHOP_REDRAW(menu)
                    play_sound(SE_MENU_CONFIRM, -1);
                }
                else
                {
                    play_sound(SE_MENU_INVALID, -1);
                }
            }
            else
            {
                up = input->fired & DPAD_UP;
                if (up)
                {
                    SHOP_LIST_UP(menu)
                    menu->cursor->y = menu->row * 11 + GEAR_LIST_Y;
                    play_sound(SE_MENU_MOVE, -1);
                    SHOP_GEAR_RATE_UPDATE(menu, SHOP_ENTRY(menu))
                    SHOP_REDRAW(menu)
                }
                else if (input->fired & DPAD_DOWN)
                {
                    SHOP_LIST_DOWN(menu)
                    menu->cursor->y = menu->row * 11 + GEAR_LIST_Y;
                    play_sound(SE_MENU_MOVE, -1);
                    SHOP_GEAR_RATE_UPDATE(menu, SHOP_ENTRY(menu))
                    SHOP_REDRAW(menu)
                }
            }
        }
    }
    else
    {
        struct KeyRecord *input = menu->keySettings;
        u16 keys = input->pressed;

        if (keys & B_BUTTON)
        {
            play_sound(SE_MENU_BACK, -1);
            return SHOP_LEAVE;
        }
        if (keys & A_BUTTON)
        {
            menu->count = menu->gearList != 0 ? menu->badgeCount : menu->pantsCount;
            menu->entries = menu->gearList != 0 ? menu->badges : menu->pants;
            menu->prices = menu->gearList != 0 ? menu->badgePrices : menu->pantsPrices;
            menu->pick = 0;
            menu->row = 0;
            menu->gearList |= GEAR_LIST_OPEN;
            SHOP_CURSOR_TO_ROW(menu, GEAR_LIST_Y)
            REG_BUF_BG2CNT = SHOP_BGCNT(menu, SHOP_MAP_GEAR_LIST);
            REG_BUF_BG1CNT = SHOP_BGCNT(menu, SHOP_MAP_LIST_STATS + menu->statsBro);
            SHOP_GEAR_RATE_UPDATE(menu, menu->entries[SHOP_PICK(menu)])
            menu->greeting = 0;
            SHOP_REDRAW(menu)
            play_sound(SE_MENU_CONFIRM, -1);
        }
        else if (input->fired & DPAD_UP)
        {
            if (menu->gearList == 1)
            {
                menu->gearList = 0;
                menu->cursor->y = SHOP_TAB_Y(GEAR_PANTS);
                SHOP_REDRAW(menu)
            }
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (input->fired & DPAD_DOWN)
        {
            if (menu->gearList == 0)
            {
                menu->gearList = 1;
                menu->cursor->y = SHOP_TAB_Y(GEAR_BADGES);
                SHOP_REDRAW(menu)
            }
            play_sound(SE_MENU_MOVE, -1);
        }
    }
    if (!(menu->pick & SHOP_CHOSEN) && (menu->keySettings->pressed & (R_BUTTON | L_BUTTON)))
    {
        menu->statsBro ^= 1;
        REG_BUF_BG1CNT = SHOP_BGCNT(menu, SHOP_MAP_STATS + menu->statsBro - (menu->gearList >> 7) * 2);
        SHOP_REDRAW(menu)
    }
    return 0;
}

/* Creates the cursor and the hand. */
void shop_sprites_init(struct ShopMenu *menu)
{
    menu->cursor = sprite_new(5, 0x6000, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->cursor, 0, -1, NULL, 0);
    sprite_turn_on(menu->cursor);
    if (menu->buying == 0 || !IS_GEAR_SHOP(menu))
    {
        menu->cursor->x = 0x24;
        menu->cursor->y = menu->pick * 11 + SHOP_LIST_Y;
    }
    else
    {
        menu->cursor->x = 0x24;
        menu->cursor->y = SHOP_TAB_Y(menu->gearList);
    }
    SPRITE_SET_PRIORITIES(menu->cursor, 0);
    menu->cursor->depth = 0xEFFF;
    SPRITE_PLAIN(menu->cursor);

    menu->hand = sprite_new(5, 0x6000, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->hand, 6, -1, NULL, 0);
    menu->hand->x = 0xC0;
    menu->hand->y = 0x2C;
    menu->hand->depth = 0xEFFF;
    SPRITE_SET_PRIORITIES(menu->hand, 0);
    SPRITE_PLAIN(menu->hand);
    menu->hand->flags.bits.mode = ANIM_VANISH;
    sprites_step_anims();
    sprites_draw();
    SORT_OAM_NODES();
}

/* Draws the numbers and icons of the menu: the flying hand, the price with the discount, the list, the coins, what the
   bros already have, the amount and the stats of a bro. Returns the next free OAM entry. */
u16 *shop_menu_draw(struct ShopMenu *menu, u16 *oam)
{
    u8 *carried[2];
    u16 tile;
    u16 rowTile;
    s32 listRow;
    u16 tailTile;
    u32 carriedCount;
    s32 i;

    if (menu->handState == HAND_FLIES)
    {
        if (menu->buying != 0)
        {
            if (IS_GEAR_SHOP(menu))
            {
                if (GEAR_LIST(menu) != GEAR_PANTS)
                    tile = TILE_BADGE;
                else
                    tile = TILE_PANTS + gPantsTable[SHOP_ENTRY(menu)].wearers;
            }
            else
            {
                tile = TILE_SHOP_ITEMS + gItemTable[SHOP_ENTRY(menu)].shopIcon;
            }
        }
        oam = DRAW_ICON(oam, menu->handX >> 8, menu->handY >> 8, tile);
    }

    if (menu->buying == 0 || !IS_GEAR_SHOP(menu) || (menu->gearList & GEAR_LIST_OPEN))
    {
        oam = draw_sprite(oam, 0xA5, 0xD, 0, 1, 1, 0x144, 1, 0, 0, 0);
        if (menu->buying == 0)
        {
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                      UDIV(menu->basePrices[SHOP_PICK(menu)], 4), oam, 0xA8, 8, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, menu->rate, oam, 0xBF, 5, 3, 6, 6);
            oam = draw_sprite(oam, 0xC8, 0x10, 0, 1, 0, TILE_PLUS, 2, 1, 0, 0);
            oam = draw_sprite(oam, 0xD2, 0xC, 0, 0, 0, TILE_PERCENT, 2, 1, 0, 0);
            {
                s32 j;
                for (j = 0; j < 2; j++)
                {
                    s32 wears = (menu->wearers >> j) & 1;

                    if (wears)
                        oam = draw_sprite(oam, 0xD9 + j * 3, 8 + j * 8, 0, 1, 0, TILE_WEARER + j * 2, 2, 2, 0,
                                          0);
                }
            }
        }
        else
        {
            if (IS_GEAR_SHOP(menu))
            {
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                          GEAR_LIST(menu) ? gBadgeTable[SHOP_ENTRY(menu)].price
                                                          : gPantsTable[SHOP_ENTRY(menu)].price,
                                          oam, 0xA8, 8, 3, -1, -1);
            }
            else
            {
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gItemTable[SHOP_ENTRY(menu)].price,
                                          oam, 0xA8, 8, 3, -1, -1);
            }
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, menu->rate, oam, 0xBF, 5, 3, 6, 6);
            oam = draw_sprite(oam, 0xC8, 0x10, 0, 1, 0, TILE_MINUS, 2, 1, 0, 0);
            oam = draw_sprite(oam, 0xD2, 0xC, 0, 0, 0, TILE_PERCENT, 2, 1, 0, 0);
            {
                s32 j;
                for (j = 0; j < 2; j++)
                {
                    s32 wears = (menu->wearers >> j) & 1;

                    if ((u8)wears)
                        oam = draw_sprite(oam, 0xD9 + j * 3, 8 + j * 8, 0, 1, 0, TILE_WEARER + j * 2, 2, 2, 0,
                                          0);
                }
            }
        }

        if (menu->buying == 0 || !IS_GEAR_SHOP(menu))
        {
            if (menu->row <= 1)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x278, 2, 0, 0, 0);
            else if (menu->row <= 3)
            {
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x27C, 2, 0, 0, 0);
            }
            else
            {
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x284, 2, 0, 0, 0);
                oam = draw_sprite(oam, 0xA0, 0x38, 0, 0, 1, 0x28C, 2, 0, 0, 0);
            }
        }
        else if (menu->row == 0)
            oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x156, 2, 0, 0, 0);
        else if (menu->row <= 2)
            oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x278, 2, 0, 0, 0);
        else if (menu->row <= 4)
        {
            oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x27C, 2, 0, 0, 0);
        }
        else
        {
            oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x284, 2, 0, 0, 0);
            oam = draw_sprite(oam, 0xA0, 0x38, 0, 0, 1, 0x28C, 2, 0, 0, 0);
        }
    }

    if (menu->buying != 0)
    {
        if (IS_GEAR_SHOP(menu))
        {
            u8 hi = menu->gearList & GEAR_LIST_OPEN;

            if (hi)
            {
                oam = draw_sprite(oam, 8, 0x43, 0, 2, 2, GEAR_LIST(menu) * 8 + TILE_GEAR_LISTS, 2, 2, 0, 0);
            }
            else
            {
                oam = draw_sprite(oam, 0x18, 0x20, 0, 2, 2, TILE_GEAR_LISTS, 2, 2, hi, hi);
                oam = draw_sprite(oam, 0x18, 0x3A, 0, 2, 2, TILE_GEAR_LISTS + 8, 2, 2, hi, hi);
            }
        }
        else
        {
            oam = draw_sprite(oam, 0, 0, 0, 0, 2, 0x220, 1, 2, 0, 0);
        }
    }
    if ((menu->buying == 0 || !IS_GEAR_SHOP(menu) || (menu->gearList & GEAR_LIST_OPEN)) && menu->count > 6)
    {
        for (i = 0; i < 2; i++)
            oam = draw_sprite(oam, 0x50, i * 0x48 + ((menu->gearList & GEAR_LIST_OPEN) ? 0 : 0x10), 0, 0, 0,
                              TILE_LIST_ARROW, 0, 2, 0, i);
    }

    if (menu->buying == 0)
    {
        s32 idx;
        s32 row;
        u8 wornBy;

        SHOP_FIRST_ROW(menu, idx);
        for (row = 0; menu->count <= 5 ? row < menu->count : row <= 5;)
        {
            u32 item = menu->entries[idx];
            s32 y;

            wornBy = 0;
            if (IS_ITEM_ENTRY(menu, idx))
            {
                rowTile = TILE_ITEMS + gItemTable[item].icon;
            }
            else if (IS_PANTS_ENTRY(menu, idx))
            {
                if (item == gParty->bros[0].gear[WORN_PANTS] && item == gParty->bros[1].gear[WORN_PANTS])
                    wornBy = 3;
                else if (item == gParty->bros[0].gear[WORN_PANTS])
                    wornBy = 1;
                else if (item == gParty->bros[1].gear[WORN_PANTS])
                    wornBy = 2;
                rowTile = TILE_PANTS + gPantsTable[item].wearers;
            }
            else if (IS_BADGE_ENTRY(menu, idx))
            {
                if (item == gParty->bros[0].gear[WORN_BADGE])
                {
                    if (item == gParty->bros[1].gear[WORN_BADGE])
                        wornBy = 3;
                    else
                        wornBy = 1;
                }
                else if (item == gParty->bros[1].gear[WORN_BADGE])
                    wornBy = 2;
                rowTile = TILE_BADGE;
            }
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, menu->prices[idx], oam, 0x88,
                                      row * 11 + 0x14, 3, -1, -1);
            y = row * 11 + 0x18;
            oam = DRAW_ICON(oam, 0x1C, y, rowTile);
            if (wornBy == 3)
            {
                idx++;
                row++;
                oam = DRAW_ICON(oam, 0xE, y, TILE_WORN_BY_MARIO);
                oam = DRAW_ICON(oam, 0x14, y, TILE_WORN_BY_LUIGI);
            }
            else
            {
                idx++;
                row++;
                if (wornBy != 0)
                    oam = DRAW_ICON(oam, 0x14, y, wornBy + TILE_WORN_BY_MARIO - 1);
            }
            if (idx >= menu->count)
                idx = 0;
        }
    }
    else if (IS_GEAR_SHOP(menu))
    {
        if (menu->gearList & GEAR_LIST_OPEN)
        {
            s32 idx;
            u8 wornBy;

            SHOP_FIRST_ROW(menu, idx);
            for (listRow = 0; menu->count <= 5 ? listRow < menu->count : listRow <= 5; listRow++)
            {
                u32 item = menu->entries[idx] & 0x7F;
                u16 price;
                u16 icon;

                wornBy = 0;
                if (GEAR_LIST(menu) != GEAR_PANTS)
                {
                    if (item == gParty->bros[0].gear[WORN_BADGE] && item == gParty->bros[1].gear[WORN_BADGE])
                        wornBy = 3;
                    else if (item == gParty->bros[0].gear[WORN_BADGE])
                        wornBy = 1;
                    else if (item == gParty->bros[1].gear[WORN_BADGE])
                        wornBy = 2;
                    price = menu->prices[idx];
                    icon = TILE_BADGE;
                }
                else
                {
                    if (item == gParty->bros[0].gear[WORN_PANTS])
                    {
                        if (item == gParty->bros[1].gear[WORN_PANTS])
                            wornBy = 3;
                        else
                            wornBy = 1;
                    }
                    else if (item == gParty->bros[1].gear[WORN_PANTS])
                        wornBy = 2;
                    price = menu->prices[idx];
                    icon = TILE_PANTS + gPantsTable[item].wearers;
                }
                oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, price, oam, 0x88, listRow * 11 + 4, 3,
                                          -1, -1);
                oam = DRAW_ICON(oam, 0x1C, listRow * 11 + 8, icon);
                /* Both bros wear it: two markers; one bro: one marker. */
                if (wornBy == 3)
                {
                    for (i = 0; i < 2; i++)
                        oam = DRAW_ICON(oam, 0xE + i * 6, listRow * 11 + 8, TILE_WORN_BY_MARIO + i);
                }
                else if (wornBy != 0)
                {
                    oam = DRAW_ICON(oam, 0x14, listRow * 11 + 8, wornBy + TILE_WORN_BY_MARIO - 1);
                }
                if (menu->entries[idx] & SHOP_ENTRY_NEW)
                    oam = draw_sprite(oam, 0xC, listRow * 11 + 8, 0, 1, 0, TILE_NEW, 2, 2, 0, 0);
                idx++;
                if (idx >= menu->count)
                    idx = 0;
            }
        }
    }
    else
    {
        s32 idx;
        s32 row;

        SHOP_FIRST_ROW(menu, idx);
        for (row = 0; menu->count <= 5 ? row < menu->count : row <= 5; row++)
        {
            u8 item = menu->entries[idx] & 0x7F;
            s32 y;

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, menu->prices[idx], oam, 0x88,
                                      row * 11 + 0x14, 3, -1, -1);
            y = row * 11 + 0x18;
            oam = DRAW_ICON(oam, 0x1C, y, TILE_SHOP_ITEMS + gItemTable[item].shopIcon);
            if (menu->entries[idx] & SHOP_ENTRY_NEW)
                oam = draw_sprite(oam, 0xC, y, 0, 1, 0, TILE_NEW, 2, 2, 0, 0);
            idx++;
            if (idx >= menu->count)
                idx = 0;
        }
    }

    oam = draw_number_sprites(NUMBER_RIGHT, gParty->coins, oam, 0xC0, 0x48, 4, -1, 7);
    if (menu->buying != 0)
    {
        if (IS_GEAR_SHOP(menu))
        {
            u8 *count;

            if (menu->gearList & GEAR_LIST_OPEN)
            {
                carried[0] = gParty->pantsCount;
                carried[1] = gParty->badgeCount;
                if (GEAR_LIST(menu) != GEAR_PANTS)
                    oam = DRAW_ICON(oam, 0xC0, 0x2C, TILE_BADGE);
                else
                    oam = DRAW_ICON(oam, 0xC0, 0x2C, TILE_PANTS + gPantsTable[SHOP_ENTRY(menu)].wearers);
                count = &carried[GEAR_LIST(menu)][SHOP_ENTRY(menu)];
                if (*count == 0xFF)
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, 0, oam, 0xC0, 0x30, 2, -1, -1);
                else
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, *count, oam, 0xC0, 0x30, 2, -1,
                                              -1);
            }
        }
        else
        {
            oam = DRAW_ICON(oam, 0xC0, 0x2C, TILE_SHOP_ITEMS + gItemTable[SHOP_ENTRY(menu)].shopIcon);
            if (gParty->items[SHOP_ENTRY(menu)] == 0xFF)
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, 0, oam, 0xC0, 0x30, 2, -1, -1);
            else
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->items[SHOP_ENTRY(menu)],
                                          oam, 0xC0, 0x30, 2, -1, -1);
        }
    }
    else
    {
        u8 item = SHOP_ENTRY(menu);

        if (IS_ITEM_ENTRY(menu, SHOP_PICK(menu)))
        {
            tailTile = TILE_ITEMS + gItemTable[item].icon;
            carriedCount = gParty->items[item];
        }
        else if (IS_PANTS_ENTRY(menu, SHOP_PICK(menu)))
        {
            tailTile = TILE_PANTS + gPantsTable[item].wearers;
            carriedCount = gParty->pantsCount[item];
        }
        else if (IS_BADGE_ENTRY(menu, SHOP_PICK(menu)))
        {
            tailTile = TILE_BADGE;
            carriedCount = gParty->badgeCount[item];
        }
        oam = DRAW_ICON(oam, 0xC0, 0x2C, tailTile);
        oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, carriedCount, oam, 0xC0, 0x30, 2, -1, -1);
    }

    if (menu->pick & SHOP_CHOSEN)
    {
        if (!IS_GEAR_SHOP(menu) || menu->buying == 0)
        {
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, menu->amount, oam, 0x9C, 0x68, 3, -1,
                                      -1);
            oam = draw_sprite(oam, 0xB3, 0x6D, 0, 0, 0, TILE_ARROW, 1, 0, 0, 0);
            if (menu->amountMax > 1)
            {
                s32 n;

                for (n = 0; n < 2; n++)
                    oam = draw_sprite(oam, 0xA4, 0x64 + n * 0x13, 0, 0, 0, TILE_LIST_ARROW, 0, 2, 0, n);
            }
            if (menu->buying == 0)
                oam = draw_number_sprites(NUMBER_CENTERED, menu->price * menu->amount, oam, 0xBB, 0x68, 4, -1,
                                          -1);
            else
                oam = draw_number_sprites(NUMBER_CENTERED, menu->price * menu->amount, oam, 0xBB, 0x68, 4, -1,
                                          -1);
        }
    }
    if (menu->buying == 0)
        return oam;
    if (IS_GEAR_SHOP(menu))
    {
        u8 hi = menu->pick & SHOP_CHOSEN;

        if (hi == 0)
        {
            if (menu->gearList & GEAR_LIST_OPEN)
            {
                u8 worn[2] = { gParty->bros[menu->statsBro].gear[WORN_PANTS],
                               gParty->bros[menu->statsBro].gear[WORN_BADGE] };
                if (GEAR_LIST(menu) == GEAR_PANTS)
                {
                    oam = DRAW_STAT_NAME(oam, 8, 0x64, TILE_HP);
                    oam = DRAW_STAT_NAME(oam, 0x70, 0x64, TILE_DEF);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                              gParty->bros[menu->statsBro].maxHp, oam, 0x28, 0x64, 3, -1, -1);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                              gParty->bros[menu->statsBro].def, oam, 0x90, 0x64, 3, -1, -1);
                    oam = draw_pants_stats(oam, menu->statsBro, worn[GEAR_LIST(menu)], SHOP_ENTRY(menu), 1);
                }
                else if (GEAR_LIST(menu) == GEAR_BADGES)
                {
                    oam = DRAW_STAT_NAME(oam, 8, 0x64, TILE_BP);
                    oam = DRAW_STAT_NAME(oam, 0x70, 0x64, TILE_POW);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                              gParty->bros[menu->statsBro].maxBp, oam, 0x28, 0x64, 3, -1, -1);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                              gParty->bros[menu->statsBro].pow, oam, 0x90, 0x64, 3, -1, -1);
                    oam = draw_badge_stats(oam, menu->statsBro, worn[GEAR_LIST(menu)], SHOP_ENTRY(menu), 1);
                }
            }
            oam = draw_sprite(oam, 0x1C, 0x46, 0, 0, 1, 0x14E, 1, 0, 0, 0);
            oam = draw_sprite(oam, 0x6C, 0x46, 0, 0, 1, 0x152, 1, 0, 0, 0);
        }
    }
    return oam;
}
