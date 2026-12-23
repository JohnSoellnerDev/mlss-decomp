/* agbcc: -fno-builtin */
/* The texts and prices of the shop, the task that draws it, and the credits */

#include "global.h"
#include "struct/palette_fader.h"
#include "struct/shop_menu.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/text_obj.h"
#include "struct/pause_menu.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/spline_path.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_parts.h"
#include "menu/char_menu.h"
#include "menu/item_use.h"
#include "menu/menu_objects.h"
#include "menu/menu_draw.h"
#include "menu/menu_screen.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "system/save_game.h"
#include "text/text_window.h"
#include "menu/shop.h"
#include "system/ram_routines.h"
#include "field/map_loader.h"
#include "scene/scene_obj.h"
#include "system/mt19937.h"
#include "text/text_printer.h"
#include "system/umull_high.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "struct/items.h"
#include "struct/songs.h"
#include "struct/obj_list_head.h"
#include "struct/io_shadow.h"
#include "struct/task.h"
#include "struct/sprite.h"
#include "struct/menu_map.h"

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
                    draw_text(menu->description, 0x1B, 0, 6,
                              gItemTable[menu->entries[SHOP_PICK(menu)]].names[gSys.lang][1], TEXT_NORMAL);
                else if (IS_PANTS_ENTRY(menu, SHOP_PICK(menu)))
                    draw_text(menu->description, 0x1B, 0, 6,
                              gPantsTable[menu->entries[SHOP_PICK(menu)]].names[gSys.lang][1], TEXT_NORMAL);
                else if (IS_BADGE_ENTRY(menu, SHOP_PICK(menu)))
                    draw_text(menu->description, 0x1B, 0, 6,
                              gBadgeTable[menu->entries[SHOP_PICK(menu)]].names[gSys.lang][1], TEXT_NORMAL);
            }
            else if (IS_GEAR_SHOP(menu))
            {
                if (menu->gearList & GEAR_LIST_OPEN)
                {
                    if (GEAR_LIST(menu) != GEAR_PANTS)
                        draw_text(menu->description, 0x1B, 0, 6,
                                  gBadgeTable[SHOP_ENTRY(menu)].names[gSys.lang][1], TEXT_NORMAL);
                    else
                        draw_text(menu->description, 0x1B, 0, 6,
                                  gPantsTable[SHOP_ENTRY(menu)].names[gSys.lang][1], TEXT_NORMAL);
                }
            }
            else
            {
                draw_text(menu->description, 0x1B, 0, 6, gItemTable[SHOP_ENTRY(menu)].names[gSys.lang][1],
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
                    u32 id = menu->entries[pos] & 0x7F;
                    u8 pal = TEXT_NORMAL;

                    if (IS_ITEM_ENTRY(menu, pos))
                        draw_text(menu->list, 0x12, 0x18, i * 11 + 0x10, gItemTable[id].names[*lang][0], pal);
                    else if (IS_PANTS_ENTRY(menu, pos))
                        draw_text(menu->list, 0x12, 0x18, i * 11 + 0x10, gPantsTable[id].names[*lang][0],
                                  pal);
                    else if (IS_BADGE_ENTRY(menu, pos))
                        draw_text(menu->list, 0x12, 0x18, i * 11 + 0x10, gBadgeTable[id].names[*lang][0],
                                  pal);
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
                        u32 id = menu->entries[pos] & 0x7F;
                        u8 pal = TEXT_GOODS;
                        u16 value;

                        if (GEAR_LIST(menu) != GEAR_PANTS)
                        {
                            value = menu->prices[pos];
                            if (((menu->pick & SHOP_CHOSEN) && pos != SHOP_PICK(menu)) ||
                                value > gParty->coins || gParty->badgeCount[id] == 9)
                                pal = TEXT_GOODS_GREYED;
                            draw_text(menu->list, 0x12, 0x18, i * 11, gBadgeTable[id].names[gSys.lang][0],
                                      pal);
                        }
                        else
                        {
                            value = menu->prices[pos];
                            if (((menu->pick & SHOP_CHOSEN) && pos != SHOP_PICK(menu)) ||
                                value > gParty->coins || gParty->pantsCount[id] == 9)
                                pal = TEXT_GOODS_GREYED;
                            draw_text(menu->list, 0x12, 0x18, i * 11, gPantsTable[id].names[gSys.lang][0],
                                      pal);
                        }
                        if (++pos >= menu->count)
                            pos = 0;
                    }
                }
                else
                {
                    draw_text(menu->list, 0x12, 0x1C, 0x1F, texts[menu->shop]->texts[SHOP_TEXT_PANTS],
                              TEXT_GOODS);
                    draw_text(menu->list, 0x12, 0x1C, 0x37, texts[menu->shop]->texts[SHOP_TEXT_BADGES],
                              TEXT_GOODS);
                }
                if (GEAR_LIST(menu) != GEAR_PANTS)
                {
                    if (gParty->bros[menu->statsBro].gear[WORN_BADGE] != GEAR_NONE)
                        draw_text(
                            menu->list, 0x12, 0xD, 0x4D,
                            gBadgeTable[gParty->bros[menu->statsBro].gear[WORN_BADGE]].names[gSys.lang][0],
                            TEXT_ON_BOX);
                }
                else
                {
                    draw_text(menu->list, 0x12, 0xD, 0x4D,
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
                    u32 id = menu->entries[pos] & 0x7F;
                    u8 pal = TEXT_GOODS;
                    u16 value = menu->prices[pos];

                    if (((menu->pick & SHOP_CHOSEN) && pos != SHOP_PICK(menu)) || value > gParty->coins ||
                        gParty->items[id] == 99)
                        pal = TEXT_GOODS_GREYED;
                    draw_text(menu->list, 0x12, 0x18, i * 11 + 0x10, gItemTable[id].names[gSys.lang][0], pal);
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
                draw_text(menu->question, 0x1A, 8, 2, texts[menu->shop]->texts[SHOP_TEXT_WELCOME],
                          TEXT_ON_BOX);
                break;
            case 0:
                if (menu->buying == 0)
                {
                    if (menu->pick & SHOP_CHOSEN)
                        draw_text(menu->question, 0x1A, 8, 2,
                                  texts[menu->shop]->texts[SHOP_TEXT_HOW_MANY_TO_SELL], TEXT_ON_BOX);
                }
                else if (IS_GEAR_SHOP(menu))
                {
                    if (menu->broPick & SHOP_CHOSEN)
                    {
                        u32 n = 0;

                        draw_text(menu->question, 0x1A, 8, 2,
                                  texts[menu->shop]->texts[(menu->gearList * 2 + SHOP_TEXT_WEAR_NOW) & 0x7F],
                                  TEXT_ON_BOX);
                        if (GEAR_LIST(menu) != GEAR_PANTS)
                        {
                            if (!room->together && !room->switching)
                            {
                                if (!ROOM_LUIGI_LEADS(room))
                                    draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                              texts[menu->shop]->texts[SHOP_TEXT_MARIO], TEXT_ON_BOX);
                                else
                                    draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                              texts[menu->shop]->texts[SHOP_TEXT_LUIGI], TEXT_ON_BOX);
                            }
                            else
                            {
                                draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                          texts[menu->shop]->texts[SHOP_TEXT_MARIO], TEXT_ON_BOX);
                                draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                          texts[menu->shop]->texts[SHOP_TEXT_LUIGI], TEXT_ON_BOX);
                            }
                        }
                        else
                        {
                            if ((gPantsTable[SHOP_ENTRY(menu)].wearers & 1) &&
                                (room->together || room->switching || !room->leader))
                                draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                          texts[menu->shop]->texts[SHOP_TEXT_MARIO], TEXT_ON_BOX);
                            if ((gPantsTable[SHOP_ENTRY(menu)].wearers & 2) &&
                                (room->together || room->switching || room->leader))
                                draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                          texts[menu->shop]->texts[SHOP_TEXT_LUIGI], TEXT_ON_BOX);
                        }
                        draw_text(
                            menu->question, 0x1A, n * 0x3E + 3, 0x12,
                            texts[menu->shop]->texts[(menu->gearList * 2 + SHOP_TEXT_KEEP_PANTS) & 0x7F],
                            TEXT_ON_BOX);
                    }
                    else if (menu->pick & SHOP_CHOSEN)
                    {
                        draw_text(menu->question, 0x1A, 8, 2, texts[menu->shop]->texts[SHOP_TEXT_BUY],
                                  TEXT_ON_BOX);
                        draw_text(menu->question, 0x1A, 3, 0x12, texts[menu->shop]->texts[SHOP_TEXT_YES],
                                  TEXT_ON_BOX);
                        draw_text(menu->question, 0x1A, 0x42, 0x12, texts[menu->shop]->texts[SHOP_TEXT_NO],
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
                            icon = 0xFF;
                            if (GEAR_LIST(menu) == 0)
                            {
                                const struct GearRow *row = &gPantsTable[SHOP_ENTRY(menu)];

                                if ((row->wearers >> menu->statsBro) & 1)
                                    icon = row->stat2;
                            }
                            else if (GEAR_LIST(menu) == 1)
                            {
                                icon = gBadgeTable[SHOP_ENTRY(menu)].stat2;
                            }
                            if (icon < 100)
                            {
                                const struct GearEffectText *tiles = gGearEffectTexts;
                                const struct GearEffectText *tile = &tiles[icon];
                                u16 x = tile->icon ? 0x80 : 0x6B;

                                if (icon != icons[GEAR_LIST(menu)])
                                    draw_text(menu->question, 0x1A, x, 0x12, tile->names[gSys.lang][0],
                                              TEXT_ON_BOX);
                            }
                        }
                        if (ids[GEAR_LIST(menu)] != 0xFF && icons[GEAR_LIST(menu)] < 100)
                        {
                            const struct GearEffectText *tiles = gGearEffectTexts;
                            const struct GearEffectText *tile = &tiles[icons[GEAR_LIST(menu)]];
                            u16 x = tile->icon ? 0x18 : 3;

                            draw_text(menu->question, 0x1A, x, 0x12, tile->names[gSys.lang][0], TEXT_ON_BOX);
                        }
                    }
                }
                else if (menu->pick & SHOP_CHOSEN)
                {
                    draw_text(menu->question, 0x1A, 8, 2, texts[menu->shop]->texts[SHOP_TEXT_HOW_MANY],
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
        MEM_FILL(0, menu->textMap, 0x800);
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
   STACHE of whoever can wear it (WEARERS_BOTH: the average of the two bros) and grows with it in five
   steps of a class of its own (gPriceRate...); the shop pays a quarter of the price and twice the percentage on
   top. With price 0 it returns the percentage. */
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
        stache = UDIV(gParty->bros[0].stache + gParty->bros[1].stache, 2);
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
    value = gPriceRateStart[rateClass] << 8;
    for (tier = 0; tier < 5; tier++)
    {
        if (tier != 0)
            prevLimit = gPriceRateLimits[rateClass][tier - 1];
        else
            prevLimit = gPriceRateStart[rateClass] << 8;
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
    menu->pantsCount = gear_list_fill(0, menu->pants, 1);
    menu->badges = menu->pants + menu->pantsCount;
    menu->badgeCount = gear_list_fill(1, menu->badges, 1);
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

/* Frame step of the shop's drawing task: the texts that changed, the sprites, then the numbers and icons of the menu */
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

u8 shop_is_fading(struct ShopMenu *menu)
{
    if (!(u8)palette_fade_state(menu->fader))
        return 0;
    return 1;
}

void shop_fade_out(struct ShopMenu *menu)
{
    palette_fade_start(menu->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
}

void shop_fade_in(struct ShopMenu *menu)
{
    gSys.palMask = -1;
    palette_fade_start(menu->fader, 0, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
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

/* A command of the credits' script: at tick `time`, run `cmd` with as many of the arguments as it takes. */
struct CreditsCue
{
    u16 time; /* 0xFFFF: the end */
    u16 cmd;  /* enum CreditsCommand */
    u16 a;
    u16 b;
    u16 c;
};

enum CreditsCommand
{
    CREDITS_SHOW_SPRITE, /* a: sprite */
    CREDITS_HIDE_SPRITE, /* a: sprite */
    CREDITS_START_MUSIC,
    CREDITS_STOP_MUSIC,
    CREDITS_FADE_MUSIC, /* a: frames */
    CREDITS_FADE_IN, /* a: frames */
    CREDITS_FADE_OUT, /* a: frames */
    CREDITS_NEXT_PICTURE, /* a: frames of the cross-fade between BG1 and BG2 */
    CREDITS_FADE_PALETTES, /* a: frames, b: OBJ rows, c: BG rows */
    CREDITS_START_TEXT,
    CREDITS_STOP_TEXT,
    CREDITS_START_BANDS,
    CREDITS_SWITCH_BANDS, /* between slow and fast */
    CREDITS_STOP_BANDS,
    CREDITS_START_SCROLL,
    CREDITS_STOP_SCROLL,
    CREDITS_LOAD_PICTURE,
    CREDITS_COPY_TILES,
    CREDITS_COPY_BANK, /* a: bank */
    CREDITS_SHOW_BG, /* a: row of gCreditsBgSetups */
    CREDITS_HIDE_BG, /* a: the same */
    CREDITS_WINDOWS_ON,
    CREDITS_WINDOWS_OFF,
    CREDITS_SPRITE_ACTION, /* a: sprite, b: what it does from now on */
    CREDITS_FADE_SPRITE, /* a: sprite, b: bank + 1 and number of the palette it fades to, c: frames */
    CREDITS_FADE_ROW, /* a: palette row, b: palette it fades to, c: frames */
    CREDITS_WAIT_FOR_KEY,
    CREDITS_WINDOW_FOLLOWS_X,
    CREDITS_WINDOWS_FOLLOW_Y,
    CREDITS_BG_PRIORITY, /* a: background, b: priority */
    CREDITS_SPRITE_ANIM, /* a: sprite, b: animation */
    CREDITS_HOLD_SPRITE, /* a: sprite */
    CREDITS_MOVE_SPRITE, /* a: sprite */
    CREDITS_PLAY_SOUND, /* a: sound */
    CREDITS_STOP_SOUND /* a: sound */
};

/* The sprites of the credits that the code treats in a way of their own (places in gCreditsSprites) */
enum CreditsSprite
{
    CREDITS_TITLE,
    CREDITS_FLYER, /* flies along a path and leaves sparks */
    CREDITS_BRO1, /* the two that glide through most of the pictures */
    CREDITS_BRO2,
    CREDITS_CLOUD = 6, /* half transparent, like the next three */
    CREDITS_SHADOW1 = 30,
    CREDITS_SHADOW2 = 32,
    CREDITS_SHADOW3 = 34,
    CREDITS_WAGON = 17, /* how it looks depends on a flag of the story */
    CREDITS_SPRITES = 56
};

/* Credits.blend: the blend that is running */
enum CreditsBlend
{
    CREDITS_NO_BLEND,
    CREDITS_BLEND_FADE_IN,
    CREDITS_BLEND_BG1_OUT, /* BG2 shows instead */
    CREDITS_BLEND_BG2_OUT, /* BG1 shows instead */
    CREDITS_BLEND_FADE_OUT,
    CREDITS_BLEND_END, /* to white, then the game restarts */
    CREDITS_BLEND_BG0_OUT,
    CREDITS_BLEND_SPRITE_IN,
    CREDITS_BLEND_SPRITE_OUT
};

/* Credits.task.state */
enum CreditsState
{
    CREDITS_LOADING, /* the first picture */
    CREDITS_RUNNING,
    CREDITS_WAITING, /* for a key */
    CREDITS_LEAVING
};

/* One sprite of the credits (gCreditsSprites). */
struct CreditsSpriteDef
{
    u16 id;
    u16 withSize;
    u16 anim;
    u8 prio;
    u8 filler7;
    u16 depth;
    u16 paletteShift; /* its palettes are moved up by so many rows */
};

/* A spark of the trail behind sprite 1 */
struct CreditsSpark
{
    u8 x;
    u8 y;
    u8 frames; /* left */
    u8 filler3;
};

struct CreditsBandFlags
{
    u8 on : 1; /* the bands scroll each frame */
    u8 fast : 1;
    u8 onBg1 : 1; /* they are on this layer */
    u8 onBg2 : 2;
    u8 rest : 3;
} __attribute__((packed));

/* Four bands of the picture that scroll at their own speed: BG1's and BG2's offsets of each scanline, which
 * HBlank DMA feeds to the registers */
struct CreditsBands
{
    struct CreditsBandFlags flags;
    u8 filler1;
    u16 top; /* how far the picture has scrolled up */
    s32 scroll[4]; /* per band, 24.8 */
    u16 lines[SCREEN_HEIGHT][4]; /* BG1HOFS, BG1VOFS, BG2HOFS, BG2VOFS */
};

#define CREDITS_SPRITE_DEFS ((const struct CreditsSpriteDef *)gCreditsSprites)
#define CREDITS_PALETTE_SHIFT(i) gCreditsSprites[(i) * 6 + 5]

#define CREDITS_SPARKS 48
#define CREDITS_SPARK_FRAMES 24
#define CREDITS_SPARK_LAST_TILE 0x16 /* they show the tiles 0x12-0x16, one for 6 frames */

/* The names: lines of 30 tiles. Four rows of tiles are ready in the buffer, the first of them is copied to BG0. */
#define CREDITS_TEXT_ROW (30 * 0x20)
#define CREDITS_TEXT_LINES 540
#define CREDITS_LINE_HEIGHT 14

/* The backgrounds that CREDITS_SHOW_BG sets up: rows of four numbers */
#define CREDITS_BG(id) gCreditsBgSetups[(id) * 4] /* 0-3 */
#define CREDITS_BG_X(id) gCreditsBgSetups[(id) * 4 + 1]
#define CREDITS_BG_Y(id) gCreditsBgSetups[(id) * 4 + 2]
#define CREDITS_BG_CONTROL(id) gCreditsBgSetups[(id) * 4 + 3]

enum CreditsBgSetupId
{
    CREDITS_BG_SKY, /* scrolls by itself */
    CREDITS_BG_END = 3, /* shows in the two windows only */
    CREDITS_BG_LAST_TEXT /* in the lower third, in the language */
};

/* The credits after the end of the game: pictures with moving sprites, run by a script (gCreditsScript), and
 * the names that scroll over them */
struct Credits
{
    struct Task task;
    u16 scrolls : 1; /* the picture moves up */
    u16 printsText : 1;
    u16 secondFlight : 1; /* sprite 1 has flown its first path */
    u16 windowFollowsX : 1; /* window 0 opens behind sprite 1 */
    u16 windowsFollowY : 1; /* the windows' edges follow sprite 1 */
    u16 trailPaletteLoaded : 1;
    u16 nextSpark : 6;
    u16 rest12 : 4;
    u16 picture; /* its map */
    u8 filler20[0x22 - 0x20];
    u8 pictureCount; /* odd: the picture is on BG1 */
    u8 blend; /* enum CreditsBlend */
    s16 blendLeft; /* frames */
    u16 blendFrames;
    u16 trailPalette; /* code of the moving palette of sprite 1 (palette_anim_find) */
    u16 spriteAction[CREDITS_SPRITES]; /* what it does now; a number of its own for each sprite */
    u8 filler9A[0x9C - 0x9A];
    s32 spriteX[CREDITS_SPRITES]; /* 24.8 */
    s32 spriteY[CREDITS_SPRITES];
    s32 scrollY; /* 24.8 */
    s32 skyX; /* BG3's scroll, 24.8 */
    u16 textLine; /* the next one to print */
    u16 textWait; /* frames until then */
    u16 tilesSize;
    u8 filler26A[0x26C - 0x26A];
    u8 *tiles; /* of the last picture's text, in the language */
    u8 *banks[4]; /* graphics that the script copies to VRAM */
    u16 *langMap; /* a fifth one: the text's tilemap */
    void *textDriver;
    u8 *textBuf;
    u8 *textTiles; /* textBuf, aligned to 32 bytes */
    struct TextPrinter *printer;
    /* two palettes that fade to other colours */
    u8 fadeRow[2]; /* BG rows, then OBJ rows */
    u16 fadeLeft[2]; /* frames, 0: not in use */
    u16 fadeFrames[2];
    u8 filler29E[0x2A0 - 0x29E];
    u16 *fadeTo[2];
    struct SplinePath path; /* the flight of sprite 1 */
    struct PaletteFader *fader;
    struct MenuMap *map;
    struct Task *drawTask; /* draws the sparks and the sprites (credits_draw_task_step) */
    u16 fadeFrom[2][16];
    u16 tick;
    u8 filler306[0x308 - 0x306];
    struct CreditsCue *cue;
    struct CreditsSpark sparks[CREDITS_SPARKS];
    struct Sprite *sprites[CREDITS_SPRITES];
};

extern const u8 gClassCredits[];

extern struct CreditsBands *gCreditsBands;
extern const u8 gHeapTagCreditsBands[];
extern const u8 gHeapTagCreditsTextRoutine[];
extern const u8 gHeapTagCreditsPrinter[];
extern const u8 gHeapTagCreditsTextTiles[];
extern const u8 gHeapTagCreditsTextMap[];
extern u8 *gCreditsEndTiles[];
extern const u8 gHeapTagCreditsEndTiles[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gHeapTagCreditsBanks[];
extern const u8 gCreditsBank0Gfx[];
extern const u8 gCreditsBank1Gfx[];
extern const u8 gCreditsBank2Gfx[];
extern u8 *gCreditsEndMaps[];
extern u16 gCreditsEndMapSizes[];
extern u16 gCreditsTitleSprites[];
extern u16 gCreditsTileSprites[];
extern u16 gCreditsPaletteSprites[];
extern const u16 gCreditsSprites[]; /* CREDITS_SPRITES times struct CreditsSpriteDef */
extern const u8 gHeapTagCreditsDrawTask[];
extern const u8 gClassCreditsDrawTask[];
extern const u8 gHeapTagCreditsFader[];
extern const u8 gHeapTagCreditsMap[];
extern u16 gCreditsTextScroll;
extern const u8 gCreditsScript[];
extern const s16 gCreditsSpriteStarts[]; /* x and y of each */

static inline struct Task *new_draw_task(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gClassCreditsDrawTask;
    return task;
}

/* Starts the credits: loads their graphics, makes all the sprites and loads the first picture. */
struct Credits *credits_init(struct Credits *credits, u8 kind, const u8 *tag)
{
    u16 *tilemap;
    u16 *p;
    u16 tile;
    s32 row;
    s32 col;
    u32 t;
    u32 g;
    u32 k;
    u32 i;
    u16 loadedRows;
    const u8 *textPalette;
    void (*copy)(const void *, void *, u32);

    task_insert(&credits->task, kind, tag);
    credits->task.vtable = gClassCredits;
    spline_path_clear(&credits->path);
    REG_BUF_DISPCNT = 0;
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty |= 1;
    gSys.maySleep = 1;
    music_stop(0);
    frame_update();
    MEM_FILL(0, credits->sparks, sizeof(credits->sparks));
    gCreditsBands = heap_new(sizeof(struct CreditsBands), 0, gHeapTagCreditsBands, 1);
    gCreditsBands->flags.on = 1;
    STORE_NEW(credits->textDriver,
              heap_new_array((u32)umull_high - (u32)iwram_overlay, 0, gHeapTagCreditsTextRoutine, 1));
    text_printer_init(credits->textDriver, gFonts);
    STORE_NEW(credits->printer, heap_new(sizeof(struct TextPrinter), 0, gHeapTagCreditsPrinter, 1));
    STORE_NEW(credits->textBuf, heap_new_array(4 * CREDITS_TEXT_ROW + 0x1F, 0, gHeapTagCreditsTextTiles, 1));
    credits->textTiles = (u8 *)(((u32)credits->textBuf + 0x1F) & ~0x1F);

    tilemap = heap_new_array(0x800, 1, gHeapTagCreditsTextMap, 1);
    p = tilemap;
    tile = 0xF000;
    for (row = 32; row != 0; row--)
    {
        for (col = 30; col != 0; col--)
            *p++ = tile++;
        p += 2;
    }
    MEM_COPY(tilemap, BG_MAP(31), 0x800);
    if (tilemap != NULL)
        heap_delete_array(tilemap);
    MEM_FILL(0, BG_TILES(2, 0), 0x7800);
    sprites_init(0, 0, 0, 0x80);
    gUnpackMode = NULL;

    credits->tilesSize = read_packed_length(gCreditsEndTiles[gSysLang]);
    STORE_NEW(credits->tiles, heap_new_array(credits->tilesSize, 1, gHeapTagCreditsEndTiles, 1));
    gRamDecompressRoutine(gCreditsEndTiles[gSysLang], credits->tiles);

    STORE_NEW(credits->banks[0], heap_new_array(0xA000, 1, gHeapTagCreditsBanks, 1));
    STORE_NEW(credits->banks[1], credits->banks[0] + 0x2000);
    STORE_NEW(credits->banks[2], credits->banks[1] + 0x2000);
    STORE_NEW(credits->banks[3], credits->banks[2] + 0x2000);
    STORE_NEW(credits->langMap, credits->banks[3] + 0x2000);
    MEM_COPY(gCreditsBank0Gfx, credits->banks[0], 0x400);
    MEM_COPY(gCreditsBank1Gfx, credits->banks[1], 0x1000);
    MEM_COPY(gCreditsBank2Gfx, credits->banks[2], 0xD80);
    MEM_FILL(0x10001, credits->banks[3], 0x800);
    MEM_COPY(gCreditsEndMaps[gSysLang], credits->langMap, gCreditsEndMapSizes[gSysLang]);
    for (t = 0; t < (gCreditsEndMapSizes[gSysLang] >> 1); t++)
    {
        credits->langMap[t] &= 0xFFF; /* palette row 1 */
        credits->langMap[t] |= 0x1000;
    }

    sprite_load_tiles(9, gCreditsTitleSprites[gSys.lang], -1, 1);
    for (g = 1; g < 19; g++)
        sprite_load_tiles(9, gCreditsTileSprites[g], -1, 1);
    loadedRows = 0;
    for (k = 0; k < 2; k++)
        obj_palettes_load(9, gCreditsPaletteSprites[k], 0, 0, 0, &loadedRows, -1);

    for (i = 0; i < CREDITS_SPRITES; i++)
    {
        if (i == 0)
            credits->sprites[0] = sprite_new(9, gCreditsTitleSprites[gSys.lang],
                                             CREDITS_SPRITE_DEFS[0].withSize, -1, -1, -1, -1);
        else
            credits->sprites[i] =
                sprite_new(9, CREDITS_SPRITE_DEFS[i].id, CREDITS_SPRITE_DEFS[i].withSize, -1, -1, -1, -1);
        sprite_set_anim(credits->sprites[i], CREDITS_SPRITE_DEFS[i].anim, -1, NULL, 0);
        credits->sprites[i]->priority.bits.prio0 = CREDITS_SPRITE_DEFS[i].prio;
        credits->sprites[i]->depth = CREDITS_SPRITE_DEFS[i].depth;
        credits->sprites[i]->x = gCreditsSpriteStarts[i * 2];
        credits->sprites[i]->y = gCreditsSpriteStarts[i * 2 + 1];
        credits->spriteX[i] = gCreditsSpriteStarts[i * 2] << 8;
        credits->spriteY[i] = gCreditsSpriteStarts[i * 2 + 1] << 8;
        credits->spriteAction[i] = 0;
    }
    gUnpackMode = decompress_routine_tail;

    STORE_NEW(credits->drawTask, new_draw_task(heap_new(sizeof(struct Task), 0, gHeapTagCreditsDrawTask, 0),
                                               8, gHeapTagCreditsDrawTask));
    credits->drawTask->parent = &credits->task;
    STORE_NEW(credits->fader,
              palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagCreditsFader, 0), 8,
                                 gHeapTagCreditsFader, 8));
    credits->fader->task.parent = &credits->task;
    task_pause(&credits->fader->task);
    STORE_NEW(credits->map, menu_map_init(heap_new(sizeof(struct MenuMap), 0, gHeapTagCreditsMap, 0), 8,
                                          gHeapTagCreditsMap, 0x207, 0, 0, credits->fader));
    copy = MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy);
    textPalette = gTextPalettes;
    if (gSys.gbPlayer)
        textPalette += 0x20;
    copy(textPalette, BG_PALETTE(15), 0x20);
    gSys.bgPalDirty |= 0x8000;
    credits->scrolls = 0;
    credits->printsText = 0;
    credits->windowFollowsX = 0;
    credits->windowsFollowY = 0;
    credits->secondFlight = 0;
    credits->trailPaletteLoaded = 0;
    credits->nextSpark = 0;
    credits->picture = 0x207;
    credits->pictureCount = 0;
    credits->blend = CREDITS_NO_BLEND;
    credits->blendLeft = 0;
    gCreditsTextScroll = 0;
    credits->textLine = 0;
    credits->textWait = 0;
    credits->tick = 0;
    credits->cue = (struct CreditsCue *)gCreditsScript;
    credits->scrollY = 0;
    credits->fadeLeft[1] = 0;
    credits->fadeLeft[0] = 0;
    credits->fadeFrames[1] = 0;
    credits->fadeFrames[0] = 0;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(31);
    return credits;
}

extern u16 gCreditsTextStopped;
extern const u8 gCreditsCueSizes[];
extern const s16 gCreditsFlight1[];
extern const s16 gCreditsFlight2[];
extern const u16 gCreditsBgSetups[];
extern const u16 gCreditsBankTargets[];
extern const u16 gCreditsEndPalette[];
extern const u16 gCreditsEndPaletteBright[];
extern u16 *gCreditsFadePalettes[];
extern u16 *gCreditsFadePalettesBright[];
extern u8 *gCreditsNames[];
extern const u8 gCreditsFireworkBursts[]; /* the step of each animation in which it bursts */

#define SPRITE_ANIM(i, number) sprite_set_anim(credits->sprites[i], number, 0, NULL, 0)
#define SPRITE_ANIM_AFTER(i, before, number)                                             \
    if (credits->sprites[i]->anim == before && credits->sprites[i]->flags.bits.animDone) \
    SPRITE_ANIM(i, number)

#define SE_FIREWORK_RISE 0xC6
#define SE_FIREWORK_BURST 0xC7

/* Frame step of the credits: the blend, the two palette fades, the script, the names, the scrolling and
 * the movement of every sprite. */
void credits_step(struct Credits *credits)
{
    s32 i;
    s32 j;
    s32 k;
    u32 rowDone;

    if (credits->blend != CREDITS_NO_BLEND)
    {
        u32 frac;

        credits->blendLeft--;
        frac = (u8)UDIV(credits->blendLeft << 4, credits->blendFrames);
        switch (credits->blend)
        {
        case CREDITS_BLEND_FADE_IN:
            gBgRequestPtr->evy = frac;
            break;
        case CREDITS_BLEND_BG1_OUT:
            gBgRequestPtr->eva = frac;
            gBgRequestPtr->evb = 16 - frac;
            break;
        case CREDITS_BLEND_BG2_OUT:
        case CREDITS_BLEND_SPRITE_IN:
            gBgRequestPtr->eva = 16 - frac;
            gBgRequestPtr->evb = frac;
            break;
        case CREDITS_BLEND_FADE_OUT:
            gBgRequestPtr->evy = 16 - frac;
            break;
        case CREDITS_BLEND_END:
            gBgRequestPtr->evy = 16 - frac;
            break;
        case CREDITS_BLEND_BG0_OUT:
            gBgRequestPtr->eva = frac;
            gBgRequestPtr->evb = 16 - frac;
        case CREDITS_BLEND_SPRITE_OUT:
            gBgRequestPtr->eva = frac;
            gBgRequestPtr->evb = 16 - frac;
            break;
        }
        if (credits->blendLeft == 0)
        {
            switch (credits->blend)
            {
            case CREDITS_BLEND_FADE_IN:
                break;
            case CREDITS_BLEND_BG1_OUT:
                REG_BUF_DISPCNT &= ~DISPCNT_BG1_ON;
                break;
            case CREDITS_BLEND_BG2_OUT:
                REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
                break;
            case CREDITS_BLEND_FADE_OUT:
                REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON;
                break;
            case CREDITS_BLEND_END:
                restart_game();
                break;
            case CREDITS_BLEND_BG0_OUT:
                REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
                break;
            case CREDITS_BLEND_SPRITE_IN:
                credits->sprites[0]->oam.bits.objMode = OBJ_MODE_NORMAL;
                break;
            }
            credits->blend = CREDITS_NO_BLEND;
            gBgRequestPtr->effect = BLEND_NONE;
        }
    }
    /* the two palette fades: each step mixes the start colours towards the target colours */
    for (j = 0; j < 2; j++)
    {
        if (credits->fadeLeft[j] != 0)
        {
            u32 slot;
            u16 *src;
            u16 *cur;
            u32 steps;
            s32 k;
            u32 len;

            credits->fadeLeft[j]--;
            slot = credits->fadeRow[j];
            src = credits->fadeTo[j];
            cur = credits->fadeFrom[j];
            steps = credits->fadeLeft[j];
            len = credits->fadeFrames[j];
            for (k = 0; k < 16; k++, src++, cur++)
            {
                u32 r1 = *cur & 0x1F;
                u32 g1 = (*cur >> 5) & 0x1F;
                u32 b1 = (*cur >> 10) & 0x1F;
                u32 r2 = *src & 0x1F;
                u32 g2 = (*src >> 5) & 0x1F;
                u32 b2 = (*src >> 10) & 0x1F;
                u32 r;

                r = r2 - UDIV((r2 - r1) * steps, len);
                g2 = g2 - UDIV((g2 - g1) * steps, len);
                b2 = b2 - UDIV((b2 - b1) * steps, len);
                ((u16(*)[16])BG_PLTT_BUF)[slot][k] = r | (g2 << 5) | (b2 << 10);
            }
            if (slot < 16)
            {
                struct Sys *sys = &gSys;

                sys->bgPalDirty |= 1 << slot;
            }
            else
            {
                struct Sys *sys = &gSys;

                sys->objPalDirty |= 1 << (slot - 16);
            }
        }
    }

    switch (credits->task.state)
    {
    case CREDITS_LOADING:
        if (credits->map->phase == 0)
        {
            struct Sys *sys = &gSys;

            sys->palMask = -1;
            credits->picture++;
            menu_map_change(credits->map, credits->picture);
            credits->pictureCount++;
            gBgRequestPtr->effect = BLEND_NONE;
            gBgRequestPtr->win0On = 1;
            WINDOW0_EDGES(0, 0, SCREEN_WIDTH, 0x50);
            WINDOW0_SHOWS(0, 0, 0, 0, 1, 0);
            gBgRequestPtr->win1On = 1;
            WINDOW1_EDGES(0, 0x50, SCREEN_WIDTH, SCREEN_HEIGHT);
            WINDOW1_SHOWS(0, 0, 0, 0, 1, 0);
            OUTSIDE_SHOWS(1, 1, 1, 1, 1, 1);
            task_resume(&credits->fader->task);
            REG_BUF_DISPCNT |=
                DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
            credits->task.state = CREDITS_RUNNING;
        }
        break;
    case CREDITS_RUNNING:
        if (credits->cue->time != 0xFFFF)
        {
            while (credits->tick == credits->cue->time)
            {
                u32 cmd = credits->cue->cmd;

                switch (cmd)
                {
                case CREDITS_SHOW_SPRITE:
                {
                    u32 idx = credits->cue->a;

                    if (idx == CREDITS_WAGON)
                        sprite_set_anim(credits->sprites[CREDITS_WAGON], (1 - GAME_FLAG(0x297)) * 3, 0, NULL,
                                        0);
                    sprite_turn_on(credits->sprites[idx]);
                    credits->sprites[idx]->palMask <<= CREDITS_PALETTE_SHIFT(idx);
                    switch (idx)
                    {
                    case CREDITS_FLYER:
                        if (!credits->secondFlight)
                        {
                            spline_path_start(&credits->path, gCreditsFlight1, 0x12, 0x100);
                            credits->sprites[idx]->y = gCreditsFlight1[1];
                            credits->spriteY[idx] = gCreditsFlight1[1] << 8;
                            credits->trailPalette = palette_anim_find((u32)credits->fader, 0xA012);
                        }
                        else
                        {
                            spline_path_start(&credits->path, gCreditsFlight2, 0xF, 0x100);
                            credits->sprites[idx]->y = gCreditsFlight2[1];
                            credits->spriteY[idx] = gCreditsFlight2[1] << 8;
                            palette_anim_resume(credits->fader, 0);
                        }
                        break;
                    case CREDITS_CLOUD:
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->effect = BLEND_ALPHA;
                        gBgRequestPtr->eva = 6;
                        gBgRequestPtr->evb = 0xB;
                        credits->sprites[idx]->oam.bits.objMode = OBJ_MODE_BLEND;
                        break;
                    case CREDITS_TITLE:
                        BLEND_FROM(0, 0, 0, 0, 0, 0);
                        gBgRequestPtr->effect = BLEND_ALPHA;
                        BLEND_WITH(1, 1, 1, 1, 0, 0);
                        gBgRequestPtr->eva = 0;
                        gBgRequestPtr->evb = 0x10;
                        credits->sprites[idx]->oam.bits.objMode = OBJ_MODE_BLEND;
                        credits->blend = CREDITS_BLEND_SPRITE_IN;
                        credits->blendLeft = credits->blendFrames = 60;
                        break;
                    case CREDITS_SHADOW1:
                    case CREDITS_SHADOW2:
                    case CREDITS_SHADOW3:
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->effect = BLEND_ALPHA;
                        gBgRequestPtr->eva = 0xC;
                        gBgRequestPtr->evb = 0xA;
                        credits->sprites[idx]->oam.bits.objMode = OBJ_MODE_BLEND;
                        break;
                    }
                    break;
                }
                case CREDITS_HIDE_SPRITE:
                    sprite_turn_off(credits->sprites[credits->cue->a]);
                    break;
                case CREDITS_START_MUSIC:
                    music_play(0, SONG_CREDITS, -1);
                    break;
                case CREDITS_STOP_MUSIC:
                    music_stop(0);
                    break;
                case CREDITS_FADE_MUSIC:
                    music_set_volume(0, 0, credits->cue->a);
                    break;
                case CREDITS_FADE_IN:
                    credits->blend = CREDITS_BLEND_FADE_IN;
                    credits->blendLeft = credits->blendFrames = credits->cue->a;
                    break;
                case CREDITS_FADE_OUT:
                    credits->blend = CREDITS_BLEND_FADE_OUT;
                    credits->blendLeft = credits->blendFrames = credits->cue->a;
                    BLEND_FROM(1, 1, 1, 1, 1, 1);
                    gBgRequestPtr->effect = BLEND_DARKEN;
                    gBgRequestPtr->evy = 0;
                    break;
                case CREDITS_NEXT_PICTURE:
                    BLEND_FROM(0, 1, 0, 0, 0, 0);
                    gBgRequestPtr->effect = BLEND_ALPHA;
                    BLEND_WITH(0, 0, 1, 0, 0, 0);
                    if (credits->pictureCount & 1)
                    {
                        gBgRequestPtr->eva = 0x10;
                        gBgRequestPtr->evb = 0;
                        REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
                        credits->blend = CREDITS_BLEND_BG1_OUT;
                    }
                    else
                    {
                        gBgRequestPtr->eva = 0;
                        gBgRequestPtr->evb = 0x10;
                        REG_BUF_DISPCNT |= DISPCNT_BG1_ON;
                        credits->blend = CREDITS_BLEND_BG2_OUT;
                    }
                    credits->blendLeft = credits->blendFrames = credits->cue->a;
                    credits->pictureCount++;
                    break;
                case CREDITS_FADE_PALETTES:
                    palette_fade_start(credits->fader, PALETTE_FADE_OUT, 0, credits->cue->a, credits->cue->c,
                                       credits->cue->b, NULL, NULL);
                    break;
                case CREDITS_START_TEXT:
                    credits->printsText = 1;
                    gCreditsTextStopped = 0;
                    break;
                case CREDITS_STOP_TEXT:
                    credits->printsText = 0;
                    break;
                case CREDITS_START_BANDS:
                    gCreditsBands->flags.on = 1;
                    gCreditsBands->flags.fast = 0;
                    gCreditsBands->flags.onBg1 = 1;
                    gCreditsBands->flags.onBg2 = 1;
                    set_irq_callback(IRQ_SLOT_VBLANK, credits_vblank_irq);
                    break;
                case CREDITS_SWITCH_BANDS:
                    gCreditsBands->flags.fast ^= 1;
                    break;
                case CREDITS_STOP_BANDS:
                    gCreditsBands->flags.on = 0;
                    break;
                case CREDITS_START_SCROLL:
                    credits->scrolls = 1;
                    break;
                case CREDITS_STOP_SCROLL:
                    credits->scrolls = 0;
                    break;
                case CREDITS_LOAD_PICTURE:
                    credits->picture++;
                    menu_map_change(credits->map, credits->picture);
                    break;
                case CREDITS_COPY_TILES:
                    dma_copy_or_queue(credits->tiles, BG_TILES(2, 0), 0x2000, 0x20, 0);
                    break;
                case CREDITS_COPY_BANK:
                {
                    u32 idx = credits->cue->a;

                    dma_copy_or_queue(credits->banks[idx], (void *)(gCreditsBankTargets[idx] + VRAM), 0x1000,
                                      0x20, 0);
                    break;
                }
                case CREDITS_SHOW_BG:
                {
                    u32 bg = CREDITS_BG(credits->cue->a);

                    (&REG_BUF_BG0HOFS)[bg * 2] = CREDITS_BG_X(credits->cue->a);
                    (&REG_BUF_BG0VOFS)[bg * 2] = CREDITS_BG_Y(credits->cue->a);
                    switch (credits->cue->a)
                    {
                    case CREDITS_BG_SKY:
                        credits->skyX = CREDITS_BG_X(CREDITS_BG_SKY) << 8;
                        break;
                    case CREDITS_BG_END:
                        gBgRequestPtr->in0Bg3 = 1;
                        gBgRequestPtr->in1Bg3 = 1;
                        gBgRequestPtr->outBg3 = 0;
                        break;
                    case CREDITS_BG_LAST_TEXT:
                    {
                        struct Sys *sys;
                        MEM_COPY((sys = &gSys, sys->gbPlayer == 0) ? gCreditsEndPalette
                                                                   : gCreditsEndPaletteBright,
                                 BG_PALETTE(1), 0x20);
                        sys->bgPalDirty |= 2;
                        gBgRequestPtr->win0On = 1;
                        WINDOW0_EDGES(0, 0x68, SCREEN_WIDTH, SCREEN_HEIGHT);
                        WINDOW0_SHOWS(0, 0, 0, 0, 1, 0);
                        OUTSIDE_SHOWS(1, 1, 1, 1, 1, 0);
                        break;
                    }
                    }
                    if (bg == 1)
                        gCreditsBands->flags.onBg1 = 0;
                    else if (bg == 2)
                        gCreditsBands->flags.onBg2 = 0;
                    (&REG_BUF_BG0CNT)[bg] = CREDITS_BG_CONTROL(credits->cue->a);
                    REG_BUF_DISPCNT |= DISPCNT_BG0_ON << bg;
                    break;
                }
                case CREDITS_HIDE_BG:
                    REG_BUF_DISPCNT &= ~(DISPCNT_BG0_ON << CREDITS_BG(credits->cue->a));
                    break;
                case CREDITS_WINDOWS_ON:
                    gBgRequestPtr->win0On = 1;
                    gBgRequestPtr->win1On = 1;
                    break;
                case CREDITS_WINDOWS_OFF:
                    gBgRequestPtr->win0On = 0;
                    gBgRequestPtr->win1On = 0;
                    gBgRequestPtr->win0Bottom = 0;
                    gBgRequestPtr->win1Top = SCREEN_HEIGHT;
                    break;
                case CREDITS_SPRITE_ACTION:
                    credits->spriteAction[credits->cue->a] = credits->cue->b;
                    break;
                case CREDITS_FADE_SPRITE:
                    for (k = 0; k < 2; k++)
                    {
                        if (credits->fadeLeft[k] == 0)
                        {
                            u16 a = credits->cue->a;
                            struct Sys *sys;
                            s32 bit;
                            u8 bank;
                            u32 n;

                            for (bit = 0; bit < 16; bit++)
                            {
                                if ((credits->sprites[a]->palMask >> bit) & 1)
                                {
                                    credits->fadeRow[k] = bit + 0x10;
                                    break;
                                }
                            }
                            sys = &gSys;
                            bank = (credits->cue->b >> 12) - 1;
                            n = credits->cue->b & 0xFFF;
                            credits->fadeTo[k] = (sys->gbPlayer == 1 && gSpritePalettes[bank] != NULL)
                                                     ? gSpritePalettesBright[bank][n]
                                                     : gSpritePalettes[bank][n];
                            credits->fadeLeft[k] = credits->fadeFrames[k] = credits->cue->c;
                            MEM_COPY(OBJ_PALETTE(bit), credits->fadeFrom[k], 0x20);
                            break;
                        }
                    }
                    break;
                case CREDITS_FADE_ROW:
                    for (j = 0; j < 2; j++)
                    {
                        if (credits->fadeLeft[j] == 0)
                        {
                            struct Sys *sys;

                            credits->fadeRow[j] = credits->cue->a;
                            credits->fadeTo[j] = (sys = &gSys, sys->gbPlayer == 1)
                                                     ? gCreditsFadePalettesBright[credits->cue->b]
                                                     : gCreditsFadePalettes[credits->cue->b];
                            credits->fadeLeft[j] = credits->fadeFrames[j] = credits->cue->c;
                            MEM_COPY(BG_PALETTE(credits->cue->a), credits->fadeFrom[j], 0x20);
                            break;
                        }
                    }
                    break;
                case CREDITS_WAIT_FOR_KEY:
                    credits->task.state = CREDITS_WAITING;
                    break;
                case CREDITS_WINDOW_FOLLOWS_X:
                    credits->windowFollowsX = 1;
                    break;
                case CREDITS_WINDOWS_FOLLOW_Y:
                    credits->windowsFollowY = 1;
                    break;
                case CREDITS_BG_PRIORITY:
                    switch (credits->cue->a)
                    {
                    case 0:
                        gBgRequestPtr->bg0Prio = credits->cue->b;
                        break;
                    case 1:
                        gBgRequestPtr->bg1Prio = credits->cue->b;
                        break;
                    case 2:
                        gBgRequestPtr->bg2Prio = credits->cue->b;
                        break;
                    case 3:
                        gBgRequestPtr->bg3Prio = credits->cue->b;
                        break;
                    }
                    break;
                case CREDITS_SPRITE_ANIM:
                    sprite_set_anim(credits->sprites[credits->cue->a], credits->cue->b, 0, NULL, 0);
                    break;
                case CREDITS_HOLD_SPRITE:
                    credits->sprites[credits->cue->a]->flags.bits.hold = 1;
                    break;
                case CREDITS_MOVE_SPRITE:
                    credits->sprites[credits->cue->a]->flags.bits.hold = 0;
                    break;
                case CREDITS_PLAY_SOUND:
                    play_sound(credits->cue->a, -1);
                    break;
                case CREDITS_STOP_SOUND:
                    sound_stop_song(credits->cue->a);
                    break;
                }
                credits->cue = (struct CreditsCue *)((u16 *)credits->cue + gCreditsCueSizes[cmd]);
            }
            credits->tick++;
        }
        break;
    case CREDITS_WAITING:
    {
        struct Sys *sys = &gSys;

        if (sys->keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON))
        {
            credits->blend = CREDITS_BLEND_END;
            credits->blendLeft = credits->blendFrames = 120;
            BLEND_FROM(1, 1, 1, 1, 1, 1);
            gBgRequestPtr->effect = BLEND_LIGHTEN;
            gBgRequestPtr->evy = 0;
            credits->task.state = CREDITS_LEAVING;
        }
        break;
    }
    }

    sprites_step_anims();

    /* the names have moved up by a row of tiles */
    rowDone = (gCreditsTextScroll & 0x7FF) == 0;
    if (rowDone)
    {
        MEM_COPY(credits->textTiles + CREDITS_TEXT_ROW, credits->textTiles, CREDITS_TEXT_ROW);
        MEM_COPY(credits->textTiles + 2 * CREDITS_TEXT_ROW, credits->textTiles + CREDITS_TEXT_ROW,
                 CREDITS_TEXT_ROW);
        MEM_COPY(credits->textTiles + 3 * CREDITS_TEXT_ROW, credits->textTiles + 2 * CREDITS_TEXT_ROW,
                 CREDITS_TEXT_ROW);
        MEM_FILL(0, credits->textTiles + 3 * CREDITS_TEXT_ROW, CREDITS_TEXT_ROW);
        MEM_COPY(credits->textTiles, (void *)((gCreditsTextScroll >> 11) * CREDITS_TEXT_ROW + VRAM + 0x8000),
                 CREDITS_TEXT_ROW);
    }

    if (credits->printsText && credits->textLine < CREDITS_TEXT_LINES)
    {
        if (credits->textWait == 0)
        {
            u8 *p = gCreditsNames[credits->textLine];

            /* FF 01: stop for so many frames, FF 02: fade out in so many frames */
            if (p[0] == 0xFF && p[1] != 0)
            {
                switch (p[1])
                {
                case 1:
                    gCreditsTextStopped = 1;
                    credits->textWait = p[2] | (p[3] << 8);
                    break;
                case 2:
                {
                    u8 *q;

                    credits->blend = CREDITS_BLEND_BG0_OUT;
                    q = gCreditsNames[credits->textLine];
                    credits->blendLeft = credits->blendFrames = q[2] | (q[3] << 8);
                    BLEND_FROM(1, 0, 0, 0, 0, 0);
                    gBgRequestPtr->effect = BLEND_ALPHA;
                    BLEND_WITH(0, 1, 1, 1, 1, 0);
                    gBgRequestPtr->eva = 0x10;
                    gBgRequestPtr->evb = 0;
                    break;
                }
                }
                credits->textLine++;
            }
            else
            {
                u8 line = (gCreditsTextScroll >> 8) & 7;
                u8 rows = 0;

                do
                {
                    text_printer_setup(credits->printer, credits->textTiles, 0x1E, 8, 0, 0, 1, 4, 6, 5);
                    text_set_string(credits->printer, 0, line + 7, gCreditsNames[credits->textLine]);
                    TEXT_PRINT_ALL(credits->printer);
                    credits->textLine++;
                    rows++;
                    line += 7;
                } while ((line & 7) + 7 <= 7);
                credits->textWait = rows * CREDITS_LINE_HEIGHT;
            }
        }
        credits->textWait--;
    }

    if (gCreditsBands->flags.on && (REG_BUF_DISPCNT & DISPCNT_BG3_ON))
    {
        s32 v = credits->skyX;

        REG_BUF_BG3HOFS = v / 256;
        credits->skyX = v - 0x80;
    }

    if (credits->scrolls)
    {
        /* The picture and all that belongs to it move up a pixel a frame, for one screen. */
        credits->scrollY += 0x100;
        REG_BUF_BG0VOFS = credits->scrollY / 256;
        REG_BUF_BG1VOFS = credits->scrollY / 256;
        REG_BUF_BG2VOFS = credits->scrollY / 256;
        REG_BUF_BG3VOFS = credits->scrollY / 256;
        gCreditsBands->top = credits->scrollY / 256;
        if (credits->scrollY == SCREEN_HEIGHT << 8)
        {
            REG_DMA0CNT_H = 0;
            set_irq_callback(IRQ_SLOT_VBLANK, NULL);
        }
    }

    for (i = 0; i < CREDITS_SPRITES; i++)
    {
        s32 dx;
        s32 dy;

        if (credits->sprites[i]->flags.bits.hidden)
            continue;
        dx = 0;
        dy = 0;
        switch (i)
        {
        case CREDITS_TITLE:
            break;
        case CREDITS_FLYER:
        {
            s32 k;

            if (!credits->trailPaletteLoaded && credits->sprites[i]->loadFlags.bits.palReady == 0)
            {
                palette_anim_start(credits->fader, 0, credits->trailPalette, 0x11, 0xFFFF, 0xFFFF);
                credits->trailPaletteLoaded = 1;
            }
            if (spline_path_step(&credits->path, &credits->spriteX[CREDITS_FLYER],
                                 &credits->spriteY[CREDITS_FLYER]) == 0)
            {
                palette_anim_pause(credits->fader, 0);
                sprite_turn_off(credits->sprites[CREDITS_FLYER]);
                credits->secondFlight = 1;
            }
            if (credits->windowFollowsX && credits->spriteX[CREDITS_FLYER] >= 0)
            {
                gBgRequestPtr->win0Left = credits->spriteX[CREDITS_FLYER] >> 8;
                if (gBgRequestPtr->win0Left > 0xE5)
                {
                    gBgRequestPtr->win0Left = SCREEN_WIDTH;
                    credits->windowFollowsX = 0;
                }
            }
            if (credits->windowsFollowY)
            {
                if (!credits->secondFlight)
                {
                    if (credits->spriteY[CREDITS_FLYER] <= 0x5C00)
                    {
                        gBgRequestPtr->win0Bottom = credits->spriteY[CREDITS_FLYER] / 256 - 12;
                        if (gBgRequestPtr->win0Bottom <= 0x10)
                        {
                            gBgRequestPtr->win0Bottom = 0x10;
                            credits->windowsFollowY = 0;
                        }
                        gBgRequestPtr->win1Top = SCREEN_HEIGHT - gBgRequestPtr->win0Bottom;
                    }
                }
                else if (credits->spriteY[CREDITS_FLYER] > 0xBFF)
                {
                    gBgRequestPtr->win0Bottom = credits->spriteY[CREDITS_FLYER] / 256 - 12;
                    if (gBgRequestPtr->win0Bottom > 0x4F)
                    {
                        gBgRequestPtr->win0Bottom = 0x50;
                        credits->windowsFollowY = 0;
                    }
                    gBgRequestPtr->win1Top = SCREEN_HEIGHT - gBgRequestPtr->win0Bottom;
                }
            }
            if (credits->sprites[i]->flags.bits.hidden)
                break;
            for (k = 1; k >= 0; k--)
            {
                s16 gx = credits->spriteX[CREDITS_FLYER] / 256 - 12 + (u32)rand_below(16, mt19937_next());
                s16 gy = credits->spriteY[CREDITS_FLYER] / 256 - 28 + (u32)rand_below(16, mt19937_next());

                if (gx >= -7 && gx < SCREEN_WIDTH && gy > -8 && gy < SCREEN_HEIGHT)
                {
                    credits->sparks[credits->nextSpark].x = gx;
                    credits->sparks[credits->nextSpark].y = gy;
                    credits->sparks[credits->nextSpark].frames = CREDITS_SPARK_FRAMES;
                    if (++credits->nextSpark >= CREDITS_SPARKS)
                        credits->nextSpark = 0;
                }
            }
            break;
        }
        case CREDITS_BRO1:
            switch (credits->spriteAction[i])
            {
            case 0:
                credits->spriteX[i] -= 0x40;
                break;
            case 1:
                SPRITE_ANIM_AFTER(i, 3, 0);
                break;
            case 2:
                if (credits->sprites[i]->anim == 0)
                    SPRITE_ANIM(i, 3);
                break;
            case 3:
                credits->spriteX[i] -= 0x40;
                credits->spriteY[i] += 0x19;
                break;
            case 4:
                credits->spriteX[i] += 0x80;
                credits->spriteY[i] -= 0x33;
                break;
            case 5:
                break;
            case 6:
                switch (credits->sprites[i]->anim)
                {
                case 0:
                case 1:
                case 2:
                case 3:
                    SPRITE_ANIM(i, 4);
                    credits->sprites[i]->flags.bits.mode = ANIM_HOLD_LAST;
                    break;
                case 4:
                    if (!gCreditsBands->flags.on)
                        credits->spriteX[i] -= 0x80;
                    credits->spriteY[i] += 0x40;
                    if (credits->spriteY[i] > 0x77FF)
                        sprite_turn_off(credits->sprites[i]);
                    break;
                }
                break;
            }
            break;
        case CREDITS_BRO2:
            switch (credits->spriteAction[i])
            {
            case 0:
                credits->spriteX[i] -= 0x40;
                break;
            case 1:
                SPRITE_ANIM_AFTER(i, 3, 0);
                break;
            case 2:
                if (credits->sprites[i]->anim == 0)
                    SPRITE_ANIM(i, 3);
                break;
            case 3:
                credits->spriteX[i] -= 0x40;
                credits->spriteY[i] += 0x19;
                break;
            case 4:
                credits->spriteX[i] += 0x80;
                credits->spriteY[i] -= 0x33;
                break;
            case 5:
                switch (credits->sprites[i]->anim)
                {
                case 0:
                case 1:
                case 2:
                case 3:
                    SPRITE_ANIM(i, 4);
                    credits->spriteX[i] += 0x2F00;
                    break;
                case 4:
                    if (credits->sprites[i]->flags.bits.animDone)
                        SPRITE_ANIM(i, 5);
                    break;
                case 5:
                    credits->spriteY[i] += 0x100;
                    if (credits->spriteY[i] > 0x77FF)
                    {
                        SPRITE_ANIM(i, 6);
                        credits->sprites[i]->flags.bits.mode = ANIM_VANISH;
                    }
                    break;
                case 6:
                    credits->spriteX[i] += 0x80;
                    if (credits->spriteX[i] > 0xF7FF)
                        sprite_turn_off(credits->sprites[i]);
                    break;
                }
                break;
            }
            break;
        case 4:
            credits->spriteX[i] += 0x80;
            break;
        case 5:
            credits->spriteX[i] += 0x80;
            break;
        case 6:
            credits->spriteX[i] += 0x80;
            break;
        case 7:
            credits->spriteX[i] += 0x80;
            break;
        case 8: /* flags that come in from the edges */
            if (credits->spriteY[i] <= 0x17FF)
                credits->spriteY[i] += 0x40;
            dy = -credits->scrollY;
            break;
        case 9:
        case 10:
            if (credits->spriteX[i] <= 0x7FF)
                credits->spriteX[i] += 0x40;
            dy = -credits->scrollY;
            break;
        case 11:
        case 12:
            if (credits->spriteX[i] > 0xE800)
                credits->spriteX[i] -= 0x40;
            dy = -credits->scrollY;
            break;
        case 15:
            credits->spriteX[i] += 0x80;
            if (credits->spriteAction[i] == 1)
                credits->spriteX[i] += 0x100;
            break;
        case 16:
            credits->spriteX[i] += 0x80;
            break;
        case 21:
        case 22:
        case 23:
        case 24:
        case 25:
            credits->spriteX[i] += 0x80;
            break;
        case 26:
        case 27:
            credits->spriteX[i] += 0x80;
            break;
        case 28:
            switch (credits->spriteAction[i])
            {
            case 0:
                credits->spriteX[i] += 0x80;
                break;
            case 1:
                credits->spriteX[i] += 0x80;
                if (credits->sprites[i]->anim == 0)
                    SPRITE_ANIM(i, 1);
                else if (credits->sprites[i]->anim == 1)
                {
                    if (credits->sprites[i]->flags.bits.animDone)
                        SPRITE_ANIM(i, 2);
                }
                else if (credits->sprites[i]->anim == 2)
                    credits->spriteX[i] += 0x80;
                break;
            case 2:
                if (credits->sprites[i]->anim == 2)
                    SPRITE_ANIM(i, 3);
                else if (credits->sprites[i]->anim == 3 && credits->sprites[i]->flags.bits.animDone)
                {
                    SPRITE_ANIM(i, 4);
                    credits->sprites[i]->oam.bits.objMode = OBJ_MODE_BLEND;
                    BLEND_FROM(0, 0, 0, 0, 0, 0);
                    gBgRequestPtr->effect = BLEND_ALPHA;
                    BLEND_WITH(1, 1, 1, 1, 0, 0);
                    gBgRequestPtr->eva = 0x10;
                    gBgRequestPtr->evb = 0;
                    credits->blend = CREDITS_BLEND_SPRITE_OUT;
                    credits->blendLeft = credits->blendFrames = 60;
                }
                break;
            }
            break;
        case 39: /* the crowd */
        case 40:
        case 41:
        case 42:
        case 43:
        case 44:
        case 45:
        case 46:
        case 47:
        case 48:
        case 49:
        case 50:
        case 51:
        case 52:
        case 53:
        case 54:
            dy = -credits->scrollY;
            break;
        case 55:
            break;
        case 29:
        case 31:
        case 33:
            credits->spriteX[i] += 0x100;
            break;
        case 30:
        case 32:
        case 34:
            credits->spriteX[i] += 0x100;
            break;
        case 35: /* fireworks: they rise and burst */
        case 36:
        case 37:
        case 38:
            if (credits->sprites[i]->anim != 0)
            {
                if (credits->sprites[i]->animTime / 16 == 1)
                    play_sound(SE_FIREWORK_RISE, -1);
                else if (credits->sprites[i]->animTime / 16 ==
                         gCreditsFireworkBursts[credits->sprites[i]->anim - 1])
                    play_sound(SE_FIREWORK_BURST, -1);
                if (credits->sprites[i]->flags.bits.animDone)
                    SPRITE_ANIM(i, 0);
            }
            dy = -credits->scrollY;
            break;
        case 17:
            credits->spriteX[i] += 0x80;
            if (credits->spriteAction[i] == 1)
            {
                struct Sprite *s = credits->sprites[i];

                if (s->anim == 0 || s->anim == 3)
                    sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
                else if ((s->anim == 1 || s->anim == 4) && s->flags.bits.animDone)
                    sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
            }
            break;
        case 18:
        case 19:
        case 20:
            credits->spriteX[i] += 0x80;
            switch (credits->spriteAction[i])
            {
            case 0:
                credits->spriteX[i] -= 0x100;
                break;
            case 1:
            {
                struct Sprite *s = credits->sprites[i];
                u8 m = s->anim % 3u;

                if (m == 0)
                    sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
                else if (m == 1)
                {
                    credits->spriteY[i] += 0x40;
                    if (s->flags.bits.animDone)
                    {
                        sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
                        credits->sprites[i]->depth = 0;
                    }
                }
                else if (m == 2)
                    credits->spriteX[i] += 0x100;
                break;
            }
            }
            break;
        case 13:
            switch (credits->spriteAction[i])
            {
            case 1:
                break;
            case 0:
                credits->spriteX[i] -= 0x40;
                break;
            case 2:
                credits->spriteX[i] += 0x80;
                if (credits->sprites[i]->anim == 0)
                    SPRITE_ANIM(i, 1);
                else
                    SPRITE_ANIM_AFTER(i, 1, 2);
                break;
            }
            break;
        case 14:
            switch (credits->spriteAction[i])
            {
            case 0:
                credits->spriteX[i] += 0xC0;
                break;
            case 1:
                if (credits->sprites[i]->anim == 0)
                    SPRITE_ANIM(i, 1);
                SPRITE_ANIM_AFTER(i, 1, 2);
                break;
            case 2:
                if (credits->sprites[i]->anim == 2)
                    SPRITE_ANIM(i, 3);
                SPRITE_ANIM_AFTER(i, 3, 0);
                break;
            case 3:
                credits->spriteX[i] += 0x80;
                if (credits->sprites[i]->anim == 0)
                    SPRITE_ANIM(i, 4);
                break;
            }
            break;
        }
        credits->sprites[i]->x = (credits->spriteX[i] + dx) / 256;
        credits->sprites[i]->y = (credits->spriteY[i] + dy) / 256;
    }
}

extern u8 gCreditsBandEnds[];

/* Draws the credits' sprites, and one for each spark that has frames left. */
void credits_draw_task_step(struct Task *task)
{
    struct Credits *credits = (struct Credits *)task->parent;
    u16 *oamPos;
    struct ObjListHead *list;
    struct CreditsSpark *spark;
    struct OamNode *sprite;
    s32 i;

    sprites_draw();
    oamPos = gSys.oamCur;
    spark = credits->sparks;
    list = &gObjLists;
    sprite = list->oamCur;
    for (i = 0; i < CREDITS_SPARKS; i++, spark++)
    {
        if (spark->frames != 0)
        {
            spark->frames--;
            sprite->attr0 = spark->y;
            sprite->attr1 = spark->x;
            sprite->attr2 = (CREDITS_SPARK_LAST_TILE - spark->frames / 6) | 0x1000;
            sprite->attr3 = 0;
            sprite->key = 1;
            sprite = sprite->next;
        }
    }
    list->oamCur = sprite;
    WRITE_OAM_NODES(oamPos);
    gSys.oamCur = oamPos;
}

/* Interrupt of the credits: moves the names and the bands, and starts the HBlank DMA that gives BG1 and
 * BG2 their offsets on each scanline. */
void credits_vblank_irq(void)
{
    u8 scanline;
    s32 band;
    u16 *row;
    u16 bg1Hofs;
    u16 bg2Hofs;
    u16 bandScroll;
    s16 bandEnd;
    vu32 *dma;

    /* the names move up by half a pixel a frame */
    if (gCreditsTextStopped == 0)
    {
        gCreditsTextScroll += 0x80;
        REG_BUF_BG0VOFS = (*(vu16 *)&gCreditsTextScroll >> 8) - 0x90;
    }
    REG_DMA0CNT_H = 0;
    if (gCreditsBands->flags.on)
    {
        if (!gCreditsBands->flags.fast)
        {
            gCreditsBands->scroll[0] -= 0x40;
            gCreditsBands->scroll[1] -= 0x20;
        }
        else
        {
            gCreditsBands->scroll[0] -= 0x80;
            gCreditsBands->scroll[1] -= 0x40;
            gCreditsBands->scroll[2] -= 0x80;
            gCreditsBands->scroll[3] -= 0x100;
        }
    }
    scanline = 0;
    row = gCreditsBands->lines[0];
    for (band = 0; band < 4; band++)
    {
        bandScroll = gCreditsBands->scroll[band] / 256;
        bg1Hofs = !gCreditsBands->flags.onBg1 ? REG_BUF_BG1HOFS : bandScroll;
        bg2Hofs = !gCreditsBands->flags.onBg2 ? REG_BUF_BG2HOFS : bandScroll;
        bandEnd = (gCreditsBandEnds + 1)[band] - gCreditsBands->top;
        for (; scanline <= bandEnd; scanline++, row += 4)
        {
            row[0] = bg1Hofs;
            row[1] = REG_BUF_BG1VOFS;
            row[2] = bg2Hofs;
            row[3] = REG_BUF_BG2VOFS;
        }
    }
    for (; scanline < SCREEN_HEIGHT; scanline++, row += 4)
    {
        row[0] = REG_BUF_BG1HOFS;
        row[1] = REG_BUF_BG1VOFS;
        row[2] = REG_BUF_BG2HOFS;
        row[3] = REG_BUF_BG2VOFS;
    }
    REG_BG1HOFS = gCreditsBands->lines[0][0];
    REG_BG1VOFS = gCreditsBands->lines[0][1];
    REG_BG2HOFS = gCreditsBands->lines[0][2];
    REG_BG2VOFS = gCreditsBands->lines[0][3];
    dma = &REG_DMA0SAD;
    dma[0] = (u32)gCreditsBands->lines[1];
    dma[1] = (u32)&REG_BG1HOFS;
    dma[2] = 0xA6600002;
}

void credits_destroy(struct Credits *credits, u32 taskKind)
{
    credits->task.vtable = gClassCredits;
    sprites_free();
    heap_delete(credits->textDriver);
    heap_delete(credits->printer);
    if (credits->textBuf != NULL)
    {
        heap_delete_array(credits->textBuf);
    }
    heap_delete(gCreditsBands);
    if (credits->fader != NULL)
    {
        palette_fader_destroy(credits->fader, 3);
    }
    if (credits->map != NULL)
    {
        menu_map_destroy(credits->map, 3);
    }
    if (credits->drawTask != NULL)
    {
        task_remove(credits->drawTask, 3);
    }
    task_remove(&credits->task, taskKind);
}

struct Task *credits_draw_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gClassCreditsDrawTask;
    return task;
}
