#ifndef GUARD_WORLD_SHAKE_H
#define GUARD_WORLD_SHAKE_H

// Shake of the world's map object (gWorld + 0x24C), kept in the task state (task + 0x2C).
#define SHAKE_CTRL 0x179D   /* struct ShakeCtrl */
#define SHAKE_TIMING 0x179E /* struct ShakeAmp (byte), struct ShakeTimer (halfword) */
#define SHAKE_PERIOD 0x179F /* struct ShakePeriod */

struct ShakeCtrl
{
    u8 stop : 2;     /* 1: stop when the current swing ends */
    u8 swings : 5;   /* swings left; 0: until stopped */
    u8 vertical : 1; /* shake along y instead of x */
} __attribute__((packed));

struct ShakeAmp
{
    s8 amplitude : 5; /* added to the target each frame, negated every swing */
    u8 rest : 3;
} __attribute__((packed));

struct ShakeTimer
{
    u16 amplitude : 5;
    u16 timer : 5;  /* frames left in this swing */
    u16 period : 5; /* frames per swing */
    u16 unused : 1;
} __attribute__((packed, aligned(2)));

struct ShakePeriod
{
    u8 timerHi : 2;
    u8 period : 5;
    u8 unused : 1;
} __attribute__((packed));

#endif // GUARD_WORLD_SHAKE_H
