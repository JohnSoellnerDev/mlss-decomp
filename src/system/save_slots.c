/* Copies the live game state to and from the selected save slot. */

#include "global.h"
#include "system/save_slots.h"

extern u32 gUnk_03000FFC;
extern u32 gUnk_03000D40;
extern u32 gUnk_03000FC0;
void cpu_set(const void *src, void *dst, u32 ctl);
/* Loads the selected save slot back into the live game state (gUnk_03000FC0), the reverse of
 * store_save_slot: the 0xDB-word variable block from slot +0x1DC is DMA'd to +0x20, and the 0xD4-word block at
 * slot +0x548 is copied to +0x394. The slot is picked from gUnk_03000D40 bits 2-3 and sits 0x6F8 bytes apart from 0x10. */
void load_save_slot(void)
{
    u8 *slot = (u8 *)gUnk_03000FFC + (((gUnk_03000D40 << 0x1C) >> 0x1E) * 0x6F8 + 0x10);
    {
        vu32 *dma = (vu32 *)REG_ADDR_DMA3SAD;
        dma[0] = (u32)(slot + 0x1DC);
        dma[1] = (u32)((u8 *)gUnk_03000FC0 + 0x20);
        dma[2] = 0x840000DB;
        dma[2];
    }
    cpu_set(slot + 0x548, (u8 *)gUnk_03000FC0 + 0x394, 0xD4);
}

/* Writes the live game state (gUnk_03000FC0) into the selected save slot of the EEPROM save image
 * (gUnk_03000FFC). The slot is picked from gUnk_03000D40 bits 2-3 and sits 0x6F8 bytes apart from 0x10.
 * Two DMA-style copies: the 0xDB-word variable block from +0x20, and the 0xD4-word block at +0x394. */
void store_save_slot(void)
{
    u8 *slot = (u8 *)gUnk_03000FFC + (((gUnk_03000D40 << 0x1C) >> 0x1E) * 0x6F8 + 0x10);
    {
        vu32 *dma = (vu32 *)REG_ADDR_DMA3SAD;
        dma[0] = (u32)((u8 *)gUnk_03000FC0 + 0x20);
        dma[1] = (u32)(slot + 0x1DC);
        dma[2] = 0x840000DB;
        dma[2];
    }
    cpu_set((u8 *)gUnk_03000FC0 + 0x394, slot + 0x548, 0xD4);
}
