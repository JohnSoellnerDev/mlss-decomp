/* Stack minigame: stacking parts, spread and chase states, and the stage object with its
 * counter. */

#include "global.h"
#include "struct/lang_text.h"
#include "struct/obj_list.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "minigame/stack_game.h"
#include "minigame/bg_map.h"
#include "actor/tween_groups.h"
#include "system/agb_main.h"
#include "struct/stack_arg.h"
#include "math/vec3_lerp.h"
#include "minigame/jump_rope.h"
#include "scene/obj_blocks.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "scene/scene_setup.h"
#include "scene/sprite_nodes.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/dialog_window.h"
#include "struct/mini_obj.h"
#include "struct/task.h"
#include "struct/sprite.h"

/* What is said in the game: offsets for LANG_TEXT */
#define TEXT_STACHE_WELCOME 0x11C824 /* "our most popular machine" */
#define TEXT_STACHE_PRESS_START 0x11C838 /* "to view the rules" */
#define TEXT_STACHE_CONGRATULATIONS 0x11C860
#define TEXT_STACHE_GOODBYE 0x11C874
#define TEXT_STACHE_ASK_AGAIN 0x11C9A0
#define TEXT_STACHE_HIGH_SCORE 0x11C9B4

extern const u8 gHeapTagStacheScoreDigit[];

/* A two-digit counter of digit sprites (stache_clock_step): the value counts down one a
 * second, and each digit sprite rolls down to its new digit. */
struct StacheClock
{
    struct MiniObj *digits[2]; /* tens and ones digit sprites */
    s32 shown[2];  /* digit each sprite shows */
    s32 prev[2];   /* digit it showed before */
    s32 value;
    s32 frames;    /* frames into the current second */
};

/* Counts the clock down when tick is set (a second every 60 frames), then shows the seconds: with snap
   both digits at once, otherwise each digit that differs rolls down to the next one. */
void stache_clock_step(struct StacheClock *obj, u8 snap, u8 tick)
{
    s32 digit[2];
    s32 i;
    s32 rest;
    s32 (*divide)(s32, s32);

    if (tick != 0)
    {
        if (++obj->frames > 59)
        {
            obj->frames = 0;
            if (--obj->value < 0)
                obj->value = 0;
        }
    }
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    rest = MOD(obj->value, 100);
    digit[0] = divide(rest, 10);
    digit[1] = MOD(obj->value, 10);

    if (snap != 0)
    {
        for (i = 0; i < 2; i++)
        {
            obj->prev[i] = digit[i];
            obj->shown[i] = digit[i];
            sprite_set_anim(obj->digits[i]->sprite, digit[i] + 0x1B, 0, NULL, 0);
            mini_obj_set_pos(obj->digits[i], obj->digits[i]->pos.x, 0x3000, 0);
        }
    }
    else
    {
        for (i = 0; i < 2; i++)
        {
            if (mini_obj_is_done(obj->digits[i]))
            {
                if (obj->shown[i] != digit[i])
                {
                    obj->prev[i] = obj->shown[i];
                    if (--obj->shown[i] < 0)
                        obj->shown[i] = 9;
                    sprite_set_anim(obj->digits[i]->sprite, obj->shown[i] + 0x1B, 0, NULL, 0);
                    mini_obj_set_pos(obj->digits[i], obj->digits[i]->pos.x, 0x2000, 0);
                    mini_obj_move_to(obj->digits[i], obj->digits[i]->pos.x, 0x3000, 0, 6, (u8)1);
                }
            }
            else
                mini_obj_run_script(obj->digits[i]);
        }
    }
}

/* One three-digit number of a StacheScores */
struct StacheScore
{
    s32 value;
    s32 shown[3]; /* digit each sprite shows */
    s32 prev[3];  /* digit it showed before */
};

/* Two three-digit numbers of digit sprites (stache_scores_init, stache_scores_step): each digit
 * sprite rolls up to its new digit. */
struct StacheScores
{
    struct MiniObj *digits[2][3]; /* hundreds, tens and ones digit sprites of each number */
    struct StacheScore counters[2]; /* SCORE_* */
    u32 newBest;
};

/* StacheScores.counters */
#define SCORE_NOW 0
#define SCORE_BEST 1
#define SCORE_MAX 999

/* Makes the score panel: three digits for the score (at 0) and three for the best score, all added to the
   list. */
struct StacheScores *stache_scores_init(struct StacheScores *obj, struct MiniObjList *list, u32 best)
{
    s32 i;
    struct MiniObj **row;

    for (i = 0; i < 3; i++)
    {
        STORE_NEW(obj->digits[0][i],
                  mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheScoreDigit, 0), 8));
        mini_obj_list_append(list, obj->digits[0][i]);
        mini_obj_create_sprite(obj->digits[0][i], 4, 0x5007, 0, 0x11, 3);
        row = obj->digits[1];
        STORE_NEW(row[i], mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheScoreDigit, 0), 8));
        mini_obj_list_append(list, row[i]);
        mini_obj_create_sprite(row[i], 4, 0x5007, 0, 0x11, 3);
        obj->digits[0][i]->pos.x = (i << 12) + 0x4000;
        obj->digits[0][i]->pos.y = 0x1800;
        obj->digits[1][i]->pos.x = (i << 12) + 0x9000;
        obj->digits[1][i]->pos.y = 0x1800;
    }
    obj->counters[SCORE_BEST].value = best;
    stache_scores_reset(obj);
    stache_scores_step(obj, 1);
    return obj;
}

/* Shows the score and the best score: with flag set all digits at once, otherwise each digit that differs
   rolls up to the next one. */
void stache_scores_step(struct StacheScores *obj, u8 flag)
{
    s32 digitsA[3];
    s32 digitsB[3];
    s32 i;

    digitsA[0] = DIV(MOD(obj->counters[0].value, 1000), 100);
    digitsA[1] = DIV(MOD(obj->counters[0].value, 100), 10);
    digitsA[2] = MOD(obj->counters[0].value, 10);
    digitsB[0] = DIV(MOD(obj->counters[1].value, 1000), 100);
    digitsB[1] = DIV(MOD(obj->counters[1].value, 100), 10);
    digitsB[2] = MOD(obj->counters[1].value, 10);

    if (flag != 0)
    {
        for (i = 0; i < 3; i++)
        {
            obj->counters[0].shown[i] = obj->counters[0].prev[i] = digitsA[i];
            sprite_set_anim(obj->digits[0][i]->sprite, digitsA[i] + 0x11, 0, NULL, 0);
            mini_obj_set_pos(obj->digits[0][i], obj->digits[0][i]->pos.x, 0x1800, 0);
            obj->counters[1].shown[i] = obj->counters[1].prev[i] = digitsB[i];
            sprite_set_anim(obj->digits[1][i]->sprite, digitsB[i] + 0x11, 0, NULL, 0);
            mini_obj_set_pos(obj->digits[1][i], obj->digits[1][i]->pos.x, 0x1800, 0);
        }
    }
    else
    {
        for (i = 0; i < 3; i++)
        {
            if (mini_obj_is_done(obj->digits[0][i]))
            {
                if (obj->counters[0].shown[i] != digitsA[i])
                {
                    obj->counters[0].prev[i] = obj->counters[0].shown[i];
                    if (++obj->counters[0].shown[i] > 9)
                        obj->counters[0].shown[i] = 0;
                    sprite_set_anim(obj->digits[0][i]->sprite, obj->counters[0].shown[i] + 0x11, 0, NULL, 0);
                    mini_obj_set_pos(obj->digits[0][i], obj->digits[0][i]->pos.x, 0x800, 0);
                    mini_obj_move_to(obj->digits[0][i], obj->digits[0][i]->pos.x, 0x1800, 0, 6, (u8)1);
                }
            }
            else
                mini_obj_run_script(obj->digits[0][i]);
            if (mini_obj_is_done(obj->digits[1][i]))
            {
                if (obj->counters[1].shown[i] != digitsB[i])
                {
                    obj->counters[1].prev[i] = obj->counters[1].shown[i];
                    if (++obj->counters[1].shown[i] > 9)
                        obj->counters[1].shown[i] = 0;
                    sprite_set_anim(obj->digits[1][i]->sprite, obj->counters[1].shown[i] + 0x11, 0, NULL, 0);
                    mini_obj_set_pos(obj->digits[1][i], obj->digits[1][i]->pos.x, 0x800, 0);
                    mini_obj_move_to(obj->digits[1][i], obj->digits[1][i]->pos.x, 0x1800, 0, 6, (u8)1);
                }
            }
            else
                mini_obj_run_script(obj->digits[1][i]);
        }
    }
}

extern const struct MiniObjClass gClassStacheMouth[];
extern const u8 gHeapTagStacheUpperLip[];
extern const u8 gHeapTagStacheLowerLip[];
extern const u8 gHeapTagStacheEyes[];
extern const u8 gHeapTagStacheFade[];

/* The two ends of the bar: A and B thrust one of them up each, it drops again on its own. */
struct StacheBarEnd
{
    struct MiniObj base;
    s32 unk6C;
    s32 speed; /* added to the height each frame */
    s32 x;
    s32 y; /* bounces (at half the speed) between BAR_TOP and BAR_BOTTOM */
};

#define BAR_TOP 0x5800
#define BAR_BOTTOM 0x7800

/* The bar the balls bounce off (stache_star_step), from (x1, y1) to (x2, y2) */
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

#define MOUTH_FULL_GAP 0x1800

/* A mouth on the left or right border that moves up and down and catches balls while it is open */
struct StacheMouth
{
    struct MiniObj base;
    struct MiniObj *upper;
    struct MiniObj *lower;
    struct MiniObj *side;
    s32 state;    /* enum StacheMouthState */
    s32 unk7C;
    s32 ySpeed;   /* turns round at 0x4000 and 0x8000 */
    s32 upperGap; /* how far the upper part sits above y */
    s32 lowerGap; /* how far the lower part sits below y */
    s32 wobble;   /* phase of the side part's wobble, 0: still */
};

/* StacheStar.kind: what it is worth is in gStacheStarPoints */
#define STAR_STOPS_CLOCK 2

/* StacheStar.state */
enum StacheStarState
{
    STAR_FALLING,
    STAR_IN_LEFT,
    STAR_IN_RIGHT
};

/* A ball that falls into the screen from above (MiniObj kind 6), bounces off the bar and the walls
 * and drops into a catcher */
struct StacheStar
{
    struct MiniObj base;
    s32 speedX;
    s32 speedY;
    s32 kind;
    s32 state; /* enum StacheStarState */
    s32 radius;
};

/* MiniObj.kind of the objects of this game that are stepped each frame */
enum StacheObjKind
{
    STACHE_OBJ_BAR = 0,
    STACHE_OBJ_BAR_END = 1,
    STACHE_OBJ_MOUTH = 2,
    STACHE_OBJ_STAR = 6
};

/* The minigame: the player tilts and lifts the bar to bounce the falling balls into the catchers
 * at both borders until the time is up. */
struct StacheGame
{
    struct Task task;
    struct MiniObjList *objs;
    struct MiniDrawTask *drawTask;
    u8 filler24[0x28 - 0x24];
    struct DialogWindow *window;
    struct StacheBar *bar;
    struct StacheMouth *leftCatcher;
    struct StacheMouth *rightCatcher;
    struct StacheScores *scores;
    struct StacheClock *timeLeft;
    struct Scroller *pausePanel;
    struct MiniObj *host;       /* comes in to say the texts */
    struct MiniObj *bonusLabel; /* shows while the countdown stands still */
    struct Timer timer;         /* of the fades */
    s32 bestScore;              /* since the minigame was entered */
    s32 stage;                  /* enum StacheGameStage */
    s32 nextStage;              /* after the pause */
    s32 step;                   /* within the stage */
    s32 rightIsOpen;            /* the catcher that is open: 0 left, 1 right */
    s32 bonusTime;              /* frames the countdown still stands still */
    u16 pauseStep;
    u16 spawnTime;              /* a ball every fourth frame */
    u16 spawnCount;             /* 0..15: which kind the next ball is */
    u16 flags;                  /* STACK_GAME_* */
};

/* StacheGame.flags */
#define STACHE_GAME_INTRO_DONE 1

/* StacheGame.stage */
enum StacheGameStage
{
    STACHE_STAGE_INIT,     /* reload palettes, start the music */
    STACHE_STAGE_FADE_IN,  /* wait for the timer */
    STACHE_STAGE_INTRO,    /* stache_game_intro: the catchers move into place, instructions text */
    STACHE_STAGE_PLAY,     /* stache_game_play: balls fall until the time runs out */
    STACHE_STAGE_RESULTS,  /* stache_game_results: count the last balls, show the score */
    STACHE_STAGE_PAUSE,    /* stache_game_paused: pause panel, Start returns to nextStage */
    STACHE_STAGE_FADE_OUT, /* wait for the timer */
    STACHE_STAGE_EXIT,     /* clear the screen, stop the music, destroy the object */
};

/* the minigame's music track, played on song slot 0 */
#define SONG_STACHE_GAME 5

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
        play_sound(0x97, -1);
    }
}

/* stache_bar_stop_sound, inline */
static inline void bar_stop_sound(struct StacheBar *bar)
{
    if (bar->soundOn != 0)
    {
        bar->soundOn = 0;
        sound_stop_song(0x97);
    }
}

/* stache_mouth_is_closed, inline */
static inline u32 mouth_is_closed(struct StacheMouth *catcher)
{
    if (catcher->state == MOUTH_CLOSED)
    {
        return 1;
    }
    return 0;
}

extern const struct MiniObjClass gClassStacheStar[];
extern const s8 gStacheStarRadii[];

/* stache_star_init, inline */
static inline struct StacheStar *star_init(struct StacheStar *ball, u32 kind)
{
    mini_obj_init(&ball->base, 6);
    ball->base.vtable = gClassStacheStar;
    ball->kind = kind;
    ball->state = STAR_FALLING;
    mini_obj_create_sprite(&ball->base, 4, 0x5007, 0, kind + 5, 2);
    ball->radius = (s32)gStacheStarRadii[ball->kind] << 8;
    ball->base.pos.x = rand_scaled(0x58, 0x98) << 8;
    ball->base.pos.y = 0xFFFFF800;
    ball->base.pos.z = 0;
    ball->speedX = rand_scaled(0xFFFFFF00, 0x100);
    ball->speedY = 0;
    return ball;
}

/* stache_clock_is_done, inline */
static inline u32 clock_is_done(struct StacheClock *countdown)
{
    if (countdown->value == 0 && (u8)mini_obj_is_done(countdown->digits[0]) &&
        (u8)mini_obj_is_done(countdown->digits[1]))
        return 1;
    return 0;
}

extern const struct MiniObjClass gClassStacheBar[];
extern const struct MiniObjClass gClassStacheBarEnd[];
extern const u8 gHeapTagStacheLeftEnd[];
extern const u8 gHeapTagStacheRightEnd[];

/* stache_bar_end_init, inline */
static inline struct StacheBarEnd *bar_end_init(struct StacheBarEnd *end, u32 frame, s32 x)
{
    mini_obj_init(&end->base, 1);
    end->base.vtable = gClassStacheBarEnd;
    mini_obj_create_sprite(&end->base, 4, 0x5007, 0, frame, 2);
    end->speed = 0;
    end->unk6C = 0;
    end->x = x;
    end->y = BAR_BOTTOM;
    return end;
}

/* Makes the bar and its two ends and adds the ends to the list. */
struct StacheBar *stache_bar_init(struct StacheBar *bar, struct MiniObjList *list)
{
    mini_obj_init(&bar->base, 0);
    bar->base.vtable = gClassStacheBar;
    bar->left = bar_end_init(heap_new(sizeof(struct StacheBarEnd), 0, gHeapTagStacheLeftEnd, 0), 1, 0x5000);
    mini_obj_list_append(list, &bar->left->base);
    bar->right = bar_end_init(heap_new(sizeof(struct StacheBarEnd), 0, gHeapTagStacheRightEnd, 0), 0, 0xA000);
    mini_obj_list_append(list, &bar->right->base);
    mini_obj_create_sprite(&bar->base, 4, 0x5007, 0, 2, 2);
    bar->y1 = 0;
    bar->x1 = 0;
    bar->y2 = 0;
    bar->x2 = 0;
    bar->soundOn = 0;
    stache_bar_place(bar);
    return bar;
}

/* One frame of the bar: B thrusts the left end up and A the right one, an end that is let go drops again.
   The thrust sound plays while either is held. */
void stache_bar_step(struct StacheBar *bar)
{
    struct StacheBarEnd *end;
    s32 speed;

    if (gSys.keys[0].held & B_BUTTON)
    {
        end = bar->left;
        speed = end->speed + 0x20;
        end->speed = speed;
        if (speed > 0x100)
            end->speed = 0x100;
        stache_bar_end_move(end);
    }
    else
    {
        end = bar->left;
        speed = end->speed - 0x20;
        end->speed = speed;
        if (speed < -0x200)
            end->speed = -0x200;
        stache_bar_end_move(end);
    }

    if (gSys.keys[0].held & A_BUTTON)
    {
        end = bar->right;
        speed = end->speed + 0x20;
        end->speed = speed;
        if (speed > 0x100)
            end->speed = 0x100;
        stache_bar_end_move(end);
    }
    else
    {
        end = bar->right;
        speed = end->speed - 0x20;
        end->speed = speed;
        if (speed < -0x200)
            end->speed = -0x200;
        stache_bar_end_move(end);
    }

    if (gSys.keys[0].held & (A_BUTTON | B_BUTTON))
        stache_bar_start_sound(bar);
    else
        stache_bar_stop_sound(bar);
    stache_bar_place(bar);
}

/* Lays the bar through its two ends: the middle between them, the angle for the sprite, and the line the
   balls bounce off, 64 px to either side of the middle. */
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
    bar->left->base.pos.y = bar->left->y + 0x2000;
    bar->right->base.pos.x = bar->right->x;
    bar->right->base.pos.y = bar->right->y + 0x2000;
}

/* Makes a catcher at (x, y) from three parts of sprite 0x5007. The right one (x > 120 px) is mirrored. It
   starts closed and moves by yStep a frame. */
struct StacheMouth *stache_mouth_init(struct StacheMouth *catcher, struct MiniObjList *list, s32 x, s32 y,
                                      s32 yStep)
{
    struct Sprite *upperSprite;

    mini_obj_init(&catcher->base, 2);
    catcher->base.vtable = gClassStacheMouth;
    catcher->upper = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheUpperLip, 0), 3);
    mini_obj_list_append(list, catcher->upper);
    mini_obj_create_sprite(catcher->upper, 4, 0x5007, 0, 3, 2);
    catcher->lower = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheLowerLip, 0), 4);
    mini_obj_list_append(list, catcher->lower);
    mini_obj_create_sprite(catcher->lower, 4, 0x5007, 0, 4, 2);
    catcher->side = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheEyes, 0), 5);
    mini_obj_list_append(list, catcher->side);
    if (x > 0x7800)
    {
        upperSprite = catcher->upper->sprite;
        catcher->lower->sprite->oam.bits.flipX = 1;
        upperSprite->oam.bits.flipX = 1;
        mini_obj_create_sprite(catcher->side, 4, 0x5007, 0, 0xC, 2);
    }
    else
    {
        mini_obj_create_sprite(catcher->side, 4, 0x5007, 0, 9, 2);
    }
    catcher->base.pos.x = x;
    catcher->base.pos.y = y;
    catcher->unk7C = 0;
    catcher->ySpeed = yStep;
    catcher->upperGap = 0;
    catcher->lowerGap = 0;
    catcher->state = MOUTH_CLOSED;
    catcher->wobble = 0;
    stache_mouth_place(catcher);
    return catcher;
}

/* One frame of a catcher: it moves up and down between 0x4000 and 0x8000, and its mouth opens or closes by
   one pixel a frame. */
void stache_mouth_step(struct StacheMouth *catcher)
{
    s32 *ySpeed = &catcher->ySpeed;
    s32 gap;

    catcher->base.pos.y += *ySpeed;
    if (catcher->base.pos.y < 0x4000)
    {
        catcher->base.pos.y = 0x4000;
        *ySpeed = -*ySpeed;
    }
    else if (catcher->base.pos.y > 0x8000)
    {
        catcher->base.pos.y = 0x8000;
        *ySpeed = -*ySpeed;
    }

    switch (catcher->state)
    {
    case MOUTH_CLOSED:
        break;
    case MOUTH_OPENING:
        gap = catcher->upperGap + 0x100;
        catcher->upperGap = gap;
        catcher->lowerGap = gap;
        if (catcher->upperGap <= MOUTH_FULL_GAP)
            break;
        catcher->lowerGap = MOUTH_FULL_GAP;
        catcher->upperGap = MOUTH_FULL_GAP;
        catcher->state = MOUTH_OPEN;
        break;
    case MOUTH_CLOSING:
        gap = catcher->upperGap - 0x100;
        catcher->upperGap = gap;
        catcher->lowerGap = gap;
        if (catcher->upperGap >= 0)
            break;
        catcher->lowerGap = 0;
        catcher->upperGap = 0;
        catcher->state = MOUTH_CLOSED;
        break;
    }
    stache_mouth_place(catcher);
}

/* Places the parts of a catcher. The side part sits 40 px behind it, on the side of the border, and moves
   by half a sine wave while it wobbles. */
void stache_mouth_place(struct StacheMouth *catcher)
{
    s32 phase;
    s32 offset;
    s32 sideX;
    struct MiniObj *side;

    catcher->upper->pos.x = catcher->base.pos.x;
    catcher->upper->pos.y = catcher->base.pos.y - catcher->upperGap;
    catcher->lower->pos.x = catcher->base.pos.x;
    catcher->lower->pos.y = catcher->base.pos.y + catcher->lowerGap;

    phase = catcher->wobble;
    if (phase != 0)
    {
        phase += 3;
        catcher->wobble = phase;
        if (phase > 0x80)
            catcher->wobble = 0;
    }

    if (catcher->upper->sprite->oam.bits.flipX)
    {
        offset = gSineTable[(u8)catcher->wobble];
        side = catcher->side;
        if (offset < 0)
            offset += 0x3F;
        offset >>= 6; /* offset / 64 */
        offset <<= 5;
        offset += -0x2800;
        sideX = catcher->base.pos.x - offset;
    }
    else
    {
        offset = gSineTable[(u8)catcher->wobble];
        side = catcher->side;
        if (offset < 0)
            offset += 0x3F;
        offset >>= 6; /* offset / 64 */
        offset <<= 5;
        offset += -0x2800;
        sideX = catcher->base.pos.x + offset;
    }
    side->pos.x = sideX;
    side->pos.y = catcher->base.pos.y;
}

/* One frame of a ball: it falls, bounces off the bar and the walls, and flies into a catcher's open mouth.
   Returns its points once it is through (negative: a penalty), else 0. A ball that has left the screen is
   deleted. */
s32 stache_star_step(struct StacheStar *ball, struct MiniObjList *list, struct StacheBar *bar,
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

    nx = ball->base.pos.x + ball->speedX;
    ny = ball->base.pos.y + ball->speedY;
    switch (ball->state)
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
        if (dist < ball->radius)
        {
            px = nx - bar->x1;
            py = ny - bar->y1;
            dot = DIV(dx * px + dy * py, lenSq >> 8);
            px = ((dx * dot) >> 8) - px;
            py = ((dy * dot) >> 8) - py;
            ball->base.pos.x = nx + px - px * ball->radius / dist;
            ball->base.pos.y = ny + py - py * ball->radius / dist;
            dot = DIV((dx * ball->speedX + dy * ball->speedY) << 4, lenSq >> 8);
            ball->speedX += ((((dx * dot) >> 12) - ball->speedX) * 3) >> 1;
            ball->speedY += ((((dy * dot) >> 12) - ball->speedY) * 3) >> 1;
        }
        else
        {
            if (nx - ball->radius < 0x2000)
            {
                if (ny - ball->radius > left->upper->pos.y && ny + ball->radius < left->lower->pos.y &&
                    ball->speedX < -0x100)
                {
                    ball->state = STAR_IN_LEFT;
                    ball->speedX = (ball->speedX * 3) >> 1;
                }
                else
                    ball->speedX = (-ball->speedX * 3) >> 2;
            }
            else if (nx + ball->radius > 0xD000)
            {
                if (ny - ball->radius > right->upper->pos.y && ny + ball->radius < right->lower->pos.y &&
                    ball->speedX > 0x100)
                {
                    ball->state = STAR_IN_RIGHT;
                    ball->speedX = (ball->speedX * 3) >> 1;
                }
                else
                    ball->speedX = (-ball->speedX * 3) >> 2;
            }
            ball->base.pos.x = nx;
            ball->base.pos.y = ny;
        }
        if (ball->speedX < 0)
            ball->speedX++;
        else if (ball->speedX > 0)
            ball->speedX--;
        break;
    case STAR_IN_LEFT:
        if (ball->radius + ny > left->lower->pos.y)
        {
            ball->speedY = -ball->speedY >> 1;
            ny = ball->base.pos.y + ball->speedY;
        }
        ball->base.pos.x = nx;
        ball->base.pos.y = ny;
        break;
    case STAR_IN_RIGHT:
        if (ball->radius + ny > right->lower->pos.y)
        {
            ball->speedY = -ball->speedY >> 1;
            ny = ball->base.pos.y + ball->speedY;
        }
        ball->base.pos.x = nx;
        ball->base.pos.y = ny;
        break;
    }
    ball->speedY += 0x40;
    if (ball->speedX < -0x400)
        ball->speedX = -0x400;
    if (ball->speedX > 0x400)
        ball->speedX = 0x400;
    if (ball->speedY < -0x400)
        ball->speedY = -0x400;
    if (ball->speedY > 0x400)
        ball->speedY = 0x400;
    switch (ball->state)
    {
    case STAR_FALLING:
    {
        s32 y = ball->base.pos.y;

        r = ball->radius;
        if (y - r > 0xA000)
        {
            mini_obj_list_unlink(list, &ball->base);
            if (ball != NULL)
                MINI_OBJ_DELETE(&ball->base);
        }
        break;
    }
    case STAR_IN_LEFT:
    case STAR_IN_RIGHT:
        /* off the bottom, or off the left or right edge (dot holds x here) */
        if (ball->base.pos.y - ball->radius > 0xA000 || (dot = ball->base.pos.x) + (r = ball->radius) < 0 ||
            (r = dot - r) > 0xF000)
        {
            kind = ball->kind;
            mini_obj_list_unlink(list, &ball->base);
            if (ball != NULL)
                MINI_OBJ_DELETE(&ball->base);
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

struct StacheGame *stache_game_init(struct StacheGame *game, u8 prio, const u8 *tag)
{
    s32 best;
    u16 slots;
    s32 i;
    struct MiniObjList *list;
    struct StacheClock *countdown;
    struct MiniObj *child;
    struct MiniDrawTask *drawTask;
    u16 *reg;
    u16 winPrio;
    task_insert(&game->task, prio, tag);
    game->task.vtable = gClassStacheGame;
    timer_init_default(&game->timer);
    game->flags = 0;
    timer_set(&game->timer, 0x20);
    fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagStacheFade, 0), 8, gHeapTagStacheFade,
                     FADE_FROM_BLACK, 0x20);
    game->bestScore = 200;
    game_flag_set(0x1ED, 0);
    write_var(0x1CDD, 0);
    best = read_var(0x1CE3);
    if (best < 200)
    {
        best = 200;
    }
    game->objs = mini_obj_list_init(heap_new(sizeof(struct MiniObjList), 0, gHeapTagStacheObjs, 0));
    game->window =
        dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagStacheWindow, 0), 1, 2, 0x17, 0xD);
    winPrio = 0x70;
    game->window->soundId = winPrio;
    game->pausePanel = scroller_init(heap_new(sizeof(struct Scroller), 0, gHeapTagStacheScroller, 0), 8);
    scroller_set_pos(game->pausePanel, 0, -0xA000);
    scroller_step(game->pausePanel);
    reg = (u16 *)(&REG_BUF_BG2CNT);
    *reg = 0xD02;
    reg++;
    *reg = 0x8E00;
    reg -= 7;
    *reg = 0x1E40;
    reg += 12;
    *((vu16 *)reg) = (REG_BUF_BG2VOFS = 0);
    vram_load_packed(gStacheTiles, (void *)0x06000000);
    vram_load_packed(gStacheMap, STACHE_MAP);
    CpuFastFill(0, (void *)0x06007800, 0x800);
    if (gSys.gbPlayer == 1)
    {
        vram_load_packed(gStachePalettesBright, reg = BG_PALETTE(0));
    }
    else
    {
        vram_load_packed(gStachePalettes, reg = BG_PALETTE(0));
    }
    copy_map_tiles_4x2(STACHE_MAP, gStacheLabelPlaces[sys_lang()][0], gStacheLabelPlaces[sys_lang()][1], 13,
                       3);
    copy_map_tiles_4x2(STACHE_MAP, gStacheLabelPlaces[sys_lang()][2], gStacheLabelPlaces[sys_lang()][3], 18,
                       0);
    copy_map_tiles_4x2(STACHE_MAP, gStacheLabelPlaces[sys_lang()][4], gStacheLabelPlaces[sys_lang()][5], 8,
                       0);
    sprite_load_tiles(4, 0x5007, -1, 1);
    sprite_load_tile_map(4, 0x5007, -1, 1);
    obj_palettes_load(4, 0x5007, 0, 0, 0, &slots, -1);
    drawTask = heap_new(sizeof(struct MiniDrawTask), 0, gHeapTagStacheDrawTask, 0);
    task_insert(&drawTask->task, 8, gHeapTagStacheDrawTask);
    drawTask->task.vtable = gClassStacheDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    game->drawTask = drawTask;
    drawTask->task.parent = &game->task;
    game->nextStage = 0;
    game->stage = 0;
    game->step = 0;
    game->rightIsOpen = 0;
    mini_obj_list_append(
        game->objs, &(game->bar = stache_bar_init(heap_new(sizeof(struct StacheBar), 0, gHeapTagStacheBar, 0),
                                                  game->objs))
                         ->base);
    mini_obj_list_append(game->objs,
                         &(game->leftCatcher = stache_mouth_init(
                               heap_new(sizeof(struct StacheMouth), 0, gHeapTagStacheLeftMouth, 0),
                               game->objs, 0, 0x8000, 0x80))
                              ->base);
    mini_obj_list_append(game->objs,
                         &(game->rightCatcher = stache_mouth_init(
                               heap_new(sizeof(struct StacheMouth), 0, gHeapTagStacheRightMouth, 0),
                               game->objs, 0xF000, 0x8000, -0x80))
                              ->base);
    game->scores = stache_scores_init(heap_new(sizeof(struct StacheScores), 0, gHeapTagStacheScroller, 0),
                                      game->objs, best);
    countdown = heap_new(sizeof(struct StacheClock), 0, gHeapTagStacheClock, 0);
    list = game->objs;
    for (i = 0; i < 2; i++)
    {
        countdown->digits[i] = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheDigit, 0), 9);
        mini_obj_list_append(list, countdown->digits[i]);
        mini_obj_create_sprite(countdown->digits[i], 4, 0x5007, 0, 0x1B, 3);
        child = countdown->digits[i];
        child->pos.x = 0x7000 + (i * 0x1000);
        child->pos.y = 0x3000;
    }

    stache_clock_wind_up(countdown);
    stache_clock_step(countdown, 1, 0);
    game->timeLeft = countdown;
    mini_obj_list_append(game->objs, game->host = mini_obj_init(
                                         heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheHost, 0), 7));
    mini_obj_create_sprite(game->host, 4, 0x5007, 0, 0xA, 2);
    game->host->pos.x = 0x12000;
    game->host->pos.y = 0x7000;
    mini_obj_list_append(game->objs,
                         (game->bonusLabel = mini_obj_init(
                              heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheClockStop, 0), 0xA)));
    mini_obj_create_sprite(game->bonusLabel, 4, 0x5007, 0, 0x25, 2);
    game->bonusLabel->depth = 0x100;
    game->bonusLabel->pos.x = 0x7800;
    game->bonusLabel->pos.y = 0x3000;
    game->bonusLabel->sprite->flags.bits.hold = 1;
    mini_obj_list_place_sprites(game->objs, 0, 0);
    game->spawnTime = 0;
    game->spawnCount = 0;
    game->bonusTime = 0;
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = 0xFFFF;
    return game;
}

/*
 * Per-frame update of the stack minigame: runs the current stage (see enum StacheGameStage), then
 * copies the background scroll to the BG offset shadows. The exit stage instead clears the
 * palettes, stops the music, turns blending off and destroys the object (vtable call, mode 3).
 * music_play(slot, song, -1) plays a song, music_stop(slot) stops it.
 */
void stache_game_step(struct StacheGame *game)
{
    rand_scaled(0, 2); /* only advances the RNG */
    switch (game->stage)
    {
    case STACHE_STAGE_INIT:
        gSys.palMask = -1;
        music_play(0, SONG_STACHE_GAME, -1);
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
        REG_BUF_BLDCNT = 0;     /* BLDCNT */
        REG_BUF_BLDY = 0;     /* BLDY */
        if (game != NULL)
            task_delete(&game->task);
        return;
    default:
        break;
    }
    scroller_apply(game->pausePanel);
}

/* One frame of all objects: the bar, the catchers and the balls. The points of a caught ball go to the
   score. Negative points also shut the open catcher; the ball of kind STAR_STOPS_CLOCK stops the clock
   for a second. */
void stache_game_step_objs(struct StacheGame *game)
{
    struct MiniObj *node;
    struct MiniObj *next;
    s32 points;
    struct StacheMouth *catcher;
    struct StacheScores *scores;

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
            points = stache_star_step((struct StacheStar *)node, game->objs, game->bar, game->leftCatcher,
                                      game->rightCatcher);
            if (points == gStacheStarPoints[STAR_STOPS_CLOCK])
            {
                game->bonusTime += 60;
                game->bonusLabel->sprite->flags.bits.hold = 0;
            }
            if (points >= 0)
            {
                if (points > 0)
                {
                    play_sound(0x2E, -1);
                    scores = game->scores;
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
            }
            else
            {
                scores = game->scores;
                scores->counters[SCORE_NOW].value -= points;
                if (scores->counters[SCORE_NOW].value < 0)
                    scores->counters[SCORE_NOW].value = 0;
                if (scores->counters[SCORE_NOW].value > SCORE_MAX)
                    scores->counters[SCORE_NOW].value = SCORE_MAX;
                if (scores->counters[SCORE_BEST].value < scores->counters[SCORE_NOW].value)
                {
                    scores->counters[SCORE_BEST].value = scores->counters[SCORE_NOW].value;
                    scores->newBest = 1;
                }
                if (game->rightIsOpen == 0)
                {
                    catcher = game->leftCatcher;
                    if (catcher->state == MOUTH_OPEN)
                    {
                        catcher->state = MOUTH_CLOSING;
                        catcher->wobble += 0x10;
                        play_sound(0x40, -1);
                    }
                }
                else
                {
                    catcher = game->rightCatcher;
                    if (catcher->state == MOUTH_OPEN)
                    {
                        catcher->state = MOUTH_CLOSING;
                        catcher->wobble += 0x10;
                        play_sound(0x40, -1);
                    }
                }
            }
            break;
        }
        node = next;
    }
    stache_scores_step(game->scores, 0);
}

void stache_game_intro(struct StacheGame *game)
{
    struct StacheBarEnd *end;
    u32 r;

    switch (game->step)
    {
    case 7:
    case 8:
    case 9:
    case 10:
        if ((gSys.keys[0].pressed & START_BUTTON) != 0)
        {
            if (game->bar->soundOn != 0)
            {
                game->bar->soundOn = 0;
                sound_stop_song(0x97);
            }
            play_sound(0x37, -1);
            game->nextStage = STACHE_STAGE_INTRO;
            game->stage = STACHE_STAGE_PAUSE;
            game->pauseStep = 0;
            return;
        }
    }
    mini_obj_run_script(game->host);
    end = game->bar->left;
    end->speed += 0x20;
    if (end->speed > 0x100)
        end->speed = 0x100;
    stache_bar_end_move(end);
    end = game->bar->right;
    end->speed += 0x20;
    if (end->speed > 0x100)
        end->speed = 0x100;
    stache_bar_end_move(end);
    stache_bar_place(game->bar);
    mini_obj_run_script(&game->leftCatcher->base);
    mini_obj_run_script(&game->rightCatcher->base);
    stache_scores_step(game->scores, 0);
    stache_clock_step(game->timeLeft, 0, 0);

    switch (game->step)
    {
    case 0:
        game->bonusTime = 0;
        game->scores->counters[SCORE_NOW].value = 0;
        game->scores->newBest = 0;
        game->timeLeft->value = 0x3C;
        game->timeLeft->frames = 0;
        if ((game->flags & STACHE_GAME_INTRO_DONE) != 0)
        {
            mini_obj_move_to(&game->leftCatcher->base, game->leftCatcher->base.pos.x, 0x6000, 0, 0x3C, (u8)0);
            mini_obj_move_to(&game->rightCatcher->base, game->rightCatcher->base.pos.x, 0x6000, 0, 0x3C,
                             (u8)0);
            game->step = 7;
            break;
        }
        game->step = 1;
        game->flags |= STACHE_GAME_INTRO_DONE;
    case 1:
        game->rightCatcher->upperGap += 0x100;
        if (game->rightCatcher->upperGap > 0x23FF)
        {
            sprite_set_anim(game->host->sprite, 0xA, 0, NULL, 0);
            mini_obj_move_to(game->host, 0xFC00, 0x7000, 0, 0x5A, (u8)1);
            game->step = 2;
        }
        break;
    case 2:
        if (mini_obj_is_done(game->host))
        {
            r = game_flag_get(0x1F1);
            if (r == 0)
            {
                dialog_say(game->window, LANG_TEXT(TEXT_STACHE_WELCOME), game->host->sprite->x - 8,
                           game->host->sprite->y - 0x10, 0);
                sprite_set_anim(game->host->sprite, 0xB, 0, NULL, 0);
                game->step = 3;
            }
            else
            {
                dialog_say(game->window, LANG_TEXT(TEXT_STACHE_PRESS_START), game->host->sprite->x - 8,
                           game->host->sprite->y - 0x10, 0);
                sprite_set_anim(game->host->sprite, 0xB, 0, NULL, 0);
                game->step = 4;
            }
        }
        break;
    case 3:
        r = dialog_update(game->window);
        if (r == 0)
        {
            dialog_close(game->window, 0);
            dialog_say(game->window, LANG_TEXT(TEXT_STACHE_PRESS_START), game->host->sprite->x - 8,
                       game->host->sprite->y - 0x10, 0);
            sprite_set_anim(game->host->sprite, 0xB, 0, NULL, 0);
            game->step = 4;
        }
        break;
    case 4:
        r = dialog_update(game->window);
        if (r == 0)
        {
            dialog_close(game->window, 0);
            sprite_set_anim(game->host->sprite, 0xA, 0, NULL, 0);
            mini_obj_move_to(game->host, 0x12000, 0x7000, 0, 0x1E, (u8)1);
            game->step = 5;
        }
        break;
    case 5:
        if (mini_obj_is_done(game->host))
            game->step = 6;
        break;
    case 6:
        game->rightCatcher->upperGap -= 0x100;
        if (game->rightCatcher->upperGap <= 0)
        {
            game->rightCatcher->upperGap = 0;
            mini_obj_move_to(&game->leftCatcher->base, game->leftCatcher->base.pos.x, 0x6000, 0, 0x3C, (u8)0);
            mini_obj_move_to(&game->rightCatcher->base, game->rightCatcher->base.pos.x, 0x6000, 0, 0x3C,
                             (u8)0);
            game->step = 7;
        }
        break;
    case 7:
        if (mini_obj_is_done(&game->leftCatcher->base))
        {
            mini_obj_wait(&game->leftCatcher->base, 0x1E);
            game->step = 8;
        }
        break;
    case 8:
        if (mini_obj_is_done(&game->leftCatcher->base))
        {
            game->step = 9;
            mini_obj_wait(&game->leftCatcher->base, 0x40);
        }
        break;
    case 9:
        if (mini_obj_is_done(&game->leftCatcher->base))
        {
            game->step = 10;
            mini_obj_wait(&game->leftCatcher->base, 0x1E);
            game->leftCatcher->upperGap = game->leftCatcher->lowerGap = game->rightCatcher->upperGap =
                game->rightCatcher->lowerGap = 0;
        }
        else
        {
            game->leftCatcher->upperGap = game->leftCatcher->lowerGap = game->rightCatcher->upperGap =
                game->rightCatcher->lowerGap =
                    __builtin_abs(gSineTable[((s16)game->leftCatcher->base.time * 4) & 0xFF] / 64 * 16);
        }
        break;
    case 10:
        if (mini_obj_is_done(&game->leftCatcher->base))
        {
            game->stage = STACHE_STAGE_PLAY;
            game->step = 0;
        }
        break;
    }
    stache_mouth_place(game->leftCatcher);
    stache_mouth_place(game->rightCatcher);
    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

extern const u8 gHeapTagStacheStar[];

/* One frame of the stack minigame's spawn stage. Start leaves the stage at once. Otherwise: the
   substate machine starts the puffs and bounces the two parts, the children and animations step,
   and the stage moves on when the bounce ends. */
void stache_game_play(struct StacheGame *game)
{
    u16 pressed = gSys.keys[0].pressed & 8;
    struct StacheBar *bar;
    s32 kind;
    u32 frame;

    if (pressed)
    {
        bar = game->bar;
        if (bar->soundOn != 0)
        {
            bar->soundOn = 0;
            sound_stop_song(0x97);
        }
        play_sound(0x37, -1);
        game->nextStage = STACHE_STAGE_PLAY;
        game->stage = STACHE_STAGE_PAUSE;
        game->pauseStep = 0;
        return;
    }
    switch (game->step)
    {
    case 0:
        game->step = 1;
        game->rightIsOpen = 0;
        break;
    case 1:
        if (mini_obj_list_count_kind(game->objs, STACHE_OBJ_STAR) <= 15)
        {
            frame = game->spawnTime + 1;
            game->spawnTime = frame;
            if ((frame & 3) == 0)
            {
                kind = 0;
                switch (game->spawnCount)
                {
                case 0:
                    break;
                case 3:
                case 11:
                    kind = 1;
                    break;
                case 7:
                    kind = 2;
                    break;
                case 15:
                    kind = 3;
                    break;
                }
                if (++game->spawnCount > 15)
                    game->spawnCount = 0;
                mini_obj_list_append(
                    game->objs,
                    &star_init(heap_new(sizeof(struct StacheStar), 0, gHeapTagStacheStar, 0), kind)->base);
            }
        }
        if (mouth_is_closed(game->leftCatcher) && mouth_is_closed(game->rightCatcher))
        {
            if (game->rightIsOpen == 0)
            {
                game->rightCatcher->state = MOUTH_OPENING;
                game->rightIsOpen = 1;
                play_sound(0x5C, -1);
            }
            else
            {
                game->leftCatcher->state = MOUTH_OPENING;
                game->rightIsOpen = 0;
                play_sound(0x5C, -1);
            }
        }
        if (clock_is_done(game->timeLeft))
        {
            game->step = 2;
            game->leftCatcher->state = MOUTH_CLOSING;
            game->rightCatcher->state = MOUTH_CLOSING;
        }
        break;
    case 2:
        if (mouth_is_closed(game->leftCatcher) && mouth_is_closed(game->rightCatcher))
        {
            game->step = 0;
            game->stage = STACHE_STAGE_RESULTS;
        }
        break;
    }
    stache_game_step_objs(game);
    if (game->bonusTime != 0)
    {
        game->bonusTime--;
        stache_clock_step(game->timeLeft, 0, 0);
        if (game->bonusTime == 0)
        {
            sprite_set_anim(game->bonusLabel->sprite, 0x25, 0, NULL, 0);
            game->bonusLabel->sprite->flags.bits.hold = 1;
        }
    }
    else
    {
        stache_clock_step(game->timeLeft, 0, 1);
    }
    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

/* Stage 4 of the stage object. Steps the parts and bounces, adds each chasing child's distance to
   the placed record's count (capped at 999, with its best value kept), then runs the substate
   script: slide the two parts in, play the result text (with the record flag when the count is
   a new best), and slide the parts back out before the stage moves on. */
void stache_game_results(struct StacheGame *game)
{
    struct MiniObj *node;
    struct MiniObj *next;
    struct StacheBarEnd *end;
    struct StacheScores *scores;
    s32 chaseCount;
    s32 delta;
    s32 r;
    u8 zero;

    mini_obj_run_script(game->host);
    mini_obj_run_script(&game->leftCatcher->base);
    mini_obj_run_script(&game->rightCatcher->base);
    end = game->bar->left;
    end->speed -= 0x20;
    if (end->speed < -512)
        end->speed = -512;
    stache_bar_end_move(end);
    end = game->bar->right;
    end->speed += 0x20;
    if (end->speed > 0x100)
        end->speed = 0x100;
    stache_bar_end_move(end);
    stache_bar_place(game->bar);

    chaseCount = 0;
    node = game->objs->head;
    while (node != NULL)
    {
        next = node->next;
        if (node->kind == STACHE_OBJ_STAR)
        {
            chaseCount++;
            delta = stache_star_step((struct StacheStar *)node, game->objs, game->bar, game->leftCatcher,
                                     game->rightCatcher);
            if (delta < 0)
                delta = -delta;
            scores = game->scores;
            scores->counters[SCORE_NOW].value += delta;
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
        node = next;
    }
    stache_scores_step(game->scores, 0);

    switch (game->step)
    {
    case 0:
        zero = 0;
        game->bonusTime = zero;
        sprite_set_anim(game->bonusLabel->sprite, 0x25, 0, NULL, zero);
        game->bonusLabel->sprite->flags.bits.hold = 1;
        bar_start_sound(game->bar);
        mini_obj_move_to(&game->leftCatcher->base, game->leftCatcher->base.pos.x, 0x8000, 0, 0x3C, zero);
        mini_obj_move_to(&game->rightCatcher->base, game->rightCatcher->base.pos.x, 0x8000, 0, 0x3C, zero);
        game->step = 1;
        break;
    case 1:
        if (mini_obj_is_done(&game->leftCatcher->base))
        {
            bar_stop_sound(game->bar);
            mini_obj_wait(&game->leftCatcher->base, 0x3C);
            game->step = 2;
        }
        break;
    case 2:
        if (mini_obj_is_done(&game->leftCatcher->base) && chaseCount == 0)
            game->step = 3;
        break;
    case 3:
        game->rightCatcher->upperGap += 0x100;
        if (game->rightCatcher->upperGap > 0x23FF)
        {
            sprite_set_anim(game->host->sprite, 0xA, 0, NULL, 0);
            mini_obj_move_to(game->host, 0xFC00, 0x7000, 0, 0x5A, (u8)1);
            game->step = 4;
        }
        break;
    case 4:
        if (mini_obj_is_done(game->host))
        {
            if (game->bestScore < game->scores->counters[SCORE_NOW].value)
            {
                game->bestScore = game->scores->counters[SCORE_NOW].value;
                write_var(0x1CDD, game->bestScore);
                game_flag_set(0x1ED, 1);
            }
            if (game->scores->newBest != 0)
            {
                write_var(0x1CE3, game->scores->counters[SCORE_BEST].value);
                r = game_flag_get(0x1F1);
                if (!r)
                {
                    game_flag_set(0x1F1, 1);
                    dialog_say(game->window, LANG_TEXT(TEXT_STACHE_CONGRATULATIONS),
                               game->host->sprite->x - 8, game->host->sprite->y - 0x10, r);
                    sprite_set_anim(game->host->sprite, 0xB, 0, NULL, r);
                    game->step = 8;
                }
                else
                {
                    dialog_say(game->window, LANG_TEXT(TEXT_STACHE_HIGH_SCORE), game->host->sprite->x - 8,
                               game->host->sprite->y - 0x10, 0);
                    sprite_set_anim(game->host->sprite, 0xB, 0, NULL, 0);
                    game->step = 7;
                }
            }
            else
            {
                dialog_say(game->window, LANG_TEXT(TEXT_STACHE_ASK_AGAIN), game->host->sprite->x - 8,
                           game->host->sprite->y - 0x10, 0);
                sprite_set_anim(game->host->sprite, 0xB, 0, NULL, 0);
                game->step = 7;
            }
        }
        break;
    case 7:
        switch (r = dialog_update(game->window))
        {
        case 1:
            dialog_close(game->window, 0);
            sprite_set_anim(game->host->sprite, 0xA, 0, NULL, 0);
            mini_obj_move_to(game->host, 0x12000, 0x7000, 0, 0x1E, (u8)r);
            game->step = 5;
            break;
        case 2:
        case DIALOG_CANCEL:
            sprite_set_anim(game->host->sprite, 0xB, 0, NULL, 0);
            dialog_close(game->window, 0);
            dialog_say(game->window, LANG_TEXT(TEXT_STACHE_GOODBYE), game->host->sprite->x - 8,
                       game->host->sprite->y - 0x10, 0);
            game->step = 8;
            break;
        }
        break;
    case 8:
        if (dialog_update(game->window) == 0)
        {
            dialog_close(game->window, 0);
            timer_set(&game->timer, 0x20);
            fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagStacheFade, 0), 8,
                             gHeapTagStacheFade, FADE_TO_BLACK, 0x20);
            game->stage = STACHE_STAGE_FADE_OUT;
        }
        break;
    case 5:
        if (mini_obj_is_done(game->host))
            game->step = 6;
        break;
    case 6:
        game->rightCatcher->upperGap -= 0x100;
        if (game->rightCatcher->upperGap <= 0)
        {
            game->rightCatcher->upperGap = 0;
            game->step = 0;
            game->stage = STACHE_STAGE_INTRO;
        }
        break;
    }
    stache_mouth_place(game->leftCatcher);
    stache_mouth_place(game->rightCatcher);
    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

// Halves a value, rounding toward zero.
/* The pause panel: it slides in, START sends it away again, then the game goes on with nextStage. */
void stache_game_paused(struct StacheGame *game)
{
    u16 phase = game->pauseStep;

    switch (phase)
    {
    case 0:
        scroller_scroll_to(game->pausePanel, 0, 0, 0x14, phase);
        game->pauseStep++;
        break;
    case 1:
        if (scroller_is_idle(game->pausePanel))
        {
            game->pauseStep++;
        }
        break;
    case 2:
        if ((gSys.keys[0].pressed & START_BUTTON) != 0)
        {
            play_sound(0x37, -1);
            scroller_scroll_to(game->pausePanel, 0, 0xFFFF6000, 0x14, 0);
            game->pauseStep++;
        }
        break;
    case 3:
        if (scroller_is_idle(game->pausePanel))
        {
            game->stage = game->nextStage;
        }
        break;
    }
    scroller_step(game->pausePanel);
}

/* Draws the frame object list into OAM: sorts it with the copied routine gSortOamNodes (called with the list head
 * and the last node), then writes its sprites with gWriteOamNodes from the next free OAM entry, which is kept in
 * gSys.oamCur. */
void stache_draw_task_step(void)
{
    sprites_draw();
    WRITE_OAM_NODES(gSys.oamCur);
}

/* Destroys the minigame and frees everything it made. */
void stache_game_destroy(struct StacheGame *game, u32 flags)
{
    game->task.vtable = gClassStacheGame;
    if (game->timeLeft != NULL)
    {
        heap_delete(game->timeLeft);
    }
    if (game->scores != NULL)
    {
        heap_delete(game->scores);
    }
    if (game->drawTask != NULL)
        task_delete(&game->drawTask->task);
    if (game->pausePanel != NULL)
    {
        scroller_destroy(game->pausePanel, 3);
    }
    if (game->window != NULL)
    {
        dialog_destroy(game->window, 3);
    }
    if (game->objs != NULL)
        MINI_OBJ_DELETE(game->objs);
    minigame_free_sprites();
    task_resume(game->task.parent);
    timer_destroy(&game->timer, 2);
    task_remove(&game->task, flags);
}

/* Destroys a ball. */
void stache_star_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassStacheStar;
    mini_obj_destroy(obj, flags);
}

/* Makes a ball of the given kind at a random place above the screen, with a random speed to the side. */
struct StacheStar *stache_star_init(struct StacheStar *ball, u32 kind)
{
    mini_obj_init(&ball->base, 6);
    ball->base.vtable = gClassStacheStar;
    ball->kind = kind;
    ball->state = STAR_FALLING;
    mini_obj_create_sprite(&ball->base, 4, 0x5007, 0, kind + 5, 2);
    ball->radius = gStacheStarRadii[ball->kind] << 8;
    ball->base.pos.x = rand_scaled(0x58, 0x98) << 8;
    ball->base.pos.y = 0xFFFFF800;
    ball->base.pos.z = 0;
    ball->speedX = rand_scaled(0xFFFFFF00, 0x100);
    ball->speedY = 0;
    return ball;
}

/* Whether the catcher is closed. */
u32 stache_mouth_is_closed(struct StacheMouth *catcher)
{
    if (catcher->state == MOUTH_CLOSED)
    {
        return 1;
    }
    return 0;
}

/* Whether the catcher is open. */
u32 stache_mouth_is_open(struct StacheMouth *catcher)
{
    if (catcher->state == MOUTH_OPEN)
    {
        return 1;
    }
    return 0;
}

/* Destroys a catcher. */
void stache_mouth_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassStacheMouth;
    mini_obj_destroy(obj, flags);
}

/* Stops the thrust sound if it is playing. */
void stache_bar_stop_sound(struct StacheBar *bar)
{
    if (bar->soundOn != 0)
    {
        bar->soundOn = 0;
        sound_stop_song(0x97);
    }
}

/* Starts the thrust sound unless it is playing. */
void stache_bar_start_sound(struct StacheBar *bar)
{
    if (bar->soundOn == 0)
    {
        bar->soundOn = 1;
        play_sound(0x97, -1);
    }
}

/* Destroys the bar. */
void stache_bar_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassStacheBar;
    mini_obj_destroy(obj, flags);
}

/* Puts the sprite of a bar end 32 px below the end. */
void stache_bar_end_place(struct StacheBarEnd *end)
{
    end->base.pos.x = end->x;
    end->base.pos.y = end->y + 0x2000;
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

/* Thrust for one frame: speeds the bar end up by 0x20, to 0x100 at most, and moves it. */
void stache_bar_end_rise(struct StacheBarEnd *end)
{
    end->speed += 0x20;
    if (end->speed > 0x100)
    {
        end->speed = 0x100;
    }
    stache_bar_end_move(end);
}

/* The bar end falls for one frame: its speed drops by 0x20, to -0x200 at most, and it moves. */
void stache_bar_end_fall(struct StacheBarEnd *end)
{
    end->speed -= 0x20;
    if (end->speed < -0x200)
    {
        end->speed = -0x200;
    }
    stache_bar_end_move(end);
}

/* Destroys a bar end. */
void stache_bar_end_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassStacheBarEnd;
    mini_obj_destroy(obj, flags);
}

/* Makes a bar end at x with the given animation of sprite 0x5007. */
struct StacheBarEnd *stache_bar_end_init(struct StacheBarEnd *end, u32 frame, u32 x)
{
    mini_obj_init(&end->base, 1);
    end->base.vtable = gClassStacheBarEnd;
    mini_obj_create_sprite(&end->base, 4, 0x5007, 0, frame, 2);
    end->speed = 0;
    end->unk6C = 0;
    end->x = x;
    end->y = BAR_BOTTOM;
    return end;
}

/* Starts a new try: the score is 0 and no new best. */
void stache_scores_reset(struct StacheScores *scores)
{
    scores->counters[SCORE_NOW].value = 0;
    scores->newBest = 0;
}

/* Adds delta to the score, which stays within 0..SCORE_MAX, and raises the best score with it. */
void stache_scores_add(struct StacheScores *scores, s32 delta)
{
    scores->counters[SCORE_NOW].value += delta;
    if (scores->counters[SCORE_NOW].value < 0)
    {
        scores->counters[SCORE_NOW].value = 0;
    }
    if (scores->counters[SCORE_NOW].value > SCORE_MAX)
    {
        scores->counters[SCORE_NOW].value = SCORE_MAX;
    }
    if (scores->counters[SCORE_BEST].value < scores->counters[SCORE_NOW].value)
    {
        scores->counters[SCORE_BEST].value = scores->counters[SCORE_NOW].value;
        scores->newBest = 1;
    }
}

/* Destroys the score panel (its digits belong to the object list). */
void stache_scores_destroy(void *obj, u32 flags)
{
    if (flags & 1)
    {
        heap_delete(obj);
    }
}

/* Whether the time is up and both digits have stopped rolling. */
u32 stache_clock_is_done(struct StacheClock *countdown)
{
    if (countdown->value == 0 && mini_obj_is_done(countdown->digits[0]) &&
        mini_obj_is_done(countdown->digits[1]))
    {
        return 1;
    }
    return 0;
}

/* Sets the clock to 60 seconds. */
void stache_clock_wind_up(struct StacheClock *countdown)
{
    countdown->value = 60;
    countdown->frames = 0;
}

/* Destroys the clock (its digits belong to the object list). */
void stache_clock_destroy(void *p, u32 flags)
{
    if (flags & 1)
    {
        heap_delete(p);
    }
}

/* Makes the clock with its two digits, 60 seconds to go. */
struct StacheClock *stache_clock_init(struct StacheClock *countdown, struct MiniObjList *list)
{
    s32 i;
    struct MiniObj *digit;

    for (i = 0; i < 2; i++)
    {
        countdown->digits[i] = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagStacheDigit, 0), 9);
        mini_obj_list_append(list, countdown->digits[i]);
        mini_obj_create_sprite(countdown->digits[i], 4, 0x5007, 0, 0x1B, 3);
        digit = countdown->digits[i];
        digit->pos.x = 0x7000 + i * 0x1000;
        digit->pos.y = 0x3000;
    }
    stache_clock_wind_up(countdown);
    stache_clock_step(countdown, 1, 0);
    return countdown;
}

/* Destroys the draw task. */
void stache_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags)
{
    drawTask->task.vtable = gClassStacheDrawTask;
    task_remove(&drawTask->task, flags);
}

/* Makes the draw task. */
struct MiniDrawTask *stache_draw_task_init(struct MiniDrawTask *drawTask, u8 kind, const u8 *tag)
{
    task_insert(&drawTask->task, kind, tag);
    drawTask->task.vtable = gClassStacheDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}
