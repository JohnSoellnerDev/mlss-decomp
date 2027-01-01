#ifndef GUARD_MARIO_BROS_MAIN_H
#define GUARD_MARIO_BROS_MAIN_H

#include "global.h"
#include "mario_bros/actor.h"
#include "mario_bros/effect.h"
#include "mario_bros/game.h"
#include "mario_bros/heap.h"
#include "mario_bros/player.h"
#include "mario_bros/scene.h"
#include "mario_bros/sprite.h"

/* The variables of Mario Bros., a program of its own inside the ROM (config/mario_bros): the version for one
 * to four players that also starts on consoles without the cartridge. */

#define PLAYER_COUNT 4
#define ACTOR_COUNT  28
#define EFFECT_COUNT 16

/* The position of a background layer. BG0 and BG1 show the playing field and share one position. */
struct MbScroll
{
    u16 x;
    u16 unused2;
    u16 y;
    u16 unused6;
};

/* MbMain.playerKeys: the keys of a player in a battle over the link cable */
enum MbPlayerKeys
{
    KEYS_PRESSED = 0, /* new in this frame */
    KEYS_HELD = 1
};

/* palRequest: which palette goes to the hardware in the next VBlank */
#define PAL_REQUEST_BG  1
#define PAL_REQUEST_OBJ 2

/* MbMain.stage: parts of the program */
enum MbStage
{
    STAGE_TITLE = 0,
    STAGE_GAME = 1,
    STAGE_QUIT = 2, /* the title screen fades out */
    STAGE_RESET = 3
};

/* MbMain.mainPhase */
enum MbMainPhase
{
    MAIN_PHASE_SETUP = 0,
    MAIN_PHASE_RUN = 1,
    MAIN_PHASE_LINK = 2 /* the screens before a game over the link cable */
};

/* MbMain.pause */
enum MbPause
{
    PAUSE_OFF = 0,
    PAUSE_CONTINUE = 1, /* the menu is open; where its cursor is */
    PAUSE_QUIT = 2      /* also "START OVER" */
};

/* MbMain.sleepState; negative: frames until the keys count again */
enum MbSleepState
{
    SLEEP_NONE = 0,
    SLEEP_KEYS_DOWN = 1, /* waits until L, R and Select are released */
    SLEEP_NOW = 2,
    SLEEP_WOKEN = 3 /* waits until the keys that woke it are released */
};

struct MbMain
{
    /* 0000 */ u32 irqHandlerCode[0x200]; /* copy of mb_irq_handler */
    /* 0800 */ vu16 vblankFlag;           /* bit 0 is set by the VBlank interrupt */
    /* 0802 */ u16 dispcnt;               /* copies of the I/O registers, written once a frame */
    /* 0804 */ u16 dispstat;
    /* 0806 */ u16 ie;
    /* 0808 */ u16 unused808;
    /* 080A */ u16 bldcnt;
    /* 080C */ u16 bg0cnt;
    /* 080E */ u16 bg1cnt;
    /* 0810 */ u16 bg2cnt;
    /* 0812 */ u16 bg3cnt;
    /* 0814 */ u16 bldalpha;

    /* 0816 */ u16 unused816;
    /* 0818 */ u16 bldy;
    /* 081A */ u16 win0h;
    /* 081C */ u16 win0v;
    /* 081E */ u16 win1h;
    /* 0820 */ u16 win1v;
    /* 0822 */ u16 winout;

    /* 0824 */ u16 heldKeys;
    /* 0826 */ u16 pressedKeys; /* new in this frame */
    /* 0828 */ u16 mosaic;
    /* 082C */ struct MbOam oam[128];
    /* 0C2C */ struct MbScroll scroll[4];

    /* 0C4C */ u8 vblankCallback; /* index into gVblankCallbackTable */
    /* 0C4D */ u8 winin0;
    /* 0C4E */ u8 winin1;
    /* 0C4F */ u8 soundPending; /* the sound driver's main part runs in the next VBlank */
    /* 0C50 */ u8 resetLocked;  /* A + B + Select + Start does not restart */
    /* 0C51 */ u8 sleepLocked;
    /* 0C52 */ u8 pause;        /* enum MbPause */
    /* 0C53 */ u8 vsyncOff;     /* never set: m4a_sound_vsync would not run in VBlank */

    /* 0C54 */ u8 dispatchStep; /* index into the steps of mb_dispatch_stage */
    /* 0C55 */ u8 language;
    /* 0C56 */ u8 vblankMissed; /* the frame took longer: only the sound runs in VBlank */
    /* 0C57 */ u8 oamCount;     /* entries of oam in use, from the front */
    /* 0C58 */ u8 palRequest;   /* PAL_REQUEST_* */

    /* 0C59 */ u8 stage; /* enum MbStage: index into gStageHandlerTable */
    /* 0C5A */ u8 phase; /* what happens in this part: index into its table */
    /* 0C5B */ u8 frameCounter;
    /* 0C5C */ u8 titleChoice; /* enum MbTitleChoice */

    /* 0C5E */ u16 titleFadeTimer;
    /* 0C60 */ u8 random[19];      /* a shift register of 152 bits, moved on every frame */
    /* 0C74 */ u16 idleFrames;     /* no key was held */
    /* 0C76 */ s16 sleepState;     /* enum MbSleepState */
    /* 0C78 */ struct MbHeap heap; /* players, actors, effects and the game */

    /* 0C84 */ u8 heapMemory[0x3800 - sizeof(struct MbHeap)];
    /* 4478 */ u8 sleepOptions : 2; /* RESET_SLEEP_OPTIONS are kept here during a scene */
    /* 4478 */ u8 soundOff     : 1; /* the link menu has stopped the sound driver */
    /* 447C */ struct MbGame *game;

    /* 4480 */ union MbScene *scene;
    /* 4484 */ struct MbPlayer *players[PLAYER_COUNT];
    /* 4494 */ struct MbActor *actors[ACTOR_COUNT];
    /* 4504 */ struct MbEffect *effects[EFFECT_COUNT];
    /* 4544 */ u16 actorKinds[ACTOR_COUNT];     /* 0: free */
    /* 457C */ u16 playerKeys[PLAYER_COUNT][2]; /* enum MbPlayerKeys */
    /* 458C */ u16 waitTimer;
    /* 458E */ u8 actorsOut;  /* actors that came out of the pipes */
    /* 458F */ u8 unused458F; /* only cleared, with actorsOut */

    /* 4590 */ u8 soundStopped; /* the sound driver's VBlank part does not run */
    /* 4591 */ u8 oamTail;      /* next free entry of oam from the end */
    /* 4592 */ u8 sceneReady;
    /* 4593 */ u8 linkGame;  /* only set, when a linked game starts */
    /* 4594 */ u8 mainPhase; /* enum MbMainPhase: index into gMainPhaseTable */

    /* 4598 */ u32 highScore; /* of the running game */
    /* 459C */ u32 topScore;  /* survives a restart */
    /* 45A0 */ u16 level;     /* 0 to 99 */
    /* 45A2 */ u16 topLevel;

    /* 45A4 */ u16 bgPalette[0x100];
    /* 47A4 */ u16 objPalette[0x100];
    /* 49A4 */ u16 titleCursorTimer;
    /* 49A6 */ u16 titleCursorFrame;
};

extern struct MbMain gMb;

/* What the game and Mario Bros. pass to each other over a reset: struct ResetInfo of the game */
#define RESET_TOP_SCORE     (*(u32 *)0x0203FFF8)
#define RESET_TOP_LEVEL     (*(u8 *)0x0203FFFC)
#define RESET_FLAGS         (*(u8 *)0x0203FFFF)
#define RESET_BOOT_MODE     3 /* enum BootMode */
#define RESET_SLEEP_OPTIONS (RESET_FLAGS >> 2)
#define SLEEP_OPTION_KEYS   1 /* L + R + Select */
#define SLEEP_OPTION_IDLE   2 /* a minute without a key */
#define RESET_LANGUAGE      ((RESET_FLAGS >> 4) & 7)

/* gMbGameKind */
enum MbGameKind
{
    GAME_CLASSIC = 0, /* also for a single player */
    GAME_BATTLE = 1   /* only over the link cable */
};

/* Flags and counts of the program */
extern u8 gMbGameKind;
extern u8 gMbPlayerCount;
extern u8 gMbNoCartridge; /* the program came over the link cable */
extern u8 gMbFigureMask;
extern const u8 gFigureMaskTable[PLAYER_COUNT]; /* 1 << player */

typedef void MbFn(void);

/* The interrupt handlers */
extern MbFn *const gIrqHandlers[14];
extern MbFn *gIrqHandlerTable[14];

/* Tables of the program */
extern MbFn *const gVblankCallbackTable[];
extern MbFn *const gMainPhaseTable[];    /* MbMain.mainPhase */
extern MbFn *const gStageHandlerTable[]; /* MbMain.stage */
extern MbFn *const gClassicPhaseTable[]; /* MbMain.phase in the classic game: enum MbClassicPhase */
extern MbFn *const gBattlePhaseTable[];  /* MbMain.phase in a battle: enum MbBattlePhase */
extern MbFn *const gDispatchStepTable[]; /* MbMain.dispatchStep */

/* The main loop and the interrupts */
void mb_irq_handler(void);
void mb_irq_handler_no_timers(void);
void mb_soft_reset(void);
void mb_main_step(void);
void mb_sleep_control(void);
void mb_agb_main(void);

/* Handlers that the hardware calls */
void mb_io_flush_main(void);
void mb_io_flush_alt(void);
void mb_vblank_handler(void);
void mb_hblank_handler(void);
void mb_vcount_handler(void);
void mb_irq_nop(void);

/* Keys, OAM and the screen */
void mb_update_keys(void);
void mb_fill_oam_shadow(void);
void mb_reset_io_shadow(void);
void mb_setup_screen(void);
void mb_fade_tick(void);
void mb_dispatch_stage(void);
u8 mb_shift_bit_row(void);

#endif /* GUARD_MARIO_BROS_MAIN_H */
