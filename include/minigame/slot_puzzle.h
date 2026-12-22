#ifndef GUARD_MINIGAME_SLOT_PUZZLE_H
#define GUARD_MINIGAME_SLOT_PUZZLE_H

#include "global.h"
#include "struct/dialog_window.h"
#include "struct/mini_obj.h"
#include "struct/task.h"

/* The slot puzzle: a 6x6 board of pieces with some cells empty. Mario stands above it and slides
 * columns, Luigi stands beside it and slides rows; a line of six equal pieces is cleared and dealt
 * again. */

#define BARREL_BOARD_SIZE 6

/* A brother who picks a line of the board: Mario a column, Luigi a row */
struct BarrelBro
{
    struct MiniObj base;
    s32 line; /* 0..5 */
    s32 moves; /* counted for the tutorial */
    u16 flags; /* SLOT_CURSOR_* */
};

#define BARREL_BRO_NO_SLIDE 1 /* may not slide its line */
#define BARREL_BRO_NO_MOVE 2 /* may not go to another line */

/* The clock of a timed game */
struct BarrelClock
{
    struct MiniObj base;
    s32 seconds; /* left */
    s32 frames; /* into the current second */
    u8 visible;
};

/* The two bars that mark the row and the column of the cursors while A is held */
struct BarrelMarks
{
    struct MiniObj base;
    struct MiniObj *row;
    struct MiniObj *column;
};

/* BarrelBoard.timers */
#define BARREL_ROWS 0
#define BARREL_COLUMNS 1

struct BarrelBoard
{
    struct MiniObj *dealer; /* throws in the pieces; the texts show above it */
    struct MiniObj *cheer; /* comes in after three or four lines at once */
    struct MiniObj *pieces[BARREL_BOARD_SIZE][BARREL_BOARD_SIZE];
    u8 filler98[0x10];
    /* Frames until the next step of each moving row and column. While the board is dealt the first three
       of the columns are the time, the row and the column of the next piece. */
    s32 timers[2][BARREL_BOARD_SIZE];
    s32 score;
    s32 bestScore;
    s32 linesCleared;
    s32 linesDealt;
    u16 flags; /* SLOT_BOARD_* */
    u16 soundOn; /* the sliding sound is playing */
    u8 values[BARREL_BOARD_SIZE][BARREL_BOARD_SIZE]; /* 1..5, 0: empty */
};

/* BarrelBoard.flags */
#define BARREL_BOARD_ROW 0x0001 /* a row slides or is cleared */
#define BARREL_BOARD_LEFT 0x0002
#define BARREL_BOARD_RIGHT 0x0004
#define BARREL_BOARD_COLUMN 0x0008 /* a column slides or is cleared */
#define BARREL_BOARD_UP 0x0010
#define BARREL_BOARD_DOWN 0x0020
#define BARREL_BOARD_CLEARING 0x0040
#define BARREL_BOARD_MOVING 0x007F
#define BARREL_BOARD_LOCKED 0x0080 /* the brothers can't slide or walk */
#define BARREL_BOARD_NEW_BEST 0x0100
#define BARREL_BOARD_DEALING 0x0200 /* the whole board is being filled */
#define BARREL_BOARD_EMPTYING 0x0400 /* all pieces fall out */
#define BARREL_BOARD_NO_REFILL 0x0800 /* a cleared line keeps its values (tutorial) */
#define BARREL_BOARD_SCORE_SHOWN 0x1000

/* BarrelGame.state */
enum BarrelGameState
{
    BARREL_GAME_START,    /* reload the palettes, start the music */
    BARREL_GAME_FADE_IN,  /* wait for the timer */
    BARREL_GAME_MENU,     /* barrel_game_menu */
    BARREL_GAME_TUTORIAL, /* barrel_game_tutorial */
    BARREL_GAME_PLAY,     /* barrel_game_play */
    BARREL_GAME_PAUSED,   /* barrel_game_paused */
    BARREL_GAME_FADE_OUT, /* wait for the timer */
    BARREL_GAME_EXIT      /* black screen, stop the music, destroy the minigame */
};

struct BarrelGame
{
    struct Task task;
    struct MiniObjList *objs;
    struct DialogWindow *window;
    struct MiniDrawTask *drawTask;
    struct BarrelBro *mario; /* slides columns */
    struct BarrelBro *luigi; /* slides rows */
    struct BarrelBoard *board;
    struct BarrelMarks *marks;
    struct Scroller *view;
    struct BarrelClock *clock;
    struct Timer timer; /* of the fades */
    u32 state; /* enum BarrelGameState */
    u32 step; /* within the state */
    s32 bestScore; /* since the minigame was entered */
    u16 flags; /* SLOT_GAME_* */
};

/* BarrelGame.flags */
#define BARREL_GAME_FIRST_TEXT 0x01 /* the greeting of the first visit is still to come */
#define BARREL_GAME_AFTER_MENU_TUTORIAL 0x02 /* the tutorial was chosen */
#define BARREL_GAME_NO_CLOCK 0x04 /* practice: START ends it */
#define BARREL_GAME_WON 0x08 /* ten points were reached once */
#define BARREL_GAME_OFFER_TUTORIAL 0x10 /* the menu starts on the third choice */

#define BARREL_GAME_WIN_SCORE 10
#define BARREL_GAME_SECONDS 180

/* Slot puzzle minigame: the 6x6 grid of sliding tiles, its HUD counters, cursor, bonus phase and
 * countdown. */

void barrel_clock_draw(struct BarrelClock *clock);
void barrel_clock_hide(struct BarrelClock *clock);
struct BarrelBoard *barrel_board_init(struct BarrelBoard *board, struct MiniObjList *list);
void barrel_board_deal(struct BarrelBoard *board, const u8 *src, u8 shuffle, u8 reset);
void barrel_board_empty(struct BarrelBoard *board);
void barrel_board_refill_row(struct BarrelBoard *board, s32 row);
void barrel_board_refill_column(struct BarrelBoard *board, s32 col);
void barrel_board_step(struct BarrelBoard *board, struct MiniObjList *list);
void barrel_board_slide_left(struct BarrelBoard *board, s32 row);
void barrel_board_slide_right(struct BarrelBoard *board, s32 row);
void barrel_board_slide_up(struct BarrelBoard *board, s32 col);
void barrel_board_slide_down(struct BarrelBoard *board, s32 col);
void barrel_board_draw_scores(struct BarrelBoard *board);
void barrel_board_show_scores(struct BarrelBoard *board);
void barrel_board_hide_scores(struct BarrelBoard *board);
void barrel_mario_step(struct BarrelBro *cursor, struct BarrelBoard *board);
void barrel_luigi_step(struct BarrelBro *cursor, struct BarrelBoard *board);
struct BarrelMarks *barrel_marks_init(struct BarrelMarks *marks, struct MiniObjList *list);
void barrel_marks_step(struct BarrelMarks *marks, struct BarrelBoard *board, u32 x, u32 y);
struct BarrelGame *barrel_game_init(struct BarrelGame *game, u8 prio, const u8 *tag);
void barrel_game_step(struct BarrelGame *game);
void barrel_game_menu(struct BarrelGame *game);
void barrel_game_tutorial(struct BarrelGame *game);
void barrel_game_play(struct BarrelGame *game);
void barrel_draw_task_step(void);
void barrel_game_paused(struct BarrelGame *game);
void barrel_game_destroy(struct BarrelGame *game, u32 flag);
void barrel_marks_hide(struct BarrelMarks *marks);
void barrel_marks_show(struct BarrelMarks *marks);
void barrel_marks_destroy(struct BarrelMarks *marks, u32 flags);
void barrel_luigi_go_home(struct BarrelBro *cursor);
void barrel_luigi_destroy(struct BarrelBro *cursor, u32 flags);
struct BarrelBro *barrel_luigi_init(struct BarrelBro *cursor);
void barrel_mario_go_home(struct BarrelBro *cursor);
void barrel_mario_destroy(struct BarrelBro *cursor, u32 flags);
struct BarrelBro *barrel_mario_init(struct BarrelBro *cursor);
void barrel_board_stop_sound(struct BarrelBoard *board);
void barrel_board_start_sound(struct BarrelBoard *board);
void barrel_board_reset_score(struct BarrelBoard *board);
u8 barrel_board_is_moving(struct BarrelBoard *board);
s32 barrel_board_level(struct BarrelBoard *board);
void barrel_board_set_color(u32 unused, struct MiniObj *piece, u32 value);
void barrel_board_destroy(void *ptr, u32 flags);
void barrel_clock_wind_up(struct BarrelClock *clock);
void barrel_clock_step(struct BarrelClock *clock);
void barrel_clock_destroy(struct BarrelClock *clock, u32 flags);
struct BarrelClock *barrel_clock_init(struct BarrelClock *clock);
void barrel_draw_task_destroy(struct MiniDrawTask *drawTask, u32 kind);
struct MiniDrawTask *barrel_draw_task_init(struct MiniDrawTask *drawTask, u8 kind, const u8 *tag);

/* Whether a line is still moving. */
static inline u8 board_is_moving(struct BarrelBoard *board)
{
    s32 i;

    for (i = 0; i < 2 * BARREL_BOARD_SIZE; i++)
    {
        if (board->timers[0][i] != 0)
            return TRUE;
    }
    return FALSE;
}

#endif /* GUARD_MINIGAME_SLOT_PUZZLE_H */
