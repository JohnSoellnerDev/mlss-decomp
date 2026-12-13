#include "global.h"
#include "ram_routines.h"

struct PairSprite
{
    u8 filler0[4];
    u16 half4;
    u16 half6;
    u8 filler8[0x20 - 0x8];
    u8 frame20;
};

struct PairCtl
{
    u8 filler0[0x20];
    u8 frame20;
};

struct StateLo3
{
    u8 lo3 : 3;
    u8 rest : 5;
};

struct Flag351Bits
{
    u8 lo6 : 6;
    u8 b6 : 1;
    u8 rest : 1;
};

struct SubTable338
{
    u8 filler0[0x38];
    s16 off38;
    u8 filler3A[0x3C - 0x3A];
    void (*func3C)(void *, u32);
};

struct SubTable80
{
    s16 off0;
    u8 filler2[2];
    void (*func4)(void *, u32);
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

/* One entry of the OAM shadow at gSys + 0x80 (only the byte holding the priority is named). */
struct OamShadow
{
    u8 filler0[5];
    u8 tileHi : 2;
    u8 priority : 2;
    u8 palette : 4;
    u8 filler6[2];
} __attribute__((packed));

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

struct SysGfx
{
    u8 filler0[2];
    u16 half2;
    u8 filler4[0x80 - 0x4];
    struct OamShadow oam[128];
    u8 filler480[0x884 - 0x480];
    u32 word884;
    u8 flags888;
    u8 filler889[0x8C1 - 0x889];
    u8 speed8C1;
};

/* A vertex of the spinning point model drawn by update_obj_gfx_state (gUnk_03000D8C). */
struct PointVertex
{
    s16 x;
    s16 y;
    s16 z;
};

struct CullFlag
{
    u8 enabled;
} __attribute__((packed));

void update_pair_facing(void *obj, u32 a, u32 b);
void obj_set_id(void *sub, u32 id);
void obj_init_from_table(void *table, u32 a, void *sub, u32 b);
void set_slot_value(u32 id, s32 value);
/* Starts a jump: height in pixels (-1: the object's default), gravity (8.8 px per frame per frame,
 * -1: default) and speed in the air (-1: default). */
void motion_obj_set_move_target(void *obj, s32 height, s32 gravity, s32 airSpeed);
void obj_setup_aux_1045(void *sub);
void obj_release_oam(void *block);
extern const u16 gUnitStatusIdTable[]; /* 5 ids; a unit's position in it goes in status359 bits 5-7 */

/* PairSub.ringFlags358: the unit has a second part (part388) that takes the same state. */
#define UNIT_HAS_LINKED_PART 0x08
/* PairSub.status359: bits 0-4 are kept, bits 5-7 hold the gUnitStatusIdTable index. */
#define UNIT_STATUS_LOW_MASK 0x1F
#define UNIT_STATUS_INDEX_SHIFT 5

/*
 * Puts the unit into state 0x6B: stores where its id (half218) sits in gUnitStatusIdTable in
 * status359 bits 5-7 (unchanged if it isn't there), updates the pair's facing, clears the low
 * state bits, sets state 0x6B with flags351 bit 6 on the unit and its linked part, clears
 * field355 and plays sound 0x4A.
 */
void set_unit_table_flags(struct PairObj *obj, struct PairSub *unit)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (gUnitStatusIdTable[i] == unit->half218)
        {
            unit->status359 = (i << UNIT_STATUS_INDEX_SHIFT) | (unit->status359 & UNIT_STATUS_LOW_MASK);
            break;
        }
    }
    update_pair_facing(obj, 1, 1);

    ((struct StateLo3 *)&unit->stateWord214)->lo3 = 0;
    unit->state = 0x6B;
    ((struct Flag351Bits *)&unit->flags351)->b6 = 1;
    unit->field23B = 0;
    if (unit->ringFlags358 & UNIT_HAS_LINKED_PART)
    {
        unit->part388->state = 0x6B;
        ((struct Flag351Bits *)&unit->part388->flags351)->b6 = 1;
        unit->part388->field23B = 0;
    }
    unit->field355 = 0;
    set_slot_value(0x4A, -1); /* plays sound 0x4A */
}

/*
 * Makes the unit jump: updates the pair's facing, puts the unit (and its linked part) into state
 * 0x48 with flags351 bit 6, sets its id to 0x1002, starts a 24-pixel jump (gravity 0x75) at the
 * pair's speed, calls the unit's method at table338 + 0x38 with 1, copies the pair's frame
 * (fieldFB / 8) to the unit's control block and plays sound 0x46.
 */
void setup_unit_move(struct PairObj *obj, struct PairSub *unit)
{
    struct SubTable338 *table;
    void *self;
    void (*method)(void *, u32);

    update_pair_facing(obj, 1, 1);
    unit->state = 0x48;
    ((struct Flag351Bits *)&unit->flags351)->b6 = 1;
    unit->field23B = 0;
    if (unit->ringFlags358 & UNIT_HAS_LINKED_PART)
    {
        unit->part388->state = 0x48;
        ((struct Flag351Bits *)&unit->part388->flags351)->b6 = 1;
        unit->part388->field23B = 0;
    }
    obj_set_id(unit, 0x1002);
    motion_obj_set_move_target(unit, 0x18, 0x75, obj->speed100);
    table = unit->table338;
    self = (u8 *)unit + table->off38;
    method = table->func3C;
    method(self, 1);
    unit->field23B = 0;
    obj_setup_aux_1045(unit);
    unit->ctl36C->frame20 = obj->fieldFB >> 3;
    set_slot_value(0x46, -1); /* plays sound 0x46 */
}

/* Starts the pair's move 0x58: both subs take state 0x58 and flag bit 6 and clear field23B, the
 * lead sub is sent to the move target (0x18, 0x75) at the pair's speed and its motion method runs,
 * then the animation frame is set from fieldFB and sound 0x46 plays. */
void setup_pair_move_58(struct PairObj *obj)
{
    u8 zero;

    update_pair_facing(obj, 1, 1);
    {
        struct PairSub *b = obj->subB;
        struct PairSub *a = obj->subA;

        zero = 0;
        a->state = 0x58;
        b->state = 0x58;
    }
    {
        struct PairSub *b = obj->subB;
        struct PairSub *a = obj->subA;

        ((struct Flag351Bits *)&a->flags351)->b6 = 1;
        ((struct Flag351Bits *)&b->flags351)->b6 = 1;
    }
    {
        struct PairSub *b = obj->subB;
        struct PairSub *a = obj->subA;

        a->field23B = zero;
        b->field23B = zero;
    }
    obj_set_id(obj->subA, 0x1002);
    motion_obj_set_move_target(obj->subA, 0x18, 0x75, obj->speed100);
    {
        struct SubTable338 *table = obj->subA->table338;
        u8 *self = (u8 *)obj->subA + table->off38;
        void (*method)(void *, u32) = table->func3C;
        method(self, 1);
    }
    obj->word208 &= 0xFFFE7FFF;
    obj_setup_aux_1045(obj->subA);
    obj->subA->ctl36C->frame20 = obj->fieldFB >> 3;
    set_slot_value(0x46, -1);
}

/*
 * Puts the unit into state 0x3A: updates the pair's facing, sets flags351 bit 6, clears field23B,
 * sets the low state bits to 4 and the unit's id to 0x1030, copies the pair's frame (fieldFB / 8)
 * to the unit's sprite and field239, sets up the pair's first OAM block (4) for unit A, sets
 * field355 to 0x46 and plays sound 0x56.
 */
void init_sub_unit_table(struct PairObj *obj, struct PairSub *unit)
{
    struct PairSprite *sprite;
    u8 frame;

    update_pair_facing(obj, 1, 1);
    unit->state = 0x3A;
    ((struct Flag351Bits *)&unit->flags351)->b6 = 1;
    unit->field23B = 0;
    ((struct StateLo3 *)&unit->stateWord214)->lo3 = 4;
    obj_set_id(unit, 0x1030);
    sprite = unit->sprite;
    frame = obj->fieldFB >> 3;
    sprite->frame20 = frame;
    unit->field239 = frame;
    obj_init_from_table(obj->oamBlocks[0], 4, obj->subA, 0);
    unit->field355 = 0x46;
    set_slot_value(0x56, -1); /* plays sound 0x56 */
}

/*
 * Puts the unit (and its linked part) into state 0xF and releases the pair's 8 OAM blocks, then
 * sets the unit's id to 0x1001 (group54 == 0) or 0x1002, resets its sprite scale to 1.0 (0x100),
 * clears field23B, calls the unit's method at table338 + 0x80 with 1 and plays sound 0x49.
 */
void release_unit(struct PairObj *obj, struct PairSub *unit)
{
    u8 *group;
    s32 id;
    struct PairSprite *sprite;
    void **blocks;

    unit->state = 0xF;
    if (unit->ringFlags358 & UNIT_HAS_LINKED_PART)
        unit->part388->state = 0xF;
    blocks = obj->oamBlocks;
    group = &unit->group54;
    obj_release_oam(blocks[0]);
    obj_release_oam(obj->oamBlocks[1]);
    obj_release_oam(obj->oamBlocks[2]);
    obj_release_oam(obj->oamBlocks[3]);
    obj_release_oam(obj->oamBlocks[4]);
    obj_release_oam(obj->oamBlocks[5]);
    obj_release_oam(obj->oamBlocks[6]);
    obj_release_oam(obj->oamBlocks[7]);
    {
        register s32 noValue asm("r5") = -1;

        do
        {
            if (*group == 0)
                id = 0x1001;
            else
                id = 0x1002;
            obj_set_id(unit, id);
        } while (0);
        sprite = unit->sprite;
        sprite->half6 = 0x100; /* scale 1.0 */
        sprite->half4 = 0x100;
        unit->field23B = 0;
        {
            struct SubTable80 *method = (struct SubTable80 *)((u8 *)unit->table338 + 0x80);
            u8 *self = (u8 *)unit + method->off0;
            method->func4(self, 1);
        }
        set_slot_value(0x49, noValue); /* plays sound 0x49 */
    }
}

extern struct SysRam gSys;
extern u8 *gBgRequestPtr;
extern const u8 gEntryUpdateTaskClass[];
extern struct AnimGfx *gUnk_03000D88; /* the point model's bitmap */
extern s16 (*gUnk_03000D8C)[3];   /* its 20 vertices, x y z */
extern u8 *gUnk_03000D90;         /* its 26 faces, sorted by depth */
extern s16 *gUnk_03000D94;        /* the depth of each face */
extern u8 gUnk_03000D98;          /* rotation angles about x, y and z */
extern u8 gUnk_03000D99;
extern u8 gUnk_03000D9A;
extern s16 gUnk_03000D9C;         /* scale */
extern u8 gUnk_03000D9E;
extern const u8 gPointModelAnimTag[];
extern const u8 gPointModelVertsTag[];
extern const u8 gPointModelOrderTag[];
extern const u8 gPointModelDepthTag[];
extern u16 gUnk_02000008;
extern const u16 gGradientPaletteTable[];
extern u16 gUnk_02000260[];
extern const u16 gSlotValueTable[]; /* rows of 6 */
extern u8 gUnk_02000080[];
extern const s16 gPointModelVertices[][3];
extern const u8 gFaceTable[][5]; /* kind (0: triangle, else quad), then the vertex indices */
void set_flag_2_2(void *p);
void set_flags_2_3(void *p);
void menu_obj_free(void *p, u32 flags);
void free_effect_state(void **p);
void free_block_if_bit0(void *p, u32 flags);
void obj_release_parts(void *p, u32 flags);
void task_remove(void *p, u32 flags);
void load_dirty_blocks(void *obj, u32 hi, u16 lo);
void set_0d80_slot(void (*fn)(void), u32 slot);
void run_pending_obj_callbacks(void);
void *heap_alloc(u32 size, u32 mode, const u8 *tag, u32 flags);
void *heap_alloc2(u32 size, u32 pool, const u8 *tag, u32 clear);
void *anim_load_gfx(void *obj, u16 vramOfs, u16 b, u8 c);
void build_gradient_table(void *obj);
void cpu_set(const void *src, void *dst, u32 ctl);
void fill_block_word(void *obj, u32 value);
void draw_triangle_checked(void *obj, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color, struct CullFlag cull);
void draw_quad_face(void *obj, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3, u8 color, struct CullFlag cull);
void obj_call_hook_14(void *obj);
void anim_dma_upload(void *obj);
void heap_free_b(void *p);
void obj_dma_cancel_and_free(void *obj, u32 flags);

/* Runs one step of the point-model transition (obj->gfxState): frees the old effects, allocates
 * the model buffers, sets up the gradient background, then spins, depth-sorts and draws the 26
 * faces every frame until the scale passes 0xEF, and finally frees the buffers again.
 * Not matching yet: the triangle's cull byte is stored as `add r4,sp,#16; movs r6,#1` instead of
 * `add r5,sp,#16; movs r4,#1`. Its flag is a constant that reload puts back in, not a local set
 * after the address like the quad's; this also moves the first reload of the quad block from r6
 * to r1. A second flag set at the loop top gets merged with the quad's by CSE. */
NONMATCH("asm/code_0803DC9C/update_obj_gfx_state.s", void update_obj_gfx_state(struct PairObj *obj))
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

    cull.enabled = TRUE;
    switch (obj->gfxState)
    {
    case 0:
        gSys.flags888.b4 = 1;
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
            task_remove(obj->task310, 3);
        }
        obj->task310 = NULL;
        load_dirty_blocks(obj, 0xFFFF, 0xFFFF);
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
            if (gSys.oam[n].priority == 0)
                gSys.oam[n].priority = 1;
        }
        if (obj->flagsF8 & 1)
        {
            run_pending_obj_callbacks();
            ((struct ByteBits *)&obj->flagsF8)->b0 = 0;
        }
        gUnk_03000D88 = anim_load_gfx(heap_alloc2(0x1C, 0, gPointModelAnimTag, 1), 0xB000, 0xA800, 0xF);
        gUnk_03000D8C = heap_alloc(0x78, 0, gPointModelVertsTag, 1);
        gUnk_03000D90 = heap_alloc(0x1A, 0, gPointModelOrderTag, 1);
        gUnk_03000D94 = heap_alloc(0x34, 0, gPointModelDepthTag, 1);
        gUnk_03000D98 = 0;
        gUnk_03000D99 = 0;
        gUnk_03000D9A = 0;
        gUnk_03000D9C = 0;
        obj->gfxState++;
        break;
    case 2:
        build_gradient_table(gUnk_03000D88);
        ((struct Ofs9 *)(gBgRequestPtr + 0x12))->ofs = 0;
        ((struct Ofs9 *)(gBgRequestPtr + 0x10))->ofs = 0;
        gUnk_02000008 = 0x1508;
        cpu_set(gGradientPaletteTable, gUnk_02000260, 0x04000008);
        gSys.half2 |= 0x8000;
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
        if (gUnk_03000D9C > 0xEF)
        {
            gSys.word884 = 0;
            ((void (*)(u32, void *, u32))gMemRoutines)(0x03DE03DE, gUnk_02000080, 0x400);
            ((void (*)(u32, void *, u32))gMemRoutines)(0x03DE03DE, (void *)0x05000000, 0x400);
            obj->gfxState++;
            gUnk_03000D9C = 0;
            gUnk_03000D98 = 0;
            gUnk_03000D99 = 0;
            gUnk_03000D9A = 0;
        }
        else
        {
            fill_block_word(gUnk_03000D88, 0);
            cpu_set(gPointModelVertices, gUnk_03000D8C, 0x3C);
            v = gUnk_03000D8C[0];
            for (vtx = 0; vtx < 20; vtx++)
            {
                v[1] = (gCosineTable[gUnk_03000D98] * (a = v[1]) + gSineTable[gUnk_03000D98] * (b = v[2])) / 0x4000;
                v[2] = (gSineTable[gUnk_03000D98] * -a + gCosineTable[gUnk_03000D98] * b) / 0x4000;
                v[0] = (gCosineTable[gUnk_03000D99] * (a = v[0]) - gSineTable[gUnk_03000D99] * (b = v[2])) / 0x4000;
                v[2] = (gSineTable[gUnk_03000D99] * a + gCosineTable[gUnk_03000D99] * b) / 0x4000;
                v[0] = (gCosineTable[gUnk_03000D9A] * (a = v[0]) - gSineTable[gUnk_03000D9A] * (b = v[1])) / 0x4000;
                v[1] = (gSineTable[gUnk_03000D9A] * a + gCosineTable[gUnk_03000D9A] * b) / 0x4000;
                v[2] -= 0x800;
                v[0] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-(v[0] << 11), v[2]) * gUnk_03000D9C / 16;
                v[1] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-(v[1] << 11), v[2]) * gUnk_03000D9C / 16;
                v[0] += 0x78;
                v[1] += 0x50;
                v += 3;
            }
            order = gUnk_03000D90;
            depth = gUnk_03000D94;
            face = gFaceTable[0];
            for (fc = 0; fc < 26; fc++)
            {
                *order++ = fc;
                if (face[0] == 0)
                {
                    *depth++ = (gUnk_03000D8C[face[1]][2] + gUnk_03000D8C[face[2]][2] + gUnk_03000D8C[face[3]][2]) / 3;
                }
                else
                {
                    s16 *d = depth;
                    s32 sum = gUnk_03000D8C[face[1]][2] + gUnk_03000D8C[face[2]][2] + gUnk_03000D8C[face[3]][2]
                            + gUnk_03000D8C[face[4]][2];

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
                order = gUnk_03000D90;
                for (pos = 0; pos < 25; pos++)
                {
                    if (gUnk_03000D94[order[0]] > gUnk_03000D94[order[1]])
                    {
                        u8 tmp = order[0];

                        order[0] = order[1];
                        order[1] = tmp;
                        swapped = TRUE;
                    }
                    order++;
                }
            } while (swapped);
            order = gUnk_03000D90;
            cnt = 0;
        draw:
            idx = *order++;
            face = gFaceTable[idx];
            cull2.enabled = TRUE;
            if (face[0] == 0)
                draw_triangle_checked(gUnk_03000D88,
                                      gUnk_03000D8C[face[1]][0], gUnk_03000D8C[face[1]][1],
                                      gUnk_03000D8C[face[2]][0], gUnk_03000D8C[face[2]][1],
                                      gUnk_03000D8C[face[3]][0], gUnk_03000D8C[face[3]][1], 0xF, cull);
            else
                draw_quad_face(gUnk_03000D88,
                               gUnk_03000D8C[face[1]][0], gUnk_03000D8C[face[1]][1],
                               gUnk_03000D8C[face[2]][0], gUnk_03000D8C[face[2]][1],
                               gUnk_03000D8C[face[3]][0], gUnk_03000D8C[face[3]][1],
                               gUnk_03000D8C[face[4]][0], gUnk_03000D8C[face[4]][1], 8, cull2);
            if (++cnt < 26)
                goto draw;
            obj_call_hook_14(gUnk_03000D88);
            anim_dma_upload(gUnk_03000D88);
            gUnk_03000D9E = gSys.speed8C1;
            gUnk_03000D9C += gUnk_03000D9E * 4;
            gUnk_03000D99 += gUnk_03000D9E * 4;
            gUnk_03000D9A += gUnk_03000D9E * 4;
        }
        break;
    case 4:
        heap_free_b(gUnk_03000D94);
        heap_free_b(gUnk_03000D90);
        heap_free_b(gUnk_03000D8C);
        if (gUnk_03000D88 != NULL)
            obj_dma_cancel_and_free(gUnk_03000D88, 3);
        ((struct ByteBits *)&obj->flags291)->b0 = 0;
        gSys.flags888.b4 = 0;
        obj->half2B6 = 0x3DE;
        if (!(obj->flags291 & 4))
            set_flags_2_3(*obj->effect31C);
        break;
    }
}
END_NONMATCH

/* Returns bit 0 of the pair object's flags291 byte. */
u32 obj_flag_291_bit0(struct PairObj *obj)
{
    return obj->flags291 & 1;
}

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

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

/* Sprite byte 0x12, bits 1-2: its drawing mode. */
struct SpriteMode12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

u8 object_mode_check(void *obj);
void start_effect_slot(void *owner, u32 script, u8 arg, u16 scriptId);
u8 *find_table_entry(void *obj, u32 key);
u8 *find_entry_containing(void *obj, u32 key);
u8 obj_test_mode(void *obj, u32 mode);
void pair_kind8_step(void *obj, u32 phase, u32 snapStuck);
void apply_anim_state(void *actor, void *obj, void *src);
void obj_clear_mask_if_timer(void *obj);
u8 obj_apply_anim_code(void *obj, u32 arg);
void draw_desc_with_offset(void *a0, void *p1, u32 p2, ByteArg p3, s32 p5, ByteArg p6);
void obj_build_message(void *obj, u32 unused, u32 kind, u32 id, u32 flag);
void obj_reset_sprites_and_state(void *obj, u32 mode, void *lead, void *other, ByteArg flag);
u32 test_flag_stage(void *obj);
void obj_load_record(void *rec, u32 a, s32 b, u32 c, u32 d);
void obj_set_active(void *ent, u32 on);
void set_flag(u8 *flags, u32 a, u32 id, u32 value);
void save_prev_position(void *obj);
extern u8 *gParty;
extern u8 *gUnk_03000FC0;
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
            gSys.word884 &= ~((*(u16 *)(obj + 0xF6) << 16) | *(u16 *)(obj + 0xF4));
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
            e = find_table_entry(sub, *(u32 *)(obj + 0xD8));
            if (obj[0x20A] & 8)
                *(u32 *)(sub + 0x18) = saved;
            if (e == NULL)
            {
                e = find_entry_containing(*(void **)(obj + 0xA8), *(u32 *)(obj + 0xD8));
                if (e == NULL)
                    goto notfound;
            }
            type = e[6] & 3;
            hi = e[4] >> 7;
            if (type > 1 && !obj_test_mode(obj, i))
                goto clear;
            if (hi != 1 && *(s8 *)(sub + 0x344) == *(s8 *)(sub + 0x345)
                && (*(u8 **)(obj + 0xE8) == e || *(u8 **)(obj + 0xEC) == e))
                goto clear;
            if (!(obj[0x2B8] & 0x10) && !(obj[0x209] & 0x20) && (hi == 1 || !(obj[0x20A] & 0x18)))
            {
                hi = e[5] >> 7;
                if (*p368 > 2 && *p368 != 0xB && hi == 1)
                {
                    pair_kind8_step(obj, 0, 0);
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
                            && obj_test_mode(obj, i))))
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
                            && obj_test_mode(obj, i))))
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
                        obj_build_message(obj, 0, ((u32)*(u16 *)(ent + 0x33C) << 22) >> 28,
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
                obj_set_active(ent, 0);
                set_flag(gUnk_03000FC0 + 0x38C, 0, ((*(u32 *)(ent + 0x22C) << 10) >> 20) + 0x1160, 1);
                break;
            case 4:
                if (*(s8 *)(unit + 0x342) != 0)
                    break;
                ((struct SubLo3 *)(ent + 0x214))->lo3 = 1;
                obj_load_record(*(void **)(ent + 0x294), 1, 0, 0, 0);
                ((struct SpriteMode12 *)(*(u8 **)(ent + 0x294) + 0x12))->mode = 1;
                obj_set_active(ent, 0);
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
        save_prev_position(blocks[i]);
}
