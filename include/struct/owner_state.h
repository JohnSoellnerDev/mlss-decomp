#ifndef GUARD_STRUCT_OWNER_STATE_H
#define GUARD_STRUCT_OWNER_STATE_H

#include "global.h"
#include "struct/script_thread.h"
#include "world_shake.h"

struct OwnerState
{
    struct ScriptThread threads[13];
    u32 handles[32]; /* counted in busy9A2 bits 1-7 */
    u8 vars[0x994 - 0x908]; /* script variables (rd_vars) */
    u32 curSlot; /* slot of the thread being run (a script variable) */
    u8 bgArg998[4]; /* given to flags_vars_setup_bg_layer by owner_init_entry */
    u8 params[4]; /* rd_params */
    u8 cur9A0;
    u8 mode9A1;
    u8 busy9A2;
    u8 flags9A3;
    u8 filler9A4[0x1788 - 0x9A4];
    u32 flags1788;
    u8 filler178C[0x1798 - 0x178C];
    u32 flags1798;
    u8 slotCode;
    struct ShakeCtrl shakeCtrl; /* SHAKE_CTRL */
    struct ShakeTimer shake; /* SHAKE_TIMING, SHAKE_PERIOD */
};

#endif // GUARD_STRUCT_OWNER_STATE_H
