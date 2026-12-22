#ifndef GUARD_FIELD_BRO_SOUNDS_H
#define GUARD_FIELD_BRO_SOUNDS_H

/* The sounds of the bros on the map (play_sound). */
enum BroSound
{
    SOUND_BRO_JUMP = 0x2B,
    SOUND_MINI_JUMP = 0x2F,
    SOUND_DIG = 0x38, /* into the ground or a barrel, and out of the ground */
    SOUND_HAMMER_SWING = 0x3C,
    SOUND_BARREL_BREAK = 0x46,
    SOUND_DROP_TECHNIQUE = 0x49,
    SOUND_GROW = 0x4A,
    SOUND_BUZZER = 0x50,
    SOUND_SECRET = 0x53, /* the bros step on something that shows more of the map */
    SOUND_OPEN_MENU = 0x54,
    SOUND_SPRAY = 0x56,
    SOUND_SPLASH = 0x57,
    SOUND_SPIN = 0x5D,
    SOUND_PEG = 0x8E,
    SOUND_HIDDEN_BLOCK = 0x95,
    SOUND_SWIM = 0xD7,
    SOUND_SYNC = 0xDA,
    SOUND_DASH = 0xDB,

    /* Mario's Firebrand and Luigi's Thunderhand: while charging, when charged, when let go */
    SOUND_FIRE_CHARGE = 0x157,
    SOUND_FIRE_READY = 0x158,
    SOUND_FIRE_THROW = 0x9C,
    SOUND_THUNDER_CHARGE = 0x87,
    SOUND_THUNDER_READY = 0x156,
    SOUND_THUNDER_THROW = 0x9A
};

/* When the player tries to switch from one bro to the other */
#define SOUND_SWITCH_BRO(room) (!ROOM_LUIGI_LEADS(room) ? 0x1B : 9)

#define HAND_SOUND_CHARGE(bro) ((bro)->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE)
#define HAND_SOUND_READY(bro) ((bro)->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY)
#define HAND_SOUND_THROW(bro) ((bro)->index == 0 ? SOUND_FIRE_THROW : SOUND_THUNDER_THROW)

#endif /* GUARD_FIELD_BRO_SOUNDS_H */
