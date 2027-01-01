/* The link cable: packets between up to four systems. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/sio_multi_cnt.h"
#include "struct/sys.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/multi_link.h"

LinkState *gMultiLink;

struct LinkState;

/* LinkState.phase */
enum LinkPhase
{
    LINK_HANDSHAKE,
    LINK_SETTLING,
    LINK_READY
};

/* LinkState.sendPos and recvPos before the first packet; the interrupt counts up to 22. */
#define LINK_POS_IDLE 23

/* The multiplayer link between several GBAs (gMultiLink), set up by multi_link_open. */
struct LinkState
{
    u8 parent;         /* SIO_MULTI_SD (8) on the parent GBA, 0 on a child */
    u8 phase;          /* enum LinkPhase */
    u8 connected;      /* bit per GBA that ever sent a packet */
    u8 received;       /* bit per GBA whose packet came this frame */
    u8 packetReady;    /* packet is finished */
    u8 packetsArrived; /* a whole transfer came in since the packets were taken */
    u8 sendRequested;  /* parent: multi_link_request_send */
    u8 error;          /* SIOCNT's error bit when the last transfer started */
    u8 settled;        /* frames since the first GBA connected, up to 8 */
    u8 serialRan;      /* the serial interrupt came since the last frame */
    u8 fillerA;
    u8 counter; /* LinkPacket.counter of the next packet */
    u8 fillerC[0x14 - 0xC];

    u32 sendPos; /* byte offset in `sending` of the next halfword, LINK_POS_IDLE */
    u32 recvPos; /* the same for `receiving` */

    LinkPacket *packet; /* being built */
    LinkPacket *sending;
    LinkPacket *receiving; /* one per GBA, as the next two */
    LinkPacket *arrived;
    LinkPacket *records; /* being read */

    LinkPacket sendBufs[2];
    LinkPacket recvBufs[3][4];

    u32 *code;  /* heap copy of multi_link_take_packets, with multi_link_serial_irq after it */
    u32 *code2; /* multi_link_serial_irq's copy inside it: the serial IRQ callback */
};

/* gMultiLinkBuf, the link's transfer buffer (0x54 bytes); multi_link_frame fills in the status bits
   at its start once a frame */
struct LinkBuf
{
    u16 id        : 2; /* SIOCNT's multiplayer ID */
    u16 idValid   : 1; /* id was read */
    u32 recvd     : 4; /* LinkState.received */
    u16 isParent  : 1; /* LinkState.parent */
    u32 connected : 4; /* LinkState.connected */
    u8 error      : 1; /* LinkState.error */
    u32 badId     : 1;
    u16 settled   : 1; /* LinkState.settled reached 8 */
    u16 rest      : 1;

    u8 send[16];    /* copied into each packet */
    u8 recv[4][16]; /* the packets received from each GBA (multi_link_receive) */
    u8 filler52[2];
};

static LinkBuf *gMultiLinkBuf;

/* The routines that run in RAM (system/multi_link_irq.s) */
extern u8 multi_link_take_packets[];

extern u8 multi_link_take_packets_end[];
extern u8 multi_link_serial_irq[];
extern u8 multi_link_serial_irq_end[];

static u8 multi_link_receive(u8 *base);

/* Starts the link for two to four players. */
void multi_link_open(void)
{
    IRQ_OFF(IRQ_TIMER3);
    IRQ_OFF(IRQ_SERIAL);
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT |= SIO_IRQ_ENABLE | SIO_115200_BPS;

    /* the state and the buffers, all empty */
    gMultiLink = new (0, "MSA", 0) LinkState;
    CpuFill32(0, gMultiLink, sizeof(LinkState));
    gMultiLinkBuf = new (0, "MSIO", 0) LinkBuf;
    CpuFill32(0, gMultiLinkBuf, sizeof(LinkBuf));

    /* two of its routines run in RAM, one behind the other */
    gMultiLink->code =
        new (0, "MFNC", 0) u32[((u32)multi_link_take_packets_end - (u32)multi_link_take_packets +
                                ((u32)multi_link_serial_irq_end - (u32)multi_link_serial_irq)) /
                               4];
    gMultiLink->code2 =
        gMultiLink->code + ((u32)multi_link_take_packets_end - (u32)multi_link_take_packets) / 4;

    CpuCopy32(multi_link_take_packets, gMultiLink->code,
              (u32)multi_link_take_packets_end - (u32)multi_link_take_packets);
    CpuCopy32(multi_link_serial_irq, gMultiLink->code2,
              (u32)multi_link_serial_irq_end - (u32)multi_link_serial_irq);

    /* nothing is under way */
    gMultiLink->sendPos = LINK_POS_IDLE;
    gMultiLink->recvPos = LINK_POS_IDLE;
    gMultiLink->packet = &gMultiLink->sendBufs[0];
    gMultiLink->sending = &gMultiLink->sendBufs[1];
    gMultiLink->receiving = gMultiLink->recvBufs[0];
    gMultiLink->arrived = gMultiLink->recvBufs[1];
    gMultiLink->records = gMultiLink->recvBufs[2];

    set_irq_callback(IRQ_SLOT_SERIAL, gMultiLink->code2);
    IRQ_ON(IRQ_SERIAL);
}

void multi_link_close(void)
{
    IRQ_OFF(IRQ_TIMER3);
    IRQ_OFF(IRQ_SERIAL);
    REG_IME = 0;
    REG_SIOCNT = SIO_MULTI_MODE | SIO_115200_BPS;
    REG_TM3CNT = 0xABFB; /* timer off (control 0), reload 0xABFB */
    REG_IME = 1;

    heap_free(gMultiLinkBuf);
    heap_free(gMultiLink->code);
    heap_free(gMultiLink);

    REG_IME = 0;
    gMultiLink = NULL;
    gMultiLinkBuf = NULL;
    gSys.waitIntr = 0;
    REG_IME = 1;
}

/* Runs the link once a frame: the handshake, a short wait until it has settled, then the packets. The parent
   clocks the transfers with timer 3; a child waits for the serial interrupt instead of VBlank. */
void multi_link_frame(void)
{
    /* no link: nothing to do */
    if (gMultiLink == NULL)
        return;

    /* the link's state, read once for this frame */
    SioMultiCnt sio = *REG_SIO_MULTI;

    /* the link is in one of three phases: handshake, settling, ready */
    switch (gMultiLink->phase)
    {
    case LINK_HANDSHAKE:
        if (gMultiLink->recvPos == LINK_POS_IDLE)
        {
            /* the handshake waits for an idle line */
            if (!sio.sd || sio.busy)
                break;

            if (!sio.si)
            {
                /* the parent: timer 3 clocks the transfers */
                IRQ_OFF(IRQ_SERIAL);
                set_irq_callback(IRQ_SLOT_TIMER3, gMultiLink->code2);
                REG_TM3CNT = 0xABFB;
                IRQ_ON(IRQ_TIMER3);
                gMultiLink->parent = SIO_MULTI_SD;
            }
        }

        /* the handshake is over; the next phase runs in the same frame */
        gMultiLink->phase = LINK_SETTLING;

    case LINK_SETTLING:
        /* once connected, the link waits 8 frames before it is ready */
        if (gMultiLink->connected != 0)
        {
            if (gMultiLink->settled < 8)
                gMultiLink->settled++;
            else
                gMultiLink->phase = LINK_READY;
        }

    case LINK_READY:
        /* in the ready phase, the received words are read */
        multi_link_receive(gMultiLinkBuf->recv[0]);
        break;
    }

    /* the results for the game are copied into the buffer */
    gMultiLink->counter++;
    gMultiLinkBuf->recvd = gMultiLink->received;
    gMultiLinkBuf->isParent = gMultiLink->parent == SIO_MULTI_SD;
    gMultiLinkBuf->connected = gMultiLink->connected;
    gMultiLinkBuf->error = gMultiLink->error != 0;
    gMultiLinkBuf->badId = sio.id > 3;
    gMultiLinkBuf->settled = gMultiLink->settled >> 3;

    /* only a child waits for the link's interrupt; the parent does not */
    if (!(gMultiLinkBuf->connected & 1) || gMultiLinkBuf->isParent)
        gSys.waitIntr = 0;
    else
        gSys.waitIntr = 1;

    /* the unit's number in the link is read once it is connected */
    if (!gMultiLinkBuf->idValid && (gMultiLinkBuf->connected & 1))
    {
        gMultiLinkBuf->id = REG_SIO_MULTI->id;
        gMultiLinkBuf->idValid = 1;
    }
}

/* Builds the next packet from the transfer buffer and marks it finished. */
void multi_link_build_packet(void)
{
    gMultiLink->packet->counter = gMultiLink->counter;
    gMultiLink->packet->missing = gMultiLink->connected ^ gMultiLink->received;
    gMultiLink->packet->checksum = 0;
    CpuCopy32(gMultiLinkBuf->send, gMultiLink->packet->data, sizeof(gMultiLink->packet->data));
    u16 *words = (u16 *)gMultiLink->packet;
    u32 sum = 0;

    for (s32 i = 0; i < 10; i++)
        sum += words[i];
    words[1] = ~sum - 12;
    gMultiLink->packetReady = 1;
}

/* Copies the packets that arrived (one per GBA, the ten halfwords of a good one add up to -13) to dst and
   returns a bit per GBA. */
static u8 multi_link_receive(u8 *base)
{
    u8 ready = ((u8 (*)(void))gMultiLink->code)();

    gMultiLink->received = 0;

    if (ready)
    {
        for (s32 recIdx = 0; recIdx < 4; recIdx++)
        {
            u16 *rec = (u16 *)(gMultiLink->records + recIdx);
            u32 sum = 0;

            for (s32 word = 0; word < 10; word++)
                sum += rec[word];

            if ((s16)sum == -13)
            {
                CpuCopy32(rec + 2, base + recIdx * 16, 16);
                gMultiLink->received |= 1 << recIdx;
            }

            CpuFill32(0, rec + 2, 16);
        }
    }

    gMultiLink->connected |= gMultiLink->received;
    return gMultiLink->received;
}

/* The parent starts the transfer of a packet: sync word first, timer 3 sends the rest. A child without a
 * serial interrupt since the last frame lets the frame go on. */
void multi_link_vblank(void)
{
    if (gMultiLink != NULL)
    {
        if (gMultiLink->parent != 0)
        {
            if (gMultiLink->phase != 0 && gMultiLink->sendRequested != 0)
            {
                gMultiLink->recvPos = -2;
                LinkPacket *recv = gMultiLink->arrived;
                gMultiLink->arrived = gMultiLink->receiving;
                gMultiLink->receiving = recv;

                if (gMultiLink->packetReady != 0)
                {
                    LinkPacket *packet = gMultiLink->sending;

                    gMultiLink->sending = gMultiLink->packet;
                    gMultiLink->packet = packet;
                    gMultiLink->packetReady = 0;
                    gMultiLink->sendPos = 0;
                }

                gMultiLink->error = REG_SIO_MULTI->error;
                vu16 *sio = (vu16 *)REG_ADDR_SIOCNT;
                u32 sync = 0xFEFE;
                sio[1] = sync; /* REG_SIOMLT_SEND */
                sio[0] |= SIO_START;
                REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE;
            }
        }
        else
        {
            if (gMultiLink->serialRan == 0)
            {
                REG_IME = 0;
                INTR_CHECK |= IRQ_SERIAL;
                REG_IME = 1;
            }

            gMultiLink->serialRan = 0;
        }
    }
}

void multi_link_request_send(void)
{
    if (gMultiLink->parent)
        gMultiLink->sendRequested = 1;
}
