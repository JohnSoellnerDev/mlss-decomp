/* The link cable: the handshake of the consoles before the game and the exchange of a packet in every
 * frame */

#include "mario_bros/link.h"
#include "mario_bros/link_menu.h"
#include "agb/libagbsyscall.h"
#include "mario_bros/main.h"
#include "struct/sio_multi_cnt.h"

void mb_link_init(void)
{
    s32 i;

    REG_IE &= ~IRQ_SERIAL;
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT |= SIO_IRQ_ENABLE | SIO_115200_BPS;

    CpuFill32(0, &gMbLink, sizeof(gMbLink));
    gMbLink.nextSend = &gMbLink.sendBuf[0];
    gMbLink.currentSend = &gMbLink.sendBuf[1];
    gMbLink.nextSend->end = LINK_WORD_SYNC;
    gMbLink.currentSend->end = LINK_WORD_SYNC;
    gMbLink.sendCount = -1;

    for (i = 0; i < LINK_PLAYERS_MAX; i++)
    {
        gMbLink.currentRecv[i] = &gMbLink.recvBuf[i][0];
        gMbLink.checkRecv[i] = &gMbLink.recvBuf[i][2];
        gMbLink.recvCount[i] = -1;
        gMbLink.joined[i] = false;
        gMbLink.complete[i] = false;
    }

    REG_IE |= IRQ_SERIAL;
}

/* One frame of the link: takes over the data to send and copies what came. Returns a bit for every console
 * that sent something new. */
u32 mb_link_main(u16 *sendData, u16 *recvData)
{
    switch (gMbLink.state)
    {
    case 0:
        if (!REG_SIO_MULTI->sd)
            break;

        if (!REG_SIO_MULTI->si && gMbLink.sendCount == -1)
        {
            REG_IE &= ~IRQ_SERIAL;
            REG_IE |= IRQ_TIMER3;
            REG_IF = IRQ_SERIAL | IRQ_TIMER3;
            REG_TM3CNT = LINK_TIMER;
            gMbLink.type = SIO_MULTI_SD;
            REG_SIO_MULTI->busy = 1;
        }

        gMbLink.state = 1;

    case 1:
        mb_link_send_data_set(sendData);
        mb_link_recv_data_check(recvData);
        break;
    }

    gMbLink.sendFrameCounter++;
    return gMbLink.received;
}

void mb_link_send_data_set(u16 *data)
{
    u8 i;

    for (i = 0; i < LINK_WORD_COUNT; i++)
        gMbLink.nextSend->data[i] = data[i];

    gMbLink.nextSend->frameCounter = gMbLink.sendFrameCounter;
    gMbLink.nextSend->state = gMbLink.state;
}

u32 mb_link_recv_data_check(u16 *data)
{
    s32 i;
    s32 j;

    gMbLink.received = 0;

    for (i = 0; i < LINK_PLAYERS_MAX; i++)
    {
        gMbLink.recvFrameCounter[i][1] = gMbLink.recvFrameCounter[i][0];
        gMbLink.recvFrameCounter[i][0] = gMbLink.checkRecv[i]->frameCounter;
        if ((u8)(gMbLink.recvFrameCounter[i][0] - gMbLink.recvFrameCounter[i][1]) == 1)
        {
            for (j = 0; j < LINK_WORD_COUNT; j++)
                data[i + j] = gMbLink.checkRecv[i]->data[j];

            gMbLink.received |= 1 << i;
        }
    }

    gMbLink.connected |= gMbLink.received;
    return gMbLink.received;
}

/* Halfword n of a packet, in the order in which they are sent */
#define PACKET_WORD(packet, n) (((u16 *)(packet))[n])

/* Serial interrupt during the game; on the parent the interrupt of timer 3 */
void mb_link_intr(void)
{
    u16 words[LINK_PLAYERS_MAX];
    u16 i;

    *(u64 *)words = SIO_MULTI_RECV_ALL;
    for (i = 0; i < LINK_PLAYERS_MAX; i++)
    {
        if (gMbLink.recvCount[i] == -1)
        {
            if (words[i] == LINK_WORD_IDLE)
                gMbLink.joined[i] = true;
        }
        else
        {
            PACKET_WORD(gMbLink.currentRecv[i], gMbLink.recvCount[i]) = words[i];
            if (words[i] == LINK_WORD_END)
                gMbLink.complete[i] = true;
            if (gMbLink.recvCount[i] < 2)
                gMbLink.recvCount[i]++;
        }
    }

    if (gMbLink.sendCount == -1)
    {
        u8 all = true;

        for (i = 0; i < gMbPlayerCount; i++)
        {
            if (!gMbLink.joined[i])
            {
                all = false;
                break;
            }
        }

        if (all)
        {
            gMbLink.sendCount = 0;
            for (i = 0; i < gMbPlayerCount; i++)
                gMbLink.recvCount[i] = 0;
        }
    }

    if (gMbLink.sendCount == -1)
    {
        REG_SIO_MULTI->send = LINK_WORD_IDLE;
    }
    else if (gMbLink.sendCount == 3)
    {
        REG_SIO_MULTI->send = LINK_WORD_END;
    }
    else
    {
        REG_SIO_MULTI->send = PACKET_WORD(gMbLink.currentSend, gMbLink.sendCount);
        if (gMbLink.sendCount < 2)
            gMbLink.sendCount++;
    }

    if (gMbLink.type == SIO_MULTI_SD)
        REG_SIOCNT |= SIO_START;
}

void mb_link_handshake_init(void)
{
    u8 i;

    register_ram_reset(RESET_SIO_REGS);
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT |= SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_SIOMLT_SEND = LINK_WORD_IDLE;

    for (i = 0; i < LINK_PLAYERS_MAX; i++)
        gMbPartnerWords[i] = 0;

    gMbLinkState = LINK_STATE_OFF;
}

/* Whether all consoles up to this one have sent something */
u8 mb_link_words_valid(void)
{
    struct SioMultiCnt sio = *REG_SIO_MULTI;
    u8 i;

    if (sio.sd)
    {
        if (sio.si)
        {
            if (sio.error)
                return false;

            for (i = 0; i <= sio.id; i++)
            {
                if (gMbPartnerWords[i] == LINK_WORD_FREE || gMbPartnerWords[i] == 0)
                    return false;
            }
        }

        return true;
    }

    return false;
}

/* Serial interrupt before the game: a child answers the parent. */
void mb_link_handshake_intr(void)
{
    u8 id = REG_SIO_MULTI->id;
    u16 words[LINK_PLAYERS_MAX];
    u8 i;

    *(u64 *)words = SIO_MULTI_RECV_ALL;
    for (i = 0; i < LINK_PLAYERS_MAX; i++)
        gMbPartnerWords[i] = words[i];

    if (id == 0)
        return;

    if (gMbLinkState == LINK_STATE_CHILD && gMbPartnerWords[0] == LINK_WORD_START)
    {
        gMbLinkState = LINK_STATE_GAME_CODE_1;
        gMb.resetLocked = true;
        gMb.sleepLocked = true;
    }

    if (gMbLinkState == LINK_STATE_JOINED && (gMbPartnerWords[0] & 0xFFFE) == LINK_WORD_MODE)
        gMbLinkState = LINK_STATE_MODE;
    switch (gMbLinkState)
    {
    case LINK_STATE_CHILD:
        REG_SIOMLT_SEND = LINK_WORD_CHILD;
        break;

    case LINK_STATE_GAME_CODE_1:
        REG_SIOMLT_SEND = gLinkGameCode[0];
        gMbLinkState++;
        break;

    case LINK_STATE_GAME_CODE_2:
        REG_SIOMLT_SEND = gLinkGameCode[1];
        gMbLinkState = LINK_STATE_MODE_NEXT;
        break;

    case LINK_STATE_MODE:
        gMbGameKind = gMbPartnerWords[0] & 1;
        REG_SIOMLT_SEND = LINK_WORD_MODE;
        gMbLinkState++;
        break;

    case LINK_STATE_OPTIONS:
        BOOT_OPTIONS = gMbPartnerWords[0];
        REG_SIOMLT_SEND = LINK_WORD_SYNC;
        gMbLinkState++;
        break;

    case LINK_STATE_KEYS:
        REG_SIOMLT_SEND = (gMb.pressedKeys & KEYS_ALL) | LINK_WORD_KEYS;
        break;

    case LINK_STATE_MODE_NEXT:
        REG_SIOMLT_SEND = LINK_WORD_IDLE;
        gMbLinkState++;
        break;

    case LINK_STATE_PLAYER_COUNT:
        gMbPlayerCount = gMbPartnerWords[0];
        REG_SIOMLT_SEND = LINK_WORD_IDLE;

        if (id < gMbPlayerCount)
            gMbLinkState++;
        else
            gMbLinkState = LINK_STATE_CHILD;
        break;

    case LINK_STATE_JOINED:
    default:
        REG_SIOMLT_SEND = LINK_WORD_IDLE;
        break;
    }
}
