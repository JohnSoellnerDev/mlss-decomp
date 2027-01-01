/* The instruments of the songs of the battle: those of Mario Bros. up to the last one that the battle needs */

#include "mario_bros/m4a.h"

#include "data/mario_bros_battle/voices/gToneList_refs.inc"

const struct ToneData gToneList[] = {
#include "data/mario_bros_battle/voices/gToneList.inc"
};

/* the waves of the third Game Boy channel */
const u8 gWaveRamPatterns[][16] = {
#include "data/mario_bros_battle/voices/gWaveRamPatterns.inc"
};
