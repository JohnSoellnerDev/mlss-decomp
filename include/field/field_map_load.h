#ifndef GUARD_FIELD_FIELD_MAP_LOAD_H
#define GUARD_FIELD_FIELD_MAP_LOAD_H

#include "global.h"

struct FieldMap;
struct MapTile;
struct RingWipeTask;
struct RoomExit;

u8 area_get_layout(u32 unused, u16 areaIdx);
u8 area_get_area(u32 unused, u16 index);
struct RoomExit *room_get_exits(u16 index);
u16 area_count_entries(void);

#endif /* GUARD_FIELD_FIELD_MAP_LOAD_H */
