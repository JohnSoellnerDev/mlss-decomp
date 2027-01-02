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

/* What a battle is started with (BattleTask() gets the room's copy), and its result */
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
    u16 fadeColor;
};

/* BattleEnemy.gfx: nothing is loaded for it */
#define NO_PART_GFX 3

/* An enemy of a battle; its place comes from gBattleLayouts */
struct BattleEnemy
{
    u16 id;       /* enum EnemyId; 0 where there is no enemy (and gfx is NO_PART_GFX) */
    u8 later : 1; /* not there at the start */
    s8 gfx   : 3; /* which of World.partGfx has its graphics or NO_PART_GFX */
    u8 ring  : 2; /* not 0: belongs together with the others that have the same number (ActorPart.link) */
    u8       : 2;
};

/* BattleEntry.flags */
#define BATTLE_CHANCE  0x7F /* in percent; else it is one of the next entries */
#define BATTLE_NO_FLEE 0x80

/* BattleEntry.background */
#define ROOM_BACKGROUND 0

/* An entry of gBattles: a battle */
struct BattleEntry
{
    u8 flags;      /* BATTLE_CHANCE, BATTLE_NO_FLEE */
    u8 layout;     /* row of gBattleLayouts */
    u8 gfxSizes;   /* entry of gBattleGfxSizes */
    s8 background; /* ROOM_BACKGROUND (or less): the one of the room (gRoomBattleBackgrounds) */
    ScriptAddr script;
    BattleEnemy enemies[6];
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
    u8 filler5; /* unknown */
    u8 durations[16];

    u16 *rects0[16]; /* on layer 0 (NULL: none) */
    u16 *rects1[16];
};

class PaletteFader;

/* The background of a battle: two layers of metatiles (BG0 and BG1), BG1 the ground that follows the
 * camera, BG0 with its own parallax or drift. */
class BattleBackground : public Task
{
public:
    /* The phase and the map it shows */
    s16 phase;    /* loading phase, -4 to 0 (BattleBackground::run) */
    u16 selector; /* the map's row in gBattleBgs */

    /* How the camera moves and the layers scroll */
    s16 moveX; /* pixels the camera moves this frame */
    s16 moveY;
    s16 baseX; /* offset of BG0 */
    s16 baseY;
    s16 scaleX; /* parallax factor of BG0, 4 = 1:1 */
    s16 scaleY;

    /* Drift and the scroll positions */
    u8 filler2C; /* unknown */
    u8 driftPhase;
    u8 driftRate; /* quarter steps a frame */
    u16 backX;    /* scroll of BG0 */
    s16 groundX;  /* scroll of BG1 */
    u16 backY;
    s16 groundY;

    /* The tilemaps, palettes and tile animations */
    u16 *bgBuf;   /* tilemap of BG0 and BG1 */
    u16 *tilemap; /* 0x200 metatile numbers a layer */
    void *tileBuf;
    u16 (*metatiles)[4];
    MapTileAnim tileAnims[4];
    MapAnimSlot anim[16];
    PaletteFader *fader; /* runs the palette animations */
    u8 paletteAnims[4];  /* their slots in the fader */
    u8 animLock;         /* stops the tile animations */
    BattleBackground(u8 prio, const char *tag, u16 selector, s16 x, s16 y, PaletteFader *fader);
    ~BattleBackground();
    virtual void run();

    /* Drawing the layers */
    void draw();
    void draw_layers();
    void draw_metatile(u16 layer, s16 col, s16 row, u16 tile);
    void put_rect(u16 layer, u16 *rect);

    /* Loading the map */
    void load_layouts();
    void load_metatiles();
    void upload_tiles(u16 tileSlot, u8 tileCount, u16 tileset);
    void load_tile_anims();
    void load_rect_anims();
    void start_palette_anims();

    /* Moving and scrolling */
    void move(s16 x, s16 y);
    void write_scroll();

    /* Tile animations */
    void step_tile_anims();
    void step_rect_anims();
};

/* The map a battle takes place on */
class BattleMap : public BattleBackground
{
public:
    /* Where the camera is and where it goes */
    s16 cameraX;
    s16 cameraY;
    s16 targetX; /* where the camera moves next */
    s16 targetY;

    BattleMap(u8 prio, const char *tag, u8 cfg, s16 x, s16 y, PaletteFader *fader);
    BattleMap(u8 prio, const char *tag, u8 cfg, PaletteFader *fader);
    ~BattleMap();

    /* The camera */
    void scroll();
    s16 camera_x();
    s16 camera_y();
    void set_camera(s32 x, s32 y);
    void move_camera(s32 dx, s32 dy);

    /* Placing things on the screen */
    void place_actor_sprite(Actor *obj);
    void place_sprite(Sprite *sprite, u32 x, u32 y, u32 z, u32 unused);
    void place_sprite_flat(Sprite *sprite, s32 x, s32 y, s32 z);
    void world_to_screen(s32 *x, s32 *y, s32 *z, u32 hide);
    void point_to_screen(s32 *x, s32 *y, s32 *z, u32 e);
    void screen_to_map(s32 *x, s32 *y);
};

extern BattleEntry gBattles[];
extern BattleGfxSizes gBattleGfxSizes[];
extern BattlePlace gBattleLayouts[][6];

#endif /* GUARD_STRUCT_BATTLE_PARAMS_H */
