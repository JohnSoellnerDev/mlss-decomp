/* The task that uncovers the screen: squares cover it and turn away, one diagonal after the other. */

#include "global.h"
#include "battle/battle_engine.h"
#include "effect/model_defs.h"
#include "effect/models.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

CellGrid::~CellGrid()
{
    if (flag != NULL)
        *flag = 0;
}

/* Turns the squares of the grid one diagonal after the other. The squares of a diagonal share a matrix. */
void CellGrid::run()
{
    s32 frame = this->frame;
    s32 tile = this->tile;
    u32 palette = this->palette;
    s32 cols = this->cols;
    s32 rows = this->rows;
    s32 speed = this->speed;
    s32 stagger = this->stagger;
    s32 cellW = (cols + SCREEN_WIDTH - 1) / cols;
    s32 cellH = (rows + SCREEN_HEIGHT - 1) / rows;
    u32 visible = 0; /* a bit per matrix */
    s32 k;           /* the matrix */

    /* the turn goes on while the speed is not zero */
    if (speed != 0)
        this->frame = frame + 1;

    /* each diagonal of squares has its own matrix */
    for (k = 33 - (cols + rows); k < 32; k++)
    {
        /* the angle of this diagonal, staggered by its number */
        s32 angle = frame * speed + k * stagger - stagger * 32;

        /* a diagonal that has not turned yet is drawn as it is */
        if (angle <= 0)
        {
            OamAffineParams *affine = &gSys.affine[gSys.oamBank][k];

            affine->pa = DIV(0x2000, cellW);
            affine->pb = 0;
            affine->pc = 0;
            affine->pd = DIV(0x2000, cellH);
            visible |= 1 << k;
        }
        else if (angle < 64)
        {
            /* the cosine gives how far the square is turned */
            s32 t = gCosineTable[angle & 0xFF] / 64;
            s32 a = cellW * (t + 0x100) / 2;
            s32 c = (t - 0x100) * cellH / 2;
            s32 b = cellW * (t - 0x100) / 2;

            s32 d = (t + 0x100) * cellH / 2;
            t = (a * d - c * b) / 256; /* the determinant */
            d = DIV((d * 31) << 8, t);
            b = DIV((b * -31) << 8, t);
            c = DIV((c * -31) << 8, t);
            a = DIV((a * 31) << 8, t);

            /* the inverse matrix of the turned square */
            OamAffineParams *affine = &gSys.affine[gSys.oamBank][k];
            affine->pa = d;
            affine->pb = b;
            affine->pc = c;
            affine->pd = a;
            visible |= 1 << k;
        }
    }

    /* nothing is visible: the grid removes itself */
    if (visible == 0)
    {
        delete this;
    }
    else
    {
        /* one sprite per visible square is written to the list */
        u16 *oam = gSys.oamCur;
        u32 attr2 = OAM_PALETTE(palette) | tile;
        s32 y;

        for (s32 row = 0, y = (cellH - 32) / 2; row < rows; row++, y += cellH)
        {
            s32 x;

            y = OAM_Y(y);

            for (s32 col = 0, x = (cellW - 32) / 2; col < cols; col++, x += cellW)
            {
                /* the square's diagonal gives its matrix */
                s32 diagonal = 31 - (row + col);

                if ((1 << diagonal) & visible)
                {
                    x = OAM_X(x);
                    oam[0] = y | OAM_AFFINE_ON;
                    oam[1] = x | OAM_SIZE(2) | OAM_MATRIX(diagonal);
                    oam[2] = attr2;
                    oam += 4;
                }
            }
        }

        gSys.oamCur = oam;
    }
}
