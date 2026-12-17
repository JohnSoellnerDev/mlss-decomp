#ifndef GUARD_STRUCT_ACTOR_H
#define GUARD_STRUCT_ACTOR_H

#include "global.h"

struct Actor
{
    u8 filler0[0x2 - 0x0];
    u8 angle;
    u8 filler3;
    void (*routine4)(struct Actor *);
    struct Pose *pose;
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 h; /* drawn height: baseH + dh while an arc runs */
    s16 rate;
    u16 unk1E;
    s16 timer;
    u8 filler22[0x24 - 0x22];
    u8 dir;
    u8 filler25[0x28 - 0x25];
    struct Data *data;
    struct Actor *owner;
    struct Actor *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH; /* height the current jump arc started from */
    u8 unk44;
    u8 unk45;
    u8 unk46;
    u8 unk47;
    u8 unk48;
    u8 unk49;
    u8 filler4A[0x4C - 0x4A];
    void (*state)(struct Actor *);
    void (*savedState)(struct Actor *);
    s32 field54;
    s32 field58;
    s32 field5C;
    u32 (*cb60)();
    s32 field64;
    void (*callback)(struct Actor *);
    const u8 *anim;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 count;
    u8 flags76;
    u8 phase : 3;
    u8 unk77_3 : 2;
    u8 unk77_5 : 1;
    u8 unk77_6 : 1;
    u8 unk77_7 : 1;
    u8 flags78;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s16 progress;
    u32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x92 - 0x90];
    u16 heightStep;
    s32 speed; /* vertical velocity, added to dh every step */
    s32 mode;
    s32 param9C; /* arc flight: height curve (negative); else a mode / spin value */
    s32 paramA0; /* arc flight: its length in frames */
    s32 paramA4; /* arc flight: x distance to the target (8.8) */
    s32 buttons; /* arc flight: y distance to the target (8.8) */
    u16 step; /* arc flight: frames flown */
    s16 dx; /* arc flight: start x, y, h in whole units */
    s16 dy;
    s16 dh; /* height offset above baseH; negative once the arc is falling */
    u8 fillerB4[0xC3 - 0xB4];
    u8 offX;
    u8 offY;
    u8 offZ;
    u8 fillerC6[0xC8 - 0xC6];
    u16 unkC8;
    u16 unkCA;
    u8 unkCC;
    u8 fillerCD[0xD0 - 0xCD];
};

#endif // GUARD_STRUCT_ACTOR_H
