#include "global.h"

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
void thunk_set_r0_91_jump(void);

struct SysFlags888
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* TextboxObj.unk3C */
struct TextboxFlags
{
    u8 noArrows : 1;
    u8 style : 3;
    u8 marks : 3;
    u8 hi : 1;
} __attribute__((packed));

struct TaskDescObj
{
    u8 filler0[0x18];
    const void *desc;
};

struct ObjLists
{
    u8 filler0[0x3C];
    u32 root;
};

struct TextboxObj
{
    u8 state;
    u8 filler1[0x14 - 1];
    void *unk14;
    const void *unk18;
    u8 unk1C;
    u8 filler1D[0x20 - 0x1D];
    void *unk20;
    void *unk24;
    void *unk28;
    void *unk2C;
    void *unk30;
    void *unk34;
    void *unk38;
    u8 unk3C;
    u8 filler3D[0x40 - 0x3D];
    void *unk40;
    u8 unk44;
    u8 unk45;
    u8 filler46[0x48 - 0x46];
    u8 unk48[0x10];
};

void task_insert(void *node, u8 kind, ...);
void task_remove(void *node, u32 kind);
void heap_free_a(void *p);
void heap_free_b(void *p);
void run_pending_obj_callbacks(void);
void serial_link_disable(void);
void obj_list_pass_0a8c(void);
extern const u8 gTaskDescrBox[];
extern const u8 gDescChild[];
extern const u8 gTextboxTaskClass[];
extern const u8 gDescTextbox[];
extern const u8 gTaskDescrTextbox[];
extern u16 gUnk_02000050;
extern u8 gSys[];
struct SysKeys2A { u8 filler0[0x2A]; u16 keys; };
extern struct ObjLists gUnk_0203FFB8;
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();
void window_place(void *window, void *data, u32 x, u32 y, u32 w, u32 h, u32 flags);
extern u8 *gBgRequestPtr;
extern const u8 gBoxStyleSizes[];
extern const u8 gTagSceneObj[];
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void scene_start_task(void *node, u32 kind, const void *tag, u32 arg);
void window_anim_step(void *window);
extern const u8 gLangBoxSizes[];
extern const u8 gText[];
extern u16 gUnk_02000008;
extern u16 gUnk_02000010;
extern u16 gUnk_02000054;
extern u16 gUnk_02000080;
void voice_setup_params(void *voice, void *block, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h);
void voice_set_data_ptr(void *voice, u32 a, u32 b, void *ptr);
s32 track_run(void *voice);
void frame_update(void);
void *heap_alloc(u32 size, u32 a, const void *tag, u32 c);
u32 read_varlen_plus1(const void *src);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
void driver_tables_init(void *block, const void *params);
void textbox_place_style(struct TextboxObj *obj);
void textbox_place_rect(struct TextboxObj *obj, s32 w, s32 h);
extern u8 iwram_overlay[];
extern const u8 gDriverParams[];
extern const u8 gTagWinMap[];
extern const u8 gTagDecomp[];
extern const u8 gTagDriver081e37c4[];
extern const u8 gTagVoice[];
extern const u8 gTagTextBuf[];
extern const u8 gTagBwsw[];
extern const u8 gSharedBg083a26d4[];
extern const u8 gPaletteRomA[];
extern const u8 gPaletteRomB[];
extern u32 (*gUnk_03000C84)();
extern const u8 gTagBoxTask[];
extern const u8 gTagMapTmp[];
extern const u8 gTagTrack[];
extern u16 gLangSpriteAttr[];
extern u16 gLangVoiceId[];
extern u16 gLangBoxSize[];
extern u32 gLangTrackPtrs[];
void cpu_set(const void *src, void *dst, u32 ctl);
void init_obj_09a8(u32 a, u32 b, u32 c, u32 d);
void *create_obj_de4(u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g);
void obj_load_record(void *obj, u32 a, u32 b, u32 c, u32 d);
void sprite_update_cd0(void *obj);

struct VoiceTrack
{
    u8 filler0[8];
    u8 *data;
};

/* The start of gSys: unk2 holds one bit per palette row still to upload. */
struct SysBlock
{
    u16 unk0;
    u16 unk2;
};

// One entry in each of the five languages. As a struct member the array is indexed with an
// ARRAY_REF, which loads the table's address before the language.
struct LangText
{
    u32 text[5];
};

extern u8 *gMemRoutines;
extern const u8 gBoxStyleVoice[];
/*
 * Prepares a textbox's tiles and map: clears its tile buffer and map, lays out the text of
 * the box style chosen by unk3C for the box's width, then writes the map entries of a
 * centred 16-row block of consecutive tiles, from 0xE001 on, in 32-entry rows.
 */
void textbox_setup_tiles(struct TextboxObj *obj)
{
    u32 styleIdx;
    const u8 *sizeTab;
    u16 boxWidth;
    u16 voiceOff;
    const u8 *margin;
    u16 voiceId;
    u8 *text;
    u16 *map;
    u16 tile;
    s32 row;
    s32 col;

    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk2C, 0x4B00);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk30, 0x500);
    styleIdx = ((u32)obj->unk3C << 28) >> 29;
    sizeTab = gBoxStyleSizes;
    boxWidth = *(u16 *)(sizeTab + styleIdx * 4);
    voiceOff = (styleIdx * 2 + 1) * 2;
    margin = &gBoxStyleVoice[styleIdx * 4];
    voiceId = *(u16 *)(gBoxStyleVoice + voiceOff);
    text = ((u8 **)(gText + 0x110EC0))[styleIdx];
    voice_setup_params(obj->unk38, obj->unk2C, (s16)boxWidth, *margin, 0, 0, 1, 2, 5, 3);
    voice_set_data_ptr(obj->unk38, 0, (u8)(voiceId + 1), text + 2);
    do
    {
        struct VoiceTrack *track = obj->unk38;
        u8 *data = track->data;

        /* skip a leading FF 0B 01 command */
        if (data[0] == 0xFF && data[1] == 0x0B && data[2] == 1)
            track->data = data + 3;
    } while ((track_run(obj->unk38) << 16) != 0);
    map = obj->unk30;
    tile = 0xE001;
    for (row = 0; row < 16; row++)
    {
        map += (0x1E - (s16)boxWidth) / 2;
        for (col = 0; col < (s16)boxWidth; col++)
            *map++ = tile++;
        map += (0x1E - (s16)boxWidth) / 2 + 2;
    }
}

/* Places the box window for obj's style (lang, bits 1-3 of unk3C): the size comes from gBoxStyleSizes
   (width at lang * 4, height at lang * 2 + 1), and the window is centred on the 30x20 tile screen. */
void textbox_place(struct TextboxObj *obj)
{
    u32 bits = (u32)obj->unk3C << 28;
    u32 widthBits = (u32)gBoxStyleSizes[(bits >> 29) * 4] << 24;
    u32 w = widthBits >> 24;
    u32 heightBits = (u32)gBoxStyleSizes[(u16)(((u8)(bits >> 28) >> 1) * 2 + 1) * 2] << 24;
    u32 h = heightBits >> 24;
    u8 x = 15 - (widthBits >> 25), y = 10 - (heightBits >> 25);

    window_place(&obj->unk48, obj->unk40, x, y, w, h, 0xC800);
}

extern const u8 gOamStyleBytes[];
extern const u16 gOamTextHalves[];
extern const u16 gOamArrowHalves[];
/*
 * Appends the textbox's sprites at the shadow OAM pointer (gSys + 0x880). While unk48[1] is 0 it
 * adds one sprite at (unk44, unk45) in box states 3-5, or five rows of two in state 2. Then the
 * object lists add theirs, and unless bit 0 of unk3C is set it adds the style label, three mark
 * pairs (from bits 4-6 of unk3C; outside link mode 2, bits 1-2 of gSys[0x888], the middle pair
 * uses 1 for both halves), four fixed sprites and the two arrow halves.
 */
void textbox_emit_oam(struct TextboxObj *task)
{
  struct TextboxObj *box;
  u16 *oam;
  u8 x;
  s32 i;
  u16 bit;
  box = task->unk14;
  oam = ((struct 
  {
    u8 filler0[0x880];
    u16 *oamPtr;
  } *) gSys)->oamPtr;
  x = 0x40;
  if (((s8) box->unk48[1]) == 0)
  {
    switch (box->state)
    {
      case 3:
      case 4:
      case 5:
        oam[0] = box->unk45 | 0x4000;
        oam[1] = box->unk44 | 0x8000;
        oam[2] = 0x78;
        oam += 4;
        break;

      case 2:
        for (i = 0; i < 5; i++)
        {
          oam[0] = (0x28 + (i * 0x12)) | 0x4000;
          oam[1] = 0x8058;
          oam[2] = 0x28 + (i * 0x10);
          oam += 4;
          oam[0] = (0x28 + (i * 0x12)) | 0x4000;
          oam[1] = 0x8078;
          oam[2] = 0x30 + (i * 0x10);
          oam += 4;
        }
        break;
    }
  }
  obj_list_pass_0a8c();
  gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
  oam = (u16 *) gUnk_03000D4C(gUnk_0203FFB8.root, oam);
  if ((box->unk3C & 1) == 0)
  {
    oam[0] = 0x4028;
    oam[1] = gOamStyleBytes[(((u32) box->unk3C) << 28) >> 29] | 0x8000;
    oam[2] = ((((((u32) box->unk3C) << 28) >> 29) * 16) + 0x28) | 0xC00;
    oam += 4;
    oam[0] = 0x4028;
    oam[1] = ((u16) (gOamStyleBytes[(((u32) box->unk3C) << 28) >> 29] + 0x20)) | 0x8000;
    oam[2] = ((((((u32) box->unk3C) << 28) >> 29) * 16) + 0x30) | 0xC00;
    oam += 4;
    for (i = 0; i < 3; i++, x += 0x18)
    {
      if (((gSys[0x888] & 6) != 2) && (i == 1))
      {
        bit = 1;
      }
      else
      {
        bit = ((u8) ((((struct TextboxFlags *) &box->unk3C)->marks >> i) ^ 1)) & 1;
      }
      oam[0] = x | 0x4000;
      oam[1] = 0x8098;
      oam[2] = (u16) ((bit << 12) | 0xC00) | gOamTextHalves[((struct TextboxFlags *) &box->unk3C)->style];
      oam += 4;
      if (((gSys[0x888] & 6) == 2) || (i != 1))
      {
        bit ^= 1;
      }
      oam[0] = x | 0x4000;
      oam[1] = 0x80B0;
      oam[2] = (u16) ((bit << 12) | 0xC00) | (gOamTextHalves[((struct TextboxFlags *) &box->unk3C)->style] + 8);
      oam += 4;
    }

    oam[0] = 0x4052;
    oam[1] = 0x4020;
    oam[2] = 0xC20;
    oam += 4;
    oam[0] = 0x4052;
    oam[1] = 0x4040;
    oam[2] = 0xC24;
    oam += 4;
    oam[0] = 0x406A;
    oam[1] = 0x4020;
    oam[2] = 0xCC0;
    oam += 4;
    oam[0] = 0x406A;
    oam[1] = 0x4040;
    oam[2] = 0xCC4;
    oam += 4;
    oam[0] = 0x4000;
    oam[1] = 0x8010;
    oam[2] = gOamArrowHalves[((struct TextboxFlags *) &box->unk3C)->style] | 0x1C00;
    oam += 4;
    oam[0] = 0x4000;
    oam[1] = 0x8030;
    oam[2] = (gOamArrowHalves[((struct TextboxFlags *) &box->unk3C)->style] + 8) | 0x1C00;
    oam += 4;
  }
  ((struct 
  {
    u8 filler0[0x880];
    u16 *oamPtr;
  } *) gSys)->oamPtr = oam;
}

struct TextboxObj *textbox_open_scene(struct TextboxObj *obj, u8 prio, u32 data)
{
  u32 zero;
  u8 *track;
  s32 rowAdd;
  s32 next;
  u8 *base;
  struct SysFlags888 *flags;
  struct TextboxObj *child;
  void *gfx;
  void *sprite;
  u16 *map;
  u8 *row8;
  vu16 *p;
  u16 *q;
  s32 i;
  s32 channel;
  u32 lang;
  u32 trackSrc;
  u32 offset;
  u16 voiceId;
  u16 boxW;
  u16 tile;
  s32 row;
  s32 x;
  task_insert(obj, prio, data);
  obj->unk18 = gTaskDescrTextbox;
  p = &gUnk_02000050;
  *p = 0xBF;
  gUnk_02000054 = 0x10;
  p -= 0x28;
  *p = 0;
  frame_update();
  base = gSys;
  gSys[0x31] = 2;
  flags = (struct SysFlags888 *) (base + 0x888);
  flags->bit5 = 1;
  flags->bit6 = 1;
  if (gSys[0x8C0] == 7)
  {
    base[0x8C0] = 1;
  }
  child = heap_alloc2(0x1C, 0, gTagBoxTask, 0);
  task_insert(child, 8, gTagBoxTask);
  child->unk18 = gTaskDescrBox;
  obj->unk34 = child;
  child->unk14 = obj;
  obj->unk1C |= 1;
  *((u16 *) (&obj->unk3C)) = 0;
  obj->filler1D[0] = 0x10;
  obj->unk38 = heap_alloc(0x800, 1, gTagWinMap, 0);
  gfx = heap_alloc(0x8000, 1, gTagDecomp, 0);
  gUnk_03000C84(gSharedBg083a26d4, gfx);
  cpu_fast_set(gfx, (void *) 0x06000000, (read_varlen_plus1(gSharedBg083a26d4) << 9) >> 11);
  if (gfx != NULL)
  {
    heap_free_a(gfx);
  }
  map = heap_alloc(0x800, 1, gTagMapTmp, 1);
  for (i = 0; i < 16; i++)
  {
    map[0x167 + i] = 0x106C + i;
  }

  cpu_fast_set(map, (void *) 0x0600E800, 0x200);
  if (map != NULL)
  {
    heap_free_a(map);
  }
  init_obj_09a8(0x2000, 8, 0, 0);
  sprite = create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
  *((void **) obj->unk48) = sprite;
  obj_load_record(sprite, 0, -1, 0, 0);
  sprite_update_cd0(*((void **) obj->unk48));
  ((union 
  {
    u16 raw;
  } *) (*((void **) obj->unk48)))->raw = gLangSpriteAttr[(gSys[0x8C0] * 2) + 1];
  ((u16 *) (*((void **) obj->unk48)))[1] = 0x5A;
  if ((gSys[0x888] & 6) == 0)
  {
    cpu_fast_set(gPaletteRomA, &gUnk_02000080, 0x78);
  }
  else
  {
    cpu_fast_set(gPaletteRomB, &gUnk_02000080, 0x78);
  }
  gUnk_02000080 = 0x7FFF;
  ((struct SysBlock *) gSys)->unk2 = 0xFFFF;
  obj->unk2C = heap_alloc(((u32) thunk_set_r0_91_jump) - ((u32) iwram_overlay), 0, gTagDriver081e37c4, 1);
  driver_tables_init(obj->unk2C, gDriverParams);
  obj->unk30 = heap_alloc2(0x14, 0, gTagVoice, 1);
  obj->unk20 = heap_alloc(0x12C1F, 1, gTagTextBuf, 1);
  obj->unk24 = (void *) ((((u32) obj->unk20) + 0x1F) & 0xFFFFFFE0);
  obj->unk28 = heap_alloc(0x2800, 1, gTagBwsw, 1);
  zero = 0;
  cpu_fast_set(&zero, (void *) 0x06004000, 0x01000008);
  track = heap_alloc(0x100, 0, gTagTrack, 0);
  for (channel = 0; channel < 5; channel = next)
  {
    lang = gSys[0x8C0];
    voiceId = gLangVoiceId[(lang * 5) + channel];
    boxW = gLangBoxSize[(lang * 10) + (channel * 2)];
    trackSrc = ((u32 *) gLangTrackPtrs[channel])[lang];
    track[0] = 0xFF;
    track[1] = 0x35;
    cpu_set(((u8 *) trackSrc) + 2, track + 2, 0x7F);
    voice_setup_params(obj->unk30, ((u8 *) obj->unk24) + (channel * 0x3C00), (s16) boxW, 0, 0, 0, 1, 2, 5, 3);
    voice_set_data_ptr(obj->unk30, 0, (u8) voiceId, track);
    offset = channel * 0x800;
    next = channel + 1;
    do
    {
      struct VoiceTrack *tr = obj->unk30;
      u8 *d = tr->data;
      if (((d[0] == 0xFF) && (d[1] == 0x0B)) && (d[2] == 1))
      {
        tr->data = d + 3;
      }
    }
    while ((track_run(obj->unk30) << 16) != 0);
    row8 = ((u8 *) obj->unk28) + offset;
    tile = 0xE001;
    for (row = 0; row < 16; row++)
    {
      row8 += ((0x1E - (s16) boxW) / 2) * 2;
      for (x = 0; x < (s16) boxW; x++)
      {
        *((u16 *) row8) = tile++;
        row8 += 2;
      }
      rowAdd = ((0x1E - (s16) boxW) / 2) * 2 + 4;
      row8 += rowAdd;
    }
  }

  heap_free_a(track);
  cpu_fast_set(obj->unk24, (void *) 0x06004020, 0xF00);
  cpu_fast_set(obj->unk28, (void *) 0x06002000, 0x200);
  p = &gUnk_02000008;
  *p = 0x406;
  p++;
  *p = 0x1C02;
  p++;
  *p = 0x1D01;
  q = &gUnk_02000010;
  *q = 0;
  q++;
  *q = 0;
  q++;
  *q = 0;
  q++;
  *q = 0;
  q++;
  *q = 0;
  q++;
  *q = 0;
  textbox_place_rect(obj, gLangBoxSize[gSys[0x8C0] * 10], gLangBoxSize[(gSys[0x8C0] * 10) + 1]);
  p = &gUnk_02000050;
  *p = 0xBF;
  gUnk_02000054 = 0;
  p -= 0x28;
  *p = 0x3340;
  return obj;
}

/* Frees a textbox: its voice and buffers, the sound and display state it set up
 * (sys flags, the sys state byte and the DISPCNT shadow), then its task node. */
void textbox_free(struct TextboxObj *obj, u32 taskKind)
{
    u8 *sys;
    struct SysFlags888 *sysFlags;

    obj->unk18 = gTaskDescrTextbox;
    if (obj->unk34)
        task_remove(obj->unk34, 3);
    if (obj->unk38)
        heap_free_a(obj->unk38);
    if (obj->unk20)
        heap_free_a(obj->unk20);
    if (obj->unk28)
        heap_free_a(obj->unk28);
    if (obj->unk2C)
        heap_free_a(obj->unk2C);
    heap_free_b(obj->unk30);
    run_pending_obj_callbacks();
    sys = gSys;
    sysFlags = (struct SysFlags888 *)(sys + 0x888);
    sysFlags->bit5 = 0;
    sysFlags->bit6 = 0;
    sysFlags->bit3 = 0;
    {
        u8 *state = sys + 0x31;
        u16 zero = 0;
        u16 *dispcntShadow;

        *state = 2;
        dispcntShadow = (u16 *)0x02000000;
        *dispcntShadow = zero;
        dispcntShadow[0x28] = zero;
    }
    task_remove(obj, taskKind);
}

#define CHANNEL_SLICE 0x3C00
#define MAP_BYTES 0x800
#define KEY_A 1
#define KEY_B 2
#define KEY_START 8
#define KEY_LEFT_RIGHT 0x30
#define NO_SAVE_BLOCK 0xFFFF
#define SAVE_INDEX_END 0x400
#define LANG_RESET 7

void set_slot_value(u32 slot, u32 value);
void obj_release_slots(void *obj);
u16 save_blocks_write(u16 first, u16 size);
void init_save_buffer(void);
void dma_copy_or_queue(const void *src, void *dst, u32 count, u32 mode, u32 extra);
void update_obj_list(void);
void scene_create(void *scene, u32 kind, const void *tag);

/* TextboxObj of the save screen (textbox_step): unk3C is the next save block to write */
struct SaveTextbox
{
    u8 filler0[0x3C];
    u32 saveIndex : 16;
    u32 rest3E : 16;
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
} __attribute__((packed));

/* Window bounds in the buffered I/O copy (WIN0H/WIN1H at 0x40, WIN0V/WIN1V at 0x44). */
struct BgReqWin
{
    u8 filler0[0x40];
    u8 win0Right;
    u8 win0Left;
    u8 win1Right;
    u8 win1Left;
    u8 win0Bottom;
    u8 win0Top;
    u8 win1Bottom;
    u8 win1Top;
};

/* DISPCNT's high byte in the buffered I/O copy (gBgRequestPtr + 1) */
struct DispCntHi
{
    u8 lo5 : 5;
    u8 win0On : 1;
    u8 win1On : 1;
    u8 objWinOn : 1;
} __attribute__((packed));

/* One flag byte, bit by bit (gSys 0x88A-0x88C, TextboxObj.unk1C, the window byte at unk40) */
struct FlagBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

static inline void bg_req_or(u32 off, u32 bits)
{
    gBgRequestPtr[off] |= bits;
}

extern const u8 gTagSceneKind[];
/* One frame of a text box: state 0 is the open box (A or left/right answers the prompt), 1 is the answer box, 2 writes the save block and moves the window, 3-4 wait and close, 5 frees the box and starts the next scene. */
void textbox_step(struct TextboxObj *obj)
{
    u32 nextIndex;
    u16 *spriteAttr;

    switch (obj->state)
    {
    case 0:
        if (((s8 *)&obj->unk40)[1] > 0)
        {
            window_anim_step(&obj->unk40);
            if (((s8 *)&obj->unk40)[1] == 0 && (((u8 *)&obj->unk40)[0] & 1))
            {
                dma_copy_or_queue((u8 *)obj->unk24 + CHANNEL_SLICE, (void *)0x06004020, CHANNEL_SLICE, 0, 0x20);
                dma_copy_or_queue((u8 *)obj->unk28 + MAP_BYTES, (void *)0x06002000, MAP_BYTES, 0, 0x20);
                ((struct FlagBits *)&obj->unk1C)->b0 = 1;
                textbox_place_rect(obj, gLangBoxSize[gSys[0x8C0] * 10 + 2], gLangBoxSize[gSys[0x8C0] * 10 + 3]);
                ((u16 *)*(void **)obj->unk48)[1] = 0x62;
                obj->state = 1;
            }
        }
        else if (((struct SysKeys2A *)gSys)->keys & KEY_A)
        {
            ((struct DispCntHi *)&gBgRequestPtr[1])->win0On = 1;
            ((struct FlagBits *)&obj->unk40)->b0 = 1;
            ((s8 *)&obj->unk40)[1] = 7;
            set_slot_value(0x60, 0xFFFFFFFF);
            if (obj->unk1C & 1)
                obj->state = 5;
        }
        else if (((struct SysKeys2A *)gSys)->keys & KEY_LEFT_RIGHT)
        {
            ((struct FlagBits *)&obj->unk1C)->b0 ^= 1;
            set_slot_value(0x5F, 0xFFFFFFFF);
        }
        spriteAttr = *(u16 **)obj->unk48;
        *spriteAttr = (obj->unk1C & 1) == 0 ? gLangSpriteAttr[gSys[0x8C0] * 2] : gLangSpriteAttr[gSys[0x8C0] * 2 + 1];
        break;
    case 1:
        if (((s8 *)&obj->unk40)[1] > 0)
        {
            s32 now;

            window_anim_step(&obj->unk40);
            now = ((s8 *)&obj->unk40)[1];
            if (now == 1 && (now &= ((u8 *)&obj->unk40)[0]))
            {
                dma_copy_or_queue((u8 *)obj->unk24 + 0x7800, (void *)0x06004020, CHANNEL_SLICE, 0, 0x20);
                dma_copy_or_queue((u8 *)obj->unk28 + 0x1000, (void *)0x06002000, MAP_BYTES, 0, 0x20);
            }
            if (((s8 *)&obj->unk40)[1] == 0 && (((u8 *)&obj->unk40)[0] & 1))
            {
                textbox_place_rect(obj, gLangBoxSize[gSys[0x8C0] * 10 + 4], gLangBoxSize[gSys[0x8C0] * 10 + 5]);
                ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->obj = 1;
                obj_release_slots(*(void **)obj->unk48);
                obj->state = 2;
            }
        }
        else if (((struct SysKeys2A *)gSys)->keys & KEY_A)
        {
            ((struct DispCntHi *)&gBgRequestPtr[1])->win0On = 1;
            ((struct FlagBits *)&obj->unk40)->b0 = 1;
            ((s8 *)&obj->unk40)[1] = 7;
            set_slot_value(0x60, 0xFFFFFFFF);
            if (obj->unk1C & 1)
                obj->state = 5;
        }
        else if (((struct SysKeys2A *)gSys)->keys & KEY_LEFT_RIGHT)
        {
            ((struct FlagBits *)&obj->unk1C)->b0 ^= 1;
            set_slot_value(0x5F, 0xFFFFFFFF);
        }
        spriteAttr = *(u16 **)obj->unk48;
        *spriteAttr = (obj->unk1C & 1) == 0 ? gLangSpriteAttr[gSys[0x8C0] * 2] : gLangSpriteAttr[gSys[0x8C0] * 2 + 1];
        break;
    case 2:
        if (((s8 *)&obj->unk40)[1] > 0)
        {
            s32 frames;
            u8 *sys;

            window_anim_step(&obj->unk40);
            frames = ((s8 *)&obj->unk40)[1];
            if (frames != 0)
                break;
            init_save_buffer();
            ((struct DispCntHi *)&gBgRequestPtr[1])->win1On = 1;
            gBgRequestPtr[0x42] = 0x38;
            gBgRequestPtr[0x43] = 0x38;
            gBgRequestPtr[0x46] = 0xA0;
            gBgRequestPtr[0x47] = frames;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->bg0 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->bg1 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->bg2 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->bg3 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->obj = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->effects = 0;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg0 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg1 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg2 = 0;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg3 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->obj = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->effects = 0;
            *(u16 *)0x02000000 |= 0x400;
            sys = gSys;
            ((struct FlagBits *)&sys[0x88A])->b3 = 0;
            ((struct FlagBits *)&sys[0x88C])->b0 = 0;
            break;
        }
        nextIndex = save_blocks_write(((struct SaveTextbox *)obj)->saveIndex, 8);
        if (nextIndex == NO_SAVE_BLOCK)
        {
            u8 *sys = gSys;

            ((struct FlagBits *)&sys[0x88C])->b0 = 1;
            sys[0x8C0] = LANG_RESET;
            ((struct FlagBits *)&sys[0x88A])->b4 = 0;
            ((struct FlagBits *)&sys[0x88B])->b0 = 0;
            ((struct FlagBits *)&sys[0x88A])->b3 = 1;
            dma_copy_or_queue((u8 *)obj->unk24 + 0xF000, (void *)0x06004020, CHANNEL_SLICE, 0, 0x20);
            dma_copy_or_queue((u8 *)obj->unk28 + 0x2000, (void *)0x06002000, MAP_BYTES, 0, 0x20);
            obj->filler1D[0] = 0xF0;
            *(u16 *)0x02000000 &= 0xFBFF;
            obj->state = 4;
            break;
        }
        ((struct SaveTextbox *)obj)->saveIndex = nextIndex;
        ((struct BgReqWin *)gBgRequestPtr)->win1Right = (*(volatile u16 *)&obj->unk3C >> 3) + 0x38;
        if (*(volatile u16 *)&obj->unk3C != SAVE_INDEX_END)
            break;
        {
            u8 *sys = gSys;

            ((struct FlagBits *)&sys[0x88C])->b0 = 1;
            sys[0x8C0] = LANG_RESET;
            ((struct FlagBits *)&sys[0x88A])->b4 = 0;
            ((struct FlagBits *)&sys[0x88B])->b0 = 0;
            ((struct FlagBits *)&sys[0x88A])->b3 = 1;
        }
        ((struct DispCntHi *)&gBgRequestPtr[1])->win1On = 0;
        dma_copy_or_queue((u8 *)obj->unk24 + 0xB400, (void *)0x06004020, CHANNEL_SLICE, 0, 0x20);
        dma_copy_or_queue((u8 *)obj->unk28 + 0x1800, (void *)0x06002000, MAP_BYTES, 0, 0x20);
        obj->filler1D[0] = 0xF0;
        obj->state = 3;
        break;
    case 3:
    case 4:
        if (--obj->filler1D[0] == 0 || (((struct SysKeys2A *)gSys)->keys & 0xB))
        {
            ((struct DispCntHi *)&gBgRequestPtr[1])->win0On = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg0 = 0;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg1 = 0;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg2 = 0;
            ((struct FlagBits *)&obj->unk40)->b0 = 1;
            ((s8 *)&obj->unk40)[1] = 7;
            obj->state = 5;
        }
        break;
    case 5:
        window_anim_step(&obj->unk40);
        if (((s8 *)&obj->unk40)[1] != 0)
            break;
        if (obj != NULL)
            textbox_free(obj, 3);
        scene_create(heap_alloc2(0x4C, 0, gTagSceneObj, 0), 8, gTagSceneKind);
        return;
    }
    update_obj_list();
}

/* Set up a textbox task: its font tiles and palette, the voice/text player for the box's language, and the box's tilemap (a 16-row window centred in the 30-column screen). */
struct TextboxObj *textbox_create(struct TextboxObj *obj, u32 kind)
{
    u32 zero_word;
    void *tiles;
    u8 *sys;
    u32 lang_idx;
    u32 text_ptr;
    const u8 *box_sizes;
    s32 margin;
    u16 box_w;
    u16 *tilemap;
    vu16 *p;
    u16 *q;
    void *aligned_gfx;
    u16 tile_num;
    s32 x;
    s32 y;

    task_insert(obj, kind & 0xFF);
    obj->unk18 = gTextboxTaskClass;
    p = &gUnk_02000050;
    *p = 0xBF;
    p += 2;
    *p = 0x10;
    p -= 0x2A;
    *p = 0;
    frame_update();
    obj->unk1C = 0xF0;
    obj->unk34 = heap_alloc(0x800, 1, gTagWinMap, 0);
    tiles = heap_alloc(0x8000, 1, gTagDecomp, 0);
    gUnk_03000C84(gSharedBg083a26d4, tiles);
    cpu_fast_set(tiles, (void *)0x06000000, (read_varlen_plus1(gSharedBg083a26d4) << 9) >> 11);
    if (tiles != NULL)
        heap_free_a(tiles);
    if ((gSys[0x888] & 6) == 0)
    {
        cpu_fast_set(gPaletteRomA, &gUnk_02000080, 0x78);
    }
    else
    {
        cpu_fast_set(gPaletteRomB, &gUnk_02000080, 0x78);
    }
    gUnk_02000080 = 0x7FFF;
    sys = gSys;
    ((struct SysBlock *)sys)->unk2 = 0xFFFF;
    obj->unk2C = heap_alloc((u32)thunk_set_r0_91_jump - (u32)iwram_overlay, 0, gTagDriver081e37c4, 1);
    driver_tables_init(obj->unk2C, gDriverParams);
    obj->unk30 = heap_alloc2(0x14, 0, gTagVoice, 1);
    obj->unk20 = heap_alloc(0x1001F, 1, gTagTextBuf, 1);
    obj->unk24 = (void *)(((u32)obj->unk20 + 0x1F) & 0xFFFFFFE0);
    obj->unk28 = heap_alloc(0x2000, 1, gTagBwsw, 1);
    zero_word = 0;
    cpu_fast_set(&zero_word, (void *)0x06004000, 0x01000008);
    lang_idx = sys[0x8C0] == 7 ? 0 : sys[0x8C0];
    text_ptr = ((const struct LangText *)(gText + 0x110DD0))->text[lang_idx];
    box_sizes = gLangBoxSizes;
    box_w = *(const u16 *)(box_sizes + (sys[0x8C0] << 2));
    voice_setup_params(obj->unk30, obj->unk24, box_w, 0, 0, 0, 1, 2, 5, 0);
    voice_set_data_ptr(obj->unk30, 0, 0x48, (void *)(text_ptr + 2));
    do
    {
        struct VoiceTrack *track = obj->unk30;
        u8 *data = track->data;

        if (data[0] == 0xFF && data[1] == 0x0B && data[2] == 1)
            track->data = data + 3;
    } while ((track_run(obj->unk30) << 16) != 0);
    tilemap = obj->unk28;
    tile_num = 0xE001;
    y = 0;
    aligned_gfx = obj->unk24;
    margin = (0x1E - box_w) / 2;
    for (; y < 16; y++)
    {
        tilemap += margin;
        for (x = 0; x < box_w; x++)
        {
            *tilemap++ = tile_num++;
        }
        tilemap += margin + 2;
    }
    cpu_fast_set(aligned_gfx, (void *)0x06004020, 0x1000);
    cpu_fast_set(obj->unk28, (void *)0x06002000, 0x200);
    p = &gUnk_02000008;
    *p = 0x406;
    p++;
    *p = 0x1C02;
    q = &gUnk_02000010;
    *q = 0;
    q++;
    *q = 0;
    q++;
    *q = 0;
    q++;
    *q = 0;
    textbox_place_style(obj);
    p = &gUnk_02000050;
    *p = 0xBF;
    gUnk_02000054 = 0;
    p -= 0x28;
    *p = 0x3340;
    return obj;
}

/* Frame update of a notice textbox (textbox_create). State 0: lets the window's open animation
   (window at unk38: byte 0 bit 0 = closing, byte 1 = frames left) run, then waits until unk1C
   frames have passed or A, B or START is pressed and starts closing the window. State 1: once it
   has closed, frees the textbox (as textbox_task_free does) and starts the next scene task. */
void textbox_update(struct TextboxObj *obj)
{
    switch (obj->state)
    {
    case 0:
    {
        s32 frames;
        s32 timeLeft;

        frames = ((s8 *)&obj->unk38)[1];
        if (frames > 0)
        {
            window_anim_step(&obj->unk38);
            break;
        }
        timeLeft = obj->unk1C - 1;
        obj->unk1C = timeLeft;
        /* still counting down (low byte) and no key pressed */
        if ((timeLeft << 24) != 0 && (((struct SysKeys2A *)gSys)->keys & (KEY_A | KEY_B | KEY_START)) == 0)
            break;
        bg_req_or(1, 0x20);
        ((u8 *)&obj->unk38)[0] |= 1;
        ((u8 *)&obj->unk38)[1] = 7;
        obj->state = 1;
        break;
    }
    case 1:
    {
        s32 frames;

        window_anim_step(&obj->unk38);
        frames = ((s8 *)&obj->unk38)[1];
        if (frames != 0)
            break;
        if (obj != NULL)
        {
            obj->unk18 = gTextboxTaskClass;
            if (obj->unk34 != NULL)
                heap_free_a(obj->unk34);
            if (obj->unk20 != NULL)
                heap_free_a(obj->unk20);
            if (obj->unk28 != NULL)
                heap_free_a(obj->unk28);
            if (obj->unk2C != NULL)
                heap_free_a(obj->unk2C);
            heap_free_b(obj->unk30);
            *(u16 *)0x02000000 = 0;
            *(u16 *)0x02000050 = 0;
            task_remove(obj, 3);
        }
        scene_start_task(heap_alloc2(0xE4, 0, gTagSceneObj, 0), 8, gTagSceneObj, 2);
        break;
    }
    }
}

/* Places the textbox window centred on the screen, sized for the box of the current language
   (gLangBoxSizes: a 4-byte entry per language, width at +0 and height at +2, in tiles). */
void textbox_place_style(struct TextboxObj *obj)
{
    const u8 *sizes = gLangBoxSizes;
    u32 lang = gSys[0x8C0];
    u32 wt = (u32)sizes[lang * 4] << 24;
    u32 w = wt >> 24;
    u32 ht = (u32)sizes[(u16)(lang * 2 + 1) * 2] << 24;
    u32 h = ht >> 24;
    u8 x = 15 - (wt >> 25), y = 10 - (ht >> 25);

    window_place(&obj->unk38, obj->unk34, x, y, w, h, 0xE000);
    gBgRequestPtr[0x4A] |= 0x10;
}

/* Frees a textbox's buffers (unk20, unk28, unk2C, unk34 when set; unk30 always), resets the 0x02000000
 * and BLDCNT (0x02000050) shadow registers, points its task class back at gTextboxTaskClass and
 * removes the object from the task list under kind. Used when a notice textbox closes. */
void textbox_task_free(struct TextboxObj *obj, u32 kind)
{
    obj->unk18 = gTextboxTaskClass;
    if (obj->unk34 != NULL)
        heap_free_a(obj->unk34);
    if (obj->unk20 != NULL)
        heap_free_a(obj->unk20);
    if (obj->unk28 != NULL)
        heap_free_a(obj->unk28);
    if (obj->unk2C != NULL)
        heap_free_a(obj->unk2C);
    heap_free_b(obj->unk30);
    *(u16 *)0x02000000 = 0;
    *(u16 *)0x02000050 = 0;
    task_remove(obj, kind);
}

/* Draws the object list into OAM: sorts it with the copied routine gUnk_03000D48, writes its objects
   with gUnk_03000D4C from the next free OAM entry, and keeps that entry in gSys + 0x880. */
void oam_emit_objects(void)
{
    u8 *sys;
    u32 *oamNext;
    u32 oam;

    sys = gSys;
    oamNext = (u32 *)(sys + 0x880);
    oam = *oamNext;
    obj_list_pass_0a8c();
    gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
    oam = gUnk_03000D4C(gUnk_0203FFB8.root, oam);
    *oamNext = oam;
}

/* Centres a width x height box of tiles on the screen (tile 15, 10 is the centre) and places the
 * textbox's window there, then flags the window layer in the buffered I/O copy for upload. */
void textbox_place_rect(struct TextboxObj *obj, s32 width, s32 height)
{
    u32 left;
    u32 top;
    void *window;
    void *data;

    left = 0xF - width / 2;
    top = 0xA - height / 2;
    window = &obj->unk40;
    data = obj->unk38;
    window_place(window, data, (u8)left, (u8)top, (u8)width, (u8)height, 0xE000);
    *(gBgRequestPtr + 0x4A) |= 0x10;
}

/* Centres a w x h box of tiles on the screen (tile 15, 10 is the centre), places its window there, and
 * stores where a pointer for the box sits: unk44 is the box's centre x and unk45 its bottom edge, in
 * pixels, less the sprite offsets 0x10 and 0x16. */
void textbox_place_anchor(struct TextboxObj *obj, s32 w, s32 h)
{
    u32 left;
    u32 top;

    left = (u8)(0xF - w / 2);
    top = (u8)(0xA - h / 2);
    window_place(&obj->unk48, obj->unk40, left, top, (u8)w, (u8)h, 0xC800);
    obj->unk44 = (u8)((left << 3) + (w << 2) - 0x10);
    obj->unk45 = (u8)(((top + h) << 3) - 0x16);
}

/* Frees a textbox: clears its description, runs its pending callbacks, removes its task, and frees its
 * buffers. The serial link is turned off unless the box's flag bit 0 says it was never using it, and the
 * BLDCNT shadow (gUnk_02000050) is reset to its normal value. */
void textbox_free_disable_link(struct TextboxObj *obj, u32 taskKind)
{
    obj->unk18 = gDescTextbox;
    run_pending_obj_callbacks();
    if (obj->unk20 != NULL)
        task_remove(obj->unk20, 3);
    if (obj->unk40 != NULL)
        heap_free_a(obj->unk40);
    if (obj->unk24 != NULL)
        heap_free_a(obj->unk24);
    if (obj->unk30 != NULL)
        heap_free_a(obj->unk30);
    if (obj->unk34 != NULL)
        heap_free_a(obj->unk34);
    heap_free_b(obj->unk38);
    if ((obj->unk3C & 1) == 0)
        serial_link_disable();
    gSys[0x31] = 2;
    *(u16 *)0x02000000 = 0;
    gUnk_02000050 = 0x10;
    task_remove(obj, taskKind);
}

/* Inserts a description-box task at the given priority and points it at the box's description data. */
struct TaskDescObj *task_descr_box_init(struct TaskDescObj *obj, u8 prio)
{
    task_insert(obj, prio);
    obj->desc = gTaskDescrBox;
    return obj;
}

/* Inserts a child task at the given priority and points it at the child description data (gDescChild). */
struct TaskDescObj *desc_child_init(struct TaskDescObj *obj, u8 prio)
{
    task_insert(obj, prio);
    obj->desc = gDescChild;
    return obj;
}

/* A sprite of the Game Over screen (create_obj_de4). */
struct OverlaySprite
{
    u16 x;                          /* 0x00 */
    u16 y;                          /* 0x02 */
    u8 filler4[0x11 - 4];
    u8 lo11 : 6;                    /* 0x11 */
    u8 flipH : 1;
    u8 flipV : 1;
    u8 flags12;                     /* 0x12 */
    u8 filler13[0x1F - 0x13];
    u8 q0 : 2;                      /* 0x1F */
    u8 q1 : 2;
    u8 q2 : 2;
    u8 q3 : 2;
    u8 filler20;
    u8 anim21;                      /* 0x21 */
};

/* How a bro shows on the Game Over screen: 8 bytes per bro at +0x78 of the party data
   (gParty, or the copy in a save slot). */
struct OverlayBroLook
{
    u16 spriteId;                   /* 0x78 */
    u8 anim;                        /* 0x7A */
    u8 frame;                       /* 0x7B */
    u8 unk7C;                       /* 0x7C */
    u8 flipH : 1;                   /* 0x7D */
    u8 flipV : 1;
    u8 rest7D : 6;
    u8 filler7E[2];
};

/* The part of the party data (gParty, or the copy at +0x1C of a save slot) the Game Over screen reads. */
struct OverlayParty
{
    u8 filler0[0x78];
    struct OverlayBroLook looks[2]; /* 0x78: Mario, Luigi */
};

/* The save image gUnk_03000FFC points to: OverlayObj.save40 is &slots[n].data[4]. */
struct OverlaySaveSlot
{
    u8 data[0x6F8];
};

struct OverlaySaveFile
{
    u8 header[0x10];
    struct OverlaySaveSlot slots[3];
};

/* One choice of a Game Over style (gStyleRecordPtrs[style], 16 bytes each). */
struct OverlayChoice
{
    u8 filler0[4];
    u16 lo4 : 6;                    /* 0x04 */
    u16 area : 9;                   /* text id for area_table_lookup_081240AC */
    u16 hi4 : 1;
    u8 filler6[4];
    u8 flagsA;                      /* 0x0A: bit 1 = the last choice */
    u8 fillerB;
    u8 **text;                      /* 0x0C: one per language */
};

/* The Game Over screen; overlay_update and overlay_free are in code_080554E4.c. */
struct OverlayObj
{
    u8 state;                       /* 0x00 */
    u8 filler1[0x13];
    u8 *owner14;                    /* 0x14 */
    const void *vtable;             /* 0x18 */
    u16 timer1C;                    /* 0x1C */
    u8 filler1E[2];
    void *heap20;                   /* 0x20 */
    void *tiles24;                  /* 0x24: heap20 aligned to 32 bytes */
    void *heap28;                   /* 0x28 */
    void *heap2C;                   /* 0x2C: the text voice */
    void *task30;                   /* 0x30 */
    u8 hasSave : 1;                 /* 0x34 */
    u8 notFirst : 1;                /* a choice other than the first is selected */
    u8 rest34 : 6;
    u8 style35;                     /* 0x35 */
    s8 sel36;                       /* 0x36: selected choice */
    u8 selMin37;                    /* 0x37 */
    u8 selMax38;                    /* 0x38 */
    u8 unk39[4];                    /* 0x39 */
    u8 filler3D[3];
    u8 *save40;                     /* 0x40: the save slot in use, or NULL */
    struct OverlaySprite *cursor44; /* 0x44 */
    struct OverlaySprite *sprites48[4];
    struct OverlaySprite *sprites58[4];
};

/* x and y of the four sprites at OverlayObj.sprites58 */
struct OverlayXY
{
    u16 x;
    u16 y;
};

/* One step of a voice's text, skipping the 0xFF 0x0B 0x01 code; nonzero while there is more. */
static inline u16 overlay_voice_step(struct VoiceTrack *tr)
{
    u8 *d = tr->data;

    if (d[0] == 0xFF && d[1] == 0x0B && d[2] == 1)
        tr->data = d + 3;
    return track_run(tr);
}

/* The same, also skipping the 0xFF 0x00 code. */
static inline u16 overlay_voice_step_all(struct VoiceTrack *tr)
{
    u8 *d = tr->data;

    if (d[0] == 0xFF)
    {
        if (d[1] == 0)
            tr->data = d + 2;
        else if (d[1] == 0x0B && d[2] == 1)
            tr->data = d + 3;
    }
    return track_run(tr);
}

extern const u8 gOverlayVtable[];
extern const u8 gChildVtable[];
extern struct OverlayChoice *gStyleRecordPtrs[];
extern u32 gUnk_03000FFC;
extern u32 gUnk_03000D40;
extern const u8 gTagGodr[];
extern const u8 gTagDstw[];
extern const u8 gGameOverTextEnEs[];
extern u32 gUnk_03000C78;
extern u8 *gParty;
extern const struct OverlayXY gOverlayOamTemplate[];
extern const u8 gTagBbwf[];
extern const u8 gTagBbwi[];
extern const u8 gTagBbww[];
extern u8 gSysLang;
extern const u8 gOverlayPalA[];
extern const u8 gOverlayPalB[];
extern u16 gUnk_02000400[];
extern vu16 gUnk_02000018;
extern vu16 gUnk_0200001C;
void sub_0800063C(void);
void *rom_table_entry(u32 idx, s32 *size);
u8 save_slot_in_use(void);
void refresh_hud_tiles(void *tiles);
void find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
u32 area_table_lookup_081240AC(u16 entry);
void set_slot_target(u32 idx, u32 value, u32 mode);
struct OverlayObj *overlay_init(struct OverlayObj *obj, u8 kind, const void *tag, u8 style)
{
    struct OverlayChoice *choice;
    struct OverlayObj *child;
    void *gfx;
    void *src;
    s32 size;
    u16 slots;
    s32 i;
    s32 j;
    s32 k;
    struct OverlayParty *member;
    u32 hide;
    u32 id;
    u8 voiceId;
    u16 more;
    u16 *map;
    u16 tile;
    s32 row;
    s32 x;
    struct VoiceTrack *tr;
    void *text;
    u8 *lang;
    u8 *sys;
    u16 *pal = &gUnk_02000080;
    u32 zero;

    task_insert(obj, kind, tag);
    obj->vtable = gOverlayVtable;
    {
        register vu16 *p asm("r1") = &gUnk_02000050;

        *p = 0xFF;
        p += 2;
        *p = 0x10;
        p -= 0x2A;
        *p = 0;
    }
    frame_update();
    choice = gStyleRecordPtrs[style];
    sys = gSys;
    ((struct FlagBits *)&sys[0x889])->b0 = 0;
    obj->hasSave = save_slot_in_use();
    obj->save40 = obj->hasSave ? &((struct OverlaySaveFile *)gUnk_03000FFC)->slots[(gUnk_03000D40 << 28) >> 30].data[4] : NULL;
    obj->style35 = style;
    obj->selMin37 = !obj->hasSave;
    obj->selMax38 = 1;
    while (!(choice[obj->selMax38 - 1].flagsA & 2))
        obj->selMax38++;
    obj->sel36 = obj->selMin37;
    obj->timer1C = 0x10;
    obj->notFirst = obj->hasSave ^ 1;
    child = heap_alloc2(0x1C, 0, gTagGodr, 0);
    task_insert(child, 8, gTagGodr);
    child->vtable = gChildVtable;
    obj->task30 = child;
    child->owner14 = (u8 *)obj;
    gfx = heap_alloc(0x8000, 1, gTagDstw, 0);
    slots = 0;
    src = rom_table_entry(0x25, NULL);
    gUnk_03000C84(src, gfx);
    cpu_fast_set(gfx, (void *)0x06004000, (read_varlen_plus1(src) / 4) & 0x1FFFFF);
    src = rom_table_entry(0x2D, NULL);
    gUnk_03000C84(src, gfx);
    cpu_fast_set(gfx, (void *)0x0600C800, (read_varlen_plus1(src) / 4) & 0x1FFFFF);
    src = rom_table_entry((gSys[0x888] & 6) == 0 ? 0x2B : 0x2C, &size);
    {
        u32 n = (size / 4) & 0x1FFFFF;

        cpu_fast_set(src, pal, n);
    }
    ((struct SysBlock *)gSys)->unk2 = 0xFFFF;
    gUnk_03000C84(gGameOverTextEnEs, gfx);
    cpu_fast_set(gfx, (void *)0x06010000, (read_varlen_plus1(gGameOverTextEnEs) / 4) & 0x1FFFFF);
    src = rom_table_entry(6, NULL);
    gUnk_03000C84(src, gfx);
    refresh_hud_tiles(gfx);
    cpu_fast_set(gfx, (void *)0x06010400, (read_varlen_plus1(src) / 4) & 0x1FFFFF);
    gUnk_03000C78 = 0;
    if (gfx != NULL)
        heap_free_a(gfx);
    init_obj_09a8(0x4000, 0, 0, 0);
    find_or_alloc_obj_slots(5, 0x6003, 0, 0, 0, &slots, -1);
    find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, &slots, -1);
    obj->cursor44 = create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
    obj_load_record(obj->cursor44, 0, -1, 0, 0);
    sprite_update_cd0(obj->cursor44);
    obj->cursor44->x = 0x20;
    obj->cursor44->y = obj->sel36 * 28 + 0x31;
    zero = 0;
    for (i = obj->hasSave ? 0 : 2; i < 4; i++)
    {
        member = i < 2 ? (struct OverlayParty *)(obj->save40 + 0x1C) : (struct OverlayParty *)gParty;
        hide = 0;
        if (i < 2)
        {
            u8 *save = obj->save40;

            if ((*(u32 *)save & 0x40020) == 0)
                hide = (((u32)save[0] << 28) >> 31) != i;
        }
        else
        {
            u8 b = obj->owner14[0x208];

            if ((b & 0x50) == 0 && (((u32)b << 29) >> 31) != (i & 1))
                hide = 1;
        }
        if (!hide)
        {
            id = member->looks[i & 1].spriteId;
            if (id == 0)
                id = !(i & 1) ? 0x1001 : 0x1002;
        }
        else
            id = 0x6006;
        obj->sprites48[i] = create_obj_de4(0, id, 1, -1, -1, -1, -1);
        obj_load_record(obj->sprites48[i], !hide ? member->looks[i & 1].anim : (i & 1), -1, 0, 0);
        obj_load_record(obj->sprites48[i], obj->sprites48[i]->anim21, !hide ? member->looks[i & 1].frame : 0, 0, 0);
        {
            struct OverlaySprite *s = obj->sprites48[i];
            u32 flip = member->looks[i & 1].flipH;

            s->flipH = flip;
        }
        obj->sprites48[i]->flipV = member->looks[i & 1].flipV;
        do
        {
            obj->sprites48[i]->x = (i & 1) ? 0x94 : 0xBC;
        } while (0);
        obj->sprites48[i]->y = 0x68;
        ((struct FlagBits *)&obj->sprites48[i]->flags12)->b4 = 1;
        {
            struct OverlaySprite *s = obj->sprites48[i];

            s->q3 = 3;
            s->q2 = 3;
            s->q1 = 3;
            s->q0 = 3;
        }
        obj->unk39[i] = member->looks[i & 1].unk7C;
    }
    sprite_update_cd0(obj->sprites48[obj->notFirst * 2]);
    sprite_update_cd0(obj->sprites48[obj->notFirst * 2 + 1]);
    for (j = 0; j < 4; j++)
    {
        obj->sprites58[j] = create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
        obj_load_record(obj->sprites58[j], j + 3, -1, 0, 0);
        sprite_update_cd0(obj->sprites58[j]);
        obj->sprites58[j]->x = ((const u16 *)gOverlayOamTemplate)[j * 2];
        obj->sprites58[j]->y = ((const u16 *)gOverlayOamTemplate)[j * 2 + 1];
        obj->sprites58[j]->flags12 |= 0x10;
    }
    obj->heap28 = heap_alloc((u32)thunk_set_r0_91_jump - (u32)iwram_overlay, 0, gTagBbwf, 1);
    driver_tables_init(obj->heap28, gDriverParams);
    obj->heap2C = heap_alloc2(0x14, 0, gTagBbwi, 1);
    obj->heap20 = heap_alloc(0x201F, 1, gTagBbww, 1);
    obj->tiles24 = (void *)(((u32)obj->heap20 + 0x1F) & 0xFFFFFFE0);
    voice_setup_params(obj->heap2C, obj->tiles24, 0x10, 0x20, zero, zero, 1, 2, 5, zero);
    if (obj->hasSave)
    {
        voice_set_data_ptr(obj->heap2C, 0, 0x2B, (void *)(((const struct LangText *)(gText + 0x110DE4))->text[gSys[0x8C0]] + 2));
        do
        {
            struct VoiceTrack *voice = obj->heap2C;
            u8 *d = voice->data;

            if (d[0] == 0xFF && d[1] == 0x0B && d[2] == 1)
                voice->data = d + 3;
        } while ((track_run(obj->heap2C) << 16) != 0);
    }
    voiceId = 0x45;
    choice = gStyleRecordPtrs[style];
    lang = &gSysLang;
next:
    voice_set_data_ptr(obj->heap2C, 0, voiceId, choice->text[*lang] + 2);
    do
    {
        void *voice = obj->heap2C;
        u8 *d = ((struct VoiceTrack *)voice)->data;
        u8 c = d[0];

        tr = voice;
        if (c == 0xFF && d[1] == 0x0B && d[2] == 1)
            tr->data = d + 3;
        more = track_run(tr);
    } while (more != 0);
    do
    {
        if (choice->flagsA & 2)
            goto done;
    } while (0);
    choice++;
    voiceId += 0x1A;
    goto next;
done:
    cpu_fast_set(obj->tiles24, (void *)0x06000000, 0x800);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->tiles24, 0x1800);
    voice_setup_params(obj->heap2C, obj->tiles24, 0x20, 0x20, 0, 0, 1, 2, 0xB, 3);
    if (obj->hasSave)
    {
        u8 *save = obj->save40;
        u8 *bro = save + (((u32)save[0] << 28) >> 31) * 12;

        text = (void *)area_table_lookup_081240AC(*(u16 *)(bro + 4));
        voice_set_data_ptr(obj->heap2C, 0, 0, text);
        do
        {
            void *voice = obj->heap2C;
            u8 *d = ((struct VoiceTrack *)voice)->data;
            u8 c = d[0];

            tr = voice;
            if (c == 0xFF)
            {
                if (d[1] == 0)
                    tr->data = d + 2;
                else if (d[1] == 0x0B && d[2] == 1)
                    tr->data = d + 3;
            }
        } while ((u16)track_run(tr) != 0);
    }
    for (k = 0; k < obj->selMax38;)
    {
        text = (void *)area_table_lookup_081240AC(gStyleRecordPtrs[obj->style35][k].area);
        voice_set_data_ptr(obj->heap2C, 0, (u8)(++k << 4), text);
        do
        {
            void *voice = obj->heap2C;
            u8 *d = ((struct VoiceTrack *)voice)->data;
            u8 c = d[0];

            tr = voice;
            if (c == 0xFF)
            {
                if (d[1] == 0)
                    tr->data = d + 2;
                else if (d[1] == 0x0B && d[2] == 1)
                    tr->data = d + 3;
            }
        } while ((u16)track_run(tr) != 0);
    }
    cpu_fast_set(obj->tiles24, (void *)0x06002000, 0x600);
    map = obj->heap20;
    tile = 0xE000;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, map, 0x400);
    row = 0;
    do
    {
        s32 nextRow = row + 1;
        s32 col;

        for (col = 0; col < 16; col++)
            *map++ = tile++;
        map += 16;
        row = nextRow;
    } while (row < 16);
    cpu_fast_set(obj->heap20, (void *)0x0600C000, 0x100);
    map = obj->heap20;
    tile = 0xE100;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, map, 0x180);
    for (row = 0; row < 6; row++)
        for (x = 0; x < 32; x++)
            *map++ = tile++;
    cpu_fast_set((u8 *)obj->heap20 + obj->sel36 * 0x80, (void *)0x0600C400, 0x20);
    gUnk_03000C78 = (u32)sub_0800063C;
    cpu_fast_set((gSys[0x888] & 6) == 0 ? gOverlayPalB : gOverlayPalA, gUnk_02000400, 8);
    ((struct SysBlock *)gSys)->unk0 = 0xFFFF;
    gUnk_02000080 = 0;
    ((struct SysBlock *)gSys)->unk2 |= 1;
    {
        register vu16 *q asm("r1") = &gUnk_02000050;

        *q = 0xFF;
        q += 2;
        *q = 0x10;
        q -= 0x24;
        *q = 0x1802;
        q++;
        *q = 0x1906;
        q += 6;
        *q = gUnk_02000018 = 0;
        q += 2;
        *q = gUnk_0200001C = 0;
    }
    set_slot_target(1, 0x1E, -1);
    *(u16 *)0x02000000 = 0x1C40;
    return obj;
}
