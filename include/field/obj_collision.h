#ifndef GUARD_FIELD_OBJ_COLLISION_H
#define GUARD_FIELD_OBJ_COLLISION_H

#include "global.h"

struct MapTile;

struct FieldObj;
struct RoomZone;
struct RoomZoneTable;
struct WaterShot;

/* What a bro's hammer and hand hit, and the shots: their start, flight and end. */

u8 bro_tool_hits_obj(struct FieldObj *bro, u32 tool, struct FieldObj **list, u32 count);
u8 bro_tool_hits_tile(struct FieldObj *bro, u32 tool);
void bro_scan_objs_above(struct FieldObj *bro, struct FieldObj **list, s32 count);
void shot_create_sprite(struct WaterShot *shot);
void shot_start(struct WaterShot *shot, u32 kind, struct FieldObj *bro, s32 frame);
void shot_step(struct WaterShot *shot, struct FieldObj **list, u32 count);
void shot_update_priority(struct WaterShot *shot);
struct RoomZone *shot_find_zone(struct WaterShot *shot, struct RoomZoneTable *table);
void shot_resolve_contacts(struct WaterShot *shot, struct FieldObj **list, s32 count);
u8 shot_stop_at_tiles(struct WaterShot *shot);
void shot_settle_on_tiles(struct WaterShot *shot);
struct MapTile *shot_tile_heights(struct WaterShot *shot, s32 x, s32 y, s32 *floor, s32 *blockBottom,
                                  s32 *blockTop);

#endif /* GUARD_FIELD_OBJ_COLLISION_H */
