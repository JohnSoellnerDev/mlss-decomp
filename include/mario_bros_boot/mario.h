#ifndef GUARD_MARIO_BROS_BOOT_MARIO_H
#define GUARD_MARIO_BROS_BOOT_MARIO_H

#include "global.h"

/* BootMario.state: index into gBootMarioStateTable */
enum BootMarioState
{
    BOOT_MARIO_DROP_IN,
    BOOT_MARIO_WALK, /* as far as the transfer is */
    BOOT_MARIO_ENTER_PIPE,
    BOOT_MARIO_IN_PIPE,
    BOOT_MARIO_FALL, /* the transfer has failed */
    BOOT_MARIO_BURST
};

enum BootMarioPose
{
    BOOT_POSE_WALK_1,
    BOOT_POSE_WALK_2,
    BOOT_POSE_WALK_3,
    BOOT_POSE_JUMP,
    BOOT_POSE_HURT,
    BOOT_POSE_BURST_1,
    BOOT_POSE_BURST_2,
    BOOT_POSE_BURST_3,
    BOOT_POSE_BURST_4
};

/* Mario, in the colours of the player. Positions and speeds are in 1/256 pixels. */
struct BootMario
{
    /* 00 */ u8 player;
    /* 01 */ u8 state; /* enum BootMarioState */
    /* 02 */ u8 pose;  /* enum BootMarioPose */
    /* 03 */ u8 priority : 2;
    /* 03 */ u8 palette  : 4;
    /* 03 */ u8 hFlip    : 1;

    /* 04 */ u32 x;
    /* 08 */ u32 y;
    /* 0C */ s32 speedX;
    /* 10 */ s32 speedY;
    /* 14 */ u8 animFrame;
    /* 15 */ u8 animTimer;
    /* 16 */ u16 waitTimer;
};

/* A piece of a sprite; the last one of a list has y = SPRITE_LIST_END. */
struct BootSpritePiece
{
    s32 y;
    s32 x;
    u16 tile;
    u8 palette;
    u8 hFlip : 1;
    u8 vFlip : 1;
    u8 size  : 2;
    u8 shape : 2;
};

#define SPRITE_LIST_END (-1)

extern struct BootMario gBootMario;

void boot_mario_init(void);
void boot_mario_step(void);

#endif /* GUARD_MARIO_BROS_BOOT_MARIO_H */
