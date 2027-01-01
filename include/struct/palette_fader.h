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
    PAL_SLOT_BLEND_ONCE
};

#define PAL_SLOT_HAS_ALTERNATES 6 /* the bits that only the modes from PAL_SLOT_SWAP on have */

/* One moving palette of a PaletteFader (slots); filled by PaletteFader::anim_start,
 * cleared by PaletteFader::anim_stop. */
enum FaderSlotState
{
    FADER_SLOT_FREE,
    FADER_SLOT_RUNNING,
    FADER_SLOT_PAUSED
};

struct PaletteSlot
{
    u8 state : 2; /* enum FaderSlotState */
    u8 isObj : 1; /* 1: OBJ palette, 0: BG palette */
    u8 mode  : 3; /* enum PaletteSlotMode */
    u8       : 2;

    /* first and last are the colours the cycle modes rotate; the other modes can take their alternate
     * palettes from the rows `last` and `first`. */
    u8 row   : 4;
    u8 first : 4;

    u8 last : 4;
    u8      : 4;

    u8 frames; /* per step, nonzero while the slot is in use */

    /* Two colours with a time of their own (none if extraFrames is 0). The cycle modes stay extraFrames at
     * them. */
    u8 extraA : 4;
    u8 extraB : 4;

    u8 extraFrames;
    u16 timer;
    u16 extraTimer; /* cycle modes: the step they are at */
    u8 filler0A[0xC - 0xA];
    u16 *colours; /* the 16 colours the palette row held before the slot took it */
    u16 *altColours;
    u16 *altColours2; /* may be NULL */
    s8 direction;     /* of the cycle: 1 or -1; 0 = the slot stands still */

    /* the palettes being blended */
    u8 step      : 4;
    u8 extraStep : 4;

    u8 filler1A[0x1C - 0x1A];
};

#define NO_PALETTE_SLOT 0xFF   /* PaletteFader::anim_start: any slot, or there is none */
#define OWN_PALETTE     0xFF   /* PaletteFader::anim_start: the palette the animation was made for */
#define NO_PALETTE_ANIM 0xFFFF /* PaletteFader::anim_find: the sprite has none */

/* What a fade does at the moment (PaletteFader::fade_state) */
enum
{
    PALETTE_FADE_NONE,
    PALETTE_FADES_IN,
    PALETTE_FADES_OUT,
    PALETTE_FADE_HELD = 4
};

/* PaletteFader.fadeFlags; without PALETTE_FADE_OUT the fade goes from the fade colour back to the colours */
#define PALETTE_FADE_IN        0
#define PALETTE_FADE_NO_OBJ    1 /* no OBJ rows to fade */
#define PALETTE_FADE_NO_BG     2 /* no BG rows to fade */
#define PALETTE_FADE_OUT       4
#define PALETTE_FADE_AND_BACK  8
#define PALETTE_FADE_THEN_FREE 0x10 /* frees the table when the fade is over */

class PaletteFader : public Task
{
public:
    u16 *palettes;  /* copy of the 16 BG and the 16 OBJ palettes */
    void *routines; /* RAM copy of palette_routines */
    u8 slotCount;
    u8 filler25[0x28 - 0x25];
    u32 takenRows;      /* palette rows the slots use: BG, then OBJ */
    PaletteSlot *slots; /* slotCount of them */

    /* Palette fade (started by PaletteFader::fade_start, drawn with PaletteFader::blend_rows) */
    u16 fadeColour; /* BGR555 */
    u8 fadeFlags;   /* PALETTE_FADE_* flags */
    u8 filler33;
    u16 fadeFrames;  /* fade length in frames, nonzero while a fade runs */
    u16 fadeBgMask;  /* BG palette rows to fade (bit n = row n) */
    u16 fadeObjMask; /* OBJ palette rows to fade (bit n = row n) */
    u8 filler3A[0x3C - 0x3A];

    u16 *extraSrc;     /* extra 0xA0 colours to fade: source */
    u16 *extraDst;     /* extra 0xA0 colours to fade: destination */
    u16 savedFrames;   /* fadeFrames while the fade is held (PaletteFader::fade_hold) */
    u16 fadeSixteenth; /* fadeFrames / 16; nothing reads it */
    s8 fadeStep;       /* level step per update: 1 (towards the colour) or -1 (away from it) */
    u8 filler49;

    u16 fadeLevel;   /* fade level: 0 = original colours, fadeFrames = all fade colour */
    u16 colourIndex; /* of the palette row being worked on */
    u8 filler4E[0x50 - 0x4E];

    /* the three routines in the RAM copy (gfx/palette_blend.s) */
    void (*blendRows)(void *dst, const void *from, const void *to, u32 count, u32 level);

    /* blends count colours of src towards colour by level, into dst */
    void (*blend)(void *dst, const void *src, u16 colour, u16 count, u16 level);

    /* copies count colours of src to dst with the colours first..last moved up by `by` places */
    void (*rotate)(void *dst, const void *src, u32 first, u32 last, u32 count, u32 by);

    PaletteFader(u8 prio, const char *tag, u8 entryCount);
    ~PaletteFader();
    virtual void run();

    /* Palette animations in the slots */
    u16 anim_find(u16 spriteId);
    u8 anim_start(u8 useSlot, u16 anim, u8 attr, u16 unused4, u16 unused5);
    bool anim_stop(u8 slotIndex, u8 restorePalette);
    void anim_pause(u8 index);
    void anim_resume(u8 index);

    /* Fading the colours and drawing the blended rows */
    void fade_start(u8 mode, u16 colour, u16 frames, u16 bgMask, u16 objMask, u16 *extraSrc, u16 *extraDst);
    u8 fade_state();
    void fade_hold();
    void fade_resume(u32 fade);
    void blend_rows(u16 *src, u16 *dst, u16 level, u16 rows, u16 colour, u8 fill);
};

extern u8 palette_routines[];

#define PALETTE_ROUTINES_SIZE 0x258

#endif /* GUARD_STRUCT_PALETTE_FADER_H */
