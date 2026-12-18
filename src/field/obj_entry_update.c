/* Point-model gfx step of a pair object, field object entry update, and the OAM writers for
 * field object parts. */

#include "global.h"
#include "struct/pair_sprite.h"
#include "struct/sprite_mode12.h"
#include "struct/oam_shadow.h"
#include "struct/sys.h"
#include "struct/task_obj.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "field/hit_block.h"
#include "field/map_loader.h"
#include "field/obj_boxes.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "field/obj_flags.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "gfx/triangle_raster.h"
#include "menu/menu_objects.h"
#include "scene/scene_obj.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "effect/effect_state.h"
#include "field/pair_sub_actions.h"
#include "scene/entity_update.h"
#include "scene/scene_sprites.h"
#include "field/obj_entry_update.h"
#include "scene/sprite_nodes.h"
#include "agb/libagbsyscall.h"
#include "globals.h"


struct SubTable338
{
    u8 filler0[0x38];
    s16 off38;
    u8 filler3A[0x3C - 0x3A];
    void (*func3C)(void *, u32);
};

struct PairSub
{
    u8 filler0[4];
    u16 state;
    u8 filler6[0x54 - 0x6];
    u8 group54;
    u8 filler55[0x214 - 0x55];
    u8 stateWord214;
    u8 filler215[0x218 - 0x215];
    u16 half218;
    u8 filler21A[0x239 - 0x21A];
    u8 field239;
    u8 filler23A;
    u8 field23B;
    u8 filler23C[0x294 - 0x23C];
    struct PairSprite *sprite;
    u8 filler298[0x338 - 0x298];
    struct SubTable338 *table338;
    u8 filler33C[0x351 - 0x33C];
    u8 flags351;
    u8 filler352[0x355 - 0x352];
    u8 field355;
    u8 filler356[0x358 - 0x356];
    u8 ringFlags358;
    u8 status359;
    u8 filler35A[0x36C - 0x35A];
    struct PairCtl *ctl36C;
    u8 filler370[0x388 - 0x370];
    struct PairSub *part388;
};

struct GfxTask
{
    u8 filler0[0x18];
    const u8 *klass;
};

struct PairObj
{
    u8 filler0[0x28];
    void *entries[32];
    void *oamBlocks[8];
    u8 filler0C8[0xF8 - 0xC8];
    u8 flagsF8; /* bit 0: object callbacks pending */
    u8 filler0F9;
    u8 maskFA;
    u8 fieldFB;
    u8 filler0FC[0x100 - 0xFC];
    s16 speed100;
    u8 filler102[0x1FC - 0x102];
    void *block1FC;
    struct PairSub *subA;
    struct PairSub *subB;
    u32 word208;
    u8 filler20C[0x290 - 0x20C];
    s8 gfxState; /* step of update_obj_gfx_state */
    u8 flags291;
    u8 filler292[0x2A9 - 0x292];
    u8 field2A9;
    u8 filler2AA[0x2B6 - 0x2AA];
    u16 half2B6;
    u8 filler2B8[0x304 - 0x2B8];
    void *parts304;
    u8 filler308[0x30C - 0x308];
    void *task30C;
    struct GfxTask *task310;
    void *menu314;
    u8 filler318[0x31C - 0x318];
    void **effect31C;
};

/* Low byte of PairObj.word208. */
struct Word208Bits
{
    u8 lo2 : 2;
    u8 b2 : 1;
    u8 rest : 5;
} __attribute__((packed));

/* PairSub+0x33C / +0x33D: bits 0-6 a signed index into PairObj.entries (-1: none). */
struct EntryIndex7
{
    s8 idx : 7;
    u8 rest : 1;
} __attribute__((packed));

/* A byte of flags, bit by bit. */
struct ByteBits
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

/* PairObj.field2A9: bits 2-4 pick the sound in a gSlotValueTable row. */
struct Field2A9Bits
{
    u8 lo2 : 2;
    u8 slot : 3;
    u8 b5 : 1;
    u8 rest : 2;
} __attribute__((packed));

/* A 9-bit scroll offset in a halfword. */
struct Ofs9
{
    u16 ofs : 9;
    u16 rest : 7;
} __attribute__((packed, aligned(2)));

/* The parts of gSys used by update_obj_gfx_state. */
struct SysRam
{
    u8 filler0[2];
    u16 half2;
    u8 filler4[0x80 - 0x4];
    volatile struct OamShadow oam[128]; /* the OAM shadow (first bank) */
    u8 filler480[0x884 - 0x480];
    u32 word884;
    struct ByteBits flags888;
    u8 filler889[0x8C1 - 0x889];
    u8 speed8C1;
};

extern u8 *gBgRequestPtr;
extern struct AnimGfx *gPointModelGfx; /* the point model's bitmap */
extern s16 (*gPointModelVerts)[3];   /* its 20 vertices, x y z */
extern u8 *gPointModelFaceOrder;         /* its 26 faces, sorted by depth */
extern s16 *gPointModelFaceDepth;        /* the depth of each face */
extern u8 gPointModelAngleX;          /* rotation angles about x, y and z */
extern u8 gPointModelAngleY;
extern u8 gPointModelAngleZ;
extern s16 gPointModelScale;         /* scale */
extern u8 gPointModelVblankSnap;
extern const u8 gPointModelAnimTag[];
extern const u8 gPointModelVertsTag[];
extern const u8 gPointModelOrderTag[];
extern const u8 gPointModelDepthTag[];
extern const u16 gGradientPaletteTable[];
extern u16 gBgPalette15Shadow[];
extern const u16 gSlotValueTable[]; /* rows of 6 */
extern u8 gBgPaletteShadow[];
extern const s16 gPointModelVertices[][3];
extern const u8 gFaceTable[][5]; /* kind (0: triangle, else quad), then the vertex indices */
void *anim_load_gfx(void *obj, u16 vramOfs, u16 b, u8 c);
void draw_triangle_checked(void *obj, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color, struct CullFlag cull);
void draw_quad_face(void *obj, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3, u8 color, struct CullFlag cull);

/* Runs one step of the point-model transition (obj->gfxState): frees the old effects, allocates
 * the model buffers, sets up the gradient background, then spins, depth-sorts and draws the 26
 * faces every frame until the scale passes 0xEF, and finally frees the buffers again. */
void update_obj_gfx_state(struct PairObj *obj)
{
    s32 n;
    u32 vtx;
    u32 fc;
    u32 pos;
    u32 cnt;
    s16 *v;
    s32 a;
    s32 b;
    u8 *order;
    s16 *depth;
    const u8 *face;
    u8 idx;
    u8 swapped;
    struct CullFlag cull;
    struct CullFlag cull2;

    switch (obj->gfxState)
    {
    case 0:
        gSys.oamHold = 1;
        ((struct ByteBits *)&gBgRequestPtr[1])->b0 = 0;
        set_flag_2_2(*obj->effect31C);
        if (obj->menu314 != NULL)
            menu_obj_free(obj->menu314, 3);
        obj->menu314 = NULL;
        free_effect_state(obj->effect31C);
        if (obj->block1FC != NULL)
            free_block_if_bit0(obj->block1FC, 3);
        obj->block1FC = NULL;
        if (obj->parts304 != NULL)
            obj_release_parts(obj->parts304, 3);
        obj->parts304 = NULL;
        if (obj->task310 != NULL)
        {
            obj->task310->klass = gEntryUpdateTaskClass;
            task_remove((struct ListNode *)obj->task310, 3);
        }
        obj->task310 = NULL;
        load_dirty_blocks((struct SceneObj *)obj, 0xFFFF, 0xFFFF);
        set_0d80_slot(NULL, 0);
        {
            vu16 *dma = (vu16 *)REG_ADDR_DMA0SAD;
            dma[5] = dma[5] & 0xC5FF;
            dma[5] = dma[5] & 0x7FFF;
            (void)dma[5];
        }
        obj->gfxState++;
        break;
    case 1:
        if (obj->task30C != NULL)
            task_remove(obj->task30C, 3);
        obj->task30C = NULL;
        for (n = 0; n < 128; n++)
        {
            if (((struct SysRam *)&gSys)->oam[n].priority == 0)
                ((struct SysRam *)&gSys)->oam[n].priority = 1;
        }
        if (obj->flagsF8 & 1)
        {
            run_pending_obj_callbacks();
            ((struct ByteBits *)&obj->flagsF8)->b0 = 0;
        }
        gPointModelGfx = anim_load_gfx(heap_alloc2(0x1C, 0, gPointModelAnimTag, 1), 0xB000, 0xA800, 0xF);
        gPointModelVerts = heap_alloc(0x78, 0, gPointModelVertsTag, 1);
        gPointModelFaceOrder = heap_alloc(0x1A, 0, gPointModelOrderTag, 1);
        gPointModelFaceDepth = heap_alloc(0x34, 0, gPointModelDepthTag, 1);
        gPointModelAngleX = 0;
        gPointModelAngleY = 0;
        gPointModelAngleZ = 0;
        gPointModelScale = 0;
        obj->gfxState++;
        break;
    case 2:
        build_gradient_table((struct GradObj *)gPointModelGfx);
        ((struct Ofs9 *)(gBgRequestPtr + 0x12))->ofs = 0;
        ((struct Ofs9 *)(gBgRequestPtr + 0x10))->ofs = 0;
        gBg0CntShadow = 0x1508;
        cpu_set(gGradientPaletteTable, gBgPalette15Shadow, 0x04000008);
        gSys.bgPalDirty |= 0x8000;
        gBgRequestPtr[1] |= 1;
        if (*(u8 *)&obj->word208 & 0x50)
            set_slot_value(gSlotValueTable[((struct Field2A9Bits *)&obj->field2A9)->slot], -1);
        else if (obj->flags291 & 4)
            set_slot_value(gSlotValueTable[(((struct Field2A9Bits *)&obj->field2A9)->b5 + 1) * 6
                                           + ((struct Field2A9Bits *)&obj->field2A9)->slot], -1);
        else
            set_slot_value(gSlotValueTable[(((struct Word208Bits *)&obj->word208)->b2 + 1) * 6
                                           + ((struct Field2A9Bits *)&obj->field2A9)->slot], -1);
        obj->gfxState++;
        break;
    case 3:
        if (gPointModelScale > 0xEF)
        {
            gSys.palMask = 0;
            ((void (*)(u32, void *, u32))gMemRoutines)(0x03DE03DE, gBgPaletteShadow, 0x400);
            ((void (*)(u32, void *, u32))gMemRoutines)(0x03DE03DE, (void *)0x05000000, 0x400);
            obj->gfxState++;
            gPointModelScale = 0;
            gPointModelAngleX = 0;
            gPointModelAngleY = 0;
            gPointModelAngleZ = 0;
        }
        else
        {
            fill_block_word((void **)gPointModelGfx, 0);
            cpu_set(gPointModelVertices, gPointModelVerts, 0x3C);
            v = gPointModelVerts[0];
            for (vtx = 0; vtx < 20; vtx++)
            {
                v[1] = (gCosineTable[gPointModelAngleX] * (a = v[1]) + gSineTable[gPointModelAngleX] * (b = v[2])) / 0x4000;
                v[2] = (gSineTable[gPointModelAngleX] * -a + gCosineTable[gPointModelAngleX] * b) / 0x4000;
                v[0] = (gCosineTable[gPointModelAngleY] * (a = v[0]) - gSineTable[gPointModelAngleY] * (b = v[2])) / 0x4000;
                v[2] = (gSineTable[gPointModelAngleY] * a + gCosineTable[gPointModelAngleY] * b) / 0x4000;
                v[0] = (gCosineTable[gPointModelAngleZ] * (a = v[0]) - gSineTable[gPointModelAngleZ] * (b = v[1])) / 0x4000;
                v[1] = (gSineTable[gPointModelAngleZ] * a + gCosineTable[gPointModelAngleZ] * b) / 0x4000;
                v[2] -= 0x800;
                v[0] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-(v[0] << 11), v[2]) * gPointModelScale / 16;
                v[1] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-(v[1] << 11), v[2]) * gPointModelScale / 16;
                v[0] += 0x78;
                v[1] += 0x50;
                v += 3;
            }
            order = gPointModelFaceOrder;
            depth = gPointModelFaceDepth;
            face = gFaceTable[0];
            for (fc = 0; fc < 26; fc++)
            {
                *order++ = fc;
                if (face[0] == 0)
                {
                    *depth++ = (gPointModelVerts[face[1]][2] + gPointModelVerts[face[2]][2] + gPointModelVerts[face[3]][2]) / 3;
                }
                else
                {
                    s16 *d = depth;
                    s32 sum = gPointModelVerts[face[1]][2] + gPointModelVerts[face[2]][2] + gPointModelVerts[face[3]][2]
                            + gPointModelVerts[face[4]][2];

                    depth = d + 1;
                    if (sum < 0)
                        sum += 3;
                    *d = sum >> 2;
                }
                face += 5;
            }
            do
            {
                swapped = FALSE;
                order = gPointModelFaceOrder;
                for (pos = 0; pos < 25; pos++)
                {
                    if (gPointModelFaceDepth[order[0]] > gPointModelFaceDepth[order[1]])
                    {
                        u8 tmp = order[0];

                        order[0] = order[1];
                        order[1] = tmp;
                        swapped = TRUE;
                    }
                    order++;
                }
            } while (swapped);
            order = gPointModelFaceOrder;
            cnt = 0;
        draw:
            idx = *order++;
            face = gFaceTable[idx];
            /* Both faces are drawn with culling on; a triangle face also clears the quad flag. */
            cull2.enabled = TRUE;
            cull.enabled = TRUE;
            if (face[0] == 0)
            {
                cull2.enabled = FALSE;
                draw_triangle_checked(gPointModelGfx,
                                      gPointModelVerts[face[1]][0], gPointModelVerts[face[1]][1],
                                      gPointModelVerts[face[2]][0], gPointModelVerts[face[2]][1],
                                      gPointModelVerts[face[3]][0], gPointModelVerts[face[3]][1], 0xF, cull);
            }
            else
                draw_quad_face(gPointModelGfx,
                               gPointModelVerts[face[1]][0], gPointModelVerts[face[1]][1],
                               gPointModelVerts[face[2]][0], gPointModelVerts[face[2]][1],
                               gPointModelVerts[face[3]][0], gPointModelVerts[face[3]][1],
                               gPointModelVerts[face[4]][0], gPointModelVerts[face[4]][1], 8, cull2);
            if (++cnt < 26)
                goto draw;
            obj_call_hook_14((struct HookObj14 *)gPointModelGfx);
            anim_dma_upload((struct DmaObj *)gPointModelGfx);
            gPointModelVblankSnap = gSys.vblankCount;
            gPointModelScale += gPointModelVblankSnap * 4;
            gPointModelAngleY += gPointModelVblankSnap * 4;
            gPointModelAngleZ += gPointModelVblankSnap * 4;
        }
        break;
    case 4:
        heap_free_b(gPointModelFaceDepth);
        heap_free_b(gPointModelFaceOrder);
        heap_free_b(gPointModelVerts);
        if (gPointModelGfx != NULL)
            obj_dma_cancel_and_free((struct DmaObj *)gPointModelGfx, 3);
        ((struct ByteBits *)&obj->flags291)->b0 = 0;
        gSys.oamHold = 0;
        obj->half2B6 = 0x3DE;
        if (!(obj->flags291 & 4))
            set_flags_2_3(*obj->effect31C);
        break;
    }
}

/* Returns bit 0 of the pair object's flags291 byte. */
u8 obj_flag_291_bit0(struct PairObj *obj)
{
    return obj->flags291 & 1;
}


/* Byte 0x20A of the pair: bits 5-6 say which unit an effect is pending for. */
struct PairFlags20A
{
    u8 lo5 : 5;
    u8 pending : 2;
    u8 b7 : 1;
};

/* Byte 0xFC of the pair: bits 3-6 say what to undo before the next update. */
struct PairModeFC
{
    u8 lo3 : 3;
    u8 mode : 4;
    u8 b7 : 1;
} __attribute__((packed));

/* The unaligned script word at +7 of an effect table entry. */
static inline u32 effect_entry_script(u8 *entry)
{
    return (entry[10] << 24) | (entry[9] << 16) | (entry[8] << 8) | entry[7];
}

/* One of the pair's two effect table entries (+0xE8, +0xEC), by byte offset. */
static inline u8 *pair_effect_entry(u8 *obj, u32 ofs)
{
    u8 *table = obj + 0xE8;

    return *(u8 **)(table + ofs);
}

/* Two halfwords of the pair that obj_update_entry copies each frame. */
struct PairHalves
{
    u8 filler0[0x27A];
    u16 h27A;
    u8 filler27C[0x282 - 0x27C];
    u16 h282;
};

/* PairSub byte 0x214, bits 0-2. */
struct SubLo3
{
    u8 lo3 : 3;
    u8 rest : 5;
};

u8 object_mode_check(void *obj);
void apply_anim_state(void *actor, void *obj, void *src);
void draw_desc_with_offset(void *a0, void *p1, u32 p2, ByteArg p3, s32 p5, ByteArg p6);
void obj_reset_sprites_and_state(void *obj, u32 mode, void *lead, void *other, ByteArg flag);
extern u8 *gParty;
extern u8 *gSaveData;
void obj_update_entry(u8 *task)
{
    u8 *obj;
    u8 **entries;
    u8 *subA;
    u8 *subB;
    u32 stopped;
    u8 *sub;
    u8 *p368;
    u8 *e;
    u32 saved;
    s32 i;
    u32 type;
    u32 hi;
    u32 mode;
    u8 *unit;
    u8 *ent;
    u32 n;
    u8 **blocks;

    obj = *(u8 **)(task + 0x14);
    if (obj[0x291] & 1)
        goto tail;
    if (((struct PairModeFC *)(obj + 0xFC))->mode != 0 && !object_mode_check(obj))
    {
        switch (((struct PairModeFC *)(obj + 0xFC))->mode)
        {
        case 2:
            gSys.palMask &= ~((*(u16 *)(obj + 0xF6) << 16) | *(u16 *)(obj + 0xF4));
        case 1:
            *(u16 *)(obj + 0xF6) = 0;
            *(u16 *)(obj + 0xF4) = 0;
        }
        ((struct PairModeFC *)(obj + 0xFC))->mode = 0;
    }
    ((struct ByteBits *)(obj + 0xF8))->b5 = 0;
    entries = (u8 **)(obj + 0x28);
    subA = *(u8 **)(obj + 0x200);
    subB = *(u8 **)(obj + 0x204);
    stopped = 0;
    if (obj[0x20A] & 2)
    {
        stopped = ((struct PairFlags20A *)(obj + 0x20A))->pending != 0;
        if (**(u8 **)(subA + 0x368) <= 2)
        {
            ((struct ByteBits *)(obj + 0x20A))->b1 = 0;
            ((struct ByteBits *)(*(u8 **)(obj + 0x200) + 0x351))->b6 = 0;
            if (*(u8 **)(obj + 0x204) != NULL)
                ((struct ByteBits *)(*(u8 **)(obj + 0x204) + 0x351))->b6 = 0;
        }
        if (((struct PairFlags20A *)(obj + 0x20A))->pending != 0 && !(obj[0x20A] & 2))
        {
            start_effect_slot(*(void **)(obj + 0x31C),
                              effect_entry_script(pair_effect_entry(obj, ((struct PairFlags20A *)(obj + 0x20A))->pending != 1 ? 4 : 0)),
                              subA[0x54], (s8)subA[0x344]);
            ((struct PairFlags20A *)(obj + 0x20A))->pending = 0;
        }
    }
    if ((obj[0x208] & 2) && !stopped && !(obj[0x209] & 1) && !(subA[0x2B5] & 7) && !(subB[0x2B5] & 7))
    {
        u8 **slots;

        for (i = 0, slots = (u8 **)(obj + 0xE8); i < 2; i++)
        {
            if (i == 0)
                sub = *(u8 **)(obj + 0x200);
            else
                sub = *(u8 **)(obj + 0x204);
            p368 = *(u8 **)(sub + 0x368);
            if (obj[0x20A] & 8)
            {
                saved = *(u32 *)(sub + 0x18);
                *(u32 *)(sub + 0x18) = 0;
            }
            e = find_table_entry((struct UnitObj *)sub, (u8 *)(*(u32 *)(obj + 0xD8)));
            if (obj[0x20A] & 8)
                *(u32 *)(sub + 0x18) = saved;
            if (e == NULL)
            {
                e = find_entry_containing(*(void **)(obj + 0xA8), (u8 *)(*(u32 *)(obj + 0xD8)));
                if (e == NULL)
                    goto notfound;
            }
            type = e[6] & 3;
            hi = e[4] >> 7;
            if (type > 1 && !obj_test_mode((struct Obj *)obj, i))
                goto clear;
            if (hi != 1 && *(s8 *)(sub + 0x344) == *(s8 *)(sub + 0x345)
                && (*(u8 **)(obj + 0xE8) == e || *(u8 **)(obj + 0xEC) == e))
                goto clear;
            if (!(obj[0x2B8] & 0x10) && !(obj[0x209] & 0x20) && (hi == 1 || !(obj[0x20A] & 0x18)))
            {
                hi = e[5] >> 7;
                if (*p368 > 2 && *p368 != 0xB && hi == 1)
                {
                    pair_kind8_step((struct PairObj *)obj, 0, 0);
                    ((struct PairFlags20A *)(obj + 0x20A))->pending = hi << i;
                }
                else
                {
                    start_effect_slot(*(void **)(obj + 0x31C), effect_entry_script(e), sub[0x54], (s8)sub[0x344]);
                }
            }
            slots[i] = e;
            break;
        clear:
            if (slots[i] != e)
                slots[i] = NULL;
            goto next;
        notfound:
            slots[i] = e;
        next:
            if (stopped)
                break;
        }
    }
    if ((u8)(obj[0x12A] - 1) > 1)
        goto tail;
    {
        u8 *kind;

        unit = subA;
        kind = *(u8 **)(unit + 0x368);
        i = 0;
        while (1)
        {
            if (((struct EntryIndex7 *)(unit + 0x33C))->idx == -1)
                goto next2;
            ent = entries[((struct EntryIndex7 *)(unit + 0x33C))->idx];
            switch (((u32)ent[0x20E] << 26) >> 29)
            {
            case 0:
                if (obj[0x208] & 8)
                    break;
            case 1:
                if (*(u32 *)(ent + 0x22C) != 0 && (ent[0x20F] & 1) && (unit[0x352] & 1)
                    && (((ent[0x20C] & 0xE) == 0
                         && (((u32)unit[0x33C] << 25) != ((u32)unit[0x33D] << 25)
                             || (*(s8 *)(unit + 0x342) != -1 && *(s8 *)(unit + 0x342) != (s8)unit[0x343])))
                        || ((ent[0x20C] & 0xE) == 8
                            && (((u32)unit[0x33C] << 25) != ((u32)unit[0x33D] << 25)
                                || *(s8 *)(unit + 0x344) != *(s8 *)(unit + 0x345)))
                        || (ent[0x20C] & 0xE) == 2
                        || ((((ent[0x20C] & 0xE) == 4 && kind[2] == 5) || ((ent[0x20C] & 0xE) == 6 && kind[2] == 6))
                            && obj_test_mode((struct Obj *)obj, i))))
                {
                    apply_anim_state(obj, unit, ent);
                    i = 2;
                }
                break;
            case 2:
                if (*(u32 *)(ent + 0x22C) != 0 && (ent[0x20F] & 1) && (unit[0x352] & 2)
                    && (((ent[0x20C] & 0xE) == 0
                         && (((u32)unit[0x33C] << 25) != ((u32)unit[0x33D] << 25)
                             || (*(s8 *)(unit + 0x342) != -1 && *(s8 *)(unit + 0x342) != (s8)unit[0x343])))
                        || ((ent[0x20C] & 0xE) == 8
                            && (((u32)unit[0x33C] << 25) != ((u32)unit[0x33D] << 25)
                                || *(s8 *)(unit + 0x344) != *(s8 *)(unit + 0x345)))
                        || (ent[0x20C] & 0xE) == 2
                        || ((((ent[0x20C] & 0xE) == 4 && kind[2] == 5) || ((ent[0x20C] & 0xE) == 6 && kind[2] == 6))
                            && obj_test_mode((struct Obj *)obj, i))))
                {
                    apply_anim_state(obj, unit, ent);
                    i = 2;
                }
                break;
            case 7:
                if ((*(u32 *)(ent + 0x33C) & 0x01FE0001) != 0x01FE0001)
                    break;
                if (!(unit[0x352] & 4))
                    break;
                if ((((u32)*(u16 *)(unit + 0x24) << 23) >> 30) & 1)
                    obj_clear_mask_if_timer(ent);
                if (ent[0x33C] & 4)
                {
                    if (*(s16 *)(ent + 0x340) <= 0)
                        break;
                    if (!((((u32)*(u16 *)(unit + 0x24) << 23) >> 30) & 1))
                        break;
                    if (ent[0x20F] & 2)
                    {
                        u8 code = obj_apply_anim_code(ent, unit[0x54]);

                        draw_desc_with_offset(obj, ent, ((u32)*(u16 *)(ent + 0x33C) << 22) >> 28, code, 0, (u8)1);
                        obj_build_message((struct Obj *)obj, 0, ((u32)*(u16 *)(ent + 0x33C) << 22) >> 28,
                                          (*(u32 *)(ent + 0x33C) << 15) >> 25,
                                          *(s16 *)(*(u8 **)(ent + 0x294) + 2) < 0x40);
                    }
                    else
                    {
                        u8 *tbl = *(u8 **)(ent + 0x338);

                        ((void (*)(void *))*(u32 *)(tbl + 0x24))(ent + *(s16 *)(tbl + 0x20));
                        set_slot_value(0x95, -1);
                    }
                }
                else if ((((u32)*(u16 *)(unit + 0x24) << 23) >> 30) & 1)
                {
                    apply_anim_state(obj, unit, ent);
                }
                break;
            case 3:
                if (obj[0x12A] != 2)
                    break;
                if (!(unit[0x352] & 8))
                {
                    if (i != 0)
                        break;
                    if ((obj[0x246] & 0x1C) != 0x10)
                        break;
                    if (!((((u32)unit[0x350] << 26) >> 30) & 2))
                        break;
                }
                if ((u8)(unit[0x342] + 1) > 1)
                    break;
                if ((((u32)unit[0x350] << 26) >> 30) & 2)
                {
                    if (i == 0 && (unit[0x35B] & 0x40))
                        mode = 0;
                    else if ((ent[0x33D] & 0xF0) == 0x10)
                    {
                        u8 *party = gParty;

                        party += unit[0x54] * 0x3C;
                        mode = party[0x35] == 1 ? 5 : 3;
                    }
                    else
                        mode = 1;
                }
                else if ((u16)(*(u16 *)(unit + 4) - 8) <= 1)
                    mode = 2;
                else
                {
                    u32 f = obj[0x208];

                    if (((f & 0x10) && unit[0x54] != ((f << 29) >> 31)) || (ent[0x33E] & 3) == 1)
                        mode = 4;
                    else
                        mode = 0;
                }
                {
                    u8 flag = 0;
                    u32 f = obj[0x208];

                    if (!(f & 0x10))
                        flag = (u32)-(unit[0x54] ^ ((f << 29) >> 31)) >> 31;
                    obj_reset_sprites_and_state(obj, mode, unit, ent, flag);
                }
                *(u16 *)(*(u8 **)(obj + 0x200) + 0x244) = 0;
                *(u16 *)(*(u8 **)(obj + 0x200) + 0x242) = 0;
                if (*(u8 **)(obj + 0x204) != NULL)
                {
                    *(u16 *)(*(u8 **)(obj + 0x204) + 0x244) = 0;
                    *(u16 *)(*(u8 **)(obj + 0x204) + 0x242) = 0;
                }
                unit[0x33C] |= 0x7F;
                return;
            case 5:
                if (*(s8 *)(unit + 0x342) != 0)
                    break;
                if (test_flag_stage(obj) <= (*(u32 *)(ent + 0x22C) & 3))
                    break;
                ((struct SubLo3 *)(ent + 0x214))->lo3 = 1;
                obj_load_record(*(void **)(ent + 0x294), 1, 0, 0, 0);
                ((struct SpriteMode12 *)(*(u8 **)(ent + 0x294) + 0x12))->mode = 2;
                obj_set_active((struct FieldObj *)ent, 0);
                set_flag(gSaveData + 0x38C, 0, ((*(u32 *)(ent + 0x22C) << 10) >> 20) + 0x1160, 1);
                break;
            case 4:
                if (*(s8 *)(unit + 0x342) != 0)
                    break;
                ((struct SubLo3 *)(ent + 0x214))->lo3 = 1;
                obj_load_record(*(void **)(ent + 0x294), 1, 0, 0, 0);
                ((struct SpriteMode12 *)(*(u8 **)(ent + 0x294) + 0x12))->mode = 1;
                obj_set_active((struct FieldObj *)ent, 0);
                break;
            }
        next2:
            i++;
            if (i > 1)
                break;
            if (i == 1)
            {
                unit = *(u8 **)(obj + 0x204);
                kind = *(u8 **)(unit + 0x368);
            }
        }
    }
tail:
    ((struct PairHalves *)obj)->h282 = ((struct PairHalves *)obj)->h27A;
    ((struct PairHalves *)obj)->h282 = ((struct PairHalves *)obj)->h27A;
    entries = (u8 **)(obj + 0x28);
    n = obj[0x10B];
    blocks = entries + 32;
    for (; n != 0; n--, entries++)
    {
        u8 *o = *entries;
        u8 *tbl = *(u8 **)(o + 0x338);

        ((void (*)(void *))*(u32 *)(tbl + 0x2C))(o + *(s16 *)(tbl + 0x28));
    }
    for (i = 0; i < 8; i++)
        save_prev_position((struct Obj *)blocks[i]);
}


extern u8 gObjLists[];
extern u32 gSpriteSortRoutine;
extern u32 gSpriteEmitRoutine;
extern u8 gBgPalette4Color8Shadow[];
extern const u8 gCarrierTrackStepTable[];

struct SysKeysOam
{
    u8 filler0[0x78];
    u16 keyEnable : 10;
    u16 rest78 : 6;
    u8 filler7A[0x880 - 0x7A];
    u32 oamCur;
};

struct ObjFlags209
{
    u8 filler0[0x209];
    u8 bit0 : 1;
    u8 dirty : 4;
    u8 hi3 : 3;
};

struct ObjKind24
{
    u8 filler0[0x24];
    u8 kind : 3;
    u8 rest : 5;
};

struct OamListHead
{
    u8 filler0[0x38];
    u32 list38;
    u32 head3C;
};

void obj_update_oam(u8 *ent)
{
    u8 *obj;
    u32 oam;
    u32 n;
    u8 *target;
    u8 *node;
    u8 *rideA;
    u8 *rideB;
    u32 kind;
    u32 row;
    u8 *carrier;
    s32 i;

    obj = *(u8 **)(ent + 0x14);
    update_effect_slots((u8 **)(*(u32 *)(obj + 0x31C)));
    oam = ((struct SysKeysOam *)&gSys)->oamCur;
    if (*(s16 *)(obj + 0x244) > -0x38)
    {
        u32 idx = ((u32)obj[0x208] << 29) >> 31;
        s32 parts;
        u32 flip;

        if (((obj[0x2D8] & 0x1F) == 0x1F && (gSys.keyMask & 8) != 0)
            || (*(u16 *)(obj + 0x208) & 0x110) != 0)
            parts = 2;
        else
            parts = 1;
        for (i = 0; i < parts; i++)
        {
            flip = 0;
            if (i == 1 && (*(u32 *)(obj + 0x208) & (u32)gBgPalette4Color8Shadow) == 0x02000000)
                flip = 1;
            oam = build_sprite_oam(ent, oam, idx, flip);
            idx ^= 1;
        }
    }
    if (((struct ObjFlags209 *)obj)->dirty != 0)
    {
        ((struct ObjFlags209 *)obj)->dirty++;
        if (((struct ObjFlags209 *)obj)->dirty == 9)
            ((struct ObjFlags209 *)obj)->dirty = 0;
    }
    obj_list_pass_0a8c();
    carrier = 0;
    rideA = *(u8 **)(obj + 0x200);
    rideB = *(u8 **)(obj + 0x204);
    if (*(u16 *)(rideA + 0x218) == 0x1025 || *(u16 *)(rideA + 0x218) == 0x1029)
        carrier = rideA;
    else if (*(u16 *)(rideA + 0x218) == 0x103F)
        carrier = rideA;
    else if (*(u16 *)(rideB + 0x218) == 0x1025 || *(u16 *)(rideB + 0x218) == 0x103F)
        carrier = rideB;
    if (carrier)
    {
        if ((u16)(*(u16 *)(carrier + 4) - 8) <= 1 || (u16)(*(u16 *)(carrier + 4) - 0x59) <= 6
            || (u16)(*(u16 *)(carrier + 4) - 0x3B) <= 1 || (u16)(*(u16 *)(carrier + 4) - 0x80) <= 3
            || (u16)(*(u16 *)(carrier + 4) - 0x88) <= 3)
        {
            kind = ((struct ObjKind24 *)carrier)->kind;
            if (kind > 1)
            {
                if ((u16)kind <= 6)
                {
                    u8 *sub = *(u8 **)(carrier + 0x294);

                    if (sub[0x21] > 4 || sub[0x23] > 4)
                    {
                        if ((u16)(*(u16 *)(carrier + 4) - 8) <= 1)
                        {
                            s32 off = (s32)((u32)carrier[0x33C] << 25) >> 23;
                            u8 *list = obj + 0x28;

                            target = *(u8 **)(list + off);
                        }
                        else
                        {
                            target = rideA;
                        }
                        if (*(u16 *)(carrier + 4) == 8)
                        {
                            if (*(u16 *)(carrier + 0x218) == 0x1029)
                                row = 0x18;
                            else
                                row = 8;
                        }
                        else
                        {
                            if (*(u16 *)(carrier + 0x218) == 0x1029)
                                row = 0x10;
                            else
                                row = 0;
                        }
                        node = *(u8 **)(*(u8 **)(carrier + 0x294) + 0x34);
                        for (n = gCarrierTrackStepTable[row + ((struct ObjKind24 *)carrier)->kind]; n != 0; n--)
                            node = *(u8 **)(node + 0x10);
                        *(u32 *)(node + 8) = *(u32 *)(*(u8 **)(*(u8 **)(target + 0x294) + 0x34) + 8) - 1;
                    }
                }
            }
        }
    }
    {
        register struct OamListHead *head asm("r10") = (struct OamListHead *)gObjLists;
        register u32 list asm("r5") = head->list38;
        u8 **slot = (u8 **)(obj + 0x28);
        s32 j;

        for (j = 0; j < obj[0x10B]; j++, slot++)
        {
            u8 *child = *slot;

            if (child)
            {
                u8 *desc = *(u8 **)(child + 0x338) + 0x50;

                list = ((u32 (*)(u8 *, u32, u8 *))*(u32 *)(desc + 4))(child + *(s16 *)desc, list, obj + 0x28);
            }
        }
        head->list38 = list;
    }
    ((void (*)(u32, u32))gSpriteSortRoutine)(((struct OamListHead *)gObjLists)->head3C, ((struct OamListHead *)gObjLists)->head3C + 0xA14);
    oam = ((u32 (*)(u32, u32))gSpriteEmitRoutine)(((struct OamListHead *)gObjLists)->head3C, oam);
    ((struct SysKeysOam *)&gSys)->oamCur = oam;
}

/* One map cell as tile_ptr_at returns it. The heights are in 1/16 tiles (<< 11, << 1 more when
   `doubled`); a slope (8-15) blocks part of the cell. */
struct MapTile
{
    u8 kindA : 3;   /* 4-6: the floor height follows the position in the cell (tile_query's adjust) */
    u8 unk3 : 4;
    u8 high : 1;    /* the top is open when tile_query's flag is set */
    u8 floor : 4;   /* outA */
    u8 height : 4;  /* outB - outA */
    u8 slope : 4;   /* 8-15: which half / diagonal of the cell is solid; 4-6 as kindA for outC */
    u8 top : 4;     /* outC - outB */
    u8 unk24 : 7;
    u8 doubled : 1;
};

/* What build_sprite_oam reads of a pair member's sprite description. */
struct OamPartDesc
{
    u8 filler0[2];
    u8 frame;           /* row of gOamPartOffsetTable / gOamPartAttrTable */
    u8 filler3[0x16 - 3];
    u8 flags16;         /* bit 7: draw the extra part above the sprite */
};

/* A pair member (FieldObj) as build_sprite_oam sees it. */
struct OamPartSub
{
    u8 filler0[0x350];
    u16 unk350;
    u8 flags352;        /* bit 7: faces the other way */
    u8 filler353[0x368 - 0x353];
    struct OamPartDesc *desc;
};

/* gSys seen from the start of a shadow OAM bank: gSys + bank * 0x400 */
struct SysOamBank
{
    u8 filler0[0x80];
    struct ShadowOamEntry entries[128];
};

/* The pair object as build_sprite_oam sees it. */
struct OamPartOwner
{
    u8 filler0[0x28];
    struct OamPartSub *parts[2];
};

extern const s16 gOamPartBaseOffsetTable[];
extern const s16 gOamPartRingOffsetTable[];
extern const s8 gOamPartOffsetTable[];
extern const u16 gOamPartAttrTable[];
/* Writes the OAM entries for one part of a pair object's sprite at oam and returns the next free
   entry: an optional extra entry above the sprite, the sprite and its second half, and, when the
   part is flipped, the affine matrix in the bank being built. */
u32 build_sprite_oam(u8 *ent, u32 oam, u32 part_index, u32 flip)
{
    u8 *obj = *(u8 **)(ent + 0x14);
    struct OamPartSub *part = ((struct OamPartOwner *)obj)->parts[part_index];
    s32 side = (part->flags352 >> 7) ^ 1;
    u8 anim = obj[0x209];
    u32 x;
    u32 y;
    u32 pos_x;
    u32 pos_y;
    u32 flipBit;
    u32 tile;
    u32 tile_attr;

    if ((anim & 0x1E) == 0)
    {
        x = *(s16 *)(obj + 0x242) + gOamPartBaseOffsetTable[side * 2];
        y = *(s16 *)(obj + 0x244) + gOamPartBaseOffsetTable[side * 2 + 1];
    }
    else
    {
        x = *(s16 *)(obj + 0x242) + gOamPartRingOffsetTable[side * 24 + ((u32)(anim << 27) >> 28) * 3];
        y = *(s16 *)(obj + 0x244) + gOamPartRingOffsetTable[side * 24 + ((u32)(anim << 27) >> 28) * 3 + 1];
    }
    if (part->desc->flags16 & 0x80)
    {
        ((u16 *)oam)[0] = (y + 11) & 0xFF;
        ((u16 *)oam)[1] = ((x + 9) & 0x1FF) | 0x4000;
        ((u16 *)oam)[2] = (((s32)part_index << 5) + 0x7E) | 0xE000;
        oam += 8;
    }
    pos_x = gOamPartOffsetTable[part->desc->frame * 2] + x;
    pos_y = gOamPartOffsetTable[part->desc->frame * 2 + 1] + y;
    flipBit = flip ? 0x100 : 0;
    ((u16 *)oam)[0] = flipBit | gOamPartAttrTable[part->desc->frame * 2] | (pos_y & 0xFF);
    ((u16 *)oam)[1] = gOamPartAttrTable[part->desc->frame * 2 + 1] | (pos_x & 0x1FF);
    tile = ((s32)part_index << 5) + 0x6E;
    if (part->desc->frame == 6 && (gSys.frameCount1C & 8))
        tile_attr = (tile + 0x10) | 0xE000;
    else
        tile_attr = tile | 0xE000;
    ((u16 *)oam)[2] = tile_attr;
    oam += 8;
    ((u16 *)oam)[0] = ((y - (flip * 2 - 0x10)) & 0xFF) | flipBit;
    ((u16 *)oam)[1] = ((x + flip * 2) & 0x1FF) | 0x4000;
    ((u16 *)oam)[2] = ((side << 2) + 0x66) | 0xE000;
    oam += 8;
    ((u16 *)oam)[0] = flipBit | (y & 0xFF);
    ((u16 *)oam)[1] = (x & 0x1FF) | 0x8000;
    ((u16 *)oam)[2] = (((s32)part_index << 4) + 0x46) | 0xE000;
    oam += 8;
    if (flip)
    {
        /* affine matrix 0 of the bank being built (in entries 0-3) */
        ((volatile struct SysOamBank *)(((u8 *)&gSys) + (gSys.oamBank << 10)))->entries[0].affine = 0x180;
        ((volatile struct SysOamBank *)(((u8 *)&gSys) + (gSys.oamBank << 10)))->entries[1].affine = 0;
        ((volatile struct SysOamBank *)(((u8 *)&gSys) + (gSys.oamBank << 10)))->entries[2].affine = 0;
        ((volatile struct SysOamBank *)(((u8 *)&gSys) + (gSys.oamBank << 10)))->entries[3].affine = 0x180;
    }
    return oam;
}

struct MapTile *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, ByteArg adjustArg, ByteArg flagArg)
{
    struct MapTile *tile;
    long adjust = adjustArg.value;
    u32 flag = flagArg.value;

    tile = (struct MapTile *)tile_ptr_at(world, x / 0x1000, y / 0x1000);
    *outA = (tile->floor << 11) << tile->doubled;
    if (tile->top != 0 || (tile->high & flag))
    {
        bool32 blocked = FALSE;
        s32 lx = x & 0xFFF;
        s32 ly = y & 0xFFF;

        switch (tile->slope)
        {
        case 8:
            if (ly > 0x7FF)
                blocked = TRUE;
            break;
        case 9:
            if (ly <= 0x7FF)
                blocked = TRUE;
            break;
        case 10:
            if (lx <= 0x7FF)
                blocked = TRUE;
            break;
        case 11:
            if (lx > 0x7FF)
                blocked = TRUE;
            break;
        case 12:
            if (lx < ly)
                blocked = TRUE;
            break;
        case 13:
            if (lx < 0xF00 - ly)
                blocked = TRUE;
            break;
        case 14:
            if (lx > 0xF00 - ly)
                blocked = TRUE;
            break;
        case 15:
            if (lx > ly)
                blocked = TRUE;
            break;
        }
        if (blocked)
        {
            do {
                *outB = -1;
            } while (0);
            *outC = -1;
        }
        else
        {
            s32 c;
            *outB = *outA + ((tile->height << 11) << tile->doubled);
            if (!(tile->high & flag))
                c = *outB + ((tile->top << 11) << tile->doubled);
            else
                c = 0x7FFFFFFF;
            do {
                *outC = c;
            } while (0);
        }
    }
    else
    {
        *outB = -1;
        *outC = -1;
    }
    if (adjust)
    {
        switch ((u32)tile->kindA)
        {
        case 4:
            *outA += x & 0xF00;
            break;
        case 5:
            *outA += 0x1000 - (x & 0xF00);
            break;
        case 6:
            *outA += 0x1000 - (y & 0xF00);
            break;
        }
        switch ((u32)tile->slope)
        {
        case 4:
            *outC += x & 0xF00;
            break;
        case 5:
            *outC += 0x1000 - (x & 0xF00);
            break;
        case 6:
            *outC += 0x1000 - (y & 0xF00);
            break;
        }
    }
    return tile;
}

/* Turns frame `frame` (group * directions + direction) of sprite entry `index` in `bank` into the
   record to load and whether to draw it flipped. Entry word bits 29-30 give how many directions the
   frames face (0: one, 1: four, 2/3: eight), bit 28 whether every direction has its own frame (else
   mirrored ones share, 3 or 5 frames a group); gFrameAttrTable gives the frame within the group
   (bits 0-6) and the flip (bit 7). A one-direction sprite loads record `frame` unflipped. */
void decode_coord_mode(u32 bank, u32 index, s32 frame, u8 *outRecord, u8 *outFlip)
{
    u32 entryWord;
    u32 dirMode;
    u32 allDirsDrawn;
    s32 groupStart;
    u8 attr;

    entryWord = *(u32 *)(gTableEntryRows[bank] + (index << 2));
    dirMode = (entryWord << 1) >> 30;
    allDirsDrawn = (entryWord << 3) >> 31;
    if (dirMode != 0)
    {
        // Split frame into the group's first record and the direction (four-direction ones doubled).
        if (allDirsDrawn == 0)
        {
            if (dirMode == 1)
            {
                groupStart = (frame / 4) * 3;
                frame -= (frame / 4) * 4;
                frame *= 2;
            }
            else
            {
                groupStart = (frame / 8) * 5;
                frame -= (frame / 8) * 8;
            }
        }
        else
        {
            if (dirMode == 1)
            {
                groupStart = (frame / 4) * 4;
                frame -= groupStart;
                frame *= 2;
            }
            else
            {
                groupStart = (frame / 8) * 8;
                frame -= groupStart;
            }
        }
        attr = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + frame];
        *outRecord = groupStart + (attr & 0x7F);
        *outFlip = attr >> 7;
    }
    else
    {
        *outRecord = frame;
        *outFlip = dirMode;
    }
}

/* Tags obj with the entry-update task class (gEntryUpdateTaskClass) and removes it from the task list of the given kind. */
void entry_update_task_remove(struct TaskObj *obj, u32 kind)
{
    obj->cb18 = gEntryUpdateTaskClass;
    task_remove((struct ListNode *)obj, kind);
}

/* Inserts obj as a task of the given kind, then sets its class to the entry update task class. */
struct TaskObj *entry_update_task_insert(struct TaskObj *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->cb18 = gEntryUpdateTaskClass;
    return obj;
}

/* Puts obj into the task list at kind and gives it the object-update OAM task class, so its callbacks
   run as the OAM update task. */
struct TaskObj *obj_update_oam_task_insert(struct TaskObj *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->cb18 = gObjUpdateOamTaskClass;
    return obj;
}
