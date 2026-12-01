#include "global.h"
#include "ram_routines.h"

struct ViewFrame
{
    u8 mode;
    u8 filler1[0xB8 - 1];
    u8 flagB8;
};

struct ViewOwner
{
    u8 filler0[0x14];
    struct ViewFrame *view14;
};

struct ObjLists
{
    u8 filler0[0x3C];
    u32 root;
};

struct MenuSub
{
    u8 filler0[0x18];
    const void *cb18;
    u8 filler1C[0x20 - 0x1C];
    void *sub20;
};

/* m->view24->ref28->info->vramBase: the VRAM address the text buffers are mapped to */
struct MenuVramInfo
{
    u8 filler0[0x194];
    u32 vramBase;
};

struct MenuVramRef
{
    u8 filler0[4];
    struct MenuVramInfo *info;
};

struct MenuView24
{
    u8 filler0[0x28];
    struct MenuVramRef *ref28;
};

struct MenuList
{
    u8 filler0[0x14];
    u8 *state14;
    u8 filler18[0x24 - 0x18];
    struct MenuView24 *view24;
    u8 filler28[0x34 - 0x28];
    void *heap34;  /* free list the text buffers come from */
    u16 *map38;
    u8 filler3C[0x40 - 0x3C];
    u8 *items40;   /* ids of the entries: items, then gRowTable rows, then gRowTableC rows */
    u8 *rowsC44;   /* the gRowTableC part of items40 */
    u8 *rows48;    /* the gRowTable part of items40 */
    u8 filler4C[0x54 - 0x4C];
    u16 *ids54;    /* per entry: its id halfword from the table */
    u16 *values58; /* per entry: its menu_item_value */
    u8 *text5C;    /* text buffers (menu_redraw_step) */
    u8 *text60;
    u8 *text64;
    u8 filler68[0xA8 - 0x68];
    u16 countA8;   /* number of entries */
    u16 firstAA;   /* number of items (the first entries) */
    u16 countAC;   /* number of gRowTableC rows (the last entries) */
    u16 countAE;   /* number of gRowTable rows (after the items) */
    u16 valueB0;   /* menu_item_value of the entry under the cursor */
    u8 fillerB2[0xB4 - 0xB2];
    u16 indexB4;   /* index byte of the entry under the cursor */
    u16 kindB6;    /* kind of the entry under the cursor (3 for items and gRowTableC rows) */
    u8 flagB8;     /* menu_redraw_step: 1 redraw, 2 free the text buffers, 3 allocate them */
    u8 stepB9;
    u8 unkBA;
    u8 fillerBB[0xBD - 0xBB];
    u8 unkBD;
    u8 unkBE;
    u8 fillerBF;
    u8 unkC0;
    u8 unkC1;
    u8 fillerC2[0xC4 - 0xC2];
    u8 cursorC4;   /* bits 0-6: entry under the cursor */
    u8 unkC5;
    u8 unkC6;
};

/* A 16-byte gItemTable entry: per language, its texts (name, description) at +0xC. */
struct MenuItemEntry
{
    u8 filler0[0xC];
    u8 ***names;
};

/* A 20-byte gRowTable / gRowTableC entry: per language, its texts (name, description). */
struct MenuTableRow
{
    u8 ***names;
    u8 filler4[0xA - 0x4];
    u8 icon;      /* gTileInfoTbl index */
    u8 fillerB[0x11 - 0xB];
    u8 bros;      /* bit n: bro n */
    u8 filler12[0x14 - 0x12];
};

extern struct MenuItemEntry gItemTable[];
extern const struct MenuTableRow gRowTable[];
extern const struct MenuTableRow gRowTableC[];
extern const u8 gSubCallbacks[];
extern const u8 gScreenTagOpen[];
extern u8 gSys[];
extern struct ObjLists gUnk_0203FFB8;
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();
void update_obj_list(void);
void obj_list_pass_0a8c(void);
u32 draw_party_panel(struct ViewFrame *view, u32 oam);
void menu_redraw_step(struct ViewFrame *menu);
u32 sub_obj_running(void *menu);
void sub_08115F54(void *sub, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6, u32 a7);
void task_insert(void *node, u8 kind, u32 data);
void *heap_alloc2(u32 size, u32 flags, const void *tag, u32 zero);
void menu_screen_init(void *obj, u32 prio, const void *tag, u32 flags_bd, u32 flags_be, s32 neg);

/* The status screen task (status_obj_init). */
struct StatusObj
{
    u8 filler0[0x18];
    const u8 *classData;
    u16 flag0 : 1;
    u16 flag1 : 1;
    u16 flag2 : 1;
    u16 flag3 : 1;
    u16 flag4 : 1;
    u16 flag5 : 1;
    u16 field6 : 6;
    u16 rest12 : 4;
    u16 mapLayout;
    u8 filler20[0x22 - 0x20];
    u8 unk22;
    u8 unk23;
    u16 unk24;
    u8 filler26[0x2A - 0x26];
    u16 objBusy[0x38];
    s32 objX[0x38];
    s32 objY[0x38];
    u32 unk25C;
    u8 filler260[0x264 - 0x260];
    u16 unk264;
    u16 unk266;
    u16 packedSize;
    u8 *packed;
    u8 *bank0;
    u8 *bank1;
    u8 *bank2;
    u8 *bank3;
    u16 *langTiles;
    void *driver;
    u8 *gfx;
    u32 gfxAligned;
    void *small;
    u8 filler294[0x296 - 0x294];
    u16 unk296;
    u16 unk298;
    u16 unk29A;
    u16 unk29C;
    u8 filler29E[0x2A8 - 0x29E];
    u8 animRecord[0x2B8 - 0x2A8];
    void *menu;
    void *map;
    void *child;
    u8 filler2C4[0x304 - 0x2C4];
    u16 unk304;
    const void *curRec;
    u8 cleared[0xC0];
    struct StatusSprite *objs[0x38];
};

/* A sprite of the status screen (create_obj_de4). */
struct StatusSprite
{
    s16 x;
    s16 y;
    u8 filler4[0x0E - 0x04];
    u16 attrE;
    u8 filler10[0x1F - 0x10];
    u8 prio : 2;
    u8 rest : 6;
};

/* One of the status screen's 0x38 sprites: its graphics, record and priority. */
struct StatusObjRec
{
    u16 id;
    u16 withSize;
    u16 record;
    u8 prio;
    u8 filler7;
    u16 attrE;
    u16 fillerA;
};

struct StatusPos
{
    s16 x;
    s16 y;
};

void *heap_alloc(u32 size, u32 flags, const void *tag, u32 zero);

/* Stores the result of a call (an allocation) into a field, the field's address taken first. */
#define SET_FIELD(field, value) do { void **slot_ = (void **)&(field); *slot_ = (value); } while (0)

extern u8 *gParty;
extern u8 gSysLang;

/* One bro's record in the party data (gParty). */
struct PartyBro
{
    u8 filler0[0x31];
    u8 unk31;
    u8 unk32;
    u8 filler33[0x3C - 0x33];
};

/* A 20-byte gRowTable / gRowTableC entry: per language, its texts (name, description). */
struct MenuRowEntry
{
    u8 ***names;
    u8 filler4[0xA - 0x4];
    u8 unkA;      /* icon (gTileInfoTbl index) */
    u8 fillerB[0x11 - 0xB];
    u8 unk11;     /* bit n: bro n */
    u8 filler12[0x14 - 0x12];
};

/* An 8-byte gTileInfoTbl entry. */
struct MenuTileInfo
{
    u8 ***names;
    u8 flag4;
    u8 filler5[3];
};

/* The party data gParty points to (as menu_redraw_step reads it). */
struct PartyData
{
    struct PartyBro bros[2];
    u8 filler78[0x88 - 0x78];
    u16 unk88;
    u8 items8A[0xBA - 0x8A];  /* per gItemTable entry: count (99 max) */
    u8 rowsBA[0xF2 - 0xBA];   /* per gRowTableC entry */
    u8 rowsF2[0x38];          /* per gRowTable entry */
};

void *menu_obj_init(void *obj, u32 a, const void *tag, u32 c);
void *init_map_obj(void *obj, u32 a, const void *tag, u32 layout, s32 x, s32 y, void *menu);

extern u8 **gLangTblA[];
extern u8 **gLangTblB[];
extern u8 **gLangTblC[];
extern u8 **gLangTblD[];
extern const struct MenuTileInfo gTileInfoTbl[];
void mem_copy_fast(void *dst, const void *src, u32 n);
void draw_text(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void free_list_move(void *head, void *block);
u32 free_list_alloc(void *list, u32 size);
u32 vram_tile_index(u32 addr);
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 first, u8 flag);
NONMATCH("asm/code_0812EE7C/menu_redraw_step.s", void menu_redraw_step(struct ViewFrame *menu))
{
    struct MenuList *m = (struct MenuList *)menu;
    u8 *state = m->state14;
    u8 mode = m->flagB8;
    u8 **texts[4];

    if (mode == 1)
    {
        {
            {
                struct { u8 **a, **b, **c, **d; } tables;

                tables.a = gLangTblA[gSys[0x8C0]];
                tables.b = gLangTblB[gSys[0x8C0]];
                tables.c = gLangTblC[gSys[0x8C0]];
                tables.d = gLangTblD[gSys[0x8C0]];
                mem_copy_fast(texts, &tables, sizeof(texts));
            }
        }
        if (m->stepB9 != 1)
        {
            ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text5C, 0xA20);
            if (m->unkBD == 0)
            {
                if ((m->cursorC4 & 0x7F) < m->firstAA)
                    draw_text(m->text5C, 0x1B, 0, 6, gItemTable[m->items40[m->cursorC4 & 0x7F]].names[gSys[0x8C0]][1], 1);
                else if (m->firstAA <= (m->cursorC4 & 0x7F) && (m->cursorC4 & 0x7F) < m->firstAA + m->countAE
                         && m->countAE != 0)
                    draw_text(m->text5C, 0x1B, 0, 6, gRowTable[m->items40[m->cursorC4 & 0x7F]].names[gSys[0x8C0]][1], 1);
                else if (m->firstAA + m->countAE <= (m->cursorC4 & 0x7F) && (m->cursorC4 & 0x7F) < m->countA8
                         && m->countAC != 0)
                    draw_text(m->text5C, 0x1B, 0, 6, gRowTableC[m->items40[m->cursorC4 & 0x7F]].names[gSys[0x8C0]][1], 1);
            }
            else if (m->unkBE & 1)
            {
                if (m->unkC0 & 0x80)
                {
                    if (m->unkC0 & 0x7F)
                        draw_text(m->text5C, 0x1B, 0, 6,
                            gRowTableC[m->items40[m->cursorC4 & 0x7F] & 0x7F].names[gSys[0x8C0]][1], 1);
                    else
                        draw_text(m->text5C, 0x1B, 0, 6,
                            gRowTable[m->items40[m->cursorC4 & 0x7F] & 0x7F].names[gSys[0x8C0]][1], 1);
                }
            }
            else
            {
                draw_text(m->text5C, 0x1B, 0, 6,
                    gItemTable[m->items40[m->cursorC4 & 0x7F] & 0x7F].names[gSys[0x8C0]][1], 1);
            }
            dma_copy_or_queue(m->text5C, m->text5C - m->view24->ref28->info->vramBase, 0xA20, 0x20, 0);
        }
        if (m->stepB9 != 2)
        {
            s32 pos;
            s32 i;

            ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text60, 0x18C0);
            if (m->unkBD == 0)
            {
                pos = (m->cursorC4 & 0x7F) - m->unkC5;
                if (pos < 0)
                    pos = m->countA8 + (m->cursorC4 & 0x7F) - m->unkC5;
                for (i = 0; i < (m->countA8 < 6 ? m->countA8 : 6); i++)
                {
                    u8 *lang = &gSysLang;
                    u32 id = m->items40[pos] & 0x7F;
                    u8 pal = 1;

                    if (pos < m->firstAA)
                        draw_text(m->text60, 0x12, 0x18, i * 11 + 0x10, gItemTable[id].names[*lang][0], pal);
                    else if (m->firstAA <= pos && pos < m->firstAA + m->countAE && m->countAE != 0)
                        draw_text(m->text60, 0x12, 0x18, i * 11 + 0x10, gRowTable[id].names[*lang][0], pal);
                    else if (m->firstAA + m->countAE <= pos && pos < m->countA8 && m->countAC != 0)
                        draw_text(m->text60, 0x12, 0x18, i * 11 + 0x10, gRowTableC[id].names[*lang][0], pal);
                    if (++pos >= m->countA8)
                        pos = 0;
                }
            }
            else if (m->unkBE & 1)
            {
                if (m->unkC0 & 0x80)
                {
                    pos = (m->cursorC4 & 0x7F) - m->unkC5;
                    if (pos < 0)
                        pos = m->countA8 + (m->cursorC4 & 0x7F) - m->unkC5;
                    for (i = 0; i < (m->countA8 < 6 ? m->countA8 : 6); i++)
                    {
                        u32 id = m->items40[pos] & 0x7F;
                        u8 pal = 9;
                        u16 value;

                        if (m->unkC0 & 0x7F)
                        {
                            value = m->values58[pos];
                            if (((m->cursorC4 & 0x80) && pos != (m->cursorC4 & 0x7F))
                                || value > ((struct PartyData *)gParty)->unk88
                                || *(((struct PartyData *)gParty)->rowsBA + id) == 9)
                                pal = 0xB;
                            draw_text(m->text60, 0x12, 0x18, i * 11, gRowTableC[id].names[gSys[0x8C0]][0], pal);
                        }
                        else
                        {
                            value = m->values58[pos];
                            if (((m->cursorC4 & 0x80) && pos != (m->cursorC4 & 0x7F))
                                || value > ((struct PartyData *)gParty)->unk88
                                || *(((struct PartyData *)gParty)->rowsF2 + id) == 9)
                                pal = 0xB;
                            draw_text(m->text60, 0x12, 0x18, i * 11, gRowTable[id].names[gSys[0x8C0]][0], pal);
                        }
                        if (++pos >= m->countA8)
                            pos = 0;
                    }
                }
                else
                {
                    draw_text(m->text60, 0x12, 0x1C, 0x1F, texts[m->unkBE][15], 9);
                    draw_text(m->text60, 0x12, 0x1C, 0x37, texts[m->unkBE][16], 9);
                }
                if (m->unkC0 & 0x7F)
                {
                    u8 *row = gParty + m->unkC1 * 0x3C + 0x31;

                    if (*row != 0xFF)
                        draw_text(m->text60, 0x12, 0xD, 0x4D, gRowTableC[*row].names[gSys[0x8C0]][0], 5);
                }
                else
                {
                    draw_text(m->text60, 0x12, 0xD, 0x4D,
                        gRowTable[*(gParty + m->unkC1 * 0x3C + 0x32)].names[gSys[0x8C0]][0], 5);
                }
            }
            else
            {
                pos = (m->cursorC4 & 0x7F) - m->unkC5;
                if (pos < 0)
                    pos = m->countA8 + (m->cursorC4 & 0x7F) - m->unkC5;
                for (i = 0; i < (m->countA8 < 6 ? m->countA8 : 6); i++)
                {
                    u32 id = m->items40[pos] & 0x7F;
                    u8 pal = 9;
                    u16 value = m->values58[pos];

                    if (((m->cursorC4 & 0x80) && pos != (m->cursorC4 & 0x7F))
                        || value > ((struct PartyData *)gParty)->unk88
                        || *(((struct PartyData *)gParty)->items8A + id) == 0x63)
                        pal = 0xB;
                    draw_text(m->text60, 0x12, 0x18, i * 11 + 0x10, gItemTable[id].names[gSys[0x8C0]][0], pal);
                    if (++pos >= m->countA8)
                        pos = 0;
                }
            }
            dma_copy_or_queue(m->text60, m->text60 - m->view24->ref28->info->vramBase, 0x18C0, 0x20, 0);
        }
        if (m->stepB9 != 1)
        {
            ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text64, 0xD00);
            switch (m->unkBA)
            {
            case 1:
                draw_text(m->text64, 0x1A, 8, 2, texts[m->unkBE][8], 5);
                break;
            case 0:
                if (m->unkBD == 0)
                {
                    if (m->cursorC4 & 0x80)
                        draw_text(m->text64, 0x1A, 8, 2, texts[m->unkBE][3], 5);
                }
                else if (m->unkBE & 1)
                {
                    if (m->unkC6 & 0x80)
                    {
                        u32 n = 0;

                        draw_text(m->text64, 0x1A, 8, 2, texts[m->unkBE][(m->unkC0 * 2 + 4) & 0x7F], 5);
                        if (m->unkC0 & 0x7F)
                        {
                            if ((state[0x208] & 0x50) == 0)
                            {
                                if ((state[0x208] & 4) == 0)
                                {
                                    n = 1;
                                    draw_text(m->text64, 0x1A, 3, 0x12, texts[m->unkBE][13], 5);
                                }
                                else
                                {
                                    n = 1;
                                    draw_text(m->text64, 0x1A, 3, 0x12, texts[m->unkBE][14], 5);
                                }
                            }
                            else
                            {
                                draw_text(m->text64, 0x1A, 3, 0x12, texts[m->unkBE][13], 5);
                                n = 2;
                                draw_text(m->text64, 0x1A, 0x41, 0x12, texts[m->unkBE][14], 5);
                            }
                        }
                        else
                        {
                            if ((gRowTable[m->items40[m->cursorC4 & 0x7F] & 0x7F].bros & 1)
                                && (state[0x208] & 0x54) != 4)
                            {
                                n = 1;
                                draw_text(m->text64, 0x1A, 3, 0x12, texts[m->unkBE][13], 5);
                            }
                            if ((gRowTable[m->items40[m->cursorC4 & 0x7F] & 0x7F].bros & 2)
                                && (state[0x208] & 0x54) != 0)
                                draw_text(m->text64, 0x1A, n++ * 0x3E + 3, 0x12, texts[m->unkBE][14], 5);
                        }
                        draw_text(m->text64, 0x1A, n * 0x3E + 3, 0x12, texts[m->unkBE][(m->unkC0 * 2 + 5) & 0x7F], 5);
                    }
                    else if (m->cursorC4 & 0x80)
                    {
                        draw_text(m->text64, 0x1A, 8, 2, texts[m->unkBE][0], 5);
                        draw_text(m->text64, 0x1A, 3, 0x12, texts[m->unkBE][11], 5);
                        draw_text(m->text64, 0x1A, 0x42, 0x12, texts[m->unkBE][12], 5);
                    }
                    else
                    {
                        u8 ids[2];

                        {
                            {
                                u8 tmp[2];

                                tmp[0] = *(gParty + m->unkC1 * 0x3C + 0x32);
                                tmp[1] = *(gParty + m->unkC1 * 0x3C + 0x31);
                                mem_copy_fast(ids, tmp, sizeof(ids));
                            }
                        }
                        {
                            u8 icons[2];
                            u32 icon;

                            {
                                {
                                    u8 tmp[2];

                                    tmp[0] = gRowTable[*(gParty + m->unkC1 * 0x3C + 0x32)].icon;
                                    tmp[1] = gRowTableC[*(gParty + m->unkC1 * 0x3C + 0x31)].icon;
                                    mem_copy_fast(icons, tmp, sizeof(icons));
                                }
                            }
                            if (m->unkC0 & 0x80)
                            {
                                icon = 0xFF;
                                if ((m->unkC0 & 0x7F) == 0)
                                {
                                    const struct MenuTableRow *row = &gRowTable[m->items40[m->cursorC4 & 0x7F] & 0x7F];

                                    if ((row->bros >> m->unkC1) & 1)
                                        icon = row->icon;
                                }
                                else if ((m->unkC0 & 0x7F) == 1)
                                {
                                    icon = gRowTableC[m->items40[m->cursorC4 & 0x7F] & 0x7F].icon;
                                }
                                if (icon < 100)
                                {
                                    const struct MenuTileInfo *tile = &gTileInfoTbl[icon];
                                    u32 x = 0x6B;

                                    if (tile->flag4 != 0)
                                        x = 0x80;
                                    if (icon != icons[m->unkC0 & 0x7F])
                                        draw_text(m->text64, 0x1A, x, 0x12, tile->names[gSys[0x8C0]][0], 5);
                                }
                            }
                            if (ids[m->unkC0 & 0x7F] != 0xFF && icons[m->unkC0 & 0x7F] < 100)
                            {
                                const struct MenuTileInfo *tile = &gTileInfoTbl[icons[m->unkC0 & 0x7F]];
                                u32 x = 3;

                                if (tile->flag4 != 0)
                                    x = 0x18;
                                draw_text(m->text64, 0x1A, x, 0x12, tile->names[gSys[0x8C0]][0], 5);
                            }
                        }
                    }
                }
                else if (m->cursorC4 & 0x80)
                {
                    draw_text(m->text64, 0x1A, 8, 2, texts[m->unkBE][2], 5);
                }
                break;
            }
            dma_copy_or_queue(m->text64, m->text64 - m->view24->ref28->info->vramBase, 0xD00, 0x20, 0);
        }
    }
    else if (mode == 2)
    {
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text5C, 0xA20);
        free_list_move(m->heap34, m->text5C - m->view24->ref28->info->vramBase);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text60, 0x18C0);
        free_list_move(m->heap34, m->text60 - m->view24->ref28->info->vramBase);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text64, 0xD00);
        free_list_move(m->heap34, m->text64 - m->view24->ref28->info->vramBase);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->map38, 0x800);
    }
    else if (mode == 3)
    {
        m->text5C = (u8 *)(free_list_alloc(m->heap34, 0xA20) + m->view24->ref28->info->vramBase);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text5C, 0xA20);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text5C - m->view24->ref28->info->vramBase, 0xA20);
        fill_tile_rect(m->map38, 0x10, 0x88, 0x1B, 3,
            vram_tile_index((u32)(m->text5C - m->view24->ref28->info->vramBase)) | 0xE000, 1);
        m->text60 = (u8 *)(free_list_alloc(m->heap34, 0x18C0) + m->view24->ref28->info->vramBase);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text60, 0x18C0);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text60 - m->view24->ref28->info->vramBase, 0x18C0);
        fill_tile_rect(m->map38, 0x10, 8, 0x12, 0xB,
            vram_tile_index((u32)(m->text60 - m->view24->ref28->info->vramBase)) | 0xE000, 1);
        m->text64 = (u8 *)(free_list_alloc(m->heap34, 0xD00) + m->view24->ref28->info->vramBase);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text64, 0xD00);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text64 - m->view24->ref28->info->vramBase, 0xD00);
        fill_tile_rect(m->map38, 0x10, 0x68, 0x1A, 4,
            vram_tile_index((u32)(m->text64 - m->view24->ref28->info->vramBase)) | 0xE000, 1);
    }
    if (m->stepB9 == 0 || m->stepB9 == 2)
    {
        m->flagB8 = 0;
        m->stepB9 = 0;
    }
    else
    {
        m->stepB9++;
    }
}
END_NONMATCH

extern u8 *gParty;
/* a hero's record in gParty (Mario's first, then Luigi's) */
struct PartyHero
{
    u8 filler0[0x28];
    u16 level;
    u8 filler2A[0x3C - 0x2A];
};
extern u8 gMenuItemBaseTable[];
extern u8 gMenuValueStart[];
extern s32 gMenuValueLimit[][5];
extern s32 gMenuValueRate[][5];
/* Value of menu entry `index` at the party level of `kind` (3: the average of Mario and Luigi,
   otherwise the hero kind >> 1). Below the entry's base level it is the start value; above it,
   the value grows through five tiers of gMenuValueLimit/gMenuValueRate in 8.8 fixed point. With
   `amount` it returns that much less the percentage, or with bonusMode the bonus; without it,
   the percentage (or doubled, for bonusMode). */
u16 menu_item_value(void *menu, u16 amount, u8 index, u8 kind, u8 bonusMode)
{
    u16 level;
    u32 value;
    u32 levels;
    s32 tier;
    s32 prevLimit;
    struct PartyHero *hero;

    if (kind == 3)
    {
        level = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(
            ((struct PartyHero *)gParty)[0].level + ((struct PartyHero *)gParty)[1].level, 2);
    }
    else
    {
        hero = (struct PartyHero *)gParty;
        hero += kind >> 1;
        level = hero->level;
    }
    if (level <= gMenuItemBaseTable[index])
    {
        if (bonusMode)
        {
            if (amount)
            {
                u32 bonus = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(amount, 4);

                bonus += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(gMenuValueStart[index] * bonus * 2, 100);
                return bonus;
            }
            return gMenuValueStart[index] << 1;
        }
        if (amount)
            return amount - MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(gMenuValueStart[index] * amount, 100);
        return gMenuValueStart[index];
    }
    level -= gMenuItemBaseTable[index];
    value = gMenuValueStart[index] << 8;
    for (tier = 0; tier < 5; tier++)
    {
        if (tier != 0)
            prevLimit = gMenuValueLimit[index][tier - 1];
        else
            prevLimit = gMenuValueStart[index] << 8;
        levels = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(gMenuValueLimit[index][tier] - prevLimit, gMenuValueRate[index][tier]);
        if (MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(gMenuValueLimit[index][tier], gMenuValueRate[index][tier]) != 0)
            levels++;
        if (levels >= level)
        {
            value += gMenuValueRate[index][tier] * level;
            if (value > 0x3200)
                value = 0x3200;
            break;
        }
        value += gMenuValueRate[index][tier] * levels;
        level -= levels;
        if (value > 0x3200)
        {
            value = 0x3200;
            break;
        }
    }
    value &= ~0xFF;
    if (bonusMode)
    {
        if (amount)
        {
            u32 bonus = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(amount, 4);

            bonus += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(value * bonus * 2, 0x6400);
            return bonus;
        }
        return (value >> 8) << 1;
    }
    if (amount)
        return amount - MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(value * amount, 0x6400);
    return value >> 8;
}

// Looks up the entry under the cursor (an item, a gRowTable row or a gRowTableC row, in that order
// in the list), stores its kind and index byte, and caches its menu_item_value for display.
void menu_cursor_update(struct MenuList *menu)
{
    if ((menu->cursorC4 & 0x7F) < menu->firstAA)
    {
        const u8 *items;

        menu->kindB6 = 3;
        items = (const u8 *)gItemTable;
        menu->indexB4 = items[menu->items40[menu->cursorC4 & 0x7F] * 16 + 3];
    }
    else if (menu->firstAA <= (menu->cursorC4 & 0x7F) && (menu->cursorC4 & 0x7F) < menu->firstAA + menu->countAE
             && menu->countAE != 0)
    {
        const u8 *rows;

        rows = (const u8 *)gRowTable;
        menu->kindB6 = rows[menu->items40[menu->cursorC4 & 0x7F] * 20 + 0x11];
        menu->indexB4 = rows[menu->items40[menu->cursorC4 & 0x7F] * 20 + 0xE];
    }
    else if (menu->firstAA + menu->countAE <= (menu->cursorC4 & 0x7F) && (menu->cursorC4 & 0x7F) < menu->countA8
             && menu->countAC != 0)
    {
        const u8 *rows;

        menu->kindB6 = 3;
        rows = (const u8 *)gRowTableC;
        menu->indexB4 = rows[menu->items40[menu->cursorC4 & 0x7F] * 20 + 0xE];
    }
    menu->valueB0 = menu_item_value(menu, 0, (u8)menu->indexB4, (u8)menu->kindB6, 1);
}

void cpu_set(const void *src, void *dst, u32 ctl);
u32 build_menu_list(u8 *list, u32 b, u32 c);
u32 char_menu_list(u32 who, u8 *list, u32 c);
/* Builds the menu's entry lists: the items (gItemTable), then the gRowTable and gRowTableC rows
   the menu shows. Each entry gets its id and its menu_item_value. */
void menu_list_build(struct MenuList *menu)
{
    s32 fillWord;
    s32 entry;

    fillWord = -1;
    cpu_set(&fillWord, menu->items40, 0x05000040);
    fillWord = -1;
    cpu_set(&fillWord, menu->ids54, 0x05000080);
    fillWord = -1;
    cpu_set(&fillWord, menu->values58, 0x05000080);
    menu->firstAA = (u8)build_menu_list(menu->items40, 3, 0);
    menu->rows48 = menu->items40 + menu->firstAA;
    menu->countAE = (u8)char_menu_list(0, menu->rows48, 1);
    menu->rowsC44 = menu->rows48 + menu->countAE;
    menu->countAC = (u8)char_menu_list(1, menu->rowsC44, 1);
    menu->countA8 = menu->countAC + (menu->firstAA + menu->countAE);
    for (entry = 0; entry < menu->countA8; entry++)
    {
        if (entry < menu->firstAA)
        {
            const u8 *itemBase = (const u8 *)gItemTable;

            menu->ids54[entry] = *(u16 *)(itemBase + menu->items40[entry] * 16 + 0xA);
            menu->values58[entry] = menu_item_value(menu, *(u16 *)(itemBase + menu->items40[entry] * 16 + 0xA),
                                                    itemBase[menu->items40[entry] * 16 + 3], 3, 1);
        }
        else if (menu->firstAA <= entry && entry < menu->firstAA + menu->countAE && menu->countAE != 0)
        {
            const u8 *rowBase = (const u8 *)gRowTable;

            menu->ids54[entry] = *(u16 *)(rowBase + menu->items40[entry] * 20 + 4);
            menu->values58[entry] = menu_item_value(menu, *(u16 *)(rowBase + menu->items40[entry] * 20 + 4),
                                                    rowBase[menu->items40[entry] * 20 + 0xE], rowBase[menu->items40[entry] * 20 + 0x11], 1);
        }
        else if (menu->firstAA + menu->countAE <= entry && entry < menu->countA8 && menu->countAC != 0)
        {
            const u8 *rowCBase = (const u8 *)gRowTableC;

            menu->ids54[entry] = *(u16 *)(rowCBase + menu->items40[entry] * 20 + 4);
            menu->values58[entry] = menu_item_value(menu, *(u16 *)(rowCBase + menu->items40[entry] * 20 + 4),
                                                    rowCBase[menu->items40[entry] * 20 + 0xE], 3, 1);
        }
    }
}

/* Draws one frame of the view's sprites: when the view mode is above 3, redraws the menu if flagB8 is set,
   updates the object lists, and adds the party panel to the OAM cursor kept in gSys at 0x880. */
void obj_view_frame(struct ViewOwner *ctx)
{
    struct ViewFrame *view = ctx->view14;
    u32 oamOffset = 0x880;
    u32 *oamSlot = (u32 *)(gSys + oamOffset);
    u32 oam = *oamSlot;

    if (view->mode > 3)
    {
        if (view->flagB8 != 0)
        {
            menu_redraw_step(view);
        }
        update_obj_list();
        obj_list_pass_0a8c();
        gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
        oam = gUnk_03000D4C(gUnk_0203FFB8.root, oam);
        oam = draw_party_panel(view, oam);
        *oamSlot = oam;
    }
}

/* 1 while the menu's sub-object (its fader, see sub_obj_running) is still running, 0 once it has finished. */
u32 sub_081302BC(struct MenuSub *menu)
{
    s32 running;

    running = sub_obj_running(menu->sub20) << 24;
    if (running == 0)
    {
        return 0;
    }
    return 1;
}

/* Starts a palette fade-out on the menu's fader (sub_08115F54 in mode 4, PALETTE_FADE_OUT),
 * over 8 frames, to colour 0. */
void sub_081302D4(struct MenuSub *obj)
{
    sub_08115F54(obj->sub20, 4 /* PALETTE_FADE_OUT */, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
}

/* Clears the pending value at gSys + 0x884 to -1, then calls sub_08115F54 on the menu's sub-object with
 * the default window (0, 0, 8, full range). */
void sub_081302FC(struct MenuSub *menu)
{
    u32 off = 0x884;

    *(s32 *)(gSys + off) = -1;
    sub_08115F54(menu->sub20, 0, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
}

/* Inserts a menu sub-view into the task list at priority prio, then gives it the sub-view callback class (gSubCallbacks). Returns sub. */
void *init_menu_sub_view(void *sub, u8 prio, u32 data)
{
    task_insert(sub, prio, data);
    ((struct MenuSub *)sub)->cb18 = gSubCallbacks;
    return sub;
}

/* Opens the "open" menu screen: allocates its 0xC8-byte block from the heap and initialises it as a
   screen with priority 8 and the given flag bytes (BD, BE), with the -2 setting that menu_screen_init takes last. */
void menu_screen_open(u32 flags_bd, u32 flags_be)
{
    void *block;

    block = heap_alloc2(0xC8, 0, gScreenTagOpen, 0);
    menu_screen_init(block, 8, gScreenTagOpen, flags_bd, flags_be, -2);
}

extern const u8 gClassStatusObj[];

/* The start of gSys: the shadow of the display control register at +2. */
struct SysDisplay
{
    u16 unk0;
    u16 dispcnt;
};

void clear_anim_record(void *rec);
void slot_reset(u32 a);
void frame_update(void);
extern u8 *gUnk_03001008;
extern const u8 gTagIwramPtr[];
void *heap_alloc(u32 size, u32 flags, const void *tag, u32 zero);
extern u8 iwram_overlay[];
extern const u8 gTagDriver082135c4[];
void driver_tables_init(void *buf, const void *params);
extern const u8 gDriverParams[];
extern const u8 gTagSmall[];
extern const u8 gTagGfx288[];
extern const u8 gTagTilemap[];
void heap_free_a(void *p);
void init_obj_09a8(u16 a, u8 b, u8 c, u8 d);
extern u32 gUnk_03000C78;
extern u8 *gLangPackedPtrs[];
extern u8 gSysLang;
u32 read_varlen_plus1(const void *p);
extern const u8 gTagUnpack[];
extern void (*gUnk_03000C84)(const void *src, void *dst);
extern const u8 gTagBanks[];
extern const u8 gRomGfxBank0[];
extern const u8 gRomGfxBank1[];
extern const u8 gRomGfxBank2[];
extern u8 *gLangTilePtrs[];
extern u16 gLangTileBytes[];
extern u16 gLangEntryIds[];
void *lookup_or_alloc_13b4(u32 bank, u32 index, s32 tiles, u8 reuse);
extern u16 gStatusLookupGroups[];
u32 find_or_alloc_obj_slots(u32 bank, u32 index, u32 shared, u32 noCopy, u32 flag, void *outMask, s32 slot);
extern u16 gRomObjSlotIds[];
extern const struct StatusObjRec gRomObjRecords[];
void *create_obj_de4(u32 bank, u32 index, s32 withSize, s32 tiles, s32 frames, s32 size, s32 index2);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
extern const struct StatusPos gStatusObjPos[];
void sub_0800063C(void);
extern const u8 gTagChild[];
extern const u8 gClassStatusChild[];
extern const u8 gTagMenu[];
extern const u8 gTagMap[];
void set_flag_2_2(void *obj);
void *menu_obj_init(void *obj, u32 a, const void *tag, u32 c);
void *init_map_obj(void *obj, u32 a, const void *tag, u32 layout, s32 x, s32 y, void *menu);
extern const u8 gRomPaletteStatus[];
extern u16 gUnk_02000260[];
extern u16 gUnk_0300100C;
extern const u8 gRomObjCurRec[];
extern u16 gUnk_02000008;
extern const s16 gRomObjPairs[];
struct StatusObj *status_obj_init(struct StatusObj *obj, u8 kind, u32 data)
{
    u8 *sys;
    u16 *tilemap;
    u16 *p;
    u16 tile;
    s32 row;
    s32 col;
    u32 t;
    u32 g;
    u32 k;
    u32 i;
    u16 mask;
    u8 *child;
    void **slot;
    const u8 *pal;
    void (*copy)(const void *, void *, u32);

    task_insert(obj, kind, data);
    obj->classData = gClassStatusObj;
    clear_anim_record(obj->animRecord);
    *(u16 *)0x02000000 = 0;
    *(u16 *)0x02000080 = 0;
    sys = gSys;
    *(u16 *)(sys + 2) |= 1;
    sys[0x88A] |= 0x20;
    slot_reset(0);
    frame_update();
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, obj->cleared, 0xC0);
    gUnk_03001008 = heap_alloc2(0x514, 0, gTagIwramPtr, 1);
    *gUnk_03001008 |= 1;
    SET_FIELD(obj->driver, heap_alloc(0x0819A4F0 - (u32)iwram_overlay, 0, gTagDriver082135c4, 1));
    driver_tables_init(obj->driver, gDriverParams);
    SET_FIELD(obj->small, heap_alloc2(0x14, 0, gTagSmall, 1));
    SET_FIELD(obj->gfx, heap_alloc(0xF1F, 0, gTagGfx288, 1));
    obj->gfxAligned = ((u32)obj->gfx + 0x1F) & ~0x1F;

    tilemap = heap_alloc(0x800, 1, gTagTilemap, 1);
    p = tilemap;
    tile = 0xF000;
    for (row = 32; row != 0; row--)
    {
        for (col = 30; col != 0; col--)
            *p++ = tile++;
        p += 2;
    }
    MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(tilemap, (void *)0x0600F800, 0x800);
    if (tilemap != NULL)
        heap_free_a(tilemap);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x06008000, 0x7800);
    init_obj_09a8(0, 0, 0, 0x80);
    gUnk_03000C78 = 0;

    obj->packedSize = read_varlen_plus1(gLangPackedPtrs[gSysLang]);
    SET_FIELD(obj->packed, heap_alloc(obj->packedSize, 1, gTagUnpack, 1));
    gUnk_03000C84(gLangPackedPtrs[gSysLang], obj->packed);

    SET_FIELD(obj->bank0, heap_alloc(0xA000, 1, gTagBanks, 1));
    SET_FIELD(obj->bank1, obj->bank0 + 0x2000);
    SET_FIELD(obj->bank2, obj->bank1 + 0x2000);
    SET_FIELD(obj->bank3, obj->bank2 + 0x2000);
    SET_FIELD(obj->langTiles, obj->bank3 + 0x2000);
    MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(gRomGfxBank0, obj->bank0, 0x400);
    MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(gRomGfxBank1, obj->bank1, 0x1000);
    MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(gRomGfxBank2, obj->bank2, 0xD80);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0x10001, obj->bank3, 0x800);
    MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(gLangTilePtrs[gSysLang], obj->langTiles, gLangTileBytes[gSysLang]);
    for (t = 0; t < (u32)(gLangTileBytes[gSysLang] >> 1); t++)
    {
        obj->langTiles[t] &= 0xFFF;
        obj->langTiles[t] |= 0x1000;
    }

    lookup_or_alloc_13b4(9, gLangEntryIds[gSys[0x8C0]], -1, 1);
    for (g = 1; g < 19; g++)
        lookup_or_alloc_13b4(9, gStatusLookupGroups[g], -1, 1);
    mask = 0;
    for (k = 0; k < 2; k++)
        find_or_alloc_obj_slots(9, gRomObjSlotIds[k], 0, 0, 0, &mask, -1);

    for (i = 0; i < 0x38; i++)
    {
        if (i == 0)
            obj->objs[0] = create_obj_de4(9, gLangEntryIds[gSys[0x8C0]], gRomObjRecords[0].withSize, -1, -1, -1, -1);
        else
            obj->objs[i] = create_obj_de4(9, gRomObjRecords[i].id, gRomObjRecords[i].withSize, -1, -1, -1, -1);
        obj_load_record(obj->objs[i], gRomObjRecords[i].record, -1, 0, 0);
        obj->objs[i]->prio = gRomObjRecords[i].prio;
        obj->objs[i]->attrE = gRomObjRecords[i].attrE;
        obj->objs[i]->x = gRomObjPairs[i * 2];
        obj->objs[i]->y = gRomObjPairs[i * 2 + 1];
        obj->objX[i] = gRomObjPairs[i * 2] << 8;
        obj->objY[i] = gRomObjPairs[i * 2 + 1] << 8;
        obj->objBusy[i] = 0;
    }
    gUnk_03000C78 = (u32)sub_0800063C;

    slot = &obj->child;
    child = heap_alloc2(0x1C, 0, gTagChild, 0);
    task_insert(child, 8, (u32)gTagChild);
    *(const u8 **)(child + 0x18) = gClassStatusChild;
    *slot = child;
    *(struct StatusObj **)(child + 0x14) = obj;
    SET_FIELD(obj->menu, menu_obj_init(heap_alloc2(0x5C, 0, gTagMenu, 0), 8, gTagMenu, 8));
    *(struct StatusObj **)((u8 *)obj->menu + 0x14) = obj;
    set_flag_2_2(obj->menu);
    SET_FIELD(obj->map, init_map_obj(heap_alloc2(0xA5C, 0, gTagMap, 0), 8, gTagMap, 0x207, 0, 0, obj->menu));
    copy = MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy);
    pal = gRomPaletteStatus;
    if (gSys[0x888] & 6)
        pal += 0x20;
    copy(pal, gUnk_02000260, 0x20);
    ((struct SysDisplay *)gSys)->dispcnt |= 0x8000;
    obj->flag0 = 0;
    obj->flag1 = 0;
    obj->flag3 = 0;
    obj->flag4 = 0;
    obj->flag2 = 0;
    obj->flag5 = 0;
    obj->field6 = 0;
    obj->mapLayout = 0x207;
    obj->unk22 = 0;
    obj->unk23 = 0;
    obj->unk24 = 0;
    gUnk_0300100C = 0;
    obj->unk264 = 0;
    obj->unk266 = 0;
    obj->unk304 = 0;
    obj->curRec = gRomObjCurRec;
    obj->unk25C = 0;
    obj->unk298 = 0;
    obj->unk296 = 0;
    obj->unk29C = 0;
    obj->unk29A = 0;
    gUnk_02000008 = 0x1F08;
    return obj;
}
