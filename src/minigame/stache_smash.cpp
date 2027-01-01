/* "The Star 'Stache Smash": the machine in the arcade of Little Fungitown. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/vec3_lerp.h"
#include "minigame/common.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "minigame/stache_smash.h"
#include "script/script_vars.h"
#include "struct/dialog_window.h"
#include "struct/mini_obj.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/stache_game.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/fade_task.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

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

#define SE_STACHE_STAR        0x2E
#define SE_STACHE_PAUSE       0x37
#define SE_STACHE_BOMB        0x40
#define SE_STACHE_MOUTH_OPENS 0x5C
#define SE_STACHE_HOST_TALK   0x70
#define SE_STACHE_THRUST      0x97 /* loops */

/* The variables of the save file the game writes */
#define VAR_STACHE_BEST_SCORE 0x1CDD /* of this visit */

#define VAR_STACHE_RECORD      0x1CE3
#define FLAG_STACHE_NEW_BEST   0x1ED /* the visit's best score is above STACHE_FIRST_RECORD */
#define FLAG_STACHE_RECORD_SET 0x1F1 /* the record has been broken once */

/* The record to beat at first */
#define STACHE_FIRST_RECORD 200

/* The digits of the clock and the scores; one rolls to the next number in a few frames. */
#define DIGIT_WIDTH (16 * ONE_PIXEL)

#define DIGIT_HEIGHT      (16 * ONE_PIXEL)
#define DIGIT_ROLL_FRAMES 6
#define CLOCK_Y           (48 * ONE_PIXEL)
#define SCORES_Y          (24 * ONE_PIXEL)

/* The seconds that are left */
class StacheClock
{
public:
    MiniObj *digits[2]; /* tens and ones */
    s32 shown[2];       /* the number each of them shows */
    s32 prev[2];        /* the one it showed before */
    s32 value;
    s32 frames; /* of the current second */

    StacheClock(MiniObjList *list);
    ~StacheClock();
    void step(u8 snap, u8 tick);
    void wind_up();
    bool is_done();
};

/* A number of three digits */
struct StacheScore
{
    s32 value;
    s32 shown[3]; /* the number each digit shows */
    s32 prev[3];  /* the one it showed before */
};

/* The score of the try and the best score */
class StacheScores
{
public:
    MiniObj *digits[2][3];   /* hundreds, tens and ones of each */
    StacheScore counters[2]; /* SCORE_* */
    u32 newBest;

    StacheScores(MiniObjList *list, u32 best);
    ~StacheScores();
    void step(u8 snap);
    void add(s32 points);
    void reset();
};

/* StacheScores.counters */
#define SCORE_NOW 0

#define SCORE_BEST 1
#define SCORE_MAX  999

/* An end of the bar: a button thrusts it up, and it falls again on its own. */
class StacheBarEnd : public MiniObj
{
public:
    s32 unused; /* only cleared */
    s32 speed;  /* added to the height each frame */
    s32 x;
    s32 y; /* bounces (at half the speed) between BAR_TOP and BAR_BOTTOM */

    StacheBarEnd(u32 anim, u32 x);
    virtual ~StacheBarEnd();
    void fall();
    void rise();
    void move();
    void place();
};

#define BAR_TOP          (88 * ONE_PIXEL)
#define BAR_BOTTOM       (120 * ONE_PIXEL)
#define BAR_ACCELERATION 0x20
#define BAR_MAX_RISE     0x100
#define BAR_MAX_FALL     (2 * ONE_PIXEL)

/* The mustache: stars bounce off the line from (x1, y1) to (x2, y2). */
class StacheBar : public MiniObj
{
public:
    StacheBarEnd *left;  /* B */
    StacheBarEnd *right; /* A */
    s32 x1;
    s32 y1;
    s32 x2;
    s32 y2;
    s32 angle;
    s32 soundOn; /* the thrust sound is playing */

    StacheBar(MiniObjList *list);
    virtual ~StacheBar();
    void step();
    void place();
    void start_sound();
    void stop_sound();
};

/* StacheMouth.state */
enum StacheMouthState
{
    MOUTH_OPEN,
    MOUTH_CLOSED,
    MOUTH_OPENING,
    MOUTH_CLOSING
};

#define MOUTH_FULL_GAP (24 * ONE_PIXEL)

/* The mouths go up and down between these heights. */
#define MOUTH_TOP (64 * ONE_PIXEL)

#define MOUTH_BOTTOM (128 * ONE_PIXEL)
#define MOUTH_MIDDLE (96 * ONE_PIXEL) /* where they start */

/* How far the eyes are behind the mouth */
#define EYES_DISTANCE (40 * ONE_PIXEL)

/* The mouth at the left or right border: it goes up and down and catches stars while it is open. */
class StacheMouth : public MiniObj
{
public:
    MiniObj *upper;
    MiniObj *lower;
    MiniObj *eyes;

    s32 state;    /* enum StacheMouthState */
    s32 unused;   /* only cleared */
    s32 ySpeed;   /* turns round at MOUTH_TOP and MOUTH_BOTTOM */
    s32 upperGap; /* from the middle to the upper lip */
    s32 lowerGap; /* and to the lower one */
    s32 wobble;   /* phase of the eyes' wobble, 0: still */

    StacheMouth(MiniObjList *list, s32 x, s32 y, s32 yStep);
    virtual ~StacheMouth();
    void step();
    void place();
    bool is_open();
    bool is_closed();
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

#define STAR_MAX_SPEED       (4 * ONE_PIXEL)
#define STAR_MIN_ENTRY_SPEED 0x100 /* a slower one bounces off the open mouth */

/* The walls the stars bounce off */
#define PLAYFIELD_LEFT (32 * ONE_PIXEL)

#define PLAYFIELD_RIGHT     (208 * ONE_PIXEL)
#define SCREEN_WIDTH_FIXED  (SCREEN_WIDTH * ONE_PIXEL)
#define SCREEN_HEIGHT_FIXED (SCREEN_HEIGHT * ONE_PIXEL)

/* StacheStar.state */
enum StacheStarState
{
    STAR_FALLING,
    STAR_IN_LEFT,
    STAR_IN_RIGHT
};

/* A star that falls into the screen from above, bounces off the bar and the walls and flies into a mouth */
class StacheStar : public MiniObj
{
public:
    s32 speedX, speedY;
    s32 kind;
    s32 state; /* enum StacheStarState */
    s32 radius;

    StacheStar(u32 kind);
    virtual ~StacheStar();
    s32 step(MiniObjList *list, StacheBar *bar, StacheMouth *left, StacheMouth *right);
};

const u8 gStacheMap[] = {
#include "data/minigame/stache_smash/gStacheMap.inc"
};

const u8 gStacheTiles[] = {
#include "data/minigame/stache_smash/gStacheTiles.inc"
};

const u8 gStachePalettes[] = {
#include "data/minigame/stache_smash/gStachePalettes.inc"
};

const u8 gStachePalettesBright[] = {
#include "data/minigame/stache_smash/gStachePalettesBright.inc"
};

const u16 gStacheLabelPlaces[][6] = {
#include "data/minigame/stache_smash/gStacheLabelPlaces.inc"
};

const s8 gStacheStarPoints[] = {
#include "data/minigame/stache_smash/gStacheStarPoints.inc"
};

const s8 gStacheStarRadii[] = {
#include "data/minigame/stache_smash/gStacheStarRadii.inc"
};

#define HOST_IN_X  (252 * ONE_PIXEL)
#define HOST_OUT_X (288 * ONE_PIXEL) /* off the screen */
#define HOST_Y     (112 * ONE_PIXEL)

/* How far the right mouth opens for the host */
#define DOOR_FULL_GAP (36 * ONE_PIXEL)

/* The BG map with the scenery; off screen it has the labels in each language. */
#define STACHE_MAP ((u16 *)BG_MAP(13))

/* Counts the clock down when tick is set, then shows the seconds: with snap both digits at once, otherwise
 * each digit that differs rolls down to the next number. */
void StacheClock::step(u8 snap, u8 tick)
{
    s32 digit[2];
    s32 i;

    if (tick != 0)
    {
        if (++frames >= 60)
        {
            frames = 0;
            if (--value < 0)
                value = 0;
        }
    }

    digit[0] = DIV(MOD(value, 100), 10);
    digit[1] = MOD(value, 10);

    if (snap != 0)
    {
        for (i = 0; i < 2; i++)
        {
            prev[i] = digit[i];
            shown[i] = digit[i];
            sprite_set_anim(digits[i]->sprite, digit[i] + STACHE_ANIM_CLOCK_DIGIT, 0, NULL, 0);
            digits[i]->set_pos(digits[i]->pos.x, CLOCK_Y, 0);
        }
    }
    else
    {
        for (i = 0; i < 2; i++)
        {
            if (digits[i]->is_done())
            {
                if (shown[i] != digit[i])
                {
                    prev[i] = shown[i];
                    if (--shown[i] < 0)
                        shown[i] = 9;

                    sprite_set_anim(digits[i]->sprite, shown[i] + STACHE_ANIM_CLOCK_DIGIT, 0, NULL, 0);
                    digits[i]->set_pos(digits[i]->pos.x, CLOCK_Y - DIGIT_HEIGHT, 0);
                    digits[i]->move_to(digits[i]->pos.x, CLOCK_Y, 0, DIGIT_ROLL_FRAMES, MOVE_EASED);
                }
            }
            else
            {
                digits[i]->run_script();
            }
        }
    }
}

/* ==========================================================================
 * Score, best score and clock
 * ========================================================================== */

StacheDrawTask::StacheDrawTask(u8 prio, const char *tag) : Task(prio, tag)
{
    scrollY = 0;
    scrollX = 0;
}

StacheDrawTask::~StacheDrawTask() {}

StacheClock::StacheClock(MiniObjList *list)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        digits[i] = new (HEAP_IWRAM, "K_TI", false) MiniObj(STACHE_OBJ_CLOCK_DIGIT);
        list->append(digits[i]);
        digits[i]->create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_CLOCK_DIGIT, 3);
        MiniObj *digit = digits[i];
        digit->pos.x = 7 * ONE_CELL + i * DIGIT_WIDTH;
        digit->pos.y = CLOCK_Y;
    }

    wind_up();
    step(1, 0);
}

/* Destroys the clock; its digits belong to the object list. */
StacheClock::~StacheClock() {}

/* Makes the score and the best score, with their digits. */
StacheScores::StacheScores(MiniObjList *list, u32 best)
{
    for (s32 i = 0; i < 3; i++)
    {
        digits[SCORE_NOW][i] = new (HEAP_IWRAM, "K_SA", false) MiniObj(STACHE_OBJ_SCORE_DIGIT);
        list->append(digits[SCORE_NOW][i]);
        digits[SCORE_NOW][i]->create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_SCORE_DIGIT, 3);
        digits[SCORE_BEST][i] = new (HEAP_IWRAM, "K_SA", false) MiniObj(STACHE_OBJ_SCORE_DIGIT);
        list->append(digits[SCORE_BEST][i]);

        digits[SCORE_BEST][i]->create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_SCORE_DIGIT, 3);
        digits[SCORE_NOW][i]->pos.x = 4 * ONE_CELL + i * DIGIT_WIDTH;
        digits[SCORE_NOW][i]->pos.y = SCORES_Y;
        digits[SCORE_BEST][i]->pos.x = 9 * ONE_CELL + i * DIGIT_WIDTH;
        digits[SCORE_BEST][i]->pos.y = SCORES_Y;
    }

    counters[SCORE_BEST].value = best;
    reset();
    step(1);
}

/* Shows the score and the best score: with snap all digits at once, otherwise each digit that differs rolls
 * up to the next number. */
void StacheScores::step(u8 snap)
{
    s32 score[3];
    s32 best[3];
    s32 i;

    /* the three digits of the score and of the best score, hundreds first */
    score[0] = DIV(MOD(counters[SCORE_NOW].value, 1000), 100);
    score[1] = DIV(MOD(counters[SCORE_NOW].value, 100), 10);
    score[2] = MOD(counters[SCORE_NOW].value, 10);
    best[0] = DIV(MOD(counters[SCORE_BEST].value, 1000), 100);
    best[1] = DIV(MOD(counters[SCORE_BEST].value, 100), 10);
    best[2] = MOD(counters[SCORE_BEST].value, 10);

    /* at once: the digits show their values without rolling */
    if (snap != 0)
    {
        for (i = 0; i < 3; i++)
        {
            counters[SCORE_NOW].shown[i] = counters[SCORE_NOW].prev[i] = score[i];
            sprite_set_anim(digits[SCORE_NOW][i]->sprite, score[i] + STACHE_ANIM_SCORE_DIGIT, 0, NULL, 0);
            digits[SCORE_NOW][i]->set_pos(digits[SCORE_NOW][i]->pos.x, SCORES_Y, 0);

            counters[SCORE_BEST].shown[i] = counters[SCORE_BEST].prev[i] = best[i];
            sprite_set_anim(digits[SCORE_BEST][i]->sprite, best[i] + STACHE_ANIM_SCORE_DIGIT, 0, NULL, 0);
            digits[SCORE_BEST][i]->set_pos(digits[SCORE_BEST][i]->pos.x, SCORES_Y, 0);
        }
    }
    else
    {
        /* otherwise each digit that differs rolls up, one number at a time */
        for (i = 0; i < 3; i++)
        {
            /* a digit that has stopped takes the next number, which drops in from above */
            if (digits[SCORE_NOW][i]->is_done())
            {
                if (counters[SCORE_NOW].shown[i] != score[i])
                {
                    counters[SCORE_NOW].prev[i] = counters[SCORE_NOW].shown[i];
                    if (++counters[SCORE_NOW].shown[i] > 9)
                        counters[SCORE_NOW].shown[i] = 0;

                    sprite_set_anim(digits[SCORE_NOW][i]->sprite,
                                    counters[SCORE_NOW].shown[i] + STACHE_ANIM_SCORE_DIGIT, 0, NULL, 0);
                    digits[SCORE_NOW][i]->set_pos(digits[SCORE_NOW][i]->pos.x, SCORES_Y - DIGIT_HEIGHT, 0);
                    digits[SCORE_NOW][i]->move_to(digits[SCORE_NOW][i]->pos.x, SCORES_Y, 0, DIGIT_ROLL_FRAMES,
                                                  MOVE_EASED);
                }
            }
            else
            {
                digits[SCORE_NOW][i]->run_script();
            }

            /* the best score is rolled the same way */
            if (digits[SCORE_BEST][i]->is_done())
            {
                if (counters[SCORE_BEST].shown[i] != best[i])
                {
                    counters[SCORE_BEST].prev[i] = counters[SCORE_BEST].shown[i];
                    if (++counters[SCORE_BEST].shown[i] > 9)
                        counters[SCORE_BEST].shown[i] = 0;

                    sprite_set_anim(digits[SCORE_BEST][i]->sprite,
                                    counters[SCORE_BEST].shown[i] + STACHE_ANIM_SCORE_DIGIT, 0, NULL, 0);
                    digits[SCORE_BEST][i]->set_pos(digits[SCORE_BEST][i]->pos.x, SCORES_Y - DIGIT_HEIGHT, 0);
                    digits[SCORE_BEST][i]->move_to(digits[SCORE_BEST][i]->pos.x, SCORES_Y, 0,
                                                   DIGIT_ROLL_FRAMES, MOVE_EASED);
                }
            }
            else
            {
                digits[SCORE_BEST][i]->run_script();
            }
        }
    }
}

void StacheClock::wind_up()
{
    value = 60;
    frames = 0;
}

bool StacheClock::is_done()
{
    if (value == 0 && digits[0]->is_done() && digits[1]->is_done())
        return true;

    return false;
}

/* Destroys the scores; their digits belong to the object list. */
StacheScores::~StacheScores() {}

void StacheScores::add(s32 points)
{
    counters[SCORE_NOW].value += points;
    if (counters[SCORE_NOW].value < 0)
        counters[SCORE_NOW].value = 0;
    if (counters[SCORE_NOW].value > SCORE_MAX)
        counters[SCORE_NOW].value = SCORE_MAX;

    if (counters[SCORE_BEST].value < counters[SCORE_NOW].value)
    {
        counters[SCORE_BEST].value = counters[SCORE_NOW].value;
        newBest = 1;
    }
}

void StacheScores::reset()
{
    counters[SCORE_NOW].value = 0;
    newBest = 0;
}

/* ==========================================================================
 * The bar and its two ends
 * ========================================================================== */

/* Makes a bar end at x. */
StacheBarEnd::StacheBarEnd(u32 anim, u32 x) : MiniObj(STACHE_OBJ_BAR_END)
{
    create_sprite(4, SPRITE_STACHE_GAME, 0, anim, 2);
    speed = 0;
    unused = 0;
    this->x = x;
    y = BAR_BOTTOM;
}

StacheBarEnd::~StacheBarEnd() {}

void StacheBarEnd::fall()
{
    speed -= BAR_ACCELERATION;
    if (speed < -BAR_MAX_FALL)
        speed = -BAR_MAX_FALL;

    move();
}

void StacheBarEnd::rise()
{
    speed += BAR_ACCELERATION;
    if (speed > BAR_MAX_RISE)
        speed = BAR_MAX_RISE;

    move();
}

/* Moves a bar end by its speed; at BAR_TOP and BAR_BOTTOM it bounces off at half the speed. */
void StacheBarEnd::move()
{
    s32 pos = y;
    s32 vel = speed;

    pos += vel;
    y = pos;

    if (pos <= BAR_TOP - 1)
    {
        y = BAR_TOP;
        speed = -vel / 2;
    }

    if (y > BAR_BOTTOM)
    {
        y = BAR_BOTTOM;
        speed = -speed / 2;
    }
}

/* Puts the sprite of a bar end 32 px below the end. */
void StacheBarEnd::place()
{
    pos.x = x;
    pos.y = y + 2 * ONE_CELL;
}

/* Makes the bar with its two ends. */
StacheBar::StacheBar(MiniObjList *list) : MiniObj(STACHE_OBJ_BAR)
{
    left = new (HEAP_IWRAM, "K_LD", false) StacheBarEnd(STACHE_ANIM_LEFT_END, 80 * ONE_PIXEL);
    list->append(left);
    right = new (HEAP_IWRAM, "K_RD", false) StacheBarEnd(STACHE_ANIM_RIGHT_END, 160 * ONE_PIXEL);
    list->append(right);
    create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_BAR, 2);

    y1 = 0;
    x1 = 0;
    y2 = 0;
    x2 = 0;
    soundOn = 0;
    place();
}

StacheBar::~StacheBar() {}

/* One frame of the bar: B thrusts the left end up and A the right one; an end that is let go falls again. */
void StacheBar::step()
{
    if (gSys.keys[KEY_SLOT_PAD].held & B_BUTTON)
    {
        StacheBarEnd *end = left;

        end->rise();
    }

    else
    {
        StacheBarEnd *end = left;

        end->fall();
    }

    /* the right end: A lifts it, and it falls when A is let go */
    if (gSys.keys[KEY_SLOT_PAD].held & A_BUTTON)
    {
        StacheBarEnd *end = right;

        end->rise();
    }

    else
    {
        StacheBarEnd *end = right;

        end->fall();
    }

    /* the sound plays while either button is held */
    if (gSys.keys[KEY_SLOT_PAD].held & (A_BUTTON | B_BUTTON))
        start_sound();
    else
        stop_sound();

    /* the bar and its ends are placed on the screen */
    place();
}

/* Lays the bar through its two ends. Stars bounce off a line of 64 px to either side of its middle. */
void StacheBar::place()
{
    s32 dx, dy, len;

    dx = right->x - left->x;
    dy = right->y - left->y;
    angle = -arc_tan2(dx >> 8, dy >> 8);
    sprite->rotation = angle;
    pos.x = left->x + (dx >> 1);
    pos.y = left->y + (dy >> 1);

    len = gSqrt(dx * dx + dy * dy);
    dx = DIV(dx << 14, len);
    dy = DIV(dy << 14, len);
    x1 = pos.x - dx;
    y1 = pos.y - dy;
    x2 = pos.x + dx;
    y2 = pos.y + dy;

    left->place();
    right->place();
}

void StacheBar::start_sound()
{
    if (soundOn == 0)
    {
        soundOn = 1;
        play_sound(SE_STACHE_THRUST, -1);
    }
}

void StacheBar::stop_sound()
{
    if (soundOn != 0)
    {
        soundOn = 0;
        sound_stop_song(SE_STACHE_THRUST);
    }
}

/* ==========================================================================
 * The mouths that open and close
 * ========================================================================== */

/* Makes a mouth at (x, y); the one at the right border is mirrored. It starts closed and moves by yStep a
 * frame. */
StacheMouth::StacheMouth(MiniObjList *list, s32 x, s32 y, s32 yStep) : MiniObj(STACHE_OBJ_MOUTH)
{
    /* a mouth is made of an upper lip, a lower lip and eyes, all in the list */
    upper = new (HEAP_IWRAM, "K_T2", false) MiniObj(STACHE_OBJ_UPPER_LIP);
    list->append(upper);
    upper->create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_UPPER_LIP, 2);

    lower = new (HEAP_IWRAM, "K_T3", false) MiniObj(STACHE_OBJ_LOWER_LIP);
    list->append(lower);
    lower->create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_LOWER_LIP, 2);
    eyes = new (HEAP_IWRAM, "K_T4", false) MiniObj(STACHE_OBJ_EYES);
    list->append(eyes);

    /* the mouth at the right border is mirrored, with the right eyes */
    if (x > 120 * ONE_PIXEL)
    {
        Sprite *upperSprite = upper->sprite;

        lower->sprite->flipX = 1;
        upperSprite->flipX = 1;
        eyes->create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_RIGHT_EYES, 2);
    }
    else
    {
        eyes->create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_LEFT_EYES, 2);
    }

    /* the mouth starts at its place, closed, and moves by yStep a frame */
    pos.x = x;
    pos.y = y;
    unused = 0;
    ySpeed = yStep;
    upperGap = 0;
    lowerGap = 0;

    state = MOUTH_CLOSED;
    wobble = 0;
    place();
}

StacheMouth::~StacheMouth() {}

/* One frame of a mouth: it moves up and down between MOUTH_TOP and MOUTH_BOTTOM, and opens or closes by a
 * pixel a frame. */
void StacheMouth::step()
{
    pos.y += this->ySpeed;

    /* at the top or the bottom the mouth turns around */
    if (pos.y < MOUTH_TOP)
    {
        pos.y = MOUTH_TOP;
        this->ySpeed = -this->ySpeed;
    }
    else if (pos.y > MOUTH_BOTTOM)
    {
        pos.y = MOUTH_BOTTOM;
        this->ySpeed = -this->ySpeed;
    }

    /* opening or closing changes the gap by a pixel a frame; the lower lip follows the upper */
    switch (state)
    {
    case MOUTH_CLOSED:
        break;

    case MOUTH_OPENING:
        upperGap += 0x100;
        lowerGap = upperGap;
        if (upperGap <= MOUTH_FULL_GAP)
            break;

        /* the mouth is fully open */
        lowerGap = MOUTH_FULL_GAP;
        upperGap = MOUTH_FULL_GAP;
        state = MOUTH_OPEN;
        break;

    case MOUTH_CLOSING:
        upperGap -= 0x100;
        lowerGap = upperGap;
        if (upperGap >= 0)
            break;

        /* the mouth is fully shut again */
        lowerGap = 0;
        upperGap = 0;
        state = MOUTH_CLOSED;
        break;
    }

    place();
}

/* Places the parts of a mouth. The eyes sit behind it, off the screen, and swing out by half a sine wave when
 * they wobble. */
void StacheMouth::place()
{
    MiniObj *eyes;
    s32 x;

    upper->pos.x = pos.x;
    upper->pos.y = pos.y - upperGap;
    lower->pos.x = pos.x;
    lower->pos.y = pos.y + lowerGap;

    if (wobble != 0)
    {
        wobble += 3;
        if (wobble > 128)
            wobble = 0;
    }

    if (upper->sprite->flipX)
    {
        s32 offset = gSineTable[wobble & 0xFF];

        eyes = this->eyes;
        if (offset < 0)
            offset += 63;

        offset >>= 6; /* offset / 64 */
        offset *= 32;
        offset -= EYES_DISTANCE;
        x = pos.x - offset;
    }
    else
    {
        s32 offset = gSineTable[wobble & 0xFF];

        eyes = this->eyes;
        if (offset < 0)
            offset += 63;

        offset >>= 6; /* offset / 64 */
        offset *= 32;
        offset -= EYES_DISTANCE;
        x = pos.x + offset;
    }

    eyes->pos.x = x;
    eyes->pos.y = pos.y;
}

bool StacheMouth::is_open()
{
    if (state == MOUTH_OPEN)
        return true;

    return false;
}

bool StacheMouth::is_closed()
{
    if (state == MOUTH_CLOSED)
        return true;

    return false;
}

/* ==========================================================================
 * The stars: falling, bouncing, flying into a mouth
 * ========================================================================== */

/* One frame of a star: it falls, bounces off the bar and the walls, and flies into an open mouth. Returns its
 * points once it is through (negative for a bomb), else 0. A star that has left the screen is deleted. */
s32 StacheStar::step(MiniObjList *list, StacheBar *bar, StacheMouth *left, StacheMouth *right)
{
    s32 nx;
    s32 dx, dy;
    s32 px, py;
    s32 dist;
    s32 lenSq;
    s32 dot;
    s32 r; /* the radius, then x - radius */

    /* the star moves on by its speed */
    nx = pos.x + speedX;
    s32 ny = pos.y + speedY;

    /* falling stars bounce off the bar and the walls; a star in a mouth bounces off the lower part of the
     * mouth */
    switch (state)
    {
    case STAR_FALLING:
        /* the distance of the star from the bar, which runs from its left end to its right end */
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

        /* beside an end of the bar the distance is to that end, else to the bar itself */
        if (dot < 0)
        {
            dist = gSqrt(px * px + py * py);
        }
        else
        {
            dist = DIV(abs(px * dy - py * dx), gSqrt(lenSq));
        }

        /* it touches the bar: it is pushed out of it and its speed bounces off the bar */
        if (dist < radius)
        {
            px = nx - bar->x1;
            py = ny - bar->y1;
            dot = DIV(dx * px + dy * py, lenSq >> 8);
            px = ((dx * dot) >> 8) - px;
            py = ((dy * dot) >> 8) - py;

            pos.x = nx + px - px * radius / dist;
            pos.y = ny + py - py * radius / dist;
            dot = DIV((dx * speedX + dy * speedY) << 4, lenSq >> 8);
            speedX += ((((dx * dot) >> 12) - speedX) * 3) >> 1;
            speedY += ((((dy * dot) >> 12) - speedY) * 3) >> 1;
        }
        else
        {
            /* at a side wall, a fast star that fits between the two parts of a mouth flies in, else it
             * bounces */
            if (nx - radius < PLAYFIELD_LEFT)
            {
                if (ny - radius > left->upper->pos.y && ny + radius < left->lower->pos.y &&
                    speedX < -STAR_MIN_ENTRY_SPEED)
                {
                    state = STAR_IN_LEFT;
                    speedX = (speedX * 3) >> 1;
                }
                else
                {
                    speedX = (-speedX * 3) >> 2;
                }
            }
            else if (nx + radius > PLAYFIELD_RIGHT)
            {
                if (ny - radius > right->upper->pos.y && ny + radius < right->lower->pos.y &&
                    speedX > STAR_MIN_ENTRY_SPEED)
                {
                    state = STAR_IN_RIGHT;
                    speedX = (speedX * 3) >> 1;
                }
                else
                {
                    speedX = (-speedX * 3) >> 2;
                }
            }

            /* nothing in the way: the star moves on */
            pos.x = nx;
            pos.y = ny;
        }

        /* the sideways speed drifts back to zero */
        if (speedX < 0)
            speedX++;
        else if (speedX > 0)
            speedX--;

        break;

    case STAR_IN_LEFT:
        /* the bottom of the mouth throws the star back up at half the speed */
        if (radius + ny > left->lower->pos.y)
        {
            speedY = -speedY >> 1;
            ny = pos.y + speedY;
        }

        pos.x = nx;
        pos.y = ny;
        break;

    case STAR_IN_RIGHT:
        if (radius + ny > right->lower->pos.y)
        {
            speedY = -speedY >> 1;
            ny = pos.y + speedY;
        }

        pos.x = nx;
        pos.y = ny;
        break;
    }

    /* gravity pulls the star down */
    speedY += STAR_GRAVITY;
    if (speedX < -STAR_MAX_SPEED)
        speedX = -STAR_MAX_SPEED;
    if (speedX > STAR_MAX_SPEED)
        speedX = STAR_MAX_SPEED;

    /* the speed is kept within the maximum in both directions */
    if (speedY < -STAR_MAX_SPEED)
        speedY = -STAR_MAX_SPEED;
    if (speedY > STAR_MAX_SPEED)
        speedY = STAR_MAX_SPEED;

    /* a star below the screen is deleted; a star that is through a mouth scores */
    switch (state)
    {
    case STAR_FALLING:
    {
        s32 y = pos.y;

        r = radius;
        if (y - r > SCREEN_HEIGHT_FIXED)
        {
            list->unlink(this);
            delete this;
        }

        break;
    }

    case STAR_IN_LEFT:
    case STAR_IN_RIGHT:
        /* through at the bottom or at a side (dot is x here) */
        if (pos.y - radius > SCREEN_HEIGHT_FIXED || (dot = pos.x) + (r = radius) < 0 ||
            (r = dot - r) > SCREEN_WIDTH_FIXED)
        {
            s32 kind = this->kind;

            list->unlink(this);
            delete this;
            return gStacheStarPoints[kind];
        }

        break;
    }

    return 0;
}

/* Makes a star of the given kind at a random place above the screen, with a random speed to the side. */
StacheStar::StacheStar(u32 kind) : MiniObj(STACHE_OBJ_STAR)
{
    this->kind = kind;
    state = STAR_FALLING;
    create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_STAR + kind, 2);
    radius = gStacheStarRadii[this->kind] * ONE_PIXEL;

    pos.x = rand_between(88, 152) * ONE_PIXEL;
    pos.y = -8 * ONE_PIXEL;
    pos.z = 0;
    speedX = rand_between(-0x100, 0x100);
    speedY = 0;
}

StacheStar::~StacheStar() {}

/* Copies a label of 4x2 tiles within the BG map. */
static void copy_label(s32 srcX, s32 srcY, s32 dstX, s32 dstY)
{
    u16 *src = STACHE_MAP + srcY * 32 + srcX;
    u16 *dst = STACHE_MAP + dstY * 32 + dstX;

    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
    dst[32] = src[32];
    dst[33] = src[33];
    dst[34] = src[34];
    dst[35] = src[35];
}

/* ==========================================================================
 * The game: setup and the main loop
 * ========================================================================== */

/* Makes the game: its screen, the bar, the mouths, the scores, the clock and the host. */
StacheGame::StacheGame(u8 prio, const char *tag) : Task(prio, tag)
{
    u16 slots;

    /* the screen fades in from black */
    flags = 0;
    timer.set(MINIGAME_FADE_FRAMES);
    new (HEAP_IWRAM, "K_FA", false) FadeTask(8, "K_FA", FADE_FROM_BLACK, MINIGAME_FADE_FRAMES);

    bestScore = STACHE_FIRST_RECORD;
    game_flag_set(FLAG_STACHE_NEW_BEST, 0);
    write_var(VAR_STACHE_BEST_SCORE, 0);

    /* the record comes from the save, but never below the first record */
    s32 best = read_var(VAR_STACHE_RECORD);
    if (best < STACHE_FIRST_RECORD)
        best = STACHE_FIRST_RECORD;

    /* the objects of the game are kept in one list: bar, mouths, stars and host */
    objs = new (HEAP_IWRAM, "K_LS", false) MiniObjList();
    window = new (HEAP_IWRAM, "K_MS", false) DialogWindow(1, 2, 23, 13);
    window->set_sound(SE_STACHE_HOST_TALK);

    pausePanel = new (HEAP_IWRAM, "K_SC", false) Scroller(8);
    pausePanel->set_pos(0, -SCREEN_HEIGHT_FIXED);
    pausePanel->step();

    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(13);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(0) | BGCNT_SCREENBASE(14) | BGCNT_TXT256x512;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    REG_BUF_BG2HOFS = REG_BUF_BG2VOFS = 0;

    /* the pictures of the game: tiles, map and palette */
    vram_load_packed(gStacheTiles, BG_TILES(0, 0));
    vram_load_packed(gStacheMap, STACHE_MAP);
    CpuFastFill(0, BG_MAP(15), BG_MAP_SIZE);

    if (gSys.gbPlayer == 1)
        vram_load_packed(gStachePalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gStachePalettes, BG_PALETTE(0));

    copy_label(gStacheLabelPlaces[gSys.lang][0], gStacheLabelPlaces[gSys.lang][1], 13, 3);
    copy_label(gStacheLabelPlaces[gSys.lang][2], gStacheLabelPlaces[gSys.lang][3], 18, 0);
    copy_label(gStacheLabelPlaces[gSys.lang][4], gStacheLabelPlaces[gSys.lang][5], 8, 0);

    sprite_load_tiles(4, SPRITE_STACHE_GAME, -1, 1);
    sprite_load_tile_map(4, SPRITE_STACHE_GAME, -1, 1);
    obj_palettes_load(4, SPRITE_STACHE_GAME, 0, 0, 0, &slots, -1);

    StacheDrawTask *drawTask = new (HEAP_IWRAM, "K_DR", false) StacheDrawTask(8, "K_DR");
    this->drawTask = drawTask;
    drawTask->parent = this;

    nextStage = STACHE_STAGE_INIT;
    stage = STACHE_STAGE_INIT;
    step = 0;
    rightIsOpen = 0;

    /* the bar and the two mouths, which sit at the side edges of the screen */
    objs->append(bar = new (HEAP_IWRAM, "K_BR", false) StacheBar(objs));
    objs->append(leftMouth = new (HEAP_IWRAM, "K_TL", false) StacheMouth(objs, 0, 128 * ONE_PIXEL, 0x80));
    objs->append(rightMouth = new (HEAP_IWRAM, "K_TR", false)
                     StacheMouth(objs, 240 * ONE_PIXEL, 128 * ONE_PIXEL, -0x80));
    scores = new (HEAP_IWRAM, "K_SC", false) StacheScores(objs, best);
    clock = new (HEAP_IWRAM, "K_TM", false) StacheClock(objs);

    /* the host starts out of view; he comes in once the door opens */
    objs->append(host = new (HEAP_IWRAM, "K_BO", false) MiniObj(STACHE_OBJ_HOST));
    host->create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_HOST, 2);
    host->pos.x = HOST_OUT_X;
    host->pos.y = HOST_Y;

    objs->append((clockStopLabel = new (HEAP_IWRAM, "K_ST", false) MiniObj(STACHE_OBJ_CLOCK_STOP)));
    clockStopLabel->create_sprite(4, SPRITE_STACHE_GAME, 0, STACHE_ANIM_CLOCK_STOP, 2);
    clockStopLabel->depth = 256;
    clockStopLabel->pos.x = 120 * ONE_PIXEL;
    clockStopLabel->pos.y = CLOCK_Y;
    clockStopLabel->sprite->hold = 1;

    objs->place_sprites(0, 0);
    spawnTime = 0;
    spawnCount = 0;
    clockStopTime = 0;
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = ALL_PALETTES;
}

StacheGame::~StacheGame()
{
    delete clock;
    delete scores;
    delete drawTask;
    delete pausePanel;
    delete window;
    delete objs;

    minigame_free_sprites();
    parent->resume();
}

/* One frame of the game: each stage does its part. At the exit the music stops and the game is removed. */
void StacheGame::run()
{
    rand_between(0, 2); /* only keeps the random numbers going */

    switch (stage)
    {
    case STACHE_STAGE_INIT:
        /* all palettes are on, then the music starts */
        gSys.palMask = -1;
        music_play(0, SONG_STACHE_SMASH, -1);
        stage = STACHE_STAGE_FADE_IN;
        break;

    case STACHE_STAGE_FADE_IN:
        /* when the fade in is over, the intro starts */
        if (timer.tick())
            stage = STACHE_STAGE_INTRO;

        break;

    case STACHE_STAGE_INTRO:
        intro();
        break;

    case STACHE_STAGE_PLAY:
        play();
        break;

    case STACHE_STAGE_RESULTS:
        results();
        break;

    case STACHE_STAGE_PAUSE:
        paused();
        break;

    case STACHE_STAGE_FADE_OUT:
        /* when the fade out is over, the game exits */
        if (timer.tick())
            stage = STACHE_STAGE_EXIT;

        break;

    case STACHE_STAGE_EXIT:
        /* the screen goes dark, the music stops and the game is deleted */
        palette_fill(0);
        music_stop(0);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        delete this;
        return;

    default:
        break;
    }

    pausePanel->apply();
}

/* One frame of the bar, the mouths and the stars. The points of a caught star go to the score; a bomb shuts
 * the open mouth, and a star that stops the clock does so for a second. */
void StacheGame::step_objs()
{
    /* the objects are visited one by one; a star may delete itself, so the next one is kept first */
    MiniObj *node = objs->head;

    while (node != NULL)
    {
        s32 points;
        MiniObj *next = node->next;

        switch (node->kind)
        {
        case STACHE_OBJ_BAR:
            ((StacheBar *)node)->step();
            break;

        case STACHE_OBJ_MOUTH:
            ((StacheMouth *)node)->step();
            break;

        case STACHE_OBJ_STAR:
            points = ((StacheStar *)node)->step(objs, bar, leftMouth, rightMouth);

            /* a star that stops the clock holds it for a second */
            if (points == gStacheStarPoints[STAR_STOPS_CLOCK])
            {
                clockStopTime += 60;
                clockStopLabel->sprite->hold = 0;
            }

            /* a star that went through scores its points */
            if (points >= 0)
            {
                if (points > 0)
                {
                    play_sound(SE_STACHE_STAR, -1);
                    scores->add(points);
                }
            }
            else
            {
                /* the bomb is counted, and the mouth that is open shuts */
                scores->add(-points);

                if (rightIsOpen == 0)
                {
                    if (leftMouth->state == MOUTH_OPEN)
                    {
                        leftMouth->state = MOUTH_CLOSING;
                        leftMouth->wobble += 16;
                        play_sound(SE_STACHE_BOMB, -1);
                    }
                }

                else
                {
                    if (rightMouth->state == MOUTH_OPEN)
                    {
                        rightMouth->state = MOUTH_CLOSING;
                        rightMouth->wobble += 16;
                        play_sound(SE_STACHE_BOMB, -1);
                    }
                }
            }

            break;
        }

        node = next;
    }

    /* the score digits roll to their new values */
    scores->step(0);
}

/* ==========================================================================
 * Intro: the door opens and the host comes in
 * ========================================================================== */

/* Before a try: the first time the host comes in and tells the rules or welcomes the player; then the mouths
 * take their places and show for a moment that they can open. */
void StacheGame::intro()
{
    switch (step)
    {
    case STACHE_INTRO_MOUTHS_RISE:
    case STACHE_INTRO_WAIT:
    case STACHE_INTRO_MOUTHS_CHEW:
    case STACHE_INTRO_LAST_WAIT:
        /* START opens the pause panel; the intro goes on when it is gone */
        if (gSys.keys[KEY_SLOT_PAD].pressed & START_BUTTON)
        {
            /* The game waits until the pause panel is gone, then goes on with this stage */
            bar->stop_sound();
            play_sound(SE_STACHE_PAUSE, -1);
            nextStage = STACHE_STAGE_INTRO;
            stage = STACHE_STAGE_PAUSE;
            pauseStep = STACHE_PAUSE_START;
            return;
        }
    }

    /* the host and the mouths run their scripts, and the ends of the bar rise */
    host->run_script();
    StacheBarEnd *end = bar->left;
    end->rise();
    end = bar->right;
    end->rise();

    bar->place();
    leftMouth->run_script();
    rightMouth->run_script();
    scores->step(0);
    clock->step(0, 0);

    /* the intro in order: the door opens, the host comes and talks, the door closes, the mouths open and
     * close */
    switch (step)
    {
    case STACHE_INTRO_SETUP:
        /* a new try: the score and the clock start again */
        clockStopTime = 0;
        scores->reset();
        clock->wind_up();

        /* the intro was seen before: the mouths rise at once, without the host */
        if ((flags & STACHE_GAME_INTRO_DONE) != 0)
        {
            /* Both mouths go to a height, in a second. */
            leftMouth->move_to(leftMouth->pos.x, MOUTH_MIDDLE, 0, 60, MOVE_STEADY);
            rightMouth->move_to(rightMouth->pos.x, MOUTH_MIDDLE, 0, 60, MOVE_STEADY);
            step = STACHE_INTRO_MOUTHS_RISE;
            break;
        }

        /* the first time: the door opens and the host comes in */
        step = STACHE_INTRO_DOOR_OPENS;
        flags |= STACHE_GAME_INTRO_DONE;

    case STACHE_INTRO_DOOR_OPENS:
        rightMouth->upperGap += 0x100;

        if (rightMouth->upperGap >= DOOR_FULL_GAP)
        {
            sprite_set_anim(host->sprite, STACHE_ANIM_HOST, 0, NULL, 0);
            host->move_to(HOST_IN_X, HOST_Y, 0, 90, MOVE_EASED);
            step = STACHE_INTRO_HOST_COMES;
        }

        break;

    case STACHE_INTRO_HOST_COMES:
        if (host->is_done())
        {
            /* the first time he welcomes the player; once a record is set he asks for START */
            if (!game_flag_get(FLAG_STACHE_RECORD_SET))
            {
                window->say(gTextStacheWelcome[gSys.lang], host->sprite->x - 8, host->sprite->y - 16, 0);
                sprite_set_anim(host->sprite, STACHE_ANIM_HOST_TALKS, 0, NULL, 0);
                step = STACHE_INTRO_WELCOME;
            }
            else
            {
                window->say(gTextStachePressStart[gSys.lang], host->sprite->x - 8, host->sprite->y - 16, 0);
                sprite_set_anim(host->sprite, STACHE_ANIM_HOST_TALKS, 0, NULL, 0);
                step = STACHE_INTRO_PRESS_START;
            }
        }

        break;

    case STACHE_INTRO_WELCOME:
        /* when his words are over, he asks for START */
        if (window->update() == 0)
        {
            window->close(0);
            window->say(gTextStachePressStart[gSys.lang], host->sprite->x - 8, host->sprite->y - 16, 0);
            sprite_set_anim(host->sprite, STACHE_ANIM_HOST_TALKS, 0, NULL, 0);
            step = STACHE_INTRO_PRESS_START;
        }

        break;

    case STACHE_INTRO_PRESS_START:
        /* when the words are over, the host walks out */
        if (window->update() == 0)
        {
            window->close(0);
            sprite_set_anim(host->sprite, STACHE_ANIM_HOST, 0, NULL, 0);
            host->move_to(HOST_OUT_X, HOST_Y, 0, 30, MOVE_EASED);
            step = STACHE_INTRO_HOST_LEAVES;
        }

        break;

    case STACHE_INTRO_HOST_LEAVES:
        if (host->is_done())
            step = STACHE_INTRO_DOOR_CLOSES;

        break;

    case STACHE_INTRO_DOOR_CLOSES:
        /* the door closes again */
        rightMouth->upperGap -= 0x100;

        if (rightMouth->upperGap <= 0)
        {
            rightMouth->upperGap = 0;

            /* Both mouths go to a height, in a second. */
            leftMouth->move_to(leftMouth->pos.x, MOUTH_MIDDLE, 0, 60, MOVE_STEADY);
            rightMouth->move_to(rightMouth->pos.x, MOUTH_MIDDLE, 0, 60, MOVE_STEADY);
            step = STACHE_INTRO_MOUTHS_RISE;
        }

        break;

    case STACHE_INTRO_MOUTHS_RISE:
        if (leftMouth->is_done())
        {
            leftMouth->wait(30);
            step = STACHE_INTRO_WAIT;
        }

        break;

    case STACHE_INTRO_WAIT:
        if (leftMouth->is_done())
        {
            step = STACHE_INTRO_MOUTHS_CHEW;
            leftMouth->wait(64);
        }

        break;

    case STACHE_INTRO_MOUTHS_CHEW:
        if (leftMouth->is_done())
        {
            step = STACHE_INTRO_LAST_WAIT;
            leftMouth->wait(30);
            leftMouth->upperGap = leftMouth->lowerGap = rightMouth->upperGap = rightMouth->lowerGap = 0;
        }
        else
        {
            /* the gap of the mouths follows a sine wave: they open and close */
            leftMouth->upperGap = leftMouth->lowerGap = rightMouth->upperGap = rightMouth->lowerGap =
                __builtin_abs(gSineTable[(leftMouth->time * 4) & 0xFF] / 64 * 16);
        }

        break;

    case STACHE_INTRO_LAST_WAIT:
        if (leftMouth->is_done())
        {
            stage = STACHE_STAGE_PLAY;
            step = STACHE_PLAY_SETUP;
        }

        break;
    }

    /* the mouths are placed, then the objects and the sprite animations step */
    leftMouth->place();
    rightMouth->place();
    objs->place_sprites(0, 0);
    sprites_step_anims();
}

/* ==========================================================================
 * A try: the stars fall and the mouths open in turn
 * ========================================================================== */

/* A try: stars rain down, and the mouths open in turn, the next one once a bomb has shut the other. It is
 * over when the clock is and both mouths have closed. */
void StacheGame::play()
{
    if (gSys.keys[KEY_SLOT_PAD].pressed & START_BUTTON)
    {
        /* The game waits until the pause panel is gone, then goes on with this stage */
        bar->stop_sound();
        play_sound(SE_STACHE_PAUSE, -1);
        nextStage = STACHE_STAGE_PLAY;
        stage = STACHE_STAGE_PAUSE;
        pauseStep = STACHE_PAUSE_START;
        return;
    }

    /* the stars rain down and the mouths open in turn while the clock runs */
    switch (step)
    {
    case STACHE_PLAY_SETUP:
        step = STACHE_PLAY_RUN;
        rightIsOpen = 0;
        break;

    case STACHE_PLAY_RUN:
        /* at most 16 stars on the screen, a new one every four frames */
        if (objs->count_kind(STACHE_OBJ_STAR) < 16)
        {
            spawnTime++;
            if ((spawnTime & 3) == 0)
            {
                s32 kind = STAR_ONE_POINT;

                /* in each round of 16 stars: 3 and 11 are worth three points, 7 stops the clock, 15 is a
                 * bomb */
                switch (spawnCount)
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

                if (++spawnCount >= 16)
                    spawnCount = 0;

                objs->append(new (HEAP_IWRAM, "K_TA", false) StacheStar(kind));
            }
        }

        /* when both mouths are shut, the next one opens; they take turns */
        if (leftMouth->is_closed() && rightMouth->is_closed())
        {
            if (rightIsOpen == 0)
            {
                rightMouth->state = MOUTH_OPENING;
                rightIsOpen = 1;
                play_sound(SE_STACHE_MOUTH_OPENS, -1);
            }
            else
            {
                leftMouth->state = MOUTH_OPENING;
                rightIsOpen = 0;
                play_sound(SE_STACHE_MOUTH_OPENS, -1);
            }
        }

        /* the clock has run out: both mouths close, then the results come */
        if (clock->is_done())
        {
            step = STACHE_PLAY_CLOSE_MOUTHS;
            leftMouth->state = MOUTH_CLOSING;
            rightMouth->state = MOUTH_CLOSING;
        }

        break;

    case STACHE_PLAY_CLOSE_MOUTHS:
        if (leftMouth->is_closed() && rightMouth->is_closed())
        {
            step = STACHE_RESULTS_SETUP;
            stage = STACHE_STAGE_RESULTS;
        }

        break;
    }

    /* the bar, the mouths and the stars move */
    step_objs();

    /* while a star holds the clock, the stop time runs down */
    if (clockStopTime != 0)
    {
        clockStopTime--;
        clock->step(0, 0);

        if (clockStopTime == 0)
        {
            sprite_set_anim(clockStopLabel->sprite, STACHE_ANIM_CLOCK_STOP, 0, NULL, 0);
            clockStopLabel->sprite->hold = 1;
        }
    }
    else
    {
        clock->step(0, 1);
    }

    objs->place_sprites(0, 0);
    sprites_step_anims();
}

/* ==========================================================================
 * Results: the last stars, the host and the score
 * ========================================================================== */

/* After a try: the stars that are left still count, and when they are gone the host tells how it went and
 * asks whether to play again. */
void StacheGame::results()
{
    /* the host, the mouths and the bar move on: the left end falls, the right one rises */
    host->run_script();
    leftMouth->run_script();
    rightMouth->run_script();
    StacheBarEnd *end = bar->left;
    end->fall();

    end = bar->right;
    end->rise();
    bar->place();
    s32 starCount = 0;

    /* every star that is left still counts; its points go to the score */
    MiniObj *node = objs->head;
    while (node != NULL)
    {
        MiniObj *next = node->next;

        if (node->kind == STACHE_OBJ_STAR)
        {
            starCount++;
            s32 points = ((StacheStar *)node)->step(objs, bar, leftMouth, rightMouth);
            points = abs(points);
            scores->add(points);
        }

        node = next;
    }

    scores->step(0);

    /* the results in order: the mouths sink, the host comes, and he asks whether to play again */
    switch (step)
    {
    case STACHE_RESULTS_SETUP:
        /* the clock stops for good and the bar starts to sound */
        clockStopTime = 0;
        sprite_set_anim(clockStopLabel->sprite, STACHE_ANIM_CLOCK_STOP, 0, NULL, 0);
        clockStopLabel->sprite->hold = 1;
        bar->start_sound();

        /* Both mouths go to a height, in a second. */
        leftMouth->move_to(leftMouth->pos.x, MOUTH_BOTTOM, 0, 60, MOVE_STEADY);
        rightMouth->move_to(rightMouth->pos.x, MOUTH_BOTTOM, 0, 60, MOVE_STEADY);
        step = STACHE_RESULTS_MOUTHS_SINK;
        break;

    case STACHE_RESULTS_MOUTHS_SINK:
        /* the mouths are down: the bar goes quiet, then the game waits a moment */
        if (leftMouth->is_done())
        {
            bar->stop_sound();
            leftMouth->wait(60);
            step = STACHE_RESULTS_LAST_STARS;
        }

        break;

    case STACHE_RESULTS_LAST_STARS:
        if (leftMouth->is_done() && starCount == 0)
            step = STACHE_RESULTS_DOOR_OPENS;

        break;

    case STACHE_RESULTS_DOOR_OPENS:
        rightMouth->upperGap += 0x100;

        if (rightMouth->upperGap >= DOOR_FULL_GAP)
        {
            sprite_set_anim(host->sprite, STACHE_ANIM_HOST, 0, NULL, 0);
            host->move_to(HOST_IN_X, HOST_Y, 0, 90, MOVE_EASED);
            step = STACHE_RESULTS_HOST_COMES;
        }

        break;

    case STACHE_RESULTS_HOST_COMES:
        if (host->is_done())
        {
            /* a score above the best so far is a new best */
            if (bestScore < scores->counters[SCORE_NOW].value)
            {
                bestScore = scores->counters[SCORE_NOW].value;
                write_var(VAR_STACHE_BEST_SCORE, bestScore);
                game_flag_set(FLAG_STACHE_NEW_BEST, 1);
            }

            /* a new record is saved; the first one gets congratulations, later ones a high score text */
            if (scores->newBest != 0)
            {
                write_var(VAR_STACHE_RECORD, scores->counters[SCORE_BEST].value);

                if (!game_flag_get(FLAG_STACHE_RECORD_SET))
                {
                    game_flag_set(FLAG_STACHE_RECORD_SET, 1);
                    window->say(gTextStacheCongratulations[gSys.lang], host->sprite->x - 8,
                                host->sprite->y - 16, 0);
                    sprite_set_anim(host->sprite, STACHE_ANIM_HOST_TALKS, 0, NULL, 0);
                    step = STACHE_RESULTS_LAST_TEXT;
                }
                else
                {
                    window->say(gTextStacheHighScore[gSys.lang], host->sprite->x - 8, host->sprite->y - 16,
                                0);
                    sprite_set_anim(host->sprite, STACHE_ANIM_HOST_TALKS, 0, NULL, 0);
                    step = STACHE_RESULTS_ASK_AGAIN;
                }
            }
            else
            {
                /* no new record: the host asks whether to play again */
                window->say(gTextStacheAskAgain[gSys.lang], host->sprite->x - 8, host->sprite->y - 16, 0);
                sprite_set_anim(host->sprite, STACHE_ANIM_HOST_TALKS, 0, NULL, 0);
                step = STACHE_RESULTS_ASK_AGAIN;
            }
        }

        break;

    case STACHE_RESULTS_ASK_AGAIN:
        /* the answer: YES starts another try, NO or CANCEL says goodbye */
        switch (window->update())
        {
        case DIALOG_YES:
            window->close(0);
            sprite_set_anim(host->sprite, STACHE_ANIM_HOST, 0, NULL, 0);
            host->move_to(HOST_OUT_X, HOST_Y, 0, 30, MOVE_EASED);
            step = STACHE_RESULTS_HOST_LEAVES;
            break;

        case DIALOG_NO:
        case DIALOG_CANCEL:
            sprite_set_anim(host->sprite, STACHE_ANIM_HOST_TALKS, 0, NULL, 0);
            window->close(0);
            window->say(gTextStacheGoodbye[gSys.lang], host->sprite->x - 8, host->sprite->y - 16, 0);
            step = STACHE_RESULTS_LAST_TEXT;
            break;
        }

        break;

    case STACHE_RESULTS_LAST_TEXT:
        /* when the last words are said, the screen fades to black */
        if (window->update() == 0)
        {
            window->close(0);
            timer.set(MINIGAME_FADE_FRAMES);
            new (HEAP_IWRAM, "K_FA", false) FadeTask(8, "K_FA", FADE_TO_BLACK, MINIGAME_FADE_FRAMES);
            stage = STACHE_STAGE_FADE_OUT;
        }

        break;

    case STACHE_RESULTS_HOST_LEAVES:
        if (host->is_done())
            step = STACHE_RESULTS_DOOR_CLOSES;

        break;

    case STACHE_RESULTS_DOOR_CLOSES:
        /* the door closes, and the intro starts again for the next try */
        rightMouth->upperGap -= 0x100;

        if (rightMouth->upperGap <= 0)
        {
            rightMouth->upperGap = 0;
            step = STACHE_INTRO_SETUP;
            stage = STACHE_STAGE_INTRO;
        }

        break;
    }

    leftMouth->place();
    rightMouth->place();
    objs->place_sprites(0, 0);
    sprites_step_anims();
}

/* ==========================================================================
 * Pause: the panel slides in and out
 * ========================================================================== */

/* The pause: the panel slides in, START sends it away again, then the game goes on with nextStage. */
void StacheGame::paused()
{
    switch (pauseStep)
    {
    case STACHE_PAUSE_START:
        /* the pause panel slides in */
        pausePanel->scroll_to(0, 0, 20, 0);
        pauseStep++;
        break;

    case STACHE_PAUSE_PANEL_COMES:
        if (pausePanel->is_idle())
            pauseStep++;

        break;

    case STACHE_PAUSE_WAIT:
        /* START sends the panel away again */
        if (gSys.keys[KEY_SLOT_PAD].pressed & START_BUTTON)
        {
            play_sound(SE_STACHE_PAUSE, -1);
            pausePanel->scroll_to(0, -SCREEN_HEIGHT_FIXED, 20, 0);
            pauseStep++;
        }

        break;

    case STACHE_PAUSE_PANEL_LEAVES:
        /* when the panel is gone, the game goes on with the next stage */
        if (pausePanel->is_idle())
            stage = nextStage;

        break;
    }

    pausePanel->step();
}

/* Draws the sprites of the frame: sorts them, then writes them to the OAM buffer. */
void StacheDrawTask::run()
{
    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    gSys.oamCur = gWriteOamNodes(gObjLists.oamNodes, gSys.oamCur);
}
