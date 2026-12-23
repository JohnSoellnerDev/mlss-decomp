/* The flags and variables of the game, copied to and from the save slot that is played */

#include "global.h"
#include "struct/save_file.h"
#include "system/save_slots.h"
#include "agb/libagbsyscall.h"
#include "struct/game_vars.h"

/* Puts the flags and variables of the chosen save slot into the game. */
void save_slot_load_vars(void)
{
    struct SaveSlot *slot = &gSaveFile->slots[gSaveSlotCtl.bits.slot];

    DmaCopy32(3, slot->data.flags, gGameVars->flags, sizeof(slot->data.flags));

    CpuCopy16(slot->data.vars, gGameVars->vars16, sizeof(slot->data.vars));
}

/* The other way round */
void save_slot_store_vars(void)
{
    struct SaveSlot *slot = &gSaveFile->slots[gSaveSlotCtl.bits.slot];

    DmaCopy32(3, gGameVars->flags, slot->data.flags, sizeof(slot->data.flags));

    CpuCopy16(gGameVars->vars16, slot->data.vars, sizeof(slot->data.vars));
}
