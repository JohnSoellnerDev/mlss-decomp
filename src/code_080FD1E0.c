#include "global.h"
#include "struct/bit4_bits.h"
#include "struct/scene_slot.h"
#include "struct/world_part.h"
#include "battle/battle_display.h"
#include "battle/battle_end.h"
#include "battle/status_markers.h"
#include "battle/turn_states.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "menu/menu_objects.h"
#include "menu/result_screen.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "scene/scene_obj.h"
#include "scene/sprite_nodes.h"
#include "scene/world_task.h"
#include "scene/zone_hits.h"
#include "script/scene_task.h"
#include "script/slot_values.h"
#include "system/save_slots.h"
#include "text/text_window.h"
#include "gfx/tile_slots.h"
#include "system/agb_main.h"
#include "gfx/sprite_objects.h"
#include "struct/world.h"

extern struct World *gWorld;

extern const u32 gEffectArgTable[];
extern const u32 gSceneObjDataPtrTable[];
extern const u32 gRecordPtrTable[];

struct SceneObj
{
    s8 kind;
    u8 filler1[0x0B];
    s32 x;
    s32 y;
    s32 z;
    s32 dz;
    u8 filler1C[0x24 - 0x1C];
    u8 unk24; // bits 0-2: facing direction (FACING_DIR), 0-7 in 45° steps like angle >> 13
    u8 filler25[0x1D6 - 0x25];
    u8 unk1D6;
    u8 filler1D7[0x20C - 0x1D7];
    u8 unk20C;
    u8 unk20D;
    u8 filler20E[0x216 - 0x20E];
    u8 unk216;
    u8 filler217[0x352 - 0x217];
    u8 unk352;
};

// The facing direction (0-7) in a SceneObj.unk24 byte.
#define FACING_DIR(bits) (((u32)(bits) << 29) >> 29)

struct Flags79Bits
{
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct TaskOwner
{
    u8 filler0[0x14];
    u8 *list;
    void *type;
};

extern u8 *gWorkBuf;
extern const u8 gTypeB[];
extern const u8 gTaskPickTable[];
extern const u8 gEffectIndexTable[];
extern u8 gSys[];
void mt19937_seed(u32 state, u32 seed);


extern u8 *gMemRoutines;
extern void (*gUnk_03000FE0)(void);
void vcount_store(u8 *out);
extern u16 gUnk_02000010[]; // shadow copies of the BG0-3 scroll registers (HOFS, VOFS each)
struct FlagBit6
{
    u8 lo6 : 6;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct ObjListRoot
{
    u8 filler0[0x3C];
    u32 head3C;
};

// The part of the system area (gSys) world_main_frame uses.
struct WorldSys
{
    u8 filler0[0x2A];
    u16 keysNew;
    u8 filler2C[0x3E - 0x2C];
    u16 unk3E;
    u8 filler40[0x79 - 0x40];
    u8 unk79_0 : 6;
    u8 busy79 : 1;
    u8 unk79_7 : 1;
    u8 filler7A[0x880 - 0x7A];
    u32 oamCur;
    u32 palMask;
    u8 unk888_0 : 4;
    u8 oamHold : 1;
    u8 unk888_5 : 3;
};
#define WORLD_SYS ((struct WorldSys *)gSys)

// GBA key bits (REG_KEYINPUT).
#define KEY_SELECT 0x0004
#define KEY_START 0x0008

// Sound played for a key the world doesn't take right now
// (set_slot_value queues a song and sets its volume, -1: the current one).
#define SE_KEY_BLOCKED 0x15F

// The sprite a world object draws with.
struct WorldPartGfx
{
    u8 filler0[0xA];
    u16 scale; // 0x100 = 1.0
};

struct WorldUnk7C
{
    u8 filler0[0xEC];
    s16 unkEC;
};

// The record WorldState.unk2D8 points to.
struct WorldUnk2D8
{
    u16 unk0;
    u8 unk2;
    s8 unk3;            // owner_wait_entry: > 0 a slot target level, -1 the default (0xA)
    u8 unk4;
    u8 unk5_lo : 2;
    u8 unk5_2 : 2;
    u8 unk5_4 : 1;
    u8 unk5_hi : 3;
    u16 unk6;
    u8 filler8[0xA - 0x8];
    u16 unkA;           // cleared by state_prepare_world
};

// The world state gWorld points to, as far as world_main_frame uses it.
struct WorldState
{
    u8 filler0[7];
    u8 unk7;
    u8 filler8[0xA - 0x8];
    u8 modeA : 2;       // set to 2 by state_prepare_world
    u8 unkA_hi : 6;
    u8 fillerB[0x10 - 0xB];
    u8 holdTimer;       // frames left to wait while the system holds the display
    u8 filler11[0x20 - 0x11];
    u32 stateTask;      // the block the state functions get
    void (*state)(u32 *task); // runs once a frame; NULL ends the world
    u8 filler28[0x40 - 0x28];
    void *taskLists[4]; // run at different points of the frame
    u8 filler50[0x58 - 0x50];
    struct WorldPart *parts[8];
    u8 *objList;        // the world's objects, linked through their first word
    struct WorldUnk7C *unk7C;
    u8 *bro1;
    u8 *bro2;
    u8 filler88[0x1F0 - 0x88];
    u8 *tileBank;       // 32-byte aligned, in gWorkBuf
    u8 filler1F4[0x244 - 0x1F4];
    void *taskState;    // free_task_state
    void *menuObj;      // menu_obj_free
    void *mapObj;       // sync_obj_impulse, destroy_map_obj
    void *slotBlocks;   // free_slot_blocks, restore_display
    u8 filler254[0x25C - 0x254];
    void *savedIrq2;    // IRQ 2 callback to put back when the world ends
    u8 filler260[0x2B0 - 0x260];
    u32 frameCount;
    u16 buzzKeys;       // newly pressed keys that only play the "can't" sound
    u16 unk2B6;         // from unk2D8 (world_init)
    u8 unk2B8;
    u8 unk2B9;
    u8 unk2BA;
    u8 unk2BB;          // set to 1 by world_begin_scene
    u8 filler2BC[0x2BE - 0x2BC];
    u8 unk2BE_0 : 1;
    u8 unk2BE_lo : 5;
    u8 keyBit0 : 1;     // copies of gSys unk3E bits 0 and 1
    u8 keyBit1 : 1;
    u8 filler2BF;
    u8 unk2C0_lo : 6;
    u8 bro2Pose : 2;    // from bro2's byte 0x12C: 0xC -> 1, 0xD -> 2, else 0
    u8 flags2C1;        // bit 3: START/SELECT allowed
    u8 filler2C2[0x2D8 - 0x2C2];
    struct WorldUnk2D8 *unk2D8;
    u8 filler2DC[0x2F0 - 0x2DC];
    void *objHook;      // reset_obj_hook
    u8 filler2F4[0x2F8 - 0x2F4];
    u8 paused;          // nonzero: the state and the objects don't run
    u8 filler2F9[0x32C - 0x2F9];
    u8 unk32C[0x341 - 0x32C]; // indices of the gParty bytes at 0x8A.. that are set (not 0 or 0xFF)
    u8 unk341;          // how many unk32C holds
    u8 filler342[0x34A - 0x342];
    u8 unk34A[2];       // four bytes per brother, reset by state_prepare_world
    u8 unk34C[2];
    u8 unk34E[2];
    u8 unk350[2];
};
#define WORLD ((struct WorldState *)gWorld)
extern const u8 gFrameAttrTable[];

extern const u8 gTeeheeValleyRodsAndOrbsAnim[];

extern u32 gUnk_03000FFC;
extern u32 gUnk_03000D40;
extern u32 gUnk_03000FC0;
void cpu_set(const void *src, void *dst, u32 ctl);

extern u8 gUnk_0203FFB8[];
extern const u8 gWorldTag[];
extern const u8 gEffectTag[];

extern u8 *gModelCtx;
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();

extern u8 *gParty;

/* Starts a scene: turns on the serial link, puts every world part back at its home position,
   sets the two brothers' motions for their current poses, lists the party slots that are in use
   (unit ids 1..17, not 0xFF) into unk32C, and moves the task on to state_prepare_world. */
void world_begin_scene(u32 *task)
{
    s32 i;
    struct WorldPart *part;
    u8 *hero;
    u8 *slotList;
    u8 *slotFlags;
    s32 listCount;
    s32 slot;

    serial_link_enable();
    for (i = 0; i < 8; i++)
    {
        part = (struct WorldPart *)gWorld->slots[i];
        if (part->unkF6 != 0)
        {
            part->x40 = part->x = part->homeX;
            part->y44 = part->y = part->homeY;
            part->z48 = part->z = part->homeZ;
        }
        part->unk10E = 0;
    }
    if ((u8 *)gWorld->fig[1] != NULL)
    {
        hero = (u8 *)gWorld->fig[1];
        if (hero[0x12B] == 8)
            anim_set_motion_a((struct AnimObj *)hero, 0x180, 200);
        if (hero[0x12C] == 0x16)
            anim_set_motion_b((struct AnimObj *)hero, 0x180, 200);
        gWorld->figMode2C0.bits.bro2Pose = hero[0x12C] == 0xC ? 1 : hero[0x12C] == 0xD ? 2 : 0;
    }
    hero = (u8 *)gWorld->fig[0];
    if (hero[0x12B] == 8)
        anim_set_motion_a((struct AnimObj *)hero, 0x180, 200);
    if (hero[0x12C] == 0x16)
        anim_set_motion_b((struct AnimObj *)hero, 0x180, 200);
    listCount = 0;
    slotList = WORLD->unk32C;
    slotFlags = gParty + 0x8A;
    for (slot = 0; slot < 18; slot++)
    {
        if (slotFlags[slot] != 0xFF && slotFlags[slot] != 0)
        {
            slotList[listCount] = slot;
            listCount++;
        }
    }
    gWorld->count2 = listCount;
    gWorld->unk2BB = 1;
    task[1] = (u32)state_prepare_world;
}

/* State: once the world entry is ready, loads the VRAM tiles, clears the text pointers, resets both
 * brothers' bytes at 0x34A, fills 0x200 bytes of sprite VRAM (0x06017600) with 0x33, sets world mode
 * bits 2 and the current flags, and moves the task on to world_objects_tick. */
void state_prepare_world(u32 *task)
{
    u8 ready;
    s32 bro;

    ready = world_entry_ready();
    if (ready == 0)
    {
        load_vram_tiles(gWorld->slot4);
        set_text_ptrs(0);
        for (bro = 0; bro < 2; bro++)
        {
            gWorld->pick34A[0][bro] = 0xFF;
            gWorld->pick34A[1][bro] = 0xFF;
            gWorld->pick34A[2][bro] = 0xFF;
            gWorld->slot350[bro] = 0x80;
        }
        ((void (*)(u32, void *, u32))gMemRoutines)(0x33333333, (void *)0x06017600, 0x200);
        gWorld->mode.bits.lo2 = 2;
        set_cur_flags_both(1);
        ((struct WorldUnk2D8 *)gWorld->oldEffect)->unkA = ready;
        task[1] = (u32)world_objects_tick; /* the task's state */
    }
}

/* Ends the world's eight objects (WORLD->parts; each holds an actor at +8): runs each one's
   callback once, and takes each one that still has a sprite off the object list, clearing its motion
   (+0xB6..+0xBB), flag bits and callbacks. Then clears the list entries and goes on to
   state_select_target, or to state_wait_free_slots while world byte 4 or 5 is 0. */
void world_objects_tick(u32 *owner)
{
    s32 i;
    u8 *part;
    u8 *parts;
    s32 off;
    u32 zero;
    void (*next)(void);
    void (*callback)(u8 *);

    for (i = 0, zero = 0; i < 8; i++)
    {
        parts = (u8 *)gWorld;
        off = i << 2;
        parts = parts + 0x58; /* WORLD->parts */
        part = *(u8 **)(parts + off);
        callback = *(void (**)(u8 *))(part + 0x70);
        if (callback != 0)
        {
            callback(part + 8);
        }
        /* WorldPart.gfx: the actor has a sprite */
        if (*(void **)(part + 0x10) != 0)
        {
            obj_list_remove((struct SpriteObj *)(part + 8));
            *(u16 *)(part + 0xB6) = zero;
            *(u16 *)(part + 0xB8) = zero;
            *(u16 *)(part + 0xBA) = zero;
            part[0x7E] &= 0x7F;
            ((struct Bit4Bits *)(part + 0x80))->bit4 = 0;
            *(u32 *)(part + 0x74) = zero;
            *(u32 *)(part + 0x70) = zero;
            *(u32 *)(part + 0x5C) = zero;
        }
    }
    clear_list_entries();
    if (gWorld->unk4 == 0 || gWorld->unk5 == 0)
    {
        next = (void (*)(void))state_wait_free_slots;
    }
    else
    {
        next = (void (*)(void))state_select_target;
    }
    owner[1] = (u32)next; /* the owner task's state */
}

u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
/* Picks the next acting figure for the state's turn: among the eight world parts whose ctrl bits (0x7E & 6)
   are 2 or 4 and which are not busy (0x110 bit 7), the one with the highest score (speed at 0x106 times
   0x11C / 256; a part at 0x12C == 0xE scores highest) wins, ties broken at random. The second bro can
   replace the pick depending on bro2Pose. With no candidate, the parts are released and the skip counter
   goes up. Otherwise the figure is marked busy, its turn count goes up and the task starts state_start. */
void state_select_target(u32 *task)
{
    u8 *target;
    s32 bestScore;
    s32 ties;
    s32 luigiBlocked;
    s32 i;
    u8 *cand;
    s32 score;
    s32 ctrl;
    u8 *bro;
    u16 turns;
    u32 zero;

    target = NULL;
    bestScore = 0;
    ties = 0;
    luigiBlocked = 0;
    if (gWorld->figMode2C0.bits.bro2Pose != 0)
    {
        cand = (u8 *)gWorld->fig[0];
        luigiBlocked = 0;
        if ((cand[0x7E] & 6) == 2 && ~(*(u16 *)(cand + 0x11E) & 0x300) != 0
            && (((u8 *)gWorld->fig[1])[0x110] & 0x80) == 0)
        {
            luigiBlocked = 1;
        }
    }
    for (i = 0; i < 8; i++)
    {
        cand = (u8 *)((struct WorldPart *)gWorld->slots[i]);
        ctrl = cand[0x7E] & 6;
        if (ctrl != 2 && ctrl != 4)
            continue;
        if (cand[0x110] & 0x80)
            continue;
        if (*(s16 *)(cand + 0xEC) == -2 && luigiBlocked && (((u8 *)gWorld->fig[0])[0x110] & 0x80) == 0)
            continue;
        if (cand[0x12C] != 0xE)
            score = *(s16 *)(cand + 0x106) * *(u16 *)(cand + 0x11C) / 256;
        else
            score = 0x7FFFFFFF;
        if (score == bestScore)
        {
            ties++;
            if (rand_below(ties, mt19937_next()) == 0)
                goto take;
        }
        if (score > bestScore)
        {
            ties = 1;
        take:
            target = cand;
            bestScore = score;
        }
    }
    if (target == NULL)
    {
        s32 j;

        for (j = 0; j < 8; j++)
        {
            cand = (u8 *)((struct WorldPart *)gWorld->slots[j]);
            if ((cand[0x7E] & 6) != 6)
                cand[0x110] &= 0x7F;
        }
        gWorld->unk2BB++;
        return;
    }
    if (luigiBlocked)
    {
        bro = (u8 *)gWorld->fig[1];
        if ((bro[0x7E] & 6) == 2)
        {
            switch (gWorld->figMode2C0.bits.bro2Pose)
            {
            case 1:
                if (((u8 *)gWorld->fig[0])[0x110] & 0x80)
                    target = bro;
                break;
            case 2:
                if (*(s16 *)(target + 0xEC) == -1)
                    target = bro;
                break;
            }
        }
    }
    if (target[0x12C] == 0x15)
    {
        switch ((u32)rand_below(3, mt19937_next()))
        {
        case 0:
            *(u16 *)(target + 0x11E) &= 0xF3FF;
            break;
        case 1:
            anim_chance_start((struct AnimObj *)target, 200);
            break;
        case 2:
            anim_bit400_step((struct AnimObj *)target, 200);
            break;
        }
        *(u32 *)(target + 0x120) &= 0xFFFC7FFF;
    }
    WORLD->unk7C = (struct WorldUnk7C *)target;
    target[0x110] |= 0x80;
    turns = *(u16 *)(target + 0x10E) + 1;
    zero = 0;
    *(u16 *)(target + 0x10E) = turns;
    task[1] = (u32)state_start;
    spawn_slot_markers();
    *(u16 *)(task + 6) = zero;
    if (*(s16 *)(target + 0xEC) < 0)
    {
        release_slot_objects();
        if (target[0x12C] == 0xB)
            *(u16 *)(task + 6) = 1;
        if (target[0x12B] == 3)
            *(u16 *)(task + 6) |= 2;
    }
}
