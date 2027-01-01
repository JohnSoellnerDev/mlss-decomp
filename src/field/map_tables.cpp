/* What the maps and the backgrounds of the battles are made of: for each of them the numbers of its graphics, its exits,
 * animations and changes */

#include "global.h"
#include "battle/battle_bg.h"
#include "field/map_data.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/map_tile.h"
#include "struct/room.h"

AreaEntry gAreaEntryTable[] = {
#include "data/field/map_tables/gAreaEntryTable.inc"
};

u8 gMapTilesetParts[] = {
#include "data/field/map_tables/gMapTilesetParts.inc"
};

MetatilePair gMapMetatilePairs[] = {
#include "data/field/map_tables/gMapMetatilePairs.inc"
};

u8 gMapPaletteNumbers[] = {
#include "data/field/map_tables/gMapPaletteNumbers.inc"
};

#include "data/field/map_tables/gMapGridTiles_refs.inc"

MapTile *gMapGridTiles[] = {
#include "data/field/map_tables/gMapGridTiles.inc"
};

MapLayoutSet gMapLayoutSets[] = {
#include "data/field/map_tables/gMapLayoutSets.inc"
};

#include "data/field/map_tables/gRoomExits_refs.inc"

RoomExit *gRoomExits[] = {
#include "data/field/map_tables/gRoomExits.inc"
};

BattleBg gBattleBgs[] = {
#include "data/field/map_tables/gBattleBgs.inc"
};

TilesetParts gBattleBgTilesetParts[] = {
#include "data/field/map_tables/gBattleBgTilesetParts.inc"
};

u16 gBattleBgMetatilePairs[][2] = {
#include "data/field/map_tables/gBattleBgMetatilePairs.inc"
};

u16 gBattleBgLayoutSets[][2] = {
#include "data/field/map_tables/gBattleBgLayoutSets.inc"
};

u8 gBattleBgPaletteNumbers[] = {
#include "data/field/map_tables/gBattleBgPaletteNumbers.inc"
};

#include "data/field/map_tables/gBattleBgRectAnims_refs.inc"

MapTileAnimDef *gBattleBgRectAnims[] = {
#include "data/field/map_tables/gBattleBgRectAnims.inc"
};

#include "data/field/map_tables/gMapTileAnims_refs.inc"

MapAnimEntry *gMapTileAnims[] = {
#include "data/field/map_tables/gMapTileAnims.inc"
};

#include "data/field/map_tables/gMapChanges_refs.inc"

MapChangeSet gMapChanges[] = {
#include "data/field/map_tables/gMapChanges.inc"
};

#include "data/field/map_tables/gMapBlendAnims_refs.inc"

MapBlendEntry gMapBlendAnims[] = {
#include "data/field/map_tables/gMapBlendAnims.inc"
};

#include "data/field/map_tables/gMapPaletteAnims_refs.inc"

MapPaletteAnim *gMapPaletteAnims[] = {
#include "data/field/map_tables/gMapPaletteAnims.inc"
};

u16 gMapGradientLineTable[] = {
#include "data/field/map_tables/gMapGradientLineTable.inc"
};

MapWave gMapWaves[] = {
#include "data/field/map_tables/gMapWaves.inc"
};
