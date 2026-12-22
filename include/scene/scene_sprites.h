#ifndef GUARD_SCENE_SCENE_SPRITES_H
#define GUARD_SCENE_SCENE_SPRITES_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct Room;

/* Scene object sprites: sprite entries, hit lookup, description entries, the item message, palettes and
 * sprite setup. */

void room_write_save(struct Room *obj);
u32 room_find_bean_spot(struct Room *obj, struct FieldObj *entry);
void room_show_popup(struct Room *obj, s32 x, s32 y, s32 z, s32 h, s32 count, ByteArg unused,
                     ByteArg flagArg);
void room_build_item_message(struct Room *obj, u32 unused, u32 kind, u32 id, u32 flag);
void room_load_palettes(struct Room *obj, u16 id);
void room_create_sprites(struct Room *obj, u16 def);

#endif /* GUARD_SCENE_SCENE_SPRITES_H */
