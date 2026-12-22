#ifndef GUARD_EFFECT_PARTICLE_POINTS_H
#define GUARD_EFFECT_PARTICLE_POINTS_H

#include "global.h"
#include "struct/vec.h"

struct Actor;
struct CellObj;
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
struct StripRec;
struct ViewModel;
struct ActorPart;

/* Pair-of-hero item and fall states at its start, then effect spawning, particles, the iris window effect
 * and 3D point lists. */

void obj_pair_midpoint_move_then_f3b4(struct Actor *obj);
void obj_timer_move_to_owner_then_f358(struct Actor *obj);
void obj_timer_pair_move_then_e640(struct Actor *obj);
void obj_slot_spawn_child_anim9(struct Actor *obj);
void obj_timer_release_child_start_motion(struct Actor *obj);
s32 obj_random_slot_link_then_next(struct Actor *obj, struct Actor *hit, s32 kind);
void obj_spawn_linked_child_jump(struct Actor *obj);
void obj_rebuild_after_motion(struct Actor *item);
void obj_state_spawn_child(struct Actor *obj);
void obj_fall_settle_step(struct Actor *obj);
void obj_begin_move_pair(struct Actor *obj);
void obj_timer_begin_move_to_data(struct Actor *obj);
void obj_timer_release_move_pair(struct Actor *obj);
void obj_state_idle_if_unlinked(struct Actor *obj);
s32 part_lookup_clear_11a(struct Actor *obj, struct Actor *partner, s32 kind);
s32 part_unlink_clear_11a(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_wait_link_then_timer(struct Actor *obj);
s32 obj_unlink_release_code(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_begin_jump_to_data(struct Actor *obj);
void obj_pose_active_arrive(struct Actor *obj);
void obj_lower_height_512(struct Actor *obj);
void obj_arrive_toggle_pose(struct Actor *obj);
void obj_action8_slot126_timer(struct Actor *obj);
s32 link_slot_lookup_clear_11c(struct Actor *obj, struct Actor *partner, s32 kind);
void obj_partner_action_timer(struct Actor *obj);
s32 sprite_state_chain_e(struct Actor *obj);
s32 obj_enter_load_code_entry(struct Actor *obj);
s32 obj_enter_select_code_entry_world(struct Actor *obj);
s32 obj_enter_wait_not_busy_then_e321(struct Actor *obj);
s32 obj_random_next_state(struct Actor *obj);
void obj_wait_not_busy_then_begin_pair(struct Actor *obj);
void obj_finish_now(struct Actor *obj);
void obj_load_code_entry_then_wait(struct Actor *obj);
void obj_select_code_entry_world(struct Actor *obj);
void obj_wait_not_busy_then_e321(struct Actor *obj);
void obj_wait_not_busy_action10(struct Actor *obj);
void obj_action10_pose_mode(struct Actor *obj);
void obj_pose_active_action11(struct Actor *obj);
void obj_pose_active_action11_notify(struct Actor *obj);
void obj_wait_idle_then_action12(struct Actor *obj);
void obj_pose_active_arrive_idle(struct Actor *obj);
void point_model_spawn(u32 x, u32 y, u32 z, u32 frames, void (*step)(struct PointModel *), u32 spriteId,
                       u32 recArg, u32 noPoints, u32 count, u32 mirrored, u32 flipX, const u32 *state,
                       u32 words);
void *effect_spawn_at(s32 type, s32 x, s32 y, s32 h, struct Actor *owner);
void fx_script_step(struct EffectTask *fx);
void fx_spawn_list_step(struct EffectTask *fx);
void fx_tick_move_records(struct EffectTask *fx);
u32 spawn_random_particle(struct SpriteNode *node, s16 *src);
u32 init_drift_particle(struct SpriteNode *node, s16 *src);
void step_particle(struct SpriteNode *node, s16 *params);
void orbit_point(struct SpriteNode *node);
void start_obj_frame(struct EffectTask *task);
void effect_obj_frame(struct EffectTask *task);
void chain_nodes_spawn_sprites(struct ChainLink *links, s32 count);
void enter_special_mode(u32 mode);
void leave_special_mode(void);
void build_iris_rows(s32 x, s32 y, s32 z, u32 radius);
void scale_point_list(s32 scaleX, s32 scaleY, s32 scaleZ);
void rotate_point_list_shifted(s32 angle);
void rotate_point_list_y(s32 angle);
void rotate_point_list(s32 angle);
void rasterize_outline_rows(s32 x, s32 y, s32 z);
void advance_path(struct EffectTask *task);
void show_frame_pair(u32 index);
void frame_copy_fade_clear(void);
void build_corner_affine_inverse(void);
void upload_strip_from_rec(struct Sprite *obj, struct StripRec *rec);
void upload_obj_strip(struct TaskNode *task);
void set_scroll_slot(s32 x, s32 y);
void copy_bg_block_flipped(struct TaskNode *task);
void stream_next_halfword(struct EffectTask *task);
void add_offset_to_records(s32 dx, s32 dy, s32 dz);
void load_records_from_stream(s16 *stream);
void reset_display_step(void);
struct ChainLink *effect_node_spawn_type3(s32 count, s32 x, s32 y, s32 z);
s32 scroll_slot_fill_fixed(struct SpriteNode *node, s16 *params, struct EffectTask *task);
s32 randomize_obj_params(struct SpriteNode *node, s16 *params);
void fall_and_bounce(struct SpriteNode *node, s16 *params);
void advance_z(struct SpriteNode *node, s16 *params);
void move_record_by_table(struct Actor *obj, u32 offsetTrack, u32 sizeTrack);
void start_obj_from_stream(struct EffectTask *task);
void start_stream_state_fe29(struct EffectTask *task);
void start_stream_state_232d(struct EffectTask *task);
void start_stream_state_faed(struct EffectTask *task);
void flush_pending_count(struct Sprite *sprite, struct ActorPart *part);
void count_down_then_stop(struct TaskNode *task);
u32 load_table_value(s32 *value, u32 index);
void update_scroll_shadows(struct TaskNode *task);
void dma_win0_from_buffer(u32 arg0, u32 arg1, u32 arg2, u32 arg3);
void release_or_update_rec(struct EffectTask *task);
void run_command_stream(struct EffectTask *task);
struct ViewModel *view_model_init_from_tris(struct ViewModel *model, struct ModelFace *tris, s32 count,
                                            u32 tile, u32 palette, u32 affine);
void view_model_project_faces(struct ViewModel *model, u32 *slotCounter);
void owner_obj_free_bufs_4_8(struct ViewModel *model, u32 flags);
struct SpinModel *spin_model_build_from_tris(struct SpinModel *model, struct ModelFace *tris, s32 count,
                                             u32 palette, u32 affine);
void spin_model_draw(struct SpinModel *arg, u32 *arg1);
void owner_obj_free_bufs_4_c(struct SpinModel *model, u32 flags);
void spin_cell_grid(struct CellObj *obj);
void reset_obj_hook(struct CellObj *obj, u32 kind);
struct CellObj *cell_obj_init_task(struct CellObj *obj, u32 kind, const u8 *tag, u32 unk22arg, u32 unk24arg);
void bg2_setup_text_layer(s32 n);
struct TaskNode *zoom_spin_start(s32 n);
void copy_scroll_and_start_dma(void);
void apply_bg_scroll_shadows(void);
void zoom_spin_task(struct TaskNode *task);
struct TaskNode *zoom_spin_start_layers(s32 dir);
void shadow_upload_tiles(void);
void place_layer_tile(s32 x, s32 y, s32 z, u32 layer, u32 slot);
void refresh_slot_flags(void);
u8 world_entry_ready(void);
void run_obj_entry(u32 arg);
void clear_obj_bg_vram(void);
u8 poll_flag_bd0(void);
void clear_ewram_from_obj(void);
s32 arc_coeffs_from_endpoints(s32 *outA, s32 *outB, s32 startX, s32 startY, s32 endX, s32 endY, s32 groundY,
                              s32 scale);
void tile_draw_rle_rows(u32 *dst, s32 pitch, s32 h, unsigned int x0, s32 row, s32 color, u8 *data);
u8 *set_text_buffer(u8 *buf);
u8 *iwram_copy_var_routines(u8 *buf);
void chain_links_step(struct ChainLink *links, s32 count);
struct SpinMesh *spin_mesh_build(struct SpinMesh *list, struct SpinMesh *parent, struct MeshTri *tris,
                                 s32 count);
struct OamNode *spin_mesh_emit_oam(struct SpinMesh *mesh, struct OamNode *oam, s32 n);
struct LightCtx *light_ctx_get_or_alloc(void);
s32 mesh_face_shade(struct MeshFace *face);
s32 light_obj_palette_for_shade(const u16 *pal, s32 shade);
void light_ctx_free(void);
void light_ctx_clear_pal_slots(void);
struct SpinMesh *node_list_remove_owned(struct SpinMesh *head, struct SpinMesh *key);
void node_list_mark_owned(struct SpinMesh *head, struct SpinMesh *key);
void stop_dma_channel(void);
void start_dma_window(void);
void clip_edges_to_lines(struct Vec2 *pts, s32 count);
void fill_iris_spans(s32 cx, s32 cy, s32 scale, s32 radius);
u8 start_window_buffer(s32 dmaChannel, u32 layers);
void line_scroll_fill_wave(s32 phase, s32 lines, s32 start, s32 amp, s32 freq);
void line_scroll_stop(void);
void line_scroll_start(s32 first, s32 last);
void start_dma0_line_copy(void);
void free_engine_block(void);
void load_engine_block(void);

#endif /* GUARD_EFFECT_PARTICLE_POINTS_H */
