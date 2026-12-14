#include "global.h"
#include "ram_routines.h"

struct FigBody
{
    u8 filler0[4];
    s8 ofsX;
    s8 ofsY;
};

struct Fig
{
    u8 filler0[0x28];
    struct Fig *part;
    u8 filler2C[0x34 - 0x2C];
    struct Fig *target;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    s32 unk44;
    u8 filler48[0x7E - 0x48];
    u8 unk7E;
    u8 filler7F[0xD8 - 0x7F];
    s32 unkD8;
    s32 unkDC;
    s32 unkE0;
    struct FigBody *body;
    u8 filler0E8[0xEC - 0xE8];
    s16 unkEC;
    u8 filler0EE[0xF6 - 0xEE];
    s16 unkF6;
    s16 unkF8;
    s16 unkFA;
    s16 unkFC;
    s16 unkFE;
    s16 unk100;
    u8 filler102[0x110 - 0x102];
    u8 unk110;
    u8 filler111[0x11E - 0x111];
    u16 unk11E;
    u32 unk120;
    u8 filler124[0x12C - 0x124];
    u8 unk12C;
};

struct Unit24
{
    u8 filler0[0x0C];
    u32 *names;
    u8 unk10;
    u8 unk11;
    u8 filler12[0x18 - 0x12];
};

struct SysKeys
{
    u8 filler0[0x42];
    u16 repeat;
    u8 filler44[0x880 - 0x44];
    u16 *oamPtr;      /* next free OAM entry of the buffer being filled */
    u8 filler884[0x8C0 - 0x884];
    u8 lang;
};

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 flags0B;
    u8 filler0C[0x58 - 0x0C];
    struct Fig *actors[8];
    u8 filler78[0x7C - 0x78];
    struct Fig *active;
    struct Fig *figs[2];
    u8 filler88[0x1B8 - 0x88];
    struct Unit24 *units;
    struct Fig *defaultTarget;
    u8 filler1C0[0x1F0 - 0x1C0];
    void *tileBank;
    u8 filler1F4[0x250 - 0x1F4];
    void *slot4Tiles;
    u8 filler254[0x27C - 0x254];
    struct Obj *marks[2];
    struct Obj *slotObjs[2];
    u8 filler28C[0x290 - 0x28C];
    struct Obj *timerObj;
    u8 filler294[0x2B0 - 0x294];
    u32 unk2B0;
    u8 filler2B4[0x2BF - 0x2B4];
    u8 flags2BF;
    u8 filler2C0[0x2C2 - 0x2C0];
    s8 scroll[3];     /* first list entry shown, per list kind */
    s8 cursorRow[3];  /* row of the cursor in the 5 shown, per list kind */
    u8 filler2C8[0x2F9 - 0x2C8];
    u8 stateByte;
    u8 filler2FA[0x318 - 0x2FA];
    u32 tierBits;
    u8 filler31C[0x32C - 0x31C];
    u8 items2[0x33F - 0x32C]; /* entries of list kind 2 */
    u8 count0;
    u8 count1;
    u8 count2;
    u8 filler342;
    u8 sel[3];        /* selected entry (low 7 bits), per list kind */
};

struct Bits7E
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct Bits11
{
    u8 low : 2;
    u8 mode : 2;
    u8 high : 4;
};

struct Bits12
{
    u8 low : 4;
    u8 bit4 : 1;
    u8 high : 3;
};

struct Bits1F
{
    u8 low : 2;
    u8 mid : 2;
    u8 bits45 : 2;
    u8 top : 2;
};

struct Obj
{
    u8 filler0[4];
    void (*unk4)(struct Obj *);
    struct Child *unk8;
    struct Obj *unkC;
    u16 unk10;
    u16 unk12;
    u16 unk14;
    u16 unk16;
    u16 unk18;
};

struct Child
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u8 filler8[8];
    u16 *unk10;
    u8 filler14[0x7E - 0x14];
    u8 unk7E;
};

struct PanelInfo
{
    u8 filler0[0x16];
    s16 unk16;
};

struct SlotChild
{
    u16 unk0;
    u16 unk2;
    u16 unk4;
    u16 unk6;
    u8 filler8[0x11 - 0x08];
    u8 unk11;
    u8 unk12;
    u8 filler13[0x1F - 0x13];
    u8 unk1F;
};

extern struct World *gWorld;
extern struct SysKeys gSys;
struct Fig *candidate_for_slot(struct Fig *actor);

/* A figure's handle: the target pointer stored for it is its Fig record at +8. */
static inline struct Fig *fig_handle(struct Fig *f)
{
    return (struct Fig *)((u8 *)f + 8);
}

void draw_text(void *bank, u8 maxTiles, u16 x, u16 y, u32 text, u8 pal);
void vram_slots_draw_number(void *bank, u8 maxTiles, u16 x, u16 y, u32 value, u8 pal, u32 align, u32 font);
u32 vcount_store(u32 *p);
void copy_gauge_tiles(void *obj);
void fill_slot(void *slot, u32 idx, u32 v);
void draw_obj_display(void *obj);
/* A gItemTable row (16 bytes): its kind, and at +0xC its names per language. */
struct ItemRow
{
    u8 kind;
    u8 filler1[0x0C - 0x01];
    u32 **names;
};

extern const struct ItemRow gItemTable[];
extern u32 *gTextLangTable[];
extern u8 *gParty;
extern u8 gSlotTableX[];
extern u8 gSlotTableZ[];
extern u8 gGaugeTableC[];
extern u8 gGaugeTableD[];

/* The item counts in gParty, indexed by item id. 0xFF: the item can't be used. */
struct ItemCounts
{
    u8 filler0[0x8A];
    u8 count[1];
};

struct EffRow
{
    u8 filler0[4];
    void (*unk4)(void *);
    u8 *items;
    u32 flags;
    s16 row;
    u8 filler12[4];
    u16 count;
};
extern vu16 gUnk_0200001A;
extern u16 gUnk_0200001E;

void draw_panel_values(struct Obj *obj);
void clear_slot_entry(struct Obj *obj);
void panel_slide_step(struct Obj *obj);
void step_slot_object(struct Obj *obj);
void obj_release_node(void *node);
void sprite_entry_update(struct SlotChild *sub);
struct Obj *list_add_task(void *list, void *next);
struct Obj *raster_line_add(void *fn, u32 kind, void *arg);
struct Obj *task_create_list_4c(void *next, void *obj);
void release_slot4_tiles(void);
void set_tile_slot(void *slot, u32 idx, u32 flag, u32 value, u32 p5, u32 p6, u32 p7);
void draw_slot_frame(void *slot, u32 idx, u32 rect, u32 kind);
void draw_slot_text(void *slot, u32 idx, u32 x, u32 y, void *text, u32 color);
void bg_slide_out(void);
void bg_slide_timer(struct Obj *obj);
void bg_restore_while_busy(struct Obj *obj);
void scroll_text_step(struct Obj *obj);
void timer_window_setup(void);
void update_voice_message(void);
void retract_window_panel(struct Obj *obj);
void release_tile_slot(void *obj, u8 idx);
void release_slot_object(u32 idx);
void *spawn_obj_by_id(u32 id, u32 variant, u32 attr, u32 mode);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void timer_object_state_db08(struct Obj *obj);
void battle_bg_scroll_callback(void);
extern u16 gUnk_02000048;

static inline void *world_slot4(void)
{
    return gWorld->slot4Tiles;
}

/* Pixel height of `rows` list rows (11 pixels each), stored in `dst`. */
#define LIST_PIXELS(dst, rows) \
    do                         \
    {                          \
        (dst) = (rows);        \
        (dst) *= 11;           \
    } while (0)

void draw_world_effect_rows(struct EffRow *obj)
{
    void *bank;
    s32 count;
    u8 *items;
    u16 scroll;
    s32 kind;
    s32 row;
    s32 idx;
    s32 item;
    u32 vslot;

    kind = obj->flags & 0xF;
    bank = gWorld->tileBank;
    row = obj->row;
    items = obj->items;
    switch (kind)
    {
    case 0:
        count = gWorld->count0;
        obj->count = count;
        break;
    case 1:
        count = gWorld->count1;
        obj->count = count;
        break;
    case 2:
        count = gWorld->count2;
        obj->count = count;
        break;
    }
    if (row == 0)
    {
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, bank, 0x10E0);
    }
    scroll = gWorld->scroll[kind];

    do
    {
        idx = (s16)scroll + row;
        if (idx >= count)
        {
            idx -= count;
        }
        item = items[idx];

        switch (kind)
        {
        case 0:
        {
            struct Fig *active = gWorld->active;
            u32 pal;

            if ((row == 0 && (active->unk11E & 0x1000)) || (row == 1 && (active->unk11E & 0x2000))
                || (row == 2 && (active->unk11E & 0x4000)))
            {
                pal = 3;
            }
            else
            {
                pal = 1;
            }
            draw_text(bank, 9, 0, (u16)(row * 0xB + 1), gTextLangTable[gSys.lang][item], pal);
            break;
        }
        case 1:
        {
            struct Fig *active = gWorld->active;
            struct Unit24 *rec = &gWorld->units[item];
            u32 pal;
            u32 y;
            u32 frame;

            if ((gWorld->tierBits >> (item << 1)) & 2)
            {
                frame = rec->unk11;
            }
            else
            {
                frame = rec->unk10;
            }
            if ((s32)frame > active->unkFC
                || (((active->unk11E & 0xF000) >> 12) & (item > 2 ? (item <= 5 ? 2 : 4) : 1)))
            {
                pal = 3;
            }
            else
            {
                pal = 1;
            }
            y = (u16)(row * 0xB + 1);
            draw_text(bank, 0xC, 0, y, *(u32 *)rec->names[gSys.lang], pal);
            vram_slots_draw_number(bank, 0xC, 0x60, y, frame, pal, 1, 0);
            break;
        }
        case 2:
        {
            u32 heroValue;
            u32 pal;
            u32 marked;
            s32 slot;
            u32 y;

            heroValue = ((struct ItemCounts *)gParty)->count[item];
            pal = 3;
            if (heroValue != 0)
            {
                pal = 1;
            }
            marked = 0;
            for (slot = 0; slot < 2; slot++)
            {
                struct Fig *fig = gWorld->figs[slot];

                if (fig == 0)
                {
                    continue;
                }
                switch (gItemTable[item].kind)
                {
                case 1:
                    if ((fig->unk7E & 6) == 2 && fig->unkF6 < fig->unkF8)
                    {
                        marked = 1;
                    }
                    break;
                case 3:
                    if ((fig->unk7E & 6) == 6)
                    {
                        marked = 1;
                    }
                    break;
                case 11:
                    if ((fig->unk7E & 6) == 2 && fig->unkFC < fig->unkFE)
                    {
                        marked = 1;
                    }
                    break;
                case 12:
                    if ((fig->unk7E & 6) == 2 && (fig->unkF6 < fig->unkF8 || fig->unkFC < fig->unkFE))
                    {
                        marked = 1;
                    }
                    break;
                case 2:
                    if ((fig->unk7E & 6) == 2)
                    {
                        switch (fig->unk12C)
                        {
                        default:
                            if ((fig->unk11E & 0xC00) != 0 && (fig->unk120 & 0x38000) != 0)
                            {
                                marked = 1;
                            }
                            break;
                        case 0x13:
                            if ((fig->unk11E & 0x800) == 0)
                            {
                                marked = 1;
                            }
                            break;
                        case 0x14:
                            if ((fig->unk11E & 0x400) == 0)
                            {
                                marked = 1;
                            }
                            break;
                        }
                        if ((fig->unk11E & 0xF1AB) != 0)
                        {
                            marked = 1;
                        }
                    }
                    break;
                case 13:
                case 14:
                    marked = 1;
                    break;
                }
            }
            if (marked == 0)
            {
                pal = 3;
            }
            y = (u16)(row * 0xB + 1);
            draw_text(bank, 0xF, 8, y, *gItemTable[item].names[gSys.lang], pal);
            vram_slots_draw_number(bank, 0xF, 0x78, y, heroValue, pal, 1, 0);
            break;
        }
        }

        row++;
        if (count <= row || row > 4)
        {
            if ((s32)obj->flags < 0)
            {
                s32 units;
                u32 height;

                obj->flags &= 0x7FFFFFFF;
                obj->row = 0;
                switch (kind)
                {
                case 0:
                {
                    u32 pixels;

                    LIST_PIXELS(pixels, gWorld->count0);
                    height = pixels + 8;
                    units = height >> 3;
                    break;
                }
                case 1:
                {
                    u32 pixels;

                    LIST_PIXELS(pixels, gWorld->count1);
                    height = pixels + 8;
                    units = height >> 3;
                    break;
                }
                case 2:
                {
                    u32 pixels;

                    LIST_PIXELS(pixels, gWorld->count2);
                    height = pixels + 8;
                    units = height >> 3;
                    break;
                }
                }
                set_tile_slot(gWorld->slot4Tiles, 2, 0, gSlotTableX[kind] + 1, gSlotTableZ[kind] + 1, gGaugeTableC[kind],
                              gGaugeTableD[kind] - 2 < units ? 9 : units + 2);
                draw_slot_frame(gWorld->slot4Tiles, 3, 2, 2);
                fill_slot(gWorld->slot4Tiles, 2, 0x90);
                obj->unk4 = copy_gauge_tiles;
            }
            else
            {
                copy_gauge_tiles(obj);
            }
            goto display;
        }
    } while ((u8)vcount_store(&vslot) <= 0x46);
    obj->row = row;
display:
    draw_obj_display(obj);
}

void set_world_effect(u32 flags);
/* Draws the sprites of one list panel (kind 0, 1 or 2) into OAM and moves its scroll position so the
 * cursor stays in view. kind 1 draws the single cursor sprite, kind 2 draws up to five item icons. */
void draw_obj_display(void *obj)
{
    struct EffRow *list = obj;
    s32 kind;
    s8 *scroll;
    s32 sel;

    kind = list->flags & 0xF;
    scroll = &gWorld->scroll[kind];
    switch (kind)
    {
    case 0:
        sel = gWorld->sel[0] & 0x7F;
        break;
    case 1:
    {
        u16 *oam;
        s32 top;

        sel = gWorld->sel[1] & 0x7F;
        oam = gSys.oamPtr;
        top = gSlotTableZ[1] * 8;
        *oam++ = ((gWorld->cursorRow[1] * 11 + top + 6) & 0xFF) | 0x4000;
        *oam++ = ((gSlotTableX[1] * 8 + 0x68) & 0x1FF) | 0x8000;
        *oam++ = 0xD09D;
        oam++;
        gSys.oamPtr = oam;
        break;
    }
    case 2:
    {
        u16 *oam;
        s32 shown;
        s32 i;

        oam = gSys.oamPtr;
        shown = gWorld->count2;
        if (shown > 5)
            shown = 5;
        for (i = 0; i < shown; i++)
        {
            s32 y = i * 11;
            s32 idx = *scroll + i;
            u8 *entry;
            u32 itemKind;

            if (idx >= gWorld->count2)
                idx -= gWorld->count2;
            entry = (u8 *)gItemTable + gWorld->items2[idx] * 16;
            itemKind = entry[2];
            *oam++ = (y + 0x21) & 0xFF;
            *oam++ = 0x6E;
            *oam = (itemKind + 0xA8) | (((itemKind == 5 || itemKind == 7) ? 1 : 0) + 11) << 12;
            oam += 2;
        }
        gSys.oamPtr = oam;
        sel = gWorld->sel[2] & 0x7F;
        break;
    }
    }
    if ((s16)list->count > 5)
    {
        u16 *oam;
        u16 x;
        u16 y;

        oam = gSys.oamPtr;
        x = (gSlotTableX[kind] + (gGaugeTableC[kind] >> 1)) * 8;
        y = gSlotTableZ[kind] * 8;
        *oam++ = y & 0xFF;
        *oam++ = x = (x + 8) & 0x1FF;
        *oam++ = 0xB0A7;
        oam++;
        *oam++ = (y + (gGaugeTableD[kind] - 1) * 8) & 0xFF;
        *oam++ = x | 0x2000;
        *oam++ = 0xB0A7;
        oam++;
        gSys.oamPtr = oam;
        if (gWorld->cursorRow[kind] == 0)
        {
            if (*scroll == (s16)list->count - 1 && sel == 0)
                return;
            if (sel < *scroll)
            {
                *scroll = sel;
                set_world_effect(list->flags);
            }
            else if (*scroll < sel - 4)
            {
                *scroll = sel;
                set_world_effect(list->flags);
            }
        }
        else if (gWorld->cursorRow[kind] == 4)
        {
            if (sel < *scroll && sel + (s16)list->count - 5 == *scroll)
            {
                (*scroll)++;
                if (*scroll >= (s16)list->count)
                    *scroll = 0;
                set_world_effect(list->flags);
            }
            else if (*scroll < sel - 4)
            {
                *scroll = sel - 4;
                set_world_effect(list->flags);
            }
        }
    }
}

/* Raster task that slides the timer window panel in, 3 lines a frame (obj->unk14 is the distance so
   far). Past 0x18 lines it snaps to 0x20, frees the timer's tile slots 4 and 5, sends the timer object
   to timer_object_state_db08 and leaves battle_bg_scroll_callback to fix the scroll. Each frame BG2/BG3
   scroll up with the panel and WIN0V/WIN1V get an 11-line band that follows it.
   gUnk_0200001A / gUnk_0200001E are the RAM copies of REG_BG2VOFS / REG_BG3VOFS. */
void slide_window_panel(struct Obj *obj)
{
    s32 height;
    s32 panelY;
    s32 h;
    s32 slide;
    s32 bottomOfs;
    s32 topOfs;
    s32 scrollA;
    s32 scrollB;
    u32 win;
    vu16 *bg2Scroll;
    vu32 *win0v;

    height = obj->unk14 + 3;
    obj->unk14 = height;
    if ((s16)height > 0x20)
    {
        obj->unk14 = 0x18;
    }
    else if ((s16)height > 0x18)
    {
        obj->unk14 = 0x20;
        if (gWorld->timerObj != 0)
        {
            release_tile_slot(world_slot4(), 4);
            release_tile_slot(world_slot4(), 5);
            gWorld->timerObj->unk4 = timer_object_state_db08;
        }
        obj->unkC = (struct Obj *)battle_bg_scroll_callback;
    }
    panelY = ((struct PanelInfo *)gWorld->timerObj->unkC)->unk16;
    REG_BG2VOFS = panelY - ((h = obj->unk14) + 6);
    REG_BG3VOFS = gUnk_0200001E - obj->unk14;

    /* WIN0V and WIN1V in one write: bottom edge in the low byte, top edge in the high byte. */
    win0v = (vu32 *)REG_ADDR_WIN0V;
    bg2Scroll = &gUnk_0200001A;
    scrollA = bg2Scroll[0];
    slide = (s16)obj->unk14;
    bottomOfs = slide - 0x99;
    win = scrollA - bottomOfs;
    scrollB = bg2Scroll[0];
    topOfs = slide - 0x8E;
    win |= (scrollB - topOfs) << 8;
    win |= ((bg2Scroll[0] - bottomOfs) | ((bg2Scroll[0] - topOfs) << 8)) << 16;
    *win0v = win;
}

/* Sets up the status panel in slot 4: clears the old tiles, draws the panel frame and its title, then starts the
   raster effect that slides the background out and back in once the panel is shown. */
void setup_status_panel(void)
{
    struct Obj *slideOut;
    u32 zero;

    zero = 0;
    release_slot4_tiles();
    set_tile_slot(world_slot4(), 0, zero, 0xD, zero, 0x12, 3);
    draw_slot_frame(world_slot4(), 1, 0, 0);
    draw_slot_text(world_slot4(), 0, 7, 6, (void *)zero, 0x91);
    slideOut = raster_line_add(bg_slide_out, 0, 0);
    slideOut->unk14 = 0x18;
    raster_line_add(bg_slide_timer, 2, 0)->unk8 = (struct Child *)slideOut;
    raster_line_add(bg_restore_while_busy, 0x18, 0)->unk8 = (struct Child *)slideOut;
}

static inline __typeof__(gWorld->timerObj) get_world_timerObj(void)
{
    return gWorld->timerObj;
}

/* Starts the timer's status panel when no timer task exists yet: the timer task (kept in gWorld->timerObj,
   flags0B bit 6 set), the raster line that slides the timer window in, and the window's WININ/WINOUT
   shadow values. Then a retract_window_panel raster line starting at 0x18. */
void create_status_objects(void)
{
    struct Obj *timerTask;
    struct Obj *windowLine;
    s32 flags;

    if (get_world_timerObj() == 0)
    {
        if (gWorld->timerObj == 0)
        {
            timerTask = task_create_list_4c(scroll_text_step, 0);
            gWorld->timerObj = timerTask;
            flags = gWorld->flags0B;
            flags |= 0x40;
            gWorld->flags0B = flags;
            windowLine = raster_line_add(timer_window_setup, 0x86, update_voice_message);
            gWorld->timerObj->unkC = windowLine;
            windowLine->unk16 = gUnk_0200001A;
            {
                register vu16 *win asm("r1") = (vu16 *)&gUnk_02000048;
                *win = 0x3F3F;
                win++;
                *win = 0x3F3B;
            }
        }
        raster_line_add(retract_window_panel, 0x88, 0)->unk14 = 0x18;
    }
}

/* Closes the window panel 3 pixels per frame: scrolls BG2 and BG3 with it and sets WIN0V to its edges
 * while it is open; once it has closed, marks the object as done (unk4 = 0). */
void retract_window_panel(struct Obj *obj)
{
    u16 prevHeight;
    s32 bgBase;
    s32 prevPlus3;
    s32 height;
    s32 y;
    s32 winTop;
    s32 winBottom;
    s32 leftEdge;
    s32 rightEdge;
    u32 winV;
    vu16 *shadow;
    vu32 *win0;

    prevHeight = obj->unk14;
    height = prevHeight - 3;
    obj->unk14 = height;
    if ((s16)height <= 0)
    {
        obj->unk4 = 0;
    }
    else
    {
        bgBase = ((struct PanelInfo *)gWorld->timerObj->unkC)->unk16;
        REG_BG2VOFS = bgBase - (prevPlus3 = prevHeight + 3);
        REG_BG3VOFS = gUnk_0200001E - obj->unk14;
        win0 = (vu32 *)REG_ADDR_WIN0V;
        shadow = &gUnk_0200001A;
        leftEdge = shadow[0];
        y = (s16)obj->unk14;
        winTop = y - 0x99;
        winV = leftEdge - winTop;
        rightEdge = shadow[0];
        winBottom = y - 0x8E;
        winV |= (rightEdge - winBottom) << 8;
        winV |= ((shadow[0] - winTop) | ((shadow[0] - winBottom) << 8)) << 16;
        *win0 = winV;
    }
}
/* Returns the marker task for world slot `index`, creating it on first use. Returns 0 if the slot has no
   figure. The marker follows the figure's panel; its speed depends on whether the second figure is
   present, and on whether the figure has no fixed position (unkEC == -1). */
struct Obj *spawn_slot_marker(u32 index)
{
    struct Fig *fig;
    struct Obj *marker;

    fig = gWorld->figs[index];
    if (fig == 0)
    {
        return 0;
    }
    if (gWorld->marks[index] != 0)
    {
        return gWorld->marks[index];
    }
    marker = list_add_task((u8 *)gWorld + 0x48, panel_slide_step);
    marker->unk8 = (struct Child *)fig;
    if (gWorld->figs[1] == 0)
    {
        marker->unk12 = 0x20;
    }
    else
    {
        if (fig->unkEC == -1)
        {
            marker->unk12 = 0x3C;
        }
        else
        {
            marker->unk12 = 4;
        }
    }
    marker->unk14 = 0xA0;
    marker->unk16 = 0;
    marker->unk18 = 0xFFFF;
    gWorld->marks[index] = marker;
    return marker;
}

u32 to_bcd(s32 value);
void battle_display_draw_number(u32 high, u32 low, s32 x, s32 y, u32 angle);

/* Draws the BCD number `value` as 8x8 digit sprites (tiles 0x49 + 2 * digit, palette 11) ending at x. */
static inline void draw_digits_49(u32 value, u32 x, s32 y)
{
    s16 *oam;

    y &= 0xFF;
    oam = (s16 *)gSys.oamPtr;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamPtr = (u16 *)oam;
}

/* Bit `bit` of `mask` is clear. */
static inline u8 bit_clear(s32 mask, s32 bit)
{
    return ((mask >> bit) ^ 1) & 1;
}

/* Draws the 8x8 icon sprite (tile 0x6F, palette pal) at x, y. */
static inline void draw_icon_6f(u32 x, s32 y, s32 pal)
{
    s16 *oam = (s16 *)gSys.oamPtr;

    y &= 0xFF;
    oam[0] = y | 0x4000;
    x &= 0x1FF;
    oam[1] = x | 0xC000;
    oam += 2;
    oam[0] = (pal << 12) | 0x6F;
    oam += 2;
    gSys.oamPtr = (u16 *)oam;
}

void draw_panel_values(struct Obj *obj)
{
    struct Fig *fig = (struct Fig *)obj->unk8;
    s32 pal;
    s32 x;
    s32 y;
    s32 numX;
    s32 nx;
    u16 *oam;
    u16 bits;
    u32 timer;
    s16 *bpMax;

    if (fig->unkEC == -1)
        pal = 11;
    else
        pal = 12;
    x = (s16)obj->unk12;
    y = (s16)obj->unk14;
    if (((struct Bits7E *)&fig->unk7E)->mode != 1 && (gWorld->flags0B & 0x80))
        return;
    {
        s16 *cur = (s16 *)&fig->unkFA;
        s16 *max = (s16 *)&fig->unkF6;

        if (*cur != *max)
            battle_display_draw_number(to_bcd(*cur), to_bcd(*max), x + 0x14, y - 6, (s16)obj->unk10);
        else
            draw_digits_49(to_bcd(*max), x + 0x14, y - 6);
    }
    bpMax = (s16 *)&fig->unkFC;
    if (fig->unk100 != fig->unkFC)
    {
        u32 hi;
        u32 lo;

        numX = x + 0x28;
        hi = to_bcd(fig->unk100);
        lo = to_bcd(*bpMax);
        if (fig->unkFC < 100)
        {
            nx = numX;
            if (fig->unkFC < 10)
                nx = x + 0x20;
        }
        else
        {
            nx = x + 0x30;
        }
        battle_display_draw_number(hi, lo, nx, y + 6, (s16)obj->unk10);
    }
    else
    {
        u32 bcd;

        numX = x + 0x28;
        bcd = to_bcd(*bpMax);
        if (fig->unkFC < 100)
        {
            nx = numX;
            if (fig->unkFC < 10)
                nx = x + 0x20;
        }
        else
        {
            nx = x + 0x30;
        }
        draw_digits_49(bcd, nx, y + 6);
    }
    timer = obj->unk10;
    if ((s16)obj->unk10 > 0)
    {
        obj->unk10 = timer - 6;
        if ((s16)(timer - 6) <= 0)
        {
            fig->unkFA = fig->unkF6;
            fig->unk100 = fig->unkFC;
            obj->unk10 = 0;
        }
    }
    else if (fig->unkFA != fig->unkF6 || fig->unk100 != fig->unkFC)
    {
        obj->unk10 = 0x3A;
    }
    if (gWorld->flags0B & 0x80)
        return;
    oam = gSys.oamPtr;
    bits = fig->unk11E & 0xFC;
    if (bits != 0)
    {
        u16 idx;
        s32 sel;

        if ((gWorld->unk2B0 & 0x3F) == 0x20)
        {
            do
            {
                u32 next = obj->unk18 + 1;

                obj->unk18 = next;
                if ((s16)next > 5)
                    obj->unk18 = 0;
            } while (bit_clear(bits >> 2, (s16)obj->unk18));
        }
        idx = obj->unk18;
        sel = (s16)obj->unk18;
        if (sel >= 0)
        {
            u16 *p = oam;
            s32 bob = 0;
            s32 frame;
            u32 bobAttr;
            u32 tileAttr;

            oam++;
            if ((gWorld->unk2B0 & 0x3F) < 0x20)
                bob = 1;
            bobAttr = ((y - 8 + (s8)((sel & 1) ? bob << 1 : -(bob << 1))) & 0xFF) | 0x8000;
            *p = bobAttr;
            *oam++ = (x + 0x27) & 0x1FF;
            frame = (s16)idx;
            *oam = ((frame & 1) * 2 + 0x95) | 0xC000;
            oam += 2;
            *oam++ = (y - 8) & 0xFF;
            *oam++ = ((x + 0x19) & 0x1FF) | 0x4000;
            tileAttr = ((frame / 2) * 4 + 0x89) | (frame <= 3 ? 0xB000 : 0xC000);
            *oam = tileAttr;
            oam += 2;
        }
    }
    else
    {
        obj->unk18 = 0xFFFF;
    }
    *oam++ = (y & 0xFF) | 0x4000;
    *oam++ = (x & 0x1FF) | 0xC000;
    *oam = (pal << 12) | 0x6F;
    gSys.oamPtr = oam + 2;
}

void draw_counter_display(struct Obj *obj)
{
    struct Fig *fig = (struct Fig *)obj->unk8;
    s32 pal;
    s32 x;
    s32 y;
    s32 cur;
    s32 max;
    s32 shown;
    s32 numX;
    s32 base;
    u32 bcd;
    s16 *oam;

    if (fig->unkEC == -1)
        pal = 11;
    else
        pal = 12;
    x = (s16)obj->unk12;
    y = (s16)obj->unk14;
    if (((struct Bits7E *)&fig->unk7E)->mode != 1 && (gWorld->flags0B & 0x80))
        return;
    if ((s16)obj->unk16 == 1)
    {
        cur = fig->unkFC;
        max = fig->unkFE;
        shown = fig->unk100;
    }
    else if ((s16)obj->unk16 == 2)
    {
        cur = fig->unkF6;
        max = fig->unkF8;
        shown = fig->unkFA;
    }
    if (shown != cur)
        battle_display_draw_number(to_bcd(shown), to_bcd(cur), x + 0x15, y + 4, (s16)obj->unk10);
    else
        draw_digits_49(to_bcd(cur), x + 0x15, y + 4);

    if ((s16)obj->unk10 > 0)
    {
        obj->unk10 -= 6;
        if ((s16)obj->unk10 <= 0)
        {
            fig->unkFA = fig->unkF6;
            fig->unk100 = fig->unkFC;
            obj->unk10 = 0;
        }
    }
    else if (fig->unkFA != fig->unkF6 || fig->unk100 != fig->unkFC)
    {
        obj->unk10 = 0x3A;
    }

    bcd = to_bcd(max);
    base = x + 0x29;
    if (max < 100)
    {
        numX = base;
        if (max < 10)
            numX = x + 0x21;
    }
    else
    {
        numX = x + 0x31;
    }
    {
        u32 value = bcd;
        s32 dx = numX;
        s32 dy = (y + 4) & 0xFF;

        oam = (s16 *)gSys.oamPtr;
        do
        {
            s32 tile = (value & 0xF) * 2 + 0x49;

            dx = (dx - 8) & 0x1FF;
            oam[0] = dy | 0x8000;
            oam[1] = dx;
            oam[2] = tile | 0xB000;
            oam += 4;
            value >>= 4;
        } while (value != 0);
        gSys.oamPtr = (u16 *)oam;
    }

    if (!(gWorld->flags0B & 0x80))
    {
        oam[0] = (y & 0xFF) | 0x4000;
        oam[1] = (x & 0x1FF) | 0xC000;
        oam += 2;
        oam[0] = (pal << 12) | 0x6F;
        oam += 2;
        gSys.oamPtr = (u16 *)oam;
    }
}

/* Slides a status panel up one step per frame while the world is in a slide mode (the low two
   bits of modeByte are 2 or 3), drawing its values. It stops at y 0x88 and then draws
   each frame without moving. The attached child's y follows the panel, unless its mode is 1. */
void panel_slide_step(struct Obj *obj)
{
    struct Child *child;
    u16 prevSlide;

    if ((((u32)gWorld->modeByte << 30) >> 30) > 1)
    {
        draw_panel_values(obj);
        prevSlide = obj->unk14;
        if ((s16)obj->unk14 > 0x88)
        {
            obj->unk14 = prevSlide - 4;
            child = obj->unk8;
            if (child != 0 && ((struct Bits7E *)&child->unk7E)->mode != 1)
            {
                child->unk10[1] = prevSlide + 0x14;
            }
            if ((s16)obj->unk14 > 0x88)
            {
                return;
            }
        }
        obj->unk14 = 0x88;
        obj->unk4 = draw_panel_values;
    }
}

/* Last step of a panel marker (its unk4 once the slide is over): moves the marker on 4 units a frame
 * until it passes 0x9F, nudging its child's position with it. Once it's past, it forgets its world
 * mark slot (marks[0], or marks[1] for the other figure) and stops (unk4 = 0). */
void panel_slide_end(struct Obj *obj)
{
    struct Obj **markSlot;
    struct Child *child;
    u16 prevSlide;

    draw_panel_values(obj);
    prevSlide = obj->unk14;
    if ((s16)obj->unk14 <= 0x9F)
    {
        obj->unk14 = prevSlide + 4;
        child = obj->unk8;
        if (child != 0 && ((struct Bits7E *)&child->unk7E)->mode != 1)
        {
            child->unk10[1] = prevSlide + 0x1C;
        }
        if ((s16)obj->unk14 <= 0x9F)
        {
            return;
        }
    }
    markSlot = &gWorld->marks[0];
    if (obj->unk8 == (*markSlot)->unk8)
    {
        *markSlot = 0;
    }
    else
    {
        gWorld->marks[1] = 0;
    }
    obj->unk4 = 0;
}

/* Keeps figure slot `index`'s display object in step with the world's state byte. The slot's object is
   created on first use; when the state changes, its sprite record is reloaded at the figure's position
   for the state's frame and its animation step is set. A zero state releases the slot. */
void update_slot_display(u32 index)
{
    struct Obj *obj;
    struct Obj *slot;
    struct Obj *created;
    struct World *world;
    struct Fig *fig;
    struct SlotChild *rec;
    s32 frame;
    s32 lastFrame;
    s32 storedState;
    u32 slotOffset;
    u8 *slotBase;
    u8 state;

    world = gWorld;
    slotOffset = index << 2;
    if ((world->flags0B & 8) != 0)
    {
        return;
    }
    {
        u8 *slots = (u8 *)world + 0x284;
        slot = *(struct Obj **)(slots + slotOffset);
    }
    if (slot != 0)
    {
        obj = slot;
    }
    else
    {
        created = list_add_task((u8 *)world + 0x48, step_slot_object);
        created->unk8 = (struct Child *)slot;
        created->unk16 = 0;
        slotBase = (u8 *)gWorld + 0x284;
        *(struct Obj **)(slotBase + slotOffset) = created;
        obj = created;
    }
    if (obj == 0)
    {
        return;
    }
    if (gWorld->stateByte == 0)
    {
        release_slot_object(index);
        return;
    }
    fig = gWorld->figs[index];
    state = gWorld->stateByte;
    if (state == 2)
    {
        frame = (fig->unk11E & 0x2000) ? 0x1D : 0x19;
    }
    else
    {
        frame = (fig->unk11E & 0x1000) ? 0x1B : 0x17;
    }
    if (frame > 3)
    {
        state |= 0x20;
    }
    lastFrame = frame - 1;
    frame = lastFrame - fig->unkEC;
    storedState = ((s32)((u32)obj->unk16 << 16) >> 17) & 0x1F;
    if (storedState == state)
    {
        return;
    }
    if (obj->unk8 != 0)
    {
        rec = (struct SlotChild *)obj->unk8;
    }
    else
    {
        rec = (struct SlotChild *)spawn_obj_by_id(0x7001, 0, 2, 1);
        obj->unk8 = (struct Child *)rec;
    }
    obj_load_record(rec, frame, -1, 0, 0);
    rec->unk0 = fig->unkD8 / 0x100 - 0xE;
    rec->unk2 = (fig->unkDC - fig->unkE0) / 0x100 - 0x34;
    ((struct Bits1F *)&rec->unk1F)->top = 1;
    ((struct Bits1F *)&rec->unk1F)->bits45 = 1;
    ((struct Bits1F *)&rec->unk1F)->mid = 1;
    ((struct Bits1F *)&rec->unk1F)->low = 1;
    if ((fig->unk11E & 0x300) != 0)
    {
        ((struct Bits11 *)&rec->unk11)->mode = 1;
    }
    storedState = ((s32)((u32)obj->unk16 << 16) >> 17) & 0xF;
    if (storedState == gWorld->stateByte)
    {
        if ((s16)rec->unk4 == 0x100)
        {
            sprite_entry_update((struct SlotChild *)rec);
            obj->unk4 = clear_slot_entry;
        }
        else
        {
            ((struct Bits12 *)&rec->unk12)->bit4 = 1;
            obj->unk4 = step_slot_object;
        }
    }
    else
    {
        rec->unk6 = 0x400;
        rec->unk4 = 0x400;
        ((struct Bits12 *)&rec->unk12)->bit4 = 1;
        obj->unk4 = step_slot_object;
    }
    obj->unk16 = (state << 1) | index;
}

// Idle state of a figure's slot marker (after step_slot_object has shrunk it to full size): keeps the
// sprite semi-transparent (OBJ mode 1) unless flags2BF bit 0 is set and the figure has no 0x300 status,
// and frees the marker when the world is shutting slots down or the figure leaves marker mode 1.
void clear_slot_entry(struct Obj *obj)
{
    struct SlotChild *sprite;
    struct Fig *fig;
    struct Obj *marker;
    s16 slot;
    s32 translucent;
    s32 slotIdx;

    slot = obj->unk16 & 1;
    if ((gWorld->flags0B & 0x80) != 0)
    {
        marker = gWorld->slotObjs[slot];
        if (marker != 0)
        {
            obj_release_node(marker->unk8);
            gWorld->slotObjs[slot] = 0;
            marker->unk4 = 0;
        }
    }
    else
    {
        if (gWorld->slotObjs[slot] == 0)
        {
            return;
        }
        fig = gWorld->figs[slot];
        sprite = (struct SlotChild *)obj->unk8;
        if ((gWorld->flags2BF & 1) == 0 || (fig->unk11E & 0x300) != 0)
        {
            translucent = 1;
        }
        else
        {
            translucent = 0;
        }
        ((struct Bits11 *)&sprite->unk11)->mode = translucent;
        if (((struct Bits7E *)&fig->unk7E)->mode == 1)
        {
            return;
        }
        slotIdx = slot;
        marker = gWorld->slotObjs[slotIdx];
        if (marker != 0)
        {
            obj_release_node(marker->unk8);
            gWorld->slotObjs[slot] = 0;
            marker->unk4 = 0;
        }
    }
}

/* Per-frame step of a slot object. While world flag 0x80 is set, it releases the slot's child (gWorld->slotObjs,
   picked by obj->unk16 & 1) and clears that slot. Otherwise it shrinks the child's scale by 0x40 a frame (8.8,
   0x100 = 1.0) down to 1.0, where it clears the flag bit and switches to clear_slot_entry, then updates the sprite. */
void step_slot_object(struct Obj *obj)
{
    struct SlotChild *child;
    struct Obj *slotObj;
    s32 slot;
    s32 scale;

    if (gWorld->flags0B & 0x80)
    {
        slot = obj->unk16 & 1;
        slotObj = gWorld->slotObjs[slot];
        if (slotObj != 0)
        {
            obj_release_node(slotObj->unk8);
            gWorld->slotObjs[slot] = 0;
            slotObj->unk4 = 0;
        }
    }
    else
    {
        child = (struct SlotChild *)obj->unk8;
        scale = child->unk6 - 0x40;
        child->unk6 = scale;
        child->unk4 = scale;
        if ((s16)scale <= 0x100)
        {
            child->unk6 = 0x100;
            child->unk4 = 0x100;
            ((struct Bits12 *)&child->unk12)->bit4 = 0;
            obj->unk4 = clear_slot_entry;
        }
        sprite_entry_update(child);
    }
}

/* Moves actor's target to the figure the player's d-pad points at: among the live figures, the
   nearest one ahead of the current target in the pressed direction (0x40 up, 0x80 down, 0x20
   left, 0x10 right), else the nearest behind it. Mode 1, 3 and 0x81 pick the actor's own
   figures and the default target. Returns 1. */
u32 pick_target_by_input(struct Fig *actor, s32 mode)
{
    struct Fig *target;
    struct Fig *self;
    struct Fig *cand;
    s32 targetX;
    s32 targetY;
    struct Fig *bestAhead;
    struct Fig *bestBehind;
    s32 bestBehindScore;
    s32 bestScore;
    s32 i;
    s32 k;
    s32 along;
    s32 across;
    s32 state;
    s32 distSq;
    s32 score;

    target = actor->target;

    for (i = 0; i < 8; i++)
    {
        cand = gWorld->actors[i];
        if ((cand->unk7E & 6) == 4)
        {
            bestAhead = cand;
        }
    }

    if (mode == 3)
    {
        if (target == 0)
        {
            if (gSys.repeat & 0x80)
            {
                target = fig_handle(candidate_for_slot(actor));
            }
        }
        else if (gSys.repeat & 0x40)
        {
            target = 0;
        }
    }
    else if (mode == 1)
    {
        self = fig_handle(actor);
        if (target == self && (gSys.repeat & 0x40))
        {
            target = 0;
        }
        else if (target == 0)
        {
            if (gSys.repeat & 0x80)
            {
                target = self;
            }
        }
        else if (gSys.repeat & 0xF0)
        {
            if (gWorld->figs[1] != 0 && target == fig_handle(gWorld->figs[0]))
            {
                if ((gWorld->figs[1]->unk7E & 6) == 2)
                {
                    target = fig_handle(gWorld->figs[1]);
                }
            }
            else if ((gWorld->figs[0]->unk7E & 6) == 2)
            {
                target = fig_handle(gWorld->figs[0]);
            }
        }
    }
    else if (mode == 0x81)
    {
        if (gSys.repeat & 0x40)
        {
            target = 0;
        }
        else if (gSys.repeat & 0x80)
        {
            target = fig_handle(actor);
        }
    }
    else if (target == 0)
    {
        if (gSys.repeat & 0x10)
        {
            target = gWorld->defaultTarget;
        }
    }
    else
    {
        targetX = target->unk38 / 0x100 + target->part->body->ofsX;
        targetY = target->unk3C / 0x100 + target->part->body->ofsY;

        bestBehindScore = 0;
        bestScore = 0x7FFFFFFF;
        bestBehind = 0;
        bestAhead = 0;

        if (gSys.repeat & 0x40)
        {
            for (k = 0; k < 8; k++)
            {
                cand = gWorld->actors[k];
                state = cand->unk7E & 6;
                if (state == 6)
                {
                    continue;
                }
                along = targetY - cand->unk44 / 0x100 - cand->body->ofsY;
                across = cand->unk40 / 0x100 + cand->body->ofsX - targetX;
                if ((cand->unk110 & 0x20) == 0 && state == 4)
                {
                    distSq = along * along + across * across;
                    if (along > 0)
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(along * along, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }
        else if (gSys.repeat & 0x80)
        {
            for (k = 0; k < 8; k++)
            {
                cand = gWorld->actors[k];
                state = cand->unk7E & 6;
                if (state == 6)
                {
                    continue;
                }
                along = cand->unk44 / 0x100 + cand->body->ofsY - targetY;
                across = cand->unk40 / 0x100 + cand->body->ofsX - targetX;
                if ((cand->unk110 & 0x20) == 0 && state == 4)
                {
                    distSq = along * along + across * across;
                    if (along > 0)
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(along * along, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }
        else if (gSys.repeat & 0x20)
        {
            if (target == gWorld->defaultTarget)
            {
                target = 0;
            }
            else
            {
                for (k = 0; k < 8; k++)
                {
                    cand = gWorld->actors[k];
                    state = cand->unk7E & 6;
                    if (state == 6)
                    {
                        continue;
                    }
                    along = targetX - cand->unk40 / 0x100 - cand->body->ofsX;
                    across = cand->unk44 / 0x100 + cand->body->ofsY - targetY;
                    if ((cand->unk110 & 0x20) == 0 && state == 4)
                    {
                        distSq = along * along + across * across;
                        if (along > 0)
                        {
                            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(distSq, along);
                            if (bestScore > score)
                            {
                                bestScore = score;
                                bestAhead = cand;
                            }
                        }
                        else
                        {
                            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(along * along, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distSq));
                            if (score > bestBehindScore)
                            {
                                bestBehindScore = score;
                                bestBehind = cand;
                            }
                        }
                    }
                }
            }
        }
        else if (gSys.repeat & 0x10)
        {
            for (k = 0; k < 8; k++)
            {
                cand = gWorld->actors[k];
                state = cand->unk7E & 6;
                if (state == 6)
                {
                    continue;
                }
                along = cand->unk40 / 0x100 + cand->body->ofsX - targetX;
                across = cand->unk44 / 0x100 + cand->body->ofsY - targetY;
                if ((cand->unk110 & 0x20) == 0 && state == 4)
                {
                    distSq = along * along + across * across;
                    if (along > 0)
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(along * along, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }

        if (bestAhead != 0)
        {
            target = fig_handle(bestAhead);
        }
        else if (bestBehind != 0)
        {
            target = fig_handle(bestBehind);
        }
    }

    actor->target = target;
    return 1;
}
