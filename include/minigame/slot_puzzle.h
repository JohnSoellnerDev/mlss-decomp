#ifndef GUARD_MINIGAME_SLOT_PUZZLE_H
#define GUARD_MINIGAME_SLOT_PUZZLE_H

#include "global.h"
#include "struct/dialog_window.h"
#include "struct/mini_obj.h"
#include "struct/task.h"

/* The slot puzzle: a 6x6 board of pieces with some cells empty. Mario stands above it and slides
 * columns, Luigi stands beside it and slides rows; a line of six equal pieces is cleared and dealt
 * again. */

#define SLOT_BOARD_SIZE 6

/* A brother who picks a line of the board: Mario a column, Luigi a row */
struct SlotCursor
{
    struct MiniObj base;
    s32 line; /* 0..5 */
    s32 moves; /* counted for the tutorial */
    u16 flags; /* SLOT_CURSOR_* */
};

#define SLOT_CURSOR_NO_SLIDE 1 /* may not slide its line */
#define SLOT_CURSOR_NO_MOVE 2 /* may not go to another line */

/* The clock of a timed game */
struct SlotClock
{
    struct MiniObj base;
    s32 seconds; /* left */
    s32 frames; /* into the current second */
    u8 visible;
};

/* The two bars that mark the row and the column of the cursors while A is held */
struct SlotMarks
{
    struct MiniObj base;
    struct MiniObj *row;
    struct MiniObj *column;
};

/* SlotBoard.timers */
#define SLOT_ROWS 0
#define SLOT_COLUMNS 1

struct SlotBoard
{
    struct MiniObj *dealer; /* throws in the pieces; the texts show above it */
    struct MiniObj *cheer; /* comes in after three or four lines at once */
    struct MiniObj *pieces[SLOT_BOARD_SIZE][SLOT_BOARD_SIZE];
    u8 filler98[0x10];
    /* Frames until the next step of each moving row and column. While the board is dealt the first three
       of the columns are the time, the row and the column of the next piece. */
    s32 timers[2][SLOT_BOARD_SIZE];
    s32 score;
    s32 bestScore;
    s32 linesCleared;
    s32 linesDealt;
    u16 flags; /* SLOT_BOARD_* */
    u16 soundOn; /* the sliding sound is playing */
    u8 values[SLOT_BOARD_SIZE][SLOT_BOARD_SIZE]; /* 1..5, 0: empty */
};

/* SlotBoard.flags */
#define SLOT_BOARD_ROW 0x0001 /* a row slides or is cleared */
#define SLOT_BOARD_LEFT 0x0002
#define SLOT_BOARD_RIGHT 0x0004
#define SLOT_BOARD_COLUMN 0x0008 /* a column slides or is cleared */
#define SLOT_BOARD_UP 0x0010
#define SLOT_BOARD_DOWN 0x0020
#define SLOT_BOARD_CLEARING 0x0040
#define SLOT_BOARD_MOVING 0x007F
#define SLOT_BOARD_LOCKED 0x0080 /* the brothers can't slide or walk */
#define SLOT_BOARD_NEW_BEST 0x0100
#define SLOT_BOARD_DEALING 0x0200 /* the whole board is being filled */
#define SLOT_BOARD_EMPTYING 0x0400 /* all pieces fall out */
#define SLOT_BOARD_NO_REFILL 0x0800 /* a cleared line keeps its values (tutorial) */
#define SLOT_BOARD_SCORE_SHOWN 0x1000

/* SlotGame.state */
enum SlotGameState
{
    SLOT_GAME_START,    /* reload the palettes, start the music */
    SLOT_GAME_FADE_IN,  /* wait for the timer */
    SLOT_GAME_MENU,     /* slot_hud_obj_run_stage */
    SLOT_GAME_TUTORIAL, /* obj_phase_slide_a */
    SLOT_GAME_PLAY,     /* obj_phase_count_b */
    SLOT_GAME_PAUSED,   /* slot_hud_obj_state4_if_flag8 */
    SLOT_GAME_FADE_OUT, /* wait for the timer */
    SLOT_GAME_EXIT      /* black screen, stop the music, destroy the minigame */
};

struct SlotGame
{
    struct Task task;
    struct MiniObjList *objs;
    struct DialogWindow *window;
    struct MiniDrawTask *drawTask;
    struct SlotCursor *mario; /* slides columns */
    struct SlotCursor *luigi; /* slides rows */
    struct SlotBoard *board;
    struct SlotMarks *marks;
    struct Scroller *view;
    struct SlotClock *clock;
    struct Timer timer; /* of the fades */
    u32 state; /* enum SlotGameState */
    u32 step; /* within the state */
    s32 bestScore; /* since the minigame was entered */
    u16 flags; /* SLOT_GAME_* */
};

/* SlotGame.flags */
#define SLOT_GAME_FIRST_TEXT 0x01 /* the greeting of the first visit is still to come */
#define SLOT_GAME_AFTER_MENU_TUTORIAL 0x02 /* the tutorial was chosen */
#define SLOT_GAME_NO_CLOCK 0x04 /* practice: START ends it */
#define SLOT_GAME_WON 0x08 /* ten points were reached once */
#define SLOT_GAME_OFFER_TUTORIAL 0x10 /* the menu starts on the third choice */

#define SLOT_GAME_WIN_SCORE 10
#define SLOT_GAME_SECONDS 180

/* Slot puzzle minigame: the 6x6 grid of sliding tiles, its HUD counters, cursor, bonus phase and
 * countdown. */

void obj_draw_counter(struct SlotClock *clock);
void obj_restore_counter_tiles(struct SlotClock *clock);
struct SlotBoard *obj_create_hud_counter(struct SlotBoard *board, struct MiniObjList *list);
void obj_build_jitter_table(struct SlotBoard *board, const u8 *src, u8 shuffle, u8 reset);
void obj_setup_slots_6x3(struct SlotBoard *board);
void obj_fill_row_shuffled(struct SlotBoard *board, s32 row);
void obj_fill_col_shuffled(struct SlotBoard *board, s32 col);
void owner_update_children(struct SlotBoard *board, struct MiniObjList *list);
void obj_setup_row_slots_a(struct SlotBoard *board, s32 row);
void obj_setup_row_slots_b(struct SlotBoard *board, s32 row);
void obj_setup_row_slots_c(struct SlotBoard *board, s32 col);
void obj_fill_slot_group(struct SlotBoard *board, s32 col);
void draw_two_numbers(struct SlotBoard *board);
void hud_update_tiles(struct SlotBoard *board);
void obj_reset_hud_tiles(struct SlotBoard *board);
void obj_update_slot(struct SlotCursor *cursor, struct SlotBoard *board);
void obj_update_slot_2(struct SlotCursor *cursor, struct SlotBoard *board);
struct SlotMarks *obj_init_sprite_pair(struct SlotMarks *marks, struct MiniObjList *list);
void obj_update_sprite_mode(struct SlotMarks *marks, struct SlotBoard *board, u32 x, u32 y);
struct SlotGame *scene_build_hud(struct SlotGame *game, u8 prio, const u8 *tag);
void slot_hud_obj_run_state(struct SlotGame *game);
void slot_hud_obj_run_stage(struct SlotGame *game);
void obj_phase_slide_a(struct SlotGame *game);
void obj_phase_count_b(struct SlotGame *game);
void slot_hud_obj_list_pass_store(void);
void slot_hud_obj_state4_if_flag8(struct SlotGame *game);
void obj_destroy_task(struct SlotGame *game, u32 flag);
void obj_release_child_sprites(struct SlotMarks *marks);
void obj_update_sprites_6c_70(struct SlotMarks *marks);
void obj_destroy_ec78(struct SlotMarks *marks, u32 flags);
void slide_part_c_setup(struct SlotCursor *cursor);
void obj_destroy_ec88(struct SlotCursor *cursor, u32 flags);
struct SlotCursor *init_vt_08cdec88(struct SlotCursor *cursor);
void slide_part_b_setup(struct SlotCursor *cursor);
void obj_destroy_ec98(struct SlotCursor *cursor, u32 flags);
struct SlotCursor *init_vt_08cdec98(struct SlotCursor *cursor);
void obj_release_slot_97(struct SlotBoard *board);
void obj_claim_slot_97(struct SlotBoard *board);
void obj_clear_bit8_e8(struct SlotBoard *board);
u8 owner_has_children(struct SlotBoard *board);
s32 stage_class_e0(struct SlotBoard *board);
void stage_switch_2fa0(u32 unused, struct MiniObj *piece, u32 value);
void free_if_bit0_c(void *ptr, u32 flags);
void obj_init_counters(struct SlotClock *clock);
void obj_frame_timer_step(struct SlotClock *clock);
void obj_destroy_eca8(struct SlotClock *clock, u32 flags);
struct SlotClock *init_vt_08cdeca8(struct SlotClock *clock);
void obj_set_ec60_remove(struct MiniDrawTask *drawTask, u32 kind);
struct MiniDrawTask *init_vt_08cdec60(struct MiniDrawTask *drawTask, u8 kind, const u8 *tag);

#endif /* GUARD_MINIGAME_SLOT_PUZZLE_H */
