/* The songs of Mario Bros. (enum MbSong), each with the player that plays it */

#include "mario_bros/m4a.h"

#include "data/mario_bros/song_table/gSongTable_refs.inc"

const struct Song gSongTable[] = {
#include "data/mario_bros/song_table/gSongTable.inc"
};
