#include "global.h"

struct Bits2A8
{
    u8 idx : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Bits2A9
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 field2 : 3;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct SpriteEntry
{
    u8 filler0[0x12];
    u8 flags12; /* bit 5: taken off the sprite list (unlink_d54) */
};

struct EntrySlot
{
    struct SpriteEntry *sprite;
    u16 x;
    u16 y;
};

struct SceneTable
{
    u8 filler0[0x25C];
    struct EntrySlot entries25C[4];
};

/* a member of the party (bro) and its body, as obj_reset_sprites_and_state sees them */
struct PartObj
{
    u8 filler0[0x54];
    u8 unk54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 filler20D[0x214 - 0x20D];
    u8 flags214;
    u8 filler215[0x22C - 0x215];
    u32 unk22C;
    u8 filler230[0x33C - 0x230];
    u8 flags33C;
    u8 flags33D;
    u8 filler33E[0x344 - 0x33E];
    struct PartObj *body;
};

struct Lo3Bits33
{
    u8 lo3 : 3;
    u8 rest : 5;
};

/* PartObj's flag bytes as bits at their own offsets (so they are read and written with ldrb/strb) */
struct PartFlagBits
{
    u8 filler0[0x214];
    u8 mode214 : 3;
    u8 rest214 : 5;
    u8 filler215[0x33C - 0x215];
    u8 bit0_33C : 1;
    u8 bit1_33C : 1;
    u8 mode33C : 3; /* the body's saved mode214 */
    u8 bit5_33C : 1;
    u8 bit6_33C : 1;
    u8 bit7_33C : 1; /* mode33D holds the saved mode214 */
    u8 mode33D : 3;
    u8 rest33D : 5;
};

/* PartObj.unk54 as bits at its own offset (low 5 bits: the scene index) */
struct PartBits54
{
    u8 filler0[0x54];
    u8 idx : 5;
    u8 rest : 3;
};

/* SceneObj's flags2A8 / flags2A9 as bits at their own offsets */
struct SceneFlagBits2A8
{
    u8 filler0[0x2A8];
    u8 idx : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
    u8 bit0_2A9 : 1;
    u8 bit1_2A9 : 1;
    u8 field2_2A9 : 3;
    u8 bit5_2A9 : 1;
    u8 bit6_2A9 : 1;
    u8 bit7_2A9 : 1;
};

struct Bits33C
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 field2 : 3;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct BitsFC16
{
    u16 low3 : 3;
    u16 mode : 4;
    u16 bit7 : 1;
} __attribute__((packed));

struct Sub200
{
    u8 filler0[0x18];
    s32 unk18;
};

struct Entity
{
    u8 filler0[2];
    u8 byte2;
    u8 filler3[0xC - 0x3];
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x20 - 0x1C];
    void *tile20;
    u8 byte24;
    u8 filler25;
    u8 flags26;
    u8 filler27[0x34 - 0x27];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x24C - 0x44];
    s32 unk24C;
    u8 filler250[0x25C - 0x250];
    s32 unk25C;
    u8 filler260[0x290 - 0x260];
    void *layer290;
    u8 filler294[0x338 - 0x294];
    struct EntityClass *cls;
};

/* bits 0-2 of Entity.byte24 */
struct Low3Bits
{
    u8 low3 : 3;
    u8 rest : 5;
};

struct Bits8
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct Bits12D
{
    u8 low4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct SceneObj
{
    u8 state;
    u8 filler1[0x1C - 0x01];
    struct SceneTable *table;
    u8 filler20[0x28 - 0x20];
    void *entities[32];
    void *sub0A8[8];
    u8 filler0C8[0xE4 - 0xC8];
    void *sub0E4;
    u8 filler0E8[0xF0 - 0xE8];
    u32 unkF0;
    u8 filler0F4[0xF8 - 0xF4];
    u8 flagsF8;
    u8 flagsF9;
    u8 filler0FA[0xFC - 0xFA];
    u8 flagsFC;
    u8 flagsFD;
    u16 half0FE;
    u8 filler100[0x102 - 0x100];
    u16 half102;
    u16 half104;
    u16 half106;
    u16 half108;
    u8 byte10A;
    u8 childCount;
    u8 filler10C[0x120 - 0x10C];
    u16 half120;
    u8 filler122[0x124 - 0x122];
    u16 half124;
    u8 filler126[0x128 - 0x126];
    u16 half128;
    u8 flags12A;
    u8 filler12B;
    u8 state12C;
    u8 flags12D;
          u16 half12E;
      u16 half130;
      u8 filler132[0x1FA - 0x132];
    u16 timer1FA;
    void *sub1FC;
    struct Sub200 *sub200;
    void *sub204;
    u8 flags208;
    u8 filler209;
    u16 half20A;
    u8 filler20C[0x244 - 0x20C];
    u16 half244;
    u8 flags246;
          u8 filler247[0x261 - 0x247];
      s8 byte261;
      u8 filler262[0x274 - 0x262];
      u16 half274;
      u16 half276;
      u16 half278;
      u16 half27A;
      u16 half27C;
      u16 half27E;
      u16 half280;
      u8 filler282[0x28A - 0x282];
      u8 byte28A;
      u8 byte28B;
      u8 byte28C;
      u8 byte28D;
      u8 filler28E[0x291 - 0x28E];
    u8 flags291;
    u8 filler292[0x294 - 0x292];
    u16 half294;
    u8 filler296[0x2A8 - 0x296];
    u8 flags2A8;
    u8 flags2A9;
    u16 half2AA;
    u16 half2AC;
    u8 byte2AE;
    u8 byte2AF;
    u8 byte2B0; /* flags2A9's 3-bit field, handed to the battle (obj_start_battle) */
    u8 flags2B1;
    u8 filler2B2[0x2B4 - 0x2B2];
    u16 half2B4;
    u8 filler2B6[0x2B8 - 0x2B6];
    u8 flags2B8;
    u8 byte2B9;
    u8 byte2BA;
    u8 byte2BB;
    s32 unk2BC;
    s32 unk2C0;
    s32 unk2C4;
    s32 unk2C8;
    s32 unk2CC;
    u32 unk2D0;
    u32 unk2D4;
    u8 flags2D8;
    u8 filler2D9[0x2DA - 0x2D9];
    u16 half2DA;
    s32 unk2DC;
    s32 unk2E0;
    s32 unk2E4;
    s32 unk2E8;
    u8 filler2EC[0x304 - 0x2EC];
    void *sub304;
    void *sub308;
    void *sub30C;
    void *sub310;
    void *sub314;
    void *sub318;
    void *sub31C;
    void *sub320;
};

/* SceneObj.flags2B1 */
struct Bits2B1
{
    u8 lo2 : 2;
    u8 field2 : 2;
    u8 bit4 : 1;
    u8 hi : 3;
};

/* SceneObj.flags2B1 as bits at their own offset */
struct SceneFlagBits2B1
{
    u8 filler0[0x2B1];
    u8 lo2_2B1 : 2;
    u8 field2_2B1 : 2;
    u8 bit4_2B1 : 1;
    u8 hi_2B1 : 3;
};

/* SceneObj.flags208 as bits at their own offset (bit 2: which bro leads) */
struct SceneFlagBits208
{
    u8 filler0[0x208];
    u8 lo2_208 : 2;
    u8 lead_208 : 1;
    u8 hi_208 : 5;
};

/* BattlePart byte 0x298 as bits at their own offset */
struct BattlePartBits298
{
    u8 filler0[0x298];
    u8 saved : 1;
    u8 rest : 7;
};

/* the sprite of a party member in the scene (BattlePart.sprite294) */
struct BattleSprite
{
    u8 filler0[0x4];
    u16 half4;
    u16 half6;
    u8 filler8[0x11 - 0x8];
    u8 lo11 : 6;
    u8 bit6_11 : 1;
    u8 bit7_11 : 1;
    u8 bit0_12 : 1;
    u8 field1_12 : 2;
    u8 bit3_12 : 1;
    u8 bit4_12 : 1;
    u8 hi12 : 3;
    u8 filler13[0x1F - 0x13];
    u8 field0_1F : 2;
    u8 field2_1F : 2;
    u8 hi1F : 4;
    u8 filler20;
    u8 byte21;
    u8 filler22;
    u8 byte23;
    u8 filler24[0x2A - 0x24];
    u16 half2A;
    u16 half2C;
};

/* a party member of the scene (SceneObj.sub200 / sub204) with the sprite state it saved, which
 * obj_start_battle puts back before the battle */
struct BattlePart
{
    u8 filler0[0x24];
    u8 low3_24 : 3;
    u8 rest24 : 5;
    u8 filler25[0x212 - 0x25];
    u8 lo212 : 5;
    u8 bit5_212 : 1;
    u8 hi212 : 2;
    u8 filler213[0x218 - 0x213];
    u16 half218;
    u8 filler21A[0x294 - 0x21A];
    struct BattleSprite *sprite294;
    u8 saved : 1; /* bits 1-7 of 0x298, 0x299 and 0x29B-0x2A5 hold saved sprite state */
    u8 bit1_298 : 1;
    u8 field2_298 : 2;
    u8 field4_298 : 2;
    u8 field6_298 : 2;
    u8 bit0_299 : 1;
    u8 bit1_299 : 1;
    u8 rest299 : 6;
    u8 filler29A;
    u8 byte29B;
    u8 byte29C;
    u8 filler29D;
    u16 half29E;
    u16 half2A0;
    u16 half2A2;
    u16 half2A4;
    u8 filler2A6[0x356 - 0x2A6];
    u16 half356;
    u8 low3_358 : 3;
    u8 rest358 : 5;
};

extern const u8 gTagBtl[];
void effect_start(void *p, u32 size, const void *tag, void *arg);
void slot_reset(u32 id);

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
extern u8 gSys[];
extern void *gCurObj;
extern u8 gFlowState;
extern u32 gUnk_03000C78;
void sub_0800063C(void);
extern const u8 gTagSign[];
extern const u8 gTagOver[];
extern const u8 gTagLoad[];
extern u8 *gMemRoutines;
extern u8 *gUnk_03000FC0;
extern u8 gUnk_03000D40;

void serial_link_disable(void);
void set_flag_2_2(void *obj);
void pair_set_mode(void *list, u32 mode, u32 flag);
void set_slot_fields(u32 idx, u8 level, u8 period);
void object_teardown(struct SceneObj *obj);
void obj_clear_vram(void *obj);
void set_irq_callback(u32 kind, void *cb);
void create_menu_object(s32 a, u32 b);
void obj_release_parts(void *parts, u32 mode);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void window_create(void *block, u32 a, const void *tag, u32 timer);
void menu_screen_open(u32 a, u32 b);
u32 read_var(u16 id);
void overlay_init(void *block, u32 a, const void *tag, u32 b);
void state_free(void);
void state_load(void);
u32 save_slot_in_use(void);
void load_save_slot(void);
void link_window_open(u32 a);
void open_screen(void *block, u32 a, const void *tag, u32 c);
void obj_teardown_subs(struct SceneObj *obj, u32 mode);

extern u8 *const gBgRequestPtr;
extern u16 gUnk_02000008;
void set_flags_2_3(void *p);
void anim_set_gfx(void *obj, u32 half, u32 field);
void pair_ring_pair_step(struct SceneObj *obj);

struct Bit1Of291
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct Bits3Of8
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 rest : 5;
};

struct Bits1C246
{
    u8 low2 : 2;
    u8 f3 : 3;
    u8 rest : 3;
};

struct SysFlags78
{
    u8 filler0[0x78];
    u16 low10 : 10;
    u16 b10 : 2;
    u16 b12 : 1;
    u16 b13 : 1;
    u16 rest : 2;
};

struct BgReqBits
{
    u8 filler0;
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 rest : 2;
};

/* BG0HOFS / BG0VOFS in the buffered I/O copy (gBgRequestPtr) */
struct BgReqOfs
{
    u8 filler0[0x10];
    u16 bg0Hofs : 9;
    u16 hofsRest : 7;
    u16 bg0Vofs : 9;
    u16 vofsRest : 7;
};

/* animation flags of the current object at +0x28 */
struct ObjFlags28
{
    u8 filler0[0x28];
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 pal : 4;
    u8 rest : 2;
};

/* Puts the screen back into the scene's normal display setup: mode 0 with BG0-3 and 1D sprites on;
   if flagged (flags291 bit 1), restores BG0CNT from half294 and clears BG0's first tile and its map;
   turns window 0 off; settles pending pair-ring state (flags2B8); then flushes the other pending
   flags (half244, flagsF8, the sound level from timer1FA) and refreshes the current object's gfx. */
void apply_display_state(struct SceneObj *obj)
{
    // REG_DISPCNT shadow
    *(u16 *)0x02000000 = DISPCNT_OBJ_ON | DISPCNT_BG3_ON | DISPCNT_BG2_ON | DISPCNT_BG1_ON
                       | DISPCNT_BG0_ON | DISPCNT_OBJ_1D_MAP;
    if (obj->flags291 & 2)
    {
        gUnk_02000008 = obj->half294; // REG_BG0CNT shadow
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)0x0600C000, 0x20);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)0x0600C800, 0x800);
        ((struct Bit1Of291 *)&obj->flags291)->b1 = 0;
    }
    // DISPCNT bit 13 (window 0 on) in the buffered I/O copy
    ((struct BgReqBits *)gBgRequestPtr)->bit5 = 0;
    if (obj->flags2B8 & 1)
    {
        if (obj->flags2B8 & 0x10)
        {
            if ((((struct SysFlags78 *)gSys)->low10 & 0xF0) == 0xF0)
            {
                pair_ring_pair_step(obj);
            }
            else if ((obj->flags246 & 0x1C) == 0x14)
            {
                ((struct Bits1C246 *)&obj->flags246)->f3 = 0;
                pair_set_mode(obj, 0, 0);
            }
        }
        ((struct Bits3Of8 *)&obj->flags2B8)->b0 = 0;
    }
    {
        u32 bits = obj->half20A & 0x180;

        if (bits == 0x100 || (bits == 0 && (((struct SysFlags78 *)gSys)->low10 & 0x33) == 0))
        {
            obj->half244 = 0xFFC8;
        }
    }
    if (obj->flags12A == 0)
    {
        obj->flags12A = 1;
        ((struct Bits3Of8 *)&obj->flagsF8)->b1 = 0;
        ((struct Bits3Of8 *)&obj->flagsF8)->b2 = 0;
    }
    if (obj->flagsFC & 1)
    {
        set_slot_fields(0, obj->timer1FA >> 8, 8);
        ((struct Bits3Of8 *)&obj->flagsFC)->b0 = 0;
    }
    if (((struct ObjFlags28 *)gCurObj)->bit0)
    {
        anim_set_gfx(gCurObj, *(u16 *)((u8 *)gCurObj + 0x20), ((struct ObjFlags28 *)gCurObj)->pal);
    }
    set_flags_2_3(gCurObj);
}

void apply_display_state(struct SceneObj *obj);
struct FcModeBits
{
    u8 low3 : 3;
    u8 mode : 4;
    u8 bit7 : 1;
};

struct SysHalf
{
    u16 h0;
    u16 h2;
};

void sync_and_draw_obj(struct SceneObj *obj, u32 load, u32 p2, u32 p3, u32 p5, u32 p6);
void flush_dirty_blocks(struct SceneObj *obj);
u32 init_bg_view(u8 *obj, u8 mode);
extern u16 gUnk_02000272;

/* Switches the scene object to a display mode (kept in flagsFC bits 3-6).
   1: restore the normal display setup, then as 2: sync and draw the object with the given
   32-byte block mask (1 flushes its pending blocks, 2 loads the masked ones).
   4: publish the object's pending block mask (unkF0, the dirty mask) to gSys (all ones when there
   is none), flush them, restore the display, save gUnk_02000272 and set flagsFD bit 3; then as
   3 and 5: set up the background view (view mode = mode - 3). */
void set_object_mode(struct SceneObj *obj, u32 mode, u32 drawArgA, u16 drawArgB, u16 blockMaskLo, u16 blockMaskHi)
{
    switch (mode)
    {
    case 1:
        apply_display_state(obj);
        /* fall through */
    case 2:
        obj->half128 = drawArgB;
        sync_and_draw_obj(obj, (mode != 1) ? 4 : 0, drawArgA, drawArgB, blockMaskLo, blockMaskHi);
        break;
    case 4:
        if (obj->unkF0 != 0)
        {
            ((struct SysHalf *)gSys)->h0 = obj->unkF0 >> 16;
            ((struct SysHalf *)gSys)->h2 = obj->unkF0;
            *(u32 *)(gSys + 0x884) = obj->unkF0;
            flush_dirty_blocks(obj);
        }
        else
        {
            ((struct SysHalf *)gSys)->h0 = 0xFFFF;
            ((struct SysHalf *)gSys)->h2 = 0xFFFF;
            *(u32 *)(gSys + 0x884) = 0xFFFFFFFF;
        }
        apply_display_state(obj);
        obj->half0FE = gUnk_02000272;
        {
            u32 flags = obj->flagsFD;

            flags |= 8;
            obj->flagsFD = flags;
        }
        /* fall through */
    case 3:
    case 5:
        gUnk_02000272 = 0;
        ((struct SysHalf *)gSys)->h2 |= 0x8000;
        init_bg_view(obj->sub1FC, (u8)(mode - 3));
        obj->half128 = 0;
        break;
    }
    ((struct FcModeBits *)&obj->flagsFC)->mode = mode;
}

extern u8 *gMathRoutines;
extern const u8 gTagWipe[];
void refresh_bg_layer(void *layer);
void clear_bd4_bit6(void *obj);
struct ShapeTask *spawn_kind_sprite(void *task, u8 taskKind, const void *taskData, u8 shape, u16 duration, void *releaseArg, s32 window, u32 windowArg, void (*release)(void *));
/* Starts a circle wipe centred on (x, y): clears the BG tile data, sets up the wipe
 * sprite and its radius, and for mode 6 first stores the saved window values and marks the
 * object. The radius is the distance from (x, y) to the farthest screen corner. */
void object_setup_wipe(struct SceneObj *obj, u32 mode, u32 duration, u16 x, u16 y)
{
    s16 pos;
    u16 dist_x;
    u16 dist_y;
    void **wipe_slot;

    refresh_bg_layer(obj->sub31C);
    obj->byte10A = 0;
    ((void (*)(u32, void *, u32))gMemRoutines)(0x99999999, (void *)0x0600C000, 0x20);
    ((void (*)(u32, void *, u32))gMemRoutines)(0xF000F000, (void *)0x0600C800, 0x800);
    switch (mode)
    {
    case 6:
        if (obj->unkF0 != 0)
        {
            ((struct SysHalf *)gSys)->h0 = obj->unkF0 >> 16;
            ((struct SysHalf *)gSys)->h2 = obj->unkF0;
            *(u32 *)(gSys + 0x884) = obj->unkF0;
            flush_dirty_blocks(obj);
        }
        else
        {
            ((struct SysHalf *)gSys)->h0 = 0xFFFF;
            ((struct SysHalf *)gSys)->h2 = 0xFFFF;
            *(u32 *)(gSys + 0x884) = 0xFFFFFFFF;
        }
        apply_display_state(obj);
        obj->half0FE = gUnk_02000272;
        {
            u32 flags = obj->flagsFD;

            flags |= 8;
            obj->flagsFD = flags;
        }
        /* fall through */
    case 7:
        {
            u32 flags = gSys[0x888];

            flags |= 0x40;
            gSys[0x888] = flags;
        }
        obj->half102 = x;
        obj->half104 = y;
        obj->half108 = mode;
        pos = x;
        dist_x = pos < 0x78 ? 0xF0 - pos : pos;
        pos = y;
        dist_y = pos < 0x50 ? 0xA0 - pos : pos;
        obj->half106 = ((s32 (*)(s32))gMathRoutines)((s16)dist_x * (s16)dist_x + (s16)dist_y * (s16)dist_y);
        wipe_slot = &obj->sub318;
        *wipe_slot = spawn_kind_sprite(heap_alloc2(0x44, 0, gTagWipe, 0), 1, gTagWipe, mode + 8, duration,
                                       &obj->half102, 3, 0x3E, clear_bd4_bit6);
        obj->half128 = 0;
        break;
    }
    gUnk_02000272 = 0;
    ((struct SysHalf *)gSys)->h2 |= 0x8000;
    ((struct BgReqOfs *)gBgRequestPtr)->bg0Vofs = 0;
    ((struct BgReqOfs *)gBgRequestPtr)->bg0Hofs = 0;
    gUnk_02000008 = 0x190C;
    gBgRequestPtr[1] |= 1;
    ((struct FcModeBits *)&obj->flagsFC)->mode = mode;
}

u32 sub_obj_running(void *menu);
u32 task_is_linked(void *task);
/* Reports whether the object's current mode is still busy: modes 0-2 wait on its menu,
   modes 3-5 on the flag at byte 0xA of its bg view, modes 6-7 on its linked task. */
u32 object_mode_check(struct SceneObj *obj)
{
    u32 running;

    if (((struct BitsFC16 *)&obj->flagsFC)->mode <= 2)
    {
        running = sub_obj_running(obj->sub314);
        if ((u8)running)
            running = 1;
        return running;
    }
    else if (((struct BitsFC16 *)&obj->flagsFC)->mode >= 3 && ((struct BitsFC16 *)&obj->flagsFC)->mode <= 5)
    {
        u8 busy = ((u8 *)obj->sub1FC)[0xA];

        if (busy)
            busy = 1;
        return busy;
    }
    else if (((struct BitsFC16 *)&obj->flagsFC)->mode >= 6 && ((struct BitsFC16 *)&obj->flagsFC)->mode <= 7)
    {
        return (u8)task_is_linked(obj->sub318);
    }
}

void reset_pair_slots(struct SceneObj *obj);
void obj_update_entities(struct SceneObj *obj);
void process_obj_entries(struct SceneObj *obj);
void free_block_if_bit0(void *block, u32 flags);
void map_view_map_obj_destroy(void *obj, u32 arg);
void task_remove(void *node, u32 flags);
void free_effect_state(void *p);
void run_pending_obj_callbacks(void);
void menu_obj_free(void *obj, u32 kind);
extern const u8 gEntryUpdateTaskClass[];

/* flags at +0x120, copied from the system flags at +0x78 */
struct ObjFlags120
{
    u8 filler0[0x120];
    u16 low10 : 10;
    u16 b10 : 2;
    u16 b12 : 1;
    u16 b13 : 1;
    u16 rest : 2;
};

struct TaskCls
{
    u8 filler0[0x18];
    const u8 *cls18;
};

/* SceneObj.flags2D8: the partner's pending slot (0x1F: none) and palette */
struct Bits2D8
{
    u8 slot : 5;
    u8 pal : 3;
};

/* SceneObj.flags2B8 */
struct Bits2B8
{
    u8 bit0 : 1;
    u8 dir : 3;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* a child entity's class table (vtable); each entry is a this-adjustment and a method */
struct EntityClass
{
    u8 filler0[0x8];
    s16 destroyThisAdj; /* entry 1: called on every child when the scene object is reset (obj_reinit) */
    u8 filler0A[0xC - 0xA];
    void (*destroy)(void *self, u32 mode);
    u8 filler10[0x18 - 0x10];
    s16 teardownThisAdj; /* entry 3: called on every child when the scene object tears down */
    u8 filler1A[0x1C - 0x1A];
    void (*teardown)(void *self);
    u8 filler20[0x30 - 0x20];
    s16 refreshThisAdj; /* entry 6: redraws the entity (update_entity_render) */
    u8 filler32[0x34 - 0x32];
    void (*refresh)(void *self, u32 arg);
};

struct ChildEntity
{
    u8 filler0[0x338];
    struct EntityClass *cls;
};

/* Shuts a scene object down before it switches to another mode: settles its pairs, entities and
   entries, takes over the system flags at +0x78, destroys its bg view (sub1FC), map view (sub308),
   entry-update task (sub310), task (sub30C), effect state and menu (sub314), flushes pending
   callbacks, pauses its effect task (sub31C), task slot (sub320) and itself, runs every child
   entity's teardown method and marks it torn down (flagsF9 bit 7). */
void object_teardown(struct SceneObj *obj)
{
    s32 i;

    reset_pair_slots(obj);
    obj_update_entities(obj);
    process_obj_entries(obj);
    ((struct ObjFlags120 *)obj)->low10 = ((struct SysFlags78 *)gSys)->low10;
    ((struct ObjFlags120 *)obj)->b10 = ((struct SysFlags78 *)gSys)->b10;
    ((struct ObjFlags120 *)obj)->b12 = ((struct SysFlags78 *)gSys)->b12;
    ((struct ObjFlags120 *)obj)->b13 = ((struct SysFlags78 *)gSys)->b13;
    if (obj->sub1FC != NULL)
    {
        free_block_if_bit0(obj->sub1FC, 3);
        obj->sub1FC = NULL;
    }
    if (obj->sub308 != NULL)
    {
        map_view_map_obj_destroy(obj->sub308, 3);
        obj->sub308 = NULL;
    }
    if (obj->sub310 != NULL)
    {
        ((struct TaskCls *)obj->sub310)->cls18 = gEntryUpdateTaskClass;
        task_remove(obj->sub310, 3);
        obj->sub310 = NULL;
    }
    if (obj->sub30C != NULL)
    {
        task_remove(obj->sub30C, 3);
        obj->sub30C = NULL;
    }
    free_effect_state(obj->sub31C);
    if (obj->flagsF8 & 1)
    {
        run_pending_obj_callbacks();
        ((struct Bits3Of8 *)&obj->flagsF8)->b0 = 0;
    }
    if (obj->sub314 != NULL)
    {
        menu_obj_free(obj->sub314, 3);
        obj->sub314 = NULL;
    }
    // each of these holds its task node first
    set_flag_2_2(*(void **)obj->sub31C);
    set_flag_2_2(*(void **)obj->sub320);
    set_flag_2_2(obj);
    for (i = 0; i < obj->childCount; i++)
    {
        struct ChildEntity *child;
        struct EntityClass *cls;

        child = obj->entities[i];
        cls = child->cls;
        cls->teardown((u8 *)child + cls->teardownThisAdj);
    }
    {
        u32 flags = obj->flagsF9;

        flags |= 0x80;
        obj->flagsF9 = flags;
    }
}

/* Leaves the scene for the party menu: pauses the current task, stops the serial link, saves the
 * music volume (sound slot 0, gSys + 0x89C) in timer1FA and fades it to half over 8 frames
 * (flagsFC bit 0: restore it on return), tears the scene down, clears and pauses its parts (sub304),
 * removes the IRQ callback, switches decompression to queued jobs and opens the party menu window
 * with the signed field in state12C bits 2-7. */
void object_start_kind(struct SceneObj *obj)
{
    u8 *sys;

    set_flag_2_2(gCurObj);
    serial_link_disable();
    sys = gSys;
    obj->timer1FA = *(u16 *)(sys + 0x89C);
    set_slot_fields(0, 0x80, 8);
    {
        u32 flags = obj->flagsFC;

        flags |= 1;
        obj->flagsFC = flags;
    }
    object_teardown(obj);
    obj_clear_vram(obj->sub304);
    set_flag_2_2(obj->sub304);
    set_irq_callback(2, 0);
    obj->state = 2;
    gFlowState = 2;
    if (gUnk_03000C78 == 0)
        gUnk_03000C78 = (u32)sub_0800063C; /* queue decompression jobs */
    create_menu_object((s8)obj->state12C >> 2, 0);
}

/* Leaves the scene for the flag window: saves the music volume (sound slot 0, gSys + 0x89C) in
 * timer1FA, sets flagsFC bit 0 (the volume is restored on return), tears the scene down and starts
 * the flag's menu object. */
void object_start_flag(struct SceneObj *obj)
{
    u8 *sys;

    set_flag_2_2(gCurObj);
    serial_link_disable();
    sys = gSys;
    obj->timer1FA = *(u16 *)(sys + 0x89C);
    set_slot_fields(0, 0x80, 8);
    {
        u32 flags = obj->flagsFC;

        flags |= 1;
        obj->flagsFC = flags;
    }
    object_teardown(obj);
    obj_clear_vram(obj->sub304);
    set_flag_2_2(obj->sub304);
    set_irq_callback(2, 0);
    obj->state = 2;
    gFlowState = 2;
    if (gUnk_03000C78 == 0)
        gUnk_03000C78 = (u32)sub_0800063C;
    create_menu_object(-1, 1);
}

/* Leaves the scene for the sign window: saves the music volume (sound slot 0, gSys + 0x89C) in
 * timer1FA and fades it to half over 8 frames (flagsFC bit 0: restore it on return), tears the scene
 * down and releases its parts, removes the IRQ callback, switches decompression to queued jobs and
 * opens the window (window_create, tag gTagSign) for sign half124. */
void object_start_sign(struct SceneObj *obj)
{
    void *window;
    u8 *sys;

    serial_link_disable();
    sys = gSys;
    obj->timer1FA = *(u16 *)(sys + 0x89C);
    set_slot_fields(0, 0x80, 8);
    {
        u32 flags = obj->flagsFC;

        flags |= 1;
        obj->flagsFC = flags;
    }
    object_teardown(obj);
    if (obj->sub304 != 0)
    {
        obj_release_parts(obj->sub304, 3);
        obj->sub304 = 0;
    }
    set_irq_callback(2, 0);
    obj->state = 2;
    gFlowState = 2;
    if (gUnk_03000C78 == 0)
        gUnk_03000C78 = (u32)sub_0800063C; /* queue decompression jobs */
    window = heap_alloc2(0x4C, 0, gTagSign, 0);
    window_create(window, 8, gTagSign, obj->half124);
}

/* Leaves the scene for the menu screen: stops the serial link, saves the music volume (sound slot 0,
 * gSys + 0x89C) in timer1FA and fades it to half over 8 frames (flagsFC bit 0: restore it on return),
 * tears the scene down and releases its parts, removes the IRQ callback, switches decompression to
 * queued jobs and opens the menu screen with the flag and mode set_scene_state left in flags12D
 * (bit 1 and bits 2-3). */
void obj_start_scene_mode2(struct SceneObj *obj)
{
    u32 request;
    u8 *sys;

    serial_link_disable();
    sys = gSys;
    obj->timer1FA = *(u16 *)(sys + 0x89C);
    set_slot_fields(0, 0x80, 8);
    {
        u32 flags = obj->flagsFC;

        flags |= 1;
        obj->flagsFC = flags;
    }
    object_teardown(obj);
    if (obj->sub304 != 0)
    {
        obj_release_parts(obj->sub304, 3);
        obj->sub304 = 0;
    }
    set_irq_callback(2, 0);
    obj->state = 2;
    gFlowState = 2;
    if (gUnk_03000C78 == 0)
        gUnk_03000C78 = (u32)sub_0800063C; /* queue decompression jobs */
    request = obj->flags12D;
    menu_screen_open((request << 30) >> 31, (request << 28) >> 30);
}

void sound_stop_all(void);
void unlink_d54(struct SpriteEntry *sprite);
void set_slot_value(u32 id, s32 value);
void set_sub_pair_action(struct SceneObj *obj, u32 unused, u32 flag);
extern const u16 gSlotValueByMode[];
NONMATCH("asm/code_08026EA8/obj_reset_sprites_and_state.s", void obj_reset_sprites_and_state(struct SceneObj *obj, u32 mode, struct PartObj *lead, struct PartObj *other, ByteArg flag))
{
    struct EntrySlot *entry;
    u8 f = flag.value;
    s32 i;
    u32 bit5;
    u32 idx;

    sound_stop_all();
    refresh_bg_layer(obj->sub31C);
    entry = obj->table->entries25C;
    for (i = 0; i < 4; i++, entry++)
    {
        if ((entry->sprite->flags12 & 0x20) == 0)
            unlink_d54(entry->sprite);
    }
    obj->byte10A = 0;
    ((struct Bits3Of8 *)&obj->flagsFC)->b2 = 0;
    ((struct Bits2A9 *)&obj->flags2A9)->field2 = mode;
    idx = other->unk54;
    ((struct SceneFlagBits2A8 *)obj)->idx = idx;
    ((struct SceneFlagBits2A8 *)obj)->bit5 = (lead->flags33C & 0x80) != 0;
    bit5 = lead->unk54;
    ((struct Bits2A9 *)&obj->flags2A9)->bit5 = bit5;
    if (!(other->flags33C & 0x80))
    {
        u32 saved = ((u32)other->flags214 << 29) >> 29;

        ((struct Lo3Bits33 *)&other->flags33D)->lo3 = saved;
        ((struct Bits33C *)&other->flags33C)->bit7 = 1;
    }
    ((struct Lo3Bits33 *)&other->flags214)->lo3 = 0;
    ((struct Bits33C *)&other->flags33C)->bit0 = 0;
    if (other->body != NULL && (other->body->flags20C & 1))
    {
        if (!(other->body->flags33C & 2))
        {
            ((struct Bits33C *)&other->body->flags33C)->field2 = ((u32)other->body->flags214 << 29) >> 29;
            ((struct Bits33C *)&other->body->flags33C)->bit1 = 1;
        }
        ((struct Lo3Bits33 *)&other->body->flags214)->lo3 = 0;
    }
    obj->half2AA = other->unk22C & 0x3FF;
    set_slot_value(gSlotValueByMode[(((u32)obj->flags2A9 << 27) >> 29) * 2 + lead->unk54], -1);
    {
        u32 bit = f & 1;

        ((struct Bits2A9 *)&obj->flags2A9)->bit6 = bit;
        ((struct Bits2A9 *)&obj->flags2A9)->bit7 = bit;
    }
    set_sub_pair_action(obj, 0, 1);
}
END_NONMATCH

static inline void set_flags2a8_bit5(u8 *flags, u32 v)
{
    ((struct Bits2A8 *)flags)->bit5 = v;
}

/* Stores the setup of the next battle in the scene object: the id and two bytes at 0x2AC (the block
 * obj_start_battle hands to the battle), and the bit fields of flags2A8/2A9 (obj_start_battle copies
 * flags2A9's 3-bit field to 0x2B0). Then sets flags2A8 bit 6. */
void obj_set_draw_attrs(struct SceneObj *obj, u16 id, u8 index, u8 bit5, u32 field2, u32 byte2AE, u32 byte2AF, u32 bit7, u32 bit1, u32 bit0, u32 bit5Of2A9)
{
    obj->half2AC = id;
    obj->byte2AE = byte2AE;
    obj->byte2AF = byte2AF;
    ((struct Bits2A8 *)&obj->flags2A8)->bit7 = bit7;
    ((struct Bits2A9 *)&obj->flags2A9)->bit1 = bit1;
    ((struct Bits2A9 *)&obj->flags2A9)->bit0 = bit0;
    ((struct Bits2A8 *)&obj->flags2A8)->idx = index;
    set_flags2a8_bit5(&obj->flags2A8, bit5);
    ((struct Bits2A9 *)&obj->flags2A9)->field2 = field2;
    ((struct Bits2A9 *)&obj->flags2A9)->bit5 = bit5Of2A9;
    ((struct Bits2A8 *)&obj->flags2A8)->bit6 = 1;
}

NONMATCH("asm/code_08026EA8/obj_start_battle.s", void obj_start_battle(struct SceneObj *obj))
{
    struct BattlePart *part;
    s32 i;

    serial_link_disable();
    obj->byte2B0 = ((u32)obj->flags2A9 << 27) >> 29;
    if (obj->flags208 & 0x10)
        ((struct SceneFlagBits2B1 *)obj)->field2_2B1 = ((struct SceneFlagBits208 *)obj)->lead_208;
    else if (obj->flags208 & 0x40)
        ((struct Bits2B1 *)&obj->flags2B1)->field2 = 0;
    else
        ((struct SceneFlagBits2B1 *)obj)->field2_2B1 = (((u32)obj->flags2A9 << 26) >> 31) + 2;
    ((struct SceneFlagBits2B1 *)obj)->bit4_2B1 = ((u32)obj->flags2A9 << 26) >> 31;
    obj->half2B4 = 0xFFFF;
    slot_reset(0);
    for (i = 0; i < 2; i++)
    {
        if (i == 0)
            part = (struct BattlePart *)obj->sub200;
        else
            part = obj->sub204;
        if (!part->saved)
            continue;
        part->half218 = part->half356;
        part->low3_24 = part->low3_358;
        part->sprite294->bit6_11 = part->bit1_298;
        part->sprite294->field0_1F = part->field2_298;
        part->sprite294->field2_1F = part->field4_298;
        part->sprite294->field1_12 = part->field6_298;
        part->sprite294->bit3_12 = part->bit0_299;
        part->sprite294->bit4_12 = part->bit1_299;
        part->sprite294->byte21 = part->byte29B;
        part->sprite294->byte23 = part->byte29C;
        part->sprite294->half2A = part->half29E;
        part->sprite294->half2C = part->half2A0;
        part->sprite294->half4 = part->half2A2;
        part->sprite294->half6 = part->half2A4;
        part->saved = 0;
        part->bit5_212 = 0;
    }
    object_teardown(obj);
    if (obj->sub304 != 0)
    {
        obj_release_parts(obj->sub304, 3);
        obj->sub304 = 0;
    }
    set_irq_callback(2, 0);
    obj->state = 2;
    gFlowState = 1;
    if (gUnk_03000C78 == 0)
        gUnk_03000C78 = (u32)sub_0800063C;
    effect_start(heap_alloc2(0x1C, 0, gTagBtl, 0), 8, gTagBtl, &obj->half2AC);
}
END_NONMATCH

void pair_set_mode(void *list, u32 mode, u32 flag);

/* Calls each child entity's destroy method with code 3 (the loop destroy_obj_children has, inlined). */
static inline void obj_destroy_children(struct SceneObj *obj)
{
    s32 i;

    for (i = 0; i < obj->childCount; i++)
    {
        struct ChildEntity *child = obj->entities[i];

        if (child != NULL)
        {
            struct EntityClass *cls = child->cls;

            cls->destroy((u8 *)child + cls->destroyThisAdj, 3);
        }
    }
}

void obj_reinit(struct SceneObj *obj, u16 id, s32 flag, u8 dir, s32 x, s32 y, s32 z, s32 zero, s32 w, s32 v, ByteArg f);
extern const u16 gSpriteKeyTable[];
/* Places the entity's sprite from its sprite record (sub0E4): a tile position in 1/4096 units
 * plus an offset (or, for a record with mode 0, a fixed offset by facing) is handed to obj_reinit,
 * with the record's frame id, flip flag and direction. Entities whose key matches gSpriteKeyTable
 * get their pair mode reset first. The record is released afterwards. */
void draw_entity_sprite(struct SceneObj *obj)
{
    struct SpriteRec
    {
        u8 filler0[4];
        u16 mode : 1;
        u16 dir : 3;
        u16 bit4 : 1;
        u16 bit5 : 1;
        u16 id : 9;
        u16 bit15 : 1;
        u8 filler6;
        u8 tileX;
        u8 tileY;
        u8 offX : 4;
        u8 offY : 4;
        u8 flag : 1;
    } *rec;
    s32 posX;
    s32 posY;
    u32 i;

    rec = obj->sub0E4;
    if (!rec->mode)
    {
        switch ((u32)rec->dir)
        {
        case 0:
        case 4:
            posX = obj->unk2D0;
            posY = 0xF00;
            break;
        case 2:
        case 6:
            posX = 0x800;
            posY = obj->unk2D4;
            break;
        }
        posX += ((struct SpriteRec *)obj->sub0E4)->tileX << 12;
        posY += ((struct SpriteRec *)obj->sub0E4)->tileY << 12;
    }
    else
    {
        posX = (rec->tileX << 12) + 0x800 + (rec->offX << 8);
        posY = (rec->tileY << 12) + 0xF00 + (rec->offY << 8);
    }
    for (i = 0; i < 8; i++)
    {
        if (*(s16 *)((u8 *)obj->sub204 + 4) == gSpriteKeyTable[i])
        {
            pair_set_mode(obj, 0, 0);
            break;
        }
    }
    obj_reinit(obj, ((struct SpriteRec *)obj->sub0E4)->id, ((struct SpriteRec *)obj->sub0E4)->flag,
               ((struct SpriteRec *)obj->sub0E4)->dir, posX, posY, ((struct SpriteRec *)obj->sub0E4)->bit5 == 0 ? -1 : -2,
               obj->sub200->unk18 > 0x1E00 ? 0x1E00 : obj->sub200->unk18, 0, -3, (u8)1);
    obj->sub0E4 = 0;
}

void heap_free_b(void *p);
void text_window_close(void);
void obj_reinit(obj, id, flag, dir, x, y, z, zero, w, v, f)
    struct SceneObj *obj;
    u16 id;
    u16 flag;
    u8 dir;
    s32 x;
    s32 y;
    s32 z;
    s32 zero;
    s32 w;
    u8 v;
    ByteArg f;
{
    u32 keep = f.value;
    s32 i;

    reset_pair_slots(obj);
    serial_link_disable();
    if (keep == 1)
    {
        u8 flags = obj->flags208;

        if ((flags & 0x50) == 0 && (obj->flags2D8 & 0x1F) == 0x1F)
        {
            ((struct Bits2D8 *)&obj->flags2D8)->slot = (((u32)flags << 29) >> 31) ^ 1;
            obj->half2DA = obj->half124;
            ((struct Bits2D8 *)&obj->flags2D8)->pal = ((u32)((struct Entity *)obj->sub204)->byte24 << 29) >> 29;
            obj->unk2DC = ((struct Entity *)obj->sub204)->unkC;
            obj->unk2E0 = ((struct Entity *)obj->sub204)->unk10;
            obj->unk2E4 = ((struct Entity *)obj->sub204)->unk14;
            obj->unk2E8 = ((struct Entity *)obj->sub204)->unk18;
        }
    }
    obj_destroy_children(obj);
    for (i = 0; i < 8; i++)
        heap_free_b(obj->sub0A8[i]);
    if (obj->sub310 != NULL)
    {
        ((struct TaskCls *)obj->sub310)->cls18 = gEntryUpdateTaskClass;
        task_remove(obj->sub310, 3);
        obj->sub310 = NULL;
    }
    if (obj->sub30C != NULL)
    {
        task_remove(obj->sub30C, 3);
        obj->sub30C = NULL;
    }
    free_effect_state(obj->sub31C);
    text_window_close();
    if (obj->sub308 != NULL)
    {
        map_view_map_obj_destroy(obj->sub308, 3);
        obj->sub308 = NULL;
    }
    if (obj->sub314 != NULL)
    {
        menu_obj_free(obj->sub314, 3);
        obj->sub314 = NULL;
    }
    if (obj->sub1FC != NULL)
    {
        free_block_if_bit0(obj->sub1FC, 3);
        obj->sub1FC = NULL;
    }
    if (obj->sub304 != NULL)
    {
        obj_release_parts(obj->sub304, 3);
        obj->sub304 = NULL;
    }
    set_irq_callback(2, NULL);
    // each of these holds its task node first
    set_flag_2_2(*(void **)obj->sub31C);
    set_flag_2_2(*(void **)obj->sub320);
    ((struct Bits2B8 *)&obj->flags2B8)->bit4 = flag;
    ((struct Bits2B8 *)&obj->flags2B8)->dir = dir;
    obj->unk2BC = x;
    obj->unk2C0 = y;
    obj->unk2C4 = z;
    obj->unk2C8 = zero;
    obj->unk2CC = w;
    obj->byte2B9 = v;
    if (obj->flagsF8 & 1)
    {
        run_pending_obj_callbacks();
        ((struct Bits3Of8 *)&obj->flagsF8)->b0 = 0;
    }
    ((struct Bits2B8 *)&obj->flags2B8)->bit0 = 1;
    ((struct Bits2B8 *)&obj->flags2B8)->bit6 = 0;
    obj->half124 = id;
    obj->flagsF9 |= 8;
    ((struct Bits3Of8 *)&obj->flagsF8)->b1 = 0;
    obj->state = 0;
}

// Leaves the scene after a defeat: tears down its parts if bit 4 of flags12D asks for it, then
// opens the Game Over screen (overlay_init) when var 0x1BE5 holds its kind. Otherwise it frees the
// game state and clears gUnk_03000FC0 (0x570 bytes), then reloads the current save slot if it holds
// a save, or opens the file screen (open_screen) if it doesn't.
void scene_transition_step(struct SceneObj *obj)
{
    u8 gameOverKind;
    void *block;

    serial_link_disable();
    if (obj->flags12D & 0x10)
    {
        object_teardown(obj);
        if (obj->sub304 != 0)
        {
            obj_release_parts(obj->sub304, 3);
            obj->sub304 = 0;
        }
        set_irq_callback(2, 0);
        ((struct Bits12D *)&obj->flags12D)->bit4 = 0;
    }
    gameOverKind = read_var(0x1BE5);
    if (gameOverKind != 0)
    {
        set_flag_2_2(obj);
        obj->state = 2;
        block = heap_alloc2(0x68, 0, gTagOver, 0);
        overlay_init(block, 8, gTagOver, gameOverKind);
    }
    else
    {
        if (obj != 0)
            obj_teardown_subs(obj, 3);
        state_free();
        ((void (*)(u32, void *, u32))gMemRoutines)(0, gUnk_03000FC0, 0x570);
        if ((u8)save_slot_in_use() != 0)
        {
            gUnk_03000D40 |= 2;
            load_save_slot();
            state_load();
            link_window_open(1);
        }
        else
        {
            block = heap_alloc2(0x164, 0, gTagLoad, 0);
            open_screen(block, 8, gTagLoad, 0);
        }
    }
}

// tile_query's byte `adjust` is built straight in its stack slot (slot address first, then
// the value): a BLKmode one-byte aggregate does that (see src/code_08171CAC.c).
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
void *tile_query(void *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, ByteArg flag);
void follow_anchor(struct SceneObj *obj, u32 mode);
void obj_set_or_add_pos(void *obj, s32 x, s32 y, s32 z, u32 copy, u32 add);
void obj_set_sprite_link(void *ent, u32 link);
void obj_set_active(void *ent, u32 on);
// Copies the scene object's position, layer and flags into the entity it drives and refreshes
// the entity's sprite. A fixed height (unk2C4 >= 0) is used as is; otherwise the height comes
// from the tile under the position. A partner entity follows the object's anchor, and two
// entities share a palette when the object's pal flags are set.
void update_entity_render(struct SceneObj *obj)
{
    struct Entity *partner = obj->sub204;
    struct Entity *entity = (struct Entity *)obj->sub200;
    s32 x;
    s32 y;

    x = obj->unk2BC;
    entity->unkC = x;
    y = obj->unk2C0;
    entity->unk10 = y;
    entity->unk18 = obj->unk2C8;
    if (obj->unk2C4 >= 0)
        entity->unk14 = obj->unk2C4;
    else
    {
        s32 outA;
        s32 outB;
        s32 outC;
        s32 height;
        void *tile;

        entity->layer290 = obj->sub304;
        tile = tile_query(obj->sub304, x, y, &outA, &outB, &outC, (u8)1, (u8)1);
        if (obj->unk2C4 == -2)
        {
            height = outC;
            ((struct Bits8 *)&entity->flags26)->b1 = 1;
        }
        else
        {
            height = outA;
            ((struct Bits8 *)&entity->flags26)->b1 = 0;
        }
        entity->unk14 = height;
        entity->tile20 = tile;
    }
    entity->unk34 = entity->unkC;
    entity->unk38 = entity->unk10;
    entity->unk3C = entity->unk14;
    entity->unk40 = entity->unk18;
    ((struct Low3Bits *)&entity->byte24)->low3 = ((u32)obj->flags2B8 << 28) >> 29;
    entity->byte2 = (((u32)obj->flags2B8 << 28) >> 29) << 5;
    entity->cls->refresh((u8 *)entity + entity->cls->refreshThisAdj, 1);
    if (partner != NULL)
    {
        partner->unk18 = entity->unk18;
        if (obj->flags208 & 0x50)
        {
            ((struct Low3Bits *)&partner->byte24)->low3 = ((u32)entity->byte24 << 29) >> 29;
            ((struct Bits8 *)&obj->flags208)->b4 = 0;
            follow_anchor(obj, 1);
            partner->cls->refresh((u8 *)partner + partner->cls->refreshThisAdj, 1);
            obj->flags2D8 |= 0x1F;
        }
        else
        {
            u8 add = obj->flags208 & 0x40;

            if (add == 0 && (obj->flags2D8 & 0x1F) != 0x1F)
            {
                if (obj->half2DA == obj->half124)
                {
                    obj_set_or_add_pos(partner, obj->unk2DC, obj->unk2E0, obj->unk2E4 + obj->unk2E8, 1, add);
                    ((struct Low3Bits *)&partner->byte24)->low3 = obj->flags2D8 >> 5;
                    obj->flags2D8 |= 0x1F;
                }
                else
                {
                    obj_set_sprite_link(partner, 0);
                    obj_set_active(partner, 0);
                }
            }
        }
    }
    if ((obj->flags246 & 0x1C) == 0x1C && obj->byte261 != 0)
    {
        u8 pal = obj->byte2BB;

        ((struct Low3Bits *)&partner->byte24)->low3 = pal;
        ((struct Low3Bits *)&entity->byte24)->low3 = pal;
        partner->byte2 = obj->byte2BA;
        entity->byte2 = obj->byte2BA;
    }
}

void camera_update(struct SceneObj *obj, s32 mode);
void clamp_camera_to_map(void *map, s32 x, s32 y);
void obj_set_scroll_target(void *map, u16 x, u16 y);
void camera_track_entity(struct SceneObj *obj, s32 idx, u32 snap)
{
  struct Entity *ent;
  s32 oldX;
  s32 oldY;
  s32 newX;
  s32 camY;
  s16 relX;
  s16 relY;
  s16 dx;
  s16 dy;
  s32 base;
  s32 h;
  if (idx >= 0)
  {
    oldX = obj->half27A;
    oldY = obj->half27C;
    ent = obj->entities[idx];
    relX = (ent->unkC / 0x100) - oldX;
    relY = (((ent->unk10 - ent->unk14) - ent->unk18) / 0x100) - oldY;
    if ((relX < obj->byte28A) || (relX > obj->byte28B))
    {
      obj->half27A = (relX + oldX) - 0x78;
    }
    if ((relY < obj->byte28C) || (relY > obj->byte28D))
    {
      camY = obj->half27C;
      obj->half27C = (relY + camY) - 0x60;
    }
    camera_update(obj, -1);
    if (snap != 0)
    {
      obj_set_scroll_target(obj->sub304, obj->half27A, obj->half27C);
    }
    else
    {
      do
      {
        newX = obj->half27A;
      } while (0);
      if ((((s16) oldX) != ((s16) obj->half27A)) || (((s16) oldY) != ((s16) obj->half27C)))
      {
        s32 d = ((s16) oldX) - newX;
        s32 newY;
        s32 e;

        dx = d;
        newY = obj->half27C;
        e = ((s16) oldY) - newY;
        dy = e;
        if ((((dx >= 0x20) || (dx <= (-0x20))) || (dy >= 0x20)) || (dy <= (-0x20)))
        {
          obj_set_scroll_target(obj->sub304, obj->half27A, obj->half27C);
        }
        else
        {
          clamp_camera_to_map(obj->sub304, (s16) obj->half27A, (s16) obj->half27C);
        }
      }
    }
    obj->half274 = relX;
    if (ent->unk25C >= 0)
    {
      base = ent->unk24C;
    }
    else
    {
      base = ent->unk14;
    }
    if (ent->unk18 < 0)
    {
      base += ent->unk18;
    }
    h = (ent->unk10 - base) / 0x100;
    obj->half278 = h;
    obj->half276 = h - (((ent->unk14 + ent->unk18) - base) / 0x100);
  }
  obj->half27E = obj->half27A + obj->half12E;
  obj->half280 = obj->half27C + obj->half130;
}
