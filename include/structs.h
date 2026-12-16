#ifndef GUARD_STRUCTS_H
#define GUARD_STRUCTS_H

#include "global.h"

// Structures used by more than one source file.

// flags76: action mode and kind
struct ActBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 kind : 3;
    u8 unk6 : 2;
};

struct ActionBit6
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 high : 1;
};

struct ActorDesc
{
    u8 filler0[0x4];
    struct ActorPose *pose;
    void *node;
    u8 order;
    u8 fillerD[0x3];
};

struct ActorFlagByte
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct ActorFlags79
{
    u8 bit0 : 1;
    u8 unk1 : 4;
    u8 bit5 : 1;
    u8 unk6 : 2;
};

struct ActorFlags79Bits
{
    u8 bit0 : 1;
    u8 low : 2;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 high : 2;
};

struct ActorModeBits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 high : 1;
};

struct ActorPoseFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 high : 5;
};

struct ActorSprite
{
    s16 unk0;
    u8 filler2[0x4];
    s16 scale;
    u8 filler8[0x4];
    s16 unkC;
    u8 fillerE[0x3];
    u8 unk11;
    u8 flags;
    u8 filler13[0xE];
    u8 kind;
    u8 filler22[0x2];
};

struct AnimFlags
{
    u8 low2 : 2;
    u8 mode : 3;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct AnimFlags77
{
    u8 low3 : 3;
    u8 rest : 5;
};

struct AnimMode120
{
    u8 low3 : 3;
    u8 mode : 3;
    u8 rest : 2;
};

struct AnimMode120Wide
{
    u16 low6 : 6;
    u16 mode : 3;
    u16 rest : 7;
};

struct AnimMode121
{
    u8 low4 : 4;
    u8 mid : 3;
    u8 top : 1;
};

struct AnimMode121Low
{
    u8 low1 : 1;
    u8 mode : 3;
    u8 rest : 4;
};

struct AnimPic
{
    struct AnimPose *sprite;
    u8 filler4[4];
    struct AnimPose *pose;
};

struct AnimPose
{
    u8 filler0[0x12];
    u8 flags;
    u8 filler13[0x16 - 0x13];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 filler1F[0x21 - 0x1F];
    u8 kind21;
};

struct AnimPoseFlags
{
    u8 low0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

// One of the rope's 15 points (as in code_08167E7C.c).
struct AvgSample { s32 v; s32 pad[2]; };

struct BgReqWin
{
    u8 filler0[0x40];
    u8 win0Right;
    u8 win0Left;
    u8 win1Right;
    u8 win1Left;
    u8 win0Bottom;
    u8 win0Top;
    u8 win1Bottom;
    u8 win1Top;
};

struct Bit0Byte
{
    u8 bit0 : 1;
    u8 rest : 7;
};

struct Bit0Only
{
    u8 b0 : 1;
    u8 rest : 7;
};

struct Bit7
{
    u8 lo7 : 7;
    u8 bit7 : 1;
};

struct Bit7Bits
{
    u8 lo7 : 7;
    u8 bit7 : 1;
};

struct Bits10
{
    u8 b0 : 1;
    u8 b1_5 : 5;
    u8 b6_7 : 2;
} __attribute__((packed));

struct Bits12Field
{
    u8 b0 : 1;
    u8 mode : 2;
};

struct Bits29
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2_4 : 3;
    u8 b5 : 1;
    u8 b6_7 : 2;
} __attribute__((packed));

struct Bits352
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Bits8
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

struct Bits8P
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

struct BitsFlag1D6
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct BitsLo5
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct BitsMode
{
    u8 low : 3;
    u8 high : 5;
};

struct Block24
{
    u8 bytes[24];
};

/* Screen shake in gEffectState (see code_080EF3BC.c): the offset swings between -amp and +amp. */
struct BobbingState
{
    u8 filler0[0x55D];
    s8 step;
    u16 count : 6;
    u16 amp : 7;
    u16 mode : 2;
    u16 useAlt : 1;
};

struct ByteBit0
{
    u8 bit0 : 1;
    u8 hi : 7;
};

struct CamPos
{
    s32 x;
    s32 y;
};

struct ChildFlagBits
{
    u8 first : 1;
    u8 rest : 7;
};

/* a count355 value and the record to load when the counter reaches it */
struct CountRecord
{
    u16 count;
    u16 record;
};

struct CullFlag
{
    u8 enabled;
} __attribute__((packed));

struct DataLockBits
{
    u8 unk0 : 2;
    u8 locked : 1;
    u8 unk3 : 5;
};

/* A byte whose low 3 bits are a direction. */
struct DirByte
{
    u8 dir : 3;
    u8 rest : 5;
} __attribute__((packed));

struct E0E0Table {
    u8 filler0[0x10];
    s16 unk10;
    u8 filler12[2];
    void (*unk14)(void *, u32, u32, u32, u32);
    u8 filler18[0x18];
    s16 unk30;
    u8 filler32[2];
    void (*unk34)(void *);
    s16 unk38;
    u8 filler3A[2];
    void (*unk3C)(void *);
};

/* obj + 0x100: the enemy's four moves and the path it walks (load_path_points fills the path). */
struct EnemyRoute
{
    u16 speed[4];   /* 0x100 */
    u16 palette[4]; /* 0x108 */
    u8 filler10[0x30 - 0x10];
    u8 lo2 : 2;     /* 0x130: what happens at the path's end */
    u8 bit2 : 1;
    u8 bit3 : 1;
    s8 count;       /* 0x131: number of points */
    s16 x[16];      /* 0x132 */
    s16 y[16];      /* 0x152 */
    u8 filler72[0x92 - 0x72];
    s8 cur;         /* 0x192 */
    s8 next;        /* 0x193 */
};

struct EntrySlot
{
    struct SpriteEntry *sprite;
    u16 x;
    u16 y;
};

struct FlagBit5
{
    u8 low : 5;
    u8 bit5 : 1;
    u8 high : 2;
};

struct FlagPairs
{
    u8 b01 : 2;
    u8 b23 : 2;
    u8 b45 : 2;
    u8 b67 : 2;
};

struct Flags79Bit0
{
    u8 bit0 : 1;
    u8 unk1 : 7;
} __attribute__((packed));

struct FlagsBits
{
    u8 unk0 : 5;
    u8 rebuild : 1;
    u8 unk6 : 2;
};

struct FlagsPhase
{
    u8 phase : 3;
    u8 rest : 5;
};

struct FlagsSwitch
{
    u8 low : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 high : 1;
};

struct Frame
{
    u8 filler0[0x2];
    u16 count;
    u8 filler4[0x6 - 0x4];
    s8 k6;
};

struct FxBit12
{
    u8 filler0[0x12];
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

struct FxBits1F
{
    u8 filler0[0x1F];
    u8 a : 2;
    u8 b : 2;
    u8 c : 2;
    u8 d : 2;
};

struct FxRec
{
    u16 unk0;
    u16 unk2;
    u8 filler4[0xE - 0x4];
    u16 unkE;
};

struct FxTask
{
    u8 filler0[4];
    void *unk4;
    void *unk8;
    u8 filler0C[0x10 - 0x0C];
    u16 counter;
    u8 filler12[0x18 - 0x12];
    u16 unk18;
};

struct GroundBits
{
    u8 bit0 : 1;
    u8 onTile : 1;
    u8 side : 2;
    u8 art : 2;
    u8 hi : 2;
} __attribute__((packed));

struct Half20A
{
    u16 lo7 : 7;
    u16 b78 : 2;
    u16 rest : 7;
};

struct HalfBit2
{
    u16 lo : 2;
    u16 bit2 : 1;
    u16 hi : 13;
};

struct HalfBit3
{
    u16 lo : 3;
    u16 bit3 : 1;
    u16 hi : 12;
};

struct HalfBit5
{
    u16 lo : 5;
    u16 bit5 : 1;
    u16 hi : 10;
};

struct HalfBit6
{
    u16 lo : 6;
    u16 bit6 : 1;
    u16 hi : 9;
};

/* OwnerState.busy9A2: bit 0 set while handles are pushed, bits 1-7 the number of handles (cmd_push_handle). */
struct HandleCount
{
    u8 busy : 1;
    u8 count : 7;
} __attribute__((packed));

struct HeroActiveBits
{
    u8 unk0 : 1;
    u8 unk1 : 4;
    u8 active : 1;
    u8 unk6 : 2;
} __attribute__((packed));

struct HeroChildFlagBits
{
    u8 bit0 : 1;
    u8 unk1 : 1;
    u8 bit2 : 1;
    u8 unk3 : 5;
};

struct HeroEffectDesc
{
    u8 filler0[0x1C];
    u8 unk1C;
};

struct HeroExt
{
    u8 filler0[0x04];
    s8 ofsA;
    s8 ofsB;
};

struct HeroFlag111Bits
{
    u8 unk0 : 1;
    u8 bit1 : 1;
    u8 unk2 : 6;
};

struct HeroKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
};

/* An entry of the world's layer list: the sprites drawn on the background layers. */
struct HeroLayer
{
    struct HeroLayer *next;
    u8 filler4[0x08 - 0x04];
    struct HeroSprite *sprite;
};

struct HeroSpriteFlag4Bits
{
    u8 unk0 : 4;
    u8 bit4 : 1;
    u8 unk5 : 3;
};

struct HeroSysKeys
{
    u8 filler0[0x3E];
    u16 keys;
};

struct HeroWorldModeBits
{
    u8 lo2 : 2;
    u8 m2 : 2;
    u8 mode : 2;
    u8 hi2 : 2;
} __attribute__((packed));

struct Hi3Bits
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

struct HoldData
{
    u8 filler0[0xE0];
    s32 ground;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
    u8 filler0EE[0x111 - 0xEE];
    u8 lock;
    u8 filler112[0x114 - 0x112];
    u32 slotValue;
    u8 filler118[0x12D - 0x118];
    u8 kind;
};

struct HoldPose
{
    u8 filler0[0x11];
    u8 turn;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 result;
    u8 filler21[0x23 - 0x21];
    u8 count;
};

/* PairPart.input24 read as a word: two-bit fields at bits 7 and 15 */
struct Input24Bits
{
    u32 lo : 7;
    u32 b7 : 2;
    u32 mid : 6;
    u32 b15 : 2;
    u32 hi : 15;
};

/* The item counts in gParty, indexed by item id. */
struct ItemCounts
{
    u8 filler0[0x8A];
    u8 count[1];
};

struct ItemRow
{
    u8 kind;
    u8 unk1;
    u8 icon;
    u8 filler3[0x5];
    u16 bonus;
    u8 fillerA[0x2];
    u32 **names;
};

    struct KeyWord
    {
        u16 low : 10;
        u16 high : 6;
    };

struct LayerSetupRec
{
    u8 filler0[0x1C];
    u16 unk1C;
    u8 filler1E[2];
};

struct LayoutPos
{
    u8 x;
    u8 y;
    u8 text;
    u8 filler3;
};

struct LineScroll
{
    s16 y;
    s16 x;
};

struct ListHeadX
{
    u8 filler0[0x3C];
    u32 head3C;
};

struct Lo2Bits
{
    u8 lo2 : 2;
    u8 rest : 6;
};

struct Lo3
{
    u8 lo3 : 3;
    u8 rest : 5;
};

struct Lo3BitsP
{
    u8 lo3 : 3;
    u8 rest : 5;
} __attribute__((packed));

struct Lo4Bits
{
    u8 lo2 : 2;
    u8 b23 : 2;
    u8 rest : 4;
};

struct Lo5Bits
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

/* A 7-bit field in the low bits of a byte. */
struct Lo7Bits
{
    u8 lo7 : 7;
    u8 bit7 : 1;
} __attribute__((packed));

/* bits 0-2 of Entity.byte24 */
struct Low3Bits
{
    u8 low3 : 3;
    u8 rest : 5;
};

struct MapAnimChunk
{
    u16 x;
    u16 y;
};

struct MapAnimEntry
{
    u8 flag;
    u8 type;
    u16 unk2;
    void *chunks;
};

/* gTblMapLayers, per map: the indices into gLayerSets of its layers 1 and 2 */
struct MapLayerPair
{
    u16 layer1;
    u16 layer2;
};

struct MapPart
{
    u8 filler0[0xB4];
    s16 flagB4;
    u8 fillerB6[0xD8 - 0xB6];
    s32 targetX;
    s32 targetY;
    s32 targetH;
};

struct MapPose
{
    u8 filler0[0x4];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x11 - 0x8];
    u8 flip;
    u8 flags;
};

struct ModeBits12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

/* one entry of the motion table: three signed 10-bit values and a flag */
struct MotionEntry
{
    s32 x : 10;
    s32 y : 10;
    s32 z : 10;
    u32 flag : 1;
    u32 bit31 : 1;
};

/* PairPart word 0x20C: bits 15-17 */
struct Move20CBits
{
    u32 lo : 15;
    u32 kind : 3;
    u32 hi : 14;
};

/* One OAM affine matrix (32 bytes): its four parameters sit in attr3 of four OAM entries. */
struct OamAffineParams
{
    u8 filler0[0x6];
    vu16 pa : 16;
    u8 filler8[0x6];
    vu16 pb : 16;
    u8 filler10[0x6];
    vu16 pc : 16;
    u8 filler18[0x6];
    vu16 pd : 16;
};

struct ObjCore
{
    u8 filler0[0xC];
    u16 unk0C;
    u8 filler0E[4];
    u8 unk12;
};

struct ObjFlags79Bit0
{
    u8 filler0[0x79];
    u8 bit0 : 1;
    u8 rest : 7;
};

struct ObjPair
{
    s32 first;
    s32 second;
};

struct ObjParamSrc
{
    s16 a;
    s16 b;
    s16 c;
};

struct ObjParams
{
    u8 filler0[8];
    u32 unk8;
    u8 filler0C[4];
    u16 unk10;
    u16 unk12;
    u16 unk14;
    u16 unk16;
    u16 unk18;
};

struct PairCtl
{
    u16 half0;
    u16 half2;
    u8 filler4[0xE];
    u8 byte12;
    u8 filler13[0xD];
    u8 frame20;
    u8 byte21;
    u8 filler22[0x2];
};

struct PairEntry
{
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
};

struct PartSprite
{
    u8 filler0[0xC];
    u16 anim;
    u8 filler0E[0x11 - 0x0E];
    u8 flags11;
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 frame20;
    u8 filler21[0x2C - 0x21];
    s16 unk2C;
};

struct PartyByteA
{
    u8 low2 : 2;
    u8 high6 : 6;
} __attribute__((packed));

/* a position along a shot's path (the list at SpriteObj + 0xC) */
struct PathNode
{
    struct PathNode *next;
    s32 x;
    s32 y;
    s32 h;
};

struct Pos16
{
    u16 x;
    u16 y;
};

struct PoseBits6
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 high : 1;
} __attribute__((packed));

struct PoseDirBits
{
    u8 unk0_0 : 6;
    u8 turn : 1;
    u8 unk0_7 : 1;
};

struct PoseFlags11Bits
{
    u8 unk0 : 6;
    u8 mirror : 1;
    u8 unk7 : 1;
};

struct PoseFlagsBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct PoseHoldBit
{
    u8 low : 4;
    u8 hold : 1;
    u8 high : 3;
};

struct PoseModeBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct PtObj
{
    u8 filler0[8];
    struct PtRecord *rec;
    u32 *data;
    u8 filler10[2];
    s16 posX;
    s16 posY;
    s16 posZ;
    u8 filler18[3];
    u8 flags;
};

struct PtRecord
{
    u8 filler0[0x4];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x4];
    u16 unkC;
    u8 fillerE[0x26];
    u32 model;
};

struct RecXYZ
{
    s32 x;
    s32 y;
    s32 z;
};

struct RomBox
{
    s16 left;
    s16 bottom;
    s16 right;
    s16 top;
};

/* A ROM table entry (rom_table_ptr): bits 0-8 are the object's tile count. */
struct RomTableEntry
{
    u32 tiles : 9;
    u32 rest : 23;
};

// One of the rope's 15 points (the path object's table).
struct RopePoint
{
    s32 x;
    s32 y;
    s32 z;
};

struct RowEntry
{
    u8 filler0[0x6];
    u8 unk6;
    u8 filler7;
    u16 unk8;
    u8 unkA;
    u8 fillerB;
    u16 unkC;
    u8 fillerE[0x3];
    u8 icon;
    u8 filler12[0x2];
};

/* A bro's place in a save slot's field state (as in code_08025650.c) */
struct SaveBro
{
    u16 room;
    u32 dir : 3;
    u32 rest2 : 13;
    s16 x;
    s16 y;
    s16 z;
    s16 h;
};

/* The field state a save slot keeps (save slot + 4, written by obj_fill_sprite_entry) */
struct SaveField
{
    u32 bitF8 : 1;
    u32 bit208_0 : 1;
    u32 bit208_1 : 1;
    u32 bit208_2 : 1;
    u32 bit208_3 : 1;
    u32 bit208_4 : 1;
    u32 hi26B : 3;
    u32 unk9 : 1;
    u32 mid246 : 3;
    u32 midFA : 5;
    u32 bit208_6 : 1;
    u32 bit208_7 : 1;
    u32 keys : 10;
    u32 unk30 : 2;
    struct SaveBro bros[2];
};

struct SceneBits2D8
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

/* The same eight flags read as unsigned int bitfields (the value comes out word-sized) */
struct SceneBitsW
{
    u32 b0 : 1;
    u32 b1 : 1;
    u32 b2 : 1;
    u32 b3 : 1;
    u32 b4 : 1;
    u32 b5 : 1;
    u32 b6 : 1;
    u32 b7 : 1;
} __attribute__((packed));

struct SceneData
{
    u8 filler0[0x40];
    u8 filler40[0xB0 - 0x40];
    u32 unkB0;
    s16 unkB4;
    u8 filler0B6[0xD8 - 0xB6];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
    u8 filler0EE[0xF6 - 0xEE];
    s16 unkF6;
    u8 filler0F8[0x113 - 0xF8];
    u8 modeByte;
    u8 filler114[0x124 - 0x114];
    u16 unk124;
};

struct SceneFlag79Bits
{
    u8 unk0 : 5;
    u8 bit5 : 1;
    u8 unk6 : 2;
};

struct SceneSprite
{
    u8 filler0[0x04];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x11 - 0x08];
    u8 unk11;
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 unk20;
};

struct SceneSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct SceneStateEntry
{
    u8 filler0[0x14];
    const void *tilemap;
    u8 filler18[0x4];
    u16 unk1C;
    u8 filler1E[0x2];
};

struct SceneTable
{
    struct DmaSource *unk0;
    u8 filler4[0x8];
    struct DmaSource *unk0C;
    u8 filler10[0x1C];
    void *ids2C[12];
    void *ids5C[64];
    void *ids15C[64];
    struct EntrySlot entries25C[4];
};

struct Scroll
{
    u8 filler0[0x8];
    struct Sprite *sprite8;
    u8 fillerC[0x4];
    s32 pos10;
};

struct ScrollBlock
{
    u8 filler0[0x4];
    u32 unk4;
    u8 filler8[0x8];
    u16 unk10;
    u16 unk12;
    u16 unk14;
    u8 filler16[0x2];
    u16 unk18;
    u8 filler1A[0x2];
};

struct ScrollSlot
{
    u8 filler0[0x10];
    u16 unk10;
    s16 unk12;
    u8 filler14[2];
    u16 unk16;
};

struct ScrollSub
{
    s32 unk00;
    s32 unk04;
};

struct SelRecord
{
    u8 animIndex;
    u8 metatileIndex;
    u8 chunkIndex0;
    u8 chunkSet;
    u8 filler4;
    u8 spriteIndex;
    u8 filler6;
    u8 waveFlags;
    u8 origin;
    u8 bgBits;
    u8 fillerA[0x2];
};

/* An entry of the shadow OAM at gSys + 0x80 (two banks of 0x400 bytes; gSys[0x888] bit 3 picks
   the one being built). The fourth halfword of each entry holds one affine parameter. */
struct ShadowOamEntry
{
    u16 attr0;
    u16 attr1;
    u32 attr2 : 16;
    u32 affine : 16;
};

struct SignedId7
{
    s8 id : 7;
    u8 top : 1;
};

/* One scrolling layer of a WindowSlide (0x10 bytes) */
struct SlideLayer
{
    u16 tile;
    u16 x;
    u16 y;
    u8 dx;
    u8 dy;
    u8 on;
    u8 unkD;
    u8 fillerA[0x10 - 0xA];
};

// tile_query's byte `adjust` is built straight in its stack slot (slot address first, then
// the value): a BLKmode one-byte aggregate does that (see src/code_08171CAC.c).
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));

struct SlotSource
{
    u8 filler0[0x10];
    u16 unk10;
};

struct SpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

/* A party member shown for a save slot. */
struct SpriteListEnt
{
    u16 kind;
    u8 record;
    u8 frame;
    u8 filler4[4];
};

struct SpriteListItem
{
    struct SpriteListItem *next;
    u8 filler4[0x08 - 0x04];
    struct HeroSprite *sprite;
};

/* What a save slot shows: its party and which members (2 = both). */
struct SpriteListRow
{
    struct SpriteListEnt ent[3];
    u8 mode;
    u8 filler19[3];
};

struct SpriteModeByte
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 active : 1;
    u8 hi : 4;
};

struct StateLo3
{
    u8 lo3 : 3;
    u8 rest : 5;
};

struct StepCcBits
{
    u8 low : 7;
    u8 high : 1;
} __attribute__((packed));

struct StepWorldMode
{
    u8 low2 : 2;
    u8 mid2 : 2;
    u8 mode : 2;
    u8 high2 : 2;
} __attribute__((packed));

struct SubBits11
{
    u8 filler0[0x11];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* gSymbolTable: 0xC bytes per entry kind */
struct SymbolEntry
{
    u32 unk0;
    u16 sprite;
    u16 filler6;
    u32 record;
};

struct SysDisplay
{
    u16 unk0;
    u16 dispcnt;
};

/* gSys[0x888]: bits 1-2 select the language set (see code_080554E4.c) */
struct SysFlags888View
{
    u8 filler0[0x888];
    u8 flags888;
};

struct SysHead
{
    u16 unk0;
    u16 unk2;
};

struct SysHead0
{
    u16 unk0;
};

struct SysKeys2A { u8 filler0[0x2A]; u16 keys; };

struct SysKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
};

struct SysOam
{
    u8 filler0[0x880];
    u16 *oamPtr;
};

struct TextFlags
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 align : 2;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 hi2 : 2;
} __attribute__((packed));

struct TransClass
{
    u8 filler0[0x10];
    s16 thisOffset10;
    u16 filler12;
    void (*fn14)(void *self, void *view, s32 speed, void *cam, u32 seq);
    s16 thisOffset18;
    u16 filler1A;
    void (*fn1C)(void *self, void *cam);
};

struct Triple
{
    s32 x;
    s32 y;
    s32 z;
};

struct WavePart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
    u8 filler0EE[0xF6 - 0xEE];
    s16 cursorX;
    s16 cursorY;
};

struct WavePose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
};

struct WaveWorld
{
    u8 filler0[0x18];
    u16 unk18;
    u8 filler1A[0x58 - 0x1A];
    struct WaveObj *slots[8];
};

/* What shows in a window: one byte of WININ / WINOUT in the buffered I/O copy (gBgRequestPtr) */
struct WinLayerBits
{
    u8 bg0 : 1;
    u8 bg1 : 1;
    u8 bg2 : 1;
    u8 bg3 : 1;
    u8 obj : 1;
    u8 effects : 1;
    u8 rest : 2;
};

struct WindowSlide
{
    u8 filler0[0xC];
    u8 state;
    u8 fillerD[0x14 - 0xD];
    struct SlideLayer layers[3];
};

struct Word24
{
    u32 lo : 15;
    u32 mode : 2;
    u32 hi : 15;
};

/* World byte 7: the next free OAM affine matrix, counted down. */
struct WorldAffineBits
{
    u8 filler0[0x7];
    u8 affineNext : 5;
    u8 hi3 : 3;
};

struct WorldFlags
{
    u8 low2 : 2;
    u8 bit2 : 1;
    u8 rest : 5;
};

/* World.flags0B as bits, laid out at its offset (byte reads) */
struct WorldFlags0B
{
    u8 filler0[0xB];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct WorldLink
{
    struct WorldLink *next;
    u32 unk4;
    void *obj;
};

struct WorldMode
{
    u8 filler0[0x9];
    u8 mode;
};

struct WorldMode2Bits
{
    u8 lo2 : 2;
    u8 g23 : 2;
    u8 hi4 : 4;
} __attribute__((packed));

#endif // GUARD_STRUCTS_H
