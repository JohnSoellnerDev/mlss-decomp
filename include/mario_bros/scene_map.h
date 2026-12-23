#ifndef GUARD_MARIO_BROS_SCENE_MAP_H
#define GUARD_MARIO_BROS_SCENE_MAP_H

#include "global.h"

struct MbSceneRecord;

extern const u16 gMeterPlaces[4]; /* of the coins of every player, as index into the tilemap of BG0 */

void mb_battle_draw_meters(void);
void mb_place_block_cells(const u8 *coins);
void mb_setup_scene_gfx(const struct MbSceneRecord *scene);

#endif /* GUARD_MARIO_BROS_SCENE_MAP_H */
