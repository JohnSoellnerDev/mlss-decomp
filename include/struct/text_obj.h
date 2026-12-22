#ifndef GUARD_STRUCT_TEXT_OBJ_H
#define GUARD_STRUCT_TEXT_OBJ_H

#include "global.h"
#include "struct/text_printer.h"

struct TileHeapBlock
{
    struct TileHeapBlock *next;
    u32 start;
    u32 size;
};

/* An allocator for a region of VRAM, the tiles of a text layer. The block records are kept outside of it. */
struct TileHeap
{
    struct TileHeapBlock *used;
    struct TileHeapBlock *free;  /* sorted by address */
    struct TileHeapBlock *spare; /* unused records */
    struct TileHeapBlock *records;
};

/* TextSlot.flags: bits 0-2 the frame style, bits 3-6 the pointer sprite's style (none when bits 3-5 are
 * clear), bits 8-10 how it is placed (0: flipped vertically, 1: at a tile row). */
#define TEXT_SLOT_FRAME(flags) ((flags) & 7)
#define TEXT_SLOT_STYLE_SHOWN 0x38
#define TEXT_SLOT_STYLE(flags) (((flags) & 0x78) >> 3)
#define TEXT_SLOT_HFLIP 0x80
#define TEXT_SLOT_AUTO_CLOSE 0x800 /* the box closes when its text ends */

/* One of the 5 text boxes of a TextObj (draw_text_box sets it up); starts with its text printer. */
struct TextSlot
{
    struct TextPrinter printer;
    u8 insert[0x14]; /* an inserted string (item name, number) */
    u8 *resumeText;  /* where the text goes on after the inserted string; 0: none */
    u32 buffer;      /* tile buffer (in textBlock) the box is drawn into */
    u16 dirtyStart;  /* the changed bytes of the buffer, to be copied to VRAM */
    u16 dirtyLength; /* 0: none (text boxes copy the whole buffer when it is set) */
    s16 x;     /* in pixels */
    s16 y;
    u8 width; /* in tiles */
    u8 height;
    u16 waitFrames; /* the text goes on after so many frames */
    u16 flags;
    u8 filler3E[3];
    u8 unk41_lo : 3;
    u8 soundMode : 2; /* mode the text sound was last given (text_mode_update) */
    u8 sound : 3;     /* index into gTextModeTable */
    u16 fast : 1;     /* print the rest of the page at once */
    u16 cleared : 1;  /* just cleared: printing starts next frame */
    u16 paused : 1;   /* waits for the script (bump_record) */
    u16 skipPauses : 4; /* so many of the next pauses are skipped */
    u8 vflip : 1;     /* the pointer sprite: OAM attr1 vertical flip */
    u8 hflip : 1;     /* attr1 horizontal flip */
    u8 size16 : 1;    /* attr1 size 1: 16x16 for a square sprite */
    u8 tall : 1;      /* attr0 vertical shape, 8x16 at size 0 */
    u8 tile : 5;      /* attr2 tile number (palette 15) */
    s32 ofsX;         /* the pointer sprite's offset from x, y */
    s32 ofsY;
};

#define TEXT_SLOT_COUNT 5

/* A text object (0x1BC bytes, init_text_obj): its text boxes and the background layer they are drawn on. In the
 * slot masks bit i stands for slots[i]. */
struct TextObj
{
    struct TextSlot slots[TEXT_SLOT_COUNT];
    u8 *textBlock;
    u8 *frameTiles;
    u16 *tileMap;     /* 32 tiles a row */
    u16 *bgCnt;       /* shadow BGxCNT of its background layer */
    u16 *bgHofs;      /* shadow BGxHOFS */
    u16 *bgVofs;      /* shadow BGxVOFS */
    u32 bufferOffset; /* added to an address in the record region to get its copy in textBlock */
    u16 scrollX;      /* scroll of the moving box (set_box_and_flags), in pixels */
    u16 scrollY;
    u16 targetX; /* where the move ends, in 1/16 pixels, as the speed and the position */
    u16 targetY;
    u16 velX;
    u16 velY;
    u16 posX;
    u16 posY;
    s16 boxX0; /* window around the moving boxes */
    s16 boxY0;
    s16 boxX1;
    s16 boxY1;
    u16 blankTile;
    u8 visibleSlots; /* slots with an open box */
    u8 mappedSlots;  /* visibleSlots when the tile map was last copied to VRAM */
    u8 busySlots;    /* slots whose text isn't over */
    u8 choiceSlot;   /* the slot whose text waits for a key or a choice */
    u16 cursorNew : 1; /* the cursor was just turned on */
    u16 frame : 3;     /* frames since the last character */
    u16 cursorOff : 1; /* turn the cursor off */
    u16 skip : 1;      /* the skip key is down: print at once */
    u16 waitsForKey : 1;
    u16 bgLayer : 2;
    u16 palette : 4;
    u16 fontGroup : 3;

    union
    {
        u8 byte;

        struct
        {
            u8 unk0 : 1;
            u8 keepMap : 1; /* the tile map isn't copied to VRAM */
            u8 scrolling : 1; /* the boxes move to targetX, targetY */
            u8 unk3 : 5;
        } bits;
    } flags;

    u8 filler1B9[0x1BC - 0x1B9];
};

/* What the text functions work on: a text object and the heap of its tile buffers. */
struct TextHolder
{
    struct TileHeap *heap;
    struct TextObj *obj;
};

/* gTextBoxState: the choice cursor of the text boxes and the keys they react to. */
struct TextCursor
{
    u16 x;
    u16 y;
    u16 on : 1;
    u16 kind : 2;
    u32 frame : 3;
    u16 timer : 8;
    u16 unk5_6 : 2;
    u8 filler6[2];
    u16 choiceX[8]; /* cursor position of each choice */
    u16 choiceY[8];
    u16 nextKeys;   /* go on with the text */
    u16 chooseKeys; /* take the selected choice */
    u16 cancelKeys; /* take choice cancelChoice */
    u16 skipKeys;   /* print the page at once */
    u8 choice;      /* the selected choice */
    u8 count;       /* number of choices */
    u8 cancelChoice;
};

/* gTextInsertState: what the insert codes of a text print */
struct TextInsert
{
    u32 *number; /* TEXT_CODE_NUMBER and TEXT_CODE_NUMBER_WIDTH */
    u16 *itemId; /* TEXT_CODE_ITEM_NAME */
    u32 *compare; /* a code that skips text compares its argument with it */
    u8 *resumeText; /* where the text goes on after the inserted string; NULL: none */
    u8 string[0x24]; /* the inserted string, ended by 0xFF, TEXT_CODE_RETURN */
};

static inline u8 text_visible_slots(struct TextObj *obj)
{
    return obj->visibleSlots;
}

static inline u8 text_box_closed(struct TextObj *obj, u32 slot)
{
    return ((obj->visibleSlots >> slot) ^ 1) & 1;
}

#endif // GUARD_STRUCT_TEXT_OBJ_H
