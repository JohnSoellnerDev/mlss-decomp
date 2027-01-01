#ifndef GUARD_STRUCT_MINI_OBJ_H
#define GUARD_STRUCT_MINI_OBJ_H

#include "global.h"
#include "struct/task.h"
#include "struct/vec.h"

class MiniObj;
struct Sprite;

/* The next step of an object's script (MiniObj.state) */
enum MiniObjState
{
    MINI_OBJ_NEXT_COMMAND,
    MINI_OBJ_STOPPED,
    MINI_OBJ_JUMP, /* until the jump is over */
    MINI_OBJ_MOVE, /* to the target, `duration` frames */
    MINI_OBJ_JUMP_AND_MOVE,
    MINI_OBJ_CIRCLE,    /* around the target */
    MINI_OBJ_WAIT,      /* `duration` frames */
    MINI_OBJ_WAIT_GATE, /* until the gates of `duration` are open in gScriptGates */
    MINI_OBJ_ANIM_REPEAT
};

/* The commands of an object's script, with the arguments that follow them */
enum MiniObjCommand
{
    MINI_OBJ_CMD_END,
    MINI_OBJ_CMD_SET_POS,    /* x, y, z in px, as in all commands */
    MINI_OBJ_CMD_JUMP,       /* height, frames */
    MINI_OBJ_CMD_MOVE,       /* x, y, z, frames */
    MINI_OBJ_CMD_MOVE_EASED, /* the same */
    MINI_OBJ_CMD_JUMP_TO,    /* x, z, height, frames */
    MINI_OBJ_CMD_CIRCLE,     /* x, z of the center, arc (0x100 is a full turn), frames */
    MINI_OBJ_CMD_RESTART,    /* from the start of the script */

    MINI_OBJ_CMD_SET_FRAME,  /* step of the animation */
    MINI_OBJ_CMD_WAIT,       /* frames */
    MINI_OBJ_CMD_WAIT_GATE,  /* mask: until these gates are open */
    MINI_OBJ_CMD_CLOSE_GATE, /* mask */
    MINI_OBJ_CMD_OPEN_GATE,  /* mask */
    MINI_OBJ_CMD_SET_SPRITE, /* bank, index, with size, record */

    MINI_OBJ_CMD_SET_RECORD,    /* record */
    MINI_OBJ_CMD_SHOW,          /* 0: hide the sprite */
    MINI_OBJ_CMD_SET_ANIM_MODE, /* mode */
    MINI_OBJ_CMD_PLAY_ANIM,     /* how many times */
    MINI_OBJ_CMD_HOLD_ANIM,     /* whether to hold the animation */
    MINI_OBJ_CMD_PLAY_SOUND,    /* sound */

    MINI_OBJ_CMD_MOVE_X,         /* x, frames; eased */
    MINI_OBJ_CMD_MOVE_BY,        /* dx, dy, dz, frames; eased */
    MINI_OBJ_CMD_MIRROR,         /* whether to mirror the sprite */
    MINI_OBJ_CMD_JUMP_ONE_WAY,   /* height, frames */
    MINI_OBJ_CMD_JUMP_TO_ONE_WAY /* x, z, height, frames */
};

/* MiniObj.jumpFlags */
#define MINI_OBJ_MOVE_EASED   1 /* the move starts and ends slowly */
#define MINI_OBJ_JUMP_ACTIVE  2 /* a jump is in progress */
#define MINI_OBJ_JUMP_RISING  4 /* still before the top of the arc */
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

/* MiniObj.frame of Mario and Luigi: the way they face, in eighths of a turn */
enum MiniBroDirection
{
    MINI_BRO_UP = 0,
    MINI_BRO_RIGHT = 2,
    MINI_BRO_DOWN = 4,
    MINI_BRO_LEFT = 6
};

/* MiniObj.anim of Mario and Luigi */
#define MINI_BRO_WALK 1

/* What a MiniObjList holds */
class MiniObjBase
{
public:
    s32 kind;
    MiniObj *prev; /* in its MiniObjList */
    MiniObj *next;

    MiniObjBase(u32 value);
    virtual ~MiniObjBase();
};

/* An object of the minigames: a sprite with its shadow that a script moves around. Positions are in
 * 1/256 px; z goes into the screen and gives the depth, y and jumpY are heights (negative is up). */
class MiniObj : public MiniObjBase
{
public:
    /* Its sprites */
    Sprite *sprite;
    Sprite *shadow;

    /* Where it is and where it goes */
    Vec3 pos;
    Vec3 target; /* of the move, or the center of the circle */
    Vec3 start;  /* where the move began, relative to the center for the circle */
    s32 jumpY;   /* height offset, negative is up */

    /* Its script */
    u32 state;         /* enum MiniObjState */
    const s16 *script; /* what MiniObj::run_script runs, NULL: nothing */
    u16 scriptPos;     /* the next word of it */
    s16 duration;
    s16 time;  /* frames done of `duration` */
    s16 angle; /* the arc of the circle */
    u16 depth;

    /* Its animation and jump */
    u16 frame; /* step of the animation */
    u16 prevFrame;
    u16 anim;
    u16 prevAnim;
    u16 jumpFlags; /* MINI_OBJ_JUMP_* */
    u32 jumpPeak;  /* height offset at the top of the arc (1/256 px) */

    /* (half the arc's length)^2 * 256 / its height: jumpY = peak -/+ t^2 * 65536 / jumpCurve */
    u32 jumpCurve;
    const u8 *records; /* the first sprite record of each animation */
    const u8 *frames;  /* the record of each step, the top bit mirrors it */

    MiniObj(u32 kind);
    virtual ~MiniObj();

    u32 get_kind()
    {
        return kind;
    }

    MiniObj *get_prev()
    {
        return prev;
    }

    MiniObj *get_next()
    {
        return next;
    }

    s32 get_x()
    {
        return pos.x;
    }

    s32 get_height()
    {
        return pos.y + jumpY;
    }

    s32 get_z()
    {
        return pos.z;
    }

    s32 get_screen_y()
    {
        return pos.y + jumpY + pos.z;
    } /* the line of the screen at which it is drawn */

    /* Its sprites */
    void set_records(const u8 *records);
    void create_sprite(u32 bank, u32 index, u32 withSize, u32 anim, u32 prio);
    void create_shadow(u32 bank, u32 spriteIndex, u32 withSize, u32 recordId, u32 prio);
    void show();
    void hide();

    /* Drawing it each frame */
    void keep_frame();
    void update_shadow();
    void update_frame();
    void place_sprites(u32 camX, u32 camY);

    /* Running its script */
    void start_script(const void *script);
    bool run_new_script(const void *script);
    void set_script(const void *script);
    bool run_script();
    bool is_done();

    /* Moving and jumping */
    void set_pos(s32 x, s32 y, s32 z);
    void set_move(u32 x, u32 y, u32 z, bool eased);
    void move_to(u32 x, u32 y, u32 z, u32 frames, bool eased);
    void start_jump(s32 height, s32 length, u8 oneWay);
    void jump_step();
    void jump(u32 height, u32 frames, u8 oneWay);
    void jump_to(u32 x, u32 y, u32 z, u32 height, u32 frames, bool eased, bool oneWay);

    /* Waiting and changing state */
    void wait(u32 frames);
    void set_state(u32 state, u32 frames);
};

/* The three miss marks of each brother in "Border Jump" */
class MissMarks
{
public:
    u32 unused;
    MiniObj *marks[2][3];

    MissMarks();
    ~MissMarks();
    void show();
    void update();
    void take(u32 group, u32 slot);
    void hide();
    bool are_done();
};

#define BANNER_PARTS 3

/* A line of text in the middle of the screen: the level's name with its number, or "clear" */
class Banner
{
public:
    u32 active;
    MiniObj *parts[BANNER_PARTS];

    Banner();
    ~Banner();
    void show_level(u32 level);
    void update();
    void show_clear();
    bool is_done();
};

#define NUMBER_LABEL_TEXT 3

/* A number of three digits, the ones first, and its label */
class NumberLabel
{
public:
    MiniObj *parts[4];

    NumberLabel();
    ~NumberLabel();
    void show(u8 isRecord);
    void update();
    void hide();
    void set_value(u32 value);
    void flash_text();
    bool is_done();
};

class Timer
{
public:
    u16 limit;   /* frames to count to */
    u16 counter; /* frames counted so far */

    Timer();
    ~Timer();
    void set(u16 frames);
    bool tick();
    bool is_done();
};

/* Scroller.state */
#define SCROLL_IDLE   0
#define SCROLL_EASED  1
#define SCROLL_LINEAR 2

/* A scroll position of BG layers that moves to a target. x and y are in 1/256 px. */
class Scroller
{
public:
    s32 x;
    s32 y;
    s32 targetX;
    s32 targetY;
    s32 startX;
    s32 startY;

    u32 pixelX;
    u32 pixelY;
    u16 layers; /* bit n: the position goes to BG n */
    s32 state;  /* SCROLL_* */
    s32 length; /* in frames */
    s32 time;   /* frames done */

    Scroller(u16 layers);
    ~Scroller();
    bool step();
    void set_pos(s32 x, s32 y);
    void scroll_to(u32 x, u32 y, u32 frames, u32 linear);
    void glide_to(s32 x, s32 y);
    bool is_idle();
    void apply();
};

/* A list of objects that it owns */
class MiniObjListBase
{
public:
    MiniObj *head;
    MiniObj *tail;
    u32 count;

    MiniObjListBase();
    virtual ~MiniObjListBase();
    void append(MiniObj *obj);
    void unlink(MiniObj *node);
    void remove(MiniObj *node);
    void clear();
};

class MiniObjList : public MiniObjListBase
{
public:
    MiniObjList();
    virtual ~MiniObjList();
    s32 count_kind(u32 kind);
    void place_sprites(u32 camX, u32 camY);
};

#endif /* GUARD_STRUCT_MINI_OBJ_H */
