/* agbcc: -fno-builtin */
/* Cursor and reel state machines of the list and character menus, and the save window's
 * sprites. */

#include "global.h"
#include "struct/sprite_rec.h"
#include "struct/menu_keys.h"
#include "struct/menu_parent.h"
#include "struct/item_entry.h"
#include "struct/obj_list.h"
#include "struct/bits12.h"
#include "struct/bits1_f.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "menu/char_menu.h"
#include "menu/menu_cursor.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "scene/script_owner.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "system/link_window.h"
#include "menu/item_use.h"
#include "scene/sprite_nodes.h"
#include "system/mt19937.h"
#include "agb/libagbsyscall.h"

struct WindowObj;

struct WindowChild
{
    u8 filler0[0x14];
    struct WindowObj *unk14;
    const void *cls18;
};

struct WindowGfx
{
    u8 filler0[0x1C];
    s16 busy1C;
    u8 filler1E[0x68 - 0x1E];
    void *p68;
    u8 filler6C[0x70 - 0x6C];
    void *p70;
    u8 filler74[0x78 - 0x74];
    void *p78;
};

struct WindowObj
{
    u8 state;
    u8 filler1[0x14 - 0x1];
    struct MenuParent *parent14;
    const void *cls18;
    struct WindowChild *child1C;
    void *menu20;
    void *owner24;
    struct WindowGfx *sub28;
    void *buf2C;
    struct SpriteRec *sprite30;
    struct SpriteRec *sprite34;
    struct SpriteRec *sprite38;
    struct PageSprite *page3C;
    void *icon40;
    u8 filler44[0x4C - 0x44];
    u32 words4C[2];
    u32 unk54;
    u32 words58[4];
    u32 words68[7];
    void *ptr84;
    struct WindowSlide *slide88;
    u8 list8C[26]; /* build_menu_list buffers */
    u8 kindA6[56]; /* kind of each entry (index into gSymbolTable) */
    u8 textDE[46]; /* char_menu_cell rows, picked by b19E bits 0-6 */
    u8 text10C[44];
    u8 text138[12];
    u8 filler144[0x14A - 0x144];
    u8 slideMax14A;
    u8 slideStep14B;
    u8 slideMin14C;
    u8 b14D;
    u8 b14E;
    u8 state14F;
    u8 unk150;
    u8 flags151;
    u8 redraw152;
    u8 redraw153;
    u8 byte154;
    u8 b155;
    u8 sub156;
    u8 filler157[0x164 - 0x157];
    u16 unk164;
    u8 filler166;
    u8 unk167;
    u8 b168;
    u8 filler169[0x16C - 0x169];
    s32 size16C; /* size of the unpacked graphics in p174 */
    u8 filler170[0x178 - 0x170];
    s32 size178;
    u16 vram17C;
    u16 blend17E;
    struct MenuKeys *keys180;
    u16 shadow184; /* enabled keys before the window opened */
    u8 unk186; /* key repeat delay before the window opened */
    u8 unk187; /* key repeat rate before the window opened */
    u8 b188;
    u8 cursor189;
    u8 count18A;
    u8 symbol18B[3]; /* entry of each place (index into list8C), bit 7: chosen */
    u8 row18E[3]; /* cursor row of each place */
    u8 count191[3]; /* entries of each place */
    u8 place194; /* place under the cursor */
    u8 filler195;
    u8 mark196; /* target of the chosen entry (0xFD both bros, 0xFF none) */
    u8 rebuild197; /* the icon sprite has to be set up again */
    u8 mode198; /* 0 rolling, 1 stopped, 2 holding */
    u8 pick199; /* stat picked by the reel (0xFF: none) */
    u8 pickPrev19A;
    u8 timer19B;
    u8 filler19C[0x19E - 0x19C];
    u8 sel19E; /* category (bits 0-6), bit 7: the category is entered */
    u8 side19F; /* page side */
    u8 mode1A0; /* 0 browse, 1 switch page side, 2 open */
    u8 counts1A1[3]; /* rows of each category */
    u8 row1A4;
    u8 column1A5;
    u8 b1A6;
    u8 filler1A7;
    s32 path1A8; /* poll_spline_path outputs */
    s32 path1AC;
    s16 anim1B0[6];
    u8 b1BC;
    u8 b1BD;
    u8 b1BE;
    u8 area1BF[2]; /* area ids of the two map labels */
    u8 labelWidth[2]; /* pixel width of each label, rounded up */
    u8 labelX1C3[2];
    u8 labelY1C5[2];
    u8 filler1C7;
    u16 h1C8[12];
    void *screenGfx[11];
    u8 filler20C[0x220 - 0x20C];
    void *ptr220;
    u8 filler224[0x258 - 0x224];
    void *labelGfx[2]; /* rendered label tiles, 0x20-aligned inside */
};

struct MenuHead
{
    u8 filler0[0x34];
    u16 unk34;
    u8 filler36[0x4A - 0x36];
    u16 unk4A;
};

struct SpriteRecFlags
{
    u8 filler0[0x12];
    u8 low : 4;
    u8 bit4 : 1;
    u8 high : 3;
};

struct SpriteRecBits
{
    u8 filler0[0x12];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 rest : 4;
};
extern u8 *gUnk_03000FC0;

extern u16 gUnk_02000048; /* WININ shadow, then WINOUT */

static inline u8 menu_cancel(u32 se)
{
    set_slot_value(se, -1);
    return 2;
}

/*
 * Runs one frame of the screen-helper window. While a menu is opening or closing (sub156) it waits for the
 * menu to finish. Otherwise it runs the window's state: 0 is the cursor menu (returns 2 when the menu is
 * closed), 1 is the reel, 2 scrolls the text along its spline path and then loads the record and the first
 * text row, 3 and 4 hand off to the sprite helpers. Returns 2 when the window is done.
 */
u8 screen_helpers_obj_state_step(struct WindowObj *obj)
{
    struct MenuHead *menu;

    if (obj->sub156 != 0)
    {
        menu = obj->menu20;
        if (menu->unk34 - menu->unk4A == 5)
        {
            display_save_frame_count((struct MenuTable *)menu);
            obj->sub156 = 2;
        }
        if (obj->sub156 == 2)
        {
            if (obj->state14F <= 4)
            {
                display_run_update(obj->menu20, 1);
                obj->sub156 = 3;
            }
        }
        else if (obj->sub156 == 3)
        {
            if ((u8)display_fade_running(obj->menu20) == 0)
            {
                obj->sub156 = 0;
                if (obj->state14F == 1 && obj->place194 == 1)
                    sprite_update_cd0(obj->icon40);
            }
        }
        return 0;
    }
    if (obj->flags151 != 0xFF && (u8)state_mode(obj->owner24) == 0)
    {
        clear_slot_marks(obj->owner24);
        return 2;
    }
    switch (obj->state14F)
    {
    case 0:
        if (menu_cursor_state0(obj) == 2)
            return 2;
        break;
    case 1:
        menu_reel_state1(obj);
        break;
    case 2:
        if (obj->b1A6 == 1)
        {
            if (poll_spline_path(obj->buf2C, &obj->path1A8, &obj->path1AC) == 0)
            {
                u8 *rows[3];
                u32 row;

                rows[0] = obj->textDE;
                rows[1] = obj->text10C;
                rows[2] = obj->text138;
                obj_load_record(obj->ptr84, 6, -1, 0, 0);
                sprite_update_cd0(obj->ptr84);
                ((struct SpriteRecBits *)obj->ptr84)->mode = 2;
                row = obj->sel19E & 0x7F;
                char_menu_cell(row, rows[row][obj->row1A4], obj->side19F, 0);
                obj->b1A6 = 2;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
                set_slot_value(0x67, -1);
            }
        }
        else if (obj->b1A6 == 2)
        {
            if (((struct SpriteRec *)obj->ptr84)->bits12 & 8)
                obj->b1A6 = 0;
        }
        else
        {
            char_menu_cursor_step(obj);
        }
        break;
    case 3:
        obj_sprite_state_step((u8 *)obj);
        break;
    case 4:
        obj_sprite_refresh((u8 *)obj);
        break;
    }
    return 0;
}
/* Menu cursor, state 0: the up and down keys move the cursor over the list and slide its marker
   sprites to the new row; A opens the chosen entry (its screen's tiles are loaded and its state is
   set), B returns 2, and the last check returns menu_cancel's result. */
u8 menu_cursor_state0(struct WindowObj *obj)
{
    struct MenuKeys *menuKeys = obj->keys180;

    if (menuKeys->repeatKeys6 & 0x40)
    {
        if (obj->cursor189 == 0)
            obj->cursor189 = obj->count18A - 1;
        else
            obj->cursor189--;
        set_slot_value(0x5F, -1);
        obj->redraw152 = 1;
        obj->sprite30->y = obj->cursor189 * 24 - (obj->count18A * 8 - 0x46);
        obj->sprite34->y = obj->cursor189 * 24 - (obj->count18A * 8 - 0x46);
        if (!test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) && obj->cursor189 == obj->count18A)
            obj_load_record((struct RecObj *)obj->sprite34, obj->cursor189 + 2, 0, (void (*)(void *, s32))0, 0);
        else
            obj_load_record((struct RecObj *)obj->sprite34, obj->cursor189 + 1, 0, (void (*)(void *, s32))0, 0);
    }
    else if (menuKeys->repeatKeys6 & 0x80)
    {
        if (obj->cursor189 == obj->count18A - 1)
            obj->cursor189 = 0;
        else
            obj->cursor189++;
        set_slot_value(0x5F, -1);
        obj->redraw152 = 1;
        obj->sprite30->y = obj->cursor189 * 24 - (obj->count18A * 8 - 0x46);
        obj->sprite34->y = obj->cursor189 * 24 - (obj->count18A * 8 - 0x46);
        if (!test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) && obj->cursor189 == obj->count18A)
            obj_load_record((struct RecObj *)obj->sprite34, obj->cursor189 + 2, 0, (void (*)(void *, s32))0, 0);
        else
            obj_load_record((struct RecObj *)obj->sprite34, obj->cursor189 + 1, 0, (void (*)(void *, s32))0, 0);
    }
    else if (menuKeys->newKeys2 & 1)
    {
        if (obj->cursor189 == 0 && (*(u32 *)&obj->row18E[2] & 0xFFFFFF00)) /* any menu list non-empty */
        {
            display_start_fade(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 6;
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[0], (void *)(obj->vram17C + 0x06000000), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[1], (void *)(obj->vram17C + 0x06000800), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[2], (void *)(obj->vram17C + 0x06001000), 0x800);
            obj->blend17E = 0x3C40;
            gUnk_02000048 = 0x1B;
            obj->byte154 = 1;
            obj->slide88->state = 1;
            obj->slide88->layers[0].tile = obj->vram17C;
            obj->slide88->layers[0].on = 1;
            obj->slide88->layers[0].x = 0xFF78;
            obj->slide88->layers[0].dx = 0xF0;
            obj->slide88->layers[0].y = 0xFFB0;
            obj->slide88->layers[0].dy = 9;
            obj->slide88->layers[0].unkD = 1;
            obj->slide88->layers[1].tile = obj->vram17C + 0x1000;
            obj->slide88->layers[1].on = 1;
            obj->slide88->layers[1].x = 0;
            obj->slide88->layers[1].dx = 2;
            obj->slide88->layers[1].y = 0x50;
            obj->slide88->layers[1].dy = 0xFA;
            obj->slide88->layers[1].unkD = 0;
            obj->redraw152 = 3;
            obj->unk164 = 1;
            obj->unk167 = 0;
            obj_load_record((struct RecObj *)obj->sprite34, obj->cursor189 + 1, 0, (void (*)(void *, s32))0, 0);
            ((struct SpriteRecFlags *)obj->sprite34)->bit4 = 1;
            set_slot_value(0x60, -1);
            obj->slideMax14A = obj->sprite34->y;
            obj->slideStep14B = (obj->sprite34->y + 16) / 16;
            obj->slideMin14C = 0xF0;
        }
        else if (obj->cursor189 == 1)
        {
            display_start_fade(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 8;
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[7], (void *)(obj->vram17C + 0x06000000), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[8], (void *)(obj->vram17C + 0x06000800), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[9], (void *)(obj->vram17C + 0x06001000), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[10], (void *)(obj->vram17C + 0x06001800), 0x800);
            obj->h1C8[3] = obj->vram17C;
            obj->h1C8[4] = obj->vram17C + 0x800;
            obj->h1C8[5] = obj->vram17C + 0x1000;
            obj->h1C8[6] = obj->vram17C + 0x1800;
            obj->blend17E = 0x3C40;
            gUnk_02000048 = 0x1B;
            obj->byte154 = 1;
            obj->slide88->state = 1;
            obj->slide88->layers[0].tile = obj->h1C8[obj->side19F + 3];
            obj->slide88->layers[0].on = 1;
            obj->slide88->layers[0].x = 0xFF78;
            obj->slide88->layers[0].dx = 0xF0;
            obj->slide88->layers[0].y = 0xFF60;
            obj->slide88->layers[0].dy = 0x14;
            obj->slide88->layers[0].unkD = 1;
            obj->slide88->layers[1].tile = obj->h1C8[6];
            obj->slide88->layers[1].on = 1;
            obj->slide88->layers[1].x = 0;
            obj->slide88->layers[1].dx = 2;
            obj->slide88->layers[1].y = 0x50;
            obj->slide88->layers[1].dy = 0xF8;
            obj->slide88->layers[1].unkD = 0;
            obj->redraw152 = 3;
            obj->unk164 = 1;
            obj->unk167 = 0;
            obj_load_record((struct RecObj *)obj->sprite34, obj->cursor189 + 1, 0, (void (*)(void *, s32))0, 0);
            ((struct SpriteRecFlags *)obj->sprite34)->bit4 = 1;
            set_slot_value(0x60, -1);
            obj->slideMax14A = obj->sprite34->y;
            obj->slideStep14B = (obj->sprite34->y + 16) / 16;
            obj->slideMin14C = 0xF0;
        }
        else if (obj->cursor189 == 2)
        {
            display_start_fade(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 10;
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[3], (void *)(obj->vram17C + 0x06000000), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[4], (void *)(obj->vram17C + 0x06000800), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[5], (void *)(obj->vram17C + 0x06001000), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->screenGfx[6], (void *)(obj->vram17C + 0x06001800), 0x800);
            obj->h1C8[3] = obj->vram17C;
            obj->h1C8[4] = obj->vram17C + 0x800;
            obj->h1C8[5] = obj->vram17C + 0x1000;
            obj->h1C8[6] = obj->vram17C + 0x1800;
            obj->blend17E = 0x3C40;
            gUnk_02000048 = 0x19;
            obj->byte154 = 1;
            obj->slide88->state = 1;
            obj->slide88->layers[0].tile = obj->h1C8[obj->b1BC * 2 + 4];
            obj->slide88->layers[0].on = 1;
            obj->slide88->layers[0].x = 0xFF88;
            obj->slide88->layers[0].dx = 0xF1;
            obj->slide88->layers[0].y = 0xFF60;
            obj->slide88->layers[0].dy = 0x14;
            obj->slide88->layers[0].unkD = 1;
            obj->slide88->layers[1].tile = obj->h1C8[obj->b1BC * 2 + 3];
            obj->slide88->layers[1].on = 1;
            obj->slide88->layers[1].x = 0;
            obj->slide88->layers[1].dx = 8;
            obj->slide88->layers[1].y = 0xFF60;
            obj->slide88->layers[1].dy = 0x14;
            obj->slide88->layers[1].unkD = 0;
            obj->redraw152 = 3;
            obj->unk164 = 1;
            obj->unk167 = 0;
            obj_load_record((struct RecObj *)obj->sprite34, obj->cursor189 + 1, 0, (void (*)(void *, s32))0, 0);
            ((struct SpriteRecFlags *)obj->sprite34)->bit4 = 1;
            set_slot_value(0x60, -1);
            obj->slideMax14A = obj->sprite34->y;
            obj->slideStep14B = (obj->sprite34->y + 16) / 16;
            obj->slideMin14C = 0xF0;
        }
        else if (obj->cursor189 == obj->count18A - 1 && test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225))
        {
            display_start_fade(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 12;
            dma_copy_or_queue(obj->sub28->p70, (void *)0x06008000, 0x6000, 0x20, 0);
            dma_copy_or_queue(obj->sub28->p68, (void *)0x0600E000, 0x1800, 0x20, 0);
                if (obj->labelGfx[0] != NULL)
        cpu_fast_set((void *)(((u32)obj->labelGfx[0] + 0x1F) & ~0x1F), (void *)(0x06018000 - obj->labelWidth[0] * 8), obj->labelWidth[0] * 2);
    if (obj->labelGfx[1] != NULL)
        cpu_fast_set((void *)(((u32)obj->labelGfx[1] + 0x1F) & ~0x1F), (void *)(0x06018000 - obj->labelWidth[0] * 8 - obj->labelWidth[1] * 8), obj->labelWidth[1] * 2);
            obj->blend17E = 0x3C40;
            obj->byte154 = 1;
            obj->slide88->state = 1;
            obj->slide88->layers[0].tile = 0xF600;
            obj->slide88->layers[0].on = 1;
            obj->slide88->layers[0].x = 0xFF88;
            obj->slide88->layers[0].dx = 0xF1;
            obj->slide88->layers[0].y = 0xA0;
            obj->slide88->layers[0].dy = 0xEC;
            obj->slide88->layers[0].unkD = 1;
            obj->slide88->layers[1].tile = 0xE800;
            obj->slide88->layers[1].on = 1;
            obj->slide88->layers[1].x = 0;
            obj->slide88->layers[1].dx = 8;
            obj->slide88->layers[1].y = 0xA0;
            obj->slide88->layers[1].dy = 0xEC;
            obj->slide88->layers[1].unkD = 0;
            if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
            {
                obj->slide88->layers[2].tile = 0xE000;
                obj->slide88->layers[2].on = 1;
                obj->slide88->layers[2].x = 0;
                obj->slide88->layers[2].dx = 8;
                obj->slide88->layers[2].y = 0xA0;
                obj->slide88->layers[2].dy = 0xEC;
                obj->slide88->layers[2].unkD = 0;
            }
            gUnk_02000048 = 0x18;
            obj->unk164 = 1;
            obj->unk167 = 0;
            obj_load_record((struct RecObj *)obj->sprite34, obj->cursor189 + 1, 0, (void (*)(void *, s32))0, 0);
            ((struct SpriteRecFlags *)obj->sprite34)->bit4 = 1;
            set_slot_value(0x60, -1);
            obj->slideMax14A = obj->sprite34->y;
            obj->slideStep14B = (obj->sprite34->y + 16) / 16;
            obj->slideMin14C = 0xF0;
        }
        else
        {
            set_slot_value(0x50, -1);
        }
    }
    else if (menuKeys->newKeys2 & 2)
    {
        set_slot_value(0x61, -1);
        return 2;
    }
    else if (*(u32 *)menuKeys == 0x40004)
    {
        return menu_cancel(0x61);
    }
    return 0;
}

/* The page sprite of the character menu */
struct PageSprite
{
    u8 filler0[0x12];
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    s8 b20;
    u8 filler21[0x23 - 0x21];
    u8 b23;
};

struct PageSpriteBits
{
    u8 filler0[0x12];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 rest : 4;
};

/* A bro's record in gParty (0x3C bytes) */
struct PartyStats
{
    u8 filler0[0xE];
    u16 hp;
    u16 stat10;
    u8 filler12[0x16 - 0x12];
    u16 stat16;
    u8 filler18[0x1A - 0x18];
    u16 stat1A;
    u8 filler1C[0x1E - 0x1C];
    u16 stat1E;
    u8 filler20[0x22 - 0x20];
    u16 stat22;
    u8 filler24[0x26 - 0x24];
    u16 stat26;
    u8 filler28[0x3C - 0x28];
};

/* The two marker images (one per bro) */
struct IconPair
{
    u32 image[2];
};

/* The records of the two bros */
struct Party
{
    struct PartyStats bro[2];
};

extern struct Party *gParty;
extern const struct ItemEntry gItemTable[];
extern const struct SymbolEntry gSymbolTable[];
extern const struct IconPair gIconPtrs;
extern u16 gUnk_0200000A;  /* BG1CNT shadow */
extern u16 gUnk_0200000C;  /* BG2CNT shadow */

struct ObjNode;
void sprite_update_cd0(struct ObjNode *obj);
void obj_release_slots(struct ObjNode *obj);
void setup_obj_10bc(struct ObjNode *obj, u32 bank, u32 index, u32 withSize, s32 tiles, s32 unused, s32 size, s32 index2);

/* Reads one of the game flags of the save block */
#define menu_flag(id) test_flag(gUnk_03000FC0 + 0x38C, 0, id)

/* Puts the cursor on the current category; the flags 0x220 and 0x222 decide which categories exist. */
#define place_category(obj) \
    ((obj)->sprite30->y = 0x2C - ((u8)menu_flag(0x220) << 4) - ((u8)menu_flag(0x222) << 3) + (obj)->sel19E * (0x20 - ((u8)menu_flag(0x222) << 3)))

/* After the entries of the current place were collected again: clamps the chosen entry and the
 * cursor row to the new count (oldCount is the count before). */
#define REEL_FIX_COUNTS(obj, oldCount)                                                          \
    {                                                                                           \
        if ((obj)->count191[(obj)->place194] == 0)                                              \
        {                                                                                       \
            (obj)->symbol18B[(obj)->place194] &= 0x7F;                                          \
            obj_release_slots((struct ObjNode *)(obj)->sprite30);                                                 \
        }                                                                                       \
        else if ((oldCount) == 7 && (obj)->count191[(obj)->place194] == 6)                      \
        {                                                                                       \
            (obj)->symbol18B[(obj)->place194] = 0;                                              \
            (obj)->row18E[(obj)->place194] = 0;                                                 \
        }                                                                                       \
        else                                                                                    \
        {                                                                                       \
            (obj)->symbol18B[(obj)->place194] &= 0x7F;                                          \
            if ((obj)->count191[(obj)->place194] - 1 < (obj)->symbol18B[(obj)->place194])       \
            {                                                                                   \
                (obj)->symbol18B[(obj)->place194] = (obj)->count191[(obj)->place194] - 1;       \
                if ((obj)->count191[(obj)->place194] - 1 <= 5                                   \
                    && (obj)->symbol18B[(obj)->place194] < (obj)->row18E[(obj)->place194])      \
                    (obj)->row18E[(obj)->place194] = (obj)->symbol18B[(obj)->place194];         \
            }                                                                                   \
        }                                                                                       \
    }

/* Puts the marker on the cursor row of the current place */
static inline void reel_place_marker(struct WindowObj *obj)
{
    obj->sprite30->x = 0x4E;
    obj->sprite30->y = obj->row18E[obj->place194] * 11 + 12;
}

/* Shows the marker again if the current place has entries, then puts it on the cursor row */
static inline void reel_show_marker(struct WindowObj *obj)
{
    if (obj->count191[obj->place194] != 0)
        sprite_update_cd0((struct ObjNode *)obj->sprite30);
    obj->sprite30->x = 0x4E;
    obj->sprite30->y = obj->row18E[obj->place194] * 11 + 12;
}

/* BG2 control value of place 0 for the entry kinds 4 to 9, which use the second tile block */
static inline u16 reel_bg_scroll(struct WindowObj *obj)
{
    return ((((obj->vram17C + 0x800) / 0x800) & 0x1F) << 8) | 2;
}

/* The same marker placement, written out where the place address is shared with the code around it */
#define PLACE_MARKER(obj)                                                   \
    {                                                                       \
        (obj)->sprite30->x = 0x4E;                                          \
        (obj)->sprite30->y = (obj)->row18E[(obj)->place194] * 11 + 12;      \
    }

/* The kind of the entry chosen in the current place */
#define REEL_ITEM_KIND(obj) (gItemTable[(obj)->list8C[(obj)->symbol18B[(obj)->place194] & 0x7F]].kind)

/* After the entry of a place changed: redraws its marker, background or icon */
#define REEL_ENTRY_CHANGED(obj, oldSprite)                                                        \
    {                                                                                             \
        if ((obj)->count191[(obj)->place194] != 1)                                                \
            set_slot_value(0x5F, -1);                                                             \
        PLACE_MARKER(obj);                                                                        \
        if ((obj)->place194 == 0)                                                                 \
        {                                                                                         \
            if ((u8)(REEL_ITEM_KIND(obj) - 4) <= 5)                                               \
                gUnk_0200000C = reel_bg_scroll(obj);                                              \
            else                                                                                  \
                gUnk_0200000C = (((obj)->vram17C / 0x800) << 8) | 2;                              \
        }                                                                                         \
        else if ((obj)->place194 == 1)                                                            \
        {                                                                                         \
            if ((oldSprite) != gSymbolTable[(obj)->kindA6[(obj)->symbol18B[(obj)->place194]]].sprite) \
            {                                                                                     \
                (obj)->rebuild197 = 1;                                                            \
            }                                                                                     \
            else                                                                                  \
            {                                                                                     \
                obj_load_record((obj)->icon40,                                                    \
                                gSymbolTable[(obj)->kindA6[(obj)->symbol18B[(obj)->place194]]].record, \
                                -1, 0, 0);                                                        \
                sprite_update_cd0((obj)->icon40);                                                 \
            }                                                                                     \
        }                                                                                         \
        (obj)->redraw152 = 1;                                                                     \
        (obj)->redraw153 = 1;                                                                     \
        (obj)->mode198 = 0;                                                                       \
    }

/* After L or R switched the place: shows its marker, icon and background */
#define REEL_PLACE_CHANGED(obj)                                                                   \
    {                                                                                             \
        u8 kind_;                                                                                 \
                                                                                                  \
        if ((obj)->count191[(obj)->place194] == 0)                                                \
            obj_release_slots((struct ObjNode *)(obj)->sprite30);                                                   \
        else                                                                                      \
            sprite_update_cd0((struct ObjNode *)(obj)->sprite30);                                                   \
        if ((obj)->place194 == 1)                                                                 \
            sprite_update_cd0((obj)->icon40);                                                     \
        else if ((obj)->place194 == 0 && (kind_ = REEL_ITEM_KIND(obj)) > 3 && kind_ <= 9)         \
            gUnk_0200000C = reel_bg_scroll(obj);                                                  \
        else                                                                                      \
            gUnk_0200000C = (((obj)->vram17C / 0x800) << 8) | 2;                                  \
        set_slot_value(0x5F, -1);                                                                 \
        PLACE_MARKER(obj);                                                                        \
        (obj)->redraw152 = 1;                                                                     \
        (obj)->redraw153 = 1;                                                                     \
        (obj)->mode198 = 0;                                                                       \
    }

/* State 1 of the character menu: the reel of the three places (entry, row and count each). Mode 0
 * rolls a random stat every sixth frame; mode 2 waits 60 frames, then uses the chosen entry and
 * collects the entries again. Then the keys move the cursor, choose entries and targets, switch
 * places with L and R, or close the menu with B (returns 2 then, otherwise 0). */
u8 menu_reel_state1(struct WindowObj *obj)
{
    struct MenuParent *parent;
    struct IconPair icons;
    u8 mode;
    u8 place;
    u8 count;
    u32 pressed;
    u32 result;
    u32 aPlace; /* place under the cursor when A is pressed (0 in that path) */
    u8 done;

    parent = obj->parent14;
    icons = gIconPtrs;
    mode = obj->mode198;
    if (mode == 0)
    {
        if ((u8)(++obj->timer19B % 6) == 0)
        {
            obj->pickPrev19A = obj->pick199;
            obj->pick199 = mt19937_next() % 6;
            if (obj->pick199 == obj->pickPrev19A)
            {
                if (++obj->pick199 > 5)
                    obj->pick199 = mode;
            }
        }
    }
    else if (mode == 2)
    {
        u8 oldCount;

        if (++obj->timer19B <= 60)
            goto end;
        oldCount = obj->count191[obj->place194];
        text_slot_set(obj->list8C[obj->symbol18B[obj->place194] & 0x7F], obj->mark196, obj->pick199);
        obj->mark196 = 0;
        obj->count191[obj->place194] = build_menu_list(obj->list8C, 3, 0);
        REEL_FIX_COUNTS(obj, oldCount);
        obj_load_record((struct RecObj *)obj->sprite30, 0, 0, (void (*)(void *, s32))0, 0);
        reel_show_marker(obj);
        set_slot_value(0x67, -1);
        obj->redraw152 = 1;
        obj->redraw153 = 1;
        obj->mode198 = 1;
        obj->timer19B = 0;
        goto end;
    }

    /* the icon sprite of place 1 is set up again once the redraw is done */
    if (obj->rebuild197 != 0 && (done = obj->redraw152) == 0)
    {
        setup_obj_10bc(obj->icon40, 7, gSymbolTable[obj->kindA6[obj->symbol18B[obj->place194]]].sprite, 1, -1, -1, -1, -1);
        obj_load_record(obj->icon40, gSymbolTable[obj->kindA6[obj->symbol18B[obj->place194]]].record, -1, 0, done);
        sprite_update_cd0(obj->icon40);
        obj->rebuild197 = done;
        goto end;
    }

    if (obj->symbol18B[obj->place194] & 0x80)
    {
        /* an entry is chosen: R and L pick the target, A uses it, B takes the choice back */
        if ((obj->keys180->newKeys2 & 0x20) && obj->mark196 != 0xFD)
        {
            if (obj->mark196 == 1)
                goto end;
            obj->mark196 = 1;
            set_slot_value(0x5F, -1);
            obj->sprite30->x = icons.image[obj->mark196];
            obj->sprite30->y = 0x5D;
            goto end;
        }
        if ((obj->keys180->newKeys2 & 0x10) && obj->mark196 != 0xFD)
        {
            if (obj->mark196 == 0)
                goto end;
            obj->mark196 = 0;
            set_slot_value(0x5F, -1);
            obj->sprite30->x = icons.image[obj->mark196];
            obj->sprite30->y = 0x5D;
            goto end;
        }
        pressed = obj->keys180->newKeys2 & 1;
        if (pressed)
        {
            u16 stats[6] = {
                gParty->bro[obj->mark196].stat10, gParty->bro[obj->mark196].stat1E,
                gParty->bro[obj->mark196].stat26, gParty->bro[obj->mark196].stat16,
                gParty->bro[obj->mark196].stat1A, gParty->bro[obj->mark196].stat22,
            };

            result = 0;
            if (gItemTable[obj->list8C[obj->symbol18B[obj->place194] & 0x7F]].kind == 0xA)
            {
                /* the reel: stop at a stat that is not maxed out yet */
                if (!parent->sameArea && (s8)parent->side == obj->mark196)
                {
                    obj->pick199 = 0xFF;
                }
                else
                {
                    s32 tries;

                    for (tries = 0; tries < 6; tries++)
                    {
                        if (stats[obj->pick199] <= 0x3E6)
                        {
                            obj->mode198 = 1;
                            break;
                        }
                        if (++obj->pick199 == 6)
                            obj->pick199 = 0;
                    }
                    if (tries == 6)
                        obj->pick199 = 0xFF;
                }
                if (obj->pick199 == 0xFF)
                {
                    set_slot_value(0x50, -1);
                    goto end;
                }
                set_slot_value(0x67, -1);
                obj_release_slots((struct ObjNode *)obj->sprite30);
                obj->mode198 = 2;
                obj->timer19B = 0;
                goto end;
            }

            obj->pick199 = 0xFF;
            if (!parent->sameArea)
            {
                if ((s8)parent->side == obj->mark196
                    && (u8)text_slot_set(obj->list8C[obj->symbol18B[obj->place194] & 0x7F], obj->mark196, obj->pick199) == 1)
                    result = 1;
            }
            else
            {
                if ((u8)(obj->list8C[obj->symbol18B[obj->place194] & 0x7F] - 4) <= 3)
                {
                    if ((u8)text_slot_set(obj->list8C[obj->symbol18B[obj->place194] & 0x7F], obj->mark196, obj->pick199) == 1)
                        result = 1;
                }
                else if ((u8)text_slot_set(obj->list8C[obj->symbol18B[obj->place194] & 0x7F], obj->mark196, obj->pick199) == 1)
                {
                    result = 1;
                }
            }
            if (!result)
            {
                set_slot_value(0x50, -1);
                goto end;
            }

            /* the entry was used: collect the entries again */
            {
                u8 oldCount = obj->count191[obj->place194];

                obj->mark196 = 0;
                obj->count191[obj->place194] = build_menu_list(obj->list8C, 3, 0);
                REEL_FIX_COUNTS(obj, oldCount);
            }
            obj_load_record((struct RecObj *)obj->sprite30, 0, 0, (void (*)(void *, s32))0, 0);
            reel_place_marker(obj);
            set_slot_value(0x67, -1);
            obj->redraw152 = 1;
            obj->redraw153 = 1;
            goto end;
        }
        if (!(obj->keys180->newKeys2 & 2))
            goto end;
        obj->symbol18B[obj->place194] &= 0x7F;
        obj->mark196 = pressed;
        set_slot_value(0x61, -1);
        obj_load_record((struct RecObj *)obj->sprite30, 0, 0, (void (*)(void *, s32))0, pressed);
        PLACE_MARKER(obj);
        obj->redraw152 = 1;
        obj->redraw153 = 1;
        goto end;
    }

    /* up: the previous entry of the place */
    if ((obj->keys180->repeatKeys6 & 0x40) && (count = obj->count191[obj->place194]) != 0)
    {
        u16 oldSprite;
        u8 place;

        if (obj->place194 == 1)
            oldSprite = gSymbolTable[obj->kindA6[obj->symbol18B[obj->place194]]].sprite;
        if (obj->symbol18B[obj->place194] == 0)
            obj->symbol18B[obj->place194] = count - 1;
        else
            obj->symbol18B[obj->place194] = obj->symbol18B[obj->place194] - 1;
        place = obj->place194;
        if (obj->count191[place] <= 6 && obj->symbol18B[place] == obj->count191[place] - 1)
            obj->row18E[place] = obj->symbol18B[place];
        else if (obj->row18E[obj->place194] != 0)
            obj->row18E[obj->place194]--;
        REEL_ENTRY_CHANGED(obj, oldSprite);
        goto end;
    }

    /* down: the next entry of the place */
    if ((obj->keys180->repeatKeys6 & 0x80) && obj->count191[obj->place194] != 0)
    {
        u16 oldSprite;
        u8 place;

        if (obj->place194 == 1)
            oldSprite = gSymbolTable[obj->kindA6[obj->symbol18B[obj->place194]]].sprite;
        if (obj->symbol18B[obj->place194] == obj->count191[obj->place194] - 1)
            obj->symbol18B[obj->place194] = 0;
        else
            obj->symbol18B[obj->place194]++;
        place = obj->place194;
        if (obj->count191[place] <= 6 && obj->symbol18B[place] == 0)
            obj->row18E[place] = 0;
        else if (obj->row18E[obj->place194] != 5)
            obj->row18E[obj->place194]++;
        REEL_ENTRY_CHANGED(obj, oldSprite);
        goto end;
    }

    /* A on place 0: choose the entry and find out whom it can be used on */
    if ((obj->keys180->newKeys2 & 1) && (aPlace = obj->place194) == 0)
    {
        u32 savedHp = 0;
        u32 side;

        if (!parent->sameArea)
        {
            savedHp = gParty->bro[(side = parent->side) ^ 1].hp;
            gParty->bro[side ^ 1].hp = aPlace;
        }
        obj->mark196 = text_slot_status(obj->list8C[obj->symbol18B[obj->place194]]);
        if (!(gItemTable[obj->list8C[obj->symbol18B[obj->place194] & 0x7F]].flags4 & 1))
            obj->mark196 |= 0xFF;
        if (gParty->bro[(side = parent->side) ^ 1].hp == 0)
            gParty->bro[side ^ 1].hp = savedHp;
        if (obj->mark196 == 0xFF)
        {
            set_slot_value(0x50, -1);
            goto end;
        }
        if (obj->mark196 == 0xFD)
        {
            if (!parent->sameArea)
            {
                obj->mark196 = parent->side;
                obj->sprite30->x = icons.image[obj->mark196];
                obj->sprite30->y = 0x5D;
            }
            else
            {
                obj->sprite30->x = 0x66;
                obj->sprite30->y = 0x35;
                obj_load_record((struct RecObj *)obj->sprite30, 5, 0, (void (*)(void *, s32))0, aPlace);
            }
            obj->symbol18B[obj->place194] |= 0x80;
            set_slot_value(0x60, -1);
            obj->redraw152 = 1;
            obj->redraw153 = 1;
            goto end;
        }
        obj->symbol18B[obj->place194] |= 0x80;
        set_slot_value(0x60, -1);
        obj->redraw152 = 1;
        obj->redraw153 = 1;
        obj->mode198 = aPlace;
        obj->sprite30->x = icons.image[obj->mark196];
        obj->sprite30->y = 0x5D;
        goto end;
    }

    /* B: close the menu */
    if (obj->keys180->newKeys2 & 2)
    {
        display_start_fade(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
        obj->sub156 = 1;
        if (obj->place194 == 1)
            obj_release_slots(obj->icon40);
        obj->state14F = 6;
        obj->blend17E = 0x3E40;
        obj->byte154 = 1;
        set_slot_value(0x61, -1);
        obj->slide88->state = 3;
        obj->slide88->layers[0].tile = obj->h1C8[1];
        obj->slide88->layers[0].on = 1;
        obj->slide88->layers[0].y = 0xFF80;
        obj->slide88->layers[0].dy = 0x10;
        obj->slide88->layers[0].x = 0xFFB0;
        obj->slide88->layers[0].dx = 0xF8;
        obj->slide88->layers[0].unkD = 1;
        obj->slide88->layers[1].tile = 0;
        obj->slide88->layers[1].on = 1;
        obj->slide88->layers[1].x = 0x50;
        obj->slide88->layers[1].dx = 6;
        obj->slide88->layers[1].y = 0;
        obj->slide88->layers[1].dy = 0;
        obj->slide88->layers[1].unkD = 1;
        obj->redraw152 = 2;
        obj->unk164 = 1;
        obj->unk167 = 0;
        obj->mode198 = 0;
        return 2;
    }

    /* L and R: the previous or next place */
    if ((u16)(obj->keys180->newKeys2 & 0x200))
    {
        if (obj->place194 == 1)
            obj_release_slots(obj->icon40);
        if (obj->place194 == 0)
            obj->place194 = 2;
        else
            obj->place194--;
        REEL_PLACE_CHANGED(obj);
        goto end;
    }
    if (obj->keys180->newKeys2 & 0x100)
    {
        if (obj->place194 == 1)
            obj_release_slots(obj->icon40);
        if (obj->place194 == 2)
            obj->place194 = 0;
        else
            obj->place194++;
        REEL_PLACE_CHANGED(obj);
    }
end:
    return 0;
}

/* One frame of the character menu cursor. Mode 0 browses the categories and their cells, mode 1
 * flips the page side once the page sprite is idle, mode 2 opens the menu. */
u8 char_menu_cursor_step(struct WindowObj *obj)
{
    struct MenuParent *parent;
    u8 *tables[3];
    u8 mode;

    parent = obj->parent14;
    mode = obj->mode1A0;
    if (mode != 0)
    {
        if (mode == 2)
        {
            display_start_fade(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 8;
            obj->blend17E = 0x3E40;
            *(u16 *)0x02000040 = 0xF0; /* WIN0H shadow */
            *(u16 *)0x02000048 = 0x19; /* WININ shadow */
            *(u16 *)0x0200004A = 0x1F; /* WINOUT shadow */
            obj->byte154 = 1;
            set_slot_value(0x61, -1);
            obj->slide88->state = 3;
            obj->slide88->layers[0].tile = obj->h1C8[1];
            obj->slide88->layers[0].on = 1;
            obj->slide88->layers[0].y = 0xFF78;
            obj->slide88->layers[0].dy = 0x10;
            obj->slide88->layers[0].x = 0xFF60;
            obj->slide88->layers[0].dx = 0xEC;
            obj->slide88->layers[0].unkD = 1;
            obj->slide88->layers[1].tile = 0;
            obj->slide88->layers[1].on = 1;
            obj->slide88->layers[1].x = 0x50;
            obj->slide88->layers[1].dx = 8;
            obj->slide88->layers[1].y = 0;
            obj->slide88->layers[1].dy = 0;
            obj->slide88->layers[1].unkD = 1;
            obj->redraw152 = mode;
            set_irq_callback(2, 0);
            {
                vu16 *dma = (vu16 *)0x040000B0;
                dma[5] &= 0xC5FF;
                dma[5] &= 0x7FFF;
                dma[5];
            }
            obj->unk164 = 1;
            obj->unk167 = 0;
            obj->mode1A0 = 0;
        }
        else
        {
            struct PageSprite *page = obj->page3C;
            if ((page->flags12 & 8) || (page->b23 == 0 && page->b20 < 0))
            {
                obj->mode1A0 = 0;
                obj->side19F ^= 1;
                obj_load_record((struct RecObj *)obj->page3C, obj->side19F + 1, -1, (void (*)(void *, s32))0, 0);
                sprite_update_cd0((struct ObjNode *)obj->page3C);
                gUnk_0200000C = ((obj->h1C8[obj->side19F + 3] >> 11) << 8) | 2;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
            }
        }
    }
    else
    {
        u8 entered = obj->sel19E & 0x80;

        if (entered)
        {
            if (obj->keys180->newKeys2 & 1)
            {
                u8 cat;
                tables[0] = obj->textDE;
                tables[1] = obj->text10C;
                tables[2] = obj->text138;
                if (!parent->sameArea && (s8)parent->side != obj->side19F)
                {
                    set_slot_value(0x50, -1);
                }
                else if (cat = obj->sel19E & 0x7F,
                         char_menu_cell(cat, tables[cat][obj->row1A4], obj->side19F, 1))
                {
                    obj->b1A6 = 1;
                    obj->anim1B0[0] = 0x64;
                    obj->anim1B0[1] = obj->column1A5 * 11 + 0x18;
                    obj->anim1B0[4] = 0x64;
                    obj->anim1B0[5] = 8;
                    obj->anim1B0[2] = 0x50;
                    obj->anim1B0[3] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->anim1B0[1] + obj->anim1B0[5], 2);
                    init_anim_record(obj->buf2C, obj->anim1B0, 3, 0x1000);
                    obj->path1A8 = 0x6400;
                    obj->path1AC = (obj->column1A5 * 11 + 0x18) << 8;
                    set_slot_value(0x60, -1);
                }
                else
                {
                    set_slot_value(0x50, -1);
                }
            }
            else if ((u16)(obj->keys180->newKeys2 & 2))
            {
                obj->sel19E = obj->sel19E & 0x7F;
                gUnk_0200000A = ((obj->h1C8[6] >> 11) << 8) | 2;
                place_category(obj);
                obj->redraw152 = 1;
                obj->redraw153 = 1;
                set_slot_value(0x61, -1);
            }
            else if (obj->keys180->repeatKeys6 & 0x40)
            {
                u8 row = obj->row1A4;
                u8 count;
                if (row == obj->counts1A1[obj->sel19E & 0x7F] - 1)
                    obj->row1A4 = 0;
                else
                    obj->row1A4 = row + 1;
                count = obj->counts1A1[obj->sel19E & 0x7F];
                if (count <= 6 && obj->row1A4 == 0)
                    obj->column1A5 = count - 1;
                else if (obj->column1A5 != 0)
                    obj->column1A5--;
                set_slot_value(0x5F, -1);
                obj->sprite30->y = obj->column1A5 * 11 + 0x1C;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
            }
            else if (obj->keys180->repeatKeys6 & 0x80)
            {
                if (obj->row1A4 == 0)
                    obj->row1A4 = obj->counts1A1[obj->sel19E & 0x7F] - 1;
                else
                    obj->row1A4--;
                if (obj->counts1A1[obj->sel19E & 0x7F] <= 6 && obj->row1A4 == obj->counts1A1[obj->sel19E & 0x7F] - 1)
                    obj->column1A5 = 0;
                else if (obj->column1A5 != 5)
                    obj->column1A5++;
                set_slot_value(0x5F, -1);
                obj->sprite30->y = obj->column1A5 * 11 + 0x1C;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
            }
        }
        else
        {
            if (obj->keys180->newKeys2 & 1)
            {
                obj->row1A4 = obj->counts1A1[obj->sel19E] - 1;
                obj->column1A5 = 0;
                obj->sel19E |= 0x80;
                obj->sprite30->y = obj->column1A5 * 11 + 0x1C;
                gUnk_0200000A = ((obj->h1C8[5] >> 11) << 8) | 2;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
                set_slot_value(0x5F, -1);
            }
            else if (obj->keys180->newKeys2 & 2)
            {
                obj->mode1A0 = 2;
                obj_release_slots((struct ObjNode *)obj->page3C);
            }
            else
            {
                if ((u16)(obj->keys180->repeatKeys6 & 0x40))
                {
                    u8 before = obj->sel19E;
                    if ((u8)menu_flag(0x220))
                    {
                        if ((u8)menu_flag(0x222))
                        {
                            if (obj->sel19E == 0)
                            {
                                obj->sel19E = 2;
                                goto back_done;
                            }
                        }
                        else if (obj->sel19E == 0)
                        {
                            obj->sel19E = 1;
                            goto back_done;
                        }
                        obj->sel19E--;
                    }
                back_done:
                    if (before != obj->sel19E)
                    {
                        set_slot_value(0x5F, -1);
                        obj->redraw152 = 1;
                        obj->redraw153 = 1;
                        place_category(obj);
                    }
                }
                else if (obj->keys180->repeatKeys6 & 0x80)
                {
                    u8 before = obj->sel19E;
                    if ((u8)menu_flag(0x220))
                    {
                        if ((u8)menu_flag(0x222) && obj->sel19E == 2)
                        {
                            obj->sel19E = 0;
                            obj->redraw152 = 1;
                            obj->redraw153 = 1;
                        }
                        else if (!(u8)menu_flag(0x222) && obj->sel19E == 1)
                        {
                            obj->sel19E = 0;
                            obj->redraw152 = 1;
                            obj->redraw153 = 1;
                        }
                        else
                        {
                            obj->sel19E++;
                            obj->redraw152 = 1;
                            obj->redraw153 = 1;
                        }
                    }
                    if (before != obj->sel19E)
                    {
                        set_slot_value(0x5F, -1);
                        obj->redraw152 = 1;
                        obj->redraw153 = 1;
                        place_category(obj);
                    }
                }
            }
        }
        if (obj->keys180->newKeys2 & 0x300)
        {
            if (obj->side19F == 1)
            {
                if (!(parent->sameArea || parent->bit6))
                {
                    if (!parent->side)
                        set_slot_value(6, -1);
                    else
                        set_slot_value(0x15, -1);
                }
                else
                {
                    set_slot_value(6, -1);
                }
                obj->mode1A0 = 1;
                obj_load_record((struct RecObj *)obj->page3C, 0, 5, (void (*)(void *, s32))0, 0);
                sprite_update_cd0((struct ObjNode *)obj->page3C);
                obj->page3C->b20 = 0xF0;
                ((struct PageSpriteBits *)obj->page3C)->mode = 1;
            }
            if ((obj->keys180->newKeys2 & 0x300) && obj->side19F == 0)
            {
                if (!(parent->sameArea || parent->bit6))
                {
                    if (!parent->side)
                        set_slot_value(3, -1);
                    else
                        set_slot_value(0x19, -1);
                }
                else
                {
                    set_slot_value(0x19, -1);
                }
                obj->mode1A0 = 1;
                obj_load_record((struct RecObj *)obj->page3C, 0, 0, (void (*)(void *, s32))0, 0);
                sprite_update_cd0((struct ObjNode *)obj->page3C);
                obj->page3C->b20 = 0x10;
                ((struct PageSpriteBits *)obj->page3C)->mode = 1;
            }
        }
    }
    return 0;
}
extern u8 *gUnk_03000FF8;

/* The object's second group of sprite slot lists (at +0x68: two words, then five lists). */
struct SlotGroup
{
    u8 filler0[8];
    void *lists[5];
};
extern u16 gUnk_02000040[];

u32 obj_sprite_state_step(u8 *obj)
{
  u8 *party;
  u8 *state;
  struct WindowSlide *volatile *slide;
  u8 *sprite;
  u8 *form;
  vu16 *dma;
  party = *((u8 **) (obj + 0x14));
  state = obj + 0x1BD;
  if ((*state) != 0)
  {
    if ((*state) == 2)
    {
      display_start_fade((struct MenuTable *)(*((u32 *) (obj + 0x20))), 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
      ((struct { u8 filler0[0x156]; u8 f[1]; } *) obj)->f[0] = 1;
      obj[0x14F] = 10;
      ((struct 
      {
        u8 filler0[0x17E];
        u16 blend[1];
      } *) obj)->blend[0] = 0x3E40;
      {
        vu16 *win = (vu16 *) gUnk_02000040;
        register u32 v asm("r0");
        v = 0xF0;
        *win = v;
        win += 4;
        v = 0x19;
        *win = v;
        win++;
        v = 0x1F;
        *win = v;
      }
      obj[0x154] = 1;
      set_slot_value(0x61, -1);
      slide = (struct WindowSlide *volatile *) (obj + 0x88);
      (*slide)->state = 3;
      (*slide)->layers[0].tile = *(u16 *)(obj + 0x1CA);
      (*slide)->layers[0].on = 1;
      (*slide)->layers[0].y = 0xFF88;
      (*slide)->layers[0].dy = 0xF;
      (*slide)->layers[0].x = 0xFF60;
      (*slide)->layers[0].dx = 0xF0;
      (*slide)->layers[0].unkD = 1;
      (*slide)->layers[1].tile = 0;
      (*slide)->layers[1].on = 1;
      (*slide)->layers[1].x = 0xFF60;
      (*slide)->layers[1].dx = 0xF0;
      (*slide)->layers[1].y = 0;
      (*slide)->layers[1].dy = 0;
      (*slide)->layers[1].unkD = 1;
      obj[0x152] = 2;
      set_irq_callback(2, 0);
      dma = (vu16 *) 0x040000B0;
      dma[5] &= 0xC5FF;
      dma[5] &= 0x7FFF;
      dma[5];
      *((u16 *) (obj + 0x164)) = 1;
      obj[0x167] = 0;
      *state = 0;
    }
    else
    {
      sprite = *((u8 **) (obj + 0x3C));
      if ((sprite[0x12] & 8) || ((sprite[0x23] == 0) && (((s8) sprite[0x20]) < 0)))
      {
        ((struct { u8 f[1]; } *) state)->f[0] = 0;
        form = obj + 0x1BC;
        *form ^= 1;
        obj_load_record(*((void **) (obj + 0x3C)), (*form) + 1, -1, 0, 0);
        sprite_update_cd0(*((void **) (obj + 0x3C)));
        {
          register u16 *reg asm("r3") = &gUnk_0200000C;
          *reg = ((((struct 
          {
            u8 filler0[0x1C8];
            u16 tbl[1];
          } *) obj)->tbl[(*form) * 2 + 4] >> 11) << 8) | 2;
          reg--;
          *reg = ((((struct 
          {
            u8 filler0[0x1C8];
            u16 tbl[1];
          } *) obj)->tbl[(*form) * 2 + 3] >> 11) << 8) | 2;
        }
        ((struct { u8 filler0[0x152]; u8 f[1]; } *) obj)->f[0] = 1;
      }
    }
  }
  else
  {
    if ((*((u16 *) ((*((u8 **) (obj + 0x180))) + 2))) & 2)
    {
      *state = 2;
      obj_release_slots(*((void **) (obj + 0x3C)));
    }
    if ((*((u16 *) ((*((u8 **) (obj + 0x180))) + 2))) & 0x300)
    {
      if (obj[0x1BC] == 0)
      {
        if ((party[0x208] & 0x50) == 0)
        {
          if ((party[0x208] & 4) == 0)
          {
            set_slot_value(3, -1);
          }
          else
          {
            set_slot_value(0x19, -1);
          }
        }
        else
        {
          set_slot_value(0x19, -1);
        }
        ((struct { u8 filler0[0x1BD]; u8 f[1]; } *) obj)->f[0] = 1;
        obj_load_record(*((void **) (obj + 0x3C)), 0, 0, 0, 0);
        sprite_update_cd0(*((void **) (obj + 0x3C)));
        (*((u8 **) (obj + 0x3C)))[0x20] = 0x10;
        ((struct 
        {
          u8 lo1 : 1;
          u8 mid2 : 2;
          u8 hi5 : 5;
        } *) ((*((u8 **) (obj + 0x3C))) + 0x12))->mid2 = 1;
      }
      if (((*((u16 *) ((*((u8 **) (obj + 0x180))) + 2))) & 0x300) && (obj[0x1BC] == 1))
      {
        if ((party[0x208] & 0x50) == 0)
        {
          if ((party[0x208] & 4) == 0)
          {
            set_slot_value(6, -1);
          }
          else
          {
            set_slot_value(0x15, -1);
          }
        }
        else
        {
          set_slot_value(6, -1);
        }
        ((struct { u8 filler0[0x1BD]; u8 f[1]; } *) obj)->f[0] = 1;
        obj_load_record(*((void **) (obj + 0x3C)), 0, 5, 0, 0);
        sprite_update_cd0(*((void **) (obj + 0x3C)));
        (*((u8 **) (obj + 0x3C)))[0x20] = 0xF0;
        ((struct 
        {
          u8 lo1 : 1;
          u8 mid2 : 2;
          u8 hi5 : 5;
        } *) ((*((u8 **) (obj + 0x3C))) + 0x12))->mid2 = 1;
      }
    }
  }
  return 0;
}

s32 obj_sprite_refresh(u8 *obj)
{
    u16 *keys;
    u16 pressed;
    u32 **slots;
    struct SlotGroup *group;
    struct WindowSlide *volatile *slide;
    s32 i;
    u8 *form;

    keys = *(u16 **)(obj + 0x180);
    pressed = keys[1] & 2;
    if (pressed)
    {
        group = (struct SlotGroup *)(obj + 0x68);
        slide = (struct WindowSlide *volatile *)(obj + 0x88);
        slots = (u32 **)(obj + 0x4C);
        for (i = 0; i < 9; i++)
        {
            if (slots[i] != 0)
                obj_release_slots((struct ObjNode *)slots[i]);
        }
        if (group->lists[0] != 0)
            obj_release_slots(group->lists[0]);
        if (group->lists[1] != 0)
            obj_release_slots(group->lists[1]);
        if (group->lists[2] != 0)
            obj_release_slots(group->lists[2]);
        if (group->lists[3] != 0)
            obj_release_slots(group->lists[3]);
        if (group->lists[4] != 0)
            obj_release_slots(group->lists[4]);
        display_start_fade((struct MenuTable *)(*(u32 *)(obj + 0x20)), 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
        obj[0x156] = 1;
        obj[0x14F] = 0xC;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
            ((struct { u8 filler0[0x17E]; u16 blend; } *)obj)->blend = 0x3F40;
        else
            ((struct { u8 filler0[0x17E]; u16 blend; } *)obj)->blend = 0x3E40;
        ((struct { u8 filler0[0x154]; u8 f[1]; } *)obj)->f[0] = 1;
        set_slot_value(0x61, -1);
        (*slide)->state = 3;
        (*slide)->layers[0].tile = *(u16 *)(obj + 0x1CA);
        (*slide)->layers[0].on = 1;
        (*slide)->layers[0].y = 0xFF88;
        (*slide)->layers[0].dy = 0xF;
        (*slide)->layers[0].x = 0xA0;
        (*slide)->layers[0].dx = 0x14;
        (*slide)->layers[0].unkD = 1;
        (*slide)->layers[1].tile = 0;
        (*slide)->layers[1].on = 1;
        (*slide)->layers[1].x = 0xA0;
        (*slide)->layers[1].dx = 0x14;
        (*slide)->layers[1].y = 0;
        (*slide)->layers[1].dy = 0;
        (*slide)->layers[1].unkD = 1;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
        {
            (*slide)->layers[2].tile = 0;
            (*slide)->layers[2].on = 1;
            (*slide)->layers[2].x = 0xA0;
            (*slide)->layers[2].dx = 0x14;
            (*slide)->layers[2].y = 0;
            (*slide)->layers[2].dy = 0;
            (*slide)->layers[2].unkD = 1;
        }
        *(u16 *)(obj + 0x164) = 1;
        obj[0x167] = 0;
    }
    else if (keys[1] & 1)
    {
        form = obj + 0x1BE;
        if (*form != 0xFF)
        {
            set_slot_value(0x5F, -1);
            *form ^= 1;
            obj_load_record(*(void **)(obj + 0x30), *form, -1, 0, 0);
            sprite_update_cd0(*(void **)(obj + 0x30));
        }
    }
}

/* An OAM sprite object (create_obj_de4), as in system/save_game.c. */
struct SpriteObj
{
    u16 x;
    u16 y;
    u8 filler4[0xA];
    u16 attr2;
    u8 unk10;
    u8 filler11;
    u8 unk12;
    u8 filler13[0xC];
    u8 unk1F;
    u8 filler20[9];
    u8 unk29;
};

static inline struct Bits1F *bits1F(struct SpriteObj *p)
{
    return (struct Bits1F *)&p->unk1F;
}

static inline struct Bits10 *bits10(struct SpriteObj *p)
{
    return (struct Bits10 *)&p->unk10;
}

static inline struct Bits12 *bits12(struct SpriteObj *p)
{
    return (struct Bits12 *)&p->unk12;
}

static inline struct Bits29 *bits29(struct SpriteObj *p)
{
    return (struct Bits29 *)&p->unk29;
}

/* Byte 0x208 of the party state: bit 2 is the bro shown first. */
struct PartyBits208
{
    u8 b0_1 : 2;
    u8 row : 1;
    u8 rest : 5;
} __attribute__((packed));

/* The bros' sprites in gUnk_03000FF8 (as in system/save_game.c). */
struct BroSprite
{
    u16 kind;
    u8 record;
    u8 frame;
    u8 filler4[4];
};

/* The window object whose sprites window_obj_create_sprites makes. */
struct SpriteWindow
{
    u8 filler0[0x14];
    u8 *party;
    u8 filler18[0x30 - 0x18];
    struct SpriteObj *cursor;
    struct SpriteObj *page;
    struct SpriteObj *title;
    struct SpriteObj *bro;
    struct SpriteObj *item;
    struct SpriteObj *bros[2];
    struct SpriteObj *marks[2];
    struct SpriteObj *mark;
    struct SpriteObj *keys[4];
    struct SpriteObj *beans[7];
    struct SpriteObj *badge;
    u8 filler88[0xA6 - 0x88];
    u8 itemIds[0x148 - 0xA6];
    u8 slots[7];
    u8 page14F;
    u8 filler150;
    u8 mode151;
    u8 filler152[0x189 - 0x152];
    u8 cursor189;
    u8 count18A;
    u8 order18B[7];
    u8 hasItem192;
    u8 filler193;
    u8 itemPos194;
    u8 filler195[0x1BE - 0x195];
    u8 form1BE;
    u8 sel1BF[2];
};

extern const struct LayoutPos gLayoutTable[];
extern u32 gUnk_03000D48;
extern u8 gUnk_0203FFB8[];

// Creates the sprites of the save/status window: the cursor and page sprites, then (when the
// save has the extra items on) the key marks, the beans and the item sprite, the brother
// sprites and the title, and finally refreshes the object list.
void window_obj_create_sprites(struct SpriteWindow *obj)
{
    u8 *party;
    s32 i;
    s32 k;

    party = obj->party;
    find_or_alloc_obj_slots(5, 0x6000, 0, 0, 0, obj->slots, -1);
    obj->cursor = (struct SpriteObj *)create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->cursor, 0, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->cursor);
    if (obj->mode151 != 0xFF)
    {
        if (obj->page14F == 0)
        {
            obj->cursor->x = 0x18;
            obj->cursor->y = obj->cursor189 * 24 + 0x46 - obj->count18A * 8;
            bits1F(obj->cursor)->b01 = 1;
            bits1F(obj->cursor)->b23 = 1;
            bits1F(obj->cursor)->bits45 = 1;
            bits1F(obj->cursor)->top = 1;
        }
    }
    else
    {
        obj->cursor->x = 0x18;
        obj->cursor->y = obj->cursor189 * 24 + 0x46 - obj->count18A * 8;
        bits1F(obj->cursor)->b01 = 1;
        bits1F(obj->cursor)->b23 = 1;
        bits1F(obj->cursor)->bits45 = 1;
        bits1F(obj->cursor)->top = 1;
    }
    obj->cursor->attr2 = 0xEFFF;
    bits10(obj->cursor)->b1_5 = 0;
    bits29(obj->cursor)->b1 = 0;
    bits29(obj->cursor)->b5 = 0;

    obj->page = (struct SpriteObj *)create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    if (obj->mode151 != 0xFF && obj->page14F != 0)
        obj_load_record((struct RecObj *)obj->page, obj->page14F + 1, -1, (void (*)(void *, s32))0, 0);
    else
        obj_load_record((struct RecObj *)obj->page, 1, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->page);
    obj->page->x = 0x18;
    if (obj->mode151 != 0xFF && obj->page14F != 0)
    {
        obj->page->y = 0x10;
        bits12(obj->page)->b4 = 1;
    }
    else
    {
        obj->page->y = obj->cursor189 * 24 + 0x46 - obj->count18A * 8;
    }
    obj->page->attr2 = 0xEFFF;
    bits1F(obj->page)->b01 = 1;
    bits1F(obj->page)->b23 = 1;
    bits1F(obj->page)->bits45 = 1;
    bits1F(obj->page)->top = 1;
    bits10(obj->page)->b1_5 = 0;
    bits29(obj->page)->b1 = 0;
    bits29(obj->page)->b5 = 0;

    obj->badge = (struct SpriteObj *)create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->badge, 6, -1, (void (*)(void *, s32))0, 0);
    obj->badge->x = 0x6C;
    obj->badge->y = 0x10;
    obj->badge->attr2 = 0xEFFF;
    bits1F(obj->badge)->b01 = 0;
    bits1F(obj->badge)->b23 = 0;
    bits1F(obj->badge)->bits45 = 0;
    bits1F(obj->badge)->top = 0;
    bits10(obj->badge)->b1_5 = 0;
    bits29(obj->badge)->b1 = 0;
    bits29(obj->badge)->b5 = 0;
    bits12(obj->badge)->b12 = 2;

    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) && obj->mode151 == 0xFF && obj->form1BE != 0xFF)
    {
        find_or_alloc_obj_slots(7, 0x80B2, 0, 0, 0, obj->slots, -1);
        for (i = 0; i < 2; i++)
        {
            obj->marks[i] = (struct SpriteObj *)create_obj_de4(7, 0x80D8, 1, -1, -1, -1, -1);
            if ((read_var(0x1BC8) == 0x16 || read_var(0x1BC8) == 0x19) && i == 0)
                obj_load_record((struct RecObj *)obj->marks[i], 2, -1, (void (*)(void *, s32))0, 0);
            else
                obj_load_record((struct RecObj *)obj->marks[i], i, -1, (void (*)(void *, s32))0, 0);
            if (read_var(0x1BC8) == 0x16 && i == 0)
            {
                obj->marks[i]->x = gLayoutTable[21].x;
                obj->marks[i]->y = gLayoutTable[21].y;
            }
            else if (read_var(0x1BC8) == 0x19 && i == 0)
            {
                obj->marks[i]->x = gLayoutTable[25].x;
                obj->marks[i]->y = gLayoutTable[25].y;
            }
            else
            {
                if (obj->sel1BF[0] == obj->sel1BF[1])
                {
                    struct SpriteObj *mark = obj->marks[i];
                    s32 x = gLayoutTable[obj->sel1BF[i]].x + (i != 0 ? -5 : 6);

                    mark->x = x;
                }
                else
                {
                    obj->marks[i]->x = gLayoutTable[obj->sel1BF[i]].x;
                }
                obj->marks[i]->y = gLayoutTable[obj->sel1BF[i]].y;
            }
            if (i == ((struct PartyBits208 *)&party[0x208])->row)
                obj->marks[i]->attr2 = 0xDFFF;
            else
                obj->marks[i]->attr2 = 0xEFFF;
            bits1F(obj->marks[i])->b01 = 0;
            bits1F(obj->marks[i])->b23 = 0;
            bits1F(obj->marks[i])->bits45 = 0;
            bits1F(obj->marks[i])->top = 0;
            bits10(obj->marks[i])->b1_5 = 0;
            bits29(obj->marks[i])->b1 = 0;
            bits29(obj->marks[i])->b5 = 0;
        }

        find_or_alloc_obj_slots(7, 0x80B4, 0, 0, 0, obj->slots, -1);
        if ((u16)(read_var(0x1B9A) & 0x80) != 0)
        {
            u8 bit = 1;
            s32 j;

            for (j = 0; j < 4; j++, bit <<= 1)
            {
                s32 slot = j + 26;

                if ((read_var(0x1B9A) & bit) == 0)
                {
                    obj->keys[j] = (struct SpriteObj *)create_obj_de4(7, 0x80DA, 1, -1, -1, -1, -1);
                    obj_load_record((struct RecObj *)obj->keys[j], j, -1, (void (*)(void *, s32))0, 0);
                    if (j == 0 && (read_var(0x1B9A) & 0x40))
                    {
                        obj->keys[j]->x = gLayoutTable[slot + 4].x;
                        obj->keys[j]->y = gLayoutTable[slot + 4].y;
                    }
                    else
                    {
                        obj->keys[j]->x = gLayoutTable[slot].x;
                        obj->keys[j]->y = gLayoutTable[slot].y;
                    }
                    bits1F(obj->keys[j])->b01 = 1;
                    bits1F(obj->keys[j])->b23 = 1;
                    bits1F(obj->keys[j])->bits45 = 1;
                    bits1F(obj->keys[j])->top = 1;
                    obj->keys[j]->attr2 = 0xEFFF;
                    bits10(obj->keys[j])->b1_5 = 0;
                    bits29(obj->keys[j])->b1 = 0;
                    bits29(obj->keys[j])->b5 = 0;
                }
            }
        }
        else if (read_var(0x1BC8) != 0 && read_var(0x1BC8) != 0x19)
        {
            obj->mark = (struct SpriteObj *)create_obj_de4(7, 0x80DB, 1, -1, -1, -1, -1);
            obj_load_record((struct RecObj *)obj->mark, 0, -1, (void (*)(void *, s32))0, 0);
            obj->mark->x = gLayoutTable[read_var(0x1BC8)].x;
            obj->mark->y = gLayoutTable[read_var(0x1BC8)].y;
            bits1F(obj->mark)->b01 = 1;
            bits1F(obj->mark)->b23 = 1;
            bits1F(obj->mark)->bits45 = 1;
            bits1F(obj->mark)->top = 1;
            obj->mark->attr2 = 0xEFFF;
            bits10(obj->mark)->b1_5 = 0;
            bits29(obj->mark)->b1 = 0;
            bits29(obj->mark)->b5 = 0;
        }

        if (read_var(0x1B9E) & 0x80)
        {
            u8 bit = 1;
            s32 j;

            find_or_alloc_obj_slots(7, 0x80B3, 0, 0, 0, obj->slots, -1);
            for (j = 0; j < 7; j++, bit <<= 1)
            {
                s32 slot = j + 31;

                if ((read_var(0x1B9E) & bit) == 0)
                {
                    obj->beans[j] = (struct SpriteObj *)create_obj_de4(7, 0x80D9, 1, -1, -1, -1, -1);
                    obj_load_record((struct RecObj *)obj->beans[j], j, -1, (void (*)(void *, s32))0, 0);
                    obj->beans[j]->x = gLayoutTable[slot].x;
                    obj->beans[j]->y = gLayoutTable[slot].y;
                    bits1F(obj->beans[j])->b01 = 1;
                    bits1F(obj->beans[j])->b23 = 1;
                    bits1F(obj->beans[j])->bits45 = 1;
                    bits1F(obj->beans[j])->top = 1;
                    obj->beans[j]->attr2 = 0xEFFF;
                    bits10(obj->beans[j])->b1_5 = 0;
                    bits29(obj->beans[j])->b1 = 0;
                    bits29(obj->beans[j])->b5 = 0;
                }
            }
        }
    }

    find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, obj->slots, -1);
    if ((party[0x208] & 0x50) == 0)
    {
        if ((party[0x208] & 4) == 0)
            obj->bro = (struct SpriteObj *)create_obj_de4(5, 0x6003, 1, -1, -1, -1, -1);
        else
            obj->bro = (struct SpriteObj *)create_obj_de4(5, 0x6004, 1, -1, -1, -1, -1);
    }
    else
    {
        obj->bro = (struct SpriteObj *)create_obj_de4(5, 0x6002, 1, -1, -1, -1, -1);
    }
    obj_load_record((struct RecObj *)obj->bro, 1, -1, (void (*)(void *, s32))0, 0);
    obj->bro->x = 0x28;
    obj->bro->y = 0x2E;
    obj->bro->attr2 = 0xEFFF;
    bits1F(obj->bro)->b01 = 1;
    bits1F(obj->bro)->b23 = 1;
    bits1F(obj->bro)->bits45 = 1;
    bits1F(obj->bro)->top = 1;
    bits10(obj->bro)->b1_5 = 0;
    bits29(obj->bro)->b1 = 0;
    bits29(obj->bro)->b5 = 0;

    if (obj->hasItem192 != 0)
    {
        obj->item = (struct SpriteObj *)create_obj_de4(7, gSymbolTable[obj->itemIds[obj->order18B[obj->itemPos194]]].sprite, 1, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)obj->item, gSymbolTable[obj->itemIds[obj->order18B[obj->itemPos194]]].record, -1, (void (*)(void *, s32))0, 0);
        obj->item->x = 0xC8;
        obj->item->y = 0x34;
        obj->item->attr2 = 0xEFFF;
        bits1F(obj->item)->b01 = 1;
        bits1F(obj->item)->b23 = 1;
        bits1F(obj->item)->bits45 = 1;
        bits1F(obj->item)->top = 1;
        bits10(obj->item)->b1_5 = 0;
        bits29(obj->item)->b1 = 0;
        bits29(obj->item)->b5 = 0;
    }

    for (k = 0; k < 2; k++)
    {
        if (((struct BroSprite *)gUnk_03000FF8)[k].kind == 0
            || ((party[0x208] & 0x50) == 0 && ((struct PartyBits208 *)&party[0x208])->row != k))
        {
            find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, obj->slots, -1);
            obj->bros[k] = (struct SpriteObj *)create_obj_de4(5, 0x6006, 1, -1, -1, -1, -1);
            obj_load_record((struct RecObj *)obj->bros[k], k, -1, (void (*)(void *, s32))0, 0);
            sprite_update_cd0((struct ObjNode *)obj->bros[k]);
            obj->bros[k]->x = 0xCC - k * 0x60;
            obj->bros[k]->y = 0x50;
            obj->bros[k]->attr2 = 0xEFFF;
            bits1F(obj->bros[k])->b01 = 3;
            bits1F(obj->bros[k])->b23 = 3;
            bits1F(obj->bros[k])->bits45 = 3;
            bits1F(obj->bros[k])->top = 3;
            bits10(obj->bros[k])->b1_5 = 0;
            bits29(obj->bros[k])->b1 = 0;
            bits29(obj->bros[k])->b5 = 0;
        }
        else
        {
            find_or_alloc_obj_slots(0, ((struct RomTableEntry *)rom_table_ptr(0, ((struct BroSprite *)gUnk_03000FF8)[k].kind))->tiles, 0, 0, 0, obj->slots, -1);
            obj->bros[k] = (struct SpriteObj *)create_obj_de4(0, ((struct BroSprite *)gUnk_03000FF8)[k].kind, 1, -1, -1, -1, -1);
            obj_load_record((struct RecObj *)obj->bros[k], ((struct BroSprite *)gUnk_03000FF8)[k].record, -1, (void (*)(void *, s32))0, 0);
            obj_load_record((struct RecObj *)obj->bros[k], ((struct BroSprite *)gUnk_03000FF8)[k].record, ((struct BroSprite *)gUnk_03000FF8)[k].frame, (void (*)(void *, s32))0, 0);
            sprite_update_cd0((struct ObjNode *)obj->bros[k]);
            obj->bros[k]->x = 0xCC - k * 0x60;
            obj->bros[k]->y = 0x50;
            obj->bros[k]->attr2 = 0xEFFF;
            bits1F(obj->bros[k])->b01 = 3;
            bits1F(obj->bros[k])->b23 = 3;
            bits1F(obj->bros[k])->bits45 = 3;
            bits1F(obj->bros[k])->top = 3;
            bits10(obj->bros[k])->b1_5 = 0;
            bits29(obj->bros[k])->b1 = 0;
            bits29(obj->bros[k])->b5 = 0;
            bits12(obj->bros[k])->b4 = 1;
            bits12(obj->bros[k])->b12 = 1;
        }
    }

    obj->title = (struct SpriteObj *)create_obj_de4(5, 0x6001, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->title, 0, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->title);
    obj->title->x = 0x78;
    obj->title->y = 0x20;
    obj->title->attr2 = 0xEFFF;
    bits1F(obj->title)->b01 = 0;
    bits1F(obj->title)->b23 = 0;
    bits1F(obj->title)->bits45 = 0;
    bits1F(obj->title)->top = 0;
    bits10(obj->title)->b1_5 = 0;
    bits29(obj->title)->b1 = 0;
    bits29(obj->title)->b5 = 0;
    bits12(obj->title)->b12 = 1;
    bits12(obj->title)->b4 = 1;
    update_obj_list();
    obj_list_pass_0a8c();
    ((void (*)(void *, void *))gUnk_03000D48)(((struct ObjList *)gUnk_0203FFB8)->unk3C,
        (u8 *)((struct ObjList *)gUnk_0203FFB8)->unk3C + 0xA14);
}
