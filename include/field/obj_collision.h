#ifndef GUARD_FIELD_OBJ_COLLISION_H
#define GUARD_FIELD_OBJ_COLLISION_H

#include "global.h"

struct MapTile;

struct FieldObj;
struct RoomZone;
struct RoomZoneTable;
struct WaterShot;

/* What a bro's hammer and hand hit, and the shots: their start, flight and end. */

u8 bro_tool_hits_obj(struct FieldObj *obj, u32 mode, struct FieldObj **list, u32 count);
u8 bro_tool_hits_tile(struct FieldObj *obj, u32 mode);
void bro_scan_objs_above(struct FieldObj *obj, struct FieldObj **list, s32 count);
void shot_create_sprite(struct WaterShot *obj);
void shot_start(struct WaterShot *obj, u32 kind, struct FieldObj *src, s32 frame);
void shot_step(struct WaterShot *obj, struct FieldObj **list, u32 count);
void shot_update_priority(struct WaterShot *obj);
struct RoomZone *shot_find_zone(struct WaterShot *obj, struct RoomZoneTable *table);
void shot_resolve_contacts(struct WaterShot *obj, struct FieldObj **list, s32 count);
u8 shot_stop_at_tiles(struct WaterShot *obj);
void shot_settle_on_tiles(struct WaterShot *obj);
struct MapTile *cell_offsets(struct WaterShot *obj, s32 x, s32 y, s32 *floor, s32 *blockBottom,
                             s32 *blockTop);

#endif /* GUARD_FIELD_OBJ_COLLISION_H */
