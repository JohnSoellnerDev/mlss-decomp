/* The battle of Mario Bros. as a program of its own, for consoles without a cartridge: it came over the link cable and
 * runs in EWRAM, behind what received it. All but this file, its start (crt0.s) and its music is built from the sources
 * of Mario Bros. (src/mario_bros, with BATTLE_PROGRAM defined). The frame of a linked battle is the one of link_game.c
 * there, where it stands next to the one of the classic game. */

#include "agb/libagbsyscall.h"
#include "mario_bros/battle_draw.h"
#include "mario_bros/battle_play.h"
#include "mario_bros/battle_result.h"
#include "mario_bros/link.h"
#include "mario_bros/link_game.h"
#include "mario_bros/link_menu.h"
#include "mario_bros/link_start.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/pause.h"
#include "mario_bros/scroll.h"
#include "mario_bros/song.h"
#include "struct/reset_info.h"
#include "struct/sio_multi_cnt.h"

struct MbMain gMb;
MbFn *gIrqHandlerTable[14]; /* the interrupt handler of crt0.s looks here */

u8 gMbGameKind;
u8 gMbPlayerCount;
u8 gMbNoCartridge;
u8 gMbFigureMask;

u16 gMbLinkWordOut[LINK_WORD_COUNT];
u32 gMbLinkResult;

#define LINK_TIMEOUT  0xFFFE /* how often a console asks for the packets before it gives up */
#define PALETTE_ERROR 14

MbFn *const gIrqHandlers[14] = {
#include "data/mario_bros_battle/main/gIrqHandlers.inc"
};

const struct MbOam gOamEmptyEntry = {
#include "data/mario_bros_battle/main/gOamEmptyEntry.inc"
};

/* "E", "R" and "O" */
const u8 gLinkErrorTilesUpper[3 * 32] = {
#include "data/mario_bros_battle/main/gLinkErrorTilesUpper.inc"
};

const u8 gLinkErrorTilesLower[3 * 32] = {
#include "data/mario_bros_battle/main/gLinkErrorTilesLower.inc"
};

const u8 gLinkErrorLetters[5] = {
#include "data/mario_bros_battle/main/gLinkErrorLetters.inc"
};

/* gMb.stage */
MbFn *const gLinkBattleStageTable[3] = {
#include "data/mario_bros_battle/main/gLinkBattleStageTable.inc"
};

/* ==========================================================================
 * Start, interrupts and keys
 * ========================================================================== */

void mb_link_game_main(void)
{
    mb_link_game_init();
    DmaCopy32(3, gIrqHandlers, gIrqHandlerTable, sizeof(gIrqHandlerTable));
    mb_link_battle_loop();
}

void mb_link_vblank_handler(void)
{
    if (!gMb.soundStopped)
        m4a_sound_vsync();

    if (gMb.soundPending)
    {
        m4a_sound_vsync_off();
        gMb.soundPending = false;
    }

    mb_bg_scroll_to_regs();

    if (gMb.bldcnt)
    {
        REG_BLDCNT = gMb.bldcnt;
        REG_BLDALPHA = gMb.bldalpha;
        REG_BLDY = gMb.bldy;
    }

    REG_IF = gMb.vblankFlag = 1;
}

void mb_update_keys(void)
{
    u16 keys = ~REG_KEYINPUT;

    gMb.pressedKeys = keys & ~gMb.heldKeys;
    gMb.heldKeys = keys;
}

/* The handler of all interrupts that do not come */
void mb_link_irq_nop(void) {}

/* Prepares the battle: the memory is cleared, but not the tiles of the background, which are there already. The player
 * count and the options come from the parameters that the parent wrote into the program it sent. */
void mb_link_game_init(void)
{
    u16 options;
    u8 i;

    DmaFill32(3, 0, IWRAM_START, 0x7C00);
    DmaFill16(3, 0, BG_PLTT, 0x400);
    DmaFill16(3, 0, VRAM + 0x2800, 0xD800);

    /* the registers are reset, and the interrupt handler goes to RAM */
    register_ram_reset(RESET_SIO_REGS);
    DmaCopy16(3, mb_irq_handler, gMb.irqHandlerCode, sizeof(gMb.irqHandlerCode));
    INTR_VECTOR = gMb.irqHandlerCode;

    /* the sprites are cleared */
    DmaFill32(3, 0, OAM, 0x400);
    mb_heap_init(&gMb.heap, 0x3800);

    /* a new game */
    gMb.game = mb_heap_alloc(&gMb.heap, sizeof(struct MbGame));
    gMb.game->powShake = 0;
    gMb.palRequest = 0;
    gMb.pause = PAUSE_OFF;
    gMb.game->redrawPanel = false;
    gMb.game->unused28_7 = 0;
    gMb.game->unused29 = 0;

    /* the stage counters start at zero */
    gMb.game->targetsLeft = 0;
    gMb.game->sceneNumber = 0;
    gMb.game->timer = 0;
    gMb.level = 0;
    gMb.game->playerMax = 0;
    gMb.game->localPlayer = 0;

    gMb.game->tilesLoaded = false;
    gMb.game->wins[0] = 0;
    gMb.game->wins[1] = 0;
    gMb.game->wins[2] = 0;
    gMb.game->wins[3] = 0;
    gMb.game->hasCoins = gMb.game->coinFrame = gMb.game->coinTimer = 0;
    gMb.game->waterFrame = gMb.game->waterTimer = 0;
    gMb.game->bonusCoins = 0;

    gMb.game->findOverlap = NULL;
    gMb.game->tileKindAt = NULL;
    gMb.game->findHitActor = NULL;
    gMb.game->drawSprite = NULL;
    gMb.game->drawPlayer = NULL;
    gMb.game->stageTitle = NULL;
    gMb.game->result = NULL;

    /* the game starts at its first stage */
    gMb.phase = 0;
    gMb.stage = LINK_STAGE_START;
    gMb.soundStopped = false;

    gMbLinkResult = 0;
    gMbLinkState = GAME_LINK_NONE;
    gMbPlayerCount = BOOT_FLAGS & BOOT_FLAG_PLAYERS;
    gMb.game->playerMax = gMbPlayerCount - 1;
    gMbNoCartridge = true;
    gMbGameKind = GAME_BATTLE;

    /* each player's handicap takes three bits of the options; the level and the fireballs are the last ones */
    options = BOOT_OPTIONS;

    for (i = 0; i < gMbPlayerCount; i++)
        gMb.game->handicaps[i] = (options >> (9 - i * 3)) & 7;

    gMb.game->battleLevel = (options & (3 << BOOT_OPTION_LEVEL_SHIFT)) >> BOOT_OPTION_LEVEL_SHIFT;
    gMb.game->battleFireballs = (options & (1 << BOOT_OPTION_FIREBALLS_SHIFT)) >> BOOT_OPTION_FIREBALLS_SHIFT;

    m4a_sound_init();
}

void mb_fill_oam_shadow(void)
{
    s32 i;

    for (i = 0; i < 128; i += 2)
    {
        gMb.oam[i] = gOamEmptyEntry;
        gMb.oam[i + 1] = gOamEmptyEntry;
    }
}

/* ==========================================================================
 * Restart and the ERROR screen
 * ========================================================================== */

/* Restarts the console, which goes back to the title of the game; a record of the linked games does not
 * count. */
void mb_link_restart(void)
{
    RESET_TOP_SCORE = 0;
    RESET_TOP_LEVEL = 0;
    RESET_FLAGS = (RESET_FLAGS & ~RESET_BOOT_MODE) | BOOT_RESTARTED;
    soft_reset(RESET_PALETTE | RESET_VRAM | RESET_OAM | RESET_REGS);
}

/* "ERROR": a key restarts the console; without the cartridge it has to be switched off. */
void mb_link_lost_step(void)
{
    u8 i;

    for (i = 0; i < 5; i++)
    {
        struct MbOam *oam = &gMb.oam[gMb.oamCount++];

        oam->y = 72;
        oam->shape = OAM_SHAPE_TALL;
        oam->x = 100 + i * 8;
        oam->size = 0;
        oam->tile = gLinkErrorLetters[i];
        oam->palette = PALETTE_ERROR;
    }

    if (!gMbNoCartridge && (gMb.pressedKeys & (A_BUTTON | B_BUTTON | START_BUTTON)))
        mb_link_restart();
}

/* ==========================================================================
 * The battle
 * ========================================================================== */

/* Whether Start pauses the battle now, or A when it is already paused */
u8 mb_link_battle_can_pause(u16 keys)
{
    u8 phase = gMb.phase;
    u8 i;

    if (!(keys & START_BUTTON) && (!(keys & A_BUTTON) || !gMb.pause))
        return false;
    if (gMb.stage != STAGE_GAME || phase != BATTLE_PLAY)
        return false;

    for (i = 0; i < gMbPlayerCount; i++)
    {
        if (gMb.players[i]->signFalls)
            return false;
    }

    return true;
}

/* The others do not answer any more: stops the game and shows "ERROR". */
void mb_link_lost(void)
{
    u8 i;

    gMbLinkState = GAME_LINK_LOST;
    gMbLink.state = 0;

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        gMb.playerKeys[i][KEYS_PRESSED] = 0;
        gMb.playerKeys[i][KEYS_HELD] = 0;
    }

    gMb.dispcnt &= ~(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON);
    REG_DISPCNT = 0;
    gMb.pause = PAUSE_OFF;
    mb_fill_oam_shadow();
    gMb.oamCount = 0;
    gMb.oamTail = 111;

    CpuCopy32(gLinkErrorTilesUpper, OBJ_TILES(0), sizeof(gLinkErrorTilesUpper));
    CpuCopy32(gLinkErrorTilesLower, OBJ_TILES(0x20), sizeof(gLinkErrorTilesLower));
    CpuCopy32(&gBattleObjPalette[PALETTE_ERROR * 16], (void *)(OBJ_PLTT + PALETTE_ERROR * 0x20), 0x20);

    m4a_mplay_all_stop();
    gMb.stage = LINK_STAGE_LOST;
    REG_DISPCNT = gMb.dispcnt;
}

/* A battle over the link cable */
void mb_link_battle_loop(void)
{
    MbFn *program = mb_crt0_start;

    while (1)
    {
        u16 pressedKeys;
        u16 heldKeys;
        u16 keys;
        u16 held;
        u8 i;

        /* the keys of all consoles come in */
        mb_update_keys();

        switch (gMbLinkState)
        {
        case GAME_LINK_READY:
            gMbLinkWordOut[0] = LINK_WORD_READY;
            gMbLinkResult = mb_link_main(gMbLinkWordOut, gMbPartnerWords);
            gMb.playerKeys[gMb.game->localPlayer][KEYS_PRESSED] = gMb.pressedKeys;
            gMb.playerKeys[gMb.game->localPlayer][KEYS_HELD] = gMb.heldKeys;
            break;

        case GAME_LINK_BEGIN:
            gMbLinkWordOut[0] = LINK_WORD_BEGIN;
            gMbLinkResult = mb_link_main(gMbLinkWordOut, gMbPartnerWords);
            gMb.playerKeys[gMb.game->localPlayer][KEYS_PRESSED] = gMb.pressedKeys;
            gMb.playerKeys[gMb.game->localPlayer][KEYS_HELD] = gMb.heldKeys;
            break;

        case GAME_LINK_KEYS:
            gMbLinkWordOut[0] = gMb.heldKeys + 1;
            gMbLinkResult = mb_link_main(gMbLinkWordOut, gMbPartnerWords);

            for (i = 0; i < PLAYER_COUNT; i++)
            {
                if (gMbLinkResult & (1 << i))
                    gMbPartnerWords[i]--;

                gMb.playerKeys[i][KEYS_PRESSED] =
                    gMbPartnerWords[i] & (gMbPartnerWords[i] ^ gMb.playerKeys[i][KEYS_HELD]);
                gMb.playerKeys[i][KEYS_HELD] = gMbPartnerWords[i];
            }

            break;

        case GAME_LINK_LOST:
            break;

        default:
            gMb.playerKeys[gMb.game->localPlayer][KEYS_PRESSED] = gMb.pressedKeys;
            gMb.playerKeys[gMb.game->localPlayer][KEYS_HELD] = gMb.heldKeys;
            break;
        }

        pressedKeys = gMb.pressedKeys;
        heldKeys = gMb.heldKeys;
        keys = 0;
        for (i = 0; i < gMbPlayerCount; i++)
            keys |= gMb.playerKeys[i][KEYS_PRESSED];

        held = 0; /* never read */
        for (i = 0; i < gMbPlayerCount; i++)
            held |= gMb.playerKeys[i][KEYS_HELD];

        /* A, B, Select and Start held together restart the machine */
        if (!gMb.resetLocked)
        {
            for (i = 0; i < gMbPlayerCount; i++)
            {
                if ((gMb.playerKeys[i][KEYS_HELD] & KEYS_ALL) ==
                    (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON))
                {
                    /* with a cartridge the link is restarted; without one the program is started */
                    if (!gMbNoCartridge)
                    {
                        mb_link_restart();
                    }
                    else
                    {
                        m4a_sound_vsync_off();
                        register_ram_reset(RESET_SIO_REGS);
                        REG_IME = 0;
                        REG_IF = IRQ_ALL;
                        REG_DISPCNT = DISPCNT_FORCED_BLANK;
                        program();
                    }

                    return;
                }
            }
        }

        mb_fill_oam_shadow();
        gMb.oamCount = 0;
        gMb.oamTail = 111;

        if (gMb.pause)
        {
            mb_pause_menu(keys);

            if (keys & (A_BUTTON | START_BUTTON))
            {
                if (gMb.pause == PAUSE_QUIT)
                {
                    gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
                    gMb.phase = BATTLE_NEXT_ROUND;
                    mb_battle_reset();
                }

                gMb.pause = PAUSE_OFF;
                gMb.game->frozen = false;
                m4a_song_start(SONG_PAUSE);
                m4a_mplay_volume_control(&gMPlayMusic, MUSIC_TRACKS, MUSIC_VOLUME_FULL);
            }
        }
        else
        {
            gMb.frameCounter++;
            gLinkBattleStageTable[gMb.stage]();

            /* Start pauses the battle; the music gets quiet */
            if (mb_link_battle_can_pause(keys) == true)
            {
                gMb.pause = PAUSE_CONTINUE;
                gMb.game->frozen = true;
                m4a_song_start(SONG_PAUSE);
                m4a_mplay_volume_control(&gMPlayMusic, MUSIC_TRACKS, MUSIC_VOLUME_LOW);
            }
        }

        gMb.pressedKeys = pressedKeys;
        gMb.heldKeys = heldKeys;
        CpuCopy32(gMb.oam, (void *)OAM, sizeof(gMb.oam));

        if (gMb.palRequest)
        {
            if (gMb.palRequest & PAL_REQUEST_BG)
                CpuCopy16(gMb.bgPalette, (void *)BG_PLTT, sizeof(gMb.bgPalette));
            if (gMb.palRequest & PAL_REQUEST_OBJ)
                CpuCopy16(gMb.objPalette, (void *)OBJ_PLTT, sizeof(gMb.objPalette));

            gMb.palRequest = 0;
        }

        /* the vertical blank interrupt is off while the sound runs */
        REG_IE &= ~IRQ_VBLANK;
        if (!gMb.soundStopped)
            m4a_sound_main();

        REG_IE |= IRQ_VBLANK;

        if (!gMbLink.state)
        {
            gMb.vblankFlag &= ~1;

            while (1)
            {
                if (gMb.vblankFlag & 1)
                    break;
            }

            gMb.vblankFlag &= ~1;
        }
        else
        {
            struct MbLinkPacket *packet;
            u16 ie;
            u8 all;
            u32 tries;

            if (gMbLink.type == SIO_MULTI_SD)
            {
                /* The parent waits for the packets of the others and starts the next transfer with the
                 * VBlank. */
                tries = 0;

                while (1)
                {
                    all = true;

                    for (i = 1; i < gMbPlayerCount; i++)
                    {
                        if (!gMbLink.complete[i] || gMbLink.recvCount[i] < 2)
                            all = false;
                    }

                    if (all)
                        break;

                    if (++tries > LINK_TIMEOUT)
                    {
                        mb_link_lost();
                        break;
                    }
                }

                gMb.vblankFlag &= ~1;

                while (1)
                {
                    if (gMb.vblankFlag & 1)
                        break;
                }

                gMb.vblankFlag &= ~1;
                REG_TM3CNT &= ~(TIMER_ENABLE << 16);
                REG_IF = IRQ_SERIAL | IRQ_TIMER3;
                REG_TM3CNT = LINK_TIMER;
            }
            else
            {
                /* a child waits for the packets of the others */
                tries = 0;

                while (1)
                {
                    all = true;

                    for (i = 0; i < gMbPlayerCount; i++)
                    {
                        if (gMbLink.recvCount[i] < 2)
                            all = false;
                    }

                    if (all)
                        break;

                    if (++tries > LINK_TIMEOUT)
                    {
                        mb_link_lost();
                        break;
                    }
                }
            }

            /* LINK_WORD_END follows; all have to send it. */
            gMbLink.sendCount = 3;
            tries = 0;

            while (1)
            {
                all = true;

                for (i = 0; i < gMbPlayerCount; i++)
                {
                    if (!gMbLink.complete[i])
                        all = false;
                }

                if (all || gMbLinkState == GAME_LINK_LOST)
                    break;

                if (++tries > LINK_TIMEOUT)
                {
                    mb_link_lost();
                    break;
                }
            }

            /* What was received goes to the game, and the packet with the new keys is sent. */
            ie = REG_IE;
            REG_IE &= ~(IRQ_SERIAL | IRQ_TIMER3);
            packet = gMbLink.currentSend;
            gMbLink.currentSend = gMbLink.nextSend;
            gMbLink.nextSend = packet;
            gMbLink.sendCount = -1;

            for (i = 0; i < LINK_PLAYERS_MAX; i++)
            {
                packet = gMbLink.checkRecv[i];
                gMbLink.checkRecv[i] = gMbLink.currentRecv[i];
                gMbLink.currentRecv[i] = packet;
                gMbLink.recvCount[i] = -1;
                gMbLink.joined[i] = false;
                gMbLink.complete[i] = false;
            }

            REG_IE = ie;
        }

        /* the coins and the water are animated */
        mb_anim_coins();
        mb_anim_water();
    }
}
