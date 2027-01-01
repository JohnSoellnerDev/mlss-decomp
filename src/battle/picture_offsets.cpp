/* The pictures of a battle: which graphics of gPictureArchiveData each of them is made of */

#include "global.h"
#include "gfx/archive.h"

u16 gPictureOffsets[] = {
#include "data/battle/picture_offsets/gPictureOffsets.inc"
};

u16 gBattlePictureIds[] = {
#include "data/battle/picture_offsets/gBattlePictureIds.inc"
};
