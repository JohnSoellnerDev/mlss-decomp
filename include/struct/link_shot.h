#ifndef GUARD_STRUCT_LINK_SHOT_H
#define GUARD_STRUCT_LINK_SHOT_H

#include "global.h"

struct ActorPart;
struct ScrollNode;
struct SpriteDesc;
struct SpriteEntry;

/* A pool object of the bros link attacks (link_anim): shots, hit checks and their children.
 * Its callbacks are the link_anim step functions; mainObj is the hero part that fired it. */
/* LinkShot.flags79 as bits */
struct LinkShotFlags79Bits
{
    u8 bit0 : 1;
    u8 unused1 : 4;
    u8 bit5 : 1;
    u8 unused6 : 2;
} __attribute__((packed));

union LinkShotFlags79Byte
{
    u8 byte;
    struct LinkShotFlags79Bits bits;
} __attribute__((packed));

struct LinkShot
{
    u8 filler0[0x4];
    struct SpriteDesc *desc;
    struct SpriteEntry *entry;
    struct ScrollNode *list; /* trail: past y values, one per node */
    s32 unk10;               /* y, 1/256 px */
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x20 - 0x1C];
    s32 unk20;
    u8 filler24[0x28 - 0x24];
    struct ActorPart *mainObj;
    struct LinkShot *owner;
    struct LinkShot *child;
    u8 filler34[0x38 - 0x34];
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    void (*callback)(struct LinkShot *);
    u8 filler50[0x58 - 0x50];
    void *unk58;
    u8 filler5C[0x60 - 0x5C];
    void (*unk60)(struct LinkShot *);
    u8 filler64[0x68 - 0x64];
    void (*unk68)(struct LinkShot *);
    s32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 filler75;
    u8 flags76;
    u8 flags77;
    u8 flags78;
    union LinkShotFlags79Byte flags79;
    u16 unk7A;
    u16 unk7C;
    u8 flags7E;
    u8 filler7F;
    u32 target;
    s32 unk84;
    s32 unk88;
    s32 unk8C;
    u8 filler90[0x9C - 0x90];
    u32 mode;
    s32 unkA0;
    s32 phaseTimer;
    s32 phase;
    u16 timer;
    u16 timer2;
    u8 filler0B0[0xB2 - 0xB0];
    s16 unkB2;
};

#endif // GUARD_STRUCT_LINK_SHOT_H
