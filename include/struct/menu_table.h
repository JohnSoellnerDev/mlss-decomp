#ifndef GUARD_STRUCT_MENU_TABLE_H
#define GUARD_STRUCT_MENU_TABLE_H

#include "global.h"

struct MenuTable
{
    u8 filler0[0x18 - 0x0];
    const void *vtable;
    void *buf1C; /* 0x400 bytes: copy of both palette shadows (BG, then OBJ) */
    void *buf20; /* 0x258 bytes: RAM copy of the code at menu_obj_routine */
    u8 count24; /* number of struct TableEntry in entries2C */
    u8 filler25[0x28 - 0x25];
    u32 flags28;
    void *entries2C; /* count24 struct TableEntry */
    /* Palette fade (started by display_start_fade, drawn with obj_draw_tile_rows): fade colour (BGR555) */
    u16 unk30;
    u8 unk32; /* PALETTE_FADE_* flags */
    u8 filler33;
    u16 unk34; /* fade length in frames, nonzero while a fade runs */
    u16 unk36; /* BG palette rows to fade (bit n = row n) */
    u16 unk38; /* OBJ palette rows to fade (bit n = row n) */
    u8 filler3A[0x3C - 0x3A];
    s32 unk3C; /* extra 0xA0 colours to fade: source */
    s32 unk40; /* extra 0xA0 colours to fade: destination */
    u16 unk44; /* unk34 saved while the menu is paused (display_save_frame_count) */
    u16 unk46; /* fade length / 16 */
    u8 unk48; /* level step per update: 1 (towards the colour) or 0xFF (away from it) */
    u8 filler49;
    u16 unk4A; /* fade level: 0 = original colours, unk34 = all fade colour */
    u16 u4C;
    u8 filler4E[0x50 - 0x4E];
    void *unk50; /* the three entry points of the routines in buf20: buf20 + 0, + 0x88, + 0x13C */
    void *unk54;
    void *unk58;
};

#endif // GUARD_STRUCT_MENU_TABLE_H
