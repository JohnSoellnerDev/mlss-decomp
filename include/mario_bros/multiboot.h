#ifndef GUARD_MARIO_BROS_MULTIBOOT_H
#define GUARD_MARIO_BROS_MULTIBOOT_H

#include "global.h"

#define MULTIBOOT_NCHILD        3 /* consoles that can be booted over the cable */
#define MULTIBOOT_HEADER_SIZE   0xC0
#define MULTIBOOT_SEND_SIZE_MIN 0x100
#define MULTIBOOT_SEND_SIZE_MAX 0x40000

/* The high byte of the halfwords that master and children send */
#define MULTIBOOT_MASTER_START_PROBE     0x61
#define MULTIBOOT_MASTER_INFO            0x62
#define MULTIBOOT_MASTER_REQUEST_DLREADY 0x63
#define MULTIBOOT_MASTER_START_DL        0x64
#define MULTIBOOT_CLIENT_INFO            0x72
#define MULTIBOOT_CLIENT_DLREADY         0x73

/* Frames */
#define MULTIBOOT_CONNECTION_CHECK_WAIT 15
#define MULTIBOOT_HANDSHAKE_TIMEOUT     400

/* MultiBootParam.probeCount: 2 to 0xC4 while the header is sent, 0xE1 to 0xE8 the last handshake */
#define MULTIBOOT_PROBE_START_MASTER 0xD0
#define MULTIBOOT_PROBE_DLREADY      0xD1
#define MULTIBOOT_PROBE_HAND_SHAKE   0xE0
#define MULTIBOOT_PROBE_COMPLETE     0xE9

/* Results of multi_boot_main; a smaller number: the bits of REG_SIOCNT that were wrong */
#define MULTIBOOT_ERROR_NO_PROBE_TARGET   0x50
#define MULTIBOOT_ERROR_NO_DLREADY        0x60
#define MULTIBOOT_ERROR_BOOT_FAILURE      0x70
#define MULTIBOOT_ERROR_HANDSHAKE_FAILURE 0x71

/* MultiBootParam.serverType */
#define MULTIBOOT_SERVER_TYPE_NORMAL 0 /* a transfer per call */
#define MULTIBOOT_SERVER_TYPE_QUICK  1 /* waits for the transfers and does as many as possible */

struct MultiBootParam
{
    /* 00 */ u32 handShakeSend;
    /* 04 */ u32 handShakeExpected;
    /* 08 */ u32 systemWork[3];

    /* 14 */ u8 handshakeData;
    /* 15 */ u8 padding;
    /* 16 */ u16 handshakeTimeout;
    /* 18 */ u8 probeCount;

    /* 19 */ u8 clientData[MULTIBOOT_NCHILD];
    /* 1C */ u8 paletteData;
    /* 1D */ u8 responseBit; /* bits 1 to 3: the consoles that answer */
    /* 1E */ u8 clientBit;   /* bits 1 to 3: those that have the header */
    /* 1F */ u8 reserved1;

    /* 20 */ const u8 *bootSrc;
    /* 24 */ const u8 *bootEnd;
    /* 28 */ const u8 *master; /* the header that is sent first */
    /* 2C */ const u8 *reserved2[MULTIBOOT_NCHILD];
    /* 38 */ u32 systemWork2[4];

    /* 48 */ u8 sendFlag; /* a transfer was started */
    /* 49 */ u8 probeTargetBit;
    /* 4A */ u8 checkWait;
    /* 4B */ u8 serverType;
};

extern u16 gMultiBootRequiredData[MULTIBOOT_NCHILD];

void multi_boot_init(struct MultiBootParam *mp);
s32 multi_boot_main(struct MultiBootParam *mp);
s32 multi_boot_send(struct MultiBootParam *mp, u16 data);
void multi_boot_start_probe(struct MultiBootParam *mp);
void multi_boot_start_master(struct MultiBootParam *mp, const u8 *src, s32 length, u8 paletteColor,
                             s8 paletteSpeed);
s32 multi_boot_check_complete(struct MultiBootParam *mp);
s32 multi_boot_hand_shake(struct MultiBootParam *mp);
void multi_boot_wait_cycles(u32 cycles);
void multi_boot_wait_send_done(void);

#endif /* GUARD_MARIO_BROS_MULTIBOOT_H */
