#ifndef GUARD_EFFECT_MODELS_H
#define GUARD_EFFECT_MODELS_H

#include "global.h"

struct CellGrid;
struct ModelFace;
struct SpinModel;
struct ViewModel;

struct ViewModel *view_model_build(struct ViewModel *model, struct ModelFace *tris, s32 count, u32 tile,
                                   u32 palette, u32 affine);
void view_model_draw(struct ViewModel *model, u32 *colourCount);
void view_model_free(struct ViewModel *model, u32 flags);
struct SpinModel *spin_model_build(struct SpinModel *model, struct ModelFace *tris, s32 count, u32 palette,
                                   u32 affine);
void spin_model_draw(struct SpinModel *model, u32 *matrixCount);
void spin_model_free(struct SpinModel *model, u32 flags);
void cell_grid_step(struct CellGrid *obj);
void cell_grid_destroy(struct CellGrid *obj, u32 flags);
struct CellGrid *cell_grid_init(struct CellGrid *obj, u32 prio, const u8 *tag, u32 tile, u32 palette);

#endif /* GUARD_EFFECT_MODELS_H */
