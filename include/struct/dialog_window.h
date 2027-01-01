#ifndef GUARD_STRUCT_DIALOG_WINDOW_H
#define GUARD_STRUCT_DIALOG_WINDOW_H

#include "global.h"
#include "struct/text_printer.h"

struct Vec2;

/* A 16x16-tile 4bpp canvas on a BG layer (TileCanvas()): its tiles are drawn in a RAM buffer
   and copied to the char block, with the drawing routines (tile_canvas_routines)
   copied to RAM. */
class TileCanvas
{
public:
    void *tilesBlock;
    u32 *tiles; /* tilesBlock aligned to 32 bytes: 0x2000 bytes of tiles */
    void *spansBlock;
    u32 *spans; /* spansBlock aligned to 4 bytes: 0x400 bytes, the filled rows of a polygon */

    u8 *charBase; /* the char block in VRAM */
    u16 *mapBase; /* the screen block in VRAM */
    u16 *palette; /* its palette in the shadow */
    void *codeBlock;

    u8 *code; /* codeBlock aligned to 4 bytes: the RAM copy of the drawing routines */
    s32 scrollX;
    s32 scrollY;
    vu16 *hofs; /* the layer's scroll shadows */
    vu16 *vofs;
    u8 hasSpans;

    TileCanvas(u16 layer, u16 charBlock, u16 screenBlock, u16 palette, s32 heap, bool hasSpans);
    ~TileCanvas();

    /* Scrolling and uploading it */
    void scroll(s32 scrollX, s32 scrollY);
    void upload();

    /* Clearing it */
    void clear();
    void clear_spans();

    /* Dots and lines */
    void draw_dot3(u32 x, u32 y, u16 color);
    void draw_pixel(u32 x, u32 y, u16 color);
    void draw_dot2(u32 x, u32 y, u16 color);
    void draw_thick_line(const Vec2 *line, u16 color);
    void draw_line(const Vec2 *line, u16 color);

    /* Filled shapes */
    void fill_rect(const s32 *rect, u16 color);
    void add_triangle(const Vec2 *corners);
    void fill_spans(u16 color);

    /* Colours */
    void ramp_palette(u16 red, u16 green, u16 blue);
    void set_color(u32 index, u16 red, u16 green, u16 blue);
};

struct Sprite;

/* DialogWindow.state */
enum DialogState
{
    DIALOG_PRINTING, /* a character a frame */
    DIALOG_DONE,
    DIALOG_WAIT_KEY, /* the "more" arrow shows until A */
    DIALOG_CHOOSE,   /* the cursor moves between the choices */
    DIALOG_FAST      /* A was pressed: everything up to the next stop at once */
};

/* Flags of DialogWindow::say */
#define DIALOG_AT_LEFT     1    /* the window goes to the left margin, not above the speaker */
#define DIALOG_AT_RIGHT    2    /* or to the right one */
#define DIALOG_SIDE_TAIL   0x10 /* the tail points to the side */
#define DIALOG_MIRROR_TAIL 0x100

#define DIALOG_TILES_SIZE (32 * 12 * 0x20)
#define DIALOG_EMPTY_TILE 0x180

#define SPRITE_DIALOG 0x8003 /* bank 2 */

/* The animations of SPRITE_DIALOG */
enum DialogAnim
{
    DIALOG_ANIM_HAND,  /* the cursor of a choice */
    DIALOG_ANIM_ARROW, /* there is more to read */
    DIALOG_ANIM_TAIL,
    DIALOG_ANIM_SIDE_TAIL = 4,
    DIALOG_ANIM_OTHER_ARROW = 6
};

#define DIALOG_MAX_CHOICES 4

/* What DialogWindow::step returns, besides the choice (1 for the first). */
#define DIALOG_BUSY   (-1)
#define DIALOG_CANCEL 999 /* B on a choice */

/* The tiles of a window and its place; the frame drawing routine takes only this part. */
struct DialogFrame
{
    u8 *tiles;            /* tilesBlock aligned to 32 bytes: 32 x 12 tiles */
    u32 (*frameTiles)[8]; /* the nine tiles of the frame */
    s32 x;                /* in pixels */
    s32 y;
    s32 width; /* in tiles */
    s32 height;
};

/* The point on the screen a text comes from: the tail of the window points at it. */
struct DialogSpot
{
    s32 x;
    s32 y;
};

/* A text window on a BG layer that prints its text one character a frame (DialogWindow::step). Its tiles
   are drawn in a RAM buffer and copied to the char block, the drawing routines run from RAM. */
class DialogWindow
{
public:
    Sprite *cursor; /* the "more" arrow, or the cursor of a choice */
    Sprite *tail;   /* points from the window at who is talking */
    TextPrinter printer;

    void *tilesBlock;
    DialogFrame frame;
    u8 *charBase; /* the char block in VRAM */
    u16 *mapBase; /* the screen block in VRAM */
    u16 *palette;
    void *printerBlock; /* the text printer's code and buffers */
    void *codeBlock;
    u8 *code;   /* codeBlock aligned to 4 bytes: the RAM copy of the frame drawing routines */
    vu16 *hofs; /* the layer's scroll shadows */
    vu16 *vofs;

    u8 *returnText;  /* where DLG_END goes on after a DLG_BRANCH, NULL for the real end */
    s32 wait;        /* frames to wait before the next character */
    u32 state;       /* enum DialogState */
    s32 choiceCount; /* choices placed so far (DLG_CHOICE) */
    s32 choice;      /* the choice the cursor is on */
    s32 startChoice; /* the choice the cursor starts on */
    s32 choicePos[DIALOG_MAX_CHOICES][2];

    s32 slideX; /* where DialogWindow::slide_step moves the window to */
    s32 slideY;
    s32 slideLength; /* in frames */
    s32 slideTime;
    u16 soundOn; /* the typing sound is playing */
    s16 soundId; /* the typing sound */

    DialogWindow(u16 layer, u16 charBlock, u16 screenBlock, u16 palette);
    ~DialogWindow();

    void set_sound(u16 id)
    {
        soundId = id;
    }

    /* Its tiles */
    void build_frame_tiles(u32 (*gfx)[8]);
    void upload_tiles();

    /* Opening and closing the window */
    void open_plain(u8 *text, s32 x, s32 y);
    void open(u8 *text, s32 x, s32 y);
    void say(u8 *text, s32 x, s32 y, u32 flags);
    void close(u8 flush);
    void clear();

    /* Printing the text and the answers */
    u32 step();
    s32 update();
    s32 text_width(u8 *text);
    s32 text_height(u8 *text);

    /* Sliding it to another place */
    void slide_to(s32 x, s32 y, s32 frames);
    bool slide_step();
};

/* The answers to a question (DialogWindow::update) */
#define DIALOG_YES 1
#define DIALOG_NO  2

#endif /* GUARD_STRUCT_DIALOG_WINDOW_H */
