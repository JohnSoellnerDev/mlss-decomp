#ifndef GUARD_GFX_TRIANGLE_RASTER_H
#define GUARD_GFX_TRIANGLE_RASTER_H

#include "global.h"

struct CullFlag
{
    u8 enabled;
} __attribute__((packed));

struct DmaObj;
struct GradObj;
struct HookObj14;

/* Polygon edge, span, triangle and quad rasterizer for an object bitmap, with its colour ramp and the DMA
 * object destructor. */

void canvas_draw_edge(void *obj, s16 x0, s16 y0, s16 x1, s16 y1);
void canvas_fill_spans(void *obj, u8 color);
void canvas_upload_tiles(struct DmaObj *obj);
void canvas_fill(void **dstSlot, u32 value);
void canvas_make_tiles(struct HookObj14 *obj);
void canvas_draw_quad(void *obj, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3, u8 color,
                    struct CullFlag cull);
void canvas_draw_triangle(void *raster, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color,
                           struct CullFlag cull);
void canvas_upload_map(struct GradObj *obj);
void canvas_destroy(struct DmaObj *obj, u32 flags);

#endif /* GUARD_GFX_TRIANGLE_RASTER_H */
