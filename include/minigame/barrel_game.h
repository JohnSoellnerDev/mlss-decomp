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

#define SE_BINK_TALK    0x93
#define SE_BARREL_SLIDE 0x97 /* repeats until it is stopped */

/* BarrelGame.state */
enum BarrelGameState
{
    BARREL_GAME_START,    /* reload the palettes, start the music */
    BARREL_GAME_FADE_IN,  /* wait for the timer */
    BARREL_GAME_MENU,     /* BarrelGame::menu */
    BARREL_GAME_TUTORIAL, /* BarrelGame::tutorial */
    BARREL_GAME_PLAY,     /* BarrelGame::play */
    BARREL_GAME_PAUSED,   /* BarrelGame::paused */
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

class BarrelGame : public Task
{
public:
    struct MiniObjList *objs;
    struct DialogWindow *window;
    struct BarrelDrawTask *drawTask;

    struct BarrelMario *mario; /* slides columns */
    struct BarrelLuigi *luigi; /* slides rows */
    struct BarrelBoard *board;
    struct BarrelMarks *marks;
    struct Scroller *view;
    struct BarrelClock *clock;

    struct Timer timer; /* of the fades */
    u32 state;          /* enum BarrelGameState */
    u32 step;           /* within the state: enum BarrelMenuStep, ... */
    s32 bestScore;      /* since the minigame was entered */
    u16 flags;          /* BARREL_GAME_* */

    BarrelGame(u8 prio, const char *tag);
    virtual ~BarrelGame();
    virtual void run();
    void menu();
    void tutorial();
    void play();
    void paused();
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

/* What is said in the game, in each language */
extern u8 *const gTextBarrelGreeting[]; /* "I am Bink! Nice to meet you!" */
extern u8 *const gTextBarrelYes[];      /* "Nice work. Yes! Nice!" */
extern u8 *const gTextBarrelNo[];
extern u8 *const gTextBarrelPracticing[];
extern u8 *const gTextBarrelTired[];  /* "I rest a bit." */
extern u8 *const gTextBarrelTimeUp[]; /* "You stop right there!" */
extern u8 *const gTextBarrelWon[];    /* "Not bad, friend of mine!" */
extern u8 *const gTextBarrelLost[];   /* "Are you really up for this?" */
extern u8 *const gTextBarrelRules[];  /* "Just line up barrels of the same color." */

extern u8 *const gTextBarrelWalk[];        /* "Mario, you use Left and Right" */
extern u8 *const gTextBarrelNextBarrels[]; /* "I will show you how to move barrels" */
extern u8 *const gTextBarrelMarioMoves[];
extern u8 *const gTextBarrelLuigiMoves[];
extern u8 *const gTextBarrelGoodTeacher[]; /* the end of the tutorial */

extern u8 *const gTextBarrelFirstAsk[]; /* "If you get 10 Barrel points, you can be my sidekick." */
extern u8 *const gTextBarrelAsk[];      /* "Want to Barrel?" */
extern u8 *const gTextBarrelAskQuit[];  /* "Want to quit practicing?" */

extern const u8 gSpriteFrameBaseByMode[];
extern const u8 gBarrelMarioToBoardScript[];
extern const u8 gBarrelLuigiToBoardScript[];
extern const u8 gBarrelMarioNoScript[];
extern const u8 gBarrelLuigiNoScript[];

/* Draws the sprites of "Barrel" each frame, whatever the game itself does; the game is its parent. */
class BarrelDrawTask : public Task
{
public:
    s32 scrollX;
    s32 scrollY;

    BarrelDrawTask(u8 prio, const char *tag);
    virtual ~BarrelDrawTask();
    virtual void run();
};

#endif /* GUARD_MINIGAME_BARREL_GAME_H */
