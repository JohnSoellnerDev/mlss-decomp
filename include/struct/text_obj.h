#ifndef GUARD_STRUCT_TEXT_OBJ_H
#define GUARD_STRUCT_TEXT_OBJ_H

#include "global.h"
#include "struct/text_printer.h"

struct TextCursor;

struct TileHeapBlock
{
    TileHeapBlock *next;
    u8 *start;
    u32 size;
};

/* An allocator for a region of VRAM, the tiles of a text layer. The block records are kept outside of it. */
class TileHeap
{
public:
    TileHeapBlock *used;
    TileHeapBlock *free;  /* sorted by address */
    TileHeapBlock *spare; /* unused records */
    TileHeapBlock *records;

    TileHeap(u32 start, u32 size, u32 count);
    ~TileHeap();
    void release(u8 *blockStart);
    u8 *alloc(u32 wanted);
};

enum TextFrame
{
    TEXT_FRAME_SPEECH = 1, /* a balloon */
    TEXT_FRAME_SHOUT,      /* a jagged one */
    TEXT_FRAME_PLAQUE      /* a dark one with four rivets */
};

/* The sound of the letters (TextLayer::sound_update): what the box does to it in this frame. Bit 0: it
 * plays. */
enum TextSoundMode
{
    TEXT_SOUND_STOP,
    TEXT_SOUND_START,
    TEXT_SOUND_HURRY, /* the rest of the page comes at once */
    TEXT_SOUND_PLAYS
};

#define TEXT_BOX_POINTER_SHOWN 0x38
#define TEXT_BOX_POINTER_HFLIP 0x80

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

/* One of the 5 text boxes of a TextLayerState (TextLayer::box_open_text sets it up); starts with its text
 * printer. */
struct TextBox
{
    TextPrinter printer;
    u8 insert[0x14]; /* an inserted string (item name, number) */
    u8 *resumeText;  /* where the text goes on after the inserted string; 0: none */
    u8 *buffer;      /* tile buffer (in tileBlock) the box is drawn into */
    u16 dirtyStart;  /* the changed bytes of the buffer, to be copied to VRAM */
    u16 dirtyLength; /* 0: none (text boxes copy the whole buffer when it is set) */
    s16 x;           /* in pixels */
    s16 y;
    u8 width; /* in tiles */
    u8 height;
    u16 waitFrames; /* the text goes on after so many frames */

    u16 flags;
    u8 filler3E[3];
    u32            : 3;
    u32 soundMode  : 2; /* enum TextSoundMode */
    u32 sound      : 3; /* index into gTextSounds */
    u32 fast       : 1; /* print the rest of the page at once */
    u32 cleared    : 1; /* just cleared: printing starts next frame */
    u32 paused     : 1; /* waits for the script (TextLayer::box_unpause) */
    u32 skipPauses : 4; /* so many of the next pauses are skipped */
    u32 vflip      : 1; /* the pointer sprite: OAM attr1 vertical flip */
    u32 hflip      : 1; /* attr1 horizontal flip */
    u32 size16     : 1; /* attr1 size 1: 16x16 for a square sprite */
    u32 tall       : 1; /* attr0 vertical shape, 8x16 at size 0 */
    u32 tile       : 5; /* attr2 tile number (palette 15) */

    s32 ofsX; /* the pointer sprite's offset from x, y */
    s32 ofsY;
};

#define TEXT_BOX_COUNT 5

/* A text object (0x1BC bytes, TextLayer()): its text boxes and the background layer they are drawn on. In
 * the masks bit i stands for boxes[i]. */
struct TextLayerState
{
    TextBox boxes[TEXT_BOX_COUNT];

    u8 *tileBlock;
    u8 *frameTiles;
    u16 *tileMap;     /* 32 tiles a row */
    vu16 *bgCnt;      /* shadow BGxCNT of its background layer */
    vu16 *bgHofs;     /* shadow BGxHOFS */
    vu16 *bgVofs;     /* shadow BGxVOFS */
    u32 bufferOffset; /* added to an address in the record region to get its copy in tileBlock */

    u16 scrollX; /* scroll of the moving box (TextLayer::scroll_start), in pixels */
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

    u32 cursorNew   : 1; /* the cursor was just turned on */
    u32 frame       : 3; /* frames since the last character */
    u32 cursorOff   : 1; /* turn the cursor off */
    u32 skip        : 1; /* the skip key is down: print at once */
    u32 waitsForKey : 1;
    u32 bgLayer     : 2;
    u32 palette     : 4;
    u32 fontGroup   : 3;
    u32             : 1;
    u32 keepMap     : 1; /* the tile map isn't copied to VRAM */
    u32 scrolling   : 1; /* the boxes move to targetX, targetY */
};

/* What the text functions work on: a text object and the heap of its tile buffers. */
class TextLayer
{
public:
    TileHeap *heap;
    TextLayerState *state;

    TextLayer(u32 regionBase, u32 regionSize, u32 recordCount);
    ~TextLayer();

    /* The background the text is on */
    void set_bg(u8 bg, u8 palette, u16 *tileMap, u8 fontGroup, u16 blankTile, s32 *number, u16 *itemId,
                s32 *compare);
    void copy_maps(u8 mask);
    TileHeap *get_heap();

    /* Opening and closing the boxes */
    void box_open_text(u8 index, s16 x, s16 y, u8 width, u8 height, u16 pointerX, u16 flags, u8 sound,
                       u8 *text);
    void box_close(u16 index);
    void close_boxes();
    void box_new_page(TextBox *slot);

    /* Running the text */
    u16 update();
    void box_unpause(u16 k);
    void sound_update(u16 sound, u16 mode);

    /* Sizes of the texts */
    u32 lang_text_size(u32 texts);
    u32 box_text_size(void *text, u32 mode);

    /* Moving the boxes and the cursor */
    void scroll_start(u8 mode, s16 x, s16 y, s16 speed);
    void scroll_step();
    void cursor_draw(TextCursor *cursor);

    /* The pointer and the frames of the boxes */
    void box_draw_pointer(TextBox *box, u16 index);
    void box_draw_speech_frame(u8 *tiles, s16 x, s16 y, u8 w, u8 h);
    void box_draw_shout_frame(u8 *tiles, s16 x, s16 y, u8 w, u8 h);
    void box_draw_plaque_frame(u8 *tiles, s16 x, s16 y, u8 w, u8 h);
    void box_set_pointer(TextBox *rec, u32 unused2, u32 unused3, u8 row, u16 x, u16 flags);

    /* Filling the boxes with colour */
    void box_fill_buffer(u8 *tiles, u32 unused2, u32 unused3, u8 cols, u8 rows, u32 pattern);
    void box_clear(u8 *tiles, s16 x, s16 y, u8 cols, u8 rows);
    void box_fill_white(u8 *tiles, s16 x, s16 y, u8 cols, u8 rows);
    void box_fill_white_2(u8 *tiles, s16 x, s16 y, u8 cols, u8 rows);
    void box_fill_blue(u8 *tiles, s16 x, s16 y, u8 cols, u8 rows);

    /* Which tiles go to VRAM */
    void box_mark_dirty(TextBox *slot, s16 left, s16 top, s16 right, s16 bottom);
    void box_map_tiles(TextBox *slot, u16 x, u16 y, u8 width, u8 height);
    u32 tile_number(u8 *addr);
};

/* gTextCursor: the choice cursor of the text boxes and the keys they react to. */
struct TextCursor
{
    u16 x;
    u16 y;
    u32 on    : 1;
    u32 kind  : 2;
    u32 frame : 3;
    u32 timer : 8;
    u32       : 18;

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
 * set 2 and so on (0xFF - byte) */
#define GLYPH_SET_LAST 5
#define GLYPH_SET_NONE 0xFF /* the end of the text */

/* The control codes of the texts (after TEXT_COMMAND; 0x20 and above are the printer's own,
 * text_run_command). Those from TEXT_CODE_PLACE on have an argument. */
enum TextCode
{
    TEXT_CODE_NEW_PAGE = 1,
    TEXT_CODE_FAST = 3,      /* the rest of the page comes at once */
    TEXT_CODE_CHOICE = 4,    /* a choice starts here */
    TEXT_CODE_PAUSE = 5,     /* wait for the script (TextLayer::box_unpause) */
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
    s32 *number;     /* TEXT_CODE_NUMBER and TEXT_CODE_NUMBER_WIDTH */
    u16 *itemId;     /* TEXT_CODE_ITEM_NAME */
    s32 *compare;    /* TEXT_CODE_MARK: the option that is on */
    u8 *resumeText;  /* where the text goes on after the inserted string; NULL: none */
    u8 string[0x24]; /* the inserted string, ended by TEXT_COMMAND, TEXT_CODE_RETURN */
};

class Emotes;

extern TextCursor *gTextCursor;
extern TextInsert *gTextInsert;
extern Emotes *gFieldEmotes;
extern TextLayer *gFieldText;
extern const u8 gTextPalettes[];

#define SPRITE_EMOTE 0x8004

extern u8 gEmoteDurations[];
extern const u16 gTextSounds[];
extern const u8 gTextBoxTopGaps[];
extern const u16 gTextBoxHeights[]; /* text box height in tiles, by box size */

#endif /* GUARD_STRUCT_TEXT_OBJ_H */
