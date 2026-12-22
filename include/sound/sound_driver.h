#ifndef GUARD_SOUND_SOUND_DRIVER_H
#define GUARD_SOUND_SOUND_DRIVER_H

#include "global.h"

struct SndTrack;
struct SoundInfo;
struct ToneEntry;
struct TrackClass;

/* The sound driver: tracks, voices, the CGB (PSG) channels, players and the command queue the game
   posts song requests to. */

void lfo_vol_clear_phase(struct SndTrack *track);
void lfo_vol_step(struct SndTrack *track, struct TrackClass *cls);
s32 lfo_vol_value(struct SndTrack *track);
void lfo_pitch_reset(struct SndTrack *track);
void lfo_pitch_step(struct SndTrack *track, struct TrackClass *cls);
s32 lfo_pitch_value(struct SndTrack *track);
void voice_set_pitch(struct SndTrack *track);
void track_note_on(struct SndTrack *track);
void voice_set_volume(struct SndTrack *track);
void voice_set_flag_40(struct SndTrack *track);
void voice_update(struct SndTrack *track);
struct ToneEntry *find_tone(u32 program, s32 key);
void sound_hw_init(void);
u32 pitch_to_psg_freq(u16 pitch);
u32 key_to_cgb_value(s32 key);
void psg_wave_load(u32 waveIndex);
void cgb_set_freq(struct SndTrack *track);
void cgb_set_key_value(struct SndTrack *track);
void cgb_begin_release(struct SndTrack *track);
void cgb_load_tone(struct SndTrack *track);
void cgb_select_wave(struct SndTrack *track);
void cgb_update_pan(struct SndTrack *track);
void cgb_update_volume(struct SndTrack *track);
void cgb_update_track(struct SndTrack *track);
u32 cgb_env_level(u32 idx);
void cgb_sequencer(u32 idx);
void cgb_wave_step(void);
void cgb_update_all(void);
void noop_callback_0819C078(void);
void m4a_sound_init(struct SoundInfo *info);
void track_init(struct SndTrack *track, u8 *data);
void track_key_off(u32 idx, struct SndTrack *track);
void player_key_off(u32 player);
void sound_info_set_4a4(u32 player, u32 length);
void player_start(u32 player, u32 songId);
void player_enable(u32 player);
void player_set_volume(u32 player, u32 vol);
void song_play(u32 id);
void song_stop(u32 id);
void stop_all_tracks(void);
void process_cmd_queue(void);
u32 cmd_queue_push(u16 cmd);
void track_step(struct SndTrack *track, struct TrackClass *cls, s32 tickLength);
void players_update(void);
void sound_tick(void);
u32 queue_player_start(u32 player, u32 songId);
u32 queue_player_key_off(u32 player);
u32 queue_player_enable(u32 player);
u32 queue_player_volume(s32 player, s32 volume);
u32 queue_song_play(u32 id);
u32 queue_song_stop(u32 song);
u32 queue_stop_all(void);
u32 queue_player_word(s32 player, s32 level);
u32 active_player_mask(void);
u32 sound_player0_tracks_on_song(u32 song);

#endif /* GUARD_SOUND_SOUND_DRIVER_H */
