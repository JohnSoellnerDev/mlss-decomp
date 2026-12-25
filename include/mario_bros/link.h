#ifndef GUARD_MARIO_BROS_LINK_H
#define GUARD_MARIO_BROS_LINK_H

#include "global.h"

#define LINK_PLAYERS_MAX 4
#define LINK_WORD_COUNT  1 /* halfwords that every console sends a frame */

/* Timer 3 of the parent: its interrupt starts the transfers, one every 0x7800 cycles. */
#define LINK_TIMER (((TIMER_ENABLE | TIMER_IRQ_ENABLE) << 16) | 0x8800)

/* What the consoles send before the game (gMbPartnerWords) */
#define LINK_WORD_FREE          0xFFFF /* nobody there */
#define LINK_WORD_IDLE          0xFEFE
#define LINK_WORD_CHILD         0xFDFD /* a console with number 1 to 3 is ready */
#define LINK_WORD_START         0xFCFC /* the parent begins the handshake */
#define LINK_WORD_ASK_GAME_CODE 0xFCFD
#define LINK_WORD_GO            0xFBFB /* the parent starts the game */
#define LINK_WORD_MODE          0xFAFA /* the parent's choice: bit 0 is gMbGameKind */
#define LINK_WORD_SYNC          0xF800
#define LINK_WORD_ERROR         0xF00F /* the parent gives up */
#define LINK_WORD_END           0xF400 /* the packet is complete */
#define LINK_WORD_KEYS          0x1000 /* with the pressed keys */
#define LINK_WORD_KIND_MASK     0xFC00

/* What they send in the game until the keys follow */
#define LINK_WORD_READY 0xF9F9
#define LINK_WORD_BEGIN 0xFC00 /* the parent, when all are ready */

/* gMbLinkState: the answers of a child to the parent (mb_link_handshake_intr) */
enum MbLinkState
{
    LINK_STATE_CHILD = 0,
    LINK_STATE_GAME_CODE_1 = 1,
    LINK_STATE_GAME_CODE_2 = 2,
    LINK_STATE_MODE = 3,
    LINK_STATE_OPTIONS = 4,
    LINK_STATE_KEYS = 5,
    LINK_STATE_MODE_NEXT = 7,
    LINK_STATE_PLAYER_COUNT = 8,
    LINK_STATE_JOINED = 9,
    LINK_STATE_OFF = 0xF0
};

/* gMbLinkState during the game */
enum MbGameLinkState
{
    GAME_LINK_NONE = 0,
    GAME_LINK_READY = 1,
    GAME_LINK_BEGIN = 2,
    GAME_LINK_KEYS = 3, /* every console sends its held keys once a frame */
    GAME_LINK_LOST = 4
};

/* The packet of a frame. While it is sent, the last halfword goes out until the next frame. */
struct MbLinkPacket
{
    /* 0 */ u16 data[LINK_WORD_COUNT];
    /* 2 */ u8 frameCounter;
    /* 3 */ u8 state;
    /* 4 */ u16 end; /* LINK_WORD_SYNC */
};

/* The link of up to four consoles during the game (gMbLink), after the MultiSio library of the SDK: packets
 * are exchanged in the serial interrupt and swapped in VBlank. */
struct MbLink
{
    /* 00 */ s8 type;      /* SIO_MULTI_SD on the parent, which starts the transfers with timer 3 */
    /* 01 */ s8 state;     /* 1: runs */
    /* 02 */ u8 connected; /* bit n: something came from console n */
    /* 03 */ u8 received;  /* bit n: a new packet came from console n in this frame */
    /* 04 */ u8 sendFrameCounter;
    /* 05 */ u8 recvFrameCounter[LINK_PLAYERS_MAX][2]; /* of the newest packet and of the one before */

    /* 10 */ s32 sendCount; /* halfword of the packet that is sent next; -1: not all consoles are there */
    /* 14 */ s32 recvCount[LINK_PLAYERS_MAX];

    /* 24 */ struct MbLinkPacket *nextSend;
    /* 28 */ struct MbLinkPacket *currentSend;
    /* 2C */ struct MbLinkPacket *currentRecv[LINK_PLAYERS_MAX];
    /* 3C */ struct MbLinkPacket *lastRecv[LINK_PLAYERS_MAX];
    /* 4C */ struct MbLinkPacket *checkRecv[LINK_PLAYERS_MAX];
    /* 5C */ struct MbLinkPacket sendBuf[2];
    /* 6C */ struct MbLinkPacket recvBuf[LINK_PLAYERS_MAX][3];

    /* CC */ u8 joined[LINK_PLAYERS_MAX];   /* LINK_WORD_IDLE came from it */
    /* D0 */ u8 complete[LINK_PLAYERS_MAX]; /* LINK_WORD_END came from it */
    /* D4 */ u8 unusedD4;
};

extern struct MbLink gMbLink;
extern u8 gMbLinkState;                       /* enum MbLinkState, in the game enum MbGameLinkState */
extern u16 gMbLinkWordOut[LINK_WORD_COUNT];   /* what this console sends in the game */
extern u32 gMbLinkResult;                     /* bit n: something new came from console n (mb_link_main) */
extern u16 gMbPartnerWords[LINK_PLAYERS_MAX]; /* the last halfword of every console */
extern const u16 gLinkGameCode[2];            /* "AMAE" */

void mb_link_init(void);
u32 mb_link_main(u16 *sendData, u16 *recvData);
void mb_link_send_data_set(u16 *data);
u32 mb_link_recv_data_check(u16 *data);
void mb_link_intr(void);
void mb_link_handshake_init(void);
u8 mb_link_words_valid(void);
void mb_link_handshake_intr(void);

#endif /* GUARD_MARIO_BROS_LINK_H */
