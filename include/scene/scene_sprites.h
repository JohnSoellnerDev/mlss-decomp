#ifndef GUARD_SCENE_SCENE_SPRITES_H
#define GUARD_SCENE_SCENE_SPRITES_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct Room;

/* Scene object sprites: sprite entries, hit lookup, description entries, the item message, palettes and
 * sprite setup. */

void obj_fill_sprite_entry(struct Room *obj);
u32 obj_find_hit_entry(struct Room *obj, struct FieldObj *entry);
void obj_draw_desc_entries(struct Room *obj, s32 x, s32 y, s32 z, s32 h, s32 count, ByteArg unused,
                           ByteArg flagArg);
void obj_build_message(struct Room *obj, u32 unused, u32 kind, u32 id, u32 flag);
void obj_load_resources(struct Room *obj, u16 id);
void sprites_obj_setup_sprites(struct Room *obj, u16 def);

#endif /* GUARD_SCENE_SCENE_SPRITES_H */
