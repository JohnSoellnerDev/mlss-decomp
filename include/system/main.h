#ifndef GUARD_SYSTEM_MAIN_H
#define GUARD_SYSTEM_MAIN_H

#include "global.h"
#include "struct/task.h"

struct LinkState;

#define IRQ_HANDLER_SIZE 0x300

extern void (*gIrqHandlerTable[])(void); /* enum IrqSlot */
extern u8 irq_handler[];                 /* the interrupt handler (system/crt0.s) */
extern u8 gIrqHandlerCode[];             /* the RAM copy of irq_handler */

/* The stacks at the end of IWRAM, from below: that of the unpack task (system/unpack_task.s), the main one
 * and that of the interrupts. The heap ends below them. */
extern u32 gUnpackStackTop; /* a word in the start code (system/crt0.s) */

#define UNPACK_STACK_SIZE 0x200

/* The task that shows the Game Boy Player logo at boot. The player only answers a game that shows it. */
class GbPlayerLogoTask : public Task
{
public:
    s8 timer; /* frames left in the current state */
    u8 filler1D;
    u16 keys; /* d-pad keys held this frame */
    u16 prevKeys;
    u8 filler22[2];
    u32 dpadPressTime; /* counter when all four directions were last pressed together */
    u32 prevDpadPressTime;
    void (*onDone)(void); /* runs once the picture has faded out */

    GbPlayerLogoTask(u8 prio, const char *tag, void (*onDone)(void));
    ~GbPlayerLogoTask();
    virtual void run();
};

extern LinkState *gMultiLink;

/* A packet of the multiplayer link */
struct LinkPacket
{
    u8 counter;
    u8 missing;   /* the GBAs that are connected, but sent nothing (bit per ID) */
    u16 checksum; /* makes the ten halfwords sum to 0xFFF3 */
    u8 data[0x10];
    u8 filler14[4];
};

void agb_main(void);
void frame_update(void);

#endif /* GUARD_SYSTEM_MAIN_H */
