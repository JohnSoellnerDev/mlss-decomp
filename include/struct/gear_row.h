#ifndef GUARD_STRUCT_GEAR_ROW_H
#define GUARD_STRUCT_GEAR_ROW_H

#include "global.h"

/* A row of gRowTable and gRowTableC (20 bytes): the stats of the gear's two bonuses and its icon
 * tile offset. */
struct GearRow
{
    u8 ***names; /* per language: name, description */
    u16 price4;
    u8 stat1; /* stat kind of the first bonus */
    u8 filler7;
    u16 amount1;
    u8 stat2; /* stat kind of the second bonus; menus draw values below 100 as a gTileInfoTbl icon */
    u8 fillerB;
    u16 amount2;
    u8 indexE;
    u8 fillerF[0x11 - 0xF];
    u8 wearers11; /* bit per bro (0: Mario, 1: Luigi) who can wear it */
    u8 filler12[0x14 - 0x12];
};

#endif // GUARD_STRUCT_GEAR_ROW_H
