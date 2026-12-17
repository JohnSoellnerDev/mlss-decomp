#include "global.h"
#include "structs.h"
#include "struct/obj_lists.h"
#include "struct/lang_text.h"
#include "struct/sys_flags888.h"
#include "struct/overlay_obj.h"
#include "gfx/sprite_parts.h"
#include "menu/party_stats.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/sprite_nodes.h"
#include "scene/scene_overlay.h"
#include "system/save_game.h"
#include "system/agb_main.h"
#include "text/window.h"
#include "struct/sys.h"

extern struct Sys gSys;

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
void thunk_set_r0_91_jump(void);

/* TextboxObj.unk3C */
struct TextboxFlags
{
    u8 noArrows : 1;
    u8 style : 3;
    u8 marks : 3;
    u8 hi : 1;
} __attribute__((packed));

struct TaskDescObj
{
    u8 filler0[0x18];
    const void *desc;
};

struct TextboxObj
{
    u8 state;
    u8 filler1[0x14 - 1];
    void *unk14;
    const void *unk18;
    u8 unk1C;
    u8 filler1D[0x20 - 0x1D];
    void *unk20;
    void *unk24;
    void *unk28;
    void *unk2C;
    void *unk30;
    void *unk34;
    void *unk38;
    u8 unk3C;
    u8 filler3D[0x40 - 0x3D];
    void *unk40;
    u8 unk44;
    u8 unk45;
    u8 filler46[0x48 - 0x46];
    u8 unk48[0x10];
};

extern const u8 gTaskDescrBox[];
extern const u8 gDescChild[];
extern const u8 gTextboxTaskClass[];
extern const u8 gDescTextbox[];
extern const u8 gTaskDescrTextbox[];
extern u16 gUnk_02000050;
extern struct ObjLists gUnk_0203FFB8;
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();
extern u8 *gBgRequestPtr;
extern const u8 gBoxStyleSizes[];
extern const u8 gTagSceneObj[];
struct AnimWin;
void window_anim_step(struct AnimWin *win);
extern const u8 gLangBoxSizes[];
extern const u8 gText[];
extern u16 gUnk_02000008;
extern u16 gUnk_02000010;
extern u16 gUnk_02000054;
extern u16 gUnk_02000080;
void voice_setup_params(void *voice, void *block, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h);
void *voice_set_data_ptr(void *printer, u8 x, u8 y, void *text);
u32 track_run(void *printer);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
void driver_tables_init(void *block, const void *params);
void textbox_place_style(struct TextboxObj *obj);
void textbox_place_rect(struct TextboxObj *obj, s32 w, s32 h);
extern u8 iwram_overlay[];
extern const u8 gDriverParams[];
extern const u8 gTagWinMap[];
extern const u8 gTagDecomp[];
extern const u8 gTagDriver081e37c4[];
extern const u8 gTagVoice[];
extern const u8 gTagTextBuf[];
extern const u8 gTagBwsw[];
extern const u8 gSharedBg083a26d4[];
extern const u8 gPaletteRomA[];
extern const u8 gPaletteRomB[];
extern void (*gUnk_03000C84)(const void *src, void *dst);
extern const u8 gTagBoxTask[];
extern const u8 gTagMapTmp[];
extern const u8 gTagTrack[];
extern u16 gLangSpriteAttr[];
extern u16 gLangVoiceId[];
extern u16 gLangBoxSize[];
extern u32 gLangTrackPtrs[];
void cpu_set(const void *src, void *dst, u32 ctl);

struct VoiceTrack
{
    u8 filler0[8];
    u8 *data;
};

extern u8 *gMemRoutines;
extern const u8 gBoxStyleVoice[];

extern const u8 gOamStyleBytes[];
extern const u16 gOamTextHalves[];
extern const u16 gOamArrowHalves[];

#define CHANNEL_SLICE 0x3C00
#define MAP_BYTES 0x800
#define KEY_A 1
#define KEY_B 2
#define KEY_START 8
#define KEY_LEFT_RIGHT 0x30
#define NO_SAVE_BLOCK 0xFFFF
#define SAVE_INDEX_END 0x400
#define LANG_RESET 7


/* TextboxObj of the save screen (textbox_step): unk3C is the next save block to write */
struct SaveTextbox
{
    u8 filler0[0x3C];
    u32 saveIndex : 16;
    u32 rest3E : 16;
};

/* DISPCNT's high byte in the buffered I/O copy (gBgRequestPtr + 1) */
struct DispCntHi
{
    u8 lo5 : 5;
    u8 win0On : 1;
    u8 win1On : 1;
    u8 objWinOn : 1;
} __attribute__((packed));

/* One flag byte, bit by bit (gSys 0x88A-0x88C, TextboxObj.unk1C, the window byte at unk40) */
struct FlagBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

static inline void bg_req_or(u32 off, u32 bits)
{
    gBgRequestPtr[off] |= bits;
}

extern const u8 gTagSceneKind[];

/* A sprite of the Game Over screen (create_obj_de4). */
struct OverlaySprite
{
    u16 x;                          /* 0x00 */
    u16 y;                          /* 0x02 */
    u8 filler4[0x11 - 4];
    u8 lo11 : 6;                    /* 0x11 */
    u8 flipH : 1;
    u8 flipV : 1;
    u8 flags12;                     /* 0x12 */
    u8 filler13[0x1F - 0x13];
    u8 q0 : 2;                      /* 0x1F */
    u8 q1 : 2;
    u8 q2 : 2;
    u8 q3 : 2;
    u8 filler20;
    u8 anim21;                      /* 0x21 */
};

/* How a bro shows on the Game Over screen: 8 bytes per bro at +0x78 of the party data
   (gParty, or the copy in a save slot). */
struct OverlayBroLook
{
    u16 spriteId;                   /* 0x78 */
    u8 anim;                        /* 0x7A */
    u8 frame;                       /* 0x7B */
    u8 unk7C;                       /* 0x7C */
    u8 flipH : 1;                   /* 0x7D */
    u8 flipV : 1;
    u8 rest7D : 6;
    u8 filler7E[2];
};

/* The part of the party data (gParty, or the copy at +0x1C of a save slot) the Game Over screen reads. */
struct OverlayParty
{
    u8 filler0[0x78];
    struct OverlayBroLook looks[2]; /* 0x78: Mario, Luigi */
};

/* The save image gUnk_03000FFC points to: OverlayObj.save40 is &slots[n].data[4]. */
struct OverlaySaveSlot
{
    u8 data[0x6F8];
};

struct OverlaySaveFile
{
    u8 header[0x10];
    struct OverlaySaveSlot slots[3];
};

/* One choice of a Game Over style (gStyleRecordPtrs[style], 16 bytes each). */
struct OverlayChoice
{
    u8 filler0[4];
    u16 lo4 : 6;                    /* 0x04 */
    u16 area : 9;                   /* text id for area_table_lookup_081240AC */
    u16 hi4 : 1;
    u8 filler6[4];
    u8 flagsA;                      /* 0x0A: bit 1 = the last choice */
    u8 fillerB;
    u8 **text;                      /* 0x0C: one per language */
};

/* x and y of the four sprites at OverlayObj.sprites58 */
struct OverlayXY
{
    u16 x;
    u16 y;
};

/* One step of a voice's text, skipping the 0xFF 0x0B 0x01 code; nonzero while there is more. */
static inline u16 overlay_voice_step(struct VoiceTrack *tr)
{
    u8 *d = tr->data;

    if (d[0] == 0xFF && d[1] == 0x0B && d[2] == 1)
        tr->data = d + 3;
    return track_run(tr);
}

/* The same, also skipping the 0xFF 0x00 code. */
static inline u16 overlay_voice_step_all(struct VoiceTrack *tr)
{
    u8 *d = tr->data;

    if (d[0] == 0xFF)
    {
        if (d[1] == 0)
            tr->data = d + 2;
        else if (d[1] == 0x0B && d[2] == 1)
            tr->data = d + 3;
    }
    return track_run(tr);
}

extern const u8 gOverlayVtable[];
extern const u8 gChildVtable[];
extern struct OverlayChoice *gStyleRecordPtrs[];
extern u32 gUnk_03000FFC;
extern u32 gUnk_03000D40;
extern const u8 gTagGodr[];
extern const u8 gTagDstw[];
extern const u8 gGameOverTextEnEs[];
extern u32 gUnk_03000C78;
extern u8 *gParty;
extern const struct OverlayXY gOverlayOamTemplate[];
extern const u8 gTagBbwf[];
extern const u8 gTagBbwi[];
extern const u8 gTagBbww[];
extern u8 gSysLang;
extern const u8 gOverlayPalA[];
extern const u8 gOverlayPalB[];
extern u16 gUnk_02000400[];
extern vu16 gUnk_02000018;
extern vu16 gUnk_0200001C;
void sub_0800063C(void);
struct OverlayObj *overlay_init(struct OverlayObj *obj, u8 kind, const void *tag, u8 style)
{
    struct OverlayChoice *choice;
    struct OverlayObj *child;
    void *gfx;
    void *src;
    s32 size;
    u16 slots;
    s32 i;
    s32 j;
    s32 k;
    struct OverlayParty *member;
    u32 hide;
    u32 id;
    u8 voiceId;
    u16 more;
    u16 *map;
    u16 tile;
    s32 row;
    s32 x;
    struct VoiceTrack *tr;
    void *text;
    u8 *lang;
    u8 *sys;
    u16 *pal = &gUnk_02000080;
    u32 zero;

    task_insert((struct ListNode *)obj, kind, (u8 *)tag);
    obj->vtable = (void *)gOverlayVtable;
    {
        register vu16 *p asm("r1") = &gUnk_02000050;

        *p = 0xFF;
        p += 2;
        *p = 0x10;
        p -= 0x2A;
        *p = 0;
    }
    frame_update();
    choice = gStyleRecordPtrs[style];
    sys = (u8 *)&gSys;
    ((struct FlagBits *)&sys[0x889])->b0 = 0;
    obj->hasSave = save_slot_in_use();
    obj->save40 = obj->hasSave ? &((struct OverlaySaveFile *)gUnk_03000FFC)->slots[(gUnk_03000D40 << 28) >> 30].data[4] : NULL;
    obj->style35 = style;
    obj->selMin37 = !obj->hasSave;
    obj->selMax38 = 1;
    while (!(choice[obj->selMax38 - 1].flagsA & 2))
        obj->selMax38++;
    obj->sel36 = obj->selMin37;
    obj->timer1C = 0x10;
    obj->notFirst = obj->hasSave ^ 1;
    child = heap_alloc2(0x1C, 0, gTagGodr, 0);
    task_insert((struct ListNode *)child, 8, (u8 *)gTagGodr);
    child->vtable = (void *)gChildVtable;
    obj->task30 = child;
    child->owner14 = (u8 *)obj;
    gfx = heap_alloc(0x8000, 1, gTagDstw, 0);
    slots = 0;
    src = (void *)rom_table_entry(0x25, NULL);
    gUnk_03000C84(src, gfx);
    cpu_fast_set(gfx, (void *)0x06004000, (read_varlen_plus1(src) / 4) & 0x1FFFFF);
    src = (void *)rom_table_entry(0x2D, NULL);
    gUnk_03000C84(src, gfx);
    cpu_fast_set(gfx, (void *)0x0600C800, (read_varlen_plus1(src) / 4) & 0x1FFFFF);
    src = (void *)rom_table_entry(gSys.linkMode == 0 ? 0x2B : 0x2C, &size);
    {
        u32 n = (size / 4) & 0x1FFFFF;

        cpu_fast_set(src, pal, n);
    }
    gSys.bgPalDirty = 0xFFFF;
    gUnk_03000C84(gGameOverTextEnEs, gfx);
    cpu_fast_set(gfx, (void *)0x06010000, (read_varlen_plus1((u8 *)gGameOverTextEnEs) / 4) & 0x1FFFFF);
    src = (void *)rom_table_entry(6, NULL);
    gUnk_03000C84(src, gfx);
    refresh_hud_tiles(gfx);
    cpu_fast_set(gfx, (void *)0x06010400, (read_varlen_plus1(src) / 4) & 0x1FFFFF);
    gUnk_03000C78 = 0;
    if (gfx != NULL)
        heap_free_a(gfx);
    init_obj_09a8(0x4000, 0, 0, 0);
    find_or_alloc_obj_slots(5, 0x6003, 0, 0, 0, &slots, -1);
    find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, &slots, -1);
    obj->cursor44 = (struct OverlaySprite *)create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->cursor44, 0, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->cursor44);
    obj->cursor44->x = 0x20;
    obj->cursor44->y = obj->sel36 * 28 + 0x31;
    zero = 0;
    for (i = obj->hasSave ? 0 : 2; i < 4; i++)
    {
        member = i < 2 ? (struct OverlayParty *)(obj->save40 + 0x1C) : (struct OverlayParty *)gParty;
        hide = 0;
        if (i < 2)
        {
            u8 *save = obj->save40;

            if ((*(u32 *)save & 0x40020) == 0)
                hide = (((u32)save[0] << 28) >> 31) != i;
        }
        else
        {
            u8 b = ((u8 *)obj->owner14)[0x208];

            if ((b & 0x50) == 0 && (((u32)b << 29) >> 31) != (i & 1))
                hide = 1;
        }
        if (!hide)
        {
            id = member->looks[i & 1].spriteId;
            if (id == 0)
                id = !(i & 1) ? 0x1001 : 0x1002;
        }
        else
            id = 0x6006;
        obj->sprites48[i] = (struct OverlaySprite *)create_obj_de4(0, id, 1, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)obj->sprites48[i], !hide ? member->looks[i & 1].anim : (i & 1), -1, (void (*)(void *, s32))0, 0);
        obj_load_record((struct RecObj *)obj->sprites48[i], obj->sprites48[i]->anim21, !hide ? member->looks[i & 1].frame : 0, (void (*)(void *, s32))0, 0);
        {
            struct OverlaySprite *s = obj->sprites48[i];
            u32 flip = member->looks[i & 1].flipH;

            s->flipH = flip;
        }
        obj->sprites48[i]->flipV = member->looks[i & 1].flipV;
        do
        {
            obj->sprites48[i]->x = (i & 1) ? 0x94 : 0xBC;
        } while (0);
        obj->sprites48[i]->y = 0x68;
        ((struct FlagBits *)&obj->sprites48[i]->flags12)->b4 = 1;
        {
            struct OverlaySprite *s = obj->sprites48[i];

            s->q3 = 3;
            s->q2 = 3;
            s->q1 = 3;
            s->q0 = 3;
        }
        obj->unk39[i] = member->looks[i & 1].unk7C;
    }
    sprite_update_cd0((struct ObjNode *)obj->sprites48[obj->notFirst * 2]);
    sprite_update_cd0((struct ObjNode *)obj->sprites48[obj->notFirst * 2 + 1]);
    for (j = 0; j < 4; j++)
    {
        obj->sprites58[j] = (struct OverlaySprite *)create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)obj->sprites58[j], j + 3, -1, (void (*)(void *, s32))0, 0);
        sprite_update_cd0((struct ObjNode *)obj->sprites58[j]);
        obj->sprites58[j]->x = ((const u16 *)gOverlayOamTemplate)[j * 2];
        obj->sprites58[j]->y = ((const u16 *)gOverlayOamTemplate)[j * 2 + 1];
        obj->sprites58[j]->flags12 |= 0x10;
    }
    obj->heap28 = heap_alloc((u32)thunk_set_r0_91_jump - (u32)iwram_overlay, 0, gTagBbwf, 1);
    driver_tables_init(obj->heap28, gDriverParams);
    obj->heap2C = heap_alloc2(0x14, 0, gTagBbwi, 1);
    obj->heap20 = heap_alloc(0x201F, 1, gTagBbww, 1);
    obj->tiles24 = (void *)(((u32)obj->heap20 + 0x1F) & 0xFFFFFFE0);
    voice_setup_params(obj->heap2C, obj->tiles24, 0x10, 0x20, zero, zero, 1, 2, 5, zero);
    if (obj->hasSave)
    {
        voice_set_data_ptr(obj->heap2C, 0, 0x2B, (void *)(((const struct LangText *)(gText + 0x110DE4))->text[gSys.lang] + 2));
        do
        {
            struct VoiceTrack *voice = obj->heap2C;
            u8 *d = voice->data;

            if (d[0] == 0xFF && d[1] == 0x0B && d[2] == 1)
                voice->data = d + 3;
        } while ((track_run(obj->heap2C) << 16) != 0);
    }
    voiceId = 0x45;
    choice = gStyleRecordPtrs[style];
    lang = &gSysLang;
next:
    voice_set_data_ptr(obj->heap2C, 0, voiceId, choice->text[*lang] + 2);
    do
    {
        void *voice = obj->heap2C;
        u8 *d = ((struct VoiceTrack *)voice)->data;
        u8 c = d[0];

        tr = voice;
        if (c == 0xFF && d[1] == 0x0B && d[2] == 1)
            tr->data = d + 3;
        more = track_run(tr);
    } while (more != 0);
    do
    {
        if (choice->flagsA & 2)
            goto done;
    } while (0);
    choice++;
    voiceId += 0x1A;
    goto next;
done:
    cpu_fast_set(obj->tiles24, (void *)0x06000000, 0x800);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->tiles24, 0x1800);
    voice_setup_params(obj->heap2C, obj->tiles24, 0x20, 0x20, 0, 0, 1, 2, 0xB, 3);
    if (obj->hasSave)
    {
        u8 *save = obj->save40;
        u8 *bro = save + (((u32)save[0] << 28) >> 31) * 12;

        text = (void *)area_table_lookup_081240AC(*(u16 *)(bro + 4));
        voice_set_data_ptr(obj->heap2C, 0, 0, text);
        do
        {
            void *voice = obj->heap2C;
            u8 *d = ((struct VoiceTrack *)voice)->data;
            u8 c = d[0];

            tr = voice;
            if (c == 0xFF)
            {
                if (d[1] == 0)
                    tr->data = d + 2;
                else if (d[1] == 0x0B && d[2] == 1)
                    tr->data = d + 3;
            }
        } while ((u16)track_run(tr) != 0);
    }
    for (k = 0; k < obj->selMax38;)
    {
        text = (void *)area_table_lookup_081240AC(gStyleRecordPtrs[obj->style35][k].area);
        voice_set_data_ptr(obj->heap2C, 0, (u8)(++k << 4), text);
        do
        {
            void *voice = obj->heap2C;
            u8 *d = ((struct VoiceTrack *)voice)->data;
            u8 c = d[0];

            tr = voice;
            if (c == 0xFF)
            {
                if (d[1] == 0)
                    tr->data = d + 2;
                else if (d[1] == 0x0B && d[2] == 1)
                    tr->data = d + 3;
            }
        } while ((u16)track_run(tr) != 0);
    }
    cpu_fast_set(obj->tiles24, (void *)0x06002000, 0x600);
    map = obj->heap20;
    tile = 0xE000;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, map, 0x400);
    row = 0;
    do
    {
        s32 nextRow = row + 1;
        s32 col;

        for (col = 0; col < 16; col++)
            *map++ = tile++;
        map += 16;
        row = nextRow;
    } while (row < 16);
    cpu_fast_set(obj->heap20, (void *)0x0600C000, 0x100);
    map = obj->heap20;
    tile = 0xE100;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, map, 0x180);
    for (row = 0; row < 6; row++)
        for (x = 0; x < 32; x++)
            *map++ = tile++;
    cpu_fast_set((u8 *)obj->heap20 + obj->sel36 * 0x80, (void *)0x0600C400, 0x20);
    gUnk_03000C78 = (u32)sub_0800063C;
    cpu_fast_set(gSys.linkMode == 0 ? gOverlayPalB : gOverlayPalA, gUnk_02000400, 8);
    gSys.objPalDirty = 0xFFFF;
    gUnk_02000080 = 0;
    gSys.bgPalDirty |= 1;
    {
        register vu16 *q asm("r1") = &gUnk_02000050;

        *q = 0xFF;
        q += 2;
        *q = 0x10;
        q -= 0x24;
        *q = 0x1802;
        q++;
        *q = 0x1906;
        q += 6;
        *q = gUnk_02000018 = 0;
        q += 2;
        *q = gUnk_0200001C = 0;
    }
    set_slot_target(1, 0x1E, -1);
    *(u16 *)0x02000000 = 0x1C40;
    return obj;
}
