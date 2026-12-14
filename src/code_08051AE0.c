#include "global.h"

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
void thunk_set_r0_91_jump(void);
#include "ram_routines.h"

void task_insert(void *node, u8 kind, u32 data);
void task_remove(void *node, u32 kind);
void run_pending_obj_callbacks(void);
void obj_release_parts(void *parts, u32 mode);
void menu_obj_free(void *obj, u32 mode);
void clamp_camera_to_map(u8 *obj, s16 x, s16 y);
void voice_setup_params(void *track, void *src, u32 pitch, u32 a3, u32 a4, u32 a5, u32 a6,
                        u32 a7, u32 a8, u32 a9);
u32 voice_set_data_ptr(void *track, u32 a1, u32 a2, u32 ptr);
u32 track_run(void *track);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
extern u8 gWindowStateClass[];
extern u8 gWindowSubBlockClass[];
extern u8 gSys[];
extern u32 gVoiceListTable[];
extern u8 *gBgRequestPtr;
struct WinObj;
struct TextBox;
void frame_update(void);
void serial_link_enable(void);
void *heap_alloc(u32 size, u32 mode, const void *tag, u32 flags);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void heap_free_a(void *p);
u32 read_varlen_plus1(const void *src);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *sprite, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *sprite);
void init_obj_09a8(u32 a, u32 b, u32 c, u32 d);
void driver_tables_init(void *block, const void *params);
void set_slot_target(u32 a, u32 b, s32 c);
void set_slot_fields(u32 a, u32 b, u32 c);
void load_tiles_and_voice(struct WinObj *obj, u32 flag);
void textbox_draw_rows(struct TextBox *tb, s32 row);
extern u32 *gRowPtrTable[];
extern u16 gBoxTileTable[];
void window_place(void *window, u16 *map, u8 x, u8 y, u8 w, u8 h, u16 vram);
u32 apply_display_flags(struct TextBox *tb);
void update_obj_list(void);
void set_slot_value(u32 a, s32 b);
void textbox_setup_tiles(struct TextBox *tb);
void textbox_place(struct TextBox *tb);
void textbox_place_anchor(struct TextBox *tb, u32 a, u32 b);
void serial_schedule(u32 a, u32 b, u32 c);
void serial_link_disable(void);
void heap_free_b(void *p);
void obj_release_slots(void *sprite);
void scene_start_task(void *node, u32 kind, const void *tag, u32 arg);
extern const u8 gTagSceneObj[];
extern u16 gBoxWidthTable[];
extern u8 iwram_overlay[];
extern u8 *gUnk_03000FFC;
extern u32 (*gUnk_03000C84)();
extern const u8 gDescTextbox[];
extern const u8 gDescChild[];
extern const u8 gTagOtdr[];
extern const u8 gTagWinMap[];
extern const u8 gTagDecomp[];
extern const u8 gTagDriver081e37c4[];
extern const u8 gTagVoice[];
extern const u8 gTagTextBuf[];
extern const u8 gTagBwsw[];
extern const u8 gDriverParams[];
extern const u8 gSharedBg083a26d4[];
extern const u8 gOptionsMenuSheet[];
extern const u8 gTextboxFrameTilemap[];
extern const u8 gTextboxObjPaletteA[];
extern const u8 gTextboxObjPaletteB[];
extern const u8 gPaletteRomA[];
extern const u8 gPaletteRomB[];
extern u8 gUnk_02000280[];
extern u16 gUnk_02000008;
extern u16 gUnk_02000010;
extern u16 gUnk_02000050;
extern u16 gUnk_02000054;
extern u16 gUnk_02000080;

struct BoxFlags
{
    u8 mode : 1;
    u8 lang : 3;
    u8 bitA : 1;
    u8 bitB : 1;
    u8 bitC : 1;
    u8 hi : 1;
} __attribute__((packed));

/* TextBox.unk3C with bits 4-6 taken as one field (apply_display_flags). */
struct BoxOpts
{
    u8 mode : 1;
    u8 lang : 3;
    u8 opts : 3;
    u8 hi : 1;
} __attribute__((packed));

/* gSys bytes 0x88A/0x88B: the option bits apply_display_flags copies from a box. */
struct SysOpts
{
    u8 filler0[0x88A];
    u8 lo4 : 4;
    u8 opt0 : 1;
    u8 hi3 : 3;
    u8 opt1 : 1;
    u8 rest : 7;
};

/* Byte 8 of the EEPROM save image (gUnk_03000FFC): language and option bits. */
struct SaveOpts
{
    u8 lang : 3;
    u8 opt0 : 1;
    u8 opt1 : 1;
    u8 opt2 : 1;
    u8 rest : 2;
};

struct TextBox
{
    u8 state;
    u8 filler1[0x14 - 1];
    void *unk14;
    const void *unk18;
    s8 unk1C;
    s8 unk1D;
    u8 filler1E[0x20 - 0x1E];
    struct TextChild *unk20;
    void *unk24;
    void *unk28;
    void *unk2C;
    void *unk30;
    void *unk34;
    void *unk38;
    u8 unk3C;                 /* BoxOpts / BoxFlags: language, option bits */
    u8 unk3D;
    u8 unk3E;
    u8 filler3F;
    void *unk40;
    u8 unk44;
    u8 unk45;
    u8 filler46[0x48 - 0x46];
    u8 unk48[8];
    void *unk50;
};

/* The start of a sprite object: its screen position. */
struct SpritePos
{
    u16 x;
    u16 y;
};

struct TextChild
{
    u8 filler0[0x14];
    struct TextBox *owner;
    const void *desc;
};

/* A box's open/close animation, drawn as window 0 (window_anim_step). */
struct AnimWin
{
    u8 flags; /* bit 0: closing */
    s8 step;  /* 0: idle, else the step (1-8) of the animation */
    u8 x;     /* the box's rectangle in pixels */
    u8 y;
    u8 width;
    u8 height;
};

/* AnimWin.flags as bits */
struct AnimWinFlags
{
    u8 closing : 1;
    u8 rest : 7;
};

/* DISPCNT in the buffered I/O copy (gBgRequestPtr). */
struct BgReqBits
{
    u8 filler0;
    u8 lo5 : 5;
    u8 win0On : 1; /* DISPCNT_WIN0_ON */
    u8 rest : 2;
};

/* Window bounds in the buffered I/O copy (WIN0H at 0x40, WIN0V at 0x44). */
struct BgReqWin
{
    u8 filler0[0x40];
    u8 win0Right;
    u8 win0Left;
    u8 filler42[2];
    u8 win0Bottom;
    u8 win0Top;
};

/* What shows in a window: one byte of WININ / WINOUT in the buffered I/O copy (gBgRequestPtr) */
struct WinLayerBits
{
    u8 bg0 : 1;
    u8 bg1 : 1;
    u8 bg2 : 1;
    u8 bg3 : 1;
    u8 obj : 1;
    u8 effects : 1;
    u8 rest : 2;
};

/* The text printer (struct TextPrinter in sound_0819A4F0.c; voice_setup_params sets it up,
   voice_set_data_ptr starts a string, track_run draws its next glyph). */
struct TextPrinter
{
    u8 filler0[8];
    u8 *text; /* the next byte to read */
};

struct SysBusy
{
    u8 filler0[0x888];
    u8 busy; /* bits 1-2: link mode (1: serial link, see serial_link_enable) */
};

/* gSys key state: buttons pressed this frame, and with key repeat. */
struct SysKeys
{
    u8 filler0[0x2A];
    u16 pressed;
    u8 filler2C[0x2E - 0x2C];
    u16 repeat;
};

struct WinObj
{
    u8 filler0[0x18];
    u32 klass18;
    s16 unk1C;
    s16 unk1E;
    u16 unk20;
    u16 unk22;
    u16 unk24;
    u16 unk26;
    u8 *unk28;                  /* menu screen: 32-byte aligned tile buffer the item text is drawn into */
    u8 filler2C[0xC];
    struct TextPrinter *unk38;  /* menu screen: its text printer */
    u8 unk3C;                   /* menu screen: bits 1-3 language (struct BoxFlags) */
    u8 filler3D[3];
    u8 *unk40;
    u8 *unk44;
    u8 *unk48;
};

/* Keeps the window's scroll (unk1C = X, unk1E = Y) inside the map: below 0 it goes to 0, and above
   map size (unk20 / unk22) minus the 240 x 160 screen it is cut back to that edge. Then the camera is
   clamped to the new scroll in unk44's map. */
void scroll_clamp(struct WinObj *w)
{
    s32 clamped;
    s32 cur;

    if (w->unk1C < 0)
    {
        clamped = 0;
    }
    else
    {
        cur = w->unk1C;
        clamped = w->unk20 - 0xF0;
        if (cur <= clamped)
        {
            goto keep_x;
        }
    }
    w->unk1C = clamped;
keep_x:
    if (w->unk1E < 0)
    {
        clamped = 0;
    }
    else
    {
        cur = w->unk1E;
        clamped = w->unk22 - 0xA0;
        if (cur <= clamped)
        {
            goto keep_y;
        }
    }
    w->unk1E = clamped;
keep_y:
    clamp_camera_to_map(w->unk44, w->unk1C, w->unk1E);
}

/* Frees a window: marks it as a window-state object, releases its parts, sub-block and menu object
 * (each one only if set), then removes the window's task of the given kind. */
void window_free(struct WinObj *w, u32 kind)
{
    w->klass18 = (u32)gWindowStateClass;
    run_pending_obj_callbacks();
    if (w->unk44 != 0)
    {
        obj_release_parts(w->unk44, 3);
    }
    if (w->unk40 != 0)
    {
        *(u32 *)(w->unk40 + 0x18) = (u32)gWindowSubBlockClass;
        task_remove(w->unk40, 3);
    }
    if (w->unk48 != 0)
    {
        menu_obj_free(w->unk48, 3);
    }
    task_remove(w, kind);
}

/* Sets a window sub-block's class (+0x18) to gWindowSubBlockClass, then removes it from its task list with the given kind. */
void window_sub_block_remove(void *block, u32 kind)
{
    *(u32 *)((u8 *)block + 0x18) = (u32)gWindowSubBlockClass;
    task_remove(block, kind);
}

/* Inserts obj as a task of the given kind, then sets its class at +0x18 to the window sub-block class. */
void *window_sub_block_init(void *obj, u8 kind, u32 data)
{
    task_insert(obj, kind, data);
    *(u32 *)((u8 *)obj + 0x18) = (u32)gWindowSubBlockClass;
    return obj;
}

/* Sets up a message window at tile (x, y), w by h tiles: draws its frame into the tile map (corner, edge
 * and fill tiles, the flipped ones on the right), copies the map to VRAM and starts the window's
 * open animation with its window-layer registers. */
void window_place(void *window, u16 *map, u8 x, u8 y, u8 w, u8 h, u16 vram)
{
    s32 i;
    s32 j;
    s32 k;
    s32 l;
    u16 *top;
    u16 *bottom;
    u16 *left;
    u16 *right;
    u16 *row;

    ((void (*)(u32, u16 *, u32))gMemRoutines)(0, map, 0x800);
    map[y * 32 + x] = 0x68;
    map[y * 32 + x + w - 1] = 0x468;
    map[(y + h - 1) * 32 + x] = 0x868;
    map[(y + h - 1) * 32 + x + w - 1] = 0xC68;
    top = &map[y * 32 + x + 1];
    bottom = &map[(y + h - 1) * 32 + x + 1];
    for (i = 0; i < w - 2; i++)
    {
        *top++ = 0x69;
        *bottom++ = 0x869;
    }
    left = &map[(y + 1) * 32 + x];
    right = &map[(y + 1) * 32 + x + w - 1];
    for (j = 0; j < h - 2; j++)
    {
        *left = 0x6A;
        *right = 0x46A;
        left += 32;
        right += 32;
    }
    for (k = 0; k < h - 2; k++)
    {
        row = &map[(y + k + 1) * 32 + x + 1];
        for (l = 0; l < w - 2; l++)
            *row++ = 0x6B;
    }
    dma_copy_or_queue(map, (void *)(vram + 0x06000000), 0x800, 0x20, 0);
    ((struct AnimWinFlags *)window)->closing = 0;
    ((struct AnimWin *)window)->step = 1;
    ((struct AnimWin *)window)->x = x * 8;
    ((struct AnimWin *)window)->y = y * 8;
    ((struct AnimWin *)window)->width = w * 8;
    ((struct AnimWin *)window)->height = h * 8;
    gBgRequestPtr[1] |= 0x20;
    ((struct BgReqWin *)gBgRequestPtr)->win0Right = (w >> 1) + x;
    ((struct BgReqWin *)gBgRequestPtr)->win0Left = (w >> 1) + x;
    ((struct BgReqWin *)gBgRequestPtr)->win0Bottom = y + (h >> 1);
    ((struct BgReqWin *)gBgRequestPtr)->win0Top = y + (h >> 1);
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg0 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg1 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg2 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg3 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->obj = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->effects = 0;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg0 = 0;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg1 = 0;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg2 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg3 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->obj = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->effects = 0;
    REG_BUF_DISPCNT |= DISPCNT_BG1_ON;
}

/* One frame of a box opening or closing: sets window 0 to the box's rectangle scaled about its
 * centre by step/8 (step 1-8). Opening counts up and turns window 0 off once the box is fully
 * open; closing counts down and turns off window 0 and BG1 once it reaches 0. */
void window_anim_step(struct AnimWin *win)
{
    s32 step;
    s32 next;
    u32 width;
    u8 halfWidth;
    u8 halfHeight;
    u8 closing;
    u8 oldStep;

    if (win->step == 0)
    {
        return;
    }
    width = win->width;
    step = win->step;
    halfWidth = (s32)(width * step) / 16;
    halfHeight = (win->height * step) / 16;

    ((struct BgReqWin *)gBgRequestPtr)->win0Right = halfWidth + ((width >> 1) + win->x);
    ((struct BgReqWin *)gBgRequestPtr)->win0Left = ((win->width >> 1) + win->x) - halfWidth;
    ((struct BgReqWin *)gBgRequestPtr)->win0Bottom = halfHeight + ((win->height >> 1) + win->y);
    ((struct BgReqWin *)gBgRequestPtr)->win0Top = ((win->height >> 1) + win->y) - halfHeight;

    closing = win->flags & 1;
    if (closing == 0)
    {
        oldStep = win->step;
        if (win->step == 8)
        {
            ((struct BgReqBits *)gBgRequestPtr)->win0On = 0;
            win->step = closing;
        }
        else
        {
            win->step = oldStep + 1;
        }
    }
    else
    {
        next = (u8)win->step - 1;
        win->step = next;
        if ((next << 24) == 0)
        {
            ((struct BgReqBits *)gBgRequestPtr)->win0On = 0;
            REG_BUF_DISPCNT &= ~DISPCNT_BG1_ON;
        }
    }
}

struct TextBox *textbox_open(struct TextBox *tb, u8 prio, u32 tag, u32 mode)
{
  struct TextChild *child;
  u8 *buf;
  u16 *map;
  vu16 *bg;
  vu16 *ofs;
  u32 aligned;
  u32 zeroWord;
  task_insert(tb, prio, tag);
  tb->unk18 = gDescTextbox;
  gUnk_02000050 = 0xBF;
  gUnk_02000054 = 0x10;
  *((u16 *) (((u8 *) (&gUnk_02000054)) - 0x54)) = 0;
  frame_update();
  gSys[0x31] = 8;
  ((struct BoxOpts *) (&tb->unk3C))->mode = mode;
  serial_link_enable();
  child = heap_alloc2(0x1C, 0, gTagOtdr, 0);
  task_insert(child, 8, (u32) gTagOtdr);
  child->desc = gDescChild;
  tb->unk20 = child;
  child->owner = tb;
  tb->unk3D = 0;
  tb->unk1C = 0x10;
  tb->unk40 = heap_alloc(0x800, 1, gTagWinMap, 0);
  ((struct BoxOpts *) (&tb->unk3C))->lang = gSys[0x8C0];
  ((struct BoxOpts *) (&tb->unk3C))->opts = (((struct SysOpts *) gSys)->opt0 | (((struct SysOpts *) gSys)->opt1 << 1)) | (((((u32) gUnk_03000FFC[8]) << 26) >> 31) << 2);
  tb->unk1D = 0;
  ((void (*)(u32, u8 *, u32)) gMemRoutines)(0, tb->unk48, 8);
  buf = heap_alloc(0x8000, 1, gTagDecomp, 0);
  gUnk_03000C84(gSharedBg083a26d4, buf);
  cpu_fast_set(buf, (void *) 0x06000000, (read_varlen_plus1(gSharedBg083a26d4) >> 2) & 0x1FFFFF);
  gUnk_03000C84(gOptionsMenuSheet, buf);
  cpu_fast_set(buf, (void *) 0x06010000, (read_varlen_plus1(gOptionsMenuSheet) >> 2) & 0x1FFFFF);
  if (mode == 0)
  {
    u16 *row;
    s32 count;
    cpu_fast_set(gTextboxFrameTilemap, buf, 0x200);
    for (row = ((u16 *) buf) + 0xA0, count = 4; count != 0; count--, row += 0x60)
    {
      u16 *a;
      u16 *b;
      s32 k;
      row[4] = 1;
      row[0x24] = 3;
      row[0x19] = 0x401;
      row[0x39] = 0x403;
      b = row + 0x25;
      a = row + 5;
      for (k = 0; k < 20; k++)
      {
        a[k] = 2;
        b[k] = 0x11;
      }

    }

    cpu_fast_set(buf, (void *) 0x0600D800, 0x200);
  }
  if (buf != NULL)
  {
    heap_free_a(buf);
  }
  init_obj_09a8(0x3000, 8, 0, 0x80);
  tb->unk50 = create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
  obj_load_record(tb->unk50, 0, -1, 0, 0);
  if (mode == 0)
  {
    sprite_update_cd0(tb->unk50);
    ((struct SpritePos *) tb->unk50)->x = 0x28;
    ((struct SpritePos *) tb->unk50)->y = 0x2F;
  }
  if ((((struct SysBusy *) gSys)->busy & 6) == 0)
  {
    cpu_fast_set(gTextboxObjPaletteA, gUnk_02000280, 0x10);
    cpu_fast_set(gPaletteRomA, &gUnk_02000080, 0x78);
  }
  else
  {
    cpu_fast_set(gTextboxObjPaletteB, gUnk_02000280, 0x10);
    cpu_fast_set(gPaletteRomB, &gUnk_02000080, 0x78);
  }
  if (mode == 1)
  {
    gUnk_02000080 = 0x7FFF;
  }
  {
    u16 *sys16 = (u16 *) gSys;
    register u32 v asm("r0") = 0xFFFF;
    sys16[0] = v;
    v = -1;
    ((s16 *) sys16)[1] = v;
  }
  tb->unk34 = heap_alloc(((u32) thunk_set_r0_91_jump) - ((u32) iwram_overlay), 0, gTagDriver081e37c4, 1);
  driver_tables_init(tb->unk34, gDriverParams);
  tb->unk38 = heap_alloc2(0x14, 0, gTagVoice, 1);
  tb->unk24 = heap_alloc(0x0001C21F, 1, gTagTextBuf, 1);
  aligned = (((u32) tb->unk24) + 0x1F) & (~0x1F);
  tb->unk28 = (void *) aligned;
  tb->unk2C = (void *) (aligned + 0xE100);
  tb->unk30 = heap_alloc(0xF00, 1, gTagBwsw, 1);
  {
    u16 *row;
    s32 i;
    for (row = ((u16 *) tb->unk30) + 0xA0, i = 0, map = tb->unk30; i <= 3; i++, bg = (row += 0x60))
    {
      u16 tile = ((i << 6) + 0x80) | 0xE000;
      u16 *a;
      u16 *b;
      s32 k;
      b = row + 0x24;
      a = row + 4;
      for (k = 0; k < 22; k++, tile++)
      {
        a[k] = tile;
        b[k] = tile + 0x20;
      }

    }

  }
  cpu_fast_set(map, (void *) 0x0600D000, 0x200);
  zeroWord = 0;
  cpu_fast_set(&zeroWord, (void *) 0x06004000, 0x01000008);
  load_tiles_and_voice((struct WinObj *) tb, 0);
  ((void (*)(u32, u8 *, u32)) gMemRoutines)(0, tb->unk2C, 0xE100);
  textbox_draw_rows(tb, 1);
  frame_update();
  textbox_draw_rows(tb, 2);
  frame_update();
  textbox_draw_rows(tb, 3);
  frame_update();
  textbox_draw_rows(tb, 4);
  frame_update();
  textbox_draw_rows(tb, 5);
  frame_update();
  textbox_draw_rows(tb, 6);
  frame_update();
  textbox_draw_rows(tb, 7);
  frame_update();
  if (mode == 0)
  {
    serial_link_enable();
  }
  else
  {
    window_place(tb->unk48, tb->unk40, 9, 4, 0xC, 0xD, 0xC800);
    tb->unk3E = (((u32) tb->unk3C) << 28) >> 29;
    tb->state = 2;
  }
  bg = &gUnk_02000008;
  *(bg++) = 0x1805;
  *(bg++) = 0x1901;
  *(bg++) = 0x1A03;
  *(bg++) = 0x1B03;
  ofs = &gUnk_02000010;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  if (mode == 0)
  {
    *((u16 *) 0x02000000) = 0x1C40;
    set_slot_target(0, 0x1E, -1);
    set_slot_fields(0, 0xFF, 0x10);
  }
  else
  {
    *((u16 *) 0x02000000) = 0x3240;
    *((u16 *) 0x02000054) = 0;
  }
  return tb;
}

static inline void tb_reset_slots(struct TextBox *tb)
{
    tb->unk1C = 0x10;
    set_slot_fields(0, 0, 0x10);
}

/* Starts the closing animation when the button is pressed; the caller then updates the list. */
static inline void tb_close_step(struct TextBox *tb)
{
    if ((*(u16 *)(gSys + 0x2A) & 1) == 0)
    {
        return;
    }
    *(u16 *)tb->unk50 = 0x28;
    *(u16 *)((u8 *)tb->unk50 + 2) = ((s8)tb->unk3D) * 24 + 0x2F;
    gBgRequestPtr[1] |= 0x20;
    tb->unk48[0] |= 1;
    tb->unk48[1] = 7;
    *(u16 *)0x04000000 &= 0xFEFF;
    gSys[0x88B] |= 1;
    tb->unk1D = 0x10;
    serial_schedule(0, 0x10, 0);
    set_slot_value(0x60, -1);
    tb->state = 1;
}

/* Frame-end tail of the animation states: sprite and display update for anim frame 0. */
static inline void tb_anim_tail(struct TextBox *tb, s8 anim)
{
    if (anim != 0)
    {
        return;
    }
    *(u16 *)tb->unk50 = tb->unk44 + 6;
    *(u16 *)((u8 *)tb->unk50 + 2) = tb->unk45 + 7;
    *(u16 *)0x04000000 |= 0x100;
}

/* Frees the textbox buffers and hands over to the next scene. */
static inline void tb_teardown(struct TextBox *tb, u32 scene_arg, u16 *bldcnt)
{
    void *scene;

    if (tb != 0)
    {
        tb->unk18 = gDescTextbox;
        run_pending_obj_callbacks();
        if (tb->unk20 != 0)
        {
            task_remove(tb->unk20, 3);
        }
        if (tb->unk40 != 0)
        {
            heap_free_a(tb->unk40);
        }
        if (tb->unk24 != 0)
        {
            heap_free_a(tb->unk24);
        }
        if (tb->unk30 != 0)
        {
            heap_free_a(tb->unk30);
        }
        if (tb->unk34 != 0)
        {
            heap_free_a(tb->unk34);
        }
        heap_free_b(tb->unk38);
        if ((tb->unk3C & 1) == 0)
        {
            serial_link_disable();
        }
        gSys[0x31] = 2;
        *(u16 *)0x02000000 = 0; /* DISPCNT shadow */
        *bldcnt = 0x10;
        task_remove(tb, 3);
    }
    scene = heap_alloc2(0xE4, 0, gTagSceneObj, 0);
    scene_start_task(scene, 8, gTagSceneObj, scene_arg);
}

void textbox_task_step(struct TextBox *tb)
{
    s8 anim;

    switch (tb->state)
    {
    case 0:
    {
        s32 t;

        tb->unk1C--;
        gUnk_02000054 = tb->unk1C;
        t = tb->unk1C;
        if (t != 0)
            break;
        tb->state = 1;
        break;
    }

    case 1:
        if (tb->unk1D > 0)
            tb->unk1D--;
        if ((s8)tb->unk48[1] > 0)
        {
            if ((u8)(tb->unk48[1] - 1) <= 6)
                textbox_draw_rows(tb, 8 - (s8)tb->unk48[1]);
            window_anim_step((struct AnimWin *)&tb->unk48);
            break;
        }
        if (tb->unk1D != 0)
            break;
        if (((struct SysKeys *)gSys)->pressed & 1)
        {
            if ((s8)tb->unk3D != 0)
                break;
            window_place(&tb->unk48, tb->unk40, 9, 4, 0xC, 0xD, 0xC800);
            tb->unk3E = ((struct BoxOpts *)&tb->unk3C)->lang;
            set_slot_value(0x60, -1);
            tb->state = 2;
            break;
        }
        if (((struct SysKeys *)gSys)->pressed & 2)
        {
            if ((u8)apply_display_flags(tb))
            {
                tb->unk1C = 0x10;
                set_slot_fields(0, 0, 0x10);
                tb->state = 8;
                break;
            }
            tb->state = 6;
            break;
        }
        if (((struct SysKeys *)gSys)->repeat & 0x40)
        {
            tb->unk3D--;
            if ((s8)tb->unk3D < 0)
                tb->unk3D = 3;
            set_slot_value(0x5F, -1);
        }
        else if (((struct SysKeys *)gSys)->repeat & 0x80)
        {
            tb->unk3D++;
            if ((s8)tb->unk3D > 3)
                tb->unk3D = 0;
            set_slot_value(0x5F, -1);
        }
        ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3D * 24 + 0x2F;
        switch ((s8)tb->unk3D)
        {
        case 0:
            break;
        case 1:
            if ((((struct BoxOpts *)&tb->unk3C)->opts ^ 1) & 1)
            {
                if ((((struct SysKeys *)gSys)->pressed & 0x20) == 0)
                    break;
                ((struct BoxOpts *)&tb->unk3C)->opts |= 1;
                textbox_place_anchor(tb, gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6],
                    gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6 + 1]);
                set_slot_value(0x5F, -1);
                tb->state = 3;
                break;
            }
            if ((((struct SysKeys *)gSys)->pressed & 0x10) == 0)
                break;
            ((struct BoxOpts *)&tb->unk3C)->opts &= 0xFE;
            set_slot_value(0x5F, -1);
            break;
        case 2:
            if ((((struct SysBusy *)gSys)->busy & 6) != 2)
                break;
            if (!(2 & ((struct BoxOpts *)&tb->unk3C)->opts))
            {
                if ((((struct SysKeys *)gSys)->pressed & 0x20) == 0)
                    break;
                ((struct BoxOpts *)&tb->unk3C)->opts |= 2;
                textbox_place_anchor(tb, gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6 + 2],
                    gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6 + 3]);
                set_slot_value(0x5F, -1);
                tb->state = 4;
                break;
            }
            if ((((struct SysKeys *)gSys)->pressed & 0x10) == 0)
                break;
            ((struct BoxOpts *)&tb->unk3C)->opts &= 0xFD;
            ((struct SysOpts *)gSys)->opt1 = 0;
            set_slot_value(0x5F, -1);
            break;
        case 3:
            if (!(((struct BoxOpts *)&tb->unk3C)->opts & 4))
            {
                if ((((struct SysKeys *)gSys)->pressed & 0x20) == 0)
                    break;
                ((struct BoxOpts *)&tb->unk3C)->opts |= 4;
                textbox_place_anchor(tb, gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6 + 4],
                    gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6 + 5]);
                set_slot_value(0x5F, -1);
                tb->state = 5;
                break;
            }
            if ((((struct SysKeys *)gSys)->pressed & 0x10) == 0)
                break;
            ((struct BoxOpts *)&tb->unk3C)->opts &= 0xFB;
            set_slot_value(0x5F, -1);
            break;
        }
        break;

    case 2:
        if ((s8)tb->unk48[1] == 0)
        {
            if (((struct SysKeys *)gSys)->pressed & 3)
            {
                if ((tb->unk3C & 1) == 0)
                {
                    ((struct SpritePos *)tb->unk50)->x = 0x28;
                    ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3D * 24 + 0x2F;
                    if (((struct SysKeys *)gSys)->pressed & 1)
                    {
                        ((struct BoxOpts *)&tb->unk3C)->lang = tb->unk3E;
                        load_tiles_and_voice((struct WinObj *)tb, 1);
                    }
                    gBgRequestPtr[1] |= 0x20;
                    tb->unk48[0] |= 1;
                    tb->unk48[1] = 7;
                    set_slot_value(0x60, -1);
                    tb->state = 1;
                    break;
                }
                ((struct BoxOpts *)&tb->unk3C)->lang = tb->unk3E;
                if ((u8)apply_display_flags(tb))
                {
                    gBgRequestPtr[1] |= 0x20;
                    tb->unk48[0] |= 1;
                    tb->unk48[1] = 7;
                    tb->state = 8;
                }
                else
                {
                    tb->state = 6;
                }
                set_slot_value(0x60, -1);
                obj_release_slots(tb->unk50);
                break;
            }
            if (((struct SysKeys *)gSys)->repeat & 0x40)
            {
                if ((s8)tb->unk3E == 0)
                    tb->unk3E = 4;
                else
                    tb->unk3E--;
                set_slot_value(0x5F, -1);
            }
            else if (((struct SysKeys *)gSys)->repeat & 0x80)
            {
                if ((s8)tb->unk3E == 4)
                    tb->unk3E = 0;
                else
                    tb->unk3E++;
                set_slot_value(0x5F, -1);
            }
            ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3E * 18 + 0x2F;
            break;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        if ((s8)tb->unk48[1] != 0)
            break;
        ((struct SpritePos *)tb->unk50)->x = 0x58;
        ((struct SpritePos *)tb->unk50)->y = ((struct BoxOpts *)&tb->unk3C)->lang * 18 + 0x2F;
        if (tb->unk3C & 1)
            sprite_update_cd0(tb->unk50);
        break;

    case 3:
        if ((s8)tb->unk48[1] == 0)
        {
            if ((((struct SysKeys *)gSys)->pressed & 1) == 0)
                break;
            ((struct SpritePos *)tb->unk50)->x = 0x28;
            ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3D * 24 + 0x2F;
            gBgRequestPtr[1] |= 0x20;
            ((struct AnimWinFlags *)&tb->unk48[0])->closing = 1;
            tb->unk48[1] = 7;
            *(u16 *)0x02000000 &= 0xFEFF;
            set_slot_value(0x60, -1);
            tb->state = 1;
            break;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        anim = tb->unk48[1];
        if (anim == 6)
            dma_copy_or_queue(tb->unk2C, (void *)0x06004020, 0x4B00, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue(tb->unk30, (void *)0x0600C000, 0x500, 0x20, 0);
        else if (anim == 0)
        {
            ((struct SpritePos *)tb->unk50)->x = tb->unk44 + 6;
            ((struct SpritePos *)tb->unk50)->y = tb->unk45 + 7;
            *(u16 *)0x02000000 |= 0x100;
        }
        break;

    case 4:
        if ((s8)tb->unk48[1] == 0)
        {
            if ((((struct SysKeys *)gSys)->pressed & 1) == 0)
                break;
            ((struct SpritePos *)tb->unk50)->x = 0x28;
            ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3D * 24 + 0x2F;
            gBgRequestPtr[1] |= 0x20;
            tb->unk48[0] |= 1;
            tb->unk48[1] = 7;
            *(u16 *)0x02000000 &= 0xFEFF;
            ((struct SysOpts *)gSys)->opt1 = 1;
            tb->unk1D = 0x10;
            serial_schedule(0, 0x10, 0);
            set_slot_value(0x60, -1);
            tb->state = 1;
            break;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        anim = tb->unk48[1];
        if (anim == 6)
            dma_copy_or_queue((u8 *)tb->unk2C + 0x4B00, (void *)0x06004020, 0x4B00, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue((u8 *)tb->unk30 + 0x500, (void *)0x0600C000, 0x500, 0x20, 0);
        else if (anim == 0)
        {
            ((struct SpritePos *)tb->unk50)->x = tb->unk44 + 6;
            ((struct SpritePos *)tb->unk50)->y = tb->unk45 + 7;
            *(u16 *)0x02000000 |= 0x100;
        }
        break;

    case 5:
        if ((s8)tb->unk48[1] == 0)
        {
            if ((((struct SysKeys *)gSys)->pressed & 1) == 0)
                break;
            ((struct SpritePos *)tb->unk50)->x = 0x28;
            ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3D * 24 + 0x2F;
            gBgRequestPtr[1] |= 0x20;
            ((struct AnimWinFlags *)&tb->unk48[0])->closing = 1;
            tb->unk48[1] = 7;
            *(u16 *)0x02000000 &= 0xFEFF;
            set_slot_value(0x60, -1);
            tb->state = 1;
            break;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        anim = tb->unk48[1];
        if (anim == 6)
            dma_copy_or_queue((u8 *)tb->unk2C + 0x9600, (void *)0x06004020, 0x4B00, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue((u8 *)tb->unk30 + 0xA00, (void *)0x0600C000, 0x500, 0x20, 0);
        else if (anim == 0)
        {
            ((struct SpritePos *)tb->unk50)->x = tb->unk44 + 6;
            ((struct SpritePos *)tb->unk50)->y = tb->unk45 + 7;
            *(u16 *)0x02000000 |= 0x100;
        }
        break;

    case 6:
        textbox_setup_tiles(tb);
        textbox_place(tb);
        tb->unk1C = 0xF0;
        tb->state = 7;
        break;

    case 7:
        if ((s8)tb->unk48[1] == 0)
        {
            if (--tb->unk1C != 0 && (((struct SysKeys *)gSys)->pressed & 0xB) == 0)
                break;
            if ((tb->unk3C & 1) == 0)
            {
                tb->unk1C = 0x10;
                set_slot_fields(0, 0, 0x10);
            }
            else
            {
                gBgRequestPtr[1] |= 0x20;
                tb->unk48[0] |= 1;
                tb->unk48[1] = 7;
            }
            tb->state = 8;
            break;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        anim = tb->unk48[1];
        if (anim == 6)
            dma_copy_or_queue(tb->unk2C, (void *)0x06004020, 0x4B00, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue(tb->unk30, (void *)0x0600C000, 0x500, 0x20, 0);
        else if (anim == 0)
            *(u16 *)0x02000000 |= 0x100;
        break;

    case 8:
        if ((tb->unk3C & 1) == 0)
        {
            s32 t;

            tb->unk1C--;
            gUnk_02000054 = 0x10 - tb->unk1C;
            t = tb->unk1C;
            if (t != 0)
                break;
            if (tb != 0)
            {
                tb->unk18 = gDescTextbox;
                run_pending_obj_callbacks();
                if (tb->unk20 != 0)
                    task_remove(tb->unk20, 3);
                if (tb->unk40 != 0)
                    heap_free_a(tb->unk40);
                if (tb->unk24 != 0)
                    heap_free_a(tb->unk24);
                if (tb->unk30 != 0)
                    heap_free_a(tb->unk30);
                if (tb->unk34 != 0)
                    heap_free_a(tb->unk34);
                heap_free_b(tb->unk38);
                if ((tb->unk3C & 1) == 0)
                    serial_link_disable();
                gSys[0x31] = 2;
                *(u16 *)0x02000000 = 0;
                *(u16 *)0x02000050 = 0x10;
                task_remove(tb, 3);
            }
            scene_start_task(heap_alloc2(0xE4, 0, gTagSceneObj, 0), 8, gTagSceneObj, 3);
            return;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        if ((s8)tb->unk48[1] != 0)
            break;
        if (tb != 0)
        {
            tb->unk18 = gDescTextbox;
            run_pending_obj_callbacks();
            if (tb->unk20 != 0)
                task_remove(tb->unk20, 3);
            if (tb->unk40 != 0)
                heap_free_a(tb->unk40);
            if (tb->unk24 != 0)
                heap_free_a(tb->unk24);
            if (tb->unk30 != 0)
                heap_free_a(tb->unk30);
            if (tb->unk34 != 0)
                heap_free_a(tb->unk34);
            heap_free_b(tb->unk38);
            if ((tb->unk3C & 1) == 0)
                serial_link_disable();
            gSys[0x31] = 2;
            *(u16 *)0x02000000 = 0;
            gUnk_02000050 = 0x10;
            task_remove(tb, 3);
        }
        scene_start_task(heap_alloc2(0xE4, 0, gTagSceneObj, 0), 8, gTagSceneObj, 0);
        return;
    }
    update_obj_list();
}

u32 save_to_eeprom(void);
/* Copies the option bits of a text box (its BoxOpts at unk3C) into the system settings
   (gSys: language at 0x8C0, opt0/opt1 at 0x88A/0x88B) and the EEPROM save image's byte 8
   (gUnk_03000FFC + 8: language, opt0..opt2), then writes the save image to EEPROM. */
u32 apply_display_flags(struct TextBox *tb)
{
    u32 bit;

    gSys[0x8C0] = ((struct BoxOpts *)&tb->unk3C)->lang;
    ((struct SysOpts *)gSys)->opt0 = ((struct BoxOpts *)&tb->unk3C)->opts & 1;
    bit = (((struct BoxOpts *)&tb->unk3C)->opts >> 1) & 1;
    ((struct SysOpts *)gSys)->opt1 = bit;
    ((struct SaveOpts *)(gUnk_03000FFC + 8))->lang = ((struct BoxOpts *)&tb->unk3C)->lang;
    ((struct SaveOpts *)(gUnk_03000FFC + 8))->opt0 = ((struct BoxOpts *)&tb->unk3C)->opts & 1;
    ((struct SaveOpts *)(gUnk_03000FFC + 8))->opt1 = (((struct BoxOpts *)&tb->unk3C)->opts >> 1) & 1;
    ((struct SaveOpts *)(gUnk_03000FFC + 8))->opt2 = (((struct BoxOpts *)&tb->unk3C)->opts >> 2) & 1;
    return save_to_eeprom();
}

/* Draws the text of the menu's 4 items in the current language (obj->unk3C bits 1-3) into the tile
   buffer obj->unk28 (0x2000 bytes: one 16-pixel row of 32 tiles per item) and copies it to VRAM
   tile 0x80 (0x06001000): through the DMA queue when `queue` is set, at once otherwise. Item 2 is
   drawn in colour 7 instead of 5 unless the link mode is 1. A FF 0B 01 control code at the cursor
   is skipped. (voice_setup_params = text printer init, voice_set_data_ptr = start a string,
   track_run = draw the next glyph, 0 at the end; gVoiceListTable = each item's string per language.) */
void load_tiles_and_voice(struct WinObj *obj, u32 queue)
{
    s32 item;
    u32 ch;

    ((void (*)(u32, u8 *, u32))gMemRoutines)(0, obj->unk28, 0x2000);
    item = 0;
    do
    {
        /* printer, tiles, line width 32 tiles, margins 4/0, spacing 0/1, space width 2, colour, font 0 */
        if ((((struct SysBusy *)gSys)->busy & 6) != 2 && item == 2)
        {
            voice_setup_params(obj->unk38, obj->unk28, 0x20, 4, 0, 0, 1, item, 7, 0);
        }
        else
        {
            voice_setup_params(obj->unk38, obj->unk28, 0x20, 4, 0, 0, 1, 2, 5, 0);
        }
        /* x 0, y = item * 16 + 2; the string's 2-byte header is skipped */
        voice_set_data_ptr(obj->unk38, 0, (u8)((item << 4) + 2),
                           ((u32 *)gVoiceListTable[item])[((u32)obj->unk3C << 28) >> 29] + 2);
        item++;
        do
        {
            struct TextPrinter *printer = obj->unk38;
            u8 *text = printer->text;

            if (text[0] == 0xFF && text[1] == 0xB && text[2] == 1)
            {
                printer->text = text + 3;
            }
            ch = (u16)track_run(obj->unk38);
        } while (ch != 0);
    } while (item <= 3);

    if (queue != 0)
    {
        dma_copy_or_queue(obj->unk28, (void *)0x06001000, 0x2000, 0x20, ch);
    }
    else
    {
        cpu_fast_set(obj->unk28, (void *)0x06001000, 0x800);
    }
}

/* Draws the box's text lines into its tile buffer (unk2C) and tilemap (unk30). stage 0 draws all six
   lines, 1 only clears the buffers, 2-7 draws line stage-2. Lines come in pairs per page: the even line
   is the top half (also writes the frame tilemap), the odd line the bottom half. */
void textbox_draw_rows(struct TextBox *tb, s32 stage)
{
    s32 line;
    s32 page;
    u32 lang;
    u32 top_text;
    u32 bottom_text;
    u16 width;
    s16 height;
    u16 top_tile;
    u16 bottom_tile;
    u16 y_off;
    u32 margin;
    u32 is_top;
    u16 *map_dst;
    u16 tile_num;
    s32 y;
    s32 x;

    if (stage <= 1)
    {
        ((void (*)(u32, void *, u32))gMemRoutines)(0, tb->unk2C, 0xE100);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, tb->unk30, 0xF00);
        if (stage == 1)
            return;
    }
    for (line = (stage != 0) ? stage - 2 : 0; line <= ((stage != 0) ? stage - 2 : 5); line++)
    {
        page = line / 2;
        lang = ((struct BoxFlags *)&tb->unk3C)->lang;
        top_text = gRowPtrTable[page * 2][lang];
        bottom_text = gRowPtrTable[page * 2 + 1][lang];
        width = gBoxWidthTable[lang * 6 + page * 2] - 4;
        height = gBoxWidthTable[lang * 6 + page * 2 + 1];
        top_tile = gBoxTileTable[lang * 6 + page * 2];
        bottom_tile = gBoxTileTable[lang * 6 + page * 2 + 1];
        y_off = 0x50 - height * 4;
        margin = ((u8)width & 1) ? 4 : 0;
        is_top = (u8)(line ^ 1) & 1;
        if (is_top)
        {
            voice_setup_params(tb->unk38, (u8 *)tb->unk2C + page * 0x4B00, (s16)width, (u8)margin, 0, 0, 1, 2, 5, 0);
            voice_set_data_ptr(tb->unk38, 0, (u8)(top_tile + y_off), top_text + 2);
            do
            {
                struct TextPrinter *printer = tb->unk38;
                u8 *text = printer->text;

                if (text[0] == 0xFF && text[1] == 0xB && text[2] == 1)
                    printer->text = text + 3;
            } while ((u16)track_run(tb->unk38) != 0);
            map_dst = (u16 *)((u8 *)tb->unk30 + page * 0x500);
            tile_num = 0xE001;
            for (y = 0; y < 16; y++)
            {
                map_dst += (30 - (s16)width) / 2;
                for (x = 0; x < (s16)width; x++)
                    *map_dst++ = tile_num++;
                map_dst += (30 - (s16)width) / 2 + 2;
            }
        }
        else
        {
            voice_setup_params(tb->unk38, (u8 *)tb->unk2C + page * 0x4B00, (s16)width, (u8)margin, 0, 0, 1, 2, 5, 0);
            voice_set_data_ptr(tb->unk38, 0, (u8)(y_off + bottom_tile), bottom_text + 2);
            do
            {
                struct TextPrinter *printer = tb->unk38;
                u8 *text = printer->text;

                if (text[0] == 0xFF && text[1] == 0xB && text[2] == 1)
                    printer->text = text + 3;
            } while ((u16)track_run(tb->unk38) != 0);
        }
    }
}
