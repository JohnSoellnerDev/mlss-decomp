#ifndef GUARD_ROPE_JUMP_H
#define GUARD_ROPE_JUMP_H

#include "struct/mini_obj.h"
#include "struct/task.h"
#include "struct/dialog_window.h"

/* "Border Jump": the Border Bros. swing the Border Line, and Mario and Luigi have to jump it until the flag
 * has reached the top of the flagpole. Three misses of either brother end the try. */

#define ROPE_POINTS 15

/* The rope: a chain of points between the hands of the two turners, moved by a routine that runs from RAM.
   Positions are in 1/256 px. */
struct Rope
{
    struct Vec3 points[ROPE_POINTS];
    struct Vec3 velocities[ROPE_POINTS];
    struct Vec3 prevPoints[ROPE_POINTS];

    u32 gravity; /* added to y each frame */
    u32 damping; /* the part of the speed that stays, 1/256 */
    u32 segmentLength;
    u8 filler228[0x230 - 0x228];

    void *codeBlock;
    u8 *code; /* codeBlock aligned to 4 bytes: the RAM copy of rope_routines */
};

/* Mario or Luigi */
struct BorderBro
{
    struct MiniObj base;
    u16 hitTime; /* frames until the rope can hit the brother again */
    u16 misses;
};

/* The flagpole, and what a cleared level brings: fireworks and its score */
struct BorderFlagpole
{
    struct MiniObj *pole;
    struct MiniObj *flag; /* rises while the rope swings */
    struct MiniObj *fireworks;
    struct MiniObj *score;
    const struct MiniObjClass *vtable;
};

struct BorderJump
{
    struct Task task;

    struct MiniObjList *objs;
    struct BorderBro *bros[2];  /* Mario jumps with A, Luigi with B */
    struct MiniObj *turners[2]; /* hold the ends of the rope */
    struct BorderFlagpole *flagpole;
    struct MissMarks *missMarks;
    struct Banner *banner;
    struct Scroller *view;
    struct Rope *rope;
    struct TileCanvas *canvas; /* the rope and its shadow are drawn on it */
    struct DialogWindow *window;
    struct MiniDrawTask *drawTask;
    struct Timer wait; /* of the fades */

    u32 phase;      /* enum BorderJumpPhase */
    u32 step;       /* within the phase: enum BorderMenuStep, BorderPracticeStep, BorderPlayStep */
    s32 openLevels; /* 1 to 5: one more each time a level is cleared */
    s32 level;      /* 1 to 5; level 5 plays BORDER_JUMP_FINAL_PATTERNS patterns in a row */
    s32 pattern;    /* of level 5 */
    s32 score;      /* 6 minus the misses of both brothers */
    u32 flags;      /* BORDER_JUMP_* */
};

/* BorderJump.phase */
enum BorderJumpPhase
{
    BORDER_JUMP_START, /* start the music */
    BORDER_JUMP_FADE_IN,
    BORDER_JUMP_MENU,
    BORDER_JUMP_TUTORIAL,
    BORDER_JUMP_PLAY,
    BORDER_JUMP_PAUSED, /* until START; nothing starts it */
    BORDER_JUMP_FADE_OUT,
    BORDER_JUMP_EXIT /* delete the game */
};

/* The steps of BORDER_JUMP_MENU */
enum BorderMenuStep
{
    MENU_ASK,
    MENU_GO_TO_ROPE,

    MENU_RULES,
    MENU_RULES_FLAG,
    MENU_RULES_PRACTICE,
    MENU_SAY_LATER,

    MENU_LEAVE,
    MENU_LEAVING,
    MENU_GREETING,
    MENU_GREETING_2,
    MENU_GREETING_3,
    MENU_GREETING_4,

    MENU_ANSWER,
    MENU_WHICH_LEVEL = 14,
    MENU_ASK_LEVEL5
};

/* The steps of BORDER_JUMP_TUTORIAL */
enum BorderPracticeStep
{
    PRACTICE_GET_READY,
    PRACTICE_MARIO,
    PRACTICE_MARIO_SLIDE,
    PRACTICE_MARIO_KEY,
    PRACTICE_MARIO_RIGHT,
    PRACTICE_MARIO_WRONG,

    PRACTICE_LUIGI,
    PRACTICE_LUIGI_SLIDE,
    PRACTICE_LUIGI_KEY,
    PRACTICE_LUIGI_RIGHT,
    PRACTICE_LUIGI_WRONG,

    PRACTICE_MARIO_ROPE,
    PRACTICE_MARIO_SWING,
    PRACTICE_MARIO_RESULT,
    PRACTICE_LUIGI_ROPE,
    PRACTICE_LUIGI_SWING,
    PRACTICE_LUIGI_RESULT,

    PRACTICE_BOTH_ROPE,
    PRACTICE_BOTH_SWING,
    PRACTICE_BOTH_RESULT,
    PRACTICE_OVER,

    PRACTICE_WALK_BACK,
    PRACTICE_DONE
};

/* The steps of BORDER_JUMP_PLAY */
enum BorderPlayStep
{
    PLAY_GET_READY,
    PLAY_START,
    PLAY_SWING,
    PLAY_GAME_OVER,
    PLAY_ASK_AGAIN,

    PLAY_ANSWER,
    PLAY_AGAIN,
    PLAY_GIVE_UP,
    PLAY_GAVE_UP,
    PLAY_CLEARED,
    PLAY_SCORE,

    PLAY_WALK_BACK,
    PLAY_LAST_WORDS,
    PLAY_DONE
};

/* BorderJump.flags */
#define BORDER_JUMP_ROPE_FOLLOWS  0x01 /* the ends of the rope follow the turners' hands */
#define BORDER_JUMP_NO_MISS_MARKS 0x02 /* a miss takes none of the marks */
#define BORDER_JUMP_JUMP_INPUT    0x04 /* A and B make the brothers jump */
#define BORDER_JUMP_FACE_ROPE     0x08 /* everyone turns towards the rope */
#define BORDER_JUMP_NO_HITS       0x10

/* the brothers have never passed: they stand at the right, later at the left */
#define BORDER_JUMP_NOT_PASSED     0x20
#define BORDER_JUMP_GREETING       0x40 /* the first visit: the turners greet them */
#define BORDER_JUMP_OFFER_PRACTICE 0x80 /* the first question's cursor starts on the practice */

#define BORDER_JUMP_MAX_MISSES     2 /* one more ends the try */
#define BORDER_JUMP_LEVELS         5
#define BORDER_JUMP_FINAL_PATTERNS 4 /* those of levels 1 to 4 */

/* Frames until the rope can hit a brother again */
#define BORDER_HIT_TIME 90

/* From a turner's feet up to the hands */
#define ROPE_HAND_HEIGHT PIXELS(8)

/* Where the view is: at the turners who talk, down at the rope, or up at the flag */
#define BORDER_VIEW_X    PIXELS(8)
#define BORDER_VIEW_MENU PIXELS(32)
#define BORDER_VIEW_ROPE PIXELS(52)
#define BORDER_VIEW_FLAG 0

/* The turners can also be asked for practice (DIALOG_YES, DIALOG_NO). */
#define BORDER_ANSWER_PRACTICE 3

/* The kinds of objects in the game's list (MiniObj.kind) */
enum BorderObjKind
{
    BORDER_OBJ_BRO,
    BORDER_OBJ_TURNER,
    BORDER_OBJ_EMOTE,
    BORDER_OBJ_FLAG,
    BORDER_OBJ_POLE,
    BORDER_OBJ_FIREWORKS,
    BORDER_OBJ_SCORE
};

#define SPRITE_BORDER_BRO  0x5001
#define SPRITE_BORDER_JUMP 0x5002

/* MiniObj.anim of the turners */
enum BorderTurnerAnim
{
    BORDER_TURNER_STAND,
    BORDER_TURNER_WALK,
    BORDER_TURNER_TALK,
    BORDER_TURNER_SWING
};

/* The animations of SPRITE_BORDER_JUMP */
enum BorderAnim
{
    BORDER_ANIM_FLAG = 1,
    BORDER_ANIM_POLE,
    BORDER_ANIM_SCORE_500 = 6,
    BORDER_ANIM_SCORE_1000,
    BORDER_ANIM_SCORE_2000,
    BORDER_ANIM_SCORE_5000,
    BORDER_ANIM_FIREWORKS
};

#define SE_BORDER_HIT       0x50
#define SE_BORDER_TALK      0x6E
#define SE_BORDER_GAME_OVER 0x76

/* The variables of the save file the game writes */
#define VAR_BORDER_JUMP_LEVEL       0x1CD8 /* the level cleared in this visit */
#define VAR_BORDER_JUMP_OPEN_LEVELS 0x1CDE
#define GAME_VAR_BORDER_JUMP_SCORE  0x11 /* of the level cleared in this visit */
#define FLAG_BORDER_JUMP_CLEARED    0x1F4
#define FLAG_BORDER_JUMP_VISITED    0x1F5

/* What is said in the game: offsets for LANG_TEXT */
#define TEXT_BORDER_SURPRISE        0x11C040 /* "Talk about a nice surprise!" */
#define TEXT_BORDER_MEMORIES        0x11C054
#define TEXT_BORDER_LET_YOU_PASS    0x11C07C
#define TEXT_BORDER_CANT_LET_YOU_IN 0x11C090
#define TEXT_BORDER_RULES           0x11C0A4 /* "Just jump to avoid touching the royal Border Line!" */

#define TEXT_BORDER_RULES_FLAG     0x11C0B8 /* "until that flag reaches the top of the flagpole" */
#define TEXT_BORDER_PRACTICE_FIRST 0x11C0CC
#define TEXT_BORDER_MARIO_JUMP     0x11C0E0 /* "OK, Mario, you go first." */
#define TEXT_BORDER_OK             0x11C0F4
#define TEXT_BORDER_NOT_YOUR_TURN  0x11C108
#define TEXT_BORDER_LUIGI_JUMP     0x11C11C /* "Next it's your turn" */
#define TEXT_BORDER_TAKE_A_BREAK   0x11C130 /* to Mario */

#define TEXT_BORDER_MARIO_ROPE    0x11C144 /* "try to jump the royal Border Line" */
#define TEXT_BORDER_LUIGI_ROPE    0x11C158
#define TEXT_BORDER_INCREDIBLE    0x11C16C
#define TEXT_BORDER_FAILURE       0x11C180
#define TEXT_BORDER_BOTH_ROPE     0x11C194
#define TEXT_BORDER_PRACTICE_OVER 0x11C1A8
#define TEXT_BORDER_LATER         0x11C1E4

#define TEXT_BORDER_ASK_LEVEL1 0x11C8B0 /* "Want to do the Border Jump?" */
#define TEXT_BORDER_ASK_LEVEL2 0x11C8C4 /* "Border Jump 2" */
#define TEXT_BORDER_ASK_LEVEL3 0x11C8D8 /* "Super Border Jump" */
#define TEXT_BORDER_ASK_LEVEL4 0x11C8EC /* "Super Border Jump Sunshine" */
#define TEXT_BORDER_ASK_WHICH  0x11C900 /* "Want to play?" */
#define TEXT_BORDER_ASK_LEVEL5 0x11C914 /* "Complete Border Jump" */

#define TEXT_BORDER_TRY_AGAIN  0x11C1F8 /* "You'll have to try again!" */
#define TEXT_BORDER_COOL       0x11C2D4 /* "Man! Very cool!" */
#define TEXT_BORDER_BE_CAREFUL 0x11C2FC /* "Just beyond here is Beanbean Kingdom." */
#define TEXT_BORDER_ASK_AGAIN  0x11C89C /* "You guys want to try again?" */

#endif /* GUARD_ROPE_JUMP_H */
