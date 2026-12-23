#ifndef GUARD_SYSTEM_MULTI_LINK_H
#define GUARD_SYSTEM_MULTI_LINK_H

#include "global.h"

void multi_link_open(void);
void multi_link_close(void);
void multi_link_frame(void);
void multi_link_build_packet(void);
u8 multi_link_receive(u8 *base);
void multi_link_vblank(void);
void multi_link_request_send(void);

#endif /* GUARD_SYSTEM_MULTI_LINK_H */
