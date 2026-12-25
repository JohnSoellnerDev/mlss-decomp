#ifndef GUARD_MINIGAME_BARREL_GAME_H
#define GUARD_MINIGAME_BARREL_GAME_H

#include "global.h"
#include "minigame/barrel_board.h"
#include "minigame/common.h"
#include "struct/dialog_window.h"
#include "struct/mini_obj.h"
#include "struct/task.h"

/* The BG map with the board and the marks of the two cursors; off screen it has the arrows for the marks. */
#define BOARD_MAP ((u16 *)BG_MAP(13))

/* The BG map with the scores and the clock. Off screen it has the labels in each language (4x2 tiles at row
 * gBarrelLabelRows[lang]) and the digits 0 to 9 (1x2 tiles, from (16, 20) on). */
#define HUD_MAP ((u16 *)BG_MAP(14))

/* The BG map of the cells' lights */
#define CELL_MAP ((u16 *)BG_MAP(15))

extern const u8 gHeapTagBarrelView[];

#define SE_BINK_TALK    0x93
#define SE_BARREL_SLIDE 0x97 /* repeats until it is stopped */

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
    u32 state;          /* enum BarrelGameState */
    u32 step;           /* within the state: enum BarrelMenuStep, ... */
    s32 bestScore;      /* since the minigame was entered */
    u16 flags;          /* BARREL_GAME_* */
};

/* BarrelGame.flags */
#define BARREL_GAME_FIRST_TEXT          0x01 /* the greeting of the first visit is still to come */
#define BARREL_GAME_AFTER_MENU_TUTORIAL 0x02 /* the tutorial was chosen */
#define BARREL_GAME_NO_CLOCK            0x04 /* practice: START ends it */
#define BARREL_GAME_WON                 0x08 /* ten points were reached once */
#define BARREL_GAME_OFFER_TUTORIAL      0x10 /* the menu starts on the third choice */

/* Variables and flags of the game */
#define VAR_BARREL_BEST_SCORE 0x1CDC /* of this visit */
#define VAR_BARREL_RECORD     0x1CE2
#define FLAG_BARREL_NEW_BEST  0x1EC /* the visit's best score is a win */
#define FLAG_BARREL_VISITED   0x1F2
#define FLAG_BARREL_WON       0x1F3

#define BARREL_GAME_WIN_SCORE 10
#define BARREL_GAME_SECONDS   180
#define BARREL_PRACTICE_LINES 32 /* then Bink takes a rest */

/* What is said in the game: offsets for LANG_TEXT */
#define TEXT_BARREL_GREETING   0x11C590 /* "I am Bink! Nice to meet you!" */
#define TEXT_BARREL_YES        0x11C5CC /* "Nice work. Yes! Nice!" */
#define TEXT_BARREL_NO         0x11C5E0
#define TEXT_BARREL_PRACTICING 0x11C608
#define TEXT_BARREL_TIRED      0x11C61C /* "I rest a bit." */
#define TEXT_BARREL_TIME_UP    0x11C644 /* "You stop right there!" */
#define TEXT_BARREL_WON        0x11C658 /* "Not bad, friend of mine!" */
#define TEXT_BARREL_LOST       0x11C66C /* "Are you really up for this?" */
#define TEXT_BARREL_RULES      0x11C680 /* "Just line up barrels of the same color." */

#define TEXT_BARREL_WALK         0x11C694 /* "Mario, you use Left and Right" */
#define TEXT_BARREL_NEXT_BARRELS 0x11C6A8 /* "I will show you how to move barrels" */
#define TEXT_BARREL_MARIO_MOVES  0x11C6BC
#define TEXT_BARREL_LUIGI_MOVES  0x11C6D0
#define TEXT_BARREL_GOOD_TEACHER 0x11C6E4 /* the end of the tutorial */

#define TEXT_BARREL_FIRST_ASK 0x11C928 /* "If you get 10 Barrel points, you can be my sidekick." */
#define TEXT_BARREL_ASK       0x11C93C /* "Want to Barrel?" */
#define TEXT_BARREL_ASK_QUIT  0x11C950 /* "Want to quit practicing?" */

static inline void board_reset_score(struct BarrelBoard *board)
{
    board->score = 0;
    board->linesCleared = 0;
    board->flags &= ~BARREL_BOARD_NEW_BEST;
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
bool barrel_board_is_moving(struct BarrelBoard *board);
s32 barrel_board_level(struct BarrelBoard *board);
void barrel_board_set_color(u32 unused, struct MiniObj *piece, u32 value);
void barrel_board_destroy(void *ptr, u32 flags);

void barrel_clock_wind_up(struct BarrelClock *clock);
void barrel_clock_step(struct BarrelClock *clock);
void barrel_clock_destroy(struct BarrelClock *clock, u32 flags);
struct BarrelClock *barrel_clock_init(struct BarrelClock *clock);

void barrel_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags);
struct MiniDrawTask *barrel_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag);

extern const u8 gHeapTagBarrelFade[];
extern const u8 gSpriteFrameBaseByMode[];
extern const u8 gBarrelMarioToBoardScript[];
extern const u8 gBarrelLuigiToBoardScript[];
extern const u8 gBarrelMarioNoScript[];
extern const u8 gBarrelLuigiNoScript[];
extern const u8 gClassBarrelGame[];
extern const u8 gClassBarrelDrawTask[];
extern const struct MiniObjClass gClassBarrelLuigi[];
extern const struct MiniObjClass gClassBarrelMario[];
extern const struct MiniObjClass gClassBarrelClock[];

#endif /* GUARD_MINIGAME_BARREL_GAME_H */
