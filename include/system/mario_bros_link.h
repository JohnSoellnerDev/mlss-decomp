#ifndef GUARD_SYSTEM_MARIO_BROS_LINK_H
#define GUARD_SYSTEM_MARIO_BROS_LINK_H

#include "global.h"

void sio_irq_send_idle(void);
void sio_stop(void);
void sio_start_multi(void);
bool save_mario_bros_record(void);

#endif /* GUARD_SYSTEM_MARIO_BROS_LINK_H */
