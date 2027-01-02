#ifndef GUARD_STRUCT_SONGS_H
#define GUARD_STRUCT_SONGS_H

/* The songs, by their number in gMusicTable: the code starts some of them itself (music_play), the others
 * come from Room.music and from scripts. Sound effects are numbered on their own (struct/sound_ids.h).
 * A song is named after the place, the character or the moment it is heard with most; songs 2, 6, 7, 43 and
 * 45 to 47 have no name because nothing plays them. */
enum Song
{
    SONG_NONE = 0, /* without tracks: stops the music */

    SONG_OLD_CART = 1, /* the unused mine cart game */
    SONG_MINIGAME = 3, /* Barrel, Chuckola Bounce */
    SONG_BORDER_JUMP = 4,
    SONG_STACHE_SMASH = 5,

    SONG_STARDUST_FIELDS = 8,
    SONG_HOOHOO_MOUNTAIN = 9,

    SONG_BATTLE = 0xA, /* the usual one */
    SONG_BATTLE_WON = 0xB,

    SONG_BEANBEAN_OUTSKIRTS = 0xC,
    SONG_CHUCKLEHUCK_WOODS = 0xD,
    SONG_OHO_OCEAN_SEABED = 0xE,
    SONG_BEANBEAN_CASTLE = 0xF,

    SONG_BOSS_BATTLE = 0x10, /* most bosses, also the Koopalings */

    SONG_WOOHOO_HOONIVERSITY = 0x11,
    SONG_TEEHEE_VALLEY = 0x12,
    SONG_JOKES_END = 0x13,
    SONG_LITTLE_FUNGITOWN = 0x14,
    SONG_OHO_OCEAN = 0x15,
    SONG_CART = 0x16,            /* also caves, sewers and ruins */
    SONG_TOADTOWN_SQUARE = 0x17, /* also when Peach is back */
    SONG_BOWSERS_CASTLE = 0x18,
    SONG_MARIO_BROS_HOUSE = 0x19, /* also the blender of Starbeans Cafe and the map of the warp pipes */

    SONG_ITEM_FOUND = 0x1A,
    SONG_GOODWILL_AMBASSADOR = 0x1B, /* the visitors, before they show who they are */
    SONG_PRINCE_PEASLEY = 0x1C,
    SONG_CACKLETTA = 0x1D,

    SONG_FILE_SELECT = 0x1E, /* also Game Over */

    SONG_BEANBEAN_CASTLE_TOWN = 0x1F,
    SONG_RUINED_CASTLE_TOWN = 0x20, /* the same town before its repair and after the second attack */

    SONG_EMERGENCY = 0x21,     /* sudden trouble */
    SONG_KOOPA_CRUISER = 0x22, /* also scenes of Popple and Tolstar */
    SONG_MENACE = 0x23,        /* a villain shows up */

    SONG_POPPLE_BATTLE = 0x24, /* also Fawful's last battle */
    SONG_CACKLETTA_BATTLE = 0x25,
    SONG_BOWLETTA_BATTLE = 0x26,

    SONG_ENDING = 0x27, /* the farewell and the flight home */
    SONG_CREDITS = 0x28,
    SONG_TITLE = 0x29,

    SONG_CHATEAU_DE_CHUCKLEHUCK = 0x2A,
    SONG_CACKLETTAS_SOUL_BATTLE = 0x2C,

    SONG_PROFESSOR_GADD = 0x30,
    SONG_STARBEANS_CAFE_BLACKOUT = 0x31,
    SONG_MINIGAME_REWARD = 0x32 /* the room where the hosts hand out their beans */
};

#endif /* GUARD_STRUCT_SONGS_H */
