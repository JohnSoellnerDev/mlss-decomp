#ifndef GUARD_STRUCT_BATTLE_SOUND_H
#define GUARD_STRUCT_BATTLE_SOUND_H

/* The sounds of the battles (play_sound), named after the moments they are played at. First those of the bros,
 * some of which the enemies make too. */
enum BattleSound
{
    SE_STOMP = 0x2A, /* a jump hits */
    SE_BRO_JUMP = 0x2B,
    SE_FALL_FLAT = 0x2E,
    SE_HOP = 0x30,
    SE_BRO_RUN = 0x3F, /* to the enemy, or away from the battle */
    SE_BRO_HURRY = 0x53, /* back home or to the start of a Bros. Attack */
    SE_BUMP = 0x55, /* flies into an enemy */
    SE_HIT = 0x63,
    SE_SOFT_LANDING = 0x7C, /* on somebody, or a weapon is set down */
    SE_HAMMER_HIT = 0x7D,
    SE_HAMMER_WEAK_HIT = 0x7E,
    SE_THUNDER_SPARK = 0x87, /* in Luigi's hand, until he throws it */
    SE_WIND_UP = 0x88, /* reaches back for a blow, a throw or a leap */
    SE_THUNDER_BOLT = 0x9B,
    SE_FIRE_BALL = 0x9C,
    SE_ITEM_CAUGHT = 0x9F,
    SE_SWING = 0xAF, /* starts to swing something */
    SE_MARIO_THANKS = 0xEB,
    SE_LUIGI_THANKS = 0xFD,
    SE_BURNT = 0x104,
    SE_SPIN = 0x116, /* somebody or something is whirled round */
    SE_ITEM_THROWN = 0x128,
    SE_THUNDER_READY = 0x156, /* the spark can be thrown now */
    SE_HAND_CHARGE = 0x157, /* Firebrand and Thunderhand */
    SE_HAND_FULL = 0x158
};

/* The sounds that several enemies share. Those of running and rolling go on until they are stopped. */
enum EnemySound
{
    SE_ENEMY_DIG = 0x38, /* goes into the ground or comes out of it */
    SE_GROUND_WAVE = 0x58, /* runs along the ground */
    SE_ENEMY_BEAM = 0x5E,
    SE_ENEMY_CHARGE = 0x6C, /* heavy steps */
    SE_ENEMY_RUN = 0x81, /* runs or rolls at a bro, stopped when it strikes */
    SE_ENEMY_STRIKE = 0x83, /* bites or rams */
    SE_ENEMY_SHOOT = 0x85,
    SE_ENEMY_FIRE = 0x86, /* a cannon ball, a fire ball */
    SE_THUD = 0x8B, /* something heavy falls to the ground */
    SE_QUAKE = 0x8C, /* a shock wave, a rolling rock */
    SE_ENEMY_FLAP = 0x8D, /* takes off with its wings */
    SE_SHOT_BURST = 0xAD, /* lands, or is knocked back */
    SE_APPARITION = 0xD5, /* ghosts, magic rings and orbs come up */
    SE_ENEMY_SWIM = 0xD9,
    SE_WHIRR = 0x10F, /* rings and orbs circle */
    SE_ENEMY_THROW = 0x117, /* hammers and boomerangs */
    SE_VANISH = 0x119,
    SE_ENEMY_ROLL = 0x11A,
    SE_ENEMY_WALK = 0x11B,
    SE_ENEMY_SCURRY = 0x11C /* quick light steps */
};

#endif /* GUARD_STRUCT_BATTLE_SOUND_H */
