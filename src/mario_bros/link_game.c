/* A game over the link cable: a program of its own that the link menu starts, on consoles without the
 * cartridge from RAM. All consoles run the same game: in every frame they exchange the keys, wait for each
 * other and then go on. */

#include "mario_bros/link_game.h"
#include "agb/libagbsyscall.h"
#include "mario_bros/battle_draw.h"
#include "mario_bros/battle_result.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/link.h"
#include "mario_bros/link_menu.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/pause.h"
#include "mario_bros/scene.h"
#include "mario_bros/score_panel.h"
#include "mario_bros/scroll.h"
#include "mario_bros/song.h"
#include "struct/reset_info.h"
#include "struct/sio_multi_cnt.h"
#include "mario_bros/battle_play.h"
#include "mario_bros/link_start.h"

u16 gMbLinkWordOut[LINK_WORD_COUNT];
u32 gMbLinkResult;

#define LINK_TIMEOUT         0xFFFE /* how often a console asks for the packets before it gives up */
#define PALETTE_ERROR        14
#define BOOT_PROGRAM_RESTART ((MbFn *)0x02005800) /* the program for consoles without the cartridge, in RAM */

/* ==========================================================================
 * Setting up the program
 * ========================================================================== */

MbFn *const gLinkGameIrqHandlers[14] = {
#include "data/mario_bros/link_game/gLinkGameIrqHandlers.inc"
};

/* gMb.stage */
MbFn *const gLinkClassicStageTable[3] = {
#include "data/mario_bros/link_game/gLinkClassicStageTable.inc"
};

/* "E", "R" and "O" */
const u8 gLinkErrorTilesUpper[3 * 32] = {
#include "data/mario_bros/link_game/gLinkErrorTilesUpper.inc"
};

const u8 gLinkErrorTilesLower[3 * 32] = {
#include "data/mario_bros/link_game/gLinkErrorTilesLower.inc"
};

const u8 gLinkErrorLetters[5] = {
#include "data/mario_bros/link_game/gLinkErrorLetters.inc"
};

MbFn *const gLinkBattleStageTable[3] = {
#include "data/mario_bros/link_game/gLinkBattleStageTable.inc"
};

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

/* The handler of all interrupts that do not come */
void mb_link_irq_nop(void) {}

/* Prepares a link game. The memory is cleared, the game is reset, and the player count, the game kind and
 * the battle options are read from the boot data. */
void mb_link_game_init(void)
{
    DmaFill32(3, 0, IWRAM_START, 0x7C00);
    DmaFill16(3, 0, VRAM, 0x18000);
    DmaFill16(3, 0, BG_PLTT, 0x400);

    /* the registers are reset, and the interrupt handler goes to RAM */
    register_ram_reset(RESET_SIO_REGS);
    REG_WAITCNT = WAITCNT_PREFETCH | WAITCNT_ROM_3_1;
    DmaCopy16(3, mb_irq_handler_no_timers, gMb.irqHandlerCode, sizeof(gMb.irqHandlerCode));
    INTR_VECTOR = gMb.irqHandlerCode;

    /* the sprites are cleared */
    DmaFill32(3, 0, OAM, 0x400);
    mb_heap_init(&gMb.heap, 0x3800);
    mb_game_init();
    mb_reset_players();
    gMb.linkGame = true;

    /* the game starts at its first stage */
    gMb.phase = 0;
    gMb.stage = LINK_STAGE_START;
    gMb.soundStopped = false;

    /* the link state starts empty; the player count comes from the boot flags */
    gMbLinkResult = 0;
    gMbLinkState = GAME_LINK_NONE;
    gMbPlayerCount = BOOT_FLAGS & BOOT_FLAG_PLAYERS;
    gMb.game->playerMax = gMbPlayerCount - 1;
    gMbNoCartridge = false;

    /* the game kind comes from the boot flags */
    gMbGameKind = (BOOT_FLAGS & BOOT_FLAG_BATTLE) >> 5;

    /* a battle: its graphics are copied, and the options are read */
    if (gMbGameKind)
    {
        u16 options;
        u8 i;

        CpuCopy16(BOOT_BG_TILES, (void *)VRAM, 0x2800);
        CpuCopy16(BOOT_OBJ_TILES_1, OBJ_TILES(0), 0xD00);
        CpuCopy16(BOOT_OBJ_TILES_2, OBJ_TILES(0x68), 0x7300);

        options = BOOT_OPTIONS;

        /* each player's handicap takes three bits of the options */
        for (i = 0; i < gMbPlayerCount; i++)
            gMb.game->handicaps[i] = (options >> (9 - i * 3)) & 7;

        /* the level and the fireballs are the last bits of the options */
        gMb.game->battleLevel = (options & (3 << BOOT_OPTION_LEVEL_SHIFT)) >> BOOT_OPTION_LEVEL_SHIFT;
        gMb.game->battleFireballs =
            (options & (1 << BOOT_OPTION_FIREBALLS_SHIFT)) >> BOOT_OPTION_FIREBALLS_SHIFT;
    }

    /* the sound starts last */
    m4a_sound_init();
}

void mb_link_game_main(void)
{
    mb_link_game_init();
    DmaCopy32(3, gLinkGameIrqHandlers, gIrqHandlerTable, sizeof(gIrqHandlerTable));

    if (gMbGameKind == GAME_BATTLE)
        mb_link_battle_loop();
    else
        mb_link_classic_loop();
}

/* ==========================================================================
 * The classic game
 * ========================================================================== */

/* Whether Start pauses the classic game now: any player may do it who still plays. */
u8 mb_link_classic_can_pause(u16 keys)
{
    u8 state = gMb.phase;
    u8 i;

    /* only while the classic stage is being played */
    if (gMb.stage != STAGE_GAME || (state != CLASSIC_PLAY && state != CLASSIC_PLAY_ON))
        return false;

    /* a classic game: the first player who presses Start pauses, unless he is out */
    if (gMbGameKind == GAME_CLASSIC)
    {
        if (gMb.game->playerMax == 0)
        {
            if (keys & START_BUTTON)
                return true;

            return false;
        }
        else
        {
            for (i = 0; i < gMbPlayerCount; i++)
            {
                if (gMb.playerKeys[i][KEYS_PRESSED] & START_BUTTON)
                {
                    state = gMb.players[i]->state;
                    if (state == PLAYER_CONTINUE || state == PLAYER_OVER)
                        return false;

                    return true;
                }
            }

            return false;
        }
    }
    else
    {
        if (!(keys & START_BUTTON))
            return false;

        /* in a battle nobody may pause while a sign falls */
        for (i = 0; i < gMbPlayerCount; i++)
        {
            if (gMb.players[i]->signFalls)
                return false;
        }
    }

    return true;
}

/* The classic game over the link cable */
void mb_link_classic_loop(void)
{
    u32 tries = 0;

    while (1)
    {
        u16 pressedKeys;
        u16 heldKeys;
        u16 keys;
        u16 held;
        u8 i;
        u16 ie;
        struct MbLinkPacket *packet;

        /* the keys of this console and of the others are read */
        mb_update_keys();

        /* the keys of every player come in, in step with the link state */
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

            /* each player's new presses are the keys that were not held before */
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

        /* the keys of all players are put together */
        for (i = 0; i < gMbPlayerCount; i++)
            keys |= gMb.playerKeys[i][KEYS_PRESSED];

        held = 0; /* never read */
        for (i = 0; i < gMbPlayerCount; i++)
            held |= gMb.playerKeys[i][KEYS_HELD];

        /* A, B, Select and Start together clear the top score and reset the console */
        if (!gMb.resetLocked)
        {
            for (i = 0; i < gMbPlayerCount; i++)
            {
                if ((gMb.playerKeys[i][KEYS_HELD] & KEYS_ALL) ==
                    (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON))
                {
                    RESET_TOP_SCORE = 0;
                    RESET_TOP_LEVEL = 0;
                    RESET_FLAGS = (RESET_FLAGS & ~RESET_BOOT_MODE) | BOOT_RESTARTED;
                    soft_reset(RESET_PALETTE | RESET_VRAM | RESET_OAM | RESET_REGS);
                    return;
                }
            }
        }

        /* the sprites are built again for this frame */
        mb_fill_oam_shadow();
        gMb.oamCount = 0;
        gMb.oamTail = 111;

        /* paused: the pause menu is shown */
        if (gMb.pause)
        {
            mb_pause_menu(keys);
            gLinkClassicStageTable[gMb.stage]();

            /* A or Start closes the pause menu */
            if (keys & (A_BUTTON | START_BUTTON))
            {
                /* quit: the scores and lives start again, from the first stage */
                if (gMb.pause == PAUSE_QUIT)
                {
                    gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
                    gMb.phase = CLASSIC_NEXT_STAGE;
                    gMb.game->sceneNumber = SCENE_BEFORE_FIRST;
                    gMb.level = 0;
                    gMb.game->playersOver = 0;
                    gMb.game->credits = gMb.game->playerMax + 1;

                    for (i = 0; i < PLAYER_COUNT; i++)
                    {
                        gMb.game->scores[i] = 0;
                        gMb.game->scoreToLife[i] = EXTRA_LIFE_SCORE;
                        gMb.game->lives[i] = 3;
                        gMb.game->continueQueue[i] = 0;
                    }
                }

                /* the game goes on, and the music is full again */
                gMb.pause = PAUSE_OFF;
                gMb.game->frozen = false;
                gMb.game->redrawPanel = true;
                mb_redraw_panel();
                m4a_song_start(SONG_PAUSE);
                m4a_mplay_volume_control(&gMPlayMusic, MUSIC_TRACKS, MUSIC_VOLUME_FULL);
            }
        }
        else
        {
            /* the frame counter goes up while the game runs */
            gMb.frameCounter++;

            /* Start pauses the game; the music gets quiet */
            if (mb_link_classic_can_pause(keys) == true)
            {
                gMb.pause = PAUSE_CONTINUE;
                gMb.game->frozen = true;
                gMb.game->redrawPanel = true;
                mb_redraw_panel();
                m4a_song_start(SONG_PAUSE);
                m4a_mplay_volume_control(&gMPlayMusic, MUSIC_TRACKS, MUSIC_VOLUME_LOW);
            }

            /* the stage runs its step for this frame */
            gLinkClassicStageTable[gMb.stage]();
        }

        gMb.pressedKeys = pressedKeys;
        gMb.heldKeys = heldKeys;
        CpuCopy32(gMb.oam, (void *)OAM, sizeof(gMb.oam));

        /* colours are copied only when they changed */
        if (gMb.palRequest)
        {
            if (gMb.palRequest & PAL_REQUEST_BG)
                CpuCopy16(gMb.bgPalette, (void *)BG_PLTT, sizeof(gMb.bgPalette));
            if (gMb.palRequest & PAL_REQUEST_OBJ)
                CpuCopy16(gMb.objPalette, (void *)OBJ_PLTT, sizeof(gMb.objPalette));

            gMb.palRequest = 0;
        }

        /* the sound driver runs once per frame */
        if (!gMb.soundStopped)
            m4a_sound_main();

        /* without a link transfer the frame waits for the vertical blank */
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
            u8 all;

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
                /* tries goes on from the last frame */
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
        }

        /* What was received goes to the game, and the packet with the new keys is sent. */
        ie = REG_IE;
        REG_IE &= ~(IRQ_SERIAL | IRQ_TIMER3);
        packet = gMbLink.currentSend;
        gMbLink.currentSend = gMbLink.nextSend;
        gMbLink.nextSend = packet;
        gMbLink.sendCount = -1;

        /* the receive slots are swapped and cleared for the next transfer */
        for (i = 0; i < LINK_PLAYERS_MAX; i++)
        {
            packet = gMbLink.checkRecv[i];
            gMbLink.checkRecv[i] = gMbLink.currentRecv[i];
            gMbLink.currentRecv[i] = packet;
            gMbLink.recvCount[i] = -1;
            gMbLink.joined[i] = false;
            gMbLink.complete[i] = false;
        }

        /* the interrupts are back, then the coins, the field and the water are animated */
        REG_IE = ie;
        mb_anim_coins();
        mb_field_anim_step();
        mb_anim_water();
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
    MbFn *program = BOOT_PROGRAM_RESTART;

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
