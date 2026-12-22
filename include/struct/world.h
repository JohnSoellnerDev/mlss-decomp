#ifndef GUARD_STRUCT_WORLD_H
#define GUARD_STRUCT_WORLD_H

#include "global.h"
#include "struct/battle_entry.h"
#include "struct/actor_part.h"
#include "struct/dialog_voice.h"
#include "struct/task_node.h"

struct MapTile;

struct MapWindow;

struct BattleMap;

struct FieldMap;

struct Actor;
struct BattleParams;
struct BrosAttack;
struct BlockListEntry;
struct DispEntry;
struct DrawNode;
struct Sprite;

/* World.slots[] entries of the two heroes; 0-5 are the party slots before them */
#define HERO_SLOT_A 6
#define HERO_SLOT_B 7

/* The blocks of the battle menu (World.command) */
enum BattleCommand
{
    COMMAND_SOLO = 0,
    COMMAND_BROS = 1,
    COMMAND_ITEM = 2,
    COMMAND_FLEE = 3
};

/* The lists behind the first three */
enum BattleList
{
    LIST_SOLO = 0,
    LIST_BROS = 1,
    LIST_ITEMS = 2
};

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
    u8 bit3 : 1;
    u8 : 4;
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
    u8 luigiLeads : 1; /* see struct BattleParams */
    u8 : 2;
    u8 count : 3; /* status icons (BattleWork.rewards) */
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
    u8 heroesLeft; /* 0: the battle is lost */
    u8 enemiesLeft; /* 0: the battle is won */
    u8 filler6;
    union WorldAffineByte affine;
    u8 attackKinds : 4; /* 2 bits per hero: the last attack was 1 jump, 2 hammer, 3 hand */
    u8 unused8 : 4;
    u8 busyKinds; /* bits 4-7: what process_object_chain found running */
    union WorldModeByte mode;
    union WorldFlags0BByte flags0B;
    union WorldFlagsCByte flagsC; /* bit 3 picks the slow frame setup */
    union WorldFlagsByte flags;
    u8 brosMove; /* 0-7: which kind of bros move runs */
    u8 fillerF;
    u8 holdTimer;
    u8 filler11;
    u16 flags12;
    u16 spriteSlots; /* bit n: sprites[n] is taken */
    u16 expGain;
    u16 coinGain;
    u8 filler1A[0x1C - 0x1A];
    const struct BattleEntry *pickedBattle; /* its entry of gTaskPickTable */
    struct TaskNode stateTask; /* runs the state functions of the battle */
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
    struct BrosAttack *brosAttackRows; /* gStatusRowA or gStatusRowB, the bros attacks of the active hero */
    struct Actor *target;
    u16 *frames[8];
    u8 filler1E0[0x1F0 - 0x1E0];
    u8 *tileBank;
    struct BlockListEntry *list1F4;
    struct DispEntry *uploadTop;
    u8 filler1FC[0x200 - 0x1FC];
    struct Sprite *sprites[8];
    struct Sprite *hammerSprites[2]; /* the hammers: their palette depends on the hammer level */
    struct Sprite *partsB[2];
    struct Sprite *partsA[2];
    struct DrawNode *nodeFree;
    struct DrawNode *nodeUsed;
    /* free 0x1C-byte nodes: struct SpriteNode (sprite_node_alloc) or a number popup */
    struct PopupNode *nodePool;
    struct BattleScript *cur;
    struct Menu *menu248;
    struct BattleMap *battleMap;
    void *slot4;
    struct RasterNode *rasterList;
    struct RasterNode *rasterCur;
    void (*frameHook)(void);
    u32 saved260; /* IRQ 2 callback saved by enter_special_mode; nonzero while that mode is on */
    /* each hero's state while it is parked (try_park_in_slot), by ~Data.slot */
    void (*savedState[2])(struct Actor *);
    u16 tile26C;
    u16 tile26E;
    u8 count270; /* number of special-mode points (BattleWork.points) */
    u8 filler271[0x274 - 0x271];
    struct TaskNode *scrollBlock;
    struct Actor *cursorObj; /* place_world_object: the target cursor, or the arrow on the level-up screen */
    struct TaskNode *marks[2];
    struct TaskNode *slotObjs[2];
    struct WorldEffect *effect;
    struct VoiceTask *timerObj;
    u8 filler294[0x29C - 0x294];
    struct DialogVoice voice29C;
    u32 frameCount;
    u16 blockedKeys; /* keys that only buzz */
    u16 battle; /* these five: see struct BattleParams */
    u8 background;
    u8 party;
    u8 opening;
    u8 round; /* 1 at the start, one more once everybody had a turn */
    u8 uploadState;
    u8 mode2BD;
    union WorldStatusByte status;
    union WorldFlags2BFByte flags2BF; /* bits 6-7: press-count tier */
    union WorldFigMode2C0Byte figMode2C0;
    union WorldFlags2C1Byte flags2C1;
    /* the lists of the battle menu (enum BattleList): first entry shown, row of the cursor in the 5
     * shown, and both of each hero's last turn */
    s8 listScroll[3];
    s8 listRow[3];
    s8 savedScroll[2][3];
    s8 savedRow[2][3];
    u16 timer2D4;
    s16 timer2D6;
    struct BattleParams *params;
    struct ActionEntry *curEntry;
    u32 partGfx[3]; /* the graphics of up to three kinds of enemies */
    struct BattleGfxSizes gfxSizes; /* of partGfx */
    void *objHook; /* reset_obj_hook gets it at the end */
    u32 pending2F4;
    u8 paused; /* nonzero: the state and the objects do not run */
    u8 dodge; /* enum DodgeKind of the attack going on (Attack.dodge) */
    u8 filler2FA[0x2FC - 0x2FA];
    struct Actor *commandBlocks[5]; /* the blocks of the battle menu, on a ring over the hero */
    struct StatusTask *statusObj;
    u16 blockRadius;
    u16 blockAngle;
    u32 brosLevels; /* 2 bits per bros attack: the level picked for it */
    /* the entries of the battle menu and of its lists */
    u8 commands[4]; /* enum BattleCommand */
    u8 soloAttacks[3]; /* 0 jump, 1 hammer, 2 hand */
    u8 brosAttacks[9]; /* rows of brosAttackRows */
    u8 items[18]; /* rows of gItemTable */
    u8 commandCount; /* how many of each */
    u8 soloCount;
    u8 brosCount;
    u8 itemCount;
    /* the entry under the cursor; bit 7: not picked yet */
    u8 commandCursor;
    u8 soloCursor;
    u8 brosCursor;
    u8 itemCursor;
    /* what was picked: an entry of commands, ... (0xFF: none) */
    u8 command;
    u8 soloAttack;
    u8 brosAttack;
    u8 item;
    u8 lastPick[3][2]; /* each hero's last pick, per list */
    u8 lastTarget[2]; /* and the slot of its last target; 0x80: none */
    s8 targetSlot;
    u8 filler353;
    s16 scrollStartX;
    s16 scrollStartY;
    s16 scrollDX;
    s16 scrollDY;
    u16 scrollSpeed;
    u16 scrollProgress;
    u8 filler360[0x364 - 0x360];
    struct DrawNode *node364;
    struct Sprite *markerSprite;
    struct Sprite *panelSprite;
    struct TaskNode *digitObj;
    struct TaskNode *listOut;
    struct Actor *ringObj; /* level-up screen: twelve sprites on a growing circle */
    struct Actor *arrowsObj; /* level-up screen: the arrows beside the rows */
    struct DisplayEntry *entry380[6];
    u32 unk398[3];
    u8 state3A4;
    u8 unk3A5;
    u8 beatenKinds; /* entries of BattleWork.beatenIds */
    u8 filler3A7;
};

/* The actor of battle slot idx: 0-7 are the bodies of gWorld->slots, 8-15 are in an array in gWorkBuf. */
#define WORLD_SLOT_ACTOR(idx) (&gWorld->slots[idx]->body)

#endif // GUARD_STRUCT_WORLD_H
