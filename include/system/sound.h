#ifndef GUARD_SYSTEM_SOUND_H
#define GUARD_SYSTEM_SOUND_H

#include "global.h"

void sound_init(void);
void sound_step_fades(void);

#define FULL_VOLUME 0xFF

void music_play(u32 slot, u32 song, s32 volume);
void music_set_volume(u32 slot, u8 level, u8 frames);
void music_set_tick_length(u32 slot, u8 level, u8 period);
void sound_set_volume(u8 level, u8 period);

u8 sound_is_playing(u32 song);
void sound_stop_all(void);
void sound_stop_song(u32 song);
/* Plays a sound effect (enum SoundEffect). volume -1: the sound effects keep their volume (the full one, if
 * it was 0). */
void play_sound(u32 id, s32 volume);

bool music_is_playing(u32 slot);
u32 music_current_song(u32 slot);
void music_stop(u32 slot);
void music_resume(u32 slot, u32 volume, u8 frames);

void sound_update(void);
void sound_flip_buffer(void);
void sound_dma_reset(void);
void sound_turn_off(void);

#endif /* GUARD_SYSTEM_SOUND_H */
