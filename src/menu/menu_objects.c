/* agbcc: -fno-builtin */
/* Menu object tasks: per-frame menu step, palette fades, sprite slots and the palette test
 * screen. */

#include "global.h"
#include "struct/task_node.h"
#include "struct/menu_entry.h"
#include "struct/palette_fader.h"
#include "struct/palette_slot.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "menu/party_stats.h"
#include "system/save_game.h"
#include "system/agb_main.h"
#include "menu/menu_objects.h"
#include "structs.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/sprite_nodes.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/menu_task.h"
#include "struct/menu_scene.h"
#include "struct/menu_sprite_obj.h"
#include "struct/task.h"

extern const u8 gMenuVtable[];
extern const u8 gClassDd28[];
extern const u8 gTagSdrw[];
extern const u8 gTagFade[];
extern const u8 gMenuTableVtable[];
extern const u8 gMenuObjBufTag[];
extern const u8 gMenuObjBuf2Tag[];
extern const u8 gMenuObjTableTag[];
extern const u8 gMenuDescSmall[];
extern const u8 gMenuDescLarge[];

/* A moving palette in the ROM: what sprite_alloc fills a slot of a PaletteFader with. The colours come twice,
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

/* palette row obj->colourIndex of a 0x200-byte palette buffer */
#define PAL_ROW(obj, base) ((u16 *)(base) + (obj)->colourIndex)
/* the palette shadow (gBgPaletteShadow: BG rows, then OBJ rows) as a plain address */
#define PAL_SHADOW 0x02000080

extern const struct PaletteAnim *const gEntryLookup0[];
extern const struct PaletteAnim *const gEntryLookup1[];
extern const struct PaletteAnim *const gEntryLookup2[];
extern const struct PaletteAnim *const gEntryLookup3[];
extern const struct PaletteAnim *const gEntryLookup6[];
extern const struct PaletteAnim *const gEntryLookup7[];
extern const struct PaletteAnim *const gEntryLookup8[];
extern const struct PaletteAnim *const gEntryLookup9[];
extern const struct PaletteAnim *const gEntryLookupA[];

static inline void menu_obj_release(struct MenuSpriteObj *obj)
{
    if (obj != 0)
    {
        obj->vtable = gMenuVtable;
        if (obj->child20 != 0)
        {
            task_remove((struct Task *)obj->child20, 3);
        }
        if (obj->child24 != 0)
        {
            menu_obj_free(obj->child24, 3);
        }
        task_remove((struct Task *)obj, 3);
    }
}

/*
 * Per-frame update of a three-entry menu. state1D: 0 = choosing, 1 = waiting for the fade-out
 * started by entry 0, 2 = closing and opening the menu object. In state 0, A picks the entry under
 * cursor1C (0: fade out first, 1: open the small screen, 2: open the large screen), SELECT closes the
 * menu, and up/down move the cursor with wrap-around. display_start_fade starts a palette fade (mode 4 =
 * fade out) on the fader in child24; display_fade_running returns 0 once it has finished.
 */
void menu_obj_step(struct MenuSpriteObj *obj)
{
    u16 pressed;
    s32 choice;
    s32 moved;
    void *screen;
    s32 select;

    switch (obj->state1D)
    {
    case 0:
        pressed = gSys.keys[0].pressed;
        if ((pressed & A_BUTTON) != 0)
        {
            choice = (s8)obj->cursor1C;
            switch (choice)
            {
            case 0:
                obj->state1D = 1;
                display_start_fade(obj->child24, PALETTE_FADE_OUT, 0, 0x10, 0x7FFF, 0xFFFF, NULL, NULL);
                break;
            case 1:
                menu_obj_release(obj);
                screen = heap_alloc2(0x54, 0, gMenuDescSmall, 0);
                screen_obj_setup(screen, 8, (u8 *)gMenuDescSmall);
                break;
            case 2:
                menu_obj_release(obj);
                screen = heap_alloc2(0x164, 0, gMenuDescLarge, 0);
                open_screen(screen, 8, (u8 *)gMenuDescLarge, 0xFFFF);
                break;
            }
            break;
        }
        select = SELECT_BUTTON;
        select &= pressed;
        if (select != 0)
        {
            menu_obj_release(obj);
            break;
        }
        if ((gSys.keys[0].fired & DPAD_UP) != 0)
        {
            moved = obj->cursor1C - 1;
            obj->cursor1C = moved;
            if ((moved << 24) < 0)
            {
                obj->cursor1C = 2;
            }
        }
        if ((gSys.keys[0].fired & DPAD_DOWN) != 0)
        {
            moved = obj->cursor1C + 1;
            obj->cursor1C = moved;
            if ((s8)moved > 2)
            {
                obj->cursor1C = 0;
            }
        }
        break;
    case 1:
        if ((u8)display_fade_running(obj->child24) == 0)
        {
            obj->state1D = 2;
        }
        break;
    case 2:
        menu_obj_release(obj);
        create_menu_object(-1, 0);
        break;
    }
}

/* Empty menu object method: a placeholder that does nothing. */
void owner_method_noop(void)
{
}

/* Releases a menu object: points its vtable at gMenuVtable, frees the child task at +0x20 and the
 * child at +0x24 if they exist, then removes the object's own task with the given kind. */
void menu_obj_teardown(struct MenuSpriteObj *obj, u32 kind)
{
    obj->vtable = gMenuVtable;
    if (obj->child20 != NULL)
    {
        task_remove((struct Task *)obj->child20, 3);
    }
    if (obj->child24 != NULL)
    {
        menu_obj_free(obj->child24, 3);
    }
    task_remove((struct Task *)obj, kind);
}

/* Sets up a menu object as task `kind` with the menu vtable and cursor at 0, then creates its
   sprite child (task kind 8, vtable gClassDd28, parent = obj) and its fade child (menu_obj_init). */
struct MenuSpriteObj *menu_obj_init_sprite_fade(struct MenuSpriteObj *obj, u8 kind, const void *tag)
{
    struct MenuSpriteObj *sprite;

    task_insert((struct Task *)obj, kind, tag);
    obj->vtable = gMenuVtable;
    obj->cursor1C = 0;
    obj->state1D = 0;
    sprite = heap_alloc2(0x1C, 0, gTagSdrw, 0);
    task_insert((struct Task *)sprite, 8, gTagSdrw);
    sprite->vtable = gClassDd28;
    obj->child20 = sprite;
    obj->child24 = menu_obj_init(heap_alloc2(0x5C, 0, gTagFade, 0), 8, gTagFade, 1);
    obj->child20->parent14 = obj;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;
    return obj;
}

/* Inserts obj as task `kind` with the sprite class vtable (gClassDd28) and returns it. Unlike
 * menu_obj_init_sprite_fade, it creates no sprite or fade children. */
struct MenuSpriteObj *menu_obj_insert_sprite_class(struct MenuSpriteObj *obj, u8 kind, const void *tag)
{
    task_insert((struct Task *)obj, kind, tag);
    obj->vtable = gClassDd28;
    return obj;
}

/* Sets up a palette manager task: inserts it as task `kind`, allocates the palette backup (palettes) and a
   RAM copy of the routines at menu_obj_routine (routines, entry points in blendRows, blend and blendSlot), and
   `entryCount` zeroed struct PaletteSlot slots; no fade is running afterwards. */
struct PaletteFader *menu_obj_init(struct PaletteFader *obj, u8 kind, const u8 *tag, u8 entryCount)
{
    u32 entryWords;
    u16 zero;
    u16 *src = &zero;
    u8 count;

    count = entryCount;
    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gMenuTableVtable;
    obj->palettes = heap_alloc(0x400, 0, gMenuObjBufTag, 0);
    obj->routines = heap_alloc(0x258, 0, gMenuObjBuf2Tag, 0);
    cpu_set(menu_obj_routine, obj->routines, 0x04000096); /* 0x96 words */
    obj->blendRows = obj->routines;
    obj->blend = obj->routines + 0x88;
    obj->blendSlot = obj->routines + 0x13C;
    obj->slotCount = count;
    obj->takenRows = 0;
    entryWords = (count << 3) - count; /* sizeof(struct PaletteSlot) / 4 per entry */
    obj->slots = heap_alloc(entryWords << 2, 0, gMenuObjTableTag, 0);
    zero = 0;
    cpu_set(src, obj->slots, ((entryWords << 1) & 0x001FFFFF) | 0x01000000); /* fill halfwords with 0 */
    obj->fadeFlags = 0;
    obj->fadeColour = 0;
    obj->fadeFrames = 0;
    obj->unk46 = 0;
    obj->fadeStep = 0;
    obj->fadeLevel = 0;
    obj->fadeBgRows = 0;
    obj->fadeObjRows = 0;
    obj->savedFrames = 0;
    return obj;
}

struct RecordTables
{
    const struct PaletteAnim *const *table[11];
};

extern const u8 gRecordTableRom[];
extern const u8 gSpriteBufTagFirst[];
extern const u8 gSpriteBufTagSecond[];
extern const u8 gSpriteBufTagThird[];

u8 sprite_alloc(struct PaletteFader *obj, u8 mode, u16 key, u8 attr, u16 unused4, u16 unused5)
{
    struct PaletteSlot *walk = obj->slots;
    struct RecordTables tables = *((const struct RecordTables *)gRecordTableRom);
    u8 slot;
    s32 i;
    u32 tbl;
    u32 idx;
    const struct PaletteAnim *const *anims;

    if (mode == 0xFF)
    {
        for (i = 0; i < obj->slotCount; i++, walk++)
        {
            if (walk->kind.bits.state == 0)
            {
                slot = i;
                break;
            }
        }

        if (i == obj->slotCount)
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
    obj->slots[slot].kind.bits.state = 1;
    obj->slots[slot].kind.bits.mode = (anims[idx]->kind & 0x70) >> 4;
    if (attr == 0xFF)
    {
        obj->slots[slot].kind.bits.isObj = (anims[idx]->kind & 0x80) >> 7;
        obj->slots[slot].rows.bits.row = anims[idx]->kind & 0xF;
    }
    else
    {
        obj->slots[slot].kind.bits.isObj = (attr & 0x10) >> 4;
        obj->slots[slot].rows.bits.row = attr & 0xF;
    }
    obj->slots[slot].rows.bits.first = (anims[idx]->range & 0xF0) >> 4;
    obj->slots[slot].altRow.bits.last = anims[idx]->range & 0xF;
    obj->slots[slot].frames = anims[idx]->frames;
    obj->slots[slot].extra.bits.a = (anims[idx]->extra & 0xF0) >> 4;
    obj->slots[slot].extra.bits.b = anims[idx]->extra & 0xF;
    if (anims[idx]->extra != 0)
    {
        obj->slots[slot].extraFrames = anims[idx]->extraFrames;
    }
    obj->slots[slot].timer = 0;
    obj->slots[slot].extraTimer = 0;
    obj->slots[slot].direction = 1;
    obj->slots[slot].phase.bits.step = 0;
    obj->slots[slot].phase.bits.extraStep = 0;
    {
        struct PaletteSlot *e = (struct PaletteSlot *)(slot * sizeof(struct PaletteSlot) + (u32)obj->slots);

        e->colours = heap_alloc(0x20, 0, gSpriteBufTagFirst, 0);
    }
    obj->colourIndex = (obj->slots[slot].kind.bits.isObj << 8) + (obj->slots[slot].rows.bits.row << 4);
    cpu_set(gBgPaletteShadow + (obj->colourIndex << 1), obj->palettes + (obj->colourIndex << 1), 0x04000008);
    cpu_set(gBgPaletteShadow + (obj->colourIndex << 1), obj->slots[slot].colours, 0x04000008);
    if (obj->slots[slot].kind.bits.mode & 6)
    {
        {
            struct PaletteSlot *e = &obj->slots[slot];

            e->altColours = heap_alloc(0x20, 0, gSpriteBufTagSecond, 0);
        }
        if (obj->slots[slot].altRow.bits.last == obj->slots[slot].rows.bits.row ||
            obj->slots[slot].kind.bits.isObj)
        {
            if (gSys.gbPlayer == 0)
            {
                cpu_set(anims[idx]->altColours[0], obj->slots[slot].altColours, 0x04000008);
            }
            else
            {
                cpu_set(anims[idx]->altColours[1], obj->slots[slot].altColours, 0x04000008);
            }
            if (obj->slots[slot].rows.bits.first == obj->slots[slot].altRow.bits.last)
            {
                {
                    struct PaletteSlot *e = &obj->slots[slot];

                    e->altColours2 = heap_alloc(0x20, 0, gSpriteBufTagThird, 0);
                }
                if (gSys.gbPlayer == 0)
                {
                    cpu_set(anims[idx]->altColours2[0], obj->slots[slot].altColours2, 0x04000008);
                }
                else
                {
                    cpu_set(anims[idx]->altColours2[1], obj->slots[slot].altColours2, 0x04000008);
                }
            }
            else
            {
                obj->slots[slot].altColours2 = NULL;
            }
        }
        else
        {
            obj->colourIndex =
                (obj->slots[slot].kind.bits.isObj << 8) + (obj->slots[slot].altRow.bits.last << 4);
            cpu_set(gBgPaletteShadow + (obj->colourIndex << 1), obj->slots[slot].altColours, 0x04000008);
            if (obj->slots[slot].rows.bits.first != 0xF &&
                obj->slots[slot].rows.bits.first != obj->slots[slot].rows.bits.row)
            {
                {
                    struct PaletteSlot *e = &obj->slots[slot];

                    e->altColours2 = heap_alloc(0x20, 0, gSpriteBufTagThird, 0);
                }
                obj->colourIndex =
                    (obj->slots[slot].kind.bits.isObj << 8) + (obj->slots[slot].rows.bits.first << 4);
                cpu_set(gBgPaletteShadow + (obj->colourIndex << 1), obj->slots[slot].altColours2, 0x04000008);
            }
            else
            {
                obj->slots[slot].altColours2 = NULL;
            }
        }
    }
    obj->takenRows |= (1 << obj->slots[slot].rows.bits.row) << (obj->slots[slot].kind.bits.isObj << 4);
    if (obj->slots[slot].kind.bits.mode == PAL_SLOT_CYCLE && obj->slots[slot].extraFrames != 0)
    {
        obj->slots[slot].extraTimer = 0xFFFF;
    }
    return slot;
}

/* Frees sprite slot `slotIndex` of `obj` (the counterpart of sprite_alloc): releases its palette
 * row bit in flags28, optionally copies the row's saved colours back into the palette buffer and
 * marks the row dirty (gSys[0]: OBJ rows, gSys[1]: BG rows), frees its palette copies and clears
 * the slot. Returns 0 if the slot was already empty, 1 otherwise. */
u32 menu_entry_refresh(struct PaletteFader *obj, u8 slotIndex, u8 restorePalette)
{
    if (obj->slots[slotIndex].frames == 0)
    {
        return 0;
    }
    obj->takenRows ^= (1 << obj->slots[slotIndex].rows.bits.row)
                      << (obj->slots[slotIndex].kind.bits.isObj << 4);
    /* first colour of the palette row: BG rows 0-15, OBJ rows 16-31 */
    obj->colourIndex =
        (obj->slots[slotIndex].kind.bits.isObj << 8) + (obj->slots[slotIndex].rows.bits.row << 4);
    if (restorePalette != 0)
    {
        cpu_set(obj->slots[slotIndex].colours, gBgPaletteShadow + (obj->colourIndex << 1), 0x04000008);
        if (obj->slots[slotIndex].kind.bits.isObj)
        {
            gSys.objPalDirty |= 1 << obj->slots[slotIndex].rows.bits.row;
        }
        else
        {
            gSys.bgPalDirty |= 1 << obj->slots[slotIndex].rows.bits.row;
        }
    }
    if (obj->slots[slotIndex].kind.bits.mode & 6)
    {
        if (obj->slots[slotIndex].altColours2 != NULL)
        {
            heap_free_a(obj->slots[slotIndex].altColours2);
        }
        if (obj->slots[slotIndex].altColours != NULL)
        {
            heap_free_a(obj->slots[slotIndex].altColours);
        }
    }
    if (obj->slots[slotIndex].colours != NULL)
    {
        heap_free_a(obj->slots[slotIndex].colours);
    }
    obj->slots[slotIndex].kind.bits.state = 0;
    obj->slots[slotIndex].kind.bits.isObj = 0;
    obj->slots[slotIndex].kind.bits.mode = 0;
    obj->slots[slotIndex].rows.bits.row = 0;
    obj->slots[slotIndex].rows.bits.first = 0;
    obj->slots[slotIndex].altRow.bits.last = 0;
    obj->slots[slotIndex].frames = 0;
    obj->slots[slotIndex].extra.bits.a = 0;
    obj->slots[slotIndex].extra.bits.b = 0;
    obj->slots[slotIndex].extraFrames = 0;
    obj->slots[slotIndex].timer = 0;
    obj->slots[slotIndex].extraTimer = 0;
    obj->slots[slotIndex].direction = 0;
    obj->slots[slotIndex].phase.bits.step = 0;
    obj->slots[slotIndex].phase.bits.extraStep = 0;
    return 1;
}

/* Starts a palette fade on `obj` unless one is running: the BG rows in bgRows and the OBJ rows in
 * objRows (plus 0xA0 colours from extraSrc to extraDst, when both are set) blend towards `colour`
 * over `frames` frames (flags & PALETTE_FADE_OUT), or start as `colour` and blend back. Both
 * palette shadows (gBgPaletteShadow: BG rows, gObjPaletteShadow: OBJ rows) are saved in palettes first. */
void display_start_fade(struct PaletteFader *obj, u8 mode, u16 colour, u32 frames, u32 bgRows, u32 objRows,
                        u16 *extraSrc, u16 *extraDst)
{
    u8 *flags;
    u16 bgMask;
    u16 objMask;
    u16 length;
    u32 framesHi;

    framesHi = frames << 16;
    length = framesHi >> 16;
    bgMask = bgRows;
    objMask = objRows;
    if (obj->fadeFrames != 0)
    {
        return;
    }
    obj->fadeFlags = mode;
    flags = &obj->fadeFlags;
    if (objMask == 0)
    {
        *flags = mode | PALETTE_FADE_NO_OBJ;
    }
    if (bgMask == 0)
    {
        *flags |= PALETTE_FADE_NO_BG;
    }
    obj->savedFrames = 0;
    obj->fadeColour = colour;
    obj->fadeFrames = length;
    obj->unk46 = framesHi >> 20;
    if ((*flags & PALETTE_FADE_OUT) != 0)
    {
        obj->fadeStep = 1;
        obj->fadeLevel = 0;
    }
    else
    {
        obj->fadeStep = -1;
        obj->fadeLevel = length;
    }
    obj->fadeBgRows = bgMask;
    obj->fadeObjRows = objMask;
    obj->extraSrc = extraSrc;
    obj->extraDst = extraDst;
    cpu_set(gBgPaletteShadow, obj->palettes, 0x04000100);
    if ((*flags & PALETTE_FADE_OUT) != 0)
    {
        return;
    }
    /* fading back in: fill the rows with the fade colour now, and mark them for upload */
    obj_draw_tile_rows(obj, NULL, gBgPaletteShadow, 0, obj->fadeBgRows, colour, 1);
    obj_draw_tile_rows(obj, NULL, gObjPaletteShadow, 0, obj->fadeObjRows, colour, 1);
    gSys.bgPalDirty |= obj->fadeBgRows;
    gSys.objPalDirty |= obj->fadeObjRows;
}

/* Looks up a graphic key (bits 12-15: bank + 1, bits 0-11: id) in the lookup table of its bank and
   returns its code, (table number << 12) | index in that table, or 0xFFFF when no entry of the
   table has that id. The first argument (gWorld->fader at the call) is not used. */
u32 find_entry_code(u32 unused, u32 key)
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
        entries = gEntryLookup0;
        count = 0x30;
        table = 0;
        break;
    case 1:
        entries = gEntryLookup1;
        count = 0x1A;
        table = 1;
        break;
    case 10:
        entries = gEntryLookup9;
        count = 1;
        table = 9;
        break;
    case 2:
        entries = gEntryLookup2;
        count = 9;
        table = 2;
        break;
    case 7:
        entries = gEntryLookup7;
        count = 0xB;
        table = 7;
        break;
    case 8:
        entries = gEntryLookup8;
        count = 1;
        table = 8;
        break;
    case 0:
        entries = gEntryLookup3;
        count = 1;
        table = 3;
        break;
    case 9:
        entries = gEntryLookupA;
        count = 2;
        table = 0xA;
        break;
    case 4:
        entries = gEntryLookup6;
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
            return (u16)((table << 12) | i);
        }
    }
    return 0xFFFF;
}

/* Frees the palettes of the slots and the buffers of the table, and takes it off task list `taskKind`. */
static inline void fader_free(struct PaletteFader *obj, u32 taskKind)
{
    struct PaletteSlot *entry;
    s32 i;

    obj->task.vtable = gMenuTableVtable;
    entry = obj->slots;
    for (i = 0; i < obj->slotCount; i++, entry++)
    {
        if (entry->kind.bits.state != 0)
        {
            if (entry->kind.bits.mode & 6)
            {
                if (entry->altColours2 != NULL)
                    heap_free_b(entry->altColours2);
                heap_free_b(entry->altColours);
            }
            heap_free_b(entry->colours);
        }
    }
    if (obj->slots != NULL)
        heap_free_a(obj->slots);
    if (obj->routines != NULL)
        heap_free_a(obj->routines);
    if (obj->palettes != NULL)
        heap_free_a(obj->palettes);
    task_remove(&obj->task, taskKind);
}

void menu_table_update(struct PaletteFader *obj)
{
    struct PaletteSlot *e;
    s32 i;
    s32 release;
    u16 colors[2];

    release = 0;
    e = obj->slots;
    if (obj->fadeFrames == 0 && obj->takenRows == 0)
        return;
    for (i = 0; i < obj->slotCount; i++, e++)
    {
        if (e->direction == 0)
            continue;
        if (e->kind.bits.state != 1)
            continue;
        obj->colourIndex = (e->kind.bits.isObj << 8) + (e->rows.bits.row << 4);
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
            obj->blendSlot(PAL_ROW(obj, obj->palettes), e->colours, e->rows.bits.first, e->altRow.bits.last,
                           0x10, e->extraTimer);
            e->extraTimer++;
            if (e->altRow.bits.last < e->extraTimer)
                e->extraTimer = e->rows.bits.first;
            e->timer = rem;
            cpu_set(PAL_ROW(obj, obj->palettes), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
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
            obj->blendSlot(PAL_ROW(obj, obj->palettes), e->colours, e->rows.bits.first, e->altRow.bits.last,
                           0x10, e->extraTimer);
            if (e->direction == -1 && e->extraTimer == 0)
                e->direction = 1;
            else if (e->direction == 1 && e->extraTimer == e->altRow.bits.last - e->rows.bits.first)
                e->direction = -1;
            e->extraTimer += e->direction;
            e->timer = 0;
            cpu_set(PAL_ROW(obj, obj->palettes), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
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
                        colors[0] = PAL_ROW(obj, obj->palettes)[e->extra.bits.a];
                    if (e->extra.bits.b != 0)
                        colors[1] = PAL_ROW(obj, obj->palettes)[e->extra.bits.b];
                }
                switch (DIV(e->timer, e->frames))
                {
                case 1:
                    cpu_set(e->altColours, PAL_ROW(obj, obj->palettes), 0x04000008);
                    break;
                case 2:
                    if (e->altColours2 == NULL)
                        cpu_set(e->colours, PAL_ROW(obj, obj->palettes), 0x04000008);
                    else
                        cpu_set(e->altColours2, PAL_ROW(obj, obj->palettes), 0x04000008);
                    break;
                case 0:
                case 3:
                    cpu_set(e->colours, PAL_ROW(obj, obj->palettes), 0x04000008);
                    e->timer = 0;
                    break;
                }
                if (e->extraFrames != 0)
                {
                    if (e->extra.bits.a != 0)
                        PAL_ROW(obj, obj->palettes)[e->extra.bits.a] = colors[0];
                    if (e->extra.bits.b != 0)
                        PAL_ROW(obj, obj->palettes)[e->extra.bits.b] = colors[1];
                }
                cpu_set(PAL_ROW(obj, obj->palettes), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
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
                    PAL_ROW(obj, obj->palettes)
                [e->extra.bits.a] = e->altColours[e->extra.bits.a];
                if (e->extra.bits.b != 0)
                    PAL_ROW(obj, obj->palettes)
                [e->extra.bits.b] = e->altColours[e->extra.bits.b];
                break;
            case 2:
                if (e->altColours2 == NULL)
                {
                    if (e->extra.bits.a != 0)
                        PAL_ROW(obj, obj->palettes)
                    [e->extra.bits.a] = e->colours[e->extra.bits.a];
                    if (e->extra.bits.b != 0)
                        PAL_ROW(obj, obj->palettes)
                    [e->extra.bits.b] = e->colours[e->extra.bits.b];
                }
                else
                {
                    if (e->extra.bits.a != 0)
                        PAL_ROW(obj, obj->palettes)
                    [e->extra.bits.a] = e->altColours2[e->extra.bits.a];
                    if (e->extra.bits.b != 0)
                        PAL_ROW(obj, obj->palettes)
                    [e->extra.bits.b] = e->altColours2[e->extra.bits.b];
                }
                break;
            case 0:
            case 3:
                if (e->extra.bits.a != 0)
                    PAL_ROW(obj, obj->palettes)
                [e->extra.bits.a] = e->colours[e->extra.bits.a];
                if (e->extra.bits.a != 0)
                    PAL_ROW(obj, obj->palettes)
                [e->extra.bits.b] = e->colours[e->extra.bits.b];
                e->extraTimer = 0;
                break;
            }
            if (e->extra.bits.a != 0)
                PAL_ROW(obj, PAL_SHADOW)
            [e->extra.bits.a] = PAL_ROW(obj, obj->palettes)[e->extra.bits.a];
            if (e->extra.bits.b != 0)
                PAL_ROW(obj, PAL_SHADOW)
            [e->extra.bits.b] = PAL_ROW(obj, obj->palettes)[e->extra.bits.b];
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
                        colors[0] = PAL_ROW(obj, obj->palettes)[e->extra.bits.a];
                    if (e->extra.bits.b != 0)
                        colors[1] = PAL_ROW(obj, obj->palettes)[e->extra.bits.b];
                }
                switch (e->phase.bits.step)
                {
                case 0:
                    obj->blendRows(PAL_ROW(obj, obj->palettes), e->colours, e->altColours, 0x10,
                                   DIV(e->timer << 5, e->frames));
                    break;
                case 1:
                    obj->blendRows(PAL_ROW(obj, obj->palettes), e->altColours, e->altColours2, 0x10,
                                   DIV(e->timer << 5, e->frames));
                    break;
                case 2:
                    obj->blendRows(PAL_ROW(obj, obj->palettes), e->altColours2, e->colours, 0x10,
                                   DIV(e->timer << 5, e->frames));
                    break;
                case 3:
                    obj->blendRows(PAL_ROW(obj, obj->palettes), e->altColours, e->colours, 0x10,
                                   DIV(e->timer << 5, e->frames));
                    break;
                }
                if (e->extraFrames != 0)
                {
                    if (e->extra.bits.a != 0)
                        PAL_ROW(obj, obj->palettes)[e->extra.bits.a] = colors[0];
                    if (e->extra.bits.b != 0)
                        PAL_ROW(obj, obj->palettes)[e->extra.bits.b] = colors[1];
                }
                cpu_set(PAL_ROW(obj, obj->palettes), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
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
                        obj->blendRows(PAL_ROW(obj, obj->palettes) + e->extra.bits.a,
                                       e->colours + e->extra.bits.a, e->altColours + e->extra.bits.a, 1,
                                       DIV(e->extraTimer << 5, e->extraFrames));
                    if (e->extra.bits.b != 0)
                        obj->blendRows(PAL_ROW(obj, obj->palettes) + e->extra.bits.b,
                                       e->colours + e->extra.bits.b, e->altColours + e->extra.bits.b, 1,
                                       DIV(e->extraTimer << 5, e->extraFrames));
                    break;
                case 1:
                    if (e->extra.bits.a != 0)
                        obj->blendRows(PAL_ROW(obj, obj->palettes) + e->extra.bits.a,
                                       e->altColours + e->extra.bits.a, e->altColours2 + e->extra.bits.a, 1,
                                       DIV(e->extraTimer << 5, e->extraFrames));
                    if (e->extra.bits.b != 0)
                        obj->blendRows(PAL_ROW(obj, obj->palettes) + e->extra.bits.b,
                                       e->altColours + e->extra.bits.b, e->altColours2 + e->extra.bits.b, 1,
                                       DIV(e->extraTimer << 5, e->extraFrames));
                    break;
                case 2:
                    if (e->extra.bits.a != 0)
                        obj->blendRows(PAL_ROW(obj, obj->palettes) + e->extra.bits.a,
                                       e->altColours2 + e->extra.bits.a, e->colours + e->extra.bits.a, 1,
                                       DIV(e->extraTimer << 5, e->extraFrames));
                    if (e->extra.bits.b != 0)
                        obj->blendRows(PAL_ROW(obj, obj->palettes) + e->extra.bits.b,
                                       e->altColours2 + e->extra.bits.b, e->colours + e->extra.bits.b, 1,
                                       DIV(e->extraTimer << 5, e->extraFrames));
                    break;
                case 3:
                    if (e->extra.bits.a != 0)
                        obj->blendRows(PAL_ROW(obj, obj->palettes) + e->extra.bits.a,
                                       e->altColours + e->extra.bits.a, e->colours + e->extra.bits.a, 1,
                                       DIV(e->extraTimer << 5, e->extraFrames));
                    if (e->extra.bits.b != 0)
                        obj->blendRows(PAL_ROW(obj, obj->palettes) + e->extra.bits.b,
                                       e->altColours + e->extra.bits.b, e->colours + e->extra.bits.b, 1,
                                       DIV(e->extraTimer << 5, e->extraFrames));
                    break;
                }
                if (e->extra.bits.a != 0)
                    PAL_ROW(obj, PAL_SHADOW)
                [e->extra.bits.a] = PAL_ROW(obj, obj->palettes)[e->extra.bits.a];
                if (e->extra.bits.b != 0)
                    PAL_ROW(obj, PAL_SHADOW)
                [e->extra.bits.b] = PAL_ROW(obj, obj->palettes)[e->extra.bits.b];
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
            menu_entry_refresh(obj, i, 0);
            release = 0;
        }
    }
    if (obj->fadeFrames == 0)
        return;
    obj->fadeLevel += obj->fadeStep;
    if (MOD(obj->fadeLevel << 5, obj->fadeFrames) == 0)
    {
        obj_draw_tile_rows(obj, obj->palettes, gBgPaletteShadow, DIV(obj->fadeLevel << 5, obj->fadeFrames),
                           obj->fadeBgRows, obj->fadeColour, 0);
        obj_draw_tile_rows(obj, (obj->palettes + 0x200), gObjPaletteShadow,
                           DIV(obj->fadeLevel << 5, obj->fadeFrames), obj->fadeObjRows, obj->fadeColour, 0);
        gSys.bgPalDirty |= obj->fadeBgRows;
        gSys.objPalDirty |= obj->fadeObjRows;
    }
    if (obj->fadeFlags & PALETTE_FADE_AND_BACK)
    {
        if (obj->fadeStep == 1 && obj->fadeFrames <= obj->fadeLevel)
        {
            obj->fadeStep = -1;
            obj->fadeLevel = obj->fadeFrames;
            return;
        }
        if (obj->fadeStep != -1 || obj->fadeLevel != 0)
            return;
        if (obj->fadeFlags & PALETTE_FADE_THEN_FREE)
        {
            if (obj != NULL)
                fader_free(obj, 3);
        }
        else
        {
            obj->fadeFlags = 0;
            obj->fadeColour = 0;
            obj->fadeFrames = 0;
            obj->unk46 = 0;
            obj->fadeStep = 0;
        }
    }
    else if ((obj->fadeFlags & PALETTE_FADE_OUT) ? obj->fadeFrames <= obj->fadeLevel : obj->fadeLevel == 0)
    {
        if (obj->fadeFlags & PALETTE_FADE_THEN_FREE)
        {
            if (obj != NULL)
                fader_free(obj, 3);
        }
        else
        {
            obj->fadeFlags = 0;
            obj->fadeColour = 0;
            obj->fadeFrames = 0;
            obj->unk46 = 0;
            obj->fadeStep = 0;
        }
    }
}

extern u8 gScreenObjClass[];
extern u8 gScreenChildClass[];
extern const u8 gScreenChildTag[];
extern const u8 gScreenChildTaskTag[];
extern const u8 gScreenMenuTag[];
extern const u8 gScreenBgTilesBlock0[];
extern const u8 gScreenBgTilesBlock1[];
extern const u8 gScreenBgPalette[];

/* A palette test screen (a task; screen_obj_setup, screen_obj_update). */
struct PalTestScreen
{
    struct Task task;
    void *unk1C;                /* its sprite object */
    u16 unk20;                  /* 1 while palette unk47 is loaded into slot 0 */
    u16 unk22;
    u16 unk24;
    u8 filler26[0x46 - 0x26];
    u8 unk46;                   /* cursor: palette 0-7 to load */
    u8 unk47;                   /* the palette that was loaded */
    u8 filler48[0x4C - 0x48];
    struct ScreenChild *unk4C;  /* child task, toggled by B */
    void *unk50;                /* its struct PaletteFader (sprite / palette slots) */
};

struct ScreenChild
{
    struct Task task;
    u8 unk1C;
};

/* A menu object's palette fade, as obj_draw_tile_rows sees it (the PaletteFader of scene/link_objects.c). */
// Draws a menu object's palette fade into its two tile buffers: each run of consecutive set bits in
// rows (one per 8-pixel tile row, 16 in all) is blended from src to dst towards colour by level, or
// filled with colour when fill is set. Then the extra 0xA0 colours, if both pointers are set.
void obj_draw_tile_rows(struct PaletteFader *obj, u8 *src, u8 *dst, u16 level, u16 rows, u16 colour, u8 fill)
{
    u16 runStart;
    s32 inRun;
    s32 bitIndex;
    s32 row;
    u16 value;

    runStart = 0;
    inRun = FALSE;
    for (row = 0; row < 16; row++)
    {
        if (((!((rows >> row) & 1)) && (runStart != row)) && (inRun == TRUE))
        {
            if (fill)
            {
                MEM_FILL((colour << 16) | colour, dst + (runStart * 32), (row - runStart) * 32);
            }
            else
            {
                obj->blend(dst + (runStart * 32), src + (runStart * 32), colour, (row - runStart) * 16,
                           level);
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
            MEM_FILL((colour << 16) | colour, dst + (runStart * 32), (row - runStart) * 32);
        }
        else
        {
            obj->blend(dst + (runStart * 32), src + (runStart * 32), colour, (row - runStart) * 16, level);
        }
    }
    if ((obj->extraSrc != NULL) && (obj->extraDst != NULL))
    {
        if (fill)
        {
            value = colour;
            cpu_set(&value, obj->extraDst, 0x010000A0);
        }
        else
        {
            obj->blend(obj->extraDst, obj->extraSrc, colour, 0xA0, level);
        }
    }
}

/* Moves the menu's saved value (unk44) to unk34 and clears unk44. When `fade` is set, toggles the
 * fade: if it's running (unk32 bit 2), it ends with unk48 = 0xFF; otherwise it starts with unk48 = 1. */
void display_run_update(struct PaletteFader *obj, u32 fade)
{
    obj->fadeFrames = obj->savedFrames;
    obj->savedFrames = 0;
    if (fade != 0)
    {
        if (obj->fadeFlags & PALETTE_FADE_OUT)
        {
            obj->fadeStep = -1;
            obj->fadeFlags = 0;
        }
        else
        {
            obj->fadeStep = 1;
            obj->fadeFlags = PALETTE_FADE_OUT;
        }
    }
}

/* Pauses a menu: saves its running counter (unk34) in unk44 and clears it. display_pause calls this for
 * the display's menu. */
void display_save_frame_count(struct PaletteFader *obj)
{
    u16 running = obj->fadeFrames;

    obj->savedFrames = running;
    obj->fadeFrames = 0;
}

/* Reports what a menu object is doing: 4 while its child (unk44) is still pending, 0 when it is
   inactive (unk34 clear), 2 while its bit-2 flag (unk32) is set, and 1 otherwise. */
u32 display_fade_running(struct PaletteFader *menu)
{
    if (menu->savedFrames != 0)
    {
        return 4;
    }
    if (menu->fadeFrames == 0)
    {
        return 0;
    }
    if (menu->fadeFlags & PALETTE_FADE_OUT)
    {
        return 2;
    }
    return 1;
}

/* Moves entry `index` of the menu's entry table from mode 2 to mode 1 (other modes are left alone).
 * Entries are 0x1C bytes. */
void menu_entry_mark_1(struct PaletteFader *obj, u8 index)
{
    if (obj->slots[index].kind.bits.state == 2)
        obj->slots[index].kind.bits.state = 1;
}

/* Switches menu entry `index` from state 1 to state 2 (the reverse of menu_entry_mark_1). Other states are
 * left alone. */
void menu_entry_mark_2(struct PaletteFader *obj, u8 index)
{
    if (obj->slots[index].kind.bits.state == 1)
        obj->slots[index].kind.bits.state = 2;
}

// Frees a menu table: the heap blocks of each entry (the second group only for entries
// whose flags bits 4-5 are set), then the entry array and the table's two other buffers,
// and finally removes it from the task list under the given task kind.
void menu_obj_free(struct PaletteFader *menu, u32 taskKind)
{
    fader_free(menu, taskKind);
}

struct SprHead
{
    u16 w0;
    u16 w2;
};

/* Sets up a screen object: links it into the task list at prio, creates its child (with its menu
 * object) and its sprite (record 4, placed at 0x50,0x78, bit 3 cleared and bit 1 set in its attribute
 * byte), copies the screen's background tiles and palette into VRAM and sets the BG control
 * registers. Returns obj. */
struct PalTestScreen *screen_obj_setup(struct PalTestScreen *obj, u8 prio, u8 *arg)
{
    struct ScreenChild *child;
    void *menu;
    void *sprite;
    s32 spriteAttr;

    task_insert(&obj->task, prio, arg);
    obj->task.vtable = gScreenObjClass;
    obj->unk20 = 0;
    obj->unk46 = 0;
    obj->unk24 = 0;
    obj->unk22 = 0;
    child = heap_alloc2(0x20, 0, gScreenChildTag, 0);
    task_insert(&child->task, 8, gScreenChildTaskTag);
    child->task.vtable = gScreenChildClass;
    child->unk1C = 0;
    obj->unk4C = child;
    menu = heap_alloc2(0x5C, 0, gScreenMenuTag, 0);
    obj->unk50 = menu_obj_init(menu, 8, gScreenMenuTag, 0x10);
    obj->unk4C->task.parent = &obj->task;
    init_obj_09a8(0, 0, 0, 0);
    sprite = create_obj_de4(0, 0x1001, 0, -1, -1, -1, -1);
    obj->unk1C = sprite;
    obj_load_record(sprite, 4, -1, NULL, 0);
    sprite_update_cd0(obj->unk1C);
    spriteAttr = ((u8 *)obj->unk1C)[0x12];
    spriteAttr = (spriteAttr & -7) | 2;
    ((u8 *)obj->unk1C)[0x12] = spriteAttr;
    ((struct SprHead *)obj->unk1C)->w0 = 0x50;
    ((struct SprHead *)obj->unk1C)->w2 = 0x78;
    cpu_fast_set(gScreenBgTilesBlock0, (void *)0x06000000, 0x1E0);
    cpu_fast_set(gScreenBgTilesBlock1, (void *)0x06001000, 0x160);
    cpu_set(gScreenBgPalette, gBgPaletteShadow, 0x04000008);
    gSys.bgPalDirty = 0xFF;
    REG_BUF_BG1CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(2);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_ON;
    return obj;
}

/* Per-frame input of the palette test screen: Up/Down move the cursor over palettes 0-7, A loads the
   selected one into slot 0 of the screen's PaletteFader (sprite_alloc) or frees it again
   (menu_entry_refresh), R fades the palettes to black over 8 frames, B toggles the child task and
   Start closes the screen (as screen_obj_release does). */
void screen_obj_update(struct PalTestScreen *screen)
{
    u8 *cursor;
    s32 index;

    if (gSys.keys[0].pressed & DPAD_UP)
    {
        cursor = &screen->unk46;
        index = *cursor;
        if (index == 7)
        {
            goto cursor_done;
        }
        index = index + 1;
        goto cursor_store;
    }
    if (gSys.keys[0].pressed & DPAD_DOWN)
    {
        cursor = &screen->unk46;
        index = *cursor;
        if (index == 0)
        {
            goto cursor_done;
        }
        index = index - 1;
    }
    else
    {
        goto cursor_done;
    }
cursor_store:
    *cursor = index;
cursor_done:
    if (gSys.keys[0].pressed & A_BUTTON)
    {
        if (screen->unk20 == 0)
        {
            sprite_alloc(screen->unk50, 0, screen->unk46, 0xFF, 0xFFFF, 0xFFFF);
            screen->unk47 = screen->unk46;
        }
        else
        {
            menu_entry_refresh(screen->unk50, 0, 1);
        }
        screen->unk20 ^= 1;
    }
    if (gSys.keys[0].pressed & R_BUTTON)
    {
        display_start_fade(screen->unk50, PALETTE_FADE_OUT, 0, 8, 0x7FFF, 0xFFFF, NULL, NULL);
    }
    if (gSys.keys[0].pressed & B_BUTTON)
    {
        obj_toggle_1c((struct MenuSpriteObj *)screen->unk4C);
    }
    if (gSys.keys[0].pressed & START_BUTTON)
    {
        if (screen != NULL)
        {
            screen->task.vtable = gScreenObjClass;
            run_pending_obj_callbacks();
            if (screen->unk50 != NULL)
            {
                menu_obj_free(screen->unk50, 3);
            }
            if (screen->unk4C != NULL)
            {
                task_remove(&screen->unk4C->task, 3);
            }
            task_remove(&screen->task, 3);
        }
    }
}

// One frame of the object pass: updates the object list, sorts it (the sort routine copied to
// gSpriteSortRoutine), then writes its sprites into the OAM buffer (gSpriteEmitRoutine). The OAM write
// pointer lives at gSys.oamCur and is saved and restored around the pass.
void run_frame_hooks(void)
{
    struct Sys *sys;
    u16 **oam_slot;
    struct ObjListHead *list;
    u16 *oam;

    sys = &gSys;
    oam_slot = &sys->oamCur;
    oam = *oam_slot;
    update_obj_list();
    obj_list_pass_0a8c();
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    list = &gObjLists;
    oam = gSpriteEmitRoutine(list->buf3C, oam);
    *oam_slot = oam;
}

/* Flips bit 0 of the flag byte at 0x1C; the B-button handler uses it to toggle the child menu object. */
void obj_toggle_1c(struct MenuSpriteObj *obj)
{
    obj->cursor1C ^= 1;
}

/* Releases a palette test screen: resets its class, runs the pending object callbacks, then frees its
 * menu table and its child task (if any) and removes the screen's own task. */
void screen_obj_release(struct PalTestScreen *obj, u32 kind)
{
    obj->task.vtable = gScreenObjClass;
    run_pending_obj_callbacks();
    if (obj->unk50 != NULL)
    {
        menu_obj_free(obj->unk50, 3);
    }
    if (obj->unk4C != NULL)
    {
        task_remove(&obj->unk4C->task, 3);
    }
    task_remove(&obj->task, kind);
}

/* Sets up a screen's child object: inserts its task (kind, data), points its class at
 * gScreenChildClass and clears unk1C. Returns obj. */
struct MenuSpriteObj *screen_child_init(struct MenuSpriteObj *obj, u8 kind, u8 *data)
{
    task_insert((struct Task *)obj, kind, data);
    obj->vtable = gScreenChildClass;
    obj->cursor1C = 0;
    return obj;
}
