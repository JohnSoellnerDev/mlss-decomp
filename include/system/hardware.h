#ifndef GUARD_SYSTEM_HARDWARE_H
#define GUARD_SYSTEM_HARDWARE_H

#include "global.h"

void copy_shadow_to_io(void);
void poll_keys(void);
void update_key_state(u32 keys, u32 slot);
void restart_game(void);
void sys_unused_nop(void);
void start_play_time(u32 frames);
void sleep_until_key(void);
void oam_affine_identity_init(void);
void irq_nop(void);

/* The entries of gIrqHandlerTable */
enum IrqSlot
{
    IRQ_SLOT_TIMER3,
    IRQ_SLOT_SERIAL,
    IRQ_SLOT_VBLANK,
    IRQ_SLOT_VCOUNT,
    IRQ_SLOT_HBLANK,
};

void set_irq_callback(u32 slot, void *handler);

#endif /* GUARD_SYSTEM_HARDWARE_H */
