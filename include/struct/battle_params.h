#ifndef GUARD_STRUCT_BATTLE_PARAMS_H
#define GUARD_STRUCT_BATTLE_PARAMS_H

#include "global.h"
#include "struct/field_map.h"
#include "struct/task.h"

enum BattleResult
{
    BATTLE_WON = 0,
    BATTLE_FLED = 1,
    BATTLE_LOST = 2
};

/* How the bro met the enemy a battle starts with (BattleParams.opening) */
enum BattleStart
{
    BATTLE_START_TOUCH,
    BATTLE_START_STOMP,     /* he jumped on it */
    BATTLE_START_HAMMER,    /* he hit it with the hammer */
    BATTLE_START_SPIKED,    /* he jumped on an enemy with spikes */
    BATTLE_START_CAUGHT,    /* it ran into the bro behind, or attacked */
    BATTLE_START_SPIKE_GEAR /* he jumped on an enemy with spikes but wears the gear for it */
};

#define NO_MENU   (-2) /* BattleParams.menu, Room.menuId */
#define NO_BATTLE -1   /* BattleParams.nextBattle */

/* Who fights */
enum BattleParty
{
    PARTY_MARIO_LEADS, /* both, he has come first */
    PARTY_LUIGI_LEADS,
    PARTY_MARIO_ALONE,
    PARTY_LUIGI_ALONE
};

/* What a battle is started with (battle_task_init gets the room's copy), and its result */
struct BattleParams
{
    u16 battle; /* entry of gBattles */
    s8 background;
    s8 music;          /* > 0: a song, -1: the usual one (battle_start_music) */
    u8 opening;        /* enum BattleStart */
    u8 result     : 2; /* enum BattleResult */
    u8 party      : 2; /* enum BattleParty */
    u8 luigiLeads : 1; /* the opening is Luigi's */
    u8 unused5    : 3;

    s16 menu;       /* menu to open when it is over, NO_MENU */
    s16 nextBattle; /* the battle to go on with, or NO_BATTLE */
    u16 fadeColour;
};

/* An enemy of a battle; its place comes from gBattleLayouts */
struct BattleEnemy
{
    u16 id;       /* index in gPartTemplates */
    u8 later : 1; /* not there at the start */
    s8 gfx   : 3; /* which of World.partGfx has its graphics (negative: none) */
    u8 ring  : 2; /* not 0: belongs together with the others that have the same number (ActorPart.link) */
    u8       : 2;
    u8 filler3;
};

/* BattleEntry.flags */
#define BATTLE_CHANCE  0x7F /* in percent; else it is one of the next entries */
#define BATTLE_NO_FLEE 0x80

/* An entry of gBattles: a battle */
struct BattleEntry
{
    u8 flags;      /* BATTLE_CHANCE, BATTLE_NO_FLEE */
    u8 layout;     /* row of gBattleLayouts */
    u8 gfxSizes;   /* entry of gBattleGfxSizes */
    s8 background; /* <= 0: the one of the room (gRoomBattleBackgrounds) */
    u32 script;
    struct BattleEnemy enemies[6];
};

/* An entry of gBattleGfxSizes: the room for the graphics of the up to three kinds of enemies, in tiles */
struct BattleGfxSizes
{
    u32 size0 : 10;
    u32 size1 : 10;
    u32 size2 : 10;
    u32       : 2;
};

/* The place of an enemy on the battle field (gBattleLayouts) */
struct BattlePlace
{
    s32 x     : 10;
    s32 y     : 10;
    s32 z     : 10;
    u32 flipX : 1;
    u32       : 1;
};

/* One of a battle map's tile rectangle animations: every durations[frame] frames the next frame's
 * rectangles are put on the two layers. */
struct MapTileAnim
{
    u8 active;
    u8 type;
    u8 frame;
    u8 timer;
    u8 frameCount;
    u8 filler5;
    u8 durations[16];
    u8 filler16[0x18 - 0x16];

    u16 *rects0[16]; /* on layer 0 (NULL: none) */
    u16 *rects1[16];
};

struct PaletteFader;

/* The background of a battle: two layers of metatiles (BG0 and BG1), BG1 the ground that follows the
 * camera, BG0 with its own parallax or drift. */
struct BattleMap
{
    struct Task task;
    s16 phase;    /* loading phase, -4 to 0 (battle_bg_step) */
    u16 selector; /* the map's row in gBattleBgs */

    s16 moveX; /* pixels the camera moves this frame */
    s16 moveY;
    s16 baseX; /* offset of BG0 */
    s16 baseY;
    s16 scaleX; /* parallax factor of BG0, 4 = 1:1 */
    s16 scaleY;

    u8 filler2C;
    u8 driftPhase;
    u8 driftRate; /* quarter steps a frame */
    u8 filler2F;
    u16 backX;   /* scroll of BG0 */
    s16 groundX; /* scroll of BG1 */
    u16 backY;
    s16 groundY;
    u16 *bgBuf;   /* tilemap of BG0 and BG1 */
    u16 *tilemap; /* 0x200 metatile numbers a layer */
    void *tileBuf;
    u16 (*metatiles)[4];
    struct MapTileAnim tileAnims[4];
    struct MapAnimSlot anim[16];
    struct PaletteFader *fader; /* runs the palette animations */
    u8 paletteAnims[4];         /* their slots in the fader */
    u8 animLock;                /* stops the tile animations */
    u8 filler771[0x774 - 0x771];
    s16 cameraX;
    s16 cameraY;
    s16 targetX; /* where the camera moves next */
    s16 targetY;
};

extern const struct BattleEntry gBattles[];
extern const struct BattlePlace gBattleLayouts[][6];

#endif /* GUARD_STRUCT_BATTLE_PARAMS_H */
