/* The songs of the battle (enum MbSong up to the songs of the classic game), each with the player that plays it */

#include "mario_bros/m4a.h"

#include "data/mario_bros_battle/song_table/gSongTable_refs.inc"

const struct Song gSongTable[] = {
#include "data/mario_bros_battle/song_table/gSongTable.inc"
};
