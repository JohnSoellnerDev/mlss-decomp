#ifndef GUARD_SCENE_SCENE_OBJ_STATE_H
#define GUARD_SCENE_SCENE_OBJ_STATE_H

#include "global.h"
#include "stack_arg.h"

struct BdObj;
struct SceneObj;

/* Scene object state helpers: unload, state and flag setters, palette and table loads, tile DMA, entry sprites and frame handler slots. */

void unload_scene(struct SceneObj *obj);
void set_scene_slot(struct SceneObj *obj, s32 slot);
void set_scene_state(struct SceneObj *obj, u32 flag, u32 mode);
void set_obj_flags_12c_bit1(struct SceneObj *obj);
void set_obj_flags_12c_bit0(struct SceneObj *obj);
void enter_scene_mode2(struct SceneObj *obj);
void set_obj_12c_field(struct SceneObj *obj, u32 menuId);
void flush_dirty_blocks(struct SceneObj *obj);
void load_dirty_blocks(struct SceneObj *obj, u32 maskHi, u16 maskLo);
void set_obj_fc_state(struct SceneObj *obj, s32 value);
void call_7380_for_state(struct SceneObj *obj);
void sync_and_draw_obj(struct SceneObj *obj, u32 loadBlocks, u32 p2, u16 p3, u16 p5, u16 p6);
void clear_bd4_bit6(struct BdObj *obj);
void destroy_obj_children(struct SceneObj *obj);
void process_obj_item_list(struct SceneObj *obj);
void resolve_ids_14b8(struct SceneObj *obj);
void load_id_table_13b4(struct SceneObj *obj, u16 bank);
void queue_tile_dmas(struct SceneObj *obj);
void load_table_14b8(struct SceneObj *obj);
void load_table_13b4(struct SceneObj *obj);
void update_entry_sprites(struct SceneObj *obj);
void unlink_entry_sprites(struct SceneObj *obj);
void draw_desc_with_offset(void *obj, void *desc, u32 count, ByteArg flag, s32 offset, ByteArg flagB);
void finish_obj_fc(struct SceneObj *obj);
void release_obj_resource_if_idle(struct SceneObj *obj);
void reset_obj_fc(struct SceneObj *obj, s32 flag);
void clear_208_bit1_set_351_bit6(struct SceneObj *obj);
void set_208_bit1_copy_100(struct SceneObj *obj);
void reset_slot_50(struct SceneObj *obj);
void set_0d80_slot(void (*handler)(void), u32 slot);
void reset_0d80_table(void);
void call_0d80_handlers(void);
void init_obj_slots(struct SceneObj *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_STATE_H */
