#ifndef GUARD_MARIO_BROS_ACTOR_H
#define GUARD_MARIO_BROS_ACTOR_H

#include "global.h"

/* "None" as an index in gMb.actors, as a byte and as a halfword. mb_actor_spawn returns the second when all
 * places are taken. BUG: most of its callers test for the first one, so they do not notice that. */
#define NO_ACTOR     0xFF
#define NO_ACTOR_U16 0xFFFF

#define NO_PLAYER 0xFF /* a player's number: nobody */

struct MbActor;
struct MbPlayer;

/* MbActor.kind and gMb.actorKinds: index + 1 into gActorUpdateTable */
enum MbActorKind
{
    ACTOR_NONE = 0,
    ACTOR_KOOPA = 1, /* battle; a hit from below leaves its shell */
    ACTOR_SIDESTEPPER = 2,
    ACTOR_FIGHTER_FLY = 3,
    ACTOR_BOWSER = 4, /* battle */
    ACTOR_SHELL = 5,
    ACTOR_SPINY = 6,

    ACTOR_COIN = 7,
    ACTOR_TRASH_CAN = 8,
    ACTOR_FREEZIE = 9,
    ACTOR_BUMPED_FLOOR = 10, /* the piece of a floor that a player hits from below */

    ACTOR_FIREBALL = 11,
    ACTOR_PIPE = 12, /* the mouth of a pipe, moves while somebody goes through */
    ACTOR_POW = 13,
    ACTOR_FISH_BONE = 14,
    ACTOR_EGG = 15,
    ACTOR_HEART = 16,
    ACTOR_STAR = 17,
    ACTOR_FLAME = 18, /* of Bowser */
    ACTOR_ICICLE = 19
};

typedef void MbActorFn(struct MbActor *actor);

/* The variables that only one kind of actor needs, a heap block of its own */
struct MbEggWork
{
    s32 fade;                /* of the broken egg, 24.8: it blinks at every full step */
    struct MbPlayer *player; /* who carries it or has thrown it */
};

/* MbActor.work of a Sidestepper */
struct MbSidestepperWork
{
    u8 angry; /* it was hit once and is faster; the next hit knocks it over */
};

/* MbActor.work of a bumped floor */
struct MbBumpWork
{
    u8 cell; /* the cell in the middle, comes back at the end */
};

/* MbActor.work of a coin */
struct MbCoinWork
{
    u8 player;    /* who has hit the floor or the POW block below it */
    u8 number;    /* battle: how many coins he has with this one */
    u8 fromField; /* it was a coin that lies on the field in a bonus stage */
};

/* MbActor.work of a trash can */
struct MbCanWork
{
    u8 unused0;              /* only cleared */
    u8 hasItem;              /* the player who has just fallen into it finds something */
    u8 wobble;               /* enum MbCanWobble */
    struct MbPlayer *inside; /* who has fallen into it */
    struct MbPlayer *onLid;  /* who stands on it */
    u16 opened : 1;          /* it is open because of a player who was thrown */
    u16 timer  : 10;         /* until the lid opens or closes */
};

/* MbActor.work of a Freezie */
struct MbFreezieWork
{
    u8 player; /* who has hit it */
};

/* MbActor.work of a fireball */
struct MbFireballWork
{
    u8 kind;   /* enum MbFireballKind */
    u16 age;   /* frames in the air; before that: how often it has flickered */
    u8 player; /* who has put it out, or NO_PLAYER */
};

/* MbActor.work of a heart and of a star: how it blinks before it goes */
struct MbHeartWork
{
    s32 phase; /* 24.8: it changes at every full step */
    s32 speed;
    u8 wasOdd; /* the step in the last frame */
};

/* MbActor.work of a fish bone */
struct MbFishBoneWork
{
    struct MbPlayer *player; /* who has it on the head */
};

/* MbActor.work of a POW block */
struct MbPowWork
{
    struct MbPlayer *player; /* who hits, carries or has thrown it */
};

/* MbActor.work of a shell */
struct MbShellWork
{
    u8 fromCan; /* a player has found it in a trash can: it is gone when it reaches the lower pipe */
    struct MbPlayer *player; /* who carries it or has just thrown it */
    u8 hits;                 /* what it has run into since it slides, every time the sound is higher */
};

/* MbActor.work of Bowser */
struct MbBowserWork
{
    u8 unused0; /* only set: 1 */
    u8 unused1;
    u8 unused2; /* only set: 3 */
    u32 unused4[3];
    u16 flame; /* index in gMb.actors while he breathes fire, otherwise NO_ACTOR */
};

/* An enemy, a coin or another thing that moves over the playing field (gMb.actors) */
struct MbActor
{
    /* 00 */ u16 kind;  /* enum MbActorKind, the same as in gMb.actorKinds */
    /* 02 */ u16 index; /* into gMb.actors */
    /* 04 */ u8 state;
    /* 06 */ u16 tile; /* 0: not drawn */

    /* 08 */ u8 priority  : 2;
    /* 08 */ u8 goesRight : 1; /* a pipe: the one on the right side */
    /* 08 */ u8 onBack    : 1; /* a player can kick it off the field */
    /* 08 */ u8 objMode   : 2;
    /* 08 */ u8 isThing   : 1; /* a shell, an icicle that is still small: mb_player_touch_thing */
    /* 08 */ u8 fromRight : 1; /* came out of the right pipe */

    /* anger: faster and in another colour after every rest on its back; a Freezie: its floor, from 1 on */
    /* 09 */ u8 anger       : 3;
    /* 09 */ u8 kicked      : 1; /* a player has kicked it off the field */
    /* 09 */ u8             : 4;
    /* 0A */ u8 hFlip       : 1;
    /* 0A */ u8 vFlip       : 1;
    /* 0A */ u8 inAir       : 1;
    /* 0A */ u8 palette     : 4;
    /* 0A */ u8 untouchable : 1;

    /* 0B */ u8 frameTimer;
    /* 0C */ u8 frame;
    /* 10 */ s32 x; /* 24.8 */
    /* 14 */ s32 y;
    /* 18 */ s32 vx;
    /* 1C */ s32 vy;

    /* 20 */ u8 boxX; /* its touch box: the middle relative to the position and the half size */
    /* 21 */ u8 boxY;
    /* 22 */ u8 boxW;
    /* 23 */ u8 boxH;

    /* 24 */ u16 timer;
    /* 26 */ u8 edgeTimer;  /* frames that it is hidden on the way from one side of the field to the other */
    /* 27 */ u8 tauntState; /* after it has caught a player */
    /* 28 */ u8 kickedState;
    /* 29 */ s8 shakeX; /* pixels, only for drawing */

    /* 2C */ MbActorFn *onBump;    /* a player has hit the floor below it */
    /* 30 */ MbActorFn *onPow;     /* the POW block shakes the field */
    /* 34 */ MbActorFn *onLastOne; /* the other enemies are gone */

    /* 38 */ union
    {
        void *any;
        struct MbEggWork *egg;
        struct MbCanWork *can;
        struct MbShellWork *shell;
        struct MbPowWork *pow;
        struct MbSidestepperWork *sidestepper;
        struct MbCoinWork *coin;
        struct MbFireballWork *fireball;
        struct MbFishBoneWork *fishBone;
        struct MbHeartWork *heart;
        struct MbBumpWork *bump;
        struct MbFreezieWork *freezie;
        struct MbBowserWork *bowser;
    } work;
};

extern const struct MbActor gActorTemplate;
extern MbActorFn *const gActorUpdateTable[19]; /* enum MbActorKind - 1 */
extern const s16 gSpriteRotations[8][4];       /* matrices of the sprites: steps of 45 degrees */

void mb_init_actors(void);
void mb_reset_actor(struct MbActor *actor);
void mb_update_actors(void);

#endif /* GUARD_MARIO_BROS_ACTOR_H */
