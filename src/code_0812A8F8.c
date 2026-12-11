#include "global.h"
#include "ram_routines.h"

#define KEYS_ALL 0x3FF /* all 10 GBA buttons */

/* Key input settings at gUnk_03000388 (also used as a byte array by other files). */
struct KeyBlock
{
    u8 filler0[8];
    u8 repeatDelay8;
    u8 repeatRate9;
    u8 filler10[0x3C - 0x0A];
    u16 enableMask3C;
};

struct SubObj
{
    u8 filler0[0x14];
    void *owner14;
    const void *cb18;
};

/* A sprite of the menu screen (the cursor and the hand). */
struct MenuSprite
{
    u16 x;
    u16 y;
    u8 filler4[0x12 - 0x4];
    u8 unk12; /* bits 1-2: priority, bit 3: animation done */
};

struct MenuSpriteBits12
{
    u8 b0 : 1;
    u8 prio : 2;
    u8 rest : 5;
} __attribute__((packed));

/* A shop menu screen: flagsBD set lists the stage's items (flagsBE picks the stage, bit 0 for
 * the gear and badge lists), clear lists the bros' items (menu_list_build). */
struct MenuObj
{
    u8 state0;
    u8 filler1[0x14 - 0x1];
    void *parent14;
    const void *cb18;
    struct SubObj *sub1C;
    struct SubObj *sub20;
    void *owner24;
    void *anim28;
    struct MenuSprite *cursor2C;
    struct MenuSprite *hand30;
    u32 entry34;
    void *block38;
    struct KeyBlock *keys3C;
    u8 *unk40;    /* entries of the list: ids, bit 7 marks a new one */
    u8 *unk44;    /* gRowTableC rows */
    u8 *unk48;    /* gRowTable rows */
    u16 *unk4C;   /* their menu_item_values */
    u16 *unk50;
    void *unk54;
    u16 *unk58;   /* the menu_item_values of unk40 */
    u8 filler5C[0x68 - 0x5C];
    s32 path68;   /* poll_spline_path outputs */
    s32 path6C;
    u8 filler70[0x7C - 0x70];
    u16 vram7C[9]; /* VRAM offsets of the loaded tile blocks */
    u16 keyMask8E;
    u8 repeatDelay90;
    u8 repeatRate91;
    u8 filler92[0x94 - 0x92];
    s32 size94;
    const void *data98;
    u8 *buf9C;
    s32 sizeA0;
    u16 vramA4;   /* next free VRAM offset */
    u16 dispcntA6;
    u16 countA8;  /* entries */
    u16 fillerAA;
    u16 countAC;  /* gRowTableC rows */
    u16 countAE;  /* gRowTable rows */
    u16 valueB0;  /* menu_item_value of the entry under the cursor */
    u16 priceB2;
    u16 indexB4;
    u16 kindB6;
    u8 flagB8;    /* menu_redraw_step */
    u8 stepB9;
    u8 unkBA;
    u8 modeBB;    /* 1: hand moving, 2: hand animating */
    u8 broBC;     /* 0xFF: none */
    u8 flagsBD;
    u8 flagsBE;
    u8 newBF;
    u8 unkC0;
    u8 unkC1;
    u8 amountC2;
    u8 fillerC3;
    u8 cursorC4;  /* bits 0-6: entry under the cursor */
    u8 unkC5;
    u8 unkC6;
};

static inline struct MenuSpriteBits12 *menu_sprite_bits12(struct MenuSprite *p)
{
    return (struct MenuSpriteBits12 *)&p->unk12;
}

/* gMenuStageTables: per stage, the list of its entries (an entry < 0 marks a stage). */
struct MenuStageTables
{
    const s16 *list[4];
};

/* An entry of gItemTable. */
struct MenuItemEntry
{
    u8 filler0[3];
    u8 index3;
    u8 filler4[0xA - 0x4];
    u16 amountA;
    u8 fillerC[0x10 - 0xC];
};

/* An entry of gRowTable and gRowTableC. */
struct MenuRowEntry
{
    u8 filler0[4];
    u16 amount4;
    u8 filler6[0xE - 0x6];
    u8 indexE;
    u8 fillerF[0x11 - 0xF];
    u8 kind11;
    u8 filler12[0x14 - 0x12];
};

/* Bits 0-9 of the halfword at gSys + 0x78: the enabled keys. */
struct SysKeyMask
{
    u16 keys : 10;
    u16 rest : 6;
};

struct StatusCtx
{
    u8 filler0[0x14];
    struct StatusView *view14;
};

struct ObjLists
{
    u8 filler0[0x3C];
    void *head3C;
};

struct SysView
{
    u8 filler0[0x880];
    void *oam880;
    u8 filler884[0x888 - 0x884];
    u8 flags888;
};

/* A sprite of the status screen's sliding window (window_state_update). */
struct WinSprite
{
    u16 x;
    u16 y;
    u8 filler4[0x12 - 0x4];
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
    u8 filler13[0x2C - 0x13];
    s16 unk2C;
};

struct StatusView
{
    u8 state0;
    u8 filler1[0x24 - 0x1];
    void *owner24;
    u8 filler28[0x3C - 0x28];
    struct WinSprite *spr3C;
    struct WinSprite *spr40;
    struct WinSprite *spr44;
    u8 filler48[0x5C - 0x48];
    void *owner5C;
    u8 filler60[0x67 - 0x60];
    u8 unk67;
    u8 unk68;
    u8 filler69[0x6C - 0x69];
    void *heap6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 filler75[0x7C - 0x75];
    u8 unk7C;
    u8 filler7D[0x80 - 0x7D];
    u16 unk80;
    u16 unk82;
    u8 unk84;
    u8 unk85;
    u8 unk86;
    u8 unk87;
    u8 filler88[0xA4 - 0x88];
    u16 unkA4;
    u8 fillerA6[0xAD - 0xA6];
    u8 unkAD;
    u8 flagsAE;
    u8 flagsAF;
    u8 flagsB0;
    u8 unkB1;
    u8 unkB2;
    u8 unkB3;
    u8 unkB4;
    u8 unkB5;
    u8 unkB6;
    u8 unkB7;
    u8 stateB8; /* window_state_update's step, 1-8 */
    u8 fillerB9;
    u16 unkBA;
    u16 unkBC;
    vu16 unkBE;        /* a WIN0H value to apply on the next redraw */
    u8 fillerC0[0xC8 - 0xC0];
    u16 *map;          /* 0xC8: the window's tile map, copied to 0x0600D000 */
    u8 voice[0x14];    /* 0xCC */
    u8 voice2[0x14];   /* 0xE0 */
    u8 voice3[0x14];   /* 0xF4 */
    u8 voice4[8];      /* 0x108 */
    u8 *voice4Text;    /* 0x110 */
    u8 filler114[0x120 - 0x114];
    u8 *bufA;          /* 0x120: 0xF20-byte tile block */
    u8 *bufB;          /* 0x124: 0x8A0-byte tile block */
};

extern u16 gUnk_02000040; /* WIN0H shadow */

/* One save slot in the EEPROM image (see code_081233BC.c). */
struct SaveSlot
{
    u8 index;
    u8 sum;
    u8 tag[2];
    u8 data[0x9C - 0x4];
    u8 unk9C;
    u8 filler9D[0xA4 - 0x9D];
    u8 unkA4;
    u8 fillerA5[0xA8 - 0xA5];
    u16 unkA8;
    u8 fillerAA[0x6F0 - 0xAA];
    u32 playTime;
    u8 tail[4];
};

/* gUnk_03000D40: save/session state bits (see code_081233BC.c). */
struct SaveCtl
{
    u8 lo2 : 2;
    u8 slot : 2;
    u8 rest : 4;
};

/* The EEPROM save image. */
struct SaveFile
{
    u8 magic[6];
    u8 valid;
    u8 unk7;
    u8 filler8[8];
    struct SaveSlot slots[3];
};

/* A save slot's two area records (see code_08128B60.c): byte 4 bit 3 picks the current one. */
struct SaveSlotAreas
{
    u8 index;
    u8 sum;
    u8 tag[2];
    u8 flags0 : 3;
    u8 area : 1;
    u8 flags4 : 4;
    u8 filler5[3];
    struct
    {
        u16 entry;
        u8 filler2[12 - 2];
    } areas[2];
    u8 filler20[0x6F8 - 0x20];
};

/* The EEPROM save image, seen through its slots' area records. */
struct SaveFileAreas
{
    u8 magic[6];
    u8 valid;
    u8 unk7;
    u8 filler8[8];
    struct SaveSlotAreas slots[3];
};

extern u32 gUnk_03000D40;

/* The area entry the selected save slot was written in (as in code_08128B60.c). */
static inline u16 save_area_entry(u8 *image)
{
    struct SaveFileAreas *file = (struct SaveFileAreas *)image;
    register u32 bits asm("r2") = gUnk_03000D40 << 28;

    return file->slots[bits >> 30].areas[file->slots[bits >> 30].area].entry;
}

extern void *gLangTracksB[];

void voice_setup_params(void *voice, void *src, u32 art, u32 zero, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f);
void voice_set_data_ptr(void *voice, u32 a, u8 b, void *ptr);
u32 track_run(void *track);
void draw_text(void *buf, u32 width, u32 x, u32 y, void *text, u32 palette);
void *free_list_alloc(void *heap, u32 size);
void free_list_move(void *head, void *block);
u32 vram_tile_index(u32 addr);
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 first, u8 flag);
u32 area_table_lookup_081240AC(u16 entry);

/* A text track goes on while its byte isn't 0 or follows an 0xFF escape. */
#define TRACK_MORE(text, i) (((u8 *)(text))[i] != 0 || ((u8 *)(text))[(i) - 1] == 0xFF)
/* A line ends at a 0 that follows an 0xFF escape. */
#define TRACK_LINE_END(text, i) (((u8 *)(text))[i] == 0 && ((u8 *)(text))[(i) - 1] == 0xFF)

static inline s32 track_more(const u8 *p)
{
    return p[0] != 0 || p[-1] == 0xFF;
}

/* Adds one to *lines when the track's byte at p ends a line. */
static inline void track_add_line(const u8 *p, s32 *lines)
{
    if (p[0] == 0 && p[-1] == 0xFF)
        (*lines)++;
}

/* The VRAM offset of the view's tile blocks (owner24 -> +0x28 -> +4 -> +0x194). */
#define VIEW_VRAM_BASE(view) (*(u32 *)(*(u8 **)(*(u8 **)((u8 *)(view)->owner24 + 0x28) + 4) + 0x194))

extern const u8 gSaveMenuChildClass[];
extern const u8 gScreenCallbacks[];
extern const u8 gSubCallbacks[];
extern const u8 gScreenTagTask[];
extern const u8 gScreenTagMenu[];
extern const u8 gScreenTagAnim[];
extern u8 gUnk_03000388[];
extern u8 gSys[];
extern u8 *gParty;
extern u32 gUnk_03000D40;
void task_insert(void *node, u8 kind, ...);
u32 sub_obj_running(void *menu);
void sub_08115F54(void *child, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6, u32 a7);
void *draw_two_values(void *ctx, u8 a, u8 b, u8 mask);
void *text_sprites_b(void *oam, u32 a, u32 b, u32 c);
void *draw_member_status(void *oam, u32 a, u32 b);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
struct SubObj *menu_obj_init(void *block, u32 a, const void *tag, u32 c);
void *clear_anim_record(void *block);
u32 dma_cancel_request(u32 dst);
void run_pending_obj_callbacks(void);
void owner_destroy(void *owner, u32 mode);
void heap_free_a(void *p);
void heap_free_b(void *p);
void menu_obj_free(void *sub, u32 mode);
void task_remove(void *node, u32 kind);
void update_obj_list(void);
void obj_list_pass_0a8c(void);
void status_view_redraw(struct StatusView *view);
void *member_panel_draw(struct StatusView *view, void *oam);
extern u8 gUnk_0203FFB8[];
extern void *gUnk_03000D48;
extern void *gUnk_03000D4C;

/* Draws the member panel: when view->unkB1 is set, the selected save slot's play time as hours
 * (capped at 99, then 59 minutes) and minutes, its status, and its name line; otherwise the values
 * stored in the view. Returns the OAM pointer after the sprites it wrote. */
void *member_panel_draw(struct StatusView *view, void *oam)
{
    u8 hoursCl;
    u8 minutes;

    if (view->unkB1 != 0)
    {
        u32 t;

        t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(
            ((struct SaveFile *)view->owner5C)->slots[((struct SaveCtl *)&gUnk_03000D40)->slot].playTime, 216000);
        if (t > 0x63)
        {
            minutes = 0x3B;
            hoursCl = 0x63;
        }
        else
        {
            hoursCl = t;
            t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(
                ((struct SaveFile *)view->owner5C)->slots[((struct SaveCtl *)&gUnk_03000D40)->slot].playTime, 0xE10);
            minutes = MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(t, 0x3C);
        }
        oam = text_sprites_b(oam, hoursCl, minutes,
                             ((struct SaveFile *)view->owner5C)->slots[((struct SaveCtl *)&gUnk_03000D40)->slot].unkA8);
        oam = draw_member_status(oam, ((struct SaveFile *)view->owner5C)->slots[((struct SaveCtl *)&gUnk_03000D40)->slot].unk9C,
                                 ((struct SaveFile *)view->owner5C)->slots[((struct SaveCtl *)&gUnk_03000D40)->slot].unkA4);
    }
    else
    {
        oam = text_sprites_b(oam, view->unk86, view->unk87, view->unk80);
        oam = draw_member_status(oam, view->unk74, view->unk7C);
    }
    return oam;
}



extern u16 gStatusBE;
void status_view_redraw(struct StatusView *view)
{
    u32 mode = view->unk67;

    if (mode == 1)
    {
        void *area = 0;
        void **tbl = gLangTracksB[gSys[0x8C0]];

        if (view->unk68 != 2)
        {
            if (view->unkBC == 0)
                ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufA, 0xF20);
            if (view->unkBA == 0xFFFF)
            {
                u32 i;
                u8 *p;

                voice_setup_params(view->voice, view->bufA, 0xB, 0, 0, 0, 0, 2, 9, 4);
                voice_set_data_ptr(view->voice, 0, 0xB, tbl[7]);
                for (i = 0; p = (u8 *)tbl[7] + i, p[0] != 0 || p[-1] == 0xFF; i++)
                    track_run(view->voice);
            }
            else if (view->flagsAE & 0x80)
            {
                if (view->unkB3 == 2 && view->unkA4 == 0)
                {
                    u32 i;
                    u8 *p;

                    voice_setup_params(view->voice, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                    voice_set_data_ptr(view->voice, 0, 0xB, tbl[6]);
                    for (i = 0; p = (u8 *)tbl[6] + i, p[0] != 0 || p[-1] == 0xFF; i++)
                        track_run(view->voice);
                }
                else
                {
                    s32 count = 0;
                    u32 i;

                    if (view->unkBC == 0)
                    {
                        voice_setup_params(view->voice, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                        voice_set_data_ptr(view->voice, 0, 0xB, tbl[5]);
                    }
                    i = view->unkBC;
                    for (;;)
                    {
                        if (!TRACK_MORE(tbl[5], i))
                        {
                            view->unkBC = 0;
                            break;
                        }
                        if (TRACK_LINE_END(tbl[5], i) && ++count == 3)
                            break;
                        track_run(view->voice);
                        i++;
                        view->unkBC++;
                    }
                }
            }
            else if (view->unkAD & 0x80)
            {
                u32 i;

                voice_setup_params(view->voice, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                voice_set_data_ptr(view->voice, 0, 0xB, *(void **)((u32)tbl + ((u8)((view->unkAD & 0x7F) + 3) << 2)));
                for (i = 0; TRACK_MORE(*(void **)((u32)tbl + ((u8)((view->unkAD & 0x7F) + 3) << 2)), i); i++)
                    track_run(view->voice);
                draw_text(view->bufA, 0xB, 0, 0x32, tbl[8], 5);
                draw_text(view->bufA, 0xB, 0, 0x3F, tbl[9], 5);
            }
            else
            {
                s32 lines = 0;

                voice_setup_params(view->voice, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                voice_set_data_ptr(view->voice, 0, 0xB, tbl[0]);
                {
                    u32 i;

                    for (i = 0; ; i++)
                    {
                        u8 *p;

                        if (!TRACK_MORE(tbl[0], i))
                            break;
                        if (TRACK_LINE_END(tbl[0], i))
                            lines++;
                        track_run(view->voice);
                    }
                }
                voice_setup_params(view->voice2, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                voice_set_data_ptr(view->voice2, 0, lines * 13 + 0x18, tbl[1]);
                {
                    u32 j;

                    for (j = 0; ; j++)
                    {
                        u8 *p;

                        if (!TRACK_MORE(tbl[1], j))
                            break;
                        if (TRACK_LINE_END(tbl[1], j))
                            lines++;
                        track_run(view->voice2);
                    }
                }
                voice_setup_params(view->voice3, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                voice_set_data_ptr(view->voice3, 0, lines * 13 + 0x25, tbl[2]);
                {
                    u32 k;

                    for (k = 0; ; k++)
                    {
                        u8 *p;

                        if (!TRACK_MORE(tbl[2], k))
                            break;
                        if (TRACK_LINE_END(tbl[2], k))
                            lines++;
                        track_run(view->voice3);
                    }
                }
            }
            if (view->unkBC == 0)
                MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(view->bufA, view->bufA - VIEW_VRAM_BASE(view), 0xF20);
        }

        if (view->unk68 != 1)
        {
            if (view->unkBE != 0)
            {
                gUnk_02000040 = view->unkBE;
                view->unkBE = 0;
                view->unkB2 = 1;
            }
            ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufB, 0x8A0);
            if (view->unkBA == 0xFFFF || view->unk82 == 0xFFFF)
                area = tbl[10];
            else if (view->stateB8 == 1 || view->unkB7 != 0)
            {
                area = (void *)area_table_lookup_081240AC(save_area_entry(view->owner5C));
                view->unkB2 = 1;
            }
            else if (!(view->flagsB0 & 1))
                area = (void *)area_table_lookup_081240AC(view->unk82);
            if (area != 0)
            {
                voice_setup_params(view->voice4, view->bufB, 0x17, 0, 0, 0, 0, 2, 0xB, 4);
                voice_set_data_ptr(view->voice4, 0, 8, area);
                do
                {
                    u8 *cp = view->voice4Text;
                    if (cp[0] == 0xFF && cp[1] == 0)
                        view->voice4Text = cp + 2;
                } while ((s16)track_run(view->voice4) != 0);
            }
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(view->bufB, view->bufB - VIEW_VRAM_BASE(view), 0x8A0);
            view->unk68 = 0;
        }
    }
    else if (mode == 2)
    {
        ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufA, 0xF20);
        free_list_move(view->heap6C, view->bufA - VIEW_VRAM_BASE(view));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufB, 0x8A0);
        free_list_move(view->heap6C, view->bufB - VIEW_VRAM_BASE(view));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, view->map, 0x800);
    }
    else if (mode == 3)
    {
        view->bufA = (u8 *)free_list_alloc(view->heap6C, 0xF20) + VIEW_VRAM_BASE(view);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufA, 0xF20);
        fill_tile_rect(view->map, 0x20, 0x20, 0xB, 0xB, vram_tile_index((u32)(view->bufA - VIEW_VRAM_BASE(view))) | 0xE000, 1);
        view->bufB = (u8 *)free_list_alloc(view->heap6C, 0x8A0) + VIEW_VRAM_BASE(view);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufB, 0x8A0);
        fill_tile_rect(view->map, 0x20, 0x78, 0x17, 3, vram_tile_index((u32)(view->bufB - VIEW_VRAM_BASE(view))) | 0xE000, 1);
    }

    if (view->unkBC == 0)
    {
        if (view->unk68 == 0)
            view->unk67 = 0;
        else
            view->unk68 = 2;
    }
    MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(view->map, (void *)0x0600D000, 0x800);
}

void window_state_update(struct StatusView *view)
{
  s32 pos;
  switch (view->stateB8)
  {
    case 1:
      if (((s16) view->spr3C->y) > 0x88)
    {
      view->spr3C->y -= 4;
      if (((s16) view->spr3C->y) > 0x88)
      {
        break;
      }
    }
      if (view->flagsB0 != 0)
    {
      view->stateB8 = 2;
      view->spr3C->y = 0x88;
      view->spr3C->bit4 = 0;
    }
    else
    {
      view->unkB7 = 1;
      view->stateB8 = 3;
      view->spr3C->y = 0xC0;
      view->spr3C->bit4 = 1;
      view->spr44->x = view->spr3C->x;
      view->spr44->y = 0x88;
      view->spr44->bit4 = 0;
    }
      break;

    case 2:
      if (((s16) view->spr3C->x) < (view->unkB5 + 0x28))
    {
      view->spr3C->x += 1;
      if (((s16) view->spr3C->x) < (view->unkB5 + 0x20))
      {
        gUnk_02000040 = (view->spr3C->x << 8) | (view->unkB5 + 0x20);
      }
      else
      {
        gUnk_02000040 = ((view->unkB5 + 0x20) << 8) | (view->unkB5 + 0x20);
      }
      break;
    }
      view->unkB7 = 1;
      view->spr3C->x = view->unkB5 + 0x28;
      if (view->unkA4 != 0)
    {
      view->stateB8 = 3;
      view->spr3C->y = 0xC0;
      view->spr3C->bit4 = 1;
      view->spr44->x = view->spr3C->x;
      view->spr44->y = 0x88;
      view->spr44->bit4 = 0;
    }
    else
    {
      view->spr3C->y = 0xC0;
      view->spr3C->bit4 = 1;
      view->spr44->x = view->spr3C->x;
      view->spr44->y = 0x88;
      view->spr44->bit4 = 1;
      view->stateB8 = 4;
    }
      break;

    case 3:
      if (view->unkA4 == 0)
    {
      view->stateB8 = 4;
      view->spr44->bit4 = 1;
    }
      break;

    case 4:
      if (((s16) view->spr44->y) < 0xC0)
    {
      view->spr44->y += 4;
    }
    else
    {
      view->stateB8 = 4;
      view->spr44->y = 0xC0;
    }
      break;

    case 5:
      if (((s16) view->spr40->y) > 0x88)
    {
      view->spr40->y -= 4;
      if (((s16) view->spr40->y) > 0x88)
      {
        break;
      }
    }
      view->stateB8 = 6;
      view->spr40->y = 0x88;
      view->spr40->bit4 = 0;
      break;

    case 6:
      pos = view->spr40->unk2C;
      if (pos < 0)
        pos = 0;
      if (view->flagsB0 & 2)
    {
      if ((view->unkB6 + 0x20) < ((s16) view->spr40->x))
      {
        view->spr40->x--;
        gUnk_02000040 = (view->spr40->x << 8) | (view->unkB4 + 0x20);
      }
      else
        if (((s16) view->spr40->x) <= (view->unkB6 + 0x20))
      {
        view->stateB8 = 7;
        view->spr40->x = view->unkB6 + 0x20;
        view->spr40->bit4 = 1;
      }
    }
    else
      if (view->flagsB0 & 4)
    {
      if (((s16) view->spr40->x) > 0x20)
      {
        view->spr40->x--;
        gUnk_02000040 = (view->spr40->x << 8) | (view->unkB4 + 0x20);
      }
      else
      {
        view->stateB8 = 7;
        view->spr40->x = 0x20;
        view->spr40->bit4 = 1;
      }
    }
      break;

    case 7:
      if (((s16) view->spr40->y) < 0xC0)
    {
      view->spr40->y += 4;
      if (((s16) view->spr40->y) < 0xC0)
      {
        break;
      }
    }
      view->spr3C->x = view->spr40->x;
      view->spr40->y = 0xC0;
      if (view->flagsB0 & 2)
    {
      if (view->unkB4 < view->unkB5)
      {
        REG_WIN0H = ((view->unkB6 + 0x20) << 8) | (view->unkB5 + 0x20);
        gUnk_02000040 = ((view->unkB6 + 0x20) << 8) | (view->unkB5 + 0x20);
      }
      else
      {
        REG_WIN0H = ((view->unkB6 + 0x20) << 8) | (view->unkB4 + 0x20);
        gUnk_02000040 = ((view->unkB6 + 0x20) << 8) | (view->unkB4 + 0x20);
      }
    }
    else
      if (view->flagsB0 & 4)
    {
      if (view->unkB4 < view->unkB5)
      {
        REG_WIN0H = (0x20 << 8) | (view->unkB5 + 0x20);
        gUnk_02000040 = (0x20 << 8) | (view->unkB5 + 0x20);
      }
      else
      {
        REG_WIN0H = (0x20 << 8) | (view->unkB4 + 0x20);
        gUnk_02000040 = (0x20 << 8) | (view->unkB4 + 0x20);
      }
    }

    case 8:
      view->stateB8 = 1;
      view->unk67 = 1;
      view->unk68 = 1;
      view->unkBC = 0;
      break;

  }

}

/* Per-frame draw of the status screen once its view is past state 4: redraws the view when
 * unk67 asks for it and, unless gSys flags888 bit 4 holds drawing back, draws the two values
 * (the party's when unkB1 is set, else the view's own; skipped when flagsB0 bit 0 is set),
 * the object list (through the IWRAM routines at gUnk_03000D48 and gUnk_03000D4C) and the
 * member panel into OAM, then stores the new OAM write position in gSys. */
void status_screen_update(struct StatusCtx *ctx)
{
    struct StatusView *view = ctx->view14;
    void *oam = ((struct SysView *)gSys)->oam880;

    if (view->state0 > 4)
    {
        if (view->unk67 != 0)
            status_view_redraw(view);
        if (!(((struct SysView *)gSys)->flags888 & 0x10))
        {
            if (!(view->flagsB0 & 1))
            {
                u8 first;
                u8 second;
                void *next;

                if (view->unkB1 != 0)
                {
                    first = gParty[0x30];
                    second = gParty[0x6C];
                    next = draw_two_values(oam, first, second, 2 & view->flagsAF);
                }
                else
                {
                    first = view->unk84;
                    second = view->unk85;
                    next = draw_two_values(oam, first, second, 1 & view->flagsAF);
                }
                oam = next;
            }
            update_obj_list();
            obj_list_pass_0a8c();
            ((void (*)(void *, void *))gUnk_03000D48)(((struct ObjLists *)gUnk_0203FFB8)->head3C,
                (u8 *)((struct ObjLists *)gUnk_0203FFB8)->head3C + 0xA14);
            oam = ((void *(*)(void *, void *))gUnk_03000D4C)(((struct ObjLists *)gUnk_0203FFB8)->head3C, oam);
            oam = member_panel_draw(view, oam);
            ((struct SysView *)gSys)->oam880 = oam;
        }
    }
}

/* The save menu (code_08128B60.c) as the three helpers below see it. */
struct SaveScreen
{
    u8 filler0[0x20];
    struct SubObj *sub20;
    u8 filler24[0x69 - 0x24];
    u8 flag69;
    u8 filler6A[0xA2 - 0x6A];
    u16 dispcntCopyA2;
};

/* Returns 1 while the save menu's palette fade on its fader (sub20) is still running. Once the fade has
 * finished, clears flag69 and returns 0. */
u32 sub_0812B634(struct SaveScreen *obj)
{
    u8 running = sub_obj_running(obj->sub20);

    if (running == 0)
    {
        obj->flag69 = running;
        return 0;
    }
    return 1;
}

/* Starts the save menu's palette fade out to `colour` on its fader (sub20), over 8 frames
   (sub_08115F54, mode 4 = PALETTE_FADE_OUT), and sets flag69. */
void sub_0812B658(struct SaveScreen *obj, u16 colour)
{
    sub_08115F54(obj->sub20, 4 /* PALETTE_FADE_OUT */, colour, 8, 0xFFFF, 0xFFFF, 0, 0);
    obj->flag69 = 1;
}

/* Resets the save menu's shared word in gSys to -1, starts its palette fade 0 on the fader (sub20),
 * restores DISPCNT from the saved copy and sets flag69. */
void sub_0812B68C(struct SaveScreen *obj)
{
    u8 *sys;

    sys = gSys;
    *(u32 *)(sys + 0x884) = -1;
    sub_08115F54(obj->sub20, 0, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
    *(u16 *)0x02000000 = obj->dispcntCopyA2;
    obj->flag69 = 1;
}

// Draws the status view's pair of values: the party's values (gParty + 0x30 and + 0x6C) when
// view->unkB1 is set, else the view's own unk84 and unk85. The matching bit of flagsAF (bit 1 for
// the party, bit 0 for the view) is passed on as the mask. Returns the OAM pointer after the
// sprites it wrote.
void *draw_two_values_dispatch(struct StatusView *view, void *oam)
{
    u8 first;
    u8 second;

    if (view->unkB1 != 0)
    {
        first = gParty[0x30];
        second = gParty[0x6C];
        oam = draw_two_values(oam, first, second, 2 & view->flagsAF);
    }
    else
    {
        first = view->unk84;
        second = view->unk85;
        oam = draw_two_values(oam, first, second, 1 & view->flagsAF);
    }
    return oam;
}

/* Inserts a menu object into the task list with priority kind, then sets its child class (cb18) to gSaveMenuChildClass. */
void *sub_0812B730(void *obj, u8 kind)
{
    task_insert(obj, kind);
    ((struct MenuObj *)obj)->cb18 = gSaveMenuChildClass;
    return obj;
}

/* Constructor of a menu screen task: inserts it, blanks the display, saves the key input settings
 * (enabled keys, repeat delay and rate) and switches to all keys with repeat 10/8, stores the two
 * flag bytes, and creates its sub-task, menu object and animation record (both children point
 * back at the screen). menu_screen_destroy is its destructor. */
struct MenuObj *menu_screen_init(struct MenuObj *obj, u8 prio, const void *tag, u32 flagsBD, u32 flagsBE)
{
    struct SubObj *subTask;
    struct SubObj *menuBlock;
    struct KeyBlock *keys;
    u16 enabledKeys;

    task_insert(obj, prio, tag);
    obj->cb18 = gScreenCallbacks;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    keys = (struct KeyBlock *)gUnk_03000388;
    obj->keys3C = keys;
    enabledKeys = keys->enableMask3C;
    obj->keyMask8E = ((u32)enabledKeys << 22) >> 22;
    keys->enableMask3C = enabledKeys | KEYS_ALL;
    obj->repeatDelay90 = obj->keys3C->repeatDelay8;
    obj->repeatRate91 = obj->keys3C->repeatRate9;
    obj->keys3C->repeatDelay8 = 10;
    obj->keys3C->repeatRate9 = 8;
    obj->flagsBD = flagsBD;
    obj->flagsBE = flagsBE;
    subTask = heap_alloc2(0x1C, 0, gScreenTagTask, 1);
    task_insert(subTask, 8, gScreenTagTask);
    subTask->cb18 = gSubCallbacks;
    obj->sub1C = subTask;
    menuBlock = heap_alloc2(0x5C, 0, gScreenTagMenu, 1);
    obj->sub20 = menu_obj_init(menuBlock, 8, gScreenTagMenu, 8);
    obj->anim28 = clear_anim_record(heap_alloc2(0x10, 0, gScreenTagAnim, 1));
    obj->sub1C->owner14 = obj;
    obj->sub20->owner14 = obj;
    return obj;
}

/* Tears down a screen made by menu_screen_init: clears the display, window and blend shadow
   registers (EWRAM 0x02000000 mirrors the I/O registers), cancels the DMA to 0x0600D000, runs the
   pending object callbacks, destroys the owner and frees the screen's buffers (which ones depends
   on flagsBD and flagsBE bit 0), its anim record, menu object and sub-task, then removes the
   screen task itself with `mode`. */
void menu_screen_destroy(struct MenuObj *obj, u32 mode)
{
    void *last;

    obj->cb18 = gScreenCallbacks;
    *(u16 *)0x02000000 = 0; /* DISPCNT */
    *(u16 *)0x02000048 = 0; /* WININ */
    *(u16 *)0x0200004A = 0; /* WINOUT */
    *(u16 *)0x02000050 = 0; /* BLDCNT */
    dma_cancel_request(0x0600D000);
    run_pending_obj_callbacks();
    if (obj->owner24 != 0)
    {
        owner_destroy(obj->owner24, 3);
    }
    if (obj->block38 != 0)
    {
        heap_free_a(obj->block38);
    }
    if (obj->flagsBD == 0)
    {
        if (obj->unk58 != 0)
        {
            heap_free_a(obj->unk58);
        }
        if (obj->unk54 != 0)
        {
            heap_free_a(obj->unk54);
        }
        last = obj->unk40;
        if (last != 0)
        {
            heap_free_a(last);
        }
    }
    else if (obj->flagsBE & 1)
    {
        if (obj->unk50 != 0)
        {
            heap_free_a(obj->unk50);
        }
        if (obj->unk4C != 0)
        {
            heap_free_a(obj->unk4C);
        }
        if (obj->unk48 != 0)
        {
            heap_free_a(obj->unk48);
        }
        last = obj->unk44;
        if (last != 0)
        {
            heap_free_a(last);
        }
    }
    else
    {
        if (obj->unk58 != 0)
        {
            heap_free_a(obj->unk58);
        }
        last = obj->unk40;
        if (last != 0)
        {
            heap_free_a(last);
        }
    }
    heap_free_b(obj->anim28);
    obj->anim28 = 0;
    if (obj->sub20 != 0)
    {
        menu_obj_free(obj->sub20, 3);
    }
    obj->sub20 = 0;
    if (obj->sub1C != 0)
    {
        task_remove(obj->sub1C, 3);
    }
    obj->sub1C = 0;
    task_remove(obj, mode);
}

extern u8 *gUnk_03000FC0;
extern void (*gUnk_03000C78)(void);
extern u8 gUnk_03000C80;
extern void (*gUnk_03000C84)(const void *src, void *dst);
extern const u8 gMenuListBlockATag[];
extern const u8 gMenuListBlockBTag[];
extern const u8 gMenuListBlockCTag[];
extern const u8 gMenuListAFlagsTag[];
extern const u8 gMenuListAValuesTag[];
extern const u8 gMenuListBFlagsTag[];
extern const u8 gMenuListCFlagsTag[];
extern const u8 gMenuListBValuesTag[];
extern const u8 gMenuListCValuesTag[];
extern const u8 gMenuTilesTag[];
extern const u8 gTagRawBlock[];
extern const u8 gMenuOwnerTag[];
extern const struct MenuStageTables gMenuStageTables;
extern const u8 gMenuRowIds[];
extern const u8 gMenuListCounts[];
extern const struct MenuItemEntry gItemTable[];
extern const struct MenuRowEntry gRowTable[];
extern const struct MenuRowEntry gRowTableC[];
void sub_0800063C(void);
u8 test_flag(u8 *table, u8 *tableB, u16 id);
void set_flag(u8 *table, u8 *tableB, u16 id, u8 value);
void *heap_alloc(u32 size, u32 pool, const u8 *tag, u8 clear);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void heap_free(void *p);
void menu_list_build(struct MenuObj *obj);
void menu_cursor_update(struct MenuObj *obj);
u16 menu_item_value(void *menu, u16 amount, u8 index, u8 kind, u8 flag);
void dma_copy_or_queue(void *src, void *dst, u32 size, u32 mode, u32 flag);
void *rom_table_entry(u32 index, s32 *len);
s32 read_varlen_plus1(const void *src);
s32 unpack_to_block(const void *src, void *dst, u32 mode);
void cpu_set(const void *src, void *dst, u32 mode);
void init_obj_09a8(u16 a, u8 b, u8 c, u8 d);
void menu_sprites_init(struct MenuObj *obj);
void *owner_create(void *owner, u32 prio, const u8 *tag);
u32 owner_init_entry(void *owner, u8 layer, u8 pal, u32 vramAddr, u32 textSize, u32 gfx, u16 bgArg, u32 curWord20, u8 curMid4, u8 keep_slots);
void menu_redraw_step(struct MenuObj *obj);
void mem_copy_fast(void *dst, const void *src, u32 n);
void sub_081302FC(struct MenuObj *obj);
u8 sub_081302BC(struct MenuObj *obj);
void sub_081302D4(struct MenuObj *obj);
u8 menu_list_input(struct MenuObj *obj);
u8 menu_amount_input(struct MenuObj *obj);
u8 menu_entry_cursor_step_0812D0FC(struct MenuObj *obj);
u8 poll_spline_path(void *path, s32 *x, s32 *y);
void obj_load_record(void *rec, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *obj);
void set_slot_value(u32 id, s32 value);
u8 char_menu_cell(u8 kind, u8 gear, u8 bro, u8 check);
void set_flags_2_3(void *p);

extern u16 gUnk_02000080;
extern u16 gUnk_02000008;
extern u16 gUnk_0200000A;
extern u16 gUnk_0200000C;
extern vu16 gUnk_02000012;
extern vu16 gUnk_02000014;
extern vu16 gUnk_02000018;
extern vu16 gUnk_0200001C;
extern vu16 gUnk_0200001E;
NONMATCH("asm/code_0812A8F8/menu_screen_state_step.s", void menu_screen_state_step(struct MenuObj *obj))
{
    switch (obj->state0)
    {
    case 0:
    {
        s32 stop;
        s32 last;
        s32 k;
        s32 j;
        struct MenuStageTables tables;
        u8 *sys;

        sys = gSys;
        *(u32 *)(sys + 0x884) = 0;
        obj->flagB8 = 0;
        obj->stepB9 = 0;
        if (obj->flagsBD == 0)
            obj->unkBA = 0;
        else
            obj->unkBA = 1;
        obj->unkC0 = 0;
        obj->unkC1 = 0;
        obj->countA8 = 0;
        obj->countAC = 0;
        obj->countAE = 0;
        obj->cursorC4 = 0;
        obj->unkC5 = 0;
        obj->priceB2 = 0;
        obj->amountC2 = 1;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x237 + obj->flagsBE))
        {
            obj->newBF = 1;
            set_flag(gUnk_03000FC0 + 0x38C, 0, 0x237 + obj->flagsBE, 0);
        }
        else
        {
            obj->newBF = 0;
        }
        obj->indexB4 = 0;
        obj->kindB6 = 3;
        obj->valueB0 = 0;
        if (obj->flagsBD == 0)
        {
            obj->unk40 = heap_alloc(0x100, 1, gMenuListBlockATag, 1);
            obj->unk54 = heap_alloc(0x200, 1, gMenuListBlockBTag, 1);
            obj->unk58 = heap_alloc(0x200, 1, gMenuListBlockCTag, 1);
            menu_list_build(obj);
            menu_cursor_update(obj);
        }
        else
        {
            stop = -1;
            last = stop;
            tables = gMenuStageTables;
            for (k = 5; k > 0; k--)
            {
                if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x227 + k))
                {
                    if (k == 5)
                        stop = -100;
                    else
                        stop = -(k + 1);
                    break;
                }
            }
            for (j = 0; tables.list[obj->flagsBE][j] != stop;)
            {
                if (tables.list[obj->flagsBE][j] > -1)
                {
                    obj->countA8++;
                    if (obj->flagsBE & 1)
                    {
                        if ((tables.list[obj->flagsBE][j] >> 7) == 1)
                            obj->countAC++;
                        else
                            obj->countAE++;
                    }
                }
                else
                {
                    last = tables.list[obj->flagsBE][j];
                }
                j++;
                if (tables.list[obj->flagsBE][j] < stop)
                    break;
            }
            if (obj->flagsBE & 1)
            {
                s32 nC = 0;
                s32 nB = 0;
                s32 mark = 0;

                obj->unk44 = heap_alloc(obj->countA8, 1, gMenuListBFlagsTag, 1);
                obj->unk48 = heap_alloc(obj->countA8, 1, gMenuListCFlagsTag, 1);
                obj->unk4C = heap_alloc(obj->countA8 * 2, 1, gMenuListBValuesTag, 1);
                obj->unk50 = heap_alloc(obj->countA8 * 2, 1, gMenuListCValuesTag, 1);
                for (j = 0; tables.list[obj->flagsBE][j] != stop; j++)
                {
                    if (tables.list[obj->flagsBE][j] > -1)
                    {
                        if ((tables.list[obj->flagsBE][j] >> 7) == 1)
                        {
                            obj->unk44[nC] = tables.list[obj->flagsBE][j] & 0x7F;
                            obj->unk4C[nC] = menu_item_value(obj, gRowTableC[obj->unk44[nC]].amount4, gRowTableC[obj->unk44[nC]].indexE, 3, 0);
                            if (mark)
                                obj->unk44[nC] |= 0x80;
                            nC++;
                        }
                        else
                        {
                            obj->unk48[nB] = tables.list[obj->flagsBE][j] & 0x7F;
                            obj->unk50[nB] = menu_item_value(obj, gRowTable[obj->unk48[nB]].amount4, gRowTable[obj->unk48[nB]].indexE, gRowTable[obj->unk48[nB]].kind11, 0);
                            if (mark)
                                obj->unk48[nB] |= 0x80;
                            nB++;
                        }
                    }
                    else
                    {
                        if (tables.list[obj->flagsBE][j] < stop)
                            break;
                        if (stop != -1 && tables.list[obj->flagsBE][j] == last && obj->newBF)
                            mark = 1;
                    }
                }
            }
            else
            {
                s32 n = 0;
                s32 mark = 0;

                obj->unk40 = heap_alloc(obj->countA8, 1, gMenuListAFlagsTag, 1);
                obj->unk58 = heap_alloc(obj->countA8 * 2, 1, gMenuListAValuesTag, 1);
                for (j = 0; tables.list[obj->flagsBE][j] != stop; j++)
                {
                    if (tables.list[obj->flagsBE][j] > -1)
                    {
                        obj->unk40[n] = tables.list[obj->flagsBE][j] & 0x7F;
                        obj->unk58[n] = menu_item_value(obj, gItemTable[obj->unk40[n]].amountA, gItemTable[obj->unk40[n]].index3, 3, 0);
                        if (mark)
                            obj->unk40[n] |= 0x80;
                        n++;
                    }
                    else
                    {
                        if (tables.list[obj->flagsBE][j] < stop)
                            break;
                        if (stop != -1 && tables.list[obj->flagsBE][j] == last && obj->newBF)
                            mark = 1;
                    }
                }
                obj->valueB0 = menu_item_value(obj, 0, gItemTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].index3, 3, 0);
            }
        }
        obj->unkC6 = 0;
        obj->block38 = heap_alloc(0x800, 1, gMenuTilesTag, 1);
        dma_copy_or_queue(obj->block38, (void *)0x0600D000, 0x800, 0x20, 1);
        obj->state0 = 1;
        break;
    }
    case 1:
    {
        u8 *sys;

        gUnk_03000C78 = 0;
        sys = gSys;
        *(u32 *)(sys + 0x884) = 0;
        obj->data98 = rom_table_entry(0, 0);
        obj->size94 = read_varlen_plus1(obj->data98);
        obj->buf9C = heap_alloc_raw(1, obj->size94, gTagRawBlock);
        gUnk_03000C84(obj->data98, obj->buf9C);
        obj->data98 = rom_table_entry(sys[0x8C0] + 1, 0);
        unpack_to_block(obj->data98, obj->buf9C + 0x1400, 0);
        obj->state0 = 2;
        break;
    }
    case 2:
        cpu_set(obj->buf9C, (void *)0x06010400, (obj->size94 / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->buf9C);
        obj->state0 = 3;
        break;
    case 3:
        init_obj_09a8(obj->size94 + 0x400, 0, 0, 0);
        obj->state0 = 4;
        break;
    case 4:
        menu_sprites_init(obj);
        obj->state0 = 5;
        break;
    case 5:
        obj->owner24 = owner_create(heap_alloc2(0x2C, 0, gMenuOwnerTag, 0), 7, gMenuOwnerTag);
        ((struct SubObj *)obj->owner24)->owner14 = obj;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)0x06008000, 0x4000);
        obj->entry34 = owner_init_entry(obj->owner24, 0, 0xF, 0x06008000, 0x4B00, (u32)obj->block38, 0, 0x7000, 0xF, 1);
        obj->flagB8 = 3;
        menu_redraw_step(obj);
        obj->state0 = 6;
        break;
    case 6:
        obj->vramA4 = 0;
        obj->data98 = rom_table_entry(0x31, 0);
        obj->sizeA0 = read_varlen_plus1(obj->data98);
        obj->buf9C = heap_alloc_raw(1, obj->sizeA0, gTagRawBlock);
        gUnk_03000C84(obj->data98, obj->buf9C);
        obj->state0 = 7;
        break;
    case 7:
        cpu_set(obj->buf9C, (void *)(obj->vramA4 + 0x06000000), (obj->sizeA0 / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->buf9C);
        obj->vramA4 += obj->sizeA0;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramA4, 0x800) != 0)
            obj->vramA4 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramA4, 0x800) * 0x800 + 0x800;
        obj->state0 = 8;
        break;
    case 8:
    {
        s32 i;

        {
            u8 ids[9];

            mem_copy_fast(ids, gMenuRowIds + 1, 9);
            for (i = 0; i < 9; i++)
            {
                obj->data98 = rom_table_entry(ids[i], 0);
                obj->vram7C[i] = obj->vramA4;
                ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->vramA4 + 0x06000000), 0x800);
                obj->sizeA0 = unpack_to_block(obj->data98, (void *)(obj->vramA4 + 0x06000000), 0);
                obj->vramA4 += obj->sizeA0;
                if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramA4, 0x800) != 0)
                    obj->vramA4 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramA4, 0x800) * 0x800 + 0x800;
            }
            obj->state0 = 9;
        }
        break;
    }
    case 9:
    {
        s32 len;
        vu16 *bg;

        {
            u8 *sys = gSys;

            if ((sys[0x888] & 6) == 0)
                obj->data98 = rom_table_entry(0x32, &len);
            else
                obj->data98 = rom_table_entry(0x33, &len);
        }
        cpu_set(obj->data98, (void *)0x02000080, (len / 4 & 0x1FFFFF) | 0x04000000);
        {
            u8 *sys = gSys;
            s32 all = 0xFFFF;

            *(u16 *)(sys + 2) = all;
        }
        {
            register vu16 *ofs asm("r2") = &gUnk_02000012;

            *ofs = gUnk_02000014 = 0;
            ofs += 2;
            *ofs = gUnk_02000018 = 0;
            ofs += 2;
            *ofs = gUnk_0200001C = 0;
            gUnk_0200001E = gUnk_0200001E = 0;
        }
        bg = &gUnk_02000008;
        *bg = 0x1A08;
        bg += 3;
        *bg = ((obj->vram7C[0] >> 11) & 0x1F) << 8 | 2;
        if (obj->flagsBD == 0)
        {
            bg -= 1;
            *bg = ((obj->vram7C[8] >> 11) & 0x1F) << 8 | 2;
            obj->dispcntA6 = 0x1D40;
        }
        else if (obj->flagsBE & 1)
        {
            bg = &gUnk_0200000C;
            *bg = ((obj->vram7C[2] >> 11) & 0x1F) << 8 | 2;
            bg -= 1;
            *bg = ((obj->vram7C[6] >> 11) & 0x1F) << 8 | 2;
            obj->dispcntA6 = 0x1F40;
        }
        else
        {
            gUnk_0200000C = ((obj->vram7C[1] >> 11) & 0x1F) << 8 | 2;
            obj->dispcntA6 = 0x1D40;
        }
        REG_BUF_DISPCNT = obj->dispcntA6;
        obj->state0 = 10;
        break;
    }
    case 10:
        if (gUnk_03000C80 != 0)
            break;
        gUnk_03000C78 = sub_0800063C;
        obj->flagB8 = 1;
        obj->state0 = 11;
        break;
    case 11:
        sub_081302FC(obj);
        obj->state0 = 12;
        break;
    case 12:
        if (sub_081302BC(obj) != 0)
            break;
        if (obj->flagsBD == 0)
            obj->state0 = 13;
        else if (obj->flagsBE & 1)
            obj->state0 = 15;
        else
            obj->state0 = 14;
        break;
    case 13:
    {
        u8 result = menu_list_input(obj);

        if (result == 1)
            break;
        if (result == 2)
            obj->state0 = 0x10;
        break;
    }
    case 14:
    {
        u8 result = 0;

        if (obj->modeBB == 1)
        {
            if (poll_spline_path(obj->anim28, &obj->path68, &obj->path6C) == 0)
            {
                u8 *party;
                u8 item;
                u8 *owned;

                obj_load_record(obj->hand30, 6, -1, 0, 0);
                sprite_update_cd0(obj->hand30);
                menu_sprite_bits12(obj->hand30)->prio = 2;
                obj->flagB8 = 1;
                obj->modeBB = 2;
                party = gParty;
                item = obj->unk40[obj->cursorC4 & 0x7F] & 0x7F;
                party += 0x8A;
                owned = party + item;
                if (*owned == 0xFF)
                    *owned = obj->amountC2;
                else
                    *owned += obj->amountC2;
                *(u16 *)(gParty + 0x88) -= obj->priceB2 * obj->amountC2;
                obj->cursorC4 &= 0x7F;
                obj->amountC2 = 1;
                set_slot_value(0x67, -1);
            }
        }
        else if (obj->modeBB == 2)
        {
            if (obj->hand30->unk12 & 8)
            {
                obj->modeBB = 0;
                sprite_update_cd0(obj->cursor2C);
                obj->cursor2C->x = 0x24;
                obj->cursor2C->y = obj->unkC5 * 11 + 0x1C;
            }
        }
        else
        {
            result = menu_amount_input(obj);
        }
        if (result == 1)
            break;
        if (result == 2)
            obj->state0 = 0x10;
        break;
    }
    case 15:
    {
        u8 result = 0;

        if (obj->modeBB == 1)
        {
            if (poll_spline_path(obj->anim28, &obj->path68, &obj->path6C) == 0)
            {
                u8 counts[2];
                u8 *owned[2];
                u8 *slots[2];
                u8 *p;
                s32 k;

                mem_copy_fast(counts, gMenuListCounts, 2);
                owned[0] = gParty + 0xF2;
                owned[1] = gParty + 0xBA;
                slots[0] = gParty + 0x172;
                slots[1] = gParty + 0x13A;
                obj_load_record(obj->hand30, 6, -1, 0, 0);
                sprite_update_cd0(obj->hand30);
                if (obj->broBC != 0xFF)
                {
                    obj->hand30->x = 0x14;
                    obj->hand30->y = 0x4C;
                }
                else
                {
                    obj->hand30->x = 0xC0;
                    obj->hand30->y = 0x2C;
                }
                menu_sprite_bits12(obj->hand30)->prio = 2;
                obj->flagB8 = 1;
                obj->stepB9 = 1;
                obj->modeBB = 2;
                p = owned[obj->unkC0 & 0x7F] + (obj->unk40[obj->cursorC4 & 0x7F] & 0x7F);
                if (*p == 0xFF)
                {
                    *p = 1;
                    for (k = 0; k < counts[obj->unkC0 & 0x7F]; k++)
                    {
                        if (slots[obj->unkC0 & 0x7F][k] == 0xFF)
                        {
                            slots[obj->unkC0 & 0x7F][k] = obj->unk40[obj->cursorC4 & 0x7F] & 0x7F;
                            break;
                        }
                    }
                }
                else
                {
                    *p += 1;
                }
                *(u16 *)(gParty + 0x88) -= obj->unk58[obj->cursorC4 & 0x7F];
                if (obj->broBC != 0xFF)
                {
                    char_menu_cell(obj->unkC0 & 0x7F, obj->unk40[obj->cursorC4 & 0x7F] & 0x7F, obj->broBC, 0);
                    obj->unk40[obj->cursorC4 & 0x7F] &= 0x7F;
                }
                set_slot_value(0x67, -1);
            }
        }
        else if (obj->modeBB == 2)
        {
            if (obj->hand30->unk12 & 8)
            {
                obj->unkC6 = 0;
                obj->cursorC4 &= 0x7F;
                gUnk_0200000A = (obj->vram7C[obj->unkC1 + 4] >> 11) << 8 | 2;
                obj->modeBB = 0;
                sprite_update_cd0(obj->cursor2C);
                obj->cursor2C->x = 0x24;
                obj->cursor2C->y = obj->unkC5 * 11 + 0xC;
                obj->flagB8 = 1;
                obj->stepB9 = 1;
            }
        }
        else
        {
            result = menu_entry_cursor_step_0812D0FC(obj);
        }
        if (result == 1)
            break;
        if (result == 2)
            obj->state0 = 0x10;
        break;
    }
    case 0x10:
        sub_081302D4(obj);
        obj->state0 = 0x11;
        break;
    case 0x11:
    {
        u8 busy = sub_081302BC(obj);

        if (busy == 0)
        {
            u8 *sys;

            gUnk_02000080 = busy;
            sys = gSys;
            *(u16 *)(sys + 2) = 1;
            ((struct SysKeyMask *)(sys + 0x78))->keys = obj->keyMask8E;
            obj->keys3C->repeatDelay8 = obj->repeatDelay90;
            obj->keys3C->repeatRate9 = obj->repeatRate91;
            if (obj != 0)
                menu_screen_destroy(obj, 3);
            set_flags_2_3(obj->parent14);
        }
        break;
    }
    }
}
END_NONMATCH
