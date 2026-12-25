#ifndef GUARD_MARIO_BROS_SONG_H
#define GUARD_MARIO_BROS_SONG_H

/* The songs of Mario Bros.: numbers in the song table of its sound driver */
enum MbSong
{
    SONG_TITLE = 0,
    SONG_CLEARED = 3, /* the last enemy of a stage is kicked off */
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
    SONG_EXTRA_LIFE = SONG_PAUSE, /* the same sound */

    SONG_KOOPA = 21, /* a koopa or a Spiny comes out of a pipe */
    SONG_SIDESTEPPER = 22,
    SONG_FIGHTER_FLY = 23,
    SONG_ROLLS_OUT = 24, /* a coin or a Freezie comes out of a pipe */
    SONG_BUMP = 25,      /* a hit from below against the floor of an enemy */
    SONG_KICK = 26,
    SONG_SPLASH = 27,
    SONG_CONFIRM = 28, /* also for the winners of a round */
    SONG_TAKE_COIN = SONG_CONFIRM,
    SONG_FREEZIE_STOP = 29, /* before it freezes the floor */
    SONG_FREEZIE_BURST = 30,
    SONG_FIREBALL = 31, /* it turns */
    SONG_STAR = 33,

    SONG_ROUND_WON = 36, /* battle: "MARIO WINS!" */
    SONG_CONTINUE = 37,
    SONG_CHAMPION = 38,
    SONG_ROUND_LOST = 39, /* also after a draw */
    SONG_RESULT = 42,     /* after a bonus stage and after a round */

    SONG_FLAME = 44,
    SONG_CAN = 45, /* the lid of the trash can */
    SONG_LIFT = 46,
    SONG_THROW_AWAY = 47,
    SONG_CHARGED = 48,
    SONG_SHRINK = 50,
    SONG_STEP_ON = 51, /* a player jumps on another one */
    SONG_RUN_INTO = 52,
    SONG_CURSOR = 53,
    SONG_HEART = SONG_CURSOR, /* a player who is big already takes it */
    SONG_GROW = 54,
    SONG_NOTICE = 56, /* "CONTINUE?" appears, or the next part of the result of a battle */
    SONG_BOWSER = 57, /* a hit from below throws him up */

    SONG_SIGN = 58,  /* battle: the sign that a player is out */
    SONG_LOOK = 59,  /* L moves the camera */
    SONG_KNOCK = 62, /* 62 to 65: each is higher than the one before */
    SONG_REFUSED = 67,
    SONG_FIREBALL_OUT = 69,
    SONG_ICICLE = 70, /* it breaks */
    SONG_NO_BONUS = 124,
    SONG_START = 186,
    SONG_COMBO_LIFE = 205, /* an extra life for enemies kicked in a row */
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

/* For m4a_mplay_volume_control: the tracks of the music, and its volumes while the game is paused and
 * otherwise */
#define MUSIC_TRACKS      0x1F
#define MUSIC_VOLUME_LOW  0x64
#define MUSIC_VOLUME_FULL 0x100

#endif /* GUARD_MARIO_BROS_SONG_H */
