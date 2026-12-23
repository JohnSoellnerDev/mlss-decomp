/* Writes the flags and variables of the game into the save slot that is played. */

#include "global.h"
#include "system/save_slots.h"
#include "system/save_slot.h"

void save_slot_store(void)
{
    save_slot_store_vars();
}
