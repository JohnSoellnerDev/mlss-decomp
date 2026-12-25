#ifndef GUARD_STRUCT_ACTOR_H
#define GUARD_STRUCT_ACTOR_H

#include "global.h"
#include "struct/actor_touch_flags.h"
#include "struct/map_units.h"

/* Actor.statusArg */
struct ActorStatusArg
{
    u8 value : 7;
    u8 keep  : 1; /* set by the script: the next attack doesn't clear hitStatus */
} __attribute__((packed));

/* Actor.mode */
struct ActorMode
{
    u8 savedFlip : 1; /* the sprite's flip while a script turns it */
    u8 side      : 2; /* enum ActorSide */
    u8 hold      : 3; /* not 0: the action is to be broken off */
    u8 noContact : 1; /* touches nothing (actor_load_touch_box) */
    u8 hurt      : 1; /* was hit in this turn */
} __attribute__((packed));

/* ActorMode.side of a battler's body */
enum ActorSide
{
    SIDE_NONE = 0,
    SIDE_HERO = 1,
    SIDE_ENEMY = 2,
    SIDE_OUT = 3 /* defeated or not there */
};

/* a hero or an enemy that is in play */
#define MODE_IS_ACTIVE(mode) ((mode).side == SIDE_HERO || (mode).side == SIDE_ENEMY)
#define ACTOR_ACTIVE(actor)  MODE_IS_ACTIVE((actor)->mode)

/* Actor.showFlags */
struct ActorShowFlags
{
    u8 noPopup     : 1; /* no number popup for the next hit; */
    u8 noPopupNext : 1; /* and the value noPopup gets after it */
    u8 noPose      : 1; /* the same for the pose it is hit in */
    u8 noPoseNext  : 1;
    u8 paused      : 1; /* its state does not run (cmd_pause_active) */
    u8 shadow      : 3; /* which of World.shadows is drawn under it */
} __attribute__((packed));

/* Actor.flags */
struct ActorFlags
{
    u8 noShadow   : 1;
    u8 flatShadow : 1; /* the shadow doesn't shrink with the height */
    u8 ownDepth   : 1; /* the depth of its sprite isn't worked out from its position */
    u8 attached   : 1; /* a part of its owner's object: moved and released with it */
    u8 taskMoves  : 1; /* a task moves it, not battle_actors_step */
    u8 arrived    : 1; /* path_step has reached the end */
    u8 unused6    : 2;
} __attribute__((packed));

/* ActorFlags.arrived until start_motion clears it: the target is absolute, not relative to the position */
#define absTarget arrived

/* What Actor.ground is for the actors that do not fall (as a union it would not match: the compiler reads
 * other fields again after a store into a union) */
/* path_step: the second factor of the arc (the first is dhStep); 0 on a straight way */
#define arcBend    ground
#define spinPos    ground /* what whirls or circles: how far it is, FULL_SPIN once around */
#define throwKind  ground /* what throws, and at whom: every enemy has its own numbers */
#define stayHops   ground /* up to 0: it still hops in place */
#define imagesLeft ground /* the afterimages it still leaves behind */

/* What turns slowly counts its angle in 1/0x100 of the units of gSineTable */
#define FULL_SPIN            0x10000
#define ANGLE_TO_SPIN(angle) ((angle) * 0x100)
#define SPIN_TO_ANGLE(spin)  ((spin) / 256)

struct Attack;
struct OamNode;

/*
 * Four numbers the steps of an actor keep for themselves: first the arguments of the entry that started it
 * (often passed on to the objects it spawns), later whatever its kind needs.
 */
union ActorWork
{
    s32 vars[4];

    struct
    {
        s32 delay;
        s32 speed; /* pixels per frame */
        s32 x;
        s32 spawnId;
    } args;

    /* flies on an arc from (dx, dy, dh) over frames; the height follows curve * (frames from the top)^2 */
    struct
    {
        s32 curve; /* negative */
        s32 frames;
        s32 dx; /* distance to the target (8.8) */
        s32 dy;
    } arc;

    struct
    {
        s32 speed;
        s32 gravity;
    } fall;

    struct
    {
        s32 phase;
        s32 speed;
        s32 gravity;
    } hop;

    struct
    {
        s32 distance; /* how far from the target it stops, in pixels */
        s32 speed;
        s32 fallSpeed;
        s32 gravity;
    } drop;

    struct
    {
        s32 x;
        s32 y;
    } velocity;

    struct
    {
        s32 x;
        s32 y;
        s32 z;
        s32 moved;
    } place;

    struct
    {
        s32 x;
        s32 y;
        s32 moved; /* how far it has slid from there */
    } drift;

    /* moves on the straight line between its target and (x, y) */
    struct
    {
        s32 homeX;
        s32 homeY;
        s32 x;
        s32 y;
    } line;

    /* Ludwig and Roy spinning in their shells */
    struct
    {
        s32 speed;
        s32 path;
        s32 x; /* where he starts; as an argument: 1 for the other way round */
        s32 y;
    } shellSpin;

    struct
    {
        s32 hero; /* PARTY_* of the hero it attacks */
        s32 variant;
    } aim;

    struct
    {
        s32 count;
        s32 hero; /* PARTY_* of the hero it attacks */
    } target;

    struct
    {
        s32 variant;
        s32 frame;
        s32 duration;
    } pick;

    struct
    {
        s32 time;
        s32 speed;
        s32 action;
        s32 side;
    } turn;

    struct
    {
        s32 side;
        s32 count;
        s32 speed;
        s32 step;
    } sway;

    struct
    {
        s32 side;
        s32 speed;
    } roll;

    struct
    {
        s32 kind;
        s32 rotation;
        s32 scale;
    } spin;

    /* the beam of a Laser Snifit */
    struct
    {
        s32 x; /* where the Snifit stands, in pixels from the hero */
        s32 height;
        s32 charge; /* frames */
    } laser;

    /* the ring of a Magikoopa: tilt is the angle it stands at (256 for a full turn; ringLoop: 8.8) */
    struct
    {
        s32 tilt;
        s32 speed; /* 8.8 */
        s32 wait;
        s32 direction; /* 256 for a full turn */
    } ringFall;

    struct
    {
        s32 tilt;
        s32 x; /* the place in front of the hero (8.8) */
        s32 y;
        s32 speed;
    } ringSweep;

    struct
    {
        s32 tilt;
        s32 x;
        s32 y;
        s32 turn; /* added to tilt every frame */
    } ringLoop;

    /* a link of a chain that circles a point */
    struct
    {
        s32 angle; /* 8.8, 256 for a full turn */
        s32 radius;
        s32 centerX;
        s32 centerY;
    } ring;

    /* sprites on a circle around the actor */
    struct
    {
        s32 radius; /* 8.8 */
    } circle;

    /* a snake-like body: its parts circle the point it moves along */
    struct
    {
        s32 radius;
        s32 x;
        s32 y;
        s32 angle;
    } coil;

    struct
    {
        s32 row;
        s32 launched;
        s32 frame;
        s32 loops;
    } sequence;

    struct
    {
        s32 skip;
        s32 unused[2];
        s32 pos;
    } script;

    /* one of the two lightning bolts of Cackletta's soul */
    struct
    {
        s32 index; /* 0: at Mario, 1: at Luigi */
        s32 over;  /* LIGHTNING_OVER_*: which of them fly over their hero */
    } bolt;

    struct
    {
        s32 unused;
        s32 start; /* frames until it moves */
        s32 animSpeed;
        s32 curve;
    } entrance;

    /* a Limbo Bro */
    struct
    {
        s32 falls; /* once on his way */
        s32 speed; /* while he limbos */
        s32 animSpeed;
    } limbo;

    /* icons of the battle display */
    struct
    {
        s32 kind;
        s32 state;
    } icon;

    /* a Koopaling whirls around the bros */
    struct
    {
        s32 level; /* row of gKoopalingWhirlSpeeds */
        s32 clockwise;
        s32 unused;
        s32 flags; /* WHIRL_* */
    } whirl;

    /* Larry, or the ball he plays */
    struct
    {
        s32 x; /* where he plays */
        s32 y;
        s32 unused;
        s32 count; /* times he gathers fire at first, then strokes; of the ball: frames to the next smoke */
    } tennis;

    /* half of one of Wendy's rings */
    struct
    {
        s32 unused[3];
        s32 inFront; /* the half in front of the bro */
    } wendyRing;

    /* Queen Bean */
    struct
    {
        s32 goesHome; /* after the punch */
        s32 unused[2];
        s32 dustTimer;
    } punch;

    /* a Boo, and one of its afterimages */
    struct
    {
        s32 unused[3];
        s32 curve; /* of its height, never negative */
    } swoop;

    struct
    {
        s32 unused[3];
        s32 ends; /* a bro has jumped on the Boo: it does not go on */
    } afterimage;

    /* a hand of Cackletta's soul (or its heart, which hands the first three on) */
    struct
    {
        s32 changesBro; /* aims at the other bro first */
        s32 strikes;    /* still to come */
        s32 unused;
        s32 busy; /* it has touched a bro, or was hit */
    } soulHand;

    /* the ball of Cackletta's soul */
    struct
    {
        s32 lastHit; /* number of the hit after which it bursts */
    } soulBall;

    /* the bean she throws */
    struct
    {
        s32 slot; /* of the Beanie that hatches from it */
        s32 unused[2];
        s32 fall; /* never read */
    } bean;

    /* bros attacks: the hero who swings the hammer; button is the one that has to stay held */
    struct
    {
        s32 wait;  /* frames before the next jump */
        s32 angle; /* 8.8 degrees */
        s32 spin;  /* added to angle every frame */
        s32 button;
    } swing;

    struct
    {
        s32 hits; /* presses in time */
        s32 shots;
        s32 stage;
        s32 waiting;
    } press;

    struct
    {
        s32 presses;
        s32 button; /* the next one to press, A and B in turn */
        s32 unused;
        s32 landed;
    } mash;

    struct
    {
        s32 unused[2];
        s32 presses;
        s32 until; /* progress after which presses no longer count */
    } dash;

    struct
    {
        s32 unused[3];
        s32 joined;
    } partner;

    /* the enemies a bros attack hits one after the other */
    struct
    {
        s32 next; /* World.slots index, -1: none */
        s32 turns;
        s32 tooSoon; /* letting go of the button now makes a bad throw */
        s32 frames;  /* 8.8, until that changes */
    } queue;

    /* a curved path around the hero */
    struct
    {
        s32 hero; /* PARTY_* of the hero it attacks */
        s32 unused;
        s32 frames; /* never read */
        s32 path;   /* row of the table with the path's points */
    } curve;

    struct
    {
        s32 hero;  /* PARTY_* of the hero it attacks */
        s32 shots; /* still to come */
    } beam;

    struct
    {
        s32 step; /* in the first frame: the argument for count */
        s32 speed;
        s32 animSpeed;
        s32 count; /* of drops or threats */
    } eeker;

    /* throws one thing after the other */
    struct
    {
        s32 first; /* index of the hero it starts with */
        s32 next;
        s32 left; /* throws still to come */
    } volley;

    struct
    {
        s32 shots;
        s32 pause; /* frames between them */
    } burst;

    /* waits for a while that chance picks, then attacks */
    struct
    {
        s32 count;
        s32 minWait; /* frames */
        s32 maxWait;
        s32 timer; /* before that: the gravity of its hop */
    } strike;

    struct
    {
        s32 minWait; /* frames */
        s32 waitRange;
        s32 distance; /* how far from the hero it waits, in pixels */
    } ambush;

    struct
    {
        s32 delay; /* frames */
        s32 speed;
        s32 unused;
        s32 variant; /* which of the enemy's two attacks */
    } charge;

    struct
    {
        s32 shots;
        s32 speed;
        s32 pause; /* frames between them */
    } spit;

    struct
    {
        s32 left; /* blows still to come */
        s32 unused[2];
        s32 hero; /* bit 0: the hero whose turn it is */
    } blows;

    /* bobs up and down on its way */
    struct
    {
        s32 speed;
        s32 phase; /* 256 for a full turn */
    } bob;

    /* one of the four sisters */
    struct
    {
        s32 look; /* 0 or 1: which of the two sets of pictures */
        s32 hero; /* PARTY_* of the hero she attacks */
        s32 unused;
        s32 caught;
    } sister;

    /* Fawful's dive */
    struct
    {
        s32 left; /* rounds still to fly */
        s32 halfway;
    } rounds;

    /* Fawful's two beams */
    struct
    {
        s32 way; /* how they sweep, 0 to 3; 4 between the two halves of 3 */
    } beams;

    /* Fawful's ring: count and radius are his, index and angle belong to the balls */
    struct
    {
        s32 count; /* or index */
        s32 faster;
        s32 angle; /* 8.8, 256 for a full turn */
        s32 radius;
    } orbs;

    /* the tail of a Tanoomba that looks like a bro */
    struct
    {
        s32 wasHit; /* by a hammer */
    } tail;

    /* one of Trunkle's shots */
    struct
    {
        s32 crosses; /* changes the row in front of the heroes */
        s32 speed;
    } rowShot;

    /* Trunkle */
    struct
    {
        s32 speed; /* of his shots */
        s32 loops; /* of his arms before he shoots */
    } shoot;

    /* Bowletta's number blocks */
    struct
    {
        s32 hits;
        s32 seconds;
        s32 running;
        s32 effectTimer;
    } countdown;

    /* the Flaret she spits */
    struct
    {
        s32 spot; /* enum SpitSpot */
        s32 rotation;
    } spitBall;

    /* her meteors */
    struct
    {
        s32 wait; /* until the next one; first the number of meteors */
        s32 effectTimer;
        s32 unused;
        s32 hit; /* set by a meteor that comes back; then enum MeteorsGoOn */
    } meteors;

    /* the helper of Cackletta's soul; what he does ends the turn of hers that waits for it */
    struct
    {
        s32 spot; /* where he flies next (enum HelperSpot), but first always 0 */
        s32 fans; /* still to shoot */
        s32 pause;
        s32 shot;
    } helper;

    struct
    {
        s32 outcome; /* enum HelperOutcome */
    } helperWatch;

    /* the beam of a Pillar */
    struct
    {
        s32 speed; /* 1/2 pixel per frame */
    } beamShot;

    /* the dark holes of Cackletta; effectTimer is hers */
    struct
    {
        s32 unused[3];
        struct Sprite *back; /* the half behind the hero who has fallen in */
    } hole;

    struct
    {
        s32 unused[3];
        s32 effectTimer;
    } holes;

    /* what a Spiky Snifit throws: an item (bits 0-6), or a spiked ball if it is negative */
    struct
    {
        s32 item;
    } thrown;

    /* Fawful's sweeping laser; blocks is his, hits and rise belong to a block, angle to the beam */
    struct
    {
        s32 hits;
        s32 unused[2];
        s32 blocks; /* that have not come down yet */
    } laserSweep;

    struct
    {
        s32 unused[3];
        s32 effectTimer; /* frames until the next particles, once the blocks are there */
    } laserCountdown;

    struct
    {
        s32 unused[3];
        s32 rise; /* added to its height every frame */
    } laserBlock;

    struct
    {
        s32 unused[3];
        s32 angle; /* 8.8, 256 for a full turn */
    } sweepLaser;

    /* Dry Bones throwing its head */
    struct
    {
        s32 speed;
        s32 delay;
        s32 distance; /* from the heroes, in pixels */
    } toss;

    /* a Koopaling's fireball */
    struct
    {
        s32 height; /* pixels */
        s32 speed;  /* pixels per frame */
        s32 arcHeight;
        s32 effectTimer;
    } fireball;

    /* a Bullet Bill of Mecha-Blooper; the arguments of the attack come first */
    struct
    {
        s32 unused[3];
        s32 smokeTimer;
    } bullet;

    /* Popple as Rookie throws him */
    struct
    {
        s32 phase; /* 1 he has hit, 2 he was knocked away or missed */
        s32 frames;
        s32 dx;
        s32 curve; /* negative */
    } popple;

    /* the attacker of an egg, and the egg itself */
    struct
    {
        s32 delay;
        s32 unused;
        s32 slot; /* the enemy slot for the Sharpea in the egg, -1 none is free */
        s32 done; /* set in the thrower when the egg is gone */
    } egg;

    /* Trunkle rolling */
    struct
    {
        s32 rotation;
    } tumble;

    /* how often a Super Fly still hops on the spot */
    struct
    {
        s32 unused[3];
        s32 left;
    } hops;

    struct
    {
        s32 unused[3];
        s32 noSecondHit; /* never set */
    } sworm;

    /* the two attacks of a Pestnut, in pixels and pixels per frame */
    struct
    {
        s32 speed;
        s32 aimTime;
    } pestnutRoll;

    struct
    {
        s32 unused;
        s32 fromX; /* where it comes back, seen from the hero */
        s32 speed;
    } pestnutSneak;

    /* Rookie's hammer and his fire */
    struct
    {
        s32 gravity;
        s32 unused[2];
        s32 copies; /* how many more fly behind it */
    } hammer;

    struct
    {
        s32 unused[3];
        s32 puffWait; /* frames until the next puff */
    } fire;

    /* Morton and Roy */
    struct
    {
        s32 waves;
        s32 interval; /* frames between two waves */
        s32 x;        /* where he jumps, in pixels; then the frames of one turn in the air */
        s32 count;
    } quake;

    /* one of their shock waves */
    struct
    {
        s32 radius; /* 8.8 */
        s32 hitTarget;
        s32 hitOther;
    } shockWave;

    /* Cackletta's thunder */
    struct
    {
        s32 windUp; /* it takes the pose for it first */
    } thunder;

    /* the way home of a beaten hero */
    struct
    {
        s32 unused[3];
        s32 left; /* hops, then the frames until it gets up */
    } hopHome;

    /* the ice an Ice Snifit throws */
    struct
    {
        s32 spin; /* per frame; also picks the speed it slides at */
    } iceToss;

    /* half of a Magikoopa's ring */
    struct
    {
        s32 released;
    } ringHalf;

    /* a Malibut's bubble */
    struct
    {
        s32 big;
        s32 x; /* where it came from (8.8) */
        s32 y;
    } bubble;

    /* the heroes run from the battle */
    struct
    {
        s32 x;
        s32 frames;
        s32 stumbles;
    } flee;
};

struct Actor;

/* What obj does when it touches partner; face: where (enum ContactFace). Returns enum
 * ContactResult, which only counts for a jump and a hammer. */
typedef s32 (*ContactHandler)(struct Actor *obj, struct Actor *partner, s32 face);

/* A battle object (0xD0 bytes): positions are 8.8 fixed point, Z is the height. */
struct Actor
{
    struct Actor *next;    /* next entry when listed in World.nodes */
    struct DrawNode *node; /* its entry in the draw list */
    struct Sprite *sprite;

    /* list of extra sprite parts (each node starts with its next pointer); given back on release */
    struct SpriteNode *nodes;
    s32 posX;
    s32 posY;
    s32 posZ; /* drawn height: baseZ + dh while an arc runs */

    /* speed and life of its own point of the list (ACTOR_NODE); most routines use them as counters */
    s16 vx;
    s16 vy;
    s16 vz;
    s16 life;
    s16 count;
    u16 swingTurnDue : 12; /* the hero has not turned yet since the bros whirl (swing_bros.c) */
    u16              : 4;
    struct ActorPart *part; /* the battler it belongs to; pool objects: actor_spawn's parent */
    struct Actor *target;   /* the battler it attacks; the objects it spawns get the same one */

    /* pool objects: the next object of the same owner, chained from the owner's object */
    struct Actor *child;

    union
    {
        /* next object on the world's active list (gWorld->objs, contact_list_add_enemy) */
        struct Actor *activeNext;
        /* the bros' hand attacks: the flame or spark over the hand (solo_hand.c) */
        struct Sprite *handLight;
        /* Cackletta's holes: where they fly (enum HoleSpotByte) */
        const u8 *holeSpot;
        /* pool objects (actor_spawn): the first OAM node draw_nodes_step fills for it */
        struct OamNode *oamStart;
    } link;

    s32 baseX;
    s32 baseY;
    s32 baseZ;  /* height the current jump arc started from */
    s8 boxMinX; /* box around the position, in pixels */
    s8 boxMaxX;
    s8 boxMinZ;
    s8 boxMaxZ;
    s8 boxMinY;
    s8 boxMaxY;
    u8 filler4A[0x4C - 0x4A];
    void (*state)(struct Actor *);
    void (*savedState)(struct Actor *);
    void (*onHit)(struct Actor *); /* its next state when an attack with ATTACK_RUNS_ON_HIT has hit */

    /* by enum ContactKind, what the bro touches it with; unless that one takes care of the contact,
     * CONTACT_BODY runs, too (contact_check_hero) */
    ContactHandler handlers[4];

    void (*onEnd)(struct Actor *); /* ends what it does: at the end of the turn, or when it is released */
    const struct Attack *attack;   /* the one it is carrying out; its extra objects get it, too */
    u16 returnSprite;
    u16 returnAction;

    s8 drawGroup;
    s8 drawDepth; /* within the group */
    struct ActorMode mode;
    struct ActorTouchFlags touchFlags;
    struct ActorShowFlags showFlags;
    struct ActorFlags flags;

    s16 motionStart; /* start_motion: frames of the move, or 0 to work them out from motionSpeed */
    s16 motionSpeed; /* start_motion: speed when motionStart is 0 */
    s16 progress;    /* how much of motionLeft one frame of motion_step covers */
    s32 motionLeft;  /* time of the move left, 8.8 frames (0: arrived) */
    s32 targetX;     /* where start_motion moves the actor (8.8), or PATH_ENDS */
    s32 targetY;
    s32 targetZ;

    u16 baseSpeed; /* what a script starts its moves with */
    s16 arcHeight; /* height of a jump arc set up by path_set_end / path_set_jump_speed */
    s32 dhStep;    /* vertical velocity, added to dh every step */
    s32 ground;    /* where it lands: the height it falls down to (8.8); it has other names, too, see above */
    union ActorWork work;
    s16 timer; /* frames in the current state; path_step keeps the progress before its last step here */

    union
    {
        s16 dx;     /* arc flight: start x, y, z in whole units; else often a speed */
        s16 count;  /* frames in the current state, of those that do not fly */
        u16 timing; /* hero moves: frames or repeats in bits 0-11, TIMING_RESULT above */
    } __attribute__((packed)) u;

    s16 dy;
    s16 dh;                 /* height offset above baseZ; negative once the arc is falling */
    struct Actor *attacker; /* 0xB4: object that last hit this actor */
    u16 hitEffect;          /* the effect that shows the hit; for a bro his sprite for it */
    u16 damage;             /* 0xBA: hit/popup value */
    s16 popupX;             /* where its number popup starts, in pixels */

    union
    {
        s16 start;
        u8 shown; /* 1 while number_popup shows the number */
    } __attribute__((packed)) popupY;

    s16 popupZ;
    u8 popupKind;
    s8 ofsX; /* offset (pixels) of the point others aim at */
    s8 ofsY;
    s8 ofsZ;       /* height of its top above posZ: number popups and markers are raised by it */
    u8 restAction; /* REST_ACTION */
    s8 biasX;

    /* the status its next hit inflicts (bits of ActorPart.status, 0: none), and what status_inflict gets with
     * it; actor_spawn copies them from the owner's object */
    u16 hitStatus;
    u16 statusExtra;
    struct ActorStatusArg statusArg; /* most often the chance in percent */
    u8 fillerCD[0xD0 - 0xCD];
};

/* Hands the entry's arguments on to an object the actor spawned */
static inline void pass_work(struct Actor *to, const struct Actor *from)
{
    to->work.vars[0] = from->work.vars[0];
    to->work.vars[1] = from->work.vars[1];
    to->work.vars[2] = from->work.vars[2];
    to->work.vars[3] = from->work.vars[3];
}

/* Actor.u.timing, bits 12-15: how the button press that a hero's move waits for turned out */
enum TimingResult
{
    TIMING_PENDING = 0,
    TIMING_MISSED = 1,
    TIMING_HIT = 2,
    TIMING_ADVANCED = 3 /* in time, but the button that leads on to the advanced form */
};

/* The actor's side (enum ActorSide) as a word */
static inline u32 actor_side(struct Actor *actor)
{
    return actor->mode.side;
}

static inline s16 actor_progress(struct Actor *actor)
{
    return actor->progress;
}

#define TIMING_COUNT(actor)              ((actor)->u.timing & 0xFFF)
#define TIMING_RESULT(actor)             ((actor)->u.timing >> 12)
#define SET_TIMING_RESULT(actor, result) ((actor)->u.timing = TIMING_COUNT(actor) | ((result) << 12))

/* The position in whole pixels: the arguments x, y and z of a call */
#define POS_PX(actor)  TO_PIXELS((actor)->posX), TO_PIXELS((actor)->posY), TO_PIXELS((actor)->posZ)
#define BASE_PX(actor) TO_PIXELS((actor)->baseX), TO_PIXELS((actor)->baseY), TO_PIXELS((actor)->baseZ)

/* The point of it others aim at (ofsX, ofsY, ofsZ), in whole pixels, too */
#define AIM_X(actor)  (TO_PIXELS((actor)->baseX) + (actor)->ofsX)
#define AIM_Y(actor)  (TO_PIXELS((actor)->baseY) + (actor)->ofsY)
#define AIM_Z(actor)  (TO_PIXELS((actor)->baseZ) + (actor)->ofsZ)
#define AIM_PX(actor) AIM_X(actor), AIM_Y(actor), AIM_Z(actor)

/* The moves along a path (path_set_end, path_step) keep both ends of an axis, in pixels, in targetX, targetY
 * and targetZ: PATH_ENDS(actor->targetX) */
struct PathEnds
{
    s16 from;
    s16 to;
};

#define PATH_ENDS(target) ((struct PathEnds *)&(target))

/* the same as values */
#define PATH_TO(target)        ((target) >> 16)
#define PATH_FROM(target)      ((s16)(target))
#define PATH_BETWEEN(from, to) (((to) << 16) | ((from) & 0xFFFF))

/* Actor.progress at the end of a path, and the start of one that takes `frames` frames at normal speed */
#define PATH_END 0x4000

#define START_PATH(actor, frames)                     \
    {                                                 \
        (actor)->motionStart = DIV(PATH_END, frames); \
        (actor)->progress = 0;                        \
        (actor)->flags.arrived = 0;                   \
    }

/* the way to the target leads left (or straight up or down): its sprite is to be mirrored */
#define PATH_GOES_LEFT(actor) (PATH_ENDS((actor)->targetX)->from >= PATH_ENDS((actor)->targetX)->to)

/* An actor starts its own list of extra sprite positions: nodes, posX, posY, posZ and the fields up to
 * swingTurnDue are laid out like a struct SpriteNode */
#define ACTOR_NODE(actor) ((struct SpriteNode *)&(actor)->nodes)

#endif /* GUARD_STRUCT_ACTOR_H */
