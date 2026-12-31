#ifndef GUARD_FIELD_ROOM_STATE_H
#define GUARD_FIELD_ROOM_STATE_H

#include "global.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/unpack_job.h"
#include "struct/water_shot.h"
#include "system/heap.h"
#include "system/ram_routines.h"

void room_replace_palette(s32 unused, u32 bank, u32 index, s32 slot);

void set_vblank_handler(void (*handler)(void), u32 slot);

#endif /* GUARD_FIELD_ROOM_STATE_H */
