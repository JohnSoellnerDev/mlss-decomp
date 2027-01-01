#ifndef GUARD_EFFECT_SPIN_MESH_H
#define GUARD_EFFECT_SPIN_MESH_H

#include "global.h"

struct ChainLink;
struct LightCtx;
struct MeshFace;
struct MeshTri;
struct OamNode;
struct SpinMesh;

void chain_links_step(ChainLink *links, s32 count);
SpinMesh *spin_mesh_build(SpinMesh *list, SpinMesh *parent, MeshTri *tris, s32 count);
OamNode *spin_mesh_emit_oam(SpinMesh *mesh, OamNode *oam, s32 n);
LightCtx *light_ctx_get_or_alloc(void);
void light_ctx_free(void);
void light_ctx_clear_pal_slots(void);
SpinMesh *spin_mesh_remove(SpinMesh *head, SpinMesh *key);

#endif /* GUARD_EFFECT_SPIN_MESH_H */
