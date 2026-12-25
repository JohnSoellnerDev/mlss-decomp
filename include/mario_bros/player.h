#ifndef GUARD_MARIO_BROS_PLAYER_H
#define GUARD_MARIO_BROS_PLAYER_H

#include "global.h"

struct MbActor;

/* MbPlayer.state: index into gPlayerStateHandlers */
enum MbPlayerState
{
    PLAYER_START = 0,
    PLAYER_WALK = 1,     /* on the ground and in the air */
    PLAYER_CROUCH = 2,   /* loads the high jump */
    PLAYER_SQUASHED = 3, /* somebody has jumped on him */
    PLAYER_LIFT_PLAYER = 4,

    PLAYER_ON_PLATFORM = 5, /* stands on the platform that brought him back until it is gone */
    PLAYER_LIFT_THING = 6,  /* a POW block, an egg or a trash can */
    PLAYER_CARRIED = 7,     /* by another player */
    PLAYER_HIT = 8,
    PLAYER_DROP = 9, /* falls off the screen */
    PLAYER_LOST = 10,

    PLAYER_COME_BACK = 11, /* comes down on a platform */
    PLAYER_BUBBLE = 12,    /* battle: floats back into the game */
    PLAYER_IN_CAN = 13,    /* in a trash can */
    PLAYER_GROW = 14,
    PLAYER_SHRINK = 15,

    PLAYER_FINISHED = 16, /* waits for the end of the stage */
    PLAYER_WINNER = 17,
    PLAYER_CONTINUE = 18, /* answers the question "CONTINUE?" */
    PLAYER_OVER = 19,
    PLAYER_SIGN_FALL = 20, /* battle: the sign that he is out falls onto the screen */
    PLAYER_WATCH = 21,     /* battle: out, moves the camera over the field */
    PLAYER_SIGN_DROP = 24, /* never set, like signFalls: his sign falls off the screen again */
    PLAYER_NONE = 26       /* this console does not take part */
};

/* MbPlayer.size */
enum MbPlayerSize
{
    SIZE_OUT = 0, /* does not play any more */
    SIZE_SMALL = 1,
    SIZE_SUPER = 2
};

/* MbPlayer.airMode */
enum MbPlayerAirMode
{
    AIR_NONE = 0, /* stands on something */
    AIR_JUMP = 1,
    AIR_HIGH_JUMP = 2 /* after crouching; he spins */
};

/* MbPlayer.cameraTurn: he has left the field at one side and comes back at the other, the camera follows */
enum MbCameraTurn
{
    CAMERA_STAYS = 0,
    CAMERA_TO_RIGHT = 1,
    CAMERA_TO_LEFT = 2
};

/* MbPlayer.look */
enum MbPlayerLook
{
    LOOK_AHEAD = 0,
    LOOK_UP = 1,
    LOOK_DOWN = 2
};

/* MbPlayer.pose: his picture, index into gPoseSprites */
enum MbPlayerPose
{
    POSE_WALK_1 = 0,
    POSE_WALK_2 = 1,
    POSE_STAND = 2,   /* also a step */
    POSE_CARRY_1 = 3, /* with something in his hands */
    POSE_CARRY_2 = 4,
    POSE_CARRY_STAND = 5,
    POSE_ANGEL = 6, /* battle: PLAYER_BUBBLE */

    POSE_LIFT = 8,
    POSE_CARRY_CROUCH = 9,
    POSE_THROW = 10,
    POSE_CROUCH = 11,
    POSE_DROP = 12,
    POSE_SKID = 13,
    POSE_JUMP = 14,
    POSE_HIT = 16,
    POSE_GROW_SMALL = 17,
    POSE_GROW_BIG = 18,

    POSE_SQUASHED = 19,
    POSE_SPIN_1 = 20,
    POSE_SPIN_4 = 23,
    POSE_WIN = 24,
    POSE_CARRIED_1 = 25, /* upside down */
    POSE_CARRIED_2 = 26,
    POSE_CARRIED_3 = 27,
    POSE_FRONT = 29 /* PLAYER_ON_PLATFORM */
};

/* MbPlayer.holds */
enum MbPlayerHolds
{
    HOLDS_NOTHING = 0,
    HOLDS_PLAYER = 1, /* or is held by him */
    HOLDS_ACTOR = 2
};

/* Mario or one of the other players (gMb.players) */
struct MbPlayer
{
    /* 00 */ u8 id;
    /* 01 */ u8 state; /* enum MbPlayerState */
    /* 02 */ u8 pose;  /* enum MbPlayerPose */
    /* 03 */ u8 size;  /* enum MbPlayerSize */
    /* 04 */ u8 coins; /* of a bonus stage or a round */

    /* 05 */ u8 priority   : 2;
    /* 05 */ u8 goesRight  : 1;
    /* 05 */ u8 charged    : 1; /* he has crouched long enough for the high jump and flashes */
    /* 05 */ u8 flashFrame : 2;
    /* 06 */ u8 cameraTurn; /* enum MbCameraTurn */
    /* 08 */ u16 wrapY;     /* pixels on the way from the bottom of the field to its top (not used) */
    /* 0A */ u8 facesRight  : 1;
    /* 0A */ u8 helpless    : 1; /* carried or thrown: he cannot steer until he lands */
    /* 0A */ u8 airMode     : 2; /* enum MbPlayerAirMode */
    /* 0A */ u8 palette     : 3;
    /* 0A */ u8 untouchable : 1;

    /* 0C */ s32 x; /* 24.8 */
    /* 10 */ s32 y;
    /* 14 */ s32 vx;
    /* 18 */ s32 vy;
    /* 1C */ u16 cameraX; /* the part of the field that his console shows */
    /* 1E */ u16 cameraY;
    /* 20 */ s32 pushX; /* a wall pushes him back once by this way */
    /* 24 */ s32 signX; /* battle: the sign that he is out or has won */
    /* 28 */ s32 signY;
    /* 2C */ s32 signVy; /* for signFalls */

    /* 30 */ u8 boxX; /* its touch box: the middle relative to the position and the half size */
    /* 31 */ u8 boxY;
    /* 32 */ u8 boxW;
    /* 33 */ u8 boxH;

    /* 34 */ u8 frameTimer; /* on the screen after a bonus stage: his place */
    /* 36 */ u16 overTimer; /* frames since his last life was lost */
    /* 38 */ u8 stateTimer;
    /* 39 */ u8 kickTimer; /* frames that he shows the kick and does not turn round */
    /* 3A */ u8 skidFrames;
    /* 3B */ u8 chargeTimer; /* of the high jump, then of the flashing */
    /* 3C */ u8 stepTimer;   /* between the sounds of two steps */
    /* 3D */ u8 comboTimer;  /* frames in which the next enemy counts more */
    /* 3E */ u8 squashTimer; /* until he gets up; while he is carried: keys he has pressed */
    /* 3F */ u8 throwTimer;
    /* 40 */ u8 shockTimer;  /* the POW block has thrown him over */
    /* 41 */ u8 squashFrame; /* always 0 */
    /* 42 */ u8 spinTimer;   /* the high jump */
    /* 44 */ u16 starTimer;  /* frames that he defeats every enemy he touches */
    /* 46 */ u8 coinTimer;   /* the picture of his five coins */
    /* 48 */ u16 bubbleTimer;
    /* 4A */ u16 safeTimer; /* frames after a hit in which nothing can hurt him */
    /* 4C */ u16 signTimer; /* frames that his number stands over him */

    /* 4E */ u8 bumped      : 1; /* he has hit something from below in this jump */
    /* 4E */ u8 skids       : 1; /* he brakes: the keys point against his way */
    /* 4E */ u8 passesUp    : 1; /* jumps through a thin floor */
    /* 4E */ u8 headInside  : 1; /* his head is in a floor from which it has to come out */
    /* 4E */ u8 hidden      : 1;
    /* 4E */ u8 pushes      : 2; /* never set: he would walk on the spot, and nobody could push him */
    /* 4E */ u8 pushesBack  : 1; /* set when he runs into a player who pushes, never read */
    /* 4F */ u8 holds       : 2; /* enum MbPlayerHolds */
    /* 4F */ u8 safe        : 1; /* safeTimer runs */
    /* 4F */ u8 onIce       : 1;
    /* 4F */ u8 coinsTurn   : 1; /* battle: he has four coins, one more and he wins */
    /* 4F */ u8 headStopped : 1; /* he does not rise in this frame */
    /* 4F */ u8 out         : 2; /* not 0: he does not play any more */

    /* 50 */ u8 declines  : 1; /* the cursor of "CONTINUE?" is on "NO" */
    /* 50 */ u8 look      : 2; /* enum MbPlayerLook: L moves the camera */
    /* 50 */ u8 signFalls : 2; /* never set: 3 would let his sign fall off the screen, 1 would stop him */
    /* 50 */ u8 missedEnd : 1; /* he was not on the field when the last enemy was defeated */

    /* 51 */ u8 nextState; /* after growing or shrinking */
    /* 52 */ u8 growTimer;
    /* 53 */ u8 frame; /* of the running animation; after a bonus stage: his coins that are shown */
    /* 54 */ u8 combo; /* enemies kicked in a row */
    /* 55 */ u8 stepSound;
    /* 56 */ u8 spinFrame;
    /* 57 */ u8 coinFrame;
    /* 58 */ union
    {
        struct MbPlayer *player;
        struct MbActor *actor;
    } held; /* MbPlayer.holds */

    /* 5C */ struct MbActor *standsOn; /* a trash can or an icicle under his feet */
    /* 60 */ u32 unused60;
};

#endif /* GUARD_MARIO_BROS_PLAYER_H */
