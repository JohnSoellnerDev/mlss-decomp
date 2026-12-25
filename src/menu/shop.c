/* The menu of a shop: buying, selling, and putting on what was bought. */

#include <string.h>

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/spline_path.h"
#include "menu/file_select.h"
#include "menu/gear.h"
#include "menu/menu_draw.h"
#include "menu/menu_sprites.h"
#include "menu/shop.h"
#include "menu/shop_goods.h"
#include "script/menu_script.h"
#include "script/script_vars.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/menu_sound.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/shop_menu.h"
#include "struct/spline_path.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"

/* The y of the cursor on the first row of the list, in a shop for items and in one for gear */
#define SHOP_LIST_Y 0x1C
#define GEAR_LIST_Y 0xC

/* The y of the cursor on "pants" and "badges", and its x on the answers below the list */
#define SHOP_TAB_Y(list) ((list) * 24 + 43)
#define SHOP_BRO_X(i)    ((i) * 62 + 24)

/* What the input functions return when the shop is to close */
#define SHOP_LEAVE 2

#define SHOP_CURSOR_TO_ROW(menu, y0) \
    (menu)->cursor->x = 36;          \
    (menu)->cursor->y = LIST_ROW_Y((menu)->row, y0);

/* The cursor moves in the list, which wraps around; a list longer than the screen scrolls when the cursor is
 * on its first or last row. */
#define SHOP_LIST_UP(menu)                                               \
    if ((menu)->pick == 0)                                               \
        (menu)->pick = (menu)->count - 1;                                \
    else                                                                 \
        (menu)->pick--;                                                  \
                                                                         \
    if ((menu)->count <= SHOP_ROWS && (menu)->pick == (menu)->count - 1) \
        (menu)->row = (menu)->count - 1;                                 \
    else if ((menu)->row != 0)                                           \
        (menu)->row--;

#define SHOP_LIST_DOWN(menu)                             \
    if ((menu)->pick == (menu)->count - 1)               \
        (menu)->pick = 0;                                \
    else                                                 \
        (menu)->pick++;                                  \
                                                         \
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
                                                  \
    play_sound(SE_MENU_MOVE, -1);

/* B leaves the choice of the amount, or of what to do with the gear: back to the list. */
#define SHOP_AMOUNT_CLOSE(menu)           \
    (menu)->pick &= (u8)~SHOP_CHOSEN;     \
    (menu)->amount = 1;                   \
    SHOP_CURSOR_TO_ROW(menu, SHOP_LIST_Y) \
    SHOP_REDRAW(menu)                     \
    play_sound(SE_MENU_BACK, -1);

#define SHOP_GEAR_UNCHOOSE(menu)                                               \
    (menu)->pick &= (u8)~SHOP_CHOSEN;                                          \
    REG_BUF_BG1CNT = SHOP_BGCNT(menu, SHOP_MAP_LIST_STATS + (menu)->statsBro); \
    SHOP_CURSOR_TO_ROW(menu, GEAR_LIST_Y)                                      \
    SHOP_REDRAW(menu)                                                          \
    play_sound(SE_MENU_BACK, -1);

/* All the pieces of gear `id` that are left are worn. */
#define NONE_TO_SELL(owned, worn, id)                                                  \
    ((owned)[id] == 0 ||                                                               \
     ((owned)[id] == 2 && gParty->bros[PARTY_MARIO].gear[worn] == (id) &&              \
      gParty->bros[PARTY_MARIO].gear[worn] == gParty->bros[PARTY_LUIGI].gear[worn]) || \
     ((owned)[id] == 1 &&                                                              \
      (gParty->bros[PARTY_MARIO].gear[worn] == (id) || gParty->bros[PARTY_LUIGI].gear[worn] == (id))))

/* What is worn is not for sale. */
#define SHOP_MAY_SELL(menu, owned, worn, id)          \
    (menu)->amountMax = (owned)[id];                  \
    if (gParty->bros[PARTY_MARIO].gear[worn] == (id)) \
        (menu)->amountMax--;                          \
    if (gParty->bros[PARTY_LUIGI].gear[worn] == (id)) \
    (menu)->amountMax--

/* The hand flies in a curve; it starts at the row of the entry. */
#define SHOP_HAND_START(menu, y0)                                         \
    spline_path_start((menu)->spline, (menu)->handPath[0], 3, FIXED(10)); \
    (menu)->handX = PIXELS(28);                                           \
    (menu)->handY = PIXELS(LIST_ROW_Y((menu)->row, y0));

#define SHOP_HAND_TO_BAG(menu, y0)                        \
    (menu)->handState = HAND_FLIES;                       \
    (menu)->handPath[0][0] = 28;                          \
    (menu)->handPath[0][1] = LIST_ROW_Y((menu)->row, y0); \
    (menu)->handPath[2][0] = 192;                         \
    (menu)->handPath[2][1] = 44;                          \
    (menu)->handPath[1][0] = 192;                         \
    (menu)->handPath[1][1] = LIST_ROW_Y((menu)->row, y0); \
    SHOP_HAND_START(menu, y0)

/* The entry in the first row of the screen (the list wraps around) */
#define SHOP_FIRST_ROW(menu, i)          \
    (i) = SHOP_PICK(menu) - (menu)->row; \
    if ((i) < 0)                         \
    (i) = (menu)->count + SHOP_PICK(menu) - (menu)->row

/* The control register of a background that shows one of the shop's maps (screen block, priority 2) */
#define SHOP_BGCNT(menu, map)      (((menu)->maps[map] >> 11) << 8 | 2)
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
                                                         \
    (menu)->rate = shop_price(menu, 0, (menu)->rateClass, (menu)->wearers, 0);

/* The goods of the four kinds of shops. An entry < 0 starts the goods of the next stage of the story; in a
 * gear shop bit 7 marks a badge. */
struct ShopGoods
{
    const s16 *list[4];
};

#define IS_BADGE_GOODS(entry) (GOODS_KIND(entry) == GOODS_BADGE)

/* The stage of the story the goods depend on (1-5), and whether a shop has something new since */
#define FLAG_SHOP_STAGE(stage)    (0x227 + (stage))
#define FLAG_SHOP_NEW_GOODS(shop) (0x237 + (shop))

extern const u8 gClassShopMenu[];
extern const u8 gHeapTagShopDrawTask[];
extern const u8 gHeapTagShopFader[];
extern const u8 gHeapTagShopHandPath[];

/* ==========================================================================
 * The task
 * ========================================================================== */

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
    menu->spline = NEW(spline_path_clear(heap_new(sizeof(struct SplinePath), 0, gHeapTagShopHandPath, 1)));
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
    dma_cancel_request((u32)BG_MAP(26));
    sprites_free();

    if (menu->script != NULL)
        menu_script_destroy(menu->script, 3);
    if (menu->textMap != NULL)
        heap_delete_array(menu->textMap);
    if (menu->buying == 0)
    {
        if (menu->prices != NULL)
            heap_delete_array(menu->prices);
        if (menu->basePrices != NULL)
            heap_delete_array(menu->basePrices);

        last = menu->entries;
        if (last != NULL)
            heap_delete_array(last);
    }
    else if (IS_GEAR_SHOP(menu))
    {
        if (menu->pantsPrices != NULL)
            heap_delete_array(menu->pantsPrices);
        if (menu->badgePrices != NULL)
            heap_delete_array(menu->badgePrices);
        if (menu->pants != NULL)
            heap_delete_array(menu->pants);

        last = menu->badges;
        if (last != NULL)
            heap_delete_array(last);
    }
    else
    {
        if (menu->prices != NULL)
            heap_delete_array(menu->prices);
        last = menu->entries;
        if (last != NULL)
            heap_delete_array(last);
    }

    heap_delete(menu->spline);
    menu->spline = NULL;
    if (menu->fader != NULL)
        palette_fader_destroy(menu->fader, 3);

    menu->fader = NULL;
    if (menu->drawTask != NULL)
        task_remove(menu->drawTask, 3);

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
        struct ShopGoods goods;

        gSys.palMask = 0;
        menu->redraw = 0;
        menu->redrawStep = 0;

        if (menu->buying == 0)
            menu->greeting = 0;
        else
            menu->greeting = 1;

        menu->gearList = GEAR_PANTS;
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
            SET_GAME_FLAG(FLAG_SHOP_NEW_GOODS(menu->shop), false);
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
            menu->entries = NEW(heap_new_array(SELL_LIST_SIZE, 1, gHeapTagSellEntries, 1));
            menu->basePrices =
                NEW(heap_new_array(SELL_LIST_SIZE * sizeof(u16), 1, gHeapTagSellBasePrices, 1));
            menu->prices = NEW(heap_new_array(SELL_LIST_SIZE * sizeof(u16), 1, gHeapTagSellPrices, 1));

            shop_sell_list_fill(menu);
            shop_sell_rate_update(menu);
        }
        else
        {
            stop = -1;
            last = stop;
            goods = gShopGoods;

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

            for (j = 0; goods.list[menu->shop][j] != stop;)
            {
                if (goods.list[menu->shop][j] > -1)
                {
                    menu->count++;

                    if (IS_GEAR_SHOP(menu))
                    {
                        if (IS_BADGE_GOODS(goods.list[menu->shop][j]))
                            menu->badgeCount++;
                        else
                            menu->pantsCount++;
                    }
                }
                else
                {
                    last = goods.list[menu->shop][j];
                }

                j++;
                if (goods.list[menu->shop][j] < stop)
                    break;
            }

            if (IS_GEAR_SHOP(menu))
            {
                s32 badgeSlot = 0;
                s32 pantsSlot = 0;
                s32 isNew = 0;

                menu->badges = NEW(heap_new_array(menu->count, 1, gHeapTagShopBadges, 1));
                menu->pants = NEW(heap_new_array(menu->count, 1, gHeapTagShopPants, 1));
                menu->badgePrices = NEW(heap_new_array(menu->count * 2, 1, gHeapTagShopBadgePrices, 1));
                menu->pantsPrices = NEW(heap_new_array(menu->count * 2, 1, gHeapTagShopPantsPrices, 1));

                for (j = 0; goods.list[menu->shop][j] != stop; j++)
                {
                    if (goods.list[menu->shop][j] > -1)
                    {
                        if (IS_BADGE_GOODS(goods.list[menu->shop][j]))
                        {
                            menu->badges[badgeSlot] = SHOP_GEAR(goods.list[menu->shop][j]);
                            menu->badgePrices[badgeSlot] =
                                shop_price(menu, gBadgeTable[menu->badges[badgeSlot]].price,
                                           gBadgeTable[menu->badges[badgeSlot]].rateClass, WEARERS_BOTH, 0);
                            if (isNew)
                                menu->badges[badgeSlot] |= SHOP_ENTRY_NEW;
                            badgeSlot++;
                        }
                        else
                        {
                            menu->pants[pantsSlot] = SHOP_GEAR(goods.list[menu->shop][j]);
                            menu->pantsPrices[pantsSlot] =
                                shop_price(menu, gPantsTable[menu->pants[pantsSlot]].price,
                                           gPantsTable[menu->pants[pantsSlot]].rateClass,
                                           gPantsTable[menu->pants[pantsSlot]].wearers, 0);
                            if (isNew)
                                menu->pants[pantsSlot] |= SHOP_ENTRY_NEW;
                            pantsSlot++;
                        }
                    }
                    else
                    {
                        if (goods.list[menu->shop][j] < stop)
                            break;
                        if (stop != -1 && goods.list[menu->shop][j] == last && menu->newGoods)
                            isNew = 1;
                    }
                }
            }
            else
            {
                s32 n = 0;
                s32 isNew = 0;

                menu->entries = NEW(heap_new_array(menu->count, 1, gHeapTagShopItems, 1));
                menu->prices = NEW(heap_new_array(menu->count * 2, 1, gHeapTagShopItemPrices, 1));

                for (j = 0; goods.list[menu->shop][j] != stop; j++)
                {
                    if (goods.list[menu->shop][j] > -1)
                    {
                        menu->entries[n] = SHOP_GEAR(goods.list[menu->shop][j]);
                        menu->prices[n] = shop_price(menu, gItemTable[menu->entries[n]].price,
                                                     gItemTable[menu->entries[n]].rateClass, WEARERS_BOTH, 0);
                        if (isNew)
                            menu->entries[n] |= SHOP_ENTRY_NEW;
                        n++;
                    }
                    else
                    {
                        if (goods.list[menu->shop][j] < stop)
                            break;
                        if (stop != -1 && goods.list[menu->shop][j] == last && menu->newGoods)
                            isNew = 1;
                    }
                }

                menu->rate = shop_price(menu, 0, gItemTable[SHOP_ENTRY(menu)].rateClass, WEARERS_BOTH, 0);
            }
        }

        menu->broPick = 0;
        menu->textMap = NEW(heap_new_array(BG_MAP_SIZE, 1, gHeapTagShopTextMap, 1));
        dma_copy_or_queue(menu->textMap, BG_MAP(26), BG_MAP_SIZE, 32, DMA_EVERY_VBLANK);
        menu->task.state = SHOP_LOAD_SPRITES;
        break;
    }

    case SHOP_LOAD_SPRITES:
        gUnpackTask = NULL;
        gSys.palMask = 0;
        menu->packed = menu_gfx_get(MENU_GFX_SPRITES, NULL);
        menu->gfxSize = read_packed_length(menu->packed);
        menu->unpacked = heap_alloc_block(1, menu->gfxSize, gHeapTagShopUnpack);
        gRamDecompressRoutine(menu->packed, menu->unpacked);
        menu->packed = menu_gfx_get(gSys.lang + MENU_GFX_SPRITES_LANG, NULL);
        unpack_to(menu->packed, menu->unpacked + 160 * TILE_SIZE_4BPP, 0);

        menu->task.state = SHOP_COPY_SPRITES;
        break;

    case SHOP_COPY_SPRITES:
        CpuCopy32(menu->unpacked, OBJ_TILES(32), menu->gfxSize);
        heap_free(menu->unpacked);
        menu->task.state = SHOP_INIT_SPRITES;
        break;

    case SHOP_INIT_SPRITES:
        sprites_init(menu->gfxSize + 32 * TILE_SIZE_4BPP, 0, 0, 0);
        menu->task.state = SHOP_MAKE_SPRITES;
        break;

    case SHOP_MAKE_SPRITES:
        shop_sprites_init(menu);
        menu->task.state = SHOP_INIT_TEXTS;
        break;

    case SHOP_INIT_TEXTS:
        menu->script = NEW(menu_script_init(heap_new(sizeof(struct MenuScript), 0, gHeapTagShopScript, 0), 7,
                                            gHeapTagShopScript));
        menu->script->task.parent = &menu->task;
        MEM_FILL(0, BG_TILES(2, 0), BG_CHAR_SIZE);
        menu->textHeap = menu_script_init_text(menu->script, 0, 15, (u32)BG_TILES(2, 0), 600 * TILE_SIZE_4BPP,
                                               menu->textMap, 0, 896 * TILE_SIZE_4BPP, 15, 1);
        menu->redraw = SHOP_TEXTS_ALLOC;
        shop_texts_step(menu);

        menu->task.state = SHOP_LOAD_TILES;
        break;

    case SHOP_LOAD_TILES:
        menu->vramEnd = 0;
        menu->packed = menu_gfx_get(MENU_GFX_SHOP_BG, NULL);
        menu->mapSize = read_packed_length(menu->packed);
        menu->unpacked = heap_alloc_block(1, menu->mapSize, gHeapTagShopUnpack);
        gRamDecompressRoutine(menu->packed, menu->unpacked);

        menu->task.state = SHOP_COPY_TILES;
        break;

    case SHOP_COPY_TILES:
        CpuCopy32(menu->unpacked, (void *)(menu->vramEnd + VRAM), menu->mapSize);
        heap_free(menu->unpacked);
        menu->vramEnd += menu->mapSize;
        VRAM_END_ROUND_UP(menu);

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
                MEM_FILL(0, (void *)(menu->vramEnd + VRAM), BG_MAP_SIZE);
                menu->mapSize = unpack_to(menu->packed, (void *)(menu->vramEnd + VRAM), 0);
                menu->vramEnd += menu->mapSize;
                VRAM_END_ROUND_UP(menu);
            }

            menu->task.state = SHOP_INIT_BGS;
        }
        break;
    }

    case SHOP_INIT_BGS:
    {
        s32 len;

        if (gSys.gbPlayer == 0)
            menu->packed = menu_gfx_get(MENU_GFX_SHOP_PALETTES, &len);
        else
            menu->packed = menu_gfx_get(MENU_GFX_SHOP_PALETTES_GBPLAYER, &len);

        CpuCopy32(menu->packed, BG_PALETTE(0), len);
        gSys.bgPalDirty = ALL_PALETTES;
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

        gUnpackTask = unpack_queue_run;
        menu->redraw = SHOP_TEXTS_DRAW;
        menu->task.state = SHOP_FADE_IN;
        break;

    case SHOP_FADE_IN:
        shop_fade_in(menu);
        menu->task.state = SHOP_WAIT_FADE_IN;
        break;

    case SHOP_WAIT_FADE_IN:
        if (shop_is_fading(menu))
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
            if (!spline_path_step(menu->spline, &menu->handX, &menu->handY))
            {
                sprite_set_anim(menu->hand, 6, -1, NULL, 0);
                sprite_turn_on(menu->hand);
                menu->hand->flags.mode = ANIM_VANISH;
                menu->redraw = SHOP_TEXTS_DRAW;
                menu->handState = HAND_ARRIVES;

                if (gParty->items[SHOP_ENTRY(menu)] == ITEM_NEVER_HAD)
                    gParty->items[SHOP_ENTRY(menu)] = menu->amount;
                else
                    gParty->items[SHOP_ENTRY(menu)] += menu->amount;

                gParty->coins -= menu->price * menu->amount;

                menu->pick &= (u8)~SHOP_CHOSEN;
                menu->amount = 1;
                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (menu->handState == HAND_ARRIVES)
        {
            if (menu->hand->flags.animDone)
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
            if (!spline_path_step(menu->spline, &menu->handX, &menu->handY))
            {
                u8 counts[2];
                u8 *owned[2];
                u8 *slots[2];
                u8 *carried;
                s32 k;

                memcpy(counts, gShopGearOrderSizes, 2);
                owned[0] = gParty->pantsCount;
                owned[1] = gParty->badgeCount;
                slots[0] = gParty->pantsOrder;
                slots[1] = gParty->badgeOrder;

                sprite_set_anim(menu->hand, 6, -1, NULL, 0);
                sprite_turn_on(menu->hand);
                if (menu->bro != NO_SHOP_BRO)
                {
                    menu->hand->x = 20;
                    menu->hand->y = 76;
                }
                else
                {
                    menu->hand->x = 192;
                    menu->hand->y = 44;
                }

                menu->hand->flags.mode = ANIM_VANISH;
                SHOP_REDRAW(menu)
                menu->handState = HAND_ARRIVES;

                carried = owned[GEAR_LIST(menu)] + (SHOP_ENTRY(menu));
                if (*carried == ITEM_NEVER_HAD)
                {
                    *carried = 1;

                    for (k = 0; k < counts[GEAR_LIST(menu)]; k++)
                    {
                        if (slots[GEAR_LIST(menu)][k] == GEAR_NONE)
                        {
                            slots[GEAR_LIST(menu)][k] = SHOP_ENTRY(menu);
                            break;
                        }
                    }
                }
                else
                {
                    *carried += 1;
                }

                gParty->coins -= menu->prices[SHOP_PICK(menu)];

                if (menu->bro != NO_SHOP_BRO)
                {
                    gear_equip(GEAR_LIST(menu), SHOP_ENTRY(menu), menu->bro, 0);
                    menu->entries[SHOP_PICK(menu)] &= (u8)~SHOP_ENTRY_NEW;
                }

                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (menu->handState == HAND_ARRIVES)
        {
            if (menu->hand->flags.animDone)
            {
                menu->broPick = 0;
                menu->pick &= (u8)~SHOP_CHOSEN;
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

        if (!shop_is_fading(menu))
        {
            BG_PALETTE(0)[0] = 0;
            gSys.bgPalDirty = 1;
            gSys.keyMask = menu->savedKeyMask;
            menu->keySettings->delay = menu->savedKeyDelay;
            menu->keySettings->interval = menu->savedKeyInterval;

            if (menu != NULL)
                shop_menu_destroy(menu, 3);
            task_resume(menu->task.parent); /* BUG: read after the menu was freed */
        }
        break;
    }
}

/* ==========================================================================
 * Input: selling, buying, gear
 * ========================================================================== */

/* The sell list. A asks how many to sell, then sells them; what has run out leaves the list. Returns
 * SHOP_LEAVE when B closes the shop or nothing is left to sell. */
u8 shop_sell_input(struct ShopMenu *menu)
{
    if (menu->pick & SHOP_CHOSEN)
    {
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
            if (gParty->coins > MAX_COINS)
                gParty->coins = MAX_COINS;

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

                menu->entries[menu->count - 1] = GEAR_NONE;
                menu->basePrices[menu->count - 1] = -1;
                menu->prices[menu->count - 1] = -1;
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
                menu->pick &= (u8)~SHOP_CHOSEN;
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

        if (menu->keySettings->pressed & B_BUTTON)
        {
            SHOP_AMOUNT_CLOSE(menu)
            return 0;
        }

        SHOP_AMOUNT_INPUT(menu, menu->keySettings)
        return 0;
    }

    if (menu->keySettings->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return SHOP_LEAVE;
    }

    if (menu->keySettings->pressed & A_BUTTON)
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
        menu->cursor->x = 164;
        menu->cursor->y = 114;
        menu->greeting = 0;
        SHOP_REDRAW(menu)
        play_sound(SE_MENU_CONFIRM, -1);
        return 0;
    }

    if (menu->keySettings->fired & DPAD_UP)
    {
        SHOP_LIST_UP(menu)
    }
    else if (menu->keySettings->fired & DPAD_DOWN)
    {
        SHOP_LIST_DOWN(menu)
    }
    else
    {
        return 0;
    }

    menu->cursor->y = LIST_ROW_Y(menu->row, SHOP_LIST_Y);
    play_sound(SE_MENU_MOVE, -1);
    shop_sell_rate_update(menu);
    SHOP_REDRAW(menu)

    return 0;
}

/* The list of an item shop. A asks how many to buy (99 of a kind at most), then the hand carries them to the
 * bag. */
u8 shop_buy_input(struct ShopMenu *menu)
{
    if (menu->pick & SHOP_CHOSEN)
    {
        if (menu->keySettings->pressed & A_BUTTON)
        {
            SHOP_HAND_TO_BAG(menu, SHOP_LIST_Y - 4)
            play_sound(SE_MENU_CONFIRM, -1);
            sprite_turn_off(menu->cursor);
        }

        if (menu->keySettings->pressed & B_BUTTON)
        {
            SHOP_AMOUNT_CLOSE(menu)
            return 0;
        }

        SHOP_AMOUNT_INPUT(menu, menu->keySettings)
        return 0;
    }

    if (menu->keySettings->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return SHOP_LEAVE;
    }

    if (menu->keySettings->pressed & A_BUTTON)
    {
        u16 price = menu->prices[menu->pick];
        u16 most = UDIV(gParty->coins, price);
        u8 owned;

        if (gParty->items[SHOP_ENTRY(menu)] != MAX_ITEMS && price <= gParty->coins)
        {
            menu->amount = 1;
            if (most > MAX_ITEMS)
                most = MAX_ITEMS;

            if (gParty->items[SHOP_ENTRY(menu)] != ITEM_NEVER_HAD)
            {
                owned = gParty->items[SHOP_ENTRY(menu)];
                if (owned + most > MAX_ITEMS)
                    most = MAX_ITEMS - owned;
            }

            menu->amountMax = most;
            menu->price = price;
            menu->pick |= SHOP_CHOSEN;
            menu->cursor->x = 164;
            menu->cursor->y = 114;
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

    if (menu->keySettings->fired & DPAD_UP)
    {
        SHOP_LIST_UP(menu)
        menu->cursor->y = LIST_ROW_Y(menu->row, SHOP_LIST_Y);
        menu->rate = shop_price(menu, 0, gItemTable[SHOP_ENTRY(menu)].rateClass, WEARERS_BOTH, 0);
        SHOP_REDRAW(menu)
        play_sound(SE_MENU_MOVE, -1);
    }
    else if (menu->keySettings->fired & DPAD_DOWN)
    {
        SHOP_LIST_DOWN(menu)
        menu->cursor->y = LIST_ROW_Y(menu->row, SHOP_LIST_Y);
        menu->rate = shop_price(menu, 0, gItemTable[SHOP_ENTRY(menu)].rateClass, WEARERS_BOTH, 0);
        SHOP_REDRAW(menu)
        play_sound(SE_MENU_MOVE, -1);
    }

    return 0;
}

/* The gear shop: first the kind of gear, then the list, then whether to buy it and who puts it on (or
 * nobody). The hand carries it there. L and R show the stats of the other bro. */
u8 shop_gear_input(struct ShopMenu *menu)
{
    struct Room *room = (struct Room *)menu->task.parent;
    u8 *carried[2];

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
                        if (!SHOP_BRO_PICK(menu))
                            menu->bro = room->leader;
                        else
                            menu->bro = NO_SHOP_BRO;
                    }
                    else if (SHOP_BRO_PICK(menu) == 2)
                    {
                        menu->bro = NO_SHOP_BRO;
                    }
                    else
                    {
                        menu->bro = SHOP_BRO_PICK(menu);
                    }
                }
                else if (!room->together && !room->switching)
                {
                    if (!SHOP_BRO_PICK(menu))
                        menu->bro = room->leader;
                    else
                        menu->bro = NO_SHOP_BRO;
                }
                else
                {
                    u8 bro = SHOP_BRO_PICK(menu);
                    u8 wearers = gPantsTable[SHOP_ENTRY(menu)].wearers;

                    if (bro != (wearers + 1) >> 1)
                    {
                        if (wearers == 3)
                            menu->bro = bro;
                        else
                            menu->bro = wearers - 1;
                    }
                    else
                    {
                        menu->bro = NO_SHOP_BRO;
                    }
                }

                menu->handState = HAND_FLIES;
                menu->handPath[0][0] = 28;
                menu->handPath[0][1] = LIST_ROW_Y(menu->row, GEAR_LIST_Y - 4);

                if (menu->bro != NO_SHOP_BRO)
                {
                    menu->handPath[2][0] = 16;
                    menu->handPath[2][1] = 72;
                    menu->handPath[1][0] = 0;
                    menu->handPath[1][1] = DIV(menu->handPath[0][1] + menu->handPath[2][1], 2);
                    play_sound(SE_MENU_CONFIRM, -1);
                }
                else
                {
                    menu->handPath[2][0] = 192;
                    menu->handPath[2][1] = 44;
                    menu->handPath[1][0] = 192;
                    menu->handPath[1][1] = LIST_ROW_Y(menu->row, GEAR_LIST_Y - 4);
                    play_sound(SE_MENU_BACK, -1);
                }

                SHOP_HAND_START(menu, GEAR_LIST_Y - 4)
                sprite_turn_off(menu->cursor);
            }
            else if (menu->keySettings->pressed & B_BUTTON)
            {
                menu->bro = NO_SHOP_BRO;
                SHOP_HAND_TO_BAG(menu, GEAR_LIST_Y - 4)
                sprite_turn_off(menu->cursor);
                play_sound(SE_MENU_BACK, -1);
            }
            else if (menu->keySettings->pressed & DPAD_LEFT)
            {
                if (SHOP_BRO_PICK(menu))
                {
                    menu->broPick--;
                    menu->cursor->x = SHOP_BRO_X(SHOP_BRO_PICK(menu));
                }

                play_sound(SE_MENU_MOVE, -1);
            }
            else if (menu->keySettings->pressed & DPAD_RIGHT)
            {
                if (GEAR_LIST(menu) != GEAR_PANTS)
                {
                    if (!room->together && !room->switching)
                    {
                        if (SHOP_BRO_PICK(menu) != 1)
                        {
                            menu->broPick++;
                            menu->cursor->x = SHOP_BRO_X(SHOP_BRO_PICK(menu));
                        }
                    }
                    else if (SHOP_BRO_PICK(menu) != 2)
                    {
                        menu->broPick++;
                        menu->cursor->x = SHOP_BRO_X(SHOP_BRO_PICK(menu));
                    }
                }
                else if (!room->together && !room->switching &&
                         (gPantsTable[SHOP_ENTRY(menu)].wearers >> room->leader) & 1)
                {
                    if (SHOP_BRO_PICK(menu) != 1)
                    {
                        menu->broPick++;
                        menu->cursor->x = SHOP_BRO_X(SHOP_BRO_PICK(menu));
                    }
                }
                else if (SHOP_BRO_PICK(menu) != (gPantsTable[SHOP_ENTRY(menu)].wearers + 1) >> 1)
                {
                    menu->broPick++;
                    menu->cursor->x = SHOP_BRO_X(SHOP_BRO_PICK(menu));
                }

                play_sound(SE_MENU_MOVE, -1);
            }
        }
        else if (menu->pick & SHOP_CHOSEN)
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
                        menu->bro = NO_SHOP_BRO;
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

            if (menu->keySettings->pressed & B_BUTTON)
            {
                menu->gearList &= (u8)~GEAR_LIST_OPEN;
                menu->cursor->x = 36;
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
                if (carried[GEAR_LIST(menu)][SHOP_GEAR(menu->entries[menu->pick])] != 9 &&
                    menu->prices[menu->pick] <= gParty->coins)
                {
                    menu->broPick = 0;
                    menu->pick |= SHOP_CHOSEN;
                    menu->cursor->x = SHOP_BRO_X(menu->broPick);
                    menu->cursor->y = 126;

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
                if (input->fired & DPAD_UP)
                {
                    SHOP_LIST_UP(menu)
                    menu->cursor->y = LIST_ROW_Y(menu->row, GEAR_LIST_Y);
                    play_sound(SE_MENU_MOVE, -1);
                    SHOP_GEAR_RATE_UPDATE(menu, SHOP_ENTRY(menu))
                    SHOP_REDRAW(menu)
                }
                else if (input->fired & DPAD_DOWN)
                {
                    SHOP_LIST_DOWN(menu)
                    menu->cursor->y = LIST_ROW_Y(menu->row, GEAR_LIST_Y);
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
            if (menu->gearList == GEAR_BADGES)
            {
                menu->gearList = GEAR_PANTS;
                menu->cursor->y = SHOP_TAB_Y(GEAR_PANTS);
                SHOP_REDRAW(menu)
            }

            play_sound(SE_MENU_MOVE, -1);
        }
        else if (input->fired & DPAD_DOWN)
        {
            if (menu->gearList == GEAR_PANTS)
            {
                menu->gearList = GEAR_BADGES;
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

/* ==========================================================================
 * Sprites and drawing
 * ========================================================================== */

/* Creates the cursor and the hand. */
void shop_sprites_init(struct ShopMenu *menu)
{
    menu->cursor = sprite_new(5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->cursor, 0, -1, NULL, 0);
    sprite_turn_on(menu->cursor);
    if (menu->buying == 0 || !IS_GEAR_SHOP(menu))
    {
        menu->cursor->x = 36;
        menu->cursor->y = LIST_ROW_Y(menu->pick, SHOP_LIST_Y);
    }
    else
    {
        menu->cursor->x = 36;
        menu->cursor->y = SHOP_TAB_Y(menu->gearList);
    }

    SPRITE_SET_PRIORITIES(menu->cursor, 0);
    menu->cursor->depth = MENU_SPRITE_DEPTH;
    SPRITE_PLAIN(menu->cursor);

    menu->hand = sprite_new(5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->hand, 6, -1, NULL, 0);
    menu->hand->x = 192;
    menu->hand->y = 44;
    menu->hand->depth = MENU_SPRITE_DEPTH;
    SPRITE_SET_PRIORITIES(menu->hand, 0);
    SPRITE_PLAIN(menu->hand);
    menu->hand->flags.mode = ANIM_VANISH;

    sprites_step_anims();
    sprites_draw();
    SORT_OAM_NODES();
}

/* Draws the numbers and icons of the menu: the flying hand, the price with the discount, the list, the coins,
 * what the bros already have, the amount and the stats of a bro. Returns the next free OAM entry. */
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
        oam = draw_sprite(oam, 165, 13, 0, OAM_SHAPE_WIDE, 1, 324, 1, 0, 0, 0);

        if (menu->buying == 0)
        {
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                      UDIV(menu->basePrices[SHOP_PICK(menu)], 4), oam, 168, 8, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, menu->rate, oam, 191, 5, 3, 6, 6);
            oam = draw_sprite(oam, 200, 16, 0, OAM_SHAPE_WIDE, 0, TILE_PLUS, 2, 1, 0, 0);
            oam = draw_sprite(oam, 210, 12, 0, OAM_SHAPE_SQUARE, 0, TILE_PERCENT, 2, 1, 0, 0);
            {
                s32 j;

                for (j = 0; j < 2; j++)
                {
                    if ((menu->wearers >> j) & 1)
                    {
                        oam = draw_sprite(oam, 217 + j * 3, 8 + j * 8, 0, OAM_SHAPE_WIDE, 0,
                                          TILE_WEARER + j * 2, 2, 2, 0, 0);
                    }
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
                                          oam, 168, 8, 3, -1, -1);
            }
            else
            {
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gItemTable[SHOP_ENTRY(menu)].price,
                                          oam, 168, 8, 3, -1, -1);
            }

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, menu->rate, oam, 191, 5, 3, 6, 6);
            oam = draw_sprite(oam, 200, 16, 0, OAM_SHAPE_WIDE, 0, TILE_MINUS, 2, 1, 0, 0);
            oam = draw_sprite(oam, 210, 12, 0, OAM_SHAPE_SQUARE, 0, TILE_PERCENT, 2, 1, 0, 0);
            {
                s32 j;

                for (j = 0; j < 2; j++)
                {
                    s32 wears = (menu->wearers >> j) & 1;

                    if ((u8)wears)
                    {
                        oam = draw_sprite(oam, 217 + j * 3, 8 + j * 8, 0, OAM_SHAPE_WIDE, 0,
                                          TILE_WEARER + j * 2, 2, 2, 0, 0);
                    }
                }
            }
        }

        if (menu->buying == 0 || !IS_GEAR_SHOP(menu))
        {
            if (menu->row <= 1)
            {
                oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_WIDE, 1, 632, 2, 0, 0, 0);
            }
            else if (menu->row <= 3)
            {
                oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_TALL, 2, 636, 2, 0, 0, 0);
            }
            else
            {
                oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_TALL, 2, 644, 2, 0, 0, 0);
                oam = draw_sprite(oam, 160, 56, 0, OAM_SHAPE_SQUARE, 1, 652, 2, 0, 0, 0);
            }
        }
        else if (menu->row == 0)
        {
            oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_WIDE, 1, 342, 2, 0, 0, 0);
        }
        else if (menu->row <= 2)
        {
            oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_WIDE, 1, 632, 2, 0, 0, 0);
        }
        else if (menu->row <= 4)
        {
            oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_TALL, 2, 636, 2, 0, 0, 0);
        }
        else
        {
            oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_TALL, 2, 644, 2, 0, 0, 0);
            oam = draw_sprite(oam, 160, 56, 0, OAM_SHAPE_SQUARE, 1, 652, 2, 0, 0, 0);
        }
    }

    if (menu->buying != 0)
    {
        if (IS_GEAR_SHOP(menu))
        {
            if (menu->gearList & GEAR_LIST_OPEN)
            {
                oam = draw_sprite(oam, 8, 67, 0, OAM_SHAPE_TALL, 2, GEAR_LIST(menu) * 8 + TILE_GEAR_LISTS, 2,
                                  2, 0, 0);
            }
            else
            {
                oam = draw_sprite(oam, 24, 32, 0, OAM_SHAPE_TALL, 2, TILE_GEAR_LISTS, 2, 2, 0, 0);
                oam = draw_sprite(oam, 24, 58, 0, OAM_SHAPE_TALL, 2, TILE_GEAR_LISTS + 8, 2, 2, 0, 0);
            }
        }
        else
        {
            oam = draw_sprite(oam, 0, 0, 0, OAM_SHAPE_SQUARE, 2, 544, 1, 2, 0, 0);
        }
    }

    if ((menu->buying == 0 || !IS_GEAR_SHOP(menu) || (menu->gearList & GEAR_LIST_OPEN)) && menu->count > 6)
    {
        for (i = 0; i < 2; i++)
        {
            oam = draw_sprite(oam, 80, i * 72 + ((menu->gearList & GEAR_LIST_OPEN) ? 0 : 16), 0,
                              OAM_SHAPE_SQUARE, 0, TILE_LIST_ARROW, 0, 2, 0, i);
        }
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
                if (item == gParty->bros[PARTY_MARIO].gear[WORN_PANTS] &&
                    item == gParty->bros[PARTY_LUIGI].gear[WORN_PANTS])
                {
                    wornBy = 3;
                }
                else if (item == gParty->bros[PARTY_MARIO].gear[WORN_PANTS])
                {
                    wornBy = 1;
                }
                else if (item == gParty->bros[PARTY_LUIGI].gear[WORN_PANTS])
                {
                    wornBy = 2;
                }

                rowTile = TILE_PANTS + gPantsTable[item].wearers;
            }
            else if (IS_BADGE_ENTRY(menu, idx))
            {
                if (item == gParty->bros[PARTY_MARIO].gear[WORN_BADGE])
                {
                    if (item == gParty->bros[PARTY_LUIGI].gear[WORN_BADGE])
                        wornBy = 3;
                    else
                        wornBy = 1;
                }
                else if (item == gParty->bros[PARTY_LUIGI].gear[WORN_BADGE])
                {
                    wornBy = 2;
                }

                rowTile = TILE_BADGE;
            }

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, menu->prices[idx], oam, 136,
                                      LIST_ROW_Y(row, 20), 3, -1, -1);
            y = LIST_ROW_Y(row, 24);
            oam = DRAW_ICON(oam, 28, y, rowTile);

            if (wornBy == 3)
            {
                idx++;
                row++;
                oam = DRAW_ICON(oam, 14, y, TILE_WORN_BY_MARIO);
                oam = DRAW_ICON(oam, 20, y, TILE_WORN_BY_LUIGI);
            }
            else
            {
                idx++;
                row++;
                if (wornBy != 0)
                    oam = DRAW_ICON(oam, 20, y, wornBy + TILE_WORN_BY_MARIO - 1);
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
                u32 item = SHOP_GEAR(menu->entries[idx]);
                u16 price;
                u16 icon;

                wornBy = 0;

                if (GEAR_LIST(menu) != GEAR_PANTS)
                {
                    if (item == gParty->bros[PARTY_MARIO].gear[WORN_BADGE] &&
                        item == gParty->bros[PARTY_LUIGI].gear[WORN_BADGE])
                    {
                        wornBy = 3;
                    }
                    else if (item == gParty->bros[PARTY_MARIO].gear[WORN_BADGE])
                    {
                        wornBy = 1;
                    }
                    else if (item == gParty->bros[PARTY_LUIGI].gear[WORN_BADGE])
                    {
                        wornBy = 2;
                    }

                    price = menu->prices[idx];
                    icon = TILE_BADGE;
                }
                else
                {
                    if (item == gParty->bros[PARTY_MARIO].gear[WORN_PANTS])
                    {
                        if (item == gParty->bros[PARTY_LUIGI].gear[WORN_PANTS])
                            wornBy = 3;
                        else
                            wornBy = 1;
                    }
                    else if (item == gParty->bros[PARTY_LUIGI].gear[WORN_PANTS])
                    {
                        wornBy = 2;
                    }

                    price = menu->prices[idx];
                    icon = TILE_PANTS + gPantsTable[item].wearers;
                }

                oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, price, oam, 136,
                                          LIST_ROW_Y(listRow, 4), 3, -1, -1);
                oam = DRAW_ICON(oam, 28, LIST_ROW_Y(listRow, 8), icon);

                /* Both bros wear it: two markers; one bro: one marker. */
                if (wornBy == 3)
                {
                    for (i = 0; i < 2; i++)
                        oam = DRAW_ICON(oam, 14 + i * 6, LIST_ROW_Y(listRow, 8), TILE_WORN_BY_MARIO + i);
                }
                else if (wornBy != 0)
                {
                    oam = DRAW_ICON(oam, 20, LIST_ROW_Y(listRow, 8), wornBy + TILE_WORN_BY_MARIO - 1);
                }

                if (menu->entries[idx] & SHOP_ENTRY_NEW)
                {
                    oam = draw_sprite(oam, 12, LIST_ROW_Y(listRow, 8), 0, OAM_SHAPE_WIDE, 0, TILE_NEW, 2, 2,
                                      0, 0);
                }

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
            u8 item = SHOP_GEAR(menu->entries[idx]);
            s32 y;

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, menu->prices[idx], oam, 136,
                                      LIST_ROW_Y(row, 20), 3, -1, -1);
            y = LIST_ROW_Y(row, 24);
            oam = DRAW_ICON(oam, 28, y, TILE_SHOP_ITEMS + gItemTable[item].shopIcon);

            if (menu->entries[idx] & SHOP_ENTRY_NEW)
                oam = draw_sprite(oam, 12, y, 0, OAM_SHAPE_WIDE, 0, TILE_NEW, 2, 2, 0, 0);
            idx++;
            if (idx >= menu->count)
                idx = 0;
        }
    }

    oam = draw_number_sprites(NUMBER_RIGHT, gParty->coins, oam, 192, 72, 4, -1, 7);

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
                    oam = DRAW_ICON(oam, 192, 44, TILE_BADGE);
                else
                    oam = DRAW_ICON(oam, 192, 44, TILE_PANTS + gPantsTable[SHOP_ENTRY(menu)].wearers);

                count = &carried[GEAR_LIST(menu)][SHOP_ENTRY(menu)];
                if (*count == ITEM_NEVER_HAD)
                {
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, 0, oam, 192, 48, 2, -1, -1);
                }
                else
                {
                    oam =
                        draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, *count, oam, 192, 48, 2, -1, -1);
                }
            }
        }
        else
        {
            oam = DRAW_ICON(oam, 192, 44, TILE_SHOP_ITEMS + gItemTable[SHOP_ENTRY(menu)].shopIcon);

            if (gParty->items[SHOP_ENTRY(menu)] == ITEM_NEVER_HAD)
            {
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, 0, oam, 192, 48, 2, -1, -1);
            }
            else
            {
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->items[SHOP_ENTRY(menu)],
                                          oam, 192, 48, 2, -1, -1);
            }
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

        oam = DRAW_ICON(oam, 192, 44, tailTile);
        oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, carriedCount, oam, 192, 48, 2, -1, -1);
    }

    if (menu->pick & SHOP_CHOSEN)
    {
        if (!IS_GEAR_SHOP(menu) || menu->buying == 0)
        {
            oam =
                draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, menu->amount, oam, 156, 104, 3, -1, -1);
            oam = draw_sprite(oam, 179, 109, 0, OAM_SHAPE_SQUARE, 0, TILE_ARROW, 1, 0, 0, 0);

            if (menu->amountMax > 1)
            {
                s32 n;

                for (n = 0; n < 2; n++)
                {
                    oam = draw_sprite(oam, 164, 100 + n * 19, 0, OAM_SHAPE_SQUARE, 0, TILE_LIST_ARROW, 0, 2,
                                      0, n);
                }
            }

            if (menu->buying == 0)
            {
                oam = draw_number_sprites(NUMBER_CENTERED, menu->price * menu->amount, oam, 187, 104, 4, -1,
                                          -1);
            }
            else
            {
                oam = draw_number_sprites(NUMBER_CENTERED, menu->price * menu->amount, oam, 187, 104, 4, -1,
                                          -1);
            }
        }
    }

    if (menu->buying == 0)
        return oam;

    if (IS_GEAR_SHOP(menu))
    {
        if (!(menu->pick & SHOP_CHOSEN))
        {
            if (menu->gearList & GEAR_LIST_OPEN)
            {
                u8 worn[2] = { gParty->bros[menu->statsBro].gear[WORN_PANTS],
                               gParty->bros[menu->statsBro].gear[WORN_BADGE] };

                if (GEAR_LIST(menu) == GEAR_PANTS)
                {
                    DRAW_GEAR_STATS(oam, TILE_HP, gParty->bros[menu->statsBro].maxHp, TILE_DEF,
                                    gParty->bros[menu->statsBro].def);
                    oam = draw_pants_stats(oam, menu->statsBro, worn[GEAR_LIST(menu)], SHOP_ENTRY(menu), 1);
                }
                else if (GEAR_LIST(menu) == GEAR_BADGES)
                {
                    DRAW_GEAR_STATS(oam, TILE_BP, gParty->bros[menu->statsBro].maxBp, TILE_POW,
                                    gParty->bros[menu->statsBro].pow);
                    oam = draw_badge_stats(oam, menu->statsBro, worn[GEAR_LIST(menu)], SHOP_ENTRY(menu), 1);
                }
            }

            oam = draw_sprite(oam, 28, 70, 0, OAM_SHAPE_SQUARE, 1, 334, 1, 0, 0, 0);
            oam = draw_sprite(oam, 108, 70, 0, OAM_SHAPE_SQUARE, 1, 338, 1, 0, 0, 0);
        }
    }

    return oam;
}
