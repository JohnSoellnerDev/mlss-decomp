#ifndef GUARD_STRUCT_SYS_H
#define GUARD_STRUCT_SYS_H

#include "global.h"

struct DmaQueueEntry;
class Task;
struct Mt19937;

/* One input slot of the key state, updated by update_key_state. */
struct KeyRecord
{
    u16 held;       /* keys down this frame */
    u16 pressed;    /* went down this frame */
    u16 released;   /* went up this frame */
    u16 fired;      /* auto-repeat: pressed, or held long enough to repeat this frame */
    u8 delay;       /* frames before the first repeat */
    u8 interval;    /* frames between later repeats */
    u8 counters[8]; /* frames left to the next repeat, per gKeyRepeatMaskPairs group */
    u8 filler12[2];
};

/* Sys.keys: the input slots. Slots 2 and 3 are set up like the others but nothing reads them. */
enum KeySlot
{
    KEY_SLOT_PAD = 0, /* the pad's keys as they are */
    KEY_SLOT_GAME = 1 /* the keys the game reads, made out of the pad's by poll_keys */
};

/* Sys.lang */
enum Language
{
    LANG_ENGLISH,
    LANG_FRENCH,
    LANG_GERMAN,
    LANG_ITALIAN,
    LANG_SPANISH,
    LANG_NONE = 7 /* not chosen yet */
};

/* One entry of the shadow OAM. */
struct OamSlot
{
    u32 attr01;

    union
    {
        u16 half;

        struct
        {
            u16 tile     : 10;
            u16 priority : 2;
            u16 palette  : 4;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) attr2;

    u16 attr3; /* one affine parameter */
};

/* One affine matrix of the shadow OAM: its parameters sit in attr3 of four entries. */
struct OamAffineParams
{
    u16 attrs0[3];
    vu16 pa : 16;
    u16 attrs1[3];
    vu16 pb : 16;
    u16 attrs2[3];
    vu16 pc : 16;
    u16 attrs3[3];
    vu16 pd : 16;
};

/* Sys.objPalDirty, bgPalDirty and the masks of fades: the palettes as bits */
#define ALL_PALETTES         0xFFFF
#define BG_AND_OBJ_PALETTES  0xFFFFFFFF /* Sys.palMask */
#define BG_PALETTES_BUT_TEXT 0x7FFF     /* the last one belongs to the text */

/* The system block (gSys): palette and DMA queues, the task list, frame counters, key input, the
   double-buffered shadow OAM, system flags, sound fades and the IWRAM routine buffers. */
struct Sys
{
    /* Palettes changed in the shadow since the last flush: bit n is palette n. */
    u16 objPalDirty;
    u16 bgPalDirty;
    DmaQueueEntry *volatile dmaQueue;
    u8 dmaCount;
    u8 filler9[0xC - 0x9];

    Task *listHead;
    Task *iter;
    Task *current;
    u8 taskCount;
    u8 filler19[0x1C - 0x19];
    u32 updateCount; /* counts every frame */
    u32 frameCount;
    u32 playTime;      /* play time in frames; counts while tickOn is set */
    KeyRecord keys[4]; /* enum KeySlot */

    u16 keyMask       : 10; /* the pad keys passed on */
    u16 dpadTurns     : 2;  /* quarter turns applied to the d-pad */
    u16 swapUpDown    : 1;
    u16 swapRightLeft : 1;
    u16 noPoll        : 1; /* frame_update doesn't call poll_keys */
    u16               : 1;
    u16 keysForced; /* keys reported held at every poll */
    u16 keysOnce;   /* keys reported pressed at the next poll only */
    u8 filler7E[0x80 - 0x7E];

    union /* the shadow OAM: two buffers */
    {
        volatile OamSlot oam[2][0x80];
        OamAffineParams affine[2][0x20];
    };

    u16 *oamCur; /* next free entry of the OAM buffer being filled */
    u32 palMask; /* palettes flush_palette_blocks may copy: BG in bits 0-15, OBJ in 16-31 */

    u32 resetting  : 1;
    u32 gbPlayer   : 2; /* 1: the game runs on a Game Boy Player */
    u32 oamBank    : 1; /* the OAM buffer being filled */
    u32 oamHold    : 1;
    u32 oamSwap    : 1; /* set: the buffers swap every frame (the other one is shown); CartGame()
                          also picks the palette bank of freshly loaded sprite records by it */
    u32 cpuCopy    : 1; /* copy OAM and palettes with the CPU instead of DMA3 */
    u32 waitIntr   : 1;
    u32 tickOn     : 1; /* the play-time counter is running */
    u32 keyTimer   : 4;
    u32 keyPeriod  : 4;
    u32            : 1;
    u32 saveValid  : 1; /* save_init passed */
    u32 resetCombo : 1;
    u32 easySleep  : 1; /* option: L+R+Select puts the console to sleep */
    u32 maySleep   : 1;
    u32 sleepArmed : 1;
    u32 asleep     : 1;
    u32 rumble     : 1; /* option: rumble (Game Boy Player) */
    u32            : 7;

    u16 soundOn    : 1;
    u16 vcountMode : 2; /* 1: the VCOUNT interrupt is on (set_vcount_mode) */
    u16 vcountLine : 7; /* its scanline */

    /* Fades in progress, stepped once a frame by sound_step_fades. */
    u16 soundVolRamping   : 1; /* player 0 volume */
    u16 music0VolRamping  : 1; /* player 1 volume */
    u16 music1VolRamping  : 1; /* player 2 volume */
    u16 music0TickRamping : 1; /* player 1 word (sound command 8) */
    u16 music1TickRamping : 1; /* player 2 word */
    u16 rampUnk7          : 1;
    u8 filler88E[0x890 - 0x88E];

    /* Levels are 8.8 fixed point: the high byte goes to the sound driver. */
    u16 soundVol;

    u8 soundVolPeriod; /* frames the fade takes */
    u8 soundVolCount;  /* frames done */
    u16 soundVolTarget;
    s16 soundVolStep; /* added each frame */

    u16 musicSong[2]; /* song playing on players 1 and 2 */
    u16 musicVol[2];
    u16 musicSavedVol[2];   /* volume to restore when the slot restarts */
    u16 musicTickLength[2]; /* default 0x4B00 */
    u8 musicVolPeriod[2];
    u8 musicVolCount[2];
    u16 musicVolTarget[2];
    s16 musicVolStep[2];
    u8 musicTickPeriod[2];
    u8 musicTickCount[2];
    u16 musicTickTarget[2];
    s16 musicTickStep[2];
    u8 lang; /* enum Language */
    u8 vblankCount;
    u8 filler8C2[0x8C4 - 0x8C2];

    void (*irqCallback)(void);
    u8 *mathRoutines; /* IWRAM copy of the math routines */
    u8 *memRoutines;  /* IWRAM copy of the memory routines */
    Mt19937 *mt;      /* state of the random number generator */
    u8 filler8D4[0x8D8 - 0x8D4];
};

extern Sys gSys;

#endif /* GUARD_STRUCT_SYS_H */
