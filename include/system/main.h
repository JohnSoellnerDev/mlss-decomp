#ifndef GUARD_SYSTEM_MAIN_H
#define GUARD_SYSTEM_MAIN_H

#include "global.h"
#include "struct/task.h"

struct LinkState;

extern void (*gIrqHandlerTable[])(void); /* enum IrqSlot */
extern const u8 gHeapTags[];

/* The stacks at the end of IWRAM, from below: that of the unpack task (system/unpack_task.s), the main one and
   that of the interrupts. The heap ends below them. */
extern const u32 gUnpackStackTop; /* a word in the start code (system/crt0.s) */
#define UNPACK_STACK_SIZE 0x200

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

extern u8 gUnpackSuspended;
extern struct LinkState *gMultiLink;

/* A packet of the multiplayer link */
struct LinkPacket
{
    u8 counter;
    u8 missing; /* the GBAs that are connected, but sent nothing (bit per ID) */
    u16 checksum; /* makes the ten halfwords sum to 0xFFF3 */
    u8 data[0x10];
    u8 filler14[4];
};

/* The entries of the interrupt handler table, for set_irq_callback */
enum IrqSlot
{
    IRQ_SLOT_TIMER3,
    IRQ_SLOT_SERIAL,
    IRQ_SLOT_VBLANK,
    IRQ_SLOT_VCOUNT,
    IRQ_SLOT_HBLANK,
};

void agb_main(void);
void frame_update(void);
void vblank_irq_callback(void);
void flush_palette_blocks(void);

#endif /* GUARD_SYSTEM_MAIN_H */
