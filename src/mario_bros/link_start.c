/* The start of a game over the link cable: the consoles wait until all of them are ready and begin in the
 * same frame. */

#include "mario_bros/link_start.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/link.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/screen_util.h"
#include "struct/sio_multi_cnt.h"

void mb_link_start_sound(void)
{
    REG_IE = IRQ_VBLANK;
    REG_DISPSTAT = DISPSTAT_VBLANK_IRQ;
    REG_IME = 1;
    gMb.soundPending = true;
    gMb.phase++;
}

void mb_link_start_init(void)
{
    u8 i;

    mb_stop_irqs();
    gMb.dispcnt = DISPCNT_OBJ_ON | DISPCNT_BG0_ON;
    REG_DISPCNT = gMb.dispcnt | DISPCNT_FORCED_BLANK;
    REG_BG0CNT = BGCNT_SCREENBASE(10);

    mb_reset_scroll();
    gMb.scroll[1].x = 0;
    gMb.scroll[0].x = 0;
    gMb.scroll[1].y = 0;
    gMb.scroll[0].y = 0;
    mb_bg_scroll_to_regs();

    gMb.phase++;
    gMb.sceneReady = true;
    gMb.pause = PAUSE_OFF;
    gMb.game->powShake = 0;
    gMb.palRequest = 0;
    gMb.game->timer = 0;

    if (gMbGameKind == GAME_BATTLE)
        gMb.game->sceneNumber = gMb.game->battleLevel * 4;

    REG_IE = IRQ_VBLANK;
    if (!gMbNoCartridge)
        REG_IE |= IRQ_GAMEPAK;

    REG_DISPSTAT = DISPSTAT_VBLANK_IRQ;
    REG_IME = 1;

    while (1)
    {
        if (gMb.vblankFlag & 1)
            break;
    }

    gMb.vblankFlag &= ~1;
    m4a_sound_vsync_on();
    gMb.soundStopped = false;
    mb_link_init();
    gMbLinkWordOut[0] = LINK_WORD_READY;
    gMbLinkState = GAME_LINK_READY;

    gMbFigureMask = 0;
    for (i = 0; i < gMbPlayerCount; i++)
        gMbFigureMask |= 1 << i;
}

/* The parent sends LINK_WORD_BEGIN when all are ready; from then on the keys are exchanged. */
void mb_link_start_wait(void)
{
    if (gMbPartnerWords[0] == LINK_WORD_BEGIN)
    {
        gMb.game->timer = 2;
        gMb.phase++;
        gMbLinkState = GAME_LINK_KEYS;
        gMb.frameCounter = 0;
    }
    else if (gMbLink.type == SIO_MULTI_SD)
    {
        u8 all;
        u8 i;

        all = true;

        for (i = 0; i < gMbPlayerCount; i++)
        {
            if (gMbPartnerWords[i] != LINK_WORD_READY)
            {
                all = false;
                break;
            }
        }

        if (all)
            gMbLinkState = GAME_LINK_BEGIN;
    }
}

void mb_link_start_game(void)
{
    gMb.game->timer--;

    if (gMb.game->timer == 0)
    {
        gMb.game->localPlayer = (REG_SIOCNT & SIO_ID) >> 4;
        gMb.stage++;
        gMb.phase = 0;
        gMb.soundPending = true;
    }
}

void mb_link_start_step(void)
{
    gLinkStartPhaseTable[gMb.phase]();
}
