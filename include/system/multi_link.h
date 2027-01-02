#ifndef GUARD_SYSTEM_MULTI_LINK_H
#define GUARD_SYSTEM_MULTI_LINK_H

#include "global.h"

void multi_link_open(void);
void multi_link_close(void);
void multi_link_frame(void);
void multi_link_build_packet(void);
void multi_link_vblank(void);
void multi_link_request_send(void);

/* The routines that run in RAM (system/multi_link_irq.s) */
extern u8 multi_link_take_packets[];
extern u8 multi_link_take_packets_end[];
extern u8 multi_link_serial_irq[];
extern u8 multi_link_serial_irq_end[];

#endif /* GUARD_SYSTEM_MULTI_LINK_H */
