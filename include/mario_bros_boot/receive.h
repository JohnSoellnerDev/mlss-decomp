#ifndef GUARD_MARIO_BROS_BOOT_RECEIVE_H
#define GUARD_MARIO_BROS_BOOT_RECEIVE_H

#include "global.h"

/* What comes over the cable, in this order */
enum BootBlock
{
    BOOT_BLOCK_BG_TILES,
    BOOT_BLOCK_OBJ_TILES_2,
    BOOT_BLOCK_PROGRAM,
    BOOT_BLOCK_OBJ_TILES_1,
    BOOT_BLOCK_COUNT
};

/* gBootLinkState: the consoles find each other in multiplayer mode, and the data goes from one to the next in normal
 * mode with 32 bits. */
enum BootLinkState
{
    BOOT_LINK_BEGIN,
    BOOT_LINK_FIND_ALL,
    BOOT_LINK_CHILD_FOUND_ALL,
    BOOT_LINK_CHILD_READY,
    BOOT_LINK_PARENT_FOUND_ALL, /* the parent waits some frames until the others are ready */
    BOOT_LINK_BEGIN_BLOCK = 9,
    BOOT_LINK_BLOCK,
    BOOT_LINK_PARENT_SENT,
    BOOT_LINK_MULTI_MODE = 13,
    BOOT_LINK_END_BLOCK,
    BOOT_LINK_NEXT_BLOCK
};

extern u8 gBootPlayer;       /* the number of this console: 0 sends the battle */
extern u8 gBootPartnerCount; /* the others */
extern u8 gBootLinkState;
extern u8 gBootReceiving; /* 0: the transfer has failed */
extern u8 gBootComplete;
extern u32 gBootBytesDone;
extern u32 gBootBytesTotal;

extern u8 gBootBlock;                                /* enum BootBlock: the one that comes now */
extern const u8 *gBootBlockSource[BOOT_BLOCK_COUNT]; /* in the cartridge of the parent */
extern u8 *gBootBlockBuffer[BOOT_BLOCK_COUNT];
extern u8 *gBootBlockEnd[BOOT_BLOCK_COUNT];
extern const u32 *gBootSendPos;
extern u32 *gBootRecvPos;
extern u32 *gBootRecvEnd;
extern u32 gBootSendSum;
extern u32 gBootRecvSum;
extern u8 gBootUnused3000CC8; /* only cleared */

extern u32 gBootSerialIntrCode[0x400]; /* copy of boot_serial_intr */

void boot_serial_start(void);
void boot_serial_begin_block(void);
void boot_serial_intr(void);
void boot_phase_step(void);

#endif /* GUARD_MARIO_BROS_BOOT_RECEIVE_H */
