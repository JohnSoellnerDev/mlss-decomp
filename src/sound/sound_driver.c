/* The sound driver: the players and their tracks, the voices and the CGB (PSG) channels, pitch
   and volume LFOs, and the command queue the game posts song requests to. */

#include "global.h"
#include "sound/sound_driver.h"

/* A track's status bits */
#define TRACK_ACTIVE         0x1
#define TRACK_KEYED_OFF      0x2  /* its voice was taken away; the next step sets it up again */
#define TRACK_TIED           0x20 /* the note sounding is followed at once by a wait */
#define TRACK_HELD           0x40 /* the note sounds until the next one, which only changes its pitch */
#define TRACK_NOTE_ON        0x80
#define TRACK_PITCH_LFO      0x100
#define TRACK_PITCH_LFO_RUNS 0x200
#define TRACK_PITCH_LFO_DOWN 0x400
#define TRACK_VOL_LFO        0x800
#define TRACK_VOL_LFO_RUNS   0x1000
#define TRACK_VOL_LFO_DOWN   0x2000

#define TRACK_COUNT  12
#define PLAYER_COUNT 3

struct SndTrack
{
    u16 status;
    u8 tempo;
    u8 tempoSum; /* what is left of tempo after the last tick */

    u8 *data; /* the track's commands */
    u16 pos;  /* offset of the next command */
    u8 wait;  /* ticks until the next command */

    u8 key;
    u8 program;
    u8 volume; /* before the volume LFO and the player's volume */
    u8 pan;    /* signed: >= 0 right of center, < 0 left of it */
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
    u8 duty;    /* NRx1 bits 6-7 */
    u8 phase;

    u16 freq; /* NRx3/NRx4 */
    u8 env;   /* last NRx2 value */
};

#define CGB_CHANNEL_WAVE  2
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

#define SOUND_QUEUE_SIZE 8

/* Driver state, pointer at 0x03007FF0. */
struct SoundInfo
{
    struct SndPlayer players[PLAYER_COUNT];

    u16 cmdQueue[SOUND_QUEUE_SIZE];
    s16 cmdRead;
    s16 cmdWrite;

    u8 playerFlags[4];
    u16 volTable[6];              /* the players' volumes, left and right */
    u32 tickLength[PLAYER_COUNT]; /* the tempo at which a track ticks once a frame */
    u16 trackSong[TRACK_COUNT];

    struct CgbChannel cgb[4];
    u8 wave; /* the pattern in the wave channel's RAM */
};

/* A voice's flags */
#define VOICE_RELEASED 0x40
#define VOICE_ACTIVE   0x80

/* A voice slot of the mixer */
struct Voice
{
    u8 flags;
    u16 sample;
    u32 pos;

    u8 volRight, volLeft;
    u16 pitch;

    u8 attack;
    u8 decay;
    u8 sustain;
    u8 release;
};

/* An entry of a program's tone list: the keys it is for, its sample (or wave or duty) and envelope */
struct ToneEntry
{
    u8 keyLo, keyHi;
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

/* The tones of all programs and the waves of channel 3. The tones of program n are between the places that
   toneOffsets[n] and [n + 1] give, in bytes from the start of the bank. */
struct ToneBank
{
    u16 toneOffsets[261];
    struct ToneEntry tones[241] __attribute__((packed));
    u8 waves[4][16]; /* program 3 asks for a fifth and gets what lies behind: gEepromVersion */
};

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

struct Voice gSndVoiceSlots[8];

const struct TrackClass gVoiceTrackClass = {
#include "data/sound/sound_driver/gVoiceTrackClass.inc"
};

const u16 gPsgFreqTable[] = {
#include "data/sound/sound_driver/gPsgFreqTable.inc"
};

const u8 gKeyNoiseFreqs[] = {
#include "data/sound/sound_driver/gKeyNoiseFreqs.inc"
};

const struct TrackClass gPsgTrackClassTable[] = {
#include "data/sound/sound_driver/gPsgTrackClassTable.inc"
};

const struct CgbFreqRegs gCgbFreqRegTable = {
#include "data/sound/sound_driver/gCgbFreqRegTable.inc"
};

const struct CgbByteRegs gCgbEnvelopeRegTable = {
#include "data/sound/sound_driver/gCgbEnvelopeRegTable.inc"
};

const struct CgbByteRegs gCgbLengthRegTable = {
#include "data/sound/sound_driver/gCgbLengthRegTable.inc"
};

const u8 gWaveVolumeCodes[] = {
#include "data/sound/sound_driver/gWaveVolumeCodes.inc"
};

/* does nothing */
const struct TrackClass gTrackClassSilent = {
#include "data/sound/sound_driver/gTrackClassSilent.inc"
};

const u32 gSoundUnused[] = {
#include "data/sound/sound_driver/gSoundUnused.inc"
};

#include "data/sound/sound_driver/gMusicTable_refs.inc"

/* A song: the mask of the tracks it uses (bit n = track n), then for each of them the offset of its data
   from the song's start */
const u16 *const gMusicTable[] = {
#include "data/sound/sound_driver/gMusicTable.inc"
};

#include "data/sound/sound_driver/gSoundTable_refs.inc"

const u16 *const gSoundTable[] = {
#include "data/sound/sound_driver/gSoundTable.inc"
};

const struct ToneBank gToneBank = {
#include "data/sound/sound_driver/gToneBank.inc"
};

/* per track */
const struct TrackClass *gTrackClasses[] = {
#include "data/sound/sound_driver/gTrackClasses.inc"
};

/* The BIOS keeps this word for the sound driver. */
#define SOUND_INFO (*(struct SoundInfo **)0x03007FF0)

/* ==========================================================================
 * LFOs for volume and pitch
 * ========================================================================== */

/* Restarts the volume LFO: it waits volDelay frames first. */
void lfo_vol_reset(struct SndTrack *track)
{
    track->status &= ~(TRACK_VOL_LFO_RUNS | TRACK_VOL_LFO_DOWN);
    track->volCounter = track->volDelay;
}

/* Steps the volume LFO by one frame. After volDelay frames it is on, and from then on it changes between
   its two halves every volReload frames. */
void lfo_vol_step(struct SndTrack *track, const struct TrackClass *cls)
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
void lfo_pitch_step(struct SndTrack *track, const struct TrackClass *cls)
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

/* ==========================================================================
 * Voices
 * ========================================================================== */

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
    u8 panR;
    s32 panL;
    s32 vol;
    s32 scale;
    s32 right, left;

    if ((s8)track->pan >= 0)
    {
        panR = 0x7F;
        panL = track->pan;
    }
    else
    {
        panR = 0xFF - track->pan;
        panL = 0x7F;
    }

    /* the volume of the track, plus its volume LFO, kept between 0 and 255 */
    vol = track->volume;

    if (track->status & TRACK_VOL_LFO)
    {
        vol += lfo_vol_value(track);
        if (vol < 0)
            vol = 0;
        else if (vol > 0xFF)
            vol = 0xFF;
    }

    /* the volume of the player comes on top */
    vol = (vol * ((SOUND_INFO->volTable[track->player] >> 8) + 1)) >> 8;
    scale = vol + 1;
    right = (panR * scale) >> 8;
    left = (panL * scale) >> 8;
    gSndVoiceSlots[track->voice].volRight = right;
    gSndVoiceSlots[track->voice].volLeft = left;
}

/* Releases the track's voice. */
void voice_release(struct SndTrack *track)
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
    struct ToneEntry *tone = (struct ToneEntry *)((u32)&gToneBank + gToneBank.toneOffsets[program]);
    struct ToneEntry *end = (struct ToneEntry *)((u32)&gToneBank + gToneBank.toneOffsets[program + 1]);

    for (; tone != end; tone++)
    {
        if (tone->keyLo <= key && tone->keyHi >= key)
            return tone;
    }

    return NULL;
}

/* ==========================================================================
 * The hardware and its frequencies
 * ========================================================================== */

/* Sets up the GBA sound hardware at boot: PSG master volume 7 and channels 1-3 routed to both speakers
 * (SOUNDCNT_L), PSG volume 100% (SOUNDCNT_H bits 0-1), master sound enable (SOUNDCNT_X), the channel 1
 * trigger bit (bit 15 of SOUND1CNT_X), and no wave selected yet (0xFF). */
void sound_hw_init(void)
{
    REG_NR50 = CGB_MASTER_VOLUME(7, 7);
    REG_NR52 = SOUND_MASTER_ENABLE | SOUND_CGB_ALL;
    REG_SOUNDCNT_H = (REG_SOUNDCNT_H & ~SOUND_CGB_VOLUME_MASK) | SOUND_CGB_FULL_VOLUME;
    REG_NR14 = CGB_START;
    SOUND_INFO->wave = 0xFF;
}

/* The frequency register value for a pitch (8.8 fixed point), interpolated between two entries of
   gPsgFreqTable. Notes below 0x24 are silent. */
u32 pitch_to_psg_freq(u16 pitch)
{
    s32 note = pitch >> 8;
    u32 frac = pitch & 0xFF;
    u32 lo;
    u32 delta;

    note -= 36;
    if (note < 0)
        return 0;

    lo = gPsgFreqTable[note];
    delta = (gPsgFreqTable[note + 1] - lo) * frac;
    return (u16)(0x800 - (lo + (delta >> 8)));
}

/* Maps a key (note) to its CGB channel value from gKeyNoiseFreqs: the lowest keys (up to 0x14)
 * all use 0xD7, keys above 0x50 give 0. */
u32 key_to_noise_freq(s32 key)
{
    if (key <= 0x14)
        return 0xD7;
    if (key > 0x50)
        return 0;

    return gKeyNoiseFreqs[key - 21];
}

/* Copies one 16-byte PSG wave pattern from gToneBank into channel 3's wave RAM. */
void psg_wave_load(u32 waveIndex)
{
    const u16 *src = (const u16 *)gToneBank.waves[waveIndex];
    vu16 *dst;

    REG_NR30 = CGB_WAVE_ON | CGB_WAVE_BANK_1;
    dst = (vu16 *)REG_ADDR_WAVE_RAM;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;

    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
    *dst = *src;
    REG_NR30 = CGB_WAVE_ON;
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
void cgb_set_noise_freq(struct SndTrack *track)
{
    SOUND_INFO->cgb[CGB_CHANNEL_NOISE].freq = (u8)key_to_noise_freq(track->key);
}

/* ==========================================================================
 * The channels of the Game Boy
 * ========================================================================== */

/* Releases the track's CGB channel. */
void cgb_release(struct SndTrack *track)
{
    SOUND_INFO->cgb[track->voice & 3].phase = CGB_RELEASE;
}

/* Starts a note on the track's CGB channel, if the track's program has a tone for its key. */
void cgb_note_on(struct SndTrack *track)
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
void cgb_wave_note_on(struct SndTrack *track)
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
    u8 rightBit = 1 << (track->voice & 3);
    u32 nr51 = REG_NR51;
    u32 leftBit = rightBit << 4;
    u8 sides = nr51 & ~(rightBit | leftBit);
    u32 pan = track->pan;

    if (pan <= 0x80)
        sides |= rightBit;
    if (pan > 0x7E)
        sides |= leftBit;
    REG_NR51 = sides;
}

/* Sets the volume of the track's CGB channel from the volumes of track and player. */
void cgb_update_volume(struct SndTrack *track)
{
    SOUND_INFO->cgb[track->voice & 3].volume =
        (((SOUND_INFO->volTable[track->player] >> 8) + 1) * track->volume) >> 12;
}

/* Sets up the track's CGB channel again. */
void cgb_update(struct SndTrack *track)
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
        if (level > 15)
            level = 15;
    }
    else
    {
        level -= SOUND_INFO->cgb[idx].counter / period;
        if (level < 0)
            level = 0;
    }

    return (u8)level;
}

#define CGB_RESTART 0x8000 /* in the frequency register */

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
            goto start_decay; /* no attack: into the middle of the next case */

        channel->counter = 0;
        *envRegs.reg[idx] = channel->env = ((0xFF - channel->attack) >> 5) | 8;
        *freqRegs.reg[idx] = SOUND_INFO->cgb[0].freq | CGB_RESTART;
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

    start_decay:
        channel->counter = 0;
        *envRegs.reg[idx] = channel->env = ((0xFF - channel->decay) >> 5) | (channel->volume << 4);
        *freqRegs.reg[idx] = SOUND_INFO->cgb[idx].freq | CGB_RESTART;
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
        *freqRegs.reg[idx] = SOUND_INFO->cgb[idx].freq | CGB_RESTART;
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
        *freqRegs.reg[idx] = SOUND_INFO->cgb[0].freq | CGB_RESTART;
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
        REG_SOUND3CNT_X = channel->freq | CGB_FREQ_START;
        REG_SOUND3CNT_H = gWaveVolumeCodes[channel->volume >> 2] << 8;
        channel->phase++;
        break;

    case CGB_DECAY:
        REG_SOUND3CNT_X = channel->freq;
        break;

    case CGB_RELEASE:
        REG_NR32 = 0;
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

/* ==========================================================================
 * Players, tracks and songs
 * ========================================================================== */

/* What the tracks do that have no voice */
void track_no_voice(struct SndTrack *track) {}

/* Starts the sound driver: player 0 is active, all tracks are silent. */
void sound_players_init(struct SoundInfo *info)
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
        gTrackClasses[track->voice]->noteOff(track);

    track->status |= TRACK_KEYED_OFF;
}

/* Stops a player. */
void player_stop(u32 player)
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
void player_set_tick_length(u32 player, u32 length)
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

    player_stop(player);
    player_set_tick_length(player, 0x4B);
    SOUND_INFO->playerFlags[player] |= PLAYER_ACTIVE;
    SOUND_INFO->playerFlags[player] &= ~2;

    song = gMusicTable[songId];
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
void player_resume(u32 player)
{
    SOUND_INFO->playerFlags[player] |= PLAYER_ACTIVE;
}

/* Sets a player's volume. */
void player_set_volume(u32 player, u32 vol)
{
    SOUND_INFO->volTable[player] = vol * 0x101;

    if (SOUND_INFO->playerFlags[player] & PLAYER_ACTIVE)
    {
        s32 i;

        for (i = 0; i < TRACK_COUNT; i++)
        {
            struct SndTrack *track;

            track = &SOUND_INFO->players[player].tracks[i];
            if ((track->status & TRACK_ACTIVE) && !(track->status & TRACK_KEYED_OFF))
                gTrackClasses[i]->setVolume(track);
        }
    }
}

/* Starts a song on player 0, on the tracks it uses; the other ones go on. */
void song_play(u32 id)
{
    const u16 *song = gSoundTable[id];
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

/* ==========================================================================
 * The queue of commands, and the tick
 * ========================================================================== */

/* Runs the queued sound commands. */
void process_cmd_queue(void)
{
    /* commands are taken from the queue until it is empty */
    while (SOUND_INFO->cmdRead != SOUND_INFO->cmdWrite)
    {
        u32 cmd;

        cmd = SOUND_INFO->cmdQueue[SOUND_INFO->cmdRead];
        SOUND_INFO->cmdRead = (SOUND_INFO->cmdRead + 1) & (SOUND_QUEUE_SIZE - 1);

        /* the top four bits are the kind of command */
        switch (cmd >> 12)
        {
        case SOUND_CMD_PLAYER_START:
            player_start((cmd >> 8) & 0xF, cmd & 0xFF);
            break;
        case SOUND_CMD_PLAYER_STOP:
            player_stop((cmd >> 8) & 0xF);
            break;
        case SOUND_CMD_PLAYER_RESUME:
            player_resume((cmd >> 8) & 0xF);
            break;
        case SOUND_CMD_PLAYER_VOLUME:
            player_set_volume((cmd >> 8) & 0xF, cmd & 0xFF);
            break;
        case SOUND_CMD_SONG_PLAY:
            song_play(cmd & 0xFFF);
            break;
        case SOUND_CMD_SONG_STOP:
            song_stop(cmd & 0xFFF);
            break;
        case SOUND_CMD_STOP_ALL:
            stop_all_tracks();
            break;
        case SOUND_CMD_PLAYER_TICK_LENGTH:
            player_set_tick_length((cmd >> 8) & 0xF, cmd & 0xFF);
            break;
        }
    }
}

/* Queues a sound command. */
u32 cmd_queue_push(u16 cmd)
{
    SOUND_INFO->cmdQueue[SOUND_INFO->cmdWrite] = cmd;
    SOUND_INFO->cmdWrite = (SOUND_INFO->cmdWrite + 1) & (SOUND_QUEUE_SIZE - 1);
    return 0;
}

/* The commands in a track's data. Lower values are notes: the command is the length in ticks (0: the note
 * goes on until the next one) and the next byte the key; bit 7 of the key ties the next command to the
 * note. */
enum TrackCmd
{
    TRACK_CMD_PITCH_LFO = 0xE0, /* depth, frames of a half, delay */
    TRACK_CMD_PITCH_LFO_ON,
    TRACK_CMD_PITCH_LFO_OFF,

    TRACK_CMD_VOL_LFO, /* depth, frames of a half, delay */
    TRACK_CMD_VOL_LFO_ON,
    TRACK_CMD_VOL_LFO_OFF,
    TRACK_CMD_LOOP_BREAK = 0xE8, /* + loop number (0-3); count, offset */
    TRACK_CMD_LOOP = 0xEC,       /* + loop number (0-3); count, offset */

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

/* Steps a track by one frame: the LFOs, then its commands for as many ticks as its tempo gives. */
void track_step(struct SndTrack *track, const struct TrackClass *cls, s32 tickLength)
{
    s32 ticks;
    s32 sum;
    u32 command;
    u32 arg;

    /* the LFOs of the note that sounds */
    if (track->status & TRACK_NOTE_ON)
    {
        if (track->status & TRACK_PITCH_LFO)
            lfo_pitch_step(track, cls);
        if (track->status & TRACK_VOL_LFO)
            lfo_vol_step(track, cls);
    }

    /* the tempo says how many ticks this frame has */
    sum = track->tempoSum + track->tempo;
    ticks = 0;

    while (sum > tickLength)
    {
        ticks++;
        sum -= tickLength;
    }

    track->tempoSum = sum;
    if (ticks == 0)
        return;

next_tick:
    /* the ticks go off what the track waits for; if they do not suffice, it waits on */
    ticks -= track->wait;
    if (ticks < 0)
    {
        track->wait = -ticks;
        return;
    }

check_note:
    /* the note is over, unless it is held; a tied one waits once more before the next command */
    if ((track->status & (TRACK_NOTE_ON | TRACK_HELD)) == TRACK_NOTE_ON)
    {
        track->status &= ~(TRACK_NOTE_ON | TRACK_HELD);
        cls->noteOff(track);

        if (track->status & TRACK_TIED)
        {
            track->wait = track->data[track->pos++];
            goto next_tick;
        }
    }

next_command:
    command = track->data[track->pos++];
    switch (command)
    {
    default:
        /* every other command is a note: how long it lasts, then its key */
        arg = track->data[track->pos++];
        track->key = arg;
        track->key &= 0x7F;

        /* a held note only changes its pitch, else a new one starts */
        if (track->status & TRACK_HELD)
        {
            cls->setPitch(track);
            track->status &= ~TRACK_HELD;
        }
        else
        {
            if (track->status & TRACK_VOL_LFO)
                lfo_vol_reset(track);
            if (track->status & TRACK_PITCH_LFO)
                lfo_pitch_reset(track);

            cls->setPitch(track);
            cls->noteOn(track);
            track->status |= TRACK_NOTE_ON;
        }

        /* length 0: it is held until the next note; bit 7 of the key: with a wait of its own */
        if (command == 0)
        {
            track->status |= TRACK_HELD;

            if (arg & 0x80)
            {
                track->wait = track->data[track->pos++];
                goto next_tick;
            }

            break;
        }

        if (arg & 0x80)
            track->status |= TRACK_TIED;

        track->wait = command;
        goto next_tick;

    /* the LFO of the pitch */
    case TRACK_CMD_PITCH_LFO:
        track->pitchDepth = track->data[track->pos++];
        track->pitchReload = track->data[track->pos++];
        track->pitchDelay = track->data[track->pos++];
        break;

    case TRACK_CMD_PITCH_LFO_ON:
        track->status |= TRACK_PITCH_LFO;
        break;

    case TRACK_CMD_PITCH_LFO_OFF:
        track->status &= ~TRACK_PITCH_LFO;
        break;

    /* the LFO of the volume */
    case TRACK_CMD_VOL_LFO:
        track->volDepth = track->data[track->pos++];
        track->volReload = track->data[track->pos++];
        track->volDelay = track->data[track->pos++];
        break;

    case TRACK_CMD_VOL_LFO_ON:
        track->status |= TRACK_VOL_LFO;
        break;

    case TRACK_CMD_VOL_LFO_OFF:
        track->status &= ~TRACK_VOL_LFO;
        break;

    /* instrument, tempo, volume and place */
    case TRACK_CMD_PROGRAM:
        track->program = track->data[track->pos++];
        break;

    case TRACK_CMD_TEMPO:
        track->tempo = track->data[track->pos++];
        break;

    case TRACK_CMD_VOLUME:
        track->volume = track->data[track->pos++];
        cls->setVolume(track);
        break;

    case TRACK_CMD_PAN:
        track->pan = track->data[track->pos++];
        cls->setPan(track);
        break;

    /* the pitch */
    case TRACK_CMD_FINE:
        track->fine = track->data[track->pos++];
        break;

    case TRACK_CMD_BEND_RANGE:
        track->bendRange = track->data[track->pos++];
        cls->setPitch(track);
        break;

    case TRACK_CMD_BEND:
        track->bend = track->data[track->pos++];
        cls->setPitch(track);
        break;

    /* time and place in the data */
    case TRACK_CMD_WAIT:
        track->wait = track->data[track->pos++];
        goto next_tick;

    case TRACK_CMD_JUMP:
        track->pos += track->data[track->pos++] | (track->data[track->pos++] << 8);
        break;

    /* jumps out of a loop. The passes start again at 0 below the count, so only a count of 0 ever jumps. */
    case TRACK_CMD_LOOP_BREAK:
    case TRACK_CMD_LOOP_BREAK + 1:
    case TRACK_CMD_LOOP_BREAK + 2:
    case TRACK_CMD_LOOP_BREAK + 3:
    {
        s32 count = track->data[track->pos++];
        u32 offset = track->data[track->pos++] | (track->data[track->pos++] << 8);
        s32 passes;

        command &= 3;
        passes = track->loops[command] + 1;
        track->loops[command] = passes;

        if (count < passes)
            track->pos += offset;
        else
            track->loops[command] = 0;

        break;
    }

    /* jumps back to the start of a loop. The passes start again here, too: any count but 0 repeats for ever. */
    case TRACK_CMD_LOOP:
    case TRACK_CMD_LOOP + 1:
    case TRACK_CMD_LOOP + 2:
    case TRACK_CMD_LOOP + 3:
    {
        s32 count = track->data[track->pos++];
        u32 offset = track->data[track->pos++] | (track->data[track->pos++] << 8);
        s32 passes;

        command &= 3;
        passes = track->loops[command] + 1;
        track->loops[command] = passes;

        if (count >= passes)
        {
            track->pos += offset;
            track->loops[command] = 0;
        }

        break;
    }

    case TRACK_CMD_NOTE_OFF:
        goto check_note;

    case TRACK_CMD_END:
        if (track->status & TRACK_NOTE_ON)
            cls->noteOff(track);

        track->status = 0;
        return;
    }

    goto next_command;
}

/* Steps the tracks of all active players. A voice belongs to the first active player that uses its track. */
void players_update(void)
{
    u32 used;
    s32 player;

    /* no track is used yet in this frame */
    used = 0;

    for (player = 0; player < PLAYER_COUNT; player++)
    {
        /* only the active players */
        if (SOUND_INFO->playerFlags[player] & PLAYER_ACTIVE)
        {
            s32 i;

            for (i = 0; i < TRACK_COUNT; i++)
            {
                struct SndTrack *track;

                track = &SOUND_INFO->players[player].tracks[i];

                /* only active tracks are stepped */
                if (track->status & TRACK_ACTIVE)
                {
                    /* a track that an earlier player already uses plays silently */
                    if (used & (1 << i))
                    {
                        track->status |= TRACK_KEYED_OFF;
                        track_step(track, &gTrackClassSilent, SOUND_INFO->tickLength[player]);
                    }
                    else
                    {
                        const struct TrackClass *cls;

                        /* this player takes the voice */
                        used |= 1 << i;
                        cls = gTrackClasses[i];

                        /* a track that was keyed off starts its note again, when it is on */
                        if (track->status & TRACK_KEYED_OFF)
                        {
                            track->status &= ~TRACK_KEYED_OFF;
                            cls->update(track);
                            if (track->status & TRACK_NOTE_ON)
                                cls->noteOn(track);
                        }

                        /* the track moves on by one tick of its player */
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

/* ==========================================================================
 * Requests from the game
 * ========================================================================== */

/* Starts a song on a player. */
u32 queue_player_start(u32 player, u32 song)
{
    return cmd_queue_push((player << 8) | song);
}

/* Stops a player. */
u32 queue_player_stop(u32 player)
{
    return cmd_queue_push((player << 8) | (SOUND_CMD_PLAYER_STOP << 12));
}

/* Lets a stopped player go on. */
u32 queue_player_resume(u32 player)
{
    return cmd_queue_push((player << 8) | (SOUND_CMD_PLAYER_RESUME << 12));
}

/* Sets a player's volume. */
u32 queue_player_volume(s32 player, s32 volume)
{
    return cmd_queue_push((player << 8) | (SOUND_CMD_PLAYER_VOLUME << 12) | volume);
}

/* Starts a song on player 0. */
u32 queue_song_play(u32 id)
{
    return cmd_queue_push(id | (SOUND_CMD_SONG_PLAY << 12));
}

/* Stops a song on player 0. */
u32 queue_song_stop(u32 song)
{
    return cmd_queue_push(song | (SOUND_CMD_SONG_STOP << 12));
}

/* Stops all songs on player 0. */
u32 queue_stop_all(void)
{
    return cmd_queue_push(SOUND_CMD_STOP_ALL << 12);
}

/* Sets the tempo at which a player's tracks tick once a frame. */
u32 queue_player_tick_length(s32 player, s32 level)
{
    return cmd_queue_push((player << 8) | (SOUND_CMD_PLAYER_TICK_LENGTH << 12) | level);
}

/* The players that play something (bit n = player n) */
u32 active_player_mask(void)
{
    u32 mask = 0;
    s32 player;

    for (player = 0; player <= 2; player++)
    {
        if (SOUND_INFO->playerFlags[player] & PLAYER_ACTIVE)
        {
            s32 track;

            for (track = 0; track <= 11; track++)
            {
                if (SOUND_INFO->players[player].tracks[track].status & TRACK_ACTIVE)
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
u32 sound_tracks_of_song(u32 song)
{
    u32 mask = 0;
    struct SoundInfo *si = SOUND_INFO;

    if (si->playerFlags[0] & PLAYER_ACTIVE)
    {
        s32 track = 0;

        do
        {
            si = SOUND_INFO;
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
