#ifndef GUARD_GFX_PALETTE_FADER_H
#define GUARD_GFX_PALETTE_FADER_H

#include "global.h"

struct PaletteFader;

#define NO_PALETTE_SLOT 0xFF   /* palette_anim_start: any slot, or there is none */
#define OWN_PALETTE     0xFF   /* palette_anim_start: the palette the animation was made for */
#define NO_PALETTE_ANIM 0xFFFF /* palette_anim_find: the sprite has none */

struct PaletteFader *palette_fader_init(struct PaletteFader *fader, u8 prio, const u8 *tag, u8 entryCount);
u8 palette_anim_start(struct PaletteFader *fader, u8 useSlot, u16 anim, u8 attr, u16 unused4, u16 unused5);
bool palette_anim_stop(struct PaletteFader *fader, u8 slotIndex, u8 restorePalette);
void palette_fade_start(struct PaletteFader *fader, u8 mode, u16 colour, u16 frames, u16 bgMask, u16 objMask,
                        u16 *extraSrc, u16 *extraDst);
u16 palette_anim_find(struct PaletteFader *unused, u16 spriteId);
void palette_fader_step(struct PaletteFader *fader);
void palette_fader_blend_rows(struct PaletteFader *fader, u16 *src, u16 *dst, u16 level, u16 rows, u16 colour,
                              u8 fill);
void palette_fade_resume(struct PaletteFader *fader, u32 fade);
void palette_fade_hold(struct PaletteFader *fader);

/* What a fade does at the moment */
typedef enum
{
    PALETTE_FADE_NONE,
    PALETTE_FADES_IN,
    PALETTE_FADES_OUT,
    PALETTE_FADE_HELD = 4
} __attribute__((packed)) PaletteFadeState;

PaletteFadeState palette_fade_state(struct PaletteFader *fader);
void palette_anim_resume(struct PaletteFader *fader, u8 index);
void palette_anim_pause(struct PaletteFader *fader, u8 index);
void palette_fader_destroy(struct PaletteFader *fader, u32 flags);

#endif /* GUARD_GFX_PALETTE_FADER_H */
