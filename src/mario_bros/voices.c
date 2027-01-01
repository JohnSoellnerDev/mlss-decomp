/* The instruments of the songs of Mario Bros. */

#include "mario_bros/m4a.h"

#include "data/mario_bros/voices/gToneList_refs.inc"

const struct ToneData gToneList[] = {
#include "data/mario_bros/voices/gToneList.inc"
};

/* the waves of the third Game Boy channel */
const u8 gWaveRamPatterns[][16] = {
#include "data/mario_bros/voices/gWaveRamPatterns.inc"
};
