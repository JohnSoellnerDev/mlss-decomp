/* The Game Over screen: the picture, trying the battle again, and back to the title. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/room.h"
#include "field/room_change.h"
#include "field/room_update.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/file_select.h"
#include "menu/game_over_screen.h"
#include "menu/logos.h"
#include "menu/menu_draw.h"
#include "menu/menu_sprites.h"
#include "minigame/tile_ring.h"
#include "struct/bro_sprite.h"
#include "struct/bro_voice.h"
#include "struct/game_over.h"
#include "struct/game_vars.h"
#include "struct/io_shadow.h"
#include "struct/menu_sound.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/save_file.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_printer.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/save_slots.h"
#include "system/session.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"
#include "text/text_printer.h"

u8 gGameOverTextEnEs[] = {
#include "data/menu/game_over_screen/gGameOverTextEnEs.inc"
};

u8 gGameOverObjPalette[] = {
#include "data/menu/game_over_screen/gGameOverObjPalette.inc"
};

u8 gGameOverObjPaletteGbPlayer[] = {
#include "data/menu/game_over_screen/gGameOverObjPaletteGbPlayer.inc"
};

/* x and y of GameOver.signs */
s16 gGameOverSignPositions[][2] = {
#include "data/menu/game_over_screen/gGameOverSignPositions.inc"
};

extern u8 *const gTextLastSave[]; /* "Continue from last saved area" */

/* The two rows of the map in which the name of the chosen place is shown */
#define PLACE_NAME_MAP (BG_MAP(24) + BG_MAP_SIZE / 2)

/* Makes obj the task that draws the Game Over screen. */
GameOverDrawTask::GameOverDrawTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* Starts the Game Over screen over a room; style selects where one can go on (gGameOverChoices). */
GameOver::GameOver(u8 prio, const char *tag, u8 style) : Task(prio, tag)
{
    s32 size;

    /* the screen is black and off while it is built */
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = FADE_FRAMES;
    REG_BUF_DISPCNT = 0;
    frame_update();

    /* without a saved game, the first row is left out */
    GameOverChoice *choice = gGameOverChoices[style];
    gSys.tickOn = 0;
    hasSave = save_slot_in_use();
    save = hasSave ? &gSaveFile->slots[gSaveSlotCtl.bits.slot].data : NULL;
    this->style = style;

    firstChoice = !hasSave;
    lastChoice = 1;
    while (!choice[lastChoice - 1].exit.last)
        lastChoice++;

    /* the cursor starts on the first row; the pictures of the party are for that row */
    cursor = firstChoice;
    timer = FADE_FRAMES;
    showsParty = hasSave ^ 1;
    drawTask = new (0, "GODR", 0) GameOverDrawTask(8, "GODR");
    drawTask->parent = this;

    /* the background: its tiles and its map */
    void *unpacked = new (1, "DSTW", 0) u8[2 * BG_CHAR_SIZE];
    u16 slots = 0;
    const void *src = menu_gfx_get(MENU_GFX_SAVE_BG, NULL);
    gRamDecompressRoutine(src, unpacked);

    CpuFastCopy(unpacked, BG_TILES(1, 0), read_packed_length(src));
    src = menu_gfx_get(MENU_GFX_GAME_OVER_MAP, NULL);
    gRamDecompressRoutine(src, unpacked);
    CpuFastCopy(unpacked, BG_MAP(25), read_packed_length(src));

    /* the palettes, and the tiles of the sprites */
    src = menu_gfx_get(gSys.gbPlayer == 0 ? MENU_GFX_SAVE_PALETTES : MENU_GFX_SAVE_PALETTES_GBPLAYER, &size);
    CpuFastCopy(src, BG_PALETTE(0), size);
    gSys.bgPalDirty = ALL_PALETTES;
    gRamDecompressRoutine(gGameOverTextEnEs, unpacked);
    CpuFastCopy(unpacked, OBJ_TILES(0), read_packed_length(gGameOverTextEnEs));

    src = menu_gfx_get(MENU_GFX_SAVE_SPRITES, NULL);
    gRamDecompressRoutine(src, unpacked);
    label_tiles_unpack(unpacked);
    CpuFastCopy(unpacked, OBJ_TILES(32), read_packed_length(src));
    gUnpackTask = NULL;

    delete[] unpacked;
    sprites_init(512 * TILE_SIZE_4BPP, 0, 0, 0);
    obj_palettes_load(5, PALETTES_SAVE_MENU, 0, 0, 0, &slots, -1);
    obj_palettes_load(5, PALETTES_MENU_BROS, 0, 0, 0, &slots, -1);

    /* the cursor */
    cursorSprite = sprite_new(5, SPRITE_SAVE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(cursorSprite, 0, -1, NULL, 0);
    sprite_turn_on(cursorSprite);
    cursorSprite->x = 32;
    cursorSprite->y = cursor * 28 + 49;

    /* the bros as they stood when the game was saved (0, 1), and as they stand now (2, 3) */
    for (s32 i = hasSave ? 0 : 2; i < 4; i++)
    {
        u32 id;
        Party *party = i < 2 ? &save->party : gParty;
        u32 hide = 0;

        /* a bro who was not there is shown as missing */
        if (i < 2)
        {
            if (!save->room.together && !save->room.switching && save->room.leader != i)
            {
                hide = 1;
            }
        }
        else
        {
            Room *room = (Room *)parent;

            if (!room->together && !room->switching && room->leader != (i & 1))
                hide = 1;
        }

        /* his sprite, or Mario and Luigi as they stand if he has none yet */
        if (!hide)
        {
            id = party->sprites[i & 1].spriteId;
            if (id == 0)
                id = (i & 1) == 0 ? BRO_SPRITE_MARIO : BRO_SPRITE_LUIGI;
        }
        else
        {
            id = SPRITE_MISSING_BRO;
        }

        /* he stands still in the picture that he had */
        broSprites[i] = sprite_new(0, id, 1, -1, -1, -1, -1);
        sprite_set_anim(broSprites[i], !hide ? party->sprites[i & 1].anim : (i & 1), -1, NULL, 0);
        sprite_set_anim(broSprites[i], broSprites[i]->anim, !hide ? party->sprites[i & 1].frame : 0, NULL, 0);
        broSprites[i]->flipX = party->sprites[i & 1].flipped;
        broSprites[i]->flipY = party->sprites[i & 1].upsideDown;
        broSprites[i]->x = (i & 1) ? 148 : 188;
        broSprites[i]->y = 104;

        broSprites[i]->hold = 1;
        broSprites[i]->prio0 = broSprites[i]->prio1 = broSprites[i]->prio2 = broSprites[i]->prio3 = 3;
        otherFaces[i] = party->sprites[i & 1].otherFace;
    }

    /* only the two of the chosen row can be seen */
    sprite_turn_on(broSprites[showsParty * 2]);
    sprite_turn_on(broSprites[showsParty * 2 + 1]);

    /* the four signs */
    for (s32 j = 0; j < 4; j++)
    {
        signs[j] = sprite_new(5, SPRITE_SAVE_MENU, 1, -1, -1, -1, -1);
        sprite_set_anim(signs[j], j + 3, -1, NULL, 0);
        sprite_turn_on(signs[j]);
        signs[j]->x = gGameOverSignPositions[j][0];
        signs[j]->y = gGameOverSignPositions[j][1];
        signs[j]->hold = 1;
    }

    /* the texts are drawn into a canvas of 16 by 16 tiles */
    textDriver = new (0, "BBWF", 1) u8[glyph_routines_end - glyph_routines];
    text_printer_init(textDriver, gFonts);
    printer = new (0, "BBWI", 1) TextPrinter;
    canvasBuf = new (1, "BBWW", 1) u8[256 * TILE_SIZE_4BPP + 31];
    canvas = (void *)(((u32)canvasBuf + 31) & ~31);
    text_printer_setup(printer, canvas, 16, 32, 0, 0, 1, 2, 5, 0);

    /* the row of the saved game */
    if (hasSave)
    {
        text_set_string(printer, 0, 43, gTextLastSave[gSys.lang] + 2);

        /* the codes that place a text are skipped, as the rows have places of their own */
        do
        {
            if (printer->text[0] == TEXT_COMMAND && printer->text[1] == TEXT_CODE_PLACE &&
                printer->text[2] == 1)
            {
                printer->text += 3;
            }
        } while (text_print_char(printer) != 0);
    }

    /* the rows of the places where one can go on */
    u8 textId = 69;
    choice = gGameOverChoices[style];

    while (1)
    {
        text_set_string(printer, 0, textId, choice->text[gSys.lang] + 2);

        do
        {
            if (printer->text[0] == TEXT_COMMAND && printer->text[1] == TEXT_CODE_PLACE &&
                printer->text[2] == 1)
            {
                printer->text += 3;
            }
        } while (text_print_char(printer) != 0);

        if (choice->exit.last)
            break;

        choice++;
        textId += 26;
    }

    /* the canvas goes to the screen; then it takes the names of the places */
    CpuFastCopy(canvas, BG_TILES(0, 0), 256 * TILE_SIZE_4BPP);
    gMemFill(0, canvas, 192 * TILE_SIZE_4BPP);
    text_printer_setup(printer, canvas, 32, 32, 0, 0, 1, 2, 11, 3);

    /* where the game was saved */
    if (hasSave)
    {
        SaveRoom *room = &save->room;
        void *text = room_area_name(room->bros[room->leader].room);

        text_set_string(printer, 0, 0, text);

        do
        {
            if (printer->text[0] == TEXT_COMMAND)
            {
                if (printer->text[1] == 0)
                    printer->text += 2;
                else if (printer->text[1] == TEXT_CODE_PLACE && printer->text[2] == 1)
                    printer->text += 3;
            }
        } while (text_print_char(printer) != 0);
    }

    /* the places of the other rows */
    for (s32 k = 0; k < lastChoice; k++)
    {
        void *text = room_area_name(gGameOverChoices[this->style][k].exit.room);

        text_set_string(printer, 0, (k + 1) * 16, text);

        do
        {
            if (printer->text[0] == TEXT_COMMAND)
            {
                if (printer->text[1] == 0)
                    printer->text += 2;
                else if (printer->text[1] == TEXT_CODE_PLACE && printer->text[2] == 1)
                    printer->text += 3;
            }
        } while (text_print_char(printer) != 0);
    }

    /* the map for the rows: 16 by 16 tiles in order */
    CpuFastCopy(canvas, BG_TILES(0, 256), 192 * TILE_SIZE_4BPP);
    u16 *map = canvasBuf;
    u16 tile = TILEMAP_PALETTE(14);
    gMemFill(0, map, BG_MAP_SIZE / 2);

    s32 row = 0;
    do
    {
        s32 nextRow = row + 1;

        for (s32 col = 0; col < 16; col++)
            *map++ = tile++;

        map += 16;
        row = nextRow;
    } while (row < 16);

    /* the map for the names: only the one of the chosen row is copied */
    CpuFastCopy(canvasBuf, BG_MAP(24), BG_MAP_SIZE / 2);
    map = canvasBuf;
    tile = TILEMAP_PALETTE(14) | 256;
    gMemFill(0, map, 6 * 32 * 2);

    for (row = 0; row < 6; row++)
    {
        for (s32 x = 0; x < 32; x++)
            *map++ = tile++;
    }

    CpuFastCopy(canvasBuf + cursor * 128, PLACE_NAME_MAP, 2 * 32 * 2);

    /* the palettes, with black behind everything */
    gUnpackTask = unpack_queue_run;
    CpuFastCopy(gSys.gbPlayer == 0 ? gGameOverObjPalette : gGameOverObjPaletteGbPlayer, OBJ_PALETTE(12),
                PALETTE_SIZE);
    gSys.objPalDirty = ALL_PALETTES;

    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty |= 1;

    /* the screen goes on, still dark, and the music starts */
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = FADE_FRAMES;
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(25);
    REG_BUF_BG2VOFS = REG_BUF_BG2HOFS = 0;
    REG_BUF_BG3VOFS = REG_BUF_BG3HOFS = 0;
    music_play(1, SONG_FILE_SELECT, -1);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
}

/* ==========================================================================
 * Game Over: the choice, the fades and leaving
 * ========================================================================== */

/* Destructor of the Game Over screen (flags & 1: frees it too) */
GameOver::~GameOver()
{
    delete drawTask;
    if (canvasBuf != 0)
        delete[] canvasBuf;
    if (textDriver != 0)
        delete[] textDriver;

    delete printer;
    sprites_free();
}

/* Runs the Game Over screen: the cursor, and after a fade out the save or the room that was chosen. */
void GameOver::run()
{
    switch (state)
    {
    case GAME_OVER_START:
        state = GAME_OVER_FADE_IN;
        break;

    /* the screen fades in from black, one step a frame */
    case GAME_OVER_FADE_IN:
    {
        s32 timer = this->timer - 1;

        this->timer = timer;
        gBgRequestPtr->evy = timer;

        if (gBgRequestPtr->evy == 0)
        {
            /* the fade is over: the choices come up */
            this->timer = 60;
            state++;
        }

        break;
    }

    /* the choices: A confirms, the D-pad moves the cursor */
    case GAME_OVER_CHOOSE:
        if (gSys.keys[0].pressed & A_BUTTON)
        {
            this->timer = FADE_FRAMES;
            music_set_volume(1, 0, 32);
            play_sound(SE_MARIO_CONFIRMS, -1);

            /* the first choice loads the save, the others go on */
            state = cursor == 0 ? GAME_OVER_LOAD_SAVE : GAME_OVER_GO_ON;
        }
        else
        {
            s32 prev = cursor;

            /* up and down move the cursor, and it wraps around */
            if (gSys.keys[0].fired & DPAD_UP)
            {
                if (--cursor < firstChoice)
                    cursor = lastChoice;

                play_sound(SE_MENU_MOVE, -1);
            }
            else if (gSys.keys[0].fired & DPAD_DOWN)
            {
                if (++cursor > lastChoice)
                    cursor = firstChoice;

                play_sound(SE_MENU_MOVE, -1);
            }

            /* the bros shown change with the cursor: the party for the other choices, the save's bros for
             * the first */
            u32 old = showsParty != 0;
            showsParty = cursor != 0;
            if (showsParty != old)
            {
                sprite_turn_on(broSprites[showsParty * 2]);
                sprite_turn_on(broSprites[showsParty * 2 + 1]);
                sprite_turn_off(broSprites[old * 2]);
                sprite_turn_off(broSprites[old * 2 + 1]);
            }

            /* the place name for the new choice is copied to video memory */
            if (prev != cursor)
            {
                dma_copy_or_queue(canvasBuf + cursor * 128, PLACE_NAME_MAP, 2 * 32 * 2, 32, DMA_NEXT_VBLANK);
            }

            /* the cursor sprite moves to its line */
            cursorSprite->y = cursor * 26 + 49;
        }

        break;

    /* the save is loaded: when the fade is done the game starts from it */
    case GAME_OVER_LOAD_SAVE:
    {
        s32 timer = this->timer - 1;

        this->timer = timer;

        if (this->timer == 0)
        {
            /* the music stops, and the screen and its room are freed */
            music_stop(1);
            delete this;
            delete (Room *)parent;
            party_free();
            gBgRequestPtr->effect = 0;

            /* the save slot is set, and the game variables are cleared before the save is loaded */
            gSaveSlotCtl.bits.fromSave = 1;
            gMemFill(0, gGameVars, sizeof(GameVars));
            save_slot_load_vars();

            party_load();
            start_play_time(gSaveFile->slots[gSaveSlotCtl.bits.slot].data.playTime);
            field_start(1);
            return;
        }

        /* the screen goes dark step by step */
        gBgRequestPtr->evy = FADE_FRAMES - timer;
        break;
    }

    case GAME_OVER_GO_ON:
    {
        s32 timer = this->timer - 1;

        this->timer = timer;

        /* when the fade is done, the room goes on at the exit of the choice */
        if (this->timer == 0)
        {
            GameOverChoice *rec = &gGameOverChoices[style][cursor - 1];
            Room *owner = (Room *)parent;

            music_stop(1);
            delete this;

            owner->resume();
            owner->exit = &rec->exit;
            owner->fadeColour = 0;
            owner->startsBattle = 0;
            owner->tornDown = 0;

            /* the room's backup comes back, if it was taken */
            if (owner->backup->taken)
                owner->restore_backup();

            /* the bros join again if they were apart */
            if (!owner->together && owner->joinsOnLeave)
                owner->bros_join(1);

            owner->bros_set_pair_move(PAIR_MOVE_NONE, 0);
            owner->take_exit();
            owner->afterGameOver = 1;
            gSys.tickOn = 1;

            /* Mario and Luigi come back with full HP and BP */
            gParty->bros[PARTY_MARIO].hp = gParty->bros[PARTY_MARIO].maxHp;
            gParty->bros[PARTY_MARIO].bp = gParty->bros[PARTY_MARIO].maxBp;
            gParty->bros[PARTY_LUIGI].hp = gParty->bros[PARTY_LUIGI].maxHp;
            gParty->bros[PARTY_LUIGI].bp = gParty->bros[PARTY_LUIGI].maxBp;
            return;
        }

        gBgRequestPtr->evy = FADE_FRAMES - timer;
        break;
    }
    }

    sprites_step_anims();
}

/* ==========================================================================
 * Drawing the Game Over screen
 * ========================================================================== */

/* Draws the Game Over screen's sprites, and the bros' levels, the time, the coins and the bros' faces of the
 * save or of the party, whichever the cursor is on. */
void GameOverDrawTask::run()
{
    GameOver *screen = (GameOver *)parent;
    u16 *oam = gSys.oamCur;
    u32 playTime;
    Party *party;

    /* the sprites at the top of the screen */
    oam[0] = OAM_WIDE;
    oam[1] = 128 | OAM_SIZE(2);

    /* the palette index differs in Spanish */
    if (gSys.lang == LANG_SPANISH)
        oam[2] = OAM_PALETTE(12) | 0x10;
    else
        oam[2] = OAM_PALETTE(12);

    oam += 4;
    oam[0] = OAM_WIDE;
    oam[1] = 160 | OAM_SIZE(2);

    if (gSys.lang == LANG_SPANISH)
        oam[2] = OAM_PALETTE(12) | 0x18;
    else
        oam[2] = OAM_PALETTE(12) | 8;

    oam += 4;

    /* the save's party is shown on the first choice, the current party otherwise */
    if (!screen->showsParty)
        party = &screen->save->party;
    else
        party = gParty;

    if (!screen->showsParty)
        playTime = screen->save->playTime;
    else
        playTime = gSys.playTime;

    u8 *otherFaces = screen->otherFaces;

    /* the faces of the party are the second pair */
    if (screen->showsParty)
        otherFaces = &screen->otherFaces[2];

    /* the levels of Mario and Luigi */
    oam = draw_file_levels(oam, party->bros[PARTY_MARIO].level, party->bros[PARTY_LUIGI].level, 0);

    /* the play time, split into its parts for the clock */
    u32 seconds = DIV(playTime, 60 * 60);
    oam = draw_coins_and_time(oam, DIV(seconds, 60), MOD(seconds, 60), party->coins);
    sprites_draw();

    /* the sprites are sorted, then written to the OAM */
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);

    /* the faces of the bros come last */
    oam = draw_file_portraits(oam, otherFaces[0], otherFaces[1]);
    gSys.oamCur = oam;
}
