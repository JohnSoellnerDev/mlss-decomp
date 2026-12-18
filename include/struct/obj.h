#ifndef GUARD_STRUCT_OBJ_H
#define GUARD_STRUCT_OBJ_H

#include "global.h"

/* Obj.flags24 as bits */
struct ObjFlags24Bits
{
    u8 lo3 : 3;
    u8 unused3 : 5;
} __attribute__((packed));

union ObjFlags24Byte
{
    u8 byte;
    struct ObjFlags24Bits bits;
} __attribute__((packed));

/* Obj.mode as bits */
struct ObjModeBits
{
    u8 field0 : 3;
    u8 unused3 : 5;
} __attribute__((packed));

union ObjModeByte
{
    u8 byte;
    struct ObjModeBits bits;
} __attribute__((packed));

/* Obj.flags20D as bits */
struct ObjFlags20DBits
{
    u8 unused0 : 2;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 unused4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 unused7 : 1;
} __attribute__((packed));

union ObjFlags20DByte
{
    u8 byte;
    struct ObjFlags20DBits bits;
} __attribute__((packed));

struct Obj
{
    u8 flags0;
    u8 unk1;
    u8 flags2;
    u8 unk3;
    void *unk4;
    struct Sprite *pose;
    s32 x;
    s32 y;
    s32 z;
    s32 dz; /* height above z, in the vertical move's fixed-point units */
    s16 pixX; /* screen position in pixels */
    s16 pixY;
    s16 pixZ;
    u8 filler22[0x24 - 0x22];
    union ObjFlags24Byte flags24;
    u8 filler25[0x28 - 0x25];
    struct Scene *scene;
    struct Owner *owner;
    struct Obj *chain;
    u16 unk34;
    u16 unk36;
    s32 posX;
    s32 posY;
    s32 posZ;
    const void *unk44;
    u16 unk48;
    u16 unk4A;
    void (*callback)(struct Obj *);
    void (*cb50)(struct Obj *);
    void (*cb54)(struct Obj *);
    void (*cb58)(struct Obj *);
    void (*cb5C)(struct Obj *);
    void (*cb60)(struct Obj *);
    void *unk64;
    u32 callback_2;
    u32 anim;
    u8 filler70[0x75 - 0x70];
    u8 level;
    u8 action;
    u8 flags;
    u8 kind;
    u8 flags79;
    u8 filler7A[0x7C - 0x7A];
    u16 speed;
    u8 unk7E;
    u8 filler7F;
    void *unk80;
    s32 x0;
    s32 keyY;
    s32 target2;
    u8 filler90[0x92 - 0x90];
    u16 speedZ;
    s32 unk94;
    s32 unk98;
    s32 unk9C;
    u32 unkA0;
    s32 velocity;
    u32 phase;
    s16 step;
    s16 slot;
    s16 flightDy;
    u16 dh;
    u8 fillerB4[0xB8 - 0xB4];
    u16 timerLong;
    u8 fillerBA[0xCC - 0xBA];
    s8 unkCC;
    s8 unkCD;
    u8 fillerCE[0xD0 - 0xCE];
    u8 *record;
    u8 fillerD4[0xD8 - 0xD4];
    s32 destX;
    s32 destY;
    s32 destH;
    u8 fillerE4[0xEC - 0xE4];
    s16 unkEC;
    u8 fillerEE[0xF5 - 0xEE];
    u8 level_2;
    u16 hp;
    u16 maxHp;
    u32 lo5FA : 5;
    u32 mid5FA : 5;
    u32 hi6FA : 6;
    u16 bp;
    u16 maxBp;
    s16 tbl[24];
    u8 filler130[0x198 - 0x130];
    void *handlerA;
    u8 filler19C[0x1A0 - 0x19C];
    void *handlerB;
    void *handlerC;
    u8 filler1A8[0x1B0 - 0x1A8];
    u8 *boxTab;
    struct Sensor *sensor;
    u8 filler1B8[0x1BE - 0x1B8];
    s16 kind_2;
    s32 zSpan; /* start_move_to*: length of the move (24.8); jumps: z distance */
    u8 filler1C4[0x1CC - 0x1C4];
    s32 moveFrames;
    u16 index;
    u16 timer;
    u16 phase1D4;
    u8 flags1D6;
    u8 filler1D7[0x1DC - 0x1D7];
    s32 homeX; /* where it set out from */
    s32 homeY;
    s32 homeZ;
    s32 homeDZ;
    u8 filler1EC[0x1F4 - 0x1EC];
    u8 entryCount;
    u8 filler1F5;
    u16 seqTimer;
    s8 seqIndex;
    u8 filler1F9[0x200 - 0x1F9];
    struct SubObj *tgtA;
    struct SubObj *sub204;
    u32 bit208_0 : 1;
    u32 bit208_1 : 1;
    u32 bit208_2 : 1;
    u32 bit208_3 : 1;
    u32 bit208_4 : 1;
    u32 bit208_5 : 1;
    u32 bit208_6 : 1;
    u32 bit208_7 : 1;
    u8 filler209[0x20C - 0x209];
    u8 flags20C;
    union ObjFlags20DByte flags20D;
    u8 flags20E;
    u8 flags20F;
    u8 unk210;
    u8 filler211;
    u16 seq;
    union ObjModeByte mode;
    u8 filler215;
    u8 flags216;
    u8 filler217[0x22C - 0x217];
    u32 unk22C;
    u8 filler230[0x238 - 0x230];
    s8 unk238;
    u8 filler239;
    u8 unk23A;
    u8 filler23B[0x23E - 0x23B];
    u16 speed2;
    u8 filler240[0x242 - 0x240];
    s16 vx;
    s16 vy;
    u8 unk246;
    u8 filler247;
    s32 stepLen; /* deceleration subtracted from zVel each frame while rising */
    u8 filler24C[0x258 - 0x24C];
    s32 zVel; /* vertical speed added to dz each frame */
    s32 unk25C;
    u8 filler260[0x26B - 0x260];
    u8 unk26B;
    u8 filler26C[0x270 - 0x26C];
    s16 boxYOfs;
    u16 unk272; /* box width, centred on x */
    u16 unk274;
    u16 unk276; /* box depth, towards -y */
    u16 bodyWidth; /* collision box: full width, centred on x */
    u16 bodyHeight; /* collision box: height above its z */
    u16 bodyDepth; /* collision box: depth behind its y (towards -y) */
    u8 filler27E[0x283 - 0x27E];
    u8 width283;
    u8 filler284[0x294 - 0x284];
    struct Cell *cell;
    u8 filler298[0x2B4 - 0x298];
    u8 unk2B4;
    u8 unk2B5;
    u8 filler2B6[0x2BC - 0x2B6];
    s32 startX;
    s32 startY;
    s32 zNext;
    s32 zLimit;
    s32 targetX;
    s32 targetY;
    s32 zNextAdj;
    u8 partnerLo5 : 5;
    u8 partnerDir : 3;
    u8 filler2D9;
    u16 unk2DA;
    u16 zspeed; /* z change per frame of a z move */
    u16 steps; /* frames left in the current move; each frame adds vx/vy to x/y */
    s32 unk2E0;
    s32 unk2E4;
    s32 unk2E8;
    u8 filler2EC[0x2F8 - 0x2EC];
    u16 hop2F8;
    u8 filler2FA[0x31C - 0x2FA];
    u32 unk31C;
    u8 filler320[0x338 - 0x320];
    struct ObjVtable *vtable338;
    u8 unk33C;
    u8 flags33D;
    u8 unk33E;
    u8 unk33F;
    u8 unk340;
    u8 filler341[0x344 - 0x341];
    struct Obj *linked;
    s32 unk348;
    s32 unk34C;
    u8 filler350[0x352 - 0x350];
    u8 unk352;
    u8 unk353;
    u8 filler354[0x35A - 0x354];
    u8 unk35A;
    u8 unk35B;
    u8 filler35C[0x368 - 0x35C];
    struct SlotState *slots;
};

#endif // GUARD_STRUCT_OBJ_H
