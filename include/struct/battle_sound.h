#ifndef GUARD_STRUCT_BATTLE_SOUND_H
#define GUARD_STRUCT_BATTLE_SOUND_H

#include "struct/bro_voice.h"

/* The sounds of the battles (play_sound), named after the moments they are played at. First those of the
 * bros, some of which the enemies make too. */
enum BattleSound
{
    SE_NOTICE = 0x28, /* somebody has an idea or gives a sign */
    SE_QUESTION = 0x29,
    SE_STOMP = 0x2A, /* a jump hits */
    SE_BRO_JUMP = 0x2B,
    SE_COIN = 0x2C, /* lost or caught */
    SE_FALL_FLAT = 0x2E,
    SE_HOP = 0x30,
    SE_MISS = 0x32, /* the word "Miss", and a hammer that breaks */

    SE_BRO_RUN = 0x3F,   /* to the enemy, or away from the battle */
    SE_BURROW = 0x41,    /* Luigi sets off below the ground */
    SE_KNOCK = 0x47,     /* trips, or bumps into a block */
    SE_BRO_HURRY = 0x53, /* back home or to the start of a Bros. Attack */
    SE_SPIN_UP = 0x54,   /* the bros in Splash Bros. */
    SE_BUMP = 0x55,      /* flies into an enemy */
    SE_BALL_LOST = 0x59, /* Knockback Bros. is over */
    SE_LIFT_OFF = 0x62,  /* leaves the ground, or the hand */

    SE_HIT = 0x63,
    SE_LANDING = 0x65, /* comes down on the ground */
    SE_HERO_KO = 0x71,
    SE_HERO_HURT = 0x72,
    SE_HERO_HURT_BADLY = 0x73, /* by an attack with a hurt pose of its own (Attack.codes[0]) */

    SE_SOFT_LANDING = 0x7C, /* on somebody, or a weapon is set down */
    SE_HAMMER_HIT = 0x7D,
    SE_HAMMER_WEAK_HIT = 0x7E,
    SE_THUNDER_SPARK = 0x87, /* in Luigi's hand, until he throws it */
    SE_WIND_UP = 0x88,       /* reaches back for a blow, a throw or a leap */
    SE_HEAVE = 0x8E,         /* one bro lifts or turns the other one */

    SE_THUNDER_THROW = 0x9A,
    SE_THUNDER_BOLT = 0x9B,
    SE_FIRE_BALL = 0x9C,
    SE_FLARE = 0x9D, /* a big flame is drawn in, or bursts */
    SE_ITEM_CAUGHT = 0x9F,
    SE_DIVE = 0xA7,      /* down, or away, at full speed */
    SE_TAKE_HOLD = 0xAE, /* catches or picks up something */
    SE_SWING = 0xAF,     /* starts to swing something */
    SE_CHOPPER_FINISH = 0xD0,

    SE_BURNT = 0x104,
    SE_SPIN = 0x116,      /* somebody or something is whirled round */
    SE_CLASH = 0x11F,     /* thunder or metal strikes */
    SE_CHARGE_UP = 0x120, /* a ray or a big flame gathers */
    SE_ITEM_THROWN = 0x128,
    SE_PAIR_JUMP = 0x130, /* the bros in Bounce Bros. */

    SE_HERO_POISONED = 0x149,
    SE_BRO_CURED = 0x151,
    SE_ADVANCE = 0x155,       /* the word "Advance!" */
    SE_THUNDER_READY = 0x156, /* the spark can be thrown now */
    SE_HAND_CHARGE = 0x157,   /* Firebrand and Thunderhand */
    SE_HAND_FULL = 0x158,
    SE_LIGHTNING = 0x15E /* Thunder Bros. */
};

/* The sounds that several enemies share. Those of running and rolling go on until they are stopped. */
enum EnemySound
{
    SE_ENEMY_DIG = 0x38, /* goes into the ground or comes out of it */
    SE_SHOT_HITS = 0x3B, /* also a block of ice that comes down */
    SE_BLAST = 0x40,     /* an explosion, the blow at the end of a charge */
    SE_SWALLOW = 0x46,   /* also an egg that starts to hatch */
    SE_ENEMY_SPIT = 0x57,

    SE_GROUND_WAVE = 0x58, /* runs along the ground */
    SE_ENEMY_BEAM = 0x5E,
    SE_ENEMY_JUMP = 0x69,
    SE_SHOT_BOUNCES = 0x6A,
    SE_ENEMY_CHARGE = 0x6C, /* heavy steps */
    SE_ENEMY_RUN = 0x81,    /* runs or rolls at a bro, stopped when it strikes */

    SE_ENEMY_STRIKE = 0x83, /* bites or rams */
    SE_ENEMY_HOP = 0x84,
    SE_ENEMY_SHOOT = 0x85,
    SE_ENEMY_FIRE = 0x86, /* a cannon ball, a fire ball */
    SE_THROW_RELEASE = 0x89,
    SE_THUD = 0x8B,       /* something heavy falls to the ground */
    SE_QUAKE = 0x8C,      /* a shock wave, a rolling rock */
    SE_ENEMY_FLAP = 0x8D, /* takes off with its wings */

    SE_SEED = 0xA0,       /* beans and seeds are spat; a bad mushroom is eaten */
    SE_COMES_DOWN = 0xA3, /* falls out of the air, or comes loose */
    SE_SHOT_BURST = 0xAD, /* lands, or is knocked back */
    SE_FLY_BACK = 0xCC,   /* a shot, at the one who fired it */
    SE_APPARITION = 0xD5, /* ghosts, magic rings and orbs come up */
    SE_ENEMY_SWIM = 0xD9,

    SE_COUNT_DOWN = 0x10A, /* one tick */
    SE_ENERGY_SHOT = 0x10B,
    SE_ENERGY_CHARGE = 0x10C,
    SE_WHIRR = 0x10F,       /* rings and orbs circle */
    SE_LAUNCH = 0x114,      /* a bubble, a helper, a rocket */
    SE_ENEMY_THROW = 0x117, /* hammers and boomerangs */

    SE_CAST = 0x118, /* magic gathers */
    SE_VANISH = 0x119,
    SE_ENEMY_ROLL = 0x11A,
    SE_ENEMY_WALK = 0x11B,
    SE_ENEMY_SCURRY = 0x11C, /* quick light steps */
    SE_INHALE = 0x127,       /* a deep breath before the attack */
    SE_HEAVY_BLOW = 0x12B    /* a punch, or the shot of something big */
};

#endif /* GUARD_STRUCT_BATTLE_SOUND_H */
