#ifndef GUARD_STRUCT_MENU_MAP_H
#define GUARD_STRUCT_MENU_MAP_H

#include "global.h"
#include "struct/field_map.h"
#include "struct/task.h"

/* The map behind a menu screen: loaded like class FieldMap, but it doesn't scroll, and it has 16 tile
 * animation slots for each of two maps. */
class MenuMap : public Task
{
public:
    /* The phase and the map it shows */
    s16 phase;                /* enum MapPhase (MenuMap::run) */
    u16 selector;             /* the map's row in gMapLayoutSets */
    u8 filler20[0x22 - 0x20]; /* unknown */

    /* Where it starts, and the size of its layers */
    u16 startX;
    u16 startY;
    u16 gridCols; /* size of the last layer loaded */
    u16 gridRows;
    u16 stride[3]; /* metatiles per row of each layer (mapCols rounded up to 4) */
    u16 rows[3];   /* mapRows, cut to 8 bits */
    u16 pixelW[3];
    u16 pixelH[3];
    u16 mapCols[3]; /* size in metatiles */
    u16 mapRows[3];
    u8 filler4E[0x94 - 0x4E]; /* unknown */

    /* The tilemaps and metatiles */
    u16 *bgBuf;               /* tilemap of BG1-BG3 */
    u16 *tilemap;             /* 0x800 metatile numbers a layer */
    u8 filler9C[0xA4 - 0x9C]; /* unknown */
    void *tileBuf;
    u16 (*metatiles)[4];

    /* The tile animations and the menu */
    MapAnimSlot anim[32];
    u8 fillerA2C[0xA39 - 0xA2C]; /* unknown */
    u8 bgDirty[3];               /* set: the tilemap is copied to VRAM; only the first one is used */
    void *menu;
    u8 fillerA40[0xA5A - 0xA40]; /* unknown */
    u8 emptyLayer;               /* the last layer without a layout */

    MenuMap(u8 prio, const char *tag, u16 selector, u16 x, u16 y, void *menu);
    ~MenuMap();
    virtual void run();

    /* Loading the map */
    void load_area(u16 areaIdx);
    void load_layouts();
    void load_palettes();
    void load_metatiles(u32 unused);
    void upload_tiles(u16 tileSlot, u8 tileCount, u16 tileset);

    /* The tile animations */
    void load_tile_anims();
    void start_tile_anim(u16 entryId);
    void step_tile_anims();
    void clear_tile_anims();

    /* Drawing the map and showing another one */
    void draw();
    void draw_layers();
    void draw_metatile(u16 layer, s16 col, s16 row, u16 tile);
    void change(u16 selector);
};

#endif /* GUARD_STRUCT_MENU_MAP_H */
