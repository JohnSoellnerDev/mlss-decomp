/* Attacks of Cackletta's soul: she stops the heroes and shoots a lightning bolt at each, sends a helper that
 * shoots in fans or strikes himself, drops a ball that loses its strength under hammer blows, or attacks with
 * phantoms. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/beam.h"
#include "battle/enemies/cackletta_soul.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Actions of the soul's head */
enum SoulAction
{
    SOUL_STANDS = 0,
    /* A light flashes in each of its eyes: high for a bolt that will fly over its hero, low for one that will
     * strike the ground. */
    SOUL_SIGNALS_OVER_MARIO = 7,
    SOUL_SIGNALS_OVER_LUIGI = 8,
    SOUL_SIGNALS_OVER_BOTH = 9,
    SOUL_SIGNALS_STRIKES = 10,
    SOUL_RAISES_ARMS = 11,
    SOUL_HOLDS_ARMS_UP = 12,
    SOUL_SHOOTS_LIGHTNING = 13,
    SOUL_CALLS_HELPER = 15,
    SOUL_SENDS_HELPER = 16,
    SOUL_OPENS_MOUTH = 17, /* gathers lightning, or gives the helper an order */
    SOUL_CLOSES_MOUTH = 18,
    SOUL_CHARGES_BALL = 19,
    SOUL_THROWS_BALL = 20,
    SOUL_CALLS_PHANTOMS = 21,
    SOUL_SENDS_PHANTOMS = 22,
    SOUL_ENDS_PHANTOMS = 23
};

/* The helper is a pink Fawful, who shoots with his headgear. At the back it flies higher above his head. */
enum HelperAction
{
    HELPER_HOVERS = 0,
    HELPER_LIFTS_HEADGEAR_FRONT = 2,
    HELPER_CHARGES_FRONT = 3, /* its mouth is open */
    HELPER_STRIKES = 4, /* laughs */
    HELPER_AIMS_FRONT = 5,
    HELPER_LOWERS_HEADGEAR_FRONT = 6,
    HELPER_LIFTS_HEADGEAR_BACK = 7,
    HELPER_CHARGES_BACK = 8,
    HELPER_AIMS_BACK = 9,
    HELPER_LOWERS_HEADGEAR_BACK = 10,
    HELPER_SHOOTS = 13
};

enum HelperShotAction
{
    HELPER_SHOT_FLIES = 0,
    HELPER_SHOT_BURSTS = 1
};

#define DARK_BALL_FLIES 0

/* A phantom is an orb: blue, but pink while it goes for Mario and green for Luigi. The actions for Luigi are
 * always the next ones. */
enum PhantomAction
{
    PHANTOM_APPEARS = 0,
    PHANTOM_IS_THERE = 1,
    PHANTOM_VANISHES = 2,
    PHANTOM_VANISHES_FOR_MARIO = 3,
    PHANTOM_AIMS_AT_MARIO = 5,
    PHANTOM_APPEARS_BY_MARIO = 8
};

/* The ball is first FX_SPRITE_BLUE_ORB and gets another colour with every blow. */
enum SoulSprite
{
    SPRITE_SOUL_BOLT = 0x4025,
    SPRITE_SOUL_BOLT_FLASH = 0x4026,
    SPRITE_HELPER_ORB = 0x4028, /* the helper before he takes shape */
    SPRITE_SOUL_HELPER = 0x4029,
    SPRITE_WHITE_ORB = 0x402C,
    SPRITE_YELLOW_ORB = 0x402D,
    SPRITE_PINK_ORB = 0x402E,
    SPRITE_PHANTOM = 0x402F,
    SPRITE_PHANTOM_TRAIL = 0x4030 /* its action is the hero (PARTY_*) */
};

enum SoulEffect
{
    EFFECT_SOUL_RAISES_ARMS = 0x2983, /* flashing crosses, it gets dark */
    EFFECT_SOUL_SHOOTS_LIGHTNING = 0x29CA, /* a flash */
    EFFECT_SOUL_CHARGES_BALL = 0x29D2, /* a blue orb grows */
    EFFECT_SOUL_THROWS_BALL = 0x29DB, /* a flash, the map shakes */
    EFFECT_DARK_BALL_SINKS = 0x29E8, /* a ring of dust on the ground */
    EFFECT_DARK_BALL_HIT = 0x29F1,
    EFFECT_DARK_BALL_HITS_HERO = 0x2A0C,
    EFFECT_DARK_BALL_BURSTS = 0x2A32, /* looks the same */
    EFFECT_SOUL_CALLS_PHANTOMS = 0x2A58,
    EFFECT_SOUL_SENDS_PHANTOM = 0x2A61, /* a flash, the map shakes */
    EFFECT_PHANTOM_HIT = 0x2A6E,
    EFFECT_PHANTOM_HITS_SOUL = 0x2A76,
    EFFECT_PHANTOM_HITS_HERO = 0x2A7E,
    EFFECT_PHANTOM_SMOKE = 0x2A86, /* behind one that flies back */
    EFFECT_SOUL_CALLS_HELPER = 0x2A8B,
    EFFECT_SOUL_SENDS_HELPER = 0x2A94, /* this and the next two: lilac smoke */
    EFFECT_HELPER_TAKES_SHAPE = 0x2A9D,
    EFFECT_HELPER_GONE = 0x2AA6
};

enum SoulSound
{
    SE_SOUL_SIGNALS = 0x42,
    SE_LIGHTNING_CHARGE = SE_SPIN_UP,
    SE_HELPER_CHANGES_SPOT = 0xD7,
    SE_HELPER_IS_HIT = 0xE3,
    SE_HELPER_STRIKES = 0xE6
};

/* The helper's two spots. gSoulHelperSpot is where he came to first: it does not change when he flies to the
 * other one, so there he still shoots as at the first. */
enum HelperSpot
{
    HELPER_SPOT_FRONT = 0,
    HELPER_SPOT_BACK = 1
};

/* What became of the helper who was sent to strike: work.helperWatch.outcome and enemyState */
enum HelperOutcome
{
    HELPER_IS_GONE = 1, /* a hammer has hit him */
    HELPER_IS_BACK = 2
};

/* SE_LIGHTNING_CHARGE comes again after so many frames (u.dx) until the bolts are gone. */
#define LIGHTNING_SOUND_INTERVAL 10

/* Which bolts fly over their hero; any other value: both strike the ground. */
enum LightningPattern
{
    LIGHTNING_OVER_MARIO = 0,
    LIGHTNING_OVER_LUIGI = 1,
    LIGHTNING_OVER_BOTH = 2,
};

/* where each bolt ends (8.8); [PARTY_*] */
extern s32 gLightningTargetX[];
extern s32 gLightningTargetY[];
extern s32 gLightningTargetH[];

/* Sets the target to one of the helper's two spots. */
#define HELPER_TO_SPOT(obj, spot, height) \
    if ((spot) == HELPER_SPOT_FRONT)      \
    {                                     \
        (obj)->targetX = PIXELS(120);     \
        (obj)->targetY = PIXELS(128);     \
        (obj)->targetZ = (height);        \
    }                                     \
    else                                  \
    {                                     \
        (obj)->targetX = PIXELS(112);     \
        (obj)->targetY = PIXELS(96);      \
        (obj)->targetZ = (height);        \
    }

/* Creates one of the bolts at a place given relative to the soul, in pixels. */
#define ADD_BOLT(shot, prev, id, ofsX, ofsY, ofsZ)                                                           \
    shot = actor_spawn(obj->part, SPRITE_SOUL_BOLT, TO_PIXELS(obj->posX) + (ofsX),                           \
                       TO_PIXELS(obj->posY) + (ofsY), TO_PIXELS(obj->posZ) + (ofsZ), obj->sprite->oam.flipX, \
                       1);                                                                                   \
    prev->child = shot;                                                                                      \
    shot->u.dx = 0;                                                                                          \
    shot->flags.noShadow = 1;                                                                                \
    shot->targetX = shot->baseX;                                                                             \
    shot->targetY = shot->baseY;                                                                             \
    shot->targetZ = shot->baseZ;                                                                             \
    shot->drawGroup = 0;                                                                                     \
    shot->mode.side = SIDE_OUT;                                                                              \
    shot->target = obj->target;                                                                              \
    attach_sprite(shot, ACTOR_NODE(shot));                                                                   \
    last = ACTOR_NODE(shot);                                                                                 \
    for (i = 0; i < 11; i++)                                                                                 \
    {                                                                                                        \
        node = alloc_node_at(shot);                                                                          \
        last->next = node;                                                                                   \
        last = node;                                                                                         \
    }                                                                                                        \
    last->next = NULL;                                                                                       \
    shot->work.bolt.index = (id);                                                                            \
    shot->work.bolt.over = obj->work.pick.variant;                                                           \
    shot->state = lightning_strike;

/* Aims a bolt at its hero, or over them at the left edge of the screen. */
#define AIM_BOLT_AT(id, hero)                    \
    gLightningTargetX[id] = (hero)->part->homeX; \
    gLightningTargetY[id] = (hero)->part->homeY; \
    gLightningTargetH[id] = (hero)->part->homeZ;

#define AIM_BOLT_OVER(id, y, height)     \
    gLightningTargetX[id] = -PIXELS(16); \
    gLightningTargetY[id] = (y);         \
    gLightningTargetH[id] = (height);

void soul_lightning_raise_arms(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, SOUL_RAISES_ARMS, 0, 0);
        play_sound(SE_THROW_RELEASE, -1);
        effect_spawn_at(EFFECT_SOUL_RAISES_ARMS, BASE_PX(obj), obj);
        obj->timer = 60;
        obj->state = soul_lightning_freeze;
    }
}

/* what the heroes and the actors they carry (16 at most) did when they were stopped */
extern void *gFrozenMarioState;
extern void *gFrozenLuigiState;
extern void *gFrozenMarioChildStates[];
extern void *gFrozenLuigiChildStates[];
extern u8 gFrozenMarioChildCount;
extern u8 gFrozenLuigiChildCount;
/* the direction of each bolt, as OAM affine parameters */
extern s16 gLightningCos[];
extern s16 gLightningSin[];

static inline struct SpriteNode *alloc_node_at(struct Actor *obj)
{
    return sprite_node_alloc(obj->posX, obj->posY, obj->posZ);
}

/* The heroes stand still in mid-air until the bolts are gone; their states and those of all they carry are
 * kept meanwhile. */
void soul_lightning_freeze(struct Actor *obj)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *child;

    if (obj->sprite->flags.animDone)
        sprite_set_action(obj, SOUL_HOLDS_ARMS_UP, 0, 0);
    if (--obj->timer <= 0)
    {
        obj->timer = 32;
        mario = &gWorld->slots[SLOT_MARIO]->body;
        luigi = &gWorld->slots[SLOT_LUIGI]->body;
        mario->mode.hurt = 0;
        luigi->mode.hurt = 0;
        gFrozenMarioState = mario->state;
        gFrozenLuigiState = luigi->state;
        mario->sprite->flags.hold = 1;
        luigi->sprite->flags.hold = 1;
        mario->state = hero_frozen;
        luigi->state = hero_frozen;
        gFrozenMarioChildCount = 0;
        gFrozenLuigiChildCount = 0;

        for (child = mario->child; child != NULL; child = child->child)
        {
            child->sprite->flags.hold = 1;
            gFrozenMarioChildStates[gFrozenMarioChildCount++] = child->state;
            child->state = hero_frozen;
        }

        for (child = luigi->child; child != NULL; child = child->child)
        {
            child->sprite->flags.hold = 1;
            gFrozenLuigiChildStates[gFrozenLuigiChildCount++] = child->state;
            child->state = hero_frozen;
        }

        music_set_volume(1, 0, 0);
        play_sound(SE_LIGHTNING_CHARGE, -1);
        gWorld->battleMap->animLock = 1;
        obj->u.dx = LIGHTNING_SOUND_INTERVAL;
        obj->state = soul_lightning_gather;
    }
}

void soul_lightning_gather(struct Actor *obj)
{
    if (--obj->u.dx <= 0)
    {
        play_sound(SE_LIGHTNING_CHARGE, -1);
        obj->u.dx = LIGHTNING_SOUND_INTERVAL;
    }
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, SOUL_OPENS_MOUTH, 0, 0);
        obj->timer = 100;
        obj->state = soul_lightning_shoot;
    }
}

/* Draws the actor's sprite at every point of the list. */
static inline void attach_sprite(struct Actor *child, struct SpriteNode *list)
{
    struct DrawNode *draw = draw_node_take();

    child->node = draw;
    draw->sprite = child->sprite;
    draw->chain = list;
    draw->layer = gWorld->affine.affineNext--;
}

/* A bolt is a chain of 13 points between the hand and gLightningTargetX. One that flies over its hero ends at
 * the left edge of the screen. */
void soul_lightning_shoot(struct Actor *obj)
{
    struct Actor *muzzleA;
    struct Actor *muzzleB;
    struct Actor *shotA;
    struct Actor *shotB;
    struct Actor *mario;
    struct Actor *luigi;
    struct SpriteNode *node;
    struct SpriteNode *last;
    s32 originX;
    s32 originY;
    s32 edgeYA;
    s32 edgeYB;
    s32 i;

    if (--obj->u.dx <= 0)
    {
        play_sound(SE_LIGHTNING_CHARGE, -1);
        obj->u.dx = LIGHTNING_SOUND_INTERVAL;
    }
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, SOUL_SHOOTS_LIGHTNING, 0, 0);
        play_sound(SE_ENERGY_SHOT, -1);
        effect_spawn_at(EFFECT_SOUL_SHOOTS_LIGHTNING, BASE_PX(obj), obj);

        muzzleA = actor_spawn(obj->part, SPRITE_SOUL_BOLT_FLASH, TO_PIXELS(obj->posX) - 26,
                              TO_PIXELS(obj->posY) + 4, TO_PIXELS(obj->posZ) + 87, obj->sprite->oam.flipX, 1);
        muzzleB = actor_spawn(obj->part, SPRITE_SOUL_BOLT_FLASH, TO_PIXELS(obj->posX) - 14,
                              TO_PIXELS(obj->posY) + 5, TO_PIXELS(obj->posZ) + 90, obj->sprite->oam.flipX, 1);
        obj->child = muzzleA;
        muzzleA->child = muzzleB;
        muzzleA->flags.noShadow = 1;
        muzzleA->drawGroup = 0;
        muzzleB->flags.noShadow = 1;
        muzzleB->drawGroup = 0;
        muzzleA->state = lightning_hand_glow;
        muzzleB->state = lightning_hand_glow;

        mario = &gWorld->slots[SLOT_MARIO]->body;
        luigi = &gWorld->slots[SLOT_LUIGI]->body;
        /* where the lines from her hand to the heroes meet the left edge */
        originX = obj->posX - PIXELS(26);
        originY = obj->posY + PIXELS(5);
        edgeYA = (mario->part->homeY - originY) * (-PIXELS(16) - originX) / (mario->part->homeX - originX) +
                 originY;
        edgeYB = (luigi->part->homeY - originY) * (-PIXELS(16) - originX) / (luigi->part->homeX - originX) +
                 originY;

        switch (obj->work.pick.variant)
        {
        case LIGHTNING_OVER_MARIO:
            AIM_BOLT_OVER(PARTY_MARIO, edgeYA, PIXELS(8));
            AIM_BOLT_AT(PARTY_LUIGI, luigi);
            break;
        case LIGHTNING_OVER_LUIGI:
            AIM_BOLT_AT(PARTY_MARIO, mario);
            AIM_BOLT_OVER(PARTY_LUIGI, edgeYB, PIXELS(16));
            break;
        case LIGHTNING_OVER_BOTH:
            AIM_BOLT_OVER(PARTY_MARIO, edgeYA, PIXELS(8));
            AIM_BOLT_OVER(PARTY_LUIGI, edgeYB, PIXELS(16));
            break;
        default:
            AIM_BOLT_AT(PARTY_MARIO, mario);
            AIM_BOLT_AT(PARTY_LUIGI, luigi);
            break;
        }

        ADD_BOLT(shotA, muzzleB, PARTY_MARIO, -26, 5, 87);
        ADD_BOLT(shotB, shotA, PARTY_LUIGI, -14, 6, 90);

        gLightningCos[1] = 0;
        gLightningCos[0] = 0;
        gLightningSin[1] = 0;
        gLightningSin[0] = 0;
        obj->state = soul_lightning_shooting;
    }
}

extern u8 gSoulHelperTurns;
extern u32 gSoulHelperSpot;
extern u8 gPhantomHammerHero;
extern struct Actor *gPhantomTarget;
extern struct Actor *gPhantomHitter;
extern s32 gPhantomTargetDx[];
extern s32 gPhantomTargetDh[];

void soul_lightning_unfreeze(struct Actor *obj)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *child;

    if (--obj->u.dx <= 0)
    {
        play_sound(SE_LIGHTNING_CHARGE, -1);
        obj->u.dx = LIGHTNING_SOUND_INTERVAL;
    }
    if (obj->child != NULL)
        return;
    music_set_volume(1, 0xFF, 0);
    gWorld->battleMap->animLock = 0;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->state == hero_frozen)
    {
        mario->state = gFrozenMarioState;
        mario->sprite->flags.hold = 0;
    }
    if (luigi->state == hero_frozen)
    {
        luigi->state = gFrozenLuigiState;
        luigi->sprite->flags.hold = 0;
    }
    gFrozenMarioChildCount = 0;
    gFrozenLuigiChildCount = 0;
    for (child = mario->child; child != NULL; child = child->child)
    {
        if (child->state == hero_frozen)
        {
            child->sprite->flags.hold = 0;
            child->state = gFrozenMarioChildStates[gFrozenMarioChildCount++];
        }
    }
    for (child = luigi->child; child != NULL; child = child->child)
    {
        if (child->state == hero_frozen)
        {
            child->sprite->flags.hold = 0;
            child->state = gFrozenLuigiChildStates[gFrozenLuigiChildCount++];
        }
    }
    obj->state = NULL;
}

void lightning_strike(struct Actor *obj)
{
    struct ActorPart *parent;
    struct Actor *soul;
    struct Actor *impact;

    obj->u.dx += 0x400;
    lightning_stretch(obj);
    parent = obj->part;
    soul = &parent->body;
    impact = actor_spawn(parent, SPRITE_SOUL_BOLT, TO_PIXELS(gLightningTargetX[obj->work.bolt.index]),
                         TO_PIXELS(gLightningTargetY[obj->work.bolt.index]),
                         TO_PIXELS(gLightningTargetH[obj->work.bolt.index]), 0, 1);
    sprite_set_action(impact, BEAM_HITS_GROUND, 0, 0);
    impact->drawGroup = 0xFF;
    impact->flags.noShadow = 1;
    impact->mode.side = SIDE_OUT;
    impact->target = soul->target;
    impact->attack = soul->attack;
    pass_hit_flags(impact, obj);
    impact->sprite->flags.mode = ANIM_LOOP;
    impact->state = lightning_impact;
    impact->timer = 30;
    impact->child = obj->child;
    impact->work.bolt.index = obj->work.bolt.index;
    impact->work.bolt.over = obj->work.bolt.over;
    impact->child = obj->child;
    obj->child = impact;
    obj->timer = 40;
    if (obj->work.bolt.index == PARTY_MARIO)
    {
        if (obj->work.bolt.over == LIGHTNING_OVER_MARIO || obj->work.bolt.over == LIGHTNING_OVER_BOTH)
            impact->posX = PIXELS(256);
    }
    else
    {
        switch (obj->work.bolt.over)
        {
        case LIGHTNING_OVER_LUIGI:
        case LIGHTNING_OVER_BOTH:
            impact->posX = PIXELS(256);
            break;
        }
    }
    obj->state = lightning_fade;
}

/* In the last 18 frames the bolt gets thinner. */
void lightning_fade(struct Actor *obj)
{
    lightning_stretch(obj);
    if (--obj->timer <= 18)
    {
        s32 pa = DIV(gLightningCos[obj->work.bolt.index] * 18, obj->timer);
        s32 pb = DIV(gLightningSin[obj->work.bolt.index] * 18, obj->timer);

        beam_set_affine(obj, pa, pb);
        if (obj->timer == 1)
            actor_release(obj);
    }
}

/* A low bolt hits a hero on the ground, a high one a hero who is more than 16 pixels up. */
void lightning_impact(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (obj->work.bolt.index == PARTY_MARIO)
    {
        switch (obj->work.bolt.over)
        {
        case LIGHTNING_OVER_MARIO:
        case LIGHTNING_OVER_BOTH:
            if (!mario->mode.hurt && mario->posZ > PIXELS(16))
                enemy_attack_hit(obj, mario, 0xFF);
            break;
        default:
            if (!mario->mode.hurt && mario->posZ == 0)
                enemy_attack_hit(obj, mario, 0xFF);
            break;
        }
    }
    else
    {
        switch (obj->work.bolt.over)
        {
        case LIGHTNING_OVER_LUIGI:
        case LIGHTNING_OVER_BOTH:
            if (!luigi->mode.hurt && luigi->posZ > PIXELS(16))
                enemy_attack_hit(obj, luigi, 0xFF);
            break;
        default:
            if (!luigi->mode.hurt && luigi->posZ == 0)
                enemy_attack_hit(obj, luigi, 0xFF);
            break;
        }
    }
    if (obj->timer-- <= 0)
        actor_release(obj);
}

/* Lays the points of the bolt between its two ends. What it returns was never set; nobody uses it. */
s32 lightning_stretch(struct Actor *obj)
{
    s32 fromX = TO_PIXELS(obj->targetX);
    s32 fromY = TO_PIXELS(obj->targetY);
    s32 fromH = TO_PIXELS(obj->targetZ);
    struct SpriteNode *node;
    s32 toX;
    s32 toY;
    s32 toH;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 cosScaled;
    s32 sinScaled;
    s32 pathLength;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 weight;
    s32 endX;
    s32 endY;
    s32 endH;
    s32 ofsX;
    s32 ofsY;
    s32 ofsH;

    if (obj->child != NULL)
    {
        toX = TO_PIXELS(gLightningTargetX[obj->work.bolt.index]);
        toY = TO_PIXELS(gLightningTargetY[obj->work.bolt.index]);
        toH = TO_PIXELS(gLightningTargetH[obj->work.bolt.index]);
    }
    else
    {
        toX = TO_PIXELS(gLightningTargetX[obj->work.bolt.index]);
        toY = TO_PIXELS(gLightningTargetY[obj->work.bolt.index]);
        toH = TO_PIXELS(gLightningTargetH[obj->work.bolt.index]);
    }
    world_to_screen(&fromX, &fromY, &fromH, 0);
    world_to_screen(&toX, &toY, &toH, 0);
    dx = fromX - toX;
    dy = fromY - toY;
    dist = SQRT(dx * dx + dy * dy);
    cosScaled = DIV(dx << 8, dist);
    sinScaled = DIV(dy << 8, dist);
    gLightningCos[obj->work.bolt.index] = cosScaled;
    gLightningSin[obj->work.bolt.index] = sinScaled;
    beam_set_affine(obj, cosScaled, sinScaled);

    startX = obj->targetX;
    startY = obj->targetY;
    startH = obj->targetZ;
    endX = gLightningTargetX[obj->work.bolt.index];
    endY = gLightningTargetY[obj->work.bolt.index];
    endH = gLightningTargetH[obj->work.bolt.index];
    ofsX = endX - startX;
    ofsY = endY - startY;
    ofsH = endH - startH;
    for (node = ACTOR_NODE(obj), weight = 1; node != NULL; node = node->next, weight += 2)
    {
        node->x = startX + DIV(ofsX * weight, 0x1A);
        node->y = startY + DIV(ofsY * weight, 0x1A);
        node->z = startH + DIV(ofsH * weight, 0x1A);
        if (TO_PIXELS(node->x) < -8)
            node->x = PIXELS(256);
    }
    return pathLength;
}

void soul_dark_ball_throw(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_THROWS_BALL, 0, 0);
        effect_spawn_at(EFFECT_SOUL_THROWS_BALL, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, FX_SPRITE_BLUE_ORB, TO_PIXELS(obj->baseX) - 16,
                            TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 80, obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->showFlags.shadow = 4;
        child->touchFlags.hitOnce = 0;
        child->touchFlags.skipHurt = 0;
        SEND_SHOT(child, obj);
        child->handlers[CONTACT_BODY] = dark_ball_touch;
        child->handlers[CONTACT_HAMMER] = dark_ball_hit_by_hammer;
        MOVE_TO(child, obj->target->part->homeX, obj->target->part->homeY, PIXELS(192), 0x200);
        child->drawGroup = obj->drawGroup;
        child->state = dark_ball_above_hero;
        child->u.dx = 0;
        play_sound(SE_ENEMY_FIRE, -1);
        obj->state = soul_dark_ball_end;
    }
}

/* Every blow takes 51/256 off the damage. */
void dark_ball_sink(struct Actor *shot)
{
    s32 cut;

    shot->targetZ -= 1;
    if (shot->targetZ <= 0)
    {
        effect_spawn_at(EFFECT_DARK_BALL_SINKS, TO_PIXELS(shot->baseX), TO_PIXELS(shot->baseY), 0, shot);
        shot->targetZ = 16;
    }
    shot->work.fall.speed += 0x4C;
    if (shot->work.fall.speed > 0x200)
        shot->work.fall.speed = 0x200;
    shot->posZ -= shot->work.fall.speed;
    if (shot->posZ <= PIXELS(32))
    {
        contact_list_remove(shot);
        cut = shot->dh * 3;
        cut += cut << 4;
        if (cut <= 0x100)
            shot->part->onceScale = 0x100 - cut;
        else
            shot->part->onceScale = 0;
        enemy_attack_hit(shot, shot->target, 0xFF);
        play_sound(SE_SHOT_HITS, -1);
        shot->part->onceScale = 0x100;
        effect_spawn_at(EFFECT_DARK_BALL_HITS_HERO, BASE_PX(shot), shot);
        shot->state = dark_ball_remove;
    }
}

/* Flies up again in another colour; the fourth time it bursts. */
s32 dark_ball_hit_by_hammer(struct Actor *shot, struct Actor *hero, s32 kind)
{
    s32 result = hammer_contact_check(shot, hero, kind);

    if (result != 0)
        return result;
    if (--shot->timer <= 0)
    {
        shot->timer = 1;
        shot->dh++;
        switch (shot->u.dx) /* blows so far */
        {
        case 0:
            sprite_set_action(shot, DARK_BALL_FLIES, SPRITE_WHITE_ORB, 0);
            effect_spawn_at(EFFECT_DARK_BALL_HIT, BASE_PX(shot), shot);
            break;
        case 1:
            sprite_set_action(shot, DARK_BALL_FLIES, SPRITE_YELLOW_ORB, 0);
            effect_spawn_at(EFFECT_DARK_BALL_HIT, BASE_PX(shot), shot);
            break;
        case 2:
            sprite_set_action(shot, DARK_BALL_FLIES, SPRITE_PINK_ORB, 0);
            effect_spawn_at(EFFECT_DARK_BALL_HIT, BASE_PX(shot), shot);
            break;
        default:
            effect_spawn_at(EFFECT_DARK_BALL_BURSTS, BASE_PX(shot), shot);
            actor_release(shot);
            play_sound(SE_SHOT_HITS, -1);
            return 0;
        }
        shot->u.dx++;
    }
    else
    {
        effect_spawn_at(EFFECT_DARK_BALL_HIT, BASE_PX(shot), shot);
    }
    shot->work.fall.speed = -0x700;
    shot->state = dark_ball_sink;
    return -1;
}

/* Actor.dh of the phantoms and of their trails */
#define PHANTOM_BODY 0x1111
#define PHANTOM_TRAIL 0x2222

/* Six phantoms, 80 frames apart. */
void soul_phantoms_send(struct Actor *obj)
{
    struct Actor *child;

    obj->work.turn.time -= 1;
    if (obj->work.turn.time <= 0)
    {
        obj->work.turn.time = 80;
        if (--obj->timer >= 0)
        {
            play_sound(SE_APPARITION, -1);
            effect_spawn_at(EFFECT_SOUL_SENDS_PHANTOM, BASE_PX(obj), obj);
            child =
                actor_spawn(obj->part, SPRITE_PHANTOM, TO_PIXELS(obj->baseX) - 16, TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ) + 48, obj->sprite->oam.flipX, 1);
            child->child = obj->child;
            obj->child = child;
            child->showFlags.shadow = 1;
            child->touchFlags.hitOnce = 0;
            child->touchFlags.skipHurt = 0;
            child->onEnd = actor_end_attack;
            share_attack(child, obj);
            child->drawGroup = obj->drawGroup;
            child->state = phantom_appear;
            child->dh = PHANTOM_BODY;
            child->timer = 3;
        }
        else
        {
            sprite_set_action(obj, SOUL_ENDS_PHANTOMS, 0, 0);
            obj->state = soul_phantoms_end;
        }
    }
}

/* Turns up at two places first and then beside one of the heroes. */
void phantom_vanish(struct Actor *obj)
{
    if (--obj->work.turn.time <= 0)
    {
        if (--obj->timer > 0)
        {
            sprite_set_action(obj, PHANTOM_VANISHES, 0, 0);
            obj->state = phantom_move_on;
        }
        else
        {
            u8 tries = 0;
            u8 hero = mt19937_next() & 1;

            do
            {
                tries++;
                hero++;
                hero &= 1;
            } while (gWorld->slots[hero + SLOT_MARIO]->body.part->hp == 0 && tries <= 2);
            if (tries > 2)
                hero = PARTY_MARIO;
            obj->work.turn.side = hero;
            sprite_set_action(obj, hero + PHANTOM_VANISHES_FOR_MARIO, 0, 0);
            obj->state = phantom_face_hero;
        }
        play_sound(SE_VANISH, -1);
    }
}

/* A trail of four sprites goes with it, a child with dh PHANTOM_TRAIL. */
void phantom_dash_start(struct Actor *obj)
{
    struct Actor *child;
    struct DrawNode *node;
    struct SpriteNode *slot;
    s32 i;

    if (--obj->timer <= 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = phantom_touch;
        obj->handlers[CONTACT_HAMMER] = phantom_hit_by_hammer;
        child = actor_spawn(obj->part, SPRITE_PHANTOM_TRAIL, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) - 2,
                            TO_PIXELS(obj->baseZ), obj->sprite->oam.flipX, 1);
        sprite_set_action(child, obj->work.turn.side, 0, 0);
        child->child = obj->child;
        obj->child = child;
        child->flags.noShadow = 1;
        child->drawGroup = obj->drawGroup;
        child->state = phantom_trail_dash;
        child->dh = PHANTOM_TRAIL;
        slot = ACTOR_NODE(child);
        child->node = draw_node_take();
        child->node->sprite = child->sprite;
        child->node->chain = slot;
        child->node->layer = gWorld->affine.affineNext--;
        for (i = 0; i < 3; i++)
        {
            slot->next = sprite_node_alloc(child->posX, child->posY, child->posZ);
            slot = slot->next;
        }
        slot->next = NULL;
        obj->state = phantom_dash;
    }
}

/* It flies to the soul or one of her other parts, by chance, and hurts it. */
s32 phantom_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind)
{
    u32 missed = hammer_contact_check(obj, other, kind);
    s32 i;
    s32 pick;
    s32 slotBase;
    s32 walkSlot;
    u8 idx;
    struct Actor *child;
    struct ActorPart *walk;

    if (missed != 0)
        return missed;
    gPhantomHitter = other;
    if (other->part->id == PART_ID_MARIO)
        gPhantomHammerHero = missed; /* PARTY_MARIO */
    else
        gPhantomHammerHero = PARTY_LUIGI;
    for (child = obj->part->body.child; child != NULL; child = child->child)
    {
        if (child->dh == PHANTOM_TRAIL)
            actor_release(child);
    }
    effect_spawn_at(EFFECT_PHANTOM_HIT, BASE_PX(obj), obj);
    pick = mt19937_next() & 3;
    gPhantomTarget = NULL;
    walk = obj->part->link;
    slotBase = obj->part->id;
    for (i = 0; i < pick + 1; i++)
    {
        do
        {
            walk = walk->link;
            walkSlot = walk->id;
        } while (walk->hp == 0 || walkSlot == slotBase + 1);
    }
    gPhantomTarget = &walk->body;
    idx = (walkSlot - slotBase);
    MOVE_TO(obj, obj->part->homeX + PIXELS(gPhantomTargetDx[idx]), obj->part->homeY,
            obj->part->homeZ + PIXELS(gPhantomTargetDh[idx]), 0x200);
    obj->timer = 8;
    obj->state = phantom_fly_back;
    return 0;
}

void phantom_fly_back(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_PHANTOM_SMOKE, 8);
    obj->sprite->rotation += ANGLE_TO_SPIN(18);
    if (obj->motionLeft == 0)
    {
        struct Actor *shooter = &gWorld->slots[gPhantomHammerHero + SLOT_MARIO]->body;

        if (gPhantomTarget != NULL)
            bro_attack_hit(shooter, gPhantomTarget, TO_PIXELS(gPhantomTarget->posX),
                           TO_PIXELS(gPhantomTarget->posZ), HIT_BY(shooter) | HIT_HAMMER | HIT_COUNTER);
        play_sound(SE_FLY_BACK, -1);
        effect_spawn_at(EFFECT_PHANTOM_HITS_SOUL, BASE_PX(obj), obj);
        obj->state = phantom_remove;
    }
}

/* He hovers at one of two spots. */
void soul_helper_call_send(struct Actor *obj)
{
    struct Actor *child;
    u32 side;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_SENDS_HELPER, 0, 0);
        play_sound(SE_LAUNCH, -1);
        effect_spawn_at(EFFECT_SOUL_SENDS_HELPER, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, SPRITE_HELPER_ORB, TO_PIXELS(obj->baseX) - 16,
                            TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 64, obj->sprite->oam.flipX, 1);
        child->child = obj->child;
        obj->child = child;
        child->flags.noShadow = 1;
        child->drawGroup = obj->drawGroup;
        child->state = helper_take_shape;
        child->touchFlags.hitOnce = 0;
        child->touchFlags.skipHurt = 0;
        child->onEnd = actor_end_attack;
        share_attack(child, obj);
        side = mt19937_next() & 1;
        gSoulHelperSpot = side;
        HELPER_TO_SPOT(child, side, PIXELS(40));
        START_MOVE(child, 0x300);
        obj->state = soul_helper_call_end;
    }
}

void helper_take_shape(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        effect_spawn_at(EFFECT_HELPER_TAKES_SHAPE, BASE_PX(obj), obj);
        sprite_set_action(obj, HELPER_HOVERS, SPRITE_SOUL_HELPER, 0);
        obj->flags.noShadow = 0;
        obj->showFlags.shadow = 1;
        if (gSoulHelperSpot == HELPER_SPOT_FRONT)
            obj->posZ = PIXELS(24);
        else
            obj->posZ = PIXELS(24);
        obj->state = NULL;
        gSoulHelperTurns = 1;
        play_sound(SE_BUMP, -1);
    }
}

void helper_shoot_change_spot(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, HELPER_HOVERS, SPRITE_SOUL_HELPER, 0);
        obj->work.helper.fans -= 1;
        if (obj->work.helper.fans > 0)
        {
            obj->work.helper.spot = (obj->work.helper.spot + 1) & 1;
            HELPER_TO_SPOT(obj, obj->work.helper.spot, PIXELS(24));
            START_MOVE(obj, 0x300);
            obj->state = helper_shoot_arrive;
            play_sound(SE_HELPER_CHANGES_SPOT, -1);
        }
        else
        {
            obj->state = NULL;
        }
    }
}

/* Six shots along a line across the heroes' places, from the far end if he hovers at the other spot. */
void helper_shoot_add_shot(struct Actor *obj)
{
    s32 place = obj->work.helper.shot;
    s32 stepX;
    s32 stepY;
    s32 destX;
    s32 destY;
    struct Actor *child;

    if (gSoulHelperSpot != HELPER_SPOT_FRONT)
        place = 5 - place;
    stepX = -0x4CC;
    stepY = 0xB33;
    destX = stepX * place + PIXELS(64);
    destY = place;
    destY = destY * stepY + PIXELS(80);
    child = actor_spawn(obj->part, SPRITE_ENERGY_BALL, TO_PIXELS(obj->baseX) - 16, TO_PIXELS(obj->baseY) + 4,
                        TO_PIXELS(obj->baseZ) + 56, obj->sprite->oam.flipX, 1);
    child->child = obj->child;
    obj->child = child;
    child->showFlags.shadow = 1;
    child->drawGroup = obj->drawGroup;
    child->state = helper_shot_land;
    MOVE_TO(child, destX, destY, 0, 0x400);
    child->touchFlags.hitOnce = 0;
    child->touchFlags.skipHurt = 0;
    SEND_SHOT(child, obj);
}

void soul_helper_strike_order(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_OPENS_MOUTH, 0, 0);
        obj->state = soul_helper_strike_watch;
        obj->work.helperWatch.outcome = 0;
        if (obj->child == NULL)
        {
            obj->state = NULL;
        }
        else
        {
            struct Actor *child = obj->child;

            MOVE_TO(child, obj->target->part->homeX + PIXELS(28), obj->target->part->homeY, 0, 0x300);
            if (obj->target->part->id == PART_ID_MARIO)
                child->u.dx = PARTY_MARIO;
            else
                child->u.dx = PARTY_LUIGI;
            child->state = helper_strike_wind_up;
        }
    }
}

void helper_strike_go_back(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        sprite_set_action(obj, HELPER_HOVERS, 0, 0);
        HELPER_TO_SPOT(obj, gSoulHelperSpot, PIXELS(24));
        START_MOVE(obj, 0x300);
        obj->state = helper_strike_end;
    }
}

void helper_strike_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct ActorPart *mainObj;

        obj->state = NULL;
        mainObj = obj->part;
        mainObj->body.work.helperWatch.outcome = HELPER_IS_BACK;
        mainObj->enemyState = HELPER_IS_BACK;
    }
}

void helper_strike_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, HELPER_STRIKES, SPRITE_SOUL_HELPER, 0);
        play_sound(SE_HELPER_STRIKES, -1);
        obj->timer = 4;
        obj->state = helper_strike_go_back;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = helper_strike_hit_by_hammer;
    }
}

void soul_helper_strike_watch(struct Actor *obj)
{
    if (obj->work.helperWatch.outcome != 0)
    {
        if (obj->work.helperWatch.outcome == HELPER_IS_GONE)
            gSoulHelperTurns = 0;
        else
            gSoulHelperTurns++;
        obj->state = NULL;
    }
}

void helper_shot_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, HELPER_SHOT_BURSTS, 0, 0);
        obj->state = helper_shot_burst;
        play_sound(SE_SHOT_BURST, -1);
    }
}

void helper_shoot_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        obj->state = helper_shoot_turn;
}

void helper_shoot_turn(struct Actor *obj)
{
    if (gSoulHelperSpot == HELPER_SPOT_FRONT)
        sprite_set_action(obj, HELPER_LIFTS_HEADGEAR_FRONT, SPRITE_SOUL_HELPER, 0);
    else
        sprite_set_action(obj, HELPER_LIFTS_HEADGEAR_BACK, SPRITE_SOUL_HELPER, 0);
    obj->state = helper_shoot_charge;
}

void soul_helper_call_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void phantom_remove(struct Actor *obj)
{
    actor_release(obj);
}

s32 phantom_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *child;

    effect_spawn_at(EFFECT_PHANTOM_HITS_HERO, BASE_PX(obj), obj);
    enemy_attack_hit(obj, partner, 0xFF);
    contact_list_remove(obj);
    actor_release(obj);
    for (child = obj->part->body.child; child != NULL; child = child->child)
    {
        if (child->dh == PHANTOM_TRAIL)
            actor_release(child);
    }
    return 0;
}

void phantom_trail_dash(struct Actor *obj)
{
    struct SpriteNode *node;
    s32 carry = obj->posX;

    obj->posX = carry - 0x280;
    for (node = obj->nodes; node != NULL; node = node->next)
    {
        s32 prev = node->x;

        node->x = carry;
        carry = prev;
    }
    if (TO_PIXELS(obj->posX) <= -40)
        actor_release(obj);
}

void phantom_dash(struct Actor *obj)
{
    obj->posX -= 0x280;
    if (TO_PIXELS(obj->posX) <= -32)
        actor_release(obj);
}

void phantom_face_hero(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *hero = gWorld->slots[obj->work.turn.side + SLOT_MARIO]->body.part;

        obj->posX = hero->homeX + PIXELS(56);
        obj->posY = hero->homeY + PIXELS(2);
        obj->posZ = hero->homeZ;
        sprite_set_action(obj, obj->work.turn.side + PHANTOM_APPEARS_BY_MARIO, 0, 0);
        obj->state = phantom_aim;
    }
}

void phantom_move_on(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        s32 spawnX;
        s32 spawnY;
        s32 spawnH;
        s32 keepSearching = 1;

        do
        {
            spawnX = ((mt19937_next() % 7) + 1) << 13;
            spawnY = ((mt19937_next() & 7) + 4) << 12;
            spawnH = ((mt19937_next() & 3) + 2) << 12;
            if (spawnX > PIXELS(88))
                break;
            if (spawnH > spawnY - PIXELS(48))
                keepSearching = 0;
        } while (keepSearching);
        obj->posX = spawnX;
        obj->posY = spawnY;
        obj->posZ = spawnH;
        sprite_set_action(obj, PHANTOM_APPEARS, 0, 0);
        obj->state = phantom_appear;
    }
}

void phantom_appear(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, PHANTOM_IS_THERE, 0, 0);
        obj->work.turn.time = 4;
        obj->state = phantom_vanish;
    }
}

void soul_phantoms_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, 0, 0);
        obj->state = NULL;
    }
}

s32 dark_ball_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return -1;
}

void dark_ball_remove(struct Actor *obj)
{
    actor_release(obj);
}

void dark_ball_above_hero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->work.fall.speed = 0x100;
        obj->targetZ = 16;
        obj->timer = 1;
        obj->dh = 0;
        obj->state = dark_ball_sink;
        play_sound(SE_FIRE_BALL, -1);
    }
}

void soul_dark_ball_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void soul_lightning_shooting(struct Actor *obj)
{
    if (--obj->u.dx <= 0)
    {
        play_sound(SE_LIGHTNING_CHARGE, -1);
        obj->u.dx = LIGHTNING_SOUND_INTERVAL;
    }
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_SHOOTS_LIGHTNING, 0, 0);
        obj->state = soul_lightning_lower_arms;
    }
}

void lightning_hand_glow(struct Actor *obj)
{
    if (obj->child == NULL)
        actor_release(obj);
}

void hero_frozen(struct Actor *obj)
{
}

u32 soul_phantoms(struct Actor *obj)
{
    obj->state = soul_phantoms_charge;
    return 1;
}

u32 soul_dark_ball(struct Actor *obj)
{
    obj->state = soul_dark_ball_charge;
    return 1;
}

u32 soul_helper_strike(struct Actor *obj)
{
    obj->state = soul_helper_strike_order;
    return 1;
}

u32 soul_helper_dismiss(struct Actor *obj)
{
    obj->state = soul_helper_remove;
    return 1;
}

/* The argument is the number of fans he shoots; he changes his spot in between. */
u32 soul_helper_shoot(struct Actor *obj)
{
    obj->state = soul_helper_shoot_order;
    return 1;
}

u32 soul_helper_call(struct Actor *obj)
{
    obj->state = soul_helper_call_charge;
    return 1;
}

u32 soul_lightning(struct Actor *obj)
{
    obj->state = soul_lightning_show;
    return 1;
}

/* That is his end. */
s32 helper_strike_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = hammer_contact_check(obj, partner, kind);
    struct ActorPart *part;

    if (result != 0)
        return result;
    contact_list_remove(obj);
    play_sound(SE_HELPER_IS_HIT, -1);
    effect_spawn_at(EFFECT_HELPER_GONE, BASE_PX(obj), obj);
    actor_release(obj);
    part = obj->part;
    part->body.work.helperWatch.outcome = HELPER_IS_GONE;
    part->enemyState = HELPER_IS_GONE;
    return -1;
}

void soul_helper_remove(struct Actor *obj)
{
    struct Actor *child = obj->child;

    effect_spawn_at(EFFECT_HELPER_GONE, BASE_PX(child), child);
    actor_release(obj->child);
    obj->state = NULL;
    play_sound(SE_BUMP, -1);
    gSoulHelperTurns = 0;
}

void helper_shot_burst(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_release(obj);
}

void helper_shoot_charge(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (gSoulHelperSpot == HELPER_SPOT_FRONT)
            sprite_set_action(obj, HELPER_CHARGES_FRONT, SPRITE_SOUL_HELPER, 0);
        else
            sprite_set_action(obj, HELPER_CHARGES_BACK, SPRITE_SOUL_HELPER, 0);
        obj->timer = 6;
        obj->state = helper_shoot_open;
    }
}

void soul_helper_shoot_order(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        obj->state = NULL;
    }
    else
    {
        struct Actor *child;

        sprite_set_action(obj, SOUL_OPENS_MOUTH, 0, 0);
        obj->state = soul_helper_shoot_watch;
        child = obj->child;
        child->work.helper.fans = obj->work.target.count;
        child->state = helper_shoot_turn;
    }
}

void soul_helper_call_charge(struct Actor *obj)
{
    sprite_set_action(obj, SOUL_CALLS_HELPER, 0, 0);
    effect_spawn_at(EFFECT_SOUL_CALLS_HELPER, BASE_PX(obj), obj);
    play_sound(SE_VANISH, -1);
    obj->state = soul_helper_call_send;
}

void phantom_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, obj->work.turn.side + PHANTOM_AIMS_AT_MARIO, 0, 0);
        obj->timer = 20;
        obj->state = phantom_dash_start;
    }
}

void soul_phantoms_charge(struct Actor *obj)
{
    sprite_set_action(obj, SOUL_CALLS_PHANTOMS, 0, 0);
    effect_spawn_at(EFFECT_SOUL_CALLS_PHANTOMS, BASE_PX(obj), obj);
    obj->state = soul_phantoms_start;
}

void soul_dark_ball_charge(struct Actor *obj)
{
    sprite_set_action(obj, SOUL_CHARGES_BALL, 0, 0);
    effect_spawn_at(EFFECT_SOUL_CHARGES_BALL, BASE_PX(obj), obj);
    play_sound(SE_ENERGY_CHARGE, -1);
    obj->state = soul_dark_ball_throw;
}

void soul_lightning_lower_arms(struct Actor *obj)
{
    if (--obj->u.dx <= 0)
    {
        play_sound(SE_LIGHTNING_CHARGE, -1);
        obj->u.dx = LIGHTNING_SOUND_INTERVAL;
    }
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, 0, 0);
        obj->state = soul_lightning_unfreeze;
    }
}

/* The pose tells which bolts will fly over their hero, who then must not jump. */
void soul_lightning_show(struct Actor *obj)
{
    s32 pattern;

    obj->work.pick.variant = pattern = mt19937_next() & 3;
    switch (pattern)
    {
    case LIGHTNING_OVER_MARIO:
        sprite_set_action(obj, SOUL_SIGNALS_OVER_MARIO, 0, 0);
        break;
    case LIGHTNING_OVER_LUIGI:
        sprite_set_action(obj, SOUL_SIGNALS_OVER_LUIGI, 0, 0);
        break;
    case LIGHTNING_OVER_BOTH:
        sprite_set_action(obj, SOUL_SIGNALS_OVER_BOTH, 0, 0);
        break;
    default:
        sprite_set_action(obj, SOUL_SIGNALS_STRIKES, 0, 0);
        break;
    }
    obj->state = soul_lightning_raise_arms;
    obj->timer = 4;
    play_sound(SE_SOUL_SIGNALS, -1);
}

void helper_shoot_open(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if (gSoulHelperSpot == HELPER_SPOT_FRONT)
            sprite_set_action(obj, HELPER_AIMS_FRONT, SPRITE_SOUL_HELPER, 0);
        else
            sprite_set_action(obj, HELPER_AIMS_BACK, SPRITE_SOUL_HELPER, 0);
        obj->state = helper_shoot_start;
    }
}

void soul_helper_shoot_watch(struct Actor *obj)
{
    if (obj->child->state == NULL)
    {
        sprite_set_action(obj, SOUL_CLOSES_MOUTH, 0, 0);
        obj->state = soul_helper_shoot_end;
    }
}

void soul_phantoms_start(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_SENDS_PHANTOMS, 0, 0);
        obj->timer = 6;
        obj->work.turn.time = 0;
        obj->state = soul_phantoms_send;
    }
}

void helper_shoot_start(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, HELPER_SHOOTS, SPRITE_SOUL_HELPER, 0);
        obj->state = helper_shoot_begin_fan;
    }
}

void soul_helper_shoot_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, 0, 0);
        obj->state = NULL;
        gSoulHelperTurns++;
    }
}

void helper_shoot_begin_fan(struct Actor *obj)
{
    sprite_set_action(obj, HELPER_SHOOTS, SPRITE_SOUL_HELPER, 0);
    obj->state = helper_shoot_fan;
    obj->work.helper.pause = 0;
    obj->work.helper.shot = 0;
}

void helper_shoot_fan(struct Actor *obj)
{
    obj->work.helper.pause -= 1;
    if (obj->work.helper.pause <= 0)
    {
        helper_shoot_add_shot(obj);
        play_sound(SE_ENEMY_FIRE, -1);
        obj->work.helper.pause = 6;
        obj->work.helper.shot += 1;
        if (obj->work.helper.shot > 5 && obj->sprite->flags.animDone)
        {
            if (gSoulHelperSpot == HELPER_SPOT_FRONT)
                sprite_set_action(obj, HELPER_LOWERS_HEADGEAR_FRONT, SPRITE_SOUL_HELPER, 0);
            else
                sprite_set_action(obj, HELPER_LOWERS_HEADGEAR_BACK, SPRITE_SOUL_HELPER, 0);
            obj->state = helper_shoot_change_spot;
        }
    }
}
