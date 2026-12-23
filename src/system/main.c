/* The start of the game and the frame: memory, interrupts, the main loop, what a VBlank does. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "math/mt19937.h"
#include "menu/format_screen.h"
#include "menu/title_screen.h"
#include "struct/reset_info.h"
#include "struct/sys.h"
#include "struct/title_screen.h"
#include "system/dma_queue.h"
#include "system/gbplayer.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/main.h"
#include "system/mario_bros_link.h"
#include "system/multi_link.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/session.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"

extern const u8 gHeapTagBootTextbox[];
extern const u8 gHeapTagBootScene[];
extern const u8 gHeapTagGbPlayerLogo[];
extern u8 iwram_math_start[];
extern u8 gIrqHandlerCode[];
extern u8 irq_handler[];

/* The heap tags of the system's own blocks lie in one table with the words of the Game Boy Player
 * handshake. */
#define HEAP_TAG_DMA_QUEUE (gHeapTags + 0x08)
#define HEAP_TAG_MATH (gHeapTags + 0x10)
#define HEAP_TAG_MEMORY (gHeapTags + 0x18)
#define HEAP_TAG_RANDOM (gHeapTags + 0x20)

/* A+B+Select+Start resets the game; L+R+Select puts it to sleep. */
#define SOFT_RESET_KEYS (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON)
#define SLEEP_KEYS (L_BUTTON | R_BUTTON | SELECT_BUTTON)

#define WAITCNT_ROM_FAST (WAITCNT_PREFETCH | WAITCNT_ROM_3_1)
#define DMA_QUEUE_SIZE (DMA_QUEUE_ENTRIES * sizeof(struct DmaQueueEntry))

void agb_main(void)
{
    u32 fill;
    s32 i;
    u64 *oam;
    void *queue;
    u32 valid;

    REG_WAITCNT = WAITCNT_ROM_FAST;
    if (gResetInfo.bootMode == BOOT_MARIO_BROS)
        __mario_bros_start_from_thumb();
    REG_SOUNDCNT_L = 0;
    REG_SOUNDCNT_H &= ~0x3300; /* both FIFOs off on both sides */
    register_ram_reset(RESET_ALL_BUT_RAM);
    REG_WAITCNT = WAITCNT_ROM_FAST;
    CpuFillFrom(fill, 0, (void *)IWRAM_START, gUnpackStackTop - (IWRAM_START + UNPACK_STACK_SIZE));
    CpuFillFrom(fill, 0, (void *)EWRAM_START,
                EWRAM_END - EWRAM_START - sizeof(gResetInfo)); /* all but gResetInfo */
    gSys.gbPlayer = gResetInfo.gbPlayer;
    gSys.maySleep = false;
    REG_IME = 0;
    REG_IE = IRQ_GAMEPAK;
    REG_IME = 1;
    REG_DISPCNT = DISPCNT_FORCED_BLANK;
    REG_BUF_DISPCNT = DISPCNT_FORCED_BLANK;
    CpuFillFrom(fill, (u32)irq_nop, gIrqHandlerTable, 14 * sizeof(gIrqHandlerTable[0]));
    CpuCopy16(irq_handler, gIrqHandlerCode, 0x300);
    gIrqHandlerTable[IRQ_SLOT_VBLANK] = vblank_irq_callback;
    gSys.irqCallback = irq_nop;
    INTR_VECTOR = gIrqHandlerCode;
    init_heaps();
    gSys.dmaQueue = queue = heap_new_array(DMA_QUEUE_SIZE, 1, HEAP_TAG_DMA_QUEUE, 0);
    CpuFillFrom(fill, 0, queue, DMA_QUEUE_SIZE);
    oam = (u64 *)gSys.oam;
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
        gSys.mathRoutines =
            NEW(heap_new_array(((u32)gSineTable) - ((u32)iwram_math_start), 0, HEAP_TAG_MATH, 0));
    math_routines_init(gSys.mathRoutines);
    if (gSys.memRoutines == NULL)
        gSys.memRoutines = NEW(heap_new_array(iwram_sqrt - iwram_fill, 0, HEAP_TAG_MEMORY, 0));
    mem_routines_init(gSys.memRoutines);
    if (gSys.mt == NULL)
        gSys.mt = NEW(heap_new_array(sizeof(struct Mt19937), 1, HEAP_TAG_RANDOM, 0));
    mt19937_seed(gSys.mt, 0x49895963);
    valid = save_init();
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
        update_key_state((u16)(~REG_KEYINPUT), 0);
        if (gSys.lang == LANG_NONE)
            gSys.lang = gResetInfo.lang;
        gResetInfo.bootMode = BOOT_NORMAL;
        if (!gResetInfo.recordSaved)
        {
            gResetInfo.recordSaved = 0;
            save_error_screen_create(heap_new(sizeof(struct SaveErrorScreen), 0, gHeapTagBootTextbox, 0), 8,
                                     gHeapTagBootScene);
        }
        else
        {
            title_init(heap_new(sizeof(struct TitleScreen), 0, gHeapTagBootScene, 0), 8, gHeapTagBootScene,
                       2);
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
        __unpack_task_resume_from_thumb();
        frame_update();
    }
}

struct LinkState;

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
    if (gSys.playTime < U32_MAX)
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
        for (i = 128; i != 0; i--, dst++, src++)
        {
            dst->attr01 = OAM_HIDDEN;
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
        DmaCopy32(3, gSys.oam[gSys.oamBank ^ gSys.oamSwap], OAM, sizeof(gSys.oam[0]));
    }
    else
    {
        MEM_COPY((void *)gSys.oam[gSys.oamBank ^ gSys.oamSwap], (u8 *)OAM, sizeof(gSys.oam[0]));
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
    gSys.bgPalDirty = 0;
    gSys.objPalDirty = 0;
}

/* The multiplayer link between several GBAs (gMultiLink), set up by multi_link_open. */
struct LinkState
{
    u8 parent; /* SIO_MULTI_SD (8) on the parent GBA, 0 on a child */
    u8 phase; /* enum LinkPhase */
    u8 connected; /* bit per GBA that ever sent a packet */
    u8 received; /* bit per GBA whose packet came this frame */
    u8 packetReady; /* packet is finished */
    u8 packetsArrived; /* a whole transfer came in since the packets were taken */
    u8 sendRequested; /* parent: multi_link_request_send */
    u8 error; /* SIOCNT's error bit when the last transfer started */
    u8 settled; /* frames since the first GBA connected, up to 8 */
    u8 serialRan; /* the serial interrupt came since the last frame */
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
    u32 *code; /* heap copy of the serial IRQ handlers multi_link_take_packets and multi_link_serial_irq */
    u32 *code2; /* multi_link_serial_irq's copy inside it: the serial IRQ callback */
};
