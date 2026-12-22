/* Stack minigame: stacking parts, spread and chase states, and the stage object with its
 * counter. */

#include "global.h"
#include "struct/lang_text.h"
#include "struct/obj_list.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "minigame/stack_game.h"
#include "actor/tween_groups.h"
#include "system/agb_main.h"
#include "stack_arg.h"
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

extern const u8 gHeapTagGroupChild[];
void obj_setup_slot(struct MiniObj *obj, u32 x, u32 y, u32 z, u32 offset, SlotFlagArg flag);

/* A two-digit counter of digit sprites (obj_update_anim_pair): the value counts down one a
 * second, and each digit sprite rolls down to its new digit. */
struct Countdown
{
    struct MiniObj *digits[2]; /* tens and ones digit sprites */
    s32 shown[2];  /* digit each sprite shows */
    s32 prev[2];   /* digit it showed before */
    s32 value;
    s32 frames;    /* frames into the current second */
};

/* Counts the clock down when tick is set (a second every 60 frames), then shows the seconds: with snap
   both digits at once, otherwise each digit that differs rolls down to the next one. */
void obj_update_anim_pair(struct Countdown *obj, u8 snap, u8 tick)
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
            obj_load_record(obj->digits[i]->sprite, digit[i] + 0x1B, 0, NULL, 0);
            obj_set_fields_18(obj->digits[i], obj->digits[i]->pos.x, 0x3000, 0);
        }
    }
    else
    {
        for (i = 0; i < 2; i++)
        {
            if (obj_is_done(obj->digits[i]))
            {
                if (obj->shown[i] != digit[i])
                {
                    obj->prev[i] = obj->shown[i];
                    if (--obj->shown[i] < 0)
                        obj->shown[i] = 9;
                    obj_load_record(obj->digits[i]->sprite, obj->shown[i] + 0x1B, 0, NULL, 0);
                    obj_set_fields_18(obj->digits[i], obj->digits[i]->pos.x, 0x2000, 0);
                    obj_setup_slot(obj->digits[i], obj->digits[i]->pos.x, 0x3000, 0, 6, (u8)1);
                }
            }
            else
                obj_script_step(obj->digits[i]);
        }
    }
}

/* One three-digit number of a ScorePanel */
struct ScoreCounter
{
    s32 value;
    s32 shown[3]; /* digit each sprite shows */
    s32 prev[3];  /* digit it showed before */
};

/* Two three-digit numbers of digit sprites (obj_create_group, obj_place_children): each digit
 * sprite rolls up to its new digit. */
struct ScorePanel
{
    struct MiniObj *digits[2][3]; /* hundreds, tens and ones digit sprites of each number */
    struct ScoreCounter counters[2]; /* SCORE_* */
    u32 newBest;
};

/* ScorePanel.counters */
#define SCORE_NOW 0
#define SCORE_BEST 1
#define SCORE_MAX 999

/* Makes the score panel: three digits for the score (at 0) and three for the best score, all added to the
   list. */
struct ScorePanel *obj_create_group(struct ScorePanel *obj, struct MiniObjList *list, u32 best)
{
    s32 i;
    struct MiniObj **row;
    struct MiniObj **pa;
    struct MiniObj **pb;

    for (i = 0; i < 3; i++)
    {
        pa = &obj->digits[0][i];
        *pa = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagGroupChild, 0), 8);
        list_insert(list, *pa);
        obj_create_sprite_10(*pa, 4, 0x5007, 0, 0x11, 3);
        row = obj->digits[1];
        pb = &row[i];
        *pb = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagGroupChild, 0), 8);
        list_insert(list, *pb);
        obj_create_sprite_10(*pb, 4, 0x5007, 0, 0x11, 3);
        obj->digits[0][i]->pos.x = (i << 12) + 0x4000;
        obj->digits[0][i]->pos.y = 0x1800;
        obj->digits[1][i]->pos.x = (i << 12) + 0x9000;
        obj->digits[1][i]->pos.y = 0x1800;
    }
    obj->counters[SCORE_BEST].value = best;
    obj_clear_class_flag50(obj);
    obj_place_children(obj, 1);
    return obj;
}

/* Shows the score and the best score: with flag set all digits at once, otherwise each digit that differs
   rolls up to the next one. */
void obj_place_children(struct ScorePanel *obj, u8 flag)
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
            obj_load_record(obj->digits[0][i]->sprite, digitsA[i] + 0x11, 0, NULL, 0);
            obj_set_fields_18(obj->digits[0][i], obj->digits[0][i]->pos.x, 0x1800, 0);
            obj->counters[1].shown[i] = obj->counters[1].prev[i] = digitsB[i];
            obj_load_record(obj->digits[1][i]->sprite, digitsB[i] + 0x11, 0, NULL, 0);
            obj_set_fields_18(obj->digits[1][i], obj->digits[1][i]->pos.x, 0x1800, 0);
        }
    }
    else
    {
        for (i = 0; i < 3; i++)
        {
            if (obj_is_done(obj->digits[0][i]))
            {
                if (obj->counters[0].shown[i] != digitsA[i])
                {
                    obj->counters[0].prev[i] = obj->counters[0].shown[i];
                    if (++obj->counters[0].shown[i] > 9)
                        obj->counters[0].shown[i] = 0;
                    obj_load_record(obj->digits[0][i]->sprite, obj->counters[0].shown[i] + 0x11, 0, NULL, 0);
                    obj_set_fields_18(obj->digits[0][i], obj->digits[0][i]->pos.x, 0x800, 0);
                    obj_setup_slot(obj->digits[0][i], obj->digits[0][i]->pos.x, 0x1800, 0, 6, (u8)1);
                }
            }
            else
                obj_script_step(obj->digits[0][i]);
            if (obj_is_done(obj->digits[1][i]))
            {
                if (obj->counters[1].shown[i] != digitsB[i])
                {
                    obj->counters[1].prev[i] = obj->counters[1].shown[i];
                    if (++obj->counters[1].shown[i] > 9)
                        obj->counters[1].shown[i] = 0;
                    obj_load_record(obj->digits[1][i]->sprite, obj->counters[1].shown[i] + 0x11, 0, NULL, 0);
                    obj_set_fields_18(obj->digits[1][i], obj->digits[1][i]->pos.x, 0x800, 0);
                    obj_setup_slot(obj->digits[1][i], obj->digits[1][i]->pos.x, 0x1800, 0, 6, (u8)1);
                }
            }
            else
                obj_script_step(obj->digits[1][i]);
        }
    }
}

extern const struct MiniObjClass gStackClass[];
extern const u8 gHeapTagStackPart1[];
extern const u8 gHeapTagStackPart2[];
extern const u8 gHeapTagStackPart3[];
extern const u8 gHeapTagAnimTaskData[];

/* The two ends of the bar: A and B thrust one of them up each, it drops again on its own. */
struct BarEnd
{
    struct MiniObj base;
    s32 unk6C;
    s32 speed; /* added to the height each frame */
    s32 x;
    s32 y; /* bounces (at half the speed) between BAR_TOP and BAR_BOTTOM */
};

#define BAR_TOP 0x5800
#define BAR_BOTTOM 0x7800

/* The bar the balls bounce off (obj_chase_step), from (x1, y1) to (x2, y2) */
struct Bar
{
    struct MiniObj base;
    struct BarEnd *left;  /* B */
    struct BarEnd *right; /* A */
    s32 x1;
    s32 y1;
    s32 x2;
    s32 y2;
    s32 angle;
    s32 soundOn; /* the thrust sound is playing */
};

/* Catcher.state */
enum CatcherState
{
    CATCHER_OPEN,
    CATCHER_CLOSED,
    CATCHER_OPENING,
    CATCHER_CLOSING
};

#define CATCHER_FULL_GAP 0x1800

/* A mouth on the left or right border that moves up and down and catches balls while it is open */
struct Catcher
{
    struct MiniObj base;
    struct MiniObj *upper;
    struct MiniObj *lower;
    struct MiniObj *side;
    s32 state;    /* enum CatcherState */
    s32 unk7C;
    s32 ySpeed;   /* turns round at 0x4000 and 0x8000 */
    s32 upperGap; /* how far the upper part sits above y */
    s32 lowerGap; /* how far the lower part sits below y */
    s32 wobble;   /* phase of the side part's wobble, 0: still */
};

/* Ball.kind: what it is worth is in gChaseReturnTable */
#define BALL_KIND_BONUS_TIME 2

/* Ball.state */
enum BallState
{
    BALL_FALLING,
    BALL_IN_LEFT,
    BALL_IN_RIGHT
};

/* A ball that falls into the screen from above (MiniObj kind 6), bounces off the bar and the walls
 * and drops into a catcher */
struct Ball
{
    struct MiniObj base;
    s32 speedX;
    s32 speedY;
    s32 kind;
    s32 state; /* enum BallState */
    s32 radius;
};

/* MiniObj.kind of the objects of this game that are stepped each frame */
enum StackObjKind
{
    STACK_OBJ_BAR = 0,
    STACK_OBJ_BAR_END = 1,
    STACK_OBJ_CATCHER = 2,
    STACK_OBJ_BALL = 6
};

/* The minigame: the player tilts and lifts the bar to bounce the falling balls into the catchers
 * at both borders until the time is up. */
struct StackGame
{
    struct Task task;
    struct MiniObjList *objs;
    struct MiniDrawTask *drawTask;
    u8 filler24[0x28 - 0x24];
    struct DialogWindow *window;
    struct Bar *bar;
    struct Catcher *leftCatcher;
    struct Catcher *rightCatcher;
    struct ScorePanel *scores;
    struct Countdown *timeLeft;
    struct Scroller *pausePanel;
    struct MiniObj *host;       /* comes in to say the texts */
    struct MiniObj *bonusLabel; /* shows while the countdown stands still */
    struct Timer timer;         /* of the fades */
    s32 bestScore;              /* since the minigame was entered */
    s32 stage;                  /* enum StackGameStage */
    s32 nextStage;              /* after the pause */
    s32 step;                   /* within the stage */
    s32 rightIsOpen;            /* the catcher that is open: 0 left, 1 right */
    s32 bonusTime;              /* frames the countdown still stands still */
    u16 pauseStep;
    u16 spawnTime;              /* a ball every fourth frame */
    u16 spawnCount;             /* 0..15: which kind the next ball is */
    u16 flags;                  /* STACK_GAME_* */
};

/* StackGame.flags */
#define STACK_GAME_INTRO_DONE 1

/* StackGame.stage */
enum StackGameStage
{
    STACK_STAGE_INIT,     /* reload palettes, start the music */
    STACK_STAGE_FADE_IN,  /* wait for the timer */
    STACK_STAGE_INTRO,    /* obj_step_stage2: the catchers move into place, instructions text */
    STACK_STAGE_PLAY,     /* obj_spawn_phase: balls fall until the time runs out */
    STACK_STAGE_RESULTS,  /* obj_step_stage4: count the last balls, show the score */
    STACK_STAGE_PAUSE,    /* obj_tween_state: pause panel, Start returns to nextStage */
    STACK_STAGE_FADE_OUT, /* wait for the timer */
    STACK_STAGE_EXIT,     /* clear the screen, stop the music, destroy the object */
};

/* the minigame's music track, played on song slot 0 */
#define STACK_GAME_SONG 5

extern const s8 gChaseReturnTable[];

static inline u32 sys_lang(void)
{
    return gSys.lang;
}

/* obj_set_flag88_slot97, inline */
static inline void flag88_slot97_set(struct Bar *bar)
{
    if (bar->soundOn == 0)
    {
        bar->soundOn = 1;
        set_slot_value(0x97, -1);
    }
}

/* obj_clear_flag88_slot97, inline */
static inline void flag88_slot97_clear(struct Bar *bar)
{
    if (bar->soundOn != 0)
    {
        bar->soundOn = 0;
        sound_stop_song(0x97);
    }
}

/* obj_flag78_test, inline */
static inline u32 stack_part_idle(struct Catcher *catcher)
{
    if (catcher->state == CATCHER_CLOSED)
    {
        return 1;
    }
    return 0;
}

extern const struct MiniObjClass gParticleClass[];
extern const s8 gPuffBaseTable[];

/* init_vt_08cdec08, inline */
static inline struct Ball *puff_init(struct Ball *ball, u32 kind)
{
    obj_init_big(&ball->base, 6);
    ball->base.vtable = gParticleClass;
    ball->kind = kind;
    ball->state = BALL_FALLING;
    obj_create_sprite_10(&ball->base, 4, 0x5007, 0, kind + 5, 2);
    ball->radius = (s32)gPuffBaseTable[ball->kind] << 8;
    ball->base.pos.x = rand_scaled(0x58, 0x98) << 8;
    ball->base.pos.y = 0xFFFFF800;
    ball->base.pos.z = 0;
    ball->speedX = rand_scaled(0xFFFFFF00, 0x100);
    ball->speedY = 0;
    return ball;
}

/* obj_both_children_done, inline */
static inline u32 anim_pair_done(struct Countdown *countdown)
{
    if (countdown->value == 0 && (u8)obj_is_done(countdown->digits[0]) &&
        (u8)obj_is_done(countdown->digits[1]))
        return 1;
    return 0;
}

extern const struct MiniObjClass gPairClass[];
extern const struct MiniObjClass gPairPartClass[];
extern const u8 gHeapTagPairPart[];
extern const u8 gHeapTagPairPartB[];

/* init_vt_08cdec38, inline */
static inline struct BarEnd *pair_part_init(struct BarEnd *end, u32 frame, s32 x)
{
    obj_init_big(&end->base, 1);
    end->base.vtable = gPairPartClass;
    obj_create_sprite_10(&end->base, 4, 0x5007, 0, frame, 2);
    end->speed = 0;
    end->unk6C = 0;
    end->x = x;
    end->y = BAR_BOTTOM;
    return end;
}

/* Makes the bar and its two ends and adds the ends to the list. */
struct Bar *obj_create_pair_children(struct Bar *bar, struct MiniObjList *list)
{
    obj_init_big(&bar->base, 0);
    bar->base.vtable = gPairClass;
    bar->left = pair_part_init(heap_alloc2(0x7C, 0, gHeapTagPairPart, 0), 1, 0x5000);
    list_insert(list, &bar->left->base);
    bar->right = pair_part_init(heap_alloc2(0x7C, 0, gHeapTagPairPartB, 0), 0, 0xA000);
    list_insert(list, &bar->right->base);
    obj_create_sprite_10(&bar->base, 4, 0x5007, 0, 2, 2);
    bar->y1 = 0;
    bar->x1 = 0;
    bar->y2 = 0;
    bar->x2 = 0;
    bar->soundOn = 0;
    obj_aim_children(bar);
    return bar;
}

/* One frame of the bar: B thrusts the left end up and A the right one, an end that is let go drops again.
   The thrust sound plays while either is held. */
void obj_step_child_speeds(struct Bar *bar)
{
    struct BarEnd *end;
    s32 speed;

    if (gSys.keys[0].held & B_BUTTON)
    {
        end = bar->left;
        speed = end->speed + 0x20;
        end->speed = speed;
        if (speed > 0x100)
            end->speed = 0x100;
        obj_step_bounce(end);
    }
    else
    {
        end = bar->left;
        speed = end->speed - 0x20;
        end->speed = speed;
        if (speed < -0x200)
            end->speed = -0x200;
        obj_step_bounce(end);
    }

    if (gSys.keys[0].held & A_BUTTON)
    {
        end = bar->right;
        speed = end->speed + 0x20;
        end->speed = speed;
        if (speed > 0x100)
            end->speed = 0x100;
        obj_step_bounce(end);
    }
    else
    {
        end = bar->right;
        speed = end->speed - 0x20;
        end->speed = speed;
        if (speed < -0x200)
            end->speed = -0x200;
        obj_step_bounce(end);
    }

    if (gSys.keys[0].held & (A_BUTTON | B_BUTTON))
        obj_set_flag88_slot97(bar);
    else
        obj_clear_flag88_slot97(bar);
    obj_aim_children(bar);
}

/* Lays the bar through its two ends: the middle between them, the angle for the sprite, and the line the
   balls bounce off, 64 px to either side of the middle. */
void obj_aim_children(struct Bar *bar)
{
    s32 dx, dy, len;

    dx = bar->right->x - bar->left->x;
    dy = bar->right->y - bar->left->y;
    bar->angle = -(u16)arc_tan2((s16)(dx >> 8), (s16)(dy >> 8));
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
struct Catcher *obj_create_stack(struct Catcher *catcher, struct MiniObjList *list, s32 x, s32 y, s32 yStep)
{
    struct Sprite *upperSprite;
    struct Sprite *lowerSprite;

    obj_init_big(&catcher->base, 2);
    catcher->base.vtable = gStackClass;
    catcher->upper = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagStackPart1, 0), 3);
    list_insert(list, catcher->upper);
    obj_create_sprite_10(catcher->upper, 4, 0x5007, 0, 3, 2);
    catcher->lower = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagStackPart2, 0), 4);
    list_insert(list, catcher->lower);
    obj_create_sprite_10(catcher->lower, 4, 0x5007, 0, 4, 2);
    catcher->side = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagStackPart3, 0), 5);
    list_insert(list, catcher->side);
    if (x > 0x7800)
    {
        upperSprite = catcher->upper->sprite;
        lowerSprite = catcher->lower->sprite;
        lowerSprite->oam.bits.flipX = 1;
        upperSprite->oam.bits.flipX = 1;
        obj_create_sprite_10(catcher->side, 4, 0x5007, 0, 0xC, 2);
    }
    else
    {
        obj_create_sprite_10(catcher->side, 4, 0x5007, 0, 9, 2);
    }
    catcher->base.pos.x = x;
    catcher->base.pos.y = y;
    catcher->unk7C = 0;
    catcher->ySpeed = yStep;
    catcher->upperGap = 0;
    catcher->lowerGap = 0;
    catcher->state = CATCHER_CLOSED;
    catcher->wobble = 0;
    obj_sync_children_pos(catcher);
    return catcher;
}

/* One frame of a catcher: it moves up and down between 0x4000 and 0x8000, and its mouth opens or closes by
   one pixel a frame. */
void obj_move_child_step(struct Catcher *catcher)
{
    s32 *ySpeed = &catcher->ySpeed;
    s32 gap;
    s32 nextState;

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

    if (catcher->state == CATCHER_OPENING)
        goto spread;
    if (catcher->state <= CATCHER_OPENING)
        goto sync;
    if (catcher->state == CATCHER_CLOSING)
        goto close;
    goto sync;

spread:
    gap = catcher->upperGap + 0x100;
    catcher->upperGap = gap;
    catcher->lowerGap = gap;
    if (catcher->upperGap <= CATCHER_FULL_GAP)
        goto sync;
    catcher->lowerGap = CATCHER_FULL_GAP;
    catcher->upperGap = CATCHER_FULL_GAP;
    nextState = CATCHER_OPEN;
    goto store;

close:
    gap = catcher->upperGap - 0x100;
    catcher->upperGap = gap;
    catcher->lowerGap = gap;
    if (catcher->upperGap >= 0)
        goto sync;
    catcher->lowerGap = 0;
    catcher->upperGap = 0;
    nextState = CATCHER_CLOSED;

store:
    catcher->state = nextState;

sync:
    obj_sync_children_pos(catcher);
}

/* Places the parts of a catcher. The side part sits 40 px behind it, on the side of the border, and moves
   by half a sine wave while it wobbles. */
void obj_sync_children_pos(struct Catcher *catcher)
{
    s32 phase;
    s32 offset;
    s32 sideX;
    struct Sprite *upperSprite;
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

    upperSprite = catcher->upper->sprite;
    if (upperSprite->oam.bits.flipX)
    {
        offset = gSineTable[*(u8 *)&catcher->wobble];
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
        offset = gSineTable[*(u8 *)&catcher->wobble];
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
s32 obj_chase_step(struct Ball *ball, struct MiniObjList *list, struct Bar *bar, struct Catcher *left,
                   struct Catcher *right)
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
    case BALL_FALLING:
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
                    ball->state = BALL_IN_LEFT;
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
                    ball->state = BALL_IN_RIGHT;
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
    case BALL_IN_LEFT:
        if (ball->radius + ny > left->lower->pos.y)
        {
            ball->speedY = -ball->speedY >> 1;
            ny = ball->base.pos.y + ball->speedY;
        }
        ball->base.pos.x = nx;
        ball->base.pos.y = ny;
        break;
    case BALL_IN_RIGHT:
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
    case BALL_FALLING:
    {
        s32 y = ball->base.pos.y;

        r = ball->radius;
        if (y - r > 0xA000)
        {
            obj_list_unlink(list, &ball->base);
            if (ball != NULL)
                MINI_OBJ_DELETE(&ball->base);
        }
        break;
    }
    case BALL_IN_LEFT:
    case BALL_IN_RIGHT:
        /* off the bottom, or off the left or right edge (dot holds x here) */
        if (ball->base.pos.y - ball->radius > 0xA000 || (dot = ball->base.pos.x) + (r = ball->radius) < 0 ||
            (r = dot - r) > 0xF000)
        {
            kind = ball->kind;
            obj_list_unlink(list, &ball->base);
            if (ball != NULL)
                MINI_OBJ_DELETE(&ball->base);
            return gChaseReturnTable[kind];
        }
        break;
    }
    return 0;
}

extern const u8 gStageClass[];
extern const u8 gHeapTagListBlock[];
extern const u8 gHeapTagWindow08217bbc[];
extern const u8 gHeapTagTween[];
extern const u8 gScoreLabelsMultilangMarioLuigiFaces[];
extern const u8 gRingSceneScreenMap6800[];
extern const u8 gUnidentifiedDitherStrip08219e45[];
extern const u8 gUnidentifiedDitherStrip08219d34[];
extern const u16 gTileSetSourceByLang[][6];
extern const u8 gHeapTagTaskPart[];
extern const u8 gPartClass[];
extern const u8 gHeapTagPairChildren[];
extern const u8 gHeapTagStackA[];
extern const u8 gHeapTagStackB[];
extern const u8 gHeapTagPair[];
extern const u8 gHeapTagSceneBlock[];
extern const u8 gHeapTagSpriteA[];
extern const u8 gHeapTagSpriteB[];

/* copies a 4x2 block of language-dependent tiles (tile column x, row y of the map at 0x06006800)
 * to entry dstOff of the same map */
static inline void copy_lang_tiles(u32 x, u32 y, u32 dstOff)
{
    u16 *map = (u16 *)0x06006800;
    u16 *src = (u16 *)(y * 64 + (x * 2 + (u32)map));

    map += dstOff;
    map[0] = src[0];
    map[1] = src[1];
    map[2] = src[2];
    map[3] = src[3];
    map[32] = src[32];
    map[33] = src[33];
    map[34] = src[34];
    map[35] = src[35];
}

struct StackGame *obj_scene_init(struct StackGame *game, u8 prio, u8 *data)
{
    s32 best;
    u32 slots;
    s32 i;
    struct MiniObjList *list;
    struct Countdown *countdown;
    struct MiniObj *child;
    struct MiniDrawTask *drawTask;
    u16 *reg;
    u16 winPrio;
    task_insert(&game->task, prio, data);
    game->task.vtable = gStageClass;
    timer_init_default(&game->timer);
    game->flags = 0;
    timer_set(&game->timer, 0x20);
    anim_task_start(heap_alloc2(0x24, 0, gHeapTagAnimTaskData, 0), 8, gHeapTagAnimTaskData, 0, 0x20);
    game->bestScore = 200;
    tween_groups_set_flag_bit(0x1ED, 0);
    write_var(0x1CDD, 0);
    best = (u16)read_var(0x1CE3);
    if (best < 200)
    {
        best = 200;
    }
    game->objs = obj_init_empty(heap_alloc2(0x10, 0, gHeapTagListBlock, 0));
    game->window = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagWindow08217bbc, 0), 1, 2, 0x17, 0xD);
    winPrio = 0x70;
    game->window->soundId = winPrio;
    game->pausePanel = obj_clear(heap_alloc2(0x30, 0, gHeapTagTween, 0), 8);
    obj_set_pos(game->pausePanel, 0, -0xA000);
    obj_tween_step(game->pausePanel);
    reg = (u16 *)(&gBg2CntShadow);
    *reg = 0xD02;
    reg++;
    *reg = 0x8E00;
    reg -= 7;
    *reg = 0x1E40;
    reg += 12;
    *((vu16 *)reg) = (gBg2VOfsShadow = 0);
    vram_load_packed(gScoreLabelsMultilangMarioLuigiFaces, (void *)0x06000000);
    vram_load_packed(gRingSceneScreenMap6800, (void *)0x06006800);
    CpuFastFill(0, (void *)0x06007800, 0x800);
    if (gSys.gbPlayer == 1)
    {
        vram_load_packed(gUnidentifiedDitherStrip08219e45, reg = (u16 *)gBgPaletteShadow);
    }
    else
    {
        vram_load_packed(gUnidentifiedDitherStrip08219d34, reg = (u16 *)gBgPaletteShadow);
    }
    copy_lang_tiles(gTileSetSourceByLang[sys_lang()][0], gTileSetSourceByLang[sys_lang()][1], 0x6D);
    copy_lang_tiles(gTileSetSourceByLang[sys_lang()][2], gTileSetSourceByLang[sys_lang()][3], 0x12);
    copy_lang_tiles(gTileSetSourceByLang[sys_lang()][4], gTileSetSourceByLang[sys_lang()][5], 0x8);
    lookup_or_alloc_13b4(4, 0x5007, -1, 1);
    lookup_or_alloc_14b8(4, 0x5007, -1, 1);
    find_or_alloc_obj_slots(4, 0x5007, 0, 0, 0, &slots, -1);
    drawTask = heap_alloc2(0x24, 0, gHeapTagTaskPart, 0);
    task_insert(&drawTask->task, 8, gHeapTagTaskPart);
    drawTask->task.vtable = gPartClass;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    game->drawTask = drawTask;
    drawTask->task.parent = &game->task;
    game->nextStage = 0;
    game->stage = 0;
    game->step = 0;
    game->rightIsOpen = 0;
    list_insert(game->objs, &(game->bar = obj_create_pair_children(
                                  heap_alloc2(0x8C, 0, gHeapTagPairChildren, 0), game->objs))
                                 ->base);
    list_insert(game->objs, &(game->leftCatcher = obj_create_stack(heap_alloc2(0x90, 0, gHeapTagStackA, 0),
                                                                   game->objs, 0, 0x8000, 0x80))
                                 ->base);
    list_insert(game->objs, &(game->rightCatcher = obj_create_stack(heap_alloc2(0x90, 0, gHeapTagStackB, 0),
                                                                    game->objs, 0xF000, 0x8000, -0x80))
                                 ->base);
    game->scores = obj_create_group(heap_alloc2(0x54, 0, gHeapTagTween, 0), game->objs, best);
    countdown = heap_alloc2(0x20, 0, gHeapTagPair, 0);
    list = game->objs;
    for (i = 0; i < 2; i++)
    {
        countdown->digits[i] = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSceneBlock, 0), 9);
        list_insert(list, countdown->digits[i]);
        obj_create_sprite_10(countdown->digits[i], 4, 0x5007, 0, 0x1B, 3);
        child = countdown->digits[i];
        child->pos.x = 0x7000 + (i * 0x1000);
        child->pos.y = 0x3000;
    }

    obj_set_wait_60(countdown);
    obj_update_anim_pair(countdown, 1, 0);
    game->timeLeft = countdown;
    list_insert(game->objs, game->host = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSpriteA, 0), 7));
    obj_create_sprite_10(game->host, 4, 0x5007, 0, 0xA, 2);
    game->host->pos.x = 0x12000;
    game->host->pos.y = 0x7000;
    list_insert(game->objs, (game->bonusLabel = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSpriteB, 0), 0xA)));
    obj_create_sprite_10(game->bonusLabel, 4, 0x5007, 0, 0x25, 2);
    game->bonusLabel->depth = 0x100;
    game->bonusLabel->pos.x = 0x7800;
    game->bonusLabel->pos.y = 0x3000;
    game->bonusLabel->sprite->flags.bits.hold = 1;
    obj_list_update_pos(game->objs, 0, 0);
    game->spawnTime = 0;
    game->spawnCount = 0;
    game->bonusTime = 0;
    *(u16 *)gBgPaletteShadow = 0;
    gSys.bgPalDirty = 0xFFFF;
    return game;
}

/*
 * Per-frame update of the stack minigame: runs the current stage (see enum StackGameStage), then
 * copies the background scroll to the BG offset shadows. The exit stage instead clears the
 * palettes, stops the music, turns blending off and destroys the object (vtable call, mode 3).
 * set_slot_target(slot, song, -1) plays a song, slot_reset(slot) stops it.
 */
void obj_step_stages(struct StackGame *game)
{
    vu16 *blend;

    rand_scaled(0, 2); /* only advances the RNG */
    switch (game->stage)
    {
    case STACK_STAGE_INIT:
    {
        gSys.palMask = -1;
    }
        set_slot_target(0, STACK_GAME_SONG, -1);
        game->stage = STACK_STAGE_FADE_IN;
        break;
    case STACK_STAGE_FADE_IN:
        if (timer_tick(&game->timer))
            game->stage = STACK_STAGE_INTRO;
        break;
    case STACK_STAGE_INTRO:
        obj_step_stage2(game);
        break;
    case STACK_STAGE_PLAY:
        obj_spawn_phase(game);
        break;
    case STACK_STAGE_RESULTS:
        obj_step_stage4(game);
        break;
    case STACK_STAGE_PAUSE:
        obj_tween_state(game);
        break;
    case STACK_STAGE_FADE_OUT:
        if (timer_tick(&game->timer))
            game->stage = STACK_STAGE_EXIT;
        break;
    case STACK_STAGE_EXIT:
        palette_fill(0);
        slot_reset(0);
        blend = &gBldCntShadow;
        *blend = 0;     /* BLDCNT */
        blend += 2;
        *blend = 0;     /* BLDY */
        if (game != NULL)
            task_delete(&game->task);
        return;
    default:
        break;
    }
    obj_copy_pos_to_shadow(game->pausePanel);
}

/* One frame of all objects: the bar, the catchers and the balls. The points of a caught ball go to the
   score. Negative points also shut the open catcher; the ball of kind BALL_KIND_BONUS_TIME stops the clock
   for a second. */
void obj_step_children(struct StackGame *game)
{
    struct MiniObj *node;
    struct MiniObj *next;
    s32 points;
    struct Catcher *catcher;
    struct ScorePanel *scores;
    struct Sprite *sprite;

    node = game->objs->head;
    if (node == NULL)
        goto place;
    do
    {
        next = node->next;
        switch (node->kind)
        {
        case STACK_OBJ_BAR:
            obj_step_child_speeds((struct Bar *)node);
            break;
        case STACK_OBJ_CATCHER:
            obj_move_child_step((struct Catcher *)node);
            break;
        case STACK_OBJ_BALL:
            points = obj_chase_step((struct Ball *)node, game->objs, game->bar, game->leftCatcher,
                                    game->rightCatcher);
            if (points == gChaseReturnTable[BALL_KIND_BONUS_TIME])
            {
                game->bonusTime += 60;
                sprite = game->bonusLabel->sprite;
                sprite->flags.bits.hold = 0;
            }
            if (points >= 0)
            {
                if (points > 0)
                {
                    set_slot_value(0x2E, -1);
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
                    if (catcher->state == CATCHER_OPEN)
                    {
                        catcher->state = CATCHER_CLOSING;
                        catcher->wobble += 0x10;
                        set_slot_value(0x40, -1);
                    }
                }
                else
                {
                    catcher = game->rightCatcher;
                    if (catcher->state == CATCHER_OPEN)
                    {
                        catcher->state = CATCHER_CLOSING;
                        catcher->wobble += 0x10;
                        set_slot_value(0x40, -1);
                    }
                }
            }
            break;
        }
        node = next;
    } while (node != NULL);

place:
    obj_place_children(game->scores, 0);
}

void obj_step_stage2(struct StackGame *game)
{
    struct BarEnd *end;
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
            set_slot_value(0x37, -1);
            game->nextStage = STACK_STAGE_INTRO;
            game->stage = STACK_STAGE_PAUSE;
            game->pauseStep = 0;
            return;
        }
    }
    obj_script_step(game->host);
    end = game->bar->left;
    end->speed += 0x20;
    if (end->speed > 0x100)
        end->speed = 0x100;
    obj_step_bounce(end);
    end = game->bar->right;
    end->speed += 0x20;
    if (end->speed > 0x100)
        end->speed = 0x100;
    obj_step_bounce(end);
    obj_aim_children(game->bar);
    obj_script_step(&game->leftCatcher->base);
    obj_script_step(&game->rightCatcher->base);
    obj_place_children(game->scores, 0);
    obj_update_anim_pair(game->timeLeft, 0, 0);

    switch (game->step)
    {
    case 0:
        game->bonusTime = 0;
        game->scores->counters[SCORE_NOW].value = 0;
        game->scores->newBest = 0;
        game->timeLeft->value = 0x3C;
        game->timeLeft->frames = 0;
        if ((game->flags & STACK_GAME_INTRO_DONE) != 0)
        {
            obj_setup_slot(&game->leftCatcher->base, game->leftCatcher->base.pos.x, 0x6000, 0, 0x3C, (u8)0);
            obj_setup_slot(&game->rightCatcher->base, game->rightCatcher->base.pos.x, 0x6000, 0, 0x3C, (u8)0);
            game->step = 7;
            break;
        }
        game->step = 1;
        game->flags |= STACK_GAME_INTRO_DONE;
    case 1:
        game->rightCatcher->upperGap += 0x100;
        if (game->rightCatcher->upperGap > 0x23FF)
        {
            obj_load_record(game->host->sprite, 0xA, 0, NULL, 0);
            obj_setup_slot(game->host, 0xFC00, 0x7000, 0, 0x5A, (u8)1);
            game->step = 2;
        }
        break;
    case 2:
        if (obj_is_done(game->host))
        {
            r = get_flag_bit(0x1F1);
            if (r == 0)
            {
                win_draw_text(game->window, LANG_TEXT(0x11C824), game->host->sprite->x - 8,
                              game->host->sprite->y - 0x10, 0);
                obj_load_record(game->host->sprite, 0xB, 0, NULL, 0);
                game->step = 3;
            }
            else
            {
                win_draw_text(game->window, LANG_TEXT(0x11C838), game->host->sprite->x - 8,
                              game->host->sprite->y - 0x10, 0);
                obj_load_record(game->host->sprite, 0xB, 0, NULL, 0);
                game->step = 4;
            }
        }
        break;
    case 3:
        r = obj_flush_anim(game->window);
        if (r == 0)
        {
            obj_release_and_flush(game->window, 0);
            win_draw_text(game->window, LANG_TEXT(0x11C838), game->host->sprite->x - 8,
                          game->host->sprite->y - 0x10, 0);
            obj_load_record(game->host->sprite, 0xB, 0, NULL, 0);
            game->step = 4;
        }
        break;
    case 4:
        r = obj_flush_anim(game->window);
        if (r == 0)
        {
            obj_release_and_flush(game->window, 0);
            obj_load_record(game->host->sprite, 0xA, 0, NULL, 0);
            obj_setup_slot(game->host, 0x12000, 0x7000, 0, 0x1E, (u8)1);
            game->step = 5;
        }
        break;
    case 5:
        if (obj_is_done(game->host))
            game->step = 6;
        break;
    case 6:
        game->rightCatcher->upperGap -= 0x100;
        if (game->rightCatcher->upperGap <= 0)
        {
            game->rightCatcher->upperGap = 0;
            obj_setup_slot(&game->leftCatcher->base, game->leftCatcher->base.pos.x, 0x6000, 0, 0x3C, (u8)0);
            obj_setup_slot(&game->rightCatcher->base, game->rightCatcher->base.pos.x, 0x6000, 0, 0x3C, (u8)0);
            game->step = 7;
        }
        break;
    case 7:
        if (obj_is_done(&game->leftCatcher->base))
        {
            obj_init_class_38fa(&game->leftCatcher->base, 0x1E);
            game->step = 8;
        }
        break;
    case 8:
        if (obj_is_done(&game->leftCatcher->base))
        {
            game->step = 9;
            obj_init_class_38fa(&game->leftCatcher->base, 0x40);
        }
        break;
    case 9:
        if (obj_is_done(&game->leftCatcher->base))
        {
            game->step = 10;
            obj_init_class_38fa(&game->leftCatcher->base, 0x1E);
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
        if (obj_is_done(&game->leftCatcher->base))
        {
            game->stage = STACK_STAGE_PLAY;
            game->step = 0;
        }
        break;
    }
    obj_sync_children_pos(game->leftCatcher);
    obj_sync_children_pos(game->rightCatcher);
    obj_list_update_pos(game->objs, 0, 0);
    update_obj_list();
}

extern const u8 gHeapTagPuff[];

/* One frame of the stack minigame's spawn stage. Start leaves the stage at once. Otherwise: the
   substate machine starts the puffs and bounces the two parts, the children and animations step,
   and the stage moves on when the bounce ends. */
void obj_spawn_phase(struct StackGame *game)
{
    u16 pressed = gSys.keys[0].pressed & 8;
    struct Bar *bar;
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
        set_slot_value(0x37, -1);
        game->nextStage = STACK_STAGE_PLAY;
        game->stage = STACK_STAGE_PAUSE;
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
        if (obj_list_count_value(game->objs, STACK_OBJ_BALL) <= 15)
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
                list_insert(game->objs, &puff_init(heap_alloc2(0x80, 0, gHeapTagPuff, 0), kind)->base);
            }
        }
        if (stack_part_idle(game->leftCatcher) && stack_part_idle(game->rightCatcher))
        {
            if (game->rightIsOpen == 0)
            {
                game->rightCatcher->state = CATCHER_OPENING;
                game->rightIsOpen = 1;
                set_slot_value(0x5C, -1);
            }
            else
            {
                game->leftCatcher->state = CATCHER_OPENING;
                game->rightIsOpen = 0;
                set_slot_value(0x5C, -1);
            }
        }
        if (anim_pair_done(game->timeLeft))
        {
            game->step = 2;
            game->leftCatcher->state = CATCHER_CLOSING;
            game->rightCatcher->state = CATCHER_CLOSING;
        }
        break;
    case 2:
        if (stack_part_idle(game->leftCatcher) && stack_part_idle(game->rightCatcher))
        {
            game->step = 0;
            game->stage = STACK_STAGE_RESULTS;
        }
        break;
    }
    obj_step_children(game);
    if (game->bonusTime != 0)
    {
        game->bonusTime--;
        obj_update_anim_pair(game->timeLeft, 0, 0);
        if (game->bonusTime == 0)
        {
            obj_load_record(game->bonusLabel->sprite, 0x25, 0, NULL, 0);
            game->bonusLabel->sprite->flags.bits.hold = 1;
        }
    }
    else
    {
        obj_update_anim_pair(game->timeLeft, 0, 1);
    }
    obj_list_update_pos(game->objs, 0, 0);
    update_obj_list();
}

/* Stage 4 of the stage object. Steps the parts and bounces, adds each chasing child's distance to
   the placed record's count (capped at 999, with its best value kept), then runs the substate
   script: slide the two parts in, play the result text (with the record flag when the count is
   a new best), and slide the parts back out before the stage moves on. */
void obj_step_stage4(struct StackGame *game)
{
    struct MiniObj *node;
    struct MiniObj *next;
    struct BarEnd *end;
    struct ScorePanel *scores;
    s32 chaseCount;
    s32 delta;
    s32 limit;
    s32 r;
    u8 zero;

    obj_script_step(game->host);
    obj_script_step(&game->leftCatcher->base);
    obj_script_step(&game->rightCatcher->base);
    end = game->bar->left;
    end->speed -= 0x20;
    if (end->speed < -512)
        end->speed = -512;
    obj_step_bounce(end);
    end = game->bar->right;
    end->speed += 0x20;
    limit = 0x100;
    if (end->speed > limit)
        end->speed = limit;
    obj_step_bounce(end);
    obj_aim_children(game->bar);

    chaseCount = 0;
    node = game->objs->head;
    while (node != NULL)
    {
        next = node->next;
        if (node->kind == STACK_OBJ_BALL)
        {
            chaseCount++;
            delta = obj_chase_step((struct Ball *)node, game->objs, game->bar, game->leftCatcher,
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
    obj_place_children(game->scores, 0);

    switch (game->step)
    {
    case 0:
        zero = 0;
        game->bonusTime = zero;
        obj_load_record(game->bonusLabel->sprite, 0x25, 0, NULL, zero);
        game->bonusLabel->sprite->flags.bits.hold = 1;
        flag88_slot97_set(game->bar);
        obj_setup_slot(&game->leftCatcher->base, game->leftCatcher->base.pos.x, 0x8000, 0, 0x3C, zero);
        obj_setup_slot(&game->rightCatcher->base, game->rightCatcher->base.pos.x, 0x8000, 0, 0x3C, zero);
        game->step = 1;
        break;
    case 1:
        if (obj_is_done(&game->leftCatcher->base))
        {
            flag88_slot97_clear(game->bar);
            obj_init_class_38fa(&game->leftCatcher->base, 0x3C);
            game->step = 2;
        }
        break;
    case 2:
        if (obj_is_done(&game->leftCatcher->base))
        {
            if (chaseCount == 0)
                game->step = 3;
        }
        break;
    case 3:
        game->rightCatcher->upperGap += 0x100;
        if (game->rightCatcher->upperGap > 0x23FF)
        {
            obj_load_record(game->host->sprite, 0xA, 0, NULL, 0);
            obj_setup_slot(game->host, 0xFC00, 0x7000, 0, 0x5A, (u8)1);
            game->step = 4;
        }
        break;
    case 4:
        if (obj_is_done(game->host))
        {
            if (game->bestScore < game->scores->counters[SCORE_NOW].value)
            {
                game->bestScore = game->scores->counters[SCORE_NOW].value;
                write_var(0x1CDD, game->bestScore);
                tween_groups_set_flag_bit(0x1ED, 1);
            }
            if (game->scores->newBest != 0)
            {
                write_var(0x1CE3, game->scores->counters[SCORE_BEST].value);
                r = get_flag_bit(0x1F1);
                if (!r)
                {
                    tween_groups_set_flag_bit(0x1F1, 1);
                    win_draw_text(game->window, LANG_TEXT(0x11C860), game->host->sprite->x - 8,
                                  game->host->sprite->y - 0x10, r);
                    obj_load_record(game->host->sprite, 0xB, 0, NULL, r);
                    game->step = 8;
                }
                else
                {
                    win_draw_text(game->window, LANG_TEXT(0x11C9B4), game->host->sprite->x - 8,
                                  game->host->sprite->y - 0x10, 0);
                    obj_load_record(game->host->sprite, 0xB, 0, NULL, 0);
                    game->step = 7;
                }
            }
            else
            {
                win_draw_text(game->window, LANG_TEXT(0x11C9A0), game->host->sprite->x - 8,
                              game->host->sprite->y - 0x10, 0);
                obj_load_record(game->host->sprite, 0xB, 0, NULL, 0);
                game->step = 7;
            }
        }
        break;
    case 7:
        switch (r = obj_flush_anim(game->window))
        {
        case 1:
            obj_release_and_flush(game->window, 0);
            obj_load_record(game->host->sprite, 0xA, 0, NULL, 0);
            obj_setup_slot(game->host, 0x12000, 0x7000, 0, 0x1E, (u8)r);
            game->step = 5;
            break;
        case 2:
        case DIALOG_CANCEL:
            obj_load_record(game->host->sprite, 0xB, 0, NULL, 0);
            obj_release_and_flush(game->window, 0);
            win_draw_text(game->window, LANG_TEXT(0x11C874), game->host->sprite->x - 8,
                          game->host->sprite->y - 0x10, 0);
            game->step = 8;
            break;
        }
        break;
    case 8:
        if (obj_flush_anim(game->window) == 0)
        {
            obj_release_and_flush(game->window, 0);
            timer_set(&game->timer, 0x20);
            anim_task_start(heap_alloc2(0x24, 0, gHeapTagAnimTaskData, 0), 8, gHeapTagAnimTaskData, 1, 0x20);
            game->stage = STACK_STAGE_FADE_OUT;
        }
        break;
    case 5:
        if (obj_is_done(game->host))
            game->step = 6;
        break;
    case 6:
        game->rightCatcher->upperGap -= 0x100;
        if (game->rightCatcher->upperGap <= 0)
        {
            game->rightCatcher->upperGap = 0;
            game->step = 0;
            game->stage = STACK_STAGE_INTRO;
        }
        break;
    }
    obj_sync_children_pos(game->leftCatcher);
    obj_sync_children_pos(game->rightCatcher);
    obj_list_update_pos(game->objs, 0, 0);
    update_obj_list();
}

// Halves a value, rounding toward zero.
static inline s32 div2_trunc(s32 v)
{
    u32 sign = (u32)v >> 31;
    return (s32)(v + sign) >> 1;
}

/* The pause panel: it slides in, START sends it away again, then the game goes on with nextStage. */
void obj_tween_state(struct StackGame *game)
{
    u16 phase = game->pauseStep;

    switch (phase)
    {
    case 0:
        obj_start_tween(game->pausePanel, 0, 0, 0x14, phase);
        game->pauseStep++;
        break;
    case 1:
        if (obj_is_idle(game->pausePanel))
        {
            game->pauseStep++;
        }
        break;
    case 2:
        if ((gSys.keys[0].pressed & START_BUTTON) != 0)
        {
            set_slot_value(0x37, -1);
            obj_start_tween(game->pausePanel, 0, 0xFFFF6000, 0x14, 0);
            game->pauseStep++;
        }
        break;
    case 3:
        if (obj_is_idle(game->pausePanel))
        {
            game->stage = game->nextStage;
        }
        break;
    }
    obj_tween_step(game->pausePanel);
}

/* Draws the frame object list into OAM: sorts it with the copied routine gSpriteSortRoutine (called with the list head
 * and head + 0xA14), then writes its sprites with gSpriteEmitRoutine from the next free OAM entry, which is kept in
 * gSys.oamCur. */
void obj_frame_callback(void)
{
    struct ObjListHead *list;
    u16 *(**hook)(void *, u16 *);
    struct Sys *base;
    void *head;

    obj_list_pass_0a8c();
    gSpriteSortRoutine((list = &gObjLists)->buf3C, list->buf3C + 0xA14);
    hook = &gSpriteEmitRoutine;
    head = list->buf3C;
    base = &gSys;
    base->oamCur = (*hook)(head, base->oamCur);
}

/* Destroys the minigame and frees everything it made. */
void obj_destroy_parts(struct StackGame *game, u32 flags)
{
    game->task.vtable = gStageClass;
    if (game->timeLeft != NULL)
    {
        heap_free_b(game->timeLeft);
    }
    if (game->scores != NULL)
    {
        heap_free_b(game->scores);
    }
    if (game->drawTask != NULL)
        task_delete(&game->drawTask->task);
    if (game->pausePanel != NULL)
    {
        free_if_bit0(game->pausePanel, 3);
    }
    if (game->window != NULL)
    {
        window_destroy(game->window, 3);
    }
    if (game->objs != NULL)
        MINI_OBJ_DELETE(game->objs);
    obj_run_callbacks();
    set_flags_2_3(game->task.parent);
    free_if_bit0_b(&game->timer, 2);
    task_remove(&game->task, flags);
}

/* Destroys a ball. */
void obj_destroy_ec08(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gParticleClass;
    obj_destroy_sprites(obj, flags);
}

/* Makes a ball of the given kind at a random place above the screen, with a random speed to the side. */
struct Ball *init_vt_08cdec08(struct Ball *ball, u32 kind)
{
    obj_init_big(&ball->base, 6);
    ball->base.vtable = gParticleClass;
    ball->kind = kind;
    ball->state = BALL_FALLING;
    obj_create_sprite_10(&ball->base, 4, 0x5007, 0, kind + 5, 2);
    ball->radius = gPuffBaseTable[ball->kind] << 8;
    ball->base.pos.x = rand_scaled(0x58, 0x98) << 8;
    ball->base.pos.y = 0xFFFFF800;
    ball->base.pos.z = 0;
    ball->speedX = rand_scaled(0xFFFFFF00, 0x100);
    ball->speedY = 0;
    return ball;
}

/* Whether the catcher is closed. */
u32 obj_flag78_test(struct Catcher *catcher)
{
    if (catcher->state == CATCHER_CLOSED)
    {
        return 1;
    }
    return 0;
}

/* Whether the catcher is open. */
u32 obj_flag78_is_zero(struct Catcher *catcher)
{
    if (catcher->state == CATCHER_OPEN)
    {
        return 1;
    }
    return 0;
}

/* Destroys a catcher. */
void obj_destroy_ec18(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gStackClass;
    obj_destroy_sprites(obj, flags);
}

/* Stops the thrust sound if it is playing. */
void obj_clear_flag88_slot97(struct Bar *bar)
{
    if (bar->soundOn != 0)
    {
        bar->soundOn = 0;
        sound_stop_song(0x97);
    }
}

/* Starts the thrust sound unless it is playing. */
void obj_set_flag88_slot97(struct Bar *bar)
{
    if (bar->soundOn == 0)
    {
        bar->soundOn = 1;
        set_slot_value(0x97, -1);
    }
}

/* Destroys the bar. */
void obj_destroy_ec28(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gPairClass;
    obj_destroy_sprites(obj, flags);
}

/* Puts the sprite of a bar end 32 px below the end. */
void obj_pos_copy_18_1c(struct BarEnd *end)
{
    end->base.pos.x = end->x;
    end->base.pos.y = end->y + 0x2000;
}

/* Moves a bar end by its speed; at BAR_TOP and BAR_BOTTOM it bounces off at half the speed. */
void obj_step_bounce(struct BarEnd *end)
{
    s32 pos = end->y;
    s32 vel = end->speed;

    pos += vel;
    end->y = pos;
    if (pos <= BAR_TOP - 1)
    {
        end->y = BAR_TOP;
        end->speed = div2_trunc(-vel);
    }
    if (end->y > BAR_BOTTOM)
    {
        end->y = BAR_BOTTOM;
        end->speed = div2_trunc(-end->speed);
    }
}

/* Thrust for one frame: speeds the bar end up by 0x20, to 0x100 at most, and moves it. */
void obj_step70_add20_sub20(struct BarEnd *end)
{
    end->speed += 0x20;
    if (end->speed > 0x100)
    {
        end->speed = 0x100;
    }
    obj_step_bounce(end);
}

/* The bar end falls for one frame: its speed drops by 0x20, to -0x200 at most, and it moves. */
void obj_step70_sub20(struct BarEnd *end)
{
    end->speed -= 0x20;
    if (end->speed < -0x200)
    {
        end->speed = -0x200;
    }
    obj_step_bounce(end);
}

/* Destroys a bar end. */
void obj_destroy_ec38(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gPairPartClass;
    obj_destroy_sprites(obj, flags);
}

/* Makes a bar end at x with the given animation of sprite 0x5007. */
struct BarEnd *init_vt_08cdec38(struct BarEnd *end, u32 frame, u32 x)
{
    obj_init_big(&end->base, 1);
    end->base.vtable = gPairPartClass;
    obj_create_sprite_10(&end->base, 4, 0x5007, 0, frame, 2);
    end->speed = 0;
    end->unk6C = 0;
    end->x = x;
    end->y = BAR_BOTTOM;
    return end;
}

/* Starts a new try: the score is 0 and no new best. */
void obj_clear_class_flag50(struct ScorePanel *scores)
{
    scores->counters[SCORE_NOW].value = 0;
    scores->newBest = 0;
}

/* Adds delta to the score, which stays within 0..SCORE_MAX, and raises the best score with it. */
void obj_timer_clamp_18(struct ScorePanel *scores, s32 delta)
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
void obj_free_flag_e924(void *obj, u32 flags)
{
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Whether the time is up and both digits have stopped rolling. */
u32 obj_both_children_done(struct Countdown *countdown)
{
    if (countdown->value == 0)
    {
        if (obj_is_done(countdown->digits[0]))
        {
            if (obj_is_done(countdown->digits[1]))
            {
                return 1;
            }
        }
    }
    return 0;
}

/* Sets the clock to 60 seconds. */
void obj_set_wait_60(struct Countdown *countdown)
{
    countdown->value = 60;
    countdown->frames = 0;
}

/* Destroys the clock (its digits belong to the object list). */
void obj_free_flag_e976(void *p, u32 flags)
{
    if (flags & 1)
    {
        heap_free_b(p);
    }
}

/* Makes the clock with its two digits, 60 seconds to go. */
struct Countdown *obj_init_pair_e990(struct Countdown *countdown, struct MiniObjList *list)
{
    s32 i;
    struct MiniObj *digit;

    for (i = 0; i < 2; i++)
    {
        countdown->digits[i] = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSceneBlock, 0), 9);
        list_insert(list, countdown->digits[i]);
        obj_create_sprite_10(countdown->digits[i], 4, 0x5007, 0, 0x1B, 3);
        digit = countdown->digits[i];
        digit->pos.x = 0x7000 + i * 0x1000;
        digit->pos.y = 0x3000;
    }
    obj_set_wait_60(countdown);
    obj_update_anim_pair(countdown, 1, 0);
    return countdown;
}

/* Destroys the draw task. */
void obj_remove_ebf0(struct MiniDrawTask *drawTask, u32 flags)
{
    drawTask->task.vtable = gPartClass;
    task_remove(&drawTask->task, flags);
}

/* Makes the draw task. */
struct MiniDrawTask *init_vt_08cdebf0(struct MiniDrawTask *drawTask, u8 kind, u8 *data)
{
    task_insert(&drawTask->task, kind, data);
    drawTask->task.vtable = gPartClass;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}
