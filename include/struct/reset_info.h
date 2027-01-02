#ifndef GUARD_STRUCT_RESET_INFO_H
#define GUARD_STRUCT_RESET_INFO_H

#include "global.h"

enum BootMode
{
    BOOT_NORMAL,
    BOOT_MARIO_BROS, /* the title started Mario Bros. */
    BOOT_RESTARTED   /* it is over */
};

/* The last 8 bytes of EWRAM, which survive a reset. The game and Mario Bros. pass the record
 * of Mario Bros. and the settings to each other here. */
struct ResetInfo
{
    u32 score; /* struct ScoreRecord */
    u8 phase;
    u8 filler5; /* unknown */

    u8             : 7;
    u8 recordSaved : 1; /* save_mario_bros_record could save the record */
    u8 bootMode    : 2; /* enum BootMode */
    u8 easySleep   : 1;
    u8 autoSleep   : 1;
    u8 lang        : 3;
    u8 gbPlayer    : 1;
};

#define gResetInfo (*(ResetInfo *)(EWRAM_END - 8))

#endif /* GUARD_STRUCT_RESET_INFO_H */
