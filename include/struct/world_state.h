#ifndef GUARD_STRUCT_WORLD_STATE_H
#define GUARD_STRUCT_WORLD_STATE_H

#include "global.h"

// The world state gWorld points to, as far as world_main_frame uses it.
struct WorldState
{
    u8 filler0[0x7 - 0x0];
    u8 unk7;
    u8 filler8[0xA - 0x8];
    u8 modeA : 2; /* set to 2 by state_prepare_world */
    u8 unkA_hi : 6;
    u8 fillerB[0x10 - 0xB];
    u8 holdTimer; /* frames left to wait while the system holds the display */
    u8 filler11[0x20 - 0x11];
    u32 stateTask; /* the block the state functions get */
    void (*state)(u32 *);
    u8 filler28[0x40 - 0x28];
    void *taskLists[4]; /* run at different points of the frame */
    u8 filler50[0x58 - 0x50];
    struct WorldPart *parts[8];
    u8 *objList; /* the world's objects, linked through their first word */
    struct WorldUnk7C *unk7C;
    u8 *bro1;
    u8 *bro2;
    u8 filler88[0x1F0 - 0x88];
    u8 *tileBank; /* 32-byte aligned, in gWorkBuf */
    u8 filler1F4[0x244 - 0x1F4];
    void *taskState; /* free_task_state */
    void *menuObj; /* menu_obj_free */
    void *mapObj; /* sync_obj_impulse, destroy_map_obj */
    void *slotBlocks; /* free_slot_blocks, restore_display */
    u8 filler254[0x25C - 0x254];
    void *savedIrq2; /* IRQ 2 callback to put back when the world ends */
    u8 filler260[0x2B0 - 0x260];
    u32 frameCount;
    u16 buzzKeys; /* newly pressed keys that only play the "can't" sound */
    u16 unk2B6; /* from unk2D8 (world_init) */
    u8 unk2B8;
    u8 unk2B9;
    u8 unk2BA;
    u8 unk2BB; /* set to 1 by world_begin_scene */
    u8 filler2BC[0x2BE - 0x2BC];
    u8 unk2BE_0 : 1;
    u8 unk2BE_lo : 5;
    u8 keyBit0 : 1; /* copies of gSys unk3E bits 0 and 1 */
    u8 keyBit1 : 1;
    u8 filler2BF;
    u8 unk2C0_lo : 6;
    u8 bro2Pose : 2; /* from bro2's byte 0x12C: 0xC -> 1, 0xD -> 2, else 0 */
    u8 flags2C1; /* bit 3: START/SELECT allowed */
    u8 filler2C2[0x2D8 - 0x2C2];
    struct WorldUnk2D8 *unk2D8;
    u8 filler2DC[0x2F0 - 0x2DC];
    void *objHook; /* reset_obj_hook */
    u8 filler2F4[0x2F8 - 0x2F4];
    u8 paused; /* nonzero: the state and the objects don't run */
    u8 filler2F9[0x32C - 0x2F9];
    u8 unk32C[21]; /* indices of the gParty bytes at 0x8A.. that are set (not 0 or 0xFF) */
    u8 unk341; /* how many unk32C holds */
    u8 filler342[0x34A - 0x342];
    u8 unk34A[2]; /* four bytes per brother, reset by state_prepare_world */
    u8 unk34C[2];
    u8 unk34E[2];
    u8 unk350[2];
    u8 filler352[0x354 - 0x352];
};

#endif // GUARD_STRUCT_WORLD_STATE_H
