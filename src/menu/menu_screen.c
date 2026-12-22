/* agbcc: -fno-builtin */
/* The shop screen (list, views and values) and the credits. */

#include "global.h"
#include "struct/palette_fader.h"
#include "struct/shop_menu.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/text_obj.h"
#include "struct/pause_menu.h"
#include "struct/tile_info.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/spline_path.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_parts.h"
#include "menu/char_menu.h"
#include "menu/item_use.h"
#include "menu/menu_objects.h"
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
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/io_shadow.h"
#include "struct/task.h"
#include "struct/sprite.h"
#include "struct/menu_map.h"

extern const u8 gHeapTagShopMenu[];

/* An 8-byte gGearEffectTexts entry. */

/* One language's strings for a menu screen (an entry of gCastleItemShopTexts..D). */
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

    if (menu->redraw == 1)
    {
        struct ShopTexts *texts[4] = { gCastleItemShopTexts[gSys.lang], gCastleGearShopTexts[gSys.lang],
                                       gFungitownItemShopTexts[gSys.lang],
                                       gFungitownGearShopTexts[gSys.lang] };

        if (menu->redrawStep != 1)
        {
            MEM_FILL(0, menu->description, 0xA20);
            if (menu->buying == 0)
            {
                if ((menu->pick & 0x7F) < menu->itemCount)
                    draw_text(menu->description, 0x1B, 0, 6,
                              gItemTable[menu->entries[menu->pick & 0x7F]].names[gSys.lang][1], 1);
                else if (menu->itemCount <= (menu->pick & 0x7F) &&
                         (menu->pick & 0x7F) < menu->itemCount + menu->pantsCount && menu->pantsCount != 0)
                    draw_text(menu->description, 0x1B, 0, 6,
                              gPantsTable[menu->entries[menu->pick & 0x7F]].names[gSys.lang][1], 1);
                else if (menu->itemCount + menu->pantsCount <= (menu->pick & 0x7F) &&
                         (menu->pick & 0x7F) < menu->count && menu->badgeCount != 0)
                    draw_text(menu->description, 0x1B, 0, 6,
                              gBadgeTable[menu->entries[menu->pick & 0x7F]].names[gSys.lang][1], 1);
            }
            else if (menu->shop & 1)
            {
                if (menu->gearList & 0x80)
                {
                    if (menu->gearList & 0x7F)
                        draw_text(menu->description, 0x1B, 0, 6,
                                  gBadgeTable[menu->entries[menu->pick & 0x7F] & 0x7F].names[gSys.lang][1],
                                  1);
                    else
                        draw_text(menu->description, 0x1B, 0, 6,
                                  gPantsTable[menu->entries[menu->pick & 0x7F] & 0x7F].names[gSys.lang][1],
                                  1);
                }
            }
            else
            {
                draw_text(menu->description, 0x1B, 0, 6,
                          gItemTable[menu->entries[menu->pick & 0x7F] & 0x7F].names[gSys.lang][1], 1);
            }
            dma_copy_or_queue(menu->description, menu->description - TEXT_VRAM_BASE(menu), 0xA20, 0x20, 0);
        }
        if (menu->redrawStep != 2)
        {
            MEM_FILL(0, menu->list, 0x18C0);
            if (menu->buying == 0)
            {
                s32 pos;
                s32 i;
                u8 *lang;

                pos = (menu->pick & 0x7F) - menu->row;
                if (pos < 0)
                    pos = menu->count + (menu->pick & 0x7F) - menu->row;
                for (i = 0, lang = &gSysLang; i < (menu->count < 6 ? menu->count : 6); i++)
                {
                    u32 id = menu->entries[pos] & 0x7F;
                    u8 pal = 1;

                    if (pos < menu->itemCount)
                        draw_text(menu->list, 0x12, 0x18, i * 11 + 0x10, gItemTable[id].names[*lang][0], pal);
                    else if (menu->itemCount <= pos && pos < menu->itemCount + menu->pantsCount &&
                             menu->pantsCount != 0)
                        draw_text(menu->list, 0x12, 0x18, i * 11 + 0x10, gPantsTable[id].names[*lang][0],
                                  pal);
                    else if (menu->itemCount + menu->pantsCount <= pos && pos < menu->count &&
                             menu->badgeCount != 0)
                        draw_text(menu->list, 0x12, 0x18, i * 11 + 0x10, gBadgeTable[id].names[*lang][0],
                                  pal);
                    if (++pos >= menu->count)
                        pos = 0;
                }
            }
            else if (menu->shop & 1)
            {
                if (menu->gearList & 0x80)
                {
                    s32 pos;
                    s32 i;

                    pos = (menu->pick & 0x7F) - menu->row;
                    if (pos < 0)
                        pos = menu->count + (menu->pick & 0x7F) - menu->row;
                    for (i = 0; i < (menu->count < 6 ? menu->count : 6); i++)
                    {
                        u32 id = menu->entries[pos] & 0x7F;
                        u8 pal = 9;
                        u16 value;

                        if (menu->gearList & 0x7F)
                        {
                            value = menu->prices[pos];
                            if (((menu->pick & 0x80) && pos != (menu->pick & 0x7F)) ||
                                value > gParty->coins || gParty->badgeCount[id] == 9)
                                pal = 0xB;
                            draw_text(menu->list, 0x12, 0x18, i * 11, gBadgeTable[id].names[gSys.lang][0],
                                      pal);
                        }
                        else
                        {
                            value = menu->prices[pos];
                            if (((menu->pick & 0x80) && pos != (menu->pick & 0x7F)) ||
                                value > gParty->coins || gParty->pantsCount[id] == 9)
                                pal = 0xB;
                            draw_text(menu->list, 0x12, 0x18, i * 11, gPantsTable[id].names[gSys.lang][0],
                                      pal);
                        }
                        if (++pos >= menu->count)
                            pos = 0;
                    }
                }
                else
                {
                    draw_text(menu->list, 0x12, 0x1C, 0x1F, texts[menu->shop]->texts[15], 9);
                    draw_text(menu->list, 0x12, 0x1C, 0x37, texts[menu->shop]->texts[16], 9);
                }
                if (menu->gearList & 0x7F)
                {
                    if (gParty->bros[menu->statsBro].gear[WORN_BADGE] != GEAR_NONE)
                        draw_text(
                            menu->list, 0x12, 0xD, 0x4D,
                            gBadgeTable[gParty->bros[menu->statsBro].gear[WORN_BADGE]].names[gSys.lang][0],
                            5);
                }
                else
                {
                    draw_text(menu->list, 0x12, 0xD, 0x4D,
                              gPantsTable[gParty->bros[menu->statsBro].gear[WORN_PANTS]].names[gSys.lang][0],
                              5);
                }
            }
            else
            {
                s32 pos;
                s32 i;

                pos = (menu->pick & 0x7F) - menu->row;
                if (pos < 0)
                    pos = menu->count + (menu->pick & 0x7F) - menu->row;
                for (i = 0; i < (menu->count < 6 ? menu->count : 6); i++)
                {
                    u32 id = menu->entries[pos] & 0x7F;
                    u8 pal = 9;
                    u16 value = menu->prices[pos];

                    if (((menu->pick & 0x80) && pos != (menu->pick & 0x7F)) || value > gParty->coins ||
                        gParty->items[id] == 0x63)
                        pal = 0xB;
                    draw_text(menu->list, 0x12, 0x18, i * 11 + 0x10, gItemTable[id].names[gSys.lang][0], pal);
                    if (++pos >= menu->count)
                        pos = 0;
                }
            }
            dma_copy_or_queue(menu->list, menu->list - TEXT_VRAM_BASE(menu), 0x18C0, 0x20, 0);
        }
        if (menu->redrawStep != 1)
        {
            MEM_FILL(0, menu->question, 0xD00);
            switch (menu->greeting)
            {
            case 1:
                draw_text(menu->question, 0x1A, 8, 2, texts[menu->shop]->texts[8], 5);
                break;
            case 0:
                if (menu->buying == 0)
                {
                    if (menu->pick & 0x80)
                        draw_text(menu->question, 0x1A, 8, 2, texts[menu->shop]->texts[3], 5);
                }
                else if (menu->shop & 1)
                {
                    if (menu->broPick & 0x80)
                    {
                        u32 n = 0;

                        draw_text(menu->question, 0x1A, 8, 2,
                                  texts[menu->shop]->texts[(menu->gearList * 2 + 4) & 0x7F], 5);
                        if (menu->gearList & 0x7F)
                        {
                            if (!room->together && !room->switching)
                            {
                                if (!ROOM_LUIGI_LEADS(room))
                                    draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                              texts[menu->shop]->texts[13], 5);
                                else
                                    draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                              texts[menu->shop]->texts[14], 5);
                            }
                            else
                            {
                                draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                          texts[menu->shop]->texts[13], 5);
                                draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                          texts[menu->shop]->texts[14], 5);
                            }
                        }
                        else
                        {
                            if ((gPantsTable[menu->entries[menu->pick & 0x7F] & 0x7F].wearers & 1) &&
                                (room->together || room->switching || !room->leader))
                                draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                          texts[menu->shop]->texts[13], 5);
                            if ((gPantsTable[menu->entries[menu->pick & 0x7F] & 0x7F].wearers & 2) &&
                                (room->together || room->switching || room->leader))
                                draw_text(menu->question, 0x1A, n++ * 0x3E + 3, 0x12,
                                          texts[menu->shop]->texts[14], 5);
                        }
                        draw_text(menu->question, 0x1A, n * 0x3E + 3, 0x12,
                                  texts[menu->shop]->texts[(menu->gearList * 2 + 5) & 0x7F], 5);
                    }
                    else if (menu->pick & 0x80)
                    {
                        draw_text(menu->question, 0x1A, 8, 2, texts[menu->shop]->texts[0], 5);
                        draw_text(menu->question, 0x1A, 3, 0x12, texts[menu->shop]->texts[11], 5);
                        draw_text(menu->question, 0x1A, 0x42, 0x12, texts[menu->shop]->texts[12], 5);
                    }
                    else
                    {
                        u8 ids[2] = { gParty->bros[menu->statsBro].gear[WORN_PANTS],
                                      gParty->bros[menu->statsBro].gear[WORN_BADGE] };
                        u8 icons[2] = { gPantsTable[gParty->bros[menu->statsBro].gear[WORN_PANTS]].stat2,
                                        gBadgeTable[gParty->bros[menu->statsBro].gear[WORN_BADGE]].stat2 };
                        u32 icon;

                        if (menu->gearList & 0x80)
                        {
                            icon = 0xFF;
                            if ((menu->gearList & 0x7F) == 0)
                            {
                                const struct GearRow *row =
                                    &gPantsTable[menu->entries[menu->pick & 0x7F] & 0x7F];

                                if ((row->wearers >> menu->statsBro) & 1)
                                    icon = row->stat2;
                            }
                            else if ((menu->gearList & 0x7F) == 1)
                            {
                                icon = gBadgeTable[menu->entries[menu->pick & 0x7F] & 0x7F].stat2;
                            }
                            if (icon < 100)
                            {
                                const struct GearEffectText *tiles = gGearEffectTexts;
                                const struct GearEffectText *tile = &tiles[icon];
                                u16 x = tile->icon ? 0x80 : 0x6B;

                                if (icon != icons[menu->gearList & 0x7F])
                                    draw_text(menu->question, 0x1A, x, 0x12, tile->names[gSys.lang][0], 5);
                            }
                        }
                        if (ids[menu->gearList & 0x7F] != 0xFF && icons[menu->gearList & 0x7F] < 100)
                        {
                            const struct GearEffectText *tiles = gGearEffectTexts;
                            const struct GearEffectText *tile = &tiles[icons[menu->gearList & 0x7F]];
                            u16 x = tile->icon ? 0x18 : 3;

                            draw_text(menu->question, 0x1A, x, 0x12, tile->names[gSys.lang][0], 5);
                        }
                    }
                }
                else if (menu->pick & 0x80)
                {
                    draw_text(menu->question, 0x1A, 8, 2, texts[menu->shop]->texts[2], 5);
                }
                break;
            }
            dma_copy_or_queue(menu->question, menu->question - TEXT_VRAM_BASE(menu), 0xD00, 0x20, 0);
        }
    }
    else if (menu->redraw == 2)
    {
        MEM_FILL(0, menu->description, 0xA20);
        tile_heap_free(menu->textHeap, (u32)(menu->description - TEXT_VRAM_BASE(menu)));
        MEM_FILL(0, menu->list, 0x18C0);
        tile_heap_free(menu->textHeap, (u32)(menu->list - TEXT_VRAM_BASE(menu)));
        MEM_FILL(0, menu->question, 0xD00);
        tile_heap_free(menu->textHeap, (u32)(menu->question - TEXT_VRAM_BASE(menu)));
        MEM_FILL(0, menu->textMap, 0x800);
    }
    else if (menu->redraw == 3)
    {
        menu->description = (u8 *)(tile_heap_alloc(menu->textHeap, 0xA20) + TEXT_VRAM_BASE(menu));
        MEM_FILL(0, menu->description, 0xA20);
        MEM_FILL(0, menu->description - TEXT_VRAM_BASE(menu), 0xA20);
        fill_tile_rect(menu->textMap, 0x10, 0x88, 0x1B, 3,
                       vram_tile_index((u32)(menu->description - TEXT_VRAM_BASE(menu))) | 0xE000, 1);
        menu->list = (u8 *)(tile_heap_alloc(menu->textHeap, 0x18C0) + TEXT_VRAM_BASE(menu));
        MEM_FILL(0, menu->list, 0x18C0);
        MEM_FILL(0, menu->list - TEXT_VRAM_BASE(menu), 0x18C0);
        fill_tile_rect(menu->textMap, 0x10, 8, 0x12, 0xB,
                       vram_tile_index((u32)(menu->list - TEXT_VRAM_BASE(menu))) | 0xE000, 1);
        menu->question = (u8 *)(tile_heap_alloc(menu->textHeap, 0xD00) + TEXT_VRAM_BASE(menu));
        MEM_FILL(0, menu->question, 0xD00);
        MEM_FILL(0, menu->question - TEXT_VRAM_BASE(menu), 0xD00);
        fill_tile_rect(menu->textMap, 0x10, 0x68, 0x1A, 4,
                       vram_tile_index((u32)(menu->question - TEXT_VRAM_BASE(menu))) | 0xE000, 1);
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

/* Value of menu entry `index` at the stache of `kind` (3: the average of Mario's and Luigi's,
   otherwise the bro kind >> 1). Below the entry's base stache it is the start value; above it,
   the value grows through five tiers of gPriceRateLimits/gPriceRateSteps in 8.8 fixed point. With
   `amount` it returns that much less the percentage, or with bonusMode the bonus; without it,
   the percentage (or doubled, for bonusMode). */
u16 shop_price(void *menu, u16 amount, u8 index, u8 kind, u8 bonusMode)
{
    u16 stache;
    u32 value;
    u32 steps;
    s32 tier;
    s32 prevLimit;
    struct BroStats *hero;

    if (kind == 3)
    {
        stache = UDIV(gParty->bros[0].stache + gParty->bros[1].stache, 2);
    }
    else
    {
        hero = gParty->bros;
        hero += kind >> 1;
        stache = hero->stache;
    }
    if (stache <= gPriceRateStache[index])
    {
        if (bonusMode)
        {
            if (amount)
            {
                u32 bonus = UDIV(amount, 4);

                bonus += UDIV(gPriceRateStart[index] * bonus * 2, 100);
                return bonus;
            }
            return gPriceRateStart[index] << 1;
        }
        if (amount)
            return amount - UDIV(gPriceRateStart[index] * amount, 100);
        return gPriceRateStart[index];
    }
    stache -= gPriceRateStache[index];
    value = gPriceRateStart[index] << 8;
    for (tier = 0; tier < 5; tier++)
    {
        if (tier != 0)
            prevLimit = gPriceRateLimits[index][tier - 1];
        else
            prevLimit = gPriceRateStart[index] << 8;
        steps = UDIV(gPriceRateLimits[index][tier] - prevLimit, gPriceRateSteps[index][tier]);
        if (UMOD(gPriceRateLimits[index][tier], gPriceRateSteps[index][tier]) != 0)
            steps++;
        if (steps >= stache)
        {
            value += gPriceRateSteps[index][tier] * stache;
            if (value > 0x3200)
                value = 0x3200;
            break;
        }
        value += gPriceRateSteps[index][tier] * steps;
        stache -= steps;
        if (value > 0x3200)
        {
            value = 0x3200;
            break;
        }
    }
    value &= ~0xFF;
    if (bonusMode)
    {
        if (amount)
        {
            u32 bonus = UDIV(amount, 4);

            bonus += UDIV(value * bonus * 2, 0x6400);
            return bonus;
        }
        return (value >> 8) << 1;
    }
    if (amount)
        return amount - UDIV(value * amount, 0x6400);
    return value >> 8;
}

// Looks up the entry under the cursor (an item, a gPantsTable row or a gBadgeTable row, in that order
// in the list), stores its kind and index byte, and caches its shop_price for display.
void shop_sell_rate_update(struct ShopMenu *menu)
{
    if ((menu->pick & 0x7F) < menu->itemCount)
    {
        menu->wearers = 3;
        menu->rateClass = gItemTable[menu->entries[menu->pick & 0x7F]].rateClass;
    }
    else if (menu->itemCount <= (menu->pick & 0x7F) &&
             (menu->pick & 0x7F) < menu->itemCount + menu->pantsCount && menu->pantsCount != 0)
    {
        const u8 *rows;

        rows = (const u8 *)gPantsTable;
        menu->wearers = rows[menu->entries[menu->pick & 0x7F] * 20 + 0x11];
        menu->rateClass = rows[menu->entries[menu->pick & 0x7F] * 20 + 0xE];
    }
    else if (menu->itemCount + menu->pantsCount <= (menu->pick & 0x7F) && (menu->pick & 0x7F) < menu->count &&
             menu->badgeCount != 0)
    {
        const u8 *rows;

        menu->wearers = 3;
        rows = (const u8 *)gBadgeTable;
        menu->rateClass = rows[menu->entries[menu->pick & 0x7F] * 20 + 0xE];
    }
    menu->rate = shop_price(menu, 0, menu->rateClass, menu->wearers, 1);
}

/* Builds the menu's entry lists: the items (gItemTable), then the gPantsTable and gBadgeTable rows
   the menu shows. Each entry gets its id and its shop_price. */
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
    menu->itemCount = item_list_fill(menu->entries, 3, 0);
    menu->pants = menu->entries + menu->itemCount;
    menu->pantsCount = gear_list_fill(0, menu->pants, 1);
    menu->badges = menu->pants + menu->pantsCount;
    menu->badgeCount = gear_list_fill(1, menu->badges, 1);
    menu->count = menu->badgeCount + (menu->itemCount + menu->pantsCount);
    for (entry = 0; entry < menu->count; entry++)
    {
        if (entry < menu->itemCount)
        {
            const u8 *itemBase = (const u8 *)gItemTable;

            menu->basePrices[entry] = *(u16 *)(itemBase + menu->entries[entry] * 16 + 0xA);
            menu->prices[entry] = shop_price(menu, *(u16 *)(itemBase + menu->entries[entry] * 16 + 0xA),
                                             itemBase[menu->entries[entry] * 16 + 3], 3, 1);
        }
        else if (menu->itemCount <= entry && entry < menu->itemCount + menu->pantsCount &&
                 menu->pantsCount != 0)
        {
            const u8 *rowBase = (const u8 *)gPantsTable;

            menu->basePrices[entry] = *(u16 *)(rowBase + menu->entries[entry] * 20 + 4);
            menu->prices[entry] = shop_price(menu, *(u16 *)(rowBase + menu->entries[entry] * 20 + 4),
                                             rowBase[menu->entries[entry] * 20 + 0xE],
                                             rowBase[menu->entries[entry] * 20 + 0x11], 1);
        }
        else if (menu->itemCount + menu->pantsCount <= entry && entry < menu->count && menu->badgeCount != 0)
        {
            const u8 *rowCBase = (const u8 *)gBadgeTable;

            menu->basePrices[entry] = *(u16 *)(rowCBase + menu->entries[entry] * 20 + 4);
            menu->prices[entry] = shop_price(menu, *(u16 *)(rowCBase + menu->entries[entry] * 20 + 4),
                                             rowCBase[menu->entries[entry] * 20 + 0xE], 3, 1);
        }
    }
}

/* Draws one frame of the view's sprites: once the menu is set up, redraws its texts if redraw is set,
   updates the object lists, and adds the party panel to the OAM cursor kept in gSys at 0x880. */
void shop_draw_task_step(struct Task *task)
{
    struct ShopMenu *view = (struct ShopMenu *)task->parent;
    u16 *oam = gSys.oamCur;

    if (view->task.state > 3)
    {
        if (view->redraw != 0)
        {
            shop_texts_step(view);
        }
        sprites_step_anims();
        sprites_draw();
        WRITE_OAM_NODES(oam);
        oam = shop_menu_draw(view, oam);
        gSys.oamCur = oam;
    }
}

/* 1 while the menu's sub-object (its fader, see palette_fade_state) is still running, 0 once it has
 * finished. */
u8 shop_is_fading(struct ShopMenu *menu)
{
    s32 running;

    running = palette_fade_state(menu->fader) << 24;
    if (running == 0)
    {
        return 0;
    }
    return 1;
}

/* Starts a palette fade-out on the menu's fader (palette_fade_start in mode 4, PALETTE_FADE_OUT),
 * over 8 frames, to colour 0. */
void shop_fade_out(struct ShopMenu *obj)
{
    palette_fade_start(obj->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
}

/* Allows all palettes to be copied again (gSys.palMask), then calls palette_fade_start on the menu's sub-object with
 * the default window (0, 0, 8, full range). */
void shop_fade_in(struct ShopMenu *menu)
{
    gSys.palMask = -1;
    palette_fade_start(menu->fader, 0, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
}

/* Inserts a menu sub-view into the task list at priority prio, then gives it the sub-view callback class
 * (gClassShopDrawTask). Returns sub. */
struct Task *shop_draw_task_init(struct Task *sub, u8 prio, const u8 *tag)
{
    task_insert(sub, prio, tag);
    sub->vtable = gClassShopDrawTask;
    return sub;
}

/* Opens the shop screen for buying in or selling to the given shop. */
void shop_open(u32 buying, u32 shop)
{
    void *block;

    block = heap_new(0xC8, 0, gHeapTagShopMenu, 0);
    shop_menu_init(block, 8, gHeapTagShopMenu, buying, shop, -2);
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

/* Credits.blend: the blend that is running */
enum CreditsBlend
{
    CREDITS_BLEND_FADE_IN = 1,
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
    u16 lines[160][4]; /* BG1HOFS, BG1VOFS, BG2HOFS, BG2VOFS */
};

#define CREDITS_SPRITE_DEFS ((const struct CreditsSpriteDef *)gCreditsSprites)
#define CREDITS_SPRITES 56
#define CREDITS_SPARKS 48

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
    u8 blend; /* enum CreditsBlend, 0: none */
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
extern const s16 gCreditsSpriteStarts[];

static inline struct Task *draw_task_init(struct Task *obj, u8 prio, const u8 *tag)
{
    task_insert(obj, prio, tag);
    obj->vtable = gClassCreditsDrawTask;
    return obj;
}

/* Starts the credits: loads their graphics, makes all the sprites and loads the first picture. */
struct Credits *credits_init(struct Credits *obj, u8 kind, const u8 *tag)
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
    u16 mask;
    const u8 *pal;
    void (*copy)(const void *, void *, u32);

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gClassCredits;
    spline_path_clear(&obj->path);
    REG_BUF_DISPCNT = 0;
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty |= 1;
    gSys.maySleep = 1;
    music_stop(0);
    frame_update();
    MEM_FILL(0, obj->sparks, 0xC0);
    gCreditsBands = heap_new(sizeof(struct CreditsBands), 0, gHeapTagCreditsBands, 1);
    gCreditsBands->flags.on = 1;
    STORE_NEW(obj->textDriver,
              heap_new_array((u32)umull_high - (u32)iwram_overlay, 0, gHeapTagCreditsTextRoutine, 1));
    text_printer_init(obj->textDriver, gFonts);
    STORE_NEW(obj->printer, heap_new(sizeof(struct TextPrinter), 0, gHeapTagCreditsPrinter, 1));
    STORE_NEW(obj->textBuf, heap_new_array(0xF1F, 0, gHeapTagCreditsTextTiles, 1));
    obj->textTiles = (u8 *)(((u32)obj->textBuf + 0x1F) & ~0x1F);

    tilemap = heap_new_array(0x800, 1, gHeapTagCreditsTextMap, 1);
    p = tilemap;
    tile = 0xF000;
    for (row = 32; row != 0; row--)
    {
        for (col = 30; col != 0; col--)
            *p++ = tile++;
        p += 2;
    }
    MEM_COPY(tilemap, (void *)0x0600F800, 0x800);
    if (tilemap != NULL)
        heap_delete_array(tilemap);
    MEM_FILL(0, (void *)0x06008000, 0x7800);
    sprites_init(0, 0, 0, 0x80);
    gUnpackMode = NULL;

    obj->tilesSize = read_packed_length(gCreditsEndTiles[gSysLang]);
    STORE_NEW(obj->tiles, heap_new_array(obj->tilesSize, 1, gHeapTagCreditsEndTiles, 1));
    gRamDecompressRoutine(gCreditsEndTiles[gSysLang], obj->tiles);

    STORE_NEW(obj->banks[0], heap_new_array(0xA000, 1, gHeapTagCreditsBanks, 1));
    STORE_NEW(obj->banks[1], obj->banks[0] + 0x2000);
    STORE_NEW(obj->banks[2], obj->banks[1] + 0x2000);
    STORE_NEW(obj->banks[3], obj->banks[2] + 0x2000);
    STORE_NEW(obj->langMap, obj->banks[3] + 0x2000);
    MEM_COPY(gCreditsBank0Gfx, obj->banks[0], 0x400);
    MEM_COPY(gCreditsBank1Gfx, obj->banks[1], 0x1000);
    MEM_COPY(gCreditsBank2Gfx, obj->banks[2], 0xD80);
    MEM_FILL(0x10001, obj->banks[3], 0x800);
    MEM_COPY(gCreditsEndMaps[gSysLang], obj->langMap, gCreditsEndMapSizes[gSysLang]);
    for (t = 0; t < (gCreditsEndMapSizes[gSysLang] >> 1); t++)
    {
        obj->langMap[t] &= 0xFFF;
        obj->langMap[t] |= 0x1000;
    }

    sprite_load_tiles(9, gCreditsTitleSprites[gSys.lang], -1, 1);
    for (g = 1; g < 19; g++)
        sprite_load_tiles(9, gCreditsTileSprites[g], -1, 1);
    mask = 0;
    for (k = 0; k < 2; k++)
        obj_palettes_load(9, gCreditsPaletteSprites[k], 0, 0, 0, &mask, -1);

    for (i = 0; i < CREDITS_SPRITES; i++)
    {
        if (i == 0)
            obj->sprites[0] = sprite_new(9, gCreditsTitleSprites[gSys.lang], CREDITS_SPRITE_DEFS[0].withSize,
                                         -1, -1, -1, -1);
        else
            obj->sprites[i] =
                sprite_new(9, CREDITS_SPRITE_DEFS[i].id, CREDITS_SPRITE_DEFS[i].withSize, -1, -1, -1, -1);
        sprite_set_anim(obj->sprites[i], CREDITS_SPRITE_DEFS[i].anim, -1, NULL, 0);
        obj->sprites[i]->priority.bits.prio0 = CREDITS_SPRITE_DEFS[i].prio;
        obj->sprites[i]->depth = CREDITS_SPRITE_DEFS[i].depth;
        obj->sprites[i]->x = gCreditsSpriteStarts[i * 2];
        obj->sprites[i]->y = gCreditsSpriteStarts[i * 2 + 1];
        obj->spriteX[i] = gCreditsSpriteStarts[i * 2] << 8;
        obj->spriteY[i] = gCreditsSpriteStarts[i * 2 + 1] << 8;
        obj->spriteAction[i] = 0;
    }
    gUnpackMode = decompress_routine_tail;

    STORE_NEW(obj->drawTask, draw_task_init(heap_new(sizeof(struct Task), 0, gHeapTagCreditsDrawTask, 0), 8,
                                            gHeapTagCreditsDrawTask));
    obj->drawTask->parent = &obj->task;
    STORE_NEW(obj->fader,
              palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagCreditsFader, 0), 8,
                                 gHeapTagCreditsFader, 8));
    obj->fader->task.parent = &obj->task;
    task_pause(&obj->fader->task);
    STORE_NEW(obj->map, menu_map_init(heap_new(sizeof(struct MenuMap), 0, gHeapTagCreditsMap, 0), 8,
                                      gHeapTagCreditsMap, 0x207, 0, 0, obj->fader));
    copy = MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy);
    pal = gTextPalettes;
    if (gSys.gbPlayer)
        pal += 0x20;
    copy(pal, BG_PALETTE(15), 0x20);
    gSys.bgPalDirty |= 0x8000;
    obj->scrolls = 0;
    obj->printsText = 0;
    obj->windowFollowsX = 0;
    obj->windowsFollowY = 0;
    obj->secondFlight = 0;
    obj->trailPaletteLoaded = 0;
    obj->nextSpark = 0;
    obj->picture = 0x207;
    obj->pictureCount = 0;
    obj->blend = 0;
    obj->blendLeft = 0;
    gCreditsTextScroll = 0;
    obj->textLine = 0;
    obj->textWait = 0;
    obj->tick = 0;
    obj->cue = (struct CreditsCue *)gCreditsScript;
    obj->scrollY = 0;
    obj->fadeLeft[1] = 0;
    obj->fadeLeft[0] = 0;
    obj->fadeFrames[1] = 0;
    obj->fadeFrames[0] = 0;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(31);
    return obj;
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
extern const u8 gCreditsLandingFrames[];

/* Frame step of the credits: the blend, the two palette fades, the script, the names, the scrolling and
 * the movement of every sprite. */
void credits_step(struct Credits *obj)
{
    s32 i;
    s32 j;
    s32 k;
    u32 tick;

    if (obj->blend != 0)
    {
        u32 frac;

        obj->blendLeft--;
        frac = (u8)UDIV(obj->blendLeft << 4, obj->blendFrames);
        switch (obj->blend)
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
        if (obj->blendLeft == 0)
        {
            switch (obj->blend)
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
                obj->sprites[0]->oam.bits.objMode = 0;
                break;
            }
            obj->blend = 0;
            gBgRequestPtr->effect = 0;
        }
    }
    /* the two palette fades: each step mixes the start colours towards the target colours */
    for (j = 0; j < 2; j++)
    {
        if (obj->fadeLeft[j] != 0)
        {
            u32 slot;
            u16 *src;
            u16 *cur;
            u32 steps;
            s32 k;
            u32 len;

            obj->fadeLeft[j]--;
            slot = obj->fadeRow[j];
            src = obj->fadeTo[j];
            cur = obj->fadeFrom[j];
            steps = obj->fadeLeft[j];
            len = obj->fadeFrames[j];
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

    switch (obj->task.state)
    {
    case CREDITS_LOADING:
        if (obj->map->phase == 0)
        {
            struct Sys *sys = &gSys;

            sys->palMask = -1;
            obj->picture++;
            menu_map_change(obj->map, obj->picture);
            obj->pictureCount++;
            gBgRequestPtr->effect = 0;
            gBgRequestPtr->win0On = 1;
            gBgRequestPtr->win0Right = 0xF0;
            gBgRequestPtr->win0Left = 0;
            gBgRequestPtr->win0Bottom = 0x50;
            gBgRequestPtr->win0Top = 0;
            gBgRequestPtr->in0Bg0 = 0;
            gBgRequestPtr->in0Bg1 = 0;
            gBgRequestPtr->in0Bg2 = 0;
            gBgRequestPtr->in0Bg3 = 0;
            gBgRequestPtr->in0Obj = 1;
            gBgRequestPtr->in0Eff = 0;
            gBgRequestPtr->win1On = 1;
            gBgRequestPtr->win1Right = 0xF0;
            gBgRequestPtr->win1Left = 0;
            gBgRequestPtr->win1Bottom = 0xA0;
            gBgRequestPtr->win1Top = 0x50;
            gBgRequestPtr->in1Bg0 = 0;
            gBgRequestPtr->in1Bg1 = 0;
            gBgRequestPtr->in1Bg2 = 0;
            gBgRequestPtr->in1Bg3 = 0;
            gBgRequestPtr->in1Obj = 1;
            gBgRequestPtr->in1Eff = 0;
            gBgRequestPtr->outBg0 = 1;
            gBgRequestPtr->outBg1 = 1;
            gBgRequestPtr->outBg2 = 1;
            gBgRequestPtr->outBg3 = 1;
            gBgRequestPtr->outObj = 1;
            gBgRequestPtr->outEff = 1;
            task_resume(&obj->fader->task);
            REG_BUF_DISPCNT |=
                DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
            obj->task.state = CREDITS_RUNNING;
        }
        break;
    case CREDITS_RUNNING:
        if (obj->cue->time != 0xFFFF)
        {
            while (obj->tick == obj->cue->time)
            {
                u32 cmd = obj->cue->cmd;

                switch (cmd)
                {
                case CREDITS_SHOW_SPRITE:
                {
                    u32 idx = obj->cue->a;

                    if (idx == 0x11)
                        sprite_set_anim(obj->sprites[0x11], (1 - GAME_FLAG(0x297)) * 3, 0, NULL, 0);
                    sprite_turn_on(obj->sprites[idx]);
                    obj->sprites[idx]->palMask <<= gCreditsSprites[idx * 6 + 5]; /* paletteShift */
                    switch (idx)
                    {
                    case 1:
                        if (!obj->secondFlight)
                        {
                            spline_path_start(&obj->path, gCreditsFlight1, 0x12, 0x100);
                            obj->sprites[idx]->y = gCreditsFlight1[1];
                            obj->spriteY[idx] = gCreditsFlight1[1] << 8;
                            obj->trailPalette = palette_anim_find((u32)obj->fader, 0xA012);
                        }
                        else
                        {
                            spline_path_start(&obj->path, gCreditsFlight2, 0xF, 0x100);
                            obj->sprites[idx]->y = gCreditsFlight2[1];
                            obj->spriteY[idx] = gCreditsFlight2[1] << 8;
                            palette_anim_resume(obj->fader, 0);
                        }
                        break;
                    case 6:
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->effect = 1;
                        gBgRequestPtr->eva = 6;
                        gBgRequestPtr->evb = 0xB;
                        obj->sprites[idx]->oam.bits.objMode = 1;
                        break;
                    case 0:
                        gBgRequestPtr->aBg0 = 0;
                        gBgRequestPtr->aBg1 = 0;
                        gBgRequestPtr->aBg2 = 0;
                        gBgRequestPtr->aBg3 = 0;
                        gBgRequestPtr->aObj = 0;
                        gBgRequestPtr->aBd = 0;
                        gBgRequestPtr->effect = 1;
                        gBgRequestPtr->bBg0 = 1;
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->bBg3 = 1;
                        gBgRequestPtr->bObj = 0;
                        gBgRequestPtr->bBd = 0;
                        gBgRequestPtr->eva = 0;
                        gBgRequestPtr->evb = 0x10;
                        obj->sprites[idx]->oam.bits.objMode = 1;
                        obj->blend = CREDITS_BLEND_SPRITE_IN;
                        obj->blendLeft = obj->blendFrames = 0x3C;
                        break;
                    case 0x1E:
                    case 0x20:
                    case 0x22:
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->effect = 1;
                        gBgRequestPtr->eva = 0xC;
                        gBgRequestPtr->evb = 0xA;
                        obj->sprites[idx]->oam.bits.objMode = 1;
                        break;
                    }
                    break;
                }
                case CREDITS_HIDE_SPRITE:
                    sprite_turn_off(obj->sprites[obj->cue->a]);
                    break;
                case CREDITS_START_MUSIC:
                    music_play(0, 0x28, -1);
                    break;
                case CREDITS_STOP_MUSIC:
                    music_stop(0);
                    break;
                case CREDITS_FADE_MUSIC:
                    music_set_volume(0, 0, obj->cue->a);
                    break;
                case CREDITS_FADE_IN:
                    obj->blend = CREDITS_BLEND_FADE_IN;
                    obj->blendLeft = obj->blendFrames = obj->cue->a;
                    break;
                case CREDITS_FADE_OUT:
                    obj->blend = CREDITS_BLEND_FADE_OUT;
                    obj->blendLeft = obj->blendFrames = obj->cue->a;
                    gBgRequestPtr->aBg0 = 1;
                    gBgRequestPtr->aBg1 = 1;
                    gBgRequestPtr->aBg2 = 1;
                    gBgRequestPtr->aBg3 = 1;
                    gBgRequestPtr->aObj = 1;
                    gBgRequestPtr->aBd = 1;
                    gBgRequestPtr->effect = 3;
                    gBgRequestPtr->evy = 0;
                    break;
                case CREDITS_NEXT_PICTURE:
                    gBgRequestPtr->aBg0 = 0;
                    gBgRequestPtr->aBg1 = 1;
                    gBgRequestPtr->aBg2 = 0;
                    gBgRequestPtr->aBg3 = 0;
                    gBgRequestPtr->aObj = 0;
                    gBgRequestPtr->aBd = 0;
                    gBgRequestPtr->effect = 1;
                    gBgRequestPtr->bBg0 = 0;
                    gBgRequestPtr->bBg1 = 0;
                    gBgRequestPtr->bBg2 = 1;
                    gBgRequestPtr->bBg3 = 0;
                    gBgRequestPtr->bObj = 0;
                    gBgRequestPtr->bBd = 0;
                    if (obj->pictureCount & 1)
                    {
                        gBgRequestPtr->eva = 0x10;
                        gBgRequestPtr->evb = 0;
                        REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
                        obj->blend = CREDITS_BLEND_BG1_OUT;
                    }
                    else
                    {
                        gBgRequestPtr->eva = 0;
                        gBgRequestPtr->evb = 0x10;
                        REG_BUF_DISPCNT |= DISPCNT_BG1_ON;
                        obj->blend = CREDITS_BLEND_BG2_OUT;
                    }
                    obj->blendLeft = obj->blendFrames = obj->cue->a;
                    obj->pictureCount++;
                    break;
                case CREDITS_FADE_PALETTES:
                    palette_fade_start(obj->fader, PALETTE_FADE_OUT, 0, obj->cue->a, obj->cue->c, obj->cue->b,
                                       NULL, NULL);
                    break;
                case CREDITS_START_TEXT:
                    obj->printsText = 1;
                    gCreditsTextStopped = 0;
                    break;
                case CREDITS_STOP_TEXT:
                    obj->printsText = 0;
                    break;
                case CREDITS_START_BANDS:
                    gCreditsBands->flags.on = 1;
                    gCreditsBands->flags.fast = 0;
                    gCreditsBands->flags.onBg1 = 1;
                    gCreditsBands->flags.onBg2 = 1;
                    set_irq_callback(2, credits_vblank_irq);
                    break;
                case CREDITS_SWITCH_BANDS:
                    gCreditsBands->flags.fast ^= 1;
                    break;
                case CREDITS_STOP_BANDS:
                    gCreditsBands->flags.on = 0;
                    break;
                case CREDITS_START_SCROLL:
                    obj->scrolls = 1;
                    break;
                case CREDITS_STOP_SCROLL:
                    obj->scrolls = 0;
                    break;
                case CREDITS_LOAD_PICTURE:
                    obj->picture++;
                    menu_map_change(obj->map, obj->picture);
                    break;
                case CREDITS_COPY_TILES:
                    dma_copy_or_queue(obj->tiles, (void *)0x06008000, 0x2000, 0x20, 0);
                    break;
                case CREDITS_COPY_BANK:
                {
                    u32 idx = obj->cue->a;

                    dma_copy_or_queue(obj->banks[idx], (void *)(gCreditsBankTargets[idx] + 0x06000000),
                                      0x1000, 0x20, 0);
                    break;
                }
                case CREDITS_SHOW_BG:
                {
                    u32 bg = gCreditsBgSetups[obj->cue->a * 4];

                    (&REG_BUF_BG0HOFS)[bg * 2] = gCreditsBgSetups[obj->cue->a * 4 + 1];
                    (&REG_BUF_BG0VOFS)[bg * 2] = gCreditsBgSetups[obj->cue->a * 4 + 2];
                    switch (obj->cue->a)
                    {
                    case 0:
                        obj->skyX = gCreditsBgSetups[1] << 8;
                        break;
                    case 3:
                        gBgRequestPtr->in0Bg3 = 1;
                        gBgRequestPtr->in1Bg3 = 1;
                        gBgRequestPtr->outBg3 = 0;
                        break;
                    case 4:
                    {
                        struct Sys *sys;
                        MEM_COPY((sys = &gSys, sys->gbPlayer == 0) ? gCreditsEndPalette
                                                                   : gCreditsEndPaletteBright,
                                 BG_PALETTE(1), 0x20);
                        sys->bgPalDirty |= 2;
                        gBgRequestPtr->win0On = 1;
                        gBgRequestPtr->win0Right = 0xF0;
                        gBgRequestPtr->win0Left = 0;
                        gBgRequestPtr->win0Bottom = 0xA0;
                        gBgRequestPtr->win0Top = 0x68;
                        gBgRequestPtr->in0Bg0 = 0;
                        gBgRequestPtr->in0Bg1 = 0;
                        gBgRequestPtr->in0Bg2 = 0;
                        gBgRequestPtr->in0Bg3 = 0;
                        gBgRequestPtr->in0Obj = 1;
                        gBgRequestPtr->in0Eff = 0;
                        gBgRequestPtr->outBg0 = 1;
                        gBgRequestPtr->outBg1 = 1;
                        gBgRequestPtr->outBg2 = 1;
                        gBgRequestPtr->outBg3 = 1;
                        gBgRequestPtr->outObj = 1;
                        gBgRequestPtr->outEff = 0;
                        break;
                    }
                    }
                    if (bg == 1)
                        gCreditsBands->flags.onBg1 = 0;
                    else if (bg == 2)
                        gCreditsBands->flags.onBg2 = 0;
                    (&REG_BUF_BG0CNT)[bg] = gCreditsBgSetups[obj->cue->a * 4 + 3];
                    REG_BUF_DISPCNT |= 0x100 << bg;
                    break;
                }
                case CREDITS_HIDE_BG:
                    REG_BUF_DISPCNT &= ~(0x100 << gCreditsBgSetups[obj->cue->a * 4]);
                    break;
                case CREDITS_WINDOWS_ON:
                    gBgRequestPtr->win0On = 1;
                    gBgRequestPtr->win1On = 1;
                    break;
                case CREDITS_WINDOWS_OFF:
                    gBgRequestPtr->win0On = 0;
                    gBgRequestPtr->win1On = 0;
                    gBgRequestPtr->win0Bottom = 0;
                    gBgRequestPtr->win1Top = 0xA0;
                    break;
                case CREDITS_SPRITE_ACTION:
                    obj->spriteAction[obj->cue->a] = obj->cue->b;
                    break;
                case CREDITS_FADE_SPRITE:
                    for (k = 0; k < 2; k++)
                    {
                        if (obj->fadeLeft[k] == 0)
                        {
                            u16 a = obj->cue->a;
                            struct Sys *sys;
                            s32 bit;
                            u8 bank;
                            u32 n;

                            for (bit = 0; bit < 16; bit++)
                            {
                                if ((obj->sprites[a]->palMask >> bit) & 1)
                                {
                                    obj->fadeRow[k] = bit + 0x10;
                                    break;
                                }
                            }
                            sys = &gSys;
                            bank = (obj->cue->b >> 12) - 1;
                            n = obj->cue->b & 0xFFF;
                            obj->fadeTo[k] = (sys->gbPlayer == 1 && gSpritePalettes[bank] != NULL)
                                                 ? gSpritePalettesBright[bank][n]
                                                 : gSpritePalettes[bank][n];
                            obj->fadeLeft[k] = obj->fadeFrames[k] = obj->cue->c;
                            MEM_COPY(OBJ_PALETTE(bit), obj->fadeFrom[k], 0x20);
                            break;
                        }
                    }
                    break;
                case CREDITS_FADE_ROW:
                    for (j = 0; j < 2; j++)
                    {
                        if (obj->fadeLeft[j] == 0)
                        {
                            struct Sys *sys;

                            obj->fadeRow[j] = obj->cue->a;
                            obj->fadeTo[j] = (sys = &gSys, sys->gbPlayer == 1)
                                                 ? gCreditsFadePalettesBright[obj->cue->b]
                                                 : gCreditsFadePalettes[obj->cue->b];
                            obj->fadeLeft[j] = obj->fadeFrames[j] = obj->cue->c;
                            MEM_COPY(BG_PALETTE(obj->cue->a), obj->fadeFrom[j], 0x20);
                            break;
                        }
                    }
                    break;
                case CREDITS_WAIT_FOR_KEY:
                    obj->task.state = CREDITS_WAITING;
                    break;
                case CREDITS_WINDOW_FOLLOWS_X:
                    obj->windowFollowsX = 1;
                    break;
                case CREDITS_WINDOWS_FOLLOW_Y:
                    obj->windowsFollowY = 1;
                    break;
                case CREDITS_BG_PRIORITY:
                    switch (obj->cue->a)
                    {
                    case 0:
                        gBgRequestPtr->bg0Prio = obj->cue->b;
                        break;
                    case 1:
                        gBgRequestPtr->bg1Prio = obj->cue->b;
                        break;
                    case 2:
                        gBgRequestPtr->bg2Prio = obj->cue->b;
                        break;
                    case 3:
                        gBgRequestPtr->bg3Prio = obj->cue->b;
                        break;
                    }
                    break;
                case CREDITS_SPRITE_ANIM:
                    sprite_set_anim(obj->sprites[obj->cue->a], obj->cue->b, 0, NULL, 0);
                    break;
                case CREDITS_HOLD_SPRITE:
                    obj->sprites[obj->cue->a]->flags.bits.hold = 1;
                    break;
                case CREDITS_MOVE_SPRITE:
                    obj->sprites[obj->cue->a]->flags.bits.hold = 0;
                    break;
                case CREDITS_PLAY_SOUND:
                    play_sound(obj->cue->a, -1);
                    break;
                case CREDITS_STOP_SOUND:
                    sound_stop_song(obj->cue->a);
                    break;
                }
                obj->cue = (struct CreditsCue *)((u16 *)obj->cue + gCreditsCueSizes[cmd]);
            }
            obj->tick++;
        }
        break;
    case CREDITS_WAITING:
    {
        struct Sys *sys = &gSys;

        if (sys->keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON))
        {
            obj->blend = CREDITS_BLEND_END;
            obj->blendLeft = obj->blendFrames = 0x78;
            gBgRequestPtr->aBg0 = 1;
            gBgRequestPtr->aBg1 = 1;
            gBgRequestPtr->aBg2 = 1;
            gBgRequestPtr->aBg3 = 1;
            gBgRequestPtr->aObj = 1;
            gBgRequestPtr->aBd = 1;
            gBgRequestPtr->effect = 2;
            gBgRequestPtr->evy = 0;
            obj->task.state = CREDITS_LEAVING;
        }
        break;
    }
    }

    sprites_step_anims();

    tick = (gCreditsTextScroll & 0x7FF) == 0;
    if (tick)
    {
        MEM_COPY(obj->textTiles + 0x3C0, obj->textTiles, 0x3C0);
        MEM_COPY(obj->textTiles + 0x780, obj->textTiles + 0x3C0, 0x3C0);
        MEM_COPY(obj->textTiles + 0xB40, obj->textTiles + 0x780, 0x3C0);
        MEM_FILL(0, obj->textTiles + 0xB40, 0x3C0);
        MEM_COPY(obj->textTiles, (void *)((gCreditsTextScroll >> 11) * 0x3C0 + 0x06008000), 0x3C0);
    }

    if (obj->printsText && obj->textLine <= 0x21B)
    {
        if (obj->textWait == 0)
        {
            u8 *p = gCreditsNames[obj->textLine];

            if (p[0] == 0xFF && p[1] != 0)
            {
                switch (p[1])
                {
                case 1:
                    gCreditsTextStopped = 1;
                    obj->textWait = p[2] | (p[3] << 8);
                    break;
                case 2:
                {
                    u8 *q;

                    obj->blend = CREDITS_BLEND_BG0_OUT;
                    q = gCreditsNames[obj->textLine];
                    obj->blendLeft = obj->blendFrames = q[2] | (q[3] << 8);
                    gBgRequestPtr->aBg0 = 1;
                    gBgRequestPtr->aBg1 = 0;
                    gBgRequestPtr->aBg2 = 0;
                    gBgRequestPtr->aBg3 = 0;
                    gBgRequestPtr->aObj = 0;
                    gBgRequestPtr->aBd = 0;
                    gBgRequestPtr->effect = 1;
                    gBgRequestPtr->bBg0 = 0;
                    gBgRequestPtr->bBg1 = 1;
                    gBgRequestPtr->bBg2 = 1;
                    gBgRequestPtr->bBg3 = 1;
                    gBgRequestPtr->bObj = 1;
                    gBgRequestPtr->bBd = 0;
                    gBgRequestPtr->eva = 0x10;
                    gBgRequestPtr->evb = 0;
                    break;
                }
                }
                obj->textLine++;
            }
            else
            {
                u8 line = (gCreditsTextScroll >> 8) & 7;
                u8 rows = 0;

                do
                {
                    text_printer_setup(obj->printer, obj->textTiles, 0x1E, 8, 0, 0, 1, 4, 6, 5);
                    text_set_string(obj->printer, 0, line + 7, gCreditsNames[obj->textLine]);
                    TEXT_PRINT_ALL(obj->printer);
                    obj->textLine++;
                    rows++;
                    line += 7;
                } while ((line & 7) + 7 <= 7);
                obj->textWait = rows * 14;
            }
        }
        obj->textWait--;
    }

    if (gCreditsBands->flags.on && (REG_BUF_DISPCNT & 0x800))
    {
        s32 v = obj->skyX;

        REG_BUF_BG3HOFS = v / 256;
        obj->skyX = v - 0x80;
    }

    if (obj->scrolls)
    {
        /* Scroll the layers one pixel up a frame. */
        obj->scrollY += 0x100;
        REG_BUF_BG0VOFS = obj->scrollY / 256;
        REG_BUF_BG1VOFS = obj->scrollY / 256;
        REG_BUF_BG2VOFS = obj->scrollY / 256;
        REG_BUF_BG3VOFS = obj->scrollY / 256;
        gCreditsBands->top = obj->scrollY / 256;
        if (obj->scrollY == 0xA000)
        {
            REG_DMA0CNT_H = 0;
            set_irq_callback(2, NULL);
        }
    }

    for (i = 0; i < CREDITS_SPRITES; i++)
    {
        s32 dx;
        s32 dy;

        if (obj->sprites[i]->flags.bits.hidden)
            continue;
        dx = 0;
        dy = 0;
        switch (i)
        {
        case 0:
            break;
        case 1:
        {
            s32 k;

            if (!obj->trailPaletteLoaded && obj->sprites[i]->loadFlags.bits.palReady == 0)
            {
                palette_anim_start(obj->fader, 0, obj->trailPalette, 0x11, 0xFFFF, 0xFFFF);
                obj->trailPaletteLoaded = 1;
            }
            if (spline_path_step(&obj->path, &obj->spriteX[1], &obj->spriteY[1]) == 0)
            {
                palette_anim_pause(obj->fader, 0);
                sprite_turn_off(obj->sprites[1]);
                obj->secondFlight = 1;
            }
            if (obj->windowFollowsX && obj->spriteX[1] >= 0)
            {
                gBgRequestPtr->win0Left = obj->spriteX[1] >> 8;
                if (gBgRequestPtr->win0Left > 0xE5)
                {
                    gBgRequestPtr->win0Left = 0xF0;
                    obj->windowFollowsX = 0;
                }
            }
            if (obj->windowsFollowY)
            {
                if (!obj->secondFlight)
                {
                    if (obj->spriteY[1] <= 0x5C00)
                    {
                        gBgRequestPtr->win0Bottom = obj->spriteY[1] / 256 - 12;
                        if (gBgRequestPtr->win0Bottom <= 0x10)
                        {
                            gBgRequestPtr->win0Bottom = 0x10;
                            obj->windowsFollowY = 0;
                        }
                        gBgRequestPtr->win1Top = 0xA0 - gBgRequestPtr->win0Bottom;
                    }
                }
                else if (obj->spriteY[1] > 0xBFF)
                {
                    gBgRequestPtr->win0Bottom = obj->spriteY[1] / 256 - 12;
                    if (gBgRequestPtr->win0Bottom > 0x4F)
                    {
                        gBgRequestPtr->win0Bottom = 0x50;
                        obj->windowsFollowY = 0;
                    }
                    gBgRequestPtr->win1Top = 0xA0 - gBgRequestPtr->win0Bottom;
                }
            }
            if (obj->sprites[i]->flags.bits.hidden)
                break;
            for (k = 1; k >= 0; k--)
            {
                s16 gx = obj->spriteX[1] / 256 - 12 + (u32)rand_below(16, mt19937_next());
                s16 gy = obj->spriteY[1] / 256 - 28 + (u32)rand_below(16, mt19937_next());

                if (gx >= -7 && gx < 0xF0 && gy > -8 && gy < 0xA0)
                {
                    obj->sparks[obj->nextSpark].x = gx;
                    obj->sparks[obj->nextSpark].y = gy;
                    obj->sparks[obj->nextSpark].frames = 0x18;
                    if (++obj->nextSpark >= CREDITS_SPARKS)
                        obj->nextSpark = 0;
                }
            }
            break;
        }
        case 2:
            switch (obj->spriteAction[i])
            {
            case 0:
                obj->spriteX[i] -= 0x40;
                break;
            case 1:
                if (obj->sprites[i]->anim == 3 && obj->sprites[i]->flags.bits.animDone)
                    sprite_set_anim(obj->sprites[i], 0, 0, NULL, 0);
                break;
            case 2:
                if (obj->sprites[i]->anim == 0)
                    sprite_set_anim(obj->sprites[i], 3, 0, NULL, 0);
                break;
            case 3:
                obj->spriteX[i] -= 0x40;
                obj->spriteY[i] += 0x19;
                break;
            case 4:
                obj->spriteX[i] += 0x80;
                obj->spriteY[i] -= 0x33;
                break;
            case 5:
                break;
            case 6:
                switch (obj->sprites[i]->anim)
                {
                case 0:
                case 1:
                case 2:
                case 3:
                    sprite_set_anim(obj->sprites[i], 4, 0, NULL, 0);
                    obj->sprites[i]->flags.bits.mode = ANIM_HOLD_LAST;
                    break;
                case 4:
                    if (!gCreditsBands->flags.on)
                        obj->spriteX[i] -= 0x80;
                    obj->spriteY[i] += 0x40;
                    if (obj->spriteY[i] > 0x77FF)
                        sprite_turn_off(obj->sprites[i]);
                    break;
                }
                break;
            }
            break;
        case 3:
            switch (obj->spriteAction[i])
            {
            case 0:
                obj->spriteX[i] -= 0x40;
                break;
            case 1:
                if (obj->sprites[i]->anim == 3 && obj->sprites[i]->flags.bits.animDone)
                    sprite_set_anim(obj->sprites[i], 0, 0, NULL, 0);
                break;
            case 2:
                if (obj->sprites[i]->anim == 0)
                    sprite_set_anim(obj->sprites[i], 3, 0, NULL, 0);
                break;
            case 3:
                obj->spriteX[i] -= 0x40;
                obj->spriteY[i] += 0x19;
                break;
            case 4:
                obj->spriteX[i] += 0x80;
                obj->spriteY[i] -= 0x33;
                break;
            case 5:
                switch (obj->sprites[i]->anim)
                {
                case 0:
                case 1:
                case 2:
                case 3:
                    sprite_set_anim(obj->sprites[i], 4, 0, NULL, 0);
                    obj->spriteX[i] += 0x2F00;
                    break;
                case 4:
                    if (obj->sprites[i]->flags.bits.animDone)
                        sprite_set_anim(obj->sprites[i], 5, 0, NULL, 0);
                    break;
                case 5:
                    obj->spriteY[i] += 0x100;
                    if (obj->spriteY[i] > 0x77FF)
                    {
                        sprite_set_anim(obj->sprites[i], 6, 0, NULL, 0);
                        obj->sprites[i]->flags.bits.mode = ANIM_VANISH;
                    }
                    break;
                case 6:
                    obj->spriteX[i] += 0x80;
                    if (obj->spriteX[i] > 0xF7FF)
                        sprite_turn_off(obj->sprites[i]);
                    break;
                }
                break;
            }
            break;
        case 4:
            obj->spriteX[i] += 0x80;
            break;
        case 5:
            obj->spriteX[i] += 0x80;
            break;
        case 6:
            obj->spriteX[i] += 0x80;
            break;
        case 7:
            obj->spriteX[i] += 0x80;
            break;
        case 8:
            if (obj->spriteY[i] <= 0x17FF)
                obj->spriteY[i] += 0x40;
            dy = -obj->scrollY;
            break;
        case 9:
        case 10:
            if (obj->spriteX[i] <= 0x7FF)
                obj->spriteX[i] += 0x40;
            dy = -obj->scrollY;
            break;
        case 11:
        case 12:
            if (obj->spriteX[i] > 0xE800)
                obj->spriteX[i] -= 0x40;
            dy = -obj->scrollY;
            break;
        case 15:
            obj->spriteX[i] += 0x80;
            if (obj->spriteAction[i] == 1)
                obj->spriteX[i] += 0x100;
            break;
        case 16:
            obj->spriteX[i] += 0x80;
            break;
        case 21:
        case 22:
        case 23:
        case 24:
        case 25:
            obj->spriteX[i] += 0x80;
            break;
        case 26:
        case 27:
            obj->spriteX[i] += 0x80;
            break;
        case 28:
            switch (obj->spriteAction[i])
            {
            case 0:
                obj->spriteX[i] += 0x80;
                break;
            case 1:
                obj->spriteX[i] += 0x80;
                if (obj->sprites[i]->anim == 0)
                    sprite_set_anim(obj->sprites[i], 1, 0, NULL, 0);
                else if (obj->sprites[i]->anim == 1)
                {
                    if (obj->sprites[i]->flags.bits.animDone)
                        sprite_set_anim(obj->sprites[i], 2, 0, NULL, 0);
                }
                else if (obj->sprites[i]->anim == 2)
                    obj->spriteX[i] += 0x80;
                break;
            case 2:
                if (obj->sprites[i]->anim == 2)
                    sprite_set_anim(obj->sprites[i], 3, 0, NULL, 0);
                else if (obj->sprites[i]->anim == 3 && obj->sprites[i]->flags.bits.animDone)
                {
                    sprite_set_anim(obj->sprites[i], 4, 0, NULL, 0);
                    obj->sprites[i]->oam.bits.objMode = 1;
                    gBgRequestPtr->aBg0 = 0;
                    gBgRequestPtr->aBg1 = 0;
                    gBgRequestPtr->aBg2 = 0;
                    gBgRequestPtr->aBg3 = 0;
                    gBgRequestPtr->aObj = 0;
                    gBgRequestPtr->aBd = 0;
                    gBgRequestPtr->effect = 1;
                    gBgRequestPtr->bBg0 = 1;
                    gBgRequestPtr->bBg1 = 1;
                    gBgRequestPtr->bBg2 = 1;
                    gBgRequestPtr->bBg3 = 1;
                    gBgRequestPtr->bObj = 0;
                    gBgRequestPtr->bBd = 0;
                    gBgRequestPtr->eva = 0x10;
                    gBgRequestPtr->evb = 0;
                    obj->blend = CREDITS_BLEND_SPRITE_OUT;
                    obj->blendLeft = obj->blendFrames = 0x3C;
                }
                break;
            }
            break;
        case 39:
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
            dy = -obj->scrollY;
            break;
        case 55:
            break;
        case 29:
        case 31:
        case 33:
            obj->spriteX[i] += 0x100;
            break;
        case 30:
        case 32:
        case 34:
            obj->spriteX[i] += 0x100;
            break;
        case 35:
        case 36:
        case 37:
        case 38:
            if (obj->sprites[i]->anim != 0)
            {
                if (obj->sprites[i]->animTime / 16 == 1)
                    play_sound(0xC6, -1);
                else if (obj->sprites[i]->animTime / 16 == gCreditsLandingFrames[obj->sprites[i]->anim - 1])
                    play_sound(0xC7, -1);
                if (obj->sprites[i]->flags.bits.animDone)
                    sprite_set_anim(obj->sprites[i], 0, 0, NULL, 0);
            }
            dy = -obj->scrollY;
            break;
        case 17:
            obj->spriteX[i] += 0x80;
            if (obj->spriteAction[i] == 1)
            {
                struct Sprite *s = obj->sprites[i];

                if (s->anim == 0 || s->anim == 3)
                    sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
                else if ((s->anim == 1 || s->anim == 4) && s->flags.bits.animDone)
                    sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
            }
            break;
        case 18:
        case 19:
        case 20:
            obj->spriteX[i] += 0x80;
            switch (obj->spriteAction[i])
            {
            case 0:
                obj->spriteX[i] -= 0x100;
                break;
            case 1:
            {
                struct Sprite *s = obj->sprites[i];
                u8 m = s->anim % 3u;

                if (m == 0)
                    sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
                else if (m == 1)
                {
                    obj->spriteY[i] += 0x40;
                    if (s->flags.bits.animDone)
                    {
                        sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
                        obj->sprites[i]->depth = 0;
                    }
                }
                else if (m == 2)
                    obj->spriteX[i] += 0x100;
                break;
            }
            }
            break;
        case 13:
            switch (obj->spriteAction[i])
            {
            case 1:
                break;
            case 0:
                obj->spriteX[i] -= 0x40;
                break;
            case 2:
                obj->spriteX[i] += 0x80;
                if (obj->sprites[i]->anim == 0)
                    sprite_set_anim(obj->sprites[i], 1, 0, NULL, 0);
                else if (obj->sprites[i]->anim == 1 && obj->sprites[i]->flags.bits.animDone)
                    sprite_set_anim(obj->sprites[i], 2, 0, NULL, 0);
                break;
            }
            break;
        case 14:
            switch (obj->spriteAction[i])
            {
            case 0:
                obj->spriteX[i] += 0xC0;
                break;
            case 1:
                if (obj->sprites[i]->anim == 0)
                    sprite_set_anim(obj->sprites[i], 1, 0, NULL, 0);
                if (obj->sprites[i]->anim == 1 && obj->sprites[i]->flags.bits.animDone)
                    sprite_set_anim(obj->sprites[i], 2, 0, NULL, 0);
                break;
            case 2:
                if (obj->sprites[i]->anim == 2)
                    sprite_set_anim(obj->sprites[i], 3, 0, NULL, 0);
                if (obj->sprites[i]->anim == 3 && obj->sprites[i]->flags.bits.animDone)
                    sprite_set_anim(obj->sprites[i], 0, 0, NULL, 0);
                break;
            case 3:
                obj->spriteX[i] += 0x80;
                if (obj->sprites[i]->anim == 0)
                    sprite_set_anim(obj->sprites[i], 4, 0, NULL, 0);
                break;
            }
            break;
        }
        obj->sprites[i]->x = (obj->spriteX[i] + dx) / 256;
        obj->sprites[i]->y = (obj->spriteY[i] + dy) / 256;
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
            sprite->attr2 = (0x16 - (spark->frames / 6)) | 0x1000;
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

    /* gCreditsTextStopped == 0 runs the slide: the counter at gCreditsTextScroll moves 0x80 per frame,
     * and REG_BUF_BG0VOFS (BG Y) follows its high byte. */
    if (gCreditsTextStopped == 0)
    {
        *&gCreditsTextScroll += 0x80;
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
    for (; scanline < 160; scanline++, row += 4)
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

/* Destructor of the credits (taskKind & 1: frees them too) */
void credits_destroy(struct Credits *obj, u32 taskKind)
{
    obj->task.vtable = gClassCredits;
    sprites_free();
    heap_delete(obj->textDriver);
    heap_delete(obj->printer);
    if (obj->textBuf != NULL)
    {
        heap_delete_array(obj->textBuf);
    }
    heap_delete(gCreditsBands);
    if (obj->fader != NULL)
    {
        palette_fader_destroy(obj->fader, 3);
    }
    if (obj->map != NULL)
    {
        menu_map_destroy(obj->map, 3);
    }
    if (obj->drawTask != NULL)
    {
        task_remove(obj->drawTask, 3);
    }
    task_remove(&obj->task, taskKind);
}

/* Makes obj the task that draws the credits' sprites. */
struct Task *credits_draw_task_init(struct Task *obj, u8 slot, const u8 *tag)
{
    task_insert(obj, slot, tag);
    obj->vtable = gClassCreditsDrawTask;
    return obj;
}
