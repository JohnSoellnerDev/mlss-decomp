#include "global.h"
#include "ram_routines.h"

void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);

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

// Sprite record of an object (the 0x4C-byte slot records are separate): position, flags and
// the two signed offsets added to the position when the entry is emitted.
struct SpriteRec
{
    u8 filler0[0x34];
    u16 x;
    u16 y;
    u8 filler38[0x3C - 0x38];
    u16 flags;
    u8 filler3E[0x42 - 0x3E];
    u8 b42;
    u8 b43;
    s32 ofsX;
    s32 ofsY;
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

extern u8 gSys[];

// The OAM write pointer in the system area.
struct SysOamCursor
{
    u8 filler0[0x880];
    u16 *oam;
};

#define OAM_ATTR1_SIZE_1  0x4000 // 16x16 for a square sprite
#define OAM_ATTR2_PALETTE(n) ((n) << 12)

void free_list_move(void *head, void *block);

/* Fills row y of the slot map, columns x to xEnd - 1, with the fill tile. */
static inline void fill_map_row(struct ObjWithState *obj, u16 y, u16 x, u8 xEnd)
{
    for (; x < xEnd; x++)
        ((u16 *)obj->state->map)[(y << 5) + x] = obj->state->fillValue;
}

NONMATCH("asm/code_080E76A4/clear_active_slot_rects.s", void clear_active_slot_rects(struct ObjWithState *obj))
{
    struct ObjState *st;
    struct ObjState *cells;
    u16 i;
    u8 inactive;
    u8 colEnd;
    u16 col;
    u8 rowEnd;
    u16 x;
    u16 y;
    struct SlotRec *rec;

    rec = (struct SlotRec *)obj->state;
    for (i = 0; i < 5; i++, rec = (struct SlotRec *)((u8 *)rec + 0x4C))
    {
        st = obj->state;
        inactive = ((st->slotMask >> i) ^ 1) & 1;
        if (inactive == 0)
        {
            col = (s16)rec->rect.x >> 3;
            y = (s16)rec->rect.y >> 3;
            colEnd = rec->rect.cols + col + 1;
            rowEnd = rec->rect.rows + y + 1;
            free_list_move(obj->head, (void *)(rec->unk2C - st->unk194));
            rec->unk2C = 0;
            if (y < rowEnd)
            {
                cells = obj->state;
                for (; y < rowEnd; y++)
                {
                    for (x = col; x < colEnd; x++)
                    {
                        ((u16 *)cells->map)[(y << 5) + x] = cells->fillValue;
                    }
                }
            }
            rec->unk8 = 0;
            st = obj->state;
        }
    }
    st->unk1B4 = 0;
    st->slotMask = 0;
    st = obj->state;
    if (st->flags & 4)
    {
        *(u16 *)0x02000000 ^= 0x2000;
        *st->hofs = 0;
        *st->vofs = 0;
        st->prevY = 0;
        st->prevX = 0;
        ((struct FlagBits8 *)&st->flags)->bit2 = 0;
    }
}
END_NONMATCH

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
        free_list_move(obj->head, (void *)(slotRec->unk2C - state->unk194));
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

    oam = ((struct SysOamCursor *)gSys)->oam;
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
                ((struct SysOamCursor *)gSys)->oam = oam;
            }
        }
    }
}

/* Writes one OAM entry (palette 15, attr3 left alone) for the object's sprite record at its
 * position plus offsets and the object's scroll, unless it has no style or is off screen. */
void emit_oam_entry(struct ObjWithState *obj, struct SpriteRec *ent)
{
    struct ObjState *st;
    u8 *sys;
    u16 **oamCursor;
    u16 *oam;
    s32 xSum;
    s16 x;
    u16 y;
    s16 screenY;

    if ((ent->flags & SPRITE_REC_STYLE_SHOWN) != 0)
    {
        s32 ofsX = ent->ofsX;
        xSum = ent->x + ofsX;
        st = obj->state;
        xSum += st->prevX;
        y = ent->y + ent->ofsY + st->prevY;
        x = xSum;
        if (x >= -12 && x <= 252)
        {
            screenY = y;
            if (screenY >= -12)
            {
                if (screenY <= 172)
                {
                    sys = gSys;
                    oamCursor = &((struct SysOamCursor *)sys)->oam;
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

extern u8 *gUnk_03000FB4;
extern u8 tile_shift_copy[];
extern u8 tile_shift_upload[];
extern u8 tile_column_copy[];
extern u8 tile_shift_column[];
extern const u8 gHeapTagTiles[];
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void heap_free(void *p);

// One DMA3 transfer of 0x20 words (8x32 units): source, destination, control, then read the control back.
static inline void box_dma_copy(vu32 *dma, u8 *src, u8 *dst)
{
    dma[0] = (u32)src;
    dma[1] = (u32)dst;
    dma[2] = 0x84000008;
    (void)dma[2];
}

NONMATCH("asm/code_080E76A4/draw_obj_dma_tiles.s", void draw_obj_dma_tiles(struct ObjWithState *obj, u32 target, u16 x, u16 y, u8 w, u8 h))
{
    vu32 *dma;
    u8 *src;
    u8 *buf;
    u32 wp1;

    src = *(u8 **)((u8 *)obj->state + 0x180);
    wp1 = (u8)(w + 1);
    buf = heap_alloc_raw(1, 0x80, gHeapTagTiles);
    dma = (vu32 *)REG_ADDR_DMA3SAD;

    box_dma_copy(dma, src + 0xC0, buf);
    box_dma_copy(dma, src + 0xE0, buf + 0x20);
    box_dma_copy(dma, src + 0x40, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, (u16)(((s32)((u32)y << 16) >> 16) + 4), wp1, 3);

    box_dma_copy(dma, src + 0x40, buf);
    box_dma_copy(dma, src + 0x100, buf + 0x20);
    box_dma_copy(dma, src + 0x120, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, (u16)((w - 3) * 8 + ((s32)((u32)x << 16) >> 16)), (u16)(((s32)((u32)y << 16) >> 16) + 4), wp1, 3);

    ((void (*)())(gUnk_03000FB4 + ((u32)tile_column_copy - (u32)tile_shift_copy)))(target, buf, 0x18, (u16)(((s32)((u32)y << 16) >> 16) + 4), wp1, (u16)(w - 5));

    box_dma_copy(dma, src + 0x140, buf);
    box_dma_copy(dma, src + 0x160, buf + 0x20);
    box_dma_copy(dma, src + 0x60, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, (u16)((h - 1) * 8 + ((s32)((u32)y << 16) >> 16) - 4), wp1, 3);

    box_dma_copy(dma, src + 0x60, buf);
    box_dma_copy(dma, src + 0x180, buf + 0x20);
    box_dma_copy(dma, src + 0x1A0, buf + 0x40);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, (u16)((w - 3) * 8 + ((s32)((u32)x << 16) >> 16)), (u16)((h - 1) * 8 + ((s32)((u32)y << 16) >> 16) - 4), wp1, 3);

    ((void (*)())(gUnk_03000FB4 + ((u32)tile_column_copy - (u32)tile_shift_copy)))(target, buf, 0x18, (u16)((h - 1) * 8 + ((s32)((u32)y << 16) >> 16) - 4), wp1, (u16)(w - 5));

    box_dma_copy(dma, src + 0x80, buf);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_column - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, (u16)(((s32)((u32)y << 16) >> 16) + 0xC), wp1, (u16)(h - 3));

    box_dma_copy(dma, src + 0xA0, buf);
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_column - (u32)tile_shift_copy)))(target, buf, (u16)((w - 1) * 8 + ((s32)((u32)x << 16) >> 16)), (u16)(((s32)((u32)y << 16) >> 16) + 0xC), wp1, (u16)(h - 3));

    heap_free(buf);
}
END_NONMATCH

extern u8 *gUnk_03000FB4;
extern u8 tile_shift_copy[];
extern u8 tile_shift_upload[];
extern u8 tile_shift_merge[];
extern u8 tile_shift_copy_wide[];

/* box_dma_copy as a macro: the source is stored before the destination is computed. */
#define BOX_DMA_COPY(dma, src, dst)       \
    {                                     \
        (dma)[0] = (u32)(src);            \
        (dma)[1] = (u32)(dst);            \
        (dma)[2] = 0x84000008;            \
        (void)(dma)[2];                   \
    }
extern const u8 gHeapTagTiles[];
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void heap_free(void *p);



NONMATCH("asm/code_080E76A4/upload_box_frame.s", void upload_box_frame(struct ObjWithState *obj, u32 target, u16 x, u16 y, u8 w, u8 h))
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
    ((void (*)())(gUnk_03000FB4 + ((u32)tile_shift_upload - (u32)tile_shift_copy)))(target, buf, ((u32)x << 16) >> 16, ((u32)y << 16) >> 16, wp1, 3);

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
END_NONMATCH

extern u8 tile_column_copy[];
extern u8 tile_shift_column[];
NONMATCH("asm/code_080E76A4/dma_tile_upload.s", void dma_tile_upload(struct ObjWithState *obj, u32 target, u16 x, u16 y, u8 w, u8 h))
{
    vu32 *dma;
    u8 *src;
    u8 *buf;
    u32 wp1;

    dma = (vu32 *)REG_ADDR_DMA3SAD;
    src = *(u8 **)((u8 *)obj->state + 0x180);
    wp1 = (u8)(w + 1);
    buf = heap_alloc_raw(1, 0x80, gHeapTagTiles);

    box_dma_copy(dma, src + 0x480, buf);
    box_dma_copy(dma, src + 0x4A0, buf + 0x20);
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
END_NONMATCH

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
