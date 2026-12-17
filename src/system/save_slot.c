/* Writes the current save slot to the save area. */

#include "global.h"
#include "system/save_slots.h"
#include "system/save_slot.h"

/* Writes the current save slot out to the save area (store_save_slot does the copy). */
void save_slot_store(void)
{
    store_save_slot();
}
