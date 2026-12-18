#ifndef GUARD_SOUND_MIXER_H
#define GUARD_SOUND_MIXER_H

#include "global.h"

/* The sample mixer of the sound driver (sound/mixer.s). */

void sound_voices_mix(void);
void sound_driver_init(void);
void sound_dma_flip(void);
void sound_buffer_kick(void);

#endif /* GUARD_SOUND_MIXER_H */
