/* agbcc: -fno-builtin */
/* Text window with its slot tile uploads, text layout, and the heap for text records. */

#include <string.h>
#include "global.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/obj_flags28.h"
#include "struct/text_printer.h"
#include "struct/text_obj.h"
#include "struct/sys.h"
#include "system/agb_main.h"
#include "structs.h"
#include "effect/particle_points.h"
#include "gfx/sprite_parts.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "scene/obj_blocks.h"
#include "text/text_printer.h"
#include "agb/libagbsyscall.h"
#include "struct/item_entry.h"
#include "globals.h"
#include "struct/script.h"
#include "struct/slot_entry.h"
#include "struct/bro_stats.h"
#include "text/text_box.h"

extern u8 tile_shift_upload[];
extern u8 tile_column_copy[];
extern u8 tile_shift_column[];
extern const u8 gHeapTagTiles[];

// One DMA3 transfer of 0x20 words (8x32 units): source, destination, control, then read the control back.
static inline void box_dma_copy(vu32 *dma, u8 *src, u8 *dst)
{
    dma[0] = (u32)src;
    dma[1] = (u32)dst;
    dma[2] = 0x84000008;
    (void)dma[2];
}

/* box_dma_copy as a macro: the source is stored before the destination is computed. */
#define BOX_DMA_COPY(dma, src, dst) \
    {                               \
        (dma)[0] = (u32)(src);      \
        (dma)[1] = (u32)(dst);      \
        (dma)[2] = 0x84000008;      \
        (void)(dma)[2];             \
    }

void draw_obj_dma_tiles(struct TextHolder *holder, u32 target, s16 x, s16 y, u8 w, u8 h)
{
    vu32 *dma;
    u8 *src;
    u8 *buf;
    u32 wp1;
    void (*fn)();

    src = holder->obj->frameTiles;
    wp1 = (u8)(w + 1);
    buf = heap_alloc_raw(1, 0x80, gHeapTagTiles);
    dma = (vu32 *)REG_ADDR_DMA3SAD;

    box_dma_copy(dma, src + 0xC0, buf);
    BOX_DMA_COPY(dma, src + 0xE0, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x40, buf + 0x40);
    fn = (void (*)())(gTileShiftCodeRam + ((u32)tile_shift_upload - (u32)tile_shift_copy));
    {
        u32 left = ((u32)x << 16) >> 16;

        fn(target, buf, left, (u16)(((s32)(y << 16) >> 16) + 4), wp1, 3);
    }

    box_dma_copy(dma, src + 0x40, buf);
    box_dma_copy(dma, src + 0x100, buf + 0x20);
    box_dma_copy(dma, src + 0x120, buf + 0x40);
    ((void (*)())(gTileShiftCodeRam + (tile_shift_upload - tile_shift_copy)))(
        target, buf, (u16)((w - 3) * 8 + ((x << 16) >> 16)), (u16)(((s32)(y << 16) >> 16) + 4), wp1, 3);

    ((void (*)())(gTileShiftCodeRam + (tile_column_copy - tile_shift_copy)))(
        target, buf, 0x18, (u16)(((s32)(y << 16) >> 16) + 4), wp1, (u16)(w - 5));

    box_dma_copy(dma, src + 0x140, buf);
    box_dma_copy(dma, src + 0x160, buf + 0x20);
    box_dma_copy(dma, src + 0x60, buf + 0x40);
    ((void (*)())(gTileShiftCodeRam + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(
        target, buf, ((u32)x << 16) >> 16, (u16)(((y << 16) >> 16) + (h - 1) * 8 - 4), wp1, 3);

    box_dma_copy(dma, src + 0x60, buf);
    box_dma_copy(dma, src + 0x180, buf + 0x20);
    box_dma_copy(dma, src + 0x1A0, buf + 0x40);
    ((void (*)())(gTileShiftCodeRam + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(
        target, buf, (u16)((w - 3) * 8 + ((x << 16) >> 16)), (u16)(((s32)(y << 16) >> 16) + (h - 1) * 8 - 4),
        wp1, 3);

    ((void (*)())(gTileShiftCodeRam + (tile_column_copy - tile_shift_copy)))(
        target, buf, 0x18, (u16)(((s32)(y << 16) >> 16) + (h - 1) * 8 - 4), wp1, (u16)(w - 5));

    box_dma_copy(dma, src + 0x80, buf);
    ((void (*)())(gTileShiftCodeRam + (tile_shift_column - tile_shift_copy)))(
        target, buf, ((u32)x << 16) >> 16, (u16)(((y << 16) >> 16) + 0xC), wp1, (u16)(h - 3));

    box_dma_copy(dma, src + 0xA0, buf);
    ((void (*)())(gTileShiftCodeRam + (tile_shift_column - tile_shift_copy)))(
        target, buf, (u16)(((s32)(x << 16) >> 16) + (w - 1) * 8), (u16)(((s32)(y << 16) >> 16) + 0xC), wp1,
        (u16)(h - 3));

    heap_free(buf);
}

extern u8 tile_shift_merge[];
extern u8 tile_shift_copy_wide[];

void upload_box_frame(struct TextHolder *holder, u32 target, s16 x, s16 y, u8 w, u8 h)
{
    vu32 *dma;
    u8 *src;
    u8 *buf;
    u32 wp1;
    void (*fn)();
    s32 col;

    src = holder->obj->frameTiles;
    wp1 = (u8)(w + 1);
    buf = heap_alloc_raw(1, 0x80, gHeapTagTiles);
    dma = (vu32 *)REG_ADDR_DMA3SAD;

    BOX_DMA_COPY(dma, src + 0x320, buf);
    BOX_DMA_COPY(dma, src + 0x340, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x1C0, buf + 0x40);
    {
        void (*upload)() = (void (*)())(gTileShiftCodeRam + ((u32)tile_shift_upload - (u32)tile_shift_copy));
        u32 left = ((u32)x << 16) >> 16;

        upload(target, buf, left, ((u32)y << 16) >> 16, wp1, 3);
    }

    BOX_DMA_COPY(dma, src + 0x300, buf);
    ((void (*)())gTileShiftCodeRam)(target, buf, ((u32)x << 16) >> 16, (u16)(((y << 16) >> 16) + 8), wp1);

    BOX_DMA_COPY(dma, src + 0x3E0, buf);
    BOX_DMA_COPY(dma, src + 0x400, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x220, buf + 0x40);
    ((void (*)())(gTileShiftCodeRam + (tile_shift_upload - tile_shift_copy)))(
        target, buf, ((u32)x << 16) >> 16, (u16)(((s32)(y << 16) >> 16) + (h - 1) * 8), wp1, 3);

    BOX_DMA_COPY(dma, src + 0x3C0, buf);
    ((void (*)())gTileShiftCodeRam)(target, buf, ((u32)x << 16) >> 16, (u16)(((y << 16) >> 16) + (h - 2) * 8),
                                    wp1);

    BOX_DMA_COPY(dma, src + 0x200, buf);
    BOX_DMA_COPY(dma, src + 0x360, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x380, buf + 0x40);
    fn = (void (*)())(gTileShiftCodeRam + (tile_shift_upload - tile_shift_copy));
    col = (w - 3) * 8;
    fn(target, buf, (u16)(((x << 16) >> 16) + col), ((u32)y << 16) >> 16, wp1, 3);

    BOX_DMA_COPY(dma, src + 0x3A0, buf);
    ((void (*)())gTileShiftCodeRam)(target, buf, (u16)(((s32)(x << 16) >> 16) + (w - 1) * 8),
                                    (u16)(((s32)(y << 16) >> 16) + 8), wp1);

    BOX_DMA_COPY(dma, src + 0x260, buf);
    BOX_DMA_COPY(dma, src + 0x420, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x440, buf + 0x40);
    ((void (*)())(gTileShiftCodeRam + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(
        target, buf, (u16)(((s32)(x << 16) >> 16) + col), (u16)(((y << 16) >> 16) + (h - 1) * 8), wp1, 3);

    BOX_DMA_COPY(dma, src + 0x460, buf);
    ((void (*)())gTileShiftCodeRam)(target, buf, (u16)(((s32)(x << 16) >> 16) + (w - 1) * 8),
                                    (u16)(((s32)(y << 16) >> 16) + (h - 2) * 8), wp1);

    BOX_DMA_COPY(dma, src + 0x280, buf);
    BOX_DMA_COPY(dma, src + 0x2A0, buf + 0x20);
    ((void (*)())(gTileShiftCodeRam + ((u32)tile_shift_copy_wide - (u32)tile_shift_copy)))(
        target, buf, ((u32)x << 16) >> 16, (u16)(((s32)(y << 16) >> 16) + 0x10), wp1, 2,
        (u16)((u32)(h - 3) >> 1));

    BOX_DMA_COPY(dma, src + 0x1C0, buf);
    BOX_DMA_COPY(dma, src + 0x1E0, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x200, buf + 0x40);
    ((void (*)())(gTileShiftCodeRam + ((u32)tile_shift_merge - (u32)tile_shift_copy)))(
        target, buf, (u16)(((s32)(x << 16) >> 16) + 0x18), ((u32)y << 16) >> 16, wp1, 3, (u16)((w - 4) / 3));

    BOX_DMA_COPY(dma, src + 0x220, buf);
    BOX_DMA_COPY(dma, src + 0x240, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x260, buf + 0x40);
    ((void (*)())(gTileShiftCodeRam + (tile_shift_merge - tile_shift_copy)))(
        target, buf, (u16)(((x << 16) >> 16) + 0x18), (u16)(((y << 16) >> 16) + (h - 1) * 8), wp1, 3,
        (u16)((w - 4) / 3));

    BOX_DMA_COPY(dma, src + 0x2C0, buf);
    BOX_DMA_COPY(dma, src + 0x2E0, buf + 0x20);
    ((void (*)())(gTileShiftCodeRam + ((u32)tile_shift_copy_wide - (u32)tile_shift_copy)))(
        target, buf, (u16)(((s32)(x << 16) >> 16) + (w - 1) * 8), (u16)(((s32)(y << 16) >> 16) + 0x10), wp1,
        2, (u16)((u32)(h - 3) >> 1));

    heap_free(buf);
}

void dma_tile_upload(struct TextHolder *holder, u32 target, s16 x, s16 y, u8 w, u8 h)
{
    vu32 *dma;
    u8 *src;
    u8 *buf;
    u32 wp1;

    src = holder->obj->frameTiles;
    wp1 = (u8)(w + 1);
    buf = heap_alloc_raw(1, 0x80, gHeapTagTiles);
    dma = (vu32 *)REG_ADDR_DMA3SAD;

    box_dma_copy(dma, src + 0x480, buf);
    BOX_DMA_COPY(dma, src + 0x4A0, buf + 0x20);
    ((void (*)())(gTileShiftCodeRam + (tile_shift_upload - tile_shift_copy)))(
        target, buf, ((u32)x << 16) >> 16, ((u32)y << 16) >> 16, wp1, 2);

    box_dma_copy(dma, src + 0x4A0, buf);
    box_dma_copy(dma, src + 0x4C0, buf + 0x20);
    ((void (*)())(gTileShiftCodeRam + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(
        target, buf, (u16)((w - 2) * 8 + ((x << 16) >> 16)), ((u32)y << 16) >> 16, wp1, 2);

    ((void (*)())(gTileShiftCodeRam + ((u32)tile_column_copy - (u32)tile_shift_copy)))(
        target, buf, 0x10, ((u32)y << 16) >> 16, wp1, (u16)(w - 3));

    box_dma_copy(dma, src + 0x540, buf);
    box_dma_copy(dma, src + 0x560, buf + 0x20);
    ((void (*)())(gTileShiftCodeRam + (tile_shift_upload - tile_shift_copy)))(
        target, buf, ((u32)x << 16) >> 16, (u16)((h - 1) * 8 + ((y << 16) >> 16)), wp1, 2);

    box_dma_copy(dma, src + 0x560, buf);
    box_dma_copy(dma, src + 0x580, buf + 0x20);
    ((void (*)())(gTileShiftCodeRam + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(
        target, buf, (u16)((w - 2) * 8 + ((s32)(x << 16) >> 16)), (u16)((h - 1) * 8 + ((y << 16) >> 16)), wp1,
        2);

    ((void (*)())(gTileShiftCodeRam + ((u32)tile_column_copy - (u32)tile_shift_copy)))(
        target, buf, 0x10, (u16)((h - 1) * 8 + ((y << 16) >> 16)), wp1, (u16)(w - 3));

    box_dma_copy(dma, src + 0x4E0, buf);
    ((void (*)())(gTileShiftCodeRam + (tile_shift_column - tile_shift_copy)))(
        target, buf, ((u32)x << 16) >> 16, (u16)(((s32)(y << 16) >> 16) + 8), wp1, (u16)(h - 2));

    box_dma_copy(dma, src + 0x520, buf);
    ((void (*)())(gTileShiftCodeRam + ((u32)tile_shift_column - (u32)tile_shift_copy)))(
        target, buf, (u16)(((x << 16) >> 16) + (w - 1) * 8), (u16)(((s32)(y << 16) >> 16) + 8), wp1,
        (u16)(h - 2));

    heap_free(buf);
}

/*
 * Sets up a text box's pointer sprite (OAM bits and offsets) from its flags word (TextSlot.flags): placing
 * mode 0 flips it vertically, mode 1 puts it at tile row `row`; bit 7 flips it horizontally, and
 * the style picks the tile and size: 1 and 3 tile 5, 2 tile 7 (8x16, centred 4 pixels left of `x`),
 * 9 and 11 tile 9, 10 tile 13 (16x16, centred 8 pixels left). Other modes are left alone.
 */
void set_obj_fields(u32 unused0, struct TextSlot *rec, u32 unused2, u32 unused3, u8 row, u16 x, u16 flags)
{
    s32 mode;
    s32 style;
    u32 hflip;

    if ((flags & 0x38) != 0)
    {
        mode = (flags & 0x700) >> 8;
        if (mode <= 1)
        {
            if (mode >= 0)
            {
                rec->ofsX = x;
                hflip = (flags & TEXT_SLOT_HFLIP) >> 7;
                rec->hflip = hflip;
                if (mode == 0)
                {
                    rec->vflip = 1;
                }
                else
                {
                    rec->ofsY = row << 3;
                }
                rec->ofsY -= 8;
                style = TEXT_SLOT_STYLE(flags);
                switch (style)
                {
                case 1:
                case 3:
                    rec->tile = 5;
                    rec->tall = 1;
                    rec->ofsX -= 4;
                    break;
                case 9:
                case 11:
                    rec->tile = 9;
                    rec->size16 = 1;
                    rec->ofsX -= 8;
                    break;
                case 2:
                    rec->tile = 7;
                    rec->tall = 1;
                    rec->ofsX -= 4;
                    break;
                case 10:
                    rec->tile = 13;
                    rec->size16 = 1;
                    rec->ofsX -= 8;
                    break;
                default:
                    break;
                }
            }
        }
    }
}

extern void (*gRectFillRoutinePtr)(u32, u32, u32, u32, u32, u32, u32);

/* The rectangle fills of this file (fill_rect_55, fill_rect_88, fill_rect_clear),
 * inlined: fill the tile rectangle at (x, y), cols x rows tiles, with a pattern. */
static inline void slot_fill_55(s16 x, s16 y, u8 cols, u8 rows, u32 tiles)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                        0x55555555);
}

static inline void slot_fill_88(s16 x, s16 y, u8 cols, u8 rows, u32 tiles)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                        0x88888888);
}

static inline void slot_fill_0(s16 x, s16 y, u8 cols, u8 rows, u32 tiles)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x, y, x + (cols << 3), y + (rows << 3), 0);
}

/* Draws the slot's rectangle of tiles (the fill depends on rect.mode: 1-2 use slot_fill_55, 3 uses
   slot_fill_88, anything else slot_fill_0), copies those tiles to the object's VRAM block, then
   resets the slot's flags, bumps its update count and sets its height from the rectangle's rows. */
void slot_tile_upload_draw_obj_tiles(struct TextHolder *holder, struct TextSlot *slot)
{
    struct TextSlot *printed;
    s32 yInTile;

    switch (TEXT_SLOT_FRAME(slot->flags))
    {
    case 1:
    case 2:
        slot_fill_55(slot->x % 8, slot->y % 8, slot->width, slot->height, slot->buffer);
        break;
    case 3:
        slot_fill_88(slot->x % 8, slot->y % 8, slot->width, slot->height, slot->buffer);
        break;
    default:
        slot_fill_0(slot->x % 8, slot->y % 8, slot->width, slot->height, slot->buffer);
        break;
    }
    dma_copy_or_queue((void *)slot->buffer, (void *)(slot->buffer - holder->obj->bufferOffset),
                      (slot->width + 1) * ((slot->height + 1) << 2) << 3, 0x20, 0);
    printed = slot;
    printed->printer.x = 0;
    yInTile = (printed->y % 8);
    printed->printer.y = yInTile + 9 + (printed->height - 4 <= 5 ? gHeightTable[printed->height - 4] : 3);
    TEXT_FLAGS(&printed->printer)->bit5 = 0;
    printed->printer.text++;
    TEXT_FLAGS(&printed->printer)->bit0 = 0;
    TEXT_FLAGS(&printed->printer)->bit1 = 0;
    TEXT_FLAGS(&printed->printer)->align = 0;
    TEXT_FLAGS(&printed->printer)->bit4 = 1;
}

struct TextPair
{
    u8 filler0[0xC];
    void *unkC;
};

#define PARTY_HERO_COUNT 2

extern u32 (*gVarBitsDecodeFn)(u32 *pc, s16 *bits, u32 count);
extern void (*gMemRoutines)(u32 a, void *b, u32 c);
extern u8 gTagTextState[];
extern u8 gFlagBlockTag[];
extern u8 gVarBlockTag[];

extern u8 gTagSlots[];
extern u32 gDecPowers[];

/* Allocates the entries of a slot table, clears them and gives each its own sprite and no slot object
   (objIndex 0xFF). Returns table. */
void *init_slot_table(struct SlotTable *table)
{
    struct SlotEntry *entry;
    int next;
    u32 slotMask;
    u16 count;
    u32 v;
    struct Sprite *obj;

    entry = (table->entries = heap_alloc_raw(1, 0x40, gTagSlots));
    gMemRoutines(0, entry, 0x40);
    find_or_alloc_obj_slots(7, 0x8001, 1, 0, 0, &slotMask, 0xF);
    count = SLOT_TABLE_COUNT;
    do
    {
        entry->objIndex = 0xFF;
        obj = create_obj_de4(0, 0x8004, 1, -1, -1, -1, -1);
        entry->obj = obj;
        v = 0;
        obj->priority.byte = 0;
        obj_load_record(obj, 0, -1, NULL, v);
        next = (count << 16) + 0xFFFF0000;
        v = next;
        entry++;
        count = v >> 16;
    } while ((s32)v > 0);
    return table;
}

/* Takes the first free one of the table's 4 sprite slots: loads animation record `record` into its
 * sprite and places it at (x, y), following slot object objIndex when `follow` is set, for
 * `lifetime` frames (0: until cleared). Returns the slot's index, or 0xFF when all are in use. */
u8 claim_table_slot(table, objIndex, record, follow, x, y, lifetime)
struct SlotTable *table;
u8 objIndex;
u8 record;
u8 follow;
u16 x;
u16 y;
u8 lifetime;
{
    struct SlotEntry *entry;
    struct Sprite *obj;
    s16 i;

    i = 0;
    entry = table->entries;
    for (; i < SLOT_TABLE_COUNT; i++, entry++)
    {
        if (entry->inUse == 0)
        {
            obj = entry->obj;
            obj_load_record(obj, record, -1, NULL, 0);
            entry->objIndex = objIndex;
            entry->follow = follow;
            entry->baseX = x;
            entry->baseY = y;
            entry->offsetX = 0;
            entry->offsetY = 0;
            entry->lifetime = lifetime;
            entry->inUse = 1;
            obj->priority.bits.prio3 = 1;
            obj->priority.bits.prio2 = 1;
            obj->priority.bits.prio1 = 1;
            obj->priority.bits.prio0 = 1;
            obj->depth = 0;
            sprite_update_cd0(obj);
            return i;
        }
    }
    return 0xFF;
}

/* Measures a text run without drawing it: walks the string, advancing the printer over each glyph
   (its width from the font's glyph header, scaled by the text flags), spaces and escape codes, and
   starts a new line at a line break. Returns the box size: height in the low 16 bits, width in the
   high 16 bits. A break code (0x11 with bit 1 set) ends a line and returns to the start when `mode`
   has that bit set, and is skipped otherwise. */
u32 layout_text_run(struct TextPrinter printer, u32 mode)
{
    u32 *glyphs;
    u8 glyphHeader;
    u8 ch;
    u8 ctrlCode;
    u8 ctrlByte;
    u32 glyphH;
    u32 lineHeight;
    u32 maxRight;
    u32 maxBottom;
    u32 boxW;
    u32 boxH;
    u8 lineStartX;
    u8 lineStartY;
    u8 *savedText;

    if (printer.text == NULL)
        return 0;
    savedText = NULL;
    maxBottom = 0;
    maxRight = 0;
    boxH = 0;
    boxW = 0;
    lineHeight = (**(u32 **)printer.font & 0xF) << 2;
    printer.y = 0x20;
    lineStartX = printer.x;
    lineStartY = printer.y;
    TEXT_FLAGS(&printer)->bit5 = 1;
    ch = *printer.text;
    for (;;)
    {
        if (maxRight < printer.x)
            maxRight = printer.x;
        if (!TEXT_FLAGS(&printer)->bit5)
        {
            printer.x = 0;
            printer.y += ((struct TextSpacing *)&printer.unk10)->lineGap + lineHeight;
            lineHeight = (**(u32 **)printer.font & 0xF) << 2;
            TEXT_FLAGS(&printer)->bit5 = 1;
        }
        if (maxBottom < printer.y + lineHeight)
            maxBottom = printer.y + lineHeight;
        if (ch == 0)
        {
            maxBottom -= 0x20;
            if (boxW < maxRight)
                boxW = maxRight;
            if (boxH < maxBottom)
                boxH = maxBottom;
            return (boxH & 0xFFFF) | (boxW << 16);
        }
        if (ch == 0xFF)
        {
            ctrlByte = printer.text[1];
            if ((ctrlByte & 0xE0) == 0)
                ctrlCode = ctrlByte & 0x1F;
            else
                ctrlCode = 0;
            ch = printer.text[2];
            printer.text = printer.text + 2;
            text_run_command(&printer, 1);
            if (ctrlCode == 0x11 && ch == 1)
            {
                if (ch & mode)
                {
                    printer.x = lineStartX;
                    printer.y = lineStartY;
                    TEXT_FLAGS(&printer)->bit5 = 1;
                    maxBottom -= 0x20;
                    if (boxW < maxRight)
                        boxW = maxRight;
                    if (boxH < maxBottom)
                        boxH = maxBottom;
                    maxBottom = 0;
                    maxRight = 0;
                }
                else
                {
                    ch = 0;
                    continue;
                }
            }
        }
        else
        {
            if (ch == 0x20)
            {
                printer.x += (u32)(*(u16 *)&printer.flags << 22) >> 28;
            }
            else
            {
                if (0xFF - ch <= 5 && ((u32 **)printer.font)[0xFF - ch] != NULL)
                {
                    printer.text = printer.text + 1;
                    glyphs = ((u32 **)printer.font)[0xFF - ch];
                }
                else
                {
                    glyphs = ((u32 **)printer.font)[0];
                }
                glyphHeader = glyphs[0];
                ch = *printer.text;
                glyphH = (glyphHeader & 0xF) << 2;
                if (TEXT_FLAGS(&printer)->bit0)
                    glyphH = (glyphHeader & 0xF) << 3;
                if (lineHeight < glyphH)
                    lineHeight = glyphH;
                printer.x += ((struct TextSpacing *)&printer.unk10)->charGap;
                if (TEXT_FLAGS(&printer)->bit4)
                    printer.x += (((glyphs[(ch >> 3) + 1] >> ((ch & 7) * 4)) & 0xF) + 1)
                                 << TEXT_FLAGS(&printer)->bit1;
                else
                    printer.x += ((glyphHeader >> 2) & 0xFC) << TEXT_FLAGS(&printer)->bit1;
            }
            printer.text = printer.text + 1;
        }
        if (savedText != NULL && *printer.text == 0)
            printer.text = savedText;
        ch = *printer.text;
    }
}

struct TextStream
{
    u8 filler0[8];
    u8 *cursor; /* the next byte of the text */
};

/* The text window's insert state (gTextInsertState, 0x34 bytes, text_state_alloc). */
struct TextStreamState
{
    u32 *number;       /* the value TEXT_CODE_NUMBER and TEXT_CODE_NUMBER_WIDTH print */
    u16 *itemId;       /* the item TEXT_CODE_ITEM_NAME prints */
    u8 filler8[4];
    u32 returnCursor;  /* where the text goes on after the inserted string; 0: none */
    u8 insert[0x24];   /* the inserted string, ended by 0xFF, TEXT_CODE_RETURN */
};

/* Text control codes text_stream_step handles. Codes above TEXT_CODE_RETURN take one argument byte. */
#define TEXT_CODE_RETURN 0x0A       /* end of an inserted string: go back to the text */
#define TEXT_CODE_ITEM_NAME 0x0E    /* insert the name of item *itemId */
#define TEXT_CODE_NUMBER 0x0F       /* insert *number, unpadded */
#define TEXT_CODE_NUMBER_WIDTH 0x10 /* insert *number right-aligned in (argument) digits */

/* The text window's control-code hook (text_set_control_handler). `code` is the byte the window has just read;
 * codes above TEXT_CODE_RETURN take one argument byte, which is skipped. The insert codes save the
 * cursor and point it at the inserted string (an item name or a number) instead; the
 * TEXT_CODE_RETURN at that string's end goes back to the saved cursor. Nothing when `advance` is 0. */
void text_stream_step(struct TextStream *st, u32 advance)
{
    u8 *p;
    u8 code;
    u8 arg;
    struct TextStreamState *state;

    p = st->cursor;
    code = p[-1];
    arg = *p;
    if (advance == 0)
    {
        return;
    }
    if (code > TEXT_CODE_RETURN)
    {
        st->cursor = p + 1;
    }
    switch (code)
    {
    case TEXT_CODE_ITEM_NAME:
        state = gTextInsertState;
        state->returnCursor = (u32)st->cursor;
        st->cursor = text_copy_entry(state->insert, *state->itemId);
        break;
    case TEXT_CODE_NUMBER:
        state = gTextInsertState;
        state->returnCursor = (u32)st->cursor;
        st->cursor = format_decimal(state->insert, 0, *state->number);
        break;
    case TEXT_CODE_NUMBER_WIDTH:
        state = gTextInsertState;
        state->returnCursor = (u32)st->cursor;
        st->cursor = format_decimal(state->insert, arg, *state->number);
        break;
    case TEXT_CODE_RETURN:
        state = gTextInsertState;
        if (state->returnCursor != 0)
        {
            st->cursor = (u8 *)state->returnCursor;
            state->returnCursor = 0;
        }
        break;
    }
}

void *format_decimal(void *dst, u16 width, s32 value)
{
    s16 pad = width;
    u8 *p = dst;
    u32 negLater = FALSE;
    u32 started;
    u32 i;
    u16 first;
    u16 digit;
    u32 pow;

    if (value < 0)
    {
        if (pad != 0)
        {
            negLater = TRUE;
        }
        else
        {
            *(u8 *)dst = '-';
            p = dst + 1;
        }
        value = -value;
    }
    value %= 1000000;
    started = FALSE;
    first = pad ? 6 - pad : 0;
    for (i = first; (u16)i < 6; i = ((i << 16) + 0x10000) >> 16)
    {
        digit = 0;
        pow = gDecPowers[(s16)i];
        if ((u16)i == 5)
            started = TRUE;
        while (value >= pow)
        {
            value -= pow;
            digit++;
        }
        if (digit != 0 || started)
        {
            *p = digit + '0';
            started = TRUE;
            p++;
        }
        else
        {
            *p = ' ';
            if (pad != 0)
                p++;
        }
    }
    p[0] = 0xFF;
    p[1] = '\n';
    p[2] = 0;
    if (negLater)
    {
        do
        {
            p--;
            if (p == dst)
                break;
        } while (*p != ' ');
        *p = '-';
    }
    return dst;
}

/* Copies the name of item idx, in the language set in gSys[0x8C0], to dst and ends it with 0xFF, 0x0A
 * and 0. Returns dst. An item record is 16 bytes in gItemTable; at +0xC it holds the pointers to the
 * name in each language. */
char *text_copy_entry(char *dst, u16 idx)
{
    u8 *src;
    u8 *out;

    src = gItemTable[idx & 0xFF].names[gSys.lang][0];
    out = dst;
    while (*src != 0)
    {
        *out = *src;
        src++;
        out++;
    }
    *out = 0xFF;
    out[1] = 0x0A;
    out[2] = 0;
    return dst;
}

/* Frees the text window's insert state (gTextInsertState, see text_state_alloc) if it exists, and clears
 * the pointer. */
void text_state_free(void)
{
    if (gTextInsertState != NULL)
    {
        heap_free(gTextInsertState);
        gTextInsertState = NULL;
    }
}

/* Allocates the text window's insert state (gTextInsertState, a struct TextStreamState) and clears it. */
void text_state_alloc(void)
{
    void **statePtr = &gTextInsertState;
    void *state = heap_alloc_raw(1, sizeof(struct TextStreamState), gTagTextState);

    *statePtr = state;
    gMemRoutines(0, state, sizeof(struct TextStreamState));
}

/* Closes the text window: frees the engine block, the text box state (gTextBoxState) and the insert state. */
void text_window_close(void)
{
    free_engine_block();
    if (gTextBoxState != NULL)
    {
        heap_free(gTextBoxState);
        gTextBoxState = NULL;
    }
    text_state_free();
}

extern u8 gTagWindow[];
extern u8 gTagWindowBuf[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

struct WindowData
{
    u8 filler0[0x1C];
    u8 *unk1C;
};

/* Opens the text window: loads the engine block, hooks the control-code handler, allocates the
 * window's text box state (gTextBoxState) and text state, then unpacks the window's graphics
 * (gRamDecompressRoutine is the RAM copy of the decompressor) into a temporary buffer and DMAs them to
 * VRAM at 0x06010000. */
void text_window_open(void)
{
    u8 **boxSlot;
    void *box;
    struct WindowData *windowData;
    u8 *gfxRecord;
    u32 bufSize;
    u8 *gfxBuf;
    vu32 *dma3;

    load_engine_block();
    text_set_control_handler(text_stream_step);
    boxSlot = (u8 **)&gTextBoxState;
    box = heap_alloc_raw(1, 0x34, gTagWindow);
    *boxSlot = box;
    gMemRoutines(0, box, 0x34);
    text_state_alloc();
    windowData = (struct WindowData *)gWindowData;
    gfxRecord = windowData->unk1C;
    gfxRecord = gfxRecord + *(u32 *)(gfxRecord + 0xC);
    bufSize = read_varlen_plus1(gfxRecord);
    gfxBuf = heap_alloc_raw(1, bufSize, gTagWindowBuf);
    gRamDecompressRoutine(gfxRecord, gfxBuf);
    dma3 = (vu32 *)REG_ADDR_DMA3SAD;
    dma3[0] = (u32)gfxBuf;
    dma3[1] = 0x06010000;
    dma3[2] = 0x840000A0;
    dma3[2];
    heap_free(gfxBuf);
}

/* Moves slot idx's sprite to its base position plus the camera offset it follows, and sets its
 * draw order: 0x7FFF - y, so lower sprites are drawn in front. */
void update_slot_bounds(struct SlotTable *table, u8 idx)
{
    struct SlotEntry *entry = &table->entries[idx];
    struct Sprite *obj = entry->obj;
    u32 y;

    obj->x = entry->baseX + entry->offsetX;
    y = entry->offsetY;
    entry = (struct SlotEntry *)(u32)entry->baseY;
    y += (u32)entry;
    obj->y = y;
    obj->depth = 0x7FFF - y;
}

/* Counts down the lifetime of slot idx. Returns 0 if the slot is not in use, 1 while it is still counting down
 * (or has no lifetime, 0 = until cleared). When the lifetime runs out, releases the slot's sprite and marks the
 * slot unused. */
u32 slot_countdown(struct SlotTable *table, u32 idx)
{
    struct SlotEntry *entry = &table->entries[(u8)idx];
    u8 framesLeft;
    struct SlotEntry *slot;

    if (entry->inUse == 0)
    {
        return 0;
    }
    if (entry->lifetime == 0)
    {
        return 1;
    }
    framesLeft = --entry->lifetime;
    if (framesLeft != 0)
    {
        return 1;
    }
    slot = &table->entries[(u8)idx];
    obj_release_slots(slot->obj);
    slot->inUse = framesLeft;
    return 0;
}

/* Frees slot entry `idx` of a slot table: releases its sprite and marks the entry unused. */
void slot_obj_clear(struct SlotTable *table, u8 idx)
{
    struct SlotEntry *entry = &table->entries[idx];

    obj_release_slots(entry->obj);
    entry->inUse = 0;
}

/* Frees the block that *slot points to. When bit 0 of flags is set, the slot's own block is freed too. */
void free_ptr_pair(void **slot, u32 flags)
{
    heap_free(*slot);
    if (flags & 1)
    {
        heap_free_b(slot);
    }
}

/* Returns the tile index (32 bytes each) of a text buffer address: its offset from the screen block
 * picked by bits 2-3 (the character base block) of the shadow BGxCNT that TextObj.bgCnt points at. Used by fill_tile_map_rect. */
u32 slot_column(struct TextHolder *holder, u32 addr)
{
    u16 *block = holder->obj->bgCnt;

    return ((addr - ((0xC & *block) << 12)) << 16) >> 21;
}

/* Applies a text sound mode to the sound at index `sound` of gTextModeTable (index 0 means none).
 * Mode 0 stops its song, mode 1 sets its slot to -1, mode 2 does both, and also sets the slot
 * 7 entries further on (the second voice of the pair). */
void text_mode_update(u32 unused, u32 sound, u32 mode)
{
    u16 index;
    u16 modeValue;

    index = sound;
    modeValue = mode;
    switch (modeValue)
    {
    case 0:
        if (index != 0)
        {
            sound_stop_song(gTextModeTable[index]);
        }
        break;
    case 1:
        if (index != 0)
        {
            set_slot_value(gTextModeTable[index], -1);
        }
        break;
    case 2:
        if (index != 0)
        {
            sound_stop_song(gTextModeTable[index]);
            set_slot_value(gTextModeTable[index + 7], -1);
        }
        break;
    }
}

/* Fills a rectangle of the text object's tile map (32 tiles a row) with consecutive tile
 * numbers. The first tile takes the palette of the text's slot and the column of the slot's
 * tile buffer; x, y, width and height are in pixels and become
 * 8x8 tile units. */
void fill_tile_map_rect(struct TextHolder *holder, struct TextSlot *slot, u16 x, u16 y, u8 width, u8 height)
{
    u16 tile;
    u16 row;
    u16 col;

    tile = (holder->obj->palette << 12) | slot_column(holder, slot->buffer - holder->obj->bufferOffset);
    x >>= 3;
    y >>= 3;
    width += x;
    height += y;
    for (row = y; row < height; row++)
    {
        for (col = x; col < width; col++)
            holder->obj->tileMap[row * 32 + col] = tile++;
    }
}

/* Recomputes the window at state+0x30 (start) and state+0x32 (length), in 32-unit cells, from
 * the base, the step per entry (times the entry count from state+0x38 + 1), the end base and the
 * scale. When the window was already set, it keeps the union of the old and the new extent. */
void text_window_extent_set(void *unused, u8 *state, s16 base, s16 step, s16 end, s16 scale)
{
    u16 oldStart = *(u16 *)(state + 0x30);
    u16 oldLength = *(u16 *)(state + 0x32);
    s32 count = state[0x38] + 1;
    s32 offset = step * count;
    s32 start = (base + offset) << 5;
    s32 length;

    *(u16 *)(state + 0x30) = start;
    count *= scale;
    length = (end + count) * 32 - start;
    *(u16 *)(state + 0x32) = length;
    if (oldLength != 0)
    {
        if (oldStart < (u16)start)
        {
            *(u16 *)(state + 0x32) = length + (start - oldStart);
            *(u16 *)(state + 0x30) = oldStart;
        }
        else
        {
            *(u16 *)(state + 0x32) = oldLength + (oldStart - start);
        }
    }
}

/* Fills a cols x rows block of tiles at (x, y) in tile buffer tiles with palette index 8 (0x88888888), through the
   rect-fill routine. The rectangle is inset by 8 pixels from its corner, and the last row and column are 8 pixels per tile apart. */
void fill_rect_88(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                        0x88888888);
}

/* Fills the tile rectangle at (x, y), cols x rows tiles, with the 0x55 pattern.
 * Calls through gRectFillRoutinePtr, the RAM copy of rect_fill_routine. */
void fill_rect_55_copy(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                        0x55555555);
}

/* Fills a cols x rows rectangle of 8-pixel tiles at (x, y) with pattern 0x55, through the rect fill
 * routine pointer gRectFillRoutinePtr (it takes the start and the far corner). */
void fill_rect_55(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x + 8, y + 8, x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8,
                        0x55555555);
}

/* Clears a cols x rows rectangle of 8-pixel tiles at (x, y) in tile buffer tiles (pattern 0), through the
   RAM rect fill routine gRectFillRoutinePtr: it takes the start and the far corner. */
void fill_rect_clear(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), x, y, x + (cols << 3), y + (rows << 3), 0);
}

/* Fills a cols x rows block of tiles from the origin (0, 0) of tile buffer tiles with pattern,
 * through the RAM rect fill routine gRectFillRoutinePtr. Unlike the fill_rect_* helpers, the rectangle is
 * not inset and the far corner is cols/rows tiles of 8 pixels from the origin. */
void fill_rect_origin_pattern(u32 unused0, u32 tiles, u32 unused2, u32 unused3, u8 cols, u8 rows, u32 pattern)
{
    gRectFillRoutinePtr(tiles, (u8)(cols + 1), 0, 0, cols << 3, rows << 3, pattern);
}

/* Reads the 32-bit word at p. Used where the address is only known at run time (e.g. a value stored in an
 * object). */
u32 load_u32(u32 *p)
{
    return *p;
}

/* Sets up a text printer for the text run in data, with the font group from the text object
   (its fontGroup), and returns the run's size packed as layout_text_run does. */
u32 text_run_layout(struct TextHolder *holder, void *data, u32 mode)
{
    struct TextPrinter voice[2];

    text_printer_setup(&voice[0], NULL, 0x20, 0, 0, 0, 0, 6, 1, holder->obj->fontGroup);
    text_set_string(&voice[0], 0, 0, data);
    memcpy(&voice[1], &voice[0], 0x14);
    return layout_text_run(voice[1], mode);
}

/* Returns the first two bytes of the current language's entry in table (indexed by gSys[0x8C0],
 * the language): the first byte in bits 16-23, which callers read as a width (`>> 16`), and the
 * second in bits 0-7. unused0 is not read. */
u32 lang_table_pair(struct TextHolder *unused, u8 **table)
{
    u8 *entry = table[gSys.lang];

    return (entry[0] << 16) | entry[1];
}

/* If text box k is open: lets its text go on when it is paused, else makes it skip one more of its next
   pauses. */
void bump_record(struct TextHolder *holder, u16 k)
{
    struct TextObj *table;
    s32 flags;
    struct TextSlot *slot;

    table = holder->obj;
    flags = table->visibleSlots >> k;
    if ((((u8)flags ^ 1) & 1) != 0)
        return;
    slot = &table->slots[k];
    if (slot->paused)
        slot->paused = 0;
    else
        slot->skipPauses++;
}

struct FreeDesc
{
    struct FreeDesc *next;
    u32 start;
    u32 size;
};

struct FreeListState
{
    struct FreeDesc *unk0;
    struct FreeDesc *unk4;
    struct FreeDesc *unk8;
    struct FreeDesc *unkC;
};

/* Frees the block that starts at blockStart: it moves from the used list (st->unk0) to the free list (st->unk4), which is
   sorted by start address, and merges it with a free neighbour before or after it. Descriptors absorbed by a merge go back
   to the spare pool (st->unk8). A block that isn't in the used list never returns. */
void free_list_move(struct FreeListState *st, u32 blockStart)
{
    struct FreeDesc *prev;
    struct FreeDesc *head;
    struct FreeDesc *cur;
    u32 size;
    u32 start;

    prev = NULL;
    head = st->unk0;
    while (head != NULL)
    {
        start = head->start;
        if (start == blockStart)
        {
            break;
        }
        prev = head;
        head = head->next;
    }
    if (head == NULL)
    {
        while (1)
        {
        }
    }
    if (prev != NULL)
    {
        prev->next = head->next;
    }
    else
    {
        st->unk0 = head->next;
    }
    prev = NULL;
    cur = st->unk4;
    while (cur != NULL && cur->start <= blockStart)
    {
        prev = cur;
        cur = cur->next;
    }
    if (prev != NULL)
    {
        prev->next = head;
    }
    else
    {
        st->unk4 = head;
    }
    head->next = cur;
    if (cur != NULL)
    {
        size = head->size;
        if (start + size == cur->start)
        {
            head->size = size + cur->size;
            head->next = cur->next;
            cur->next = st->unk8;
            st->unk8 = cur;
        }
    }
    if (prev != NULL)
    {
        if (prev->start + prev->size == start)
        {
            prev->size = prev->size + head->size;
            prev->next = head->next;
            head->next = st->unk8;
            st->unk8 = head;
        }
    }
}

/*
 * Allocates a block of `wanted` bytes from the free list (st->unk4). An exact-size free block is
 * moved to the used list (st->unk0) and returned at once. Otherwise the first larger free block
 * is split: the block is taken from its end and a descriptor from the spare pool (st->unk8)
 * records it as used. Returns the block's start, or 0 when nothing fits.
 */
u32 free_list_alloc(struct FreeListState *st, u32 wanted)
{
    struct FreeDesc *best;
    struct FreeDesc *prev;
    struct FreeDesc *cur;
    u32 blockSize;

    if (st->unk8 == NULL)
        return 0;
    best = NULL;
    prev = NULL;
    cur = st->unk4;
    while (cur != NULL)
    {
        blockSize = cur->size;
        if (blockSize > wanted)
        {
            if (best == NULL)
                best = cur;
        }
        else if (blockSize == wanted)
        {
            if (prev != NULL)
                prev->next = cur->next;
            else
                st->unk4 = cur->next;
            cur->next = st->unk0;
            st->unk0 = cur;
            return cur->start;
        }
        prev = cur;
        cur = cur->next;
    }
    if (best != NULL)
    {
        cur = st->unk8;
        cur->size = wanted;
        best->size -= wanted;
        cur->start = best->start + best->size;
        st->unk8 = cur->next;
        cur->next = st->unk0;
        st->unk0 = cur;
        return cur->start;
    }
    return 0;
}

void free_text_pair(struct TextPair *pair, u32 flags)
{
    /* Frees the pair's buffer, then the pair itself when bit 0 of flags is set. */
    if (pair->unkC != NULL)
    {
        heap_free(pair->unkC);
        pair->unkC = NULL;
    }
    if (flags & 1)
    {
        heap_free_b(pair);
    }
}

extern u8 gRecordChainTag[];

/* Sets up a free list over a new heap array of `count` descriptors: the first one holds the region
   [start, start + size), and the others are chained up as spare descriptors. Leaves the list empty when
   size or count is 0. */
struct FreeListState *build_record_chain(struct FreeListState *state, u32 start, u32 size, u32 count)
{
    struct FreeDesc *desc;
    u32 bytes;

    state->unkC = NULL;
    state->unk0 = NULL;
    if (size != 0 && count != 0)
    {
        bytes = count * sizeof(struct FreeDesc);
        state->unkC = heap_alloc_raw(1, bytes, gRecordChainTag);
        gMemRoutines(0, state->unkC, bytes);
        state->unk4 = state->unkC;
        state->unkC->next = NULL;
        state->unkC->start = start;
        state->unkC->size = size;
        count--;
        if (count == 0)
        {
            state->unk8 = NULL;
        }
        else
        {
            count--;
            desc = &state->unkC[count];
            state->unk8 = desc;
            while (count != 0)
            {
                count--;
                desc->next = &state->unkC[count];
                desc = desc->next;
            }
            desc->next = NULL;
        }
    }
    return state;
}

/* Angle of the vector (x, y) in 16-bit units (0x10000 is a full turn), plus 0x5000 as arc_tan2's
   result is offset. Both components are shifted down until they fit in 15 bits (keeping their signs),
   so arc_tan2 gets 16-bit values. */
u16 angle_of_vector16(s32 x, s32 y)
{
    s32 absX;
    s32 absY;
    s32 negX;
    s32 negY;

    absX = x;
    if (absX < 0)
    {
        negX = 1;
        absX = -absX;
    }
    else
    {
        negX = 0;
    }
    absY = y;
    if (absY < 0)
    {
        negY = 1;
        absY = -absY;
    }
    else
    {
        negY = 0;
    }
    while (((absX | absY) & 0xFFFF8000) != 0)
    {
        absX >>= 1;
        absY >>= 1;
    }
    if (negX)
    {
        absX = -absX;
    }
    if (negY)
    {
        absY = -absY;
    }
    return (arc_tan2((s16)absX, (s16)absY) + 0x5000);
}

/* Sets bit `bitIndex` in one of party member `slot`'s bit fields: `field` 0 is the 6-bit field in its
 * byte 7 (bits 2-7), 1 the one in its byte 8 (bits 0-5), 2 the one in its halfword at 8 (bits 6-11). */
void party_field_bit_set(s16 slot, s16 field, u16 bitIndex)
{
    struct
    {
        u8 unused[7];
        u8 low : 2;
        u8 first : 6;
        u16 second : 6;
        u16 third : 6;
    } *record;

    record = (void *)&gParty->bros[slot];
    switch (field)
    {
    case 0:
    {
        u32 bits = ((u8 *)record)[7];
        u32 high = (bits >> 2) | (1 << (s16)bitIndex);
        s32 value;
        high <<= 2;
        value = 3;
        value &= bits;
        value |= high;
        ((u8 *)record)[7] = value;
        break;
    }
    case 1:
        record->second |= 1 << (s16)bitIndex;
        break;
    case 2:
        record->third |= 1 << (s16)bitIndex;
        break;
    }
}

/* Clears bit `bitIndex` in one of party member `slot`'s bit fields, the counterpart of
 * party_field_bit_set: `field` 0 is the 6-bit field in its byte 7 (bits 2-7), 1 the one in its
 * byte 8 (bits 0-5), 2 the one in its halfword at 8 (bits 6-11). */
void party_field_bit_clear(s16 slot, s16 field, u16 bitIndex)
{
    struct
    {
        u8 unused[7];
        u8 low : 2;
        u8 first : 6;
        u16 second : 6;
        u16 third : 6;
    } *record;

    record = (void *)&gParty->bros[slot];
    switch (field)
    {
    case 0:
    {
        u32 bits = ((u8 *)record)[7];
        u32 high = (bits >> 2) & ~(1 << (s16)bitIndex);
        s32 value;
        high <<= 2;
        value = 3;
        value &= bits;
        value |= high;
        ((u8 *)record)[7] = value;
        break;
    }
    case 1:
        record->second &= ~(1 << (s16)bitIndex);
        break;
    case 2:
        record->third &= ~(1 << (s16)bitIndex);
        break;
    }
}

/* Decodes the command at the thread's pc: its opcode goes to thread->command, its arguments to out. The
 * opcode's entries in the command tables give the argument count, the bit width of each argument (0x80: a
 * 4-byte literal) and whether it's signed. Arguments whose bit is set in the mask are variable ids,
 * replaced by the variable's value (get_var). Returns the new pc. */
u32 decode_stream_run(struct ScriptThread *thread, u32 *out, struct GameVars *unused, u32 *vars,
                      u32 *localFlags, u32 *threadFlags)
{
    struct ScriptThread *stream;
    s16 bits;
    u8 *p;
    u8 op;
    u8 count;
    u32 mask;
    u8 *widths;
    u8 *signs;
    s16 i;
    s32 v;

    stream = thread;
    bits = 8;
    p = (u8 *)stream->pc;
    if (p != NULL)
    {
        stream->cmdStart = (u32)p;
        op = *p;
        stream->command = op;
        stream->pc = (u32)(p + 1);
        count = gSaveData->cmdArgCount[stream->command];
        if (count != 0)
        {
            mask = gVarBitsDecodeFn(&stream->pc, &bits, count);
        }
        if (gSaveData->cmdHasExtraArg[stream->command] != 0)
        {
            *out++ = gVarBitsDecodeFn(&stream->pc, &bits, 13);
        }
        if (count != 0)
        {
            u16 first = gSaveData->cmdFirstArg[stream->command];

            widths = gSaveData->cmdArgWidth + first;
            signs = gSaveData->cmdArgSigned + first;
            for (i = 0; i < count; i++)
            {
                if ((*widths & 0x80) == 0)
                {
                    v = gVarBitsDecodeFn(&stream->pc, &bits, *widths);
                    *out = v;
                    if ((1 << i) & mask)
                    {
                        *out = get_var(vars, thread->vars, localFlags, threadFlags, v);
                    }
                    else if (*signs == 1 && ((v >> (*widths - 1)) & 1))
                    {
                        *out = v | (-1 << *widths);
                    }
                }
                else
                {
                    if (bits != 8)
                    {
                        stream->pc++;
                    }
                    *out = *(u8 *)stream->pc++;
                    *out |= *(u8 *)stream->pc++ << 8;
                    *out |= *(u8 *)stream->pc++ << 16;
                    *out |= *(u8 *)stream->pc++ << 24;
                    bits = 8;
                }
                widths++;
                signs++;
                out++;
            }
        }
        if (bits != 8)
        {
            stream->pc++;
        }
    }
    return stream->pc;
}

/* Reads flag `flag` (0 or 1). Flags 0-0x1B5F are the game's (gSaveData->flags), 0x1B60-0x1B7F the 32 bits at
 * localFlags, 0x1B80-0x1B8F the 16 at threadFlags, or the ones after the 32 when that is NULL. Anything
 * above reads as 0. */
u8 test_flag(u32 *localFlags, u32 *threadFlags, u16 flag)
{
    u32 *word;
    u32 bit;

    if (flag <= 0x1B5F)
    {
        bit = flag & 0x1F;
        flag = (gSaveData->flags[flag >> 5] >> bit) & 1;
    }
    else if (flag <= 0x1B7F)
    {
        flag = flag - 0x1B60;
        bit = flag & 0x1F;
        flag = (localFlags[flag >> 5] >> bit) & 1;
    }
    else if (flag <= 0x1B8F)
    {
        if (threadFlags != NULL)
        {
            flag = flag - 0x1B80;
            bit = flag & 0x1F;
            flag = (threadFlags[flag >> 5] >> bit) & 1;
        }
        else
        {
            flag = flag - 0x1B60;
            bit = flag & 0x1F;
            flag = (localFlags[flag >> 5] >> bit) & 1;
        }
    }
    else
    {
        return 0;
    }
    return flag;
}

/* Sets flag `flag` to value & 1; see test_flag for what the ids mean. */
void set_flag(u32 *localFlags, u32 *threadFlags, u16 flag, u8 value)
{
    u32 *word;
    u32 bit;

    if (flag <= 0x1B5F)
    {
        word = &gSaveData->flags[flag >> 5];
    }
    else if (flag <= 0x1B7F)
    {
        flag = flag - 0x1B60;
        word = &localFlags[flag >> 5];
    }
    else
    {
        if (flag > 0x1B8F)
        {
            return;
        }
        if (threadFlags != NULL)
        {
            flag = flag - 0x1B80;
            word = &threadFlags[flag >> 5];
        }
        else
        {
            flag = flag - 0x1B60;
            word = &localFlags[flag >> 5];
        }
    }
    bit = flag & 0x1F;
    *word = (*word & ~(1 << bit)) | ((value & 1) << bit);
}

/* Returns game variable `id`: ids 0x1B90-0x1CB7 are bytes in vars8, 0x1CB8-0x1CD7 bytes in
   vars8b, 0x1CD8-0x1D17 halfwords in vars16; any other id reads as 0. */
u16 read_var(u16 id)
{
    u32 value;

    if (id <= 0x1CB7)
    {
        id = id - 0x1B90;
        value = gSaveData->vars8[id];
    }
    else if (id <= 0x1CD7)
    {
        id = id - 0x1CB8;
        value = gSaveData->roomVars8[id];
    }
    else if (id <= 0x1D17)
    {
        id = id - 0x1CD8;
        value = gSaveData->vars16[id];
    }
    else
    {
        value = 0;
    }
    return value;
}

/* Sets game variable `id` to `value`. Ids 0x1B90-0x1CB7 are bytes in vars8, 0x1CB8-0x1CD7 bytes in
   vars8b, and 0x1CD8-0x1D17 halfwords in vars16; ids outside those ranges are ignored. */
void write_var(u16 id, u16 value)
{
    if (id <= 0x1CB7)
    {
        id = id - 0x1B90;
        gSaveData->vars8[id] = value;
    }
    else if (id <= 0x1CD7)
    {
        id = id - 0x1CB8;
        gSaveData->roomVars8[id] = value;
    }
    else if (id <= 0x1D17)
    {
        id = id - 0x1CD8;
        gSaveData->vars16[id] = value;
    }
}

/* Frees the variable-block routine buffer that alloc_var_block put on the heap. */
void free_var_block(void)
{
    heap_free(gVarBitsDecodeFn);
}

/* Allocates the variable-block routine in the heap and copies it there from ROM: the code runs from
   var_block_routine up to tile_shift_copy. The buffer's pointer is stored in gVarBitsDecodeFn. */
void alloc_var_block(void)
{
    void **dst = (void **)&gVarBitsDecodeFn;
    u8 *routine;
    void *block;
    u32 size;

    size = (u32)tile_shift_copy;
    routine = var_block_routine;
    size -= (u32)routine;
    block = heap_alloc_raw(0, size, gVarBlockTag);
    *dst = block;
    cpu_set(routine, block, (size & 0x3FFFFF) >> 1);
}

/* Counts down game variable `id`, one of the u16 ones (0x1CD8-0x1D17); it stays at 0 once it's there.
 * Returns the new value, or 0 for an id above. */
u32 save_counter_countdown(u16 id)
{
    u16 *counter;
    struct GameVars *save;
    u8 *vars;
    u32 offset;
    u16 value;

    if (id <= 0x1D17)
    {
        u16 index = id - 0x1CD8;

        save = gSaveData;
        offset = index * 2;
        vars = (u8 *)save->vars16;
        counter = (u16 *)(vars + offset);
        value = *counter;
        if (value != 0)
        {
            value--;
        }
        *counter = value;
        return value;
    }
    return 0;
}

/* Adds 1 to game variable `id`, one of the u16 ones (0x1CD8-0x1D17), and returns the new value. A counter
 * stops at 0xFFFF. Ids above return 0. */
u32 inc_counter(u16 id)
{
    u16 index;
    u16 *counter;
    struct GameVars *save;
    u8 *vars;
    u32 offset;
    u16 value;

    if (id <= 0x1D17)
    {
        index = id - 0x1CD8;
        save = gSaveData;
        offset = index * 2;
        vars = (u8 *)save->vars16;
        counter = (u16 *)(vars + offset);
        value = *counter;
        if (value <= 0xFFFE)
        {
            value = value + 1;
        }
        *counter = value;
        return value;
    }
    return 0;
}

/* Stores value in script variable `index`: 0-15 are the thread's, 16-52 the ones of the script's state,
   53-60 the first words of the save block. */
void set_word_slot(u32 *vars, u32 *threadVars, s16 index, u32 value)
{
    if (index <= 15)
    {
        threadVars[index] = value;
    }
    else if (index <= 52)
    {
        vars[index - 16] = value;
    }
    else
    {
        gSaveData->words[index - 53] = value;
    }
}

/* Reads script variable `index`, the counterpart of set_word_slot. */
u32 get_word_slot(u32 *vars, u32 *threadVars, s16 index)
{
    u32 value;

    if (index <= 15)
    {
        value = threadVars[index];
    }
    else if (index > 52)
    {
        value = gSaveData->words[index - 53];
    }
    else
    {
        value = vars[index - 16];
    }
    return value;
}

/* Stores value in variable `id`: 0-60 are script variables (set_word_slot), from 61 on the flags (set_flag),
 * then the game variables (write_var). */
void set_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id, u32 value)
{
    s16 flagId;

    if (id <= 60)
    {
        set_word_slot(vars, threadVars, id, value);
        return;
    }
    flagId = id - 61;
    if (flagId <= 0x1B8F)
    {
        set_flag(localFlags, threadFlags, flagId, value);
        return;
    }
    if (flagId <= 0x1D17)
    {
        write_var(flagId, value);
    }
}

/* Reads variable `id`, the counterpart of set_var. Ids past the game variables read as 0. */
u32 get_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id)
{
    s16 offset;
    u32 value;

    if (id <= 60)
    {
        return get_word_slot(vars, threadVars, id);
    }
    offset = id - 61;
    if (offset <= 0x1B8F)
    {
        return test_flag(localFlags, threadFlags, offset);
    }
    if (offset > 0x1D17)
    {
        value = 0;
    }
    else
    {
        value = read_var(offset);
    }
    return value;
}

/* Frees the save block that holds the game flags and variables (gSaveData) and clears the pointer. */
void free_flag_block(void)
{
    heap_free(gSaveData);
    gSaveData = NULL;
}

/* Allocates and clears the game's flags and variables (gSaveData). */
void alloc_flag_block(void)
{
    struct GameVars **dst = &gSaveData;
    u32 size = sizeof(struct GameVars);
    void *block = heap_alloc_raw(1, size, gFlagBlockTag);

    *dst = block;
    gMemRoutines(0, block, size);
}

/* Draws one text item from its record: args[0] slot, args[1] top, args[2] the size index (height from
   gTextWidthTable, width in the high byte, or from the language table when 0), args[3] flags, args[4]
   sound, args[5] the language table. The item is kept on screen (left 10..0xE8, top 10..0x94). */
u32 draw_text_item(void *ctx, struct TextHolder *obj, void *unused, s32 *args)
{
    s32 top = args[1];
    u32 flags = args[3];
    u16 drawFlags = ((flags << 8) & 0x800) | (flags & 3);
    u16 height = gTextWidthTable[(u8)args[2]];
    u16 width = (args[2] >> 8) & 0xFF;
    s32 left;

    if (width == 0)
        width = (lang_table_pair(obj, (u8 **)args[5]) >> 16) & 0xFF;
    left = 0x70 - (width + 2) * 4;
    if (left < 0)
        left = 10;
    else if (left > 0xE8 - width * 8)
        left = 0xE8 - width * 8;
    if (top < 0)
        top = 10;
    else if (top > 0x94 - height * 8)
        top = 0x94 - height * 8;
    draw_text_prim(obj, (u8)args[0], (s16)left, (s16)top, width, (u8)height, 0, drawFlags, (u8)args[4],
                   (u8 **)args[5]);
    return 1;
}

/* The on-screen timer task (anim_global_create); byte 2 holds its task flags. */

/* Script command for the on-screen timer gCurObj, args[0]: 0 clears flag bit 0, 1 sets it and
 * reloads the timer's glyph graphics with its palette, 2 clears flag bit 1, 3 sets it. Commands 1
 * and 2 wake the task (set_flags_2_3); when both flag bits are clear it is put to sleep
 * (set_flag_2_2). */
u32 apply_obj_mode(void *unused0, void *unused1, s32 *args)
{
    switch (*args)
    {
    case 0:
        ((struct ObjFlags28 *)gCurObj)->bit0 = 0;
        {
            u32 bit0 = ((u32)((u8 *)gCurObj)[0x28] << 31) >> 31;
            u32 bit1 = ((u32)((u8 *)gCurObj)[0x28] << 30) >> 31;
            if ((bit1 | bit0) == 0)
                set_flag_2_2(gCurObj);
        }
        break;
    case 1:
        ((struct ObjFlags28 *)gCurObj)->bit0 = 1;
        anim_set_gfx(gCurObj, *(u16 *)(gCurObj + 0x20), ((struct ObjFlags28 *)gCurObj)->pal);
        set_flags_2_3(gCurObj);
        break;
    case 2:
        ((struct ObjFlags28 *)gCurObj)->bit1 = 0;
        set_flags_2_3(gCurObj);
        break;
    case 3:
        ((struct ObjFlags28 *)gCurObj)->bit1 = 1;
        {
            u32 bit0 = ((u32)((u8 *)gCurObj)[0x28] << 31) >> 31;
            u32 bit1 = ((u32)((u8 *)gCurObj)[0x28] << 30) >> 31;
            if ((bit1 | bit0) == 0)
                set_flag_2_2(gCurObj);
        }
        break;
    }
    return 1;
}

/* Script command: add to or take from a hero's HP or BP, kept within 0 (1 for HP) and the
 * maximum. cmd: hero index, or bit 1 set for both heroes; stat (0 HP, 1 BP); 0 add, 1 subtract;
 * amount. */
u32 update_obj_counters(void *unused0, void *unused1, u32 *cmd)
{
    register u32 amount asm("r1");
    struct BroStats *hero;
    u32 stat;
    u32 op;
    s16 n;
    s32 sum;
    u16 value;

    if ((*cmd & 2) == 0)
    {
        hero = &gParty->bros[*cmd];
        cmd++;
        stat = *cmd++;
        switch (stat)
        {
        case 0:
            value = hero->hp;
            op = *cmd++;
            switch (op)
            {
            case 0:
                amount = *cmd;
                sum = (s16)value + amount;
                value = sum;
                if ((s16)sum > hero->maxHp)
                    value = hero->maxHp;
                break;
            case 1:
                amount = *cmd;
                sum = (s16)value - amount;
                value = sum;
                if ((s16)sum <= 0)
                    value = 1;
                break;
            }
            hero->hp = value;
            break;
        case 1:
            value = hero->bp;
            op = *cmd++;
            switch (op)
            {
            case 0:
                amount = *cmd;
                sum = (s16)value + amount;
                value = sum;
                if ((s16)sum > hero->maxBp)
                    value = hero->maxBp;
                break;
            case 1:
                amount = *cmd;
                sum = (s16)value - amount;
                value = sum;
                if ((s16)sum < 0)
                    value = 0;
                break;
            }
            hero->bp = value;
            break;
        }
    }
    else
    {
        hero = gParty->bros;
        cmd++;
        stat = *cmd++;
        switch (stat)
        {
        case 0:
            op = *cmd++;
            switch (op)
            {
            case 0:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    amount = *cmd;
                    sum = hero->hp + amount;
                    value = sum;
                    if ((s16)sum > hero->maxHp)
                        value = hero->maxHp;
                    hero->hp = value;
                }
                break;
            case 1:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    amount = *cmd;
                    sum = hero->hp - amount;
                    value = sum;
                    if ((s16)sum <= 0)
                        value = 1;
                    hero->hp = value;
                }
                break;
            }
            break;
        case 1:
            op = *cmd++;
            switch (op)
            {
            case 0:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    amount = *cmd;
                    sum = hero->bp + amount;
                    value = sum;
                    if ((s16)sum > hero->maxBp)
                        value = hero->maxBp;
                    hero->bp = value;
                }
                break;
            case 1:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    amount = *cmd;
                    sum = hero->bp - amount;
                    value = sum;
                    if ((s16)sum < 0)
                        value = 0;
                    hero->bp = value;
                }
                break;
            }
            break;
        }
    }
    return 1;
}
