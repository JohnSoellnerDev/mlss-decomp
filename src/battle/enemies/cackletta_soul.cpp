/* Attacks of Cackletta's soul: she stops the heroes and shoots a lightning bolt at each, sends a helper that
 * shoots in fans or strikes himself, drops a ball that loses its strength under hammer blows, or attacks with
 * phantoms. */

#include "global.h"
#include "battle/actor.h"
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
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* one of the two lightning bolts of Cackletta's soul */
enum BoltWork
{
    BOLT_INDEX, /* 0: at Mario, 1: at Luigi */
    BOLT_OVER   /* LIGHTNING_OVER_*: which of them fly over their hero */
};

/* the helper of Cackletta's soul; what he does ends the turn of hers that waits for it */
enum HelperWork
{
    HELPER_SPOT, /* where he flies next (enum HelperSpot), but first always 0 */
    HELPER_FANS, /* still to shoot */
    HELPER_PAUSE,
    HELPER_SHOT
};

enum HelperWatchWork
{
    HELPER_WATCH_OUTCOME /* enum HelperOutcome */
};

/* The helper is a pink Fawful, who shoots with his headgear. At the back it flies higher above his head. */
enum HelperAction
{
    HELPER_HOVERS = 0,
    HELPER_LIFTS_HEADGEAR_FRONT = 2,
    HELPER_CHARGES_FRONT = 3, /* its mouth is open */
    HELPER_STRIKES = 4,       /* laughs */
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
    EFFECT_SOUL_RAISES_ARMS = 0x2983,      /* flashing crosses, it gets dark */
    EFFECT_SOUL_SHOOTS_LIGHTNING = 0x29CA, /* a flash */
    EFFECT_SOUL_CHARGES_BALL = 0x29D2,     /* a blue orb grows */
    EFFECT_SOUL_THROWS_BALL = 0x29DB,      /* a flash, the map shakes */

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

/* What became of the helper who was sent to strike: work[HELPER_WATCH_OUTCOME] and enemyState */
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
s32 gLightningTargetX[2];
s32 gLightningTargetY[2];
s32 gLightningTargetH[2];

/* the direction of each bolt, as OAM affine parameters */
s16 gLightningCos[2];
s16 gLightningSin[2];

u8 gSoulHelperTurns;

/* what the heroes and the actors they carry (16 at most) did when they were stopped */
void *gFrozenMarioState;
void *gFrozenLuigiState;
void *gFrozenMarioChildStates[16];
void *gFrozenLuigiChildStates[16];
u8 gFrozenMarioChildCount;
u8 gFrozenLuigiChildCount;

Actor *gPhantomTarget;
Actor *gPhantomHitter;
u8 gPhantomHammerHero;
u32 gSoulHelperSpot;

s32 gPhantomTargetDx[] = {
#include "data/battle/enemies/cackletta_soul/gPhantomTargetDx.inc"
};

s32 gPhantomTargetDh[] = {
#include "data/battle/enemies/cackletta_soul/gPhantomTargetDh.inc"
};

/* Actor.dh of the phantoms and of their trails */
#define PHANTOM_BODY 0x1111

#define PHANTOM_TRAIL 0x2222

static void soul_lightning_freeze(Actor *obj);
static void soul_lightning_gather(Actor *obj);
static void soul_lightning_shoot(Actor *obj);
static void lightning_strike(Actor *obj);
static void lightning_fade(Actor *obj);
static void lightning_impact(Actor *obj);
static s32 lightning_stretch(Actor *obj);
static void soul_lightning_show(Actor *obj);

static void hero_frozen(Actor *obj);
static void lightning_hand_glow(Actor *obj);
static void soul_lightning_shooting(Actor *obj);
static void soul_lightning_lower_arms(Actor *obj);
static void soul_dark_ball_charge(Actor *obj);
static void soul_phantoms_charge(Actor *obj);
static void soul_phantoms_start(Actor *obj);
static void soul_dark_ball_end(Actor *obj);

static void dark_ball_above_hero(Actor *obj);
static void dark_ball_sink(Actor *shot);
static void dark_ball_remove(Actor *obj);
static s32 dark_ball_hit_by_hammer(Actor *shot, Actor *hero, s32 face);
static void soul_phantoms_send(Actor *obj);
static s32 dark_ball_touch(Actor *obj, Actor *partner, s32 face);
static void soul_phantoms_end(Actor *obj);

static void phantom_appear(Actor *obj);
static void phantom_vanish(Actor *obj);
static void phantom_move_on(Actor *obj);
static void phantom_face_hero(Actor *obj);
static void phantom_aim(Actor *obj);
static void phantom_dash_start(Actor *obj);
static void phantom_dash(Actor *obj);
static s32 phantom_hit_by_hammer(Actor *obj, Actor *other, s32 face);

static void phantom_fly_back(Actor *obj);
static void phantom_trail_dash(Actor *obj);
static s32 phantom_touch(Actor *obj, Actor *partner, s32 face);
static void phantom_remove(Actor *obj);
static void soul_helper_call_charge(Actor *obj);
static void soul_helper_call_send(Actor *obj);
static void soul_helper_call_end(Actor *obj);

static void helper_take_shape(Actor *obj);
static void soul_helper_shoot_order(Actor *obj);
static void soul_helper_shoot_watch(Actor *obj);
static void soul_helper_shoot_end(Actor *obj);
static void helper_shoot_turn(Actor *obj);
static void helper_shoot_charge(Actor *obj);
static void helper_shoot_open(Actor *obj);

static void helper_shoot_start(Actor *obj);
static void helper_shoot_begin_fan(Actor *obj);
static void helper_shoot_fan(Actor *obj);
static void helper_shoot_change_spot(Actor *obj);
static void helper_shoot_arrive(Actor *obj);
static void helper_shoot_add_shot(Actor *obj);
static void helper_shot_land(Actor *obj);
static void helper_shot_burst(Actor *obj);

static void soul_helper_strike_order(Actor *obj);
static void soul_helper_strike_watch(Actor *obj);
static void helper_strike_wind_up(Actor *obj);
static void helper_strike_go_back(Actor *obj);
static void helper_strike_end(Actor *obj);
static void soul_helper_remove(Actor *obj);
static s32 helper_strike_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

static void soul_lightning_raise_arms(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, SOUL_RAISES_ARMS, SAME_SPRITE, 0);
        play_sound(SE_THROW_RELEASE, -1);
        effect_spawn_at(EFFECT_SOUL_RAISES_ARMS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 60;
        obj->state = soul_lightning_freeze;
    }
}

/* ==========================================================================
 * The heroes frozen by the lightning
 * ========================================================================== */

/* The heroes stand still in mid-air until the bolts are gone; their states and those of all they carry are
 * kept meanwhile. */
static void soul_lightning_freeze(Actor *obj)
{
    /* the soul holds its arms up once its animation is done */
    if (obj->sprite->animDone)
        sprite_set_action(obj, SOUL_HOLDS_ARMS_UP, SAME_SPRITE, 0);

    /* when the timer runs out, the heroes freeze */
    if (--obj->timer <= 0)
    {
        Actor *child;

        obj->timer = 32;
        Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
        Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
        mario->hurt = 0;
        luigi->hurt = 0;

        gFrozenMarioState = mario->state;
        gFrozenLuigiState = luigi->state;
        mario->sprite->hold = 1;
        luigi->sprite->hold = 1;

        mario->state = hero_frozen;
        luigi->state = hero_frozen;
        gFrozenMarioChildCount = 0;
        gFrozenLuigiChildCount = 0;

        /* the pieces attached to Mario freeze too */
        for (child = mario->child; child != NULL; child = child->child)
        {
            child->sprite->hold = 1;
            gFrozenMarioChildStates[gFrozenMarioChildCount++] = child->state;
            child->state = hero_frozen;
        }

        for (child = luigi->child; child != NULL; child = child->child)
        {
            child->sprite->hold = 1;
            gFrozenLuigiChildStates[gFrozenLuigiChildCount++] = child->state;
            child->state = hero_frozen;
        }

        /* the music goes silent and the charge sound plays */
        music_set_volume(1, 0, 0);
        play_sound(SE_LIGHTNING_CHARGE, -1);
        gWorld->battleMap->animLock = 1;
        obj->dx = LIGHTNING_SOUND_INTERVAL;
        obj->state = soul_lightning_gather;
    }
}

static void soul_lightning_gather(Actor *obj)
{
    if (--obj->dx <= 0)
    {
        play_sound(SE_LIGHTNING_CHARGE, -1);
        obj->dx = LIGHTNING_SOUND_INTERVAL;
    }

    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, SOUL_OPENS_MOUTH, SAME_SPRITE, 0);
        obj->timer = 100;
        obj->state = soul_lightning_shoot;
    }
}

/* A bolt is a chain of 13 points between the hand and gLightningTargetX. One that flies over its hero ends at
 * the left edge of the screen. */
static void actor_take_draw_node(Actor *obj, SpriteNode *chain)
{
    DrawNode *draw = draw_node_take();

    obj->node = draw;
    draw->sprite = obj->sprite;
    draw->chain = chain;
    draw->layer = gWorld->affineNext--;
}

/* A bolt of lightning is a chain of 12 points */
static void soul_bolt_init(Actor *bolt, Actor *obj)
{
    bolt->side = SIDE_OUT;
    bolt->target = obj->target;
    actor_take_draw_node(bolt, &bolt->pos);
    SpriteNode *last = &bolt->pos;

    for (s32 i = 0; i < 11; i++)
    {
        SpriteNode *node;

        node = sprite_node_alloc(bolt->pos.x, bolt->pos.y, bolt->pos.z);
        last->next = node;
        last = node;
    }

    last->next = NULL;
}

/* ==========================================================================
 * The soul shoots lightning at the heroes
 * ========================================================================== */

/* The soul's hand charges, then two bolts of lightning fly, aimed at the heroes as the pattern says. */
static void soul_lightning_shoot(Actor *obj)
{
    /* the charge sound plays every few frames */
    if (--obj->dx <= 0)
    {
        play_sound(SE_LIGHTNING_CHARGE, -1);
        obj->dx = LIGHTNING_SOUND_INTERVAL;
    }

    /* when the timer runs out, the bolts are shot */
    if (--obj->timer <= 0)
    {
        Actor *muzzleB;
        Actor *mario;
        Actor *luigi;
        s32 edgeYB;
        s32 edgeYA;

        /* the soul shoots: the pose and its sound */
        sprite_set_action(obj, SOUL_SHOOTS_LIGHTNING, SAME_SPRITE, 0);
        play_sound(SE_ENERGY_SHOT, -1);
        effect_spawn_at(EFFECT_SOUL_SHOOTS_LIGHTNING, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        /* two flashes at the soul's hand, for the two bolts */
        Actor *muzzleA =
            actor_spawn(obj->part, SPRITE_SOUL_BOLT_FLASH, obj->pos.x / ONE_PIXEL - 26,
                        obj->pos.y / ONE_PIXEL + 4, obj->pos.z / ONE_PIXEL + 87, obj->sprite->flipX, 1);
        muzzleB = actor_spawn(obj->part, SPRITE_SOUL_BOLT_FLASH, obj->pos.x / ONE_PIXEL - 14,
                              obj->pos.y / ONE_PIXEL + 5, obj->pos.z / ONE_PIXEL + 90, obj->sprite->flipX, 1);
        obj->child = muzzleA;

        muzzleA->child = muzzleB;
        muzzleA->noShadow = 1;
        muzzleA->drawGroup = 0;
        muzzleB->noShadow = 1;
        muzzleB->drawGroup = 0;

        muzzleA->state = lightning_hand_glow;
        muzzleB->state = lightning_hand_glow;
        mario = &gWorld->slots[SLOT_MARIO]->body;
        luigi = &gWorld->slots[SLOT_LUIGI]->body;

        /* where the lines from her hand to the heroes meet the left edge */
        s32 originX = obj->pos.x - 26 * ONE_PIXEL;
        s32 originY = obj->pos.y + 5 * ONE_PIXEL;
        edgeYA =
            (mario->part->homeY - originY) * (-16 * ONE_PIXEL - originX) / (mario->part->homeX - originX) +
            originY;
        edgeYB =
            (luigi->part->homeY - originY) * (-16 * ONE_PIXEL - originX) / (luigi->part->homeX - originX) +
            originY;

        /* where each hero's bolt ends, by the pattern */
        switch (obj->work[PICK_VARIANT])
        {
        /* over Mario: his bolt passes over him, ending at the left edge */
        case LIGHTNING_OVER_MARIO:
            gLightningTargetX[PARTY_MARIO] = -16 * ONE_PIXEL;
            gLightningTargetY[PARTY_MARIO] = edgeYA;
            gLightningTargetH[PARTY_MARIO] = 8 * ONE_PIXEL;

            gLightningTargetX[PARTY_LUIGI] = luigi->part->homeX;
            gLightningTargetY[PARTY_LUIGI] = luigi->part->homeY;
            gLightningTargetH[PARTY_LUIGI] = luigi->part->homeZ;
            break;

        /* over Luigi: his bolt passes over him, ending at the left edge */
        case LIGHTNING_OVER_LUIGI:
            gLightningTargetX[PARTY_MARIO] = mario->part->homeX;
            gLightningTargetY[PARTY_MARIO] = mario->part->homeY;
            gLightningTargetH[PARTY_MARIO] = mario->part->homeZ;

            gLightningTargetX[PARTY_LUIGI] = -16 * ONE_PIXEL;
            gLightningTargetY[PARTY_LUIGI] = edgeYB;
            gLightningTargetH[PARTY_LUIGI] = 16 * ONE_PIXEL;
            break;

        /* over both: both bolts pass over their heroes */
        case LIGHTNING_OVER_BOTH:
            gLightningTargetX[PARTY_MARIO] = -16 * ONE_PIXEL;
            gLightningTargetY[PARTY_MARIO] = edgeYA;
            gLightningTargetH[PARTY_MARIO] = 8 * ONE_PIXEL;

            gLightningTargetX[PARTY_LUIGI] = -16 * ONE_PIXEL;
            gLightningTargetY[PARTY_LUIGI] = edgeYB;
            gLightningTargetH[PARTY_LUIGI] = 16 * ONE_PIXEL;
            break;

        /* otherwise the bolts end at the heroes' places */
        default:
            gLightningTargetX[PARTY_MARIO] = mario->part->homeX;
            gLightningTargetY[PARTY_MARIO] = mario->part->homeY;
            gLightningTargetH[PARTY_MARIO] = mario->part->homeZ;

            gLightningTargetX[PARTY_LUIGI] = luigi->part->homeX;
            gLightningTargetY[PARTY_LUIGI] = luigi->part->homeY;
            gLightningTargetH[PARTY_LUIGI] = luigi->part->homeZ;
            break;
        }

        /* Creates one of the bolts at a place given relative to the soul, in pixels. */
        Actor *shotA =
            actor_spawn(obj->part, SPRITE_SOUL_BOLT, obj->pos.x / ONE_PIXEL - 26, obj->pos.y / ONE_PIXEL + 5,
                        obj->pos.z / ONE_PIXEL + 87, obj->sprite->flipX, 1);
        muzzleB->child = shotA;

        shotA->dx = 0;
        shotA->noShadow = 1;
        shotA->targetX = shotA->baseX;
        shotA->targetY = shotA->baseY;
        shotA->targetZ = shotA->baseZ;
        shotA->drawGroup = 0;

        /* the bolt for Mario is set up and starts to strike */
        soul_bolt_init(shotA, obj);
        shotA->work[BOLT_INDEX] = PARTY_MARIO;
        shotA->work[BOLT_OVER] = obj->work[PICK_VARIANT];
        shotA->state = lightning_strike;

        /* the second bolt, for Luigi */
        Actor *shotB =
            actor_spawn(obj->part, SPRITE_SOUL_BOLT, obj->pos.x / ONE_PIXEL - 14, obj->pos.y / ONE_PIXEL + 6,
                        obj->pos.z / ONE_PIXEL + 90, obj->sprite->flipX, 1);
        shotA->child = shotB;

        shotB->dx = 0;
        shotB->noShadow = 1;
        shotB->targetX = shotB->baseX;
        shotB->targetY = shotB->baseY;
        shotB->targetZ = shotB->baseZ;
        shotB->drawGroup = 0;

        soul_bolt_init(shotB, obj);
        shotB->work[BOLT_INDEX] = PARTY_LUIGI;
        shotB->work[BOLT_OVER] = obj->work[PICK_VARIANT];
        shotB->state = lightning_strike;

        /* the directions of both bolts are reset */
        gLightningCos[1] = 0;
        gLightningCos[0] = 0;
        gLightningSin[1] = 0;
        gLightningSin[0] = 0;
        obj->state = soul_lightning_shooting;
    }
}

/* ==========================================================================
 * The lightning ends and the heroes are freed
 * ========================================================================== */

/* The heroes are unfrozen when the bolts are gone: their saved states come back and the music is back at
 * full volume. */
static void soul_lightning_unfreeze(Actor *obj)
{
    /* the charge sound repeats while the bolts are out */
    if (--obj->dx <= 0)
    {
        play_sound(SE_LIGHTNING_CHARGE, -1);
        obj->dx = LIGHTNING_SOUND_INTERVAL;
    }

    /* the heroes are freed only when the last bolt is gone */
    if (obj->child != NULL)
        return;

    /* the music and the map animation come back */
    music_set_volume(1, FULL_VOLUME, 0);
    gWorld->battleMap->animLock = 0;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* a frozen hero gets his saved state back */
    if (mario->state == hero_frozen)
    {
        mario->state = gFrozenMarioState;
        mario->sprite->hold = 0;
    }

    if (luigi->state == hero_frozen)
    {
        luigi->state = gFrozenLuigiState;
        luigi->sprite->hold = 0;
    }

    /* the counts of saved child states start over */
    gFrozenMarioChildCount = 0;
    gFrozenLuigiChildCount = 0;

    /* the frozen children get their states back, Mario's first */
    for (Actor *child = mario->child; child != NULL; child = child->child)
    {
        if (child->state == hero_frozen)
        {
            child->sprite->hold = 0;
            child->state = gFrozenMarioChildStates[gFrozenMarioChildCount++];
        }
    }

    for (Actor *child = luigi->child; child != NULL; child = child->child)
    {
        if (child->state == hero_frozen)
        {
            child->sprite->hold = 0;
            child->state = gFrozenLuigiChildStates[gFrozenLuigiChildCount++];
        }
    }

    obj->state = NULL;
}

/* A bolt strikes the ground at its end and spawns an impact there. */
static void lightning_strike(Actor *obj)
{
    obj->dx += 0x400;
    lightning_stretch(obj);
    ActorPart *parent = obj->part;
    Actor *soul = &parent->body;

    /* the impact is spawned where the bolt ends */
    Actor *impact =
        actor_spawn(parent, SPRITE_SOUL_BOLT, gLightningTargetX[obj->work[BOLT_INDEX]] / ONE_PIXEL,
                    gLightningTargetY[obj->work[BOLT_INDEX]] / ONE_PIXEL,
                    gLightningTargetH[obj->work[BOLT_INDEX]] / ONE_PIXEL, 0, 1);
    sprite_set_action(impact, BEAM_HITS_GROUND, SAME_SPRITE, 0);

    /* the impact hurts with the soul's attack */
    impact->drawGroup = -1;
    impact->noShadow = 1;
    impact->side = SIDE_OUT;
    impact->target = soul->target;
    impact->attack = soul->attack;
    impact->hitOnce = obj->hitOnce;
    impact->skipHurt = obj->skipHurt;

    impact->sprite->endMode = ANIM_LOOP;
    impact->state = lightning_impact;
    impact->timer = 30;
    impact->child = obj->child;
    impact->work[BOLT_INDEX] = obj->work[BOLT_INDEX];
    impact->work[BOLT_OVER] = obj->work[BOLT_OVER];
    impact->child = obj->child;

    obj->child = impact;
    obj->timer = 40;

    /* a bolt that passes over its hero: its impact goes far to the right */
    if (obj->work[BOLT_INDEX] == PARTY_MARIO)
    {
        if (obj->work[BOLT_OVER] == LIGHTNING_OVER_MARIO || obj->work[BOLT_OVER] == LIGHTNING_OVER_BOTH)
            impact->pos.x = 256 * ONE_PIXEL;
    }
    else
    {
        /* the same for Luigi's bolt */
        switch (obj->work[BOLT_OVER])
        {
        case LIGHTNING_OVER_LUIGI:
        case LIGHTNING_OVER_BOTH:
            impact->pos.x = 256 * ONE_PIXEL;
            break;
        }
    }

    obj->state = lightning_fade;
}

/* In the last 18 frames the bolt gets thinner. */
static void lightning_fade(Actor *obj)
{
    lightning_stretch(obj);

    if (--obj->timer <= 18)
    {
        s32 pa = DIV(gLightningCos[obj->work[BOLT_INDEX]] * 18, obj->timer);
        s32 pb = DIV(gLightningSin[obj->work[BOLT_INDEX]] * 18, obj->timer);
        OamAffineParams *affine = &gSys.affine[gSys.oamBank][obj->node->layer];

        affine->pa = pa;
        affine->pb = pb;
        affine->pc = -pb;
        affine->pd = pa;

        if (obj->timer == 1)
            actor_release(obj);
    }
}

/* A low bolt hits a hero on the ground, a high one a hero who is more than 16 pixels up. */
static void lightning_impact(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* the bolt is checked against Mario, or else against Luigi */
    if (obj->work[BOLT_INDEX] == PARTY_MARIO)
    {
        /* over Mario or both: he is hit when high up; otherwise when on the ground */
        switch (obj->work[BOLT_OVER])
        {
        case LIGHTNING_OVER_MARIO:
        case LIGHTNING_OVER_BOTH:
            if (!mario->hurt && mario->pos.z > 16 * ONE_PIXEL)
                enemy_attack_hit(obj, mario, FACE_UNKNOWN);

            break;

        default:
            if (!mario->hurt && mario->pos.z == 0)
                enemy_attack_hit(obj, mario, FACE_UNKNOWN);

            break;
        }
    }
    else
    {
        switch (obj->work[BOLT_OVER])
        {
        case LIGHTNING_OVER_LUIGI:
        case LIGHTNING_OVER_BOTH:
            if (!luigi->hurt && luigi->pos.z > 16 * ONE_PIXEL)
                enemy_attack_hit(obj, luigi, FACE_UNKNOWN);

            break;

        default:
            if (!luigi->hurt && luigi->pos.z == 0)
                enemy_attack_hit(obj, luigi, FACE_UNKNOWN);

            break;
        }
    }

    /* the bolt is released when its timer runs out */
    if (obj->timer-- <= 0)
        actor_release(obj);
}

/* Lays the points of the bolt between its two ends. What it returns was never set; nobody uses it. */
static s32 lightning_stretch(Actor *obj)
{
    s32 fromX = obj->targetX / ONE_PIXEL;
    s32 fromY = obj->targetY / ONE_PIXEL;
    s32 fromH = obj->targetZ / ONE_PIXEL;
    SpriteNode *node;
    s32 toX, toY;
    s32 toH;
    s32 dx, dy;
    s32 pathLength;
    s32 weight;

    if (obj->child != NULL)
    {
        toX = gLightningTargetX[obj->work[BOLT_INDEX]] / ONE_PIXEL;
        toY = gLightningTargetY[obj->work[BOLT_INDEX]] / ONE_PIXEL;
        toH = gLightningTargetH[obj->work[BOLT_INDEX]] / ONE_PIXEL;
    }
    else
    {
        toX = gLightningTargetX[obj->work[BOLT_INDEX]] / ONE_PIXEL;
        toY = gLightningTargetY[obj->work[BOLT_INDEX]] / ONE_PIXEL;
        toH = gLightningTargetH[obj->work[BOLT_INDEX]] / ONE_PIXEL;
    }

    /* the ends are turned into screen points */
    world_to_screen(&fromX, &fromY, &fromH, 0);
    world_to_screen(&toX, &toY, &toH, 0);

    /* the direction of the bolt on the screen */
    dx = fromX - toX;
    dy = fromY - toY;
    s32 dist = gSqrt(dx * dx + dy * dy);
    s32 cosScaled = DIV(dx << 8, dist);
    s32 sinScaled = DIV(dy << 8, dist);
    gLightningCos[obj->work[BOLT_INDEX]] = cosScaled;
    gLightningSin[obj->work[BOLT_INDEX]] = sinScaled;

    /* the bolt sprite is turned to that direction */
    OamAffineParams *affine = &gSys.affine[gSys.oamBank][obj->node->layer];
    affine->pa = cosScaled;
    affine->pb = sinScaled;
    affine->pc = -sinScaled;
    affine->pd = cosScaled;

    /* the start and the end of the bolt */
    s32 startX = obj->targetX;
    s32 startY = obj->targetY;
    s32 startH = obj->targetZ;
    s32 endX = gLightningTargetX[obj->work[BOLT_INDEX]];
    s32 endY = gLightningTargetY[obj->work[BOLT_INDEX]];
    s32 endH = gLightningTargetH[obj->work[BOLT_INDEX]];

    s32 ofsX = endX - startX;
    s32 ofsY = endY - startY;
    s32 ofsH = endH - startH;

    /* the points are spread evenly from start to end */
    for (node = &obj->pos, weight = 1; node != NULL; node = node->next, weight += 2)
    {
        node->x = startX + DIV(ofsX * weight, 26);
        node->y = startY + DIV(ofsY * weight, 26);
        node->z = startH + DIV(ofsH * weight, 26);

        /* a point beyond the left edge is moved far to the right */
        if (node->x / ONE_PIXEL < -8)
            node->x = 256 * ONE_PIXEL;
    }

    return pathLength;
}

/* ==========================================================================
 * The soul throws a dark ball
 * ========================================================================== */

/* The soul throws a blue orb that hovers above a hero and then sinks down on him. */
static void soul_dark_ball_throw(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_THROWS_BALL, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_SOUL_THROWS_BALL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        /* the orb starts near the soul */
        Actor *child =
            actor_spawn(obj->part, FX_SPRITE_BLUE_ORB, obj->baseX / ONE_PIXEL - 16,
                        obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 80, obj->sprite->flipX, 1);
        obj->child = child;

        child->shadow = 4;
        child->hitOnce = 0;
        child->skipHurt = 0;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;
        contact_list_add_enemy(child);

        /* touching the orb hurts; a hammer sends it up again */
        child->handlers[CONTACT_BODY] = dark_ball_touch;
        child->handlers[CONTACT_HAMMER] = dark_ball_hit_by_hammer;
        child->targetX = obj->target->part->homeX;
        child->targetY = obj->target->part->homeY;
        child->targetZ = 192 * ONE_PIXEL;

        /* the orb moves to a place above the hero */
        child->arrived = 1;
        child->motionSpeed = 0x200;
        child->motionStart = 0;
        start_motion(child);

        child->drawGroup = obj->drawGroup;
        child->state = dark_ball_above_hero;
        child->dx = 0;
        play_sound(SE_ENEMY_FIRE, -1);
        obj->state = soul_dark_ball_end;
    }
}

bool soul_lightning(Actor *obj)
{
    obj->state = soul_lightning_show;
    return true;
}

/* The pose tells which bolts will fly over their hero, who then must not jump. */
static void soul_lightning_show(Actor *obj)
{
    s32 pattern;

    obj->work[PICK_VARIANT] = pattern = mt19937_next() & 3;

    switch (pattern)
    {
    case LIGHTNING_OVER_MARIO:
        sprite_set_action(obj, SOUL_SIGNALS_OVER_MARIO, SAME_SPRITE, 0);
        break;
    case LIGHTNING_OVER_LUIGI:
        sprite_set_action(obj, SOUL_SIGNALS_OVER_LUIGI, SAME_SPRITE, 0);
        break;
    case LIGHTNING_OVER_BOTH:
        sprite_set_action(obj, SOUL_SIGNALS_OVER_BOTH, SAME_SPRITE, 0);
        break;
    default:
        sprite_set_action(obj, SOUL_SIGNALS_STRIKES, SAME_SPRITE, 0);
        break;
    }

    obj->state = soul_lightning_raise_arms;
    obj->timer = 4;
    play_sound(SE_SOUL_SIGNALS, -1);
}

bool soul_helper_call(Actor *obj)
{
    obj->state = soul_helper_call_charge;
    return true;
}

/* The argument is the number of fans he shoots; he changes his spot in between. */
bool soul_helper_shoot(Actor *obj)
{
    obj->state = soul_helper_shoot_order;
    return true;
}

bool soul_helper_dismiss(Actor *obj)
{
    obj->state = soul_helper_remove;
    return true;
}

bool soul_helper_strike(Actor *obj)
{
    obj->state = soul_helper_strike_order;
    return true;
}

bool soul_dark_ball(Actor *obj)
{
    obj->state = soul_dark_ball_charge;
    return true;
}

bool soul_phantoms(Actor *obj)
{
    obj->state = soul_phantoms_charge;
    return true;
}

static void hero_frozen(Actor *obj) {}

static void lightning_hand_glow(Actor *obj)
{
    if (obj->child == NULL)
        actor_release(obj);
}

static void soul_lightning_shooting(Actor *obj)
{
    if (--obj->dx <= 0)
    {
        play_sound(SE_LIGHTNING_CHARGE, -1);
        obj->dx = LIGHTNING_SOUND_INTERVAL;
    }

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_SHOOTS_LIGHTNING, SAME_SPRITE, 0);
        obj->state = soul_lightning_lower_arms;
    }
}

static void soul_lightning_lower_arms(Actor *obj)
{
    if (--obj->dx <= 0)
    {
        play_sound(SE_LIGHTNING_CHARGE, -1);
        obj->dx = LIGHTNING_SOUND_INTERVAL;
    }

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, SAME_SPRITE, 0);
        obj->state = soul_lightning_unfreeze;
    }
}

static void soul_dark_ball_charge(Actor *obj)
{
    sprite_set_action(obj, SOUL_CHARGES_BALL, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_SOUL_CHARGES_BALL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    play_sound(SE_ENERGY_CHARGE, -1);
    obj->state = soul_dark_ball_throw;
}

static void soul_phantoms_charge(Actor *obj)
{
    sprite_set_action(obj, SOUL_CALLS_PHANTOMS, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_SOUL_CALLS_PHANTOMS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = soul_phantoms_start;
}

static void soul_phantoms_start(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_SENDS_PHANTOMS, SAME_SPRITE, 0);
        obj->timer = 6;
        obj->work[TURN_TIME] = 0;
        obj->state = soul_phantoms_send;
    }
}

static void soul_dark_ball_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void dark_ball_above_hero(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->work[FALL_SPEED] = 0x100;
        obj->targetZ = 16;
        obj->timer = 1;
        obj->dh = 0;
        obj->state = dark_ball_sink;
        play_sound(SE_FIRE_BALL, -1);
    }
}

/* Every blow takes 51/256 off the damage. */
static void dark_ball_sink(Actor *shot)
{
    shot->targetZ -= 1;

    /* every 16 frames the sinking effect shows */
    if (shot->targetZ <= 0)
    {
        effect_spawn_at(EFFECT_DARK_BALL_SINKS, shot->baseX / ONE_PIXEL, shot->baseY / ONE_PIXEL, 0, shot);
        shot->targetZ = 16;
    }

    /* the ball falls faster each frame, up to a limit */
    shot->work[FALL_SPEED] += 0x4C;
    if (shot->work[FALL_SPEED] > 0x200)
        shot->work[FALL_SPEED] = 0x200;

    shot->pos.z -= shot->work[FALL_SPEED];

    /* when the ball is 32 pixels high or lower, it hits its target */
    if (shot->pos.z <= 32 * ONE_PIXEL)
    {
        contact_list_remove(shot);

        s32 cut = shot->dh * 3;
        cut += cut << 4;
        if (cut <= 0x100)
            shot->part->onceScale = 0x100 - cut;
        else
            shot->part->onceScale = 0;

        enemy_attack_hit(shot, shot->target, FACE_UNKNOWN);
        play_sound(SE_SHOT_HITS, -1);
        shot->part->onceScale = 0x100;
        effect_spawn_at(EFFECT_DARK_BALL_HITS_HERO, shot->baseX / ONE_PIXEL, shot->baseY / ONE_PIXEL,
                        shot->baseZ / ONE_PIXEL, shot);
        shot->state = dark_ball_remove;
    }
}

static void dark_ball_remove(Actor *obj)
{
    actor_release(obj);
}

/* Flies up again in another colour; the fourth time it bursts. */
static s32 dark_ball_hit_by_hammer(Actor *shot, Actor *hero, s32 face)
{
    s32 result = hammer_contact_check(shot, hero, face);

    /* only a parried hammer counts */
    if (result != CONTACT_PARRIED)
        return result;

    /* the orb flies up in a new colour when its count is done */
    if (--shot->timer <= 0)
    {
        shot->timer = 1;
        shot->dh++;

        switch (shot->dx) /* blows so far */
        {
        case 0:
            sprite_set_action(shot, DARK_BALL_FLIES, SPRITE_WHITE_ORB, 0);
            effect_spawn_at(EFFECT_DARK_BALL_HIT, shot->baseX / ONE_PIXEL, shot->baseY / ONE_PIXEL,
                            shot->baseZ / ONE_PIXEL, shot);
            break;

        case 1:
            sprite_set_action(shot, DARK_BALL_FLIES, SPRITE_YELLOW_ORB, 0);
            effect_spawn_at(EFFECT_DARK_BALL_HIT, shot->baseX / ONE_PIXEL, shot->baseY / ONE_PIXEL,
                            shot->baseZ / ONE_PIXEL, shot);
            break;

        case 2:
            sprite_set_action(shot, DARK_BALL_FLIES, SPRITE_PINK_ORB, 0);
            effect_spawn_at(EFFECT_DARK_BALL_HIT, shot->baseX / ONE_PIXEL, shot->baseY / ONE_PIXEL,
                            shot->baseZ / ONE_PIXEL, shot);
            break;

        default:
            effect_spawn_at(EFFECT_DARK_BALL_BURSTS, shot->baseX / ONE_PIXEL, shot->baseY / ONE_PIXEL,
                            shot->baseZ / ONE_PIXEL, shot);
            actor_release(shot);
            play_sound(SE_SHOT_HITS, -1);
            return CONTACT_PARRIED;
        }

        /* the next blow is counted */
        shot->dx++;
    }
    else
    {
        effect_spawn_at(EFFECT_DARK_BALL_HIT, shot->baseX / ONE_PIXEL, shot->baseY / ONE_PIXEL,
                        shot->baseZ / ONE_PIXEL, shot);
    }

    /* the orb sinks from here */
    shot->work[FALL_SPEED] = -0x700;
    shot->state = dark_ball_sink;
    return CONTACT_IGNORED;
}

/* ==========================================================================
 * Phantoms appear and dash at the heroes
 * ========================================================================== */

/* Six phantoms, 80 frames apart. */
static void soul_phantoms_send(Actor *obj)
{
    obj->work[TURN_TIME] -= 1;

    /* when the wait is over, the next phantom is sent */
    if (obj->work[TURN_TIME] <= 0)
    {
        obj->work[TURN_TIME] = 80;

        /* while phantoms are left, one is sent; then the soul ends its phantoms */
        if (--obj->timer >= 0)
        {
            Actor *child;

            play_sound(SE_APPARITION, -1);
            effect_spawn_at(EFFECT_SOUL_SENDS_PHANTOM, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);

            child =
                actor_spawn(obj->part, SPRITE_PHANTOM, obj->baseX / ONE_PIXEL - 16,
                            obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 48, obj->sprite->flipX, 1);
            child->child = obj->child;

            /* the new phantom is put first in the soul's child list */
            obj->child = child;
            child->shadow = 1;
            child->hitOnce = 0;
            child->skipHurt = 0;

            child->onEnd = actor_end_attack;
            child->attack = obj->attack;
            child->target = obj->target;
            child->drawGroup = obj->drawGroup;
            child->state = phantom_appear;
            child->dh = PHANTOM_BODY;
            child->timer = 3;
        }
        else
        {
            sprite_set_action(obj, SOUL_ENDS_PHANTOMS, SAME_SPRITE, 0);
            obj->state = soul_phantoms_end;
        }
    }
}

static s32 dark_ball_touch(Actor *obj, Actor *partner, s32 face)
{
    return -1;
}

static void soul_phantoms_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void phantom_appear(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PHANTOM_IS_THERE, SAME_SPRITE, 0);
        obj->work[TURN_TIME] = 4;
        obj->state = phantom_vanish;
    }
}

/* Turns up at two places first and then beside one of the heroes. */
static void phantom_vanish(Actor *obj)
{
    if (--obj->work[TURN_TIME] <= 0)
    {
        /* while places are left, the phantom vanishes and moves on */
        if (--obj->timer > 0)
        {
            sprite_set_action(obj, PHANTOM_VANISHES, SAME_SPRITE, 0);
            obj->state = phantom_move_on;
        }
        else
        {
            u8 tries = 0;
            u8 hero = mt19937_next() & 1;

            /* a hero with no HP is skipped: the other one is tried */
            do
            {
                tries++;
                hero++;
                hero &= 1;
            } while (gWorld->slots[hero + SLOT_MARIO]->body.part->hp == 0 && tries <= 2);

            /* if neither hero can be picked, Mario is */
            if (tries > 2)
                hero = PARTY_MARIO;

            obj->work[TURN_SIDE] = hero;
            sprite_set_action(obj, hero + PHANTOM_VANISHES_FOR_MARIO, SAME_SPRITE, 0);
            obj->state = phantom_face_hero;
        }

        play_sound(SE_VANISH, -1);
    }
}

/* A phantom that has vanished picks a random place to appear at. */
static void phantom_move_on(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        s32 spawnX, spawnY;
        s32 spawnH;
        s32 keepSearching = 1;

        do
        {
            spawnX = ((mt19937_next() % 7) + 1) << 13;
            spawnY = ((mt19937_next() & 7) + 4) << 12;
            spawnH = ((mt19937_next() & 3) + 2) << 12;

            /* a place to the right of 88 pixels is taken */
            if (spawnX > 88 * ONE_PIXEL)
                break;
            if (spawnH > spawnY - 48 * ONE_PIXEL)
                keepSearching = 0;
        } while (keepSearching);

        /* the phantom is moved there and starts to appear */
        obj->pos.x = spawnX;
        obj->pos.y = spawnY;
        obj->pos.z = spawnH;
        sprite_set_action(obj, PHANTOM_APPEARS, SAME_SPRITE, 0);
        obj->state = phantom_appear;
    }
}

static void phantom_face_hero(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *hero = gWorld->slots[obj->work[TURN_SIDE] + SLOT_MARIO]->body.part;

        obj->pos.x = hero->homeX + 56 * ONE_PIXEL;
        obj->pos.y = hero->homeY + 2 * ONE_PIXEL;
        obj->pos.z = hero->homeZ;
        sprite_set_action(obj, obj->work[TURN_SIDE] + PHANTOM_APPEARS_BY_MARIO, SAME_SPRITE, 0);
        obj->state = phantom_aim;
    }
}

static void phantom_aim(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, obj->work[TURN_SIDE] + PHANTOM_AIMS_AT_MARIO, SAME_SPRITE, 0);
        obj->timer = 20;
        obj->state = phantom_dash_start;
    }
}

/* A trail of four sprites goes with it, a child with dh PHANTOM_TRAIL. */
static void phantom_dash_start(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        /* the phantom can touch the heroes now, and a hammer hits it */
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = phantom_touch;
        obj->handlers[CONTACT_HAMMER] = phantom_hit_by_hammer;

        /* the trail is spawned at the phantom's place */
        Actor *child = actor_spawn(obj->part, SPRITE_PHANTOM_TRAIL, obj->baseX / ONE_PIXEL,
                                   obj->baseY / ONE_PIXEL - 2, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        sprite_set_action(child, obj->work[TURN_SIDE], SAME_SPRITE, 0);
        child->child = obj->child;
        obj->child = child;

        child->noShadow = 1;
        child->drawGroup = obj->drawGroup;
        child->state = phantom_trail_dash;
        child->dh = PHANTOM_TRAIL;

        /* the trail's sprites are chained behind the first one */
        SpriteNode *slot = &child->pos;
        child->node = draw_node_take();
        child->node->sprite = child->sprite;
        child->node->chain = slot;
        child->node->layer = gWorld->affineNext--;

        for (s32 i = 0; i < 3; i++)
        {
            slot->next = sprite_node_alloc(child->pos.x, child->pos.y, child->pos.z);
            slot = slot->next;
        }

        slot->next = NULL;
        obj->state = phantom_dash;
    }
}

static void phantom_dash(Actor *obj)
{
    obj->pos.x -= 0x280;
    if (obj->pos.x / ONE_PIXEL <= -32)
        actor_release(obj);
}

/* It flies to the soul or one of her other parts, by chance, and hurts it. */
static s32 phantom_hit_by_hammer(Actor *obj, Actor *other, s32 face)
{
    u32 contact = hammer_contact_check(obj, other, face);
    s32 walkSlot;

    if (contact != CONTACT_PARRIED)
        return contact;

    /* the hitter and its hero are saved for the flight back */
    gPhantomHitter = other;

    if (other->part->id == PART_ID_MARIO)
        gPhantomHammerHero = contact; /* PARTY_MARIO */
    else
        gPhantomHammerHero = PARTY_LUIGI;

    /* the dash trails are removed */
    for (Actor *child = obj->part->body.child; child != NULL; child = child->child)
    {
        if (child->dh == PHANTOM_TRAIL)
            actor_release(child);
    }

    effect_spawn_at(EFFECT_PHANTOM_HIT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    s32 pick = mt19937_next() & 3;
    gPhantomTarget = NULL;
    ActorPart *walk = obj->part->link;
    s32 slotBase = obj->part->id;

    /* a random part is picked; parts with no HP are skipped */
    for (s32 i = 0; i < pick + 1; i++)
    {
        do
        {
            walk = walk->link;
            walkSlot = walk->id;
        } while (walk->hp == 0 || walkSlot == slotBase + 1);
    }

    gPhantomTarget = &walk->body;
    u8 idx = walkSlot - slotBase;
    obj->targetX = obj->part->homeX + gPhantomTargetDx[idx] * ONE_PIXEL;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ + gPhantomTargetDh[idx] * ONE_PIXEL;

    /* the phantom flies to the part it picked */
    obj->arrived = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);
    obj->timer = 8;
    obj->state = phantom_fly_back;
    return CONTACT_PARRIED;
}

/* A hammered phantom flies back to its target and hits it for the hero who hit it. */
static void phantom_fly_back(Actor *obj)
{
    /* smoke comes out every 8 frames */
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_PHANTOM_SMOKE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 8;
    }

    /* the phantom spins as it flies */
    obj->sprite->rotation += 0x1200;

    if (obj->motionLeft == 0)
    {
        /* the hero who hit the phantom is the attacker */
        Actor *shooter = &gWorld->slots[gPhantomHammerHero + SLOT_MARIO]->body;

        /* with a target left, the hit lands */
        if (gPhantomTarget != NULL)
        {
            bro_attack_hit(
                shooter, gPhantomTarget, gPhantomTarget->pos.x / ONE_PIXEL, gPhantomTarget->pos.z / ONE_PIXEL,
                (shooter->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER | HIT_COUNTER);
        }

        /* the phantom hits the soul's part, then is removed */
        play_sound(SE_FLY_BACK, -1);
        effect_spawn_at(EFFECT_PHANTOM_HITS_SOUL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = phantom_remove;
    }
}

static void phantom_trail_dash(Actor *obj)
{
    s32 carry = obj->pos.x;

    obj->pos.x = carry - 0x280;

    for (SpriteNode *node = obj->pos.next; node != NULL; node = node->next)
    {
        s32 prev = node->x;

        node->x = carry;
        carry = prev;
    }

    if (obj->pos.x / ONE_PIXEL <= -40)
        actor_release(obj);
}

static s32 phantom_touch(Actor *obj, Actor *partner, s32 face)
{
    effect_spawn_at(EFFECT_PHANTOM_HITS_HERO, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    contact_list_remove(obj);
    actor_release(obj);

    for (Actor *child = obj->part->body.child; child != NULL; child = child->child)
    {
        if (child->dh == PHANTOM_TRAIL)
            actor_release(child);
    }

    return 0;
}

static void phantom_remove(Actor *obj)
{
    actor_release(obj);
}

static void soul_helper_call_charge(Actor *obj)
{
    sprite_set_action(obj, SOUL_CALLS_HELPER, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_SOUL_CALLS_HELPER, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    play_sound(SE_VANISH, -1);
    obj->state = soul_helper_call_send;
}

/* ==========================================================================
 * The helpers: call, shoot and strike
 * ========================================================================== */

/* He hovers at one of two spots. */
static void soul_helper_call_send(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_SENDS_HELPER, SAME_SPRITE, 0);
        play_sound(SE_LAUNCH, -1);
        effect_spawn_at(EFFECT_SOUL_SENDS_HELPER, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        /* the helper is spawned near the soul */
        Actor *child =
            actor_spawn(obj->part, SPRITE_HELPER_ORB, obj->baseX / ONE_PIXEL - 16, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL + 64, obj->sprite->flipX, 1);
        child->child = obj->child;
        obj->child = child;

        /* the helper gets the soul's attack and takes its shape */
        child->noShadow = 1;
        child->drawGroup = obj->drawGroup;
        child->state = helper_take_shape;
        child->hitOnce = 0;
        child->skipHurt = 0;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        /* the helper's spot is chosen at random, front or back */
        u32 side = mt19937_next() & 1;
        gSoulHelperSpot = side;

        /* Sets the target to one of the helper's two spots. */
        if (side == HELPER_SPOT_FRONT)
        {
            child->targetX = 120 * ONE_PIXEL;
            child->targetY = 128 * ONE_PIXEL;
            child->targetZ = 40 * ONE_PIXEL;
        }
        else
        {
            child->targetX = 112 * ONE_PIXEL;
            child->targetY = 96 * ONE_PIXEL;
            child->targetZ = 40 * ONE_PIXEL;
        }

        /* the helper flies to its spot */
        child->arrived = 1;
        child->motionSpeed = 0x300;
        child->motionStart = 0;
        start_motion(child);
        obj->state = soul_helper_call_end;
    }
}

static void soul_helper_call_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void helper_take_shape(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        effect_spawn_at(EFFECT_HELPER_TAKES_SHAPE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        sprite_set_action(obj, HELPER_HOVERS, SPRITE_SOUL_HELPER, 0);
        obj->noShadow = 0;
        obj->shadow = 1;

        if (gSoulHelperSpot == HELPER_SPOT_FRONT)
            obj->pos.z = 24 * ONE_PIXEL;
        else
            obj->pos.z = 24 * ONE_PIXEL;

        obj->state = NULL;
        gSoulHelperTurns = 1;
        play_sound(SE_BUMP, -1);
    }
}

static void soul_helper_shoot_order(Actor *obj)
{
    if (obj->child == NULL)
    {
        obj->state = NULL;
    }
    else
    {
        sprite_set_action(obj, SOUL_OPENS_MOUTH, SAME_SPRITE, 0);
        obj->state = soul_helper_shoot_watch;
        Actor *child = obj->child;
        child->work[HELPER_FANS] = obj->work[TARGET_COUNT];
        child->state = helper_shoot_turn;
    }
}

static void soul_helper_shoot_watch(Actor *obj)
{
    if (obj->child->state == NULL)
    {
        sprite_set_action(obj, SOUL_CLOSES_MOUTH, SAME_SPRITE, 0);
        obj->state = soul_helper_shoot_end;
    }
}

static void soul_helper_shoot_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
        gSoulHelperTurns++;
    }
}

static void helper_shoot_turn(Actor *obj)
{
    if (gSoulHelperSpot == HELPER_SPOT_FRONT)
        sprite_set_action(obj, HELPER_LIFTS_HEADGEAR_FRONT, SPRITE_SOUL_HELPER, 0);
    else
        sprite_set_action(obj, HELPER_LIFTS_HEADGEAR_BACK, SPRITE_SOUL_HELPER, 0);

    obj->state = helper_shoot_charge;
}

static void helper_shoot_charge(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (gSoulHelperSpot == HELPER_SPOT_FRONT)
            sprite_set_action(obj, HELPER_CHARGES_FRONT, SPRITE_SOUL_HELPER, 0);
        else
            sprite_set_action(obj, HELPER_CHARGES_BACK, SPRITE_SOUL_HELPER, 0);

        obj->timer = 6;
        obj->state = helper_shoot_open;
    }
}

static void helper_shoot_open(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        if (gSoulHelperSpot == HELPER_SPOT_FRONT)
            sprite_set_action(obj, HELPER_AIMS_FRONT, SPRITE_SOUL_HELPER, 0);
        else
            sprite_set_action(obj, HELPER_AIMS_BACK, SPRITE_SOUL_HELPER, 0);

        obj->state = helper_shoot_start;
    }
}

static void helper_shoot_start(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HELPER_SHOOTS, SPRITE_SOUL_HELPER, 0);
        obj->state = helper_shoot_begin_fan;
    }
}

static void helper_shoot_begin_fan(Actor *obj)
{
    sprite_set_action(obj, HELPER_SHOOTS, SPRITE_SOUL_HELPER, 0);
    obj->state = helper_shoot_fan;
    obj->work[HELPER_PAUSE] = 0;
    obj->work[HELPER_SHOT] = 0;
}

static void helper_shoot_fan(Actor *obj)
{
    obj->work[HELPER_PAUSE] -= 1;

    if (obj->work[HELPER_PAUSE] <= 0)
    {
        helper_shoot_add_shot(obj);
        play_sound(SE_ENEMY_FIRE, -1);
        obj->work[HELPER_PAUSE] = 6;
        obj->work[HELPER_SHOT] += 1;

        if (obj->work[HELPER_SHOT] > 5 && obj->sprite->animDone)
        {
            if (gSoulHelperSpot == HELPER_SPOT_FRONT)
                sprite_set_action(obj, HELPER_LOWERS_HEADGEAR_FRONT, SPRITE_SOUL_HELPER, 0);
            else
                sprite_set_action(obj, HELPER_LOWERS_HEADGEAR_BACK, SPRITE_SOUL_HELPER, 0);

            obj->state = helper_shoot_change_spot;
        }
    }
}

/* When its turn is over, the helper counts down its fans and moves to its other spot, or leaves when none
 * are left. */
static void helper_shoot_change_spot(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HELPER_HOVERS, SPRITE_SOUL_HELPER, 0);
        obj->work[HELPER_FANS] -= 1;

        if (obj->work[HELPER_FANS] > 0)
        {
            /* the spot toggles between the two */
            obj->work[HELPER_SPOT] = (obj->work[HELPER_SPOT] + 1) & 1;

            /* Sets the target to one of the helper's two spots. */
            if (obj->work[HELPER_SPOT] == HELPER_SPOT_FRONT)
            {
                obj->targetX = 120 * ONE_PIXEL;
                obj->targetY = 128 * ONE_PIXEL;
                obj->targetZ = 24 * ONE_PIXEL;
            }
            else
            {
                obj->targetX = 112 * ONE_PIXEL;
                obj->targetY = 96 * ONE_PIXEL;
                obj->targetZ = 24 * ONE_PIXEL;
            }

            /* the helper flies to the new spot */
            obj->arrived = 1;
            obj->motionSpeed = 0x300;
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = helper_shoot_arrive;
            play_sound(SE_HELPER_CHANGES_SPOT, -1);
        }
        else
        {
            obj->state = NULL;
        }
    }
}

static void helper_shoot_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
        obj->state = helper_shoot_turn;
}

/* Six shots along a line across the heroes' places, from the far end if he hovers at the other spot. */
static void helper_shoot_add_shot(Actor *obj)
{
    s32 place = obj->work[HELPER_SHOT];

    if (gSoulHelperSpot != HELPER_SPOT_FRONT)
        place = 5 - place;

    /* each shot is one step further along the line */
    s32 stepX = -0x4CC;
    s32 stepY = 0xB33;
    s32 destX = stepX * place + 64 * ONE_PIXEL;
    s32 destY = place;
    destY = destY * stepY + 80 * ONE_PIXEL;

    /* the shot is made at the helper's place, as its child */
    Actor *child =
        actor_spawn(obj->part, SPRITE_ENERGY_BALL, obj->baseX / ONE_PIXEL - 16, obj->baseY / ONE_PIXEL + 4,
                    obj->baseZ / ONE_PIXEL + 56, obj->sprite->flipX, 1);
    child->child = obj->child;
    obj->child = child;

    child->shadow = 1;
    child->drawGroup = obj->drawGroup;
    child->state = helper_shot_land;
    child->targetX = destX;
    child->targetY = destY;
    child->targetZ = 0;

    /* the shot flies straight to its place */
    child->arrived = 1;
    child->motionSpeed = 0x400;
    child->motionStart = 0;
    start_motion(child);

    child->hitOnce = 0;
    child->skipHurt = 0;
    child->onEnd = actor_end_attack;
    child->attack = obj->attack;
    child->target = obj->target;
    contact_list_add_enemy(child);
}

static void helper_shot_land(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, HELPER_SHOT_BURSTS, SAME_SPRITE, 0);
        obj->state = helper_shot_burst;
        play_sound(SE_SHOT_BURST, -1);
    }
}

static void helper_shot_burst(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_release(obj);
}

/* The soul opens her mouth and sends the helper to strike the hero she aims at. */
static void soul_helper_strike_order(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_OPENS_MOUTH, SAME_SPRITE, 0);
        obj->state = soul_helper_strike_watch;
        obj->work[HELPER_WATCH_OUTCOME] = 0;

        /* no helper: the order ends */
        if (obj->child == NULL)
        {
            obj->state = NULL;
        }
        else
        {
            Actor *child = obj->child;

            /* the helper flies to the side of the hero it strikes */
            child->targetX = obj->target->part->homeX + 28 * ONE_PIXEL;
            child->targetY = obj->target->part->homeY;
            child->targetZ = 0;
            child->arrived = 1;
            child->motionSpeed = 0x300;
            child->motionStart = 0;
            start_motion(child);

            /* the helper remembers which hero it strikes */
            if (obj->target->part->id == PART_ID_MARIO)
                child->dx = PARTY_MARIO;
            else
                child->dx = PARTY_LUIGI;

            child->state = helper_strike_wind_up;
        }
    }
}

static void soul_helper_strike_watch(Actor *obj)
{
    if (obj->work[HELPER_WATCH_OUTCOME] != 0)
    {
        if (obj->work[HELPER_WATCH_OUTCOME] == HELPER_IS_GONE)
            gSoulHelperTurns = 0;
        else
            gSoulHelperTurns++;

        obj->state = NULL;
    }
}

static void helper_strike_wind_up(Actor *obj)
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

/* When the strike is over, the helper can no longer hit, and goes back to one of its spots. */
static void helper_strike_go_back(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        /* the helper can no longer hit anyone */
        contact_list_remove(obj);
        sprite_set_action(obj, HELPER_HOVERS, SAME_SPRITE, 0);

        /* Sets the target to one of the helper's two spots. */
        if (gSoulHelperSpot == HELPER_SPOT_FRONT)
        {
            obj->targetX = 120 * ONE_PIXEL;
            obj->targetY = 128 * ONE_PIXEL;
            obj->targetZ = 24 * ONE_PIXEL;
        }
        else
        {
            obj->targetX = 112 * ONE_PIXEL;
            obj->targetY = 96 * ONE_PIXEL;
            obj->targetZ = 24 * ONE_PIXEL;
        }

        obj->arrived = 1;
        obj->motionSpeed = 0x300;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = helper_strike_end;
    }
}

static void helper_strike_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = NULL;
        ActorPart *mainObj = obj->part;
        mainObj->body.work[HELPER_WATCH_OUTCOME] = HELPER_IS_BACK;
        mainObj->enemyState = HELPER_IS_BACK;
    }
}

static void soul_helper_remove(Actor *obj)
{
    effect_spawn_at(EFFECT_HELPER_GONE, obj->child->baseX / ONE_PIXEL, obj->child->baseY / ONE_PIXEL,
                    obj->child->baseZ / ONE_PIXEL, obj->child);
    actor_release(obj->child);
    obj->state = NULL;
    play_sound(SE_BUMP, -1);
    gSoulHelperTurns = 0;
}

/* That is his end. */
static s32 helper_strike_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 result = hammer_contact_check(obj, partner, face);

    if (result != CONTACT_PARRIED)
        return result;

    contact_list_remove(obj);
    play_sound(SE_HELPER_IS_HIT, -1);
    effect_spawn_at(EFFECT_HELPER_GONE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);

    ActorPart *part = obj->part;
    part->body.work[HELPER_WATCH_OUTCOME] = HELPER_IS_GONE;
    part->enemyState = HELPER_IS_GONE;
    return CONTACT_IGNORED;
}
