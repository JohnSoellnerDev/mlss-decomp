/* The texts of the pause menu: names, descriptions and labels of the page that is shown. */

#include "global.h"
#include "battle/battle_draw.h"
#include "menu/items.h"
#include "menu/menu_draw.h"
#include "menu/pause_menu_texts.h"
#include "script/script_vars.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "system/dma_queue.h"
#include "system/ram_routines.h"

/* The 42 page titles of one language. */
struct PauseMenuTexts
{
    u8 *text[42];
};

extern struct PauseMenuTexts *gPauseMenuTexts[];

/* The name of the badge stands 6 pixels lower as long as there are no accessories. */
static inline s32 status_row_shift(u8 set)
{
    return set * 6 - 6;
}

/* The texts of a page are drawn in two frames. */
#define REDRAW_NEXT_STEP(menu)                              \
    if ((menu)->redrawStep == 0 || (menu)->redrawStep == 2) \
    {                                                       \
        (menu)->redraw = PAUSE_REDRAW_NONE;                 \
        (menu)->redrawStep = 0;                             \
    }                                                       \
    else                                                    \
    {                                                       \
        (menu)->redrawStep++;                               \
    }

/* Draws the texts of the page again, or frees or allocates their buffers, by redraw. */
void pause_texts_redraw(struct PauseMenu *menu)
{
    struct Room *room = (struct Room *)menu->task.parent;

    switch (menu->page)
    {
    case PAUSE_PAGE_OVERVIEW:
    {
        u32 step = menu->redraw;

        if (step == PAUSE_REDRAW_TEXTS)
        {
            struct PauseMenuTexts *texts = gPauseMenuTexts[gSys.lang];

            TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
            if (!GAME_FLAG(FLAG_MAP) && menu->row == menu->rowCount)
                draw_text(menu->description, 27, 0, 6, texts->text[menu->row + 1], TEXT_NORMAL);
            else
                draw_text(menu->description, 27, 0, 6, texts->text[menu->row], TEXT_NORMAL);

            TEXT_SHOW(menu, menu->description, TEXT_AREA_DESCRIPTION);
        }
        else if (step == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            MEM_FILL(0, menu->textMap, BG_MAP_SIZE);
        }
        else if (step == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
        }

        menu->redraw = PAUSE_REDRAW_NONE;
        break;
    }

    case PAUSE_SLIDE_ITEMS:
        if (menu->redraw == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->list, TEXT_AREA_ITEMS)
            TEXT_UNMAP(menu, TEXT_AREA_ITEMS);
        }
        else if (menu->redraw == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_ITEMS)
        }

        menu->redraw = PAUSE_REDRAW_TEXTS;
        menu->redrawStep = 1;
        break;

    case PAUSE_PAGE_ITEMS:
    {
        u32 step = menu->redraw;

        if (step == PAUSE_REDRAW_TEXTS)
        {
            s32 idx = ITEM_PICK(menu) - menu->itemRow[menu->itemList];
            u8 y;
            s32 row;
            u8 *lang;

            if (idx < 0)
                idx = menu->itemCount[menu->itemList] + ITEM_PICK(menu) - menu->itemRow[menu->itemList];

            y = 6;

            if (menu->redrawStep == 1)
            {
                TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
                if (menu->itemList == BAG_ITEMS && menu->itemCount[BAG_ITEMS] != 0)
                {
                    draw_text(menu->description, 27, 0, 6,
                              gItemTable[menu->items[ITEM_PICK(menu)]].names[gSys.lang][1], TEXT_NORMAL);
                }
                else if (menu->itemList == BAG_KEY_ITEMS && menu->itemCount[BAG_KEY_ITEMS] != 0)
                {
                    draw_text(menu->description, 27, 0, y,
                              gKeyItemTable[menu->keyItems[ITEM_PICK(menu)]].names[gSys.lang][1],
                              TEXT_NORMAL);
                }
                else if (menu->itemList == BAG_BEANS && menu->itemCount[BAG_BEANS] != 0)
                {
                    draw_text(menu->description, 27, 0, y,
                              gBeanTable[menu->beans[ITEM_PICK(menu)]].names[gSys.lang][1], TEXT_NORMAL);
                }

                TEXT_SHOW(menu, menu->description, TEXT_AREA_DESCRIPTION);
            }

            if (menu->redrawStep == 1)
                TEXT_CLEAR(menu->list, TEXT_AREA_ITEMS);

            for (row = 0, lang = &gSysLang;
                 row < (menu->itemCount[menu->itemList] > 5 ? 6 : menu->itemCount[menu->itemList]); row++)
            {
                u16 savedHp = 0;
                s32 pal = TEXT_NORMAL;
                u8 ids[3] = { menu->items[idx], menu->keyItems[idx], menu->beans[idx] };

                if (menu->itemList == BAG_ITEMS)
                {
                    if ((menu->itemPick[menu->itemList] & ITEM_CHOSEN) &&
                        menu->itemRow[menu->itemList] != row)
                    {
                        pal = TEXT_GREYED;
                    }

                    if (!room->together)
                    {
                        savedHp = gParty->bros[room->leader ^ 1].hp;
                        gParty->bros[room->leader ^ 1].hp = 0;
                    }

                    if (item_find_target(ids[menu->itemList]) == ITEM_TARGET_NONE)
                        pal = TEXT_GREYED;
                    if (gParty->bros[room->leader ^ 1].hp == 0)
                        gParty->bros[room->leader ^ 1].hp = savedHp;
                    if (!(gItemTable[ids[menu->itemList]].flags & ITEM_IN_FIELD))
                        pal = TEXT_GREYED;
                }

                if (menu->itemList == BAG_ITEMS)
                {
                    if (menu->redrawStep == 1)
                    {
                        draw_text_number(menu->list, 18, 144, LIST_ROW_Y(row, 0),
                                         gParty->items[ids[menu->itemList]], pal, 1, NULL);
                    }

                    if (menu->redrawStep == 2)
                    {
                        draw_text(menu->list, 18, 32, LIST_ROW_Y(row, 0),
                                  gItemTable[ids[menu->itemList]].names[*lang][0], pal);
                    }
                }
                else if (menu->itemList == BAG_KEY_ITEMS)
                {
                    if (menu->redrawStep == 2)
                    {
                        draw_text(menu->list, 18, 32, LIST_ROW_Y(row, 0),
                                  gKeyItemTable[ids[menu->itemList]].names[*lang][0], pal);
                    }
                }
                else if (menu->itemList == BAG_BEANS)
                {
                    if (menu->redrawStep == 1)
                    {
                        draw_text_number(menu->list, 18, 144, LIST_ROW_Y(row, 0),
                                         gParty->beans[ids[menu->itemList]], pal, 1, NULL);
                    }

                    if (menu->redrawStep == 2)
                    {
                        draw_text(menu->list, 18, 32, LIST_ROW_Y(row, 0),
                                  gBeanTable[ids[menu->itemList]].names[*lang][0], pal);
                    }
                }

                idx++;
                if (idx >= menu->itemCount[menu->itemList])
                    idx = 0;
            }

            if (menu->redrawStep == 2)
                TEXT_SHOW(menu, menu->list, TEXT_AREA_ITEMS);
        }
        else if (step == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_FREE(menu, menu->list, TEXT_AREA_ITEMS)
            MEM_FILL(0, menu->textMap, BG_MAP_SIZE);
        }
        else if (step == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_ITEMS)
        }

        REDRAW_NEXT_STEP(menu);
        break;
    }

    case PAUSE_SLIDE_GEAR:
    {
        u8 step = menu->redraw;

        if (step == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_UNMAP(menu, TEXT_AREA_GEAR);
            TEXT_FREE(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
            TEXT_UNMAP(menu, TEXT_AREA_GEAR_EFFECTS);
        }
        else if (step == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_ALLOC(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
        }

        menu->redraw = PAUSE_REDRAW_TEXTS;
        menu->redrawStep = 1;
        break;
    }

    case PAUSE_PAGE_GEAR:
    {
        u32 step = menu->redraw;

        if (step == PAUSE_REDRAW_TEXTS)
        {
            u8 worn[3] = { gParty->bros[menu->gearBro].gear[WORN_PANTS],
                           gParty->bros[menu->gearBro].gear[WORN_BADGE],
                           gParty->bros[menu->gearBro].gear[WORN_ACCESSORY] };
            u8 wornOther[3] = { gParty->bros[menu->gearBro ^ 1].gear[WORN_PANTS],
                                gParty->bros[menu->gearBro ^ 1].gear[WORN_BADGE],
                                gParty->bros[menu->gearBro ^ 1].gear[WORN_ACCESSORY] };
            u8 *counts[3] = { gParty->pantsCount, gParty->badgeCount, gParty->accessoryCount };
            u8 effects[3] = { gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].stat2,
                              gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].stat2,
                              gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]].stat };
            u8 *names[3] = {
                gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].names[gSysLang][0],
                gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].names[gSysLang][0],
                gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]].names[gSysLang][0]
            };
            u8 *descs[3] = {
                gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].names[gSysLang][1],
                gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].names[gSysLang][1],
                gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]].names[gSysLang][1]
            };
            u8 *lists[3];

            lists[0] = menu->pants;
            lists[1] = menu->badges;
            lists[2] = menu->accessories;

            if (menu->redrawStep == 2)
            {
                TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
                if (menu->gearList & GEAR_LIST_OPEN)
                {
                    if (GEAR_LIST(menu) == GEAR_PANTS)
                    {
                        const struct GearRow *e = &gPantsTable[lists[GEAR_LIST(menu)][menu->gearCursor]];

                        if ((e->wearers >> menu->gearBro) & 1)
                            draw_text(menu->description, 27, 0, 6, e->names[gSysLang][1], TEXT_NORMAL);
                    }
                    else if (GEAR_LIST(menu) == GEAR_BADGES)
                    {
                        draw_text(menu->description, 27, 0, 6,
                                  gBadgeTable[lists[GEAR_LIST(menu)][menu->gearCursor]].names[gSysLang][1],
                                  TEXT_NORMAL);
                    }
                    else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
                    {
                        draw_text(
                            menu->description, 27, 0, 6,
                            gAccessoryTable[lists[GEAR_LIST(menu)][menu->gearCursor]].names[gSysLang][1],
                            TEXT_NORMAL);
                    }
                }
                else if (IS_GEAR(worn[menu->gearList]))
                {
                    draw_text(menu->description, 27, 0, 6, descs[menu->gearList], TEXT_NORMAL);
                }

                TEXT_SHOW(menu, menu->description, TEXT_AREA_DESCRIPTION);
            }

            if (menu->redrawStep == 1)
            {
                TEXT_CLEAR(menu->list, TEXT_AREA_GEAR);
                if (menu->gearList & GEAR_LIST_OPEN)
                {
                    s32 idx;
                    s32 row;
                    u8 *lang;
                    u8 id;

                    if (menu->gearCursor + menu->gearRow < menu->gearCount[GEAR_LIST(menu)])
                        idx = menu->gearCursor + menu->gearRow;
                    else
                        idx = menu->gearRow - (menu->gearCount[GEAR_LIST(menu)] - menu->gearCursor);

                    if (IS_GEAR(worn[GEAR_LIST(menu)]))
                        draw_text(menu->list, 17, 32, 7, names[GEAR_LIST(menu)], TEXT_ON_BOX);

                    for (row = 0, lang = &gSysLang;
                         row < (menu->gearCount[GEAR_LIST(menu)] > 5 ? 6 : menu->gearCount[GEAR_LIST(menu)]);
                         row++)
                    {
                        s32 pal = TEXT_NORMAL;

                        if (GEAR_LIST(menu) == GEAR_PANTS)
                            id = menu->pants[idx];
                        else if (GEAR_LIST(menu) == GEAR_BADGES)
                            id = menu->badges[idx];
                        else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
                            id = menu->accessories[idx];

                        if (!room->together && room->leader != menu->gearBro)
                            pal = TEXT_GREYED;
                        if (counts[GEAR_LIST(menu)][id] == 1 && wornOther[GEAR_LIST(menu)] == id)
                            pal = TEXT_GREYED;

                        if (GEAR_LIST(menu) == GEAR_PANTS)
                        {
                            if (!((gPantsTable[id].wearers >> menu->gearBro) & 1))
                                pal = TEXT_GREYED;
                            draw_text_number(menu->list, 17, 128, LIST_ROW_Y(row, 24), gParty->pantsCount[id],
                                             pal, 1, NULL);
                            draw_text(menu->list, 17, 24, LIST_ROW_Y(row, 24),
                                      gPantsTable[id].names[*lang][0], pal);
                        }
                        else if (GEAR_LIST(menu) == GEAR_BADGES)
                        {
                            draw_text_number(menu->list, 17, 128, LIST_ROW_Y(row, 24), gParty->badgeCount[id],
                                             pal, 1, NULL);
                            draw_text(menu->list, 17, 24, LIST_ROW_Y(row, 24),
                                      gBadgeTable[id].names[*lang][0], pal);
                        }
                        else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
                        {
                            draw_text(menu->list, 17, 24, LIST_ROW_Y(row, 24),
                                      gAccessoryTable[id].names[*lang][0], pal);
                        }

                        idx--;
                        if (idx < 0)
                            idx = menu->gearCount[GEAR_LIST(menu)] - 1;
                    }
                }
                else
                {
                    if (IS_GEAR(gParty->bros[menu->gearBro].gear[WORN_PANTS]))
                    {
                        draw_text(
                            menu->list, 17, 32,
                            39 - GAME_FLAG(FLAG_BADGES) * 16 - GAME_FLAG(FLAG_ACCESSORIES) * 8,
                            gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].names[gSys.lang][0],
                            TEXT_ON_BOX);
                    }

                    if (GAME_FLAG(FLAG_BADGES) && IS_GEAR(gParty->bros[menu->gearBro].gear[WORN_BADGE]))
                    {
                        draw_text(
                            menu->list, 17, 32, 55 - GAME_FLAG(FLAG_ACCESSORIES) * 16,
                            gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].names[gSys.lang][0],
                            TEXT_ON_BOX);
                    }

                    if (GAME_FLAG(FLAG_ACCESSORIES) &&
                        IS_GEAR(gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]))
                    {
                        draw_text(menu->list, 17, 32, 63,
                                  gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]]
                                      .names[gSys.lang][0],
                                  TEXT_ON_BOX);
                    }
                }

                TEXT_SHOW(menu, menu->list, TEXT_AREA_GEAR);
            }

            if (menu->redrawStep == 2)
            {
                TEXT_CLEAR(menu->effects, TEXT_AREA_GEAR_EFFECTS);
                if (menu->gearList & GEAR_LIST_OPEN)
                {
                    u8 effect = GEAR_STAT_NONE;

                    if (GEAR_LIST(menu) == GEAR_PANTS)
                    {
                        if ((gPantsTable[lists[GEAR_LIST(menu)][menu->gearCursor]].wearers >> menu->gearBro) &
                            1)
                        {
                            effect = gPantsTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat2;
                        }
                    }
                    else if (GEAR_LIST(menu) == GEAR_BADGES)
                    {
                        effect = gBadgeTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat2;
                    }
                    else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
                    {
                        effect = gAccessoryTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat;
                    }

                    if (effect < GEAR_STAT_MAX_HP)
                    {
                        u8 x = gGearEffectTexts[effect].icon ? 128 : 107;

                        if (effect != effects[GEAR_LIST(menu)])
                        {
                            draw_text(menu->effects, 26, x, 2, gGearEffectTexts[effect].names[gSys.lang][0],
                                      TEXT_ON_BOX);
                        }
                    }
                }

                if (worn[GEAR_LIST(menu)] != GEAR_NONE && effects[GEAR_LIST(menu)] < GEAR_STAT_MAX_HP)
                {
                    u8 x = gGearEffectTexts[effects[GEAR_LIST(menu)]].icon ? 24 : 3;

                    draw_text(menu->effects, 26, x, 2,
                              gGearEffectTexts[effects[GEAR_LIST(menu)]].names[gSys.lang][0], TEXT_ON_BOX);
                }

                TEXT_SHOW(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS);
            }
        }
        else if (step == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_FREE(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_FREE(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
            MEM_FILL(0, menu->textMap, BG_MAP_SIZE);
        }
        else if (step == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_ALLOC(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
        }

        REDRAW_NEXT_STEP(menu);
        break;
    }

    case PAUSE_SLIDE_STATUS:
        if (menu->redraw == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->list, TEXT_AREA_STATUS_GEAR)
            TEXT_UNMAP(menu, TEXT_AREA_STATUS_GEAR);
        }
        else if (menu->redraw == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_STATUS_GEAR)
        }

        menu->redraw = PAUSE_REDRAW_TEXTS;
        break;

    case PAUSE_PAGE_STATUS:
    {
        u32 step = menu->redraw;

        if (step == PAUSE_REDRAW_TEXTS)
        {
            TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
            TEXT_SHOW(menu, menu->description, TEXT_AREA_DESCRIPTION);
            TEXT_CLEAR(menu->list, TEXT_AREA_STATUS_GEAR);
            if (gParty->bros[menu->statusBro].gear[WORN_PANTS] != GEAR_NONE)
            {
                draw_text(menu->list, 15, 16,
                          18 - GAME_FLAG(FLAG_BADGES) * 5 - GAME_FLAG(FLAG_ACCESSORIES) * 6,
                          gPantsTable[gParty->bros[menu->statusBro].gear[WORN_PANTS]].names[gSys.lang][0],
                          TEXT_ON_BOX);
            }

            if (gParty->bros[menu->statusBro].gear[WORN_BADGE] != GEAR_NONE)
            {
                draw_text(menu->list, 15, 16, 18 - status_row_shift(GAME_FLAG(FLAG_ACCESSORIES)),
                          gBadgeTable[gParty->bros[menu->statusBro].gear[WORN_BADGE]].names[gSys.lang][0],
                          TEXT_ON_BOX);
            }

            if (gParty->bros[menu->statusBro].gear[WORN_ACCESSORY] != GEAR_NONE)
            {
                draw_text(
                    menu->list, 15, 16, 29,
                    gAccessoryTable[gParty->bros[menu->statusBro].gear[WORN_ACCESSORY]].names[gSys.lang][0],
                    TEXT_ON_BOX);
            }

            TEXT_SHOW(menu, menu->list, TEXT_AREA_STATUS_GEAR);
        }
        else if (step == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_FREE(menu, menu->list, TEXT_AREA_STATUS_GEAR)
            MEM_FILL(0, menu->textMap, BG_MAP_SIZE);
        }
        else if (step == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_STATUS_GEAR)
        }

        menu->redraw = PAUSE_REDRAW_NONE;
        break;
    }
    }

    dma_copy_or_queue(menu->textMap, BG_MAP(26), BG_MAP_SIZE, 32, DMA_AT_ONCE);
}
