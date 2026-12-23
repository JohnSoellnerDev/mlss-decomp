#ifndef GUARD_EFFECT_SPIN_MESH_H
#define GUARD_EFFECT_SPIN_MESH_H

#include "global.h"

struct ChainLink;
struct LightCtx;
struct MeshFace;
struct MeshTri;
struct OamNode;
struct SpinMesh;

void chain_links_step(struct ChainLink *links, s32 count);
struct SpinMesh *spin_mesh_build(struct SpinMesh *list, struct SpinMesh *parent, struct MeshTri *tris,
                                 s32 count);
struct OamNode *spin_mesh_emit_oam(struct SpinMesh *mesh, struct OamNode *oam, s32 n);
struct LightCtx *light_ctx_get_or_alloc(void);
s32 mesh_face_shade(struct MeshFace *face);
s32 light_obj_palette_for_shade(const u16 *pal, s32 shade);
void light_ctx_free(void);
void light_ctx_clear_pal_slots(void);
struct SpinMesh *spin_mesh_remove(struct SpinMesh *head, struct SpinMesh *key);
void spin_mesh_mark_children(struct SpinMesh *head, struct SpinMesh *key);

#endif /* GUARD_EFFECT_SPIN_MESH_H */
