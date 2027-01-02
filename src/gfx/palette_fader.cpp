/* Fades of whole palettes, and moving palettes of the ROM in their slots (class PaletteFader). */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite_alloc.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

/* A moving palette in the ROM: what PaletteFader::anim_start fills a slot of a PaletteFader with. The colors
 * come twice, the second time for the Game Boy Player. */
struct PaletteAnim
{
    u16 kind;  /* bits 0-3 palette row, 4-6 mode, 7 OBJ palette */
    u16 range; /* bits 0-3 last color, 4-7 first color */
    u16 frames;
    u16 extra; /* bits 0-3 and 4-7: the two extra colors */
    u16 extraFrames;
    u16 id;
    u16 altColors[2][16];
    u16 altColors2[2][16];
};

/* PaletteSlot.timer and extraTimer: that half of a slot that runs once is over; the slot is freed when both
 * are. In extraTimer of the cycle modes: not started yet. */
#define SLOT_TIMER_OFF 0xFFFF

extern const PaletteAnim *const gPaletteAnims0[];
extern const PaletteAnim *const gPaletteAnims1[];
extern const PaletteAnim *const gPaletteAnims2[];
extern const PaletteAnim *const gPaletteAnims3[];
extern const PaletteAnim *const gPaletteAnims4[];
extern const PaletteAnim *const gPaletteAnims5[];
extern const PaletteAnim *const gPaletteAnims6[];
extern const PaletteAnim *const gPaletteAnims7[];
extern const PaletteAnim *const gPaletteAnims8[];
extern const PaletteAnim *const gPaletteAnims9[];
extern const PaletteAnim *const gPaletteAnimsA[];

/* Sets up a palette fader: it fades all palettes and keeps `entryCount` palettes that animate. The blend
 * routines are copied to RAM. */
PaletteFader::PaletteFader(u8 prio, const char *tag, u8 entryCount) : Task(prio, tag)
{
    palettes = new (HEAP_IWRAM, "TVPW", false) u16[PLTT_SIZE / sizeof(u16)];
    routines = new (HEAP_IWRAM, "TPPW", false) u8[PALETTE_ROUTINES_SIZE];
    CpuCopy32(palette_routines, routines, PALETTE_ROUTINES_SIZE);

    blendRows = routines;
    blend = routines + 0x88;   /* palette_blend_to_color */
    rotate = routines + 0x13C; /* palette_rotate */

    slotCount = entryCount;
    takenRows = 0;
    slots = new (HEAP_IWRAM, "TPDW", false) PaletteSlot[entryCount];
    CpuFill16(0, slots, entryCount * sizeof(PaletteSlot));

    fadeFlags = 0;
    fadeColor = 0;
    fadeFrames = 0;
    fadeSixteenth = 0;
    fadeStep = 0;

    fadeLevel = 0;
    fadeBgMask = 0;
    fadeObjMask = 0;
    savedFrames = 0;
}

/* ==========================================================================
 * Palette slots: animations that start and stop
 * ========================================================================== */

PaletteFader::~PaletteFader()
{
    /* Frees the palettes of the slots and the buffers of the table, and removes the task (flags: see
     * ~Task()). */
    PaletteSlot *entry = slots;

    for (s32 i = 0; i < slotCount; i++, entry++)
    {
        if (entry->state != FADER_SLOT_FREE)
        {
            if (entry->mode & PAL_SLOT_HAS_ALTERNATES)
            {
                if (entry->altColors2 != NULL)
                    delete entry->altColors2;

                delete entry->altColors;
            }

            delete entry->colors;
        }
    }

    delete[] slots;
    delete[] routines;
    delete[] palettes;
}

/* Starts palette animation `anim` in slot useSlot or, with NO_PALETTE_SLOT, in the first one that is free.
 * attr: the palette it changes, + 16 for the sprites; OWN_PALETTE: its own. Returns the slot. */
u8 PaletteFader::anim_start(u8 useSlot, u16 anim, u8 attr, u16 unused4, u16 unused5)
{
    PaletteSlot *walk = slots;

    const PaletteAnim *const *tables[11] = { gPaletteAnims0, gPaletteAnims1, gPaletteAnims2, gPaletteAnims3,
                                             gPaletteAnims4, gPaletteAnims5, gPaletteAnims6, gPaletteAnims7,
                                             gPaletteAnims8, gPaletteAnims9, gPaletteAnimsA };
    u8 slot;

    s32 i;
    u32 tbl;
    u32 idx;
    const PaletteAnim *const *anims;

    /* no slot named: the first free one is taken, or none */
    if (useSlot == NO_PALETTE_SLOT)
    {
        for (i = 0; i < slotCount; i++, walk++)
        {
            if (walk->state == FADER_SLOT_FREE)
            {
                slot = i;
                break;
            }
        }

        if (i == slotCount)
            return NO_PALETTE_SLOT;
    }
    else
    {
        slot = useSlot;
    }

    tbl = anim >> 12;
    idx = anim & 0xFFF;
    if (tbl > 10)
        return NO_PALETTE_SLOT;

    /* the slot takes the animation and runs with its mode */
    anims = tables[tbl];
    slots[slot].state = FADER_SLOT_RUNNING;
    slots[slot].mode = (anims[idx]->kind & 0x70) >> 4;

    /* the animation brings its own row, or the row the caller gives */
    if (attr == OWN_PALETTE)
    {
        slots[slot].isObj = (anims[idx]->kind & 0x80) >> 7;
        slots[slot].row = anims[idx]->kind;
    }
    else
    {
        slots[slot].isObj = (attr & 0x10) >> 4;
        slots[slot].row = attr;
    }

    /* the color range, the frame times and the extra colors of the animation */
    slots[slot].first = (anims[idx]->range & 0xF0) >> 4;
    slots[slot].last = anims[idx]->range;
    slots[slot].frames = anims[idx]->frames;
    slots[slot].extraA = (anims[idx]->extra & 0xF0) >> 4;
    slots[slot].extraB = anims[idx]->extra & 0xF;

    /* the second frame time is used only with extra colors */
    if (anims[idx]->extra != 0)
        slots[slot].extraFrames = anims[idx]->extraFrames;

    slots[slot].timer = 0;
    slots[slot].extraTimer = 0;
    slots[slot].direction = 1;
    slots[slot].step = PAL_BLEND_TO_ALT;
    slots[slot].extraStep = PAL_BLEND_TO_ALT;
    slots[slot].colors = new (HEAP_IWRAM, "TPWS", false) u16[PALETTE_SIZE / sizeof(u16)];

    /* the row is copied to the palette; the slot keeps the original colors */
    colorIndex = slots[slot].isObj * 256 + slots[slot].row * 16;
    CpuCopy32(BG_PALETTE(0) + colorIndex, palettes + colorIndex, PALETTE_SIZE);
    CpuCopy32(BG_PALETTE(0) + colorIndex, slots[slot].colors, PALETTE_SIZE);

    /* with other colors: the player on this console gets its own set */
    if (slots[slot].mode & PAL_SLOT_HAS_ALTERNATES)
    {
        slots[slot].altColors = new (HEAP_IWRAM, "TPW1", false) u16[PALETTE_SIZE / sizeof(u16)];

        /* a whole row, or an OBJ row, has one other set of colors */
        if (slots[slot].last == slots[slot].row || slots[slot].isObj)
        {
            if (gSys.gbPlayer == 0)
            {
                CpuCopy32(anims[idx]->altColors[0], slots[slot].altColors, PALETTE_SIZE);
            }
            else
            {
                CpuCopy32(anims[idx]->altColors[1], slots[slot].altColors, PALETTE_SIZE);
            }

            /* a second other set of colors, when the range is one row */
            if (slots[slot].first == slots[slot].last)
            {
                slots[slot].altColors2 = new (HEAP_IWRAM, "TPW2", false) u16[PALETTE_SIZE / sizeof(u16)];

                if (gSys.gbPlayer == 0)
                {
                    CpuCopy32(anims[idx]->altColors2[0], slots[slot].altColors2, PALETTE_SIZE);
                }
                else
                {
                    CpuCopy32(anims[idx]->altColors2[1], slots[slot].altColors2, PALETTE_SIZE);
                }
            }
            else
            {
                slots[slot].altColors2 = NULL;
            }
        }
        else
        {
            /* the other colors are the row's colors as they are now */
            colorIndex = slots[slot].isObj * 256 + slots[slot].last * 16;
            CpuCopy32(BG_PALETTE(0) + colorIndex, slots[slot].altColors, PALETTE_SIZE);

            /* a second row changes too, when the range starts in another row */
            if (slots[slot].first != 0xF && slots[slot].first != slots[slot].row)
            {
                slots[slot].altColors2 = new (HEAP_IWRAM, "TPW2", false) u16[PALETTE_SIZE / sizeof(u16)];
                colorIndex = slots[slot].isObj * 256 + slots[slot].first * 16;
                CpuCopy32(BG_PALETTE(0) + colorIndex, slots[slot].altColors2, PALETTE_SIZE);
            }
            else
            {
                slots[slot].altColors2 = NULL;
            }
        }
    }

    /* the row is taken: no other animation can use it */
    takenRows |= (1 << slots[slot].row) << (slots[slot].isObj << 4);

    /* a cycle with extra colors waits one frame before it starts */
    if (slots[slot].mode == PAL_SLOT_CYCLE && slots[slot].extraFrames != 0)
        slots[slot].extraTimer = SLOT_TIMER_OFF;

    return slot;
}

/* Stops the animated palette of a slot and frees its row, with restorePalette after putting its colors back.
 * Returns false if the slot was free. */
bool PaletteFader::anim_stop(u8 slotIndex, u8 restorePalette)
{
    if (slots[slotIndex].frames == 0)
        return false;

    takenRows ^= (1 << slots[slotIndex].row) << (slots[slotIndex].isObj << 4);

    /* first color of the palette row: BG rows 0-15, OBJ rows 16-31 */
    colorIndex = (slots[slotIndex].isObj << 8) + (slots[slotIndex].row << 4);

    if (restorePalette != 0)
    {
        CpuCopy32(slots[slotIndex].colors, BG_PALETTE(0) + colorIndex, PALETTE_SIZE);

        if (slots[slotIndex].isObj)
            gSys.objPalDirty |= 1 << slots[slotIndex].row;
        else
            gSys.bgPalDirty |= 1 << slots[slotIndex].row;
    }

    if (slots[slotIndex].mode & PAL_SLOT_HAS_ALTERNATES)
    {
        delete[] slots[slotIndex].altColors2;
        delete[] slots[slotIndex].altColors;
    }

    delete[] slots[slotIndex].colors;
    slots[slotIndex].state = FADER_SLOT_FREE;
    slots[slotIndex].isObj = 0;
    slots[slotIndex].mode = 0;
    slots[slotIndex].row = 0;
    slots[slotIndex].first = 0;
    slots[slotIndex].last = 0;

    slots[slotIndex].frames = 0;
    slots[slotIndex].extraA = 0;
    slots[slotIndex].extraB = 0;
    slots[slotIndex].extraFrames = 0;

    slots[slotIndex].timer = 0;
    slots[slotIndex].extraTimer = 0;
    slots[slotIndex].direction = 0;
    slots[slotIndex].step = PAL_BLEND_TO_ALT;
    slots[slotIndex].extraStep = PAL_BLEND_TO_ALT;
    return true;
}

void PaletteFader::anim_pause(u8 index)
{
    if (slots[index].state == FADER_SLOT_RUNNING)
        slots[index].state = FADER_SLOT_PAUSED;
}

void PaletteFader::anim_resume(u8 index)
{
    if (slots[index].state == FADER_SLOT_PAUSED)
        slots[index].state = FADER_SLOT_RUNNING;
}

/* ==========================================================================
 * Fading the palettes in and out
 * ========================================================================== */

/* Starts fading the given rows of the BG and the OBJ palettes to a color (PALETTE_FADE_OUT) or from it, over
 * `frames` frames, and 160 more colors from extraSrc to extraDst. Does nothing while a fade runs. */
void PaletteFader::fade_start(u8 mode, u16 color, u16 frames, u16 bgMask, u16 objMask, u16 *extraSrc,
                              u16 *extraDst)
{
    if (fadeFrames != 0)
        return;

    fadeFlags = mode;
    if (objMask == 0)
        fadeFlags = mode | PALETTE_FADE_NO_OBJ;
    if (bgMask == 0)
        fadeFlags |= PALETTE_FADE_NO_BG;

    savedFrames = 0;
    fadeColor = color;
    fadeFrames = frames;
    fadeSixteenth = frames / 16;

    if ((fadeFlags & PALETTE_FADE_OUT) != 0)
    {
        fadeStep = 1;
        fadeLevel = 0;
    }
    else
    {
        fadeStep = -1;
        fadeLevel = frames;
    }

    fadeBgMask = bgMask;
    fadeObjMask = objMask;
    this->extraSrc = extraSrc;
    this->extraDst = extraDst;
    CpuCopy32(BG_PALETTE(0), palettes, PLTT_SIZE);

    if ((fadeFlags & PALETTE_FADE_OUT) != 0)
        return;

    /* fading back in: fill the rows with the fade color now, and mark them for upload */
    blend_rows(NULL, BG_PALETTE(0), 0, fadeBgMask, color, 1);
    blend_rows(NULL, OBJ_PALETTE(0), 0, fadeObjMask, color, 1);
    gSys.bgPalDirty |= fadeBgMask;
    gSys.objPalDirty |= fadeObjMask;
}

/* What the fade does: 0 nothing, 1 it fades in, 2 it fades out, 4 it is held */
u8 PaletteFader::fade_state()
{
    if (savedFrames != 0)
        return PALETTE_FADE_HELD;
    if (fadeFrames == 0)
        return PALETTE_FADE_NONE;
    if (fadeFlags & PALETTE_FADE_OUT)
        return PALETTE_FADES_OUT;

    return PALETTE_FADES_IN;
}

/* Holds the fade. */
void PaletteFader::fade_hold()
{
    savedFrames = fadeFrames;
    fadeFrames = 0;
}

/* Goes on with a fade that was held, with fade set in the other direction. */
void PaletteFader::fade_resume(u32 fade)
{
    fadeFrames = savedFrames;
    savedFrames = 0;

    if (fade != 0)
    {
        if (fadeFlags & PALETTE_FADE_OUT)
        {
            fadeStep = -1;
            fadeFlags = 0;
        }
        else
        {
            fadeStep = 1;
            fadeFlags = PALETTE_FADE_OUT;
        }
    }
}

/* ==========================================================================
 * Which palette animation a graphic has
 * ========================================================================== */

/* The number of the animated palette that a graphic (bank + 1 in bits 12-15, id) has, or NO_PALETTE_ANIM */
u16 PaletteFader::anim_find(u16 spriteId)
{
    const PaletteAnim *const *entries;
    u16 bank = (spriteId >> 12) - 1;
    s32 count;
    u32 table;
    s32 i;

    /* the bank of the graphic says which table to search */
    switch (bank)
    {
    case 3:
        entries = gPaletteAnims0;
        count = 48;
        table = 0;
        break;

    case 1:
        entries = gPaletteAnims1;
        count = 26;
        table = 1;
        break;

    case 10:
        entries = gPaletteAnims9;
        count = 1;
        table = 9;
        break;

    case 2:
        entries = gPaletteAnims2;
        count = 9;
        table = 2;
        break;

    case 7:
        entries = gPaletteAnims7;
        count = 11;
        table = 7;
        break;

    case 8:
        entries = gPaletteAnims8;
        count = 1;
        table = 8;
        break;

    case 0:
        entries = gPaletteAnims3;
        count = 1;
        table = 3;
        break;

    case 9:
        entries = gPaletteAnimsA;
        count = 2;
        table = 10;
        break;

    case 4:
        entries = gPaletteAnims6;
        count = 1;
        table = 6;
        break;

    default:
        entries = NULL;
        count = 0;
        table = 0;
        break;
    }

    /* the first entry with this graphic is the one */
    for (i = 0; i < count; i++)
    {
        if (entries[i]->id == spriteId)
            return (table << 12) | i;
    }

    return NO_PALETTE_ANIM;
}

/* The row of a slot goes into the hardware at the next frame. */
static void mark_palette_dirty(PaletteSlot *slot)
{
    if (slot->isObj)
        gSys.objPalDirty |= 1 << slot->row;
    else
        gSys.bgPalDirty |= 1 << slot->row;
}

/* ==========================================================================
 * One frame: palette animations, then the fade
 * ========================================================================== */

/* One frame: moves the palettes in the slots on by their modes (enum PaletteSlotMode), then the fade. */
void PaletteFader::run()
{
    bool release = false;
    PaletteSlot *slot = slots;

    /* nothing moves without a fade or an animated row */
    if (fadeFrames == 0 && takenRows == 0)
        return;

    for (s32 i = 0; i < slotCount; i++, slot++)
    {
        u16 colors[2];

        /* a paused or stopped slot keeps its colors */
        if (slot->direction == 0)
            continue;
        if (slot->state != FADER_SLOT_RUNNING)
            continue;

        /* the first color of the row; the OBJ rows come after the BG rows */
        colorIndex = slot->isObj * 256 + slot->row * 16;

        /* the mode decides how the colors move */
        switch (slot->mode)
        {
        case PAL_SLOT_CYCLE:
        {
            /* the first frame only starts the extra timer */
            if (slot->extraTimer == SLOT_TIMER_OFF)
            {
                slot->extraTimer = slot->first + 1;
                break;
            }

            /* at some steps of the extra timer the extra frame time is used */
            if (slot->extraFrames != 0 &&
                (slot->extraTimer == slot->extraA || slot->extraTimer == slot->extraB - 1))
            {
                colors[0] = slot->extraFrames;
            }
            else
            {
                colors[0] = slot->frames;
            }

            /* the colors move once the timer has reached the frame time */
            s32 rem = MOD(slot->timer, colors[0]);
            if (rem != 0)
                break;

            /* the colors of the range move on by one step */
            rotate(palettes + colorIndex, slot->colors, slot->first, slot->last, 16, slot->extraTimer);
            slot->extraTimer++;
            if (slot->last < slot->extraTimer)
                slot->extraTimer = slot->first;

            slot->timer = rem;
            CpuCopy32(palettes + colorIndex, BG_PALETTE(0) + colorIndex, PALETTE_SIZE);
            mark_palette_dirty(slot);
            break;
        }

        case PAL_SLOT_CYCLE_BOTH_WAYS:
            if (slot->extraTimer == SLOT_TIMER_OFF)
            {
                slot->extraTimer = slot->first + 1;
                break;
            }

            if (slot->extraFrames != 0 &&
                (slot->extraTimer == slot->extraA || slot->extraTimer == slot->extraB - 1))
            {
                colors[0] = slot->extraFrames;
            }
            else
            {
                colors[0] = slot->frames;
            }

            if (MOD(slot->timer, colors[0]) != 0)
                break;

            rotate(palettes + colorIndex, slot->colors, slot->first, slot->last, 16, slot->extraTimer);

            /* the cycle goes back and forth: it turns at both ends */
            if (slot->direction == -1 && slot->extraTimer == 0)
                slot->direction = 1;
            else if (slot->direction == 1 && slot->extraTimer == slot->last - slot->first)
                slot->direction = -1;

            slot->extraTimer += slot->direction;
            slot->timer = 0;
            CpuCopy32(palettes + colorIndex, BG_PALETTE(0) + colorIndex, PALETTE_SIZE);
            mark_palette_dirty(slot);
            break;

        case PAL_SLOT_SWAP:
        case PAL_SLOT_SWAP_ONCE:
            /* at each frame time the row shows the next set of colors */
            if (MOD(slot->timer, slot->frames) == 0)
            {
                if (slot->extraFrames != 0)
                {
                    if (slot->extraA != 0)
                        colors[0] = (palettes + colorIndex)[slot->extraA];
                    if (slot->extraB != 0)
                        colors[1] = (palettes + colorIndex)[slot->extraB];
                }

                /* the other colors, then the second set, then the normal ones */
                switch (DIV(slot->timer, slot->frames))
                {
                case PAL_SWAP_ALT:
                    CpuCopy32(slot->altColors, palettes + colorIndex, PALETTE_SIZE);
                    break;

                case PAL_SWAP_ALT2:
                    if (slot->altColors2 == NULL)
                        CpuCopy32(slot->colors, palettes + colorIndex, PALETTE_SIZE);
                    else
                        CpuCopy32(slot->altColors2, palettes + colorIndex, PALETTE_SIZE);

                    break;

                case PAL_SWAP_COLORS:
                case PAL_SWAP_OVER:
                    CpuCopy32(slot->colors, palettes + colorIndex, PALETTE_SIZE);
                    slot->timer = 0;
                    break;
                }

                /* the extra colors are set on top of the row */
                if (slot->extraFrames != 0)
                {
                    if (slot->extraA != 0)
                        (palettes + colorIndex)[slot->extraA] = colors[0];
                    if (slot->extraB != 0)
                        (palettes + colorIndex)[slot->extraB] = colors[1];
                }

                CpuCopy32(palettes + colorIndex, BG_PALETTE(0) + colorIndex, PALETTE_SIZE);
                mark_palette_dirty(slot);

                /* a swap that runs once is released after its last picture */
                if (DIV(slot->timer, slot->frames) == 1)
                {
                    if (slot->mode == PAL_SLOT_SWAP_ONCE && slot->altColors2 == NULL)
                    {
                        if (slot->extraFrames != 0)
                        {
                            if (slot->extraTimer != SLOT_TIMER_OFF)
                                slot->timer = 0xFFF; /* sic, not SLOT_TIMER_OFF */
                        }
                        else
                        {
                            release = true;
                        }
                    }
                }
                else if (DIV(slot->timer, slot->frames) == 2)
                {
                    if (slot->altColors2 == NULL)
                    {
                        slot->timer = 0;
                    }
                    else if (slot->mode == PAL_SLOT_SWAP_ONCE)
                    {
                        if (slot->extraFrames != 0 && slot->extraTimer != SLOT_TIMER_OFF)
                            slot->timer |= SLOT_TIMER_OFF;
                        else
                            release = true;
                    }
                }
            }

            /* the extra colors have their own timer and steps */
            if (slot->extraFrames == 0)
                break;
            if (MOD(slot->extraTimer, slot->extraFrames) != 0)
                break;

            /* the extra colors change in the same steps, on their own timer */
            switch (DIV(slot->extraTimer, slot->extraFrames))
            {
            case PAL_SWAP_ALT:
                if (slot->extraA != 0)
                    (palettes + colorIndex)[slot->extraA] = slot->altColors[slot->extraA];
                if (slot->extraB != 0)
                    (palettes + colorIndex)[slot->extraB] = slot->altColors[slot->extraB];

                break;

            case PAL_SWAP_ALT2:
                if (slot->altColors2 == NULL)
                {
                    if (slot->extraA != 0)
                        (palettes + colorIndex)[slot->extraA] = slot->colors[slot->extraA];
                    if (slot->extraB != 0)
                        (palettes + colorIndex)[slot->extraB] = slot->colors[slot->extraB];
                }
                else
                {
                    if (slot->extraA != 0)
                        (palettes + colorIndex)[slot->extraA] = slot->altColors2[slot->extraA];
                    if (slot->extraB != 0)
                        (palettes + colorIndex)[slot->extraB] = slot->altColors2[slot->extraB];
                }

                break;

            case PAL_SWAP_COLORS:
            case PAL_SWAP_OVER:
                if (slot->extraA != 0)
                    (palettes + colorIndex)[slot->extraA] = slot->colors[slot->extraA];
                if (slot->extraA != 0) /* sic, not b */
                    (palettes + colorIndex)[slot->extraB] = slot->colors[slot->extraB];

                slot->extraTimer = 0;
                break;
            }

            /* the extra colors are copied to the screen too */
            if (slot->extraA != 0)
                (BG_PALETTE(0) + colorIndex)[slot->extraA] = (palettes + colorIndex)[slot->extraA];
            if (slot->extraB != 0)
                (BG_PALETTE(0) + colorIndex)[slot->extraB] = (palettes + colorIndex)[slot->extraB];

            mark_palette_dirty(slot);

            if (DIV(slot->extraTimer, slot->extraFrames) == 1)
            {
                if (slot->mode == PAL_SLOT_SWAP_ONCE && slot->altColors2 == NULL)
                {
                    if (slot->timer != SLOT_TIMER_OFF)
                        slot->extraTimer = 0xFFF; /* sic */
                    else
                        release = true;
                }
            }
            else if (DIV(slot->extraTimer, slot->extraFrames) == 2)
            {
                if (slot->altColors2 == NULL)
                {
                    slot->extraTimer = 0;
                }
                else if (slot->mode == PAL_SLOT_SWAP_ONCE)
                {
                    if (slot->timer != SLOT_TIMER_OFF)
                        slot->extraTimer |= SLOT_TIMER_OFF;
                    else
                        release = true;
                }
            }

            break;

        case PAL_SLOT_BLEND:
        case PAL_SLOT_BLEND_ONCE:
            /* the blend runs in 32 steps over one frame time */
            if (MOD(slot->timer << 5, slot->frames) == 0)
            {
                if (slot->extraFrames != 0)
                {
                    if (slot->extraA != 0)
                        colors[0] = (palettes + colorIndex)[slot->extraA];
                    if (slot->extraB != 0)
                        colors[1] = (palettes + colorIndex)[slot->extraB];
                }

                /* the blend goes from one set of colors to the next */
                switch (slot->step)
                {
                case PAL_BLEND_TO_ALT:
                    blendRows(palettes + colorIndex, slot->colors, slot->altColors, 16,
                              DIV(slot->timer << 5, slot->frames));
                    break;

                case PAL_BLEND_ALT_TO_ALT2:
                    blendRows(palettes + colorIndex, slot->altColors, slot->altColors2, 16,
                              DIV(slot->timer << 5, slot->frames));
                    break;

                case PAL_BLEND_FROM_ALT2:
                    blendRows(palettes + colorIndex, slot->altColors2, slot->colors, 16,
                              DIV(slot->timer << 5, slot->frames));
                    break;

                case PAL_BLEND_FROM_ALT:
                    blendRows(palettes + colorIndex, slot->altColors, slot->colors, 16,
                              DIV(slot->timer << 5, slot->frames));
                    break;
                }

                /* the extra colors keep their values, they are not blended */
                if (slot->extraFrames != 0)
                {
                    if (slot->extraA != 0)
                        (palettes + colorIndex)[slot->extraA] = colors[0];
                    if (slot->extraB != 0)
                        (palettes + colorIndex)[slot->extraB] = colors[1];
                }

                CpuCopy32(palettes + colorIndex, BG_PALETTE(0) + colorIndex, PALETTE_SIZE);
                mark_palette_dirty(slot);

                /* a blend is complete: the next step of the blend begins */
                if (slot->frames <= slot->timer)
                {
                    slot->timer = 0;

                    if (slot->mode == PAL_SLOT_BLEND_ONCE)
                    {
                        if (slot->altColors2 == NULL || ++slot->step > PAL_BLEND_ALT_TO_ALT2)
                        {
                            if (slot->extraTimer == SLOT_TIMER_OFF || slot->extraFrames == 0)
                                release = true;
                            else
                                slot->timer |= SLOT_TIMER_OFF;
                        }
                    }
                    else if (slot->altColors2 == NULL)
                    {
                        slot->step ^= PAL_BLEND_TO_ALT ^ PAL_BLEND_FROM_ALT;
                    }
                    else if (++slot->step > PAL_BLEND_FROM_ALT2)
                    {
                        slot->step = PAL_BLEND_TO_ALT;
                    }
                }
            }

            if (slot->extraFrames == 0)
                break;

            /* the extra colors blend in their own steps */
            if (MOD(slot->extraTimer << 5, slot->extraFrames) == 0)
            {
                switch (slot->extraStep)
                {
                case PAL_BLEND_TO_ALT:
                    if (slot->extraA != 0)
                    {
                        blendRows(palettes + colorIndex + slot->extraA, slot->colors + slot->extraA,
                                  slot->altColors + slot->extraA, 1,
                                  DIV(slot->extraTimer << 5, slot->extraFrames));
                    }

                    if (slot->extraB != 0)
                    {
                        blendRows(palettes + colorIndex + slot->extraB, slot->colors + slot->extraB,
                                  slot->altColors + slot->extraB, 1,
                                  DIV(slot->extraTimer << 5, slot->extraFrames));
                    }

                    break;

                case PAL_BLEND_ALT_TO_ALT2:
                    if (slot->extraA != 0)
                    {
                        blendRows(palettes + colorIndex + slot->extraA, slot->altColors + slot->extraA,
                                  slot->altColors2 + slot->extraA, 1,
                                  DIV(slot->extraTimer << 5, slot->extraFrames));
                    }

                    if (slot->extraB != 0)
                    {
                        blendRows(palettes + colorIndex + slot->extraB, slot->altColors + slot->extraB,
                                  slot->altColors2 + slot->extraB, 1,
                                  DIV(slot->extraTimer << 5, slot->extraFrames));
                    }

                    break;

                case PAL_BLEND_FROM_ALT2:
                    if (slot->extraA != 0)
                    {
                        blendRows(palettes + colorIndex + slot->extraA, slot->altColors2 + slot->extraA,
                                  slot->colors + slot->extraA, 1,
                                  DIV(slot->extraTimer << 5, slot->extraFrames));
                    }

                    if (slot->extraB != 0)
                    {
                        blendRows(palettes + colorIndex + slot->extraB, slot->altColors2 + slot->extraB,
                                  slot->colors + slot->extraB, 1,
                                  DIV(slot->extraTimer << 5, slot->extraFrames));
                    }

                    break;

                case PAL_BLEND_FROM_ALT:
                    if (slot->extraA != 0)
                    {
                        blendRows(palettes + colorIndex + slot->extraA, slot->altColors + slot->extraA,
                                  slot->colors + slot->extraA, 1,
                                  DIV(slot->extraTimer << 5, slot->extraFrames));
                    }

                    if (slot->extraB != 0)
                    {
                        blendRows(palettes + colorIndex + slot->extraB, slot->altColors + slot->extraB,
                                  slot->colors + slot->extraB, 1,
                                  DIV(slot->extraTimer << 5, slot->extraFrames));
                    }

                    break;
                }

                /* the extra colors of the screen row are updated */
                if (slot->extraA != 0)
                    (BG_PALETTE(0) + colorIndex)[slot->extraA] = (palettes + colorIndex)[slot->extraA];
                if (slot->extraB != 0)
                    (BG_PALETTE(0) + colorIndex)[slot->extraB] = (palettes + colorIndex)[slot->extraB];

                mark_palette_dirty(slot);
            }

            /* the extra blend is complete: its next step begins */
            if (slot->extraFrames <= slot->extraTimer)
            {
                slot->extraTimer = 0;

                if (slot->mode == PAL_SLOT_BLEND_ONCE)
                {
                    /* BUG: this counts `step`, not `extraStep` */
                    if (slot->altColors2 == NULL || ++slot->step > PAL_BLEND_ALT_TO_ALT2)
                    {
                        if (slot->timer == SLOT_TIMER_OFF)
                            release = true;
                        else
                            slot->extraTimer |= SLOT_TIMER_OFF;
                    }
                }
                else if (slot->altColors2 == NULL)
                {
                    slot->extraStep ^= PAL_BLEND_TO_ALT ^ PAL_BLEND_FROM_ALT;
                }
                else if (++slot->extraStep > PAL_BLEND_FROM_ALT2)
                {
                    slot->extraStep = PAL_BLEND_TO_ALT;
                }
            }

            break;
        }

        /* the timers count on one frame, unless they are off */
        if (slot->mode != 0 && slot->extraFrames != 0 && slot->extraTimer != SLOT_TIMER_OFF)
            slot->extraTimer++;
        if (slot->timer != SLOT_TIMER_OFF)
            slot->timer++;

        /* a slot whose animation is over is stopped */
        if (release)
        {
            anim_stop(i, 0);
            release = false;
        }
    }

    /* no fade: the palettes are done for this frame */
    if (fadeFrames == 0)
        return;

    /* the fade goes one step further */
    fadeLevel += fadeStep;
    if (MOD(fadeLevel << 5, fadeFrames) == 0)
    {
        /* the BG and OBJ rows are blended with the fade color */
        blend_rows(palettes, BG_PALETTE(0), DIV(fadeLevel << 5, fadeFrames), fadeBgMask, fadeColor, 0);
        blend_rows(palettes + 16 * 16, OBJ_PALETTE(0), DIV(fadeLevel << 5, fadeFrames), fadeObjMask,
                   fadeColor, 0);
        gSys.bgPalDirty |= fadeBgMask;
        gSys.objPalDirty |= fadeObjMask;
    }

    /* a fade that goes out and back turns round at full color */
    if (fadeFlags & PALETTE_FADE_AND_BACK)
    {
        /* full color reached: the fade turns round */
        if (fadeStep == 1 && fadeFrames <= fadeLevel)
        {
            fadeStep = -1;
            fadeLevel = fadeFrames;
            return;
        }

        /* still going back: wait until the color is gone */
        if (fadeStep != -1 || fadeLevel != 0)
            return;

        /* the fade is back at nothing: it frees itself or is reset */
        if (fadeFlags & PALETTE_FADE_THEN_FREE)
        {
            delete this;
        }
        else
        {
            fadeFlags = 0;
            fadeColor = 0;
            fadeFrames = 0;
            fadeSixteenth = 0;
            fadeStep = 0;
        }
    }
    else if ((fadeFlags & PALETTE_FADE_OUT) ? fadeFrames <= fadeLevel : fadeLevel == 0)
    {
        if (fadeFlags & PALETTE_FADE_THEN_FREE)
        {
            delete this;
        }
        else
        {
            fadeFlags = 0;
            fadeColor = 0;
            fadeFrames = 0;
            fadeSixteenth = 0;
            fadeStep = 0;
        }
    }
}

/* ==========================================================================
 * Blending the rows of the palettes
 * ========================================================================== */

/* Blends the rows whose bits are set, or fills them with the color. */
void PaletteFader::blend_rows(u16 *src, u16 *dst, u16 level, u16 rows, u16 color, u8 fill)
{
    s32 row;
    u16 runStart = 0;
    bool inRun = false;

    /* the rows that are set form runs, and each run is done at once */
    for (row = 0; row < 16; row++)
    {
        /* a run of set rows ends before this row */
        if (((rows >> row) & 1) == 0 && runStart != row && inRun == true)
        {
            if (fill)
            {
                gMemFill((color << 16) | color, dst + runStart * 16, (row - runStart) * 32);
            }
            else
            {
                blend(dst + runStart * 16, src + runStart * 16, color, (row - runStart) * 16, level);
            }

            inRun = false;
            runStart = row + 1;
            if (row == 15)
                break;
        }

        /* a run of set rows starts here */
        if ((rows & (1 << row)) && inRun == false)
        {
            runStart = row;
            inRun = true;
        }
    }

    /* a run that reaches the last row is done too */
    if (row == 16 && inRun == true)
    {
        if (fill)
        {
            gMemFill((color << 16) | color, dst + runStart * 16, (row - runStart) * 32);
        }
        else
        {
            blend(dst + runStart * 16, src + runStart * 16, color, (row - runStart) * 16, level);
        }
    }

    /* the extra colors (ten rows at the end) are done in one go */
    if (extraSrc != NULL && extraDst != NULL)
    {
        if (fill)
        {
            CpuFill16(color, extraDst, 10 * PALETTE_SIZE);
        }
        else
        {
            blend(extraDst, extraSrc, color, 160, level);
        }
    }
}
