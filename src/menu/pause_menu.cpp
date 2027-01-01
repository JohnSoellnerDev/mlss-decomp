/* The pause menu: opening and closing it, the keys and the sprites of each page (overview, items, gear,
 * status and map), its texts, and how it goes from one page to another. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_draw.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/mt19937.h"
#include "math/spline_path.h"
#include "menu/file_select.h"
#include "menu/gear.h"
#include "menu/items.h"
#include "menu/menu_draw.h"
#include "menu/menu_sprites.h"
#include "menu/pause_menu_view.h"
#include "script/script_vars.h"
#include "struct/area_entry.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/map_picture.h"
#include "struct/map_units.h"
#include "struct/menu_sound.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/spline_path.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"
#include "text/get_font.h"

u16 *gCircleWindowNext;

/* gPauseMenuScripts: 0x10 bytes each */
struct PauseMenuScript
{
    ScriptAddr before; /* 0: none */
    ScriptAddr script;
    u8 filler8[0xC - 0x8];
    u8 page;
    u8 fillerD[0x10 - 0xD];
};

static u16 *gCircleWindowLines;
static u32 sUnused1; /* nothing uses these two */
static u32 sUnused2;

#include "data/menu/pause_menu/gPauseMenuScripts_refs.inc"

PauseMenuScript gPauseMenuScripts[] = {
#include "data/menu/pause_menu/gPauseMenuScripts.inc"
};

#include "data/menu/pause_menu/gMenuTextLists_refs.inc"

/* per language: the texts of the pause menu, the file select screen and the save menu */
MenuTexts gMenuTextLists[] = {
#include "data/menu/pause_menu/gMenuTextLists.inc"
};

MenuTexts *gPauseMenuTexts[] = {
#include "data/menu/pause_menu/gPauseMenuTexts.inc"
};

MenuTexts *gFileSelectTexts[] = {
#include "data/menu/pause_menu/gFileSelectTexts.inc"
};

MenuTexts *gSaveMenuTexts[] = {
#include "data/menu/pause_menu/gSaveMenuTexts.inc"
};

MapPlace gMapPlaces[] = {
#include "data/menu/pause_menu/gMapPlaces.inc"
};

/* Nothing reads it */
u32 gUnusedOffsets[] = {
#include "data/menu/pause_menu/gUnusedOffsets.inc"
};

/* Lists a bag, also the items that are of no use here. */
static u8 menu_items(u8 bag, u8 *out)
{
    return item_list_fill(out, bag == BAG_ITEMS ? ITEM_ANYWHERE : ITEM_IN_FIELD, bag);
}

/* 99 hours and 59 minutes, in frames */
#define MAX_PLAY_TIME ((99 * 60 + 59) * 60 * 60)

/* What PauseMenu::slider_step returns once the slider has got to its place */
#define SLIDE_AT_PAGE 1

#define SLIDE_AT_OVERVIEW 2

/* Where the slider rests on the overview */
#define SLIDER_REST 0x60

static void pause_circle_window_vblank(void);

PauseMenuView::PauseMenuView(u8 prio, const char *tag) : Task(prio, tag) {}

/* Opens the pause menu. It changes the repeat of the keys until it is closed. */
PauseMenu::PauseMenu(u32 prio, const char *tag, u32 mode, s32 b, u32 flag) : Task(prio, tag)
{
    this->mode = mode;
    keys = &gSys.keys[KEY_SLOT_GAME];
    savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;

    savedKeyDelay = keys->delay;
    savedKeyInterval = keys->interval;
    keys->delay = 10;
    keys->interval = 8;

    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    Task *child = new (HEAP_IWRAM, "TMDR", true) PauseMenuView(8, "TMDR");
    this->child = child;

    fader = new (HEAP_IWRAM, "FADE", true) PaletteFader(8, "FADE", 8);
    spline = new (HEAP_IWRAM, "BSPL", true) SplinePath();
    this->child->parent = this;
}

/* Frees the menu's buffers, sprites and scripts when it closes. */
PauseMenu::~PauseMenu()
{
    /* the window and blending registers go back to zero */
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;

    for (s32 i = 10; i >= 0; i--)
    {
        delete[] pageMaps[i];
    }

    /* the map picture is freed only when the map flag is set and the mode is the player's */
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP) && mode == PAUSE_MODE_PLAYER)
        delete mapPicture;

    delete script;
    sprites_free();

    /* the two label pictures are freed */
    for (s32 j = 1; j >= 0; j--)
    {
        delete[] labelGfx[j];
    }

    delete[] tweens;
    delete[] layers;
    delete[] lineTable;
    delete[] textMap;

    delete spline;
    delete fader;
    delete child;
}

/* ==========================================================================
 * The pause menu: setup and its frames
 * ========================================================================== */

/* One frame of the pause menu: loads its lists, graphics and maps in several steps, then runs the page that
 * is open. */
void PauseMenu::run()
{
    Room *room = (Room *)parent;
    s32 size;

    switch (state)
    {
    case PAUSE_SETUP:
        /* the background tiles are cleared, then the line table of the round window is made */
        gMemFill(0, BG_TILES(0, 0), 4 * BG_CHAR_SIZE);
        textMap = new (HEAP_EWRAM, "MMSB", true) u16[BG_MAP_SIZE / sizeof(u16)];
        lineTable = new (HEAP_EWRAM, "MRST", true) u8[SCREEN_HEIGHT * sizeof(u16)];
        gCircleWindowLines = gCircleWindowNext = lineTable;
        s32 i;

        /* each line of the screen gets the left and right edges of a round window */
        for (i = 0; i < SCREEN_HEIGHT; i++)
        {
            u16 dy = i;

            if (dy <= 46)
                dy = 46 - dy;
            else
                dy -= 46;

            s32 halfWidth = 0;
            if (dy < 30)
                halfWidth = gSqrt(841 - dy * dy);

            u16 win = 0;
            if (halfWidth < 40)
                win = ((40 - halfWidth) << 8) | (40 + halfWidth);
            gCircleWindowNext[i] = win;
        }

        /* the round window starts again from its first line */
        gCircleWindowNext = gCircleWindowLines;
        layers = new (HEAP_EWRAM, "MBGW", true) BgLayer[PAUSE_LAYERS];
        tweens = new (HEAP_EWRAM, "MEVD", true) TweenEntry[PAUSE_TWEENS];

        /* the player's menu starts on the overview; the map row is added if the room has a map */
        if (mode == PAUSE_MODE_PLAYER)
        {
            page = PAUSE_PAGE_OVERVIEW;
            row = 0;
            rowCount = test_flag(gGameVars->roomFlags, NULL, FLAG_MAP) ? 4 : 3;
        }
        else
        {
            /* a script opens the menu on the page it names */
            page = gPauseMenuScripts[mode].page;
            switch (page)
            {
            case PAUSE_PAGE_OVERVIEW:
                row = 0;
                break;
            case PAUSE_PAGE_ITEMS:
                row = 0;
                break;
            }

            rowCount = test_flag(gGameVars->roomFlags, NULL, FLAG_MAP) ? 4 : 3;
        }

        /* the slide and transition state starts at zero */
        slideSpeed = 1;
        slidePhase = 0;
        redraw = PAUSE_REDRAW_NONE;
        redrawStep = 0;
        transActive = 0;
        transTicks = 0;

        /* the counts of the three bags: items, key items and beans */
        itemCount[BAG_ITEMS] = menu_items(BAG_ITEMS, items);
        itemCount[BAG_KEY_ITEMS] = menu_items(BAG_KEY_ITEMS, keyItems);
        itemCount[BAG_BEANS] = menu_items(BAG_BEANS, &keyItems[sizeof(keyItems)]);
        itemList = BAG_ITEMS;

        /* no item is picked and the lists start at the top */
        for (s32 i = 0; i < BAGS; i++)
        {
            itemPick[i] = 0;
            itemRow[i] = 0;
        }

        /* the list that opens first: the first bag with items */
        for (s32 i = 0; i < BAGS; i++)
        {
            if (itemCount[i] != 0)
            {
                itemList = i;
                break;
            }
        }

        /* the stat reel starts at zero, showing the rolls */
        rebuildItem = 0;
        reelMode = STAT_REEL_ROLLS;
        reelStat = 0;
        reelPrev = 0;
        reelTimer = 0;

        /* the gear page starts on the pants, for the first bro */
        gearList = GEAR_PANTS;
        gearBro = 0;
        gearState = PAUSE_BRO_SHOWN;
        gearSwap = 0;
        gearCursor = 45;
        gearRow = 0;

        /* the three gear lists are filled */
        gearCount[GEAR_PANTS] = gear_list_fill(GEAR_PANTS, pants, 0);
        gearCount[GEAR_BADGES] = gear_list_fill(GEAR_BADGES, badges, 0);
        gearCount[GEAR_ACCESSORIES] = gear_list_fill(GEAR_ACCESSORIES, accessories, 0);
        statusBro = 0;
        statusState = PAUSE_BRO_SHOWN;
        busy = PAGE_FADE_NONE;
        mapNames = 0;

        /* the map page: the names of the two areas, one for each bro */
        if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP) && mode == PAUSE_MODE_PLAYER)
        {
            u32 **fonts = get_font(1);

            area[room->leader] = gAreaEntryTable[room->room].layout;

            /* the other bro is in the same room, unless he is somewhere else */
            if (room->together || room->leftBro == NO_BRO_LEFT)
                area[1 - room->leader] = gAreaEntryTable[room->room].layout;
            else
                area[1 - room->leader] = gAreaEntryTable[room->leftBroRoom].layout;

            /* no area name: no map names are shown */
            if (area[room->leader] == 0)
            {
                mapNames = NO_MAP;
            }
            else
            {
                /* label 0: the current area; label 1: the goal of the map */
                for (s32 n = 0; n < 2; n++)
                {
                    u8 *text;

                    labelWidth[n] = 0;

                    /* the goal label is left out when there is no goal or it is this area */
                    if (n != 0)
                    {
                        if (read_var(VAR_MAP_GOAL) == 0 || area[room->leader] == read_var(VAR_MAP_GOAL))
                        {
                            labelGfx[n] = NULL;
                            break;
                        }

                        if (area[room->leader] == PLACE_SE_BEANBEAN_WOOHOO &&
                            read_var(VAR_MAP_GOAL) == PLACE_WOOHOO_HOONIVERSITY)
                        {
                            labelGfx[n] = NULL;
                            break;
                        }

                        if (area[room->leader] == PLACE_HOOHOO_VILLAGE &&
                            read_var(VAR_MAP_GOAL) == PLACE_HOOHOO_MOUNTAIN)
                        {
                            labelGfx[n] = NULL;
                            break;
                        }

                        text = area_name(gMapPlaces[read_var(VAR_MAP_GOAL)].text);
                    }
                    else
                    {
                        text = room_area_name(room->room);
                    }

                    /* the width of the label is the sum of the letters' widths */
                    while (*text != 0)
                    {
                        s32 c;

                        /* commands in the text are skipped */
                        do
                        {
                            c = *text++;
                        } while (c == TEXT_COMMAND);

                        /* a letter code says which font set it uses */
                        s32 font = 0xFF - c;
                        if (font == GLYPH_SET_NONE)
                            break;

                        /* fonts 0 and 1 take a second byte for the letter */
                        if (font > 1)
                        {
                            font = 0;
                        }
                        else
                        {
                            if (fonts[font] == NULL)
                                continue;

                            c = *text++;
                        }

                        labelWidth[n] += ((fonts[font][(c / 8) + 1] >> ((c & 7) * 4)) & 0xF) + 1;
                    }

                    /* a label without letters is not drawn */
                    if (labelWidth[n] == 0)
                    {
                        labelGfx[n] = NULL;
                    }
                    else
                    {
                        /* the width is rounded up to whole tiles, with one more tile */
                        labelWidth[n] = ((labelWidth[n] + 7) & ~7) + 8;

                        /* the tiles start at the next 0x20 boundary of the block */
                        labelGfx[n] = new (HEAP_EWRAM, "MMPP", true) u8[labelWidth[n] * 8 + 32];
                        u8 *dst = (u8 *)(((u32)labelGfx[n] + 31) & ~31);

                        /* the text is drawn again: the goal, or the current area */
                        if (n != 0)
                        {
                            u16 layout = read_var(VAR_MAP_GOAL);

                            text = area_name(gMapPlaces[layout].text);
                        }

                        else
                            text = room_area_name(room->room);

                        draw_text_line(dst, labelWidth[n] >> 3, 0, 0, text, 2);
                    }
                }

                /* the label of the area is placed on its place on the map */
                if (labelGfx[0] != NULL)
                {
                    labelX[0] = gMapPlaces[area[room->leader]].x;
                    if (labelX[0] + labelWidth[0] >= SCREEN_WIDTH)
                        labelX[0] = 239 - labelWidth[0];

                    labelY[0] = gMapPlaces[area[room->leader]].y + 4;
                    if (labelY[0] + 16 >= SCREEN_HEIGHT)
                        labelY[0] = gMapPlaces[area[room->leader]].y - 4;
                }

                /* the goal label is placed the same way */
                if (labelGfx[1] != NULL)
                {
                    labelX[1] = gMapPlaces[read_var(VAR_MAP_GOAL)].x;
                    if (labelX[1] + labelWidth[1] >= SCREEN_WIDTH)
                        labelX[1] = 239 - labelWidth[1];

                    labelY[1] = gMapPlaces[read_var(VAR_MAP_GOAL)].y + 4;
                    if (labelY[1] + 12 >= SCREEN_HEIGHT)
                        labelY[1] = gMapPlaces[read_var(VAR_MAP_GOAL)].y - 4;

                    if (labelY[1] - labelY[0] > -12 && labelY[1] - labelY[0] < 12)
                    {
                        if (labelY[0] < SCREEN_HEIGHT / 2)
                        {
                            if (labelY[1] < labelY[0])
                                labelY[0] += 12;
                            else
                                labelY[1] += 12;
                        }
                        else if (labelY[1] < labelY[0])
                        {
                            labelY[1] -= 12;
                        }
                        else
                        {
                            labelY[0] -= 12;
                        }
                    }
                }
            }
        }
        else
        {
            labelGfx[0] = NULL;
            labelGfx[1] = NULL;
        }

        /* the marks, the star pieces and the neon eggs start empty */
        for (s32 i = 0; i < 2; i++)
            marks[i] = NULL;

        mark = NULL;
        for (s32 i = 0; i < 4; i++)
            starPieces[i] = NULL;
        for (s32 i = 0; i < 7; i++)
            neonEggs[i] = NULL;

        blendLo = 0;
        blendHi = 4;
        waveFlag = 0;
        waveTimer = 0;
        slideMax = 0;

        /* the menu now loads its graphics, one step per frame */
        state = PAUSE_UNPACK_SPRITES;
        break;

    case PAUSE_UNPACK_SPRITES:
        gUnpackTask = NULL;
        gSys.palMask = 0;

        /* the sprites, then the sprites of the language, go into one block */
        packed = menu_gfx_get(MENU_GFX_SPRITES, NULL);
        gfxSize = read_packed_length(packed);
        work = heap_alloc_block(HEAP_EWRAM, gfxSize, "WORK");
        gRamDecompressRoutine(packed, work);
        packed = menu_gfx_get(gSys.lang + MENU_GFX_SPRITES_LANG, NULL);
        unpack_to(packed, work + 160 * TILE_SIZE_4BPP, 0);

        state = PAUSE_COPY_SPRITES;
        break;

    case PAUSE_COPY_SPRITES:
        /* the block is copied to the sprite tiles, then freed */
        CpuCopy32(work, OBJ_TILES(32), gfxSize);
        heap_free(work);
        state = PAUSE_INIT_SPRITES;
        break;

    case PAUSE_INIT_SPRITES:
        sprites_init(gfxSize + 32 * TILE_SIZE_4BPP, 0, 0, 0);
        state = PAUSE_MAKE_SPRITES;
        break;

    case PAUSE_MAKE_SPRITES:
        create_sprites();
        state = PAUSE_MAKE_TEXTS;
        break;

    /* the menu's script is made; it prints the texts into VRAM */
    case PAUSE_MAKE_TEXTS:
    {
        MenuScript *script = new (HEAP_IWRAM, "TMEV", false) MenuScript(7, "TMEV");

        this->script = script;
        script->parent = this;
        gMemFill(0, BG_TILES(2, 0), BG_CHAR_SIZE);
        textHeap = this->script->init_text(0, 15, VRAM + 2 * BG_CHAR_SIZE, 600 * TILE_SIZE_4BPP, textMap, 0,
                                           896 * TILE_SIZE_4BPP, 15, 0);
        redraw = PAUSE_REDRAW_ALLOC;
        texts_redraw();

        /* the map picture is loaded only for a player with a map */
        if (!test_flag(gGameVars->roomFlags, NULL, FLAG_MAP) || mode != PAUSE_MODE_PLAYER)
            state = PAUSE_UNPACK_TILES;
        else
            state = PAUSE_LOAD_MAP_PICTURE;

        break;
    }

    case PAUSE_LOAD_MAP_PICTURE:
        mapPicture = new (HEAP_IWRAM, "TMAP", true) MapPicture(8, "TMAP", MAP_OF_THE_WORLD, 7);
        state = PAUSE_UNPACK_TILES;
        break;

    case PAUSE_UNPACK_TILES:
        /* the background graphics are unpacked in a work block */
        vramEnd = 0;
        packed = menu_gfx_get(MENU_GFX_PAUSE_BG, NULL);
        mapSize = read_packed_length(packed);
        work = heap_alloc_block(HEAP_EWRAM, mapSize, "WORK");
        gRamDecompressRoutine(packed, work);
        packed = menu_gfx_get(gSys.lang + MENU_GFX_PAUSE_BG_LANG, NULL);
        unpack_to(packed, work + 448 * TILE_SIZE_4BPP, 0);

        state = PAUSE_COPY_TILES;
        break;

    case PAUSE_COPY_TILES:
        /* the tiles go to VRAM; the next free space starts at a whole map */
        CpuCopy32(work, BG_VRAM + vramEnd, mapSize);
        heap_free(work);
        vramEnd += mapSize;
        if (MOD(vramEnd, BG_MAP_SIZE) != 0)
            vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;

        state = PAUSE_LOAD_MAPS;
        break;

    case PAUSE_LOAD_MAPS:
    {
        s32 i;

        /* the first three maps are the backgrounds, the others are the pages */
        u8 ids[16] = { MENU_GFX_SUITCASE_MAP,       MENU_GFX_PASSPORTS_MAP,
                       MENU_GFX_EMPTY_MAP,          MENU_GFX_ITEMS_MARIO_MAP,
                       MENU_GFX_ITEMS_LUIGI_MAP,    MENU_GFX_ITEMS_LIST_MAP,
                       MENU_GFX_STATUS_MARIO_MAP,   MENU_GFX_STATUS_MARIO_STATS_MAP,
                       MENU_GFX_STATUS_LUIGI_MAP,   MENU_GFX_STATUS_LUIGI_STATS_MAP,
                       MENU_GFX_GEAR_MARIO_MAP,     MENU_GFX_GEAR_LUIGI_MAP,
                       MENU_GFX_GEAR_LIST_MAP,      MENU_GFX_GEAR_SLOT_MAP,
                       MENU_GFX_GEAR_TWO_SLOTS_MAP, MENU_GFX_GEAR_THREE_SLOTS_MAP };
        s32 k = 0;

        /* the three backgrounds go into VRAM, one after the other */
        for (i = 0; i <= 2; i++)
        {
            packed = menu_gfx_get(ids[i], NULL);
            bgBase[i] = vramEnd;
            gMemFill(0, BG_VRAM + vramEnd, BG_MAP_SIZE);
            mapSize = unpack_to(packed, BG_VRAM + vramEnd, 0);
            vramEnd += mapSize;
            if (MOD(vramEnd, BG_MAP_SIZE) != 0)
                vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;
        }

        /* the page maps are unpacked into RAM, and copied to VRAM when a page opens */
        for (i = 0; i <= 10; i++, k++)
        {
            pageMaps[i] = new (HEAP_EWRAM, "MSCR", true) u8[BG_MAP_SIZE];

            /* the last page depends on the badges and the accessories the player has */
            if (i == 10)
            {
                if (test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES))
                    i = 11;
                if (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES))
                    i++;
            }

            packed = menu_gfx_get(ids[i + 3], NULL);
            mapSize = unpack_to(packed, pageMaps[k], 0);
        }

        state = PAUSE_SET_DISPLAY;
        break;
    }

    /* the palettes: the normal ones, or those for the Game Boy Player */
    case PAUSE_SET_DISPLAY:
        if (!gSys.gbPlayer)
            packed = menu_gfx_get(MENU_GFX_PAUSE_PALETTES, &size);
        else
            packed = menu_gfx_get(MENU_GFX_PAUSE_PALETTES_GBPLAYER, &size);

        CpuCopy32(packed, BG_PALETTE(0), size);
        gSys.bgPalDirty = ALL_PALETTES;
        REG_BUF_BG0VOFS = 224;

        /* the layers start at their places */
        REG_BUF_BG1HOFS = layers[2].x = 0;
        REG_BUF_BG1VOFS = layers[2].pos = 0;
        REG_BUF_BG2HOFS = layers[1].x = 0;
        REG_BUF_BG2VOFS = layers[1].pos = 0;
        REG_BUF_BG3HOFS = layers->x = 0;
        REG_BUF_BG3VOFS = layers->pos = 96;

        /* the backgrounds use the three maps in VRAM */
        REG_BUF_BG0CNT = BGCNT_SCREENBASE(bgBase[2] >> 11);
        REG_BUF_BG3CNT = BGCNT_SCREENBASE(bgBase[0] >> 11) | BGCNT_PRIORITY(3);
        REG_BUF_BG2CNT = BGCNT_SCREENBASE(bgBase[1] >> 11) | BGCNT_PRIORITY(2);
        dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                  (DISPCNT_BG0_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);

        /* window 0 covers the lower part of the screen, from line 144 */
        REG_BUF_WIN0H = WIN_RANGE(0, SCREEN_WIDTH);
        REG_BUF_WIN0V = WIN_RANGE(144, SCREEN_HEIGHT);
        REG_BUF_WININ = WIN_ALL_LAYERS;
        REG_BUF_WINOUT = WIN_OTHER(WIN_BG_ALL | WIN_OBJ);
        REG_BUF_BLDCNT = BLDCNT_TGT1_BG0 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG1 | BLDCNT_TGT2_BG2 |
                         BLDCNT_TGT2_BG3 | BLDCNT_TGT2_OBJ;
        REG_BUF_BLDALPHA = (blendHi << 8) | blendLo;

        state = PAUSE_WAIT_UNPACK;
        break;

    case PAUSE_WAIT_UNPACK:
        /* the menu waits until all unpacking is done */
        if (gUnpackQueueCount != 0)
            break;

        /* a player with a map waits for the map picture too */
        if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP) && mode == PAUSE_MODE_PLAYER)
        {
            if (mapPicture->phase != 0)
                break;

            CpuCopy32(mapPicture->paletteBuf, BG_PALETTE(7), 5 * PALETTE_SIZE);
            gSys.bgPalDirty = ALL_PALETTES;
        }

        /* the unpack queue runs from now on, in the frames */
        gUnpackTask = unpack_queue_run;
        state = PAUSE_SHOW_TITLE;
        redraw = PAUSE_REDRAW_TEXTS;

        /* a script opens the menu: it plays its opening part */
        if (mode != PAUSE_MODE_PLAYER)
        {
            this->script->start(gPauseMenuScripts[mode].before);
            state = PAUSE_RUN_SCRIPT;
        }

        break;

    case PAUSE_SHOW_TITLE:
        /* the title of the page comes in, with a sound and a fade */
        if (pageTitle->hold)
        {
            play_sound(SE_MENU_OPEN, -1);
            fade_in();
            pageTitle->hold = 0;
            waveFlag = 1;
        }

        state = PAUSE_WAIT_TITLE;
        break;

    case PAUSE_WAIT_TITLE:
        /* when the title is in, the layers are set for the page */
        if (pageTitle->animDone)
        {
            sprite_turn_off(pageTitle);
            waveFlag = 0;
            REG_BUF_WININ = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            transition_step();
            state = PAUSE_OPEN;
        }

        break;

    case PAUSE_FADE_IN:
        /* the palettes fade in, unless a page is already fading */
        if (busy != PAGE_FADE_RUNS)
            fade_in();

        state = PAUSE_WAIT_FADE_IN;
        break;

    case PAUSE_WAIT_FADE_IN:
        if (!fade_busy())
            state = PAUSE_OPEN;

        break;

    case PAUSE_OPEN:
        /* each frame: the input; leaving the menu starts the fade out */
        switch (input())
        {
        case 1: /* never returned */
            break;
        case PAUSE_LEAVE:
            state = PAUSE_FADE_OUT;
            break;
        }

        break;

    case PAUSE_RUN_SCRIPT:
        /* the opening part of the script is done: the title comes, then the page's script starts */
        if (this->script->mode() == 1)
        {
            state = PAUSE_SHOW_TITLE;
            this->script->start(gPauseMenuScripts[mode].script);
        }

        break;

    case PAUSE_FADE_OUT:
        fade_out();
        state = PAUSE_CLOSE;
        break;

    case PAUSE_CLOSE:
        /* once the fade is done, the menu is removed and the room goes on */
        if (!fade_busy())
        {
            /* the gear page's interrupt and DMA are stopped */
            if (page == PAUSE_PAGE_GEAR)
            {
                set_irq_callback(IRQ_SLOT_VBLANK, NULL);
                DmaStop(0);
            }

            /* the backdrop and the key settings are restored */
            BG_PALETTE(0)[0] = 0;
            gSys.bgPalDirty = 1;
            gSys.keyMask = savedKeyMask;
            keys->delay = savedKeyDelay;
            keys->interval = savedKeyInterval;

            delete this;
            room->resume();
        }

        break;
    }
}

/* ==========================================================================
 * Button input: the page that is open
 * ========================================================================== */

/* One frame of the open menu: waits while a page slides in or out, else runs the page. On the gear page the
 * icon of a gear that is put on flies to its place first. Returns PAUSE_LEAVE when the menu is to close. */
u8 PauseMenu::input()
{
    if (busy != PAGE_FADE_NONE)
    {
        /* five frames before the fade ends, the fade holds */
        if (fader->fadeFrames - fader->fadeLevel == 5)
        {
            fader->fade_hold();
            busy = PAGE_FADE_HELD;
        }

        /* the held fade goes on once the page is on screen */
        if (busy == PAGE_FADE_HELD)
        {
            if (page <= PAUSE_PAGE_MAP)
            {
                fader->fade_resume(1);
                busy = PAGE_FADE_BACK;
            }
        }
        else if (busy == PAGE_FADE_BACK)
        {
            /* the fade is back at its end: the page is free again */
            if (fader->fade_state() == PALETTE_FADE_NONE)
            {
                busy = PAGE_FADE_NONE;

                /* on the key items list the picture of the item comes back */
                if (page == PAUSE_PAGE_ITEMS && itemList == BAG_KEY_ITEMS)
                    sprite_turn_on(item);
            }
        }

        return 0;
    }

    /* a script closes the menu when it asks for it */
    if (mode != PAUSE_MODE_PLAYER && script->mode() == 0)
    {
        script->freeze();
        return PAUSE_LEAVE;
    }

    /* each page has its own input */
    switch (page)
    {
    case PAUSE_PAGE_OVERVIEW:
        if (overview_input() == PAUSE_LEAVE)
            return PAUSE_LEAVE;

        break;

    case PAUSE_PAGE_ITEMS:
        items_input();
        break;

    case PAUSE_PAGE_GEAR:
        /* the icon of the gear flies to the bro; then the gear is put on */
        if (gearSwap == 1)
        {
            if (!spline->step(&iconX, &iconY))
            {
                u8 *rows[3];

                rows[0] = pants;
                rows[1] = badges;
                rows[2] = accessories;

                sprite_set_anim(badge, 6, -1, NULL, 0);
                sprite_turn_on(badge);
                badge->endMode = ANIM_VANISH;

                /* the gear goes on, and the text is redrawn */
                u32 row = gearList & GEAR_INDEX_MASK;
                gear_equip(row, rows[row][gearCursor], gearBro, 0);
                gearSwap = 2;
                redraw = PAUSE_REDRAW_TEXTS;
                redrawStep = 1;
                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (gearSwap == 2)
        {
            if (badge->animDone)
                gearSwap = 0;
        }
        else
        {
            /* no flying gear: the gear page takes the buttons */
            gear_input();
        }

        break;

    case PAUSE_PAGE_STATUS:
        status_input();
        break;

    case PAUSE_PAGE_MAP:
        map_input();
        break;
    }

    return 0;
}

/* ==========================================================================
 * The overview: its rows and the pages it opens
 * ========================================================================== */

/* The overview: Up and Down choose a page, A opens it, B or Select closes the menu (returns PAUSE_LEAVE). */
u8 PauseMenu::overview_input()
{
    /* up and down move the row, and wrap around */
    if (keys->fired & DPAD_UP)
    {
        if (row == 0)
            row = rowCount - 1;
        else
            row--;

        play_sound(SE_MENU_MOVE, -1);
        redraw = PAUSE_REDRAW_TEXTS;
        cursor->y = row * 24 - (rowCount * 8 - 70);
        title->y = row * 24 - (rowCount * 8 - 70);

        /* the title picture follows the row */
        if (!test_flag(gGameVars->roomFlags, NULL, FLAG_MAP) && row == rowCount)
            sprite_set_anim(title, row + 2, 0, NULL, 0);
        else
            sprite_set_anim(title, row + 1, 0, NULL, 0);
    }
    else if (keys->fired & DPAD_DOWN)
    {
        if (row == rowCount - 1)
            row = 0;
        else
            row++;

        play_sound(SE_MENU_MOVE, -1);
        redraw = PAUSE_REDRAW_TEXTS;
        cursor->y = row * 24 - (rowCount * 8 - 70);
        title->y = row * 24 - (rowCount * 8 - 70);

        if (!test_flag(gGameVars->roomFlags, NULL, FLAG_MAP) && row == rowCount)
            sprite_set_anim(title, row + 2, 0, NULL, 0);
        else
            sprite_set_anim(title, row + 1, 0, NULL, 0);
    }
    else if (keys->pressed & A_BUTTON)
    {
        /* A on the first row opens the items page, if there are items */
        if (row == 0 && (itemCount[0] != 0 || itemCount[1] != 0 || itemCount[2] != 0))
        {
            fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
            busy = PAGE_FADE_RUNS;
            page = PAUSE_SLIDE_ITEMS;
            MEM_COPY(pageMaps[0], BG_VRAM + 0 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);
            MEM_COPY(pageMaps[1], BG_VRAM + 1 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);
            MEM_COPY(pageMaps[2], BG_VRAM + 2 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);

            /* the overview slides away and the items page slides in */
            dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ;
            transActive = 1;

            /* the two layers of the pages get their slide settings */
            layers->state = SLIDE_TO_PAGE;
            layers[1].mapBase = vramEnd;
            layers[1].state = LAYER_LEAVES;
            layers[1].target = -136;
            layers[1].step = -16;
            layers[1].end = -80;
            layers[1].stepBack = 9;
            layers[1].on = 1;

            layers[2].mapBase = vramEnd + 2 * BG_MAP_SIZE;
            layers[2].state = LAYER_LEAVES;
            layers[2].target = 0;
            layers[2].step = 2;
            layers[2].end = 80;
            layers[2].stepBack = -6;
            layers[2].on = 0;

            redraw = PAUSE_REDRAW_ALLOC;
            slideSpeed = 1;
            slidePhase = 0;
            sprite_set_anim(title, row + 1, 0, NULL, 0);
            title->hold = 1;

            play_sound(SE_MENU_CONFIRM, -1);
            slideMax = title->y;
            slideStep = (title->y + 16) / 16;
            slideMin = 240;
        }
        else if (row == 1)
        {
            /* row 1 opens the gear page the same way */
            fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
            busy = PAGE_FADE_RUNS;
            page = PAUSE_SLIDE_GEAR;
            MEM_COPY(pageMaps[7], BG_VRAM + 0 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);
            MEM_COPY(pageMaps[8], BG_VRAM + 1 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);
            MEM_COPY(pageMaps[9], BG_VRAM + 2 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);
            MEM_COPY(pageMaps[10], BG_VRAM + 3 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);

            /* the four maps of the gear page are placed after the last map in VRAM */
            bgBase[3] = vramEnd;
            bgBase[4] = vramEnd + BG_MAP_SIZE;
            bgBase[5] = vramEnd + 2 * BG_MAP_SIZE;
            bgBase[6] = vramEnd + 3 * BG_MAP_SIZE;
            dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ;
            transActive = 1;

            layers->state = SLIDE_TO_PAGE;
            layers[1].mapBase = bgBase[gearBro + 3];
            layers[1].state = LAYER_LEAVES;
            layers[1].target = -136;
            layers[1].step = -16;
            layers[1].end = -160;
            layers[1].stepBack = 20;
            layers[1].on = 1;

            layers[2].mapBase = bgBase[6];
            layers[2].state = LAYER_LEAVES;
            layers[2].target = 0;
            layers[2].step = 2;
            layers[2].end = 80;
            layers[2].stepBack = -8;
            layers[2].on = 0;

            redraw = PAUSE_REDRAW_ALLOC;
            slideSpeed = 1;
            slidePhase = 0;
            sprite_set_anim(title, row + 1, 0, NULL, 0);
            title->hold = 1;

            play_sound(SE_MENU_CONFIRM, -1);
            slideMax = title->y;
            slideStep = (title->y + 16) / 16;
            slideMin = 240;
        }
        else if (row == 2)
        {
            fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
            busy = PAGE_FADE_RUNS;
            page = PAUSE_SLIDE_STATUS;

            /* the maps of the status page are copied to VRAM */
            MEM_COPY(pageMaps[3], BG_VRAM + 0 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);
            MEM_COPY(pageMaps[4], BG_VRAM + 1 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);
            MEM_COPY(pageMaps[5], BG_VRAM + 2 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);
            MEM_COPY(pageMaps[6], BG_VRAM + 3 * BG_MAP_SIZE + vramEnd, BG_MAP_SIZE);

            bgBase[3] = vramEnd;
            bgBase[4] = vramEnd + BG_MAP_SIZE;
            bgBase[5] = vramEnd + 2 * BG_MAP_SIZE;
            bgBase[6] = vramEnd + 3 * BG_MAP_SIZE;
            dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            transActive = 1;

            layers->state = SLIDE_TO_PAGE;
            layers[1].mapBase = bgBase[statusBro * 2 + 4];
            layers[1].state = LAYER_LEAVES;
            layers[1].target = -120;
            layers[1].step = -15;
            layers[1].end = -160;
            layers[1].stepBack = 20;
            layers[1].on = 1;

            layers[2].mapBase = bgBase[statusBro * 2 + 3];
            layers[2].state = LAYER_LEAVES;
            layers[2].target = 0;
            layers[2].step = 8;
            layers[2].end = -160;
            layers[2].stepBack = 20;
            layers[2].on = 0;

            redraw = PAUSE_REDRAW_ALLOC;
            slideSpeed = 1;
            slidePhase = 0;
            sprite_set_anim(title, row + 1, 0, NULL, 0);
            title->hold = 1;

            play_sound(SE_MENU_CONFIRM, -1);
            slideMax = title->y;
            slideStep = (title->y + 16) / 16;
            slideMin = 240;
        }
        else if (row == rowCount - 1 && test_flag(gGameVars->roomFlags, NULL, FLAG_MAP))
        {
            fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
            busy = PAGE_FADE_RUNS;
            page = PAUSE_SLIDE_MAP;

            /* the map picture and the names of the places go to VRAM */
            dma_copy_or_queue(mapPicture->tileBuf, BG_TILES(2, 0), 768 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
            dma_copy_or_queue(mapPicture->bgBuf, BG_MAP(28), 3 * BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);

            /* the labels of the areas are copied to the end of VRAM */
            if (labelGfx[0] != NULL)
            {
                cpu_fast_set((void *)(((u32)labelGfx[0] + 31) & ~31), (void *)(VRAM_END - labelWidth[0] * 8),
                             labelWidth[0] * 2);
            }

            if (labelGfx[1] != NULL)
            {
                cpu_fast_set((void *)(((u32)labelGfx[1] + 31) & ~31),
                             (void *)(VRAM_END - labelWidth[0] * 8 - labelWidth[1] * 8), labelWidth[1] * 2);
            }

            dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            transActive = 1;

            layers->state = SLIDE_TO_PAGE;
            layers[1].mapBase = VRAM_OFFSET(BG_MAP(30)) + 24 * 64;
            layers[1].state = LAYER_LEAVES;
            layers[1].target = -120;
            layers[1].step = -15;
            layers[1].end = 160;
            layers[1].stepBack = -20;
            layers[1].on = 1;

            layers[2].mapBase = VRAM_OFFSET(BG_MAP(29));
            layers[2].state = LAYER_LEAVES;
            layers[2].target = 0;
            layers[2].step = 8;
            layers[2].end = 160;
            layers[2].stepBack = -20;
            layers[2].on = 0;

            /* the map's background 0 slides too, when the flag is set */
            if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP_BG0))
            {
                layers[3].mapBase = VRAM_OFFSET(BG_MAP(28));
                layers[3].state = LAYER_LEAVES;
                layers[3].target = 0;
                layers[3].step = 8;
                layers[3].end = 160;
                layers[3].stepBack = -20;
                layers[3].on = 0;
            }

            /* the map page shows only its own background and the sprites */
            REG_BUF_WININ = WIN_BG3 | WIN_OBJ;
            slideSpeed = 1;
            slidePhase = 0;
            sprite_set_anim(title, row + 1, 0, NULL, 0);
            title->hold = 1;

            play_sound(SE_MENU_CONFIRM, -1);
            slideMax = title->y;
            slideStep = (title->y + 16) / 16;
            slideMin = 240;
        }
        else
        {
            /* a row that opens nothing: the sound says no */
            play_sound(SE_MENU_INVALID, -1);
        }
    }
    else if (keys->pressed & B_BUTTON)
    {
        /* B closes the menu */
        play_sound(SE_MENU_BACK, -1);
        return PAUSE_LEAVE;
    }
    else if (keys->held == SELECT_BUTTON && keys->pressed == SELECT_BUTTON)
    {
        /* Select alone closes the menu too */
        play_sound(SE_MENU_BACK, -1);
        return PAUSE_LEAVE;
    }

    return 0;
}

/* ==========================================================================
 * The items page: lists, items and the stat reel
 * ========================================================================== */

/* The items page with its three lists. Up and Down choose an item, L and R another list, A picks an item and
 * then the bro it is for, B goes back. An item that raises a random stat shows a reel with the stats, which
 * stops when the item is used; the stat stays for 60 frames. Returns 2 when the page closes. */
u8 PauseMenu::items_input()
{
    Room *room = (Room *)parent;
    u32 cursorX[2] = { 172, 62 }; /* on Mario and on Luigi */

    /* the stat reel rolls to a new stat every six frames */
    if (reelMode == STAT_REEL_ROLLS)
    {
        if (++reelTimer % 6 == 0)
        {
            reelPrev = reelStat;
            reelStat = mt19937_next() % STAT_REEL_STATS;

            /* the same stat twice in a row is moved on to the next */
            if (reelStat == reelPrev)
            {
                if (++reelStat >= STAT_REEL_STATS)
                    reelStat = 0;
            }
        }
    }
    else if (reelMode == STAT_REEL_HOLDS)
    {
        /* the stat stays for 60 frames, then the item is used */
        if (++reelTimer > 60)
        {
            u8 oldCount = itemCount[itemList];

            /* the item is used on the bro, with the stat of the reel */
            item_apply(items[itemPick[itemList] & ITEM_INDEX_MASK], target, reelStat);
            target = 0;
            itemCount[itemList] = item_list_fill(items, ITEM_ANYWHERE, BAG_ITEMS);

            /* After an item was used the list has been filled again: puts the cursor on an item that is still
             * there. */
            if (itemCount[itemList] == 0)
            {
                itemPick[itemList] &= ~ITEM_CHOSEN;
                sprite_turn_off(cursor);
            }
            else if (oldCount == 7 && itemCount[itemList] == 6)
            {
                itemPick[itemList] = 0;
                itemRow[itemList] = 0;
            }
            else
            {
                itemPick[itemList] &= ~ITEM_CHOSEN;

                if (itemCount[itemList] - 1 < itemPick[itemList])
                {
                    itemPick[itemList] = itemCount[itemList] - 1;

                    if (itemCount[itemList] - 1 <= 5 && itemPick[itemList] < itemRow[itemList])
                    {
                        itemRow[itemList] = itemPick[itemList];
                    }
                }
            }

            /* the cursor is back on the row of the item under it */
            sprite_set_anim(cursor, 0, 0, NULL, 0);
            if (itemCount[itemList] != 0)
                sprite_turn_on(cursor);

            cursor->x = 78;
            cursor->y = itemRow[itemList] * 11 + 12;

            play_sound(SE_ITEM_USED, -1);
            redraw = PAUSE_REDRAW_TEXTS;
            redrawStep = 1;
            reelMode = STAT_REEL_STOPPED;
            reelTimer = 0;
        }

        return 0;
    }

    /* the picture of the key item changes once the texts are drawn */
    if (rebuildItem != 0 && redraw == 0)
    {
        sprite_change(item, 7, gKeyItemTable[keyItems[itemPick[itemList]]].sprite, 1, -1, -1, -1, -1);
        sprite_set_anim(item, gKeyItemTable[keyItems[itemPick[itemList]]].anim, -1, NULL, 0);
        sprite_turn_on(item);
        rebuildItem = 0;
    }
    else if (itemPick[itemList] & ITEM_CHOSEN)
    {
        /* an item is chosen: Left and Right pick the bro, A uses it, B takes the choice back */
        if ((keys->pressed & DPAD_LEFT) && target != ITEM_TARGET_BOTH)
        {
            if (target != 1)
            {
                target = 1;
                play_sound(SE_MENU_MOVE, -1);
                cursor->x = cursorX[target];
                cursor->y = 93;
            }
        }
        else if ((keys->pressed & DPAD_RIGHT) && target != ITEM_TARGET_BOTH)
        {
            if (target != 0)
            {
                target = 0;
                play_sound(SE_MENU_MOVE, -1);
                cursor->x = cursorX[target];
                cursor->y = 93;
            }
        }
        else
        {
            /* A uses the item on the chosen bro */
            if (keys->pressed & A_BUTTON)
            {
                /* the six stats of the bro, for the stat reel */
                u16 stats[6] = {
                    gParty->bros[target].maxHpBase,  gParty->bros[target].speedBase,
                    gParty->bros[target].stacheBase, gParty->bros[target].maxBpBase,
                    gParty->bros[target].powBase,    gParty->bros[target].defBase,
                };
                bool applied = false;

                /* an item that raises a random stat: the reel decides which */
                if (gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind == ITEM_KIND_RAISE_CHOSEN)
                {
                    /* The reel stops at a stat that is not at its maximum yet. BUG: this refuses the bro who
                     * is there and not the one who is away (compare the other items below). */
                    if (!room->together && room->leader == target)
                    {
                        reelStat = STAT_REEL_NONE;
                    }
                    else
                    {
                        s32 tries;

                        /* the reel goes on to the next stat that is not at its maximum */
                        for (tries = 0; tries < STAT_REEL_STATS; tries++)
                        {
                            if (stats[reelStat] < STAT_MAX)
                            {
                                reelMode = STAT_REEL_STOPPED;
                                break;
                            }

                            if (++reelStat == STAT_REEL_STATS)
                                reelStat = 0;
                        }

                        /* all stats are at their maximum: nothing can be raised */
                        if (tries == STAT_REEL_STATS)
                            reelStat = STAT_REEL_NONE;
                    }

                    /* no stat can be raised: the sound says no */
                    if (reelStat == STAT_REEL_NONE)
                    {
                        play_sound(SE_MENU_INVALID, -1);
                    }
                    else
                    {
                        play_sound(SE_ITEM_USED, -1);
                        sprite_turn_off(cursor);
                        reelMode = STAT_REEL_HOLDS;
                        reelTimer = 0;
                    }
                }
                else
                {
                    /* an item with a fixed effect does not use the reel */
                    reelStat = STAT_REEL_NONE;

                    /* when the bros are apart, only the bro in the room gets it */
                    if (!room->together)
                    {
                        if (room->leader == target &&
                            item_apply(items[itemPick[itemList] & ITEM_INDEX_MASK], target, reelStat) == true)
                        {
                            applied = true;
                        }
                    }
                    else if (items[itemPick[itemList] & ITEM_INDEX_MASK] >= ITEM_NUTS &&
                             items[itemPick[itemList] & ITEM_INDEX_MASK] <= ITEM_MAX_NUTS)
                    {
                        if (item_apply(items[itemPick[itemList] & ITEM_INDEX_MASK], target, reelStat) == true)
                            applied = true;
                    }
                    else if (item_apply(items[itemPick[itemList] & ITEM_INDEX_MASK], target, reelStat) ==
                             true)
                    {
                        applied = true;
                    }

                    /* the item did not work: the sound says no */
                    if (!applied)
                    {
                        play_sound(SE_MENU_INVALID, -1);
                    }
                    else
                    {
                        u8 oldCount = itemCount[itemList];

                        /* the list is counted again after the item is used */
                        target = 0;
                        itemCount[itemList] = item_list_fill(items, ITEM_ANYWHERE, BAG_ITEMS);

                        /* the bag is empty: the cursor goes away */
                        if (itemCount[itemList] == 0)
                        {
                            itemPick[itemList] &= ~ITEM_CHOSEN;
                            sprite_turn_off(cursor);
                        }
                        else if (oldCount == 7 && itemCount[itemList] == 6)
                        {
                            itemPick[itemList] = 0;
                            itemRow[itemList] = 0;
                        }
                        else
                        {
                            itemPick[itemList] &= ~ITEM_CHOSEN;

                            if (itemCount[itemList] - 1 < itemPick[itemList])
                            {
                                itemPick[itemList] = itemCount[itemList] - 1;

                                if (itemCount[itemList] - 1 <= 5 && itemPick[itemList] < itemRow[itemList])
                                {
                                    itemRow[itemList] = itemPick[itemList];
                                }
                            }
                        }

                        sprite_set_anim(cursor, 0, 0, NULL, 0);

                        /* Puts the cursor on the row of the item under it. */
                        cursor->x = 78;
                        cursor->y = itemRow[itemList] * 11 + 12;

                        play_sound(SE_ITEM_USED, -1);
                        redraw = PAUSE_REDRAW_TEXTS;
                        redrawStep = 1;
                    }
                }
            }
            else if (keys->pressed & B_BUTTON)
            {
                /* B takes the choice back: the cursor is on the item again */
                itemPick[itemList] &= ~ITEM_CHOSEN;
                target = 0;
                play_sound(SE_MENU_BACK, -1);
                sprite_set_anim(cursor, 0, 0, NULL, 0);
                cursor->x = 78;
                cursor->y = itemRow[itemList] * 11 + 12;

                redraw = PAUSE_REDRAW_TEXTS;
                redrawStep = 1;
            }
        }
    }
    else
    {
        /* up and down move through the items of the list, and wrap around */
        if ((keys->fired & DPAD_UP) && itemCount[itemList] != 0)
        {
            u16 oldSprite;
            u8 place;

            /* the picture of the key item before the move is kept */
            if (itemList == BAG_KEY_ITEMS)
                oldSprite = gKeyItemTable[keyItems[itemPick[itemList]]].sprite;

            /* at the top, the cursor wraps to the last item */
            if (itemPick[itemList] == 0)
                itemPick[itemList] = itemCount[itemList] - 1;
            else
                itemPick[itemList]--;

            /* a short list shows every item; a long one scrolls */
            place = itemList;
            if (itemCount[place] <= 6 && itemPick[place] == itemCount[place] - 1)
                itemRow[place] = itemPick[place];
            else if (itemRow[itemList] != 0)
                itemRow[itemList]--;

            /* The cursor is on another item. */
            if (itemCount[itemList] != 1)
                play_sound(SE_MENU_MOVE, -1);

            cursor->x = 78;
            cursor->y = itemRow[itemList] * 11 + 12;

            /* the map behind the items changes for items that raise a stat */
            if (itemList == BAG_ITEMS)
            {
                if (gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind >= ITEM_KIND_RAISE_MAX_HP &&
                    gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind <= ITEM_KIND_RAISE_DEF)
                {
                    REG_BUF_BG2CNT =
                        BGCNT_SCREENBASE(((vramEnd + BG_MAP_SIZE) / BG_MAP_SIZE) & 0x1F) | BGCNT_PRIORITY(2);
                }
                else
                {
                    REG_BUF_BG2CNT = BGCNT_SCREENBASE(vramEnd / BG_MAP_SIZE) | BGCNT_PRIORITY(2);
                }
            }
            else if (itemList == BAG_KEY_ITEMS)
            {
                if (oldSprite != gKeyItemTable[keyItems[itemPick[itemList]]].sprite)
                {
                    rebuildItem = 1;
                }
                else
                {
                    /* the key item's picture is changed in place */
                    sprite_set_anim(item, gKeyItemTable[keyItems[itemPick[itemList]]].anim, -1, 0, 0);
                    sprite_turn_on(item);
                }
            }

            redraw = PAUSE_REDRAW_TEXTS;
            redrawStep = 1;
            reelMode = STAT_REEL_ROLLS;
        }
        else
        {
            /* down moves to the next item, and wraps around to the first */
            if ((keys->fired & DPAD_DOWN) && itemCount[itemList] != 0)
            {
                u16 oldSprite;
                u8 place;

                if (itemList == BAG_KEY_ITEMS)
                    oldSprite = gKeyItemTable[keyItems[itemPick[itemList]]].sprite;

                if (itemPick[itemList] == itemCount[itemList] - 1)
                    itemPick[itemList] = 0;
                else
                    itemPick[itemList]++;

                place = itemList;
                if (itemCount[place] <= 6 && itemPick[place] == 0)
                    itemRow[place] = 0;
                else if (itemRow[itemList] != 5)
                    itemRow[itemList]++;

                /* The cursor is on another item. */
                if (itemCount[itemList] != 1)
                    play_sound(SE_MENU_MOVE, -1);

                cursor->x = 78;
                cursor->y = itemRow[itemList] * 11 + 12;

                if (itemList == BAG_ITEMS)
                {
                    if (gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind >=
                            ITEM_KIND_RAISE_MAX_HP &&
                        gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind <= ITEM_KIND_RAISE_DEF)
                    {
                        REG_BUF_BG2CNT = BGCNT_SCREENBASE(((vramEnd + BG_MAP_SIZE) / BG_MAP_SIZE) & 0x1F) |
                                         BGCNT_PRIORITY(2);
                    }
                    else
                    {
                        REG_BUF_BG2CNT = BGCNT_SCREENBASE(vramEnd / BG_MAP_SIZE) | BGCNT_PRIORITY(2);
                    }
                }
                else if (itemList == BAG_KEY_ITEMS)
                {
                    if (oldSprite != gKeyItemTable[keyItems[itemPick[itemList]]].sprite)
                    {
                        rebuildItem = 1;
                    }
                    else
                    {
                        sprite_set_anim(item, gKeyItemTable[keyItems[itemPick[itemList]]].anim, -1, 0, 0);
                        sprite_turn_on(item);
                    }
                }

                redraw = PAUSE_REDRAW_TEXTS;
                redrawStep = 1;
                reelMode = STAT_REEL_ROLLS;
            }
            else
            {
                /* choose an item; a bro who is not there counts as fallen */
                if ((keys->pressed & A_BUTTON) && itemList == BAG_ITEMS)
                {
                    u32 savedHp = 0;

                    if (!room->together)
                    {
                        savedHp = gParty->bros[room->leader ^ 1].hp;
                        gParty->bros[room->leader ^ 1].hp = 0;
                    }

                    /* the target of the item: one bro, or both */
                    target = item_find_target(items[itemPick[itemList]]);
                    if ((gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].flags & 1) == 0)
                        target |= ITEM_TARGET_NONE;
                    if (gParty->bros[room->leader ^ 1].hp == 0)
                        gParty->bros[room->leader ^ 1].hp = savedHp;

                    /* the item has no target here: the sound says no */
                    if (target == ITEM_TARGET_NONE)
                    {
                        play_sound(SE_MENU_INVALID, -1);
                    }
                    else if (target == ITEM_TARGET_BOTH)
                    {
                        /* apart, the bro in the room is the target */
                        if (!room->together)
                        {
                            target = room->leader;
                            cursor->x = cursorX[target];
                            cursor->y = 93;
                        }
                        else
                        {
                            cursor->x = 102;
                            cursor->y = 53;
                            sprite_set_anim(cursor, 5, 0, NULL, 0);
                        }

                        /* the item is chosen: the choice of the bro comes next */
                        itemPick[itemList] |= ITEM_CHOSEN;
                        play_sound(SE_MENU_CONFIRM, -1);
                        redraw = PAUSE_REDRAW_TEXTS;
                        redrawStep = 1;
                    }
                    else
                    {
                        itemPick[itemList] |= ITEM_CHOSEN;
                        play_sound(SE_MENU_CONFIRM, -1);
                        redraw = PAUSE_REDRAW_TEXTS;
                        redrawStep = 1;

                        /* an item that raises a stat: the reel starts to roll */
                        reelMode = STAT_REEL_ROLLS;
                        cursor->x = cursorX[target];
                        cursor->y = 93;
                    }
                }
                else
                {
                    /* B: the page slides back to the overview */
                    if (keys->pressed & B_BUTTON)
                    {
                        fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL,
                                          NULL);
                        busy = PAGE_FADE_RUNS;
                        if (itemList == BAG_KEY_ITEMS)
                            sprite_turn_off(item);

                        page = PAUSE_SLIDE_ITEMS;
                        dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                                  (DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
                        transActive = 1;
                        play_sound(SE_MENU_BACK, -1);

                        layers->state = SLIDE_TO_OVERVIEW;
                        layers[1].mapBase = bgBase[1];
                        layers[1].state = LAYER_LEAVES;
                        layers[1].end = -128;
                        layers[1].stepBack = 16;
                        layers[1].target = -80;
                        layers[1].step = -8;
                        layers[1].on = 1;

                        layers[2].mapBase = 0;
                        layers[2].state = LAYER_LEAVES;
                        layers[2].target = 80;
                        layers[2].step = 6;
                        layers[2].end = 0;
                        layers[2].stepBack = 0;
                        layers[2].on = 1;

                        redraw = PAUSE_REDRAW_FREE;
                        slideSpeed = 1;
                        slidePhase = 0;
                        reelMode = STAT_REEL_ROLLS;
                        return 2;
                    }

                    /* L goes to the list before, R to the list after; the ends wrap */
                    if (keys->pressed & L_BUTTON)
                    {
                        if (itemList == BAG_KEY_ITEMS)
                            sprite_turn_off(item);

                        if (itemList == BAG_ITEMS)
                            itemList = BAG_BEANS;
                        else
                            itemList--;

                        /* Another list is shown. */
                        if (itemCount[itemList] == 0)
                            sprite_turn_off(cursor);
                        else
                            sprite_turn_on(cursor);

                        /* the key items list shows the picture of its item */
                        if (itemList == BAG_KEY_ITEMS)
                        {
                            sprite_turn_on(item);
                        }
                        else if (itemList == BAG_ITEMS &&
                                 gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind >=
                                     ITEM_KIND_RAISE_MAX_HP &&
                                 gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind <=
                                     ITEM_KIND_RAISE_DEF)
                        {
                            REG_BUF_BG2CNT =
                                BGCNT_SCREENBASE(((vramEnd + BG_MAP_SIZE) / BG_MAP_SIZE) & 0x1F) |
                                BGCNT_PRIORITY(2);
                        }
                        else
                        {
                            REG_BUF_BG2CNT = BGCNT_SCREENBASE(vramEnd / BG_MAP_SIZE) | BGCNT_PRIORITY(2);
                        }

                        play_sound(SE_MENU_MOVE, -1);
                        cursor->x = 78;
                        cursor->y = itemRow[itemList] * 11 + 12;

                        redraw = PAUSE_REDRAW_TEXTS;
                        redrawStep = 1;
                        reelMode = STAT_REEL_ROLLS;
                    }
                    else if (keys->pressed & R_BUTTON)
                    {
                        if (itemList == BAG_KEY_ITEMS)
                            sprite_turn_off(item);

                        if (itemList == BAG_BEANS)
                            itemList = 0;
                        else
                            itemList++;

                        /* Another list is shown. */
                        if (itemCount[itemList] == 0)
                            sprite_turn_off(cursor);
                        else
                            sprite_turn_on(cursor);

                        if (itemList == BAG_KEY_ITEMS)
                        {
                            sprite_turn_on(item);
                        }
                        else if (itemList == BAG_ITEMS &&
                                 gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind >=
                                     ITEM_KIND_RAISE_MAX_HP &&
                                 gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind <=
                                     ITEM_KIND_RAISE_DEF)
                        {
                            REG_BUF_BG2CNT =
                                BGCNT_SCREENBASE(((vramEnd + BG_MAP_SIZE) / BG_MAP_SIZE) & 0x1F) |
                                BGCNT_PRIORITY(2);
                        }
                        else
                        {
                            REG_BUF_BG2CNT = BGCNT_SCREENBASE(vramEnd / BG_MAP_SIZE) | BGCNT_PRIORITY(2);
                        }

                        play_sound(SE_MENU_MOVE, -1);
                        cursor->x = 78;
                        cursor->y = itemRow[itemList] * 11 + 12;

                        redraw = PAUSE_REDRAW_TEXTS;
                        redrawStep = 1;
                        reelMode = STAT_REEL_ROLLS;
                    }
                }
            }
        }
    }

    return 0;
}

/* ==========================================================================
 * The gear page: putting gear on the bros
 * ========================================================================== */

/* The gear page: A opens a list and puts a gear on, B closes the list or the page, L and R turn to the other
 * bro. */
u8 PauseMenu::gear_input()
{
    Room *room = (Room *)parent;
    u8 mode = gearState;

    /* the bro leaves the page, or the other bro walks in */
    if (mode != 0)
    {
        if (mode == PAUSE_BRO_LEAVES)
        {
            /* B on the gear page: the page slides back to the overview */
            fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
            busy = PAGE_FADE_RUNS;
            page = PAUSE_SLIDE_GEAR;
            dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                      (DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);

            /* window 0 covers the whole width */
            REG_BUF_WIN0H = WIN_RANGE(0, 240);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            transActive = 1;
            play_sound(SE_MENU_BACK, -1);

            layers->state = SLIDE_TO_OVERVIEW;
            layers[1].mapBase = bgBase[1];
            layers[1].state = LAYER_LEAVES;
            layers[1].end = -136;
            layers[1].stepBack = 16;
            layers[1].target = -160;
            layers[1].step = -20;
            layers[1].on = 1;

            layers[2].mapBase = 0;
            layers[2].state = LAYER_LEAVES;
            layers[2].target = 80;
            layers[2].step = 8;
            layers[2].end = 0;
            layers[2].stepBack = 0;
            layers[2].on = 1;

            redraw = PAUSE_REDRAW_FREE;
            set_irq_callback(IRQ_SLOT_VBLANK, NULL);
            DmaStop(0);
            slideSpeed = 1;
            slidePhase = 0;
            gearState = PAUSE_BRO_SHOWN;
        }
        else
        {
            /* when the bro has walked off, the other one comes in */
            if (bro->animDone || (bro->frame == 0 && bro->animSpeed < 0))
            {
                gearState = PAUSE_BRO_SHOWN;
                gearBro ^= 1;
                sprite_set_anim(bro, gearBro + 1, -1, NULL, 0);
                sprite_turn_on(bro);
                REG_BUF_BG2CNT = BGCNT_SCREENBASE(bgBase[gearBro + 3] >> 11) | BGCNT_PRIORITY(2);
                redraw = PAUSE_REDRAW_TEXTS;
                redrawStep = 1;
            }
        }
    }
    else
    {
        u8 entered = gearList & GEAR_LIST_OPEN;

        /* a list is open: A puts the chosen gear on, B closes the list */
        if (entered)
        {
            if (keys->pressed & A_BUTTON)
            {
                u8 *tables[3];
                u8 cat;

                tables[0] = pants;
                tables[1] = badges;
                tables[2] = accessories;

                /* the bro who is away cannot get a gear here: the sound says no */
                if (!room->together && room->leader != gearBro)
                {
                    play_sound(SE_MENU_INVALID, -1);
                }
                else if (cat = gearList & GEAR_INDEX_MASK,
                         gear_equip(cat, tables[cat][gearCursor], gearBro, 1))
                {
                    gearSwap = 1;

                    /* the gear's icon gets its path: from the list up to the bro */
                    iconPath[0][0] = 100;
                    iconPath[0][1] = gearRow * 11 + 24;
                    iconPath[2][0] = 100;
                    iconPath[2][1] = 8;
                    iconPath[1][0] = 80;
                    iconPath[1][1] = DIV(iconPath[0][1] + iconPath[2][1], 2);
                    spline->start(iconPath, 3, 0x1000);

                    /* the icon starts at its place in the list */
                    iconX = 100 * ONE_PIXEL;
                    iconY = (gearRow * 11 + 24) * ONE_PIXEL;
                    play_sound(SE_MENU_CONFIRM, -1);
                }
                else
                {
                    play_sound(SE_MENU_INVALID, -1);
                }
            }
            else if (keys->pressed & B_BUTTON)
            {
                /* B closes the list; the cursor goes back to the kinds of gear */
                gearList &= GEAR_INDEX_MASK;
                REG_BUF_BG1CNT = BGCNT_SCREENBASE(bgBase[6] >> 11) | BGCNT_PRIORITY(2);
                cursor->y =
                    44 - (test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES) << 4) -
                    (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) << 3) +
                    gearList * (0x20 - (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) << 3));

                redraw = PAUSE_REDRAW_TEXTS;
                redrawStep = 1;
                play_sound(SE_MENU_BACK, -1);
            }
            else if (keys->fired & DPAD_UP)
            {
                /* up and down move through the gear of the list, and wrap around */
                u8 row = gearCursor;

                if (row == gearCount[gearList & GEAR_INDEX_MASK] - 1)
                    gearCursor = 0;
                else
                    gearCursor = row + 1;

                /* a short list shows every gear; a long one scrolls */
                u8 count = gearCount[gearList & GEAR_INDEX_MASK];
                if (count <= 6 && gearCursor == 0)
                    gearRow = count - 1;
                else if (gearRow != 0)
                    gearRow--;

                play_sound(SE_MENU_MOVE, -1);
                cursor->y = gearRow * 11 + 28;
                redraw = PAUSE_REDRAW_TEXTS;
                redrawStep = 1;
            }
            else if (keys->fired & DPAD_DOWN)
            {
                if (gearCursor == 0)
                    gearCursor = gearCount[gearList & GEAR_INDEX_MASK] - 1;
                else
                    gearCursor--;

                if (gearCount[gearList & GEAR_INDEX_MASK] <= 6 &&
                    gearCursor == gearCount[gearList & GEAR_INDEX_MASK] - 1)
                {
                    gearRow = 0;
                }
                else if (gearRow != 5)
                {
                    gearRow++;
                }

                play_sound(SE_MENU_MOVE, -1);
                cursor->y = gearRow * 11 + 28;
                redraw = PAUSE_REDRAW_TEXTS;
                redrawStep = 1;
            }
        }
        else if (keys->pressed & A_BUTTON)
        {
            /* A opens the list of the chosen kind */
            gearCursor = gearCount[gearList] - 1;
            gearRow = 0;
            gearList |= GEAR_LIST_OPEN;
            cursor->y = gearRow * 11 + 28;

            REG_BUF_BG1CNT = BGCNT_SCREENBASE(bgBase[5] >> 11) | BGCNT_PRIORITY(2);
            redraw = PAUSE_REDRAW_TEXTS;
            redrawStep = 1;
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (keys->pressed & B_BUTTON)
        {
            /* B leaves the gear page: the bro walks off */
            gearState = PAUSE_BRO_LEAVES;
            sprite_turn_off(bro);
        }
        else
        {
            /* up and down choose the kind of gear: pants, badges, accessories */
            if (keys->fired & DPAD_UP)
            {
                u8 before = gearList;

                if (test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES))
                {
                    /* up from the pants goes to the last kind there is */
                    if (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) && gearList == GEAR_PANTS)
                        gearList = GEAR_ACCESSORIES;
                    else if (gearList == GEAR_PANTS)
                        gearList = GEAR_BADGES;
                    else
                        gearList--;
                }

                if (before != gearList)
                {
                    play_sound(SE_MENU_MOVE, -1);
                    redraw = PAUSE_REDRAW_TEXTS;
                    redrawStep = 1;

                    cursor->y =
                        44 - (test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES) << 4) -
                        (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) << 3) +
                        gearList * (0x20 - (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) << 3));
                }
            }
            else if (keys->fired & DPAD_DOWN)
            {
                u8 before = gearList;

                if (test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES))
                {
                    /* down from the last kind goes back to the pants */
                    if (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) &&
                        gearList == GEAR_ACCESSORIES)
                    {
                        gearList = GEAR_PANTS;
                        redraw = PAUSE_REDRAW_TEXTS;
                        redrawStep = 1;
                    }
                    else if (!test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) &&
                             gearList == GEAR_BADGES)
                    {
                        gearList = GEAR_PANTS;
                        redraw = PAUSE_REDRAW_TEXTS;
                        redrawStep = 1;
                    }
                    else
                    {
                        gearList++;
                        redraw = PAUSE_REDRAW_TEXTS;
                        redrawStep = 1;
                    }
                }

                if (before != gearList)
                {
                    play_sound(SE_MENU_MOVE, -1);
                    redraw = PAUSE_REDRAW_TEXTS;
                    redrawStep = 1;

                    cursor->y =
                        44 - (test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES) << 4) -
                        (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) << 3) +
                        gearList * (0x20 - (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) << 3));
                }
            }
        }

        /* L and R turn to the other bro */
        if (keys->pressed & (L_BUTTON | R_BUTTON))
        {
            if (gearBro == 1)
            {
                /* the sound depends on which bro is in the room */
                if (!room->together && !room->switching)
                {
                    if (room->leader == LEADER_MARIO)
                        play_sound(SE_MARIO_HERE, -1);
                    else
                        play_sound(SE_LUIGI_MISSES_MARIO, -1);
                }
                else
                {
                    play_sound(SE_MARIO_HERE, -1);
                }

                /* the bro turns around and stays turned */
                gearState = PAUSE_BRO_TURNS;
                sprite_set_anim(bro, 0, 5, NULL, 0);
                sprite_turn_on(bro);
                bro->animSpeed = 240;
                bro->endMode = ANIM_HOLD_LAST;
            }

            if ((keys->pressed & (L_BUTTON | R_BUTTON)) && gearBro == 0)
            {
                if (!room->together && !room->switching)
                {
                    if (room->leader == LEADER_MARIO)
                        play_sound(SE_MARIO_MISSES_LUIGI, -1);
                    else
                        play_sound(SE_LUIGI_HERE, -1);
                }
                else
                {
                    play_sound(SE_LUIGI_HERE, -1);
                }

                gearState = PAUSE_BRO_TURNS;
                sprite_set_anim(bro, 0, 0, NULL, 0);
                sprite_turn_on(bro);
                bro->animSpeed = 16;
                bro->endMode = ANIM_HOLD_LAST;
            }
        }
    }

    return 0;
}

/* ==========================================================================
 * The status page of the bros
 * ========================================================================== */

/* The status page: B closes it, L and R turn to the other bro. */
u32 PauseMenu::status_input()
{
    Room *room = (Room *)parent;

    if (statusState != 0)
    {
        if (statusState == PAUSE_BRO_LEAVES)
        {
            /* B on the status page: the page slides back to the overview */
            fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
            busy = PAGE_FADE_RUNS;
            page = PAUSE_SLIDE_STATUS;
            dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                      (DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);

            REG_BUF_WIN0H = WIN_RANGE(0, 240);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            transActive = 1;
            play_sound(SE_MENU_BACK, -1);

            layers->state = SLIDE_TO_OVERVIEW;
            layers[1].mapBase = bgBase[1];
            layers[1].state = LAYER_LEAVES;
            layers[1].end = -120;
            layers[1].stepBack = 15;
            layers[1].target = -160;
            layers[1].step = -16;
            layers[1].on = 1;

            layers[2].mapBase = 0;
            layers[2].state = LAYER_LEAVES;
            layers[2].target = -160;
            layers[2].step = -16;
            layers[2].end = 0;
            layers[2].stepBack = 0;
            layers[2].on = 1;

            redraw = PAUSE_REDRAW_FREE;
            set_irq_callback(IRQ_SLOT_VBLANK, NULL);
            DmaStop(0);
            slideSpeed = 1;
            slidePhase = 0;
            statusState = PAUSE_BRO_SHOWN;
        }
        else
        {
            /* the bro has turned: the other one is shown */
            if (bro->animDone || (bro->frame == 0 && bro->animSpeed < 0))
            {
                statusState = PAUSE_BRO_SHOWN;
                statusBro ^= 1;
                sprite_set_anim(bro, statusBro + 1, -1, NULL, 0);
                sprite_turn_on(bro);
                REG_BUF_BG2CNT = BGCNT_SCREENBASE(bgBase[statusBro * 2 + 4] >> 11) | BGCNT_PRIORITY(2);
                REG_BUF_BG1CNT = BGCNT_SCREENBASE(bgBase[statusBro * 2 + 3] >> 11) | BGCNT_PRIORITY(2);
                redraw = PAUSE_REDRAW_TEXTS;
            }
        }
    }
    else
    {
        /* B: the bro walks off the status page */
        if (keys->pressed & B_BUTTON)
        {
            statusState = PAUSE_BRO_LEAVES;
            sprite_turn_off(bro);
        }

        if (keys->pressed & (L_BUTTON | R_BUTTON))
        {
            if (statusBro == 0)
            {
                if (!room->together && !room->switching)
                {
                    if (room->leader == LEADER_MARIO)
                        play_sound(SE_MARIO_MISSES_LUIGI, -1);
                    else
                        play_sound(SE_LUIGI_HERE, -1);
                }
                else
                {
                    play_sound(SE_LUIGI_HERE, -1);
                }

                statusState = PAUSE_BRO_TURNS;
                sprite_set_anim(bro, 0, 0, NULL, 0);
                sprite_turn_on(bro);
                bro->animSpeed = 16;
                bro->endMode = ANIM_HOLD_LAST;
            }

            if ((keys->pressed & (L_BUTTON | R_BUTTON)) && statusBro == 1)
            {
                if (!room->together && !room->switching)
                {
                    if (room->leader == LEADER_MARIO)
                        play_sound(SE_MARIO_HERE, -1);
                    else
                        play_sound(SE_LUIGI_MISSES_MARIO, -1);
                }
                else
                {
                    play_sound(SE_MARIO_HERE, -1);
                }

                statusState = PAUSE_BRO_TURNS;
                sprite_set_anim(bro, 0, 5, NULL, 0);
                sprite_turn_on(bro);
                bro->animSpeed = 240;
                bro->endMode = ANIM_HOLD_LAST;
            }
        }
    }

    return 0;
}

/* ==========================================================================
 * The map page: marks and place names
 * ========================================================================== */

/* The map page: B closes it, A shows and hides the names of the places. */
s32 PauseMenu::map_input()
{
    if (keys->pressed & B_BUTTON)
    {
        /* B: the marks and eggs go off, and the map slides away */
        Sprite **eggs = neonEggs;

        /* Through marks, mark, starPieces and the first two of neonEggs, which lie one after the other. */
        for (s32 i = 0; i < 9; i++)
        {
            if (marks[i] != NULL)
                sprite_turn_off(marks[i]);
        }

        for (s32 j = 0; j < 5; j++)
        {
            if (eggs[j + 2] != NULL)
                sprite_turn_off(eggs[j + 2]);
        }

        /* the map page fades out and slides back */
        fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
        busy = PAGE_FADE_RUNS;
        page = PAUSE_SLIDE_MAP;

        /* background 0 of the map is shown only when the room's flag is set */
        if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP_BG0))
            dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                      (DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
        else
            dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                      (DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);

        transActive = 1;
        play_sound(SE_MENU_BACK, -1);
        layers->state = SLIDE_TO_OVERVIEW;

        layers[1].mapBase = bgBase[1];
        layers[1].state = LAYER_LEAVES;
        layers[1].end = -120;
        layers[1].stepBack = 15;
        layers[1].target = 160;
        layers[1].step = 20;
        layers[1].on = 1;

        layers[2].mapBase = 0;
        layers[2].state = LAYER_LEAVES;
        layers[2].target = 160;
        layers[2].step = 20;
        layers[2].end = 0;
        layers[2].stepBack = 0;
        layers[2].on = 1;

        if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP_BG0))
        {
            layers[3].mapBase = 0;
            layers[3].state = LAYER_LEAVES;
            layers[3].target = 160;
            layers[3].step = 20;
            layers[3].end = 0;
            layers[3].stepBack = 0;
            layers[3].on = 1;
        }

        slideSpeed = 1;
        slidePhase = 0;
    }
    else if (keys->pressed & A_BUTTON)
    {
        /* the names of the places are shown or hidden, if the map has names */
        if (mapNames != NO_MAP)
        {
            play_sound(SE_MENU_MOVE, -1);
            mapNames ^= 1;
            sprite_set_anim(cursor, mapNames, -1, NULL, 0);
            sprite_turn_on(cursor);
        }
    }
}

/* ==========================================================================
 * Sprites of the menu
 * ========================================================================== */

/* Creates the sprites of the menu: the cursor, the titles, the bros, the picture of the key item and what
 * stands on the map: the bros, the goal, the missing pieces of the Beanstar and neon eggs. */
void PauseMenu::create_sprites()
{
    Room *room = (Room *)parent;

    /* the cursor sprite, with the palettes of the menu */
    obj_palettes_load(5, PALETTES_PAUSE_MENU, 0, 0, 0, &slotMask, -1);
    cursor = sprite_new(5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(cursor, 0, -1, NULL, 0);
    sprite_turn_on(cursor);

    /* the cursor sits at the row of the overview */
    if (mode != PAUSE_MODE_PLAYER)
    {
        if (page == PAUSE_PAGE_OVERVIEW)
        {
            cursor->x = 24;
            cursor->y = row * 24 - (rowCount * 8 - 70);
            cursor->prio0 = 1;
            cursor->prio1 = 1;
            cursor->prio2 = 1;
            cursor->prio3 = 1;
        }
    }
    else
    {
        cursor->x = 24;
        cursor->y = row * 24 - (rowCount * 8 - 70);
        cursor->prio0 = 1;
        cursor->prio1 = 1;
        cursor->prio2 = 1;
        cursor->prio3 = 1;
    }

    cursor->depth = MENU_SPRITE_DEPTH;
    cursor->affineSlot = 0;
    cursor->callAlways = 0;
    cursor->unpackNow = 0;
    title = sprite_new(5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);

    /* a page opened by a script shows its own title */
    if (mode != PAUSE_MODE_PLAYER && page != PAUSE_PAGE_OVERVIEW)
        sprite_set_anim(title, page + 1, -1, NULL, 0);
    else
        sprite_set_anim(title, 1, -1, NULL, 0);

    sprite_turn_on(title);
    title->x = 24;

    /* a script page has its title at the top, and holds it */
    if (mode != PAUSE_MODE_PLAYER && page != PAUSE_PAGE_OVERVIEW)
    {
        title->y = 16;
        title->hold = 1;
    }
    else
    {
        title->y = row * 24 - (rowCount * 8 - 70);
    }

    title->depth = MENU_SPRITE_DEPTH;
    title->prio0 = 1;
    title->prio1 = 1;
    title->prio2 = 1;
    title->prio3 = 1;
    title->affineSlot = 0;
    title->callAlways = 0;
    title->unpackNow = 0;

    /* the badge sprite: the gear that flies to a bro, hidden until then */
    badge = sprite_new(5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(badge, 6, -1, NULL, 0);
    badge->x = 108;
    badge->y = 16;
    badge->depth = MENU_SPRITE_DEPTH;

    badge->prio0 = 0;
    badge->prio1 = 0;
    badge->prio2 = 0;
    badge->prio3 = 0;
    badge->affineSlot = 0;
    badge->callAlways = 0;
    badge->unpackNow = 0;
    badge->endMode = ANIM_VANISH;

    /* the map page: marks of the bros, the goal, the star pieces and the eggs */
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP) && mode == PAUSE_MODE_PLAYER && mapNames != NO_MAP)
    {
        obj_palettes_load(7, PALETTES_MAP_BROS, 0, 0, 0, &slotMask, -1);

        /* a mark for each bro, on the map */
        for (s32 i = 0; i < 2; i++)
        {
            marks[i] = sprite_new(7, SPRITE_MAP_BRO, 1, -1, -1, -1, -1);

            /* the first mark has another picture for these goals */
            if ((read_var(VAR_MAP_GOAL) == PLACE_GUFFAWHA_RUINS ||
                 read_var(VAR_MAP_GOAL) == PLACE_LITTLE_FUNGITOWN_BACK) &&
                i == 0)
            {
                sprite_set_anim(marks[i], 2, -1, NULL, 0);
            }
            else
            {
                sprite_set_anim(marks[i], i, -1, NULL, 0);
            }

            /* for the Guffawha Ruins goal the first mark sits at Little Fungitown */
            if (read_var(VAR_MAP_GOAL) == PLACE_GUFFAWHA_RUINS && i == 0)
            {
                marks[i]->x = gMapPlaces[PLACE_LITTLE_FUNGITOWN].x;
                marks[i]->y = gMapPlaces[PLACE_LITTLE_FUNGITOWN].y;
            }
            else if (read_var(VAR_MAP_GOAL) == PLACE_LITTLE_FUNGITOWN_BACK && i == 0)
            {
                marks[i]->x = gMapPlaces[PLACE_LITTLE_FUNGITOWN_BACK].x;
                marks[i]->y = gMapPlaces[PLACE_LITTLE_FUNGITOWN_BACK].y;
            }
            else
            {
                /* both bros in the same area: the marks are side by side */
                if (area[0] == area[1])
                {
                    Sprite *mark = marks[i];
                    s32 x = gMapPlaces[area[i]].x + (i != 0 ? -5 : 6);

                    mark->x = x;
                }
                else
                {
                    marks[i]->x = gMapPlaces[area[i]].x;
                }

                marks[i]->y = gMapPlaces[area[i]].y;
            }

            /* the leader's mark is drawn in front */
            if (i == room->leader)
                marks[i]->depth = MENU_SPRITE_DEPTH - 0x1000; /* in front of the other */
            else
                marks[i]->depth = MENU_SPRITE_DEPTH;

            marks[i]->prio0 = 0;
            marks[i]->prio1 = 0;
            marks[i]->prio2 = 0;
            marks[i]->prio3 = 0;
            marks[i]->affineSlot = 0;
            marks[i]->callAlways = 0;
            marks[i]->unpackNow = 0;
        }

        /* the star pieces of the Beanstar that are not found yet */
        obj_palettes_load(7, PALETTES_MAP_STAR_PIECES, 0, 0, 0, &slotMask, -1);

        /* the pieces are placed once the search has started */
        if ((read_var(VAR_STAR_PIECES) & THINGS_SEARCHED) != 0)
        {
            u8 bit = 1;
            s32 j;

            for (j = 0; j < 4; j++, bit <<= 1)
            {
                s32 slot = j + PLACE_STAR_PIECES;

                if ((read_var(VAR_STAR_PIECES) & bit) == 0)
                {
                    starPieces[j] = sprite_new(7, SPRITE_MAP_STAR_PIECE, 1, -1, -1, -1, -1);
                    sprite_set_anim(starPieces[j], j, -1, NULL, 0);

                    /* the first piece may have been moved to another place */
                    if (j == 0 && (read_var(VAR_STAR_PIECES) & FIRST_PIECE_MOVED))
                    {
                        starPieces[j]->x = gMapPlaces[slot + (PLACE_FIRST_PIECE_MOVED - PLACE_STAR_PIECES)].x;
                        starPieces[j]->y = gMapPlaces[slot + (PLACE_FIRST_PIECE_MOVED - PLACE_STAR_PIECES)].y;
                    }
                    else
                    {
                        starPieces[j]->x = gMapPlaces[slot].x;
                        starPieces[j]->y = gMapPlaces[slot].y;
                    }

                    starPieces[j]->prio0 = 1;
                    starPieces[j]->prio1 = 1;
                    starPieces[j]->prio2 = 1;
                    starPieces[j]->prio3 = 1;
                    starPieces[j]->depth = MENU_SPRITE_DEPTH;
                    starPieces[j]->affineSlot = 0;
                    starPieces[j]->callAlways = 0;
                    starPieces[j]->unpackNow = 0;
                }
            }
        }
        else if (read_var(VAR_MAP_GOAL) != 0 && read_var(VAR_MAP_GOAL) != PLACE_LITTLE_FUNGITOWN_BACK)
        {
            /* without pieces, the map goal gets its own mark */
            this->mark = sprite_new(7, SPRITE_MAP_GOAL, 1, -1, -1, -1, -1);
            sprite_set_anim(this->mark, 0, -1, NULL, 0);
            this->mark->x = gMapPlaces[read_var(VAR_MAP_GOAL)].x;
            this->mark->y = gMapPlaces[read_var(VAR_MAP_GOAL)].y;
            this->mark->prio0 = 1;
            this->mark->prio1 = 1;
            this->mark->prio2 = 1;
            this->mark->prio3 = 1;

            this->mark->depth = MENU_SPRITE_DEPTH;
            this->mark->affineSlot = 0;
            this->mark->callAlways = 0;
            this->mark->unpackNow = 0;
        }

        /* the neon eggs that are not found yet are placed on the map */
        if (read_var(VAR_NEON_EGGS) & THINGS_SEARCHED)
        {
            u8 bit = 1;
            s32 j;

            obj_palettes_load(7, PALETTES_MAP_NEON_EGGS, 0, 0, 0, &slotMask, -1);

            for (j = 0; j < 7; j++, bit <<= 1)
            {
                s32 slot = j + PLACE_NEON_EGGS;

                if ((read_var(VAR_NEON_EGGS) & bit) == 0)
                {
                    neonEggs[j] = sprite_new(7, SPRITE_MAP_NEON_EGG, 1, -1, -1, -1, -1);
                    sprite_set_anim(neonEggs[j], j, -1, NULL, 0);
                    neonEggs[j]->x = gMapPlaces[slot].x;
                    neonEggs[j]->y = gMapPlaces[slot].y;

                    neonEggs[j]->prio0 = 1;
                    neonEggs[j]->prio1 = 1;
                    neonEggs[j]->prio2 = 1;
                    neonEggs[j]->prio3 = 1;
                    neonEggs[j]->depth = MENU_SPRITE_DEPTH;
                    neonEggs[j]->affineSlot = 0;
                    neonEggs[j]->callAlways = 0;
                    neonEggs[j]->unpackNow = 0;
                }
            }
        }
    }

    obj_palettes_load(5, PALETTES_MENU_BROS, 0, 0, 0, &slotMask, -1);

    /* the bro in the room is drawn; both bros when they are together */
    if (!room->together && !room->switching)
    {
        if (room->leader == LEADER_MARIO)
            bro = sprite_new(5, SPRITE_PAUSE_MARIO, 1, -1, -1, -1, -1);
        else
            bro = sprite_new(5, SPRITE_PAUSE_LUIGI, 1, -1, -1, -1, -1);
    }
    else
    {
        bro = sprite_new(5, SPRITE_PAUSE_BROS, 1, -1, -1, -1, -1);
    }

    sprite_set_anim(bro, 1, -1, NULL, 0);
    bro->x = 40;
    bro->y = 46;
    bro->depth = MENU_SPRITE_DEPTH;

    bro->prio0 = 1;
    bro->prio1 = 1;
    bro->prio2 = 1;
    bro->prio3 = 1;
    bro->affineSlot = 0;
    bro->callAlways = 0;
    bro->unpackNow = 0;

    /* the picture of the key item, if there are key items */
    if (itemCount[1] != 0)
    {
        item = sprite_new(7, gKeyItemTable[keyItems[itemPick[itemList]]].sprite, 1, -1, -1, -1, -1);
        sprite_set_anim(item, gKeyItemTable[keyItems[itemPick[itemList]]].anim, -1, NULL, 0);
        item->x = 200;
        item->y = 52;
        item->depth = MENU_SPRITE_DEPTH;

        item->prio0 = 1;
        item->prio1 = 1;
        item->prio2 = 1;
        item->prio3 = 1;
        item->affineSlot = 0;
        item->callAlways = 0;
        item->unpackNow = 0;
    }

    for (s32 k = 0; k < 2; k++)
    {
        /* a bro who is away, or not in the party, is drawn as missing */
        if (gPartySpriteRecs[k].spriteId == 0 || (!room->together && !room->switching && room->leader != k))
        {
            obj_palettes_load(5, PALETTES_MENU_BROS, 0, 0, 0, &slotMask, -1);
            bros[k] = sprite_new(5, SPRITE_MISSING_BRO, 1, -1, -1, -1, -1);
            sprite_set_anim(bros[k], k, -1, NULL, 0);
            sprite_turn_on(bros[k]);
            bros[k]->x = 204 - k * 96;
            bros[k]->y = 80;
            bros[k]->depth = MENU_SPRITE_DEPTH;

            bros[k]->prio0 = 3;
            bros[k]->prio1 = 3;
            bros[k]->prio2 = 3;
            bros[k]->prio3 = 3;
            bros[k]->affineSlot = 0;
            bros[k]->callAlways = 0;
            bros[k]->unpackNow = 0;
        }
        else
        {
            obj_palettes_load(0, sprite_entry(0, gPartySpriteRecs[k].spriteId)->paletteId, 0, 0, 0, &slotMask,
                              -1);
            bros[k] = sprite_new(0, gPartySpriteRecs[k].spriteId, 1, -1, -1, -1, -1);
            sprite_set_anim(bros[k], gPartySpriteRecs[k].anim, -1, NULL, 0);
            sprite_set_anim(bros[k], gPartySpriteRecs[k].anim, gPartySpriteRecs[k].frame, NULL, 0);
            sprite_turn_on(bros[k]);

            bros[k]->x = 204 - k * 96;
            bros[k]->y = 80;
            bros[k]->depth = MENU_SPRITE_DEPTH;
            bros[k]->prio0 = 3;
            bros[k]->prio1 = 3;
            bros[k]->prio2 = 3;
            bros[k]->prio3 = 3;

            bros[k]->affineSlot = 0;
            bros[k]->callAlways = 0;
            bros[k]->unpackNow = 0;
            bros[k]->hold = 1;
            bros[k]->endMode = ANIM_HOLD_LAST;
        }
    }

    /* the title of the page, at the top */
    pageTitle = sprite_new(5, SPRITE_PAUSE_PAGE_TITLE, 1, -1, -1, -1, -1);
    sprite_set_anim(pageTitle, 0, -1, NULL, 0);
    sprite_turn_on(pageTitle);
    pageTitle->x = 120;
    pageTitle->y = 32;
    pageTitle->depth = MENU_SPRITE_DEPTH;
    pageTitle->prio0 = 0;
    pageTitle->prio1 = 0;
    pageTitle->prio2 = 0;
    pageTitle->prio3 = 0;

    pageTitle->affineSlot = 0;
    pageTitle->callAlways = 0;
    pageTitle->unpackNow = 0;
    pageTitle->endMode = ANIM_HOLD_LAST;
    pageTitle->hold = 1;

    sprites_step_anims();
    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
}

/* ==========================================================================
 * Drawing the overview
 * ========================================================================== */

/* Draws the overview: the play time, the stars and coins, and HP, BP and level of the bros. */
u16 *PauseMenu::overview_draw(u16 *oam)
{
    u16 tiles[2] = { gPartySpriteRecs[0].otherFace ? 624 : 272, gPartySpriteRecs[1].otherFace ? 624 : 272 };
    u8 pals[2] = { gPartySpriteRecs[0].otherFace ? 7 : 6, gPartySpriteRecs[1].otherFace ? 7 : 6 };

    /* the levels of the bros are drawn once the title has come in */
    if (waveFlag != 0)
        oam = draw_bro_levels(oam);

    /* the coins, then the play time */
    oam = draw_number_sprites(NUMBER_RIGHT, gParty->coins, oam, 108, 8, 4, -1, 7);

    u32 frames = gSys.playTime;

    /* past the longest time, the play time shows 99:59 */
    if (frames > MAX_PLAY_TIME)
    {
        oam = draw_number_sprites(NUMBER_FONT_2, 99, oam, 158, 8, 2, -1, 6);
        oam = draw_number_sprites(NUMBER_FONT_2, 59, oam, 172, 8, 2, -1, 6);
    }
    else
    {
        /* the play time is in seconds: first the minutes, then the hours */
        s32 time = DIV(frames, 60);

        for (s32 i = 0; i <= 1; i++)
        {
            u32 digitX = 172;

            time /= 60;
            s32 value = MOD(time, i != 0 ? 99 : 60); /* BUG: 99 hours are shown as 0 (100 was meant) */

            /* a one-digit number gets a zero in front, so it keeps two places */
            if (DIV(value, 10) == 0)
            {
                oam = draw_number_sprites(NUMBER_FONT_2, 0, oam, 172 - i * 14, 8, 1, -1, -1);
                digitX = 178;
            }

            oam = draw_number_sprites(NUMBER_FONT_2, value, oam, digitX - i * 14, 8, 2, -1, 6);
        }
    }

    /* the fixed pictures and labels of the overview */
    oam = draw_sprite(oam, 169, 8, 0, OAM_SHAPE_TALL, 0, TILE_COLON, 2, 1, 0, 0);
    oam = draw_sprite(oam, 96, 0, 0, OAM_SHAPE_WIDE, 3, 256, 2, 1, 0, 0);
    oam = draw_sprite(oam, 160, 0, 0, OAM_SHAPE_SQUARE, 2, 288, 2, 1, 0, 0);
    oam = draw_sprite(oam, 32, 0, 0, OAM_SHAPE_WIDE, 3, 352, 2, 4, 0, 0);
    oam = draw_sprite(oam, 192, 0, 0, OAM_SHAPE_SQUARE, 2, 388, 2, 4, 0, 0);
    oam = draw_sprite(oam, 176, 16, 0, OAM_SHAPE_SQUARE, 1, 384, 2, 4, 0, 0);
    oam = draw_sprite(oam, 114, 103, 0, OAM_SHAPE_SQUARE, 2, 404, 2, 4, 0, 0);
    oam = draw_sprite(oam, 114, 135, 0, OAM_SHAPE_WIDE, 1, 420, 2, 4, 0, 0);

    /* a picture for each row of the overview */
    s32 row = 0;
    for (s32 item = 0; item < rowCount; item++, row++)
    {
        s32 nextItem;

        /* without a map row, the rows are counted one further */
        if (item == 0 && !test_flag(gGameVars->roomFlags, NULL, FLAG_MAP))
            row++;

        if (this->row != rowCount - (nextItem = item + 1))
        {
            oam = draw_sprite(oam, 8, rowCount * 16 + 32 - item * 24, 0, OAM_SHAPE_SQUARE, 2,
                              (176 - row * 16), 2, 3, 0, 0);
        }

        oam = draw_sprite(oam, 16, rowCount * 16 + 48 - item * 24, 0, OAM_SHAPE_SQUARE, 1, 104, 2, 5, 0, 0);
    }

    s32 bro;

    /* HP and BP of each bro: the current value, then the maximum */
    for (bro = 0; bro <= 1; bro++)
    {
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].hp, oam, 160 - bro * 96, 80, 3, -1, -1);
        oam =
            draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxHp, oam, 192 - bro * 96, 84, 3, -1, -1);
        oam = draw_sprite(oam, 185 - bro * 96, 88, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);

        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].bp, oam, 160 - bro * 96, 104, 3, -1, -1);
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxBp, oam, 192 - bro * 96, 108, 3, -1,
                                  -1);
        oam = draw_sprite(oam, 185 - bro * 96, 112, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
        oam =
            draw_sprite(oam, 188 - bro * 96, 44, 0, OAM_SHAPE_SQUARE, 2, tiles[bro] + 32, 3, pals[bro], 0, 0);
        oam = draw_sprite(oam, 188 - bro * 96, 76, 0, OAM_SHAPE_WIDE, 1, tiles[bro] + 48, 3, pals[bro], 0, 0);
        oam = draw_sprite(oam, 128 - bro * 96, 80, 0, OAM_SHAPE_WIDE, 2, TILE_HP, 2, 2, 0, 0);
        oam = draw_sprite(oam, 128 - bro * 96, 104, 0, OAM_SHAPE_WIDE, 2, TILE_BP, 2, 2, 0, 0);
    }

    return oam;
}

/* Draws the items page: the icons of the list, and below what the item does for each bro: his HP and BP, or
 * the stat it raises. */
u16 *PauseMenu::items_draw(u16 *oam)
{
    u16 tileBases[2] = { gPartySpriteRecs[0].otherFace != 0 ? 624 : 272,
                         gPartySpriteRecs[1].otherFace != 0 ? 624 : 272 };
    s32 slot;
    s32 idx;
    s32 i;
    s32 bro;
    u8 palettes[2] = { gPartySpriteRecs[0].otherFace != 0 ? 7 : 6,
                       gPartySpriteRecs[1].otherFace != 0 ? 7 : 6 };

    /* a long list gets two arrows, up and down */
    if (itemCount[itemList] > 6)
    {
        for (s32 n = 0; n < 2; n++)
            oam = draw_sprite(oam, 124, n * 73, 0, OAM_SHAPE_SQUARE, 0, TILE_LIST_ARROW, 0, 2, 0, n);
    }

    /* the list of icons; the key items show the picture of one item */
    if (itemList != BAG_KEY_ITEMS)
    {
        /* the first icon shown is the one in the row of the cursor */
        idx = (itemPick[itemList] & ITEM_INDEX_MASK) - itemRow[itemList];
        if (idx < 0)
            idx = itemCount[itemList] + (itemPick[itemList] & ITEM_INDEX_MASK) - itemRow[itemList];

        for (slot = 0; slot < (itemCount[itemList] > 5 ? 6 : itemCount[itemList]); slot++)
        {
            u32 tile;

            /* beans have their own icons, with their own numbers */
            if (itemList != BAG_ITEMS)
                tile = beans[idx];
            else
                tile = items[idx];

            if (itemList != BAG_ITEMS)
                tile += 437;
            else
                tile = (u16)(428 + gItemTable[tile].icon);

            /* each icon goes in its row; the list wraps around at the end */
            oam = draw_sprite(oam, 70, slot * 11 + 9, 0, OAM_SHAPE_SQUARE, 0, tile + 32, 2, 2, 0, 0);
            idx++;
            if (idx >= itemCount[itemList])
                idx = 0;
        }
    }

    /* the tab of the bag */
    oam = draw_sprite(oam, 32, 4, 0, OAM_SHAPE_SQUARE, 2, itemList * 16 + 544, 1, 2, 0, 0);

    /* the two markers that show the bag's place among the three lists */
    for (i = 0; i < 2; i++)
    {
        u8 mark = itemList + i + 1;

        if (mark > 2)
            mark -= 3;

        oam = draw_sprite(oam, 32 - i * 24, 48, 0, OAM_SHAPE_SQUARE, 1, mark * 4 + 592, 1, 2, 0, 0);
        oam = draw_sprite(oam, 32 - i * 24, 64, 0, OAM_SHAPE_SQUARE, 1, 338 - i * 4, 1, 0, 0, 0);
        oam = draw_sprite(oam, 24 - i * 24, 40, 0, OAM_SHAPE_SQUARE, 2, 112, 1, 0, 0, 0);
    }

    for (bro = 0; bro < 2; bro++)
    {
        const ItemEntry *row = &gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]];
        u16 cur[6] = { gParty->bros[bro].maxHpBase, gParty->bros[bro].speed, gParty->bros[bro].stache,
                       gParty->bros[bro].maxBpBase, gParty->bros[bro].pow,   gParty->bros[bro].def };
        u16 max[6] = { 999, 999, 999, 999, 999, 999 };

        /* an item that raises a stat: the stat, and its value after the item */
        if (itemList == BAG_ITEMS &&
            gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind >= ITEM_KIND_RAISE_MAX_HP &&
            gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind <= ITEM_KIND_RAISE_DEF)
        {
            u8 stat = row->kind - ITEM_KIND_RAISE_MAX_HP;

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, cur[stat], oam, 168 - bro * 112, 108, 3,
                                      -1, -1);

            if (cur[stat] <= max[stat])
            {
                if (cur[stat] + row->amount >= max[stat])
                {
                    oam = draw_number_sprites(0, max[stat], oam, 200 - bro * 112, 108, 3, -1, -1);
                }
                else
                {
                    oam =
                        draw_number_sprites(0, cur[stat] + row->amount, oam, 200 - bro * 112, 108, 3, -1, -1);
                }

                oam = draw_sprite(oam, 194 - bro * 112, 116, 0, OAM_SHAPE_SQUARE, 0, TILE_ARROW, 1, 0, 0, 0);
            }
        }
        else if (itemList == BAG_ITEMS &&
                 gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind == ITEM_KIND_RAISE_CHOSEN)
        {
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, cur[reelStat], oam, 168 - bro * 112, 108,
                                      3, -1, -1);

            if (cur[reelStat] != max[reelStat])
            {
                oam =
                    draw_number_sprites(0, cur[reelStat] + row->amount, oam, 200 - bro * 112, 108, 3, -1, -1);
                oam = draw_sprite(oam, 194 - bro * 112, 116, 0, OAM_SHAPE_SQUARE, 0, TILE_ARROW, 1, 0, 0, 0);
            }
        }
        else
        {
            /* other items: the HP and BP, with their maximum */
            oam =
                draw_number_sprites(NUMBER_RIGHT, gParty->bros[bro].hp, oam, 168 - bro * 112, 100, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_FONT_1, gParty->bros[bro].maxHp, oam, 200 - bro * 112, 100, 3,
                                      -1, -1);
            oam = draw_sprite(oam, 194 - bro * 112, 108, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
            oam =
                draw_number_sprites(NUMBER_RIGHT, gParty->bros[bro].bp, oam, 168 - bro * 112, 116, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_FONT_1, gParty->bros[bro].maxBp, oam, 200 - bro * 112, 116, 3,
                                      -1, -1);
            oam = draw_sprite(oam, 194 - bro * 112, 124, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
        }

        /* the face and the name of the bro */
        oam = draw_sprite(oam, 120 - bro * 112, 88, 0, OAM_SHAPE_SQUARE, 2, tileBases[bro] + 32, 3,
                          palettes[bro], 0, 0);
        oam = draw_sprite(oam, 120 - bro * 112, 120, 0, OAM_SHAPE_WIDE, 1, tileBases[bro] + 48, 3,
                          palettes[bro], 0, 0);
    }

    return oam;
}

/* Draws the names of the numbers on the items page: HP and BP, or for an item that raises a stat its name. */
u16 *PauseMenu::items_draw_labels(u16 *oam)
{
    for (s32 i = 0; i < 2; i++)
    {
        u16 tiles[6] = {
            160, 192, 200, 168, 176, 184
        }; /* the names of the stats, in the order of ITEM_KIND_RAISE_... */

        if (itemList == BAG_ITEMS &&
            gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind >= ITEM_KIND_RAISE_MAX_HP &&
            gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind <= ITEM_KIND_RAISE_DEF)
        {
            oam = draw_sprite(oam, 136 - i * 112, 108, 0, OAM_SHAPE_WIDE, 2,
                              (tiles[gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind -
                                     ITEM_KIND_RAISE_MAX_HP] +
                               32),
                              2, 2, 0, 0);
        }
        else if (itemList == BAG_ITEMS &&
                 gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].kind == ITEM_KIND_RAISE_CHOSEN)
        {
            oam = draw_sprite(oam, 136 - i * 112, 108, 0, OAM_SHAPE_WIDE, 2, (tiles[reelStat] + 32), 2, 2, 0,
                              0);
        }
        else
        {
            oam = draw_sprite(oam, 136 - i * 112, 100, 0, OAM_SHAPE_WIDE, 2, TILE_HP, 2, 2, 0, 0);
            oam = draw_sprite(oam, 136 - i * 112, 116, 0, OAM_SHAPE_WIDE, 2, TILE_BP, 2, 2, 0, 0);
        }
    }

    return oam;
}

/* Draws the gear page: the icon on its way to the bro, then either the open list, with who wears what and how
 * the gear under the cursor would change the stats, or the kinds of gear with the stats they raise. */
u16 *PauseMenu::gear_draw(u16 *oam)
{
    u8 worn[3] = { gParty->bros[gearBro].gear[WORN_PANTS], gParty->bros[gearBro].gear[WORN_BADGE],
                   gParty->bros[gearBro].gear[WORN_ACCESSORY] };
    u8 *lists[3] = { pants, badges, accessories };
    u8 stat1, stat2;
    s32 row;
    u16 rowTile;
    u16 iconTile;
    s32 slot;
    s32 wornBy;
    s32 i;

    /* the gear on its way: its icon is drawn at the flying position */
    if (gearSwap == 1)
    {
        if ((gearList & GEAR_INDEX_MASK) == GEAR_PANTS)
            iconTile = TILE_PANTS + gPantsTable[pants[gearCursor]].wearers;
        else if ((gearList & GEAR_INDEX_MASK) == GEAR_BADGES)
            iconTile = TILE_BADGE;
        else if ((gearList & GEAR_INDEX_MASK) == GEAR_ACCESSORIES)
            iconTile = TILE_ACCESSORY;

        oam = draw_sprite(oam, iconX >> 8, iconY >> 8, 0, OAM_SHAPE_SQUARE, 0, iconTile, 2, 2, 0, 0);
    }

    /* the two stats that the gear worn by the bro gives */
    switch (gearList & GEAR_INDEX_MASK)
    {
    case GEAR_PANTS:
        if (gParty->bros[gearBro].gear[WORN_PANTS] == GEAR_NONE)
        {
            stat1 = GEAR_STAT_NONE;
            stat2 = GEAR_STAT_NONE;
        }
        else
        {
            stat1 = gPantsTable[gParty->bros[gearBro].gear[WORN_PANTS]].stat1;
            stat2 = gPantsTable[gParty->bros[gearBro].gear[WORN_PANTS]].stat2;
        }

        break;

    case GEAR_BADGES:
        if (gParty->bros[gearBro].gear[WORN_BADGE] == GEAR_NONE)
        {
            stat1 = GEAR_STAT_NONE;
            stat2 = GEAR_STAT_NONE;
        }
        else
        {
            stat1 = gBadgeTable[gParty->bros[gearBro].gear[WORN_BADGE]].stat1;
            stat2 = gBadgeTable[gParty->bros[gearBro].gear[WORN_BADGE]].stat2;
        }

        break;

    case GEAR_ACCESSORIES:
        stat1 = GEAR_STAT_NONE;

        if (gParty->bros[gearBro].gear[WORN_ACCESSORY] == GEAR_NONE)
            stat2 = GEAR_STAT_NONE;
        else
            stat2 = gAccessoryTable[gParty->bros[gearBro].gear[WORN_ACCESSORY]].stat;

        break;
    }

    /* the open list: its picture is drawn on the right side */
    if (gearList & GEAR_LIST_OPEN)
    {
        oam = draw_sprite(oam, 96, 0, 0, OAM_SHAPE_TALL, 2,
                          ((gearList & GEAR_INDEX_MASK) * 8 + TILE_GEAR_LISTS), 2, 2, 0, 0);
    }
    else
    {
        /* the more kinds there are, the higher the first one */
        oam = draw_sprite(oam, 96,
                          32 - test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES) * 16 -
                              test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) * 8,
                          0, OAM_SHAPE_TALL, 2, TILE_GEAR_LISTS, 2, 2, 0, 0);

        /* the kinds of gear: the badges and accessories only if the player has them */
        if (test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES))
        {
            oam = draw_sprite(oam, 96, 48 - test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) * 16, 0,
                              OAM_SHAPE_TALL, 2, TILE_GEAR_LISTS + 8, 2, 2, 0, 0);
        }

        if (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES))
            oam = draw_sprite(oam, 96, 56, 0, OAM_SHAPE_TALL, 2, TILE_GEAR_LISTS + 16, 2, 2, 0, 0);
    }

    if (gearList & GEAR_LIST_OPEN)
    {
        /* the list is shown from the cursor's row on; the rest wraps around to the top */
        if (gearCursor + gearRow < gearCount[gearList & GEAR_INDEX_MASK])
            slot = gearCursor + gearRow;
        else
            slot = gearRow - (gearCount[gearList & GEAR_INDEX_MASK] - gearCursor);

        /* a long list gets its arrows */
        if (gearCount[gearList & GEAR_INDEX_MASK] > 6)
        {
            for (i = 0; i < 2; i++)
                oam = draw_sprite(oam, 152, 15 + i * 74, 0, OAM_SHAPE_SQUARE, 0, TILE_LIST_ARROW, 0, 2, 0, i);
        }

        /* each row: the gear, and who wears it */
        for (row = 0;
             row < (gearCount[gearList & GEAR_INDEX_MASK] > 5 ? 6 : gearCount[gearList & GEAR_INDEX_MASK]);
             row++)
        {
            wornBy = 0;

            if ((gearList & GEAR_INDEX_MASK) == GEAR_PANTS)
            {
                rowTile = TILE_PANTS + gPantsTable[pants[slot]].wearers;

                /* Who wears a piece of gear: 1 Mario, 2 Luigi, 3 both */
                if (pants[slot] == gParty->bros[PARTY_MARIO].gear[WORN_PANTS] &&
                    pants[slot] == gParty->bros[PARTY_LUIGI].gear[WORN_PANTS])
                    wornBy = 3;
                else if (pants[slot] == gParty->bros[PARTY_MARIO].gear[WORN_PANTS])
                    wornBy = 1;
                else if (pants[slot] == gParty->bros[PARTY_LUIGI].gear[WORN_PANTS])
                    wornBy = 2;
            }
            else if ((gearList & GEAR_INDEX_MASK) == GEAR_BADGES)
            {
                rowTile = TILE_BADGE;

                /* Who wears a piece of gear: 1 Mario, 2 Luigi, 3 both */
                if (badges[slot] == gParty->bros[PARTY_MARIO].gear[WORN_BADGE] &&
                    badges[slot] == gParty->bros[PARTY_LUIGI].gear[WORN_BADGE])
                    wornBy = 3;
                else if (badges[slot] == gParty->bros[PARTY_MARIO].gear[WORN_BADGE])
                    wornBy = 1;
                else if (badges[slot] == gParty->bros[PARTY_LUIGI].gear[WORN_BADGE])
                    wornBy = 2;
            }
            else if ((gearList & GEAR_INDEX_MASK) == GEAR_ACCESSORIES)
            {
                rowTile = TILE_ACCESSORY;

                /* Who wears a piece of gear: 1 Mario, 2 Luigi, 3 both */
                if (accessories[slot] == gParty->bros[PARTY_MARIO].gear[WORN_ACCESSORY] &&
                    accessories[slot] == gParty->bros[PARTY_LUIGI].gear[WORN_ACCESSORY])
                    wornBy = 3;
                else if (accessories[slot] == gParty->bros[PARTY_MARIO].gear[WORN_ACCESSORY])
                    wornBy = 1;
                else if (accessories[slot] == gParty->bros[PARTY_LUIGI].gear[WORN_ACCESSORY])
                    wornBy = 2;
            }

            /* the picture of the gear, then the bros who wear it */
            oam = draw_sprite(oam, 100, row * 11 + 24, 0, OAM_SHAPE_SQUARE, 0, rowTile, 2, 2, 0, 0);

            if (wornBy == 3)
            {
                slot--;
                for (i = 0; i < 2; i++)
                    oam = draw_sprite(oam, 86 + i * 6, row * 11 + 24, 0, OAM_SHAPE_SQUARE, 0,
                                      TILE_WORN_BY_MARIO + i, 2, 2, 0, 0);
            }
            else
            {
                slot--;
                if (wornBy != 0)
                    oam = draw_sprite(oam, 92, row * 11 + 24, 0, OAM_SHAPE_SQUARE, 0,
                                      wornBy + TILE_WORN_BY_MARIO - 1, 2, 2, 0, 0);
            }

            if (slot < 0)
                slot = gearCount[gearList & GEAR_INDEX_MASK] - 1;
        }

        /* the stats of the gear under the cursor, against the worn one */
        if ((gearList & GEAR_INDEX_MASK) == GEAR_PANTS)
        {
            oam = draw_sprite(oam, 8, 100, 0, OAM_SHAPE_WIDE, 2, TILE_HP, 2, 2, 0, 0);
            oam = draw_sprite(oam, 112, 100, 0, OAM_SHAPE_WIDE, 2, TILE_DEF, 2, 2, 0, 0);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[gearBro].maxHp, oam, 40,
                                      100, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[gearBro].def, oam, 144,
                                      100, 3, -1, -1);
            oam = draw_pants_stats(oam, gearBro, worn[gearList & GEAR_INDEX_MASK],
                                   lists[gearList & GEAR_INDEX_MASK][gearCursor], 0);
        }
        else if ((gearList & GEAR_INDEX_MASK) == GEAR_BADGES)
        {
            oam = draw_sprite(oam, 8, 100, 0, OAM_SHAPE_WIDE, 2, TILE_BP, 2, 2, 0, 0);
            oam = draw_sprite(oam, 112, 100, 0, OAM_SHAPE_WIDE, 2, TILE_POW, 2, 2, 0, 0);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[gearBro].maxBp, oam, 40,
                                      100, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[gearBro].pow, oam, 144,
                                      100, 3, -1, -1);
            oam = draw_badge_stats(oam, gearBro, worn[gearList & GEAR_INDEX_MASK],
                                   lists[gearList & GEAR_INDEX_MASK][gearCursor], 0);
        }
        else if (worn[gearList & GEAR_INDEX_MASK] != GEAR_NONE)
        {
            oam = draw_gear_effects(oam, gAccessoryTable[worn[gearList & GEAR_INDEX_MASK]].stat,
                                    gAccessoryTable[lists[gearList & GEAR_INDEX_MASK][gearCursor]].stat);
        }
    }
    else
    {
        /* the kinds of gear: the bro's base stats */
        if (gearList == GEAR_PANTS)
        {
            oam = draw_sprite(oam, 8, 100, 0, OAM_SHAPE_WIDE, 2, TILE_HP, 2, 2, 0, 0);
            oam = draw_sprite(oam, 112, 100, 0, OAM_SHAPE_WIDE, 2, TILE_DEF, 2, 2, 0, 0);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[gearBro].maxHpBase, oam,
                                      40, 100, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[gearBro].defBase, oam,
                                      144, 100, 3, -1, -1);
        }
        else if (gearList == GEAR_BADGES)
        {
            oam = draw_sprite(oam, 8, 100, 0, OAM_SHAPE_WIDE, 2, TILE_BP, 2, 2, 0, 0);
            oam = draw_sprite(oam, 112, 100, 0, OAM_SHAPE_WIDE, 2, TILE_POW, 2, 2, 0, 0);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[gearBro].maxBpBase, oam,
                                      40, 100, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[gearBro].powBase, oam,
                                      144, 100, 3, -1, -1);
        }

        /* the stats that the kinds raise are shown under them */
        if (stat1 >= GEAR_STAT_MAX_HP && stat1 != GEAR_STAT_NONE)
            oam = draw_raised_stat(oam, gearBro, stat1);
        if (stat2 >= GEAR_STAT_MAX_HP && stat2 != GEAR_STAT_NONE)
            oam = draw_raised_stat(oam, gearBro, stat2);
    }

    return oam;
}

/* Draws the status page of a bro: what he can do (hammer, hand power), his level, HP, BP and stats, the
 * experience he has and still needs, and what he wears. */
u16 *PauseMenu::status_draw(u16 *oam)
{
    oam = draw_sprite(oam, 16, 128, 0, OAM_SHAPE_SQUARE, 2, 480, 2, 5, 0, 0);
    oam = draw_sprite(oam, 24, 141, 0, OAM_SHAPE_SQUARE, 1, 104, 2, 5, 0, 0);

    /* the hammer, with its color for the super and ultra hammers */
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_HAMMERS))
    {
        u8 palette = 5 + test_flag(gGameVars->roomFlags, NULL, FLAG_SUPER_HAMMERS) +
                     test_flag(gGameVars->roomFlags, NULL, FLAG_ULTRA_HAMMERS);

        oam = draw_sprite(oam, 48, 128, 0, OAM_SHAPE_SQUARE, 2, 496, 2, palette, 0, 0);
        oam = draw_sprite(oam, 56, 141, 0, OAM_SHAPE_SQUARE, 1, 104, 2, 5, 0, 0);
    }

    /* the hand power of this bro, if he has it */
    if (test_flag(gGameVars->roomFlags, NULL, statusBro + FLAG_FIREBRAND))
    {
        oam = draw_sprite(oam, 80, 128, 0, OAM_SHAPE_SQUARE, 2, statusBro * 16 + 512, 2, 5, 0, 0);
        oam = draw_sprite(oam, 88, 141, 0, OAM_SHAPE_SQUARE, 1, 104, 2, 5, 0, 0);
    }

    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[statusBro].level, oam, 144, 24, 2, -1, -1);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[statusBro].hp, oam, 104, 40, 3, -1, -1);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[statusBro].maxHp, oam, 136, 44, 3, -1, -1);
    oam = draw_sprite(oam, 128, 50, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
    oam = draw_sprite(oam, 72, 40, 0, OAM_SHAPE_WIDE, 2, TILE_HP, 2, 2, 0, 0);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[statusBro].bp, oam, 104, 64, 3, -1, -1);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[statusBro].maxBp, oam, 136, 68, 3, -1, -1);
    oam = draw_sprite(oam, 128, 74, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
    oam = draw_sprite(oam, 72, 64, 0, OAM_SHAPE_WIDE, 2, TILE_BP, 2, 2, 0, 0);

    /* the stats in a column on the right */
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[statusBro].pow, oam, 200, 24, 3, -1, -1);
    oam = draw_sprite(oam, 168, 24, 0, OAM_SHAPE_WIDE, 2, TILE_POW, 2, 2, 0, 0);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[statusBro].def, oam, 200, 40, 3, -1, -1);
    oam = draw_sprite(oam, 168, 40, 0, OAM_SHAPE_WIDE, 2, TILE_DEF, 2, 2, 0, 0);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[statusBro].speed, oam, 200, 56, 3, -1, -1);
    oam = draw_sprite(oam, 168, 56, 0, OAM_SHAPE_WIDE, 2, TILE_SPEED, 2, 2, 0, 0);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[statusBro].stache, oam, 200, 72, 3, -1, -1);
    oam = draw_sprite(oam, 168, 72, 0, OAM_SHAPE_WIDE, 2, TILE_STACHE, 2, 2, 0, 0);
    oam = draw_number_sprites(NUMBER_RIGHT, gParty->bros[statusBro].exp, oam, 176, 104, 6, -1, -1);

    /* the experience he has, and what he still needs for the next level */
    if (gParty->bros[statusBro].level == LEVEL_MAX)
    {
        oam = draw_sprite(oam, 216, 138, 0, OAM_SHAPE_SQUARE, 0, TILE_SAME, 2, 0, 0, 0);
    }
    else
    {
        oam = draw_number_sprites(NUMBER_RIGHT,
                                  gLevelExpTable[statusBro][gParty->bros[statusBro].level - 1].exp -
                                      gParty->bros[statusBro].exp,
                                  oam, 176, 128, 6, -1, -1);
    }

    /* the gear he wears, with its picture on the left */
    if (gParty->bros[statusBro].gear[WORN_PANTS] != GEAR_NONE)
    {
        s32 y = 108 - test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES) * 5 -
                test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) * 6;

        oam = draw_sprite(oam, 13, y, 0, OAM_SHAPE_SQUARE, 0,
                          (TILE_PANTS + gPantsTable[gParty->bros[statusBro].gear[WORN_PANTS]].wearers), 2, 2,
                          0, 0);
    }

    if (gParty->bros[statusBro].gear[WORN_BADGE] != GEAR_NONE)
    {
        u8 accessories = test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES);
        s32 y = 114 - accessories * 6;

        oam = draw_sprite(oam, 13, y, 0, OAM_SHAPE_SQUARE, 0, TILE_BADGE, 2, 2, 0, 0);
    }

    if (gParty->bros[statusBro].gear[WORN_ACCESSORY] != GEAR_NONE)
        oam = draw_sprite(oam, 13, 119, 0, OAM_SHAPE_SQUARE, 0, TILE_ACCESSORY, 2, 2, 0, 0);
    return oam;
}

/* Draws the names of the two areas on the map. Their letters were unpacked to the end of the sprite tiles. */
u16 *PauseMenu::map_draw_labels(u16 *oam)
{
    if (mapNames != 0 && mapNames != NO_MAP)
    {
        for (s32 block = 0; block < 2; block++)
        {
            u16 base;

            if (labelWidth[block] == 0 && labelGfx[block] == NULL)
                continue;

            base = block != 0 ? 1024 - (labelWidth[0] >> 3) * 2 - (labelWidth[1] >> 3) * 2
                              : 1024 - (labelWidth[0] >> 3) * 2;

            for (s32 row = 0; row < 2; row++)
            {
                for (s32 col = 0; col < labelWidth[block] >> 3; col++)
                {
                    oam = draw_sprite(oam, col * 8 + labelX[block], labelY[block] + row * 8, 0,
                                      OAM_SHAPE_SQUARE, 0, (base + row * (labelWidth[block] >> 3) + col), 0,
                                      0, 0, 0);
                }
            }
        }
    }

    return oam;
}

/* ==========================================================================
 * Sliding the pages: slider and layers
 * ========================================================================== */

/* One step of the slider. Returns SLIDE_AT_... once it has got to its place. */
u32 PauseMenu::slider_step()
{
    u32 result = 0;
    BgLayer *slide = layers;

    if (slide->state == SLIDE_OVERVIEW)
        return 0;

    switch (slide->state)
    {
    case SLIDE_TO_PAGE:
        /* the page slides in until it is in place */
        if (slide->pos > 0)
        {
            if (slide->pos - slideSpeed < 0)
                slide->pos = 0;
            else
                slide->pos -= slideSpeed;

            /* The slider gets faster, moves on at 8 pixels per frame, and slows down again. */
            if (slidePhase == 0)
                slideSpeed++;
            else if (slidePhase == 6)
                slideSpeed--;

            if (slideSpeed <= 0)
                slideSpeed = 1;
            else if (slideSpeed == 8 && ++slidePhase == 6)
                slideSpeed = 7;
        }
        else
        {
            slideSpeed = 128;
            layers->state = SLIDE_PAGE;
            result = SLIDE_AT_PAGE;
        }

        break;

    case SLIDE_TO_OVERVIEW:
        /* the page slides back until it is at rest */
        if (slide->pos < SLIDER_REST)
        {
            slide->pos += slideSpeed;
            if (layers->pos > SLIDER_REST)
                layers->pos = SLIDER_REST;

            if (slidePhase == 0)
                slideSpeed++;
            else if (slidePhase == 6)
                slideSpeed--;

            if (slideSpeed <= 0)
                slideSpeed = 1;
            else if (slideSpeed == 8 && ++slidePhase == 6)
                slideSpeed = 7;
        }
        else
        {
            slideSpeed = 128;
            layers->state = SLIDE_OVERVIEW;
            result = SLIDE_AT_OVERVIEW;
        }

        break;
    }

    return result;
}

/* One step of a layer that changes its picture. Returns 1 once it rests again. */
u32 PauseMenu::layer_step(BgLayer *layer, u8 bg)
{
    u32 result = 0;

    switch (layer->state)
    {
    case LAYER_LEAVES:
        /* a layer without a target waits until its step count is reached */
        if (layer->target == 0)
        {
            if (++layer->pos > layer->step)
                layer->state = LAYER_CHANGES;
        }
        else if ((layer->target < 0 && layer->pos > layer->target) ||
                 (layer->target > 0 && layer->pos < layer->target))
        {
            /* the layer moves by its step towards the target, and stops there */
            layer->pos += layer->step;

            if ((layer->target < 0 && layer->pos < layer->target) ||
                (layer->target > 0 && layer->pos > layer->target))
            {
                layer->pos = layer->target;
            }
        }
        else
        {
            layer->state = LAYER_CHANGES;
        }

        break;

    case LAYER_CHANGES:
    {
        /* the layer shows its map from the bank of VRAM it is in */
        u16 bank = layer->mapBase > 2 * BG_CHAR_SIZE ? 2 * BG_CHAR_SIZE : 0;
        u16 *disp;

        /* the layer starts again from its far end and comes back */
        layer->state = LAYER_RETURNS;
        layer->pos = layer->end;

        /* a layer that is on and ends at its place is turned off */
        if (layer->on)
        {
            if (layer->pos == 0)
            {
                disp = &dispcnt;
                if (*disp & (DISPCNT_BG0_ON << bg))
                {
                    *disp -= DISPCNT_BG0_ON << bg;
                    layer->state = LAYER_RESTS;
                    result = 1;
                    break;
                }
            }
        }
        else
        {
            /* a layer that is off is turned on for this frame */
            disp = &dispcnt;
            *disp |= DISPCNT_BG0_ON << bg;
            layer->on = 1;
        }

        (&REG_BUF_BG0CNT)[bg] =
            (BGCNT_SCREENBASE(layer->mapBase >> 11)) | BGCNT_PRIORITY(2) | BGCNT_CHARBASE(bank >> 14);
        break;
    }

    case LAYER_RETURNS:
        /* the layer moves back towards its rest position */
        if ((layer->end > 0 && layer->pos > 0) || (layer->end < 0 && layer->pos < 0))
        {
            layer->pos += layer->stepBack;
            if ((layer->end > 0 && layer->pos <= 0) || (layer->end < 0 && layer->pos >= 0))
                layer->pos = 0;
        }
        else
        {
            layer->state = LAYER_RESTS;
            result = 1;
        }

        break;
    }

    return result;
}

/* At each VBlank: starts the DMA that gives WIN0 its edges in each line. */
static void pause_circle_window_vblank(void)
{
    DMA_START(0, gCircleWindowNext, REG_ADDR_WIN0H, DMA_EACH_HBLANK(DMA_DEST_FIXED, 1));
}

/* Draws the levels of the bros on the overview. */
u16 *PauseMenu::draw_bro_levels(u16 *oam)
{
    for (s32 i = 0; i < 2; i++)
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[i].level, oam, 168 - i * 96, 56, 2, -1, -1);
    return oam;
}

/* Window 0 or 1 covers the upper -value lines of the screen, or the
 * lower value lines. */
void PauseMenu::window_v_follow(s16 value, u8 index)
{
    s32 absValue = value;

    if (value < 0)
        absValue = -value;
    u16 magnitude = absValue;

    if (value <= 0)
        (&REG_BUF_WIN0V)[index] = magnitude;
    else
        (&REG_BUF_WIN0V)[index] = WIN_RANGE(SCREEN_HEIGHT - magnitude, SCREEN_HEIGHT);
}

/* The page of a bro shows him in a round window */
static void circle_window_open(PauseMenu *menu)
{
    REG_BUF_WIN0H = WIN_RANGE(8, 0x49);
    REG_BUF_WIN0V = WIN_RANGE(0x10, 0x51);
    REG_BUF_WIN1H = WIN_RANGE(0, 0x50);
    REG_BUF_WIN1V = WIN_RANGE(0, 0x59);
    REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ | WIN_OTHER(WIN_BG_ALL);
    REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ | WIN_OTHER(WIN_BG_ALL | WIN_OBJ);

    menu->dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                    (DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON | DISPCNT_WIN1_ON);

    set_irq_callback(IRQ_SLOT_VBLANK, pause_circle_window_vblank);
    REG_IME = 0;
    REG_BUF_DISPSTAT |= DISPSTAT_VBLANK_IRQ;
    REG_IE |= IRQ_VBLANK;
    REG_IF |= IRQ_VBLANK;
    REG_IME = 1;
}

/* The page has arrived: its layers stand at 0 */
static void layers_reset(PauseMenu *menu)
{
    menu->layers[2].x = 0;
    menu->layers[2].pos = 0;
    menu->layers[1].x = 0;
    menu->layers[1].pos = 0;
    menu->layers[0].x = 0;
    menu->layers[0].pos = 0;
    REG_BUF_BG3CNT = BGCNT_SCREENBASE(menu->bgBase[0] >> 11) | BGCNT_PRIORITY(3);
}

/* Slides a page of the menu in or out (PAUSE_SLIDE_...), or sets the registers of the page that is open. */
void PauseMenu::transition_step()
{
    u32 slide;

    switch (page)
    {
    case PAUSE_PAGE_OVERVIEW:
        /* back on the overview: the layers are reset, and the overview's maps are shown */
        layers[2].x = 0;
        layers[2].pos = 0;
        layers[1].x = 0;
        layers[1].pos = 0;
        layers[0].x = 0;
        layers[0].pos = SLIDER_REST;

        REG_BUF_BG3CNT = BGCNT_SCREENBASE(bgBase[0] >> 11) | BGCNT_PRIORITY(3);
        REG_BUF_BG2CNT = BGCNT_SCREENBASE(bgBase[1] >> 11) | BGCNT_PRIORITY(2);
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG0_ON | DISPCNT_BG2_ON);
        transActive = 0;
        break;

    case PAUSE_SLIDE_ITEMS:
        /* the items page slides in or out, one step per frame */
        transTicks++;
        slide = slider_step();
        layer_step(&layers[1], 2);
        layer_step(&layers[2], 1);
        window_v_follow(layers[1].pos, 0);

        /* when the slide is done, the page or the overview is the current one */
        switch (slide)
        {
        case SLIDE_AT_PAGE:
            page = PAUSE_PAGE_ITEMS;
            dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                      (DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            break;

        case SLIDE_AT_OVERVIEW:
            page = PAUSE_PAGE_OVERVIEW;
            dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }

        break;

    /* the items page has arrived: its layers stand still */
    case PAUSE_PAGE_ITEMS:
        layers_reset(this);
        REG_BUF_BG2CNT = BGCNT_SCREENBASE(layers[1].mapBase >> 11) | BGCNT_PRIORITY(2);
        REG_BUF_BG1CNT = BGCNT_SCREENBASE(layers[2].mapBase >> 11) | BGCNT_PRIORITY(2);
        dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                  (DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
        transActive = 0;
        break;

    case PAUSE_SLIDE_GEAR:
        transTicks++;
        slide = slider_step();
        layer_step(&layers[1], 2);
        layer_step(&layers[2], 1);
        window_v_follow(layers[1].pos, 0);

        switch (slide)
        {
        case SLIDE_AT_PAGE:
            page = PAUSE_PAGE_GEAR;

            /* the gear page opens its bro in a round window */
            circle_window_open(this);
            break;

        case SLIDE_AT_OVERVIEW:
            page = PAUSE_PAGE_OVERVIEW;
            dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }

        break;

    case PAUSE_SLIDE_STATUS:
        transTicks++;
        slide = slider_step();
        layer_step(&layers[1], 2);
        layer_step(&layers[2], 1);
        window_v_follow(layers[1].pos, 0);

        switch (slide)
        {
        case SLIDE_AT_PAGE:
            page = PAUSE_PAGE_STATUS;
            circle_window_open(this);
            break;

        case SLIDE_AT_OVERVIEW:
            page = PAUSE_PAGE_OVERVIEW;
            dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }

        break;

    case PAUSE_PAGE_GEAR:
    case PAUSE_PAGE_STATUS:
        /* the gear or status page has arrived: its layers stand still */
        layers_reset(this);
        REG_BUF_BG2CNT = BGCNT_SCREENBASE(layers[1].mapBase >> 11) | BGCNT_PRIORITY(2);
        REG_BUF_BG1CNT = BGCNT_SCREENBASE(layers[2].mapBase >> 11) | BGCNT_PRIORITY(2);
        dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                  (DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON | DISPCNT_WIN1_ON);
        transActive = 0;
        break;

    case PAUSE_SLIDE_MAP:
        transTicks++;
        slide = slider_step();
        layer_step(&layers[1], 2);
        layer_step(&layers[2], 1);

        if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP_BG0))
            layer_step(&layers[3], 0);

        window_v_follow(layers[1].pos, 0);

        switch (slide)
        {
        case SLIDE_AT_PAGE:
            page = PAUSE_PAGE_MAP;

            if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP_BG0))
                dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                          (DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            else
                dispcnt =
                    DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG1_ON | DISPCNT_BG2_ON);

            break;

        case SLIDE_AT_OVERVIEW:
            page = PAUSE_PAGE_OVERVIEW;

            /* the map's tiles are cleared when the overview comes back */
            gMemFill(0, BG_TILES(2, 0), 960 * TILE_SIZE_4BPP);
            redraw = PAUSE_REDRAW_TEXTS;
            dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }

        break;

    case PAUSE_PAGE_MAP:
        layers_reset(this);
        REG_BUF_BG2CNT = BGCNT_SCREENBASE(layers[1].mapBase >> 11) | (BGCNT_PRIORITY(2) | BGCNT_CHARBASE(2));
        REG_BUF_BG1CNT =
            BGCNT_SCREENBASE((layers[2].mapBase >> 11) & 0x1F) | BGCNT_PRIORITY(2) | BGCNT_CHARBASE(2);

        if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP_BG0))
        {
            REG_BUF_BG0CNT =
                BGCNT_SCREENBASE((layers[3].mapBase >> 11) & 0x1F) | BGCNT_PRIORITY(2) | BGCNT_CHARBASE(2);
            dispcnt = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON |
                      (DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
        }
        else
        {
            dispcnt =
                DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON | DISPCNT_BG3_ON | (DISPCNT_BG1_ON | DISPCNT_BG2_ON);
        }

        transActive = 0;
        break;
    }

    /* the scroll registers follow the layers, at the end of every frame */
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_MAP_BG0))
    {
        REG_BUF_BG0HOFS = (u8)layers[3].x;
        REG_BUF_BG0VOFS = (u8)layers[3].pos;
    }

    REG_BUF_BG1HOFS = (u8)layers[2].x;
    REG_BUF_BG1VOFS = (u8)layers[2].pos;
    REG_BUF_BG2HOFS = (u8)layers[1].x;
    REG_BUF_BG2VOFS = (u8)layers[1].pos;
    REG_BUF_BG3HOFS = (u8)layers[0].x;
    REG_BUF_BG3VOFS = (u8)layers[0].pos;
    REG_BUF_DISPCNT = dispcnt;
}

/* ==========================================================================
 * Texts of the pages
 * ========================================================================== */

/* Draws the texts of the page again, or frees or allocates their buffers, by redraw. */
void PauseMenu::texts_redraw()
{
    Room *room = (Room *)parent;

    switch (page)
    {
    case PAUSE_PAGE_OVERVIEW:
    {
        if (redraw == PAUSE_REDRAW_TEXTS)
        {
            /* the text of the row that is chosen, in the language of the game */
            MenuTexts *texts = gPauseMenuTexts[gSys.lang];

            /* the description is cleared and written again */
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);

            if (!test_flag(gGameVars->roomFlags, NULL, FLAG_MAP) && this->row == rowCount)
                draw_text(description, 27, 0, 6, texts->text[this->row + 1], TEXT_NORMAL);
            else
                draw_text(description, 27, 0, 6, texts->text[this->row], TEXT_NORMAL);

            /* the text goes to VRAM in the next VBlank */
            dma_copy_or_queue(description, description - script->text->state->bufferOffset,
                              27 * 3 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
        }
        else if (redraw == PAUSE_REDRAW_FREE)
        {
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);

            /* the description buffer is given back to the heap */
            textHeap->release(description - script->text->state->bufferOffset);
            gMemFill(0, textMap, BG_MAP_SIZE);
        }
        else if (redraw == PAUSE_REDRAW_ALLOC)
        {
            /* the description buffer is taken from the heap, and cleared */
            description = textHeap->alloc(27 * 3 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);
            gMemFill(0, description - script->text->state->bufferOffset, 27 * 3 * TILE_SIZE_4BPP);

            /* the tilemap shows the new buffer in its box */
            fill_tile_rect(
                textMap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index(description - script->text->state->bufferOffset) | TILEMAP_PALETTE(14), 1);
        }

        /* nothing is left to redraw */
        redraw = PAUSE_REDRAW_NONE;
        break;
    }

    case PAUSE_SLIDE_ITEMS:
        /* the list's buffer is freed when the items page is left */
        if (redraw == PAUSE_REDRAW_FREE)
        {
            gMemFill(0, list, 18 * 9 * TILE_SIZE_4BPP);
            textHeap->release(list - script->text->state->bufferOffset);
            fill_tile_rect(textMap, 0x30, 8, 0x12, 9, 0, 0);
        }
        else if (redraw == PAUSE_REDRAW_ALLOC)
        {
            /* the list's buffer is taken from the heap */
            list = textHeap->alloc(18 * 9 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, list, 18 * 9 * TILE_SIZE_4BPP);
            gMemFill(0, list - script->text->state->bufferOffset, 18 * 9 * TILE_SIZE_4BPP);
            fill_tile_rect(textMap, 0x30, 8, 0x12, 9,
                           vram_tile_index(list - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                           1);
        }

        /* the texts are drawn again in the next frame */
        redraw = PAUSE_REDRAW_TEXTS;
        redrawStep = 1;
        break;

    case PAUSE_PAGE_ITEMS:
    {
        /* the items page: the name of the item picked, and its list */
        if (redraw == PAUSE_REDRAW_TEXTS)
        {
            s32 idx = (itemPick[itemList] & ITEM_INDEX_MASK) - itemRow[itemList];
            s32 row;
            u8 *lang;

            if (idx < 0)
                idx = itemCount[itemList] + (itemPick[itemList] & ITEM_INDEX_MASK) - itemRow[itemList];

            u8 y = 6;

            /* the first step draws the name of the item that is picked */
            if (redrawStep == 1)
            {
                gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);

                if (itemList == BAG_ITEMS && itemCount[BAG_ITEMS] != 0)
                {
                    draw_text(description, 27, 0, 6,
                              gItemTable[items[itemPick[itemList] & ITEM_INDEX_MASK]].names[gSys.lang][1],
                              TEXT_NORMAL);
                }
                else if (itemList == BAG_KEY_ITEMS && itemCount[BAG_KEY_ITEMS] != 0)
                {
                    draw_text(
                        description, 27, 0, y,
                        gKeyItemTable[keyItems[itemPick[itemList] & ITEM_INDEX_MASK]].names[gSys.lang][1],
                        TEXT_NORMAL);
                }
                else if (itemList == BAG_BEANS && itemCount[BAG_BEANS] != 0)
                {
                    draw_text(description, 27, 0, y,
                              gBeanTable[beans[itemPick[itemList] & ITEM_INDEX_MASK]].names[gSys.lang][1],
                              TEXT_NORMAL);
                }

                dma_copy_or_queue(description, description - script->text->state->bufferOffset,
                                  27 * 3 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
            }

            /* the list is cleared before its rows are drawn */
            if (redrawStep == 1)
                gMemFill(0, list, 18 * 9 * TILE_SIZE_4BPP);

            for (row = 0, lang = &gSys.lang; row < (itemCount[itemList] > 5 ? 6 : itemCount[itemList]); row++)
            {
                u16 savedHp = 0;
                s16 pal = TEXT_NORMAL;

                /* the ids of the row: an item, a key item and a bean; the list decides which is used */
                u8 ids[3] = { items[idx], keyItems[idx], beans[idx] };

                if (itemList == BAG_ITEMS)
                {
                    /* the rows that are not chosen are greyed while an item is chosen */
                    if ((itemPick[itemList] & ITEM_CHOSEN) && itemRow[itemList] != row)
                    {
                        pal = TEXT_GREYED;
                    }

                    /* the bro who is away counts as fallen for this check */
                    if (!room->together)
                    {
                        savedHp = gParty->bros[room->leader ^ 1].hp;
                        gParty->bros[room->leader ^ 1].hp = 0;
                    }

                    /* an item without a target here is greyed */
                    if (item_find_target(ids[itemList]) == ITEM_TARGET_NONE)
                        pal = TEXT_GREYED;
                    if (gParty->bros[room->leader ^ 1].hp == 0)
                        gParty->bros[room->leader ^ 1].hp = savedHp;

                    /* an item that cannot be used in the field is greyed */
                    if ((gItemTable[ids[itemList]].flags & ITEM_IN_FIELD) == 0)
                        pal = TEXT_GREYED;
                }

                /* the number of each item on the right, the name on the left */
                if (itemList == BAG_ITEMS)
                {
                    if (redrawStep == 1)
                    {
                        draw_text_number(list, 18, 144, row * 11, gParty->items[ids[itemList]], pal, 1, NULL);
                    }

                    if (redrawStep == 2)
                    {
                        draw_text(list, 18, 32, row * 11, gItemTable[ids[itemList]].names[*lang][0], pal);
                    }
                }
                else if (itemList == BAG_KEY_ITEMS)
                {
                    if (redrawStep == 2)
                    {
                        draw_text(list, 18, 32, row * 11, gKeyItemTable[ids[itemList]].names[*lang][0], pal);
                    }
                }
                else if (itemList == BAG_BEANS)
                {
                    if (redrawStep == 1)
                    {
                        draw_text_number(list, 18, 144, row * 11, gParty->beans[ids[itemList]], pal, 1, NULL);
                    }

                    if (redrawStep == 2)
                    {
                        draw_text(list, 18, 32, row * 11, gBeanTable[ids[itemList]].names[*lang][0], pal);
                    }
                }

                /* the next item goes to the next row, and the list wraps around */
                idx++;
                if (idx >= itemCount[itemList])
                    idx = 0;
            }

            /* the list goes to VRAM once its rows are drawn */
            if (redrawStep == 2)
                dma_copy_or_queue(list, list - script->text->state->bufferOffset, 18 * 9 * TILE_SIZE_4BPP, 32,
                                  DMA_NEXT_VBLANK);
        }
        else if (redraw == PAUSE_REDRAW_FREE)
        {
            /* when the items page is left, its buffers are freed */
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);
            textHeap->release(description - script->text->state->bufferOffset);
            gMemFill(0, list, 18 * 9 * TILE_SIZE_4BPP);
            textHeap->release(list - script->text->state->bufferOffset);
            gMemFill(0, textMap, BG_MAP_SIZE);
        }
        else if (redraw == PAUSE_REDRAW_ALLOC)
        {
            description = textHeap->alloc(27 * 3 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);
            gMemFill(0, description - script->text->state->bufferOffset, 27 * 3 * TILE_SIZE_4BPP);
            fill_tile_rect(
                textMap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index(description - script->text->state->bufferOffset) | TILEMAP_PALETTE(14), 1);

            /* the list gets its own buffer too */
            list = textHeap->alloc(18 * 9 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, list, 18 * 9 * TILE_SIZE_4BPP);
            gMemFill(0, list - script->text->state->bufferOffset, 18 * 9 * TILE_SIZE_4BPP);
            fill_tile_rect(textMap, 0x30, 8, 0x12, 9,
                           vram_tile_index(list - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                           1);
        }

        /* The texts of a page are drawn in two frames. */
        if (redrawStep == 0 || redrawStep == 2)
        {
            redraw = PAUSE_REDRAW_NONE;
            redrawStep = 0;
        }
        else
        {
            redrawStep++;
        }

        break;
    }

    case PAUSE_SLIDE_GEAR:
    {
        /* the gear list and the effect texts are freed when the gear page is left */
        if (redraw == PAUSE_REDRAW_FREE)
        {
            gMemFill(0, list, 17 * 12 * TILE_SIZE_4BPP);
            textHeap->release(list - script->text->state->bufferOffset);
            fill_tile_rect(textMap, 0x58, 0, 0x11, 0xC, 0, 0);
            gMemFill(0, this->effects, 26 * 2 * TILE_SIZE_4BPP);
            textHeap->release(this->effects - script->text->state->bufferOffset);
            fill_tile_rect(textMap, 0x10, 0x78, 0x1A, 2, 0, 0);
        }
        else if (redraw == PAUSE_REDRAW_ALLOC)
        {
            /* the list's buffer, and another for the effect text, are taken from the heap */
            list = textHeap->alloc(17 * 12 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, list, 17 * 12 * TILE_SIZE_4BPP);
            gMemFill(0, list - script->text->state->bufferOffset, 17 * 12 * TILE_SIZE_4BPP);
            fill_tile_rect(textMap, 0x58, 0, 0x11, 0xC,
                           vram_tile_index(list - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                           1);

            this->effects = textHeap->alloc(26 * 2 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, this->effects, 26 * 2 * TILE_SIZE_4BPP);
            gMemFill(0, this->effects - script->text->state->bufferOffset, 26 * 2 * TILE_SIZE_4BPP);
            fill_tile_rect(
                textMap, 0x10, 0x78, 0x1A, 2,
                vram_tile_index(this->effects - script->text->state->bufferOffset) | TILEMAP_PALETTE(14), 1);
        }

        /* the texts are drawn in the next frames */
        redraw = PAUSE_REDRAW_TEXTS;
        redrawStep = 1;
        break;
    }

    case PAUSE_PAGE_GEAR:
    {
        /* the gear page: the worn gear, the other bro's gear and their texts */
        if (redraw == PAUSE_REDRAW_TEXTS)
        {
            u8 worn[3] = { gParty->bros[gearBro].gear[WORN_PANTS], gParty->bros[gearBro].gear[WORN_BADGE],
                           gParty->bros[gearBro].gear[WORN_ACCESSORY] };
            u8 wornOther[3] = { gParty->bros[gearBro ^ 1].gear[WORN_PANTS],
                                gParty->bros[gearBro ^ 1].gear[WORN_BADGE],
                                gParty->bros[gearBro ^ 1].gear[WORN_ACCESSORY] };
            u8 *counts[3] = { gParty->pantsCount, gParty->badgeCount, gParty->accessoryCount };

            /* the effects and names of the gear the bro wears */
            u8 effects[3] = { gPantsTable[gParty->bros[gearBro].gear[WORN_PANTS]].stat2,
                              gBadgeTable[gParty->bros[gearBro].gear[WORN_BADGE]].stat2,
                              gAccessoryTable[gParty->bros[gearBro].gear[WORN_ACCESSORY]].stat };
            u8 *names[3] = {
                gPantsTable[gParty->bros[gearBro].gear[WORN_PANTS]].names[gSys.lang][0],
                gBadgeTable[gParty->bros[gearBro].gear[WORN_BADGE]].names[gSys.lang][0],
                gAccessoryTable[gParty->bros[gearBro].gear[WORN_ACCESSORY]].names[gSys.lang][0]
            };
            u8 *descs[3] = {
                gPantsTable[gParty->bros[gearBro].gear[WORN_PANTS]].names[gSys.lang][1],
                gBadgeTable[gParty->bros[gearBro].gear[WORN_BADGE]].names[gSys.lang][1],
                gAccessoryTable[gParty->bros[gearBro].gear[WORN_ACCESSORY]].names[gSys.lang][1]
            };
            u8 *lists[3];

            /* the three gear lists, by kind */
            lists[0] = pants;
            lists[1] = badges;
            lists[2] = accessories;

            /* step 2: the description of the gear under the cursor, or of the worn gear */
            if (redrawStep == 2)
            {
                gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);

                if (gearList & GEAR_LIST_OPEN)
                {
                    if ((gearList & GEAR_INDEX_MASK) == GEAR_PANTS)
                    {
                        const GearRow *e = &gPantsTable[lists[gearList & GEAR_INDEX_MASK][gearCursor]];

                        if ((e->wearers >> gearBro) & 1)
                            draw_text(description, 27, 0, 6, e->names[gSys.lang][1], TEXT_NORMAL);
                    }
                    else if ((gearList & GEAR_INDEX_MASK) == GEAR_BADGES)
                    {
                        draw_text(
                            description, 27, 0, 6,
                            gBadgeTable[lists[gearList & GEAR_INDEX_MASK][gearCursor]].names[gSys.lang][1],
                            TEXT_NORMAL);
                    }
                    else if ((gearList & GEAR_INDEX_MASK) == GEAR_ACCESSORIES)
                    {
                        draw_text(description, 27, 0, 6,
                                  gAccessoryTable[lists[gearList & GEAR_INDEX_MASK][gearCursor]]
                                      .names[gSys.lang][1],
                                  TEXT_NORMAL);
                    }
                }
                else if ((worn[gearList] & 0x80) == 0)
                {
                    draw_text(description, 27, 0, 6, descs[gearList], TEXT_NORMAL);
                }

                dma_copy_or_queue(description, description - script->text->state->bufferOffset,
                                  27 * 3 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
            }

            /* step 1: the list's name and its gear, from the cursor's row on */
            if (redrawStep == 1)
            {
                gMemFill(0, list, 17 * 12 * TILE_SIZE_4BPP);

                if (gearList & GEAR_LIST_OPEN)
                {
                    s32 idx;
                    s32 row;
                    u8 *lang;

                    if (gearCursor + gearRow < gearCount[gearList & GEAR_INDEX_MASK])
                        idx = gearCursor + gearRow;
                    else
                        idx = gearRow - (gearCount[gearList & GEAR_INDEX_MASK] - gearCursor);

                    if ((worn[gearList & GEAR_INDEX_MASK] & 0x80) == 0)
                        draw_text(list, 17, 32, 7, names[gearList & GEAR_INDEX_MASK], TEXT_ON_BOX);

                    for (row = 0, lang = &gSys.lang; row < (gearCount[gearList & GEAR_INDEX_MASK] > 5
                                                                ? 6
                                                                : gearCount[gearList & GEAR_INDEX_MASK]);
                         row++)
                    {
                        u8 id;
                        s32 pal = TEXT_NORMAL;

                        if ((gearList & GEAR_INDEX_MASK) == GEAR_PANTS)
                            id = pants[idx];
                        else if ((gearList & GEAR_INDEX_MASK) == GEAR_BADGES)
                            id = badges[idx];
                        else if ((gearList & GEAR_INDEX_MASK) == GEAR_ACCESSORIES)
                            id = accessories[idx];

                        /* the gear of the bro who is away is greyed */
                        if (!room->together && room->leader != gearBro)
                            pal = TEXT_GREYED;

                        /* a gear that the other bro wears is greyed when there is only one of it */
                        if (counts[gearList & GEAR_INDEX_MASK][id] == 1 &&
                            wornOther[gearList & GEAR_INDEX_MASK] == id)
                            pal = TEXT_GREYED;

                        /* the pants show their count; a bro who cannot wear them gets them greyed */
                        if ((gearList & GEAR_INDEX_MASK) == GEAR_PANTS)
                        {
                            if (((gPantsTable[id].wearers >> gearBro) & 1) == 0)
                                pal = TEXT_GREYED;
                            draw_text_number(list, 17, 128, row * 11 + 24, gParty->pantsCount[id], pal, 1,
                                             NULL);
                            draw_text(list, 17, 24, row * 11 + 24, gPantsTable[id].names[*lang][0], pal);
                        }
                        else if ((gearList & GEAR_INDEX_MASK) == GEAR_BADGES)
                        {
                            draw_text_number(list, 17, 128, row * 11 + 24, gParty->badgeCount[id], pal, 1,
                                             NULL);
                            draw_text(list, 17, 24, row * 11 + 24, gBadgeTable[id].names[*lang][0], pal);
                        }
                        else if ((gearList & GEAR_INDEX_MASK) == GEAR_ACCESSORIES)
                        {
                            draw_text(list, 17, 24, row * 11 + 24, gAccessoryTable[id].names[*lang][0], pal);
                        }

                        /* the rows go up from the cursor's gear, and wrap around */
                        idx--;
                        if (idx < 0)
                            idx = gearCount[gearList & GEAR_INDEX_MASK] - 1;
                    }
                }
                else
                {
                    /* the names of the gear the bro wears, at their places */
                    if ((gParty->bros[gearBro].gear[WORN_PANTS] & 0x80) == 0)
                    {
                        draw_text(list, 17, 32,
                                  39 - test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES) * 16 -
                                      test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) * 8,
                                  gPantsTable[gParty->bros[gearBro].gear[WORN_PANTS]].names[gSys.lang][0],
                                  TEXT_ON_BOX);
                    }

                    if (test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES) &&
                        (gParty->bros[gearBro].gear[WORN_BADGE] & 0x80) == 0)
                    {
                        draw_text(list, 17, 32,
                                  55 - test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) * 16,
                                  gBadgeTable[gParty->bros[gearBro].gear[WORN_BADGE]].names[gSys.lang][0],
                                  TEXT_ON_BOX);
                    }

                    if (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) &&
                        (gParty->bros[gearBro].gear[WORN_ACCESSORY] & 0x80) == 0)
                    {
                        draw_text(
                            list, 17, 32, 63,
                            gAccessoryTable[gParty->bros[gearBro].gear[WORN_ACCESSORY]].names[gSys.lang][0],
                            TEXT_ON_BOX);
                    }
                }

                dma_copy_or_queue(list, list - script->text->state->bufferOffset, 17 * 12 * TILE_SIZE_4BPP,
                                  32, DMA_NEXT_VBLANK);
            }

            if (redrawStep == 2)
            {
                gMemFill(0, this->effects, 26 * 2 * TILE_SIZE_4BPP);

                if (gearList & GEAR_LIST_OPEN)
                {
                    /* the effect of the gear under the cursor, for this bro */
                    u8 effect = GEAR_STAT_NONE;

                    if ((gearList & GEAR_INDEX_MASK) == GEAR_PANTS)
                    {
                        if ((gPantsTable[lists[gearList & GEAR_INDEX_MASK][gearCursor]].wearers >> gearBro) &
                            1)
                        {
                            effect = gPantsTable[lists[gearList & GEAR_INDEX_MASK][gearCursor]].stat2;
                        }
                    }
                    else if ((gearList & GEAR_INDEX_MASK) == GEAR_BADGES)
                    {
                        effect = gBadgeTable[lists[gearList & GEAR_INDEX_MASK][gearCursor]].stat2;
                    }
                    else if ((gearList & GEAR_INDEX_MASK) == GEAR_ACCESSORIES)
                    {
                        effect = gAccessoryTable[lists[gearList & GEAR_INDEX_MASK][gearCursor]].stat;
                    }

                    /* an effect that has a text, and is not a raised stat, is written */
                    if (effect < GEAR_STAT_MAX_HP)
                    {
                        u8 x = gGearEffectTexts[effect].icon ? 128 : 107;

                        if (effect != effects[gearList & GEAR_INDEX_MASK])
                        {
                            draw_text(this->effects, 26, x, 2, gGearEffectTexts[effect].names[gSys.lang][0],
                                      TEXT_ON_BOX);
                        }
                    }
                }

                /* the effect of the gear the bro wears is written at its side */
                if (worn[gearList & GEAR_INDEX_MASK] != GEAR_NONE &&
                    effects[gearList & GEAR_INDEX_MASK] < GEAR_STAT_MAX_HP)
                {
                    u8 x = gGearEffectTexts[effects[gearList & GEAR_INDEX_MASK]].icon ? 24 : 3;

                    draw_text(this->effects, 26, x, 2,
                              gGearEffectTexts[effects[gearList & GEAR_INDEX_MASK]].names[gSys.lang][0],
                              TEXT_ON_BOX);
                }

                dma_copy_or_queue(this->effects, this->effects - script->text->state->bufferOffset,
                                  26 * 2 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
            }
        }
        else if (redraw == PAUSE_REDRAW_FREE)
        {
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);
            textHeap->release(description - script->text->state->bufferOffset);
            gMemFill(0, list, 17 * 12 * TILE_SIZE_4BPP);
            textHeap->release(list - script->text->state->bufferOffset);

            gMemFill(0, this->effects, 26 * 2 * TILE_SIZE_4BPP);
            textHeap->release(this->effects - script->text->state->bufferOffset);
            gMemFill(0, textMap, BG_MAP_SIZE);
        }
        else if (redraw == PAUSE_REDRAW_ALLOC)
        {
            description = textHeap->alloc(27 * 3 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);
            gMemFill(0, description - script->text->state->bufferOffset, 27 * 3 * TILE_SIZE_4BPP);
            fill_tile_rect(
                textMap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index(description - script->text->state->bufferOffset) | TILEMAP_PALETTE(14), 1);

            list = textHeap->alloc(17 * 12 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, list, 17 * 12 * TILE_SIZE_4BPP);
            gMemFill(0, list - script->text->state->bufferOffset, 17 * 12 * TILE_SIZE_4BPP);
            fill_tile_rect(textMap, 0x58, 0, 0x11, 0xC,
                           vram_tile_index(list - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                           1);

            this->effects = textHeap->alloc(26 * 2 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, this->effects, 26 * 2 * TILE_SIZE_4BPP);
            gMemFill(0, this->effects - script->text->state->bufferOffset, 26 * 2 * TILE_SIZE_4BPP);
            fill_tile_rect(
                textMap, 0x10, 0x78, 0x1A, 2,
                vram_tile_index(this->effects - script->text->state->bufferOffset) | TILEMAP_PALETTE(14), 1);
        }

        /* The texts of a page are drawn in two frames. */
        if (redrawStep == 0 || redrawStep == 2)
        {
            redraw = PAUSE_REDRAW_NONE;
            redrawStep = 0;
        }
        else
        {
            redrawStep++;
        }

        break;
    }

    case PAUSE_SLIDE_STATUS:
        /* the status page's text buffer is freed when it is left */
        if (redraw == PAUSE_REDRAW_FREE)
        {
            gMemFill(0, list, 15 * 6 * TILE_SIZE_4BPP);
            textHeap->release(list - script->text->state->bufferOffset);
            fill_tile_rect(textMap, 8, 0x58, 0xF, 6, 0, 0);
        }
        else if (redraw == PAUSE_REDRAW_ALLOC)
        {
            list = textHeap->alloc(15 * 6 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, list, 15 * 6 * TILE_SIZE_4BPP);
            gMemFill(0, list - script->text->state->bufferOffset, 15 * 6 * TILE_SIZE_4BPP);
            fill_tile_rect(textMap, 8, 0x58, 0xF, 6,
                           vram_tile_index(list - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                           1);
        }

        redraw = PAUSE_REDRAW_TEXTS;
        break;

    case PAUSE_PAGE_STATUS:
    {
        /* the status page: the names of the gear the bro wears */
        if (redraw == PAUSE_REDRAW_TEXTS)
        {
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);
            dma_copy_or_queue(description, description - script->text->state->bufferOffset,
                              27 * 3 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
            gMemFill(0, list, 15 * 6 * TILE_SIZE_4BPP);

            if (gParty->bros[statusBro].gear[WORN_PANTS] != GEAR_NONE)
            {
                draw_text(list, 15, 16,
                          18 - test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES) * 5 -
                              test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) * 6,
                          gPantsTable[gParty->bros[statusBro].gear[WORN_PANTS]].names[gSys.lang][0],
                          TEXT_ON_BOX);
            }

            if (gParty->bros[statusBro].gear[WORN_BADGE] != GEAR_NONE)
            {
                /* 6 pixels lower as long as there are no accessories */
                s32 up = test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) * 6 - 6;
                u16 y = 18 - up;

                draw_text(list, 15, 16, y,
                          gBadgeTable[gParty->bros[statusBro].gear[WORN_BADGE]].names[gSys.lang][0],
                          TEXT_ON_BOX);
            }

            /* the accessory name is at the bottom */
            if (gParty->bros[statusBro].gear[WORN_ACCESSORY] != GEAR_NONE)
            {
                draw_text(list, 15, 16, 29,
                          gAccessoryTable[gParty->bros[statusBro].gear[WORN_ACCESSORY]].names[gSys.lang][0],
                          TEXT_ON_BOX);
            }

            dma_copy_or_queue(list, list - script->text->state->bufferOffset, 15 * 6 * TILE_SIZE_4BPP, 32,
                              DMA_NEXT_VBLANK);
        }
        else if (redraw == PAUSE_REDRAW_FREE)
        {
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);
            textHeap->release(description - script->text->state->bufferOffset);
            gMemFill(0, list, 15 * 6 * TILE_SIZE_4BPP);
            textHeap->release(list - script->text->state->bufferOffset);
            gMemFill(0, textMap, BG_MAP_SIZE);
        }
        else if (redraw == PAUSE_REDRAW_ALLOC)
        {
            description = textHeap->alloc(27 * 3 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, description, 27 * 3 * TILE_SIZE_4BPP);
            gMemFill(0, description - script->text->state->bufferOffset, 27 * 3 * TILE_SIZE_4BPP);
            fill_tile_rect(
                textMap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index(description - script->text->state->bufferOffset) | TILEMAP_PALETTE(14), 1);

            list = textHeap->alloc(15 * 6 * TILE_SIZE_4BPP) + script->text->state->bufferOffset;
            gMemFill(0, list, 15 * 6 * TILE_SIZE_4BPP);
            gMemFill(0, list - script->text->state->bufferOffset, 15 * 6 * TILE_SIZE_4BPP);
            fill_tile_rect(textMap, 8, 0x58, 0xF, 6,
                           vram_tile_index(list - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                           1);
        }

        redraw = PAUSE_REDRAW_NONE;
        break;
    }
    }

    dma_copy_or_queue(textMap, BG_MAP(26), BG_MAP_SIZE, 32, DMA_AT_ONCE);
}

/* One frame of the wave that brings in the title of a page: the window over BG0 opens from below, the title
 * gets brighter, and after 16 frames BG0 falls away. It is declared with a result but returns none. */
u32 PauseMenu::title_wave_step()
{
    u8 wave[20] = { 104, 100, 96, 92, 92, 92, 90, 84, 80, 70, 60, 52, 36, 16 };
    s32 scroll_y = 224;
    u16 win0v = (wave[pageTitle->frame] << 8) | 0xA0;

    REG_BUF_WIN0V = win0v;

    if (pageTitle->frame % 5 == 0)
    {
        if (++blendHi > 8)
            blendHi = 8;
        REG_BUF_BLDALPHA = (blendHi << 8) | blendLo;
    }

    if (++waveTimer > 16)
    {
        scroll_y = (waveTimer - 16) * (waveTimer - 16) + 224;
        if (scroll_y > 96 && waveTimer > 26)
        {
            busy = PAGE_FADE_NONE;
            REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
            scroll_y = 0;
            REG_BUF_BLDCNT = 0;
            REG_BUF_BLDALPHA = 0;
        }
    }

    REG_BUF_BG0VOFS = scroll_y;
}

/* ==========================================================================
 * Moving sprites: tweens
 * ========================================================================== */

/* Starts moving a sprite to (x, y), or by (x, y), at a speed (0: its own) or, for TWEEN_IN_TIME, in
 * `speed` frames. */
void PauseMenu::tween_move_to(u8 index, u32 mode, u32 relative, s32 x, s32 y, s16 speed)
{
    /* positions are kept in 256ths of a pixel */
    x <<= 8;
    y <<= 8;

    /* a relative move adds the sprite's own position */
    if (relative == 1)
    {
        x += tweens[index].x;
        y += tweens[index].y;
    }

    /* the move starts here and ends at the target */
    tweens[index].startX = tweens[index].x;
    tweens[index].startY = tweens[index].y;
    tweens[index].endX = x;
    tweens[index].endY = y;

    /* the direction of the move: y goes up on the screen */
    s32 dx = tweens[index].endX - tweens[index].startX;
    s32 dy = tweens[index].startY - tweens[index].endY;
    s32 dxPixels = dx / ONE_PIXEL;
    s32 dyPixels = dy / ONE_PIXEL;

    /* for a long move, the angle is taken from whole pixels */
    if (dx < -16 * ONE_PIXEL || dx > 16 * ONE_PIXEL || dy < -16 * ONE_PIXEL || dy > 16 * ONE_PIXEL)
    {
        dx = dxPixels;
        dy = dyPixels;
    }

    s32 angle = arc_tan2(dy, dx);
    tweens[index].angle = angle / 256 + ((angle / (256 / 2)) & 1);

    if (mode == TWEEN_AT_SPEED)
    {
        /* at a speed: the speed is split into its parts on x and y */
        s16 moveSpeed;
        s32 vel;

        /* speed 0 means the sprite's own speed */
        if (speed == 0)
            moveSpeed = tweens[index].speed;
        else
            moveSpeed = speed;

        vel = moveSpeed;
        s32 part = gSineTable[tweens[index].angle] * vel / SINE_ONE +
                   ((gSineTable[tweens[index].angle] * vel / (SINE_ONE / 2)) & 1);
        tweens[index].velX = part;

        part = -(gCosineTable[tweens[index].angle] * vel / SINE_ONE +
                 ((gCosineTable[tweens[index].angle] * vel / (SINE_ONE / 2)) & 1));
        tweens[index].velY = part;
        tweens[index].stepX = tweens[index].velX;
        tweens[index].stepY = tweens[index].velY;
    }
    else
    {
        s32 vel;

        /* in time: the speed is the distance divided by the frames */
        tweens[index].duration = speed;
        speed = (gSqrt(dxPixels * dxPixels + dyPixels * dyPixels) << 8) / tweens[index].duration;
        vel = speed;
        tweens[index].stepX = (gSineTable[tweens[index].angle] * vel) / SINE_ONE;
        tweens[index].stepY = -((gCosineTable[tweens[index].angle] * vel) / SINE_ONE);
    }

    tweens[index].frame = 0;
    tweens[index].mode = mode;
}

/* Moves a sprite for a frame. Returns 1 when it has just got to its end, 0 on the way and TWEEN_STANDS
 * when it does not move. */
u8 PauseMenu::tween_step(u8 index)
{
    /* a tween runs only while its sprite is shown and it has a move */
    if (tweens[index].shown && tweens[index].mode != TWEEN_IDLE)
    {
        tweens[index].frame++;

        if (tweens[index].mode == TWEEN_IN_TIME)
        {
            /* in time: the position follows from the frame, on the line to the end */
            tweens[index].x =
                tweens[index].startX + DIV((tweens[index].endX - tweens[index].startX) * tweens[index].frame,
                                           tweens[index].duration);
            tweens[index].y =
                tweens[index].startY + DIV((tweens[index].endY - tweens[index].startY) * tweens[index].frame,
                                           tweens[index].duration);
            tweens[index].sprite->x = tweens[index].x / ONE_PIXEL;
            tweens[index].sprite->y = tweens[index].y / ONE_PIXEL;

            /* the move has arrived: the tween is idle */
            if (tweens[index].frame >= tweens[index].duration)
            {
                tweens[index].duration = 0;
                tweens[index].stepX = 0;
                tweens[index].stepY = 0;
                tweens[index].mode = TWEEN_IDLE;
                return 1;
            }
        }
        else
        {
            /* at speed: the sprite moves by its speed */
            tweens[index].x += tweens[index].velX;
            tweens[index].y += tweens[index].velY;
            tweens[index].sprite->x = tweens[index].x / ONE_PIXEL;
            tweens[index].sprite->y = tweens[index].y / ONE_PIXEL;
            u8 done = 0;

            /* x has reached its end: it is set there */
            if ((tweens[index].endX >= tweens[index].startX &&
                 tweens[index].endX - ONE_PIXEL <= tweens[index].x) ||
                (tweens[index].endX <= tweens[index].startX &&
                 tweens[index].endX + ONE_PIXEL >= tweens[index].x))
            {
                tweens[index].x = tweens[index].endX;
                tweens[index].sprite->x = tweens[index].x / ONE_PIXEL;
                done = 1;
            }

            /* the same check for y */
            if ((tweens[index].endY >= tweens[index].startY &&
                 tweens[index].endY - ONE_PIXEL <= tweens[index].y) ||
                (tweens[index].endY <= tweens[index].startY &&
                 tweens[index].endY + ONE_PIXEL >= tweens[index].y))
            {
                tweens[index].y = tweens[index].endY;
                tweens[index].sprite->y = tweens[index].y / ONE_PIXEL;
                done |= 2;
            }

            /* both x and y arrived: the move is over */
            if (done == 3)
            {
                tweens[index].duration = 0;
                tweens[index].stepX = 0;
                tweens[index].stepY = 0;
                tweens[index].mode = TWEEN_IDLE;
                return 1;
            }
        }
    }

    /* a sprite without a move reports that it stands */
    return tweens[index].mode == TWEEN_IDLE ? TWEEN_STANDS : 0;
}

/* Unused. Keeps the state of all the sprites that have a height. */
void PauseMenu::tween_save_sprite_state()
{
    for (s32 i = 0; i < PAUSE_TWEENS; i++)
    {
        if (tweens[i].height != 0)
        {
            tweens[i].savedX = tweens[i].sprite->x;
            tweens[i].savedY = tweens[i].sprite->y;
            tweens[i].savedSpriteId = tweens[i].sprite->spriteId | ((tweens[i].sprite->bank + 1) << 12);
            tweens[i].savedSpeed = tweens[i].speed;
            tweens[i].savedAnim = tweens[i].sprite->animCount;

            tweens[i].savedFrame = tweens[i].sprite->frameCount;
            tweens[i].savedHeight = tweens[i].height;
            tweens[i].savedAnimSpeed = tweens[i].sprite->animSpeed;
            tweens[i].savedShown = tweens[i].shown;

            tweens[i].savedHold = tweens[i].sprite->hold;
            tweens[i].savedFlipX = tweens[i].sprite->flipX;
            tweens[i].savedPrio0 = tweens[i].sprite->prio0;
            tweens[i].savedPrio1 = tweens[i].sprite->prio1;
            tweens[i].savedPrio2 = tweens[i].sprite->prio2;
            tweens[i].savedPrio3 = tweens[i].sprite->prio3;
            tweens[i].savedDepth = tweens[i].sprite->depth;
        }
    }
}

/* ==========================================================================
 * Drawing the menu each frame
 * ========================================================================== */

/* Draws the pause menu: what slides in or out, the sprites, then the numbers and icons of the page. */
void PauseMenuView::run()
{
    u16 langTiles[5] = { 33011, 33078, 33079, 33080, 33081 };
    PauseMenu *menu = (PauseMenu *)parent;
    u16 *oam = gSys.oamCur;

    /* nothing is drawn until the sprites are made */
    if (menu->state <= PAUSE_MAKE_SPRITES)
        return;
    if (menu->transActive != 0)
        menu->transition_step();
    if (menu->redraw != 0)
        menu->texts_redraw();

    /* the sprites are moved, unless the hold flag is set */
    if (!gSys.oamHold)
    {
        /* while a page slides in, the cursor and the bros are hidden, and the title follows */
        if (menu->layers->state == SLIDE_TO_PAGE)
        {
            if (!menu->cursor->hidden)
                sprite_turn_off(menu->cursor);
            for (s32 num = 0; num < 2; num++)
                sprite_turn_off(menu->bros[num]);

            menu->title->y -= menu->slideStep;
            if (menu->slideMin > menu->title->y)
                menu->title->y = menu->slideMin;
        }
        else if (menu->layers->state == SLIDE_TO_OVERVIEW)
        {
            sprite_turn_off(menu->cursor);
            for (s32 num = 0; num < 2; num++)
                sprite_turn_off(menu->bros[num]);

            menu->title->y += menu->slideStep;
            if (menu->slideMax < menu->title->y)
                menu->title->y = menu->slideMax;
        }

        /* during a slide, the cursor and the bros go to the page's places */
        if (menu->transActive != 0)
        {
            switch (menu->page)
            {
            case PAUSE_PAGE_ITEMS:
                /* on the items page: the cursor on its row, and the two bros below */
                menu->cursor->x = 78;
                menu->cursor->y = menu->itemRow[menu->itemList] * 11 + 12;
                if (menu->itemCount[menu->itemList] != 0)
                    sprite_turn_on(menu->cursor);

                menu->bros[PARTY_MARIO]->x = 132;
                menu->bros[PARTY_LUIGI]->x = 20;
                menu->bros[PARTY_MARIO]->y = 124;
                menu->bros[PARTY_LUIGI]->y = 124;

                for (s32 num = 0; num < 2; num++)
                    sprite_turn_on(menu->bros[num]);

                break;

            case PAUSE_PAGE_GEAR:
                /* on the gear page: the bro is shown, with the cursor at the list */
                sprite_set_anim(menu->bro, menu->gearBro + 1, 0, NULL, 0);
                sprite_turn_on(menu->bro);
                menu->cursor->x = 104;
                menu->cursor->y =
                    44 - (test_flag(gGameVars->roomFlags, NULL, FLAG_BADGES) << 4) -
                    (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) << 3) +
                    menu->gearList * (0x20 - (test_flag(gGameVars->roomFlags, NULL, FLAG_ACCESSORIES) << 3));
                sprite_turn_on(menu->cursor);
                break;

            case PAUSE_PAGE_STATUS:
                sprite_set_anim(menu->bro, menu->statusBro + 1, 0, NULL, 0);
                sprite_turn_on(menu->bro);
                break;

            case PAUSE_PAGE_MAP:
                for (s32 i = 0; i < 2; i++)
                {
                    if (menu->marks[i] != NULL)
                        sprite_turn_on(menu->marks[i]);
                }

                if (menu->mark != NULL)
                    sprite_turn_on(menu->mark);

                for (s32 j = 0; j < 4; j++)
                {
                    if (menu->starPieces[j] != NULL)
                        sprite_turn_on(menu->starPieces[j]);
                }

                for (s32 k = 0; k < 7; k++)
                {
                    if (menu->neonEggs[k] != NULL)
                        sprite_turn_on(menu->neonEggs[k]);
                }

                if (menu->mapNames != NO_MAP)
                {
                    sprite_change(menu->cursor, 7, langTiles[gSys.lang], 1, -1, -1, -1, -1);
                    sprite_set_anim(menu->cursor, menu->mapNames, -1, NULL, 0);
                    sprite_turn_on(menu->cursor);
                    menu->cursor->x = 218;
                    menu->cursor->y = 10;
                }

                break;

            case PAUSE_PAGE_OVERVIEW:
                if (menu->cursor->spriteId == (langTiles[gSys.lang] & 0xFFF) && menu->mapNames != NO_MAP)
                {
                    sprite_change(menu->cursor, 5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);
                }

                /* the cursor and the bros go back to the overview's places */
                sprite_set_anim(menu->cursor, 0, -1, NULL, 0);
                menu->cursor->x = 24;
                menu->cursor->y = 70 - menu->rowCount * 8 + menu->row * 24;
                sprite_turn_on(menu->cursor);
                menu->cursor->hold = 0;
                menu->cursor->endMode = ANIM_LOOP;

                menu->bros[PARTY_MARIO]->x = 204;
                menu->bros[PARTY_LUIGI]->x = 108;
                menu->bros[PARTY_MARIO]->y = 80;
                menu->bros[PARTY_LUIGI]->y = 80;

                for (s32 num = 0; num < 2; num++)
                    sprite_turn_on(menu->bros[num]);

                menu->title->hold = 0;
                break;
            }
        }

        /* the bros' levels are drawn on the overview, while the title is not waving */
        if (menu->page == PAUSE_PAGE_OVERVIEW && !(menu->layers->state % 2) && menu->waveFlag == 0)
            oam = menu->draw_bro_levels(oam);
        if (menu->page == PAUSE_PAGE_ITEMS && !(menu->layers->state % 2))
            oam = menu->items_draw_labels(oam);
        if (menu->page == PAUSE_PAGE_MAP && !(menu->layers->state % 2))
            oam = menu->map_draw_labels(oam);

        if (menu->mode != PAUSE_MODE_PLAYER)
        {
            /* the tweens show or hide their sprites */
            for (s32 j = 0; j < 12; j++)
            {
                if (menu->tweens[j].sprite != NULL)
                {
                    if (menu->tweens[j].shown)
                        sprite_turn_on(menu->tweens[j].sprite);
                    else
                        sprite_turn_off(menu->tweens[j].sprite);
                }
            }
        }

        /* the sprites take their next frame and are drawn */
        sprites_step_anims();
        sprites_draw();
        gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
        oam = gWriteOamNodes(gObjLists.oamNodes, oam);

        /* the numbers and icons of the page are drawn between the slides */
        if (!(menu->layers->state % 2))
        {
            switch (menu->page)
            {
            case PAUSE_PAGE_OVERVIEW:
                oam = menu->overview_draw(oam);
                break;
            case PAUSE_PAGE_ITEMS:
                oam = menu->items_draw(oam);
                break;
            case PAUSE_PAGE_GEAR:
                oam = menu->gear_draw(oam);
                break;
            case PAUSE_PAGE_STATUS:
                oam = menu->status_draw(oam);
                break;
            }
        }

        gSys.oamCur = oam;
    }

    /* the title wave goes on while it is on */
    if (menu->waveFlag != 0)
        menu->title_wave_step();
}

void PauseMenu::fade_in()
{
    gSys.palMask = -1;
    fader->fade_start(PALETTE_FADE_IN, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    REG_BUF_DISPCNT = dispcnt;
    busy = PAGE_FADE_RUNS;
}

void PauseMenu::fade_out()
{
    fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    busy = PAGE_FADE_RUNS;
}

/* Returns 1 as long as the palettes fade. */
bool PauseMenu::fade_busy()
{
    bool busy;

    if (fader->fade_state() != PALETTE_FADE_NONE)
    {
        busy = true;
    }
    else
    {
        this->busy = PAGE_FADE_NONE;
        busy = false;
    }

    return busy;
}

void PauseMenu::tween_create_sprite(u8 index, s32 spriteId)
{
    tweens[index].sprite = sprite_new((spriteId >> 12) - 1, spriteId, 1, -1, -1, -1, -1);
}

bool unpack_queue_empty(void)
{
    if (gUnpackQueueCount == 0)
        return true;

    return false;
}

/* Gives a sprite of the scripts another picture; creates it if it doesn't exist yet. */
void PauseMenu::tween_set_sprite(u8 index, s32 spriteId)
{
    TweenEntry *entry = &tweens[index];

    if (entry->sprite == NULL)
    {
        entry->sprite = sprite_new((spriteId >> 12) - 1, spriteId, 1, -1, -1, -1, -1);
        sprite_set_anim(entry->sprite, 0, -1, NULL, 0);
    }
    else
    {
        sprite_change(entry->sprite, (spriteId >> 12) - 1, spriteId, 1, -1, -1, -1, -1);
    }
}

void PauseMenu::tween_set_anim(u8 index, u32 anim, s32 frame)
{
    sprite_set_anim(tweens[index].sprite, anim, frame, NULL, 0);
}

u8 PauseMenu::return_0()
{
    return 0;
}

void PauseMenu::cursor_show()
{
    sprite_turn_on(cursor);
}

void PauseMenu::cursor_hide()
{
    sprite_turn_off(cursor);
}

/* The tile number of a VRAM address, counted from the tiles of BG0 (as vram_tile_index) */
u32 PauseMenu::vram_addr_to_tile_num(u32 addr)
{
    return ((addr - ((REG_BUF_BG0CNT & BGCNT_CHARBASE_MASK) << 12)) << 17) >> 22;
}

/* Fills w x h tiles of a tilemap that is 32 tiles wide, from the pixel (x, y) on: with mode 0 empty,
 * otherwise with the tiles from start on. */
void PauseMenu::tilemap_fill_block(u16 *map, s32 x, s32 y, s32 w, s32 h, u16 start, u8 mode)
{
    x >>= 3;
    y >>= 3;
    w += x;

    h += y;
    for (u16 i = y; i < h; i++)
    {
        for (u16 j = x; j < w; j++)
        {
            if (mode == 0)
                *(map + i * 32 + j) = mode;
            else
                *(map + i * 32 + j) = start++;
        }
    }
}
