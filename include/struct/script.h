#ifndef GUARD_STRUCT_SCRIPT_H
#define GUARD_STRUCT_SCRIPT_H

#include "global.h"
#include "struct/game_vars.h"
#include "struct/task.h"
#include "struct/world_shake.h"

struct Room;
struct TextLayer;

/* ScriptThread.caller: the game itself started the script */
#define NO_CALLER 0xFF

/* What the scripts give in place of the number of an object or a battle slot */
#define SCRIPT_OWN_OBJECT 0x3F /* the one whose script it is */
#define SCRIPT_ANY_OBJECT 0x3F

/* ScriptThread.flags: a thread runs while SCRIPT_RUNNING is set and it waits for nothing. */
enum ScriptThreadFlags
{
    SCRIPT_RUNNING = 0x0001,
    SCRIPT_WAIT_MOVE = 0x0002,     /* until its object's scripted move (menu: tween) ends */
    SCRIPT_PAUSED = 0x0004,        /* until the script it called ends */
    SCRIPT_RESUME_CALLER = 0x0008, /* unpause thread `caller` when the script ends */
    SCRIPT_WAIT_TIMER = 0x0010,    /* until waitTimer runs out (thread_count_wait) */
    SCRIPT_WAIT_ANIM = 0x0020,     /* until its object's animation has played waitTimer times */
    SCRIPT_WAIT_MOTION = 0x0040,   /* until its object's motion ends */
    SCRIPT_SUSPENDED = 0x0080,     /* its object is held: no wait counts down */
    SCRIPT_WAIT_SCROLL = 0x0100    /* until the camera has scrolled to its target */
};

/* Script variables 0-15 belong to the thread, 16-52 to the running task's state (vars), 53-60 to the
 * save block. */
#define SCRIPT_VAR(id)    ((id) - 16)
#define SCRIPT_STATE_VARS 37
#define VAR_TEXT_NUMBER   52 /* the number that a text inserts */

/* One script thread. Script addresses are kept as words, as the commands hold them. */
struct ScriptThread
{
    u32 pc;
    u32 end;    /* the script is over when pc gets here */
    u32 nextPc; /* script queued behind this one, 0: none */
    u32 nextEnd;
    u32 returnPc; /* set by a call command */
    u32 cmdStart; /* the command being run: pc = cmdStart runs it again next frame */

    u32 vars[16];
    u32 loopCounters[16]; /* loopDepth of them are in use */
    u32 switchValue;      /* the value the case commands compare with */
    s32 waitTimer;

    u16 flags; /* enum ScriptThreadFlags */
    u16 nextFlags;
    u8 caller; /* the thread that started this one, or NO_CALLER */
    u8 nextCaller;
    u8 loopDepth;
    u8 command;
};

/* A speed in the arguments of a command: whole pixels per frame, or ARG_FRACTION | n for n/16 */
#define ARG_FRACTION      0x40
#define ARG_FRACTION_MASK 0xF

/* Whether the thread has no script to run (SCRIPT_RUNNING is bit 0) */
#define SCRIPT_THREAD_IDLE(thread) BIT_IS_CLEAR((u8)(thread)->flags, 0)

/* The task every kind of script runs in. The field's scripts run in it as it is (struct FieldScript); its
 * parent is the room. */
struct ScriptTask
{
    struct Task task;
    u8 ctx[4]; /* first argument of the common commands, which don't use it */
};

#define SCRIPT_ROOM(script) ((struct Room *)(script)->task.parent)

/* The field's script task. Its task is a virtual base class: `base` points at `task`. */
struct FieldScript
{
    struct ScriptTask *base;
    struct ScriptTask task;
};

/* One of the four motions that move a point toward a target (positions in 1/0x100 pixels). */
struct MotionSlot
{
    s32 x;
    s32 y;
    s32 xBase; /* x rounded down to a whole pixel, at most 0xFF behind it */
    s32 yBase;
    s16 xLim; /* target, in pixels */
    s16 yLim;

    s32 vx;
    s32 vy;
    u8 owner; /* what started it, see enum FieldThreadId */
    u8 filler1D[0x20 - 0x1D];
};

/* How a command starts a script in another thread: the numbers are bits */
enum ScriptStart
{
    START_HERE = 0,     /* the script follows here; this thread goes on behind it */
    START_AND_WAIT = 1, /* this thread waits for its end */
    START_AT_ADDRESS = 2,
    START_QUEUED = 4 /* it comes later if the other thread runs one */
};

/* Which thread a script gets (cmd_start_thread, ScriptWatch.mode) */
enum ScriptPlace
{
    PLACE_ROOM,
    PLACE_SIDE,
    PLACE_EVENT_1, /* the second one if it is busy */
    PLACE_EVENT_2, /* if scripts may overlap */
    PLACE_OBJECT /* (ScriptWatch) that of the object; any higher number: the first one of all that is free */
};

#define WATCH_BRO (-1) /* WatchBox.entry: the bro picked by ScriptWatch.useLeader */

/* A box a watch checks, and what has to be in it */
struct WatchBox
{
    /* left, right, front and back (its edges, or how far it reaches from the object); above, below */
    s16 box[6];
    s8 entry; /* a field object's entry index, or WATCH_BRO */
    u8 fillerD[3];
};

/* After `delay` frames, when gScriptConditions[kind] returns `expect` for it, `script` is started
 * (field_script_start_on_free) and the watch is turned off. */
struct ScriptWatch
{
    struct FieldObj *obj;
    u32 script;

    u8 delay;
    u8 kind;
    u8 mode; /* on which thread, see field_script_start_on_free */
    u8 expect    : 1;
    u8 useLeader : 1; /* for WATCH_BRO: the leading bro, else the active one (room_find_able_bro) */
    u8           : 6;
    struct WatchBox boxes[2];
};

/* Script threads of the field. An object's own thread has the id FIELD_THREAD_OBJECT + its entry index. */
enum FieldThreadId
{
    FIELD_THREAD_ROOM,
    FIELD_THREAD_EVENT_1,
    FIELD_THREAD_EVENT_2, /* only while eventsOverlap is set */
    FIELD_THREAD_SIDE,    /* a script beside the others, in a task of its own (Room.sideScript) */
    FIELD_THREAD_OBJECT
};

/* ScriptThread.flags of the field's scripts */
#define FIELD_SCRIPT_THEN_IDLE   0x0200 /* with SCRIPT_WAIT_ANIM: the object goes back to state 0 after it */
#define FIELD_SCRIPT_BEHAVE      0x0400 /* the object does what its ai.state says */
#define FIELD_SCRIPT_ENEMY_MOVES 0x0800 /* the enemy is on its way (enemy_check_move) */

/* Script variables the field sets */
#define FIELD_VAR_LEAD_HERO     46 /* which bro leads */
#define FIELD_VAR_TEXT_ITEM     50 /* the item whose name a text inserts */
#define FIELD_VAR_START_ARG     47 /* the object an event script was started for */
#define FIELD_VAR_CAMERA_TARGET 48 /* entry index of the object the camera follows */
#define FIELD_VAR_TOUCH         49 /* from where the bro touched the object: enum Dir8, or as follows */
#define TOUCH_CONTACT           7  /* plus OBJ_ABOVE or OBJ_BELOW: that is where the bro is */
#define FIELD_VAR_OBJECT        51 /* entry index of the object whose thread runs */

/* How the screen shakes (FieldScriptState.shakeMode) */
enum ShakeMode
{
    SHAKE_OFF,
    SHAKE_SETTLE, /* stops once the offset is back within one step of 0 */
    SHAKE_ON
};

/* State of the field's scripts (gFieldScript). */
struct FieldScriptState
{
    struct ScriptThread threads[4]; /* enum FieldThreadId */

    struct MotionSlot motions[4];
    struct ScriptWatch watches[8];
    struct ScriptWatch query; /* what cmd_branch_if_condition asks for */

    u16 *mapBuf; /* tile map of the text layer */
    u32 vars[SCRIPT_STATE_VARS];
    u8 heldObj[2];     /* the object that waits while event thread 1, 2 runs */
    u8 heldHeading[2]; /* and the heading it goes back to */
    u8 curThread;      /* enum FieldThreadId */
    s8 watchDelay;     /* frames until the watches are looked at */
    u16 watchMask;     /* bit i: watches[i] is on */
    u16 scriptId;      /* the last script an object started */
    u32 heldMask;      /* bit i: heldObj[i] is set */
    u16 keys[3];       /* the keys that are blocked: [0] for everything, [1] by one thread */

    u16 eventsOverlap : 1; /* event thread 2 takes a script while thread 1 runs */
    u16 keysSet       : 1;
    u16 keysForAll    : 1; /* keys[0] is in use */
    u16 keysThread    : 3; /* the thread that set keys[1] */
    u16 brosMarked    : 2; /* bit i: a script changed what bro i collides with, so that stays */
    u16               : 1;
    u16 motionMask    : 4; /* bit i: motions[i] runs */
    u16 unused55B_5   : 2; /* only cleared */
    u16               : 1;
    u8 filler55C;

    s8 shakeStep;           /* the scene swings between -shakeAmp and shakeAmp */
    u16 shakeCount     : 6; /* swings left */
    u16 shakeAmp       : 7;
    unsigned shakeMode : 2; /* enum ShakeMode */
    u16 shakeVertical  : 1;
};

/* Script variable the menu scripts set: the sprite whose thread runs */
#define MENU_VAR_SLOT 51

/* What menu_script_mode returns */
enum MenuScriptMode
{
    MENU_SCRIPT_OVER,
    MENU_SCRIPT_RETURNED, /* the script gave the screen back with cmd_menu_return */
    MENU_SCRIPT_RUNNING
};

/* State of the menu scripts: the main thread and one per sprite of the screen (struct TweenEntry). */
struct MenuScriptState
{
    struct ScriptThread threads[13];

    struct Sprite *sprites[32]; /* made by cmd_menu_load_sprite to have their graphics unpacked */
    u32 vars[SCRIPT_STATE_VARS];
    u32 localFlags;
    u8 curThread;
    u8 mode;            /* enum MenuScriptMode */
    u8 spriteAdded : 1; /* one of them was made this frame */
    u8 spriteCount : 7;
    u8 usesTweens  : 1; /* the screen's 12 sprites belong to the script */
    u8 unused      : 7;
    u8 filler9A4[4];
};

/* A menu script task (menu_script_init); its parent is the menu screen. */
struct MenuScript
{
    struct Task task;
    u8 ctx[4];
    struct Emotes *emotes; /* the sprites shown over the text box */
    struct MenuScriptState *state;
    struct TextLayer *text;
};

/* Added to the VRAM address of a text of a menu to get the address of its buffer */
#define TEXT_VRAM_BASE(menu) ((menu)->script->text->state->bufferOffset)

/* A thread of the battle scripts: the thread, its own flag variables, and the script it goes back to
 * when the one that interrupted it ends (battle_script_interrupt_part). */
struct BattleThread
{
    struct ScriptThread thread;

    u32 localFlags;
    u32 savedReturnPc;
    u32 savedCmdStart;
    u32 savedLoopCounters[16];
    u32 savedSwitchValue;
    s32 savedWaitTimer;
    u8 savedLoopDepth;

    u8 slot       : 4; /* the battle slot it belongs to */
    u8 linkedSlot : 4; /* the slot BATTLE_SCRIPT_WAIT_SLOT waits for */
    u16 level     : 3;
    u16           : 13;
};

/* ScriptThread.flags of the battle scripts */
/* until the enemy's attack is over (BATTLE_EVENT_ENEMY_ATTACK_OVER) */
#define BATTLE_SCRIPT_WAIT_ATTACK 0x0200
#define BATTLE_SCRIPT_HOLD        0x0400 /* with a scroll: nothing else runs in the thread meanwhile */
#define BATTLE_SCRIPT_WAIT_SLOT   0x0800 /* until linkedSlot's animation wait is over */
#define BATTLE_SCRIPT_WAIT_LEVEL  0x1000 /* until no other part runs at its level */

/* What keeps a thread busy: all flags but SCRIPT_RESUME_CALLER and BATTLE_SCRIPT_WAIT_LEVEL */
#define BATTLE_SCRIPT_BUSY 0xFF7

/* Thread numbers (curThread): 0 is main, then come parts and slots */
#define BATTLE_THREAD_PARTS 1
#define BATTLE_THREAD_SLOTS 7

/* Script variables the battle sets */
#define BATTLE_VAR_SLOT         47 /* the slot of the part whose thread runs */
#define BATTLE_VAR_ENEMIES_LEFT 48
#define BATTLE_VAR_49           49 /* never set */
#define BATTLE_VAR_FLAGS        50 /* flags the scripts wait for */
#define BATTLE_VAR_OWN_SLOT     51 /* the slot whose thread runs */

/* Bits of BATTLE_VAR_FLAGS: what happens in the battle. Most of them are set for one frame. */
#define BATTLE_EVENT_BEGUN           0x1  /* the screen has faded in */
#define BATTLE_EVENT_BRO_TURN        0x2  /* the bro whose turn it is can choose */
#define BATTLE_EVENT_BRO_CHOSE       0x4  /* his attack or item is loaded */
#define BATTLE_EVENT_ACTION          0x8  /* as long as an attack or item of the bros runs */
#define BATTLE_EVENT_CLOSED          0x10 /* the bros have their stats back, the battle is left */
#define BATTLE_EVENT_ENEMY_HIT       0x20 /* by a bro in his turn */
#define BATTLE_EVENT_BRO_ACTION_OVER 0x80

#define BATTLE_EVENT_ENEMY_TURN        0x100 /* the enemy's script starts */
#define BATTLE_EVENT_ENEMY_ATTACK      0x200 /* as long as the attack of an enemy runs; set by the scripts */
#define BATTLE_EVENT_ENEMY_COUNTERED   0x800 /* by a bro in the enemy's turn */
#define BATTLE_EVENT_ENEMY_GONE        0x2000
#define BATTLE_EVENT_ENEMY_ATTACK_OVER 0x4000
#define BATTLE_EVENT_BRO_HIT           0x10000
#define BATTLE_EVENT_BRO_READY         0x40000 /* after his attack or dodge */
#define BATTLE_EVENT_BRO_DOWN          0x80000

#define BATTLE_EVENT_ROUND_OVER      0x100000
#define BATTLE_EVENT_LOST            0x200000
#define BATTLE_EVENT_WON             0x400000
#define BATTLE_EVENT_ENEMY_TURN_OVER 0x4000000
#define BATTLE_EVENT_FLED            0x20000000

/* a moment in an attack or a dodge at which a script can stop to explain it */
#define BATTLE_EVENT_CUE 0x40000000

/* State of the battle scripts. */
struct BattleScriptState
{
    struct BattleThread main;
    struct BattleThread parts[6];
    struct BattleThread slots[16]; /* one per battle slot */
    u32 vars[SCRIPT_STATE_VARS];
    u32 localFlags;
    u32 flagsToClear;           /* bits of the flag variable that are cleared after this frame */
    u8 curThread;               /* 0: main, 1-6: parts, 7-22: slots */
    struct ShakeCtrl shakeCtrl; /* the screen shakes while its low 7 bits are set */
    struct ShakeTimer shake;
};

/* A battle script task (gWorld->cur). */
struct BattleScript
{
    struct Task task;
    u8 ctx[4];
    struct TextLayer *texts[2]; /* made by battle_script_create_text */
    struct Emotes *emotes;      /* the sprites shown over the text box */
    struct BattleScriptState *state;
    struct TextLayer *bgText; /* the text battle_script_init_text_layer gave a BG layer */
};

/* The command tables of each set (enum ScriptCommandSet) */
extern u8 *gScriptHasExtraArg[];
extern u8 *gScriptArgCounts[];
extern u8 *gScriptArgWidths[];
extern u8 *gScriptArgSigned[];
extern u16 *gScriptFirstArgs[];

enum ScriptCommandSet
{
    SCRIPT_COMMANDS_FIELD,
    SCRIPT_COMMANDS_BATTLE,
    SCRIPT_COMMANDS_MENU
};

/* Makes the scripts read their commands with the tables of command set `set`. */
static inline void set_script_commands(struct GameVars *vars, u32 set)
{
    vars->cmdHasExtraArg = gScriptHasExtraArg[set];
    vars->cmdArgCount = gScriptArgCounts[set];
    vars->cmdArgWidth = gScriptArgWidths[set];
    vars->cmdArgSigned = gScriptArgSigned[set];
    vars->cmdFirstArg = gScriptFirstArgs[set];
}

extern struct FieldScriptState *gFieldScript;

#endif /* GUARD_STRUCT_SCRIPT_H */
