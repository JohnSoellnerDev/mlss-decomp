#ifndef GUARD_STRUCT_MINI_OBJ_H
#define GUARD_STRUCT_MINI_OBJ_H

#include "global.h"
#include "struct/vtable.h"
#include "struct/task.h"
#include "struct/vec.h"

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
    MINI_OBJ_WAIT_GATE, /* until the gates of `duration` are open in gScriptGates */
    MINI_OBJ_ANIM_REPEAT
};

/* The commands of an object's script, with the arguments that follow them */
enum MiniObjCommand
{
    MINI_OBJ_CMD_END,
    MINI_OBJ_CMD_SET_POS, /* x, y, z in px, as in all commands */
    MINI_OBJ_CMD_JUMP, /* height, frames */
    MINI_OBJ_CMD_MOVE, /* x, y, z, frames */
    MINI_OBJ_CMD_MOVE_EASED, /* the same */
    MINI_OBJ_CMD_JUMP_TO, /* x, z, height, frames */
    MINI_OBJ_CMD_CIRCLE, /* x, z of the center, arc (0x100 is a full turn), frames */
    MINI_OBJ_CMD_RESTART, /* from the start of the script */
    MINI_OBJ_CMD_SET_FRAME, /* step of the animation */
    MINI_OBJ_CMD_WAIT, /* frames */
    MINI_OBJ_CMD_WAIT_GATE, /* mask: until these gates are open */
    MINI_OBJ_CMD_CLOSE_GATE, /* mask */
    MINI_OBJ_CMD_OPEN_GATE, /* mask */
    MINI_OBJ_CMD_SET_SPRITE, /* bank, index, with size, record */
    MINI_OBJ_CMD_SET_RECORD, /* record */
    MINI_OBJ_CMD_SHOW, /* 0: hide the sprite */
    MINI_OBJ_CMD_SET_ANIM_MODE, /* mode */
    MINI_OBJ_CMD_PLAY_ANIM, /* how many times */
    MINI_OBJ_CMD_HOLD_ANIM, /* whether to hold the animation */
    MINI_OBJ_CMD_PLAY_SOUND, /* sound */
    MINI_OBJ_CMD_MOVE_X, /* x, frames; eased */
    MINI_OBJ_CMD_MOVE_BY, /* dx, dy, dz, frames; eased */
    MINI_OBJ_CMD_MIRROR, /* whether to mirror the sprite */
    MINI_OBJ_CMD_JUMP_ONE_WAY, /* height, frames */
    MINI_OBJ_CMD_JUMP_TO_ONE_WAY /* x, z, height, frames */
};

/* MiniObj.jumpFlags */
#define MINI_OBJ_MOVE_EASED 1   /* the move starts and ends slowly */
#define MINI_OBJ_JUMP_ACTIVE 2  /* a jump is in progress */
#define MINI_OBJ_JUMP_RISING 4  /* still before the top of the arc */
#define MINI_OBJ_JUMP_ONE_WAY 8 /* only half an arc: a rise that stays up, or a drop to the ground */

/* The brothers' sprites in the minigames (bank 0), and the shadow of every object */
enum MiniBroSprite
{
    SPRITE_MINI_SHADOW = 0x1000,
    SPRITE_MINI_MARIO,
    SPRITE_MINI_LUIGI,
    SPRITE_MINI_MARIO_NOD = 0x105D,
    SPRITE_MINI_MARIO_YES = 0x105F,
    SPRITE_MINI_LUIGI_NOD = 0x107B,
    SPRITE_MINI_LUIGI_YES = 0x107D
};

#define SPRITE_EMOTE 0x8004 /* bank 2 */

/* The tiles and the tile maps of a sprite, for all of its animations */
#define LOAD_SPRITE(bank, sprite)           \
    sprite_load_tiles(bank, sprite, -1, 1); \
    sprite_load_tile_map(bank, sprite, -1, 1)

/* MiniObj.frame of Mario and Luigi: the way they face, in eighths of a turn */
enum MiniBroDirection
{
    MINI_BRO_UP = 0,
    MINI_BRO_RIGHT = 2,
    MINI_BRO_DOWN = 4,
    MINI_BRO_LEFT = 6
};

/* MiniObj.anim of Mario and Luigi */
#define MINI_BRO_STAND 0
#define MINI_BRO_WALK 1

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
    struct Vec3 pos;
    struct Vec3 target; /* of the move, or the center of the circle */
    struct Vec3 start;  /* where the move began, relative to the center for the circle */
    s32 jumpY;            /* height offset, negative is up */
    u32 state;            /* enum MiniObjState */
    const s16 *script;    /* what mini_obj_run_script runs, NULL: nothing */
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
