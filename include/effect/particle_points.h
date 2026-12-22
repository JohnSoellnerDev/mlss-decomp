#ifndef GUARD_EFFECT_PARTICLE_POINTS_H
#define GUARD_EFFECT_PARTICLE_POINTS_H

#include "global.h"
#include "struct/vec.h"

struct Actor;
struct CellGrid;
struct ChainLink;
struct EffectTask;
struct PointModel;
struct LightCtx;
struct MeshFace;
struct MeshTri;
struct ModelFace;
struct OamNode;
struct SpinMesh;
struct SpinModel;
struct SpriteNode;
struct TaskNode;
struct Sprite;
struct TileStrip;
struct ViewModel;
struct ActorPart;

/* Popple's battle AI, then the engine of the battle effects: effect scripts, particles, a shape of light, pictures
 * on BG2, models of triangles, shaped windows and wavy lines. */

void popple_steal_walk_up(struct Actor *obj);
void popple_steal_dash(struct Actor *obj);
void popple_steal_step_back(struct Actor *obj);
void popple_steal_show_loot(struct Actor *obj);
void popple_steal_walk_home(struct Actor *obj);
s32 popple_steal_touch(struct Actor *obj, struct Actor *hit, s32 kind);
void actor_toss_used_item(struct Actor *obj);
void used_item_fly(struct Actor *item);
void popple_throw_item_release(struct Actor *obj);
void thrown_item_fly(struct Actor *obj);
void popple_rush_walk_up(struct Actor *obj);
void popple_rush_dash(struct Actor *obj);
void popple_rush_step_back(struct Actor *obj);
void popple_rush_end(struct Actor *obj);
s32 popple_rush_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
s32 popple_rush_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void popple_rush_wind_up(struct Actor *obj);
s32 thrown_item_caught(struct Actor *obj, struct Actor *partner, s32 kind);
void thrown_item_start(struct Actor *obj);
void popple_throw_item_end(struct Actor *obj);
void hero_robbed_sink(struct Actor *obj);
void popple_steal_end(struct Actor *obj);
void popple_steal_dash_end(struct Actor *obj);
s32 popple_steal_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void popple_steal_wind_up(struct Actor *obj);
s32 popple_rush(struct Actor *obj);
s32 popple_throw_item(struct Actor *obj);
s32 popple_use_item(struct Actor *obj);
s32 popple_steal(struct Actor *obj);
s32 popple_random_attack(struct Actor *obj);
void popple_rush_wait(struct Actor *obj);
void thrown_item_remove(struct Actor *obj);
void popple_throw_item_take(struct Actor *obj);
void popple_use_item_take(struct Actor *obj);
void popple_steal_wait(struct Actor *obj);
void popple_throw_item_wind_up(struct Actor *obj);
void popple_use_item_wind_up(struct Actor *obj);
void popple_throw_item_swing(struct Actor *obj);
void popple_use_item_swing(struct Actor *obj);
void popple_use_item_toss(struct Actor *obj);
void popple_use_item_end(struct Actor *obj);
void point_model_spawn(u32 x, u32 y, u32 z, u32 frames, void (*step)(struct PointModel *), u32 spriteId,
                       u32 anim, u32 noPoints, u32 count, u32 mirrored, u32 flipX, const u32 *state,
                       u32 stateWords);
void *effect_spawn_at(s32 type, s32 x, s32 y, s32 h, struct Actor *owner);
void fx_script_step(struct EffectTask *fx);
void fx_spawn_list_step(struct EffectTask *fx);
void fx_keyframes_step(struct EffectTask *fx);
u32 particle_starfield_init(struct SpriteNode *node, s16 *src);
u32 particle_fountain_init(struct SpriteNode *node, s16 *src);
void particle_spiral_step(struct SpriteNode *node, s16 *params);
void particle_orbit_step(struct SpriteNode *node);
void fx_particles_start(struct EffectTask *task);
void fx_particles_step(struct EffectTask *task);
void chain_step_and_draw(struct ChainLink *links, s32 count);
void light_shape_start(u32 color);
void light_shape_stop(void);
void light_shape_draw_circle(s32 x, s32 y, s32 z, u32 radius);
void light_shape_scale(s32 scaleX, s32 scaleY, s32 scaleZ);
void light_shape_rotate_x(s32 angle);
void light_shape_rotate_y(s32 angle);
void light_shape_rotate_z(s32 angle);
void light_shape_draw_polygon(s32 x, s32 y, s32 z);
void fx_move_map_step(struct EffectTask *task);
void fx_picture_show(u32 index);
void fx_picture_remove(void);
void build_corner_affine_inverse(void);
void sprite_copy_tile_strip(struct Sprite *obj, struct TileStrip *rec);
void fx_picture_copy_tiles(struct TaskNode *task);
void fx_picture_scroll(s32 x, s32 y);
void fx_picture_load_map(struct TaskNode *task);
void fx_move_map_start(struct EffectTask *task);
void light_shape_move(s32 dx, s32 dy, s32 dz);
void light_shape_load_points(s16 *stream);
void light_shape_first_vblank(void);
struct ChainLink *chain_create(s32 count, s32 x, s32 y, s32 z);
s32 particle_orbit_init(struct SpriteNode *node, s16 *params, struct EffectTask *task);
s32 particle_spiral_init(struct SpriteNode *node, s16 *params);
void particle_fountain_step(struct SpriteNode *node, s16 *params);
void particle_starfield_step(struct SpriteNode *node, s16 *params);
void actor_apply_keyframes(struct Actor *obj, u32 offsetTrack, u32 sizeTrack);
void fx_sprite_start(struct EffectTask *task);
void fx_spawn_list_start(struct EffectTask *task);
void fx_sequence_start(struct EffectTask *task);
void fx_script_start(struct EffectTask *task);
void actor_end_fx_action(struct Sprite *sprite, struct ActorPart *part);
void fx_dim_countdown(struct TaskNode *task);
u32 fx_script_word(s32 *value, u32 index);
void fx_picture_scroll_step(struct TaskNode *task);
void light_shape_vblank(u32 arg0, u32 arg1, u32 arg2, u32 arg3);
void fx_sprite_step(struct EffectTask *task);
void fx_sequence_step(struct EffectTask *task);
struct ViewModel *view_model_build(struct ViewModel *model, struct ModelFace *tris, s32 count, u32 tile,
                                   u32 palette, u32 affine);
void view_model_draw(struct ViewModel *model, u32 *slotCounter);
void view_model_free(struct ViewModel *model, u32 flags);
struct SpinModel *spin_model_build(struct SpinModel *model, struct ModelFace *tris, s32 count, u32 palette,
                                   u32 affine);
void spin_model_draw(struct SpinModel *model, u32 *matrixCount);
void spin_model_free(struct SpinModel *model, u32 flags);
void cell_grid_step(struct CellGrid *obj);
void cell_grid_destroy(struct CellGrid *obj, u32 kind);
struct CellGrid *cell_grid_init(struct CellGrid *obj, u32 kind, const u8 *tag, u32 tile, u32 palette);
void zoom_spin_load_bg2(s32 n);
struct TaskNode *zoom_spin_start(s32 n);
void zoom_spin_vblank(void);
void zoom_spin_end_vblank(void);
void zoom_spin_task(struct TaskNode *task);
struct TaskNode *zoom_spin_start_swapped(s32 dir);
void shadow_upload_tiles(void);
void place_layer_tile(s32 x, s32 y, s32 z, u32 layer, u32 slot);
void layer_tile_find_free_palettes(void);
u8 battle_fade_running(void);
void battle_fade_in(u32 arg);
void battle_clear_bg_vram(void);
u8 battle_setup_busy(void);
void battle_fill_palettes(void);
s32 jump_solve_speed(s32 *outVx, s32 *outVy, s32 startX, s32 startY, s32 endX, s32 endY, s32 topY,
                     s32 gravity);
void tile_draw_rle_rows(u32 *dst, s32 pitch, s32 h, unsigned int x0, s32 row, s32 color, u8 *data);
u8 *rect_fill_load(u8 *buf);
u8 *var_block_routines_load(u8 *buf);
void chain_links_step(struct ChainLink *links, s32 count);
struct SpinMesh *spin_mesh_build(struct SpinMesh *list, struct SpinMesh *parent, struct MeshTri *tris,
                                 s32 count);
struct OamNode *spin_mesh_emit_oam(struct SpinMesh *mesh, struct OamNode *oam, s32 n);
struct LightCtx *light_ctx_get_or_alloc(void);
s32 mesh_face_shade(struct MeshFace *face);
s32 light_obj_palette_for_shade(const u16 *pal, s32 shade);
void light_ctx_free(void);
void light_ctx_clear_pal_slots(void);
struct SpinMesh *spin_mesh_remove(struct SpinMesh *head, struct SpinMesh *key);
void spin_mesh_mark_children(struct SpinMesh *head, struct SpinMesh *key);
void line_window_stop(void);
void line_window_vblank(void);
void line_window_draw_polygon(struct Vec2 *pts, s32 count);
void line_window_draw_ellipse(s32 cx, s32 cy, s32 scale, s32 radius);
u8 line_window_start(s32 dmaChannel, u32 layers);
void line_scroll_fill_wave(s32 phase, s32 lines, s32 start, s32 amp, s32 freq);
void line_scroll_stop(void);
void line_scroll_start(s32 first, s32 last);
void line_scroll_vblank(void);
void free_engine_block(void);
void load_engine_block(void);

#endif /* GUARD_EFFECT_PARTICLE_POINTS_H */
