#ifndef GUARD_STRUCT_WORLD_H
#define GUARD_STRUCT_WORLD_H

#include "global.h"
#include "struct/battle_params.h"
#include "struct/actor_part.h"
#include "struct/text_printer.h"
#include "struct/task.h"

struct BattleMap;

struct Actor;
struct BattleParams;
struct BrosAttack;
struct BlockListEntry;
struct DispEntry;
struct DrawNode;
struct Sprite;

/* World.slots[] entries of the two heroes; 0-5 are the party slots before them */
#define SLOT_MARIO 6
#define SLOT_LUIGI 7

/* The bro of a hero (ActorPart), by his place among the heroes' figures or by his slot */
#define OTHER_HERO(part)      (gWorld->heroes[(part)->id + 2])
#define OTHER_HERO_SLOT(part) (gWorld->slots[(part)->id + SLOT_LUIGI + 1])

/* The blocks of the battle menu (World.command) */
enum BattleCommand
{
    COMMAND_SOLO = 0,
    COMMAND_BROS = 1,
    COMMAND_ITEM = 2,
    COMMAND_FLEE = 3,

    /* only blocks of the ring, never in World.command */
    COMMAND_BLANK = 4,
    COMMAND_BACK = 5 /* ends the choice of a target or a list entry */
};

/* The lists behind the first three */
enum BattleList
{
    LIST_SOLO = 0,
    LIST_BROS = 1,
    LIST_ITEMS = 2
};

/* What a bro does alone (World.soloAttack; the rows of gMarioSoloAttacks and gLuigiSoloAttacks) */
enum SoloAttack
{
    SOLO_JUMP = 0,
    SOLO_HAMMER = 1,
    SOLO_HAND = 2 /* Mario's fire, Luigi's thunder */
};

/* World.brosAttack: the rows of gMarioBrosAttacks and gLuigiBrosAttacks, three for each solo attack */
enum BrosAttackRow
{
    MARIO_SPLASH_BROS = 0,
    MARIO_SWING_BROS = 1,
    MARIO_CHOPPER_BROS = 3,
    MARIO_FIRE_BROS = 6,

    LUIGI_BOUNCE_BROS = 0,
    LUIGI_KNOCKBACK_BROS = 3,
    LUIGI_CYCLONE_BROS = 4,
    LUIGI_THUNDER_BROS = 6
};

#define BROS_ROWS_PER_SOLO 3

/* The solo attack a row belongs to as a bit: 1 jump, 2 hammer, 4 hand */
#define BROS_ROW_SOLO_BIT(row) ((row) > 2 ? ((row) <= 5 ? 1 << SOLO_HAMMER : 1 << SOLO_HAND) : 1 << SOLO_JUMP)

/* ActorPart.attackFlags.attack of a hero whose turn is no solo attack */
#define HERO_ATTACK_BROS(row) ((row) + 3)
#define HERO_ATTACK_ITEM      0x1F

/* Nothing was picked: World.command, soloAttack, brosAttack, item, lastPick */
#define NOT_PICKED 0xFF

/* The row in a pick; bit 7 is only set by NOT_PICKED */
#define PICKED_ROW 0x7F

/* World.lastTarget: none yet */
#define NO_LAST_TARGET 0x80

/* World.attackKinds: the bros' last attacks, two bits for each */
enum AttackKind
{
    ATTACK_KIND_NONE = 0,
    ATTACK_KIND_JUMP = 1,
    ATTACK_KIND_HAMMER = 2,
    ATTACK_KIND_HAND = 3
};

#define ATTACK_KIND_OF_MARIO(kinds) ((kinds) & 3)
#define ATTACK_KIND_OF_LUIGI(kinds) (((kinds) >> 2) & 3)
#define MARIO_ATTACKS(kind)         (kind)
#define LUIGI_ATTACKS(kind)         ((kind) << 2)

/* WorldMode.advance: what the bros attack does about its advanced form */
enum BrosAdvance
{
    ADVANCE_NONE = 0,
    ADVANCE_HINT = 1,   /* a sign without the button shows when it could start */
    ADVANCE_KNOWN = 2,  /* the button shows */
    ADVANCE_RUNNING = 3 /* it is the advanced form */
};

/* World.brosMove: the Bros. Attack that runs, for remembering that its advanced form is known */
enum BrosMove
{
    BROS_SPLASH,
    BROS_SWING,
    BROS_CHOPPER,
    BROS_FIRE,
    BROS_BOUNCE,
    BROS_KNOCKBACK,
    BROS_CYCLONE,
    BROS_THUNDER
};

enum BattlePhase
{
    BATTLE_PHASE_SETUP,
    BATTLE_PHASE_OPENING,
    BATTLE_PHASE_TURNS
};

/* World.mode */
struct WorldMode
{
    u8 phase : 2; /* enum BattlePhase */

    /* bros attacks, a bit per bro (1: Mario, 2: Luigi): the presses still to come, and those made in this
     * frame */
    u8 pressOpen : 2;
    u8 pressDone : 2;
    u8 advance   : 2; /* enum BrosAdvance */
} __attribute__((packed));

/* World.brosFlags */
struct WorldBrosFlags
{
    u8 refreshPalette : 1; /* OBJ palette 13 has to be put back (menu_palette_borrow) */
    u8 dimmed         : 1; /* the background is darkened; bros_undim_background undoes it */

    /* set up from the level of the bros attack: how much help the presses get */
    u8 dims        : 1; /* the background darkens before a press */
    u8 slowPress   : 1; /* and the heroes slow down */
    u8 showButtons : 1; /* the buttons show */
    u8 unused5     : 1; /* set from the level, too, but never read */
    u8 bothReturn  : 1; /* the other hero goes back to its place, too, even from the air */
    u8 carrying    : 1; /* a hero carries the other one, who has no HP left (WorldKo) */
} __attribute__((packed));

/* World.displayFlags */
struct WorldDisplayFlags
{
    u8 perfect     : 1; /* every press of the bros attack was right */
    u8 popupBusy   : 1; /* a popup is on the screen (set in every frame it is) */
    u8 heroJumps   : 1; /* a hero jumps for fun (bro_jump_try) */
    u8 hideSigns   : 1; /* no signs over the bros in the enemies' turn */
    u8 unpackBusy  : 1;
    u8 lineBuffer  : 1; /* the half of BattleWork.lines that is shown */
    u8 textChanged : 1;
    u8 hidePanels  : 1; /* never set */
} __attribute__((packed));

/* World.flags */
struct WorldFlags
{
    u8 doubleDamage : 1; /* a hero wears the gear for it: hits do twice the damage, on both sides */
    u8 mapMoves     : 1; /* a movement stream shifts the battle map */

    /* a bit per bro (1: Mario, 2: Luigi) whose part has run this frame (contact_list_update) */
    u8 heroDone : 2;
    u8          : 4;
} __attribute__((packed));

/* World.turnFlags */
struct WorldTurnFlags
{
    u8 canDodge   : 1; /* an enemy attacks: A and B make the heroes dodge */
    u8 scriptOver : 1;
    u8 scriptBusy : 1; /* a thread of a part's script still runs */
    u8 fadedOut   : 1; /* the screen has gone dark at the end of the battle */
    u8 noCancel   : 1; /* the list of the battle menu can't be left */
    u8 menuOpen   : 1;
    u8 brosLevel  : 2; /* level of the bros attack going on, 0-2 */
} __attribute__((packed));

/* WorldKo.state */
enum KoState
{
    KO_NONE = 0,
    KO_DOWN = 1, /* a hero has no HP left */
    KO_SEEN = 2, /* the other hero has reacted to it */
    KO_PICKING_UP = 3
};

/* When it is Luigi's turn: some trousers bind it to Mario's */
enum TurnOrder
{
    TURN_ORDER_BY_SPEED,
    TURN_ORDER_AFTER_MARIO, /* right after his */
    TURN_ORDER_BEFORE_MARIO
};

/* World.ko, with a few flags of the turn */
struct WorldKo
{
    u8 state     : 2; /* enum KoState */
    u8 hero      : 1; /* the one who is down (0: Mario, 1: Luigi) */
    u8 marksHeld : 1; /* the marks of raised and lowered stats stand still */
    u8 acted     : 1; /* the battler whose turn it is has started an attack */
    u8 gameOver  : 1;
    u8 turnOrder : 2; /* enum TurnOrder */
} __attribute__((packed));

/* World.hitFlags */
struct WorldHitFlags
{
    /* a hero has been hit in this battle: the gear that doubles the experience does nothing */
    u8 heroHurt    : 1;
    u8 landedOn    : 1; /* the last hit was a hero landing on an enemy (HIT_LANDS_ON) */
    u8 fixedDamage : 1; /* the hit does 1 damage, whatever the gear */
    u8 blocksKeys  : 1; /* a script limits the keys (blockedKeys) */
    u8             : 4;
} __attribute__((packed));

/* World.affine */
struct WorldAffineFlags
{
    u8 affineNext : 5; /* the 32 OAM affine parameter slots are handed out downwards */

    /* a command block is on the move, the others stand still: 1-4 the one of commandBlocks, 5 takenBlock */
    u8 movingBlock : 3;
} __attribute__((packed));

/* World.status */
struct WorldStatus
{
    u8 luigiLeads : 1; /* see struct BattleParams */
    u8            : 2;
    u8 count      : 3; /* status icons (BattleWork.rewards) */
    u8 confirm    : 1; /* the button of the hero whose turn it is was pressed, */
    u8 cancel     : 1; /* that of the other hero */
} __attribute__((packed));

/* World.targetMode: whose battlers can be picked, ActorMode.side (SIDE_OUT: a hero that is down) */
#define TARGET_SIDE 0x7F
#define TARGET_BOTH 0x80 /* an item for both heroes, both are marked */

/* World.soloCursor, ...: the entry of a list, and whether another list is in use now */
#define CURSOR_ENTRY 0x7F
#define CURSOR_AWAY  0x80

struct World
{
    union
    {
        void *tiles; /* before the battle starts: of its first sprites (0x700A) */
        struct Sprite *sprite;
        struct WipeTask *wipe; /* game over: closes around the hero who fell last */
    } screen;

    u8 heroesLeft;  /* 0: the battle is lost */
    u8 enemiesLeft; /* 0: the battle is won */
    u8 filler6;
    struct WorldAffineFlags affine;
    u8 attackKinds    : 4; /* MARIO_ATTACKS(enum AttackKind) | LUIGI_ATTACKS(...) */
    u8 unused8        : 4;
    u8 palette15Users : 4; /* effects that have their colours in OBJ palette 15 */
    u8 busyKinds      : 4; /* 1 << ActorMode.side of the objects drawn or running a state */

    struct WorldMode mode;
    struct WorldDisplayFlags displayFlags;
    struct WorldBrosFlags brosFlags;
    struct WorldFlags flags;
    u8 brosMove; /* enum BrosMove */
    u8 fillerF;
    u8 holdTimer;
    u8 filler11;

    u16 usedPalettes; /* OBJ palettes of the sprites shown, the only ones uploaded */
    u16 paletteAnims; /* bit n: slot n of the fader moves the palette of a sprite */
    u16 expGain;
    u16 coinGain;
    u8 filler1A[0x1C - 0x1A];

    const struct BattleEntry *pickedBattle; /* its entry of gBattles */
    struct TaskNode stateTask;              /* runs the state functions of the battle */
    struct TaskNode *taskFree;              /* the pool of free nodes for the task lists and rasterList */
    struct TaskNode *blockingTasks;         /* the battle waits until it is empty */
    struct TaskNode *modelTasks;            /* point models */
    struct TaskNode *drawTasks;             /* numbers, marks and icons */
    struct TaskNode *lateTasks;             /* run at the end of the frame */
    struct TaskNode *frameTasks;
    struct Actor *objs;

    /* 0-5: party slots (in battle the six enemy parts), SLOT_MARIO and SLOT_LUIGI: the two bros */
    struct ActorPart *slots[8];
    struct Actor *layers;        /* bodies of the parts in play, linked by next */
    struct ActorPart *active;    /* the battler whose turn it is */
    struct ActorPart *heroes[2]; /* the two heroes: slots[SLOT_MARIO] and [SLOT_LUIGI] */
    struct ActorPart savedPart;  /* what place_part_in_slot keeps of a slot while it fills it anew */

    /* gMarioBrosAttacks or gLuigiBrosAttacks, the bros attacks of the active hero */
    struct BrosAttack *brosAttackRows;
    struct Actor *target;
    u16 *shadows[8]; /* pictures of the shadows on the ground (ActorShowFlags.shadow) */
    u8 filler1E0[0x1F0 - 0x1E0];
    u8 *tileBank;
    struct BlockListEntry *loadedBlocks;
    struct DispEntry *uploadTop;
    u8 filler1FC[0x200 - 0x1FC];
    struct Sprite *sprites[8];
    struct Sprite *hammerSprites[2]; /* the hammers: their palette depends on the hammer level */

    /* what hero_show_button shows, by HERO_PART_SLOT */
    struct Sprite *buttons[2];
    struct Sprite *buttonGlows[2];
    struct DrawNode *nodeFree;
    struct DrawNode *nodeUsed;

    /* free 0x1C-byte nodes: struct SpriteNode (sprite_node_alloc) or a number popup */
    union
    {
        struct SpriteNode *points;
        struct PopupNode *popups;
    } nodePool;
    struct BattleScript *cur;
    struct PaletteFader *fader; /* sprite slots of the menus, and the fade of the palettes */
    struct BattleMap *battleMap;
    struct TileWindow *tileWindow;
    struct RasterNode *rasterList;
    struct RasterNode *rasterCur;
    void (*frameHook)(void);

    /* the VBlank callback before light_shape_start or page_turn_start, NULL when both are off */
    void (*savedIrq)(void);

    /* each hero's state while it is parked (dodge_jump_try_float), by ~ActorPart.id */
    void (*savedState[2])(struct Actor *);

    union
    {
        u16 bldCnt;  /* kept while the iris effect is on (light_shape_start) */
        u16 picture; /* the one fx_picture_show shows */
    } __attribute__((packed)) effectState;

    u16 savedWinOut;
    u8 pointCount; /* number of special-mode points (BattleWork.points) */
    u8 filler271[0x274 - 0x271];

    struct TaskNode *scrollBlock;
    struct Actor *cursor; /* cursor_place: the target cursor, or the arrow on the level-up screen */
    struct TaskNode *hpPanels[2];
    struct TaskNode *dodgeSigns[2]; /* over the bros in the enemies' turn */
    struct ListWindow *listWindow;
    struct HintWindow *hintWindow;
    u8 filler294[0x29C - 0x294];

    struct TextPrinter hintText;
    u32 frameCount;
    u16 blockedKeys; /* keys that only buzz */
    u16 battle;      /* these five: see struct BattleParams */

    u8 background;
    u8 party; /* enum BattleParty */
    u8 opening;
    u8 round; /* 1 at the start, one more once everybody had a turn */
    u8 uploadState;
    u8 targetMode; /* TARGET_* */

    struct WorldStatus status;
    struct WorldTurnFlags turnFlags;
    struct WorldKo ko;
    struct WorldHitFlags hitFlags;

    /* the lists of the battle menu (enum BattleList): first entry shown, row of the cursor in the 5
     * shown, and both of each hero's last turn */
    s8 listScroll[3];
    s8 listRow[3];
    s8 savedScroll[2][3];
    s8 savedRow[2][3];

    u16 tally;
    s16 drainDamage; /* dealt with gear that gives the hero a tenth of it back */
    struct BattleParams *params;
    const struct ItemEntry *usedItem; /* the item being used */

    u32 partGfx[3];                 /* the graphics of up to three kinds of enemies */
    struct BattleGfxSizes gfxSizes; /* of partGfx */
    struct CellGrid *cellGrid;      /* uncovers the screen (cell_grid_step) */
    u32 pendingFlags;               /* script flags battle_raise_events_and_pause waits for */
    u8 paused;                      /* nonzero: the state and the objects do not run */
    u8 dodge;                       /* enum DodgeKind of the attack going on (Attack.dodge) */
    u8 filler2FA[0x2FC - 0x2FA];

    struct Actor *commandBlocks[4]; /* the blocks of the battle menu, on a ring over the hero */
    struct Actor *takenBlock[1];    /* the one the hero picked, off the ring */
    struct CommandRing *commandRing;
    s16 blockRadius;
    s16 blockAngle;
    u32 brosLevels; /* 2 bits per bros attack: the level picked for it */

    /* the entries of the battle menu and of its lists */
    u8 commands[4];    /* enum BattleCommand */
    u8 soloAttacks[3]; /* enum SoloAttack */
    u8 brosAttacks[9]; /* enum BrosAttackRow (rows of brosAttackRows) */
    u8 items[18];      /* rows of gItemTable */
    u8 commandCount;   /* how many of each */
    u8 soloCount;
    u8 brosCount;
    u8 itemCount;

    /* the entry under the cursor, CURSOR_* */
    u8 commandCursor;
    u8 soloCursor;
    u8 brosCursor;
    u8 itemCursor;

    /* what was picked: an entry of commands, ... or NOT_PICKED */
    u8 command;
    u8 soloAttack;
    u8 brosAttack;
    u8 item;
    u8 lastPick[3][2]; /* each hero's last pick, per list */
    u8 lastTarget[2];  /* and the slot of its last target, or NO_LAST_TARGET */
    s8 targetSlot;
    u8 filler353;

    s16 scrollStartX;
    s16 scrollStartY;
    s16 scrollDX;
    s16 scrollDY;
    u16 scrollSpeed;
    s16 scrollProgress;
    u8 filler360[0x364 - 0x360];

    struct DrawNode *targetMarks;
    struct Sprite *nameSign;
    struct Sprite *levelUpSign;
    struct TaskNode *levelNumber;
    struct TaskNode *levelUpBorder;
    struct Actor *ringObj; /* level-up screen: twelve sprites on a growing circle */
    struct Actor *lakitu;  /* level-up screen: he brings the cursor for the bonus */

    struct ResultCount *resultCounts[6];
    void *hintTexts[3]; /* the texts about the active hero the voice window shows in turn (hint_texts_set) */
    u8 hintTextIndex;
    u8 hintMode;
    u8 beatenKinds; /* entries of BattleWork.beatenIds */
    u8 filler3A7;
};

/* The actor of battle slot idx: 0-7 are the bodies of gWorld->slots, 8-15 are in an array in gWorkBuf. */
#define WORLD_SLOT_ACTOR(idx) (&gWorld->slots[idx]->body)

static inline void *world_focus(struct World *world)
{
    return world->battleMap;
}

extern struct World *gWorld;

#endif /* GUARD_STRUCT_WORLD_H */
