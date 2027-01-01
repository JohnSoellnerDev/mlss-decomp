#ifndef GUARD_MARIO_BROS_PAUSE_H
#define GUARD_MARIO_BROS_PAUSE_H

#include "global.h"

#define PAUSE_BOX_COLUMNS 7

u32 mb_byte_to_bcd(u8 number);
void mb_pause_menu(u16 keys);

#endif /* GUARD_MARIO_BROS_PAUSE_H */
