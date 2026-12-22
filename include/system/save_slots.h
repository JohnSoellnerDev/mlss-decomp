#ifndef GUARD_SYSTEM_SAVE_SLOTS_H
#define GUARD_SYSTEM_SAVE_SLOTS_H

#include "global.h"

/* Copies the live game state to and from the selected save slot. */

void save_slot_load_vars(void);
void save_slot_store_vars(void);

#endif /* GUARD_SYSTEM_SAVE_SLOTS_H */
