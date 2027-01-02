#ifndef GUARD_STRUCT_ENEMY_PARAMS_H
#define GUARD_STRUCT_ENEMY_PARAMS_H

#include "global.h"
#include "struct/box.h"
#include "struct/sensor.h"

/* The last argument of the functions that start a move: is the target a place on the map or a distance? */
#define MOVE_ABSOLUTE false
#define MOVE_RELATIVE true

/* The parameters of the field enemies' behaviors in the ROM (FieldObjAi.tables[AI_PARAMS]): one struct per
 * species. The four entries of an array belong to the four moods in FieldObjAi.index. */

/* Which groups of values follow at the start of WanderParams */
enum WanderGroup
{
    WANDER_WAIT = 1,
    WANDER_SPEED = 2,
    WANDER_ANIM_SPEED = 4,
    WANDER_JUMP_SPEED = 8,
    WANDER_JUMP_GRAVITY = 0x10,
    WANDER_LENGTH = 0x20,
    WANDER_CHANCE = 0x40,
    WANDER_SPIKED = 0xF000
};

/* How an enemy wanders, loaded into FieldObjAi.params by enemy_load_wander_raw. The groups that are not in
 * the mask are left out; the behaviors below have all of these. */
struct WanderParams
{
    u16 groups; /* enum WanderGroup; bits 12-15: Enemy.spiked */
    u16 wait[4];
    u16 speed[4];
    s8 animSpeed[4];
    s8 length[2];
    s8 stepChance[2];
} __attribute__((packed, aligned(2)));

/* The same with the speeds in one byte each, for enemy_load_packed_wander */
struct PackedWanderParams
{
    u16 groups;
    u16 wait[4];
    s8 speed[4];
    s8 animSpeed[4];
    s8 length[2];
    s8 stepChance[2];
} __attribute__((packed, aligned(2)));

/* WanderParams with all of the groups: for the enemies that hop */
struct JumpWanderParams
{
    u16 groups;
    u16 wait[4];
    u16 speed[4];
    s8 animSpeed[4];
    u16 jumpSpeed[4];
    u16 jumpGravity[4];
    s8 length[2];
    s8 stepChance[2];
} __attribute__((packed, aligned(2)));

/* A box around the enemy, turned with it, in cells. The enemies that load it with enemy_load_box_oriented
 * have another order: left, behind, below, right, ahead, above. */
struct EnemyBox
{
    s8 left;
    s8 ahead;
    s8 above;
    s8 right;
    s8 behind;
    s8 below;
} __attribute__((packed));

/* The beginning of most of the behaviors below */
struct SightParams
{
    WanderParams wander;
    u16 lookInterval; /* frames between two looks for a bro */
    EnemyBox sight;
};

/* An enemy that hovers up and down */
struct HoverParams
{
    u8 bobAmp;
    u8 bobSpeed;
    u16 height; /* above the ground, in 16 px units */
    u16 speed;  /* how fast the height is reached */
} __attribute__((packed, aligned(2)));

/* Hops around; the Super Fly after a bro as well */
struct FlyParams
{
    JumpWanderParams wander;
    u16 chaseGroups; /* as WanderParams.groups, for the next five */
    u16 chaseWait[4];
    u16 chaseSpeed[4];
    s8 chaseAnimSpeed[4];
    u16 chaseJumpSpeed[4];
    u16 chaseJumpGravity[4];
    s8 chaseArea[4]; /* left, top, right, bottom (enemy_load_area_bytes) */
};

/* Comes up around a bro (sworm_load_orbit) */
struct SwormParams
{
    u16 groups; /* as WanderParams.groups, for the next three */
    u16 wait[4];
    s8 speed[4];
    s8 animSpeed[4];
    u16 holdTimes[4];
    s8 radii[4];
    s8 sectorWeights[8]; /* how likely it is to come up in each eighth of the circle */
};

/* Hovers over its home and dives at a bro */
struct ParabeanieParams
{
    WanderParams wander;
    u16 lookInterval; /* frames between two looks for a bro */
    EnemyBox sight;
    HoverParams hover;

    u8 aimAnimSpeed[4];
    u8 aimTime[4];
    u16 leapSpeed[4];

    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait[4];
};

/* Runs up to a bro step by step */
struct TanoombaParams
{
    WanderParams wander;
    u16 lookInterval;
    EnemyBox sight;

    u8 noticeAnimSpeed[4];
    u8 noticeTime[4];
    u8 walkAnimSpeed[4];
    u8 walkTime[4];
    u16 dashSpeed[4];
    u16 walkSpeed[4];

    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait[4];
};

/* Charges at a bro; now and then it wanders while it hovers */
struct BobOmbParams
{
    WanderParams wander;
    u16 lookInterval;
    EnemyBox sight;

    u16 litChance; /* percent */
    s16 swellScale;
    u8 swellTime;
    u8 shrinkTime;

    u8 litAnimSpeed[4]; /* the wandering while it hovers */
    u16 litSpeed[4];
    u8 litLength[2];
    u8 litStepXChance;
    u8 litStepYChance;
    u16 litTime;
    u16 litPause;

    u8 noticeTime[4];
    u8 noticeAnimSpeed[4];
    u16 chargeSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait[4];
};

/* Goes into its shell and dashes at a bro */
struct TroopeaParams
{
    WanderParams wander;
    u16 lookInterval;
    EnemyBox sight;

    u8 noticeAnimSpeed[4];
    s8 noticeTime[4];
    u16 dashSpeed[4];
    u8 shrinkAnimSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    s8 homeWait[4];
};

/* Chases a bro through the air and hops at them */
struct CheepCheepParams
{
    WanderParams wander;
    u16 lookInterval;
    EnemyBox sight;
    TileReach chaseReach; /* a bro this near is chased */
    TileReach hopReach;   /* it hops once the bro is further away than this */

    u8 chaseAnimSpeed[4];
    u16 chaseSpeed[4];
    u8 chaseTime[4];
    u8 hopHeight[4];
    u16 hopSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait[4];
};

/* Lets its star circle toward a bro */
struct StarkissParams
{
    WanderParams wander;
    u16 lookInterval;
    EnemyBox sight;

    u8 poseAnimSpeed[4];
    s8 poseTime[4];
    u16 swingTime[4];
    u16 swingSpeed[4];
    u16 returnSpeed[4];
    u16 shrinkStep[4];
    u8 wait[4];
};

/* Throws itself at the far side of a bro */
struct ChuckGuyParams
{
    WanderParams wander;
    u16 lookInterval;
    EnemyBox sight;
    u8 noticeAnimSpeed[4];
    u8 noticeTime[4];
    u8 jumpAnimSpeed[4];
    u16 chaseSpeed[4];
    u16 jumpGravity[4];
    u8 wait[4];
};

enum GoomdiverDive
{
    DIVE_SPEED_UP,   /* added to its speed downwards each frame */
    DIVE_SPEED_DOWN, /* the speed it starts with */
    DIVE_TIME,
    DIVE_SPEED
};

/* Its shadow (the body) appears ahead of a bro, then it dives there */
struct GoomdiverParams
{
    JumpWanderParams wander;
    u8 noticeTime[4];

    u16 dive[4]; /* enum GoomdiverDive */
    u16 returnSpeed;
};

/* Wanders around the bros, then leaps at one */
struct VirusParams
{
    WanderParams wander;
    s16 mode; /* how it wanders: 0 along one axis, 1 along one or diagonally, else diagonally */
    u16 lookInterval;
    EnemyBox sight;
    u8 noticeTime[4];
    u8 leapHeight[4];

    u16 leapSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait[4];
};

/* Comes out next to a bro, throws its body and disappears */
struct AnubooParams
{
    EnemyBox sight;
    u8 waitAnimSpeed[4];
    u8 shakeTime[4];
    u8 runTime[4];
    u8 aimAnimSpeed[4];
    u8 aimTime[4];
    u16 throwSpeed[4];
};

/* Hops on the spot, then leaps at a bro */
struct GrittyGoombaParams
{
    WanderParams wander;
    u16 unused1A[2];
    u8 hops[4];
    u8 hopHeight[4];
    u16 hopSpeed[4];
    u16 leapSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait;
    u8 unused3F[3]; /* those of the other moods, it seems */
};

/* Hovers, rises over a bro and drops on them */
struct ParatroopeaParams
{
    WanderParams wander;
    u16 lookInterval;
    EnemyBox sight;
    HoverParams hover;

    u8 riseAnimSpeed[4];
    u16 riseSpeed[4];
    u8 riseHeight[4]; /* above the bro, in 16 px units */
    u8 strikeAnimSpeed[4];
    u16 strikeSpeed[4];

    u8 fallAnimSpeed[4];
    u8 fallWait[4];
    u16 fallSpeed[4];
    u8 fallGravity[4];
    u16 climbSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait[4];
};

/* Lands where the Lakipea threw it and rushes at a bro */
struct SharpeaParams
{
    WanderParams wander;
    u16 lookInterval;
    EnemyBox sight;
    u16 riseHeight[4];
    u16 riseSpeed[4];
    u8 rushAnimSpeed[4];
    u16 rushSpeed[4];
    u8 wait[4];
};

/* Hovers after a bro and throws its Sharpeas */
struct LakipeaParams
{
    HoverParams hover;
    u16 followSpeed[4];
    u16 sendSpeed[4]; /* while it sends one out */
    u8 wait[4];
    u8 followAnimSpeed[4];
    u8 sendAnimSpeed[4];
    u8 sendBox[4][4]; /* a bro in here has one sent at them: left, top, right, bottom in 16 px tiles */
};

/* Hops from place to place and at the bros */
struct BlooperParams
{
    WanderParams wander;
    u16 lookInterval; /* not read, and neither is its sight */
    EnemyBox sight;
    u8 filler22[4]; /* unknown */
    u16 hopSpeed[4];
    u8 hopLength[4];
    u16 fallSpeed[4];
};

/* The Spiny that chases: dashes at a bro who comes near */
struct SpinyParams
{
    WanderParams wander;
    EnemyBox sight;
    u16 chaseGroups; /* as WanderParams.groups, for the next three */
    u16 chaseWait[4];
    u16 chaseSpeed[4];
    s8 chaseAnimSpeed[4];
    EnemyBox attack;
};

/* Pestnut, Laser Snifit, Dry Bones: walks up to a bro and attacks once near */
struct HuntParams
{
    PackedWanderParams wander;
    u16 lookInterval;
    EnemyBox sight;
    PackedWanderParams chase; /* or how its body moves */
    EnemyBox attack;
    s8 throwSpeed[4];
};

/* Walks up to a bro and dashes at them; sometimes lies down after it */
struct BeanieParams
{
    PackedWanderParams wander;
    u16 lookInterval;
    EnemyBox sight;
    u16 chaseGroups;
    u16 chaseWait[4];
    s8 chaseSpeed[4];
    s8 chaseAnimSpeed[4];

    EnemyBox attack;
    s16 glideChance; /* percent */
    u16 glideWait[4];
    PackedWanderParams glide;
};

/* Dives at a bro and goes up again (hidden_blooper_first_dive) */
struct DiveParams
{
    u8 appearAnimSpeed[4];
    u8 diveAnimSpeed[4];
    u16 diveSpeed[4];
    u8 diveLength[4];
    u16 dropSpeed[4];

    u8 chaseAnimSpeed[4];
    u16 chaseSpeed[4];
    u8 chaseLength[4];
    u16 sinkSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeLength[4];
    u16 leaveSpeed[4];

    u8 leaveAnimSpeed[4];
    u8 leaveWait[4];
};

/* Throws ice at a bro */
struct IceSnifitParams
{
    WanderParams wander;
    u8 filler1A[8]; /* unknown */
    u16 walkSpeed[2];
    u8 filler26[2]; /* unknown */
    EnemyBox sight;

    u8 throwAnimSpeed[2];
    u16 throwSpeed[2];
    s8 longThrowChance; /* percent */
    u8 filler35;        /* unknown */
    s8 throwWait;
    s8 longThrowWait;

    u16 riseSpeed[2]; /* of what it throws up into the air */
    u8 riseWait[2];
    u16 fallGravity[2];
    u8 fallSpeed[2];
};

/* Stays in its zone and gets faster the longer it chases a bro */
struct BooParams
{
    s16 speed[4];
    s8 animSpeed[4];
    s16 jumpSpeed[4];
    s8 wait[4];
    u16 startMood;
    s16 chaseTime; /* frames of a chase that make it faster */
    u16 moodStep;
    s16 maxMood;
};

/* Wanders with its body, which hops along on its own */
struct MagikoopaParams
{
    WanderParams wander;
    u8 filler1A[2]; /* unknown */
    u16 bodyJumpSpeed[4];
    s8 bodyJumpGravity[4];
    s8 bodyAnimSpeed[4];
    s8 bodyWait[4];
    u16 bodySpeed[4];
};

/* Runs after a bro from one of its states to the next */
struct SandCheepParams
{
    WanderParams wander;
    u8 filler1A[0xE]; /* unknown */
    u16 chaseSpeed[4];
};

/* Comes up next to a bro and strikes; the first groups are loaded into FieldObjSeek */
struct GlurpParams
{
    u16 speed[4];
    u16 homeSpeed[4];
    s8 waitAnimSpeed[4];
    s8 moveAnimSpeed[4];
    s8 unused18[2];
    s8 homeAnimSpeed[2];
    s8 strikeAnimSpeed[4];
    s8 growSpeed[4];
    u8 straightChance[2]; /* percent: how often it goes straight to the bro, else along one axis */
};

/* Keeps level with a bro and shoots at them */
struct GunnerGuyParams
{
    u16 speed[4];
    s8 animSpeed[4];
    u16 shotSpeed[4];
    u16 shotFallSpeed[4];
    u16 shotFallingSpeed[4];
    s8 wait[4];
};

/* Where a box is in the parameters (enemy_load_box), in bytes */
enum ParamsBox
{
    SIGHT_BOX = 28, /* SightParams, SharpeaParams and ChuckGuyParams */
    CHEEP_CHEEP_CHASE_REACH = 34,
    CHEEP_CHEEP_HOP_REACH = 38,
    LAKIPEA_SEND_BOX = 34,
    VIRUS_SIGHT = 30,
    ANUBOO_SIGHT = 0
};

/* Where a group of numbers is in the parameters (enemy_load_wander, enemy_load_timer and the like), in u16 */
enum ParamsGroup
{
    HUNT_LOOK_INTERVAL = 11,
    HUNT_CHASE = 15,
    BEANIE_GLIDE_WAIT = 28,
    BEANIE_GLIDE = 32,
    SPINY_CHASE = 16
};

#endif /* GUARD_STRUCT_ENEMY_PARAMS_H */
