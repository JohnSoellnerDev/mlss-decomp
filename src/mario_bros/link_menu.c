/* The screens before a game over the link cable. The parent looks for the other consoles. When they have the
 * cartridge, it chooses between the classic game and the battle; consoles without it get a small program over
 * the cable that only knows the battle. Then the options are sent and the program starts again. */

#include "mario_bros/link_menu.h"
#include "agb/libagbsyscall.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/link.h"
#include "mario_bros/link_draw.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/link_game.h"
#include "mario_bros/song.h"
#include "mario_bros/title.h"
#include "struct/sio_multi_cnt.h"

struct MultiBootParam gMbMultiBoot;
u32 gMbLinkUnused1[2]; /* nothing uses these */
u32 gMbLinkUnused2;
const u8 *gMbBootProgram;
u32 gMbBootProgramSize;

#define CABLE_WAIT_FRAMES 304
#define MESSAGE_Y         20
#define SIGN_X            152
#define SIGN_Y            48
#define OPTIONS_MAP_SIZE  0x200                /* the rows of the options in the tilemap */
#define BOOT_PROGRAM_MAIN ((MbFn *)0x020002A0) /* gBootProgram in EWRAM, ARM code */
#define BOOT_CHILDREN     0xE                  /* MultiBootParam.clientBit */

/* The tilemap of BG0, wherever it is, from a byte offset on; the offset of a tile */

/* ==========================================================================
 * Set-up and battle options
 * ========================================================================== */

/* enum MbLinkPhase */
MbLinkPhaseFn *const gLinkPhaseTable[] = {
#include "data/mario_bros/link_menu/gLinkPhaseTable.inc"
};

/* Leaves the link menu: back to the title screen */
void mb_link_to_title(void)
{
    u8 i;

    /* the serial interrupt is off while the link is reset */
    gMb.ie &= ~IRQ_SERIAL;
    REG_IE &= ~IRQ_SERIAL;
    register_ram_reset(RESET_SIO_REGS);

    gMb.mainPhase = MAIN_PHASE_SETUP;
    gMb.dispatchStep = 0;
    gMb.phase = 0;
    gMb.resetLocked = false;
    gMb.sleepLocked = false;

    /* the sound comes back on, if it was off */
    if (gMb.soundOff)
    {
        m4a_sound_vsync_on();
        gMb.soundOff = false;
    }

    if (gMb.scene != NULL)
    {
        mb_heap_free(&gMb.heap, gMb.scene);
        gMb.scene = NULL;
    }

    /* the serial port is set to multi-player mode, at 115200 bits per second */
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT |= SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_SIOMLT_SEND = LINK_WORD_IDLE;

    for (i = 0; i < LINK_PLAYERS_MAX; i++)
        gMbPartnerWords[i] = 0;

    gMbLinkState = LINK_STATE_OFF;
    gMb.ie |= IRQ_SERIAL;
    REG_IE |= IRQ_SERIAL;
}

/* The connection is lost: "ERROR" */
void mb_link_fail(void)
{
    gMb.bldcnt = BLDCNT_TGT1_BG2 | BLDCNT_TGT1_BD | BLDCNT_EFFECT_DARKEN;
    gMb.bldy = 4;
    gMb.phase = LINK_PHASE_ERROR;
    gMb.resetLocked = false;
    gMb.sleepLocked = false;
}

/* Copies the program for the other consoles to EWRAM, because its parameters are written into it. This
 * console runs it, too, when everything is sent. */
void mb_link_copy_boot_program(void)
{
    CpuCopy32(gMbBootProgram, (void *)EWRAM_START, gMbBootProgramSize);
    BOOT_BATTLE_PROGRAM = gBattleProgram;
    BOOT_BATTLE_PROGRAM_END = gIrqHandlers;
    BOOT_OBJ_TILES_1 = gBattleObjTiles1;
    BOOT_OBJ_TILES_2 = gBattleObjTiles2;
    BOOT_BG_TILES = gBattleBgTiles;
    BOOT_FLAGS = BOOT_FLAG_BATTLE | BOOT_FLAG_NO_CARTRIDGE;
}

void mb_link_init_options(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u8 i;

    for (i = 0; i < gMbPlayerCount; i++)
        title->handicaps[i] = 0;

    title->level = 0;
    title->fireballs = false;
    title->optionRow = LINK_ROW_LEVEL;
    title->handicapPlayer = 0;
    gMb.waitTimer = 0;
}

/* The parent sets the options of a battle: a level for all, whether fireballs come, and a handicap for every
 * player. Up, Down and A go through the rows, Left and Right change the value. */
void mb_link_choose_battle_options(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u16 palette;
    u16 *map;
    u16 i;

    /* Up, Down and A move the cursor between the rows */
    if ((gMb.pressedKeys & (DPAD_UP | DPAD_DOWN)) || (gMb.pressedKeys & A_BUTTON))
    {
        m4a_song_start(SONG_CURSOR);

        /* up: the handicap row goes through the players, then the row above */
        if (gMb.pressedKeys & DPAD_UP)
        {
            if (title->optionRow == LINK_ROW_LEVEL)
            {
                title->optionRow = LINK_ROW_HANDICAP;
                title->handicapPlayer = gMbPlayerCount - 1;
            }
            else if (title->optionRow == LINK_ROW_HANDICAP)
            {
                if (title->handicapPlayer == 0)
                    title->optionRow--;
                else
                    title->handicapPlayer--;
            }
            else
            {
                title->optionRow--;
            }
        }
        else if (title->optionRow == LINK_ROW_HANDICAP)
        {
            if (title->handicapPlayer == gMbPlayerCount - 1)
            {
                /* A on the last handicap is the same as Start */
                if (!(gMb.pressedKeys & A_BUTTON))
                    title->optionRow = LINK_ROW_LEVEL;
                else
                    gMb.pressedKeys |= START_BUTTON;
            }
            else
            {
                title->handicapPlayer++;
            }
        }
        else
        {
            /* down goes to the next row; the handicaps start with the first player */
            title->optionRow++;
            if (title->optionRow == LINK_ROW_HANDICAP)
                title->handicapPlayer = 0;
        }
    }
    else if (gMb.pressedKeys & (DPAD_LEFT | DPAD_RIGHT))
    {
        m4a_song_start(SONG_KNOCK);

        /* right raises the value; the level wraps from the last one to the first */
        if (gMb.pressedKeys & DPAD_RIGHT)
        {
            switch (title->optionRow)
            {
            case LINK_ROW_LEVEL:
                if (title->level == 2)
                    title->level = 0;
                else
                    title->level++;

                break;

            case LINK_ROW_FIREBALLS:
                title->fireballs ^= 1;
                break;

            case LINK_ROW_HANDICAP:
                if (title->handicaps[title->handicapPlayer] == HANDICAP_MAX)
                    title->handicaps[title->handicapPlayer] = 0;
                else
                    title->handicaps[title->handicapPlayer]++;

                break;
            }
        }
        else
        {
            switch (title->optionRow)
            {
            case LINK_ROW_LEVEL:
                if (title->level == 0)
                    title->level = 2;
                else
                    title->level--;

                break;

            case LINK_ROW_FIREBALLS:
                title->fireballs ^= 1;
                break;

            case LINK_ROW_HANDICAP:
                if (title->handicaps[title->handicapPlayer] == 0)
                    title->handicaps[title->handicapPlayer] = HANDICAP_MAX;
                else
                    title->handicaps[title->handicapPlayer]--;

                break;
            }
        }
    }

    /* the titles and values, with an arrow on both sides of a value; the chosen row is brighter */
    if (title->optionRow == LINK_ROW_LEVEL)
        palette = TILEMAP_PALETTE(14);
    else
        palette = TILEMAP_PALETTE(15);

    map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + 11 * 64 + VRAM);

    /* the title letters: two rows of tiles, one above the other */
    for (i = 0; i < 8; i++)
    {
        map[0] = palette | gLevelTitleTiles[i];
        map[32] = palette | gLevelTitleTiles[i + 8];
        map++;
    }

    /* the level's name between two arrows */
    map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + (12 * 32 + 9) * 2 + VRAM);
    *map = palette + (TILEMAP_HFLIP | 0x38);
    map += 2;
    for (i = 0; i < 6; i++)
        *map++ = gLevelNameTiles[title->level * 6 + i];

    map[1] = palette + 0x38;
    map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + VRAM); /* not used */

    if (title->optionRow == LINK_ROW_FIREBALLS)
        palette = TILEMAP_PALETTE(14);
    else
        palette = TILEMAP_PALETTE(15);

    map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + 13 * 64 + VRAM);

    for (i = 0; i < 10; i++)
    {
        map[0] = palette | gFireballTitleTiles[i];
        map[32] = palette | gFireballTitleTiles[i + 10];
        map++;
    }

    map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + (14 * 32 + 11) * 2 + VRAM);
    *map = palette + (TILEMAP_HFLIP | 0x48);
    map += 2;
    for (i = 0; i < 3; i++)
        *map++ = gFireballNameTiles[title->fireballs * 3 + i];

    map[1] = palette + 0x48;

    if (title->optionRow == LINK_ROW_HANDICAP)
        palette = TILEMAP_PALETTE(14);
    else
        palette = TILEMAP_PALETTE(15);

    map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + 15 * 64 + VRAM);

    for (i = 0; i < 10; i++)
    {
        map[0] = palette | gHandicapTitleTiles[i];
        map[32] = palette | gHandicapTitleTiles[i + 10];
        map++;
    }

    for (i = 0; i < gMbPlayerCount; i++)
    {
        u16 j;

        map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + gHandicapMapOffsets[i] + VRAM);

        /* the arrows go round the player whose handicap is chosen */
        if (i == title->handicapPlayer)
        {
            map[0] = palette | (TILEMAP_HFLIP | 0x58);
            map[9] = palette | 0x58;
        }
        else
        {
            map[0] = 0xBF;
            map[9] = 0xBF;
        }

        /* "P1" and five dots, as many of them full as the handicap says */
        map++;
        *map++ = 0xE7;
        *map = i + 0xEC;
        map += 2;

        for (j = 0; j < 5; j++)
        {
            if (j < title->handicaps[i])
                *map = 0xFC;
            else
                *map = 0xFB;

            map++;
        }
    }

    /* the hand in front of the chosen row */
    map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + (title->optionRow * 2 + 11) * 64 + VRAM);
    map[0] = TILEMAP_PALETTE(11) | 0x1C;
    map[1] = TILEMAP_PALETTE(11) | 0x1D;
    map[32] = TILEMAP_PALETTE(11) | 0x1E;
    map[33] = TILEMAP_PALETTE(11) | 0x1F;
}

/* ==========================================================================
 * The cable and the other players
 * ========================================================================== */

/* Sets up the link menu. The old scene is freed, the menu gets its own title record, and the multiboot
 * program for consoles without a cartridge is prepared. */
void mb_link_menu_init(void)
{
    struct MbTitle *title;
    u8 i;

    /* the serial interrupt is on for the cable, and the title sprites are loaded */
    gMb.ie = IRQ_SERIAL;
    REG_IE |= IRQ_SERIAL;
    REG_IME = 1;
    lz77_uncomp_vram(gTitleObjTiles, OBJ_TILES(0));

    CpuCopy16(gTitleObjPalette, gMb.objPalette, sizeof(gMb.objPalette));
    gMb.palRequest |= PAL_REQUEST_OBJ;

    /* the old scene is freed; the menu has its own record */
    if (gMb.scene != NULL)
        mb_heap_free(&gMb.heap, gMb.scene);

    /* the title record: it is the scene of the menu */
    title = mb_heap_alloc(&gMb.heap, sizeof(struct MbTitle));
    gMb.scene = (union MbScene *)title;

    /* the logo as it is at the end of the title screen */
    for (i = 0; i < TITLE_LETTER_COUNT; i++)
    {
        if (i <= 2)
            title->letters[i].x = i * 32 + 32;
        else
            title->letters[i].x = i * 32 + 16;

        title->letters[i].y = 280;
        title->letters[i].frame = 4;
    }

    /* the brothers are set up for the menu */
    mb_link_init_bros();
    title->timer = 0;
    title->paletteFrame = 0;
    title->chosenPalette = 0;
    title->chosenPaletteTimer = 0;
    title->badgeDimmed = false;
    title->badgeTimer = 0;

    /* the menu goes on to its next phase */
    gMb.phase++;
    gMb.resetLocked = false;
    REG_BLDCNT = gMb.bldcnt = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN | BLDCNT_TGT2_BG0 |
                              BLDCNT_TGT2_BG1 | BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3;
    REG_BLDY = gMb.bldy = 4;
    gMb.bldalpha = 16;

    /* the program sent to consoles without a cartridge */
    gMbBootProgram = gBootProgram;
    gMbBootProgramSize = gBattleBgTiles - gBootProgram;
    gMbGameKind = GAME_CLASSIC;
    gMbMultiBoot.master = gBootProgram;
    gMbMultiBoot.serverType = MULTIBOOT_SERVER_TYPE_NORMAL;
    multi_boot_init(&gMbMultiBoot);

    /* the state starts as child; the cable check decides the rest */
    gMbLinkState = LINK_STATE_CHILD;
    gMb.soundOff = false;
    gMb.ie = IRQ_VBLANK | IRQ_SERIAL;
    REG_IE = IRQ_VBLANK;
    REG_IE |= IRQ_SERIAL;
    REG_DISPSTAT = DISPSTAT_VBLANK_IRQ;

    /* the sound is on again, and the title letters are drawn */
    gMb.soundStopped = false;
    mb_title_draw_letters();
    gMb.dispcnt &= ~DISPCNT_FORCED_BLANK;
    REG_DISPCNT = gMb.dispcnt;
}

/* Is a cable there? The parent goes on to look for players, a child waits for the parent. B: back to the
 * title */
void mb_link_check_cable(void)
{
    mb_link_blink_message(LINK_MESSAGE_CHECKING, MESSAGE_Y);
    mb_title_draw_letters();

    /* without a signal the console waits for the cable */
    if (!REG_SIO_MULTI->sd)
    {
        gMb.phase = LINK_PHASE_WAIT_FOR_CABLE;
    }
    else if (REG_SIO_LINES->sc)
    {
        /* this console starts the transfer, as the parent */
        if (!REG_SIO_MULTI->si)
        {
            REG_SIOMLT_SEND = (LINK_WORD_IDLE);
            REG_SIOCNT |= SIO_START;
            gMb.phase = LINK_PHASE_PARENT_BEGIN;
            gMb.waitTimer = CABLE_WAIT_FRAMES;
        }
        else
        {
            u8 i;
            u8 found;

            /* a child switches the serial interrupt on */
            REG_SIOCNT |= SIO_IRQ_ENABLE;
            gMb.ie |= IRQ_SERIAL;
            REG_IE |= IRQ_SERIAL;
            found = false;

            /* the words of the parent show that it is there */
            for (i = 0; i < LINK_PLAYERS_MAX; i++)
            {
                if (gMbPartnerWords[i] != 0)
                    found = true;
            }

            if (found)
            {
                gMb.phase = LINK_PHASE_CHILD_WAIT;
                return;
            }
        }
    }

    /* B goes back to the title */
    if (gMb.pressedKeys & B_BUTTON)
    {
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
        gMb.bldy = 0;
        gMb.phase = LINK_PHASE_LEAVE;
    }
}

/* Waits until a link cable is plugged in. B goes back to the title; with a cable the console becomes the
 * parent or a child. */
void mb_link_wait_for_cable(void)
{
    mb_link_blink_message(LINK_MESSAGE_CHECKING, MESSAGE_Y);
    mb_title_draw_letters();

    if (gMb.pressedKeys & B_BUTTON)
    {
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
        gMb.bldy = 0;
        gMb.phase = LINK_PHASE_LEAVE;
    }
    else if (REG_SIO_MULTI->sd && REG_SIO_LINES->sc)
    {
        /* the parent starts the first transfer */
        if (!REG_SIO_MULTI->si)
        {
            REG_SIOMLT_SEND = (LINK_WORD_IDLE);
            REG_SIOCNT |= SIO_START;
            gMb.phase = LINK_PHASE_PARENT_BEGIN;
            gMb.waitTimer = CABLE_WAIT_FRAMES;
        }
        else
        {
            /* a child switches the serial interrupt on and waits */
            REG_SIOCNT |= SIO_IRQ_ENABLE;
            gMb.ie |= IRQ_SERIAL;
            REG_IE |= IRQ_SERIAL;
            gMb.phase = LINK_PHASE_CHILD_WAIT;
        }
    }
}

void mb_link_parent_begin(void)
{
    mb_link_blink_message(LINK_MESSAGE_CHECKING, MESSAGE_Y);
    mb_title_draw_letters();

    if (gMb.pressedKeys & B_BUTTON)
    {
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
        gMb.bldy = 0;
        gMb.phase = LINK_PHASE_LEAVE;
    }
    else
    {
        gMb.waitTimer = 0;
        gMb.phase = LINK_PHASE_FIND_PLAYERS;
        REG_SIOMLT_SEND = (LINK_WORD_IDLE);
        REG_SIOCNT |= SIO_START;
    }
}

/* The parent waits until all consoles with the cartridge are in the link menu, or until those without one
 * have answered the multiboot protocol. */
void mb_link_find_players(void)
{
    mb_link_blink_message(LINK_MESSAGE_CHECKING, MESSAGE_Y);
    mb_title_draw_letters();

    /* B stops the search and leaves the menu */
    if (gMb.pressedKeys & B_BUTTON)
    {
        REG_SIOMLT_SEND = (0);
        REG_SIOCNT |= SIO_START;
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
        gMb.bldy = 0;
        gMb.phase = LINK_PHASE_LEAVE;
    }
    else if (mb_link_players_ready())
    {
        /* every console is in the menu: the handshake starts */
        REG_SIOCNT |= SIO_IRQ_ENABLE;
        gMb.phase = LINK_PHASE_HANDSHAKE;
        gMb.waitTimer = 60;
    }
    else
    {
        /* consoles without a cartridge answered: they are sent the program */
        if ((gMbMultiBoot.clientBit & BOOT_CHILDREN) && gMbMultiBoot.probeCount == 0)
        {
            u8 i;
            u8 count;

            /* the program is copied, and the players of the answering consoles counted */
            mb_link_copy_boot_program();
            gMb.bldcnt = 0;
            gMb.bldy = 16;
            gMb.phase = LINK_PHASE_BOOT_PRESS_START;
            m4a_song_start(SONG_CONFIRM);
            count = 0;

            /* each answering console sets one bit */
            for (i = 1; i < LINK_PLAYERS_MAX; i++)
            {
                if ((gMbMultiBoot.clientBit >> i) & 1)
                    count++;
            }

            BOOT_FLAGS |= count & BOOT_FLAG_PLAYERS;
            gMbPlayerCount = count + 1;
            gMb.resetLocked = true;
            gMb.sleepLocked = true;

            /* the link interrupt is off while the program is sent */
            REG_SIOCNT &= ~SIO_IRQ_ENABLE;
            gMb.ie &= ~IRQ_SERIAL;
            REG_IE &= ~IRQ_SERIAL;
        }

        /* the multiboot protocol goes on */
        multi_boot_main(&gMbMultiBoot);
    }
}

/* ==========================================================================
 * Consoles without the cartridge
 * ========================================================================== */

/* Consoles without the cartridge are there: "PRESS START", then the options of the battle */
void mb_link_boot_press_start(void)
{
    /* the game is sent to the consoles that have no cartridge, step by step */
    s32 result = multi_boot_main(&gMbMultiBoot);

    if (!(gMbMultiBoot.clientBit & BOOT_CHILDREN) || gMbMultiBoot.probeCount != 0 || result != 0)
    {
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 |
                     BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3;
        gMb.bldy = 4;
        gMb.phase = LINK_PHASE_FIND_PLAYERS;
        gMb.resetLocked = false;
        gMb.sleepLocked = false;
        gMb.ie |= IRQ_SERIAL;
        REG_IE |= IRQ_SERIAL;
    }
    else if ((gMb.pressedKeys & START_BUTTON) || (gMb.pressedKeys & A_BUTTON))
    {
        REG_BG0CNT = gMb.bg0cnt = BGCNT_SCREENBASE(12);
        CpuCopy16(gTitleBgPalette, (void *)BG_PLTT, sizeof(gTitleBgPalette));
        REG_DISPCNT = gMb.dispcnt = DISPCNT_BG0_ON | DISPCNT_OBJ_ON;
        lz77_uncomp_vram(gTitleBgTiles, BG_TILES(0, 0));

        REG_BG0HOFS = gMb.scroll[0].x = 0;
        REG_BG0VOFS = gMb.scroll[0].y = 0;
        gMb.scroll[1].x = 0;
        gMb.scroll[2].x = 0;

        lz77_uncomp_vram(gTitleFrameMap, BG_MAP(12));
        lz77_uncomp_vram(gTitleCopyrightMap, BG_MAP(29));
        lz77_uncomp_vram(gTitleWallMap, BG_MAP(31));

        /* the battle options are set to their start values */
        mb_link_init_options();
        gMbGameKind = GAME_BATTLE;
        gMb.phase++;
        m4a_song_start(SONG_START);
        mb_title_draw_letters();
    }
    else
    {
        /* no A or Start yet: PRESS START blinks */
        mb_link_blink_message(LINK_MESSAGE_PRESS_START, MESSAGE_Y);
        mb_link_draw_badges();
        mb_title_draw_letters();
    }
}

/* The options of a battle for consoles without the cartridge. After Start the program is sent to them. */
void mb_link_boot_options(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u16 result = multi_boot_main(&gMbMultiBoot);

    /* the send is over, or has failed: back to the search for players */
    if (!(gMbMultiBoot.clientBit & BOOT_CHILDREN) || gMbMultiBoot.probeCount != 0 || result != 0)
    {
        REG_BLDY = gMb.bldy = 16;
        REG_BLDCNT = gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
        gMb.dispatchStep = 0;
        CpuCopy16(gTitleObjPalette, gMb.objPalette, sizeof(gMb.objPalette));

        gMb.bldcnt = BLDCNT_TGT1_BG_ALL | BLDCNT_EFFECT_DARKEN;
        gMb.bldy = 4;
        gMb.phase = LINK_PHASE_FIND_PLAYERS;
        gMb.resetLocked = false;
        gMb.sleepLocked = false;
        gMb.ie |= IRQ_SERIAL;
        REG_IE |= IRQ_SERIAL;
    }
    else
    {
        /* the children have the program: the options are shown */
        mb_title_draw_letters();
        mb_sprite_add_list(gTitleSigns[TITLE_SIGN_BATTLE], SIGN_X, SIGN_Y);

        /* without a countdown the options can be chosen */
        if (gMb.waitTimer == 0)
        {
            mb_link_choose_battle_options();

            if (gMb.pressedKeys & START_BUTTON)
            {
                gMb.waitTimer = 60;
                m4a_song_start(SONG_CONFIRM);
            }
        }
        else if (--gMb.waitTimer == 0)
        {
            u8 i;
            u16 *map;
            u16 options;

            /* the options are packed: three bits for each handicap, then level and fireballs */
            options = 0;

            for (i = 0; i < LINK_PLAYERS_MAX; i++)
            {
                options <<= 3;
                if (i < gMbPlayerCount)
                    options |= title->handicaps[i];
            }

            options |= title->level << BOOT_OPTION_LEVEL_SHIFT;
            options |= title->fireballs << BOOT_OPTION_FIREBALLS_SHIFT;
            BOOT_OPTIONS = options;

            /* the options map is cleared and the other layers come on */
            map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + 11 * 64 + VRAM);
            CpuFill16(0, map, OPTIONS_MAP_SIZE);
            gMb.dispcnt |= DISPCNT_BG1_ON | DISPCNT_BG2_ON;
            REG_BG1CNT = gMb.bg1cnt = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(29);
            REG_BG2CNT = gMb.bg2cnt = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(31);

            /* the message: the options are being sent */
            mb_link_draw_message(LINK_MESSAGE_TRANSMITTING, 96);
            gMb.phase++;
            m4a_mplay_all_stop();
            gMb.soundPending = true;
            gMb.soundOff = true;
        }
    }
}

void mb_link_boot_send(void)
{
    multi_boot_start_master(&gMbMultiBoot, (const u8 *)EWRAM_START + MULTIBOOT_HEADER_SIZE,
                            gMbBootProgramSize - MULTIBOOT_HEADER_SIZE, 4, 1);
    multi_boot_main(&gMbMultiBoot);

    gMb.soundStopped = true;
    gMb.phase++;
    gMb.resetLocked = true;
}

/* Sends the program and starts it on this console, too. */
void mb_link_boot_wait(void)
{
    MbFn *program = BOOT_PROGRAM_MAIN;
    s32 result = multi_boot_main(&gMbMultiBoot);

    REG_DISPCNT = gMb.dispcnt;

    if (result != 0)
    {
        gMb.waitTimer = 1;
        gMbGameKind = GAME_BATTLE;
        mb_link_fail();
    }
    else if (multi_boot_check_complete(&gMbMultiBoot))
    {
        REG_IME = 0;
        REG_IF = 0xFFFF;
        register_ram_reset(RESET_SIO_REGS);

        if (gMb.scene != NULL)
        {
            mb_heap_free(&gMb.heap, gMb.scene);
            gMb.scene = NULL;
        }

        program();
    }
}

/* ==========================================================================
 * Handshake and game codes
 * ========================================================================== */

/* true if this console is not the parent any more, because the cable was plugged in again the other way
 * round */
u8 mb_link_parent_lost(void)
{
    if (REG_SIO_MULTI->sd)
    {
        if (REG_SIO_MULTI->si)
        {
            gMb.waitTimer = 1;
            mb_link_fail();
            return true;
        }
    }

    return false;
}

/* After a second the players are counted again. If nobody left, the parent asks for the game codes. */
void mb_link_parent_handshake(void)
{
    mb_link_blink_message(LINK_MESSAGE_CHECKING, MESSAGE_Y);
    mb_title_draw_letters();
    gMb.waitTimer--;

    if (gMb.waitTimer == 0)
    {
        u8 i;

        /* the highest slot that has sent a word is the last player there */
        for (i = LINK_PLAYERS_MAX - 1; i != 0; i--)
        {
            if (gMbPartnerWords[i] != LINK_WORD_FREE)
                break;
        }

        /* nobody else is there: the players are looked for again */
        if (i == 0)
        {
            gMb.phase = LINK_PHASE_FIND_PLAYERS;
        }
        else if (gMbPlayerCount != i + 1)
        {
            gMb.phase = LINK_PHASE_FIND_PLAYERS;
        }
        else
        {
            /* all are there: the count is set, and the start word is sent */
            gMbPlayerCount = i + 1;
            REG_SIOMLT_SEND = (LINK_WORD_START);
            REG_SIOCNT |= SIO_START;
            gMb.phase++;
        }
    }
}

void mb_link_ask_game_code(void)
{
    REG_SIOMLT_SEND = (LINK_WORD_ASK_GAME_CODE);
    REG_SIOCNT |= SIO_START;
    gMb.waitTimer = 0;
    gMb.phase++;
    mb_title_draw_letters();
}

/* The other consoles must have the same game; they send its code in two halves. */
void mb_link_check_game_code(void)
{
    u16 part = gMb.waitTimer;
    u8 i;

    mb_title_draw_letters();

    /* each of the other consoles must send the same part of the game code, else the link fails */
    for (i = 1; i < gMbPlayerCount; i++)
    {
        if (gMbPartnerWords[i] != LINK_WORD_FREE && gMbPartnerWords[i] != gLinkGameCode[part])
        {
            gMb.waitTimer = 0;
            mb_link_fail();
            return;
        }
    }

    /* after the two halves of the code, the next screen comes */
    part++;
    if (part < 2)
    {
        gMb.waitTimer = part;
        REG_SIOMLT_SEND = 0xFFFE;
    }
    else
    {
        /* the codes match: PRESS START comes next, and reset and sleep are locked */
        gMb.bldcnt = 0;
        gMb.bldy = 16;
        gMb.phase = LINK_PHASE_PRESS_START;
        gMb.resetLocked = true;
        gMb.sleepLocked = true;
        m4a_song_start(SONG_CONFIRM);
        REG_SIOMLT_SEND = gMbPlayerCount;
    }

    REG_SIOCNT |= SIO_START;
}

/* ==========================================================================
 * Choosing the game
 * ========================================================================== */

/* All have the cartridge: "PRESS START", then the choice between the two kinds of game */
void mb_link_press_start(void)
{
    if ((gMb.pressedKeys & START_BUTTON) || (gMb.pressedKeys & A_BUTTON))
    {
        /* A or Start: the title is drawn for the choice of the game kind */
        gMbGameKind = GAME_CLASSIC;
        gMb.bg0cnt = BGCNT_SCREENBASE(28);
        gMb.bg1cnt = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(29);
        gMb.bg2cnt = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(31);

        /* the title pictures are loaded into the backgrounds, and the scrolling is reset */
        lz77_uncomp_vram(gTitleBgTiles, BG_TILES(0, 0));
        REG_BG0HOFS = gMb.scroll[0].x = 0;
        REG_BG0VOFS = gMb.scroll[0].y = 0;
        REG_BG1HOFS = gMb.scroll[1].x = 0;
        REG_BG1VOFS = gMb.scroll[1].y = 0;
        REG_BG2HOFS = gMb.scroll[2].x = 0;
        REG_BG2VOFS = gMb.scroll[2].y = 0;
        REG_BG3HOFS = gMb.scroll[3].x = 0;
        REG_BG3VOFS = gMb.scroll[3].y = 0;

        lz77_uncomp_vram(gTitleFrameMap, BG_MAP(28));
        lz77_uncomp_vram(gTitleCopyrightMap, BG_MAP(29));
        lz77_uncomp_vram(gTitleWallMap, BG_MAP(31));

        /* the backgrounds and sprites are switched on for the choice */
        gMb.dispcnt = DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
        mb_link_draw_game_kinds();
        CpuCopy16(gTitleBgPalette, (void *)BG_PLTT, sizeof(gTitleBgPalette));

        gMb.scene->title.timer = 0;
        gMb.phase = LINK_PHASE_GAME_KIND;
        m4a_song_start(SONG_START);
        gMb.waitTimer = 0;
    }
    else
    {
        mb_link_blink_message(LINK_MESSAGE_PRESS_START, MESSAGE_Y);
        mb_link_draw_badges();
        mb_title_draw_letters();
    }
}

/* "CLASSIC" or "BATTLE" */
void mb_link_choose_game_kind(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u8 timer;

    /* the letters, the cursor and the choices are drawn */
    mb_title_draw_letters();
    mb_link_draw_cursor();
    timer = title->chosenPaletteTimer + 1;
    title->chosenPaletteTimer = timer;

    /* the chosen game blinks every ten frames */
    if (timer >= 10)
    {
        title->chosenPaletteTimer = 0;
        title->chosenPalette ^= 1;
    }

    /* both names are drawn; the chosen one blinks */
    mb_link_draw_game_kinds();

    /* no countdown: the choice can be made */
    if (gMb.waitTimer == 0)
    {
        /* A or Start confirms the game kind; a countdown follows */
        if ((gMb.pressedKeys & A_BUTTON) || (gMb.pressedKeys & START_BUTTON))
        {
            if (gMbGameKind == GAME_CLASSIC)
                m4a_song_start(SONG_CLASSIC);
            else
                m4a_song_start(SONG_BATTLE);

            gMb.waitTimer = 75;
        }
        else if (gMb.pressedKeys & (DPAD_UP | DPAD_DOWN | SELECT_BUTTON))
        {
            /* Up, Down or Select switches between classic and battle */
            gMbGameKind ^= 1;
            title->chosenPalette = 0;
            title->chosenPaletteTimer = 0;
            m4a_song_start(SONG_SWITCH);
        }
    }
    else if (--gMb.waitTimer == 0)
    {
        /* the countdown is over: the other choice is cleared and the options come */
        mb_link_clear_game_kinds();

        /* the layers that the chosen game does not use are switched off */
        if (gMbGameKind == GAME_CLASSIC)
            gMb.dispcnt &= ~DISPCNT_BG2_ON;
        else
            gMb.dispcnt &= ~(DISPCNT_BG1_ON | DISPCNT_BG2_ON);

        mb_link_init_options();
        gMb.phase++;
    }
}

/* The options of a battle, or "PRESS START" for the classic game. The children send their keys meanwhile. */
void mb_link_choose_options(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u16 *map;
    u16 i;

    mb_title_draw_letters();
    mb_sprite_add_list(gTitleSigns[gMbGameKind], SIGN_X, SIGN_Y);

    /* the parent has gone: the options are cleared, and nothing more is done */
    if (mb_link_parent_lost() == true)
    {
        if (gMbGameKind == GAME_BATTLE)
        {
            map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + 11 * 64 + VRAM);
            CpuFill16(0, map, OPTIONS_MAP_SIZE);
        }

        return;
    }

    for (i = 1; i < gMbPlayerCount; i++)
    {
        u16 word = gMbPartnerWords[i];

        /* a child that does not send its keys yet: the game cannot start */
        if (!(word & LINK_WORD_KEYS) || word == LINK_WORD_FREE)
        {
            gMb.waitTimer = 1;
            mb_link_fail();

            if (gMbGameKind == GAME_BATTLE)
            {
                map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + 11 * 64 + VRAM);
                CpuFill16(0, map, OPTIONS_MAP_SIZE);
            }

            return;
        }
    }

    if (gMb.waitTimer == 0)
    {
        /* B: back to the choice of the game kind */
        if (gMb.pressedKeys & B_BUTTON)
        {
            map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + 11 * 64 + VRAM);
            CpuFill16(0, map, OPTIONS_MAP_SIZE);
            mb_link_draw_game_kinds();
            gMb.dispcnt |= DISPCNT_BG1_ON | DISPCNT_BG2_ON;

            title->timer = 0;
            gMb.phase = LINK_PHASE_GAME_KIND;
            m4a_song_start(SONG_START);
        }
        else
        {
            /* classic: PRESS START is drawn; battle: the options are shown */
            if (gMbGameKind == GAME_CLASSIC)
                mb_draw_press_start(132);
            else
                mb_link_choose_battle_options();

            /* Start starts the countdown; A does it too in the classic game */
            if ((gMb.pressedKeys & START_BUTTON) ||
                ((gMb.pressedKeys & A_BUTTON) && gMbGameKind == GAME_CLASSIC))
            {
                gMb.waitTimer = 60;
                m4a_song_start(SONG_CONFIRM);
            }

            /* the transfer is started in every frame */
            REG_SIOCNT |= SIO_START;
        }
    }
    else if (--gMb.waitTimer == 0)
    {
        /* the countdown is over: the game kind is sent to the children */
        gMbGameKind &= 1;
        REG_SIOMLT_SEND = (gMbGameKind | LINK_WORD_MODE);
        REG_SIOCNT |= SIO_START;
        gMb.phase++;

        /* a battle: the options map is cleared and its layer comes on */
        if (gMbGameKind != GAME_CLASSIC)
        {
            u16 zero;

            map = (u16 *)(((REG_BG0CNT & BGCNT_SCREENBASE(31)) << 3) + 11 * 64 + VRAM);
            zero = 0;
            cpu_set(&zero, map, CPU_SET_SRC_FIXED | OPTIONS_MAP_SIZE / 2);
            gMb.dispcnt |= DISPCNT_BG1_ON;
        }

        m4a_song_start(SONG_START);
    }
}

/* ==========================================================================
 * Sending the options and starting
 * ========================================================================== */

void mb_link_send_options(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u16 options;
    u8 i;

    mb_title_draw_letters();
    mb_sprite_add_list(gTitleSigns[gMbGameKind], SIGN_X, SIGN_Y);
    options = 0;

    for (i = 0; i < LINK_PLAYERS_MAX; i++)
    {
        options <<= 3;
        if (i < gMbPlayerCount)
            options |= title->handicaps[i];
    }

    options |= title->level << BOOT_OPTION_LEVEL_SHIFT;
    options |= title->fireballs << BOOT_OPTION_FIREBALLS_SHIFT;
    BOOT_OPTIONS = options;
    REG_SIOMLT_SEND = (options);
    REG_SIOCNT |= SIO_START;
    gMb.phase++;
}

/* The brothers stand ready. The game begins when any player presses A or Start. */
void mb_link_wait_for_start(void)
{
    u16 keys;
    u8 i;

    mb_link_draw_bros();
    mb_draw_press_start(132);
    mb_title_draw_letters();
    mb_sprite_add_list(gTitleSigns[gMbGameKind], SIGN_X, SIGN_Y);

    if (mb_link_parent_lost() == true)
        return;

    /* the keys of all players are collected; a player who sent no word fails the link */
    keys = 0;

    for (i = 1; i < gMbPlayerCount; i++)
    {
        u16 word = gMbPartnerWords[i];

        if (!(word & LINK_WORD_KEYS) || word == LINK_WORD_FREE)
        {
            gMb.waitTimer = 1;
            mb_link_fail();
            return;
        }

        if ((word & LINK_WORD_KIND_MASK) == LINK_WORD_KEYS)
            keys |= word & KEYS_ALL;
    }

    /* the own buttons count too */
    keys |= gMb.pressedKeys;
    if ((keys & START_BUTTON) || (keys & A_BUTTON))
    {
        /* the parent sends the go word; the brothers leave after 35 steps */
        REG_SIOMLT_SEND = LINK_WORD_GO;
        gMb.waitTimer = 35;
        gMb.phase = LINK_PHASE_PARENT_LEAVE;
        m4a_song_start(SONG_START);
    }

    REG_SIOCNT |= SIO_START;
}

/* Leaves the link menu on the parent's console. When the wait is over, the game's tiles and boot flags are
 * set and the game starts. */
void mb_link_parent_leave_menu(void)
{
    /* the brothers and the title are drawn while the wait goes on */
    mb_link_draw_bros();
    mb_title_draw_letters();
    mb_sprite_add_list(gTitleSigns[gMbGameKind], SIGN_X, SIGN_Y);
    gMb.waitTimer--;

    if (gMb.waitTimer == 0)
    {
        /* the tiles of the game are put into the boot data */
        BOOT_OBJ_TILES_1 = gBattleObjTiles1;
        BOOT_OBJ_TILES_2 = gBattleObjTiles2;
        BOOT_BG_TILES = gBattleBgTiles;

        /* the player count and the game kind go into the boot flags */
        BOOT_FLAGS = gMbPlayerCount | (gMbGameKind << 5);
        m4a_sound_vsync_off();
        gMb.soundStopped = true;
        REG_IME = 0;
        REG_IF = 0xFFFF;

        /* the menu's scene is freed before the game */
        if (gMb.scene != NULL)
        {
            mb_heap_free(&gMb.heap, gMb.scene);
            gMb.scene = NULL;
        }

        /* the link registers are reset, then the game starts */
        register_ram_reset(RESET_SIO_REGS);
        mb_link_game_main();
    }
}

/* ==========================================================================
 * The consoles that are not the parent
 * ========================================================================== */

/* "PLEASE WAIT": a child waits until the parent has counted it. B: back to the title */
void mb_link_child_wait(void)
{
    mb_link_blink_message(LINK_MESSAGE_PLEASE_WAIT, MESSAGE_Y);
    mb_title_draw_letters();

    if (gMbPartnerWords[0] == LINK_WORD_ERROR)
    {
        mb_link_fail();
        return;
    }

    if (gMbLinkState == LINK_STATE_PLAYER_COUNT && REG_SIO_MULTI->id > gMbPartnerWords[0])
        mb_link_fail();

    if (gMbLinkState == LINK_STATE_JOINED)
    {
        gMb.bldcnt = 0;
        gMb.bldy = 16;
        gMb.phase = LINK_PHASE_CHILD_JOINED;
    }
    else if (gMbLinkState == LINK_STATE_CHILD && (gMb.pressedKeys & B_BUTTON))
    {
        mb_link_to_title();
    }
}

/* A child sees the badges until the parent has chosen everything. */
void mb_link_child_joined(void)
{
    mb_link_draw_badges();
    mb_title_draw_letters();

    if (gMbLinkState == LINK_STATE_KEYS)
    {
        gMb.bg0cnt = BGCNT_SCREENBASE(28);
        gMb.bg1cnt = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(29);
        CpuCopy16(gTitleBgPalette, (void *)BG_PLTT, sizeof(gTitleBgPalette));
        lz77_uncomp_vram(gTitleBgTiles, BG_TILES(0, 0));

        REG_BG0HOFS = gMb.scroll[0].x = 0;
        REG_BG0VOFS = gMb.scroll[0].y = 0;
        REG_BG1HOFS = gMb.scroll[1].x = 0;
        REG_BG1VOFS = gMb.scroll[1].y = 0;
        REG_BG2HOFS = gMb.scroll[2].x = 0;

        REG_BG2VOFS = gMb.scroll[2].y = 0;
        REG_BG3HOFS = gMb.scroll[3].x = 0;
        REG_BG3VOFS = gMb.scroll[3].y = 0;
        lz77_uncomp_vram(gTitleFrameMap, BG_MAP(28));
        lz77_uncomp_vram(gTitleCopyrightMap, BG_MAP(29));

        gMb.dispcnt = DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_ON;
        gMb.scene->title.timer = 0;
        gMb.phase++;
        m4a_song_start(SONG_START);
    }
}

void mb_link_child_wait_for_start(void)
{
    mb_link_draw_bros();
    mb_draw_press_start(132);
    mb_title_draw_letters();
    mb_sprite_add_list(gTitleSigns[gMbGameKind], SIGN_X, SIGN_Y);

    if (gMbPartnerWords[0] == LINK_WORD_GO)
    {
        gMb.waitTimer = 32;
        gMb.phase++;
        m4a_song_start(SONG_START);
    }
}

/* Leaves the link menu on a child's console, the same way as the parent, when the wait is over. */
void mb_link_child_leave_menu(void)
{
    /* the brothers and the title are drawn while the wait goes on */
    mb_link_draw_bros();
    mb_title_draw_letters();
    mb_sprite_add_list(gTitleSigns[gMbGameKind], SIGN_X, SIGN_Y);
    gMb.waitTimer--;

    if (gMb.waitTimer == 0)
    {
        /* the tiles of the game are put into the boot data */
        BOOT_OBJ_TILES_1 = gBattleObjTiles1;
        BOOT_OBJ_TILES_2 = gBattleObjTiles2;
        BOOT_BG_TILES = gBattleBgTiles;

        /* the player count and the game kind go into the boot flags */
        BOOT_FLAGS = gMbPlayerCount | (gMbGameKind << 5);
        m4a_sound_vsync_off();
        gMb.soundStopped = true;
        REG_IME = 0;
        REG_IF = 0xFFFF;

        /* the menu's scene is freed before the game */
        if (gMb.scene != NULL)
        {
            mb_heap_free(&gMb.heap, gMb.scene);
            gMb.scene = NULL;
        }

        /* the link registers are reset, then the game starts */
        register_ram_reset(RESET_SIO_REGS);
        mb_link_game_main();
    }
}

/* ==========================================================================
 * Errors and leaving
 * ========================================================================== */

/* "ERROR": the other consoles are told; a key goes back to the title. */
void mb_link_error(void)
{
    REG_SIOMLT_SEND = (LINK_WORD_ERROR);
    REG_SIOCNT |= SIO_START;
    mb_link_blink_message(LINK_MESSAGE_ERROR, 100);
    mb_title_draw_letters();

    if (gMb.waitTimer != 0)
    {
        mb_title_draw_letters();
        mb_sprite_add_list(gTitleSigns[gMbGameKind], SIGN_X, SIGN_Y);
    }

    if (gMb.pressedKeys & (A_BUTTON | B_BUTTON | START_BUTTON))
    {
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
        gMb.bldy = 0;
        gMb.phase = LINK_PHASE_LEAVE;
    }
}

/* The screen gets white, then the title screen comes back. */
void mb_link_leave(void)
{
    mb_title_draw_letters();

    if (++gMb.bldy >= 20)
    {
        gMb.bldy = 16;
        mb_link_to_title();
    }
}

/* One frame of the link menu */
void mb_link_menu_step(void)
{
    struct MbTitle *title = &gMb.scene->title;

    if (gMb.phase != LINK_PHASE_BOOT_SEND && gMb.phase != LINK_PHASE_BOOT_WAIT)
    {
        mb_fill_oam_shadow();
        gMb.oamCount = 0;
        gMb.oamTail = 111;
    }

    if (gMb.phase == LINK_PHASE_BOOT_OPTIONS ||
        (gMb.phase >= LINK_PHASE_GAME_KIND && gMb.phase <= LINK_PHASE_PARENT_LEAVE) ||
        (gMb.phase >= LINK_PHASE_CHILD_WAIT_FOR_START && gMb.phase <= LINK_PHASE_CHILD_LEAVE))
    {
        mb_title_cycle_palette();
    }

    title->timer++;
    gLinkPhaseTable[gMb.phase]();
}
