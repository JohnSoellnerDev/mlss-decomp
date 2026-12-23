/* agbcc: -fno-builtin */
/* Fades of whole palettes, and moving palettes of the ROM in their slots (struct PaletteFader). */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/palette_fader.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

extern const u8 gPaletteFaderClass[];
extern const u8 gHeapTagFaderPalettes[];
extern const u8 gHeapTagFaderRoutines[];
extern const u8 gHeapTagFaderSlots[];

/* A moving palette in the ROM: what palette_anim_start fills a slot of a PaletteFader with. The colours come
 * twice, the second time for the Game Boy Player. */
struct PaletteAnim
{
    u16 kind; /* bits 0-3 palette row, 4-6 mode, 7 OBJ palette */
    u16 range; /* bits 0-3 last colour, 4-7 first colour */
    u16 frames;
    u16 extra; /* bits 0-3 and 4-7: the two extra colours */
    u16 extraFrames;
    u16 id;
    u16 altColours[2][0x10];
    u16 altColours2[2][0x10];
};

extern const struct PaletteAnim *const gPaletteAnims0[];
extern const struct PaletteAnim *const gPaletteAnims1[];
extern const struct PaletteAnim *const gPaletteAnims2[];
extern const struct PaletteAnim *const gPaletteAnims3[];
extern const struct PaletteAnim *const gPaletteAnims6[];
extern const struct PaletteAnim *const gPaletteAnims7[];
extern const struct PaletteAnim *const gPaletteAnims8[];
extern const struct PaletteAnim *const gPaletteAnims9[];
extern const struct PaletteAnim *const gPaletteAnimsA[];

/* Sets up a palette fader: it fades all palettes and keeps `entryCount` palettes that animate. The blend
 * routines are copied to RAM. */
struct PaletteFader *palette_fader_init(struct PaletteFader *fader, u8 kind, const u8 *tag, u8 entryCount)
{
    u32 entryWords;
    u16 zero;
    u16 *src = &zero;

    task_insert(&fader->task, kind, tag);
    fader->task.vtable = gPaletteFaderClass;
    fader->palettes = heap_new_array(0x400, 0, gHeapTagFaderPalettes, 0);
    fader->routines = heap_new_array(0x258, 0, gHeapTagFaderRoutines, 0);
    CpuCopy32(palette_routines, fader->routines, 0x258); /* 0x96 words */
    fader->blendRows = fader->routines;
    fader->blend = fader->routines + 0x88; /* palette_blend_to_color */
    fader->rotate = fader->routines + 0x13C; /* palette_rotate */
    fader->slotCount = entryCount;
    fader->takenRows = 0;
    entryWords = entryCount * 7; /* sizeof(struct PaletteSlot) / 4 per entry */
    fader->slots = heap_new_array(entryWords << 2, 0, gHeapTagFaderSlots, 0);
    zero = 0;
    cpu_set(src, fader->slots, CPU_SET_SRC_FIXED | (entryWords * 4 / 2 & 0x1FFFFF));
    fader->fadeFlags = 0;
    fader->fadeColour = 0;
    fader->fadeFrames = 0;
    fader->fadeSixteenth = 0;
    fader->fadeStep = 0;
    fader->fadeLevel = 0;
    fader->fadeBgRows = 0;
    fader->fadeObjRows = 0;
    fader->savedFrames = 0;
    return fader;
}

struct PaletteAnimTables
{
    const struct PaletteAnim *const *table[11];
};

extern const u8 gPaletteAnimTables[];
extern const u8 gHeapTagPaletteAnim[];
extern const u8 gHeapTagPaletteAnimAlt[];
extern const u8 gHeapTagPaletteAnimAlt2[];

u8 palette_anim_start(struct PaletteFader *fader, u8 mode, u16 key, u8 attr, u16 unused4, u16 unused5)
{
    struct PaletteSlot *walk = fader->slots;
    struct PaletteAnimTables tables = *((const struct PaletteAnimTables *)gPaletteAnimTables);
    u8 slot;
    s32 i;
    u32 tbl;
    u32 idx;
    const struct PaletteAnim *const *anims;

    if (mode == 0xFF)
    {
        for (i = 0; i < fader->slotCount; i++, walk++)
        {
            if (walk->kind.bits.state == 0)
            {
                slot = i;
                break;
            }
        }

        if (i == fader->slotCount)
            return 0xFF;
    }
    else
    {
        slot = mode;
    }
    tbl = key >> 12;
    idx = key & 0xFFF;
    if (tbl > 10)
        return 0xFF;
    anims = tables.table[tbl];
    fader->slots[slot].kind.bits.state = 1;
    fader->slots[slot].kind.bits.mode = (anims[idx]->kind & 0x70) >> 4;
    if (attr == 0xFF)
    {
        fader->slots[slot].kind.bits.isObj = (anims[idx]->kind & 0x80) >> 7;
        fader->slots[slot].rows.bits.row = anims[idx]->kind & 0xF;
    }
    else
    {
        fader->slots[slot].kind.bits.isObj = (attr & 0x10) >> 4;
        fader->slots[slot].rows.bits.row = attr & 0xF;
    }
    fader->slots[slot].rows.bits.first = (anims[idx]->range & 0xF0) >> 4;
    fader->slots[slot].altRow.bits.last = anims[idx]->range & 0xF;
    fader->slots[slot].frames = anims[idx]->frames;
    fader->slots[slot].extra.bits.a = (anims[idx]->extra & 0xF0) >> 4;
    fader->slots[slot].extra.bits.b = anims[idx]->extra & 0xF;
    if (anims[idx]->extra != 0)
        fader->slots[slot].extraFrames = anims[idx]->extraFrames;
    fader->slots[slot].timer = 0;
    fader->slots[slot].extraTimer = 0;
    fader->slots[slot].direction = 1;
    fader->slots[slot].phase.bits.step = 0;
    fader->slots[slot].phase.bits.extraStep = 0;
    {
        struct PaletteSlot *e = (struct PaletteSlot *)(slot * sizeof(struct PaletteSlot) + (u32)fader->slots);

        e->colours = heap_new_array(0x20, 0, gHeapTagPaletteAnim, 0);
    }
    fader->colourIndex = (fader->slots[slot].kind.bits.isObj << 8) + (fader->slots[slot].rows.bits.row << 4);
    CpuCopy32(BG_PALETTE(0) + fader->colourIndex, fader->palettes + fader->colourIndex, 0x20);
    CpuCopy32(BG_PALETTE(0) + fader->colourIndex, fader->slots[slot].colours, 0x20);
    if (fader->slots[slot].kind.bits.mode & 6)
    {
        {
            struct PaletteSlot *e = &fader->slots[slot];

            e->altColours = heap_new_array(0x20, 0, gHeapTagPaletteAnimAlt, 0);
        }
        if (fader->slots[slot].altRow.bits.last == fader->slots[slot].rows.bits.row ||
            fader->slots[slot].kind.bits.isObj)
        {
            if (gSys.gbPlayer == 0)
            {
                CpuCopy32(anims[idx]->altColours[0], fader->slots[slot].altColours, 0x20);
            }
            else
            {
                CpuCopy32(anims[idx]->altColours[1], fader->slots[slot].altColours, 0x20);
            }
            if (fader->slots[slot].rows.bits.first == fader->slots[slot].altRow.bits.last)
            {
                {
                    struct PaletteSlot *e = &fader->slots[slot];

                    e->altColours2 = heap_new_array(0x20, 0, gHeapTagPaletteAnimAlt2, 0);
                }
                if (gSys.gbPlayer == 0)
                {
                    CpuCopy32(anims[idx]->altColours2[0], fader->slots[slot].altColours2, 0x20);
                }
                else
                {
                    CpuCopy32(anims[idx]->altColours2[1], fader->slots[slot].altColours2, 0x20);
                }
            }
            else
            {
                fader->slots[slot].altColours2 = NULL;
            }
        }
        else
        {
            fader->colourIndex =
                (fader->slots[slot].kind.bits.isObj << 8) + (fader->slots[slot].altRow.bits.last << 4);
            CpuCopy32(BG_PALETTE(0) + fader->colourIndex, fader->slots[slot].altColours, 0x20);
            if (fader->slots[slot].rows.bits.first != 0xF &&
                fader->slots[slot].rows.bits.first != fader->slots[slot].rows.bits.row)
            {
                {
                    struct PaletteSlot *e = &fader->slots[slot];

                    e->altColours2 = heap_new_array(0x20, 0, gHeapTagPaletteAnimAlt2, 0);
                }
                fader->colourIndex =
                    (fader->slots[slot].kind.bits.isObj << 8) + (fader->slots[slot].rows.bits.first << 4);
                CpuCopy32(BG_PALETTE(0) + fader->colourIndex, fader->slots[slot].altColours2, 0x20);
            }
            else
            {
                fader->slots[slot].altColours2 = NULL;
            }
        }
    }
    fader->takenRows |= (1 << fader->slots[slot].rows.bits.row) << (fader->slots[slot].kind.bits.isObj << 4);
    if (fader->slots[slot].kind.bits.mode == PAL_SLOT_CYCLE && fader->slots[slot].extraFrames != 0)
        fader->slots[slot].extraTimer = 0xFFFF;
    return slot;
}

/* Stops the animated palette of a slot and frees its row, with restorePalette after putting its colours back.
 * Returns 0 if the slot was free. */
u32 palette_anim_stop(struct PaletteFader *fader, u8 slotIndex, u8 restorePalette)
{
    if (fader->slots[slotIndex].frames == 0)
        return 0;
    fader->takenRows ^= (1 << fader->slots[slotIndex].rows.bits.row)
                        << (fader->slots[slotIndex].kind.bits.isObj << 4);
    /* first colour of the palette row: BG rows 0-15, OBJ rows 16-31 */
    fader->colourIndex =
        (fader->slots[slotIndex].kind.bits.isObj << 8) + (fader->slots[slotIndex].rows.bits.row << 4);
    if (restorePalette != 0)
    {
        CpuCopy32(fader->slots[slotIndex].colours, BG_PALETTE(0) + fader->colourIndex, 0x20);
        if (fader->slots[slotIndex].kind.bits.isObj)
            gSys.objPalDirty |= 1 << fader->slots[slotIndex].rows.bits.row;
        else
            gSys.bgPalDirty |= 1 << fader->slots[slotIndex].rows.bits.row;
    }
    if (fader->slots[slotIndex].kind.bits.mode & 6)
    {
        if (fader->slots[slotIndex].altColours2 != NULL)
            heap_delete_array(fader->slots[slotIndex].altColours2);
        if (fader->slots[slotIndex].altColours != NULL)
            heap_delete_array(fader->slots[slotIndex].altColours);
    }
    if (fader->slots[slotIndex].colours != NULL)
        heap_delete_array(fader->slots[slotIndex].colours);
    fader->slots[slotIndex].kind.bits.state = 0;
    fader->slots[slotIndex].kind.bits.isObj = 0;
    fader->slots[slotIndex].kind.bits.mode = 0;
    fader->slots[slotIndex].rows.bits.row = 0;
    fader->slots[slotIndex].rows.bits.first = 0;
    fader->slots[slotIndex].altRow.bits.last = 0;
    fader->slots[slotIndex].frames = 0;
    fader->slots[slotIndex].extra.bits.a = 0;
    fader->slots[slotIndex].extra.bits.b = 0;
    fader->slots[slotIndex].extraFrames = 0;
    fader->slots[slotIndex].timer = 0;
    fader->slots[slotIndex].extraTimer = 0;
    fader->slots[slotIndex].direction = 0;
    fader->slots[slotIndex].phase.bits.step = 0;
    fader->slots[slotIndex].phase.bits.extraStep = 0;
    return 1;
}

/* Starts fading the given rows of the BG and the OBJ palettes to a colour (PALETTE_FADE_OUT) or from it, over
 * `frames` frames, and 160 more colours from extraSrc to extraDst. Does nothing while a fade runs. */
void palette_fade_start(struct PaletteFader *fader, u8 mode, u16 colour, u16 frames, u32 bgRows, u32 objRows,
                        u16 *extraSrc, u16 *extraDst)
{
    u16 bgMask;
    u16 objMask;
    u16 length;
    u32 framesHi;

    framesHi = frames << 16;
    length = framesHi >> 16;
    bgMask = bgRows;
    objMask = objRows;
    if (fader->fadeFrames != 0)
        return;
    fader->fadeFlags = mode;
    if (objMask == 0)
        fader->fadeFlags = mode | PALETTE_FADE_NO_OBJ;
    if (bgMask == 0)
        fader->fadeFlags |= PALETTE_FADE_NO_BG;
    fader->savedFrames = 0;
    fader->fadeColour = colour;
    fader->fadeFrames = length;
    fader->fadeSixteenth = framesHi >> 20;
    if ((fader->fadeFlags & PALETTE_FADE_OUT) != 0)
    {
        fader->fadeStep = 1;
        fader->fadeLevel = 0;
    }
    else
    {
        fader->fadeStep = -1;
        fader->fadeLevel = length;
    }
    fader->fadeBgRows = bgMask;
    fader->fadeObjRows = objMask;
    fader->extraSrc = extraSrc;
    fader->extraDst = extraDst;
    CpuCopy32(BG_PALETTE(0), fader->palettes, 0x400);
    if ((fader->fadeFlags & PALETTE_FADE_OUT) != 0)
        return;
    /* fading back in: fill the rows with the fade colour now, and mark them for upload */
    palette_fader_blend_rows(fader, NULL, BG_PALETTE(0), 0, fader->fadeBgRows, colour, 1);
    palette_fader_blend_rows(fader, NULL, OBJ_PALETTE(0), 0, fader->fadeObjRows, colour, 1);
    gSys.bgPalDirty |= fader->fadeBgRows;
    gSys.objPalDirty |= fader->fadeObjRows;
}

/* The number of the animated palette that a graphic (bank + 1 in bits 12-15, id) has, or 0xFFFF */
u16 palette_anim_find(u32 unused, u16 key)
{
    const struct PaletteAnim *const *entries;
    u32 shifted = key << 16;
    u16 id = shifted >> 16;
    u16 bank = (shifted >> 28) - 1;
    s32 count;
    u32 table;
    s32 i;

    switch (bank)
    {
    case 3:
        entries = gPaletteAnims0;
        count = 0x30;
        table = 0;
        break;
    case 1:
        entries = gPaletteAnims1;
        count = 0x1A;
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
        count = 0xB;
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
        table = 0xA;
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
    for (i = 0; i < count; i++)
    {
        if (entries[i]->id == id)
            return (table << 12) | i;
    }
    return 0xFFFF;
}

/* Frees the palettes of the slots and the buffers of the table, and takes it off task list `taskKind`. */
static inline void fader_free(struct PaletteFader *fader, u32 taskKind)
{
    struct PaletteSlot *entry;
    s32 i;

    fader->task.vtable = gPaletteFaderClass;
    entry = fader->slots;
    for (i = 0; i < fader->slotCount; i++, entry++)
    {
        if (entry->kind.bits.state != 0)
        {
            if (entry->kind.bits.mode & 6)
            {
                if (entry->altColours2 != NULL)
                    heap_delete(entry->altColours2);
                heap_delete(entry->altColours);
            }
            heap_delete(entry->colours);
        }
    }
    if (fader->slots != NULL)
        heap_delete_array(fader->slots);
    if (fader->routines != NULL)
        heap_delete_array(fader->routines);
    if (fader->palettes != NULL)
        heap_delete_array(fader->palettes);
    task_remove(&fader->task, taskKind);
}

void palette_fader_step(struct PaletteFader *fader)
{
    struct PaletteSlot *e;
    s32 i;
    s32 release;
    u16 colors[2];

    release = 0;
    e = fader->slots;
    if (fader->fadeFrames == 0 && fader->takenRows == 0)
        return;
    for (i = 0; i < fader->slotCount; i++, e++)
    {
        if (e->direction == 0)
            continue;
        if (e->kind.bits.state != 1)
            continue;
        fader->colourIndex = (e->kind.bits.isObj << 8) + (e->rows.bits.row << 4);
        switch (e->kind.bits.mode)
        {
        case PAL_SLOT_CYCLE:
        {
            s32 rem;

            if (e->extraTimer == 0xFFFF)
            {
                e->extraTimer = e->rows.bits.first + 1;
                break;
            }
            if (e->extraFrames != 0 &&
                (e->extraTimer == e->extra.bits.a || e->extraTimer == e->extra.bits.b - 1))
                colors[0] = e->extraFrames;
            else
                colors[0] = e->frames;
            rem = MOD(e->timer, colors[0]);
            if (rem != 0)
                break;
            fader->rotate(fader->palettes + fader->colourIndex, e->colours, e->rows.bits.first,
                          e->altRow.bits.last, 0x10, e->extraTimer);
            e->extraTimer++;
            if (e->altRow.bits.last < e->extraTimer)
                e->extraTimer = e->rows.bits.first;
            e->timer = rem;
            CpuCopy32(fader->palettes + fader->colourIndex, BG_PALETTE(0) + fader->colourIndex, 0x20);
            if (e->kind.bits.isObj)
                gSys.objPalDirty |= 1 << e->rows.bits.row;
            else
                gSys.bgPalDirty |= 1 << e->rows.bits.row;
            break;
        }
        case PAL_SLOT_CYCLE_BOTH_WAYS:
            if (e->extraTimer == 0xFFFF)
            {
                e->extraTimer = e->rows.bits.first + 1;
                break;
            }
            if (e->extraFrames != 0 &&
                (e->extraTimer == e->extra.bits.a || e->extraTimer == e->extra.bits.b - 1))
                colors[0] = e->extraFrames;
            else
                colors[0] = e->frames;
            if (MOD(e->timer, colors[0]) != 0)
                break;
            fader->rotate(fader->palettes + fader->colourIndex, e->colours, e->rows.bits.first,
                          e->altRow.bits.last, 0x10, e->extraTimer);
            if (e->direction == -1 && e->extraTimer == 0)
                e->direction = 1;
            else if (e->direction == 1 && e->extraTimer == e->altRow.bits.last - e->rows.bits.first)
                e->direction = -1;
            e->extraTimer += e->direction;
            e->timer = 0;
            CpuCopy32(fader->palettes + fader->colourIndex, BG_PALETTE(0) + fader->colourIndex, 0x20);
            if (e->kind.bits.isObj)
                gSys.objPalDirty |= 1 << e->rows.bits.row;
            else
                gSys.bgPalDirty |= 1 << e->rows.bits.row;
            break;
        case PAL_SLOT_SWAP:
        case PAL_SLOT_SWAP_ONCE:
            if (MOD(e->timer, e->frames) == 0)
            {
                if (e->extraFrames != 0)
                {
                    if (e->extra.bits.a != 0)
                        colors[0] = (fader->palettes + fader->colourIndex)[e->extra.bits.a];
                    if (e->extra.bits.b != 0)
                        colors[1] = (fader->palettes + fader->colourIndex)[e->extra.bits.b];
                }
                switch (DIV(e->timer, e->frames))
                {
                case 1:
                    CpuCopy32(e->altColours, fader->palettes + fader->colourIndex, 0x20);
                    break;
                case 2:
                    if (e->altColours2 == NULL)
                        CpuCopy32(e->colours, fader->palettes + fader->colourIndex, 0x20);
                    else
                        CpuCopy32(e->altColours2, fader->palettes + fader->colourIndex, 0x20);
                    break;
                case 0:
                case 3:
                    CpuCopy32(e->colours, fader->palettes + fader->colourIndex, 0x20);
                    e->timer = 0;
                    break;
                }
                if (e->extraFrames != 0)
                {
                    if (e->extra.bits.a != 0)
                        (fader->palettes + fader->colourIndex)[e->extra.bits.a] = colors[0];
                    if (e->extra.bits.b != 0)
                        (fader->palettes + fader->colourIndex)[e->extra.bits.b] = colors[1];
                }
                CpuCopy32(fader->palettes + fader->colourIndex, BG_PALETTE(0) + fader->colourIndex, 0x20);
                if (e->kind.bits.isObj)
                    gSys.objPalDirty |= 1 << e->rows.bits.row;
                else
                    gSys.bgPalDirty |= 1 << e->rows.bits.row;
                if (DIV(e->timer, e->frames) == 1)
                {
                    if (e->kind.bits.mode == PAL_SLOT_SWAP_ONCE && e->altColours2 == NULL)
                    {
                        if (e->extraFrames != 0)
                        {
                            if (e->extraTimer != 0xFFFF)
                                e->timer = 0xFFF;
                        }
                        else
                        {
                            release = 1;
                        }
                    }
                }
                else if (DIV(e->timer, e->frames) == 2)
                {
                    if (e->altColours2 == NULL)
                    {
                        e->timer = 0;
                    }
                    else if (e->kind.bits.mode == PAL_SLOT_SWAP_ONCE)
                    {
                        if (e->extraFrames != 0 && e->extraTimer != 0xFFFF)
                            e->timer |= 0xFFFF;
                        else
                            release = 1;
                    }
                }
            }
            if (e->extraFrames == 0)
                break;
            if (MOD(e->extraTimer, e->extraFrames) != 0)
                break;
            switch (DIV(e->extraTimer, e->extraFrames))
            {
            case 1:
                if (e->extra.bits.a != 0)
                    (fader->palettes + fader->colourIndex)[e->extra.bits.a] = e->altColours[e->extra.bits.a];
                if (e->extra.bits.b != 0)
                    (fader->palettes + fader->colourIndex)[e->extra.bits.b] = e->altColours[e->extra.bits.b];
                break;
            case 2:
                if (e->altColours2 == NULL)
                {
                    if (e->extra.bits.a != 0)
                        (fader->palettes + fader->colourIndex)[e->extra.bits.a] = e->colours[e->extra.bits.a];
                    if (e->extra.bits.b != 0)
                        (fader->palettes + fader->colourIndex)[e->extra.bits.b] = e->colours[e->extra.bits.b];
                }
                else
                {
                    if (e->extra.bits.a != 0)
                        (fader->palettes + fader->colourIndex)[e->extra.bits.a] =
                            e->altColours2[e->extra.bits.a];
                    if (e->extra.bits.b != 0)
                        (fader->palettes + fader->colourIndex)[e->extra.bits.b] =
                            e->altColours2[e->extra.bits.b];
                }
                break;
            case 0:
            case 3:
                if (e->extra.bits.a != 0)
                    (fader->palettes + fader->colourIndex)[e->extra.bits.a] = e->colours[e->extra.bits.a];
                if (e->extra.bits.a != 0)
                    (fader->palettes + fader->colourIndex)[e->extra.bits.b] = e->colours[e->extra.bits.b];
                e->extraTimer = 0;
                break;
            }
            if (e->extra.bits.a != 0)
                (BG_PALETTE(0) + fader->colourIndex)[e->extra.bits.a] =
                    (fader->palettes + fader->colourIndex)[e->extra.bits.a];
            if (e->extra.bits.b != 0)
                (BG_PALETTE(0) + fader->colourIndex)[e->extra.bits.b] =
                    (fader->palettes + fader->colourIndex)[e->extra.bits.b];
            if (e->kind.bits.isObj)
                gSys.objPalDirty |= 1 << e->rows.bits.row;
            else
                gSys.bgPalDirty |= 1 << e->rows.bits.row;
            if (DIV(e->extraTimer, e->extraFrames) == 1)
            {
                if (e->kind.bits.mode == PAL_SLOT_SWAP_ONCE && e->altColours2 == NULL)
                {
                    if (e->timer != 0xFFFF)
                        e->extraTimer = 0xFFF;
                    else
                        release = 1;
                }
            }
            else if (DIV(e->extraTimer, e->extraFrames) == 2)
            {
                if (e->altColours2 == NULL)
                {
                    e->extraTimer = 0;
                }
                else if (e->kind.bits.mode == PAL_SLOT_SWAP_ONCE)
                {
                    if (e->timer != 0xFFFF)
                        e->extraTimer |= 0xFFFF;
                    else
                        release = 1;
                }
            }
            break;
        case PAL_SLOT_BLEND:
        case PAL_SLOT_BLEND_ONCE:
            if (MOD(e->timer << 5, e->frames) == 0)
            {
                if (e->extraFrames != 0)
                {
                    if (e->extra.bits.a != 0)
                        colors[0] = (fader->palettes + fader->colourIndex)[e->extra.bits.a];
                    if (e->extra.bits.b != 0)
                        colors[1] = (fader->palettes + fader->colourIndex)[e->extra.bits.b];
                }
                switch (e->phase.bits.step)
                {
                case 0:
                    fader->blendRows(fader->palettes + fader->colourIndex, e->colours, e->altColours, 0x10,
                                     DIV(e->timer << 5, e->frames));
                    break;
                case 1:
                    fader->blendRows(fader->palettes + fader->colourIndex, e->altColours, e->altColours2,
                                     0x10, DIV(e->timer << 5, e->frames));
                    break;
                case 2:
                    fader->blendRows(fader->palettes + fader->colourIndex, e->altColours2, e->colours, 0x10,
                                     DIV(e->timer << 5, e->frames));
                    break;
                case 3:
                    fader->blendRows(fader->palettes + fader->colourIndex, e->altColours, e->colours, 0x10,
                                     DIV(e->timer << 5, e->frames));
                    break;
                }
                if (e->extraFrames != 0)
                {
                    if (e->extra.bits.a != 0)
                        (fader->palettes + fader->colourIndex)[e->extra.bits.a] = colors[0];
                    if (e->extra.bits.b != 0)
                        (fader->palettes + fader->colourIndex)[e->extra.bits.b] = colors[1];
                }
                CpuCopy32(fader->palettes + fader->colourIndex, BG_PALETTE(0) + fader->colourIndex, 0x20);
                if (e->kind.bits.isObj)
                    gSys.objPalDirty |= 1 << e->rows.bits.row;
                else
                    gSys.bgPalDirty |= 1 << e->rows.bits.row;
                if (e->frames <= e->timer)
                {
                    e->timer = 0;
                    if (e->kind.bits.mode == PAL_SLOT_BLEND_ONCE)
                    {
                        if (e->altColours2 == NULL || ++e->phase.bits.step > 1)
                        {
                            if (e->extraTimer == 0xFFFF || e->extraFrames == 0)
                                release = 1;
                            else
                                e->timer |= 0xFFFF;
                        }
                    }
                    else if (e->altColours2 == NULL)
                    {
                        e->phase.bits.step ^= 3;
                    }
                    else if (++e->phase.bits.step > 2)
                    {
                        e->phase.bits.step = 0;
                    }
                }
            }
            if (e->extraFrames == 0)
                break;
            if (MOD(e->extraTimer << 5, e->extraFrames) == 0)
            {
                switch (e->phase.bits.extraStep)
                {
                case 0:
                    if (e->extra.bits.a != 0)
                        fader->blendRows(fader->palettes + fader->colourIndex + e->extra.bits.a,
                                         e->colours + e->extra.bits.a, e->altColours + e->extra.bits.a, 1,
                                         DIV(e->extraTimer << 5, e->extraFrames));
                    if (e->extra.bits.b != 0)
                        fader->blendRows(fader->palettes + fader->colourIndex + e->extra.bits.b,
                                         e->colours + e->extra.bits.b, e->altColours + e->extra.bits.b, 1,
                                         DIV(e->extraTimer << 5, e->extraFrames));
                    break;
                case 1:
                    if (e->extra.bits.a != 0)
                        fader->blendRows(fader->palettes + fader->colourIndex + e->extra.bits.a,
                                         e->altColours + e->extra.bits.a, e->altColours2 + e->extra.bits.a, 1,
                                         DIV(e->extraTimer << 5, e->extraFrames));
                    if (e->extra.bits.b != 0)
                        fader->blendRows(fader->palettes + fader->colourIndex + e->extra.bits.b,
                                         e->altColours + e->extra.bits.b, e->altColours2 + e->extra.bits.b, 1,
                                         DIV(e->extraTimer << 5, e->extraFrames));
                    break;
                case 2:
                    if (e->extra.bits.a != 0)
                        fader->blendRows(fader->palettes + fader->colourIndex + e->extra.bits.a,
                                         e->altColours2 + e->extra.bits.a, e->colours + e->extra.bits.a, 1,
                                         DIV(e->extraTimer << 5, e->extraFrames));
                    if (e->extra.bits.b != 0)
                        fader->blendRows(fader->palettes + fader->colourIndex + e->extra.bits.b,
                                         e->altColours2 + e->extra.bits.b, e->colours + e->extra.bits.b, 1,
                                         DIV(e->extraTimer << 5, e->extraFrames));
                    break;
                case 3:
                    if (e->extra.bits.a != 0)
                        fader->blendRows(fader->palettes + fader->colourIndex + e->extra.bits.a,
                                         e->altColours + e->extra.bits.a, e->colours + e->extra.bits.a, 1,
                                         DIV(e->extraTimer << 5, e->extraFrames));
                    if (e->extra.bits.b != 0)
                        fader->blendRows(fader->palettes + fader->colourIndex + e->extra.bits.b,
                                         e->altColours + e->extra.bits.b, e->colours + e->extra.bits.b, 1,
                                         DIV(e->extraTimer << 5, e->extraFrames));
                    break;
                }
                if (e->extra.bits.a != 0)
                    (BG_PALETTE(0) + fader->colourIndex)[e->extra.bits.a] =
                        (fader->palettes + fader->colourIndex)[e->extra.bits.a];
                if (e->extra.bits.b != 0)
                    (BG_PALETTE(0) + fader->colourIndex)[e->extra.bits.b] =
                        (fader->palettes + fader->colourIndex)[e->extra.bits.b];
                if (e->kind.bits.isObj)
                    gSys.objPalDirty |= 1 << e->rows.bits.row;
                else
                    gSys.bgPalDirty |= 1 << e->rows.bits.row;
            }
            if (e->extraFrames <= e->extraTimer)
            {
                e->extraTimer = 0;
                if (e->kind.bits.mode == PAL_SLOT_BLEND_ONCE)
                {
                    if (e->altColours2 == NULL || ++e->phase.bits.step > 1)
                    {
                        if (e->timer == 0xFFFF)
                            release = 1;
                        else
                            e->extraTimer |= 0xFFFF;
                    }
                }
                else if (e->altColours2 == NULL)
                {
                    e->phase.bits.extraStep ^= 3;
                }
                else if (++e->phase.bits.extraStep > 2)
                {
                    e->phase.bits.extraStep = 0;
                }
            }
            break;
        }
        if (e->kind.bits.mode != 0 && e->extraFrames != 0 && e->extraTimer != 0xFFFF)
            e->extraTimer++;
        if (e->timer != 0xFFFF)
            e->timer++;
        if (release)
        {
            palette_anim_stop(fader, i, 0);
            release = 0;
        }
    }
    if (fader->fadeFrames == 0)
        return;
    fader->fadeLevel += fader->fadeStep;
    if (MOD(fader->fadeLevel << 5, fader->fadeFrames) == 0)
    {
        palette_fader_blend_rows(fader, fader->palettes, BG_PALETTE(0),
                                 DIV(fader->fadeLevel << 5, fader->fadeFrames), fader->fadeBgRows,
                                 fader->fadeColour, 0);
        palette_fader_blend_rows(fader, fader->palettes + 16 * 16, OBJ_PALETTE(0),
                                 DIV(fader->fadeLevel << 5, fader->fadeFrames), fader->fadeObjRows,
                                 fader->fadeColour, 0);
        gSys.bgPalDirty |= fader->fadeBgRows;
        gSys.objPalDirty |= fader->fadeObjRows;
    }
    if (fader->fadeFlags & PALETTE_FADE_AND_BACK)
    {
        if (fader->fadeStep == 1 && fader->fadeFrames <= fader->fadeLevel)
        {
            fader->fadeStep = -1;
            fader->fadeLevel = fader->fadeFrames;
            return;
        }
        if (fader->fadeStep != -1 || fader->fadeLevel != 0)
            return;
        if (fader->fadeFlags & PALETTE_FADE_THEN_FREE)
        {
            if (fader != NULL)
                fader_free(fader, 3);
        }
        else
        {
            fader->fadeFlags = 0;
            fader->fadeColour = 0;
            fader->fadeFrames = 0;
            fader->fadeSixteenth = 0;
            fader->fadeStep = 0;
        }
    }
    else if ((fader->fadeFlags & PALETTE_FADE_OUT) ? fader->fadeFrames <= fader->fadeLevel
                                                   : fader->fadeLevel == 0)
    {
        if (fader->fadeFlags & PALETTE_FADE_THEN_FREE)
        {
            if (fader != NULL)
                fader_free(fader, 3);
        }
        else
        {
            fader->fadeFlags = 0;
            fader->fadeColour = 0;
            fader->fadeFrames = 0;
            fader->fadeSixteenth = 0;
            fader->fadeStep = 0;
        }
    }
}

/* Blends the rows whose bits are set, or fills them with the colour. */
void palette_fader_blend_rows(struct PaletteFader *fader, u16 *src, u16 *dst, u16 level, u16 rows, u16 colour,
                              u8 fill)
{
    u16 runStart;
    s32 inRun;
    s32 bitIndex;
    s32 row;

    runStart = 0;
    inRun = FALSE;
    for (row = 0; row < 16; row++)
    {
        if ((!((rows >> row) & 1)) && runStart != row && inRun == TRUE)
        {
            if (fill)
            {
                MEM_FILL((colour << 16) | colour, dst + runStart * 16, (row - runStart) * 32);
            }
            else
            {
                fader->blend(dst + runStart * 16, src + runStart * 16, colour, (row - runStart) * 16, level);
            }
            inRun = FALSE;
            runStart = row + 1;
            if (row == 15)
                break;
        }
        bitIndex = row;
        if (((rows >> bitIndex) & 1) && inRun == FALSE)
        {
            runStart = row;
            inRun = TRUE;
        }
    }

    if (row == 16 && inRun == TRUE)
    {
        if (fill)
        {
            MEM_FILL((colour << 16) | colour, dst + runStart * 16, (row - runStart) * 32);
        }
        else
        {
            fader->blend(dst + runStart * 16, src + runStart * 16, colour, (row - runStart) * 16, level);
        }
    }
    if (fader->extraSrc != NULL && fader->extraDst != NULL)
    {
        if (fill)
        {
            CpuFill16(colour, fader->extraDst, 0x140);
        }
        else
        {
            fader->blend(fader->extraDst, fader->extraSrc, colour, 0xA0, level);
        }
    }
}

/* Goes on with a fade that was held, with fade set in the other direction. */
void palette_fade_resume(struct PaletteFader *fader, u32 fade)
{
    fader->fadeFrames = fader->savedFrames;
    fader->savedFrames = 0;
    if (fade != 0)
    {
        if (fader->fadeFlags & PALETTE_FADE_OUT)
        {
            fader->fadeStep = -1;
            fader->fadeFlags = 0;
        }
        else
        {
            fader->fadeStep = 1;
            fader->fadeFlags = PALETTE_FADE_OUT;
        }
    }
}

/* Holds the fade. */
void palette_fade_hold(struct PaletteFader *fader)
{
    fader->savedFrames = fader->fadeFrames;
    fader->fadeFrames = 0;
}

/* What the fade does: 0 nothing, 1 it fades in, 2 it fades out, 4 it is held */
u32 palette_fade_state(struct PaletteFader *fader)
{
    if (fader->savedFrames != 0)
        return 4;
    if (fader->fadeFrames == 0)
        return 0;
    if (fader->fadeFlags & PALETTE_FADE_OUT)
        return 2;
    return 1;
}

void palette_anim_resume(struct PaletteFader *fader, u8 index)
{
    if (fader->slots[index].kind.bits.state == 2)
        fader->slots[index].kind.bits.state = 1;
}

void palette_anim_pause(struct PaletteFader *fader, u8 index)
{
    if (fader->slots[index].kind.bits.state == 1)
        fader->slots[index].kind.bits.state = 2;
}

void palette_fader_destroy(struct PaletteFader *fader, u32 taskKind)
{
    fader_free(fader, taskKind);
}
