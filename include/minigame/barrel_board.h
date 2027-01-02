#ifndef GUARD_MINIGAME_BARREL_BOARD_H
#define GUARD_MINIGAME_BARREL_BOARD_H

#include "global.h"
#include "struct/mini_obj.h"

class BarrelBoard;

#define BARREL_BOARD_SIZE 6

/* The place of a cell's barrel, 1/256 px */
#define BARREL_CELL           (16 * ONE_PIXEL)
#define BARREL_BELOW_SCREEN_Y (154 * ONE_PIXEL)

/* Bink's hands, where a barrel starts its flight */
#define BINK_THROW_X (200 * ONE_PIXEL)
#define BINK_THROW_Y (52 * ONE_PIXEL)

/* Mario walks above the board and Luigi at its left. */
#define BARREL_MARIO_Y (36 * ONE_PIXEL)
#define BARREL_LUIGI_X (48 * ONE_PIXEL)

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

/* Which barrels come in for a cleared line (BarrelBoard::level) */
enum BarrelLevel
{
    BARREL_LEVEL_EASY,
    BARREL_LEVEL_MEDIUM, /* from 8 lines on */
    BARREL_LEVEL_HARD    /* from 16 lines on */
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

#define BARREL_BRO_NO_SLIDE 1 /* may not slide its line */
#define BARREL_BRO_NO_MOVE  2 /* may not go to another line */

/* The clock of a timed game */
class BarrelClock : public MiniObj
{
public:
    s32 seconds; /* left */
    s32 frames;  /* into the current second */
    u8 visible;

    BarrelClock();
    virtual ~BarrelClock();
    void draw();
    void hide();
    void step();
    void wind_up();
};

/* BarrelMarks.anim: whether A is held */
#define MARKS_IDLE    0
#define MARKS_PRESSED 5

/* The two bars that mark the row and the column of the cursors while A is held */
class BarrelMarks : public MiniObj
{
public:
    MiniObj *row;
    MiniObj *column;

    BarrelMarks(MiniObjList *list);
    virtual ~BarrelMarks();
    void step(BarrelBoard *board, u32 x, u32 y);
    void show();
    void hide();
};

/* BarrelBoard.timers */
#define BARREL_ROWS    0
#define BARREL_COLUMNS 1

class BarrelBoard
{
public:
    /* Bink and the pieces on the board */
    MiniObj *bink;         /* throws in the barrels; the texts show above him */
    MiniObj *cheeringBink; /* comes in after three or four lines at once */
    MiniObj *pieces[BARREL_BOARD_SIZE][BARREL_BOARD_SIZE];
    u8 filler98[0x10]; /* unknown */

    /* Frames until the next step of each moving row and column. While the board is dealt the first three
       of the columns are the time, the row and the column of the next piece. */
    s32 timers[2][BARREL_BOARD_SIZE];

    /* The score and the lines */
    s32 score;
    s32 bestScore;
    s32 linesCleared;
    s32 linesDealt;

    /* What the board is doing, and its values */
    u16 flags;                                       /* BARREL_BOARD_* */
    u16 soundOn;                                     /* the sliding sound is playing */
    u8 values[BARREL_BOARD_SIZE][BARREL_BOARD_SIZE]; /* 1..5, 0: empty */

    BarrelBoard(MiniObjList *list);
    ~BarrelBoard();

    /* Dealing and filling the board */
    void deal(const u8 *src, u8 shuffle, u8 throwIn);
    void empty();
    void refill_row(s32 row);
    void refill_column(s32 col);

    /* Sliding a row or a column */
    void slide_left(s32 row);
    void slide_right(s32 row);
    void slide_up(s32 col);
    void slide_down(s32 col);

    /* Moving the pieces */
    void step(MiniObjList *list);
    bool is_moving();
    void set_color(MiniObj *piece, u32 value);
    s32 level();

    /* The score on the board */
    void draw_scores();
    void show_scores();
    void hide_scores();
    void reset_score();

    /* The sliding sound */
    void start_sound();
    void stop_sound();
};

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

/* Luigi, who picks a row of the board */
class BarrelLuigi : public MiniObj
{
public:
    s32 line;  /* 0..5 */
    s32 moves; /* counted for the tutorial */
    u16 flags; /* BARREL_BRO_* */

    BarrelLuigi();
    virtual ~BarrelLuigi();
    void step(BarrelBoard *board);
    void go_home();
};

/* Mario, who picks a column of the board */
class BarrelMario : public MiniObj
{
public:
    s32 line;  /* 0..5 */
    s32 moves; /* counted for the tutorial */
    u16 flags; /* BARREL_BRO_* */

    BarrelMario();
    virtual ~BarrelMario();
    void step(BarrelBoard *board);
    void go_home();
};

#endif /* GUARD_MINIGAME_BARREL_BOARD_H */
