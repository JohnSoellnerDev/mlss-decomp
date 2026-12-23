#ifndef GUARD_MINIGAME_SLOT_PUZZLE_H
#define GUARD_MINIGAME_SLOT_PUZZLE_H

#include "global.h"
#include "actor/tween_groups.h"
#include "struct/dialog_window.h"
#include "struct/mini_obj.h"
#include "struct/task.h"

/* Bink's game "Barrel": a board of 6x6 cells, some of them empty. Mario stands above it and slides columns,
 * Luigi stands beside it and slides rows; a line of six barrels of the same color is cleared and thrown in
 * again. */

#define BARREL_BOARD_SIZE 6

/* The place of a cell's barrel, 1/256 px */
#define BARREL_CELL 0x1000
#define BARREL_X(column) ((column) * BARREL_CELL + 0x4600)
#define BARREL_Y(row) ((row) * BARREL_CELL + 0x3A00)
#define BARREL_BELOW_SCREEN_Y 0x9A00
/* Bink's hands, where a barrel starts its flight */
#define BINK_THROW_X 0xC800
#define BINK_THROW_Y 0x3400
/* Mario walks above the board and Luigi at its left. */
#define BARREL_MARIO_X(column) ((column) * BARREL_CELL + 0x4800)
#define BARREL_MARIO_Y 0x2400
#define BARREL_LUIGI_X 0x3000
#define BARREL_LUIGI_Y(row) ((row) * BARREL_CELL + 0x3C00)

#define SPRITE_BARREL_GAME 0x5009

/* The kinds of objects in the game's list (MiniObj.kind) */
enum BarrelObjKind
{
    BARREL_OBJ_MARIO,
    BARREL_OBJ_LUIGI,
    BARREL_OBJ_BINK,
    BARREL_OBJ_CHEERING_BINK,
    BARREL_OBJ_COLOR1, /* the barrels: two are equal when their kinds are */
    BARREL_OBJ_COLOR2,
    BARREL_OBJ_COLOR3,
    BARREL_OBJ_COLOR4,
    BARREL_OBJ_COLOR5,
    BARREL_OBJ_MARKS = 10,
    BARREL_OBJ_ROW_MARK,
    BARREL_OBJ_COLUMN_MARK,
    BARREL_OBJ_CLOCK
};

/* The animations of SPRITE_BARREL_GAME; the first ones are the barrels by their color. */
enum BarrelAnim
{
    BARREL_ANIM_ROLL = 4, /* a barrel that leaves a cleared line */
    BARREL_ANIM_BINK,
    BARREL_ANIM_BINK_THROW,
    BARREL_ANIM_BINK_WAIT,
    BARREL_ANIM_BINK_CHEER,
    BARREL_ANIM_COLUMN_MARK = 16,
    BARREL_ANIM_ROW_MARK
};

/* Where a barrel is on its way (MiniObj.frame) */
enum BarrelStep
{
    BARREL_AT_REST,
    BARREL_UNDER_WAY, /* dealt, or leaving a cleared line */
    BARREL_THROWN_IN  /* to the first cell of its line, from where it rolls on */
};

#define SE_BARREL_ROW_CLEARED 0x7A
#define SE_BARREL_COLUMN_CLEARED 0x7B
#define SE_BINK_TALK 0x93
#define SE_BARREL_SLIDE 0x97 /* repeats until it is stopped */
#define SE_BARREL_THROW 0xA7

/* A brother who picks a line of the board: Mario a column, Luigi a row */
struct BarrelBro
{
    struct MiniObj base;
    s32 line; /* 0..5 */
    s32 moves; /* counted for the tutorial */
    u16 flags; /* BARREL_BRO_* */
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

/* BarrelMarks.base.anim: whether A is held */
#define MARKS_IDLE 0
#define MARKS_PRESSED 5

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
    struct MiniObj *bink; /* throws in the barrels; the texts show above him */
    struct MiniObj *cheeringBink; /* comes in after three or four lines at once */
    struct MiniObj *pieces[BARREL_BOARD_SIZE][BARREL_BOARD_SIZE];
    u8 filler98[0x10];
    /* Frames until the next step of each moving row and column. While the board is dealt the first three
       of the columns are the time, the row and the column of the next piece. */
    s32 timers[2][BARREL_BOARD_SIZE];
    s32 score;
    s32 bestScore;
    s32 linesCleared;
    s32 linesDealt;
    u16 flags; /* BARREL_BOARD_* */
    u16 soundOn; /* the sliding sound is playing */
    u8 values[BARREL_BOARD_SIZE][BARREL_BOARD_SIZE]; /* 1..5, 0: empty */
};

#define DEAL_TIME(board) ((board)->timers[BARREL_COLUMNS][0])
#define DEAL_ROW(board) ((board)->timers[BARREL_COLUMNS][1])
#define DEAL_COLUMN(board) ((board)->timers[BARREL_COLUMNS][2])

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

/* BarrelGame.step in the menu */
enum BarrelMenuStep
{
    BARREL_MENU_ASK,
    BARREL_MENU_GREETING,
    BARREL_MENU_ANSWER,
    BARREL_MENU_PRACTICE = 4,
    BARREL_MENU_TUTORIAL,
    BARREL_MENU_START,
    BARREL_MENU_LEAVE,
    BARREL_MENU_GOODBYE
};

/* What the bros answer there */
enum BarrelMenuAnswer
{
    BARREL_ANSWER_PLAY = 1,
    BARREL_ANSWER_LEAVE,
    BARREL_ANSWER_PRACTICE,
    BARREL_ANSWER_TUTORIAL
};

/* BarrelGame.step in the tutorial */
enum BarrelTutorialStep
{
    BARREL_TUTORIAL_DEAL,
    BARREL_TUTORIAL_WAIT_DEAL,
    BARREL_TUTORIAL_WALK_TEXT,
    BARREL_TUTORIAL_WALK_TEXT_AWAY,
    BARREL_TUTORIAL_WALK, /* until both have moved ten times */
    BARREL_TUTORIAL_GO_HOME,
    BARREL_TUTORIAL_BARRELS_TEXT,
    BARREL_TUTORIAL_MARIO_TEXT,
    BARREL_TUTORIAL_MARIO_TEXT_AWAY,
    BARREL_TUTORIAL_MARIO_PLAYS, /* until a line is cleared */
    BARREL_TUTORIAL_LUIGI_TEXT,
    BARREL_TUTORIAL_LUIGI_TEXT_AWAY,
    BARREL_TUTORIAL_LUIGI_PLAYS,
    BARREL_TUTORIAL_LAST_TEXT
};

/* BarrelGame.step in a game */
enum BarrelPlayStep
{
    BARREL_PLAY_DEAL,
    BARREL_PLAY_WAIT_DEAL,
    BARREL_PLAY_RUN,
    BARREL_PLAY_PRACTICE_OVER, /* so many lines that Bink takes a rest */
    BARREL_PLAY_TIRED_TEXT,
    BARREL_PLAY_BINK_RESTS,
    BARREL_PLAY_PRACTICE_STOPPED, /* START was pressed */
    BARREL_PLAY_ASK_QUIT,
    BARREL_PLAY_RESUME,
    BARREL_PLAY_TO_MENU,
    BARREL_PLAY_TIME_UP,
    BARREL_PLAY_RESULT,
    BARREL_PLAY_LOST_TEXT,
    BARREL_PLAY_WON_TEXT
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
    u32 step; /* within the state: enum BarrelMenuStep, ... */
    s32 bestScore; /* since the minigame was entered */
    u16 flags; /* BARREL_GAME_* */
};

/* BarrelGame.flags */
#define BARREL_GAME_FIRST_TEXT 0x01 /* the greeting of the first visit is still to come */
#define BARREL_GAME_AFTER_MENU_TUTORIAL 0x02 /* the tutorial was chosen */
#define BARREL_GAME_NO_CLOCK 0x04 /* practice: START ends it */
#define BARREL_GAME_WON 0x08 /* ten points were reached once */
#define BARREL_GAME_OFFER_TUTORIAL 0x10 /* the menu starts on the third choice */

/* Variables and flags of the game */
#define VAR_BARREL_BEST_SCORE 0x1CDC /* of this visit */
#define VAR_BARREL_RECORD 0x1CE2
#define FLAG_BARREL_NEW_BEST 0x1EC /* the visit's best score is a win */
#define FLAG_BARREL_VISITED 0x1F2
#define FLAG_BARREL_WON 0x1F3

#define BARREL_GAME_WIN_SCORE 10
#define BARREL_GAME_SECONDS 180
#define BARREL_PRACTICE_LINES 32 /* then Bink takes a rest */

/* What is said in the game: offsets for LANG_TEXT */
#define TEXT_BARREL_GREETING 0x11C590 /* "I am Bink! Nice to meet you!" */
#define TEXT_BARREL_YES 0x11C5CC /* "Nice work. Yes! Nice!" */
#define TEXT_BARREL_NO 0x11C5E0
#define TEXT_BARREL_PRACTICING 0x11C608
#define TEXT_BARREL_TIRED 0x11C61C /* "I rest a bit." */
#define TEXT_BARREL_TIME_UP 0x11C644 /* "You stop right there!" */
#define TEXT_BARREL_WON 0x11C658 /* "Not bad, friend of mine!" */
#define TEXT_BARREL_LOST 0x11C66C /* "Are you really up for this?" */
#define TEXT_BARREL_RULES 0x11C680 /* "Just line up barrels of the same color." */
#define TEXT_BARREL_WALK 0x11C694 /* "Mario, you use Left and Right" */
#define TEXT_BARREL_NEXT_BARRELS 0x11C6A8 /* "I will show you how to move barrels" */
#define TEXT_BARREL_MARIO_MOVES 0x11C6BC
#define TEXT_BARREL_LUIGI_MOVES 0x11C6D0
#define TEXT_BARREL_GOOD_TEACHER 0x11C6E4 /* the end of the tutorial */
#define TEXT_BARREL_FIRST_ASK 0x11C928 /* "If you get 10 Barrel points, you can be my sidekick." */
#define TEXT_BARREL_ASK 0x11C93C /* "Want to Barrel?" */
#define TEXT_BARREL_ASK_QUIT 0x11C950 /* "Want to quit practicing?" */

/* The bodies of the small functions below, for use inside other functions */

static inline void board_reset_score(struct BarrelBoard *board)
{
    board->score = 0;
    board->linesCleared = 0;
    board->flags &= ~BARREL_BOARD_NEW_BEST;
}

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

static inline void marks_show(struct BarrelMarks *marks)
{
    mini_obj_show(marks->row);
    mini_obj_show(marks->column);
}

static inline void marks_hide(struct BarrelMarks *marks)
{
    mini_obj_hide(marks->row);
    mini_obj_hide(marks->column);
}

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
void barrel_mario_step(struct BarrelBro *bro, struct BarrelBoard *board);
void barrel_luigi_step(struct BarrelBro *bro, struct BarrelBoard *board);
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
void barrel_luigi_go_home(struct BarrelBro *bro);
void barrel_luigi_destroy(struct BarrelBro *bro, u32 flags);
struct BarrelBro *barrel_luigi_init(struct BarrelBro *bro);
void barrel_mario_go_home(struct BarrelBro *bro);
void barrel_mario_destroy(struct BarrelBro *bro, u32 flags);
struct BarrelBro *barrel_mario_init(struct BarrelBro *bro);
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

struct MiniObjClass;

extern const u8 gHeapTagBarrelFade[];
extern const u8 gSpriteFrameBaseByMode[];
extern const u8 gBarrelMarioToBoardScript[];
extern const u8 gBarrelLuigiToBoardScript[];
extern const u8 gBarrelMarioNoScript[];
extern const u8 gBarrelLuigiNoScript[];
extern const u8 gClassBarrelGame[];
extern const u8 gClassBarrelDrawTask[];
extern const struct MiniObjClass gClassBarrelMarks[];
extern const struct MiniObjClass gClassBarrelLuigi[];
extern const struct MiniObjClass gClassBarrelMario[];
extern const struct MiniObjClass gClassBarrelClock[];

#endif /* GUARD_MINIGAME_SLOT_PUZZLE_H */
