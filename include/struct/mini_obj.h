#ifndef GUARD_STRUCT_MINI_OBJ_H
#define GUARD_STRUCT_MINI_OBJ_H

#include "global.h"
#include "struct/obj_method.h"
#include "struct/task.h"
#include "struct/triple.h"

struct Sprite;

/* The class table of the minigames' objects and lists: a destructor is all they have. */
struct MiniObjClass
{
    u32 unk0;
    u32 unk4;
    OBJ_METHOD(void, destroy, void *obj, u32 flags);
};

/* Destroys an object with such a class and frees it. */
#define MINI_OBJ_DELETE(obj) ((obj)->vtable->destroy.fn((u8 *)(obj) + (obj)->vtable->destroy.thisOffset, 3))

/* The next step of an object's script (MiniObj.state) */
enum MiniObjState
{
    MINI_OBJ_NEXT_COMMAND,
    MINI_OBJ_STOPPED,
    MINI_OBJ_JUMP,        /* until the jump is over */
    MINI_OBJ_MOVE,        /* to the target, `duration` frames */
    MINI_OBJ_JUMP_AND_MOVE,
    MINI_OBJ_CIRCLE,      /* around the target */
    MINI_OBJ_WAIT,        /* `duration` frames */
    MINI_OBJ_WAIT_FLAGS,  /* until one of the flags of `duration` is set in gGateFlags */
    MINI_OBJ_ANIM_REPEAT
};

/* MiniObj.jumpFlags */
#define MINI_OBJ_JUMP_ACTIVE 2  /* a jump is in progress */
#define MINI_OBJ_JUMP_RISING 4  /* still before the top of the arc */
#define MINI_OBJ_JUMP_ONE_WAY 8 /* only half an arc: a rise that stays up, or a drop to the ground */

/* An object of the minigames: a sprite with its shadow that a script moves around. Positions are in
   1/256 px; y goes into the screen, z and jumpY up and down. */
struct MiniObj
{
    s32 kind;
    struct MiniObj *prev; /* in its MiniObjList */
    struct MiniObj *next;
    const struct MiniObjClass *vtable;
    struct Sprite *sprite;
    struct Sprite *shadow;
    struct Triple pos;
    struct Triple target; /* of the move, or the center of the circle */
    struct Triple start;  /* where the move began, relative to the center for the circle */
    s32 jumpY;            /* height offset, negative is up */
    u32 state;            /* enum MiniObjState */
    const s16 *script;    /* what obj_script_step runs, NULL: nothing */
    u16 scriptPos;        /* the next word of it */
    u16 duration;
    u16 time;             /* frames done of `duration` */
    u16 angle;            /* the arc of the circle */
    u16 depth;
    u16 frame;            /* step of the animation */
    u16 prevFrame;
    u16 anim;
    u16 prevAnim;
    u16 jumpFlags;        /* MINI_OBJ_JUMP_* */
    u32 jumpPeak;         /* height offset at the top of the arc (1/256 px) */
    /* (half the arc's length)^2 * 256 / its height: jumpY = peak -/+ t^2 * 65536 / jumpCurve */
    u32 jumpCurve;
    const u8 *records;         /* the first sprite record of each animation */
    const u8 *frames;     /* the record of each step, the top bit mirrors it */
};

/* The three miss marks of each brother in the jump-rope minigame */
struct MissMarks
{
    u32 unk0;
    struct MiniObj *marks[2][3];
};

#define BANNER_PARTS 3

/* A line of text in the middle of the screen: the level's name with its number, or "clear" */
struct Banner
{
    u32 active;
    struct MiniObj *parts[BANNER_PARTS];
};

#define NUMBER_LABEL_TEXT 3

/* A number of three digits, the ones first, and its label */
struct NumberLabel
{
    struct MiniObj *parts[4];
};

struct Timer
{
    u16 limit;   /* frames to count to */
    u16 counter; /* frames counted so far */
};

/* Scroller.state */
#define SCROLL_IDLE 0
#define SCROLL_EASED 1
#define SCROLL_LINEAR 2

/* A scroll position of BG layers that moves to a target. x and y are in 1/256 px. */
struct Scroller
{
    s32 x;
    s32 y;
    s32 targetX;
    s32 targetY;
    s32 startX;
    s32 startY;
    u32 pixelX;
    u32 pixelY;
    u16 layers; /* bit n: the position goes to BG n */
    s32 state; /* SCROLL_* */
    s32 length; /* in frames */
    s32 time; /* frames done */
};

struct MiniObjList
{
    struct MiniObj *head;
    struct MiniObj *tail;
    u32 count;
    const struct MiniObjClass *vtable;
};

/* The task that draws a minigame's sprites each frame, whatever the game itself does; the game is the
   task's parent. */
struct MiniDrawTask
{
    struct Task task;
    s32 scrollX;
    s32 scrollY;
};

#endif // GUARD_STRUCT_MINI_OBJ_H
