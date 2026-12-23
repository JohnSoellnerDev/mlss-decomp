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

/* What the minigames share: objects that a script moves about (struct MiniObj) and lists of them, the banner,
 * the miss marks and the score of "Border Jump", scrolling, timers and game flags. */

struct MiniObj *mini_obj_init(struct MiniObj *obj, u32 kind);
void mini_obj_place_sprites(struct MiniObj *obj, u32 camX, u32 camY);
void mini_obj_update_shadow(struct MiniObj *obj);
void mini_obj_update_frame(struct MiniObj *obj);
u32 mini_obj_run_script(struct MiniObj *obj);
void mini_obj_start_jump(struct MiniObj *obj, s32 height, s32 length, u8 oneWay);
void mini_obj_jump_step(struct MiniObj *obj);
struct Banner *banner_init(struct Banner *banner);
void banner_show_level(struct Banner *banner, u32 level);
struct MissMarks *miss_marks_init(struct MissMarks *marks);
void miss_marks_show(struct MissMarks *obj);
struct NumberLabel *number_label_init(struct NumberLabel *number);
void number_label_show(struct NumberLabel *number, u8 flagged);
u32 scroller_step(struct Scroller *obj);
u32 *game_flag_word(u16 flagId);
u8 game_flag_get(u32 flagId);
void game_flag_set(u16 flag, u8 value);
void scroller_apply(struct Scroller *obj);
u8 scroller_is_idle(struct Scroller *obj);
void scroller_glide_to(struct Scroller *obj, u32 x, u32 y);
void scroller_scroll_to(struct Scroller *obj, u32 x, u32 y, u32 frames, u32 phase2);
void scroller_set_pos(struct Scroller *obj, u32 x, u32 y);
void scroller_destroy(void *mem, u32 flags);
struct Scroller *scroller_init(struct Scroller *obj, u16 flags);
u32 timer_is_done(struct Timer *timer);
u8 timer_tick(struct Timer *timer);
void timer_set(struct Timer *timer, u32 frames);
void timer_destroy(void *block, u32 flags);
void timer_init_default(struct Timer *timer);
u8 number_label_is_done(struct NumberLabel *number);
void number_label_flash_text(struct NumberLabel *number);
void number_label_set_value(struct NumberLabel *number, u32 value);
void number_label_hide(struct NumberLabel *number);
void number_label_update(struct NumberLabel *number);
void number_label_destroy(struct NumberLabel *number, u32 flags);
u8 miss_marks_are_done(struct MissMarks *obj);
void miss_marks_hide(struct MissMarks *obj);
void miss_marks_take(struct MissMarks *obj, u32 group, u32 slot);
void miss_marks_update(struct MissMarks *obj);
void miss_marks_destroy(struct MissMarks *obj, u32 flags);
u8 banner_is_done(struct Banner *banner);
void banner_show_clear(struct Banner *banner);
void banner_update(struct Banner *banner);
void banner_destroy(struct Banner *banner, u32 flags);
void mini_obj_list_place_sprites(struct MiniObjList *list, u32 camX, u32 camY);
void mini_obj_list_destroy(struct MiniObjList *list, u32 flags);
struct MiniObjList *mini_obj_list_init(struct MiniObjList *list);
void mini_obj_set_move(struct MiniObj *obj, u32 x, u32 y, u32 z, SlotFlagArg eased);
void mini_obj_set_state(struct MiniObj *obj, u32 state, u32 frames);
void mini_obj_jump_to(struct MiniObj *obj, u32 x, u32 y, u32 z, u32 height, u32 frames, ByteArg eased,
                      ByteArg oneWay);
/* How mini_obj_move_to moves: at one speed, or starting and ending slowly */
#define MOVE_STEADY ((u8)0)
#define MOVE_EASED ((u8)1)
void mini_obj_move_to(struct MiniObj *obj, u32 x, u32 y, u32 z, u32 frames, SlotFlagArg eased);
void mini_obj_jump(struct MiniObj *obj, u32 height, u32 frames, u8 oneWay);
void mini_obj_wait(struct MiniObj *obj, u32 frames);
void mini_obj_set_script(struct MiniObj *obj, const void *script);
u32 mini_obj_run_new_script(struct MiniObj *obj, const void *script);
void mini_obj_start_script(struct MiniObj *obj, const void *script);
u8 mini_obj_is_done(struct MiniObj *obj);
void mini_obj_hide(struct MiniObj *obj);
void mini_obj_show(struct MiniObj *obj);
void mini_obj_set_pos(struct MiniObj *obj, s32 x, s32 y, s32 z);
void mini_obj_keep_frame(struct MiniObj *obj);
void mini_obj_create_shadow(struct MiniObj *obj, u32 bank, u32 spriteIndex, u32 withSize, u32 recordId,
                            u32 prio);
void mini_obj_create_sprite(struct MiniObj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio);
void mini_obj_set_records(struct MiniObj *obj, const u8 *records);
void mini_obj_destroy(struct MiniObj *obj, u32 flags);
u8 script_gate_is_closed(u16 mask);
void script_gates_open_all(void);
s32 mini_obj_list_count_kind(struct MiniObjList *list, u32 kind);
void mini_obj_list_clear(struct MiniObjList *list);
void mini_obj_list_delete(struct MiniObjList *list, struct MiniObj *node);
void mini_obj_list_unlink(struct MiniObjList *list, struct MiniObj *node);
void mini_obj_list_append(struct MiniObjList *list, struct MiniObj *obj);
void mini_obj_list_base_destroy(struct MiniObjList *list, u32 flags);
void mini_obj_list_base_init(struct MiniObjList *list);
void mini_obj_base_destroy(struct MiniObj *obj, u32 flags);
void mini_obj_base_init(struct MiniObj *obj, u32 value);
void palette_fill(u16 color);
void vram_load_packed(const u8 *src, void *dst);

#define MINIGAME_FADE_FRAMES 32

/* The picture fades from or to black, and the timer runs until it is done. */
#define MINIGAME_FADE(timer, direction, tag) \
    timer_set(timer, MINIGAME_FADE_FRAMES);  \
    fade_task_create(heap_new(sizeof(struct FadeTask), 0, tag, 0), 8, tag, direction, MINIGAME_FADE_FRAMES)

#endif /* GUARD_ACTOR_TWEEN_GROUPS_H */
