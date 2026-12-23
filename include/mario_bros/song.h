#ifndef GUARD_MARIO_BROS_SONG_H
#define GUARD_MARIO_BROS_SONG_H

/* The songs of Mario Bros.: numbers in the song table of its sound driver */
enum MbSong
{
    SONG_TITLE = 0,
    SONG_GAME_OVER = 4,
    SONG_TIME_TICK = 5,
    SONG_COIN = 6,
    SONG_PERFECT = 7,
    SONG_JUMP = 11,
    SONG_SKID = 12,
    SONG_HIT = 16,
    SONG_LOSE_LIFE = 17,
    SONG_COME_BACK = 18,
    SONG_POW = 19,
    SONG_PAUSE = 20,
    SONG_EXTRA_LIFE = 20,
    SONG_COIN_ROLLS = 24,
    SONG_KICK = 26,
    SONG_SPLASH = 27,
    SONG_JOIN = 28,
    SONG_TAKE_COIN = 28,
    SONG_STAR = 33,
    SONG_CONTINUE = 37,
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
    SONG_SIGN = 58, /* battle: the sign that a player is out */
    SONG_LOOK = 59, /* L moves the camera */
    SONG_CHANGE = 62,
    SONG_REFUSED = 67,
    SONG_ICICLE = 70, /* it breaks */
    SONG_NO_BONUS = 124,
    SONG_START = 186,
    SONG_SWITCH = 232,
    SONG_HIGH_JUMP_ALONE = 274, /* these are for a single player */
    SONG_CHARGED_ALONE = 279,
    SONG_LIFT_ALONE = 280,
    SONG_LOSE_LIFE_ALONE = 284,
    SONG_BURNT_ALONE = 286,
    SONG_THROW = 293,
    SONG_LIFTED_ALONE = 299,
    SONG_CLASSIC = 321,
    SONG_BATTLE = 322
};

#endif /* GUARD_MARIO_BROS_SONG_H */
