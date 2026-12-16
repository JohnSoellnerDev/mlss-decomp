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
    u8 fillerCD[0xF0 - 0xCD];
    void *dataPtr;
    u8 counter;
    u8 fillerF5[0x100 - 0xF5];
    u16 table[32];
    u8 filler140[0x198 - 0x140];
    void *update;
    void *stateNext;
    void *handler;
    void *collide;
    void *prep;
    void *afterWait;
    struct Rec *rec;
    u8 *sensor;
    s16 vecX;
    s16 vecY;
    s16 vecZ;
    u8 filler1BE[0x1D0 - 0x1BE];
    u16 unk1D0;
    u16 timerB;
    u16 timer1D4;
    u8 flags1D6;
    u8 filler1D7[0x1DC - 0x1D7];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 homeDz;
    u8 filler1EC[0x20C - 0x1EC];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 filler20F;
    u8 flags210;
    u8 filler211;
    u16 mode212;
    u8 unk214;
    u8 filler215;
    u8 flags216;
    u8 filler217[0x239 - 0x217];
    u8 byte239;
    u8 filler23A[0x23E - 0x23A];
    u16 speed2;
    u8 filler240[0x242 - 0x240];
    s16 vx;
    s16 vy;
    u8 filler246[0x248 - 0x246];
    s32 accel;
    u8 filler24C[0x25C - 0x24C];
    s32 jumpFrames;
    u8 filler260[0x272 - 0x260];
    u16 width;
    u16 unk274;
    u16 height;
    u8 filler278[0x290 - 0x278];
    u8 *layer290;
    struct Sprite *sprite;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;
    u8 flags2B6;
    u8 filler2B7[0x2BC - 0x2B7];
    s32 startX;
    s32 startY;
    s32 axisStart;
    u8 filler2C8[0x2CC - 0x2C8];
    s32 unk2CC;
    s32 unk2D0;
    s32 axisTarget;
    s16 moveSpeed;
    u8 filler2DA[0x2DC - 0x2DA];
    s16 zspeed;
    u16 frames;
    u8 filler2E0[0x2EC - 0x2E0];
    s32 landZ;
    u8 filler2F0[0x2F4 - 0x2F0];
    u32 unk2F4;
    s16 hopStep;
    s16 swayPhase;
    u8 filler2FC[0x304 - 0x2FC];
    void *map;
    u8 filler308[0x30A - 0x308];
    u16 swayStep;
    u8 filler30C[0x33C - 0x30C];
    u8 flags33C;
    u8 filler33D;
    u8 flags33E;
    u8 filler33F;
};

#endif // GUARD_STRUCT_ACTOR_H
