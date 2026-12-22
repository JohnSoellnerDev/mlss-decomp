#ifndef GUARD_FIELD_OBJ_COLLISION_H
#define GUARD_FIELD_OBJ_COLLISION_H

#include "global.h"

struct MapTile;

struct FieldObj;
struct RoomZone;
struct RoomZoneTable;
struct WaterShot;

/* Object contact scans, attached sprite setup, projectile step, overlap resolution, wall snapping and
 * motion sweep across tiles. */

u8 find_obj_contact(struct FieldObj *obj, u32 mode, struct FieldObj **list, u32 count);
u8 probe_obj_cells(struct FieldObj *obj, u32 mode);
void obj_scan_contacts(struct FieldObj *obj, struct FieldObj **list, s32 count);
void attached_sprite_obj_setup_sprite(struct WaterShot *obj);
void obj_init_from_table(struct WaterShot *obj, u32 kind, struct FieldObj *src, s32 frame);
void obj_advance_step(struct WaterShot *obj, struct FieldObj **list, u32 count);
void update_footprint_level(struct WaterShot *obj);
struct RoomZone *find_entry_containing(struct WaterShot *obj, struct RoomZoneTable *table);
void resolve_obj_overlap(struct WaterShot *obj, struct FieldObj **list, s32 count);
u8 obj_snap_to_tile_walls(struct WaterShot *obj);
void sweep_obj_motion(struct WaterShot *obj);
struct MapTile *cell_offsets(struct WaterShot *obj, s16 x, s16 y, u32 *outA, u32 *outB, u32 *outC);

#endif /* GUARD_FIELD_OBJ_COLLISION_H */
