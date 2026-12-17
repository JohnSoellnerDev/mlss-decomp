#include "global.h"
#include "ram_routines.h"
#include "struct/mode_bits.h"
#include "struct/sys_block.h"
#include "gfx/line_draw.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "system/save_slot.h"
#include "system/save_slots.h"
#include "text/text_window.h"
#include "text/window.h"
#include "scene/scene_overlay.h"
#include "struct/sys.h"

extern struct Sys gSys;

struct Bits18
{
    u8 lo4 : 4;
    u8 field45 : 2;
    u8 hi2 : 2;
};

struct Bits28
{
    u8 lo2 : 2;
    u8 hi6 : 6;
};

struct Bits40
{
    u8 lo1 : 1;
    u8 hi7 : 7;
};

struct AnimRec
{
    u32 unk0;
    u16 unk4;
    u8 filler6[2];
    s32 unk8;
    u32 unkC;
};

struct AnimTask
{
    u8 filler0[0x18];
    const u8 *unk18;
    void *unk1C;
    u16 unk20;
    u8 filler22[6];
    u8 unk28;
};

struct Bits18b
{
    u8 lo1 : 1;
    u8 mid3 : 3;
    u8 hi4 : 4;
};

struct Flag1
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct Flag0
{
    u8 b0 : 1;
    u8 rest : 7;
};

struct SchedBits
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 hi5 : 5;
};

struct GfxBits
{
    u8 lo2 : 2;
    u8 pal : 4;
    u8 hi2 : 2;
};

/* An on-screen timer (anim_task_create with gTimerDesc): mm:ss:hh drawn with 8 sprites. */
struct TimerObj
{
    u8 filler0[0x20];
    u16 gfx;        /* first tile of the digit font, 0xFFFF = none */
    s8 minutes;
    s8 seconds;
    s8 frames;
    u8 hundredths;
    u8 x;
    u8 y;
    u8 flags;       /* bit 0 shown, bit 1 stopped, bits 2-5 palette (GfxBits) */
    s8 dir;         /* > 0 counts up, < 0 counts down */
};

/* TimerObj's flags byte as bitfields. */
struct TimerFlags
{
    u8 filler0[0x28];
    u8 shown : 1;
    u8 stopped : 1;
    u8 pal : 4;
    u8 hi : 2;
};

struct AnimTick
{
    u8 filler0[0x18];
    const u8 *desc;
    u16 duration;
    u16 counter;
    u8 mode;
};

struct AnimFrameRec
{
    u8 filler0[0x18];
    const u8 *unk18;
    u8 unk1C;
    u8 unk1D;
    u16 unk1E;
    u8 unk20;
    u8 unk21;
};


extern u16 gUnk_03000D3C;
extern u16 gUnk_02000050;
extern u16 gUnk_02000054;
extern u8 gUnk_03000D18[];
extern u8 gUnk_03000D28[];
extern u8 gUnk_03000D40;
extern u32 gUnk_03000FB8;
extern struct AnimTask *gCurObj;
extern const u8 gAnimDescA[];
extern const u8 gClassD758[];
extern const u8 gObjHandler[];
extern const u8 gTimerDesc[];
extern const u8 gHeapTagLinkWindow[];
extern const u8 gLowBitMasks8[];
extern const u8 gTagCgdw[];
void cpu_fast_set(const void *src, void *dst, u32 control);
extern const u8 gHeapTagTextboxScene[];
extern const u8 gHeapTagSceneCreate[];
void cpu_set(void *src, void *dst, u32 control);
// A byte argument passed in its own stack slot (a one-byte aggregate, stored with strb).
typedef union __attribute__((packed)) { u8 value; } ByteArgX __attribute__((transparent_union));
// A BLKmode one-byte aggregate (the zero-length array keeps it out of a register), so the
// byte is stored straight into its stack slot: slot address first, then the value.
struct SceneByte
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SceneByte b; u8 value; } SceneByteArg __attribute__((transparent_union));
void init_scene_obj();
extern const u8 gFontGlyphParts[];
extern const u8 gHeapTagAnimTask[];
extern const u8 gTimerDesc[];
extern u32 gUnk_03000C84;

struct AnimGfx
{
    u8 *gfx;      /* 0xA000 bytes */
    u8 *gfxHalf;  /* gfx + 0x5000, copied to VRAM at vramOfs */
    void *buf8;   /* 0x280 bytes */
    u16 vramOfs;
    u16 unkE;
    u8 unk10;
    void *tableA; /* RAM copy of serial_routine_a .. gUnk_08000AF0 */
    void *tableB; /* RAM copy of serial_routine_b .. serial_routine_a */
};

extern const u8 gHeapTagAnimGfxBig[];
extern const u8 gHeapTagAnimGfxMid[];
extern const u8 gHeapTagAnimTableA[];
extern const u8 gHeapTagAnimTableB[];
extern u8 gUnk_08000AF0[];
extern u8 serial_routine_a[];
extern u8 serial_routine_b[];

/* Schedules the link timer in gUnk_03000D28 (see the tick below) while the link is in mode 2:
 * with a nonzero delay it starts the two-phase timer (delay, then `frames` frames ending in the
 * final state `finalState` & 1); with a zero delay it starts the last phase at once, and when
 * gSys[0x88B] bit 0 is set also moves the link state to 2. */
void serial_schedule(u16 delay, u16 frames, u32 finalState)
{
    u32 value = frames;

    if (gSys.linkMode == 1)
    {
        if (delay != 0)
        {
            ((struct SchedBits *)gUnk_03000D28)->lo2 = 1;
            ((struct SchedBits *)gUnk_03000D28)->bit2 = finalState & 1;
            *(u16 *)(gUnk_03000D28 + 2) = value;
            *(u16 *)(gUnk_03000D28 + 4) = delay;
        }
        else
        {
            if (gSys.optB != 0)
            {
                ((struct Bits18 *)gUnk_03000D18)->field45 = 2;
            }
            ((struct Bits28 *)gUnk_03000D28)->lo2 = 2;
            *(u16 *)(gUnk_03000D28 + 4) = value;
        }
    }
}

/* Per-frame tick of the timer serial_schedule sets up, while in link mode (gSys[0x888] & 6 == 2).
   gUnk_03000D28 holds the phase in bits 0-1 of byte 0 and the final state in bit 2, the second
   phase's length at +2 and the frame count at +4. Phase 1 counts down the delay, then (if gSys[0x88B]
   bit 0 is set) puts gUnk_03000D18 bits 4-5 into state 2 and starts phase 2; phase 2 counts down
   its length and then sets that state to the final state (0 or 1) and ends. */
void serial_timer_tick(void)
{
    u8 *sys = (u8 *)&gSys;

    if ((sys[0x888] & 6) == 2)
    {
        u32 bits;
        u8 *timer = gUnk_03000D28;
        u32 phase, count;

        bits = timer[0];
        phase = (bits << 30) >> 30;
        switch (phase)
        {
        case 1:
            count = *(u16 *)(timer + 4) - 1;
            *(u16 *)(timer + 4) = count;
            if ((u16)count == 0)
            {
                phase &= sys[0x88B];
                if (phase)
                    ((struct Bits18 *)gUnk_03000D18)->field45 = 2;
                ((struct SchedBits *)timer)->lo2 = 2;
                *(u16 *)(timer + 4) = *(u16 *)(timer + 2);
            }
            break;
        case 2:
            count = *(u16 *)(timer + 4);
            if (count != 0)
            {
                count--;
                *(u16 *)(timer + 4) = count;
                if ((u16)count == 0)
                {
                    u32 cleared;

                    if ((4 & bits) == 0)
                        ((struct Bits18 *)gUnk_03000D18)->field45 = 0;
                    else
                        ((struct Bits18 *)gUnk_03000D18)->field45 = 1;
                    cleared = ~3;
                    cleared &= bits;
                    timer[0] = cleared;
                }
            }
            break;
        }
    }
}

/* Enters phase 1 of the link timer while in link mode 2 (gSys[0x888] bits 1-2): sets the link
 * state (gUnk_03000D18 bits 4-5) to 1 and clears the timer's phase (gUnk_03000D28 bits 0-1). */
void serial_enter_phase_1(void)
{
    if (gSys.linkMode == 1)
    {
        ((struct Bits18 *)gUnk_03000D18)->field45 = 1;
        ((struct Bits28 *)gUnk_03000D28)->lo2 = 0;
    }
}

/* Back to phase 0 of the link timer while in link mode 2 (gSys[0x888] bits 1-2): clears the link state
 * (gUnk_03000D18 bits 4-5) and the timer's phase (gUnk_03000D28 bits 0-1). */
void serial_clear_phase(void)
{
    if (gSys.linkMode == 1)
    {
        ((struct Bits18 *)gUnk_03000D18)->field45 = 0;
        ((struct Bits28 *)gUnk_03000D28)->lo2 = 0;
    }
}

/* Starts the last phase of the link timer in gUnk_03000D28 (the serial_schedule tick), and while in
   link mode 2 (gSys[0x888] bits 1-2) also moves the link state to 2 when gSys[0x88B] bit 0 is set. */
void serial_start_phase_2(void)
{
    if (gSys.linkMode == 1)
    {
        if (gSys.optB != 0)
        {
            ((struct Bits18 *)gUnk_03000D18)->field45 = 2;
        }
        {
            u8 *timer = gUnk_03000D28;
            u16 zero = 0;

            *(u16 *)(timer + 4) = zero;
            ((struct Bits28 *)timer)->lo2 = 2;
        }
    }
}

/* Clears the link timer block gUnk_03000D28: two words filled with zero (cpu_set, 32-bit fill). */
void serial_clear_timer(void)
{
    u32 zero = 0;
    cpu_set(&zero, gUnk_03000D28, 0x05000002);
}

/* Serial timeout (timer 3 IRQ): with interrupts held off, turns off the timer 3 and serial interrupts and ends the
   transfer, then stops timer 3 and reloads it to 0x8000. The link phase (bits 1-3 of gUnk_03000D18) is set to 6. */
void serial_timeout(void)
{
    REG_IME = 0;
    REG_IE &= ~IRQ_TIMER3;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT &= ~SIO_START;
    REG_IME = 1;
    REG_TM3CNT_H = 0;
    REG_TM3CNT_L = 0x8000;
    ((struct Bits18b *)gUnk_03000D18)->mid3 = 6;
}

/* Returns serial slot `slot` placed at its bit position for the link mode in bits 6-7 of gUnk_03000D18:
 * slot << (2 * mode). The slot words of the serial packets are built from this. */
u32 serial_slot_bits(u32 slot, u32 unused1, u32 result)
{
    switch (gUnk_03000D18[0] >> 6)
    {
    case 0:
        result = slot;
        break;
    case 1:
        result = slot << 2;
        break;
    case 2:
        result = slot << 4;
        break;
    case 3:
        result = slot << 6;
        break;
    }
    return result;
}

struct SerialRx
{
    u8 filler0[8];
    u32 word8;
};

// Checks the 32-bit link word in the receive buffer. Its low nibble is a checksum: the XOR of
// the payload's seven nibbles (the top four bits, then the six below) must equal it.
// Returns 1 if the checksum fails, 0 if the word is good.
u8 serial_rx_error(void)
{
    u32 word = ((struct SerialRx *)gUnk_03000D18)->word8;
    register u32 payload asm("r4") = word >> 4;
    u32 check = word & 15;
    u32 sum = payload >> 24;
    u32 n = 6;
    u32 mask = 15;
    u32 diff;
    do {
        register u32 shift asm("r2") = --n * 4;
        register u32 nibble asm("r1") = payload;
        nibble >>= shift;
        nibble &= mask;
        sum ^= nibble;
    } while ((n = (u8)n));
    diff = sum;
    diff ^= check;
    return (-diff | diff) >> 31;
}

/* Resets the task's handler to gObjHandler, sets the busy flag in gSys + 0x88A (bit 3) and clears the
 * DISPCNT and BLDCNT shadow registers, then removes the task from list kind. */
void init_vt_08cdd748_reset(struct AnimTask *task, u32 kind)
{
    task->unk18 = gObjHandler;
    {
        struct Sys *sys = &gSys;

        sys->resetCombo = 1;
    }
    *(u16 *)0x02000000 = 0;
    *(u16 *)0x02000050 = 0;
    task_remove((struct ListNode *)task, kind);
}

void init_scene_obj(void *obj, u32 n, const void *tag, s32 arg, SceneByteArg a5, SceneByteArg a6);

struct SplinePoint
{
    s16 x;
    s16 y;
};

struct SplinePath
{
    struct SplinePoint *points;
    u16 count;
    u8 filler6[2];
    s32 speed;
    s32 pos;
};

extern u8 sprite_hook_c[];
/* The end of serial_routine_b's block is the address of serial_routine_a (0x0800098C), but the
   original loads it from a literal pool entry of its own, so it was a symbol of its own; spelled
   here from the symbol before it (sprite_hook_c, 0x080008F0) until config/symbols.txt gets a
   `dup=serial_routine_b_end` on serial_routine_a, as decompress_routine_end has. */
#define SERIAL_ROUTINE_B_END (sprite_hook_c + 0x9C)

// Sets one pixel of a 4bpp 256-pixel-wide bitmap (odd x is the high nibble).
static inline void plot_4bpp(u8 **bitmap, s16 x, s16 y, s16 color)
{
    u8 *p = *bitmap + (y * 256 + x) / 2;
    s16 odd = x & 1;

    if (odd)
    {
        *p = (*p & 0xF) | (color * 16);
    }
    else
    {
        *p &= 0xF0;
        *p |= color;
    }
}
