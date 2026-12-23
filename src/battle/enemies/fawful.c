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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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
    SPRITE_EYE_BEAM = 0x414B, /* one link of it */
    SPRITE_EYE_BEAM_MARK = 0x414C, /* the light where a beam meets the ground */
    SPRITE_EYE_FLASH = 0x414D,
    SPRITE_RING_ORB = 0x414E
};

enum FawfulEffect
{
    EFFECT_FAWFUL_BALL_SHOT = 0x2266,
    EFFECT_BALL_BURST = 0x226E,
    EFFECT_SLIDE_TRAIL = 0x2276, /* small stars, left behind every 5 frames of a dive */
    EFFECT_BEAMS_CHARGE = 0x22C0, /* particles; the screen gets dark */
    EFFECT_BEAMS_START = 0x22D4, /* a circle of light */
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

/* How the two beams sweep over the ground (work.beams.way) */
enum BeamSweep
{
    BEAMS_FROM_RIGHT = 0, /* from two corners across the heroes; their ways cross */
    BEAMS_CROSS = 1, /* along one arc, towards and past each other; faster than the rest */
    BEAMS_PART = 2, /* from the middle of that arc to its ends */
    BEAMS_PART_AND_CROSS = 3,
    BEAMS_WAIT = 4 /* between the two halves of 3 */
};

extern u16 gFawfulBeamLinks1[];
extern u16 gFawfulBeamLinks2[];

void fawful_ball_shoot(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, FAWFUL_SHOOTS_BALL, 0, 0);
        effect_spawn_at(EFFECT_FAWFUL_BALL_SHOT, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, SPRITE_FAWFUL_BALL, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                            TO_PIXELS(obj->baseZ) + 32, obj->sprite->oam.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 3);
        SEND_SHOT(child, obj);
        child->handlers[CONTACT_BODY] = fawful_ball_touch;
        child->handlers[CONTACT_HAMMER] = fawful_ball_hit_by_hammer;
        MOVE_TO(child, obj->posX, obj->posY, obj->posZ + PIXELS(128), 0x400);
        child->drawGroup = obj->drawGroup;
        child->state = fawful_ball_rise;
        play_sound(SE_ENERGY_SHOT, -1);
        obj->state = fawful_ball_end;
    }
}

void fawful_ball_drop(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, FAWFUL_BALL_FALLS, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x280);
        obj->state = fawful_ball_missed;
    }
}

void fawful_ball_thrown_back(struct Actor *obj)
{
    sprite_set_action(obj, FAWFUL_BALL_FLIES_BACK, 0, 0);
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    ARC_FROM_BASE(obj);
    START_ARC(obj, PIXELS(48), 0x400);
    obj->timer = 0;
    obj->state = fawful_ball_fly_back;
}

void fawful_ball_fly_back(struct Actor *obj)
{
    struct Actor *hitObj;
    struct Actor *hitOwner;
    s32 arc;

    obj->sprite->rotation += 0x400;
    FLY_ARC(obj, PIXELS(48));
    if (obj->timer > obj->work.arc.frames)
    {
        play_sound(SE_FLY_BACK, -1);
        effect_spawn_at(EFFECT_BALL_BURST, HOME_PX(obj->part), obj);
        hitObj = &obj->part->body;
        hitOwner = hitObj->target;
        bro_attack_hit(hitOwner, hitObj, TO_PIXELS(hitObj->posX), TO_PIXELS(hitObj->posZ),
                       HIT_BY(hitOwner) | HIT_HAMMER | HIT_COUNTER);
        sprite_set_action(hitObj, FAWFUL_IS_HIT, 0, 0);
        obj->targetX = 30;
        obj->state = fawful_ball_vanish;
        obj->posX = PIXELS(300); /* off screen */
    }
}

void fawful_dive_take_off(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, FAWFUL_FLIES, 0, 0);
        MOVE_TO(obj, obj->posX, obj->posY, obj->posZ + PIXELS(128), 0x400);
        play_sound(SE_FAWFUL_SWOOSH, -1);
        obj->state = fawful_dive_in_air;
    }
}

void fawful_dive_start(struct Actor *obj)
{
    struct ActorPart *part;
    s32 distX;
    s32 distY;
    s32 steps;
    s32 arcFactor;

    sprite_set_action(obj, FAWFUL_DIVES, 0, 0);
    obj->targetZ = obj->work.rounds.left;
    ARC_FROM_BASE(obj);
    part = obj->target->part;
    distX = part->homeX - PIXELS(obj->u.dx);
    distY = part->homeY - PIXELS(obj->dy);
    steps = SQRT(distX * distX + distY * distY) / 0x300;
    arcFactor = PIXELS(obj->dh) / (steps * steps);
    if (arcFactor == 1)
        arcFactor = 2;
    obj->work.arc.curve = arcFactor;
    obj->work.arc.frames = steps;
    obj->work.arc.dx = distX;
    obj->work.arc.dy = distY;
    obj->timer = 0;
    obj->touchFlags.hitOnce = 0;
    obj->touchFlags.skipHurt = 0;
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_HAMMER] = fawful_dive_hit_by_hammer;
    obj->state = fawful_dive_down;
    obj->targetX = 5;
}

/* The lower half of an arc, from above Fawful to the hero's feet. */
void fawful_dive_down(struct Actor *obj)
{
    s32 stepsLeft;

    if (--obj->targetX <= 0)
    {
        effect_spawn_at(EFFECT_SLIDE_TRAIL, BASE_PX(obj), obj);
        obj->targetX = 5;
    }
    obj->sprite->rotation = -(obj->timer * ANGLE_TO_SPIN(0x40)) / obj->work.arc.frames;
    ARC_MOVE(obj, obj);
    stepsLeft = obj->timer - obj->work.arc.frames;
    obj->posZ = (stepsLeft * stepsLeft) * obj->work.arc.curve;
    obj->timer++;
    if (obj->timer > obj->work.arc.frames)
    {
        obj->timer = ANGLE_TO_SPIN(0xC0);
        obj->work.arc.frames = 0;
        obj->work.rounds.left = obj->targetZ;
        obj->state = fawful_dive_circle;
    }
}

static inline void set_hover_phase(struct Actor *obj, const u16 *phase)
{
    obj->timer = *phase;
    obj->sprite->rotation = *phase;
}

/* Rounds on an ellipse, 288 pixels wide and 144 high, that touches the ground where the hero stands. */
void fawful_dive_circle(struct Actor *obj)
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
        effect_spawn_at(EFFECT_SLIDE_TRAIL, BASE_PX(obj), obj);
        obj->targetX = 5;
    }
    phase[0] = obj->timer - 0x180;
    reset = 0; /* these two are loaded here already */
    none = -1;
    set_hover_phase(obj, phase);
    part = obj->target->part;
    tgtX = part->homeX;
    tgtY = part->homeY;
    tgtH = part->homeZ + PIXELS(72);
    obj->posY = tgtY;
    obj->posX = tgtX + (gCosineTable[(obj->timer / 0x100) & 0xFF] / 0x40) * 144;
    obj->posZ = tgtH + (gSineTable[(obj->timer / 0x100) & 0xFF] / 0x40) * 72;
    now = obj->timer;
    if (now > ANGLE_TO_SPIN(0x80))
        obj->work.rounds.halfway = 1;
    if (now < ANGLE_TO_SPIN(0x40) && obj->work.rounds.halfway != 0)
    {
        if (obj->target->mode.side != SIDE_HERO)
        {
            play_sound(SE_FAWFUL_SWOOSH, none);
            sprite_set_action(obj, FAWFUL_FLIES, 0, 0);
            obj->sprite->rotation = reset;
        }
        else
        {
            obj->work.rounds.halfway = reset;
            if (--obj->work.rounds.left > 0)
            {
                play_sound(SE_FAWFUL_LOOP, none);
                return;
            }
            play_sound(SE_FAWFUL_SWOOSH, none);
            sprite_set_action(obj, FAWFUL_FLIES, 0, 0);
            obj->sprite->rotation = reset;
        }
        obj->state = enemy_go_home_when_there;
    }
}

void fawful_dive_knocked_up(struct Actor *obj)
{
    obj->timer += 0x800;
    obj->sprite->rotation = obj->timer;
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, FAWFUL_IS_HIT, 0, 0);
        obj->sprite->rotation = ANGLE_TO_SPIN(0x80);
        MOVE_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ + PIXELS(32), 0x500);
        play_sound(SE_THUD, -1);
        obj->state = fawful_dive_crash;
    }
}

/* Every link runs from the headgear to the ground; links[] is how far each has come, 0: it waits. */
#define BEAM_FLOW(obj, links)                                    \
    {                                                            \
        struct SpriteNode *node = ACTOR_NODE(obj);               \
        s32 dX = PIXELS(obj->u.dx) - obj->targetX;               \
        s32 dY = PIXELS(obj->dy) - obj->targetY;                 \
        s32 dH = PIXELS(obj->dh + 8) - obj->targetZ;             \
        s32 unit = 0x100;                                        \
        s32 i = 0;                                               \
                                                                 \
        while (node != NULL)                                     \
        {                                                        \
            if (links[i] != 0)                                   \
            {                                                    \
                s32 progress;                                    \
                                                                 \
                node->x = obj->targetX + (links[i] * dX) / unit; \
                node->y = obj->targetY + (links[i] * dY) / unit; \
                node->z = obj->targetZ + (links[i] * dH) / unit; \
                progress = links[i] + 12;                        \
                links[i] = progress;                             \
                if ((u16)progress > 0xFF)                        \
                {                                                \
                    links[i] = 0;                                \
                    obj->timer = 1;                              \
                }                                                \
            }                                                    \
            else                                                 \
            {                                                    \
                node->x = PIXELS(256);                           \
                node->y = PIXELS(256);                           \
                node->z = PIXELS(256);                           \
            }                                                    \
            node = node->next;                                   \
            i++;                                                 \
        }                                                        \
    }

void fawful_beam_flow(struct Actor *obj)
{
    BEAM_FLOW(obj, gFawfulBeamLinks1);
}

/* The same for the other beam. */
void fawful_beam_flow_2(struct Actor *obj)
{
    BEAM_FLOW(obj, gFawfulBeamLinks2);
}

/* What flashes at an eye of the headgear */
static inline struct Actor *eye_flash_create(struct Actor *obj, struct Actor *prev, s32 left, s32 up)
{
    struct Actor *flash =
        actor_spawn(obj->part, SPRITE_EYE_FLASH, TO_PIXELS(obj->posX) - left, TO_PIXELS(obj->posY),
                    TO_PIXELS(obj->posZ) + up, obj->sprite->oam.flipX, 1);

    prev->child = flash;
    flash->drawGroup = obj->drawGroup;
    flash->flags.noShadow = 1;
    flash->state = NULL;
    return flash;
}

/* A beam between an eye and the circle its end moves on, still at its start */
static inline void eye_beam_init(struct Actor *obj, struct Actor *prev, struct Actor *beam)
{
    prev->child = beam;
    beam->showFlags.shadow = 1;
    beam->work.ring.angle = 0;
    beam->targetX = beam->baseX;
    beam->targetY = beam->baseY;
    beam->targetZ = beam->baseZ;
    beam->u.dx = 0;
    beam->dy = 0;
    beam->dh = 0;
    beam->drawGroup = obj->drawGroup;
    beam->mode.side = SIDE_OUT;
    beam->target = obj->target;
}

/* What does the harm where a beam meets the ground. It waits off the screen. */
static inline struct Actor *beam_mark_create(struct Actor *obj, struct Actor *prev)
{
    struct Actor *mark =
        actor_spawn(obj->part, SPRITE_EYE_BEAM_MARK, 256, 256, 256, obj->sprite->oam.flipX, 1);

    prev->child = mark;
    mark->showFlags.shadow = 1;
    mark->drawGroup = obj->drawGroup;
    mark->target = obj->target;
    mark->touchFlags.hitOnce = 0;
    mark->touchFlags.skipHurt = 0;
    mark->onEnd = actor_end_attack;
    mark->attack = obj->attack;
    return mark;
}

/* Both beams end on circles of the same radius around (x, y), in pixels. */
#define BEAMS_PLACE(angle2, angle1, r, x2, x1, y2, y1) \
    {                                                  \
        beamB->work.ring.angle = angle2;               \
        *angleA = angle1;                              \
        beamB->work.ring.radius = r;                   \
        *radiusA = r;                                  \
        beamB->work.ring.centerX = x2;                 \
        *centerXA = x1;                                \
        beamB->work.ring.centerY = y2;                 \
        *centerYA = y1;                                \
    }

/* Creates a flash and a beam for each eye of the headgear and the two spots on the ground, which do the harm.
 * A beam's ring is the circle its end moves on. */
void fawful_beams_shoot(struct Actor *obj)
{
    struct Actor *flashA;
    struct Actor *flashB;
    struct Actor *beamA;
    struct Actor *beamB;
    struct Actor *markA;
    struct Actor *markB;
    struct SpriteNode *link;
    struct SpriteNode *node;
    s32 i;
    s32 j;
    s32 *angleA;
    s32 *radiusA;
    s32 *centerXA;
    s32 *centerYA;

    if (!obj->sprite->flags.animDone)
        return;

    sprite_set_action(obj, HEADGEAR_SHOOTS_BEAMS, 0, 0);
    obj->state = fawful_beams_sweep;
    effect_spawn_at(EFFECT_BEAMS_START, HOME_PX(obj->part), obj);

    flashA = eye_flash_create(obj, obj, 8, 36);
    flashB = eye_flash_create(obj, flashA, 28, 40);

    beamA = actor_spawn(obj->part, SPRITE_EYE_BEAM, TO_PIXELS(obj->posX) - 8, TO_PIXELS(obj->posY),
                        TO_PIXELS(obj->posZ) + 36, obj->sprite->oam.flipX, 1);
    eye_beam_init(obj, flashB, beamA);
    link = ACTOR_NODE(beamA);
    beamA->node = draw_node_take();
    beamA->node->sprite = beamA->sprite;
    beamA->node->chain = link;
    for (i = 0; i < 11; i++)
    {
        node = sprite_node_alloc(beamA->posX, beamA->posY, beamA->posZ);
        link->next = node;
        link = node;
        gFawfulBeamLinks1[i] = 0;
    }
    node->next = NULL;
    beamA->state = NULL;
    beamA->timer = 0;

    beamB = actor_spawn(obj->part, SPRITE_EYE_BEAM, TO_PIXELS(obj->posX) - 28, TO_PIXELS(obj->posY) - 8,
                        TO_PIXELS(obj->posZ) + 36, obj->sprite->oam.flipX, 1);
    eye_beam_init(obj, beamA, beamB);
    link = ACTOR_NODE(beamB);
    beamB->node = draw_node_take();
    beamB->node->sprite = beamB->sprite;
    beamB->node->chain = link;
    angleA = &beamA->work.ring.angle;
    radiusA = &beamA->work.ring.radius;
    centerXA = &beamA->work.ring.centerX;
    centerYA = &beamA->work.ring.centerY;
    for (j = 0; j < 11; j++)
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

    markA = beam_mark_create(obj, beamB);
    markB = beam_mark_create(obj, markA);

    switch (obj->work.beams.way)
    {
    case BEAMS_FROM_RIGHT:
        BEAMS_PLACE(ANGLE_TO_SPIN(0x40), ANGLE_TO_SPIN(0xB6), 124, 132, 160, 204, 30);
        break;
    case BEAMS_CROSS:
        BEAMS_PLACE(ANGLE_TO_SPIN(0x50), ANGLE_TO_SPIN(0x8E), 60, 97, 97, 129, 129);
        break;
    case BEAMS_PART:
        BEAMS_PLACE(ANGLE_TO_SPIN(0x6E), ANGLE_TO_SPIN(0x6E), 60, 97, 97, 129, 129);
        break;
    default:
        BEAMS_PLACE(ANGLE_TO_SPIN(0x6E), ANGLE_TO_SPIN(0x6E), 60, 97, 97, 129, 129);
        break;
    }
    obj->targetX = 30;
    play_sound(SE_ENEMY_BEAM, -1);
}

/* The end of the beam at its angle on the circle it moves on */
static inline void beam_end_on_ring(struct Actor *beam)
{
    beam->u.dx = beam->work.ring.centerX +
                 gCosineTable[(beam->work.ring.angle / 0x100) & 0xFF] / 64 * beam->work.ring.radius / 256;
    beam->dy = beam->work.ring.centerY -
               gSineTable[(beam->work.ring.angle / 0x100) & 0xFF] / 64 * beam->work.ring.radius / 256;
}

static inline void fawful_beams_stop(struct Actor *obj, struct Actor *flashA, struct Actor *flashB)
{
    actor_release(flashA);
    actor_release(flashB);
    sprite_set_action(obj, HEADGEAR_STANDS, 0, 0);
    obj->state = fawful_beams_run_out;
}

/* targetX: frames until the beams start to move and to hurt; u.dx: frames of the break in
 * BEAMS_PART_AND_CROSS */
void fawful_beams_sweep(struct Actor *obj)
{
    struct Actor *beamA = obj->child->child->child;
    struct Actor *beamB = beamA->child;
    struct Actor *markA = beamB->child;
    struct Actor *markB = markA->child;
    struct Actor *flashA;
    struct Actor *flashB;
    s32 i;

    beam_end_on_ring(beamA);
    beam_end_on_ring(beamB);
    if (beamB->timer != 0)
    {
        if (obj->targetX <= 0)
        {
            switch (obj->work.beams.way)
            {
            case BEAMS_FROM_RIGHT:
                beamB->work.ring.angle += ANGLE_TO_SPIN(1);
                break;
            case BEAMS_CROSS:
                beamB->work.ring.angle += 0x180;
                break;
            case BEAMS_PART:
                beamB->work.ring.angle -= ANGLE_TO_SPIN(1);
                break;
            case BEAMS_PART_AND_CROSS:
                beamB->work.ring.angle -= ANGLE_TO_SPIN(1);
                break;
            }
        }
        markB->posX = PIXELS(beamB->u.dx);
        markB->posY = PIXELS(beamB->dy);
        markB->posZ = PIXELS(beamB->dh);
    }
    if (beamA->timer != 0)
    {
        if (obj->targetX <= 0)
        {
            switch (obj->work.beams.way)
            {
            case BEAMS_FROM_RIGHT:
                beamA->work.ring.angle -= ANGLE_TO_SPIN(1);
                break;
            case BEAMS_CROSS:
                beamA->work.ring.angle -= 0x180;
                break;
            case BEAMS_PART:
                beamA->work.ring.angle += ANGLE_TO_SPIN(1);
                break;
            case BEAMS_PART_AND_CROSS:
                beamA->work.ring.angle += ANGLE_TO_SPIN(1);
                break;
            }
        }
        markA->posX = PIXELS(beamA->u.dx);
        markA->posY = PIXELS(beamA->dy);
        markA->posZ = PIXELS(beamA->dh);
        if (obj->targetX > 0)
        {
            if (--obj->targetX == 8)
            {
                sprite_set_action(beamA, EYE_BEAM_IS_WHITE, 0, 0);
                sprite_set_action(beamB, EYE_BEAM_IS_WHITE, 0, 0);
            }
            if (obj->targetX <= 0)
            {
                contact_list_add_enemy(markA);
                contact_list_add_enemy(markB);
                sprite_set_action(beamA, EYE_BEAM_IS_PINK, 0, 0);
                sprite_set_action(beamB, EYE_BEAM_IS_PINK, 0, 0);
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
    switch (obj->work.beams.way)
    {
    case BEAMS_FROM_RIGHT:
        if (beamB->work.ring.angle > ANGLE_TO_SPIN(0x6C))
            fawful_beams_stop(obj, flashA, flashB);
        break;
    case BEAMS_CROSS:
        if (beamB->work.ring.angle > ANGLE_TO_SPIN(0x8E))
            fawful_beams_stop(obj, flashA, flashB);
        break;
    case BEAMS_PART:
        if (beamB->work.ring.angle < ANGLE_TO_SPIN(0x50))
            fawful_beams_stop(obj, flashA, flashB);
        break;
    case BEAMS_PART_AND_CROSS:
        if (beamB->work.ring.angle < ANGLE_TO_SPIN(0x50))
        {
            obj->work.beams.way = BEAMS_WAIT;
            obj->u.dx = 60;
        }
        break;
    default: /* BEAMS_WAIT */
        if (--obj->u.dx <= 0)
        {
            sprite_set_action(beamA, EYE_BEAM_IS_PINK, 0, 0);
            sprite_set_action(beamB, EYE_BEAM_IS_PINK, 0, 0);
            beamB->work.ring.angle = ANGLE_TO_SPIN(0x5A);
            beamA->work.ring.angle = ANGLE_TO_SPIN(0x84);
            beamB->work.ring.radius = 60;
            beamA->work.ring.radius = 60;
            beamB->work.ring.centerX = 97;
            beamA->work.ring.centerX = 97;
            beamB->work.ring.centerY = 129;
            beamA->work.ring.centerY = 129;
            obj->work.beams.way = BEAMS_CROSS;
        }
        else if (obj->u.dx == 8)
        {
            sprite_set_action(beamA, EYE_BEAM_IS_WHITE, 0, 0);
            sprite_set_action(beamB, EYE_BEAM_IS_WHITE, 0, 0);
        }
        break;
    }
}

/* The ball at place index of the ring */
#define RING_BALL_INIT(obj, ball, index, place)                     \
    {                                                               \
        (ball)->showFlags.shadow = 1;                               \
        (ball)->drawGroup = (obj)->drawGroup;                       \
        (ball)->target = (obj)->target;                             \
        (ball)->touchFlags.hitOnce = 0;                             \
        (ball)->touchFlags.skipHurt = 0;                            \
        (ball)->onEnd = actor_end_attack;                           \
        (ball)->attack = (obj)->attack;                             \
        (ball)->work.orbs.count = index;                            \
        (ball)->work.orbs.angle = place;                            \
        contact_list_add_enemy(ball);                               \
        (ball)->state = ring_ball_appear;                           \
        (ball)->handlers[CONTACT_HAMMER] = ring_ball_hit_by_hammer; \
        (ball)->targetX = (obj)->baseX;                             \
        (ball)->targetY = (obj)->baseY - PIXELS(10);                \
    }

void fawful_ring_create(struct Actor *obj)
{
    struct Actor *link;
    s32 *chainLen;
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, HEADGEAR_SPINS, 0, 0);
        play_sound(SE_SPIN, -1);
        play_sound(SE_APPARITION, -1);
        effect_spawn_at(EFFECT_RING_STARTS, HOME_PX(obj->part), obj);
        chainLen = &obj->work.orbs.count;

        link = actor_spawn(obj->part, SPRITE_RING_ORB, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) - 10,
                           TO_PIXELS(obj->baseZ), obj->sprite->oam.flipX, 1);
        obj->child = link;
        RING_BALL_INIT(obj, link, 0, 0);
        for (i = 1; i < *chainLen; i++)
        {
            link->child =
                actor_spawn(obj->part, SPRITE_RING_ORB, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) - 10,
                            TO_PIXELS(obj->baseZ), obj->sprite->oam.flipX, 1);
            link = link->child;
            RING_BALL_INIT(obj, link, i, ANGLE_TO_SPIN((i << 8) / *chainLen));
        }
        link->child = NULL;
        obj->work.orbs.faster = 0;
        obj->work.orbs.radius = 48;
        obj->state = fawful_ring_grow;
    }
}

void fawful_ring_wait(struct Actor *obj)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (marioPart->body.mode.side != SIDE_HERO && luigiPart->body.mode.side != SIDE_HERO)
        obj->timer = 0;
    if (--obj->timer <= 0)
    {
        obj->work.orbs.radius = 0;
        obj->timer = 60;
        obj->state = fawful_ring_close;
    }
}

/* Puts a ball of the ring at its angle on an ellipse that is a third as high as it is wide. */
static inline void ring_ball_place(struct Actor *obj, s32 radius)
{
    obj->posX = obj->targetX + (gCosineTable[(obj->work.orbs.angle / 0x100) & 0xFF] / 0x40) * radius;
    obj->posY = obj->targetY - (gSineTable[(obj->work.orbs.angle / 0x100) & 0xFF] / 0x40) * (radius / 3);
}

static inline void ring_ball_turn(struct Actor *obj, s32 faster)
{
    if (faster)
        obj->work.orbs.angle += ANGLE_TO_SPIN(1);
    else
        obj->work.orbs.angle += 0xE0;
}

/* A ball of the ring goes on around Fawful. */
static inline void ring_ball_move(struct Actor *obj)
{
    struct ActorPart *part = obj->part;

    ring_ball_place(obj, part->body.work.orbs.radius);
    ring_ball_turn(obj, part->body.work.orbs.faster);
}

void ring_ball_appear(struct Actor *obj)
{
    ring_ball_move(obj);
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, RING_ORB_CIRCLES, 0, 0);
        obj->state = ring_ball_circle;
    }
}

void ring_ball_circle(struct Actor *obj)
{
    ring_ball_move(obj);
    if (obj->part->body.work.orbs.radius == 0)
    {
        sprite_set_action(obj, RING_ORB_VANISHES, 0, 0);
        obj->state = ring_ball_vanish;
    }
}

void ring_ball_vanish(struct Actor *obj)
{
    ring_ball_place(obj, 144);
    ring_ball_turn(obj, obj->part->body.work.orbs.faster);
    if (obj->sprite->flags.animDone)
        actor_release(obj);
}

s32 ring_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    return smash_shot(obj, partner, face, EFFECT_RING_ORB_BREAKS);
}

void fawful_ring_close(struct Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = fawful_ring_stop;
}

void fawful_ring_grow(struct Actor *obj)
{
    obj->work.orbs.radius += 1;
    if (obj->work.orbs.radius >= 114)
    {
        obj->work.orbs.radius = 114;
        obj->timer = 300;
        obj->state = fawful_ring_turn;
    }
}

void fawful_beams_run_out(struct Actor *obj)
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

void fawful_dive_crash(struct Actor *obj)
{
    struct Actor *target;

    if (obj->motionLeft == 0)
    {
        obj->sprite->rotation = 0;
        target = obj->target;
        bro_attack_hit(target, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
                       HIT_BY(target) | HIT_HAMMER | HIT_COUNTER);
        obj->posZ = obj->part->homeZ;
        sprite_set_action(obj, FAWFUL_IS_HIT, 0, 0);
        obj->timer = 30;
        obj->state = fawful_dive_lie;
    }
}

s32 fawful_dive_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 lookup = hammer_contact_check(obj, partner, face);
    u32 result;

    if (lookup == 0)
    {
        MOVE_TO(obj, obj->part->homeX, obj->part->homeY, PIXELS(192), 0x500);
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

void fawful_dive_in_air(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_FAWFUL_LOOP, -1);
        obj->state = fawful_dive_start;
    }
}

s32 fawful_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = hammer_contact_check(obj, partner, face);

    if (missed != CONTACT_PARRIED)
        return missed;
    obj->state = fawful_ball_thrown_back;
    play_sound(SE_SHOT_BURST, -1);
    return CONTACT_PARRIED;
}

s32 fawful_ball_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    play_sound(SE_SHOT_BURST, -1);
    effect_spawn_at(EFFECT_BALL_BURST, HOME_PX(obj->target->part), obj);
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = NULL;
    actor_release(obj);
    return 0;
}

void fawful_ball_vanish(struct Actor *obj)
{
    obj->targetX -= 1;
    if (obj->targetX <= 0)
    {
        obj->state = NULL;
        actor_release(obj);
    }
}

void fawful_ball_missed(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_release(obj);
}

void fawful_ball_rise(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY,
                obj->target->part->homeZ + PIXELS(128), 0x300);
        obj->state = fawful_ball_above_hero;
    }
}

void fawful_ball_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, FAWFUL_STANDS, 0, 0);
        obj->state = NULL;
    }
}

u32 fawful_ring(struct Actor *obj)
{
    obj->state = fawful_ring_charge;
    return 1;
}

/* The argument picks how they sweep (enum BeamSweep; 0: by chance). */
u32 fawful_beams(struct Actor *obj)
{
    if (obj->work.beams.way == 0)
        obj->work.beams.way = mt19937_next() & 3;
    obj->state = fawful_beams_charge;
    return 1;
}

/* The argument is the number of rounds (0: 5). */
u32 fawful_dive(struct Actor *obj)
{
    if (obj->work.rounds.left == 0)
        obj->work.rounds.left = 5;
    obj->state = fawful_dive_crouch;
    return 1;
}

u32 fawful_ball(struct Actor *obj)
{
    obj->state = fawful_ball_charge;
    return 1;
}

void fawful_ring_stop(struct Actor *obj)
{
    sprite_set_action(obj, HEADGEAR_STOPS_SPINNING, 0, 0);
    effect_spawn_at(EFFECT_RING_STOPS, BASE_PX(obj), obj);
    sound_stop_song(SE_SPIN);
    obj->state = fawful_ring_end;
}

void fawful_ring_turn(struct Actor *obj)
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
        obj->work.orbs.faster = 1;
        obj->timer = 180;
        obj->state = fawful_ring_faster;
    }
}

void fawful_ring_charge(struct Actor *obj)
{
    sprite_set_action(obj, HEADGEAR_SPINS_UP, 0, 0);
    effect_spawn_at(EFFECT_RING_CHARGE, HOME_PX(obj->part), obj);
    obj->state = fawful_ring_create;
}

void fawful_beams_end(struct Actor *obj)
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

void fawful_beams_charge(struct Actor *obj)
{
    sprite_set_action(obj, HEADGEAR_CHARGES_BEAMS, 0, 0);
    effect_spawn_at(EFFECT_BEAMS_CHARGE, BASE_PX(obj), obj);
    obj->state = fawful_beams_shoot;
}

void fawful_dive_lie(struct Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = NULL;
}

void fawful_dive_crouch(struct Actor *obj)
{
    u16 *timer;

    if (obj->target->part->id == PART_ID_MARIO)
    {
        sprite_set_action(obj, FAWFUL_TAKES_OFF_AT_MARIO, 0, 0);
        timer = &obj->timer;
        *timer = 4;
        obj->state = fawful_dive_take_off;
    }
    else
    {
        sprite_set_action(obj, FAWFUL_TAKES_OFF_AT_LUIGI, 0, 0);
        timer = &obj->timer;
        *timer = 4;
        obj->state = fawful_dive_take_off;
    }
}

void fawful_ball_above_hero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 16;
        obj->state = fawful_ball_drop;
    }
}

void fawful_ball_charge(struct Actor *obj)
{
    sprite_set_action(obj, FAWFUL_CHARGES_BALL, 0, 0);
    obj->state = fawful_ball_shoot;
}

void fawful_ring_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, HEADGEAR_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void fawful_ring_faster(struct Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = fawful_ring_grow_more;
}

void fawful_ring_grow_more(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        obj->state = fawful_ring_stop;
        return;
    }
    obj->work.orbs.radius += 1;
    if (obj->work.orbs.radius >= 144)
    {
        obj->timer = 300;
        obj->state = fawful_ring_wait;
    }
}
