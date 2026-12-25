/* What a shop sells and buys for how much, the texts of its menu, and how it is opened. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_draw.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/gear.h"
#include "menu/items.h"
#include "menu/menu_draw.h"
#include "menu/shop.h"
#include "menu/shop_goods.h"
#include "struct/items.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/shop_menu.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

extern const u8 gHeapTagShopMenu[];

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
    SHOP_TEXT_BADGES
};

/* What a shop says, in one language */
struct ShopTexts
{
    u8 *texts[17];
};

extern struct ShopTexts *gCastleItemShopTexts[];
extern struct ShopTexts *gCastleGearShopTexts[];
extern struct ShopTexts *gFungitownItemShopTexts[];
extern struct ShopTexts *gFungitownGearShopTexts[];

void shop_texts_step(struct ShopMenu *menu)
{
    struct Room *room = (struct Room *)menu->task.parent;

    if (menu->redraw == SHOP_TEXTS_DRAW)
    {
        struct ShopTexts *texts[4] = { gCastleItemShopTexts[gSys.lang], gCastleGearShopTexts[gSys.lang],
                                       gFungitownItemShopTexts[gSys.lang],
                                       gFungitownGearShopTexts[gSys.lang] };

        if (menu->redrawStep != 1)
        {
            TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
            if (menu->buying == 0)
            {
                if (IS_ITEM_ENTRY(menu, SHOP_PICK(menu)))
                {
                    draw_text(menu->description, 27, 0, 6,
                              gItemTable[menu->entries[SHOP_PICK(menu)]].names[gSys.lang][1], TEXT_NORMAL);
                }
                else if (IS_PANTS_ENTRY(menu, SHOP_PICK(menu)))
                {
                    draw_text(menu->description, 27, 0, 6,
                              gPantsTable[menu->entries[SHOP_PICK(menu)]].names[gSys.lang][1], TEXT_NORMAL);
                }
                else if (IS_BADGE_ENTRY(menu, SHOP_PICK(menu)))
                {
                    draw_text(menu->description, 27, 0, 6,
                              gBadgeTable[menu->entries[SHOP_PICK(menu)]].names[gSys.lang][1], TEXT_NORMAL);
                }
            }
            else if (IS_GEAR_SHOP(menu))
            {
                if (menu->gearList & GEAR_LIST_OPEN)
                {
                    if (GEAR_LIST(menu) != GEAR_PANTS)
                    {
                        draw_text(menu->description, 27, 0, 6,
                                  gBadgeTable[SHOP_ENTRY(menu)].names[gSys.lang][1], TEXT_NORMAL);
                    }
                    else
                    {
                        draw_text(menu->description, 27, 0, 6,
                                  gPantsTable[SHOP_ENTRY(menu)].names[gSys.lang][1], TEXT_NORMAL);
                    }
                }
            }
            else
            {
                draw_text(menu->description, 27, 0, 6, gItemTable[SHOP_ENTRY(menu)].names[gSys.lang][1],
                          TEXT_NORMAL);
            }

            TEXT_SHOW(menu, menu->description, TEXT_AREA_DESCRIPTION);
        }

        if (menu->redrawStep != 2)
        {
            TEXT_CLEAR(menu->list, TEXT_AREA_SHOP_LIST);
            if (menu->buying == 0)
            {
                s32 pos;
                s32 i;
                u8 *lang;

                pos = SHOP_PICK(menu) - menu->row;
                if (pos < 0)
                    pos = menu->count + SHOP_PICK(menu) - menu->row;
                for (i = 0, lang = &gSysLang; i < (menu->count < SHOP_ROWS ? menu->count : SHOP_ROWS); i++)
                {
                    u32 id = SHOP_GEAR(menu->entries[pos]);
                    u8 pal = TEXT_NORMAL;

                    if (IS_ITEM_ENTRY(menu, pos))
                    {
                        draw_text(menu->list, 18, 24, LIST_ROW_Y(i, 16), gItemTable[id].names[*lang][0], pal);
                    }
                    else if (IS_PANTS_ENTRY(menu, pos))
                    {
                        draw_text(menu->list, 18, 24, LIST_ROW_Y(i, 16), gPantsTable[id].names[*lang][0],
                                  pal);
                    }
                    else if (IS_BADGE_ENTRY(menu, pos))
                    {
                        draw_text(menu->list, 18, 24, LIST_ROW_Y(i, 16), gBadgeTable[id].names[*lang][0],
                                  pal);
                    }

                    if (++pos >= menu->count)
                        pos = 0;
                }
            }
            else if (IS_GEAR_SHOP(menu))
            {
                if (menu->gearList & GEAR_LIST_OPEN)
                {
                    s32 pos;
                    s32 i;

                    pos = SHOP_PICK(menu) - menu->row;
                    if (pos < 0)
                        pos = menu->count + SHOP_PICK(menu) - menu->row;
                    for (i = 0; i < (menu->count < SHOP_ROWS ? menu->count : SHOP_ROWS); i++)
                    {
                        u32 id = SHOP_GEAR(menu->entries[pos]);
                        u8 pal = TEXT_GOODS;
                        u16 value;

                        if (GEAR_LIST(menu) != GEAR_PANTS)
                        {
                            value = menu->prices[pos];
                            if (((menu->pick & SHOP_CHOSEN) && pos != SHOP_PICK(menu)) ||
                                value > gParty->coins || gParty->badgeCount[id] == MAX_GEAR)
                            {
                                pal = TEXT_GOODS_GREYED;
                            }

                            draw_text(menu->list, 18, 24, i * 11, gBadgeTable[id].names[gSys.lang][0], pal);
                        }
                        else
                        {
                            value = menu->prices[pos];
                            if (((menu->pick & SHOP_CHOSEN) && pos != SHOP_PICK(menu)) ||
                                value > gParty->coins || gParty->pantsCount[id] == MAX_GEAR)
                            {
                                pal = TEXT_GOODS_GREYED;
                            }

                            draw_text(menu->list, 18, 24, i * 11, gPantsTable[id].names[gSys.lang][0], pal);
                        }

                        if (++pos >= menu->count)
                            pos = 0;
                    }
                }
                else
                {
                    draw_text(menu->list, 18, 28, 31, texts[menu->shop]->texts[SHOP_TEXT_PANTS], TEXT_GOODS);
                    draw_text(menu->list, 18, 28, 55, texts[menu->shop]->texts[SHOP_TEXT_BADGES], TEXT_GOODS);
                }

                if (GEAR_LIST(menu) != GEAR_PANTS)
                {
                    if (gParty->bros[menu->statsBro].gear[WORN_BADGE] != GEAR_NONE)
                    {
                        draw_text(
                            menu->list, 18, 13, 77,
                            gBadgeTable[gParty->bros[menu->statsBro].gear[WORN_BADGE]].names[gSys.lang][0],
                            TEXT_ON_BOX);
                    }
                }
                else
                {
                    draw_text(menu->list, 18, 13, 77,
                              gPantsTable[gParty->bros[menu->statsBro].gear[WORN_PANTS]].names[gSys.lang][0],
                              TEXT_ON_BOX);
                }
            }
            else
            {
                s32 pos;
                s32 i;

                pos = SHOP_PICK(menu) - menu->row;
                if (pos < 0)
                    pos = menu->count + SHOP_PICK(menu) - menu->row;
                for (i = 0; i < (menu->count < SHOP_ROWS ? menu->count : SHOP_ROWS); i++)
                {
                    u32 id = SHOP_GEAR(menu->entries[pos]);
                    u8 pal = TEXT_GOODS;
                    u16 value = menu->prices[pos];

                    if (((menu->pick & SHOP_CHOSEN) && pos != SHOP_PICK(menu)) || value > gParty->coins ||
                        gParty->items[id] == MAX_ITEMS)
                    {
                        pal = TEXT_GOODS_GREYED;
                    }

                    draw_text(menu->list, 18, 24, LIST_ROW_Y(i, 16), gItemTable[id].names[gSys.lang][0], pal);
                    if (++pos >= menu->count)
                        pos = 0;
                }
            }

            TEXT_SHOW(menu, menu->list, TEXT_AREA_SHOP_LIST);
        }

        if (menu->redrawStep != 1)
        {
            TEXT_CLEAR(menu->question, TEXT_AREA_SHOP_QUESTION);
            switch (menu->greeting)
            {
            case 1:
                draw_text(menu->question, 26, 8, 2, texts[menu->shop]->texts[SHOP_TEXT_WELCOME], TEXT_ON_BOX);
                break;

            case 0:
                if (menu->buying == 0)
                {
                    if (menu->pick & SHOP_CHOSEN)
                    {
                        draw_text(menu->question, 26, 8, 2,
                                  texts[menu->shop]->texts[SHOP_TEXT_HOW_MANY_TO_SELL], TEXT_ON_BOX);
                    }
                }
                else if (IS_GEAR_SHOP(menu))
                {
                    if (menu->broPick & SHOP_CHOSEN)
                    {
                        u32 n = 0;

                        draw_text(menu->question, 26, 8, 2,
                                  texts[menu->shop]->texts[(menu->gearList * 2 + SHOP_TEXT_WEAR_NOW) & 0x7F],
                                  TEXT_ON_BOX);
                        if (GEAR_LIST(menu) != GEAR_PANTS)
                        {
                            if (!room->together && !room->switching)
                            {
                                if (room->leader == LEADER_MARIO)
                                {
                                    draw_text(menu->question, 26, n++ * 62 + 3, 18,
                                              texts[menu->shop]->texts[SHOP_TEXT_MARIO], TEXT_ON_BOX);
                                }
                                else
                                {
                                    draw_text(menu->question, 26, n++ * 62 + 3, 18,
                                              texts[menu->shop]->texts[SHOP_TEXT_LUIGI], TEXT_ON_BOX);
                                }
                            }
                            else
                            {
                                draw_text(menu->question, 26, n++ * 62 + 3, 18,
                                          texts[menu->shop]->texts[SHOP_TEXT_MARIO], TEXT_ON_BOX);
                                draw_text(menu->question, 26, n++ * 62 + 3, 18,
                                          texts[menu->shop]->texts[SHOP_TEXT_LUIGI], TEXT_ON_BOX);
                            }
                        }
                        else
                        {
                            if ((gPantsTable[SHOP_ENTRY(menu)].wearers & WEARER_MARIO) &&
                                (room->together || room->switching || !room->leader))
                            {
                                draw_text(menu->question, 26, n++ * 62 + 3, 18,
                                          texts[menu->shop]->texts[SHOP_TEXT_MARIO], TEXT_ON_BOX);
                            }

                            if ((gPantsTable[SHOP_ENTRY(menu)].wearers & WEARER_LUIGI) &&
                                (room->together || room->switching || room->leader))
                            {
                                draw_text(menu->question, 26, n++ * 62 + 3, 18,
                                          texts[menu->shop]->texts[SHOP_TEXT_LUIGI], TEXT_ON_BOX);
                            }
                        }

                        draw_text(
                            menu->question, 26, n * 62 + 3, 18,
                            texts[menu->shop]->texts[(menu->gearList * 2 + SHOP_TEXT_KEEP_PANTS) & 0x7F],
                            TEXT_ON_BOX);
                    }
                    else if (menu->pick & SHOP_CHOSEN)
                    {
                        draw_text(menu->question, 26, 8, 2, texts[menu->shop]->texts[SHOP_TEXT_BUY],
                                  TEXT_ON_BOX);

                        draw_text(menu->question, 26, 3, 18, texts[menu->shop]->texts[SHOP_TEXT_YES],
                                  TEXT_ON_BOX);
                        draw_text(menu->question, 26, 66, 18, texts[menu->shop]->texts[SHOP_TEXT_NO],
                                  TEXT_ON_BOX);
                    }
                    else
                    {
                        u8 ids[2] = { gParty->bros[menu->statsBro].gear[WORN_PANTS],
                                      gParty->bros[menu->statsBro].gear[WORN_BADGE] };
                        u8 icons[2] = { gPantsTable[gParty->bros[menu->statsBro].gear[WORN_PANTS]].stat2,
                                        gBadgeTable[gParty->bros[menu->statsBro].gear[WORN_BADGE]].stat2 };
                        u32 icon;

                        if (menu->gearList & GEAR_LIST_OPEN)
                        {
                            icon = GEAR_STAT_NONE;

                            if (GEAR_LIST(menu) == GEAR_PANTS)
                            {
                                const struct GearRow *row = &gPantsTable[SHOP_ENTRY(menu)];

                                if ((row->wearers >> menu->statsBro) & 1)
                                    icon = row->stat2;
                            }
                            else if (GEAR_LIST(menu) == GEAR_BADGES)
                            {
                                icon = gBadgeTable[SHOP_ENTRY(menu)].stat2;
                            }

                            if (icon < GEAR_STAT_MAX_HP)
                            {
                                const struct GearEffectText *tiles = gGearEffectTexts;
                                const struct GearEffectText *tile = &tiles[icon];
                                u16 x = tile->icon ? 128 : 107;

                                if (icon != icons[GEAR_LIST(menu)])
                                {
                                    draw_text(menu->question, 26, x, 18, tile->names[gSys.lang][0],
                                              TEXT_ON_BOX);
                                }
                            }
                        }

                        if (ids[GEAR_LIST(menu)] != GEAR_NONE && icons[GEAR_LIST(menu)] < GEAR_STAT_MAX_HP)
                        {
                            const struct GearEffectText *tiles = gGearEffectTexts;
                            const struct GearEffectText *tile = &tiles[icons[GEAR_LIST(menu)]];
                            u16 x = tile->icon ? 24 : 3;

                            draw_text(menu->question, 26, x, 18, tile->names[gSys.lang][0], TEXT_ON_BOX);
                        }
                    }
                }
                else if (menu->pick & SHOP_CHOSEN)
                {
                    draw_text(menu->question, 26, 8, 2, texts[menu->shop]->texts[SHOP_TEXT_HOW_MANY],
                              TEXT_ON_BOX);
                }
                break;
            }

            TEXT_SHOW(menu, menu->question, TEXT_AREA_SHOP_QUESTION);
        }
    }
    else if (menu->redraw == SHOP_TEXTS_FREE)
    {
        TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
        TEXT_FREE(menu, menu->list, TEXT_AREA_SHOP_LIST)
        TEXT_FREE(menu, menu->question, TEXT_AREA_SHOP_QUESTION)
        MEM_FILL(0, menu->textMap, BG_MAP_SIZE);
    }
    else if (menu->redraw == SHOP_TEXTS_ALLOC)
    {
        TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
        TEXT_ALLOC(menu, menu->list, TEXT_AREA_SHOP_LIST)
        TEXT_ALLOC(menu, menu->question, TEXT_AREA_SHOP_QUESTION)
    }

    if (menu->redrawStep == 0 || menu->redrawStep == 2)
    {
        menu->redraw = 0;
        menu->redrawStep = 0;
    }
    else
    {
        menu->redrawStep++;
    }
}

extern u8 gPriceRateStache[];
extern u8 gPriceRateStart[];
extern s32 gPriceRateLimits[][5];
extern s32 gPriceRateSteps[][5];

/* The highest discount: 50 %, 8.8 */
#define PRICE_RATE_MAX (50 << 8)

/* What the shop asks for something that costs `price`, or pays for it (selling). The discount depends on the
 * STACHE of whoever can wear it (WEARERS_BOTH: the average of the two bros) and grows with it in five steps
 * of a class of its own (gPriceRate...); the shop pays a quarter of the price and twice the percentage on
 * top. With price 0 it returns the percentage. */
u16 shop_price(struct ShopMenu *menu, u16 price, u8 rateClass, u8 wearers, u8 selling)
{
    u16 stache;
    u32 value;
    u32 steps;
    s32 tier;
    s32 prevLimit;
    struct BroStats *hero;

    if (wearers == WEARERS_BOTH)
    {
        stache = UDIV(gParty->bros[PARTY_MARIO].stache + gParty->bros[PARTY_LUIGI].stache, 2);
    }
    else
    {
        hero = gParty->bros;
        hero += wearers >> 1;
        stache = hero->stache;
    }

    if (stache <= gPriceRateStache[rateClass])
    {
        if (selling)
        {
            if (price)
            {
                u32 bonus = UDIV(price, 4);

                bonus += UDIV(gPriceRateStart[rateClass] * bonus * 2, 100);
                return bonus;
            }

            return gPriceRateStart[rateClass] << 1;
        }

        if (price)
            return price - UDIV(gPriceRateStart[rateClass] * price, 100);
        return gPriceRateStart[rateClass];
    }

    stache -= gPriceRateStache[rateClass];
    value = PIXELS(gPriceRateStart[rateClass]);
    for (tier = 0; tier < 5; tier++)
    {
        if (tier != 0)
            prevLimit = gPriceRateLimits[rateClass][tier - 1];
        else
            prevLimit = PIXELS(gPriceRateStart[rateClass]);

        steps = UDIV(gPriceRateLimits[rateClass][tier] - prevLimit, gPriceRateSteps[rateClass][tier]);
        if (UMOD(gPriceRateLimits[rateClass][tier], gPriceRateSteps[rateClass][tier]) != 0)
            steps++;
        if (steps >= stache)
        {
            value += gPriceRateSteps[rateClass][tier] * stache;
            if (value > PRICE_RATE_MAX)
                value = PRICE_RATE_MAX;
            break;
        }

        value += gPriceRateSteps[rateClass][tier] * steps;
        stache -= steps;

        if (value > PRICE_RATE_MAX)
        {
            value = PRICE_RATE_MAX;
            break;
        }
    }

    value &= ~0xFF;

    if (selling)
    {
        if (price)
        {
            u32 bonus = UDIV(price, 4);

            bonus += UDIV(value * bonus * 2, 100 << 8);
            return bonus;
        }

        return (value >> 8) << 1;
    }

    if (price)
        return price - UDIV(value * price, 100 << 8);
    return value >> 8;
}

/* The discount for the entry under the cursor of the sell list */
void shop_sell_rate_update(struct ShopMenu *menu)
{
    if (IS_ITEM_ENTRY(menu, SHOP_PICK(menu)))
    {
        menu->wearers = WEARERS_BOTH;
        menu->rateClass = gItemTable[menu->entries[SHOP_PICK(menu)]].rateClass;
    }
    else if (IS_PANTS_ENTRY(menu, SHOP_PICK(menu)))
    {
        menu->wearers = gPantsTable[menu->entries[SHOP_PICK(menu)]].wearers;
        menu->rateClass = gPantsTable[menu->entries[SHOP_PICK(menu)]].rateClass;
    }
    else if (IS_BADGE_ENTRY(menu, SHOP_PICK(menu)))
    {
        menu->wearers = WEARERS_BOTH;
        menu->rateClass = gBadgeTable[menu->entries[SHOP_PICK(menu)]].rateClass;
    }

    menu->rate = shop_price(menu, 0, menu->rateClass, menu->wearers, 1);
}

/* Fills the sell list with the bros' items, pants and badges, and what the shop pays for each. */
void shop_sell_list_fill(struct ShopMenu *menu)
{
    s32 fillWord;
    s32 entry;

    fillWord = -1;
    cpu_set(&fillWord, menu->entries, CPU_SET_SRC_FIXED | CPU_SET_32BIT | 0x100 / 4);
    fillWord = -1;
    cpu_set(&fillWord, menu->basePrices, CPU_SET_SRC_FIXED | CPU_SET_32BIT | 0x200 / 4);
    fillWord = -1;
    cpu_set(&fillWord, menu->prices, CPU_SET_SRC_FIXED | CPU_SET_32BIT | 0x200 / 4);

    menu->itemCount = item_list_fill(menu->entries, ITEM_ANYWHERE, BAG_ITEMS);
    menu->pants = menu->entries + menu->itemCount;

    menu->pantsCount = gear_list_fill(GEAR_PANTS, menu->pants, 1);
    menu->badges = menu->pants + menu->pantsCount;
    menu->badgeCount = gear_list_fill(GEAR_BADGES, menu->badges, 1);

    menu->count = menu->badgeCount + (menu->itemCount + menu->pantsCount);
    for (entry = 0; entry < menu->count; entry++)
    {
        if (IS_ITEM_ENTRY(menu, entry))
        {
            const struct ItemEntry *items = gItemTable;

            menu->basePrices[entry] = items[menu->entries[entry]].price;
            menu->prices[entry] = shop_price(menu, items[menu->entries[entry]].price,
                                             items[menu->entries[entry]].rateClass, WEARERS_BOTH, 1);
        }
        else if (IS_PANTS_ENTRY(menu, entry))
        {
            const struct GearRow *pants = gPantsTable;

            menu->basePrices[entry] = pants[menu->entries[entry]].price;
            menu->prices[entry] =
                shop_price(menu, pants[menu->entries[entry]].price, pants[menu->entries[entry]].rateClass,
                           pants[menu->entries[entry]].wearers, 1);
        }
        else if (IS_BADGE_ENTRY(menu, entry))
        {
            const struct GearRow *badges = gBadgeTable;

            menu->basePrices[entry] = badges[menu->entries[entry]].price;
            menu->prices[entry] = shop_price(menu, badges[menu->entries[entry]].price,
                                             badges[menu->entries[entry]].rateClass, WEARERS_BOTH, 1);
        }
    }
}

/* Frame step of the shop's drawing task: the texts that changed, the sprites, then the numbers and icons of
 * the menu */
void shop_draw_task_step(struct Task *task)
{
    struct ShopMenu *menu = (struct ShopMenu *)task->parent;
    u16 *oam = gSys.oamCur;

    if (menu->task.state > SHOP_INIT_SPRITES)
    {
        if (menu->redraw != 0)
            shop_texts_step(menu);

        sprites_step_anims();
        sprites_draw();
        WRITE_OAM_NODES(oam);
        oam = shop_menu_draw(menu, oam);
        gSys.oamCur = oam;
    }
}

bool shop_is_fading(struct ShopMenu *menu)
{
    if (!palette_fade_state(menu->fader))
        return false;
    return true;
}

void shop_fade_out(struct ShopMenu *menu)
{
    palette_fade_start(menu->fader, PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
}

void shop_fade_in(struct ShopMenu *menu)
{
    gSys.palMask = -1;
    palette_fade_start(menu->fader, PALETTE_FADE_IN, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
}

struct Task *shop_draw_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gClassShopDrawTask;
    return task;
}

/* Opens the menu of a shop, for buying (1) or selling (0). */
void shop_open(u32 buying, u32 shop)
{
    struct ShopMenu *menu = heap_new(sizeof(struct ShopMenu), 0, gHeapTagShopMenu, 0);

    shop_menu_init(menu, 8, gHeapTagShopMenu, buying, shop, -2);
}
