#ifndef GUARD_STRUCT_ENEMY_PARAMS_H
#define GUARD_STRUCT_ENEMY_PARAMS_H

#include "global.h"
#include "struct/sensor.h"

/* The parameters of the field enemies' behaviours in the ROM (FieldObjAi.rec): one struct per behaviour.
 * The four entries of an array belong to the four moods in FieldObjAi.index. */

/* Where in the parameters load_record_fields and the like start, in u16 */
#define PARAM_INDEX(type, member) (OFFSET_OF(type, member) / 2)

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

/* The beginning of most of the behaviours below */
struct SightParams
{
    struct WanderParams wander;
    u16 lookInterval; /* frames between two looks for a bro */
    struct EnemyBox sight;
};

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
    s8 noticeTime[4];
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
    struct TileReach chaseReach; /* a bro this near is chased */
    struct TileReach hopReach; /* it hops once the bro is further away than this */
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
    u8 jumpAnimSpeed[4];
    u16 chaseSpeed[4];
    u16 jumpGravity[4];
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
    struct EnemyBox sight;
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

/* Hovers, rises over a bro and drops on it (enemy_hop_jump_to_partner) */
struct StompParams
{
    struct WanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
    struct HoverParams hover;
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

/* Rises from the ground, then runs at a bro (enemy_approach_partner) */
struct RushParams
{
    struct WanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
    u16 riseHeight[4];
    u16 riseSpeed[4];
    u8 rushAnimSpeed[4];
    u16 rushSpeed[4];
    u8 wait[4];
};

/* Hovers after a bro and sends out the others of its group (enemy_switch_to_free_partner) */
struct GroupParams
{
    struct HoverParams hover;
    u16 followSpeed[4];
    u16 sendSpeed[4]; /* while it sends one out */
    u8 wait[4];
    u8 followAnimSpeed[4];
    u8 sendAnimSpeed[4];
    u8 sendBox[4][4]; /* a bro in here has one sent at them: left, top, right, bottom in 16 px tiles */
};

/* Hops from place to place and at the bros (enemy_hop_to_partner) */
struct DropParams
{
    u8 filler0[0x26];
    u16 hopSpeed[4];
    u8 hopLength[4];
    u16 fallSpeed[4];
};

/* Attacks a bro that comes near (enemy_contact_check_state) */
struct ContactParams
{
    struct WanderParams wander;
    struct EnemyBox sight;
    u16 chaseGroups; /* as WanderParams.groups, for the next three */
    u16 chaseWait[4];
    u16 chaseSpeed[4];
    s8 chaseAnimSpeed[4];
    struct EnemyBox attack;
};

/* Walks up to a bro and attacks it once it is near (enemy_wait_spot_owner, seek_partner) */
struct HuntParams
{
    struct PackedWanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
    struct PackedWanderParams chase; /* or how its body moves */
    struct EnemyBox attack;
    s8 throwSpeed[4];
};

/* Walks up to a bro and sometimes glides at it (random_branch_state) */
struct GlideParams
{
    struct PackedWanderParams wander;
    u16 lookInterval;
    struct EnemyBox sight;
    u16 chaseGroups;
    u16 chaseWait[4];
    s8 chaseSpeed[4];
    s8 chaseAnimSpeed[4];
    struct EnemyBox attack;
    s16 glideChance; /* percent */
    u16 glideWait[4];
    struct PackedWanderParams glide;
};

/* Dives at a bro and goes up again (enemy_follow_or_hop) */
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

/* Throws things at a bro (ai_face_target_tick) */
struct ThrowParams
{
    u8 filler0[0x22];
    u16 walkSpeed[2];
    u8 filler26[2];
    struct EnemyBox sight;
    u8 throwAnimSpeed[2];
    u16 throwSpeed[2];
    s8 longThrowChance; /* percent */
    u8 filler35;
    s8 throwWait;
    s8 longThrowWait;
    u16 riseSpeed[2]; /* of what it throws up into the air */
    u8 riseWait[2];
    u16 fallGravity[2];
    u8 fallSpeed[2];
};

/* Stays in its zone and gets faster the longer it chases a bro (zone_move_handler) */
struct ZoneParams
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

/* Wanders with its body, which hops along on its own (obj_init_ai) */
struct HoppingBodyParams
{
    struct WanderParams wander;
    u8 filler1A[2];
    u16 bodyJumpSpeed[4];
    s8 bodyJumpGravity[4];
    s8 bodyAnimSpeed[4];
    s8 bodyWait[4];
    u16 bodySpeed[4];
};

/* Runs after a bro from one of its states to the next (chase_active_entry) */
struct ChaserParams
{
    struct WanderParams wander;
    u8 filler1A[0xE];
    u16 chaseSpeed[4];
};

/* Comes up next to a bro and strikes (ai_seek_target); the first groups are loaded into FieldObjSeek */
struct SeekParams
{
    u16 speed[4];
    u16 homeSpeed[4];
    s8 waitAnimSpeed[4];
    s8 moveAnimSpeed[4];
    s8 unk18[2];
    s8 homeAnimSpeed[2];
    s8 strikeAnimSpeed[4];
    s8 growSpeed[4];
    u8 straightChance[2]; /* percent: how often it goes straight to the bro, else along one axis */
};

/* Keeps level with a bro and shoots at them (follow_entry_axis) */
struct SpitterParams
{
    u16 speed[4];
    s8 animSpeed[4];
    u16 shotSpeed[4];
    u16 shotFallSpeed[4];
    u16 shotFallingSpeed[4];
    s8 wait[4];
};

/* Turns a struct EnemyBox into pixels, in the order of boxes_overlap_oriented */
#define ENEMY_BOX_TO_PIXELS(box, tiles) \
    {                                   \
        (box)[0] = (tiles).x0 << 4;     \
        (box)[2] = (tiles).y0 << 4;     \
        (box)[4] = (tiles).z0 << 4;     \
        (box)[1] = (tiles).x1 << 4;     \
        (box)[3] = (tiles).y1 << 4;     \
        (box)[5] = (tiles).z1 << 4;     \
    }

/* The same for the edges one after the other */
static inline void enemy_edges_to_pixels(s16 *box, const s8 *edges)
{
    box[0] = *edges << 4;
    edges++;
    box[2] = *edges << 4;
    edges++;
    box[4] = *edges << 4;
    edges++;
    box[1] = *edges << 4;
    edges++;
    box[3] = *edges << 4;
    edges++;
    box[5] = *edges << 4;
}

#endif // GUARD_STRUCT_ENEMY_PARAMS_H
