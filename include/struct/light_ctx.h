#ifndef GUARD_STRUCT_LIGHT_CTX_H
#define GUARD_STRUCT_LIGHT_CTX_H

#include "global.h"

/* The shading state of the 3D point models (gLightShadeCtx, 0x60 bytes): the light and the OBJ
 * palettes start..end-1 that light_obj_palette_for_shade hands out, with the source palette (0 when free) and
 * the shade each was loaded with. */
struct LightCtx
{
    u8 start;
    u8 end;
    s8 min; /* shade for a face turned away from the light */
    s8 max; /* shade for a face turned toward it */
    s32 x;  /* light position */
    s32 y;
    s32 z;
    const u16 *src[16];
    s8 shade[16];
};

extern struct LightCtx *gLightShadeCtx;

#endif // GUARD_STRUCT_LIGHT_CTX_H
