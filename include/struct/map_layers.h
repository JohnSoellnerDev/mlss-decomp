#ifndef GUARD_STRUCT_MAP_LAYERS_H
#define GUARD_STRUCT_MAP_LAYERS_H

#include "global.h"

/* The map object: its layers, their scrolling and the buffers map_obj_start allocates. */
struct MapLayers
{
    u8 filler0[0x18];
    const u8 *desc;  /* gMapObjClass */
    u16 phase;
    u16 selector;
    u8 filler20[0x22 - 0x20];
    u16 startX;      /* camera position given to map_obj_start */
    u16 startY;
    u16 lastMapCols; /* mapCols of the last layer load_map_layout loaded */
    u16 lastMapRows;
    u16 stride[3];  /* metatiles per map row of each layer (mapCols rounded up to 4) */
    u16 rows[3];    /* mapRows, cut to 8 bits */
    u16 pixelW[3];  /* mapCols * 16 */
    u16 pixelH[3];  /* mapRows * 16 */
    u16 mapCols[3]; /* map width in metatiles */
    u16 mapRows[3]; /* map height in metatiles */
    s16 scrollX[3]; /* each layer's camera position in pixels */
    s16 scrollY[3];
    s16 targetX[3];
    s16 targetY[3];
    s16 stepX[3];
    s16 stepY[3];
    u16 baseX[3];    /* layer offset: scrollX = (targetX[2] * scaleX >> 2) + baseX */
    u16 baseY[3];
    s16 scaleX[3];   /* parallax factor, 4 = 1:1 */
    s16 scaleY[3];
    u8 layerFlags[3]; /* bit 7: follows the camera directly, bit 6: the layer wraps around */
    u8 filler8D[0x90 - 0x8D];
    u8 rate[3];
    u8 filler93;
    void *buf94;
    u16 *tilemap;
    void *buf9C;
    void *bufA0;
    void *bufA4;
    void *bufA8;
    u8 fillerAC[0x578 - 0xAC];
    u8 flag578;
    u8 redrawn579;
    u8 filler57A[0x57C - 0x57A];
    void *extra57C;
};

#endif // GUARD_STRUCT_MAP_LAYERS_H
