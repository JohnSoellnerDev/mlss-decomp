/* The Game Boy Player: its logo, the protocol on the serial port and the rumble of the controller. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/dma_queue.h"
#include "system/gbplayer.h"
#include "system/hardware.h"
#include "system/main.h"
#include "system/task.h"

/* Timer 3 runs for 0x10000 - TIMER_RELOAD ticks of 64 cycles (1/8 s) */
#define TIMER_RELOAD 0x8000

/* The low byte of REG_SIOCNT (32-bit mode) */
struct SioClock
{
    u8 internal : 1; /* 0: the other side gives the clock */
    u8 rest     : 7;
};

/* GbPlayerLink.phase */
enum GbPlayerPhase
{
    GBPLAYER_IDLE,
    GBPLAYER_HANDSHAKE,
    GBPLAYER_PACKET_1, /* the three packets that start the rumble service */
    GBPLAYER_PACKET_2,
    GBPLAYER_PACKET_3, /* repeated: carries the rumble state */
    GBPLAYER_STOPPING,
    GBPLAYER_TIMED_OUT
};

/* GbPlayerLink.rumble */
enum RumbleState
{
    RUMBLE_OFF,
    RUMBLE_BRAKE,
    RUMBLE_ON
};

/* The link to the Game Boy Player, which makes its controller rumble: 32-bit words over the serial
 * port, clocked by the player */
struct GbPlayerLink
{
    u8 on     : 1; /* gbplayer_link_open */
    u8 phase  : 3; /* enum GbPlayerPhase */
    u8 rumble : 2; /* enum RumbleState */
    u8 port   : 2; /* the rumble state's place in the packet, see gbplayer_rumble_bits */
    u32 tx;        /* the word being sent */
    u32 rx;        /* the word last received */
    u32 rxData;    /* data of the first packet, sent back in the second one */
};

/* The handshake with the Game Boy Player */
struct SerialHandshake
{
    u8 side;               /* which half of the 32-bit word is ours */
    u16 count;             /* matched exchanges so far */
    u16 sendA;             /* our half of the next word */
    u16 sendB;             /* the other half: ~ what we got */
    u8 filler8[0xA - 0x8]; /* unknown */
    u16 reply;             /* the player's answer once the count is reached */
};

enum RumblePhase
{
    RUMBLE_PHASE_NONE,
    RUMBLE_PHASE_WAIT, /* until it starts */
    RUMBLE_PHASE_RUNS
};

struct RumbleBits
{
    u8 phase : 2; /* enum RumblePhase */
    u8 brake : 1; /* ends with RUMBLE_BRAKE */
} __attribute__((packed));

/* The rumble that is running (rumble_start) */
struct RumbleTimer
{
    RumbleBits state;
    u16 length; /* frames it rumbles */
    u16 count;  /* frames left in this phase */
};

static GbPlayerLink gGbPlayerLink;
static RumbleTimer gRumbleTimer;
static SerialHandshake gGbPlayerHandshake;

/* What both sides send in the handshake, two letters at a time */
static const u8 sHandshakeText[8] = { 'N', 'I', 'N', 'T', 'E', 'N', 'D', 'O' };

const u8 gGbPlayerLogoPalette[] = {
#include "data/system/gbplayer/gGbPlayerLogoPalette.inc"
};

const u8 gGbPlayerLogoTiles[] = {
#include "data/system/gbplayer/gGbPlayerLogoTiles.inc"
};

const u8 gGbPlayerLogoTilemap[] = {
#include "data/system/gbplayer/gGbPlayerLogoTilemap.inc"
};

enum
{
    GBP_LOGO_FADE_IN, /* from white */
    GBP_LOGO_HOLD,
    GBP_LOGO_FADE_OUT,
};

/* What follows "NINTENDO" in the handshake: our word, and the player's */
#define HANDSHAKE_END 0x8000

#define HANDSHAKE_PLAYER 0x8002

/* Puts the checksum into the low four bits of a packet: the XOR of its other seven nibbles. */
static u32 packet_with_checksum(u32 word)
{
    u32 acc = (word & 0xF0000000) >> 28;

    for (u8 i = 6; i != 0; i--)
        acc ^= (word >> (i << 2)) & 0xF;
    return (acc & 0xF) | word;
}

static void gbplayer_serial_irq(void);
static u32 gbplayer_check_packet(u8 phase);
static bool gbplayer_checksum_wrong(void);
static u32 gbplayer_make_packet(u8 phase);
static u32 gbplayer_rumble_bits(u32 state);
static void gbplayer_timeout_irq(void);
static void rumble_reset(void);

/* ==========================================================================
 * The Game Boy Player's logo
 * ========================================================================== */

GbPlayerLogoTask::GbPlayerLogoTask(u8 prio, const char *tag, void (*onDone)(void)) : Task(prio, tag)
{
    gSys.resetCombo = 0;
    timer = 16;
    this->onDone = onDone;

    keys = 0;
    prevKeys = 0;
    dpadPressTime = 0;
    prevDpadPressTime = 0;
    CpuFastCopy(gGbPlayerLogoPalette, BG_PALETTE(0), BG_PLTT_SIZE);

    dma_copy_or_queue(gGbPlayerLogoTiles, BG_TILES(2, 0), BG_CHAR_SIZE, 32, DMA_NEXT_VBLANK);
    dma_copy_or_queue(gGbPlayerLogoTilemap, BG_MAP(0), SCREEN_MAP_SIZE, 32, DMA_NEXT_VBLANK);
    u32 flags = gSys.palMask;
    gSys.palMask = flags | ALL_PALETTES;
    gSys.bgPalDirty = ALL_PALETTES | gSys.bgPalDirty;
    frame_update();

    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 16;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_256COLOR | BGCNT_SCREENBASE(0);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON;
}

GbPlayerLogoTask::~GbPlayerLogoTask()
{
    gSys.resetCombo = 1;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
}

/* Fades the logo in and out. A Game Boy Player answers it by pressing all four directions at once, which a
   real d-pad can't do; twice within three frames is the sign. */
void GbPlayerLogoTask::run()
{
    /* the logo fades in, holds, then fades out and is removed */
    switch (state)
    {
    case GBP_LOGO_FADE_IN:
        /* the logo fades in: the brightness comes down step by step */
        timer--;
        REG_BUF_BLDY = timer;

        if (timer == 0)
        {
            timer = 50;
            state++;
        }

        break;

    case GBP_LOGO_HOLD:
        timer--;
        if (timer == 0)
        {
            timer = 16;
            state++;
        }

        break;

    /* the logo fades out, then the task is removed and its callback runs */
    case GBP_LOGO_FADE_OUT:
        timer--;
        REG_BUF_BLDY = 16 - timer;

        if (timer == 0)
        {
            delete this;
            if (onDone != NULL)
                onDone();

            return;
        }

        break;
    }

    /* the d-pad is read for the four-press answer */
    prevKeys = keys;
    keys = ~REG_KEYINPUT & DPAD_ANY;

    /* all four directions were pressed in this frame */
    if ((keys & (keys ^ prevKeys) & DPAD_ANY) == DPAD_ANY)
    {
        prevDpadPressTime = dpadPressTime;
        dpadPressTime = runCount;
        if (prevDpadPressTime != 0 && dpadPressTime - prevDpadPressTime <= 3)
        {
            /* two such presses within three frames: a Game Boy Player is there */
            gSys.gbPlayer = 1;
            gGbPlayerLink.phase = GBPLAYER_IDLE;
        }
    }
}

/* ==========================================================================
 * The link to the Game Boy Player and its interrupts
 * ========================================================================== */

/* Starts the link to the Game Boy Player: 32-bit transfers with its clock, timer 3 as timeout. */
void gbplayer_link_open(void)
{
    if (gSys.gbPlayer == 1)
    {
        rumble_reset();
        gGbPlayerLink.rumble = RUMBLE_OFF;
        gGbPlayerLink.port = 0;
        gGbPlayerLink.on = 1;

        /* both IRQs off and acknowledged while the link is set up */
        IRQ_OFF(IRQ_TIMER3);
        IRQ_OFF(IRQ_SERIAL);

        REG_RCNT = 0;
        REG_SIOCNT = SIO_32BIT_MODE | SIO_SO_HIGH;
        REG_SIOCNT |= SIO_IRQ_ENABLE;

        set_irq_callback(IRQ_SLOT_SERIAL, gbplayer_serial_irq);
        set_irq_callback(IRQ_SLOT_TIMER3, gbplayer_timeout_irq);
        IRQ_ON(IRQ_SERIAL);
        IRQ_ON(IRQ_TIMER3);
        ((SioClock *)REG_ADDR_SIOCNT)->internal = 0;

        gGbPlayerLink.phase = GBPLAYER_HANDSHAKE;
        CpuFill32(0, &gGbPlayerHandshake, sizeof(gGbPlayerHandshake));
        REG_IME = 0;
        REG_SIOCNT |= SIO_START;
        REG_IME = 1;
        REG_TM3CNT_L = TIMER_RELOAD;
        REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE | TIMER_64CLK;
    }
}

void gbplayer_link_close(void)
{
    if (gSys.gbPlayer == 1)
    {
        gGbPlayerLink.on = 0;
        gGbPlayerLink.phase = GBPLAYER_IDLE;
        gGbPlayerLink.rumble = RUMBLE_OFF;

        IRQ_OFF(IRQ_TIMER3);
        IRQ_OFF(IRQ_SERIAL);
        REG_IME = 0;
        REG_SIOCNT = SIO_MULTI_MODE;
        REG_TM3CNT = TIMER_RELOAD; /* TM3CNT_L (reload) = TIMER_RELOAD, TM3CNT_H = 0: timer off */
        REG_IME = 1;
    }
}

/* The serial interrupt: checks the word that came and prepares the next one. In the handshake both sides send
   the halves of "NINTENDO" and the inverse of what they got; then come three kinds of packets. */
static void gbplayer_serial_irq(void)
{
    u32 mine;
    u32 other;

    gGbPlayerLink.rx = REG_SIODATA32;
    REG_TM3CNT_H = 0;
    REG_TM3CNT_L = TIMER_RELOAD;

    switch (gGbPlayerLink.phase)
    {
    case GBPLAYER_HANDSHAKE:
        other = REG_SIODATA32;
        mine = (other << (gGbPlayerHandshake.side * 16)) >> 16;
        other = (other << ((1 - gGbPlayerHandshake.side) * 16)) >> 16;

        if (gGbPlayerHandshake.reply == 0)
        {
            if ((u16)mine == gGbPlayerHandshake.sendB)
            {
                if (gGbPlayerHandshake.count <= 3)
                {
                    if (gGbPlayerHandshake.sendB == (u16)~gGbPlayerHandshake.sendA &&
                        (u16)other == (u16)~gGbPlayerHandshake.sendB)
                        gGbPlayerHandshake.count++;
                }
                else
                {
                    gGbPlayerHandshake.reply = other;

                    if (other == HANDSHAKE_PLAYER)
                    {
                        gGbPlayerLink.phase = GBPLAYER_PACKET_1;
                        gGbPlayerLink.tx = gbplayer_make_packet(gGbPlayerLink.phase);
                        REG_SIODATA32 = gGbPlayerLink.tx;
                        gGbPlayerHandshake.count = 0;
                        break;
                    }

                    gGbPlayerHandshake.reply = 0;
                    gGbPlayerHandshake.count = 0;
                }
            }
            else
            {
                gGbPlayerHandshake.count = 0;
            }
        }

        if (gGbPlayerHandshake.count <= 3)
            gGbPlayerHandshake.sendA = ((const u16 *)sHandshakeText)[gGbPlayerHandshake.count];
        else
            gGbPlayerHandshake.sendA = HANDSHAKE_END;

        gGbPlayerHandshake.sendB = ~other;
        REG_SIODATA32 = (gGbPlayerHandshake.sendA << ((1 - gGbPlayerHandshake.side) * 16)) +
                        (gGbPlayerHandshake.sendB << (gGbPlayerHandshake.side * 16));
        break;

    case GBPLAYER_PACKET_1:
        if (gbplayer_check_packet(gGbPlayerLink.phase))
        {
            /* After a wrong answer everything starts again. */
            gGbPlayerHandshake.count = 0;
            CpuFill32(0, &gGbPlayerHandshake, sizeof(gGbPlayerHandshake));
            gGbPlayerLink.phase = GBPLAYER_HANDSHAKE;
        }
        else
        {
            gGbPlayerLink.phase = GBPLAYER_PACKET_2;
        }

        /* Sends the packet of the phase, the last one if the link is to be closed. */
        if (!gGbPlayerLink.on)
            gGbPlayerLink.phase = GBPLAYER_STOPPING;

        gGbPlayerLink.tx = gbplayer_make_packet(gGbPlayerLink.phase);
        REG_SIODATA32 = gGbPlayerLink.tx;
        break;

    case GBPLAYER_PACKET_2:
        if (gbplayer_check_packet(gGbPlayerLink.phase))
        {
            /* After a wrong answer everything starts again. */
            gGbPlayerHandshake.count = 0;
            CpuFill32(0, &gGbPlayerHandshake, sizeof(gGbPlayerHandshake));
            gGbPlayerLink.phase = GBPLAYER_HANDSHAKE;
        }
        else
        {
            gGbPlayerLink.phase = GBPLAYER_PACKET_3;
        }

        /* Sends the packet of the phase, the last one if the link is to be closed. */
        if (!gGbPlayerLink.on)
            gGbPlayerLink.phase = GBPLAYER_STOPPING;

        gGbPlayerLink.tx = gbplayer_make_packet(gGbPlayerLink.phase);
        REG_SIODATA32 = gGbPlayerLink.tx;
        break;

    case GBPLAYER_PACKET_3:
        if (gbplayer_check_packet(gGbPlayerLink.phase))
        {
            /* After a wrong answer everything starts again. */
            gGbPlayerHandshake.count = 0;
            CpuFill32(0, &gGbPlayerHandshake, sizeof(gGbPlayerHandshake));
            gGbPlayerLink.phase = GBPLAYER_HANDSHAKE;
        }

        /* Sends the packet of the phase, the last one if the link is to be closed. */
        if (!gGbPlayerLink.on)
            gGbPlayerLink.phase = GBPLAYER_STOPPING;

        gGbPlayerLink.tx = gbplayer_make_packet(gGbPlayerLink.phase);
        REG_SIODATA32 = gGbPlayerLink.tx;
        break;

    case GBPLAYER_STOPPING:
    case GBPLAYER_TIMED_OUT:
    default:
        REG_IME = 0;
        REG_IE &= ~IRQ_SERIAL;
        REG_IME = 1;
        return;
    }

    REG_SIOCNT |= SIO_START;
    REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE | TIMER_64CLK;
}

/* ==========================================================================
 * Packets: checking, making and timeouts
 * ========================================================================== */

/* Returns 1 if the packet that came is not the answer the phase expects. */
static u32 gbplayer_check_packet(u8 phase)
{
    u8 rxType = gGbPlayerLink.rx >> 28;

    /* a packet with a wrong checksum is no answer */
    if (gbplayer_checksum_wrong())
        return 1;

    switch (phase)
    {
    case GBPLAYER_PACKET_1:
        /* the bit of the first answer is kept; the second answer must repeat it */
        gGbPlayerLink.rxData = ((gGbPlayerLink.rx & 0xFFFFFFF) >> 4) & 1;
        if (rxType != 1)
            return 1;

        break;

    case GBPLAYER_PACKET_2:
        if (rxType != 2 || gGbPlayerLink.rxData != ((gGbPlayerLink.rx & 0xFFFFFFF) >> 4))
            return 1;

        break;

    case GBPLAYER_PACKET_3:
        if (rxType != 3)
            return 1;

        break;

    default:
        return 1;
    }

    return 0;
}

/* The low nibble of a word must be the XOR of the seven others. */
static bool gbplayer_checksum_wrong(void)
{
    u32 word = gGbPlayerLink.rx;
    u32 payload = word >> 4;
    u32 check = word & 0xF;
    u32 sum = (payload & 0xF000000) >> 24;

    for (u8 i = 6; i != 0; i--)
        sum ^= (payload >> ((i - 1) * 4)) & 0xF;
    return sum != check;
}

/* The packet for a phase: its type in the top nibble, 24 bits of data and the checksum. */
static u32 gbplayer_make_packet(u8 phase)
{
    u32 packet;

    switch (phase)
    {
    case GBPLAYER_PACKET_1:
        packet = packet_with_checksum(0x10000010);
        break;

    /* the second packet sends back the bit from the answer */
    case GBPLAYER_PACKET_2:
        packet = packet_with_checksum(((gGbPlayerLink.rxData & 0xFFFFFF) << 4) | 0x20000000);
        break;

    /* the third packet sets the rumble motor: on, braking or off */
    case GBPLAYER_PACKET_3:
        if (gGbPlayerLink.rumble == RUMBLE_OFF)
            packet = packet_with_checksum(((gbplayer_rumble_bits(RUMBLE_OFF) & 0xFFFFFF) << 4) | 0x40000000);

        if (gGbPlayerLink.rumble == RUMBLE_BRAKE)
        {
            packet =
                packet_with_checksum(((gbplayer_rumble_bits(RUMBLE_BRAKE) & 0xFFFFFF) << 4) | 0x40000000);
        }

        if (gGbPlayerLink.rumble == RUMBLE_ON)
            packet = packet_with_checksum(((gbplayer_rumble_bits(RUMBLE_ON) & 0xFFFFFF) << 4) | 0x40000000);

        break;

    /* stopping or timed out: the first packet again */
    case GBPLAYER_STOPPING:
    case GBPLAYER_TIMED_OUT:
        packet = packet_with_checksum(0x10000010);
        break;
    }

    return packet;
}

/* The rumble state at the place of the player's port in a packet */
static u32 gbplayer_rumble_bits(u32 state)
{
    u32 result;

    switch (gGbPlayerLink.port)
    {
    case 0:
        result = state;
        break;
    case 1:
        result = state << 2;
        break;
    case 2:
        result = state << 4;
        break;
    case 3:
        result = state << 6;
        break;
    }

    return result;
}

/* The timer 3 interrupt: the player has not answered in time. */
static void gbplayer_timeout_irq(void)
{
    REG_IME = 0;
    REG_IE &= ~IRQ_TIMER3;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT &= ~SIO_START;
    REG_IME = 1;
    REG_TM3CNT_H = 0;
    REG_TM3CNT_L = TIMER_RELOAD;

    gGbPlayerLink.phase = GBPLAYER_TIMED_OUT;
}

/* ==========================================================================
 * Rumble: the motor of the controller
 * ========================================================================== */

/* Forgets the running rumble. */
static void rumble_reset(void)
{
    CpuFill32(0, &gRumbleTimer, 8);
}

/* Makes the controller of a Game Boy Player rumble for a number of frames, after a delay, if the option
 * Rumble is on. brake: stop the motor at the end instead of letting it run down (not with delay 0). */
void rumble_start(u16 delay, u16 frames, u32 brake)
{
    u32 value = frames;

    if (gSys.gbPlayer == 1)
    {
        if (delay != 0)
        {
            gRumbleTimer.state.phase = RUMBLE_PHASE_WAIT;
            gRumbleTimer.state.brake = brake;
            gRumbleTimer.length = value;
            gRumbleTimer.count = delay;
        }
        else
        {
            if (gSys.rumble != 0)
                gGbPlayerLink.rumble = RUMBLE_ON;

            gRumbleTimer.state.phase = RUMBLE_PHASE_RUNS;
            gRumbleTimer.count = value;
        }
    }
}

/* Starts a rumble without an end (if the option Rumble is on). */
void rumble_start_endless(void)
{
    if (gSys.gbPlayer == 1)
    {
        if (gSys.rumble != 0)
            gGbPlayerLink.rumble = RUMBLE_ON;

        gRumbleTimer.count = 0;
        gRumbleTimer.state.phase = RUMBLE_PHASE_RUNS;
    }
}

/* Steps the rumble of a Game Boy Player: after a delay the motor runs, then it stops or brakes. */
void rumble_tick(void)
{
    /* nothing happens without a Game Boy Player */
    if (gSys.gbPlayer == 1)
    {
        RumbleTimer *timer = &gRumbleTimer;
        RumbleBits state = timer->state;

        /* the rumble is in one of two phases: waiting, then running */
        switch (state.phase)
        {
        case RUMBLE_PHASE_WAIT:
            if (--timer->count == 0)
            {
                /* only when the option Rumble is on does the motor run */
                if (gSys.rumble)
                    gGbPlayerLink.rumble = RUMBLE_ON;

                timer->state.phase = RUMBLE_PHASE_RUNS;
                timer->count = timer->length;
            }

            break;

        /* the rumble runs for its length, then stops */
        case RUMBLE_PHASE_RUNS:
            if (timer->count != 0)
            {
                if (--timer->count == 0)
                {
                    /* at the end the motor stops, or brakes if asked to */
                    if (!state.brake)
                        gGbPlayerLink.rumble = RUMBLE_OFF;
                    else
                        gGbPlayerLink.rumble = RUMBLE_BRAKE;

                    state.phase = RUMBLE_PHASE_NONE;
                    timer->state = state;
                }
            }

            break;
        }
    }
}

/* Ends the rumble, letting the motor run down. */
void rumble_stop(void)
{
    if (gSys.gbPlayer == 1)
    {
        gGbPlayerLink.rumble = RUMBLE_OFF;
        gRumbleTimer.state.phase = RUMBLE_PHASE_NONE;
    }
}

/* Stops the rumble at once. */
void rumble_brake(void)
{
    if (gSys.gbPlayer == 1)
    {
        gGbPlayerLink.rumble = RUMBLE_BRAKE;
        gRumbleTimer.state.phase = RUMBLE_PHASE_NONE;
    }
}
