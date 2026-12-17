/* Boot entry agb_main, the frame and VBlank loop, DMA, keys, heap, sound defaults, task list
 * and serial link setup. */

#include "global.h"
#include "struct/dma_regs.h"
#include "struct/sys.h"
#include "struct/task_data.h"
#include "struct/task_desc.h"
#include "struct/gfx_obj.h"
#include "ram_routines.h"
#include "scene/scene_overlay.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "system/save_game.h"
#include "text/window.h"

extern struct Sys gSys;

extern u32 gUnk_03000014[];
extern u8 gUnk_02000480[];
extern u8 gUnk_03000374[];
extern u8 gUnk_02000C80[];
extern u8 gUnk_02000C8C[];
extern u8 end[];
extern const u16 gKeyRepeatMaskPairs[];
extern const u8 gHeapTags[];
extern const u8 gHeapTagBootTextbox[];
extern const u8 gHeapTagBootScene[];
extern const u8 gHeapTagBootGfx[];
extern const u8 gHeapTagBootFree[];
extern u8 iwram_math_start[];
extern const u32 gRomBootWords[];
void cpu_set(const void *src, void *dst, u32 ctl);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
extern u8 gUnk_02000080[];
extern vu16 gUnk_02000004;
void sub_081DB79C(u32 arg);
void sound_driver_init(void);
void m4a_sound_init(u8 *p);
extern u8 gUnk_0203FFF8[];
extern u8 gUnk_0300004C[];
extern u8 irq_handler[];
void register_ram_reset(u32 flags);
void sub_081DE840(void);
void sub_081DE848(void);
void mt19937_seed(struct Mt19937 *mt, u32 seed);
void mem_routines_init(u8 *buf);
void math_routines_init(u8 *buf);
void queue_player_volume(u32 idx, u32 level);
void queue_player_word(u32 idx, u32 level);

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

/* Key state of one input slot (an array of them at gUnk_03000374), updated by update_key_state.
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

/* gUnk_0203FFF8: the last 8 bytes of EWRAM, which agb_main doesn't clear (they survive a reset) */
struct ResetInfo
{
    u32 unk0;
    u8 unk4;
    u8 unk5;
    u8 unk6_0 : 7;
    u8 warmReset : 1;  /* from check_warm_reset_counter */
    u8 bootMode : 2;   /* 2: restarted by the game */
    u8 unk7_2 : 2;
    u8 unk7_4 : 3;     /* copied to gSys + 0x8C0 */
    u8 unk7_7 : 1;     /* copied to bits 1-2 of gSys + 0x888 */
};

#define RESET_INFO ((struct ResetInfo *)gUnk_0203FFF8)

/* agb_main stores the link mode through a word-sized bitfield (struct Sys has it in a byte) */
struct SysInitFlags
{
    u8 filler0[0x888];
    u32 unk888_0 : 1;
    u32 linkMode : 2;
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
  if (RESET_INFO->bootMode == 1)
  {
    sub_081DE840();
  }
  REG_SOUNDCNT_L = 0;
  REG_SOUNDCNT_H &= 0xCCFF;
  register_ram_reset(0xFC);
  REG_WAITCNT = 0x4014;
  tmp = 0;
  cpu_set(&tmp, (void *) 0x03000000, 0x05000000 | ((((*((const u32 *) (((u32) gRomBootWords) + 4))) - 0x03000200) / 4) & 0x1FFFFF));
  tmp = 0;
  cpu_set(&tmp, (void *) 0x02000000, 0x0500FFFE);
  SYS_INIT->linkMode = RESET_INFO->unk7_7;
  gSys.unk88A_5 = 0;
  REG_IME = 0;
  REG_IE = 0x2000;
  REG_IME = 1;
  REG_DISPCNT = 0x80;
  *((vu16 *) 0x02000000) = 0x80;
  tmp = (u32) irq_nop;
  cpu_set(&tmp, gUnk_03000014, 0x0500000E);
  cpu_set(irq_handler, gUnk_0300004C, 0x180);
  gUnk_03000014[2] = (u32) vblank_irq_callback;
  gSys.irqCallback = (u32) irq_nop;
  *((u32 *) 0x03007FFC) = (u32) gUnk_0300004C;
  init_heaps();
  p = heap_alloc(0x800, 1, gHeapTags + 8, 0);
  gSys.dmaQueue = p;
  tmp = 0;
  cpu_set(&tmp, p, 0x05000200);
  oam = (u64 *) gSys.oam;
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
    gSys.mathRoutines = heap_alloc(((u32) gSineTable) - ((u32) iwram_math_start), 0, gHeapTags + 0x10, 0);
  }
  math_routines_init(gSys.mathRoutines);
  if (gSys.memRoutines == NULL)
  {
    gSys.memRoutines = heap_alloc(((u32) iwram_sqrt) - ((u32) iwram_fill), 0, gHeapTags + 0x18, 0);
  }
  mem_routines_init(gSys.memRoutines);
  if (gSys.mt == NULL)
  {
    gSys.mt = heap_alloc(0x9C8, 1, gHeapTags + 0x20, 0);
  }
  mt19937_seed(gSys.mt, 0x49895963);
  valid = save_data_verify();
  gSys.saveValid = valid;
  RESET_INFO->warmReset = 0;
  if (gSys.saveValid && (RESET_INFO->bootMode == 2))
  {
    RESET_INFO->warmReset = check_warm_reset_counter();
  }
  init_sys_defaults();
  reset_state_0c28();
  load_rom_table();
  REG_IME = 0;
  gUnk_02000004 |= 8;
  REG_IE |= 1;
  REG_IF |= 1;
  REG_IME = 1;
  *((vu16 *) gUnk_02000080) = 0x7FFF;
  gSys.palMask = 0xFFFFFFFF;
  gSys.objPalDirty = 0xFFFF;
  gSys.bgPalDirty = 0xFFFF;
  flush_palette_blocks();
  copy_shadow_to_io();
  frame_update();
  gSys.resetCombo = 1;
  if (RESET_INFO->bootMode == 2)
  {
    update_key_state((u16) (~REG_KEYINPUT), 0);
    if (gSys.lang == 7)
    {
      gSys.lang = RESET_INFO->unk7_4;
    }
    RESET_INFO->bootMode = 0;
    if (!RESET_INFO->warmReset)
    {
      RESET_INFO->warmReset = 0;
      textbox_create(heap_alloc2(0x40, 0, gHeapTagBootTextbox, 0), 8, gHeapTagBootScene);
    }
    else
    {
      scene_start_task(heap_alloc2(0xE4, 0, gHeapTagBootScene, 0), 8, (u8 *)gHeapTagBootScene, 2);
    }
  }
  else
  {
    obj_init_gfx(heap_alloc2(0x30, 0, gHeapTagBootGfx, 0), 1, (u8 *)gHeapTagBootGfx, start_scene_or_textbox);
  }
  for (;;)
  {
    run_tasks();
    sub_081DE848();
    frame_update();
  }

}

extern u8 gUnk_03000C28;
struct LinkState;
extern struct LinkState *gUnk_03000D0C;
void vblank_intr_wait(void);
void intr_wait(u32 a, u32 b);
/* End-of-frame work: handles the soft reset and sleep key combos, waits for vblank, counts frames,
   reads the keys every keyPeriod frames, flips the double-buffered OAM shadow (clearing the new
   one) and polls the keys while no serial link (gUnk_03000D0C) is open. */
void frame_update(void)
{
    u32 keys;
    struct OamSlot *dst;
    struct OamSlot *src;
    u32 i;

    serial_timer_tick();
    update_meter_ramps();
    if (gSys.resetCombo && (gSys.keys[0].held & SOFT_RESET_KEYS) == SOFT_RESET_KEYS && (gSys.keys[0].pressed & SOFT_RESET_KEYS) != 0)
        dma_stop_and_reset();

    /* sleep: hold L+R+Select (no other key), then release them; after waking, asleep stays set
       until they are released, so the wake combo doesn't arm it again */
    if (gSys.optA && gSys.unk88A_5)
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
        if (gUnk_03000C28 == 0)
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
    if (gUnk_03000D0C == 0 && gSys.noPoll == 0)
        poll_keys();
}

/* The VBlank interrupt handler: updates the serial link, writes the I/O register shadows, copies
 * the OAM buffer being shown (gSys + 0x80, buffer oamBuf ^ oamSwap) to OAM by DMA3 or by the CPU,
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
        struct DmaRegs *dma3 = (struct DmaRegs *)REG_ADDR_DMA3SAD;
        dma3->src = (u32)gSys.oam[gSys.oamBank ^ gSys.oamSwap];
        dma3->dst = OAM;
        dma3->ctl = 0x84000100; /* enable, 32-bit, 0x100 words */
        (void)dma3->ctl;
    }
    else
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)((u8 *)gSys.oam[gSys.oamBank ^ gSys.oamSwap], (u8 *)OAM, 0x400);
    }
    flush_palette_blocks();
    dma_queue_drain();
    ((void (*)(void))gSys.irqCallback)();
    flag_88c_handler_a();
    gSys.vblankCount++;
    gSys.frameCount++;
    REG_IME = 0;
    INTR_CHECK |= IRQ_VBLANK;
    REG_IME = 1;
}


/* Copies every 16-colour palette marked dirty (and allowed by palMask) from the palette shadow
 * gUnk_02000080 to palette RAM, by DMA3 or (cpuCopy) with CpuFastSet, then clears the
 * dirty masks. Bits 0-15 are the BG palettes, bits 16-31 the OBJ palettes. */
void flush_palette_blocks(void)
{
    struct DmaRegs *dma3;
    u32 dirty;
    u8 *src;
    u8 *dst;

    if (gSys.palMask == 0)
        return;
    dirty = ((u32)gSys.objPalDirty << 16) | gSys.bgPalDirty;
    dirty &= gSys.palMask;
    if (gSys.cpuCopy == 0)
    {
        src = gUnk_02000080;
        dst = (u8 *)PLTT;
        if (dirty != 0)
        {
            do
            {
                if ((dirty & 1) != 0)
                {
                    dma3 = (struct DmaRegs *)REG_ADDR_DMA3SAD;
                    dma3->src = (u32)src;
                    dma3->dst = (u32)dst;
                    dma3->ctl = 0x84000008; /* enable, 32-bit, 8 words: one palette */
                    (void)dma3->ctl;
                }
                src += 0x20;
                dst += 0x20;
                dirty >>= 1;
            } while (dirty != 0);
        }
    }
    else
    {
        src = gUnk_02000080;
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
                MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(src, dst, len);
            }
            else
            {
                struct DmaRegs *dma3;

                dma3 = (struct DmaRegs *)REG_ADDR_DMA3SAD;
                dma3->src = (u32)src;
                dma3->dst = (u32)dst;
                dma3->ctl = (len >> 2) | 0x84000000;
                (void)dma3->ctl;
            }
        }
        else if (gSys.cpuCopy)
        {
            cpu_set(src, dst, (len / 2) & 0x1FFFFF);
        }
        else
        {
            struct DmaRegs *dma3;

            dma3 = (struct DmaRegs *)REG_ADDR_DMA3SAD;
            dma3->src = (u32)src;
            dma3->dst = (u32)dst;
            dma3->ctl = (len >> 1) | 0x80000000;
            (void)dma3->ctl;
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
            ((void (*)(u32, void *, u32))gMemRoutines)(value, dst, len);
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
            dma3 = (struct DmaRegs *)REG_ADDR_DMA3SAD;
            dma3->src = (u32)&fill;
            dma3->dst = (u32)dst;
            dma3->ctl = (len >> 1) | 0x81000000;
            (void)dma3->ctl;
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

void sound_bias_off(void);
void sound_bias_on(void);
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
            dma3 = (struct DmaRegs *)REG_ADDR_DMA3SAD;
            if (e->queued == 0)
            {
                dma3->src = e->unk0;
                dma3->dst = e->dst;
                dma3->ctl = e->unkC;
                (void)dma3->ctl;
            }
            else if (e->is32 != 0)
            {
                ((void (*)(u32, u32, u32))gMemRoutines)(e->unk0, e->dst, e->len);
            }
            else
            {
                fp = &fill;
                *fp = e->unk0;
                dma3->src = (u32)fp;
                dma3->dst = e->dst;
                dma3->ctl = e->unkC;
                (void)dma3->ctl;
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
                    MEM_ROUTINE(void (*)(u32, u32, u32), iwram_copy)(e->unk0, e->dst, e->len);
                else
                    cpu_set((void *)e->unk0, (void *)e->dst, e->len / 2);
            }
            else
            {
                if (e->is32 != 0)
                {
                    ((void (*)(u32, u32, u32))gMemRoutines)(e->unk0, e->dst, e->len);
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

    keys = (u16)(gSys.keys[0].held & gSys.keyMask);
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

    rec = (struct KeyRecord *)(gUnk_03000374 + slot * sizeof(struct KeyRecord));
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
 * DMAxCNT_H), sets bit 0 of sysFlags while doing it, then calls sub_081DB79C(0xFC). */
void dma_stop_and_reset(void)
{
    register vu16 *dma asm("r1");
    vu16 *dma3;

    gSys.unk888_0 = 1;
    dma = (vu16 *)REG_ADDR_DMA0SAD;
    dma[5] = dma[5] & 0xC5FF;
    dma[5] = dma[5] & 0x7FFF;
    (void)dma[5];
    dma = (vu16 *)REG_ADDR_DMA1SAD;
    dma[5] = dma[5] & 0xC5FF;
    dma[5] = dma[5] & 0x7FFF;
    (void)dma[5];
    dma = (vu16 *)REG_ADDR_DMA2SAD;
    dma[5] = dma[5] & 0xC5FF;
    dma[5] = dma[5] & 0x7FFF;
    (void)dma[5];
    dma3 = (vu16 *)REG_ADDR_DMA3SAD;
    dma3[5] = dma3[5] & 0xC5FF;
    dma3[5] = dma3[5] & 0x7FFF;
    (void)dma3[5];
    sub_081DB79C(0xFC);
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
    REG_DISPCNT = 0x80;
    *(vu16 *)EWRAM_START = REG_DISPCNT;
    REG_KEYCNT = 0x8304;
    REG_IME = 0;
    ie = REG_IE;
    REG_IE = 0x3000;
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
   (+0x8C4); the other slots are the words of the IRQ handler table gUnk_03000014. A NULL handler becomes irq_nop. */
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
        table = (u32)gUnk_03000014;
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
    u32 t1;
    u32 t2;
    u32 t3;
    u8 tag0;
    u8 tag1;
    u8 tag2;
    u8 tag3;
    register u32 zero asm("r9");

    zero = 0;
    fill = zero;
    heap = (struct HeapBlock *)end;
    top = (u32 *)&gRomBootWords[1];
    start = (u32)heap + 0x200;
    cpu_set(&fill, heap, (((*top - start) << 9) >> 11) | 0x05000000);
    heap->prev = (struct HeapBlock *)zero;
    heap->next = (struct HeapBlock *)zero;
    heap->size = (*top - start) | HEAP_BLOCK_FREE;
    heap->tag[0] = tag0 = HEAP_FREE_TAG[0];
    t1 = HEAP_FREE_TAG[1];
    heap->tag[1] = t1;
    tag1 = t1;
    t2 = HEAP_FREE_TAG[2];
    heap->tag[2] = t2;
    tag2 = t2;
    t3 = HEAP_FREE_TAG[3];
    heap->tag[3] = t3;
    tag3 = t3;
    fill = zero;
    heap2 = (struct HeapBlock *)gUnk_02000C80;
    cpu_set(&fill, heap2, 0x0500FCDE);
    heap2->prev = (struct HeapBlock *)zero;
    heap2->next = (struct HeapBlock *)zero;
    heap2->size = 0x3F378 | HEAP_BLOCK_FREE;
    gUnk_02000C8C[0] = tag0;
    gUnk_02000C8C[1] = tag1;
    gUnk_02000C8C[2] = tag2;
    gUnk_02000C8C[3] = tag3;
}

/* Frees a heap block: marks it free and tags it, then merges it with a free block after it and with one before it, so the pool keeps no two free blocks side by side. */
void heap_free(void *p)
{
    struct HeapBlock *blk;
    struct HeapBlock *prev;
    struct HeapBlock *next;
    struct HeapBlock *after;
    s32 k;

    if (p == 0)
        return;
    blk = (struct HeapBlock *)p - 1;
    prev = blk->prev;
    next = blk->next;
    blk->size = blk->size | HEAP_BLOCK_FREE;
    for (k = 0; k < 4; k++)
        blk->tag[k] = HEAP_FREE_TAG[k];
    if (next != 0 && (next->size & HEAP_BLOCK_FREE) != 0)
    {
        blk->size = blk->size + (next->size & ~1);
        after = next->next;
        blk->next = after;
        if (after != 0)
            after->prev = blk;
    }
    if (prev != 0 && (prev->size & HEAP_BLOCK_FREE) != 0)
    {
        prev->size = prev->size + (blk->size & ~1);
        after = blk->next;
        prev->next = after;
        if (after != 0)
            after->prev = prev;
    }
}

/* Allocates `size` bytes (rounded up to 4) from heap pool `pool` (0: the one at `end`, otherwise
   the one at gUnk_02000C80), first fit: the first free block that is big enough is taken, and split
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
    block = (struct HeapBlock *)gUnk_02000C80;
    if (pool == 0)
        block = (struct HeapBlock *)end;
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


/* Frees a block from heap_alloc / heap_alloc_raw. Thin wrapper around heap_free; kept as its own entry point. */
void heap_free_a(void *block)
{
    heap_free(block);
}

/* Frees the heap block at block (the pointer heap_alloc returned), same as heap_free. */
void heap_free_b(void *block)
{
    heap_free(block);
}

/* Allocates a block of size bytes from pool with heap_alloc_raw. If clear is set, the block is zeroed by a 32-bit CpuSet fill (bit 24 fill, bit 26 word size) of size/4 words. */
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
    m4a_sound_init(gUnk_02000480);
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
            gUnk_02000004 &= 0xFFDF;
            REG_IE &= 0xFFFB;
            REG_IF |= 4;
            REG_IME = 1;
        }
        gSys.vcountMode = mode;
        if (mode == 1)
        {
            set_irq_callback(3, flag_88c_handler_b);
            REG_IME = 0;
            gUnk_02000004 &= 0xFF;
            dispstat = (line << 8) | 0x20;
            gUnk_02000004 = dispstat | gUnk_02000004;
            REG_IE |= 4;
            REG_IF |= 4;
            REG_IME = mode;
            gSys.vcountLine = line;
        }
    }
    gSys.unk88C_0 = 1;
}

/* Once a frame: steps every running fade one frame (the song player's volume, the
 * two slot players' volume and word) and sends the new level to the sound driver.
 * A slot whose volume has faded out to 0 is stopped. */
void update_meter_ramps(void)
{
    if (gSys.songVolRamping)
    {
        gSys.songVolRamping = ramp_step(&gSys.songVol, &gSys.songVolCount,
            gSys.songVolStep, gSys.songVolTarget, gSys.songVolPeriod);
        queue_player_volume(0, gSys.songVol >> 8);
    }
    if (gSys.slot0VolRamping)
    {
        gSys.slot0VolRamping = ramp_step(&gSys.slotVol[0], &gSys.slotVolCount[0],
            gSys.slotVolStep[0], gSys.slotVolTarget[0], gSys.slotVolPeriod[0]);
        queue_player_volume(1, gSys.slotVol[0] >> 8);
        gSys.slotSavedVol[0] = gSys.slotVol[0];
        if (!gSys.slot0VolRamping && gSys.slotSavedVol[0] == 0)
            slot_reset(0);
    }
    if (gSys.slot1VolRamping)
    {
        gSys.slot1VolRamping = ramp_step(&gSys.slotVol[1], &gSys.slotVolCount[1],
            gSys.slotVolStep[1], gSys.slotVolTarget[1], gSys.slotVolPeriod[1]);
        queue_player_volume(2, gSys.slotVol[1] >> 8);
        gSys.slotSavedVol[1] = gSys.slotVol[1];
        if (!gSys.slot1VolRamping && gSys.slotSavedVol[1] == 0)
            slot_reset(1);
    }
    if (gSys.slot0WordRamping)
    {
        gSys.slot0WordRamping = ramp_step(&gSys.slotWord[0], &gSys.slotWordCount[0],
            gSys.slotWordStep[0], gSys.slotWordTarget[0], gSys.slotWordPeriod[0]);
        queue_player_word(1, gSys.slotWord[0] >> 8);
    }
    if (gSys.slot1WordRamping)
    {
        gSys.slot1WordRamping = ramp_step(&gSys.slotWord[1], &gSys.slotWordCount[1],
            gSys.slotWordStep[1], gSys.slotWordTarget[1], gSys.slotWordPeriod[1]);
        queue_player_word(2, gSys.slotWord[1] >> 8);
    }
}

struct FlagBits2
{
    u8 unk0 : 1;
    u8 unk1 : 1;
};

struct BitB0
{
    u8 b0 : 1;
    u8 rest : 7;
};

struct LinkStateBits
{
    u8 b0 : 1;
    u8 b1_3 : 3;
    u8 b4_5 : 2;
    u8 rest : 2;
};

/* The 32-bit serial link state at gUnk_03000D18 (bits: struct LinkStateBits, b1_3 the phase) */
struct SerialLink32
{
    u8 b0 : 1;    /* the link is on (serial_link_enable) */
    u8 phase : 3; /* 1 handshake, 2-4 the packet exchanges, 5 stopping, 6 timed out */
    u8 b4_5 : 2;
    u8 rest : 2;
    u8 filler1[3];
    u32 tx; /* the word being sent */
    u32 rx; /* the word last received */
};

/* The handshake of serial phase 1 at gUnk_03000D30 (cleared as 3 words) */
struct SerialHandshake
{
    u8 side;    /* which half of the 32-bit word is ours */
    u8 filler1;
    u16 count;  /* matched exchanges so far */
    u16 sendA;  /* our half of the next word */
    u16 sendB;  /* the other half: ~ what we got */
    u16 unk8;
    u16 reply;  /* the partner's answer once the count is reached */
};

/* A task's header (the start of its ListNode) as task_insert fills it in */
struct TaskHeader
{
    u8 unk0;
    u8 prio;               /* the list is kept sorted by it, lowest first */
    u16 active : 1;        /* run_tasks only runs active tasks (cleared to pause one) */
    u16 ranThisFrame : 1;  /* set once the task has run this frame */
    s16 unk2_2 : 4;        /* run period: n > 0 runs it n times a frame, n < 0 once every -n frames */
    u16 unk2_6 : 4;        /* run_tasks' counter for unk2_2 */
    u16 depth : 6;         /* the task's position in the list when it was inserted */
    u32 unk4;              /* times run */
    struct TaskData data;
};

struct ListNode
{
    u8 unk0;
    u8 unk1;
    u8 unk2;
    u8 unk3;
    u32 unk4;
    u8 unk8[4];
    struct ListNode *prev;
    struct ListNode *next;
    void *unk14;
    void *desc;
};

/* A decompression job, as handed to table_register (embedded in e.g. struct DispEntry). */
struct UnpackJob
{
    u32 state;      /* UNPACK_* */
    const void *src; /* packed data */
    void *dst;      /* where it unpacks to; also the job's key in the queue */
};

/* UnpackJob.state */
#define UNPACK_DONE    0 /* unpacked */
#define UNPACK_PENDING 1 /* to submit */
#define UNPACK_QUEUED  2 /* waiting in gUnk_03000C88 */

/* Size of the decompression queue gUnk_03000C88 (a ring) */
#define UNPACK_QUEUE_SIZE 32

struct SysArea
{
    u8 filler0[0x0C];
    struct ListNode *listHead;
    struct ListNode *iter;
    struct ListNode *current;
    u8 taskCount;
    u8 filler19[0x88C - 0x19];
    u8 unk88C;
    u8 rampFlags;               /* RAMP_*: the fades in progress */
    u8 filler88E[0x890 - 0x88E];
    /* Levels are 8.8 fixed point: the high byte goes to the sound driver. */
    u16 ramp0Value;             /* player 0 (song) volume */
    u8 ramp0Period;
    u8 unk893;                  /* song fade: frames done (zeroed when the fade starts) */
    u16 ramp0Target;
    u16 ramp0Speed;
    u16 songSlot[2];            /* song playing on players 1 and 2 */
    u16 slot89C[2];             /* volume of players 1 and 2 */
    u16 slot8A0[2];             /* volume to restore when the slot restarts */
    u16 slot8A4[2];             /* word of players 1 and 2 (sound command 8), default 0x4B00 */
    u8 period8A8[2];            /* volume fade: frames it takes */
    u8 unk8AA[2];               /* volume fade: frames done */
    u16 target8AC[2];           /* volume fade: target */
    u16 speed8B0[2];            /* volume fade: step added each frame (signed) */
    u8 period8B4[2];            /* word fade: the same four */
    u8 unk8B6[2];
    u16 target8B8[2];
    u16 speed8BC[2];
};

/* SysArea.rampFlags bits, stepped once a frame by update_meter_ramps */
#define RAMP_SONG_VOL  0x04
#define RAMP_SLOT0_VOL 0x08
#define RAMP_SLOT1_VOL 0x10
#define RAMP_SLOT0_WORD 0x20
#define RAMP_SLOT1_WORD 0x40

#define SYS_AREA ((struct SysArea *)&gSys)

/* The multiplayer serial link (gUnk_03000D0C), set up by serial_link_init. */
struct LinkState
{
    u8 unk0;               /* SIO_MULTI_SD (8) on the parent GBA, 0 on a child */
    u8 unk1;               /* phase (serial_frame): 0 handshake, 1 settling (unk8 counts up to 8), 2 linked */
    u8 unk2;
    u8 unk3;
    u8 unk4;               /* buf1C holds a finished packet (serial_packet_checksum_write) */
    u8 filler5;
    u8 unk6;               /* parent: a transfer was requested (serial_flag6_if_active) */
    u8 unk7;               /* SIOCNT's error bit when the last transfer started */
    u8 unk8;
    u8 unk9;
    u8 unkA;
    u8 unkB;               /* packet counter, written as each packet's first byte */
    u8 filler0C[0x14 - 0x0C];
    u32 unk14;             /* position in buf20, reset when the packets swap */
    u32 unk18;
    u8 *buf1C;             /* packet being built */
    u8 *buf20;             /* packet being sent */
    u32 unk24;
    u32 unk28;
    u8 *recs2C;
    u8 filler30[0x180 - 0x30];
    u32 *code;             /* heap copy of the serial IRQ handlers irq_handler_2 and irq_handler_3 */
    u32 *code2;            /* irq_handler_3's copy inside it: the serial IRQ callback */
};
extern u32 gUnk_03000C6C;
extern u32 gUnk_03000C78;
extern u8 *gUnk_03000D10;
extern const u8 decompress_routine[];
extern const u8 decompress_routine_end[];  /* = sub_0800063C, the end of the routine block */
extern const u8 gDefaultTaskDesc[];
void sub_0800063C(void);
extern void (*gUnk_03000C84)(const void *src, void *dst);   /* decompress function: the RAM copy of decompress_routine, (src, dst) */
extern u8 gUnk_03000D08;    /* unpack queue head: the slot the search for a free one starts at */
extern u8 gUnk_03000C80;    /* number of jobs waiting in the unpack queue */
extern u8 gUnk_03000D18[];
extern u8 gUnk_03000D30[];
void serial_irq_handler(void);
void serial_timeout(void);
void serial_clear_timer(void);
void set_irq_callback(u32 kind, void *cb);
extern struct UnpackJob *gUnk_03000C88[UNPACK_QUEUE_SIZE]; /* unpack queue: jobs waiting to decompress */
void *heap_alloc(u32 size, u32 pool, const u8 *tag, u8 clear);
void heap_free_b(void *p);

void queue_stop_all(void);
void queue_song_stop(void);
void queue_song_play(u32 a, u32 b);
void queue_player_start(u32 a, u32 b);
void queue_player_key_off(u32 a);
void queue_player_enable(u32 a);
void queue_player_volume(u32 a, u32 b);
void queue_player_word(u32 a, u32 b);
u32 sub_0819CB90(void);
s32 active_player_mask(u32 i);
u32 sound_tick(u32 t, u32 b);
void sound_buffer_kick(u32 r);
void sound_dma_flip(u32 t, u32 b);
void sound_dma_reset(void);
u32 slot_bit_test(u32 i);
void slot_reset(u32 idx);
void set_slot_fields(u32 idx, u8 level, u8 period);
void set_ramp0_target(u8 level, u8 period);
u8 move_complete_records(u8 *base);

/* gUnk_03000D10, the link's transfer buffer (0x54 bytes); serial_frame fills in the status bits
   at its start once a frame */
struct LinkBuf
{
    u16 id : 2;        /* SIOCNT's multiplayer ID */
    u16 idValid : 1;   /* id was read */
    u32 recvd : 4;     /* gUnk_03000D0C->unk3 */
    u16 isParent : 1;  /* gUnk_03000D0C->unk0 is SIO_MULTI_SD */
    u32 connected : 4; /* gUnk_03000D0C->unk2 */
    u8 error : 1;      /* gUnk_03000D0C->unk7 */
    u32 badId : 1;
    u16 settled : 1;   /* gUnk_03000D0C->unk8 reached 8 */
    u16 rest : 1;
    u8 send[0x10];    /* copied into each packet */
    u8 recv[4][0x10]; /* the packets received from each GBA (move_complete_records) */
    u8 filler52[2];
};

#define LINK_BUF ((struct LinkBuf *)gUnk_03000D10)

/* REG_SIOCNT in multiplayer mode, with REG_SIOMLT_SEND after it */
struct SioMultiCnt
{
    u16 baudRate : 2;
    u16 si : 1;        /* 0 on the parent GBA */
    u16 sd : 1;        /* 1 once every GBA is ready */
    u16 id : 2;        /* this GBA's multiplayer ID */
    u16 error : 1;
    u16 busy : 1;      /* SIO_START: a transfer is running */
    u16 unused8 : 4;
    u16 mode : 2;
    u16 irqEnable : 1;
    u16 unused15 : 1;
    u16 send;          /* REG_SIOMLT_SEND */
};

struct ListNode *task_insert(struct ListNode *task, u8 prio, u8 *data);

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
                set_slot_fields(slot, (u8)volume, 0);
            }
            gSys.slotWord[slot] = 0x4B00;
        }
    }
    gSys.songSlot[slot] = song;
}

/* Sets the volume of sound player slot `slot` (player slot + 1) to `level`: at once (also as the
   volume to restore) when `frames` is 0, otherwise as a fade over that many frames that
   update_meter_ramps steps (target, period, count reset, per-frame step and its RAMP_SLOTn_VOL flag). */
void set_slot_fields(u32 slot, u8 level, u8 frames)
{
    register u8 period asm("r6") = frames;
    if (period == 0)
    {
        gSys.slotVol[slot] = gSys.slotSavedVol[slot] = level << 8;
        queue_player_volume(slot + 1, level);
    }
    else
    {
        u16 target = level << 8;
        register u32 offset asm("r4");
        register u8 zero asm("r3");
        register u32 sys asm("r5") = (u32)((u8 *)&gSys);
        u32 index = slot * 2;
        u32 base = sys + 0x8AC;
        u16 *fadeTarget = (u16 *)(index + base); /* &SYS_AREA->target8AC[slot] */
        zero = 0;
        *fadeTarget = target;
        offset = 0x8A8;
        base = sys + offset;
        *(u8 *)(slot + base) = period;  /* SYS_AREA->period8A8[slot] */
        offset += 2;
        base = sys + offset;
        *(u8 *)(slot + base) = zero;    /* SYS_AREA->unk8AA[slot], the frames done */
        SYS_AREA->speed8B0[slot] = (target - gSys.slotVol[slot]) / period;
        if (slot == 0)
        {
            u8 flags = SYS_AREA->rampFlags;
            SYS_AREA->rampFlags = flags | RAMP_SLOT0_VOL;
        }
        else
        {
            u8 flags = SYS_AREA->rampFlags;
            SYS_AREA->rampFlags = flags | RAMP_SLOT1_VOL;
        }
    }
}

/* Sets the word of sound player slot `slot` (player slot + 1, sound command 8) to `level`: at once
   when `period` is 0, otherwise as a fade over that many frames that update_meter_ramps steps
   (target, period, count reset, per-frame step and its RAMP_SLOTn_WORD flag), like set_slot_fields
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
        register u8 zero asm("r3");
        u32 sys = (u32)((u8 *)&gSys);
        u32 index = slot * 2;
        u32 base = sys + 0x8B8;
        u16 *fadeTarget = (u16 *)(index + base); /* &SYS_AREA->target8B8[slot] */
        zero = 0;
        *fadeTarget = target;
        base = sys + 0x8B4;
        *(u8 *)(slot + base) = period;  /* SYS_AREA->period8B4[slot] */
        base = sys + 0x8B6;
        *(u8 *)(slot + base) = zero;    /* SYS_AREA->unk8B6[slot], the frames done */
        /* the current word is shifted up once more here, as for player 0's volume */
        SYS_AREA->speed8BC[slot] = (target - (gSys.slotWord[slot] << 8)) / period;
        if (slot == 0)
        {
            u8 flags = SYS_AREA->rampFlags;
            SYS_AREA->rampFlags = flags | RAMP_SLOT0_WORD;
        }
        else
        {
            u8 flags = SYS_AREA->rampFlags;
            SYS_AREA->rampFlags = flags | RAMP_SLOT1_WORD;
        }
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
        {
            int flags = SYS_AREA->rampFlags;
            flags |= RAMP_SONG_VOL;
            SYS_AREA->rampFlags = flags;
        }
        SYS_AREA->ramp0Speed = (target - (gSys.songVol << 8)) / frames;
    }
}

/* Returns 1 while the sound driver has any track playing (the track mask from sub_0819CB90 is non-zero), else 0. */
u32 sound_is_playing(u32 kind)
{
    s32 trackMask = sub_0819CB90();
    return ((u32)(-trackMask) | (u32)trackMask) >> 31;
}

/* Stops every sound: queues the stop-all command for the sound driver (see queue_stop_all). */
void sound_stop_all(void)
{
    queue_stop_all();
}

/* Asks the sound queue to stop the current song. */
void sound_stop_song(u32 song)
{
    queue_song_stop();
}

/* Plays sound or song `id` (queued as a song-play command). `volume` sets the song volume it plays at;
   0xFFFFFFFF keeps the current volume, or uses full volume when the song volume is 0 (silent). */
void set_slot_value(u32 id, s32 volume)
{
    queue_song_play(id, volume);
    if (volume == 0xFFFFFFFF && gSys.songVol != 0)
        return;
    if (gSys.songVol == 0)
        volume = 0xFF;
    set_ramp0_target((u8)volume, 0);
}

/* 1 when the player one above `slot` (bit slot + 1 of active_player_mask) has a playing track, else 0. */
u32 slot_bit_test(u32 slot)
{
    s32 mask = active_player_mask(slot);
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
    set_slot_fields(slot, (u8)volume, frames);
}

/* Sound flag handler: when bit 0 of SYS_AREA->unk88C is set, ticks the sound with that bit and flags,
   then kicks the sound buffer with the result. */
void flag_88c_handler_a(void)
{
    u32 flags = SYS_AREA->unk88C;
    u32 bit = 1 & flags;
    if (bit != 0)
    {
        u32 result = sound_tick(bit, flags);
        sound_buffer_kick(result);
    }
}

/* Sound flag handler: when bit 0 of SYS_AREA->unk88C is set, calls sound_dma_flip with that bit and the flags. */
void flag_88c_handler_b(void)
{
    u32 flags = SYS_AREA->unk88C;
    u32 bit0 = 1 & flags;
    if (bit0 != 0)
    {
        sound_dma_flip(bit0, flags);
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

/* Silences both song players, stops the queued sounds, resets the sound DMA and clears
 * bit 0 of the flag byte at gSys + 0x88C. */
void sound_stop_all_reset(void)
{
    struct Sys *sys;

    queue_player_key_off(0);
    queue_player_key_off(1);
    queue_stop_all();
    sound_dma_reset();
    sys = &gSys;
    sys->unk88C_0 = 0;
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
    return ((s32)num << 8) / den;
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

/* Resets the unpack state: clears gUnk_03000C28, copies the ROM's second boot word (gRomBootWords[1])
 * into gUnk_03000C6C, and sets the unpack mode (gUnk_03000C78) back to 0, so jobs decompress at once. */
void reset_state_0c28(void)
{
    u32 *dst;
    const u8 *romWord;
    gUnk_03000C28 = 0;
    dst = &gUnk_03000C6C;
    romWord = (const u8 *)gRomBootWords + 4;
    *dst = *(const u32 *)romWord;
    gUnk_03000C78 = 0;
}

/* Submits a decompression job. When jobs are queued (gUnk_03000C78), a job not queued yet goes into
   the first free slot of the unpack queue from its head on and 1 is returned; a job for the same dst
   already waiting, or a full queue, leaves it out. Otherwise the job is decompressed at once. */
u32 table_register(struct UnpackJob *job)
{
    if (gUnk_03000C78 == (u32)sub_0800063C)
    {
        if (job->state <= UNPACK_PENDING)
        {
            s32 slot = gUnk_03000D08;
            s32 tries = 0;
            register struct UnpackJob **queue asm("r1") = gUnk_03000C88;
            do
            {
                struct UnpackJob *queued = queue[slot];
                if (queued == NULL)
                    goto found;
                if (queued->dst == job->dst)
                    break; /* already waiting */
                if (queue[slot] == NULL)
                {
                found:
                    {
                        u32 addr = slot * sizeof(*queue);
                        addr += (u32)queue;
                        *(struct UnpackJob **)addr = job;
                    }
                    job->state = UNPACK_QUEUED;
                    gUnk_03000C80++;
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
        gUnk_03000C84(job->src, job->dst);
        job->state = UNPACK_DONE;
    }
    return 0;
}

/* Reads a packed length: the top 2 bits of the first byte say how many extra bytes follow
 * (6 low bits, then 8 bits per extra byte, little-endian). Returns the length plus one. */
u32 read_varlen_plus1(u8 *src)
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
    }
    while ((--count) != 0);
  }
  value += 1;
  return value;
}

/* Copies the RAM decompress routine (decompress_routine .. decompress_routine_end) into a heap buffer, makes
   gUnk_03000C84 point at it, and sets up the unpack queue: gUnk_03000C78 is the queue mode (sub_0800063C),
   the queue head and job count start at 0. */
void load_rom_table(void)
{
    s32 len = (u32)decompress_routine_end;
    u8 *buf;
    len -= (u32)decompress_routine;
    buf = heap_alloc(len, 0, gHeapTags + 0x48, 0);
    gUnk_03000C84 = (void (*)(const void *, void *))buf;
    if (len < 0)
        len += 3;
    cpu_set(decompress_routine, buf, ((((u32)len) << 9) >> 11) | 0x04000000);
    gUnk_03000C78 = (u32)sub_0800063C;
    gUnk_03000D08 = 0;
    gUnk_03000C80 = 0;
}

/* Links `task` into the system's task list, which is kept sorted by priority (lowest first; a task
   goes after the ones of its own priority), and sets up its header: priority, active and
   ran-this-frame set, its position in the list, the task running now as its parent (unk14), and
   the 4 bytes of `data`. Returns the task. */
struct ListNode *task_insert(struct ListNode *task, u8 prio, u8 *data)
{
    struct ListNode *node;
    u32 position;
    s32 j;

    task->desc = (void *)gDefaultTaskDesc;
    position = 0;
    node = gSys.listHead;
    if (node == 0)
    {
        /* the list is empty */
        gSys.listHead = task;
        task->prev = 0;
        task->next = 0;
    }
    else
    {
        for (;;)
        {
            /* unk1 is the node's priority: insert before the first node with a higher one */
            if (node->unk1 > prio)
            {
                if (node->prev == 0)
                {
                    gSys.listHead = task;
                    task->prev = 0;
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
            if (node->next == 0)
            {
                /* append at the end */
                node->next = task;
                task->prev = node;
                task->next = 0;
                position++;
                goto done;
            }
            node = node->next;
            position++;
        }
    }
done:
    task->unk14 = gSys.current;
    ((struct TaskHeader *)task)->depth = position;
    ((struct TaskHeader *)task)->unk0 = 0;
    ((struct TaskHeader *)task)->prio = prio;
    ((struct TaskHeader *)task)->active = 1;
    ((struct TaskHeader *)task)->ranThisFrame = 1;
    ((struct TaskHeader *)task)->unk2_2 = 1;
    ((struct TaskHeader *)task)->unk2_6 = 0;
    ((struct TaskHeader *)task)->unk4 = 0;
    for (j = 0; j < 4; j++)
        task->unk8[j] = data[j];
    gSys.taskCount++;
    return task;
}

/* Runs every active task once per frame, in list order, repeating passes while any task still has
 * frames left to run in this frame. A task with the 0x8 flag in its period runs every -period frames
 * and is marked done after its turn; then the frame's ranThisFrame marks and counters are reset. */
void run_tasks(void)
{
    struct ListNode *task;
    struct TaskDesc *desc;
    u32 done;
    s32 period;
    struct ListNode *node;

    if (gSys.listHead != NULL)
    {
        do
        {
            done = TRUE;
            for (task = gSys.listHead; task != NULL; task = gSys.iter)
            {
                gSys.iter = task->next;
                gSys.current = task;
                if (((struct TaskHeader *)task)->active)
                {
                    if (!((struct TaskHeader *)task)->ranThisFrame)
                    {
                        period = ((struct TaskHeader *)task)->unk2_2;
                        if (period & 8)
                        {
                            if (++((struct TaskHeader *)task)->unk2_6 >= -period)
                            {
                                desc = task->desc;
                                desc->run((u8 *)task + desc->thisOffset);
                                ((struct TaskHeader *)task)->unk2_6 = 0;
                            }
                            if (gSys.current != NULL)
                            {
                                ((struct TaskHeader *)task)->unk4++;
                                ((struct TaskHeader *)task)->ranThisFrame = 1;
                            }
                        }
                        else
                        {
                            desc = task->desc;
                            desc->run((u8 *)task + desc->thisOffset);
                            if (gSys.current != NULL)
                            {
                                ((struct TaskHeader *)task)->unk4++;
                                if (++((struct TaskHeader *)task)->unk2_6 >= ((struct TaskHeader *)task)->unk2_2)
                                    ((struct TaskHeader *)task)->ranThisFrame = 1;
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
        ((struct TaskHeader *)node)->ranThisFrame = 0;
        if (!(((struct TaskHeader *)node)->unk2_2 & 8))
            ((struct TaskHeader *)node)->unk2_6 = 0;
    }
}

/* Returns 1 if task is in the task list (SysArea.listHead), 0 if not. */
u32 task_is_linked(struct ListNode *task)
{
    struct ListNode *node = gSys.listHead;
    if (node != 0)
    {
        do
        {
            if (node == task)
                return 1;
            node = node->next;
        } while (node != 0);
    }
    return 0;
}

/* Resumes every task in the list: sets both of its flag bits (the active bit and the ran-this-frame bit),
 * the same as set_flags_2_3 does for one task. */
void obj_list_set_flags_3(void)
{
    struct ListNode *task = gSys.listHead;
    if (task != 0)
    {
        do
        {
            int flags = task->unk2;
            flags |= 1;
            flags |= 2;
            task->unk2 = flags;
            task = task->next;
        } while (task != 0);
    }
}

/* Pauses every task whose priority is neither 0 nor 0xFF: clears its active bit and sets its
 * ran-this-frame bit, so run_tasks skips it (the same bits set_flag_2_2 writes). */
void obj_list_update_flags(void)
{
    struct ListNode *task = gSys.listHead;

    for (; task != 0; task = task->next)
    {
        if (((struct TaskHeader *)task)->prio != 0 && ((struct TaskHeader *)task)->prio != 0xFF)
        {
            ((struct FlagBits2 *)&task->unk2)->unk0 = 0;
            ((struct FlagBits2 *)&task->unk2)->unk1 = 1;
        }
    }
}

/* Resumes a task: sets its active bit (1) and its ran-this-frame bit (2) in the flag byte at offset 2 of the task header. */
void set_flags_2_3(u8 *task)
{
    int flags = task[2];
    flags |= 1;
    flags |= 2;
    task[2] = flags;
}

/* Pauses a task: clears its active bit and sets its ran-this-frame bit, so run_tasks skips it
   (set_flags_2_3 sets both bits and resumes it from the next frame). */
void set_flag_2_2(u8 *p)
{
    struct TaskHeader *task = (struct TaskHeader *)p;

    task->active = 0;
    task->ranThisFrame = 1;
}

/* Unlinks a task from the task list: its desc goes back to the default, the list head, iter and
   current pointers are fixed up and the count drops. The task is freed when flags bit 0 is set. */
void task_remove(struct ListNode *task, u32 flags)
{
    task->desc = (void *)gDefaultTaskDesc;
    if (task->next != 0)
        task->next->prev = task->prev;
    if (task->prev == 0)
        gSys.listHead = task->next;
    else
        task->prev->next = task->next;
    gSys.taskCount--;
    if (gSys.current == task)
        gSys.current = 0;
    if (gSys.iter == task)
        gSys.iter = task->next;
    if ((flags & 1) != 0)
        heap_free_b(task);
}

extern u8 irq_handler_2[];
extern u8 irq_handler_2_end[];  /* = irq_handler_3: the end of the first handler's code */
extern u8 irq_handler_3[];
extern u8 gUnk_08000530[];      /* the end of irq_handler_3's code */
void *heap_alloc2(u32 size, u32 pool, const u8 *tag, u8 clear);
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
    REG_IE = REG_IE & (u16)~IRQ_TIMER3;
    REG_IF = REG_IF | IRQ_TIMER3;
    REG_IME = 1;
    REG_IME = 0;
    REG_IE = REG_IE & (u16)~IRQ_SERIAL;
    REG_IF = REG_IF | IRQ_SERIAL;
    REG_IME = 1;
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE | SIO_115200_BPS;
    gUnk_03000D0C = heap_alloc2(0x188, 0, (const u8 *)0x081DE8A8, 0); /* gHeapTags + 0x50 */
    zero = 0;
    cpu_set(&zero, gUnk_03000D0C, 0x05000062);
    gUnk_03000D10 = heap_alloc2(0x54, 0, (const u8 *)0x081DE8AC, 0); /* gHeapTags + 0x54 */
    zero = 0;
    cpu_set(&zero, gUnk_03000D10, 0x05000015);
    code = &gUnk_03000D0C->code;
    size1 = (u32)irq_handler_2_end - (u32)irq_handler_2;
    size2 = (u32)gUnk_08000530 - (u32)irq_handler_3;
    *code = heap_alloc((size1 + size2) / 4 * 4, 0, (const u8 *)0x081DE8B4, 0); /* gHeapTags + 0x5C */
    gUnk_03000D0C->code2 = gUnk_03000D0C->code + size1 / 4;
    cpu_set(irq_handler_2, gUnk_03000D0C->code, ((size1 / 4) & 0x1FFFFF) | 0x4000000);
    cpu_set(irq_handler_3, gUnk_03000D0C->code2, ((size2 / 4) & 0x1FFFFF) | 0x4000000);
    gUnk_03000D0C->unk14 = 0x17;
    gUnk_03000D0C->unk18 = 0x17;
    gUnk_03000D0C->buf1C = (u8 *)gUnk_03000D0C + 0x30;
    gUnk_03000D0C->buf20 = (u8 *)gUnk_03000D0C + 0x48;
    gUnk_03000D0C->unk24 = (u32)gUnk_03000D0C + 0x60;
    gUnk_03000D0C->unk28 = (u32)gUnk_03000D0C + 0xC0;
    gUnk_03000D0C->recs2C = (u8 *)gUnk_03000D0C + 0x120;
    set_irq_callback(1, gUnk_03000D0C->code2);
    REG_IME = 0;
    REG_IE = REG_IE | IRQ_SERIAL;
    REG_IF = REG_IF | IRQ_SERIAL;
    REG_IME = 1;
}

void heap_free(void *p);
/* Tears down the serial link serial_link_init set up: masks and acknowledges the timer 3 and serial
   IRQs, leaves SIO idle in multiplayer mode at 115200 bps, stops timer 3 (reload 0xABFB), frees the
   link state (and its buffer at +0x180) and the transfer buffer, and clears bit 7 of the system's
   link mode byte (gSys + 0x888). */
void serial_link_shutdown(void)
{
    REG_IME = 0;
    REG_IE = REG_IE & (u16)~IRQ_TIMER3;
    REG_IF = REG_IF | IRQ_TIMER3;
    REG_IME = 1;
    REG_IME = 0;
    REG_IE = REG_IE & (u16)~IRQ_SERIAL;
    REG_IF = REG_IF | IRQ_SERIAL;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT = SIO_MULTI_MODE | SIO_115200_BPS;
    REG_TM3CNT = 0xABFB; /* timer off (control 0), reload 0xABFB */
    REG_IME = 1;
    heap_free(gUnk_03000D10);
    heap_free(*(void **)((u8 *)gUnk_03000D0C + 0x180));
    heap_free(gUnk_03000D0C);
    REG_IME = 0;
    gUnk_03000D0C = 0;
    gUnk_03000D10 = 0;
    gSys.waitIntr = 0;
    REG_IME = 1;
}

/*
 * Runs the multiplayer link once a frame. Phase 0 is the handshake (on the parent, once every GBA is
 * ready, it switches to the serial IRQ and timer 3 and marks itself parent); phase 1 counts the link
 * settling (unk8 up to 8) before phase 2, where packets are exchanged. Then it publishes the link's
 * status into the transfer buffer (LINK_BUF) and keeps the link-status bit in gSys[0x888] up to date.
 */
void serial_frame(void)
{
    struct LinkState *link = gUnk_03000D0C;
    struct SioMultiCnt sio;

    if (link == NULL)
        return;
    sio = *(struct SioMultiCnt *)REG_ADDR_SIOCNT;
    switch (link->unk1)
    {
    case 0:
        if (link->unk18 == 0x17)
        {
            if (!sio.sd || sio.busy)
                break;
            if (!sio.si)
            {
                REG_IME = 0;
                REG_IE = REG_IE & (u16)~IRQ_SERIAL;
                REG_IF = REG_IF | IRQ_SERIAL;
                REG_IME = 1;
                set_irq_callback(0, *(void **)((u8 *)link + 0x184));
                REG_TM3CNT = 0xABFB;
                REG_IME = 0;
                REG_IE = REG_IE | IRQ_TIMER3;
                REG_IF = REG_IF | IRQ_TIMER3;
                REG_IME = 1;
                gUnk_03000D0C->unk0 = 8;
            }
        }
        gUnk_03000D0C->unk1 = 1;
    case 1:
        if (gUnk_03000D0C->unk2 != 0)
        {
            if (gUnk_03000D0C->unk8 < 8)
                gUnk_03000D0C->unk8++;
            else
                gUnk_03000D0C->unk1 = 2;
        }
    case 2:
        move_complete_records(gUnk_03000D10 + 0x12);
        break;
    }
    gUnk_03000D0C->unkB++;
    LINK_BUF->recvd = gUnk_03000D0C->unk3;
    LINK_BUF->isParent = gUnk_03000D0C->unk0 == 8;
    LINK_BUF->connected = gUnk_03000D0C->unk2;
    LINK_BUF->error = gUnk_03000D0C->unk7 != 0;
    LINK_BUF->badId = sio.id > 3;
    LINK_BUF->settled = gUnk_03000D0C->unk8 >> 3;
    if ((((u8)LINK_BUF->connected ^ 1) & 1) || LINK_BUF->isParent)
        gSys.waitIntr = 0;
    else
        gSys.waitIntr = 1;
    if (!LINK_BUF->idValid && ((u8)LINK_BUF->connected & 1))
    {
        LINK_BUF->id = ((*(vu32 *)REG_ADDR_SIOCNT) << 26) >> 30;
        LINK_BUF->idValid = 1;
    }
}

/* Builds the outgoing packet in buf1C: the packet counter, the link status byte (connected ^ received
 * bits), the transfer buffer copied in behind them, and a checksum halfword that makes the packet's ten
 * halfwords sum to 0xFFF3, which is what move_complete_records checks. Then marks the packet finished (unk4). */
void serial_packet_checksum_write(void)
{
    u8 *packet;
    u8 counter;
    u16 *words;
    u32 sum;
    s32 i;
    u16 zero;

    packet = gUnk_03000D0C->buf1C;
    counter = gUnk_03000D0C->unkB;
    zero = 0;
    packet[0] = counter;
    gUnk_03000D0C->buf1C[1] = gUnk_03000D0C->unk2 ^ gUnk_03000D0C->unk3;
    {
        struct LinkState *state = gUnk_03000D0C;
        ((u16 *)state->buf1C)[1] = zero;
        cpu_set(gUnk_03000D10 + 2, *(u8 *volatile *)&state->buf1C + 4, 0x04000004);
    }
    words = (u16 *)gUnk_03000D0C->buf1C;
    sum = 0;
    for (i = 0; i < 10; i++)
        sum += words[i];
    words[1] = ~sum - 12;
    gUnk_03000D0C->unk4 = 1;
}

/*
 * Once per frame while the serial link is open: if the link reports ready (the call at +0x180), looks at its 4
 * receive records (24 bytes each). A record whose 10 halfwords sum to 0xFFF3 is complete: its 16 data bytes are
 * copied to base + i * 16 and its bit is set in unk3. Every record's data is then cleared, and unk3 is also
 * OR-ed into unk2. Returns unk3, the records that arrived this round.
 */
u8 move_complete_records(u8 *base)
{
    s32 recIdx;
    s32 word;
    u16 *rec;
    u32 sum;
    u32 zeroWord;
    u8 ready;

    ready = (*(u8 (**)(void))((u8 *)gUnk_03000D0C + 0x180))();
    gUnk_03000D0C->unk3 = 0;
    if (ready)
    {
        for (recIdx = 0; recIdx < 4; recIdx++)
        {
            rec = (u16 *)(gUnk_03000D0C->recs2C + recIdx * 24);
            sum = 0;
            for (word = 0; word < 10; word++)
                sum += rec[word];
            if ((s16)sum == -13)
            {
                cpu_set(rec + 2, base + recIdx * 16, 0x04000004);
                gUnk_03000D0C->unk3 |= 1 << recIdx;
            }
            zeroWord = 0;
            cpu_set(&zeroWord, rec + 2, 0x05000004);
        }
    }
    gUnk_03000D0C->unk2 |= gUnk_03000D0C->unk3;
    return gUnk_03000D0C->unk3;
}

/* Once a frame, while a serial link is open. The parent, once past the handshake and asked to send,
 * starts the next transfer: swaps the receive buffers, swaps in the newly built packet if there is
 * one, notes SIOCNT's error bit, sends the 0xFEFE sync word and starts timer 3 to clock the rest.
 * A child instead sets the serial bit of the BIOS IntrWait flags if unk9 is clear, then clears unk9. */
void serial_link_update(void)
{
    struct LinkState *link = gUnk_03000D0C;
    if (link != 0)
    {
        u32 isParent = link->unk0;
        if (isParent != 0)
        {
            if (link->unk1 != 0 && link->unk6 != 0)
            {
                u32 recv;
                u8 *packet;
                vu16 *sio;
                u32 sync;
                link->unk18 = 0xFFFFFFFE;
                recv = link->unk28;
                link->unk28 = link->unk24;
                link->unk24 = recv;
                if (link->unk4 != 0)
                {
                    packet = link->buf20;
                    link->buf20 = link->buf1C;
                    link->buf1C = packet;
                    link->unk4 = 0;
                    gUnk_03000D0C->unk14 = 0;
                }
                gUnk_03000D0C->unk7 = ((*(vu32 *)REG_ADDR_SIOCNT) << 25) >> 31; /* SIOCNT bit 6: error */
                sio = (vu16 *)REG_ADDR_SIOCNT;
                sync = 0xFEFE;
                sio[1] = sync;                 /* REG_SIOMLT_SEND */
                sio[0] = sio[0] | SIO_START;
                REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE;
            }
        }
        else
        {
            if (link->unk9 == 0)
            {
                REG_IME = isParent;
                *(vu16 *)0x03007FF8 = *(vu16 *)0x03007FF8 | IRQ_SERIAL; /* INTR_CHECK, BIOS IntrWait flags */
                REG_IME = 1;
            }
            gUnk_03000D0C->unk9 = isParent;
        }
    }
}

/* On the parent GBA (unk0 is SIO_MULTI_SD), asks for a serial transfer by setting unk6 of the link state. */
void serial_flag6_if_active(void)
{
    if (gUnk_03000D0C->unk0)
    {
        gUnk_03000D0C->unk6 = 1;
    }
}

extern const u8 gObjHandler[];
extern const u8 gObjInitBgPalette[];
extern const u8 gObjInitBgTiles[];
extern const u8 gScreenMapObjInit[];
extern u16 gUnk_02000050[];
extern u16 gUnk_02000054;
void cpu_fast_set(const void *src, void *dst, u32 control);
u32 dma_copy_or_queue(const void *src, void *dst, u32 len, u32 unit, u32 flags);
void frame_update(void);

/* Sets up a full-screen picture object: links it into the task list, resets its
 * graphics fields, copies the background palette, tiles and screen map into VRAM,
 * sets the sys flag mask, and writes the BG shadow registers (gUnk_02000050/54)
 * for the picture. */
struct ListNode *obj_init_gfx(struct ListNode *obj, u8 kind, u8 *taskData, void *data)
{
  struct Sys *sys;
  struct GfxObj *gfx;
  u32 mask;
  u32 flags;
  int zero;
  task_insert(obj, kind, taskData);
  gfx = (struct GfxObj *) obj;
  gfx->handler = (void *) gObjHandler;
  sys = &gSys;
  sys->resetCombo = 0;
  gfx->unk1C = 0x10;
  gfx->data2C = data;
  gfx->unk1E = 0;
  gfx->unk20 = 0;
  gfx->unk24 = 0;
  zero = 0;
  gfx->unk28 = zero;
  cpu_fast_set(gObjInitBgPalette, gUnk_02000080, 0x80);
  dma_copy_or_queue((void *) gObjInitBgTiles, (void *) 0x06008000, 0x4000, 0x20, 0);
  dma_copy_or_queue((void *) gScreenMapObjInit, (void *) 0x06000000, 0x500, 0x20, 0);
  flags = sys->palMask;
  sys->palMask = flags | (mask = 0xFFFF);
  sys->bgPalDirty = mask | (sys->bgPalDirty);
  frame_update();
  {
    register u16 *shadow asm("r1");
    gUnk_02000050[0] = 0xBF;
    gUnk_02000054 = 0x10;
    shadow = (u16 *) (((u8 *) shadow) - 0x48);
    *shadow = 0x88;
    shadow = (u16 *) (((u8 *) shadow) - 8);
    *shadow = 0x140;
  }
  return obj;
}

void task_remove(struct ListNode *task, u32 flags);
/* The task that shows the full-screen picture obj_init_gfx loads (it sets BLDCNT to brighten and
   BLDY to 16, so the screen starts white). */
struct AnimObj
{
    u8 state;           /* a PICTURE_* state */
    u8 filler1[3];
    u32 counter;        /* task header word, cleared by task_insert */
    u8 filler8[0x18 - 0x8];
    void *handler;
    s8 timer;           /* frames left in the current state */
    u8 filler1D;
    u16 keys;           /* d-pad keys held this frame */
    u16 prevKeys;
    u8 filler22[2];
    u32 dpadPressTime;      /* counter when all four directions were last pressed together */
    u32 prevDpadPressTime;
    void (*onDone)(void);   /* runs once the picture has faded out */
};

enum
{
    PICTURE_FADE_IN,  /* BLDY 16 -> 0 */
    PICTURE_HOLD,     /* 50 frames */
    PICTURE_FADE_OUT, /* BLDY 0 -> 16 */
};

/*
 * Runs the picture task once a frame: fades the picture in from white, holds it 50 frames and fades
 * it back to white through the BLDY shadow (gUnk_02000054), then clears the DISPCNT and BLDCNT
 * shadows, removes the task and calls onDone. Meanwhile, pressing all four d-pad directions at once
 * twice within 3 ticks (which a real d-pad can't do) switches the system's link mode to 1.
 */
void anim_state_step(struct AnimObj *task)
{
    u16 old;
    register u32 keys asm("r0");
    u32 lastPress;
    u32 now;

    switch (task->state)
    {
    case PICTURE_FADE_IN:
    {
        s32 t;

        task->timer--;
        gUnk_02000054 = task->timer;
        t = task->timer;
        if (t == 0)
        {
            task->timer = 50;
            task->state++;
        }
        break;
    }
    case PICTURE_HOLD:
        task->timer--;
        if (task->timer == 0)
        {
            task->timer = 16;
            task->state++;
        }
        break;
    case PICTURE_FADE_OUT:
    {
        s32 t;

        task->timer--;
        gUnk_02000054 = 16 - task->timer;
        t = task->timer;
        if (t == 0)
        {
            if (task != NULL)
            {
                struct Sys *sys;
                task->handler = (void *)gObjHandler;
                sys = &gSys;
                sys->resetCombo = 1; /* SysBits88A.bit3 */
                *(vu16 *)&REG_BUF_DISPCNT = 0;
                *(vu16 *)&REG_BUF_BLDCNT = 0;
                task_remove((struct ListNode *)task, 3);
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
        now = task->counter;
        task->dpadPressTime = now;
        if (lastPress != 0 && now - lastPress <= 3)
        {
            struct Sys *sys = &gSys;
            sys->linkMode = 1;
            ((struct LinkStateBits *)gUnk_03000D18)->b1_3 = 0;
        }
    }
}

/* Starts the serial link when the system's link mode (gSys + 0x888, bits 1-2) is 1: resets the
   link state (gUnk_03000D18), puts SIO in 32-bit normal mode with its IRQ on and an external
   clock, installs serial_irq_handler and serial_timeout as the serial and timer 3 handlers,
   clears the 3-word buffer at gUnk_03000D30, starts a transfer and runs timer 3 as the timeout
   (reload 0x8000, 64-cycle ticks, IRQ on). */
void serial_link_enable(void)
{
    struct Sys *base = &gSys;
    u32 zero;

    if (base->linkMode == 1)
    {
        serial_clear_timer();
        ((struct LinkStateBits *)gUnk_03000D18)->b4_5 = 0;
        ((struct LinkStateBits *)gUnk_03000D18)->rest = 0;
        ((struct LinkStateBits *)gUnk_03000D18)->b0 = 1;
        // both IRQs off and acknowledged while the link is set up
        REG_IME = 0;
        REG_IE = REG_IE & (u16)~IRQ_TIMER3;
        REG_IF = REG_IF | IRQ_TIMER3;
        REG_IME = 1;
        REG_IME = 0;
        REG_IE = REG_IE & (u16)~IRQ_SERIAL;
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
        ((struct LinkStateBits *)gUnk_03000D18)->b1_3 = 1;
        zero = 0;
        cpu_set(&zero, gUnk_03000D30, 0x05000003); // fill 3 words with 0
        REG_IME = 0;
        REG_SIOCNT = REG_SIOCNT | SIO_START;
        REG_IME = 1;
        REG_TM3CNT_L = 0x8000;
        REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE | TIMER_64CLK;
    }
}

/* Stops the serial link started by serial_link_enable (when the link mode, gSys + 0x888 bits 1-2,
   is 1): clears the link state bits, turns the timer 3 and serial IRQs off and acknowledges them,
   puts SIO back in multiplayer mode and stops timer 3 (reload 0x8000, control 0). */
void serial_link_disable(void)
{
    struct Sys *base = &gSys;

    if (base->linkMode == 1)
    {
        ((struct LinkStateBits *)gUnk_03000D18)->b0 = 0;
        ((struct LinkStateBits *)gUnk_03000D18)->b1_3 = 0;
        ((struct LinkStateBits *)gUnk_03000D18)->b4_5 = 0;
        REG_IME = 0;
        REG_IE = REG_IE & (u16)~IRQ_TIMER3;
        REG_IF = REG_IF | IRQ_TIMER3;
        REG_IME = 1;
        REG_IME = 0;
        REG_IE = REG_IE & (u16)~IRQ_SERIAL;
        REG_IF = REG_IF | IRQ_SERIAL;
        REG_IME = 1;
        REG_IME = 0;
        REG_SIOCNT = SIO_MULTI_MODE;
        REG_TM3CNT = 0x8000; /* TM3CNT_L (reload) = 0x8000, TM3CNT_H = 0: timer off */
        REG_IME = 1;
    }
}

u32 serial_check_packet(u8 kind);
u32 serial_make_packet(u8 kind, u32 unused1, u32 unused2, u32 packet);
void serial_irq_handler(void)
{
    u32 mine;
    u32 other;
    u32 last;
    u32 zero;
    u16 send;

    ((struct SerialLink32 *)gUnk_03000D18)->rx = REG_SIODATA32;
    REG_TM3CNT_H = 0;
    REG_TM3CNT_L = 0x8000;
    switch (((struct SerialLink32 *)gUnk_03000D18)->phase)
    {
    case 1:
        other = REG_SIODATA32;
        do
        {
            mine = (other << (((struct SerialHandshake *)gUnk_03000D30)->side * 16)) >> 16;
        } while (0);
        other = (other << ((1 - ((struct SerialHandshake *)gUnk_03000D30)->side) * 16)) >> 16;
        if (((struct SerialHandshake *)gUnk_03000D30)->reply == 0)
        {
            last = ((struct SerialHandshake *)gUnk_03000D30)->sendB;
            if (mine == (u16)last)
            {
                if (((struct SerialHandshake *)gUnk_03000D30)->count <= 3)
                {
                    if (mine == (u16)~((struct SerialHandshake *)gUnk_03000D30)->sendA
                        && other == (u16)~last)
                        ((struct SerialHandshake *)gUnk_03000D30)->count++;
                }
                else
                {
                    ((struct SerialHandshake *)gUnk_03000D30)->reply = other;
                    if (other == 0x8002)
                    {
                        ((struct SerialLink32 *)gUnk_03000D18)->phase = 2;
                        ((struct SerialLink32 *)gUnk_03000D18)->tx = ((u32 (*)(u8))serial_make_packet)(((struct SerialLink32 *)gUnk_03000D18)->phase);
                        REG_SIODATA32 = ((struct SerialLink32 *)gUnk_03000D18)->tx;
                        ((struct SerialHandshake *)gUnk_03000D30)->count = 0;
                        break;
                    }
                    ((struct SerialHandshake *)gUnk_03000D30)->reply = 0;
                    ((struct SerialHandshake *)gUnk_03000D30)->count = 0;
                }
            }
            else
            {
                ((struct SerialHandshake *)gUnk_03000D30)->count = 0;
            }
        }
        if (((struct SerialHandshake *)gUnk_03000D30)->count <= 3)
            send = ((const u16 *)(gHeapTags + 0x64))[((struct SerialHandshake *)gUnk_03000D30)->count];
        else
            send = 0x8000;
        ((struct SerialHandshake *)gUnk_03000D30)->sendA = send;
        ((struct SerialHandshake *)gUnk_03000D30)->sendB = ~other;
        REG_SIODATA32 = (((struct SerialHandshake *)gUnk_03000D30)->sendA << ((1 - ((struct SerialHandshake *)gUnk_03000D30)->side) * 16))
                      + (((struct SerialHandshake *)gUnk_03000D30)->sendB << (((struct SerialHandshake *)gUnk_03000D30)->side * 16));
        break;
    case 2:
        if (serial_check_packet(((struct SerialLink32 *)gUnk_03000D18)->phase))
        {
            ((struct SerialHandshake *)gUnk_03000D30)->count = 0;
            zero = 0;
            cpu_set(&zero, gUnk_03000D30, 0x05000003);
            ((struct SerialLink32 *)gUnk_03000D18)->phase = 1;
        }
        else
        {
            ((struct SerialLink32 *)gUnk_03000D18)->phase = 3;
        }
        if (!((struct SerialLink32 *)gUnk_03000D18)->b0)
            ((struct SerialLink32 *)gUnk_03000D18)->phase = 5;
        ((struct SerialLink32 *)gUnk_03000D18)->tx = ((u32 (*)(u8))serial_make_packet)(((struct SerialLink32 *)gUnk_03000D18)->phase);
        REG_SIODATA32 = ((struct SerialLink32 *)gUnk_03000D18)->tx;
        break;
    case 3:
        if (serial_check_packet(((struct SerialLink32 *)gUnk_03000D18)->phase))
        {
            ((struct SerialHandshake *)gUnk_03000D30)->count = 0;
            zero = 0;
            cpu_set(&zero, gUnk_03000D30, 0x05000003);
            ((struct SerialLink32 *)gUnk_03000D18)->phase = 1;
        }
        else
        {
            ((struct SerialLink32 *)gUnk_03000D18)->phase = 4;
        }
        if (!((struct SerialLink32 *)gUnk_03000D18)->b0)
            ((struct SerialLink32 *)gUnk_03000D18)->phase = 5;
        ((struct SerialLink32 *)gUnk_03000D18)->tx = ((u32 (*)(u8))serial_make_packet)(((struct SerialLink32 *)gUnk_03000D18)->phase);
        REG_SIODATA32 = ((struct SerialLink32 *)gUnk_03000D18)->tx;
        break;
    case 4:
        if (serial_check_packet(((struct SerialLink32 *)gUnk_03000D18)->phase))
        {
            ((struct SerialHandshake *)gUnk_03000D30)->count = 0;
            zero = 0;
            cpu_set(&zero, gUnk_03000D30, 0x05000003);
            ((struct SerialLink32 *)gUnk_03000D18)->phase = 1;
        }
        if (!((struct SerialLink32 *)gUnk_03000D18)->b0)
            ((struct SerialLink32 *)gUnk_03000D18)->phase = 5;
        ((struct SerialLink32 *)gUnk_03000D18)->tx = ((u32 (*)(u8))serial_make_packet)(((struct SerialLink32 *)gUnk_03000D18)->phase);
        REG_SIODATA32 = ((struct SerialLink32 *)gUnk_03000D18)->tx;
        break;
    case 5:
    case 6:
    default:
        REG_IME = 0;
        REG_IE &= 0xFF7F;
        REG_IME = 1;
        return;
    }
    REG_SIOCNT |= SIO_START;
    REG_TM3CNT_H = TIMER_ENABLE | TIMER_IRQ_ENABLE | TIMER_64CLK;
}

u8 serial_rx_error(void);
/* Checks the packet just received in link phase `phase` (2-4). It must pass serial_rx_error and
 * carry the type that phase expects: type 1 in phase 2 (which keeps the packet's bit 0 in regs[3]),
 * type 2 in phase 3 with that same bit, type 3 in phase 4. Returns 0 when it is good, else 1. */
u32 serial_check_packet(u8 phase)
{
    u32 *regs = (u32 *)&gUnk_03000D18;
    u32 rxType = regs[2] >> 28;

    if (serial_rx_error() != 0)
        return 1;

    switch (phase)
    {
    case 2:
        regs[3] = ((regs[2] & 0xFFFFFFF) >> 4) & 1;
        if (rxType == 1)
            goto ok;
        return 1;
    case 3:
        if (rxType == 2 && regs[3] == ((regs[2] & 0xFFFFFFF) >> 4))
            goto ok;
        return 1;
    case 4:
        if (rxType == 3)
            goto ok;
        return 1;
    }
    return 1;

ok:
    return 0;
}

struct LinkRam
{
    u8 phase;
    u8 filler1[0xB];
    u32 rx2;
};

u32 serial_slot_bits(u32 slot);

/*
 * Builds the link cable packet for a message kind (kind - 2 selects it): a 28-bit payload word with its
 * type tag in the top nibble, and in the low nibble a checksum, the XOR of the word's other seven nibbles.
 * Kind 2 sends the slot bits for the link phase (0, 1 or 2); kinds 3 and 4 send the fixed idle packet.
 * Returns the packet (the input when kind is not one of these).
 */
u32 serial_make_packet(u8 kind, u32 unused1, u32 unused2, u32 packet)
{
    u32 word;
    u32 acc;
    u8 i;

    switch (kind - 2)
    {
    case 0:
        word = 0x10000010;
        acc = (word & 0xF0000000) >> 28;
        for (i = 6; i != 0; i--)
            acc ^= (word >> (i << 2)) & 0xF;
        packet = (acc & 0xF) | word;
        break;
    case 1:
        word = ((((struct LinkRam *)gUnk_03000D18)->rx2 & 0xFFFFFF) << 4) | 0x20000000;
        acc = (word & 0xF0000000) >> 28;
        for (i = 6; i != 0; i--)
            acc ^= (word >> (i << 2)) & 0xF;
        packet = (acc & 0xF) | word;
        break;
    case 2:
        if ((((struct LinkRam *)gUnk_03000D18)->phase & 0x30) == 0)
        {
            word = ((serial_slot_bits(0) & 0xFFFFFF) << 4) | 0x40000000;
            acc = (word & 0xF0000000) >> 28;
            for (i = 6; i != 0; i--)
                acc ^= (word >> (i << 2)) & 0xF;
            packet = (acc & 0xF) | word;
        }
        if ((((struct LinkRam *)gUnk_03000D18)->phase & 0x30) == 0x10)
        {
            word = ((serial_slot_bits(1) & 0xFFFFFF) << 4) | 0x40000000;
            acc = (word & 0xF0000000) >> 28;
            for (i = 6; i != 0; i--)
                acc ^= (word >> (i << 2)) & 0xF;
            packet = (acc & 0xF) | word;
        }
        if ((((struct LinkRam *)gUnk_03000D18)->phase & 0x30) == 0x20)
        {
            word = ((serial_slot_bits(2) & 0xFFFFFF) << 4) | 0x40000000;
            acc = (word & 0xF0000000) >> 28;
            for (i = 6; i != 0; i--)
                acc ^= (word >> (i << 2)) & 0xF;
            packet = (acc & 0xF) | word;
        }
        break;
    case 3:
    case 4:
        word = 0x10000010;
        acc = (word & 0xF0000000) >> 28;
        for (i = 6; i != 0; i--)
            acc ^= (word >> (i << 2)) & 0xF;
        packet = (acc & 0xF) | word;
        break;
    }
    return packet;
}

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

struct SchedBits
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 hi5 : 5;
};
extern u8 gUnk_03000D28[];
void cpu_set(const void *src, void *dst, u32 control);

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
u32 serial_slot_bits(u32 slot)
{
    u32 result;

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
