#ifndef GUARD_ACTOR_TWEEN_GROUPS_H
#define GUARD_ACTOR_TWEEN_GROUPS_H

#include "global.h"
#include "struct/stack_arg.h"

struct Banner;
struct MiniObj;
struct MiniObjList;
struct MissMarks;
struct NumberLabel;
struct Scroller;
struct Timer;

/* Tween groups: object scripts, jump tweens, child objects and their lists, sprite creation, flags and
 * timers. */

struct MiniObj *obj_init_big(struct MiniObj *obj, u32 kind);
void update_obj_sprite_pos(struct MiniObj *obj, u32 camX, u32 camY);
void obj_set_anim_from_offset(struct MiniObj *obj);
void obj_update_frame_flags(struct MiniObj *obj);
u32 obj_script_step(struct MiniObj *obj);
void tween_groups_obj_start_move(struct MiniObj *obj, s32 height, s32 length, u8 oneWay);
void tween_groups_obj_step_move(struct MiniObj *obj);
struct Banner *create_obj_group_5005(struct Banner *banner);
void obj_init_pair(struct Banner *banner, u32 level);
struct MissMarks *create_obj_group_5001(struct MissMarks *marks);
void init_obj_table_classes(struct MissMarks *obj);
struct NumberLabel *create_obj_group_500b(struct NumberLabel *number);
void obj_init_children_classes(struct NumberLabel *number, u8 flagged);
u32 obj_tween_step(struct Scroller *obj);
u32 *flag_word_ptr(u16 flagId);
u8 get_flag_bit(u32 flagId);
void tween_groups_set_flag_bit(u16 flag, u8 value);
void obj_copy_pos_to_shadow(struct Scroller *obj);
u8 obj_is_idle(struct Scroller *obj);
void obj_start_tween_len(struct Scroller *obj, u32 x, u32 y);
void obj_start_tween(struct Scroller *obj, u32 x, u32 y, u32 frames, u32 phase2);
void obj_set_pos(struct Scroller *obj, u32 x, u32 y);
void free_if_bit0(void *mem, u32 flags);
struct Scroller *obj_clear(struct Scroller *obj, u16 flags);
u32 cmp_u16_pair_ge(struct Timer *timer);
u8 timer_tick(struct Timer *timer);
void timer_set(struct Timer *timer, u32 frames);
void free_if_bit0_b(void *block, u32 flags);
void timer_init_default(struct Timer *timer);
u8 obj_children_done(struct NumberLabel *number);
void obj_set_child_table(struct NumberLabel *number);
void obj_load_scaled_anims(struct NumberLabel *number, u32 value);
void obj_init_children_sprites(struct NumberLabel *number);
void obj_refresh_children(struct NumberLabel *number);
void obj_run_children_free(struct NumberLabel *number, u32 flags);
u8 obj_triples_done(struct MissMarks *obj);
void obj_init_triples_class(struct MissMarks *obj);
void obj_set_child_class_3a04(struct MissMarks *obj, u32 group, u32 slot);
void obj_refresh_triples(struct MissMarks *obj);
void obj_run_triples_free(struct MissMarks *obj, u32 flags);
u8 obj_slot0_is_empty(struct Banner *banner);
void obj_init_single(struct Banner *banner);
void obj_wait_children_done(struct Banner *banner);
void obj_run_children3_free(struct Banner *banner, u32 flags);
void obj_list_update_pos(struct MiniObjList *list, u32 camX, u32 camY);
void tween_groups_obj_destroy(struct MiniObjList *list, u32 flags);
struct MiniObjList *obj_init_empty(struct MiniObjList *list);
void obj_set_home_params(struct MiniObj *obj, u32 a, u32 b, u32 c, SlotFlagArg flag);
void obj_set_class_38fa(struct MiniObj *obj, u32 mode, u32 offset);
void tween_start_set_cls38fa(struct MiniObj *obj, u32 height, u32 length, u8 oneWay);
void obj_init_class_38fa(struct MiniObj *obj, u32 offset);
void obj_set_table_44(struct MiniObj *obj, const void *table);
u32 obj_set_table_and_init(struct MiniObj *obj, const void *table);
void obj_set_table_fields(struct MiniObj *obj, const void *table);
u8 obj_is_done(struct MiniObj *obj);
void obj_release_sprites(struct MiniObj *obj);
void obj_update_sprites(struct MiniObj *obj);
void obj_set_fields_18(struct MiniObj *obj, s32 x, s32 y, s32 z);
void obj_copy_mode_fields(struct MiniObj *obj);
void obj_create_sprite_14(struct MiniObj *obj, u32 bank, u32 spriteIndex, u32 withSize, u32 recordId,
                          u32 prio);
void obj_create_sprite_10(struct MiniObj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio);
void obj_set_frame_table(struct MiniObj *obj, const u8 *table);
void obj_destroy_sprites(struct MiniObj *obj, u32 flags);
u8 gate_flag_set(u16 mask);
void clear_gate_flags(void);
s32 obj_list_count_value(struct MiniObjList *list, u32 kind);
void obj_list_drain(struct MiniObjList *list);
void obj_list_remove_call(struct MiniObjList *list, struct MiniObj *node);
void obj_list_unlink(struct MiniObjList *list, struct MiniObj *node);
void list_insert(struct MiniObjList *list, struct MiniObj *obj);
void list_destroy(struct MiniObjList *list, u32 flags);
void init_vt_08cdead8(struct MiniObjList *list);
void obj_class_eae8_free(struct MiniObj *obj, u32 flags);
void init_vt_08cdeae8(struct MiniObj *obj, u32 value);
void palette_fill(u16 color);
void vram_load_packed(const u8 *src, void *dst);

#endif /* GUARD_ACTOR_TWEEN_GROUPS_H */
