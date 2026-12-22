#ifndef GUARD_BATTLE_BATTLE_DISPLAY_H
#define GUARD_BATTLE_BATTLE_DISPLAY_H

#include "global.h"

struct RasterNode;
struct TaskNode;
struct Actor;
struct ActorPart;

/* Status effect rolls, figure jumps, status and slot marker displays, panels and voice messages of battle. */

/* Tasks of the battle display (World.taskList and World.lateTasks); they start like a TaskNode. */

/* The statuses a battler can get, the jumps of the bros while they choose, and what the battle shows on top of
 * the picture: the ring of command blocks, the lists of attacks and items, the line at the top (info_line), the
 * scrolling hints at the bottom (hint_window), the panels with HP and BP, the signs over the bros in the
 * enemies' turn and the target cursor. */
struct CommandRing
{
    struct TaskNode *next;
    void (*fn)(struct CommandRing *);
    u8 filler8[4];
    u8 *kinds;    /* kind of each slot (0x7F: kind 4, else added to base); NULL: all are kind 5 */
    s16 index;    /* the selected slot */
    s16 count;    /* slots to set up */
    s16 base;
    s16 shown;    /* slots on the ring now */
    s16 hopSpeed; /* vertical speed of the selected slot while it hops */
};

/* Moves a pool object in an arc from where it stood (start, in pixels) to its target x0, y0. */
struct BlockFlight
{
    struct TaskNode *next;
    void (*fn)(struct BlockFlight *);
    struct Actor *obj;
    u8 fillerC[4];
    u16 progress; /* 0 to 0x4000 */
    s16 startX;
    s16 startY;
};

/* The voice message window (World.hintWindow). */
struct HintWindow
{
    struct TaskNode *next;
    void (*fn)(struct HintWindow *);
    u8 filler8[4];
    struct RasterNode *windowLine; /* sets the window up at its first scanline */
    u8 filler10[2];
    s16 scroll;                    /* of the text, 8.8 fixed point */
    u8 filler14[2];
    s16 holdTime;                  /* frames before the text starts to scroll */
    s16 fits;                      /* the text is narrow enough to stay still */
};

/* One of the three list panels (World.listWindow). */
struct ListWindow
{
    struct TaskNode *next;
    void (*fn)(struct ListWindow *);
    u8 *items;
    u32 kind;    /* 0-2; bit 31 set: draw it anew */
    s16 row;
    u8 filler12[2];
    s16 scroll;  /* 8.8 fixed point */
    u16 count;   /* rows */
};

s32 status_inflict(struct ActorPart *obj, u32 mask, s32 value, u32 extra);
void status_copy(struct ActorPart *src, struct ActorPart *dst);
s32 status_try_poison_short(struct ActorPart *obj, s32 chance);
s32 status_try_poison(struct ActorPart *obj, s32 chance);
s32 status_try_down(struct ActorPart *obj, s32 value);
s32 status_try_tripped(struct ActorPart *obj, s32 chance);
s32 status_try_heavy(struct ActorPart *obj, s32 chance);
s32 status_try_light(struct ActorPart *obj, s32 chance);
s32 status_change_pow(struct ActorPart *obj, u16 factor, s32 chance);
s32 status_change_def(struct ActorPart *obj, u16 factor, s32 chance);
s32 status_change_speed(struct ActorPart *obj, u16 factor, s32 chance);
void status_end_down(struct ActorPart *obj);
void status_end_weight(struct ActorPart *obj);
void bro_get_up_finish(struct TaskNode *owner);
void bro_get_up_start(struct TaskNode *owner);
void bro_cured_finish(struct TaskNode *owner);
void bro_cured_wait(struct TaskNode *owner);
void bro_cured_start(struct TaskNode *owner);
void bro_cured_load(struct TaskNode *owner);
void status_end_speed_down(struct ActorPart *obj);
void status_end_def_down(struct ActorPart *obj);
void status_end_pow_down(struct ActorPart *obj);
void status_end_sealed(struct ActorPart *obj);
void status_end_poison(struct ActorPart *obj);
s32 status_try_no_items(struct ActorPart *obj, s32 chance);
s32 status_try_no_hand(struct ActorPart *obj, s32 chance);
s32 status_try_no_hammer(struct ActorPart *obj, s32 chance);
s32 status_try_no_jump(struct ActorPart *obj, s32 chance);
void part_cache_front_sprite(struct ActorPart *anim);
void status_end_stats(struct ActorPart *obj, u32 clearMask);
void bro_jump_try(s32 slot);
void bro_jump_wait(struct TaskNode *owner);
void bro_jump_start(struct TaskNode *owner);
void bro_jump_rise(struct TaskNode *owner);
void bro_jump_fall(struct TaskNode *owner);
void bro_jump_land(struct TaskNode *owner);
void command_ring_fill(struct CommandRing *task);
void command_ring_open(struct CommandRing *owner);
void command_ring_close(struct CommandRing *owner);
void command_ring_update(struct CommandRing *owner);
void command_ring_draw_labels(void);
struct BlockFlight *command_block_fly(struct Actor *obj, s32 x, s32 y, s32 height, s32 kind);
void command_block_fly_step(struct BlockFlight *task);
s32 command_ring_move_cursor(u32 cursor, u32 count);
s32 command_block_check_hit(u32 slot);
void draw_big_number_rolling(u32 hiDigits, u32 loDigits, s32 x, s32 y, u32 angle);
void draw_number_rolling(u32 hiDigits, u32 loDigits, s32 x, s32 y, u32 angle);
void draw_battle_number_scaled(u32 digits, s32 x, s32 y, s32 scale, s32 alignRight);
void cursor_place(s32 x, s32 y, s32 z, s32 mode, u32 kind);
void cursor_point_at_part(struct ActorPart *fig, s32 action);
void cursor_place_in_list(s32 index, s32 list, s32 highlighted, s32 modeBase);
void bros_level_icon_step(u16 block);
void hint_window_show_text(struct HintWindow *owner);
void hint_window_scroll_text(struct RasterNode *owner);
void list_window_show(s32 kind);
void list_window_set_registers(void);
void list_window_fill(struct ListWindow *obj);
void list_window_draw_sprites(struct ListWindow *list);
void hint_window_slide_out(struct RasterNode *obj);
void info_line_open(void);
void hint_window_open_sliding(void);
void hint_window_slide_in(struct RasterNode *obj);
struct TaskNode *hp_panel_create(u32 index);
void hp_panel_draw(struct TaskNode *obj);
void hp_panel_draw_with_max(struct TaskNode *obj);
void hp_panel_slide_in(struct TaskNode *obj);
void hp_panel_slide_out(struct TaskNode *obj);
void dodge_sign_update(u32 index);
void dodge_sign_idle(struct TaskNode *obj);
void dodge_sign_shrink(struct TaskNode *obj);
u8 target_pick_by_dpad(struct ActorPart *actor, s32 mode);
void dodge_signs_release(void);
void dodge_sign_release(u32 index);
struct TaskNode *dodge_sign_get(u32 index);
void dodge_signs_update(void);
void dodge_signs_show(u32 state);
void hp_panel_close(u32 index);
void hp_panels_close(void);
void hp_panel_set_mode(u32 index, u32 state);
void hp_panel_load_tiles(void);
void hp_panels_create(void);
void info_line_slide_in_end(struct RasterNode *obj);
void info_line_slide_in_gap(struct RasterNode *obj);
void info_line_slide_in(struct RasterNode *obj);
void hint_window_slid_out(struct RasterNode *obj);
void hint_window_start_slide_out(void);
void info_line_start_slide_out(void);
void list_window_close(void);
void list_window_upload(struct ListWindow *obj);
void hint_window_end(struct HintWindow *obj);
void hint_window_close(void);
void hint_window_set_registers(struct RasterNode *obj);
void hint_window_change_text(struct HintWindow *obj);
void hint_window_step(struct HintWindow *obj);
void hint_window_open(void);
void info_line_show_centered(void *text);
void info_line_release(void);
void info_line_show(void *text);
void bros_level_icon_show(u32 block);
void bros_level_icon_load(void);
void cursor_release(void);
void cursor_glide_step(struct TaskNode *obj);
void cursor_point_at_active(s32 frame);
void cursor_set_position(s32 x, s32 y, s32 z);
s32 number_right_edge(u32 value, s32 x);
void draw_big_digits_pal12(u32 value, u32 x, s32 y, s32 right);
void draw_digits_pal12(u32 digits, u32 x, s32 y, s32 rightAlign);
void draw_big_digits_pal11(u32 value, u32 x, s32 y, s32 right);
void draw_digits_pal11(u32 value, u32 x, s32 y, s32 right);
u32 command_block_put_back(void);
u32 command_block_take_out(void);
void command_block_hop(void);
void command_ring_wait_block(struct CommandRing *owner);
s32 command_ring_show(u32 value, u8 *kinds, u32 flag);
void bros_jump_by_buttons(void);
void info_line_slide_out_end(struct RasterNode *obj);
void info_line_slide_out(struct RasterNode *obj);
void hint_window_slide_back(struct HintWindow *obj);
void command_ring_refill(struct CommandRing *obj);
void info_line_slid_out(struct RasterNode *obj);

#endif /* GUARD_BATTLE_BATTLE_DISPLAY_H */
