#ifndef GUARD_STRUCT_PAUSE_MENU_H
#define GUARD_STRUCT_PAUSE_MENU_H

#include "global.h"
#include "struct/task.h"
#include "struct/items.h"

class SplinePath;
class TileHeap;

struct KeyRecord;
class MapPicture;
class MenuScript;
class PaletteFader;
struct Sprite;

/* A layer slides out, gets another picture and slides in again. */
enum LayerState
{
    LAYER_RESTS,
    LAYER_LEAVES,
    LAYER_CHANGES,
    LAYER_RETURNS
};

/* A background layer of the pause menu. The first one is its slider, which uses pos and state the same
 * way. */
struct BgLayer
{
    s16 x;       /* horizontal scroll */
    s16 pos;     /* vertical scroll */
    u16 mapBase; /* VRAM offset of its tilemap; above 0x8000 its tiles are in character block 2, else in 0 */
    s16 target;  /* where LAYER_LEAVES stops (0: no target) */
    s16 end;     /* LAYER_CHANGES puts it here, LAYER_RETURNS moves it back to 0 */

    s8 step;
    s8 stepBack;
    u8 state; /* enum LayerState, of the slider SLIDE_... */
    u8 on;    /* set once the layer was switched on in DISPCNT */
};

/* A sprite of the menu that moves around. */
struct TweenEntry
{
    Sprite *sprite;

    /* the sprite's state, kept by PauseMenu::tween_save_sprite_state (unused) */
    u16 savedX;
    u16 savedY;
    u16 savedSpriteId;
    u16 savedSpeed; /* copies of speed, height and shown */
    u8 savedAnim;
    u8 savedFrame;
    u8 savedHeight;
    u8 savedAnimSpeed;

    /* 0x10 */
    u8 savedShown : 1;
    u8 savedHold  : 1;
    u8 savedFlipX : 1;
    u8 savedPrio0 : 2;
    u8 savedPrio1 : 2;
    u8 savedPrio2 : 2;
    u8 savedPrio3 : 2;

    u16 savedDepth;
    s32 x; /* position, 24.8 fixed point */
    s32 y;
    s32 startX;
    s32 startY;
    s32 endX;
    s32 endY;

    s16 velX; /* per-frame step in velocity mode */
    s16 velY;
    u16 frame;
    u16 duration; /* frames from start to end in interpolate mode */
    u8 angle;     /* direction of travel, 256 steps (PauseMenu::tween_move_to) */
    s16 stepX;    /* about how far it moves per frame, 0 while it stands */
    s16 stepY;
    u16 speed; /* of moves that give none, 8.8 pixels per frame */

    /* 0x3C */
    u8 shown : 1; /* 0: the sprite's slots are released */
    u8 mode  : 2; /* enum MenuTweenMode */
    u8 height;    /* text boxes point to a place this far above it */
};

/* TweenEntry.mode */
enum MenuTweenMode
{
    TWEEN_IDLE,
    TWEEN_AT_SPEED, /* moves by its velocity until it is there */
    TWEEN_IN_TIME   /* is there after `duration` frames */
};

#define TWEEN_STANDS 0xFF /* PauseMenu::tween_step: nothing to move */

/* PauseMenu.busy: the palettes fade while the menu opens, closes or changes the page */
enum PageFade
{
    PAGE_FADE_NONE,
    PAGE_FADE_RUNS,
    PAGE_FADE_HELD, /* half dark, until the new page is there */
    PAGE_FADE_BACK
};

/* PauseMenu.task.state */
enum PauseMenuState
{
    PAUSE_SETUP,
    PAUSE_UNPACK_SPRITES,
    PAUSE_COPY_SPRITES,
    PAUSE_INIT_SPRITES,
    PAUSE_MAKE_SPRITES,
    PAUSE_MAKE_TEXTS,

    PAUSE_LOAD_MAP_PICTURE,
    PAUSE_UNPACK_TILES,
    PAUSE_COPY_TILES,
    PAUSE_LOAD_MAPS,
    PAUSE_SET_DISPLAY,
    PAUSE_WAIT_UNPACK,

    PAUSE_FADE_IN, /* once the page has changed */
    PAUSE_WAIT_FADE_IN,
    PAUSE_SHOW_TITLE,
    PAUSE_WAIT_TITLE,
    PAUSE_OPEN, /* runs the page */

    PAUSE_RUN_SCRIPT = 19, /* before the title; not for a menu that the player has opened */
    PAUSE_FADE_OUT,
    PAUSE_CLOSE
};

#define PAUSE_LEAVE 2 /* PauseMenu::input returns this when the menu is to close, else 0 */

#define PAUSE_LAYERS 4  /* PauseMenu.layers */
#define PAUSE_TWEENS 12 /* PauseMenu.tweens */

/* PauseMenu.page */
enum PauseMenuPage
{
    PAUSE_PAGE_OVERVIEW,
    PAUSE_PAGE_ITEMS,
    PAUSE_PAGE_GEAR,
    PAUSE_PAGE_STATUS,
    PAUSE_PAGE_MAP,

    /* the page slides in or out (the slider's state) */
    PAUSE_SLIDE_ITEMS = 6,
    PAUSE_SLIDE_GEAR = 8,
    PAUSE_SLIDE_STATUS = 10,
    PAUSE_SLIDE_MAP = 12
};

/* The pause menu, a task whose parent is the room. */
class PauseMenu : public Task
{
public:
    Task *child;
    PaletteFader *fader; /* fades the palettes */
    MenuScript *script;
    MapPicture *mapPicture;
    SplinePath *spline; /* path of the icon (SplinePath::start) */
    Sprite *cursor;
    Sprite *title;
    Sprite *pageTitle;
    Sprite *bro;
    Sprite *item;
    Sprite *bros[2];
    Sprite *marks[2]; /* map: where the bros are */
    Sprite *mark;     /* map: where to go */
    Sprite *starPieces[4];
    Sprite *neonEggs[7];
    Sprite *badge;

    BgLayer *layers; /* the slider, then the layers of BG2, BG1 and BG0 */
    u8 items[26];    /* the lists of enum Bag */
    u8 keyItems[52];
    u8 beans[4];
    u8 pants[46]; /* the lists of enum GearList */
    u8 badges[44];
    u8 accessories[12];
    void *lineTable; /* WIN0H per line */
    u16 slotMask;    /* what obj_palettes_load returned, not read */
    u8 slideMax;
    u8 slideStep;
    s8 slideMin;
    u8 blendLo; /* BLDALPHA */
    u8 blendHi;

    u8 page;      /* enum PauseMenuPage */
    u8 filler150; /* unknown */
    u8 mode;      /* PAUSE_MODE_PLAYER, else row of gPauseMenuScripts (opened by a script) */
    u8 redraw;    /* enum PauseRedraw */
    u8 redrawStep;
    u8 transActive;
    u8 transTicks;
    u8 busy; /* enum PageFade */

    TweenEntry *tweens;          /* 12 sprites the scripts move */
    TileHeap *textHeap;          /* the text buffers come from it */
    u8 filler160[0x164 - 0x160]; /* unknown */
    s16 slideSpeed;
    u8 filler166; /* unknown */
    u8 slidePhase;
    u8 waveTimer;

    s32 gfxSize;        /* size of the unpacked graphics in work */
    const void *packed; /* ROM data being unpacked */
    void *work;
    s32 mapSize; /* size of the unpacked tilemap */
    u16 vramEnd; /* VRAM offset after the graphics loaded so far */
    u16 dispcnt;
    KeyRecord *keys;
    u16 savedKeyMask; /* the key settings from before the menu was opened */
    u8 savedKeyDelay;
    u8 savedKeyInterval;
    u8 waveFlag;
    u8 row; /* overview: entry under the cursor */
    u8 rowCount;

    u8 itemPick[3];  /* per item list: entry under the cursor, bit 7: ITEM_CHOSEN */
    u8 itemRow[3];   /* per item list: screen row of the cursor, 0-5 */
    u8 itemCount[3]; /* per item list: number of entries */
    u8 itemList;     /* enum Bag: the one shown */
    u8 filler195;    /* unknown */
    u8 target;       /* bro the chosen item is for, or ITEM_TARGET_* */
    u8 rebuildItem;  /* the item's sprite has to be set up again */
    u8 reelMode;     /* enum StatReel */
    u8 reelStat;     /* stat picked by the reel, or STAT_REEL_NONE */
    u8 reelPrev;
    u8 reelTimer;
    u8 filler19C[0x19E - 0x19C]; /* unknown */

    u8 gearList;     /* bits 0-6 enum GearList, bit 7 GEAR_LIST_OPEN */
    u8 gearBro;      /* the bro whose gear is shown */
    u8 gearState;    /* enum PauseBroState */
    u8 gearCount[3]; /* entries per gear list */
    u8 gearCursor;
    u8 gearRow;  /* screen row of the cursor, 0-5 */
    u8 gearSwap; /* 1: the icon of the changed gear flies to its place, 2: it lands */

    s32 iconX; /* 24.8 fixed point */
    s32 iconY;
    s16 iconPath[3][2];
    u8 statusBro;     /* the bro whose status is shown */
    u8 statusState;   /* enum PauseBroState */
    u8 mapNames;      /* 1: the names of the places are shown, NO_MAP: the bros are not on the map */
    u8 area[2];       /* area ids of the two map labels */
    u8 labelWidth[2]; /* pixel width of each label, rounded up */
    u8 labelX[2];
    u8 labelY[2];

    u16 bgBase[12];              /* VRAM offsets of the tilemaps, bits 11-15: screen block */
    void *pageMaps[11];          /* the tilemaps of the pages */
    u8 filler20C[0x220 - 0x20C]; /* unknown */
    u16 *textMap;                /* tilemap of the texts */
    u8 filler224[0x24C - 0x224]; /* unknown */

    u8 *description; /* text buffers (PauseMenu::texts_redraw) */
    u8 *list;
    u8 *effects;
    void *labelGfx[2]; /* rendered label tiles, 0x20-aligned inside */

    PauseMenu(u32 prio, const char *tag, u32 mode, s32 b, u32 flag);
    ~PauseMenu();
    virtual void run();

    /* Drawing the pages */
    u16 *overview_draw(u16 *oam);
    u16 *items_draw(u16 *oam);
    u16 *items_draw_labels(u16 *oam);
    u16 *gear_draw(u16 *oam);
    u16 *status_draw(u16 *oam);
    u16 *map_draw_labels(u16 *oam);
    u16 *draw_bro_levels(u16 *oam);

    /* Sliding the pages */
    u32 slider_step();
    u32 layer_step(BgLayer *layer, u8 bg);
    void transition_step();

    /* Texts and the title */
    void texts_redraw();
    u32 title_wave_step();

    /* The cursor and the sprites */
    void create_sprites();
    void cursor_show();
    void cursor_hide();

    /* Tweens: the sprites that move */
    void tween_move_to(u8 index, u32 mode, u32 relative, s32 x, s32 y, s16 speed);
    u8 tween_step(u8 index);
    void tween_save_sprite_state();
    void tween_create_sprite(u8 index, s32 spriteId);
    void tween_set_sprite(u8 index, s32 spriteId);
    void tween_set_anim(u8 index, u32 anim, s32 frame);

    /* Fades */
    void fade_in();
    void fade_out();
    bool fade_busy();

    /* Windows, tilemaps and helpers */
    void window_v_follow(s16 value, u8 index);
    u32 vram_addr_to_tile_num(u32 addr);
    void tilemap_fill_block(u16 *map, s32 x, s32 y, s32 w, s32 h, u16 start, u8 mode);
    u8 return_0();

private:
    /* Input: of the open page, and of each page */
    u8 input();
    u8 overview_input();
    u8 items_input();
    u8 gear_input();
    u32 status_input();
    s32 map_input();
};

/* BgLayer.state of the slider */
enum SlideState
{
    SLIDE_OVERVIEW, /* rests at 0x60 */
    SLIDE_TO_PAGE,
    SLIDE_PAGE, /* rests at 0 */
    SLIDE_TO_OVERVIEW
};

/* PauseMenu.mode of the menu that the player opened */
#define PAUSE_MODE_PLAYER 0xFF

/* PauseMenu.itemPick: the item is chosen, now its target is */
#define ITEM_CHOSEN     0x80
#define ITEM_INDEX_MASK 0x7F /* the rest: the entry under the cursor */

/* PauseMenu.reelMode */
enum StatReel
{
    STAT_REEL_ROLLS,
    STAT_REEL_STOPPED,
    STAT_REEL_HOLDS /* shows the stat that is raised */
};

/* PauseMenu.gearState, statusState */
enum PauseBroState
{
    PAUSE_BRO_SHOWN,
    PAUSE_BRO_TURNS, /* to the other bro */
    PAUSE_BRO_LEAVES /* back to the overview */
};

#define STAT_REEL_NONE  0xFF /* PauseMenu.reelStat */
#define STAT_REEL_STATS 6

/* PauseMenu.redraw */
enum PauseRedraw
{
    PAUSE_REDRAW_NONE,
    PAUSE_REDRAW_TEXTS,
    PAUSE_REDRAW_FREE, /* frees the buffers of the texts */
    PAUSE_REDRAW_ALLOC
};

#define NO_MAP 0xFF /* PauseMenu.mapNames */

/* VAR_MAP_GOAL and AreaEntry.layout, which are rows of gMapPlaces: some of the places */
enum MapPlaceId
{
    PLACE_HOOHOO_VILLAGE = 2,
    PLACE_HOOHOO_MOUNTAIN = 3,
    PLACE_WOOHOO_HOONIVERSITY = 16,
    PLACE_LITTLE_FUNGITOWN = 21,

    PLACE_GUFFAWHA_RUINS = 22,        /* Luigi goes there alone, Mario stays in Little Fungitown */
    PLACE_LITTLE_FUNGITOWN_BACK = 25, /* Luigi goes back to Mario */
    PLACE_STAR_PIECES = 26,           /* four of them */

    PLACE_FIRST_PIECE_MOVED = 30, /* where the first one is later on */
    PLACE_NEON_EGGS = 31,         /* seven of them */
    PLACE_SE_BEANBEAN_WOOHOO = 53 /* in front of the university */
};

/* A place on the world map (gMapPlaces) */
struct MapPlace
{
    u8 x;
    u8 y;
    u8 text; /* its name */
};

extern u16 *gCircleWindowNext;

#endif /* GUARD_STRUCT_PAUSE_MENU_H */
