#ifndef GUARD_FIELD_ROOM_BUILD_H
#define GUARD_FIELD_ROOM_BUILD_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct Room;

void room_write_save(struct Room *room);
u32 room_find_bean_spot(struct Room *room, struct FieldObj *entry);
void room_show_popup(struct Room *room, s32 x, s32 y, s32 z, s32 h, s32 count, BoolArg unused,
                     BoolArg flagArg);
void room_build_item_message(struct Room *room, u32 unused, u32 kind, u32 id, u32 flag);
void room_load_palettes(struct Room *room, u16 id);
void room_create_sprites(struct Room *room, u16 def);

void room_build_entries(struct Room *room, u32 def);
void room_build_blocks(struct Room *room);

#endif /* GUARD_FIELD_ROOM_BUILD_H */
