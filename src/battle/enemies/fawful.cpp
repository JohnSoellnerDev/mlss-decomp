/* Four attacks of Fawful: an energy ball that drops on a hero's head, a dive that circles the hero, two beams
 * that sweep over the ground, and a ring of energy balls that grows around him. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/fawful.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* a link of a chain that circles a point */
enum RingWork
{
    WORK_RING_ANGLE, /* 8.8, 256 for a full turn */
    WORK_RING_RADIUS,
    WORK_RING_CENTER_X,
    WORK_RING_CENTER_Y
};

/* Fawful's dive */
enum RoundsWork
{
    ROUNDS_LEFT, /* rounds still to fly */
    ROUNDS_HALFWAY
};

/* Fawful's two beams */
enum BeamsWork
{
    BEAMS_WAY /* how they sweep, 0 to 3; 4 between the two halves of 3 */
};

/* Fawful's ring: count and radius are his, index and angle belong to the balls */
enum OrbsWork
{
    ORBS_COUNT, /* or index */
    ORBS_FASTER,
    ORBS_ANGLE, /* 8.8, 256 for a full turn */
    ORBS_RADIUS
};

enum FawfulHeadgearAction
{
    HEADGEAR_STANDS = 0,
    HEADGEAR_CHARGES_BEAMS = 2,
    HEADGEAR_SHOOTS_BEAMS = 3,
    HEADGEAR_SPINS_UP = 4,
    HEADGEAR_SPINS = 5,
    HEADGEAR_STOPS_SPINNING = 6
};

enum FawfulBallAction
{
    FAWFUL_BALL_FALLS = 1, /* with a tail of fire */
    FAWFUL_BALL_FLIES_BACK = 2
};

enum EyeBeamAction
{
    EYE_BEAM_IS_PINK = 0,
    EYE_BEAM_IS_WHITE = 1 /* a flash just before it starts to move */
};

enum RingOrbAction
{
    RING_ORB_CIRCLES = 1,
    RING_ORB_VANISHES = 2
};

enum FawfulSprite
{
    SPRITE_FAWFUL_BALL = 0x4144,
    SPRITE_EYE_BEAM = 0x414B,      /* one link of it */
    SPRITE_EYE_BEAM_MARK = 0x414C, /* the light where a beam meets the ground */
    SPRITE_EYE_FLASH = 0x414D,
    SPRITE_RING_ORB = 0x414E
};

enum FawfulEffect
{
    EFFECT_FAWFUL_BALL_SHOT = 0x2266,
    EFFECT_BALL_BURST = 0x226E,
    EFFECT_SLIDE_TRAIL = 0x2276,  /* small stars, left behind every 5 frames of a dive */
    EFFECT_BEAMS_CHARGE = 0x22C0, /* particles; the screen gets dark */
    EFFECT_BEAMS_START = 0x22D4,  /* a circle of light */
    EFFECT_RING_CHARGE = 0x22DC,
    EFFECT_RING_STOPS = 0x22E2,
    EFFECT_RING_STARTS = 0x22E8, /* a circle of light */
    EFFECT_RING_ORB_BREAKS = 0x22F0
};

enum FawfulSound
{
    SE_FAWFUL_SWOOSH = 0xD3, /* leaves the ground or his circle */
    SE_FAWFUL_LOOP = 0x10E
};

/* How the two beams sweep over the ground (work[BEAMS_WAY]) */
enum BeamSweep
{
    BEAMS_FROM_RIGHT = 0, /* from two corners across the heroes; their ways cross */
    BEAMS_CROSS = 1,      /* along one arc, towards and past each other; faster than the rest */
    BEAMS_PART = 2,       /* from the middle of that arc to its ends */
    BEAMS_PART_AND_CROSS = 3,
    BEAMS_WAIT = 4 /* between the two halves of 3 */
};

static u16 gFawfulBeamLinks1[12];
static u16 gFawfulBeamLinks2[12];

/* What flashes at an eye of the headgear */
static Actor *eye_flash_create(Actor *obj, Actor *prev, s32 left, s32 up)
{
    Actor *flash = actor_spawn(obj->part, SPRITE_EYE_FLASH, obj->pos.x / ONE_PIXEL - left,
                               obj->pos.y / ONE_PIXEL, obj->pos.z / ONE_PIXEL + up, obj->sprite->flipX, 1);

    prev->child = flash;
    flash->drawGroup = obj->drawGroup;
    flash->noShadow = 1;
    flash->state = NULL;
    return flash;
}

/* ==========================================================================
 * The ring of balls around Fawful
 * ========================================================================== */

/* Puts a ball of the ring at its angle on an ellipse that is a third as high as it is wide. */
static void ring_ball_place(Actor *obj, s32 radius)
{
    obj->pos.x = obj->targetX + gCosineTable[(obj->work[ORBS_ANGLE] / 256) & 0xFF] / 64 * radius;
    obj->pos.y = obj->targetY - gSineTable[(obj->work[ORBS_ANGLE] / 256) & 0xFF] / 64 * (radius / 3);
}

static void fawful_ball_fly_back(Actor *obj);
static void fawful_ball_charge(Actor *obj);
static void fawful_dive_down(Actor *obj);
static void fawful_dive_circle(Actor *obj);
static void fawful_beams_sweep(Actor *obj);
static void ring_ball_appear(Actor *obj);
static void ring_ball_circle(Actor *obj);
static void ring_ball_vanish(Actor *obj);

static void fawful_ball_end(Actor *obj);
static void fawful_ball_rise(Actor *obj);
static void fawful_ball_above_hero(Actor *obj);
static void fawful_dive_crouch(Actor *obj);
static void fawful_ball_missed(Actor *obj);
static void fawful_ball_vanish(Actor *obj);
static s32 fawful_ball_touch(Actor *obj, Actor *partner, s32 face);
static s32 fawful_ball_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

static void fawful_dive_in_air(Actor *obj);
static s32 fawful_dive_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void fawful_dive_crash(Actor *obj);
static void fawful_dive_lie(Actor *obj);
static void fawful_beams_charge(Actor *obj);
static void fawful_beams_run_out(Actor *obj);
static void fawful_beams_end(Actor *obj);

static void fawful_ring_charge(Actor *obj);
static void fawful_ring_grow(Actor *obj);
static void fawful_ring_turn(Actor *obj);
static void fawful_ring_faster(Actor *obj);
static void fawful_ring_grow_more(Actor *obj);
static void fawful_ring_close(Actor *obj);
static void fawful_ring_stop(Actor *obj);
static void fawful_ring_end(Actor *obj);
static s32 ring_ball_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

/* ==========================================================================
 * Fawful shoots a ball at the hero
 * ========================================================================== */

/* Fawful shoots a ball that rises above him; the ball stays near him until it is thrown back or hit. */
static void fawful_ball_shoot(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FAWFUL_SHOOTS_BALL, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_FAWFUL_BALL_SHOT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        /* the ball is a new actor that rises from Fawful */
        Actor *child =
            actor_spawn(obj->part, SPRITE_FAWFUL_BALL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL + 32, obj->sprite->flipX, 1);
        obj->child = child;

        /* the ball hurts like Fawful does */
        child->shadow = 3;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        contact_list_add_enemy(child);
        child->handlers[CONTACT_BODY] = fawful_ball_touch;
        child->handlers[CONTACT_HAMMER] = fawful_ball_hit_by_hammer;
        child->targetX = obj->pos.x;
        child->targetY = obj->pos.y;
        child->targetZ = obj->pos.z + 128 * ONE_PIXEL;

        /* the ball rises to a spot above Fawful */
        child->arrived = 1;
        child->motionSpeed = 0x400;
        child->motionStart = 0;
        start_motion(child);
        child->drawGroup = obj->drawGroup;
        child->state = fawful_ball_rise;
        play_sound(SE_ENERGY_SHOT, -1);
        obj->state = fawful_ball_end;
    }
}

static void fawful_ball_drop(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, FAWFUL_BALL_FALLS, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x280;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = fawful_ball_missed;
    }
}

static void fawful_ball_thrown_back(Actor *obj)
{
    sprite_set_action(obj, FAWFUL_BALL_FLIES_BACK, SAME_SPRITE, 0);
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->dx = obj->baseX / ONE_PIXEL;
    obj->dy = obj->baseY / ONE_PIXEL;
    obj->dh = obj->baseZ / ONE_PIXEL;

    s32 distX = obj->targetX - obj->dx * ONE_PIXEL;
    s32 distY = obj->targetY - obj->dy * ONE_PIXEL;
    s32 frames = gSqrt(distX * distX + distY * distY) / 0x400;
    s32 curve = 48 * ONE_PIXEL / ((frames / 2) * (frames / 2));
    if (curve == 1)
        curve = 2;

    obj->work[ARC_CURVE] = -curve;
    obj->work[ARC_FRAMES] = frames;
    obj->work[ARC_DX] = distX;
    obj->work[ARC_DY] = distY;
    obj->timer = 0;
    obj->state = fawful_ball_fly_back;
}

/* The ball flies back to the hero on an arc; when it arrives, it hits him with a hammer-type hit and
 * vanishes. */
static void fawful_ball_fly_back(Actor *obj)
{
    obj->sprite->rotation += FULL_TURN / 64;
    s32 fromMiddle;
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    /* the arc: the height is highest in the middle of the way */
    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    /* the ball has arrived at the hero */
    if (obj->timer > obj->work[ARC_FRAMES])
    {
        play_sound(SE_FLY_BACK, -1);
        effect_spawn_at(EFFECT_BALL_BURST, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                        obj->part->homeZ / ONE_PIXEL, obj);

        /* the hit goes to the hero at the ball's spot */
        Actor *hitObj = &obj->part->body;
        Actor *hitOwner = hitObj->target;
        bro_attack_hit(hitOwner, hitObj, hitObj->pos.x / ONE_PIXEL, hitObj->pos.z / ONE_PIXEL,
                       (hitOwner->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER |
                           HIT_COUNTER);

        sprite_set_action(hitObj, FAWFUL_IS_HIT, SAME_SPRITE, 0);
        obj->targetX = 30;
        obj->state = fawful_ball_vanish;
        obj->pos.x = 300 * ONE_PIXEL; /* off screen */
    }
}

bool fawful_ball(Actor *obj)
{
    obj->state = fawful_ball_charge;
    return true;
}

static void fawful_ball_charge(Actor *obj)
{
    sprite_set_action(obj, FAWFUL_CHARGES_BALL, SAME_SPRITE, 0);
    obj->state = fawful_ball_shoot;
}

static void fawful_dive_take_off(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, FAWFUL_FLIES, SAME_SPRITE, 0);
        obj->targetX = obj->pos.x;
        obj->targetY = obj->pos.y;
        obj->targetZ = obj->pos.z + 128 * ONE_PIXEL;
        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);

        play_sound(SE_FAWFUL_SWOOSH, -1);
        obj->state = fawful_dive_in_air;
    }
}

/* ==========================================================================
 * Fawful's dive at the hero
 * ========================================================================== */

/* Fawful starts a dive at the hero: the steps of the arc depend on the distance. */
static void fawful_dive_start(Actor *obj)
{
    sprite_set_action(obj, FAWFUL_DIVES, SAME_SPRITE, 0);
    obj->targetZ = obj->work[ROUNDS_LEFT];
    obj->dx = obj->baseX / ONE_PIXEL;
    obj->dy = obj->baseY / ONE_PIXEL;
    obj->dh = obj->baseZ / ONE_PIXEL;

    /* the arc goes from Fawful to the hero's home spot */
    ActorPart *part = obj->target->part;
    s32 distX = part->homeX - obj->dx * ONE_PIXEL;
    s32 distY = part->homeY - obj->dy * ONE_PIXEL;
    s32 steps = gSqrt(distX * distX + distY * distY) / 0x300;
    s32 arcFactor = obj->dh * ONE_PIXEL / (steps * steps);
    if (arcFactor == 1)
        arcFactor = 2;

    /* the arc and the steps are stored for the flight */
    obj->work[ARC_CURVE] = arcFactor;
    obj->work[ARC_FRAMES] = steps;
    obj->work[ARC_DX] = distX;
    obj->work[ARC_DY] = distY;
    obj->timer = 0;

    obj->hitOnce = 0;
    obj->skipHurt = 0;
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_HAMMER] = fawful_dive_hit_by_hammer;
    obj->state = fawful_dive_down;
    obj->targetX = 5;
}

/* The lower half of an arc, from above Fawful to the hero's feet. */
static void fawful_dive_down(Actor *obj)
{
    if (--obj->targetX <= 0)
    {
        effect_spawn_at(EFFECT_SLIDE_TRAIL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->targetX = 5;
    }

    obj->sprite->rotation = -(obj->timer * 0x4000) / obj->work[ARC_FRAMES];
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    s32 stepsLeft = obj->timer - obj->work[ARC_FRAMES];
    obj->pos.z = (stepsLeft * stepsLeft) * obj->work[ARC_CURVE];
    obj->timer++;

    if (obj->timer > obj->work[ARC_FRAMES])
    {
        obj->timer = 0xC000;
        obj->work[ARC_FRAMES] = 0;
        obj->work[ROUNDS_LEFT] = obj->targetZ;
        obj->state = fawful_dive_circle;
    }
}

/* Rounds on an ellipse, 288 pixels wide and 144 high, that touches the ground where the hero stands. */
static void fawful_dive_circle(Actor *obj)
{
    u16 phase[1]; /* one value, but it is kept in memory */

    /* a slide trail every fifth frame */
    if (--obj->targetX <= 0)
    {
        effect_spawn_at(EFFECT_SLIDE_TRAIL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->targetX = 5;
    }

    /* the angle of the round comes from the timer */
    phase[0] = obj->timer - 384;
    s32 reset = 0; /* these two are loaded here already */
    s32 none = -1;
    obj->timer = *phase;
    obj->sprite->rotation = *phase;

    /* the round is centred on the hero's home spot */
    ActorPart *part = obj->target->part;
    s32 tgtX = part->homeX;
    s32 tgtY = part->homeY;
    s32 tgtH = part->homeZ + 72 * ONE_PIXEL;

    obj->pos.y = tgtY;
    obj->pos.x = tgtX + gCosineTable[(obj->timer / 256) & 0xFF] / 64 * 144;
    obj->pos.z = tgtH + gSineTable[(obj->timer / 256) & 0xFF] / 64 * 72;

    /* the rounds are counted when Fawful is halfway round */
    u16 now = obj->timer;
    if (now > 0x8000)
        obj->work[ROUNDS_HALFWAY] = 1;

    /* the second half of a round: one round is done */
    if (now < 0x4000 && obj->work[ROUNDS_HALFWAY] != 0)
    {
        /* the hero is no longer in the battle: Fawful flies off */
        if (obj->target->side != SIDE_HERO)
        {
            play_sound(SE_FAWFUL_SWOOSH, none);
            sprite_set_action(obj, FAWFUL_FLIES, SAME_SPRITE, 0);
            obj->sprite->rotation = reset;
        }
        else
        {
            obj->work[ROUNDS_HALFWAY] = reset;

            /* more rounds to go: the dive goes on */
            if (--obj->work[ROUNDS_LEFT] > 0)
            {
                play_sound(SE_FAWFUL_LOOP, none);
                return;
            }

            /* the last round is done: Fawful flies off */
            play_sound(SE_FAWFUL_SWOOSH, none);
            sprite_set_action(obj, FAWFUL_FLIES, SAME_SPRITE, 0);
            obj->sprite->rotation = reset;
        }

        /* Fawful goes home */
        obj->state = enemy_go_home_when_there;
    }
}

static void fawful_dive_knocked_up(Actor *obj)
{
    obj->timer += FULL_TURN / 32;
    obj->sprite->rotation = obj->timer;

    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, FAWFUL_IS_HIT, SAME_SPRITE, 0);
        obj->sprite->rotation = 0x8000;
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ + 32 * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x500;
        obj->motionStart = 0;
        start_motion(obj);
        play_sound(SE_THUD, -1);
        obj->state = fawful_dive_crash;
    }
}

/* The argument is the number of rounds (0: 5). */
bool fawful_dive(Actor *obj)
{
    if (obj->work[ROUNDS_LEFT] == 0)
        obj->work[ROUNDS_LEFT] = 5;

    obj->state = fawful_dive_crouch;
    return true;
}

/* ==========================================================================
 * The beams of Fawful's headgear
 * ========================================================================== */

/* The nodes of a beam move along the way of the beam, one step each frame. */
static void fawful_beam_flow(Actor *obj)
{
    SpriteNode *node = &obj->pos;
    s32 dX = obj->dx * ONE_PIXEL - obj->targetX;
    s32 dY = obj->dy * ONE_PIXEL - obj->targetY;
    s32 dH = (obj->dh + 8) * ONE_PIXEL - obj->targetZ;
    s32 unit = 0x100;
    s32 i = 0;

    while (node != NULL)
    {
        /* a node that is on its way; the other nodes wait off the screen */
        if (gFawfulBeamLinks1[i] != 0)
        {
            node->x = obj->targetX + (gFawfulBeamLinks1[i] * dX) / unit;
            node->y = obj->targetY + (gFawfulBeamLinks1[i] * dY) / unit;
            node->z = obj->targetZ + (gFawfulBeamLinks1[i] * dH) / unit;
            gFawfulBeamLinks1[i] += 12;

            /* the node has reached the end: it is free again */
            if (gFawfulBeamLinks1[i] >= 256)
            {
                gFawfulBeamLinks1[i] = 0;
                obj->timer = 1;
            }
        }
        else
        {
            node->x = 256 * ONE_PIXEL;
            node->y = 256 * ONE_PIXEL;
            node->z = 256 * ONE_PIXEL;
        }

        node = node->next;
        i++;
    }
}

/* The same for the other beam. */
static void fawful_beam_flow_2(Actor *obj)
{
    SpriteNode *node = &obj->pos;
    s32 dX = obj->dx * ONE_PIXEL - obj->targetX;
    s32 dY = obj->dy * ONE_PIXEL - obj->targetY;
    s32 dH = (obj->dh + 8) * ONE_PIXEL - obj->targetZ;
    s32 unit = 0x100;
    s32 i = 0;

    while (node != NULL)
    {
        /* a point still on its way moves on, 12 of 256 steps each frame */
        if (gFawfulBeamLinks2[i] != 0)
        {
            node->x = obj->targetX + (gFawfulBeamLinks2[i] * dX) / unit;
            node->y = obj->targetY + (gFawfulBeamLinks2[i] * dY) / unit;
            node->z = obj->targetZ + (gFawfulBeamLinks2[i] * dH) / unit;
            gFawfulBeamLinks2[i] += 12;

            /* a point that has arrived is reset, and the beam's timer is set to 1 */
            if (gFawfulBeamLinks2[i] >= 256)
            {
                gFawfulBeamLinks2[i] = 0;
                obj->timer = 1;
            }
        }
        else
        {
            /* a point that is not in use is parked far off, 256 pixels away */
            node->x = 256 * ONE_PIXEL;
            node->y = 256 * ONE_PIXEL;
            node->z = 256 * ONE_PIXEL;
        }

        node = node->next;
        i++;
    }
}

/* A part of the beams takes Fawful's attack. */
static void beam_part_take_attack(Actor *part, Actor *obj)
{
    part->shadow = 1;
    part->drawGroup = obj->drawGroup;
    part->target = obj->target;
    part->hitOnce = 0;
    part->skipHurt = 0;
    part->onEnd = actor_end_attack;
    part->attack = obj->attack;
}

/* Creates a flash and a beam for each eye of the headgear and the two spots on the ground, which do the harm.
 * A beam's ring is the circle its end moves on. */
static void fawful_beams_shoot(Actor *obj)
{
    SpriteNode *node;

    /* the headgear shoots once its animation is done */
    if (!obj->sprite->animDone)
        return;

    sprite_set_action(obj, HEADGEAR_SHOOTS_BEAMS, SAME_SPRITE, 0);
    obj->state = fawful_beams_sweep;
    effect_spawn_at(EFFECT_BEAMS_START, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                    obj->part->homeZ / ONE_PIXEL, obj);

    /* the flashes come first, one for each eye */
    Actor *flashA = eye_flash_create(obj, obj, 8, 36);
    Actor *flashB = eye_flash_create(obj, flashA, 28, 40);
    Actor *beamA = actor_spawn(obj->part, SPRITE_EYE_BEAM, obj->pos.x / ONE_PIXEL - 8, obj->pos.y / ONE_PIXEL,
                               obj->pos.z / ONE_PIXEL + 36, obj->sprite->flipX, 1);
    flashB->child = beamA;

    /* beam A is set up with its end on a ring */
    beamA->shadow = 1;
    beamA->work[WORK_RING_ANGLE] = 0;
    beamA->targetX = beamA->baseX;
    beamA->targetY = beamA->baseY;
    beamA->targetZ = beamA->baseZ;

    beamA->dx = 0;
    beamA->dy = 0;
    beamA->dh = 0;
    beamA->drawGroup = obj->drawGroup;
    beamA->side = SIDE_OUT;
    beamA->target = obj->target;

    /* the nodes of beam A make its chain */
    SpriteNode *link = &beamA->pos;
    beamA->node = draw_node_take();
    beamA->node->sprite = beamA->sprite;
    beamA->node->chain = link;

    for (s32 i = 0; i < 11; i++)
    {
        node = sprite_node_alloc(beamA->pos.x, beamA->pos.y, beamA->pos.z);
        link->next = node;
        link = node;
        gFawfulBeamLinks1[i] = 0;
    }

    node->next = NULL;
    beamA->state = NULL;
    beamA->timer = 0;

    /* beam B is set up the same way, from the other eye */
    Actor *beamB =
        actor_spawn(obj->part, SPRITE_EYE_BEAM, obj->pos.x / ONE_PIXEL - 28, obj->pos.y / ONE_PIXEL - 8,
                    obj->pos.z / ONE_PIXEL + 36, obj->sprite->flipX, 1);
    beamA->child = beamB;

    beamB->shadow = 1;
    beamB->work[WORK_RING_ANGLE] = 0;
    beamB->targetX = beamB->baseX;
    beamB->targetY = beamB->baseY;
    beamB->targetZ = beamB->baseZ;

    beamB->dx = 0;
    beamB->dy = 0;
    beamB->dh = 0;
    beamB->drawGroup = obj->drawGroup;
    beamB->side = SIDE_OUT;
    beamB->target = obj->target;

    link = &beamB->pos;
    beamB->node = draw_node_take();
    beamB->node->sprite = beamB->sprite;
    beamB->node->chain = link;

    for (s32 j = 0; j < 11; j++)
    {
        node = sprite_node_alloc(beamB->pos.x, beamB->pos.y, beamB->pos.z);
        link->next = node;
        link = node;
        gFawfulBeamLinks2[j] = 0;
    }

    node->next = NULL;
    beamB->state = NULL;
    beamB->timer = 0;
    obj->timer = 0;

    /* What does the harm where a beam meets the ground. It waits off the screen. */
    Actor *markA = actor_spawn(obj->part, SPRITE_EYE_BEAM_MARK, 256, 256, 256, obj->sprite->flipX, 1);
    beamB->child = markA;
    beam_part_take_attack(markA, obj);

    Actor *markB = actor_spawn(obj->part, SPRITE_EYE_BEAM_MARK, 256, 256, 256, obj->sprite->flipX, 1);
    markA->child = markB;
    beam_part_take_attack(markB, obj);

    /* the way of the beams sets the ring of each beam */
    switch (obj->work[BEAMS_WAY])
    {
    case BEAMS_FROM_RIGHT:
        /* the beams come from the right */
        beamB->work[WORK_RING_ANGLE] = 0x4000;
        beamA->work[WORK_RING_ANGLE] = 0xB600;
        beamB->work[WORK_RING_RADIUS] = 124;
        beamA->work[WORK_RING_RADIUS] = 124;
        beamB->work[WORK_RING_CENTER_X] = 132;

        beamA->work[WORK_RING_CENTER_X] = 160;
        beamB->work[WORK_RING_CENTER_Y] = 204;
        beamA->work[WORK_RING_CENTER_Y] = 30;
        break;

    /* the beams cross each other */
    case BEAMS_CROSS:
        beamB->work[WORK_RING_ANGLE] = 0x5000;
        beamA->work[WORK_RING_ANGLE] = 0x8E00;
        beamB->work[WORK_RING_RADIUS] = 60;
        beamA->work[WORK_RING_RADIUS] = 60;

        beamB->work[WORK_RING_CENTER_X] = 97;
        beamA->work[WORK_RING_CENTER_X] = 97;
        beamB->work[WORK_RING_CENTER_Y] = 129;
        beamA->work[WORK_RING_CENTER_Y] = 129;
        break;

    case BEAMS_PART:
        beamB->work[WORK_RING_ANGLE] = 0x6E00;
        beamA->work[WORK_RING_ANGLE] = 0x6E00;
        beamB->work[WORK_RING_RADIUS] = 60;
        beamA->work[WORK_RING_RADIUS] = 60;

        beamB->work[WORK_RING_CENTER_X] = 97;
        beamA->work[WORK_RING_CENTER_X] = 97;
        beamB->work[WORK_RING_CENTER_Y] = 129;
        beamA->work[WORK_RING_CENTER_Y] = 129;
        break;

    default:
        beamB->work[WORK_RING_ANGLE] = 0x6E00;
        beamA->work[WORK_RING_ANGLE] = 0x6E00;
        beamB->work[WORK_RING_RADIUS] = 60;
        beamA->work[WORK_RING_RADIUS] = 60;

        beamB->work[WORK_RING_CENTER_X] = 97;
        beamA->work[WORK_RING_CENTER_X] = 97;
        beamB->work[WORK_RING_CENTER_Y] = 129;
        beamA->work[WORK_RING_CENTER_Y] = 129;
        break;
    }

    /* the beams wait 30 frames before they move and hurt */
    obj->targetX = 30;
    play_sound(SE_ENEMY_BEAM, -1);
}

/* targetX: frames until the beams start to move and to hurt; u.dx: frames of the break in
 * BEAMS_PART_AND_CROSS */
static void fawful_beams_sweep(Actor *obj)
{
    Actor *beamA = obj->child->child->child;
    Actor *beamB = beamA->child;
    Actor *markA = beamB->child;
    Actor *markB = markA->child;

    /* the ends of beam A and beam B move on their rings */
    beamA->dx = beamA->work[WORK_RING_CENTER_X] + gCosineTable[(beamA->work[WORK_RING_ANGLE] / 256) & 0xFF] /
                                                      64 * beamA->work[WORK_RING_RADIUS] / 256;
    beamA->dy = beamA->work[WORK_RING_CENTER_Y] - gSineTable[(beamA->work[WORK_RING_ANGLE] / 256) & 0xFF] /
                                                      64 * beamA->work[WORK_RING_RADIUS] / 256;

    beamB->dx = beamB->work[WORK_RING_CENTER_X] + gCosineTable[(beamB->work[WORK_RING_ANGLE] / 256) & 0xFF] /
                                                      64 * beamB->work[WORK_RING_RADIUS] / 256;
    beamB->dy = beamB->work[WORK_RING_CENTER_Y] - gSineTable[(beamB->work[WORK_RING_ANGLE] / 256) & 0xFF] /
                                                      64 * beamB->work[WORK_RING_RADIUS] / 256;

    /* beam B has started: its angle turns, and its mark follows it */
    if (beamB->timer != 0)
    {
        if (obj->targetX <= 0)
        {
            switch (obj->work[BEAMS_WAY])
            {
            case BEAMS_FROM_RIGHT:
                beamB->work[WORK_RING_ANGLE] += 0x100;
                break;
            case BEAMS_CROSS:
                beamB->work[WORK_RING_ANGLE] += 384;
                break;
            case BEAMS_PART:
                beamB->work[WORK_RING_ANGLE] -= 0x100;
                break;
            case BEAMS_PART_AND_CROSS:
                beamB->work[WORK_RING_ANGLE] -= 0x100;
                break;
            }
        }

        /* the mark on the ground follows beam B */
        markB->pos.x = beamB->dx * ONE_PIXEL;
        markB->pos.y = beamB->dy * ONE_PIXEL;
        markB->pos.z = beamB->dh * ONE_PIXEL;
    }

    /* beam A has started: the same for it, the other way round */
    if (beamA->timer != 0)
    {
        if (obj->targetX <= 0)
        {
            switch (obj->work[BEAMS_WAY])
            {
            case BEAMS_FROM_RIGHT:
                beamA->work[WORK_RING_ANGLE] -= 0x100;
                break;
            case BEAMS_CROSS:
                beamA->work[WORK_RING_ANGLE] -= 384;
                break;
            case BEAMS_PART:
                beamA->work[WORK_RING_ANGLE] += 0x100;
                break;
            case BEAMS_PART_AND_CROSS:
                beamA->work[WORK_RING_ANGLE] += 0x100;
                break;
            }
        }

        markA->pos.x = beamA->dx * ONE_PIXEL;
        markA->pos.y = beamA->dy * ONE_PIXEL;
        markA->pos.z = beamA->dh * ONE_PIXEL;

        /* the countdown: the beams turn white, then pink and hurt */
        if (obj->targetX > 0)
        {
            if (--obj->targetX == 8)
            {
                sprite_set_action(beamA, EYE_BEAM_IS_WHITE, SAME_SPRITE, 0);
                sprite_set_action(beamB, EYE_BEAM_IS_WHITE, SAME_SPRITE, 0);
            }

            if (obj->targetX <= 0)
            {
                /* the marks hurt from now on */
                contact_list_add_enemy(markA);
                contact_list_add_enemy(markB);
                sprite_set_action(beamA, EYE_BEAM_IS_PINK, SAME_SPRITE, 0);
                sprite_set_action(beamB, EYE_BEAM_IS_PINK, SAME_SPRITE, 0);
            }
        }
    }

    obj->timer++;

    /* every second frame, a free node of each beam starts its way */
    if ((obj->timer & 1) == 0)
    {
        s32 i;

        for (i = 0; gFawfulBeamLinks1[i] != 0 && i < 12; i++)
            ;
        if (i < 12)
            gFawfulBeamLinks1[i] = 1;

        for (i = 0; gFawfulBeamLinks2[i] != 0 && i < 12; i++)
            ;
        if (i < 12)
            gFawfulBeamLinks2[i] = 1;
    }

    /* the nodes of both beams move */
    fawful_beam_flow(beamA);
    fawful_beam_flow_2(beamB);
    Actor *flashA = obj->child;
    Actor *flashB = flashA->child;

    /* when a beam has turned far enough, the flashes go and the beams run out */
    switch (obj->work[BEAMS_WAY])
    {
    case BEAMS_FROM_RIGHT:
        if (beamB->work[WORK_RING_ANGLE] > 0x6C00)
        {
            actor_release(flashA);
            actor_release(flashB);
            sprite_set_action(obj, HEADGEAR_STANDS, SAME_SPRITE, 0);
            obj->state = fawful_beams_run_out;
        }

        break;

    case BEAMS_CROSS:
        if (beamB->work[WORK_RING_ANGLE] > 0x8E00)
        {
            actor_release(flashA);
            actor_release(flashB);
            sprite_set_action(obj, HEADGEAR_STANDS, SAME_SPRITE, 0);
            obj->state = fawful_beams_run_out;
        }

        break;

    case BEAMS_PART:
        if (beamB->work[WORK_RING_ANGLE] < 0x5000)
        {
            actor_release(flashA);
            actor_release(flashB);
            sprite_set_action(obj, HEADGEAR_STANDS, SAME_SPRITE, 0);
            obj->state = fawful_beams_run_out;
        }

        break;

    case BEAMS_PART_AND_CROSS:
        if (beamB->work[WORK_RING_ANGLE] < 0x5000)
        {
            obj->work[BEAMS_WAY] = BEAMS_WAIT;
            obj->dx = 60;
        }

        break;

    default: /* BEAMS_WAIT */
        if (--obj->dx <= 0)
        {
            sprite_set_action(beamA, EYE_BEAM_IS_PINK, SAME_SPRITE, 0);
            sprite_set_action(beamB, EYE_BEAM_IS_PINK, SAME_SPRITE, 0);
            beamB->work[WORK_RING_ANGLE] = 0x5A00;
            beamA->work[WORK_RING_ANGLE] = 0x8400;

            beamB->work[WORK_RING_RADIUS] = 60;
            beamA->work[WORK_RING_RADIUS] = 60;
            beamB->work[WORK_RING_CENTER_X] = 97;
            beamA->work[WORK_RING_CENTER_X] = 97;

            beamB->work[WORK_RING_CENTER_Y] = 129;
            beamA->work[WORK_RING_CENTER_Y] = 129;
            obj->work[BEAMS_WAY] = BEAMS_CROSS;
        }
        else if (obj->dx == 8)
        {
            sprite_set_action(beamA, EYE_BEAM_IS_WHITE, SAME_SPRITE, 0);
            sprite_set_action(beamB, EYE_BEAM_IS_WHITE, SAME_SPRITE, 0);
        }

        break;
    }
}

/* The argument picks how they sweep (enum BeamSweep; 0: by chance). */
bool fawful_beams(Actor *obj)
{
    if (obj->work[BEAMS_WAY] == 0)
        obj->work[BEAMS_WAY] = mt19937_next() & 3;

    obj->state = fawful_beams_charge;
    return true;
}

/* ==========================================================================
 * The ring of orbs around the headgear
 * ========================================================================== */

/* The headgear spins and a ring of orbs is made, each orb linked to the next; the orbs appear one by one. */
static void fawful_ring_create(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HEADGEAR_SPINS, SAME_SPRITE, 0);
        play_sound(SE_SPIN, -1);
        play_sound(SE_APPARITION, -1);
        effect_spawn_at(EFFECT_RING_STARTS, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                        obj->part->homeZ / ONE_PIXEL, obj);
        s32 *chainLen = &obj->work[ORBS_COUNT];

        /* the first orb is a new actor, placed at Fawful */
        Actor *link = actor_spawn(obj->part, SPRITE_RING_ORB, obj->baseX / ONE_PIXEL,
                                  obj->baseY / ONE_PIXEL - 10, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        obj->child = link;

        /* the orb takes the attack of Fawful */
        beam_part_take_attack(link, obj);
        link->work[ORBS_COUNT] = 0;
        link->work[ORBS_ANGLE] = 0;
        contact_list_add_enemy(link);

        /* the first orb starts to appear at its place */
        link->state = ring_ball_appear;
        link->handlers[CONTACT_HAMMER] = ring_ball_hit_by_hammer;
        link->targetX = obj->baseX;
        link->targetY = obj->baseY - 10 * ONE_PIXEL;

        /* the other orbs are chained to the first */
        for (s32 i = 1; i < *chainLen; i++)
        {
            link->child =
                actor_spawn(obj->part, SPRITE_RING_ORB, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL - 10,
                            obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);

            link = link->child;
            beam_part_take_attack(link, obj);
            link->work[ORBS_COUNT] = i;
            link->work[ORBS_ANGLE] = (i << 8) / *chainLen * 0x100;
            contact_list_add_enemy(link);

            link->state = ring_ball_appear;
            link->handlers[CONTACT_HAMMER] = ring_ball_hit_by_hammer;
            link->targetX = obj->baseX;
            link->targetY = obj->baseY - 10 * ONE_PIXEL;
        }

        /* the ring ends with the last orb */
        link->child = NULL;
        obj->work[ORBS_FASTER] = 0;
        obj->work[ORBS_RADIUS] = 48;
        obj->state = fawful_ring_grow;
    }
}

static void fawful_ring_wait(Actor *obj)
{
    ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (marioPart->body.side != SIDE_HERO && luigiPart->body.side != SIDE_HERO)
        obj->timer = 0;

    if (--obj->timer <= 0)
    {
        obj->work[ORBS_RADIUS] = 0;
        obj->timer = 60;
        obj->state = fawful_ring_close;
    }
}

/* A ball of the ring goes on around Fawful. */
static void ring_ball_appear(Actor *obj)
{
    ActorPart *part = obj->part;

    ring_ball_place(obj, part->body.work[ORBS_RADIUS]);

    if (part->body.work[ORBS_FASTER])
        obj->work[ORBS_ANGLE] += 0x100;
    else
        obj->work[ORBS_ANGLE] += 224;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, RING_ORB_CIRCLES, SAME_SPRITE, 0);
        obj->state = ring_ball_circle;
    }
}

/* A ball of the ring goes on around Fawful. */
static void ring_ball_circle(Actor *obj)
{
    ActorPart *part = obj->part;

    ring_ball_place(obj, part->body.work[ORBS_RADIUS]);

    if (part->body.work[ORBS_FASTER])
        obj->work[ORBS_ANGLE] += 0x100;
    else
        obj->work[ORBS_ANGLE] += 224;

    if (obj->part->body.work[ORBS_RADIUS] == 0)
    {
        sprite_set_action(obj, RING_ORB_VANISHES, SAME_SPRITE, 0);
        obj->state = ring_ball_vanish;
    }
}

static void ring_ball_vanish(Actor *obj)
{
    ring_ball_place(obj, 144);

    if (obj->part->body.work[ORBS_FASTER])
        obj->work[ORBS_ANGLE] += 0x100;
    else
        obj->work[ORBS_ANGLE] += 224;

    if (obj->sprite->animDone)
        actor_release(obj);
}

bool fawful_ring(Actor *obj)
{
    obj->state = fawful_ring_charge;
    return true;
}

static void fawful_ball_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FAWFUL_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void fawful_ball_rise(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ + 128 * ONE_PIXEL;
        obj->arrived = 1;
        obj->motionSpeed = 0x300;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = fawful_ball_above_hero;
    }
}

static void fawful_ball_above_hero(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 16;
        obj->state = fawful_ball_drop;
    }
}

static void fawful_dive_crouch(Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
    {
        sprite_set_action(obj, FAWFUL_TAKES_OFF_AT_MARIO, SAME_SPRITE, 0);
        obj->timer = 4;
    }
    else
    {
        sprite_set_action(obj, FAWFUL_TAKES_OFF_AT_LUIGI, SAME_SPRITE, 0);
        obj->timer = 4;
    }

    obj->state = fawful_dive_take_off;
}

static void fawful_ball_missed(Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_release(obj);
}

static void fawful_ball_vanish(Actor *obj)
{
    obj->targetX -= 1;

    if (obj->targetX <= 0)
    {
        obj->state = NULL;
        actor_release(obj);
    }
}

static s32 fawful_ball_touch(Actor *obj, Actor *partner, s32 face)
{
    play_sound(SE_SHOT_BURST, -1);
    effect_spawn_at(EFFECT_BALL_BURST, obj->target->part->homeX / ONE_PIXEL,
                    obj->target->part->homeY / ONE_PIXEL, obj->target->part->homeZ / ONE_PIXEL, obj);
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = NULL;
    actor_release(obj);
    return 0;
}

static s32 fawful_ball_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->state = fawful_ball_thrown_back;
    play_sound(SE_SHOT_BURST, -1);
    return CONTACT_PARRIED;
}

/* ==========================================================================
 * The dive: in the air, crash and lie
 * ========================================================================== */

static void fawful_dive_in_air(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_FAWFUL_LOOP, -1);
        obj->state = fawful_dive_start;
    }
}

/* A hammer hit on Fawful in his dive knocks him up; otherwise the hit result is returned unchanged. */
static s32 fawful_dive_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 lookup = hammer_contact_check(obj, partner, face);
    u32 result;

    /* the hammer hit counts: Fawful is knocked up */
    if (lookup == 0)
    {
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = 192 * ONE_PIXEL;
        obj->arrived = 1;
        obj->motionSpeed = 0x500;
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 0;

        play_sound(SE_DIVE, -1);
        obj->state = fawful_dive_knocked_up;
        result = 0;
    }
    else
    {
        result = lookup;
    }

    return result;
}

static void fawful_dive_crash(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->sprite->rotation = 0;
        Actor *target = obj->target;
        bro_attack_hit(target, obj, obj->pos.x / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                       (target->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER |
                           HIT_COUNTER);

        obj->pos.z = obj->part->homeZ;
        sprite_set_action(obj, FAWFUL_IS_HIT, SAME_SPRITE, 0);
        obj->timer = 30;
        obj->state = fawful_dive_lie;
    }
}

static void fawful_dive_lie(Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = NULL;
}

static void fawful_beams_charge(Actor *obj)
{
    sprite_set_action(obj, HEADGEAR_CHARGES_BEAMS, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_BEAMS_CHARGE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = fawful_beams_shoot;
}

static void fawful_beams_run_out(Actor *obj)
{
    Actor *chainB = obj->child->child;

    fawful_beam_flow(obj->child);
    fawful_beam_flow_2(chainB);
    u8 activeCount = 0;

    for (s32 i = 0; i < 12; i++)
    {
        if (gFawfulBeamLinks1[i] != 0)
            activeCount++;
        if (gFawfulBeamLinks2[i] != 0)
            activeCount++;
    }

    if (activeCount == 0)
        obj->state = fawful_beams_end;
}

static void fawful_beams_end(Actor *obj)
{
    Actor *first = obj->child;
    Actor *second = first->child;
    Actor *third = second->child;

    actor_release(third->child);
    actor_release(third);
    actor_release(second);
    actor_release(first);
    sound_stop_song(SE_ENEMY_BEAM);
    obj->state = NULL;
}

static void fawful_ring_charge(Actor *obj)
{
    sprite_set_action(obj, HEADGEAR_SPINS_UP, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_RING_CHARGE, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                    obj->part->homeZ / ONE_PIXEL, obj);
    obj->state = fawful_ring_create;
}

static void fawful_ring_grow(Actor *obj)
{
    obj->work[ORBS_RADIUS] += 1;

    if (obj->work[ORBS_RADIUS] >= 114)
    {
        obj->work[ORBS_RADIUS] = 114;
        obj->timer = 300;
        obj->state = fawful_ring_turn;
    }
}

static void fawful_ring_turn(Actor *obj)
{
    if (obj->child == NULL)
    {
        sound_stop_song(SE_APPARITION);
        obj->state = fawful_ring_stop;
        return;
    }

    if (--obj->timer <= 0)
    {
        dodge_signs_show(1);
        obj->work[ORBS_FASTER] = 1;
        obj->timer = 180;
        obj->state = fawful_ring_faster;
    }
}

static void fawful_ring_faster(Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = fawful_ring_grow_more;
}

static void fawful_ring_grow_more(Actor *obj)
{
    if (obj->child == NULL)
    {
        obj->state = fawful_ring_stop;
        return;
    }

    obj->work[ORBS_RADIUS] += 1;

    if (obj->work[ORBS_RADIUS] >= 144)
    {
        obj->timer = 300;
        obj->state = fawful_ring_wait;
    }
}

static void fawful_ring_close(Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = fawful_ring_stop;
}

static void fawful_ring_stop(Actor *obj)
{
    sprite_set_action(obj, HEADGEAR_STOPS_SPINNING, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_RING_STOPS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL,
                    obj);
    sound_stop_song(SE_SPIN);
    obj->state = fawful_ring_end;
}

static void fawful_ring_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HEADGEAR_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

/* A hammer breaks the shot. Returns what hammer_contact_check does. */
static s32 ring_ball_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    effect_spawn_at(EFFECT_RING_ORB_BREAKS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);
    return CONTACT_PARRIED;
}
