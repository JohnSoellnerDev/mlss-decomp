#ifndef GUARD_STRUCT_BG_SLOT_ENTRY_H
#define GUARD_STRUCT_BG_SLOT_ENTRY_H

#include "global.h"

/* gBgSlotTable[gAreaLayerCfg[0xB] & 0x1F]: the line-scroll display setup of a map (line_scroll_init). */
struct BgSlotEntry
{
    u16 index : 2;   /* -> displayIndex585 */
    u16 flag : 1;    /* -> display597 */
    u16 val588 : 4;  /* -> display588 */
    u16 val58C : 4;  /* -> display58C */
    u16 val58A : 5;  /* -> display58A */
    u8 val586;
    u8 val587;
} __attribute__((packed, aligned(2)));

#endif // GUARD_STRUCT_BG_SLOT_ENTRY_H
