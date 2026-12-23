#ifndef GUARD_MARIO_BROS_SONG_H
#define GUARD_MARIO_BROS_SONG_H

/* The songs of Mario Bros.: numbers in the song table of its sound driver */
enum MbSong
{
    SONG_TITLE = 0,
    SONG_TIME_TICK = 5,
    SONG_COIN = 6,
    SONG_PERFECT = 7,
    SONG_JUMP = 11,
    SONG_SKID = 12,
    SONG_HIT = 16,
    SONG_PAUSE = 20,
    SONG_EXTRA_LIFE = 20,
    SONG_COIN_ROLLS = 24,
    SONG_KICK = 26,
    SONG_JOIN = 28,
    SONG_TAKE_COIN = 28,
    SONG_BONUS_RESULT = 42,
    SONG_CAN = 45, /* the lid of the trash can */
    SONG_LIFT = 46,
    SONG_THROW_AWAY = 47,
    SONG_CHARGED = 48,
    SONG_SHRINK = 50,
    SONG_STEP_ON = 51, /* a player jumps on another one */
    SONG_RUN_INTO = 52,
    SONG_CURSOR = 53,
    SONG_CONTINUE_OFFER = 56,
    SONG_CHANGE = 62,
    SONG_REFUSED = 67,
    SONG_NO_BONUS = 124,
    SONG_START = 186,
    SONG_SWITCH = 232,
    SONG_LIFT_ALONE = 280, /* with a single player */
    SONG_THROW = 293,
    SONG_CLASSIC = 321,
    SONG_BATTLE = 322
};

#endif /* GUARD_MARIO_BROS_SONG_H */
