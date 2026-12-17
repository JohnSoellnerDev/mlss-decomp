#include "global.h"
#include "ram_routines.h"
#include "struct/sprite_rec.h"
#include "system/agb_main.h"
#include "text/text_box.h"
#include "text/text_window.h"
#include "struct/sys.h"

extern struct Sys gSys;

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

// SpriteRec.b43: the OAM bits emit_oam_entry takes from it (b42 bit 7 is attr1's vertical flip).
struct SpriteRecOamBits
{
    u8 hflip : 1; // attr1 bit 12
    u8 size1 : 1; // attr1 bit 14: 16x16 for a square sprite
    u8 tall : 1;  // attr0 bit 15: vertical shape, 8x16 at size 0
    u8 tile : 5;  // attr2 tile number (palette 15)
};

// SpriteRec.flags: bits 3-6 the sprite's style (set_obj_fields; none when bits 3-5 are clear),
// bit 7 horizontal flip, bits 8-10 how it is placed (0: flipped vertically, 1: at a tile row).
#define SPRITE_REC_STYLE(flags) (((flags) & 0x78) >> 3)
#define SPRITE_REC_STYLE_SHOWN 0x38 // any of bits 3-5: the sprite is drawn
#define SPRITE_REC_HFLIP 0x80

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


// The OAM write pointer in the system area.
struct SysOamCursor
{
    u8 filler0[0x880];
    u16 *oam;
};

#define OAM_ATTR1_SIZE_1  0x4000 // 16x16 for a square sprite
#define OAM_ATTR2_PALETTE(n) ((n) << 12)


/* Fills row y of the slot map, columns x to xEnd - 1, with the fill tile. */
static inline void fill_map_row(struct ObjWithState *obj, u16 y, u16 x, u8 xEnd)
{
    for (; x < xEnd; x++)
        ((u16 *)obj->state->map)[(y << 5) + x] = obj->state->fillValue;
}

extern u16 gUnk_02000048[];

extern u16 gUnk_02000010;
extern u16 gUnk_02000012;
extern u16 gUnk_02000040[];

extern u8 *gUnk_03000FB4;
extern u8 tile_shift_copy[];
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
#define BOX_DMA_COPY(dma, src, dst)       \
    {                                     \
        (dma)[0] = (u32)(src);            \
        (dma)[1] = (u32)(dst);            \
        (dma)[2] = 0x84000008;            \
        (void)(dma)[2];                   \
    }

void draw_obj_dma_tiles(struct ObjWithState *obj, u32 target, s16 x, s16 y, u8 w, u8 h)
{
    vu32 *dma;
    u8 *src;
    u8 *buf;
    u32 wp1;
    void (*fn)();

    src = *(u8 **)((u8 *)obj->state + 0x180);
    wp1 = (u8)(w + 1);
    buf = heap_alloc_raw(1, 0x80, gHeapTagTiles);
    dma = (vu32 *)REG_ADDR_DMA3SAD;

    box_dma_copy(dma, src + 0xC0, buf);
    BOX_DMA_COPY(dma, src + 0xE0, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x40, buf + 0x40);
    fn = (void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy));
    {
        u32 left = ((u32)x << 16) >> 16;

        fn(target, buf, left, (u16)(((s32)((u32)y << 16) >> 16) + 4), wp1, 3);
    }

    box_dma_copy(dma, src + 0x40, buf);
    box_dma_copy(dma, src + 0x100, buf + 0x20);
    box_dma_copy(dma, src + 0x120, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, (u16)((w - 3) * 8 + ((s32)((u32)x << 16) >> 16)), (u16)(((s32)((u32)y << 16) >> 16) + 4), wp1, 3);

    ((void (*)())(gUnk_03000FB4 + ((u32)tile_column_copy - (u32)tile_shift_copy)))(target, buf, 0x18, (u16)(((s32)((u32)y << 16) >> 16) + 4), wp1, (u16)(w - 5));

    box_dma_copy(dma, src + 0x140, buf);
    box_dma_copy(dma, src + 0x160, buf + 0x20);
    box_dma_copy(dma, src + 0x60, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, (u16)(((s32)((u32)y << 16) >> 16) + (h - 1) * 8 - 4), wp1, 3);

    box_dma_copy(dma, src + 0x60, buf);
    box_dma_copy(dma, src + 0x180, buf + 0x20);
    box_dma_copy(dma, src + 0x1A0, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, (u16)((w - 3) * 8 + ((s32)((u32)x << 16) >> 16)), (u16)(((s32)((u32)y << 16) >> 16) + (h - 1) * 8 - 4), wp1, 3);

    ((void (*)())(gUnk_03000FB4 + ((u32)tile_column_copy - (u32)tile_shift_copy)))(target, buf, 0x18, (u16)(((s32)((u32)y << 16) >> 16) + (h - 1) * 8 - 4), wp1, (u16)(w - 5));

    box_dma_copy(dma, src + 0x80, buf);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_column - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, (u16)(((s32)((u32)y << 16) >> 16) + 0xC), wp1, (u16)(h - 3));

    box_dma_copy(dma, src + 0xA0, buf);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_column - (u32)tile_shift_copy)))(target, buf, (u16)(((s32)((u32)x << 16) >> 16) + (w - 1) * 8), (u16)(((s32)((u32)y << 16) >> 16) + 0xC), wp1, (u16)(h - 3));

    heap_free(buf);
}

extern u8 *gUnk_03000FB4;
extern u8 tile_shift_copy[];
extern u8 tile_shift_upload[];
extern u8 tile_shift_merge[];
extern u8 tile_shift_copy_wide[];

extern const u8 gHeapTagTiles[];



void upload_box_frame(struct ObjWithState *obj, u32 target, s16 x, s16 y, u8 w, u8 h)
{
    vu32 *dma;
    u8 *src;
    u8 *buf;
    u32 wp1;
    void (*fn)();
    s32 col;

    src = *(u8 **)((u8 *)obj->state + 0x180);
    wp1 = (u8)(w + 1);
    buf = heap_alloc_raw(1, 0x80, gHeapTagTiles);
    dma = (vu32 *)REG_ADDR_DMA3SAD;

    BOX_DMA_COPY(dma, src + 0x320, buf);
    BOX_DMA_COPY(dma, src + 0x340, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x1C0, buf + 0x40);
    {
        void (*upload)() = (void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy));
        u32 left = ((u32)x << 16) >> 16;

        upload(target, buf, left, ((u32)y << 16) >> 16, wp1, 3);
    }

    BOX_DMA_COPY(dma, src + 0x300, buf);
    ((void (*)())gUnk_03000FB4)(target, buf, ((u32)x << 16) >> 16, (u16)(((s32)((u32)y << 16) >> 16) + 8), wp1);

    BOX_DMA_COPY(dma, src + 0x3E0, buf);
    BOX_DMA_COPY(dma, src + 0x400, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x220, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, (u16)(((s32)((u32)y << 16) >> 16) + (h - 1) * 8), wp1, 3);

    BOX_DMA_COPY(dma, src + 0x3C0, buf);
    ((void (*)())gUnk_03000FB4)(target, buf, ((u32)x << 16) >> 16, (u16)(((s32)((u32)y << 16) >> 16) + (h - 2) * 8), wp1);

    BOX_DMA_COPY(dma, src + 0x200, buf);
    BOX_DMA_COPY(dma, src + 0x360, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x380, buf + 0x40);
    fn = (void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy));
    col = (w - 3) * 8;
    fn(target, buf, (u16)(((s32)((u32)x << 16) >> 16) + col), ((u32)y << 16) >> 16, wp1, 3);

    BOX_DMA_COPY(dma, src + 0x3A0, buf);
    ((void (*)())gUnk_03000FB4)(target, buf, (u16)(((s32)((u32)x << 16) >> 16) + (w - 1) * 8), (u16)(((s32)((u32)y << 16) >> 16) + 8), wp1);

    BOX_DMA_COPY(dma, src + 0x260, buf);
    BOX_DMA_COPY(dma, src + 0x420, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x440, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, (u16)(((s32)((u32)x << 16) >> 16) + col), (u16)(((s32)((u32)y << 16) >> 16) + (h - 1) * 8), wp1, 3);

    BOX_DMA_COPY(dma, src + 0x460, buf);
    ((void (*)())gUnk_03000FB4)(target, buf, (u16)(((s32)((u32)x << 16) >> 16) + (w - 1) * 8), (u16)(((s32)((u32)y << 16) >> 16) + (h - 2) * 8), wp1);

    BOX_DMA_COPY(dma, src + 0x280, buf);
    BOX_DMA_COPY(dma, src + 0x2A0, buf + 0x20);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_copy_wide - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, (u16)(((s32)((u32)y << 16) >> 16) + 0x10), wp1, 2, (u16)((u32)(h - 3) >> 1));

    BOX_DMA_COPY(dma, src + 0x1C0, buf);
    BOX_DMA_COPY(dma, src + 0x1E0, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x200, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_merge - (u32)tile_shift_copy)))(target, buf, (u16)(((s32)((u32)x << 16) >> 16) + 0x18), ((u32)y << 16) >> 16, wp1, 3, (u16)((w - 4) / 3));

    BOX_DMA_COPY(dma, src + 0x220, buf);
    BOX_DMA_COPY(dma, src + 0x240, buf + 0x20);
    BOX_DMA_COPY(dma, src + 0x260, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_merge - (u32)tile_shift_copy)))(target, buf, (u16)(((s32)((u32)x << 16) >> 16) + 0x18), (u16)(((s32)((u32)y << 16) >> 16) + (h - 1) * 8), wp1, 3, (u16)((w - 4) / 3));

    BOX_DMA_COPY(dma, src + 0x2C0, buf);
    BOX_DMA_COPY(dma, src + 0x2E0, buf + 0x20);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_copy_wide - (u32)tile_shift_copy)))(target, buf, (u16)(((s32)((u32)x << 16) >> 16) + (w - 1) * 8), (u16)(((s32)((u32)y << 16) >> 16) + 0x10), wp1, 2, (u16)((u32)(h - 3) >> 1));

    heap_free(buf);
}

extern u8 tile_column_copy[];
extern u8 tile_shift_column[];
void dma_tile_upload(struct ObjWithState *obj, u32 target, s16 x, s16 y, u8 w, u8 h)
{
    vu32 *dma;
    u8 *src;
    u8 *buf;
    u32 wp1;

    src = *(u8 **)((u8 *)obj->state + 0x180);
    wp1 = (u8)(w + 1);
    buf = heap_alloc_raw(1, 0x80, gHeapTagTiles);
    dma = (vu32 *)REG_ADDR_DMA3SAD;

    box_dma_copy(dma, src + 0x480, buf);
    BOX_DMA_COPY(dma, src + 0x4A0, buf + 0x20);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, ((u32)y << 16) >> 16, wp1, 2);

    box_dma_copy(dma, src + 0x4A0, buf);
    box_dma_copy(dma, src + 0x4C0, buf + 0x20);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, (u16)((w - 2) * 8 + ((s32)((u32)x << 16) >> 16)), ((u32)y << 16) >> 16, wp1, 2);

    ((void (*)())(gUnk_03000FB4 + ((u32)tile_column_copy - (u32)tile_shift_copy)))(target, buf, 0x10, ((u32)y << 16) >> 16, wp1, (u16)(w - 3));

    box_dma_copy(dma, src + 0x540, buf);
    box_dma_copy(dma, src + 0x560, buf + 0x20);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, (u16)((h - 1) * 8 + ((s32)((u32)y << 16) >> 16)), wp1, 2);

    box_dma_copy(dma, src + 0x560, buf);
    box_dma_copy(dma, src + 0x580, buf + 0x20);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, (u16)((w - 2) * 8 + ((s32)((u32)x << 16) >> 16)), (u16)((h - 1) * 8 + ((s32)((u32)y << 16) >> 16)), wp1, 2);

    ((void (*)())(gUnk_03000FB4 + ((u32)tile_column_copy - (u32)tile_shift_copy)))(target, buf, 0x10, (u16)((h - 1) * 8 + ((s32)((u32)y << 16) >> 16)), wp1, (u16)(w - 3));

    box_dma_copy(dma, src + 0x4E0, buf);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_column - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, (u16)(((s32)((u32)y << 16) >> 16) + 8), wp1, (u16)(h - 2));

    box_dma_copy(dma, src + 0x520, buf);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_column - (u32)tile_shift_copy)))(target, buf, (u16)(((s32)((u32)x << 16) >> 16) + (w - 1) * 8), (u16)(((s32)((u32)y << 16) >> 16) + 8), wp1, (u16)(h - 2));

    heap_free(buf);
}

/*
 * Sets up a sprite record's OAM bits and offsets from its flags word (SpriteRec.flags): placing
 * mode 0 flips it vertically, mode 1 puts it at tile row `row`; bit 7 flips it horizontally, and
 * the style picks the tile and size: 1 and 3 tile 5, 2 tile 7 (8x16, centred 4 pixels left of `x`),
 * 9 and 11 tile 9, 10 tile 13 (16x16, centred 8 pixels left). Other modes are left alone.
 */
void set_obj_fields(u32 unused0, struct SpriteRec *rec, u32 unused2, u32 unused3, u8 row, u16 x, u16 flags)
{
    s32 mode;
    s32 style;
    u8 b42;
    u32 hflip;

    if ((flags & 0x38) != 0)
    {
        mode = (flags & 0x700) >> 8;
        if (mode <= 1)
        {
            if (mode >= 0)
            {
                rec->ofsX = x;
                hflip = (flags & SPRITE_REC_HFLIP) >> 7;
                ((struct SpriteRecOamBits *)&rec->b43)->hflip = hflip;
                if (mode == 0)
                {
                    b42 = rec->b42;
                    b42 |= 0x80; /* attr1 vertical flip */
                    rec->b42 = b42;
                }
                else
                {
                    rec->ofsY = (u32)row << 3;
                }
                rec->ofsY -= 8;
                style = SPRITE_REC_STYLE(flags);
                switch (style)
                {
                case 1:
                case 3:
                    ((struct SpriteRecOamBits *)&rec->b43)->tile = 5;
                    ((struct SpriteRecOamBits *)&rec->b43)->tall = 1;
                    rec->ofsX -= 4;
                    break;
                case 9:
                case 11:
                    ((struct SpriteRecOamBits *)&rec->b43)->tile = 9;
                    ((struct SpriteRecOamBits *)&rec->b43)->size1 = 1;
                    rec->ofsX -= 8;
                    break;
                case 2:
                    ((struct SpriteRecOamBits *)&rec->b43)->tile = 7;
                    ((struct SpriteRecOamBits *)&rec->b43)->tall = 1;
                    rec->ofsX -= 4;
                    break;
                case 10:
                    ((struct SpriteRecOamBits *)&rec->b43)->tile = 13;
                    ((struct SpriteRecOamBits *)&rec->b43)->size1 = 1;
                    rec->ofsX -= 8;
                    break;
                default:
                    break;
                }
            }
        }
    }
}

extern void (*gUnk_03000F8C)(u32, u32, u32, u32, u32, u32, u32);
extern const u8 gHeightTable[];

/* The rectangle fills of code_080E9020.c (fill_rect_55, fill_rect_88, unknown_thumb_080e9a64),
 * inlined: fill the tile rectangle at (x, y), cols x rows tiles, with a pattern. */
static inline void slot_fill_55(s16 x, s16 y, u8 cols, u8 rows, u32 tiles)
{
    gUnk_03000F8C(tiles, (u8)(cols + 1), x + 8, y + 8,
                  x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8, 0x55555555);
}

static inline void slot_fill_88(s16 x, s16 y, u8 cols, u8 rows, u32 tiles)
{
    gUnk_03000F8C(tiles, (u8)(cols + 1), x + 8, y + 8,
                  x + (u16)(cols - 1) * 8, y + (u16)(rows - 1) * 8, 0x88888888);
}

static inline void slot_fill_0(s16 x, s16 y, u8 cols, u8 rows, u32 tiles)
{
    gUnk_03000F8C(tiles, (u8)(cols + 1), x, y, x + (cols << 3), y + (rows << 3), 0);
}

/* Draws the slot's rectangle of tiles (the fill depends on rect.mode: 1-2 use slot_fill_55, 3 uses
   slot_fill_88, anything else slot_fill_0), copies those tiles to the object's VRAM block, then
   resets the slot's flags, bumps its update count and sets its height from the rectangle's rows. */
void slot_tile_upload_draw_obj_tiles(struct ObjWithState *obj, struct SlotRec *rec)
{
    struct SlotRec *slot;
    s32 yInTile;

    switch (rec->rect.mode & 7)
    {
    case 1:
    case 2:
        slot_fill_55((s16)rec->rect.x % 8, (s16)rec->rect.y % 8, rec->rect.cols, rec->rect.rows, rec->unk2C);
        break;
    case 3:
        slot_fill_88((s16)rec->rect.x % 8, (s16)rec->rect.y % 8, rec->rect.cols, rec->rect.rows, rec->unk2C);
        break;
    default:
        slot_fill_0((s16)rec->rect.x % 8, (s16)rec->rect.y % 8, rec->rect.cols, rec->rect.rows, rec->unk2C);
        break;
    }
    dma_copy_or_queue((void *)rec->unk2C, (void *)(rec->unk2C - obj->state->unk194),
                      (rec->rect.cols + 1) * ((rec->rect.rows + 1) << 2) << 3, 0x20, 0);
    slot = rec;
    slot->unkC = 0;
    yInTile = (s16)((s16)slot->rect.y % 8);
    slot->unkD = yInTile + 9 + (slot->rect.rows - 4 <= 5 ? gHeightTable[slot->rect.rows - 4] : 3);
    ((struct SlotRecFlags12 *)&slot->flags12)->b5 = 0;
    slot->unk8++;
    ((struct SlotRecFlags12 *)&slot->flags12)->b0 = 0;
    ((struct SlotRecFlags12 *)&slot->flags12)->b1 = 0;
    ((struct SlotRecFlags12 *)&slot->flags12)->b2_3 = 0;
    ((struct SlotRecFlags12 *)&slot->flags12)->b4 = 1;
}
