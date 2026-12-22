#ifndef GUARD_SCENE_SCENE_OBJ_STATE_H
#define GUARD_SCENE_SCENE_OBJ_STATE_H

#include "global.h"
#include "stack_arg.h"

struct BdObj;
struct FieldObj;
struct Room;

/* Scene object state helpers: unload, state and flag setters, palette and table loads, tile DMA, entry
 * sprites and frame handler slots. */

void unload_scene(struct Room *obj);
void set_scene_slot(struct Room *obj, s32 slot);
void set_scene_state(struct Room *obj, u32 flag, u32 mode);
void set_obj_flags_12c_bit1(struct Room *obj);
void set_obj_flags_12c_bit0(struct Room *obj);
void enter_scene_mode2(struct Room *obj);
void set_obj_12c_field(struct Room *obj, u32 menuId);
void flush_dirty_blocks(struct Room *obj);
void load_dirty_blocks(struct Room *obj, u32 maskHi, u16 maskLo);
void set_obj_fc_state(struct Room *obj, s32 value);
void call_7380_for_state(struct Room *obj);
void sync_and_draw_obj(struct Room *obj, u32 loadBlocks, u32 p2, u16 p3, u16 p5, u16 p6);
void clear_bd4_bit6(struct BdObj *obj);
void destroy_obj_children(struct Room *obj);
void process_obj_item_list(struct Room *obj);
void resolve_ids_14b8(struct Room *obj);
void load_id_table_13b4(struct Room *obj, u16 bank);
void queue_tile_dmas(struct Room *obj);
void load_table_14b8(struct Room *obj);
void load_table_13b4(struct Room *obj);
void update_entry_sprites(struct Room *obj);
void unlink_entry_sprites(struct Room *obj);
void draw_desc_with_offset(struct Room *obj, struct FieldObj *desc, u32 count, ByteArg flag, s32 offset,
                           ByteArg flagB);
void finish_obj_fc(struct Room *obj);
void release_obj_resource_if_idle(struct Room *obj);
void reset_obj_fc(struct Room *obj, s32 flag);
void clear_208_bit1_set_351_bit6(struct Room *obj);
void set_208_bit1_copy_100(struct Room *obj);
void reset_slot_50(struct Room *obj);
void set_0d80_slot(void (*handler)(void), u32 slot);
void reset_0d80_table(void);
void call_0d80_handlers(void);
void init_obj_slots(struct Room *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_STATE_H */
