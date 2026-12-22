#ifndef GUARD_WORLD_SHAKE_H
#define GUARD_WORLD_SHAKE_H

/* Shake of the world's map object (gWorld->focus24C), in BattleScriptState */
struct ShakeCtrl
{
    u8 stop : 2;     /* 1: stop when the current swing ends */
    u8 swings : 5;   /* swings left; 0: until stopped */
    u8 vertical : 1; /* shake along y instead of x */
} __attribute__((packed));

struct ShakeTimer
{
    s16 amplitude : 5; /* added to the target each frame, negated every swing */
    u16 timer : 5;     /* frames left in this swing */
    u16 period : 5;    /* frames per swing */
    u16 unused : 1;
} __attribute__((packed, aligned(2)));

/* struct ShakeCtrl, read whole or by fields */
union ShakeCtrlByte
{
    u8 byte;
    struct ShakeCtrl bits;
} __attribute__((packed));

#endif // GUARD_WORLD_SHAKE_H
