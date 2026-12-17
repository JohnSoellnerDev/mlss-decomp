/* agbcc: -fno-builtin */
#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "ram_routines.h"
#include "struct/sprite_rec.h"
#include "struct/area_entry.h"
#include "struct/menu_keys.h"
#include "field/map_loader.h"
#include "gfx/sprite_parts.h"
#include "menu/char_menu.h"
#include "menu/item_use.h"
#include "menu/menu_cursor.h"
#include "menu/menu_objects.h"
#include "menu/screen_redraw.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/script_owner.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "system/driver_params.h"
#include "system/save_game.h"
#include "menu/party_stats.h"
#include "text/text_window.h"
#include "system/link_window.h"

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

/* The window's parent (WindowObj.unk14) as window_obj_step reads it */
struct WindowParent
{
    u8 filler0[0x124];
    u16 area124;
    u8 filler126[0x208 - 0x126];
    u8 flags208_0 : 2;
    u32 side : 1;      /* which of the two map labels is the current area */
    u8 flags208_3 : 1;
    u8 sameArea : 1;   /* both labels show area124 */
    u8 flags208_5 : 3;
    u8 filler209[0x2D8 - 0x209];
    u8 kind2D8 : 5;    /* 0x1F: no second area */
    u8 rest2D8 : 3;
    u8 filler2D9;
    u16 area2DA;
};

/* gSelTableA: 0x10 bytes each */
struct SelEntry
{
    void *script0;
    void *script4;
    u8 filler8[0xC - 0x8];
    u8 page;
    u8 fillerD[0x10 - 0xD];
};

extern u8 gUnk_03000388[]; /* key input settings: [8] repeat delay, [9] repeat rate, +0x3C enabled keys */

/* Stores through a pointer to the field, so its address is taken before the value is computed */
#define SET_FIELD(field, value) do { void **slot_ = (void **)&(field); *slot_ = (value); } while (0)

#define KEY_INPUT_ENABLED_KEYS 0x3C /* u16 offset in gUnk_03000388 */
#define KEYS_ALL 0x3FF              /* all 10 GBA buttons */
extern u8 *gUnk_03000FC0;
extern const u8 gWindowObjClass[];
extern const u8 gWindowChildClass[];
extern const u8 gMenuChildTag[];
extern const u8 gMenuObjTag[];
extern const u8 gMenuBufTag[];

void cpu_fast_set(const void *src, void *dst, u32 control);
extern u16 gUnk_02000048; /* WININ shadow, then WINOUT */
extern u16 gUnk_02000008;   /* BG0CNT shadow */
extern u16 gUnk_0200000E;   /* BG3CNT shadow (BG2CNT just below it) */
extern u16 gUnk_02000012;   /* BG0VOFS shadow */
extern u16 gUnk_02000014[]; /* BG1HOFS.. scroll shadows */
extern u16 gUnk_02000040;   /* WIN0H shadow */
extern u16 gUnk_02000052;   /* BLDALPHA shadow */

static inline u8 menu_cancel(u32 se)
{
    set_slot_value(se, -1);
    return 2;
}

void cpu_set(const void *src, void *dst, u32 ctl);
void *memcpy(void *dst, const void *src, unsigned long n);
void sub_0800063C(void);
extern u16 *gUnk_03000FE4;
extern u16 *gUnk_03000FE8;
extern const u8 gTagMmsb[];
extern const u8 gTagMrst[];
extern const u8 gTagMbgw[];
extern const u8 gTagMevd[];
extern const u8 gTagMmpp[];
extern const u8 gTagWork[];
extern const u8 gTagTmev[];
extern const u8 gTagTmap[];
extern const u8 gTagMscr[];
extern const struct SelEntry gSelTableA[];
extern const struct AreaEntry gAreaEntryTable[];
extern const struct LayoutPos gLayoutTable[];
extern void (*gUnk_03000C78)(void);
extern void (*gUnk_03000C84)(const void *src, void *dst);
extern u8 gUnk_03000C80;
extern const u8 gWindowRowIds[];
extern u8 gUnk_02000080[];
extern u8 gUnk_02000160[];
/* Fills a menu tab's item list; the items tab (mode 0) accepts both item flags. */
static inline u8 menu_items(u8 mode, u8 *out)
{
    return build_menu_list(out, mode == 0 ? 3 : 1, mode);
}

/* Name text of a map layout (gLayoutTable) */
static inline u8 *layout_text(u16 layout)
{
    return (u8 *)area_ptr_lookup(gLayoutTable[layout].text);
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
            sub_08117380((struct MenuTable *)menu);
            obj->sub156 = 2;
        }
        if (obj->sub156 == 2)
        {
            if (obj->state14F <= 4)
            {
                sub_0811733C(obj->menu20, 1);
                obj->sub156 = 3;
            }
        }
        else if (obj->sub156 == 3)
        {
            if ((u8)sub_obj_running(obj->menu20) == 0)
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

extern u16 gUnk_02000048;
void cpu_fast_set(const void *src, void *dst, u32 control);
/* Menu cursor, state 0: the up and down keys move the cursor over the list and slide its marker
   sprites to the new row; A opens the chosen entry (its screen's tiles are loaded and its state is
   set), B returns 2, and the last check returns menu_cancel's result. */
u8 menu_cursor_state0(struct WindowObj *obj)
{
    struct MenuKeys *menuKeys = (struct MenuKeys *)(u8 *)obj->keys180;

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
            sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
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
            sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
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
            sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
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
            sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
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
