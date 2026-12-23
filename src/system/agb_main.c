/* The system: start-up and main loop, DMA queue, keys, heap, music and sound volume, decompression queue,
   task list, multiplayer link and the Game Boy Player's rumble. */

#include "global.h"
#include "struct/sys.h"
#include "struct/reset_info.h"
#include "struct/task.h"
#include "system/ram_routines.h"
#include "scene/scene_overlay.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "system/save_game.h"
#include "text/window.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "sound/mixer.h"
#include "sound/sound_driver.h"
#include "agb/libagbsyscall.h"
#include "struct/unpack_job.h"

extern u32 gIrqHandlerTable[];
extern u8 gSoundInfo[];
extern struct HeapBlock gHeapBase;
extern u8 gHeapInitTags[];
extern struct HeapBlock end;
extern const u16 gKeyRepeatMaskPairs[];
extern const u8 gHeapTags[];
extern const u8 gHeapTagBootTextbox[];
extern const u8 gHeapTagBootScene[];
extern const u8 gHeapTagGbPlayerLogo[];
extern const u8 gHeapTagBootFree[];
extern u8 iwram_math_start[];
extern const u32 gRomBootWords[];
extern u8 gIrqHandlerCode[];
extern u8 irq_handler[];

/* The heap tags of the system's own blocks lie in one table with the words of the Game Boy Player handshake. */
#define HEAP_TAG_DMA_QUEUE (gHeapTags + 0x08)
#define HEAP_TAG_MATH (gHeapTags + 0x10)
#define HEAP_TAG_MEMORY (gHeapTags + 0x18)
#define HEAP_TAG_RANDOM (gHeapTags + 0x20)
#define HEAP_TAG_UNPACK (gHeapTags + 0x48)
/* Plain addresses: as offsets from gHeapTags GCC would derive one from the other. */
#define HEAP_TAG_MULTI_LINK ((const u8 *)0x081DE8A8)
#define HEAP_TAG_MULTI_LINK_BUF ((const u8 *)0x081DE8AC)
#define HEAP_TAG_MULTI_LINK_CODE ((const u8 *)0x081DE8B4)
#define gHandshakeWords ((const u16 *)(gHeapTags + 0x64)) /* "NINTENDO" */

/* A word of the ROM's start-up code: the end of the IWRAM the game may use, above it are the stacks. */
#define IWRAM_HEAP_END (((const u32 *)gRomBootWords)[1])

/* One step of a fade: TRUE while it is still running. */
static inline u8 fade_step(u16 *value, u8 *count, s16 speed, u16 target, u8 period)
{
    s32 v;

    if (++*count == period)
    {
        *value = target;
        return FALSE;
    }
    v = *value;
    v += speed;
    if (speed > 0)
    {
        if (v > target)
            v = target;
    }
    else if (speed < 0)
    {
        if (v < target)
            v = target;
    }
    *value = v;
    return TRUE;
}

struct DmaQueueEntry
{
    u32 src;           /* or the fill value */
    u32 dst;
    u32 len : 19;      /* bytes */
    u8 isFill : 1;     /* a fill (src is the value), not a copy */
    u8 is32 : 1;       /* unit 0x20: 32-bit transfer */
    u8 keep : 1;       /* kept in the queue after it ran */
    u32 unused8_22 : 10;
    u32 control;       /* of DMA3 */
};

/* Header in front of every heap block; the blocks of a pool form a doubly linked list in address
   order. size counts the header; bit 0 (HEAP_BLOCK_FREE) is set while the block is free. tag names
   the block's owner (4 chars, not terminated). */
struct HeapBlock
{
    struct HeapBlock *prev;
    struct HeapBlock *next;
    u32 size;
    u8 tag[4];
};

#define HEAP_BLOCK_FREE 1
#define HEAP_FREE_TAG gHeapTagBootFree /* tag of a free block */

/* The task that shows the Game Boy Player logo at boot. The player only answers a game that shows it. */
struct GbPlayerLogoTask
{
    struct Task task;
    s8 timer; /* frames left in the current state */
    u8 filler1D;
    u16 keys; /* d-pad keys held this frame */
    u16 prevKeys;
    u8 filler22[2];
    u32 dpadPressTime; /* counter when all four directions were last pressed together */
    u32 prevDpadPressTime;
    void (*onDone)(void); /* runs once the picture has faded out */
};

/* A+B+Select+Start resets the game; L+R+Select puts it to sleep. */
#define SOFT_RESET_KEYS (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON)
#define SLEEP_KEYS (L_BUTTON | R_BUTTON | SELECT_BUTTON)

void agb_main(void)
{
    u32 tmp;
    s32 i;
    u64 *oam;
    void *p;
    u32 valid;
    REG_WAITCNT = 0x4014;
    if (gResetInfo.bootMode == BOOT_MARIO_BROS)
    {
        __mb_rom_entry_branch_from_thumb();
    }
    REG_SOUNDCNT_L = 0;
    REG_SOUNDCNT_H &= 0xCCFF;
    register_ram_reset(0xFC);
    REG_WAITCNT = 0x4014;
    CpuFillFrom(tmp, 0, (void *)IWRAM_START, IWRAM_HEAP_END - (IWRAM_START + 0x200));
    CpuFillFrom(tmp, 0, (void *)EWRAM_START, 0x3FFF8);
    gSys.gbPlayer = gResetInfo.gbPlayer;
    gSys.maySleep = 0;
    REG_IME = 0;
    REG_IE = IRQ_GAMEPAK;
    REG_IME = 1;
    REG_DISPCNT = DISPCNT_FORCED_BLANK;
    REG_BUF_DISPCNT = DISPCNT_FORCED_BLANK;
    CpuFillFrom(tmp, (u32)irq_nop, gIrqHandlerTable, 0x38);
    CpuCopy16(irq_handler, gIrqHandlerCode, 0x300);
    gIrqHandlerTable[IRQ_SLOT_VBLANK] = (u32)vblank_irq_callback;
    gSys.irqCallback = irq_nop;
    INTR_VECTOR = gIrqHandlerCode;
    init_heaps();
    p = heap_new_array(0x800, 1, HEAP_TAG_DMA_QUEUE, 0);
    gSys.dmaQueue = p;
    CpuFillFrom(tmp, 0, p, 0x800);
    oam = (u64 *)gSys.oam;
    for (i = 0x100; i != 0; i--)
    {
        *(oam++) = 0x200;
    }

    gSys.oamBank = 0;
    gSys.oamCur = (u16 *)gSys.oam[0];
    gSys.keyMask = 0x3FF;
    for (i = 0; i < 4; i++)
    {
        gSys.keys[i].delay = 10;
        gSys.keys[i].interval = 2;
    }

    gSys.keyPeriod = 1;
    gSys.keyTimer = 0;
    if (gSys.mathRoutines == NULL)
    {
        gSys.mathRoutines = heap_new_array(((u32)gSineTable) - ((u32)iwram_math_start), 0, HEAP_TAG_MATH, 0);
    }
    math_routines_init(gSys.mathRoutines);
    if (gSys.memRoutines == NULL)
    {
        gSys.memRoutines = heap_new_array(iwram_sqrt - iwram_fill, 0, HEAP_TAG_MEMORY, 0);
    }
    mem_routines_init(gSys.memRoutines);
    if (gSys.mt == NULL)
    {
        gSys.mt = heap_new_array(0x9C8, 1, HEAP_TAG_RANDOM, 0);
    }
    mt19937_seed(gSys.mt, 0x49895963);
    valid = save_init();
    gSys.saveValid = valid;
    gResetInfo.recordSaved = 0;
    if (gSys.saveValid && (gResetInfo.bootMode == BOOT_RESTARTED))
    {
        gResetInfo.recordSaved = save_mario_bros_record();
    }
    sound_init();
    unpack_reset();
    unpack_init();
    REG_IME = 0;
    REG_BUF_DISPSTAT |= DISPSTAT_VBLANK_IRQ;
    REG_IE |= IRQ_VBLANK;
    REG_IF |= IRQ_VBLANK;
    REG_IME = 1;
    BG_PALETTE(0)[0] = 0x7FFF;
    gSys.palMask = 0xFFFFFFFF;
    gSys.objPalDirty = 0xFFFF;
    gSys.bgPalDirty = 0xFFFF;
    flush_palette_blocks();
    copy_shadow_to_io();
    frame_update();
    gSys.resetCombo = 1;
    if (gResetInfo.bootMode == BOOT_RESTARTED)
    {
        update_key_state((u16)(~REG_KEYINPUT), 0);
        if (gSys.lang == LANG_NONE)
        {
            gSys.lang = gResetInfo.lang;
        }
        gResetInfo.bootMode = BOOT_NORMAL;
        if (!gResetInfo.recordSaved)
        {
            gResetInfo.recordSaved = 0;
            save_error_screen_create(heap_new(0x40, 0, gHeapTagBootTextbox, 0), 8, gHeapTagBootScene);
        }
        else
        {
            title_init(heap_new(0xE4, 0, gHeapTagBootScene, 0), 8, gHeapTagBootScene, 2);
        }
    }
    else
    {
        gbplayer_logo_create(heap_new(sizeof(struct GbPlayerLogoTask), 0, gHeapTagGbPlayerLogo, 0), 1,
                             gHeapTagGbPlayerLogo, start_logo_or_format);
    }
    for (;;)
    {
        run_tasks();
        __irq_registry_hook_from_thumb();
        frame_update();
    }
}

extern u8 gUnpackBusy;
struct LinkState;
extern struct LinkState *gMultiLink;

/* The end of a frame: the reset and sleep key combinations, the wait for VBlank, the keys, and the change to
   the other OAM buffer, which starts hidden but keeps its affine parameters. */
void frame_update(void)
{
    u32 keys;
    struct OamSlot *dst;
    struct OamSlot *src;
    u32 i;

    rumble_tick();
    sound_step_fades();
    if (gSys.resetCombo && (gSys.keys[0].held & SOFT_RESET_KEYS) == SOFT_RESET_KEYS &&
        (gSys.keys[0].pressed & SOFT_RESET_KEYS) != 0)
        restart_game();

    /* sleep: hold L+R+Select (no other key), then release them; after waking, asleep stays set
       until they are released, so the wake combo doesn't arm it again */
    if (gSys.easySleep && gSys.maySleep)
    {
        if (gSys.asleep)
        {
            if ((gSys.keys[0].held & SLEEP_KEYS) == 0)
                gSys.asleep = 0;
        }
        else if (gSys.sleepArmed)
        {
            keys = gSys.keys[0].held;
            if ((keys & ~SLEEP_KEYS) != 0)
                gSys.sleepArmed = 0;
            else if ((keys & SLEEP_KEYS) == 0)
            {
                gSys.sleepArmed = 0;
                sleep_until_key();
                gSys.asleep = 1;
            }
        }
        else
        {
            if ((gSys.keys[0].held & SLEEP_KEYS) == SLEEP_KEYS)
                gSys.sleepArmed = 1;
        }
    }

    if (!gSys.waitIntr)
    {
        if (gUnpackBusy == 0)
            vblank_intr_wait();
    }
    else
    {
        intr_wait(1, 0x80);
    }

    gSys.vblankCount = 0;
    multi_link_frame();
    gSys.updateCount++;
    if (gSys.playTime < 0xFFFFFFFF)
        gSys.playTime += gSys.tickOn;
    if (++gSys.keyTimer >= gSys.keyPeriod)
    {
        update_key_state((u16)~REG_KEYINPUT, 0);
        gSys.keyTimer = 0;
    }
    if (!gSys.oamHold)
    {
        /* swap the OAM buffers; the new one is hidden, keeping the old one's attr3 (affine params) */
        gSys.oamBank ^= gSys.oamSwap;
        gSys.oamCur = (u16 *)gSys.oam[gSys.oamBank];
        dst = (struct OamSlot *)gSys.oamCur;
        src = (struct OamSlot *)gSys.oam[gSys.oamBank ^ gSys.oamSwap];
        for (i = 0x80; i != 0; i--, dst++, src++)
        {
            dst->attr01 = 0x200;
            dst->attr2.half = 0;
            dst->attr3 = src->attr3;
        }
    }
    if (gMultiLink == NULL && gSys.noPoll == 0)
        poll_keys();
}

/* The VBlank interrupt handler: shows what the last frame prepared (I/O registers, OAM, palettes, queued
   DMAs) and drives the sound. */
void vblank_irq_callback(void)
{
    multi_link_vblank();
    if (gSys.vcountMode == 0)
        sound_flip_buffer();
    copy_shadow_to_io();
    if (!gSys.cpuCopy)
    {
        DmaCopy32(3, gSys.oam[gSys.oamBank ^ gSys.oamSwap], OAM, 0x400);
    }
    else
    {
        MEM_COPY((void *)gSys.oam[gSys.oamBank ^ gSys.oamSwap], (u8 *)OAM, 0x400);
    }
    flush_palette_blocks();
    dma_queue_drain();
    gSys.irqCallback();
    sound_update();
    gSys.vblankCount++;
    gSys.frameCount++;
    REG_IME = 0;
    INTR_CHECK |= IRQ_VBLANK;
    REG_IME = 1;
}

/* Copies the changed palettes that palMask allows to palette RAM. */
void flush_palette_blocks(void)
{
    u32 dirty;
    u16 *src;
    u16 *dst;

    if (gSys.palMask == 0)
        return;
    dirty = (gSys.objPalDirty << 16) | gSys.bgPalDirty;
    dirty &= gSys.palMask;
    if (gSys.cpuCopy == 0)
    {
        src = BG_PALETTE(0);
        dst = (u16 *)PLTT;
        while (dirty != 0)
        {
            if ((dirty & 1) != 0)
            {
                DmaCopy32(3, src, dst, 0x20);
            }
            src += 16;
            dst += 16;
            dirty >>= 1;
        }
    }
    else
    {
        src = BG_PALETTE(0);
        dst = (u16 *)PLTT;
        while (dirty != 0)
        {
            if ((dirty & 1) != 0)
                CpuFastCopy(src, dst, 0x20);
            src += 16;
            dst += 16;
            dirty >>= 1;
        }
    }
    gSys.bgPalDirty = 0;
    gSys.objPalDirty = 0;
}

/* Copies len bytes in units of 16 or 32 bits. flags 2: at once; 0: in the next VBlank; 1: in every
   VBlank. Returns 0 if the queue is full. */
u32 dma_copy_or_queue(const void *src, void *dst, u32 len, u32 unit, u32 flags)
{
    if (flags == 2)
    {
        if (unit == 0x20)
        {
            if (gSys.cpuCopy)
            {
                MEM_COPY(src, dst, len);
            }
            else
            {
                DmaCopy32(3, src, dst, len);
            }
        }
        else if (gSys.cpuCopy)
        {
            CpuCopy16(src, dst, len);
        }
        else
        {
            DmaCopy16(3, src, dst, len);
        }
    }
    else
    {
        struct DmaQueueEntry *e;
        u32 i;
        u32 is32;
        u32 ctl;

        REG_IME = 0;
        e = gSys.dmaQueue;
        for (i = 0x80; i != 0; i--, e++)
        {
            if (e->dst != 0)
            {
                if (e->dst != (u32)dst)
                    continue;
            }
            else
            {
                do
                {
                    gSys.dmaCount++;
                } while (0);
            }
            e->src = (u32)src;
            e->dst = (u32)dst;
            e->len = len;
            e->isFill = 0;
            is32 = unit == 0x20;
            e->is32 = is32;
            e->keep = flags;
            if (unit == 0x20)
            {
                u32 count = len;

                count >>= 2;
                ctl = 0x84000000 | count;
            }
            else
            {
                u32 count = len;

                count >>= 1;
                ctl = 0x80000000 | count;
            }
            e->control = ctl;
            REG_IME = 1;
            return 1;
        }
        REG_IME = 1;
        return 0;
    }
    return 1;
}

/* Like dma_copy_or_queue, but fills with a value. */
u32 dma_fill_or_queue(u32 value, void *dst, u32 len, u32 unit, u32 flags)
{
    vu16 fill;

    if (flags == 2)
    {
        if (unit == 0x20)
        {
            MEM_FILL(value, dst, len);
        }
        else if (gSys.cpuCopy)
        {
            fill = value;
            cpu_set((void *)&fill, dst, CPU_SET_SRC_FIXED | ((len / 2) & 0x1FFFFF));
        }
        else
        {
            fill = value;
            DmaSet(3, &fill, dst, ((DMA_ENABLE | DMA_SRC_FIXED) << 16) | len / 2);
        }
    }
    else
    {
        struct DmaQueueEntry *e;
        u32 i;
        u32 is32;
        u32 ctl;

        REG_IME = 0;
        e = gSys.dmaQueue;
        for (i = 0x80; i != 0; i--, e++)
        {
            if (e->dst != 0)
            {
                if (e->dst != (u32)dst)
                    continue;
            }
            else
            {
                gSys.dmaCount++;
            }
            e->src = value;
            e->dst = (u32)dst;
            e->len = len;
            e->isFill = 1;
            is32 = unit == 0x20;
            e->is32 = is32;
            e->keep = flags;
            if (unit == 0x20)
            {
                u32 count = len;

                count >>= 2;
                ctl = 0x85000000 | count;
            }
            else
            {
                u32 count = len;

                count >>= 1;
                ctl = 0x81000000 | count;
            }
            e->control = ctl;
            REG_IME = 1;
            return 1;
        }
        REG_IME = 1;
        return 0;
    }
    return 1;
}

/* Takes the entry for dst out of the DMA queue. */
u32 dma_cancel_request(u32 dst)
{
    s32 i;
    s32 j;

    for (i = 0; i < gSys.dmaCount; i++)
    {
        if (gSys.dmaQueue[i].dst == dst)
        {
            struct DmaQueueEntry *q;

            REG_IME = 0;
            for (j = i + 1; i < gSys.dmaCount - 1; i++, j++)
            {
                q = gSys.dmaQueue;
                q[i] = q[j];
            }
            {
                u32 zero = 0;

                q = gSys.dmaQueue;
                q[i].src = zero;
                q[i].dst = zero;
            }
            gSys.dmaCount--;
            REG_IME = 1;
            return 1;
        }
    }
    return 0;
}

/* Runs the queue as far as the VBlank lasts, drops the entries that are done and closes the gaps. */
void dma_queue_drain(void)
{
    struct DmaQueueEntry *e;
    struct DmaQueueEntry *f;
    s32 i;
    s32 j;
    u16 fill;
    struct DmaQueueEntry *p;
    s32 count;

    if (!gSys.cpuCopy)
    {
        u32 n;

        e = gSys.dmaQueue;
        for (n = gSys.dmaCount; n != 0 && !((REG_DISPSTAT ^ 1) & 1); n--, e++)
        {
            if (e->isFill == 0)
            {
                DmaSet(3, e->src, e->dst, e->control);
            }
            else if (e->is32 != 0)
            {
                MEM_FILL(e->src, (void *)e->dst, e->len);
            }
            else
            {
                u16 *fp = &fill;

                *fp = e->src;
                DmaSet(3, fp, e->dst, e->control);
            }
            if (e->keep == 0)
                e->dst = 0;
        }
    }
    else
    {
        u32 n;

        e = gSys.dmaQueue;
        for (n = gSys.dmaCount; n != 0 && !((REG_DISPSTAT ^ 1) & 1); n--, e++)
        {
            if (e->isFill == 0)
            {
                if (e->is32 != 0)
                    MEM_COPY((void *)e->src, (void *)e->dst, e->len);
                else
                    CpuCopy16((void *)e->src, (void *)e->dst, e->len);
            }
            else if (e->is32 != 0)
            {
                MEM_FILL(e->src, (void *)e->dst, e->len);
            }
            else
            {
                fill = e->src;
                cpu_set(&fill, (void *)e->dst, CPU_SET_SRC_FIXED | e->len / 2);
            }
            if (e->keep == 0)
                e->dst = 0;
        }
    }

    i = 0;
    e = gSys.dmaQueue;
    for (; i < gSys.dmaCount - 1; i++, e++)
    {
        if (e->dst == 0)
        {
            j = i;
            f = e;
            while (j < gSys.dmaCount)
            {
                j++;
                f++;
                if (j >= gSys.dmaCount)
                    continue;
                if (f->dst != 0)
                {
                    *e = *f;
                    f->dst = 0;
                    goto next;
                }
            }
        next:
            if (j == gSys.dmaCount)
                break;
        }
    }
    count = 0;
    p = gSys.dmaQueue;
    while (p->dst != 0)
    {
        p++;
        count++;
    }
    gSys.dmaCount = count;
}

/* Copies the shadow of the LCD I/O registers to the hardware, register by register: halfwords where a
   register has 16 bits, words otherwise. */
void copy_shadow_to_io(void)
{
    u32 *src = (u32 *)EWRAM_START;
    u32 *dst = (u32 *)REG_BASE;

    *(u16 *)dst = *(u16 *)src;
    src++;
    dst++;
    *(u16 *)dst = *(u16 *)src;
    src++;
    dst++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *(u16 *)dst = *(u16 *)src;
    src++;
    dst++;
    *dst++ = *src++;
    *(u16 *)dst = *(u16 *)src;
}

/* Makes the keys the game reads (keys[1]) out of the pad's (keys[0]): turns and swaps the d-pad as the
   settings say and adds forced keys. */
void poll_keys(void)
{
    u32 keys;
    u8 dpad[4];
    s32 turn;
    u8 prev;

    keys = gSys.keys[0].held & gSys.keyMask;
    dpad[0] = (keys >> 6) & 1;
    dpad[1] = (keys >> 4) & 1;
    dpad[2] = (keys >> 7) & 1;
    dpad[3] = (keys >> 5) & 1;
    for (turn = 0; turn < gSys.dpadTurns; turn++)
    {
        prev = dpad[0];
        dpad[0] = dpad[3];
        dpad[3] = dpad[2];
        dpad[2] = dpad[1];
        dpad[1] = prev;
    }
    if (gSys.swapUpDown)
    {
        u8 tmp = dpad[0];
        dpad[0] = dpad[2];
        dpad[2] = tmp;
    }
    if (gSys.swapRightLeft)
    {
        u8 tmp = dpad[1];
        dpad[1] = dpad[3];
        dpad[3] = tmp;
    }
    keys &= 0xFF0F;
    keys |= (dpad[0] << 6) | (dpad[1] << 4) | (dpad[2] << 7) | (dpad[3] << 5);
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
    u32 left;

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
                left = rec->counters[i] - 1;
                rec->counters[i] = left;
                if ((left << 24) == 0)
                {
                    fired |= down;
                    rec->counters[i] = rec->interval;
                }
            }
        }
        else
            rec->counters[i] = down;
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
    soft_reset(0xFC);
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

/* Stops the console until a key is pressed (KEYCNT 0x8304: L, R and Select together). */
void sleep_until_key(void)
{
    u16 dispcnt;
    u16 ie;

    dispcnt = *(vu16 *)EWRAM_START;
    REG_DISPCNT = DISPCNT_FORCED_BLANK;
    *(vu16 *)EWRAM_START = REG_DISPCNT;
    REG_KEYCNT = 0x8304;
    REG_IME = 0;
    ie = REG_IE;
    REG_IE = IRQ_KEYPAD | IRQ_GAMEPAK;
    REG_IF = 0;
    REG_IME = 1;
    sound_bias_off();
    SystemCall(3);
    sound_bias_on();
    REG_IME = 0;
    REG_IE = ie;
    REG_IME = 1;
    *(vu16 *)EWRAM_START = dispcnt;
    vblank_intr_wait();
}

void oam_affine_identity_init(void)
{
    u16 *oamBuf;
    s32 i;

    oamBuf = (u16 *)gSys.oam[gSys.oamBank];
    for (i = 32; i != 0; i--, oamBuf += 16)
    {
        oamBuf[3] = 0x100;
        oamBuf[7] = 0;
        oamBuf[11] = 0;
        oamBuf[15] = 0x100;
    }
}

void irq_nop(void)
{
}

/* Sets an interrupt handler (enum IrqSlot); NULL takes it away. The VBlank one is called by the system's own
   handler. */
void set_irq_callback(u32 kind, void *handler)
{
    u32 h = (u32)handler;
    u32 base;
    u32 table;
    if (h == 0)
        h = (u32)irq_nop;
    REG_IME = 0;
    if (kind == 2)
    {
        base = (u32)&gSys;
        table = 0x8C4;
    }
    else
    {
        table = (u32)gIrqHandlerTable;
        base = kind << 2;
    }
    *(u32 *)(base + table) = h;
    REG_IME = 1;
}

/* Makes both heaps one free block each: heap 0 in IWRAM, heap 1 in EWRAM. */
void init_heaps(void)
{
    u32 fill;
    struct HeapBlock *heap;
    u32 *top;
    u32 start;
    u8 tag0;
    u8 tag1;
    u8 tag2;
    u8 tag3;

    fill = 0;
    heap = &end;
    top = (u32 *)&gRomBootWords[1];
    start = (u32)heap + 0x200;
    cpu_set(&fill, heap, CPU_SET_SRC_FIXED | CPU_SET_32BIT | ((*top - start) / 4 & 0x1FFFFF));
    heap->prev = NULL;
    heap->next = NULL;
    heap->size = (*top - start) | HEAP_BLOCK_FREE;
    tag0 = heap->tag[0] = HEAP_FREE_TAG[0];
    tag1 = heap->tag[1] = HEAP_FREE_TAG[1];
    tag2 = heap->tag[2] = HEAP_FREE_TAG[2];
    tag3 = heap->tag[3] = HEAP_FREE_TAG[3];
    CpuFillFrom(fill, 0, &gHeapBase, 0x3F378);
    gHeapBase.prev = NULL;
    gHeapBase.next = NULL;
    gHeapBase.size = 0x3F378 | HEAP_BLOCK_FREE;
    gHeapInitTags[0] = tag0;
    gHeapInitTags[1] = tag1;
    gHeapInitTags[2] = tag2;
    gHeapInitTags[3] = tag3;
}

/* Frees a block and merges it with free neighbours. */
void heap_free(void *p)
{
    struct HeapBlock *blk;
    struct HeapBlock *prev;
    struct HeapBlock *next;
    struct HeapBlock *after;
    s32 k;

    if (p == NULL)
        return;
    blk = (struct HeapBlock *)p - 1;
    prev = blk->prev;
    next = blk->next;
    blk->size = blk->size | HEAP_BLOCK_FREE;
    for (k = 0; k < 4; k++)
        blk->tag[k] = HEAP_FREE_TAG[k];
    if (next != NULL && (next->size & HEAP_BLOCK_FREE) != 0)
    {
        blk->size = blk->size + (next->size & ~1);
        after = next->next;
        blk->next = after;
        if (after != NULL)
            after->prev = blk;
    }
    if (prev != NULL && (prev->size & HEAP_BLOCK_FREE) != 0)
    {
        prev->size = prev->size + (blk->size & ~1);
        after = blk->next;
        prev->next = after;
        if (after != NULL)
            after->prev = prev;
    }
}

/* Takes the first free block that is large enough from a heap (0: IWRAM, 1: EWRAM) and splits it if more than
   16 bytes would be left over. Returns NULL if nothing fits. */
void *heap_alloc_block(u32 pool, u32 size, const u8 *tag)
{
    struct HeapBlock *block;
    struct HeapBlock *rest;
    struct HeapBlock *next;
    u8 *dst;
    void *mem;
    u32 needed;
    u32 total;
    u32 blockSize;
    u32 left;
    s32 k;

    if (size == 0)
        return NULL;
    block = &gHeapBase;
    if (pool == 0)
        block = &end;
    size = (size + 3) & ~3;
    do
    {
        blockSize = block->size;
        if ((blockSize & HEAP_BLOCK_FREE) != 0)
        {
            needed = total = size + sizeof(struct HeapBlock);
            if (blockSize >= total)
            {
                blockSize &= ~HEAP_BLOCK_FREE;
                if (blockSize > size + 2 * sizeof(struct HeapBlock))
                {
                    /* split: the rest becomes a free block right after this one */
                    rest = (struct HeapBlock *)((u8 *)block + total);
                    left = blockSize - sizeof(struct HeapBlock);
                    rest->size = (left - size) | HEAP_BLOCK_FREE;
                    rest->prev = block;
                    next = block->next;
                    rest->next = next;
                    dst = block->tag;
                    mem = block + 1;
                    for (k = 0; k < 4; k++)
                        rest->tag[k] = HEAP_FREE_TAG[k];
                    if (next != NULL)
                        next->prev = rest;
                    block->size = needed;
                    block->next = rest;
                }
                else
                {
                    block->size = blockSize;
                    dst = block->tag;
                    mem = block + 1;
                }
                for (k = 0; k < 4; k++)
                    dst[k] = tag[k];
                return mem;
            }
        }
        block = block->next;
    } while (block != NULL);
    return NULL;
}

void heap_delete_array(void *block)
{
    heap_free(block);
}

void heap_delete(void *block)
{
    heap_free(block);
}

/* The game's operator new[] with a heap and a tag; clear: filled with zeros. heap_new is the one for single
   objects. */
void *heap_new_array(u32 size, u32 pool, const u8 *tag, u8 clear)
{
    void *block;

    block = heap_alloc_block(pool, size, tag);
    if (clear != 0)
    {
        CpuFill32(0, block, size);
    }
    return block;
}

void *heap_new(u32 size, u32 pool, const u8 *tag, u8 clear)
{
    void *block;

    block = heap_alloc_block(pool, size, tag);
    if (clear != 0)
    {
        CpuFill32(0, block, size);
    }
    return block;
}

void sound_init(void)
{
    gSys.soundVol = 0xFF00;
    gSys.musicVol[0] = 0xFF00;
    gSys.musicVol[1] = 0xFF00;
    gSys.musicTickLength[0] = 0x4B00;
    gSys.musicTickLength[1] = 0x4B00;
    sound_driver_init();
    sound_players_init((struct SoundInfo *)gSoundInfo);
    gSys.vcountMode = 3;
    set_vcount_mode(0, 0x64);
}

/* Mode 1 turns the VCOUNT interrupt on at a scanline (it flips the sound buffers there), 0 turns it off. */
void set_vcount_mode(u32 mode, u32 line)
{
    u32 dispstat;

    if (mode != gSys.vcountMode || (mode == 1 && gSys.vcountMode == 1 && line != gSys.vcountLine))
    {
        DmaStop(1);
        DmaStop(2);
        if (gSys.vcountMode == 1)
        {
            REG_IME = 0;
            REG_BUF_DISPSTAT &= ~DISPSTAT_VCOUNT_IRQ;
            REG_IE &= ~IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
        }
        gSys.vcountMode = mode;
        if (mode == 1)
        {
            set_irq_callback(IRQ_SLOT_VCOUNT, sound_flip_buffer);
            REG_IME = 0;
            REG_BUF_DISPSTAT &= 0xFF;
            dispstat = (line << 8) | 0x20;
            REG_BUF_DISPSTAT = dispstat | REG_BUF_DISPSTAT;
            REG_IE |= IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = mode;
            gSys.vcountLine = line;
        }
    }
    gSys.soundOn = 1;
}

/* Steps the fades of the volumes and tempos by one frame. Music that has faded out is stopped. */
void sound_step_fades(void)
{
    if (gSys.soundVolRamping)
    {
        gSys.soundVolRamping = fade_step(&gSys.soundVol, &gSys.soundVolCount, gSys.soundVolStep,
                                         gSys.soundVolTarget, gSys.soundVolPeriod);
        queue_player_volume(0, gSys.soundVol >> 8);
    }
    if (gSys.music0VolRamping)
    {
        gSys.music0VolRamping = fade_step(&gSys.musicVol[0], &gSys.musicVolCount[0], gSys.musicVolStep[0],
                                          gSys.musicVolTarget[0], gSys.musicVolPeriod[0]);
        queue_player_volume(1, gSys.musicVol[0] >> 8);
        gSys.musicSavedVol[0] = gSys.musicVol[0];
        if (!gSys.music0VolRamping && gSys.musicSavedVol[0] == 0)
            music_stop(0);
    }
    if (gSys.music1VolRamping)
    {
        gSys.music1VolRamping = fade_step(&gSys.musicVol[1], &gSys.musicVolCount[1], gSys.musicVolStep[1],
                                          gSys.musicVolTarget[1], gSys.musicVolPeriod[1]);
        queue_player_volume(2, gSys.musicVol[1] >> 8);
        gSys.musicSavedVol[1] = gSys.musicVol[1];
        if (!gSys.music1VolRamping && gSys.musicSavedVol[1] == 0)
            music_stop(1);
    }
    if (gSys.music0TickRamping)
    {
        gSys.music0TickRamping =
            fade_step(&gSys.musicTickLength[0], &gSys.musicTickCount[0], gSys.musicTickStep[0],
                      gSys.musicTickTarget[0], gSys.musicTickPeriod[0]);
        queue_player_tick_length(1, gSys.musicTickLength[0] >> 8);
    }
    if (gSys.music1TickRamping)
    {
        gSys.music1TickRamping =
            fade_step(&gSys.musicTickLength[1], &gSys.musicTickCount[1], gSys.musicTickStep[1],
                      gSys.musicTickTarget[1], gSys.musicTickPeriod[1]);
        queue_player_tick_length(2, gSys.musicTickLength[1] >> 8);
    }
}

struct BitB0
{
    u8 b0 : 1;
    u8 rest : 7;
};

/* GbPlayerLink.phase */
enum GbPlayerPhase
{
    GBPLAYER_IDLE,
    GBPLAYER_HANDSHAKE,
    GBPLAYER_PACKET_1, /* the three packets that start the rumble service */
    GBPLAYER_PACKET_2,
    GBPLAYER_PACKET_3, /* repeated: carries the rumble state */
    GBPLAYER_STOPPING,
    GBPLAYER_TIMED_OUT
};

/* GbPlayerLink.rumble */
enum RumbleState
{
    RUMBLE_OFF,
    RUMBLE_BRAKE,
    RUMBLE_ON
};

/* The link to the Game Boy Player, which makes its controller rumble: 32-bit words over the serial
 * port, clocked by the player */
struct GbPlayerLink
{
    u8 on : 1; /* gbplayer_link_open */
    u8 phase : 3; /* enum GbPlayerPhase */
    u8 rumble : 2; /* enum RumbleState */
    u8 port : 2; /* the rumble state's place in the packet, see gbplayer_rumble_bits */
    u32 tx; /* the word being sent */
    u32 rx; /* the word last received */
    u32 rxData; /* data of the first packet, sent back in the second one */
};

/* The handshake with the Game Boy Player */
struct SerialHandshake
{
    u8 side; /* which half of the 32-bit word is ours */
    u16 count; /* matched exchanges so far */
    u16 sendA; /* our half of the next word */
    u16 sendB; /* the other half: ~ what we got */
    u8 filler8[0xA - 0x8];
    u16 reply; /* the player's answer once the count is reached */
};

/* The rumble that is running (rumble_start) */
struct RumbleTimer
{
    u8 phase : 2; /* 0 none, 1 waiting for it to start, 2 rumbling */
    u8 brake : 1; /* ends with RUMBLE_BRAKE */
    u16 length; /* frames it rumbles */
    u16 count; /* frames left in this phase */
};

/* Size of the decompression queue gUnpackQueue (a ring) */
#define UNPACK_QUEUE_SIZE 32

/* A packet of the multiplayer link */
struct LinkPacket
{
    u8 counter;
    u8 missing; /* the GBAs that are connected, but sent nothing (bit per ID) */
    u16 checksum; /* makes the ten halfwords sum to 0xFFF3 */
    u8 data[0x10];
    u8 filler14[4];
};

/* LinkState.phase */
enum LinkPhase
{
    LINK_HANDSHAKE,
    LINK_SETTLING,
    LINK_READY
};

/* The multiplayer link between several GBAs (gMultiLink), set up by multi_link_open. */
struct LinkState
{
    u8 parent; /* SIO_MULTI_SD (8) on the parent GBA, 0 on a child */
    u8 phase; /* enum LinkPhase */
    u8 connected; /* bit per GBA that ever sent a packet */
    u8 received; /* bit per GBA whose packet came this frame */
    u8 packetReady; /* packet is finished */
    u8 filler5;
    u8 sendRequested; /* parent: multi_link_request_send */
    u8 error; /* SIOCNT's error bit when the last transfer started */
    u8 settled; /* frames since the first GBA connected, up to 8 */
    u8 keepSerialOff; /* for one frame; nothing sets it */
    u8 fillerA;
    u8 counter; /* LinkPacket.counter of the next packet */
    u8 fillerC[0x14 - 0xC];
    u32 sendPos; /* halfword of sending that is next */
    u32 recvPos;
    struct LinkPacket *packet; /* being built */
    struct LinkPacket *sending;
    struct LinkPacket *receiving; /* one per GBA, as the next two */
    struct LinkPacket *arrived;
    struct LinkPacket *records; /* being read */
    struct LinkPacket sendBufs[2];
    struct LinkPacket recvBufs[3][4];
    u32 *code; /* heap copy of the serial IRQ handlers irq_handler_2 and irq_handler_3 */
    u32 *code2; /* irq_handler_3's copy inside it: the serial IRQ callback */
};

extern u32 gIwramHeapEnd;
extern const u8 decompress_routine[];
extern const u8 decompress_routine_end[]; /* = decompress_routine_tail, the end of the routine block */
/* decompress function: the RAM copy of decompress_routine, (src, dst) */
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern u8 gUnpackQueueHead; /* unpack queue head: the slot the search for a free one starts at */
extern struct GbPlayerLink gGbPlayerLink;
extern struct SerialHandshake gGbPlayerHandshake;
extern struct RumbleTimer gRumbleTimer;

/* gMultiLinkBuf, the link's transfer buffer (0x54 bytes); multi_link_frame fills in the status bits
   at its start once a frame */
struct LinkBuf
{
    u16 id : 2; /* SIOCNT's multiplayer ID */
    u16 idValid : 1; /* id was read */
    u32 recvd : 4; /* LinkState.received */
    u16 isParent : 1; /* LinkState.parent */
    u32 connected : 4; /* LinkState.connected */
    u8 error : 1; /* LinkState.error */
    u32 badId : 1;
    u16 settled : 1; /* LinkState.settled reached 8 */
    u16 rest : 1;
    u8 send[0x10]; /* copied into each packet */
    u8 recv[4][0x10]; /* the packets received from each GBA (multi_link_receive) */
    u8 filler52[2];
};

extern struct LinkBuf *gMultiLinkBuf;

#define SIO_MULTI_SD 8 /* SioMultiCnt.sd */

/* REG_SIOCNT in multiplayer mode, with REG_SIOMLT_SEND after it */
struct SioMultiCnt
{
    u16 baudRate : 2;
    u16 si : 1; /* 0 on the parent GBA */
    u16 sd : 1; /* 1 once every GBA is ready */
    u16 id : 2; /* this GBA's multiplayer ID */
    u16 error : 1;
    u16 busy : 1; /* SIO_START: a transfer is running */
    u16 unused8 : 4;
    u16 mode : 2;
    u16 irqEnable : 1;
    u16 unused15 : 1;
    u16 send; /* REG_SIOMLT_SEND */
};

/* Plays a song on music player 0 or 1, unless it plays already; song 0 stops the music. volume -1: the volume
   it had before. */
void music_play(u32 slot, u32 song, s32 volume)
{
    if (song == 0)
    {
        music_stop(slot);
    }
    else if ((u8)music_is_playing(slot) == 0 || gSys.musicSong[slot] != song)
    {
        queue_player_start(slot + 1, song);
        if (volume == 0xFFFFFFFF)
        {
            u16 lastVolume = gSys.musicSavedVol[slot];
            if (lastVolume == 0)
                music_set_volume(slot, 0xFF, 0);
            else
                gSys.musicVol[slot] = lastVolume;
        }
        else
        {
            music_set_volume(slot, volume, 0);
        }
        gSys.musicTickLength[slot] = 0x4B00;
    }
    gSys.musicSong[slot] = song;
}

/* Sets the volume of a music player, over a number of frames (0: at once). */
void music_set_volume(u32 slot, u8 level, u8 frames)
{
    if (frames == 0)
    {
        gSys.musicVol[slot] = gSys.musicSavedVol[slot] = level << 8;
        queue_player_volume(slot + 1, level);
    }
    else
    {
        u16 target = level << 8;

        gSys.musicVolTarget[slot] = target;
        gSys.musicVolPeriod[slot] = frames;
        gSys.musicVolCount[slot] = 0;
        gSys.musicVolStep[slot] = (target - gSys.musicVol[slot]) / frames;
        if (slot == 0)
            gSys.music0VolRamping = 1;
        else
            gSys.music1VolRamping = 1;
    }
}

/* Sets the tempo at which a music player's tracks tick once a frame (a larger one makes it slower), over a
   number of frames (0: at once). */
void music_set_tick_length(u32 slot, u8 level, u8 period)
{
    if (period == 0)
    {
        gSys.musicTickLength[slot] = level << 8;
        queue_player_tick_length(slot + 1, level);
    }
    else
    {
        u16 target = level << 8;

        gSys.musicTickTarget[slot] = target;
        gSys.musicTickPeriod[slot] = period;
        gSys.musicTickCount[slot] = 0;
        /* the current word is shifted up once more here, as for player 0's volume */
        gSys.musicTickStep[slot] = (target - (gSys.musicTickLength[slot] << 8)) / period;
        if (slot == 0)
            gSys.music0TickRamping = 1;
        else
            gSys.music1TickRamping = 1;
    }
}

/* Sets the volume of the sound effects, over a number of frames (0: at once). */
void sound_set_volume(u8 level, u8 period)
{
    if (period == 0)
    {
        gSys.soundVol = level << 8;
        queue_player_volume(0, level);
    }
    else
    {
        u16 target = level << 8;
        gSys.soundVolTarget = target;
        gSys.soundVolPeriod = period;
        gSys.soundVolCount = 0;
        gSys.soundVolRamping = 1;
        gSys.soundVolStep = (target - (gSys.soundVol << 8)) / period;
    }
}

u8 sound_is_playing(u32 kind)
{
    u32 trackMask = sound_tracks_of_song(kind);
    return ((-trackMask) | trackMask) >> 31;
}

void sound_stop_all(void)
{
    queue_stop_all();
}

void sound_stop_song(u32 song)
{
    queue_song_stop(song);
}

/* Plays a sound effect. volume -1: at the volume set before. */
void play_sound(u32 id, s32 volume)
{
    queue_song_play(id);
    if (volume == 0xFFFFFFFF && gSys.soundVol != 0)
        return;
    if (gSys.soundVol == 0)
        volume = 0xFF;
    sound_set_volume(volume, 0);
}

u32 music_is_playing(u32 slot)
{
    s32 mask = active_player_mask();
    return (mask >> (slot + 1)) & 1;
}

u32 music_current_song(u32 slot)
{
    return gSys.musicSong[slot];
}

void music_stop(u32 slot)
{
    queue_player_stop(slot + 1);
    gSys.musicVol[slot] = 0;
}

/* Lets a stopped music player go on; volume -1: at the volume it had. */
void music_resume(u32 slot, u32 volume, u8 frames)
{
    queue_player_resume(slot + 1);
    if (volume == 0xFFFFFFFF)
    {
        volume = gSys.musicSavedVol[slot] >> 8;
        if (volume == 0)
            volume = 0xFF;
    }
    music_set_volume(slot, volume, frames);
}

void sound_update(void)
{
    if (gSys.soundOn)
    {
        sound_tick();
        sound_buffer_kick();
    }
}

void sound_flip_buffer(void)
{
    if (gSys.soundOn)
    {
        sound_dma_flip();
    }
}

/* Stops the sample timer and the two sound DMAs, the way the SDK does it: first a short DMA without
   repetition, then off. */
void sound_dma_reset(void)
{
    REG_TM0CNT_H &= 0xFF7F;
    REG_SOUNDCNT_H = 0x88;
    REG_DMA1CNT = (REG_DMA1CNT & 0x41800000) | 0x84400004;
    DMA_WAIT_NOPS();
    REG_DMA1CNT &= ~0x80000000u;
    REG_DMA2CNT = (REG_DMA2CNT & 0x41800000) | 0x84400004;
    DMA_WAIT_NOPS();
    REG_DMA2CNT &= ~0x80000000u;
}

void sound_turn_off(void)
{
    s32 i;

    for (i = 0; i < 2; i++)
        queue_player_stop(i);
    queue_stop_all();
    sound_dma_reset();
    gSys.soundOn = 0;
}

/* 1 / x in 8.8 fixed point */
s16 recip_fixed16(s16 x)
{
    s32 n = 0x10000;
    return n / x;
}

s16 fixed_div_8_8(s16 num, s16 den)
{
    return (num << 8) / den;
}

s16 fixed_mul_8_8(s16 a, s16 b)
{
    s32 product = a * b;
    product /= 256;
    return product;
}

u32 decimal_digits(s32 x)
{
    u32 digits = 0;
    s32 power = 1;
    do
    {
        digits++;
        power = power * 10;
    } while (power <= x);
    return digits;
}

void unpack_reset(void)
{
    u32 *dst;
    const u8 *romWord;
    gUnpackBusy = 0;
    dst = &gIwramHeapEnd;
    romWord = (const u8 *)gRomBootWords + 4;
    *dst = *(const u32 *)romWord;
    gUnpackMode = NULL;
}

/* Decompresses a block: queued for the unpack interrupt, or at once when gUnpackMode is NULL. Returns 1 if the
   job was queued. */
u32 submit_unpack_job(struct UnpackJob *job)
{
    if (gUnpackMode == decompress_routine_tail)
    {
        if (job->state <= UNPACK_PENDING)
        {
            s32 slot = gUnpackQueueHead;
            s32 tries;
            for (tries = 0; tries < UNPACK_QUEUE_SIZE; tries++)
            {
                struct UnpackJob *queued = gUnpackQueue[slot];
                if (queued == NULL)
                    goto found;
                if (queued->dst == job->dst)
                    break; /* already waiting */
                if (gUnpackQueue[slot] == NULL)
                {
                found:
                    gUnpackQueue[slot] = job;
                    job->state = UNPACK_QUEUED;
                    gUnpackQueueCount++;
                    return 1;
                }
                slot++;
                slot %= UNPACK_QUEUE_SIZE;
            }
        }
    }
    else
    {
        gRamDecompressRoutine(job->src, job->dst);
        job->state = UNPACK_DONE;
    }
    return 0;
}

/* The unpacked size at the start of packed data: bits 6-7 of the first byte are the number of bytes that
   follow. */
u32 read_packed_length(const u8 *src)
{
    u32 value = src[0];
    u32 extra = value >> 6;
    s32 shift;
    u32 count;
    value &= 0x3F;
    if (extra != 0)
    {
        shift = 6;
        count = extra;
        do
        {
            extra = *(++src);
            value += extra << shift;
            shift += 8;
        } while ((--count) != 0);
    }
    value += 1;
    return value;
}

/* Copies the decompression routine to RAM and starts the queue. */
void unpack_init(void)
{
    s32 len = (u32)decompress_routine_end;
    u8 *buf;
    len -= (u32)decompress_routine;
    buf = heap_new_array(len, 0, HEAP_TAG_UNPACK, 0);
    gRamDecompressRoutine = (void (*)(const void *, void *))buf;
    if (len < 0)
        len += 3;
    CpuCopy32(decompress_routine, buf, (u32)len);
    gUnpackMode = decompress_routine_tail;
    gUnpackQueueHead = 0;
    gUnpackQueueCount = 0;
}

/* Links a task into the task list behind those of the same priority (lowest first). The task running now
   becomes its parent. */
struct Task *task_insert(struct Task *task, u8 prio, const u8 *tag)
{
    struct Task *node;
    u32 position;
    s32 j;

    task->vtable = &gDefaultTaskDesc;
    position = 0;
    node = gSys.listHead;
    if (node == NULL)
    {
        /* the list is empty */
        gSys.listHead = task;
        task->prev = NULL;
        task->next = NULL;
    }
    else
    {
        while (1)
        {
            if (node->prio > prio)
            {
                if (node->prev == NULL)
                {
                    gSys.listHead = task;
                    task->prev = NULL;
                }
                else
                {
                    node->prev->next = task;
                    task->prev = node->prev;
                }
                task->next = node;
                node->prev = task;
                break;
            }
            if (node->next != NULL)
            {
                node = node->next;
                position++;
                continue;
            }
            /* append at the end */
            node->next = task;
            task->prev = node;
            task->next = NULL;
            position++;
            break;
        }
    }
    task->parent = gSys.current;
    task->depth = position;
    task->state = 0;
    task->prio = prio;
    task->active = 1;
    task->ranThisFrame = 1;
    task->period = 1;
    task->periodCount = 0;
    task->runCount = 0;
    for (j = 0; j < 4; j++)
        task->tag[j] = tag[j];
    gSys.taskCount++;
    return task;
}

/* Runs the active tasks. A task's period makes it run several times a frame or, if negative, only every
   -period frames. */
void run_tasks(void)
{
    struct Task *task;
    const struct TaskDesc *desc;
    u32 done;
    s32 period;
    struct Task *node;

    if (gSys.listHead != NULL)
    {
        do
        {
            done = TRUE;
            for (task = gSys.listHead; task != NULL; task = gSys.iter)
            {
                gSys.iter = task->next;
                gSys.current = task;
                if (task->active)
                {
                    if (!task->ranThisFrame)
                    {
                        period = task->period;
                        if (period & 8)
                        {
                            if (++task->periodCount >= -period)
                            {
                                desc = task->vtable;
                                desc->run((u8 *)task + desc->thisOffset);
                                task->periodCount = 0;
                            }
                            if (gSys.current != NULL)
                            {
                                task->runCount++;
                                task->ranThisFrame = 1;
                            }
                        }
                        else
                        {
                            desc = task->vtable;
                            desc->run((u8 *)task + desc->thisOffset);
                            if (gSys.current != NULL)
                            {
                                task->runCount++;
                                if (++task->periodCount >= task->period)
                                    task->ranThisFrame = 1;
                                else
                                    done = FALSE;
                            }
                        }
                    }
                }
            }
        } while (!done);
    }
    for (node = gSys.listHead; node != NULL; node = node->next)
    {
        node->ranThisFrame = 0;
        if (!(node->period & 8))
            node->periodCount = 0;
    }
}

u8 task_is_linked(struct Task *task)
{
    struct Task *node;
    for (node = gSys.listHead; node != NULL; node = node->next)
    {
        if (node == task)
            return 1;
    }
    return 0;
}

void tasks_resume_all(void)
{
    struct Task *task;
    for (task = gSys.listHead; task != NULL; task = task->next)
    {
        task->active = 1;
        task->ranThisFrame = 1;
    }
}

/* Pauses all tasks but those with the lowest and the highest priority. */
void tasks_pause_all(void)
{
    struct Task *task = gSys.listHead;

    for (; task != NULL; task = task->next)
    {
        if (task->prio != 0 && task->prio != 0xFF)
        {
            task->active = 0;
            task->ranThisFrame = 1;
        }
    }
}

void task_resume(struct Task *task)
{
    task->active = 1;
    task->ranThisFrame = 1;
}

void task_pause(struct Task *task)
{
    task->active = 0;
    task->ranThisFrame = 1;
}

/* Takes a task out of the list; flags bit 0 frees it. */
void task_remove(struct Task *task, u32 flags)
{
    task->vtable = &gDefaultTaskDesc;
    if (task->next != NULL)
        task->next->prev = task->prev;
    if (task->prev == NULL)
        gSys.listHead = task->next;
    else
        task->prev->next = task->next;
    gSys.taskCount--;
    if (gSys.current == task)
        gSys.current = NULL;
    if (gSys.iter == task)
        gSys.iter = task->next;
    if ((flags & 1) != 0)
        heap_delete(task);
}

extern u8 irq_handler_2[];
extern u8 irq_handler_2_end[]; /* = irq_handler_3: the end of the first handler's code */
extern u8 irq_handler_3[];
extern u8 gIrqHandler3End[]; /* the end of irq_handler_3's code */

void multi_link_open(void)
{
    u32 zero;
    u32 size1;
    u32 size2;
    u32 **code;

    IRQ_OFF(IRQ_TIMER3);
    IRQ_OFF(IRQ_SERIAL);
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE | SIO_115200_BPS;
    gMultiLink = heap_new(sizeof(struct LinkState), 0, HEAP_TAG_MULTI_LINK, 0);
    CpuFillFrom(zero, 0, gMultiLink, 0x188);
    gMultiLinkBuf = heap_new(sizeof(struct LinkBuf), 0, HEAP_TAG_MULTI_LINK_BUF, 0);
    CpuFillFrom(zero, 0, gMultiLinkBuf, 0x54);
    code = &gMultiLink->code;
    size1 = (u32)irq_handler_2_end - (u32)irq_handler_2;
    size2 = (u32)gIrqHandler3End - (u32)irq_handler_3;
    *code = heap_new_array((size1 + size2) / 4 * 4, 0, HEAP_TAG_MULTI_LINK_CODE, 0);
    gMultiLink->code2 = gMultiLink->code + size1 / 4;
    CpuCopy32(irq_handler_2, gMultiLink->code, size1);
    CpuCopy32(irq_handler_3, gMultiLink->code2, size2);
    gMultiLink->sendPos = 0x17;
    gMultiLink->recvPos = 0x17;
    gMultiLink->packet = &gMultiLink->sendBufs[0];
    gMultiLink->sending = &gMultiLink->sendBufs[1];
    gMultiLink->receiving = gMultiLink->recvBufs[0];
    gMultiLink->arrived = gMultiLink->recvBufs[1];
    gMultiLink->records = gMultiLink->recvBufs[2];
    set_irq_callback(IRQ_SLOT_SERIAL, gMultiLink->code2);
    IRQ_ON(IRQ_SERIAL);
}

void multi_link_close(void)
{
    IRQ_OFF(IRQ_TIMER3);
    IRQ_OFF(IRQ_SERIAL);
    REG_IME = 0;
    REG_SIOCNT = SIO_MULTI_MODE | SIO_115200_BPS;
    REG_TM3CNT = 0xABFB; /* timer off (control 0), reload 0xABFB */
    REG_IME = 1;
    heap_free(gMultiLinkBuf);
    heap_free(gMultiLink->code);
    heap_free(gMultiLink);
    REG_IME = 0;
    gMultiLink = NULL;
    gMultiLinkBuf = NULL;
    gSys.waitIntr = 0;
    REG_IME = 1;
}

/* Runs the link once a frame: the handshake, a short wait until it has settled, then the packets. The parent
   clocks the transfers with timer 3; a child waits for the serial interrupt instead of VBlank. */
void multi_link_frame(void)
{
    struct SioMultiCnt sio;

    if (gMultiLink == NULL)
        return;
    sio = *(struct SioMultiCnt *)REG_ADDR_SIOCNT;
    switch (gMultiLink->phase)
    {
    case LINK_HANDSHAKE:
        if (gMultiLink->recvPos == 0x17)
        {
            if (!sio.sd || sio.busy)
                break;
            if (!sio.si)
            {
                IRQ_OFF(IRQ_SERIAL);
                set_irq_callback(IRQ_SLOT_TIMER3, gMultiLink->code2);
                REG_TM3CNT = 0xABFB;
                IRQ_ON(IRQ_TIMER3);
                gMultiLink->parent = SIO_MULTI_SD;
            }
        }
        gMultiLink->phase = LINK_SETTLING;
    case LINK_SETTLING:
        if (gMultiLink->connected != 0)
        {
            if (gMultiLink->settled < 8)
                gMultiLink->settled++;
            else
                gMultiLink->phase = LINK_READY;
        }
    case LINK_READY:
        multi_link_receive(gMultiLinkBuf->recv[0]);
        break;
    }
    gMultiLink->counter++;
    gMultiLinkBuf->recvd = gMultiLink->received;
    gMultiLinkBuf->isParent = gMultiLink->parent == SIO_MULTI_SD;
    gMultiLinkBuf->connected = gMultiLink->connected;
    gMultiLinkBuf->error = gMultiLink->error != 0;
    gMultiLinkBuf->badId = sio.id > 3;
    gMultiLinkBuf->settled = gMultiLink->settled >> 3;
    if ((((u8)gMultiLinkBuf->connected ^ 1) & 1) || gMultiLinkBuf->isParent)
        gSys.waitIntr = 0;
    else
        gSys.waitIntr = 1;
    if (!gMultiLinkBuf->idValid && ((u8)gMultiLinkBuf->connected & 1))
    {
        gMultiLinkBuf->id = ((*(vu32 *)REG_ADDR_SIOCNT) << 26) >> 30;
        gMultiLinkBuf->idValid = 1;
    }
}

/* Builds the next packet from the transfer buffer and marks it finished. */
void multi_link_build_packet(void)
{
    u16 *words;
    u32 sum;
    s32 i;

    gMultiLink->packet->counter = gMultiLink->counter;
    gMultiLink->packet->missing = gMultiLink->connected ^ gMultiLink->received;
    gMultiLink->packet->checksum = 0;
    CpuCopy32(gMultiLinkBuf->send, gMultiLink->packet->data, 0x10);
    words = (u16 *)gMultiLink->packet;
    sum = 0;
    for (i = 0; i < 10; i++)
        sum += words[i];
    words[1] = ~sum - 12;
    gMultiLink->packetReady = 1;
}

/* Copies the packets that arrived (one per GBA, the ten halfwords of a good one add up to -13) to dst and
   returns a bit per GBA. */
u8 multi_link_receive(u8 *base)
{
    s32 recIdx;
    s32 word;
    u16 *rec;
    u32 sum;
    u8 ready;

    ready = ((u8 (*)(void))gMultiLink->code)();
    gMultiLink->received = 0;
    if (ready)
    {
        for (recIdx = 0; recIdx < 4; recIdx++)
        {
            rec = (u16 *)(gMultiLink->records + recIdx);
            sum = 0;
            for (word = 0; word < 10; word++)
                sum += rec[word];
            if ((s16)sum == -13)
            {
                CpuCopy32(rec + 2, base + recIdx * 16, 0x10);
                gMultiLink->received |= 1 << recIdx;
            }
            CpuFill32(0, rec + 2, 0x10);
        }
    }
    gMultiLink->connected |= gMultiLink->received;
    return gMultiLink->received;
}

/* The parent starts the transfer of a packet: sync word first, timer 3 sends the rest. A child without a serial
   interrupt since the last frame lets the frame go on. */
void multi_link_vblank(void)
{
    if (gMultiLink != NULL)
    {
        if (gMultiLink->parent != 0)
        {
            if (gMultiLink->phase != 0 && gMultiLink->sendRequested != 0)
            {
                struct LinkPacket *recv;
                struct LinkPacket *packet;
                vu16 *sio;
                u32 sync;
                gMultiLink->recvPos = 0xFFFFFFFE;
                recv = gMultiLink->arrived;
                gMultiLink->arrived = gMultiLink->receiving;
                gMultiLink->receiving = recv;
                if (gMultiLink->packetReady != 0)
                {
                    packet = gMultiLink->sending;
                    gMultiLink->sending = gMultiLink->packet;
                    gMultiLink->packet = packet;
                    gMultiLink->packetReady = 0;
                    gMultiLink->sendPos = 0;
                }
                gMultiLink->error = ((*(vu32 *)REG_ADDR_SIOCNT) << 25) >> 31; /* SIOCNT bit 6: error */
                sio = (vu16 *)REG_ADDR_SIOCNT;
                sync = 0xFEFE;
                sio[1] = sync; /* REG_SIOMLT_SEND */
                sio[0] = sio[0] | SIO_START;
                REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE;
            }
        }
        else
        {
            if (gMultiLink->keepSerialOff == 0)
            {
                REG_IME = 0;
                *(vu16 *)&INTR_CHECK = *(vu16 *)&INTR_CHECK | IRQ_SERIAL;
                REG_IME = 1;
            }
            gMultiLink->keepSerialOff = 0;
        }
    }
}

void multi_link_request_send(void)
{
    if (gMultiLink->parent)
    {
        gMultiLink->sendRequested = 1;
    }
}

extern const u8 gGbPlayerLogoTaskDesc[];
extern const u8 gGbPlayerLogoPalette[];
extern const u8 gGbPlayerLogoTiles[];
extern const u8 gGbPlayerLogoTilemap[];

enum
{
    GBP_LOGO_FADE_IN, /* from white */
    GBP_LOGO_HOLD,
    GBP_LOGO_FADE_OUT,
};

struct GbPlayerLogoTask *gbplayer_logo_create(struct GbPlayerLogoTask *obj, u8 kind, const u8 *tag,
                                              void (*onDone)(void))
{
    u32 mask;
    u32 flags;
    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gGbPlayerLogoTaskDesc;
    gSys.resetCombo = 0;
    obj->timer = 0x10;
    obj->onDone = onDone;
    obj->keys = 0;
    obj->prevKeys = 0;
    obj->dpadPressTime = 0;
    obj->prevDpadPressTime = 0;
    CpuFastCopy(gGbPlayerLogoPalette, BG_PALETTE(0), 0x200);
    dma_copy_or_queue(gGbPlayerLogoTiles, (void *)0x06008000, 0x4000, 0x20, 0);
    dma_copy_or_queue(gGbPlayerLogoTilemap, (void *)0x06000000, 0x500, 0x20, 0);
    flags = gSys.palMask;
    gSys.palMask = flags | (mask = 0xFFFF);
    gSys.bgPalDirty = mask | gSys.bgPalDirty;
    frame_update();
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 0x10;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_256COLOR | BGCNT_SCREENBASE(0);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON;
    return obj;
}

/* Fades the logo in and out. A Game Boy Player answers it by pressing all four directions at once, which a
   real d-pad can't do; twice within three frames is the sign. */
void gbplayer_logo_update(struct GbPlayerLogoTask *task)
{
    u32 lastPress;
    u32 now;

    switch (task->task.state)
    {
    case GBP_LOGO_FADE_IN:
    {
        s32 t;

        task->timer--;
        REG_BUF_BLDY = task->timer;
        t = task->timer;
        if (t == 0)
        {
            task->timer = 50;
            task->task.state++;
        }
        break;
    }
    case GBP_LOGO_HOLD:
        task->timer--;
        if (task->timer == 0)
        {
            task->timer = 16;
            task->task.state++;
        }
        break;
    case GBP_LOGO_FADE_OUT:
    {
        s32 t;

        task->timer--;
        REG_BUF_BLDY = 16 - task->timer;
        t = task->timer;
        if (t == 0)
        {
            if (task != NULL)
            {
                task->task.vtable = gGbPlayerLogoTaskDesc;
                gSys.resetCombo = 1;
                REG_BUF_DISPCNT = 0;
                REG_BUF_BLDCNT = 0;
                task_remove(&task->task, 3);
            }
            if (task->onDone != NULL)
                task->onDone();
            return;
        }
        break;
    }
    }

    task->prevKeys = task->keys;
    task->keys = ~REG_KEYINPUT & DPAD_ANY;
    if ((task->keys & (task->keys ^ task->prevKeys) & DPAD_ANY) == DPAD_ANY)
    {
        lastPress = task->dpadPressTime;
        task->prevDpadPressTime = lastPress;
        now = task->task.runCount;
        task->dpadPressTime = now;
        if (lastPress != 0 && now - lastPress <= 3)
        {
            gSys.gbPlayer = 1;
            gGbPlayerLink.phase = GBPLAYER_IDLE;
        }
    }
}

/* Starts the link to the Game Boy Player: 32-bit transfers with its clock, timer 3 as timeout. */
void gbplayer_link_open(void)
{
    if (gSys.gbPlayer == 1)
    {
        rumble_reset();
        gGbPlayerLink.rumble = RUMBLE_OFF;
        gGbPlayerLink.port = 0;
        gGbPlayerLink.on = 1;
        // both IRQs off and acknowledged while the link is set up
        IRQ_OFF(IRQ_TIMER3);
        IRQ_OFF(IRQ_SERIAL);
        REG_RCNT = 0;
        REG_SIOCNT = SIO_32BIT_MODE | SIO_SO_HIGH;
        REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE;
        set_irq_callback(IRQ_SLOT_SERIAL, gbplayer_serial_irq);
        set_irq_callback(IRQ_SLOT_TIMER3, gbplayer_timeout_irq);
        IRQ_ON(IRQ_SERIAL);
        IRQ_ON(IRQ_TIMER3);
        // external shift clock
        ((struct BitB0 *)REG_ADDR_SIOCNT)->b0 = 0;
        gGbPlayerLink.phase = GBPLAYER_HANDSHAKE;
        CpuFill32(0, &gGbPlayerHandshake, 0xC); // fill 3 words with 0
        REG_IME = 0;
        REG_SIOCNT = REG_SIOCNT | SIO_START;
        REG_IME = 1;
        REG_TM3CNT_L = 0x8000;
        REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE | TIMER_64CLK;
    }
}

void gbplayer_link_close(void)
{
    if (gSys.gbPlayer == 1)
    {
        gGbPlayerLink.on = 0;
        gGbPlayerLink.phase = GBPLAYER_IDLE;
        gGbPlayerLink.rumble = RUMBLE_OFF;
        IRQ_OFF(IRQ_TIMER3);
        IRQ_OFF(IRQ_SERIAL);
        REG_IME = 0;
        REG_SIOCNT = SIO_MULTI_MODE;
        REG_TM3CNT = 0x8000; /* TM3CNT_L (reload) = 0x8000, TM3CNT_H = 0: timer off */
        REG_IME = 1;
    }
}

/* The serial interrupt: checks the word that came and prepares the next one. In the handshake both sides send
   the halves of "NINTENDO" and the inverse of what they got; then come three kinds of packets. */
void gbplayer_serial_irq(void)
{
    u32 mine;
    u32 other;
    u32 last;
    u32 zero;
    u16 send;

    gGbPlayerLink.rx = REG_SIODATA32;
    REG_TM3CNT_H = 0;
    REG_TM3CNT_L = 0x8000;
    switch (gGbPlayerLink.phase)
    {
    case GBPLAYER_HANDSHAKE:
        other = REG_SIODATA32;
        do
        {
            mine = (other << (gGbPlayerHandshake.side * 16)) >> 16;
        } while (0);
        other = (other << ((1 - gGbPlayerHandshake.side) * 16)) >> 16;
        if (gGbPlayerHandshake.reply == 0)
        {
            last = gGbPlayerHandshake.sendB;
            if (mine == (u16)last)
            {
                if (gGbPlayerHandshake.count <= 3)
                {
                    if (mine == (u16)~gGbPlayerHandshake.sendA && other == (u16)~last)
                        gGbPlayerHandshake.count++;
                }
                else
                {
                    gGbPlayerHandshake.reply = other;
                    if (other == 0x8002)
                    {
                        gGbPlayerLink.phase = GBPLAYER_PACKET_1;
                        gGbPlayerLink.tx = gbplayer_make_packet(gGbPlayerLink.phase);
                        REG_SIODATA32 = gGbPlayerLink.tx;
                        gGbPlayerHandshake.count = 0;
                        break;
                    }
                    gGbPlayerHandshake.reply = 0;
                    gGbPlayerHandshake.count = 0;
                }
            }
            else
            {
                gGbPlayerHandshake.count = 0;
            }
        }
        if (gGbPlayerHandshake.count <= 3)
            send = gHandshakeWords[gGbPlayerHandshake.count];
        else
            send = 0x8000;
        gGbPlayerHandshake.sendA = send;
        gGbPlayerHandshake.sendB = ~other;
        REG_SIODATA32 = (gGbPlayerHandshake.sendA << ((1 - gGbPlayerHandshake.side) * 16)) +
                        (gGbPlayerHandshake.sendB << (gGbPlayerHandshake.side * 16));
        break;
    case GBPLAYER_PACKET_1:
        if (gbplayer_check_packet(gGbPlayerLink.phase))
        {
            gGbPlayerHandshake.count = 0;
            CpuFillFrom(zero, 0, &gGbPlayerHandshake, 0xC);
            gGbPlayerLink.phase = GBPLAYER_HANDSHAKE;
        }
        else
        {
            gGbPlayerLink.phase = GBPLAYER_PACKET_2;
        }
        if (!gGbPlayerLink.on)
            gGbPlayerLink.phase = GBPLAYER_STOPPING;
        gGbPlayerLink.tx = gbplayer_make_packet(gGbPlayerLink.phase);
        REG_SIODATA32 = gGbPlayerLink.tx;
        break;
    case GBPLAYER_PACKET_2:
        if (gbplayer_check_packet(gGbPlayerLink.phase))
        {
            gGbPlayerHandshake.count = 0;
            CpuFillFrom(zero, 0, &gGbPlayerHandshake, 0xC);
            gGbPlayerLink.phase = GBPLAYER_HANDSHAKE;
        }
        else
        {
            gGbPlayerLink.phase = GBPLAYER_PACKET_3;
        }
        if (!gGbPlayerLink.on)
            gGbPlayerLink.phase = GBPLAYER_STOPPING;
        gGbPlayerLink.tx = gbplayer_make_packet(gGbPlayerLink.phase);
        REG_SIODATA32 = gGbPlayerLink.tx;
        break;
    case GBPLAYER_PACKET_3:
        if (gbplayer_check_packet(gGbPlayerLink.phase))
        {
            gGbPlayerHandshake.count = 0;
            CpuFillFrom(zero, 0, &gGbPlayerHandshake, 0xC);
            gGbPlayerLink.phase = GBPLAYER_HANDSHAKE;
        }
        if (!gGbPlayerLink.on)
            gGbPlayerLink.phase = GBPLAYER_STOPPING;
        gGbPlayerLink.tx = gbplayer_make_packet(gGbPlayerLink.phase);
        REG_SIODATA32 = gGbPlayerLink.tx;
        break;
    case GBPLAYER_STOPPING:
    case GBPLAYER_TIMED_OUT:
    default:
        REG_IME = 0;
        REG_IE &= ~IRQ_SERIAL;
        REG_IME = 1;
        return;
    }
    REG_SIOCNT |= SIO_START;
    REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE | TIMER_64CLK;
}

/* Returns 1 if the packet that came is not the answer the phase expects. */
u32 gbplayer_check_packet(u8 phase)
{
    u32 rxType = gGbPlayerLink.rx >> 28;

    if (gbplayer_checksum_wrong() != 0)
        return 1;

    switch (phase)
    {
    case GBPLAYER_PACKET_1:
        gGbPlayerLink.rxData = ((gGbPlayerLink.rx & 0xFFFFFFF) >> 4) & 1;
        if (rxType != 1)
            return 1;
        break;
    case GBPLAYER_PACKET_2:
        if (rxType != 2 || gGbPlayerLink.rxData != ((gGbPlayerLink.rx & 0xFFFFFFF) >> 4))
            return 1;
        break;
    case GBPLAYER_PACKET_3:
        if (rxType != 3)
            return 1;
        break;
    default:
        return 1;
    }
    return 0;
}

/* Puts the checksum into the low four bits of a packet: the XOR of its other seven nibbles. */
static inline u32 packet_with_checksum(u32 word)
{
    u32 acc = (word & 0xF0000000) >> 28;
    u8 i;

    for (i = 6; i != 0; i--)
        acc ^= (word >> (i << 2)) & 0xF;
    return (acc & 0xF) | word;
}

/* The packet for a phase: its type in the top nibble, 24 bits of data and the checksum. */
u32 gbplayer_make_packet(u8 phase)
{
    u32 packet;

    switch (phase)
    {
    case GBPLAYER_PACKET_1:
        packet = packet_with_checksum(0x10000010);
        break;
    case GBPLAYER_PACKET_2:
        packet = packet_with_checksum(((gGbPlayerLink.rxData & 0xFFFFFF) << 4) | 0x20000000);
        break;
    case GBPLAYER_PACKET_3:
        if (gGbPlayerLink.rumble == RUMBLE_OFF)
            packet = packet_with_checksum(((gbplayer_rumble_bits(RUMBLE_OFF) & 0xFFFFFF) << 4) | 0x40000000);
        if (gGbPlayerLink.rumble == RUMBLE_BRAKE)
            packet =
                packet_with_checksum(((gbplayer_rumble_bits(RUMBLE_BRAKE) & 0xFFFFFF) << 4) | 0x40000000);
        if (gGbPlayerLink.rumble == RUMBLE_ON)
            packet = packet_with_checksum(((gbplayer_rumble_bits(RUMBLE_ON) & 0xFFFFFF) << 4) | 0x40000000);
        break;
    case GBPLAYER_STOPPING:
    case GBPLAYER_TIMED_OUT:
        packet = packet_with_checksum(0x10000010);
        break;
    }
    return packet;
}

/* Makes the controller of a Game Boy Player rumble for a number of frames, after a delay, if the option Rumble is
   on. brake: stop the motor at the end instead of letting it run down (not with delay 0). */
void rumble_start(u16 delay, u16 frames, u32 brake)
{
    u32 value = frames;

    if (gSys.gbPlayer == 1)
    {
        if (delay != 0)
        {
            gRumbleTimer.phase = 1;
            gRumbleTimer.brake = brake & 1;
            gRumbleTimer.length = value;
            gRumbleTimer.count = delay;
        }
        else
        {
            if (gSys.rumble != 0)
            {
                gGbPlayerLink.rumble = RUMBLE_ON;
            }
            gRumbleTimer.phase = 2;
            gRumbleTimer.count = value;
        }
    }
}

void rumble_tick(void)
{
    if (gSys.gbPlayer == 1)
    {
        u32 bits; /* phase and brake */
        struct RumbleTimer *timer = &gRumbleTimer;

        bits = *(u8 *)timer;
        switch (timer->phase)
        {
        case 1:
            if (--timer->count == 0)
            {
                if (gSys.rumble)
                    gGbPlayerLink.rumble = RUMBLE_ON;
                timer->phase = 2;
                timer->count = timer->length;
            }
            break;
        case 2:
            if (timer->count != 0)
            {
                if (--timer->count == 0)
                {
                    u32 cleared;

                    if ((4 & bits) == 0)
                        gGbPlayerLink.rumble = RUMBLE_OFF;
                    else
                        gGbPlayerLink.rumble = RUMBLE_BRAKE;
                    cleared = ~3;
                    cleared &= bits;
                    *(u8 *)timer = cleared;
                }
            }
            break;
        }
    }
}

/* Stops the rumble at once. */
void rumble_brake(void)
{
    if (gSys.gbPlayer == 1)
    {
        gGbPlayerLink.rumble = RUMBLE_BRAKE;
        gRumbleTimer.phase = 0;
    }
}

/* Ends the rumble, letting the motor run down. */
void rumble_stop(void)
{
    if (gSys.gbPlayer == 1)
    {
        gGbPlayerLink.rumble = RUMBLE_OFF;
        gRumbleTimer.phase = 0;
    }
}

/* Starts a rumble without an end (if the option Rumble is on). */
void rumble_start_endless(void)
{
    if (gSys.gbPlayer == 1)
    {
        if (gSys.rumble != 0)
        {
            gGbPlayerLink.rumble = RUMBLE_ON;
        }

        gRumbleTimer.count = 0;
        gRumbleTimer.phase = 2;
    }
}

/* Forgets the running rumble. */
void rumble_reset(void)
{
    CpuFill32(0, &gRumbleTimer, 8);
}

/* The timer 3 interrupt: the player has not answered in time. */
void gbplayer_timeout_irq(void)
{
    REG_IME = 0;
    REG_IE &= ~IRQ_TIMER3;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT &= ~SIO_START;
    REG_IME = 1;
    REG_TM3CNT_H = 0;
    REG_TM3CNT_L = 0x8000;
    gGbPlayerLink.phase = GBPLAYER_TIMED_OUT;
}

/* The rumble state at the place of the player's port in a packet */
u32 gbplayer_rumble_bits(u32 state)
{
    u32 result;

    switch (gGbPlayerLink.port)
    {
    case 0:
        result = state;
        break;
    case 1:
        result = state << 2;
        break;
    case 2:
        result = state << 4;
        break;
    case 3:
        result = state << 6;
        break;
    }
    return result;
}

/* The low nibble of a word must be the XOR of the seven others. */
u8 gbplayer_checksum_wrong(void)
{
    u32 word = gGbPlayerLink.rx;
    u32 payload = word >> 4;
    u32 check = word & 0xF;
    u32 sum = (payload & 0xF000000) >> 24;
    u8 i;

    for (i = 6; i != 0; i--)
        sum ^= (payload >> ((i - 1) * 4)) & 0xF;
    return sum != check;
}

void gbplayer_logo_destroy(struct Task *task, u32 kind)
{
    task->vtable = gGbPlayerLogoTaskDesc;
    gSys.resetCombo = 1;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    task_remove(task, kind);
}
