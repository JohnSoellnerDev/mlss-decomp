/* Copies the live game state to and from the selected save slot. */

#include "global.h"
#include "struct/save_ctl.h"
#include "struct/save_file.h"
#include "system/save_slots.h"
#include "agb/libagbsyscall.h"
#include "globals.h"

/* Loads the selected save slot back into the live game state (gSaveData), the reverse of
 * store_save_slot: the 0xDB-word variable block from slot +0x1DC is DMA'd to +0x20, and the 0xD4-word block at
 * slot +0x548 is copied to +0x394. The slot is picked from gSaveSlotCtl bits 2-3 and sits 0x6F8 bytes apart from 0x10. */
void load_save_slot(void)
{
    struct SaveSlot *slot = &gSaveImageBuf->slots[gSaveSlotCtl.bits.slot];
    {
        vu32 *dma = (vu32 *)REG_ADDR_DMA3SAD;
        dma[0] = (u32)slot->flags;
        dma[1] = (u32)gSaveData->flags;
        dma[2] = 0x840000DB;
        dma[2];
    }

    cpu_set(slot->vars, gSaveData->vars16, 0xD4);
}

/* Writes the live game state (gSaveData) into the selected save slot of the EEPROM save image
 * (gSaveImageBuf). The slot is picked from gSaveSlotCtl bits 2-3 and sits 0x6F8 bytes apart from 0x10.
 * Two DMA-style copies: the 0xDB-word variable block from +0x20, and the 0xD4-word block at +0x394. */
void store_save_slot(void)
{
    struct SaveSlot *slot = &gSaveImageBuf->slots[gSaveSlotCtl.bits.slot];
    {
        vu32 *dma = (vu32 *)REG_ADDR_DMA3SAD;
        dma[0] = (u32)gSaveData->flags;
        dma[1] = (u32)slot->flags;
        dma[2] = 0x840000DB;
        dma[2];
    }

    cpu_set(gSaveData->vars16, slot->vars, 0xD4);
}
