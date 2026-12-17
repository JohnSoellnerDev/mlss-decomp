/* agbcc: -fno-builtin */
/* Text object and text box setup, drawing, and the animated box sprites. */

#include "global.h"
#include "struct/sys.h"
#include "struct/text_printer.h"
#include "struct/sprite_rec.h"
#include "system/agb_main.h"
#include "text/text_box.h"
#include "ram_routines.h"
#include "text/text_window.h"

extern struct Sys gSys;
extern u8 *gUnk_03000FB8;
extern u8 *gUnk_03000FBC;
extern const u8 gTextObjTag[];
extern const u8 gTextTableTag[];
extern const u8 gTextBlockTag[];
extern u8 gTextFrameTiles[];
struct FreeListState *build_record_chain(struct FreeListState *state, u32 start, u32 size, u32 count);
void free_text_pair(struct TextPair *pair, u32 flags);
extern const u16 gTextModeTable[];
extern const u8 gRomPaletteStatus[];
void cpu_fast_set(const void *src, void *dst, u32 control);

/* gUnk_03000FB8: the choice cursor of the text boxes. Its first 6 bytes are the cursor sprite
   emit_box_oam draws (struct BoxEnt in code_080E76A4.c). */
struct TextScratch
{
    u16 x;
    u16 y;
    u16 boxOn : 1;
    u16 boxKind : 2;
    u16 boxFrame : 3;
    u16 boxTimer : 8;
    u16 boxHi : 2;
    u8 filler6[2];
    u16 choiceX[8];     /* cursor position of each choice */
    u16 choiceY[8];
    u16 unk28;
    u16 unk2A;
    u16 unk2C;
    u16 unk2E;
    u8 cursor;          /* the selected choice */
    u8 count;           /* number of choices */
    u8 unk32;
};

#define TEXT_BOX ((struct TextScratch *)gUnk_03000FB8)

/* gUnk_03000FBC: what the text's insert codes print (flags_vars_setup_bg_layer sets them). */
struct TextVars
{
    u32 *number;        /* code 0x0F, 0x10: the number */
    u16 *itemId;        /* code 0x0E: the item whose name */
    u32 *compare;       /* code 0x0D: compared with the code's argument */
};

#define TEXT_VARS ((struct TextVars *)gUnk_03000FBC)

/* One of the 5 text boxes of a TextObj (draw_text_box sets it up); starts with its text printer. */
struct TextSlot
{
    struct TextPrinter printer;
    u8 insert[0x14];    /* an inserted string (item name, number) */
    u8 *unk28;          /* where the text goes on after the inserted string; 0: none */
    u32 buffer;         /* tile buffer (in textBlock) the box is drawn into */
    u8 filler30[2];
    u16 dirty;          /* buffer changed: copy it to VRAM */
    u16 x;
    u16 y;
    u8 width;           /* in tiles */
    u8 height;
    u16 unk3A;
    u16 flags;          /* bits 0-2: frame style */
    u8 filler3E[3];
    u8 unk41_lo : 3;
    u8 unk41_b3 : 2;
    u8 sound : 3;       /* index into gTextModeTable */
    u16 unk42_b0 : 1;
    u16 unk42_b1 : 1;
    u16 unk42_b2 : 1;
    u16 unk42_b3 : 4;
    u16 unk42_b7 : 1;
    u16 unk43_b0 : 1;
    u16 unk43_b1 : 1;
    u16 unk43_b2 : 1;
    u16 unk43_hi : 5;
    u32 unk44;
    u32 unk48;
};

struct TextObj
{
    struct TextSlot slots[5];
    u8 *textBlock;
    void *frameTiles;
    u32 unk184;
    u16 *bgCnt;         /* shadow BGxCNT of its background layer */
    u16 *bgHofs;        /* shadow BGxHOFS */
    u16 *bgVofs;        /* shadow BGxVOFS */
    u32 bufferOffset;   /* added to an address in the record region to get its copy in textBlock */
    u8 filler198[0x1B0 - 0x198];
    u16 unk1B0;
    u8 flags1B2;
    u8 unk1B3;
    u8 unk1B4;
    u8 unk1B5;          /* the slot whose text asked for a choice */
    u16 unk1B6_b0 : 1;
    u16 frame : 3;
    u16 unk1B6_b4 : 1;
    u16 unk1B6_b5 : 1;
    u16 unk1B6_b6 : 1;
    u16 bgLayer : 2;
    u16 palette : 4;
    u16 unk1B7_hi : 3;
    u8 unk1B8;
    u8 filler1B9[0x1BC - 0x1B9];
};

struct TextHolder
{
    void *records;
    struct TextObj *obj;
};

/* Sets up a text object: clears both 0x34-byte text states (gUnk_03000FB8 gets its defaults),
   allocates and clears the TextObj, builds a chain of recordCount records over the region
   [regionBase, regionBase + regionSize), and allocates textBlock, a 32-byte aligned buffer of
   regionSize bytes that mirrors the region (bufferOffset converts region addresses to it). */
struct TextHolder *init_text_obj(struct TextHolder *holder, u32 regionBase, u32 regionSize, u32 recordCount)
{
    struct TextScratch *state;
    void *table;
    u32 block;
    u32 aligned;

    ((void (*)(u32, void *, u32))gMemRoutines)(0, gUnk_03000FB8, 0x34);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gUnk_03000FBC, 0x34);
    state = (struct TextScratch *)gUnk_03000FB8;
    state->unk28 = 1;
    state->unk2A = 1;
    state->unk2C = 2;
    state->unk2E = 1;
    state->unk32 = 1;
    holder->obj = heap_alloc_raw(1, 0x1BC, gTextObjTag);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, holder->obj, 0x1BC);
    table = heap_alloc2(0x10, 1, gTextTableTag, 0);
    holder->records = build_record_chain(table, regionBase, regionSize, recordCount);
    block = (u32)heap_alloc_raw(1, regionSize + 0x20, gTextBlockTag);
    holder->obj->textBlock = (u8 *)block;
    aligned = (block + 0x1F) & 0xFFFFFFE0;
    holder->obj->bufferOffset = aligned - regionBase;
    holder->obj->frameTiles = gTextFrameTiles;
    return holder;
}

/* Releases a text holder: frees its records, stops the song of each of the object's five
   parts that is marked in flags1B2 (the song is picked by its mode in gTextModeTable), then
   frees the object and its text block. keep bit 0 also frees the holder itself. */
void release_obj_parts(struct TextHolder *holder, u32 keep)
{
  struct TextObj *obj;
  u8 *base;
  s32 index;
  if (holder->records != 0)
  {
    free_text_pair(holder->records, 3);
  }
  holder->records = 0;
  obj = holder->obj;
  if (obj != 0)
  {
    index = 0;
    base = (u8 *) obj;
    for (; index < 5; index++, base += 0x4C)
    {
      if (((((u8) (holder->obj->flags1B2 >> index)) ^ 1) & 1) == 0)
      {
        const u16 *songTable = gTextModeTable;
        u8 *partMode = base + 0x41;
do { if ((u8) sound_is_playing(songTable[(*partMode) >> 5])) { sound_stop_song(songTable[(*partMode) >> 5]); } } while (0);
      }
    }

    if (holder->obj->textBlock != 0)
    {
      heap_free(holder->obj->textBlock);
    }
    heap_free(holder->obj);
    holder->obj = 0;
  }
  if (keep & 1)
  {
    heap_free_b(holder);
  }
}

/* Binds the text object to background layer `layer`: points bgCnt/bgHofs/bgVofs at that layer's
   shadow registers (plain EWRAM addresses), stores the layer, palette row, a3, a5 and the a4 flags,
   clears the counters at 0x1B2-0x1B4 and hands a6..a8 to the insert-code variables. A palette row
   below 16 is copied from ROM to the palette shadow and marked dirty in gSys + 2. */
void flags_vars_setup_bg_layer(struct TextHolder *holder, u8 layer, u8 palette, u32 a3, u8 a4, u16 a5, u32 a6, u32 a7, u32 a8)
{
    const u8 *src;
    u32 *vars;

    {
        struct TextObj *obj = holder->obj;

        obj->bgCnt = (u16 *)0x02000008 + layer;
        obj->bgHofs = (u16 *)0x02000010 + layer * 2;
        obj->bgVofs = (u16 *)0x02000012 + layer * 2;
        obj->bgLayer = layer;
    }
    holder->obj->palette = palette;
    {
        struct TextObj *obj = holder->obj;

        obj->unk184 = a3;
        obj->unk1B0 = a5;
    }
    {
        struct TextObj *obj = holder->obj;

        obj->unk1B3 = 0;
        obj->flags1B2 = 0;
    }
    holder->obj->unk1B4 = 0;
    holder->obj->unk1B7_hi = a4;
    vars = (u32 *)gUnk_03000FBC;
    vars[0] = a6;
    vars[1] = a7;
    vars[2] = a8;
    if (palette < 16)
    {
        src = gRomPaletteStatus;
        if (gSys.linkMode)
            src += 0x20;
        cpu_fast_set(src, (u16 *)0x02000080 + palette * 16, 8);
        gSys.bgPalDirty |= 1 << palette;
    }
}

u32 lang_table_pair(u32 unused0, u8 **table);
u32 free_list_alloc(struct FreeListState *st, u32 wanted);
void fill_tile_map_rect(struct SlotState *st, u8 *obj, u16 x, u16 y, u8 width, u8 height);
void set_obj_fields(u32 unused0, struct SpriteRec *rec, u32 unused2, u32 unused3, u8 row, u16 x, u16 flags);
s32 voice_setup_params(void *printer, u32 buf, s32 width, u8 leftMargin, u8 rightMargin, u8 lo, s8 hi, u8 table, u8 level, u8 font);
void *voice_set_data_ptr(void *printer, u8 a1, u8 a2, void *ptr);
void draw_obj_dma_tiles(struct ObjWithState *obj, u32 target, s16 x, s16 y, u8 w, u8 h);
void upload_box_frame(struct ObjWithState *obj, u32 target, s16 x, s16 y, u8 w, u8 h);
void dma_tile_upload(struct ObjWithState *obj, u32 target, s16 x, s16 y, u8 w, u8 h);
void fill_rect_55(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void fill_rect_88(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
extern const u8 gHeightTable[];

/* Draws one text box into a slot of the text holder: sizes the box (w/h are in tiles, 0 w = measure the
 * text from the language table), clears the slot's old box, allocates and clears its tile buffer,
 * draws the frame in the style given by flags & 7, and DMAs the buffer to VRAM (or queues the DMA
 * when the slot is in the queue mask). */
void draw_text_prim(holder, slotIndex, left, top, width, height, a6, flags, sound, langTable)
    struct TextHolder *holder;
    u8 slotIndex;
    u16 left;
    u16 top;
    u8 width;
    u8 height;
    u16 a6;
    u16 flags;
    u8 sound;
    u8 **langTable;
{
    struct TextSlot *slot;
    struct TextObj *obj;
    u8 *text;
    u32 tileBuf;
    u32 size;
    s16 sx;
    s16 sy;
    vu32 *dma;

    if (width == 0)
        width = lang_table_pair((u32)holder, langTable) >> 16;
    text = langTable[gSys.lang];
    if ((flags & 7) == 2)
    {
        if (height < 4)
            height = 4;
        width = (width + 2) / 3 * 3;
        height = (height + 1) & ~1;
    }
    width += 4;
    height += 2;
    if (slotIndex != 4)
    {
        clear_slot_rect((struct ObjWithState *)holder, 4);
        copy_map_rects((struct ObjWithState *)holder, 0x10);
    }
    slot = &holder->obj->slots[slotIndex];
    slot->x = left;
    slot->y = top;
    slot->width = width;
    slot->height = height;
    slot->flags = flags;
    slot->sound = sound;
    slot->unk41_b3 = 0;
    slot->unk42_b0 = 0;
    slot->unk42_b1 = 1;
    slot->unk42_b2 = 0;
    slot->unk42_b3 = 0;
    slot->unk28 = 0;
    slot->unk3A = 0;
    slot->unk43_b2 = 0;
    slot->unk43_b1 = 0;
    slot->unk43_b0 = 0;
    slot->unk42_b7 = 0;
    slot->unk48 = 0;
    slot->unk44 = 0;
    size = (width + 1) * (height + 1) * 32;
    tileBuf = slot->buffer = free_list_alloc(holder->records, size) + holder->obj->bufferOffset;
    ((void (*)(u32, u32, u32))gMemRoutines)(0, tileBuf, size);
    sx = left;
    sy = top;
    fill_tile_map_rect((struct SlotState *)holder, (u8 *)slot, sx, sy, width + 1, height + 1);
    set_obj_fields((u32)holder, (struct SpriteRec *)slot, slotIndex, width, height, a6, flags);
    text += 2;
    left = sx % 8;
    top = sy % 8;
    voice_setup_params(slot, tileBuf, width + 1, left + 16, 24 - left, 0, 0, 6, 1, holder->obj->unk1B7_hi);
    voice_set_data_ptr(slot, 0, (s16)top + 9 + (height - 4 <= 5 ? gHeightTable[height - 4] : 3), text);
    holder->obj->unk1B4 |= holder->obj->flags1B2 |= 1 << slotIndex;
    switch (flags & 7)
    {
    case 1:
        draw_obj_dma_tiles((struct ObjWithState *)holder, tileBuf, left, top, width, height);
        fill_rect_55((u32)holder, tileBuf, left, top, width, height);
        break;
    case 2:
        upload_box_frame((struct ObjWithState *)holder, tileBuf, left, top, width, height);
        fill_rect_55((u32)holder, tileBuf, left, top, width, height);
        break;
    case 3:
        dma_tile_upload((struct ObjWithState *)holder, tileBuf, left, top, width, height);
        fill_rect_88((u32)holder, tileBuf, left, top, width, height);
        break;
    default:
        ((void (*)(u32, u32, u32))gMemRoutines)(0, tileBuf, (width + 1) * 4 * (height + 1) * 8);
        break;
    }
    obj = holder->obj;
    if ((obj->unk1B3 >> slotIndex) & 1)
    {
        dma_copy_or_queue((const void *)tileBuf, (void *)(tileBuf - obj->bufferOffset), (width + 1) * 4 * (height + 1) * 8, 0x20, 0);
    }
    else
    {
        dma = (vu32 *)REG_ADDR_DMA3SAD;
        dma[0] = tileBuf;
        dma[1] = tileBuf - obj->bufferOffset;
        dma[2] = (u32)((width + 1) * 4 * (height + 1) * 8) >> 2 | 0x84000000;
        dma[2];
    }
}
u32 text_run_layout(struct SlotState *state, void *data, u32 mode);
/*
 * Sets up text box `index` of the holder at (x, y), sized in 8x8 tiles (width, height): fills in the
 * slot's geometry, flags and sound, clears its tile buffer, lays the text out, draws the box frame for
 * its style (flags & 7) and queues the tiles for DMA upload.
 */
void draw_text_box(struct TextHolder *holder, u8 index, u16 x, u16 y, u8 width, u8 height, u16 a6, u16 flags, u8 sound, u8 *text)
{
    struct TextSlot *slot;
    struct TextObj *obj;
    u32 tiles;
    u32 byteSize;
    s32 row;
    s32 pos;
    u8 line;
    s16 sx;
    s16 sy;
    vu32 *dma;

    if (width == 0)
        width = text_run_layout((struct SlotState *)holder, text, 0) >> 16;
    if ((flags & 7) == 2)
    {
        if (height < 4)
            height = 4;
        width = (width + 2) / 3 * 3;
        height = (height + 1) & ~1;
    }
    width += 4;
    height += 2;
    slot = &holder->obj->slots[index];
    slot->x = x;
    slot->y = y;
    slot->width = width;
    slot->height = height;
    slot->flags = flags;
    slot->sound = sound;
    slot->unk41_b3 = 0;
    slot->unk42_b0 = 0;
    slot->unk42_b1 = 1;
    slot->unk42_b2 = 0;
    slot->unk42_b3 = 0;
    slot->unk28 = 0;
    slot->unk3A = 0;
    slot->unk43_b2 = 0;
    slot->unk43_b1 = 0;
    slot->unk43_b0 = 0;
    slot->unk42_b7 = 0;
    slot->unk48 = 0;
    slot->unk44 = 0;
    byteSize = (width + 1) * (height + 1) * 32;
    tiles = slot->buffer = free_list_alloc(holder->records, byteSize) + holder->obj->bufferOffset;
    ((void (*)(u32, u32, u32))gMemRoutines)(0, tiles, byteSize);
    sx = x;
    sy = y;
    fill_tile_map_rect((struct SlotState *)holder, (u8 *)slot, sx, sy, width + 1, height + 1);
    set_obj_fields((u32)holder, (struct SpriteRec *)slot, index, width, height, a6, flags);
    text += 2;
    x = sx % 8;
    y = sy % 8;
    voice_setup_params(slot, tiles, width + 1, x + 16, 24 - x, 0, 0, 6, 1, holder->obj->unk1B7_hi);
    row = (s16)y + 9;
    if (height - 4 <= 5)
    {
        pos = row + gHeightTable[height - 4];
        line = pos;
    }
    else
    {
        pos = row + 3;
        line = pos;
    }
    voice_set_data_ptr(slot, 0, line, text);
    holder->obj->unk1B4 |= holder->obj->flags1B2 |= 1 << index;
    switch (flags & 7)
    {
    case 1:
        draw_obj_dma_tiles((struct ObjWithState *)holder, tiles, x, y, width, height);
        fill_rect_55((u32)holder, tiles, x, y, width, height);
        break;
    case 2:
        upload_box_frame((struct ObjWithState *)holder, tiles, x, y, width, height);
        fill_rect_55((u32)holder, tiles, x, y, width, height);
        break;
    case 3:
        dma_tile_upload((struct ObjWithState *)holder, tiles, x, y, width, height);
        fill_rect_88((u32)holder, tiles, x, y, width, height);
        break;
    default:
        ((void (*)(u32, u32, u32))gMemRoutines)(0, tiles, (width + 1) * 4 * (height + 1) * 8);
        break;
    }
    obj = holder->obj;
    if ((obj->unk1B3 >> index) & 1)
    {
        dma_copy_or_queue((const void *)tiles, (void *)(tiles - obj->bufferOffset), (width + 1) * 4 * (height + 1) * 8, 0x20, 0);
    }
    else
    {
        dma = (vu32 *)REG_ADDR_DMA3SAD;
        dma[0] = tiles;
        dma[1] = tiles - obj->bufferOffset;
        dma[2] = (u32)((width + 1) * 4 * (height + 1) * 8) >> 2 | 0x84000000;
        dma[2];
    }
}

u32 track_run(struct TextPrinter *printer);
void slot_tile_upload_draw_obj_tiles(struct ObjWithState *obj, struct SlotRec *rec);
void text_mode_update(u32 unused, u32 sound, u32 mode);
void *memcpy(void *dst, const void *src, unsigned long n);
u32 layout_text_run(struct TextPrinter printer, u32 mode);
char *text_copy_entry(char *dst, u16 idx);
void *format_decimal(void *dst, u16 width, s32 value);
extern u8 *gStrEqual;
extern u8 *gStrNotEqual;
u16 text_layer_step(struct TextHolder *holder)
{
    struct TextScratch *st;
    struct TextSlot *slot;
    struct TextPrinter *printer;
    struct TextPrinter copy;
    u16 lineY;
    u16 drawn;
    u16 tmp;
    u16 cleared;
    s16 i;
    u8 count;
    s32 c;
    u32 mode;
    u32 w;
    u32 snd;

    if (holder->obj->flags1B2 == 0)
        return 0;
    holder->obj->frame++;
    if (holder->obj->unk1B6_b4)
    {
        TEXT_BOX->boxKind = 0;
        TEXT_BOX->boxOn = 0;
        holder->obj->unk1B6_b4 = 0;
    }
    else if (holder->obj->unk1B6_b6)
    {
        st = TEXT_BOX;
        if ((count = st->count) > 1)
        {
            if (gSys.keys[0].held & 0x40)
            {
                if (gSys.keys[0].fired & 0x40)
                {
                    if (st->cursor != 0)
                        st->cursor--;
                    else
                        st->cursor = count - 1;
                    set_slot_value(0x4E, -1);
                }
            }
            else if (gSys.keys[0].held & 0x20)
            {
                if (gSys.keys[0].fired & 0x20)
                {
                    if (st->cursor != 0)
                        st->cursor--;
                    else
                        st->cursor = count - 1;
                    set_slot_value(0x4E, -1);
                }
            }
            else if (gSys.keys[0].held & 0x80)
            {
                if (gSys.keys[0].fired & 0x80)
                {
                    if (st->cursor < *(vu8 *)&st->count - 1)
                        st->cursor++;
                    else
                        st->cursor = 0;
                    set_slot_value(0x4E, -1);
                }
            }
            else if (gSys.keys[0].held & 0x10)
            {
                if (gSys.keys[0].fired & 0x10)
                {
                    if (st->cursor < *(vu8 *)&st->count - 1)
                        st->cursor++;
                    else
                        st->cursor = 0;
                    set_slot_value(0x4E, -1);
                }
            }
            st->x = TEXT_BOX->choiceX[TEXT_BOX->cursor];
            st->y = TEXT_BOX->choiceY[TEXT_BOX->cursor];
        }
        else if (st->count == 0)
        {
            slot = &holder->obj->slots[holder->obj->unk1B5];
            st->x = slot->width * 8 + slot->x - 0x11;
            st->y = slot->height * 8 + slot->y - 0x14;
            holder->obj->unk1B6_b0++;
            TEXT_BOX->count++;
        }
        if (holder->obj->unk1B6_b0)
        {
            st->boxOn = 1;
            st->boxFrame = 0;
            st->boxTimer = 1;
            holder->obj->unk1B6_b0 = 0;
        }
        else if (TEXT_BOX->count > 1)
        {
            if (TEXT_BOX->unk2A & gSys.keys[0].pressed)
            {
                set_slot_value(0x60, -1);
                holder->obj->unk1B6_b6 = 0;
                holder->obj->unk1B6_b4 = 1;
                TEXT_BOX->unk32 = 1;
                TEXT_BOX->count = 0;
            }
            else if (TEXT_BOX->unk32 < TEXT_BOX->count && (TEXT_BOX->unk2C & gSys.keys[0].pressed))
            {
                set_slot_value(0x61, -1);
                holder->obj->unk1B6_b6 = 0;
                holder->obj->unk1B6_b4 = 1;
                TEXT_BOX->cursor = TEXT_BOX->unk32;
                TEXT_BOX->unk32 = 1;
                TEXT_BOX->count = 0;
            }
        }
        else if (TEXT_BOX->unk28 & gSys.keys[0].pressed)
        {
            holder->obj->unk1B6_b6 = 0;
            holder->obj->unk1B6_b4 = 1;
            TEXT_BOX->count = 0;
        }
        emit_box_oam((struct ObjWithState *)holder, (struct BoxEnt *)st);
    }
    else if (TEXT_BOX->unk2E & gSys.keys[0].pressed)
    {
        holder->obj->unk1B6_b5 = 1;
    }

    cleared = 0;
    drawn = 0;
    tmp = 0;
    holder->obj->unk1B4 = 0x7F;
    if (!holder->obj->unk1B6_b5)
        tmp = holder->obj->frame != 1;
    for (i = 0, slot = holder->obj->slots; i < 5; i++, slot++)
    {
        if ((((u8)(holder->obj->flags1B2 >> i)) ^ 1) & 1)
            continue;
        if (tmp)
        {
            emit_oam_entry((struct ObjWithState *)holder, (struct SpriteRec *)slot, i);
            drawn |= 1 << i;
            continue;
        }
        if (slot->unk42_b1)
        {
            emit_oam_entry((struct ObjWithState *)holder, (struct SpriteRec *)slot, i);
            holder->obj->flags1B2 &= ~(1 << i);
            holder->obj->unk1B3 |= 1 << i;
            slot->unk41_b3 = 0;
            slot->unk42_b1 = 0;
            cleared |= 1 << i;
            drawn |= 1 << i;
            continue;
        }
        if (slot->unk42_b2)
        {
            emit_oam_entry((struct ObjWithState *)holder, (struct SpriteRec *)slot, i);
            slot->unk41_b3 = 0;
            drawn |= 1 << i;
            continue;
        }
        if (holder->obj->unk1B6_b6 && holder->obj->unk1B5 == i)
        {
            emit_oam_entry((struct ObjWithState *)holder, (struct SpriteRec *)slot, i);
            slot->unk41_b3 = 0;
            drawn |= 1 << i;
            continue;
        }
        if (slot->unk3A != 0)
        {
            emit_oam_entry((struct ObjWithState *)holder, (struct SpriteRec *)slot, i);
            slot->unk41_b3 = 0;
            slot->unk3A--;
            drawn |= 1 << i;
            continue;
        }
        printer = &slot->printer;
        slot->dirty = 0;
        mode = slot->unk41_b3;
    loop:
        c = (u16)track_run(printer);
        if (c == 0)
            continue;
        if (c == 0xFF00)
            goto flush;
        switch ((c & 0xFFE0) == 0xFF00 ? c & 0x1F : 0)
        {
        case 0:
            slot->unk42_b0 = slot->unk42_b0 | holder->obj->unk1B6_b5;
            if (mode != 0)
            {
                if (slot->unk42_b0)
                    mode = 2;
            }
            else
            {
                mode = 1;
            }
            slot->dirty = 1;
            if (slot->unk42_b0 || c == 0xFF)
                goto loop;
            break;
        case 1:
            slot_tile_upload_draw_obj_tiles((struct ObjWithState *)holder, (struct SlotRec *)slot);
            slot->unk42_b1 = 1;
            slot->unk42_b0 = 0;
            mode = 0;
            snd = slot->sound;
            if (snd > 4)
            {
                sound_stop_song(gTextModeTable[snd]);
                slot->sound = 1;
            }
            goto loop;
        case 3:
            slot->unk42_b0 = 1;
            mode = 2;
            goto loop;
        case 4:
            if (TEXT_BOX->count == 0)
            {
                if (slot->unk42_b0 && (mode & 1))
                    mode = 2;
                TEXT_BOX->boxKind = 2;
                TEXT_BOX->cursor = 0;
                holder->obj->unk1B6_b4 = 0;
                holder->obj->unk1B6_b0++;
            }
            TEXT_BOX->choiceX[TEXT_BOX->count] = (u16)(((s16)slot->x & ~7) + printer->x) + 11;
            TEXT_BOX->choiceY[TEXT_BOX->count] = (u16)(((s16)slot->y & ~7) + printer->y) + -7;
            TEXT_BOX->count++;
            goto loop;
        case 5:
            if (slot->unk42_b3)
            {
                slot->unk42_b3--;
                goto loop;
            }
            if (mode & 1)
                mode = 0;
            slot->unk42_b2 = 1;
            break;
        case 11:
            c = *printer->text++;
            tmp = (s16)slot->y % 8;
            memcpy(&copy, printer, 0x14);
            w = layout_text_run(copy, 0) & 0xFFFF;
            switch (c)
            {
            case 0:
                lineY = 9;
                break;
            case 1:
                lineY = (u16)((slot->height - 1) * 8 - w + 10) >> 1;
                break;
            case 2:
                lineY = (slot->height - 1) * 8 - w - 4;
                break;
            }
            voice_set_data_ptr(printer, 0, tmp + lineY, printer->text);
            goto loop;
        case 12:
            if (mode & 1)
                mode = 0;
            slot->unk3A = *printer->text++;
            break;
        case 13:
            c = *printer->text++;
            slot->unk28 = printer->text;
            if (*TEXT_VARS->compare != c)
                printer->text = gStrNotEqual;
            else
                printer->text = gStrEqual;
            goto loop;
        case 14:
            printer->text++;
            slot->unk28 = printer->text;
            printer->text = text_copy_entry(slot->insert, *TEXT_VARS->itemId);
            goto loop;
        case 15:
            printer->text++;
            slot->unk28 = printer->text;
            printer->text = format_decimal(slot->insert, 0, *TEXT_VARS->number);
            goto loop;
        case 16:
            c = *printer->text++;
            slot->unk28 = printer->text;
            printer->text = format_decimal(slot->insert, c, *TEXT_VARS->number);
            goto loop;
        case 17:
            if (TEXT_BOX->count == 0)
            {
                u32 kind;

                TEXT_BOX->boxKind = (kind = *printer->text++) & 3;
            }
            else
                printer->text++;
            if (mode & 1)
                mode = 0;
            slot->unk42_b0 = 0;
            holder->obj->unk1B6_b6 = 1;
            holder->obj->unk1B5 = i;
            break;
        case 10:
            if (mode & 1)
                mode = 0;
            if (slot->unk28 == 0)
            {
                if (slot->flags & 0x800)
                {
                    if (!holder->obj->unk1B6_b4 && !holder->obj->unk1B6_b6)
                    {
                        holder->obj->flags1B2 |= cleared;
                        clear_slot_rect((struct ObjWithState *)holder, (u16)i);
                        holder->obj->flags1B2 &= ~cleared;
                        cleared = 0;
                        text_mode_update((u32)holder, slot->sound, mode);
                        slot->unk41_b3 = 0;
                        continue;
                    }
                }
                else
                {
                    holder->obj->unk1B4 &= ~(1 << i);
                }
                printer->text -= 2;
                if (!(slot->unk42_b0 | slot->unk42_b1))
                {
                    emit_oam_entry((struct ObjWithState *)holder, (struct SpriteRec *)slot, i);
                    drawn |= 1 << i;
                    text_mode_update((u32)holder, slot->sound, mode);
                    slot->unk41_b3 = 0;
                    continue;
                }
                break;
            }
            printer->text = slot->unk28;
            slot->unk28 = 0;
            goto loop;
        }
    flush:
        if (slot->dirty)
        {
            dma_copy_or_queue((const void *)slot->buffer, (void *)(slot->buffer - holder->obj->bufferOffset), (slot->width + 1) * (slot->height + 1) * 32, 0x20, 0);
            slot->dirty = 0;
        }
        emit_oam_entry((struct ObjWithState *)holder, (struct SpriteRec *)slot, i);
        drawn |= 1 << i;
        text_mode_update((u32)holder, slot->sound, mode);
        slot->unk41_b3 = (mode == 0 || mode == 2) ? 0 : 3;
    }
    if (drawn == 0 || holder->obj->frame > 1)
        holder->obj->frame = 0;
    if (!(holder->obj->unk1B8 & 2))
        copy_map_rects((struct ObjWithState *)holder, holder->obj->flags1B2 ^ holder->obj->unk1B3);
    holder->obj->unk1B3 = holder->obj->flags1B2;
    holder->obj->unk1B4 &= drawn;
    do
    {
        holder->obj->unk1B6_b5 = 0;
    } while (0);
    return drawn;
}

// One rectangle of a state block: tile column and row (1/8 units, scaled down by 3 later),
// width and height in tiles. The slots are 0x4C bytes apart.
struct SlotRect
{
    s16 x;
    s16 y;
    u8 cols;
    u8 rows;
    u8 filler4[0x4C - 6];
};

struct ObjState
{
    u8 filler0[0x34];
    struct SlotRect slots[4];
    u8 filler164[0x184 - 0x164];
    u8 *map;
    u16 *header;
    u16 *hofs;
    u16 *vofs;
    u32 unk194;
    u16 prevX;
    u16 prevY;
    u16 wallX;
    u16 wallY;
    u16 velX;
    u16 velY;
    u16 posX;
    u16 posY;
    s16 boxX0;
    s16 boxY0;
    s16 boxX1;
    s16 boxY1;
    u16 fillValue;
    u8 slotMask;
    u8 unk1B3;
    u8 unk1B4;
    u8 filler1B5[0x1B8 - 0x1B5];
    u8 flags;
};

struct ObjWithState
{
    void *head;
    struct ObjState *state;
};

struct SlotRectU
{
    u16 x;
    u16 y;
    u8 cols;
    u8 rows;
    u8 filler6[0x8 - 0x6];
    u16 mode; // low 3 bits: how slot_tile_upload_draw_obj_tiles fills the tiles
    u8 fillerA[0x4C - 0xA];
};

// SlotRec.flags12
struct SlotRecFlags12
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2_3 : 2;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6_7 : 2;
};

// Slot record (0x4C-byte stride): the slot rectangle sits at +0x34, as in the state's slots.
struct SlotRec
{
    u8 filler0[8];
    u32 unk8;
    u8 unkC;
    u8 unkD;
    u8 fillerE[0x12 - 0xE];
    u8 flags12; // struct SlotRecFlags12
    u8 filler13[0x2C - 0x13];
    u32 unk2C;
    u8 filler30[0x34 - 0x30];
    struct SlotRectU rect;
};

struct FlagBits8
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 hi5 : 5;
};
#define SPRITE_REC_STYLE_SHOWN 0x38 // any of bits 3-5: the sprite is drawn

// One animated box sprite: position, which box kind, its frame and a frame timer.
struct BoxEnt
{
    u16 x;
    u16 y;
    u16 unk0 : 1;
    u16 kind : 2;
    u32 frame : 3;
    u16 timer : 8;
    u16 hi : 2;
};

#define OAM_ATTR1_SIZE_1  0x4000 // 16x16 for a square sprite
#define OAM_ATTR2_PALETTE(n) ((n) << 12)


/* Fills row y of the slot map, columns x to xEnd - 1, with the fill tile. */
static inline void fill_map_row(struct ObjWithState *obj, u16 y, u16 x, u8 xEnd)
{
    for (; x < xEnd; x++)
        ((u16 *)obj->state->map)[(y << 5) + x] = obj->state->fillValue;
}

void clear_active_slot_rects(struct ObjWithState *obj)
{
    struct ObjState *st;
    struct ObjState *curState;
    u16 i;
    u8 inactive;
    u16 col;
    u16 row;
    u8 colEnd;
    u8 rowEnd;
    u16 y;
    struct SlotRec *rec;

    for (i = 0, rec = (struct SlotRec *)obj->state; i < 5; i++, rec = (struct SlotRec *)((u8 *)rec + 0x4C))
    {
        inactive = ((obj->state->slotMask >> i) ^ 1) & 1;
        st = obj->state;
        if (inactive == 0)
        {
            col = (s16)rec->rect.x >> 3;
            row = (s16)rec->rect.y >> 3;
            colEnd = rec->rect.cols + col + 1;
            rowEnd = rec->rect.rows + row + 1;
            free_list_move(obj->head, rec->unk2C - st->unk194);
            rec->unk2C = 0;
            for (y = row; y < rowEnd; y++)
                fill_map_row(obj, y, col, colEnd);
            rec->unk8 = 0;
            st = obj->state;
        }
    }
    st->unk1B4 = 0;
    st->slotMask = 0;
    curState = obj->state;
    if (curState->flags & 4)
    {
        *(u16 *)0x02000000 ^= 0x2000;
        *curState->hofs = 0;
        *curState->vofs = 0;
        curState->prevY = 0;
        curState->prevX = 0;
        ((struct FlagBits8 *)&curState->flags)->bit2 = 0;
    }
}

/* Clears the map rectangle of an active slot: frees its heap block, blanks its cells, and clears
 * its bit in slotMask. When no slot is active any more, resets the scroll position if flag bit 2
 * is set. */
void clear_slot_rect(struct ObjWithState *obj, u16 slot)
{
    struct ObjState *state;
    struct ObjState *curState;
    struct SlotRec *slotRec;
    u8 inactive;
    u16 col;
    u16 row;
    u8 colEnd;
    u8 rowEnd;
    u16 y;
    u32 one;

    state = obj->state;
    inactive = ((state->slotMask >> slot) ^ 1) & 1;
    if (inactive == 0)
    {
        slotRec = (struct SlotRec *)((u8 *)state + slot * 0x4C);
        col = (s16)slotRec->rect.x >> 3;
        row = (s16)slotRec->rect.y >> 3;
        colEnd = slotRec->rect.cols + col + 1;
        rowEnd = slotRec->rect.rows + row + 1;
        free_list_move(obj->head, slotRec->unk2C - state->unk194);
        slotRec->unk2C = 0;
        for (y = row; y < rowEnd; y++)
            fill_map_row(obj, y, col, colEnd);
        obj->state->slotMask &= ~((one = 1) << slot);
        obj->state->unk1B4 &= obj->state->slotMask;
        slotRec->unk8 = 0;
        curState = obj->state;
        if (curState->slotMask == 0)
        {
            if (((((u32)curState->flags) << 29) >> 31) & one)
            {
                *(u16 *)0x02000000 ^= 0x2000;
                *curState->hofs = 0;
                *curState->vofs = 0;
                curState->prevY = 0;
                curState->prevX = 0;
                ((struct FlagBits8 *)&curState->flags)->bit2 = 0;
            }
        }
    }
}

/*
 * Copies the map rectangles of the object's state to VRAM by DMA. Bit i of mask selects slot i (5 slots): a set
 * bit copies now, a clear bit is passed on as deferred. The rectangle starts at the slot's tile (x, y) in the
 * 32-tile-wide map, and its byte size runs from there to its last row and column.
 */
void copy_map_rects(struct ObjWithState *obj, u8 mask)
{
    struct ObjState *state;
    struct SlotRect *slot;
    u8 *vram;
    s16 i;

    if (mask != 0)
    {
        state = obj->state;
        vram = (u8 *)((((u32)*state->header & 0x1F00) << 3) + 0x06000000);
        for (i = 0, slot = state->slots; i < 5; i++, slot++)
        {
            u8 deferred = ((mask >> i) ^ 1) & 1;
            if (deferred == 0)
            {
                u16 tileX = slot->x >> 3;
                u16 tileY = slot->y >> 3;
                register u32 row asm("r0") = tileY << 5;
                register u32 cell asm("r1") = row + tileX;
                u8 **pmap = &obj->state->map;
                register u32 index asm("r5") = cell << 1;
                u8 *dst = *pmap + index;
                u32 size = *pmap + ((slot->rows + tileY + 1) << 6) + (((slot->cols + tileX) << 1) + 4) - dst;

                dma_copy_or_queue(dst, vram + index, size, 0x20, deferred);
            }
        }
    }
}

extern u16 gUnk_02000048[];
/* Sets the state's velocity and wall position from (x, y) and speed, and when the box is not
   set up yet, sizes the box to the active slot rectangles and turns on the window. mode bit 0:
   x and y are in tiles (shifted to 1/16 units); mode bits 1-2 == 1: (x, y) is a direction and
   speed is an encoded speed (bit 6 set: 4 * low nibble, else speed * 64), normalised by its length. */
void set_box_and_flags(struct ObjWithState *obj, u8 mode, u16 x, u16 y, u16 speed)
{
    struct ObjState *state;
    struct SlotRect *slot;
    s16 i;
    u8 inactive;

    if (mode & 1)
    {
        x <<= 4;
        y <<= 4;
    }
    if (((mode >> 1) & 3) == 1)
    {
        s32 dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(((s16)x * (s16)x + (s16)y * (s16)y) << 4);
        s16 speedCode = speed;

        if (speedCode & 0x40)
            speed = (speedCode & 0xF) << 2;
        else
            speed = speedCode << 6;
        obj->state->velX = (s16)speed * (s16)x / dist;
        obj->state->velY = (s16)speed * (s16)y / dist;
    }
    else
    {
        obj->state->velX = ((s16)x << 4) / (s16)speed;
        obj->state->velY = ((s16)y << 4) / (s16)speed;
    }
    obj->state->wallX = (x << 16) >> 12;
    obj->state->wallY = (y << 16) >> 12;
    if ((obj->state->flags & 4) == 0)
    {
        obj->state->boxX1 = obj->state->boxY1 = obj->state->posX = obj->state->posY = 0;
        obj->state->boxX0 = 0xF0;
        obj->state->boxY0 = 0xA0;
        ((struct FlagBits8 *)&obj->state->flags)->bit2 = 1;
        /* the box is the bounding rectangle of the active slots */
        for (i = 0, slot = obj->state->slots; i < 5; i++, slot++)
        {
            state = obj->state;
            inactive = ((state->slotMask >> i) ^ 1) & 1;
            if (inactive == 0)
            {
                if (slot->x < (s16)state->boxX0)
                    state->boxX0 = slot->x;
                if (slot->y < (s16)obj->state->boxY0)
                    obj->state->boxY0 = slot->y;
                if (slot->x + slot->cols * 8 > (s16)obj->state->boxX1)
                    obj->state->boxX1 = slot->x + slot->cols * 8;
                if (slot->y + slot->rows * 8 > (s16)obj->state->boxY1)
                    obj->state->boxY1 = slot->y + slot->rows * 8;
            }
        }
        state = obj->state;
        *state->hofs = 0;
        *state->vofs = 0;
        /* DISPCNT: enable window 0; WIN0H/WIN0V, WININ and WINOUT are shadowed at 0x02000040+ */
        *(u16 *)0x02000000 |= 0x2000;
        *(u16 *)0x02000040 = (state->boxX0 << 8) | state->boxX1;
        *(u16 *)0x02000044 = (state->boxY0 << 8) | state->boxY1;
        {
            register vu16 *win asm("r1") = (vu16 *)gUnk_02000048;
            *win = 0x3F;
            win++;
            *win = 0x3E;
        }
    }
}

extern u16 gUnk_02000010;
extern u16 gUnk_02000012;
extern u16 gUnk_02000040[];
/* While the box is moving (flag 4): advances its position and velocity, stops each axis at its wall,
   keeps the box edges on screen (240x160), and sets the scroll registers and the box window registers
   to follow the box. */
void update_box_and_scroll(struct ObjWithState *obj)
{
    s16 dx;
    s16 dy;
    s32 scrollX;
    s32 scrollY;
    vu16 *boxWin;

    if (obj->state->flags & 4)
    {
        obj->state->posX += obj->state->velX;
        obj->state->posY += obj->state->velY;
        dx = (s16)obj->state->posX / 16 - obj->state->prevX;
        dy = (s16)obj->state->posY / 16 - obj->state->prevY;
        obj->state->boxX0 += dx;
        obj->state->boxY0 += dy;
        obj->state->boxX1 += dx;
        obj->state->boxY1 += dy;
        if ((s16)obj->state->velX >= 0)
        {
            if ((s16)obj->state->posX >= (s16)obj->state->wallX)
            {
                obj->state->posX = obj->state->wallX;
                obj->state->velX = 0;
            }
            if (obj->state->boxX0 > 0xF0)
                obj->state->boxX0 = 0xF0;
            if (obj->state->boxX1 > 0xF0)
                obj->state->boxX1 = 0xF0;
        }
        else
        {
            if ((s16)obj->state->posX <= (s16)obj->state->wallX)
            {
                obj->state->posX = obj->state->wallX;
                obj->state->velX = 0;
            }
            if (obj->state->boxX0 < 0)
                obj->state->boxX0 = 0;
            if (obj->state->boxX1 < 0)
                obj->state->boxX1 = 0;
        }
        if ((s16)obj->state->velY >= 0)
        {
            if ((s16)obj->state->posY >= (s16)obj->state->wallY)
            {
                obj->state->posY = obj->state->wallY;
                obj->state->velY = 0;
            }
            if (obj->state->boxY0 > 0xA0)
                obj->state->boxY0 = 0xA0;
            if (obj->state->boxY1 > 0xA0)
                obj->state->boxY1 = 0xA0;
        }
        else
        {
            if ((s16)obj->state->posY <= (s16)obj->state->wallY)
            {
                obj->state->posY = obj->state->wallY;
                obj->state->velY = 0;
            }
            if (obj->state->boxY0 < 0)
                obj->state->boxY0 = 0;
            if (obj->state->boxY1 < 0)
                obj->state->boxY1 = 0;
        }
        scrollX = (s16)obj->state->posX / 16;
        obj->state->prevX = scrollX;
        scrollX = -scrollX;
        gUnk_02000010 = scrollX;
        scrollY = (s16)obj->state->posY / 16;
        obj->state->prevY = scrollY;
        scrollY = -scrollY;
        gUnk_02000012 = scrollY;
        boxWin = gUnk_02000040;
        *boxWin = (obj->state->boxX0 << 8) | obj->state->boxX1;
        boxWin += 2;
        *boxWin = (obj->state->boxY0 << 8) | obj->state->boxY1;
    }
}

/*
 * Writes the OAM entry of one animated box sprite (palette 15) at its position in the scrolled
 * box, skipping it when it is off screen, and steps its animation: kind 0 bobs up and down
 * (tile 4), kind 1 blinks between tiles 0x11 and 0x12, kind 2 is a 16x16 sprite that sways
 * left and right (tile 0).
 */
void emit_box_oam(struct ObjWithState *obj, struct BoxEnt *box)
{
    struct ObjState *st;
    u16 *oam;
    s16 x;
    u16 y;
    s16 screenY;

    oam = gSys.oamCur;
    st = obj->state;
    x = box->x + st->prevX;
    y = box->y + st->prevY;
    if (x >= -12 && x <= 252)
    {
        screenY = y;
        if (screenY >= -12)
        {
            if (screenY <= 172)
            {
                switch ((u32)box->kind)
                {
                case 0:
                    /* attr0: bob 3 pixels every 20 frames */
                    switch (box->frame)
                    {
                    case 0:
                        *oam++ = (screenY + 3) & 0xFF;
                        break;
                    case 1:
                        *oam++ = (screenY + 6) & 0xFF;
                        break;
                    }
                    *oam++ = (x + 1) & 0x1FF;
                    if (box->timer > 20)
                    {
                        box->frame ^= 1;
                        box->timer = 0;
                    }
                    *oam++ = OAM_ATTR2_PALETTE(15) | 4;
                    break;
                case 1:
                    /* the original masks y with 0x1FF and x with 0xFF here */
                    *oam++ = (screenY + 3) & 0x1FF;
                    *oam++ = (box->x + st->prevX + 1) & 0xFF;
                    /* tile 0x11 for 40 frames, then 0x12 for 20 */
                    switch (box->frame)
                    {
                    case 0:
                        if (box->timer > 40)
                        {
                            box->frame = 1;
                            box->timer = 0;
                        }
                        break;
                    case 1:
                        if (box->timer > 20)
                        {
                            box->frame = 0;
                            box->timer = 0;
                        }
                        break;
                    }
                    *oam++ = (box->frame + 0x11) | 0xF000U;
                    break;
                case 2:
                    *oam++ = (screenY - 8) & 0xFF;
                    /* attr1: sway from x-16 to x-12 and back, slower at the far end */
                    switch (box->frame)
                    {
                    case 0:
                        *oam++ = ((x - 16) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer != 0)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 1:
                        *oam++ = ((x - 15) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer != 0)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 2:
                        *oam++ = ((x - 14) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer > 2)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 3:
                        *oam++ = ((x - 13) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer > 4)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 4:
                        *oam++ = ((x - 12) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer > 6)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 5:
                        *oam++ = ((x - 13) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer > 4)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 6:
                        *oam++ = ((x - 14) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer > 2)
                        {
                            box->frame++;
                            box->timer = 0;
                        }
                        break;
                    case 7:
                        *oam++ = ((x - 15) & 0x1FF) | OAM_ATTR1_SIZE_1;
                        if (box->timer != 0)
                        {
                            box->frame = 0;
                            box->timer = 0;
                        }
                        break;
                    }
                    *oam++ = OAM_ATTR2_PALETTE(15);
                    break;
                }
                box->timer++;
                oam++; /* attr3 is left alone */
                gSys.oamCur = oam;
            }
        }
    }
}

/* Writes one OAM entry (palette 15, attr3 left alone) for the object's sprite record at its
 * position plus offsets and the object's scroll, unless it has no style or is off screen. */
void emit_oam_entry(struct ObjWithState *obj, struct SpriteRec *ent, u16 index)
{
    struct ObjState *st;
    struct Sys *sys;
    u16 **oamCursor;
    u16 *oam;
    s32 xSum;
    s16 x;
    u16 y;
    s16 screenY;

    if ((ent->flags & SPRITE_REC_STYLE_SHOWN) != 0)
    {
        s32 ofsX = ent->ofsX;
        xSum = ent->unk34 + ofsX;
        st = obj->state;
        xSum += st->prevX;
        y = ent->unk36 + ent->ofsY + st->prevY;
        x = xSum;
        if (x >= -12 && x <= 252)
        {
            screenY = y;
            if (screenY >= -12)
            {
                if (screenY <= 172)
                {
                    sys = &gSys;
                    oamCursor = &sys->oamCur;
                    oam = *oamCursor;
                    /* attr0: y, tall shape */
                    *oam = (((u32)ent->b43 << 29) >> 31 << 15) | (screenY & 0xFF);
                    oam++;
                    /* attr1: x, 16x16 size, vertical and horizontal flip */
                    *oam = ((((u32)ent->b43 << 30) >> 31) << 14) | (x & 0x1FF) | ((ent->b42 >> 7) << 13) | (((u32)ent->b43 << 31) >> 31 << 12);
                    oam++;
                    /* attr2: tile, palette 15 */
                    *oam = (ent->b43 >> 3) | OAM_ATTR2_PALETTE(15);
                    oam += 2;
                    *oamCursor = oam;
                }
            }
        }
    }
}
