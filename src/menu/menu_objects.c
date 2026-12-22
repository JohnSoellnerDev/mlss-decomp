/* agbcc: -fno-builtin */
/* Menu object tasks: per-frame menu step, palette fades, sprite slots and the palette test
 * screen. */

#include "global.h"
#include "struct/menu_owner.h"
#include "struct/menu_entry.h"
#include "struct/menu_table.h"
#include "struct/table_entry.h"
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

/* MenuTable.unk32: palette fade flags. */
#define PALETTE_FADE_NO_OBJ 1 /* no OBJ rows to fade */
#define PALETTE_FADE_NO_BG 2 /* no BG rows to fade */
#define PALETTE_FADE_OUT 4 /* fade from the colours to the fade colour (else from the colour back) */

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

struct EntryRef
{
    u8 filler0[0xA];
    u16 id;
};

/* palette row obj->u4C of a 0x200-byte palette buffer */
#define PAL_ROW(obj, base) ((u16 *)(base) + (obj)->u4C)
/* the palette shadow (gBgPaletteShadow: BG rows, then OBJ rows) as a plain address */
#define PAL_SHADOW 0x02000080

extern const struct EntryRef *const gEntryLookup0[];
extern const struct EntryRef *const gEntryLookup1[];
extern const struct EntryRef *const gEntryLookup2[];
extern const struct EntryRef *const gEntryLookup3[];
extern const struct EntryRef *const gEntryLookup6[];
extern const struct EntryRef *const gEntryLookup7[];
extern const struct EntryRef *const gEntryLookup8[];
extern const struct EntryRef *const gEntryLookup9[];
extern const struct EntryRef *const gEntryLookupA[];

static inline void menu_obj_release(struct MenuSpriteObj *obj)
{
    if (obj != 0)
    {
        obj->vtable = gMenuVtable;
        if (obj->child20 != 0)
        {
            task_remove((struct ListNode *)obj->child20, 3);
        }
        if (obj->child24 != 0)
        {
            menu_obj_free(obj->child24, 3);
        }
        task_remove((struct ListNode *)obj, 3);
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
            choice = *(s8 *)&obj->cursor1C;
            switch (choice)
            {
            case 0:
                obj->state1D = 1;
                display_start_fade(obj->child24, 4, 0, 0x10, 0x7FFF, 0xFFFF, choice, choice);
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
        task_remove((struct ListNode *)obj->child20, 3);
    }
    if (obj->child24 != NULL)
    {
        menu_obj_free(obj->child24, 3);
    }
    task_remove((struct ListNode *)obj, kind);
}

/* Sets up a menu object as task `kind` with the menu vtable and cursor at 0, then creates its
   sprite child (task kind 8, vtable gClassDd28, parent = obj) and its fade child (menu_obj_init). */
struct MenuSpriteObj *menu_obj_init_sprite_fade(struct MenuSpriteObj *obj, u8 kind, const void *tag)
{
    struct MenuSpriteObj *sprite;

    task_insert((struct ListNode *)obj, kind, tag);
    obj->vtable = gMenuVtable;
    obj->cursor1C = 0;
    obj->state1D = 0;
    sprite = heap_alloc2(0x1C, 0, gTagSdrw, 0);
    task_insert((struct ListNode *)sprite, 8, gTagSdrw);
    sprite->vtable = gClassDd28;
    obj->child20 = sprite;
    obj->child24 = menu_obj_init(heap_alloc2(0x5C, 0, gTagFade, 0), 8, gTagFade, 1);
    obj->child20->parent14 = obj;
    *(vu16 *)0x02000000 = 0x1140;
    return obj;
}

/* Inserts obj as task `kind` with the sprite class vtable (gClassDd28) and returns it. Unlike
 * menu_obj_init_sprite_fade, it creates no sprite or fade children. */
struct MenuSpriteObj *menu_obj_insert_sprite_class(struct MenuSpriteObj *obj, u8 kind, const void *tag)
{
    task_insert((struct ListNode *)obj, kind, tag);
    obj->vtable = gClassDd28;
    return obj;
}

/* Sets up a palette manager task: inserts it as task `kind`, allocates the palette backup (buf1C) and a
   RAM copy of the routines at menu_obj_routine (buf20, entry points in unk50/54/58), and
   `entryCount` zeroed struct TableEntry slots; no fade is running afterwards. */
struct MenuTable *menu_obj_init(struct MenuTable *obj, u8 kind, const u8 *tag, u8 entryCount)
{
    u32 entryWords;
    u16 zero;
    u16 *src = &zero;
    u8 count;

    count = entryCount;
    task_insert((struct ListNode *)obj, kind, tag);
    obj->vtable = gMenuTableVtable;
    obj->buf1C = heap_alloc(0x400, 0, gMenuObjBufTag, 0);
    obj->buf20 = heap_alloc(0x258, 0, gMenuObjBuf2Tag, 0);
    cpu_set(menu_obj_routine, obj->buf20, 0x04000096); /* 0x96 words */
    obj->unk50 = obj->buf20;
    obj->unk54 = obj->buf20 + 0x88;
    obj->unk58 = obj->buf20 + 0x13C;
    obj->count24 = count;
    obj->flags28 = 0;
    entryWords = (count << 3) - count; /* sizeof(struct TableEntry) / 4 per entry */
    obj->entries2C = heap_alloc(entryWords << 2, 0, gMenuObjTableTag, 0);
    zero = 0;
    cpu_set(src, obj->entries2C, ((entryWords << 1) & 0x001FFFFF) | 0x01000000); /* fill halfwords with 0 */
    obj->unk32 = 0;
    obj->unk30 = 0;
    obj->unk34 = 0;
    obj->unk46 = 0;
    obj->unk48 = 0;
    obj->unk4A = 0;
    obj->unk36 = 0;
    obj->unk38 = 0;
    obj->unk44 = 0;
    return obj;
}

struct RecordTables
{
    void *table[11];
};

extern const u8 gRecordTableRom[];
extern const u8 gSpriteBufTagFirst[];
extern const u8 gSpriteBufTagSecond[];
extern const u8 gSpriteBufTagThird[];
/* obj->entries2C[slot] as an lvalue, and its address */
#define SLOT_AT(obj, slot) (((struct TableEntry *)(obj)->entries2C)[slot])
#define SLOT_PTR(obj, slot) ((struct TableEntry *)(((((slot) << 3) - (slot)) << 2) + (u32)(obj)->entries2C))

u8 sprite_alloc(struct MenuTable *obj, u8 mode, u16 key, u8 attr, u16 unused4, u16 unused5)
{
    struct TableEntry *walk = obj->entries2C;
    int new_var;
    struct RecordTables tables = *((const struct RecordTables *)gRecordTableRom);
    u8 slot;
    s32 i;
    u32 tbl;
    u32 idx;
    u8 **recTable;
    if (mode == 0xFF)
    {
        for (i = 0; i < obj->count24; i++, walk++)
        {
            if ((walk->byte0 & 3) == 0)
            {
                slot = i;
                break;
            }
        }

        if (i == obj->count24)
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
    recTable = tables.table[tbl];
    ((struct TableBits0 *)(&SLOT_AT(obj, slot).byte0))->lo2 = 1;
    ((struct TableBits0 *)(&SLOT_AT(obj, slot).byte0))->mid3 = ((*((u16 *)recTable[idx])) & 0x70) >> 4;
    if (attr == 0xFF)
    {
        ((struct TableBits0 *)(&SLOT_AT(obj, slot).byte0))->bit2 = ((*((u16 *)recTable[idx])) & 0x80) >> 7;
        ((struct TableNib *)(&SLOT_AT(obj, slot).byte1))->lo4 = recTable[idx][0] & 0xF;
    }
    else
    {
        ((struct TableBits0 *)(&SLOT_AT(obj, slot).byte0))->bit2 = (attr & 0x10) >> 4;
        ((struct TableNib *)(&SLOT_AT(obj, slot).byte1))->lo4 = attr & 0xF;
    }
    ((struct TableNib *)(&SLOT_AT(obj, slot).byte1))->hi4 = ((*((u16 *)(recTable[idx] + 2))) & 0xF0) >> 4;
    ((struct TableNib *)(&SLOT_AT(obj, slot).byte2))->lo4 = recTable[idx][2] & 0xF;
    SLOT_AT(obj, slot).used3 = *((u16 *)(recTable[idx] + 4));
    ((struct TableNib *)(&SLOT_AT(obj, slot).byte4))->lo4 = ((*((u16 *)(recTable[idx] + 6))) & 0xF0) >> 4;
    ((struct TableNib *)(&SLOT_AT(obj, slot).byte4))->hi4 = recTable[idx][6] & 0xF;
    if ((*((u16 *)(recTable[idx] + 6))) != 0)
    {
        SLOT_AT(obj, slot).byte5 = *((u16 *)(recTable[idx] + 8));
    }
    SLOT_AT(obj, slot).unk6 = 0;
    SLOT_AT(obj, slot).unk8 = 0;
    SLOT_AT(obj, slot).byte18 = 1;
    ((struct TableNib *)(&SLOT_AT(obj, slot).byte19))->lo4 = 0;
    ((struct TableNib *)(&SLOT_AT(obj, slot).byte19))->hi4 = 0;
    {
        struct TableEntry *e = SLOT_PTR(obj, slot);
        e->tiles0C = heap_alloc(0x20, 0, gSpriteBufTagFirst, 0);
    }
    obj->u4C = (((struct TableBits0Packed *)(&SLOT_AT(obj, slot).byte0))->bit2 << 8) +
               (((struct TableNibPacked *)(&SLOT_AT(obj, slot).byte1))->lo4 << 4);
    cpu_set(gBgPaletteShadow + (obj->u4C << 1), obj->buf1C + (obj->u4C << 1), 0x04000008);
    cpu_set(gBgPaletteShadow + (obj->u4C << 1), SLOT_AT(obj, slot).tiles0C, 0x04000008);
    {
        struct TableEntry *e = SLOT_PTR(obj, slot);
        u32 mid = ((struct TableBits0Packed *)(&e->byte0))->mid3;
        u32 test = 6;
        test &= mid;
        if (test != 0)
        {
            struct TableEntry *e2;
            u32 bits;
            e->buf10 = heap_alloc(0x20, 0, gSpriteBufTagSecond, 0);
            e2 = SLOT_PTR(obj, slot);
            new_var = 0x20;
            if ((((e2->byte2 << 28)) == ((e2->byte1 << 28))) ||
                (((bits = SLOT_AT(obj, slot).byte0) & 4) != 0))
            {
                if (gSys.linkMode == 0)
                {
                    cpu_set(recTable[idx] + 0xC, e2->buf10, 0x04000008);
                }
                else
                {
                    cpu_set(recTable[idx] + 0x2C, e2->buf10, 0x04000008);
                }
                if (((struct TableNibPacked *)(&SLOT_AT(obj, slot).byte1))->hi4 ==
                    ((struct TableNibPacked *)(&SLOT_AT(obj, slot).byte2))->lo4)
                {
                    struct TableEntry *e3 = &SLOT_AT(obj, slot);
                    e3->buf14 = heap_alloc(new_var, 0, gSpriteBufTagThird, 0);
                    if (gSys.linkMode == 0)
                    {
                        cpu_set(recTable[idx] + 0x4C, SLOT_AT(obj, slot).buf14, 0x04000008);
                    }
                    else
                    {
                        cpu_set(recTable[idx] + 0x6C, SLOT_AT(obj, slot).buf14, 0x04000008);
                    }
                }
                else
                {
                    SLOT_AT(obj, slot).buf14 = NULL;
                }
            }
            else
            {
                struct TableEntry *e3;
                obj->u4C =
                    ((((bits << 29)) >> 31) << 8) + (((struct TableNibPacked *)(&e2->byte2))->lo4 << 4);
                cpu_set(gBgPaletteShadow + (obj->u4C << 1), SLOT_AT(obj, slot).buf10, 0x04000008);
                e3 = SLOT_PTR(obj, slot);
                if (((e3->byte1 & 0xF0) != 0xF0) && (((struct TableNibPacked *)(&e3->byte1))->hi4 !=
                                                     ((struct TableNibPacked *)(&e3->byte1))->lo4))
                {
                    e3->buf14 = heap_alloc(new_var, 0, gSpriteBufTagThird, 0);
                    obj->u4C = (((struct TableBits0Packed *)(&SLOT_AT(obj, slot).byte0))->bit2 << 8) +
                               (((struct TableNibPacked *)(&SLOT_AT(obj, slot).byte1))->hi4 << 4);
                    cpu_set(gBgPaletteShadow + (obj->u4C << 1), SLOT_AT(obj, slot).buf14, 0x04000008);
                }
                else
                {
                    SLOT_AT(obj, slot).buf14 = NULL;
                }
            }
        }
    }
    obj->flags28 |= (1 << ((struct TableNibPacked *)(&SLOT_AT(obj, slot).byte1))->lo4)
                    << (((struct TableBits0Packed *)(&SLOT_AT(obj, slot).byte0))->bit2 << 4);
    if (((SLOT_AT(obj, slot).byte0 & 0x38) == 0) && (SLOT_AT(obj, slot).byte5 != 0))
    {
        SLOT_AT(obj, slot).unk8 = 0xFFFF;
    }
    return slot;
}

static inline struct TableEntry *menu_entry_at(struct MenuTable *obj, u32 offset)
{
    return (struct TableEntry *)(offset + (u32)obj->entries2C);
}

/* Frees sprite slot `slotIndex` of `obj` (the counterpart of sprite_alloc): releases its palette
 * row bit in flags28, optionally copies the row's saved colours back into the palette buffer and
 * marks the row dirty (gSys[0]: OBJ rows, gSys[1]: BG rows), frees its palette copies and clears
 * the slot. Returns 0 if the slot was already empty, 1 otherwise. */
u32 menu_entry_refresh(struct MenuTable *obj, u8 slotIndex, u8 restorePalette)
{
    u32 paletteBit;
    u32 palMode;
    u32 hasAltPalettes;
    struct TableEntry *entries;
    u32 slotOffset;
    u32 clearOffset;
    struct TableEntry *slot;
    struct TableEntry *clearEntries;

    entries = obj->entries2C;
    slotOffset = ((slotIndex << 3) - slotIndex) << 2; /* slotIndex * sizeof(struct TableEntry) */
    slot = (struct TableEntry *)(slotOffset + (u32)entries);
    if (slot->used3 == 0)
    {
        return 0;
    }
    paletteBit = (1 << ((struct TableNibPacked *)&slot->byte1)->lo4)
                 << (((struct TableBits0Packed *)&slot->byte0)->bit2 << 4);
    obj->flags28 ^= paletteBit;
    /* first colour of the palette row: BG rows 0-15, OBJ rows 16-31 */
    obj->u4C = (((struct TableBits0Packed *)&slot->byte0)->bit2 << 8) +
               (((struct TableNibPacked *)&slot->byte1)->lo4 << 4);
    if (restorePalette != 0)
    {
        cpu_set(menu_entry_at(obj, slotOffset)->tiles0C, gBgPaletteShadow + (obj->u4C << 1), 0x04000008);
        slot = menu_entry_at(obj, slotOffset);
        if (((struct TableBits0Packed *)&slot->byte0)->bit2)
        {
            gSys.objPalDirty |= 1 << ((struct TableNibPacked *)&slot->byte1)->lo4;
        }
        else
        {
            gSys.bgPalDirty |= 1 << ((struct TableNibPacked *)&slot->byte1)->lo4;
        }
    }
    entries = obj->entries2C;
    slotOffset = ((slotIndex << 3) - slotIndex) << 2;
    slot = (struct TableEntry *)(slotOffset + (u32)entries);
    palMode = ((struct TableBits0Packed *)&slot->byte0)->mid3;
    hasAltPalettes = 6;
    hasAltPalettes &= palMode;
    if (hasAltPalettes != 0)
    {
        if (slot->buf14 != NULL)
        {
            heap_free_a(slot->buf14);
        }
        if (menu_entry_at(obj, slotOffset)->buf10 != NULL)
        {
            heap_free_a(menu_entry_at(obj, slotOffset)->buf10);
        }
    }
    clearEntries = obj->entries2C;
    clearOffset = ((slotIndex << 3) - slotIndex) << 2;
    if (((struct TableEntry *)(clearOffset + (u32)clearEntries))->tiles0C != NULL)
    {
        heap_free_a(((struct TableEntry *)(clearOffset + (u32)clearEntries))->tiles0C);
    }
    ((struct TableBits0 *)&menu_entry_at(obj, clearOffset)->byte0)->lo2 = 0;
    ((struct TableBits0 *)&menu_entry_at(obj, clearOffset)->byte0)->bit2 = 0;
    ((struct TableBits0 *)&menu_entry_at(obj, clearOffset)->byte0)->mid3 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte1)->lo4 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte1)->hi4 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte2)->lo4 = 0;
    menu_entry_at(obj, clearOffset)->used3 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte4)->lo4 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte4)->hi4 = 0;
    menu_entry_at(obj, clearOffset)->byte5 = 0;
    menu_entry_at(obj, clearOffset)->unk6 = 0;
    menu_entry_at(obj, clearOffset)->unk8 = 0;
    menu_entry_at(obj, clearOffset)->byte18 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte19)->lo4 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte19)->hi4 = 0;
    return 1;
}

/* Starts a palette fade on `obj` unless one is running: the BG rows in bgRows and the OBJ rows in
 * objRows (plus 0xA0 colours from extraSrc to extraDst, when both are set) blend towards `colour`
 * over `frames` frames (flags & PALETTE_FADE_OUT), or start as `colour` and blend back. Both
 * palette shadows (gBgPaletteShadow: BG rows, gObjPaletteShadow: OBJ rows) are saved in buf1C first. */
void display_start_fade(struct MenuTable *obj, u8 mode, u16 colour, u32 frames, u32 bgRows, u32 objRows,
                        s32 extraSrc, s32 extraDst)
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
    if (obj->unk34 != 0)
    {
        return;
    }
    obj->unk32 = mode;
    flags = &obj->unk32;
    if (objMask == 0)
    {
        *flags = mode | PALETTE_FADE_NO_OBJ;
    }
    if (bgMask == 0)
    {
        *flags |= PALETTE_FADE_NO_BG;
    }
    obj->unk44 = 0;
    obj->unk30 = colour;
    obj->unk34 = length;
    obj->unk46 = framesHi >> 20;
    if ((*flags & PALETTE_FADE_OUT) != 0)
    {
        obj->unk48 = 1;
        obj->unk4A = 0;
    }
    else
    {
        obj->unk48 = 0xFF;
        obj->unk4A = length;
    }
    obj->unk36 = bgMask;
    obj->unk38 = objMask;
    obj->unk3C = extraSrc;
    obj->unk40 = extraDst;
    cpu_set(gBgPaletteShadow, obj->buf1C, 0x04000100);
    if ((*flags & PALETTE_FADE_OUT) != 0)
    {
        return;
    }
    /* fading back in: fill the rows with the fade colour now, and mark them for upload */
    obj_draw_tile_rows((struct PaletteFadeObj *)obj, NULL, gBgPaletteShadow, 0, obj->unk36, colour, 1);
    obj_draw_tile_rows((struct PaletteFadeObj *)obj, NULL, gObjPaletteShadow, 0, obj->unk38, colour, 1);
    gSys.bgPalDirty |= obj->unk36;
    gSys.objPalDirty |= obj->unk38;
}

/* Looks up a graphic key (bits 12-15: bank + 1, bits 0-11: id) in the lookup table of its bank and
   returns its code, (table number << 12) | index in that table, or 0xFFFF when no entry of the
   table has that id. The first argument (gWorld->table248 at the call) is not used. */
u32 find_entry_code(u32 unused, u32 key)
{
    const struct EntryRef *const *entries;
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

void menu_table_update(struct MenuTable *obj)
{
    struct TableEntry *e;
    s32 i;
    s32 release;
    u16 colors[2];

    release = 0;
    e = obj->entries2C;
    if (obj->unk34 == 0 && obj->flags28 == 0)
        return;
    for (i = 0; i < obj->count24; i++, e++)
    {
        if (*(s8 *)&e->byte18 == 0)
            continue;
        if ((e->byte0 & 3) != 1)
            continue;
        obj->u4C = (ENTRY_BITS0_R(e)->bit2 << 8) + (ENTRY_NIB_R(e, byte1)->lo4 << 4);
        switch (ENTRY_BITS0_R(e)->mid3)
        {
        case 0:
        {
            s32 rem;

            if (e->unk8 == 0xFFFF)
            {
                e->unk8 = ENTRY_NIB_R(e, byte1)->hi4 + 1;
                break;
            }
            if (e->byte5 != 0 &&
                (e->unk8 == ENTRY_NIB_R(e, byte4)->lo4 || e->unk8 == ENTRY_NIB_R(e, byte4)->hi4 - 1))
                colors[0] = e->byte5;
            else
                colors[0] = e->used3;
            rem = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk6, colors[0]);
            if (rem != 0)
                break;
            ((void (*)(void *, void *, u32, u32, u32, u32))obj->unk58)(
                PAL_ROW(obj, obj->buf1C), e->tiles0C, ENTRY_NIB_R(e, byte1)->hi4, ENTRY_NIB_R(e, byte2)->lo4,
                0x10, e->unk8);
            e->unk8++;
            if (ENTRY_NIB_R(e, byte2)->lo4 < e->unk8)
                e->unk8 = ENTRY_NIB_R(e, byte1)->hi4;
            e->unk6 = rem;
            cpu_set(PAL_ROW(obj, obj->buf1C), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
            if (ENTRY_BITS0_R(e)->bit2)
                gSys.objPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            else
                gSys.bgPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            break;
        }
        case 1:
            if (e->unk8 == 0xFFFF)
            {
                e->unk8 = ENTRY_NIB_R(e, byte1)->hi4 + 1;
                break;
            }
            if (e->byte5 != 0 &&
                (e->unk8 == ENTRY_NIB_R(e, byte4)->lo4 || e->unk8 == ENTRY_NIB_R(e, byte4)->hi4 - 1))
                colors[0] = e->byte5;
            else
                colors[0] = e->used3;
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk6, colors[0]) != 0)
                break;
            ((void (*)(void *, void *, u32, u32, u32, u32))obj->unk58)(
                PAL_ROW(obj, obj->buf1C), e->tiles0C, ENTRY_NIB_R(e, byte1)->hi4, ENTRY_NIB_R(e, byte2)->lo4,
                0x10, e->unk8);
            if (*(s8 *)&e->byte18 == -1 && e->unk8 == 0)
                e->byte18 = 1;
            else if (*(s8 *)&e->byte18 == 1 &&
                     e->unk8 == ENTRY_NIB_R(e, byte2)->lo4 - ENTRY_NIB_R(e, byte1)->hi4)
                e->byte18 = 0xFF;
            e->unk8 += *(s8 *)&e->byte18;
            e->unk6 = 0;
            cpu_set(PAL_ROW(obj, obj->buf1C), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
            if (ENTRY_BITS0_R(e)->bit2)
                gSys.objPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            else
                gSys.bgPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            break;
        case 2:
        case 3:
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk6, e->used3) == 0)
            {
                if (e->byte5 != 0)
                {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        colors[0] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        colors[1] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4];
                }
                switch (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6, e->used3))
                {
                case 1:
                    cpu_set(e->buf10, PAL_ROW(obj, obj->buf1C), 0x04000008);
                    break;
                case 2:
                    if (e->buf14 == NULL)
                        cpu_set(e->tiles0C, PAL_ROW(obj, obj->buf1C), 0x04000008);
                    else
                        cpu_set(e->buf14, PAL_ROW(obj, obj->buf1C), 0x04000008);
                    break;
                case 0:
                case 3:
                    cpu_set(e->tiles0C, PAL_ROW(obj, obj->buf1C), 0x04000008);
                    e->unk6 = 0;
                    break;
                }
                if (e->byte5 != 0)
                {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4] = colors[0];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4] = colors[1];
                }
                cpu_set(PAL_ROW(obj, obj->buf1C), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
                if (ENTRY_BITS0_R(e)->bit2)
                    gSys.objPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
                else
                    gSys.bgPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
                if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6, e->used3) == 1)
                {
                    if (ENTRY_BITS0_R(e)->mid3 == 3 && e->buf14 == NULL)
                    {
                        if (e->byte5 != 0)
                        {
                            if (e->unk8 != 0xFFFF)
                                e->unk6 = 0xFFF;
                        }
                        else
                        {
                            release = 1;
                        }
                    }
                }
                else if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6, e->used3) == 2)
                {
                    if (e->buf14 == NULL)
                    {
                        e->unk6 = 0;
                    }
                    else if (ENTRY_BITS0_R(e)->mid3 == 3)
                    {
                        if (e->byte5 != 0 && e->unk8 != 0xFFFF)
                            e->unk6 |= 0xFFFF;
                        else
                            release = 1;
                    }
                }
            }
            if (e->byte5 == 0)
                break;
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk8, e->byte5) != 0)
                break;
            switch (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8, e->byte5))
            {
            case 1:
                if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                    PAL_ROW(obj, obj->buf1C)
                    [ENTRY_NIB_R(e, byte4)->lo4] = ((u16 *)e->buf10)[ENTRY_NIB_R(e, byte4)->lo4];
                if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                    PAL_ROW(obj, obj->buf1C)
                    [ENTRY_NIB_R(e, byte4)->hi4] = ((u16 *)e->buf10)[ENTRY_NIB_R(e, byte4)->hi4];
                break;
            case 2:
                if (e->buf14 == NULL)
                {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        PAL_ROW(obj, obj->buf1C)
                        [ENTRY_NIB_R(e, byte4)->lo4] = ((u16 *)e->tiles0C)[ENTRY_NIB_R(e, byte4)->lo4];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        PAL_ROW(obj, obj->buf1C)
                        [ENTRY_NIB_R(e, byte4)->hi4] = ((u16 *)e->tiles0C)[ENTRY_NIB_R(e, byte4)->hi4];
                }
                else
                {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        PAL_ROW(obj, obj->buf1C)
                        [ENTRY_NIB_R(e, byte4)->lo4] = ((u16 *)e->buf14)[ENTRY_NIB_R(e, byte4)->lo4];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        PAL_ROW(obj, obj->buf1C)
                        [ENTRY_NIB_R(e, byte4)->hi4] = ((u16 *)e->buf14)[ENTRY_NIB_R(e, byte4)->hi4];
                }
                break;
            case 0:
            case 3:
                if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                    PAL_ROW(obj, obj->buf1C)
                    [ENTRY_NIB_R(e, byte4)->lo4] = ((u16 *)e->tiles0C)[ENTRY_NIB_R(e, byte4)->lo4];
                if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                    PAL_ROW(obj, obj->buf1C)
                    [ENTRY_NIB_R(e, byte4)->hi4] = ((u16 *)e->tiles0C)[ENTRY_NIB_R(e, byte4)->hi4];
                e->unk8 = 0;
                break;
            }
            if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                PAL_ROW(obj, PAL_SHADOW)
                [ENTRY_NIB_R(e, byte4)->lo4] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4];
            if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                PAL_ROW(obj, PAL_SHADOW)
                [ENTRY_NIB_R(e, byte4)->hi4] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4];
            if (ENTRY_BITS0_R(e)->bit2)
                gSys.objPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            else
                gSys.bgPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8, e->byte5) == 1)
            {
                if (ENTRY_BITS0_R(e)->mid3 == 3 && e->buf14 == NULL)
                {
                    if (e->unk6 != 0xFFFF)
                        e->unk8 = 0xFFF;
                    else
                        release = 1;
                }
            }
            else if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8, e->byte5) == 2)
            {
                if (e->buf14 == NULL)
                {
                    e->unk8 = 0;
                }
                else if (ENTRY_BITS0_R(e)->mid3 == 3)
                {
                    if (e->unk6 != 0xFFFF)
                        e->unk8 |= 0xFFFF;
                    else
                        release = 1;
                }
            }
            break;
        case 4:
        case 5:
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk6 << 5, e->used3) == 0)
            {
                if (e->byte5 != 0)
                {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        colors[0] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        colors[1] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4];
                }
                switch (ENTRY_NIB_R(e, byte19)->lo4)
                {
                case 0:
                    ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                        PAL_ROW(obj, obj->buf1C), e->tiles0C, e->buf10, 0x10,
                        MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6 << 5, e->used3));
                    break;
                case 1:
                    ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                        PAL_ROW(obj, obj->buf1C), e->buf10, e->buf14, 0x10,
                        MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6 << 5, e->used3));
                    break;
                case 2:
                    ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                        PAL_ROW(obj, obj->buf1C), e->buf14, e->tiles0C, 0x10,
                        MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6 << 5, e->used3));
                    break;
                case 3:
                    ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                        PAL_ROW(obj, obj->buf1C), e->buf10, e->tiles0C, 0x10,
                        MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6 << 5, e->used3));
                    break;
                }
                if (e->byte5 != 0)
                {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4] = colors[0];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4] = colors[1];
                }
                cpu_set(PAL_ROW(obj, obj->buf1C), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
                if (ENTRY_BITS0_R(e)->bit2)
                    gSys.objPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
                else
                    gSys.bgPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
                if (e->used3 <= e->unk6)
                {
                    e->unk6 = 0;
                    if (ENTRY_BITS0_R(e)->mid3 == 5)
                    {
                        if (e->buf14 == NULL || ++ENTRY_NIB_R(e, byte19)->lo4 > 1)
                        {
                            if (e->unk8 == 0xFFFF || e->byte5 == 0)
                                release = 1;
                            else
                                e->unk6 |= 0xFFFF;
                        }
                    }
                    else if (e->buf14 == NULL)
                    {
                        ENTRY_NIB_R(e, byte19)->lo4 ^= 3;
                    }
                    else if (++ENTRY_NIB_R(e, byte19)->lo4 > 2)
                    {
                        ENTRY_NIB_R(e, byte19)->lo4 = 0;
                    }
                }
            }
            if (e->byte5 == 0)
                break;
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk8 << 5, e->byte5) == 0)
            {
                switch (ENTRY_NIB_R(e, byte19)->hi4)
                {
                case 0:
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                            PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->lo4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                            PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->hi4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    break;
                case 1:
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                            PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->buf14 + ENTRY_NIB_R(e, byte4)->lo4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                            PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->buf14 + ENTRY_NIB_R(e, byte4)->hi4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    break;
                case 2:
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                            PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->buf14 + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->lo4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                            PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->buf14 + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->hi4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    break;
                case 3:
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                            PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->lo4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(
                            PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->hi4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    break;
                }
                if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                    PAL_ROW(obj, PAL_SHADOW)
                    [ENTRY_NIB_R(e, byte4)->lo4] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4];
                if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                    PAL_ROW(obj, PAL_SHADOW)
                    [ENTRY_NIB_R(e, byte4)->hi4] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4];
                if (ENTRY_BITS0_R(e)->bit2)
                    gSys.objPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
                else
                    gSys.bgPalDirty |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            }
            if (e->byte5 <= e->unk8)
            {
                e->unk8 = 0;
                if (ENTRY_BITS0_R(e)->mid3 == 5)
                {
                    if (e->buf14 == NULL || ++ENTRY_NIB_R(e, byte19)->lo4 > 1)
                    {
                        if (e->unk6 == 0xFFFF)
                            release = 1;
                        else
                            e->unk8 |= 0xFFFF;
                    }
                }
                else if (e->buf14 == NULL)
                {
                    ENTRY_NIB_R(e, byte19)->hi4 ^= 3;
                }
                else if (++ENTRY_NIB_R(e, byte19)->hi4 > 2)
                {
                    ENTRY_NIB_R(e, byte19)->hi4 = 0;
                }
            }
            break;
        }
        if (ENTRY_BITS0_R(e)->mid3 != 0 && e->byte5 != 0 && e->unk8 != 0xFFFF)
            e->unk8++;
        if (e->unk6 != 0xFFFF)
            e->unk6++;
        if (release)
        {
            menu_entry_refresh(obj, i, 0);
            release = 0;
        }
    }
    if (obj->unk34 == 0)
        return;
    obj->unk4A += *(s8 *)&obj->unk48;
    if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->unk4A << 5, obj->unk34) == 0)
    {
        obj_draw_tile_rows((struct PaletteFadeObj *)obj, obj->buf1C, gBgPaletteShadow,
                           MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unk4A << 5, obj->unk34),
                           obj->unk36, obj->unk30, 0);
        obj_draw_tile_rows((struct PaletteFadeObj *)obj, (obj->buf1C + 0x200), gObjPaletteShadow,
                           MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unk4A << 5, obj->unk34),
                           obj->unk38, obj->unk30, 0);
        gSys.bgPalDirty |= obj->unk36;
        gSys.objPalDirty |= obj->unk38;
    }
    if (obj->unk32 & 8)
    {
        if (*(s8 *)&obj->unk48 == 1 && obj->unk34 <= obj->unk4A)
        {
            obj->unk48 = 0xFF;
            obj->unk4A = obj->unk34;
            return;
        }
        if (obj->unk48 != 0xFF || obj->unk4A != 0)
            return;
        if (obj->unk32 & 0x10)
        {
            if (obj != NULL)
            {
                struct TableEntry *entry;
                s32 n;

                obj->vtable = gMenuTableVtable;
                entry = obj->entries2C;
                for (n = 0; n < obj->count24; n++, entry++)
                {
                    if ((entry->byte0 & 3) != 0)
                    {
                        if (ENTRY_BITS0_R(entry)->mid3 & 6)
                        {
                            if (entry->buf14 != NULL)
                                heap_free_b(entry->buf14);
                            heap_free_b(entry->buf10);
                        }
                        heap_free_b(entry->tiles0C);
                    }
                }
                if (obj->entries2C != NULL)
                    heap_free_a(obj->entries2C);
                if (obj->buf20 != NULL)
                    heap_free_a(obj->buf20);
                if (obj->buf1C != NULL)
                    heap_free_a(obj->buf1C);
                task_remove((struct ListNode *)obj, 3);
            }
        }
        else
        {
            obj->unk32 = 0;
            obj->unk30 = 0;
            obj->unk34 = 0;
            obj->unk46 = 0;
            obj->unk48 = 0;
        }
    }
    else if ((obj->unk32 & 4) ? obj->unk34 <= obj->unk4A : obj->unk4A == 0)
    {
        if (obj->unk32 & 0x10)
        {
            if (obj != NULL)
            {
                struct TableEntry *entry;
                s32 n;

                obj->vtable = gMenuTableVtable;
                entry = obj->entries2C;
                for (n = 0; n < obj->count24; n++, entry++)
                {
                    if ((entry->byte0 & 3) != 0)
                    {
                        if (ENTRY_BITS0_R(entry)->mid3 & 6)
                        {
                            if (entry->buf14 != NULL)
                                heap_free_b(entry->buf14);
                            heap_free_b(entry->buf10);
                        }
                        heap_free_b(entry->tiles0C);
                    }
                }
                if (obj->entries2C != NULL)
                    heap_free_a(obj->entries2C);
                if (obj->buf20 != NULL)
                    heap_free_a(obj->buf20);
                if (obj->buf1C != NULL)
                    heap_free_a(obj->buf1C);
                task_remove((struct ListNode *)obj, 3);
            }
        }
        else
        {
            obj->unk32 = 0;
            obj->unk30 = 0;
            obj->unk34 = 0;
            obj->unk46 = 0;
            obj->unk48 = 0;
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
    u8 filler0[0x18];
    void *unk18;                /* class: gScreenObjClass */
    void *unk1C;                /* its sprite object */
    u16 unk20;                  /* 1 while palette unk47 is loaded into slot 0 */
    u16 unk22;
    u16 unk24;
    u8 filler26[0x46 - 0x26];
    u8 unk46;                   /* cursor: palette 0-7 to load */
    u8 unk47;                   /* the palette that was loaded */
    u8 filler48[0x4C - 0x48];
    struct ScreenChild *unk4C;  /* child task, toggled by B */
    void *unk50;                /* its struct MenuTable (sprite / palette slots) */
};

struct ScreenChild
{
    u8 filler0[0x14];
    struct PalTestScreen *unk14;
    void *unk18;
    u8 unk1C;
};

/* A menu object's palette fade, as obj_draw_tile_rows sees it (the MenuTable of scene/link_objects.c). */
struct PaletteFadeObj
{
    u8 filler0[0x3C];
    u16 *extraSrc;  /* extra 0xA0 colours to fade: source */
    u16 *extraDst;  /* extra 0xA0 colours to fade: destination */
    u8 filler44[0x54 - 0x44];
    /* blends count colours of src towards colour by level, into dst */
    void (*blend)(void *dst, const void *src, u16 colour, u16 count, u16 level);
};

// Draws a menu object's palette fade into its two tile buffers: each run of consecutive set bits in
// rows (one per 8-pixel tile row, 16 in all) is blended from src to dst towards colour by level, or
// filled with colour when fill is set. Then the extra 0xA0 colours, if both pointers are set.
void obj_draw_tile_rows(struct PaletteFadeObj *obj, u8 *src, u8 *dst, u16 level, u16 rows, u16 colour,
                        u8 fill)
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
                ((void (*)(u32, void *, u32))gMemRoutines)((colour << 16) | colour, dst + (runStart * 32),
                                                           (row - runStart) * 32);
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
            ((void (*)(u32, void *, u32))gMemRoutines)((colour << 16) | colour, dst + (runStart * 32),
                                                       (row - runStart) * 32);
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
void display_run_update(struct MenuTable *obj, u32 fade)
{
    obj->unk34 = obj->unk44;
    obj->unk44 = 0;
    if (fade != 0)
    {
        if (obj->unk32 & 4)
        {
            obj->unk48 = 0xFF;
            obj->unk32 = 0;
        }
        else
        {
            obj->unk48 = 1;
            obj->unk32 = 4;
        }
    }
}

/* Pauses a menu: saves its running counter (unk34) in unk44 and clears it. display_pause calls this for
 * the display's menu. */
void display_save_frame_count(struct MenuTable *obj)
{
    u16 running = obj->unk34;

    obj->unk44 = running;
    obj->unk34 = 0;
}

/* Reports what a menu object is doing: 4 while its child (unk44) is still pending, 0 when it is
   inactive (unk34 clear), 2 while its bit-2 flag (unk32) is set, and 1 otherwise. */
u32 display_fade_running(struct MenuTable *menu)
{
    if (menu->unk44 != 0)
    {
        return 4;
    }
    if (menu->unk34 == 0)
    {
        return 0;
    }
    if (menu->unk32 & 4)
    {
        return 2;
    }
    return 1;
}

/* Moves entry `index` of the menu's entry table from mode 2 to mode 1 (other modes are left alone).
 * Entries are 0x1C bytes. */
void menu_entry_mark_1(struct MenuTable *obj, u8 index)
{
    u8 *entries = obj->entries2C;
    u32 offset = index * 0x1C;
    struct TableBits0 *entry = (struct TableBits0 *)(offset + (u32)entries);

    if (entry->lo2 == 2)
    {
        entry->lo2 = 1;
    }
}

/* Switches menu entry `index` from state 1 to state 2 (the reverse of menu_entry_mark_1). Other states are
 * left alone. */
void menu_entry_mark_2(struct MenuTable *obj, u8 index)
{
    u8 *table = obj->entries2C;
    u32 offset = index * 0x1C;
    struct TableBits0 *bits = (struct TableBits0 *)(offset + (u32)table);

    if (bits->lo2 == 1)
    {
        bits->lo2 = 2;
    }
}

// Frees a menu table: the heap blocks of each entry (the second group only for entries
// whose flags bits 4-5 are set), then the entry array and the table's two other buffers,
// and finally removes it from the task list under the given task kind.
void menu_obj_free(struct MenuTable *menu, u32 taskKind)
{
    struct TableEntry *entry;
    s32 index;
    u8 entryFlags;

    menu->vtable = gMenuTableVtable;
    entry = menu->entries2C;
    for (index = 0; index < menu->count24; index++, entry++)
    {
        entryFlags = entry->byte0;
        if ((entryFlags & 3) != 0)
        {
            if (ENTRY_BITS0_R(entry)->mid3 & 6)
            {
                if (entry->buf14 != NULL)
                {
                    heap_free_b(entry->buf14);
                }
                heap_free_b(entry->buf10);
            }
            heap_free_b(entry->tiles0C);
        }
    }
    if (menu->entries2C != NULL)
    {
        heap_free_a(menu->entries2C);
    }
    if (menu->buf20 != NULL)
    {
        heap_free_a(menu->buf20);
    }
    if (menu->buf1C != NULL)
    {
        heap_free_a(menu->buf1C);
    }
    task_remove((struct ListNode *)menu, taskKind);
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

    task_insert((struct ListNode *)obj, prio, arg);
    obj->unk18 = gScreenObjClass;
    obj->unk20 = 0;
    obj->unk46 = 0;
    obj->unk24 = 0;
    obj->unk22 = 0;
    child = heap_alloc2(0x20, 0, gScreenChildTag, 0);
    task_insert((struct ListNode *)child, 8, gScreenChildTaskTag);
    child->unk18 = gScreenChildClass;
    child->unk1C = 0;
    obj->unk4C = child;
    menu = heap_alloc2(0x5C, 0, gScreenMenuTag, 0);
    obj->unk50 = menu_obj_init(menu, 8, gScreenMenuTag, 0x10);
    obj->unk4C->unk14 = obj;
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
    *(vu16 *)0x0200000A = 0x201;
    *(vu16 *)0x02000000 = 0x1340;
    return obj;
}

/* Per-frame input of the palette test screen: Up/Down move the cursor over palettes 0-7, A loads the
   selected one into slot 0 of the screen's MenuTable (sprite_alloc) or frees it again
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
        display_start_fade(screen->unk50, 4, 0, 8, 0x7FFF, 0xFFFF, 0, 0);
    }
    if (gSys.keys[0].pressed & B_BUTTON)
    {
        obj_toggle_1c((struct MenuSpriteObj *)screen->unk4C);
    }
    if (gSys.keys[0].pressed & START_BUTTON)
    {
        if (screen != NULL)
        {
            screen->unk18 = gScreenObjClass;
            run_pending_obj_callbacks();
            if (screen->unk50 != NULL)
            {
                menu_obj_free(screen->unk50, 3);
            }
            if (screen->unk4C != NULL)
            {
                task_remove((struct ListNode *)screen->unk4C, 3);
            }
            task_remove((struct ListNode *)screen, 3);
        }
    }
}

// One frame of the object pass: updates the object list, sorts it (the sort routine copied to
// gSpriteSortRoutine), then writes its sprites into the OAM buffer (gSpriteEmitRoutine). The OAM write
// pointer lives at gSys + 0x880 and is saved and restored around the pass.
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
    obj->unk18 = gScreenObjClass;
    run_pending_obj_callbacks();
    if (obj->unk50 != NULL)
    {
        menu_obj_free(obj->unk50, 3);
    }
    if (obj->unk4C != NULL)
    {
        task_remove((struct ListNode *)obj->unk4C, 3);
    }
    task_remove((struct ListNode *)obj, kind);
}

/* Sets up a screen's child object: inserts its task (kind, data), points its class at
 * gScreenChildClass and clears unk1C. Returns obj. */
struct MenuSpriteObj *screen_child_init(struct MenuSpriteObj *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->vtable = gScreenChildClass;
    obj->cursor1C = 0;
    return obj;
}
