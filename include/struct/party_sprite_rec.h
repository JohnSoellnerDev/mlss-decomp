#ifndef GUARD_STRUCT_PARTY_SPRITE_REC_H
#define GUARD_STRUCT_PARTY_SPRITE_REC_H

#include "global.h"

/* A bro's sprite in the party block (gParty + 0x78, two of them; gPartySpriteRecs points at them) */
struct PartySpriteRec
{
    u16 spriteId; /* bits 12-15: bank + 1, bits 0-11: index in that bank (decode_coord_mode) */
    u8 record; /* the sprite record to show, decoded from a frame number */
    u8 frame;
    u8 hud; /* nonzero: the HUD draws this one with tile 0x270 and palette 7 */
    u8 flipped : 1; /* the sprite faces the other way */
    u8 bit1 : 1;
    u8 rest : 6;
    u8 filler6[2]; /* agbcc pads the struct to 8 bytes */
};

#endif // GUARD_STRUCT_PARTY_SPRITE_REC_H
