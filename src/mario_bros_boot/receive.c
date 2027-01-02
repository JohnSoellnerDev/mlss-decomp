/* Receives the battle of Mario Bros. over the link cable and starts it: the transfer and the phases of the program. The
 * consoles hand the data on from one to the next; the one that sends the battle keeps a copy itself. */

#include "mario_bros_boot/receive.h"
#include "agb/libagbsyscall.h"
#include "mario_bros/link_menu.h"
#include "mario_bros_boot/graphics.h"
#include "mario_bros_boot/main.h"
#include "mario_bros_boot/mario.h"
#include "mario_bros_boot/sky.h"
#include "struct/sio_multi_cnt.h"

#define WORD_READY 0xFEFE /* what the consoles send in multiplayer mode before a block */
#define WORD_DONE  0xF800 /* and after it */

/* until the next word, the parent waits this long */
#define TIMER_START(time) (((TIMER_ENABLE | TIMER_IRQ_ENABLE) << 16) | (u16)(-(time)))

#define CHECK_FRAMES 128 /* at least one word has to come in this time */

#define REG_SIOCNT_32 (*(vu32 *)REG_ADDR_SIOCNT) /* with REG_SIOMLT_SEND */

/* The header of the cartridge */
#define ROM_GAME_CODE   (*(const u32 *)(ROM_START + 0xAC))
#define ROM_FIXED_VALUE (*(const vu8 *)(ROM_START + 0xB2)) /* 0x96 in every game */

/* The battle runs behind this program. */
#define BATTLE_START ((u8 *)0x02005800)

u32 gBootSerialIntrCode[0x400];
u32 gBootLastRecvPos;
u8 gBootCheckTimer;
u32 gBootUnused3[2]; /* nothing uses it */

/* ==========================================================================
 * The transfer
 * ========================================================================== */

/* Prepares the serial port for the multiplayer mode. */
void boot_serial_start(void)
{
    REG_IME = 0;
    REG_IE &= ~IRQ_SERIAL;
    REG_IME = 1;

    CpuCopy32(boot_serial_intr, gBootSerialIntrCode, sizeof(gBootSerialIntrCode));

    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT |= SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_IE |= IRQ_SERIAL;

    gBootSendSum = 0;
    gBootRecvSum = 0;
    gBootUnused1 = 0;
    gBootComplete = false;
}

/* Starts the transfer of a block in normal mode. */
void boot_serial_begin_block(void)
{
    u32 word;
    u8 i;

    gBootSendPos = (const u32 *)gBootBlockSource[gBootBlock];
    gBootRecvPos = (u32 *)gBootBlockBuffer[gBootBlock];
    gBootRecvEnd = (u32 *)gBootBlockEnd[gBootBlock];

    /* A word needs a transfer for every console on its way: those further behind get the first one later. */
    if (!gBootPlayer)
    {
    }
    else
    {
        for (i = gBootPlayer; i > 1; i--)
            gBootRecvPos--;
    }

    if (gBootPlayer)
    {
        REG_RCNT = 0;
        REG_SIOCNT = SIO_32BIT_MODE;
    }

    REG_SIODATA32 = 0;
    REG_IF = IRQ_SERIAL | IRQ_TIMER3;

    if (!gBootPlayer)
    {
        word = *gBootSendPos++;
        REG_SIODATA32 = word;
        gBootSendSum = word;
        *gBootRecvPos++ = word;
        REG_TM3CNT = TIMER_START(0xC80);
        REG_SIOCNT |= SIO_START;
        REG_IE |= IRQ_TIMER3;
    }
    else
    {
        REG_SIOCNT = REG_SIOCNT;
        REG_SIOCNT |= SIO_IRQ_ENABLE;
        REG_SIOCNT |= SIO_START;
        REG_IE |= IRQ_SERIAL;
    }
}

/* The interrupt of the serial port and, on the parent, of the timer 3. It runs in RAM. */
void boot_serial_intr(void)
{
    u16 words[4];
    u32 word;
    u8 all;
    u8 i;

    switch (gBootLinkState)
    {
    case BOOT_LINK_BEGIN:
        break;

    case BOOT_LINK_FIND_ALL:
        *(u64 *)words = SIO_MULTI_RECV_ALL;
        all = true;

        for (i = 0; i <= gBootPartnerCount; i++)
        {
            if (words[i] != WORD_READY)
                all = false;
        }

        if (all)
        {
            REG_IE &= ~(IRQ_SERIAL | IRQ_TIMER3);
            REG_SIOCNT_32 = SIO_MULTI_MODE;

            if (!gBootPlayer)
            {
                REG_TM3CNT = 0;
                REG_RCNT = 0;
                REG_SIOCNT = SIO_32BIT_MODE;
                REG_SIOCNT |= SIO_INTERNAL_CLOCK;
                gBootLinkState = BOOT_LINK_PARENT_FOUND_ALL;
            }
            else
            {
                gBootLinkState = BOOT_LINK_CHILD_FOUND_ALL;
            }
        }
        else
        {
            if (!gBootPlayer)
            {
                REG_SIOMLT_SEND = WORD_READY;
                REG_SIOCNT |= SIO_START;
            }
            else
            {
                REG_SIOMLT_SEND = WORD_READY;
            }
        }

        break;

    case BOOT_LINK_BLOCK:
        if (!gBootPlayer)
        {
            if (gBootRecvPos < gBootRecvEnd)
            {
                word = *gBootSendPos++;
                REG_SIODATA32 = word;
                gBootSendSum += word;
                *gBootRecvPos++ = word;
                gBootBytesDone += 4;
            }
            else if (gBootRecvPos >= gBootRecvEnd)
            {
                REG_SIODATA32 = gBootSendSum;
                gBootRecvPos++;
            }

            if (gBootRecvPos > gBootRecvEnd + 5)
            {
                REG_TM3CNT &= ~(TIMER_ENABLE << 16);
                gBootLinkState = BOOT_LINK_PARENT_SENT;
                break;
            }
        }
        else
        {
            word = REG_SIODATA32;

            if (gBootRecvPos < gBootRecvEnd)
            {
                if (gBootRecvPos >= (u32 *)gBootBlockBuffer[gBootBlock])
                {
                    *gBootRecvPos++ = word;
                    gBootRecvSum += word;
                    gBootBytesDone += 4;
                }
                else
                {
                    gBootRecvPos++;
                }
            }
            else if (gBootRecvPos == gBootRecvEnd)
            {
                if (word != gBootRecvSum)
                {
                    gBootReceiving = false;
                    break;
                }
                else
                {
                    gBootRecvPos++;
                }
            }
            else if (gBootRecvPos > gBootRecvEnd + (3 - gBootPlayer))
            {
                REG_RCNT = 0;
                REG_SIOCNT = SIO_MULTI_MODE | SIO_IRQ_ENABLE | SIO_115200_BPS;
                gBootLinkState = BOOT_LINK_END_BLOCK;
                break;
            }
            else
            {
                gBootRecvPos++;
            }
        }

        REG_SIOCNT |= SIO_START;
        break;

    case BOOT_LINK_END_BLOCK:
        *(u64 *)words = SIO_MULTI_RECV_ALL;
        all = true;

        for (i = 0; i <= gBootPartnerCount; i++)
        {
            if (words[i] != WORD_DONE)
                all = false;
        }

        if (all)
        {
            gBootLinkState++;
            SIO_MULTI_RECV_ALL = 0;
            REG_SIOCNT_32 = 0;

            if (!gBootPlayer)
            {
                REG_IE &= ~IRQ_TIMER3;
                REG_TM3CNT &= ~(TIMER_ENABLE << 16);
                REG_IF = IRQ_TIMER3;
            }
            else
            {
                REG_IE &= ~IRQ_SERIAL;
                REG_IF = IRQ_SERIAL;
            }
        }

        break;

    default:
        gBootReceiving = false;
    }
}

/* ==========================================================================
 * The phases of the program
 * ========================================================================== */

/* Draws the background, a brick road under the sky, and prepares the transfer. */
void boot_screen_init(void)
{
    const u8 *program;
    const u8 *programEnd;
    const u8 *objTiles1;
    const u8 *objTiles2;
    const u8 *bgTiles;
    u16 *dst;
    u16 value;
    u8 i;
    u8 j;

    boot_screen_off();
    gBoot.dispcnt = DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_ON | DISPCNT_OBJ_1D_MAP;
    REG_DISPCNT = gBoot.dispcnt | DISPCNT_FORCED_BLANK;
    REG_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(10) | BGCNT_TXT512x256;
    REG_BG1CNT = BGCNT_PRIORITY(1) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(12);

    DmaCopy32(3, gBootBgTiles, VRAM + 0x4000, 0x240);
    huff_uncomp(gBootObjTiles, (void *)OBJ_VRAM);

    /* a tile in each of the 16 colors */
    dst = (u16 *)(VRAM + 0x4600);
    value = 0;

    for (i = 0; i < 16; i++)
    {
        for (j = 0; j < 16; j++)
            *dst++ = value;

        value += 0x1111;
    }

    /* the road, on both pages of the map */
    DmaFill16(3, 0, VRAM + 0x5000, 0x800);
    dst = (u16 *)(VRAM + 0x5400);

    for (j = 0; j < 16; j++)
    {
        *dst++ = 1;
        *dst++ = 3;
    }

    for (j = 0; j < 16; j++)
    {
        *dst++ = 12;
        *dst++ = 2;
    }

    for (j = 0; j < 16; j++)
    {
        *dst++ = 4;
        *dst++ = 5;
    }

    for (j = 0; j < 16; j++)
    {
        *dst++ = 7;
        *dst++ = 6;
    }

    dst = (u16 *)(VRAM + 0x5C00);

    for (j = 0; j < 16; j++)
    {
        *dst++ = 1;
        *dst++ = 3;
    }

    for (j = 0; j < 16; j++)
    {
        *dst++ = 12;
        *dst++ = 2;
    }

    for (j = 0; j < 16; j++)
    {
        *dst++ = 4;
        *dst++ = 5;
    }

    for (j = 0; j < 16; j++)
    {
        *dst++ = 7;
        *dst++ = 6;
    }

    /* the sky: every row is one color */
    dst = (u16 *)(VRAM + 0x6000);

    for (i = 0; i < 15; i++)
    {
        for (j = 0; j < 32; j++)
            *dst++ = 0x2031 + i;
    }

    for (i = 0; i < 5; i++)
    {
        for (j = 0; j < 32; j++)
            *dst++ = 0x203F;
    }

    DmaCopy16(3, gBootBgPalette, BG_PLTT, sizeof(gBootBgPalette));
    DmaCopy16(3, gBootBgPalette, gBoot.bgPalette, sizeof(gBootBgPalette));
    DmaCopy16(3, gBootObjPalette, OBJ_PLTT, sizeof(gBootObjPalette));
    DmaCopy16(3, gBootObjPalette, gBoot.objPalette, sizeof(gBootObjPalette));
    CpuCopy16(&gBootBgPalette[PALETTE_SKY_DAY * 16], gBoot.bgTarget, sizeof(gBoot.bgTarget));
    CpuCopy16(&gBootObjPalette[PALETTE_CLOUDS * 16], gBoot.objTarget, sizeof(gBoot.objTarget));

    REG_BG0HOFS = gBootBg0Hofs = 0;
    REG_BG0VOFS = gBoot.bg0vofs = 0;
    REG_BG1HOFS = 0;
    REG_BG1VOFS = 0;

    /* everything is white first */
    REG_BLDCNT = gBootBldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BLDALPHA = gBootBldalpha;
    REG_BLDY = gBootBldy = 16;
    gBootBlendChanged = true;

    gBoot.phase++;
    gBoot.unused80B = 1;
    gBoot.waitTimer = 0;
    gBootPartnerCount = BOOT_FLAGS & BOOT_FLAG_PLAYERS;
    boot_mario_init();
    boot_sky_init();

    REG_IE = IRQ_VBLANK;
    if (ROM_FIXED_VALUE == 0x96 && ROM_GAME_CODE == *(const u32 *)"AMAE")
        REG_IE |= IRQ_GAMEPAK;

    REG_DISPSTAT = DISPSTAT_VBLANK_IRQ;
    REG_IME = 1;

    while (1)
    {
        if (gBoot.vblankFlag & 1)
            break;
    }

    gBoot.vblankFlag &= ~1;
    REG_DISPCNT = gBoot.dispcnt;

    /* where the parts of the battle come from and where they go; only the parent can read the cartridge */
    program = BOOT_BATTLE_PROGRAM;
    programEnd = BOOT_BATTLE_PROGRAM_END;
    objTiles1 = BOOT_OBJ_TILES_1;
    objTiles2 = BOOT_OBJ_TILES_2;
    bgTiles = BOOT_BG_TILES;

    gBootBlock = BOOT_BLOCK_BG_TILES;
    gBootBlockSource[BOOT_BLOCK_BG_TILES] = bgTiles;
    gBootBlockSource[BOOT_BLOCK_OBJ_TILES_2] = objTiles2;
    gBootBlockSource[BOOT_BLOCK_PROGRAM] = program;
    gBootBlockSource[BOOT_BLOCK_OBJ_TILES_1] = objTiles1;

    gBootBlockBuffer[BOOT_BLOCK_BG_TILES] = BATTLE_START;
    gBootBlockBuffer[BOOT_BLOCK_OBJ_TILES_2] = BATTLE_START;
    gBootBlockBuffer[BOOT_BLOCK_PROGRAM] = BATTLE_START;
    gBootBlockBuffer[BOOT_BLOCK_OBJ_TILES_1] = objTiles1 - program + BATTLE_START;

    gBootBlockEnd[BOOT_BLOCK_BG_TILES] = objTiles2 - bgTiles + BATTLE_START;
    gBootBlockEnd[BOOT_BLOCK_OBJ_TILES_2] = program - objTiles2 + BATTLE_START;
    gBootBlockEnd[BOOT_BLOCK_PROGRAM] = objTiles1 - program + BATTLE_START;
    gBootBlockEnd[BOOT_BLOCK_OBJ_TILES_1] = programEnd - program + BATTLE_START;

    gBootBytesTotal = programEnd - bgTiles;
    gBootBytesDone = 0;
    gBootReceiving = true;
    gBootLinkState = BOOT_LINK_BEGIN;
    gBootLastRecvPos = 0;
    gBootCheckTimer = 1;
}

void boot_fade_in(void)
{
    u8 done;

    boot_sky_step();
    done = boot_brighter();

    if (done)
    {
        gBootBldcnt = BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG1;
        gBootBldalpha = BLDALPHA_BLEND(16, 0);
        gBootBldy = 0;
        gBoot.phase++;
    }

    gBootBlendChanged = true;
}

/* One frame of the transfer, while Mario walks. */
void boot_receive(void)
{
    switch (gBootLinkState)
    {
    case BOOT_LINK_BEGIN:
        boot_serial_start();
        gBootLinkState++;
        break;

    case BOOT_LINK_FIND_ALL:
        if (REG_SIO_MULTI->sd)
        {
            if (!REG_SIO_MULTI->si)
            {
                REG_IE &= ~IRQ_SERIAL;
                REG_IE |= IRQ_TIMER3;
                REG_TM3CNT &= ~(TIMER_ENABLE << 16);
                REG_IF = IRQ_SERIAL | IRQ_TIMER3;
                REG_TM3CNT = TIMER_START(0x6000);
                REG_SIOMLT_SEND = WORD_READY;
                REG_SIOCNT |= SIO_START;
            }
            else
            {
                REG_SIOMLT_SEND = WORD_READY;
            }
        }

        break;

    case BOOT_LINK_CHILD_READY:
        gBootLinkState = BOOT_LINK_BEGIN_BLOCK;
        break;

    case BOOT_LINK_CHILD_FOUND_ALL:
    case BOOT_LINK_PARENT_FOUND_ALL:
    case 5:
    case 6:
    case 7:
    case 8:
        gBootLinkState++;
        break;

    case BOOT_LINK_BEGIN_BLOCK:
        gBootLinkState++;
        boot_serial_begin_block();
        break;

    case BOOT_LINK_BLOCK:
        break;

    case BOOT_LINK_PARENT_SENT:
    case 12:
        gBootLinkState++;
        break;

    case BOOT_LINK_MULTI_MODE:
        REG_RCNT = 0;
        REG_SIOCNT = SIO_MULTI_MODE | SIO_IRQ_ENABLE | SIO_115200_BPS;
        gBootLinkState++;
        break;

    case BOOT_LINK_END_BLOCK:
        if (REG_SIO_MULTI->sd)
        {
            if (!REG_SIO_MULTI->si)
            {
                REG_TM3CNT &= ~(TIMER_ENABLE << 16);
                REG_IF = IRQ_SERIAL | IRQ_TIMER3;
                REG_TM3CNT = TIMER_START(0x6000);
                REG_SIOMLT_SEND = WORD_DONE;
                REG_SIOCNT |= SIO_START;
            }
            else
            {
                REG_SIOMLT_SEND = WORD_DONE;
            }
        }

        break;

    case BOOT_LINK_NEXT_BLOCK:
        gBootBlock++;

        if (gBootBlock >= BOOT_BLOCK_COUNT)
        {
            gBootComplete = true;
        }
        else
        {
            /* the tiles go to the video memory; the next block takes their place */
            switch (gBootBlock)
            {
            case BOOT_BLOCK_BG_TILES + 1:
                CpuCopy16(gBootBlockBuffer[BOOT_BLOCK_BG_TILES], VRAM, 0x2800);
                break;

            case BOOT_BLOCK_OBJ_TILES_2 + 1:
                CpuCopy16(gBootBlockBuffer[BOOT_BLOCK_OBJ_TILES_2], OBJ_VRAM + 0xD00, 0x7300);
                break;

            default:
                break;
            }

            gBootLinkState = BOOT_LINK_BEGIN;
        }

    default:
        break;
    }

    /* the transfer stands still: it has failed */
    if (!(gBootCheckTimer % CHECK_FRAMES))
    {
        if (!gBootComplete && gBootLastRecvPos == (u32)gBootRecvPos)
            gBootReceiving = false;
        else
            gBootLastRecvPos = (u32)gBootRecvPos;
    }

    if (!gBootReceiving)
    {
        REG_IE &= ~IRQ_SERIAL;
        REG_IE &= ~IRQ_TIMER3;
        SIO_MULTI_RECV_ALL = 0;
        REG_SIOCNT_32 = 0;

        gBoot.phase = BOOT_PHASE_FAILED;
        gBootMario.state = BOOT_MARIO_FALL;
        gBootMario.pose = BOOT_POSE_HURT;
        gBootMario.speedY = -0x400;
        gBootMario.priority = 0;
        CpuCopy16(&gBootBgPalette[PALETTE_SKY_NIGHT * 16], gBoot.bgTarget, sizeof(gBoot.bgTarget));
    }

    boot_mario_step();
    boot_sky_step();
    gBootCheckTimer++;
}

/* Mario is in the pipe; the parent waits a little longer than the others. */
void boot_wait(void)
{
    boot_sky_step();
    gBoot.waitTimer--;

    if (!gBoot.waitTimer)
    {
        gBootBldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
        gBootBldalpha = BLDALPHA_BLEND(16, 0);
        gBootBldy = 0;
        gBoot.phase++;
    }
}

void boot_start_battle(void)
{
    BootFn *battle = (BootFn *)BATTLE_START;
    u8 done;
    u8 flags;

    boot_sky_step();
    done = boot_darker();

    if (done)
    {
        /* from now on the parent counts, too */
        flags = BOOT_FLAGS & ~BOOT_FLAG_PLAYERS;
        BOOT_FLAGS = flags | (gBootPartnerCount + 1);

        CpuCopy16(gBootBlockBuffer[BOOT_BLOCK_OBJ_TILES_1], OBJ_VRAM, 0xD00);
        REG_IME = 0;
        REG_IF = IRQ_ALL;
        REG_DISPCNT = DISPCNT_FORCED_BLANK;
        REG_BLDCNT = gBootBldcnt = 0;
        register_ram_reset(RESET_SIO_REGS);
        battle();
    }

    gBootBlendChanged = true;
}

/* "ERROR!": the console has to be switched off. */
void boot_failed(void)
{
    boot_mario_step();
    boot_sky_step();
}

/* BootMain.phase */
BootFn *const gBootPhaseTable[] = {
#include "data/mario_bros_boot/receive/gBootPhaseTable.inc"
};

void boot_phase_step(void)
{
    gBootPhaseTable[gBoot.phase]();
}
