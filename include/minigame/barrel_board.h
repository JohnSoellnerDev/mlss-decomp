#ifndef GUARD_MINIGAME_BARREL_BOARD_H
#define GUARD_MINIGAME_BARREL_BOARD_H

#include "global.h"
#include "struct/mini_obj.h"

#define BARREL_BOARD_SIZE 6

/* The place of a cell's barrel, 1/256 px */
#define BARREL_CELL           PIXELS(16)
#define BARREL_X(column)      ((column) * BARREL_CELL + PIXELS(70))
#define BARREL_Y(row)         ((row) * BARREL_CELL + PIXELS(58))
#define BARREL_BELOW_SCREEN_Y PIXELS(154)

/* Bink's hands, where a barrel starts its flight */
#define BINK_THROW_X PIXELS(200)
#define BINK_THROW_Y PIXELS(52)

/* Mario walks above the board and Luigi at its left. */
#define BARREL_MARIO_X(column) ((column) * BARREL_CELL + PIXELS(72))
#define BARREL_MARIO_Y         PIXELS(36)
#define BARREL_LUIGI_X         PIXELS(48)
#define BARREL_LUIGI_Y(row)    ((row) * BARREL_CELL + PIXELS(60))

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

#define SE_BARREL_ROW_CLEARED    0x7A
#define SE_BARREL_COLUMN_CLEARED 0x7B
#define SE_BARREL_THROW          0xA7

/* A brother who picks a line of the board: Mario a column, Luigi a row */
struct BarrelBro
{
    struct MiniObj base;
    s32 line;  /* 0..5 */
    s32 moves; /* counted for the tutorial */
    u16 flags; /* BARREL_BRO_* */
};

#define BARREL_BRO_NO_SLIDE 1 /* may not slide its line */
#define BARREL_BRO_NO_MOVE  2 /* may not go to another line */

/* The clock of a timed game */
struct BarrelClock
{
    struct MiniObj base;
    s32 seconds; /* left */
    s32 frames;  /* into the current second */
    u8 visible;
};

/* BarrelMarks.base.anim: whether A is held */
#define MARKS_IDLE    0
#define MARKS_PRESSED 5

/* The two bars that mark the row and the column of the cursors while A is held */
struct BarrelMarks
{
    struct MiniObj base;
    struct MiniObj *row;
    struct MiniObj *column;
};

/* BarrelBoard.timers */
#define BARREL_ROWS    0
#define BARREL_COLUMNS 1

struct BarrelBoard
{
    struct MiniObj *bink;         /* throws in the barrels; the texts show above him */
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
    u16 flags;                                       /* BARREL_BOARD_* */
    u16 soundOn;                                     /* the sliding sound is playing */
    u8 values[BARREL_BOARD_SIZE][BARREL_BOARD_SIZE]; /* 1..5, 0: empty */
};

#define DEAL_TIME(board)   ((board)->timers[BARREL_COLUMNS][0])
#define DEAL_ROW(board)    ((board)->timers[BARREL_COLUMNS][1])
#define DEAL_COLUMN(board) ((board)->timers[BARREL_COLUMNS][2])

/* BarrelBoard.flags */
#define BARREL_BOARD_ROW      0x0001 /* a row slides or is cleared */
#define BARREL_BOARD_LEFT     0x0002
#define BARREL_BOARD_RIGHT    0x0004
#define BARREL_BOARD_COLUMN   0x0008 /* a column slides or is cleared */
#define BARREL_BOARD_UP       0x0010
#define BARREL_BOARD_DOWN     0x0020
#define BARREL_BOARD_CLEARING 0x0040
#define BARREL_BOARD_MOVING   0x007F

#define BARREL_BOARD_LOCKED      0x0080 /* the brothers can't slide or walk */
#define BARREL_BOARD_NEW_BEST    0x0100
#define BARREL_BOARD_DEALING     0x0200 /* the whole board is being filled */
#define BARREL_BOARD_EMPTYING    0x0400 /* all pieces fall out */
#define BARREL_BOARD_NO_REFILL   0x0800 /* a cleared line keeps its values (tutorial) */
#define BARREL_BOARD_SCORE_SHOWN 0x1000

/* Whether a line is still moving. */
static inline bool board_is_moving(struct BarrelBoard *board)
{
    s32 i;

    for (i = 0; i < 2 * BARREL_BOARD_SIZE; i++)
    {
        if (board->timers[0][i] != 0)
            return true;
    }

    return false;
}

void barrel_clock_draw(struct BarrelClock *clock);
void barrel_clock_hide(struct BarrelClock *clock);
struct BarrelBoard *barrel_board_init(struct BarrelBoard *board, struct MiniObjList *list);

void barrel_board_deal(struct BarrelBoard *board, const u8 *src, u8 shuffle, u8 throwIn);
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

extern const struct MiniObjClass gClassBarrelMarks[];

#endif /* GUARD_MINIGAME_BARREL_BOARD_H */
