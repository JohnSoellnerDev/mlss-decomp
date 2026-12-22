#ifndef GUARD_STRUCT_WORLD_H
#define GUARD_STRUCT_WORLD_H

#include "global.h"
#include "struct/actor_part.h"
#include "struct/dialog_voice.h"

struct Actor;
struct TaskNode;
struct BlockListEntry;
struct DispEntry;
struct DrawNode;
struct Sprite;

/* World.slots[] entries of the two heroes; 0-5 are the party slots before them */
#define HERO_SLOT_A 6
#define HERO_SLOT_B 7

/* World.mode as bits */
struct WorldModeBits
{
    u8 lo2 : 2;
    u8 m2 : 2;
    u8 f45 : 2;
    u8 hi2 : 2; /* set when hero A moves onto hero B */
} __attribute__((packed));

union WorldModeByte
{
    u8 byte;
    struct WorldModeBits bits;
} __attribute__((packed));

/* World.flagsC as bits */
struct WorldFlagsCBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 : 1;
} __attribute__((packed));

union WorldFlagsCByte
{
    u8 byte;
    struct WorldFlagsCBits bits;
} __attribute__((packed));

/* World.flags0B as bits */
struct WorldFlags0BBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 unpackBusy : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 : 1;
} __attribute__((packed));

union WorldFlags0BByte
{
    u8 byte;
    struct WorldFlags0BBits bits;
} __attribute__((packed));

/* World.flags as bits */
struct WorldFlagsBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 heroDone : 2; /* a bit per hero (1: A, 2: B) whose part has run this frame (update_active_objs) */
    u8 : 4;
} __attribute__((packed));

union WorldFlagsByte
{
    u8 byte;
    struct WorldFlagsBits bits;
} __attribute__((packed));

/* World.flags2BF as bits */
struct WorldFlags2BFBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 level : 2;
} __attribute__((packed));

union WorldFlags2BFByte
{
    u8 byte;
    struct WorldFlags2BFBits bits;
} __attribute__((packed));

/* World.figMode2C0 as bits */
struct WorldFigMode2C0Bits
{
    u8 mode : 2;
    u8 figLead2 : 1;
    u8 bit3 : 1;
    u8 spawned : 1;
    u8 : 1;
    u8 bro2Pose : 2;
} __attribute__((packed));

union WorldFigMode2C0Byte
{
    u8 byte;
    struct WorldFigMode2C0Bits bits;
} __attribute__((packed));

/* World.flags2C1 as bits */
struct WorldFlags2C1Bits
{
    u8 : 1;
    u8 stage : 1;
    u8 running : 1;
    u8 : 5;
} __attribute__((packed));

union WorldFlags2C1Byte
{
    u8 byte;
    struct WorldFlags2C1Bits bits;
} __attribute__((packed));

/* World.affine as bits: affineNext counts the OAM affine parameter slots (32) handed out downwards */
struct WorldAffineFlags
{
    u8 affineNext : 5;
    u8 hi3 : 3;
} __attribute__((packed));

union WorldAffineByte
{
    u8 byte;
    struct WorldAffineFlags bits;
} __attribute__((packed));

/* World.status as bits */
struct WorldStatusBits
{
    u8 bit0 : 1;
    u8 : 2;
    u8 count : 3; /* status icons (u16 entries at gWorkBuf + WORK_STATUS_ICONS) */
    u8 keyBit0 : 1;
    u8 keyBit1 : 1;
} __attribute__((packed));

union WorldStatusByte
{
    u8 byte;
    struct WorldStatusBits bits;
} __attribute__((packed));

struct World
{
    struct Scene *scene;
    u8 unk4;
    u8 unk5;
    u8 filler6;
    union WorldAffineByte affine;
    u8 phase8 : 4;
    u8 phase8Hi : 4;
    u8 unk9;
    union WorldModeByte mode;
    union WorldFlags0BByte flags0B;
    union WorldFlagsCByte flagsC; /* bit 3 picks the slow frame setup */
    union WorldFlagsByte flags;
    u8 unk0E;
    u8 fillerF;
    u8 holdTimer;
    u8 filler11;
    u16 flags12;
    u16 recMask;
    u16 expGain;
    u16 coinGain;
    u8 filler1A[0x1C - 0x1A];
    u8 *unk1C;
    u32 stateTask;
    void (*callback24)(void);
    u8 filler28[0x30 - 0x28];
    u16 unk30;
    u8 filler32[0x3C - 0x32];
    struct TaskNode *taskFree; /* the pool of free nodes for the task lists and rasterList */
    struct TaskNode *list40;
    struct TaskNode *list44;
    struct TaskNode *taskList;
    struct TaskNode *list4C;
    struct TaskNode *frameTasks;
    struct Actor *objs;
    /* 0-5: party slots (in battle the six enemy parts), HERO_SLOT_A/B: the two heroes */
    struct ActorPart *slots[8];
    struct Actor *layers; /* bodies of the parts in play, linked by next */
    struct ActorPart *active; /* the battler whose turn it is */
    struct ActorPart *fig[2]; /* the two heroes: slots[HERO_SLOT_A] and [HERO_SLOT_B] */
    struct ActorPart savedPart; /* what place_part_in_slot keeps of a slot while it fills it anew */
    u32 unk1B8;
    struct Actor *target1BC;
    u16 *frames[8];
    u8 filler1E0[0x1F0 - 0x1E0];
    u8 *tileBank;
    struct BlockListEntry *list1F4;
    struct DispEntry *uploadTop;
    u8 filler1FC[0x200 - 0x1FC];
    struct Sprite *sprites[10];
    struct Sprite *partsB[2];
    struct Sprite *partsA[2];
    struct DrawNode *nodeFree;
    struct DrawNode *nodeUsed;
    /* free 0x1C-byte nodes: struct SpriteNode (sprite_node_alloc) or a number popup */
    struct PopupNode *nodePool;
    struct BattleScript *cur;
    struct Menu *menu248;
    void *focus24C;
    void *slot4;
    struct RasterNode *rasterList;
    struct RasterNode *rasterCur;
    void (*frameHook)(void);
    u32 saved260; /* IRQ 2 callback saved by enter_special_mode; nonzero while that mode is on */
    /* each hero's state while it is parked (try_park_in_slot), by ~Data.slot */
    void (*savedState[2])(struct Actor *);
    u16 tile26C;
    u16 tile26E;
    u8 count270; /* number of special-mode points (RecXYZ at gWorkBuf + 0x52F0) */
    u8 filler271[0x274 - 0x271];
    struct TaskNode *scrollBlock;
    struct TaskNode *obj278; /* the result screen's cursor */
    struct TaskNode *marks[2];
    struct TaskNode *slotObjs[2];
    struct WorldEffect *effect;
    struct VoiceTask *timerObj;
    u8 filler294[0x29C - 0x294];
    struct DialogVoice voice29C;
    u32 word2B0;
    u16 unk2B4;
    u16 unk2B6;
    u8 unk2B8;
    u8 unk2B9;
    u8 unk2BA;
    u8 unk2BB;
    u8 uploadState;
    u8 mode2BD;
    union WorldStatusByte status;
    union WorldFlags2BFByte flags2BF; /* bits 6-7: press-count tier */
    union WorldFigMode2C0Byte figMode2C0;
    union WorldFlags2C1Byte flags2C1;
    u8 cmd2C2[2][3];
    u8 cmdA2C8[2][3];
    u8 cmdB2CE[2][3];
    u16 timer2D4;
    s16 timer2D6;
    struct Effect *oldEffect;
    struct ActionEntry *curEntry;
    u32 partGfx[3];
    u16 unk2EC;
    u16 unk2EE;
    u32 word2F0;
    u32 pending2F4;
    u8 flag2F8;
    u8 stateByte;
    u8 filler2FA[0x2FC - 0x2FA];
    struct Actor *table2FC[5];
    struct StatusTask *statusObj;
    u16 counter314;
    u16 scroll316;
    u32 levels318;
    u8 table31C[4];
    u8 table320[3];
    u8 table323[9];
    u8 table32C[18];
    u8 cursorB33E;
    u8 hero33F;
    u8 hero340;
    u8 count2;
    u8 cursor342;
    u8 count343;
    u8 cursor344;
    u8 unk345;
    u8 mode346;
    u8 sel347;
    u8 heroSel;
    u8 item349;
    u8 pick34A[3][2];
    u8 slot350[2];
    s8 cursor352;
    u8 filler353;
    s16 scrollStartX;
    s16 scrollStartY;
    s16 scrollDX;
    s16 scrollDY;
    u16 scrollSpeed;
    u16 scrollProgress;
    u8 filler360[0x364 - 0x360];
    struct DrawNode *node364;
    struct Sprite *marker368;
    struct Sprite *obj36C;
    struct TaskNode *digitObj;
    struct TaskNode *listOut;
    void *spriteChain;
    void *scrollObj37C;
    struct DisplayEntry *entry380[6];
    u32 unk398[3];
    u8 state3A4;
    u8 unk3A5;
    u8 count3A6;
    u8 filler3A7;
};

/* The actor of battle slot idx: 0-7 are the bodies of gWorld->slots, 8-15 are in an array in gWorkBuf. */
#define WORLD_SLOT_ACTOR(idx) (&gWorld->slots[idx]->body)
#define WORK_SLOT_ACTOR(idx) ((struct Actor *)(gWorkBuf + 0x980) + (idx) - 8)

#endif // GUARD_STRUCT_WORLD_H
