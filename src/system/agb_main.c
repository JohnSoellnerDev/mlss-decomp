/* Boot entry agb_main, the frame and VBlank loop, DMA, keys, heap, sound defaults, task list
 * and serial link setup. */

#include "global.h"
#include "struct/dma_regs.h"
#include "struct/sys.h"
#include "struct/reset_info.h"
#include "struct/task_data.h"
#include "struct/task.h"
#include "struct/gfx_obj.h"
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
#include "globals.h"
#include "struct/anim_task.h"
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
extern const u8 gHeapTagBootGfx[];
extern const u8 gHeapTagBootFree[];
extern u8 iwram_math_start[];
extern const u32 gRomBootWords[];
extern u8 gIrqHandlerCode[];
extern u8 irq_handler[];

/* One step of a volume ramp: TRUE while it is still running. */
static inline u8 ramp_step(u16 *value, u8 *count, s16 speed, u16 target, u8 period)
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
    u32 unk0;          /* source, or the fill value */
    u32 dst;
    u32 len : 19;      /* bytes */
    u8 queued : 1;     /* a fill (unk0 is the value), not a copy */
    u8 is32 : 1;       /* unit 0x20: 32-bit transfer */
    u8 flag21 : 1;     /* kept in the queue after it ran */
    u32 unk8_22 : 10;
    u32 unkC;          /* DMA3 control word */
};

/* Key state of one input slot (an array of them at gSys.keys), updated by update_key_state.
 * Key bits are the GBA's 10 KEYINPUT bits. */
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

/* A+B+Select+Start resets the game; L+R+Select puts it to sleep. */
#define SOFT_RESET_KEYS (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON)
#define SLEEP_KEYS (L_BUTTON | R_BUTTON | SELECT_BUTTON)

/* agb_main stores Sys.gbPlayer through a word-sized bitfield (struct Sys has it in a byte) */
struct SysInitFlags
{
    u8 filler0[0x888];
    u32 unk888_0 : 1;
    u32 gbPlayer : 2;
};

#define SYS_INIT ((struct SysInitFlags *)&gSys)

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
    tmp = 0;
    cpu_set(&tmp, (void *)0x03000000,
            0x05000000 | ((((*((const u32 *)(((u32)gRomBootWords) + 4))) - 0x03000200) / 4) & 0x1FFFFF));
    tmp = 0;
    cpu_set(&tmp, (void *)0x02000000, 0x0500FFFE);
    SYS_INIT->gbPlayer = gResetInfo.gbPlayer;
    gSys.maySleep = 0;
    REG_IME = 0;
    REG_IE = IRQ_GAMEPAK;
    REG_IME = 1;
    REG_DISPCNT = DISPCNT_FORCED_BLANK;
    REG_BUF_DISPCNT = DISPCNT_FORCED_BLANK;
    tmp = (u32)irq_nop;
    cpu_set(&tmp, gIrqHandlerTable, 0x0500000E);
    cpu_set(irq_handler, gIrqHandlerCode, 0x180);
    gIrqHandlerTable[2] = (u32)vblank_irq_callback;
    gSys.irqCallback = irq_nop;
    *((u32 *)0x03007FFC) = (u32)gIrqHandlerCode;
    init_heaps();
    p = heap_alloc(0x800, 1, gHeapTags + 8, 0);
    gSys.dmaQueue = p;
    tmp = 0;
    cpu_set(&tmp, p, 0x05000200);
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
        /* iwram_math_start: second name of iwram_sqrt, the start of the math block */
        gSys.mathRoutines = heap_alloc(((u32)gSineTable) - ((u32)iwram_math_start), 0, gHeapTags + 0x10, 0);
    }
    math_routines_init(gSys.mathRoutines);
    if (gSys.memRoutines == NULL)
    {
        gSys.memRoutines = heap_alloc(((u32)iwram_sqrt) - ((u32)iwram_fill), 0, gHeapTags + 0x18, 0);
    }
    mem_routines_init(gSys.memRoutines);
    if (gSys.mt == NULL)
    {
        gSys.mt = heap_alloc(0x9C8, 1, gHeapTags + 0x20, 0);
    }
    mt19937_seed(gSys.mt, 0x49895963);
    valid = save_data_verify();
    gSys.saveValid = valid;
    gResetInfo.recordSaved = 0;
    if (gSys.saveValid && (gResetInfo.bootMode == BOOT_RESTARTED))
    {
        gResetInfo.recordSaved = check_warm_reset_counter();
    }
    init_sys_defaults();
    reset_state_0c28();
    load_rom_table();
    REG_IME = 0;
    gDispStatShadow |= 8;
    REG_IE |= IRQ_VBLANK;
    REG_IF |= 1;
    REG_IME = 1;
    *((vu16 *)gBgPaletteShadow) = 0x7FFF;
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
            textbox_create(heap_alloc2(0x40, 0, gHeapTagBootTextbox, 0), 8, gHeapTagBootScene);
        }
        else
        {
            scene_start_task(heap_alloc2(0xE4, 0, gHeapTagBootScene, 0), 8, (u8 *)gHeapTagBootScene, 2);
        }
    }
    else
    {
        obj_init_gfx(heap_alloc2(0x30, 0, gHeapTagBootGfx, 0), 1, (u8 *)gHeapTagBootGfx,
                     start_scene_or_textbox);
    }
    for (;;)
    {
        run_tasks();
        __irq_registry_hook_from_thumb();
        frame_update();
    }
}

extern u8 gUnpackStatusFlag;
struct LinkState;
extern struct LinkState *gSerialLinkState;

/* End-of-frame work: handles the soft reset and sleep key combos, waits for vblank, counts frames,
   reads the keys every keyPeriod frames, flips the double-buffered OAM shadow (clearing the new
   one) and polls the keys while no serial link (gSerialLinkState) is open. */
void frame_update(void)
{
    u32 keys;
    struct OamSlot *dst;
    struct OamSlot *src;
    u32 i;

    serial_timer_tick();
    update_meter_ramps();
    if (gSys.resetCombo && (gSys.keys[0].held & SOFT_RESET_KEYS) == SOFT_RESET_KEYS &&
        (gSys.keys[0].pressed & SOFT_RESET_KEYS) != 0)
        dma_stop_and_reset();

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
        if (gUnpackStatusFlag == 0)
            vblank_intr_wait();
    }
    else
    {
        intr_wait(1, 0x80);
    }

    gSys.vblankCount = 0;
    serial_frame();
    gSys.frameCount1C++;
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
        src = gSys.oam[gSys.oamBank ^ gSys.oamSwap];
        for (i = 0x80; i != 0; i--, dst++, src++)
        {
            dst->attr01 = 0x200;
            dst->attr2 = 0;
            dst->attr3 = src->attr3;
        }
    }
    if (gSerialLinkState == NULL && gSys.noPoll == 0)
        poll_keys();
}

/* The VBlank interrupt handler: updates the serial link, writes the I/O register shadows, copies
 * the OAM buffer being shown to OAM by DMA3 or by the CPU,
 * flushes changed palette blocks and the DMA queue, runs the scene's irqCallback, counts the frame
 * and sets the BIOS's VBlank flag so VBlankIntrWait returns. */
void vblank_irq_callback(void)
{
    serial_link_update();
    if (gSys.vcountMode == 0)
        flag_88c_handler_b();
    copy_shadow_to_io();
    if (!gSys.cpuCopy)
    {
        struct DmaRegs *dma3 = DMA3_REGS;
        dma3->src = (u32)gSys.oam[gSys.oamBank ^ gSys.oamSwap];
        dma3->dst = OAM;
        dma3->ctl = 0x84000100; /* enable, 32-bit, 0x100 words */
        dma3->ctl;
    }
    else
    {
        MEM_COPY((u8 *)gSys.oam[gSys.oamBank ^ gSys.oamSwap], (u8 *)OAM, 0x400);
    }
    flush_palette_blocks();
    dma_queue_drain();
    gSys.irqCallback();
    flag_88c_handler_a();
    gSys.vblankCount++;
    gSys.frameCount++;
    REG_IME = 0;
    INTR_CHECK |= IRQ_VBLANK;
    REG_IME = 1;
}

/* Copies every 16-colour palette marked dirty (and allowed by palMask) from the palette shadow
 * gBgPaletteShadow to palette RAM, by DMA3 or (cpuCopy) with CpuFastSet, then clears the
 * dirty masks. Bits 0-15 are the BG palettes, bits 16-31 the OBJ palettes. */
void flush_palette_blocks(void)
{
    struct DmaRegs *dma3;
    u32 dirty;
    u8 *src;
    u8 *dst;

    if (gSys.palMask == 0)
        return;
    dirty = (gSys.objPalDirty << 16) | gSys.bgPalDirty;
    dirty &= gSys.palMask;
    if (gSys.cpuCopy == 0)
    {
        src = gBgPaletteShadow;
        dst = (u8 *)PLTT;
        if (dirty != 0)
        {
            do
            {
                if ((dirty & 1) != 0)
                {
                    dma3 = DMA3_REGS;
                    dma3->src = (u32)src;
                    dma3->dst = (u32)dst;
                    dma3->ctl = 0x84000008; /* enable, 32-bit, 8 words: one palette */
                    dma3->ctl;
                }
                src += 0x20;
                dst += 0x20;
                dirty >>= 1;
            } while (dirty != 0);
        }
    }
    else
    {
        src = gBgPaletteShadow;
        dst = (u8 *)PLTT;
        if (dirty != 0)
        {
            do
            {
                if ((dirty & 1) != 0)
                    cpu_fast_set(src, dst, 8);
                src += 0x20;
                dst += 0x20;
                dirty >>= 1;
            } while (dirty != 0);
        }
    }
    gSys.bgPalDirty = 0;
    gSys.objPalDirty = 0;
}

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
                struct DmaRegs *dma3;

                dma3 = DMA3_REGS;
                dma3->src = (u32)src;
                dma3->dst = (u32)dst;
                dma3->ctl = (len >> 2) | 0x84000000;
                dma3->ctl;
            }
        }
        else if (gSys.cpuCopy)
        {
            cpu_set(src, dst, (len / 2) & 0x1FFFFF);
        }
        else
        {
            struct DmaRegs *dma3;

            dma3 = DMA3_REGS;
            dma3->src = (u32)src;
            dma3->dst = (u32)dst;
            dma3->ctl = (len >> 1) | 0x80000000;
            dma3->ctl;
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
            e->unk0 = (u32)src;
            e->dst = (u32)dst;
            e->len = len;
            e->queued = 0;
            is32 = unit == 0x20;
            e->is32 = is32;
            e->flag21 = flags;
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
            e->unkC = ctl;
            REG_IME = 1;
            return 1;
        }
        REG_IME = 1;
        return 0;
    }
    return 1;
}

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
            cpu_set((void *)&fill, dst, 0x01000000 | ((len / 2) & 0x1FFFFF));
        }
        else
        {
            struct DmaRegs *dma3;

            fill = value;
            dma3 = DMA3_REGS;
            dma3->src = (u32)&fill;
            dma3->dst = (u32)dst;
            dma3->ctl = (len >> 1) | 0x81000000;
            dma3->ctl;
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
            e->unk0 = value;
            e->dst = (u32)dst;
            e->len = len;
            e->queued = 1;
            is32 = unit == 0x20;
            e->is32 = is32;
            e->flag21 = flags;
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
            e->unkC = ctl;
            REG_IME = 1;
            return 1;
        }
        REG_IME = 1;
        return 0;
    }
    return 1;
}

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
                q[i].unk0 = zero;
                q[i].dst = zero;
            }
            gSys.dmaCount--;
            REG_IME = 1;
            return 1;
        }
    }
    return 0;
}

void dma_queue_drain(void)
{
    struct DmaQueueEntry *e;
    struct DmaQueueEntry *f;
    s32 i;
    s32 j;
    u16 fill;

    if (!gSys.cpuCopy)
    {
        struct DmaRegs *dma3;
        u32 n;
        u16 *fp;

        e = gSys.dmaQueue;
        for (n = gSys.dmaCount; n != 0 && !((REG_DISPSTAT ^ 1) & 1); n--, e++)
        {
            dma3 = DMA3_REGS;
            if (e->queued == 0)
            {
                dma3->src = e->unk0;
                dma3->dst = e->dst;
                dma3->ctl = e->unkC;
                dma3->ctl;
            }
            else if (e->is32 != 0)
            {
                MEM_FILL(e->unk0, (void *)e->dst, e->len);
            }
            else
            {
                fp = &fill;
                *fp = e->unk0;
                dma3->src = (u32)fp;
                dma3->dst = e->dst;
                dma3->ctl = e->unkC;
                dma3->ctl;
            }
            if (e->flag21 == 0)
                e->dst = 0;
        }
    }
    else
    {
        u32 n;

        e = gSys.dmaQueue;
        for (n = gSys.dmaCount; n != 0 && !((REG_DISPSTAT ^ 1) & 1); n--, e++)
        {
            if (e->queued == 0)
            {
                if (e->is32 != 0)
                    MEM_COPY((void *)e->unk0, (void *)e->dst, e->len);
                else
                    cpu_set((void *)e->unk0, (void *)e->dst, e->len / 2);
            }
            else
            {
                if (e->is32 != 0)
                {
                    MEM_FILL(e->unk0, (void *)e->dst, e->len);
                }
                else
                {
                    fill = e->unk0;
                    cpu_set(&fill, (void *)e->dst, (e->len / 2) | 0x01000000);
                }
            }
            if (e->flag21 == 0)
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
                    goto next;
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
    {
        struct DmaQueueEntry *p;
        s32 count;

        count = 0;
        p = gSys.dmaQueue;
        while (p->dst != 0)
        {
            p++;
            count++;
        }
        gSys.dmaCount = count;
    }
}

/* Copies the shadow of the LCD I/O registers at EWRAM_START back to REG_BASE, register by register in
   address order (halfwords where a register is 16-bit, words otherwise). */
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

/* Reads the held keys into the system key state: the d-pad is rotated by dpadTurns quarter turns and
 * swapped per the up/down and left/right settings, then the keys, plus forced and once-only presses,
 * go to update_key_state. The once-only presses are cleared afterwards. */
void poll_keys(void)
{
    u32 keys;
    u8 dpad[4];
    s32 turn;
    u8 prev;

    keys = (gSys.keys[0].held & gSys.keyMask);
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

/* Updates input slot `slot`'s KeyRecord from this frame's keys: the pressed and released edges,
 * and the auto-repeat keys (fired), counted per key group of gKeyRepeatMaskPairs: a group fires
 * when it goes down, then after `delay` frames and every `interval` frames while held. */
void update_key_state(u32 keys, u32 slot)
{
    struct KeyRecord *rec;
    const u16 *groups;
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
    groups = gKeyRepeatMaskPairs;
    for (i = 0; i < 8; i++)
    {
        down = groups[i] & now;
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

/* Stops all four DMA channels: clears the enable and repeat bits of each control register (dma[5] is
 * DMAxCNT_H), sets gSys.resetting first, then calls soft_reset(0xFC). */
void dma_stop_and_reset(void)
{
    gSys.resetting = 1;
    {
        vu16 *dma = (vu16 *)REG_ADDR_DMA0SAD;
        dma[5] &= 0xC5FF;
        dma[5] &= 0x7FFF;
        dma[5];
    }
    {
        vu16 *dma = (vu16 *)REG_ADDR_DMA1SAD;
        dma[5] &= 0xC5FF;
        dma[5] &= 0x7FFF;
        dma[5];
    }
    {
        vu16 *dma = (vu16 *)REG_ADDR_DMA2SAD;
        dma[5] &= 0xC5FF;
        dma[5] &= 0x7FFF;
        dma[5];
    }
    {
        vu16 *dma = (vu16 *)REG_ADDR_DMA3SAD;
        dma[5] &= 0xC5FF;
        dma[5] &= 0x7FFF;
        dma[5];
    }
    soft_reset(0xFC);
}

/* Does nothing: an empty placeholder, purpose not yet known. */
void stub_nop_08018A5C(void)
{
}

/* Sets the play-time counter to `frames` and turns counting on (frame_update adds tickOn each frame). */
void set_sys24_request(u32 frames)
{
    gSys.playTime = frames;
    gSys.tickOn = 1;
}

/* Sleeps until a key wakes the system: blanks the screen, arms the keypad interrupt (KEYCNT 0x8304)
   with only the keypad and game pak interrupts enabled, stops the CPU (BIOS Stop) between
   sound_bias_off and sound_bias_on, then restores IE and the display control shadow and waits for
   the next VBlank.
   The DISPCNT shadow at EWRAM_START is read and written as volatile, like the I/O register it mirrors. */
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

/* Resets all 32 affine parameter sets in the OAM buffer being filled to the identity matrix
 * (pa = pd = 1.0 in 8.8 fixed point, pb = pc = 0). Each set is the attr3 halfword of four OBJs. */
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

/* Empty IRQ handler: installed for slots with no callback, so an interrupt does nothing. */
void irq_nop(void)
{
}

/* Sets the callback for IRQ slot kind with interrupts off. Slot 2 is the per-frame callback kept in gSys
   (+0x8C4); the other slots are the words of the IRQ handler table gIrqHandlerTable. A NULL handler becomes irq_nop. */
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

void init_heaps(void)
{
    u32 fill;
    struct HeapBlock *heap;
    struct HeapBlock *heap2;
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
    cpu_set(&fill, heap, (((*top - start) << 9) >> 11) | 0x05000000);
    heap->prev = NULL;
    heap->next = NULL;
    heap->size = (*top - start) | HEAP_BLOCK_FREE;
    tag0 = heap->tag[0] = HEAP_FREE_TAG[0];
    tag1 = heap->tag[1] = HEAP_FREE_TAG[1];
    tag2 = heap->tag[2] = HEAP_FREE_TAG[2];
    tag3 = heap->tag[3] = HEAP_FREE_TAG[3];
    fill = 0;
    heap2 = &gHeapBase;
    cpu_set(&fill, heap2, 0x0500FCDE);
    heap2->prev = NULL;
    heap2->next = NULL;
    heap2->size = 0x3F378 | HEAP_BLOCK_FREE;
    gHeapInitTags[0] = tag0;
    gHeapInitTags[1] = tag1;
    gHeapInitTags[2] = tag2;
    gHeapInitTags[3] = tag3;
}

/* Frees a heap block: marks it free and tags it, then merges it with a free block after it and with one
 * before it, so the pool keeps no two free blocks side by side. */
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

/* Allocates `size` bytes (rounded up to 4) from heap pool `pool` (0: the one at `end`, otherwise
   the one at gHeapBase), first fit: the first free block that is big enough is taken, and split
   when more than a header and 0x10 bytes would be left over. The block gets `tag`; returns the
   memory after its header, or NULL when size is 0 or nothing fits. */
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag)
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

/* Frees a block from heap_alloc / heap_alloc_raw. Thin wrapper around heap_free; kept as its own entry
 * point. */
void heap_free_a(void *block)
{
    heap_free(block);
}

/* Frees the heap block at block (the pointer heap_alloc returned), same as heap_free. */
void heap_free_b(void *block)
{
    heap_free(block);
}

/* Allocates a block of size bytes from pool with heap_alloc_raw. If clear is set, the block is zeroed by a
 * 32-bit CpuSet fill (bit 24 fill, bit 26 word size) of size/4 words. */
void *heap_alloc(u32 size, u32 pool, const u8 *tag, u8 clear)
{
    void *block;
    u32 zero;

    block = heap_alloc_raw(pool, size, tag);
    if (clear != 0)
    {
        zero = 0;
        cpu_set(&zero, block, 0x05000000 | ((size / 4) & 0x1FFFFF));
    }
    return block;
}

// Allocates size bytes from pool under tag; when clear is set, the block is zero-filled with a CPU fill.
void *heap_alloc2(u32 size, u32 pool, const u8 *tag, u8 clear)
{
    void *block;
    u32 zero;

    block = heap_alloc_raw(pool, size, tag);
    if (clear != 0)
    {
        zero = 0;
        cpu_set(&zero, block, 0x05000000 | ((size / 4) & 0x1FFFFF));
    }
    return block;
}

/* Boot-time sound and system defaults: full song and slot volumes, the default slot word (0x4B00),
   the sound driver and m4a set up, the busy bits 1-2 set, and the vcount mode set to line 100. */
void init_sys_defaults(void)
{
    gSys.songVol = 0xFF00;
    gSys.slotVol[0] = 0xFF00;
    gSys.slotVol[1] = 0xFF00;
    gSys.slotWord[0] = 0x4B00;
    gSys.slotWord[1] = 0x4B00;
    sound_driver_init();
    m4a_sound_init((struct SoundInfo *)gSoundInfo);
    gSys.vcountMode = 3;
    set_vcount_mode(0, 0x64);
}

static inline void dma_clear_enable(struct DmaRegs *dma)
{
    ((vu16 *)&dma->ctl)[1] = ((vu16 *)&dma->ctl)[1] & 0xC5FF;
    ((vu16 *)&dma->ctl)[1] = ((vu16 *)&dma->ctl)[1] & 0x7FFF;
    (void)((vu16 *)&dma->ctl)[1];
}

/* Sets the VCOUNT interrupt mode: mode 1 turns the VCOUNT interrupt on at scanline `line`
   (DISPSTAT: line in bits 8-15, enable in bit 5), anything else turns it off. Runs only when
   the mode or the line changes, and marks the system busy. */
void set_vcount_mode(u32 mode, u32 line)
{
    u32 dispstat;

    if (mode != gSys.vcountMode || (mode == 1 && gSys.vcountMode == 1 && line != gSys.vcountLine))
    {
        dma_clear_enable((struct DmaRegs *)0x040000BC);
        dma_clear_enable((struct DmaRegs *)0x040000C8);
        if (gSys.vcountMode == 1)
        {
            REG_IME = 0;
            gDispStatShadow &= 0xFFDF;
            REG_IE &= ~IRQ_VCOUNT;
            REG_IF |= 4;
            REG_IME = 1;
        }
        gSys.vcountMode = mode;
        if (mode == 1)
        {
            set_irq_callback(3, flag_88c_handler_b);
            REG_IME = 0;
            gDispStatShadow &= 0xFF;
            dispstat = (line << 8) | 0x20;
            gDispStatShadow = dispstat | gDispStatShadow;
            REG_IE |= IRQ_VCOUNT;
            REG_IF |= 4;
            REG_IME = mode;
            gSys.vcountLine = line;
        }
    }
    gSys.soundOn = 1;
}

/* Once a frame: steps every running fade one frame (the song player's volume, the
 * two slot players' volume and word) and sends the new level to the sound driver.
 * A slot whose volume has faded out to 0 is stopped. */
void update_meter_ramps(void)
{
    if (gSys.songVolRamping)
    {
        gSys.songVolRamping = ramp_step(&gSys.songVol, &gSys.songVolCount, gSys.songVolStep,
                                        gSys.songVolTarget, gSys.songVolPeriod);
        queue_player_volume(0, gSys.songVol >> 8);
    }
    if (gSys.slot0VolRamping)
    {
        gSys.slot0VolRamping = ramp_step(&gSys.slotVol[0], &gSys.slotVolCount[0], gSys.slotVolStep[0],
                                         gSys.slotVolTarget[0], gSys.slotVolPeriod[0]);
        queue_player_volume(1, gSys.slotVol[0] >> 8);
        gSys.slotSavedVol[0] = gSys.slotVol[0];
        if (!gSys.slot0VolRamping && gSys.slotSavedVol[0] == 0)
            slot_reset(0);
    }
    if (gSys.slot1VolRamping)
    {
        gSys.slot1VolRamping = ramp_step(&gSys.slotVol[1], &gSys.slotVolCount[1], gSys.slotVolStep[1],
                                         gSys.slotVolTarget[1], gSys.slotVolPeriod[1]);
        queue_player_volume(2, gSys.slotVol[1] >> 8);
        gSys.slotSavedVol[1] = gSys.slotVol[1];
        if (!gSys.slot1VolRamping && gSys.slotSavedVol[1] == 0)
            slot_reset(1);
    }
    if (gSys.slot0WordRamping)
    {
        gSys.slot0WordRamping = ramp_step(&gSys.slotWord[0], &gSys.slotWordCount[0], gSys.slotWordStep[0],
                                          gSys.slotWordTarget[0], gSys.slotWordPeriod[0]);
        queue_player_word(1, gSys.slotWord[0] >> 8);
    }
    if (gSys.slot1WordRamping)
    {
        gSys.slot1WordRamping = ramp_step(&gSys.slotWord[1], &gSys.slotWordCount[1], gSys.slotWordStep[1],
                                          gSys.slotWordTarget[1], gSys.slotWordPeriod[1]);
        queue_player_word(2, gSys.slotWord[1] >> 8);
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
    u8 on : 1; /* serial_link_enable */
    u8 phase : 3; /* enum GbPlayerPhase */
    u8 rumble : 2; /* enum RumbleState */
    u8 port : 2; /* the rumble state's place in the packet, see serial_slot_bits */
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
    u16 unk8;
    u16 reply; /* the player's answer once the count is reached */
};

/* The rumble that is running (serial_schedule) */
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

/* The multiplayer link between several GBAs (gSerialLinkState), set up by serial_link_init. */
struct LinkState
{
    u8 parent; /* SIO_MULTI_SD (8) on the parent GBA, 0 on a child */
    u8 phase; /* enum LinkPhase */
    u8 connected; /* bit per GBA that ever sent a packet */
    u8 received; /* bit per GBA whose packet came this frame */
    u8 packetReady; /* packet is finished */
    u8 filler5;
    u8 sendRequested; /* parent: serial_flag6_if_active */
    u8 error; /* SIOCNT's error bit when the last transfer started */
    u8 settled; /* frames since the first GBA connected, up to 8 */
    u8 unk9;
    u8 unkA;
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

extern u32 gUnpackBootWord;
extern const u8 decompress_routine[];
extern const u8 decompress_routine_end[]; /* = decompress_routine_tail, the end of the routine block */
/* decompress function: the RAM copy of decompress_routine, (src, dst) */
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern u8 gUnpackQueueHead; /* unpack queue head: the slot the search for a free one starts at */
extern struct GbPlayerLink gSerialLinkBits;
extern struct SerialHandshake gSerialHandshake;
extern struct RumbleTimer gLinkTimerSchedule;

/* gLinkTransferBuf, the link's transfer buffer (0x54 bytes); serial_frame fills in the status bits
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
    u8 recv[4][0x10]; /* the packets received from each GBA (move_complete_records) */
    u8 filler52[2];
};

extern struct LinkBuf *gLinkTransferBuf;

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

/* Plays `song` on music player slot+1 (song 0 stops it), unless the player already plays it. A
 * started song gets volume `volume` (0xFFFFFFFF: the slot's last volume, slot8A0, or full volume
 * 0xFF when there is none yet) and slot8A4 0x4B00. The slot's song is remembered in songSlot. */
void set_slot_target(u32 slot, u32 song, s32 volume)
{
    if (song == 0)
    {
        slot_reset(slot);
    }
    else
    {
        if ((u8)slot_bit_test(slot) == 0 || gSys.songSlot[slot] != song)
        {
            queue_player_start(slot + 1, song);
            if (volume == 0xFFFFFFFF)
            {
                u16 lastVolume = gSys.slotSavedVol[slot];
                if (lastVolume == 0)
                    set_slot_fields(slot, 0xFF, 0);
                else
                    gSys.slotVol[slot] = lastVolume;
            }
            else
            {
                set_slot_fields(slot, volume, 0);
            }
            gSys.slotWord[slot] = 0x4B00;
        }
    }
    gSys.songSlot[slot] = song;
}

/* Sets the volume of sound player slot `slot` (player slot + 1) to `level`: at once (also as the
   volume to restore) when `frames` is 0, otherwise as a fade over that many frames that
   update_meter_ramps steps (target, period, count reset, per-frame step and its slotNVolRamping flag). */
void set_slot_fields(u32 slot, u8 level, u8 frames)
{
    if (frames == 0)
    {
        gSys.slotVol[slot] = gSys.slotSavedVol[slot] = level << 8;
        queue_player_volume(slot + 1, level);
    }
    else
    {
        u16 target = level << 8;

        gSys.slotVolTarget[slot] = target;
        gSys.slotVolPeriod[slot] = frames;
        gSys.slotVolCount[slot] = 0;
        gSys.slotVolStep[slot] = (target - gSys.slotVol[slot]) / frames;
        if (slot == 0)
            gSys.slot0VolRamping = 1;
        else
            gSys.slot1VolRamping = 1;
    }
}

/* Sets the word of sound player slot `slot` (player slot + 1, sound command 8) to `level`: at once
   when `period` is 0, otherwise as a fade over that many frames that update_meter_ramps steps
   (target, period, count reset, per-frame step and its slotNWordRamping flag), like set_slot_fields
   does for the volume. */
void set_slot_fields_45(u32 slot, u8 level, u8 period)
{
    if (period == 0)
    {
        gSys.slotWord[slot] = level << 8;
        queue_player_word(slot + 1, level);
    }
    else
    {
        u16 target = level << 8;

        gSys.slotWordTarget[slot] = target;
        gSys.slotWordPeriod[slot] = period;
        gSys.slotWordCount[slot] = 0;
        /* the current word is shifted up once more here, as for player 0's volume */
        gSys.slotWordStep[slot] = (target - (gSys.slotWord[slot] << 8)) / period;
        if (slot == 0)
            gSys.slot0WordRamping = 1;
        else
            gSys.slot1WordRamping = 1;
    }
}

/* Starts a fade of the song volume (player 0) to level over frames frames, levels in 8.8 fixed point.
 * frames 0 sets the volume at once. */
void set_ramp0_target(u8 level, u8 period)
{
    u8 frames = period;
    if (frames == 0)
    {
        gSys.songVol = level << 8;
        queue_player_volume(0, level);
    }
    else
    {
        u16 target = level << 8;
        gSys.songVolTarget = target;
        gSys.songVolPeriod = frames;
        gSys.songVolCount = 0;
        gSys.songVolRamping = 1;
        gSys.songVolStep = (target - (gSys.songVol << 8)) / frames;
    }
}

/* Returns 1 while the sound driver has any track playing (the track mask from sound_player0_tracks_on_song
 * is non-zero), else 0. */
u32 sound_is_playing(u32 kind)
{
    s32 trackMask = sound_player0_tracks_on_song(kind);
    return ((-trackMask) | (u32)trackMask) >> 31;
}

/* Stops every sound: queues the stop-all command for the sound driver (see queue_stop_all). */
void sound_stop_all(void)
{
    queue_stop_all();
}

/* Asks the sound queue to stop the current song. */
void sound_stop_song(u32 song)
{
    queue_song_stop(song);
}

/* Plays sound or song `id` (queued as a song-play command). `volume` sets the song volume it plays at;
   0xFFFFFFFF keeps the current volume, or uses full volume when the song volume is 0 (silent). */
void set_slot_value(u32 id, s32 volume)
{
    queue_song_play(id);
    if (volume == 0xFFFFFFFF && gSys.songVol != 0)
        return;
    if (gSys.songVol == 0)
        volume = 0xFF;
    set_ramp0_target(volume, 0);
}

/* 1 when the player one above `slot` (bit slot + 1 of active_player_mask) has a playing track, else 0. */
u32 slot_bit_test(u32 slot)
{
    s32 mask = active_player_mask();
    return (mask >> (slot + 1)) & 1;
}

/* Returns the song playing on music player slot `slot` (0 or 1), as stored by set_slot_target. */
u32 sys_table_898(u32 slot)
{
    return gSys.songSlot[slot];
}

/* Stops the song on player slot (0 or 1) and clears its volume, so the next song starts from silence. */
void slot_reset(u32 slot)
{
    queue_player_key_off(slot + 1);
    gSys.slotVol[slot] = 0;
}

/* Enables sound player slot + 1 and sets its volume: `volume` 0xFFFFFFFF restores the slot's
 * last volume (or full volume 0xFF when there is none), and `frames` is the fade time (0 = at once). */
void slot_set_mode(u32 slot, u32 volume, u8 frames)
{
    queue_player_enable(slot + 1);
    if (volume == 0xFFFFFFFF)
    {
        volume = gSys.slotSavedVol[slot] >> 8;
        if (volume == 0)
            volume = 0xFF;
    }
    set_slot_fields(slot, volume, frames);
}

/* While the sound is on, ticks the sound and kicks the sound buffer. */
void flag_88c_handler_a(void)
{
    if (gSys.soundOn)
    {
        sound_tick();
        sound_buffer_kick();
    }
}

/* While the sound is on, flips the sound DMA buffers. */
void flag_88c_handler_b(void)
{
    if (gSys.soundOn)
    {
        sound_dma_flip();
    }
}

/* Stops timer 0 and the sound FIFO DMAs 1 and 2: each DMA is switched to one immediate 4-word
 * transfer and then disabled, waiting after each control write. */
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

/* Silences both song players, stops the queued sounds, resets the sound DMA and
 * marks the sound as off (gSys.soundOn). */
void sound_stop_all_reset(void)
{
    struct Sys *sys;

    queue_player_key_off(0);
    queue_player_key_off(1);
    queue_stop_all();
    sound_dma_reset();
    sys = &gSys;
    sys->soundOn = 0;
}

/* Reciprocal of x: with x in 8.8 fixed point, returns 1/x in 8.8 fixed point (0x10000 / x). */
s16 recip_fixed16(s16 x)
{
    s32 n = 0x10000;
    return n / x;
}

/* Divides two 8.8 fixed-point numbers: returns num / den, also in 8.8 (num is shifted up 8 bits first). */
s16 fixed_div_8_8(s16 num, s16 den)
{
    return (num << 8) / den;
}

/* Multiplies two 8.8 fixed-point values and returns the product in 8.8 format. */
s16 fixed_mul_8_8(s16 a, s16 b)
{
    s32 product = a * b;
    product /= 256;
    return product;
}

/* Number of decimal digits in x (at least 1; x <= 0 gives 1). */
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

/* Resets the unpack state: clears gUnpackStatusFlag, copies the ROM's second boot word (gRomBootWords[1])
 * into gUnpackBootWord, and sets the unpack mode (gUnpackTailRoutine) back to 0, so jobs decompress at once. */
void reset_state_0c28(void)
{
    u32 *dst;
    const u8 *romWord;
    gUnpackStatusFlag = 0;
    dst = &gUnpackBootWord;
    romWord = (const u8 *)gRomBootWords + 4;
    *dst = *(const u32 *)romWord;
    gUnpackTailRoutine = NULL;
}

/* Submits a decompression job. When jobs are queued (gUnpackTailRoutine), a job not queued yet goes into
   the first free slot of the unpack queue from its head on and 1 is returned; a job for the same dst
   already waiting, or a full queue, leaves it out. Otherwise the job is decompressed at once. */
u32 table_register(struct UnpackJob *job)
{
    if (gUnpackTailRoutine == decompress_routine_tail)
    {
        if (job->state <= UNPACK_PENDING)
        {
            s32 slot = gUnpackQueueHead;
            s32 tries = 0;
            do
            {
                struct UnpackJob *queued = gUnpackQueue[slot];
                if (queued == NULL)
                    goto found;
                if (queued->dst == job->dst)
                    break; /* already waiting */
                if (gUnpackQueue[slot] == NULL)
                {
                found:
                    {
                        u32 addr = slot * sizeof(*gUnpackQueue);
                        addr += (u32)gUnpackQueue;
                        *(struct UnpackJob **)addr = job;
                    }
                    job->state = UNPACK_QUEUED;
                    gUnpackQueueCount++;
                    return 1;
                }
                {
                    /* slot = (slot + 1) % UNPACK_QUEUE_SIZE */
                    s32 next = ++slot;
                    if (slot < 0)
                        next += UNPACK_QUEUE_SIZE - 1;
                    slot -= (next >> 5) * UNPACK_QUEUE_SIZE;
                }
                tries++;
            } while (tries < UNPACK_QUEUE_SIZE);
        }
    }
    else
    {
        gRamDecompressRoutine(job->src, job->dst);
        job->state = UNPACK_DONE;
    }
    return 0;
}

/* Reads a packed length: the top 2 bits of the first byte say how many extra bytes follow
 * (6 low bits, then 8 bits per extra byte, little-endian). Returns the length plus one. */
u32 read_varlen_plus1(const u8 *src)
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

/* Copies the RAM decompress routine (decompress_routine .. decompress_routine_end) into a heap buffer, makes
   gRamDecompressRoutine point at it, and sets up the unpack queue: gUnpackTailRoutine is the queue mode (decompress_routine_tail),
   the queue head and job count start at 0. */
void load_rom_table(void)
{
    s32 len = (u32)decompress_routine_end;
    u8 *buf;
    len -= (u32)decompress_routine;
    buf = heap_alloc(len, 0, gHeapTags + 0x48, 0);
    gRamDecompressRoutine = (void (*)(const void *, void *))buf;
    if (len < 0)
        len += 3;
    cpu_set(decompress_routine, buf, ((((u32)len) << 9) >> 11) | 0x04000000);
    gUnpackTailRoutine = decompress_routine_tail;
    gUnpackQueueHead = 0;
    gUnpackQueueCount = 0;
}

/* Links `task` into the system's task list, which is kept sorted by priority (lowest first; a task
   goes after the ones of its own priority), and sets up its header: priority, active and
   ran-this-frame set, its position in the list, the task running now as its parent (unk14), and
   the 4 bytes of `tag`. Returns the task. */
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
        for (;;)
        {
            /* insert before the first node with a higher priority */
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
            if (node->next == NULL)
            {
                /* append at the end */
                node->next = task;
                task->prev = node;
                task->next = NULL;
                position++;
                goto done;
            }
            node = node->next;
            position++;
        }
    }
done:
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

/* Runs every active task once per frame, in list order, repeating passes while any task still has
 * frames left to run in this frame. A task with the 0x8 flag in its period runs every -period frames
 * and is marked done after its turn; then the frame's ranThisFrame marks and counters are reset. */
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

/* Returns 1 if task is in the task list (gSys.listHead), 0 if not. */
u32 task_is_linked(struct Task *task)
{
    struct Task *node = gSys.listHead;
    if (node != NULL)
    {
        do
        {
            if (node == task)
                return 1;
            node = node->next;
        } while (node != NULL);
    }
    return 0;
}

/* Resumes every task in the list: sets both of its flag bits (the active bit and the ran-this-frame bit),
 * the same as set_flags_2_3 does for one task. */
void obj_list_set_flags_3(void)
{
    struct Task *task = gSys.listHead;
    if (task != NULL)
    {
        do
        {
            task->active = 1;
            task->ranThisFrame = 1;
            task = task->next;
        } while (task != NULL);
    }
}

/* Pauses every task whose priority is neither 0 nor 0xFF: clears its active bit and sets its
 * ran-this-frame bit, so run_tasks skips it (the same bits set_flag_2_2 writes). */
void obj_list_update_flags(void)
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

/* Resumes a task: sets its active bit (1) and its ran-this-frame bit (2) in the flag byte at offset 2 of
 * the task header. */
void set_flags_2_3(struct Task *task)
{
    task->active = 1;
    task->ranThisFrame = 1;
}

/* Pauses a task: clears its active bit and sets its ran-this-frame bit, so run_tasks skips it
   (set_flags_2_3 sets both bits and resumes it from the next frame). */
void set_flag_2_2(struct Task *task)
{
    task->active = 0;
    task->ranThisFrame = 1;
}

/* Unlinks a task from the task list: its desc goes back to the default, the list head, iter and
   current pointers are fixed up and the count drops. The task is freed when flags bit 0 is set. */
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
        heap_free_b(task);
}

extern u8 irq_handler_2[];
extern u8 irq_handler_2_end[]; /* = irq_handler_3: the end of the first handler's code */
extern u8 irq_handler_3[];
extern u8 gIrqHandler3End[]; /* the end of irq_handler_3's code */

/* Opens the multiplayer serial link: masks the timer 3 and serial IRQs, puts SIO in multiplayer mode
   at 115200 bps, allocates and clears the link state and the transfer buffer, copies the two serial
   IRQ handlers into a heap block (the second becomes the serial IRQ callback) and unmasks the serial IRQ.
   The three heap tags are separate strings (one pool word each), hence the plain addresses: as
   gHeapTags offsets GCC would derive the later ones from the first. */
void serial_link_init(void)
{
    u32 zero;
    u32 size1;
    u32 size2;
    u32 **code;

    REG_IME = 0;
    REG_IE = REG_IE & ~IRQ_TIMER3;
    REG_IF = REG_IF | IRQ_TIMER3;
    REG_IME = 1;
    REG_IME = 0;
    REG_IE = REG_IE & ~IRQ_SERIAL;
    REG_IF = REG_IF | IRQ_SERIAL;
    REG_IME = 1;
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE | SIO_115200_BPS;
    gSerialLinkState =
        heap_alloc2(sizeof(struct LinkState), 0, (const u8 *)0x081DE8A8, 0); /* gHeapTags + 0x50 */
    zero = 0;
    cpu_set(&zero, gSerialLinkState, 0x05000062);
    gLinkTransferBuf =
        heap_alloc2(sizeof(struct LinkBuf), 0, (const u8 *)0x081DE8AC, 0); /* gHeapTags + 0x54 */
    zero = 0;
    cpu_set(&zero, gLinkTransferBuf, 0x05000015);
    code = &gSerialLinkState->code;
    size1 = (u32)irq_handler_2_end - (u32)irq_handler_2;
    size2 = (u32)gIrqHandler3End - (u32)irq_handler_3;
    *code = heap_alloc((size1 + size2) / 4 * 4, 0, (const u8 *)0x081DE8B4, 0); /* gHeapTags + 0x5C */
    gSerialLinkState->code2 = gSerialLinkState->code + size1 / 4;
    cpu_set(irq_handler_2, gSerialLinkState->code, ((size1 / 4) & 0x1FFFFF) | 0x4000000);
    cpu_set(irq_handler_3, gSerialLinkState->code2, ((size2 / 4) & 0x1FFFFF) | 0x4000000);
    gSerialLinkState->sendPos = 0x17;
    gSerialLinkState->recvPos = 0x17;
    gSerialLinkState->packet = &gSerialLinkState->sendBufs[0];
    gSerialLinkState->sending = &gSerialLinkState->sendBufs[1];
    gSerialLinkState->receiving = gSerialLinkState->recvBufs[0];
    gSerialLinkState->arrived = gSerialLinkState->recvBufs[1];
    gSerialLinkState->records = gSerialLinkState->recvBufs[2];
    set_irq_callback(1, gSerialLinkState->code2);
    REG_IME = 0;
    REG_IE = REG_IE | IRQ_SERIAL;
    REG_IF = REG_IF | IRQ_SERIAL;
    REG_IME = 1;
}

/* Tears down the serial link serial_link_init set up: masks and acknowledges the timer 3 and serial
   IRQs, leaves SIO idle in multiplayer mode at 115200 bps, stops timer 3 (reload 0xABFB), frees the
   link state (and its code) and the transfer buffer, and clears gSys.waitIntr. */
void serial_link_shutdown(void)
{
    REG_IME = 0;
    REG_IE = REG_IE & ~IRQ_TIMER3;
    REG_IF = REG_IF | IRQ_TIMER3;
    REG_IME = 1;
    REG_IME = 0;
    REG_IE = REG_IE & ~IRQ_SERIAL;
    REG_IF = REG_IF | IRQ_SERIAL;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT = SIO_MULTI_MODE | SIO_115200_BPS;
    REG_TM3CNT = 0xABFB; /* timer off (control 0), reload 0xABFB */
    REG_IME = 1;
    heap_free(gLinkTransferBuf);
    heap_free(gSerialLinkState->code);
    heap_free(gSerialLinkState);
    REG_IME = 0;
    gSerialLinkState = NULL;
    gLinkTransferBuf = NULL;
    gSys.waitIntr = 0;
    REG_IME = 1;
}

/*
 * Runs the multiplayer link once a frame. Phase 0 is the handshake (on the parent, once every GBA is
 * ready, it switches to the serial IRQ and timer 3 and marks itself parent); phase 1 counts the link
 * settling before phase 2, where packets are exchanged. Then it publishes the link's
 * status into the transfer buffer (gLinkTransferBuf) and keeps gSys.waitIntr up to date.
 */
void serial_frame(void)
{
    struct LinkState *link = gSerialLinkState;
    struct SioMultiCnt sio;

    if (link == NULL)
        return;
    sio = *(struct SioMultiCnt *)REG_ADDR_SIOCNT;
    switch (link->phase)
    {
    case LINK_HANDSHAKE:
        if (link->recvPos == 0x17)
        {
            if (!sio.sd || sio.busy)
                break;
            if (!sio.si)
            {
                REG_IME = 0;
                REG_IE = REG_IE & ~IRQ_SERIAL;
                REG_IF = REG_IF | IRQ_SERIAL;
                REG_IME = 1;
                set_irq_callback(0, link->code2);
                REG_TM3CNT = 0xABFB;
                REG_IME = 0;
                REG_IE = REG_IE | IRQ_TIMER3;
                REG_IF = REG_IF | IRQ_TIMER3;
                REG_IME = 1;
                gSerialLinkState->parent = SIO_MULTI_SD;
            }
        }
        gSerialLinkState->phase = LINK_SETTLING;
    case LINK_SETTLING:
        if (gSerialLinkState->connected != 0)
        {
            if (gSerialLinkState->settled < 8)
                gSerialLinkState->settled++;
            else
                gSerialLinkState->phase = LINK_READY;
        }
    case LINK_READY:
        move_complete_records(gLinkTransferBuf->recv[0]);
        break;
    }
    gSerialLinkState->counter++;
    gLinkTransferBuf->recvd = gSerialLinkState->received;
    gLinkTransferBuf->isParent = gSerialLinkState->parent == SIO_MULTI_SD;
    gLinkTransferBuf->connected = gSerialLinkState->connected;
    gLinkTransferBuf->error = gSerialLinkState->error != 0;
    gLinkTransferBuf->badId = sio.id > 3;
    gLinkTransferBuf->settled = gSerialLinkState->settled >> 3;
    if ((((u8)gLinkTransferBuf->connected ^ 1) & 1) || gLinkTransferBuf->isParent)
        gSys.waitIntr = 0;
    else
        gSys.waitIntr = 1;
    if (!gLinkTransferBuf->idValid && ((u8)gLinkTransferBuf->connected & 1))
    {
        gLinkTransferBuf->id = ((*(vu32 *)REG_ADDR_SIOCNT) << 26) >> 30;
        gLinkTransferBuf->idValid = 1;
    }
}

/* Builds the next packet from the transfer buffer and marks it finished. */
void serial_packet_checksum_write(void)
{
    struct LinkPacket *packet;
    u8 counter;
    u16 *words;
    u32 sum;
    s32 i;
    u16 zero;

    packet = gSerialLinkState->packet;
    counter = gSerialLinkState->counter;
    zero = 0;
    packet->counter = counter;
    gSerialLinkState->packet->missing = gSerialLinkState->connected ^ gSerialLinkState->received;
    {
        struct LinkState *state = gSerialLinkState;
        state->packet->checksum = zero;
        cpu_set(gLinkTransferBuf->send, state->packet->data, 0x04000004);
    }
    words = (u16 *)gSerialLinkState->packet;
    sum = 0;
    for (i = 0; i < 10; i++)
        sum += words[i];
    words[1] = ~sum - 12;
    gSerialLinkState->packetReady = 1;
}

/*
 * Once per frame while the serial link is open: if the link reports ready (irq_handler_2), looks at its 4
 * receive records (24 bytes each). A record whose 10 halfwords sum to 0xFFF3 is complete: its 16 data bytes are
 * copied to base + i * 16 and its bit is set in received. Every record's data is then cleared, and received is also
 * OR-ed into connected. Returns received, the records that arrived this round.
 */
u8 move_complete_records(u8 *base)
{
    s32 recIdx;
    s32 word;
    u16 *rec;
    u32 sum;
    u32 zeroWord;
    u8 ready;

    ready = ((u8 (*)(void))gSerialLinkState->code)();
    gSerialLinkState->received = 0;
    if (ready)
    {
        for (recIdx = 0; recIdx < 4; recIdx++)
        {
            rec = (u16 *)(gSerialLinkState->records + recIdx);
            sum = 0;
            for (word = 0; word < 10; word++)
                sum += rec[word];
            if ((s16)sum == -13)
            {
                cpu_set(rec + 2, base + recIdx * 16, 0x04000004);
                gSerialLinkState->received |= 1 << recIdx;
            }
            zeroWord = 0;
            cpu_set(&zeroWord, rec + 2, 0x05000004);
        }
    }
    gSerialLinkState->connected |= gSerialLinkState->received;
    return gSerialLinkState->received;
}

/* Once a frame, while a serial link is open. The parent, once past the handshake and asked to send,
 * starts the next transfer: swaps the receive buffers, swaps in the newly built packet if there is
 * one, notes SIOCNT's error bit, sends the 0xFEFE sync word and starts timer 3 to clock the rest.
 * A child instead sets the serial bit of the BIOS IntrWait flags if unk9 is clear, then clears unk9. */
void serial_link_update(void)
{
    struct LinkState *link = gSerialLinkState;
    if (link != NULL)
    {
        u32 isParent = link->parent;
        if (isParent != 0)
        {
            if (link->phase != 0 && link->sendRequested != 0)
            {
                struct LinkPacket *recv;
                struct LinkPacket *packet;
                vu16 *sio;
                u32 sync;
                link->recvPos = 0xFFFFFFFE;
                recv = link->arrived;
                link->arrived = link->receiving;
                link->receiving = recv;
                if (link->packetReady != 0)
                {
                    packet = link->sending;
                    link->sending = link->packet;
                    link->packet = packet;
                    link->packetReady = 0;
                    gSerialLinkState->sendPos = 0;
                }
                gSerialLinkState->error = ((*(vu32 *)REG_ADDR_SIOCNT) << 25) >> 31; /* SIOCNT bit 6: error */
                sio = (vu16 *)REG_ADDR_SIOCNT;
                sync = 0xFEFE;
                sio[1] = sync; /* REG_SIOMLT_SEND */
                sio[0] = sio[0] | SIO_START;
                REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE;
            }
        }
        else
        {
            if (link->unk9 == 0)
            {
                REG_IME = 0;
                *(vu16 *)0x03007FF8 = *(vu16 *)0x03007FF8 | IRQ_SERIAL; /* INTR_CHECK, BIOS IntrWait flags */
                REG_IME = 1;
            }
            gSerialLinkState->unk9 = 0;
        }
    }
}

/* On the parent GBA, asks for a serial transfer. */
void serial_flag6_if_active(void)
{
    if (gSerialLinkState->parent)
    {
        gSerialLinkState->sendRequested = 1;
    }
}

extern const u8 gObjHandler[];
extern const u8 gObjInitBgPalette[];
extern const u8 gObjInitBgTiles[];
extern const u8 gScreenMapObjInit[];

/* Sets up a full-screen picture object: links it into the task list, resets its
 * graphics fields, copies the background palette, tiles and screen map into VRAM,
 * sets the sys flag mask, and writes the BG shadow registers (gBldCntShadow/54)
 * for the picture. */
struct Task *obj_init_gfx(struct Task *obj, u8 kind, u8 *taskData, void *data)
{
    struct Sys *sys;
    struct GfxObj *gfx;
    u32 mask;
    u32 flags;
    int zero;
    task_insert(obj, kind, taskData);
    gfx = (struct GfxObj *)obj;
    gfx->handler = (void *)gObjHandler;
    sys = &gSys;
    sys->resetCombo = 0;
    gfx->unk1C = 0x10;
    gfx->data2C = data;
    gfx->unk1E = 0;
    gfx->unk20 = 0;
    gfx->unk24 = 0;
    zero = 0;
    gfx->unk28 = zero;
    cpu_fast_set(gObjInitBgPalette, gBgPaletteShadow, 0x80);
    dma_copy_or_queue(gObjInitBgTiles, (void *)0x06008000, 0x4000, 0x20, 0);
    dma_copy_or_queue(gScreenMapObjInit, (void *)0x06000000, 0x500, 0x20, 0);
    flags = sys->palMask;
    sys->palMask = flags | (mask = 0xFFFF);
    sys->bgPalDirty = mask | sys->bgPalDirty;
    frame_update();
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    gBldYShadow = 0x10;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_256COLOR | BGCNT_SCREENBASE(0);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON;
    return obj;
}

/* The task that shows the full-screen picture obj_init_gfx loads (it sets BLDCNT to brighten and
   BLDY to 16, so the screen starts white). */
struct PictureTask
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

enum
{
    PICTURE_FADE_IN, /* BLDY 16 -> 0 */
    PICTURE_HOLD, /* 50 frames */
    PICTURE_FADE_OUT, /* BLDY 0 -> 16 */
};

/*
 * Runs the picture task once a frame: fades the picture in from white, holds it 50 frames and fades
 * it back to white through the BLDY shadow (gBldYShadow), then clears the DISPCNT and BLDCNT
 * shadows, removes the task and calls onDone. A Game Boy Player answers the picture by pressing all
 * four d-pad directions at once (which a real d-pad can't do): twice within 3 ticks sets gSys.gbPlayer.
 */
void anim_state_step(struct PictureTask *task)
{
    u16 old;
    register u32 keys asm("r0");
    u32 lastPress;
    u32 now;

    switch (task->task.state)
    {
    case PICTURE_FADE_IN:
    {
        s32 t;

        task->timer--;
        gBldYShadow = task->timer;
        t = task->timer;
        if (t == 0)
        {
            task->timer = 50;
            task->task.state++;
        }
        break;
    }
    case PICTURE_HOLD:
        task->timer--;
        if (task->timer == 0)
        {
            task->timer = 16;
            task->task.state++;
        }
        break;
    case PICTURE_FADE_OUT:
    {
        s32 t;

        task->timer--;
        gBldYShadow = 16 - task->timer;
        t = task->timer;
        if (t == 0)
        {
            if (task != NULL)
            {
                struct Sys *sys;
                task->task.vtable = gObjHandler;
                sys = &gSys;
                sys->resetCombo = 1; /* SysBits88A.bit3 */
                *&REG_BUF_DISPCNT = 0;
                *&REG_BUF_BLDCNT = 0;
                task_remove(&task->task, 3);
            }
            if (task->onDone != NULL)
                task->onDone();
            return;
        }
        break;
    }
    }

    old = task->keys;
    task->prevKeys = old;
    keys = REG_KEYINPUT;
    keys = ~keys & DPAD_ANY;
    task->keys = keys;
    if ((keys & ~old & DPAD_ANY) == DPAD_ANY)
    {
        lastPress = task->dpadPressTime;
        task->prevDpadPressTime = lastPress;
        now = task->task.runCount;
        task->dpadPressTime = now;
        if (lastPress != 0 && now - lastPress <= 3)
        {
            struct Sys *sys = &gSys;
            sys->gbPlayer = 1;
            gSerialLinkBits.phase = GBPLAYER_IDLE;
        }
    }
}

/* Starts the serial link to the Game Boy Player, if the game runs on one: resets the
   link state, puts SIO in 32-bit normal mode with its IRQ on and an external
   clock, installs serial_irq_handler and serial_timeout as the serial and timer 3 handlers,
   clears the handshake, starts a transfer and runs timer 3 as the timeout
   (reload 0x8000, 64-cycle ticks, IRQ on). */
void serial_link_enable(void)
{
    struct Sys *base = &gSys;
    u32 zero;

    if (base->gbPlayer == 1)
    {
        serial_clear_timer();
        gSerialLinkBits.rumble = RUMBLE_OFF;
        gSerialLinkBits.port = 0;
        gSerialLinkBits.on = 1;
        // both IRQs off and acknowledged while the link is set up
        REG_IME = 0;
        REG_IE = REG_IE & ~IRQ_TIMER3;
        REG_IF = REG_IF | IRQ_TIMER3;
        REG_IME = 1;
        REG_IME = 0;
        REG_IE = REG_IE & ~IRQ_SERIAL;
        REG_IF = REG_IF | IRQ_SERIAL;
        REG_IME = 1;
        REG_RCNT = 0;
        REG_SIOCNT = SIO_32BIT_MODE | SIO_SO_HIGH;
        REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE;
        set_irq_callback(1, serial_irq_handler);
        set_irq_callback(0, serial_timeout);
        REG_IME = 0;
        REG_IE = REG_IE | IRQ_SERIAL;
        REG_IF = REG_IF | IRQ_SERIAL;
        REG_IME = 1;
        REG_IME = 0;
        REG_IE = REG_IE | IRQ_TIMER3;
        REG_IF = REG_IF | IRQ_TIMER3;
        REG_IME = 1;
        // external shift clock
        ((struct BitB0 *)REG_ADDR_SIOCNT)->b0 = 0;
        gSerialLinkBits.phase = GBPLAYER_HANDSHAKE;
        zero = 0;
        cpu_set(&zero, &gSerialHandshake, 0x05000003); // fill 3 words with 0
        REG_IME = 0;
        REG_SIOCNT = REG_SIOCNT | SIO_START;
        REG_IME = 1;
        REG_TM3CNT_L = 0x8000;
        REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE | TIMER_64CLK;
    }
}

/* Stops the serial link started by serial_link_enable (on a Game Boy
   Player): clears the link state bits, turns the timer 3 and serial IRQs off and acknowledges them,
   puts SIO back in multiplayer mode and stops timer 3 (reload 0x8000, control 0). */
void serial_link_disable(void)
{
    struct Sys *base = &gSys;

    if (base->gbPlayer == 1)
    {
        gSerialLinkBits.on = 0;
        gSerialLinkBits.phase = GBPLAYER_IDLE;
        gSerialLinkBits.rumble = RUMBLE_OFF;
        REG_IME = 0;
        REG_IE = REG_IE & ~IRQ_TIMER3;
        REG_IF = REG_IF | IRQ_TIMER3;
        REG_IME = 1;
        REG_IME = 0;
        REG_IE = REG_IE & ~IRQ_SERIAL;
        REG_IF = REG_IF | IRQ_SERIAL;
        REG_IME = 1;
        REG_IME = 0;
        REG_SIOCNT = SIO_MULTI_MODE;
        REG_TM3CNT = 0x8000; /* TM3CNT_L (reload) = 0x8000, TM3CNT_H = 0: timer off */
        REG_IME = 1;
    }
}

void serial_irq_handler(void)
{
    u32 mine;
    u32 other;
    u32 last;
    u32 zero;
    u16 send;

    gSerialLinkBits.rx = REG_SIODATA32;
    REG_TM3CNT_H = 0;
    REG_TM3CNT_L = 0x8000;
    switch (gSerialLinkBits.phase)
    {
    case GBPLAYER_HANDSHAKE:
        other = REG_SIODATA32;
        do
        {
            mine = (other << (gSerialHandshake.side * 16)) >> 16;
        } while (0);
        other = (other << ((1 - gSerialHandshake.side) * 16)) >> 16;
        if (gSerialHandshake.reply == 0)
        {
            last = gSerialHandshake.sendB;
            if (mine == (u16)last)
            {
                if (gSerialHandshake.count <= 3)
                {
                    if (mine == (u16)~gSerialHandshake.sendA && other == (u16)~last)
                        gSerialHandshake.count++;
                }
                else
                {
                    gSerialHandshake.reply = other;
                    if (other == 0x8002)
                    {
                        gSerialLinkBits.phase = GBPLAYER_PACKET_1;
                        gSerialLinkBits.tx = serial_make_packet(gSerialLinkBits.phase);
                        REG_SIODATA32 = gSerialLinkBits.tx;
                        gSerialHandshake.count = 0;
                        break;
                    }
                    gSerialHandshake.reply = 0;
                    gSerialHandshake.count = 0;
                }
            }
            else
            {
                gSerialHandshake.count = 0;
            }
        }
        if (gSerialHandshake.count <= 3)
            send = ((const u16 *)(gHeapTags + 0x64))[gSerialHandshake.count];
        else
            send = 0x8000;
        gSerialHandshake.sendA = send;
        gSerialHandshake.sendB = ~other;
        REG_SIODATA32 = (gSerialHandshake.sendA << ((1 - gSerialHandshake.side) * 16)) +
                        (gSerialHandshake.sendB << (gSerialHandshake.side * 16));
        break;
    case GBPLAYER_PACKET_1:
        if (serial_check_packet(gSerialLinkBits.phase))
        {
            gSerialHandshake.count = 0;
            zero = 0;
            cpu_set(&zero, &gSerialHandshake, 0x05000003);
            gSerialLinkBits.phase = GBPLAYER_HANDSHAKE;
        }
        else
        {
            gSerialLinkBits.phase = GBPLAYER_PACKET_2;
        }
        if (!gSerialLinkBits.on)
            gSerialLinkBits.phase = GBPLAYER_STOPPING;
        gSerialLinkBits.tx = serial_make_packet(gSerialLinkBits.phase);
        REG_SIODATA32 = gSerialLinkBits.tx;
        break;
    case GBPLAYER_PACKET_2:
        if (serial_check_packet(gSerialLinkBits.phase))
        {
            gSerialHandshake.count = 0;
            zero = 0;
            cpu_set(&zero, &gSerialHandshake, 0x05000003);
            gSerialLinkBits.phase = GBPLAYER_HANDSHAKE;
        }
        else
        {
            gSerialLinkBits.phase = GBPLAYER_PACKET_3;
        }
        if (!gSerialLinkBits.on)
            gSerialLinkBits.phase = GBPLAYER_STOPPING;
        gSerialLinkBits.tx = serial_make_packet(gSerialLinkBits.phase);
        REG_SIODATA32 = gSerialLinkBits.tx;
        break;
    case GBPLAYER_PACKET_3:
        if (serial_check_packet(gSerialLinkBits.phase))
        {
            gSerialHandshake.count = 0;
            zero = 0;
            cpu_set(&zero, &gSerialHandshake, 0x05000003);
            gSerialLinkBits.phase = GBPLAYER_HANDSHAKE;
        }
        if (!gSerialLinkBits.on)
            gSerialLinkBits.phase = GBPLAYER_STOPPING;
        gSerialLinkBits.tx = serial_make_packet(gSerialLinkBits.phase);
        REG_SIODATA32 = gSerialLinkBits.tx;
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

/* Checks the packet just received in link phase `phase` (2-4). It must pass serial_rx_error and
 * carry the type that phase expects: type 1 in phase 2 (which keeps the packet's bit 0 in link->rxData),
 * type 2 in phase 3 with that same bit, type 3 in phase 4. Returns 0 when it is good, else 1. */
u32 serial_check_packet(u8 phase)
{
    struct GbPlayerLink *link = &gSerialLinkBits;
    u32 rxType = link->rx >> 28;

    if (serial_rx_error() != 0)
        return 1;

    switch (phase)
    {
    case GBPLAYER_PACKET_1:
        link->rxData = ((link->rx & 0xFFFFFFF) >> 4) & 1;
        if (rxType == 1)
            goto ok;
        return 1;
    case GBPLAYER_PACKET_2:
        if (rxType == 2 && link->rxData == ((link->rx & 0xFFFFFFF) >> 4))
            goto ok;
        return 1;
    case GBPLAYER_PACKET_3:
        if (rxType == 3)
            goto ok;
        return 1;
    }
    return 1;

ok:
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

/* Returns the packet for a phase of the link: its type in the top nibble, 24 bits of data and the
 * checksum. GBPLAYER_PACKET_3 carries the rumble state. */
u32 serial_make_packet(u8 phase)
{
    u32 packet;

    switch (phase)
    {
    case GBPLAYER_PACKET_1:
        packet = packet_with_checksum(0x10000010);
        break;
    case GBPLAYER_PACKET_2:
        packet = packet_with_checksum(((gSerialLinkBits.rxData & 0xFFFFFF) << 4) | 0x20000000);
        break;
    case GBPLAYER_PACKET_3:
        if (gSerialLinkBits.rumble == RUMBLE_OFF)
            packet = packet_with_checksum(((serial_slot_bits(RUMBLE_OFF) & 0xFFFFFF) << 4) | 0x40000000);
        if (gSerialLinkBits.rumble == RUMBLE_BRAKE)
            packet = packet_with_checksum(((serial_slot_bits(RUMBLE_BRAKE) & 0xFFFFFF) << 4) | 0x40000000);
        if (gSerialLinkBits.rumble == RUMBLE_ON)
            packet = packet_with_checksum(((serial_slot_bits(RUMBLE_ON) & 0xFFFFFF) << 4) | 0x40000000);
        break;
    case GBPLAYER_STOPPING:
    case GBPLAYER_TIMED_OUT:
        packet = packet_with_checksum(0x10000010);
        break;
    }
    return packet;
}

/* Makes the controller of a Game Boy Player rumble for `frames` frames, after `delay` frames, if the
 * option Rumble is on. brake: stop it at the end instead of letting it run down (not with delay 0). */
void serial_schedule(u16 delay, u16 frames, u32 brake)
{
    u32 value = frames;

    if (gSys.gbPlayer == 1)
    {
        if (delay != 0)
        {
            gLinkTimerSchedule.phase = 1;
            gLinkTimerSchedule.brake = brake & 1;
            gLinkTimerSchedule.length = value;
            gLinkTimerSchedule.count = delay;
        }
        else
        {
            if (gSys.rumble != 0)
            {
                gSerialLinkBits.rumble = RUMBLE_ON;
            }
            gLinkTimerSchedule.phase = 2;
            gLinkTimerSchedule.count = value;
        }
    }
}

/* Per-frame tick of the rumble serial_schedule sets up. */
void serial_timer_tick(void)
{
    struct Sys *sys = &gSys;

    if (sys->gbPlayer == 1)
    {
        u32 bits; /* phase and brake */
        struct RumbleTimer *timer = &gLinkTimerSchedule;

        bits = *(u8 *)timer;
        switch (timer->phase)
        {
        case 1:
            if (--timer->count == 0)
            {
                if (sys->rumble)
                    gSerialLinkBits.rumble = RUMBLE_ON;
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
                        gSerialLinkBits.rumble = RUMBLE_OFF;
                    else
                        gSerialLinkBits.rumble = RUMBLE_BRAKE;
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
void serial_enter_phase_1(void)
{
    if (gSys.gbPlayer == 1)
    {
        gSerialLinkBits.rumble = RUMBLE_BRAKE;
        gLinkTimerSchedule.phase = 0;
    }
}

/* Ends the rumble, letting the motor run down. */
void serial_clear_phase(void)
{
    if (gSys.gbPlayer == 1)
    {
        gSerialLinkBits.rumble = RUMBLE_OFF;
        gLinkTimerSchedule.phase = 0;
    }
}

/* Starts a rumble without an end (if the option Rumble is on). */
void serial_start_phase_2(void)
{
    if (gSys.gbPlayer == 1)
    {
        if (gSys.rumble != 0)
        {
            gSerialLinkBits.rumble = RUMBLE_ON;
        }
        {
            struct RumbleTimer *timer = &gLinkTimerSchedule;
            u16 zero = 0;

            timer->count = zero;
            timer->phase = 2;
        }
    }
}

/* Forgets the running rumble. */
void serial_clear_timer(void)
{
    u32 zero = 0;
    cpu_set(&zero, &gLinkTimerSchedule, 0x05000002);
}

/* Serial timeout (timer 3 IRQ): with interrupts held off, turns off the timer 3 and serial interrupts and ends the
   transfer, then stops timer 3 and reloads it to 0x8000. */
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
    gSerialLinkBits.phase = GBPLAYER_TIMED_OUT;
}

/* Returns the rumble state `state` at the place of the link's port in a packet's data. */
u32 serial_slot_bits(u32 state)
{
    u32 result;

    switch (gSerialLinkBits.port)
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

// Checks the 32-bit link word in the receive buffer. Its low nibble is a checksum: the XOR of
// the payload's seven nibbles (the top four bits, then the six below) must equal it.
// Returns 1 if the checksum fails, 0 if the word is good.
u8 serial_rx_error(void)
{
    u32 word = gSerialLinkBits.rx;
    register u32 payload asm("r4") = word >> 4;
    u32 check = word & 15;
    u32 sum = payload >> 24;
    u32 n = 6;
    u32 mask = 15;
    u32 diff;
    do
    {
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

/* Resets the task's handler to gObjHandler, allows the soft reset again (gSys.resetCombo) and clears the
 * DISPCNT and BLDCNT shadow registers, then removes the task from list kind. */
void init_vt_08cdd748_reset(struct AnimTask *task, u32 kind)
{
    task->unk18 = gObjHandler;
    {
        struct Sys *sys = &gSys;

        sys->resetCombo = 1;
    }
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    task_remove((struct Task *)task, kind);
}
