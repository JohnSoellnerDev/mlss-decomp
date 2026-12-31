/* Four attacks of Fawful: an energy ball that drops on a hero's head, a dive that circles the hero, two beams
 * that sweep over the ground, and a ring of energy balls that grows around him. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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

extern u16 gFawfulBeamLinks1[];
extern u16 gFawfulBeamLinks2[];

/* What flashes at an eye of the headgear */
static struct Actor *eye_flash_create(struct Actor *obj, struct Actor *prev, s32 left, s32 up)
{
    struct Actor *flash =
        actor_spawn(obj->part, SPRITE_EYE_FLASH, obj->posX / ONE_PIXEL - left, obj->posY / ONE_PIXEL,
                    obj->posZ / ONE_PIXEL + up, obj->sprite->flipX, 1);

    prev->child = flash;
    flash->drawGroup = obj->drawGroup;
    flash->noShadow = 1;
    flash->state = NULL;

    return flash;
}

/* Puts a ball of the ring at its angle on an ellipse that is a third as high as it is wide. */
static void ring_ball_place(struct Actor *obj, s32 radius)
{
    obj->posX = obj->targetX + gCosineTable[(obj->work[ORBS_ANGLE] / 256) & 0xFF] / 64 * radius;
    obj->posY = obj->targetY - gSineTable[(obj->work[ORBS_ANGLE] / 256) & 0xFF] / 64 * (radius / 3);
}

static void fawful_ball_fly_back(struct Actor *obj);
static void fawful_ball_charge(struct Actor *obj);
static void fawful_dive_down(struct Actor *obj);
static void fawful_dive_circle(struct Actor *obj);
static void fawful_beams_sweep(struct Actor *obj);
static void ring_ball_appear(struct Actor *obj);
static void ring_ball_circle(struct Actor *obj);
static void ring_ball_vanish(struct Actor *obj);
static void fawful_ball_end(struct Actor *obj);
static void fawful_ball_rise(struct Actor *obj);
static void fawful_ball_above_hero(struct Actor *obj);
static void fawful_dive_crouch(struct Actor *obj);
static void fawful_ball_missed(struct Actor *obj);
static void fawful_ball_vanish(struct Actor *obj);
static s32 fawful_ball_touch(struct Actor *obj, struct Actor *partner, s32 face);
static s32 fawful_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void fawful_dive_in_air(struct Actor *obj);
static s32 fawful_dive_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void fawful_dive_crash(struct Actor *obj);
static void fawful_dive_lie(struct Actor *obj);
static void fawful_beams_charge(struct Actor *obj);
static void fawful_beams_run_out(struct Actor *obj);
static void fawful_beams_end(struct Actor *obj);
static void fawful_ring_charge(struct Actor *obj);
static void fawful_ring_grow(struct Actor *obj);
static void fawful_ring_turn(struct Actor *obj);
static void fawful_ring_faster(struct Actor *obj);
static void fawful_ring_grow_more(struct Actor *obj);
static void fawful_ring_close(struct Actor *obj);
static void fawful_ring_stop(struct Actor *obj);
static void fawful_ring_end(struct Actor *obj);
static s32 ring_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);

static void fawful_ball_shoot(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FAWFUL_SHOOTS_BALL, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_FAWFUL_BALL_SHOT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        child = actor_spawn(obj->part, SPRITE_FAWFUL_BALL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL + 32, obj->sprite->flipX, 1);
        obj->child = child;
        child->shadow = 3;

        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        contact_list_add_enemy(child);

        child->handlers[CONTACT_BODY] = fawful_ball_touch;
        child->handlers[CONTACT_HAMMER] = fawful_ball_hit_by_hammer;

        child->targetX = obj->posX;
        child->targetY = obj->posY;
        child->targetZ = obj->posZ + 128 * ONE_PIXEL;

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

static void fawful_ball_drop(struct Actor *obj)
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

static void fawful_ball_thrown_back(struct Actor *obj)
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

static void fawful_ball_fly_back(struct Actor *obj)
{
    struct Actor *hitObj;
    struct Actor *hitOwner;

    obj->sprite->rotation += FULL_TURN / 64;

    s32 fromMiddle;

    obj->posX = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->posY = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->posZ = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;

    obj->timer++;

    if (obj->timer > obj->work[ARC_FRAMES])
    {
        play_sound(SE_FLY_BACK, -1);
        effect_spawn_at(EFFECT_BALL_BURST, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                        obj->part->homeZ / ONE_PIXEL, obj);
        hitObj = &obj->part->body;
        hitOwner = hitObj->target;
        bro_attack_hit(hitOwner, hitObj, hitObj->posX / ONE_PIXEL, hitObj->posZ / ONE_PIXEL,
                       (hitOwner->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER |
                           HIT_COUNTER);

        sprite_set_action(hitObj, FAWFUL_IS_HIT, SAME_SPRITE, 0);
        obj->targetX = 30;
        obj->state = fawful_ball_vanish;
        obj->posX = 300 * ONE_PIXEL; /* off screen */
    }
}

u32 fawful_ball(struct Actor *obj)
{
    obj->state = fawful_ball_charge;
    return 1;
}

static void fawful_ball_charge(struct Actor *obj)
{
    sprite_set_action(obj, FAWFUL_CHARGES_BALL, SAME_SPRITE, 0);
    obj->state = fawful_ball_shoot;
}

static void fawful_dive_take_off(struct Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, FAWFUL_FLIES, SAME_SPRITE, 0);

        obj->targetX = obj->posX;
        obj->targetY = obj->posY;
        obj->targetZ = obj->posZ + 128 * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);

        play_sound(SE_FAWFUL_SWOOSH, -1);
        obj->state = fawful_dive_in_air;
    }
}

static void fawful_dive_start(struct Actor *obj)
{
    struct ActorPart *part;
    s32 distX;
    s32 distY;
    s32 steps;
    s32 arcFactor;

    sprite_set_action(obj, FAWFUL_DIVES, SAME_SPRITE, 0);
    obj->targetZ = obj->work[ROUNDS_LEFT];

    obj->dx = obj->baseX / ONE_PIXEL;
    obj->dy = obj->baseY / ONE_PIXEL;
    obj->dh = obj->baseZ / ONE_PIXEL;

    part = obj->target->part;
    distX = part->homeX - obj->dx * ONE_PIXEL;
    distY = part->homeY - obj->dy * ONE_PIXEL;
    steps = gSqrt(distX * distX + distY * distY) / 0x300;
    arcFactor = obj->dh * ONE_PIXEL / (steps * steps);
    if (arcFactor == 1)
        arcFactor = 2;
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
static void fawful_dive_down(struct Actor *obj)
{
    s32 stepsLeft;

    if (--obj->targetX <= 0)
    {
        effect_spawn_at(EFFECT_SLIDE_TRAIL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->targetX = 5;
    }

    obj->sprite->rotation = -(obj->timer * 0x4000) / obj->work[ARC_FRAMES];
    obj->posX = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->posY = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    stepsLeft = obj->timer - obj->work[ARC_FRAMES];
    obj->posZ = (stepsLeft * stepsLeft) * obj->work[ARC_CURVE];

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
static void fawful_dive_circle(struct Actor *obj)
{
    struct ActorPart *part;
    s32 tgtX;
    s32 tgtY;
    s32 tgtH;
    s32 none;
    s32 reset;
    u16 phase[1]; /* one value, but it is kept in memory */
    u16 now;

    if (--obj->targetX <= 0)
    {
        effect_spawn_at(EFFECT_SLIDE_TRAIL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->targetX = 5;
    }

    phase[0] = obj->timer - 384;
    reset = 0; /* these two are loaded here already */
    none = -1;
    obj->timer = *phase;
    obj->sprite->rotation = *phase;

    part = obj->target->part;
    tgtX = part->homeX;
    tgtY = part->homeY;
    tgtH = part->homeZ + 72 * ONE_PIXEL;
    obj->posY = tgtY;
    obj->posX = tgtX + gCosineTable[(obj->timer / 256) & 0xFF] / 64 * 144;
    obj->posZ = tgtH + gSineTable[(obj->timer / 256) & 0xFF] / 64 * 72;

    now = obj->timer;
    if (now > 0x8000)
        obj->work[ROUNDS_HALFWAY] = 1;
    if (now < 0x4000 && obj->work[ROUNDS_HALFWAY] != 0)
    {
        if (obj->target->side != SIDE_HERO)
        {
            play_sound(SE_FAWFUL_SWOOSH, none);
            sprite_set_action(obj, FAWFUL_FLIES, SAME_SPRITE, 0);
            obj->sprite->rotation = reset;
        }
        else
        {
            obj->work[ROUNDS_HALFWAY] = reset;

            if (--obj->work[ROUNDS_LEFT] > 0)
            {
                play_sound(SE_FAWFUL_LOOP, none);
                return;
            }

            play_sound(SE_FAWFUL_SWOOSH, none);
            sprite_set_action(obj, FAWFUL_FLIES, SAME_SPRITE, 0);
            obj->sprite->rotation = reset;
        }

        obj->state = enemy_go_home_when_there;
    }
}

static void fawful_dive_knocked_up(struct Actor *obj)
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
u32 fawful_dive(struct Actor *obj)
{
    if (obj->work[ROUNDS_LEFT] == 0)
        obj->work[ROUNDS_LEFT] = 5;
    obj->state = fawful_dive_crouch;
    return 1;
}

static void fawful_beam_flow(struct Actor *obj)
{
    struct SpriteNode *node = (struct SpriteNode *)&obj->nodes;
    s32 dX = obj->dx * ONE_PIXEL - obj->targetX;
    s32 dY = obj->dy * ONE_PIXEL - obj->targetY;
    s32 dH = (obj->dh + 8) * ONE_PIXEL - obj->targetZ;
    s32 unit = 0x100;
    s32 i = 0;

    while (node != NULL)
    {
        if (gFawfulBeamLinks1[i] != 0)
        {
            node->x = obj->targetX + (gFawfulBeamLinks1[i] * dX) / unit;
            node->y = obj->targetY + (gFawfulBeamLinks1[i] * dY) / unit;
            node->z = obj->targetZ + (gFawfulBeamLinks1[i] * dH) / unit;
            gFawfulBeamLinks1[i] += 12;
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
static void fawful_beam_flow_2(struct Actor *obj)
{
    struct SpriteNode *node = (struct SpriteNode *)&obj->nodes;
    s32 dX = obj->dx * ONE_PIXEL - obj->targetX;
    s32 dY = obj->dy * ONE_PIXEL - obj->targetY;
    s32 dH = (obj->dh + 8) * ONE_PIXEL - obj->targetZ;
    s32 unit = 0x100;
    s32 i = 0;

    while (node != NULL)
    {
        if (gFawfulBeamLinks2[i] != 0)
        {
            node->x = obj->targetX + (gFawfulBeamLinks2[i] * dX) / unit;
            node->y = obj->targetY + (gFawfulBeamLinks2[i] * dY) / unit;
            node->z = obj->targetZ + (gFawfulBeamLinks2[i] * dH) / unit;
            gFawfulBeamLinks2[i] += 12;
            if (gFawfulBeamLinks2[i] >= 256)
            {
                gFawfulBeamLinks2[i] = 0;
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

/* A part of the beams takes Fawful's attack. */
static void beam_part_take_attack(struct Actor *part, struct Actor *obj)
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
static void fawful_beams_shoot(struct Actor *obj)
{
    struct SpriteNode *node;

    if (!obj->sprite->animDone)
        return;

    sprite_set_action(obj, HEADGEAR_SHOOTS_BEAMS, SAME_SPRITE, 0);
    obj->state = fawful_beams_sweep;
    effect_spawn_at(EFFECT_BEAMS_START, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                    obj->part->homeZ / ONE_PIXEL, obj);

    struct Actor *flashA = eye_flash_create(obj, obj, 8, 36);
    struct Actor *flashB = eye_flash_create(obj, flashA, 28, 40);

    struct Actor *beamA =
        actor_spawn(obj->part, SPRITE_EYE_BEAM, obj->posX / ONE_PIXEL - 8, obj->posY / ONE_PIXEL,
                    obj->posZ / ONE_PIXEL + 36, obj->sprite->flipX, 1);

    flashB->child = beamA;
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

    struct SpriteNode *link = (struct SpriteNode *)&beamA->nodes;
    beamA->node = draw_node_take();
    beamA->node->sprite = beamA->sprite;
    beamA->node->chain = link;

    for (s32 i = 0; i < 11; i++)
    {
        node = sprite_node_alloc(beamA->posX, beamA->posY, beamA->posZ);
        link->next = node;
        link = node;
        gFawfulBeamLinks1[i] = 0;
    }

    node->next = NULL;
    beamA->state = NULL;
    beamA->timer = 0;

    struct Actor *beamB =
        actor_spawn(obj->part, SPRITE_EYE_BEAM, obj->posX / ONE_PIXEL - 28, obj->posY / ONE_PIXEL - 8,
                    obj->posZ / ONE_PIXEL + 36, obj->sprite->flipX, 1);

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

    link = (struct SpriteNode *)&beamB->nodes;
    beamB->node = draw_node_take();
    beamB->node->sprite = beamB->sprite;
    beamB->node->chain = link;

    for (s32 j = 0; j < 11; j++)
    {
        node = sprite_node_alloc(beamB->posX, beamB->posY, beamB->posZ);
        link->next = node;
        link = node;
        gFawfulBeamLinks2[j] = 0;
    }

    node->next = NULL;
    beamB->state = NULL;
    beamB->timer = 0;
    obj->timer = 0;

    /* What does the harm where a beam meets the ground. It waits off the screen. */
    struct Actor *markA = actor_spawn(obj->part, SPRITE_EYE_BEAM_MARK, 256, 256, 256, obj->sprite->flipX, 1);
    beamB->child = markA;
    beam_part_take_attack(markA, obj);

    /* What does the harm where a beam meets the ground. It waits off the screen. */
    struct Actor *markB = actor_spawn(obj->part, SPRITE_EYE_BEAM_MARK, 256, 256, 256, obj->sprite->flipX, 1);
    markA->child = markB;
    beam_part_take_attack(markB, obj);

    switch (obj->work[BEAMS_WAY])
    {
    case BEAMS_FROM_RIGHT:

        beamB->work[WORK_RING_ANGLE] = 0x4000;
        beamA->work[WORK_RING_ANGLE] = 0xB600;
        beamB->work[WORK_RING_RADIUS] = 124;
        beamA->work[WORK_RING_RADIUS] = 124;
        beamB->work[WORK_RING_CENTER_X] = 132;
        beamA->work[WORK_RING_CENTER_X] = 160;
        beamB->work[WORK_RING_CENTER_Y] = 204;
        beamA->work[WORK_RING_CENTER_Y] = 30;

        break;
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

    obj->targetX = 30;
    play_sound(SE_ENEMY_BEAM, -1);
}

/* targetX: frames until the beams start to move and to hurt; u.dx: frames of the break in
 * BEAMS_PART_AND_CROSS */
static void fawful_beams_sweep(struct Actor *obj)
{
    struct Actor *beamA = obj->child->child->child;
    struct Actor *beamB = beamA->child;
    struct Actor *markA = beamB->child;
    struct Actor *markB = markA->child;
    struct Actor *flashA;
    struct Actor *flashB;
    s32 i;

    beamA->dx = beamA->work[WORK_RING_CENTER_X] + gCosineTable[(beamA->work[WORK_RING_ANGLE] / 256) & 0xFF] /
                                                      64 * beamA->work[WORK_RING_RADIUS] / 256;
    beamA->dy = beamA->work[WORK_RING_CENTER_Y] - gSineTable[(beamA->work[WORK_RING_ANGLE] / 256) & 0xFF] /
                                                      64 * beamA->work[WORK_RING_RADIUS] / 256;

    beamB->dx = beamB->work[WORK_RING_CENTER_X] + gCosineTable[(beamB->work[WORK_RING_ANGLE] / 256) & 0xFF] /
                                                      64 * beamB->work[WORK_RING_RADIUS] / 256;
    beamB->dy = beamB->work[WORK_RING_CENTER_Y] - gSineTable[(beamB->work[WORK_RING_ANGLE] / 256) & 0xFF] /
                                                      64 * beamB->work[WORK_RING_RADIUS] / 256;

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

        markB->posX = beamB->dx * ONE_PIXEL;
        markB->posY = beamB->dy * ONE_PIXEL;
        markB->posZ = beamB->dh * ONE_PIXEL;
    }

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

        markA->posX = beamA->dx * ONE_PIXEL;
        markA->posY = beamA->dy * ONE_PIXEL;
        markA->posZ = beamA->dh * ONE_PIXEL;

        if (obj->targetX > 0)
        {
            if (--obj->targetX == 8)
            {
                sprite_set_action(beamA, EYE_BEAM_IS_WHITE, SAME_SPRITE, 0);
                sprite_set_action(beamB, EYE_BEAM_IS_WHITE, SAME_SPRITE, 0);
            }

            if (obj->targetX <= 0)
            {
                contact_list_add_enemy(markA);
                contact_list_add_enemy(markB);
                sprite_set_action(beamA, EYE_BEAM_IS_PINK, SAME_SPRITE, 0);
                sprite_set_action(beamB, EYE_BEAM_IS_PINK, SAME_SPRITE, 0);
            }
        }
    }

    obj->timer++;
    if ((obj->timer & 1) == 0)
    {
        for (i = 0; gFawfulBeamLinks1[i] != 0 && i < 12; i++)
            ;

        if (i < 12)
            gFawfulBeamLinks1[i] = 1;

        for (i = 0; gFawfulBeamLinks2[i] != 0 && i < 12; i++)
            ;

        if (i < 12)
            gFawfulBeamLinks2[i] = 1;
    }

    fawful_beam_flow(beamA);
    fawful_beam_flow_2(beamB);
    flashA = obj->child;
    flashB = flashA->child;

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
u32 fawful_beams(struct Actor *obj)
{
    if (obj->work[BEAMS_WAY] == 0)
        obj->work[BEAMS_WAY] = mt19937_next() & 3;
    obj->state = fawful_beams_charge;
    return 1;
}

static void fawful_ring_create(struct Actor *obj)
{
    struct Actor *link;
    s32 *chainLen;
    s32 i;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HEADGEAR_SPINS, SAME_SPRITE, 0);
        play_sound(SE_SPIN, -1);
        play_sound(SE_APPARITION, -1);
        effect_spawn_at(EFFECT_RING_STARTS, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                        obj->part->homeZ / ONE_PIXEL, obj);
        chainLen = &obj->work[ORBS_COUNT];

        link = actor_spawn(obj->part, SPRITE_RING_ORB, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL - 10,
                           obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        obj->child = link;

        beam_part_take_attack(link, obj);
        link->work[ORBS_COUNT] = 0;
        link->work[ORBS_ANGLE] = 0;
        contact_list_add_enemy(link);
        link->state = ring_ball_appear;
        link->handlers[CONTACT_HAMMER] = ring_ball_hit_by_hammer;
        link->targetX = obj->baseX;
        link->targetY = obj->baseY - 10 * ONE_PIXEL;

        for (i = 1; i < *chainLen; i++)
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

        link->child = NULL;
        obj->work[ORBS_FASTER] = 0;
        obj->work[ORBS_RADIUS] = 48;
        obj->state = fawful_ring_grow;
    }
}

static void fawful_ring_wait(struct Actor *obj)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (marioPart->body.side != SIDE_HERO && luigiPart->body.side != SIDE_HERO)
        obj->timer = 0;
    if (--obj->timer <= 0)
    {
        obj->work[ORBS_RADIUS] = 0;
        obj->timer = 60;
        obj->state = fawful_ring_close;
    }
}

static void ring_ball_appear(struct Actor *obj)
{
    /* A ball of the ring goes on around Fawful. */
    struct ActorPart *part = obj->part;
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

static void ring_ball_circle(struct Actor *obj)
{
    /* A ball of the ring goes on around Fawful. */
    struct ActorPart *part = obj->part;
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

static void ring_ball_vanish(struct Actor *obj)
{
    ring_ball_place(obj, 144);

    if (obj->part->body.work[ORBS_FASTER])
        obj->work[ORBS_ANGLE] += 0x100;
    else
        obj->work[ORBS_ANGLE] += 224;

    if (obj->sprite->animDone)
        actor_release(obj);
}

u32 fawful_ring(struct Actor *obj)
{
    obj->state = fawful_ring_charge;
    return 1;
}

static void fawful_ball_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FAWFUL_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void fawful_ball_rise(struct Actor *obj)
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

static void fawful_ball_above_hero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 16;
        obj->state = fawful_ball_drop;
    }
}

static void fawful_dive_crouch(struct Actor *obj)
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

static void fawful_ball_missed(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_release(obj);
}

static void fawful_ball_vanish(struct Actor *obj)
{
    obj->targetX -= 1;
    if (obj->targetX <= 0)
    {
        obj->state = NULL;
        actor_release(obj);
    }
}

static s32 fawful_ball_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    play_sound(SE_SHOT_BURST, -1);
    effect_spawn_at(EFFECT_BALL_BURST, obj->target->part->homeX / ONE_PIXEL,
                    obj->target->part->homeY / ONE_PIXEL, obj->target->part->homeZ / ONE_PIXEL, obj);
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = NULL;
    actor_release(obj);

    return 0;
}

static s32 fawful_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->state = fawful_ball_thrown_back;
    play_sound(SE_SHOT_BURST, -1);
    return CONTACT_PARRIED;
}

static void fawful_dive_in_air(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_FAWFUL_LOOP, -1);
        obj->state = fawful_dive_start;
    }
}

static s32 fawful_dive_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 lookup = hammer_contact_check(obj, partner, face);
    u32 result;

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

static void fawful_dive_crash(struct Actor *obj)
{
    struct Actor *target;

    if (obj->motionLeft == 0)
    {
        obj->sprite->rotation = 0;
        target = obj->target;
        bro_attack_hit(target, obj, obj->posX / ONE_PIXEL, obj->posZ / ONE_PIXEL,
                       (target->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER |
                           HIT_COUNTER);
        obj->posZ = obj->part->homeZ;
        sprite_set_action(obj, FAWFUL_IS_HIT, SAME_SPRITE, 0);
        obj->timer = 30;

        obj->state = fawful_dive_lie;
    }
}

static void fawful_dive_lie(struct Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = NULL;
}

static void fawful_beams_charge(struct Actor *obj)
{
    sprite_set_action(obj, HEADGEAR_CHARGES_BEAMS, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_BEAMS_CHARGE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = fawful_beams_shoot;
}

static void fawful_beams_run_out(struct Actor *obj)
{
    struct Actor *chainB = obj->child->child;
    u8 activeCount;
    s32 i;

    fawful_beam_flow(obj->child);
    fawful_beam_flow_2(chainB);

    activeCount = 0;
    for (i = 0; i < 12; i++)
    {
        if (gFawfulBeamLinks1[i] != 0)
            activeCount++;
        if (gFawfulBeamLinks2[i] != 0)
            activeCount++;
    }

    if (activeCount == 0)
        obj->state = fawful_beams_end;
}

static void fawful_beams_end(struct Actor *obj)
{
    struct Actor *first = obj->child;
    struct Actor *second = first->child;
    struct Actor *third = second->child;

    actor_release(third->child);
    actor_release(third);
    actor_release(second);
    actor_release(first);
    sound_stop_song(SE_ENEMY_BEAM);

    obj->state = NULL;
}

static void fawful_ring_charge(struct Actor *obj)
{
    sprite_set_action(obj, HEADGEAR_SPINS_UP, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_RING_CHARGE, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                    obj->part->homeZ / ONE_PIXEL, obj);
    obj->state = fawful_ring_create;
}

static void fawful_ring_grow(struct Actor *obj)
{
    obj->work[ORBS_RADIUS] += 1;
    if (obj->work[ORBS_RADIUS] >= 114)
    {
        obj->work[ORBS_RADIUS] = 114;
        obj->timer = 300;
        obj->state = fawful_ring_turn;
    }
}

static void fawful_ring_turn(struct Actor *obj)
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

static void fawful_ring_faster(struct Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = fawful_ring_grow_more;
}

static void fawful_ring_grow_more(struct Actor *obj)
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

static void fawful_ring_close(struct Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = fawful_ring_stop;
}

static void fawful_ring_stop(struct Actor *obj)
{
    sprite_set_action(obj, HEADGEAR_STOPS_SPINNING, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_RING_STOPS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL,
                    obj);
    sound_stop_song(SE_SPIN);
    obj->state = fawful_ring_end;
}

static void fawful_ring_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HEADGEAR_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 ring_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    /* A hammer breaks the shot. Returns what hammer_contact_check does. */
    u32 contact = hammer_contact_check(obj, partner, face);
    if (contact != CONTACT_PARRIED)
        return contact;
    effect_spawn_at(EFFECT_RING_ORB_BREAKS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);
    return CONTACT_PARRIED;
}
