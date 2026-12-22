/* agbcc: -fno-builtin */
/* Shop screen: sell and buy lists, amount choice, gear shop cursor, sprites and item panel. */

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

/* gShopGoods: per stage, the list of its entries (an entry < 0 marks a stage). */
struct ShopGoods
{
    const s16 *list[4];
};

extern const u8 gClassShopMenu[];
extern const u8 gHeapTagShopDrawTask[];
extern const u8 gHeapTagShopFader[];
extern const u8 gHeapTagShopHandPath[];

/* Constructor of a menu screen task: inserts it, blanks the display, saves the key input settings
 * (enabled keys, repeat delay and rate) and switches to all keys with repeat 10/8, stores what
 * the menu is for, and creates its sub-task, menu object and animation record (both children point
 * back at the screen). shop_menu_destroy is its destructor. */
struct ShopMenu *shop_menu_init(struct ShopMenu *obj, u32 prio, const u8 *tag, u32 buying, u32 shop, s32 neg)
{
    struct Task *subTask;
    struct PaletteFader *menuBlock;

    task_insert(&obj->task, prio, tag);
    obj->task.vtable = gClassShopMenu;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    obj->keySettings = &gSys.keys[1];
    obj->savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;
    obj->savedKeyDelay = obj->keySettings->delay;
    obj->savedKeyInterval = obj->keySettings->interval;
    obj->keySettings->delay = 10;
    obj->keySettings->interval = 8;
    obj->buying = buying;
    obj->shop = shop;
    subTask = heap_new(sizeof(struct Task), 0, gHeapTagShopDrawTask, 1);
    task_insert(subTask, 8, gHeapTagShopDrawTask);
    subTask->vtable = gClassShopDrawTask;
    obj->drawTask = subTask;
    menuBlock = heap_new(sizeof(struct PaletteFader), 0, gHeapTagShopFader, 1);
    obj->fader = palette_fader_init(menuBlock, 8, gHeapTagShopFader, 8);
    obj->spline = spline_path_clear(heap_new(0x10, 0, gHeapTagShopHandPath, 1));
    obj->drawTask->parent = &obj->task;
    obj->fader->task.parent = &obj->task;
    return obj;
}

/* Tears down a screen made by shop_menu_init: clears the display, window and blend shadow
   registers (EWRAM 0x02000000 mirrors the I/O registers), cancels the DMA to 0x0600D000, runs the
   pending object callbacks, destroys the owner and frees the screen's buffers (which ones depends
   on buying and shop), its anim record, menu object and sub-task, then removes the
   screen task itself with `mode`. */
void shop_menu_destroy(struct ShopMenu *obj, u32 mode)
{
    void *last;

    obj->task.vtable = gClassShopMenu;
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    dma_cancel_request(0x0600D000);
    sprites_free();
    if (obj->script != NULL)
    {
        menu_script_destroy(obj->script, 3);
    }
    if (obj->textMap != NULL)
    {
        heap_delete_array(obj->textMap);
    }
    if (obj->buying == 0)
    {
        if (obj->prices != NULL)
        {
            heap_delete_array(obj->prices);
        }
        if (obj->basePrices != NULL)
        {
            heap_delete_array(obj->basePrices);
        }
        last = obj->entries;
        if (last != NULL)
        {
            heap_delete_array(last);
        }
    }
    else if (IS_GEAR_SHOP(obj))
    {
        if (obj->pantsPrices != NULL)
        {
            heap_delete_array(obj->pantsPrices);
        }
        if (obj->badgePrices != NULL)
        {
            heap_delete_array(obj->badgePrices);
        }
        if (obj->pants != NULL)
        {
            heap_delete_array(obj->pants);
        }
        last = obj->badges;
        if (last != NULL)
        {
            heap_delete_array(last);
        }
    }
    else
    {
        if (obj->prices != NULL)
        {
            heap_delete_array(obj->prices);
        }
        last = obj->entries;
        if (last != NULL)
        {
            heap_delete_array(last);
        }
    }
    heap_delete(obj->spline);
    obj->spline = NULL;
    if (obj->fader != NULL)
    {
        palette_fader_destroy(obj->fader, 3);
    }
    obj->fader = NULL;
    if (obj->drawTask != NULL)
    {
        task_remove(obj->drawTask, 3);
    }
    obj->drawTask = NULL;
    task_remove(&obj->task, mode);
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

void shop_menu_step(struct ShopMenu *obj)
{
    switch (obj->task.state)
    {
    case SHOP_BUILD_LISTS:
    {
        s32 stop;
        s32 last;
        s32 k;
        s32 j;
        struct ShopGoods tables;

        gSys.palMask = 0;
        obj->redraw = 0;
        obj->redrawStep = 0;
        if (obj->buying == 0)
            obj->greeting = 0;
        else
            obj->greeting = 1;
        obj->gearList = 0;
        obj->statsBro = 0;
        obj->count = 0;
        obj->badgeCount = 0;
        obj->pantsCount = 0;
        obj->pick = 0;
        obj->row = 0;
        obj->price = 0;
        obj->amount = 1;
        if (GAME_FLAG(0x237 + obj->shop))
        {
            obj->newGoods = 1;
            set_flag(gGameVars->roomFlags, NULL, 0x237 + obj->shop, 0);
        }
        else
        {
            obj->newGoods = 0;
        }
        obj->rateClass = 0;
        obj->wearers = 3;
        obj->rate = 0;
        if (obj->buying == 0)
        {
            obj->entries = heap_new_array(0x100, 1, gHeapTagSellEntries, 1);
            obj->basePrices = heap_new_array(0x200, 1, gHeapTagSellBasePrices, 1);
            obj->prices = heap_new_array(0x200, 1, gHeapTagSellPrices, 1);
            shop_sell_list_fill(obj);
            shop_sell_rate_update(obj);
        }
        else
        {
            stop = -1;
            last = stop;
            tables = gShopGoods;
            for (k = 5; k > 0; k--)
            {
                if (GAME_FLAG(0x227 + k))
                {
                    if (k == 5)
                        stop = -100;
                    else
                        stop = -(k + 1);
                    break;
                }
            }
            for (j = 0; tables.list[obj->shop][j] != stop;)
            {
                if (tables.list[obj->shop][j] > -1)
                {
                    obj->count++;
                    if (IS_GEAR_SHOP(obj))
                    {
                        if ((tables.list[obj->shop][j] >> 7) == 1)
                            obj->badgeCount++;
                        else
                            obj->pantsCount++;
                    }
                }
                else
                {
                    last = tables.list[obj->shop][j];
                }
                j++;
                if (tables.list[obj->shop][j] < stop)
                    break;
            }
            if (IS_GEAR_SHOP(obj))
            {
                s32 nC = 0;
                s32 nB = 0;
                s32 mark = 0;

                obj->badges = heap_new_array(obj->count, 1, gHeapTagShopBadges, 1);
                obj->pants = heap_new_array(obj->count, 1, gHeapTagShopPants, 1);
                obj->badgePrices = heap_new_array(obj->count * 2, 1, gHeapTagShopBadgePrices, 1);
                obj->pantsPrices = heap_new_array(obj->count * 2, 1, gHeapTagShopPantsPrices, 1);
                for (j = 0; tables.list[obj->shop][j] != stop; j++)
                {
                    if (tables.list[obj->shop][j] > -1)
                    {
                        if ((tables.list[obj->shop][j] >> 7) == 1)
                        {
                            obj->badges[nC] = tables.list[obj->shop][j] & 0x7F;
                            obj->badgePrices[nC] = shop_price(obj, gBadgeTable[obj->badges[nC]].price,
                                                              gBadgeTable[obj->badges[nC]].rateClass, 3, 0);
                            if (mark)
                                obj->badges[nC] |= 0x80;
                            nC++;
                        }
                        else
                        {
                            obj->pants[nB] = tables.list[obj->shop][j] & 0x7F;
                            obj->pantsPrices[nB] = shop_price(obj, gPantsTable[obj->pants[nB]].price,
                                                              gPantsTable[obj->pants[nB]].rateClass,
                                                              gPantsTable[obj->pants[nB]].wearers, 0);
                            if (mark)
                                obj->pants[nB] |= 0x80;
                            nB++;
                        }
                    }
                    else
                    {
                        if (tables.list[obj->shop][j] < stop)
                            break;
                        if (stop != -1 && tables.list[obj->shop][j] == last && obj->newGoods)
                            mark = 1;
                    }
                }
            }
            else
            {
                s32 n = 0;
                s32 mark = 0;

                obj->entries = heap_new_array(obj->count, 1, gHeapTagShopItems, 1);
                obj->prices = heap_new_array(obj->count * 2, 1, gHeapTagShopItemPrices, 1);
                for (j = 0; tables.list[obj->shop][j] != stop; j++)
                {
                    if (tables.list[obj->shop][j] > -1)
                    {
                        obj->entries[n] = tables.list[obj->shop][j] & 0x7F;
                        obj->prices[n] = shop_price(obj, gItemTable[obj->entries[n]].price,
                                                    gItemTable[obj->entries[n]].rateClass, 3, 0);
                        if (mark)
                            obj->entries[n] |= 0x80;
                        n++;
                    }
                    else
                    {
                        if (tables.list[obj->shop][j] < stop)
                            break;
                        if (stop != -1 && tables.list[obj->shop][j] == last && obj->newGoods)
                            mark = 1;
                    }
                }
                obj->rate = shop_price(obj, 0, gItemTable[SHOP_ENTRY(obj)].rateClass, 3, 0);
            }
        }
        obj->broPick = 0;
        obj->textMap = heap_new_array(0x800, 1, gHeapTagShopTextMap, 1);
        dma_copy_or_queue(obj->textMap, (void *)0x0600D000, 0x800, 0x20, 1);
        obj->task.state = SHOP_LOAD_SPRITES;
        break;
    }
    case SHOP_LOAD_SPRITES:
        gUnpackMode = NULL;
        gSys.palMask = 0;
        obj->packed = menu_gfx_get(0, NULL);
        obj->gfxSize = read_packed_length(obj->packed);
        obj->unpacked = heap_alloc_block(1, obj->gfxSize, gHeapTagShopUnpack);
        gRamDecompressRoutine(obj->packed, obj->unpacked);
        obj->packed = menu_gfx_get(gSys.lang + 1, NULL);
        unpack_to(obj->packed, obj->unpacked + 0x1400, 0);
        obj->task.state = SHOP_COPY_SPRITES;
        break;
    case SHOP_COPY_SPRITES:
        CpuCopy32(obj->unpacked, (void *)0x06010400, obj->gfxSize);
        heap_free(obj->unpacked);
        obj->task.state = SHOP_INIT_SPRITES;
        break;
    case SHOP_INIT_SPRITES:
        sprites_init(obj->gfxSize + 0x400, 0, 0, 0);
        obj->task.state = SHOP_MAKE_SPRITES;
        break;
    case SHOP_MAKE_SPRITES:
        shop_sprites_init(obj);
        obj->task.state = SHOP_INIT_TEXTS;
        break;
    case SHOP_INIT_TEXTS:
        obj->script = menu_script_init(heap_new(sizeof(struct MenuScript), 0, gHeapTagShopScript, 0), 7,
                                       gHeapTagShopScript);
        obj->script->task.parent = &obj->task;
        MEM_FILL(0, (void *)0x06008000, 0x4000);
        obj->textHeap =
            menu_script_init_text(obj->script, 0, 0xF, 0x06008000, 0x4B00, obj->textMap, 0, 0x7000, 0xF, 1);
        obj->redraw = SHOP_TEXTS_ALLOC;
        shop_texts_step(obj);
        obj->task.state = SHOP_LOAD_TILES;
        break;
    case SHOP_LOAD_TILES:
        obj->vramEnd = 0;
        obj->packed = menu_gfx_get(0x31, NULL);
        obj->mapSize = read_packed_length(obj->packed);
        obj->unpacked = heap_alloc_block(1, obj->mapSize, gHeapTagShopUnpack);
        gRamDecompressRoutine(obj->packed, obj->unpacked);
        obj->task.state = SHOP_COPY_TILES;
        break;
    case SHOP_COPY_TILES:
        CpuCopy32(obj->unpacked, (void *)(obj->vramEnd + 0x06000000), obj->mapSize);
        heap_free(obj->unpacked);
        obj->vramEnd += obj->mapSize;
        if (MOD(obj->vramEnd, 0x800) != 0)
            obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
        obj->task.state = SHOP_LOAD_MAPS;
        break;
    case SHOP_LOAD_MAPS:
    {
        s32 i;

        {
            u8 ids[9];

            memcpy(ids, gShopMapGfx + 1, 9);
            for (i = 0; i < 9; i++)
            {
                obj->packed = menu_gfx_get(ids[i], NULL);
                obj->maps[i] = obj->vramEnd;
                MEM_FILL(0, (void *)(obj->vramEnd + 0x06000000), 0x800);
                obj->mapSize = unpack_to(obj->packed, (void *)(obj->vramEnd + 0x06000000), 0);
                obj->vramEnd += obj->mapSize;
                if (MOD(obj->vramEnd, 0x800) != 0)
                    obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
            }
            obj->task.state = SHOP_INIT_BGS;
        }
        break;
    }
    case SHOP_INIT_BGS:
    {
        s32 len;

        if (gSys.gbPlayer == 0)
            obj->packed = menu_gfx_get(0x32, &len);
        else
            obj->packed = menu_gfx_get(0x33, &len);
        CpuCopy32(obj->packed, BG_PALETTE(0), len);
        gSys.bgPalDirty = 0xFFFF;
        REG_BUF_BG0VOFS = REG_BUF_BG1HOFS = 0;
        REG_BUF_BG1VOFS = REG_BUF_BG2HOFS = 0;
        REG_BUF_BG2VOFS = REG_BUF_BG3HOFS = 0;
        REG_BUF_BG3VOFS = REG_BUF_BG3VOFS = 0;
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        REG_BUF_BG3CNT = SHOP_INIT_BGCNT(obj, SHOP_MAP_BACKGROUND);
        if (obj->buying == 0)
        {
            REG_BUF_BG2CNT = SHOP_INIT_BGCNT(obj, SHOP_MAP_SELL);
            obj->dispcnt = 0x1D40;
        }
        else if (IS_GEAR_SHOP(obj))
        {
            REG_BUF_BG2CNT = SHOP_INIT_BGCNT(obj, SHOP_MAP_GEAR);
            REG_BUF_BG1CNT = SHOP_INIT_BGCNT(obj, SHOP_MAP_STATS);
            obj->dispcnt = 0x1F40;
        }
        else
        {
            REG_BUF_BG2CNT = SHOP_INIT_BGCNT(obj, SHOP_MAP_BUY_ITEMS);
            obj->dispcnt = 0x1D40;
        }
        REG_BUF_DISPCNT = obj->dispcnt;
        obj->task.state = SHOP_WAIT_UNPACK;
        break;
    }
    case SHOP_WAIT_UNPACK:
        if (gUnpackQueueCount != 0)
            break;
        gUnpackMode = decompress_routine_tail;
        obj->redraw = SHOP_TEXTS_DRAW;
        obj->task.state = SHOP_FADE_IN;
        break;
    case SHOP_FADE_IN:
        shop_fade_in(obj);
        obj->task.state = SHOP_WAIT_FADE_IN;
        break;
    case SHOP_WAIT_FADE_IN:
        if (shop_is_fading(obj) != 0)
            break;
        if (obj->buying == 0)
            obj->task.state = SHOP_SELL;
        else if (IS_GEAR_SHOP(obj))
            obj->task.state = SHOP_BUY_GEAR;
        else
            obj->task.state = SHOP_BUY_ITEMS;
        break;
    case SHOP_SELL:
    {
        u8 result = shop_sell_input(obj);

        if (result == 1)
            break;
        if (result == 2)
            obj->task.state = SHOP_FADE_OUT;
        break;
    }
    case SHOP_BUY_ITEMS:
    {
        u8 result = 0;

        if (obj->handState == HAND_FLIES)
        {
            if (spline_path_step(obj->spline, &obj->handX, &obj->handY) == 0)
            {
                sprite_set_anim(obj->hand, 6, -1, NULL, 0);
                sprite_turn_on(obj->hand);
                obj->hand->flags.bits.mode = ANIM_VANISH;
                obj->redraw = SHOP_TEXTS_DRAW;
                obj->handState = HAND_ARRIVES;
                if (gParty->items[SHOP_ENTRY(obj)] == 0xFF)
                    gParty->items[SHOP_ENTRY(obj)] = obj->amount;
                else
                    gParty->items[SHOP_ENTRY(obj)] += obj->amount;
                gParty->coins -= obj->price * obj->amount;
                obj->pick &= 0x7F;
                obj->amount = 1;
                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (obj->handState == HAND_ARRIVES)
        {
            if (obj->hand->flags.bits.animDone)
            {
                obj->handState = HAND_IDLE;
                sprite_turn_on(obj->cursor);
                SHOP_CURSOR_TO_ROW(obj, SHOP_LIST_Y)
            }
        }
        else
        {
            result = shop_buy_input(obj);
        }
        if (result == 1)
            break;
        if (result == 2)
            obj->task.state = SHOP_FADE_OUT;
        break;
    }
    case SHOP_BUY_GEAR:
    {
        u8 result = 0;

        if (obj->handState == HAND_FLIES)
        {
            if (spline_path_step(obj->spline, &obj->handX, &obj->handY) == 0)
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
                sprite_set_anim(obj->hand, 6, -1, NULL, 0);
                sprite_turn_on(obj->hand);
                if (obj->bro != 0xFF)
                {
                    obj->hand->x = 0x14;
                    obj->hand->y = 0x4C;
                }
                else
                {
                    obj->hand->x = 0xC0;
                    obj->hand->y = 0x2C;
                }
                obj->hand->flags.bits.mode = ANIM_VANISH;
                SHOP_REDRAW(obj)
                obj->handState = HAND_ARRIVES;
                p = owned[GEAR_LIST(obj)] + (SHOP_ENTRY(obj));
                if (*p == 0xFF)
                {
                    *p = 1;
                    for (k = 0; k < counts[GEAR_LIST(obj)]; k++)
                    {
                        if (slots[GEAR_LIST(obj)][k] == 0xFF)
                        {
                            slots[GEAR_LIST(obj)][k] = SHOP_ENTRY(obj);
                            break;
                        }
                    }
                }
                else
                {
                    *p += 1;
                }
                gParty->coins -= obj->prices[SHOP_PICK(obj)];
                if (obj->bro != 0xFF)
                {
                    gear_equip(GEAR_LIST(obj), SHOP_ENTRY(obj), obj->bro, 0);
                    obj->entries[SHOP_PICK(obj)] &= 0x7F;
                }
                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (obj->handState == HAND_ARRIVES)
        {
            if (obj->hand->flags.bits.animDone)
            {
                obj->broPick = 0;
                obj->pick &= 0x7F;
                REG_BUF_BG1CNT = SHOP_BGCNT(obj, SHOP_MAP_LIST_STATS + obj->statsBro);
                obj->handState = HAND_IDLE;
                sprite_turn_on(obj->cursor);
                SHOP_CURSOR_TO_ROW(obj, GEAR_LIST_Y)
                SHOP_REDRAW(obj)
            }
        }
        else
        {
            result = shop_gear_input(obj);
        }
        if (result == 1)
            break;
        if (result == 2)
            obj->task.state = SHOP_FADE_OUT;
        break;
    }
    case SHOP_FADE_OUT:
        shop_fade_out(obj);
        obj->task.state = SHOP_CLOSE;
        break;
    case SHOP_CLOSE:
    {
        u8 busy = shop_is_fading(obj);

        if (busy == 0)
        {
            BG_PALETTE(0)[0] = 0;
            gSys.bgPalDirty = 1;
            gSys.keyMask = obj->savedKeyMask;
            obj->keySettings->delay = obj->savedKeyDelay;
            obj->keySettings->interval = obj->savedKeyInterval;
            if (obj != NULL)
                shop_menu_destroy(obj, 3);
            task_resume(obj->task.parent);
        }
        break;
    }
    }
}

/* The shop's sell list: items, then gPantsTable rows, then gBadgeTable rows. Without the amount
 * cursor (bit 7 of pick), A starts it with the amount carried as the most (worn gear left
 * out), B leaves the list (returns 2), Up and Down move the cursor. With the amount cursor, A
 * sells: the coins go up by amount * price (at most 9999) and an entry with none left to sell is
 * taken out of the list (returns 2 when the list is empty); B ends the amount cursor, Up and Down
 * change the amount between 1 and amountMax. Returns 0 otherwise. */
u8 shop_sell_input(struct ShopMenu *obj)
{
    struct KeyRecord *keys;
    u16 up;

    if (obj->pick & SHOP_CHOSEN)
    {
        struct KeyRecord *input;

        if (obj->keySettings->pressed & A_BUTTON)
        {
            u16 *lists[3];
            s32 total;
            s32 list;
            s32 i;

            total = obj->count;
            list = 0;
            if (IS_ITEM_ENTRY(obj, SHOP_PICK(obj)))
            {
                gParty->items[obj->entries[SHOP_PICK(obj)]] -= obj->amount;
                if (gParty->items[obj->entries[SHOP_PICK(obj)]] == 0)
                    list = 1;
            }
            else if (IS_PANTS_ENTRY(obj, SHOP_PICK(obj)))
            {
                gParty->pantsCount[obj->entries[SHOP_PICK(obj)]] -= obj->amount;
                if (gParty->pantsCount[obj->entries[SHOP_PICK(obj)]] == 0 ||
                    (gParty->pantsCount[obj->entries[SHOP_PICK(obj)]] == 2 &&
                     gParty->bros[0].gear[WORN_PANTS] == obj->entries[SHOP_PICK(obj)] &&
                     gParty->bros[0].gear[WORN_PANTS] == gParty->bros[1].gear[WORN_PANTS]) ||
                    (gParty->pantsCount[obj->entries[SHOP_PICK(obj)]] == 1 &&
                     (gParty->bros[0].gear[WORN_PANTS] == obj->entries[SHOP_PICK(obj)] ||
                      gParty->bros[1].gear[WORN_PANTS] == obj->entries[SHOP_PICK(obj)])))
                    list = 2;
            }
            else if (IS_BADGE_ENTRY(obj, SHOP_PICK(obj)))
            {
                gParty->badgeCount[obj->entries[SHOP_PICK(obj)]] -= obj->amount;
                if (gParty->badgeCount[obj->entries[SHOP_PICK(obj)]] == 0 ||
                    (gParty->badgeCount[obj->entries[SHOP_PICK(obj)]] == 2 &&
                     gParty->bros[0].gear[WORN_BADGE] == obj->entries[SHOP_PICK(obj)] &&
                     gParty->bros[0].gear[WORN_BADGE] == gParty->bros[1].gear[WORN_BADGE]) ||
                    (gParty->badgeCount[obj->entries[SHOP_PICK(obj)]] == 1 &&
                     (gParty->bros[0].gear[WORN_BADGE] == obj->entries[SHOP_PICK(obj)] ||
                      gParty->bros[1].gear[WORN_BADGE] == obj->entries[SHOP_PICK(obj)])))
                    list = 3;
            }
            gParty->coins += obj->price * obj->amount;
            if (gParty->coins > 9999)
                gParty->coins = 9999;
            obj->price = 0;
            play_sound(SE_ITEM_USED, -1);
            if (list != 0)
            {
                lists[0] = &obj->itemCount;
                lists[1] = &obj->pantsCount;
                lists[2] = &obj->badgeCount;
                for (i = SHOP_PICK(obj); i < obj->count - 1; i++)
                {
                    obj->entries[i] = obj->entries[i + 1];
                    obj->basePrices[i] = obj->basePrices[i + 1];
                    obj->prices[i] = obj->prices[i + 1];
                }
                obj->entries[obj->count - 1] = 0xFF;
                obj->basePrices[obj->count - 1] = 0xFFFF;
                obj->prices[obj->count - 1] = 0xFFFF;
                (*lists[list - 1])--;
                obj->count--;
            }
            if (obj->count == 0)
            {
                sprite_turn_off(obj->cursor);
                return 2;
            }
            if (total == 7 && obj->count == 6)
            {
                obj->pick = 0;
                obj->row = 0;
            }
            else
            {
                obj->pick &= 0x7F;
                if (obj->count - 1 < obj->pick)
                {
                    obj->pick = obj->count - 1;
                    if (obj->count - 1 <= 5 && obj->pick < obj->row)
                        obj->row = obj->pick;
                }
            }
            obj->amount = 1;
            SHOP_CURSOR_TO_ROW(obj, SHOP_LIST_Y)
            SHOP_REDRAW(obj)
        }
        input = obj->keySettings;
        if (input->pressed & B_BUTTON)
        {
            obj->pick &= 0x7F;
            obj->amount = 1;
            SHOP_CURSOR_TO_ROW(obj, SHOP_LIST_Y)
            SHOP_REDRAW(obj)
            play_sound(SE_MENU_BACK, -1);
            return 0;
        }
        SHOP_AMOUNT_INPUT(obj, input)
        return 0;
    }

    keys = obj->keySettings;
    if (keys->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return 2;
    }
    if (keys->pressed & A_BUTTON)
    {
        obj->amount = 1;
        if (IS_ITEM_ENTRY(obj, obj->pick))
        {
            obj->amountMax = gParty->items[obj->entries[obj->pick]];
            obj->price = obj->prices[obj->pick];
        }
        else if (IS_PANTS_ENTRY(obj, obj->pick))
        {
            obj->amountMax = gParty->pantsCount[obj->entries[obj->pick]];
            if (gParty->bros[0].gear[WORN_PANTS] == obj->entries[obj->pick])
                obj->amountMax--;
            if (gParty->bros[1].gear[WORN_PANTS] == obj->entries[obj->pick])
                obj->amountMax--;
            obj->price = obj->prices[obj->pick];
        }
        else if (IS_BADGE_ENTRY(obj, obj->pick))
        {
            obj->amountMax = gParty->badgeCount[obj->entries[obj->pick]];
            if (gParty->bros[0].gear[WORN_BADGE] == obj->entries[obj->pick])
                obj->amountMax--;
            if (gParty->bros[1].gear[WORN_BADGE] == obj->entries[obj->pick])
                obj->amountMax--;
            obj->price = obj->prices[obj->pick];
        }
        obj->pick |= 0x80;
        obj->cursor->x = 0xA4;
        obj->cursor->y = 0x72;
        obj->greeting = 0;
        SHOP_REDRAW(obj)
        play_sound(SE_MENU_CONFIRM, -1);
        return 0;
    }
    up = keys->fired & DPAD_UP;
    if (up)
    {
        SHOP_LIST_UP(obj)
    }
    else if (keys->fired & DPAD_DOWN)
    {
        SHOP_LIST_DOWN(obj)
    }
    else
    {
        return 0;
    }
    obj->cursor->y = obj->row * 11 + SHOP_LIST_Y;
    play_sound(SE_MENU_MOVE, -1);
    shop_sell_rate_update(obj);
    SHOP_REDRAW(obj)
    return 0;
}

/* Choosing how many of a shop entry to buy. Without the amount cursor (bit 7 of pick), A
 * starts it when the entry can be bought (the most is the coins divided by the price, at most 99
 * in all with the ones already owned), B leaves the list (returns 2), Up and Down move the
 * cursor. With the amount cursor, A starts the hand's path from the entry's row to the bag, B
 * ends the amount cursor, Up and Down change the amount between 1 and amountMax. Returns 0
 * otherwise. */
u8 shop_buy_input(struct ShopMenu *obj)
{
    struct KeyRecord *keys;
    u16 up;

    if (obj->pick & SHOP_CHOSEN)
    {
        struct KeyRecord *input;

        if (obj->keySettings->pressed & A_BUTTON)
        {
            SHOP_HAND_TO_BAG(obj, SHOP_LIST_Y - 4)
            play_sound(SE_MENU_CONFIRM, -1);
            sprite_turn_off(obj->cursor);
        }
        input = obj->keySettings;
        if (input->pressed & B_BUTTON)
        {
            obj->pick &= 0x7F;
            obj->amount = 1;
            SHOP_CURSOR_TO_ROW(obj, SHOP_LIST_Y)
            SHOP_REDRAW(obj)
            play_sound(SE_MENU_BACK, -1);
            return 0;
        }
        SHOP_AMOUNT_INPUT(obj, input)
        return 0;
    }

    keys = obj->keySettings;
    if (keys->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return 2;
    }
    if (keys->pressed & A_BUTTON)
    {
        u16 price = obj->prices[obj->pick];
        u16 most = UDIV(gParty->coins, price);
        u8 owned;

        if (gParty->items[SHOP_ENTRY(obj)] != 99 && price <= gParty->coins)
        {
            obj->amount = 1;
            if (most > 99)
                most = 99;
            if (gParty->items[SHOP_ENTRY(obj)] != 0xFF)
            {
                owned = gParty->items[SHOP_ENTRY(obj)];
                if (owned + most > 99)
                    most = 99 - owned;
            }
            obj->amountMax = most;
            obj->price = price;
            obj->pick |= 0x80;
            obj->cursor->x = 0xA4;
            obj->cursor->y = 0x72;
            obj->greeting = 0;
            SHOP_REDRAW(obj)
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
        SHOP_LIST_UP(obj)
        obj->cursor->y = obj->row * 11 + SHOP_LIST_Y;
        obj->rate = shop_price(obj, 0, gItemTable[SHOP_ENTRY(obj)].rateClass, 3, 0);
        SHOP_REDRAW(obj)
        play_sound(SE_MENU_MOVE, -1);
    }
    else if (keys->fired & DPAD_DOWN)
    {
        SHOP_LIST_DOWN(obj)
        obj->cursor->y = obj->row * 11 + SHOP_LIST_Y;
        obj->rate = shop_price(obj, 0, gItemTable[SHOP_ENTRY(obj)].rateClass, 3, 0);
        SHOP_REDRAW(obj)
        play_sound(SE_MENU_MOVE, -1);
    }
    return 0;
}

/* One step of the gear shop's cursor. gearList picks the list (gPantsTable or gBadgeTable, Up and
 * Down, A chooses it, B leaves with 2), pick the entry in it (A chooses one the bros can
 * afford and do not carry nine of yet), broPick the bro who tries it on (Left and Right, A starts
 * the hand's path to him or back when he cannot wear it). L and R switch the tile map shown on
 * BG1 while no entry is chosen. Returns 0 otherwise. */
u8 shop_gear_input(struct ShopMenu *obj)
{
    struct Room *room = (struct Room *)obj->task.parent;
    u8 *carried[2];
    u32 chosen;

    carried[0] = gParty->pantsCount;
    carried[1] = gParty->badgeCount;
    if (obj->gearList & GEAR_LIST_OPEN)
    {
        if (obj->broPick & SHOP_CHOSEN)
        {
            if (obj->keySettings->pressed & A_BUTTON)
            {
                if (GEAR_LIST(obj) != GEAR_PANTS)
                {
                    if (!room->together && !room->switching)
                    {
                        if (!(obj->broPick & 0x7F))
                            obj->bro = room->leader;
                        else
                            obj->bro = 0xFF;
                    }
                    else if ((obj->broPick & 0x7F) == 2)
                        obj->bro = 0xFF;
                    else
                        obj->bro = obj->broPick & 0x7F;
                }
                else if (!room->together && !room->switching)
                {
                    if (!(obj->broPick & 0x7F))
                        obj->bro = room->leader;
                    else
                        obj->bro = 0xFF;
                }
                else
                {
                    u8 bro = obj->broPick & 0x7F;
                    u8 wearers = gPantsTable[SHOP_ENTRY(obj)].wearers;

                    if (bro != (wearers + 1) >> 1)
                    {
                        if (wearers == 3)
                            obj->bro = bro;
                        else
                            obj->bro = wearers - 1;
                    }
                    else
                        obj->bro = 0xFF;
                }
                obj->handState = HAND_FLIES;
                obj->handPath[0][0] = 0x1C;
                obj->handPath[0][1] = obj->row * 11 + 8;
                if (obj->bro != 0xFF)
                {
                    obj->handPath[2][0] = 0x10;
                    obj->handPath[2][1] = 0x48;
                    obj->handPath[1][0] = 0;
                    obj->handPath[1][1] = DIV(obj->handPath[0][1] + obj->handPath[2][1], 2);
                    play_sound(SE_MENU_CONFIRM, -1);
                }
                else
                {
                    obj->handPath[2][0] = 0xC0;
                    obj->handPath[2][1] = 0x2C;
                    obj->handPath[1][0] = 0xC0;
                    obj->handPath[1][1] = obj->row * 11 + 8;
                    play_sound(SE_MENU_BACK, -1);
                }
                spline_path_start(obj->spline, obj->handPath[0], 3, 0xA00);
                obj->handX = 0x1C00;
                obj->handY = (obj->row * 11 + 8) << 8;
                sprite_turn_off(obj->cursor);
            }
            else if (obj->keySettings->pressed & B_BUTTON)
            {
                obj->bro = 0xFF;
                SHOP_HAND_TO_BAG(obj, GEAR_LIST_Y - 4)
                sprite_turn_off(obj->cursor);
                play_sound(SE_MENU_BACK, -1);
            }
            else if (obj->keySettings->pressed & DPAD_LEFT)
            {
                if (obj->broPick & 0x7F)
                {
                    obj->broPick = obj->broPick - 1;
                    obj->cursor->x = (obj->broPick & 0x7F) * 62 + 0x18;
                }
                play_sound(SE_MENU_MOVE, -1);
            }
            else if (obj->keySettings->pressed & DPAD_RIGHT)
            {
                if (GEAR_LIST(obj) != GEAR_PANTS)
                {
                    if (!room->together && !room->switching)
                    {
                        if ((obj->broPick & 0x7F) != 1)
                        {
                            obj->broPick = obj->broPick + 1;
                            obj->cursor->x = (obj->broPick & 0x7F) * 62 + 0x18;
                        }
                    }
                    else if ((obj->broPick & 0x7F) != 2)
                    {
                        obj->broPick = obj->broPick + 1;
                        obj->cursor->x = (obj->broPick & 0x7F) * 62 + 0x18;
                    }
                }
                else if (!room->together && !room->switching &&
                         (gPantsTable[SHOP_ENTRY(obj)].wearers >> room->leader) & 1)
                {
                    if ((obj->broPick & 0x7F) != 1)
                    {
                        obj->broPick = obj->broPick + 1;
                        obj->cursor->x = (obj->broPick & 0x7F) * 62 + 0x18;
                    }
                }
                else if ((obj->broPick & 0x7F) != (gPantsTable[SHOP_ENTRY(obj)].wearers + 1) >> 1)
                {
                    obj->broPick++;
                    obj->cursor->x = (obj->broPick & 0x7F) * 62 + 0x18;
                }
                play_sound(SE_MENU_MOVE, -1);
            }
        }
        else if ((chosen = obj->pick & 0x80) != 0)
        {
            struct KeyRecord *input = obj->keySettings;
            u16 keys = input->pressed;

            if (keys & B_BUTTON)
            {
                obj->pick &= 0x7F;
                REG_BUF_BG1CNT = SHOP_BGCNT(obj, SHOP_MAP_LIST_STATS + obj->statsBro);
                SHOP_CURSOR_TO_ROW(obj, GEAR_LIST_Y)
                SHOP_REDRAW(obj)
                play_sound(SE_MENU_BACK, -1);
            }
            else if (keys & A_BUTTON)
            {
                if (obj->broPick != 0)
                {
                    obj->pick &= 0x7F;
                    REG_BUF_BG1CNT = SHOP_BGCNT(obj, SHOP_MAP_LIST_STATS + obj->statsBro);
                    SHOP_CURSOR_TO_ROW(obj, GEAR_LIST_Y)
                    SHOP_REDRAW(obj)
                    play_sound(SE_MENU_BACK, -1);
                }
                else
                {
                    if (!room->together && !room->switching && !GEAR_LIST(obj) &&
                        !((gPantsTable[SHOP_ENTRY(obj)].wearers >> room->leader) & 1))
                    {
                        obj->bro = 0xFF;
                        SHOP_HAND_TO_BAG(obj, GEAR_LIST_Y - 4)
                        sprite_turn_off(obj->cursor);
                    }
                    else
                    {
                        obj->broPick = 0x80;
                        obj->cursor->x = 0x18;
                        SHOP_REDRAW(obj)
                    }
                    play_sound(SE_MENU_CONFIRM, -1);
                }
            }
            else if (input->fired & DPAD_LEFT)
            {
                if (obj->broPick == 1)
                {
                    obj->broPick = 0;
                    obj->cursor->x = 0x18;
                }
                play_sound(SE_MENU_MOVE, -1);
            }
            else if (input->fired & DPAD_RIGHT)
            {
                if (obj->broPick == 0)
                {
                    obj->broPick = 1;
                    obj->cursor->x = 0x56;
                }
                play_sound(SE_MENU_MOVE, -1);
            }
        }
        else
        {
            struct KeyRecord *input;
            u16 up;

            if (obj->keySettings->pressed & B_BUTTON)
            {
                obj->gearList &= 0x7F;
                obj->cursor->x = 0x24;
                obj->cursor->y = obj->gearList * 24 + 0x2B;
                REG_BUF_BG2CNT = SHOP_BGCNT(obj, SHOP_MAP_GEAR);
                REG_BUF_BG1CNT = SHOP_BGCNT(obj, SHOP_MAP_STATS + obj->statsBro);
                SHOP_REDRAW(obj)
                obj->greeting = 1;
                play_sound(SE_MENU_BACK, -1);
            }
            input = obj->keySettings;
            if (input->pressed & A_BUTTON)
            {
                if (carried[GEAR_LIST(obj)][obj->entries[obj->pick] & 0x7F] != 9 &&
                    obj->prices[obj->pick] <= gParty->coins)
                {
                    obj->broPick = chosen;
                    obj->pick |= 0x80;
                    obj->cursor->x = obj->broPick * 62 + 0x18;
                    obj->cursor->y = 0x7E;
                    REG_BUF_BG1CNT = SHOP_BGCNT(obj, SHOP_MAP_STATS + obj->statsBro);
                    SHOP_REDRAW(obj)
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
                    SHOP_LIST_UP(obj)
                    obj->cursor->y = obj->row * 11 + GEAR_LIST_Y;
                    play_sound(SE_MENU_MOVE, -1);
                    SHOP_GEAR_RATE_UPDATE(obj, SHOP_ENTRY(obj))
                    SHOP_REDRAW(obj)
                }
                else if (input->fired & DPAD_DOWN)
                {
                    SHOP_LIST_DOWN(obj)
                    obj->cursor->y = obj->row * 11 + GEAR_LIST_Y;
                    play_sound(SE_MENU_MOVE, -1);
                    SHOP_GEAR_RATE_UPDATE(obj, SHOP_ENTRY(obj))
                    SHOP_REDRAW(obj)
                }
            }
        }
    }
    else
    {
        struct KeyRecord *input = obj->keySettings;
        u16 keys = input->pressed;

        if (keys & B_BUTTON)
        {
            play_sound(SE_MENU_BACK, -1);
            return 2;
        }
        if (keys & A_BUTTON)
        {
            obj->count = obj->gearList != 0 ? obj->badgeCount : obj->pantsCount;
            obj->entries = obj->gearList != 0 ? obj->badges : obj->pants;
            obj->prices = obj->gearList != 0 ? obj->badgePrices : obj->pantsPrices;
            obj->pick = 0;
            obj->row = 0;
            obj->gearList |= 0x80;
            SHOP_CURSOR_TO_ROW(obj, GEAR_LIST_Y)
            REG_BUF_BG2CNT = SHOP_BGCNT(obj, SHOP_MAP_GEAR_LIST);
            REG_BUF_BG1CNT = SHOP_BGCNT(obj, SHOP_MAP_LIST_STATS + obj->statsBro);
            SHOP_GEAR_RATE_UPDATE(obj, obj->entries[SHOP_PICK(obj)])
            obj->greeting = 0;
            SHOP_REDRAW(obj)
            play_sound(SE_MENU_CONFIRM, -1);
        }
        else if (input->fired & DPAD_UP)
        {
            if (obj->gearList == 1)
            {
                obj->gearList = 0;
                obj->cursor->y = 0x2B;
                SHOP_REDRAW(obj)
            }
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (input->fired & DPAD_DOWN)
        {
            if (obj->gearList == 0)
            {
                obj->gearList = 1;
                obj->cursor->y = 0x43;
                SHOP_REDRAW(obj)
            }
            play_sound(SE_MENU_MOVE, -1);
        }
    }
    if (!(obj->pick & SHOP_CHOSEN) && (obj->keySettings->pressed & (R_BUTTON | L_BUTTON)))
    {
        obj->statsBro ^= 1;
        REG_BUF_BG1CNT = SHOP_BGCNT(obj, SHOP_MAP_STATS + obj->statsBro - (obj->gearList >> 7) * 2);
        SHOP_REDRAW(obj)
    }
    return 0;
}

/* Creates the menu's two sprites: the cursor (record 0) at x 0x24, on the row of the entry under
 * the cursor (or of gearList in a shop's gear and badge lists), and the hand (record 6) at
 * 0xC0, 0x2C. Then runs the object list passes once. */
void shop_sprites_init(struct ShopMenu *obj)
{
    obj->cursor = sprite_new(5, 0x6000, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->cursor, 0, -1, NULL, 0);
    sprite_turn_on(obj->cursor);
    if (obj->buying == 0 || !IS_GEAR_SHOP(obj))
    {
        obj->cursor->x = 0x24;
        obj->cursor->y = obj->pick * 11 + 0x1C;
    }
    else
    {
        obj->cursor->x = 0x24;
        obj->cursor->y = obj->gearList * 24 + 0x2B;
    }
    SPRITE_SET_PRIORITIES(obj->cursor, 0);
    obj->cursor->depth = 0xEFFF;
    obj->cursor->oam.bits.affineSlot = 0;
    obj->cursor->gfx.bits.callAlways = 0;
    obj->cursor->gfx.bits.unpackNow = 0;

    obj->hand = sprite_new(5, 0x6000, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->hand, 6, -1, NULL, 0);
    obj->hand->x = 0xC0;
    obj->hand->y = 0x2C;
    obj->hand->depth = 0xEFFF;
    SPRITE_SET_PRIORITIES(obj->hand, 0);
    obj->hand->oam.bits.affineSlot = 0;
    obj->hand->gfx.bits.callAlways = 0;
    obj->hand->gfx.bits.unpackNow = 0;
    obj->hand->flags.bits.mode = ANIM_VANISH;
    sprites_step_anims();
    sprites_draw();
    SORT_OAM_NODES();
}

/* Draws the shop panel's sprites and numbers: the hand with the icon of the entry it carries,
 * the box with the entry's price and value, the list rows (price, icon, which bro wears the gear,
 * the mark of a new entry) with the scroll arrows, the coins, the amount carried of the entry
 * under the cursor, the amount and the total price while choosing an amount, and on the gear
 * screen the stats of the bro who tries the gear on. Returns the next free OAM entry. */
u16 *shop_menu_draw(struct ShopMenu *obj, u16 *oam)
{
    u8 *carried[2];
    u16 tile;
    u16 rowTile;
    s32 listRow;
    u16 tailTile;
    u32 carriedCount;
    s32 i;

    if (obj->handState == HAND_FLIES)
    {
        if (obj->buying != 0)
        {
            if (IS_GEAR_SHOP(obj))
            {
                if (GEAR_LIST(obj) != GEAR_PANTS)
                    tile = TILE_BADGE;
                else
                    tile = TILE_PANTS + gPantsTable[SHOP_ENTRY(obj)].wearers;
            }
            else
            {
                tile = TILE_SHOP_ITEMS + gItemTable[SHOP_ENTRY(obj)].shopIcon;
            }
        }
        oam = DRAW_ICON(oam, obj->handX >> 8, obj->handY >> 8, tile);
    }

    if (obj->buying == 0 || !IS_GEAR_SHOP(obj) || (obj->gearList & GEAR_LIST_OPEN))
    {
        oam = draw_sprite(oam, 0xA5, 0xD, 0, 1, 1, 0x144, 1, 0, 0, 0);
        if (obj->buying == 0)
        {
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                      UDIV(obj->basePrices[SHOP_PICK(obj)], 4), oam, 0xA8, 8, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, obj->rate, oam, 0xBF, 5, 3, 6, 6);
            oam = draw_sprite(oam, 0xC8, 0x10, 0, 1, 0, TILE_PLUS, 2, 1, 0, 0);
            oam = draw_sprite(oam, 0xD2, 0xC, 0, 0, 0, TILE_PERCENT, 2, 1, 0, 0);
            {
                s32 j;
                for (j = 0; j < 2; j++)
                {
                    s32 wears = (obj->wearers >> j) & 1;

                    if (wears)
                        oam = draw_sprite(oam, 0xD9 + j * 3, 8 + j * 8, 0, 1, 0, TILE_WEARER + j * 2, 2, 2, 0,
                                          0);
                }
            }
        }
        else
        {
            if (IS_GEAR_SHOP(obj))
            {
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                          GEAR_LIST(obj) ? gBadgeTable[SHOP_ENTRY(obj)].price
                                                         : gPantsTable[SHOP_ENTRY(obj)].price,
                                          oam, 0xA8, 8, 3, -1, -1);
            }
            else
            {
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gItemTable[SHOP_ENTRY(obj)].price,
                                          oam, 0xA8, 8, 3, -1, -1);
            }
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, obj->rate, oam, 0xBF, 5, 3, 6, 6);
            oam = draw_sprite(oam, 0xC8, 0x10, 0, 1, 0, TILE_MINUS, 2, 1, 0, 0);
            oam = draw_sprite(oam, 0xD2, 0xC, 0, 0, 0, TILE_PERCENT, 2, 1, 0, 0);
            {
                s32 j;
                for (j = 0; j < 2; j++)
                {
                    s32 wears = (obj->wearers >> j) & 1;

                    if ((u8)wears)
                        oam = draw_sprite(oam, 0xD9 + j * 3, 8 + j * 8, 0, 1, 0, TILE_WEARER + j * 2, 2, 2, 0,
                                          0);
                }
            }
        }

        if (obj->buying == 0 || !IS_GEAR_SHOP(obj))
        {
            if (obj->row <= 1)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x278, 2, 0, 0, 0);
            else if (obj->row <= 3)
            {
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x27C, 2, 0, 0, 0);
            }
            else
            {
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x284, 2, 0, 0, 0);
                oam = draw_sprite(oam, 0xA0, 0x38, 0, 0, 1, 0x28C, 2, 0, 0, 0);
            }
        }
        else if (obj->row == 0)
            oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x156, 2, 0, 0, 0);
        else if (obj->row <= 2)
            oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x278, 2, 0, 0, 0);
        else if (obj->row <= 4)
        {
            oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x27C, 2, 0, 0, 0);
        }
        else
        {
            oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x284, 2, 0, 0, 0);
            oam = draw_sprite(oam, 0xA0, 0x38, 0, 0, 1, 0x28C, 2, 0, 0, 0);
        }
    }

    if (obj->buying != 0)
    {
        if (IS_GEAR_SHOP(obj))
        {
            u8 hi = obj->gearList & GEAR_LIST_OPEN;

            if (hi)
            {
                oam = draw_sprite(oam, 8, 0x43, 0, 2, 2, GEAR_LIST(obj) * 8 + TILE_GEAR_LISTS, 2, 2, 0, 0);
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
    if ((obj->buying == 0 || !IS_GEAR_SHOP(obj) || (obj->gearList & GEAR_LIST_OPEN)) && obj->count > 6)
    {
        for (i = 0; i < 2; i++)
            oam = draw_sprite(oam, 0x50, i * 0x48 + ((obj->gearList & GEAR_LIST_OPEN) ? 0 : 0x10), 0, 0, 0,
                              TILE_LIST_ARROW, 0, 2, 0, i);
    }

    if (obj->buying == 0)
    {
        s32 idx;
        s32 row;
        u8 role;

        idx = SHOP_PICK(obj) - obj->row;
        if (idx < 0)
            idx = obj->count + SHOP_PICK(obj) - obj->row;
        for (row = 0; obj->count <= 5 ? row < obj->count : row <= 5;)
        {
            u32 item = obj->entries[idx];
            s32 y;

            role = 0;
            if (IS_ITEM_ENTRY(obj, idx))
            {
                rowTile = TILE_ITEMS + gItemTable[item].icon;
            }
            else if (IS_PANTS_ENTRY(obj, idx))
            {
                if (item == gParty->bros[0].gear[WORN_PANTS] && item == gParty->bros[1].gear[WORN_PANTS])
                    role = 3;
                else if (item == gParty->bros[0].gear[WORN_PANTS])
                    role = 1;
                else if (item == gParty->bros[1].gear[WORN_PANTS])
                    role = 2;
                rowTile = TILE_PANTS + gPantsTable[item].wearers;
            }
            else if (IS_BADGE_ENTRY(obj, idx))
            {
                if (item == gParty->bros[0].gear[WORN_BADGE])
                {
                    if (item == gParty->bros[1].gear[WORN_BADGE])
                        role = 3;
                    else
                        role = 1;
                }
                else if (item == gParty->bros[1].gear[WORN_BADGE])
                    role = 2;
                rowTile = TILE_BADGE;
            }
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, obj->prices[idx], oam, 0x88,
                                      row * 11 + 0x14, 3, -1, -1);
            y = row * 11 + 0x18;
            oam = DRAW_ICON(oam, 0x1C, y, rowTile);
            if (role == 3)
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
                if (role != 0)
                    oam = DRAW_ICON(oam, 0x14, y, role + TILE_WORN_BY_MARIO - 1);
            }
            if (idx >= obj->count)
                idx = 0;
        }
    }
    else if (IS_GEAR_SHOP(obj))
    {
        if (obj->gearList & GEAR_LIST_OPEN)
        {
            s32 idx;
            u8 role;

            idx = SHOP_PICK(obj) - obj->row;
            if (idx < 0)
                idx = obj->count + SHOP_PICK(obj) - obj->row;
            for (listRow = 0; obj->count <= 5 ? listRow < obj->count : listRow <= 5; listRow++)
            {
                u32 item = obj->entries[idx] & 0x7F;
                u16 price;
                u16 icon;

                role = 0;
                if (GEAR_LIST(obj) != GEAR_PANTS)
                {
                    if (item == gParty->bros[0].gear[WORN_BADGE] && item == gParty->bros[1].gear[WORN_BADGE])
                        role = 3;
                    else if (item == gParty->bros[0].gear[WORN_BADGE])
                        role = 1;
                    else if (item == gParty->bros[1].gear[WORN_BADGE])
                        role = 2;
                    price = obj->prices[idx];
                    icon = TILE_BADGE;
                }
                else
                {
                    if (item == gParty->bros[0].gear[WORN_PANTS])
                    {
                        if (item == gParty->bros[1].gear[WORN_PANTS])
                            role = 3;
                        else
                            role = 1;
                    }
                    else if (item == gParty->bros[1].gear[WORN_PANTS])
                        role = 2;
                    price = obj->prices[idx];
                    icon = TILE_PANTS + gPantsTable[item].wearers;
                }
                oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, price, oam, 0x88, listRow * 11 + 4, 3,
                                          -1, -1);
                oam = DRAW_ICON(oam, 0x1C, listRow * 11 + 8, icon);
                /* Both bros wear it: two markers; one bro: one marker. */
                if (role == 3)
                {
                    for (i = 0; i < 2; i++)
                        oam = DRAW_ICON(oam, 0xE + i * 6, listRow * 11 + 8, TILE_WORN_BY_MARIO + i);
                }
                else if (role != 0)
                {
                    oam = DRAW_ICON(oam, 0x14, listRow * 11 + 8, role + TILE_WORN_BY_MARIO - 1);
                }
                if (obj->entries[idx] & 0x80)
                    oam = draw_sprite(oam, 0xC, listRow * 11 + 8, 0, 1, 0, TILE_NEW, 2, 2, 0, 0);
                idx++;
                if (idx >= obj->count)
                    idx = 0;
            }
        }
    }
    else
    {
        s32 idx;
        s32 row;

        idx = SHOP_PICK(obj) - obj->row;
        if (idx < 0)
            idx = obj->count + SHOP_PICK(obj) - obj->row;
        for (row = 0; obj->count <= 5 ? row < obj->count : row <= 5; row++)
        {
            u8 item = obj->entries[idx] & 0x7F;
            s32 y;

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, obj->prices[idx], oam, 0x88,
                                      row * 11 + 0x14, 3, -1, -1);
            y = row * 11 + 0x18;
            oam = DRAW_ICON(oam, 0x1C, y, TILE_SHOP_ITEMS + gItemTable[item].shopIcon);
            if (obj->entries[idx] & 0x80)
                oam = draw_sprite(oam, 0xC, y, 0, 1, 0, TILE_NEW, 2, 2, 0, 0);
            idx++;
            if (idx >= obj->count)
                idx = 0;
        }
    }

    oam = draw_number_sprites(NUMBER_RIGHT, gParty->coins, oam, 0xC0, 0x48, 4, -1, 7);
    if (obj->buying != 0)
    {
        if (IS_GEAR_SHOP(obj))
        {
            u8 *count;

            if (obj->gearList & GEAR_LIST_OPEN)
            {
                carried[0] = gParty->pantsCount;
                carried[1] = gParty->badgeCount;
                if (GEAR_LIST(obj) != GEAR_PANTS)
                    oam = DRAW_ICON(oam, 0xC0, 0x2C, TILE_BADGE);
                else
                    oam = DRAW_ICON(oam, 0xC0, 0x2C, TILE_PANTS + gPantsTable[SHOP_ENTRY(obj)].wearers);
                count = &carried[GEAR_LIST(obj)][SHOP_ENTRY(obj)];
                if (*count == 0xFF)
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, 0, oam, 0xC0, 0x30, 2, -1, -1);
                else
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, *count, oam, 0xC0, 0x30, 2, -1,
                                              -1);
            }
        }
        else
        {
            oam = DRAW_ICON(oam, 0xC0, 0x2C, TILE_SHOP_ITEMS + gItemTable[SHOP_ENTRY(obj)].shopIcon);
            if (gParty->items[SHOP_ENTRY(obj)] == 0xFF)
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, 0, oam, 0xC0, 0x30, 2, -1, -1);
            else
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->items[SHOP_ENTRY(obj)],
                                          oam, 0xC0, 0x30, 2, -1, -1);
        }
    }
    else
    {
        u8 item = SHOP_ENTRY(obj);

        if (IS_ITEM_ENTRY(obj, SHOP_PICK(obj)))
        {
            tailTile = TILE_ITEMS + gItemTable[item].icon;
            carriedCount = gParty->items[item];
        }
        else if (IS_PANTS_ENTRY(obj, SHOP_PICK(obj)))
        {
            tailTile = TILE_PANTS + gPantsTable[item].wearers;
            carriedCount = gParty->pantsCount[item];
        }
        else if (IS_BADGE_ENTRY(obj, SHOP_PICK(obj)))
        {
            tailTile = TILE_BADGE;
            carriedCount = gParty->badgeCount[item];
        }
        oam = DRAW_ICON(oam, 0xC0, 0x2C, tailTile);
        oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, carriedCount, oam, 0xC0, 0x30, 2, -1, -1);
    }

    if (obj->pick & SHOP_CHOSEN)
    {
        if (!IS_GEAR_SHOP(obj) || obj->buying == 0)
        {
            oam =
                draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, obj->amount, oam, 0x9C, 0x68, 3, -1, -1);
            oam = draw_sprite(oam, 0xB3, 0x6D, 0, 0, 0, TILE_ARROW, 1, 0, 0, 0);
            if (obj->amountMax > 1)
            {
                s32 n;

                for (n = 0; n < 2; n++)
                    oam = draw_sprite(oam, 0xA4, 0x64 + n * 0x13, 0, 0, 0, TILE_LIST_ARROW, 0, 2, 0, n);
            }
            if (obj->buying == 0)
                oam = draw_number_sprites(NUMBER_CENTERED, obj->price * obj->amount, oam, 0xBB, 0x68, 4, -1,
                                          -1);
            else
                oam = draw_number_sprites(NUMBER_CENTERED, obj->price * obj->amount, oam, 0xBB, 0x68, 4, -1,
                                          -1);
        }
    }
    if (obj->buying == 0)
        return oam;
    if (IS_GEAR_SHOP(obj))
    {
        u8 hi = obj->pick & 0x80;

        if (hi == 0)
        {
            if (obj->gearList & GEAR_LIST_OPEN)
            {
                u8 worn[2] = { gParty->bros[obj->statsBro].gear[WORN_PANTS],
                               gParty->bros[obj->statsBro].gear[WORN_BADGE] };
                if (GEAR_LIST(obj) == GEAR_PANTS)
                {
                    oam = DRAW_STAT_NAME(oam, 8, 0x64, TILE_HP);
                    oam = DRAW_STAT_NAME(oam, 0x70, 0x64, TILE_DEF);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                              gParty->bros[obj->statsBro].maxHp, oam, 0x28, 0x64, 3, -1, -1);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                              gParty->bros[obj->statsBro].def, oam, 0x90, 0x64, 3, -1, -1);
                    oam = draw_pants_stats(oam, obj->statsBro, worn[GEAR_LIST(obj)], SHOP_ENTRY(obj), 1);
                }
                else if (GEAR_LIST(obj) == GEAR_BADGES)
                {
                    oam = DRAW_STAT_NAME(oam, 8, 0x64, TILE_BP);
                    oam = DRAW_STAT_NAME(oam, 0x70, 0x64, TILE_POW);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                              gParty->bros[obj->statsBro].maxBp, oam, 0x28, 0x64, 3, -1, -1);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                              gParty->bros[obj->statsBro].pow, oam, 0x90, 0x64, 3, -1, -1);
                    oam = draw_badge_stats(oam, obj->statsBro, worn[GEAR_LIST(obj)], SHOP_ENTRY(obj), 1);
                }
            }
            oam = draw_sprite(oam, 0x1C, 0x46, 0, 0, 1, 0x14E, 1, 0, 0, 0);
            oam = draw_sprite(oam, 0x6C, 0x46, 0, 0, 1, 0x152, 1, 0, 0, 0);
        }
    }
    return oam;
}
