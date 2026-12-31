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

/* BattleWork.scratch in a flight (battle/bros/flee.cpp): the heroes run while A and B are pressed, lose
 * coins on the way and stumble now and then */
enum FleeScratch
{
    FLEE_SPEED_FACTOR,     /* 3 if the hero is at least as fast as the enemies' average, else 2 */
    FLEE_SPEED_RATIO,      /* the hero's speed over the enemies', 1-4 (not used) */
    FLEE_COIN_DELAY,       /* frames between two coins, */
    FLEE_COIN_DELAY_RANGE, /* plus a random number below this */

    FLEE_STUMBLE_FRAMES, /* length of a stumble, */
    FLEE_STUMBLE_STEP,   /* plus 0-2 times this */
    FLEE_STUMBLE_COINS,  /* coins lost in it */

    FLEE_RUN_BASE = 10, /* how far a button press gets the hero */
    FLEE_RUN_RANDOM
};

/* A hero's six stats (the 16-bit bit-fields store the value before working out the address, as the
 * game does) */
struct LevelUpStats
{
    u32 hp     : 16;
    u32 bp     : 16;
    u32 pow    : 16;
    u32 def    : 16;
    u32 speed  : 16;
    u32 stache : 16;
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
    struct Actor fixedObjs[8];          /* taken by number: the slots 8-15 of the scripts */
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

    s32 scratch[0x39A0 / 4]; /* for the flight, the tiles of World.tileBank and the map of the page turn */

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
    u16 rewards[4];                        /* World.iconCount of them: kind << 7 | index, sorted */
    void (*savedState)(struct TaskNode *); /* the battle state to go back to */
};

extern struct BattleWork *gWorkBuf;

#endif /* GUARD_STRUCT_BATTLE_WORK_H */
