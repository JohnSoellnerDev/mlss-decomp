#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_lists.h"
#include "struct/status_scroll.h"
#include "menu/menu_screen.h"
#include "scene/sprite_nodes.h"
#include "struct/sys.h"

extern struct Sys gSys;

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

/* The object list (shared with the other object files): its free OAM node pool and its root. */
extern struct ObjLists gUnk_0203FFB8;
/* Copied object-list routines in IWRAM: the sort pass (head, head + 0xA14) and the OAM emit
 * pass that returns the next free OAM slot. */
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();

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
