/* agbcc: -fno-builtin */
/* "Chuckola Bounce": the bros carry a barrel around and catch the Chuckoroks that are thrown in. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/vec3_lerp.h"
#include "minigame/chuckola_bounce.h"
#include "minigame/common.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "script/script_vars.h"
#include "struct/dialog_window.h"
#include "struct/lang_text.h"
#include "struct/mini_obj.h"
#include "struct/rope_jump.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "system/fade_task.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

struct MiniObj;
struct Timer;
struct Scroller;

/* What is said in the game: offsets for LANG_TEXT */
#define TEXT_CHUCKOLA_WELCOME 0x11C6F8 /* "Welcome to Winkle Colosseum." */
#define TEXT_CHUCKOLA_RULES 0x11C734
#define TEXT_CHUCKOLA_CHUCKOROKS 0x11C748 /* "These are Chuckoroks." */
#define TEXT_CHUCKOLA_ROCK 0x11C75C /* "One shot out a rock." */
#define TEXT_CHUCKOLA_COLOR 0x11C770 /* "Chuckola Rocks change color." */
#define TEXT_CHUCKOLA_MUSHROOM 0x11C784 /* "This is a Barrier Mushroom." */
#define TEXT_CHUCKOLA_BARRIER 0x11C798 /* "You're wrapped in a barrier." */
#define TEXT_CHUCKOLA_BARRIER_OFF 0x11C7AC /* the buttons that turn it off */
#define TEXT_CHUCKOLA_HOW_MANY 0x11C7C0 /* "how many Chuckoroks can you beat" */
#define TEXT_CHUCKOLA_GOODBYE 0x11C7E8
#define TEXT_CHUCKOLA_FIRST_RECORD 0x11C7FC /* "Incredible! You did it!" */
#define TEXT_CHUCKOLA_RECORD 0x11C810
#define TEXT_CHUCKOLA_FIRST_ASK 0x11C964 /* "Ready to try Chuckola Bounce?" */
#define TEXT_CHUCKOLA_ASK 0x11C978
#define TEXT_CHUCKOLA_ASK_AGAIN 0x11C98C

/* Variables and flags of the game */
#define VAR_CHUCKOLA_BEST_SCORE 0x1CDB /* of this visit */
#define VAR_CHUCKOLA_RECORD 0x1CE1
#define FLAG_CHUCKOLA_NEW_BEST 0x1EB
#define FLAG_CHUCKOLA_VISITED 0x1EE
#define FLAG_CHUCKOLA_RECORD_SET 0x1EF /* the first record has been beaten */

#define CHUCKOLA_FIRST_RECORD 20

#define SE_CHUCKOLA_BOUNCE 0x36 /* a rock bounces off the line */
#define SE_CHUCKOLA_BARRIER 0x37 /* a brother gets a barrier */
#define SE_CHUCKOROK_HIT 0x40
#define SE_CHUCKOLA_FIRE 0x4C /* a brother fires a rock */
#define SE_CHUCKOLA_HIT 0x50 /* a brother is hit */
#define SE_CHUCKOLA_TALK 0x6F
#define SE_CHUCKOROK_IN_PLACE 0x120

#define SPRITE_CHUCKOLA_TRAIL 0x415A
#define SPRITE_CHUCKOLA_TRAIL_COLORS 0x40CF /* the sprite whose palettes the trail uses */
#define SPRITE_CHUCKOLA_BOUNCE 0x5006

/* The animations of SPRITE_CHUCKOLA_BOUNCE */
enum ChuckolaAnim
{
    CHUCKOLA_ANIM_LINE,
    CHUCKOLA_ANIM_MARIO, /* + 1: hit */
    CHUCKOLA_ANIM_LUIGI = 3, /* + 1: hit */
    CHUCKOROK_ANIM_THROW = 5,
    CHUCKOROK_ANIM_HIT,
    CHUCKOLA_ANIM_ROCK,
    CHUCKOLA_ANIM_ROCK_BOUNCED,
    CHUCKOLA_ANIM_MUSHROOM,
    CHUCKOLA_ANIM_BARRIER,
    CHUCKOLA_ANIM_ROCK_FIRED,
    CHUCKOLA_ANIM_HOST_WALK = 14,
    CHUCKOROK_ANIM_CHARGE = 16,
    CHUCKOROK_ANIM_HURT_THROW,
    CHUCKOROK_ANIM_HURT_HIT,
    CHUCKOROK_ANIM_HURT_CHARGE,
    CHUCKOLA_ANIM_HOST_RUN
};

/* The field: a square with its corners cut off */
#define FIELD_LOW 0x5800
#define FIELD_HIGH 0xA800
#define FIELD_CENTER 0x8000
#define CORNER_SIZE 0x1800
#define CORNER_LOW (FIELD_LOW + CORNER_SIZE)
#define CORNER_HIGH (FIELD_HIGH - CORNER_SIZE)

#define CLAMP_FROM_0(x, max) ((x) > 0 ? ((x) > (max) ? (max) : (x)) : 0)

/* Takes an object out of the list and destroys it. */
#define DELETE_OBJ(list, obj)                 \
    mini_obj_list_unlink(list, &(obj)->base); \
    if ((obj) != NULL)                        \
    MINI_OBJ_DELETE(&(obj)->base)

/* ChuckolaBro.flags */
#define CHUCKOLA_BRO_BARRIER 1 /* wrapped in a barrier: R or L, or a rock that hits him, fires it */
#define CHUCKOLA_BRO_NO_HITS 2
#define CHUCKOLA_BRO_HIT 8 /* was hit: the clock runs faster for a while */

/* ChuckolaBro.base.anim while he blinks after a hit; otherwise whether he moves */
#define CHUCKOLA_BRO_ANIM_HIT 4

#define PAIR_HALF_LENGTH 18

/* Mario or Luigi, at one end of the line */
struct ChuckolaBro
{
    struct MiniObj base;
    u16 flags; /* CHUCKOLA_BRO_... */
    s16 hitTime; /* frames left of the hit animation */
    u16 index;
    s32 sine; /* of the pair's angle */
    s32 cosine;
    s32 distance; /* from the middle of the pair, in pixels, negative for Mario */
};

/* ChuckolaPair.mode */
enum ChuckolaPairMode
{
    PAIR_PLAY,
    PAIR_NO_INPUT,
    PAIR_ENDING, /* no input, and the Chuckoroks fade out or vanish */
    PAIR_CHUCKOROKS_STOP /* no input, and the Chuckoroks stop moving */
};

/* The two brothers with the line between them: the d-pad moves them, A and B turn them, R fires Mario's
 * barrier and L Luigi's. */
struct ChuckolaPair
{
    struct ChuckolaBro *bros[2];
    struct MiniObj *line; /* flashes when a rock bounces off it */
    struct MiniObj *barriers[2]; /* shown around a brother while he has one */
    struct Vec3 pos;
    struct Vec3 step; /* this frame's d-pad step */
    s32 angle; /* 0-255 */
    s32 sine;
    s32 cosine;
    struct Vec3 lineStart; /* the line rocks bounce off */
    struct Vec3 lineEnd;
    u32 mode; /* enum ChuckolaPairMode */
    s32 score; /* Chuckoroks hit */
    s32 catchable; /* goes up with each hit, for 4 of them a Barrier Mushroom is thrown */
    s32 turnSpeed; /* of the ring of Chuckoroks, reversed each time one is hit */
};

/* ChuckolaRock.state */
enum ChuckolaRockState
{
    ROCK_BARRIER_MUSHROOM, /* wraps the brother it touches in a barrier */
    ROCK_THROWN, /* hits the brothers, bounces off the line */
    ROCK_BOUNCED, /* hits Chuckoroks within 18 px (hurt ones: 10) */
    ROCK_FIRED, /* fired by a brother: hits Chuckoroks within 24 px (hurt ones: 12) */
    ROCK_VANISH, /* missed: sets up the fade */
    ROCK_FADE, /* shrinks away */
    ROCK_HIT, /* stops moving, then fades */
    ROCK_HIT_FADE
};

#define ROCK_LIFETIME 120

/* What the Chuckoroks throw: a rock or a Barrier Mushroom */
struct ChuckolaRock
{
    struct MiniObj base;
    u32 state; /* enum ChuckolaRockState */
    struct Vec3 velocity;
    u32 angle; /* direction, 0-255 */
    s32 time; /* frames left before it vanishes, then those of the fade */
};

/* Chuckorok.state */
enum ChuckorokState
{
    CHUCKOROK_APPEAR, /* grows in while it moves onto its orbit */
    CHUCKOROK_ORBIT,
    CHUCKOROK_HIT, /* set from outside when it gets hit */
    CHUCKOROK_KNOCKED, /* flies outward, leaving a trail */
    CHUCKOROK_CHARGE, /* throws after 30 frames */
    CHUCKOROK_THROWN, /* waits for the animation to end */
    CHUCKOROK_FADE_OUT, /* the game is over: shrinks away */
    CHUCKOROK_GONE, /* hidden for 120 frames */
    CHUCKOROK_REAPPEAR
};

/* A Chuckorok circling the middle of the field on an ellipse */
struct Chuckorok
{
    struct MiniObj base;
    struct Vec3 center;
    s32 baseAngle;
    u32 angle; /* baseAngle plus the turn of the ring */
    s32 radiusX;
    s32 radiusZ;
    u16 idleTime; /* frames spent orbiting; the one that waited longest throws next */
    s16 hitTimer;
    s16 state; /* enum ChuckorokState */
    s16 stateTimer;
    u16 flags;
    u16 rockKind; /* ROCK_BARRIER_MUSHROOM or ROCK_THROWN */
    struct Vec3 *target;
    u16 hits; /* from the second hit on it looks hurt */
};

#define CHUCKOROKS 11
#define CHUCKOROKS_TURN_SPEED 16
#define ORBIT_RADIUS_X 90
#define ORBIT_RADIUS_Z 80
#define CHUCKOLA_MAX_ROCKS 3
#define CHUCKOLA_HIT_BOOST 30 /* frames for which a hit makes the clock run faster */

#define IS_HURT(chuckorok) ((chuckorok)->hits > 1)

/* Its place on the orbit, or on one that is `size` times as large */
#define ORBIT_X(chuckorok, size) \
    ((chuckorok)->center.x + SINE((chuckorok)->angle) * (chuckorok)->radiusX * (size))
#define ORBIT_Z(chuckorok, size) \
    ((chuckorok)->center.z + COSINE((chuckorok)->angle) * (chuckorok)->radiusZ * (size))

#define SHOW_CHUCKOROK(chuckorok, anim, hurtAnim)                        \
    if (IS_HURT(chuckorok))                                              \
        sprite_set_anim((chuckorok)->base.sprite, hurtAnim, 0, NULL, 0); \
    else                                                                 \
        sprite_set_anim((chuckorok)->base.sprite, anim, 0, NULL, 0)

/* Number i of the ring: they come in one after the other. */
#define NEW_CHUCKOROK(i)                                                                                    \
    chuckorok_init(heap_new(sizeof(struct Chuckorok), 0, gHeapTagChuckorok, 0), FIELD_CENTER, FIELD_CENTER, \
                   ((i) << 8) / CHUCKOROKS, ORBIT_RADIUS_X, ORBIT_RADIUS_Z, CHUCKOROKS - (i))

/* MiniObj.kind in Chuckola Bounce */
enum ChuckolaObjKind
{
    CHUCKOLA_OBJ_MARIO,
    CHUCKOLA_OBJ_LUIGI,
    CHUCKOLA_OBJ_LINE,
    CHUCKOLA_OBJ_CHUCKOROK, /* on its orbit */
    CHUCKOLA_OBJ_CHUCKOROK_AWAY, /* hit or fading */
    CHUCKOLA_OBJ_ROCK,
    CHUCKOLA_OBJ_TRAIL,
    CHUCKOLA_OBJ_BARRIER
};

/* The clock: the host walks across the screen to the goal and arrives when the time is over. */
#define TIME_BAR_START (16 << 8)
#define TIME_BAR_END (224 << 8)

struct TimeBar
{
    s32 limit; /* frames he takes: two minutes */
    s32 elapsed; /* frames counted so far */
    s32 boostFrames; /* while nonzero, time runs 4 times as fast */
    struct MiniObj *icon; /* the host */
    struct MiniObj *label;
};

/* TimeBar.icon->anim */
#define TIME_BAR_ANIM_WALK 0
#define TIME_BAR_ANIM_RUN 1

/* ChuckolaGame.stage */
enum ChuckolaGameStage
{
    CHUCKOLA_GAME_START, /* reload the palettes, start the music */
    CHUCKOLA_GAME_FADE_IN,
    CHUCKOLA_GAME_MENU, /* chuckola_game_menu */
    CHUCKOLA_GAME_TUTORIAL, /* chuckola_game_tutorial */
    CHUCKOLA_GAME_PLAY, /* chuckola_game_play */
    CHUCKOLA_GAME_PAUSED, /* START goes back to playing */
    CHUCKOLA_GAME_FADE_OUT,
    CHUCKOLA_GAME_EXIT
};

/* ChuckolaGame.flags */
#define CHUCKOLA_GAME_FIRST_TIME 0x01 /* one more text before the menu */
#define CHUCKOLA_GAME_RECORD_SET 0x02 /* the player has beaten the first record before: the short menu */
#define CHUCKOLA_GAME_HOLD 0x04 /* the tutorial holds the objects still */
#define CHUCKOLA_GAME_SHOW_SCORE 0x08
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

/* The task of Chuckola Bounce */
struct ChuckolaGame
{
    struct Task task;
    struct MiniObjList *objs;
    struct ChuckolaPair *pair;
    void *field; /* an object without contents */
    struct Banner *banner;
    struct MiniDrawTask *drawTask;
    struct Scroller *view;
    u8 filler34[0x38 - 0x34];
    struct DialogWindow *window;
    struct TimeBar *timeBar;
    struct Chuckorok *chuckoroks[CHUCKOROKS]; /* of the tutorial */
    struct NumberLabel *scoreLabel;
    struct Timer wait; /* of the fades and of the score label */
    s16 scroll[0x100][2]; /* of BG3 in each line (x, y) */
    u32 stage; /* enum ChuckolaGameStage */
    u32 step; /* within the stage */
    s32 stepTime; /* frames counted in the current step */
    s32 turn; /* of the ring of Chuckoroks, 1/256 */
    s32 record; /* at least CHUCKOLA_FIRST_RECORD */
    s32 bestScore; /* of this visit */
    u32 wavePhase; /* of the waves of BG3 */
    u32 flags; /* CHUCKOLA_GAME_... */
};

extern const struct MiniObjClass gClassChuckolaBro[];

/* The step a direction of the d-pad makes */
#define STEP_ALONG(vel, keys)                           \
    (vel)->x = gChuckolaDirectionSteps[(keys) >> 4][0]; \
    (vel)->z = gChuckolaDirectionSteps[(keys) >> 4][1]

static inline struct ChuckolaBro *bro_init_at(struct ChuckolaBro *bro, u32 kind, s32 distance, u32 index)
{
    mini_obj_init(&bro->base, kind);
    bro->base.vtable = gClassChuckolaBro;
    bro->flags = 0;
    bro->hitTime = 0;
    bro->index = index;
    bro->sine = 0;
    bro->cosine = 0x100;
    bro->distance = distance;
    return bro;
}

/* Places a brother at his end of the line, and turns him. After a hit he blinks and shows animation anim + 1
 * until hitTime is over. */
void chuckola_bro_place(struct ChuckolaBro *bro, u32 mode, u32 angle, struct Vec3 *center, u32 anim)
{
    s32 distance = bro->distance;

    bro->base.pos.x = center->x - distance * bro->cosine;
    bro->base.pos.z = center->z + distance * bro->sine;
    angle &= 0xFF;
    bro->base.sprite->rotation = angle << 8;
    if (bro->hitTime != 0)
    {
        if (bro->base.anim != CHUCKOLA_BRO_ANIM_HIT)
        {
            bro->base.anim = CHUCKOLA_BRO_ANIM_HIT;
            sprite_set_anim(bro->base.sprite, anim + 1, 0, NULL, 0);
        }
        if ((bro->hitTime >> 1) & 1)
            mini_obj_hide(&bro->base);
        else
            mini_obj_show(&bro->base);
        if (--bro->hitTime <= 0)
        {
            bro->hitTime = 0;
            mini_obj_show(&bro->base);
        }
    }
    else if (mode != bro->base.prevAnim)
    {
        sprite_set_anim(bro->base.sprite, anim, 0, NULL, 0);
        bro->base.anim = mode;
        if (mode == 0)
            bro->base.sprite->flags.bits.hold = 1;
    }
}

extern const u8 gHeapTagChuckolaMario[];
extern const u8 gHeapTagChuckolaLuigi[];
extern const u8 gHeapTagChuckolaLine[];
extern const u8 gHeapTagChuckolaBarrier[];

/* Sets up the two brothers, the line between them and their barriers, hidden at first. */
struct ChuckolaPair *chuckola_pair_init(struct ChuckolaPair *pair, struct MiniObjList *objList, s32 x, s32 y,
                                        s32 z)
{
    const u8 *followerTag = gHeapTagChuckolaBarrier;

    pair->mode = PAIR_NO_INPUT;
    pair->sine = 0;
    pair->angle = 0;
    pair->cosine = 0x100;
    vec3_set(&pair->pos, x, y, z);
    vec3_set(&pair->step, 0, 0, 0);
    vec3_set(&pair->lineStart, 0, 0, 0);
    vec3_set(&pair->lineEnd, 0, 0, 0);
    pair->score = 0;
    pair->catchable = 0;
    pair->turnSpeed = CHUCKOROKS_TURN_SPEED;
    pair->bros[0] = bro_init_at(heap_new(sizeof(struct ChuckolaBro), 0, gHeapTagChuckolaMario, 0),
                                CHUCKOLA_OBJ_MARIO, -PAIR_HALF_LENGTH, 0);
    mini_obj_list_append(objList, &pair->bros[0]->base);
    pair->bros[1] = bro_init_at(heap_new(sizeof(struct ChuckolaBro), 0, gHeapTagChuckolaLuigi, 0),
                                CHUCKOLA_OBJ_LUIGI, PAIR_HALF_LENGTH, 1);
    mini_obj_list_append(objList, &pair->bros[1]->base);
    pair->line =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagChuckolaLine, 0), CHUCKOLA_OBJ_LINE);
    mini_obj_list_append(objList, pair->line);
    mini_obj_create_sprite(pair->line, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_LINE, 2);
    pair->line->sprite->flags.bits.hold = 1;
    mini_obj_create_sprite(&pair->bros[0]->base, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_MARIO, 2);
    pair->bros[0]->base.sprite->flags.bits.hold = 1;
    do
    {
        pair->barriers[0] =
            mini_obj_init(heap_new(sizeof(struct MiniObj), 0, followerTag, 0), CHUCKOLA_OBJ_BARRIER);
        mini_obj_list_append(objList, pair->barriers[0]);
        mini_obj_create_sprite(pair->barriers[0], 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_BARRIER, 2);
        mini_obj_hide(pair->barriers[0]);
        mini_obj_create_sprite(&pair->bros[1]->base, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_LUIGI, 2);
        pair->bros[1]->base.sprite->flags.bits.hold = 1;
        pair->barriers[1] =
            mini_obj_init(heap_new(sizeof(struct MiniObj), 0, followerTag, 0), CHUCKOLA_OBJ_BARRIER);
        mini_obj_list_append(objList, pair->barriers[1]);
        mini_obj_create_sprite(pair->barriers[1], 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_BARRIER, 2);
        mini_obj_hide(pair->barriers[1]);
    } while (0);
    chuckola_pair_place(pair, 0);
    return pair;
}

/* Places the brothers, their barriers and the line around the middle of the pair. */
void chuckola_pair_place(struct ChuckolaPair *pair, u32 mode)
{
    u32 barrier = CHUCKOLA_BRO_BARRIER;
    s32 side;
    s32 offX;
    s32 offZ;
    s32 centerX;
    s32 centerZ;

    for (side = 0; side < 2; side++)
    {
        chuckola_bro_place(pair->bros[side], mode, pair->angle + 0x80, &pair->pos,
                           CHUCKOLA_ANIM_MARIO + side * 2);
        vec3_copy(&pair->barriers[side]->pos, &pair->bros[side]->base.pos);
        if (pair->bros[side]->flags & barrier)
            mini_obj_show(pair->barriers[side]);
        else
            mini_obj_hide(pair->barriers[side]);
    }
    vec3_copy(&pair->line->pos, &pair->pos);
    pair->line->sprite->rotation = pair->angle << 8;
    offX = pair->cosine * PAIR_HALF_LENGTH;
    centerX = pair->pos.x;
    pair->lineStart.x = centerX - offX;
    offZ = pair->sine * PAIR_HALF_LENGTH;
    centerZ = pair->pos.z;
    pair->lineStart.z = centerZ + offZ;
    pair->lineEnd.x = centerX + offX;
    pair->lineEnd.z = centerZ - offZ;
}

extern const struct MiniObjClass gClassChuckolaRock[];
extern const struct MiniObjClass gClassChuckorok[];
extern const u8 gChuckorokWaitScript[];
/* The step (x, z) of a frame for each combination of the d-pad's keys, DPAD_... >> 4 */
extern const s16 gChuckolaDirectionSteps[][2];
extern const u8 gHeapTagChuckolaRock[];

extern const struct TaskClass gClassChuckolaGame[];
extern const u8 gHeapTagTimeBarGoal[];
extern const s16 gCounterSpriteRecordByLang[];

extern const u8 gHeapTagChuckolaTrail[];

static inline u32 bro_has_flag(struct ChuckolaBro *bro, u16 mask)
{
    return bro->flags & mask;
}

static inline void bro_set_flag(struct ChuckolaBro *bro, u16 mask)
{
    bro->flags |= mask;
}

static inline void play_sound_default(u32 id)
{
    play_sound(id, -1);
}

static inline void bro_clear_flag(struct ChuckolaBro *bro, u32 mask)
{
    bro->flags &= ~mask;
}

/* Fires the barrier of a brother: the rock flies away from the middle of the pair. */
static inline void fire_rock(struct ChuckolaRock *rock, struct ChuckolaBro *bro)
{
    s32 distance;

    bro_clear_flag(bro, CHUCKOLA_BRO_BARRIER);
    play_sound_default(SE_CHUCKOLA_FIRE);
    rock->time = ROCK_LIFETIME;
    sprite_set_anim(rock->base.sprite, CHUCKOLA_ANIM_ROCK_FIRED, 0, NULL, 0);
    distance = bro->distance;
    rock->velocity.x = -distance * (bro->cosine >> 3);
    rock->velocity.z = distance * (bro->sine >> 3);
    rock->state = ROCK_FIRED;
}

static inline void pair_reset(struct ChuckolaPair *pair)
{
    pair->turnSpeed = CHUCKOROKS_TURN_SPEED;
    pair->catchable = 0;
    bro_clear_flag(pair->bros[0], CHUCKOLA_BRO_HIT | CHUCKOLA_BRO_BARRIER);
    bro_clear_flag(pair->bros[1], CHUCKOLA_BRO_HIT | CHUCKOLA_BRO_BARRIER);
}

static inline void trail_step(struct MiniObj *trail, struct MiniObjList *list)
{
    if (trail->sprite->flags.bits.hold)
    {
        mini_obj_list_unlink(list, trail);
        if (trail != NULL)
            MINI_OBJ_DELETE(trail);
    }
}

static inline void time_reset(struct TimeBar *bar)
{
    bar->elapsed = 0;
    bar->boostFrames = 0;
}

static inline void time_boost(struct TimeBar *bar, s32 frames)
{
    bar->boostFrames += frames;
}

static inline u32 time_is_over(struct TimeBar *bar)
{
    if (bar->elapsed >= bar->limit)
        return 1;
    else
        return 0;
}

static inline void time_bar_delete(struct TimeBar *bar)
{
    if (bar->label != NULL)
        MINI_OBJ_DELETE(bar->label);
    if (bar->icon != NULL)
        MINI_OBJ_DELETE(bar->icon);
    heap_delete(bar);
}

/* One frame of the pair: the d-pad moves it, A and B turn it (a hit of one brother turns it too), R and L
 * fire the barriers. */
void chuckola_pair_step(struct ChuckolaPair *pair, void *region, struct MiniObjList *list)
{
    s32 i;
    struct KeyRecord *keys = &gSys.keys[0];
    u32 moved;
    s32 stepZ;
    u32 turn;
    s32 stepX;
    u32 dpad;
    struct ChuckolaRock *rock;

    moved = 0;
    turn = 0;
    stepZ = 0;
    stepX = 0;
    if (pair->mode == PAIR_PLAY)
    {
        if (keys->held & DPAD_ANY)
        {
            dpad = (keys->held >> 4) & 0xF;
            stepX = gChuckolaDirectionSteps[dpad][0];
            stepZ = gChuckolaDirectionSteps[dpad][1];
        }
        if (pair->bros[0]->hitTime + pair->bros[1]->hitTime > 0)
        {
            if (pair->bros[0]->hitTime != 0)
                turn = 4;
            if (pair->bros[1]->hitTime != 0)
                turn -= 4;
        }
        else
        {
            if (keys->held & B_BUTTON)
                turn = 2;
            if (keys->held & A_BUTTON)
                turn -= 2;
        }
        if (stepX != 0 || stepZ != 0 || turn != 0)
            moved = 1;
        if ((keys->pressed & R_BUTTON) && bro_has_flag(pair->bros[0], CHUCKOLA_BRO_BARRIER))
        {
            rock = chuckola_rock_init(heap_new(sizeof(struct ChuckolaRock), 0, gHeapTagChuckolaRock, 0),
                                      &pair->bros[0]->base.pos, &pair->pos, ROCK_THROWN);
            mini_obj_list_append(list, &rock->base);
            chuckola_rock_fire(rock, pair->bros[0]);
        }
        else if ((keys->pressed & L_BUTTON) && bro_has_flag(pair->bros[1], CHUCKOLA_BRO_BARRIER))
        {
            rock = chuckola_rock_init(heap_new(sizeof(struct ChuckolaRock), 0, gHeapTagChuckolaRock, 0),
                                      &pair->bros[1]->base.pos, &pair->pos, ROCK_THROWN);
            mini_obj_list_append(list, &rock->base);
            chuckola_rock_fire(rock, pair->bros[1]);
        }
    }
    pair->angle = (pair->angle + turn) & 0xFF;
    pair->bros[0]->sine = pair->bros[1]->sine = pair->sine = SINE(pair->angle);
    pair->bros[0]->cosine = pair->bros[1]->cosine = pair->cosine = COSINE(pair->angle);
    pair->step.x = stepX;
    pair->step.z = stepZ;
    chuckola_field_keep_inside(region, &pair->pos, &pair->step);
    for (i = 0; i < 2; i++)
    {
        mini_obj_keep_frame(&pair->bros[i]->base);
        mini_obj_run_script(&pair->bros[i]->base);
    }
    chuckola_pair_place(pair, moved);
}

/* Sets up a rock or a Barrier Mushroom that flies from src towards dst. */
struct ChuckolaRock *chuckola_rock_init(struct ChuckolaRock *rock, struct Vec3 *src, struct Vec3 *dst,
                                        u32 kind)
{
    u32 angle;
    s32 sinValue;
    s32 cosValue;

    mini_obj_init(&rock->base, CHUCKOLA_OBJ_ROCK);
    rock->base.vtable = gClassChuckolaRock;
    angle = arc_tan2((dst->x - src->x) >> 8, (dst->z - src->z) >> 8) >> 8;
    rock->angle = angle;
    sinValue = gSineTable[angle] / 64;
    cosValue = gCosineTable[angle] / 64;
    rock->velocity.y = 0;
    rock->time = ROCK_LIFETIME;
    if (kind != ROCK_BARRIER_MUSHROOM)
    {
        mini_obj_create_sprite(&rock->base, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_ROCK, 2);
        rock->state = ROCK_THROWN;
        rock->velocity.x = (cosValue * 9) >> 3;
        rock->velocity.z = (sinValue * 9) >> 3;
        mini_obj_set_pos(&rock->base, src->x + rock->velocity.x, 0, src->z + rock->velocity.z);
    }
    else
    {
        mini_obj_create_sprite(&rock->base, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_MUSHROOM, 2);
        rock->state = ROCK_BARRIER_MUSHROOM;
        rock->velocity.x = (cosValue * 208) >> 8;
        rock->velocity.z = (sinValue * 208) >> 8;
    }
    return rock;
}

/* A rock that comes near a Chuckorok on its orbit hits it: within `small` px of a hurt one, `big` px of
 * another. */
#define HIT_CHUCKOROKS(small, big)                                      \
    for (chuckorok = (struct Chuckorok *)objs->head; chuckorok != NULL; \
         chuckorok = (struct Chuckorok *)chuckorok->base.next)          \
    {                                                                   \
        if (chuckorok->base.kind == CHUCKOLA_OBJ_CHUCKOROK)             \
        {                                                               \
            dx = (rock->base.pos.x - chuckorok->base.pos.x) >> 8;       \
            dy = (rock->base.pos.z - chuckorok->base.pos.z) >> 8;       \
            distSq = dx * dx + dy * dy;                                 \
            if (IS_HURT(chuckorok))                                     \
            {                                                           \
                if (distSq < (small) * (small))                         \
                {                                                       \
                    HIT_CHUCKOROK(rock, chuckorok);                     \
                    break;                                              \
                }                                                       \
            }                                                           \
            else if (distSq < (big) * (big))                            \
            {                                                           \
                HIT_CHUCKOROK(rock, chuckorok);                         \
                break;                                                  \
            }                                                           \
        }                                                               \
    }

#define HIT_CHUCKOROK(rock, chuckorok)                    \
    (chuckorok)->base.kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY; \
    (chuckorok)->state = CHUCKOROK_HIT;                   \
    (rock)->time = ROCK_LIFETIME;                         \
    (rock)->state = ROCK_HIT

/* One frame of a rock: it flies on and hits whatever its state says, then fades away. */
void chuckola_rock_step(struct ChuckolaRock *rock, struct ChuckolaPair *pair, struct MiniObjList *objs)
{
    struct Chuckorok *chuckorok;
    s32 dx;
    s32 dy;
    s32 distSq;
    s32 relX;
    s32 relY;
    s32 proj;
    s32 cross;
    s32 dist;
    s32 insideSegment;

    vec3_add(&rock->base.pos, &rock->velocity);
    switch (rock->state)
    {
    case ROCK_BARRIER_MUSHROOM:
        if (!chuckola_rock_try_catch(rock, pair->bros[0]))
            chuckola_rock_try_catch(rock, pair->bros[1]);
        if (--rock->time <= 0)
            rock->state = ROCK_VANISH;
        break;
    case ROCK_THROWN:
        dx = (pair->lineEnd.x - pair->lineStart.x) >> 8;
        dy = (pair->lineEnd.z - pair->lineStart.z) >> 8;
        distSq = dx * dx + dy * dy;
        relX = (rock->base.pos.x - pair->lineStart.x) >> 8;
        relY = (rock->base.pos.z - pair->lineStart.z) >> 8;
        proj = relX * dx + relY * dy;
        if (distSq < proj)
        {
            relX = (pair->lineEnd.x - rock->base.pos.x) >> 8;
            relY = (pair->lineEnd.z - rock->base.pos.z) >> 8;
            proj = relX * dx + relY * dy;
        }
        if (proj < 0)
        {
            dist = SQRT(relX * relX + relY * relY);
            insideSegment = 0;
        }
        else
        {
            dist = DIV((cross = relX * dy - relY * dx) < 0 ? -cross : cross, SQRT(distSq));
            insideSegment = 1;
        }
        if (dist <= 3)
        {
            play_sound(SE_CHUCKOLA_BOUNCE, -1);
            rock->time = ROCK_LIFETIME;
            sprite_set_anim(rock->base.sprite, CHUCKOLA_ANIM_ROCK_BOUNCED, 0, NULL, 0);
            sprite_set_anim(pair->line->sprite, CHUCKOLA_ANIM_LINE, 0, NULL, 0);
            pair->line->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            dx = pair->lineEnd.x - pair->lineStart.x;
            dy = pair->lineEnd.z - pair->lineStart.z;
            proj = DIV((rock->velocity.x * dx + rock->velocity.z * dy) << 4, (dx * dx + dy * dy) >> 8);
            dx = (((dx * proj) >> 12) - rock->velocity.x) << 1;
            dy = (((dy * proj) >> 12) - rock->velocity.z) << 1;
            if (insideSegment)
            {
                rock->velocity.x += dx;
                rock->velocity.z += dy;
            }
            else
            {
                rock->velocity.x = -rock->velocity.x;
                rock->velocity.z = -rock->velocity.z;
            }
            rock->velocity.x += pair->step.x >> 1;
            rock->velocity.z += pair->step.z >> 1;
            rock->state = ROCK_BOUNCED;
        }
        else if (dist <= 6)
        {
            if (!chuckola_rock_touches(rock, pair->bros[0]))
                chuckola_rock_touches(rock, pair->bros[1]);
        }
        if (--rock->time <= 0)
            rock->state = ROCK_VANISH;
        break;
    case ROCK_BOUNCED:
        HIT_CHUCKOROKS(10, 18);
        if (--rock->time <= 0)
            rock->state = ROCK_VANISH;
        break;
    case ROCK_FIRED:
        HIT_CHUCKOROKS(12, 24);
        if (--rock->time <= 0)
            rock->state = ROCK_VANISH;
        break;
    case ROCK_VANISH:
        rock->time = 0;
        rock->state = ROCK_FADE;
    case ROCK_FADE:
        if (++rock->time > 9)
        {
            DELETE_OBJ(objs, rock);
            return;
        }
        rock->base.sprite->scaleX = rock->base.sprite->scaleY = smoothstep_lerp(0x100, 0x10, 10, rock->time);
        break;
    case ROCK_HIT:
        rock->velocity.z = 0;
        rock->velocity.x = 0;
        rock->time = 0;
        rock->state = ROCK_HIT_FADE;
    case ROCK_HIT_FADE:
        if (++rock->time > 19)
        {
            DELETE_OBJ(objs, rock);
            return;
        }
        rock->base.sprite->scaleX = rock->base.sprite->scaleY = smoothstep_lerp(0x200, 0x10, 20, rock->time);
        break;
    }
}

/* A rock against a brother: within 7 px it hits him, or fires his barrier. Returns whether it touched him. */
u8 chuckola_rock_touches(struct ChuckolaRock *rock, struct ChuckolaBro *bro)
{
    s32 dx;
    s32 dz;

    if (bro->hitTime == 0)
    {
        dx = rock->base.pos.x - bro->base.pos.x;
        dz = rock->base.pos.z - bro->base.pos.z;
        if (((dx * dx + dz * dz) >> 8) < ((7 * 7) << 8))
        {
            if (!bro_has_flag(bro, CHUCKOLA_BRO_BARRIER))
            {
                if (!bro_has_flag(bro, CHUCKOLA_BRO_NO_HITS))
                {
                    play_sound(SE_CHUCKOLA_HIT, -1);
                    bro->hitTime = 60;
                    bro_set_flag(bro, CHUCKOLA_BRO_HIT);
                    rock->state = ROCK_HIT;
                }
            }
            else
            {
                fire_rock(rock, bro);
            }
            return 1;
        }
    }
    return 0;
}

/* Sets up a Chuckorok: it comes in from twice the radius of its orbit, over moveTime + 60 frames. */
struct Chuckorok *chuckorok_init(struct Chuckorok *chuckorok, s32 centerX, s32 centerZ, s32 angle,
                                 u32 radiusX, u32 radiusZ, s32 moveTime)
{
    s32 orbitX;
    s32 orbitZ;
    s32 startX;
    s32 startZ;
    struct Sprite *sprite;

    mini_obj_init(&chuckorok->base, CHUCKOLA_OBJ_CHUCKOROK);
    chuckorok->base.vtable = gClassChuckorok;
    mini_obj_create_sprite(&chuckorok->base, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOROK_ANIM_THROW, 2);
    chuckorok->base.sprite->flags.bits.hold = 1;
    sprite = chuckorok->base.sprite;
    sprite->scaleY = 0x200;
    sprite->scaleX = 0x200;
    chuckorok->stateTimer = 0;
    chuckorok->hitTimer = 0;
    chuckorok->angle = angle;
    chuckorok->baseAngle = angle;
    chuckorok->radiusX = radiusX;
    chuckorok->radiusZ = radiusZ;
    chuckorok->flags = 0;
    chuckorok->hits = 0;
    chuckorok->idleTime = rand_scaled(0, 128);
    vec3_set(&chuckorok->center, centerX, 0, centerZ);
    startX = centerX + (((SINE(angle)) * radiusX) << 1);
    startZ = (((COSINE(angle)) * radiusZ) << 1) + centerZ;
    mini_obj_set_pos(&chuckorok->base, startX, 0, startZ);
    orbitX = centerX + (SINE(angle)) * radiusX;
    orbitZ = (COSINE(angle)) * radiusZ + centerZ;
    mini_obj_move_to(&chuckorok->base, orbitX, 0, orbitZ, moveTime + 60, MOVE_EASED);
    mini_obj_set_script(&chuckorok->base, gChuckorokWaitScript);
    chuckorok->state = CHUCKOROK_APPEAR;
    return chuckorok;
}

/* One frame of a Chuckorok, which always looks at the pair. Returns whether it is free to throw something. */
u8 chuckorok_step(struct Chuckorok *chuckorok, struct ChuckolaPair *pair, u32 turn, struct MiniObjList *list)
{
    struct ChuckolaRock *rock;
    struct Sprite *sprite;
    struct MiniObj *trail;
    u32 pairMode;
    s32 scale;

    chuckorok->angle = (turn + chuckorok->baseAngle) & 0xFF;
    mini_obj_keep_frame(&chuckorok->base);
    mini_obj_run_script(&chuckorok->base);
    switch (chuckorok->state)
    {
    case CHUCKOROK_APPEAR:
        if (mini_obj_is_done(&chuckorok->base))
        {
            play_sound(SE_CHUCKOROK_IN_PLACE, -1);
            chuckorok->base.kind = CHUCKOLA_OBJ_CHUCKOROK;
            chuckorok->state = CHUCKOROK_ORBIT;
            sprite = chuckorok->base.sprite;
            sprite->scaleY = 0x100;
            sprite->scaleX = 0x100;
        }
        else
        {
            scale = smoothstep_lerp(0x200, 0x100, 60, chuckorok->stateTimer);
            sprite = chuckorok->base.sprite;
            sprite->scaleY = scale;
            sprite->scaleX = scale;
            chuckorok->stateTimer++;
        }
        break;
    case CHUCKOROK_ORBIT:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            chuckorok->state = CHUCKOROK_FADE_OUT;
            chuckorok->base.kind = CHUCKOLA_OBJ_CHUCKOROK_AWAY;
        }
        else if (pairMode != PAIR_CHUCKOROKS_STOP)
        {
            chuckorok->idleTime++;
            chuckorok_orbit(chuckorok);
        }
        break;
    case CHUCKOROK_CHARGE:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            DELETE_OBJ(list, chuckorok);
            return 0;
        }
        if (pairMode != PAIR_CHUCKOROKS_STOP)
            chuckorok_orbit(chuckorok);
        if (++chuckorok->stateTimer >= 30)
        {
            rock = chuckola_rock_init(heap_new(sizeof(struct ChuckolaRock), 0, gHeapTagChuckolaRock, 0),
                                      &chuckorok->base.pos, chuckorok->target, chuckorok->rockKind);
            mini_obj_list_append(list, &rock->base);
            if (IS_HURT(chuckorok))
            {
                mini_obj_set_pos(&rock->base, chuckorok->base.pos.x + (rock->velocity.x << 3), 0,
                                 chuckorok->base.pos.z + (rock->velocity.z << 3));
                sprite_set_anim(chuckorok->base.sprite, CHUCKOROK_ANIM_HURT_THROW, 0, NULL, 0);
            }
            else
            {
                mini_obj_set_pos(&rock->base, chuckorok->base.pos.x + (rock->velocity.x << 4), 0,
                                 chuckorok->base.pos.z + (rock->velocity.z << 4));
                sprite_set_anim(chuckorok->base.sprite, CHUCKOROK_ANIM_THROW, 0, NULL, 0);
            }
            chuckorok->base.sprite->flags.bits.mode = ANIM_HOLD_LAST;
            chuckorok->state = CHUCKOROK_THROWN;
        }
        break;
    case CHUCKOROK_THROWN:
        pairMode = pair->mode;
        if (pairMode == PAIR_ENDING)
        {
            DELETE_OBJ(list, chuckorok);
            return 0;
        }
        if (pairMode != PAIR_CHUCKOROKS_STOP)
            chuckorok_orbit(chuckorok);
        if (chuckorok->base.sprite->flags.bits.hold)
        {
            chuckorok->idleTime = rand_scaled(0, 128);
            SHOW_CHUCKOROK(chuckorok, CHUCKOROK_ANIM_THROW, CHUCKOROK_ANIM_HURT_THROW);
            chuckorok->base.sprite->flags.bits.hold = 1;
            chuckorok->state = CHUCKOROK_ORBIT;
        }
        break;
    case CHUCKOROK_HIT:
        play_sound(SE_CHUCKOROK_HIT, -1);
        pair->turnSpeed = -pair->turnSpeed;
        pair->score++;
        pair->catchable++;
        SHOW_CHUCKOROK(chuckorok, CHUCKOROK_ANIM_HIT, CHUCKOROK_ANIM_HURT_HIT);
        mini_obj_move_to(&chuckorok->base, ORBIT_X(chuckorok, 2), 0, ORBIT_Z(chuckorok, 2), 60, MOVE_STEADY);
        chuckorok->state = CHUCKOROK_KNOCKED;
        chuckorok->hits++;
        /* fall through */
    case CHUCKOROK_KNOCKED:
        if (++chuckorok->hitTimer >= 60)
        {
            chuckorok->stateTimer = 0;
            mini_obj_hide(&chuckorok->base);
            chuckorok->state = CHUCKOROK_GONE;
        }
        else if ((chuckorok->hitTimer & 7) == 1)
        {
            trail = heap_new(sizeof(struct MiniObj), 1, gHeapTagChuckolaTrail, 0);
            mini_obj_list_append(list,
                                 chuckola_trail_init(trail, &chuckorok->base.pos, SINE(chuckorok->angle) << 3,
                                                     COSINE(chuckorok->angle) << 3));
        }
        break;
    case CHUCKOROK_FADE_OUT:
        if (++chuckorok->hitTimer >= 60)
        {
            DELETE_OBJ(list, chuckorok);
            return 0;
        }
        scale = smoothstep_lerp(0x100, 0x10, 60, chuckorok->hitTimer);
        sprite = chuckorok->base.sprite;
        sprite->scaleY = scale;
        sprite->scaleX = scale;
        break;
    case CHUCKOROK_GONE:
        if (pair->mode == PAIR_ENDING)
        {
            DELETE_OBJ(list, chuckorok);
            return 0;
        }
        if (++chuckorok->stateTimer >= 120)
        {
            chuckorok->hitTimer = 0;
            chuckorok->stateTimer = 0;
            chuckorok->state = CHUCKOROK_REAPPEAR;
        }
        break;
    case CHUCKOROK_REAPPEAR:
        if (pair->mode == PAIR_ENDING)
        {
            DELETE_OBJ(list, chuckorok);
            return 0;
        }
        chuckorok->idleTime = rand_scaled(0, 128);
        mini_obj_show(&chuckorok->base);
        SHOW_CHUCKOROK(chuckorok, CHUCKOROK_ANIM_THROW, CHUCKOROK_ANIM_HURT_THROW);
        chuckorok->base.sprite->flags.bits.hold = 1;
        mini_obj_set_pos(&chuckorok->base, ORBIT_X(chuckorok, 2), 0, ORBIT_Z(chuckorok, 2));
        mini_obj_move_to(&chuckorok->base, ORBIT_X(chuckorok, 1), 0, ORBIT_Z(chuckorok, 1), 60, MOVE_EASED);
        chuckorok->state = CHUCKOROK_APPEAR;
        break;
    }
    chuckorok->base.sprite->rotation = arc_tan2(((pair->pos.z - chuckorok->base.pos.z) << 8) >> 16,
                                                ((pair->pos.x - chuckorok->base.pos.x) << 8) >> 16);
    if (chuckorok->state == CHUCKOROK_ORBIT)
        return 1;
    return 0;
}

struct TimeBar *time_bar_init(struct TimeBar *bar)
{
    bar->icon = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagChuckolaRock, 0), 0);
    mini_obj_create_sprite(bar->icon, 4, SPRITE_CHUCKOLA_BOUNCE, 0, CHUCKOLA_ANIM_HOST_WALK, 2);
    bar->icon->pos.y = 160 << 8;
    bar->label = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagTimeBarGoal, 0), 0);
    mini_obj_create_sprite(bar->label, 4, SPRITE_CHUCKOLA_BOUNCE, 0, gCounterSpriteRecordByLang[gSys.lang],
                           2);
    bar->label->pos.x = TIME_BAR_END;
    bar->label->pos.y = 160 << 8;
    bar->boostFrames = 0;
    bar->elapsed = 0;
    bar->limit = 2 * 60 * 60;
    time_bar_step(bar);
    return bar;
}

/* One frame of the clock: the host walks on, or runs at four times the speed while boostFrames last. */
void time_bar_step(struct TimeBar *bar)
{
    mini_obj_keep_frame(bar->icon);
    if (bar->elapsed < bar->limit)
    {
        if (bar->boostFrames != 0)
        {
            bar->boostFrames--;
            bar->elapsed += 4;
            bar->icon->anim = TIME_BAR_ANIM_RUN;
        }
        else
        {
            bar->elapsed++;
            bar->icon->anim = TIME_BAR_ANIM_WALK;
        }
        bar->icon->pos.x = lerp_step(TIME_BAR_START, TIME_BAR_END, bar->limit, bar->elapsed);
    }
    else
    {
        bar->icon->anim = TIME_BAR_ANIM_WALK;
    }
    if (bar->icon->anim != bar->icon->prevAnim)
    {
        switch (bar->icon->anim)
        {
        case TIME_BAR_ANIM_WALK:
            sprite_set_anim(bar->icon->sprite, CHUCKOLA_ANIM_HOST_WALK, 0, NULL, 0);
            break;
        case TIME_BAR_ANIM_RUN:
            sprite_set_anim(bar->icon->sprite, CHUCKOLA_ANIM_HOST_RUN, 0, NULL, 0);
            break;
        }
    }
    mini_obj_place_sprites(bar->icon, 0, 0);
    bar->icon->sprite->depth = 0;
    mini_obj_place_sprites(bar->label, 0, 0);
    bar->label->sprite->depth = 4;
}

/* Moves pos by vel but not over the edge of the field. A step straight against a cut corner turns to go along
 * it; if that does not work either, the edge stops it. */
void chuckola_field_keep_inside(void *unused, struct Vec3 *pos, struct Vec3 *vel)
{
    s32 turned;
    s32 x, y;
    s32 dx, dy;
    s32 d;

    turned = 0;
    for (;;)
    {
        x = pos->x + vel->x;
        y = pos->z + vel->z;
        if (vel->x < 0 && vel->z == 0)
        {
            if (y < CORNER_LOW)
            {
                if (x < CORNER_LOW)
                {
                    dx = x - FIELD_LOW;
                    dy = pos->z - FIELD_LOW;
                    if (dx + dy < CORNER_SIZE - 1)
                    {
                        if (turned != 0)
                            x = CORNER_LOW - 1 - dy;
                        else
                        {
                            STEP_ALONG(vel, DPAD_LEFT | DPAD_DOWN);
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (y >= CORNER_HIGH && x < CORNER_LOW)
            {
                dx = x - FIELD_LOW;
                d = CORNER_HIGH;
                dy = pos->z - d;
                if (pos->z < -CORNER_HIGH)
                    d = 0;
                if (dx < dy)
                {
                    if (turned != 0)
                        x = pos->z - (CORNER_HIGH - FIELD_LOW);
                    else
                    {
                        STEP_ALONG(vel, DPAD_LEFT | DPAD_UP);
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x > 0 && vel->z == 0)
        {
            if (y < CORNER_LOW)
            {
                if (x >= CORNER_HIGH)
                {
                    dx = x - CORNER_HIGH;
                    dy = y - FIELD_LOW;
                    if (dx > dy)
                    {
                        if (turned != 0)
                            x = y + (CORNER_HIGH - FIELD_LOW);
                        else
                        {
                            STEP_ALONG(vel, DPAD_RIGHT | DPAD_DOWN);
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (y >= CORNER_HIGH && x >= CORNER_HIGH)
            {
                dx = x - CORNER_HIGH;
                dy = y - CORNER_HIGH;
                if (dx + dy >= CORNER_SIZE)
                {
                    if (turned != 0)
                        x = FIELD_HIGH - 1 - dy;
                    else
                    {
                        STEP_ALONG(vel, DPAD_RIGHT | DPAD_UP);
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->z < 0 && vel->x == 0)
        {
            if (x < CORNER_LOW)
            {
                if (y < CORNER_LOW)
                {
                    dx = x - FIELD_LOW;
                    dy = y - FIELD_LOW;
                    if (dx + dy < CORNER_SIZE - 1)
                    {
                        if (turned != 0)
                            y = CORNER_LOW - 1 - dx;
                        else
                        {
                            STEP_ALONG(vel, DPAD_RIGHT | DPAD_UP);
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (x >= CORNER_HIGH && y < CORNER_LOW)
            {
                dx = x - CORNER_HIGH;
                dy = y - FIELD_LOW;
                if (dx > dy)
                {
                    if (turned != 0)
                        y = x - (CORNER_HIGH - FIELD_LOW);
                    else
                    {
                        STEP_ALONG(vel, DPAD_LEFT | DPAD_UP);
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->z > 0 && vel->x == 0)
        {
            if (x < CORNER_LOW)
            {
                if (y >= CORNER_HIGH)
                {
                    dx = x - FIELD_LOW;
                    dy = y - CORNER_HIGH;
                    if (dx < dy)
                    {
                        if (turned != 0)
                            y = x + (CORNER_HIGH - FIELD_LOW);
                        else
                        {
                            STEP_ALONG(vel, DPAD_RIGHT | DPAD_DOWN);
                            turned = 1;
                            continue;
                        }
                    }
                }
            }
            else if (x >= CORNER_HIGH && y >= CORNER_HIGH)
            {
                dx = x - CORNER_HIGH;
                dy = y - CORNER_HIGH;
                if (dx + dy >= CORNER_SIZE)
                {
                    if (turned != 0)
                        y = FIELD_HIGH - 1 - dx;
                    else
                    {
                        STEP_ALONG(vel, DPAD_LEFT | DPAD_DOWN);
                        turned = 1;
                        continue;
                    }
                }
            }
        }
        else if (vel->x < 0 && vel->z < 0)
        {
            if (x < CORNER_LOW && y < CORNER_LOW)
            {
                dx = x - FIELD_LOW;
                dy = y - FIELD_LOW;
                if (dx + dy < CORNER_SIZE - 1)
                {
                    d = ((CORNER_SIZE - 1 - dy - dx) >> 1) + FIELD_LOW;
                    x = dx + d;
                    y = dy + d;
                }
            }
        }
        else if (vel->x > 0 && vel->z > 0)
        {
            if (x >= CORNER_HIGH && y >= CORNER_HIGH)
            {
                dx = x - CORNER_HIGH;
                dy = y - CORNER_HIGH;
                if (dx + dy >= CORNER_SIZE)
                {
                    d = ((CORNER_SIZE - 1 - dy - dx) >> 1) + CORNER_HIGH;
                    x = dx + d;
                    y = dy + d;
                }
            }
        }
        else if (vel->x < 0 && vel->z > 0)
        {
            if (x < CORNER_LOW && y >= CORNER_HIGH)
            {
                dx = x - FIELD_LOW;
                dy = y - CORNER_HIGH;
                if (dx < dy)
                {
                    d = ((dy - dx) >> 1) + dx;
                    x = d + FIELD_LOW;
                    y = d + CORNER_HIGH;
                }
            }
        }
        else if (vel->x > 0 && vel->z < 0)
        {
            if (x >= CORNER_HIGH && y < CORNER_LOW)
            {
                dx = x - CORNER_HIGH;
                dy = y - FIELD_LOW;
                if (dx > dy)
                {
                    d = ((dx - dy) >> 1) + dy;
                    x = d + CORNER_HIGH;
                    y = d + FIELD_LOW;
                }
            }
        }
        break;
    }
    if (x < FIELD_LOW)
        x = FIELD_LOW;
    if (x >= FIELD_HIGH)
        x = FIELD_HIGH - 1;
    if (y < FIELD_LOW)
        y = FIELD_LOW;
    if (y >= FIELD_HIGH)
        y = FIELD_HIGH - 1;
    pos->x = x;
    pos->z = y;
}

extern const u8 gHeapTagChuckolaFade[];
extern const u8 gHeapTagChuckolaObjs[];
extern const u8 gHeapTagChuckolaWindow[];
extern const u8 gHeapTagChuckolaDrawTask[];
extern const struct TaskClass gClassChuckolaDrawTask[];
extern const u8 gHeapTagChuckolaBanner[];
extern const u8 gHeapTagChuckolaField[];
extern const u8 gHeapTagChuckolaTimeBar[];
extern const u8 gHeapTagChuckolaScore[];
extern const u8 gHeapTagChuckolaPair[];
extern const u8 gChuckolaTiles[];
extern const u8 gChuckolaFieldMap[];
extern const u8 gChuckolaFloorMap[];
extern const u8 gChuckolaPalettesBright[];
extern const u8 gChuckolaPalettes[];
extern void *gHBlankScrollRows;

/* chuckola_draw_task_init, inline */
static inline struct MiniDrawTask *chuckola_draw_task(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    task_insert(&drawTask->task, prio, tag);
    drawTask->task.vtable = gClassChuckolaDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}

/* What the host says, from his place on the clock */
#define CHUCKOLA_HOST_SAYS(game, text)                                                \
    dialog_say((game)->window, LANG_TEXT(text), (game)->timeBar->icon->sprite->x + 8, \
               (game)->timeBar->icon->sprite->y - 16, 0)

struct ChuckolaGame *chuckola_game_init(struct ChuckolaGame *game, u8 prio, const u8 *tag)
{
    u16 slots;
    struct MiniDrawTask *task;
    s32 i;

    task_insert(&game->task, prio, tag);
    game->task.vtable = gClassChuckolaGame;
    timer_init_default(&game->wait);
    MINIGAME_FADE(&game->wait, FADE_FROM_BLACK, gHeapTagChuckolaFade);
    game->stage = CHUCKOLA_GAME_START;
    game->step = 0;
    game->stepTime = 0;
    game->record = 0;
    game->flags = 0;
    game->wavePhase = 0;
    game->turn = 0;
    game->bestScore = CHUCKOLA_FIRST_RECORD;
    game_flag_set(FLAG_CHUCKOLA_NEW_BEST, 0);
    write_var(VAR_CHUCKOLA_BEST_SCORE, 0);
    game->record = read_var(VAR_CHUCKOLA_RECORD);
    if (game->record < CHUCKOLA_FIRST_RECORD)
        game->record = CHUCKOLA_FIRST_RECORD;
    if (!game_flag_get(FLAG_CHUCKOLA_VISITED))
    {
        game_flag_set(FLAG_CHUCKOLA_VISITED, 1);
        game->flags |= CHUCKOLA_GAME_OFFER_TUTORIAL | CHUCKOLA_GAME_FIRST_TIME;
    }
    if (game_flag_get(FLAG_CHUCKOLA_RECORD_SET))
        game->flags |= CHUCKOLA_GAME_RECORD_SET;
    LOAD_SPRITE(4, SPRITE_CHUCKOLA_BOUNCE);
    obj_palettes_load(4, SPRITE_CHUCKOLA_BOUNCE, 0, 0, 0, &slots, -1);
    LOAD_SPRITE(3, SPRITE_CHUCKOLA_TRAIL);
    obj_palettes_load(3, SPRITE_CHUCKOLA_TRAIL_COLORS, 0, 0, 0, &slots, -1);
    game->objs = mini_obj_list_init(heap_new(sizeof(struct MiniObjList), 0, gHeapTagChuckolaObjs, 0));
    game->window =
        dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagChuckolaWindow, 0), 1, 2, 0x17, 0xD);
    dialog_set_sound(game->window, SE_CHUCKOLA_TALK);
    task = chuckola_draw_task(heap_new(sizeof(struct MiniDrawTask), 0, gHeapTagChuckolaDrawTask, 0), 8,
                              gHeapTagChuckolaDrawTask);
    game->drawTask = task;
    task->task.parent = &game->task;
    game->banner = banner_init(heap_new(sizeof(struct Banner), 0, gHeapTagChuckolaBanner, 0));
    game->field = heap_new(4, 0, gHeapTagChuckolaField, 0);
    game->timeBar = time_bar_init(heap_new(sizeof(struct TimeBar), 0, gHeapTagChuckolaTimeBar, 0));
    game->scoreLabel = number_label_init(heap_new(sizeof(struct NumberLabel), 0, gHeapTagChuckolaScore, 0));
    vram_load_packed(gChuckolaTiles, (void *)VRAM);
    vram_load_packed(gChuckolaFieldMap, (void *)(VRAM + 0x7000));
    vram_load_packed(gChuckolaFloorMap, (void *)(VRAM + 0x7800));
    if (gSys.gbPlayer == 1)
        vram_load_packed(gChuckolaPalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gChuckolaPalettes, BG_PALETTE(0));
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(14) | BGCNT_WRAP;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(15) | BGCNT_WRAP;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    game->pair = chuckola_pair_init(heap_new(sizeof(struct ChuckolaPair), 0, gHeapTagChuckolaPair, 0),
                                    game->objs, FIELD_CENTER, 0, FIELD_CENTER);
    game->view = scroller_init(heap_new(sizeof(struct Scroller), 0, gHeapTagChuckolaScore, 0), 4);
    chuckola_game_draw(game);
    for (i = 0; i < 256; i++)
    {
        s32 value = gSineTable[(i * 8) & 0xFF];
        s32 sine;

        if (value < 0)
            value += 63;
        sine = value >> 6;
        value = COSINE(i * 8);
        game->scroll[i][0] = (value >> 6) + 8;
        game->scroll[i][1] = (sine >> 7) + 48;
    }
    gHBlankScrollRows = game->scroll;
    set_irq_callback(IRQ_SLOT_VBLANK, start_hblank_scroll_dma);
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = 0xFFFF;
    return game;
}

void chuckola_game_destroy(struct ChuckolaGame *game, u32 flags)
{
    game->task.vtable = gClassChuckolaGame;
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    REG_DMA0CNT_H = 0;
    if (game->view != NULL)
        scroller_destroy(game->view, 3);
    if (game->pair != NULL)
        heap_delete(game->pair);
    if (game->scoreLabel != NULL)
        number_label_destroy(game->scoreLabel, 3);
    if (game->timeBar != NULL)
        time_bar_delete(game->timeBar);
    if (game->field != NULL)
        heap_delete(game->field);
    if (game->banner != NULL)
        banner_destroy(game->banner, 3);
    if (game->drawTask != NULL)
        task_delete(&game->drawTask->task);
    if (game->window != NULL)
        dialog_destroy(game->window, 3);
    if (game->objs != NULL)
        MINI_OBJ_DELETE(game->objs);
    minigame_free_sprites();
    task_resume(game->task.parent);
    timer_destroy(&game->wait, 2);
    task_remove(&game->task, flags);
}

/* One frame of Chuckola Bounce. */
void chuckola_game_step(struct ChuckolaGame *game)
{
    rand_scaled(0, 2);
    switch (game->stage)
    {
    case CHUCKOLA_GAME_START:
        gSys.palMask = -1;
        music_play(0, SONG_MINIGAME, -1);
        game->stage = CHUCKOLA_GAME_FADE_IN;
    case CHUCKOLA_GAME_FADE_IN:
        if (timer_tick(&game->wait))
            game->stage = CHUCKOLA_GAME_MENU;
        else
            chuckola_pair_step(game->pair, game->field, game->objs);
        break;
    case CHUCKOLA_GAME_MENU:
        chuckola_game_menu(game);
        break;
    case CHUCKOLA_GAME_TUTORIAL:
        chuckola_game_tutorial(game);
        break;
    case CHUCKOLA_GAME_PLAY:
        chuckola_game_play(game);
        break;
    case CHUCKOLA_GAME_PAUSED:
        chuckola_game_paused(game);
        break;
    case CHUCKOLA_GAME_FADE_OUT:
        if (timer_tick(&game->wait))
            game->stage = CHUCKOLA_GAME_EXIT;
        break;
    case CHUCKOLA_GAME_EXIT:
        palette_fill(0);
        music_stop(0);
        write_var(VAR_CHUCKOLA_RECORD, game->record);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        if (game != NULL)
            task_delete(&game->task);
        return;
    }
    scroller_apply(game->view);
    chuckola_game_draw(game);
}

extern const struct MiniObjClass gClassChuckolaTrail[];

/* Makes a Chuckorok throw something at target: it charges first. */
static inline void chuckorok_throw(struct Chuckorok *chuckorok, struct Vec3 *target, u16 rockKind)
{
    chuckorok->target = target;
    chuckorok->rockKind = rockKind;
    chuckorok->stateTimer = 0;
    chuckorok->state = CHUCKOROK_CHARGE;
    SHOW_CHUCKOROK(chuckorok, CHUCKOROK_ANIM_CHARGE, CHUCKOROK_ANIM_HURT_CHARGE);
}

/* The talk before the game: welcome, then the question whether to play, to practice or to leave. */
void chuckola_game_menu(struct ChuckolaGame *game)
{
    struct DialogSpot spot;
    u32 flags;

    spot.x = game->timeBar->icon->sprite->x;
    spot.y = game->timeBar->icon->sprite->y - 24;
    flags = 0;
    switch (game->step)
    {
    case CHUCKOLA_MENU_ASK:
        if (++game->stepTime < 60)
            break;
        game->pair->mode = PAIR_NO_INPUT;
        if (game->flags & CHUCKOLA_GAME_FIRST_TIME)
        {
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_WELCOME), spot.x, spot.y, flags);
            game->step = CHUCKOLA_MENU_WELCOME;
            break;
        }
        if (game->flags & CHUCKOLA_GAME_RECORD_SET)
        {
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_ASK), spot.x, spot.y, flags);
        }
        else
        {
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_FIRST_ASK), spot.x, spot.y, flags);
            if (game->flags & CHUCKOLA_GAME_OFFER_TUTORIAL)
            {
                game->flags &= ~CHUCKOLA_GAME_OFFER_TUTORIAL;
                game->window->startChoice = BORDER_ANSWER_PRACTICE - 1;
                game->window->choice = BORDER_ANSWER_PRACTICE - 1;
            }
        }
        game->step = CHUCKOLA_MENU_ANSWER;
        break;
    case CHUCKOLA_MENU_WELCOME:
        if (dialog_update(game->window) != 0)
            break;
        game->flags &= ~CHUCKOLA_GAME_FIRST_TIME;
        game->step = CHUCKOLA_MENU_ASK;
        break;
    case CHUCKOLA_MENU_ANSWER:
        switch (dialog_update(game->window))
        {
        case DIALOG_YES:
            dialog_close(game->window, 0);
            game->step = CHUCKOLA_MENU_START;
            break;
        case DIALOG_NO:
        case DIALOG_CANCEL:
            dialog_close(game->window, 0);
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_GOODBYE), spot.x, spot.y, flags);
            game->step = CHUCKOLA_MENU_LEAVE;
            break;
        case BORDER_ANSWER_PRACTICE:
            dialog_close(game->window, 0);
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_RULES), spot.x, spot.y, flags);
            game->pair->mode = PAIR_CHUCKOROKS_STOP;
            game->step = CHUCKOLA_MENU_START;
            break;
        }
        break;
    case CHUCKOLA_MENU_START:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        if (game->pair->mode == PAIR_CHUCKOROKS_STOP)
        {
            game->stage = CHUCKOLA_GAME_TUTORIAL;
            game->stepTime = 0;
        }
        else
        {
            game->stage = CHUCKOLA_GAME_PLAY;
        }
        game->step = 0;
        break;
    case CHUCKOLA_MENU_LEAVE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        MINIGAME_FADE(&game->wait, FADE_TO_BLACK, gHeapTagChuckolaFade);
        game->stage = CHUCKOLA_GAME_FADE_OUT;
        break;
    }
    chuckola_pair_step(game->pair, game->field, game->objs);
    sprites_step_anims();
}

extern const u8 gHeapTagChuckorok[];

/* The tutorial: the host explains the rocks, the Barrier Mushroom and the barrier, one after the other. */
void chuckola_game_tutorial(struct ChuckolaGame *game)
{
    struct DialogSpot spot;
    u32 flags;
    struct MiniObj *node;
    struct MiniObj *next;

    spot.x = game->timeBar->icon->sprite->x;
    spot.y = game->timeBar->icon->sprite->y - 24;
    flags = 0;
    switch (game->step)
    {
    case LESSON_CHUCKOROKS_ENTER:
        game->turn = 0;
        if (mini_obj_list_count_kind(game->objs, CHUCKOLA_OBJ_CHUCKOROK) == CHUCKOROKS)
        {
            if (++game->stepTime <= 70)
                break;
            game->stepTime = 0;
            dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_CHUCKOROKS), spot.x, spot.y, flags);
            game->step = LESSON_ROCK_THROWN;
        }
        else
        {
            struct MiniObjList *list = game->objs;
            s32 offset = game->stepTime * sizeof(struct Chuckorok *);
            struct Chuckorok **slot = game->chuckoroks;

            slot = (struct Chuckorok **)((u8 *)slot + offset);
            *slot = NEW_CHUCKOROK(game->stepTime);
            mini_obj_list_append(list, &(*slot)->base);
            game->stepTime++;
        }
        break;
    case LESSON_ROCK_THROWN:
        if (dialog_update(game->window) != 0)
            break;
        game->stepTime = 0;
        dialog_close(game->window, 0);
        chuckorok_throw(game->chuckoroks[5], &game->pair->pos, ROCK_THROWN);
        game->step = LESSON_ROCK_STOPS;
        break;
    case LESSON_ROCK_STOPS:
        if (++game->stepTime <= 60)
            break;
        game->flags |= CHUCKOLA_GAME_HOLD;
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_ROCK), spot.x, spot.y, flags);
        game->step = LESSON_ROCK_TEXT;
        break;
    case LESSON_ROCK_TEXT:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        game->flags &= ~CHUCKOLA_GAME_HOLD;
        game->step = LESSON_ROCK_BOUNCES;
        break;
    case LESSON_ROCK_BOUNCES:
        if (++game->stepTime <= 120)
            break;
        game->flags |= CHUCKOLA_GAME_HOLD;
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_COLOR), spot.x, spot.y, flags);
        game->step = LESSON_COLOR_TEXT;
        break;
    case LESSON_COLOR_TEXT:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        game->flags &= ~CHUCKOLA_GAME_HOLD;
        game->step = LESSON_WAIT_FOR_HIT;
        break;
    case LESSON_WAIT_FOR_HIT:
        if (mini_obj_list_count_kind(game->objs, CHUCKOLA_OBJ_CHUCKOROK) >= CHUCKOROKS)
            break;
        game->stepTime = 0;
        game->step = LESSON_MUSHROOM_THROWN;
        break;
    case LESSON_MUSHROOM_THROWN:
        if (++game->stepTime <= 60)
            break;
        game->stepTime = 0;
        chuckorok_throw(game->chuckoroks[4], &game->pair->bros[0]->base.pos, ROCK_BARRIER_MUSHROOM);
        game->step = LESSON_MUSHROOM_STOPS;
        break;
    case LESSON_MUSHROOM_STOPS:
        if (++game->stepTime <= 60)
            break;
        game->flags |= CHUCKOLA_GAME_HOLD;
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_MUSHROOM), spot.x, spot.y, flags);
        game->step = LESSON_MUSHROOM_TEXT;
        break;
    case LESSON_MUSHROOM_TEXT:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        game->flags &= ~CHUCKOLA_GAME_HOLD;
        game->step = LESSON_CATCH_MUSHROOM;
        game->stepTime = 0;
        break;
    case LESSON_CATCH_MUSHROOM:
        if (!bro_has_flag(game->pair->bros[0], CHUCKOLA_BRO_BARRIER))
            break;
        if (++game->stepTime < 60)
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_BARRIER), spot.x, spot.y, flags);
        game->step = LESSON_BARRIER_TEXT;
        break;
    case LESSON_BARRIER_TEXT:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        chuckorok_throw(game->chuckoroks[1], &game->pair->bros[0]->base.pos, ROCK_THROWN);
        game->step = LESSON_WAIT_FOR_FIRE;
        break;
    case LESSON_WAIT_FOR_FIRE:
        if (mini_obj_list_count_kind(game->objs, CHUCKOLA_OBJ_CHUCKOROK) >= CHUCKOROKS)
            break;
        game->stepTime = 0;
        game->step = LESSON_BARRIER_OFF;
        break;
    case LESSON_BARRIER_OFF:
        if (++game->stepTime <= 60)
            break;
        game->stepTime = 0;
        dialog_close(game->window, 0);
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_BARRIER_OFF), spot.x, spot.y, flags);
        game->step = LESSON_BARRIER_OFF_TEXT;
        break;
    case LESSON_BARRIER_OFF_TEXT:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        dialog_say(game->window, LANG_TEXT(TEXT_CHUCKOLA_HOW_MANY), spot.x, spot.y, flags);
        game->pair->mode = PAIR_ENDING;
        game->step = LESSON_OVER;
        break;
    case LESSON_OVER:
        if (dialog_update(game->window) != 0)
            break;
        if (mini_obj_list_count_kind(game->objs, CHUCKOLA_OBJ_CHUCKOROK_AWAY) != 0)
            break;
        game->pair->score = 0;
        dialog_close(game->window, 0);
        game->step = CHUCKOLA_MENU_ASK;
        game->stage = CHUCKOLA_GAME_MENU;
        break;
    }
    if (!(game->flags & CHUCKOLA_GAME_HOLD))
    {
        node = game->objs->head;
        while (node != NULL)
        {
            next = node->next;
            switch (node->kind)
            {
            case CHUCKOLA_OBJ_CHUCKOROK:
            case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
                chuckorok_step((struct Chuckorok *)node, game->pair, 0, game->objs);
                break;
            case CHUCKOLA_OBJ_ROCK:
                chuckola_rock_step((struct ChuckolaRock *)node, game->pair, game->objs);
                break;
            case CHUCKOLA_OBJ_TRAIL:
                trail_step(node, game->objs);
                break;
            }
            node = next;
        }
    }
    chuckola_pair_step(game->pair, game->field, game->objs);
    sprites_step_anims();
}

/* One round: first the record is shown, then the Chuckoroks come in and throw until the time is over. At the
 * end the host tells the result and asks whether to play again. */
void chuckola_game_play(struct ChuckolaGame *game)
{
    s32 rocks;
    s32 longestWait;
    struct Chuckorok *thrower;
    struct MiniObj *node;
    struct MiniObj *next;
    u16 kind;

    switch (game->step)
    {
    case ROUND_SHOW_RECORD:
        game->turn = 0;
        game->stepTime = 0;
        game->pair->mode = PAIR_NO_INPUT;
        number_label_show(game->scoreLabel, 1);
        game->step = ROUND_RECORD_SHOWN;
    case ROUND_RECORD_SHOWN:
        number_label_set_value(game->scoreLabel, game->record);
        if (!number_label_is_done(game->scoreLabel))
            break;
        timer_set(&game->wait, 30);
        game->step = ROUND_HIDE_RECORD;
        break;
    case ROUND_HIDE_RECORD:
        if (!timer_tick(&game->wait))
            break;
        number_label_hide(game->scoreLabel);
        game->step = ROUND_SHOW_SCORE;
        break;
    case ROUND_SHOW_SCORE:
        if (!number_label_is_done(game->scoreLabel))
            break;
        chuckola_game_show_score(game);
        number_label_set_value(game->scoreLabel, 0);
        number_label_show(game->scoreLabel, 0);
        game->step = ROUND_CHUCKOROKS_ENTER;
        break;
    case ROUND_CHUCKOROKS_ENTER:
        if (mini_obj_list_count_kind(game->objs, CHUCKOLA_OBJ_CHUCKOROK) == CHUCKOROKS)
        {
            game->pair->mode = PAIR_PLAY;
            if (++game->stepTime <= 40)
                break;
            game->stepTime = 0;
            banner_show_level(game->banner, 0);
            game->step = ROUND_PLAY;
        }
        else
        {
            mini_obj_list_append(game->objs, &NEW_CHUCKOROK(game->stepTime)->base);
            game->stepTime++;
        }
        break;
    case ROUND_PLAY:
        game->turn = (game->turn + game->pair->turnSpeed) & 0xFFFF;
        if (time_is_over(game->timeBar))
        {
            game->pair->mode = PAIR_ENDING;
            game->step = ROUND_TIME_OVER;
            game->stepTime = 0;
        }
        break;
    case ROUND_TIME_OVER:
        if (++game->stepTime > 120)
        {
            if (game->pair->score > game->bestScore)
            {
                game->bestScore = game->pair->score;
                write_var(VAR_CHUCKOLA_BEST_SCORE, game->bestScore);
                game_flag_set(FLAG_CHUCKOLA_NEW_BEST, 1);
            }
            if (game->pair->score > game->record)
            {
                number_label_flash_text(game->scoreLabel);
                game->record = game->pair->score;
                if (!game_flag_get(FLAG_CHUCKOLA_RECORD_SET))
                {
                    game_flag_set(FLAG_CHUCKOLA_RECORD_SET, 1);
                    CHUCKOLA_HOST_SAYS(game, TEXT_CHUCKOLA_FIRST_RECORD);
                    game->step = ROUND_LEAVE;
                }
                else
                {
                    CHUCKOLA_HOST_SAYS(game, TEXT_CHUCKOLA_RECORD);
                    game->step = ROUND_SAY_SCORE;
                }
            }
            else
            {
                CHUCKOLA_HOST_SAYS(game, TEXT_GAME_OVER);
                game->step = ROUND_SAY_SCORE;
            }
        }
        pair_reset(game->pair);
        break;
    case ROUND_SAY_SCORE:
        if (dialog_update(game->window) == 0 && number_label_is_done(game->scoreLabel))
        {
            CHUCKOLA_HOST_SAYS(game, TEXT_CHUCKOLA_ASK_AGAIN);
            game->step = ROUND_ANSWER;
        }
        pair_reset(game->pair);
        break;
    case ROUND_ANSWER:
        switch (dialog_update(game->window))
        {
        case DIALOG_YES:
            dialog_close(game->window, 0);
            number_label_hide(game->scoreLabel);
            game->step = ROUND_AGAIN;
            break;
        case DIALOG_NO:
        case DIALOG_CANCEL:
            dialog_close(game->window, 0);
            number_label_hide(game->scoreLabel);
            game->step = ROUND_SAY_GOODBYE;
            break;
        }
        break;
    case ROUND_AGAIN:
        if (!number_label_is_done(game->scoreLabel))
            break;
        chuckola_game_hide_score(game);
        game->step = ROUND_SHOW_RECORD;
        time_reset(game->timeBar);
        game->pair->score = 0;
        game->pair->catchable = 0;
        break;
    case ROUND_SAY_GOODBYE:
        if (!number_label_is_done(game->scoreLabel))
            break;
        CHUCKOLA_HOST_SAYS(game, TEXT_CHUCKOLA_GOODBYE);
        chuckola_game_hide_score(game);
        game->step = ROUND_LEAVE;
        break;
    case ROUND_LEAVE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        MINIGAME_FADE(&game->wait, FADE_TO_BLACK, gHeapTagChuckolaFade);
        game->stage = CHUCKOLA_GAME_FADE_OUT;
        break;
    }

    rocks = 0;
    longestWait = 0;
    thrower = NULL;
    node = game->objs->head;
    while (node != NULL)
    {
        next = node->next;
        switch (node->kind)
        {
        case CHUCKOLA_OBJ_CHUCKOROK:
        case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
            if (chuckorok_step((struct Chuckorok *)node, game->pair, game->turn >> 8, game->objs))
            {
                if (longestWait < ((struct Chuckorok *)node)->idleTime)
                {
                    thrower = (struct Chuckorok *)node;
                    longestWait = ((struct Chuckorok *)node)->idleTime;
                }
            }
            else if (((struct Chuckorok *)node)->state == CHUCKOROK_CHARGE)
            {
                rocks++;
            }
            break;
        case CHUCKOLA_OBJ_ROCK:
            chuckola_rock_step((struct ChuckolaRock *)node, game->pair, game->objs);
            rocks++;
            break;
        case CHUCKOLA_OBJ_TRAIL:
            trail_step(node, game->objs);
            break;
        }
        node = next;
    }

    if (thrower != NULL && rocks < CHUCKOLA_MAX_ROCKS && rand_scaled(0, 8) == 0)
    {
        if (game->pair->catchable > 3)
        {
            game->pair->catchable -= 4;
            kind = ROCK_BARRIER_MUSHROOM;
        }
        else
        {
            kind = ROCK_THROWN;
        }
        if (rand_scaled(0, 1) == 0)
            chuckorok_throw(thrower, &game->pair->bros[0]->base.pos, kind);
        else
            chuckorok_throw(thrower, &game->pair->bros[1]->base.pos, kind);
    }

    chuckola_pair_step(game->pair, game->field, game->objs);
    banner_update(game->banner);
    number_label_update(game->scoreLabel);
    if (game->pair->mode == PAIR_PLAY)
    {
        if (bro_has_flag(game->pair->bros[0], CHUCKOLA_BRO_HIT))
        {
            bro_clear_flag(game->pair->bros[0], CHUCKOLA_BRO_HIT);
            time_boost(game->timeBar, CHUCKOLA_HIT_BOOST);
        }
        else if (bro_has_flag(game->pair->bros[1], CHUCKOLA_BRO_HIT))
        {
            bro_clear_flag(game->pair->bros[1], CHUCKOLA_BRO_HIT);
            time_boost(game->timeBar, CHUCKOLA_HIT_BOOST);
        }
        time_bar_step(game->timeBar);
    }
    else if (game->pair->mode == PAIR_ENDING)
    {
        game->timeBar->boostFrames = 0;
        time_bar_step(game->timeBar);
    }
    sprites_step_anims();
}

/* Places everything for the frame. The view follows the pair at half its speed; BG3 waves, by a scroll table
 * whose first row moves on. */
void chuckola_game_draw(struct ChuckolaGame *game)
{
    struct ChuckolaPair *pair = game->pair;
    s32 x = (pair->pos.x + FIELD_CENTER) / 2 - (120 << 8);
    s32 z = (pair->pos.z + FIELD_CENTER) / 2 - (80 << 8);
    struct MiniObj *obj;
    s32 row;

    x = CLAMP_FROM_0(x, 16 << 8);
    z = CLAMP_FROM_0(z, 96 << 8);
    scroller_set_pos(game->view, x, z);
    for (obj = game->objs->head; obj != NULL; obj = obj->next)
    {
        mini_obj_place_sprites(obj, game->view->pixelX, game->view->pixelY);
        switch (obj->kind)
        {
        case CHUCKOLA_OBJ_MARIO:
        case CHUCKOLA_OBJ_LUIGI:
            obj->sprite->depth = 0x40;
            break;
        case CHUCKOLA_OBJ_BARRIER:
            obj->sprite->depth = 0x20;
            break;
        case CHUCKOLA_OBJ_LINE:
            obj->sprite->depth = 0x80;
            break;
        case CHUCKOLA_OBJ_CHUCKOROK:
        case CHUCKOLA_OBJ_CHUCKOROK_AWAY:
            obj->sprite->depth = 0x80;
            break;
        case CHUCKOLA_OBJ_ROCK:
        case CHUCKOLA_OBJ_TRAIL:
            obj->sprite->depth = 0x10;
            break;
        }
    }
    if (game->flags & CHUCKOLA_GAME_SHOW_SCORE)
        number_label_set_value(game->scoreLabel, game->pair->score);
    game->wavePhase = (game->wavePhase + 1) & 0xFF;
    row = (SINE(game->wavePhase) >> 4) + 16;
    gHBlankScrollRows = game->scroll[row > 1 ? (row > 31 ? 31 : row) : 1];
}

/* Draws the sprites of the frame: sorts them, then writes them to the OAM buffer. */
void chuckola_draw_task_step(void)
{
    sprites_draw();
    WRITE_OAM_NODES(gSys.oamCur);
}

void chuckola_game_hide_score(struct ChuckolaGame *game)
{
    game->flags &= ~CHUCKOLA_GAME_SHOW_SCORE;
}

void chuckola_game_show_score(struct ChuckolaGame *game)
{
    game->flags |= CHUCKOLA_GAME_SHOW_SCORE;
}

/* START goes on with the game. */
void chuckola_game_paused(struct ChuckolaGame *game)
{
    if (gSys.keys[0].pressed & START_BUTTON)
        game->stage = CHUCKOLA_GAME_PLAY;
}

void chuckola_field_destroy(void *field, u32 flags)
{
    if (flags & 1)
        heap_delete(field);
}

void chuckola_field_init(void)
{
}

void time_bar_boost(struct TimeBar *bar, s32 frames)
{
    time_boost(bar, frames);
}

s32 time_bar_is_over(struct TimeBar *bar)
{
    if (bar->elapsed >= bar->limit)
        return 1;
    else
        return 0;
}

void time_bar_reset(struct TimeBar *bar)
{
    time_reset(bar);
}

void time_bar_destroy(struct TimeBar *bar, u32 flags)
{
    if (bar->label != NULL)
        MINI_OBJ_DELETE(bar->label);
    if (bar->icon != NULL)
        MINI_OBJ_DELETE(bar->icon);
    if (flags & 1)
        heap_delete(bar);
}

/* The trail vanishes once its animation is over. */
void chuckola_trail_step(struct MiniObj *trail, struct MiniObjList *list)
{
    trail_step(trail, list);
}

void chuckola_trail_destroy(struct MiniObj *trail, u32 flags)
{
    trail->vtable = gClassChuckolaTrail;
    mini_obj_destroy(trail, flags);
}

struct MiniObj *chuckola_trail_init(struct MiniObj *trail, struct Vec3 *pos, s32 offX, s32 offZ)
{
    mini_obj_init(trail, CHUCKOLA_OBJ_TRAIL);
    trail->vtable = gClassChuckolaTrail;
    mini_obj_create_sprite(trail, 3, SPRITE_CHUCKOLA_TRAIL, 0, 0, 2);
    trail->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mini_obj_set_pos(trail, pos->x - offX, pos->y, pos->z - offZ);
    return trail;
}

void chuckorok_start_throw(struct Chuckorok *chuckorok, struct Vec3 *target, u16 rockKind)
{
    chuckorok_throw(chuckorok, target, rockKind);
}

/* Moves a Chuckorok on along its orbit once it has got where it was going. */
void chuckorok_orbit(struct Chuckorok *chuckorok)
{
    if (mini_obj_is_done(&chuckorok->base))
        mini_obj_move_to(&chuckorok->base, ORBIT_X(chuckorok, 1), 0, ORBIT_Z(chuckorok, 1), 22, MOVE_STEADY);
}

void chuckorok_destroy(struct MiniObj *chuckorok, u32 flags)
{
    chuckorok->vtable = gClassChuckorok;
    mini_obj_destroy(chuckorok, flags);
}

/* A Barrier Mushroom against a brother: within 12 px it wraps him in a barrier. Returns whether it did. */
u8 chuckola_rock_try_catch(struct ChuckolaRock *rock, struct ChuckolaBro *bro)
{
    s32 dx;
    s32 dz;

    if (bro_has_flag(bro, CHUCKOLA_BRO_BARRIER))
        return 0;
    dx = rock->base.pos.x - bro->base.pos.x;
    dz = rock->base.pos.z - bro->base.pos.z;
    if (((dx * dx + dz * dz) >> 8) >= ((12 * 12) << 8))
        return 0;
    play_sound(SE_CHUCKOLA_BARRIER, -1);
    bro_set_flag(bro, CHUCKOLA_BRO_BARRIER);
    rock->state = ROCK_HIT;
    return 1;
}

void chuckola_rock_fire(struct ChuckolaRock *rock, struct ChuckolaBro *bro)
{
    s32 distance;

    bro_clear_flag(bro, CHUCKOLA_BRO_BARRIER);
    play_sound(SE_CHUCKOLA_FIRE, -1);
    rock->time = ROCK_LIFETIME;
    sprite_set_anim(rock->base.sprite, CHUCKOLA_ANIM_ROCK_FIRED, 0, NULL, 0);
    distance = bro->distance;
    rock->velocity.x = -distance * (bro->cosine >> 3);
    rock->velocity.z = distance * (bro->sine >> 3);
    rock->state = ROCK_FIRED;
}

void chuckola_rock_destroy(struct MiniObj *rock, u32 flags)
{
    rock->vtable = gClassChuckolaRock;
    mini_obj_destroy(rock, flags);
}

void chuckola_pair_reset(struct ChuckolaPair *pair)
{
    pair_reset(pair);
}

void chuckola_pair_destroy(struct ChuckolaPair *pair, u32 flags)
{
    if (flags & 1)
        heap_delete(pair);
}

void chuckola_bro_destroy(struct MiniObj *bro, u32 flags)
{
    bro->vtable = gClassChuckolaBro;
    mini_obj_destroy(bro, flags);
}

struct ChuckolaBro *chuckola_bro_init(struct ChuckolaBro *bro, u32 kind, s32 distance, u32 index)
{
    return bro_init_at(bro, kind, distance, index);
}

/* At each VBlank: the first row of the scroll table goes to BG3, and DMA 0 copies one more at each HBlank. */
void start_hblank_scroll_dma(void)
{
    REG_BG3HOFS = ((u16 *)gHBlankScrollRows)[0];
    REG_BG3VOFS = ((u16 *)gHBlankScrollRows)[1];
    DMA_START(0, (u16 *)gHBlankScrollRows + 2, REG_ADDR_BG3HOFS,
              DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));
}

void chuckola_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags)
{
    drawTask->task.vtable = gClassChuckolaDrawTask;
    task_remove(&drawTask->task, flags);
}

struct MiniDrawTask *chuckola_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    return chuckola_draw_task(drawTask, prio, tag);
}

u32 chuckorok_has_flag(struct Chuckorok *chuckorok, u32 mask)
{
    u8 has = (chuckorok->flags & mask) != 0;

    return has;
}

void chuckorok_clear_flag(struct Chuckorok *chuckorok, u16 mask)
{
    chuckorok->flags &= ~mask;
}

void chuckorok_set_flag(struct Chuckorok *chuckorok, u16 mask)
{
    chuckorok->flags |= mask;
}

u32 chuckola_bro_has_flag(struct ChuckolaBro *bro, u32 mask)
{
    u8 has = (bro->flags & mask) != 0;

    return has;
}

void chuckola_bro_clear_flag(struct ChuckolaBro *bro, u16 mask)
{
    bro->flags &= ~mask;
}

void chuckola_bro_set_flag(struct ChuckolaBro *bro, u16 mask)
{
    bro->flags |= mask;
}
