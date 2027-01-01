#ifndef GUARD_MARIO_BROS_BOOT_MAIN_H
#define GUARD_MARIO_BROS_BOOT_MAIN_H

#include "global.h"
#include "mario_bros/sprite.h"

/* The program that a console without a cartridge gets first when a battle of Mario Bros. begins (config/mario_bros_boot):
 * it receives the battle over the link cable and shows Mario on his way while it comes. The console that sends the
 * battle runs it, too. */

typedef void BootFn(void);

/* BootMain.phase: index into gBootPhaseTable */
enum BootPhase
{
    BOOT_PHASE_INIT,
    BOOT_PHASE_FADE_IN,
    BOOT_PHASE_RECEIVE,
    BOOT_PHASE_WAIT,
    BOOT_PHASE_START_BATTLE,
    BOOT_PHASE_FAILED
};

struct BootMain
{
    /* 000 */ vu16 vblankFlag; /* bit 0 is set by the VBlank interrupt */
    /* 002 */ u16 heldKeys;
    /* 004 */ u16 pressedKeys;           /* new in this frame */
    /* 008 */ u32 irqHandlerCode[0x200]; /* copy of boot_irq_handler */

    /* 808 */ u8 unused808;
    /* 809 */ u8 phase; /* enum BootPhase */
    /* 80A */ u8 frameCounter;
    /* 80B */ u8 unused80B;
    /* 80C */ u8 unused80C;
    /* 80D */ u8 oamCount; /* entries of gBootOam in use */
    /* 80E */ u8 oamTail;  /* never read */

    /* 810 */ u16 bg0vofs; /* never read */
    /* 812 */ u16 dispcnt;
    /* 814 */ u16 waitTimer;
    /* 816 */ u16 bgPalette[256]; /* never read */
    /* A16 */ u16 objPalette[256];
    /* C16 */ u16 unusedC16;
    /* C18 */ u16 bgTarget[16];  /* the sky gets these colours step by step */
    /* C38 */ u16 objTarget[16]; /* and the clouds these */
};

extern struct BootMain gBoot;
extern struct MbOam gBootOam[128];

/* copies of registers, which the VBlank takes over */
extern u16 gBootBg0Hofs;
extern u16 gBootBldcnt;
extern u16 gBootBldalpha;
extern u16 gBootBldy;
extern u8 gBootBlendChanged;

void boot_irq_handler(void); /* crt0.s */

void boot_init(void);
void boot_main(void);
void boot_vblank_intr(void);
void boot_update_keys(void);
void boot_irq_nop(void);
void boot_fill_oam_shadow(void);
void boot_screen_off(void);
u8 boot_brighter(void);
u8 boot_darker(void);
u8 boot_blend_step(void);
void boot_fade_palette(u16 *palette, const u16 *target);

#endif /* GUARD_MARIO_BROS_BOOT_MAIN_H */
