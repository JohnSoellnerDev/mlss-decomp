#ifndef GUARD_EFFECT_EFFECT_SCENE_H
#define GUARD_EFFECT_EFFECT_SCENE_H

#include "global.h"
#include "struct/vec2.h"

struct EffectChild;
struct EffectHead;
struct BaseObj;
struct EffectObj;
struct EffectWorld;
struct TileRing;

/* Effect scene: the scrolling tile ring with its ground lookups, the effect scene setup, and the drop,
 * banner and sliding-sprite effects. */

void obj_setup_tiles(struct TileRing *ring, const void *packedMap, s16 mapW, s16 mapH, s32 x, s32 y,
                     s32 vramDest, u32 *surfaces);
void obj_fill_tilemap32(struct TileRing *ring, u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 vramDest,
                        u32 *surfaces);
void obj_scroll_tile_ring(struct TileRing *obj, u32 x, u32 y);
u32 classify_tile_code(void *obj, u32 tile, s32 row);
u32 obj_classify_row(struct TileRing *obj, u32 col);
s16 view_coord(struct TileRing *obj, s32 pos);
s16 scan_special_run(struct TileRing *obj, s32 xpos, s32 ypos);
s32 tile_step_by_mode(struct TileRing *obj, s32 pos);
s32 view_angle(struct TileRing *obj, s32 x, s32 y);
void obj_build_tile_table(struct TileRing *obj);
u32 scan_classify_rows_down(struct TileRing *obj, u32 x, u32 y);
u32 scan_classify_rows_up(struct TileRing *obj, u32 x, u32 y);
u32 tile_col_entry(struct TileRing *obj, u32 x);
void dma3_copy_tilemap(struct TileRing *obj);
void obj_free_tile_bufs(struct TileRing *obj);
void obj_free_tiles(struct TileRing *obj, u32 flags);
struct TileRing *obj_clear_tile_ptrs(struct TileRing *obj);
void obj_task_update(struct EffectObj *obj);
void update_objects_frame(void);
void effect_release_cls980(struct EffectObj *obj, u32 kind);
struct EffectObj *effect_ctor_cls980(struct EffectObj *obj, u8 kind, const u8 *tag);
void init_bg_gfx(struct EffectWorld *scene);
u32 pos_in_view_box(struct EffectObj *obj, struct EffectObj *other);
void *obj_add_task(struct EffectObj *obj, u8 kind, const u8 *tag);
void obj_step_clamped(struct EffectObj *obj);
void stub_nop_08161ff8(void);
struct EffectChild *obj_init_ex(struct EffectObj *obj, void *src, void *parent, s32 extra);
void obj_effect_child_method(struct EffectObj *obj);
void obj_advance_pos(struct EffectObj *obj);
void obj_set_pos_pair(struct EffectObj *obj, u32 *src);
void obj_sprite_pos_rel_cam(struct EffectObj *obj, struct Vec2 *camera);
void sprites_obj_refresh_sprite(struct EffectObj *obj, u32 update);
void obj_release_child_131c(struct EffectObj *obj);
void obj_create_child(struct EffectObj *obj, u32 arg);
s32 stub_return_zero_08162174(void);
void obj_release_both(struct EffectObj *obj, u32 flags);
struct EffectObj *effect_sub_init_cls9e8(struct EffectObj *obj, struct EffectHead *src, s32 arg);
s32 effect_step(struct EffectObj *effect, struct EffectWorld *scene);
void obj_set_class_ea60(struct EffectObj *obj, u32 flags);
struct EffectObj *obj_init_class_ea30(struct EffectObj *obj);
void stub_nop_081623c4(void);
void obj_set_class_ea60_b(struct EffectObj *obj, u32 flags);
void obj_init_class_ea48(struct EffectObj *obj);
s32 stub_return_zero_081623f8(void);
void obj_set_class_ea60_c(struct EffectObj *obj, u32 free_flag);
void obj_init_class_ea60(struct EffectObj *obj);
void effect_dma_callback(void);
void obj_set_class_ea78(struct EffectObj *obj, u32 flags);
void *init_cls_ea78(struct EffectObj *obj);
void stub_nop_081624b0(void);
void obj_set_class_ea88(struct BaseObj *obj, u32 flags);
void obj_set_class_ea88_keep(struct BaseObj *obj);

#endif /* GUARD_EFFECT_EFFECT_SCENE_H */
