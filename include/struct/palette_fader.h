#ifndef GUARD_STRUCT_PALETTE_FADER_H
#define GUARD_STRUCT_PALETTE_FADER_H

#include "global.h"
#include "struct/palette_slot.h"
#include "struct/task.h"

/* PaletteFader.fadeFlags; without PALETTE_FADE_OUT the fade goes from the fade colour back to the colours */
#define PALETTE_FADE_NO_OBJ 1 /* no OBJ rows to fade */
#define PALETTE_FADE_NO_BG 2 /* no BG rows to fade */
#define PALETTE_FADE_OUT 4
#define PALETTE_FADE_AND_BACK 8
#define PALETTE_FADE_THEN_FREE 0x10 /* frees the table when the fade is over */

struct PaletteFader
{
    struct Task task;
    void *palettes; /* 0x400 bytes: copy of both palette shadows (BG, then OBJ) */
    void *routines; /* 0x258 bytes: RAM copy of the code at menu_obj_routine */
    u8 slotCount;
    u8 filler25[0x28 - 0x25];
    u32 takenRows; /* palette rows the slots use: BG, then OBJ */
    struct PaletteSlot *slots; /* slotCount of them */
    /* Palette fade (started by display_start_fade, drawn with obj_draw_tile_rows) */
    u16 fadeColour; /* BGR555 */
    u8 fadeFlags; /* PALETTE_FADE_* flags */
    u8 filler33;
    u16 fadeFrames; /* fade length in frames, nonzero while a fade runs */
    u16 fadeBgRows; /* BG palette rows to fade (bit n = row n) */
    u16 fadeObjRows; /* OBJ palette rows to fade (bit n = row n) */
    u8 filler3A[0x3C - 0x3A];
    u16 *extraSrc; /* extra 0xA0 colours to fade: source */
    u16 *extraDst; /* extra 0xA0 colours to fade: destination */
    u16 savedFrames; /* fadeFrames while the menu is paused (display_save_frame_count) */
    u16 unk46; /* fade length / 16 */
    s8 fadeStep; /* level step per update: 1 (towards the colour) or -1 (away from it) */
    u8 filler49;
    u16 fadeLevel; /* fade level: 0 = original colours, fadeFrames = all fade colour */
    u16 colourIndex; /* of the palette row being worked on */
    u8 filler4E[0x50 - 0x4E];
    /* the three routines in the RAM copy */
    void (*blendRows)(void *dst, const void *from, const void *to, u32 count, u32 level);
    /* blends count colours of src towards colour by level, into dst */
    void (*blend)(void *dst, const void *src, u16 colour, u16 count, u16 level);
    void (*blendSlot)(void *dst, const void *src, u32 first, u32 last, u32 count, u32 level);
};

#endif // GUARD_STRUCT_PALETTE_FADER_H
