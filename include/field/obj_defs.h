#ifndef GUARD_FIELD_OBJ_DEFS_H
#define GUARD_FIELD_OBJ_DEFS_H

#include "global.h"

struct FieldObj;
struct RoomZoneTable;

/* A list of the objects of a room, with the sprites and palettes they need (gRoomObjLists). The header has
 * how many there are (bits 0-5 sprites, 6-10 palettes, 11-15 objects) and the distances back to the three
 * tables. */
#define ROOM_OBJS_SPRITES(header) ((header) - (((header)[3] << 8) | (header)[2]))
#define ROOM_OBJS_PALETTES(header) ((header) - (((header)[5] << 8) | (header)[4]))
#define ROOM_OBJS_DEFS(header) ((header) - (((header)[7] << 8) | (header)[6]))
#define OBJ_DEF_SIZE 20

struct FieldObj *obj_load_def(u16 objList, u8 index, struct FieldObj *obj);
void enemy_body_load_def(u8 index, struct FieldObj *source, struct FieldObj *obj);
bool enemy_find_body_def(u16 objList, u8 *index, struct FieldObj *obj);
u32 room_objs_type(u16 objList, u8 index);
u8 room_objs_count(u16 objList, u8 *count);
u8 *room_objs_palettes(u16 objList, u8 *count);
u8 *room_objs_sprites(u16 objList, u8 *count);
struct RoomZoneTable *get_room_zones(u16 index);
u8 *get_room_blocks(u16 index);

#endif /* GUARD_FIELD_OBJ_DEFS_H */
