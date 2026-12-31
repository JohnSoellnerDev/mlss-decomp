#ifndef GUARD_STRUCT_CHUCKOLA_GAME_H
#define GUARD_STRUCT_CHUCKOLA_GAME_H

#include "global.h"
#include "struct/mini_obj.h"
#include "struct/task.h"

struct ChuckolaField;
struct ChuckolaPair;
struct Chuckorok;
struct DialogWindow;
struct TimeBar;

/* The field that the brothers stay in: it has no data of its own */
class ChuckolaField
{
public:
    ChuckolaField();
    ~ChuckolaField();
    void keep_inside(struct Vec3 *pos, struct Vec3 *vel);
};

/* ChuckolaGame.stage */
enum ChuckolaGameStage
{
    CHUCKOLA_GAME_START, /* reload the palettes, start the music */
    CHUCKOLA_GAME_FADE_IN,
    CHUCKOLA_GAME_MENU,     /* ChuckolaGame::menu */
    CHUCKOLA_GAME_TUTORIAL, /* ChuckolaGame::tutorial */
    CHUCKOLA_GAME_PLAY,     /* ChuckolaGame::play */
    CHUCKOLA_GAME_PAUSED,   /* START goes back to playing */
    CHUCKOLA_GAME_FADE_OUT,
    CHUCKOLA_GAME_EXIT
};

/* ChuckolaGame.flags */
#define CHUCKOLA_GAME_FIRST_TIME     0x01 /* one more text before the menu */
#define CHUCKOLA_GAME_RECORD_SET     0x02 /* the player has beaten the first record before: the short menu */
#define CHUCKOLA_GAME_HOLD           0x04 /* the tutorial holds the objects still */
#define CHUCKOLA_GAME_SHOW_SCORE     0x08
#define CHUCKOLA_GAME_OFFER_TUTORIAL 0x10 /* the cursor starts on "practice" */

/* ChuckolaGame.step in CHUCKOLA_GAME_MENU */
enum ChuckolaMenuStep
{
    CHUCKOLA_MENU_ASK,
    CHUCKOLA_MENU_WELCOME,
    CHUCKOLA_MENU_ANSWER,
    CHUCKOLA_MENU_START, /* the game or the tutorial */
    CHUCKOLA_MENU_LEAVE
};

/* ChuckolaGame.step in CHUCKOLA_GAME_TUTORIAL */
enum ChuckolaTutorialStep
{
    LESSON_CHUCKOROKS_ENTER,
    LESSON_ROCK_THROWN,
    LESSON_ROCK_STOPS,
    LESSON_ROCK_TEXT,
    LESSON_ROCK_BOUNCES,
    LESSON_COLOR_TEXT,
    LESSON_WAIT_FOR_HIT,

    LESSON_MUSHROOM_THROWN,
    LESSON_MUSHROOM_STOPS,
    LESSON_MUSHROOM_TEXT,
    LESSON_CATCH_MUSHROOM,

    LESSON_BARRIER_TEXT,
    LESSON_WAIT_FOR_FIRE,
    LESSON_BARRIER_OFF,
    LESSON_BARRIER_OFF_TEXT,
    LESSON_OVER
};

/* ChuckolaGame.step in CHUCKOLA_GAME_PLAY */
enum ChuckolaPlayStep
{
    ROUND_SHOW_RECORD,
    ROUND_RECORD_SHOWN,
    ROUND_HIDE_RECORD,
    ROUND_SHOW_SCORE,
    ROUND_CHUCKOROKS_ENTER,

    ROUND_PLAY,
    ROUND_TIME_OVER,
    ROUND_SAY_SCORE,
    ROUND_ANSWER,
    ROUND_AGAIN,
    ROUND_SAY_GOODBYE,
    ROUND_LEAVE
};

#define CHUCKOROKS 11

/* The task of Chuckola Bounce */
class ChuckolaGame : public Task
{
public:
    struct MiniObjList *objs;
    struct ChuckolaPair *pair;
    struct ChuckolaField *field;
    struct Banner *banner;
    struct ChuckolaDrawTask *drawTask;
    struct Scroller *view;
    u8 filler34[0x38 - 0x34];

    struct DialogWindow *window;
    struct TimeBar *timeBar;
    struct Chuckorok *chuckoroks[CHUCKOROKS]; /* of the tutorial */
    struct NumberLabel *scoreLabel;
    struct Timer wait;    /* of the fades and of the score label */
    s16 scroll[0x100][2]; /* of BG3 in each line (x, y) */

    u32 stage;     /* enum ChuckolaGameStage */
    u32 step;      /* within the stage */
    s32 stepTime;  /* frames counted in the current step */
    s32 turn;      /* of the ring of Chuckoroks, 1/256 */
    s32 record;    /* at least CHUCKOLA_FIRST_RECORD */
    s32 bestScore; /* of this visit */
    u32 wavePhase; /* of the waves of BG3 */
    u32 flags;     /* CHUCKOLA_GAME_... */

    ChuckolaGame(u8 prio, const char *tag);
    virtual ~ChuckolaGame();
    virtual void run();
    void menu();
    void tutorial();
    void play();
    void draw();
    void paused();
    void show_score();
    void hide_score();
};

/* What a thrown rock leaves behind */
class ChuckolaTrail : public MiniObj
{
public:
    ChuckolaTrail(struct Vec3 *pos, s32 offX, s32 offZ);
    virtual ~ChuckolaTrail();
};

#endif /* GUARD_STRUCT_CHUCKOLA_GAME_H */
