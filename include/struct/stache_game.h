#ifndef GUARD_STRUCT_STACHE_GAME_H
#define GUARD_STRUCT_STACHE_GAME_H

#include "global.h"
#include "struct/mini_obj.h"
#include "struct/task.h"

struct DialogWindow;
struct StacheBar;
struct StacheClock;
struct StacheMouth;
struct StacheScores;

/* The game: the player thrusts the bar up to bounce the falling stars into the open mouth until the time is
 * up. */
class StacheGame : public Task
{
public:
    struct MiniObjList *objs;
    struct StacheDrawTask *drawTask;
    u8 filler24[0x28 - 0x24];

    struct DialogWindow *window;
    struct StacheBar *bar;
    struct StacheMouth *leftMouth;
    struct StacheMouth *rightMouth;
    struct StacheScores *scores;
    struct StacheClock *clock;
    struct Scroller *pausePanel;

    struct MiniObj *host;           /* comes in to say the texts */
    struct MiniObj *clockStopLabel; /* shows while the clock stands still */
    struct Timer timer;             /* of the fades */
    s32 bestScore;                  /* since the minigame was entered */
    s32 stage;                      /* enum StacheGameStage */
    s32 nextStage;                  /* after the pause */
    s32 step;                       /* within the stage */
    s32 rightIsOpen;                /* the mouth that is open, or was the last to be */
    s32 clockStopTime;              /* frames until it goes on */

    u16 pauseStep;
    u16 spawnTime;  /* a star every fourth frame */
    u16 spawnCount; /* 0 to 15, decides the kind of the next star */
    u16 flags;      /* STACHE_GAME_* */

    StacheGame(u8 prio, const char *tag);
    virtual ~StacheGame();
    virtual void run();
    void step_objs();
    void intro();
    void play();
    void results();
    void paused();
};

/* StacheGame.flags */
#define STACHE_GAME_INTRO_DONE 1

/* StacheGame.stage */
enum StacheGameStage
{
    STACHE_STAGE_INIT, /* start the music */
    STACHE_STAGE_FADE_IN,
    STACHE_STAGE_INTRO,
    STACHE_STAGE_PLAY,
    STACHE_STAGE_RESULTS,
    STACHE_STAGE_PAUSE, /* goes on with nextStage */
    STACHE_STAGE_FADE_OUT,
    STACHE_STAGE_EXIT, /* delete the game */
};

/* StacheGame.step in the intro */
enum StacheIntroStep
{
    STACHE_INTRO_SETUP,
    STACHE_INTRO_DOOR_OPENS, /* the right mouth is the door */
    STACHE_INTRO_HOST_COMES,
    STACHE_INTRO_WELCOME,
    STACHE_INTRO_PRESS_START,
    STACHE_INTRO_HOST_LEAVES,
    STACHE_INTRO_DOOR_CLOSES,

    STACHE_INTRO_MOUTHS_RISE, /* from here on the game can be paused */
    STACHE_INTRO_WAIT,
    STACHE_INTRO_MOUTHS_CHEW,
    STACHE_INTRO_LAST_WAIT
};

/* StacheGame.step in the game */
enum StachePlayStep
{
    STACHE_PLAY_SETUP,
    STACHE_PLAY_RUN,
    STACHE_PLAY_CLOSE_MOUTHS /* the time is up */
};

/* StacheGame.step after it */
enum StacheResultsStep
{
    STACHE_RESULTS_SETUP,
    STACHE_RESULTS_MOUTHS_SINK,
    STACHE_RESULTS_LAST_STARS,
    STACHE_RESULTS_DOOR_OPENS,
    STACHE_RESULTS_HOST_COMES,
    STACHE_RESULTS_HOST_LEAVES, /* to play again */
    STACHE_RESULTS_DOOR_CLOSES,
    STACHE_RESULTS_ASK_AGAIN,
    STACHE_RESULTS_LAST_TEXT /* then the game is over */
};

/* StacheGame.pauseStep */
enum StachePauseStep
{
    STACHE_PAUSE_START,
    STACHE_PAUSE_PANEL_COMES,
    STACHE_PAUSE_WAIT,
    STACHE_PAUSE_PANEL_LEAVES
};

#endif /* GUARD_STRUCT_STACHE_GAME_H */
