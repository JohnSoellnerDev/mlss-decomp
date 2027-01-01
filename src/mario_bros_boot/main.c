/* The frame of the program that receives the battle of Mario Bros.: start, main loop, interrupts, keys and fades. This
 * program was compiled without optimization. */

#include "mario_bros_boot/main.h"
#include "agb/libagbsyscall.h"
#include "mario_bros_boot/receive.h"

#define IRQ_HANDLER_COUNT 13

struct BootMain gBoot;
struct MbOam gBootOam[128];
BootFn *gBootIrqHandlerTable[IRQ_HANDLER_COUNT]; /* the interrupt handler of crt0.s looks here */

u16 gBootBg0Hofs;
u16 gBootBldcnt;
u16 gBootBldalpha;
u16 gBootBldy;
u8 gBootBlendChanged;

/* the transfer: receive.c */
u8 gBootPlayer;
u8 gBootPartnerCount;
u8 gBootLinkState;
u8 gBootReceiving;
u8 gBootComplete;
u32 gBootBytesDone;
u32 gBootBytesTotal;

u8 gBootBlock;
const u8 *gBootBlockSource[BOOT_BLOCK_COUNT];
u8 *gBootBlockBuffer[BOOT_BLOCK_COUNT];
u8 *gBootBlockEnd[BOOT_BLOCK_COUNT];
const u32 *gBootSendPos;
u32 *gBootRecvPos;
u32 *gBootRecvEnd;
u32 gBootSendSum;
u32 gBootRecvSum;
u8 gBootUnused1;       /* only cleared */
u8 gBootUnused2[0xC0]; /* nothing uses it */

BootFn *const gBootIrqHandlers[IRQ_HANDLER_COUNT] = {
#include "data/mario_bros_boot/main/gBootIrqHandlers.inc"
};

/* Clears the memory and prepares the interrupts. */
void boot_init(void)
{
    DmaFill32(3, 0, IWRAM_START, 0x7C00);
    DmaFill16(3, 0, VRAM, 0x18000);
    DmaFill16(3, 0, BG_PLTT, 0x400);

    /* the number of this console is still in the register from the transfer of this program */
    gBootPlayer = (*(vu8 *)REG_ADDR_SIOCNT & SIO_ID) >> 4;
    register_ram_reset(RESET_SIO_REGS);

    DmaCopy16(3, boot_irq_handler, gBoot.irqHandlerCode, sizeof(gBoot.irqHandlerCode));
    INTR_VECTOR = gBoot.irqHandlerCode;
    DmaFill32(3, 0, OAM, 0x400);

    gBoot.unused808 = gBoot.phase = BOOT_PHASE_INIT;
    gBoot.unused80C = 0;
    gBootBlendChanged = false;
}

void boot_main(void)
{
    boot_init();
    DmaCopy32(3, gBootIrqHandlers, gBootIrqHandlerTable, sizeof(gBootIrqHandlerTable));

    while (1)
    {
        boot_update_keys();
        boot_fill_oam_shadow();
        gBoot.frameCounter++;
        boot_phase_step();
        CpuFastCopy(gBootOam, OAM, sizeof(gBootOam));

        gBoot.vblankFlag &= ~1;

        while (1)
        {
            if (gBoot.vblankFlag & 1)
                break;
        }

        gBoot.vblankFlag &= ~1;
        REG_BG0HOFS = gBootBg0Hofs;

        if (gBootBlendChanged)
        {
            REG_BLDCNT = gBootBldcnt;
            REG_BLDALPHA = gBootBldalpha;
            REG_BLDY = gBootBldy;
            gBootBlendChanged = false;
        }
    }
}

void boot_vblank_intr(void)
{
    REG_IF = gBoot.vblankFlag = 1;
}

void boot_update_keys(void)
{
    u16 keys = ~REG_KEYINPUT;

    gBoot.pressedKeys = keys & (keys ^ gBoot.heldKeys);
    gBoot.heldKeys = keys;
}

/* The handler of all interrupts that do not come */
void boot_irq_nop(void) {}

const struct MbOam gBootEmptyOam = {
#include "data/mario_bros_boot/main/gBootEmptyOam.inc"
};

void boot_fill_oam_shadow(void)
{
    s32 i;

    for (i = 0; i < 128; i += 2)
    {
        gBootOam[i] = gBootEmptyOam;
        gBootOam[i + 1] = gBootEmptyOam;
    }

    gBoot.oamCount = 0;
    gBoot.oamTail = 111;
}

void boot_screen_off(void)
{
    REG_DISPCNT = DISPCNT_FORCED_BLANK;
    REG_IE = 0;
    REG_DISPSTAT = 0;
    boot_fill_oam_shadow();
    DmaCopy32(3, gBootOam, OAM, sizeof(gBootOam));
}

/* One step out of the white (or black) of a fade. Returns 1 at its end. */
u8 boot_brighter(void)
{
    gBootBldy--;

    if (gBootBldy)
        return false;
    else
        return true;
}

/* One step into it. Returns 1 at its end. */
u8 boot_darker(void)
{
    gBootBldy++;

    if (gBootBldy < 16)
        return false;
    else
        return true;
}

/* The blended sprites get one step more transparent. Returns 1 when nothing is left of them. */
u8 boot_blend_step(void)
{
    u16 alpha = gBootBldalpha;

    alpha += BLDALPHA_BLEND(0, 1) - BLDALPHA_BLEND(1, 0);
    gBootBldalpha = alpha;

    if (alpha < BLDALPHA_BLEND(0, 16))
        return false;
    else
        return true;
}

/* Brings 16 colors one step closer to others. */
void boot_fade_palette(u16 *palette, const u16 *target)
{
    u16 red, green, blue;
    u16 targetRed, targetGreen, targetBlue;
    u8 i;

    for (i = 0; i < 16; i++)
    {
        red = palette[i] & 0x1F;
        green = palette[i] & 0x3E0;
        blue = palette[i] & 0x7C00;
        targetRed = target[i] & 0x1F;
        targetGreen = target[i] & 0x3E0;
        targetBlue = target[i] & 0x7C00;

        if (red < targetRed)
            red++;
        else if (red > targetRed)
            red--;

        if (green < targetGreen)
            green += 1 << 5;
        else if (green > targetGreen)
            green -= 1 << 5;

        if (blue < targetBlue)
            blue += 1 << 10;
        else if (blue > targetBlue)
            blue -= 1 << 10;

        palette[i] = red | green | blue;
    }
}
