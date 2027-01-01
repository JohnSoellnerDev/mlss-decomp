#ifndef GUARD_SYSTEM_HARDWARE_H
#define GUARD_SYSTEM_HARDWARE_H

#include "global.h"

void copy_shadow_to_io(void);
void poll_keys(void);
void restart_game(void);
void sys_unused_nop(void);
void start_play_time(u32 frames);
void oam_affine_identity_init(void);

/* The entries of gIrqHandlerTable */
enum IrqSlot
{
    IRQ_SLOT_TIMER3,
    IRQ_SLOT_SERIAL,
    IRQ_SLOT_VBLANK,
    IRQ_SLOT_VCOUNT,
    IRQ_SLOT_HBLANK,
    IRQ_SLOT_COUNT = 14
};

void set_irq_callback(u32 slot, void *handler);

#endif /* GUARD_SYSTEM_HARDWARE_H */
