#ifndef GUARD_ROPE_JUMP_H
#define GUARD_ROPE_JUMP_H

#include "struct/mini_obj.h"
#include "struct/task.h"
#include "struct/dialog_window.h"

class BorderDrawTask;

/* "Border Jump": the Border Bros. swing the Border Line, and Mario and Luigi have to jump it until the flag
 * has reached the top of the flagpole. Three misses of either brother end the try. */

#define ROPE_POINTS 15

/* The rope: a chain of points between the hands of the two turners, moved by a routine that runs from RAM.
   Positions are in 1/256 px. */
class Rope
{
public:
    Vec3 points[ROPE_POINTS];
    Vec3 velocities[ROPE_POINTS];
    Vec3 prevPoints[ROPE_POINTS];

    u32 gravity; /* added to y each frame */
    u32 damping; /* the part of the speed that stays, 1/256 */
    u32 segmentLength;
    u8 filler228[0x230 - 0x228];

    void *codeBlock;
    u8 *code; /* codeBlock aligned to 4 bytes: the RAM copy of rope_routines */

    Rope(u32 gravity, u32 damping, u32 segmentLength);
    ~Rope();
    void step();
    bool touches(u32 x, u32 y, u32 z, u32 dist);
    s32 middle_x();
    s32 middle_z();
};

/* Mario or Luigi */
class BorderBro : public MiniObj
{
public:
    u16 hitTime; /* frames until the rope can hit the brother again */
    u16 misses;

    BorderBro(u32 sprite, const void *script);
    virtual ~BorderBro();
    void draw(s32 ropeY);
    void reset();
};

/* The flagpole, and what a cleared level brings: fireworks and its score */
class BorderFlagpole
{
public:
    MiniObj *pole;
    MiniObj *flag; /* rises while the rope swings */
    MiniObj *fireworks;
    MiniObj *score;

    BorderFlagpole(MiniObjList *list);
    virtual ~BorderFlagpole();
    void show_score(u32 score);
};

class BorderJump : public Task
{
public:
    /* The objects, the rope and the drawing */
    MiniObjList *objs;
    BorderBro *bros[2];  /* Mario jumps with A, Luigi with B */
    MiniObj *turners[2]; /* hold the ends of the rope */
    BorderFlagpole *flagpole;
    MissMarks *missMarks;
    Banner *banner;
    Scroller *view;
    Rope *rope;
    TileCanvas *canvas; /* the rope and its shadow are drawn on it */
    DialogWindow *window;
    BorderDrawTask *drawTask;
    Timer wait; /* of the fades */

    /* The phase, the level and the score */
    u32 phase;      /* enum BorderJumpPhase */
    u32 step;       /* within the phase: enum BorderMenuStep, BorderPracticeStep, BorderPlayStep */
    s32 openLevels; /* 1 to 5: one more each time a level is cleared */
    s32 level;      /* 1 to 5; level 5 plays BORDER_JUMP_FINAL_PATTERNS patterns in a row */
    s32 pattern;    /* of level 5 */
    s32 score;      /* 6 minus the misses of both brothers */
    u32 flags;      /* BORDER_JUMP_* */

    BorderJump(u8 prio, const char *tag);
    virtual ~BorderJump();
    virtual void run();

    /* Starting the brothers and the turners */
    void start_bros(const void *marioScript, const void *luigiScript);
    void start_turners(const void *script0, const void *script1);
    void step_objs();

    /* The phases of the try */
    void menu();
    void tutorial();
    void play();
    void paused();

    /* The rope and the brothers' faces */
    void move_rope();
    void face(MiniObj *obj, s32 x, s32 z);
    void draw_rope();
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
#define ROPE_HAND_HEIGHT (8 * ONE_PIXEL)

/* Where the view is: at the turners who talk, down at the rope, or up at the flag */
#define BORDER_VIEW_X    (8 * ONE_PIXEL)
#define BORDER_VIEW_MENU (32 * ONE_PIXEL)
#define BORDER_VIEW_ROPE (52 * ONE_PIXEL)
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

/* What is said in the game, in each language */
extern u8 *const gTextBorderSurprise[]; /* "Talk about a nice surprise!" */
extern u8 *const gTextBorderMemories[];
extern u8 *const gTextBorderLetYouPass[];
extern u8 *const gTextBorderCantLetYouIn[];
extern u8 *const gTextBorderRules[]; /* "Just jump to avoid touching the royal Border Line!" */

/* Practice and the first jumps */
extern u8 *const gTextBorderRulesFlag[]; /* "until that flag reaches the top of the flagpole" */
extern u8 *const gTextBorderPracticeFirst[];
extern u8 *const gTextBorderMarioJump[]; /* "OK, Mario, you go first." */
extern u8 *const gTextBorderOk[];
extern u8 *const gTextBorderNotYourTurn[];
extern u8 *const gTextBorderLuigiJump[];  /* "Next it's your turn" */
extern u8 *const gTextBorderTakeABreak[]; /* to Mario */

/* The rope and the jumps */
extern u8 *const gTextBorderMarioRope[]; /* "try to jump the royal Border Line" */
extern u8 *const gTextBorderLuigiRope[];
extern u8 *const gTextBorderIncredible[];
extern u8 *const gTextBorderFailure[];
extern u8 *const gTextBorderBothRope[];
extern u8 *const gTextBorderPracticeOver[];
extern u8 *const gTextBorderLater[];

/* The questions about the levels */
extern u8 *const gTextBorderAskLevel1[]; /* "Want to do the Border Jump?" */
extern u8 *const gTextBorderAskLevel2[]; /* "Border Jump 2" */
extern u8 *const gTextBorderAskLevel3[]; /* "Super Border Jump" */
extern u8 *const gTextBorderAskLevel4[]; /* "Super Border Jump Sunshine" */
extern u8 *const gTextBorderAskWhich[];  /* "Want to play?" */
extern u8 *const gTextBorderAskLevel5[]; /* "Complete Border Jump" */

/* Answers after a try */
extern u8 *const gTextBorderTryAgain[];  /* "You'll have to try again!" */
extern u8 *const gTextBorderCool[];      /* "Man! Very cool!" */
extern u8 *const gTextBorderBeCareful[]; /* "Just beyond here is Beanbean Kingdom." */
extern u8 *const gTextBorderAskAgain[];  /* "You guys want to try again?" */

/* One of the two that hold the ends of the rope */
class BorderTurner : public MiniObj
{
public:
    BorderTurner(const void *script);
    virtual ~BorderTurner();
};

/* An emote over the head of somebody */
class BorderEmote : public MiniObj
{
public:
    BorderEmote(u32 anim, u32 x, u32 y, u32 z);
    virtual ~BorderEmote();
};

#endif /* GUARD_ROPE_JUMP_H */
