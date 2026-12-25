#ifndef GUARD_STRUCT_BATTLE_WORK_H
#define GUARD_STRUCT_BATTLE_WORK_H

#include "global.h"
#include "struct/unpack_job.h"
#include "struct/actor_part.h"
#include "struct/part_template.h"
#include "struct/wipe_task.h"
#include "struct/sprite_node.h"
#include "struct/task.h"
#include "struct/vec.h"

/* An entry of the list of the tile blocks a battle has loaded; the list grows downwards */
struct BlockListEntry
{
    u16 id; /* of the sprite, 0: the entry is free */
    void *block;
};

/* An entry of the tile upload stack (World.uploadTop): packed tiles that go to VRAM */
struct DispEntry
{
    u16 mode  : 2; /* UPLOAD_* */
    s16 tiles : 14;
    u16 srcOffset; /* where in the unpacked data the copy starts */
    void *dst;
    struct UnpackJob job;
};

/* DispEntry.mode */
#define UPLOAD_NONE 0 /* unpacked straight into VRAM */
#define UPLOAD_CPU  1
#define UPLOAD_DMA  2

/* The numbers of a flight (battle/bros/flee.c): the heroes run while A and B are pressed, lose coins on the
 * way and stumble now and then */
struct FleeTuning
{
    s32 speedFactor;    /* 3 if the hero is at least as fast as the enemies' average, else 2 */
    s32 speedRatio;     /* the hero's speed over the enemies', 1-4 (not used) */
    s32 coinDelay;      /* frames between two coins, */
    s32 coinDelayRange; /* plus a random number below this */

    s32 stumbleFrames; /* length of a stumble, */
    s32 stumbleStep;   /* plus 0-2 times this */
    s32 stumbleCoins;  /* coins lost in it */
    u8 filler1C[0x28 - 0x1C];

    s32 runBase; /* how far a button press gets the hero */
    s32 runRandom;
};

/* A hero's six stats (the 16-bit bit-fields store the value before working out the address, as the
 * game does) */
struct LevelUpStats
{
    u16 hp     : 16;
    u16 bp     : 16;
    u16 pow    : 16;
    u16 def    : 16;
    u16 speed  : 16;
    u16 stache : 16;
};

union LevelUpStatList
{
    struct LevelUpStats stat;
    u16 list[6];
};

#define BONUS_DIGIT_COUNT 10

/* gWorkBuf: the memory of a battle besides struct World */
struct BattleWork
{
    struct ActorPart parts[8];          /* World.slots */
    struct Actor fixedObjs[8];          /* taken by number: the slots 8-15 of the scripts (WORK_SLOT_ACTOR) */
    struct Actor objPool[16];           /* actor_spawn */
    struct TaskNode tasks[72];          /* World.taskFree */
    struct SpriteNode spriteNodes[128]; /* World.nodePool, also the number popups */
    struct DrawNode drawNodes[16];      /* World.nodeFree */

    struct PartTemplate templates[6]; /* of the enemies in World.slots 0-5 */
    struct BlockListEntry blocks[48];
    struct DispEntry uploads[16];
    u16 oamRows[64][5]; /* y, attr0, x, attr1 with the layer bits, tile */
    u16 frameLists[0x44];
    u16 savedPalettes[32][16];

    union
    {
        u32 windows[2][160];    /* the window's edges on each line; lineBuffer picks one */
        u8 scroll[2][160 * 16]; /* the BG scroll registers for each line */

        struct
        {
            u8 filler0[0xF80];
            u8 animTiles[2 * 16][0x20]; /* animations of 2 frames of 8 tiles */
            u8 fillerF80[0x80];
        } tiles;
    } lines;

    struct Vec3 points[32]; /* World.pointCount of them */

    struct FleeTuning flee; /* shares its place with the tiles (WORK_TILES) */
    u8 tiles[0x39A0 - sizeof(struct FleeTuning)];

    union
    {
        union LevelUpStatList stats;
        struct WipeCircle wipeCircle; /* of the game over wipe */
    } before;                         /* the level-up */

    union LevelUpStatList after;
    union LevelUpStatList gains;
    u8 bonusDigits[BONUS_DIGIT_COUNT]; /* the bonus roulette */
    u16 beatenIds[4]; /* gPartTemplates index of each kind of enemy beaten (World.beatenKinds) */
    u8 beatenCounts[4];
    u8 rewardCounts[4];                    /* of each item won */
    u16 rewards[4];                        /* World.status.count of them: kind << 7 | index, sorted */
    void (*savedState)(struct TaskNode *); /* the battle state to go back to */
};

/* 0x39A0 bytes for tiles; World.tileBank starts at the first 32-byte boundary in it */
#define WORK_TILES ((u8 *)&gWorkBuf->flee)

/* The object of slot 8-15 of the scripts; slots 0-7 are WORLD_SLOT_ACTOR */
#define WORK_SLOT_ACTOR(idx) (gWorkBuf->fixedObjs + (idx) - 8)

extern struct BattleWork *gWorkBuf;

#endif /* GUARD_STRUCT_BATTLE_WORK_H */
