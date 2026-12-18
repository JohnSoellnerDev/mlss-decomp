/* Scene display modes, circle wipe, teardown, screen starts for party, flag, sign and battle,
 * and the camera and scroll code. */

#include "global.h"
#include "struct/entity.h"
#include "struct/bits2_a9.h"
#include "struct/part_obj.h"
#include "struct/bg_req_bits.h"
#include "struct/obj_flags28.h"
#include "struct/sys.h"
#include "struct/sprite_entry.h"
#include "struct/anim_obj.h"
#include "structs.h"
#include "field/map_loader.h"
#include "field/obj_flags.h"
#include "hero/hero_follow.h"
#include "menu/menu_objects.h"
#include "menu/menu_screen.h"
#include "menu/party_stats.h"
#include "scene/entity_update.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "scene/scene_modes.h"
#include "scene/scene_obj.h"
#include "scene/scene_obj_state.h"
#include "scene/scene_overlay.h"
#include "scene/world_task.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "system/save_game.h"
#include "system/save_slots.h"
#include "text/text_window.h"
#include "text/window.h"
#include "effect/effect_state.h"
#include "field/pair_sub_actions.h"
#include "gfx/screen_wipe.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "globals.h"


struct Bits2A8
{
    u8 idx : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Lo3Bits33
{
    u8 lo3 : 3;
    u8 rest : 5;
};

/* SceneObj's flags2A8 / flags2A9 as bits at their own offsets */
struct SceneFlagBits2A8
{
    u8 filler0[0x2A8];
    u16 idx : 5;
    u16 bit5 : 1;
    u16 bit6 : 1;
    u16 bit7 : 1;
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

struct Bits12D
{
    u8 low4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct SceneObj
{
    u8 state;
    u8 filler1[0x1C - 0x1];
    struct SceneTable *table;
    u8 filler20[0x24 - 0x20];
    u8 *blocks;
    void *entities[32];
    void *sub0A8[8];
    u16 *idTable;
    u8 fillerCC[0xE4 - 0xCC];
    void *sub0E4;
    u8 fillerE8[0xF0 - 0xE8];
    u32 unkF0;
    u16 unkF4;
    u16 unkF6;
    u8 flagsF8;
    u8 pending;
    u8 fillerFA;
    u8 flagsFB;
    u8 flagsFC;
    u8 flagsFD;
    u16 half0FE;
    u16 half100;
    u16 half102;
    u16 half104;
    u16 half106;
    u16 half108;
    u8 byte10A;
    u8 childCount;
    u8 idCount;
    u8 filler10D[0x112 - 0x10D];
    u8 itemFlag;
    u8 itemCount;
    u8 filler114[0x120 - 0x114];
    u16 half120;
    u8 filler122[0x124 - 0x122];
    u16 half124;
    u8 filler126[0x128 - 0x126];
    u16 half128;
    u8 flags12A;
    s8 slot; // 0x12B: the object's scene slot (set_scene_slot)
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
    u8 flags209;
    u16 half20A;
    u8 filler20C[0x244 - 0x20C];
    u16 half244;
    u8 flags246;
    u8 filler247[0x261 - 0x247];
    s8 byte261;
    u8 filler262[0x26B - 0x262];
    u8 flags26B;
    u8 filler26C[0x274 - 0x26C];
    s16 unk274;
    s16 unk276;
    s16 unk278;
    u16 scrollX; // view's top-left corner on the map, pixels
    u16 scrollY;
    u16 half27E;
    u16 half280;
    u8 filler282[0x286 - 0x282];
    u16 mapWidth; // pixels
    u16 mapHeight;
    u8 byte28A;
    u8 byte28B;
    u8 byte28C;
    u8 byte28D;
    u8 unk28E;
    u8 unk28F;
    u8 filler290;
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
    u8 filler2D9;
    u16 half2DA;
    s32 unk2DC;
    s32 unk2E0;
    s32 unk2E4;
    s32 unk2E8;
    u16 scrollFromX; // a scroll move (see sprites_obj_set_move_target): start,
    u16 scrollFromY;
    u8 filler2F0[0x2F2 - 0x2F0];
    u16 scrollToX; // target,
    u16 scrollToY;
    u8 filler2F6[0x2F8 - 0x2F6];
    u16 unk2F8;
    u16 scrollTime; // frames done,
    u16 scrollDuration; // frames in all,
    u8 scrollAngle; // direction (256 to a turn)
    u8 filler2FF[0x304 - 0x2FF];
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
    u16 saved : 1; /* bits 1-7 of 0x298, 0x299 and 0x29B-0x2A5 hold saved sprite state */
    u16 bit1_298 : 1;
    u16 field2_298 : 2;
    u16 field4_298 : 2;
    u16 field6_298 : 2;
    u16 bit0_299 : 1;
    u16 bit1_299 : 1;
    u16 rest299 : 6;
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

extern void *gCurObj;
void decompress_routine_tail(void);
extern const u8 gTagSign[];
extern const u8 gTagOver[];
extern const u8 gTagLoad[];
extern u8 *gSaveData;
extern u8 gSaveSlotCtl;


extern u8 *const gBgRequestPtr;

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

/* BG0HOFS / BG0VOFS in the buffered I/O copy (gBgRequestPtr) */
struct BgReqOfs
{
    u8 filler0[0x10];
    u16 bg0Hofs : 9;
    u16 hofsRest : 7;
    u16 bg0Vofs : 9;
    u16 vofsRest : 7;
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
        gBg0CntShadow = obj->half294; // REG_BG0CNT shadow
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)0x0600C000, 0x20);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)0x0600C800, 0x800);
        ((struct Bit1Of291 *)&obj->flags291)->b1 = 0;
    }
    // DISPCNT bit 13 (window 0 on) in the buffered I/O copy
    ((struct BgReqBits *)gBgRequestPtr)->win0On = 0;
    if (obj->flags2B8 & 1)
    {
        if (obj->flags2B8 & 0x10)
        {
            if ((gSys.keyMask & 0xF0) == 0xF0)
            {
                pair_ring_pair_step((struct PairObj *)obj);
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

        if (bits == 0x100 || (bits == 0 && (gSys.keyMask & 0x33) == 0))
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

struct FcModeBits
{
    u8 low3 : 3;
    u8 mode : 4;
    u8 bit7 : 1;
};


/* Switches the scene object to a display mode (kept in flagsFC bits 3-6).
   1: restore the normal display setup, then as 2: sync and draw the object with the given
   32-byte block mask (1 flushes its pending blocks, 2 loads the masked ones).
   4: publish the object's pending block mask (unkF0, the dirty mask) to gSys (all ones when there
   is none), flush them, restore the display, save gBgPalette15Color9Shadow and set flagsFD bit 3; then as
   3 and 5: set up the background view (view mode = mode - 3). */
void set_object_mode(obj, mode, drawArgA, drawArgB, blockMaskLo, blockMaskHi)
    struct SceneObj *obj;
    u32 mode;
    u32 drawArgA;
    u16 drawArgB;
    u16 blockMaskLo;
    u16 blockMaskHi;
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
            gSys.objPalDirty = obj->unkF0 >> 16;
            gSys.bgPalDirty = obj->unkF0;
            gSys.palMask = obj->unkF0;
            flush_dirty_blocks(obj);
        }
        else
        {
            gSys.objPalDirty = 0xFFFF;
            gSys.bgPalDirty = 0xFFFF;
            gSys.palMask = 0xFFFFFFFF;
        }
        apply_display_state(obj);
        obj->half0FE = gBgPalette15Color9Shadow;
        {
            u32 flags = obj->flagsFD;

            flags |= 8;
            obj->flagsFD = flags;
        }
        /* fall through */
    case 3:
    case 5:
        gBgPalette15Color9Shadow = 0;
        gSys.bgPalDirty |= 0x8000;
        init_bg_view(obj->sub1FC, (u8)(mode - 3));
        obj->half128 = 0;
        break;
    }
    ((struct FcModeBits *)&obj->flagsFC)->mode = mode;
}

extern const u8 gTagWipe[];
/* Starts a circle wipe centred on (x, y): clears the BG tile data, sets up the wipe
 * sprite and its radius, and for mode 6 first stores the saved window values and marks the
 * object. The radius is the distance from (x, y) to the farthest screen corner. */
void object_setup_wipe(obj, mode, duration, x, y)
    struct SceneObj *obj;
    u32 mode;
    u32 duration;
    u16 x;
    u16 y;
{
    s16 pos;
    u16 dist_x;
    u16 dist_y;
    void **wipe_slot;

    refresh_bg_layer((u32)obj->sub31C);
    obj->byte10A = 0;
    ((void (*)(u32, void *, u32))gMemRoutines)(0x99999999, (void *)0x0600C000, 0x20);
    ((void (*)(u32, void *, u32))gMemRoutines)(0xF000F000, (void *)0x0600C800, 0x800);
    switch (mode)
    {
    case 6:
        if (obj->unkF0 != 0)
        {
            gSys.objPalDirty = obj->unkF0 >> 16;
            gSys.bgPalDirty = obj->unkF0;
            gSys.palMask = obj->unkF0;
            flush_dirty_blocks(obj);
        }
        else
        {
            gSys.objPalDirty = 0xFFFF;
            gSys.bgPalDirty = 0xFFFF;
            gSys.palMask = 0xFFFFFFFF;
        }
        apply_display_state(obj);
        obj->half0FE = gBgPalette15Color9Shadow;
        {
            u32 flags = obj->flagsFD;

            flags |= 8;
            obj->flagsFD = flags;
        }
        /* fall through */
    case 7:
        gSys.cpuCopy = 1;
        obj->half102 = x;
        obj->half104 = y;
        obj->half108 = mode;
        pos = x;
        dist_x = pos < 0x78 ? 0xF0 - pos : pos;
        pos = y;
        dist_y = pos < 0x50 ? 0xA0 - pos : pos;
        obj->half106 = ((s32 (*)(s32))gMathRoutines)((s16)dist_x * (s16)dist_x + (s16)dist_y * (s16)dist_y);
        wipe_slot = &obj->sub318;
        *wipe_slot = spawn_kind_sprite(heap_alloc2(0x44, 0, gTagWipe, 0), 1, (u8 *)gTagWipe, mode + 8, duration,
                                       (u32)(&obj->half102), 3, 0x3E, (void (*)(u32))(void (*)(void *))clear_bd4_bit6);
        obj->half128 = 0;
        break;
    }
    gBgPalette15Color9Shadow = 0;
    gSys.bgPalDirty |= 0x8000;
    ((struct BgReqOfs *)gBgRequestPtr)->bg0Vofs = 0;
    ((struct BgReqOfs *)gBgRequestPtr)->bg0Hofs = 0;
    gBg0CntShadow = 0x190C;
    gBgRequestPtr[1] |= 1;
    ((struct FcModeBits *)&obj->flagsFC)->mode = mode;
}

/* Reports whether the object's current mode is still busy: modes 0-2 wait on its menu,
   modes 3-5 on the flag at byte 0xA of its bg view, modes 6-7 on its linked task. */
u32 object_mode_check(struct SceneObj *obj)
{
    u32 running;

    if (((struct BitsFC16 *)&obj->flagsFC)->mode <= 2)
    {
        running = display_fade_running(obj->sub314);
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
    obj_update_entities((struct EntObj *)obj);
    process_obj_entries((struct EntObj *)obj);
    ((struct ObjFlags120 *)obj)->low10 = gSys.keyMask;
    ((struct ObjFlags120 *)obj)->b10 = gSys.dpadTurns;
    ((struct ObjFlags120 *)obj)->b12 = gSys.swapUpDown;
    ((struct ObjFlags120 *)obj)->b13 = gSys.swapRightLeft;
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
    set_flag_2_2((u8 *)obj);
    for (i = 0; i < obj->childCount; i++)
    {
        struct ChildEntity *child;
        struct EntityClass *cls;

        child = obj->entities[i];
        cls = child->cls;
        cls->teardown((u8 *)child + cls->teardownThisAdj);
    }
    {
        u32 flags = obj->pending;

        flags |= 0x80;
        obj->pending = flags;
    }
}

/* Leaves the scene for the party menu: pauses the current task, stops the serial link, saves the
 * music volume (sound slot 0, gSys + 0x89C) in timer1FA and fades it to half over 8 frames
 * (flagsFC bit 0: restore it on return), tears the scene down, clears and pauses its parts (sub304),
 * removes the IRQ callback, switches decompression to queued jobs and opens the party menu window
 * with the signed field in state12C bits 2-7. */
void object_start_kind(struct SceneObj *obj)
{
    struct Sys *sys;

    set_flag_2_2(gCurObj);
    serial_link_disable();
    sys = &gSys;
    obj->timer1FA = sys->slotVol[0];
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
    if (gUnpackTailRoutine == 0)
        gUnpackTailRoutine = (void (*)(void))(u32)decompress_routine_tail; /* queue decompression jobs */
    create_menu_object((s8)obj->state12C >> 2, 0);
}

/* Leaves the scene for the flag window: saves the music volume (sound slot 0, gSys + 0x89C) in
 * timer1FA, sets flagsFC bit 0 (the volume is restored on return), tears the scene down and starts
 * the flag's menu object. */
void object_start_flag(struct SceneObj *obj)
{
    struct Sys *sys;

    set_flag_2_2(gCurObj);
    serial_link_disable();
    sys = &gSys;
    obj->timer1FA = sys->slotVol[0];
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
    if (gUnpackTailRoutine == 0)
        gUnpackTailRoutine = (void (*)(void))(u32)decompress_routine_tail;
    create_menu_object(-1, 1);
}

/* Leaves the scene for the sign window: saves the music volume (sound slot 0, gSys + 0x89C) in
 * timer1FA and fades it to half over 8 frames (flagsFC bit 0: restore it on return), tears the scene
 * down and releases its parts, removes the IRQ callback, switches decompression to queued jobs and
 * opens the window (window_create, tag gTagSign) for sign half124. */
void object_start_sign(struct SceneObj *obj)
{
    void *window;
    struct Sys *sys;

    serial_link_disable();
    sys = &gSys;
    obj->timer1FA = sys->slotVol[0];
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
    if (gUnpackTailRoutine == 0)
        gUnpackTailRoutine = (void (*)(void))(u32)decompress_routine_tail; /* queue decompression jobs */
    window = heap_alloc2(0x4C, 0, gTagSign, 0);
    window_create(window, 8, (u8 *)gTagSign, obj->half124);
}

/* Leaves the scene for the menu screen: stops the serial link, saves the music volume (sound slot 0,
 * gSys + 0x89C) in timer1FA and fades it to half over 8 frames (flagsFC bit 0: restore it on return),
 * tears the scene down and releases its parts, removes the IRQ callback, switches decompression to
 * queued jobs and opens the menu screen with the flag and mode set_scene_state left in flags12D
 * (bit 1 and bits 2-3). */
void obj_start_scene_mode2(struct SceneObj *obj)
{
    u32 request;
    struct Sys *sys;

    serial_link_disable();
    sys = &gSys;
    obj->timer1FA = sys->slotVol[0];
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
    if (gUnpackTailRoutine == 0)
        gUnpackTailRoutine = (void (*)(void))(u32)decompress_routine_tail; /* queue decompression jobs */
    request = obj->flags12D;
    menu_screen_open((request << 30) >> 31, (request << 28) >> 30);
}

extern const u16 gSlotValueByMode[];

/* Sets bits 6 and 7 of a flags2A9 byte to bit 0 of v. */
static inline void set_flags2a9_bits67(u8 *flags, u32 v)
{
    ((struct Bits2A9 *)flags)->bit7 = ((struct Bits2A9 *)flags)->bit6 = v;
}

void obj_reset_sprites_and_state(struct SceneObj *obj, u32 mode, struct PartObj *lead, struct PartObj *other, ByteArg flag)
{
    struct EntrySlot *entry;
    u8 f = flag.value;
    s32 i;
    u32 bit5;

    sound_stop_all();
    refresh_bg_layer((u32)obj->sub31C);
    entry = obj->table->entries25C;
    for (i = 0; i < 4; i++, entry++)
    {
        if ((entry->sprite->flags & 0x20) == 0)
            unlink_d54((struct ObjNode *)entry->sprite);
    }
    obj->byte10A = 0;
    ((struct Bits3Of8 *)&obj->flagsFC)->b2 = 0;
    ((struct Bits2A9 *)&obj->flags2A9)->field2 = mode;
    ((struct SceneFlagBits2A8 *)obj)->idx = other->unk54;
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
    set_flags2a9_bits67(&obj->flags2A9, f);
    set_sub_pair_action((struct PairObj *)obj, 0, 1);
}

static inline void set_flags2a8_bit5(u8 *flags, u32 v)
{
    ((struct Bits2A8 *)flags)->bit5 = v;
}

/* Stores the setup of the next battle in the scene object: the id and two bytes at 0x2AC (the block
 * obj_start_battle hands to the battle), and the bit fields of flags2A8/2A9 (obj_start_battle copies
 * flags2A9's 3-bit field to 0x2B0). Then sets flags2A8 bit 6. */
void obj_set_draw_attrs(obj, id, index, bit5, field2, byte2AE, byte2AF, bit7, bit1, bit0, bit5Of2A9)
    struct SceneObj *obj; u16 id; u8 index; u8 bit5;
    u32 field2; u32 byte2AE; u32 byte2AF; u32 bit7; u32 bit1; u32 bit0; u32 bit5Of2A9;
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

void obj_start_battle(struct SceneObj *obj)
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
    if (gUnpackTailRoutine == 0)
        gUnpackTailRoutine = (void (*)(void))(u32)decompress_routine_tail;
    effect_start(heap_alloc2(0x1C, 0, gTagBtl, 0), 8, (void *)gTagBtl, (u8 *)(&obj->half2AC));
}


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
    obj->pending |= 8;
    ((struct Bits3Of8 *)&obj->flagsF8)->b1 = 0;
    obj->state = 0;
}

// Leaves the scene after a defeat: tears down its parts if bit 4 of flags12D asks for it, then
// opens the Game Over screen (overlay_init) when var 0x1BE5 holds its kind. Otherwise it frees the
// game state and clears gSaveData (0x570 bytes), then reloads the current save slot if it holds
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
        set_flag_2_2((u8 *)obj);
        obj->state = 2;
        block = heap_alloc2(0x68, 0, gTagOver, 0);
        overlay_init(block, 8, gTagOver, gameOverKind);
    }
    else
    {
        if (obj != 0)
            obj_teardown_subs(obj, 3);
        state_free();
        ((void (*)(u32, void *, u32))gMemRoutines)(0, gSaveData, 0x570);
        if ((u8)save_slot_in_use() != 0)
        {
            gSaveSlotCtl |= 2;
            load_save_slot();
            state_load();
            link_window_open(1);
        }
        else
        {
            block = heap_alloc2(0x164, 0, gTagLoad, 0);
            open_screen(block, 8, (u8 *)gTagLoad, 0);
        }
    }
}

void *tile_query(void *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, ByteArg flag);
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
    ((struct EntityClass *)entity->unk338)->refresh((u8 *)entity + ((struct EntityClass *)entity->unk338)->refreshThisAdj, 1);
    if (partner != NULL)
    {
        partner->unk18 = entity->unk18;
        if (obj->flags208 & 0x50)
        {
            ((struct Low3Bits *)&partner->byte24)->low3 = ((u32)entity->byte24 << 29) >> 29;
            ((struct Bits8 *)&obj->flags208)->b4 = 0;
            follow_anchor(obj, 1);
            ((struct EntityClass *)partner->unk338)->refresh((u8 *)partner + ((struct EntityClass *)partner->unk338)->refreshThisAdj, 1);
            obj->flags2D8 |= 0x1F;
        }
        else
        {
            u8 add = obj->flags208 & 0x40;

            if (add == 0 && (obj->flags2D8 & 0x1F) != 0x1F)
            {
                if (obj->half2DA == obj->half124)
                {
                    obj_set_or_add_pos((struct FieldObj *)partner, obj->unk2DC, obj->unk2E0, obj->unk2E4 + obj->unk2E8, 1, add);
                    ((struct Low3Bits *)&partner->byte24)->low3 = obj->flags2D8 >> 5;
                    obj->flags2D8 |= 0x1F;
                }
                else
                {
                    obj_set_sprite_link((struct FieldObj *)partner, 0);
                    obj_set_active((struct FieldObj *)partner, 0);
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
    oldX = obj->scrollX;
    oldY = obj->scrollY;
    ent = obj->entities[idx];
    relX = (ent->unkC / 0x100) - oldX;
    relY = (((ent->unk10 - ent->unk14) - ent->unk18) / 0x100) - oldY;
    if ((relX < obj->byte28A) || (relX > obj->byte28B))
    {
      obj->scrollX = (relX + oldX) - 0x78;
    }
    if ((relY < obj->byte28C) || (relY > obj->byte28D))
    {
      camY = obj->scrollY;
      obj->scrollY = (relY + camY) - 0x60;
    }
    camera_update(obj, -1);
    if (snap != 0)
    {
      obj_set_scroll_target(obj->sub304, obj->scrollX, obj->scrollY);
    }
    else
    {
      do
      {
        newX = obj->scrollX;
      } while (0);
      if ((((s16) oldX) != ((s16) obj->scrollX)) || (((s16) oldY) != ((s16) obj->scrollY)))
      {
        s32 d = ((s16) oldX) - newX;
        s32 newY;
        s32 e;

        dx = d;
        newY = obj->scrollY;
        e = ((s16) oldY) - newY;
        dy = e;
        if ((((dx >= 0x20) || (dx <= (-0x20))) || (dy >= 0x20)) || (dy <= (-0x20)))
        {
          obj_set_scroll_target(obj->sub304, obj->scrollX, obj->scrollY);
        }
        else
        {
          clamp_camera_to_map(obj->sub304, (s16) obj->scrollX, (s16) obj->scrollY);
        }
      }
    }
    obj->unk274 = relX;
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
    obj->unk278 = h;
    obj->unk276 = h - (((ent->unk14 + ent->unk18) - base) / 0x100);
  }
  obj->half27E = obj->scrollX + obj->half12E;
  obj->half280 = obj->scrollY + obj->half130;
}

struct ByteBit5
{
    u8 lo : 5;
    u8 bit5 : 1;
    u8 hi : 2;
};

struct PendingBits
{
    u8 low2 : 2;
    u8 unk2 : 6;
};

struct KeyFlagBits
{
    u8 unk0 : 6;
    u8 bit6 : 1;
    u8 unk7 : 1;
};
extern const u8 gTagEndd[];

/* Scroll the map so the focus entity stays inside the camera's dead zone (the window's edges, set per scene): the view moves only when the entity crosses an edge, and is clamped to the map. */
void camera_update(struct SceneObj *obj, s32 focus_idx)
{
    struct Entity *focus;
    s16 prev_cell_x;
    s32 prev_y;
    u16 rel_x;
    u16 rel_right;
    u8 dead_left;
    u8 dead_right;
    s32 top_y;
    s32 base_y;
    s32 low_y;
    u16 rel_y;
    u16 dead_top;
    u16 dead_bottom;
    s32 scrolled_y;

    if (focus_idx >= 0)
    {
        focus = obj->entities[focus_idx];
        prev_cell_x = obj->unk274;
        obj->unk274 = focus->unkC / 256;
        rel_x = obj->unk274 - obj->scrollX - focus->width / 2;
        rel_right = focus->width;
        rel_right += rel_x;
        dead_left = (obj->pending & 4) == 0 ? obj->byte28A : 0x78;
        dead_right = (obj->pending & 4) == 0 ? obj->byte28B : 0x78;
        if ((s16)rel_x < dead_left)
        {
            if (obj->unk274 < prev_cell_x)
                obj->scrollX -= prev_cell_x - obj->unk274;
        }
        else if ((s16)rel_right > dead_right)
        {
            if (obj->unk274 > prev_cell_x)
                obj->scrollX += obj->unk274 - prev_cell_x;
        }

        prev_y = obj->unk276;
        top_y = focus->unk25C >= 0 ? focus->unk24C : focus->unk14 + focus->unk18;
        base_y = focus->unk25C >= 0 ? focus->unk24C : focus->unk3C + focus->unk40;
        low_y = (focus->unk38 - base_y) / 256;
        obj->unk278 = (focus->unk10 - top_y) / 256;
        obj->unk276 = obj->unk278 - (focus->unk14 + focus->unk18 - top_y) / 256;
        rel_y = obj->unk276 - obj->scrollY;
        if (focus->unk25C >= 0)
        {
            dead_top = obj->unk28E;
            dead_bottom = obj->unk28F;
            rel_y -= focus->unk283;
        }
        else
        {
            dead_top = (obj->pending & 4) == 0 ? obj->byte28C : 100;
            dead_bottom = (obj->pending & 4) == 0 ? obj->byte28D : 100;
        }
        scrolled_y = 0;
        if ((s16)rel_y < (s16)dead_top && obj->unk276 < prev_y)
        {
            obj->scrollY -= prev_y - obj->unk276;
            scrolled_y = 1;
        }
        if (!scrolled_y)
        {
            if (focus->unk10 > focus->unk38)
            {
                rel_y = obj->unk276 - obj->scrollY;
                if ((s16)rel_y > (s16)dead_bottom)
                {
                    if (focus->unk18 > 0)
                        obj->scrollY += obj->unk276 - prev_y;
                    else
                        obj->scrollY += obj->unk278 - low_y;
                }
                else if (focus->unk25C >= 0 && focus->unk14 == focus->unk24C)
                {
                    if ((s16)(obj->unk278 - obj->scrollY) > (s16)dead_bottom)
                        obj->scrollY += obj->unk278 - low_y;
                }
            }
            else if (focus->unk14 + focus->unk18 < focus->unk3C + focus->unk40)
            {
                rel_y = obj->unk276 - obj->scrollY;
                if ((s16)rel_y > (s16)dead_bottom)
                    obj->scrollY += obj->unk276 - prev_y;
            }
        }
    }
    if ((s16)obj->scrollX < 0)
        obj->scrollX = 0;
    else if ((s16)obj->scrollX > obj->mapWidth - 240)
        obj->scrollX = obj->mapWidth - 240;
    if ((s16)obj->scrollY < 0)
        obj->scrollY = 0;
    else if ((s16)obj->scrollY > obj->mapHeight - 160)
        obj->scrollY = obj->mapHeight - 160;
}

struct AnimActor
{
    u8 filler0[0x31C];
    u32 anim;
};

struct AnimSrc
{
    u8 filler0[0x22C];
    u32 word;
};

/* Sets effect vars 0x2F (index) and 0x31 (facing, or altFacing + 7 when altFacing isn't 0) for
 * the owner's object `index`, turning it to `facing` if `turn` and it allows that, then registers
 * the slot with `arg` and keeps `action`. */
void register_effect_entry(u32 *owner, u8 memberIdx, u32 script, u8 stage, u8 varArg, u8 stageMask, u16 scriptId);

/* Starts an effect entry for `obj` through register_effect_entry: the entry index is the signed
 * 7-bit field in animC, the one-hot direction in mode's low 4 bits (1, 2, 4, 8) becomes facing 4,
 * 6, 0 or 2 (obj_set_stage's 0-7), and mode's bits 4-5 (1, 2) become the alternative 2 or 1. animB
 * is passed along as the action: when animA is 3 it becomes 0x19, and when animA is -1 actions 7,
 * 9 and 10 become 0, and 12 and 14 become 11. Action 0x10 doesn't turn the entry's object. */
void apply_anim_state(struct AnimActor *actor, struct AnimObj *obj, struct AnimSrc *src)
{
    u8 facing = 0;
    u8 altFacing = 0;

    switch (((u32)obj->mode << 28) >> 28)
    {
    case 1:
        facing = 4;
        break;
    case 2:
        facing = 6;
        break;
    case 4:
        break;
    case 8:
        facing = 2;
        break;
    }

    switch (((u32)obj->mode << 26) >> 30)
    {
    case 1:
        altFacing = 2;
        break;
    case 2:
        altFacing = 1;
        break;
    }

    if (obj->animA == 3)
    {
        obj->animB = 0x19;
    }
    else
    {
        switch ((s8)(obj->animB - 7))
        {
        case 0:
        case 2:
        case 3:
            if (obj->animA == -1)
                obj->animB = 0;
            break;
        case 5:
        case 7:
            if (obj->animA == -1)
                obj->animB = 0xB;
            break;
        }
    }

    register_effect_entry((u32 *)actor->anim, (s8)(obj->animC << 1) >> 1, src->word, facing, altFacing, (s8)obj->animB != 0x10, (s8)obj->animB);
}

/* Starts scrolling the view to (targetX, targetY), relative to the current scroll when relative is 1,
   clamped so the screen stays on the map. Mode 1 moves at `speed` (8.8 pixels a frame, so the
   duration is distance / speed + 1 frames); other modes take `speed` as the duration itself. */
void sprites_obj_set_move_target(struct SceneObj *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, s32 speed)
{
    u16 spd = speed;

    if (relative == 1)
    {
        targetX += (s16)obj->scrollX;
        targetY += (s16)obj->scrollY;
    }
    if (targetX < 0)
    {
        targetX = 0;
    }
    else if (targetX > obj->mapWidth - SCREEN_WIDTH)
    {
        targetX = obj->mapWidth - SCREEN_WIDTH;
    }
    if (targetY < 0)
    {
        targetY = 0;
    }
    else if (targetY > obj->mapHeight - SCREEN_HEIGHT)
    {
        targetY = obj->mapHeight - SCREEN_HEIGHT;
    }
    obj->scrollFromX = obj->scrollX;
    obj->scrollFromY = obj->scrollY;
    obj->scrollToX = targetX;
    obj->scrollToY = targetY;
    if (mode == 1)
    {
        s32 dx = (s16)obj->scrollToX - (s16)obj->scrollFromX;
        s32 dy = (s16)obj->scrollToY - (s16)obj->scrollFromY;
        s32 dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy); /* square root */
        s32 frames;
        u16 *duration;

        frames = (dist << 8) / (s16)spd;
        duration = &obj->scrollDuration;
        *duration = (u16)(frames + 1);
    }
    else
    {
        obj->scrollDuration = spd;
    }
    obj->scrollTime = 0;
    obj->scrollAngle = arc_tan2((s16)(obj->scrollFromY - obj->scrollToY), (s16)(obj->scrollToX - obj->scrollFromX)) >> 8;
    ((struct PendingBits *)&obj->pending)->low2 = mode;
}

/* Advances the object's scroll one frame while either axis is pending (bits 0-1 of pending).
 * Each axis is interpolated from scrollFrom to scrollTo over scrollDuration frames and snaps
 * to its target once it passes it. arrived gets bit 0 for X and bit 1 for Y; when both have
 * arrived the scroll state is cleared. */
void sprites_obj_step_move(struct SceneObj *obj)
{
    u32 arrived;

    if (obj->pending & 3)
    {
        obj->scrollTime++;
        obj->scrollX = obj->scrollFromX + ((s16)obj->scrollToX - (s16)obj->scrollFromX) * obj->scrollTime / obj->scrollDuration;
        obj->scrollY = obj->scrollFromY + ((s16)obj->scrollToY - (s16)obj->scrollFromY) * obj->scrollTime / obj->scrollDuration;
        arrived = 0;
        if (((s16)obj->scrollToX >= (s16)obj->scrollFromX && (s16)obj->scrollToX <= (s16)obj->scrollX)
         || ((s16)obj->scrollToX <= (s16)obj->scrollFromX && (s16)obj->scrollToX >= (s16)obj->scrollX))
        {
            obj->scrollX = obj->scrollToX;
            arrived = 1;
        }
        if (((s16)obj->scrollToY >= (s16)obj->scrollFromY && (s16)obj->scrollToY <= (s16)obj->scrollY)
         || ((s16)obj->scrollToY <= (s16)obj->scrollFromY && (s16)obj->scrollToY >= (s16)obj->scrollY))
        {
            obj->scrollY = obj->scrollToY;
            arrived |= 2;
        }
        if (arrived == 3)
            clear_obj_state_2f8(obj);
    }
}

/* Sets the pad keys this object keeps: enable78 becomes the blocked keys (the ones not in keepMask).
   Without the object's keyFlags bit 5, the kept keys are added to the held state and the keys are
   polled; the held words 3E-42 then keep only the keys that were enabled and are blocked now.
   With bit 5 set, the held words are copied from the raw key state for the blocked keys. Sets bit 5. */
void apply_key_filter(struct SceneObj *obj, u16 keepMask)
{
  u16 blockMask;
  u16 oldEnableBlocked;
  struct Sys *keys;
  blockMask = (~keepMask) & 0x3FF;
  keys = &gSys;
  oldEnableBlocked = keys->keyMask & blockMask;
  keys->keyMask = (~keepMask) & 0x3FF;
  if ((obj->flagsF8 & 0x20) == 0)
  {
    keys->keys[1].held |= keepMask;
    poll_keys();
    keys->keys[1].pressed &= oldEnableBlocked;
    keys->keys[1].released &= oldEnableBlocked;
    keys->keys[1].fired &= oldEnableBlocked;
  }
  else
  {
    keys->keys[1].held = keys->keys[0].held & blockMask;
    keys->keys[1].pressed = keys->keys[0].pressed & blockMask;
    keys->keys[1].released = keys->keys[0].released & blockMask;
    keys->keys[1].fired = keys->keys[0].fired & blockMask;
  }
  ((struct ByteBit5 *) (&obj->flagsF8))->bit5 = 1;
}

/* Frees the given slot if there is one (slot != -1), then finds or allocates the object slots for bank and index. */
void free_slot_and_call_1588(s32 unused, u32 bank, u32 index, s32 slot)
{
    u32 slotMask;

    if (slot != -1)
        free_matching_slots_1930(slot);
    find_or_alloc_obj_slots(bank, index, 0, 0, 0, &slotMask, slot);
}

/* Clears the object's scroll state: unk2F8, the scroll duration, and the scroll mode in the low 2 bits of pending. */
void clear_obj_state_2f8(struct SceneObj *obj)
{
    obj->unk2F8 = 0;
    obj->scrollDuration = 0;
    ((struct PendingBits *)&obj->pending)->low2 = 0;
}

/* Returns 1 when the object's scroll is still pending on an axis (bits 0-1 of pending), else 0. */
u16 obj_has_pending_bits(struct SceneObj *obj)
{
    u32 pendingAxes = obj->pending & 0x3;
    s32 result = (u8)pendingAxes;
    while (pendingAxes != 0)
    {
        result = 1;
        break;
    }
    return result;
}

/* Gives the entity's position on screen: its x and y (8.8 fixed point, rounded toward zero for negatives,
   with yAdj1 and yAdj2 taken off y) minus the camera position. */
void entity_camera_offset(struct SceneObj *obj, u32 index, s32 *screenX, s32 *screenY)
{
    struct Entity *entity = (struct Entity *)obj->entities[index];
    s32 x = entity->unkC;
    s32 y;

    if (x < 0)
        x += 0xFF;
    *screenX = (x >> 8) - (s16)obj->half27E;
    y = entity->unk10 - entity->unk14 - entity->unk18;
    if (y < 0)
        y += 0xFF;
    *screenY = (y >> 8) - (s16)obj->half280;
}

/* Clears bit 6 of obj->keyFlags (the scene object's keyFlags byte, at +0xF8). */
void clear_flags_f8_41(struct SceneObj *obj)
{
    ((struct KeyFlagBits *)&obj->flagsF8)->bit6 = 0;
}

/* Sets bit 6 (0x40) of the scene object's keyFlags (KeyFlagBits.bit6). */
void set_flag_f8_40(struct SceneObj *obj)
{
    s32 v = obj->flagsF8;
    v |= 0x40;
    obj->flagsF8 = v;
}

/* Starts the ending: turns the serial link off, tears down the scene object that is running (if any),
 * and makes the end-screen status object (tag gTagEndd, 0x4AC bytes) that takes over. */
void scene_end_begin(struct SceneObj *scene)
{
    void *endObj;

    serial_link_disable();
    if (scene != 0)
        obj_teardown_subs(scene, 3);
    endObj = heap_alloc2(0x4AC, 0, gTagEndd, 0);
    status_obj_init(endObj, 8, (u8 *)gTagEndd);
}

/* Sets bit 5 (0x20) of the scene object's flags12D byte. Other bits of the byte are left as they are. */
void set_scene_flag_20(struct SceneObj *obj)
{
    s32 flags = obj->flags12D;
    flags |= 0x20;
    obj->flags12D = flags;
}

/* Marks the scene as loaded: sets bit 4 (0x10) of its flags12D byte. */
void set_scene_loaded(struct SceneObj *obj)
{
    s32 v = obj->flags12D;
    v |= 0x10;
    obj->flags12D = v;
}

/* Starts a battle block: saves the scene's pending value (half2B4) into saved2AC and clears half2B4, sets
 * up the scene's 2-2 flag, switches the scene to state 2 and the flow to battle (gFlowState 1), makes sure
 * block loads are queued, and starts the battle tag's effect with the saved value. */
void start_battle_block(struct SceneObj *obj)
{
    obj->half2AC = obj->half2B4;
    obj->half2B4 = 0xFFFF;
    set_flag_2_2((u8 *)obj);
    obj->state = 2;
    gFlowState = 1;
    if (gUnpackTailRoutine == 0)
        gUnpackTailRoutine = (void (*)(void))(u32)decompress_routine_tail;
    {
        void *effect = heap_alloc2(0x1C, 0, gTagBtl, 0);
        effect_start(effect, 8, (void *)gTagBtl, (u8 *)(&obj->half2AC));
    }
}
