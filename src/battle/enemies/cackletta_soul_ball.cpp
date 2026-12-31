/* Attack of Cackletta's soul: the ball that circles; and how her hands appear and strike. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/cackletta_soul_hands.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/hero_sprite.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define SLOT_RIGHT_HAND 2
#define SLOT_LEFT_HAND  3

/* Which hands attack: enemyState of the heart */
enum SoulHands
{
    SOUL_HAND_RIGHT = 1,
    SOUL_HAND_LEFT = 2,
    SOUL_HANDS_BOTH = 3
};

/* The heart only draws itself together a little. */
enum SoulHeartAction
{
    HEART_CALLS_HANDS = 27,
    HEART_WAITS_FOR_HANDS = 28,
    HEART_DISMISSES_HANDS = 29,
    HEART_CHARGES_BALL = 30,
    HEART_SPITS_BALL = 31
};

/* A fist in all of them except where its claws strike */
enum SoulHandAction
{
    SOUL_HAND_FLIES_TO_CHANGE = 2, /* at the other bro first */
    SOUL_HAND_FLIES = 3,
    SOUL_HAND_AIMS = 4,
    SOUL_HAND_STRIKES = 5,
    SOUL_HAND_CLOSES = 6,
    SOUL_HAND_FLIES_HOME = 7
};

enum SoulBallAction
{
    SOUL_BALL_APPEARS = 0,
    SOUL_BALL_FLIES = 1,
    SOUL_BALL_BURSTS = 3
};

#define SPRITE_SOUL_BALL 0x4036 /* blue, with lightning in it */

enum SoulHandEffect
{
    EFFECT_SOUL_HAND_HIT = 0x1B58,     /* an Actor.hitEffect */
    EFFECT_SOUL_HAND_STRIKES = 0x2ABF, /* the map shakes */
    EFFECT_SOUL_BALL_CHARGES = 0x2AE3, /* it gets dark */
    EFFECT_SOUL_BALL_APPEARS = 0x2AED, /* blue lightning, the map shakes */
    EFFECT_SOUL_BALL_HIT = 0x2AFB,
    EFFECT_SOUL_BALL_HITS_HERO = 0x2B03
};

#define HITBOX_SOUL_HAND_STRIKES 0x18CE

extern const u32 gSoulBallSpeeds[];
extern const u16 gSoulBallStartX[];
extern const u16 gSoulBallStartY[];
extern const u16 gSoulBallStartHeights[];
extern const u32 gSoulBallTurns[];

#define SOUL_ARM_NODES 4

/* The ball turns round on the right half of this ellipse. */
#define BALL_CIRCLE_X 80

#define BALL_CIRCLE_Y  108
#define BALL_LEFT_EDGE -32

static void soul_hand_spawn_right(struct Actor *obj, u16 attacks);
static void soul_hand_spawn_left(struct Actor *obj, u16 attacks);
static void soul_ball_spit(struct Actor *obj);
static void soul_ball_end(struct Actor *obj);
static void soul_ball_appear(struct Actor *obj);

/* The hands grow out of the arms that are left. When both attack, each takes one bro. */
void soul_hands_appear(struct Actor *obj)
{
    struct Actor *arm;
    struct Actor *bro;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HEART_WAITS_FOR_HANDS, SAME_SPRITE, 0);
        arm = &gWorld->slots[SLOT_RIGHT_HAND]->body;
        arm->part->enemyState = 0;
        arm->target = obj->target;

        /* The heart passes on what the attack was started with. */
        arm->work[WORK_SOUL_HAND_CHANGES_BRO] = obj->work[WORK_SOUL_HAND_CHANGES_BRO];
        arm->work[WORK_SOUL_HAND_STRIKES] = obj->work[WORK_SOUL_HAND_STRIKES];
        arm->work[WORK_SOUL_HAND_UNUSED] = obj->work[WORK_SOUL_HAND_UNUSED];

        if (arm->side == SIDE_ENEMY)
            soul_hand_spawn_right(arm, obj->part->enemyState & SOUL_HAND_RIGHT);

        arm = &gWorld->slots[SLOT_LEFT_HAND]->body;
        arm->part->enemyState = 0;
        arm->target = bro = obj->target;

        /* The heart passes on what the attack was started with. */
        arm->work[WORK_SOUL_HAND_CHANGES_BRO] = obj->work[WORK_SOUL_HAND_CHANGES_BRO];
        arm->work[WORK_SOUL_HAND_STRIKES] = obj->work[WORK_SOUL_HAND_STRIKES];
        arm->work[WORK_SOUL_HAND_UNUSED] = obj->work[WORK_SOUL_HAND_UNUSED];

        if (obj->part->enemyState == SOUL_HANDS_BOTH)
            arm->target = &gWorld->heroes[bro->part->id + 2]->body;
        if (arm->side == SIDE_ENEMY)
            soul_hand_spawn_left(arm, (obj->part->enemyState >> 1) & 1); /* SOUL_HAND_LEFT */
        obj->state = soul_hands_sync;
    }
}

/* When the time is up, the hand comes down: from now on it catches a bro who touches it, and the hammer
 * drives it away. */
void soul_hand_strike(struct Actor *obj)
{
    obj->part->enemyState = 1;

    if (obj->timer != 0)
    {
        obj->timer--;
    }
    else
    {
        obj->state = soul_hand_strike_over;

        obj = obj->child->child; /* the hand */
        obj->drawDepth = obj->target->drawDepth - 1;
        sprite_set_action(obj, SOUL_HAND_STRIKES, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        effect_spawn_at(EFFECT_SOUL_HAND_STRIKES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        actor_spawn_hitbox(obj, HITBOX_SOUL_HAND_STRIKES);
        obj->handlers[CONTACT_BODY] = soul_hand_on_touch;
        obj->handlers[CONTACT_HAMMER] = soul_hand_on_hammer;
        sound_stop_song(SE_CHARGE_UP);
    }
}

/* Catches the bro; whoever he carries falls, too. */
s32 soul_hand_on_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    struct ActorPart *entry;

    if (obj->work[WORK_SOUL_HAND_BUSY] != 0)
        return -1;

    partner->target = obj;
    partner->state = soul_hand_bro_falls;
    obj->part->enemyState = 1;

    if (gWorld->carrying)
    {
        entry = gWorld->heroes[partner->part->id + 2];
        entry->body.drawDepth = partner->drawDepth + 1;
        entry->body.state = soul_hand_partner_falls;
        gWorld->carrying = 0;
    }

    play_sound(SE_ENEMY_SHOOT, -1);
    return -1;
}

/* Only the hammer itself counts, not the bro who holds it. */
s32 soul_hand_on_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    if (partner != partner->part->body.child)
        return CONTACT_HITS;

    play_sound(SE_HAMMER_HIT, -1);
    bro_attack_hit(partner, obj, 0, 0,
                   partner->part->id == PART_ID_MARIO ? HIT_MARIO | HIT_COUNTER_HAMMER
                                                      : HIT_LUIGI | HIT_COUNTER_HAMMER);
    obj->hitEffect = EFFECT_SOUL_HAND_HIT;
    obj->work[WORK_SOUL_HAND_BUSY] = 1;
    obj->state = NULL;
    obj->onHit = NULL;

    obj->part->body.state = soul_hand_go_home;
    obj->part->body.onHit = NULL;
    obj->part->enemyState = 1;
    sound_stop_song(SE_APPARITION);
    sound_stop_song(SE_CHARGE_UP);

    return CONTACT_PARRIED;
}

/* Spreads the pieces of the arm between the shoulder and the hand. */
static void soul_arm_update(struct Actor *obj)
{
    struct SpriteNode *handPos;
    struct Actor *hand;
    struct SpriteNode *node;
    s32 originX, originY, originZ;
    s32 deltaX, deltaY, deltaZ;
    s32 step;

    node = (struct SpriteNode *)&obj->nodes;
    hand = obj->child;
    handPos = (struct SpriteNode *)&hand->nodes;
    hand->drawDepth = obj->drawDepth - 12;
    originX = node->x;
    originY = node->y;
    originZ = node->z;

    deltaX = handPos->x + node->vx * ONE_PIXEL - originX;
    deltaY = handPos->y + node->vy * ONE_PIXEL - originY;
    deltaZ = handPos->z + node->vz * ONE_PIXEL - originZ;
    for (node = node->next, step = 1; node != NULL; node = node->next, step++)
    {
        node->x = (deltaX * step) / SOUL_ARM_NODES + originX;
        node->y = (deltaY * step) / SOUL_ARM_NODES + originY;
        node->z = (deltaZ * step) / SOUL_ARM_NODES + originZ;
    }
}

/* An arm is a chain of points from the shoulder to the hand; it hits or rests */
static void soul_arm_init(struct Actor *arm, struct Actor *obj, u16 attacks)
{
    struct SpriteNode *tail;
    s32 i;

    arm->noShadow = 1;
    arm->state = soul_arm_update;
    arm->child = obj->child;
    obj->child = arm;
    tail = (struct SpriteNode *)&arm->nodes;
    tail->vx = 8;
    tail->vy = -2;
    tail->vz = 0;
    arm->node = draw_node_take();
    arm->node->sprite = arm->sprite;
    arm->node->chain = tail;

    for (i = 0; i < SOUL_ARM_NODES; i++)
    {
        tail = tail->next = sprite_node_alloc(arm->posX, arm->posY, arm->posZ);
    }

    tail->next = NULL;
    obj->part->enemyState = 1;

    if (attacks != 0)
        obj->state = soul_hand_fly_to_bro;
    else
        obj->state = soul_hand_rest;
}

static void soul_hand_spawn_right(struct Actor *obj, u16 attacks)
{
    struct Actor *hand;
    struct Actor *arm;

    hand = actor_spawn_child(obj, SPRITE_SOUL_RIGHT_HAND, NULL);
    sprite_set_action(
        hand, obj->work[WORK_SOUL_HAND_CHANGES_BRO] != 0 ? SOUL_HAND_FLIES_TO_CHANGE : SOUL_HAND_FLIES,
        SAME_SPRITE, 0);
    hand->vx = obj->baseX / ONE_PIXEL - 28;
    hand->vy = obj->baseY / ONE_PIXEL - 8;
    hand->vz = obj->baseZ / ONE_PIXEL + 32;
    hand->posX = hand->baseX = obj->baseX + -20 * ONE_PIXEL;
    hand->posY = hand->baseY = obj->baseY + -8 * ONE_PIXEL;
    hand->posZ = hand->baseZ = obj->baseZ + 32 * ONE_PIXEL;
    hand->drawDepth = obj->drawDepth - 1;
    hand->state = NULL;
    hand->shadow = 3;
    arm = actor_spawn(obj->part, SPRITE_SOUL_ARM_PART, obj->baseX / ONE_PIXEL - 8, obj->baseY / ONE_PIXEL - 4,
                      obj->baseZ / ONE_PIXEL + 40, obj->sprite->flipX, 1);
    sprite_set_action(arm, 1, SAME_SPRITE, 0);
    soul_arm_init(arm, obj, attacks);
}

static void soul_hand_spawn_left(struct Actor *obj, u16 attacks)
{
    struct Actor *hand;
    struct Actor *arm;

    hand = actor_spawn_child(obj, SPRITE_SOUL_LEFT_HAND, NULL);
    sprite_set_action(
        hand, obj->work[WORK_SOUL_HAND_CHANGES_BRO] != 0 ? SOUL_HAND_FLIES_TO_CHANGE : SOUL_HAND_FLIES,
        SAME_SPRITE, 0);
    hand->vx = obj->baseX / ONE_PIXEL + 32;
    hand->vy = obj->baseY / ONE_PIXEL + 8;
    hand->vz = obj->baseZ / ONE_PIXEL + 32;
    hand->posX = hand->baseX = obj->baseX + 24 * ONE_PIXEL;
    hand->posY = hand->baseY = obj->baseY + 8 * ONE_PIXEL;
    hand->posZ = hand->baseZ = obj->baseZ + 32 * ONE_PIXEL;
    hand->drawDepth = obj->drawDepth - 1;
    hand->state = NULL;
    hand->shadow = 3;
    arm = actor_spawn(obj->part, SPRITE_SOUL_ARM_PART, obj->baseX / ONE_PIXEL + 8, obj->baseY / ONE_PIXEL + 4,
                      obj->baseZ / ONE_PIXEL + 40, obj->sprite->flipX, 1);
    sprite_set_action(arm, 1, SAME_SPRITE, 0);
    soul_arm_init(arm, obj, attacks);
}

/* The ball turns round one way or the other, depending on the bro's place. */
void soul_ball_charge(struct Actor *obj)
{
    sprite_set_action(obj, HEART_CHARGES_BALL, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->dx = 0;
    obj->part->enemyState = obj->target->part->homeY > BALL_CIRCLE_Y * ONE_PIXEL;
    effect_spawn_at(EFFECT_SOUL_BALL_CHARGES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = soul_ball_spit;
    play_sound(SE_APPARITION, -1);
}

static void soul_ball_spit(struct Actor *obj)
{
    struct Actor *ball;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HEART_SPITS_BALL, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        ball = actor_spawn_child(obj, SPRITE_SOUL_BALL, NULL);
        ball->posX = ball->baseX = gSoulBallStartX[obj->part->enemyState] * ONE_PIXEL;
        ball->posY = ball->baseY = gSoulBallStartY[obj->part->enemyState] * ONE_PIXEL;
        ball->posZ = ball->baseZ = gSoulBallStartHeights[obj->part->enemyState] * ONE_PIXEL;
        ball->state = soul_ball_appear;
        effect_spawn_at(EFFECT_SOUL_BALL_APPEARS, ball->baseX / ONE_PIXEL, ball->baseY / ONE_PIXEL,
                        ball->baseZ / ONE_PIXEL, ball);
        obj->state = soul_ball_end;
        sound_stop_song(SE_APPARITION);
        play_sound(SE_CAST, -1);
    }
}

static void soul_ball_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}

static void soul_ball_appear(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_BALL_FLIES, SAME_SPRITE, 0);
        obj->timer = 40;
        obj->state = soul_ball_launch;
    }
}

/* Turns round until it faces the left, and flies past the bros again. */
static void soul_ball_circle(struct Actor *obj)
{
    if (obj->sprite->endMode == ANIM_HOLD_LAST)
    {
        if (obj->sprite->animDone)
        {
            actor_release(obj);
            sound_stop_song(SE_ENERGY_CHARGE);
            return;
        }
    }

    s32 angle = ((obj->ground + FULL_SPIN / 2) / 256) & 0xFF;
    obj->posX = gCosineTable[angle & 0xFF] / 64 * 24 + BALL_CIRCLE_X * ONE_PIXEL;
    obj->posY = gSineTable[angle & 0xFF] / 64 * 16 + BALL_CIRCLE_Y * ONE_PIXEL;

    obj->ground += obj->part->enemyState != 0 ? gSoulBallTurns[obj->dx] : -gSoulBallTurns[obj->dx];

    if (obj->ground < FULL_SPIN / 4 || obj->ground > FULL_SPIN * 3 / 4)
    {
        path_set_end(obj, BALL_LEFT_EDGE, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, 0x100);
        path_set_speed(obj, gSoulBallSpeeds[obj->dx]);
        obj->state = soul_ball_fly;
    }
}

void soul_ball_fly(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        actor_release(obj);
        sound_stop_song(SE_ENERGY_CHARGE);
    }
}

static void soul_ball_fly_back(struct Actor *obj)
{
    if (obj->sprite->endMode == ANIM_HOLD_LAST)
    {
        if (obj->sprite->animDone)
        {
            actor_release(obj);
            sound_stop_song(SE_ENERGY_CHARGE);
            return;
        }
    }

    if (path_step(obj) == 0)
    {
        obj->ground = obj->part->enemyState != 0 ? FULL_SPIN / 4 : FULL_SPIN * 3 / 4;
        obj->state = soul_ball_circle;
    }
}

/* The ball flies back, faster with every hit. At the last one it bursts. */
s32 soul_ball_on_hammer(struct Actor *obj, struct Actor *bro, s32 face)
{
    if (bro != bro->part->body.child)
        return CONTACT_HITS;
    if (obj->baseX < bro->part->body.baseX)
        return CONTACT_IGNORED;
    if (obj->baseX < obj->posX)
        return CONTACT_IGNORED;

    path_set_end(obj, BALL_CIRCLE_X, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, 0x100);
    path_set_speed(obj, gSoulBallSpeeds[obj->dx]);
    obj->part->enemyState ^= 1;
    obj->state = soul_ball_fly_back;
    obj->dx++;
    if (obj->dx >= obj->work[SOUL_BALL_LAST_HIT])
    {
        sprite_set_action(obj, SOUL_BALL_BURSTS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
    }

    effect_spawn_at(EFFECT_SOUL_BALL_HIT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    play_sound(SE_VANISH, -1);
    return CONTACT_IGNORED;
}
