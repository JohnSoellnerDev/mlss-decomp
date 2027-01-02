/* The start of the game and its main loop: memory, interrupts, the VBlank with the copies of the display
 * registers, copying and filling by DMA, the keys, restart, sleep and play time. */

#include "global.h"
#include "system/main.h"
#include "struct/room.h"
#include "agb/libagbsyscall.h"
#include "math/mt19937.h"
#include "menu/format_screen.h"
#include "menu/title_screen.h"
#include "struct/map_units.h"
#include "struct/reset_info.h"
#include "struct/sys.h"
#include "struct/title_screen.h"
#include "system/dma_queue.h"
#include "system/gbplayer.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/mario_bros_link.h"
#include "system/multi_link.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/session.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"

/* The interrupt handler (system/crt0.s) runs in RAM and looks up the routine of the interrupt here. */
void (*gIrqHandlerTable[IRQ_SLOT_COUNT])(void);
u8 gIrqHandlerCode[IRQ_HANDLER_SIZE];

Sys gSys;
u8 gRunningScreen;

/* A+B+Select+Start resets the game; L+R+Select puts it to sleep. */
#define SOFT_RESET_KEYS (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON)

#define SLEEP_KEYS       (L_BUTTON | R_BUTTON | SELECT_BUTTON)
#define WAITCNT_ROM_FAST (WAITCNT_PREFETCH | WAITCNT_ROM_3_1)
#define DMA_QUEUE_SIZE   (DMA_QUEUE_ENTRIES * sizeof(DmaQueueEntry))

/* ==========================================================================
 * The DMA queue: entries and gaps
 * ========================================================================== */

/* Moves the next request behind the free entry e, number i of the queue, into it. Returns the number of the
   entry the request came from, or dmaCount if there is none. */
static s32 dma_queue_fill_gap(DmaQueueEntry *e, s32 i)
{
    s32 j = i;
    DmaQueueEntry *f = e;

    while (j < gSys.dmaCount)
    {
        j++;
        f++;
        if (j < gSys.dmaCount && f->dst != NULL)
        {
            *e = *f;
            f->dst = NULL;
            return j;
        }
    }

    return j;
}

u16 gKeyRepeatMaskPairs[] = {
#include "data/system/main/gKeyRepeatMaskPairs.inc"
};

IoShadow *gIoShadowUnused = (IoShadow *)EWRAM_START;

IoShadow *gBgRequestPtr = (IoShadow *)EWRAM_START;

/* The d-pad, one direction a quarter turn from the next */
enum
{
    PAD_UP,
    PAD_RIGHT,
    PAD_DOWN,
    PAD_LEFT,
};

static void vblank_irq_callback(void);
static void flush_palette_blocks(void);
static void dma_queue_drain(void);
static void update_key_state(u32 keys, u32 slot);
static void irq_nop(void);
static void sleep_until_key(void);

void agb_main(void)
{
    s32 i;
    void *queue;

    REG_WAITCNT = WAITCNT_ROM_FAST;
    if (gResetInfo.bootMode == BOOT_MARIO_BROS)
        __mario_bros_start_from_thumb();

    REG_SOUNDCNT_L = 0;
    /* both FIFOs off on both sides */
    REG_SOUNDCNT_H &= ~(SOUND_FIFO_A_RIGHT | SOUND_FIFO_A_LEFT | SOUND_FIFO_B_RIGHT | SOUND_FIFO_B_LEFT);
    register_ram_reset(RESET_ALL_BUT_RAM);
    REG_WAITCNT = WAITCNT_ROM_FAST;
    CpuFill32(0, IWRAM_START, gUnpackStackTop - (IWRAM_START + UNPACK_STACK_SIZE));
    CpuFill32(0, EWRAM_START, EWRAM_END - EWRAM_START - sizeof(gResetInfo)); /* all but gResetInfo */

    gSys.gbPlayer = gResetInfo.gbPlayer;
    gSys.maySleep = false;
    REG_IME = 0;
    REG_IE = IRQ_GAMEPAK;
    REG_IME = 1;
    REG_DISPCNT = DISPCNT_FORCED_BLANK;
    REG_BUF_DISPCNT = DISPCNT_FORCED_BLANK;

    CpuFill32(irq_nop, gIrqHandlerTable, sizeof(gIrqHandlerTable));
    CpuCopy16(irq_handler, gIrqHandlerCode, IRQ_HANDLER_SIZE);
    gIrqHandlerTable[IRQ_SLOT_VBLANK] = vblank_irq_callback;
    gSys.irqCallback = irq_nop;
    INTR_VECTOR = gIrqHandlerCode;

    init_heaps();
    gSys.dmaQueue = queue = new (HEAP_EWRAM, "VBCP", false) u8[DMA_QUEUE_SIZE];
    CpuFill32(0, queue, DMA_QUEUE_SIZE);

    u64 *oam = (u64 *)gSys.oam;
    for (i = 256; i != 0; i--)
        *oam++ = OAM_HIDDEN;

    gSys.oamBank = 0;
    gSys.oamCur = (u16 *)gSys.oam[0];
    gSys.keyMask = KEYS_ALL;

    for (i = 0; i < 4; i++)
    {
        gSys.keys[i].delay = 10;
        gSys.keys[i].interval = 2;
    }

    gSys.keyPeriod = 1;
    gSys.keyTimer = 0;

    if (gSys.mathRoutines == NULL)
    {
        gSys.mathRoutines = new (HEAP_IWRAM, "MATH", false) u8[math_routines_end - math_routines];
    }

    math_routines_init(gSys.mathRoutines);
    if (gSys.memRoutines == NULL)
        gSys.memRoutines = new (HEAP_IWRAM, "CLEA", false) u8[mem_routines_end - mem_routines];

    mem_routines_init(gSys.memRoutines);
    if (gSys.mt == NULL)
        gSys.mt = (Mt19937 *)new (HEAP_EWRAM, "RAND", false) u8[sizeof(Mt19937)];

    mt19937_seed(gSys.mt, 0x49895963);
    u32 valid = save_init();
    gSys.saveValid = valid;
    gResetInfo.recordSaved = 0;

    if (gSys.saveValid && gResetInfo.bootMode == BOOT_RESTARTED)
        gResetInfo.recordSaved = save_mario_bros_record();

    sound_init();
    unpack_reset();
    unpack_init();

    REG_IME = 0;
    REG_BUF_DISPSTAT |= DISPSTAT_VBLANK_IRQ;
    REG_IE |= IRQ_VBLANK;
    REG_IF |= IRQ_VBLANK;
    REG_IME = 1;

    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.palMask = BG_AND_OBJ_PALETTES;
    gSys.objPalDirty = ALL_PALETTES;
    gSys.bgPalDirty = ALL_PALETTES;
    flush_palette_blocks();

    copy_shadow_to_io();
    frame_update();
    gSys.resetCombo = 1;

    if (gResetInfo.bootMode == BOOT_RESTARTED)
    {
        update_key_state(REG_KEYINPUT ^ 0xFFFF, KEY_SLOT_PAD);
        if (gSys.lang == LANG_NONE)
            gSys.lang = gResetInfo.lang;

        gResetInfo.bootMode = BOOT_NORMAL;

        if (!gResetInfo.recordSaved)
        {
            gResetInfo.recordSaved = 0;
            new (HEAP_IWRAM, "MBER", false) SaveErrorScreen(8, "OPEN");
        }
        else
        {
            new (HEAP_IWRAM, "OPEN", false) TitleScreen(8, "OPEN", 2);
        }
    }
    else
    {
        new (HEAP_IWRAM, "GBS ", false) GbPlayerLogoTask(1, "GBS ", start_logo_or_format);
    }

    for (;;)
    {
        run_tasks();
        __unpack_task_resume_from_thumb();
        frame_update();
    }
}

/* ==========================================================================
 * The end of each frame
 * ========================================================================== */

/* The end of a frame: the reset and sleep key combinations, the wait for VBlank, the keys, and the change to
   the other OAM buffer, which starts hidden but keeps its affine parameters. */
void frame_update(void)
{
    /* the rumble and the sound fades are stepped once per frame */
    rumble_tick();
    sound_step_fades();

    /* the reset keys are all held, and one of them was pressed now */
    if (gSys.resetCombo && (gSys.keys[KEY_SLOT_PAD].held & SOFT_RESET_KEYS) == SOFT_RESET_KEYS &&
        (gSys.keys[KEY_SLOT_PAD].pressed & SOFT_RESET_KEYS) != 0)
    {
        restart_game();
    }

    /* sleep: hold L+R+Select (no other key), then release them; after waking, asleep stays set
       until they are released, so the wake combo doesn't arm it again */
    if (gSys.easySleep && gSys.maySleep)
    {
        /* asleep: the sleep ends once L, R and Select are let go */
        if (gSys.asleep)
        {
            if ((gSys.keys[KEY_SLOT_PAD].held & SLEEP_KEYS) == 0)
                gSys.asleep = 0;
        }
        else if (gSys.sleepArmed)
        {
            /* any other key disarms the sleep */
            if ((gSys.keys[KEY_SLOT_PAD].held & ~SLEEP_KEYS) != 0)
            {
                gSys.sleepArmed = 0;
            }
            else if ((gSys.keys[KEY_SLOT_PAD].held & SLEEP_KEYS) == 0)
            {
                gSys.sleepArmed = 0;
                sleep_until_key();
                gSys.asleep = 1;
            }
        }
        else
        {
            /* the sleep keys pressed together arm the sleep */
            if ((gSys.keys[KEY_SLOT_PAD].held & SLEEP_KEYS) == SLEEP_KEYS)
                gSys.sleepArmed = 1;
        }
    }

    /* the frame waits for the VBlank, or for the link's interrupt */
    if (!gSys.waitIntr)
    {
        if (gUnpackSuspended == 0)
            vblank_intr_wait();
    }
    else
    {
        intr_wait(1, IRQ_SERIAL);
    }

    gSys.vblankCount = 0;
    multi_link_frame();
    gSys.updateCount++;

    /* the play time counts up, until its maximum */
    if (gSys.playTime < U32_MAX)
        gSys.playTime += gSys.tickOn;

    /* the keys are updated once per period, for the auto-repeat */
    if (++gSys.keyTimer >= gSys.keyPeriod)
    {
        update_key_state(REG_KEYINPUT ^ 0xFFFF, KEY_SLOT_PAD);
        gSys.keyTimer = 0;
    }

    if (!gSys.oamHold)
    {
        /* swap the OAM buffers; the new one is hidden, keeping the old one's attr3 (affine params) */
        gSys.oamBank ^= gSys.oamSwap;
        gSys.oamCur = (u16 *)gSys.oam[gSys.oamBank];

        OamSlot *dst = (OamSlot *)gSys.oamCur;
        OamSlot *src = (OamSlot *)gSys.oam[gSys.oamBank ^ gSys.oamSwap];
        for (u32 i = 128; i != 0; i--, dst++, src++)
        {
            dst->attr01 = OAM_HIDDEN;
            dst->attr2.half = 0;
            dst->attr3 = src->attr3;
        }
    }

    /* the keys are read here, unless a link runs or polling is off */
    if (gMultiLink == NULL && gSys.noPoll == 0)
        poll_keys();
}

/* ==========================================================================
 * The VBlank interrupt handler
 * ========================================================================== */

/* The VBlank interrupt handler: shows what the last frame prepared (I/O registers, OAM, palettes, queued
   DMAs) and drives the sound. */
static void vblank_irq_callback(void)
{
    multi_link_vblank();
    if (gSys.vcountMode == 0)
        sound_flip_buffer();

    copy_shadow_to_io();

    if (!gSys.cpuCopy)
    {
        DmaCopy32(3, gSys.oam[gSys.oamBank ^ gSys.oamSwap], OAM, sizeof(gSys.oam[0]));
    }
    else
    {
        MEM_COPY(gSys.oam[gSys.oamBank ^ gSys.oamSwap], (u8 *)OAM, sizeof(gSys.oam[0]));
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
static void flush_palette_blocks(void)
{
    u16 *src;
    u16 *dst;

    /* the palette mask allows no palette: nothing to do */
    if (gSys.palMask == 0)
        return;

    /* one bit per palette: the object palettes above the background ones */
    u32 dirty = (gSys.objPalDirty << 16) | gSys.bgPalDirty;
    dirty &= gSys.palMask;

    /* the DMA copies the palettes, unless the CPU copy is set */
    if (gSys.cpuCopy == 0)
    {
        src = BG_PALETTE(0);
        dst = (u16 *)PLTT;

        while (dirty != 0)
        {
            if ((dirty & 1) != 0)
            {
                DmaCopy32(3, src, dst, PALETTE_SIZE);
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
                CpuFastCopy(src, dst, PALETTE_SIZE);

            src += 16;
            dst += 16;
            dirty >>= 1;
        }
    }

    /* the palettes are clean again */
    gSys.bgPalDirty = 0;
    gSys.objPalDirty = 0;
}

/* ==========================================================================
 * Copying and filling memory, at once or queued
 * ========================================================================== */

/* Copies len bytes, 16 or 32 bits at a time. Returns 0 if the queue is full. */
u32 dma_copy_or_queue(const void *src, void *dst, u32 len, u32 bits, u32 when)
{
    /* at once: copied now; otherwise the request is queued */
    if (when == DMA_AT_ONCE)
    {
        if (bits == 32)
        {
            /* the CPU copies when cpuCopy is set, otherwise the DMA */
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
        /* no interrupt while the queue is changed */
        REG_IME = 0;

        DmaQueueEntry *entry = gSys.dmaQueue;

        /* the entry for this destination, or the first free one */
        for (u32 i = DMA_QUEUE_ENTRIES; i != 0; i--, entry++)
        {
            if (entry->dst != NULL)
            {
                if (entry->dst != dst)
                    continue;
            }
            else
            {
                gSys.dmaCount++;
            }

            /* the request is stored in the entry */
            entry->src = (u32)src;
            entry->dst = dst;
            entry->len = len;
            entry->isFill = 0;

            u32 is32 = bits == 32;
            entry->is32 = is32;
            entry->keep = when;

            /* the DMA control word: 32-bit or 16-bit units, enabled */
            if (bits == 32)
                entry->control = ((DMA_ENABLE | DMA_32BIT) << 16) | (len / 4);
            else
                entry->control = (DMA_ENABLE << 16) | (len / 2);

            /* interrupts are back on, the request is queued */
            REG_IME = 1;
            return 1;
        }

        /* the queue is full: the request is refused */
        REG_IME = 1;
        return 0;
    }

    return 1;
}

/* Like dma_copy_or_queue, but fills with a value. */
u32 dma_fill_or_queue(u32 value, void *dst, u32 len, u32 bits, u32 when)
{
    /* as for copies: now, or queued for the VBlank */
    if (when == DMA_AT_ONCE)
    {
        if (bits == 32)
        {
            gMemFill(value, dst, len);
        }
        else if (gSys.cpuCopy)
        {
            CpuFill16(value, dst, len);
        }
        else
        {
            DmaFill16(3, value, dst, len);
        }
    }
    else
    {
        REG_IME = 0;

        DmaQueueEntry *entry = gSys.dmaQueue;
        for (u32 i = DMA_QUEUE_ENTRIES; i != 0; i--, entry++)
        {
            if (entry->dst != NULL)
            {
                if (entry->dst != dst)
                    continue;
            }
            else
            {
                gSys.dmaCount++;
            }

            /* for a fill the source is the fill value itself */
            entry->src = value;
            entry->dst = dst;
            entry->len = len;
            entry->isFill = 1;

            u32 is32 = bits == 32;
            entry->is32 = is32;
            entry->keep = when;

            /* the DMA control word: the source stays the same */
            if (bits == 32)
                entry->control = ((DMA_ENABLE | DMA_32BIT | DMA_SRC_FIXED) << 16) | (len / 4);
            else
                entry->control = ((DMA_ENABLE | DMA_SRC_FIXED) << 16) | (len / 2);

            REG_IME = 1;
            return 1;
        }

        REG_IME = 1;
        return 0;
    }

    return 1;
}

/* Takes the entry for dst out of the DMA queue. */
u32 dma_cancel_request(void *dst)
{
    for (s32 i = 0; i < gSys.dmaCount; i++)
    {
        if (gSys.dmaQueue[i].dst == dst)
        {
            REG_IME = 0;

            for (s32 j = i + 1; i < gSys.dmaCount - 1; i++, j++)
            {
                DmaQueueEntry *queue = gSys.dmaQueue;

                queue[i] = queue[j];
            }

            DmaQueueEntry *queue = gSys.dmaQueue;
            queue[i].src = 0;
            queue[i].dst = NULL;
            gSys.dmaCount--;
            REG_IME = 1;
            return 1;
        }
    }

    return 0;
}

/* ==========================================================================
 * Running the DMA queue in VBlank
 * ========================================================================== */

/* Runs the queue as far as the VBlank lasts, drops the entries that are done and closes the gaps. */
static void dma_queue_drain(void)
{
    DmaQueueEntry *e;
    s32 i;

    /* the DMA does the queue, unless cpuCopy is set */
    if (!gSys.cpuCopy)
    {
        u32 n;

        e = gSys.dmaQueue;
        for (n = gSys.dmaCount; n != 0; n--, e++)
        {
            /* the loop stops when the VBlank is over */
            if (!(REG_DISPSTAT & DISPSTAT_VBLANK_FLAG))
                break;

            /* copies go to DMA; fills go to the fill routines */
            if (e->isFill == 0)
            {
                DmaSet(3, e->src, e->dst, e->control);
            }
            else if (e->is32 != 0)
            {
                gMemFill(e->src, e->dst, e->len);
            }
            else
            {
                vu16 fill = e->src;

                DmaSet(3, &fill, e->dst, e->control);
            }

            /* entries not kept are done now and drop out */
            if (e->keep == 0)
                e->dst = NULL;
        }
    }
    else
    {
        u32 n;

        e = gSys.dmaQueue;
        for (n = gSys.dmaCount; n != 0; n--, e++)
        {
            if (!(REG_DISPSTAT & DISPSTAT_VBLANK_FLAG))
                break;

            if (e->isFill == 0)
            {
                if (e->is32 != 0)
                    MEM_COPY((void *)e->src, e->dst, e->len);
                else
                    CpuCopy16(e->src, e->dst, e->len);
            }
            else if (e->is32 != 0)
            {
                gMemFill(e->src, e->dst, e->len);
            }
            else
            {
                CpuFill16(e->src, e->dst, e->len);
            }

            if (e->keep == 0)
                e->dst = NULL;
        }
    }

    /* the gaps left by done entries are closed */
    for (i = 0, e = gSys.dmaQueue; i < gSys.dmaCount - 1; i++, e++)
    {
        if (e->dst == NULL)
        {
            if (dma_queue_fill_gap(e, i) == gSys.dmaCount)
                break;
        }
    }

    s32 count = 0;

    DmaQueueEntry *p = gSys.dmaQueue;

    /* the queue now ends at the first free entry */
    while (p->dst != NULL)
    {
        p++;
        count++;
    }

    gSys.dmaCount = count;
}

/* ==========================================================================
 * The LCD registers and the keys
 * ========================================================================== */

/* Copies the shadow of the LCD I/O registers to the hardware, register by register: halfwords where a
   register has 16 bits and nothing behind it, words otherwise. */
void copy_shadow_to_io(void)
{
    u32 *src = (u32 *)EWRAM_START;
    u32 *dst = (u32 *)REG_BASE;

    /* DISPCNT */
    *(u16 *)dst = *(u16 *)src;
    src++;
    dst++;

    /* DISPSTAT */
    *(u16 *)dst = *(u16 *)src;
    src++;
    dst++;
    *dst++ = *src++; /* BG0CNT, BG1CNT */
    *dst++ = *src++; /* BG2CNT, BG3CNT */
    *dst++ = *src++; /* BG0HOFS, BG0VOFS */
    *dst++ = *src++; /* BG1HOFS, BG1VOFS */
    *dst++ = *src++; /* BG2HOFS, BG2VOFS */
    *dst++ = *src++; /* BG3HOFS, BG3VOFS */

    *dst++ = *src++; /* BG2PA, BG2PB */
    *dst++ = *src++; /* BG2PC, BG2PD */
    *dst++ = *src++; /* BG2X */
    *dst++ = *src++; /* BG2Y */
    *dst++ = *src++; /* BG3PA, BG3PB */
    *dst++ = *src++; /* BG3PC, BG3PD */
    *dst++ = *src++; /* BG3X */
    *dst++ = *src++; /* BG3Y */

    *dst++ = *src++; /* WIN0H, WIN1H */
    *dst++ = *src++; /* WIN0V, WIN1V */
    *dst++ = *src++; /* WININ, WINOUT */

    /* MOSAIC */
    *(u16 *)dst = *(u16 *)src;
    src++;
    dst++;
    *dst++ = *src++; /* BLDCNT, BLDALPHA */

    /* BLDY */
    *(u16 *)dst = *(u16 *)src;
    src++;
    dst++;
}

/* Makes the keys the game reads (keys[1]) out of the pad's (keys[0]): turns and swaps the d-pad as the
   settings say and adds forced keys. */
void poll_keys(void)
{
    u8 dpad[4];
    u16 keys = gSys.keys[KEY_SLOT_PAD].held & gSys.keyMask;

    /* the d-pad is taken apart into four values */
    dpad[PAD_UP] = (keys >> 6) & 1;
    dpad[PAD_RIGHT] = (keys >> 4) & 1;
    dpad[PAD_DOWN] = (keys >> 7) & 1;
    dpad[PAD_LEFT] = (keys >> 5) & 1;

    /* the d-pad is turned as the setting says, a quarter turn a step */
    for (s32 turn = 0; turn < gSys.dpadTurns; turn++)
    {
        u8 up = dpad[PAD_UP];

        dpad[PAD_UP] = dpad[PAD_LEFT];
        dpad[PAD_LEFT] = dpad[PAD_DOWN];
        dpad[PAD_DOWN] = dpad[PAD_RIGHT];
        dpad[PAD_RIGHT] = up;
    }

    /* up and down are swapped when the setting asks for it */
    if (gSys.swapUpDown)
    {
        u8 held = dpad[PAD_UP];

        dpad[PAD_UP] = dpad[PAD_DOWN];
        dpad[PAD_DOWN] = held;
    }

    if (gSys.swapRightLeft)
    {
        u8 held = dpad[PAD_RIGHT];

        dpad[PAD_RIGHT] = dpad[PAD_LEFT];
        dpad[PAD_LEFT] = held;
    }

    /* the d-pad bits are replaced by the turned and swapped ones */
    keys &= 0xFF0F;
    keys |= (dpad[PAD_UP] << 6) | (dpad[PAD_RIGHT] << 4) | (dpad[PAD_DOWN] << 7) | (dpad[PAD_LEFT] << 5);
    gSys.keys[KEY_SLOT_GAME].held &= ~gSys.keysOnce;
    update_key_state(keys | gSys.keysForced | gSys.keysOnce, KEY_SLOT_GAME);
    gSys.keysOnce = 0;
}

/* Finds the keys pressed and released, and the auto-repeat of each group of gKeyRepeatMaskPairs: after
   `delay` frames, then every `interval` frames. */
static void update_key_state(u32 keys, u32 slot)
{
    KeyRecord *rec = &gSys.keys[slot];
    u32 now = (keys << 22) >> 22; /* the 10 key bits */

    rec->pressed = now & ~rec->held;
    rec->released = rec->held & ~now;
    u32 fired = 0;
    u32 held = rec->held;

    for (u32 i = 0; i < 8; i++)
    {
        u32 down = gKeyRepeatMaskPairs[i] & now;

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

/* ==========================================================================
 * Restarting, interrupts and sleep
 * ========================================================================== */

void restart_game(void)
{
    gSys.resetting = 1;
    DmaStop(0);
    DmaStop(1);
    DmaStop(2);
    DmaStop(3);
    soft_reset(RESET_ALL_BUT_RAM);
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

static void irq_nop(void) {}

void oam_affine_identity_init(void)
{
    u16 *oamBuf = (u16 *)gSys.oam[gSys.oamBank];

    for (s32 i = 32; i != 0; i--, oamBuf += 16)
    {
        oamBuf[3] = 0x100;
        oamBuf[7] = 0;
        oamBuf[11] = 0;
        oamBuf[15] = 0x100;
    }
}

/* Stops the console until L, R and Select are pressed together. KEY_IRQ_ENABLE is not set. */
static void sleep_until_key(void)
{
    u16 dispcnt = REG_BUF_DISPCNT;

    REG_DISPCNT = DISPCNT_FORCED_BLANK;
    REG_BUF_DISPCNT = REG_DISPCNT;
    REG_KEYCNT = KEY_IRQ_ALL | L_BUTTON | R_BUTTON | SELECT_BUTTON;

    REG_IME = 0;
    u16 ie = REG_IE;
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

/* Sets the play time and starts counting. */
void start_play_time(u32 frames)
{
    gSys.playTime = frames;
    gSys.tickOn = 1;
}

void sys_unused_nop(void) {}
