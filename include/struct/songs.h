#ifndef GUARD_STRUCT_SONGS_H
#define GUARD_STRUCT_SONGS_H

/* The songs the code starts itself (music_play); those of the rooms come from Room.music and from scripts.
 * They are numbers of gMusicTable; sound effects are numbered on their own (struct/sound_ids.h). */
enum Song
{
    SONG_OLD_CART = 1, /* the unused mine cart game */
    SONG_MINIGAME = 3, /* Barrel, Chuckola Bounce */
    SONG_BORDER_JUMP = 4,
    SONG_STACHE_SMASH = 5,
    SONG_BATTLE = 0xA, /* the usual one */

    SONG_BATTLE_WON = 0xB,
    SONG_CART = 0x16,
    SONG_FILE_SELECT = 0x1E, /* also Game Over */
    SONG_CREDITS = 0x28,
    SONG_TITLE = 0x29
};

#endif /* GUARD_STRUCT_SONGS_H */
