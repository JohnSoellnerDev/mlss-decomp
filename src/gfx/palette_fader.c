/* Fades of whole palettes, and moving palettes of the ROM in their slots (struct PaletteFader). */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite_alloc.h"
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
    u16 kind;  /* bits 0-3 palette row, 4-6 mode, 7 OBJ palette */
    u16 range; /* bits 0-3 last colour, 4-7 first colour */
    u16 frames;
    u16 extra; /* bits 0-3 and 4-7: the two extra colours */
    u16 extraFrames;
    u16 id;
    u16 altColours[2][16];
    u16 altColours2[2][16];
};

/* PaletteSlot.timer and extraTimer: that half of a slot that runs once is over; the slot is freed when both
 * are. In extraTimer of the cycle modes: not started yet. */
#define SLOT_TIMER_OFF 0xFFFF

extern const struct PaletteAnim *const gPaletteAnims0[];
extern const struct PaletteAnim *const gPaletteAnims1[];
extern const struct PaletteAnim *const gPaletteAnims2[];
extern const struct PaletteAnim *const gPaletteAnims3[];
extern const struct PaletteAnim *const gPaletteAnims6[];
extern const struct PaletteAnim *const gPaletteAnims7[];
extern const struct PaletteAnim *const gPaletteAnims8[];
extern const struct PaletteAnim *const gPaletteAnims9[];
extern const struct PaletteAnim *const gPaletteAnimsA[];

#define CLEAR_FADE(fader)           \
    {                               \
        (fader)->fadeFlags = 0;     \
        (fader)->fadeColour = 0;    \
        (fader)->fadeFrames = 0;    \
        (fader)->fadeSixteenth = 0; \
        (fader)->fadeStep = 0;      \
    }

/* Sets up a palette fader: it fades all palettes and keeps `entryCount` palettes that animate. The blend
 * routines are copied to RAM. */
struct PaletteFader *palette_fader_init(struct PaletteFader *fader, u8 prio, const u8 *tag, u8 entryCount)
{
    u32 entryWords;
    u16 zero;
    u16 *src = &zero;

    task_insert(&fader->task, prio, tag);
    fader->task.vtable = gPaletteFaderClass;
    fader->palettes = NEW(heap_new_array(PLTT_SIZE, 0, gHeapTagFaderPalettes, 0));
    fader->routines = NEW(heap_new_array(PALETTE_ROUTINES_SIZE, 0, gHeapTagFaderRoutines, 0));
    CpuCopy32(palette_routines, fader->routines, PALETTE_ROUTINES_SIZE);

    fader->blendRows = fader->routines;
    fader->blend = fader->routines + 0x88;   /* palette_blend_to_color */
    fader->rotate = fader->routines + 0x13C; /* palette_rotate */

    fader->slotCount = entryCount;
    fader->takenRows = 0;
    entryWords = entryCount * (sizeof(struct PaletteSlot) / 4);
    fader->slots = NEW(heap_new_array(entryWords << 2, 0, gHeapTagFaderSlots, 0));
    zero = 0;
    cpu_set(src, fader->slots, CPU_SET_SRC_FIXED | (entryWords * 4 / 2 & 0x1FFFFF));

    CLEAR_FADE(fader)
    fader->fadeLevel = 0;
    fader->fadeBgMask = 0;
    fader->fadeObjMask = 0;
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

/* Starts palette animation `anim` in slot useSlot or, with NO_PALETTE_SLOT, in the first one that is free.
 * attr: the palette it changes, + 16 for the sprites; OWN_PALETTE: its own. Returns the slot. */
u8 palette_anim_start(struct PaletteFader *fader, u8 useSlot, u16 anim, u8 attr, u16 unused4, u16 unused5)
{
    struct PaletteSlot *walk = fader->slots;
    struct PaletteAnimTables tables = *((const struct PaletteAnimTables *)gPaletteAnimTables);
    u8 slot;
    s32 i;
    u32 tbl;
    u32 idx;
    const struct PaletteAnim *const *anims;

    if (useSlot == NO_PALETTE_SLOT)
    {
        for (i = 0; i < fader->slotCount; i++, walk++)
        {
            if (walk->kind.state == FADER_SLOT_FREE)
            {
                slot = i;
                break;
            }
        }

        if (i == fader->slotCount)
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

    anims = tables.table[tbl];
    fader->slots[slot].kind.state = FADER_SLOT_RUNNING;
    fader->slots[slot].kind.mode = (anims[idx]->kind & 0x70) >> 4;

    if (attr == OWN_PALETTE)
    {
        fader->slots[slot].kind.isObj = (anims[idx]->kind & 0x80) >> 7;
        fader->slots[slot].rows.row = anims[idx]->kind & 0xF;
    }
    else
    {
        fader->slots[slot].kind.isObj = (attr & 0x10) >> 4;
        fader->slots[slot].rows.row = attr & 0xF;
    }

    fader->slots[slot].rows.first = (anims[idx]->range & 0xF0) >> 4;
    fader->slots[slot].altRow.last = anims[idx]->range & 0xF;
    fader->slots[slot].frames = anims[idx]->frames;
    fader->slots[slot].extra.a = (anims[idx]->extra & 0xF0) >> 4;
    fader->slots[slot].extra.b = anims[idx]->extra & 0xF;

    if (anims[idx]->extra != 0)
        fader->slots[slot].extraFrames = anims[idx]->extraFrames;

    fader->slots[slot].timer = 0;
    fader->slots[slot].extraTimer = 0;
    fader->slots[slot].direction = 1;
    fader->slots[slot].phase.step = 0;
    fader->slots[slot].phase.extraStep = 0;

    {
        struct PaletteSlot *e = (struct PaletteSlot *)(slot * sizeof(struct PaletteSlot) + (u32)fader->slots);

        e->colours = NEW(heap_new_array(PALETTE_SIZE, 0, gHeapTagPaletteAnim, 0));
    }

    fader->colourIndex = (fader->slots[slot].kind.isObj << 8) + (fader->slots[slot].rows.row << 4);
    CpuCopy32(BG_PALETTE(0) + fader->colourIndex, fader->palettes + fader->colourIndex, PALETTE_SIZE);
    CpuCopy32(BG_PALETTE(0) + fader->colourIndex, fader->slots[slot].colours, PALETTE_SIZE);
    if (fader->slots[slot].kind.mode & PAL_SLOT_HAS_ALTERNATES)
    {
        {
            fader->slots[slot].altColours = NEW(heap_new_array(PALETTE_SIZE, 0, gHeapTagPaletteAnimAlt, 0));
        }

        if (fader->slots[slot].altRow.last == fader->slots[slot].rows.row || fader->slots[slot].kind.isObj)
        {
            if (gSys.gbPlayer == 0)
            {
                CpuCopy32(anims[idx]->altColours[0], fader->slots[slot].altColours, PALETTE_SIZE);
            }
            else
            {
                CpuCopy32(anims[idx]->altColours[1], fader->slots[slot].altColours, PALETTE_SIZE);
            }

            if (fader->slots[slot].rows.first == fader->slots[slot].altRow.last)
            {
                {
                    fader->slots[slot].altColours2 =
                        NEW(heap_new_array(PALETTE_SIZE, 0, gHeapTagPaletteAnimAlt2, 0));
                }

                if (gSys.gbPlayer == 0)
                {
                    CpuCopy32(anims[idx]->altColours2[0], fader->slots[slot].altColours2, PALETTE_SIZE);
                }
                else
                {
                    CpuCopy32(anims[idx]->altColours2[1], fader->slots[slot].altColours2, PALETTE_SIZE);
                }
            }
            else
            {
                fader->slots[slot].altColours2 = NULL;
            }
        }
        else
        {
            fader->colourIndex = (fader->slots[slot].kind.isObj << 8) + (fader->slots[slot].altRow.last << 4);
            CpuCopy32(BG_PALETTE(0) + fader->colourIndex, fader->slots[slot].altColours, PALETTE_SIZE);
            if (fader->slots[slot].rows.first != 0xF &&
                fader->slots[slot].rows.first != fader->slots[slot].rows.row)
            {
                {
                    fader->slots[slot].altColours2 =
                        NEW(heap_new_array(PALETTE_SIZE, 0, gHeapTagPaletteAnimAlt2, 0));
                }

                fader->colourIndex =
                    (fader->slots[slot].kind.isObj << 8) + (fader->slots[slot].rows.first << 4);
                CpuCopy32(BG_PALETTE(0) + fader->colourIndex, fader->slots[slot].altColours2, PALETTE_SIZE);
            }
            else
            {
                fader->slots[slot].altColours2 = NULL;
            }
        }
    }

    fader->takenRows |= (1 << fader->slots[slot].rows.row) << (fader->slots[slot].kind.isObj << 4);
    if (fader->slots[slot].kind.mode == PAL_SLOT_CYCLE && fader->slots[slot].extraFrames != 0)
        fader->slots[slot].extraTimer = SLOT_TIMER_OFF;
    return slot;
}

/* Stops the animated palette of a slot and frees its row, with restorePalette after putting its colours back.
 * Returns false if the slot was free. */
bool palette_anim_stop(struct PaletteFader *fader, u8 slotIndex, u8 restorePalette)
{
    if (fader->slots[slotIndex].frames == 0)
        return false;

    fader->takenRows ^= (1 << fader->slots[slotIndex].rows.row) << (fader->slots[slotIndex].kind.isObj << 4);

    /* first colour of the palette row: BG rows 0-15, OBJ rows 16-31 */
    fader->colourIndex = (fader->slots[slotIndex].kind.isObj << 8) + (fader->slots[slotIndex].rows.row << 4);

    if (restorePalette != 0)
    {
        CpuCopy32(fader->slots[slotIndex].colours, BG_PALETTE(0) + fader->colourIndex, PALETTE_SIZE);
        if (fader->slots[slotIndex].kind.isObj)
            gSys.objPalDirty |= 1 << fader->slots[slotIndex].rows.row;
        else
            gSys.bgPalDirty |= 1 << fader->slots[slotIndex].rows.row;
    }

    if (fader->slots[slotIndex].kind.mode & PAL_SLOT_HAS_ALTERNATES)
    {
        if (fader->slots[slotIndex].altColours2 != NULL)
            heap_delete_array(fader->slots[slotIndex].altColours2);
        if (fader->slots[slotIndex].altColours != NULL)
            heap_delete_array(fader->slots[slotIndex].altColours);
    }

    if (fader->slots[slotIndex].colours != NULL)
        heap_delete_array(fader->slots[slotIndex].colours);

    fader->slots[slotIndex].kind.state = FADER_SLOT_FREE;
    fader->slots[slotIndex].kind.isObj = 0;
    fader->slots[slotIndex].kind.mode = 0;
    fader->slots[slotIndex].rows.row = 0;
    fader->slots[slotIndex].rows.first = 0;
    fader->slots[slotIndex].altRow.last = 0;

    fader->slots[slotIndex].frames = 0;
    fader->slots[slotIndex].extra.a = 0;
    fader->slots[slotIndex].extra.b = 0;
    fader->slots[slotIndex].extraFrames = 0;

    fader->slots[slotIndex].timer = 0;
    fader->slots[slotIndex].extraTimer = 0;
    fader->slots[slotIndex].direction = 0;
    fader->slots[slotIndex].phase.step = 0;
    fader->slots[slotIndex].phase.extraStep = 0;

    return true;
}

/* Starts fading the given rows of the BG and the OBJ palettes to a colour (PALETTE_FADE_OUT) or from it, over
 * `frames` frames, and 160 more colours from extraSrc to extraDst. Does nothing while a fade runs. */
void palette_fade_start(struct PaletteFader *fader, u8 mode, u16 colour, u16 frames, u16 bgMask, u16 objMask,
                        u16 *extraSrc, u16 *extraDst)
{
    if (fader->fadeFrames != 0)
        return;

    fader->fadeFlags = mode;
    if (objMask == 0)
        fader->fadeFlags = mode | PALETTE_FADE_NO_OBJ;
    if (bgMask == 0)
        fader->fadeFlags |= PALETTE_FADE_NO_BG;

    fader->savedFrames = 0;
    fader->fadeColour = colour;
    fader->fadeFrames = frames;
    fader->fadeSixteenth = frames / 16;

    if ((fader->fadeFlags & PALETTE_FADE_OUT) != 0)
    {
        fader->fadeStep = 1;
        fader->fadeLevel = 0;
    }
    else
    {
        fader->fadeStep = -1;
        fader->fadeLevel = frames;
    }

    fader->fadeBgMask = bgMask;
    fader->fadeObjMask = objMask;
    fader->extraSrc = extraSrc;
    fader->extraDst = extraDst;
    CpuCopy32(BG_PALETTE(0), fader->palettes, PLTT_SIZE);
    if ((fader->fadeFlags & PALETTE_FADE_OUT) != 0)
        return;

    /* fading back in: fill the rows with the fade colour now, and mark them for upload */
    palette_fader_blend_rows(fader, NULL, BG_PALETTE(0), 0, fader->fadeBgMask, colour, 1);
    palette_fader_blend_rows(fader, NULL, OBJ_PALETTE(0), 0, fader->fadeObjMask, colour, 1);
    gSys.bgPalDirty |= fader->fadeBgMask;
    gSys.objPalDirty |= fader->fadeObjMask;
}

/* The number of the animated palette that a graphic (bank + 1 in bits 12-15, id) has, or NO_PALETTE_ANIM */
u16 palette_anim_find(struct PaletteFader *unused, u16 spriteId)
{
    const struct PaletteAnim *const *entries;
    u16 bank = SPRITE_ID_BANK(spriteId);
    s32 count;
    u32 table;
    s32 i;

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

    for (i = 0; i < count; i++)
    {
        if (entries[i]->id == spriteId)
            return (table << 12) | i;
    }

    return NO_PALETTE_ANIM;
}

/* Frees the palettes of the slots and the buffers of the table, and removes the task (flags: see
 * task_remove). */
static inline void fader_free(struct PaletteFader *fader, u32 flags)
{
    struct PaletteSlot *entry;
    s32 i;

    fader->task.vtable = gPaletteFaderClass;
    entry = fader->slots;
    for (i = 0; i < fader->slotCount; i++, entry++)
    {
        if (entry->kind.state != FADER_SLOT_FREE)
        {
            if (entry->kind.mode & PAL_SLOT_HAS_ALTERNATES)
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
    task_remove(&fader->task, flags);
}

/* The palette of the slot being worked on: the fader's copy of it, and the one that goes to the screen */
#define SLOT_PALETTE(fader)  ((fader)->palettes + (fader)->colourIndex)
#define SHOWN_PALETTE(fader) (BG_PALETTE(0) + (fader)->colourIndex)

#define MARK_SLOT_DIRTY(slot)                      \
    if ((slot)->kind.isObj)                        \
        gSys.objPalDirty |= 1 << (slot)->rows.row; \
    else                                           \
        gSys.bgPalDirty |= 1 << (slot)->rows.row;

/* A blend goes through the levels 0-32 in the given time. */
#define BLEND_LEVEL(timer, frames)         DIV((timer) << 5, frames)
#define BLEND_LEVEL_CHANGES(timer, frames) (MOD((timer) << 5, frames) == 0)

/* One frame: moves the palettes in the slots on by their modes (enum PaletteSlotMode), then the fade. */
void palette_fader_step(struct PaletteFader *fader)
{
    struct PaletteSlot *slot;
    s32 i;
    bool release;
    u16 colors[2];

    release = false;
    slot = fader->slots;
    if (fader->fadeFrames == 0 && fader->takenRows == 0)
        return;

    for (i = 0; i < fader->slotCount; i++, slot++)
    {
        if (slot->direction == 0)
            continue;
        if (slot->kind.state != FADER_SLOT_RUNNING)
            continue;

        fader->colourIndex = (slot->kind.isObj << 8) + (slot->rows.row << 4);

        switch (slot->kind.mode)
        {
        case PAL_SLOT_CYCLE:
        {
            s32 rem;

            if (slot->extraTimer == SLOT_TIMER_OFF)
            {
                slot->extraTimer = slot->rows.first + 1;
                break;
            }

            if (slot->extraFrames != 0 &&
                (slot->extraTimer == slot->extra.a || slot->extraTimer == slot->extra.b - 1))
            {
                colors[0] = slot->extraFrames;
            }
            else
            {
                colors[0] = slot->frames;
            }

            rem = MOD(slot->timer, colors[0]);
            if (rem != 0)
                break;

            fader->rotate(SLOT_PALETTE(fader), slot->colours, slot->rows.first, slot->altRow.last, 16,
                          slot->extraTimer);
            slot->extraTimer++;
            if (slot->altRow.last < slot->extraTimer)
                slot->extraTimer = slot->rows.first;

            slot->timer = rem;
            CpuCopy32(SLOT_PALETTE(fader), SHOWN_PALETTE(fader), PALETTE_SIZE);
            MARK_SLOT_DIRTY(slot)
            break;
        }

        case PAL_SLOT_CYCLE_BOTH_WAYS:
            if (slot->extraTimer == SLOT_TIMER_OFF)
            {
                slot->extraTimer = slot->rows.first + 1;
                break;
            }

            if (slot->extraFrames != 0 &&
                (slot->extraTimer == slot->extra.a || slot->extraTimer == slot->extra.b - 1))
            {
                colors[0] = slot->extraFrames;
            }
            else
            {
                colors[0] = slot->frames;
            }

            if (MOD(slot->timer, colors[0]) != 0)
                break;

            fader->rotate(SLOT_PALETTE(fader), slot->colours, slot->rows.first, slot->altRow.last, 16,
                          slot->extraTimer);

            if (slot->direction == -1 && slot->extraTimer == 0)
                slot->direction = 1;
            else if (slot->direction == 1 && slot->extraTimer == slot->altRow.last - slot->rows.first)
                slot->direction = -1;

            slot->extraTimer += slot->direction;
            slot->timer = 0;
            CpuCopy32(SLOT_PALETTE(fader), SHOWN_PALETTE(fader), PALETTE_SIZE);
            MARK_SLOT_DIRTY(slot)
            break;

        case PAL_SLOT_SWAP:
        case PAL_SLOT_SWAP_ONCE:
            if (MOD(slot->timer, slot->frames) == 0)
            {
                if (slot->extraFrames != 0)
                {
                    if (slot->extra.a != 0)
                        colors[0] = SLOT_PALETTE(fader)[slot->extra.a];
                    if (slot->extra.b != 0)
                        colors[1] = SLOT_PALETTE(fader)[slot->extra.b];
                }

                switch (DIV(slot->timer, slot->frames))
                {
                case 1:
                    CpuCopy32(slot->altColours, SLOT_PALETTE(fader), PALETTE_SIZE);
                    break;

                case 2:
                    if (slot->altColours2 == NULL)
                        CpuCopy32(slot->colours, SLOT_PALETTE(fader), PALETTE_SIZE);
                    else
                        CpuCopy32(slot->altColours2, SLOT_PALETTE(fader), PALETTE_SIZE);
                    break;

                case 0:
                case 3:
                    CpuCopy32(slot->colours, SLOT_PALETTE(fader), PALETTE_SIZE);
                    slot->timer = 0;
                    break;
                }

                if (slot->extraFrames != 0)
                {
                    if (slot->extra.a != 0)
                        SLOT_PALETTE(fader)[slot->extra.a] = colors[0];
                    if (slot->extra.b != 0)
                        SLOT_PALETTE(fader)[slot->extra.b] = colors[1];
                }

                CpuCopy32(SLOT_PALETTE(fader), SHOWN_PALETTE(fader), PALETTE_SIZE);
                MARK_SLOT_DIRTY(slot)
                if (DIV(slot->timer, slot->frames) == 1)
                {
                    if (slot->kind.mode == PAL_SLOT_SWAP_ONCE && slot->altColours2 == NULL)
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
                    if (slot->altColours2 == NULL)
                    {
                        slot->timer = 0;
                    }
                    else if (slot->kind.mode == PAL_SLOT_SWAP_ONCE)
                    {
                        if (slot->extraFrames != 0 && slot->extraTimer != SLOT_TIMER_OFF)
                            slot->timer |= SLOT_TIMER_OFF;
                        else
                            release = true;
                    }
                }
            }

            if (slot->extraFrames == 0)
                break;
            if (MOD(slot->extraTimer, slot->extraFrames) != 0)
                break;

            switch (DIV(slot->extraTimer, slot->extraFrames))
            {
            case 1:
                if (slot->extra.a != 0)
                    SLOT_PALETTE(fader)[slot->extra.a] = slot->altColours[slot->extra.a];
                if (slot->extra.b != 0)
                    SLOT_PALETTE(fader)[slot->extra.b] = slot->altColours[slot->extra.b];
                break;

            case 2:
                if (slot->altColours2 == NULL)
                {
                    if (slot->extra.a != 0)
                        SLOT_PALETTE(fader)[slot->extra.a] = slot->colours[slot->extra.a];
                    if (slot->extra.b != 0)
                        SLOT_PALETTE(fader)[slot->extra.b] = slot->colours[slot->extra.b];
                }
                else
                {
                    if (slot->extra.a != 0)
                        SLOT_PALETTE(fader)[slot->extra.a] = slot->altColours2[slot->extra.a];
                    if (slot->extra.b != 0)
                        SLOT_PALETTE(fader)[slot->extra.b] = slot->altColours2[slot->extra.b];
                }
                break;

            case 0:
            case 3:
                if (slot->extra.a != 0)
                    SLOT_PALETTE(fader)[slot->extra.a] = slot->colours[slot->extra.a];
                if (slot->extra.a != 0) /* sic, not b */
                    SLOT_PALETTE(fader)[slot->extra.b] = slot->colours[slot->extra.b];
                slot->extraTimer = 0;
                break;
            }

            if (slot->extra.a != 0)
                SHOWN_PALETTE(fader)[slot->extra.a] = SLOT_PALETTE(fader)[slot->extra.a];
            if (slot->extra.b != 0)
                SHOWN_PALETTE(fader)[slot->extra.b] = SLOT_PALETTE(fader)[slot->extra.b];

            MARK_SLOT_DIRTY(slot)
            if (DIV(slot->extraTimer, slot->extraFrames) == 1)
            {
                if (slot->kind.mode == PAL_SLOT_SWAP_ONCE && slot->altColours2 == NULL)
                {
                    if (slot->timer != SLOT_TIMER_OFF)
                        slot->extraTimer = 0xFFF; /* sic */
                    else
                        release = true;
                }
            }
            else if (DIV(slot->extraTimer, slot->extraFrames) == 2)
            {
                if (slot->altColours2 == NULL)
                {
                    slot->extraTimer = 0;
                }
                else if (slot->kind.mode == PAL_SLOT_SWAP_ONCE)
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
            if (BLEND_LEVEL_CHANGES(slot->timer, slot->frames))
            {
                if (slot->extraFrames != 0)
                {
                    if (slot->extra.a != 0)
                        colors[0] = SLOT_PALETTE(fader)[slot->extra.a];
                    if (slot->extra.b != 0)
                        colors[1] = SLOT_PALETTE(fader)[slot->extra.b];
                }

                switch (slot->phase.step)
                {
                case 0:
                    fader->blendRows(SLOT_PALETTE(fader), slot->colours, slot->altColours, 16,
                                     BLEND_LEVEL(slot->timer, slot->frames));
                    break;
                case 1:
                    fader->blendRows(SLOT_PALETTE(fader), slot->altColours, slot->altColours2, 16,
                                     BLEND_LEVEL(slot->timer, slot->frames));
                    break;
                case 2:
                    fader->blendRows(SLOT_PALETTE(fader), slot->altColours2, slot->colours, 16,
                                     BLEND_LEVEL(slot->timer, slot->frames));
                    break;
                case 3:
                    fader->blendRows(SLOT_PALETTE(fader), slot->altColours, slot->colours, 16,
                                     BLEND_LEVEL(slot->timer, slot->frames));
                    break;
                }

                if (slot->extraFrames != 0)
                {
                    if (slot->extra.a != 0)
                        SLOT_PALETTE(fader)[slot->extra.a] = colors[0];
                    if (slot->extra.b != 0)
                        SLOT_PALETTE(fader)[slot->extra.b] = colors[1];
                }

                CpuCopy32(SLOT_PALETTE(fader), SHOWN_PALETTE(fader), PALETTE_SIZE);
                MARK_SLOT_DIRTY(slot)
                if (slot->frames <= slot->timer)
                {
                    slot->timer = 0;

                    if (slot->kind.mode == PAL_SLOT_BLEND_ONCE)
                    {
                        if (slot->altColours2 == NULL || ++slot->phase.step > 1)
                        {
                            if (slot->extraTimer == SLOT_TIMER_OFF || slot->extraFrames == 0)
                                release = true;
                            else
                                slot->timer |= SLOT_TIMER_OFF;
                        }
                    }
                    else if (slot->altColours2 == NULL)
                    {
                        slot->phase.step ^= 3;
                    }
                    else if (++slot->phase.step > 2)
                    {
                        slot->phase.step = 0;
                    }
                }
            }

            if (slot->extraFrames == 0)
                break;

            if (BLEND_LEVEL_CHANGES(slot->extraTimer, slot->extraFrames))
            {
                switch (slot->phase.extraStep)
                {
                case 0:
                    if (slot->extra.a != 0)
                    {
                        fader->blendRows(SLOT_PALETTE(fader) + slot->extra.a, slot->colours + slot->extra.a,
                                         slot->altColours + slot->extra.a, 1,
                                         BLEND_LEVEL(slot->extraTimer, slot->extraFrames));
                    }

                    if (slot->extra.b != 0)
                    {
                        fader->blendRows(SLOT_PALETTE(fader) + slot->extra.b, slot->colours + slot->extra.b,
                                         slot->altColours + slot->extra.b, 1,
                                         BLEND_LEVEL(slot->extraTimer, slot->extraFrames));
                    }
                    break;

                case 1:
                    if (slot->extra.a != 0)
                    {
                        fader->blendRows(SLOT_PALETTE(fader) + slot->extra.a,
                                         slot->altColours + slot->extra.a, slot->altColours2 + slot->extra.a,
                                         1, BLEND_LEVEL(slot->extraTimer, slot->extraFrames));
                    }

                    if (slot->extra.b != 0)
                    {
                        fader->blendRows(SLOT_PALETTE(fader) + slot->extra.b,
                                         slot->altColours + slot->extra.b, slot->altColours2 + slot->extra.b,
                                         1, BLEND_LEVEL(slot->extraTimer, slot->extraFrames));
                    }
                    break;

                case 2:
                    if (slot->extra.a != 0)
                    {
                        fader->blendRows(SLOT_PALETTE(fader) + slot->extra.a,
                                         slot->altColours2 + slot->extra.a, slot->colours + slot->extra.a, 1,
                                         BLEND_LEVEL(slot->extraTimer, slot->extraFrames));
                    }

                    if (slot->extra.b != 0)
                    {
                        fader->blendRows(SLOT_PALETTE(fader) + slot->extra.b,
                                         slot->altColours2 + slot->extra.b, slot->colours + slot->extra.b, 1,
                                         BLEND_LEVEL(slot->extraTimer, slot->extraFrames));
                    }
                    break;

                case 3:
                    if (slot->extra.a != 0)
                    {
                        fader->blendRows(SLOT_PALETTE(fader) + slot->extra.a,
                                         slot->altColours + slot->extra.a, slot->colours + slot->extra.a, 1,
                                         BLEND_LEVEL(slot->extraTimer, slot->extraFrames));
                    }

                    if (slot->extra.b != 0)
                    {
                        fader->blendRows(SLOT_PALETTE(fader) + slot->extra.b,
                                         slot->altColours + slot->extra.b, slot->colours + slot->extra.b, 1,
                                         BLEND_LEVEL(slot->extraTimer, slot->extraFrames));
                    }
                    break;
                }

                if (slot->extra.a != 0)
                    SHOWN_PALETTE(fader)[slot->extra.a] = SLOT_PALETTE(fader)[slot->extra.a];
                if (slot->extra.b != 0)
                    SHOWN_PALETTE(fader)[slot->extra.b] = SLOT_PALETTE(fader)[slot->extra.b];
                MARK_SLOT_DIRTY(slot)
            }

            if (slot->extraFrames <= slot->extraTimer)
            {
                slot->extraTimer = 0;

                if (slot->kind.mode == PAL_SLOT_BLEND_ONCE)
                {
                    /* BUG: this counts `step`, not `extraStep` */
                    if (slot->altColours2 == NULL || ++slot->phase.step > 1)
                    {
                        if (slot->timer == SLOT_TIMER_OFF)
                            release = true;
                        else
                            slot->extraTimer |= SLOT_TIMER_OFF;
                    }
                }
                else if (slot->altColours2 == NULL)
                {
                    slot->phase.extraStep ^= 3;
                }
                else if (++slot->phase.extraStep > 2)
                {
                    slot->phase.extraStep = 0;
                }
            }
            break;
        }

        if (slot->kind.mode != 0 && slot->extraFrames != 0 && slot->extraTimer != SLOT_TIMER_OFF)
            slot->extraTimer++;
        if (slot->timer != SLOT_TIMER_OFF)
            slot->timer++;

        if (release)
        {
            palette_anim_stop(fader, i, 0);
            release = false;
        }
    }

    if (fader->fadeFrames == 0)
        return;

    fader->fadeLevel += fader->fadeStep;
    if (BLEND_LEVEL_CHANGES(fader->fadeLevel, fader->fadeFrames))
    {
        palette_fader_blend_rows(fader, fader->palettes, BG_PALETTE(0),
                                 BLEND_LEVEL(fader->fadeLevel, fader->fadeFrames), fader->fadeBgMask,
                                 fader->fadeColour, 0);
        palette_fader_blend_rows(fader, fader->palettes + 16 * 16, OBJ_PALETTE(0),
                                 BLEND_LEVEL(fader->fadeLevel, fader->fadeFrames), fader->fadeObjMask,
                                 fader->fadeColour, 0);

        gSys.bgPalDirty |= fader->fadeBgMask;
        gSys.objPalDirty |= fader->fadeObjMask;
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
            CLEAR_FADE(fader)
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
            CLEAR_FADE(fader)
        }
    }
}

#define TWO_COLOURS(colour) (((colour) << 16) | (colour))

/* Blends the rows whose bits are set, or fills them with the colour. */
void palette_fader_blend_rows(struct PaletteFader *fader, u16 *src, u16 *dst, u16 level, u16 rows, u16 colour,
                              u8 fill)
{
    u16 runStart;
    bool inRun;
    s32 bitIndex;
    s32 row;

    runStart = 0;
    inRun = false;
    for (row = 0; row < 16; row++)
    {
        if (!((rows >> row) & 1) && runStart != row && inRun == true)
        {
            if (fill)
            {
                MEM_FILL(TWO_COLOURS(colour), dst + runStart * 16, (row - runStart) * 32);
            }
            else
            {
                fader->blend(dst + runStart * 16, src + runStart * 16, colour, (row - runStart) * 16, level);
            }

            inRun = false;
            runStart = row + 1;
            if (row == 15)
                break;
        }

        bitIndex = row;
        if (((rows >> bitIndex) & 1) && inRun == false)
        {
            runStart = row;
            inRun = true;
        }
    }

    if (row == 16 && inRun == true)
    {
        if (fill)
        {
            MEM_FILL(TWO_COLOURS(colour), dst + runStart * 16, (row - runStart) * 32);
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
            CpuFill16(colour, fader->extraDst, 10 * PALETTE_SIZE);
        }
        else
        {
            fader->blend(fader->extraDst, fader->extraSrc, colour, 160, level);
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
PaletteFadeState palette_fade_state(struct PaletteFader *fader)
{
    if (fader->savedFrames != 0)
        return PALETTE_FADE_HELD;
    if (fader->fadeFrames == 0)
        return PALETTE_FADE_NONE;
    if (fader->fadeFlags & PALETTE_FADE_OUT)
        return PALETTE_FADES_OUT;
    return PALETTE_FADES_IN;
}

void palette_anim_resume(struct PaletteFader *fader, u8 index)
{
    if (fader->slots[index].kind.state == FADER_SLOT_PAUSED)
        fader->slots[index].kind.state = FADER_SLOT_RUNNING;
}

void palette_anim_pause(struct PaletteFader *fader, u8 index)
{
    if (fader->slots[index].kind.state == FADER_SLOT_RUNNING)
        fader->slots[index].kind.state = FADER_SLOT_PAUSED;
}

void palette_fader_destroy(struct PaletteFader *fader, u32 flags)
{
    fader_free(fader, flags);
}
