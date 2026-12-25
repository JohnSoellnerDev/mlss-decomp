/* What touches the hardware in each frame: the copies of the display registers, the keys, the restart, sleep,
 * play time and the callbacks of the interrupts. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/map_units.h"
#include "struct/sys.h"
#include "system/hardware.h"
#include "system/main.h"

extern const u16 gKeyRepeatMaskPairs[];

/* Copies a word of the registers, or its lower half, and goes on to the next word. */
#define COPY_REG32(dst, src) *(dst)++ = *(src)++

#define COPY_REG16(dst, src)       \
    *(u16 *)(dst) = *(u16 *)(src); \
    (src)++;                       \
    (dst)++

/* Copies the shadow of the LCD I/O registers to the hardware, register by register: halfwords where a
   register has 16 bits and nothing behind it, words otherwise. */
void copy_shadow_to_io(void)
{
    u32 *src = (u32 *)EWRAM_START;
    u32 *dst = (u32 *)REG_BASE;

    COPY_REG16(dst, src); /* DISPCNT */
    COPY_REG16(dst, src); /* DISPSTAT */

    COPY_REG32(dst, src); /* BG0CNT, BG1CNT */
    COPY_REG32(dst, src); /* BG2CNT, BG3CNT */
    COPY_REG32(dst, src); /* BG0HOFS, BG0VOFS */
    COPY_REG32(dst, src); /* BG1HOFS, BG1VOFS */
    COPY_REG32(dst, src); /* BG2HOFS, BG2VOFS */
    COPY_REG32(dst, src); /* BG3HOFS, BG3VOFS */

    COPY_REG32(dst, src); /* BG2PA, BG2PB */
    COPY_REG32(dst, src); /* BG2PC, BG2PD */
    COPY_REG32(dst, src); /* BG2X */
    COPY_REG32(dst, src); /* BG2Y */
    COPY_REG32(dst, src); /* BG3PA, BG3PB */
    COPY_REG32(dst, src); /* BG3PC, BG3PD */
    COPY_REG32(dst, src); /* BG3X */
    COPY_REG32(dst, src); /* BG3Y */

    COPY_REG32(dst, src); /* WIN0H, WIN1H */
    COPY_REG32(dst, src); /* WIN0V, WIN1V */
    COPY_REG32(dst, src); /* WININ, WINOUT */

    COPY_REG16(dst, src); /* MOSAIC */
    COPY_REG32(dst, src); /* BLDCNT, BLDALPHA */
    COPY_REG16(dst, src); /* BLDY */
}

/* The d-pad, one direction a quarter turn from the next */
enum
{
    PAD_UP,
    PAD_RIGHT,
    PAD_DOWN,
    PAD_LEFT,
};

#define SWAP_DIRS(dpad, dir0, dir1)  \
    {                                \
        u8 held = (dpad)[dir0];      \
                                     \
        (dpad)[dir0] = (dpad)[dir1]; \
        (dpad)[dir1] = held;         \
    }

/* Makes the keys the game reads (keys[1]) out of the pad's (keys[0]): turns and swaps the d-pad as the
   settings say and adds forced keys. */
void poll_keys(void)
{
    u16 keys;
    u8 dpad[4];
    s32 turn;
    u8 up;

    keys = gSys.keys[0].held & gSys.keyMask;
    dpad[PAD_UP] = (keys >> 6) & 1;

    dpad[PAD_RIGHT] = (keys >> 4) & 1;
    dpad[PAD_DOWN] = (keys >> 7) & 1;
    dpad[PAD_LEFT] = (keys >> 5) & 1;
    for (turn = 0; turn < gSys.dpadTurns; turn++)
    {
        up = dpad[PAD_UP];
        dpad[PAD_UP] = dpad[PAD_LEFT];
        dpad[PAD_LEFT] = dpad[PAD_DOWN];
        dpad[PAD_DOWN] = dpad[PAD_RIGHT];
        dpad[PAD_RIGHT] = up;
    }

    if (gSys.swapUpDown)
        SWAP_DIRS(dpad, PAD_UP, PAD_DOWN)
    if (gSys.swapRightLeft)
        SWAP_DIRS(dpad, PAD_RIGHT, PAD_LEFT)

    keys &= 0xFF0F;
    keys |= (dpad[PAD_UP] << 6) | (dpad[PAD_RIGHT] << 4) | (dpad[PAD_DOWN] << 7) | (dpad[PAD_LEFT] << 5);
    gSys.keys[1].held &= ~gSys.keysOnce;
    update_key_state((u16)(keys | gSys.keysForced | gSys.keysOnce), 1);
    gSys.keysOnce = 0;
}

/* Finds the keys pressed and released, and the auto-repeat of each group of gKeyRepeatMaskPairs: after
   `delay` frames, then every `interval` frames. */
void update_key_state(u32 keys, u32 slot)
{
    struct KeyRecord *rec;
    u32 now;
    u32 prev;
    u32 held;
    u32 fired;
    u32 i;
    u32 down;

    rec = &gSys.keys[slot];
    now = (keys << 22) >> 22; /* the 10 key bits */
    prev = rec->held;
    rec->pressed = now & ~prev;
    rec->released = prev & ~now;

    fired = 0;
    held = rec->held;
    for (i = 0; i < 8; i++)
    {
        down = gKeyRepeatMaskPairs[i] & now;
        if (down != 0)
        {
            if ((held & down) == 0)
            {
                /* just pressed */
                fired |= down;
                rec->counters[i] = rec->delay;
            }
            else
            {
                if (--rec->counters[i] == 0)
                {
                    fired |= down;
                    rec->counters[i] = rec->interval;
                }
            }
        }
        else
        {
            rec->counters[i] = down;
        }
    }

    rec->fired = fired;
    rec->held = now;
}

void restart_game(void)
{
    gSys.resetting = 1;
    DmaStop(0);
    DmaStop(1);
    DmaStop(2);
    DmaStop(3);
    soft_reset(RESET_ALL_BUT_RAM);
}

void sys_unused_nop(void)
{
}

/* Sets the play time and starts counting. */
void start_play_time(u32 frames)
{
    gSys.playTime = frames;
    gSys.tickOn = 1;
}

/* Stops the console until L, R and Select are pressed together. KEY_IRQ_ENABLE is not set. */
void sleep_until_key(void)
{
    u16 dispcnt;
    u16 ie;

    dispcnt = REG_BUF_DISPCNT;
    REG_DISPCNT = DISPCNT_FORCED_BLANK;
    REG_BUF_DISPCNT = REG_DISPCNT;
    REG_KEYCNT = KEY_IRQ_ALL | L_BUTTON | R_BUTTON | SELECT_BUTTON;

    REG_IME = 0;
    ie = REG_IE;
    REG_IE = IRQ_KEYPAD | IRQ_GAMEPAK;
    REG_IF = 0;
    REG_IME = 1;

    sound_bias_off();
    SystemCall(3); /* Stop */
    sound_bias_on();
    REG_IME = 0;
    REG_IE = ie;
    REG_IME = 1;

    REG_BUF_DISPCNT = dispcnt;
    vblank_intr_wait();
}

void oam_affine_identity_init(void)
{
    u16 *oamBuf;
    s32 i;

    oamBuf = (u16 *)gSys.oam[gSys.oamBank];
    for (i = 32; i != 0; i--, oamBuf += 16)
    {
        oamBuf[3] = FIXED(1);
        oamBuf[7] = 0;
        oamBuf[11] = 0;
        oamBuf[15] = FIXED(1);
    }
}

void irq_nop(void)
{
}

/* Sets an interrupt handler (enum IrqSlot); NULL takes it away. The VBlank one is called by the system's own
   handler. */
void set_irq_callback(u32 slot, void *handler)
{
    if (handler == NULL)
        handler = irq_nop;

    REG_IME = 0;

    if (slot == IRQ_SLOT_VBLANK)
        gSys.irqCallback = handler;
    else
        gIrqHandlerTable[slot] = handler;

    REG_IME = 1;
}
