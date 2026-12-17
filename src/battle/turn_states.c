/* Battle turn state machine: choosing the acting bro, joint moves, hero select and the hero
 * menu. */

#include "global.h"
#include "struct/bit4_bits.h"
#include "struct/world_part.h"
#include "struct/world.h"
#include "struct/state_owner.h"
#include "struct/status_row.h"
#include "struct/sys.h"
#include "struct/byte_bits.h"
#include "struct/sys_keys.h"
#include "struct/menu_owner.h"
#include "struct/sprite_ref.h"
#include "struct/fig.h"
#include "struct/world_obj.h"
#include "battle/battle_display.h"
#include "battle/battle_end.h"
#include "battle/turn_states.h"
#include "effect/particle_points.h"
#include "menu/result_screen.h"
#include "script/slot_values.h"
#include "gfx/tile_slots.h"
#include "system/agb_main.h"
#include "gfx/sprite_objects.h"
#include "ram_routines.h"
#include "battle/partner_contact.h"
#include "gfx/model_parts.h"
#include "text/text_window.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"

extern struct World *gWorld;


extern u8 *gMemRoutines;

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

extern struct Sys gSys;

struct FigWorld
{
    u8 filler0[0xB];
    u8 unkB;
    u8 flags0C;
    u8 filler0D[0x40 - 0xD];
    u32 unk40;
    u8 filler44[0x58 - 0x44];
    u8 *list[8];
    u8 filler78[0x7C - 0x78];
    u8 *cur;
    u8 *fig[2];
    u8 filler88[0x2C0 - 0x88];
    u8 flags2C0;
    u8 filler2C1;
    s8 scroll[3];          /* first list entry shown, per list kind */
    s8 cursorRow[3];       /* cursor row in the 5 shown, per list kind */
    s8 savedScroll[2][3];  /* scroll[] of each hero's last turn */
    s8 savedRow[2][3];     /* cursorRow[] of each hero's last turn */
    u8 filler2D4[0x314 - 0x2D4];
    u16 unk314;
    u16 unk316;
    u32 tierBits;
    u8 status31C[0x320 - 0x31C];
    u8 list0[3];           /* entries of list kind 0 */
    u8 list1[0x32C - 0x323];
    u8 list2[0x33E - 0x32C];
    u8 unk33E;
    u8 count[3];           /* entries in each list */
    u8 unk342;
    u8 sel[3];             /* selected entry (low 7 bits), per list kind */
    u8 filler346[0x349 - 0x346];
    u8 unk349;
    u8 pick0[2];           /* each hero's last pick in list 0 */
    u8 pick1[2];
    u8 pick2[2];
    u8 unk350[2];
    u8 unk352;
    u8 filler353[0x3A5 - 0x353];
    u8 unk3A5;
};

struct FigPart
{
    u8 filler0[8];
    u8 *unk8;
    u8 filler0C[4];
    u32 unk10;
    u32 unk14;
    u32 unk18;
    u8 filler1C[0x28 - 0x1C];
    u8 *unk28;
};

struct FigBits
{
    u8 mode : 2;
    u8 bit2 : 1;
} __attribute__((packed));

struct ObjFlags122
{
    u8 filler0[0x122];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

// A battler's status bits at 0x11E and the 3-bit countdowns after them (named by their bit in the
// word at 0x120) that clear them, one step per turn (state_update_bits).
struct ObjTimers
{
    u8 filler0[0x10A];
    u16 unk10A;         // a multiplier (0x100 = 1.0) that status bits 2-3 change
    u16 unk10C;         // the same for status bits 4-5
    u8 filler10E[0x11C - 0x10E];
    u16 unk11C;         // the same for status bits 6-7
    u16 status;         // bits 0-1: can't act (state_wait_menu wobbles it), 2-3, 4-5, 6-7: see above,
                        // 8-9: timed by timer12 (state_start); with them set the turn goes to
                        // state_select_target, 12-15: cleared by timer18
    u8 timer0 : 3;      // status bit 0
    u8 timer3 : 3;      // status bits 2-3
    u16 timer6 : 3;     // status bits 4-5
    u8 timer9 : 3;      // status bits 6-7
    u8 timer12 : 3;     // status bits 8-9
    u32 timer15 : 3;    // an animation mode, ended by anim_end_mode
    u8 timer18 : 3;     // status bits 12-15
    u8 bit21 : 1;
    u8 hi22 : 2;
};

struct ObjMode7E
{
    u8 filler0[0x7E];
    u8 lo : 1;
    u8 mode : 2;
    u8 hi : 5;
};

struct ObjFlags7F
{
    u8 filler0[0x7F];
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 hi4 : 4;
};

struct ObjFlags11
{
    u8 filler0[0x11];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 hi : 1;
};

// HeroData.slot (Battler.slot) of the brothers
#define SLOT_HERO_A -1
#define SLOT_HERO_B -2

// First sprite image of each bro's battle set (sprite_set_action's arg); hero B's is 0x2F further on.
#define IMAGES_HERO_A 0x2039
#define IMAGES_HERO_B 0x2068

// One of the bros in battle (World.fig[]). Its sprite body (a FigPart, the object the slot_*
// functions move) starts at +8; positions are 24.8 fixed point.
struct Battler
{
    u8 filler0[8];
    struct FigPart body;
    u8 filler34[0x40 - 0x34];
    s32 posX;           // body + 0x38
    s32 posY;
    u8 filler48[0x7E - 0x48];
    u8 lo7E : 1;
    u8 mode : 2;        // 1: standing on the field (struct ObjMode7E)
    u8 hi7E : 5;
    u8 filler7F[0x8C - 0x7F];
    s32 destX;          // where slot_set_vec sends it
    u8 filler90[0x9C - 0x90];
    s32 speed;
    u8 fillerA0[0xD8 - 0xA0];
    s32 homeX;          // its place in the battle line
    u8 fillerDC[0xEC - 0xDC];
    s16 slot;           // SLOT_HERO_A or SLOT_HERO_B
    u8 fillerEE[0xF4 - 0xEE];
    u8 slotIndex;       // its index for the slot_* functions
    u8 fillerF5;
    u16 hp;
    s16 maxHp;
    u8 fillerFA[0xFC - 0xFA];
    u16 bp;
    s16 maxBp;
    u8 filler100[0x11E - 0x100];
    u16 status;         // see struct ObjTimers
};

// A Battler's sprite body (Battler.body) with the position fields that follow it.
struct BattlerBody
{
    struct FigPart part;
    u8 filler2C[0x38 - 0x2C];
    s32 x;              // Battler.posX
    s32 y;              // Battler.posY
};

struct ObjMode12
{
    u8 filler0[0x12];
    u8 lo : 1;
    u8 mode : 2;
    u8 hi : 5;
};

struct FigObj
{
    u8 filler0[4];
    u32 unk4;
    u32 unk8;
    u8 filler0C[0x10 - 0xC];
    u16 unk10;
};

extern u8 *gWorkBuf;
extern u16 gGlyphIndexTable[];
extern u32 gMapTable[];
extern u8 gUnk_02000440[];
struct SpriteObj;
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, s32 flags);
u32 is_state_busy(void);
void sprite_load_active_tables(void);
void draw_obj_pose(struct SpriteObj *obj);
struct Task;
struct Task *popup_digit_spawn(u32 digit, s32 x, s32 y, s32 z, u32 flag);
void noop_stub_080826AC(void);
void slot_set_vec(s32 idx, s32 x, s32 y, s32 z, s32 flag);
void slot_set_timer(s16 index, u32 timer);
void slot_start_motion(s16 index, u8 refresh_ring);

/* Starts the active bro's turn: the turn goes on to state_ready_check when owner->unk18 is set, else to
   state_wait_menu. Status bits 8-9 (0x100, 0x200) count down in timer12; when it runs out, bit 8 is
   lifted by anim_bit100_release, or for bit 9 the bro is put back on the ground with action 5 and the
   bits are cleared. That turn first runs the follow-up (state_call_saved_if_flag /
   state_call_active_callback) and keeps the chosen state as the saved one (gWorkBuf + 0x8E58). */
void state_start(struct StateOwner *owner)
{
    u8 *battler;
    u16 *status;
    u32 next;
    s32 kind;

    battler = gWorld->active;
    sprite_load_active_tables();
    kind = owner->unk18;
    next = (u32)state_wait_menu;
    if (kind != 0)
        next = (u32)state_ready_check;
    owner->callback = next;
    ((struct ObjFlags122 *)battler)->bit5 = 0;
    status = &((struct ObjTimers *)battler)->status;
    if (*status & 0x100)
    {
        u32 left = ((struct ObjTimers *)battler)->timer12 - 1;

        ((struct ObjTimers *)battler)->timer12 = left;
        if ((left & 7) == 0)
        {
            anim_bit100_release((struct AnimObj *)battler);
            *(u32 *)(gWorkBuf + 0x8E58) = owner->callback;
            owner->callback = (u32)state_call_saved_if_flag;
        }
    }
    else if (*status & 0x200)
    {
        u32 left = ((struct ObjTimers *)battler)->timer12 - 1;

        ((struct ObjTimers *)battler)->timer12 = left;
        if ((left & 7) == 0)
        {
            place_and_start_action5((struct Actor *)(battler + 8), 0x10, 0x500);
            *(u32 *)(gWorkBuf + 0x8E58) = owner->callback;
            owner->callback = (u32)state_call_active_callback;
            *status &= 0xFCFF;
        }
    }
}

/* Battle state after the bros' turn starts with a joint move pending (a bro's turn, slot < 0, and
   flags0C bit 7). When neither bro is under status bit 8, the joint move starts (figure_pair_begin),
   keeping this state as the saved one; otherwise the turn goes on to state_select_by_status, with
   state_wait_menu as the saved state. */
void state_ready_check(struct StateOwner *owner)
{
    struct FigWorld *world;
    u16 *statusA;
    u16 *statusB;
    void (*fn)(struct StateOwner *);

    world = (struct FigWorld *)gWorld;
    if (((struct Battler *)world->cur)->slot < 0 && (world->flags0C & 0x80))
    {
        statusA = &((struct Battler *)world->fig[0])->status;
        statusB = &((struct Battler *)world->fig[1])->status;
        if (((*statusA | *statusB) & 0x100) == 0)
        {
            *(u32 *)(gWorkBuf + 0x8E58) = owner->callback;
            owner->callback = (u32)figure_pair_begin;
            return;
        }
    }
    owner->unk12 = 2;
    owner->unk14 = 2;
    fn = (void (*)(struct StateOwner *))state_select_by_status;
    owner->callback = (u32)fn;
    *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_wait_menu;
    fn(owner);
}

/* Heals the active bro after its effect (state_place_sprite_at_obj): owner->unk18 bit 0 adds owner->unk12 HP,
 * bit 1 adds owner->unk14 BP, each shown as popup digits and capped at the maximum. */
void state_move(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct Battler *bro;
    struct BattlerBody *body;
    s32 kind;

    world = (struct FigWorld *)gWorld;
    if (world->unk40 != 0)
        return;
    bro = (struct Battler *)world->cur;
    body = (struct BattlerBody *)&bro->body;
    kind = owner->unk18;
    switch (kind)
    {
    case 1:
        popup_digit_spawn((s16)owner->unk12, body->x / 0x100, body->y / 0x100, signed_byte_e4((struct PartObj *)bro), kind);
        break;
    case 2:
        popup_digit_spawn((s16)owner->unk14, body->x / 0x100, body->y / 0x100, signed_byte_e4((struct PartObj *)bro), 1);
        break;
    case 3:
        popup_digit_spawn((s16)owner->unk12, body->x / 0x100 + 0xC, body->y / 0x100 + 4, signed_byte_e4((struct PartObj *)bro), 1);
        popup_digit_spawn((s16)owner->unk14, body->x / 0x100 - 0xC, body->y / 0x100 - 4, signed_byte_e4((struct PartObj *)bro), 1);
        break;
    }
    if (owner->unk18 & 1)
    {
        bro->hp += owner->unk12;
        if ((s16)bro->hp > bro->maxHp)
            bro->hp = bro->maxHp;
    }
    if (owner->unk18 & 2)
    {
        bro->bp += owner->unk14;
        if ((s16)bro->bp > bro->maxBp)
            bro->bp = bro->maxBp;
    }
    owner->callback = (u32)state_restore_saved_when_flag;
}

/* Battle state before the active battler picks an action. A bro's turn (slot < 0) with a joint move
   pending (flags0C bit 7) and neither bro under status bit 8 starts the joint move
   (figure_pair_begin, keeping this state as the saved one). Otherwise a battler that can't act
   (status bits 0-1) and has more than this turn of it left (timer0 != 1) wobbles in place and the
   turn goes to state_obj_wait_then_select; else on to state_update_bits. */
void state_wait_menu(struct StateOwner *owner)
{
    struct FigWorld *world;
    u8 *battler;
    u16 *statusA;
    u16 *statusB;

    world = (struct FigWorld *)gWorld;
    battler = world->cur;
    if (((struct Battler *)battler)->slot < 0 && (world->flags0C & 0x80))
    {
        statusA = &((struct Battler *)world->fig[0])->status;
        statusB = &((struct Battler *)world->fig[1])->status;
        if (((*statusA | *statusB) & 0x100) == 0)
        {
            *(u32 *)(gWorkBuf + 0x8E58) = owner->callback;
            owner->callback = (u32)figure_pair_begin;
            return;
        }
    }
    sprite_load_active_tables();
    /* status bits 0-1, and the low byte of the countdown word after it (timer0) */
    if ((((struct Battler *)battler)->status & 3) != 0 && (*(u8 *)(battler + 0x120) & 7) != 1)
    {
        battler += 8;
        hero_random_offset((struct PartnerObj *)battler);
        draw_obj_pose((struct SpriteObj *)battler);
        owner->callback = (u32)state_obj_wait_then_select;
        return;
    }
    owner->callback = (u32)state_update_bits;
}

/* Battle state at the start of the current battler's turn: picks the next state (state_camera, or
   state_message when flags2C0 is 1, flags0C bit 7 is clear and neither hero has status bits 8-9),
   then counts down the battler's status timers. A stat timer that runs out clears its status bits
   and resets its multiplier to 0x100; when the bit-0 status runs out the animation stops and,
   unless bits 8-9 are set, the chosen state runs after state_call_saved_if_flag. With status bits
   8-9 set the turn goes to state_select_target. */
void state_update_bits(struct StateOwner *owner)
{
    struct FigWorld *world;
    u8 *battler;

    world = (struct FigWorld *)gWorld;
    battler = world->cur;
    if ((world->flags2C0 & 3) != 1 || (world->flags0C & 0x80) || ((*(u16 *)(world->fig[0] + 0x11E) | *(u16 *)(world->fig[1] + 0x11E)) & 0x300))
        owner->callback = (u32)state_camera;
    else
        owner->callback = (u32)state_message;

    if (((struct ObjTimers *)battler)->timer18)
    {
        u32 left = ((struct ObjTimers *)battler)->timer18 - 1;

        ((struct ObjTimers *)battler)->timer18 = left;
        if ((left & 7) == 0)
            ((struct ObjTimers *)battler)->status &= 0xFFF;
    }
    if (((struct ObjTimers *)battler)->status & 0xC)
    {
        u32 left = ((struct ObjTimers *)battler)->timer3 - 1;

        ((struct ObjTimers *)battler)->timer3 = left;
        if ((left & 7) == 0)
        {
            ((struct ObjTimers *)battler)->status &= 0xFFF3;
            ((struct ObjTimers *)battler)->unk10A = 0x100;
        }
    }
    if (((struct ObjTimers *)battler)->status & 0x30)
    {
        u32 left = ((struct ObjTimers *)battler)->timer6 - 1;

        ((struct ObjTimers *)battler)->timer6 = left;
        if ((left & 7) == 0)
        {
            ((struct ObjTimers *)battler)->status &= 0xFFCF;
            ((struct ObjTimers *)battler)->unk10C = 0x100;
        }
    }
    if (((struct ObjTimers *)battler)->status & 0xC0)
    {
        u32 left = ((struct ObjTimers *)battler)->timer9 - 1;

        ((struct ObjTimers *)battler)->timer9 = left;
        if ((left & 7) == 0)
        {
            ((struct ObjTimers *)battler)->status &= 0xFF3F;
            ((struct ObjTimers *)battler)->unk11C = 0x100;
        }
    }
    if (((struct ObjTimers *)battler)->status & 1)
    {
        u32 left = ((struct ObjTimers *)battler)->timer0 - 1;

        ((struct ObjTimers *)battler)->timer0 = left;
        if ((left & 7) == 0)
        {
            if ((((struct ObjTimers *)battler)->status & 0x300) == 0)
            {
                // Run the chosen state after state_call_saved_if_flag.
                *(u32 *)(gWorkBuf + 0x8E58) = owner->callback;
                owner->callback = (u32)state_call_saved_if_flag;
                ((struct ObjFlags122 *)battler)->bit5 = 0;
            }
            else
            {
                ((struct ObjFlags122 *)battler)->bit5 = 1;
            }
            anim_stop_mode((struct AnimObj *)battler);
        }
    }
    if (*(u32 *)(battler + 0x120) & 0x38000) // timer15
    {
        u32 left = ((struct ObjTimers *)battler)->timer15 - 1;

        ((struct ObjTimers *)battler)->timer15 = left;
        if ((left & 7) == 0)
        {
            ((struct ObjTimers *)battler)->timer15 = 1;
            anim_end_mode((struct AnimObj *)battler);
        }
    }
    if (((struct ObjTimers *)battler)->status & 0x300)
        owner->callback = (u32)state_select_target;
}

/*
 * Battle state after the turn's status update (state_update_bits); waits while a state is busy.
 * When the current battler is in mode 2 and has something pending at +0xE8, the brothers standing
 * on the field get their +0x74 cleared, flags2C0 bit 4 is cleared, bit 6 of +0x122 is cleared on
 * all 8 battlers in the list, flags2C0 bit 3 is set and the turn goes to state_menu_open_active
 * (also kept as the saved state); with nothing pending it goes to world_objects_tick. In any other
 * mode the sprites are refreshed and state_select_targets runs right away.
 */
void state_camera(struct StateOwner *owner)
{
    u8 *battler;
    u8 *bro1;
    u8 *bro2;
    u32 busy;
    s32 mask;
    s32 off;
    void (*next)(struct StateOwner *);

    battler = gWorld->active;
    busy = (u8)is_state_busy();
    if (busy != 0)
        return;
    if (((struct ObjMode7E *)battler)->mode == 2)
    {
        if (*(u32 *)(battler + 0xE8) != 0)
        {
            bro1 = (u8 *)gWorld->fig[0];
            bro2 = (u8 *)gWorld->fig[1];
            if (bro1 != 0 && ((struct ObjMode7E *)bro1)->mode == 1)
                *(u32 *)(bro1 + 0x74) = busy; /* 0 */
            if (bro2 != 0 && ((struct ObjMode7E *)bro2)->mode == 1)
                *(u32 *)(bro2 + 0x74) = 0;
            gWorld->figMode2C0.bits.spawned = 0;
            noop_stub_080826AC();
            /* the saved state, run by state_call_saved_if_flag and the like */
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_menu_open_active;
            owner->callback = (u32)state_menu_open_active;
            off = 0x122;
            mask = ~0x40;
            *((u8 *)gWorld->slots[0] + off) &= mask;
            *((u8 *)gWorld->slots[1] + off) &= mask;
            *((u8 *)gWorld->slots[2] + off) &= mask;
            *((u8 *)gWorld->slots[3] + off) &= mask;
            *((u8 *)gWorld->slots[4] + off) &= mask;
            *((u8 *)gWorld->slots[5] + off) &= mask;
            *((u8 *)gWorld->slots[HERO_SLOT_A] + off) &= mask;
            *((u8 *)gWorld->slots[HERO_SLOT_B] + off) &= mask;
            gWorld->figMode2C0.bits.bit3 = 1;
        }
        else
        {
            owner->callback = (u32)world_objects_tick;
        }
    }
    else
    {
        refresh_sprite_state();
        next = (void (*)(struct StateOwner *))state_select_targets;
        owner->callback = (u32)next;
        next(owner);
    }
}

/* Message state: once nothing is busy and unkB bit 2 is clear, plays the message sound (3, or 0x15 when flags2C0
   bit 2 is clear), shows the message text (0x2039 or 0x2068 by the same bit) on the figure part that isn't the
   active one, sets that figure to mode 2 and hands the owner to state_fig_active_call. */
void state_message(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct FigPart *figPart;
    u32 msgText;
    u32 sound;

    if ((u8)is_state_busy())
        return;
    if (gWorld->flags0B.byte & 4)
        return;
    sound = (gWorld->figMode2C0.byte & 4) ? 3 : 0x15;
    set_slot_value(sound, -1);
    world = (struct FigWorld *)gWorld;
    figPart = (struct FigPart *)(world->fig[1 ^ ((struct FigBits *)&world->flags2C0)->bit2] + 8);
    msgText = (world->flags2C0 & 4) ? 0x2039 : 0x2068;
    sprite_set_action((struct SpriteObj *)figPart, 2, msgText, 0);
    gWorld->figMode2C0.bits.mode = 2;
    owner->callback = (u32)state_fig_active_call;
}

/* Unless gWorld->unkB bit 2 is set: frees the slot objects, then the bro who isn't taking the turn
   (hero A when flags2C0 bit 2 says hero B's turn, else hero B) plays action 3 with its images and
   jumps to its screen spot (0x28, 0x7C) or (0x36, 0x5C) with step 0x400 and offsets 0x20. The state
   goes on to state_show_figs (run once right away), which waits for it to land; sound 0x2B plays
   (set_slot_value). */
void state_setup_menu(struct StateOwner *owner)
{
    struct FigWorld *world;
    u8 *body;
    u32 dest_x;
    u32 dest_y;
    u32 images;
    void (*next)(struct StateOwner *);

    if (gWorld->flags0B.byte & 4)
        return;
    release_slot_objects();
    world = (struct FigWorld *)gWorld;
    if (world->flags2C0 & 4)
    {
        body = world->fig[0] + 8;
        dest_x = 0x28;
        dest_y = 0x7C;
        images = IMAGES_HERO_A;
    }
    else
    {
        body = world->fig[1] + 8;
        dest_x = 0x36;
        dest_y = 0x5C;
        images = IMAGES_HERO_B;
    }
    sprite_set_action((struct SpriteObj *)body, 3, images, 0);
    place_targets((struct Actor *)body, dest_x, dest_y, 0, 0x100);
    set_step_and_offsets((struct Actor *)body, 0x400, 0x20);
    next = (void (*)(struct StateOwner *))state_show_figs;
    owner->callback = (u32)next;
    next(owner);
    set_slot_value(0x2B, -1);
}


/* Waits for the other bro (fig[1 ^ flags2C0 bit 2]) to finish its animation. Meanwhile, while its
   sprite asks for it (+0x23), it is drawn one layer over the active bro (Battler +0x7D). Once the
   animation has ended (sprite +0x12 bit 3): flags0C bit 7 is set, both bros start their next
   animation (the second bro's set is 0x2F further on), the other bro's position becomes its home
   (its data's +0xD8 x/y/h) and the state goes back to the saved one (unk8). */
void figure_sync_step(struct FigObj *obj)
{
    struct FigWorld *world;
    struct FigPart *part_other;
    struct FigPart *part_active;
    u8 *fig_other;
    u8 *fig_active;
    s32 second_bro;
    u32 anim;
    u32 order;
    u32 home_x;
    u32 home_y;
    u32 home_h;

    world = (struct FigWorld *)gWorld;
    fig_other = world->fig[1 ^ ((struct FigBits *)&world->flags2C0)->bit2];
    part_other = (struct FigPart *)(fig_other + 8);
    fig_active = world->fig[((struct FigBits *)&world->flags2C0)->bit2];
    part_active = (struct FigPart *)(fig_active + 8);
    if (part_other->unk8[0x23] != 0)
    {
        order = fig_active[0x7D] + 1;
        fig_other[0x7D] = order;
    }
    if (part_other->unk8[0x12] & 8)
    {
        {
            s32 flags = gWorld->flagsC.byte;
            flags |= 0x80;
            gWorld->flagsC.byte = flags;
        }
        second_bro = gWorld->figMode2C0.byte & 4;
        anim = 0x2069;
        if (second_bro)
            anim -= 0x2F;
        sprite_set_action((struct SpriteObj *)part_other, 0, anim, 0);
        second_bro = gWorld->figMode2C0.byte & 4;
        anim = 0x203B;
        if (second_bro)
            anim += 0x2F;
        sprite_set_action((struct SpriteObj *)part_active, 0, anim, 0);
        home_x = (u32)part_other->unk28 + 0xD8;
        *(u32 *)home_x = part_other->unk10;
        home_y = home_x + 4;
        *(u32 *)home_y = part_other->unk14;
        home_h = home_y + 4;
        *(u32 *)home_h = part_other->unk18;
        obj->unk4 = obj->unk8;
    }
}

/* Starts the bros' joint move: clears flags0C bit 7, plays mode 5 on the other bro and mode 10 on the
   active one, each with its own image (hero A's images start at 0x2039, hero B's 0x2F further on),
   sets both sprites' +0x12 mode to 1, moves the active bro 22 px back (x is 24.8 fixed point) and
   goes on to figure_pair_place. */
void figure_pair_begin(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct FigPart *part_other;
    struct FigPart *part_active;
    u8 *sprite_other;
    u8 *sprite_active;
    u32 image;
    s32 hero_b_active;

    world = (struct FigWorld *)gWorld;
    part_other = (struct FigPart *)(world->fig[1 ^ ((struct FigBits *)&world->flags2C0)->bit2] + 8);
    part_active = (struct FigPart *)(world->fig[((struct FigBits *)&world->flags2C0)->bit2] + 8);
    world->flags0C &= 0x7F;
    hero_b_active = gWorld->figMode2C0.byte & 4;
    image = 0x2068;
    if (hero_b_active)
        image -= 0x2F;
    sprite_set_action((struct SpriteObj *)part_other, 5, image, 0);
    hero_b_active = gWorld->figMode2C0.byte & 4;
    image = 0x2039;
    if (hero_b_active)
        image += 0x2F;
    sprite_set_action((struct SpriteObj *)part_active, 0xA, image, 0);
    sprite_other = part_other->unk8;
    sprite_active = part_active->unk8;
    ((struct ObjMode12 *)sprite_active)->mode = 1;
    ((struct ObjMode12 *)sprite_other)->mode = 1;
    part_active->unk10 -= 0x1600;
    owner->callback = (u32)figure_pair_place;
}

/* Once the other bro's animation has ended (sprite +0x12 bit 3): the other bro plays mode 6 and the
   active one mode 1, the other bro jumps to screen spot (0x28, 0x7C), or (0x36, 0x5C) when hero B is
   the active one, with step 0x400 and offsets 0x20, the state goes on to figure_pair_step (run once
   right away) and sound 0x2B plays. */
void figure_pair_place(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct FigPart *part_other;
    struct FigPart *part_active;
    u32 dest_x;
    u32 dest_y;
    u8 hero_b_active;
    void (*next)(struct StateOwner *);

    world = (struct FigWorld *)gWorld;
    part_other = (struct FigPart *)(world->fig[1 ^ ((struct FigBits *)&world->flags2C0)->bit2] + 8);
    if (part_other->unk8[0x12] & 8)
    {
        part_active = (struct FigPart *)(world->fig[((struct FigBits *)&world->flags2C0)->bit2] + 8);
        sprite_set_action((struct SpriteObj *)part_other, 6, 0, 0);
        sprite_set_action((struct SpriteObj *)part_active, 1, 0, 0);
        hero_b_active = gWorld->figMode2C0.byte & 4;
        dest_x = 0x28;
        if (hero_b_active != 0)
            dest_x = 0x36;
        dest_y = 0x7C;
        if (hero_b_active != 0)
            dest_y = 0x5C;
        place_targets((struct Actor *)part_other, dest_x, dest_y, 0, 0x100);
        set_step_and_offsets((struct Actor *)part_other, 0x400, 0x20);
        next = (void (*)(struct StateOwner *))figure_pair_step;
        owner->callback = (u32)next;
        next(owner);
        set_slot_value(0x2B, -1); /* plays sound 0x2B */
    }
}

/*
 * Steps the bro whose turn it is (chosen by bit 2 of flags2C0, the other one is the next to act).
 * When its motion is done it stops, copies its position into the part's target block, marks the
 * pair as finished (mode 2) and sets obj's timer to 10.
 */
void figure_pair_step(struct FigObj *obj)
{
    struct FigWorld *world;
    struct FigPart *part;
    u32 dst;
    u32 dstY;
    u32 dstH;
    u32 active;
    u32 bit2;

    world = (struct FigWorld *)gWorld;
    bit2 = ((u32)world->flags2C0 << 29) >> 31;
    active = 1;
    active ^= bit2;
    part = (struct FigPart *)(world->fig[active] + 8);
    if (!step_motion((struct Actor *)part))
    {
        sprite_set_action((struct SpriteObj *)part, 0, -1, 0);
        dst = (u32)part->unk28 + 0xD8;
        *(u32 *)dst = part->unk10;
        dstY = dst + 4;
        *(u32 *)dstY = part->unk14;
        dstH = dstY + 4;
        *(u32 *)dstH = part->unk18;
        gWorld->figMode2C0.bits.mode = 2;
        obj->unk4 = *(u32 *)(gWorkBuf + 0x8E58);
        obj->unk10 = 0xA;
    }
}

/* A gParty entry (0x3C bytes per bro): three groups of 6 bits, 3 of each used by
   state_select_targets for entries 0-2, 3-5 and 6-8 of the third menu list */
struct PartyBits
{
    u8 filler0[7];
    u8 lo7 : 2;
    u8 bitsA : 6;
    u16 bitsB : 6;
    u16 bitsC : 6;
    u16 hi8 : 4;
};

extern struct StatusRow gStatusRowA[];
extern struct StatusRow gStatusRowB[];
extern u8 *gUnk_03000FC0;
void set_cur_flags_pending(u32 flags);

/* Fills the target menus for the current battler: the two-entry status list (list0, with the
   hero-only entries), the status rows the party can pick (list1 with the affordable count) and the
   status flags for the fighter pair. Waits while the battler's timer (unk10) runs down. */
void state_select_targets(struct FigObj *obj)
{
    u8 *cur;
    u8 *other;
    s32 has_hero_a;
    s32 has_hero_b;
    s32 side;
    s32 i;
    struct PartyBits *party_entry;
    struct StatusRow *rows;
    s32 n_unaffordable;
    s32 n_list1;
    s32 bit;
    u16 timer;

    timer = obj->unk10;
    if ((s16)obj->unk10 != 0)
    {
        obj->unk10 = timer - 1;
        return;
    }
    cur = gWorld->active;
    has_hero_a = 0;
    has_hero_b = 0;
    side = ~((struct Battler *)cur)->slot;
    *(u32 *)(cur + 0x34) = 0;
    for (i = 0; i < 8; i++)
    {
        other = (u8 *)gWorld->slots[i];
        if (other + 8 != 0 && ((other[0x7E] & 6) == 2 || (other[0x7E] & 6) == 4))
        {
            anim_ensure_pose((struct AnimObj *)other);
            if (((struct Battler *)other)->slot == SLOT_HERO_B)
                has_hero_b = 1;
            else if (((struct Battler *)other)->slot == SLOT_HERO_A)
                has_hero_a = 1;
        }
    }
    gWorld->figMode2C0.bits.bit3 = 0;
    i = 0;
    gWorld->table31C[i++] = 0;
    if ((u8 *)gWorld->fig[0] != 0 && (u8 *)gWorld->fig[1] != 0 && test_flag(gUnk_03000FC0 + 0x38C, 0, 0x232))
        gWorld->table31C[i++] = 1;
    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x234))
        gWorld->table31C[i++] = 3;
    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x233))
        gWorld->table31C[i++] = 2;
    gWorld->cursorB33E = i;
    i = 0;
    gWorld->table320[i++] = 0;
    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x203))
        gWorld->table320[i++] = 1;
    if (side == 0)
    {
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x208))
            gWorld->table320[i++] = 2;
    }
    else
    {
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x209))
            gWorld->table320[i++] = 2;
    }
    gWorld->hero33F = i;
    party_entry = (struct PartyBits *)(gParty + side * 0x3C);
    rows = gStatusRowA;
    if (side != 0)
        rows = gStatusRowB;
    n_unaffordable = 0;
    n_list1 = 0;
    if (has_hero_a && has_hero_b)
    {
        bit = 1;
        if (side == 0)
        {
            for (i = 0; i < 3; i++)
            {
                if (party_entry->bitsA & bit)
                {
                    if (rows[i].cost > (s16)((struct Battler *)gWorld->active)->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 6; i++)
            {
                if (party_entry->bitsB & bit)
                {
                    if (rows[i].cost > (s16)((struct Battler *)gWorld->active)->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 9; i++)
            {
                if (party_entry->bitsC & bit)
                {
                    if (rows[i].cost > (s16)((struct Battler *)gWorld->active)->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
        }
        else
        {
            for (i = 0; i < 3; i++)
            {
                if (party_entry->bitsA & bit)
                {
                    if (rows[i].cost > (s16)((struct Battler *)gWorld->active)->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 6; i++)
            {
                if (party_entry->bitsB & bit)
                {
                    if (rows[i].cost > (s16)((struct Battler *)gWorld->active)->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 9; i++)
            {
                if (party_entry->bitsC & bit)
                {
                    if (rows[i].cost > (s16)((struct Battler *)gWorld->active)->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
        }
    }
    gWorld->hero340 = (n_list1 > n_unaffordable) ? n_list1 : 0;
    obj->unk4 = (u32)figure_vectors_setup;
    set_cur_flags_pending(2);
}

/* Starts moving each bro that is on the field and free (status bits 8-9 clear) to a spot beside
   its home X over 4 frames, with its move animation and facing the way it goes: in front of home
   when it's the current battler, behind it otherwise (alone, hero A goes a little in front). Then
   the state goes on to figure_status_enter. */
void figure_vectors_setup(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct Battler *bro;
    s32 i;
    u32 held;
    u32 slot;
    s32 x;
    s32 y;

    for (i = 0; i < 2; i++)
    {
        world = (struct FigWorld *)gWorld;
        bro = (struct Battler *)world->fig[i];
        if (bro == 0)
            continue;
        if (bro->mode != 1)
            continue;
        held = bro->status & 0x300;
        if (held != 0)
            continue;
        bro->speed = held; // 0
        if (i == 1)
        {
            if (world->cur == (u8 *)bro)
            {
                slot = bro->slotIndex;
                x = bro->homeX / 0x100 + 0x12;
                y = bro->posY / 0x100;
                slot_set_vec(slot, x, y, 0, i);
            }
            else
            {
                slot = bro->slotIndex;
                x = bro->homeX / 0x100 - 0x10;
                y = bro->posY / 0x100;
                slot_set_vec(slot, x, y, 0, i);
            }
        }
        else if (world->fig[1] != 0)
        {
            if (world->cur == (u8 *)bro)
            {
                slot = bro->slotIndex;
                x = bro->homeX / 0x100 + 4;
            }
            else
            {
                slot = bro->slotIndex;
                x = bro->homeX / 0x100 - 0x1E;
            }
            y = bro->posY / 0x100;
            slot_set_vec(slot, x, y, 0, 1);
        }
        else
        {
            slot = bro->slotIndex;
            x = bro->homeX / 0x100 + 0xB;
            y = bro->posY / 0x100;
            slot_set_vec(slot, x, y, 0, 1);
        }
        slot_set_timer(bro->slotIndex, 4);
        slot_start_motion(bro->slotIndex, 0);
        if (bro->slot == SLOT_HERO_A)
            sprite_set_action((struct SpriteObj *)(&bro->body), 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)(&bro->body), 0, 0x204F, 0);
        // Moving left: flip the sprite.
        if (bro->destX < bro->posX)
            ((struct ObjFlags11 *)bro->body.unk8)->bit6 = 1;
    }
    owner->callback = (u32)figure_status_enter;
}

/* Waits until neither bro's body is busy (flag 0x10 at +0x81), then sets each bro on the field
   to its idle action (action 1 for the current battler, -1 for the other) facing right again,
   loads OBJ palette 14 (entry 0xF, or 0x10 in link mode) into the palette shadow, creates the
   status objects and goes on to hero_select_begin. */
void figure_status_enter(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct Battler *bro;
    u32 i;
    u32 paletteIndex;
    void (*copy)(u8 *, u8 *, u32);

    if ((u8 *)gWorld->fig[0] != 0 && (((u8 *)gWorld->fig[0])[0x81] & 0x10) != 0)
        return;
    if ((u8 *)gWorld->fig[1] != 0 && (((u8 *)gWorld->fig[1])[0x81] & 0x10) != 0)
        return;
    for (i = 0; i < 2; i++)
    {
        world = (struct FigWorld *)gWorld;
        bro = (struct Battler *)world->fig[i];
        if (bro != 0 && bro->mode == 1)
        {
            if ((u8 *)bro == world->cur)
                sprite_set_action((struct SpriteObj *)(&bro->body), 1, -1, 0);
            else
                sprite_set_action((struct SpriteObj *)(&bro->body), -1, -1, 0);
            // Face right: clear the sprite's flip bit.
            ((struct ObjFlags11 *)bro->body.unk8)->bit6 = 0;
        }
    }
    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    paletteIndex = gGlyphIndexTable[gSys.linkMode ? 0x10 : 0xF];
    copy((u8 *)gMapTable + *(gMapTable + paletteIndex), gUnk_02000440, 0x20);
    // The palette shadow changed.
    gSys.objPalDirty |= 0x4000;
    create_status_objects();
    owner->callback = (u32)hero_select_begin;
}
void hero_select_begin(struct StateOwner *owner)
{
  u8 *new_var;
  s32 hero;
  s32 k;
  place_at_active((struct Obj *)0xF);
  hero = ~((struct Battler *) gWorld->active)->slot;
  gWorld->cursor342 = 0x80;
  {
    register u32 pick asm("r3") = gWorld->pick34A[0][hero];
    s32 i;
    gWorld->count343 = 0x80;
    if (pick != 0xFF)
    {
      for (i = 0; i < gWorld->hero33F; i++)
      {
        if (gWorld->table320[i] == pick)
        {
          gWorld->count343 = i | 0x80;
          break;
        }
      }

    }
  }
  {
    register u32 pick asm("r3") = gWorld->pick34A[1][hero];
    s32 i;
    gWorld->cursor344 = 0x80;
    if (pick != 0xFF)
    {
      for (i = 0; i < gWorld->hero340; i++)
      {
        if (gWorld->table323[i] == pick)
        {
          gWorld->cursor344 = i | 0x80;
          break;
        }
      }

    }
  }
  gWorld->levels318 = *((u32 *) ((new_var = gParty) - (-(hero * 0x3C))));
  {
    register u32 pick asm("r3") = gWorld->pick34A[2][hero];
    s32 i;
    gWorld->unk345 = 0x80;
    if (pick != 0xFF)
    {
      s32 sel;
      s32 row;
      for (i = 0; i < gWorld->count2; i++)
      {
        if (gWorld->table32C[i] >= pick)
        {
          gWorld->unk345 = i | 0x80;
          break;
        }
      }

      sel = gWorld->unk345 & 0x7F;
      row = ((struct FigWorld *)gWorld)->savedRow[hero][2];
      if ((sel - row) < 0)
      {
        sel += gWorld->count2;
      }
      if (gWorld->count2 > 5)
      {
        sel -= row;
      }
      else
      {
        row = sel;
        sel = 0;
      }
      ((struct FigWorld *)gWorld)->savedScroll[hero][2] = sel;
      ((struct FigWorld *)gWorld)->savedRow[hero][2] = row;
      gWorld->item349 = 0xFF;
    }
  }
  for (k = 0; k < 3; k++)
  {
    ((struct FigWorld *)gWorld)->scroll[k] = ((struct FigWorld *)gWorld)->savedScroll[hero][k];
    ((struct FigWorld *)gWorld)->cursorRow[k] = ((struct FigWorld *)gWorld)->savedRow[hero][k];
  }

  ((struct FigWorld *)gWorld)->unk352 = gWorld->slot350[hero];
  gWorld->counter314 = 0;
  gWorld->scroll316 = 0x7F;
  setup_status_panel();
  set_status_entry(gWorld->cursorB33E, (struct Obj *)gWorld->table31C, 0);
  gWorld->unk3A5 = 0;
  ((struct ObjFlags7F *) gWorld->active)->bit3 = 0;
  owner->callback = (u32) hero_select_step;
}

struct FigSub
{
    u8 filler0[4];
    s8 unk4;
    s8 unk5;
    s8 unk6;
};

struct Marker
{
    struct Marker *link;
    u32 x;
    u32 y;
    u32 z;
    u8 filler10[0x1B - 0x10];
    u8 flags1B;
};

/* Marker.flags1B as bits */
struct MarkerBits
{
    u8 filler0[0x1B];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* One entry (16 bytes) of gItemTable. */
struct ItemData
{
    u8 kind;
    u8 filler1[4];
    u8 b5;
    u8 filler6[0xC - 6];
    u32 **names; /* per language: the item's text block (names[lang][1] is its description) */
};

struct Node
{
    u32 unk0;
    struct SpriteRef *sprite;
    struct Node *next;
};

struct HeroActor
{
    u8 filler0[0x8 - 0x0];
    struct SpriteRef *ref;
    u8 fillerC[0x28 - 0xC];
    struct Fig *owner28;
    struct HeroActor *target2C;
    u8 filler30[0x77 - 0x30];
    u8 flags77;
    u8 filler78[0x80 - 0x78];
    u32 marker80;
};

struct Panel
{
    u8 filler0[0x10];
    u16 a10;
    u8 filler12[0x18 - 0x12];
    u16 a18;
};

struct WorldView
{
    u8 filler0[0x4 - 0x0];
    u8 unk4;
    u8 unk5;
    u8 filler6[0x8 - 0x6];
    u8 phase8 : 4;
    u8 phase8Hi : 4;
    u8 unk9;
    u8 fillerA;
    u8 flags0B;
    u8 flagsC;
    u8 fillerD[0x16 - 0xD];
    u16 unk16;
    u16 unk18;
    u8 filler1A[0x24 - 0x1A];
    void (*fn24)(struct MenuOwner *);
    u8 filler28[0x58 - 0x28];
    struct Fig *list[8];
    struct WorldObj *chain;
    struct Fig *active;
    struct Fig *heroes80[2];
    u8 filler88[0x1B8 - 0x88];
    u32 unk1B8;
    u8 *target1BC;
    u8 filler1C0[0x244 - 0x1C0];
    void *unk244;
    u8 filler248[0x24C - 0x248];
    void *focus24C;
    void *slot4;
    u8 filler254[0x278 - 0x254];
    struct HeroActor *hero278;
    u8 filler27C[0x2BD - 0x27C];
    u8 mode2BD;
    u8 b2BE; /* bit 6: the command was confirmed */
    u8 b2BF; /* bits 6-7: the level picked for sel348 (struct LevelBits) */
    u8 b2C0;
    u8 flags2C1;
    u8 cmd2C2[2][3]; /* the command being chosen, per mode346 column */
    u8 filler2C8[0x2CA - 0x2C8];
    u8 slot2CA[2][3];
    u8 slot2D0[2][3];
    s16 timer2D6;
    u8 filler2D8[0x2DC - 0x2D8];
    u8 *rowPtr2DC;
    u8 filler2E0[0x2F9 - 0x2E0];
    u8 unk2F9;
    u8 filler2FA[0x310 - 0x2FA];
    struct Panel *panel310;
    u8 filler314[0x318 - 0x314];
    u32 levels318; /* 2 bits per entry of table323: its level (0-2) */
    u8 entry31C[34];
    u8 cursorB33E;
    u8 unk33F;
    u8 count340; /* entries in table323 */
    u8 count341; /* entries in table32C */
    u8 cursor342;
    u8 count343;
    u8 cursor344; /* the same for table323 (hero_select_pick_step) */
    u8 unk345;
    u8 mode346;
    u8 sel347;
    u8 sel348;
    u8 item349;
    u8 pick34A[3][2]; /* sel347 / sel348 / item349 chosen for each bro, by mode346 */
    u8 slot350[2];
    s8 cursor352;
    u8 filler353[0x364 - 0x353];
    struct Node *node364;
    struct SpriteRef *marker368;
    u8 filler36C[0x3A6 - 0x36C];
    u8 unk3A6;
    u8 filler3A7;
};

/* Fig.ctrl7E bits 1-2: the side a figure is on (hero_select_target picks from side 2). */
#define FIG_SIDE(fig) (((u32)(fig)->unk7E << 29) >> 30)

/* Fig.flags110 bit of a figure that can't be picked as a target. */
#define FIG_UNTARGETABLE 0x20

/* Fig.flags110 bits 0-4: the figure's row of gAnim278 / gAnim374 (12 bytes each). */
struct FigRowBits
{
    u8 row : 5;
    u8 rest : 3;
};

/* Fig.flags7F as bits (bit 3: set while the figure is busy choosing, hero_select_step) */
struct FigFlags7F
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

/* Bit n of a flag set. */
static inline u32 flag_bit(u32 flags, s32 n)
{
    return flags & (1 << n);
}

/* Per-hero flag groups in the party record (as in code_0807ED70.c): three 6-bit "open" sets and
   three "done" sets. */
struct PartyHero
{
    u32 levels0; /* 2 bits per bros attack: its level (World.levels318) */
    u8 filler4[4];
    u32 lo : 12;
    u32 open0 : 6;
    u32 open1 : 6;
    u32 open2 : 6;
    u32 done0 : 6;
    u32 done1 : 6;
    u32 done2 : 6;
    u32 hi : 16;
    u8 filler10[0x3C - 0x10];
} __attribute__((packed, aligned(4)));


/* An attack's cost raised by the setting in gSys[0x8C0]. */
static inline s32 scaled_cost(s32 cost)
{
    return gSys.lang != 0 ? cost + (gSys.lang * 2 + 10) : cost;
}
extern const u8 gAnim278[];
extern const u8 gAnim374[];
extern const u32 gStatusTable[];

struct SpriteNode;
struct SpriteNode *sprite_node_take(void);
struct SpriteNode *sprite_node_alloc(u32 x, u32 y, u32 z);


/* Runs one frame of the hero-select menu: moves the status cursor, shows the
 * chosen row's text, and when the cursor is confirmed opens the matching
 * sub-menu (attack, item, mark, or leaving the menu for the setup screens). */
void hero_select_step(struct MenuOwner *owner)
{
    u32 cursor;
    u8 command;
    void (*next_state)(struct MenuOwner *);

    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    gWorld->mode346 = gWorld->table31C[cursor];
    command = gWorld->mode346;
    if (cursor != gWorld->cursor342)
    {
        gWorld->cursor342 = cursor;
        show_slot4_text_left((void *)((u32 *)gStatusTable[gSys.lang])[command]);
        gWorld->unk1B8 = 0;
    }
    if (slot_marker_step(cursor) == 0)
    {
        do { } while (0);
        return;
    }
    switch (command)
    {
    case 0:
        if (gWorld->hero33F > 1)
        {
            ((struct FigFlags7F *)&((struct Fig *)gWorld->active)->flags7F)->bit3 = 1;
            set_world_mode_byte(1);
            set_world_effect(0);
            owner->state = hero_select_cursor;
            release_slot4_tiles();
        }
        else
        {
            gWorld->sel347 = command;
            hero_select_target();
        }
        break;
    case 1:
        ((struct FigFlags7F *)&((struct Fig *)gWorld->active)->flags7F)->bit3 = 1;
        set_world_mode_byte(3);
        set_world_effect(1);
        gWorld->unk1B8 = ((struct Fig *)gWorld->active == (struct Fig *)gWorld->slots[6]) ? ((u32)gStatusRowA) : ((u32)gStatusRowB);
        queue_obj_upload_entry();
        owner->state = hero_select_pick_step;
        break;
    case 2:
        ((struct FigFlags7F *)&((struct Fig *)gWorld->active)->flags7F)->bit3 = 1;
        ((struct { u8 low7 : 7; u8 bit7 : 1; } *)&gWorld->unk345)->bit7 = 1;
        set_world_mode_byte(6);
        owner->state = hero_select_frame;
        set_world_effect(2);
        queue_mark_display();
        break;
    case 3:
        state_status_release((struct Owner *)((struct Panel *)gWorld->statusObj));
        release_marker_object();
        command &= gWorld->figMode2C0.byte;
        next_state = (void (*)(struct MenuOwner *))state_setup_menu;
        if (command == 0)
        {
            next_state = (void (*)(struct MenuOwner *))state_wait_free_slots;
        }
        owner->state = next_state;
        owner->state2 = (void (*)(struct MenuOwner *))state_wait_free_slots;
        release_slot4_tiles();
        return;
    default:
        return;
    }
    set_status_word();
}

/* Confirms the hero's target: when pick_target_by_input is done, takes the figure on side 2 under the
 * target cursor (or else the leftmost one), shows its name, stores the target, and sets the hero's
 * animation row from the chosen command (sel347) in flags110 bits 0-4. Animation tables: gAnim278
 * is Mario's (list[6]), gAnim374 Luigi's. */
void hero_select_target(void)
{
    struct Fig *hero;
    struct Fig *target;
    struct Fig *fig;
    struct Sys *sys;
    s32 i;
    u32 ***nameTable;
    u32 animRow;
    u8 *flags110;
    u32 oldFlags;
    s32 newFlags;
    const u8 *anim;

    hero = (struct Fig *)gWorld->active;
    if ((u8)pick_target_by_input(hero, 2) != 0)
    {
        target = 0;
        i = 0;
        sys = &gSys;
        for (; i < 8; i++)
        {
            fig = (struct Fig *)gWorld->slots[i];
            if ((fig->unk7E & 6) != 4)
                continue;
            if (fig->flags110 & FIG_UNTARGETABLE)
                continue;
            if (gWorld->cursor352 == fig->slotF4)
            {
                target = fig;
                break;
            }
            if (target != 0 && fig->x40 / 0x100 + ((struct FigSub *)fig->body)->unk4 >= target->x40 / 0x100 + ((struct FigSub *)target->body)->unk4)
                continue;
            target = fig;
        }
        gWorld->target1BC = (u8 *)target + 8;
        hero->target34 = (u8 *)target + 8;
        nameTable = (u32 ***)target->tableF0;
        show_slot4_text_centered((void *)(*(*nameTable)[sys->lang]));
        status_anim_start();
        set_status_entry(1, (struct Obj *)(0), 0);
        clear_world_effect();
        refresh_world_object((struct WorldObj *)target, 0xD);
        set_world_mode_byte(2);
        /* the chosen command (sel347, bits 0-6) becomes the hero's animation row, bits 0-4 of flags110 */
        animRow = gWorld->sel347 & 0x7F;
        flags110 = &hero->flags110;
        animRow &= 0x1F;
        oldFlags = *flags110;
        newFlags = ~0x1F;
        newFlags &= oldFlags;
        newFlags |= animRow;
        *flags110 = newFlags;
        if (hero == (struct Fig *)gWorld->slots[6])
            anim = gAnim278 + (((u32)newFlags << 27) >> 27) * 12;
        else
            anim = gAnim374 + (((u32)newFlags << 27) >> 27) * 12;
        hero->row74 = anim;
        gWorld->mode2BD = 2;
        set_slot_value(0x77, -1);
        ((struct WorldView *)gWorld)->fn24 = hero_marker_create;
    }
}
/* Hero-select cursor step. When status_cursor_step returns a row other than the stored one, the
   choice is confirmed: the active figure leaves its busy state, is placed back at its spot and the
   menu returns to hero_select_step. Otherwise the up/down keys move the selection over the rows
   (wrapping), the marker follows it, and a press on a row sends the figure to pick a target or plays
   the refusal sound. */
void hero_select_cursor(struct MenuOwner *owner)
{
    struct Fig *active;
    s32 cursor;
    s32 last;

    if (!(gWorld->flags2C1.byte & 8) && (gSys.keys[0].pressed & 0x300))
        set_slot_value(0x15F, -1);
    active = (struct Fig *)gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    if (cursor != (gWorld->cursor342 & 0x7F))
    {
        struct HeroActor *body = (struct HeroActor *)((u8 *)active + 8);

        ((struct FigFlags7F *)&active->flags7F)->bit3 = 0;
        if (body->ref->b21 == 0)
            sprite_set_action((struct SpriteObj *)body, 1, 0, 0);
        if (body->ref->b21 == 0xE)
            sprite_set_action((struct SpriteObj *)body, 1, 0, 0);
        ((struct FigFlags7F *)&active->flags7F)->bit3 = 0;
        body->target2C = NULL;
        clear_world_effect();
        place_at_active((struct Obj *)0xF);
        gWorld->sel347 = 0xFF;
        gWorld->count343 |= 0x80;
        gWorld->cursor342 = cursor | 0x80;
        set_world_mode_byte(0);
        owner->state = hero_select_step;
    }
    else
    {
        cursor = gWorld->count343 & 0x7F;
        last = gWorld->hero33F - 1;
        if (gSys.keys[1].fired & 0x40)
        {
            if (last != 0)
                set_slot_value(0x5F, -1);
            cursor--;
        }
        if (gSys.keys[1].fired & 0x80)
        {
            if (last != 0)
                set_slot_value(0x5F, -1);
            cursor++;
        }
        if (cursor < 0)
            cursor = last;
        if (cursor > last)
            cursor = 0;
        gWorld->sel347 = gWorld->table320[cursor];
        if (cursor != gWorld->count343)
        {
            gWorld->count343 = cursor;
            update_slot_marker(cursor, 0, ((u8)((((struct Fig *)gWorld->active)->h11E >> 12) >> gWorld->sel347) ^ 1) & 1, 0);
            ((struct HeroActor *)gWorld->obj278)->ref->flags1F = 0;
        }
        if (slot_marker_step(gWorld->cursor342 & 0x7F) > 0)
        {
            if (((u8)((((struct Fig *)gWorld->active)->h11E >> 12) >> gWorld->sel347) ^ 1) & 1)
                hero_select_target();
            else
                set_slot_value(0x47, -1);
        }
    }
}

void hero_select_pick_step(struct MenuOwner *owner)
{
    struct Fig *active;
    s32 cursor;
    s32 last;
    s32 sel;
    s32 level;
    s32 oldLevel;
    struct StatusRow *row;
    struct PartyHero *hero;
    u8 kind;
    u16 cost;
    s32 need;
    s32 up;

    active = (struct Fig *)gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    if (cursor != (gWorld->cursor342 & 0x7F))
    {
        struct HeroActor *body = (struct HeroActor *)((u8 *)active + 8);

        ((struct FigFlags7F *)&active->flags7F)->bit3 = 0;
        if (body->ref->b21 == 0)
            sprite_set_action((struct SpriteObj *)body, 1, 0, 0);
        if (body->ref->b21 == 0xE)
            sprite_set_action((struct SpriteObj *)body, 1, 0, 0);
        body->target2C = NULL;
        clear_world_effect();
        place_at_active((struct Obj *)0xF);
        gWorld->heroSel = 0xFF;
        gWorld->cursor344 |= 0x80;
        gWorld->cursor342 = cursor | 0x80;
        set_world_mode_byte(0);
        owner->state = hero_select_step;
        return;
    }

    cursor = gWorld->cursor344 & 0x7F;
    last = gWorld->hero340 - 1;
    up = gSys.keys[1].fired & 0x40;
    row = (struct StatusRow *)&gSys;
    if (up)
    {
        if (last != 0)
            set_slot_value(0x5F, -1);
        cursor--;
    }
    else if (((struct SysKeys *)row)->repeat & 0x80)
    {
        if (last != 0)
            set_slot_value(0x5F, -1);
        cursor++;
    }
    if (cursor < 0)
        cursor = last;
    if (cursor > last)
        cursor = 0;
    gWorld->heroSel = gWorld->table323[cursor];
    sel = gWorld->heroSel & 0x7F;
    level = (gWorld->levels318 >> (sel * 2)) & 3;
    oldLevel = level;
    if (((struct SysKeys *)row)->keys3E & 0x100)
    {
        set_slot_value(0x5F, -1);
        level++;
    }
    else if (((struct SysKeys *)row)->keys3E & 0x200)
    {
        set_slot_value(0x5F, -1);
        level--;
    }
    if (level < 0)
        level = 2;
    if (level > 2)
        level = 0;
    row = (struct StatusRow *)gWorld->unk1B8 + sel;
    ((struct Fig *)gWorld->active)->row74 = (const u8 *)row;
    if (cursor != gWorld->cursor344)
    {
        gWorld->cursor344 = cursor;
        gWorld->flags2BF.bits.level = level;
        hero = (struct PartyHero *)gParty + ~active->unkEC;
        kind = sel > 2 ? (sel <= 5 ? 1 : 2) : 0;
        cost = 0;
        switch (kind)
        {
        case 0:
            if (flag_bit(hero->open0 | hero->done0, sel))
                cost = 10;
            break;
        case 1:
            if (flag_bit(hero->open1 | hero->done1, sel - 3))
                cost = 10;
            break;
        case 2:
            if (flag_bit(hero->open2 | hero->done2, sel - 6))
                cost = 10;
            break;
        }
        if (cost != 0)
            cost = scaled_cost(cost);
        update_slot_marker(cursor, 1, ((u8)((((struct Fig *)gWorld->active)->h11E >> 12) >> kind) ^ 1) & 1, cost);
        ((struct HeroActor *)gWorld->obj278)->ref->flags1F = 0;
        show_slot4_text_left((void *)row->text[gSys.lang][1]);
        upload_obj_tiles((u16)level);
    }
    else if (level != oldLevel)
    {
        gWorld->flags2BF.bits.level = level;
        gWorld->levels318 = (gWorld->levels318 & ~(3 << (sel * 2))) | (level << (sel * 2));
        set_world_effect(1);
        upload_obj_tiles((u16)level);
    }
    tile_upload_step(level);
    if (slot_marker_step(gWorld->cursor342 & 0x7F) <= 0)
        return;

    need = level <= 1 ? row->cost10 : row->cost;
    if (need <= active->unkFC)
    {
        u16 bits = active->h11E >> 12;

        if (sel > 2 ? !(bits & (sel <= 5 ? 2 : 4)) : ((u8)bits ^ 1) & 1)
        {
            if ((u8)pick_target_by_input(active, 2) != 0)
            {
                struct Fig *best;
                struct Fig *obj;
                s32 i;
                u32 ***tab;

                best = 0;
                i = 0;
                row = (struct StatusRow *)&gSys;
                for (; i < 8; i++)
                {
                    obj = (struct Fig *)gWorld->slots[i];
                    if ((obj->unk7E & 6) != 4)
                        continue;
                    if (obj->flags110 & FIG_UNTARGETABLE)
                        continue;
                    if (gWorld->cursor352 == obj->slotF4)
                    {
                        best = obj;
                        break;
                    }
                    if (best != 0 && obj->x40 / 0x100 + ((struct FigSub *)obj->body)->unk4 >= best->x40 / 0x100 + ((struct FigSub *)best->body)->unk4)
                        continue;
                    best = obj;
                }
                gWorld->target1BC = (u8 *)best + 8;
                active->target34 = (u8 *)best + 8;
                tab = (u32 ***)best->tableF0;
                show_slot4_text_centered((void *)(*(*tab)[((u8 *)row)[0x8C0]]));
                clear_world_effect();
                refresh_world_object((struct WorldObj *)best, 0xD);
                status_anim_start();
                set_status_entry(1, (struct Obj *)(0), 0);
                set_world_mode_byte(5);
                ((struct FigRowBits *)&active->flags110)->row = sel + 3;
                gWorld->mode2BD = 2;
                owner->state = hero_marker_create;
            }
            set_slot_value(0x77, -1);
            return;
        }
    }
    set_slot_value(0x47, -1);
}

extern struct ItemData gItemTable[];
extern u8 **gStatusTextTable[];

/* The walking pose for a figure's body (actions 0 and 0xE become 1). */
static inline void hero_actor_walk(struct HeroActor *actor)
{
    if (actor->ref->b21 == 0)
        sprite_set_action((struct SpriteObj *)actor, 1, 0, 0);
    if (actor->ref->b21 == 0xE)
        sprite_set_action((struct SpriteObj *)actor, 1, 0, 0);
}

/* The standing pose for a figure's body (action 1 becomes 0, then 0xE). */
static inline void hero_actor_stand(struct HeroActor *actor)
{
    if (actor->ref->b21 == 1)
    {
        sprite_set_action((struct SpriteObj *)actor, 0, 0, 0);
        if (actor->ref->b21 == 1)
            sprite_set_action((struct SpriteObj *)actor, 0xE, 0, 0);
    }
}

/* Back to the command blocks: the body stands, loses its target and is busy again. */
static inline void hero_actor_cancel(struct HeroActor *actor)
{
    hero_actor_stand(actor);
    actor->target2C = NULL;
    ((struct FigFlags7F *)((u8 *)actor + 0x77))->bit3 = 1;
}

/* gWorkBuf + 0x8E58: the state state_free_saved_list goes back to. */
struct WorkBufSaved
{
    u8 filler0[0x8E58];
    void (*saved)(struct MenuOwner *);
};
/* Hero select, item cursor: a cancel or a repeat-key step moves the cursor over the item list,
   the item's name is shown, and the item's marks are set. When the item can be used on one of the
   two heroes, the target is picked (the active hero or a candidate) and the marker state is
   started; otherwise the buzzer plays. If the step-cursor check at the top moved, the owner goes
   to hero_select_step instead. */
void hero_select_frame(struct MenuOwner *owner)
{
    struct Fig *active;
    s32 cursor;
    s32 lastIndex;
    u32 item;
    s32 markStep;
    s32 i;
    s32 canUse;
    u8 *itemCounts;
    struct Fig *fig;
    struct Fig *target;

    if (!(gWorld->flags2C1.byte & 8) && (gSys.keys[0].pressed & 0x300))
        set_slot_value(0x15F, -1);
    active = (struct Fig *)gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    if (cursor != (gWorld->cursor342 & 0x7F))
    {
        struct HeroActor *body = (struct HeroActor *)((u8 *)active + 8);

        ((struct FigFlags7F *)&active->flags7F)->bit3 = 0;
        if (body->ref->b21 == 0)
            sprite_set_action((struct SpriteObj *)body, 1, 0, 0);
        if (body->ref->b21 == 0xE)
            sprite_set_action((struct SpriteObj *)body, 1, 0, 0);
        body->target2C = NULL;
        clear_world_effect();
        place_at_active((struct Obj *)0xF);
        set_mark_state(0, 0);
        set_mark_state(1, 0);
        gWorld->item349 = 0xFF;
        gWorld->cursor342 = cursor | 0x80;
        set_world_mode_byte(0);
        owner->state = hero_select_step;
        return;
    }

    cursor = gWorld->unk345 & 0x7F;
    lastIndex = gWorld->count2 - 1;
    if (gSys.keys[1].fired & 0x40)
    {
        if (lastIndex != 0)
            set_slot_value(0x5F, -1);
        cursor--;
    }
    if (gSys.keys[1].fired & 0x80)
    {
        if (lastIndex != 0)
            set_slot_value(0x5F, -1);
        cursor++;
    }
    if (cursor < 0)
        cursor = lastIndex;
    if (cursor > lastIndex)
        cursor = 0;
    gWorld->item349 = gWorld->table32C[cursor];
    item = gWorld->item349;
    ((struct WorldView *)gWorld)->rowPtr2DC = (u8 *)&gItemTable[item];
    if (!(u8)is_state_busy())
    {
        switch (*(u8 *)gWorld->curEntry)
        {
        case 1:
            set_mark_state(0, 2);
            set_mark_state(1, 2);
            break;
        case 0xB:
            set_mark_state(0, 1);
            set_mark_state(1, 1);
            break;
        default:
            set_mark_state(0, 0);
            set_mark_state(1, 0);
            break;
        }
    }
    if (cursor != gWorld->unk345)
    {
        register u8 zero asm("r0");

        gWorld->unk345 = cursor;
        update_slot_marker(cursor, 2, 1, 0);
        ((struct HeroActor *)gWorld->obj278)->ref->flags1F = (zero = 0);
        show_slot4_text_left((void *)gItemTable[item].names[gSys.lang][1]);
    }
    markStep = slot_marker_step(gWorld->cursor342 & 0x7F);
    itemCounts = gParty + 0x8A;
    if (itemCounts[item] == 0 || markStep <= 0)
        return;

    canUse = 0;
    for (i = 0; i < 2; i++)
    {
        fig = (struct Fig *)gWorld->fig[i];
        if (fig == NULL)
            continue;
        switch (gItemTable[item].kind)
        {
        case 1:
            if ((fig->unk7E & 6) == 2 && fig->unkF6 < fig->hpMaxF8)
                canUse = 1;
            break;
        case 3:
            if ((fig->unk7E & 6) == 6)
                canUse = 1;
            break;
        case 11:
            if ((fig->unk7E & 6) == 2 && fig->unkFC < fig->spMaxFE)
                canUse = 1;
            break;
        case 12:
            if ((fig->unk7E & 6) == 2 && (fig->unkF6 < fig->hpMaxF8 || fig->unkFC < fig->spMaxFE))
                canUse = 1;
            break;
        case 2:
            if ((fig->unk7E & 6) != 2)
                break;
            switch (fig->status12C)
            {
            case 0x13:
                if (!(fig->h11E & 0x800))
                    canUse = 1;
                break;
            case 0x14:
                if (!(fig->h11E & 0x400))
                    canUse = 1;
                break;
            default:
                if ((fig->h11E & 0xC00) && (fig->status120 & 0x38000))
                    canUse = 1;
                break;
            }
            if (fig->h11E & 0xF1AB)
                canUse = 1;
            break;
        case 13:
        case 14:
            canUse = 1;
            break;
        }
    }
    if (canUse)
    {
        set_slot_value(0x77, -1);
        switch (*(u8 *)gWorld->curEntry)
        {
        case 1:
            if (((u8 *)gWorld->curEntry)[5] != 0)
            {
                target = active;
                gWorld->mode2BD = 0x81;
            }
            else
            {
                fig = (struct Fig *)candidate_for_slot((struct Rec *)active);
                if (active->unkF6 < active->hpMaxF8 || fig == NULL || (fig->unk7E & 6) == 6)
                    target = active;
                else
                    target = fig;
                gWorld->mode2BD = 1;
            }
            active->target34 = (u8 *)target + 8;
            owner->state = hero_marker_create;
            break;
        case 3:
            target = (struct Fig *)candidate_for_slot((struct Rec *)active);
            active->target34 = (u8 *)target + 8;
            gWorld->mode2BD = 3;
            owner->state = hero_marker_create;
            break;
        case 11:
        {
            struct Fig *cand = (struct Fig *)candidate_for_slot((struct Rec *)active);

            if (active->unkFC < active->spMaxFE || cand == NULL || (cand->unk7E & 6) == 6)
                target = active;
            else
                target = cand;
            active->target34 = (u8 *)target + 8;
            gWorld->mode2BD = 1;
            owner->state = hero_marker_create;
            break;
        }
        case 12:
        {
            struct Fig *cand = (struct Fig *)candidate_for_slot((struct Rec *)active);

            if (active->unkF6 < active->hpMaxF8 || active->unkFC < active->spMaxFE || cand == NULL
                || (cand->unk7E & 6) == 6)
                target = active;
            else
                target = cand;
            gWorld->mode2BD = 1;
            active->target34 = (u8 *)target + 8;
            owner->state = hero_marker_create;
            break;
        }
        case 2:
            fig = (struct Fig *)candidate_for_slot((struct Rec *)active);
            if ((active->h11E & 0xF1AB) || fig == NULL || (fig->unk7E & 6) == 6)
                target = active;
            else
                target = fig;
            switch (active->status12C)
            {
            case 0x13:
                if (!(active->h11E & 0x800))
                    target = active;
                break;
            case 0x14:
                if (!(active->h11E & 0x400))
                    target = active;
                break;
            default:
                if ((active->h11E & 0xC00) && (active->status120 & 0x38000))
                    target = active;
                break;
            }
            gWorld->mode2BD = 1;
            active->target34 = (u8 *)target + 8;
            owner->state = hero_marker_create;
            break;
        case 13:
        case 14:
            candidate_for_slot((struct Rec *)active);
            target = active;
            active->target34 = (u8 *)active + 8;
            gWorld->mode2BD = 1;
            owner->state = hero_marker_create;
            break;
        default:
            set_slot_value(0x47, -1);
            return;
        }

        status_anim_start();
        set_status_entry(1, (struct Obj *)(0), 0);
        clear_world_effect();
        if (target != NULL)
        {
            if (gWorld->mode2BD & 0x80)
                show_slot4_text_centered(gStatusTextTable[gSys.lang][2]);
            else if (target->unkEC < 0)
                show_slot4_text_centered(gStatusTextTable[gSys.lang][~target->unkEC]);
            else
                show_slot4_text_centered((void *)(*(*(u32 ***)target->tableF0)[gSys.lang]));
            if ((target->unk7E & 6) == 2)
                refresh_world_object((struct WorldObj *)target, 0x11);
            else
                refresh_world_object((struct WorldObj *)target, 0xD);
        }
        set_world_mode_byte(7);
        ((struct FigRowBits *)&active->flags110)->row = 0x1F;
    }
    else
    {
        set_slot_value(0x47, -1);
    }
}

void hero_marker_sync(void)
{
    struct Fig *active = (struct Fig *)gWorld->active;
    u8 *target = active->target34;
    struct Marker *m = (struct Marker *)gWorld->node364->next;
    u8 mode;

    if (target != NULL)
    {
        m->x = active->x40 - 0x400;
        m->y = active->y44;
        m->z = active->unkE0 + 0x3000;
        ((struct MarkerBits *)m)->bit6 = 1;
        m = m->link;
        if (gWorld->mode2BD & 0x80)
        {
            for (; m != NULL; m = m->link)
                m->x = 0x80000000;
            return;
        }
    }
    mode = gWorld->mode2BD;
    if (mode != 3)
    {
        u32 side = mode & 0x7F;
        struct Fig **figSlot = ((struct WorldView *)gWorld)->list;
        u16 n = 8;
        u32 next;

        do
        {
            struct Fig *fig = *figSlot;
            register u32 ctrl asm("r2") = fig->unk7E;

            if (((ctrl << 29) >> 30) == side && !(fig->flags110 & FIG_UNTARGETABLE) && (u8 *)fig + 8 != target)
            {
                if ((ctrl & 6) == 4)
                {
                    m->x = fig->x40 + (((struct FigSub *)fig->body)->unk4 << 8);
                    m->y = fig->y44 + (((struct FigSub *)fig->body)->unk5 << 8);
                    m->z = fig->z48 + (((struct FigSub *)fig->body)->unk6 << 8);
                    ((struct MarkerBits *)m)->bit6 = 0;
                }
                else
                {
                    m->x = fig->x40 + 0x400;
                    m->y = fig->y44;
                    m->z = 0x800;
                    ((struct MarkerBits *)m)->bit6 = 1;
                }
                m = m->link;
            }
            figSlot++;
            next = ((u32)n << 16) + 0xFFFF0000;
            n = next >> 16;
        } while (next != 0);
    }
    else
    {
        struct Fig **figp;

        if (m == NULL)
            return;
        figp = &((struct WorldView *)gWorld)->list[6];
        if (FIG_SIDE(*figp) != 3 || ((*figp)->flags110 & FIG_UNTARGETABLE))
            figp = &((struct WorldView *)gWorld)->list[7];
        m->x = (*figp)->x40 + (((struct FigSub *)(*figp)->body)->unk4 << 8);
        m->y = (*figp)->y44 + (((struct FigSub *)(*figp)->body)->unk5 << 8);
        m->z = (*figp)->z48 + 0x2000;
        ((struct MarkerBits *)m)->bit6 = 1;
        m = m->link;
    }
    for (; m != NULL; m = m->link)
        m->x = 0x80000000;
}

/* Builds the target markers once the hero has none (marker80): a marker sprite (0x7001, frame 0x16)
   in gWorld->node364 with one sprite node per figure on side (mode2BD & 0x7F) that can be targeted,
   or a single node in mode 3, which hero_marker_sync then places. With mode2BD bit 7 set it also
   puts a second marker (frame, b23 and h2A + 1 taken from the hero's sprite) next to the active
   figure's candidate (marker368), and the menu goes on in state_hero_menu_marker, else in
   state_hero_menu_plain. */
void hero_marker_create(struct MenuOwner *owner)
{
    struct WorldView *world;
    struct Panel *panel;
    struct HeroActor *hero;
    struct Node *node;
    struct Fig **figSlot;
    struct Fig *fig;
    struct Fig *cand;
    struct SpriteRef *sprite;
    u32 marker;
    u32 side;
    u32 mode;
    s32 i;

    hero = (struct HeroActor *)gWorld->obj278;
    marker = hero->marker80;
    if (marker != 0)
        return;
    figSlot = ((struct WorldView *)gWorld)->list;
    gWorld->node364 = (struct Node *)sprite_node_take();
    gWorld->node364->sprite = (struct SpriteRef *)spawn_obj_by_id(0x7001, 0x16, 1, 1);
    sprite_entry_update((struct SpriteEnt *)gWorld->node364->sprite);
    mode = gWorld->mode2BD;
    if (mode != 3)
    {
        /* a node for each targetable figure on that side, two figures per pass */
        side = mode & 0x7F;
        gWorld->node364->next = (struct Node *)marker;
        for (i = 7; i >= 0; i -= 2)
        {
            fig = figSlot[0];
            if (FIG_SIDE(fig) == side)
            {
                if (!(fig->flags110 & FIG_UNTARGETABLE))
                {
                    node = (struct Node *)sprite_node_alloc(0x80000000, 0, 0);
                    node->unk0 = (u32)gWorld->node364->next;
                    gWorld->node364->next = node;
                }
            }
            fig = figSlot[1];
            if (FIG_SIDE(fig) == side)
            {
                if (!(fig->flags110 & FIG_UNTARGETABLE))
                {
                    node = (struct Node *)sprite_node_alloc(0x80000000, 0, 0);
                    node->unk0 = (u32)gWorld->node364->next;
                    gWorld->node364->next = node;
                }
            }
            figSlot += 2;
        }
    }
    else
    {
        node = (struct Node *)sprite_node_alloc(0x80000000, 0, 0);
        node->unk0 = marker;
        gWorld->node364->next = node;
    }
    hero_marker_sync();
    world = (struct WorldView *)gWorld;
    panel = world->panel310;
    panel->a10 = 0;
    panel->a18 = 0;
    if (world->mode2BD & 0x80)
    {
        cand = (struct Fig *)active_candidate((struct Rec *)world->active);
        if (cand != 0)
        {
            sprite = (struct SpriteRef *)spawn_obj_by_id(0x7001, ((struct HeroActor *)gWorld->obj278)->ref->b21, 2, 1);
            sprite_entry_update((struct SpriteEnt *)sprite);
            sprite->h0 = (cand->x40 / 0x100) + 0x20;
            sprite->h2 = (cand->y44 / 0x100) - 4;
            sprite->b23 = ((struct HeroActor *)gWorld->obj278)->ref->b23;
            sprite->h2A = ((struct HeroActor *)gWorld->obj278)->ref->h2A + 1;
            ((struct WorldView *)gWorld)->marker368 = sprite;
        }
        owner->state = (void (*)(struct MenuOwner *))state_hero_menu_marker;
    }
    else
    {
        owner->state = state_hero_menu_plain;
    }
}


extern u8 **gHeroMenuTextA[];
void state_hero_menu_plain(struct MenuOwner *owner)
{
    struct Fig *fig;
    u8 *target;
    struct HeroActor *actor;
    s32 idx;
    s32 i;

    fig = (struct Fig *)gWorld->active;
    target = fig->target34;
    pick_target_by_input(fig, gWorld->mode2BD);
    if (target != fig->target34)
    {
        target = fig->target34;
        if (target == NULL)
        {
            show_slot4_text_centered(gHeroMenuTextA[gSys.lang][0]);
            place_at_active((struct Obj *)0xF);
            ((struct FigFlags7F *)&((struct Fig *)gWorld->active)->flags7F)->bit3 = 0;
        }
        else
        {
            struct Fig *owner28 = ((struct HeroActor *)target)->owner28;
            s16 hero = owner28->unkEC;

            if (hero < 0)
            {
                u8 **text = gStatusTextTable[gSys.lang];

                if (hero != -1)
                    text++;
                show_slot4_text_centered(*text);
            }
            else
            {
                u32 ***tab = (u32 ***)owner28->tableF0;

                show_slot4_text_centered((void *)(*(*tab)[gSys.lang]));
            }
            if ((target[0x76] & 6) == 2)
                refresh_world_object((struct WorldObj *)((struct HeroActor *)target)->owner28, 0x11);
            else
                refresh_world_object((struct WorldObj *)((struct HeroActor *)target)->owner28, 0xD);
            ((struct FigFlags7F *)&((struct Fig *)gWorld->active)->flags7F)->bit3 = 1;
        }
        hero_marker_sync();
        set_slot_value(0x5F, -1);
    }
    if (target == NULL)
        hero_actor_walk((struct HeroActor *)((u8 *)fig + 8));
    else
        hero_actor_stand((struct HeroActor *)((u8 *)fig + 8));

    if ((gWorld->status.byte & 0x40) && target != NULL)
    {
        idx = ~((struct Fig *)gWorld->active)->unkEC;
        switch (gWorld->mode346)
        {
        case 0:
            gWorld->pick34A[0][idx] = gWorld->sel347;
            gWorld->cmdA2C8[idx][0] = gWorld->cmd2C2[0][0];
            gWorld->cmdB2CE[idx][0] = gWorld->cmd2C2[1][0];
            break;
        case 1:
        {
            u32 sel = gWorld->heroSel;
            s16 mask = 3 << (sel * 2);
            u8 *base;
            struct PartyHero *party;

            gWorld->pick34A[1][idx] = sel;
            base = gParty;
            party = (struct PartyHero *)base + idx;
            party->levels0 = (party->levels0 & ~mask) | (gWorld->levels318 & mask);
            gWorld->cmdA2C8[idx][1] = gWorld->cmd2C2[0][1];
            gWorld->cmdB2CE[idx][1] = gWorld->cmd2C2[1][1];
            switch (gWorld->flags2BF.byte >> 6)
            {
            case 0:
                gWorld->flagsC.bits.bit2 = 1;
                gWorld->flagsC.bits.bit3 = 1;
                gWorld->flagsC.bits.bit4 = 1;
                gWorld->flagsC.bits.bit5 = 1;
                break;
            case 1:
                gWorld->flagsC.bits.bit2 = 0;
                gWorld->flagsC.bits.bit3 = 0;
                gWorld->flagsC.bits.bit4 = 1;
                gWorld->flagsC.bits.bit5 = 1;
                break;
            case 2:
                gWorld->flagsC.bits.bit2 = 0;
                gWorld->flagsC.bits.bit3 = 0;
                gWorld->flagsC.bits.bit4 = 0;
                gWorld->flagsC.bits.bit5 = 0;
                break;
            }
            break;
        }
        case 2:
        {
            struct Fig *f = ((struct HeroActor *)target)->owner28;
            u32 ok = 0;

            switch (*(u8 *)gWorld->curEntry)
            {
            case 1:
                if (f->unkF6 < f->hpMaxF8)
                    ok = 1;
                break;
            case 3:
                if ((target[0x76] & 6) == 6)
                    ok = 1;
                break;
            case 11:
                if (f->unkFC < f->spMaxFE)
                    ok = 1;
                break;
            case 12:
                if (f->unkF6 < f->hpMaxF8 || f->unkFC < f->spMaxFE)
                    ok = 1;
                break;
            case 2:
                switch (f->status12C)
                {
                default:
                    if ((f->h11E & 0xC00) && (f->status120 & 0x38000))
                        ok = 1;
                    break;
                case 0x13:
                    if (!(f->h11E & 0x800))
                        ok = 1;
                    break;
                case 0x14:
                    if (!(f->h11E & 0x400))
                        ok = 1;
                    break;
                }
                if (f->h11E & 0xF1AB)
                    ok = 1;
                break;
            case 13:
            case 14:
                ok = 1;
                break;
            }
            if (ok == 0)
            {
                set_slot_value(0x47, -1);
                return;
            }
            gWorld->pick34A[2][idx] = gWorld->item349;
            gWorld->cmdA2C8[idx][2] = gWorld->cmd2C2[0][2];
            gWorld->cmdB2CE[idx][2] = gWorld->cmd2C2[1][2];
            break;
        }
        }
        if ((target[0x76] & 6) == 4)
            gWorld->slot350[idx] = ((struct HeroActor *)target)->owner28->slotF4;
        if (gWorld->mode346 == 2)
        {
            ((struct WorkBufSaved *)gWorkBuf)->saved = (void (*)(struct MenuOwner *))state_stop_menu_obj;
            owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
            for (i = 0; i < 8; i++)
                ((struct ByteBits *)((u8 *)((struct Fig *)gWorld->slots[i]) + 0x122))->b6 = 0;
            gWorld->figMode2C0.bits.bit3 = 1;
        }
        else
        {
            set_slot_value(0x60, -1);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_active_obj_release;
            owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
            for (i = 0; i < 8; i++)
                ((struct ByteBits *)((u8 *)((struct Fig *)gWorld->slots[i]) + 0x122))->b6 = 0;
            gWorld->figMode2C0.bits.bit3 = 1;
        }
        state_status_release((struct Owner *)((struct Panel *)gWorld->statusObj));
        release_marker_object();
        spawn_linked_children();
        spawn_timer_child();
        sprite_refresh_display();
        return;
    }

    hero_select_input();
    i = slot_marker_step(0);
    if (gWorld->flags2BF.byte & 0x10)
        return;
    if (i >= 0 && !(gSys.keys[1].pressed & 0x300))
        return;
    actor = (struct HeroActor *)((u8 *)fig + 8);
    hero_actor_cancel(actor);
    switch (gWorld->mode346)
    {
    case 0:
        if (gWorld->hero33F > 1)
        {
            gWorld->count343 |= 0x80;
            set_world_mode_byte(1);
            set_world_effect(0);
            release_slot4_tiles();
            status_anim_wait();
            set_status_entry(gWorld->cursorB33E, (struct Obj *)gWorld->table31C, 0);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_cursor;
            owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
        }
        else
        {
            ((struct FigFlags7F *)((u8 *)actor + 0x77))->bit3 = 0;
            fig->target34 = NULL;
            place_at_active((struct Obj *)0xF);
            gWorld->sel347 = 0xFF;
            gWorld->cursor342 |= 0x80;
            set_world_mode_byte(0);
            status_anim_wait();
            set_status_entry(gWorld->cursorB33E, (struct Obj *)gWorld->table31C, 0);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_step;
            owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
        }
        break;
    case 1:
        gWorld->cursor344 |= 0x80;
        set_world_mode_byte(3);
        set_world_effect(1);
        status_anim_wait();
        set_status_entry(gWorld->cursorB33E, (struct Obj *)gWorld->table31C, 0);
        queue_obj_upload_entry();
        *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_pick_step;
        owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
        break;
    case 2:
        gWorld->unk345 |= 0x80;
        set_world_mode_byte(6);
        set_world_effect(2);
        status_anim_wait();
        set_status_entry(gWorld->cursorB33E, (struct Obj *)gWorld->table31C, 0);
        *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_frame;
        owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
        break;
    }
    if (gWorld->cursor342 & 0x80)
        setup_status_panel();
    set_slot_value(0x61, -1);
}
#define KEY_R 0x100
#define KEY_L 0x200

struct FlagBit3
{
    u8 lo : 3;
    u8 b3 : 1;
    u8 rest : 4;
};

struct FlagBits56
{
    u8 lo5 : 5;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 rest : 1;
};

/*
 * Battle state: the acting bro picks the target of a command that acts on both
 * bros (gWorld->marker368 is the cursor sprite over the partner). The d-pad moves
 * the target; once one is picked, confirming stores the command for this bro and
 * starts it (or buzzes when neither bro could use it: both at full HP); the cancel
 * block or R/L goes back to the command blocks.
 */
void state_hero_menu_marker(struct StateOwner *owner)
{
    struct WorldObj *bro;
    struct HeroActor *target;
    struct HeroActor *broActor;
    struct WorldObj *bro1;
    struct WorldObj *bro2;
    s32 broIndex;
    s32 blockResult;
    u8 locked;
    s32 i;

    bro = (struct WorldObj *)gWorld->active;
    target = bro->target34;
    pick_target_by_input((struct Fig *)bro, gWorld->mode2BD);
    if (target != bro->target34)
    {
        /* the target changed: update the help text, the cursor and the marker */
        target = bro->target34;
        if (target == NULL)
        {
            show_slot4_text_centered(gHeroMenuTextA[gSys.lang][0]);
            place_at_active((struct Obj *)0xF);
            ((struct FlagBit3 *)&((struct WorldObj *)gWorld->active)->flags7F)->b3 = 0;
            if (gWorld->marker368 != NULL)
                obj_detach_active(gWorld->marker368);
        }
        else
        {
            show_slot4_text_centered(gStatusTextTable[gSys.lang][2]);
            refresh_world_object((struct WorldObj *)target->owner28, 0x11);
            ((struct FlagBit3 *)&((struct WorldObj *)gWorld->active)->flags7F)->b3 = 1;
            if (gWorld->marker368 != NULL)
            {
                sprite_entry_update((struct SpriteEnt *)gWorld->marker368);
                gWorld->marker368[0x23] = 0;
                /* draw the marker just above the leader's sprite */
                *(u16 *)(gWorld->marker368 + 0x2A) = ((struct HeroActor *)gWorld->obj278)->ref->h2A + 1;
            }
        }
        hero_marker_sync();
        set_slot_value(0x5F, -1);
    }
    if (target == NULL)
        hero_actor_walk((struct HeroActor *)&bro->sprite8);
    else
        hero_actor_stand((struct HeroActor *)&bro->sprite8);
    broActor = (struct HeroActor *)&bro->sprite8;
    if ((gWorld->status.byte & 0x40) && target != NULL)
    {
        /* confirmed: remember the chosen command for this bro */
        broIndex = ~((struct WorldObj *)gWorld->active)->animIndex;
        gWorld->pick34A[2][broIndex] = gWorld->item349;
        ((struct WorldView *)gWorld)->slot2CA[broIndex][0] = gWorld->cmd2C2[0][2];
        ((struct WorldView *)gWorld)->slot2D0[broIndex][0] = gWorld->cmd2C2[1][2];
        if (gWorld->marker368 != NULL)
        {
            obj_release_node((struct SpriteObj *)gWorld->marker368);
            gWorld->marker368 = NULL;
        }
        bro1 = (struct WorldObj *)gWorld->fig[0];
        bro2 = (struct WorldObj *)gWorld->fig[1];
        /* only useful if a bro still standing is below max HP */
        if (!(((bro1->ctrl7E & 6) == 2 && (s16)bro1->hp < bro1->maxHp)
            || (bro2 != NULL && (bro2->ctrl7E & 6) == 2 && (s16)bro2->hp < bro2->maxHp)))
        {
            set_slot_value(0x47, -1);
        }
        else
        {
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_stop_menu_obj;
            owner->callback = (u32)state_free_saved_list;
            for (i = 0; i < 8; i++)
                ((struct FlagBits56 *)&((struct WorldObj *)gWorld->slots[i])->flags122)->b6 = 0;
            gWorld->figMode2C0.bits.bit3 = 1;
            state_status_release(gWorld->statusObj);
            release_marker_object();
            spawn_linked_children();
            spawn_timer_child();
            sprite_refresh_display();
        }
    }
    else
    {
        hero_select_input();
        blockResult = slot_marker_step(0);
        locked = gWorld->flags2BF.byte & 0x10;
        if (locked == 0 && (blockResult < 0 || (gSys.keys[1].pressed & (KEY_R | KEY_L))))
        {
            /* back out to the command blocks */
            if (gWorld->marker368 != NULL)
            {
                obj_release_node((struct SpriteObj *)gWorld->marker368);
                gWorld->marker368 = NULL;
            }
            hero_actor_stand(broActor);
            broActor->target2C = NULL;
            ((struct FlagBit3 *)&broActor->flags77)->b3 = 1;
            gWorld->unk345 |= 0x80;
            set_world_mode_byte(6);
            set_world_effect(2);
            status_anim_wait();
            set_status_entry(gWorld->cursorB33E, (struct Obj *)((struct WorldView *)gWorld)->entry31C, 0);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_frame;
            owner->callback = (u32)state_free_saved_list;
            if (gWorld->cursor342 & 0x80)
                setup_status_panel();
            set_slot_value(0x61, -1);
        }
    }
}
