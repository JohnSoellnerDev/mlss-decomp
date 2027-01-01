/* The frame of Mario Bros.: start, main loop, VBlank interrupt, keys, sleep and restart */

#include "mario_bros/battle_draw.h"
#include "mario_bros/classic.h"
#include "mario_bros/main.h"
#include "agb/libagbsyscall.h"
#include "mario_bros/link.h"
#include "mario_bros/score_panel.h"
#include "mario_bros/song.h"
#include "mario_bros/m4a.h"
#include "mario_bros/pause.h"
#include "mario_bros/player_states.h"
#include "struct/reset_info.h"
#include "mario_bros/link_menu.h"

struct MbMain gMb;
MbFn *gIrqHandlerTable[14]; /* the interrupt handlers of crt0.s look here */

u8 gMbGameKind;
u8 gMbPlayerCount;
u8 gMbNoCartridge;
u8 gMbFigureMask;

MbFn *const gIrqHandlers[14] = {
#include "data/mario_bros/main/gIrqHandlers.inc"
};

/* MbMain.stage */
MbFn *const gStageHandlerTable[] = {
#include "data/mario_bros/main/gStageHandlerTable.inc"
};

/* MbMain.mainPhase */
MbFn *const gMainPhaseTable[] = {
#include "data/mario_bros/main/gMainPhaseTable.inc"
};

/* Tables of the program */
MbFn *const gVblankCallbackTable[] = {
#include "data/mario_bros/main/gVblankCallbackTable.inc"
};

const struct MbOam gOamEmptyEntry = {
#include "data/mario_bros/main/gOamEmptyEntry.inc"
};

/* MbMain.dispatchStep */
MbFn *const gDispatchStepTable[] = {
#include "data/mario_bros/main/gDispatchStepTable.inc"
};

/* Restarts the console, which goes back to the title of the game; passes the record on to it. */
void mb_soft_reset(void)
{
    RESET_TOP_SCORE = gMb.topScore;
    RESET_TOP_LEVEL = gMb.topLevel;
    RESET_FLAGS = (RESET_FLAGS & ~RESET_BOOT_MODE) | BOOT_RESTARTED;
    soft_reset(RESET_REGS | RESET_OAM | RESET_VRAM | RESET_PALETTE);
}

/* The main phase of the game: one frame, or the pause */
void mb_main_step(void)
{
    u16 keys = gMb.pressedKeys;

    /* the sprite list is built again from the start */
    mb_fill_oam_shadow();
    gMb.oamCount = 0;
    gMb.oamTail = 111;

    /* the pause menu runs alone while the game is paused */
    if (gMb.pause)
    {
        mb_pause_menu(keys);

        /* A or Start chooses the entry that is marked */
        if (keys == A_BUTTON || keys == START_BUTTON)
        {
            /* quit leaves the classic game */
            if (gMb.pause == PAUSE_QUIT)
            {
                mb_classic_leave();
                if (gMb.game->playerMax)
                    gMb.game->playersOver = 0;
            }

            /* back to the game: the panel and the music come back */
            gMb.pause = PAUSE_OFF;
            gMb.game->frozen = false;
            gMb.game->redrawPanel = true;
            mb_redraw_panel();
            m4a_song_start(SONG_PAUSE);
            m4a_mplay_volume_control(&gMPlayMusic, MUSIC_TRACKS, MUSIC_VOLUME_FULL);
        }

        return;
    }

    /* Start pauses the classic game: the music gets quiet */
    if (gMb.stage == STAGE_GAME && gMb.phase == CLASSIC_PLAY && (keys & START_BUTTON))
    {
        gMb.pause = PAUSE_CONTINUE;
        gMb.game->frozen = true;
        gMb.game->redrawPanel = true;
        mb_redraw_panel();
        m4a_song_start(SONG_PAUSE);
        m4a_mplay_volume_control(&gMPlayMusic, MUSIC_TRACKS, MUSIC_VOLUME_LOW);
    }

    /* the current stage runs its frame */
    gStageHandlerTable[gMb.stage]();

    /* while the game runs, the coins, the field and the water move on */
    if (gMb.stage == STAGE_GAME && gMb.mainPhase == MAIN_PHASE_RUN)
    {
        mb_anim_coins();
        mb_field_anim_step();
        mb_anim_water();
    }
}

/* L + R + Select puts the console to sleep once they are released, and so do 60 seconds without a key; both
 * have to be switched on in the options of the game. */
void mb_sleep_control(void)
{
    /* locked: no sleep, and the sleep state is cleared */
    if (gMb.sleepLocked)
    {
        gMb.sleepState = SLEEP_NONE;
        return;
    }

    /* while the state is negative, it counts up and nothing else happens */
    if (gMb.sleepState < 0)
    {
        gMb.sleepState++;
        return;
    }

    /* after waking up: Select and Start are forgotten once all keys are let go */
    if (gMb.sleepState == SLEEP_WOKEN)
    {
        if (gMb.heldKeys & KEYS_ALL)
            return;

        gMb.pressedKeys &= ~(SELECT_BUTTON | START_BUTTON);
        gMb.heldKeys &= ~(SELECT_BUTTON | START_BUTTON);
        gMb.sleepState = SLEEP_NONE;
    }

    /* sleep: the screen goes dark until the keys wake the console */
    if (gMb.sleepState == SLEEP_NOW)
    {
        vu16 ie = REG_IE;

        REG_DISPCNT = DISPCNT_FORCED_BLANK;
        REG_KEYCNT = KEY_IRQ_ALL | L_BUTTON | R_BUTTON | SELECT_BUTTON;
        REG_IE = IRQ_KEYPAD | IRQ_GAMEPAK;
        sound_bias_off();
        SystemCall(3); /* Stop */
        sound_bias_on();

        gMb.heldKeys = 0;
        gMb.pressedKeys = 0;
        REG_IE = ie;
        REG_KEYCNT = 0;
        REG_DISPCNT = gMb.dispcnt;

        gMb.sleepState = SLEEP_WOKEN;
        gMb.idleFrames = 0;
    }

    /* the sleep starts once the keys are let go */
    if (gMb.sleepState == SLEEP_KEYS_DOWN)
    {
        if (gMb.heldKeys & KEYS_ALL)
            return;

        gMb.sleepState = SLEEP_NOW;
    }

    /* L, R and Select held together: the sleep starts when they are let go */
    if ((RESET_SLEEP_OPTIONS & SLEEP_OPTION_KEYS) && gMb.sleepState == SLEEP_NONE)
    {
        if ((gMb.heldKeys & KEYS_ALL) == (L_BUTTON | R_BUTTON | SELECT_BUTTON))
        {
            gMb.sleepState = SLEEP_KEYS_DOWN;
            return;
        }

        gMb.sleepState = SLEEP_NONE;
    }

    /* no key for 60 seconds: the console goes to sleep */
    if (RESET_SLEEP_OPTIONS & SLEEP_OPTION_IDLE)
    {
        if (gMb.heldKeys & KEYS_ALL)
        {
            gMb.idleFrames = 0;
        }
        else
        {
            gMb.idleFrames++;
            if (gMb.idleFrames >= 60 * 60)
                gMb.sleepState = SLEEP_NOW;
        }
    }
}

/* The start of the program: the hardware is set up, then one frame runs per loop until a soft reset. */
void mb_agb_main(void)
{
    /* the work RAM is cleared, then the heap is set up */
    DmaFill32(3, 0, IWRAM_START, 0x7C00);
    mb_heap_init(&gMb.heap, 0x3800);

    /* the interrupt code and its handler table are copied into RAM */
    CpuCopy16(mb_irq_handler, gMb.irqHandlerCode, sizeof(gMb.irqHandlerCode));
    CpuCopy16(gIrqHandlers, gIrqHandlerTable, sizeof(gIrqHandlerTable));
    INTR_VECTOR = gMb.irqHandlerCode;
    REG_WAITCNT = WAITCNT_PREFETCH | WAITCNT_ROM_3_1;
    m4a_sound_init();

    /* interrupts on: vertical blank, the link cable and the cartridge */
    gMb.ie = IRQ_VBLANK | IRQ_SERIAL | IRQ_GAMEPAK;
    gMb.dispstat = DISPSTAT_VBLANK_IRQ;
    REG_DISPSTAT = DISPSTAT_VBLANK_IRQ;
    REG_IE = gMb.ie;
    REG_BLDCNT = gMb.bldcnt;

    /* the first phase is the setup; reset and sleep stay locked */
    gMb.mainPhase = MAIN_PHASE_SETUP;
    gMb.resetLocked = true;
    gMb.sleepLocked = true;

    /* the link cable runs in multi-player mode at 115200 bits per second */
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT |= SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_SIOMLT_SEND = 0xFEFE;
    gMbLinkState = LINK_STATE_OFF;
    gMb.language = RESET_LANGUAGE;
    REG_IME = 1;

    /* one loop per frame: the keys, the phase, then the wait for the vertical blank */
    while (1)
    {
        mb_update_keys();
        mb_shift_bit_row();

        /* A + B + Select + Start together: soft reset */
        if (!gMb.resetLocked &&
            (gMb.heldKeys & KEYS_ALL) == (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON))
        {
            mb_soft_reset();
            return;
        }

        /* the sleep check runs before the phase of this frame */
        mb_sleep_control();
        gMainPhaseTable[gMb.mainPhase]();
        gMb.vblankMissed = 0;
        gMb.vblankFlag &= ~1;

        /* the loop waits until the vertical blank interrupt has set the flag */
        while (1)
        {
            if (gMb.vblankFlag & 1)
                break;
        }

        gMb.vblankFlag &= ~1;
    }
}

/* The bytes of WININ and WINOUT, one for each window */
#define REG_WININ_WIN0     (*(vu8 *)REG_ADDR_WININ)
#define REG_WININ_WIN1     (*(vu8 *)(REG_ADDR_WININ + 1))
#define REG_WINOUT_OUTSIDE (*(vu8 *)REG_ADDR_WINOUT)

/* VBlank: the sprites, the palettes and the registers of the screen. BG0 follows BG1. */
void mb_io_flush_main(void)
{
    /* the vertical blank was missed: the screen is not written */
    if (gMb.vblankMissed)
        return;

    gMb.frameCounter++;
    CpuFastCopy(gMb.oam, (void *)OAM, sizeof(gMb.oam));

    /* new colors are copied only when they were asked for */
    if (gMb.palRequest)
    {
        if (gMb.palRequest & PAL_REQUEST_BG)
            DmaCopy16(3, gMb.bgPalette, BG_PLTT, sizeof(gMb.bgPalette));
        if (gMb.palRequest & PAL_REQUEST_OBJ)
            DmaCopy16(3, gMb.objPalette, OBJ_PLTT, sizeof(gMb.objPalette));

        gMb.palRequest = 0;
    }

    /* the screen registers are written from the copies in RAM */
    REG_IE = gMb.ie;
    REG_DISPSTAT = gMb.dispstat;
    REG_DISPCNT = gMb.dispcnt;
    REG_BG0CNT = gMb.bg0cnt;
    REG_BG1CNT = gMb.bg1cnt;
    REG_BG2CNT = gMb.bg2cnt;
    REG_BG3CNT = gMb.bg3cnt;

    REG_BLDCNT = gMb.bldcnt;
    REG_BLDALPHA = gMb.bldalpha;
    REG_BLDY = gMb.bldy;
    REG_WIN0H = gMb.win0h;
    REG_WIN0V = gMb.win0v;
    REG_WIN1H = gMb.win1h;

    REG_WIN1V = gMb.win1v;
    REG_WININ_WIN0 = gMb.winin0;
    REG_WININ_WIN1 = gMb.winin1;
    REG_WINOUT = gMb.winout;
    REG_MOSAIC = gMb.mosaic;
    REG_BG0HOFS = gMb.scroll[1].x;
    REG_BG0VOFS = gMb.scroll[1].y;

    REG_BG1HOFS = gMb.scroll[1].x;
    REG_BG1VOFS = gMb.scroll[1].y;
    REG_BG2HOFS = gMb.scroll[2].x;
    REG_BG2VOFS = gMb.scroll[2].y;
    REG_BG3HOFS = gMb.scroll[3].x;
    REG_BG3VOFS = gMb.scroll[3].y;
}

/* The same for the screens before the game, where every background has its own position */
void mb_io_flush_alt(void)
{
    if (gMb.vblankMissed)
        return;

    gMb.frameCounter++;
    DmaCopy32(3, gMb.oam, OAM, sizeof(gMb.oam));

    if (gMb.palRequest)
    {
        if (gMb.palRequest & PAL_REQUEST_BG)
            DmaCopy16(3, gMb.bgPalette, BG_PLTT, sizeof(gMb.bgPalette));
        if (gMb.palRequest & PAL_REQUEST_OBJ)
            DmaCopy16(3, gMb.objPalette, OBJ_PLTT, sizeof(gMb.objPalette));

        gMb.palRequest = 0;
    }

    /* every background has its own scroll position */
    REG_BG0HOFS = gMb.scroll[0].x;
    REG_BG0VOFS = gMb.scroll[0].y;
    REG_BG1HOFS = gMb.scroll[1].x;
    REG_BG1VOFS = gMb.scroll[1].y;
    REG_BG2HOFS = gMb.scroll[2].x;
    REG_BG2VOFS = gMb.scroll[2].y;

    REG_BG3HOFS = gMb.scroll[3].x;
    REG_BG3VOFS = gMb.scroll[3].y;
    REG_IE = gMb.ie;
    REG_DISPSTAT = gMb.dispstat;
    REG_DISPCNT = gMb.dispcnt;
    REG_BG0CNT = gMb.bg0cnt;

    REG_BG1CNT = gMb.bg1cnt;
    REG_BG2CNT = gMb.bg2cnt;
    REG_BG3CNT = gMb.bg3cnt;
    REG_BLDCNT = gMb.bldcnt;
    REG_BLDALPHA = gMb.bldalpha;
    REG_BLDY = gMb.bldy;

    /* the windows: their edges and which layers they show */
    REG_WIN0H = gMb.win0h;
    REG_WIN0V = gMb.win0v;
    REG_WIN1H = gMb.win1h;
    REG_WIN1V = gMb.win1v;
    REG_WININ_WIN0 = gMb.winin0;
    REG_WININ_WIN1 = gMb.winin1;
    REG_WINOUT_OUTSIDE = gMb.winout; /* the object window is not set */
}

void mb_vblank_handler(void)
{
    if (!gMb.vsyncOff)
        m4a_sound_vsync();

    if (gMb.soundPending)
    {
        m4a_sound_vsync_off();
        gMb.soundPending = false;
    }

    gVblankCallbackTable[gMb.vblankCallback]();
    gMb.vblankMissed = 1;
    REG_IF = IRQ_VBLANK;
    gMb.vblankFlag = 1;

    if (!gMb.soundStopped)
        m4a_sound_main();
}

void mb_hblank_handler(void) {}

void mb_vcount_handler(void) {}

/* The handler of all interrupts that do not come */
void mb_irq_nop(void) {}

void mb_update_keys(void)
{
    u16 keys = ~REG_KEYINPUT;

    gMb.pressedKeys = keys & ~gMb.heldKeys;
    gMb.heldKeys = keys;
}

void mb_fill_oam_shadow(void)
{
    struct MbOam empty = gOamEmptyEntry;
    struct MbOam *oam = gMb.oam;
    struct MbOam *end = gMb.oam + 128;

    while (oam < end)
    {
        *oam++ = empty;
        *oam++ = empty;
        *oam++ = empty;
        *oam++ = empty;
        *oam++ = empty;
        *oam++ = empty;
        *oam++ = empty;
        *oam++ = empty;
    }
}

void mb_reset_io_shadow(void)
{
    gMb.ie = IRQ_VBLANK | IRQ_SERIAL | IRQ_GAMEPAK;
    gMb.dispstat = DISPSTAT_VBLANK_IRQ;
    gMb.bldcnt = 0;
    gMb.winin0 = 0;
    gMb.winin1 = 0;
    gMb.winout = 0;
    gMb.bldalpha = 0;
    gMb.bldy = 0;
    gMb.pause = PAUSE_OFF;
}

void mb_setup_screen(void)
{
    REG_BLDY = gMb.bldy = 16;
    REG_BLDCNT = gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    CpuFill16(0xF8, (void *)VRAM, 0x18000);
    CpuFill16(0xFC, BG_MAP(15), 0x2000);
    mb_reset_io_shadow();
    mb_fill_oam_shadow();

    CpuFill16(0x7FFF, gMb.bgPalette, sizeof(gMb.bgPalette));
    CpuFill16(0x7FFF, gMb.objPalette, sizeof(gMb.objPalette));
    gMb.palRequest = PAL_REQUEST_BG | PAL_REQUEST_OBJ;
    gMb.dispcnt = 0;
    gMb.frameCounter = 0;

    gMb.dispatchStep++;
    gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    gMb.bldy = 0;
}

void mb_fade_tick(void)
{
    if (++gMb.bldy > 15)
    {
        gMb.bldy = 16;
        gMb.phase = 0;
        gMb.mainPhase = MAIN_PHASE_RUN;
        gMb.stage = STAGE_TITLE;
        gMb.topScore = RESET_TOP_SCORE;
        gMb.topLevel = RESET_TOP_LEVEL;
        RESET_FLAGS = (RESET_FLAGS & ~RESET_BOOT_MODE) | BOOT_RESTARTED;

        m4a_sound_vsync_off();
        gMb.resetLocked = false;
        gMb.sleepLocked = false;
    }
}

void mb_dispatch_stage(void)
{
    gDispatchStepTable[gMb.dispatchStep]();
}

/* Moves the 152 bits of gMb.random by one; the new bit is the difference of two of them. */
u8 mb_shift_bit_row(void)
{
    u8 *bits = gMb.random;
    u8 bit;
    u8 carry;
    u8 i;
    u8 old;

    old = bits[0] & 2;
    bit = old ^ (bits[1] & 2);
    carry = bit ? 0x80 : 0;

    for (i = 0; i < 19; i++)
    {
        old = bits[i];
        bits[i] = carry | (old >> 1);
        carry = (old & 1) ? 0x80 : 0;
    }

    return bit;
}
