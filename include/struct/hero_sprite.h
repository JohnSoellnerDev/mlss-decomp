#ifndef GUARD_STRUCT_HERO_SPRITE_H
#define GUARD_STRUCT_HERO_SPRITE_H

/* The sprites of Mario and Luigi in the battles and what they do in them */

/* The heroes' own sprites (sprite_set_action). Luigi's are Mario's + 0x2F for the attacks. */
enum HeroSprite
{
    SPRITE_MARIO = 0x2000,
    SPRITE_MARIO_LOOK = 0x2001, /* turns to the other bro */
    SPRITE_MARIO_WALK = 0x2002,
    SPRITE_MARIO_WIN = 0x2003, /* the results and a new level */

    /* hit by an attack (gHeroPoseSprites): thrown as enum HurtPose says, PRICKED by spikes. The SHORT ones are
     * for attacks that hit again soon. */
    SPRITE_MARIO_HURT_BACKWARDS = 0x2004,
    SPRITE_LUIGI_HURT_BACKWARDS = 0x2005,
    SPRITE_MARIO_PRICKED_BACKWARDS = 0x2006,
    SPRITE_LUIGI_PRICKED_BACKWARDS = 0x2007,
    SPRITE_MARIO_HURT_FORWARDS = 0x2008,
    SPRITE_LUIGI_HURT_FORWARDS = 0x2009,
    SPRITE_MARIO_PRICKED_FORWARDS = 0x200A,
    SPRITE_LUIGI_PRICKED_FORWARDS = 0x200B,
    SPRITE_MARIO_HURT_UPWARDS = 0x200C,
    SPRITE_LUIGI_HURT_UPWARDS = 0x200D,
    SPRITE_MARIO_PRICKED_UPWARDS = 0x200E,
    SPRITE_LUIGI_PRICKED_UPWARDS = 0x200F,
    SPRITE_MARIO_CARRIES_HURT = 0x2010, /* HURT_BACKWARDS with the other bro on his back */
    SPRITE_LUIGI_CARRIES_HURT = 0x2011,
    SPRITE_MARIO_HURT_BACKWARDS_SHORT = 0x2012,
    SPRITE_LUIGI_HURT_BACKWARDS_SHORT = 0x2013,
    SPRITE_MARIO_PRICKED_BACKWARDS_SHORT = 0x2014,
    SPRITE_LUIGI_PRICKED_BACKWARDS_SHORT = 0x2015,
    SPRITE_MARIO_HURT_FORWARDS_SHORT = 0x2016,
    SPRITE_LUIGI_HURT_FORWARDS_SHORT = 0x2017,
    SPRITE_MARIO_PRICKED_FORWARDS_SHORT = 0x2018,
    SPRITE_LUIGI_PRICKED_FORWARDS_SHORT = 0x2019,
    SPRITE_MARIO_HURT_UPWARDS_SHORT = 0x201A,
    SPRITE_LUIGI_HURT_UPWARDS_SHORT = 0x201B,
    SPRITE_MARIO_PRICKED_UPWARDS_SHORT = 0x201C,
    SPRITE_LUIGI_PRICKED_UPWARDS_SHORT = 0x201D,
    SPRITE_MARIO_CARRIES_HURT_SHORT = 0x201E,
    SPRITE_LUIGI_CARRIES_HURT_SHORT = 0x201F,

    SPRITE_MARIO_POISON_HURTS = 0x2020, /* loses HP from it */
    SPRITE_LUIGI_POISON_HURTS = 0x2021,
    SPRITE_MARIO_ITEM = 0x2022,
    SPRITE_MARIO_REVIVE = 0x2023,

    SPRITE_MARIO_HAMMER = 0x2024,
    SPRITE_MARIO_DODGE_HAMMER = 0x2025,
    SPRITE_MARIO_HAND = 0x2026,
    SPRITE_MARIO_FLEE = 0x2027,
    SPRITE_MARIO_DOWN = 0x2028,
    SPRITE_MARIO_TRIPPED = 0x2029,
    SPRITE_MARIO_POISONED_SHORT = 0x202A, /* gets STATUS_POISON_SHORT */
    SPRITE_MARIO_CURED = 0x202B,
    SPRITE_MARIO_POISONED = 0x202C, /* gets STATUS_POISON */

    SPRITE_MARIO_GET_READY = 0x202F,
    SPRITE_MARIO_SPLASH = 0x2030, /* the Bros. Attacks */
    SPRITE_MARIO_BOUNCE = 0x2031,
    SPRITE_MARIO_SWING = 0x2032,
    SPRITE_MARIO_CHOPPER = 0x2033,
    SPRITE_MARIO_KNOCKBACK = 0x2034,
    SPRITE_MARIO_CYCLONE = 0x2035,
    SPRITE_MARIO_FIRE = 0x2036,
    SPRITE_MARIO_THUNDER = 0x2037,

    SPRITE_MARIO_HINT = 0x2038,    /* tells or learns about an advanced form */
    SPRITE_MARIO_KO = 0x2039,      /* also: cheers after he helped the other one up */
    SPRITE_MARIO_CARRIES = 0x203A, /* with the other bro on his back */
    SPRITE_MARIO_ON_BACK = 0x203B,

    SPRITE_MARIO_CARRIES_HAMMER = 0x203C, /* the same for SPRITE_MARIO_DODGE_HAMMER */
    SPRITE_MARIO_ON_BACK_HAMMER = 0x203D,
    SPRITE_MARIO_ON_BACK_DOWN = 0x203E, /* while the one below has the sprite without its back */
    SPRITE_MARIO_ON_BACK_TRIPPED = 0x203F,
    SPRITE_MARIO_ON_BACK_HURT_BACKWARDS = 0x2040,
    SPRITE_MARIO_ON_BACK_HURT_FORWARDS = 0x2041,
    SPRITE_MARIO_ON_BACK_HURT_UPWARDS = 0x2042,
    SPRITE_MARIO_ON_BACK_PRICKED_BACKWARDS = 0x2043,
    SPRITE_MARIO_ON_BACK_PRICKED_FORWARDS = 0x2044,
    SPRITE_MARIO_ON_BACK_PRICKED_UPWARDS = 0x2045,
    SPRITE_MARIO_ON_BACK_FLEE = 0x2046,
    SPRITE_MARIO_ON_BACK_HURT_BACKWARDS_SHORT = 0x2047,
    SPRITE_MARIO_ON_BACK_HURT_FORWARDS_SHORT = 0x2048,
    SPRITE_MARIO_ON_BACK_HURT_UPWARDS_SHORT = 0x2049,
    SPRITE_MARIO_ON_BACK_PRICKED_BACKWARDS_SHORT = 0x204A,
    SPRITE_MARIO_ON_BACK_PRICKED_FORWARDS_SHORT = 0x204B,
    SPRITE_MARIO_ON_BACK_PRICKED_UPWARDS_SHORT = 0x204C,

    SPRITE_LUIGI = 0x204D,
    SPRITE_LUIGI_LOOK = 0x204E,
    SPRITE_LUIGI_WALK = 0x204F,
    SPRITE_LUIGI_WIN = 0x2050,
    SPRITE_LUIGI_ITEM = 0x2051,

    SPRITE_LUIGI_REVIVE = 0x2052,
    SPRITE_LUIGI_HAMMER = 0x2053,
    SPRITE_LUIGI_DODGE_HAMMER = 0x2054,
    SPRITE_LUIGI_HAND = 0x2055,
    SPRITE_LUIGI_FLEE = 0x2056,
    SPRITE_LUIGI_DOWN = 0x2057,
    SPRITE_LUIGI_TRIPPED = 0x2058,
    SPRITE_LUIGI_POISONED_SHORT = 0x2059,
    SPRITE_LUIGI_CURED = 0x205A,
    SPRITE_LUIGI_POISONED = 0x205B,

    SPRITE_LUIGI_GET_READY = 0x205E,
    SPRITE_LUIGI_SPLASH = 0x205F,
    SPRITE_LUIGI_BOUNCE = 0x2060,
    SPRITE_LUIGI_SWING = 0x2061,
    SPRITE_LUIGI_CHOPPER = 0x2062,
    SPRITE_LUIGI_KNOCKBACK = 0x2063,
    SPRITE_LUIGI_CYCLONE = 0x2064,
    SPRITE_LUIGI_FIRE = 0x2065,
    SPRITE_LUIGI_THUNDER = 0x2066,

    SPRITE_LUIGI_HINT = 0x2067,
    SPRITE_LUIGI_KO = 0x2068,
    SPRITE_LUIGI_CARRIES = 0x2069,
    SPRITE_LUIGI_ON_BACK = 0x206A,

    SPRITE_LUIGI_CARRIES_HAMMER = 0x206B,
    SPRITE_LUIGI_ON_BACK_HAMMER = 0x206C,
    SPRITE_LUIGI_ON_BACK_DOWN = 0x206D,
    SPRITE_LUIGI_ON_BACK_TRIPPED = 0x206E,
    SPRITE_LUIGI_ON_BACK_HURT_BACKWARDS = 0x206F,
    SPRITE_LUIGI_ON_BACK_HURT_FORWARDS = 0x2070,
    SPRITE_LUIGI_ON_BACK_HURT_UPWARDS = 0x2071,
    SPRITE_LUIGI_ON_BACK_PRICKED_BACKWARDS = 0x2072,
    SPRITE_LUIGI_ON_BACK_PRICKED_FORWARDS = 0x2073,
    SPRITE_LUIGI_ON_BACK_PRICKED_UPWARDS = 0x2074,
    SPRITE_LUIGI_ON_BACK_FLEE = 0x2075,
    SPRITE_LUIGI_ON_BACK_HURT_BACKWARDS_SHORT = 0x2076,
    SPRITE_LUIGI_ON_BACK_HURT_FORWARDS_SHORT = 0x2077,
    SPRITE_LUIGI_ON_BACK_HURT_UPWARDS_SHORT = 0x2078,
    SPRITE_LUIGI_ON_BACK_PRICKED_BACKWARDS_SHORT = 0x2079,
    SPRITE_LUIGI_ON_BACK_PRICKED_FORWARDS_SHORT = 0x207A,
    SPRITE_LUIGI_ON_BACK_PRICKED_UPWARDS_SHORT = 0x207B,
};

/* Other sprites of the battles */
enum BattleSprite
{
    SPRITE_BUTTONS = 0x2083,      /* the button to press now (enum ButtonPicture) */
    SPRITE_WORDS = 0x2084,        /* "Good!" and the others (battle_word_show), here in English */
    SPRITE_WORD_ADVANCE = 0x2088, /* the same with the colors for "Advance!" (WORD_ADVANCE_PICTURE) */

    SPRITE_WORD_ADVANCE_ITALIAN = 0x209A,
    SPRITE_WORD_ADVANCE_GERMAN = 0x209E,
    SPRITE_WORD_ADVANCE_FRENCH = 0x20A2,
    SPRITE_WORD_ADVANCE_SPANISH = 0x20A6,

    SPRITE_COIN = 0x2089,  /* lost while they flee */
    SPRITE_FLAME = 0x208A, /* over Mario's hand */
    SPRITE_SPARK = 0x208B, /* over Luigi's hand */
    SPRITE_MUSHROOM = 0x208C,
    SPRITE_DRINK = 0x208D,
    SPRITE_WEIGHT_MARKS = 0x2091, /* feathers and a weight, for STATUS_LIGHT and STATUS_HEAVY */
    SPRITE_FIRE_BALL = 0x2092,
    SPRITE_SWING_MARKER = 0x2093, /* over the enemy Luigi would hit */
    SPRITE_THUNDER_GLOW = 0x2095, /* around the charged Luigi, with the same actions as he */
    SPRITE_BUTTON_GLOW = 0x20B1,  /* behind the bro who has to press: red for A, green for B */

    /* a balloon with "!" in place of the button, for a move he can still learn */
    SPRITE_BUTTON_HINT = 0x20B2,
    SPRITE_SPARK_RAYS = 0x20B9, /* around SPRITE_SPARK */

    SPRITE_LEVEL_UP_LAKITU = 0x401F, /* the cursor for the bonus hangs on his rope */

    SPRITE_POISON_MUSHROOM = 0x40B1,
    SPRITE_ITEM = 0x4188, /* + ItemEntry.icon */
    SPRITE_STOLEN_BADGE = 0x4193,
    SPRITE_STOLEN_PANTS = 0x4194,
    SPRITE_STAT_MARKS = 0x7000, /* the raised and lowered stats (STATUS_STATS) */

    SPRITE_BATTLE_ICONS = 0x7001, /* enum BattleIcon */
    SPRITE_RESULT = 0x7002,       /* the result screen */
    SPRITE_LEVEL_UP_ENGLISH = 0x7004,
    SPRITE_LEVEL_UP_FRENCH,
    SPRITE_LEVEL_UP_GERMAN,
    SPRITE_LEVEL_UP_ITALIAN,
    SPRITE_LEVEL_UP_SPANISH,
    SPRITE_SHADOW = 0x700A /* + the size, 0-7 */
};

/* How a hero is thrown by a hit (enemy_attack_hit) */
enum HurtPose
{
    HURT_BACKWARDS, /* onto his bottom */
    HURT_FORWARDS,  /* onto his belly */
    HURT_UPWARDS
};

/* The actions of these sprites. Where the two do different things under one number, the name says who does
 * it. */

/* Sprites with a single action */
#define ONLY_ACTION 0

/* SPRITE_MARIO, SPRITE_LUIGI */
enum HeroAction
{
    HERO_STAND = 0,
    HERO_CHOOSE = 1,  /* faces the player, who looks for a command block */
    HERO_WIND_UP = 4, /* crouches before a jump */
    HERO_JUMP = 5,
    HERO_FALL = 6,
    HERO_STOMP = 7, /* on an enemy */
    HERO_LAND = 8,

    HERO_JUMP_UP = 10,  /* at a command block, facing the player */
    HERO_FLIP_OFF = 11, /* bounces off the enemy with a somersault */
    HERO_FLIP = 12,     /* over and over */
    HERO_LAND_KNEELING = 13,
    HERO_STAND_WEAK = 14, /* in place of HERO_STAND at less than 15% of the HP */
    HERO_FLUTTER = 15     /* runs in the air */
};

/* SPRITE_MARIO_LOOK, SPRITE_LUIGI_LOOK: turned to a side */
enum LookAction
{
    LOOK_BACK = 0,
    LOOK_BACK_RIGHT = 1,
    LOOK_RIGHT = 2,
    LOOK_FRONT_RIGHT = 3,
    LOOK_FRONT = 4
};

/* SPRITE_MARIO_WIN, SPRITE_LUIGI_WIN */
enum WinAction
{
    WIN_SPIN = 0,

    /* the pose at the end, by his last attack (enum AttackKind) */
    WIN_POSE_JUMP = 1,
    WIN_POSE_HAMMER = 2,
    WIN_POSE_HAND = 3,

    /* a new level */
    WIN_LAND = 4,
    WIN_WAIT = 5, /* for the choice of the bonus */
    WIN_POSE_LEVEL = 6
};

/* SPRITE_LEVEL_UP_LAKITU */
enum LakituAction
{
    LAKITU_WAIT = 0,
    LAKITU_PULL_UP = 1,
    LAKITU_LET_DOWN = 2
};

/* SPRITE_MARIO_ITEM, SPRITE_LUIGI_ITEM */
enum HeroItemAction
{
    ITEM_HOLD_OUT = 0,
    ITEM_HOLD_OUT_DRINK = 1,
    ITEM_THROW_UP = 2, /* above his own mouth */
    ITEM_POUR_UP = 3,

    ITEM_POUR_OVER = 4, /* to the other bro */
    ITEM_THROW_OVER = 5,
    ITEM_CHEW = 8,
    ITEM_OPEN_MOUTH = 9,
    ITEM_FEEL_STRONG = 10,
    ITEM_FEEL_BETTER = 11
};

/* SPRITE_MARIO_REVIVE, SPRITE_LUIGI_REVIVE: the one who lies there (1, 2) and the one who helps */
enum ReviveAction
{
    REVIVE_OPEN_MOUTH = 1,
    REVIVE_SWALLOW = 2,
    REVIVE_LAND = 4,
    REVIVE_GIVE = 5
};

/* SPRITE_MARIO_KO, SPRITE_LUIGI_KO: the one who goes down, and what the other one does about it */
enum KoAction
{
    KO_COLLAPSE = 0,
    KO_LIE = 1,
    KO_SHOCKED = 2,
    KO_HURRY_OVER = 3, /* jumps to him */
    KO_LIFT = 4,       /* takes him on his back */
    KO_PUT_DOWN = 5,

    KO_JUMP_HOME = 6,
    KO_TIP_CAP = 7,
    KO_WINK = 8,
    KO_LIFTED = 9,
    KO_LET_DOWN = 10,
    KO_DROP = 11, /* off the back of the one who is hit */
    KO_DROP_COLLAPSE = 12
};

/* SPRITE_MARIO_DOWN, SPRITE_LUIGI_DOWN and SPRITE_MARIO_TRIPPED, SPRITE_LUIGI_TRIPPED */
enum DownAction
{
    DOWN_STAGGER = 0, /* until he can act again */
    DOWN_SPIN = 1,    /* the hit that did it */
    DOWN_RECOVER = 2,
    TRIPPED_SIT = 0,
    TRIPPED_SLIP = 1
};

/* SPRITE_MARIO_HINT, SPRITE_LUIGI_HINT */
enum HintAction
{
    HINT_THINK = 0,
    HINT_TELL = 1,
    HINT_SHOW = 2, /* what he means */
    HINT_CHEER = 3
};

/* SPRITE_MARIO_FLEE, SPRITE_LUIGI_FLEE and those of the two with one on the other's back; the hop backwards
 * is the first step of FLEE_RUN */
enum FleeAction
{
    FLEE_LOOK_BACK = 0, /* after a hop */
    FLEE_RUN = 1,
    FLEE_SPRINT = 2, /* after a press of the button */
    FLEE_STUMBLE = 3
};

/* SPRITE_MARIO_HAMMER, SPRITE_LUIGI_HAMMER: the solo attack, and before the Bros. Attacks */
enum HammerAction
{
    HAMMER_RAISE = 0,
    HAMMER_HOLD = 1,
    HAMMER_STRIKE = 2,
    HAMMER_BREAK = 3, /* too late: he swings the handle without the head */
    HAMMER_LEAN = 4,  /* on it, after the blow */

    HAMMER_PUT_AWAY = 5,
    HAMMER_WAIT = 6,           /* one picture of HAMMER_HOLD */
    MARIO_HAMMER_BOUNCE = 7,   /* it bounces back from what it hits */
    MARIO_HAMMER_POUND = 9,    /* on Luigi's head */
    LUIGI_HAMMER_SLOW_DOWN = 8 /* after Cyclone Bros. */
};

/* SPRITE_MARIO_DODGE_HAMMER, SPRITE_LUIGI_DODGE_HAMMER and those of the two with one on the other's back */
enum HammerPose
{
    HAMMER_POSE_RAISE = 0,
    HAMMER_POSE_UP = 1,
    HAMMER_POSE_SWING = 2,
    HAMMER_POSE_REST = 3, /* after the swing */
    HAMMER_POSE_DOWN = 4, /* puts it away */
    HAMMER_POSE_DROP = 5, /* it got too heavy */
    HAMMER_POSE_WAIT = 6  /* carrying the other bro: staggers before the swing */
};

/* SPRITE_MARIO_HAND, SPRITE_LUIGI_HAND: Firebrand and Thunderhand */
enum HandAction
{
    HAND_RAISE = 0,
    HAND_THROW = 1,
    HAND_FAIL = 2,             /* burns or shocks himself */
    LUIGI_HAND_REACH_OVER = 3, /* Thunder Bros., too late: walks to Mario with the spark */
    LUIGI_HAND_SHOCK = 4       /* touches him */
};

/* SPRITE_MUSHROOM */
enum MushroomAction
{
    MUSHROOM_SHOW = 0,
    MUSHROOM_DROP = 1 /* into the mouth of the one who lies there */
};

/* SPRITE_ITEM: the picture of the item flies to the bro; what is in a bottle comes out as a drop. */
enum ItemPictureAction
{
    ITEM_PICTURE_WHOLE = 0,
    ITEM_PICTURE_DROP_RISES = 1,
    ITEM_PICTURE_DROP_FALLS = 2
};

/* SPRITE_SWING_MARKER; the button only as a help (World.showButtons) */
enum SwingMarkerAction
{
    SWING_MARKER_WITH_BUTTON = 0,
    SWING_MARKER_NOW_WITH_BUTTON = 1, /* in the moment to press */
    SWING_MARKER_CIRCLE = 2,
    SWING_MARKER_NOW = 3
};

/* SPRITE_DRINK: the last drop out of the bottle */
enum DrinkAction
{
    DRINK_DRIP = 1,
    DRINK_POUR = 3,
    DRINK_POUR_OVER = 4
};

/* SPRITE_FLAME, SPRITE_SPARK: over the hand */
enum HandLightAction
{
    HAND_LIGHT_GROW = 0,
    HAND_LIGHT_FULL = 1
};

/* SPRITE_FIRE_BALL */
enum FireBallAction
{
    FIRE_BALL_BURN = 0, /* a flame on the one it has hit */
    FIRE_BALL_FLY = 1,  /* the first of six sizes, each with an action to grow (even) and one to stay */
    FIRE_BALL_FLY_2 = 3,
    FIRE_BALL_FLY_3 = 5,
    FIRE_BALL_FLY_4 = 7,
    FIRE_BALL_FLY_5 = 9,
    FIRE_BALL_BIGGEST = 11
};

/* The actions from here on are those of the Bros. Attacks. SPRITE_MARIO_SPLASH, SPRITE_LUIGI_SPLASH: */
enum SplashAction
{
    MARIO_SPLASH_VAULT = 1, /* off Luigi's back */
    MARIO_SPLASH_SIT_DROP = 2,
    MARIO_SPLASH_SPIN = 3,
    MARIO_SPLASH_SPREAD = 4, /* dives alone, his arms spread */
    MARIO_SPLASH_WHEEL = 5,  /* the two hold each other's feet and roll */
    MARIO_SPLASH_TURN_DOWN = 6,
    MARIO_SPLASH_DIVE = 7,
    MARIO_SPLASH_TURN_BACK = 8,
    MARIO_SPLASH_SPIN_FAST = 9,

    MARIO_SPLASH_DRILL_OFF = 10, /* spins like a top, away from the enemy */
    MARIO_SPLASH_DRILL = 11,     /* into it */
    MARIO_SPLASH_FLAIL = 12,
    MARIO_SPLASH_LEAP = 14,

    LUIGI_SPLASH_BEND = 0,
    LUIGI_SPLASH_BRACE = 1,
    LUIGI_SPLASH_SPIN_UP = 2,
    LUIGI_SPLASH_WHEEL = 3,
    LUIGI_SPLASH_TURN_DOWN = 4,
    LUIGI_SPLASH_DIVE = 5,
    LUIGI_SPLASH_CATCH = 6,
    LUIGI_SPLASH_TOSS = 7
};

/* SPRITE_MARIO_BOUNCE, SPRITE_LUIGI_BOUNCE: for 2 to 5 one stands on the hands of the other */
enum BounceAction
{
    MARIO_BOUNCE_TOSS = 0,
    MARIO_BOUNCE_LEAP = 1,

    BOUNCE_PAIR_JOIN = 2,
    BOUNCE_PAIR_BOUNCE = 3,
    BOUNCE_PAIR_JUMP = 4,
    BOUNCE_PAIR_FALL = 5,

    LUIGI_BOUNCE_FLAP = 0, /* over Mario */
    LUIGI_BOUNCE_LAND = 1,
    LUIGI_BOUNCE_LOW_JUMP = 6,
    LUIGI_BOUNCE_HIGH_JUMP = 7
};

/* SPRITE_MARIO_SWING, SPRITE_LUIGI_SWING */
enum SwingAction
{
    MARIO_SWING_REACH = 0,
    LUIGI_SWING_LEAP = 0, /* into Mario's hands */
    LUIGI_SWING_FLY = 1,

    SWING_SPIN = 2,
    SWING_SPIN_FAST = 3,
    SWING_SPIN_FASTEST = 4,
    SWING_THROW = 5,

    MARIO_SWING_MISS = 6,    /* looks where Luigi is */
    MARIO_SWING_STRETCH = 8, /* Luigi pulls him along */
    MARIO_SWING_TRAIL = 9,
    MARIO_SWING_AIR_SPIN = 10,
    MARIO_SWING_AIR_SPIN_FAST = 11,
    MARIO_SWING_REACH_UP = 12,

    LUIGI_SWING_KICK_OFF = 6,
    LUIGI_SWING_CRASH = 7, /* on his head, past Mario's hands */
    LUIGI_SWING_SIT_DAZED = 8,
    LUIGI_SWING_SLIP_UP = 10, /* let go too early: flies up, level and down */
    LUIGI_SWING_SLIP_LEVEL = 11,
    LUIGI_SWING_SLIP_DOWN = 12,
    LUIGI_SWING_FLIP_OFF = 13,
    LUIGI_SWING_AIR_SPIN = 14,
    LUIGI_SWING_AIR_SPIN_FAST = 15,
    LUIGI_SWING_REACH_DOWN = 16
};

/* SPRITE_MARIO_CHOPPER, SPRITE_LUIGI_CHOPPER */
enum ChopperAction
{
    MARIO_CHOPPER_WHIRL = 1,       /* the hammer round himself */
    MARIO_CHOPPER_DROP_HANDLE = 2, /* the head has come off */
    MARIO_CHOPPER_FLY = 3,         /* behind the hammer */
    MARIO_CHOPPER_FALL_FLAT = 5,
    MARIO_CHOPPER_GET_UP = 6,
    MARIO_CHOPPER_CARRIED = 8, /* on Luigi's head, as he slips */
    MARIO_CHOPPER_SWING_DOWN = 9,
    MARIO_CHOPPER_RISE = 10, /* the hammer over his shoulder */
    MARIO_CHOPPER_RISE_LOW = 11,

    LUIGI_CHOPPER_POUNDED_IN = 1, /* into the ground */
    LUIGI_CHOPPER_IN_GROUND = 2,
    LUIGI_CHOPPER_SPIN_OUT = 3,
    LUIGI_CHOPPER_POP_UP = 4,
    LUIGI_CHOPPER_KNOCKED_FLAT = 6,
    LUIGI_CHOPPER_GET_UP = 7,

    LUIGI_CHOPPER_HOP = 8,
    LUIGI_CHOPPER_DASH = 9,
    LUIGI_CHOPPER_LOOK_OUT = 10, /* of the hole */
    LUIGI_CHOPPER_LAUGH = 11,
    LUIGI_CHOPPER_CLIMB_OUT = 12,
    LUIGI_CHOPPER_HOP_OUT = 13,

    LUIGI_CHOPPER_LOOK_ROUND = 14,
    LUIGI_CHOPPER_FALL_FLAT = 15,
    LUIGI_CHOPPER_CARRY = 16,
    LUIGI_CHOPPER_JUMP_OUT = 17
};

/* SPRITE_MARIO_KNOCKBACK, SPRITE_LUIGI_KNOCKBACK: Mario is the ball. Cyclone Bros. starts with them, too. */
enum KnockbackAction
{
    KNOCKBACK_SPIN_OVER = 0, /* to his place, his arms up */

    MARIO_KNOCKBACK_FLATTENED = 2,
    MARIO_KNOCKBACK_BOUNCE = 3, /* rolled up */
    MARIO_KNOCKBACK_SHOOT = 4,  /* off the hammer */
    MARIO_KNOCKBACK_ROLL = 5,
    MARIO_KNOCKBACK_TUCK = 6,
    MARIO_KNOCKBACK_LAND = 7,
    MARIO_KNOCKBACK_STAND = 8,
    MARIO_KNOCKBACK_COWER = 9,
    MARIO_KNOCKBACK_STAGGER = 10, /* Luigi's hammer pushes him */
    MARIO_KNOCKBACK_FALL_FLAT = 11,

    LUIGI_KNOCKBACK_WHIRL = 1, /* the hammer over his head */
    LUIGI_KNOCKBACK_POUND = 2,
    LUIGI_KNOCKBACK_TURN = 3, /* once round, for more swing */
    LUIGI_KNOCKBACK_BAT = 4,
    LUIGI_KNOCKBACK_BREAK = 6, /* the head of the hammer comes off */
    LUIGI_KNOCKBACK_SWING_HANDLE = 7,
    LUIGI_KNOCKBACK_LOSE_HAMMER = 8,
    LUIGI_KNOCKBACK_HOLD = 10,
    LUIGI_KNOCKBACK_BAT_AGAIN = 11,
    LUIGI_KNOCKBACK_LIFT = 12 /* the hammer, after a pound */
};

/* SPRITE_MARIO_CYCLONE, SPRITE_LUIGI_CYCLONE: Mario, still flat, whirls Luigi and his hammer round. Both do
 * the same. */
enum CycloneAction
{
    CYCLONE_SPIN = 0,
    CYCLONE_SPIN_FAST = 1,
    CYCLONE_SPIN_FASTEST = 2,
    CYCLONE_STOP = 4,

    CYCLONE_LIFT = 5, /* Luigi and the hammer over his head */
    CYCLONE_HOLD_UP = 6,
    CYCLONE_POUND = 7,
    CYCLONE_POUND_BREAK = 8, /* the head of the hammer comes off */
    CYCLONE_SPIN_SLOW = 9,
    CYCLONE_STRETCH = 10 /* Mario gets his size back */
};

/* SPRITE_MARIO_FIRE, SPRITE_LUIGI_FIRE */
enum FireAction
{
    MARIO_FIRE_RAISE_HAND = 0,
    MARIO_FIRE_HOLD = 1,
    MARIO_FIRE_THROW = 2, /* at Luigi, behind him */
    MARIO_FIRE_LOOK_ROUND = 3,
    MARIO_FIRE_CROUCH = 4,
    MARIO_FIRE_BURNT = 5,
    MARIO_FIRE_LEAN_BACK = 7,

    MARIO_FIRE_WIND_UP = 8,
    MARIO_FIRE_SLAP = 9,  /* the ball down on the enemies */
    MARIO_FIRE_HANG = 10, /* in the air after it */
    MARIO_FIRE_MISS = 11,
    MARIO_FIRE_MISS_FALL = 12,

    LUIGI_FIRE_NOTICE = 0, /* that he burns */
    LUIGI_FIRE_PANIC = 1,
    LUIGI_FIRE_RUN = 2,
    LUIGI_FIRE_RUN_SMOKING = 3
};

/* SPRITE_MARIO_THUNDER, SPRITE_LUIGI_THUNDER and SPRITE_THUNDER_GLOW */
enum ThunderAction
{
    MARIO_THUNDER_SHOCKED = 0,

    LUIGI_THUNDER_GLOW = 1,
    LUIGI_THUNDER_STEP_UP = 2, /* on Mario's head */
    LUIGI_THUNDER_STAND = 3,
    LUIGI_THUNDER_LEAP = 4,
    LUIGI_THUNDER_DIVE = 5, /* touches the enemy himself */
    LUIGI_THUNDER_DIVE_OFF = 6,
    LUIGI_THUNDER_HOVER = 7,
    LUIGI_THUNDER_THROW = 8,

    LUIGI_THUNDER_THROW_ON = 9,
    LUIGI_THUNDER_RISE = 10,
    LUIGI_THUNDER_SHOCKED = 11,
    LUIGI_THUNDER_POUNDED_IN = 12,
    LUIGI_THUNDER_IN_GROUND = 13,
    LUIGI_THUNDER_STUMBLE = 14,
    LUIGI_THUNDER_FALL_FLAT = 15,

    LUIGI_THUNDER_POP_OUT = 16,
    LUIGI_THUNDER_JUMP = 17,
    LUIGI_THUNDER_POP_OUT_SHOCKED = 18,
    LUIGI_THUNDER_RISE_SHOCKED = 19
};

#endif /* GUARD_STRUCT_HERO_SPRITE_H */
