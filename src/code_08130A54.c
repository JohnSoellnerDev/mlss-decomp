#include "global.h"
#include "ram_routines.h"
#include "struct/status_sprite.h"
#include "struct/status_group.h"
#include "field/map_loader.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "system/link_window.h"
#include "text/text_window.h"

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
struct StatusScroll
{
    u8 on : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 mode3 : 2;
    u8 rest : 3;
    u8 filler1;
    u16 top;
};

/* One command of the status screen's script: at tick `time`, run `cmd` with its arguments. */
struct StatusRec
{
    u16 time;
    u16 cmd;
    u16 a;
    u16 b;
    u16 c;
};

/* The status screen task (status_obj_init). */
struct StatusObj
{
    u8 state0;
    u8 filler1[0x1C - 0x1];
    u16 flag0 : 1; /* scrolls the screen */
    u16 flag1 : 1; /* plays the text track */
    u16 flag2 : 1; /* the path of sprite 1 is done */
    u16 flag3 : 1; /* window 0 follows sprite 1 */
    u16 flag4 : 1; /* the windows follow sprite 1 vertically */
    u16 flag5 : 1; /* the sprite of the menu is allocated */
    u16 group6 : 6;
    u16 rest12 : 4;
    u16 mapLayout;
    u8 filler20[0x22 - 0x20];
    u8 unk22;
    u8 mode23;
    s16 timer24;
    u16 timerLen26;
    u16 unk28;
    u16 objBusy[0x38];
    s32 objX[0x38];
    s32 objY[0x38];
    s32 unk25C;
    s32 unk260;
    u16 trackIdx;
    u16 trackWait;
    u16 packedSize;
    u8 *packed;
    u8 *banks[4];
    u16 *langTiles;
    void *driver;
    u8 *gfx;
    u8 *gfxAligned;
    void *small;
    u8 palSlot[2];
    u16 palCount[2];
    u16 palLen[2];
    u8 filler29E[0x2A0 - 0x29E];
    u16 *palSrc[2];
    u8 animRecord[0x2B8 - 0x2A8];
    void *menu;
    void *map;
    void *child;
    u16 palCur[2][16];
    u16 tick;
    struct StatusRec *curRec;
    struct StatusGroup groups[48];
    struct StatusSprite *objs[0x38];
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
extern struct StatusScroll *gUnk_03001008;
extern u8 gSys[];
extern u8 *gUnk_03000FC0;
extern struct LinkMode gUnk_03000BD4;
extern u16 gUnk_0300100C;
extern u16 gUnk_0300100E;
extern u16 gUnk_02000012;
extern u16 gUnk_02000016;
extern u16 gUnk_0200001A;
extern u16 gUnk_0200001E;
extern u16 gUnk_020000A0[];
extern u8 gUnk_02000280[];
/* The 0x38 sprite records (12 bytes each), read here as halfwords: +5 is the shift of
   the sprite's mask. */
extern const u16 gRomObjRecords[];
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
extern u8 status_hblank_scroll_irq[];

void set_slot_value(u32 id, s32 value);
void set_irq_callback(u32 kind, void *cb);
u32 rand_below(u32 range, u32 seed);
u32 mt19937_next(void);
void voice_setup_params(void *voice, void *block, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h);
void voice_set_data_ptr(void *voice, u8 a, u8 b, void *ptr);
u32 track_run(void *track);
void sub_08115F54(void *sub, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6, u32 a7);
u32 sprite_alloc(void *ctx, u32 a, u32 b, u32 c, u32 d, u32 e);
void sound_stop_song(u32 song);
void slot_reset(u32 id);
void set_slot_target(u32 idx, u32 value, s32 mode);
void set_slot_fields(u32 idx, u8 level, u8 period);
void set_flags_2_3(void *p);
void menu_entry_mark_2(void *table, u32 idx);
void menu_entry_mark_1(void *table, u32 idx);
u32 find_entry_code(void *table, u32 key);
void dma_stop_and_reset(void);
void dma_copy_or_queue(const void *src, void *dst, u32 len, u32 unit, u32 flags);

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
                u8 *sys = gSys;

                *(u16 *)(sys + 2) |= 1 << slot;
            }
            else
            {
                u8 *sys = gSys;

                *(u16 *)sys |= 1 << (slot - 16);
            }
        }
    }

    switch (obj->state0)
    {
    case 0:
        if (*(s16 *)((u8 *)obj->map + 0x1C) == 0)
        {
            u8 *sys = gSys;

            *(s32 *)(sys + 0x884) = -1;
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
                            init_anim_record((struct AnimRec *)obj->animRecord, (u32)gStatusAnimPathA, 0x12, 0x100);
                            obj->objs[idx]->y = gStatusAnimPathA[1];
                            obj->objY[idx] = gStatusAnimPathA[1] << 8;
                            obj->unk28 = find_entry_code(obj->menu, 0xA012);
                        }
                        else
                        {
                            init_anim_record((struct AnimRec *)obj->animRecord, (u32)gStatusAnimPathB, 0xF, 0x100);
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
                    gUnk_03001008->on = 1;
                    gUnk_03001008->b1 = 0;
                    gUnk_03001008->b2 = 1;
                    gUnk_03001008->mode3 = 1;
                    set_irq_callback(2, status_hblank_scroll_irq);
                    break;
                case 12:
                    ((struct StatusScrollFlags *)gUnk_03001008)->b1 ^= 1;
                    break;
                case 13:
                    gUnk_03001008->on = 0;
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
                        MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(((struct LinkMode *)((sys = gSys) + 0x888))->mode == 0 ? gStatusPaletteA : gStatusPaletteB, gUnk_020000A0, 0x20);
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
                        gUnk_03001008->b2 = 0;
                    else if (bg == 2)
                        gUnk_03001008->mode3 = 0;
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
                            u8 *sys;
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
                            sys = gSys;
                            bank = (u8)((obj->curRec->b >> 12) - 1);
                            n = obj->curRec->b & 0xFFF;
                            obj->palSrc[k] = (((struct LinkMode *)(sys + 0x888))->mode == 1 && gPartListsA[bank] != NULL) ? gPartListsB[bank][n] : gPartListsA[bank][n];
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
                            u8 *sys;

                            obj->palSlot[j] = obj->curRec->a;
                            /* sys is the start of gSys (gUnk_03000BD4 is its link-mode byte at +0x888). It is
                               set inside the condition, after the destination address, so the mode byte is
                               reached through sys + 0x888 as in command 24. */
                            obj->palSrc[j] = (sys = gSys, ((struct LinkMode *)(sys + 0x888))->mode == 1)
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
        u8 *sys = gSys;

        if (*(u16 *)(sys + 0x2A) & 0xB)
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

    if (gUnk_03001008->on && (*(u16 *)0x02000000 & 0x800))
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
            if ((u8)poll_spline_path((struct SplinePath *)obj->animRecord, &obj->objX[1], &obj->objY[1]) == 0)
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
                    if (!gUnk_03001008->on)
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
