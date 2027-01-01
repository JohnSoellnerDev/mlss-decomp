#ifndef GUARD_STRUCT_FIELD_MAP_H
#define GUARD_STRUCT_FIELD_MAP_H

#include "global.h"
#include "struct/task.h"

/* MapAnimSlot.state: the high nibble says what the slot does, the low nibble is its mode */
#define MAP_ANIM_MODE_LOOP     0
#define MAP_ANIM_MODE_PINGPONG 1
#define MAP_ANIM_MODE_ONCE     2
#define MAP_ANIM_WAITING       0x10 /* shows a frame until timer runs out */
#define MAP_ANIM_NEXT_FRAME    0x20 /* the next frame is due */

/* A running tile animation of a map: replaces tileCount tiles from vramTile on. */
struct MapAnimSlot
{
    u8 state; /* 0: free */
    u8 filler1;
    u16 vramTile;
    u8 tileCount;
    u8 timer;
    s8 frameCount;
    s8 frame;
    u8 turns; /* ping-pong: turns so far; odd while running backwards */
    u8 filler9;

    u16 tilesets[16]; /* gMapAnimTiles entry of each frame */
    u16 durations[16];
    u8 filler4A[0x4C - 0x4A];
};

/* One frame of a tile animation in ROM. */
struct MapAnimFrame
{
    u16 tileset;
    u16 duration; /* with MAP_ANIM_FRAME_LAST */
};

#define MAP_ANIM_FRAME_LAST 0x8000

/* One tile animation of a map's list in ROM (gMapTileAnims). */
struct MapAnimEntry
{
    u8 flags;          /* MAP_ANIM_ENTRY_* */
    u32 mode      : 2; /* MAP_ANIM_MODE_* */
    u32 vramTile  : 10;
    u32 tileCount : 5;
    const MapAnimFrame *frames;
};

#define MAP_ANIM_ENTRY_ON_DEMAND 0x40 /* not started with the map (FieldMap::start_tile_anim does it) */
#define MAP_ANIM_ENTRY_LAST      0x80

/* A change to a map, like a bridge that appears: rectangles of metatiles and collision tiles. */
struct MapChange
{
    u16 *rects[3]; /* for each layer (NULL: none) */
    u8 *gridRect;

    /* the event flag that keeps the change: MAP_CHANGE_FLAG_BASE + flag, or MAP_CHANGE_NO_FLAG */
    u16 flag  : 15;
    u32 id    : 8;
    u32 group : 8; /* changes made together */
    u8 last   : 1;
};

#define MAP_CHANGE_NO_FLAG   0x7FFF
#define MAP_CHANGE_FLAG_BASE 0x720 /* event flags of the map changes (test_flag / set_flag) */

/* The changes of a map and the set in gMapChangeMetatileSets with their metatiles (from number 0x400 on) */
struct MapChangeSet
{
    const MapChange *list;
    u16 set;
};

struct MapTile;
class PaletteFader;

/* One keyframe of a map's alpha-blend animation, packed in a word. */
struct BlendKeyframe
{
    u32 eva      : 5; /* BLDALPHA first-target coefficient */
    u32 evb      : 5; /* BLDALPHA second-target coefficient */
    u32 duration : 8;
    u8 last      : 1;
};

/* Loading a map takes several frames (FieldMap.phase, MapPicture.phase, BattleMap.phase, MenuMap.phase). */
enum MapPhase
{
    MAP_PHASE_START = -5,
    MAP_PHASE_TILES_1, /* the parts of the tileset are unpacked one by one */
    MAP_PHASE_TILES_2,
    MAP_PHASE_TILES_3,
    MAP_PHASE_LAYERS,
    MAP_PHASE_READY,
};

/* The layers. BG1 and BG2 follow the main one, each at a speed of its own. */
enum MapLayer
{
    MAP_BG1,
    MAP_BG2,
    MAP_MAIN, /* BG3 */
};

/* The edges of the map the camera has reached (FieldMap::aim_camera) */
enum MapEdge
{
    MAP_EDGE_TOP = 1 << 0,
    MAP_EDGE_BOTTOM = 1 << 1,
    MAP_EDGE_LEFT = 1 << 2,
    MAP_EDGE_RIGHT = 1 << 3,
};

/* The map of a room: three BG layers of metatiles (0: BG1, 1: BG2, 2: BG3, the main layer), their
 * scrolling, the collision grid, and the map's tile, blend and line-scroll animations. */
class FieldMap : public Task
{
public:
    s16 phase;    /* enum MapPhase (FieldMap::run) */
    u16 selector; /* the map's row in gMapLayoutSets */
    u8 filler20[0x22 - 0x20];

    s16 startX; /* camera position the map starts with */
    s16 startY;
    u16 gridCols; /* size of the collision grid: that of the last layer loaded, the main one */
    u16 gridRows;
    u16 stride[3]; /* metatiles per row of each layer (mapCols rounded up to 4) */
    u16 rows[3];   /* mapRows, cut to 8 bits */
    u16 pixelW[3];
    u16 pixelH[3];
    u16 mapCols[3]; /* size in metatiles */
    u16 mapRows[3];

    s16 scrollX[3]; /* camera position on each layer, in pixels */
    s16 scrollY[3];
    s16 screenX[3]; /* the same as written to the BG scroll registers: doesn't wrap with the layer */
    s16 screenY[3];
    s16 stepX[3]; /* pixels to scroll this frame */
    s16 stepY[3];
    s16 baseX[3]; /* offset of a parallax layer: scrollX = (screenX[2] * scaleX >> 2) + baseX */
    s16 baseY[3];

    s16 scaleX[3]; /* parallax factor, 4 = 1:1 */
    s16 scaleY[3];
    u8 layerFlags[3]; /* MAP_LAYER_*, low bits: drift direction (gDriftX, gDriftY) */
    u8 driftPhase[3];
    u8 driftRate[3]; /* quarter steps a frame */
    u8 filler93;

    u16 *bgBuf;         /* tilemap of BG1-BG3, copied to VRAM when bgDirty is set */
    u16 *tilemap;       /* 0x800 metatile numbers a layer */
    u8 *grid;           /* collision tile of each metatile */
    MapTile *gridTiles; /* the 256 collision tiles */
    void *tileBuf;
    u16 (*metatiles)[4];
    MapAnimSlot anim[16];

    u8 blendFlags;   /* BLEND_ANIM_ACTIVE | a BLEND_ANIM_* mode */
    u8 blendBounces; /* ping-pong: turns so far; odd while walking backwards */
    u8 blendFrame;
    u8 filler56F;
    u16 blendBldCnt;
    u16 blendTimer; /* frames left on the current keyframe */
    BlendKeyframe *blendKeys;
    u8 loaded;     /* the layers are still in memory (FieldMap::reload_vram) */
    u8 bgDirty[3]; /* set: the tilemap is copied to VRAM; only the first one is used */

    PaletteFader *fader; /* runs the palette animations */
    u8 paletteAnims[4];  /* their slots in the fader */
    u8 lineScrollOn;
    u8 waveLayer; /* the layer the line scroll moves */
    u8 waveTop;   /* first and last line that waves */
    u8 waveBottom;

    u8 waveSpeed; /* waves that move the lines sideways (WAVE_VERTICAL: up and down) */
    u8 filler589;
    u16 waveFreq;
    u16 waveAmp;
    u16 wavePhase;
    u16 waveFreqY; /* waves that move the lines up and down in the modes with both */
    u16 waveAmpY;
    u16 wavePhaseY;
    u8 waveSpeedY;
    u8 waveMode; /* WAVE_* */
    u8 waveGrowTimer;
    u8 changed; /* a map change was made this frame (FieldMap::make_change) */
    u8 filler59A[0x59C - 0x59A];

    FieldMap(u8 prio, const char *tag, u16 selector, s16 x, s16 y, PaletteFader *fader);
    ~FieldMap();
    virtual void run();

    /* Scrolling the layers */
    void scroll_layers();
    void drift_layers();
    void place_layers();
    void scroll_layer(u16 layer, s16 dx, s16 dy);
    void move_layer(u8 layer, s16 dx, s16 dy);
    void write_scroll();

    /* The camera on the map */
    u8 aim_camera(s16 x, s16 y);
    void jump_to(u16 x, u16 y);
    void get_layer_scroll(u16 layer, u16 *x, u16 *y);
    void get_layer_size(u16 layer, u16 *width, u16 *height);

    /* Drawing the layers */
    void draw_layers();
    void draw_metatile(u16 layer, s16 col, s16 row, u16 tile);
    void draw_row(u16 layer, s16 col, s16 row);
    void draw_column(u16 layer, s16 col, s16 row);
    void draw_wrapped_row(u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow);
    void draw_wrapped_column(u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow);
    void clear_vram();

    /* Loading the map */
    void load_layouts();
    void load_metatiles(u32 mode);
    void load_layers();
    void load_palettes();
    void load_area(u16 areaIdx);
    void reload_vram();
    void load_grid();
    void load_grid_tiles();

    /* The collision grid */
    u8 tile_number_at(s16 x, s16 y);
    MapTile *tile_at(s16 x, s16 y);
    MapTile *get_grid_tile(u8 index);
    void put_grid_rect(u8 *rect);
    MapTile *map_tile_heights(s32 x, s32 y, s32 *floor, s32 *blockBottom, s32 *blockTop, bool withSlopesArg,
                              bool openTopsArg);

    /* Tile animations */
    void step_tile_anims();
    void upload_tiles(u16 vramTile, u8 tileCount, u16 frameIndex);
    void load_tile_anims();
    void start_tile_anim(u16 animId);

    /* Changes to the map */
    void repeat_changes();
    void make_change(u16 index);
    void make_changes_by_id(u16 id);
    void make_change_group(u16 group);
    void set_metatiles(u16 first, u16 count, u16 *src);
    void put_rect(u16 layer, u16 *rect);

    /* Blend animations */
    void load_blend_anim();
    void step_blend_anim();

    /* Palette animations */
    void start_palette_anims();
    void start_palette_anim(u8 slot);
    void stop_palette_anim(u8 slot, u8 restore);

    /* Waves */
    void start_waves();
    void start_growing_waves();
    void start_full_waves();
    void step_waves();
    void stop_waves();
};

/* FieldMap.layerFlags */
#define MAP_LAYER_WRAPS  0x40
#define MAP_LAYER_DRIFTS 0x80 /* moves by itself, and with the camera 1:1 */

/* FieldMap.blendFlags */
#define BLEND_ANIM_ACTIVE    0x80
#define BLEND_ANIM_MODE_MASK 3
#define BLEND_ANIM_LOOP      0 /* after the last keyframe start again at the first */
#define BLEND_ANIM_PINGPONG  1 /* walk the keyframes forwards, then backwards */

/* FieldMap.waveMode */
#define WAVE_HORIZONTAL   0
#define WAVE_VERTICAL     1
#define WAVE_BOTH         2
#define WAVE_BOTH_GROWING 3

extern const MapChangeSet gMapChanges[];

#endif /* GUARD_STRUCT_FIELD_MAP_H */
