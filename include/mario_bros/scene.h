#ifndef GUARD_MARIO_BROS_SCENE_H
#define GUARD_MARIO_BROS_SCENE_H

#include "global.h"
#include "mario_bros/title.h"

/* The playing field */
struct MbField
{
    /* 00 */ u8 *cells; /* what is where: mb_cell_get */
};

/* The memory of the running part of the program (gMb.scene) */
union MbScene
{
    struct MbTitle title;
    struct MbField field;
};

#endif /* GUARD_MARIO_BROS_SCENE_H */
