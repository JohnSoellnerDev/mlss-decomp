#ifndef GUARD_SYSTEM_SAVE_SLOTS_H
#define GUARD_SYSTEM_SAVE_SLOTS_H

#include "global.h"

/* Copies the live game state to and from the selected save slot. */

void load_save_slot(void);
void store_save_slot(void);

#endif /* GUARD_SYSTEM_SAVE_SLOTS_H */
