/* The menu of a shop: buying, selling, putting on what was bought, its texts, and how it is opened. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_draw.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/spline_path.h"
#include "menu/file_select.h"
#include "menu/gear.h"
#include "menu/items.h"
#include "menu/menu_draw.h"
#include "menu/menu_sprites.h"
#include "menu/shop_goods.h"
#include "script/script_vars.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/shop_menu.h"
#include "struct/sound_ids.h"
#include "struct/spline_path.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/party.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"

/* The y of the cursor on the first row of the list, in a shop for items and in one for gear */
#define SHOP_LIST_Y 0x1C

#define GEAR_LIST_Y 0xC

/* What the input functions return when the shop is to close */
#define SHOP_LEAVE 2

/* ShopTexts.texts */
enum ShopText
{
    SHOP_TEXT_BUY,
    SHOP_TEXT_SELL,

    SHOP_TEXT_HOW_MANY,
    SHOP_TEXT_HOW_MANY_TO_SELL,
    SHOP_TEXT_WEAR_NOW,
    SHOP_TEXT_KEEP_PANTS,
    SHOP_TEXT_WEAR_BADGE_NOW,
    SHOP_TEXT_KEEP_BADGE,

    SHOP_TEXT_WELCOME,
    SHOP_TEXT_THANKS,
    SHOP_TEXT_FULL,
    SHOP_TEXT_YES,
    SHOP_TEXT_NO,

    SHOP_TEXT_MARIO,
    SHOP_TEXT_LUIGI,
    SHOP_TEXT_PANTS,
    SHOP_TEXT_BADGES,
    SHOP_TEXT_LOOKS_GOOD, /* not used */
    SHOP_TEXT_COUNT
};

/* What a shop says, in one language */
struct ShopTexts
{
    u8 *texts[SHOP_TEXT_COUNT];
};

#include "data/menu/shop/gShopTextLists_refs.inc"

/* per language: the shops for items and for gear in the castle town, then those in Fungitown */
ShopTexts gShopTextLists[] = {
#include "data/menu/shop/gShopTextLists.inc"
};

ShopTexts *gCastleItemShopTexts[] = {
#include "data/menu/shop/gCastleItemShopTexts.inc"
};

ShopTexts *gFungitownItemShopTexts[] = {
#include "data/menu/shop/gFungitownItemShopTexts.inc"
};

ShopTexts *gCastleGearShopTexts[] = {
#include "data/menu/shop/gCastleGearShopTexts.inc"
};

ShopTexts *gFungitownGearShopTexts[] = {
#include "data/menu/shop/gFungitownGearShopTexts.inc"
};

/* The highest discount: 50 %, 8.8 */
#define PRICE_RATE_MAX (50 << 8)

ShopDrawTask::ShopDrawTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* Opens the menu of a shop, for buying or selling. It changes the repeat of the keys until it is closed. */
ShopMenu::ShopMenu(u32 prio, const char *tag, u32 buying, u32 shop, s32 neg) : Task(prio, tag)
{
    ShopDrawTask *subTask;

    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    keySettings = &gSys.keys[KEY_SLOT_GAME];
    savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;

    savedKeyDelay = keySettings->delay;
    savedKeyInterval = keySettings->interval;
    keySettings->delay = 10;
    keySettings->interval = 8;
    this->buying = buying;
    this->shop = shop;

    subTask = new (HEAP_IWRAM, "SHDR", true) ShopDrawTask(8, "SHDR");
    drawTask = subTask;
    fader = new (HEAP_IWRAM, "FADE", true) PaletteFader(8, "FADE", 8);
    spline = new (HEAP_IWRAM, "BSPL", true) SplinePath();
    drawTask->parent = this;
    fader->parent = this;
}

/* ==========================================================================
 * Closing the shop and freeing its lists
 * ========================================================================== */

/* Closes the shop: its lists, texts and sprites are freed, and the screen is switched off. */
ShopMenu::~ShopMenu()
{
    void *last;

    /* the screen and the windows are switched off */
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    dma_cancel_request(BG_VRAM + 26 * BG_MAP_SIZE);
    sprites_free();

    /* the texts are freed */
    delete script;
    delete[] textMap;

    /* selling: the list of the bag's items and their prices goes */
    if (buying == 0)
    {
        delete[] prices;
        delete[] basePrices;
        last = entries;
        delete[] last;
    }
    else if (shop & 1)
    {
        delete[] pantsPrices;
        delete[] badgePrices;
        delete[] pants;
        last = badges;
        delete[] last;
    }
    else
    {
        delete[] prices;
        last = entries;
        delete[] last;
    }

    /* the hand's path and the fader are freed */
    delete spline;
    spline = NULL;
    delete fader;

    fader = NULL;
    delete drawTask;
    drawTask = NULL;
}

/* ==========================================================================
 * Steps of the shop, from the lists to closing
 * ========================================================================== */

/* The shop, one frame: it builds the lists of what it sells, loads the graphics step by step, then runs
 * the sell, item or gear list until the shop closes. */
void ShopMenu::run()
{
    switch (state)
    {
    case SHOP_BUILD_LISTS:
    {
        s32 last;
        s32 k;

        gSys.palMask = 0;
        redraw = 0;
        redrawStep = 0;

        /* the buyer is greeted; the seller is not */
        if (buying == 0)
            greeting = 0;
        else
            greeting = 1;

        /* the lists start at the top, with the pants and the first bro */
        gearList = GEAR_PANTS;
        statsBro = 0;
        count = 0;
        badgeCount = 0;
        pantsCount = 0;
        pick = 0;
        row = 0;
        price = 0;
        amount = 1;

        /* the new goods flag is read once, then cleared */
        if (test_flag(gGameVars->roomFlags, NULL, FLAG_SHOP_NEW_GOODS_BASE + shop))
        {
            newGoods = 1;
            set_flag(gGameVars->roomFlags, NULL, FLAG_SHOP_NEW_GOODS_BASE + shop, false);
        }
        else
        {
            newGoods = 0;
        }

        rateClass = 0;
        wearers = WEARERS_BOTH;
        rate = 0;

        /* selling: the list is filled from the bag */
        if (buying == 0)
        {
            entries = new (HEAP_EWRAM, "SLSI", true) u8[SELL_LIST_SIZE];
            basePrices = new (HEAP_EWRAM, "SLSP", true) u16[SELL_LIST_SIZE];
            prices = new (HEAP_EWRAM, "SLSC", true) u16[SELL_LIST_SIZE];
            sell_list_fill();
            sell_rate_update();
        }
        else
        {
            s32 j;
            s32 stop = -1;

            last = stop;
            const s16 *goods[4] = { gCastleItemShopGoods, gCastleGearShopGoods, gFungitownItemShopGoods,
                                    gFungitownGearShopGoods };

            /* the last flag set decides where the stock list stops */
            for (k = 5; k > 0; k--)
            {
                if (test_flag(gGameVars->roomFlags, NULL, FLAG_SHOP_TIER_BASE + k))
                {
                    if (k == 5)
                        stop = -100;
                    else
                        stop = -(k + 1);

                    break;
                }
            }

            /* count the entries of the stock: items, and for gear the pants and badges */
            for (j = 0; goods[shop][j] != stop;)
            {
                if (goods[shop][j] > -1)
                {
                    count++;

                    /* a gear shop counts pants and badges apart */
                    if (shop & 1)
                    {
                        if (goods[shop][j] >> 7 == GOODS_BADGE)
                            badgeCount++;
                        else
                            pantsCount++;
                    }
                }
                else
                {
                    last = goods[shop][j];
                }

                j++;
                if (goods[shop][j] < stop)
                    break;
            }

            /* the gear shop: badges and pants each get their own list */
            if (shop & 1)
            {
                s32 badgeSlot = 0;
                s32 pantsSlot = 0;
                s32 isNew = 0;

                /* room for the badges and the pants, with their prices */
                badges = new (HEAP_EWRAM, "SLBB", true) u8[count];
                pants = new (HEAP_EWRAM, "SLWB", true) u8[count];
                badgePrices = new (HEAP_EWRAM, "SLBC", true) u16[count];
                pantsPrices = new (HEAP_EWRAM, "SLWC", true) u16[count];

                /* the entries after a marker are new when the shop has new goods */
                for (j = 0; goods[shop][j] != stop; j++)
                {
                    if (goods[shop][j] > -1)
                    {
                        if (goods[shop][j] >> 7 == GOODS_BADGE)
                        {
                            badges[badgeSlot] = goods[shop][j] & GOODS_ROW_MASK;
                            badgePrices[badgeSlot] =
                                get_price(gBadgeTable[badges[badgeSlot]].price,
                                          gBadgeTable[badges[badgeSlot]].rateClass, WEARERS_BOTH, 0);

                            if (isNew)
                                badges[badgeSlot] |= SHOP_ENTRY_NEW;

                            badgeSlot++;
                        }
                        else
                        {
                            pants[pantsSlot] = goods[shop][j] & GOODS_ROW_MASK;
                            pantsPrices[pantsSlot] = get_price(gPantsTable[pants[pantsSlot]].price,
                                                               gPantsTable[pants[pantsSlot]].rateClass,
                                                               gPantsTable[pants[pantsSlot]].wearers, 0);

                            if (isNew)
                                pants[pantsSlot] |= SHOP_ENTRY_NEW;

                            pantsSlot++;
                        }
                    }
                    else
                    {
                        if (goods[shop][j] < stop)
                            break;
                        if (stop != -1 && goods[shop][j] == last && newGoods)
                            isNew = 1;
                    }
                }
            }
            else
            {
                s32 n = 0;
                s32 isNew = 0;

                entries = new (HEAP_EWRAM, "SLIB", true) u8[count];
                prices = new (HEAP_EWRAM, "SLIC", true) u16[count];

                /* items: each price is computed by get_price */
                for (j = 0; goods[shop][j] != stop; j++)
                {
                    if (goods[shop][j] > -1)
                    {
                        entries[n] = goods[shop][j] & GOODS_ROW_MASK;
                        prices[n] = get_price(gItemTable[entries[n]].price, gItemTable[entries[n]].rateClass,
                                              WEARERS_BOTH, 0);
                        if (isNew)
                            entries[n] |= SHOP_ENTRY_NEW;

                        n++;
                    }
                    else
                    {
                        if (goods[shop][j] < stop)
                            break;
                        if (stop != -1 && goods[shop][j] == last && newGoods)
                            isNew = 1;
                    }
                }

                /* the rate of the entry under the cursor */
                rate =
                    get_price(0, gItemTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].rateClass,
                              WEARERS_BOTH, 0);
            }
        }

        /* the bro list starts at the first bro */
        broPick = 0;
        textMap = new (HEAP_EWRAM, "SMSB", true) u16[BG_MAP_SIZE / sizeof(u16)];
        dma_copy_or_queue(textMap, BG_MAP(26), BG_MAP_SIZE, 32, DMA_EVERY_VBLANK);
        state = SHOP_LOAD_SPRITES;
        break;
    }

    case SHOP_LOAD_SPRITES:
        gUnpackTask = NULL;
        gSys.palMask = 0;

        /* the common sprites, then the ones for the language, come into RAM */
        packed = menu_gfx_get(MENU_GFX_SPRITES, NULL);
        gfxSize = read_packed_length(packed);
        unpacked = heap_alloc_block(HEAP_EWRAM, gfxSize, "WORK");
        gRamDecompressRoutine(packed, unpacked);
        packed = menu_gfx_get(gSys.lang + MENU_GFX_SPRITES_LANG, NULL);
        unpack_to(packed, unpacked + 160 * TILE_SIZE_4BPP, 0);

        state = SHOP_COPY_SPRITES;
        break;

    case SHOP_COPY_SPRITES:
        CpuCopy32(unpacked, OBJ_TILES(32), gfxSize);
        heap_free(unpacked);
        state = SHOP_INIT_SPRITES;
        break;

    case SHOP_INIT_SPRITES:
        sprites_init(gfxSize + 32 * TILE_SIZE_4BPP, 0, 0, 0);
        state = SHOP_MAKE_SPRITES;
        break;

    case SHOP_MAKE_SPRITES:
        make_sprites();
        state = SHOP_INIT_TEXTS;
        break;

    /* the text engine and its tiles, then the texts */
    case SHOP_INIT_TEXTS:
        script = new (HEAP_IWRAM, "TMEV", false) MenuScript(7, "TMEV");
        script->parent = this;
        gMemFill(0, BG_TILES(2, 0), BG_CHAR_SIZE);
        textHeap = script->init_text(0, 15, VRAM + 2 * BG_CHAR_SIZE, 600 * TILE_SIZE_4BPP, textMap, 0,
                                     896 * TILE_SIZE_4BPP, 15, 1);
        redraw = SHOP_TEXTS_ALLOC;
        texts_step();

        state = SHOP_LOAD_TILES;
        break;

    case SHOP_LOAD_TILES:
        vramEnd = 0;
        packed = menu_gfx_get(MENU_GFX_SHOP_BG, NULL);
        mapSize = read_packed_length(packed);
        unpacked = heap_alloc_block(HEAP_EWRAM, mapSize, "WORK");
        gRamDecompressRoutine(packed, unpacked);

        state = SHOP_COPY_TILES;
        break;

    case SHOP_COPY_TILES:
        CpuCopy32(unpacked, BG_VRAM + vramEnd, mapSize);
        heap_free(unpacked);
        vramEnd += mapSize;
        if (MOD(vramEnd, BG_MAP_SIZE) != 0)
            vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;

        state = SHOP_LOAD_MAPS;
        break;

    case SHOP_LOAD_MAPS:
    {
        u8 ids[9] = { MENU_GFX_SHOP_MAPS + SHOP_MAP_BACKGROUND, MENU_GFX_SHOP_MAPS + SHOP_MAP_BUY_ITEMS,
                      MENU_GFX_SHOP_MAPS + SHOP_MAP_GEAR,       MENU_GFX_SHOP_MAPS + SHOP_MAP_GEAR_LIST,
                      MENU_GFX_SHOP_MAPS + SHOP_MAP_LIST_STATS, MENU_GFX_SHOP_MAPS + SHOP_MAP_LIST_STATS + 1,
                      MENU_GFX_SHOP_MAPS + SHOP_MAP_STATS,      MENU_GFX_SHOP_MAPS + SHOP_MAP_STATS + 1,
                      MENU_GFX_SHOP_MAPS + SHOP_MAP_SELL };

        /* the nine maps of the shop, one after another in VRAM */
        for (s32 i = 0; i < 9; i++)
        {
            packed = menu_gfx_get(ids[i], NULL);
            maps[i] = vramEnd;
            gMemFill(0, BG_VRAM + vramEnd, BG_MAP_SIZE);
            mapSize = unpack_to(packed, BG_VRAM + vramEnd, 0);
            vramEnd += mapSize;
            if (MOD(vramEnd, BG_MAP_SIZE) != 0)
                vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;
        }

        state = SHOP_INIT_BGS;
        break;
    }

    case SHOP_INIT_BGS:
    {
        s32 len;

        /* the Game Boy Player has its own palettes */
        if (gSys.gbPlayer == 0)
            packed = menu_gfx_get(MENU_GFX_SHOP_PALETTES, &len);
        else
            packed = menu_gfx_get(MENU_GFX_SHOP_PALETTES_GBPLAYER, &len);

        CpuCopy32(packed, BG_PALETTE(0), len);
        gSys.bgPalDirty = ALL_PALETTES;

        /* the scrolls start at zero */
        REG_BUF_BG0VOFS = REG_BUF_BG1HOFS = 0;
        REG_BUF_BG1VOFS = REG_BUF_BG2HOFS = 0;
        REG_BUF_BG2VOFS = REG_BUF_BG3HOFS = 0;
        REG_BUF_BG3VOFS = REG_BUF_BG3VOFS = 0;
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        REG_BUF_BG3CNT = BGCNT_SCREENBASE((maps[SHOP_MAP_BACKGROUND] >> 11) & 0x1F) | BGCNT_PRIORITY(2);

        /* the layers depend on the shop: selling, gear, or items */
        if (buying == 0)
        {
            REG_BUF_BG2CNT = BGCNT_SCREENBASE((maps[SHOP_MAP_SELL] >> 11) & 0x1F) | BGCNT_PRIORITY(2);
            dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        }
        else if (shop & 1)
        {
            REG_BUF_BG2CNT = BGCNT_SCREENBASE((maps[SHOP_MAP_GEAR] >> 11) & 0x1F) | BGCNT_PRIORITY(2);
            REG_BUF_BG1CNT = BGCNT_SCREENBASE((maps[SHOP_MAP_STATS] >> 11) & 0x1F) | BGCNT_PRIORITY(2);
            dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON |
                      DISPCNT_OBJ_ON;
        }
        else
        {
            REG_BUF_BG2CNT = BGCNT_SCREENBASE((maps[SHOP_MAP_BUY_ITEMS] >> 11) & 0x1F) | BGCNT_PRIORITY(2);
            dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        }

        REG_BUF_DISPCNT = dispcnt;
        state = SHOP_WAIT_UNPACK;
        break;
    }

    case SHOP_WAIT_UNPACK:
        if (gUnpackQueueCount != 0)
            break;

        /* the queued unpacking runs from now on */
        gUnpackTask = unpack_queue_run;
        redraw = SHOP_TEXTS_DRAW;
        state = SHOP_FADE_IN;
        break;

    case SHOP_FADE_IN:
        fade_in();
        state = SHOP_WAIT_FADE_IN;
        break;

    case SHOP_WAIT_FADE_IN:
        if (is_fading())
            break;

        /* the shop starts in its first state: selling, gear or items */
        if (buying == 0)
            state = SHOP_SELL;
        else if (shop & 1)
            state = SHOP_BUY_GEAR;
        else
            state = SHOP_BUY_ITEMS;

        break;

    case SHOP_SELL:
    {
        /* 1 means still busy; SHOP_LEAVE means close the shop */
        u8 result = sell_input();

        if (result == 1)
            break;
        if (result == SHOP_LEAVE)
            state = SHOP_FADE_OUT;

        break;
    }

    case SHOP_BUY_ITEMS:
    {
        u8 result = 0;

        /* the hand flies the item to the bag; on arrival the item is counted */
        if (handState == HAND_FLIES)
        {
            if (!spline->step(&handX, &handY))
            {
                sprite_set_anim(hand, 6, -1, NULL, 0);
                sprite_turn_on(hand);
                hand->endMode = ANIM_VANISH;
                redraw = SHOP_TEXTS_DRAW;
                handState = HAND_ARRIVES;

                /* the first of its kind is set to the amount; others add to it */
                if (gParty->items[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK] == ITEM_NEVER_HAD)
                    gParty->items[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK] = amount;
                else
                    gParty->items[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK] += amount;

                /* the coins are paid */
                gParty->coins -= price * amount;
                pick &= ~SHOP_CHOSEN;
                amount = 1;
                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (handState == HAND_ARRIVES)
        {
            /* the hand has arrived: the cursor is back in the list */
            if (hand->animDone)
            {
                handState = HAND_IDLE;
                sprite_turn_on(cursor);
                cursor->x = 36;
                cursor->y = row * 11 + SHOP_LIST_Y;
            }
        }
        else
        {
            result = buy_input();
        }

        if (result == 1)
            break;
        if (result == SHOP_LEAVE)
            state = SHOP_FADE_OUT;

        break;
    }

    case SHOP_BUY_GEAR:
    {
        u8 result = 0;

        /* the hand flies the gear to the bro or to the bag */
        if (handState == HAND_FLIES)
        {
            if (!spline->step(&handX, &handY))
            {
                u8 counts[2] = { 46, 44 };
                u8 *owned[2];
                u8 *slots[2];
                s32 k;

                owned[0] = gParty->pantsCount;
                owned[1] = gParty->badgeCount;
                slots[0] = gParty->pantsOrder;
                slots[1] = gParty->badgeOrder;
                sprite_set_anim(hand, 6, -1, NULL, 0);
                sprite_turn_on(hand);

                /* the hand carries the gear to the bro, when a bro gets it */
                if (bro != NO_SHOP_BRO)
                {
                    hand->x = 20;
                    hand->y = 76;
                }
                else
                {
                    hand->x = 192;
                    hand->y = 44;
                }

                hand->endMode = ANIM_VANISH;
                redraw = SHOP_TEXTS_DRAW;
                redrawStep = 1;
                handState = HAND_ARRIVES;

                /* a new kind takes the first free slot of the bro's order; otherwise the count goes up */
                u8 *carried = owned[gearList & GEAR_INDEX_MASK] +
                              (entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK);
                if (*carried == ITEM_NEVER_HAD)
                {
                    *carried = 1;

                    for (k = 0; k < counts[gearList & GEAR_INDEX_MASK]; k++)
                    {
                        if (slots[gearList & GEAR_INDEX_MASK][k] == GEAR_NONE)
                        {
                            slots[gearList & GEAR_INDEX_MASK][k] =
                                entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK;
                            break;
                        }
                    }
                }
                else
                {
                    *carried += 1;
                }

                /* the coins are paid */
                gParty->coins -= prices[pick & SHOP_INDEX_MASK];

                /* the bro puts the gear on at once */
                if (bro != NO_SHOP_BRO)
                {
                    gear_equip(gearList & GEAR_INDEX_MASK,
                               entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK, bro, 0);
                    entries[pick & SHOP_INDEX_MASK] &= ~SHOP_ENTRY_NEW;
                }

                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (handState == HAND_ARRIVES)
        {
            /* the hand has arrived: the cursor is back in the list */
            if (hand->animDone)
            {
                broPick = 0;
                pick &= ~SHOP_CHOSEN;
                REG_BUF_BG1CNT =
                    BGCNT_SCREENBASE(maps[SHOP_MAP_LIST_STATS + statsBro] >> 11) | BGCNT_PRIORITY(2);
                handState = HAND_IDLE;

                sprite_turn_on(cursor);
                cursor->x = 36;
                cursor->y = row * 11 + GEAR_LIST_Y;
                redraw = SHOP_TEXTS_DRAW;
                redrawStep = 1;
            }
        }
        else
        {
            result = gear_input();
        }

        if (result == 1)
            break;
        if (result == SHOP_LEAVE)
            state = SHOP_FADE_OUT;

        break;
    }

    case SHOP_FADE_OUT:
        fade_out();
        state = SHOP_CLOSE;
        break;

    case SHOP_CLOSE:
        if (!is_fading())
        {
            /* the fade is over: the palette and the keys are given back */
            BG_PALETTE(0)[0] = 0;
            gSys.bgPalDirty = 1;
            gSys.keyMask = savedKeyMask;
            keySettings->delay = savedKeyDelay;
            keySettings->interval = savedKeyInterval;

            delete this;
            parent->resume(); /* BUG: read after the menu was freed */
        }

        break;
    }
}

/* ==========================================================================
 * Selling: the list of the bag's items
 * ========================================================================== */

/* The sell list. A asks how many to sell, then sells them; what has run out leaves the list. Returns
 * SHOP_LEAVE when B closes the shop or nothing is left to sell. */
u8 ShopMenu::sell_input()
{
    /* an amount is chosen: A sells it, B gives it up */
    if (pick & SHOP_CHOSEN)
    {
        if (keySettings->pressed & A_BUTTON)
        {
            s32 total;
            s32 list;

            total = count;
            list = 0;

            /* an item: one less in the bag; the entry leaves the list when none is left */
            if ((pick & SHOP_INDEX_MASK) < itemCount)
            {
                gParty->items[entries[pick & SHOP_INDEX_MASK]] -= amount;
                if (gParty->items[entries[pick & SHOP_INDEX_MASK]] == 0)
                    list = 1;
            }
            else if (itemCount <= (pick & SHOP_INDEX_MASK) &&
                     (pick & SHOP_INDEX_MASK) < itemCount + pantsCount && pantsCount != 0)
            {
                /* one pair of pants less in the bag */
                gParty->pantsCount[entries[pick & SHOP_INDEX_MASK]] -= amount;

                /* the entry leaves the list when none is left, or only the pants the bros wear */
                if (gParty->pantsCount[entries[pick & SHOP_INDEX_MASK]] == 0 ||
                    (gParty->pantsCount[entries[pick & SHOP_INDEX_MASK]] == 2 &&
                     gParty->bros[PARTY_MARIO].gear[WORN_PANTS] == entries[pick & SHOP_INDEX_MASK] &&
                     gParty->bros[PARTY_MARIO].gear[WORN_PANTS] ==
                         gParty->bros[PARTY_LUIGI].gear[WORN_PANTS]) ||
                    (gParty->pantsCount[entries[pick & SHOP_INDEX_MASK]] == 1 &&
                     (gParty->bros[PARTY_MARIO].gear[WORN_PANTS] == entries[pick & SHOP_INDEX_MASK] ||
                      gParty->bros[PARTY_LUIGI].gear[WORN_PANTS] == entries[pick & SHOP_INDEX_MASK])))
                    list = 2;
            }
            else if (itemCount + pantsCount <= (pick & SHOP_INDEX_MASK) && (pick & SHOP_INDEX_MASK) < count &&
                     badgeCount != 0)
            {
                /* one badge less; the same rule as for pants */
                gParty->badgeCount[entries[pick & SHOP_INDEX_MASK]] -= amount;

                if (gParty->badgeCount[entries[pick & SHOP_INDEX_MASK]] == 0 ||
                    (gParty->badgeCount[entries[pick & SHOP_INDEX_MASK]] == 2 &&
                     gParty->bros[PARTY_MARIO].gear[WORN_BADGE] == entries[pick & SHOP_INDEX_MASK] &&
                     gParty->bros[PARTY_MARIO].gear[WORN_BADGE] ==
                         gParty->bros[PARTY_LUIGI].gear[WORN_BADGE]) ||
                    (gParty->badgeCount[entries[pick & SHOP_INDEX_MASK]] == 1 &&
                     (gParty->bros[PARTY_MARIO].gear[WORN_BADGE] == entries[pick & SHOP_INDEX_MASK] ||
                      gParty->bros[PARTY_LUIGI].gear[WORN_BADGE] == entries[pick & SHOP_INDEX_MASK])))
                    list = 3;
            }

            /* the shop pays, but not above the coin limit */
            gParty->coins += price * amount;
            if (gParty->coins > MAX_COINS)
                gParty->coins = MAX_COINS;

            price = 0;
            play_sound(SE_ITEM_USED, -1);

            /* the sold entry leaves the list: the rows below move up one place */
            if (list != 0)
            {
                u16 *lists[3];

                lists[0] = &itemCount;
                lists[1] = &pantsCount;
                lists[2] = &badgeCount;

                for (s32 i = pick & SHOP_INDEX_MASK; i < count - 1; i++)
                {
                    entries[i] = entries[i + 1];
                    basePrices[i] = basePrices[i + 1];
                    prices[i] = prices[i + 1];
                }

                /* the last row is empty now */
                entries[count - 1] = GEAR_NONE;
                basePrices[count - 1] = -1;
                prices[count - 1] = -1;
                (*lists[list - 1])--;
                count--;
            }

            /* nothing is left to sell: the shop closes */
            if (count == 0)
            {
                sprite_turn_off(cursor);
                return SHOP_LEAVE;
            }

            /* the list went from seven rows to six: the cursor goes to the top */
            if (total == 7 && count == 6)
            {
                pick = 0;
                row = 0;
            }
            else
            {
                pick &= ~SHOP_CHOSEN;

                /* the cursor stays on the last row when the list got shorter */
                if (count - 1 < pick)
                {
                    pick = count - 1;
                    if (count - 1 <= 5 && pick < row)
                        row = pick;
                }
            }

            /* the amount goes back to one; the cursor is on its row */
            amount = 1;
            cursor->x = 36;
            cursor->y = row * 11 + SHOP_LIST_Y;
            redraw = SHOP_TEXTS_DRAW;
            redrawStep = 1;
        }

        if (keySettings->pressed & B_BUTTON)
        {
            /* B leaves the choice of the amount, or of what to do with the gear: back to the list. */
            pick &= ~SHOP_CHOSEN;
            amount = 1;
            cursor->x = 36;
            cursor->y = row * 11 + SHOP_LIST_Y;

            redraw = SHOP_TEXTS_DRAW;
            redrawStep = 1;
            play_sound(SE_MENU_BACK, -1);
            return 0;
        }

        /* Up and Down change the amount between 1 and amountMax. */
        if (keySettings->fired & DPAD_UP)
        {
            if (++amount > amountMax)
                amount = 1;
        }
        else if (keySettings->fired & DPAD_DOWN)
        {
            if (--amount == 0)
                amount = amountMax;
        }
        else
        {
            return 0;
        }

        play_sound(SE_MENU_MOVE, -1);
        return 0;
    }

    /* B leaves the shop */
    if (keySettings->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return SHOP_LEAVE;
    }

    /* A picks the entry to sell */
    if (keySettings->pressed & A_BUTTON)
    {
        /* the most that can be sold: what the bag has, without the worn gear */
        amount = 1;

        if (pick < itemCount)
        {
            amountMax = gParty->items[entries[pick]];
            price = prices[pick];
        }
        else if (itemCount <= pick && pick < itemCount + pantsCount && pantsCount != 0)
        {
            amountMax = gParty->pantsCount[entries[pick]];
            if (gParty->bros[PARTY_MARIO].gear[WORN_PANTS] == entries[pick])
                amountMax--;
            if (gParty->bros[PARTY_LUIGI].gear[WORN_PANTS] == entries[pick])
                amountMax--;

            price = prices[pick];
        }
        else if (itemCount + pantsCount <= pick && pick < count && badgeCount != 0)
        {
            amountMax = gParty->badgeCount[entries[pick]];
            if (gParty->bros[PARTY_MARIO].gear[WORN_BADGE] == entries[pick])
                amountMax--;
            if (gParty->bros[PARTY_LUIGI].gear[WORN_BADGE] == entries[pick])
                amountMax--;

            price = prices[pick];
        }

        /* the cursor goes to the amount box */
        pick |= SHOP_CHOSEN;
        cursor->x = 164;
        cursor->y = 114;

        greeting = 0;
        redraw = SHOP_TEXTS_DRAW;
        redrawStep = 1;
        play_sound(SE_MENU_CONFIRM, -1);
        return 0;
    }

    if (keySettings->fired & DPAD_UP)
    {
        /* The cursor moves in the list, which wraps around; a list longer than the screen scrolls when the
         * cursor is on its first or last row. */
        if (pick == 0)
            pick = count - 1;
        else
            pick--;

        if (count <= SHOP_ROWS && pick == count - 1)
            row = count - 1;
        else if (row != 0)
            row--;
    }
    else if (keySettings->fired & DPAD_DOWN)
    {
        if (pick == count - 1)
            pick = 0;
        else
            pick++;

        if (count <= SHOP_ROWS && pick == 0)
            row = 0;
        else if (row != SHOP_ROWS - 1)
            row++;
    }
    else
    {
        return 0;
    }

    cursor->y = row * 11 + SHOP_LIST_Y;
    play_sound(SE_MENU_MOVE, -1);
    sell_rate_update();
    redraw = SHOP_TEXTS_DRAW;
    redrawStep = 1;
    return 0;
}

/* ==========================================================================
 * Buying items from the list
 * ========================================================================== */

/* The list of an item shop. A asks how many to buy (99 of a kind at most), then the hand carries them to the
 * bag. */
u8 ShopMenu::buy_input()
{
    /* an amount is chosen: A starts the hand, B or the arrows change it */
    if (pick & SHOP_CHOSEN)
    {
        if (keySettings->pressed & A_BUTTON)
        {
            /* A: the hand takes the item to the bag */
            handState = HAND_FLIES;
            handPath[0][0] = 28;
            handPath[0][1] = row * 11 + (SHOP_LIST_Y - 4);
            handPath[2][0] = 192;
            handPath[2][1] = 44;
            handPath[1][0] = 192;
            handPath[1][1] = row * 11 + (SHOP_LIST_Y - 4);

            /* The hand flies in a curve; it starts at the row of the entry. */
            spline->start(handPath, 3, 0xA00);
            handX = 28 * ONE_PIXEL;
            handY = (row * 11 + (SHOP_LIST_Y - 4)) * ONE_PIXEL;
            play_sound(SE_MENU_CONFIRM, -1);
            sprite_turn_off(cursor);
        }

        if (keySettings->pressed & B_BUTTON)
        {
            /* B leaves the choice of the amount, or of what to do with the gear: back to the list. */
            pick &= ~SHOP_CHOSEN;
            amount = 1;
            cursor->x = 36;
            cursor->y = row * 11 + SHOP_LIST_Y;

            redraw = SHOP_TEXTS_DRAW;
            redrawStep = 1;
            play_sound(SE_MENU_BACK, -1);
            return 0;
        }

        /* Up and Down change the amount between 1 and amountMax. */
        if (keySettings->fired & DPAD_UP)
        {
            if (++amount > amountMax)
                amount = 1;
        }
        else if (keySettings->fired & DPAD_DOWN)
        {
            if (--amount == 0)
                amount = amountMax;
        }
        else
        {
            return 0;
        }

        play_sound(SE_MENU_MOVE, -1);
        return 0;
    }

    /* B leaves the shop */
    if (keySettings->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return SHOP_LEAVE;
    }

    /* A picks an item to buy */
    if (keySettings->pressed & A_BUTTON)
    {
        /* the most that the coins pay for, and what the bag can hold */
        u16 price = prices[pick];
        u16 most = DIV(gParty->coins, price);

        /* the bag is not full and the coins are enough */
        if (gParty->items[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK] != MAX_ITEMS &&
            price <= gParty->coins)
        {
            amount = 1;
            if (most > MAX_ITEMS)
                most = MAX_ITEMS;

            /* an item already in the bag counts toward the limit */
            if (gParty->items[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK] != ITEM_NEVER_HAD)
            {
                u8 owned;

                owned = gParty->items[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK];
                if (owned + most > MAX_ITEMS)
                    most = MAX_ITEMS - owned;
            }

            amountMax = most;
            this->price = price;
            pick |= SHOP_CHOSEN;
            cursor->x = 164;
            cursor->y = 114;

            greeting = 0;
            redraw = SHOP_TEXTS_DRAW;
            redrawStep = 1;
            play_sound(SE_MENU_CONFIRM, -1);
            return 0;
        }
        else
        {
            play_sound(SE_BUZZER, -1);
            return 0;
        }
    }

    if (keySettings->fired & DPAD_UP)
    {
        /* The cursor moves in the list, which wraps around; a list longer than the screen scrolls when the
         * cursor is on its first or last row. */
        if (pick == 0)
            pick = count - 1;
        else
            pick--;

        if (count <= SHOP_ROWS && pick == count - 1)
            row = count - 1;
        else if (row != 0)
            row--;

        cursor->y = row * 11 + SHOP_LIST_Y;
        rate = get_price(0, gItemTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].rateClass,
                         WEARERS_BOTH, 0);
        redraw = SHOP_TEXTS_DRAW;
        redrawStep = 1;
        play_sound(SE_MENU_MOVE, -1);
    }
    else if (keySettings->fired & DPAD_DOWN)
    {
        if (pick == count - 1)
            pick = 0;
        else
            pick++;

        if (count <= SHOP_ROWS && pick == 0)
            row = 0;
        else if (row != SHOP_ROWS - 1)
            row++;

        cursor->y = row * 11 + SHOP_LIST_Y;
        rate = get_price(0, gItemTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].rateClass,
                         WEARERS_BOTH, 0);
        redraw = SHOP_TEXTS_DRAW;
        redrawStep = 1;
        play_sound(SE_MENU_MOVE, -1);
    }

    return 0;
}

/* ==========================================================================
 * Buying gear: kind, list, the bro who wears it
 * ========================================================================== */

/* The gear shop: first the kind of gear, then the list, then whether to buy it and who puts it on (or
 * nobody). The hand carries it there. L and R show the stats of the other bro. */
u8 ShopMenu::gear_input()
{
    Room *room = (Room *)parent;
    u8 *carried[2];

    /* the counts of pants and badges in the bag */
    carried[0] = gParty->pantsCount;
    carried[1] = gParty->badgeCount;

    /* the list of one kind of gear is open */
    if (gearList & GEAR_LIST_OPEN)
    {
        /* a bro is chosen: A buys the gear for him, B gives it up */
        if (broPick & SHOP_CHOSEN)
        {
            /* A: the bro who gets the gear is worked out first */
            if (keySettings->pressed & A_BUTTON)
            {
                if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
                {
                    /* the bros are apart: the leader gets the gear, or nobody */
                    if (!room->together && !room->switching)
                    {
                        if (!(broPick & SHOP_INDEX_MASK))
                            this->bro = room->leader;
                        else
                            this->bro = NO_SHOP_BRO;
                    }
                    else if ((broPick & SHOP_INDEX_MASK) == 2)
                    {
                        this->bro = NO_SHOP_BRO;
                    }
                    else
                    {
                        this->bro = broPick & SHOP_INDEX_MASK;
                    }
                }
                else if (!room->together && !room->switching)
                {
                    if (!(broPick & SHOP_INDEX_MASK))
                        this->bro = room->leader;
                    else
                        this->bro = NO_SHOP_BRO;
                }
                else
                {
                    u8 bro = broPick & SHOP_INDEX_MASK;

                    /* pants: the bro must be one who can wear them */
                    if (bro !=
                        (gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers + 1) >> 1)
                    {
                        if (gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers == 3)
                            this->bro = bro;
                        else
                            this->bro =
                                gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers - 1;
                    }
                    else
                    {
                        this->bro = NO_SHOP_BRO;
                    }
                }

                /* the hand flies the gear to the bro, or to the bag */
                handState = HAND_FLIES;
                handPath[0][0] = 28;
                handPath[0][1] = row * 11 + (GEAR_LIST_Y - 4);

                /* gear for a bro: the hand goes to the bro's side; else to the bag */
                if (this->bro != NO_SHOP_BRO)
                {
                    handPath[2][0] = 16;
                    handPath[2][1] = 72;
                    handPath[1][0] = 0;
                    handPath[1][1] = DIV(handPath[0][1] + handPath[2][1], 2);
                    play_sound(SE_MENU_CONFIRM, -1);
                }
                else
                {
                    handPath[2][0] = 192;
                    handPath[2][1] = 44;
                    handPath[1][0] = 192;
                    handPath[1][1] = row * 11 + (GEAR_LIST_Y - 4);
                    play_sound(SE_MENU_BACK, -1);
                }

                /* The hand flies in a curve; it starts at the row of the entry. */
                spline->start(handPath, 3, 0xA00);
                handX = 28 * ONE_PIXEL;
                handY = (row * 11 + (GEAR_LIST_Y - 4)) * ONE_PIXEL;
                sprite_turn_off(cursor);
            }
            else if (keySettings->pressed & B_BUTTON)
            {
                this->bro = NO_SHOP_BRO;
                handState = HAND_FLIES;
                handPath[0][0] = 28;
                handPath[0][1] = row * 11 + (GEAR_LIST_Y - 4);
                handPath[2][0] = 192;
                handPath[2][1] = 44;
                handPath[1][0] = 192;
                handPath[1][1] = row * 11 + (GEAR_LIST_Y - 4);

                /* The hand flies in a curve; it starts at the row of the entry. */
                spline->start(handPath, 3, 0xA00);
                handX = 28 * ONE_PIXEL;
                handY = (row * 11 + (GEAR_LIST_Y - 4)) * ONE_PIXEL;
                sprite_turn_off(cursor);
                play_sound(SE_MENU_BACK, -1);
            }
            else if (keySettings->pressed & DPAD_LEFT)
            {
                /* left: the cursor moves to the bro on the left */
                if (broPick & SHOP_INDEX_MASK)
                {
                    broPick--;
                    cursor->x = (broPick & SHOP_INDEX_MASK) * 62 + 24;
                }

                play_sound(SE_MENU_MOVE, -1);
            }
            else if (keySettings->pressed & DPAD_RIGHT)
            {
                /* right: the cursor moves to the next bro who can take it */
                if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
                {
                    if (!room->together && !room->switching)
                    {
                        if ((broPick & SHOP_INDEX_MASK) != 1)
                        {
                            broPick++;
                            cursor->x = (broPick & SHOP_INDEX_MASK) * 62 + 24;
                        }
                    }
                    else if ((broPick & SHOP_INDEX_MASK) != 2)
                    {
                        broPick++;
                        cursor->x = (broPick & SHOP_INDEX_MASK) * 62 + 24;
                    }
                }
                else if (!room->together && !room->switching &&
                         (gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers >>
                          room->leader) &
                             1)
                {
                    if ((broPick & SHOP_INDEX_MASK) != 1)
                    {
                        broPick++;
                        cursor->x = (broPick & SHOP_INDEX_MASK) * 62 + 24;
                    }
                }
                else if ((broPick & SHOP_INDEX_MASK) !=
                         (gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers + 1) >> 1)
                {
                    broPick++;
                    cursor->x = (broPick & SHOP_INDEX_MASK) * 62 + 24;
                }

                play_sound(SE_MENU_MOVE, -1);
            }
        }
        else if (pick & SHOP_CHOSEN)
        {
            /* an entry is chosen: B lets go of it, A picks the bro who wears it */
            KeyRecord *input = keySettings;

            if (input->pressed & B_BUTTON)
            {
                pick &= ~SHOP_CHOSEN;
                REG_BUF_BG1CNT =
                    BGCNT_SCREENBASE(maps[SHOP_MAP_LIST_STATS + statsBro] >> 11) | BGCNT_PRIORITY(2);
                cursor->x = 36;
                cursor->y = row * 11 + GEAR_LIST_Y;

                redraw = SHOP_TEXTS_DRAW;
                redrawStep = 1;
                play_sound(SE_MENU_BACK, -1);
            }
            else if (input->pressed & A_BUTTON)
            {
                if (broPick != 0)
                {
                    pick &= ~SHOP_CHOSEN;
                    REG_BUF_BG1CNT =
                        BGCNT_SCREENBASE(maps[SHOP_MAP_LIST_STATS + statsBro] >> 11) | BGCNT_PRIORITY(2);
                    cursor->x = 36;
                    cursor->y = row * 11 + GEAR_LIST_Y;

                    redraw = SHOP_TEXTS_DRAW;
                    redrawStep = 1;
                    play_sound(SE_MENU_BACK, -1);
                }
                else
                {
                    /* the leader cannot wear these pants: nobody gets them */
                    if (!room->together && !room->switching && !(gearList & GEAR_INDEX_MASK) &&
                        ((gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers >>
                          room->leader) &
                         1) == 0)
                    {
                        this->bro = NO_SHOP_BRO;
                        handState = HAND_FLIES;
                        handPath[0][0] = 28;
                        handPath[0][1] = row * 11 + (GEAR_LIST_Y - 4);
                        handPath[2][0] = 192;
                        handPath[2][1] = 44;
                        handPath[1][0] = 192;
                        handPath[1][1] = row * 11 + (GEAR_LIST_Y - 4);

                        /* The hand flies in a curve; it starts at the row of the entry. */
                        spline->start(handPath, 3, 0xA00);
                        handX = 28 * ONE_PIXEL;
                        handY = (row * 11 + (GEAR_LIST_Y - 4)) * ONE_PIXEL;
                        sprite_turn_off(cursor);
                    }
                    else
                    {
                        broPick = SHOP_CHOSEN;
                        cursor->x = 24;
                        redraw = SHOP_TEXTS_DRAW;
                        redrawStep = 1;
                    }

                    play_sound(SE_MENU_CONFIRM, -1);
                }
            }
            else if (input->fired & DPAD_LEFT)
            {
                if (broPick == 1)
                {
                    broPick = 0;
                    cursor->x = 24;
                }

                play_sound(SE_MENU_MOVE, -1);
            }
            else if (input->fired & DPAD_RIGHT)
            {
                if (broPick == 0)
                {
                    broPick = 1;
                    cursor->x = 86;
                }

                play_sound(SE_MENU_MOVE, -1);
            }
        }
        else
        {
            /* the list of entries: B closes it, A chooses the entry */
            KeyRecord *input;

            if (keySettings->pressed & B_BUTTON)
            {
                gearList &= ~GEAR_LIST_OPEN;
                cursor->x = 36;
                cursor->y = gearList * 24 + 43;

                REG_BUF_BG2CNT = BGCNT_SCREENBASE(maps[SHOP_MAP_GEAR] >> 11) | BGCNT_PRIORITY(2);
                REG_BUF_BG1CNT = BGCNT_SCREENBASE(maps[SHOP_MAP_STATS + statsBro] >> 11) | BGCNT_PRIORITY(2);
                redraw = SHOP_TEXTS_DRAW;
                redrawStep = 1;
                greeting = 1;
                play_sound(SE_MENU_BACK, -1);
            }

            input = keySettings;
            if (input->pressed & A_BUTTON)
            {
                /* A: not when the bag is full of it, or the coins are short */
                if (carried[gearList & GEAR_INDEX_MASK][entries[pick] & SHOP_ENTRY_ID_MASK] != 9 &&
                    prices[pick] <= gParty->coins)
                {
                    broPick = 0;
                    pick |= SHOP_CHOSEN;
                    cursor->x = broPick * 62 + 24;
                    cursor->y = 126;

                    REG_BUF_BG1CNT =
                        BGCNT_SCREENBASE(maps[SHOP_MAP_STATS + statsBro] >> 11) | BGCNT_PRIORITY(2);
                    redraw = SHOP_TEXTS_DRAW;
                    redrawStep = 1;
                    play_sound(SE_MENU_CONFIRM, -1);
                }
                else
                {
                    play_sound(SE_BUZZER, -1);
                }
            }
            else
            {
                if (input->fired & DPAD_UP)
                {
                    /* The cursor moves in the list, which wraps around; a list longer than the screen scrolls
                     * when the cursor is on its first or last row. */
                    if (pick == 0)
                        pick = count - 1;
                    else
                        pick--;

                    if (count <= SHOP_ROWS && pick == count - 1)
                        row = count - 1;
                    else if (row != 0)
                        row--;

                    cursor->y = row * 11 + GEAR_LIST_Y;
                    play_sound(SE_MENU_MOVE, -1);

                    /* the rate and who wears it depend on the kind of gear */
                    if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
                    {
                        this->wearers = WEARERS_BOTH;
                        rateClass =
                            gBadgeTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].rateClass;
                    }
                    else
                    {
                        this->wearers =
                            gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers;
                        rateClass =
                            gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].rateClass;
                    }

                    /* the price of the entry under the cursor, with the discount */
                    rate = get_price(0, rateClass, this->wearers, 0);
                    redraw = SHOP_TEXTS_DRAW;
                    redrawStep = 1;
                }
                else if (input->fired & DPAD_DOWN)
                {
                    if (pick == count - 1)
                        pick = 0;
                    else
                        pick++;

                    if (count <= SHOP_ROWS && pick == 0)
                        row = 0;
                    else if (row != SHOP_ROWS - 1)
                        row++;

                    cursor->y = row * 11 + GEAR_LIST_Y;
                    play_sound(SE_MENU_MOVE, -1);

                    if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
                    {
                        this->wearers = WEARERS_BOTH;
                        rateClass =
                            gBadgeTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].rateClass;
                    }
                    else
                    {
                        this->wearers =
                            gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers;
                        rateClass =
                            gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].rateClass;
                    }

                    rate = get_price(0, rateClass, this->wearers, 0);
                    redraw = SHOP_TEXTS_DRAW;
                    redrawStep = 1;
                }
            }
        }
    }
    else
    {
        /* the kinds of gear: B leaves the shop, A opens the list of the kind under the cursor */
        KeyRecord *input = keySettings;

        if (input->pressed & B_BUTTON)
        {
            play_sound(SE_MENU_BACK, -1);
            return SHOP_LEAVE;
        }

        if (input->pressed & A_BUTTON)
        {
            /* the list shows the badges or the pants, as chosen */
            count = gearList != 0 ? badgeCount : pantsCount;
            entries = gearList != 0 ? badges : pants;
            prices = gearList != 0 ? badgePrices : pantsPrices;
            pick = 0;
            row = 0;
            gearList |= GEAR_LIST_OPEN;

            cursor->x = 36;
            cursor->y = row * 11 + GEAR_LIST_Y;
            REG_BUF_BG2CNT = BGCNT_SCREENBASE(maps[SHOP_MAP_GEAR_LIST] >> 11) | BGCNT_PRIORITY(2);
            REG_BUF_BG1CNT = BGCNT_SCREENBASE(maps[SHOP_MAP_LIST_STATS + statsBro] >> 11) | BGCNT_PRIORITY(2);

            if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
            {
                this->wearers = WEARERS_BOTH;
                rateClass = gBadgeTable[entries[pick & SHOP_INDEX_MASK]].rateClass;
            }
            else
            {
                this->wearers = gPantsTable[entries[pick & SHOP_INDEX_MASK]].wearers;
                rateClass = gPantsTable[entries[pick & SHOP_INDEX_MASK]].rateClass;
            }

            rate = get_price(0, rateClass, this->wearers, 0);
            greeting = 0;
            redraw = SHOP_TEXTS_DRAW;
            redrawStep = 1;
            play_sound(SE_MENU_CONFIRM, -1);
        }
        else if (input->fired & DPAD_UP)
        {
            if (gearList == GEAR_BADGES)
            {
                gearList = GEAR_PANTS;
                cursor->y = GEAR_PANTS * 24 + 43;
                redraw = SHOP_TEXTS_DRAW;
                redrawStep = 1;
            }

            play_sound(SE_MENU_MOVE, -1);
        }
        else if (input->fired & DPAD_DOWN)
        {
            if (gearList == GEAR_PANTS)
            {
                gearList = GEAR_BADGES;
                cursor->y = GEAR_BADGES * 24 + 43;
                redraw = SHOP_TEXTS_DRAW;
                redrawStep = 1;
            }

            play_sound(SE_MENU_MOVE, -1);
        }
    }

    /* L and R show the stats of the other bro */
    if (!(pick & SHOP_CHOSEN) && (keySettings->pressed & (R_BUTTON | L_BUTTON)))
    {
        statsBro ^= 1;
        REG_BUF_BG1CNT =
            BGCNT_SCREENBASE(maps[SHOP_MAP_STATS + statsBro - (gearList >> 7) * 2] >> 11) | BGCNT_PRIORITY(2);
        redraw = SHOP_TEXTS_DRAW;
        redrawStep = 1;
    }

    return 0;
}

/* Creates the cursor and the hand. */
void ShopMenu::make_sprites()
{
    cursor = sprite_new(5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(cursor, 0, -1, NULL, 0);
    sprite_turn_on(cursor);

    /* the cursor is put on the row of the list it is in */
    if (buying == 0 || ((shop & 1) == 0))
    {
        cursor->x = 36;
        cursor->y = pick * 11 + SHOP_LIST_Y;
    }
    else
    {
        cursor->x = 36;
        cursor->y = gearList * 24 + 43;
    }

    cursor->prio0 = 0;
    cursor->prio1 = 0;
    cursor->prio2 = 0;
    cursor->prio3 = 0;
    cursor->depth = MENU_SPRITE_DEPTH;
    cursor->affineSlot = 0;
    cursor->callAlways = 0;
    cursor->unpackNow = 0;

    /* the hand is a sprite of its own, at a fixed place */
    hand = sprite_new(5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(hand, 6, -1, NULL, 0);
    hand->x = 192;
    hand->y = 44;
    hand->depth = MENU_SPRITE_DEPTH;

    hand->prio0 = 0;
    hand->prio1 = 0;
    hand->prio2 = 0;
    hand->prio3 = 0;
    hand->affineSlot = 0;
    hand->callAlways = 0;
    hand->unpackNow = 0;
    hand->endMode = ANIM_VANISH;

    /* the new sprites take one animation step, then are drawn and sorted at once */
    sprites_step_anims();
    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
}

/* ==========================================================================
 * Drawing the numbers, icons and the hand
 * ========================================================================== */

/* Draws the numbers and icons of the menu: the flying hand, the price with the discount, the list, the coins,
 * what the bros already have, the amount and the stats of a bro. Returns the next free OAM entry. */
u16 *ShopMenu::draw(u16 *oam)
{
    u16 rowTile;
    s32 listRow;

    /* the flying hand: the sprite of what it carries */
    if (handState == HAND_FLIES)
    {
        u16 tile;

        /* the hand carries a badge, pants, or an item, by the shop */
        if (buying != 0)
        {
            if (shop & 1)
            {
                if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
                    tile = TILE_BADGE;
                else
                    tile = TILE_PANTS +
                           gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers;
            }
            else
            {
                tile = TILE_SHOP_ITEMS +
                       gItemTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].shopIcon;
            }
        }

        oam = draw_sprite(oam, handX >> 8, handY >> 8, 0, OAM_SHAPE_SQUARE, 0, tile, 2, 2, 0, 0);
    }

    /* the price panel: the number and the plus or minus sign */
    if (buying == 0 || ((shop & 1) == 0) || (gearList & GEAR_LIST_OPEN))
    {
        oam = draw_sprite(oam, 165, 13, 0, OAM_SHAPE_WIDE, 1, 324, 1, 0, 0, 0);

        /* selling: the price paid, the rate, and the bros who wear the item */
        if (buying == 0)
        {
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                      DIV(basePrices[pick & SHOP_INDEX_MASK], 4), oam, 168, 8, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, rate, oam, 191, 5, 3, 6, 6);
            oam = draw_sprite(oam, 200, 16, 0, OAM_SHAPE_WIDE, 0, TILE_PLUS, 2, 1, 0, 0);
            oam = draw_sprite(oam, 210, 12, 0, OAM_SHAPE_SQUARE, 0, TILE_PERCENT, 2, 1, 0, 0);
            s32 j;

            for (j = 0; j < 2; j++)
            {
                if (wearers & (1 << j))
                {
                    oam = draw_sprite(oam, 217 + j * 3, 8 + j * 8, 0, OAM_SHAPE_WIDE, 0, TILE_WEARER + j * 2,
                                      2, 2, 0, 0);
                }
            }
        }
        else
        {
            /* buying gear: the price of the badge or pants; buying items: the price of the item */
            if (shop & 1)
            {
                oam = draw_number_sprites(
                    NUMBER_CENTERED | NUMBER_FONT_1,
                    gearList & GEAR_INDEX_MASK
                        ? gBadgeTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].price
                        : gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].price,
                    oam, 168, 8, 3, -1, -1);
            }
            else
            {
                oam = draw_number_sprites(
                    NUMBER_CENTERED | NUMBER_FONT_1,
                    gItemTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].price, oam, 168, 8, 3,
                    -1, -1);
            }

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, rate, oam, 191, 5, 3, 6, 6);
            oam = draw_sprite(oam, 200, 16, 0, OAM_SHAPE_WIDE, 0, TILE_MINUS, 2, 1, 0, 0);
            oam = draw_sprite(oam, 210, 12, 0, OAM_SHAPE_SQUARE, 0, TILE_PERCENT, 2, 1, 0, 0);
            s32 j;

            for (j = 0; j < 2; j++)
            {
                bool wears = (wearers >> j) & 1;

                if (wears)
                {
                    oam = draw_sprite(oam, 217 + j * 3, 8 + j * 8, 0, OAM_SHAPE_WIDE, 0, TILE_WEARER + j * 2,
                                      2, 2, 0, 0);
                }
            }
        }

        /* the row marker is drawn for the row the cursor is on */
        if (buying == 0 || ((shop & 1) == 0))
        {
            if (this->row <= 1)
            {
                oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_WIDE, 1, 632, 2, 0, 0, 0);
            }
            else if (this->row <= 3)
            {
                oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_TALL, 2, 636, 2, 0, 0, 0);
            }
            else
            {
                oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_TALL, 2, 644, 2, 0, 0, 0);
                oam = draw_sprite(oam, 160, 56, 0, OAM_SHAPE_SQUARE, 1, 652, 2, 0, 0, 0);
            }
        }
        else if (this->row == 0)
        {
            oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_WIDE, 1, 342, 2, 0, 0, 0);
        }
        else if (this->row <= 2)
        {
            oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_WIDE, 1, 632, 2, 0, 0, 0);
        }
        else if (this->row <= 4)
        {
            oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_TALL, 2, 636, 2, 0, 0, 0);
        }
        else
        {
            oam = draw_sprite(oam, 160, 24, 0, OAM_SHAPE_TALL, 2, 644, 2, 0, 0, 0);
            oam = draw_sprite(oam, 160, 56, 0, OAM_SHAPE_SQUARE, 1, 652, 2, 0, 0, 0);
        }
    }

    /* the frame behind the list */
    if (buying != 0)
    {
        if (shop & 1)
        {
            if (gearList & GEAR_LIST_OPEN)
            {
                oam = draw_sprite(oam, 8, 67, 0, OAM_SHAPE_TALL, 2,
                                  (gearList & GEAR_INDEX_MASK) * 8 + TILE_GEAR_LISTS, 2, 2, 0, 0);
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

    /* more than six entries: two arrows show that the list scrolls */
    if ((buying == 0 || ((shop & 1) == 0) || (gearList & GEAR_LIST_OPEN)) && this->count > 6)
    {
        for (s32 i = 0; i < 2; i++)
        {
            oam = draw_sprite(oam, 80, i * 72 + ((gearList & GEAR_LIST_OPEN) ? 0 : 16), 0, OAM_SHAPE_SQUARE,
                              0, TILE_LIST_ARROW, 0, 2, 0, i);
        }
    }

    if (buying == 0)
    {
        s32 idx;
        s32 row;
        u8 wornBy;

        /* The entry in the first row of the screen (the list wraps around) */
        idx = (pick & SHOP_INDEX_MASK) - this->row;
        if (idx < 0)
            idx = this->count + (pick & SHOP_INDEX_MASK) - this->row;

        for (row = 0; this->count <= 5 ? row < this->count : row <= 5;)
        {
            u32 item = entries[idx];
            s32 y;

            wornBy = 0;

            if (idx < itemCount)
            {
                rowTile = TILE_ITEMS + gItemTable[item].icon;
            }
            else if (itemCount <= idx && idx < itemCount + pantsCount && pantsCount != 0)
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
            else if (itemCount + pantsCount <= idx && idx < this->count && badgeCount != 0)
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

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, prices[idx], oam, 136, row * 11 + 20, 3,
                                      -1, -1);
            y = row * 11 + 24;
            oam = draw_sprite(oam, 28, y, 0, OAM_SHAPE_SQUARE, 0, rowTile, 2, 2, 0, 0);

            if (wornBy == 3)
            {
                idx++;
                row++;
                oam = draw_sprite(oam, 14, y, 0, OAM_SHAPE_SQUARE, 0, TILE_WORN_BY_MARIO, 2, 2, 0, 0);
                oam = draw_sprite(oam, 20, y, 0, OAM_SHAPE_SQUARE, 0, TILE_WORN_BY_LUIGI, 2, 2, 0, 0);
            }
            else
            {
                idx++;
                row++;
                if (wornBy != 0)
                    oam = draw_sprite(oam, 20, y, 0, OAM_SHAPE_SQUARE, 0, wornBy + TILE_WORN_BY_MARIO - 1, 2,
                                      2, 0, 0);
            }

            if (idx >= this->count)
                idx = 0;
        }
    }
    else if (shop & 1)
    {
        if (gearList & GEAR_LIST_OPEN)
        {
            s32 idx;
            u8 wornBy;

            /* The entry in the first row of the screen (the list wraps around) */
            idx = (pick & SHOP_INDEX_MASK) - this->row;
            if (idx < 0)
                idx = this->count + (pick & SHOP_INDEX_MASK) - this->row;

            for (listRow = 0; this->count <= 5 ? listRow < this->count : listRow <= 5; listRow++)
            {
                u32 item = entries[idx] & SHOP_ENTRY_ID_MASK;
                u16 price;
                u16 icon;

                wornBy = 0;

                if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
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

                    price = prices[idx];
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

                    price = prices[idx];
                    icon = TILE_PANTS + gPantsTable[item].wearers;
                }

                oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, price, oam, 136, listRow * 11 + 4, 3,
                                          -1, -1);
                oam = draw_sprite(oam, 28, listRow * 11 + 8, 0, OAM_SHAPE_SQUARE, 0, icon, 2, 2, 0, 0);

                /* Both bros wear it: two markers; one bro: one marker. */
                if (wornBy == 3)
                {
                    for (s32 i = 0; i < 2; i++)
                        oam = draw_sprite(oam, 14 + i * 6, listRow * 11 + 8, 0, OAM_SHAPE_SQUARE, 0,
                                          TILE_WORN_BY_MARIO + i, 2, 2, 0, 0);
                }
                else if (wornBy != 0)
                {
                    oam = draw_sprite(oam, 20, listRow * 11 + 8, 0, OAM_SHAPE_SQUARE, 0,
                                      wornBy + TILE_WORN_BY_MARIO - 1, 2, 2, 0, 0);
                }

                if (entries[idx] & SHOP_ENTRY_NEW)
                {
                    oam = draw_sprite(oam, 12, listRow * 11 + 8, 0, OAM_SHAPE_WIDE, 0, TILE_NEW, 2, 2, 0, 0);
                }

                idx++;
                if (idx >= this->count)
                    idx = 0;
            }
        }
    }
    else
    {
        s32 idx;
        s32 row;

        /* The entry in the first row of the screen (the list wraps around) */
        idx = (pick & SHOP_INDEX_MASK) - this->row;
        if (idx < 0)
            idx = this->count + (pick & SHOP_INDEX_MASK) - this->row;

        for (row = 0; this->count <= 5 ? row < this->count : row <= 5; row++)
        {
            u8 item = entries[idx] & SHOP_ENTRY_ID_MASK;
            s32 y;

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, prices[idx], oam, 136, row * 11 + 20, 3,
                                      -1, -1);
            y = row * 11 + 24;
            oam = draw_sprite(oam, 28, y, 0, OAM_SHAPE_SQUARE, 0, TILE_SHOP_ITEMS + gItemTable[item].shopIcon,
                              2, 2, 0, 0);

            if (entries[idx] & SHOP_ENTRY_NEW)
                oam = draw_sprite(oam, 12, y, 0, OAM_SHAPE_WIDE, 0, TILE_NEW, 2, 2, 0, 0);

            idx++;
            if (idx >= this->count)
                idx = 0;
        }
    }

    /* the coins, at the right */
    oam = draw_number_sprites(NUMBER_RIGHT, gParty->coins, oam, 192, 72, 4, -1, 7);

    /* the bag: the count the bros have of the entry */
    if (buying != 0)
    {
        if (shop & 1)
        {
            if (gearList & GEAR_LIST_OPEN)
            {
                u8 *carried[2];

                carried[0] = gParty->pantsCount;
                carried[1] = gParty->badgeCount;

                if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
                    oam = draw_sprite(oam, 192, 44, 0, OAM_SHAPE_SQUARE, 0, TILE_BADGE, 2, 2, 0, 0);
                else
                    oam = draw_sprite(
                        oam, 192, 44, 0, OAM_SHAPE_SQUARE, 0,
                        TILE_PANTS +
                            gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers,
                        2, 2, 0, 0);

                u8 *count = &carried[gearList & GEAR_INDEX_MASK]
                                    [entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK];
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
            oam = draw_sprite(oam, 192, 44, 0, OAM_SHAPE_SQUARE, 0,
                              TILE_SHOP_ITEMS +
                                  gItemTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].shopIcon,
                              2, 2, 0, 0);

            if (gParty->items[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK] == ITEM_NEVER_HAD)
            {
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, 0, oam, 192, 48, 2, -1, -1);
            }
            else
            {
                oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1,
                                          gParty->items[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK],
                                          oam, 192, 48, 2, -1, -1);
            }
        }
    }
    else
    {
        u16 tailTile;
        u32 carriedCount;
        u8 item = entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK;

        if ((pick & SHOP_INDEX_MASK) < itemCount)
        {
            tailTile = TILE_ITEMS + gItemTable[item].icon;
            carriedCount = gParty->items[item];
        }
        else if (itemCount <= (pick & SHOP_INDEX_MASK) && (pick & SHOP_INDEX_MASK) < itemCount + pantsCount &&
                 pantsCount != 0)
        {
            tailTile = TILE_PANTS + gPantsTable[item].wearers;
            carriedCount = gParty->pantsCount[item];
        }
        else if (itemCount + pantsCount <= (pick & SHOP_INDEX_MASK) &&
                 (pick & SHOP_INDEX_MASK) < this->count && badgeCount != 0)
        {
            tailTile = TILE_BADGE;
            carriedCount = gParty->badgeCount[item];
        }

        oam = draw_sprite(oam, 192, 44, 0, OAM_SHAPE_SQUARE, 0, tailTile, 2, 2, 0, 0);
        oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, carriedCount, oam, 192, 48, 2, -1, -1);
    }

    /* the amount and the sum, when an amount is chosen */
    if (pick & SHOP_CHOSEN)
    {
        if (((shop & 1) == 0) || buying == 0)
        {
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, amount, oam, 156, 104, 3, -1, -1);
            oam = draw_sprite(oam, 179, 109, 0, OAM_SHAPE_SQUARE, 0, TILE_ARROW, 1, 0, 0, 0);

            /* arrows show when more than one can be chosen */
            if (amountMax > 1)
            {
                for (s32 n = 0; n < 2; n++)
                {
                    oam = draw_sprite(oam, 164, 100 + n * 19, 0, OAM_SHAPE_SQUARE, 0, TILE_LIST_ARROW, 0, 2,
                                      0, n);
                }
            }

            if (buying == 0)
            {
                oam = draw_number_sprites(NUMBER_CENTERED, this->price * amount, oam, 187, 104, 4, -1, -1);
            }
            else
            {
                oam = draw_number_sprites(NUMBER_CENTERED, this->price * amount, oam, 187, 104, 4, -1, -1);
            }
        }
    }

    /* the stats below only show when buying */
    if (buying == 0)
        return oam;

    if (shop & 1)
    {
        /* the stats of the bro, when no amount is chosen */
        if (!(pick & SHOP_CHOSEN))
        {
            if (gearList & GEAR_LIST_OPEN)
            {
                u8 worn[2] = { gParty->bros[statsBro].gear[WORN_PANTS],
                               gParty->bros[statsBro].gear[WORN_BADGE] };

                /* pants show the HP and defense, badges the BP and power */
                if ((gearList & GEAR_INDEX_MASK) == GEAR_PANTS)
                {
                    oam = draw_sprite(oam, 8, 100, 0, OAM_SHAPE_WIDE, 2, TILE_HP, 2, 2, 0, 0);
                    oam = draw_sprite(oam, 112, 100, 0, OAM_SHAPE_WIDE, 2, TILE_DEF, 2, 2, 0, 0);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[statsBro].maxHp,
                                              oam, 40, 100, 3, -1, -1);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[statsBro].def,
                                              oam, 144, 100, 3, -1, -1);
                    oam = draw_pants_stats(oam, statsBro, worn[gearList & GEAR_INDEX_MASK],
                                           entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK, 1);
                }
                else if ((gearList & GEAR_INDEX_MASK) == GEAR_BADGES)
                {
                    oam = draw_sprite(oam, 8, 100, 0, OAM_SHAPE_WIDE, 2, TILE_BP, 2, 2, 0, 0);
                    oam = draw_sprite(oam, 112, 100, 0, OAM_SHAPE_WIDE, 2, TILE_POW, 2, 2, 0, 0);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[statsBro].maxBp,
                                              oam, 40, 100, 3, -1, -1);
                    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[statsBro].pow,
                                              oam, 144, 100, 3, -1, -1);
                    oam = draw_badge_stats(oam, statsBro, worn[gearList & GEAR_INDEX_MASK],
                                           entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK, 1);
                }
            }

            oam = draw_sprite(oam, 28, 70, 0, OAM_SHAPE_SQUARE, 1, 334, 1, 0, 0, 0);
            oam = draw_sprite(oam, 108, 70, 0, OAM_SHAPE_SQUARE, 1, 338, 1, 0, 0, 0);
        }
    }

    return oam;
}

/* ==========================================================================
 * Texts of the shop: descriptions, lists and questions
 * ========================================================================== */

/* Writes the texts of the shop that have changed: the description, the list and the question. */
void ShopMenu::texts_step()
{
    Room *room = (Room *)parent;

    if (redraw == SHOP_TEXTS_DRAW)
    {
        ShopTexts *texts[4] = { gCastleItemShopTexts[gSys.lang], gCastleGearShopTexts[gSys.lang],
                                gFungitownItemShopTexts[gSys.lang], gFungitownGearShopTexts[gSys.lang] };

        /* the description of the entry under the cursor */
        if (redrawStep != 1)
        {
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);

            if (buying == 0)
            {
                if ((pick & SHOP_INDEX_MASK) < itemCount)
                {
                    draw_text(description, 27, 0, 6,
                              gItemTable[entries[pick & SHOP_INDEX_MASK]].names[gSys.lang][1], TEXT_NORMAL);
                }
                else if (itemCount <= (pick & SHOP_INDEX_MASK) &&
                         (pick & SHOP_INDEX_MASK) < itemCount + pantsCount && pantsCount != 0)
                {
                    draw_text(description, 27, 0, 6,
                              gPantsTable[entries[pick & SHOP_INDEX_MASK]].names[gSys.lang][1], TEXT_NORMAL);
                }
                else if (itemCount + pantsCount <= (pick & SHOP_INDEX_MASK) &&
                         (pick & SHOP_INDEX_MASK) < count && badgeCount != 0)
                {
                    draw_text(description, 27, 0, 6,
                              gBadgeTable[entries[pick & SHOP_INDEX_MASK]].names[gSys.lang][1], TEXT_NORMAL);
                }
            }
            else if (shop & 1)
            {
                if (gearList & GEAR_LIST_OPEN)
                {
                    if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
                    {
                        draw_text(description, 27, 0, 6,
                                  gBadgeTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK]
                                      .names[gSys.lang][1],
                                  TEXT_NORMAL);
                    }
                    else
                    {
                        draw_text(description, 27, 0, 6,
                                  gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK]
                                      .names[gSys.lang][1],
                                  TEXT_NORMAL);
                    }
                }
            }
            else
            {
                draw_text(
                    description, 27, 0, 6,
                    gItemTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].names[gSys.lang][1],
                    TEXT_NORMAL);
            }

            dma_copy_or_queue(description, description - script->text->state->bufferOffset,
                              27 * 3 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
        }

        /* the list of names, from the cursor's row onward */
        if (redrawStep != 2)
        {
            gMemFill(0, list, 18 * 11 * TILE_SIZE_4BPP);

            if (buying == 0)
            {
                s32 pos;
                s32 i;

                /* the list starts at the cursor's row and wraps around */
                pos = (pick & SHOP_INDEX_MASK) - this->row;
                if (pos < 0)
                    pos = count + (pick & SHOP_INDEX_MASK) - this->row;

                for (i = 0; i < (count < SHOP_ROWS ? count : SHOP_ROWS); i++)
                {
                    u32 id = entries[pos] & SHOP_ENTRY_ID_MASK;
                    u8 pal = TEXT_NORMAL;

                    if (pos < itemCount)
                    {
                        draw_text(list, 18, 24, i * 11 + 16, gItemTable[id].names[gSys.lang][0], pal);
                    }
                    else if (itemCount <= pos && pos < itemCount + pantsCount && pantsCount != 0)
                    {
                        draw_text(list, 18, 24, i * 11 + 16, gPantsTable[id].names[gSys.lang][0], pal);
                    }
                    else if (itemCount + pantsCount <= pos && pos < count && badgeCount != 0)
                    {
                        draw_text(list, 18, 24, i * 11 + 16, gBadgeTable[id].names[gSys.lang][0], pal);
                    }

                    if (++pos >= count)
                        pos = 0;
                }
            }
            else if (shop & 1)
            {
                if (gearList & GEAR_LIST_OPEN)
                {
                    s32 pos;
                    s32 i;

                    pos = (pick & SHOP_INDEX_MASK) - this->row;
                    if (pos < 0)
                        pos = count + (pick & SHOP_INDEX_MASK) - this->row;

                    for (i = 0; i < (count < SHOP_ROWS ? count : SHOP_ROWS); i++)
                    {
                        u32 id = entries[pos] & SHOP_ENTRY_ID_MASK;
                        u8 pal = TEXT_GOODS;
                        u16 value;

                        if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
                        {
                            value = prices[pos];

                            /* gray when another entry is chosen, the coins are short, or the bag is full */
                            if (((pick & SHOP_CHOSEN) && pos != (pick & SHOP_INDEX_MASK)) ||
                                value > gParty->coins || gParty->badgeCount[id] == MAX_GEAR)
                            {
                                pal = TEXT_GOODS_GRAYED;
                            }

                            draw_text(list, 18, 24, i * 11, gBadgeTable[id].names[gSys.lang][0], pal);
                        }
                        else
                        {
                            value = prices[pos];
                            if (((pick & SHOP_CHOSEN) && pos != (pick & SHOP_INDEX_MASK)) ||
                                value > gParty->coins || gParty->pantsCount[id] == MAX_GEAR)
                            {
                                pal = TEXT_GOODS_GRAYED;
                            }

                            draw_text(list, 18, 24, i * 11, gPantsTable[id].names[gSys.lang][0], pal);
                        }

                        if (++pos >= count)
                            pos = 0;
                    }
                }
                else
                {
                    draw_text(list, 18, 28, 31, texts[shop]->texts[SHOP_TEXT_PANTS], TEXT_GOODS);
                    draw_text(list, 18, 28, 55, texts[shop]->texts[SHOP_TEXT_BADGES], TEXT_GOODS);
                }

                /* the badge the bro wears is named under the list */
                if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
                {
                    if (gParty->bros[statsBro].gear[WORN_BADGE] != GEAR_NONE)
                    {
                        draw_text(list, 18, 13, 77,
                                  gBadgeTable[gParty->bros[statsBro].gear[WORN_BADGE]].names[gSys.lang][0],
                                  TEXT_ON_BOX);
                    }
                }
                else
                {
                    draw_text(list, 18, 13, 77,
                              gPantsTable[gParty->bros[statsBro].gear[WORN_PANTS]].names[gSys.lang][0],
                              TEXT_ON_BOX);
                }
            }
            else
            {
                s32 pos;
                s32 i;

                /* the list of items, from the cursor's row onward */
                pos = (pick & SHOP_INDEX_MASK) - this->row;
                if (pos < 0)
                    pos = count + (pick & SHOP_INDEX_MASK) - this->row;

                for (i = 0; i < (count < SHOP_ROWS ? count : SHOP_ROWS); i++)
                {
                    u32 id = entries[pos] & SHOP_ENTRY_ID_MASK;
                    u8 pal = TEXT_GOODS;
                    u16 value = prices[pos];

                    /* gray when it cannot be bought now */
                    if (((pick & SHOP_CHOSEN) && pos != (pick & SHOP_INDEX_MASK)) || value > gParty->coins ||
                        gParty->items[id] == MAX_ITEMS)
                    {
                        pal = TEXT_GOODS_GRAYED;
                    }

                    draw_text(list, 18, 24, i * 11 + 16, gItemTable[id].names[gSys.lang][0], pal);
                    if (++pos >= count)
                        pos = 0;
                }
            }

            /* the list goes to the screen */
            dma_copy_or_queue(list, list - script->text->state->bufferOffset, 18 * 11 * TILE_SIZE_4BPP, 32,
                              DMA_NEXT_VBLANK);
        }

        /* the question under the list: the greeting, or what is asked */
        if (redrawStep != 1)
        {
            gMemFill(0, question, 26 * 4 * TILE_SIZE_4BPP);

            /* greeting 1: the welcome; greeting 0: the question about the pick */
            switch (greeting)
            {
            case 1:
                draw_text(question, 26, 8, 2, texts[shop]->texts[SHOP_TEXT_WELCOME], TEXT_ON_BOX);
                break;

            case 0:
                if (buying == 0)
                {
                    /* selling an amount: how many to sell */
                    if (pick & SHOP_CHOSEN)
                    {
                        draw_text(question, 26, 8, 2, texts[shop]->texts[SHOP_TEXT_HOW_MANY_TO_SELL],
                                  TEXT_ON_BOX);
                    }
                }
                else if (shop & 1)
                {
                    /* gear: the question who wears it, with the names of the bros */
                    if (broPick & SHOP_CHOSEN)
                    {
                        u32 n = 0;

                        draw_text(question, 26, 8, 2,
                                  texts[shop]->texts[(gearList * 2 + SHOP_TEXT_WEAR_NOW) & 0x7F],
                                  TEXT_ON_BOX);

                        /* badges: the names of the bros who can take it */
                        if ((gearList & GEAR_INDEX_MASK) != GEAR_PANTS)
                        {
                            if (!room->together && !room->switching)
                            {
                                if (room->leader == LEADER_MARIO)
                                {
                                    draw_text(question, 26, n++ * 62 + 3, 18,
                                              texts[shop]->texts[SHOP_TEXT_MARIO], TEXT_ON_BOX);
                                }
                                else
                                {
                                    draw_text(question, 26, n++ * 62 + 3, 18,
                                              texts[shop]->texts[SHOP_TEXT_LUIGI], TEXT_ON_BOX);
                                }
                            }
                            else
                            {
                                draw_text(question, 26, n++ * 62 + 3, 18, texts[shop]->texts[SHOP_TEXT_MARIO],
                                          TEXT_ON_BOX);
                                draw_text(question, 26, n++ * 62 + 3, 18, texts[shop]->texts[SHOP_TEXT_LUIGI],
                                          TEXT_ON_BOX);
                            }
                        }
                        else
                        {
                            /* pants: the bros who can wear them, with their names */
                            if ((gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers &
                                 WEARER_MARIO) &&
                                (room->together || room->switching || !room->leader))
                            {
                                draw_text(question, 26, n++ * 62 + 3, 18, texts[shop]->texts[SHOP_TEXT_MARIO],
                                          TEXT_ON_BOX);
                            }

                            if ((gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].wearers &
                                 WEARER_LUIGI) &&
                                (room->together || room->switching || room->leader))
                            {
                                draw_text(question, 26, n++ * 62 + 3, 18, texts[shop]->texts[SHOP_TEXT_LUIGI],
                                          TEXT_ON_BOX);
                            }
                        }

                        /* the question about the old gear: keep it or not */
                        draw_text(question, 26, n * 62 + 3, 18,
                                  texts[shop]->texts[(gearList * 2 + SHOP_TEXT_KEEP_PANTS) & 0x7F],
                                  TEXT_ON_BOX);
                    }
                    else if (pick & SHOP_CHOSEN)
                    {
                        draw_text(question, 26, 8, 2, texts[shop]->texts[SHOP_TEXT_BUY], TEXT_ON_BOX);
                        draw_text(question, 26, 3, 18, texts[shop]->texts[SHOP_TEXT_YES], TEXT_ON_BOX);
                        draw_text(question, 26, 66, 18, texts[shop]->texts[SHOP_TEXT_NO], TEXT_ON_BOX);
                    }
                    else
                    {
                        /* the gear the bro wears, and the stat it changes */
                        u8 ids[2] = { gParty->bros[statsBro].gear[WORN_PANTS],
                                      gParty->bros[statsBro].gear[WORN_BADGE] };
                        u8 icons[2] = { gPantsTable[gParty->bros[statsBro].gear[WORN_PANTS]].stat2,
                                        gBadgeTable[gParty->bros[statsBro].gear[WORN_BADGE]].stat2 };
                        u32 icon;

                        /* the stat the gear under the cursor changes */
                        if (gearList & GEAR_LIST_OPEN)
                        {
                            icon = GEAR_STAT_NONE;

                            if ((gearList & GEAR_INDEX_MASK) == GEAR_PANTS)
                            {
                                const GearRow *row =
                                    &gPantsTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK];

                                if ((row->wearers >> statsBro) & 1)
                                    icon = row->stat2;
                            }
                            else if ((gearList & GEAR_INDEX_MASK) == GEAR_BADGES)
                            {
                                icon =
                                    gBadgeTable[entries[pick & SHOP_INDEX_MASK] & SHOP_ENTRY_ID_MASK].stat2;
                            }

                            /* a stat text is drawn, unless it is the same as the worn gear's */
                            if (icon < GEAR_STAT_MAX_HP)
                            {
                                const GearEffectText *tiles = gGearEffectTexts;
                                const GearEffectText *tile = &tiles[icon];
                                u16 x = tile->icon ? 128 : 107;

                                if (icon != icons[gearList & GEAR_INDEX_MASK])
                                {
                                    draw_text(question, 26, x, 18, tile->names[gSys.lang][0], TEXT_ON_BOX);
                                }
                            }
                        }

                        /* the stat of the gear that is worn, on the other side */
                        if (ids[gearList & GEAR_INDEX_MASK] != GEAR_NONE &&
                            icons[gearList & GEAR_INDEX_MASK] < GEAR_STAT_MAX_HP)
                        {
                            const GearEffectText *tiles = gGearEffectTexts;
                            const GearEffectText *tile = &tiles[icons[gearList & GEAR_INDEX_MASK]];
                            u16 x = tile->icon ? 24 : 3;

                            draw_text(question, 26, x, 18, tile->names[gSys.lang][0], TEXT_ON_BOX);
                        }
                    }
                }
                else if (pick & SHOP_CHOSEN)
                {
                    draw_text(question, 26, 8, 2, texts[shop]->texts[SHOP_TEXT_HOW_MANY], TEXT_ON_BOX);
                }

                break;
            }

            /* the question goes to the screen */
            dma_copy_or_queue(question, question - script->text->state->bufferOffset, 26 * 4 * TILE_SIZE_4BPP,
                              32, DMA_NEXT_VBLANK);
        }
    }
    else if (redraw == SHOP_TEXTS_FREE)
    {
        /* the texts are freed when the shop closes */
        gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);
        textHeap->release(description - script->text->state->bufferOffset);
        gMemFill(0, list, 18 * 11 * TILE_SIZE_4BPP);
        textHeap->release(list - script->text->state->bufferOffset);

        gMemFill(0, question, 26 * 4 * TILE_SIZE_4BPP);
        textHeap->release(question - script->text->state->bufferOffset);
        gMemFill(0, textMap, BG_MAP_SIZE);
    }
    else if (redraw == SHOP_TEXTS_ALLOC)
    {
        /* room for the three texts, with their boxes */
        description = textHeap->alloc(27 * 3 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
        gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);
        gMemFill(0, description - script->text->state->bufferOffset, 27 * 3 * TILE_SIZE_4BPP);
        fill_tile_rect(textMap, 0x10, 0x88, 0x1B, 3,
                       vram_tile_index(description - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                       1);

        list = textHeap->alloc(18 * 11 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
        gMemFill(0, list, 18 * 11 * TILE_SIZE_4BPP);
        gMemFill(0, list - script->text->state->bufferOffset, 18 * 11 * TILE_SIZE_4BPP);
        fill_tile_rect(textMap, 0x10, 8, 0x12, 0xB,
                       vram_tile_index(list - script->text->state->bufferOffset) | TILEMAP_PALETTE(14), 1);

        question = textHeap->alloc(26 * 4 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
        gMemFill(0, question, 26 * 4 * TILE_SIZE_4BPP);
        gMemFill(0, question - script->text->state->bufferOffset, 26 * 4 * TILE_SIZE_4BPP);
        fill_tile_rect(textMap, 0x10, 0x68, 0x1A, 4,
                       vram_tile_index(question - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                       1);
    }

    /* a text is done in two steps: the step counter moves on */
    if (redrawStep == 0 || redrawStep == 2)
    {
        redraw = 0;
        redrawStep = 0;
    }
    else
    {
        redrawStep++;
    }
}

/* ==========================================================================
 * Prices: the discount from the stache and the class
 * ========================================================================== */

/* What the shop asks for something that costs `price`, or pays for it (selling). The discount depends on the
 * STACHE of whoever can wear it (WEARERS_BOTH: the average of the two bros) and grows with it in five steps
 * of a class of its own; the shop pays a quarter of the price and twice the percentage on
 * top. With price 0 it returns the percentage. */
u16 ShopMenu::get_price(u16 price, u8 rateClass, u8 wearers, u8 selling)
{
    u16 stache;
    u32 steps;
    s32 tier;

    /* a bro not named: the average stache of both bros */
    if (wearers == WEARERS_BOTH)
    {
        stache = DIV(gParty->bros[PARTY_MARIO].stache + gParty->bros[PARTY_LUIGI].stache, 2);
    }
    else
    {
        BroStats *hero = gParty->bros;

        /* the bro who wears it: Mario or Luigi */
        hero += wearers >> 1;
        stache = hero->stache;
    }

    /* below the limit of this class: the flat discount of the class */
    if (stache <= gPriceRateStache[rateClass])
    {
        /* selling, with the flat rate: a quarter of the price, plus the discount twice */
        if (selling)
        {
            if (price)
            {
                u32 bonus = DIV(price, 4);

                bonus += DIV(gPriceRateStart[rateClass] * bonus * 2, 100);
                return bonus;
            }

            return gPriceRateStart[rateClass] << 1;
        }

        /* buying: the price less the discount in percent */
        if (price)
            return price - DIV(gPriceRateStart[rateClass] * price, 100);

        return gPriceRateStart[rateClass];
    }

    /* above the limit: the discount grows in steps */
    stache -= gPriceRateStache[rateClass];
    u32 value = gPriceRateStart[rateClass] * ONE_PIXEL;

    /* the five tiers of the discount, each with its own step size */
    for (tier = 0; tier < 5; tier++)
    {
        s32 prevLimit;

        if (tier != 0)
            prevLimit = gPriceRateLimits[rateClass][tier - 1];
        else
            prevLimit = gPriceRateStart[rateClass] * ONE_PIXEL;

        steps = DIV(gPriceRateLimits[rateClass][tier] - prevLimit, gPriceRateSteps[rateClass][tier]);
        if (MOD(gPriceRateLimits[rateClass][tier], gPriceRateSteps[rateClass][tier]) != 0)
            steps++;

        /* the stache ends in this tier */
        if (steps >= stache)
        {
            value += gPriceRateSteps[rateClass][tier] * stache;
            if (value > PRICE_RATE_MAX)
                value = PRICE_RATE_MAX;

            break;
        }

        /* the whole tier is passed: go on with the next */
        value += gPriceRateSteps[rateClass][tier] * steps;
        stache -= steps;

        if (value > PRICE_RATE_MAX)
        {
            value = PRICE_RATE_MAX;
            break;
        }
    }

    /* the rate in whole percent */
    value &= ~0xFF;

    if (selling)
    {
        if (price)
        {
            u32 bonus = DIV(price, 4);

            bonus += DIV(value * bonus * 2, 100 << 8);
            return bonus;
        }

        return (value >> 8) << 1;
    }

    if (price)
        return price - DIV(value * price, 100 << 8);

    return value >> 8;
}

/* ==========================================================================
 * Filling the sell list and its rates
 * ========================================================================== */

/* The discount for the entry under the cursor of the sell list */
void ShopMenu::sell_rate_update()
{
    if ((pick & SHOP_INDEX_MASK) < itemCount)
    {
        wearers = WEARERS_BOTH;
        rateClass = gItemTable[entries[pick & SHOP_INDEX_MASK]].rateClass;
    }
    else if (itemCount <= (pick & SHOP_INDEX_MASK) && (pick & SHOP_INDEX_MASK) < itemCount + pantsCount &&
             pantsCount != 0)
    {
        wearers = gPantsTable[entries[pick & SHOP_INDEX_MASK]].wearers;
        rateClass = gPantsTable[entries[pick & SHOP_INDEX_MASK]].rateClass;
    }
    else if (itemCount + pantsCount <= (pick & SHOP_INDEX_MASK) && (pick & SHOP_INDEX_MASK) < count &&
             badgeCount != 0)
    {
        wearers = WEARERS_BOTH;
        rateClass = gBadgeTable[entries[pick & SHOP_INDEX_MASK]].rateClass;
    }

    rate = get_price(0, rateClass, wearers, 1);
}

/* Fills the sell list with the bros' items, pants and badges, and what the shop pays for each. */
void ShopMenu::sell_list_fill()
{
    s32 entry;

    /* the lists are emptied: -1 means no entry */
    CpuFill32(-1, entries, 0x100);
    CpuFill32(-1, basePrices, 0x200);
    CpuFill32(-1, prices, 0x200);

    /* first the bag's items, then the pants and the badges, in one list */
    itemCount = item_list_fill(entries, ITEM_ANYWHERE, BAG_ITEMS);
    this->pants = entries + itemCount;
    pantsCount = gear_list_fill(GEAR_PANTS, this->pants, 1);
    this->badges = this->pants + pantsCount;

    badgeCount = gear_list_fill(GEAR_BADGES, this->badges, 1);
    count = badgeCount + (itemCount + pantsCount);
    for (entry = 0; entry < count; entry++)
    {
        if (entry < itemCount)
        {
            basePrices[entry] = gItemTable[entries[entry]].price;
            prices[entry] = get_price(gItemTable[entries[entry]].price, gItemTable[entries[entry]].rateClass,
                                      WEARERS_BOTH, 1);
        }
        else if (itemCount <= entry && entry < itemCount + pantsCount && pantsCount != 0)
        {
            /* the pants, if there are any */
            const GearRow *pants = gPantsTable;

            basePrices[entry] = pants[entries[entry]].price;
            prices[entry] = get_price(pants[entries[entry]].price, pants[entries[entry]].rateClass,
                                      pants[entries[entry]].wearers, 1);
        }
        else if (itemCount + pantsCount <= entry && entry < count && badgeCount != 0)
        {
            const GearRow *badges = gBadgeTable;

            basePrices[entry] = badges[entries[entry]].price;
            prices[entry] =
                get_price(badges[entries[entry]].price, badges[entries[entry]].rateClass, WEARERS_BOTH, 1);
        }
    }
}

/* ==========================================================================
 * Fading the shop in and out
 * ========================================================================== */

void ShopMenu::fade_in()
{
    gSys.palMask = -1;
    fader->fade_start(PALETTE_FADE_IN, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
}

void ShopMenu::fade_out()
{
    fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
}

bool ShopMenu::is_fading()
{
    if (!fader->fade_state())
        return false;

    return true;
}

/* Frame step of the shop's drawing task: the texts that changed, the sprites, then the numbers and icons of
 * the menu */
void ShopDrawTask::run()
{
    ShopMenu *menu = (ShopMenu *)parent;
    u16 *oam = gSys.oamCur;

    if (menu->state > SHOP_INIT_SPRITES)
    {
        if (menu->redraw != 0)
            menu->texts_step();

        sprites_step_anims();
        sprites_draw();
        gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
        oam = gWriteOamNodes(gObjLists.oamNodes, oam);
        oam = menu->draw(oam);
        gSys.oamCur = oam;
    }
}
