/* Overlay menu and scene objects: their create, step and free functions, the map scene update,
 * and the serial link setup at its end. */

#include "global.h"
#include "struct/lang_text.h"
#include "struct/overlay_obj.h"
#include "struct/sys.h"
#include "struct/obj_lists.h"
#include "struct/byte_bits.h"
#include "struct/sprite_flags12.h"
#include "struct/bit5_bits.h"
#include "struct/bro_stats.h"
#include "struct/save_ctl.h"
#include "struct/save_file.h"
#include "struct/sprite_obj.h"
#include "struct/save_slot.h"
#include "struct/oam_node.h"
#include "struct/map_obj.h"
#include "gfx/sprite_parts.h"
#include "menu/party_stats.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/save_game.h"
#include "system/agb_main.h"
#include "structs.h"
#include "ram_routines.h"
#include "hero/hero_follow.h"
#include "scene/pair_frame.h"
#include "scene/scene_modes.h"
#include "scene/scene_obj.h"
#include "scene/scene_obj_update.h"
#include "scene/scene_overlay.h"
#include "system/link_window.h"
#include "system/save_slots.h"
#include "text/window.h"

extern struct Sys gSys;

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
void thunk_set_r0_91_jump(void);
extern u16 gUnk_02000050[];
extern const u8 gText[];
extern u16 gUnk_02000080;
void voice_setup_params(void *voice, void *block, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h);
void *voice_set_data_ptr(void *printer, u8 x, u8 y, void *text);
u32 track_run(void *printer);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
void driver_tables_init(void *block, const void *params);
extern u8 iwram_overlay[];
extern const u8 gDriverParams[];
extern void (*gUnk_03000C84)(const void *src, void *dst);

struct VoiceTrack
{
    u8 filler0[8];
    u8 *data;
};

extern u8 *gMemRoutines;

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

/* x and y of the four sprites at OverlayObj.sprites58 */
struct OverlayXY
{
    u16 x;
    u16 y;
};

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
        register vu16 *p asm("r1") = gUnk_02000050;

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
    obj->flags34.bits.hasSave = save_slot_in_use();
    obj->save40 = obj->flags34.bits.hasSave ? &((struct OverlaySaveFile *)gUnk_03000FFC)->slots[(gUnk_03000D40 << 28) >> 30].data[4] : NULL;
    obj->style35 = style;
    obj->selMin37 = !obj->flags34.bits.hasSave;
    obj->selMax38 = 1;
    while (!(choice[obj->selMax38 - 1].flagsA & 2))
        obj->selMax38++;
    obj->sel36 = obj->selMin37;
    obj->timer1C = 0x10;
    obj->flags34.bits.notFirst = obj->flags34.bits.hasSave ^ 1;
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
    for (i = obj->flags34.bits.hasSave ? 0 : 2; i < 4; i++)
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
    sprite_update_cd0((struct ObjNode *)obj->sprites48[obj->flags34.bits.notFirst * 2]);
    sprite_update_cd0((struct ObjNode *)obj->sprites48[obj->flags34.bits.notFirst * 2 + 1]);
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
    if (obj->flags34.bits.hasSave)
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
    if (obj->flags34.bits.hasSave)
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
        register vu16 *q asm("r1") = gUnk_02000050;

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
extern u16 gUnk_02000008;
extern u16 gUnk_02000010[];
extern void *gUnk_03000DA0; /* map scroll buffer (gMapScrollTag): see struct HblankScroll */
extern const u8 gScrollGroupEnd[]; /* last scanline of each scroll group */

/* The map scroll buffer. groupPos[] are the layers' scroll positions (24.8 fixed point, the first four
 * scroll every frame); lineHofs[0] is the BG1 horizontal offset of the first scanline, and
 * lineHofs[1..] is the HBlank DMA source for the rest. */
struct HblankScroll
{
    s32 groupPos[5];
    u16 lineHofs[160];
};

struct SceneObj
{
    u8 flags0;
    u8 filler1[0x18 - 0x1];
    void *vtable;
    s8 unk1C;
    u8 flags1D;
    u8 filler1E[0x20 - 0x1E];
    s32 unk20;
    s32 unk24;
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    void *child3C;
    struct SpriteObj *sprite40;
    struct SpriteObj *sprite44;
    struct SpriteObj *sprite48;
    u8 filler4C[0x80 - 0x4C];
    u8 flags80;
    u8 filler81[0xBC - 0x81];
    s8 unkBC;
    u8 fillerBD[0xC0 - 0xBD];
    void *unkC0;
    struct SpriteObj *unkC4;
    struct SpriteObj *unkC8;
    struct SpriteObj *unkCC;
    struct SpriteObj *unkD0;
    struct SpriteObj *unkD4;
    void *unkD8;
    struct SpriteObj *unkDC;
    struct SpriteObj *unkE0;
};

/* gUnk_0203FFF8[7]: settings copied in by scene_create */
struct SaveFlags7
{
    u8 lo2 : 2;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 3;
    u8 b7 : 1;
} __attribute__((packed));

/* byte 8 of the config gUnk_03000FFC points to */
struct CfgFlags8
{
    u8 lo3 : 3;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 hi : 2;
} __attribute__((packed));


struct TextBoxObj
{
    u8 filler0[0x14];
    u8 *owner14;
};
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();
extern struct ObjLists gUnk_0203FFB8;
void cpu_fast_set(const void *src, void *dst, u32 control);
extern u8 gMapSceneClass[];
extern u8 gMapScrollTag[];
extern u8 gDigitsObjTag[];
extern u8 gGfxWorkBlockTag[];
extern u8 gTitleSkyCopyright[];
extern u8 gSharedBg083a61ec[];
extern u8 gMapStartBg0Map[];
extern u8 gMapStartBg1Map[];
extern u8 gMapStartBg2Map[];
extern u8 gMapStartFirstObjectByLang[];
extern u8 gMapStartObjectTable[];
extern u8 gMapPaletteA[];
extern u8 gMapPaletteB[];
extern u8 gUnk_0203FFF8[];

/* BLDCNT / BLDY bytes in the buffered I/O copy (gBgRequestPtr + 0x50 / + 0x54) */
struct BldBits
{
    u8 lo6 : 6;
    u8 effect : 2;
} __attribute__((packed));
struct BldyBits
{
    u8 level : 5;
    u8 rest : 3;
} __attribute__((packed));

/* The blend registers in the buffered I/O copy (gBgRequestPtr). */
struct BgReqBlend
{
    u8 filler0[0x50];
    struct BldBits bldcnt;          /* 0x50 */
    u8 filler51[3];
    struct BldyBits bldy;           /* 0x54 */
};

extern u8 *gBgRequestPtr;
extern u8 *gUnk_03000FC0;

/* overlay_free, inlined where the overlay deletes itself. */
static inline void overlay_delete(struct OverlayObj *obj, u32 flags)
{
    obj->vtable = (void *)gOverlayVtable;
    if (obj->task30 != 0)
        task_remove(obj->task30, 3);
    if (obj->heap20 != 0)
        heap_free_a(obj->heap20);
    if (obj->heap28 != 0)
        heap_free_a(obj->heap28);
    heap_free_b(obj->heap2C);
    run_pending_obj_callbacks();
    task_remove((struct ListNode *)obj, flags);
}

void overlay_update(struct OverlayObj *obj)
{
  switch (obj->state)
  {
    case 0:
      obj->state = 1;
      break;

    case 1:
    {
      s32 timer = obj->timer1C - 1;

      obj->timer1C = timer;
      ((struct BgReqBlend *) gBgRequestPtr)->bldy.level = timer;
      if (((struct BgReqBlend *) gBgRequestPtr)->bldy.level == 0)
      {
        obj->timer1C = 60;
        obj->state++;
      }
      break;
    }

    case 2:
      if (gSys.keys[0].pressed & 1)
      {
        obj->timer1C = 0x10;
        set_slot_fields(1, 0, 0x20);
        set_slot_value(10, -1);
        obj->state = (obj->sel36 == 0) ? (3) : (4);
      }
      else
      {
        s32 prev = obj->sel36;
        u32 old;
        s32 idx;

        if (gSys.keys[0].fired & 0x40)
        {
          if ((--obj->sel36) < obj->selMin37)
          {
            obj->sel36 = obj->selMax38;
          }
          set_slot_value(0x5F, -1);
        }
        else if (gSys.keys[0].fired & 0x80)
        {
          if ((++obj->sel36) > obj->selMax38)
          {
            obj->sel36 = obj->selMin37;
          }
          set_slot_value(0x5F, -1);
        }
        old = obj->flags34.byte >> 1;
        old = old & 1;
        obj->flags34.bits.notFirst = obj->sel36 != 0;
        if (obj->flags34.bits.notFirst != old)
        {
          idx = obj->flags34.bits.notFirst * 2;
          sprite_update_cd0((struct ObjNode *)obj->sprites48[idx]);
          sprite_update_cd0((struct ObjNode *)obj->sprites48[(obj->flags34.bits.notFirst * 2) + 1]);
          obj_release_slots((struct ObjNode *)obj->sprites48[old * 2]);
          obj_release_slots((struct ObjNode *)obj->sprites48[(old * 2) + 1]);
        }
        if (prev != obj->sel36)
        {
          dma_copy_or_queue(((u8 *) obj->heap20) + (obj->sel36 * 0x80), (void *) 0x0600C400, 0x80, 0x20, 0);
        }
        obj->cursor44->y = (obj->sel36 * 0x1A) + 0x31;
      }
      break;

    case 3:
    {
      s32 timer = obj->timer1C - 1;

      obj->timer1C = timer;
      if (obj->timer1C == 0)
      {
        slot_reset(1);
        if (obj != 0)
        {
          overlay_delete(obj, 3);
        }
        if (obj->owner14 != 0)
        {
          obj_teardown_subs(obj->owner14, 3);
        }
        state_free();
        ((struct BgReqBlend *) gBgRequestPtr)->bldcnt.effect = 0;
        ((struct SaveCtl *) (&gUnk_03000D40))->bit1 = 1;
        ((void (*)(u32, void *, u32)) gMemRoutines)(0, gUnk_03000FC0, 0x570);
        load_save_slot();
        state_load();
        set_sys24_request(((struct SaveFile *) gUnk_03000FFC)->slots[(gUnk_03000D40 << 28) >> 30].playTime);
        link_window_open(1);
        return;
      }
      ((struct BgReqBlend *) gBgRequestPtr)->bldy.level = 0x10 - timer;
      break;
    }

    case 4:
    {
      s32 timer = obj->timer1C - 1;

      obj->timer1C = timer;
      if (obj->timer1C == 0)
      {
        struct OverlayChoice *rec = &gStyleRecordPtrs[obj->style35][obj->sel36 - 1];
        u8 *owner = obj->owner14;
        struct BroStats *bros;
        u16 *wait;
        s32 zero;

        slot_reset(1);
        if (obj != 0)
        {
          overlay_delete(obj, 3);
        }
        set_flags_2_3(owner);
        *((struct OverlayChoice **) (owner + 0xE4)) = rec;
        wait = (u16 *) (owner + 0x128);
        zero = 0;
        *wait = zero;
        ((struct ByteBits *) (owner + 0x2A8))->b6 = 0;
        ((struct ByteBits *) (owner + 0xF9))->b7 = 0;
        if ((*(*((u8 **) (owner + 0x20)))) & 1)
        {
          obj_pack_attrs((struct PackObj *)owner);
        }
        if ((owner[0x208] & 0x90) == 0x80)
        {
          follow_anchor((struct SceneObj *)owner, 1);
        }
        pair_set_mode((struct SceneObj *)owner, 0, 0);
        draw_entity_sprite((struct SceneObj *)owner);
        ((struct ByteBits *) (owner + 0xF8))->b2 = 1;
        gSys.tickOn = 1;
        bros = (struct BroStats *) gParty;
        bros[0].hp = bros[0].maxHp;
        bros[0].bp = bros[0].maxBp;
        bros[1].hp = bros[1].maxHp;
        bros[1].bp = bros[1].maxBp;
        return;
      }
      ((struct BgReqBlend *) gBgRequestPtr)->bldy.level = 0x10 - timer;
      break;
    }
  }

  update_obj_list();
}

/* Draws the text box's HUD sprites into the OAM buffer: the two corner tiles (mode 4 uses the
 * alternate tiles), the member's value pair, the play time as hours and minutes, and the status
 * line. Owner flag 2 (byte 0x34) selects the party view: the first party member, the global play
 * time and the stats at 0x3B; otherwise the owner's own member, play time and stats at 0x39. */
void textbox_draw_oam(struct TextBoxObj *obj)
{
    u8 *owner = obj->owner14;
    u16 *oam = gSys.oamCur;
    u8 *statBytes;
    u32 playSeconds;
    u8 *member;
    u32 hours;

    oam[0] = 0x4000;
    oam[1] = 0x8080;
    if (gSys.lang == 4)
        oam[2] = 0xC010;
    else
        oam[2] = 0xC000;
    oam += 4;
    oam[0] = 0x4000;
    oam[1] = 0x80A0;
    if (gSys.lang == 4)
        oam[2] = 0xC018;
    else
        oam[2] = 0xC008;
    oam += 4;
    if (!(owner[0x34] & 2))
        member = *(u8 **)(owner + 0x40) + 0x1C;
    else
        member = gParty;
    if (!(owner[0x34] & 2))
        playSeconds = *(u32 *)(*(u8 **)(owner + 0x40) + 0x6EC);
    else
        playSeconds = gSys.playTime;
    statBytes = owner + 0x39;
    if (owner[0x34] & 2)
        statBytes = owner + 0x3B;
    oam = (u16 *)draw_two_values(oam, member[0x30], member[0x6C], 0);
    hours = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(playSeconds, 0xE10);
    oam = text_sprites_b(oam, (u8)MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(hours, 0x3C),
                         (u8)MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(hours, 0x3C), *(u16 *)(member + 0x88));
    obj_list_pass_0a8c();
    gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
    oam = (u16 *)gUnk_03000D4C(gUnk_0203FFB8.root, oam);
    oam = draw_member_status(oam, statBytes[0], statBytes[1]);
    gSys.oamCur = oam;
}

/* Frees an overlay: clears its vtable, removes its child task and frees its tile and heap buffers,
 * runs the pending object callbacks, then removes the overlay's own task. */
void overlay_free(struct OverlayObj *obj, u32 flags)
{
    obj->vtable = (void *)gOverlayVtable;
    if (obj->task30 != 0)
    {
        task_remove(obj->task30, 3);
    }
    if (obj->heap20 != 0)
    {
        heap_free_a(obj->heap20);
    }
    if (obj->heap28 != 0)
    {
        heap_free_a(obj->heap28);
    }
    heap_free_b(obj->heap2C);
    run_pending_obj_callbacks();
    task_remove((struct ListNode *)obj, flags);
}

/* Inserts obj as a task of the given kind, then sets its vtable to the child overlay vtable. */
struct OverlayObj *overlay_child_init(struct OverlayObj *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->vtable = (void *)gChildVtable;
    return obj;
}

extern u8 gSceneStepClass[];
extern u8 gSceneChildClass[];
extern const u8 gNintendoLogo[];
extern const u8 gSceneBgMapA[];
extern const u8 gSceneBgMapB[];
extern const u8 gDeveloperLogoCorporationMap[];
extern const u8 gScenePalette[];

struct SceneObj *scene_create(struct SceneObj *obj, u32 prio, const void *tag)
{
    u8 *child;
    u8 *block;
    u8 *save;
    struct SaveFlags7 *flags;
    struct CfgFlags8 *cfg;
    u16 *reg;
    u32 fill;

    task_insert((struct ListNode *)obj, prio, (u8 *)tag);
    obj->vtable = gSceneStepClass;
    *(u16 *)0x02000080 = 0x7FFF;
    gSys.bgPalDirty = 1;
    *(u16 *)0x02000000 = 0;
    frame_update();
    child = heap_alloc2(0x1C, 0, gDigitsObjTag, 0);
    ((void (*)(void *, u32, const void *))task_insert)(child, 8, gDigitsObjTag);
    *(const u8 **)(child + 0x18) = gSceneChildClass;
    obj->child3C = child;
    *(struct SceneObj **)(child + 0x14) = obj;
    gUnk_03000C78 = 0;
    init_obj_09a8(0, 0, 0, 0x80);
    ((struct { u8 lo2 : 2; u8 b2 : 1; u8 rest : 5; } *)&gUnk_0203FFB8)->b2 = 1;
    obj->sprite40 = (struct SpriteObj *)create_obj_de4(2, 0x1001, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->sprite40, 0xC, -1, (void (*)(void *, s32))0, 0);
    obj->sprite40->x = 0x50;
    obj->sprite40->attr1 = 0xFFDD;
    ((u8 *)obj->sprite40)[0x11] |= 0x40;
    obj->sprite44 = (struct SpriteObj *)create_obj_de4(2, 0x1002, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->sprite44, 0xC, -1, (void (*)(void *, s32))0, 0);
    obj->sprite44->x = 0xA0;
    obj->sprite44->attr1 = 0xFFDD;
    obj->sprite48 = (struct SpriteObj *)create_obj_de4(7, 0x814F, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->sprite48, 0, -1, (void (*)(void *, s32))0, 0);
    obj->sprite48->x = 0x78;
    obj->sprite48->attr1 = 0x4A;
    lookup_or_alloc_13b4(0, 0x100D, -1, 1);
    lookup_or_alloc_13b4(0, 0x100E, -1, 1);
    obj->unk24 = 0x5000;
    obj->unk2C = 0xFFFFDD00;
    obj->unk28 = 0xA000;
    obj->unk30 = 0xFFFFDD00;
    block = heap_alloc(0x8000, 1, gGfxWorkBlockTag, 0);
    gUnk_03000C84((void *)gNintendoLogo, block);
    cpu_fast_set(block, (void *)0x06008000, (read_varlen_plus1((u8 *)gNintendoLogo) >> 2) & 0x1FFFFF);
    cpu_fast_set(gSceneBgMapA, (void *)0x0600E000, 0x140);
    fill = 0;
    cpu_fast_set(&fill, (void *)0x0600E500, 0x010000C0);
    gUnk_03000C84((void *)gDeveloperLogoCorporationMap, block);
    cpu_fast_set(block, (void *)0x0600C000, (read_varlen_plus1((u8 *)gDeveloperLogoCorporationMap) >> 2) & 0x1FFFFF);
    cpu_fast_set(gSceneBgMapB, (void *)0x0600E800, 0x140);
    heap_free_b(block);
    gUnk_03000C78 = (u32)sub_0800063C;
    save = ptr_03000ffc_plus_1ff8();
    *(u32 *)gUnk_0203FFF8 = *(u32 *)save;
    gUnk_0203FFF8[4] = save[4];
    flags = (struct SaveFlags7 *)&gUnk_0203FFF8[7];
    flags->lo2 = 0;
    cfg = (struct CfgFlags8 *)((u8 *)gUnk_03000FFC + 8);
    flags->b2 = cfg->b3;
    flags->b3 = cfg->b5;
    flags->b4 = cfg->lo3;
    flags->b7 = gSys.linkMode;
    reg = &gUnk_02000008;
    *reg = 0x1C08;
    gUnk_02000010[0] = 0;
    reg += 5;
    *reg = 99;
    obj->unk20 = 0x6300;
    cpu_fast_set(gScenePalette, reg + 0x37, 8);
    *(u16 *)0x02000080 = 0x7FFF;
    gSys.bgPalDirty = 0xFFFF;
    sprite_update_cd0((struct ObjNode *)obj->sprite40);
    sprite_update_cd0((struct ObjNode *)obj->sprite44);
    obj->unk38 = 0;
    obj->unk34 = 0x75;
    ((struct { u8 b0 : 1; u8 rest : 7; } *)&obj->flags1D)->b0 = 1;
    obj->flags0 = 0;
    *(u16 *)0x02000000 = 0x1140;
    return obj;
}

extern u16 gUnk_02000012;
extern vu16 gUnk_02000054; /* shadow of REG_BLDY */
extern const u8 gTextboxScenePalette[];
extern const u8 gSceneNextTaskTag[];
extern const u8 gTextboxOpenTag[];
/* One frame of a scene object. flags0 is its stage: 0-2 slide the two sprites in with a flicker and
 * the 0x86/0xDD sound cues, 3-4 fade the palette and show the textbox scene's graphics, 5-6 wait
 * (a key press skips it) and then remove the object and open the next textbox or scene task. While
 * stages 0-2 run and flags1D bit 0 is set, the sprites also scroll; the BG y offset follows unk20. */
void scene_step(struct SceneObj *obj)
{
    switch (obj->flags0)
    {
    case 0:
        obj->unk2C += obj->unk38;
        obj->unk30 += obj->unk38;
        obj->unk20 -= obj->unk38;
        obj->unk38 += obj->unk34;
        if (obj->unk20 <= 0)
        {
            obj->unk1C = 0x10;
            obj->unk20 = 0;
            obj->unk38 = -0x52C;
            set_slot_value(0x86, -1);
            obj->flags0 = 1;
        }
        break;
    case 1:
        if (obj->unk1C > 10)
            obj->unk20 ^= 0x200;
        else
            obj->unk20 ^= 0x100;
        if (--obj->unk1C == 0)
        {
            obj->unk1C = 100;
            gUnk_02000012 = 0;
            obj->flags0 = 2;
        }
        break;
    case 2:
        if (obj->unk1C == 0x50)
            set_slot_value(0xDD, -1);
        if (--obj->unk1C == 0)
        {
            obj->unk1C = 0x10;
            gUnk_02000050[0] = 0xBF;
            gUnk_02000054 = 0;
            obj->flags0 = 3;
        }
        break;
    case 3:
    {
        s32 timer;

        obj->unk1C--;
        gUnk_02000054 = 0x10 - obj->unk1C;
        timer = obj->unk1C;
        if (timer == 0)
        {
            obj_release_slots((struct ObjNode *)obj->sprite40);
            obj_release_slots((struct ObjNode *)obj->sprite44);
            cpu_fast_set(gTextboxScenePalette, &gUnk_02000080, 8);
            gSys.bgPalDirty = 0xFFFF;
            gUnk_02000008 = 0x1D0C;
            sprite_update_cd0((struct ObjNode *)obj->sprite48);
            obj->sprite48->unk12 |= 0x10;
            obj->unk1C = 0x10;
            obj->flags0 = 4;
        }
        break;
    }
    case 4:
    {
        s32 timer;

        obj->unk1C--;
        gUnk_02000054 = obj->unk1C;
        if (gSys.keys[0].pressed & 0xB)
        {
            u32 level = (u8)obj->unk1C;

            obj->unk1C = 0x10 - level;
            obj->flags0 = 6;
            break;
        }
        timer = obj->unk1C;
        if (timer == 0)
        {
            obj->unk1C = 0x78;
            ((struct { u8 b0 : 1; u8 b12 : 2; u8 b3 : 1; u8 b4 : 1; u8 rest : 3; } __attribute__((packed)) *)&obj->sprite48->unk12)->b4 = 0;
            ((struct { u8 b0 : 1; u8 b12 : 2; u8 b3 : 1; u8 b4 : 1; u8 rest : 3; } __attribute__((packed)) *)&obj->sprite48->unk12)->b12 = 1;
            obj->flags0 = 5;
        }
        break;
    }
    case 5:
        if (!(gSys.keys[0].pressed & 0xB) && --obj->unk1C != 0)
            break;
        obj->unk1C = 0x10;
        obj->flags0 = 6;
        break;
    case 6:
    {
        s32 timer;

        obj->unk1C--;
        gUnk_02000054 = 0x10 - obj->unk1C;
        timer = obj->unk1C;
        if (timer == 0)
        {
            if (obj != NULL)
            {
                obj->vtable = gSceneStepClass;
                run_pending_obj_callbacks();
                if (obj->child3C != NULL)
                    task_remove(obj->child3C, 3);
                task_remove((struct ListNode *)obj, 3);
            }
            if (gSys.lang == 7)
            {
                gSys.lang = 0;
                textbox_open(heap_alloc2(0x54, 0, gTextboxOpenTag, 0), 8, (u8 *)gTextboxOpenTag, 1);
            }
            else
            {
                scene_start_task(heap_alloc2(0xE4, 0, gSceneNextTaskTag, 0), 8, (u8 *)gSceneNextTaskTag, 0);
            }
            return;
        }
        break;
    }
    }
    if (obj->flags0 <= 2)
    {
        s32 bgY;

        if (obj->flags0 != 0 && (obj->flags1D & 1))
        {
            obj->unk24 -= 0x180;
            obj->unk28 += 0x180;
            obj->unk2C += obj->unk38;
            obj->unk30 += obj->unk38;
            obj->unk38 += obj->unk34;
            if (obj->unk2C > 0x5DFF)
            {
                obj->unk2C = 0x5E00;
                obj->unk30 = 0x5E00;
                setup_obj_10bc((struct ObjNode *)obj->sprite40, 2, 0x100D, 1, -1, -1, -1, -1);
                obj_load_record((struct RecObj *)obj->sprite40, 0, -1, (void (*)(void *, s32))0, 0);
                sprite_update_cd0((struct ObjNode *)obj->sprite40);
                ((struct { u32 lo6 : 6; u32 b6 : 1; u32 b7 : 1; } __attribute__((packed)) *)((u8 *)obj->sprite40 + 0x11))->b6 ^= 1;
                ((struct { u8 b0 : 1; u8 b12 : 2; u8 b3 : 1; u8 b4 : 1; u8 rest : 3; } __attribute__((packed)) *)&obj->sprite40->unk12)->b12 = 1;
                setup_obj_10bc((struct ObjNode *)obj->sprite44, 2, 0x100E, 1, -1, -1, -1, -1);
                obj_load_record((struct RecObj *)obj->sprite44, 0, -1, (void (*)(void *, s32))0, 0);
                sprite_update_cd0((struct ObjNode *)obj->sprite44);
                ((struct { u8 b0 : 1; u8 b12 : 2; u8 b3 : 1; u8 b4 : 1; u8 rest : 3; } __attribute__((packed)) *)&obj->sprite44->unk12)->b12 = 1;
                ((struct { u8 b0 : 1; u8 rest : 7; } *)&obj->flags1D)->b0 = 0;
            }
        }
        bgY = obj->unk20 / 256;
        gUnk_02000012 = bgY;
        obj->sprite40->x = obj->unk24 / 256;
        obj->sprite40->attr1 = obj->unk2C / 256;
        obj->sprite44->x = obj->unk28 / 256;
        obj->sprite44->attr1 = obj->unk30 / 256;
    }
    update_obj_list();
}

struct SceneObj *scene_start_task(struct SceneObj *obj, u32 prio, u8 *tag, u32 mode)
{
  struct Bits1D
  {
    u8 lo2 : 2;
    u8 b23 : 2;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 hi : 2;
  };
  struct Sys *sys;
  u8 *save;
  struct SaveFlags7 *flags;
  struct CfgFlags8 *cfg;
  void **digitsSlot;
  void *block;
  u16 *first;
  u16 *tbl;
  u32 code;
  u32 i;
  u8 *palette;
  task_insert((struct ListNode *)obj, prio, tag);
  obj->vtable = gMapSceneClass;
  gUnk_02000080 = 0x7FFF;
  sys = &gSys;
  sys->bgPalDirty = 1;
  *((u16 *) 0x02000000) = 0;
  frame_update();
  sys->keys[0].interval = 8;
  save = ptr_03000ffc_plus_1ff8();
  *((u32 *) gUnk_0203FFF8) = *((u32 *) save);
  gUnk_0203FFF8[4] = save[4];
  flags = (struct SaveFlags7 *) (&gUnk_0203FFF8[7]);
  flags->lo2 = 0;
  cfg = (struct CfgFlags8 *) (((u8 *) gUnk_03000FFC) + 8);
  flags->b2 = cfg->b3;
  flags->b3 = cfg->b5;
  flags->b4 = cfg->lo3;
  flags->b7 = sys->linkMode;
  gUnk_03000DA0 = (u8 *) heap_alloc2(0x154, 0, gMapScrollTag, 1);
  digitsSlot = (void **) (((u8 *) obj) + 0xB8);
  *digitsSlot = set_obj_digits(heap_alloc2(0x24, 0, gDigitsObjTag, 0), 8, (u8 *)gDigitsObjTag, *((u32 *) gUnk_0203FFF8), gUnk_0203FFF8[4]);
  ((struct TextBoxObj *) (*digitsSlot))->owner14 = (u8 *) obj;
  obj->unkBC = (mode != 0) ? (mode - 1) : (0);
  ((struct Bits1D *) (&obj->flags1D))->lo2 = 0;
  obj->unk1C = 0x10;
  ((struct Bits1D *) (&obj->flags1D))->b4 = 0;
  ((struct Bits1D *) (&obj->flags1D))->b5 = 1;
  obj->flags80 = 0;
  for (i = 0; i < 5; i++)
  {
    register u8 *fill asm("r1") = &((u8 *) obj)[0x81 + i];
    register u8 ff asm("r0") = 0xFF;
    *fill = ff;
  }
  gUnk_03000C78 = 0;
  block = heap_alloc(0x8000, 1, gGfxWorkBlockTag, 0);
  gUnk_03000C84(gTitleSkyCopyright, block);
  cpu_fast_set(block, (void *) 0x06000000, (read_varlen_plus1(gTitleSkyCopyright) >> 2) & 0x1FFFFF);
  gUnk_03000C84(gSharedBg083a61ec, block);
  cpu_fast_set(block, (void *) 0x06004000, (read_varlen_plus1(gSharedBg083a61ec) >> 2) & 0x1FFFFF);
  cpu_fast_set(gMapStartBg0Map, (void *) 0x0600C000, 0x140);
  cpu_fast_set(gMapStartBg1Map, (void *) 0x0600D000, 0x400);
  cpu_fast_set(gMapStartBg2Map, (void *) 0x0600C800, 0x138);
  heap_free_b(block);
  init_obj_09a8(0, 0, 0, 0);
  first = (u16 *) gMapStartFirstObjectByLang;
  code = first[gSys.lang];
  tbl = (u16 *) gMapStartObjectTable;
  ((void **) (&obj->unkC0))[0] = create_obj_de4(0, code, tbl[1], -1, -1, -1, -1);
  obj_load_record(((void **) (&obj->unkC0))[0], 0, -1, 0, 0);
  for (i = 1; i < 9; i++)
  {
    ((void **) (&obj->unkC0))[i] = create_obj_de4(0, tbl[i * 2], tbl[(i * 2) + 1], -1, -1, -1, -1);
    obj_load_record(((void **) (&obj->unkC0))[i], 0, -1, 0, 0);
  }

  if (mode == 0)
  {
    obj->unk20 = 0x7800;
    obj->unk24 = 0;
    {
      u32 scale = 0x200;
      *((u16 *) (((u8 *) obj) + 0x2A)) = scale;
    }
    obj_load_record((struct RecObj *)obj->unkD4, 0, 0, (void (*)(void *, s32))0, 0);
    obj->unkD4->x = 0x78;
    obj->unkD4->attr1 = 0;
    ((struct Lo4Bits *) (&obj->unkD4->flags1F))->lo2 = 0;
    ((struct Lo4Bits *) (&obj->unkD4->flags1F))->b23 = 1;
    obj->unkD4->unkE = 2;
    sprite_update_cd0((struct ObjNode *)obj->unkD4);
  }
  else
  {
    map_obj_draw_obj_setup_sprites(obj, mode);
  }
  gUnk_03000C78 = (u32) sub_0800063C;
  {
    register vu16 *bg asm("r1") = gUnk_02000050;
    *bg = 0xBF;
    bg += 2;
    *bg = 0x10;
    bg -= 38;
    *bg = 0x1802;
    bg++;
    *bg = 0x5A03;
    bg++;
    *bg = 0x5984;
  }
  {
    vu16 *ofs = gUnk_02000010;
    *ofs = 0;
    ofs++;
    *ofs = 0;
    ofs++;
    *ofs = 0;
    ofs++;
    *ofs = 0;
  }
  if (gSys.linkMode == 0)
  {
    palette = gMapPaletteB;
  }
  else
  {
    palette = gMapPaletteA;
  }
  cpu_fast_set(palette, &gUnk_02000080, 0x70);
  gUnk_02000080 = 0x7FFF;
  gSys.bgPalDirty = 0xFFFF;
  ((struct 
  {
    s16 unk0;
    u16 unk2;
  } *) ((u8 *)&gSys))->unk0 = -1;
  set_irq_callback(2, hblank_scroll_table_dma);
  set_slot_target(0, 0x29, -1);
  if (mode == 0)
  {
    ((struct Lo4Bits *) (&obj->flags1D))->b23 = 0;
    *((u16 *) 0x02000000) |= 0x1241;
  }
  else
  {
    ((struct Lo4Bits *) (&obj->flags1D))->b23 = 2;
    *((u16 *) 0x02000000) |= 0x1741;
  }
  return obj;
}

void scene_reset_sprites(struct SceneObj *obj)
{
    obj_release_slots(obj->unkD8);
    obj_load_record((struct RecObj *)obj->unkE0, 0, 0, (void (*)(void *, s32))0, 0);
    obj->unkE0->x = 0x79;
    obj->unkE0->attr1 = 0x50;
    obj->unkE0->unk4 = 0x100;
    obj->unkE0->unk6 = 0x100;
    ((struct Lo4Bits *)&obj->unkE0->flags1F)->lo2 = 0;
    ((struct Lo4Bits *)&obj->unkE0->flags1F)->b23 = 0;
    obj->unkE0->unkE = 2;
    sprite_update_cd0((struct ObjNode *)obj->unkE0);
    obj_load_record((struct RecObj *)obj->unkD4, 2, 0, (void (*)(void *, s32))0, 0);
    obj->unkD4->x = 0x78;
    obj->unkD4->attr1 = 0x8C;
    ((struct Lo4Bits *)&obj->unkD4->flags1F)->lo2 = 0;
    ((struct Lo4Bits *)&obj->unkD4->flags1F)->b23 = 1;
    obj->unkD4->unkE = 2;
    {
        u8 m = obj->unkD4->unk12;
        obj->unkD4->unk12 = m | 0x10;
    }
    sprite_update_cd0((struct ObjNode *)obj->unkD4);
    obj->unk20 = 0x7800;
    obj->unk24 = 0x8C00;
    ((struct Bit5Bits *)&obj->flags1D)->bit5 = 0;
    /* plain addresses: reload turns each address load into `adds rX, #d` of the previous one */
    *(u16 *)0x02000018 = 0;
    *(u16 *)0x0200001A = 0;
    *(u16 *)0x02000020 = 0x100;
    *(u16 *)0x02000022 = 0;
    *(u16 *)0x02000024 = 0;
    *(u16 *)0x02000026 = 0x100;
    *(u32 *)0x02000028 = 0;
    *(u32 *)0x0200002C = 0;
    gUnk_02000008 = 0x1802;
    *(u16 *)0x02000010 = 0;
    *(u16 *)0x02000012 = 0;
    *(u16 *)0x02000000 |= 0x100;
    obj->unk30 = 0;
    obj->unk34 = 0x100;
    obj->unk38 = 0x100;
    obj->flags80 = 0xFF;
}
extern const u8 gAnimTable083a8e38[];
void map_obj_draw_obj_setup_sprites(struct SceneObj *obj, u32 count)
{
  u8 i;
  s32 j;
  s32 y;
  struct SpriteObj **slot;
  const u8 *table;
  u8 *lang;
  obj_release_slots(obj->unkD8);
  obj_release_slots(obj->unkC0);
  i = 2;
  j = 0;
  table = gAnimTable083a8e38;
  lang = &gSysLang;
  for (y = 0x64; y < 0xA0; i++, j++, y += 20)
  {
    slot = &((struct SpriteObj **) (&obj->unkC0))[i];
    obj_load_record((struct RecObj *)(*slot), table[((*lang) * 3) + j], 0, (void (*)(void *, s32))0, 0);
    (*slot)->x = 0xB4;
    (*slot)->attr1 = y;
    sprite_update_cd0((struct ObjNode *)(*slot));
  }

  obj_load_record((struct RecObj *)obj->unkC4, 0xD, 0, (void (*)(void *, s32))0, 0);
  obj->unkC4->x = 0x70;
  obj->unkC4->attr1 = (obj->unkBC * 20) + 0x5C;
  sprite_update_cd0((struct ObjNode *)obj->unkC4);
  obj_load_record((struct RecObj *)obj->unkE0, 0, 0, (void (*)(void *, s32))0, 0);
  obj->unkE0->x = 0x79;
  obj->unkE0->attr1 = 0x50;
  obj->unkE0->unk4 = 0x100;
  obj->unkE0->unk6 = 0x100;
  ((struct Lo4Bits *) (&obj->unkE0->flags1F))->lo2 = 0;
  ((struct Lo4Bits *) (&obj->unkE0->flags1F))->b23 = 0;
  obj->unkE0->unkE = 2;
  sprite_update_cd0((struct ObjNode *)obj->unkE0);
  obj_load_record((struct RecObj *)obj->unkD4, 4, 0, (void (*)(void *, s32))0, 0);
  obj->unkD4->x = 0x40;
  obj->unkD4->attr1 = 0x8C;
  ((struct Lo4Bits *) (&obj->unkD4->flags1F))->lo2 = 0;
  ((struct Lo4Bits *) (&obj->unkD4->flags1F))->b23 = 1;
  obj->unkD4->unkE = 2;
  sprite_update_cd0((struct ObjNode *)obj->unkD4);
  obj_load_record((struct RecObj *)obj->unkDC, ((count - 1) * 3) + 1, 0, (void (*)(void *, s32))0, 0);
  obj->unkDC->x = 0x40;
  obj->unkDC->attr1 = 0x8C;
  ((struct Lo4Bits *) (&obj->unkDC->flags1F))->lo2 = 1;
  obj->unkDC->unkE = 1;
  sprite_update_cd0((struct ObjNode *)obj->unkDC);
  ((struct Lo4Bits *) (&obj->flags1D))->lo2 = 1;
  gBgRequestPtr[1] |= 0x20;
  gBgRequestPtr[0x40] = 0xF0;
  gBgRequestPtr[0x41] = 0;
  gBgRequestPtr[0x44] = 0xA0;
  gBgRequestPtr[0x45] = 0x90;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x48]))->bg0 = 1;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x48]))->bg1 = 1;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x48]))->bg2 = 1;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x48]))->bg3 = 1;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x48]))->obj = 0;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x48]))->effects = 1;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x4A]))->bg0 = 1;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x4A]))->bg1 = 1;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x4A]))->bg2 = 1;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x4A]))->bg3 = 1;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x4A]))->obj = 1;
  ((struct WinLayerBits *) (&gBgRequestPtr[0x4A]))->effects = 1;
  *(u16 *)0x02000018 = 0;
  *(u16 *)0x0200001A = 0;
  *(u16 *)0x02000020 = 0x100;
  *(u16 *)0x02000022 = 0;
  *(u16 *)0x02000024 = 0;
  *(u16 *)0x02000026 = 0x100;
  *(u32 *)0x02000028 = 0;
  *(u32 *)0x0200002C = 0;
  obj->unk30 = 0;
  obj->unk34 = 0x100;
  obj->unk38 = 0x100;
  sio_multi_setup();
}

/* A zooming logo part of the map scene: velocity, y position and scale (0x100 = 1:1). */
struct MapTween
{
    s16 t;                          /* velocity, then the frame in its tween table */
    u8 filler2[2];
    s32 y;
    s32 scaleX;
    s32 scaleY;
};

/* bg_affine_set's source and result (BgAffineSet). */
struct BgAffineSrc
{
    s32 texX;
    s32 texY;
    s16 scrX;
    s16 scrY;
    s16 sx;
    s16 sy;
    u16 alpha;
    u8 filler12[2];
};

struct BgAffineDst
{
    s16 pa;
    s16 pb;
    s16 pc;
    s16 pd;
    s32 dx;
    s32 dy;
};

/* gUnk_0203FFF8 (scene_create copies the save header there) */
struct SaveHeader
{
    u8 filler0[7];
    struct SaveFlags7 flags7;
};

static inline void dma_cnt_stop(u8 *base)
{
    *(vu16 *)(base + 0xA) &= 0xC5FF;
    *(vu16 *)(base + 0xA) &= 0x7FFF;
    *(vu16 *)(base + 0xA);
}

/* The map scene (scene_start_task, gMapSceneClass): the same object as struct SceneObj. */
struct MapScene
{
    u8 state;                       /* 0x00 */
    u8 filler1[0x18 - 1];
    const void *vtable;             /* 0x18 */
    s8 timer;                       /* 0x1C */
    u8 menuAnim : 2;                /* 0x1D */
    u8 fadeNext : 2;
    u8 closing : 1;
    u8 canSkip : 1;
    u8 row : 2;
    u8 filler1E[2];
    s32 x;                          /* 0x20 */
    s32 y;                          /* 0x24 */
    s16 velX;                       /* 0x28 */
    s16 velY;                       /* 0x2A */
    struct MapTween tweens[3];      /* 0x2C */
    s16 vel5C;                      /* 0x5C */
    u8 filler5E[2];
    s32 y60;                        /* 0x60 */
    s32 x64;                        /* 0x64 */
    s32 y68;                        /* 0x68 */
    s16 velX6C;                     /* 0x6C */
    s16 velY6E;                     /* 0x6E */
    u8 filler70[0x80 - 0x70];
    s8 parts[6];                    /* 0x80: state of each part, < 0 when done */
    u16 frame86;                    /* 0x86 */
    u8 filler88[0x94 - 0x88];
    struct BgAffineSrc affSrc;      /* 0x94 */
    struct BgAffineDst affDst;      /* 0xA8 */
    void *digits;                   /* 0xB8 */
    s8 cursor;                      /* 0xBC */
    u8 fillerBD[3];
    struct SpriteObj *sprites[9];   /* 0xC0 */
};

/* HBlank interrupt: moves the map's four scroll layers one step, sets each scanline's BG1 horizontal
 * offset from the scroll group it falls in, then starts the HBlank DMA that feeds the remaining
 * scanlines' offsets to BG1HOFS. */
void hblank_scroll_table_dma(void)
{
    struct HblankScroll *scroll;
    u16 *line;
    s32 group;
    u8 lineNo;
    u16 hofs;
    register u32 lastLine asm("r3");
    u8 *base;
    vu16 *bg1Hofs;
    vu32 *dma;

    scroll = gUnk_03000DA0;
    scroll->groupPos[0] -= 0x40;
    scroll->groupPos[1] -= 0x80;
    scroll->groupPos[2] -= 0x40;
    scroll->groupPos[3] -= 0x20;
    lineNo = 0;
    line = scroll->lineHofs;
    group = 0;
    do
    {
        do
        {
            u8 *tbl = gUnk_03000DA0;

            hofs = *(s32 *)(tbl + (group << 2)) / 0x100;
            lastLine = gScrollGroupEnd[group];
        } while (0);
        group++;
        while (lineNo <= lastLine)
        {
            *line = hofs;
            lineNo++;
            line++;
        }
    } while (group <= 4);
    bg1Hofs = (vu16 *)0x04000014;
    base = gUnk_03000DA0;
    *bg1Hofs = *(u16 *)(base + 0x14);
    dma = (vu32 *)0x040000B0;
    *(vu16 *)0x040000BA = 0;
    dma[0] = (u32)(base + 0x16);
    dma[1] = (u32)bg1Hofs;
    dma[2] = 0xA2400001;
}

void bg_affine_set(struct BgAffineSrc *src, struct BgAffineDst *dst, u32 count);
void sub_081DB79C(u32 arg);
/* ROM data, but declared without const: the original's load is not "unchanging", so the extend
 * after `obj->state = ...; if (obj->state == 2)` stays (lsls/lsrs after the strb). */
extern u8 gFadeNextStateTable[];
extern const s16 gMapZoomTweenTable[];
extern const s16 gObjTweenSlot2[];
extern const s16 gObjTweenSlot3[];
extern u16 gUnk_0200000C;
extern const u8 gMapFadeOpenScreenTag[];
void map_scene_update(struct MapScene *obj)
{
    update_obj_list();
    switch (obj->state)
    {
    case 0:
    {
        s32 t;

        obj->timer--;
        gUnk_02000054 = obj->timer;
        t = obj->timer;
        if (t == 0)
        {
            obj->state = gFadeNextStateTable[obj->fadeNext];
            if (obj->state == 2)
                obj->timer = 60;
        }
        break;
    }
    case 1:
    {
        s32 i;

        for (i = 0; i < 6; i++)
        {
            if (obj->parts[i] < 0)
                continue;
            switch (i)
            {
            case 0:
                switch (obj->parts[0])
                {
                case 0:
                    obj->y += obj->velY;
                    obj->velY += 0x20;
                    if (obj->y > 0x8BFF)
                    {
                        obj->y = 0x8C00;
                        obj_load_record((struct RecObj *)obj->sprites[5], 1, 0, (void (*)(void *, s32))0, 0);
                        ((struct SpriteFlags12 *)&obj->sprites[5]->unk12)->mode = 1;
                        obj->parts[0] = 1;
                    }
                    break;
                case 1:
                    if (obj->sprites[5]->unk12 & 8)
                    {
                        obj_load_record((struct RecObj *)obj->sprites[5], 2, 0, (void (*)(void *, s32))0, 0);
                        ((struct SpriteFlags12 *)&obj->sprites[5]->unk12)->mode = 1;
                        obj->parts[0] = 2;
                    }
                    break;
                case 2:
                    if (obj->sprites[5]->unk12 & 8)
                    {
                        obj_load_record((struct RecObj *)obj->sprites[5], 3, 0, (void (*)(void *, s32))0, 0);
                        ((struct SpriteFlags12 *)&obj->sprites[5]->unk12)->mode = 1;
                        obj->parts[0] = 3;
                    }
                    break;
                case 3:
                    if (obj->sprites[5]->unk12 & 8)
                    {
                        obj_load_record((struct RecObj *)obj->sprites[5], 4, 0, (void (*)(void *, s32))0, 0);
                        *(u16 *)0x02000000 |= 0x400;
                        obj->tweens[0].t = 0xA00;
                        obj->tweens[0].y = 0x9100;
                        obj->tweens[0].scaleX = 0x33;
                        obj->tweens[0].scaleY = 0x33;
                        obj->affSrc.texX = 0x7800;
                        obj->affSrc.texY = 0x4000;
                        obj->affSrc.scrX = 0x78;
                        obj->affSrc.scrY = 0x40;
                        obj->affSrc.sx = 0x100;
                        obj->affSrc.sy = 0x100;
                        obj->affSrc.alpha = 0;
                        obj->parts[0] = 4;
                        obj->parts[1] = 0;
                        obj->frame86 = 0;
                    }
                    break;
                case 4:
                    if (obj->frame86 < 0xFFFF)
                    {
                        switch (obj->frame86)
                        {
                        case 0x20:
                            obj->tweens[1].t = 0x9A6;
                            obj->tweens[1].y = 0x9200;
                            obj->tweens[1].scaleX = 0x33;
                            obj->tweens[1].scaleY = 0x33;
                            obj_load_record((struct RecObj *)obj->sprites[8], 0, 0, (void (*)(void *, s32))0, 0);
                            obj->sprites[8]->x = 0x79;
                            obj->sprites[8]->attr1 = 0x92;
                            obj->sprites[8]->unk4 = 0x33;
                            obj->sprites[8]->unk6 = 0x33;
                            ((struct Lo4Bits *)&obj->sprites[8]->flags1F)->lo2 = 1;
                            ((struct Lo4Bits *)&obj->sprites[8]->flags1F)->b23 = 1;
                            obj->sprites[8]->unkE = 0;
                            sprite_update_cd0((struct ObjNode *)obj->sprites[8]);
                            obj->parts[2] = 0;
                            break;
                        case 0x40:
                            obj->tweens[2].t = 0x799;
                            obj->tweens[2].y = 0x8F00;
                            obj->tweens[2].scaleX = 0x33;
                            obj->tweens[2].scaleY = 0x33;
                            obj_load_record((struct RecObj *)obj->sprites[6], 0, 0, (void (*)(void *, s32))0, 0);
                            obj->sprites[6]->x = 0x76;
                            obj->sprites[6]->attr1 = 0x8F;
                            obj->sprites[6]->unk4 = 0x33;
                            obj->sprites[6]->unk6 = 0x33;
                            ((struct Lo4Bits *)&obj->sprites[6]->flags1F)->lo2 = 1;
                            ((struct Lo4Bits *)&obj->sprites[6]->flags1F)->b23 = 1;
                            obj->sprites[6]->unkE = 0;
                            sprite_update_cd0((struct ObjNode *)obj->sprites[6]);
                            obj->parts[3] = 0;
                            break;
                        }
                        obj->frame86++;
                    }
                    break;
                case 5:
                    if (obj->sprites[5]->unk12 & 8)
                    {
                        u16 *bg;

                        obj_load_record((struct RecObj *)obj->sprites[5], 2, 0, (void (*)(void *, s32))0, 0);
                        ((struct SpriteFlags12 *)&obj->sprites[5]->unk12)->bit4 = 1;
                        obj_release_slots((struct ObjNode *)obj->sprites[6]);
                        obj->parts[0] = -1;
                        gUnk_02000008 = 0x1802;
                        bg = gUnk_02000010;
                        *bg = 0;
                        bg++;
                        *bg = 0;
                        *(u16 *)0x02000000 |= 0x100;
                        if (!obj->closing)
                        {
                            obj->timer = 60;
                            obj->state = 2;
                        }
                    }
                    break;
                }
                obj->sprites[5]->x = obj->x / 256;
                obj->sprites[5]->attr1 = obj->y / 256;
                break;
            case 1:
            {
                switch (obj->parts[1])
                {
                case 0:
                    obj->tweens[0].t -= 0x62;
                    obj->tweens[0].y -= obj->tweens[0].t;
                    obj->tweens[0].scaleX += 5;
                    obj->tweens[0].scaleY = obj->tweens[0].scaleX;
                    if (obj->tweens[0].scaleX > 0xFF)
                    {
                        gUnk_0200000C = 0x5985;
                        obj->tweens[0].scaleX = 0x100;
                        obj->parts[1] = 1;
                        obj->tweens[0].t = 0;
                    }
                    break;
                case 1:
                    obj->tweens[0].scaleX = gMapZoomTweenTable[obj->tweens[0].t * 2];
                    obj->tweens[0].scaleY = gMapZoomTweenTable[obj->tweens[0].t * 2 + 1];
                    if ((u16)++obj->tweens[0].t == 0x11)
                        obj->parts[1] = -1;
                    break;
                }
                obj->affSrc.sx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, obj->tweens[0].scaleX);
                obj->affSrc.sy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, obj->tweens[0].scaleY);
                obj->affSrc.scrY = obj->tweens[0].y / 256;
                bg_affine_set(&obj->affSrc, &obj->affDst, 1);
                *(vu16 *)0x02000020 = obj->affDst.pa;
                *(vu16 *)0x02000022 = obj->affDst.pb;
                *(vu16 *)0x02000024 = obj->affDst.pc;
                *(vu16 *)0x02000026 = obj->affDst.pd;
                *(vu32 *)0x02000028 = obj->affDst.dx;
                *(vu32 *)0x0200002C = obj->affDst.dy;
                break;
            }
            case 2:
                switch (obj->parts[2])
                {
                case 0:
                    obj->tweens[1].t -= 0x62;
                    obj->tweens[1].y -= obj->tweens[1].t;
                    obj->tweens[1].scaleX += 5;
                    obj->tweens[1].scaleY = obj->tweens[1].scaleX;
                    if (obj->tweens[1].scaleX > 0xFF)
                    {
                        obj->tweens[1].scaleX = 0x100;
                        obj->parts[2] = 1;
                        obj->tweens[1].t = 0;
                    }
                    break;
                case 1:
                    obj->tweens[1].scaleX = gObjTweenSlot2[obj->tweens[1].t * 2];
                    obj->tweens[1].scaleY = gObjTweenSlot2[obj->tweens[1].t * 2 + 1];
                    if ((u16)++obj->tweens[1].t == 0x11)
                        obj->parts[2] = -1;
                    break;
                }
                obj->sprites[8]->attr1 = obj->tweens[1].y / 256;
                obj->sprites[8]->unk4 = obj->tweens[1].scaleX;
                obj->sprites[8]->unk6 = obj->tweens[1].scaleY;
                break;
            case 3:
                switch (obj->parts[3])
                {
                case 0:
                    obj->tweens[2].t -= 0x62;
                    if (obj->tweens[2].t < 0)
                    {
                        struct Lo4Bits *f = (struct Lo4Bits *)&obj->sprites[6]->flags1F;

                        f->b23 = 0;
                        f->lo2 = 0;
                    }
                    obj->tweens[2].y -= obj->tweens[2].t;
                    obj->tweens[2].scaleX += 5;
                    obj->tweens[2].scaleY = obj->tweens[2].scaleX;
                    if (obj->tweens[2].scaleX > 0xFF)
                    {
                        obj->tweens[2].scaleX = 0x100;
                        obj->parts[3] = 1;
                        obj->tweens[2].t = 0;
                    }
                    break;
                case 1:
                    obj->tweens[2].scaleX = gObjTweenSlot3[obj->tweens[2].t * 2];
                    obj->tweens[2].scaleY = gObjTweenSlot3[obj->tweens[2].t * 2 + 1];
                    if ((u16)++obj->tweens[2].t == 0x11)
                    {
                        obj_load_record((struct RecObj *)obj->sprites[5], 5, 0, (void (*)(void *, s32))0, 0);
                        obj->parts[0] = 5;
                        obj->canSkip = 0;
                        obj->parts[3] = -1;
                    }
                    break;
                }
                obj->sprites[6]->attr1 = obj->tweens[2].y / 256;
                obj->sprites[6]->unk4 = obj->tweens[2].scaleX;
                obj->sprites[6]->unk6 = obj->tweens[2].scaleY;
                break;
            }
        }
        if (!obj->closing)
        {
            if (obj->canSkip && (gSys.keys[0].pressed & 0xF))
            {
                obj->closing = 1;
                obj->timer = 0x10;
            }
        }
        else
        {
            s32 t;

            obj->timer--;
            /* a plain address (not gUnk_02000054): this store makes CSE forget the flags byte */
            *(vu16 *)0x02000054 = 0x10 - obj->timer;
            t = obj->timer;
            if (t == 0)
            {
                obj->state = 0;
                obj->fadeNext = 1;
                obj->timer = 0x10;
                scene_reset_sprites((struct SceneObj *)obj);
                *(u16 *)0x02000000 |= 0x1741;
            }
        }
        break;
    }
    case 2:
        if (--obj->timer == 0)
        {
            obj->y60 = 0x7800;
            obj_load_record((struct RecObj *)obj->sprites[0], 0, 0, (void (*)(void *, s32))0, 0);
            obj->sprites[0]->x = 0x78;
            obj->sprites[0]->attr1 = 0x78;
            ((struct Lo4Bits *)&obj->sprites[0]->flags1F)->lo2 = 0;
            ((struct Lo4Bits *)&obj->sprites[0]->flags1F)->b23 = 0;
            obj->sprites[0]->unkE = 0;
            sprite_update_cd0((struct ObjNode *)obj->sprites[0]);
            obj->state = 3;
        }
        break;
    case 3:
        if (gSys.keys[0].pressed & 9)
        {
            obj->vel5C = 0;
            obj->parts[4] = 2;
            obj->velX = 0;
            obj->parts[0] = 6;
            set_slot_value(0x60, -1);
            obj->state = 4;
        }
        break;
    case 4:
    {
        s32 i;

        for (i = 0; i < 6; i++)
        {
            if (obj->parts[i] < 0)
                continue;
            switch (i)
            {
            case 0:
                switch (obj->parts[0])
                {
                case 6:
                    obj->velX -= 0x66;
                    obj->x += obj->velX;
                    if (obj->x <= 0x2000)
                    {
                        obj->x = 0x4000;
                        obj_load_record((struct RecObj *)obj->sprites[5], 6, 0, (void (*)(void *, s32))0, 0);
                        obj->frame86 = 0;
                        obj->parts[0] = 7;
                    }
                    break;
                case 7:
                    if (obj->sprites[5]->unk12 & 8)
                    {
                        obj_load_record((struct RecObj *)obj->sprites[5], 4, 0, (void (*)(void *, s32))0, 0);
                        obj->parts[0] = -1;
                    }
                    if (obj->frame86 < 0xFFFF)
                    {
                        if (obj->frame86 == 0xF)
                        {
                            obj->x64 = 0x4000;
                            obj->y68 = 0x8200;
                            obj->velX6C = 0x180;
                            obj->velY6E = 0x600;
                            obj_load_record((struct RecObj *)obj->sprites[1], 0xB, 0, (void (*)(void *, s32))0, 0);
                            obj->sprites[1]->x = 0x40;
                            obj->sprites[1]->attr1 = 0x82;
                            ((struct Lo4Bits *)&obj->sprites[1]->flags1F)->lo2 = 0;
                            ((struct Lo4Bits *)&obj->sprites[1]->flags1F)->b23 = 0;
                            obj->sprites[1]->unkE = 0;
                            sprite_update_cd0((struct ObjNode *)obj->sprites[1]);
                            obj->parts[5] = 0;
                        }
                        obj->frame86++;
                    }
                    break;
                }
                obj->sprites[5]->x = obj->x / 256;
                obj->sprites[5]->attr1 = obj->y / 256;
                break;
            case 4:
                if (obj->parts[4] == 2)
                {
                    obj->vel5C -= 0x62;
                    obj->y60 -= obj->vel5C;
                    if (obj->y60 > 0xAFFF)
                    {
                        obj_release_slots((struct ObjNode *)obj->sprites[0]);
                        obj->parts[4] = -1;
                    }
                }
                obj->sprites[0]->attr1 = obj->y60 / 256;
                break;
            case 5:
                switch (obj->parts[5])
                {
                case 0:
                    obj->velY6E -= 0x62;
                    obj->y68 -= obj->velY6E;
                    obj->x64 += obj->velX6C;
                    if (obj->velY6E < 0 && obj->y68 > 0x8BFF)
                    {
                        obj->y68 = 0x8C00;
                        obj->row = 2;
                        obj->parts[5] = 1;
                    }
                    break;
                case 1:
                    if (obj->y68 / 256 <= obj->row * 20 + 0x5C)
                    {
                        obj_load_record((struct RecObj *)obj->sprites[obj->row + 2], gAnimTable083a8e38[gSys.lang * 3 + obj->row], 0, (void (*)(void *, s32))0, 0);
                        obj->sprites[obj->row + 2]->x = 0xB4;
                        obj->sprites[obj->row + 2]->attr1 = obj->row * 20 + 0x64;
                        sprite_update_cd0((struct ObjNode *)obj->sprites[obj->row + 2]);
                        if (obj->row == 0)
                        {
                            obj_load_record((struct RecObj *)obj->sprites[1], 0xC, 0, (void (*)(void *, s32))0, 0);
                            obj->parts[5] = 2;
                        }
                        else
                        {
                            obj->row--;
                        }
                    }
                    if (obj->parts[5] == 1)
                        obj->y68 -= 0x600;
                    break;
                case 2:
                    if (obj->sprites[1]->unk12 & 8)
                    {
                        obj_load_record((struct RecObj *)obj->sprites[1], 0xD, 0, (void (*)(void *, s32))0, 0);
                        obj_load_record((struct RecObj *)obj->sprites[7], 0, 0, (void (*)(void *, s32))0, 0);
                        obj->sprites[7]->x = 0x40;
                        obj->sprites[7]->attr1 = 0x8C;
                        ((struct Lo4Bits *)&obj->sprites[7]->flags1F)->lo2 = 1;
                        obj->sprites[7]->unkE = 1;
                        sprite_update_cd0((struct ObjNode *)obj->sprites[7]);
                        obj->menuAnim = 0;
                        gBgRequestPtr[1] |= 0x20;
                        gBgRequestPtr[0x40] = 0xF0;
                        gBgRequestPtr[0x41] = 0;
                        gBgRequestPtr[0x44] = 0xA0;
                        gBgRequestPtr[0x45] = 0x90;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg0 = 1;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg1 = 1;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg2 = 1;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg3 = 1;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x48])->obj = 0;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x48])->effects = 1;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg0 = 1;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg1 = 1;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg2 = 1;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg3 = 1;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->obj = 1;
                        ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->effects = 1;
                        sio_multi_setup();
                        obj->state = 5;
                    }
                    break;
                }
                obj->sprites[1]->x = obj->x64 / 256;
                obj->sprites[1]->attr1 = obj->y68 / 256;
                break;
            }
        }
        break;
    }
    case 5:
        if (gSys.keys[0].pressed & 9)
        {
            *(vu16 *)0x02000050 = 0xBF;
            *(vu16 *)0x02000054 = 0;
            obj->timer = 0x10;
            set_slot_value(0x60, -1);
            set_slot_fields(0, 0, 0x10);
            obj->state = 6;
        }
        else
        {
            s8 prev = obj->cursor;

            if (gSys.keys[0].fired & 0x40)
            {
                if (--obj->cursor < 0)
                    obj->cursor = 2;
                set_slot_value(0x5F, -1);
            }
            else if (gSys.keys[0].fired & 0x80)
            {
                if (++obj->cursor > 2)
                    obj->cursor = 0;
                set_slot_value(0x5F, -1);
            }
            if (obj->cursor != prev)
            {
                if (obj->menuAnim != 2)
                    obj_load_record((struct RecObj *)obj->sprites[7], prev * 3 + 2, 0, (void (*)(void *, s32))0, 0);
                obj->menuAnim = 2;
                obj->sprites[1]->attr1 = obj->cursor * 20 + 0x5C;
            }
        }
        break;
    case 6:
    {
        s32 t;

        obj->timer--;
        gUnk_02000054 = 0x10 - obj->timer;
        t = obj->timer;
        if (t != 0)
            break;
        if (obj != NULL)
        {
            obj->vtable = gMapSceneClass;
            dma_cnt_stop((u8 *)0x040000B0);
            set_irq_callback(2, NULL);
            if (obj->digits != NULL)
                task_remove(obj->digits, 3);
            heap_free_b(gUnk_03000DA0);
            run_pending_obj_callbacks();
            gUnk_02000080 = 0x7FFF;
            gSys.bgPalDirty |= 1;
            *(u16 *)0x02000000 = 0;
            gSys.keys[0].interval = 2;
            frame_update();
            task_remove((struct ListNode *)obj, 3);
        }
        switch (obj->cursor)
        {
        case 0:
            sio_reset_and_ack();
            serial_alloc_buffers(0);
            gUnk_02000050[0] = 0;
            open_screen(heap_alloc2(0x164, 0, gMapFadeOpenScreenTag, 0), 8, (u8 *)gMapFadeOpenScreenTag, 0xFFFF);
            break;
        case 1:
            ((struct SaveHeader *)gUnk_0203FFF8)->flags7.lo2 = 1;
            gUnk_02000050[0] = 0;
            sub_081DB79C(0x40);
            break;
        case 2:
            sio_reset_and_ack();
            textbox_open(heap_alloc2(0x54, 0, gTextboxOpenTag, 0), 8, (u8 *)gTextboxOpenTag, 0);
            break;
        }
        return;
    }
    }
    switch (obj->menuAnim)
    {
    case 0:
        if (obj->sprites[7]->unk12 & 8)
        {
            obj_load_record((struct RecObj *)obj->sprites[7], obj->cursor * 3 + 1, 0, (void (*)(void *, s32))0, 0);
            obj->menuAnim = 1;
        }
        break;
    case 2:
        if (obj->sprites[7]->unk12 & 8)
        {
            obj_load_record((struct RecObj *)obj->sprites[7], obj->cursor * 3, 0, (void (*)(void *, s32))0, 0);
            obj->menuAnim = 0;
        }
        break;
    }
}

/* Task holding a number as decimal digits (set_obj_digits), most significant digit first. */
struct DigitsObj
{
    u8 filler0[0x14];
    u8 *parent;
    u8 *vtable;        /* gObjDigitsClass */
    u8 digits[6];      /* a 6-digit number */
    u8 smallDigits[2]; /* a 2-digit number */
};

extern const s16 gUnitMarkerTopY[];
extern const s16 gUnitMarkerBottomY[];
extern u8 gObjDigitsClass[];

void oam_draw_unit_markers(struct DigitsObj *obj)
{
  u8 *parent = obj->parent;
  u8 *sys;
  u32 oam;
  struct ObjLists *lists;
  struct OamNode *node;
  s32 i;
  s32 j;
  s16 top;
  s16 bottom;
  obj_list_pass_0a8c();
  sys = (u8 *)&gSys;
  oam = *((u32 *) (sys + 0x880));
  lists = &gUnk_0203FFB8;
  if (((u8) ((*((u8 **) (parent + 0xDC)))[0x21] - 3)) <= 2)
  {
    node = lists->oamCur;
    top = gUnitMarkerTopY[(*(u8 **) (parent + 0xDC))[0x22] - 10];
    for (i = 0; i < 6; i++)
    {
      node->attr0 = top - 0x22;
      node->attr1 = (i * 7) + 0x2B;
      node->attr2 = (obj->digits[i] + 0x2C) | 0x2400;
      node->attr3 = 0;
      node->key = 0x40000000;
      node = node->next;
    }

    bottom = gUnitMarkerBottomY[(*(u8 **) (parent + 0xDC))[0x22] - 10];
    for (j = 0; j < 2; j++)
    {
      node->attr0 = bottom - 0x15;
      node->attr1 = (j * 7) + 0x40;
      node->attr2 = (obj->smallDigits[j] + 0x2C) | 0x2400;
      node->attr3 = 0;
      node->key = 0x40000000;
      node = node->next;
    }

    lists->oamCur = node;
  }
  gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
  oam = gUnk_03000D4C(gUnk_0203FFB8.root, oam);
  i = 0x880;
  sys = (u8 *)&gSys;
  *((u32 *) (sys + i)) = oam;
}

/* Starts a digits task (struct DigitsObj, priority kind) showing `value` as 6 decimal digits and
   `small` as 2, most significant digit first; higher digits are dropped. The map scene fills one
   from the save. The digits are written by byte offset: field access changes the code. */
u8 *set_obj_digits(u8 *obj, u8 kind, u8 *unusedTag, u32 value, u8 small)
{
    s32 i;
    u8 *tens;

    task_insert((struct ListNode *)obj, kind, unusedTag);
    ((struct DigitsObj *)obj)->vtable = gObjDigitsClass;
    for (i = 0; i < 6; i++)
    {
        obj[0x21 - i] = value % 10; /* digits[5 - i], from the last digit up */
        value /= 10;
    }
    tens = obj + 0x22;              /* smallDigits[0] */
    obj[0x23] = small % 10;         /* smallDigits[1] */
    *tens = (u8)(small / 10) % 10;
    return obj;
}

/* Tears the map scene down: stops DMA0 and the line IRQ callback, removes the scene's child task
 * (unkB8), frees the scene's buffer (gUnk_03000DA0), resets the backdrop colour to white, sets the
 * system flag bit that asks for a palette update, marks the system state, and removes the object
 * from its task list. */
void map_scene_free(struct MapObj *obj, u32 kind)
{
    vu16 *dma0;
    struct Sys *sys;
    u32 bits;
    u16 zero;
    u16 oldFlags;

    obj->posH = (s32)gMapSceneClass;
    dma0 = (vu16 *)REG_ADDR_DMA0SAD;
    dma0[5] = dma0[5] & 0xC5FF;
    dma0[5] = dma0[5] & 0x7FFF;
    (void)dma0[5];
    set_irq_callback(2, NULL);
    if (obj->unkB8 != NULL)
    {
        task_remove(obj->unkB8, 3);
    }
    heap_free_b(gUnk_03000DA0);
    run_pending_obj_callbacks();
    gUnk_02000080 = 0x7FFF;
    sys = &gSys;
    oldFlags = sys->bgPalDirty;
    bits = 1;
    zero = 0;
    bits |= oldFlags;
    sys->bgPalDirty = bits;
    *(u16 *)0x02000000 = zero;
    sys->keys[0].interval = 2;
    frame_update();
    task_remove((struct ListNode *)obj, kind);
}

/* Builds this frame's OAM entries from the object list and stores the end of the list in the
   OAM write pointer (gSys + 0x880), which the next vblank DMA uses. */
void flip_oam_buffer(void)
{
    struct Sys *sys = &gSys;
    u32 *oamWritePtr = (u32 *)&sys->oamCur;
    u32 oam = *oamWritePtr;

    obj_list_pass_0a8c();
    gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
    oam = gUnk_03000D4C(gUnk_0203FFB8.root, oam);
    *oamWritePtr = oam;
}

/* Frees a scene step object: switches its class to gSceneStepClass, runs the pending object
 * callbacks, removes the child task if it has one, then removes the object's own task. */
void scene_step_free(struct SceneObj *scene, u32 kind)
{
    scene->vtable = gSceneStepClass;
    run_pending_obj_callbacks();
    if (scene->child3C != NULL)
    {
        task_remove(scene->child3C, 3);
    }
    task_remove((struct ListNode *)scene, kind);
}

/* Inserts a scene child task at the given priority and sets its class pointer to gSceneChildClass. */
struct SceneObj *scene_child_init(struct SceneObj *obj, u8 prio, u8 *data)
{
    task_insert((struct ListNode *)obj, prio, data);
    obj->vtable = gSceneChildClass;
    return obj;
}

/* Serial IRQ callback (slot 1): loads the idle word 0xFEFE into the multi-play send register for the next exchange. */
void sio_send_callback(void)
{
    REG_SIOMLT_SEND = 0xFEFE;
}

/* Resets the serial port: masks the serial interrupt (IE bit 7) while it clears its pending flag
   (IF bit 7), then starts the port in multi-player mode with the serial IRQ enabled. */
void sio_reset_and_ack(void)
{
    REG_IME = 0;
    REG_IE = REG_IE & 0xFF7F;
    REG_IF = REG_IF | 0x80;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT = 0x2003;
    REG_IME = 1;
}

/* Sets up the GBA multi-play link: the send callback on IRQ slot 1, multi mode at 115200 bps with
   the serial interrupt on, the idle send word, then the serial IRQ enabled and any stale flag cleared. */
void sio_multi_setup(void)
{
    set_irq_callback(1, sio_send_callback);
    REG_IME = 0;
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_SIOMLT_SEND = 0xFEFE;
    REG_IME = 1;
    REG_IME = 0;
    REG_IE = REG_IE | 0x80;
    REG_IF = REG_IF | 0x80;
    REG_IME = 1;
}

/* Copies the reset-surviving counter (gUnk_0203FFF8, 20000 and 3 at start-up) into the EEPROM reset record when
   it is higher, and saves the EEPROM if anything changed. On a successful save the record is reset to 20000 and 3
   in both places. Returns 1 when nothing changed, else the save result. */
u32 check_warm_reset_counter(void)
{
    u8 *save;
    u8 *fresh;
    u32 savedCount;
    u8 savedFlag;
    u32 changed;
    u8 result;

    save = ptr_03000ffc_plus_1ff8();
    savedCount = *(u32 *)save;
    savedFlag = save[4];
    changed = 0;
    if (*(u32 *)gUnk_0203FFF8 > savedCount)
    {
        changed = 1;
        *(u32 *)save = *(u32 *)gUnk_0203FFF8;
    }
    if (gUnk_0203FFF8[4] > savedFlag)
    {
        changed = 1;
        save[4] = gUnk_0203FFF8[4];
    }
    if (changed != 0)
    {
        result = (u8)eeprom_save_slots(save, 0);
        if (result == 0)
        {
            fresh = ptr_03000ffc_plus_1ff8();
            *(u32 *)fresh = 0x4E20;
            fresh[4] = 3;
            *(u32 *)gUnk_0203FFF8 = 0x4E20;
            gUnk_0203FFF8[4] = fresh[4];
        }
        return result;
    }
    return 1;
}
