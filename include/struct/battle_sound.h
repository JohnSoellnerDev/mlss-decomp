#ifndef GUARD_STRUCT_BATTLE_SOUND_H
#define GUARD_STRUCT_BATTLE_SOUND_H

/* The sounds of the bros in the battles (play_sound), named after the moments they are played at */
enum BattleSound
{
    SE_BRO_JUMP = 0x2B,
    SE_BRO_FALL = 0x2E, /* lies flat on the ground */
    SE_BRO_RUN = 0x3F, /* to the enemy, or away from the battle */
    SE_BRO_HURRY = 0x53, /* back home or to the start of a Bros. Attack */
    SE_BRO_BUMP = 0x55, /* flies into an enemy */
    SE_HIT = 0x63,
    SE_HAMMER_HIT = 0x7D,
    SE_HAMMER_WEAK_HIT = 0x7E,
    SE_FIRE_BALL = 0x9C,
    SE_ITEM_CAUGHT = 0x9F,
    SE_BRO_SWING = 0xAF, /* starts to swing something */
    SE_MARIO_THANKS = 0xEB,
    SE_LUIGI_THANKS = 0xFD,
    SE_ITEM_THROWN = 0x128,
    SE_HAND_CHARGE = 0x157, /* Firebrand and Thunderhand */
    SE_HAND_FULL = 0x158
};

#endif // GUARD_STRUCT_BATTLE_SOUND_H
