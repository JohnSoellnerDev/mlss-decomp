#ifndef GUARD_STRUCT_BRO_VOICE_H
#define GUARD_STRUCT_BRO_VOICE_H

/* The voices of the bros (play_sound), in battle and in the menu */
enum BroVoice
{
    SE_MARIO_MISSES_LUIGI = 0x3, /* the other is KO, or the menu cannot turn to him */
    SE_MARIO_HERE = 0x6,         /* is back on his feet, or the menu turns to him */
    SE_MARIO_CONFIRMS = 0xA,     /* what is chosen after a game over */
    SE_LUIGI_MISSES_MARIO = 0x15,
    SE_LUIGI_REVIVED = 0x18,
    SE_LUIGI_HERE = 0x19,

    SE_MARIO_OUCH = 0xE7, /* trips, or poison costs him HP */
    SE_MARIO_GAME_OVER = 0xE8,
    SE_MARIO_CHEERS = 0xE9,
    SE_MARIO_THANKS = 0xEB,
    SE_MARIO_HAS_IDEA = 0xEF,
    SE_MARIO_CURED = 0xF0,

    SE_MARIO_SHOWS = 0xF3,    /* what he means */
    SE_LUIGI_RECOVERS = 0xF5, /* from STATUS_DOWN */
    SE_LUIGI_GAME_OVER = 0xFA,
    SE_LUIGI_THANKS = 0xFD, /* also: has an idea */
    SE_LUIGI_CURED = 0xFE,
    SE_LUIGI_CHEERS = 0x102,
    SE_LUIGI_SHOWS = 0x103,

    SE_MARIO_RECOVERS = 0x147,
    SE_MARIO_DOWN = 0x148,
    SE_MARIO_KO = 0x14A,
    SE_LUIGI_TRIPPED = 0x14B,
    SE_LUIGI_DOWN = 0x14C,
    SE_LUIGI_OUCH = 0x14D,
    SE_LUIGI_KO = 0x14E
};

#endif /* GUARD_STRUCT_BRO_VOICE_H */
