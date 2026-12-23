#ifndef GUARD_FIELD_SHOT_H
#define GUARD_FIELD_SHOT_H

#include "global.h"
#include "struct/field_obj_class.h"

struct FieldObj;
struct MapTile;
struct RoomZone;
struct RoomZoneTable;
struct WaterShot;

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

void shot_place_sprite(struct WaterShot *shot, s16 camX, s16 camY);
void shot_end(struct WaterShot *shot);
void shot_store_previous(struct WaterShot *shot);
struct WaterShot *shot_init(struct WaterShot *shot, u32 slot);

#endif /* GUARD_FIELD_SHOT_H */
