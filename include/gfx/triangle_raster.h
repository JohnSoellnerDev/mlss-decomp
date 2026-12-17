#ifndef GUARD_GFX_TRIANGLE_RASTER_H
#define GUARD_GFX_TRIANGLE_RASTER_H

#include "global.h"

struct DmaObj;
struct GradObj;
struct HookObj14;

/* Polygon edge, span, triangle and quad rasterizer for an object bitmap, with its colour ramp and the DMA object destructor. */

void draw_edge(void *obj, s16 x0, s16 y0, s16 x1, s16 y1);
void fill_span_rows(void *obj, u8 color);
void anim_dma_upload(struct DmaObj *obj);
void fill_block_word(void **dstSlot, u32 value);
void obj_call_hook_14(struct HookObj14 *obj);
void build_gradient_table(struct GradObj *obj);
void obj_dma_cancel_and_free(struct DmaObj *obj, u32 flags);

#endif /* GUARD_GFX_TRIANGLE_RASTER_H */
