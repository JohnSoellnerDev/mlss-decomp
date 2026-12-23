#ifndef GUARD_MARIO_BROS_PLAYER_H
#define GUARD_MARIO_BROS_PLAYER_H

#include "global.h"

struct MbActor;

/* MbPlayer.state */
enum MbPlayerState
{
    PLAYER_CONTINUE = 18, /* answers the question "CONTINUE?" */
    PLAYER_OVER = 19
};

/* Mario or one of the other players (gMb.players) */
struct MbPlayer
{
    /* 00 */ u8 id;
    /* 01 */ u8 state; /* enum MbPlayerState */
    /* 02 */ u8 pose;
    /* 03 */ u8 inactive;
    /* 04 */ u8 coins; /* of a bonus stage or a round */
    /* 05 */ u8 flags5;
    /* 06 */ u8 unk6;
    /* 08 */ u16 tile;
    /* 0A */ u8 facesRight : 1;
    /* 0A */ u8 ducking : 1;
    /* 0A */ u8 airMode : 2;
    /* 0A */ u8 palette : 3;
    /* 0A */ u8 untouchable : 1;
    /* 0C */ s32 x; /* 24.8 */
    /* 10 */ s32 y;
    /* 14 */ s32 vx;
    /* 18 */ s32 vy;
    /* 1C */ u16 cameraX; /* the part of the field that his console shows */
    /* 1E */ u16 cameraY;
    /* 20 */ s32 unk20;
    /* 24 */ s32 unk24;
    /* 28 */ s32 unk28;
    /* 2C */ s32 unk2C;
    /* 30 */ u8 boxX; /* its touch box: the middle relative to the position and the half size */
    /* 31 */ u8 boxY;
    /* 32 */ u8 boxW;
    /* 33 */ u8 boxH;
    /* 34 */ u8 place;
    /* 36 */ u16 overTimer; /* frames since his last life was lost */
    /* 38 */ u8 unk38;
    /* 39 */ u8 unk39;
    /* 3A */ u8 stepCount;
    /* 3B */ u8 unk3B;
    /* 3C */ u8 unk3C;
    /* 3D */ u8 unk3D;
    /* 3E */ u8 unk3E;
    /* 3F */ u8 unk3F;
    /* 40 */ u8 unk40;
    /* 41 */ u8 unk41;
    /* 42 */ u8 unk42;
    /* 44 */ u16 waitTimer;
    /* 46 */ u8 unk46;
    /* 48 */ u16 unk48;
    /* 4A */ u16 unk4A;
    /* 4C */ u16 unk4C;
    /* 4E */ u8 flags4E;
    /* 4F */ u8 unk4F_0 : 2;
    /* 4F */ u8 unk4F_2 : 1;
    /* 4F */ u8 unk4F_3 : 1;
    /* 4F */ u8 unk4F_4 : 1;
    /* 4F */ u8 unk4F_5 : 1;
    /* 4F */ u8 out : 2; /* not 0: he does not play any more */
    /* 50 */ u8 declines : 1; /* the cursor of "CONTINUE?" is on "NO" */
    /* 50 */ u8 unk50_1 : 2;
    /* 50 */ u8 unk50_3 : 2;
    /* 50 */ u8 unk50_5 : 1;
    /* 51 */ u8 unk51;
    /* 52 */ u8 unk52;
    /* 53 */ u8
        counter; /* for the running state; on the screen after a bonus stage: his coins that are shown */
    /* 54 */ u8 unk54;
    /* 55 */ u8 unk55;
    /* 56 */ u8 unk56;
    /* 57 */ u8 unk57;
    /* 58 */ struct MbPlayer *partner;
    /* 5C */ u32 unk5C;
    /* 60 */ u32 unk60;
};

#endif /* GUARD_MARIO_BROS_PLAYER_H */
