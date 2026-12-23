#ifndef GUARD_MARIO_BROS_SOUND_H
#define GUARD_MARIO_BROS_SOUND_H

#include "global.h"

struct MbMusicPlayer;

extern struct MbMusicPlayer gMbSound;

void mb_m4a_players_create(void);
void mb_m4a_sound_vsync(void);
void mb_pcm_dma_pause(void);
void mb_sound_tick(void);
void mb_m4a_song_num_start(u16 song);
void mb_mplay_volume_control(struct MbMusicPlayer *player, u16 tracks, u16 volume);

#endif /* GUARD_MARIO_BROS_SOUND_H */
