#ifndef GUARD_FIELD_OBJ_ENTRY_UPDATE_H
#define GUARD_FIELD_OBJ_ENTRY_UPDATE_H

#include "global.h"
#include "stack_arg.h"

struct MapPicture;

struct FieldMap;

struct BattleMap;

struct MenuMap;

struct MapTile;
struct Room;
struct Task;
struct TaskObj;

/* Point-model gfx step of a pair object, field object entry update, and the OAM writers for field object
 * parts. */

void update_obj_gfx_state(struct Room *obj);
u8 obj_flag_291_bit0(struct Room *obj);
void obj_update_entry(struct Task *task);
void obj_update_oam(struct Task *task);
u16 *build_sprite_oam(struct Task *task, u16 *oam, u32 part_index, u32 flip);
void decode_coord_mode(u32 bank, u32 index, s32 frame, u8 *outRecord, u8 *outFlip);
void entry_update_task_remove(struct TaskObj *obj, u32 kind);
struct TaskObj *entry_update_task_insert(struct TaskObj *obj, u8 kind, const u8 *tag);
struct TaskObj *obj_update_oam_task_insert(struct TaskObj *obj, u8 kind, const u8 *tag);
struct MapTile *tile_query(struct FieldMap *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC,
                           ByteArg adjustArg, ByteArg flagArg);

#endif /* GUARD_FIELD_OBJ_ENTRY_UPDATE_H */
