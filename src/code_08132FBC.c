#include "global.h"

struct GaugeGroup
{
    u8 y;
    u8 x;
    u8 count;
    u8 filler3;
};

struct GaugeSprite
{
    u16 x;
    u16 y;
    u16 attr;
    u16 zero;
    u32 one;
    u8 filler0C[0x10 - 0x0C];
    struct GaugeSprite *next;
};

struct GaugeCtx
{
    u8 filler0[0x14];
    u8 *view;
};

struct GaugeLists
{
    u8 filler0[0x38];
    struct GaugeSprite *sprites;
    void *root;
};

/* The object list (shared with the other object files; its sprite pool is at +0x38 and its
 * root at +0x3C). */
extern struct GaugeLists gUnk_0203FFB8;
extern u8 gSys[];
/* Copied object-list routines in IWRAM: the sort pass (head, head + 0xA14) and the OAM emit
 * pass that returns the next free OAM slot. */
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();
void obj_list_pass_0a8c(void);

// Per-scanline BG1/BG2 scroll table of the status screen, fed to the registers by HBlank DMA.
struct StatusScroll
{
    u8 flags;
    u8 filler1;
    u16 top;
    s32 scroll[4];
    u16 lines[160][4];
};

extern struct StatusScroll *gUnk_03001008;
extern u16 gUnk_0300100C;
extern u16 gUnk_0300100E;
extern u16 gUnk_02000012;
extern u16 gUnk_02000014;
extern u16 gUnk_02000016;
extern u16 gUnk_02000018;
extern u16 gUnk_0200001A;
extern u8 gUnk_083C9D16[];

/* Turns the gauge bars into sprites for this frame: every gauge slot with frames left gets one
 * sprite (position from the slot, frame from the countdown), the list is sorted and emitted to OAM,
 * and the OAM position is kept in gSys. */
void gauge_oam_fill(struct GaugeCtx *ctx)
{
    u8 *view = ctx->view;
    u8 *sys;
    u32 oamPos;
    struct GaugeLists *list;
    struct GaugeGroup *group;
    struct GaugeSprite *sprite;
    s32 i;

    obj_list_pass_0a8c();
    sys = gSys;
    oamPos = *(u32 *)(sys + 0x880);
    group = (struct GaugeGroup *)(view + 0x30C);
    list = &gUnk_0203FFB8;
    sprite = list->sprites;
    for (i = 0; i < 48; i++, group++)
    {
        if (group->count != 0)
        {
            group->count--;
            sprite->x = group->x;
            sprite->y = group->y;
            sprite->attr = (0x16 - (u8)(group->count / 6)) | 0x1000;
            sprite->zero = 0;
            sprite->one = 1;
            sprite = sprite->next;
        }
    }
    list->sprites = sprite;
    gUnk_03000D48(gUnk_0203FFB8.root, (u8 *)gUnk_0203FFB8.root + 0xA14);
    oamPos = gUnk_03000D4C(gUnk_0203FFB8.root, oamPos);
    sys = gSys;
    *(u32 *)(sys + 0x880) = oamPos;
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
    if (gUnk_03001008->flags & 1)
    {
        if (!(gUnk_03001008->flags & 2))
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
        bg1Hofs = !(gUnk_03001008->flags & 4) ? gUnk_02000014 : bandScroll;
        bg2Hofs = !(gUnk_03001008->flags & 0x18) ? gUnk_02000018 : bandScroll;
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
