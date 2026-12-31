#ifndef GUARD_SCRIPT_FIELD_INLINE_H
#define GUARD_SCRIPT_FIELD_INLINE_H

#include "global.h"
#include "field/room_state.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/script.h"

/* What the files with the commands of the field scripts share. */

/* Instead of the number of an object: the one whose script runs, the leading bro */
#define ENTRY_OWN    0x3F
#define ENTRY_LEADER 0x40

#endif /* GUARD_SCRIPT_FIELD_INLINE_H */
