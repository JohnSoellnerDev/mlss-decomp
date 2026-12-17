/* World task: its start, init, per-frame ticks and frame hook, plus the owner's wait for its
 * entry. */

#include "global.h"
#include "struct/world_part.h"
#include "battle/battle_display.h"
#include "battle/status_markers.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/sprite_nodes.h"
#include "scene/world_task.h"
#include "script/scene_task.h"
#include "gfx/tile_slots.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "struct/world.h"

extern struct World *gWorld;

extern struct Sys gSys;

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
void mt19937_seed(u32 state, u32 seed);


extern u8 *gMemRoutines;
extern void (*gUnk_03000FE0)(void);
void vcount_store(u8 *out);
void run_task_list(void *list);
void refresh_sprite_display(u8 mode);
struct MapObj;
void destroy_map_obj(struct MapObj *obj, u32 kind);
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
#define WORLD_SYS ((struct WorldSys *)&gSys)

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

/* Starts the battle task (start_battle_block passes its battle parameters): inserts the task,
 * keeps the parameters in gWorkBuf, reseeds the random generator, resets the system's display
 * flags and makes world_init the next frame function. When the parameters' byte 2 isn't set
 * (<= 0), it comes from byte 3 of the battle's 32-byte gTaskPickTable entry, or from
 * gEffectIndexTable when that is unset too. */
struct TaskOwner *effect_start(struct TaskOwner *owner, u32 kind, void *tag, u8 *params)
{
    u8 *sys;
    u8 *flags;
    u8 value;

    task_insert((struct ListNode *)owner, kind, tag);
    owner->type = (void *)gTypeB;
    gWorkBuf = params;
    sys = (u8 *)&gSys;
    mt19937_seed(*(u32 *)(sys + 0x8D0), *(u32 *)(sys + 0x1C)); /* the generator's state buffer */
    *(u16 *)(sys + 0x78) |= 0x3FF;
    flags = sys + 0x79;
    ((struct Flags79Bits *)flags)->mid2 = 0;
    ((struct Flags79Bits *)flags)->bit4 = 0;
    ((struct Flags79Bits *)flags)->bit5 = 0;
    sys[0x44] = 10;
    sys[0x45] = 8;
    gUnk_03000FE0 = world_init;
    if ((s8)params[2] <= 0)
    {
        {
            const u8 *table = gTaskPickTable;

            /* entry of the battle id params[0..1] */
            value = (table + (*(u16 *)params << 5))[3];
        }
        params[2] = value;
        if ((s8)value <= 0)
        {
            value = gEffectIndexTable[*(u16 *)(owner->list + 0x124)];
            params[2] = value;
        }
    }
    return owner;
}

// Ends the world task owner: puts back IRQ 2's callback, releases the world's objects and frees
// what the world holds (task state, map object, menu, display slots, object hook), clears the BG
// scroll shadows, frees the world and the work buffer, resumes the task that started it and
// removes the owner's own task.
void owner_release(u8 *owner, u32 mode)
{
    u8 *sys;
    u16 *scroll;
    u8 *obj;
    struct WorldState *world;

    ((struct TaskOwner *)owner)->type = (void *)gTypeB;
    gSys.keys[1].delay = 10;
    gSys.keys[1].interval = 2;
    if (((u8 *)gWorld) != NULL)
    {
        release_timer_tiles();
        world = WORLD;
        set_irq_callback(2, world->savedIrq2);
        world = WORLD;
        obj = world->objList;
        if (obj != NULL)
        {
            do
            {
                obj_release((struct PoolObj *)obj);
                obj = *(u8 **)obj;
            } while (obj != NULL);
        }
        if ((void *)gWorld->cur != NULL)
            free_task_state((void *)gWorld->cur, 3);
        if (gWorld->focus24C != NULL)
            destroy_map_obj(gWorld->focus24C, 3);
        if ((void *)gWorld->menu248 != NULL)
            menu_obj_free((void *)gWorld->menu248, 3);
        if (gWorld->slot4 != NULL)
            restore_display(gWorld->slot4, 3);
        if (WORLD->objHook != NULL)
            reset_obj_hook(WORLD->objHook, 3);
        scroll = gUnk_02000010;
        *scroll++ = 0;
        *scroll++ = 0;
        *scroll++ = 0;
        *scroll++ = 0;
        *scroll++ = 0;
        *scroll++ = 0;
        *scroll++ = 0;
        *scroll++ = 0;
        heap_free(gWorld);
        gWorld = NULL;
        run_pending_obj_callbacks();
    }
    if (gWorkBuf != NULL)
    {
        heap_free(gWorkBuf);
        gWorkBuf = NULL;
    }
    set_flags_2_3(((struct TaskOwner *)owner)->list);
    sys = (u8 *)&gSys;
    ((struct FlagBit6 *)(sys + 0x79))->b6 = 0;
    task_remove((struct ListNode *)owner, mode);
}

extern u8 gUnk_0203FFB8[];
void task_init_sprites(u32 *task);
extern const u8 gWorldTag[];
extern const u8 gEffectTag[];
/*
 * Creates the world: the WorldState, then its 0x8E5C-byte work buffer. The scene record
 * sitting at the start of the old work buffer is kept as unk2D8 and its header values are
 * copied into the state. The eight parts and the 32-byte aligned tile bank are laid out in the
 * new buffer, the state task (task_init_sprites) and per-frame tick are set, then init_obj_09a8
 * runs and two flag bits are set in gUnk_0203FFB8[0].
 */
void world_init(void)
{
    s32 i;
    struct WorldUnk2D8 *hdr;

    gWorld = heap_alloc_raw(0, 0x3A8, gWorldTag);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, ((u8 *)gWorld), 0x3A8);
    WORLD->unk2D8 = (struct WorldUnk2D8 *)gWorkBuf;
    gWorkBuf = heap_alloc_raw(1, 0x8E5C, gEffectTag);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gWorkBuf, 0x8E5C);
    ((struct WorldUnk2D8 *)gWorld->oldEffect)->unk6 = 0xFFFE;
    gWorld->tileBank = (u8 *)((u32)(gWorkBuf + 0x548F) & ~0x1F);
    for (i = 0; i < 8; i++)
        WORLD->parts[i] = (struct WorldPart *)(gWorkBuf + i * 0x130);
    WORLD->state = task_init_sprites;
    gUnk_03000FE0 = world_tick;
    hdr = (struct WorldUnk2D8 *)gWorld->oldEffect;
    gWorld->unk2B6 = hdr->unk0;
    gWorld->unk2B9 = hdr->unk5_2;
    gWorld->unk2B8 = hdr->unk2;
    gWorld->unk2BA = hdr->unk4;
    gWorld->status.bits.bit0 = hdr->unk5_4;
    init_obj_09a8(0x400, 0, 0, 0xAA);
    gUnk_0203FFB8[0] |= 1;
    gUnk_0203FFB8[0] |= 2;
}

extern u8 *gModelCtx;
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();
void sync_obj_impulse(void *mapObj);
void update_active_objs(void);
// One frame of the running world: reads the keys (buzzing for blocked ones), waits out a display hold,
// runs the task lists, draws the sprites and models into OAM and, unless paused, runs the world's
// state function and objects. Once the state function is NULL the world ends and the frame
// function is cleared.
void world_main_frame(void)
{
    u8 vcount;
    u8 *node;

    vcount_store(&vcount);
    poll_keys();
    WORLD_SYS->busy79 = 1;
    if (gSys.keys[0].pressed & gWorld->unk2B4)
        set_slot_value(SE_KEY_BLOCKED, -1);
    if ((gWorld->flags2C1.byte & 8) == 0 && (gSys.keys[0].pressed & (KEY_START | KEY_SELECT)))
        set_slot_value(SE_KEY_BLOCKED, -1);
    ((u8 *)gWorld)[7] |= 0x1F; // WORLD->unk7, written as a byte so it matches
    if (gSys.palMask != 0 && gWorld->holdTimer != 0)
    {
        gWorld->holdTimer--;
        if (gWorld->holdTimer == 0)
            gSys.oamHold = 0;
        else if (gSys.oamHold)
            return;
    }
    if (gWorld->focus24C != NULL)
        sync_obj_impulse(gWorld->focus24C);
    if (gWorld->slot4 != NULL)
        free_slot_blocks(gWorld->slot4);
    sprite_frame_update();
    run_task_list(&WORLD->taskLists[0]);
    update_sprite_list();
    obj_list_pass_0a8c();
    run_task_list(&WORLD->taskLists[1]);
    run_task_list(&gWorld->taskList);
    draw_sprite_nodes();
    if (gModelCtx[2] != 0)
        gUnk_03000D48(*(u32 *)(gModelCtx + 0x3C), *(u32 *)(gModelCtx + 0x38));
    oam_link_slot_entries();
    update_world_objects();
    if (gModelCtx[2] != 0)
    {
        // Unlink the model while its parts are emitted, then link it back.
        node = *(u8 **)(*(u8 **)(gModelCtx + 0x38) + 0xC);
        *(u32 *)(node + 0x10) = 0;
        WORLD_SYS->oamCur = gUnk_03000D4C(((struct ObjListRoot *)gUnk_0203FFB8)->head3C, WORLD_SYS->oamCur);
        *(u32 *)(node + 0x10) = *(u32 *)(gModelCtx + 0x38);
    }
    WORLD_SYS->oamCur = emit_active_parts_oam(WORLD_SYS->oamCur);
    update_obj_list();
    update_slot_sprites();
    if (gWorld->flag2F8 == 0)
    {
        struct WorldPart **parts;
        u16 scale;
        u32 bit;

        bit = gSys.keys[1].pressed & 1;
        gWorld->status.bits.keyBit0 = bit;
        gWorld->status.bits.keyBit1 = (gSys.keys[1].pressed >> 1) & 1;
        if (((struct WorldUnk7C *)gWorld->active)->unkEC == -2)
        {
            u32 tmp = gWorld->status.bits.keyBit0;

            gWorld->status.bits.keyBit0 = gWorld->status.bits.keyBit1;
            gWorld->status.bits.keyBit1 = tmp;
        }
        // Every object's sprite back to full size.
        parts = WORLD->parts;
        scale = 0x100;
        if (parts[0] != NULL && parts[0]->gfx != NULL)
            parts[0]->gfx->scale = scale;
        if (parts[1] != NULL && parts[1]->gfx != NULL)
            parts[1]->gfx->scale = scale;
        if (parts[2] != NULL && parts[2]->gfx != NULL)
            parts[2]->gfx->scale = scale;
        if (parts[3] != NULL && parts[3]->gfx != NULL)
            parts[3]->gfx->scale = scale;
        if (parts[4] != NULL && parts[4]->gfx != NULL)
            parts[4]->gfx->scale = scale;
        if (parts[5] != NULL && parts[5]->gfx != NULL)
            parts[5]->gfx->scale = scale;
        if (parts[6] != NULL && parts[6]->gfx != NULL)
            parts[6]->gfx->scale = scale;
        if (parts[7] != NULL && parts[7]->gfx != NULL)
            parts[7]->gfx->scale = scale;
        WORLD->state(&gWorld->stateTask);
        update_active_objs();
        gWorld->word2B0++;
    }
    run_task_list(&gWorld->list4C);
    refresh_sprite_display(vcount);
    if (WORLD->state == NULL)
    {
        set_irq_callback(3, 0);
        gUnk_03000FE0 = 0;
    }
}

/* One frame of the world: runs the world's state on its object, runs its task list and refreshes the
 * sprites; once the flag at 0x24C is set, the frame hook switches to world_main_frame. */
void world_tick(void)
{
    u8 vcount;
    u8 *world;
    u8 *stateObj;
    void (*state)(u8 *);

    vcount_store(&vcount);
    world = (u8 *)gWorld;
    stateObj = world + 0x20;
    state = *(void (**)(u8 *))(world + 0x24);
    state(stateObj);
    run_task_list(((u8 *)gWorld) + 0x4C);
    refresh_sprite_display(vcount);
    if (*(u32 *)&gWorld->focus24C != 0)
    {
        gUnk_03000FE0 = world_main_frame;
    }
}

/* Frame hook of the world (gUnk_03000FE0, the callback world_init, world_tick or world_main_frame sets).
 * Runs the current hook; when the hook has cleared itself (set to 0), releases the owner, if any, with mode 3. */
void world_run_callback(u8 *owner)
{
    gUnk_03000FE0();
    if (gUnk_03000FE0 == 0)
    {
        if (owner != 0)
        {
            owner_release(owner, 3);
        }
    }
}

/* Once the world entry is no longer ready, sets slot 1's target from the world's entry record: its level
 * if positive, the default 0xA when the level is -1 or the entry type calls for it, otherwise resets the
 * slot. Then clears the owner's wait counter. */
void owner_wait_entry(u8 *owner)
{
    u8 *entryRec;
    u8 entryType;
    s32 level;

    if ((u8)world_entry_ready() == 0)
    {
        entryRec = (u8 *)gWorld->oldEffect;
        entryType = entryRec[3];
        level = ((s8 *)entryRec)[3];
        if (level > 0)
        {
            set_slot_target(1, level, -1);
        }
        else if (level == -1 || ((u8)(entryType + 3) <= 1 && sys_table_898(1) != 0xA))
        {
            set_slot_target(1, 0xA, -1);
        }
        else
        {
            entryRec = (u8 *)gWorld->oldEffect;
            if (((s8 *)entryRec)[3] == 0)
            {
                slot_reset(1);
            }
        }
        *(u32 *)(owner + 4) = 0;
    }
}
