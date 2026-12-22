#ifndef GUARD_ACTOR_TWEEN_GROUPS_H
#define GUARD_ACTOR_TWEEN_GROUPS_H

#include "global.h"
#include "stack_arg.h"

struct BigObj;
struct GroupObj;
struct GroupObjList;
struct PairBanner;
struct Timer;
struct TweenObj;

/* Tween groups: object scripts, jump tweens, child objects and their lists, sprite creation, flags and
 * timers. */

struct BigObj *obj_init_big(struct BigObj *obj, u32 kind);
void update_obj_sprite_pos(struct GroupObj *obj, u32 camX, u32 camY);
void obj_set_anim_from_offset(struct GroupObj *obj);
void obj_update_frame_flags(struct BigObj *obj);
u32 obj_script_step(struct GroupObj *obj);
void tween_groups_obj_start_move(struct GroupObj *obj, s32 height, s32 length, u8 oneWay);
void tween_groups_obj_step_move(struct GroupObj *obj);
u32 *create_obj_group_5005(u32 *table);
void obj_init_pair(struct PairBanner *banner, u32 level);
u32 *create_obj_group_5001(u32 *table);
void init_obj_table_classes(u32 *table);
struct BigObj *create_obj_group_500b(struct BigObj *obj);
void obj_init_children_classes(struct GroupObj **children, u8 flagged);
u32 obj_tween_step(struct TweenObj *obj);
u32 *flag_word_ptr(u16 flagId);
u8 get_flag_bit(u32 flagId);
void tween_groups_set_flag_bit(u16 flag, u8 value);
void obj_copy_pos_to_shadow(struct TweenObj *obj);
u8 obj_is_idle(struct TweenObj *obj);
void obj_start_tween_len(struct TweenObj *obj, u32 x, u32 y);
void obj_start_tween(struct TweenObj *obj, u32 x, u32 y, u32 frames, u32 phase2);
void obj_set_pos(struct TweenObj *obj, u32 x, u32 y);
void free_if_bit0(void *mem, u32 flags);
struct TweenObj *obj_clear(struct TweenObj *obj, u16 flags);
u32 cmp_u16_pair_ge(struct Timer *timer);
u8 timer_tick(struct Timer *timer);
void timer_set(struct Timer *timer, u32 frames);
void free_if_bit0_b(void *block, u32 flags);
void timer_init_default(struct Timer *timer);
u8 obj_children_done(struct GroupObj **obj);
void obj_set_child_table(struct GroupObj *obj);
void obj_load_scaled_anims(struct GroupObj *obj, u32 value);
void obj_init_children_sprites(struct GroupObj *obj);
void obj_refresh_children(struct GroupObj *group);
void obj_run_children_free(struct GroupObj *group, u32 flags);
u8 obj_triples_done(struct GroupObj *triples);
void obj_init_triples_class(struct GroupObj *triples);
void obj_set_child_class_3a04(struct GroupObj *obj, u32 group, u32 slot);
void obj_refresh_triples(struct GroupObj *obj);
void obj_run_triples_free(struct GroupObj *obj, u32 flags);
u8 obj_slot0_is_empty(struct GroupObj *obj);
void obj_init_single(struct GroupObj *obj);
void obj_wait_children_done(struct GroupObj *obj);
void obj_run_children3_free(struct GroupObj *group, u32 flags);
void obj_list_update_pos(struct GroupObjList *list, u32 camX, u32 camY);
void tween_groups_obj_destroy(struct GroupObj *obj, u32 flags);
void *obj_init_empty(struct GroupObj *obj);
void obj_set_home_params(struct GroupObj *obj, u32 a, u32 b, u32 c, SlotFlagArg flag);
void obj_set_class_38fa(struct GroupObj *obj, u32 mode, u32 offset);
void tween_start_set_cls38fa(struct GroupObj *obj, u32 height, u32 length, u8 oneWay);
void obj_init_class_38fa(struct GroupObj *obj, u32 offset);
void obj_set_table_44(struct GroupObj *obj, void *table);
u32 obj_set_table_and_init(struct GroupObj *obj, const void *table);
void obj_set_table_fields(struct GroupObj *obj, void *table);
u8 obj_is_done(struct GroupObj *obj);
void obj_release_sprites(struct GroupObj *obj);
void obj_update_sprites(struct GroupObj *obj);
void obj_set_fields_18(struct GroupObj *obj, s32 x, s32 y, s32 z);
void obj_copy_mode_fields(struct GroupObj *obj);
void obj_create_sprite_14(struct GroupObj *obj, u32 bank, u32 spriteIndex, u32 withSize, u32 recordId,
                          u32 prio);
void obj_create_sprite_10(struct GroupObj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio);
void obj_set_frame_table(struct GroupObj *obj, void *table);
void obj_destroy_sprites(struct GroupObj *obj, u32 flags);
u8 gate_flag_set(u16 mask);
void clear_gate_flags(void);
s32 obj_list_count_value(struct GroupObjList *list, u32 kind);
void obj_list_drain(struct GroupObjList *list);
void obj_list_remove_call(struct GroupObjList *list, struct GroupObj *node);
void obj_list_unlink(struct GroupObjList *list, struct GroupObj *node);
void list_insert(struct GroupObjList *list, struct GroupObj *obj);
void list_destroy(struct GroupObj *list, u32 flags);
void init_vt_08cdead8(struct GroupObj *obj);
void obj_class_eae8_free(struct GroupObj *obj, u32 flags);
void init_vt_08cdeae8(struct GroupObj *obj, u32 value);
void palette_fill(u16 color);
void vram_load_packed(const u8 *src, void *dst);

#endif /* GUARD_ACTOR_TWEEN_GROUPS_H */
