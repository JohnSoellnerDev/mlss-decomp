/* "The Star 'Stache Smash": the machine in the arcade of Little Fungitown. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/vec3_lerp.h"
#include "minigame/bg_map.h"
#include "minigame/common.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "minigame/stache_smash.h"
#include "script/script_vars.h"
#include "struct/dialog_window.h"
#include "struct/lang_text.h"
#include "struct/mini_obj.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/fade_task.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

/* What is said in the game: offsets for LANG_TEXT */
#define TEXT_STACHE_WELCOME 0x11C824 /* "our most popular machine" */
#define TEXT_STACHE_PRESS_START 0x11C838 /* "to view the rules" */
#define TEXT_STACHE_CONGRATULATIONS 0x11C860
#define TEXT_STACHE_GOODBYE 0x11C874
#define TEXT_STACHE_ASK_AGAIN 0x11C9A0
#define TEXT_STACHE_HIGH_SCORE 0x11C9B4

#define SPRITE_STACHE_GAME 0x5007

/* The animations of SPRITE_STACHE_GAME */
enum StacheAnim
{
    STACHE_ANIM_RIGHT_END,
    STACHE_ANIM_LEFT_END,
    STACHE_ANIM_BAR,
    STACHE_ANIM_UPPER_LIP,
    STACHE_ANIM_LOWER_LIP,
    STACHE_ANIM_STAR, /* one of each kind */
    STACHE_ANIM_LEFT_EYES = 0x9,
    STACHE_ANIM_HOST,
    STACHE_ANIM_HOST_TALKS,
    STACHE_ANIM_RIGHT_EYES,
    STACHE_ANIM_SCORE_DIGIT = 0x11, /* 0 to 9 */
    STACHE_ANIM_CLOCK_DIGIT = 0x1B, /* 0 to 9 */
    STACHE_ANIM_CLOCK_STOP = 0x25
};

/* MiniObj.kind of the objects of this game */
enum StacheObjKind
{
    STACHE_OBJ_BAR,
    STACHE_OBJ_BAR_END,
    STACHE_OBJ_MOUTH,
    STACHE_OBJ_UPPER_LIP,
    STACHE_OBJ_LOWER_LIP,
    STACHE_OBJ_EYES,
    STACHE_OBJ_STAR,
    STACHE_OBJ_HOST,
    STACHE_OBJ_SCORE_DIGIT,
    STACHE_OBJ_CLOCK_DIGIT,
    STACHE_OBJ_CLOCK_STOP
};

#define SE_STACHE_STAR 0x2E
#define SE_STACHE_PAUSE 0x37
#define SE_STACHE_BOMB 0x40
#define SE_STACHE_MOUTH_OPENS 0x5C
#define SE_STACHE_HOST_TALK 0x70
#define SE_STACHE_THRUST 0x97 /* loops */

/* The variables of the save file the game writes */
#define VAR_STACHE_BEST_SCORE 0x1CDD  /* of this visit */
#define VAR_STACHE_RECORD 0x1CE3
#define FLAG_STACHE_NEW_BEST 0x1ED    /* the visit's best score is above STACHE_FIRST_RECORD */
#define FLAG_STACHE_RECORD_SET 0x1F1  /* the record has been broken once */

/* The record to beat at first */
#define STACHE_FIRST_RECORD 200

/* The digits of the clock and the scores; one rolls to the next number in a few frames. */
#define DIGIT_WIDTH PIXELS(16)
#define DIGIT_HEIGHT PIXELS(16)
#define DIGIT_ROLL_FRAMES 6
#define CLOCK_Y PIXELS(48)
#define SCORES_Y PIXELS(24)

extern const u8 gHeapTagStacheScoreDigit[];

/* The seconds that are left */
struct StacheClock
{
    struct MiniObj *digits[2]; /* tens and ones */
    s32 shown[2]; /* the number each of them shows */
    s32 prev[2];  /* the one it showed before */
    s32 value;
    s32 frames; /* of the current second */
};

/* Counts the clock down when tick is set, then shows the seconds: with snap both digits at once, otherwise
 * each digit that differs rolls down to the next number. */
void stache_clock_step(struct StacheClock *clock, u8 snap, u8 tick)
{
    s32 digit[2];
    s32 i;
    s32 rest;
    s32 (*divide)(s32, s32);

    if (tick != 0)
    {
        if (++clock->frames >= 60)
        {
            clock->frames = 0;
            if (--clock->value < 0)
                clock->value = 0;
        }
    }
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    rest = MOD(clock->value, 100);
    digit[0] = divide(rest, 10);
    digit[1] = MOD(clock->value, 10);

    if (snap != 0)
    {
        for (i = 0; i < 2; i++)
        {
            clock->prev[i] = digit[i];
            clock->shown[i] = digit[i];
            sprite_set_anim(clock->digits[i]->sprite, digit[i] + STACHE_ANIM_CLOCK_DIGIT, 0, NULL, 0);
            mini_obj_set_pos(clock->digits[i], clock->digits[i]->pos.x, CLOCK_Y, 0);
        }
    }
    else
    {
        for (i = 0; i < 2; i++)
        {
            if (mini_obj_is_done(clock->digits[i]))
            {
                if (clock->shown[i] != digit[i])
                {
                    clock->prev[i] = clock->shown[i];
                    if (--clock->shown[i] < 0)
                        clock->shown[i] = 9;
                    sprite_set_anim(clock->digits[i]->sprite, clock->shown[i] + STACHE_ANIM_CLOCK_DIGIT, 0,
                                    NULL, 0);
                    mini_obj_set_pos(clock->digits[i], clock->digits[i]->pos.x, CLOCK_Y - DIGIT_HEIGHT, 0);
                    mini_obj_move_to(clock->digits[i], clock->digits[i]->pos.x, CLOCK_Y, 0, DIGIT_ROLL_FRAMES,
                                     MOVE_EASED);
                }
            }
            else
                mini_obj_run_script(clock->digits[i]);
        }
    }
}

/* A number of three digits */
struct StacheScore
{
    s32 value;
    s32 shown[3]; /* the number each digit shows */
    s32 prev[3];  /* the one it showed before */
};

/* The score of the try and the best score */
struct StacheScores
{
    struct MiniObj *digits[2][3]; /* hundreds, tens and ones of each */
    struct StacheScore counters[2]; /* SCORE_* */
    u32 newBest;
};

/* StacheScores.counters */
#define SCORE_NOW 0
#define SCORE_BEST 1
#define SCORE_MAX 999

/* Makes the score and the best score, with their digits. */
struct StacheScores *stache_scores_init(struct StacheScores *scores, struct MiniObjList *list, u32 best)
{
    s32 i;
    struct MiniObj **row;

    for (i = 0; i < 3; i++)
    {
        scores->digits[SCORE_NOW][i] = NEW(mini_obj_init(
            heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheScoreDigit, 0), STACHE_OBJ_SCORE_DIGIT));
        mini_obj_list_append(list, scores->digits[SCORE_NOW][i]);
        mini_obj_create_sprite(scores->digits[SCORE_NOW][i], 4, SPRITE_STACHE_GAME, 0,
                               STACHE_ANIM_SCORE_DIGIT, 3);
        scores->digits[SCORE_BEST][i] = NEW(mini_obj_init(
            heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheScoreDigit, 0), STACHE_OBJ_SCORE_DIGIT));
        mini_obj_list_append(list, scores->digits[SCORE_BEST][i]);
        mini_obj_create_sprite(scores->digits[SCORE_BEST][i], 4, SPRITE_STACHE_GAME, 0,
                               STACHE_ANIM_SCORE_DIGIT, 3);
        scores->digits[SCORE_NOW][i]->pos.x = CELLS(4) + i * DIGIT_WIDTH;
        scores->digits[SCORE_NOW][i]->pos.y = SCORES_Y;
        scores->digits[SCORE_BEST][i]->pos.x = CELLS(9) + i * DIGIT_WIDTH;
        scores->digits[SCORE_BEST][i]->pos.y = SCORES_Y;
    }
    scores->counters[SCORE_BEST].value = best;
    stache_scores_reset(scores);
    stache_scores_step(scores, 1);
    return scores;
}

/* Shows the score and the best score: with snap all digits at once, otherwise each digit that differs rolls
 * up to the next number. */
void stache_scores_step(struct StacheScores *scores, u8 snap)
{
    s32 score[3];
    s32 best[3];
    s32 i;

    score[0] = DIV(MOD(scores->counters[SCORE_NOW].value, 1000), 100);
    score[1] = DIV(MOD(scores->counters[SCORE_NOW].value, 100), 10);
    score[2] = MOD(scores->counters[SCORE_NOW].value, 10);
    best[0] = DIV(MOD(scores->counters[SCORE_BEST].value, 1000), 100);
    best[1] = DIV(MOD(scores->counters[SCORE_BEST].value, 100), 10);
    best[2] = MOD(scores->counters[SCORE_BEST].value, 10);

    if (snap != 0)
    {
        for (i = 0; i < 3; i++)
        {
            scores->counters[SCORE_NOW].shown[i] = scores->counters[SCORE_NOW].prev[i] = score[i];
            sprite_set_anim(scores->digits[SCORE_NOW][i]->sprite, score[i] + STACHE_ANIM_SCORE_DIGIT, 0, NULL,
                            0);
            mini_obj_set_pos(scores->digits[SCORE_NOW][i], scores->digits[SCORE_NOW][i]->pos.x, SCORES_Y, 0);
            scores->counters[SCORE_BEST].shown[i] = scores->counters[SCORE_BEST].prev[i] = best[i];
            sprite_set_anim(scores->digits[SCORE_BEST][i]->sprite, best[i] + STACHE_ANIM_SCORE_DIGIT, 0, NULL,
                            0);
            mini_obj_set_pos(scores->digits[SCORE_BEST][i], scores->digits[SCORE_BEST][i]->pos.x, SCORES_Y,
                             0);
        }
    }
    else
    {
        for (i = 0; i < 3; i++)
        {
            if (mini_obj_is_done(scores->digits[SCORE_NOW][i]))
            {
                if (scores->counters[SCORE_NOW].shown[i] != score[i])
                {
                    scores->counters[SCORE_NOW].prev[i] = scores->counters[SCORE_NOW].shown[i];
                    if (++scores->counters[SCORE_NOW].shown[i] > 9)
                        scores->counters[SCORE_NOW].shown[i] = 0;
                    sprite_set_anim(scores->digits[SCORE_NOW][i]->sprite,
                                    scores->counters[SCORE_NOW].shown[i] + STACHE_ANIM_SCORE_DIGIT, 0, NULL,
                                    0);
                    mini_obj_set_pos(scores->digits[SCORE_NOW][i], scores->digits[SCORE_NOW][i]->pos.x,
                                     SCORES_Y - DIGIT_HEIGHT, 0);
                    mini_obj_move_to(scores->digits[SCORE_NOW][i], scores->digits[SCORE_NOW][i]->pos.x,
                                     SCORES_Y, 0, DIGIT_ROLL_FRAMES, MOVE_EASED);
                }
            }
            else
                mini_obj_run_script(scores->digits[SCORE_NOW][i]);
            if (mini_obj_is_done(scores->digits[SCORE_BEST][i]))
            {
                if (scores->counters[SCORE_BEST].shown[i] != best[i])
                {
                    scores->counters[SCORE_BEST].prev[i] = scores->counters[SCORE_BEST].shown[i];
                    if (++scores->counters[SCORE_BEST].shown[i] > 9)
                        scores->counters[SCORE_BEST].shown[i] = 0;
                    sprite_set_anim(scores->digits[SCORE_BEST][i]->sprite,
                                    scores->counters[SCORE_BEST].shown[i] + STACHE_ANIM_SCORE_DIGIT, 0, NULL,
                                    0);
                    mini_obj_set_pos(scores->digits[SCORE_BEST][i], scores->digits[SCORE_BEST][i]->pos.x,
                                     SCORES_Y - DIGIT_HEIGHT, 0);
                    mini_obj_move_to(scores->digits[SCORE_BEST][i], scores->digits[SCORE_BEST][i]->pos.x,
                                     SCORES_Y, 0, DIGIT_ROLL_FRAMES, MOVE_EASED);
                }
            }
            else
                mini_obj_run_script(scores->digits[SCORE_BEST][i]);
        }
    }
}

extern const struct MiniObjClass gClassStacheMouth[];
extern const u8 gHeapTagStacheUpperLip[];
extern const u8 gHeapTagStacheLowerLip[];
extern const u8 gHeapTagStacheEyes[];
extern const u8 gHeapTagStacheFade[];

/* An end of the bar: a button thrusts it up, and it falls again on its own. */
struct StacheBarEnd
{
    struct MiniObj base;
    s32 unused; /* only cleared */
    s32 speed; /* added to the height each frame */
    s32 x;
    s32 y; /* bounces (at half the speed) between BAR_TOP and BAR_BOTTOM */
};

#define BAR_TOP PIXELS(88)
#define BAR_BOTTOM PIXELS(120)

#define BAR_ACCELERATION 0x20
#define BAR_MAX_RISE 0x100
#define BAR_MAX_FALL PIXELS(2)

/* The mustache: stars bounce off the line from (x1, y1) to (x2, y2). */
struct StacheBar
{
    struct MiniObj base;
    struct StacheBarEnd *left;  /* B */
    struct StacheBarEnd *right; /* A */
    s32 x1;
    s32 y1;
    s32 x2;
    s32 y2;
    s32 angle;
    s32 soundOn; /* the thrust sound is playing */
};

/* StacheMouth.state */
enum StacheMouthState
{
    MOUTH_OPEN,
    MOUTH_CLOSED,
    MOUTH_OPENING,
    MOUTH_CLOSING
};

#define MOUTH_FULL_GAP PIXELS(24)

/* The mouths go up and down between these heights. */
#define MOUTH_TOP PIXELS(64)
#define MOUTH_BOTTOM PIXELS(128)
#define MOUTH_MIDDLE PIXELS(96) /* where they start */

/* How far the eyes are behind the mouth */
#define EYES_DISTANCE PIXELS(40)

/* The mouth at the left or right border: it goes up and down and catches stars while it is open. */
struct StacheMouth
{
    struct MiniObj base;
    struct MiniObj *upper;
    struct MiniObj *lower;
    struct MiniObj *eyes;
    s32 state;    /* enum StacheMouthState */
    s32 unused;    /* only cleared */
    s32 ySpeed;   /* turns round at MOUTH_TOP and MOUTH_BOTTOM */
    s32 upperGap; /* from the middle to the upper lip */
    s32 lowerGap; /* and to the lower one */
    s32 wobble;   /* phase of the eyes' wobble, 0: still */
};

/* StacheStar.kind: what it is worth is in gStacheStarPoints */
enum StacheStarKind
{
    STAR_ONE_POINT,
    STAR_THREE_POINTS,
    STAR_STOPS_CLOCK, /* for a second; five points */
    STAR_BOMB         /* shuts the mouth it flies into */
};

/* Speeds of the stars, in 1/256 px a frame */
#define STAR_GRAVITY 0x40
#define STAR_MAX_SPEED PIXELS(4)
#define STAR_MIN_ENTRY_SPEED 0x100 /* a slower one bounces off the open mouth */

/* The walls the stars bounce off */
#define PLAYFIELD_LEFT PIXELS(32)
#define PLAYFIELD_RIGHT PIXELS(208)

#define SCREEN_WIDTH_FIXED PIXELS(SCREEN_WIDTH)
#define SCREEN_HEIGHT_FIXED PIXELS(SCREEN_HEIGHT)

/* StacheStar.state */
enum StacheStarState
{
    STAR_FALLING,
    STAR_IN_LEFT,
    STAR_IN_RIGHT
};

/* A star that falls into the screen from above, bounces off the bar and the walls and flies into a mouth */
struct StacheStar
{
    struct MiniObj base;
    s32 speedX;
    s32 speedY;
    s32 kind;
    s32 state; /* enum StacheStarState */
    s32 radius;
};

/* The game: the player thrusts the bar up to bounce the falling stars into the open mouth until the time is
 * up. */
struct StacheGame
{
    struct Task task;
    struct MiniObjList *objs;
    struct MiniDrawTask *drawTask;
    u8 filler24[0x28 - 0x24];
    struct DialogWindow *window;
    struct StacheBar *bar;
    struct StacheMouth *leftMouth;
    struct StacheMouth *rightMouth;
    struct StacheScores *scores;
    struct StacheClock *clock;
    struct Scroller *pausePanel;
    struct MiniObj *host;       /* comes in to say the texts */
    struct MiniObj *clockStopLabel; /* shows while the clock stands still */
    struct Timer timer;         /* of the fades */
    s32 bestScore;              /* since the minigame was entered */
    s32 stage;                  /* enum StacheGameStage */
    s32 nextStage;              /* after the pause */
    s32 step;                   /* within the stage */
    s32 rightIsOpen;            /* the mouth that is open, or was the last to be */
    s32 clockStopTime;              /* frames until it goes on */
    u16 pauseStep;
    u16 spawnTime;              /* a star every fourth frame */
    u16 spawnCount;             /* 0 to 15, decides the kind of the next star */
    u16 flags;                  /* STACHE_GAME_* */
};

/* StacheGame.flags */
#define STACHE_GAME_INTRO_DONE 1

/* StacheGame.stage */
enum StacheGameStage
{
    STACHE_STAGE_INIT,     /* start the music */
    STACHE_STAGE_FADE_IN,
    STACHE_STAGE_INTRO,
    STACHE_STAGE_PLAY,
    STACHE_STAGE_RESULTS,
    STACHE_STAGE_PAUSE,    /* goes on with nextStage */
    STACHE_STAGE_FADE_OUT,
    STACHE_STAGE_EXIT,     /* delete the game */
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

extern const s8 gStacheStarPoints[];

static inline u32 sys_lang(void)
{
    return gSys.lang;
}

/* stache_bar_start_sound, inline */
static inline void bar_start_sound(struct StacheBar *bar)
{
    if (bar->soundOn == 0)
    {
        bar->soundOn = 1;
        play_sound(SE_STACHE_THRUST, -1);
    }
}

/* stache_bar_stop_sound, inline */
static inline void bar_stop_sound(struct StacheBar *bar)
{
    if (bar->soundOn != 0)
    {
        bar->soundOn = 0;
        sound_stop_song(SE_STACHE_THRUST);
    }
}

/* The game waits: the pause panel comes in, and afterwards the game goes on with the given stage. */
#define PAUSE_GAME(game, stageAfter)    \
    bar_stop_sound((game)->bar);        \
    play_sound(SE_STACHE_PAUSE, -1);    \
    (game)->nextStage = (stageAfter);   \
    (game)->stage = STACHE_STAGE_PAUSE; \
    (game)->pauseStep = STACHE_PAUSE_START

/* stache_bar_end_rise, inline */
static inline void bar_end_rise(struct StacheBarEnd *end)
{
    end->speed += BAR_ACCELERATION;
    if (end->speed > BAR_MAX_RISE)
        end->speed = BAR_MAX_RISE;
    stache_bar_end_move(end);
}

/* stache_bar_end_fall, inline */
static inline void bar_end_fall(struct StacheBarEnd *end)
{
    end->speed -= BAR_ACCELERATION;
    if (end->speed < -BAR_MAX_FALL)
        end->speed = -BAR_MAX_FALL;
    stache_bar_end_move(end);
}

/* stache_scores_reset, inline */
static inline void scores_reset(struct StacheScores *scores)
{
    scores->counters[SCORE_NOW].value = 0;
    scores->newBest = 0;
}

/* stache_scores_add, inline */
static inline void scores_add(struct StacheScores *scores, s32 points)
{
    scores->counters[SCORE_NOW].value += points;
    if (scores->counters[SCORE_NOW].value < 0)
        scores->counters[SCORE_NOW].value = 0;
    if (scores->counters[SCORE_NOW].value > SCORE_MAX)
        scores->counters[SCORE_NOW].value = SCORE_MAX;
    if (scores->counters[SCORE_BEST].value < scores->counters[SCORE_NOW].value)
    {
        scores->counters[SCORE_BEST].value = scores->counters[SCORE_NOW].value;
        scores->newBest = 1;
    }
}

/* stache_clock_wind_up, inline */
static inline void clock_wind_up(struct StacheClock *clock)
{
    clock->value = 60;
    clock->frames = 0;
}

/* A bomb hits an open mouth: it closes, and the eyes behind it wobble. */
static inline void mouth_shut(struct StacheMouth *mouth)
{
    if (mouth->state == MOUTH_OPEN)
    {
        mouth->state = MOUTH_CLOSING;
        mouth->wobble += 0x10;
        play_sound(SE_STACHE_BOMB, -1);
    }
}

/* Both mouths go to a height, in a second. */
#define MOUTHS_MOVE_TO(game, y)                                                                       \
    mini_obj_move_to(&(game)->leftMouth->base, (game)->leftMouth->base.pos.x, y, 0, 60, MOVE_STEADY); \
    mini_obj_move_to(&(game)->rightMouth->base, (game)->rightMouth->base.pos.x, y, 0, 60, MOVE_STEADY)

/* The host says a text; the window's tail points above his head. */
#define HOST_SAYS(game, text)                                                                              \
    dialog_say((game)->window, LANG_TEXT(text), (game)->host->sprite->x - 8, (game)->host->sprite->y - 16, \
               0);                                                                                         \
    sprite_set_anim((game)->host->sprite, STACHE_ANIM_HOST_TALKS, 0, NULL, 0)

/* The host comes in through the opened right mouth, or goes out again. */
#define HOST_WALKS_TO(game, toX, frames)                                 \
    sprite_set_anim((game)->host->sprite, STACHE_ANIM_HOST, 0, NULL, 0); \
    mini_obj_move_to((game)->host, toX, HOST_Y, 0, frames, MOVE_EASED)

#define HOST_IN_X PIXELS(252)
#define HOST_OUT_X PIXELS(288) /* off the screen */
#define HOST_Y PIXELS(112)

/* How far the right mouth opens for the host */
#define DOOR_FULL_GAP PIXELS(36)

/* stache_mouth_is_closed, inline */
static inline bool mouth_is_closed(struct StacheMouth *mouth)
{
    if (mouth->state == MOUTH_CLOSED)
        return true;
    return false;
}

extern const struct MiniObjClass gClassStacheStar[];
extern const s8 gStacheStarRadii[];

/* stache_star_init, inline */
static inline struct StacheStar *star_init(struct StacheStar *star, u32 kind)
{
    mini_obj_init(&star->base, STACHE_OBJ_STAR);
    star->base.vtable = gClassStacheStar;
    star->kind = kind;
    star->state = STAR_FALLING;
    mini_obj_create_sprite(&star->base, 4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_STAR + kind, 2);
    star->radius = PIXELS(gStacheStarRadii[star->kind]);
    star->base.pos.x = PIXELS(rand_scaled(0x58, 0x98));
    star->base.pos.y = -PIXELS(8);
    star->base.pos.z = 0;
    star->speedX = rand_scaled(-0x100, 0x100);
    star->speedY = 0;
    return star;
}

/* stache_clock_is_done, inline */
static inline bool clock_is_done(struct StacheClock *clock)
{
    if (clock->value == 0 && mini_obj_is_done(clock->digits[0]) && mini_obj_is_done(clock->digits[1]))
        return true;
    return false;
}

extern const struct MiniObjClass gClassStacheBar[];
extern const struct MiniObjClass gClassStacheBarEnd[];
extern const u8 gHeapTagStacheLeftEnd[];
extern const u8 gHeapTagStacheRightEnd[];

/* stache_bar_end_init, inline */
static inline struct StacheBarEnd *bar_end_init(struct StacheBarEnd *end, u32 anim, s32 x)
{
    mini_obj_init(&end->base, STACHE_OBJ_BAR_END);
    end->base.vtable = gClassStacheBarEnd;
    mini_obj_create_sprite(&end->base, 4, SPRITE_STACHE_GAME, 0, anim, 2);
    end->speed = 0;
    end->unused = 0;
    end->x = x;
    end->y = BAR_BOTTOM;
    return end;
}

/* Makes the bar with its two ends. */
struct StacheBar *stache_bar_init(struct StacheBar *bar, struct MiniObjList *list)
{
    mini_obj_init(&bar->base, STACHE_OBJ_BAR);
    bar->base.vtable = gClassStacheBar;
    bar->left = NEW(bar_end_init(heap_new(sizeof(struct StacheBarEnd), 0, gHeapTagStacheLeftEnd, 0),
                                 STACHE_ANIM_LEFT_END, PIXELS(80)));
    mini_obj_list_append(list, &bar->left->base);
    bar->right = NEW(bar_end_init(heap_new(sizeof(struct StacheBarEnd), 0, gHeapTagStacheRightEnd, 0),
                                  STACHE_ANIM_RIGHT_END, PIXELS(160)));
    mini_obj_list_append(list, &bar->right->base);
    mini_obj_create_sprite(&bar->base, 4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_BAR, 2);
    bar->y1 = 0;
    bar->x1 = 0;
    bar->y2 = 0;
    bar->x2 = 0;
    bar->soundOn = 0;
    stache_bar_place(bar);
    return bar;
}

/* One frame of the bar: B thrusts the left end up and A the right one; an end that is let go falls again. */
void stache_bar_step(struct StacheBar *bar)
{
    if (gSys.keys[0].held & B_BUTTON)
        bar_end_rise(bar->left);

    else
        bar_end_fall(bar->left);

    if (gSys.keys[0].held & A_BUTTON)
        bar_end_rise(bar->right);

    else
        bar_end_fall(bar->right);

    if (gSys.keys[0].held & (A_BUTTON | B_BUTTON))
        stache_bar_start_sound(bar);
    else
        stache_bar_stop_sound(bar);
    stache_bar_place(bar);
}

/* Lays the bar through its two ends. Stars bounce off a line of 64 px to either side of its middle. */
void stache_bar_place(struct StacheBar *bar)
{
    s32 dx, dy, len;

    dx = bar->right->x - bar->left->x;
    dy = bar->right->y - bar->left->y;
    bar->angle = -arc_tan2(dx >> 8, dy >> 8);
    bar->base.sprite->rotation = bar->angle;
    bar->base.pos.x = bar->left->x + (dx >> 1);
    bar->base.pos.y = bar->left->y + (dy >> 1);
    len = SQRT(dx * dx + dy * dy);
    dx = DIV(dx << 14, len);
    dy = DIV(dy << 14, len);
    bar->x1 = bar->base.pos.x - dx;
    bar->y1 = bar->base.pos.y - dy;
    bar->x2 = bar->base.pos.x + dx;
    bar->y2 = bar->base.pos.y + dy;
    bar->left->base.pos.x = bar->left->x;
    bar->left->base.pos.y = bar->left->y + CELLS(2);
    bar->right->base.pos.x = bar->right->x;
    bar->right->base.pos.y = bar->right->y + CELLS(2);
}

/* Makes a mouth at (x, y); the one at the right border is mirrored. It starts closed and moves by yStep a
 * frame. */
struct StacheMouth *stache_mouth_init(struct StacheMouth *mouth, struct MiniObjList *list, s32 x, s32 y,
                                      s32 yStep)
{
    struct Sprite *upperSprite;

    mini_obj_init(&mouth->base, STACHE_OBJ_MOUTH);
    mouth->base.vtable = gClassStacheMouth;
    mouth->upper =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheUpperLip, 0), STACHE_OBJ_UPPER_LIP);
    mini_obj_list_append(list, mouth->upper);
    mini_obj_create_sprite(mouth->upper, 4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_UPPER_LIP, 2);
    mouth->lower =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheLowerLip, 0), STACHE_OBJ_LOWER_LIP);
    mini_obj_list_append(list, mouth->lower);
    mini_obj_create_sprite(mouth->lower, 4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_LOWER_LIP, 2);
    mouth->eyes =
        NEW(mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheEyes, 0), STACHE_OBJ_EYES));
    mini_obj_list_append(list, mouth->eyes);
    if (x > PIXELS(120))
    {
        upperSprite = mouth->upper->sprite;
        mouth->lower->sprite->oam.flipX = 1;
        upperSprite->oam.flipX = 1;
        mini_obj_create_sprite(mouth->eyes, 4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_RIGHT_EYES, 2);
    }
    else
    {
        mini_obj_create_sprite(mouth->eyes, 4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_LEFT_EYES, 2);
    }
    mouth->base.pos.x = x;
    mouth->base.pos.y = y;
    mouth->unused = 0;
    mouth->ySpeed = yStep;
    mouth->upperGap = 0;
    mouth->lowerGap = 0;
    mouth->state = MOUTH_CLOSED;
    mouth->wobble = 0;
    stache_mouth_place(mouth);
    return mouth;
}

/* One frame of a mouth: it moves up and down between MOUTH_TOP and MOUTH_BOTTOM, and opens or closes by a
 * pixel a frame. */
void stache_mouth_step(struct StacheMouth *mouth)
{
    s32 *ySpeed = &mouth->ySpeed;
    s32 gap;

    mouth->base.pos.y += *ySpeed;
    if (mouth->base.pos.y < MOUTH_TOP)
    {
        mouth->base.pos.y = MOUTH_TOP;
        *ySpeed = -*ySpeed;
    }
    else if (mouth->base.pos.y > MOUTH_BOTTOM)
    {
        mouth->base.pos.y = MOUTH_BOTTOM;
        *ySpeed = -*ySpeed;
    }

    switch (mouth->state)
    {
    case MOUTH_CLOSED:
        break;
    case MOUTH_OPENING:
        gap = mouth->upperGap + 0x100;
        mouth->upperGap = gap;
        mouth->lowerGap = gap;
        if (mouth->upperGap <= MOUTH_FULL_GAP)
            break;
        mouth->lowerGap = MOUTH_FULL_GAP;
        mouth->upperGap = MOUTH_FULL_GAP;
        mouth->state = MOUTH_OPEN;
        break;
    case MOUTH_CLOSING:
        gap = mouth->upperGap - 0x100;
        mouth->upperGap = gap;
        mouth->lowerGap = gap;
        if (mouth->upperGap >= 0)
            break;
        mouth->lowerGap = 0;
        mouth->upperGap = 0;
        mouth->state = MOUTH_CLOSED;
        break;
    }
    stache_mouth_place(mouth);
}

/* Places the parts of a mouth. The eyes sit behind it, off the screen, and swing out by half a sine wave when
 * they wobble. */
void stache_mouth_place(struct StacheMouth *mouth)
{
    struct MiniObj *eyes;
    s32 offset;
    s32 x;

    mouth->upper->pos.x = mouth->base.pos.x;
    mouth->upper->pos.y = mouth->base.pos.y - mouth->upperGap;
    mouth->lower->pos.x = mouth->base.pos.x;
    mouth->lower->pos.y = mouth->base.pos.y + mouth->lowerGap;

    if (mouth->wobble != 0)
    {
        mouth->wobble += 3;
        if (mouth->wobble > 0x80)
            mouth->wobble = 0;
    }

    if (mouth->upper->sprite->oam.flipX)
    {
        offset = gSineTable[(u8)mouth->wobble];
        eyes = mouth->eyes;
        if (offset < 0)
            offset += 63;
        offset >>= 6; /* offset / 64 */
        offset *= 32;
        offset -= EYES_DISTANCE;
        x = mouth->base.pos.x - offset;
    }
    else
    {
        offset = gSineTable[(u8)mouth->wobble];
        eyes = mouth->eyes;
        if (offset < 0)
            offset += 63;
        offset >>= 6; /* offset / 64 */
        offset *= 32;
        offset -= EYES_DISTANCE;
        x = mouth->base.pos.x + offset;
    }
    eyes->pos.x = x;
    eyes->pos.y = mouth->base.pos.y;
}

/* One frame of a star: it falls, bounces off the bar and the walls, and flies into an open mouth. Returns its
 * points once it is through (negative for a bomb), else 0. A star that has left the screen is deleted. */
s32 stache_star_step(struct StacheStar *star, struct MiniObjList *list, struct StacheBar *bar,
                     struct StacheMouth *left, struct StacheMouth *right)
{
    s32 nx;
    s32 ny;
    s32 dx;
    s32 dy;
    s32 px;
    s32 py;
    s32 dist;
    s32 lenSq;
    s32 dot;
    s32 cross;
    s32 kind;
    s32 (*divFn)(s32, s32);
    s32 r; /* the radius, then x - radius */

    nx = star->base.pos.x + star->speedX;
    ny = star->base.pos.y + star->speedY;
    switch (star->state)
    {
    case STAR_FALLING:
        dx = bar->x2 - bar->x1;
        dy = bar->y2 - bar->y1;
        lenSq = dx * dx + dy * dy;
        px = nx - bar->x1;
        py = ny - bar->y1;
        dot = dx * px + dy * py;
        if (lenSq < dot)
        {
            px = bar->x2 - nx;
            py = bar->y2 - ny;
            dot = dx * px + dy * py;
        }
        if (dot < 0)
        {
            dist = SQRT(px * px + py * py);
        }
        else
        {
            divFn = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
            cross = px * dy - py * dx;
            if (cross < 0)
                cross = -cross;
            dist = divFn(cross, SQRT(lenSq));
        }
        if (dist < star->radius)
        {
            px = nx - bar->x1;
            py = ny - bar->y1;
            dot = DIV(dx * px + dy * py, lenSq >> 8);
            px = ((dx * dot) >> 8) - px;
            py = ((dy * dot) >> 8) - py;
            star->base.pos.x = nx + px - px * star->radius / dist;
            star->base.pos.y = ny + py - py * star->radius / dist;
            dot = DIV((dx * star->speedX + dy * star->speedY) << 4, lenSq >> 8);
            star->speedX += ((((dx * dot) >> 12) - star->speedX) * 3) >> 1;
            star->speedY += ((((dy * dot) >> 12) - star->speedY) * 3) >> 1;
        }
        else
        {
            if (nx - star->radius < PLAYFIELD_LEFT)
            {
                if (ny - star->radius > left->upper->pos.y && ny + star->radius < left->lower->pos.y &&
                    star->speedX < -STAR_MIN_ENTRY_SPEED)
                {
                    star->state = STAR_IN_LEFT;
                    star->speedX = (star->speedX * 3) >> 1;
                }
                else
                    star->speedX = (-star->speedX * 3) >> 2;
            }
            else if (nx + star->radius > PLAYFIELD_RIGHT)
            {
                if (ny - star->radius > right->upper->pos.y && ny + star->radius < right->lower->pos.y &&
                    star->speedX > STAR_MIN_ENTRY_SPEED)
                {
                    star->state = STAR_IN_RIGHT;
                    star->speedX = (star->speedX * 3) >> 1;
                }
                else
                    star->speedX = (-star->speedX * 3) >> 2;
            }
            star->base.pos.x = nx;
            star->base.pos.y = ny;
        }
        if (star->speedX < 0)
            star->speedX++;
        else if (star->speedX > 0)
            star->speedX--;
        break;
    case STAR_IN_LEFT:
        if (star->radius + ny > left->lower->pos.y)
        {
            star->speedY = -star->speedY >> 1;
            ny = star->base.pos.y + star->speedY;
        }
        star->base.pos.x = nx;
        star->base.pos.y = ny;
        break;
    case STAR_IN_RIGHT:
        if (star->radius + ny > right->lower->pos.y)
        {
            star->speedY = -star->speedY >> 1;
            ny = star->base.pos.y + star->speedY;
        }
        star->base.pos.x = nx;
        star->base.pos.y = ny;
        break;
    }
    star->speedY += STAR_GRAVITY;
    if (star->speedX < -STAR_MAX_SPEED)
        star->speedX = -STAR_MAX_SPEED;
    if (star->speedX > STAR_MAX_SPEED)
        star->speedX = STAR_MAX_SPEED;
    if (star->speedY < -STAR_MAX_SPEED)
        star->speedY = -STAR_MAX_SPEED;
    if (star->speedY > STAR_MAX_SPEED)
        star->speedY = STAR_MAX_SPEED;
    switch (star->state)
    {
    case STAR_FALLING:
    {
        s32 y = star->base.pos.y;

        r = star->radius;
        if (y - r > SCREEN_HEIGHT_FIXED)
        {
            mini_obj_list_unlink(list, &star->base);
            if (star != NULL)
                MINI_OBJ_DELETE(&star->base);
        }
        break;
    }
    case STAR_IN_LEFT:
    case STAR_IN_RIGHT:
        /* through at the bottom or at a side (dot is x here) */
        if (star->base.pos.y - star->radius > SCREEN_HEIGHT_FIXED ||
            (dot = star->base.pos.x) + (r = star->radius) < 0 || (r = dot - r) > SCREEN_WIDTH_FIXED)
        {
            kind = star->kind;
            mini_obj_list_unlink(list, &star->base);
            if (star != NULL)
                MINI_OBJ_DELETE(&star->base);
            return gStacheStarPoints[kind];
        }
        break;
    }
    return 0;
}

extern const u8 gClassStacheGame[];
extern const u8 gHeapTagStacheObjs[];
extern const u8 gHeapTagStacheWindow[];
extern const u8 gHeapTagStacheScroller[];
extern const u8 gStacheTiles[];
extern const u8 gStacheMap[];
extern const u8 gStachePalettesBright[];
extern const u8 gStachePalettes[];
extern const u16 gStacheLabelPlaces[][6];
extern const u8 gHeapTagStacheDrawTask[];
extern const u8 gClassStacheDrawTask[];
extern const u8 gHeapTagStacheBar[];
extern const u8 gHeapTagStacheLeftMouth[];
extern const u8 gHeapTagStacheRightMouth[];
extern const u8 gHeapTagStacheClock[];
extern const u8 gHeapTagStacheDigit[];
extern const u8 gHeapTagStacheHost[];
extern const u8 gHeapTagStacheClockStop[];

/* The BG map with the scenery; off screen it has the labels in each language. */
#define STACHE_MAP ((u16 *)(VRAM + 0x6800))

/* stache_clock_init, inline */
static inline struct StacheClock *clock_init(struct StacheClock *clock, struct MiniObjList *list)
{
    s32 i;
    struct MiniObj *digit;

    for (i = 0; i < 2; i++)
    {
        clock->digits[i] = NEW(mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheDigit, 0),
                                             STACHE_OBJ_CLOCK_DIGIT));
        mini_obj_list_append(list, clock->digits[i]);
        mini_obj_create_sprite(clock->digits[i], 4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_CLOCK_DIGIT, 3);
        digit = clock->digits[i];
        digit->pos.x = CELLS(7) + i * DIGIT_WIDTH;
        digit->pos.y = CLOCK_Y;
    }
    stache_clock_wind_up(clock);
    stache_clock_step(clock, 1, 0);
    return clock;
}

/* stache_draw_task_init, inline */
static inline struct MiniDrawTask *draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    task_insert(&drawTask->task, prio, tag);
    drawTask->task.vtable = gClassStacheDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}

/* Makes the game: its screen, the bar, the mouths, the scores, the clock and the host. */
struct StacheGame *stache_game_init(struct StacheGame *game, u8 prio, const u8 *tag)
{
    s32 best;
    u16 slots;
    struct MiniDrawTask *drawTask;

    task_insert(&game->task, prio, tag);
    game->task.vtable = gClassStacheGame;
    timer_init_default(&game->timer);
    game->flags = 0;
    MINIGAME_FADE(&game->timer, FADE_FROM_BLACK, gHeapTagStacheFade);
    game->bestScore = STACHE_FIRST_RECORD;
    game_flag_set(FLAG_STACHE_NEW_BEST, 0);
    write_var(VAR_STACHE_BEST_SCORE, 0);
    best = read_var(VAR_STACHE_RECORD);
    if (best < STACHE_FIRST_RECORD)
        best = STACHE_FIRST_RECORD;
    game->objs = NEW(mini_obj_list_init(heap_new(sizeof(struct MiniObjList), 0, gHeapTagStacheObjs, 0)));
    game->window =
        dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagStacheWindow, 0), 1, 2, 0x17, 0xD);
    dialog_set_sound(game->window, SE_STACHE_HOST_TALK);
    game->pausePanel = NEW(scroller_init(heap_new(sizeof(struct Scroller), 0, gHeapTagStacheScroller, 0), 8));
    scroller_set_pos(game->pausePanel, 0, -SCREEN_HEIGHT_FIXED);
    scroller_step(game->pausePanel);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(13);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(0) | BGCNT_SCREENBASE(14) | BGCNT_TXT256x512;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    REG_BUF_BG2HOFS = REG_BUF_BG2VOFS = 0;
    vram_load_packed(gStacheTiles, (void *)VRAM);
    vram_load_packed(gStacheMap, STACHE_MAP);
    CpuFastFill(0, (void *)(VRAM + 0x7800), 0x800);
    if (gSys.gbPlayer == 1)
        vram_load_packed(gStachePalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gStachePalettes, BG_PALETTE(0));
    copy_map_tiles_4x2(STACHE_MAP, gStacheLabelPlaces[sys_lang()][0], gStacheLabelPlaces[sys_lang()][1], 13,
                       3);
    copy_map_tiles_4x2(STACHE_MAP, gStacheLabelPlaces[sys_lang()][2], gStacheLabelPlaces[sys_lang()][3], 18,
                       0);
    copy_map_tiles_4x2(STACHE_MAP, gStacheLabelPlaces[sys_lang()][4], gStacheLabelPlaces[sys_lang()][5], 8,
                       0);
    LOAD_SPRITE(4, SPRITE_STACHE_GAME);
    obj_palettes_load(4, SPRITE_STACHE_GAME, 0, 0, 0, &slots, -1);
    drawTask = draw_task_init(heap_new(sizeof(struct MiniDrawTask), 0, gHeapTagStacheDrawTask, 0), 8,
                              gHeapTagStacheDrawTask);
    game->drawTask = drawTask;
    drawTask->task.parent = &game->task;
    game->nextStage = STACHE_STAGE_INIT;
    game->stage = STACHE_STAGE_INIT;
    game->step = 0;
    game->rightIsOpen = 0;
    mini_obj_list_append(
        game->objs, &(game->bar = stache_bar_init(heap_new(sizeof(struct StacheBar), 0, gHeapTagStacheBar, 0),
                                                  game->objs))
                         ->base);
    mini_obj_list_append(game->objs,
                         &(game->leftMouth = stache_mouth_init(
                               heap_new(sizeof(struct StacheMouth), 0, gHeapTagStacheLeftMouth, 0),
                               game->objs, 0, PIXELS(128), 0x80))
                              ->base);
    mini_obj_list_append(game->objs,
                         &(game->rightMouth = stache_mouth_init(
                               heap_new(sizeof(struct StacheMouth), 0, gHeapTagStacheRightMouth, 0),
                               game->objs, PIXELS(240), PIXELS(128), -0x80))
                              ->base);
    game->scores = NEW(stache_scores_init(heap_new(sizeof(struct StacheScores), 0, gHeapTagStacheScroller, 0),
                                          game->objs, best));
    game->clock =
        NEW(clock_init(heap_new(sizeof(struct StacheClock), 0, gHeapTagStacheClock, 0), game->objs));
    mini_obj_list_append(
        game->objs, game->host = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheHost, 0),
                                               STACHE_OBJ_HOST));
    mini_obj_create_sprite(game->host, 4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_HOST, 2);
    game->host->pos.x = HOST_OUT_X;
    game->host->pos.y = HOST_Y;
    mini_obj_list_append(game->objs, (game->clockStopLabel = mini_obj_init(
                                          heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheClockStop, 0),
                                          STACHE_OBJ_CLOCK_STOP)));
    mini_obj_create_sprite(game->clockStopLabel, 4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_CLOCK_STOP, 2);
    game->clockStopLabel->depth = 0x100;
    game->clockStopLabel->pos.x = PIXELS(120);
    game->clockStopLabel->pos.y = CLOCK_Y;
    game->clockStopLabel->sprite->flags.hold = 1;
    mini_obj_list_place_sprites(game->objs, 0, 0);
    game->spawnTime = 0;
    game->spawnCount = 0;
    game->clockStopTime = 0;
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = ALL_PALETTES;
    return game;
}

void stache_game_step(struct StacheGame *game)
{
    rand_scaled(0, 2); /* only keeps the random numbers going */
    switch (game->stage)
    {
    case STACHE_STAGE_INIT:
        gSys.palMask = -1;
        music_play(0, SONG_STACHE_SMASH, -1);
        game->stage = STACHE_STAGE_FADE_IN;
        break;
    case STACHE_STAGE_FADE_IN:
        if (timer_tick(&game->timer))
            game->stage = STACHE_STAGE_INTRO;
        break;
    case STACHE_STAGE_INTRO:
        stache_game_intro(game);
        break;
    case STACHE_STAGE_PLAY:
        stache_game_play(game);
        break;
    case STACHE_STAGE_RESULTS:
        stache_game_results(game);
        break;
    case STACHE_STAGE_PAUSE:
        stache_game_paused(game);
        break;
    case STACHE_STAGE_FADE_OUT:
        if (timer_tick(&game->timer))
            game->stage = STACHE_STAGE_EXIT;
        break;
    case STACHE_STAGE_EXIT:
        palette_fill(0);
        music_stop(0);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        if (game != NULL)
            task_delete(&game->task);
        return;
    default:
        break;
    }
    scroller_apply(game->pausePanel);
}

/* One frame of the bar, the mouths and the stars. The points of a caught star go to the score; a bomb shuts
 * the open mouth, and a star that stops the clock does so for a second. */
void stache_game_step_objs(struct StacheGame *game)
{
    struct MiniObj *node;
    struct MiniObj *next;
    s32 points;

    node = game->objs->head;
    while (node != NULL)
    {
        next = node->next;
        switch (node->kind)
        {
        case STACHE_OBJ_BAR:
            stache_bar_step((struct StacheBar *)node);
            break;
        case STACHE_OBJ_MOUTH:
            stache_mouth_step((struct StacheMouth *)node);
            break;
        case STACHE_OBJ_STAR:
            points = stache_star_step((struct StacheStar *)node, game->objs, game->bar, game->leftMouth,
                                      game->rightMouth);
            if (points == gStacheStarPoints[STAR_STOPS_CLOCK])
            {
                game->clockStopTime += 60;
                game->clockStopLabel->sprite->flags.hold = 0;
            }
            if (points >= 0)
            {
                if (points > 0)
                {
                    play_sound(SE_STACHE_STAR, -1);
                    scores_add(game->scores, points);
                }
            }
            else
            {
                scores_add(game->scores, -points);
                if (game->rightIsOpen == 0)
                    mouth_shut(game->leftMouth);
                else
                    mouth_shut(game->rightMouth);
            }
            break;
        }
        node = next;
    }
    stache_scores_step(game->scores, 0);
}

/* Before a try: the first time the host comes in and tells the rules or welcomes the player; then the mouths
 * take their places and show for a moment that they can open. */
void stache_game_intro(struct StacheGame *game)
{
    switch (game->step)
    {
    case STACHE_INTRO_MOUTHS_RISE:
    case STACHE_INTRO_WAIT:
    case STACHE_INTRO_MOUTHS_CHEW:
    case STACHE_INTRO_LAST_WAIT:
        if (gSys.keys[0].pressed & START_BUTTON)
        {
            PAUSE_GAME(game, STACHE_STAGE_INTRO);
            return;
        }
    }
    mini_obj_run_script(game->host);
    bar_end_rise(game->bar->left);
    bar_end_rise(game->bar->right);
    stache_bar_place(game->bar);
    mini_obj_run_script(&game->leftMouth->base);
    mini_obj_run_script(&game->rightMouth->base);
    stache_scores_step(game->scores, 0);
    stache_clock_step(game->clock, 0, 0);

    switch (game->step)
    {
    case STACHE_INTRO_SETUP:
        game->clockStopTime = 0;
        scores_reset(game->scores);
        clock_wind_up(game->clock);
        if ((game->flags & STACHE_GAME_INTRO_DONE) != 0)
        {
            MOUTHS_MOVE_TO(game, MOUTH_MIDDLE);
            game->step = STACHE_INTRO_MOUTHS_RISE;
            break;
        }
        game->step = STACHE_INTRO_DOOR_OPENS;
        game->flags |= STACHE_GAME_INTRO_DONE;
    case STACHE_INTRO_DOOR_OPENS:
        game->rightMouth->upperGap += 0x100;
        if (game->rightMouth->upperGap >= DOOR_FULL_GAP)
        {
            HOST_WALKS_TO(game, HOST_IN_X, 90);
            game->step = STACHE_INTRO_HOST_COMES;
        }
        break;
    case STACHE_INTRO_HOST_COMES:
        if (mini_obj_is_done(game->host))
        {
            if (!game_flag_get(FLAG_STACHE_RECORD_SET))
            {
                HOST_SAYS(game, TEXT_STACHE_WELCOME);
                game->step = STACHE_INTRO_WELCOME;
            }
            else
            {
                HOST_SAYS(game, TEXT_STACHE_PRESS_START);
                game->step = STACHE_INTRO_PRESS_START;
            }
        }
        break;
    case STACHE_INTRO_WELCOME:
        if (dialog_update(game->window) == 0)
        {
            dialog_close(game->window, 0);
            HOST_SAYS(game, TEXT_STACHE_PRESS_START);
            game->step = STACHE_INTRO_PRESS_START;
        }
        break;
    case STACHE_INTRO_PRESS_START:
        if (dialog_update(game->window) == 0)
        {
            dialog_close(game->window, 0);
            HOST_WALKS_TO(game, HOST_OUT_X, 30);
            game->step = STACHE_INTRO_HOST_LEAVES;
        }
        break;
    case STACHE_INTRO_HOST_LEAVES:
        if (mini_obj_is_done(game->host))
            game->step = STACHE_INTRO_DOOR_CLOSES;
        break;
    case STACHE_INTRO_DOOR_CLOSES:
        game->rightMouth->upperGap -= 0x100;
        if (game->rightMouth->upperGap <= 0)
        {
            game->rightMouth->upperGap = 0;
            MOUTHS_MOVE_TO(game, MOUTH_MIDDLE);
            game->step = STACHE_INTRO_MOUTHS_RISE;
        }
        break;
    case STACHE_INTRO_MOUTHS_RISE:
        if (mini_obj_is_done(&game->leftMouth->base))
        {
            mini_obj_wait(&game->leftMouth->base, 0x1E);
            game->step = STACHE_INTRO_WAIT;
        }
        break;
    case STACHE_INTRO_WAIT:
        if (mini_obj_is_done(&game->leftMouth->base))
        {
            game->step = STACHE_INTRO_MOUTHS_CHEW;
            mini_obj_wait(&game->leftMouth->base, 0x40);
        }
        break;
    case STACHE_INTRO_MOUTHS_CHEW:
        if (mini_obj_is_done(&game->leftMouth->base))
        {
            game->step = STACHE_INTRO_LAST_WAIT;
            mini_obj_wait(&game->leftMouth->base, 0x1E);
            game->leftMouth->upperGap = game->leftMouth->lowerGap = game->rightMouth->upperGap =
                game->rightMouth->lowerGap = 0;
        }
        else
        {
            game->leftMouth->upperGap = game->leftMouth->lowerGap = game->rightMouth->upperGap =
                game->rightMouth->lowerGap =
                    __builtin_abs(gSineTable[(game->leftMouth->base.time * 4) & 0xFF] / 64 * 16);
        }
        break;
    case STACHE_INTRO_LAST_WAIT:
        if (mini_obj_is_done(&game->leftMouth->base))
        {
            game->stage = STACHE_STAGE_PLAY;
            game->step = STACHE_PLAY_SETUP;
        }
        break;
    }
    stache_mouth_place(game->leftMouth);
    stache_mouth_place(game->rightMouth);
    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

extern const u8 gHeapTagStacheStar[];

/* A try: stars rain down, and the mouths open in turn, the next one once a bomb has shut the other. It is
 * over when the clock is and both mouths have closed. */
void stache_game_play(struct StacheGame *game)
{
    s32 kind;

    if (gSys.keys[0].pressed & START_BUTTON)
    {
        PAUSE_GAME(game, STACHE_STAGE_PLAY);
        return;
    }
    switch (game->step)
    {
    case STACHE_PLAY_SETUP:
        game->step = STACHE_PLAY_RUN;
        game->rightIsOpen = 0;
        break;
    case STACHE_PLAY_RUN:
        if (mini_obj_list_count_kind(game->objs, STACHE_OBJ_STAR) <= 15)
        {
            game->spawnTime++;
            if ((game->spawnTime & 3) == 0)
            {
                kind = STAR_ONE_POINT;
                switch (game->spawnCount)
                {
                case 0:
                    break;
                case 3:
                case 11:
                    kind = STAR_THREE_POINTS;
                    break;
                case 7:
                    kind = STAR_STOPS_CLOCK;
                    break;
                case 15:
                    kind = STAR_BOMB;
                    break;
                }
                if (++game->spawnCount > 15)
                    game->spawnCount = 0;
                mini_obj_list_append(
                    game->objs,
                    &star_init(heap_new(sizeof(struct StacheStar), 0, gHeapTagStacheStar, 0), kind)->base);
            }
        }
        if (mouth_is_closed(game->leftMouth) && mouth_is_closed(game->rightMouth))
        {
            if (game->rightIsOpen == 0)
            {
                game->rightMouth->state = MOUTH_OPENING;
                game->rightIsOpen = 1;
                play_sound(SE_STACHE_MOUTH_OPENS, -1);
            }
            else
            {
                game->leftMouth->state = MOUTH_OPENING;
                game->rightIsOpen = 0;
                play_sound(SE_STACHE_MOUTH_OPENS, -1);
            }
        }
        if (clock_is_done(game->clock))
        {
            game->step = STACHE_PLAY_CLOSE_MOUTHS;
            game->leftMouth->state = MOUTH_CLOSING;
            game->rightMouth->state = MOUTH_CLOSING;
        }
        break;
    case STACHE_PLAY_CLOSE_MOUTHS:
        if (mouth_is_closed(game->leftMouth) && mouth_is_closed(game->rightMouth))
        {
            game->step = STACHE_RESULTS_SETUP;
            game->stage = STACHE_STAGE_RESULTS;
        }
        break;
    }
    stache_game_step_objs(game);
    if (game->clockStopTime != 0)
    {
        game->clockStopTime--;
        stache_clock_step(game->clock, 0, 0);
        if (game->clockStopTime == 0)
        {
            sprite_set_anim(game->clockStopLabel->sprite, STACHE_ANIM_CLOCK_STOP, 0, NULL, 0);
            game->clockStopLabel->sprite->flags.hold = 1;
        }
    }
    else
    {
        stache_clock_step(game->clock, 0, 1);
    }
    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

/* After a try: the stars that are left still count, and when they are gone the host tells how it went and
 * asks whether to play again. */
void stache_game_results(struct StacheGame *game)
{
    struct MiniObj *node;
    struct MiniObj *next;
    s32 starCount;
    s32 points;

    mini_obj_run_script(game->host);
    mini_obj_run_script(&game->leftMouth->base);
    mini_obj_run_script(&game->rightMouth->base);
    bar_end_fall(game->bar->left);
    bar_end_rise(game->bar->right);
    stache_bar_place(game->bar);

    starCount = 0;
    node = game->objs->head;
    while (node != NULL)
    {
        next = node->next;
        if (node->kind == STACHE_OBJ_STAR)
        {
            starCount++;
            points = stache_star_step((struct StacheStar *)node, game->objs, game->bar, game->leftMouth,
                                      game->rightMouth);
            if (points < 0)
                points = -points;
            scores_add(game->scores, points);
        }
        node = next;
    }
    stache_scores_step(game->scores, 0);

    switch (game->step)
    {
    case STACHE_RESULTS_SETUP:
        game->clockStopTime = 0;
        sprite_set_anim(game->clockStopLabel->sprite, STACHE_ANIM_CLOCK_STOP, 0, NULL, 0);
        game->clockStopLabel->sprite->flags.hold = 1;
        bar_start_sound(game->bar);
        MOUTHS_MOVE_TO(game, MOUTH_BOTTOM);
        game->step = STACHE_RESULTS_MOUTHS_SINK;
        break;
    case STACHE_RESULTS_MOUTHS_SINK:
        if (mini_obj_is_done(&game->leftMouth->base))
        {
            bar_stop_sound(game->bar);
            mini_obj_wait(&game->leftMouth->base, 60);
            game->step = STACHE_RESULTS_LAST_STARS;
        }
        break;
    case STACHE_RESULTS_LAST_STARS:
        if (mini_obj_is_done(&game->leftMouth->base) && starCount == 0)
            game->step = STACHE_RESULTS_DOOR_OPENS;
        break;
    case STACHE_RESULTS_DOOR_OPENS:
        game->rightMouth->upperGap += 0x100;
        if (game->rightMouth->upperGap >= DOOR_FULL_GAP)
        {
            HOST_WALKS_TO(game, HOST_IN_X, 90);
            game->step = STACHE_RESULTS_HOST_COMES;
        }
        break;
    case STACHE_RESULTS_HOST_COMES:
        if (mini_obj_is_done(game->host))
        {
            if (game->bestScore < game->scores->counters[SCORE_NOW].value)
            {
                game->bestScore = game->scores->counters[SCORE_NOW].value;
                write_var(VAR_STACHE_BEST_SCORE, game->bestScore);
                game_flag_set(FLAG_STACHE_NEW_BEST, 1);
            }
            if (game->scores->newBest != 0)
            {
                write_var(VAR_STACHE_RECORD, game->scores->counters[SCORE_BEST].value);
                if (!game_flag_get(FLAG_STACHE_RECORD_SET))
                {
                    game_flag_set(FLAG_STACHE_RECORD_SET, 1);
                    HOST_SAYS(game, TEXT_STACHE_CONGRATULATIONS);
                    game->step = STACHE_RESULTS_LAST_TEXT;
                }
                else
                {
                    HOST_SAYS(game, TEXT_STACHE_HIGH_SCORE);
                    game->step = STACHE_RESULTS_ASK_AGAIN;
                }
            }
            else
            {
                HOST_SAYS(game, TEXT_STACHE_ASK_AGAIN);
                game->step = STACHE_RESULTS_ASK_AGAIN;
            }
        }
        break;
    case STACHE_RESULTS_ASK_AGAIN:
        switch (dialog_update(game->window))
        {
        case DIALOG_YES:
            dialog_close(game->window, 0);
            HOST_WALKS_TO(game, HOST_OUT_X, 30);
            game->step = STACHE_RESULTS_HOST_LEAVES;
            break;
        case DIALOG_NO:
        case DIALOG_CANCEL:
            sprite_set_anim(game->host->sprite, STACHE_ANIM_HOST_TALKS, 0, NULL, 0);
            dialog_close(game->window, 0);
            dialog_say(game->window, LANG_TEXT(TEXT_STACHE_GOODBYE), game->host->sprite->x - 8,
                       game->host->sprite->y - 0x10, 0);
            game->step = STACHE_RESULTS_LAST_TEXT;
            break;
        }
        break;
    case STACHE_RESULTS_LAST_TEXT:
        if (dialog_update(game->window) == 0)
        {
            dialog_close(game->window, 0);
            MINIGAME_FADE(&game->timer, FADE_TO_BLACK, gHeapTagStacheFade);
            game->stage = STACHE_STAGE_FADE_OUT;
        }
        break;
    case STACHE_RESULTS_HOST_LEAVES:
        if (mini_obj_is_done(game->host))
            game->step = STACHE_RESULTS_DOOR_CLOSES;
        break;
    case STACHE_RESULTS_DOOR_CLOSES:
        game->rightMouth->upperGap -= 0x100;
        if (game->rightMouth->upperGap <= 0)
        {
            game->rightMouth->upperGap = 0;
            game->step = STACHE_INTRO_SETUP;
            game->stage = STACHE_STAGE_INTRO;
        }
        break;
    }
    stache_mouth_place(game->leftMouth);
    stache_mouth_place(game->rightMouth);
    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

/* The pause: the panel slides in, START sends it away again, then the game goes on with nextStage. */
void stache_game_paused(struct StacheGame *game)
{
    switch (game->pauseStep)
    {
    case STACHE_PAUSE_START:
        scroller_scroll_to(game->pausePanel, 0, 0, 20, 0);
        game->pauseStep++;
        break;
    case STACHE_PAUSE_PANEL_COMES:
        if (scroller_is_idle(game->pausePanel))
            game->pauseStep++;
        break;
    case STACHE_PAUSE_WAIT:
        if (gSys.keys[0].pressed & START_BUTTON)
        {
            play_sound(SE_STACHE_PAUSE, -1);
            scroller_scroll_to(game->pausePanel, 0, -SCREEN_HEIGHT_FIXED, 20, 0);
            game->pauseStep++;
        }
        break;
    case STACHE_PAUSE_PANEL_LEAVES:
        if (scroller_is_idle(game->pausePanel))
            game->stage = game->nextStage;
        break;
    }
    scroller_step(game->pausePanel);
}

/* Draws the sprites of the frame: sorts them, then writes them to the OAM buffer. */
void stache_draw_task_step(void)
{
    sprites_draw();
    WRITE_OAM_NODES(gSys.oamCur);
}

void stache_game_destroy(struct StacheGame *game, u32 flags)
{
    game->task.vtable = gClassStacheGame;
    if (game->clock != NULL)
        heap_delete(game->clock);
    if (game->scores != NULL)
        heap_delete(game->scores);
    if (game->drawTask != NULL)
        task_delete(&game->drawTask->task);
    if (game->pausePanel != NULL)
        scroller_destroy(game->pausePanel, 3);
    if (game->window != NULL)
        dialog_destroy(game->window, 3);
    if (game->objs != NULL)
        MINI_OBJ_DELETE(game->objs);
    minigame_free_sprites();
    task_resume(game->task.parent);
    timer_destroy(&game->timer, 2);
    task_remove(&game->task, flags);
}

void stache_star_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassStacheStar;
    mini_obj_destroy(obj, flags);
}

/* Makes a star of the given kind at a random place above the screen, with a random speed to the side. */
struct StacheStar *stache_star_init(struct StacheStar *star, u32 kind)
{
    mini_obj_init(&star->base, STACHE_OBJ_STAR);
    star->base.vtable = gClassStacheStar;
    star->kind = kind;
    star->state = STAR_FALLING;
    mini_obj_create_sprite(&star->base, 4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_STAR + kind, 2);
    star->radius = PIXELS(gStacheStarRadii[star->kind]);
    star->base.pos.x = PIXELS(rand_scaled(0x58, 0x98));
    star->base.pos.y = -PIXELS(8);
    star->base.pos.z = 0;
    star->speedX = rand_scaled(-0x100, 0x100);
    star->speedY = 0;
    return star;
}

bool stache_mouth_is_closed(struct StacheMouth *mouth)
{
    if (mouth->state == MOUTH_CLOSED)
        return true;
    return false;
}

bool stache_mouth_is_open(struct StacheMouth *mouth)
{
    if (mouth->state == MOUTH_OPEN)
        return true;
    return false;
}

void stache_mouth_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassStacheMouth;
    mini_obj_destroy(obj, flags);
}

void stache_bar_stop_sound(struct StacheBar *bar)
{
    bar_stop_sound(bar);
}

void stache_bar_start_sound(struct StacheBar *bar)
{
    if (bar->soundOn == 0)
    {
        bar->soundOn = 1;
        play_sound(SE_STACHE_THRUST, -1);
    }
}

void stache_bar_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassStacheBar;
    mini_obj_destroy(obj, flags);
}

/* Puts the sprite of a bar end 32 px below the end. */
void stache_bar_end_place(struct StacheBarEnd *end)
{
    end->base.pos.x = end->x;
    end->base.pos.y = end->y + CELLS(2);
}

/* Moves a bar end by its speed; at BAR_TOP and BAR_BOTTOM it bounces off at half the speed. */
void stache_bar_end_move(struct StacheBarEnd *end)
{
    s32 pos = end->y;
    s32 vel = end->speed;

    pos += vel;
    end->y = pos;
    if (pos <= BAR_TOP - 1)
    {
        end->y = BAR_TOP;
        end->speed = -vel / 2;
    }
    if (end->y > BAR_BOTTOM)
    {
        end->y = BAR_BOTTOM;
        end->speed = -end->speed / 2;
    }
}

void stache_bar_end_rise(struct StacheBarEnd *end)
{
    bar_end_rise(end);
}

void stache_bar_end_fall(struct StacheBarEnd *end)
{
    bar_end_fall(end);
}

void stache_bar_end_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassStacheBarEnd;
    mini_obj_destroy(obj, flags);
}

/* Makes a bar end at x. */
struct StacheBarEnd *stache_bar_end_init(struct StacheBarEnd *end, u32 anim, u32 x)
{
    mini_obj_init(&end->base, STACHE_OBJ_BAR_END);
    end->base.vtable = gClassStacheBarEnd;
    mini_obj_create_sprite(&end->base, 4, SPRITE_STACHE_GAME, 0, anim, 2);
    end->speed = 0;
    end->unused = 0;
    end->x = x;
    end->y = BAR_BOTTOM;
    return end;
}

void stache_scores_reset(struct StacheScores *scores)
{
    scores_reset(scores);
}

void stache_scores_add(struct StacheScores *scores, s32 points)
{
    scores_add(scores, points);
}

/* Destroys the scores; their digits belong to the object list. */
void stache_scores_destroy(void *obj, u32 flags)
{
    if (flags & 1)
        heap_delete(obj);
}

bool stache_clock_is_done(struct StacheClock *clock)
{
    if (clock->value == 0 && mini_obj_is_done(clock->digits[0]) && mini_obj_is_done(clock->digits[1]))
        return true;
    return false;
}

void stache_clock_wind_up(struct StacheClock *clock)
{
    clock_wind_up(clock);
}

/* Destroys the clock; its digits belong to the object list. */
void stache_clock_destroy(void *p, u32 flags)
{
    if (flags & 1)
        heap_delete(p);
}

struct StacheClock *stache_clock_init(struct StacheClock *clock, struct MiniObjList *list)
{
    return clock_init(clock, list);
}

void stache_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags)
{
    drawTask->task.vtable = gClassStacheDrawTask;
    task_remove(&drawTask->task, flags);
}

struct MiniDrawTask *stache_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    return draw_task_init(drawTask, prio, tag);
}
