#ifndef GUARD_EFFECT_MODELS_H
#define GUARD_EFFECT_MODELS_H

#include "global.h"
#include "struct/task.h"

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

/* Uncovers the screen in cells that turn over, one diagonal after the other. */
struct CellGrid : public Task
{
    u32 *flag; /* cleared when it is over */
    u16 frame;
    u16 tile;

    u16 palette : 4;
    u16 cols    : 4;
    u16 rows    : 4;
    u16 unk25_4 : 4; /* only cleared */

    s16 speed;   /* of the turn */
    s16 stagger; /* by how much a diagonal lags behind the one before */

    CellGrid(u32 prio, const char *tag, u32 tile, u32 palette) : Task(prio, tag)
    {
        frame = 0;
        flag = NULL;
        this->tile = tile;
        this->palette = palette;
        cols = 12;
        rows = 5;
        unk25_4 = 0;
        speed = 3;
        stagger = 6;
    }

    ~CellGrid();
    virtual void run();
};

#endif /* GUARD_EFFECT_MODELS_H */
