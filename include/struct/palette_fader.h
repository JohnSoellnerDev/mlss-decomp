#ifndef GUARD_STRUCT_PALETTE_FADER_H
#define GUARD_STRUCT_PALETTE_FADER_H

#include "global.h"
#include "struct/task.h"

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

/* One moving palette of a PaletteFader (slots); filled by palette_anim_start,
 * cleared by palette_anim_stop. */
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

    /* Two colours with a time of their own (none if extraFrames is 0). The cycle modes stay extraFrames at
     * them. */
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

/* PaletteFader.fadeFlags; without PALETTE_FADE_OUT the fade goes from the fade colour back to the colours */
#define PALETTE_FADE_NO_OBJ 1 /* no OBJ rows to fade */
#define PALETTE_FADE_NO_BG 2 /* no BG rows to fade */
#define PALETTE_FADE_OUT 4
#define PALETTE_FADE_AND_BACK 8
#define PALETTE_FADE_THEN_FREE 0x10 /* frees the table when the fade is over */

struct PaletteFader
{
    struct Task task;
    u16 *palettes; /* copy of the 16 BG and the 16 OBJ palettes */
    void *routines; /* 0x258 bytes: RAM copy of palette_routines */
    u8 slotCount;
    u8 filler25[0x28 - 0x25];
    u32 takenRows; /* palette rows the slots use: BG, then OBJ */
    struct PaletteSlot *slots; /* slotCount of them */
    /* Palette fade (started by palette_fade_start, drawn with palette_fader_blend_rows) */
    u16 fadeColour; /* BGR555 */
    u8 fadeFlags; /* PALETTE_FADE_* flags */
    u8 filler33;
    u16 fadeFrames; /* fade length in frames, nonzero while a fade runs */
    u16 fadeBgRows; /* BG palette rows to fade (bit n = row n) */
    u16 fadeObjRows; /* OBJ palette rows to fade (bit n = row n) */
    u8 filler3A[0x3C - 0x3A];
    u16 *extraSrc; /* extra 0xA0 colours to fade: source */
    u16 *extraDst; /* extra 0xA0 colours to fade: destination */
    u16 savedFrames; /* fadeFrames while the menu is paused (palette_fade_hold) */
    u16 fadeSixteenth; /* fadeFrames / 16; nothing reads it */
    s8 fadeStep; /* level step per update: 1 (towards the colour) or -1 (away from it) */
    u8 filler49;
    u16 fadeLevel; /* fade level: 0 = original colours, fadeFrames = all fade colour */
    u16 colourIndex; /* of the palette row being worked on */
    u8 filler4E[0x50 - 0x4E];
    /* the three routines in the RAM copy (gfx/palette_blend.s) */
    void (*blendRows)(void *dst, const void *from, const void *to, u32 count, u32 level);
    /* blends count colours of src towards colour by level, into dst */
    void (*blend)(void *dst, const void *src, u16 colour, u16 count, u16 level);
    /* copies count colours of src to dst with the colours first..last moved up by `by` places */
    void (*rotate)(void *dst, const void *src, u32 first, u32 last, u32 count, u32 by);
};

extern u8 palette_routines[];

#endif /* GUARD_STRUCT_PALETTE_FADER_H */
