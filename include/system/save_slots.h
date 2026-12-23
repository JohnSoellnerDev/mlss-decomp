#ifndef GUARD_SYSTEM_SAVE_SLOTS_H
#define GUARD_SYSTEM_SAVE_SLOTS_H

#include "global.h"

union SaveSlotCtl;

void save_slot_load_vars(void);
void save_slot_store_vars(void);

extern union SaveSlotCtl gSaveSlotCtl; /* save/session state bits */

#endif /* GUARD_SYSTEM_SAVE_SLOTS_H */
