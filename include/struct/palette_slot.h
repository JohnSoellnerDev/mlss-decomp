#ifndef GUARD_STRUCT_PALETTE_SLOT_H
#define GUARD_STRUCT_PALETTE_SLOT_H

#include "global.h"

/* How the colours of a palette slot move */
enum PaletteSlotMode
{
    PAL_SLOT_CYCLE, /* rotates the colours first..last */
    PAL_SLOT_CYCLE_BOTH_WAYS,
    PAL_SLOT_SWAP, /* shows the alternate palettes in turn */
    PAL_SLOT_SWAP_ONCE,
    PAL_SLOT_BLEND, /* fades from one alternate palette to the next */
    PAL_SLOT_BLEND_ONCE,
};

/* One moving palette of a PaletteFader (slots); filled by sprite_alloc,
 * cleared by menu_entry_refresh. */
struct PaletteSlot
{
    union
    {
        u8 byte;

        struct
        {
            u8 state : 2; /* 0 = free, 1 = running, 2 = stopped */
            u8 isObj : 1; /* 1: OBJ palette, 0: BG palette */
            u8 mode : 3; /* enum PaletteSlotMode */
            u8 unk6 : 2;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) kind;

    /* first and last are the colours the cycle modes rotate; the other modes can take their alternate
     * palettes from the rows `last` and `first`. */
    union
    {
        u8 byte;

        struct
        {
            u8 row : 4;
            u8 first : 4;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) rows;

    union
    {
        u8 byte;

        struct
        {
            u8 last : 4;
            u8 unk4 : 4;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) altRow;

    u8 frames; /* per step, nonzero while the slot is in use */

    /* Two colours with a time of their own (none if extraFrames is 0). The cycle modes stay extraFrames at them. */
    union
    {
        u8 byte;

        struct
        {
            u8 a : 4;
            u8 b : 4;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) extra;

    u8 extraFrames;
    u16 timer;
    u16 extraTimer; /* cycle modes: the step they are at */
    u8 filler0A[0xC - 0xA];
    u16 *colours; /* the 16 colours the palette row held before the slot took it */
    u16 *altColours;
    u16 *altColours2; /* may be NULL */
    s8 direction; /* of the cycle: 1 or -1; 0 = the slot stands still */

    /* the palettes being blended */
    union
    {
        u8 byte;

        struct
        {
            u8 step : 4;
            u8 extraStep : 4;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) phase;

    u8 filler1A[0x1C - 0x1A];
};

#endif // GUARD_STRUCT_PALETTE_SLOT_H
