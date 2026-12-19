#ifndef GUARD_STRUCT_ENEMY_H
#define GUARD_STRUCT_ENEMY_H

#include "global.h"
#include "struct/enemy_fn.h"

/* Enemy.unk33C as bits */
struct EnemyUnk33CBits
{
    u8 bit0 : 1;
    u8 field1 : 2;
    u8 unused3 : 5;
} __attribute__((packed));

union EnemyUnk33CByte
{
    u8 byte;
    struct EnemyUnk33CBits bits;
} __attribute__((packed));

/* Enemy.unk214 as bits */
struct EnemyUnk214Bits
{
    u8 mode : 3;
    u8 unused3 : 5;
} __attribute__((packed));

union EnemyUnk214Byte
{
    u8 byte;
    struct EnemyUnk214Bits bits;
} __attribute__((packed));

/* Enemy.unk20D as bits */
struct EnemyUnk20DBits
{
    u8 unused0 : 2;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 unused4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 unused7 : 1;
} __attribute__((packed));

union EnemyUnk20DByte
{
    u8 byte;
    struct EnemyUnk20DBits bits;
} __attribute__((packed));

/* Enemy.unk20E as bits */
struct EnemyUnk20EBits
{
    u8 unused0 : 2;
    u8 bit2 : 1;
    u8 unused3 : 5;
} __attribute__((packed));

union EnemyUnk20EByte
{
    u8 byte;
    struct EnemyUnk20EBits bits;
} __attribute__((packed));

/* Enemy.unk210 as bits */
struct EnemyUnk210Bits
{
    u8 unused0 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 unused7 : 1;
} __attribute__((packed));

union EnemyUnk210Byte
{
    u8 byte;
    struct EnemyUnk210Bits bits;
} __attribute__((packed));

struct Enemy
{
    u8 filler0[0x2 - 0x0];
    u8 unk2;
    u8 filler3[0xC - 0x3];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 unk24;
    u8 unk25;
    u8 filler26[0x28 - 0x26];
    struct Enemy *unk28;
    struct Enemy *unk2C;
    u8 filler30[0x34 - 0x30];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    u8 filler40[0x4C - 0x40];
    u8 unk4C;
    u8 filler4D[0x52 - 0x4D];
    u16 unk52;
    u8 unk54;
    u8 filler55[0xF8 - 0x55];
    u16 unkF8; /* 0x800: moving towards targetX/targetY */
    u8 fillerFA[0x100 - 0xFA];
    u16 wanderDist[4]; /* move speeds to pick from (unk1D0 is the pick) */
    u16 unk108[4]; /* sprite palettes going with each speed */
    u16 unk110[4]; /* jump speeds going with each speed (obj_try_start_jump) */
    u16 unk118[4]; /* jump gravities going with each speed */
    u16 unk120[4]; /* hop heights going with each speed (obj_try_start_hop), pixels */
    u16 unk128[4]; /* the waits (frames) to pick from at random after a move; 0: no wait */
    s16 unk130[2]; /* move lengths to pick from, pixels */
    u16 linkIndex;
    u8 unk136; /* bit 0: keep a whole move length clear of the area's edges (obj_random_offset) */
    u8 unk137;
    s16 unk138; /* unk138-unk13E: the area's top, bottom, left and right edge, pixels */
    s16 unk13A;
    s16 unk13C;
    s16 unk13E;
    u8 unk140;
    u8 unk141;
    u8 filler142[0x198 - 0x142];
    EnemyFn unk198;
    EnemyFn unk19C;
    EnemyFn unk1A0[2];
    EnemyFn prep; /* a wander set-up step (start_wander_b) */
    EnemyFn unk1AC; /* the handler to go on to once the wait (unk1D2) is over */
    struct Record *rec;
    s16 *sensor;
    s16 vecX; /* unk1B8/unk1BA: point of a move back (obj_random_pose_short), pixels */
    s16 vecY;
    u16 unk1BC;
    s16 unk1BE;
    s32 zSpan; /* length of the current move (24.8); jumps: z distance */
    u16 unk1C4; /* unk1C4-unk1C8: position (pixels, z with unk18) when the last move started */
    u16 unk1C6;
    u16 unk1C8;
    u8 filler1CA[0x1CC - 0x1CA];
    s32 moveFrames; /* start_move_to: the frames the move takes; the step moves: its length */
    u16 index;
    u16 unk1D2; /* wait timer: tick_store counts it down, then goes on to unk1AC */
    u16 unk1D4;
    u8 unk1D6;
    u8 filler1D7;
    u8 unk1D8; /* bit 0: a party member is in reach, bit 1: seek along an axis, bit 2: z step running */
    u8 unk1D9;
    u8 filler1DA[0x1DC - 0x1DA];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 homeDZ;
    u8 filler1EC[0x200 - 0x1EC];
    struct Enemy *unk200;
    struct Enemy *unk204;
    u8 unk208;
    u8 filler209[0x20C - 0x209];
    u8 unk20C;
    union EnemyUnk20DByte unk20D;
    union EnemyUnk20EByte unk20E;
    u8 unk20F;
    union EnemyUnk210Byte unk210;
    u8 filler211;
    u8 unk212;
    u8 unk213;
    union EnemyUnk214Byte unk214;
    u8 unk215;
    u8 unk216;
    u8 unk217;
    u8 filler218[0x239 - 0x218];
    u8 unk239;
    u8 filler23A;
    u8 unk23B;
    u8 filler23C[0x23E - 0x23C];
    u16 unk23E; /* move speed */
    u8 filler240[0x242 - 0x240];
    s16 vx; /* unk242/unk244: velocity x/y */
    s16 vy;
    u8 filler246[0x248 - 0x246];
    s32 unk248; /* deceleration per frame of an approach move (obj_start_hop); a jump's gravity */
    s32 unk24C; /* unk24C/unk250: height (posZ + unk18) and unk18 when the hop/jump started */
    s32 unk250;
    s32 unk254; /* speed a hop/jump started with */
    s32 jumpVz; /* a jump's vertical speed, less unk248 every frame (obj_jump_arc_step) */
    s32 jumpFrames; /* frames into the hop/jump, -1 when none is under way */
    u8 filler260[0x272 - 0x260];
    u16 unk272[6];
    u8 filler27E[0x282 - 0x27E];
    u8 unk282;
    u8 unk283;
    u8 filler284[0x290 - 0x284];
    u8 *layer290;
    struct Sprite *sprite;
    u8 filler298[0x2B4 - 0x298];
    u8 unk2B4;
    u8 unk2B5;
    u8 unk2B6;
    u8 filler2B7[0x2BC - 0x2B7];
    s32 startX; /* where the current move started (some step moves: their speed) */
    s32 startY;
    s32 unk2C4;
    s32 orbitCenZ;
    s32 targetX; /* where the current move ends */
    s32 targetY;
    s32 unk2D4;
    s16 unk2D8; /* unk2D8/unk2DA: move step x/y */
    s16 unk2DA;
    s16 unk2DC;
    u16 steps; /* frames of the current move (counted up by the step moves) */
    u16 unk2E0; /* move duration in frames */
    u8 filler2E2[0x2E4 - 0x2E2];
    s32 unk2E4;
    s32 unk2E8;
    s32 unk2EC;
    u32 unk2F0;
    u32 unk2F4;
    s16 unk2F8;
    s16 swayPhase; /* 8.8: the sprite frame while swaying */
    u8 filler2FC[0x304 - 0x2FC];
    void *map;
    u8 filler308[0x30A - 0x308];
    u16 unk30A; /* swaying: added to swayPhase each frame; hovering: the rise step */
    u16 unk30C;
    u16 unk30E;
    u16 unk310;
    u8 filler312[0x328 - 0x312];
    u32 unk328;
    u32 unk32C;
    u8 filler330[0x338 - 0x330];
    u8 *methods;
    union EnemyUnk33CByte unk33C;
    u8 unk33D;
    u8 unk33E;
    u8 filler33F[0x344 - 0x33F];
    struct Enemy *body;
};

#endif // GUARD_STRUCT_ENEMY_H
