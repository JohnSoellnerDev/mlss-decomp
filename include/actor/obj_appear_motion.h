#ifndef GUARD_ACTOR_OBJ_APPEAR_MOTION_H
#define GUARD_ACTOR_OBJ_APPEAR_MOTION_H

#include "global.h"

struct AnimSub;
struct Actor;
struct ObjListNode;
struct Sprite;
struct ObjCallback8;
struct ObjList;

/* Appearing objects: follow modes, motion steps, sub-sprite animation, object lists, blend fades and
 * interpolation. */

u32 obj_pick_follow_mode(struct Actor *obj);
void appear_motion_obj_fall_step(struct Actor *obj);
void appear_motion_obj_orbit_step(struct Actor *obj);
void obj_orbit_step_fixed(struct Actor *obj);
s32 obj_step_toward_target_081350A0(struct Actor *obj);
void obj_integrate_and_speed(struct Actor *m);
u32 obj_step_accum_clamp(struct Actor *obj);
void appear_motion_obj_track_step(struct Actor *obj);
void item_attach_sprite_8(struct AnimSub *sub, u32 bank, u32 index, u32 with_size, u32 anim, u32 prio);
void anim_update_frame(struct AnimSub *sub);
void anim_place_record(struct AnimSub *sub, s32 off_x, s32 off_y);
void scene_obj_list_pass(struct ObjList *head);
u32 list_get_head_tail_count(struct ObjList *list);
struct ObjListNode *list_get_tail(struct ObjList *list);
struct ObjListNode *list_get_head(struct ObjList *list);
u32 list_contains_node(struct ObjList *list, struct ObjListNode *node);
void list_drain(struct ObjList *list);
void list_remove_node(struct ObjList *list, struct ObjListNode *node);
void list_append_node(struct ObjList *list, struct ObjListNode *node);
void obj_list_drain_free(struct ObjList *obj, u32 flags);
void init_obj_list_vt_de08(struct ObjList *list);
u32 obj_is_idle_08135604(struct AnimSub *sub);
void obj_zone_update(struct AnimSub *sub);
u32 anim_refresh(struct AnimSub *sub);
u32 anim_refresh_entry(struct AnimSub *sub);
u8 obj_field_accessors_10_30(struct AnimSub *sub);
void anim_sub_set_pos(struct AnimSub *sub, void (*callback)(struct Sprite *, s32), s32 callbackArg);
void anim_sub_set_byte_1c(struct AnimSub *sub, u8 value);
u32 anim_sub_get_bottom(struct AnimSub *sub);
u32 anim_sub_get_height(struct AnimSub *sub);
u32 anim_sub_get_y(struct AnimSub *sub);
u32 anim_sub_get_x(struct AnimSub *sub);
void anim_sub_copy_pos(struct AnimSub *sub, u32 *out);
void anim_sub_set_pos_size(struct AnimSub *sub, u32 x, u32 y, u32 z);
u16 anim_sub_get_field_1e(struct AnimSub *sub);
u32 anim_sub_get_field_1e_hi(struct AnimSub *sub);
void anim_sub_set_field_1e(struct AnimSub *sub, u16 value);
void anim_sub_set_field_1e_hi(struct AnimSub *sub, u32 value);
void anim_sub_set_field_10(struct AnimSub *sub, const u8 *frames);
void anim_sub_set_field_14(struct AnimSub *sub, const u8 *recordBases);
void release_item_c(struct AnimSub *sub);
void release_item_8(struct AnimSub *sub);
void item_attach_sprite_c(struct AnimSub *sub, u32 bank, u32 index, u32 withSize, u32 recordId, u32 flags);
void init_appear_obj_base(struct AnimSub *sub);
void release_items_free(struct AnimSub *sub, u32 flags);
struct AnimSub *init_appear_sub_item(struct AnimSub *sub, u32 bank, u32 index, u32 with_size, u32 anim,
                                     u32 prio);
struct AnimSub *init_appear_sub_base(struct AnimSub *sub);
s8 blend_fade_step(struct ObjCallback8 *obj);
s8 blend_timer_done(struct ObjCallback8 *obj);
void obj_callback_8_start_fade(struct ObjCallback8 *obj, u16 mode, u16 frames);
void obj_callback_8_reset_blend(struct ObjCallback8 *obj);
void obj_callback_8_free(struct ObjCallback8 *obj, u32 flags);
struct ObjCallback8 *init_obj_callback_8_timer(struct ObjCallback8 *obj, u16 mode, u16 frames);
struct ObjCallback8 *init_obj_callback_8(struct ObjCallback8 *obj);
s32 lerp_step_081359D8(s32 from, s32 to, s32 steps, s32 step);
s32 interp_cubic_steps(s32 from, s32 to, s32 steps, s32 step);

#endif /* GUARD_ACTOR_OBJ_APPEAR_MOTION_H */
