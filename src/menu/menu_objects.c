/* agbcc: -fno-builtin */
/* Menu object tasks: per-frame menu step, palette fades, sprite slots and the palette test
 * screen. */

#include "global.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "menu/party_stats.h"
#include "system/save_game.h"
#include "system/agb_main.h"
#include "menu/menu_objects.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/sprite_nodes.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/sprite.h"
#include "struct/task.h"

extern const u8 gDebugMenuClass[];
extern const u8 gDebugMenuViewClass[];
extern const u8 gHeapTagDebugMenuView[];
extern const u8 gHeapTagDebugMenuFader[];
extern const u8 gPaletteFaderClass[];
extern const u8 gHeapTagFaderPalettes[];
extern const u8 gHeapTagFaderRoutines[];
extern const u8 gHeapTagFaderSlots[];
extern const u8 gHeapTagPaletteTest[];
extern const u8 gHeapTagDebugFileSelect[];

/* A moving palette in the ROM: what palette_anim_start fills a slot of a PaletteFader with. The colours come twice,
 * the second time for the Game Boy Player. */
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

/* The debug menu: a cursor over three entries (debug_menu_step). */
struct DebugMenu
{
    struct Task task;
    u8 cursor; /* enum DebugMenuEntry */
    u8 state;  /* enum DebugMenuState */
    struct Task *view; /* a task without a job of its own */
    struct PaletteFader *fader;
};

enum DebugMenuEntry
{
    DEBUG_MENU_START, /* fade out, then menu_open */
    DEBUG_MENU_PALETTES, /* the palette test screen */
    DEBUG_MENU_SAVE, /* the save screen */
    DEBUG_MENU_ENTRIES
};

enum DebugMenuState
{
    DEBUG_MENU_CHOOSE,
    DEBUG_MENU_FADE_OUT, /* DEBUG_MENU_START was chosen */
    DEBUG_MENU_LEAVE
};

/* What B switches on and off in the palette test screen (palette_test_view_init) */
struct PaletteTestView
{
    struct Task task;
    u8 drawn;
};

/* A test screen for palette animations (palette_test_init, palette_test_step). */
struct PaletteTest
{
    struct Task task;
    struct Sprite *sprite;
    u16 loaded; /* 1 while the palette `shown` is loaded into slot 0 of the fader */
    u16 unk22;
    u16 unk24;
    u8 filler26[0x46 - 0x26];
    u8 cursor; /* palette 0-7 to load */
    u8 shown; /* the palette that was loaded */
    u8 filler48[0x4C - 0x48];
    struct PaletteTestView *toggle;
    struct PaletteFader *fader;
};

static inline void debug_menu_close(struct DebugMenu *menu)
{
    if (menu != 0)
    {
        menu->task.vtable = gDebugMenuClass;
        if (menu->view != 0)
        {
            task_remove(menu->view, 3);
        }
        if (menu->fader != 0)
        {
            palette_fader_destroy(menu->fader, 3);
        }
        task_remove(&menu->task, 3);
    }
}

/*
 * Per-frame update of a three-entry menu. state: 0 = choosing, 1 = waiting for the fade-out
 * started by entry 0, 2 = closing and opening the menu object. In state 0, A picks the entry under
 * cursor (0: fade out first, 1: open the small screen, 2: open the large screen), SELECT closes the
 * menu, and up/down move the cursor with wrap-around. palette_fade_start starts a palette fade (mode 4 =
 * fade out) on the fader in child24; palette_fade_state returns 0 once it has finished.
 */
void debug_menu_step(struct DebugMenu *menu)
{
    u16 pressed;
    s8 choice;
    s32 moved;
    void *screen;
    s32 select;

    switch (menu->state)
    {
    case 0:
        pressed = gSys.keys[0].pressed;
        if ((pressed & A_BUTTON) != 0)
        {
            choice = menu->cursor;
            switch (choice)
            {
            case 0:
                menu->state = 1;
                palette_fade_start(menu->fader, PALETTE_FADE_OUT, 0, 0x10, 0x7FFF, 0xFFFF, NULL, NULL);
                break;
            case 1:
                debug_menu_close(menu);
                screen = heap_new(0x54, 0, gHeapTagPaletteTest, 0);
                palette_test_init(screen, 8, gHeapTagPaletteTest);
                break;
            case 2:
                debug_menu_close(menu);
                screen = heap_new(0x164, 0, gHeapTagDebugFileSelect, 0);
                file_select_create(screen, 8, gHeapTagDebugFileSelect, 0xFFFF);
                break;
            }
            break;
        }
        select = SELECT_BUTTON;
        select &= pressed;
        if (select != 0)
        {
            debug_menu_close(menu);
            break;
        }
        if ((gSys.keys[0].fired & DPAD_UP) != 0)
        {
            moved = menu->cursor - 1;
            menu->cursor = moved;
            if ((moved << 24) < 0)
            {
                menu->cursor = DEBUG_MENU_ENTRIES - 1;
            }
        }
        if ((gSys.keys[0].fired & DPAD_DOWN) != 0)
        {
            moved = menu->cursor + 1;
            menu->cursor = moved;
            if ((s8)moved > DEBUG_MENU_ENTRIES - 1)
            {
                menu->cursor = 0;
            }
        }
        break;
    case 1:
        if ((u8)palette_fade_state(menu->fader) == 0)
        {
            menu->state = 2;
        }
        break;
    case 2:
        debug_menu_close(menu);
        menu_open(-1, 0);
        break;
    }
}

/* Empty menu object method: a placeholder that does nothing. */
void debug_menu_view_draw(void)
{
}

/* Releases a menu object: points its vtable at gDebugMenuClass, frees the child task at +0x20 and the
 * child at +0x24 if they exist, then removes the object's own task with the given kind. */
void debug_menu_destroy(struct DebugMenu *menu, u32 kind)
{
    menu->task.vtable = gDebugMenuClass;
    if (menu->view != NULL)
    {
        task_remove(menu->view, 3);
    }
    if (menu->fader != NULL)
    {
        palette_fader_destroy(menu->fader, 3);
    }
    task_remove(&menu->task, kind);
}

/* Sets up a menu object as task `kind` with the menu vtable and cursor at 0, then creates its
   sprite child (task kind 8, vtable gDebugMenuViewClass, parent = obj) and its fade child (palette_fader_init). */
struct DebugMenu *debug_menu_init(struct DebugMenu *menu, u8 kind, const u8 *tag)
{
    struct Task *view;

    task_insert(&menu->task, kind, tag);
    menu->task.vtable = gDebugMenuClass;
    menu->cursor = 0;
    menu->state = 0;
    view = heap_new(sizeof(struct Task), 0, gHeapTagDebugMenuView, 0);
    task_insert(view, 8, gHeapTagDebugMenuView);
    view->vtable = gDebugMenuViewClass;
    menu->view = view;
    menu->fader = palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagDebugMenuFader, 0), 8,
                                     gHeapTagDebugMenuFader, 1);
    menu->view->parent = &menu->task;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;
    return menu;
}

/* Inserts obj as task `kind` with the sprite class vtable (gDebugMenuViewClass) and returns it. Unlike
 * debug_menu_init, it creates no sprite or fade children. */
struct Task *debug_menu_view_init(struct Task *obj, u8 kind, const u8 *tag)
{
    task_insert(obj, kind, tag);
    obj->vtable = gDebugMenuViewClass;
    return obj;
}

/* Sets up a palette manager task: inserts it as task `kind`, allocates the palette backup (palettes) and a
   RAM copy of the routines at palette_blend_code (routines, entry points in blendRows, blend and blendSlot), and
   `entryCount` zeroed struct PaletteSlot slots; no fade is running afterwards. */
struct PaletteFader *palette_fader_init(struct PaletteFader *fader, u8 kind, const u8 *tag, u8 entryCount)
{
    u32 entryWords;
    u16 zero;
    u16 *src = &zero;

    task_insert(&fader->task, kind, tag);
    fader->task.vtable = gPaletteFaderClass;
    fader->palettes = heap_new_array(0x400, 0, gHeapTagFaderPalettes, 0);
    fader->routines = heap_new_array(0x258, 0, gHeapTagFaderRoutines, 0);
    CpuCopy32(palette_blend_code, fader->routines, 0x258); /* 0x96 words */
    fader->blendRows = fader->routines;
    fader->blend = fader->routines + 0x88;
    fader->blendSlot = fader->routines + 0x13C;
    fader->slotCount = entryCount;
    fader->takenRows = 0;
    entryWords = entryCount * 7; /* sizeof(struct PaletteSlot) / 4 per entry */
    fader->slots = heap_new_array(entryWords << 2, 0, gHeapTagFaderSlots, 0);
    zero = 0;
    cpu_set(src, fader->slots, CPU_SET_SRC_FIXED | (entryWords * 4 / 2 & 0x1FFFFF));
    fader->fadeFlags = 0;
    fader->fadeColour = 0;
    fader->fadeFrames = 0;
    fader->unk46 = 0;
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
        {
            return 0xFF;
        }
    }
    else
    {
        slot = mode;
    }
    tbl = key >> 12;
    idx = key & 0xFFF;
    if (tbl > 10)
    {
        return 0xFF;
    }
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
    {
        fader->slots[slot].extraFrames = anims[idx]->extraFrames;
    }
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
    {
        fader->slots[slot].extraTimer = 0xFFFF;
    }
    return slot;
}

/* Frees sprite slot `slotIndex` of `obj` (the counterpart of palette_anim_start): releases its palette
 * row in takenRows, optionally copies the row's saved colours back into the palette buffer and
 * marks the row dirty (gSys.objPalDirty, bgPalDirty), frees its palette copies and clears
 * the slot. Returns 0 if the slot was already empty, 1 otherwise. */
u32 palette_anim_stop(struct PaletteFader *fader, u8 slotIndex, u8 restorePalette)
{
    if (fader->slots[slotIndex].frames == 0)
    {
        return 0;
    }
    fader->takenRows ^= (1 << fader->slots[slotIndex].rows.bits.row)
                        << (fader->slots[slotIndex].kind.bits.isObj << 4);
    /* first colour of the palette row: BG rows 0-15, OBJ rows 16-31 */
    fader->colourIndex =
        (fader->slots[slotIndex].kind.bits.isObj << 8) + (fader->slots[slotIndex].rows.bits.row << 4);
    if (restorePalette != 0)
    {
        CpuCopy32(fader->slots[slotIndex].colours, BG_PALETTE(0) + fader->colourIndex, 0x20);
        if (fader->slots[slotIndex].kind.bits.isObj)
        {
            gSys.objPalDirty |= 1 << fader->slots[slotIndex].rows.bits.row;
        }
        else
        {
            gSys.bgPalDirty |= 1 << fader->slots[slotIndex].rows.bits.row;
        }
    }
    if (fader->slots[slotIndex].kind.bits.mode & 6)
    {
        if (fader->slots[slotIndex].altColours2 != NULL)
        {
            heap_delete_array(fader->slots[slotIndex].altColours2);
        }
        if (fader->slots[slotIndex].altColours != NULL)
        {
            heap_delete_array(fader->slots[slotIndex].altColours);
        }
    }
    if (fader->slots[slotIndex].colours != NULL)
    {
        heap_delete_array(fader->slots[slotIndex].colours);
    }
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

/* Starts a palette fade on `obj` unless one is running: the BG rows in bgRows and the OBJ rows in
 * objRows (plus 0xA0 colours from extraSrc to extraDst, when both are set) blend towards `colour`
 * over `frames` frames (flags & PALETTE_FADE_OUT), or start as `colour` and blend back. Both
 * palette shadows are saved in palettes first. */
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
    fader->unk46 = framesHi >> 20;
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

/* Looks up a graphic key (bits 12-15: bank + 1, bits 0-11: id) in the lookup table of its bank and
   returns its code, (table number << 12) | index in that table, or 0xFFFF when no entry of the
   table has that id. The first argument (gWorld->fader at the call) is not used. */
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
        {
            return (table << 12) | i;
        }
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
            fader->blendSlot(fader->palettes + fader->colourIndex, e->colours, e->rows.bits.first,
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
            fader->blendSlot(fader->palettes + fader->colourIndex, e->colours, e->rows.bits.first,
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
            fader->unk46 = 0;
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
            fader->unk46 = 0;
            fader->fadeStep = 0;
        }
    }
}

extern u8 gPaletteTestClass[];
extern u8 gPaletteTestViewClass[];
extern const u8 gHeapTagPaletteTestView[];
extern const u8 gTaskTagPaletteTestView[];
extern const u8 gHeapTagPaletteTestFader[];
extern const u8 gPaletteTestTiles[];
extern const u8 gPaletteTestMap[];
extern const u8 gPaletteTestPalette[];

/* Draws the palette fade: each run of consecutive palettes whose bit is set in rows (16 in all) is blended from
 * src to dst towards colour by level, or filled with colour when fill is set. Then the extra 0xA0 colours, if
 * both pointers are set. */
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
        if (((!((rows >> row) & 1)) && (runStart != row)) && (inRun == TRUE))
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
            {
                break;
            }
        }
        bitIndex = row;
        if (((rows >> bitIndex) & 1) && (inRun == FALSE))
        {
            runStart = row;
            inRun = TRUE;
        }
    }

    if ((row == 16) && (inRun == TRUE))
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
    if ((fader->extraSrc != NULL) && (fader->extraDst != NULL))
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

/* Moves savedFrames to fadeFrames and clears it. When `fade` is set, toggles the
 * fade: if it is fading out (PALETTE_FADE_OUT), it steps back from now on; otherwise it starts to fade out. */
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

/* Pauses a menu: saves its running counter (unk34) in unk44 and clears it. battle_fade_hold calls this for
 * the display's menu. */
void palette_fade_hold(struct PaletteFader *fader)
{
    fader->savedFrames = fader->fadeFrames;
    fader->fadeFrames = 0;
}

/* Reports what a menu object is doing: 4 while its child (unk44) is still pending, 0 when it is
   inactive (unk34 clear), 2 while its bit-2 flag (unk32) is set, and 1 otherwise. */
u32 palette_fade_state(struct PaletteFader *fader)
{
    if (fader->savedFrames != 0)
    {
        return 4;
    }
    if (fader->fadeFrames == 0)
    {
        return 0;
    }
    if (fader->fadeFlags & PALETTE_FADE_OUT)
    {
        return 2;
    }
    return 1;
}

/* Moves entry `index` of the menu's entry table from mode 2 to mode 1 (other modes are left alone).
 * Entries are 0x1C bytes. */
void palette_anim_resume(struct PaletteFader *fader, u8 index)
{
    if (fader->slots[index].kind.bits.state == 2)
        fader->slots[index].kind.bits.state = 1;
}

/* Switches menu entry `index` from state 1 to state 2 (the reverse of palette_anim_resume). Other states are
 * left alone. */
void palette_anim_pause(struct PaletteFader *fader, u8 index)
{
    if (fader->slots[index].kind.bits.state == 1)
        fader->slots[index].kind.bits.state = 2;
}

// Frees a menu table: the heap blocks of each entry (the second group only for entries
// whose flags bits 4-5 are set), then the entry array and the table's two other buffers,
// and finally removes it from the task list under the given task kind.
void palette_fader_destroy(struct PaletteFader *fader, u32 taskKind)
{
    fader_free(fader, taskKind);
}

/* Sets up a screen object: links it into the task list at prio, creates its child (with its menu
 * object) and its sprite (record 4, placed at 0x50,0x78, bit 3 cleared and bit 1 set in its attribute
 * byte), copies the screen's background tiles and palette into VRAM and sets the BG control
 * registers. Returns obj. */
struct PaletteTest *palette_test_init(struct PaletteTest *test, u8 prio, const u8 *tag)
{
    struct PaletteTestView *child;
    void *menu;
    struct Sprite *sprite;

    task_insert(&test->task, prio, tag);
    test->task.vtable = gPaletteTestClass;
    test->loaded = 0;
    test->cursor = 0;
    test->unk24 = 0;
    test->unk22 = 0;
    child = heap_new(sizeof(struct PaletteTestView), 0, gHeapTagPaletteTestView, 0);
    task_insert(&child->task, 8, gTaskTagPaletteTestView);
    child->task.vtable = gPaletteTestViewClass;
    child->drawn = 0;
    test->toggle = child;
    menu = heap_new(0x5C, 0, gHeapTagPaletteTestFader, 0);
    test->fader = palette_fader_init(menu, 8, gHeapTagPaletteTestFader, 0x10);
    test->toggle->task.parent = &test->task;
    sprites_init(0, 0, 0, 0);
    sprite = sprite_new(0, 0x1001, 0, -1, -1, -1, -1);
    test->sprite = sprite;
    sprite_set_anim(sprite, 4, -1, NULL, 0);
    sprite_turn_on(test->sprite);
    test->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    test->sprite->x = 80;
    test->sprite->y = 120;
    CpuFastCopy(gPaletteTestTiles, (void *)0x06000000, 0x780);
    CpuFastCopy(gPaletteTestMap, (void *)0x06001000, 0x580);
    CpuCopy32(gPaletteTestPalette, BG_PALETTE(0), 0x20);
    gSys.bgPalDirty = 0xFF;
    REG_BUF_BG1CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(2);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_ON;
    return test;
}

/* Per-frame input of the palette test screen: Up/Down move the cursor over palettes 0-7, A loads the
   selected one into slot 0 of the screen's PaletteFader (palette_anim_start) or frees it again
   (palette_anim_stop), R fades the palettes to black over 8 frames, B toggles the child task and
   Start closes the screen (as palette_test_destroy does). */
void palette_test_step(struct PaletteTest *test)
{
    if (gSys.keys[0].pressed & DPAD_UP)
    {
        if (test->cursor != 7)
            test->cursor++;
    }
    else if (gSys.keys[0].pressed & DPAD_DOWN)
    {
        if (test->cursor != 0)
            test->cursor--;
    }
    if (gSys.keys[0].pressed & A_BUTTON)
    {
        if (test->loaded == 0)
        {
            palette_anim_start(test->fader, 0, test->cursor, 0xFF, 0xFFFF, 0xFFFF);
            test->shown = test->cursor;
        }
        else
        {
            palette_anim_stop(test->fader, 0, 1);
        }
        test->loaded ^= 1;
    }
    if (gSys.keys[0].pressed & R_BUTTON)
    {
        palette_fade_start(test->fader, PALETTE_FADE_OUT, 0, 8, 0x7FFF, 0xFFFF, NULL, NULL);
    }
    if (gSys.keys[0].pressed & B_BUTTON)
    {
        palette_test_view_toggle(test->toggle);
    }
    if (gSys.keys[0].pressed & START_BUTTON && test != NULL)
    {
        test->task.vtable = gPaletteTestClass;
        sprites_free();
        if (test->fader != NULL)
        {
            palette_fader_destroy(test->fader, 3);
        }
        if (test->toggle != NULL)
        {
            task_remove(&test->toggle->task, 3);
        }
        task_remove(&test->task, 3);
    }
}

// One frame of the object pass: updates the object list, sorts it (the sort routine copied to
// gSortOamNodes), then writes its sprites into the OAM buffer (gWriteOamNodes). The OAM write
// pointer lives at gSys.oamCur and is saved and restored around the pass.
void palette_test_view_draw(void)
{
    u16 *oam;

    oam = gSys.oamCur;
    sprites_step_anims();
    sprites_draw();
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

/* Flips bit 0 of the flag byte at 0x1C; the B-button handler uses it to toggle the child menu object. */
void palette_test_view_toggle(struct PaletteTestView *view)
{
    view->drawn ^= 1;
}

/* Releases a palette test screen: resets its class, runs the pending object callbacks, then frees its
 * menu table and its child task (if any) and removes the screen's own task. */
void palette_test_destroy(struct PaletteTest *test, u32 kind)
{
    test->task.vtable = gPaletteTestClass;
    sprites_free();
    if (test->fader != NULL)
    {
        palette_fader_destroy(test->fader, 3);
    }
    if (test->toggle != NULL)
    {
        task_remove(&test->toggle->task, 3);
    }
    task_remove(&test->task, kind);
}

/* Sets up a screen's child object: inserts its task (kind, data), points its class at
 * gPaletteTestViewClass and clears unk1C. Returns obj. */
struct PaletteTestView *palette_test_view_init(struct PaletteTestView *view, u8 kind, const u8 *tag)
{
    task_insert(&view->task, kind, tag);
    view->task.vtable = gPaletteTestViewClass;
    view->drawn = 0;
    return view;
}
