#include "global.h"
#include "ram_routines.h"

extern u8 gSys[];
extern u32 gUnk_03000014[];
extern u8 gUnk_02000480[];
extern u8 gUnk_03000374[];
extern u8 gUnk_02000C80[];
extern u8 gUnk_02000C8C[];
extern u8 end[];
extern const u16 gKeyRepeatMaskPairs[];
extern const u8 gHeapTags[];
extern const u32 gRomBootWords[];
void cpu_set(const void *src, void *dst, u32 ctl);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
extern u8 gUnk_02000080[];
extern vu16 gUnk_02000004;
void sub_081DB79C(u32 arg);
void sound_driver_init(void);
void m4a_sound_init(u8 *p);
void set_vcount_mode(u32 mode, u32 line);
void heap_free(void *p);
void serial_link_update(void);
void flag_88c_handler_a(void);
void flag_88c_handler_b(void);
void dma_queue_drain(void);
void copy_shadow_to_io(void);
void flush_palette_blocks(void);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
extern u8 gUnk_0203FFF8[];
extern u8 gUnk_0300004C[];
extern u8 irq_handler[];
void register_ram_reset(u32 flags);
void sub_081DE840(void);
void sub_081DE848(void);
void mt19937_seed(u32 state, u32 seed);
void mem_routines_init(u8 *buf);
void math_routines_init(u8 *buf);
u8 save_data_verify(void);
u32 check_warm_reset_counter(void);
void reset_state_0c28(void);
void load_rom_table(void);
void run_tasks(void);
void frame_update(void);
void init_sys_defaults(void);
void init_heaps(void);
void vblank_irq_callback(void);
void irq_nop(void);
void start_scene_or_textbox(void);
void *heap_alloc(u32 size, u32 pool, const u8 *tag, u8 clear);
void *heap_alloc2(u32 size, u32 pool, const u8 *tag, u8 clear);
void textbox_create(void *p, u32 kind, const u8 *tag);
void scene_start_task(void *node, u32 kind, const void *tag, u32 arg);
void obj_init_gfx(void *p, u32 kind, const u8 *tag, void (*cb)(void));
void update_key_state(u32 keys, u32 slot);
void queue_player_volume(u32 idx, u32 level);
void queue_player_word(u32 idx, u32 level);
void slot_reset(u32 idx);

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

struct SysArea
{
    /* Palettes changed in the shadow (gUnk_02000080) since the last flush: bit n is palette n. */
    u16 objPalDirty;
    u16 bgPalDirty;
    struct DmaQueueEntry *volatile dmaQueue;
    u8 dmaCount;
    u8 filler9[0x20 - 9];
    u32 frameCount;
    u32 playFrames;            /* play time in frames; counts while bit 0 of tickFlags is set */
    u8 filler28[0x884 - 0x28];
    u32 palMask;               /* palettes flush_palette_blocks may copy: BG in bits 0-15, OBJ in 16-31 */
    u8 sysFlags;
    u8 tickFlags;              /* bit 0: tickOn, the play-time counter is running */
    u8 filler88A[0x88C - 0x88A];
    u8 busy;
    /* Fades in progress, stepped once a frame by update_meter_ramps. */
    u8 rampUnk0 : 2;
    u8 songVolRamping : 1;     /* player 0 volume */
    u8 slot0VolRamping : 1;    /* player 1 volume */
    u8 slot1VolRamping : 1;    /* player 2 volume */
    u8 slot0WordRamping : 1;   /* player 1 word (sound command 8) */
    u8 slot1WordRamping : 1;   /* player 2 word */
    u8 rampUnk7 : 1;
    u8 filler88E[0x890 - 0x88E];
    /* Levels are 8.8 fixed point: the high byte goes to the sound driver. */
    u16 songVol;
    u8 songVolPeriod;          /* frames the fade takes */
    u8 songVolCount;           /* frames done */
    u16 songVolTarget;
    s16 songVolStep;           /* added each frame */
    u16 songSlot[2];           /* song playing on players 1 and 2 */
    u16 slotVol[2];
    u16 slotSavedVol[2];       /* volume to restore when the slot restarts */
    u16 slotWord[2];           /* default 0x4B00 */
    u8 slotVolPeriod[2];
    u8 slotVolCount[2];
    u16 slotVolTarget[2];
    s16 slotVolStep[2];
    u8 slotWordPeriod[2];
    u8 slotWordCount[2];
    u16 slotWordTarget[2];
    s16 slotWordStep[2];
    u8 filler8C0;
    u8 vblankCount;
    u8 filler8C2[0x8C4 - 0x8C2];
    u32 irqCallback;
};

#define SYS_AREA ((struct SysArea *)gSys)

/* sysFlags bits (struct SysFlags888 gives the same byte as bitfields) */
#define SYS_FLAG_OAM_BUF  0x08 /* the OAM buffer being filled */
#define SYS_FLAG_OAM_SWAP 0x20 /* set: the buffers swap every frame (the other one is shown) */
#define SYS_FLAG_CPU_COPY 0x40 /* copy OAM and palettes with the CPU instead of DMA3 */

struct DmaChannel
{
    vu32 src;
    vu32 dst;
    vu16 cntL;
    vu16 cntH;
};

struct DmaRegs
{
    vu32 src;
    vu32 dst;
    vu32 ctl;
};

/* Key state of one input slot (an array of them at gUnk_03000374), updated by update_key_state.
 * Key bits are the GBA's 10 KEYINPUT bits. */
struct KeyRecord
{
    u16 held;           /* keys down this frame */
    u16 pressed;        /* went down this frame */
    u16 released;       /* went up this frame */
    u16 fired;          /* auto-repeat: pressed, or held long enough to repeat this frame */
    u8 delay;           /* frames before the first repeat */
    u8 interval;        /* frames between later repeats */
    u8 counters[8];     /* frames left to the next repeat, per gKeyRepeatMaskPairs group */
    u8 filler12[2];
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
#define HEAP_FREE_TAG (gHeapTags + 0x40) /* tag of a free block */

struct SysBusyBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
} __attribute__((packed));

struct SysBusyLine
{
    u16 unk0 : 3;
    u16 line : 7;
    u16 unk10 : 6;
} __attribute__((packed));

struct SysFlags888
{
    u32 unk0 : 3;
    u32 oamBuf : 1;
    u32 oamHold : 1;
    u32 oamSwap : 1;
    u32 unk6 : 2;
    u32 tickOn : 1;
    u32 keyTimer : 4;
    u32 keyPeriod : 4;
    u32 unk17 : 15;
};

struct OamSlot
{
    u32 attr01;
    u16 attr2;
    u16 attr3;
};

// The bitfield view of the system area that frame_update uses.
struct SysCtl
{
    u8 filler0[0x1C];
    u32 unk1C; /* counts every frame */
    u8 filler20[0x24 - 0x20];
    u32 playFrames; /* counts the frames tickOn is set, stops at 0xFFFFFFFF */
    u16 keysHeld;
    u16 keysNew;
    u8 filler2C[0x78 - 0x2C];
    u8 unk78;
    u8 unk79;
    u8 filler7A[0x80 - 0x7A];
    struct OamSlot oam[2][0x80];
    struct OamSlot *oamCur;
    u32 palMask;
    u8 unk888_0 : 3;
    u32 oamBuf : 1;
    u8 oamHold : 1;
    u32 oamSwap : 1;
    u8 unk888_6 : 1;
    u8 waitIntr : 1;
    u32 tickOn : 1;
    u32 keyTimer : 4;
    u32 keyPeriod : 4;
    u8 unk888_17 : 2;
    u8 resetCombo : 1;
    u8 sleepMode : 2;
    u8 sleepArmed : 1;
    u8 asleep : 1;
    u8 unk888_24 : 8;
    u8 filler88C[0x8C1 - 0x88C];
    u8 vblankCount;
};

#define SYSCTL ((struct SysCtl *)gSys)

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

/* agb_main's view of the system area's flag words */
struct SysInitFlags
{
    u8 filler0[0x888];
    u32 unk888_0 : 1;
    u32 unk888_1 : 2;
    u32 oamBuf : 1;
    u32 unk888_4 : 4;
    u32 unk889_0 : 1;
    u32 keyTimer : 4;
    u32 unk889_5 : 3;
    u32 unk88A_0 : 2;
    u8 saveValid : 1;   /* save_data_verify passed */
    u32 resetCombo : 1;
    u32 unk88A_4 : 1;
    u32 unk88A_5 : 1;
    u32 unk88A_6 : 2;
};

#define SYS_INIT ((struct SysInitFlags *)gSys)

static inline void flags_and(u8 *p, u32 m)
{
    u32 t = *p;
    t &= m;
    *p = t;
}

NONMATCH("asm/code_08017A00/agb_main.s", void agb_main(void))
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
  SYS_INIT->unk888_1 = RESET_INFO->unk7_7;
  SYS_INIT->unk88A_5 = 0;
  REG_IME = 0;
  REG_IE = 0x2000;
  REG_IME = 1;
  REG_DISPCNT = 0x80;
  *((vu16 *) 0x02000000) = 0x80;
  tmp = (u32) irq_nop;
  cpu_set(&tmp, gUnk_03000014, 0x0500000E);
  cpu_set(irq_handler, gUnk_0300004C, 0x180);
  gUnk_03000014[2] = (u32) vblank_irq_callback;
  SYS_AREA->irqCallback = (u32) irq_nop;
  *((u32 *) 0x03007FFC) = (u32) gUnk_0300004C;
  init_heaps();
  p = heap_alloc(0x800, 1, gHeapTags + 8, 0);
  *((void **) (gSys + 4)) = p;
  tmp = 0;
  cpu_set(&tmp, p, 0x05000200);
  oam = (u64 *) SYSCTL->oam;
  for (i = 0x100; i != 0; i--)
  {
    *(oam++) = 0x200;
  }

  SYSCTL->oamBuf = 0;
  SYSCTL->oamCur = SYSCTL->oam[0];
  *((u16 *) (gSys + 0x78)) |= 0x3FF;
  for (i = 0; i < 4; i++)
  {
    gSys[0x30 + (i * 0x14)] = 0xA;
    gSys[0x31 + (i * 0x14)] = 2;
  }

  SYSCTL->keyPeriod = 1;
  SYSCTL->keyTimer = 0;
  if ((*((u8 **) (gSys + 0x8C8))) == NULL)
  {
    /* start of the math block (iwram_sqrt) taken from iwram_div: the original names it
       through a second symbol, so the literal pool holds it twice */
    *((u8 **) (gSys + 0x8C8)) = heap_alloc(((u32) gSineTable) - ((u32) (iwram_div - 0x10C)), 0, gHeapTags + 0x10, 0);
  }
  math_routines_init(*((u8 **) (gSys + 0x8C8)));
  if ((*((u8 **) (gSys + 0x8CC))) == NULL)
  {
    *((u8 **) (gSys + 0x8CC)) = heap_alloc(((u32) iwram_sqrt) - ((u32) iwram_fill), 0, gHeapTags + 0x18, 0);
  }
  mem_routines_init(*((u8 **) (gSys + 0x8CC)));
  if ((*((u32 *) (gSys + 0x8D0))) == 0)
  {
    *((void **) (gSys + 0x8D0)) = heap_alloc(0x9C8, 1, gHeapTags + 0x20, 0);
  }
  mt19937_seed(*((u32 *) (gSys + 0x8D0)), 0x49895963);
  valid = save_data_verify();
  SYS_INIT->saveValid = valid;
  RESET_INFO->warmReset = 0;
  if (SYS_INIT->saveValid && (RESET_INFO->bootMode == 2))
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
  SYS_AREA->palMask = 0xFFFFFFFF;
  SYS_AREA->objPalDirty = 0xFFFF;
  SYS_AREA->bgPalDirty = 0xFFFF;
  flush_palette_blocks();
  copy_shadow_to_io();
  frame_update();
  SYSCTL->resetCombo = 1;
  if (RESET_INFO->bootMode == 2)
  {
    update_key_state((u16) (~REG_KEYINPUT), 0);
    if (gSys[0x8C0] == 7)
    {
      gSys[0x8C0] = RESET_INFO->unk7_4;
    }
    RESET_INFO->bootMode = 0;
    if (!RESET_INFO->warmReset)
    {
      register const u8 *tag asm("r2");
      RESET_INFO->warmReset = 0;
      tag = gHeapTags + 0x28;
      textbox_create(heap_alloc2(0x40, 0, tag, 0), 8, gHeapTags + 0x30);
    }
    else
    {
      scene_start_task(heap_alloc2(0xE4, 0, gHeapTags + 0x30, 0), 8, gHeapTags + 0x30, 2);
    }
  }
  else
  {
    obj_init_gfx(heap_alloc2(0x30, 0, gHeapTags + 0x38, 0), 1, gHeapTags + 0x38, start_scene_or_textbox);
  }
  for (;;)
  {
    run_tasks();
    sub_081DE848();
    frame_update();
  }

}
END_NONMATCH

extern u8 gUnk_03000C28;
extern void *gUnk_03000D0C;
void serial_timer_tick(void);
void update_meter_ramps(void);
void dma_stop_and_reset(void);
void sleep_until_key(void);
void vblank_intr_wait(void);
void intr_wait(u32 a, u32 b);
void serial_frame(void);
void poll_keys(void);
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
    if (SYSCTL->resetCombo && (SYSCTL->keysHeld & SOFT_RESET_KEYS) == SOFT_RESET_KEYS && (SYSCTL->keysNew & SOFT_RESET_KEYS) != 0)
        dma_stop_and_reset();

    /* sleep: hold L+R+Select (no other key), then release them; after waking, asleep stays set
       until they are released, so the wake combo doesn't arm it again */
    if (SYSCTL->sleepMode == 3)
    {
        if (SYSCTL->asleep)
        {
            if ((SYSCTL->keysHeld & SLEEP_KEYS) == 0)
                SYSCTL->asleep = 0;
        }
        else if (SYSCTL->sleepArmed)
        {
            keys = SYSCTL->keysHeld;
            if ((keys & ~SLEEP_KEYS) != 0)
                SYSCTL->sleepArmed = 0;
            else if ((keys & SLEEP_KEYS) == 0)
            {
                SYSCTL->sleepArmed = 0;
                sleep_until_key();
                SYSCTL->asleep = 1;
            }
        }
        else
        {
            if ((SYSCTL->keysHeld & SLEEP_KEYS) == SLEEP_KEYS)
                SYSCTL->sleepArmed = 1;
        }
    }

    if (!SYSCTL->waitIntr)
    {
        if (gUnk_03000C28 == 0)
            vblank_intr_wait();
    }
    else
    {
        intr_wait(1, 0x80);
    }

    SYSCTL->vblankCount = 0;
    serial_frame();
    SYSCTL->unk1C++;
    if (SYSCTL->playFrames < 0xFFFFFFFF)
        SYSCTL->playFrames += SYSCTL->tickOn;
    if (++SYSCTL->keyTimer >= SYSCTL->keyPeriod)
    {
        update_key_state((u16)~REG_KEYINPUT, 0);
        SYSCTL->keyTimer = 0;
    }
    if (!SYSCTL->oamHold)
    {
        /* swap the OAM buffers; the new one is hidden, keeping the old one's attr3 (affine params) */
        SYSCTL->oamBuf ^= SYSCTL->oamSwap;
        SYSCTL->oamCur = SYSCTL->oam[SYSCTL->oamBuf];
        dst = SYSCTL->oamCur;
        src = SYSCTL->oam[SYSCTL->oamBuf ^ SYSCTL->oamSwap];
        for (i = 0x80; i != 0; i--, dst++, src++)
        {
            dst->attr01 = 0x200;
            dst->attr2 = 0;
            dst->attr3 = src->attr3;
        }
    }
    if (gUnk_03000D0C == 0 && (SYSCTL->unk79 & 0x40) == 0)
        poll_keys();
}

/* The VBlank interrupt handler: updates the serial link, writes the I/O register shadows, copies
 * the OAM buffer being shown (gSys + 0x80, buffer oamBuf ^ oamSwap) to OAM by DMA3 or by the CPU,
 * flushes changed palette blocks and the DMA queue, runs the scene's irqCallback, counts the frame
 * and sets the BIOS's VBlank flag so VBlankIntrWait returns. */
void vblank_irq_callback(void)
{
    u8 flags;

    serial_link_update();
    if ((((struct SysArea *)gSys)->busy & 6) == 0)
        flag_88c_handler_b();
    copy_shadow_to_io();
    flags = ((struct SysArea *)gSys)->sysFlags;
    if ((flags & SYS_FLAG_CPU_COPY) == 0)
    {
        struct DmaRegs *dma3 = (struct DmaRegs *)REG_ADDR_DMA3SAD;
        dma3->src = (u32)gSys + 0x80 + (((((u32)flags << 28) >> 31) ^ (((u32)flags << 26) >> 31)) << 10);
        dma3->dst = OAM;
        dma3->ctl = 0x84000100; /* enable, 32-bit, 0x100 words */
        (void)dma3->ctl;
    }
    else
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)((u8 *)gSys + 0x80 + (((((u32)flags << 28) >> 31) ^ (((u32)flags << 26) >> 31)) << 10), (u8 *)OAM, 0x400);
    }
    flush_palette_blocks();
    dma_queue_drain();
    ((void (*)(void))((struct SysArea *)gSys)->irqCallback)();
    flag_88c_handler_a();
    ((struct SysArea *)gSys)->vblankCount++;
    ((struct SysArea *)gSys)->frameCount++;
    REG_IME = 0;
    INTR_CHECK |= IRQ_VBLANK;
    REG_IME = 1;
}


/* Copies every 16-colour palette marked dirty (and allowed by palMask) from the palette shadow
 * gUnk_02000080 to palette RAM, by DMA3 or (SYS_FLAG_CPU_COPY) with CpuFastSet, then clears the
 * dirty masks. Bits 0-15 are the BG palettes, bits 16-31 the OBJ palettes. */
void flush_palette_blocks(void)
{
    struct DmaRegs *dma3;
    u32 dirty;
    u8 *src;
    u8 *dst;

    if (SYS_AREA->palMask == 0)
        return;
    dirty = ((u32)SYS_AREA->objPalDirty << 16) | SYS_AREA->bgPalDirty;
    dirty &= SYS_AREA->palMask;
    if ((SYS_AREA->sysFlags & SYS_FLAG_CPU_COPY) == 0)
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
    SYS_AREA->bgPalDirty = 0;
    SYS_AREA->objPalDirty = 0;
}

u32 dma_copy_or_queue(const void *src, void *dst, u32 len, u32 unit, u32 flags)
{
    if (flags == 2)
    {
        if (unit == 0x20)
        {
            if (SYS_AREA->sysFlags & SYS_FLAG_CPU_COPY)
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
        else if (SYS_AREA->sysFlags & SYS_FLAG_CPU_COPY)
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
        e = SYS_AREA->dmaQueue;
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
                    SYS_AREA->dmaCount++;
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
        else if (SYS_AREA->sysFlags & SYS_FLAG_CPU_COPY)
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
        e = SYS_AREA->dmaQueue;
        for (i = 0x80; i != 0; i--, e++)
        {
            if (e->dst != 0)
            {
                if (e->dst != (u32)dst)
                    continue;
            }
            else
            {
                SYS_AREA->dmaCount++;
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

    for (i = 0; i < SYS_AREA->dmaCount; i++)
    {
        if (SYS_AREA->dmaQueue[i].dst == dst)
        {
            struct DmaQueueEntry *q;

            REG_IME = 0;
            for (j = i + 1; i < SYS_AREA->dmaCount - 1; i++, j++)
            {
                q = SYS_AREA->dmaQueue;
                q[i] = q[j];
            }
            {
                u32 zero = 0;

                q = SYS_AREA->dmaQueue;
                q[i].unk0 = zero;
                q[i].dst = zero;
            }
            SYS_AREA->dmaCount--;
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

    if (!(SYS_AREA->sysFlags & SYS_FLAG_CPU_COPY))
    {
        struct DmaRegs *dma3;
        u32 n;
        u16 *fp;

        e = SYS_AREA->dmaQueue;
        for (n = SYS_AREA->dmaCount; n != 0 && !((REG_DISPSTAT ^ 1) & 1); n--, e++)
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

        e = SYS_AREA->dmaQueue;
        for (n = SYS_AREA->dmaCount; n != 0 && !((REG_DISPSTAT ^ 1) & 1); n--, e++)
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
    e = SYS_AREA->dmaQueue;
    for (; i < SYS_AREA->dmaCount - 1; i++, e++)
    {
        if (e->dst == 0)
        {
            j = i;
            f = e;
            while (j < SYS_AREA->dmaCount)
            {
                j++;
                f++;
                if (j >= SYS_AREA->dmaCount)
                    goto next;
                if (f->dst != 0)
                {
                    *e = *f;
                    f->dst = 0;
                    goto next;
                }
            }
        next:
            if (j == SYS_AREA->dmaCount)
                break;
        }
    }
    {
        struct DmaQueueEntry *p;
        s32 count;

        count = 0;
        p = SYS_AREA->dmaQueue;
        while (p->dst != 0)
        {
            p++;
            count++;
        }
        SYS_AREA->dmaCount = count;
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

/* The system area as poll_keys sees it: input slots 0 and 1 (gUnk_03000374) and the key remapping
 * settings at 0x78. */
struct SysKeyMap
{
    u8 filler0[0x28];
    struct KeyRecord slot[2];
    u8 filler50[0x78 - 0x50];
    u16 keyMask : 10;  /* the pad keys passed on */
    u16 dpadTurns : 2; /* quarter turns applied to the d-pad */
    u16 swapUpDown : 1;
    u16 swapRightLeft : 1;
    u16 noPoll : 1;    /* frame_update doesn't call poll_keys */
    u16 unk78_15 : 1;
    u16 keysForced;    /* keys reported held at every poll */
    u16 keysOnce;      /* keys reported pressed at the next poll only */
};

#define SYSKEYS ((struct SysKeyMap *)gSys)


/* Reads the held keys into the system key state: the d-pad is rotated by dpadTurns quarter turns and
 * swapped per the up/down and left/right settings, then the keys, plus forced and once-only presses,
 * go to update_key_state. The once-only presses are cleared afterwards. */
void poll_keys(void)
{
    u32 keys;
    u8 dpad[4];
    s32 turn;
    u8 prev;

    keys = (u16)(SYSKEYS->slot[0].held & SYSKEYS->keyMask);
    dpad[0] = (keys >> 6) & 1;
    dpad[1] = (keys >> 4) & 1;
    dpad[2] = (keys >> 7) & 1;
    dpad[3] = (keys >> 5) & 1;
    for (turn = 0; turn < SYSKEYS->dpadTurns; turn++)
    {
        prev = dpad[0];
        dpad[0] = dpad[3];
        dpad[3] = dpad[2];
        dpad[2] = dpad[1];
        dpad[1] = prev;
    }
    if (SYSKEYS->swapUpDown)
    {
        u8 tmp = dpad[0];
        dpad[0] = dpad[2];
        dpad[2] = tmp;
    }
    if (SYSKEYS->swapRightLeft)
    {
        u8 tmp = dpad[1];
        dpad[1] = dpad[3];
        dpad[3] = tmp;
    }
    keys &= 0xFF0F;
    keys |= (dpad[0] << 6) | (dpad[1] << 4) | (dpad[2] << 7) | (dpad[3] << 5);
    SYSKEYS->slot[1].held &= ~SYSKEYS->keysOnce;
    update_key_state((u16)(keys | SYSKEYS->keysForced | SYSKEYS->keysOnce), 1);
    SYSKEYS->keysOnce = 0;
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
    u8 sysFlags;

    sysFlags = SYS_AREA->sysFlags;
    sysFlags |= 1;
    SYS_AREA->sysFlags = sysFlags;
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
    u8 flags;
    SYS_AREA->playFrames = frames;
    flags = SYS_AREA->tickFlags;
    flags |= 1;
    SYS_AREA->tickFlags = flags;
}

/* Sleeps until a key wakes the system: blanks the screen, arms the keypad interrupt (KEYCNT 0x8304)
   with only the keypad and game pak interrupts enabled, stops the CPU between sound_bias_off and
   sound_bias_on, then restores IE and the display control shadow and waits for the next VBlank.
   The DISPCNT shadow at EWRAM_START is read and written as volatile, like the I/O register it mirrors.
   Not matching only because the target stops the CPU with an inline BIOS call (svc 3) between the two
   sound_bias calls, which C without inline assembly cannot emit; everything else is identical. */
NONMATCH("asm/code_08017A00/sleep_until_key.s", void sleep_until_key(void))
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
    sound_bias_on();
    REG_IME = 0;
    REG_IE = ie;
    REG_IME = 1;
    *(vu16 *)EWRAM_START = dispcnt;
    vblank_intr_wait();
}
END_NONMATCH

/* Resets all 32 affine parameter sets in the OAM buffer being filled to the identity matrix
 * (pa = pd = 1.0 in 8.8 fixed point, pb = pc = 0). Each set is the attr3 halfword of four OBJs. */
void oam_affine_identity_init(void)
{
    u16 *oamBuf;
    s32 i;

    oamBuf = (u16 *)((u8 *)gSys + 0x80 + ((((u32)((struct SysArea *)gSys)->sysFlags << 28) >> 31) << 10));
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
        base = (u32)gSys;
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
    register u32 needed asm("r12");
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
    u8 busy;

    SYS_AREA->songVol = 0xFF00;
    SYS_AREA->slotVol[0] = 0xFF00;
    SYS_AREA->slotVol[1] = 0xFF00;
    SYS_AREA->slotWord[0] = 0x4B00;
    SYS_AREA->slotWord[1] = 0x4B00;
    sound_driver_init();
    m4a_sound_init(gUnk_02000480);
    busy = SYS_AREA->busy;
    busy |= 6;
    SYS_AREA->busy = busy;
    set_vcount_mode(0, 0x64);
}

/* The halfword at gSys + 0x88C as set_vcount_mode writes it (SysBusyLine without packing). */
struct SysBusyHalf
{
    u16 unk0 : 3;
    u16 line : 7; /* VCOUNT line of the vcount interrupt */
    u16 unk10 : 6;
};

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
    u8 *sys;
    u8 *busyFlags;
    struct SysBusyBits busy;
    u32 dispstat;
    u8 f;

    sys = gSys;
    busyFlags = &sys[0x88C];
    busy = *(struct SysBusyBits *)busyFlags;
    if (mode != busy.mode || (mode == 1 && busy.mode == 1 && line != ((((u32)*(u16 *)busyFlags) << 22) >> 25)))
    {
        dma_clear_enable((struct DmaRegs *)0x040000BC);
        dma_clear_enable((struct DmaRegs *)0x040000C8);
        if (busy.mode == 1)
        {
            REG_IME = 0;
            gUnk_02000004 &= 0xFFDF;
            REG_IE &= 0xFFFB;
            REG_IF |= 4;
            REG_IME = 1;
        }
        busy.mode = mode;
        *(struct SysBusyBits *)busyFlags = busy;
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
            ((struct SysBusyHalf *)busyFlags)->line = line;
        }
    }
    f = ((struct SysArea *)gSys)->busy;
    f |= 1;
    ((struct SysArea *)gSys)->busy = f;
}

/* Once a frame: steps every running fade one frame (the song player's volume, the
 * two slot players' volume and word) and sends the new level to the sound driver.
 * A slot whose volume has faded out to 0 is stopped. */
void update_meter_ramps(void)
{
    if (SYS_AREA->songVolRamping)
    {
        SYS_AREA->songVolRamping = ramp_step(&SYS_AREA->songVol, &SYS_AREA->songVolCount,
            SYS_AREA->songVolStep, SYS_AREA->songVolTarget, SYS_AREA->songVolPeriod);
        queue_player_volume(0, SYS_AREA->songVol >> 8);
    }
    if (SYS_AREA->slot0VolRamping)
    {
        SYS_AREA->slot0VolRamping = ramp_step(&SYS_AREA->slotVol[0], &SYS_AREA->slotVolCount[0],
            SYS_AREA->slotVolStep[0], SYS_AREA->slotVolTarget[0], SYS_AREA->slotVolPeriod[0]);
        queue_player_volume(1, SYS_AREA->slotVol[0] >> 8);
        SYS_AREA->slotSavedVol[0] = SYS_AREA->slotVol[0];
        if (!SYS_AREA->slot0VolRamping && SYS_AREA->slotSavedVol[0] == 0)
            slot_reset(0);
    }
    if (SYS_AREA->slot1VolRamping)
    {
        SYS_AREA->slot1VolRamping = ramp_step(&SYS_AREA->slotVol[1], &SYS_AREA->slotVolCount[1],
            SYS_AREA->slotVolStep[1], SYS_AREA->slotVolTarget[1], SYS_AREA->slotVolPeriod[1]);
        queue_player_volume(2, SYS_AREA->slotVol[1] >> 8);
        SYS_AREA->slotSavedVol[1] = SYS_AREA->slotVol[1];
        if (!SYS_AREA->slot1VolRamping && SYS_AREA->slotSavedVol[1] == 0)
            slot_reset(1);
    }
    if (SYS_AREA->slot0WordRamping)
    {
        SYS_AREA->slot0WordRamping = ramp_step(&SYS_AREA->slotWord[0], &SYS_AREA->slotWordCount[0],
            SYS_AREA->slotWordStep[0], SYS_AREA->slotWordTarget[0], SYS_AREA->slotWordPeriod[0]);
        queue_player_word(1, SYS_AREA->slotWord[0] >> 8);
    }
    if (SYS_AREA->slot1WordRamping)
    {
        SYS_AREA->slot1WordRamping = ramp_step(&SYS_AREA->slotWord[1], &SYS_AREA->slotWordCount[1],
            SYS_AREA->slotWordStep[1], SYS_AREA->slotWordTarget[1], SYS_AREA->slotWordPeriod[1]);
        queue_player_word(2, SYS_AREA->slotWord[1] >> 8);
    }
}
