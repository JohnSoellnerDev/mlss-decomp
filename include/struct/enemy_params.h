#ifndef GUARD_STRUCT_ENEMY_PARAMS_H
#define GUARD_STRUCT_ENEMY_PARAMS_H

#include "global.h"

/* The parameters of the field enemies' behaviours in the ROM (FieldObjAi.rec): one struct per behaviour.
 * The four entries of an array belong to the four moods in FieldObjAi.index. */

/* How an enemy wanders, loaded into FieldObjAi.params by reset_record_fields. The groups that are not in
 * the mask are left out; the behaviours below have all of these. */
struct WanderParams
{
    u16 groups; /* bit n: group n is there; bits 12-15: FieldObjEnemy.spiked */
    u16 wait[4];
    u16 speed[4];
    s8 animSpeed[4];
    s8 length[2];
    s8 stepXChance;
    s8 stepYChance;
} __attribute__((packed, aligned(2)));

/* The same with the speeds in one byte each, for load_record_fields_scaled */
struct PackedWanderParams
{
    u16 groups;
    u16 wait[4];
    s8 speed[4];
    s8 animSpeed[4];
    s8 length[2];
    s8 stepXChance;
    s8 stepYChance;
} __attribute__((packed, aligned(2)));

/* A box around the enemy, turned with it, in 16 px tiles */
struct EnemyBox
{
    s8 x0;
    s8 y0;
    s8 z0;
    s8 x1;
    s8 y1;
    s8 z1;
} __attribute__((packed));

/* An enemy that hovers up and down */
struct HoverParams
{
    u8 bobAmp;
    u8 bobSpeed;
    u16 height; /* above the ground, in 16 px units */
    u16 speed; /* how fast the height is reached */
} __attribute__((packed, aligned(2)));

/* Hovers and leaps at a bro (enemy_state_wander_run) */
struct LeapParams
{
    struct WanderParams wander;
    u16 lookInterval; /* frames between two looks for a bro */
    struct EnemyBox sight;
    struct HoverParams hover;
    u8 aimAnimSpeed[4];
    u8 aimTime[4];
    u16 leapSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait[4];
};

/* Follows a bro step by step (enemy_partner_walk_step) */
struct FollowParams
{
    struct WanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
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

/* Charges at a bro (enemy_charge_handler) */
struct ChargeParams
{
    struct WanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
    u16 hoverChance; /* percent */
    s16 hoverHeight;
    u8 riseSpeed;
    u8 fallSpeed;
    u8 hoverAnimSpeed[4]; /* the wandering while it hovers */
    u16 hoverMoveSpeed[4];
    u8 hoverLength[2];
    u8 hoverStepXChance;
    u8 hoverStepYChance;
    u16 landWait;
    u16 hoverTime;
    u8 noticeTime[4];
    u8 noticeAnimSpeed[4];
    u16 chargeSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait[4];
};

/* Dashes at a bro and shrinks (enemy_dash_to_owner_target) */
struct DashParams
{
    struct WanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
    u8 noticeAnimSpeed[4];
    u8 noticeTime[4];
    u16 dashSpeed[4];
    u8 shrinkAnimSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    s8 homeWait[4];
};

/* Chases a bro and hops at it (enemy_aim_and_move) */
struct BumpParams
{
    struct WanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
    u8 filler22[8];
    u8 chaseAnimSpeed[4];
    u16 chaseSpeed[4];
    u8 chaseTime[4];
    u8 hopHeight[4];
    u16 hopSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait[4];
};

/* Swings its body around itself (enemy_after_step_906c) */
struct SwingParams
{
    struct WanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
    u8 poseAnimSpeed[4];
    s8 poseTime[4];
    u16 swingTime[4];
    u16 swingSpeed[4];
    u16 returnSpeed[4];
    u16 shrinkStep[4];
    u8 wait[4];
};

/* Mirrors a bro's way (enemy_chase_step) */
struct MirrorParams
{
    struct WanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
    u8 noticeAnimSpeed[4];
    u8 noticeTime[4];
    u8 filler2A[4];
    u16 chaseSpeed[4];
    u8 filler36[8];
    u8 wait[4];
};

/* Jumps on a bro with its body (enemy_jump_partner) */
struct JumpParams
{
    struct WanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
    u8 filler22[8];
    u8 noticeTime[4];
    u16 fallDelay;
    u16 riseSpeed;
    u16 jumpTime;
    u16 jumpSpeed;
    u16 returnSpeed;
};

/* Pushes the bros, then leaps at one (enemy_push_by_mode, enemy_start_chase) */
struct PushParams
{
    struct WanderParams wander;
    s16 mode; /* 0: collides, 1: collides or wanders, else wanders */
    u16 lookInterval;
    struct EnemyBox sight;
    u8 noticeTime[4];
    u8 leapHeight[4];
    u16 leapSpeed[4];
    u8 homeAnimSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait[4];
};

/* Comes out next to a bro, throws its body and runs away (enemy_chase_partner) */
struct AmbushParams
{
    u8 filler0[6];
    u8 waitAnimSpeed[4];
    u8 shakeTime[4];
    u8 runTime[4];
    u8 aimAnimSpeed[4];
    u8 aimTime[4];
    u16 throwSpeed[4];
};

/* Hops on the spot, then leaps at a bro (enemy_guard_aim) */
struct GuardParams
{
    struct WanderParams wander;
    u16 unk1A;
    u16 unk1C;
    u8 hops[4];
    u8 hopHeight[4];
    u16 hopSpeed[4];
    u16 leapSpeed[4];
    u16 homeSpeed[4];
    u8 homeWait;
};

#endif // GUARD_STRUCT_ENEMY_PARAMS_H
