#ifndef GUARD_BATTLE_BATTLE_DISPLAY_H
#define GUARD_BATTLE_BATTLE_DISPLAY_H

#include "global.h"

struct AnimObj;
struct AnimTask;
struct RasterNode;
struct TaskNode;
struct Actor;
struct ActorPart;

/* Status effect rolls, figure jumps, status and slot marker displays, panels and voice messages of battle. */

/* Tasks of the battle display (World.taskList and World.list4C); they start like a TaskNode. */

/* The status display (World.statusObj): the ring of command slots around the active bro. */
struct StatusTask
{
    struct TaskNode *next;
    void (*fn)(struct StatusTask *);
    u8 filler8[4];
    u8 *kinds;    /* kind of each slot (0x7F: kind 4, else added to base); NULL: all are kind 5 */
    s16 index;    /* the selected slot */
    s16 count;    /* slots to set up */
    s16 base;
    s16 shown;    /* slots on the ring now */
    s16 hopSpeed; /* vertical speed of the selected slot while it hops */
};

/* Moves a pool object in an arc from where it stood (start, in pixels) to its target x0, y0. */
struct MotionTask
{
    struct TaskNode *next;
    void (*fn)(struct MotionTask *);
    struct Actor *obj;
    u8 fillerC[4];
    u16 progress; /* 0 to 0x4000 */
    s16 startX;
    s16 startY;
};

/* The voice message window (World.timerObj). */
struct VoiceTask
{
    struct TaskNode *next;
    void (*fn)(struct VoiceTask *);
    u8 filler8[4];
    struct RasterNode *windowLine; /* sets the window up at its first scanline */
    u8 filler10[2];
    s16 scroll;                    /* of the text, 8.8 fixed point */
    u8 filler14[2];
    s16 holdTime;                  /* frames before the text starts to scroll */
    s16 fits;                      /* the text is narrow enough to stay still */
};

/* One of the three list panels (World.effect). */
struct WorldEffect
{
    struct TaskNode *next;
    void (*fn)(struct WorldEffect *);
    u8 *items;
    u32 kind;    /* 0-2; bit 31 set: draw it anew */
    s16 row;
    u8 filler12[2];
    s16 scroll;  /* 8.8 fixed point */
    u16 count;   /* rows */
};

s32 anim_dispatch(struct ActorPart *obj, u32 mask, s32 value, u32 extra);
void anim_copy_state(struct ActorPart *src, struct ActorPart *dst);
s32 anim_bit1_chance(struct ActorPart *obj, s32 chance);
s32 anim_bit2_chance(struct ActorPart *obj, s32 chance);
s32 anim_bit100_step(struct ActorPart *obj, s32 value);
s32 anim_bit200_step(struct ActorPart *obj, s32 chance);
s32 anim_bit400_step(struct ActorPart *obj, s32 chance);
s32 anim_chance_start(struct ActorPart *obj, s32 chance);
s32 anim_set_motion_a(struct ActorPart *obj, u16 factor, s32 chance);
s32 anim_set_motion_b(struct ActorPart *obj, u16 factor, s32 chance);
s32 anim_set_motion_c(struct ActorPart *obj, u16 factor, s32 chance);
void anim_bit100_release(struct ActorPart *obj);
void anim_end_mode(struct ActorPart *obj);
void state_hero_marker_end(struct AnimTask *owner);
void state_hero_marker_begin(struct AnimTask *owner);
void state_hero_marker_end_quiet(struct AnimTask *owner);
void state_countdown_slot(struct AnimTask *owner);
void state_wait_ready(struct AnimTask *owner);
void task_wait_control(struct AnimTask *owner);
void anim_bit80_scale11c(struct ActorPart *obj);
void anim_bit20_scale10c(struct ActorPart *obj);
void anim_bit8_scale10a(struct ActorPart *obj);
void anim_clear_high_bits(struct ActorPart *obj);
void anim_stop_mode(struct ActorPart *obj);
s32 anim_roll_bit8000(struct ActorPart *obj, s32 chance);
s32 anim_roll_bit4000(struct ActorPart *obj, s32 chance);
s32 anim_roll_bit2000(struct ActorPart *obj, s32 chance);
s32 anim_roll_bit1000(struct ActorPart *obj, s32 chance);
void anim_ensure_pose(struct ActorPart *anim);
void anim_clear_flag_bits(struct ActorPart *obj, u32 clearMask);
void figure_select_action(s32 slot);
void state_figure_wait(struct AnimTask *owner);
void state_figure_begin(struct AnimTask *owner);
void state_figure_move(struct AnimTask *owner);
void state_figure_limit(struct AnimTask *owner);
void state_figure_end(struct AnimTask *owner);
void status_slots_setup(struct StatusTask *task);
void state_status_wait_slot(struct StatusTask *owner);
void state_status_release(struct StatusTask *owner);
void status_slots_update(struct StatusTask *owner);
void oam_link_slot_entries(void);
struct MotionTask *obj_motion_start(struct Actor *obj, s32 x, s32 y, s32 height, s32 kind);
void state_motion_step(struct MotionTask *task);
s32 status_cursor_step(u32 cursor, u32 count);
s32 slot_marker_step(u32 slot);
void draw_number_rotated(u32 hiDigits, u32 loDigits, s32 x, s32 y, u32 angle);
void battle_display_draw_number(u32 hiDigits, u32 loDigits, s32 x, s32 y, u32 angle);
void battle_draw_number_scaled(u32 digits, s32 x, s32 y, s32 scale, s32 alignRight);
void place_world_object(s32 x, s32 y, s32 z, s32 mode, u32 kind);
void refresh_world_object(struct ActorPart *fig, s32 action);
void update_slot_marker(s32 index, s32 slot, s32 highlighted, s32 modeBase);
void tile_upload_step(u16 block);
void start_voice_message(struct VoiceTask *owner);
void update_voice_message(struct RasterNode *owner);
void set_world_effect(s32 kind);
void update_world_effect_windows(void);
void draw_world_effect_rows(struct WorldEffect *obj);
void draw_obj_display(struct WorldEffect *list);
void slide_window_panel(struct RasterNode *obj);
void setup_status_panel(void);
void create_status_objects(void);
void retract_window_panel(struct RasterNode *obj);
struct TaskNode *spawn_slot_marker(u32 index);
void draw_panel_values(struct TaskNode *obj);
void draw_counter_display(struct TaskNode *obj);
void panel_slide_step(struct TaskNode *obj);
void panel_slide_end(struct TaskNode *obj);
void update_slot_display(u32 index);
void clear_slot_entry(struct TaskNode *obj);
void step_slot_object(struct TaskNode *obj);
u32 pick_target_by_input(struct ActorPart *actor, s32 mode);
void release_slot_objects(void);
void release_slot_object(u32 index);
struct TaskNode *world_get_slot_object(u32 index);
void update_slot_markers(void);
void set_slot_state(u32 state);
void slot_mark_set_panel_callback(u32 index);
void set_mark_callbacks(void);
void set_mark_state(u32 index, u32 state);
void queue_mark_display(void);
void spawn_slot_markers(void);
void bg_restore_while_busy(struct RasterNode *obj);
void bg_slide_timer(struct RasterNode *obj);
void bg_slide_out(struct RasterNode *obj);
void battle_bg_scroll_callback(struct RasterNode *obj);
void spawn_timer_child(void);
void spawn_linked_children(void);
void clear_world_effect(void);
void copy_gauge_tiles(struct WorldEffect *obj);
void timer_object_state_db08(struct VoiceTask *obj);
void release_timer_tiles(void);
void timer_window_setup(struct RasterNode *obj);
void voice_message_step(struct VoiceTask *obj);
void scroll_text_step(struct VoiceTask *obj);
void start_timer_display(void);
void show_slot4_text_centered(void *text);
void release_slot4_tiles(void);
void show_slot4_text_left(void *text);
void upload_obj_tiles(u32 block);
void queue_obj_upload_entry(void);
void release_marker_object(void);
void release_sprite_state(struct TaskNode *obj);
void place_at_active(struct TaskNode *obj);
void set_marker_position(s32 x, s32 y, s32 z);
s32 number_right_edge(u32 value, s32 x);
void draw_digits_c0_p12(u32 value, u32 x, s32 y, s32 right);
void draw_digits_49_p12(u32 digits, u32 x, s32 y, s32 rightAlign);
void draw_digits_c0_p11(u32 value, u32 x, s32 y, s32 right);
void draw_digits_49_p11(u32 value, u32 x, s32 y, s32 right);
u32 status_anim_wait(void);
u32 status_anim_start(void);
void set_status_word(void);
void status_wait_slot(struct StatusTask *owner);
s32 set_status_entry(u32 value, u8 *kinds, u32 flag);
void hero_select_input(void);
void bg_restore_after_sprite(struct RasterNode *obj);
void bg_slide_in(struct RasterNode *obj);
void child_slide_to_bg2(struct VoiceTask *obj);
void countdown_world_counter(struct StatusTask *obj);
void bg_slide_offset_callback(struct RasterNode *obj);

#endif /* GUARD_BATTLE_BATTLE_DISPLAY_H */
