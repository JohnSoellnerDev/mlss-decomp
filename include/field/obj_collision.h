#ifndef GUARD_FIELD_OBJ_COLLISION_H
#define GUARD_FIELD_OBJ_COLLISION_H

#include "global.h"

struct MapTile;

struct TileObj;

/* Object contact scans, attached sprite setup, projectile step, overlap resolution, wall snapping and
 * motion sweep across tiles. */

u8 find_obj_contact(struct TileObj *obj, u32 mode, struct TileObj **list, u32 count);
u8 probe_obj_cells(struct TileObj *obj, u32 mode);
void obj_scan_contacts(struct TileObj *obj, struct TileObj **list, s32 count);
void attached_sprite_obj_setup_sprite(struct TileObj *obj);
void obj_init_from_table(struct TileObj *obj, u32 kind, struct TileObj *src, s32 frame);
void obj_advance_step(struct TileObj *obj, void *list, u32 count);
void update_footprint_level(struct TileObj *obj);
u8 *find_entry_containing(struct TileObj *obj, u8 *table);
void resolve_obj_overlap(struct TileObj *obj, struct TileObj **list, s32 count);
u8 obj_snap_to_tile_walls(struct TileObj *obj);
void sweep_obj_motion(struct TileObj *obj);
struct MapTile *cell_offsets(struct TileObj *obj, s16 x, s16 y, u32 *outA, u32 *outB, u32 *outC);

#endif /* GUARD_FIELD_OBJ_COLLISION_H */
