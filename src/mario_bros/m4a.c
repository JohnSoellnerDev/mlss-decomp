/* agbcc: --old -mthumb-interwork */
/* The C part of Nintendo's sound driver ("MusicPlayer2000"): songs and players, fades, the settings of the
   mixer, the Game Boy channels and the rare commands of the songs. The assembly part is m4a_1.s.

   Like all of Nintendo's libraries it was compiled with an older compiler than the game. */

#include "mario_bros/m4a.h"
#include "agb/libagbsyscall.h"

struct SoundInfo gSoundInfo;
void *gMPlayJumpTable[MPLAY_FUNCTIONS];
struct CgbChannel gCgbChannels[4];
u8 gMPlayMemAccArea[MEMACC_AREA_SIZE];

u32 midi_key_to_freq(struct WaveData *wave, u8 key, u8 fineAdjust);
void m4a_unused(void);
void mplay_continue(struct MusicPlayer *player);
void mplay_fade_out(struct MusicPlayer *player, u16 interval);
void mplay_extender(struct CgbChannel *cgbChannels);

void call_copy_jump_table(void);
void call_unlink_channel(void *channel);
void call_clear_64_bytes(void *p);
void sound_init(struct SoundInfo *info);
void sample_freq_set(u32 freq);
void sound_clear(void);

void mplay_open(struct MusicPlayer *player, struct MusicTrack *tracks, u8 trackCount);
void mplay_start(struct MusicPlayer *player, struct SongHeader *song);
void fade_out_body(struct MusicPlayer *player);
void track_volume_pitch_set(struct MusicPlayer *player, struct MusicTrack *track);
u32 midi_key_to_cgb_freq(u8 channel, u8 key, u8 fineAdjust);
void cgb_osc_off(u8 channel);
void cgb_mod_volume(struct CgbChannel *channel);
void cgb_sound(void);

void clear_mod_m(struct MusicTrack *track);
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
void m4a_dummy(void);

/* ==========================================================================
 * Key frequencies, and the frame of the driver
 * ========================================================================== */

/* Rate of a sample at a key; fineAdjust is the way to the next key in 1/256. */
u32 midi_key_to_freq(struct WaveData *wave, u8 key, u8 fineAdjust)
{
    u32 freq, nextFreq;
    u32 fraction = fineAdjust << 24;

    if (key > 178)
    {
        key = 178;
        fraction = 255 << 24;
    }

    freq = gScaleTable[key];
    freq = gFreqTable[freq & 0xF] >> (freq >> 4);
    nextFreq = gScaleTable[key + 1];
    nextFreq = gFreqTable[nextFreq & 0xF] >> (nextFreq >> 4);
    return umul_high(wave->freq, freq + umul_high(nextFreq - freq, fraction));
}

void m4a_unused(void) {}

void mplay_continue(struct MusicPlayer *player)
{
    if (player->ident == SOUND_IDENT)
    {
        player->ident++;
        player->status &= ~PLAYER_PAUSED;
        player->ident = SOUND_IDENT;
    }
}

void mplay_fade_out(struct MusicPlayer *player, u16 interval)
{
    if (player->ident == SOUND_IDENT)
    {
        player->ident++;
        player->fadeCounter = interval;
        player->fadeInterval = interval;
        player->fadeVolume = FADE_VOLUME_MAX;
        player->ident = SOUND_IDENT;
    }
}

void m4a_sound_init(void)
{
    s32 i;

    cpu_set((void *)((s32)sound_main_ram & ~1), gSoundMainRam, CPU_SET_32BIT | (SOUND_MAIN_RAM_SIZE / 4));
    sound_init(&gSoundInfo);
    mplay_extender(gCgbChannels);
    m4a_sound_mode(SOUND_MODE_BIAS_9_BITS | SOUND_MODE_FREQ_10512 | (15 << SOUND_MODE_VOLUME_SHIFT) |
                   (6 << SOUND_MODE_CHANNELS_SHIFT));

    for (i = 0; i < NUM_MUSIC_PLAYERS; i++)
    {
        struct MusicPlayer *player = gMPlayTable[i].player;

        mplay_open(player, gMPlayTable[i].tracks, gMPlayTable[i].trackCount);
        player->checksPriority = gMPlayTable[i].checksPriority;
        player->memAccArea = gMPlayMemAccArea;
    }
}

void m4a_sound_main(void)
{
    sound_main();
}

/* ==========================================================================
 * Starting, stopping and fading songs
 * ========================================================================== */

void m4a_song_start(u16 song)
{
    const struct MusicPlayerEntry *players = gMPlayTable;
    const struct Song *songs = gSongTable;
    const struct Song *entry = &songs[song];
    const struct MusicPlayerEntry *player = &players[entry->player];

    mplay_start(player->player, entry->header);
}

/* Nothing happens when the song plays already. */
void m4a_song_start_or_change(u16 song)
{
    const struct MusicPlayerEntry *players = gMPlayTable;
    const struct Song *songs = gSongTable;
    const struct Song *entry = &songs[song];
    const struct MusicPlayerEntry *player = &players[entry->player];

    if (player->player->song != entry->header)
        mplay_start(player->player, entry->header);
    else if ((player->player->status & PLAYER_TRACKS) == 0 || (player->player->status & PLAYER_PAUSED))
        mplay_start(player->player, entry->header);
}

/* The same, but a song that was stopped in the middle goes on. */
void m4a_song_start_or_continue(u16 song)
{
    const struct MusicPlayerEntry *players = gMPlayTable;
    const struct Song *songs = gSongTable;
    const struct Song *entry = &songs[song];
    const struct MusicPlayerEntry *player = &players[entry->player];

    if (player->player->song != entry->header)
        mplay_start(player->player, entry->header);
    else if ((player->player->status & PLAYER_TRACKS) == 0)
        mplay_start(player->player, entry->header);
    else if (player->player->status & PLAYER_PAUSED)
        mplay_continue(player->player);
}

void m4a_song_stop(u16 song)
{
    const struct MusicPlayerEntry *players = gMPlayTable;
    const struct Song *songs = gSongTable;
    const struct Song *entry = &songs[song];
    const struct MusicPlayerEntry *player = &players[entry->player];

    if (player->player->song == entry->header)
        m4a_mplay_stop(player->player);
}

void m4a_song_continue(u16 song)
{
    const struct MusicPlayerEntry *players = gMPlayTable;
    const struct Song *songs = gSongTable;
    const struct Song *entry = &songs[song];
    const struct MusicPlayerEntry *player = &players[entry->player];

    if (player->player->song == entry->header)
        mplay_continue(player->player);
}

void m4a_mplay_all_stop(void)
{
    s32 i;

    for (i = 0; i < NUM_MUSIC_PLAYERS; i++)
        m4a_mplay_stop(gMPlayTable[i].player);
}

void m4a_mplay_continue(struct MusicPlayer *player)
{
    mplay_continue(player);
}

void m4a_mplay_all_continue(void)
{
    s32 i;

    for (i = 0; i < NUM_MUSIC_PLAYERS; i++)
        mplay_continue(gMPlayTable[i].player);
}

void m4a_mplay_fade_out(struct MusicPlayer *player, u16 interval)
{
    mplay_fade_out(player, interval);
}

void m4a_mplay_fade_out_temporarily(struct MusicPlayer *player, u16 interval)
{
    if (player->ident == SOUND_IDENT)
    {
        player->ident++;
        player->fadeCounter = interval;
        player->fadeInterval = interval;
        player->fadeVolume = FADE_VOLUME_MAX | FADE_TEMPORARY;
        player->ident = SOUND_IDENT;
    }
}

void m4a_mplay_fade_in(struct MusicPlayer *player, u16 interval)
{
    if (player->ident == SOUND_IDENT)
    {
        player->ident++;
        player->fadeCounter = interval;
        player->fadeInterval = interval;
        player->fadeVolume = 0 | FADE_IN;
        player->status &= ~PLAYER_PAUSED;
        player->ident = SOUND_IDENT;
    }
}

/* Sets the tracks up before their first frame, so that the ..._control functions have an effect on them. */
void m4a_mplay_immediate_init(struct MusicPlayer *player)
{
    s32 left = player->trackCount;
    struct MusicTrack *track = player->tracks;

    while (left > 0)
    {
        if (track->flags & TRACK_ON)
        {
            if (track->flags & TRACK_START)
            {
                call_clear_64_bytes(track);
                track->flags = TRACK_ON;
                track->bendRange = 2;
                track->volumeX = 64;
                track->lfoSpeed = 22;
                track->tone.type = 1;
            }
        }

        left--;
        track++;
    }
}

/* ==========================================================================
 * Setting up the driver and its channels
 * ========================================================================== */

/* Adds the Game Boy channels and the rare commands to the driver. */
void mplay_extender(struct CgbChannel *cgbChannels)
{
    struct SoundInfo *info;
    u32 ident;

    /* the four Game Boy sound channels are set to a known start */
    REG_SOUNDCNT_X = SOUND_MASTER_ENABLE | SOUND_CGB_ALL;
    REG_SOUNDCNT_L = 0;
    REG_NR12 = CGB_ENVELOPE_UP;
    REG_NR22 = CGB_ENVELOPE_UP;
    REG_NR42 = CGB_ENVELOPE_UP;
    REG_NR14 = CGB_START;
    REG_NR24 = CGB_START;
    REG_NR44 = CGB_START;
    REG_NR30 = 0;
    REG_NR50 = 0x77;

    /* the driver is extended once, and only when it is set up */
    info = SOUND_INFO;
    ident = info->ident;
    if (ident != SOUND_IDENT)
        return;

    info->ident++;
    gMPlayJumpTable[MPLAY_PLY_MEMACC] = ply_memacc;
    gMPlayJumpTable[MPLAY_PLY_LFOS] = ply_lfos;
    gMPlayJumpTable[MPLAY_PLY_MOD] = ply_mod;
    gMPlayJumpTable[MPLAY_PLY_XCMD] = ply_xcmd;
    gMPlayJumpTable[MPLAY_PLY_ENDTIE] = ply_endtie;

    /* the new routines go into the driver's jump table */
    gMPlayJumpTable[MPLAY_SAMPLE_FREQ_SET] = sample_freq_set;
    gMPlayJumpTable[MPLAY_TRACK_STOP] = track_stop;
    gMPlayJumpTable[MPLAY_FADE_OUT_BODY] = fade_out_body;
    gMPlayJumpTable[MPLAY_TRACK_VOLUME_PITCH_SET] = track_volume_pitch_set;

    /* the Game Boy channels are hooked into the driver */
    info->cgbChannels = cgbChannels;
    info->cgbSound = cgb_sound;
    info->cgbOscOff = cgb_osc_off;
    info->midiKeyToCgbFreq = midi_key_to_cgb_freq;
    info->maxLines = MAX_LINES;

    /* the four Game Boy channels get their types and sides */
    CpuFill32(0, cgbChannels, sizeof(struct CgbChannel) * 4);
    cgbChannels[0].type = 1;
    cgbChannels[0].panMask = 0x11;
    cgbChannels[1].type = 2;
    cgbChannels[1].panMask = 0x22;

    cgbChannels[2].type = 3;
    cgbChannels[2].panMask = 0x44;
    cgbChannels[3].type = 4;
    cgbChannels[3].panMask = 0x88;
    info->ident = ident;
}

void call_copy_jump_table(void)
{
    SystemCall(0x2A);
}

void call_unlink_channel(void *channel)
{
    void **unlink = &gMPlayJumpTable[MPLAY_UNLINK_CHANNEL];

    ((void (*)(void *))*unlink)(channel);
}

void call_clear_64_bytes(void *p)
{
    void **clear = &gMPlayJumpTable[MPLAY_CLEAR_64_BYTES];

    ((void (*)(void *))*clear)(p);
}

/* Sets up the sound driver and its hardware. Its memory is cleared, and it is marked as ready when
 * everything is in place. */
void sound_init(struct SoundInfo *info)
{
    /* not ready until the end of the set-up */
    info->ident = 0;

    /* a repeating transfer from before is reset */
    if (REG_DMA1CNT & (DMA_REPEAT << 16))
        REG_DMA1CNT = ((DMA_ENABLE | DMA_32BIT | DMA_DEST_FIXED) << 16) | 4;
    if (REG_DMA2CNT & (DMA_REPEAT << 16))
        REG_DMA2CNT = ((DMA_ENABLE | DMA_32BIT | DMA_DEST_FIXED) << 16) | 4;

    /* the two DMA channels are set for the sound FIFOs */
    REG_DMA1CNT_H = DMA_32BIT;
    REG_DMA2CNT_H = DMA_32BIT;
    REG_SOUNDCNT_X = SOUND_MASTER_ENABLE | SOUND_CGB_ALL;
    REG_SOUNDCNT_H = SOUND_FIFO_B_RESET | SOUND_FIFO_B_LEFT | SOUND_FIFO_A_RESET | SOUND_FIFO_A_RIGHT |
                     SOUND_FIFO_FULL_VOLUME | SOUND_CGB_FULL_VOLUME;
    REG_SOUNDBIAS_H = (REG_SOUNDBIAS_H & 0x3F) | 0x40;

    /* the sound buffers go to the DMA channels */
    REG_DMA1SAD = (u32)info->pcmBuffer[0];
    REG_DMA1DAD = REG_ADDR_FIFO_A;
    REG_DMA2SAD = (u32)info->pcmBuffer[1];
    REG_DMA2DAD = REG_ADDR_FIFO_B;
    SOUND_INFO = info;
    CpuFill32(0, info, sizeof(struct SoundInfo));

    /* eight mixer channels, at master volume 15 */
    info->channelCount = 8;
    info->masterVolume = 15;
    info->plyNote = ply_note;
    info->cgbSound = m4a_dummy;
    info->cgbOscOff = (void (*)(u8))m4a_dummy;
    info->midiKeyToCgbFreq = (u32 (*)(u8, u8, u8))m4a_dummy;
    info->extVolPit = m4a_dummy;

    /* the jump table is copied, then the output rate is set */
    copy_jump_table(gMPlayJumpTable);
    info->jumpTable = gMPlayJumpTable;
    sample_freq_set(SOUND_MODE_FREQ_13379);
    info->ident = SOUND_IDENT;
}

/* Rate of the mixer: a number of samples that fits exactly into a frame. */
void sample_freq_set(u32 freq)
{
    struct SoundInfo *info = SOUND_INFO;

    freq = (freq & SOUND_MODE_FREQ) >> SOUND_MODE_FREQ_SHIFT;
    info->freq = freq;
    info->samplesPerFrame = gPcmSamplesPerVBlankTable[freq - 1];
    info->dmaPeriod = PCM_BUFFER_SIZE / info->samplesPerFrame;
    info->pcmFreq = (597275 * info->samplesPerFrame + 5000) / 10000; /* 59.7275 frames in a second */
    info->divFreq = (0x1000000 / info->pcmFreq + 1) >> 1;

    REG_TM0CNT_H = 0;
    REG_TM0CNT_L = -(280896 / info->samplesPerFrame); /* cycles in a frame */
    m4a_sound_vsync_on();

    while (REG_VCOUNT_L == 159)
        ;
    while (REG_VCOUNT_L != 159)
        ;

    REG_TM0CNT_H = TIMER_ENABLE;
}

/* ==========================================================================
 * Sound modes and the output on and off
 * ========================================================================== */

/* Changes the sound mode. Only the parts of the mode that are set change: reverb, channel count, volume,
 * bias or output rate. */
void m4a_sound_mode(u32 mode)
{
    struct SoundInfo *info = SOUND_INFO;
    u32 part;

    /* only a driver that is ready takes the change */
    if (info->ident != SOUND_IDENT)
        return;

    info->ident++;
    part = mode & (SOUND_MODE_REVERB_SET | SOUND_MODE_REVERB);
    if (part)
        info->reverb = part & SOUND_MODE_REVERB;

    /* a new number of channels: the channels are cleared */
    part = mode & SOUND_MODE_CHANNELS;
    if (part)
    {
        struct SoundChannel *channel;

        info->channelCount = part >> SOUND_MODE_CHANNELS_SHIFT;
        part = MIXER_CHANNELS;
        channel = &info->channels[0];

        while (part != 0)
        {
            channel->status = 0;
            part--;
            channel++;
        }
    }

    /* the master volume */
    part = mode & SOUND_MODE_VOLUME;
    if (part)
        info->masterVolume = part >> SOUND_MODE_VOLUME_SHIFT;

    /* the sound bias, from the mode */
    part = mode & SOUND_MODE_BIAS;
    if (part)
    {
        part = (part & 0x300000) >> 14;
        REG_SOUNDBIAS_H = (REG_SOUNDBIAS_H & 0x3F) | part;
    }

    /* a new output rate: the output stops while it changes */
    part = mode & SOUND_MODE_FREQ;
    if (part)
    {
        m4a_sound_vsync_off();
        sample_freq_set(part);
    }

    info->ident = SOUND_IDENT;
}

/* Clears the sound driver's channels: the mixer channels, and the Game Boy channels with their
 * oscillators, are switched off. */
void sound_clear(void)
{
    struct SoundInfo *info = SOUND_INFO;
    s32 i;
    struct SoundChannel *channel;

    /* only a ready driver is cleared */
    if (info->ident != SOUND_IDENT)
        return;

    info->ident++;
    i = MIXER_CHANNELS;
    channel = &info->channels[0];

    while (i > 0)
    {
        channel->status = 0;
        i--;
        channel++;
    }

    /* the Game Boy channels are switched off too, each oscillator with them */
    channel = (struct SoundChannel *)info->cgbChannels; /* a CgbChannel starts in the same way */
    if (channel)
    {
        i = 1;
        while (i <= 4)
        {
            info->cgbOscOff(i);
            channel->status = 0;
            i++;
            channel++;
        }
    }

    info->ident = SOUND_IDENT;
}

/* Stops the DMA to the output and clears the buffer; until ..._vsync_on the driver does nothing. */
void m4a_sound_vsync_off(void)
{
    struct SoundInfo *info = SOUND_INFO;

    if (info->ident >= SOUND_IDENT && info->ident <= SOUND_IDENT + 1)
    {
        info->ident += SOUND_IDENT_OFF;
        if (REG_DMA1CNT & (DMA_REPEAT << 16))
            REG_DMA1CNT = ((DMA_ENABLE | DMA_32BIT | DMA_DEST_FIXED) << 16) | 4;
        if (REG_DMA2CNT & (DMA_REPEAT << 16))
            REG_DMA2CNT = ((DMA_ENABLE | DMA_32BIT | DMA_DEST_FIXED) << 16) | 4;

        REG_DMA1CNT_H = DMA_32BIT;
        REG_DMA2CNT_H = DMA_32BIT;
        CpuFill32(0, info->pcmBuffer, sizeof(info->pcmBuffer));
    }
}

void m4a_sound_vsync_on(void)
{
    struct SoundInfo *info = SOUND_INFO;
    u32 ident = info->ident;

    if (ident == SOUND_IDENT)
        return;

    REG_DMA1CNT_H = DMA_ENABLE | DMA_START_SPECIAL | DMA_32BIT | DMA_REPEAT;
    REG_DMA2CNT_H = DMA_ENABLE | DMA_START_SPECIAL | DMA_32BIT | DMA_REPEAT;
    info->dmaCounter = 0;
    info->ident = ident - SOUND_IDENT_OFF;
}

/* ==========================================================================
 * Music players: opening, starting and fading
 * ========================================================================== */

/* Sets a player up and puts it in front of the driver's list. */
void mplay_open(struct MusicPlayer *player, struct MusicTrack *tracks, u8 trackCount)
{
    struct SoundInfo *info;

    if (trackCount == 0)
        return;
    if (trackCount > PLAYER_MAX_TRACKS)
        trackCount = PLAYER_MAX_TRACKS;

    info = SOUND_INFO;
    if (info->ident != SOUND_IDENT)
        return;

    /* the driver is locked while its list changes, and unlocked at the end */
    info->ident++;
    call_clear_64_bytes(player);
    player->tracks = tracks;
    player->trackCount = trackCount;
    player->status = PLAYER_PAUSED;

    /* each track starts without flags */
    while (trackCount != 0)
    {
        tracks->flags = 0;
        trackCount--;
        tracks++;
    }

    /* the player is put in front of the players already in the list */
    if (info->mplayMain)
    {
        player->nextMain = info->mplayMain;
        player->nextPlayer = info->firstPlayer;
        info->mplayMain = NULL;
    }

    info->firstPlayer = player;
    info->mplayMain = mplay_main;
    info->ident = SOUND_IDENT;
    player->ident = SOUND_IDENT;
}

/* Starts a song on a music player, if the player is free or the song has at least the priority of the one
 * playing. Every track starts at the beginning of the song. */
void mplay_start(struct MusicPlayer *player, struct SongHeader *song)
{
    u8 checksPriority;

    /* a player that is being changed is left alone */
    if (player->ident != SOUND_IDENT)
        return;

    /* the priority is only checked when the player asks for it */
    checksPriority = player->checksPriority;
    if (!checksPriority ||
        ((!player->song || !(player->tracks[0].flags & TRACK_START)) &&
         ((player->status & PLAYER_TRACKS) == 0 || (player->status & PLAYER_PAUSED))) ||
        player->priority <= song->priority)
    {
        struct MusicTrack *track;
        s32 i;

        player->ident++;
        player->status = 0;
        player->song = song;
        player->tones = song->tones;
        player->priority = song->priority;

        /* the song starts at its beginning: clock and tempo are reset */
        player->clock = 0;
        player->tempoSong = 150;
        player->tempo = 150;
        player->tempoScale = 0x100;
        player->tempoCounter = 0;
        player->fadeInterval = 0;

        /* every track of the song is set to its first command */
        i = 0;
        track = player->tracks;

        while (i < song->trackCount && i < player->trackCount)
        {
            track_stop(player, track);
            track->flags = TRACK_ON | TRACK_START;
            track->channel = NULL;
            track->command = song->tracks[i];
            i++;
            track++;
        }

        /* the player's other tracks are stopped */
        while (i < player->trackCount)
        {
            track_stop(player, track);
            track->flags = 0;
            i++;
            track++;
        }

        /* the song may set the sound mode itself */
        if (song->reverb & SOUND_MODE_REVERB_SET)
            m4a_sound_mode(song->reverb);

        player->ident = SOUND_IDENT;
    }
}

void m4a_mplay_stop(struct MusicPlayer *player)
{
    s32 left;
    struct MusicTrack *track;

    if (player->ident != SOUND_IDENT)
        return;

    player->ident++;
    player->status |= PLAYER_PAUSED;
    left = player->trackCount;
    track = player->tracks;

    while (left > 0)
    {
        track_stop(player, track);
        left--;
        track++;
    }

    player->ident = SOUND_IDENT;
}

/* One frame of a fade. */
void fade_out_body(struct MusicPlayer *player)
{
    s32 left;
    struct MusicTrack *track;
    u16 interval = player->fadeInterval;

    /* no fade going on: nothing to do */
    if (interval == 0)
        return;

    /* the fade takes a step once per interval */
    if (--player->fadeCounter != 0)
        return;

    player->fadeCounter = interval;

    /* a fade in: the volume goes up until it is full */
    if (player->fadeVolume & FADE_IN)
    {
        if ((player->fadeVolume += 4 << FADE_VOLUME_SHIFT) >= FADE_VOLUME_MAX)
        {
            player->fadeVolume = FADE_VOLUME_MAX;
            player->fadeInterval = 0;
        }
    }
    else if ((s16)(player->fadeVolume -= 4 << FADE_VOLUME_SHIFT) <= 0)
    {
        /* the fade out is over: the tracks stop */
        left = player->trackCount;
        track = player->tracks;

        while (left > 0)
        {
            track_stop(player, track);
            if (!(player->fadeVolume & FADE_TEMPORARY))
                track->flags = 0;

            left--;
            track++;
        }

        /* a temporary fade only pauses the song */
        if (player->fadeVolume & FADE_TEMPORARY)
            player->status |= PLAYER_PAUSED;
        else
            player->status = PLAYER_PAUSED;

        player->fadeInterval = 0;
        return;
    }

    /* the volume of every track that plays follows the fade */
    left = player->trackCount;
    track = player->tracks;

    while (left > 0)
    {
        if (track->flags & TRACK_ON)
        {
            track->volumeX = player->fadeVolume >> 2;
            track->flags |= TRACK_VOLUME_CHANGED;
        }

        left--;
        track++;
    }
}

/* ==========================================================================
 * Game Boy channels: volume, pitch and sound
 * ========================================================================== */

/* Puts together what the song, the game and the vibrato want of volume, side and pitch. */
void track_volume_pitch_set(struct MusicPlayer *player, struct MusicTrack *track)
{
    if (track->flags & TRACK_VOLUME_SET)
    {
        /* the volume: the track's volume times the volume the game sets */
        s32 volume = (u32)(track->volume * track->volumeX) >> 5;
        s32 pan;

        if (track->modType == MOD_VOLUME)
            volume = (u32)(volume * (track->modValue + 128)) >> 7;

        /* the side: the song's pan, moved by the game, and a pan modulation */
        pan = 2 * track->pan + track->panX;
        if (track->modType == MOD_PAN)
            pan += track->modValue;

        if (pan < -128)
            pan = -128;
        else if (pan > 127)
            pan = 127;

        track->volumeRight = (u32)(volume * (pan + 128)) >> 8;
        track->volumeLeft = (u32)(volume * (127 - pan)) >> 8;
    }

    if (track->flags & TRACK_PITCH_SET)
    {
        s32 bend = track->bend * track->bendRange;
        s32 pitch =
            (track->tune + bend) * 4 + (track->keyShift << 8) + (track->keyShiftX << 8) + track->pitchX;

        /* vibrato adds to the pitch */
        if (track->modType == MOD_VIBRATO)
            pitch += 16 * track->modValue;
        track->midiKey = pitch >> 8;
        track->pitch = pitch;
    }

    track->flags &= ~(TRACK_PITCH_SET | TRACK_VOLUME_SET);
}

/* Value for the frequency register; channel 4: the rate of the noise. */
u32 midi_key_to_cgb_freq(u8 channel, u8 key, u8 fineAdjust)
{
    s32 freq, nextFreq;

    if (channel == 4)
    {
        /* the lowest keys all use the first noise rate */
        if (key <= 20)
        {
            key = 0;
        }
        else
        {
            key -= 21;
            if (key > 59)
                key = 59;
        }

        return gNoiseTable[key];
    }

    /* below the scale: the lowest tone, without fine adjustment */
    if (key <= 35)
    {
        fineAdjust = 0;
        key = 0;
    }
    else
    {
        key -= 36;
        if (key > 130)
        {
            key = 130;
            fineAdjust = 255;
        }
    }

    /* the frequency of this key and of the next one, from the tables */
    freq = gCgbScaleTable[key];
    freq = gCgbFreqTable[freq & 0xF] >> (freq >> 4);
    nextFreq = gCgbScaleTable[key + 1];
    nextFreq = gCgbFreqTable[nextFreq & 0xF] >> (nextFreq >> 4);
    return freq + ((fineAdjust * (nextFreq - freq)) >> 8) + 2048;
}

void cgb_osc_off(u8 channel)
{
    switch (channel)
    {
    case 1:
        REG_NR12 = CGB_ENVELOPE_UP;
        REG_NR14 = CGB_START;
        break;

    case 2:
        REG_NR22 = CGB_ENVELOPE_UP;
        REG_NR24 = CGB_START;
        break;

    case 3:
        REG_NR30 = 0;
        break;

    default:
        REG_NR42 = CGB_ENVELOPE_UP;
        REG_NR44 = CGB_START;
        break;
    }
}

/* Whether a channel is clearly louder on one side; then it sounds only there, as the hardware cannot do it
 * otherwise. */
static inline int cgb_pan(struct CgbChannel *channel)
{
    u32 right = channel->rightVolume;
    u32 left = channel->leftVolume;

    right = (u8)right;
    left = (u8)left;
    if (right >= left)
    {
        if (right / 2 >= left)
        {
            channel->pan = 0x0F;
            return TRUE;
        }
    }
    else
    {
        if (left / 2 >= right)
        {
            channel->pan = 0xF0;
            return TRUE;
        }
    }

    return FALSE;
}

/* Side, loudest volume and held volume of a Game Boy channel from the volumes on both sides. */
void cgb_mod_volume(struct CgbChannel *channel)
{
    if (!cgb_pan(channel))
    {
        channel->pan = 0xFF;
        channel->envelopeGoal = (u32)(channel->rightVolume + channel->leftVolume) >> 4;
    }
    else
    {
        channel->envelopeGoal = (u32)(channel->rightVolume + channel->leftVolume) >> 4;
        if (channel->envelopeGoal > 15)
            channel->envelopeGoal = 15;
    }

    channel->sustainGoal = (channel->envelopeGoal * channel->sustain + 15) >> 4;
    channel->pan &= channel->panMask;
}

/* One frame of the Game Boy channels: steps their envelopes and writes what changed into the registers.
   The hardware's own envelope runs 64 times a second and starts anew with every write, so the driver follows
   it with a counter: 60 steps in a second and a second step in every fifteenth frame.
   (The labels are places in the middle of a phase, where another phase continues.) */
void cgb_sound(void)
{
    s32 number;
    struct CgbChannel *channel;

    s32 stepsLeft; // 0: a second step follows
    struct SoundInfo *info = SOUND_INFO;
    vu8 *nrx0, *nrx1, *nrx2, *nrx3, *nrx4;
    s32 envelope; // low half of NRx2: direction and speed

    /* the envelope counter runs through its 15 frames */
    if (info->envelopeFrame)
        info->envelopeFrame--;
    else
        info->envelopeFrame = 14;

    /* each of the four channels, in turn */
    for (number = 1, channel = info->cgbChannels; number <= 4; number++, channel++)
    {
        /* a channel that is off is skipped */
        if (!(channel->status & CHANNEL_ON))
            continue;

        /* the registers of this channel; number 3 is the wave channel */
        switch (number)
        {
        case 1:
            nrx0 = &REG_NR10;
            nrx1 = &REG_NR11;
            nrx2 = &REG_NR12;
            nrx3 = &REG_NR13;
            nrx4 = &REG_NR14;
            break;

        case 2:
            nrx0 = &REG_NR10 + 1; /* not there */
            nrx1 = &REG_NR21;
            nrx2 = &REG_NR22;
            nrx3 = &REG_NR23;
            nrx4 = &REG_NR24;
            break;

        case 3:
            nrx0 = &REG_NR30;
            nrx1 = &REG_NR31;
            nrx2 = &REG_NR32;
            nrx3 = &REG_NR33;
            nrx4 = &REG_NR34;
            break;

        default:
            nrx0 = &REG_NR30 + 1; /* not there */
            nrx1 = &REG_NR41;
            nrx2 = &REG_NR42;
            nrx3 = &REG_NR43;
            nrx4 = &REG_NR44;
            break;
        }

        /* the envelope is read back from its register */
        stepsLeft = info->envelopeFrame;
        envelope = *nrx2;

        /* a new note starts: its envelope begins with the attack */
        if (channel->status & CHANNEL_START)
        {
            if (!(channel->status & CHANNEL_STOP))
            {
                channel->status = CHANNEL_ENVELOPE_ATTACK;
                channel->changed = CGB_PITCH_CHANGED | CGB_VOLUME_CHANGED;
                cgb_mod_volume(channel);

                /* what a start writes depends on the channel */
                switch (number)
                {
                case 1:
                    *nrx0 = channel->sweep;

                    /* fall through */

                case 2:
                    *nrx1 = ((u32)channel->wave << 6) + channel->length;
                    goto set_attack;

                case 3:
                    if (channel->wave != channel->curWave)
                    {
                        *nrx0 = 0x40; /* off: only then the wave RAM can be written */
                        REG_WAVE_RAM0 = channel->wave[0];
                        REG_WAVE_RAM1 = channel->wave[1];
                        REG_WAVE_RAM2 = channel->wave[2];
                        REG_WAVE_RAM3 = channel->wave[3];
                        channel->curWave = channel->wave;
                    }

                    *nrx0 = 0;
                    *nrx1 = channel->length;

                    if (channel->length)
                        channel->control = 0xC0;
                    else
                        channel->control = 0x80;

                    break;

                default:
                    *nrx1 = channel->length;
                    *nrx3 = (u32)channel->wave << 3;

                set_attack:
                    envelope = channel->attack + CGB_ENVELOPE_UP;

                    if (channel->length)
                        channel->control = 0x40;
                    else
                        channel->control = 0;

                    break;
                }

                /* with no attack the decay starts at once */
                if (!(channel->envelopeCounter = channel->attack))
                    goto start_decay;

                channel->envelopeVolume = 0;
                goto step_done;
            }

            goto turn_off;
        }
        else if (channel->status & CHANNEL_ECHO)
        {
            if ((s8)--channel->echoLength <= 0)
            {
            turn_off:
                cgb_osc_off(number);
                channel->status = 0;
                goto channel_done;
            }

            goto envelope_done;
        }
        else if ((channel->status & CHANNEL_STOP) && (channel->status & CHANNEL_ENVELOPE))
        {
            channel->status &= ~CHANNEL_ENVELOPE;
            if (!(channel->envelopeCounter = channel->release))
                goto start_echo;

            channel->changed |= CGB_VOLUME_CHANGED;
            if (number != 3)
                envelope = channel->release;

            goto step_done;
        }
        else
        {
        next_step:
            /* a step of the envelope: it moves on when its counter runs out */
            if (channel->envelopeCounter == 0)
            {
                if (number == 3)
                    channel->changed |= CGB_VOLUME_CHANGED;

                cgb_mod_volume(channel);

                /* release: the volume falls; at zero the note ends in an echo */
                if ((channel->status & CHANNEL_ENVELOPE) == CHANNEL_ENVELOPE_RELEASE)
                {
                    if ((s8)--channel->envelopeVolume <= 0)
                    {
                    start_echo:
                        channel->envelopeVolume = ((channel->envelopeGoal * channel->echoVolume) + 0xFF) >> 8;
                        if (!channel->envelopeVolume)
                            goto turn_off;

                        channel->status |= CHANNEL_ECHO;
                        channel->changed |= CGB_VOLUME_CHANGED;
                        if (number != 3)
                            envelope = CGB_ENVELOPE_UP;

                        goto envelope_done;
                    }

                    channel->envelopeCounter = channel->release;
                }
                else if ((channel->status & CHANNEL_ENVELOPE) == CHANNEL_ENVELOPE_SUSTAIN)
                {
                hold_sustain:
                    channel->envelopeVolume = channel->sustainGoal;
                    channel->envelopeCounter = 7;
                }
                else if ((channel->status & CHANNEL_ENVELOPE) == CHANNEL_ENVELOPE_DECAY)
                {
                    if ((s8)--channel->envelopeVolume <= (s8)channel->sustainGoal)
                    {
                    start_sustain:
                        if (channel->sustain == 0)
                        {
                            channel->status &= ~CHANNEL_ENVELOPE;
                            goto start_echo;
                        }

                        channel->status--;
                        channel->changed |= CGB_VOLUME_CHANGED;
                        if (number != 3)
                            envelope = CGB_ENVELOPE_UP;

                        goto hold_sustain;
                    }

                    channel->envelopeCounter = channel->decay;
                }
                else
                {
                    /* attack: the volume rises to its goal */
                    if (++channel->envelopeVolume >= channel->envelopeGoal)
                    {
                    start_decay:
                        channel->status--;
                        if (!(channel->envelopeCounter = channel->decay))
                            goto start_sustain;

                        channel->changed |= CGB_VOLUME_CHANGED;
                        channel->envelopeVolume = channel->envelopeGoal;
                        if (number != 3)
                            envelope = channel->decay;
                    }
                    else
                    {
                        channel->envelopeCounter = channel->attack;
                    }
                }
            }
        }

    step_done:
        /* the envelope counter counts this frame */
        channel->envelopeCounter--;

        if (stepsLeft == 0)
        {
            stepsLeft--;
            goto next_step;
        }

    envelope_done:
        /* the pitch; at the lower output rates its last bits would only be heard as a hum */
        if (channel->changed & CGB_PITCH_CHANGED)
        {
            if (number < 4 && (channel->type & TONE_FIXED))
            {
                int bias = REG_SOUNDBIAS_H;

                if (bias < 0x40)
                    channel->frequency.value = (channel->frequency.value + 2) & 0x7FC;
                else if (bias < 0x80)
                    channel->frequency.value = (channel->frequency.value + 1) & 0x7FE;
            }

            if (number != 4)
                *nrx3 = channel->frequency.value;
            else
                *nrx3 = (*nrx3 & 0x08) | channel->frequency.value;

            *nrx4 = channel->control = (channel->control & 0xC0) + channel->frequency.bytes[1];
        }

        /* the volume and the pan are written when they changed */
        if (channel->changed & CGB_VOLUME_CHANGED)
        {
            REG_NR51 = (REG_NR51 & ~channel->panMask) | channel->pan;

            if (number == 3)
            {
                *nrx2 = gCgb3Vol[channel->envelopeVolume];

                if (channel->control & 0x80)
                {
                    *nrx0 = 0x80;
                    *nrx4 = channel->control;
                    channel->control &= 0x7F;
                }
            }
            else
            {
                envelope &= 0xF;
                *nrx2 = (channel->envelopeVolume << 4) + envelope;
                *nrx4 = channel->control | 0x80;
                if (number == 1 && !(*nrx0 & 0x08))
                    *nrx4 = channel->control | 0x80;
            }
        }

    channel_done:
        /* the change flags are cleared for the next frame */
        channel->changed = 0;
    }
}

/* ==========================================================================
 * Controls of the tempo, volume, pitch and pan
 * ========================================================================== */

/* tempo: 0x100 is that of the song. */
void m4a_mplay_tempo_control(struct MusicPlayer *player, u16 tempo)
{
    if (player->ident == SOUND_IDENT)
    {
        player->ident++;
        player->tempoScale = tempo;
        player->tempo = (player->tempoSong * player->tempoScale) >> 8;
        player->ident = SOUND_IDENT;
    }
}

/* volume: 0x100 is that of the song. */
void m4a_mplay_volume_control(struct MusicPlayer *player, u16 tracks, u16 volume)
{
    s32 left;
    u32 bit;
    struct MusicTrack *track;

    /* the player is locked while its tracks change, like the driver */
    if (player->ident != SOUND_IDENT)
        return;

    player->ident++;
    left = player->trackCount;
    track = player->tracks;
    bit = 1;

    while (left > 0)
    {
        /* only the tracks whose bit is set get the new volume */
        if (tracks & bit)
        {
            /* and only a track that is on */
            if (track->flags & TRACK_ON)
            {
                track->volumeX = volume / 4;
                track->flags |= TRACK_VOLUME_CHANGED;
            }
        }

        left--;
        track++;
        bit <<= 1;
    }

    player->ident = SOUND_IDENT;
}

/* pitch: 0x100 is a half tone. */
void m4a_mplay_pitch_control(struct MusicPlayer *player, u16 tracks, s16 pitch)
{
    s32 left;
    u32 bit;
    struct MusicTrack *track;

    /* the player is locked while its tracks change, like the driver */
    if (player->ident != SOUND_IDENT)
        return;

    player->ident++;
    left = player->trackCount;
    track = player->tracks;
    bit = 1;

    while (left > 0)
    {
        /* only the tracks whose bit is set get the new pitch */
        if (tracks & bit)
        {
            if (track->flags & TRACK_ON)
            {
                /* the pitch goes in two parts: whole half tones, and the exact value */
                track->keyShiftX = pitch >> 8;
                track->pitchX = pitch;
                track->flags |= TRACK_PITCH_CHANGED;
            }
        }

        left--;
        track++;
        bit <<= 1;
    }

    player->ident = SOUND_IDENT;
}

/* Sets the pan of the tracks that are in the mask and are playing. The pan is a value from left to right. */
void m4a_mplay_panpot_control(struct MusicPlayer *player, u16 tracks, s8 pan)
{
    s32 left;
    u32 bit;
    struct MusicTrack *track;

    /* a player that is being changed is left alone */
    if (player->ident != SOUND_IDENT)
        return;

    player->ident++;
    left = player->trackCount;
    track = player->tracks;
    bit = 1;

    while (left > 0)
    {
        /* only the tracks in the mask */
        if (tracks & bit)
        {
            if (track->flags & TRACK_ON)
            {
                track->panX = pan;
                track->flags |= TRACK_VOLUME_CHANGED;
            }
        }

        left--;
        track++;
        bit <<= 1;
    }

    player->ident = SOUND_IDENT;
}

void clear_mod_m(struct MusicTrack *track)
{
    track->lfoPhase = 0;
    track->modValue = 0;

    if (track->modType == MOD_VIBRATO)
        track->flags |= TRACK_PITCH_CHANGED;
    else
        track->flags |= TRACK_VOLUME_CHANGED;
}

/* Sets the depth of the modulation (vibrato) of the tracks in the mask. A depth of zero clears the
 * modulation of a track. */
void m4a_mplay_mod_depth_set(struct MusicPlayer *player, u16 tracks, u8 depth)
{
    s32 left;
    u32 bit;
    struct MusicTrack *track;

    if (player->ident != SOUND_IDENT)
        return;

    player->ident++;
    left = player->trackCount;
    track = player->tracks;
    bit = 1;

    while (left > 0)
    {
        /* only the tracks in the mask */
        if (tracks & bit)
        {
            if (track->flags & TRACK_ON)
            {
                track->modDepth = depth;

                /* no depth: the modulation of the track is cleared */
                if (!track->modDepth)
                    clear_mod_m(track);
            }
        }

        left--;
        track++;
        bit <<= 1;
    }

    player->ident = SOUND_IDENT;
}

/* Sets the speed of the vibrato's LFO for the tracks in the mask. A speed of zero clears the modulation of
 * a track. */
void m4a_mplay_lfo_speed_set(struct MusicPlayer *player, u16 tracks, u8 speed)
{
    s32 left;
    u32 bit;
    struct MusicTrack *track;

    if (player->ident != SOUND_IDENT)
        return;

    player->ident++;
    left = player->trackCount;
    track = player->tracks;
    bit = 1;

    while (left > 0)
    {
        /* only the tracks in the mask */
        if (tracks & bit)
        {
            if (track->flags & TRACK_ON)
            {
                track->lfoSpeed = speed;

                /* no speed: the modulation of the track is cleared */
                if (!track->lfoSpeed)
                    clear_mod_m(track);
            }
        }

        left--;
        track++;
        bit <<= 1;
    }

    player->ident = SOUND_IDENT;
}

/* ==========================================================================
 * Song commands
 * ========================================================================== */

/* Song command: changes one of the player's bytes, or compares it and jumps. Followed by the operation, the
   number of the byte and a value; a comparison also by the place to go to. */
void ply_memacc(struct MusicPlayer *player, struct MusicTrack *track)
{
    u32 op;
    u8 *byte;
    u8 value;

    /* the operation, the byte and the value come from the song */
    op = *track->command;
    track->command++;
    byte = player->memAccArea + *track->command;
    track->command++;
    value = *track->command;
    track->command++;

    switch (op)
    {
    /* set, add and subtract: the byte changes */
    case MEMACC_SET:
        *byte = value;
        return;

    case MEMACC_ADD:
        *byte += value;
        return;

    case MEMACC_SUB:
        *byte -= value;
        return;

    case MEMACC_SET_BYTE:
        *byte = player->memAccArea[value];
        return;

    case MEMACC_ADD_BYTE:
        *byte += player->memAccArea[value];
        return;

    case MEMACC_SUB_BYTE:
        *byte -= player->memAccArea[value];
        return;

    /* comparisons: equal, not equal, greater and so on; when true the song jumps */
    case MEMACC_EQUAL:
        if (*byte == value)
            goto jump;
        else
            goto no_jump;

    case MEMACC_NOT_EQUAL:
        if (*byte != value)
            goto jump;
        else
            goto no_jump;

    case MEMACC_GREATER:
        if (*byte > value)
            goto jump;
        else
            goto no_jump;

    case MEMACC_GREATER_EQUAL:
        if (*byte >= value)
            goto jump;
        else
            goto no_jump;

    case MEMACC_LESS_EQUAL:
        if (*byte <= value)
            goto jump;
        else
            goto no_jump;

    case MEMACC_LESS:
        if (*byte < value)
            goto jump;
        else
            goto no_jump;

    /* the same comparisons, with another byte of the player */
    case MEMACC_EQUAL_BYTE:
        if (*byte == player->memAccArea[value])
            goto jump;
        else
            goto no_jump;

    case MEMACC_NOT_EQUAL_BYTE:
        if (*byte != player->memAccArea[value])
            goto jump;
        else
            goto no_jump;

    case MEMACC_GREATER_BYTE:
        if (*byte > player->memAccArea[value])
            goto jump;
        else
            goto no_jump;

    case MEMACC_GREATER_EQUAL_BYTE:
        if (*byte >= player->memAccArea[value])
            goto jump;
        else
            goto no_jump;

    case MEMACC_LESS_EQUAL_BYTE:
        if (*byte <= player->memAccArea[value])
            goto jump;
        else
            goto no_jump;

    case MEMACC_LESS_BYTE:
        if (*byte < player->memAccArea[value])
            goto jump;
        else
            goto no_jump;

    default:
        return;
    }

jump:
    /* the jump goes to the place the song gives */
    (*(PlyFunc *)&gMPlayJumpTable[MPLAY_PLY_GOTO])(player, track);
    return;
no_jump:
    /* no jump: the song skips the place it would go to */
    track->command += 4;
}

/* Song command: one of the rare commands, whose number follows. */
void ply_xcmd(struct MusicPlayer *player, struct MusicTrack *track)
{
    u32 command = *track->command;

    track->command++;
    gXcmdTable[command](player, track);
}

/* a command that does not exist: ends the track */
void ply_xxx(struct MusicPlayer *player, struct MusicTrack *track)
{
    ((PlyFunc)gMPlayJumpTable[MPLAY_PLY_FINE])(player, track);
}

/* The ply_x... commands set the parts of the track's instrument. */
void ply_xwave(struct MusicPlayer *player, struct MusicTrack *track)
{
    union
    {
        struct WaveData *data;
        u8 byte[4];
    } wave;

    wave.byte[0] = track->command[0];
    wave.byte[1] = track->command[1];
    wave.byte[2] = track->command[2];
    wave.byte[3] = track->command[3];
    track->tone.wave = wave.data;
    track->command += 4;
}

void ply_xtype(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->tone.type = *track->command;
    track->command++;
}

void ply_xatta(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->tone.attack = *track->command;
    track->command++;
}

void ply_xdeca(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->tone.decay = *track->command;
    track->command++;
}

void ply_xsust(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->tone.sustain = *track->command;
    track->command++;
}

void ply_xrele(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->tone.release = *track->command;
    track->command++;
}

void ply_xiecv(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->echoVolume = *track->command;
    track->command++;
}

void ply_xiecl(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->echoLength = *track->command;
    track->command++;
}

void ply_xleng(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->tone.length = *track->command;
    track->command++;
}

void ply_xswee(struct MusicPlayer *player, struct MusicTrack *track)
{
    track->tone.panSweep = *track->command;
    track->command++;
}

void m4a_dummy(void) {}
