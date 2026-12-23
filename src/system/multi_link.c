/* The link cable: packets between up to four systems. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/sys.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/multi_link.h"

/* Plain addresses: as offsets from gHeapTags GCC would derive one from the other. */
#define HEAP_TAG_MULTI_LINK ((const u8 *)0x081DE8A8)
#define HEAP_TAG_MULTI_LINK_BUF ((const u8 *)0x081DE8AC)
#define HEAP_TAG_MULTI_LINK_CODE ((const u8 *)0x081DE8B4)

struct LinkState;

/* LinkState.phase */
enum LinkPhase
{
    LINK_HANDSHAKE,
    LINK_SETTLING,
    LINK_READY
};

/* The multiplayer link between several GBAs (gMultiLink), set up by multi_link_open. */
struct LinkState
{
    u8 parent; /* SIO_MULTI_SD (8) on the parent GBA, 0 on a child */
    u8 phase; /* enum LinkPhase */
    u8 connected; /* bit per GBA that ever sent a packet */
    u8 received; /* bit per GBA whose packet came this frame */
    u8 packetReady; /* packet is finished */
    u8 packetsArrived; /* a whole transfer came in since the packets were taken */
    u8 sendRequested; /* parent: multi_link_request_send */
    u8 error; /* SIOCNT's error bit when the last transfer started */
    u8 settled; /* frames since the first GBA connected, up to 8 */
    u8 serialRan; /* the serial interrupt came since the last frame */
    u8 fillerA;
    u8 counter; /* LinkPacket.counter of the next packet */
    u8 fillerC[0x14 - 0xC];
    u32 sendPos; /* halfword of sending that is next */
    u32 recvPos;
    struct LinkPacket *packet; /* being built */
    struct LinkPacket *sending;
    struct LinkPacket *receiving; /* one per GBA, as the next two */
    struct LinkPacket *arrived;
    struct LinkPacket *records; /* being read */
    struct LinkPacket sendBufs[2];
    struct LinkPacket recvBufs[3][4];
    u32 *code; /* heap copy of multi_link_take_packets, with multi_link_serial_irq after it */
    u32 *code2; /* multi_link_serial_irq's copy inside it: the serial IRQ callback */
};

/* gMultiLinkBuf, the link's transfer buffer (0x54 bytes); multi_link_frame fills in the status bits
   at its start once a frame */
struct LinkBuf
{
    u16 id : 2; /* SIOCNT's multiplayer ID */
    u16 idValid : 1; /* id was read */
    u32 recvd : 4; /* LinkState.received */
    u16 isParent : 1; /* LinkState.parent */
    u32 connected : 4; /* LinkState.connected */
    u8 error : 1; /* LinkState.error */
    u32 badId : 1;
    u16 settled : 1; /* LinkState.settled reached 8 */
    u16 rest : 1;
    u8 send[0x10]; /* copied into each packet */
    u8 recv[4][0x10]; /* the packets received from each GBA (multi_link_receive) */
    u8 filler52[2];
};

extern struct LinkBuf *gMultiLinkBuf;

#define SIO_MULTI_SD 8 /* SioMultiCnt.sd */

/* REG_SIOCNT in multiplayer mode, with REG_SIOMLT_SEND after it */
struct SioMultiCnt
{
    u16 baudRate : 2;
    u16 si : 1; /* 0 on the parent GBA */
    u16 sd : 1; /* 1 once every GBA is ready */
    u16 id : 2; /* this GBA's multiplayer ID */
    u16 error : 1;
    u16 busy : 1; /* SIO_START: a transfer is running */
    u16 unused8 : 4;
    u16 mode : 2;
    u16 irqEnable : 1;
    u16 unused15 : 1;
    u16 send; /* REG_SIOMLT_SEND */
};

/* The routines that run in RAM (system/multi_link_irq.s) */
extern u8 multi_link_take_packets[];
extern u8 multi_link_take_packets_end[];
extern u8 multi_link_serial_irq[];
extern u8 multi_link_serial_irq_end[];

void multi_link_open(void)
{
    u32 zero;
    u32 size1;
    u32 size2;
    u32 **code;

    IRQ_OFF(IRQ_TIMER3);
    IRQ_OFF(IRQ_SERIAL);
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE | SIO_115200_BPS;
    gMultiLink = heap_new(sizeof(struct LinkState), 0, HEAP_TAG_MULTI_LINK, 0);
    CpuFillFrom(zero, 0, gMultiLink, 0x188);
    gMultiLinkBuf = heap_new(sizeof(struct LinkBuf), 0, HEAP_TAG_MULTI_LINK_BUF, 0);
    CpuFillFrom(zero, 0, gMultiLinkBuf, 0x54);
    code = &gMultiLink->code;
    size1 = (u32)multi_link_take_packets_end - (u32)multi_link_take_packets;
    size2 = (u32)multi_link_serial_irq_end - (u32)multi_link_serial_irq;
    *code = heap_new_array((size1 + size2) / 4 * 4, 0, HEAP_TAG_MULTI_LINK_CODE, 0);
    gMultiLink->code2 = gMultiLink->code + size1 / 4;
    CpuCopy32(multi_link_take_packets, gMultiLink->code, size1);
    CpuCopy32(multi_link_serial_irq, gMultiLink->code2, size2);
    gMultiLink->sendPos = 0x17;
    gMultiLink->recvPos = 0x17;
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
    struct SioMultiCnt sio;

    if (gMultiLink == NULL)
        return;
    sio = *(struct SioMultiCnt *)REG_ADDR_SIOCNT;
    switch (gMultiLink->phase)
    {
    case LINK_HANDSHAKE:
        if (gMultiLink->recvPos == 0x17)
        {
            if (!sio.sd || sio.busy)
                break;
            if (!sio.si)
            {
                IRQ_OFF(IRQ_SERIAL);
                set_irq_callback(IRQ_SLOT_TIMER3, gMultiLink->code2);
                REG_TM3CNT = 0xABFB;
                IRQ_ON(IRQ_TIMER3);
                gMultiLink->parent = SIO_MULTI_SD;
            }
        }
        gMultiLink->phase = LINK_SETTLING;
    case LINK_SETTLING:
        if (gMultiLink->connected != 0)
        {
            if (gMultiLink->settled < 8)
                gMultiLink->settled++;
            else
                gMultiLink->phase = LINK_READY;
        }
    case LINK_READY:
        multi_link_receive(gMultiLinkBuf->recv[0]);
        break;
    }
    gMultiLink->counter++;
    gMultiLinkBuf->recvd = gMultiLink->received;
    gMultiLinkBuf->isParent = gMultiLink->parent == SIO_MULTI_SD;
    gMultiLinkBuf->connected = gMultiLink->connected;
    gMultiLinkBuf->error = gMultiLink->error != 0;
    gMultiLinkBuf->badId = sio.id > 3;
    gMultiLinkBuf->settled = gMultiLink->settled >> 3;
    if ((((u8)gMultiLinkBuf->connected ^ 1) & 1) || gMultiLinkBuf->isParent)
        gSys.waitIntr = 0;
    else
        gSys.waitIntr = 1;
    if (!gMultiLinkBuf->idValid && ((u8)gMultiLinkBuf->connected & 1))
    {
        gMultiLinkBuf->id = ((*(vu32 *)REG_ADDR_SIOCNT) << 26) >> 30;
        gMultiLinkBuf->idValid = 1;
    }
}

/* Builds the next packet from the transfer buffer and marks it finished. */
void multi_link_build_packet(void)
{
    u16 *words;
    u32 sum;
    s32 i;

    gMultiLink->packet->counter = gMultiLink->counter;
    gMultiLink->packet->missing = gMultiLink->connected ^ gMultiLink->received;
    gMultiLink->packet->checksum = 0;
    CpuCopy32(gMultiLinkBuf->send, gMultiLink->packet->data, 0x10);
    words = (u16 *)gMultiLink->packet;
    sum = 0;
    for (i = 0; i < 10; i++)
        sum += words[i];
    words[1] = ~sum - 12;
    gMultiLink->packetReady = 1;
}

/* Copies the packets that arrived (one per GBA, the ten halfwords of a good one add up to -13) to dst and
   returns a bit per GBA. */
u8 multi_link_receive(u8 *base)
{
    s32 recIdx;
    s32 word;
    u16 *rec;
    u32 sum;
    u8 ready;

    ready = ((u8 (*)(void))gMultiLink->code)();
    gMultiLink->received = 0;
    if (ready)
    {
        for (recIdx = 0; recIdx < 4; recIdx++)
        {
            rec = (u16 *)(gMultiLink->records + recIdx);
            sum = 0;
            for (word = 0; word < 10; word++)
                sum += rec[word];
            if ((s16)sum == -13)
            {
                CpuCopy32(rec + 2, base + recIdx * 16, 0x10);
                gMultiLink->received |= 1 << recIdx;
            }
            CpuFill32(0, rec + 2, 0x10);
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
                struct LinkPacket *recv;
                struct LinkPacket *packet;
                vu16 *sio;
                u32 sync;

                gMultiLink->recvPos = 0xFFFFFFFE;
                recv = gMultiLink->arrived;
                gMultiLink->arrived = gMultiLink->receiving;
                gMultiLink->receiving = recv;
                if (gMultiLink->packetReady != 0)
                {
                    packet = gMultiLink->sending;
                    gMultiLink->sending = gMultiLink->packet;
                    gMultiLink->packet = packet;
                    gMultiLink->packetReady = 0;
                    gMultiLink->sendPos = 0;
                }
                gMultiLink->error = ((*(vu32 *)REG_ADDR_SIOCNT) << 25) >> 31; /* SIOCNT bit 6: error */
                sio = (vu16 *)REG_ADDR_SIOCNT;
                sync = 0xFEFE;
                sio[1] = sync; /* REG_SIOMLT_SEND */
                sio[0] = sio[0] | SIO_START;
                REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE;
            }
        }
        else
        {
            if (gMultiLink->serialRan == 0)
            {
                REG_IME = 0;
                *(vu16 *)&INTR_CHECK = *(vu16 *)&INTR_CHECK | IRQ_SERIAL;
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
