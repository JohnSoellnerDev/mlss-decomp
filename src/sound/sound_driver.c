/* The sound driver: the players and their tracks, the voices and the CGB (PSG) channels, pitch
   and volume LFOs, and the command queue the game posts song requests to. */

#include "global.h"
#include "sound/sound_driver.h"

/* A track's status bits */
#define TRACK_ACTIVE 0x1
#define TRACK_KEYED_OFF 0x2 /* its voice was taken away; the next step sets it up again */
#define TRACK_TIED 0x20 /* the note sounding is followed at once by a wait */
#define TRACK_HELD 0x40 /* the note sounds until the next one, which only changes its pitch */
#define TRACK_NOTE_ON 0x80
#define TRACK_PITCH_LFO 0x100
#define TRACK_PITCH_LFO_RUNS 0x200
#define TRACK_PITCH_LFO_DOWN 0x400
#define TRACK_VOL_LFO 0x800
#define TRACK_VOL_LFO_RUNS 0x1000
#define TRACK_VOL_LFO_DOWN 0x2000

#define TRACK_COUNT 12
#define PLAYER_COUNT 3

struct SndTrack
{
    u16 status;
    u8 tempo;
    u8 tempoSum; /* what is left of tempo after the last tick */
    u8 *data; /* the track's commands */
    u16 pos; /* offset of the next command */
    u8 wait; /* ticks until the next command */
    u8 key;
    u8 program;
    u8 volume; /* before the volume LFO and the player's volume */
    u8 pan; /* signed: >= 0 right of centre, < 0 left of it */
    u8 bendRange;
    s8 bend;
    s8 fine;
    u8 voice;
    u8 player;
    u8 volDepth;
    u8 volReload;
    u8 volDelay;
    u8 volCounter;
    u8 pitchDepth;
    u8 pitchReload;
    u8 pitchDelay;
    u8 pitchCounter;
    u8 loops[4]; /* rounds made of each loop */
};

struct SndPlayer
{
    struct SndTrack tracks[TRACK_COUNT];
};

/* The phases of a CGB channel's envelope */
enum CgbPhase
{
    CGB_OFF,
    CGB_ATTACK,
    CGB_DECAY,
    CGB_SUSTAIN,
    CGB_HOLD,
    CGB_RELEASE,
    CGB_FADE,
};

/* A CGB channel's envelope state, stepped by cgb_sequencer */
struct CgbChannel
{
    u8 attack; /* 0xFF: no attack phase */
    u8 decay;
    u8 sustain;
    u8 release;
    u8 volume;
    u8 counter; /* frames in the current phase */
    u8 duty; /* NRx1 bits 6-7 */
    u8 phase;
    u16 freq; /* NRx3/NRx4 */
    u8 env; /* last NRx2 value */
};

#define CGB_CHANNEL_WAVE 2
#define CGB_CHANNEL_NOISE 3

#define PLAYER_ACTIVE 0x1 /* in SoundInfo.playerFlags */

/* The sound commands: bits 12-15 of a command word. Bits 8-11 are the player and bits 0-7 a value, or bits
   0-11 the song. */
enum SoundCmd
{
    SOUND_CMD_PLAYER_START,
    SOUND_CMD_PLAYER_STOP,
    SOUND_CMD_PLAYER_RESUME,
    SOUND_CMD_SONG_PLAY = 5,
    SOUND_CMD_SONG_STOP,
    SOUND_CMD_STOP_ALL,
    SOUND_CMD_PLAYER_TICK_LENGTH,
    SOUND_CMD_PLAYER_VOLUME,
};

#define SOUND_CMD(cmd) ((cmd) << 12)
#define CMD_PLAYER(word) (((word) >> 8) & 0xF)
#define CMD_VALUE(word) ((word) & 0xFF)
#define CMD_SONG(word) ((word) & 0xFFF)

#define SOUND_QUEUE_SIZE 8

/* Driver state, pointer at 0x03007FF0. */
struct SoundInfo
{
    struct SndPlayer players[PLAYER_COUNT];
    u16 cmdQueue[SOUND_QUEUE_SIZE];
    s16 cmdRead;
    s16 cmdWrite;
    u8 playerFlags[4];
    u16 volTable[6]; /* the players' volumes, left and right */
    u32 tickLength[PLAYER_COUNT]; /* the tempo at which a track ticks once a frame */
    u16 trackSong[TRACK_COUNT];
    struct CgbChannel cgb[4];
    u8 wave; /* the pattern in the wave channel's RAM */
};

/* A voice's flags */
#define VOICE_RELEASED 0x40
#define VOICE_ACTIVE 0x80

/* A voice slot of the mixer */
struct Voice
{
    u8 flags;
    u8 filler1;
    u16 sample;
    u32 pos;
    u8 volLeft;
    u8 volRight;
    u16 pitch;
    u8 attack;
    u8 decay;
    u8 sustain;
    u8 release;
};

/* An entry of a program's tone list: the keys it is for, its sample (or wave or duty) and envelope */
struct ToneEntry
{
    u8 keyLo;
    u8 keyHi;
    u16 sample;
    u8 attack;
    u8 decay;
    u8 sustain;
    u8 release;
};

/* What a track does to its voice: one table for the mixer's voices and one for each CGB channel */
struct TrackClass
{
    void (*noteOn)(struct SndTrack *);
    void (*noteOnTied)(struct SndTrack *);
    void (*setVolume)(struct SndTrack *);
    void (*setPan)(struct SndTrack *);
    void (*setPitch)(struct SndTrack *);
    void (*noteOff)(struct SndTrack *);
    void (*update)(struct SndTrack *);
};

extern struct Voice gSndVoiceSlots[];
extern const u8 gKeyValueTable[];
extern const u8 gPsgWaveTable[];
extern const u8 gWaveVolumeCodes[];
/* A song: the mask of the tracks it uses (bit n = track n), then for each of them the offset of its data
   from the song's start */
extern const u16 *const gSongTableLo[];
extern const u16 *const gSongTableId[];
extern struct TrackClass *const gReleaseTable[]; /* per track */
extern const u16 gPsgFreqTable[];
extern const u16 gToneProgramOffsets[];
extern struct TrackClass gTrackClassDefault; /* does nothing */

#define SOUND_INFO (*(struct SoundInfo **)0x03007FF0)

static inline struct SoundInfo *sound_info(void)
{
    return *(struct SoundInfo **)0x03007FF0;
}

/* Restarts the volume LFO: it waits volDelay frames first. */
void lfo_vol_clear_phase(struct SndTrack *track)
{
    track->status &= ~(TRACK_VOL_LFO_RUNS | TRACK_VOL_LFO_DOWN);
    track->volCounter = track->volDelay;
}

/* Steps the volume LFO by one frame. After volDelay frames it is on, and from then on it changes between
   its two halves every volReload frames. */
void lfo_vol_step(struct SndTrack *track, struct TrackClass *cls)
{
    if (track->volCounter != 0)
    {
        track->volCounter--;
        return;
    }
    track->volCounter = track->volReload;
    if (track->status & TRACK_VOL_LFO_RUNS)
    {
        track->status ^= TRACK_VOL_LFO_DOWN;
        cls->setVolume(track);
    }
    else
    {
        track->status |= TRACK_VOL_LFO_RUNS;
    }
}

/* What the volume LFO adds to the volume now: 0 while it waits, then volDepth or -volDepth. */
s32 lfo_vol_value(struct SndTrack *track)
{
    if (track->status & TRACK_VOL_LFO_RUNS)
    {
        if (track->status & TRACK_VOL_LFO_DOWN)
            return -track->volDepth;
        return track->volDepth;
    }
    return 0;
}

/* Restarts the pitch LFO: it waits pitchDelay frames first. */
void lfo_pitch_reset(struct SndTrack *track)
{
    track->status &= ~(TRACK_PITCH_LFO_RUNS | TRACK_PITCH_LFO_DOWN);
    track->pitchCounter = track->pitchDelay;
}

/* Steps the pitch LFO by one frame. After pitchDelay frames it is on, and from then on it changes between
   its two halves every pitchReload frames. */
void lfo_pitch_step(struct SndTrack *track, struct TrackClass *cls)
{
    if (track->pitchCounter != 0)
    {
        track->pitchCounter--;
        return;
    }
    track->pitchCounter = track->pitchReload;
    if (track->status & TRACK_PITCH_LFO_RUNS)
    {
        track->status ^= TRACK_PITCH_LFO_DOWN;
        cls->setPitch(track);
    }
    else
    {
        track->status |= TRACK_PITCH_LFO_RUNS;
    }
}

/* What the pitch LFO adds to the pitch now: 0 while it waits, then pitchDepth or -pitchDepth. */
s32 lfo_pitch_value(struct SndTrack *track)
{
    if (track->status & TRACK_PITCH_LFO_RUNS)
    {
        if (track->status & TRACK_PITCH_LFO_DOWN)
            return -track->pitchDepth;
        return track->pitchDepth;
    }
    return 0;
}

/* Sets the pitch of the track's voice (8.8 fixed point): its key, bend and fine tune and the pitch LFO. */
void voice_set_pitch(struct SndTrack *track)
{
    u16 pitch = track->key << 8;

    pitch += track->bend * (track->bendRange << 1);
    pitch += track->fine;
    if (track->status & TRACK_PITCH_LFO)
        pitch += lfo_pitch_value(track);
    {
        u16 *voicePitch = &gSndVoiceSlots[track->voice].pitch;
        *voicePitch = pitch;
    }
}

/* Starts a note on the track's voice, if the track's program has a tone for its key. */
void track_note_on(struct SndTrack *track)
{
    struct Voice *voice = &gSndVoiceSlots[track->voice];
    struct ToneEntry *tone;

    voice->flags = 0;
    tone = find_tone(track->program, track->key);
    if (tone != NULL)
    {
        voice_set_pitch(track);
        voice->sample = tone->sample;
        voice->attack = tone->attack;
        voice->decay = tone->decay;
        voice->sustain = tone->sustain;
        voice->release = tone->release;
        voice->pos = 0;
        voice->flags = VOICE_ACTIVE;
    }
}

/* Sets the left and right volume of the track's voice from the volumes of track and player, the volume LFO
   and the pan: the side the pan leans to keeps the full volume. */
void voice_set_volume(struct SndTrack *track)
{
    u8 panL;
    s32 panR;
    s32 vol;
    s32 scale;
    s32 left;
    s32 right;

    if ((s8)track->pan >= 0)
    {
        panL = 0x7F;
        panR = track->pan;
    }
    else
    {
        panL = 0xFF - track->pan;
        panR = 0x7F;
    }
    vol = track->volume;
    if (track->status & TRACK_VOL_LFO)
    {
        vol += lfo_vol_value(track);
        if (vol < 0)
            vol = 0;
        else if (vol > 0xFF)
            vol = 0xFF;
    }
    vol = (vol * ((sound_info()->volTable[track->player] >> 8) + 1)) >> 8;
    scale = vol + 1;
    left = (panL * scale) >> 8;
    right = (panR * scale) >> 8;
    gSndVoiceSlots[track->voice].volLeft = left;
    gSndVoiceSlots[track->voice].volRight = right;
}

/* Releases the track's voice. */
void voice_set_flag_40(struct SndTrack *track)
{
    gSndVoiceSlots[track->voice].flags |= VOICE_RELEASED;
}

/* Sets up the track's voice again. */
void voice_update(struct SndTrack *track)
{
    voice_set_pitch(track);
    voice_set_volume(track);
}

/* The tone of a program for a key, or NULL. */
struct ToneEntry *find_tone(u32 program, s32 key)
{
    struct ToneEntry *tone = (struct ToneEntry *)((u8 *)gToneProgramOffsets + gToneProgramOffsets[program]);
    struct ToneEntry *end =
        (struct ToneEntry *)((u8 *)gToneProgramOffsets + gToneProgramOffsets[program + 1]);

    while (tone != end)
    {
        if (tone->keyLo <= key && tone->keyHi >= key)
            return tone;
        tone++;
    }
    return NULL;
}

/* Sets up the GBA sound hardware at boot: PSG master volume 7 and channels 1-3 routed to both speakers
 * (SOUNDCNT_L), PSG volume 100% (SOUNDCNT_H bits 0-1), master sound enable (SOUNDCNT_X), the channel 1
 * trigger bit (bit 15 of SOUND1CNT_X), and no wave selected yet (0xFF). */
void sound_hw_init(void)
{
    *(vu8 *)REG_ADDR_SOUNDCNT_L = 0x77;
    *(vu8 *)REG_ADDR_SOUNDCNT_X = 0x8F;
    REG_SOUNDCNT_H = (REG_SOUNDCNT_H & 0xFFFC) | 2;
    *(vu8 *)(REG_ADDR_SOUND1CNT_X + 1) = 0x80;
    sound_info()->wave = 0xFF;
}

/* The frequency register value for a pitch (8.8 fixed point), interpolated between two entries of
   gPsgFreqTable. Notes below 0x24 are silent. */
u32 pitch_to_psg_freq(u16 pitch)
{
    s32 note = pitch >> 8;
    u32 frac = pitch & 0xFF;
    u32 lo;
    u32 delta;

    note -= 0x24;
    if (note < 0)
        return 0;
    lo = gPsgFreqTable[note];
    delta = (gPsgFreqTable[note + 1] - lo) * frac;
    return (u16)(0x800 - (lo + (delta >> 8)));
}

/* Maps a key (note) to its CGB channel value from gKeyValueTable: the lowest keys (up to 0x14)
 * all use 0xD7, keys above 0x50 give 0. */
u32 key_to_cgb_value(s32 key)
{
    if (key <= 0x14)
        return 0xD7;
    if (key > 0x50)
        return 0;
    return gKeyValueTable[key - 0x15];
}

/* Copies one 16-byte PSG wave pattern from gPsgWaveTable into channel 3's wave RAM. */
void psg_wave_load(u32 waveIndex)
{
    const u16 *src = (const u16 *)(gPsgWaveTable + (waveIndex << 4));
    vu16 *dst;

    *(vu8 *)REG_ADDR_SOUND3CNT_L = 0xC0;
    dst = (vu16 *)REG_ADDR_WAVE_RAM;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst = *src;
    *(vu8 *)REG_ADDR_SOUND3CNT_L = 0x80;
}

/* Sets the frequency of the track's CGB channel from its key, bend and fine tune and the pitch LFO. */
void cgb_set_freq(struct SndTrack *track)
{
    u16 pitch = track->key << 8;
    u32 freq;

    pitch += track->bend * track->bendRange;
    pitch += track->fine;
    if (track->status & TRACK_PITCH_LFO)
        pitch += lfo_pitch_value(track);
    freq = pitch_to_psg_freq(pitch);
    SOUND_INFO->cgb[track->voice & 3].freq = freq;
}

/* Sets the noise channel's frequency from the track's key. */
void cgb_set_key_value(struct SndTrack *track)
{
    SOUND_INFO->cgb[CGB_CHANNEL_NOISE].freq = (u8)key_to_cgb_value(track->key);
}

/* Releases the track's CGB channel. */
void cgb_begin_release(struct SndTrack *track)
{
    SOUND_INFO->cgb[track->voice & 3].phase = CGB_RELEASE;
}

/* Starts a note on the track's CGB channel, if the track's program has a tone for its key. */
void cgb_load_tone(struct SndTrack *track)
{
    struct ToneEntry *tone = find_tone(track->program, track->key);

    if (tone != NULL)
    {
        struct CgbChannel *channel = &SOUND_INFO->cgb[track->voice & 3];

        channel->attack = tone->attack;
        channel->decay = tone->decay;
        channel->sustain = tone->sustain;
        channel->release = tone->release;
        channel->duty = tone->sample;
        channel->phase = CGB_ATTACK;
    }
}

/* Starts a note on the wave channel; its pattern is only loaded when it is another one than before. */
void cgb_select_wave(struct SndTrack *track)
{
    struct ToneEntry *tone = find_tone(track->program, track->key);

    if (tone != NULL)
    {
        if (SOUND_INFO->wave != tone->sample)
        {
            SOUND_INFO->wave = tone->sample;
            psg_wave_load(SOUND_INFO->wave);
        }
        SOUND_INFO->cgb[CGB_CHANNEL_WAVE].phase = CGB_ATTACK;
    }
}

/* Sets on which sides the track's CGB channel is heard. */
void cgb_update_pan(struct SndTrack *track)
{
    u32 rightBit = (0x1000000u << (track->voice & 3)) >> 24;
    u32 nr51 = *(vu8 *)(REG_ADDR_SOUNDCNT_L + 1);
    u32 leftBit = rightBit << 4;
    u8 v = nr51 & ~(rightBit | leftBit);
    u32 pan = track->pan;

    if (pan <= 0x80)
        v |= rightBit;
    if (pan > 0x7E)
    {
        v |= leftBit;
    }
    *(vu8 *)(REG_ADDR_SOUNDCNT_L + 1) = v;
}

/* Sets the volume of the track's CGB channel from the volumes of track and player. */
void cgb_update_volume(struct SndTrack *track)
{
    SOUND_INFO->cgb[track->voice & 3].volume =
        (((SOUND_INFO->volTable[track->player] >> 8) + 1) * track->volume) >> 12;
}

/* Sets up the track's CGB channel again. */
void cgb_update_track(struct SndTrack *track)
{
    cgb_set_freq(track);
    cgb_update_volume(track);
    cgb_update_pan(track);
}

/* The volume (0-15) that the envelope of a CGB channel has reached: it starts at the high nibble of env and
   moves by one step every env & 7 frames, up if bit 3 is set. */
u32 cgb_env_level(u32 idx)
{
    u32 env = SOUND_INFO->cgb[idx].env;
    s32 level = env >> 4;
    s32 period;

    if ((env & 0xF) == 0)
        return level;
    period = env & 7;
    if (env & 8)
    {
        level += SOUND_INFO->cgb[idx].counter / period;
        if (level > 0xF)
            level = 0xF;
    }
    else
    {
        level -= SOUND_INFO->cgb[idx].counter / period;
        if (level < 0)
            level = 0;
    }
    return (u8)level;
}

/* Each CGB channel's sound registers, copied onto the stack by cgb_sequencer: frequency and
   control (NRx3/NRx4), envelope (NRx2), length and duty (NRx1, NULL for channel 3). */
struct CgbFreqRegs
{
    vu16 *reg[4];
};

struct CgbByteRegs
{
    vu8 *reg[4];
};

extern const struct CgbFreqRegs gCgbFreqRegTable;
extern const struct CgbByteRegs gCgbEnvelopeRegTable;
extern const struct CgbByteRegs gCgbLengthRegTable;

/* Steps one CGB channel's volume envelope by one frame, through the phases of its struct
   CgbChannel: attack, decay, sustain, release and fade. Each phase change writes the channel's
   NRx2 envelope register, and the frequency (NRx3/NRx4, restarted with bit 15) and duty (NRx1). */
void cgb_sequencer(u32 idx)
{
    struct CgbFreqRegs freqRegs = gCgbFreqRegTable;
    struct CgbByteRegs envRegs = gCgbEnvelopeRegTable;
    struct CgbByteRegs lenRegs = gCgbLengthRegTable;
    struct CgbChannel *channel = &SOUND_INFO->cgb[idx];
    u8 level;
    u32 sustainLevel;
    s32 releaseStep;

    if (channel->env != 0 && channel->counter != 0xFF)
        channel->counter++;
    switch (channel->phase)
    {
    case CGB_OFF:
        break;
    case CGB_ATTACK:
        channel->phase++;
        if (channel->attack == 0xFF)
            goto decay;
        channel->counter = 0;
        *envRegs.reg[idx] = channel->env = ((0xFF - channel->attack) >> 5) | 8;
        *freqRegs.reg[idx] = SOUND_INFO->cgb[0].freq | 0x8000;
        if (lenRegs.reg[idx] != NULL)
            *lenRegs.reg[idx] = channel->duty << 6;
        break;
    case CGB_DECAY:
        level = cgb_env_level(idx);
        if (level < channel->volume)
        {
            *freqRegs.reg[idx] = SOUND_INFO->cgb[idx].freq;
            break;
        }
    decay:
        channel->counter = 0;
        *envRegs.reg[idx] = channel->env = ((0xFF - channel->decay) >> 5) | (channel->volume << 4);
        *freqRegs.reg[idx] = SOUND_INFO->cgb[idx].freq | 0x8000;
        if (lenRegs.reg[idx] != NULL)
            *lenRegs.reg[idx] = channel->duty << 6;
        channel->phase++;
        break;
    case CGB_SUSTAIN:
        level = cgb_env_level(idx);
        sustainLevel = (u32)(channel->volume * channel->sustain) >> 8;
        if (level > sustainLevel)
        {
            *freqRegs.reg[idx] = SOUND_INFO->cgb[idx].freq;
            break;
        }
        channel->counter = 0;
        *envRegs.reg[idx] = channel->env = sustainLevel << 4;
        *freqRegs.reg[idx] = SOUND_INFO->cgb[idx].freq | 0x8000;
        channel->phase++;
        break;
    case CGB_HOLD:
        *freqRegs.reg[idx] = SOUND_INFO->cgb[idx].freq;
        break;
    case CGB_RELEASE:
        level = cgb_env_level(idx);
        channel->counter = 0;
        releaseStep = (0xFF - channel->release) >> 5;
        if (releaseStep == 0 || level == 0)
        {
            *envRegs.reg[idx] = 0;
            channel->phase = CGB_OFF;
            break;
        }
        *envRegs.reg[idx] = channel->env = (level << 4) | releaseStep;
        *freqRegs.reg[idx] = SOUND_INFO->cgb[0].freq | 0x8000;
        channel->phase++;
        break;
    case CGB_FADE:
        level = cgb_env_level(idx);
        if (level != 0)
        {
            *freqRegs.reg[idx] = SOUND_INFO->cgb[idx].freq;
        }
        else
        {
            *envRegs.reg[idx] = channel->env = 0;
            channel->phase = CGB_OFF;
        }
        break;
    }
}

/* Steps the wave channel: it has no envelope, only a start and an end. */
void cgb_wave_step(void)
{
    struct CgbChannel *channel = &SOUND_INFO->cgb[CGB_CHANNEL_WAVE];

    switch (channel->phase)
    {
    case CGB_OFF:
        break;
    case CGB_ATTACK:
        REG_SOUND3CNT_X = channel->freq | 0x8000;
        REG_SOUND3CNT_H = gWaveVolumeCodes[channel->volume >> 2] << 8;
        channel->phase++;
        break;
    case CGB_DECAY:
        REG_SOUND3CNT_X = channel->freq;
        break;
    case CGB_RELEASE:
        *(vu8 *)(REG_ADDR_SOUND3CNT_H + 1) = 0;
        channel->phase = CGB_OFF;
        break;
    }
}

/* One frame of the CGB driver: steps the envelopes of channels 0, 1 and 3 and the wave channel's one-shot
 * sequence, in that order. */
void cgb_update_all(void)
{
    cgb_sequencer(0);
    cgb_sequencer(1);
    cgb_wave_step();
    cgb_sequencer(3);
}

/* What the tracks do that have no voice */
void noop_callback_0819C078(void)
{
}

/* Starts the sound driver: player 0 is active, all tracks are silent. */
void m4a_sound_init(struct SoundInfo *info)
{
    s32 player, i;

    SOUND_INFO = info;
    sound_hw_init();
    SOUND_INFO->cmdRead = SOUND_INFO->cmdWrite = 0;
    SOUND_INFO->playerFlags[0] = PLAYER_ACTIVE;
    SOUND_INFO->playerFlags[1] = 0;
    SOUND_INFO->playerFlags[2] = 0;
    SOUND_INFO->tickLength[0] = 0x4B;
    for (player = 0; player < PLAYER_COUNT; player++)
    {
        SOUND_INFO->volTable[player] = 0xFFFF;
        for (i = 0; i < TRACK_COUNT; i++)
        {
            SOUND_INFO->players[player].tracks[i].status = 0;
            SOUND_INFO->players[player].tracks[i].voice = i;
            SOUND_INFO->players[player].tracks[i].player = player;
        }
    }
}

/* Sets a track to the start of its data. */
void track_init(struct SndTrack *track, u8 *data)
{
    track->status = TRACK_NOTE_ON | TRACK_KEYED_OFF | TRACK_ACTIVE;
    track->data = data;
    track->pos = 0;
    track->tempo = 120;
    track->tempoSum = 0;
    track->program = 0;
    track->pan = 0x7F;
    track->wait = 1;
    track->volume = 200;
    track->bend = 0;
    track->bendRange = 2;
    track->fine = 0;
}

/* Ends the note of a track and takes its voice away. */
void track_key_off(u32 idx, struct SndTrack *track)
{
    if (track->status & TRACK_KEYED_OFF)
        return;
    if (track->status & TRACK_NOTE_ON)
        gReleaseTable[track->voice]->noteOff(track);
    track->status |= TRACK_KEYED_OFF;
}

/* Stops a player. */
void player_key_off(u32 player)
{
    s32 i;
    struct SndTrack *track;

    for (i = 0, track = SOUND_INFO->players[player].tracks; i < TRACK_COUNT; i++, track++)
    {
        if (track->status & TRACK_ACTIVE)
            track_key_off(i, track);
    }
    SOUND_INFO->playerFlags[player] &= ~PLAYER_ACTIVE;
}

/* Sets the tempo at which a player's tracks tick once a frame. */
void sound_info_set_4a4(u32 player, u32 length)
{
    SOUND_INFO->tickLength[player] = length;
}

/* Starts a song on a player. */
void player_start(u32 player, u32 songId)
{
    s32 i;
    struct SndTrack *track;
    u16 trackMask;
    const u16 *song;
    u8 *base;

    player_key_off(player);
    sound_info_set_4a4(player, 0x4B);
    SOUND_INFO->playerFlags[player] |= PLAYER_ACTIVE;
    SOUND_INFO->playerFlags[player] &= ~2;
    song = gSongTableLo[songId];
    base = (u8 *)song;
    track = SOUND_INFO->players[player].tracks;
    trackMask = *song++;
    for (i = 0; i < TRACK_COUNT; i++)
    {
        if (trackMask & 1)
            track_init(track, base + *song++);
        else
            track->status = 0;
        track++;
        trackMask >>= 1;
    }
}

/* Lets a stopped player go on. */
void player_enable(u32 player)
{
    SOUND_INFO->playerFlags[player] |= PLAYER_ACTIVE;
}

/* Sets a player's volume. */
void player_set_volume(u32 player, u32 vol)
{
    s32 i;
    struct SndTrack *track;

    SOUND_INFO->volTable[player] = vol * 0x101;
    if (SOUND_INFO->playerFlags[player] & PLAYER_ACTIVE)
    {
        for (i = 0; i < TRACK_COUNT; i++)
        {
            track = &SOUND_INFO->players[player].tracks[i];
            if ((track->status & TRACK_ACTIVE) && !(track->status & TRACK_KEYED_OFF))
                gReleaseTable[i]->setVolume(track);
        }
    }
}

/* Starts a song on player 0, on the tracks it uses; the other ones go on. */
void song_play(u32 id)
{
    const u16 *song = gSongTableId[id];
    u8 *base = (u8 *)song;
    u16 trackMask = *song++;
    s32 i;
    struct SndTrack *track = SOUND_INFO->players[0].tracks;

    for (i = 0; i < TRACK_COUNT; i++, track++, trackMask >>= 1)
    {
        if (trackMask & 1)
        {
            track_init(track, base + *song++);
            SOUND_INFO->trackSong[i] = id;
        }
    }
}

/* Stops the tracks of player 0 that play a song. */
void song_stop(u32 id)
{
    s32 i;
    struct SndTrack *track;

    for (i = 0, track = SOUND_INFO->players[0].tracks; i < TRACK_COUNT; i++, track++)
    {
        if ((track->status & TRACK_ACTIVE) && SOUND_INFO->trackSong[i] == id)
        {
            track_key_off(i, track);
            track->status &= ~TRACK_ACTIVE;
        }
    }
}

/* Stops all tracks of player 0. */
void stop_all_tracks(void)
{
    s32 i;
    struct SndTrack *track;

    for (i = 0, track = SOUND_INFO->players[0].tracks; i < TRACK_COUNT; i++, track++)
    {
        if (track->status & TRACK_ACTIVE)
        {
            track_key_off(i, track);
            track->status &= ~TRACK_ACTIVE;
        }
    }
}

/* Runs the queued sound commands. */
void process_cmd_queue(void)
{
    u32 cmd;

    while (SOUND_INFO->cmdRead != SOUND_INFO->cmdWrite)
    {
        cmd = SOUND_INFO->cmdQueue[SOUND_INFO->cmdRead];
        SOUND_INFO->cmdRead = (SOUND_INFO->cmdRead + 1) & (SOUND_QUEUE_SIZE - 1);
        switch (cmd >> 12)
        {
        case SOUND_CMD_PLAYER_START:
            player_start(CMD_PLAYER(cmd), CMD_VALUE(cmd));
            break;
        case SOUND_CMD_PLAYER_STOP:
            player_key_off(CMD_PLAYER(cmd));
            break;
        case SOUND_CMD_PLAYER_RESUME:
            player_enable(CMD_PLAYER(cmd));
            break;
        case SOUND_CMD_PLAYER_VOLUME:
            player_set_volume(CMD_PLAYER(cmd), CMD_VALUE(cmd));
            break;
        case SOUND_CMD_SONG_PLAY:
            song_play(CMD_SONG(cmd));
            break;
        case SOUND_CMD_SONG_STOP:
            song_stop(CMD_SONG(cmd));
            break;
        case SOUND_CMD_STOP_ALL:
            stop_all_tracks();
            break;
        case SOUND_CMD_PLAYER_TICK_LENGTH:
            sound_info_set_4a4(CMD_PLAYER(cmd), CMD_VALUE(cmd));
            break;
        }
    }
}

/* Queues a sound command. */
u32 cmd_queue_push(u16 cmd)
{
    sound_info()->cmdQueue[sound_info()->cmdWrite] = cmd;
    sound_info()->cmdWrite = (sound_info()->cmdWrite + 1) & (SOUND_QUEUE_SIZE - 1);
    return 0;
}

/* The commands in a track's data. Lower values are notes: the command is the length in ticks (0: the note
   goes on until the next one) and the next byte the key; bit 7 of the key ties the next command to the note. */
enum TrackCmd
{
    TRACK_CMD_PITCH_LFO = 0xE0, /* depth, frames of a half, delay */
    TRACK_CMD_PITCH_LFO_ON,
    TRACK_CMD_PITCH_LFO_OFF,
    TRACK_CMD_VOL_LFO, /* depth, frames of a half, delay */
    TRACK_CMD_VOL_LFO_ON,
    TRACK_CMD_VOL_LFO_OFF,
    TRACK_CMD_LOOP_BREAK = 0xE8, /* + loop number (0-3); count, offset */
    TRACK_CMD_LOOP = 0xEC, /* + loop number (0-3); count, offset */
    TRACK_CMD_PROGRAM = 0xF0,
    TRACK_CMD_VOLUME,
    TRACK_CMD_PAN,
    TRACK_CMD_FINE,
    TRACK_CMD_BEND_RANGE,
    TRACK_CMD_BEND,
    TRACK_CMD_WAIT, /* ticks */
    TRACK_CMD_NOTE_OFF,
    TRACK_CMD_JUMP, /* offset */
    TRACK_CMD_TEMPO,
    TRACK_CMD_END = 0xFF,
};

/* reads the next byte of a track's data */
#define NEXT_BYTE(track) ((track)->data[(track)->pos++])

/* Steps a track by one frame: the LFOs, then its commands for as many ticks as its tempo gives. */
void track_step(struct SndTrack *track, struct TrackClass *cls, s32 tickLength)
{
    s32 ticks;
    s32 acc;
    u32 cmd;
    u32 arg;

    if (track->status & TRACK_NOTE_ON)
    {
        if (track->status & TRACK_PITCH_LFO)
        {
            lfo_pitch_step(track, cls);
        }
        if (track->status & TRACK_VOL_LFO)
        {
            lfo_vol_step(track, cls);
        }
    }
    acc = track->tempoSum + track->tempo;
    ticks = 0;
    while (acc > tickLength)
    {
        ticks++;
        acc -= tickLength;
    }
    track->tempoSum = acc;
    if (ticks == 0)
    {
        return;
    }
next_tick:
    ticks -= track->wait;
    if (ticks < 0)
    {
        track->wait = -ticks;
    }
    else
    {
    check_note:
        if ((track->status & (TRACK_NOTE_ON | TRACK_HELD)) == TRACK_NOTE_ON)
        {
            track->status &= ~(TRACK_NOTE_ON | TRACK_HELD);
            cls->noteOff(track);
            if (track->status & TRACK_TIED)
            {
                track->wait = NEXT_BYTE(track);
                goto next_tick;
            }
        }
    next_cmd:
        cmd = NEXT_BYTE(track);
        switch (cmd)
        {
        default:
            arg = NEXT_BYTE(track);
            track->key = arg;
            track->key &= 0x7F;
            if (track->status & TRACK_HELD)
            {
                cls->setPitch(track);
                track->status &= ~TRACK_HELD;
            }
            else
            {
                if (track->status & TRACK_VOL_LFO)
                {
                    lfo_vol_clear_phase(track);
                }
                if (track->status & TRACK_PITCH_LFO)
                {
                    lfo_pitch_reset(track);
                }
                cls->setPitch(track);
                cls->noteOn(track);
                track->status |= TRACK_NOTE_ON;
            }
            if (cmd == 0)
            {
                track->status |= TRACK_HELD;
                if (arg & 0x80)
                {
                    track->wait = NEXT_BYTE(track);
                    goto next_tick;
                }
                break;
            }
            if (arg & 0x80)
            {
                track->status |= TRACK_TIED;
            }
            track->wait = cmd;
            goto next_tick;

        case TRACK_CMD_PITCH_LFO:
            track->pitchDepth = NEXT_BYTE(track);
            track->pitchReload = NEXT_BYTE(track);
            track->pitchDelay = NEXT_BYTE(track);
            break;

        case TRACK_CMD_PITCH_LFO_ON:
            track->status |= TRACK_PITCH_LFO;
            break;

        case TRACK_CMD_PITCH_LFO_OFF:
            track->status &= ~TRACK_PITCH_LFO;
            break;

        case TRACK_CMD_VOL_LFO:
            track->volDepth = NEXT_BYTE(track);
            track->volReload = NEXT_BYTE(track);
            track->volDelay = NEXT_BYTE(track);
            break;

        case TRACK_CMD_VOL_LFO_ON:
            track->status |= TRACK_VOL_LFO;
            break;

        case TRACK_CMD_VOL_LFO_OFF:
            track->status &= ~TRACK_VOL_LFO;
            break;

        case TRACK_CMD_PROGRAM:
            track->program = NEXT_BYTE(track);
            break;

        case TRACK_CMD_TEMPO:
            track->tempo = NEXT_BYTE(track);
            break;

        case TRACK_CMD_VOLUME:
            track->volume = NEXT_BYTE(track);
            cls->setVolume(track);
            break;

        case TRACK_CMD_PAN:
            track->pan = NEXT_BYTE(track);
            cls->setPan(track);
            break;

        case TRACK_CMD_FINE:
            track->fine = NEXT_BYTE(track);
            break;

        case TRACK_CMD_BEND_RANGE:
            track->bendRange = NEXT_BYTE(track);
            cls->setPitch(track);
            break;

        case TRACK_CMD_BEND:
            track->bend = NEXT_BYTE(track);
            cls->setPitch(track);
            break;

        case TRACK_CMD_WAIT:
            track->wait = NEXT_BYTE(track);
            goto next_tick;

        case TRACK_CMD_JUMP:
        {
            u32 off = NEXT_BYTE(track);
            track->pos += off | (NEXT_BYTE(track) << 8);
            break;
        }

        case TRACK_CMD_LOOP_BREAK:
        case TRACK_CMD_LOOP_BREAK + 1:
        case TRACK_CMD_LOOP_BREAK + 2:
        case TRACK_CMD_LOOP_BREAK + 3:
        {
            s32 count = NEXT_BYTE(track);
            u32 off = NEXT_BYTE(track);
            s32 n;

            off |= NEXT_BYTE(track) << 8;
            cmd &= 3;
            n = track->loops[cmd] + 1;
            track->loops[cmd] = n;
            if (count < n)
            {
                track->pos += off;
            }
            else
            {
                track->loops[cmd] = 0;
            }
            break;
        }

        case TRACK_CMD_LOOP:
        case TRACK_CMD_LOOP + 1:
        case TRACK_CMD_LOOP + 2:
        case TRACK_CMD_LOOP + 3:
        {
            s32 count = NEXT_BYTE(track);
            u32 off = NEXT_BYTE(track);
            s32 n;

            off |= NEXT_BYTE(track) << 8;
            cmd &= 3;
            n = track->loops[cmd] + 1;
            track->loops[cmd] = n;
            if (count >= n)
            {
                track->pos += off;
                track->loops[cmd] = 0;
            }
            break;
        }

        case TRACK_CMD_NOTE_OFF:
            goto check_note;

        case TRACK_CMD_END:
            if (track->status & TRACK_NOTE_ON)
            {
                cls->noteOff(track);
            }
            track->status = 0;
            return;
        }
        goto next_cmd;
    }
}

/* Steps the tracks of all active players. A voice belongs to the first active player that uses its track. */
void players_update(void)
{
    u32 used;
    s32 player;
    s32 i;
    struct SndTrack *track;
    struct TrackClass *cls;

    used = 0;
    for (player = 0; player < PLAYER_COUNT; player++)
    {
        if (SOUND_INFO->playerFlags[player] & PLAYER_ACTIVE)
        {
            for (i = 0; i < TRACK_COUNT; i++)
            {
                track = &SOUND_INFO->players[player].tracks[i];
                if (track->status & TRACK_ACTIVE)
                {
                    if (used & (1 << i))
                    {
                        track->status |= TRACK_KEYED_OFF;
                        track_step(track, &gTrackClassDefault, SOUND_INFO->tickLength[player]);
                    }
                    else
                    {
                        used |= 1 << i;
                        cls = gReleaseTable[i];
                        if (track->status & TRACK_KEYED_OFF)
                        {
                            track->status &= ~TRACK_KEYED_OFF;
                            cls->update(track);
                            if (track->status & TRACK_NOTE_ON)
                                cls->noteOn(track);
                        }
                        track_step(track, cls, SOUND_INFO->tickLength[player]);
                    }
                }
            }
        }
    }
}

/* Steps the sound driver by one frame. */
void sound_tick(void)
{
    process_cmd_queue();
    players_update();
    cgb_update_all();
}

/* Starts a song on a player. */
u32 queue_player_start(u32 player, u32 song)
{
    return cmd_queue_push((player << 8) | song);
}

/* Stops a player. */
u32 queue_player_key_off(u32 player)
{
    return cmd_queue_push((player << 8) | SOUND_CMD(SOUND_CMD_PLAYER_STOP));
}

/* Lets a stopped player go on. */
u32 queue_player_enable(u32 player)
{
    return cmd_queue_push((player << 8) | SOUND_CMD(SOUND_CMD_PLAYER_RESUME));
}

/* Sets a player's volume. */
u32 queue_player_volume(s32 player, s32 volume)
{
    return cmd_queue_push((player << 8) | SOUND_CMD(SOUND_CMD_PLAYER_VOLUME) | volume);
}

/* Starts a song on player 0. */
u32 queue_song_play(u32 id)
{
    return cmd_queue_push(id | SOUND_CMD(SOUND_CMD_SONG_PLAY));
}

/* Stops a song on player 0. */
u32 queue_song_stop(u32 song)
{
    return cmd_queue_push(song | SOUND_CMD(SOUND_CMD_SONG_STOP));
}

/* Stops all songs on player 0. */
u32 queue_stop_all(void)
{
    return cmd_queue_push(SOUND_CMD(SOUND_CMD_STOP_ALL));
}

/* Sets the tempo at which a player's tracks tick once a frame. */
u32 queue_player_word(s32 player, s32 level)
{
    return cmd_queue_push((player << 8) | SOUND_CMD(SOUND_CMD_PLAYER_TICK_LENGTH) | level);
}

/* The players that play something (bit n = player n) */
u32 active_player_mask(void)
{
    u32 mask = 0;
    s32 player;
    s32 track;

    for (player = 0; player <= 2; player++)
    {
        if (sound_info()->playerFlags[player] & PLAYER_ACTIVE)
        {
            for (track = 0; track <= 11; track++)
            {
                if (sound_info()->players[player].tracks[track].status & TRACK_ACTIVE)
                {
                    mask |= 1 << player;
                    break;
                }
            }
        }
    }
    return mask;
}

/* The tracks of player 0 that play a song (bit n = track n), up to the first one that plays another one */
u32 sound_player0_tracks_on_song(u32 song)
{
    u32 mask = 0;
    struct SoundInfo *si = sound_info();
    if (si->playerFlags[0] & PLAYER_ACTIVE)
    {
        s32 track = 0;
        do
        {
            si = sound_info();
            if (si->players[0].tracks[track].status & TRACK_ACTIVE)
            {
                if (si->trackSong[track] != song)
                    break;
                mask |= 1 << track;
            }
        } while (++track < 12);
    }
    return mask;
}
