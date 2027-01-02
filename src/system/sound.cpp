/* Music and sound effects as the game uses them: players, volume and fades, on top of the sound driver. */

#include "global.h"
#include "sound/mixer.h"
#include "sound/sound_driver.h"
#include "struct/sys.h"
#include "system/hardware.h"
#include "system/main.h"
#include "system/sound.h"

/* It has a fixed place in EWRAM, behind the copies of the I/O registers. */
#define gSoundInfo (*(SoundInfo *)(EWRAM_START + 0x480))

#define NORMAL_TICK_LENGTH 0x4B00

/* One step of a fade: true while it is still running. */
static bool fade_step(u16 *value, u8 *count, s16 speed, u16 target, u8 period)
{
    if (++*count == period)
    {
        *value = target;
        return false;
    }

    s32 v = *value;
    v += speed;

    if (speed > 0)
    {
        if (v > target)
            v = target;
    }
    else if (speed < 0)
    {
        if (v < target)
            v = target;
    }

    *value = v;
    return true;
}

static void set_vcount_mode(u32 mode, u32 line);

void sound_init(void)
{
    gSys.soundVol = FULL_VOLUME << 8;
    gSys.musicVol[0] = FULL_VOLUME << 8;
    gSys.musicVol[1] = FULL_VOLUME << 8;
    gSys.musicTickLength[0] = NORMAL_TICK_LENGTH;
    gSys.musicTickLength[1] = NORMAL_TICK_LENGTH;

    sound_driver_init();
    sound_players_init(&gSoundInfo);
    gSys.vcountMode = 3;
    set_vcount_mode(0, 100);
}

/* Mode 1 turns the VCOUNT interrupt on at a scanline (it flips the sound buffers there), 0 turns it off. */
static void set_vcount_mode(u32 mode, u32 line)
{
    if (mode != gSys.vcountMode || (mode == 1 && gSys.vcountMode == 1 && line != gSys.vcountLine))
    {
        /* the two DMA channels are stopped first */
        DmaStop(1);
        DmaStop(2);

        /* the old interrupt is switched off */
        if (gSys.vcountMode == 1)
        {
            REG_IME = 0;
            REG_BUF_DISPSTAT &= ~DISPSTAT_VCOUNT_IRQ;
            REG_IE &= ~IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
        }

        gSys.vcountMode = mode;

        /* mode 1: the interrupt is set up at the new line, with the flip handler */
        if (mode == 1)
        {
            set_irq_callback(IRQ_SLOT_VCOUNT, sound_flip_buffer);
            REG_IME = 0;
            REG_BUF_DISPSTAT &= DISPSTAT_CONTROL_MASK;

            u32 dispstat = (line << DISPSTAT_VCOUNT_SHIFT) | DISPSTAT_VCOUNT_IRQ;
            REG_BUF_DISPSTAT = dispstat | REG_BUF_DISPSTAT;
            REG_IE |= IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = mode;
            gSys.vcountLine = line;
        }
    }

    gSys.soundOn = 1;
}

/* Steps the fades of the volumes and tempos by one frame. Music that has faded out is stopped. */
void sound_step_fades(void)
{
    /* the volume of the sound effects slides one step */
    if (gSys.soundVolRamping)
    {
        gSys.soundVolRamping = fade_step(&gSys.soundVol, &gSys.soundVolCount, gSys.soundVolStep,
                                         gSys.soundVolTarget, gSys.soundVolPeriod);
        queue_player_volume(0, gSys.soundVol >> 8);
    }

    /* music 0: its volume slides; when it is silent at the end, the music stops */
    if (gSys.music0VolRamping)
    {
        gSys.music0VolRamping = fade_step(&gSys.musicVol[0], &gSys.musicVolCount[0], gSys.musicVolStep[0],
                                          gSys.musicVolTarget[0], gSys.musicVolPeriod[0]);
        queue_player_volume(1, gSys.musicVol[0] >> 8);
        gSys.musicSavedVol[0] = gSys.musicVol[0];

        if (!gSys.music0VolRamping && gSys.musicSavedVol[0] == 0)
            music_stop(0);
    }

    /* music 1: the same */
    if (gSys.music1VolRamping)
    {
        gSys.music1VolRamping = fade_step(&gSys.musicVol[1], &gSys.musicVolCount[1], gSys.musicVolStep[1],
                                          gSys.musicVolTarget[1], gSys.musicVolPeriod[1]);
        queue_player_volume(2, gSys.musicVol[1] >> 8);
        gSys.musicSavedVol[1] = gSys.musicVol[1];

        if (!gSys.music1VolRamping && gSys.musicSavedVol[1] == 0)
            music_stop(1);
    }

    /* the speed of music 0 slides too */
    if (gSys.music0TickRamping)
    {
        gSys.music0TickRamping =
            fade_step(&gSys.musicTickLength[0], &gSys.musicTickCount[0], gSys.musicTickStep[0],
                      gSys.musicTickTarget[0], gSys.musicTickPeriod[0]);
        queue_player_tick_length(1, gSys.musicTickLength[0] >> 8);
    }

    /* and the speed of music 1 */
    if (gSys.music1TickRamping)
    {
        gSys.music1TickRamping =
            fade_step(&gSys.musicTickLength[1], &gSys.musicTickCount[1], gSys.musicTickStep[1],
                      gSys.musicTickTarget[1], gSys.musicTickPeriod[1]);
        queue_player_tick_length(2, gSys.musicTickLength[1] >> 8);
    }
}

void sound_turn_off(void)
{
    for (s32 i = 0; i < 2; i++)
        queue_player_stop(i); /* BUG: the players of the music are 1 and 2 */

    queue_stop_all();
    sound_dma_reset();
    gSys.soundOn = 0;
}

/* REG_DMAxCNT of sound_dma_reset: what stays of the sound DMA's settings, and the short DMA of 4 words */
#define SOUND_DMA_KEPT  ((DMA_IRQ_ENABLE | DMA_SRC_MASK) << 16)
#define SOUND_DMA_SHORT (((DMA_ENABLE | DMA_32BIT | DMA_DEST_FIXED) << 16) | 4)

/* Stops the sample timer and the two sound DMAs, the way the SDK does it: first a short DMA without
   repetition, then off. */
void sound_dma_reset(void)
{
    REG_TM0CNT_H &= ~TIMER_ENABLE;
    REG_SOUNDCNT_H = SOUND_FIFO_B_FULL_VOLUME | 0x80; /* bit 7 does nothing */
    REG_DMA1CNT = (REG_DMA1CNT & SOUND_DMA_KEPT) | SOUND_DMA_SHORT;
    DMA_WAIT_NOPS();

    REG_DMA1CNT &= ~((u32)DMA_ENABLE << 16);
    REG_DMA2CNT = (REG_DMA2CNT & SOUND_DMA_KEPT) | SOUND_DMA_SHORT;
    DMA_WAIT_NOPS();
    REG_DMA2CNT &= ~((u32)DMA_ENABLE << 16);
}

void sound_flip_buffer(void)
{
    if (gSys.soundOn)
        sound_dma_flip();
}

void sound_update(void)
{
    if (gSys.soundOn)
    {
        sound_tick();
        sound_buffer_kick();
    }
}

/* Plays a song on music player 0 or 1, unless it plays already; song 0 stops the music. volume -1: the volume
   it had before. */
void music_play(u32 slot, u32 song, s32 volume)
{
    if (song == 0)
    {
        music_stop(slot);
    }
    else if (music_is_playing(slot) == 0 || gSys.musicSong[slot] != song)
    {
        queue_player_start(slot + 1, song);

        if (volume == -1)
        {
            u16 lastVolume = gSys.musicSavedVol[slot];

            if (lastVolume == 0)
                music_set_volume(slot, FULL_VOLUME, 0);
            else
                gSys.musicVol[slot] = lastVolume;
        }
        else
        {
            music_set_volume(slot, volume, 0);
        }

        gSys.musicTickLength[slot] = NORMAL_TICK_LENGTH;
    }

    gSys.musicSong[slot] = song;
}

/* Sets the volume of a music player, over a number of frames (0: at once). */
void music_set_volume(u32 slot, u8 level, u8 frames)
{
    if (frames == 0)
    {
        gSys.musicVol[slot] = gSys.musicSavedVol[slot] = level << 8;
        queue_player_volume(slot + 1, level);
    }
    else
    {
        u16 target = level << 8;

        gSys.musicVolTarget[slot] = target;
        gSys.musicVolPeriod[slot] = frames;
        gSys.musicVolCount[slot] = 0;
        gSys.musicVolStep[slot] = (target - gSys.musicVol[slot]) / frames;

        if (slot == 0)
            gSys.music0VolRamping = 1;
        else
            gSys.music1VolRamping = 1;
    }
}

/* Sets the tempo at which a music player's tracks tick once a frame (a larger one makes it slower), over a
   number of frames (0: at once). */
void music_set_tick_length(u32 slot, u8 level, u8 period)
{
    if (period == 0)
    {
        gSys.musicTickLength[slot] = level << 8;
        queue_player_tick_length(slot + 1, level);
    }
    else
    {
        u16 target = level << 8;

        gSys.musicTickTarget[slot] = target;
        gSys.musicTickPeriod[slot] = period;
        gSys.musicTickCount[slot] = 0;

        /* BUG: musicTickLength is shifted already */
        gSys.musicTickStep[slot] = (target - (gSys.musicTickLength[slot] << 8)) / period;

        if (slot == 0)
            gSys.music0TickRamping = 1;
        else
            gSys.music1TickRamping = 1;
    }
}

/* Lets a stopped music player go on; volume -1: at the volume it had. */
void music_resume(u32 slot, u32 volume, u8 frames)
{
    queue_player_resume(slot + 1);

    if (volume == -1)
    {
        volume = gSys.musicSavedVol[slot] >> 8;
        if (volume == 0)
            volume = FULL_VOLUME;
    }

    music_set_volume(slot, volume, frames);
}

void music_stop(u32 slot)
{
    queue_player_stop(slot + 1);
    gSys.musicVol[slot] = 0;
}

u32 music_current_song(u32 slot)
{
    return gSys.musicSong[slot];
}

bool music_is_playing(u32 slot)
{
    s32 mask = active_player_mask();
    u32 playing = (mask >> (slot + 1)) & 1;

    return playing;
}

/* Sets the volume of the sound effects, over a number of frames (0: at once). */
void sound_set_volume(u8 level, u8 period)
{
    if (period == 0)
    {
        gSys.soundVol = level << 8;
        queue_player_volume(0, level);
    }
    else
    {
        u16 target = level << 8;

        gSys.soundVolTarget = target;
        gSys.soundVolPeriod = period;
        gSys.soundVolCount = 0;
        gSys.soundVolRamping = 1;
        gSys.soundVolStep = (target - gSys.soundVol * 256) / period; /* BUG: soundVol is shifted already */
    }
}

/* Plays a sound effect. volume -1: at the volume set before. */
void play_sound(u32 id, s32 volume)
{
    queue_song_play(id);
    if (volume == -1 && gSys.soundVol != 0)
        return;

    if (gSys.soundVol == 0)
        volume = FULL_VOLUME;
    sound_set_volume(volume, 0);
}

void sound_stop_song(u32 song)
{
    queue_song_stop(song);
}

void sound_stop_all(void)
{
    queue_stop_all();
}

u8 sound_is_playing(u32 song)
{
    u32 trackMask = sound_tracks_of_song(song);

    return ((-trackMask) | trackMask) >> 31;
}
