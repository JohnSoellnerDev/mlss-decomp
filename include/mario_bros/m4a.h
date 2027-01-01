#ifndef GUARD_MARIO_BROS_M4A_H
#define GUARD_MARIO_BROS_M4A_H

#include "global.h"

/* Nintendo's sound driver of the SDK ("MusicPlayer2000"): m4a_1.s and m4a.c.

   A song is a list of tracks with MIDI-like commands. A MusicPlayer plays one song at a time, with one
   MusicTrack for each track of the song; many players run side by side, most of them for sound effects.
   A note takes a channel: one of the SoundChannels, which the driver mixes from samples, or one of the
   four CgbChannels, the Game Boy's sound hardware.

   While the driver works on a SoundInfo or a MusicPlayer its `ident` is not SOUND_IDENT, so that an
   interrupt that calls the driver in between leaves it alone. */

struct MusicPlayer;
struct MusicTrack;

#define SOUND_IDENT     0x68736D53 // "Smsh"
#define SOUND_IDENT_OFF 10         // added while the output is off (m4a_sound_vsync_off)

/* a sample */
struct WaveData
{
    /* 00 */ u16 type;
    /* 02 */ u8 unk2;
    /* 03 */ u8 status; // WAVE_LOOP
    /* 04 */ u32 freq;  // rate at key 60, 22.10 fixed point
    /* 08 */ u32 loopStart;
    /* 0C */ u32 size;
    /* 10 */ s8 data[1];
};

/* an instrument: how a note sounds */
struct ToneData
{
    /* 00 */ u8 type; // TONE_*, the number of the Game Boy channel in the low bits
    /* 01 */ u8 key;
    /* 02 */ u8 length;
    /* 03 */ u8 panSweep;
    /* 04 */ struct WaveData *wave; // the Game Boy channels: duty cycle, wave pattern or kind of noise
    /* 08 */ u8 attack;
    /* 09 */ u8 decay;
    /* 0A */ u8 sustain;
    /* 0B */ u8 release;
};

#define TONE_FIXED \
    0x08 // a sample at the rate of the mixer; a Game Boy channel without the rounding of the pitch

/* status of a channel */
#define CHANNEL_START            0x80
#define CHANNEL_STOP             0x40 // the note was released
#define CHANNEL_ECHO             0x04 // it echoes after its release
#define CHANNEL_ENVELOPE         0x03
#define CHANNEL_ENVELOPE_ATTACK  3
#define CHANNEL_ENVELOPE_DECAY   2
#define CHANNEL_ENVELOPE_SUSTAIN 1
#define CHANNEL_ENVELOPE_RELEASE 0
#define CHANNEL_ON               (CHANNEL_START | CHANNEL_STOP | CHANNEL_ECHO | CHANNEL_ENVELOPE)

/* a voice of the mixer */
struct SoundChannel
{
    /* 00 */ u8 status;
    /* 01 */ u8 type;
    /* 02 */ u8 rightVolume;
    /* 03 */ u8 leftVolume;
    /* 04 */ u8 attack;
    /* 05 */ u8 decay;
    /* 06 */ u8 sustain;
    /* 07 */ u8 release;
    /* 08 */ u8 key;

    /* 09 */ u8 envelopeVolume;
    /* 0A */ u8 envelopeRight;
    /* 0B */ u8 envelopeLeft;
    /* 0C */ u8 echoVolume;
    /* 0D */ u8 echoLength;
    /* 0E */ u8 padE[2];

    /* 10 */ u8 gateTime;
    /* 11 */ u8 midiKey;
    /* 12 */ u8 velocity;
    /* 13 */ u8 priority;
    /* 14 */ u8 rhythmPan;
    /* 15 */ u8 pad15[3];
    /* 18 */ u32 samplesLeft;
    /* 1C */ u32 fraction;
    /* 20 */ u32 frequency;

    /* 24 */ struct WaveData *wave;
    /* 28 */ s8 *position;
    /* 2C */ struct MusicTrack *track;
    /* 30 */ struct SoundChannel *prev;
    /* 34 */ struct SoundChannel *next;
    /* 38 */ u8 pad38[8];
};

/* CgbChannel.changed: what cgb_sound still has to write into the registers */
#define CGB_VOLUME_CHANGED 1
#define CGB_PITCH_CHANGED  2

/* a channel of the Game Boy's sound hardware: 1 and 2 square waves, 3 the wave pattern, 4 noise */
struct CgbChannel
{
    /* 00 */ u8 status;
    /* 01 */ u8 type;
    /* 02 */ u8 rightVolume;
    /* 03 */ u8 leftVolume;
    /* 04 */ u8 attack;
    /* 05 */ u8 decay;
    /* 06 */ u8 sustain;
    /* 07 */ u8 release;
    /* 08 */ u8 key;
    /* 09 */ u8 envelopeVolume;
    /* 0A */ u8 envelopeGoal;

    /* 0B */ u8 envelopeCounter;
    /* 0C */ u8 echoVolume;
    /* 0D */ u8 echoLength;
    /* 0E */ u8 padE[2];
    /* 10 */ u8 gateTime;
    /* 11 */ u8 midiKey;
    /* 12 */ u8 velocity;
    /* 13 */ u8 priority;
    /* 14 */ u8 rhythmPan;
    /* 15 */ u8 pad15[4];
    /* 19 */ u8 sustainGoal;
    /* 1A */ u8 control; // for the last register, NRx4: start, whether the length counts, frequency
    /* 1B */ u8 pan;     // for NR51: the sides on which it sounds
    /* 1C */ u8 panMask; // its two bits in NR51
    /* 1D */ u8 changed; // CGB_*_CHANGED
    /* 1E */ u8 length;

    /* 1F */ u8 sweep;
    /* 20 */ union
    {
        u32 value;
        u8 bytes[4];
    } frequency;           // for the registers NRx3 and NRx4
    /* 24 */ u32 *wave;    // channel 3: the pattern; 1 and 2: the duty cycle; 4: the kind of noise
    /* 28 */ u32 *curWave; // the pattern that is in the wave RAM
    /* 2C */ struct MusicTrack *track;

    /* 30 */ struct CgbChannel *prev;
    /* 34 */ struct CgbChannel *next;
    /* 38 */ u8 pad38[8];
};

#define PCM_BUFFER_SIZE 0x630
#define MIXER_CHANNELS  12

/* the driver itself; SOUND_INFO points to it */
struct SoundInfo
{
    /* 000 */ u32 ident;
    /* 004 */ vu8 dmaCounter; // frames until the DMA starts the buffer over
    /* 005 */ u8 reverb;
    /* 006 */ u8 channelCount;
    /* 007 */ u8 masterVolume;
    /* 008 */ u8 freq;
    /* 009 */ u8 mode;
    /* 00A */ u8 envelopeFrame; // counts 15 frames: in one of them the Game Boy envelopes take two steps
    /* 00B */ u8 dmaPeriod;     // frames that fit into the buffer
    /* 00C */ u8 maxLines;

    /* 00D */ u8 padD[3];
    /* 010 */ s32 samplesPerFrame;
    /* 014 */ s32 pcmFreq;
    /* 018 */ s32 divFreq; // 0x800000 / pcmFreq
    /* 01C */ struct CgbChannel *cgbChannels;

    /* 020 */ void (*mplayMain)(struct MusicPlayer *player);
    /* 024 */ struct MusicPlayer *firstPlayer;
    /* 028 */ void (*cgbSound)(void);
    /* 02C */ void (*cgbOscOff)(u8 channel);
    /* 030 */ u32 (*midiKeyToCgbFreq)(u8 channel, u8 key, u8 fineAdjust);
    /* 034 */ void **jumpTable;
    /* 038 */ void (*plyNote)(u32 command, struct MusicPlayer *player, struct MusicTrack *track);
    /* 03C */ void (*extVolPit)(void);
    /* 040 */ u8 pad40[0x10];

    /* 050 */ struct SoundChannel channels[MIXER_CHANNELS];
    /* 350 */ s8 pcmBuffer[2][PCM_BUFFER_SIZE]; // right and left
};

#define SOUND_INFO (*(struct SoundInfo **)(IWRAM_END - 0x10))

/* parts of the argument of m4a_sound_mode; a part that is 0 changes nothing */
#define SOUND_MODE_REVERB         0x0000007F
#define SOUND_MODE_REVERB_SET     0x00000080
#define SOUND_MODE_CHANNELS       0x00000F00
#define SOUND_MODE_CHANNELS_SHIFT 8
#define SOUND_MODE_VOLUME         0x0000F000
#define SOUND_MODE_VOLUME_SHIFT   12
#define SOUND_MODE_FREQ           0x000F0000 // number of a rate in gPcmSamplesPerVBlankTable, from 1
#define SOUND_MODE_FREQ_SHIFT     16
#define SOUND_MODE_FREQ_10512     0x00030000
#define SOUND_MODE_FREQ_13379     0x00040000
#define SOUND_MODE_BIAS           0x00B00000 // resolution of the output
#define SOUND_MODE_BIAS_9_BITS    0x00900000

/* the start of a song in ROM */
struct SongHeader
{
    /* 0 */ u8 trackCount;
    /* 1 */ u8 blockCount;
    /* 2 */ u8 priority;
    /* 3 */ u8 reverb;
    /* 4 */ struct ToneData *tones;
    /* 8 */ u8 *tracks[1];
};

struct Song
{
    /* 0 */ struct SongHeader *header;
    /* 4 */ u16 player; // number of its player in gMPlayTable
    /* 6 */ u16 unk6;
};

/* MusicTrack.flags */
#define TRACK_ON             0x80
#define TRACK_START          0x40
#define TRACK_PITCH_SET      0x04
#define TRACK_PITCH_CHANGED  0x0C
#define TRACK_VOLUME_SET     0x01
#define TRACK_VOLUME_CHANGED 0x03

struct MusicTrack
{
    /* 00 */ u8 flags;
    /* 01 */ u8 wait;
    /* 02 */ u8 patternLevel;
    /* 03 */ u8 repeats;
    /* 04 */ u8 gateTime;
    /* 05 */ u8 key;
    /* 06 */ u8 velocity;
    /* 07 */ u8 runningStatus;

    /* 08 */ u8 midiKey; // key and pitch that all shifts and bends give
    /* 09 */ u8 pitch;
    /* 0A */ s8 keyShift;
    /* 0B */ s8 keyShiftX; // the ...X fields: set from outside, by the game
    /* 0C */ s8 tune;
    /* 0D */ u8 pitchX;
    /* 0E */ s8 bend;
    /* 0F */ u8 bendRange;

    /* 10 */ u8 volumeRight;
    /* 11 */ u8 volumeLeft;
    /* 12 */ u8 volume;
    /* 13 */ u8 volumeX;
    /* 14 */ s8 pan;
    /* 15 */ s8 panX;
    /* 16 */ s8 modValue;
    /* 17 */ u8 modDepth;
    /* 18 */ u8 modType; // MOD_*
    /* 19 */ u8 lfoSpeed;
    /* 1A */ u8 lfoPhase;
    /* 1B */ u8 lfoDelay;
    /* 1C */ u8 lfoDelayCounter;

    /* 1D */ u8 priority;
    /* 1E */ u8 echoVolume;
    /* 1F */ u8 echoLength;
    /* 20 */ struct SoundChannel *channel;
    /* 24 */ struct ToneData tone;
    /* 30 */ u8 pad30[0x10];
    /* 40 */ u8 *command;
    /* 44 */ u8 *patternStack[3];
};

enum MusicTrackMod
{
    MOD_VIBRATO,
    MOD_VOLUME,
    MOD_PAN
};

/* MusicPlayer.status: a bit for each track that plays, and: */
#define PLAYER_TRACKS 0x0000FFFF
#define PLAYER_PAUSED 0x80000000

#define PLAYER_MAX_TRACKS 16

/* MusicPlayer.fadeVolume: the volume times four and in the low bits */
#define FADE_TEMPORARY    1 // pause the song at the end instead of stopping it
#define FADE_IN           2
#define FADE_VOLUME_SHIFT 2
#define FADE_VOLUME_MAX   (64 << FADE_VOLUME_SHIFT)

struct MusicPlayer
{
    /* 00 */ struct SongHeader *song;
    /* 04 */ u32 status;
    /* 08 */ u8 trackCount;
    /* 09 */ u8 priority;
    /* 0A */ u8 command;
    /* 0B */ u8 checksPriority; // a song does not replace one with a higher priority
    /* 0C */ u32 clock;
    /* 10 */ u8 pad10[8];

    /* 18 */ u8 *memAccArea; // bytes for the command ply_memacc
    /* 1C */ u16 tempoSong;
    /* 1E */ u16 tempoScale; // 0x100: as the song has it
    /* 20 */ u16 tempo;
    /* 22 */ u16 tempoCounter;
    /* 24 */ u16 fadeInterval; // frames for each step, 0: no fade
    /* 26 */ u16 fadeCounter;
    /* 28 */ u16 fadeVolume; // FADE_*
    /* 2A */ u8 pad2A[2];

    /* 2C */ struct MusicTrack *tracks;
    /* 30 */ struct ToneData *tones;
    /* 34 */ u32 ident;
    /* 38 */ void (*nextMain)(struct MusicPlayer *player); // the player after this one in the driver's list
    /* 3C */ struct MusicPlayer *nextPlayer;
};

/* gMPlayTable: the players with their tracks */
struct MusicPlayerEntry
{
    /* 0 */ struct MusicPlayer *player;
    /* 4 */ struct MusicTrack *tracks;
    /* 8 */ u8 trackCount;
    /* A */ u16 checksPriority;
};

/* numbers that the linker gives: their value is the address of the symbol */
extern char gNumMusicPlayers[];
extern char gMaxLines[];

#define NUM_MUSIC_PLAYERS ((u16)(u32)gNumMusicPlayers)
#define MAX_LINES         ((u32)gMaxLines)

/* gMPlayJumpTable: the commands of the songs from 0xB1 on and functions that the assembly part calls */
enum MPlayFunction
{
    MPLAY_PLY_FINE,
    MPLAY_PLY_GOTO,
    MPLAY_PLY_MEMACC = 8,
    MPLAY_PLY_LFOS = 17,
    MPLAY_PLY_MOD = 19,
    MPLAY_PLY_XCMD = 28,
    MPLAY_PLY_ENDTIE,
    MPLAY_SAMPLE_FREQ_SET,
    MPLAY_TRACK_STOP,
    MPLAY_FADE_OUT_BODY,
    MPLAY_TRACK_VOLUME_PITCH_SET,
    MPLAY_UNLINK_CHANNEL,
    MPLAY_CLEAR_64_BYTES,
    MPLAY_FUNCTIONS
};

/* operations of the song command ply_memacc on one of the player's bytes; ..._BYTE: with another of them */
enum MemAccess
{
    MEMACC_SET,
    MEMACC_ADD,
    MEMACC_SUB,
    MEMACC_SET_BYTE,
    MEMACC_ADD_BYTE,
    MEMACC_SUB_BYTE,

    /* jump if the byte is */
    MEMACC_EQUAL,
    MEMACC_NOT_EQUAL,
    MEMACC_GREATER,
    MEMACC_GREATER_EQUAL,
    MEMACC_LESS_EQUAL,
    MEMACC_LESS,
    MEMACC_EQUAL_BYTE,
    MEMACC_NOT_EQUAL_BYTE,
    MEMACC_GREATER_BYTE,
    MEMACC_GREATER_EQUAL_BYTE,
    MEMACC_LESS_EQUAL_BYTE,
    MEMACC_LESS_BYTE
};

typedef void (*PlyFunc)(struct MusicPlayer *player, struct MusicTrack *track);

#define MEMACC_AREA_SIZE    16
#define SOUND_MAIN_RAM_SIZE 0x400

extern struct SoundInfo gSoundInfo;
extern struct CgbChannel gCgbChannels[4];
extern struct MusicPlayer gMPlayMusic;
extern u8 gMPlayMemAccArea[MEMACC_AREA_SIZE];
extern u8 gSoundMainRam[SOUND_MAIN_RAM_SIZE];
extern void *gMPlayJumpTable[MPLAY_FUNCTIONS];

extern const struct MusicPlayerEntry gMPlayTable[];
extern const struct Song gSongTable[];
extern const struct ToneData gToneList[];
extern const u8 gWaveRamPatterns[][16];
/* m4a_tables.c */
extern void *const gMPlayJumpTableTemplate[MPLAY_FUNCTIONS];
extern const u8 gScaleTable[];
extern const u32 gFreqTable[];
extern const u16 gPcmSamplesPerVBlankTable[];
extern const u8 gCgbScaleTable[];
extern const s16 gCgbFreqTable[];
extern const u8 gNoiseTable[];
extern const u8 gCgb3Vol[];
extern const u8 gClockTable[];
extern const PlyFunc gXcmdTable[];

/* m4a_1.s */
u32 umul_high(u32 a, u32 b);
void clear_64_bytes(void *p);

void sound_main(void);
void sound_main_ram(void);
void copy_jump_table(void **table);
void m4a_sound_vsync(void);
void mplay_main(struct MusicPlayer *player);
void track_stop(struct MusicPlayer *player, struct MusicTrack *track);
void unlink_channel(void *channel);

/* the commands of the songs */
void ply_note(u32 command, struct MusicPlayer *player, struct MusicTrack *track);
void ply_endtie(struct MusicPlayer *player, struct MusicTrack *track);
void ply_fine(struct MusicPlayer *player, struct MusicTrack *track);
void ply_goto(struct MusicPlayer *player, struct MusicTrack *track);
void ply_patt(struct MusicPlayer *player, struct MusicTrack *track);
void ply_pend(struct MusicPlayer *player, struct MusicTrack *track);
void ply_rept(struct MusicPlayer *player, struct MusicTrack *track);

void ply_prio(struct MusicPlayer *player, struct MusicTrack *track);
void ply_tempo(struct MusicPlayer *player, struct MusicTrack *track);
void ply_keysh(struct MusicPlayer *player, struct MusicTrack *track);
void ply_voice(struct MusicPlayer *player, struct MusicTrack *track);
void ply_vol(struct MusicPlayer *player, struct MusicTrack *track);
void ply_pan(struct MusicPlayer *player, struct MusicTrack *track);
void ply_bend(struct MusicPlayer *player, struct MusicTrack *track);
void ply_bendr(struct MusicPlayer *player, struct MusicTrack *track);
void ply_lfos(struct MusicPlayer *player, struct MusicTrack *track);
void ply_lfodl(struct MusicPlayer *player, struct MusicTrack *track);
void ply_mod(struct MusicPlayer *player, struct MusicTrack *track);
void ply_modt(struct MusicPlayer *player, struct MusicTrack *track);
void ply_tune(struct MusicPlayer *player, struct MusicTrack *track);
void ply_port(struct MusicPlayer *player, struct MusicTrack *track);

/* m4a.c */
void sample_freq_set(u32 freq);
void fade_out_body(struct MusicPlayer *player);
void track_volume_pitch_set(struct MusicPlayer *player, struct MusicTrack *track);

void ply_memacc(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xcmd(struct MusicPlayer *player, struct MusicTrack *track);

void ply_xxx(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xwave(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xtype(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xatta(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xdeca(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xsust(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xrele(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xiecv(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xiecl(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xleng(struct MusicPlayer *player, struct MusicTrack *track);
void ply_xswee(struct MusicPlayer *player, struct MusicTrack *track);

/* for the game */
void m4a_sound_init(void);
void m4a_sound_main(void);
void m4a_song_start(u16 song);
void m4a_song_start_or_change(u16 song);
void m4a_song_start_or_continue(u16 song);
void m4a_song_stop(u16 song);
void m4a_song_continue(u16 song);

void m4a_mplay_all_stop(void);
void m4a_mplay_continue(struct MusicPlayer *player);
void m4a_mplay_all_continue(void);
void m4a_mplay_fade_out(struct MusicPlayer *player, u16 interval);
void m4a_mplay_fade_out_temporarily(struct MusicPlayer *player, u16 interval);
void m4a_mplay_fade_in(struct MusicPlayer *player, u16 interval);
void m4a_mplay_immediate_init(struct MusicPlayer *player);
void m4a_mplay_stop(struct MusicPlayer *player);

void m4a_mplay_tempo_control(struct MusicPlayer *player, u16 tempo);
void m4a_mplay_volume_control(struct MusicPlayer *player, u16 tracks, u16 volume);
void m4a_mplay_pitch_control(struct MusicPlayer *player, u16 tracks, s16 pitch);
void m4a_mplay_panpot_control(struct MusicPlayer *player, u16 tracks, s8 pan);
void m4a_mplay_mod_depth_set(struct MusicPlayer *player, u16 tracks, u8 depth);
void m4a_mplay_lfo_speed_set(struct MusicPlayer *player, u16 tracks, u8 speed);

void m4a_sound_mode(u32 mode);
void m4a_sound_vsync_off(void);
void m4a_sound_vsync_on(void);

#endif /* GUARD_MARIO_BROS_M4A_H */
