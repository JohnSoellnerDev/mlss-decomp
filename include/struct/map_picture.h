#ifndef GUARD_STRUCT_MAP_PICTURE_H
#define GUARD_STRUCT_MAP_PICTURE_H

#include "global.h"
#include "struct/task.h"

/* A still picture of a map's top left corner for a menu: its tiles, tilemap and palette. */
class MapPicture : public Task
{
public:
    s16 phase;    /* enum MapPhase (MapPicture::run) */
    u16 selector; /* the map's row in gMapLayoutSets */
    u8 filler20[0x22 - 0x20];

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

    s16 scrollX[3];
    s16 scrollY[3];
    s16 screenX[3];
    s16 screenY[3];
    u8 filler66[0x68 - 0x66];

    u16 *bgBuf;   /* tilemap of the picture, 0x400 entries a layer */
    u16 *tilemap; /* 0x800 metatile numbers a layer (MapPicture::draw) */
    u8 *tileBuf;  /* tile graphics */
    u16 (*metatiles)[4];
    void *paletteBuf;
    u16 palette; /* palette number of the first of the map's palettes */
    u8 filler7E[0x80 - 0x7E];

    MapPicture(u8 prio, const char *tag, u16 areaIndex, u16 palette);
    ~MapPicture();
    virtual void run();
    void draw_layers();
    void draw_metatile(u16 layer, s16 col, s16 row, u16 tile);
    void load_layouts();
    void draw();
    void load_palettes();
    void load_metatiles(u32 unused);
};

#endif /* GUARD_STRUCT_MAP_PICTURE_H */
