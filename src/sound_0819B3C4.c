#include "global.h"

// One track of a player: 0x20 bytes, 12 per player.
struct ByteBit0
{
    u8 bit0 : 1;
    u8 hi : 7;
};

struct SndTrack
{
    u16 status;          // +0x00: bit 0 active, 0x100 pitch LFO on, 0x200/0x400 pitch LFO phase, 0x800 volume LFO on, 0x1000/0x2000 volume LFO phase
    u8 unk2;
    u8 unk3;
    u32 cmdTable;        // +0x04
    u16 unk8;
    u8 unkA;
    u8 key;              // +0x0B
    u8 unkC;
    u8 unkD;             // +0x0D: channel volume (before the volume LFO and the span's volTable)
    u8 unkE;             // +0x0E: pan, signed: >= 0 right of centre, < 0 left of it
    u8 unkF;
    s8 bend;             // +0x10
    s8 fine;             // +0x11
    u8 voice;            // +0x12: index of the voice slot
    u8 span;             // +0x13
    u8 volDepth;         // +0x14
    u8 volReload;        // +0x15
    u8 unk16;
    u8 volCounter;       // +0x17
    u8 pitchDepth;       // +0x18
    u8 pitchReload;      // +0x19
    u8 pitchDelay;       // +0x1A
    u8 pitchCounter;     // +0x1B
    u8 filler1C[4];
};

struct SndPlayer
{
    struct SndTrack tracks[12];
};

// A CGB channel's envelope state (SoundInfo.cgbRec, 12 bytes; cgb_sequencer steps it).
struct CgbChannel
{
    u8 attack;           // +0x00: 0xFF = no attack phase
    u8 decay;            // +0x01
    u8 sustain;          // +0x02
    u8 release;          // +0x03
    u8 volume;           // +0x04: written by cgb_update_volume
    u8 counter;          // +0x05: frames in the current phase
    u8 duty;             // +0x06: written to NRx1 bits 6-7
    u8 phase;            // +0x07: 0 off, 1 attack, 2 decay, 3 sustain, 4 hold, 5 release, 6 fade
    u16 freq;            // +0x08: NRx3/NRx4 value
    u8 env;              // +0x0A: last NRx2 value (cgb_env_level)
    u8 unkB;
};

// Driver state, pointer at 0x03007FF0.
struct SoundInfo
{
    struct SndPlayer players[3];
    u16 cmdQueue[8];     // +0x480
    s16 cmdRead;         // +0x490
    s16 cmdWrite;        // +0x492
    u8 playerFlags[4];   // +0x494
    u16 volTable[6];     // +0x498, indexed by track span * 2
    u32 playerWord[3];   // +0x4A4
    u16 trackSong[12];   // +0x4B0
    struct CgbChannel cgbRec[5]; // +0x4C8
};

// One voice slot, 16 bytes.
struct Voice
{
    u8 flags;            // +0x00
    u8 filler1;
    u16 unk2;            // +0x02
    u32 unk4;            // +0x04
    u8 volLeft;          // +0x08
    u8 volRight;         // +0x09
    u16 pitch;           // +0x0A
    u8 unkC;             // +0x0C
    u8 unkD;
    u8 unkE;
    u8 unkF;
};

// Entry of a tone list: key range and four bytes of data.
struct ToneEntry
{
    u8 keyLo;            // +0x00
    u8 keyHi;            // +0x01
    u16 unk2;            // +0x02
    u8 unk4;
    u8 unk5;
    u8 unk6;
    u8 unk7;
};

// Release handler table entry: callback at +0x14.
struct ReleaseEntry
{
    u8 filler0[0x14];
    void (*callback)(struct SndTrack *);
};

// Release table entry used by the volume update: callback at +8.
struct VolEntry
{
    u8 filler0[8];
    void (*callback)(struct SndTrack *);
};

// Track class: callbacks at +0 and +0x08..+0x18.
struct TrackClass
{
    void (*fn0)(struct SndTrack *);
    u8 filler4[4];
    void (*fn8)(struct SndTrack *);
    void (*fnC)(struct SndTrack *);
    void (*fn10)(struct SndTrack *);
    void (*fn14)(struct SndTrack *);
    void (*fn18)(struct SndTrack *);
};

// Owner of a volume LFO: callback at +8.
struct LfoVolOwner
{
    u8 filler0[8];
    void (*callback)(struct SndTrack *);
};

// Owner of a pitch LFO: callback at +0x10.
struct LfoPitchOwner
{
    u8 filler0[0x10];
    void (*callback)(struct SndTrack *);
};

extern u8 gUnk_03001B50[];
extern const u8 gKeyValueTable[];
extern const u8 gPsgWaveTable[];
extern const u8 gWaveVolumeCodes[];
extern u8 *const gSongTableLo[];
extern u8 *const gSongTableId[];
extern void *const gReleaseTable[];
extern const u16 gPsgFreqTable[];
extern const u16 gToneProgramOffsets[];
extern u8 gUnk_03001B5A[];
extern u8 gTrackClassDefault[];

void track_step(struct SndTrack *tr, struct TrackClass *cls, u32 word);

struct ToneEntry *find_tone(u32 prog, s32 key);
void track_key_off(u32 idx, struct SndTrack *ch);
u32 cgb_env_level(u32 idx);

static inline struct SoundInfo *sound_info(void)
{
    return *(struct SoundInfo **)0x03007FF0;
}

void voice_set_pitch(struct SndTrack *ch);
void voice_set_volume(struct SndTrack *ch);
void process_cmd_queue(void);
void players_update(void);
void cgb_update_all(void);
void cgb_sequencer(u32 ch);
void cgb_wave_step(void);
void cgb_set_freq(struct SndTrack *ch);
void cgb_update_pan(struct SndTrack *ch);
void cgb_update_volume(struct SndTrack *ch);
void psg_wave_load(u32 wave);
void player_start(u32 player, u32 song);

NONMATCH("asm/sound_0819B3C4/sound_voices_mix.s", void sound_voices_mix(void *voices, u32 count, s8 *bufL, s8 *bufR))
{
    u8 *v = voices;
    s32 i;

    for (i = 8; i != 0; i--)
    {
        if (v[0] != 0)
            v[1] = v[0xC];
        v += 0x10;
    }
}
END_NONMATCH

NONMATCH("asm/sound_0819B3C4/sound_driver_init.s", void sound_driver_init(void))
{
    vu16 *snd = (vu16 *)0x04000060;
    vu32 *dma = (vu32 *)0x040000B0;
    vu16 *tm = (vu16 *)0x04000100;
    s32 i;

    snd[0x24 / 2] = 0x80;
    snd[0x28 / 2] = 0x4200;
    snd[0x22 / 2] = 0x8800;
    for (i = 8; i != 0; i--)
    {
        *(vu32 *)(snd + 0x20) = 0;
        *(vu32 *)(snd + 0x22) = 0;
    }
    dma[0x10 / 4] = 0x040000A0;
    dma[0x1C / 4] = 0x040000A4;
    dma[0x14 / 4] = 0xB6000004;
    dma[0x20 / 4] = 0xB6000004;
    tm[1] = 0;
    tm[1] = 0x80;
}
END_NONMATCH

asm(".include \"asm/macros.inc\"\n"
    ".syntax unified\n"
    "\tnon_word_aligned_thumb_func_start sound_dma_flip\n"
    ".include \"asm/sound_0819B3C4/sound_dma_flip.s\"\n"
    "\tfunc_end sound_dma_flip\n"
    ".syntax divided\n\t.thumb\n");

void sound_voices_mix();
NONMATCH("asm/sound_0819B3C4/sound_buffer_kick.s", void sound_buffer_kick(void))
{
    u8 *st = (u8 *)0x030011D8;
    u8 *buf;

    if (st[0] == 0 && st[2] != 0)
    {
        st[0] = 1;
        buf = (u8 *)0x03001600;
    }
    else if (st[1] == 0 && st[2] != 1)
    {
        st[1] = 1;
        buf = (u8 *)0x03001708;
    }
    else
    {
        return;
    }
    sound_voices_mix((void *)0x030011E0, 0x108, buf, buf + 0x210);
}
END_NONMATCH

/* Clears both volume LFO phase bits (0x3000) of the track and restarts its volume counter from the byte at 0x16. */
void lfo_vol_clear_phase(struct SndTrack *ch)
{
    ch->status &= 0xCFFF;
    ch->volCounter = ch->unk16;
}

/* Volume LFO tick, run once per sound frame: counts volCounter down, and each time it reaches zero it
   reloads from volReload and flips the LFO's half-cycle. On the second half (0x2000 set) the owner's
   callback runs; the first half sets bit 0x1000 so lfo_vol_value knows the LFO is on. */
void lfo_vol_step(struct SndTrack *ch, struct LfoVolOwner *owner)
{
    if (ch->volCounter != 0)
    {
        ch->volCounter--;
        return;
    }
    ch->volCounter = ch->volReload;
    if (ch->status & 0x1000)
    {
        ch->status ^= 0x2000;
        owner->callback(ch);
    }
    else
    {
        ch->status |= 0x1000;
    }
}

/* The volume LFO's offset for this frame: 0 while the LFO is off (0x1000 clear), else +volDepth, or
   -volDepth in the second half of its cycle (0x2000 set). */
s32 lfo_vol_value(struct SndTrack *ch)
{
    if (ch->status & 0x1000)
    {
        if (ch->status & 0x2000)
            return -ch->volDepth;
        return ch->volDepth;
    }
    return 0;
}

/* Restarts the track's pitch LFO: clears its phase bits (0x200/0x400 in status) and reloads pitchCounter
 * from pitchDelay, the delay before the LFO starts. */
void lfo_pitch_reset(struct SndTrack *ch)
{
    ch->status &= 0xF9FF;
    ch->pitchCounter = ch->pitchDelay;
}

/* Runs the pitch LFO of a track by one frame: counts pitchCounter down, and when it reaches 0 reloads it.
 * The first reload sets status 0x200; each later one toggles 0x400 and calls the owner's callback. */
void lfo_pitch_step(struct SndTrack *ch, struct LfoPitchOwner *owner)
{
    if (ch->pitchCounter != 0)
    {
        ch->pitchCounter--;
        return;
    }
    ch->pitchCounter = ch->pitchReload;
    if (ch->status & 0x200)
    {
        ch->status ^= 0x400;
        owner->callback(ch);
    }
    else
    {
        ch->status |= 0x200;
    }
}

/* The pitch LFO's current offset in pitch units: +pitchDepth in its first half-cycle (status 0x200), -pitchDepth in the second (0x400), and 0 before the LFO has started. */
s32 lfo_pitch_value(struct SndTrack *ch)
{
    if (ch->status & 0x200)
    {
        if (ch->status & 0x400)
            return -ch->pitchDepth;
        return ch->pitchDepth;
    }
    return 0;
}

/* Writes the track's pitch to its voice's register block: the key (in 8.8) plus the bend (scaled by
   unkF * 2) and the fine tune, plus the pitch LFO when it is on. */
void voice_set_pitch(struct SndTrack *ch)
{
    u32 pitch = ch->key << 8;
    s32 fine;

    pitch = (u16)(pitch + ch->bend * (ch->unkF << 1));
    fine = ch->fine;
    pitch = (u16)(pitch + fine);
    if (ch->status & 0x100)
        pitch = (u16)(pitch + lfo_pitch_value(ch));
    *(u16 *)(gUnk_03001B5A + (ch->voice << 4)) = pitch;
}

/* Starts a note on the track's voice slot: the slot is cleared, then, if the track's program (unkC) has a tone for its key, the pitch is set, the tone's bytes go into the slot and the slot is marked active (0x80). */
void track_note_on(struct SndTrack *ch)
{
    struct Voice *voice = (struct Voice *)(gUnk_03001B50 + (ch->voice << 4));
    struct ToneEntry *tone;

    voice->flags = 0;
    tone = find_tone(ch->unkC, ch->key);
    if (tone != NULL)
    {
        voice_set_pitch(ch);
        voice->unk2 = tone->unk2;
        voice->unkC = tone->unk4;
        voice->unkD = tone->unk5;
        voice->unkE = tone->unk6;
        voice->unkF = tone->unk7;
        voice->unk4 = 0;
        voice->flags = 0x80;
    }
}

/*
 * Sets the voice slot's left and right output levels from the track's volume (unkD, with its volume LFO
 * and the span's volTable entry) and its pan (unkE): the side the pan leans away from keeps 0x7F.
 */
void voice_set_volume(struct SndTrack *ch)
{
    s32 panL;
    s32 panR;
    s32 vol;
    s32 scale;
    s32 left;
    s32 right;
    u8 *base;

    if ((s8)ch->unkE >= 0)
    {
        panL = 0x7F;
        panR = ch->unkE;
    }
    else
    {
        panL = (u8)(0xFF - ch->unkE);
        panR = 0x7F;
    }
    vol = ch->unkD;
    if (ch->status & 0x800)
    {
        vol += lfo_vol_value(ch);
        if (vol < 0)
            vol = 0;
        else if (vol > 0xFF)
            vol = 0xFF;
    }
    vol = (vol * ((sound_info()->volTable[ch->span] >> 8) + 1)) >> 8;
    scale = vol + 1;
    left = (panL * scale) >> 8;
    right = (panR * scale) >> 8;
    base = gUnk_03001B50;
    ((struct Voice *)(base + (ch->voice << 4)))->volLeft = left;
    ((struct Voice *)(gUnk_03001B50 + (ch->voice << 4)))->volRight = right;
}

/* Sets flag 0x40 on the voice slot (struct Voice, 16 bytes each, in gUnk_03001B50) that the track plays on. */
void voice_set_flag_40(struct SndTrack *track)
{
    u8 *base = gUnk_03001B50;
    struct Voice *voice = (struct Voice *)(base + (track->voice << 4));
    voice->flags |= 0x40;
}

/* Refreshes the track's voice slot every frame: writes its pitch (voice_set_pitch), then its volume and pan (voice_set_volume). */
void voice_update(struct SndTrack *ch)
{
    voice_set_pitch(ch);
    voice_set_volume(ch);
}

/* Finds the entry of program's tone list whose key range (keyLo..keyHi) contains key. The list's entries are 8 bytes each; returns NULL if no entry covers the key. */
struct ToneEntry *find_tone(u32 program, s32 key)
{
    u8 *cur = (u8 *)gToneProgramOffsets + gToneProgramOffsets[program];
    u8 *end = (u8 *)gToneProgramOffsets + gToneProgramOffsets[program + 1];

    while (cur != end)
    {
        struct ToneEntry *tone = (struct ToneEntry *)cur;
        if (tone->keyLo <= key && tone->keyHi >= key)
            return tone;
        cur += 8;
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
    *((u8 *)sound_info() + 0x4F8) = 0xFF;
}

u32 pitch_to_psg_freq(u32 pitch)
{
    /* Turns a pitch (high byte: semitone, low byte: fraction) into the GB PSG frequency register value,
       interpolating between the two neighbouring gPsgFreqTable entries. Notes below 0x24 are silent. */
    s32 note = (pitch << 16) >> 24;
    u32 fracMask = 0xFF0000;
    u32 frac;
    u32 lo;
    u32 delta;

    fracMask &= pitch << 16;
    frac = fracMask >> 16;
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

/* Sets the channel's PSG frequency from its pitch: key, bend, fine tune and the pitch LFO when it is on. The result goes to the channel's CgbChannel record. */
void cgb_set_freq(struct SndTrack *ch)
{
    u32 pitch = ch->key << 8;
    u32 freq;
    u8 *chan;
    s32 fine;

    pitch = (u16)(pitch + ch->bend * ch->unkF);
    fine = ch->fine;
    pitch = (u16)(pitch + fine);
    if (ch->status & 0x100)
        pitch = (u16)(pitch + lfo_pitch_value(ch));
    freq = pitch_to_psg_freq(pitch);
    chan = (u8 *)sound_info();
    chan += (ch->voice & 3) * 12;
    *(u16 *)(chan + 0x4D0) = freq;
}

/* Stores the channel's key as a CGB key value (key_to_cgb_value) in the sound info at +0x4F4, as one byte. */
void cgb_set_key_value(struct SndTrack *ch)
{
    u32 keyValue = key_to_cgb_value(ch->key);
    u8 *base = (u8 *)(*(struct SoundInfo **)0x03007FF0);
    u8 byte = keyValue;
    *(u16 *)(base + 0x4F4) = byte;
}

/* Starts the release of the track's CGB channel: sets its envelope phase to 5 (release). */
void cgb_begin_release(struct SndTrack *ch)
{
    u8 *chan = (u8 *)sound_info() + ((ch->voice & 3) * 12);
    chan[0x4CF] = 5;
}

/* Loads the tone for the track's program and key into the track's CGB channel: the envelope
   (attack, decay, sustain, release), the duty, and phase 1 (attack), so the envelope starts over. */
void cgb_load_tone(struct SndTrack *ch)
{
    struct ToneEntry *tone = find_tone(ch->unkC, ch->key);

    if (tone != NULL)
    {
        struct SoundInfo **pp = (struct SoundInfo **)0x03007FF0;
        u32 off = 0x4C8 + ((ch->voice & 3) * 12);
        struct CgbChannel *env = (struct CgbChannel *)((u8 *)*pp + off);

        env->attack = tone->unk4;
        env->decay = tone->unk5;
        env->sustain = tone->unk6;
        env->release = tone->unk7;
        env->duty = tone->unk2;
        env->phase = 1;
    }
}

/* Picks the PSG wave pattern for the track's tone. The wave is reloaded into wave RAM only when it changes, and the channel's wave flag is set. */
void cgb_select_wave(struct SndTrack *ch)
{
    struct ToneEntry *tone = find_tone(ch->unkC, ch->key);

    if (tone != NULL)
    {
        u8 *curWave = (u8 *)sound_info() + 0x4F8;
        if (*curWave != tone->unk2)
        {
            *curWave = tone->unk2;
            psg_wave_load(*((u8 *)sound_info() + 0x4F8));
        }
        *((u8 *)sound_info() + 0x4E7) = 1;
    }
}

// Sets this track's CGB channel in NR51 (the high byte of SOUNDCNT_L): the low nibble
// switches the right output on, the high nibble the left. The channel is voice & 3, and
// a pan above 0x7E also turns the left output on.
void cgb_update_pan(struct SndTrack *ch)
{
    u32 rightBit = (0x1000000u << (ch->voice & 3)) >> 24;
    u32 nr51 = *(vu8 *)(REG_ADDR_SOUNDCNT_L + 1);
    u32 leftBit = rightBit << 4;
    u32 v = nr51 & ~(rightBit | leftBit);
    u32 pan = ch->unkE;

    if (pan <= 0x80)
        v |= rightBit;
    if (pan > 0x7E)
    {
        v |= leftBit;
        v = (u8)v;
    }
    *(vu8 *)(REG_ADDR_SOUNDCNT_L + 1) = v;
}

/* Sets the channel's envelope volume (CgbChannel.volume) from the track's channel volume (unkD),
   scaled by the track span's entry in the volume table. */
void cgb_update_volume(struct SndTrack *ch)
{
    struct SoundInfo *si = sound_info();
    u8 *chan = (u8 *)si + ((ch->voice & 3) * 12);
    s32 scale = (si->volTable[ch->span] >> 8) + 1;
    s32 v = (ch->unkD * scale) >> 12;

    chan[0x4CC] = v;
}

/* Refreshes one track's channel registers after its state changed: pitch, then volume, then pan. */
void cgb_update_track(struct SndTrack *ch)
{
    cgb_set_freq(ch);
    cgb_update_volume(ch);
    cgb_update_pan(ch);
}

/* The current volume (0-15) of a CGB channel's envelope. It starts at the high nibble of the last NRx2
   value (env, struct CgbChannel at +0x4C8 + idx * 12, offset +0x0A) and moves one step every
   `counter / period` frames (counter at +0x05), up when bit 3 is set, down otherwise. A period of 0
   leaves the volume where it started. */
u32 cgb_env_level(u32 idx)
{
    u8 *chan = (u8 *)sound_info() + idx * 12;
    u32 env = chan[0x4D2];
    s32 level = env >> 4;
    s32 period;

    if ((env & 0xF) == 0)
        return level;
    period = env & 7;
    if (env & 8)
    {
        level += chan[0x4CD] / period;
        if (level > 0xF)
            level = 0xF;
    }
    else
    {
        level -= chan[0x4CD] / period;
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

/* sound_info() as a plain lvalue: read where it's used, not before the rest of the expression */
#define SOUND_INFO (*(struct SoundInfo **)0x03007FF0)

/* Steps one CGB channel's volume envelope by one frame, through the phases of its struct
   CgbChannel: attack, decay, sustain, release and fade. Each phase change writes the channel's
   NRx2 envelope register, and the frequency (NRx3/NRx4, restarted with bit 15) and duty (NRx1). */
void cgb_sequencer(u32 channel)
{
    struct CgbFreqRegs freqRegs = gCgbFreqRegTable;
    struct CgbByteRegs envRegs = gCgbEnvelopeRegTable;
    struct CgbByteRegs lenRegs = gCgbLengthRegTable;
    struct CgbChannel *rec = &SOUND_INFO->cgbRec[channel];
    u8 level;
    u32 sustainLevel;
    s32 releaseStep;

    if (rec->env != 0 && rec->counter != 0xFF)
        rec->counter++;
    switch (rec->phase)
    {
    case 0:
        break;
    case 1:
        rec->phase++;
        if (rec->attack == 0xFF)
            goto decay;
        rec->counter = 0;
        *envRegs.reg[channel] = rec->env = ((0xFF - rec->attack) >> 5) | 8;
        *freqRegs.reg[channel] = SOUND_INFO->cgbRec[0].freq | 0x8000;
        if (lenRegs.reg[channel] != NULL)
            *lenRegs.reg[channel] = rec->duty << 6;
        break;
    case 2:
        level = cgb_env_level(channel);
        if (level < rec->volume)
        {
            *freqRegs.reg[channel] = SOUND_INFO->cgbRec[channel].freq;
            break;
        }
    decay:
        rec->counter = 0;
        *envRegs.reg[channel] = rec->env = ((0xFF - rec->decay) >> 5) | (rec->volume << 4);
        *freqRegs.reg[channel] = SOUND_INFO->cgbRec[channel].freq | 0x8000;
        if (lenRegs.reg[channel] != NULL)
            *lenRegs.reg[channel] = rec->duty << 6;
        rec->phase++;
        break;
    case 3:
        level = cgb_env_level(channel);
        sustainLevel = (u32)(rec->volume * rec->sustain) >> 8;
        if (level > sustainLevel)
        {
            *freqRegs.reg[channel] = SOUND_INFO->cgbRec[channel].freq;
            break;
        }
        rec->counter = 0;
        *envRegs.reg[channel] = rec->env = sustainLevel << 4;
        *freqRegs.reg[channel] = SOUND_INFO->cgbRec[channel].freq | 0x8000;
        rec->phase++;
        break;
    case 4:
        *freqRegs.reg[channel] = SOUND_INFO->cgbRec[channel].freq;
        break;
    case 5:
        level = cgb_env_level(channel);
        rec->counter = 0;
        releaseStep = (0xFF - rec->release) >> 5;
        if (releaseStep == 0 || level == 0)
        {
            *envRegs.reg[channel] = 0;
            rec->phase = 0;
            break;
        }
        *envRegs.reg[channel] = rec->env = (level << 4) | releaseStep;
        *freqRegs.reg[channel] = SOUND_INFO->cgbRec[0].freq | 0x8000;
        rec->phase++;
        break;
    case 6:
        level = cgb_env_level(channel);
        if (level != 0)
        {
            *freqRegs.reg[channel] = SOUND_INFO->cgbRec[channel].freq;
        }
        else
        {
            *envRegs.reg[channel] = rec->env = 0;
            rec->phase = 0;
        }
        break;
    }
}

/* Advances the CGB wave channel's one-shot sequence (stage in rec[7]): stage 1 starts the wave with its volume, 2 sets the frequency, 5 silences the channel; then the stage moves on. */
void cgb_wave_step(void)
{
    u8 *rec = (u8 *)sound_info() + 0x4E0;
    u32 next;

    switch (rec[7])
    {
    case 0:
        return;
    case 1:
        *(vu16 *)0x4000074 = *(u16 *)(rec + 8) | 0x8000;
        *(vu16 *)0x4000072 = gWaveVolumeCodes[rec[4] >> 2] << 8;
        next = rec[7] + 1;
        break;
    case 2:
        *(vu16 *)0x4000074 = *(u16 *)(rec + 8);
        return;
    case 5:
    {
        register vu8 *reg asm("r0") = (vu8 *)0x4000073;
        *reg = 0;
        next = 0;
        break;
    }
    default:
        return;
    }
    rec[7] = next;
}

/* One frame of the CGB driver: steps the envelopes of channels 0, 1 and 3 and the wave channel's one-shot sequence, in that order. */
void cgb_update_all(void)
{
    cgb_sequencer(0);
    cgb_sequencer(1);
    cgb_wave_step();
    cgb_sequencer(3);
}

/* Empty callback: a slot in a sound handler table that does nothing. */
void noop_callback_0819C078(void)
{
}

// Starts the sound driver on the given SoundInfo block: publishes it at 0x03007FF0,
// resets the hardware and the command queue, enables player 0 and clears the tracks
// of all three players.
void m4a_sound_init(struct SoundInfo *info)
{
    struct SoundInfo *volatile *sndPtr = (void *)0x03007FF0;
    struct SoundInfo *snd;
    s32 player, track, next;
    u32 off;

    *sndPtr = info;
    sound_hw_init();
    snd = *sndPtr;
    snd->cmdWrite = 0;
    snd->cmdRead = 0;
    (*sndPtr)->playerFlags[0] = 1;
    (*sndPtr)->playerFlags[1] = 0;
    (*sndPtr)->playerFlags[2] = 0;
    (*sndPtr)->playerWord[0] = 0x4B;
    for (player = 0; player <= 2; player = next)
    {
        (*sndPtr)->volTable[player] = 0xFFFF;
        track = 0;
        next = player + 1;
        off = (player * 3) << 7;
        for (; track <= 11; track++)
        {
            ((struct SndTrack *)((u8 *)*sndPtr + off))->status = 0;
            ((struct SndTrack *)((u8 *)*sndPtr + off))->voice = track;
            ((struct SndTrack *)((u8 *)*sndPtr + off))->span = player;
            off += 32;
        }
    }
}

/* Resets a track to its start state: active, reading its commands from cmdTable from the first byte,
 * with default volume and pan and no note bend. */
void track_init(struct SndTrack *ch, u32 cmdTable)
{
    ch->status = 0x83;
    ch->cmdTable = cmdTable;
    ch->unk8 = 0;
    ch->unk2 = 0x78;
    ch->unk3 = 0;
    ch->unkC = 0;
    ch->unkE = 0x7F;
    ch->unkA = 1;
    ch->unkD = 0xC8;
    ch->bend = 0;
    ch->unkF = 2;
    ch->fine = 0;
}

/* Key-off for one track: does nothing if the track is already released (status 0x2). Otherwise, if
 * the track has a voice in use (status 0x80), calls that voice's release handler, then marks it released. */
void track_key_off(u32 idx, struct SndTrack *ch)
{
    if (ch->status & 2)
        return;
    if (ch->status & 0x80)
    {
        ((struct ReleaseEntry *)gReleaseTable[ch->voice])->callback(ch);
    }
    ch->status |= 2;
}

/* Releases every key of sound player `player`: each of its 12 tracks that is sounding gets track_key_off,
 * then the player's bit 0 in playerFlags is cleared (the player is no longer active). */
void player_key_off(u32 player)
{
    s32 idx;
    u32 off;
    struct SndTrack *track;
    struct SoundInfo **infoPtr;

    idx = 0;
    infoPtr = (struct SoundInfo **)0x03007FF0;
    off = player * 0x180;
    track = (struct SndTrack *)((u8 *)*infoPtr + off);
    for (; idx <= 11; idx++, track++)
    {
        if (track->status & 1)
            track_key_off(idx, track);
    }
    sound_info()->playerFlags[player] &= 0xFE;
}

/* Sets sound player `player`'s 32-bit playerWord (SoundInfo +0x4A4), the word track_step reads for that
 * player's tracks. Command opcode 8 sets it; player_start resets it to 0x4B. */
void sound_info_set_4a4(u32 player, u32 value)
{
    sound_info()->playerWord[player] = value;
}

/* Starts song `song` on sound player `player`: silences the player's keys, marks it active (playerFlags bit 0)
 * and clears its bit 1, then reads the song's header: a 12-bit mask of the tracks it uses, followed by one
 * 16-bit offset per used track (from the song's start). Used tracks are initialised from their data, the others
 * are switched off. */
void player_start(u32 player, u32 song)
{
    s32 i;
    struct SndTrack *track;
    u16 trackMask;
    u16 *songWords;
    u8 *songBase;
    struct SoundInfo **infoPtr;

    player_key_off(player);
    sound_info_set_4a4(player, 0x4B);
    infoPtr = (struct SoundInfo **)0x03007FF0;
    (*infoPtr)->playerFlags[player] |= 1;
    (*infoPtr)->playerFlags[player] &= 0xFD;
    songWords = (u16 *)gSongTableLo[song];
    songBase = (u8 *)songWords;
    track = (struct SndTrack *)((u8 *)*infoPtr + player * 0x180);
    trackMask = *songWords;
    songWords++;
    for (i = 11; i >= 0; i--)
    {
        if (trackMask & 1)
        {
            u32 trackData = (u32)(songBase + *songWords);
            songWords++;
            track_init(track, trackData);
        }
        else
        {
            track->status = 0;
        }
        track++;
        trackMask >>= 1;
    }
}

/* Marks sound player `player` as active: sets bit 0 of its playerFlags, which the sound driver checks before it runs the player's tracks. */
void player_enable(u32 player)
{
    sound_info()->playerFlags[player] |= 1;
}

/* Sets player's volume: both channels get vol (the volume table holds vol << 8 | vol). If the player is active, each of its
   12 tracks that is playing and not paused gets its release callback called, so the new volume takes effect. */
void player_set_volume(u32 player, u32 vol)
{
    s32 track;
    struct SndTrack *tr;
    struct SoundInfo **pp;

    sound_info()->volTable[player] = (vol << 8) + vol;
    if (sound_info()->playerFlags[player] & 1)
    {
        track = 0;
        pp = (struct SoundInfo **)0x03007FF0;
        for (; track <= 11; track++)
        {
            tr = &(*pp)->players[player].tracks[track];
            if ((tr->status & 1) && !(tr->status & 2))
                ((struct VolEntry *)gReleaseTable[track])->callback(tr);
        }
    }
}

/* Starts song id. The song's header is a u16 mask of the tracks it uses (bit n = track n), followed by one u16 offset
 * per used track, relative to the song's start. Each track in the mask is initialised from its data and marked as
 * playing this song. */
void song_play(u32 id)
{
    u8 *song;
    u16 *trackOffs;
    u16 trackMask;
    u32 trackData;
    s32 t;
    struct SndTrack *track;

    song = gSongTableId[id];
    trackOffs = (u16 *)song;
    trackMask = *trackOffs;
    trackOffs++;
    track = sound_info()->players[0].tracks;
    for (t = 0; t <= 11; t++, track++, trackMask >>= 1)
    {
        if (trackMask & 1)
        {
            trackData = (u32)(song + *trackOffs);
            trackOffs++;
            track_init(track, trackData);
            sound_info()->trackSong[t] = id;
        }
    }
}

/* Stops every active track of player 0 that plays song `id`: releases its voice (track_key_off) and
   clears the track's active bit. Tracks of other songs are left alone. */
void song_stop(u32 id)
{
    s32 t;
    struct SndTrack *tr;

    for (t = 0, tr = sound_info()->players[0].tracks; t <= 11; t++, tr++)
    {
        if (tr->status & 1)
        {
            if (sound_info()->trackSong[t] == id)
            {
                track_key_off(t, tr);
                tr->status &= 0xFFFE;
            }
        }
    }
}

/* Releases every sounding track of player 0 (song or not), e.g. when all music is cut. */
void stop_all_tracks(void)
{
    s32 trackNo;
    struct SndTrack *track;

    for (trackNo = 0, track = sound_info()->players[0].tracks; trackNo <= 11; trackNo++, track++)
    {
        if (track->status & 1)
        {
            track_key_off(trackNo, track);
            track->status &= 0xFFFE;
        }
    }
}

/* Runs every sound command queued since the last call (the queue is 8 entries
   long). Bits 12-15 of a command are its opcode; bits 8-11 pick a player and
   bits 0-7 are its argument, or bits 0-11 are a song number. */
void process_cmd_queue(void)
{
    u32 cmd;
    u32 opcode;

    while ((*(struct SoundInfo **)0x03007FF0)->cmdRead != (*(struct SoundInfo **)0x03007FF0)->cmdWrite)
    {
        cmd = (*(struct SoundInfo **)0x03007FF0)->cmdQueue[(*(struct SoundInfo **)0x03007FF0)->cmdRead];
        (*(struct SoundInfo **)0x03007FF0)->cmdRead = ((*(struct SoundInfo **)0x03007FF0)->cmdRead + 1) & 7;
        opcode = cmd >> 12;
        switch (opcode)
        {
        case 0:
            player_start((cmd >> 8) & 0xF, cmd & 0xFF);
            break;
        case 1:
            player_key_off((cmd >> 8) & 0xF);
            break;
        case 2:
            player_enable((cmd >> 8) & 0xF);
            break;
        case 9:
            player_set_volume((cmd >> 8) & 0xF, cmd & 0xFF);
            break;
        case 5:
            song_play(cmd & 0xFFF);
            break;
        case 6:
            song_stop(cmd & 0xFFF);
            break;
        case 7:
            stop_all_tracks();
            break;
        case 8:
            sound_info_set_4a4((cmd >> 8) & 0xF, cmd & 0xFF);
            break;
        }
    }
}

/* Appends a command to the sound command ring (8 entries); the sound driver runs it on its next pass. Returns 0. */
u32 cmd_queue_push(u16 cmd)
{
    sound_info()->cmdQueue[sound_info()->cmdWrite] = cmd;
    sound_info()->cmdWrite = (sound_info()->cmdWrite + 1) & 7;
    return 0;
}

void track_step(struct SndTrack *tr, struct TrackClass *cls, u32 word)
{
    s32 ticks;
    s32 acc;
    u32 cmd;
    u32 arg;

    if (tr->status & 0x80)
    {
        if (tr->status & 0x100)
        {
            lfo_pitch_step(tr, (struct LfoPitchOwner *)cls);
        }
        if (tr->status & 0x800)
        {
            lfo_vol_step(tr, (struct LfoVolOwner *)cls);
        }
    }
    acc = tr->unk3 + tr->unk2;
    ticks = 0;
    while (acc > (s32)word)
    {
        ticks++;
        acc -= word;
    }
    tr->unk3 = acc;
    if (ticks == 0)
    {
        return;
    }
next_tick:
    ticks -= tr->unkA;
    if (ticks < 0)
    {
        tr->unkA = -ticks;
    }
    else
    {
    check_note:
        if ((tr->status & 0xC0) == 0x80)
        {
            tr->status &= 0xFF3F;
            cls->fn14(tr);
            if (tr->status & 0x20)
            {
                tr->unkA = ((u8 *)tr->cmdTable)[tr->unk8++];
                goto next_tick;
            }
        }
    next_cmd:
        cmd = ((u8 *)tr->cmdTable)[tr->unk8++];
        switch (cmd)
        {
        default:
            arg = ((u8 *)tr->cmdTable)[tr->unk8++];
            tr->key = arg;
            tr->key = tr->key & 0x7F;
            if (tr->status & 0x40)
            {
                cls->fn10(tr);
                tr->status &= 0xFFBF;
            }
            else
            {
                if (tr->status & 0x800)
                {
                    lfo_vol_clear_phase(tr);
                }
                if (tr->status & 0x100)
                {
                    lfo_pitch_reset(tr);
                }
                cls->fn10(tr);
                cls->fn0(tr);
                tr->status |= 0x80;
            }
            if (cmd == 0)
            {
                tr->status |= 0x40;
                if (arg & 0x80)
                {
                    tr->unkA = ((u8 *)tr->cmdTable)[tr->unk8++];
                    goto next_tick;
                }
                break;
            }
            if (arg & 0x80)
            {
                tr->status |= 0x20;
            }
            tr->unkA = cmd;
            goto next_tick;

        case 0xE0:
            tr->pitchDepth = ((u8 *)tr->cmdTable)[tr->unk8++];
            tr->pitchReload = ((u8 *)tr->cmdTable)[tr->unk8++];
            tr->pitchDelay = ((u8 *)tr->cmdTable)[tr->unk8++];
            break;

        case 0xE1:
            tr->status |= 0x100;
            break;

        case 0xE2:
            tr->status &= 0xFEFF;
            break;

        case 0xE3:
            tr->volDepth = ((u8 *)tr->cmdTable)[tr->unk8++];
            tr->volReload = ((u8 *)tr->cmdTable)[tr->unk8++];
            tr->unk16 = ((u8 *)tr->cmdTable)[tr->unk8++];
            break;

        case 0xE4:
            tr->status |= 0x800;
            break;

        case 0xE5:
            tr->status &= 0xF7FF;
            break;

        case 0xF0:
            tr->unkC = ((u8 *)tr->cmdTable)[tr->unk8++];
            break;

        case 0xF9:
            tr->unk2 = ((u8 *)tr->cmdTable)[tr->unk8++];
            break;

        case 0xF1:
            tr->unkD = ((u8 *)tr->cmdTable)[tr->unk8++];
            cls->fn8(tr);
            break;

        case 0xF2:
            tr->unkE = ((u8 *)tr->cmdTable)[tr->unk8++];
            cls->fnC(tr);
            break;

        case 0xF3:
            tr->fine = ((u8 *)tr->cmdTable)[tr->unk8++];
            break;

        case 0xF4:
            tr->unkF = ((u8 *)tr->cmdTable)[tr->unk8++];
            cls->fn10(tr);
            break;

        case 0xF5:
            tr->bend = ((u8 *)tr->cmdTable)[tr->unk8++];
            cls->fn10(tr);
            break;

        case 0xF6:
            tr->unkA = ((u8 *)tr->cmdTable)[tr->unk8++];
            goto next_tick;

        case 0xF8:
        {
            u32 off = ((u8 *)tr->cmdTable)[tr->unk8++];
            off |= ((u8 *)tr->cmdTable)[tr->unk8++] << 8;
            tr->unk8 += off;
            break;
        }

        case 0xE8:
        case 0xE9:
        case 0xEA:
        case 0xEB:
        {
            s32 count = ((u8 *)tr->cmdTable)[tr->unk8++];
            u32 off = ((u8 *)tr->cmdTable)[tr->unk8++];
            u8 *loops;
            u8 *loop;
            s32 n;

            off |= ((u8 *)tr->cmdTable)[tr->unk8++] << 8;
            cmd &= 3;
            loops = tr->filler1C;
            loop = &loops[cmd];
            n = *loop + 1;
            *loop = n;
            if (count < n)
            {
                tr->unk8 += off;
            }
            else
            {
                *loop = 0;
            }
            break;
        }

        case 0xEC:
        case 0xED:
        case 0xEE:
        case 0xEF:
        {
            s32 count = ((u8 *)tr->cmdTable)[tr->unk8++];
            u32 off = ((u8 *)tr->cmdTable)[tr->unk8++];
            u8 *loops;
            u8 *loop;
            s32 n;

            off |= ((u8 *)tr->cmdTable)[tr->unk8++] << 8;
            cmd &= 3;
            loops = tr->filler1C;
            loop = &loops[cmd];
            n = *loop + 1;
            *loop = n;
            if (count >= n)
            {
                tr->unk8 += off;
                *loop = 0;
            }
            break;
        }

        case 0xF7:
            goto check_note;

        case 0xFF:
            if (tr->status & 0x80)
            {
                cls->fn14(tr);
            }
            tr->status = 0;
            return;
        }
        goto next_cmd;
    }
}

/* Steps every track of every enabled player once per frame (`used` = one bit per track slot).
 * NONMATCH: the loop pre-header computes player * 0x180 before the hoisted copies instead of
 * between them, and `movs r1, #1` comes before the status `ldrh` instead of after it. */
NONMATCH("asm/sound_0819B3C4/players_update.s", void players_update(void))
{
    u32 used;
    s32 player;
    s32 slot;
    s32 offset;
    struct SndTrack *tr;
    struct TrackClass *cls;
    u32 bit;

    used = 0;
    for (player = 0; player < 3; player++)
    {
        if (sound_info()->playerFlags[player] & 1)
        {
            for (slot = 0, offset = player * sizeof(struct SndPlayer); slot < 12; slot++)
            {
                tr = (struct SndTrack *)((u8 *)sound_info() + offset) + slot;
                bit = 1;
                if (tr->status & 1)
                {
                    bit <<= slot;
                    if (used & bit)
                    {
                        tr->status |= 2;
                        track_step(tr, (struct TrackClass *)gTrackClassDefault, sound_info()->playerWord[player]);
                    }
                    else
                    {
                        used |= bit;
                        cls = gReleaseTable[slot];
                        if (tr->status & 2)
                        {
                            tr->status &= 0xFFFD;
                            cls->fn18(tr);
                            if (tr->status & 0x80)
                                cls->fn0(tr);
                        }
                        track_step(tr, cls, sound_info()->playerWord[player]);
                    }
                }
            }
        }
    }
}
END_NONMATCH

/* Runs one frame of the sound driver: queued commands first, then every player's tracks, then the CGB channels. */
void sound_tick(void)
{
    process_cmd_queue();
    players_update();
    cgb_update_all();
}

/* Queues the start command for a sound player: the player number goes in bits 8-15 of the command word and the song in the low byte. Returns 0. */
u32 queue_player_start(u32 player, u32 song)
{
    return cmd_queue_push((player << 8) | song);
}

/* Queues command 0x1000 for a sound player (player number in bits 8-15): the driver keys off that player's tracks. Returns 0. */
u32 queue_player_key_off(u32 player)
{
    return cmd_queue_push((player << 8) | 0x1000);
}

/* Queues the enable-player command (0x2000) for player; the player number goes in bits 8-15 of the command word. */
u32 queue_player_enable(u32 player)
{
    return cmd_queue_push((player << 8) | 0x2000);
}

/* Queues a volume command (opcode 0x9000) for a sound player: the player number goes in bits 8-15. */
u32 queue_player_volume(u32 player, u32 volume)
{
    u32 cmd;
    register s16 opcode asm("r2");

    cmd = player << 8;
    opcode = 0x9000;
    return cmd_queue_push(cmd | opcode | volume);
}

/* Queues a song-play command (opcode 5 in the top four bits, read by process_cmd_queue) for song id. */
u32 queue_song_play(u32 id)
{
    return cmd_queue_push(id | 0x5000);
}

/* Queues the song-stop command (0x6000) for the song id, which goes in the low bits of the command word. */
u32 queue_song_stop(u32 song)
{
    return cmd_queue_push(song | 0x6000);
}

/* Queues the stop-all command (0x7000), which silences every sound player. Returns 0. */
u32 queue_stop_all(void)
{
    return cmd_queue_push(0x7000);
}

/* Queues command 8 (0x8000) for a player: the sound driver stores level (its low byte) as that player's level. */
u32 queue_player_word(u32 player, u32 level)
{
    u32 cmd = player << 8;

    {
        register s16 op asm("r2") = 0x8000;

        cmd |= op;
    }
    cmd |= level;
    return cmd_queue_push(cmd);
}

/* Bitmask of the players (bit n = player n) that have a playing track: the player's
   flag bit 0 is set and one of its 12 tracks has its active bit (status bit 0) set. */
u32 active_player_mask(void)
{
    u32 mask = 0;
    s32 player;
    s32 track;

    for (player = 0; player <= 2; player++)
    {
        if (sound_info()->playerFlags[player] & 1)
        {
            track = 0;
            if (sound_info()->players[player].tracks[track].status & 1)
            {
                mask |= 1 << player;
            }
            else
            {
            again:
                if (++track > 11)
                    continue;
                if (!(sound_info()->players[player].tracks[track].status & 1))
                    goto again;
                mask |= 1 << player;
            }
        }
    }
    return mask;
}

/* Returns a bitmask of player 0's tracks (bit n = track n) that are playing `song`. The scan
 * stops at the first active track on a different song, so the mask only counts the tracks before
 * it. Returns 0 when player 0 isn't active. */
u32 sub_0819CB90(u32 song)
{
    u32 mask = 0;
    struct SoundInfo *si = sound_info();
    if (si->playerFlags[0] & 1)
    {
        s32 track = 0;
        do
        {
            si = sound_info();
            if (si->players[0].tracks[track].status & 1)
            {
                if (si->trackSong[track] != song)
                    break;
                mask |= 1 << track;
            }
        } while (++track < 12);
    }
    return mask;
}
