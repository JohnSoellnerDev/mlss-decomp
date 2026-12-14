#include "global.h"
#include "ram_routines.h"

/* A background layer of a menu screen (16 bytes). The first one of a screen is its slider,
 * which uses pos and state the same way. */
struct BgLayer
{
    s16 x;        /* horizontal scroll */
    s16 pos;      /* vertical scroll */
    u16 charBase; /* above 0x8000: second character bank; bits 11-15: screen block */
    s16 target;   /* where state 1 stops (0: no target) */
    s16 end;      /* position set by state 2, state 3 runs back from it */
    s8 step;
    s8 stepBack;
    u8 state;
    u8 on;        /* set once the layer was switched on in DISPCNT */
    u8 fillerE[2];
};

/* The object a menu screen belongs to, as far as screen_pending_redraw reads it. */
struct ScreenOwner
{
    u8 filler0[0x208];
    u8 filler208 : 2;
    u32 lead : 1;     /* which bro leads */
    u8 filler208b : 1;
    u8 together : 1; /* the bros move together */
    u8 filler208c : 3;
};

/* screen->view->ref->info->vramBase: what the text buffers' addresses are offset by from VRAM. */
struct ScreenVramInfo
{
    u8 filler0[0x194];
    u32 vramBase;
};

struct ScreenVramRef
{
    u8 filler0[4];
    struct ScreenVramInfo *info;
};

struct ScreenView
{
    u8 filler0[0x28];
    struct ScreenVramRef *ref;
};

/* A menu screen, as far as its transitions use it. */
struct MenuScreen
{
    u8 filler0[0x14];
    struct ScreenOwner *owner;
    u8 filler18[0x24 - 0x18];
    struct ScreenView *view;
    u8 filler28[0x88 - 0x28];
    struct BgLayer *layers; /* the slider, then the layers of BG2, BG1 and BG0 */
    u8 items[0xA6 - 0x8C];   /* item page 0: gItemTable ids */
    u8 badges[0xDA - 0xA6];  /* item page 1: gSymbolTable ids */
    u8 pieces[0xDE - 0xDA];  /* item page 2: gStringTable12 ids */
    u8 gear[0x10C - 0xDE];   /* gear kind 0: gRowTable ids */
    u8 gearC[0x138 - 0x10C]; /* gear kind 1: gRowTableC ids */
    u8 gear8[0x14F - 0x138]; /* gear kind 2: gRowTable8 ids */
    u8 transState;
    u8 filler150[0x152 - 0x150];
    u8 transPending;
    u8 pendingStep;
    u8 transActive;
    u8 transTicks;
    u8 filler156[0x15C - 0x156];
    void *heap; /* free list the text buffers come from */
    u8 filler160[0x164 - 0x160];
    s16 slideSpeed;
    u8 filler166;
    u8 slidePhase;
    u8 filler168[0x17E - 0x168];
    u16 dispcnt;
    u8 filler180[0x189 - 0x180];
    u8 textIndex;
    u8 textIndexB;
    u8 slots[3];     /* per item page: entry under the cursor, bit 7 a mark */
    u8 slotShift[3]; /* per item page: rows the list is scrolled by */
    u8 slotCount[3]; /* per item page: number of entries */
    u8 cursor;       /* the item page shown */
    u8 filler195[0x19E - 0x195];
    u8 gearMode;     /* bits 0-6 the gear kind, bit 7 set while the gear list is open */
    u8 member;       /* the bro whose gear is shown */
    u8 filler1A0;
    u8 gearCount[3]; /* entries per gear kind */
    u8 gearCursor;
    u8 gearScroll;
    u8 filler1A6[0x1BC - 0x1A6];
    u8 statusMember; /* the bro whose gear the status page shows */
    u8 filler1BD[0x1C8 - 0x1BD];
    u16 bg3Base; /* bits 11-15: BG3 screen block */
    u16 bg2Base; /* bits 11-15: BG2 screen block */
    u8 filler1CC[0x220 - 0x1CC];
    u16 *tilemap;
    u8 filler224[0x24C - 0x224];
    u8 *textA; /* text buffers (screen_pending_redraw) */
    u8 *textB;
    u8 *textC;
};

/* The VRAM address the text buffers are offset by. */
#define TEXT_VRAM_BASE(s) ((s)->view->ref->info->vramBase)

/* One bro's record in the party data. */
struct PartyBro
{
    u8 filler0[0xE];
    u16 hp;
    u8 filler10[0x31 - 0x10];
    u8 gearC; /* gRowTableC id (0xFF: none) */
    u8 gear;  /* gRowTable id */
    u8 gear8; /* gRowTable8 id */
    u8 filler34[0x3C - 0x34];
};

/* The party data gParty points to: the bros, then how many of each item and gear they carry. */
struct PartyData
{
    struct PartyBro bros[2];
    u8 filler78[0x8A - 0x78];
    u8 items[0xAA - 0x8A];       /* per gItemTable entry */
    u8 pieces[0xBA - 0xAA];      /* per gStringTable12 entry */
    u8 gearCCount[0xF2 - 0xBA];  /* per gRowTableC entry */
    u8 gearCount[0x12A - 0xF2];  /* per gRowTable entry */
    u8 gear8Count[0x40];         /* per gRowTable8 entry */
};
extern struct PartyData *gParty;

/* A 16-byte gItemTable entry: per language, its texts (name, description) at +0xC. */
struct ItemEntry
{
    u8 filler0[4];
    u8 flags4; /* bit 0: usable here */
    u8 filler5[0xC - 0x5];
    u8 ***names;
};

/* A 12-byte gSymbolTable / gStringTable12 entry. */
struct TextRow12
{
    u8 ***names;
    u8 filler4[0xC - 0x4];
};

/* A 20-byte gRowTable / gRowTableC entry. */
struct GearRow
{
    u8 ***names;
    u8 filler4[0xA - 0x4];
    u8 icon;  /* gTileInfoTbl index */
    u8 fillerB[0x11 - 0xB];
    u8 bros;  /* bit n: bro n can wear it */
    u8 filler12[0x14 - 0x12];
};

/* An 8-byte gRowTable8 entry. */
struct Gear8Row
{
    u8 ***names;
    u8 icon;
    u8 filler5[3];
};

/* An 8-byte gTileInfoTbl entry. */
struct TileInfo
{
    u8 ***names;
    u8 wide;
    u8 filler5[3];
};

/* The 42 page titles of one language. */
struct ScreenTextList
{
    u8 *text[42];
};

extern struct ScreenTextList *gScreenRedrawLangList[];
extern const struct ItemEntry gItemTable[];
extern const struct TextRow12 gSymbolTable[];
extern const struct TextRow12 gStringTable12[];
extern const struct GearRow gRowTable[];
extern const struct GearRow gRowTableC[];
extern const struct Gear8Row gRowTable8[];
extern const struct TileInfo gTileInfoTbl[];
extern u8 gSys[];
extern u8 gSysLang;

void draw_text(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void vram_slots_draw_number(u8 *base, u8 maxTiles, u16 x, u16 y, u32 value, u8 palette, u32 align, u32 font);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void free_list_move(void *head, void *block);
void *free_list_alloc(void *heap, u32 size);
u32 vram_tile_index(u32 addr);
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 first, u8 flag);
u32 text_slot_status(u8 id);

#define MEM_FILL(dst, size) MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, dst, size)

/* Shadows of the display registers, copied to the hardware each frame. */
extern u16 gUnk_02000004; /* DISPSTAT */
extern u16 gUnk_02000008; /* BG0CNT, followed by BG1CNT-BG3CNT */
extern u16 gUnk_0200000C; /* BG2CNT */
extern u16 gUnk_0200000E; /* BG3CNT */
extern u16 gUnk_02000010; /* BG0HOFS, followed by the other scroll registers */
extern u16 gUnk_02000014; /* BG1HOFS */
extern u16 gUnk_02000040; /* WIN0H, followed by WIN1H, WIN0V, WIN1V, WININ, WINOUT */
extern u16 gUnk_02000044; /* WIN0V */

extern u8 *gUnk_03000FC0;
extern u8 window_irq_callback[];

u8 test_flag(u8 *table, u8 *tableB, u16 id);
void set_irq_callback(u32 kind, void *handler);

/* One step of the screen's slider. State 1 moves it down to 0 (then state 2, result 1),
 * state 3 moves it up to 0x60 (past 0x5F: state 0, result 2). The speed grows by one per
 * step while the phase is 0, shrinks while it is 6; reaching 8 advances the phase. */
u32 obj_slide_step(struct MenuScreen *obj)
{
    u32 result = 0;
    struct BgLayer *slide = obj->layers;

    if (slide->state == 0)
        return 0;

    switch (slide->state)
    {
    case 1:
        if (slide->pos > 0)
        {
            if (slide->pos - obj->slideSpeed < 0)
                slide->pos = 0;
            else
                slide->pos -= obj->slideSpeed;
            if (obj->slidePhase == 0)
                obj->slideSpeed++;
            else if (obj->slidePhase == 6)
                obj->slideSpeed--;
            if (obj->slideSpeed <= 0)
                obj->slideSpeed = 1;
            else if (obj->slideSpeed == 8 && ++obj->slidePhase == 6)
                obj->slideSpeed = 7;
        }
        else
        {
            obj->slideSpeed = 0x80;
            obj->layers->state = 2;
            result = 1;
        }
        break;
    case 3:
        if (slide->pos <= 0x5F)
        {
            slide->pos += obj->slideSpeed;
            if (obj->layers->pos > 0x60)
                obj->layers->pos = 0x60;
            if (obj->slidePhase == 0)
                obj->slideSpeed++;
            else if (obj->slidePhase == 6)
                obj->slideSpeed--;
            if (obj->slideSpeed <= 0)
                obj->slideSpeed = 1;
            else if (obj->slideSpeed == 8 && ++obj->slidePhase == 6)
                obj->slideSpeed = 7;
        }
        else
        {
            obj->slideSpeed = 0x80;
            obj->layers->state = 0;
            result = 2;
        }
        break;
    }
    return result;
}

/* Moves a background layer of a menu screen. State 1 runs the position towards target (or,
 * without a target, counts it up past step), state 2 switches the layer on (or off again once it
 * is back at 0) and writes its BGxCNT, state 3 runs the position back to 0 by stepBack. Returns 1
 * when the layer came to rest (state 0). */
u32 bg_layer_step(struct MenuScreen *screen, struct BgLayer *layer, u8 bg)
{
    u32 result = 0;

    switch (layer->state)
    {
    case 1:
        if (layer->target == 0)
        {
            if (++layer->pos > layer->step)
                layer->state = 2;
        }
        else if ((layer->target < 0 && layer->pos > layer->target)
                 || (layer->target > 0 && layer->pos < layer->target))
        {
            layer->pos += layer->step;
            if ((layer->target < 0 && layer->pos < layer->target)
                || (layer->target > 0 && layer->pos > layer->target))
                layer->pos = layer->target;
        }
        else
        {
            layer->state = 2;
        }
        break;
    case 2:
    {
        u16 bank = layer->charBase > 0x8000 ? 0x8000 : 0;
        u16 *disp;

        layer->state = 3;
        layer->pos = layer->end;
        if (layer->on)
        {
            if (layer->pos == 0 && (*(disp = &screen->dispcnt) & (0x100 << bg)))
            {
                *disp -= 0x100 << bg;
                layer->state = 0;
                result = 1;
                break;
            }
        }
        else
        {
            disp = &screen->dispcnt;
            *disp |= 0x100 << bg;
            layer->on = 1;
        }
        ((u16 *)0x02000008)[bg] = ((layer->charBase >> 11) << 8) | 2 | ((bank >> 14) << 2);
        break;
    }
    case 3:
        if ((layer->end > 0 && layer->pos > 0) || (layer->end < 0 && layer->pos < 0))
        {
            layer->pos += layer->stepBack;
            if ((layer->end > 0 && layer->pos <= 0) || (layer->end < 0 && layer->pos >= 0))
                layer->pos = 0;
        }
        else
        {
            layer->state = 0;
            result = 1;
        }
        break;
    }
    return result;
}

/* WIN0V follows the BG2 layer: it opens from the top while the layer is above its rest
 * position and from the bottom while it is below. */
static inline void win0v_follow_layer(struct MenuScreen *obj)
{
    s32 pos = obj->layers[1].pos;
    u16 h = pos < 0 ? -pos : pos;

    if (pos <= 0)
        gUnk_02000044 = h;
    else
        gUnk_02000044 = ((0xA0 - h) << 8) | 0xA0;
}

/* The transition state machine of a menu screen (state transState): slides the slider and the
 * BG1/BG2 layers in or out, opens the windows and sets up the background registers, then copies
 * the layers' scroll values and the screen's DISPCNT into the shadows. */
void menu_transition_step(struct MenuScreen *obj)
{
    u32 slide;
    vu16 *win;
    vu16 *ofs;

    switch (obj->transState)
    {
    case 0:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0x60;
    {
        vu16 *cnt = (vu16 *)&gUnk_0200000E;

        *cnt = ((obj->bg3Base >> 11) << 8) | 3;
        cnt--;
        *cnt = ((obj->bg2Base >> 11) << 8) | 2;
    }
        gUnk_02000008 = 0x1A08;
        obj->dispcnt = 0x1D40;
        obj->transActive = 0;
        break;
    case 6:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 1;
            obj->dispcnt = 0x1F40;
            break;
        case 2:
            obj->transState = 0;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 1:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        *(vu16 *)0x0200000E = ((obj->bg3Base >> 11) << 8) | 3;
        *(vu16 *)0x0200000C = ((obj->layers[1].charBase >> 11) << 8) | 2;
        *(vu16 *)0x0200000A = ((obj->layers[2].charBase >> 11) << 8) | 2;
        obj->dispcnt = 0x1F40;
        obj->transActive = 0;
        break;
    case 8:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 2;
            win = (vu16 *)&gUnk_02000040;
            *win = 0x849;
            win += 2;
            *win = 0x1051;
            win--;
            *win = 0x50;
            win += 2;
            *win = 0x59;
            win++;
            *win = 0xF19;
            win++;
            *win = 0x1F1F;
            obj->dispcnt = 0x7F40;
            set_irq_callback(2, window_irq_callback);
            REG_IME = 0;
            gUnk_02000004 |= 8;
            REG_IE |= 1;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            obj->transState = 0;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 10:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 3;
            win = (vu16 *)&gUnk_02000040;
            *win = 0x849;
            win += 2;
            *win = 0x1051;
            win--;
            *win = 0x50;
            win += 2;
            *win = 0x59;
            win++;
            *win = 0xF19;
            win++;
            *win = 0x1F1F;
            obj->dispcnt = 0x7F40;
            set_irq_callback(2, window_irq_callback);
            REG_IME = 0;
            gUnk_02000004 |= 8;
            REG_IE |= 1;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            obj->transState = 0;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 2:
    case 3:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        *(vu16 *)0x0200000E = ((obj->bg3Base >> 11) << 8) | 3;
        *(vu16 *)0x0200000C = ((obj->layers[1].charBase >> 11) << 8) | 2;
        *(vu16 *)0x0200000A = ((obj->layers[2].charBase >> 11) << 8) | 2;
        obj->dispcnt = 0x7F40;
        obj->transActive = 0;
        break;
    case 12:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
            bg_layer_step(obj, &obj->layers[3], 0);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 4;
            if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
                obj->dispcnt = 0x1F40;
            else
                obj->dispcnt = 0x1E40;
            break;
        case 2:
            obj->transState = 0;
            MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x06008000, 0x7800);
            obj->transPending = 1;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 4:
    {
        vu16 *cnt;

        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        *(vu16 *)&gUnk_0200000E = ((obj->bg3Base >> 11) << 8) | 3;
        cnt = (vu16 *)&gUnk_0200000C;
        *cnt = ((obj->layers[1].charBase >> 11) << 8) | 0xA;
        cnt--;
        *cnt = (((obj->layers[2].charBase >> 11) & 0x1F) << 8) | 0xA;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
        {
            gUnk_02000008 = (((obj->layers[3].charBase >> 11) & 0x1F) << 8) | 0xA;
            obj->dispcnt = 0x1F40;
        }
        else
        {
            obj->dispcnt = 0x1E40;
        }
        obj->transActive = 0;
        break;
    }
    }

    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
    {
        ofs = (vu16 *)&gUnk_02000010;
        *ofs = (u8)(u16)obj->layers[3].x;
        ofs++;
        *ofs = (u8)(u16)obj->layers[3].pos;
    }
    ofs = (vu16 *)&gUnk_02000014;
    *ofs = (u8)(u16)obj->layers[2].x;
    ofs++;
    *ofs = (u8)(u16)obj->layers[2].pos;
    ofs++;
    *ofs = (u8)obj->layers[1].x;
    ofs++;
    *ofs = (u8)obj->layers[1].pos;
    ofs++;
    *ofs = (u8)obj->layers[0].x;
    ofs++;
    *ofs = (u8)obj->layers[0].pos;
    ofs -= 15;
    *ofs = obj->dispcnt;
}

/* Row offset of the second status line: 0 when the flag is set, -6 otherwise. */
static inline s32 status_row_shift(u8 set)
{
    return set * 6 - 6;
}

/* Redraws a part of a menu screen per frame while transPending is set: 2 frees the text buffers of
 * the page (transState), 3 allocates them and maps them into the tilemap, 1 draws the page's texts
 * into them (pendingStep counts the frames of that). Then queues the tilemap for VRAM. */
void screen_pending_redraw(struct MenuScreen *screen)
{
    struct ScreenOwner *owner = screen->owner;

    switch (screen->transState)
    {
    case 0:
    {
        u32 step = screen->transPending;

        if (step == 1)
        {
            struct ScreenTextList *texts = gScreenRedrawLangList[gSys[0x8C0]];

            MEM_FILL(screen->textA, 0xA20);
            if (!test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) && screen->textIndex == screen->textIndexB)
                draw_text(screen->textA, 0x1B, 0, 6, texts->text[screen->textIndex + step], step);
            else
                draw_text(screen->textA, 0x1B, 0, 6, texts->text[screen->textIndex], 1);
            dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(screen->textA, 0xA20);
            free_list_move(screen->heap, screen->textA - TEXT_VRAM_BASE(screen));
            MEM_FILL(screen->tilemap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->heap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textA, 0xA20);
            MEM_FILL(screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->tilemap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->transPending = 0;
        break;
    }
    case 6:
        if (screen->transPending == 2)
        {
            MEM_FILL(screen->textB, 0x1440);
            free_list_move(screen->heap, screen->textB - TEXT_VRAM_BASE(screen));
            fill_tile_rect(screen->tilemap, 0x30, 8, 0x12, 9, 0, 0);
        }
        else if (screen->transPending == 3)
        {
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0x1440) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0x1440);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0x1440);
            fill_tile_rect(screen->tilemap, 0x30, 8, 0x12, 9,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->transPending = 1;
        screen->pendingStep = 1;
        break;
    case 1:
    {
        u32 step = screen->transPending;

        if (step == 1)
        {
            s32 idx = (screen->slots[screen->cursor] & 0x7F) - screen->slotShift[screen->cursor];
            u8 y;
            s32 row;
            u8 *lang;

            if (idx < 0)
                idx = screen->slotCount[screen->cursor] + (screen->slots[screen->cursor] & 0x7F)
                    - screen->slotShift[screen->cursor];
            y = 6;
            if (screen->pendingStep == 1)
            {
                MEM_FILL(screen->textA, 0xA20);
                if (screen->cursor == 0 && screen->slotCount[0] != 0)
                    draw_text(screen->textA, 0x1B, 0, 6,
                        gItemTable[screen->items[screen->slots[screen->cursor] & 0x7F]].names[gSys[0x8C0]][1], 1);
                else if (screen->cursor == 1 && screen->slotCount[1] != 0)
                    draw_text(screen->textA, 0x1B, 0, y,
                        gSymbolTable[screen->badges[screen->slots[screen->cursor] & 0x7F]].names[gSys[0x8C0]][1], 1);
                else if (screen->cursor == 2 && screen->slotCount[2] != 0)
                    draw_text(screen->textA, 0x1B, 0, y,
                        gStringTable12[screen->pieces[screen->slots[screen->cursor] & 0x7F]].names[gSys[0x8C0]][1], 1);
                dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
            }
            if (screen->pendingStep == 1)
                MEM_FILL(screen->textB, 0x1440);
            for (row = 0, lang = &gSysLang; row < (screen->slotCount[screen->cursor] > 5 ? 6 : screen->slotCount[screen->cursor]); row++)
            {
                u16 savedHp = 0;
                s32 pal = 1;
                u8 ids[3] = { screen->items[idx], screen->badges[idx], screen->pieces[idx] };

                if (screen->cursor == 0)
                {
                    if ((screen->slots[screen->cursor] & 0x80) && screen->slotShift[screen->cursor] != row)
                        pal = 3;
                    if (!owner->together)
                    {
                        savedHp = gParty->bros[owner->lead ^ 1].hp;
                        gParty->bros[owner->lead ^ 1].hp = 0;
                    }
                    if (text_slot_status(ids[screen->cursor]) == 0xFF)
                        pal = 3;
                    if (gParty->bros[owner->lead ^ 1].hp == 0)
                        gParty->bros[owner->lead ^ 1].hp = savedHp;
                    if (!(gItemTable[ids[screen->cursor]].flags4 & 1))
                        pal = 3;
                }
                if (screen->cursor == 0)
                {
                    if (screen->pendingStep == 1)
                        vram_slots_draw_number(screen->textB, 0x12, 0x90, row * 11, gParty->items[ids[screen->cursor]], pal, 1, 0);
                    if (screen->pendingStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11, gItemTable[ids[screen->cursor]].names[*lang][0], pal);
                }
                else if (screen->cursor == 1)
                {
                    if (screen->pendingStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11, gSymbolTable[ids[screen->cursor]].names[*lang][0], pal);
                }
                else if (screen->cursor == 2)
                {
                    if (screen->pendingStep == 1)
                        vram_slots_draw_number(screen->textB, 0x12, 0x90, row * 11, gParty->pieces[ids[screen->cursor]], pal, 1, 0);
                    if (screen->pendingStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11, gStringTable12[ids[screen->cursor]].names[*lang][0], pal);
                }
                idx++;
                if (idx >= screen->slotCount[screen->cursor])
                    idx = 0;
            }
            if (screen->pendingStep == 2)
                dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0x1440, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(screen->textA, 0xA20);
            free_list_move(screen->heap, screen->textA - TEXT_VRAM_BASE(screen));
            MEM_FILL(screen->textB, 0x1440);
            free_list_move(screen->heap, screen->textB - TEXT_VRAM_BASE(screen));
            MEM_FILL(screen->tilemap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->heap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textA, 0xA20);
            MEM_FILL(screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->tilemap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0x1440) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0x1440);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0x1440);
            fill_tile_rect(screen->tilemap, 0x30, 8, 0x12, 9,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        if (screen->pendingStep == 0 || screen->pendingStep == 2)
        {
            screen->transPending = 0;
            screen->pendingStep = 0;
        }
        else
        {
            screen->pendingStep++;
        }
        break;
    }
    case 8:
    {
        u8 step = screen->transPending;

        if (step == 2)
        {
            MEM_FILL(screen->textB, 0x1980);
            free_list_move(screen->heap, screen->textB - TEXT_VRAM_BASE(screen));
            fill_tile_rect(screen->tilemap, 0x58, 0, 0x11, 0xC, 0, 0);
            MEM_FILL(screen->textC, 0x680);
            free_list_move(screen->heap, screen->textC - TEXT_VRAM_BASE(screen));
            fill_tile_rect(screen->tilemap, 0x10, 0x78, 0x1A, 2, 0, 0);
        }
        else if (step == 3)
        {
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0x1980) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0x1980);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0x1980);
            fill_tile_rect(screen->tilemap, 0x58, 0, 0x11, 0xC,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textC = (u8 *)free_list_alloc(screen->heap, 0x680) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textC, 0x680);
            MEM_FILL(screen->textC - TEXT_VRAM_BASE(screen), 0x680);
            fill_tile_rect(screen->tilemap, 0x10, 0x78, 0x1A, 2,
                vram_tile_index((u32)(screen->textC - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->transPending = 1;
        screen->pendingStep = 1;
        break;
    }
    case 2:
    {
        u32 step = screen->transPending;

        if (step == 1)
        {
            u8 worn[3] = { gParty->bros[screen->member].gear, gParty->bros[screen->member].gearC,
                           gParty->bros[screen->member].gear8 };
            u8 wornOther[3] = { gParty->bros[screen->member ^ 1].gear, gParty->bros[screen->member ^ 1].gearC,
                                gParty->bros[screen->member ^ 1].gear8 };
            u8 *counts[3] = { gParty->gearCount, gParty->gearCCount, gParty->gear8Count };
            u8 icons[3] = { gRowTable[gParty->bros[screen->member].gear].icon,
                            gRowTableC[gParty->bros[screen->member].gearC].icon,
                            gRowTable8[gParty->bros[screen->member].gear8].icon };
            u8 *names[3] = { gRowTable[gParty->bros[screen->member].gear].names[gSysLang][0],
                             gRowTableC[gParty->bros[screen->member].gearC].names[gSysLang][0],
                             gRowTable8[gParty->bros[screen->member].gear8].names[gSysLang][0] };
            u8 *descs[3] = { gRowTable[gParty->bros[screen->member].gear].names[gSysLang][1],
                             gRowTableC[gParty->bros[screen->member].gearC].names[gSysLang][1],
                             gRowTable8[gParty->bros[screen->member].gear8].names[gSysLang][1] };
            u8 *lists[3]; /* owned item ids of each gear page, indexed by gearMode & 0x7F */

            lists[0] = screen->gear;
            lists[1] = screen->gearC;
            lists[2] = screen->gear8;
            if (screen->pendingStep == 2)
            {
                MEM_FILL(screen->textA, 0xA20);
                if (screen->gearMode & 0x80)
                {
                    if ((screen->gearMode & 0x7F) == 0)
                    {
                        const struct GearRow *e = &gRowTable[lists[screen->gearMode & 0x7F][screen->gearCursor]];

                        if ((e->bros >> screen->member) & 1)
                            draw_text(screen->textA, 0x1B, 0, 6, e->names[gSysLang][1], 1);
                    }
                    else if ((screen->gearMode & 0x7F) == 1)
                    {
                        draw_text(screen->textA, 0x1B, 0, 6, gRowTableC[lists[screen->gearMode & 0x7F][screen->gearCursor]].names[gSysLang][1], 1);
                    }
                    else if ((screen->gearMode & 0x7F) == 2)
                    {
                        draw_text(screen->textA, 0x1B, 0, 6, gRowTable8[lists[screen->gearMode & 0x7F][screen->gearCursor]].names[gSysLang][1], 1);
                    }
                }
                else if (!(worn[screen->gearMode] & 0x80))
                {
                    draw_text(screen->textA, 0x1B, 0, 6, descs[screen->gearMode], 1);
                }
                dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
            }
            if (screen->pendingStep == 1)
            {
                MEM_FILL(screen->textB, 0x1980);
                if (screen->gearMode & 0x80)
                {
                    s32 idx;
                    s32 row;
                    u8 *lang;
                    u8 id;

                    if (screen->gearCursor + screen->gearScroll < screen->gearCount[screen->gearMode & 0x7F])
                        idx = screen->gearCursor + screen->gearScroll;
                    else
                        idx = screen->gearScroll - (screen->gearCount[screen->gearMode & 0x7F] - screen->gearCursor);
                    if (!(worn[screen->gearMode & 0x7F] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20, 7, names[screen->gearMode & 0x7F], 5);
                    for (row = 0, lang = &gSysLang; row < (screen->gearCount[screen->gearMode & 0x7F] > 5 ? 6 : screen->gearCount[screen->gearMode & 0x7F]); row++)
                    {
                        s32 pal = 1;

                        if ((screen->gearMode & 0x7F) == 0)
                            id = screen->gear[idx];
                        else if ((screen->gearMode & 0x7F) == 1)
                            id = screen->gearC[idx];
                        else if ((screen->gearMode & 0x7F) == 2)
                            id = screen->gear8[idx];
                        if (!owner->together && owner->lead != screen->member)
                            pal = 3;
                        if (counts[screen->gearMode & 0x7F][id] == 1 && wornOther[screen->gearMode & 0x7F] == id)
                            pal = 3;
                        if ((screen->gearMode & 0x7F) == 0)
                        {
                            if (!((gRowTable[id].bros >> screen->member) & 1))
                                pal = 3;
                            vram_slots_draw_number(screen->textB, 0x11, 0x80, row * 11 + 0x18, gParty->gearCount[id], pal, 1, 0);
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18, gRowTable[id].names[*lang][0], pal);
                        }
                        else if ((screen->gearMode & 0x7F) == 1)
                        {
                            vram_slots_draw_number(screen->textB, 0x11, 0x80, row * 11 + 0x18, gParty->gearCCount[id], pal, 1, 0);
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18, gRowTableC[id].names[*lang][0], pal);
                        }
                        else if ((screen->gearMode & 0x7F) == 2)
                        {
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18, gRowTable8[id].names[*lang][0], pal);
                        }
                        idx--;
                        if (idx < 0)
                            idx = screen->gearCount[screen->gearMode & 0x7F] - 1;
                    }
                }
                else
                {
                    if (!(gParty->bros[screen->member].gear & 0x80))
                        draw_text(screen->textB, 0x11, 0x20,
                            0x27 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220) * 16
                                 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) * 8,
                            gRowTable[gParty->bros[screen->member].gear].names[gSys[0x8C0]][0], 5);
                    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220) && !(gParty->bros[screen->member].gearC & 0x80))
                        draw_text(screen->textB, 0x11, 0x20, 0x37 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) * 16,
                            gRowTableC[gParty->bros[screen->member].gearC].names[gSys[0x8C0]][0], 5);
                    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) && !(gParty->bros[screen->member].gear8 & 0x80))
                        draw_text(screen->textB, 0x11, 0x20, 0x3F,
                            gRowTable8[gParty->bros[screen->member].gear8].names[gSys[0x8C0]][0], 5);
                }
                dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0x1980, 0x20, 0);
            }
            if (screen->pendingStep == 2)
            {
                MEM_FILL(screen->textC, 0x680);
                if (screen->gearMode & 0x80)
                {
                    u8 icon = 0xFF;

                    if ((screen->gearMode & 0x7F) == 0)
                    {
                        if ((gRowTable[lists[screen->gearMode & 0x7F][screen->gearCursor]].bros >> screen->member) & 1)
                            icon = gRowTable[lists[screen->gearMode & 0x7F][screen->gearCursor]].icon;
                    }
                    else if ((screen->gearMode & 0x7F) == 1)
                    {
                        icon = gRowTableC[lists[screen->gearMode & 0x7F][screen->gearCursor]].icon;
                    }
                    else if ((screen->gearMode & 0x7F) == 2)
                    {
                        icon = gRowTable8[lists[screen->gearMode & 0x7F][screen->gearCursor]].icon;
                    }
                    if (icon <= 0x63)
                    {
                        u8 x = gTileInfoTbl[icon].wide ? 0x80 : 0x6B;

                        if (icon != icons[screen->gearMode & 0x7F])
                            draw_text(screen->textC, 0x1A, x, 2, gTileInfoTbl[icon].names[gSys[0x8C0]][0], 5);
                    }
                }
                if (worn[screen->gearMode & 0x7F] != 0xFF && icons[screen->gearMode & 0x7F] <= 0x63)
                {
                    u8 x = gTileInfoTbl[icons[screen->gearMode & 0x7F]].wide ? 0x18 : 3;

                    draw_text(screen->textC, 0x1A, x, 2, gTileInfoTbl[icons[screen->gearMode & 0x7F]].names[gSys[0x8C0]][0], 5);
                }
                dma_copy_or_queue(screen->textC, screen->textC - TEXT_VRAM_BASE(screen), 0x680, 0x20, 0);
            }
        }
        else if (step == 2)
        {
            MEM_FILL(screen->textA, 0xA20);
            free_list_move(screen->heap, screen->textA - TEXT_VRAM_BASE(screen));
            MEM_FILL(screen->textB, 0x1980);
            free_list_move(screen->heap, screen->textB - TEXT_VRAM_BASE(screen));
            MEM_FILL(screen->textC, 0x680);
            free_list_move(screen->heap, screen->textC - TEXT_VRAM_BASE(screen));
            MEM_FILL(screen->tilemap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->heap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textA, 0xA20);
            MEM_FILL(screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->tilemap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0x1980) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0x1980);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0x1980);
            fill_tile_rect(screen->tilemap, 0x58, 0, 0x11, 0xC,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textC = (u8 *)free_list_alloc(screen->heap, 0x680) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textC, 0x680);
            MEM_FILL(screen->textC - TEXT_VRAM_BASE(screen), 0x680);
            fill_tile_rect(screen->tilemap, 0x10, 0x78, 0x1A, 2,
                vram_tile_index((u32)(screen->textC - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        if (screen->pendingStep == 0 || screen->pendingStep == 2)
        {
            screen->transPending = 0;
            screen->pendingStep = 0;
        }
        else
        {
            screen->pendingStep++;
        }
        break;
    }
    case 10:
        if (screen->transPending == 2)
        {
            MEM_FILL(screen->textB, 0xB40);
            free_list_move(screen->heap, screen->textB - TEXT_VRAM_BASE(screen));
            fill_tile_rect(screen->tilemap, 8, 0x58, 0xF, 6, 0, 0);
        }
        else if (screen->transPending == 3)
        {
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0xB40) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0xB40);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0xB40);
            fill_tile_rect(screen->tilemap, 8, 0x58, 0xF, 6,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->transPending = 1;
        break;
    case 3:
    {
        u32 step = screen->transPending;

        if (step == 1)
        {
            MEM_FILL(screen->textA, 0xA20);
            dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
            MEM_FILL(screen->textB, 0xB40);
            if (gParty->bros[screen->statusMember].gear != 0xFF)
                draw_text(screen->textB, 0xF, 0x10,
                    0x12 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220) * 5
                         - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) * 6,
                    gRowTable[gParty->bros[screen->statusMember].gear].names[gSys[0x8C0]][0], 5);
            if (gParty->bros[screen->statusMember].gearC != 0xFF)
                draw_text(screen->textB, 0xF, 0x10, 0x12 - status_row_shift(test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222)),
                    gRowTableC[gParty->bros[screen->statusMember].gearC].names[gSys[0x8C0]][0], 5);
            if (gParty->bros[screen->statusMember].gear8 != 0xFF)
                draw_text(screen->textB, 0xF, 0x10, 0x1D,
                    gRowTable8[gParty->bros[screen->statusMember].gear8].names[gSys[0x8C0]][0], 5);
            dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0xB40, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(screen->textA, 0xA20);
            free_list_move(screen->heap, screen->textA - TEXT_VRAM_BASE(screen));
            MEM_FILL(screen->textB, 0xB40);
            free_list_move(screen->heap, screen->textB - TEXT_VRAM_BASE(screen));
            MEM_FILL(screen->tilemap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->heap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textA, 0xA20);
            MEM_FILL(screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->tilemap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0xB40) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0xB40);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0xB40);
            fill_tile_rect(screen->tilemap, 8, 0x58, 0xF, 6,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->transPending = 0;
        break;
    }
    }
    dma_copy_or_queue(screen->tilemap, (void *)0x0600D000, 0x800, 0x20, 2);
}
