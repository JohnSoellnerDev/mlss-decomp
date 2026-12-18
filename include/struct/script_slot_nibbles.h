#ifndef GUARD_STRUCT_SCRIPT_SLOT_NIBBLES_H
#define GUARD_STRUCT_SCRIPT_SLOT_NIBBLES_H

#include "global.h"

/* Byte 0xFD of a slot's 0x100-byte script record (owner->state + 0x700 + slot * 0x100): the
 * record's own slot in the low nibble, the slot it is linked to in the high one. */
struct ScriptSlotNibbles
{
    u8 filler0[0xFD - 0x0];
    u8 ownSlot : 4;
    u8 linkedSlot : 4;
};

#endif // GUARD_STRUCT_SCRIPT_SLOT_NIBBLES_H
