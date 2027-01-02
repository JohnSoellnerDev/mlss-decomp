#ifndef GUARD_STRUCT_ACTOR_H
#define GUARD_STRUCT_ACTOR_H

#include "global.h"
#include "struct/map_units.h"
#include "struct/sprite_node.h"
#include "system/ram_routines.h"

/* Actor.side of a battler's body */
enum ActorSide
{
    SIDE_NONE = 0,
    SIDE_HERO = 1,
    SIDE_ENEMY = 2,
    SIDE_OUT = 3 /* defeated or not there */
};

/* Actor.contact: the part of a hero (or of what the hero uses) an attacker touches; it picks
 * the attacker's handler (Actor.handlers) */
enum ContactKind
{
    CONTACT_BODY = 0,
    CONTACT_JUMP = 1, /* the hero comes down from a jump */
    CONTACT_HAMMER = 2
};

/* What a handler for a jump or a hammer returns */
enum ContactResult
{
    CONTACT_IGNORED = -1, /* nothing else happens now */
    CONTACT_PARRIED = 0,  /* the bro has fended the attack off; it leaves the list of active objects */
    CONTACT_HITS = 1      /* the attack hits him: handlers[CONTACT_BODY] runs, too */
};

/* Where the box of another actor meets one's own (actors_touch) */
enum ContactFace
{
    FACE_NONE,  /* they don't touch */
    FACE_RIGHT, /* the other one is on the right */
    FACE_LEFT,
    FACE_TOP,
    FACE_BOTTOM,
    FACE_FRONT, /* nearer to the player */
    FACE_BACK,
    FACE_UNKNOWN = 0xFF /* the attack hits without a contact (enemy_attack_hit) */
};

/* What turns slowly counts its angle in 1/0x100 of the units of gSineTable */
#define FULL_SPIN 0x10000

struct ActorPart;
struct Attack;
struct OamNode;
struct Sprite;

/* Actor.work: four numbers the steps of an actor keep for themselves, first the arguments of the entry that
 * started it (often passed on to the objects it spawns), later whatever its kind needs. The enums name the
 * places; those of a single kind of enemy are in its file. */

enum ArgsWork
{
    ARG_DELAY,
    ARG_SPEED, /* pixels per frame */
    ARG_X,
    ARG_SPAWN_ID
};

/* flies on an arc from (dx, dy, dh) over frames; the height follows curve * (frames from the top)^2 */
enum ArcWork
{
    ARC_CURVE, /* negative */
    ARC_FRAMES,
    ARC_DX, /* distance to the target (8.8) */
    ARC_DY
};

enum FallWork
{
    FALL_SPEED,
    FALL_GRAVITY
};

enum VelocityWork
{
    VELOCITY_X,
    VELOCITY_Y
};

enum PlaceWork
{
    PLACE_X,
    PLACE_Y,
    PLACE_Z,
    PLACE_MOVED
};

/* moves on the straight line between its target and (x, y) */
enum LineWork
{
    LINE_HOME_X,
    LINE_HOME_Y,
    LINE_X,
    LINE_Y
};

enum AimWork
{
    AIM_HERO, /* PARTY_* of the hero it attacks */
    AIM_VARIANT
};

enum TargetWork
{
    TARGET_COUNT,
    TARGET_HERO /* PARTY_* of the hero it attacks */
};

enum PickWork
{
    PICK_VARIANT,
    PICK_FRAME,
    PICK_DURATION
};

enum TurnWork
{
    TURN_TIME,
    TURN_SPEED,
    TURN_ACTION,
    TURN_SIDE
};

/* sprites on a circle around the actor */
enum CircleWork
{
    CIRCLE_RADIUS /* 8.8 */
};

/* icons of the battle display */
enum IconWork
{
    ICON_KIND,
    ICON_STATE
};

/* a hand of Cackletta's soul (or its heart, which hands the first three on) */
enum SoulHandWork
{
    WORK_SOUL_HAND_CHANGES_BRO, /* aims at the other bro first */
    WORK_SOUL_HAND_STRIKES,     /* still to come */
    WORK_SOUL_HAND_UNUSED,
    WORK_SOUL_HAND_BUSY /* it has touched a bro, or was hit */
};

/* the ball of Cackletta's soul */
enum SoulBallWork
{
    SOUL_BALL_LAST_HIT /* number of the hit after which it bursts */
};

/* bros attacks: the hero who swings the hammer; button is the one that has to stay held */
enum SwingWork
{
    WORK_SWING_WAIT,  /* frames before the next jump */
    WORK_SWING_ANGLE, /* 8.8 degrees */
    WORK_SWING_SPIN,  /* added to angle every frame */
    WORK_SWING_BUTTON
};

enum PressWork
{
    PRESS_HITS, /* presses in time */
    PRESS_SHOTS,
    PRESS_STAGE,
    PRESS_WAITING
};

enum PartnerWork
{
    PARTNER_JOINED = 3
};

/* a curved path around the hero */
enum CurveWork
{
    CURVE_HERO,       /* PARTY_* of the hero it attacks */
    CURVE_FRAMES = 2, /* never read */
    CURVE_PATH        /* row of the table with the path's points */
};

enum ChargeWork
{
    CHARGE_DELAY, /* frames */
    CHARGE_SPEED,
    CHARGE_VARIANT = 3 /* which of the enemy's two attacks */
};

enum BlowsWork
{
    BLOWS_LEFT,    /* blows still to come */
    BLOWS_HERO = 3 /* bit 0: the hero whose turn it is */
};

/* Dry Bones throwing its head */
enum TossWork
{
    TOSS_SPEED,
    TOSS_DELAY,
    TOSS_DISTANCE /* from the heroes, in pixels */
};

/* Cackletta's thunder */
enum ThunderWork
{
    THUNDER_WIND_UP /* it takes the pose for it first */
};

/* the heroes run from the battle */
enum FleeWork
{
    FLEE_X,
    FLEE_FRAMES,
    FLEE_STUMBLES
};

struct Actor;

/* What obj does when it touches partner; face: where (enum ContactFace). Returns enum
 * ContactResult, which only counts for a jump and a hammer. */
typedef s32 (*ContactHandler)(Actor *obj, Actor *partner, s32 face);

/* Actor.progress at the end of a path, and the start of one that takes `frames` frames at normal speed */
#define PATH_END 0x4000

void hero_finish_walk(Actor *obj);
void hero_crouch_and_jump(Actor *obj);

/* Takes part in the battle. Almost every step of a bro's move asks this first. The ROM has no trace of a
 * function for it, see battle/bros/hero_moves.h. */
#define IN_PLAY(actor) ((actor)->side == SIDE_HERO || (actor)->side == SIDE_ENEMY)

/* A battle object (0xD0 bytes): positions are 8.8 fixed point, Z is the height. */
struct Actor
{
    /* Its place in the lists and its sprite */
    Actor *next;    /* next entry when listed in World.layers */
    DrawNode *node; /* its entry in the draw list */
    Sprite *sprite;

    /* Its own point: position, speed and life, and the first point of the chain its sprite is drawn at
     * (DrawNode.chain). pos.next: more points, given back on release; pos.z: the drawn height, baseZ + dh while
     * an arc runs. Most routines use the speed, life and count for things of their own. */
    SpriteNode pos;
    ActorPart *part; /* the battler it belongs to; pool objects: actor_spawn's parent */
    Actor *target;   /* the battler it attacks; the objects it spawns get the same one */

    /* pool objects: the next object of the same owner, chained from the owner's object */
    Actor *child;

    union
    {
        /* next object on the world's active list (gWorld->objs, contact_list_add_enemy) */
        Actor *activeNext;
        /* the bros' hand attacks: the flame or spark over the hand (solo_hand.cpp) */
        Sprite *handLight;
        /* Cackletta's holes: where they fly (enum HoleSpotByte) */
        const u8 *holeSpot;
        /* pool objects (actor_spawn): the first OAM node draw_nodes_step fills for it */
        OamNode *oamStart;
    };

    /* Where it is and its box */
    s32 baseX;
    s32 baseY;
    s32 baseZ;  /* height the current jump arc started from */
    s8 boxMinX; /* box around the position, in pixels */
    s8 boxMaxX;
    s8 boxMinZ;
    s8 boxMaxZ;
    s8 boxMinY;
    s8 boxMaxY;

    /* Its states */
    void (*state)(Actor *);
    void (*savedState)(Actor *);
    void (*onHit)(Actor *); /* its next state when an attack with ATTACK_RUNS_ON_HIT has hit */

    /* by enum ContactKind, what the bro touches it with; unless that one takes care of the contact,
     * CONTACT_BODY runs, too (contact_check_hero) */
    ContactHandler handlers[4];

    void (*onEnd)(Actor *); /* ends what it does: at the end of the turn, or when it is released */
    const Attack *attack;   /* the one it is carrying out; its extra objects get it, too */
    u16 returnSprite;
    u16 returnAction;

    /* Its side, and how it is drawn */
    s8 drawGroup;
    s8 drawDepth;     /* within the group */
    u8 savedFlip : 1; /* the sprite's flip while a script turns it */
    u8 side      : 2; /* enum ActorSide */
    u8 hold      : 3; /* not 0: the action is to be broken off */
    u8 noContact : 1; /* touches nothing (actor_load_touch_box) */
    u8 hurt      : 1; /* was hit in this turn */

    u8 contact : 3; /* enum ContactKind */

    /* has hit this hero in this attack. In the menu hitMario of the hero whose turn it is says that one of the
     * lists behind the command blocks is open. */
    u8 hitMario : 1;
    u8 hitLuigi : 1;
    u8 skipHurt : 1; /* doesn't hit a hero who has just been hit (Actor.hurt) */
    u8 hitOnce  : 1; /* hits each hero only once (hitMario, hitLuigi) */
    u8 noDamage : 1; /* hits don't lower its HP */

    /* Number popups and poses */
    u8 noPopup     : 1; /* no number popup for the next hit; */
    u8 noPopupNext : 1; /* and the value noPopup gets after it */
    u8 noPose      : 1; /* the same for the pose it is hit in */
    u8 noPoseNext  : 1;
    u8 paused      : 1; /* its state does not run (BattleScript::cmd_pause_active) */
    u8 shadow      : 3; /* which of World.shadows is drawn under it */

    /* Its shadow and its depth */
    u8 noShadow   : 1;
    u8 flatShadow : 1; /* the shadow doesn't shrink with the height */
    u8 ownDepth   : 1; /* the depth of its sprite isn't worked out from its position */
    u8 attached   : 1; /* a part of its owner's object: moved and released with it */
    u8 taskMoves  : 1; /* a task moves it, not battle_actors_step */

    /* path_step has reached the end. Whoever sets it before start_motion gives an absolute target, else it
     * counts from the position on. */
    u8 arrived : 1;
    u8 unused6 : 2;

    /* Its motion to its target */
    s16 motionStart; /* start_motion: frames of the move, or 0 to work them out from motionSpeed */
    s16 motionSpeed; /* start_motion: speed when motionStart is 0 */
    s16 progress;    /* how much of motionLeft one frame of motion_step covers */
    s32 motionLeft;  /* time of the move left, 8.8 frames (0: arrived) */
    s32 targetX;     /* where start_motion moves the actor (8.8). A path (path_set_end, path_step)
                        packs both its ends in here, in pixels: from in the low half, to in the high */
    s32 targetY;
    s32 targetZ;

    /* Its speed and jump arc */
    u16 baseSpeed; /* what a script starts its moves with */
    s16 arcHeight; /* height of a jump arc set up by path_set_end / path_set_jump_speed */
    s32 dhStep;    /* vertical velocity, added to dh every step */

    /* Where it lands: the height it falls down to (8.8). What does not fall keeps something else here:
     * on a path (path_step) the second factor of its arc, 0 on a straight way (the first is dhStep);
     * what whirls or circles how far it is, FULL_SPIN once around; what throws how and at whom, by numbers
     * of its own; a boo the afterimages it still leaves behind. */
    s32 ground;
    s32 work[4]; /* see enum ArgsWork and the ones behind it */
    s16 timer;   /* frames in the current state; path_step keeps the progress before its last step here */

    /* Its timing */
    union
    {
        s16 dx;         /* arc flight: start x, y, z in whole units; else often a speed */
        s16 frameCount; /* frames in the current state, of those that do not fly */
        u16 timing;     /* hero moves: frames or repeats in bits 0-11, the result of the timing above */
    } __attribute__((packed));

    /* Its height and the hit it takes */
    s16 dy;
    s16 dh;          /* height offset above baseZ; negative once the arc is falling */
    Actor *attacker; /* 0xB4: object that last hit this actor */
    u16 hitEffect;   /* the effect that shows the hit; for a bro his sprite for it */
    u16 damage;      /* 0xBA: hit/popup value */
    s16 popupX;      /* where its number popup starts, in pixels */

    /* Its number popup */
    union
    {
        s16 popupY;
        u8 popupShown; /* 1 while number_popup shows the number */
    } __attribute__((packed));

    s16 popupZ;
    u8 popupKind;

    /* Where others aim at it */
    s8 ofsX; /* offset (pixels) of the point others aim at */
    s8 ofsY;
    s8 ofsZ;       /* height of its top above posZ: number popups and markers are raised by it */
    u8 restAction; /* REST_ACTION */
    s8 biasX;

    /* the status its next hit inflicts (bits of ActorPart.status, 0: none), and what status_inflict gets with
     * it; actor_spawn copies them from the owner's object */
    u16 hitStatus;
    u16 statusExtra;   /* for Pow, Def and Speed: the factor (8.8), but see the bug in status_inflict */
    u8 statusArg  : 7; /* the chance in percent */
    u8 keepStatus : 1; /* set by the script: the next attack doesn't clear hitStatus */

    /* Damage and jumps over others */
    s32 counter_damage(Actor *target, s32 mult);
    void jump_over(Actor *target, s32 rise);
    void set_end_on_screen(s32 x, s32 y, s32 z);

    /* The start speed of a jump that rises to `height` and slows down by `gravity` per frame */
    void start_jump(s32 height, s32 gravity)
    {
        dh = (gSqrt(gravity * gravity + 8 * height * gravity) - gravity) / 2;
    }

    /* The point (pixels) that others aim at */
    s32 aim_x()
    {
        return baseX / ONE_PIXEL + ofsX;
    }

    s32 aim_y()
    {
        return baseY / ONE_PIXEL + ofsY;
    }

    /* The height (pixels) of its top */
    s32 aim_z()
    {
        return baseZ / ONE_PIXEL + ofsZ;
    }

    /* How high (pixels) the jump along its path goes: for path_set_jump_speed */
    void set_peak(s32 peak)
    {
        arcHeight = peak;
    }

    /* Makes its path take `frames` frames. */
    void path_start(s32 frames)
    {
        if (IN_PLAY(this))
        {
            if (frames != 0)
                motionStart = DIV(PATH_END, frames);
            else
                motionStart = PATH_END;

            progress = 0;
            arrived = 0;
        }
    }

    /* A bro walks to the end of his path and stands. */
    void walk_to_end()
    {
        if (IN_PLAY(this))
        {
            state = NULL;
            hero_finish_walk(this);
        }
    }

    /* A bro crouches, then jumps along his path. */
    void crouch_and_jump()
    {
        if (IN_PLAY(this))
        {
            state = NULL;
            hero_crouch_and_jump(this);
        }
    }

    /* The last step passed the mark x of the path (`timer`: where it began, `progress`: where it ended). */
    bool step_reached_at(s32 x)
    {
        if (timer > x)
            return false;
        if (progress < x)
            return false;
        return true;
    }

    /* The same for a mark that may lie outside of the path: it counts as its start or end. */
    bool step_reached(s32 x)
    {
        if (x < 0)
            x = 0;
        if (x > S16_MAX)
            x = S16_MAX;

        return step_reached_at(x);
    }

    /* The last step touched the part lo to hi of the path: it ended at lo or later and began at hi or
     * earlier. */
    bool step_in_window(s32 lo, s32 hi)
    {
        if (lo < 0)
            lo = 0;
        if (hi < 0)
            hi = 0;
        if (lo > PATH_END)
            lo = PATH_END;
        if (hi > S16_MAX)
            hi = S16_MAX;

        if (hi < lo)
            lo = hi;
        if (progress < lo)
            return false;
        if (timer > hi)
            return false;
        return true;
    }
};

/* Actor.timing, bits 12-15: how the button press that a hero's move waits for turned out. `timing &= 0xFFF`
 * sets it back to TIMING_PENDING. */
enum TimingResult
{
    TIMING_PENDING = 0,
    TIMING_MISSED = 1,
    TIMING_HIT = 2,
    TIMING_ADVANCED = 3 /* in time, but the button that leads on to the advanced form */
};

#endif /* GUARD_STRUCT_ACTOR_H */
