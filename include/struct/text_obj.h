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

/* TextBox.flags: bits 0-2 the frame style, bits 3-6 the pointer (none when bits 3-5 are clear), bit 7
 * whether it is mirrored, bits 8-10 its place (enum TextPointerPlace). */
#define TEXT_BOX_FRAME(flags) ((flags) & 7)

enum TextFrame
{
    TEXT_FRAME_SPEECH = 1, /* a balloon */
    TEXT_FRAME_SHOUT,      /* a jagged one */
    TEXT_FRAME_PLAQUE      /* a dark one with four rivets */
};

/* The sound of the letters (text_sound_update): what the box does to it in this frame. Bit 0: it plays. */
enum TextSoundMode
{
    TEXT_SOUND_STOP,
    TEXT_SOUND_START,
    TEXT_SOUND_HURRY, /* the rest of the page comes at once */
    TEXT_SOUND_PLAYS
};

#define TEXT_BOX_POINTER_SHOWN        0x38
#define TEXT_BOX_POINTER(flags)       (((flags) & 0x78) >> 3)
#define TEXT_BOX_POINTER_HFLIP        0x80
#define TEXT_BOX_POINTER_PLACE(flags) (((flags) & 0x700) >> 8)

/* TEXT_BOX_POINTER */
enum TextPointer
{
    TEXT_POINTER_SPEECH = 1,
    TEXT_POINTER_SHOUT = 2, /* a jagged one */
    TEXT_POINTER_SPEECH_TOO = 3,
    TEXT_POINTER_LARGE = 8 /* with one of the others: 16 pixels wide, not 8 */
};

enum TextPointerPlace
{
    TEXT_POINTER_ABOVE, /* the box, upside down */
    TEXT_POINTER_BELOW
};

#define TEXT_BOX_AUTO_CLOSE 0x800 /* the box closes when its text ends */

/* One of the 5 text boxes of a TextLayerState (text_box_open_text sets it up); starts with its text
 * printer. */
struct TextBox
{
    struct TextPrinter printer;
    u8 insert[0x14]; /* an inserted string (item name, number) */
    u8 *resumeText;  /* where the text goes on after the inserted string; 0: none */
    u32 buffer;      /* tile buffer (in tileBlock) the box is drawn into */
    u16 dirtyStart;  /* the changed bytes of the buffer, to be copied to VRAM */
    u16 dirtyLength; /* 0: none (text boxes copy the whole buffer when it is set) */
    s16 x;           /* in pixels */
    s16 y;
    u8 width; /* in tiles */
    u8 height;
    u16 waitFrames; /* the text goes on after so many frames */

    u16 flags;
    u8 filler3E[3];
    u8             : 3;
    u8 soundMode   : 2; /* enum TextSoundMode */
    u8 sound       : 3; /* index into gTextSounds */
    u16 fast       : 1; /* print the rest of the page at once */
    u16 cleared    : 1; /* just cleared: printing starts next frame */
    u16 paused     : 1; /* waits for the script (text_box_unpause) */
    u16 skipPauses : 4; /* so many of the next pauses are skipped */
    u8 vflip       : 1; /* the pointer sprite: OAM attr1 vertical flip */
    u8 hflip       : 1; /* attr1 horizontal flip */
    u8 size16      : 1; /* attr1 size 1: 16x16 for a square sprite */
    u8 tall        : 1; /* attr0 vertical shape, 8x16 at size 0 */
    u8 tile        : 5; /* attr2 tile number (palette 15) */

    s32 ofsX; /* the pointer sprite's offset from x, y */
    s32 ofsY;
};

/* Pixels above the text in a box of `height` tiles, besides 9 */
#define TEXT_TOP_GAP(height) ((height) - 4 <= 5 ? gTextBoxTopGaps[(height) - 4] : 3)

#define TEXT_BOX_COUNT 5

/* A text object (0x1BC bytes, text_layer_init): its text boxes and the background layer they are drawn on. In
 * the masks bit i stands for boxes[i]. */
struct TextLayerState
{
    struct TextBox boxes[TEXT_BOX_COUNT];

    u8 *tileBlock;
    u8 *frameTiles;
    u16 *tileMap;     /* 32 tiles a row */
    u16 *bgCnt;       /* shadow BGxCNT of its background layer */
    u16 *bgHofs;      /* shadow BGxHOFS */
    u16 *bgVofs;      /* shadow BGxVOFS */
    u32 bufferOffset; /* added to an address in the record region to get its copy in tileBlock */

    u16 scrollX; /* scroll of the moving box (text_layer_scroll_start), in pixels */
    u16 scrollY;
    s16 targetX; /* where the move ends, in 1/16 pixels, as the speed and the position */
    s16 targetY;
    s16 velX;
    s16 velY;
    s16 posX;
    s16 posY;

    s16 boxX0; /* window around the moving boxes */
    s16 boxY0;
    s16 boxX1;
    s16 boxY1;
    u16 blankTile;

    u8 openBoxes;   /* slots with an open box */
    u8 mappedBoxes; /* openBoxes when the tile map was last copied to VRAM */
    u8 busyBoxes;   /* slots whose text isn't over */
    u8 choiceBox;   /* the slot whose text waits for a key or a choice */

    u16 cursorNew   : 1; /* the cursor was just turned on */
    u16 frame       : 3; /* frames since the last character */
    u16 cursorOff   : 1; /* turn the cursor off */
    u16 skip        : 1; /* the skip key is down: print at once */
    u16 waitsForKey : 1;
    u16 bgLayer     : 2;
    u16 palette     : 4;
    u16 fontGroup   : 3;

    struct
    {
        u8           : 1;
        u8 keepMap   : 1; /* the tile map isn't copied to VRAM */
        u8 scrolling : 1; /* the boxes move to targetX, targetY */
        u8           : 5;
    } __attribute__((packed)) flags;
};

/* What the text functions work on: a text object and the heap of its tile buffers. */
struct TextLayer
{
    struct TileHeap *heap;
    struct TextLayerState *state;
};

/* gTextCursor: the choice cursor of the text boxes and the keys they react to. */
struct TextCursor
{
    u16 x;
    u16 y;
    u16 on    : 1;
    u16 kind  : 2;
    u32 frame : 3;
    u16 timer : 8;
    u16       : 2;
    u8 filler6[2];

    u16 choiceX[8]; /* cursor position of each choice */
    u16 choiceY[8];
    u16 nextKeys;   /* go on with the text */
    u16 chooseKeys; /* take the selected choice */
    u16 cancelKeys; /* take choice cancelChoice */
    u16 skipKeys;   /* print the page at once */

    u8 choice; /* the selected choice */
    u8 count;  /* number of choices */
    u8 cancelChoice;
};

/* The byte before a control code */
#define TEXT_COMMAND 0xFF

/* The bytes just below it say that the next one is a glyph of another set of the font: 0xFE of set 1, 0xFD of
 * set 2 and so on */
#define GLYPH_SET(byte)     (0xFF - (byte))
#define GLYPH_SET_BYTE(set) (0xFF - (set))
#define GLYPH_SET_LAST      5
#define GLYPH_SET_NONE      GLYPH_SET(0) /* the end of the text */

/* The control codes of the texts (after TEXT_COMMAND; 0x20 and above are the printer's own,
 * text_run_command). Those from TEXT_CODE_PLACE on have an argument. */
enum TextCode
{
    TEXT_CODE_NEW_PAGE = 1,
    TEXT_CODE_FAST = 3,      /* the rest of the page comes at once */
    TEXT_CODE_CHOICE = 4,    /* a choice starts here */
    TEXT_CODE_PAUSE = 5,     /* wait for the script (text_box_unpause) */
    TEXT_CODE_RETURN = 0x0A, /* end of an inserted string or of the whole text */

    TEXT_CODE_PLACE = 0x0B, /* the page goes to the top, the middle or the bottom of the box */
    TEXT_CODE_WAIT = 0x0C,  /* wait for that many frames */
    TEXT_CODE_MARK = 0x0D,  /* insert the mark of the option that is on, or of another one */

    TEXT_CODE_ITEM_NAME = 0x0E,
    TEXT_CODE_NUMBER = 0x0F,       /* insert the number */
    TEXT_CODE_NUMBER_WIDTH = 0x10, /* insert it right-aligned in so many digits */
    TEXT_CODE_KEY = 0x11           /* wait for a key or a choice; the argument is TextCursor.kind */
};

/* gTextInsert: what the insert codes of a text print */
struct TextInsert
{
    u32 *number;     /* TEXT_CODE_NUMBER and TEXT_CODE_NUMBER_WIDTH */
    u16 *itemId;     /* TEXT_CODE_ITEM_NAME */
    u32 *compare;    /* TEXT_CODE_MARK: the option that is on */
    u8 *resumeText;  /* where the text goes on after the inserted string; NULL: none */
    u8 string[0x24]; /* the inserted string, ended by TEXT_COMMAND, TEXT_CODE_RETURN */
};

static inline u8 text_open_boxes(struct TextLayerState *obj)
{
    return obj->openBoxes;
}

static inline bool text_box_closed(struct TextLayerState *obj, u32 slot)
{
    return BIT_IS_CLEAR(obj->openBoxes, slot);
}

struct Emotes;

extern struct TextCursor *gTextCursor;
extern struct TextInsert *gTextInsert;
extern struct Emotes *gFieldEmotes;
extern struct TextLayer *gFieldText;
extern const u8 gTextPalettes[];

#define SPRITE_EMOTE 0x8004

extern u8 gEmoteDurations[];
extern const u16 gTextSounds[];
extern const u8 gTextBoxTopGaps[];
extern const u16 gTextBoxHeights[]; /* text box height in tiles, by box size */

#endif /* GUARD_STRUCT_TEXT_OBJ_H */
