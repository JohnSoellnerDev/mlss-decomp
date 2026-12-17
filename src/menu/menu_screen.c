/* agbcc: -fno-builtin */
/* Main menu screen (list, views and values) and the status screen opened from it. */

#include "global.h"
#include "struct/status_scroll.h"
#include "struct/status_obj_rec.h"
#include "struct/obj_lists.h"
#include "struct/party.h"
#include "struct/menu_item_entry.h"
#include "struct/menu_sub.h"
#include "struct/view_owner.h"
#include "struct/status_sprite.h"
#include "struct/sys.h"
#include "struct/status_obj.h"
#include "struct/bro_stats.h"
#include "struct/spline_path.h"
#include "struct/status_group.h"
#include "struct/oam_node.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_parts.h"
#include "menu/char_menu.h"
#include "menu/item_use.h"
#include "menu/menu_objects.h"
#include "menu/menu_screen.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "system/save_game.h"
#include "text/text_window.h"
#include "menu/shop.h"
#include "ram_routines.h"
#include "field/map_loader.h"
#include "scene/scene_obj.h"

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
void thunk_set_r0_91_jump(void);

extern struct Sys gSys;

struct ViewFrame
{
    u8 mode;
    u8 filler1[0xB8 - 1];
    u8 flagB8;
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
extern struct ObjLists gUnk_0203FFB8;
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();


/* Stores the result of a call (an allocation) into a field, the field's address taken first. */
#define SET_FIELD(field, value) do { void **slot_ = (void **)&(field); *slot_ = (value); } while (0)

extern u8 *gParty;
extern u8 gSysLang;

/* An 8-byte gTileInfoTbl entry. */
struct MenuTileInfo
{
    u8 ***names;
    u8 flag4;
    u8 filler5[3];
};

struct MapLoaderObj;
struct MapLoaderObj *init_map_obj(struct MapLoaderObj *obj, u8 kind, u32 data, u16 selector, u16 y, u16 x, u32 extra);

/* One language's strings for a menu screen (an entry of gLangTblA..D). */
struct MenuStrings
{
    u8 *str[17];
};

extern struct MenuStrings *gLangTblA[];
extern struct MenuStrings *gLangTblB[];
extern struct MenuStrings *gLangTblC[];
extern struct MenuStrings *gLangTblD[];
extern const struct MenuTileInfo gTileInfoTbl[];
void menu_redraw_step(struct ViewFrame *menu)
{
    struct MenuList *m = (struct MenuList *)menu;
    u8 *state = m->state14;

    if (m->flagB8 == 1)
    {
        struct MenuStrings *texts[4] = {
            gLangTblA[gSys.lang], gLangTblB[gSys.lang], gLangTblC[gSys.lang], gLangTblD[gSys.lang] };

        if (m->stepB9 != 1)
        {
            ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text5C, 0xA20);
            if (m->unkBD == 0)
            {
                if ((m->cursorC4 & 0x7F) < m->firstAA)
                    draw_text(m->text5C, 0x1B, 0, 6, gItemTable[m->items40[m->cursorC4 & 0x7F]].names[gSys.lang][1], 1);
                else if (m->firstAA <= (m->cursorC4 & 0x7F) && (m->cursorC4 & 0x7F) < m->firstAA + m->countAE
                         && m->countAE != 0)
                    draw_text(m->text5C, 0x1B, 0, 6, gRowTable[m->items40[m->cursorC4 & 0x7F]].names[gSys.lang][1], 1);
                else if (m->firstAA + m->countAE <= (m->cursorC4 & 0x7F) && (m->cursorC4 & 0x7F) < m->countA8
                         && m->countAC != 0)
                    draw_text(m->text5C, 0x1B, 0, 6, gRowTableC[m->items40[m->cursorC4 & 0x7F]].names[gSys.lang][1], 1);
            }
            else if (m->unkBE & 1)
            {
                if (m->unkC0 & 0x80)
                {
                    if (m->unkC0 & 0x7F)
                        draw_text(m->text5C, 0x1B, 0, 6,
                            gRowTableC[m->items40[m->cursorC4 & 0x7F] & 0x7F].names[gSys.lang][1], 1);
                    else
                        draw_text(m->text5C, 0x1B, 0, 6,
                            gRowTable[m->items40[m->cursorC4 & 0x7F] & 0x7F].names[gSys.lang][1], 1);
                }
            }
            else
            {
                draw_text(m->text5C, 0x1B, 0, 6,
                    gItemTable[m->items40[m->cursorC4 & 0x7F] & 0x7F].names[gSys.lang][1], 1);
            }
            dma_copy_or_queue(m->text5C, m->text5C - m->view24->ref28->info->vramBase, 0xA20, 0x20, 0);
        }
        if (m->stepB9 != 2)
        {
            ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text60, 0x18C0);
            if (m->unkBD == 0)
            {
                s32 pos;
                s32 i;
                u8 *lang;

                pos = (m->cursorC4 & 0x7F) - m->unkC5;
                if (pos < 0)
                    pos = m->countA8 + (m->cursorC4 & 0x7F) - m->unkC5;
                for (i = 0, lang = &gSysLang; i < (m->countA8 < 6 ? m->countA8 : 6); i++)
                {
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
                    s32 pos;
                    s32 i;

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
                                || value > ((struct Party *)gParty)->coins
                                || ((struct Party *)gParty)->gearCCount[id] == 9)
                                pal = 0xB;
                            draw_text(m->text60, 0x12, 0x18, i * 11, gRowTableC[id].names[gSys.lang][0], pal);
                        }
                        else
                        {
                            value = m->values58[pos];
                            if (((m->cursorC4 & 0x80) && pos != (m->cursorC4 & 0x7F))
                                || value > ((struct Party *)gParty)->coins
                                || ((struct Party *)gParty)->gearCount[id] == 9)
                                pal = 0xB;
                            draw_text(m->text60, 0x12, 0x18, i * 11, gRowTable[id].names[gSys.lang][0], pal);
                        }
                        if (++pos >= m->countA8)
                            pos = 0;
                    }
                }
                else
                {
                    draw_text(m->text60, 0x12, 0x1C, 0x1F, texts[m->unkBE]->str[15], 9);
                    draw_text(m->text60, 0x12, 0x1C, 0x37, texts[m->unkBE]->str[16], 9);
                }
                if (m->unkC0 & 0x7F)
                {
                    if (((struct Party *)gParty)->bros[m->unkC1].gear[0] != 0xFF)
                        draw_text(m->text60, 0x12, 0xD, 0x4D,
                            gRowTableC[((struct Party *)gParty)->bros[m->unkC1].gear[0]].names[gSys.lang][0], 5);
                }
                else
                {
                    draw_text(m->text60, 0x12, 0xD, 0x4D,
                        gRowTable[((struct Party *)gParty)->bros[m->unkC1].gear[1]].names[gSys.lang][0], 5);
                }
            }
            else
            {
                s32 pos;
                s32 i;

                pos = (m->cursorC4 & 0x7F) - m->unkC5;
                if (pos < 0)
                    pos = m->countA8 + (m->cursorC4 & 0x7F) - m->unkC5;
                for (i = 0; i < (m->countA8 < 6 ? m->countA8 : 6); i++)
                {
                    u32 id = m->items40[pos] & 0x7F;
                    u8 pal = 9;
                    u16 value = m->values58[pos];

                    if (((m->cursorC4 & 0x80) && pos != (m->cursorC4 & 0x7F))
                        || value > ((struct Party *)gParty)->coins
                        || ((struct Party *)gParty)->items[id] == 0x63)
                        pal = 0xB;
                    draw_text(m->text60, 0x12, 0x18, i * 11 + 0x10, gItemTable[id].names[gSys.lang][0], pal);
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
                draw_text(m->text64, 0x1A, 8, 2, texts[m->unkBE]->str[8], 5);
                break;
            case 0:
                if (m->unkBD == 0)
                {
                    if (m->cursorC4 & 0x80)
                        draw_text(m->text64, 0x1A, 8, 2, texts[m->unkBE]->str[3], 5);
                }
                else if (m->unkBE & 1)
                {
                    if (m->unkC6 & 0x80)
                    {
                        u32 n = 0;

                        draw_text(m->text64, 0x1A, 8, 2, texts[m->unkBE]->str[(m->unkC0 * 2 + 4) & 0x7F], 5);
                        if (m->unkC0 & 0x7F)
                        {
                            if ((state[0x208] & 0x50) == 0)
                            {
                                if ((state[0x208] & 4) == 0)
                                    draw_text(m->text64, 0x1A, n++ * 0x3E + 3, 0x12, texts[m->unkBE]->str[13], 5);
                                else
                                    draw_text(m->text64, 0x1A, n++ * 0x3E + 3, 0x12, texts[m->unkBE]->str[14], 5);
                            }
                            else
                            {
                                draw_text(m->text64, 0x1A, n++ * 0x3E + 3, 0x12, texts[m->unkBE]->str[13], 5);
                                draw_text(m->text64, 0x1A, n++ * 0x3E + 3, 0x12, texts[m->unkBE]->str[14], 5);
                            }
                        }
                        else
                        {
                            if ((gRowTable[m->items40[m->cursorC4 & 0x7F] & 0x7F].bros & 1)
                                && (state[0x208] & 0x54) != 4)
                                draw_text(m->text64, 0x1A, n++ * 0x3E + 3, 0x12, texts[m->unkBE]->str[13], 5);
                            if ((gRowTable[m->items40[m->cursorC4 & 0x7F] & 0x7F].bros & 2)
                                && (state[0x208] & 0x54) != 0)
                                draw_text(m->text64, 0x1A, n++ * 0x3E + 3, 0x12, texts[m->unkBE]->str[14], 5);
                        }
                        draw_text(m->text64, 0x1A, n * 0x3E + 3, 0x12, texts[m->unkBE]->str[(m->unkC0 * 2 + 5) & 0x7F], 5);
                    }
                    else if (m->cursorC4 & 0x80)
                    {
                        draw_text(m->text64, 0x1A, 8, 2, texts[m->unkBE]->str[0], 5);
                        draw_text(m->text64, 0x1A, 3, 0x12, texts[m->unkBE]->str[11], 5);
                        draw_text(m->text64, 0x1A, 0x42, 0x12, texts[m->unkBE]->str[12], 5);
                    }
                    else
                    {
                        u8 ids[2] = { ((struct Party *)gParty)->bros[m->unkC1].gear[1],
                                      ((struct Party *)gParty)->bros[m->unkC1].gear[0] };
                        u8 icons[2] = { gRowTable[((struct Party *)gParty)->bros[m->unkC1].gear[1]].icon,
                                        gRowTableC[((struct Party *)gParty)->bros[m->unkC1].gear[0]].icon };
                        u32 icon;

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
                                const struct MenuTileInfo *tiles = gTileInfoTbl;
                                const struct MenuTileInfo *tile = &tiles[icon];
                                u16 x = tile->flag4 ? 0x80 : 0x6B;

                                if (icon != icons[m->unkC0 & 0x7F])
                                    draw_text(m->text64, 0x1A, x, 0x12, tile->names[gSys.lang][0], 5);
                            }
                        }
                        if (ids[m->unkC0 & 0x7F] != 0xFF && icons[m->unkC0 & 0x7F] < 100)
                        {
                            const struct MenuTileInfo *tiles = gTileInfoTbl;
                            const struct MenuTileInfo *tile = &tiles[icons[m->unkC0 & 0x7F]];
                            u16 x = tile->flag4 ? 0x18 : 3;

                            draw_text(m->text64, 0x1A, x, 0x12, tile->names[gSys.lang][0], 5);
                        }
                    }
                }
                else if (m->cursorC4 & 0x80)
                {
                    draw_text(m->text64, 0x1A, 8, 2, texts[m->unkBE]->str[2], 5);
                }
                break;
            }
            dma_copy_or_queue(m->text64, m->text64 - m->view24->ref28->info->vramBase, 0xD00, 0x20, 0);
        }
    }
    else if (m->flagB8 == 2)
    {
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text5C, 0xA20);
        free_list_move(m->heap34, (u32)(m->text5C - m->view24->ref28->info->vramBase));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text60, 0x18C0);
        free_list_move(m->heap34, (u32)(m->text60 - m->view24->ref28->info->vramBase));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->text64, 0xD00);
        free_list_move(m->heap34, (u32)(m->text64 - m->view24->ref28->info->vramBase));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, m->map38, 0x800);
    }
    else if (m->flagB8 == 3)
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
    struct ViewFrame *view = (struct ViewFrame *)ctx->screen;
    u32 oamOffset = 0x880;
    u32 *oamSlot = (u32 *)(((u8 *)&gSys) + oamOffset);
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
        oam = draw_party_panel((struct MenuObj *)view, oam);
        *oamSlot = oam;
    }
}

/* 1 while the menu's sub-object (its fader, see sub_obj_running) is still running, 0 once it has finished. */
u8 sub_081302BC(struct MenuSub *menu)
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

    *(s32 *)(((u8 *)&gSys) + off) = -1;
    sub_08115F54(menu->sub20, 0, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
}

/* Inserts a menu sub-view into the task list at priority prio, then gives it the sub-view callback class (gSubCallbacks). Returns sub. */
void *init_menu_sub_view(void *sub, u8 prio, u8 *data)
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

extern struct StatusScroll *gUnk_03001008;
extern const u8 gTagIwramPtr[];
extern u8 iwram_overlay[];
extern const u8 gTagDriver082135c4[];
void driver_tables_init(void *buf, const void *params);
extern const u8 gDriverParams[];
extern const u8 gTagSmall[];
extern const u8 gTagGfx288[];
extern const u8 gTagTilemap[];
extern u32 gUnk_03000C78;
extern u8 *gLangPackedPtrs[];
extern const u8 gTagUnpack[];
extern void (*gUnk_03000C84)(const void *src, void *dst);
extern const u8 gTagBanks[];
extern const u8 gRomGfxBank0[];
extern const u8 gRomGfxBank1[];
extern const u8 gRomGfxBank2[];
extern u8 *gLangTilePtrs[];
extern u16 gLangTileBytes[];
extern u16 gLangEntryIds[];
extern u16 gStatusLookupGroups[];
extern u16 gRomObjSlotIds[];
extern const u16 gRomObjRecords[];
void sub_0800063C(void);
extern const u8 gTagChild[];
extern const u8 gClassStatusChild[];
extern const u8 gTagMenu[];
extern const u8 gTagMap[];
extern const u8 gRomPaletteStatus[];
extern u16 gUnk_02000260[];
extern u16 gUnk_0300100C;
extern const u8 gRomObjCurRec[];
extern u16 gUnk_02000008;
extern const s16 gRomObjPairs[];
struct StatusObj *status_obj_init(struct StatusObj *obj, u8 kind, u8 *data)
{
    struct Sys *sys;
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

    task_insert((struct ListNode *)obj, kind, data);
    obj->classData = gClassStatusObj;
    clear_anim_record(&obj->animRecord);
    *(u16 *)0x02000000 = 0;
    *(u16 *)0x02000080 = 0;
    sys = &gSys;
    sys->bgPalDirty |= 1;
    sys->unk88A_5 = 1;
    slot_reset(0);
    frame_update();
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, obj->groups, 0xC0);
    gUnk_03001008 = heap_alloc2(0x514, 0, gTagIwramPtr, 1);
    gUnk_03001008->flags.bits.on = 1;
    SET_FIELD(obj->driver, heap_alloc((u32)thunk_set_r0_91_jump - (u32)iwram_overlay, 0, gTagDriver082135c4, 1));
    driver_tables_init(obj->driver, gDriverParams);
    SET_FIELD(obj->small, heap_alloc2(0x14, 0, gTagSmall, 1));
    SET_FIELD(obj->gfx, heap_alloc(0xF1F, 0, gTagGfx288, 1));
    obj->gfxAligned = (u8 *)(((u32)obj->gfx + 0x1F) & ~0x1F);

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

    SET_FIELD(obj->banks[0], heap_alloc(0xA000, 1, gTagBanks, 1));
    SET_FIELD(obj->banks[1], obj->banks[0] + 0x2000);
    SET_FIELD(obj->banks[2], obj->banks[1] + 0x2000);
    SET_FIELD(obj->banks[3], obj->banks[2] + 0x2000);
    SET_FIELD(obj->langTiles, obj->banks[3] + 0x2000);
    MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(gRomGfxBank0, obj->banks[0], 0x400);
    MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(gRomGfxBank1, obj->banks[1], 0x1000);
    MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(gRomGfxBank2, obj->banks[2], 0xD80);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0x10001, obj->banks[3], 0x800);
    MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(gLangTilePtrs[gSysLang], obj->langTiles, gLangTileBytes[gSysLang]);
    for (t = 0; t < (u32)(gLangTileBytes[gSysLang] >> 1); t++)
    {
        obj->langTiles[t] &= 0xFFF;
        obj->langTiles[t] |= 0x1000;
    }

    lookup_or_alloc_13b4(9, gLangEntryIds[gSys.lang], -1, 1);
    for (g = 1; g < 19; g++)
        lookup_or_alloc_13b4(9, gStatusLookupGroups[g], -1, 1);
    mask = 0;
    for (k = 0; k < 2; k++)
        find_or_alloc_obj_slots(9, gRomObjSlotIds[k], 0, 0, 0, &mask, -1);

    for (i = 0; i < 0x38; i++)
    {
        if (i == 0)
            obj->objs[0] = (struct StatusSprite *)create_obj_de4(9, gLangEntryIds[gSys.lang], ((const struct StatusObjRec *)gRomObjRecords)[0].withSize, -1, -1, -1, -1);
        else
            obj->objs[i] = (struct StatusSprite *)create_obj_de4(9, ((const struct StatusObjRec *)gRomObjRecords)[i].id, ((const struct StatusObjRec *)gRomObjRecords)[i].withSize, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)obj->objs[i], ((const struct StatusObjRec *)gRomObjRecords)[i].record, -1, (void (*)(void *, s32))0, 0);
        obj->objs[i]->prio = ((const struct StatusObjRec *)gRomObjRecords)[i].prio;
        obj->objs[i]->attrE = ((const struct StatusObjRec *)gRomObjRecords)[i].attrE;
        obj->objs[i]->x = gRomObjPairs[i * 2];
        obj->objs[i]->y = gRomObjPairs[i * 2 + 1];
        obj->objX[i] = gRomObjPairs[i * 2] << 8;
        obj->objY[i] = gRomObjPairs[i * 2 + 1] << 8;
        obj->objBusy[i] = 0;
    }
    gUnk_03000C78 = (u32)sub_0800063C;

    slot = &obj->ptr2C0;
    child = heap_alloc2(0x1C, 0, gTagChild, 0);
    task_insert((struct ListNode *)child, 8, (u8 *)gTagChild);
    *(const u8 **)(child + 0x18) = gClassStatusChild;
    *slot = child;
    *(struct StatusObj **)(child + 0x14) = obj;
    SET_FIELD(obj->menu, menu_obj_init(heap_alloc2(0x5C, 0, gTagMenu, 0), 8, gTagMenu, 8));
    *(struct StatusObj **)((u8 *)obj->menu + 0x14) = obj;
    set_flag_2_2(obj->menu);
    SET_FIELD(obj->map, init_map_obj(heap_alloc2(0xA5C, 0, gTagMap, 0), 8, (u32)gTagMap, 0x207, 0, 0, (u32)obj->menu));
    copy = MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy);
    pal = gRomPaletteStatus;
    if (gSys.linkMode)
        pal += 0x20;
    copy(pal, gUnk_02000260, 0x20);
    gSys.bgPalDirty |= 0x8000;
    obj->flag0 = 0;
    obj->flag1 = 0;
    obj->flag3 = 0;
    obj->flag4 = 0;
    obj->flag2 = 0;
    obj->flag5 = 0;
    obj->group6 = 0;
    obj->mapLayout = 0x207;
    obj->unk22 = 0;
    obj->mode23 = 0;
    obj->timer24 = 0;
    gUnk_0300100C = 0;
    obj->trackIdx = 0;
    obj->trackWait = 0;
    obj->tick = 0;
    obj->curRec = (struct StatusRec *)gRomObjCurRec;
    obj->unk25C = 0;
    obj->palCount[1] = 0;
    obj->palCount[0] = 0;
    obj->palLen[1] = 0;
    obj->palLen[0] = 0;
    gUnk_02000008 = 0x1F08;
    return obj;
}

/* The buffered copy of the I/O registers (gBgRequestPtr), offsets as in the I/O area. */
struct IoShadow
{
    u8 filler0;
    u8 dispLo : 5;
    u8 win0On : 1; /* DISPCNT_WIN0_ON */
    u8 win1On : 1; /* DISPCNT_WIN1_ON */
    u8 dispHi : 1;
    u8 filler2[0x8 - 0x2];
    u16 bg0Prio : 2; /* BG0CNT */
    u16 bg0Rest : 14;
    u16 bg1Prio : 2; /* BG1CNT */
    u16 bg1Rest : 14;
    u16 bg2Prio : 2; /* BG2CNT */
    u16 bg2Rest : 14;
    u16 bg3Prio : 2; /* BG3CNT */
    u16 bg3Rest : 14;
    u8 fillerF[0x40 - 0x10];
    u8 win0Right; /* WIN0H */
    u8 win0Left;
    u8 win1Right; /* WIN1H */
    u8 win1Left;
    u8 win0Bottom; /* WIN0V */
    u8 win0Top;
    u8 win1Bottom; /* WIN1V */
    u8 win1Top;
    u8 in0Bg0 : 1; /* WININ, window 0 */
    u8 in0Bg1 : 1;
    u8 in0Bg2 : 1;
    u8 in0Bg3 : 1;
    u8 in0Obj : 1;
    u8 in0Eff : 1;
    u8 in0Rest : 2;
    u8 in1Bg0 : 1; /* WININ, window 1 */
    u8 in1Bg1 : 1;
    u8 in1Bg2 : 1;
    u8 in1Bg3 : 1;
    u8 in1Obj : 1;
    u8 in1Eff : 1;
    u8 in1Rest : 2;
    u8 outBg0 : 1; /* WINOUT */
    u8 outBg1 : 1;
    u8 outBg2 : 1;
    u8 outBg3 : 1;
    u8 outObj : 1;
    u8 outEff : 1;
    u8 outRest : 2;
    u8 filler4B[0x50 - 0x4B];
    u8 aBg0 : 1; /* BLDCNT, first target */
    u8 aBg1 : 1;
    u8 aBg2 : 1;
    u8 aBg3 : 1;
    u8 aObj : 1;
    u8 aBd : 1;
    u8 effect : 2;
    u8 bBg0 : 1; /* BLDCNT, second target */
    u8 bBg1 : 1;
    u8 bBg2 : 1;
    u8 bBg3 : 1;
    u8 bObj : 1;
    u8 bBd : 1;
    u8 bRest : 2;
    u8 eva : 5; /* BLDALPHA */
    u8 evaRest : 3;
    u8 evb : 5;
    u8 evbRest : 3;
    u8 evy : 5; /* BLDY */
    u8 evyRest : 3;
};

/* Per-scanline scroll of the status screen (fed to the registers by HBlank DMA). */
/* One command of the status screen's script: at tick `time`, run `cmd` with its arguments. */
struct StatusRec
{
    u16 time;
    u16 cmd;
    u16 a;
    u16 b;
    u16 c;
};

/* The flag byte of struct StatusScroll on its own, read and written as a byte. */
struct StatusScrollFlags
{
    u8 on : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 mode3 : 2;
    u8 rest : 3;
} __attribute__((packed));

/* The palette dirty bits at the start of gSys: one bit per obj palette, then one per bg palette. */
struct PalDirty
{
    u32 obj : 16;
    u32 bg : 16;
};

struct TextTrack
{
    u8 filler0[8];
    u8 *text;
};

struct LinkMode
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

extern struct IoShadow *gBgRequestPtr;
extern u8 *gUnk_03000FC0;
extern u16 gUnk_0300100E;
extern u16 gUnk_02000012;
extern u16 gUnk_02000016;
extern u16 gUnk_0200001A;
extern u16 gUnk_0200001E;
extern u16 gUnk_020000A0[];
extern u8 gUnk_02000280[];
extern const u8 gRecordStepTable[];
extern const s16 gStatusAnimPathA[];
extern const s16 gStatusAnimPathB[];
extern const u16 gStatusBgSetupTable[];
extern const u16 gStatusVramDstTable[];
extern const u16 gStatusPaletteA[];
extern const u16 gStatusPaletteB[];
extern u16 **gPartListsA[];
extern u16 **gPartListsB[];
extern u16 *gItemPalettePtrs[];
extern u16 *gItemPalettePtrsAlt[];
extern u8 *gTrackDataPtrs[];
extern const u8 gSlotBankTable[];
void status_hblank_scroll_irq(void);

u32 rand_below(u32 range, u32 seed);
u32 mt19937_next(void);
void voice_setup_params(void *voice, void *block, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h);
void voice_set_data_ptr(void *voice, u8 a, u8 b, void *ptr);
u32 track_run(void *track);
struct MenuTable;
void sub_08115F54(struct MenuTable *obj, u8 mode, u16 colour, u32 frames, u32 bgRows, u32 objRows, s32 extraSrc, s32 extraDst);
u8 sprite_alloc(struct MenuTable *obj, u8 mode, u16 key, u8 attr, u16 unused4, u16 unused5);
void menu_entry_mark_2(struct MenuTable *obj, u8 index);
void menu_entry_mark_1(struct MenuTable *obj, u8 index);
u32 find_entry_code(u32 unused, u32 key);

/* Frame step of the status screen: the blend fade of the current mode, the two palette fades,
 * the screen's state (0: start the map, 1: run the script, 2: wait for a key), the text track,
 * the scrolling and finally the movement of every sprite. */
void status_obj_step_0a54(struct StatusObj *obj)
{
    s32 i;
    s32 j;
    s32 k;
    u32 tick;

    if (obj->mode23 != 0)
    {
        u32 frac;

        obj->timer24--;
        frac = (u8)MATH_ROUTINE(u32 (*)(s32, u32), iwram_div)(obj->timer24 << 4, obj->timerLen26);
        switch (obj->mode23)
        {
        case 1:
            gBgRequestPtr->evy = frac;
            break;
        case 2:
            gBgRequestPtr->eva = frac;
            gBgRequestPtr->evb = 16 - frac;
            break;
        case 3:
        case 7:
            gBgRequestPtr->eva = 16 - frac;
            gBgRequestPtr->evb = frac;
            break;
        case 4:
            gBgRequestPtr->evy = 16 - frac;
            break;
        case 5:
            gBgRequestPtr->evy = 16 - frac;
            break;
        case 6:
            gBgRequestPtr->eva = frac;
            gBgRequestPtr->evb = 16 - frac;
        case 8:
            gBgRequestPtr->eva = frac;
            gBgRequestPtr->evb = 16 - frac;
            break;
        }
        if (obj->timer24 == 0)
        {
            switch (obj->mode23)
            {
            case 1:
                break;
            case 2:
                *(u16 *)0x02000000 &= 0xFDFF;
                break;
            case 3:
                *(u16 *)0x02000000 &= 0xFBFF;
                break;
            case 4:
                *(u16 *)0x02000000 = 0x1040;
                break;
            case 5:
                dma_stop_and_reset();
                break;
            case 6:
                *(u16 *)0x02000000 &= 0xFEFF;
                break;
            case 7:
                obj->objs[0]->blend11 = 0;
                break;
            }
            obj->mode23 = 0;
            gBgRequestPtr->effect = 0;
        }
    }

    /* the two palette fades: each step mixes the start colours towards the target colours */
    for (j = 0; j < 2; j++)
    {
        if (obj->palCount[j] != 0)
        {
            u32 slot;
            u16 *src;
            u16 *cur;
            u32 steps;
            s32 k;
            u32 len;

            obj->palCount[j]--;
            slot = obj->palSlot[j];
            src = obj->palSrc[j];
            cur = obj->palCur[j];
            steps = obj->palCount[j];
            len = obj->palLen[j];
            for (k = 0; k < 16; k++, src++, cur++)
            {
                u32 r1 = *cur & 0x1F;
                u32 g1 = (*cur >> 5) & 0x1F;
                u32 b1 = (*cur >> 10) & 0x1F;
                u32 r2 = *src & 0x1F;
                u32 g2 = (*src >> 5) & 0x1F;
                u32 b2 = (*src >> 10) & 0x1F;
                u32 r;

                r = r2 - MATH_ROUTINE(u32 (*)(s32, u32), iwram_div)((r2 - r1) * steps, len);
                g2 = g2 - MATH_ROUTINE(u32 (*)(s32, u32), iwram_div)((g2 - g1) * steps, len);
                b2 = b2 - MATH_ROUTINE(u32 (*)(s32, u32), iwram_div)((b2 - b1) * steps, len);
                (*((u16 (*)[16])0x02000080 + slot))[k] = r | (g2 << 5) | (b2 << 10);
            }
            if (slot < 16)
            {
                struct Sys *sys = &gSys;

                sys->bgPalDirty |= 1 << slot;
            }
            else
            {
                struct Sys *sys = &gSys;

                sys->objPalDirty |= 1 << (slot - 16);
            }
        }
    }

    switch (obj->state0)
    {
    case 0:
        if (*(s16 *)((u8 *)obj->map + 0x1C) == 0)
        {
            struct Sys *sys = &gSys;

            sys->palMask = -1;
            obj->mapLayout++;
            begin_map_load(obj->map, obj->mapLayout);
            obj->unk22++;
            gBgRequestPtr->effect = 0;
            gBgRequestPtr->win0On = 1;
            gBgRequestPtr->win0Right = 0xF0;
            gBgRequestPtr->win0Left = 0;
            gBgRequestPtr->win0Bottom = 0x50;
            gBgRequestPtr->win0Top = 0;
            gBgRequestPtr->in0Bg0 = 0;
            gBgRequestPtr->in0Bg1 = 0;
            gBgRequestPtr->in0Bg2 = 0;
            gBgRequestPtr->in0Bg3 = 0;
            gBgRequestPtr->in0Obj = 1;
            gBgRequestPtr->in0Eff = 0;
            gBgRequestPtr->win1On = 1;
            gBgRequestPtr->win1Right = 0xF0;
            gBgRequestPtr->win1Left = 0;
            gBgRequestPtr->win1Bottom = 0xA0;
            gBgRequestPtr->win1Top = 0x50;
            gBgRequestPtr->in1Bg0 = 0;
            gBgRequestPtr->in1Bg1 = 0;
            gBgRequestPtr->in1Bg2 = 0;
            gBgRequestPtr->in1Bg3 = 0;
            gBgRequestPtr->in1Obj = 1;
            gBgRequestPtr->in1Eff = 0;
            gBgRequestPtr->outBg0 = 1;
            gBgRequestPtr->outBg1 = 1;
            gBgRequestPtr->outBg2 = 1;
            gBgRequestPtr->outBg3 = 1;
            gBgRequestPtr->outObj = 1;
            gBgRequestPtr->outEff = 1;
            set_flags_2_3(obj->menu);
            *(u16 *)0x02000000 |= 0x1740;
            obj->state0 = 1;
        }
        break;
    case 1:
        if (obj->curRec->time != 0xFFFF)
        {
            while (obj->tick == obj->curRec->time)
            {
                u32 cmd = obj->curRec->cmd;

                switch (cmd)
                {
                case 0:
                {
                    u32 idx = obj->curRec->a;

                    if (idx == 0x11)
                        obj_load_record((struct RecObj *)obj->objs[0x11], (1 - test_flag(gUnk_03000FC0 + 0x38C, (u8 *)0, 0x297)) * 3, 0, (void (*)(void *, s32))0, 0);
                    sprite_update_cd0((struct ObjNode *)obj->objs[idx]);
                    obj->objs[idx]->shift14 <<= gRomObjRecords[idx * 6 + 5];
                    switch (idx)
                    {
                    case 1:
                        if (!obj->flag2)
                        {
                            init_anim_record(&obj->animRecord, gStatusAnimPathA, 0x12, 0x100);
                            obj->objs[idx]->y = gStatusAnimPathA[1];
                            obj->objY[idx] = gStatusAnimPathA[1] << 8;
                            obj->unk28 = find_entry_code((u32)obj->menu, 0xA012);
                        }
                        else
                        {
                            init_anim_record(&obj->animRecord, gStatusAnimPathB, 0xF, 0x100);
                            obj->objs[idx]->y = gStatusAnimPathB[1];
                            obj->objY[idx] = gStatusAnimPathB[1] << 8;
                            menu_entry_mark_1(obj->menu, 0);
                        }
                        break;
                    case 6:
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->effect = 1;
                        gBgRequestPtr->eva = 6;
                        gBgRequestPtr->evb = 0xB;
                        obj->objs[idx]->blend11 = 1;
                        break;
                    case 0:
                        gBgRequestPtr->aBg0 = 0;
                        gBgRequestPtr->aBg1 = 0;
                        gBgRequestPtr->aBg2 = 0;
                        gBgRequestPtr->aBg3 = 0;
                        gBgRequestPtr->aObj = 0;
                        gBgRequestPtr->aBd = 0;
                        gBgRequestPtr->effect = 1;
                        gBgRequestPtr->bBg0 = 1;
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->bBg3 = 1;
                        gBgRequestPtr->bObj = 0;
                        gBgRequestPtr->bBd = 0;
                        gBgRequestPtr->eva = 0;
                        gBgRequestPtr->evb = 0x10;
                        obj->objs[idx]->blend11 = 1;
                        obj->mode23 = 7;
                        obj->timer24 = obj->timerLen26 = 0x3C;
                        break;
                    case 0x1E:
                    case 0x20:
                    case 0x22:
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->effect = 1;
                        gBgRequestPtr->eva = 0xC;
                        gBgRequestPtr->evb = 0xA;
                        obj->objs[idx]->blend11 = 1;
                        break;
                    }
                    break;
                }
                case 1:
                    obj_release_slots((struct ObjNode *)obj->objs[obj->curRec->a]);
                    break;
                case 2:
                    set_slot_target(0, 0x28, -1);
                    break;
                case 3:
                    slot_reset(0);
                    break;
                case 4:
                    set_slot_fields(0, 0, obj->curRec->a);
                    break;
                case 5:
                    obj->mode23 = 1;
                    obj->timer24 = obj->timerLen26 = obj->curRec->a;
                    break;
                case 6:
                    obj->mode23 = 4;
                    obj->timer24 = obj->timerLen26 = obj->curRec->a;
                    gBgRequestPtr->aBg0 = 1;
                    gBgRequestPtr->aBg1 = 1;
                    gBgRequestPtr->aBg2 = 1;
                    gBgRequestPtr->aBg3 = 1;
                    gBgRequestPtr->aObj = 1;
                    gBgRequestPtr->aBd = 1;
                    gBgRequestPtr->effect = 3;
                    gBgRequestPtr->evy = 0;
                    break;
                case 7:
                    gBgRequestPtr->aBg0 = 0;
                    gBgRequestPtr->aBg1 = 1;
                    gBgRequestPtr->aBg2 = 0;
                    gBgRequestPtr->aBg3 = 0;
                    gBgRequestPtr->aObj = 0;
                    gBgRequestPtr->aBd = 0;
                    gBgRequestPtr->effect = 1;
                    gBgRequestPtr->bBg0 = 0;
                    gBgRequestPtr->bBg1 = 0;
                    gBgRequestPtr->bBg2 = 1;
                    gBgRequestPtr->bBg3 = 0;
                    gBgRequestPtr->bObj = 0;
                    gBgRequestPtr->bBd = 0;
                    if (obj->unk22 & 1)
                    {
                        gBgRequestPtr->eva = 0x10;
                        gBgRequestPtr->evb = 0;
                        *(u16 *)0x02000000 |= 0x400;
                        obj->mode23 = 2;
                    }
                    else
                    {
                        gBgRequestPtr->eva = 0;
                        gBgRequestPtr->evb = 0x10;
                        *(u16 *)0x02000000 |= 0x200;
                        obj->mode23 = 3;
                    }
                    obj->timer24 = obj->timerLen26 = obj->curRec->a;
                    obj->unk22++;
                    break;
                case 8:
                    sub_08115F54(obj->menu, 4, 0, obj->curRec->a, obj->curRec->c, obj->curRec->b, 0, 0);
                    break;
                case 9:
                    obj->flag1 = 1;
                    gUnk_0300100E = 0;
                    break;
                case 10:
                    obj->flag1 = 0;
                    break;
                case 11:
                    gUnk_03001008->flags.bits.on = 1;
                    gUnk_03001008->flags.bits.b1 = 0;
                    gUnk_03001008->flags.bits.b2 = 1;
                    gUnk_03001008->flags.bits.mode3 = 1;
                    set_irq_callback(2, status_hblank_scroll_irq);
                    break;
                case 12:
                    ((struct StatusScrollFlags *)gUnk_03001008)->b1 ^= 1;
                    break;
                case 13:
                    gUnk_03001008->flags.bits.on = 0;
                    break;
                case 14:
                    obj->flag0 = 1;
                    break;
                case 15:
                    obj->flag0 = 0;
                    break;
                case 16:
                    obj->mapLayout++;
                    begin_map_load(obj->map, obj->mapLayout);
                    break;
                case 17:
                    dma_copy_or_queue(obj->packed, (void *)0x06008000, 0x2000, 0x20, 0);
                    break;
                case 18:
                {
                    u32 idx = obj->curRec->a;

                    dma_copy_or_queue(obj->banks[idx], (void *)(gStatusVramDstTable[idx] + 0x06000000), 0x1000, 0x20, 0);
                    break;
                }
                case 19:
                {
                    u32 bg = gStatusBgSetupTable[obj->curRec->a * 4];

                    ((u16 *)0x02000010)[bg * 2] = gStatusBgSetupTable[obj->curRec->a * 4 + 1];
                    ((u16 *)0x02000012)[bg * 2] = gStatusBgSetupTable[obj->curRec->a * 4 + 2];
                    switch (obj->curRec->a)
                    {
                    case 0:
                        obj->unk260 = gStatusBgSetupTable[1] << 8;
                        break;
                    case 3:
                        gBgRequestPtr->in0Bg3 = 1;
                        gBgRequestPtr->in1Bg3 = 1;
                        gBgRequestPtr->outBg3 = 0;
                        break;
                    case 4:
                    {
                        u8 *sys;

                        /* gSys is only fetched inside the argument, after the routine address. */
                        MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(((struct LinkMode *)((sys = ((u8 *)&gSys)) + 0x888))->mode == 0 ? gStatusPaletteA : gStatusPaletteB, gUnk_020000A0, 0x20);
                        ((struct PalDirty *)sys)->bg |= 2;
                        gBgRequestPtr->win0On = 1;
                        gBgRequestPtr->win0Right = 0xF0;
                        gBgRequestPtr->win0Left = 0;
                        gBgRequestPtr->win0Bottom = 0xA0;
                        gBgRequestPtr->win0Top = 0x68;
                        gBgRequestPtr->in0Bg0 = 0;
                        gBgRequestPtr->in0Bg1 = 0;
                        gBgRequestPtr->in0Bg2 = 0;
                        gBgRequestPtr->in0Bg3 = 0;
                        gBgRequestPtr->in0Obj = 1;
                        gBgRequestPtr->in0Eff = 0;
                        gBgRequestPtr->outBg0 = 1;
                        gBgRequestPtr->outBg1 = 1;
                        gBgRequestPtr->outBg2 = 1;
                        gBgRequestPtr->outBg3 = 1;
                        gBgRequestPtr->outObj = 1;
                        gBgRequestPtr->outEff = 0;
                        break;
                    }
                    }
                    if (bg == 1)
                        gUnk_03001008->flags.bits.b2 = 0;
                    else if (bg == 2)
                        gUnk_03001008->flags.bits.mode3 = 0;
                    ((u16 *)0x02000008)[bg] = gStatusBgSetupTable[obj->curRec->a * 4 + 3];
                    *(u16 *)0x02000000 |= 0x100 << bg;
                    break;
                }
                case 20:
                    *(u16 *)0x02000000 &= ~(0x100 << gStatusBgSetupTable[obj->curRec->a * 4]);
                    break;
                case 21:
                    gBgRequestPtr->win0On = 1;
                    gBgRequestPtr->win1On = 1;
                    break;
                case 22:
                    gBgRequestPtr->win0On = 0;
                    gBgRequestPtr->win1On = 0;
                    gBgRequestPtr->win0Bottom = 0;
                    gBgRequestPtr->win1Top = 0xA0;
                    break;
                case 23:
                    obj->objBusy[obj->curRec->a] = obj->curRec->b;
                    break;
                case 24:
                    for (k = 0; k < 2; k++)
                    {
                        if (obj->palCount[k] == 0)
                        {
                            u16 a = obj->curRec->a;
                            struct Sys *sys;
                            s32 bit;
                            u32 bank;
                            u32 n;

                            for (bit = 0; bit < 16; bit++)
                            {
                                if ((obj->objs[a]->shift14 >> bit) & 1)
                                {
                                    obj->palSlot[k] = bit + 0x10;
                                    break;
                                }
                            }
                            sys = &gSys;
                            bank = (u8)((obj->curRec->b >> 12) - 1);
                            n = obj->curRec->b & 0xFFF;
                            obj->palSrc[k] = (sys->linkMode == 1 && gPartListsA[bank] != NULL) ? gPartListsB[bank][n] : gPartListsA[bank][n];
                            obj->palCount[k] = obj->palLen[k] = obj->curRec->c;
                            MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(gUnk_02000280 + bit * 32, obj->palCur[k], 0x20);
                            break;
                        }
                    }
                    break;
                case 25:
                    for (j = 0; j < 2; j++)
                    {
                        if (obj->palCount[j] == 0)
                        {
                            struct Sys *sys;

                            obj->palSlot[j] = obj->curRec->a;
                            /* sys is the start of gSys (gUnk_03000BD4 is its link-mode byte at +0x888). It is
                               set inside the condition, after the destination address, so the mode byte is
                               reached through sys + 0x888 as in command 24. */
                            obj->palSrc[j] = (sys = &gSys, sys->linkMode == 1)
                                                 ? gItemPalettePtrsAlt[obj->curRec->b]
                                                 : gItemPalettePtrs[obj->curRec->b];
                            obj->palCount[j] = obj->palLen[j] = obj->curRec->c;
                            MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)((u16 *)0x02000080 + obj->curRec->a * 16, obj->palCur[j], 0x20);
                            break;
                        }
                    }
                    break;
                case 26:
                    obj->state0 = 2;
                    break;
                case 27:
                    obj->flag3 = 1;
                    break;
                case 28:
                    obj->flag4 = 1;
                    break;
                case 29:
                    switch (obj->curRec->a)
                    {
                    case 0:
                        gBgRequestPtr->bg0Prio = obj->curRec->b;
                        break;
                    case 1:
                        gBgRequestPtr->bg1Prio = obj->curRec->b;
                        break;
                    case 2:
                        gBgRequestPtr->bg2Prio = obj->curRec->b;
                        break;
                    case 3:
                        gBgRequestPtr->bg3Prio = obj->curRec->b;
                        break;
                    }
                    break;
                case 30:
                    obj_load_record((struct RecObj *)obj->objs[obj->curRec->a], obj->curRec->b, 0, (void (*)(void *, s32))0, 0);
                    break;
                case 31:
                    obj->objs[obj->curRec->a]->b4_12 = 1;
                    break;
                case 32:
                    obj->objs[obj->curRec->a]->b4_12 = 0;
                    break;
                case 33:
                    set_slot_value(obj->curRec->a, -1);
                    break;
                case 34:
                    sound_stop_song(obj->curRec->a);
                    break;
                }
                obj->curRec = (struct StatusRec *)((u16 *)obj->curRec + gRecordStepTable[cmd]);
            }
            obj->tick++;
        }
        break;
    case 2:
    {
        struct Sys *sys = &gSys;

        if (sys->keys[0].pressed & 0xB)
        {
            obj->mode23 = 5;
            obj->timer24 = obj->timerLen26 = 0x78;
            gBgRequestPtr->aBg0 = 1;
            gBgRequestPtr->aBg1 = 1;
            gBgRequestPtr->aBg2 = 1;
            gBgRequestPtr->aBg3 = 1;
            gBgRequestPtr->aObj = 1;
            gBgRequestPtr->aBd = 1;
            gBgRequestPtr->effect = 2;
            gBgRequestPtr->evy = 0;
            obj->state0 = 3;
        }
        break;
    }
    }

    update_obj_list();

    tick = (gUnk_0300100C & 0x7FF) == 0;
    if (tick)
    {
        MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(obj->gfxAligned + 0x3C0, obj->gfxAligned, 0x3C0);
        MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(obj->gfxAligned + 0x780, obj->gfxAligned + 0x3C0, 0x3C0);
        MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(obj->gfxAligned + 0xB40, obj->gfxAligned + 0x780, 0x3C0);
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, obj->gfxAligned + 0xB40, 0x3C0);
        MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(obj->gfxAligned, (void *)((gUnk_0300100C >> 11) * 0x3C0 + 0x06008000), 0x3C0);
    }

    if (obj->flag1 && obj->trackIdx <= 0x21B)
    {
        if (obj->trackWait == 0)
        {
            u8 *p = gTrackDataPtrs[obj->trackIdx];

            if (p[0] == 0xFF && p[1] != 0)
            {
                switch (p[1])
                {
                case 1:
                    gUnk_0300100E = 1;
                    obj->trackWait = p[2] | (p[3] << 8);
                    break;
                case 2:
                {
                    u8 *q;

                    obj->mode23 = 6;
                    q = gTrackDataPtrs[obj->trackIdx];
                    obj->timer24 = obj->timerLen26 = q[2] | (q[3] << 8);
                    gBgRequestPtr->aBg0 = 1;
                    gBgRequestPtr->aBg1 = 0;
                    gBgRequestPtr->aBg2 = 0;
                    gBgRequestPtr->aBg3 = 0;
                    gBgRequestPtr->aObj = 0;
                    gBgRequestPtr->aBd = 0;
                    gBgRequestPtr->effect = 1;
                    gBgRequestPtr->bBg0 = 0;
                    gBgRequestPtr->bBg1 = 1;
                    gBgRequestPtr->bBg2 = 1;
                    gBgRequestPtr->bBg3 = 1;
                    gBgRequestPtr->bObj = 1;
                    gBgRequestPtr->bBd = 0;
                    gBgRequestPtr->eva = 0x10;
                    gBgRequestPtr->evb = 0;
                    break;
                }
                }
                obj->trackIdx++;
            }
            else
            {
                u8 line = (gUnk_0300100C >> 8) & 7;
                u8 rows = 0;

                do
                {
                    voice_setup_params(obj->small, obj->gfxAligned, 0x1E, 8, 0, 0, 1, 4, 6, 5);
                    voice_set_data_ptr(obj->small, 0, line + 7, gTrackDataPtrs[obj->trackIdx]);
                    do
                    {
                        struct TextTrack *track = obj->small;
                        u8 *text = track->text;

                        if (text[0] == 0xFF && text[1] == 0xB && text[2] == 1)
                            track->text = text + 3;
                    } while ((u16)track_run(obj->small) != 0);
                    obj->trackIdx++;
                    rows++;
                    line += 7;
                } while ((line & 7) + 7 <= 7);
                obj->trackWait = rows * 14;
            }
        }
        obj->trackWait--;
    }

    if (gUnk_03001008->flags.bits.on && (*(u16 *)0x02000000 & 0x800))
    {
        s32 v = obj->unk260;

        *(u16 *)0x0200001C = v / 256;
        obj->unk260 = v - 0x80;
    }

    if (obj->flag0)
    {
        s32 q;

        /* Advance the vertical BG offsets by one pixel per frame; j holds the new offset in
         * 1/256 pixels. */
        j = obj->unk25C + 0x100;
        obj->unk25C = j;
        q = j / 256;
        gUnk_02000012 = q;
        gUnk_02000016 = j / 256;
        gUnk_0200001A = q;
        gUnk_0200001E = q;
        gUnk_03001008->top = j / 256;
        if (obj->unk25C == 0xA000)
        {
            *(u16 *)0x040000BA = 0;
            set_irq_callback(2, 0);
        }
    }

    for (i = 0; i < 0x38; i++)
    {
        s32 dx;
        s32 dy;

        if (obj->objs[i]->hidden12)
            continue;
        dx = 0;
        dy = 0;
        switch (i)
        {
        case 0:
            break;
        case 1:
        {
            s32 k;

            if (!obj->flag5 && obj->objs[i]->lo13 == 0)
            {
                sprite_alloc(obj->menu, 0, obj->unk28, 0x11, 0xFFFF, 0xFFFF);
                obj->flag5 = 1;
            }
            if (poll_spline_path(&obj->animRecord, &obj->objX[1], &obj->objY[1]) == 0)
            {
                menu_entry_mark_2(obj->menu, 0);
                obj_release_slots((struct ObjNode *)obj->objs[1]);
                obj->flag2 = 1;
            }
            if (obj->flag3 && obj->objX[1] >= 0)
            {
                gBgRequestPtr->win0Left = obj->objX[1] >> 8;
                if (gBgRequestPtr->win0Left > 0xE5)
                {
                    gBgRequestPtr->win0Left = 0xF0;
                    obj->flag3 = 0;
                }
            }
            if (obj->flag4)
            {
                if (!obj->flag2)
                {
                    if (obj->objY[1] <= 0x5C00)
                    {
                        gBgRequestPtr->win0Bottom = obj->objY[1] / 256 - 12;
                        if (gBgRequestPtr->win0Bottom <= 0x10)
                        {
                            gBgRequestPtr->win0Bottom = 0x10;
                            obj->flag4 = 0;
                        }
                        gBgRequestPtr->win1Top = 0xA0 - gBgRequestPtr->win0Bottom;
                    }
                }
                else
                {
                    if (obj->objY[1] > 0xBFF)
                    {
                        gBgRequestPtr->win0Bottom = obj->objY[1] / 256 - 12;
                        if (gBgRequestPtr->win0Bottom > 0x4F)
                        {
                            gBgRequestPtr->win0Bottom = 0x50;
                            obj->flag4 = 0;
                        }
                        gBgRequestPtr->win1Top = 0xA0 - gBgRequestPtr->win0Bottom;
                    }
                }
            }
            if (obj->objs[i]->hidden12)
                break;
            for (k = 1; k >= 0; k--)
            {
                s16 gx = obj->objX[1] / 256 - 12 + rand_below(16, mt19937_next());
                s16 gy = obj->objY[1] / 256 - 28 + rand_below(16, mt19937_next());

                if (gx >= -7 && gx < 0xF0 && gy > -8 && gy < 0xA0)
                {
                    obj->groups[obj->group6].x = gx;
                    obj->groups[obj->group6].y = gy;
                    obj->groups[obj->group6].count = 0x18;
                    if (++obj->group6 >= 48)
                        obj->group6 = 0;
                }
            }
            break;
        }
        case 2:
            switch (obj->objBusy[i])
            {
            case 0:
                obj->objX[i] -= 0x40;
                break;
            case 1:
                if (obj->objs[i]->anim21 == 3 && obj->objs[i]->done12)
                    obj_load_record((struct RecObj *)obj->objs[i], 0, 0, (void (*)(void *, s32))0, 0);
                break;
            case 2:
                if (obj->objs[i]->anim21 == 0)
                    obj_load_record((struct RecObj *)obj->objs[i], 3, 0, (void (*)(void *, s32))0, 0);
                break;
            case 3:
                obj->objX[i] -= 0x40;
                obj->objY[i] += 0x19;
                break;
            case 4:
                obj->objX[i] += 0x80;
                obj->objY[i] -= 0x33;
                break;
            case 5:
                break;
            case 6:
                switch (obj->objs[i]->anim21)
                {
                case 0:
                case 1:
                case 2:
                case 3:
                    obj_load_record((struct RecObj *)obj->objs[i], 4, 0, (void (*)(void *, s32))0, 0);
                    obj->objs[i]->mode12 = 1;
                    break;
                case 4:
                    if (!gUnk_03001008->flags.bits.on)
                        obj->objX[i] -= 0x80;
                    obj->objY[i] += 0x40;
                    if (obj->objY[i] > 0x77FF)
                        obj_release_slots((struct ObjNode *)obj->objs[i]);
                    break;
                }
                break;
            }
            break;
        case 3:
            switch (obj->objBusy[i])
            {
            case 0:
                obj->objX[i] -= 0x40;
                break;
            case 1:
                if (obj->objs[i]->anim21 == 3 && obj->objs[i]->done12)
                    obj_load_record((struct RecObj *)obj->objs[i], 0, 0, (void (*)(void *, s32))0, 0);
                break;
            case 2:
                if (obj->objs[i]->anim21 == 0)
                    obj_load_record((struct RecObj *)obj->objs[i], 3, 0, (void (*)(void *, s32))0, 0);
                break;
            case 3:
                obj->objX[i] -= 0x40;
                obj->objY[i] += 0x19;
                break;
            case 4:
                obj->objX[i] += 0x80;
                obj->objY[i] -= 0x33;
                break;
            case 5:
                switch (obj->objs[i]->anim21)
                {
                case 0:
                case 1:
                case 2:
                case 3:
                    obj_load_record((struct RecObj *)obj->objs[i], 4, 0, (void (*)(void *, s32))0, 0);
                    obj->objX[i] += 0x2F00;
                    break;
                case 4:
                    if (obj->objs[i]->done12)
                        obj_load_record((struct RecObj *)obj->objs[i], 5, 0, (void (*)(void *, s32))0, 0);
                    break;
                case 5:
                    obj->objY[i] += 0x100;
                    if (obj->objY[i] > 0x77FF)
                    {
                        obj_load_record((struct RecObj *)obj->objs[i], 6, 0, (void (*)(void *, s32))0, 0);
                        obj->objs[i]->mode12 = 2;
                    }
                    break;
                case 6:
                    obj->objX[i] += 0x80;
                    if (obj->objX[i] > 0xF7FF)
                        obj_release_slots((struct ObjNode *)obj->objs[i]);
                    break;
                }
                break;
            }
            break;
        case 4:
            obj->objX[i] += 0x80;
            break;
        case 5:
            obj->objX[i] += 0x80;
            break;
        case 6:
            obj->objX[i] += 0x80;
            break;
        case 7:
            obj->objX[i] += 0x80;
            break;
        case 8:
            if (obj->objY[i] <= 0x17FF)
                obj->objY[i] += 0x40;
            dy = -obj->unk25C;
            break;
        case 9:
        case 10:
            if (obj->objX[i] <= 0x7FF)
                obj->objX[i] += 0x40;
            dy = -obj->unk25C;
            break;
        case 11:
        case 12:
            if (obj->objX[i] > 0xE800)
                obj->objX[i] -= 0x40;
            dy = -obj->unk25C;
            break;
        case 15:
            obj->objX[i] += 0x80;
            if (obj->objBusy[i] == 1)
                obj->objX[i] += 0x100;
            break;
        case 16:
            obj->objX[i] += 0x80;
            break;
        case 21:
        case 22:
        case 23:
        case 24:
        case 25:
            obj->objX[i] += 0x80;
            break;
        case 26:
        case 27:
            obj->objX[i] += 0x80;
            break;
        case 28:
            switch (obj->objBusy[i])
            {
            case 0:
                obj->objX[i] += 0x80;
                break;
            case 1:
                obj->objX[i] += 0x80;
                if (obj->objs[i]->anim21 == 0)
                    obj_load_record((struct RecObj *)obj->objs[i], 1, 0, (void (*)(void *, s32))0, 0);
                else if (obj->objs[i]->anim21 == 1)
                {
                    if (obj->objs[i]->done12)
                        obj_load_record((struct RecObj *)obj->objs[i], 2, 0, (void (*)(void *, s32))0, 0);
                }
                else if (obj->objs[i]->anim21 == 2)
                    obj->objX[i] += 0x80;
                break;
            case 2:
                if (obj->objs[i]->anim21 == 2)
                    obj_load_record((struct RecObj *)obj->objs[i], 3, 0, (void (*)(void *, s32))0, 0);
                else if (obj->objs[i]->anim21 == 3 && obj->objs[i]->done12)
                {
                    obj_load_record((struct RecObj *)obj->objs[i], 4, 0, (void (*)(void *, s32))0, 0);
                    obj->objs[i]->blend11 = 1;
                    gBgRequestPtr->aBg0 = 0;
                    gBgRequestPtr->aBg1 = 0;
                    gBgRequestPtr->aBg2 = 0;
                    gBgRequestPtr->aBg3 = 0;
                    gBgRequestPtr->aObj = 0;
                    gBgRequestPtr->aBd = 0;
                    gBgRequestPtr->effect = 1;
                    gBgRequestPtr->bBg0 = 1;
                    gBgRequestPtr->bBg1 = 1;
                    gBgRequestPtr->bBg2 = 1;
                    gBgRequestPtr->bBg3 = 1;
                    gBgRequestPtr->bObj = 0;
                    gBgRequestPtr->bBd = 0;
                    gBgRequestPtr->eva = 0x10;
                    gBgRequestPtr->evb = 0;
                    obj->mode23 = 8;
                    obj->timer24 = obj->timerLen26 = 0x3C;
                }
                break;
            }
            break;
        case 39: case 40: case 41: case 42: case 43: case 44: case 45: case 46: case 47:
        case 48: case 49: case 50: case 51: case 52: case 53: case 54:
            dy = -obj->unk25C;
            break;
        case 55:
            break;
        case 29:
        case 31:
        case 33:
            obj->objX[i] += 0x100;
            break;
        case 30:
        case 32:
        case 34:
            obj->objX[i] += 0x100;
            break;
        case 35:
        case 36:
        case 37:
        case 38:
            if (obj->objs[i]->anim21 != 0)
            {
                if (obj->objs[i]->unk2C / 16 == 1)
                    set_slot_value(0xC6, -1);
                else if (obj->objs[i]->unk2C / 16 == gSlotBankTable[obj->objs[i]->anim21 - 1])
                    set_slot_value(0xC7, -1);
                if (obj->objs[i]->done12)
                    obj_load_record((struct RecObj *)obj->objs[i], 0, 0, (void (*)(void *, s32))0, 0);
            }
            dy = -obj->unk25C;
            break;
        case 17:
            obj->objX[i] += 0x80;
            if (obj->objBusy[i] == 1)
            {
                struct StatusSprite *s = obj->objs[i];

                if (s->anim21 == 0 || s->anim21 == 3)
                    obj_load_record((struct RecObj *)s, s->anim21 + 1, 0, (void (*)(void *, s32))0, 0);
                else if ((s->anim21 == 1 || s->anim21 == 4) && s->done12)
                    obj_load_record((struct RecObj *)s, s->anim21 + 1, 0, (void (*)(void *, s32))0, 0);
            }
            break;
        case 18:
        case 19:
        case 20:
            obj->objX[i] += 0x80;
            switch (obj->objBusy[i])
            {
            case 0:
                obj->objX[i] -= 0x100;
                break;
            case 1:
            {
                struct StatusSprite *s = obj->objs[i];
                u8 m = s->anim21 % 3u;

                if (m == 0)
                    obj_load_record((struct RecObj *)s, s->anim21 + 1, 0, (void (*)(void *, s32))0, 0);
                else if (m == 1)
                {
                    obj->objY[i] += 0x40;
                    if (s->done12)
                    {
                        obj_load_record((struct RecObj *)s, s->anim21 + 1, 0, (void (*)(void *, s32))0, 0);
                        obj->objs[i]->attrE = 0;
                    }
                }
                else if (m == 2)
                    obj->objX[i] += 0x100;
                break;
            }
            }
            break;
        case 13:
            switch (obj->objBusy[i])
            {
            case 1:
                break;
            case 0:
                obj->objX[i] -= 0x40;
                break;
            case 2:
                obj->objX[i] += 0x80;
                if (obj->objs[i]->anim21 == 0)
                    obj_load_record((struct RecObj *)obj->objs[i], 1, 0, (void (*)(void *, s32))0, 0);
                else if (obj->objs[i]->anim21 == 1 && obj->objs[i]->done12)
                    obj_load_record((struct RecObj *)obj->objs[i], 2, 0, (void (*)(void *, s32))0, 0);
                break;
            }
            break;
        case 14:
            switch (obj->objBusy[i])
            {
            case 0:
                obj->objX[i] += 0xC0;
                break;
            case 1:
                if (obj->objs[i]->anim21 == 0)
                    obj_load_record((struct RecObj *)obj->objs[i], 1, 0, (void (*)(void *, s32))0, 0);
                if (obj->objs[i]->anim21 == 1 && obj->objs[i]->done12)
                    obj_load_record((struct RecObj *)obj->objs[i], 2, 0, (void (*)(void *, s32))0, 0);
                break;
            case 2:
                if (obj->objs[i]->anim21 == 2)
                    obj_load_record((struct RecObj *)obj->objs[i], 3, 0, (void (*)(void *, s32))0, 0);
                if (obj->objs[i]->anim21 == 3 && obj->objs[i]->done12)
                    obj_load_record((struct RecObj *)obj->objs[i], 0, 0, (void (*)(void *, s32))0, 0);
                break;
            case 3:
                obj->objX[i] += 0x80;
                if (obj->objs[i]->anim21 == 0)
                    obj_load_record((struct RecObj *)obj->objs[i], 4, 0, (void (*)(void *, s32))0, 0);
                break;
            }
            break;
        }
        obj->objs[i]->x = (obj->objX[i] + dx) / 256;
        obj->objs[i]->y = (obj->objY[i] + dy) / 256;
    }
}

struct GaugeGroup
{
    u8 y;
    u8 x;
    u8 count;
    u8 filler3;
};

struct GaugeCtx
{
    u8 filler0[0x14];
    u8 *view;
};
extern u16 gUnk_02000014;
extern u16 gUnk_02000018;
extern u8 gUnk_083C9D16[];

/* Turns the gauge bars into sprites for this frame: every gauge slot with frames left gets one
 * sprite (position from the slot, frame from the countdown), the list is sorted and emitted to OAM,
 * and the OAM position is kept in gSys. */
void gauge_oam_fill(struct GaugeCtx *ctx)
{
    u8 *view = ctx->view;
    struct Sys *sys;
    u32 oamPos;
    struct ObjLists *list;
    struct GaugeGroup *group;
    struct OamNode *sprite;
    s32 i;

    obj_list_pass_0a8c();
    sys = &gSys;
    oamPos = *(u32 *)&sys->oamCur;
    group = (struct GaugeGroup *)(view + 0x30C);
    list = &gUnk_0203FFB8;
    sprite = list->oamCur;
    for (i = 0; i < 48; i++, group++)
    {
        if (group->count != 0)
        {
            group->count--;
            sprite->attr0 = group->x;
            sprite->attr1 = group->y;
            sprite->attr2 = (0x16 - (u8)(group->count / 6)) | 0x1000;
            sprite->attr3 = 0;
            sprite->key = 1;
            sprite = sprite->next;
        }
    }
    list->oamCur = sprite;
    gUnk_03000D48(gUnk_0203FFB8.root, (u8 *)gUnk_0203FFB8.root + 0xA14);
    oamPos = gUnk_03000D4C(gUnk_0203FFB8.root, oamPos);
    sys = &gSys;
    *(u32 *)&sys->oamCur = oamPos;
}

/* HBlank interrupt of the status screen: advances the screen's scroll bands (when its flags say so),
   fills the per-scanline BG1/BG2 offsets for all 160 lines in gUnk_03001008->lines, and starts the
   HBlank DMA that writes them to the BG registers. */
void status_hblank_scroll_irq(void)
{
    u8 scanline;
    s32 band;
    u16 *row;
    u16 bg1Hofs;
    u16 bg2Hofs;
    u16 bandScroll;
    s16 bandEnd;
    vu32 *dma;

    /* gUnk_0300100E == 0 runs the slide: the counter at gUnk_0300100C moves 0x80 per frame,
     * and gUnk_02000012 (BG Y) follows its high byte. */
    if (gUnk_0300100E == 0)
    {
        *(vu16 *)&gUnk_0300100C += 0x80;
        gUnk_02000012 = (*(vu16 *)&gUnk_0300100C >> 8) - 0x90;
    }
    REG_DMA0CNT_H = 0;
    if (gUnk_03001008->flags.byte & 1)
    {
        if (!(gUnk_03001008->flags.byte & 2))
        {
            gUnk_03001008->scroll[0] -= 0x40;
            gUnk_03001008->scroll[1] -= 0x20;
        }
        else
        {
            gUnk_03001008->scroll[0] -= 0x80;
            gUnk_03001008->scroll[1] -= 0x40;
            gUnk_03001008->scroll[2] -= 0x80;
            gUnk_03001008->scroll[3] -= 0x100;
        }
    }
    scanline = 0;
    row = gUnk_03001008->lines[0];
    for (band = 0; band < 4; band++)
    {
        bandScroll = gUnk_03001008->scroll[band] / 256;
        bg1Hofs = !(gUnk_03001008->flags.byte & 4) ? gUnk_02000014 : bandScroll;
        bg2Hofs = !(gUnk_03001008->flags.byte & 0x18) ? gUnk_02000018 : bandScroll;
        bandEnd = (gUnk_083C9D16 + 1)[band] - gUnk_03001008->top;
        for (; scanline <= bandEnd; scanline++, row += 4)
        {
            row[0] = bg1Hofs;
            row[1] = gUnk_02000016;
            row[2] = bg2Hofs;
            row[3] = gUnk_0200001A;
        }
    }
    for (; scanline < 160; scanline++, row += 4)
    {
        row[0] = gUnk_02000014;
        row[1] = gUnk_02000016;
        row[2] = gUnk_02000018;
        row[3] = gUnk_0200001A;
    }
    REG_BG1HOFS = gUnk_03001008->lines[0][0];
    REG_BG1VOFS = gUnk_03001008->lines[0][1];
    REG_BG2HOFS = gUnk_03001008->lines[0][2];
    REG_BG2VOFS = gUnk_03001008->lines[0][3];
    dma = &REG_DMA0SAD;
    dma[0] = (u32)gUnk_03001008->lines[1];
    dma[1] = (u32)&REG_BG1HOFS;
    dma[2] = 0xA6600002;
}

struct StatusChild
{
    u8 filler0[0x18];
    const u8 *classData;
};




/* Destructor of the status screen task: clears its class, runs the pending callbacks, frees the
 * buffers and child objects it owns (the menu, map loader and child task when set), then removes
 * the task itself with taskKind. */
void destroy_status_obj(struct StatusObj *obj, u32 taskKind)
{
    obj->classData = gClassStatusObj;
    run_pending_obj_callbacks();
    heap_free_b(obj->driver);
    heap_free_b(obj->small);
    if (obj->gfx != 0)
    {
        heap_free_a(obj->gfx);
    }
    heap_free_b(gUnk_03001008);
    if (obj->menu != 0)
    {
        menu_obj_free(obj->menu, 3);
    }
    if (obj->map != 0)
    {
        destroy_map_obj_loader(obj->map, 3);
    }
    if (obj->ptr2C0 != 0)
    {
        task_remove(obj->ptr2C0, 3);
    }
    task_remove((struct ListNode *)obj, taskKind);
}

/* Inserts obj as a task in slot `slot`, sets its class to the status-child class (gClassStatusChild) and
 * returns it. */
struct StatusChild *init_status_child(struct StatusChild *obj, u8 slot, u8 *data)
{
    task_insert((struct ListNode *)obj, slot, data);
    obj->classData = gClassStatusChild;
    return obj;
}
