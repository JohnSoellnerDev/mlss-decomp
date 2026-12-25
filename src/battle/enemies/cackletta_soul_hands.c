/* Attacks of Cackletta's soul: the hands that knock a bro down, and the ball that circles. */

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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/hero_sprite.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* World.slots */
#define SLOT_HEART      0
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

/* The heart passes on what the attack was started with. */
#define SOUL_HAND_ARGUMENTS(to, from)                                      \
    {                                                                      \
        (to)->work.soulHand.changesBro = (from)->work.soulHand.changesBro; \
        (to)->work.soulHand.strikes = (from)->work.soulHand.strikes;       \
        (to)->work.soulHand.unused = (from)->work.soulHand.unused;         \
    }

/* The soul's hands (enum SoulHands) do the attack, and its heart starts them. */
#define SOUL_HANDS_START(obj, hands)                      \
    {                                                     \
        struct Actor *bro;                                \
        struct ActorPart *heart;                          \
                                                          \
        if ((obj)->work.soulHand.changesBro != 0)         \
            bro = &OTHER_HERO((obj)->target->part)->body; \
        else                                              \
            bro = (obj)->target;                          \
                                                          \
        (obj)->target = bro;                              \
        (obj)->state = soul_hand_wait;                    \
        heart = gWorld->slots[SLOT_HEART];                \
        heart->enemyState = hands;                        \
        heart->body.target = (obj)->target;               \
        SOUL_HAND_ARGUMENTS(&heart->body, obj);           \
                                                          \
        heart->body.state = soul_hands_raise;             \
    }

extern const u32 gSoulBallSpeeds[];
extern const u16 gSoulBallStartX[];
extern const u16 gSoulBallStartY[];
extern const u16 gSoulBallStartHeights[];
extern const u32 gSoulBallTurns[];

#define SOUL_ARM_NODES 4

/* A bro who was caught flies back to his place. */
#define PLAY_BRO_THROWN(bro)                                                                                 \
    {                                                                                                        \
        PLAY_SPRITE_FROM(bro, HERO_FLIP, (bro)->part->id == PART_ID_MARIO ? SPRITE_MARIO : SPRITE_LUIGI, 0); \
        (bro)->sprite->animSpeed = ANIM_SPEED(-1);                                                           \
    }

/* The ball turns round on the right half of this ellipse. */
#define BALL_CIRCLE_X  80
#define BALL_CIRCLE_Y  108
#define BALL_LEFT_EDGE -32

/* Makes a hand (sprite) at (dx, dy, 32) from the shoulder, where it comes back to a few pixels further out
 * (vx, vy and vz keep that place, in pixels), and the pieces of the arm between them. Then the hand flies to
 * the bro, or waits. The two actions of SPRITE_SOUL_ARM_PART look the same. */
#define SOUL_HAND_SPAWN(obj, sprite_, dx, dy, homeDx, armDx, armDy, attacks)                            \
    {                                                                                                   \
        struct Actor *hand;                                                                             \
        struct Actor *arm;                                                                              \
        struct DrawNode *drawNode;                                                                      \
        struct SpriteNode *tail;                                                                        \
        struct SpriteNode *node;                                                                        \
        s32 i;                                                                                          \
                                                                                                        \
        hand = actor_spawn_child(obj, sprite_, NULL);                                                   \
        PLAY(hand, (obj)->work.soulHand.changesBro != 0 ? SOUL_HAND_FLIES_TO_CHANGE : SOUL_HAND_FLIES); \
        hand->vx = TO_PIXELS((obj)->baseX) + (homeDx);                                                  \
        hand->vy = TO_PIXELS((obj)->baseY) + (dy);                                                      \
        hand->vz = TO_PIXELS((obj)->baseZ) + 32;                                                        \
        hand->posX = hand->baseX = (obj)->baseX + PIXELS(dx);                                           \
        hand->posY = hand->baseY = (obj)->baseY + PIXELS(dy);                                           \
        hand->posZ = hand->baseZ = (obj)->baseZ + PIXELS(32);                                           \
        hand->drawDepth = (obj)->drawDepth - 1;                                                         \
        hand->state = NULL;                                                                             \
        hand->showFlags.shadow = 3;                                                                     \
        arm = actor_spawn((obj)->part, SPRITE_SOUL_ARM_PART, TO_PIXELS((obj)->baseX) + (armDx),         \
                          TO_PIXELS((obj)->baseY) + (armDy), TO_PIXELS((obj)->baseZ) + 40,              \
                          (obj)->sprite->oam.flipX, 1);                                                 \
        PLAY(arm, 1);                                                                                   \
        arm->flags.noShadow = 1;                                                                        \
        arm->state = soul_arm_update;                                                                   \
        arm->child = (obj)->child;                                                                      \
        (obj)->child = arm;                                                                             \
        tail = ACTOR_NODE(arm);                                                                         \
        tail->vx = 8;                                                                                   \
        tail->vy = -2;                                                                                  \
        tail->vz = 0;                                                                                   \
        drawNode = draw_node_take();                                                                    \
        arm->node = drawNode;                                                                           \
        drawNode->sprite = arm->sprite;                                                                 \
        drawNode->chain = tail;                                                                         \
                                                                                                        \
        for (i = 0; i < SOUL_ARM_NODES; i++)                                                            \
        {                                                                                               \
            node = sprite_node_alloc(arm->posX, arm->posY, arm->posZ);                                  \
            tail->next = node;                                                                          \
            tail = node;                                                                                \
        }                                                                                               \
                                                                                                        \
        tail->next = NULL;                                                                              \
        (obj)->part->enemyState = 1;                                                                    \
                                                                                                        \
        if ((attacks) != 0)                                                                             \
            (obj)->state = soul_hand_fly_to_bro;                                                        \
        else                                                                                            \
            (obj)->state = soul_hand_rest;                                                              \
    }

/* The hands grow out of the arms that are left. When both attack, each takes one bro. */
void soul_hands_appear(struct Actor *obj)
{
    struct Actor *arm;
    struct Actor *bro;

    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, HEART_WAITS_FOR_HANDS);
        arm = &gWorld->slots[SLOT_RIGHT_HAND]->body;
        arm->part->enemyState = 0;
        arm->target = obj->target;
        SOUL_HAND_ARGUMENTS(arm, obj);
        if (arm->mode.side == SIDE_ENEMY)
            soul_hand_spawn_right(arm, obj->part->enemyState & SOUL_HAND_RIGHT);

        arm = &gWorld->slots[SLOT_LEFT_HAND]->body;
        arm->part->enemyState = 0;
        arm->target = bro = obj->target;
        SOUL_HAND_ARGUMENTS(arm, obj);
        if (obj->part->enemyState == SOUL_HANDS_BOTH)
            arm->target = &OTHER_HERO(bro->part)->body;
        if (arm->mode.side == SIDE_ENEMY)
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
        PLAY_ONCE(obj, SOUL_HAND_STRIKES);
        effect_spawn_at(EFFECT_SOUL_HAND_STRIKES, BASE_PX(obj), obj);
        actor_spawn_hitbox(obj, HITBOX_SOUL_HAND_STRIKES);
        obj->handlers[CONTACT_BODY] = soul_hand_on_touch;
        obj->handlers[CONTACT_HAMMER] = soul_hand_on_hammer;
        sound_stop_song(SE_CHARGE_UP);
    }
}

/* Spreads the pieces of the arm between the shoulder and the hand. */
void soul_arm_update(struct Actor *obj)
{
    struct SpriteNode *handPos;
    struct Actor *hand;
    struct SpriteNode *node;
    s32 originX, originY, originZ;
    s32 deltaX, deltaY, deltaZ;
    s32 step;

    node = ACTOR_NODE(obj);
    hand = obj->child;
    handPos = ACTOR_NODE(hand);
    hand->drawDepth = obj->drawDepth - 12;
    originX = node->x;
    originY = node->y;
    originZ = node->z;

    deltaX = handPos->x + PIXELS(node->vx) - originX;
    deltaY = handPos->y + PIXELS(node->vy) - originY;
    deltaZ = handPos->z + PIXELS(node->vz) - originZ;
    for (node = node->next, step = 1; node != NULL; node = node->next, step++)
    {
        node->x = (deltaX * step) / SOUL_ARM_NODES + originX;
        node->y = (deltaY * step) / SOUL_ARM_NODES + originY;
        node->z = (deltaZ * step) / SOUL_ARM_NODES + originZ;
    }
}

void soul_hand_spawn_right(struct Actor *obj, u16 attacks)
{
    SOUL_HAND_SPAWN(obj, SPRITE_SOUL_RIGHT_HAND, -20, -8, -28, -8, -4, attacks);
}

void soul_hand_spawn_left(struct Actor *obj, u16 attacks)
{
    SOUL_HAND_SPAWN(obj, SPRITE_SOUL_LEFT_HAND, 24, 8, 32, 8, 4, attacks);
}

/* The ball turns round one way or the other, depending on the bro's place. */
void soul_ball_charge(struct Actor *obj)
{
    PLAY_ONCE(obj, HEART_CHARGES_BALL);
    obj->u.dx = 0;
    obj->part->enemyState = obj->target->part->homeY > PIXELS(BALL_CIRCLE_Y);
    effect_spawn_at(EFFECT_SOUL_BALL_CHARGES, BASE_PX(obj), obj);
    obj->state = soul_ball_spit;
    play_sound(SE_APPARITION, -1);
}

void soul_ball_spit(struct Actor *obj)
{
    struct Actor *ball;
    u8 *path;

    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, HEART_SPITS_BALL);

        ball = actor_spawn_child(obj, SPRITE_SOUL_BALL, NULL);
        ball->posX = ball->baseX = PIXELS(gSoulBallStartX[*(path = &obj->part->enemyState)]);
        ball->posY = ball->baseY = PIXELS(gSoulBallStartY[*path]);
        ball->posZ = ball->baseZ = PIXELS(gSoulBallStartHeights[*path]);
        ball->state = soul_ball_appear;
        effect_spawn_at(EFFECT_SOUL_BALL_APPEARS, BASE_PX(ball), ball);
        obj->state = soul_ball_end;
        sound_stop_song(SE_APPARITION);
        play_sound(SE_CAST, -1);
    }
}

/* Turns round until it faces the left, and flies past the bros again. */
void soul_ball_circle(struct Actor *obj)
{
    s32 *angleOut;
    s32 index;
    s32 cur;
    s32 next;
    s32 mask;

    if (obj->sprite->flags.mode == ANIM_HOLD_LAST)
    {
        if (obj->sprite->flags.animDone)
        {
            actor_release(obj);
            sound_stop_song(SE_ENERGY_CHARGE);
            return;
        }
    }

    index = SPIN_TO_ANGLE(obj->spinPos + FULL_SPIN / 2);
    mask = 0xFF;
    obj->posX = COSINE(index & mask) * 24 + PIXELS(BALL_CIRCLE_X);
    obj->posY = SINE(index & mask) * 16 + PIXELS(BALL_CIRCLE_Y);
    angleOut = &obj->spinPos;
    cur = obj->spinPos;

    if (obj->part->enemyState != 0)
        next = cur + gSoulBallTurns[obj->u.dx];
    else
        next = cur - gSoulBallTurns[obj->u.dx];

    *angleOut = next;

    if (obj->spinPos < FULL_SPIN / 4 || obj->spinPos > FULL_SPIN * 3 / 4)
    {
        path_set_end(obj, BALL_LEFT_EDGE, TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ), FIXED(1));
        path_set_speed(obj, gSoulBallSpeeds[obj->u.dx]);
        obj->state = soul_ball_fly;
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

    path_set_end(obj, BALL_CIRCLE_X, TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ), FIXED(1));
    path_set_speed(obj, gSoulBallSpeeds[obj->u.dx]);
    obj->part->enemyState ^= 1;
    obj->state = soul_ball_fly_back;
    obj->u.dx++;
    if (obj->u.dx >= obj->work.soulBall.lastHit)
        PLAY_ONCE(obj, SOUL_BALL_BURSTS);

    effect_spawn_at(EFFECT_SOUL_BALL_HIT, BASE_PX(obj), obj);
    play_sound(SE_VANISH, -1);
    return CONTACT_IGNORED;
}

void soul_ball_fly_back(struct Actor *obj)
{
    if (obj->sprite->flags.mode == ANIM_HOLD_LAST)
    {
        if (obj->sprite->flags.animDone)
        {
            actor_release(obj);
            sound_stop_song(SE_ENERGY_CHARGE);
            return;
        }
    }

    if (path_step(obj) == 0)
    {
        obj->spinPos = obj->part->enemyState != 0 ? FULL_SPIN / 4 : FULL_SPIN * 3 / 4;
        obj->state = soul_ball_circle;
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

void soul_ball_appear(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, SOUL_BALL_FLIES);
        obj->timer = 40;
        obj->state = soul_ball_launch;
    }
}

void soul_ball_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        ATTACK_OVER(obj);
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
    obj->work.soulHand.busy = 1;
    obj->state = NULL;
    obj->onHit = NULL;

    obj->part->body.state = soul_hand_go_home;
    obj->part->body.onHit = NULL;
    obj->part->enemyState = 1;
    sound_stop_song(SE_APPARITION);
    sound_stop_song(SE_CHARGE_UP);

    return CONTACT_PARRIED;
}

/* Catches the bro; whoever he carries falls, too. */
s32 soul_hand_on_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    struct ActorPart *entry;

    if (obj->work.soulHand.busy != 0)
        return -1;

    partner->target = obj;
    partner->state = soul_hand_bro_falls;
    obj->part->enemyState = 1;

    if (gWorld->brosFlags.carrying)
    {
        entry = OTHER_HERO(partner->part);
        entry->body.drawDepth = partner->drawDepth + 1;
        entry->body.state = soul_hand_partner_falls;
        gWorld->brosFlags.carrying = 0;
    }

    play_sound(SE_ENEMY_SHOOT, -1);
    return -1;
}

/* State of the bro who was carried, or who carried the one that was caught. */
void soul_hand_partner_falls(struct Actor *bro)
{
    PLAY_BRO_THROWN(bro);
    path_set_end(bro, TO_PIXELS(bro->part->homeX) - 12, TO_PIXELS(bro->part->homeY),
                 TO_PIXELS(bro->part->homeZ), FIXED(1));
    path_set_jump(bro, PIXELS(8), 80);
    bro->state = soul_hand_partner_lands;
}

/* State of the bro who was caught. */
void soul_hand_bro_falls(struct Actor *bro)
{
    PLAY_BRO_THROWN(bro);
    path_set_end(bro, TO_PIXELS(bro->part->homeX), TO_PIXELS(bro->part->homeY), TO_PIXELS(bro->part->homeZ),
                 FIXED(1));
    path_set_jump(bro, PIXELS(8), 80);
    bro->state = soul_hand_bro_lands;
}

void soul_hand_go_home(struct Actor *obj)
{
    struct Actor *hand = obj->child->child;

    path_set_end(hand, hand->vx, hand->vy, hand->vz, FIXED(1));
    path_set_speed(hand, FIXED(4));
    PLAY(hand, SOUL_HAND_FLIES_HOME);
    contact_list_remove(hand);

    obj->state = soul_hand_come_home;
}

void soul_hand_strike_over(struct Actor *obj)
{
    struct Actor *hand = obj->child->child;

    if (hand->sprite->flags.animDone)
    {
        PLAY_ONCE(hand, SOUL_HAND_CLOSES);
        obj->state = soul_hand_strike_again;
    }
}

void soul_hand_rest(struct Actor *obj)
{
    obj->part->enemyState = 0;
    obj->savedState = soul_hand_wait;
    obj->state = soul_hand_wait;
}

void soul_hand_fly_to_bro(struct Actor *obj)
{
    struct ActorPart *bro;

    obj->state = soul_hand_arrive;

    obj = obj->child->child;
    bro = obj->target->part;
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = soul_hand_on_touch;
    obj->handlers[CONTACT_HAMMER] = soul_hand_on_hammer;
    path_set_end(obj, TO_PIXELS(bro->homeX) + 28, TO_PIXELS(bro->homeY) + 1, TO_PIXELS(bro->homeZ) + 24,
                 FIXED(1));
    path_set_speed(obj, FIXED(4));
    play_sound(SE_APPARITION, -1);
}

void soul_hand_wait(struct Actor *obj)
{
}

/* The hands wait for each other after every step (savedState is the next one). When both have nothing left
 * to do, they vanish. */
void soul_hands_sync(struct Actor *obj)
{
    struct Actor *right;
    struct Actor *left;

    right = &gWorld->slots[SLOT_RIGHT_HAND]->body;
    if (right->part->enemyState != 0)
        return;

    left = &gWorld->slots[SLOT_LEFT_HAND]->body;
    if (left->part->enemyState != 0)
        return;

    right->state = right->savedState;
    left->state = left->savedState;
    right->savedState = NULL;
    left->savedState = NULL;

    obj->state = ((right->state != NULL && right->state != soul_hand_wait) ||
                  (left->state != NULL && left->state != soul_hand_wait))
                     ? soul_hands_sync
                     : soul_hands_vanish;
}

u32 soul_ball_start(struct Actor *obj)
{
    obj->state = soul_ball_charge;
    return 1;
}

u32 soul_hands_start_left(struct Actor *obj)
{
    SOUL_HANDS_START(obj, SOUL_HAND_LEFT);
    return 1;
}

u32 soul_hands_start_right(struct Actor *obj)
{
    SOUL_HANDS_START(obj, SOUL_HAND_RIGHT);
    return 1;
}

u32 soul_hands_start_both(struct Actor *obj)
{
    SOUL_HANDS_START(obj, SOUL_HANDS_BOTH);
    return 1;
}

void soul_ball_launch(struct Actor *obj)
{
    if (--obj->timer == 0)
    {
        path_set_end(obj, BALL_LEFT_EDGE, TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ), FIXED(1));
        path_set_speed(obj, gSoulBallSpeeds[obj->u.dx]);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = soul_ball_on_touch;
        obj->handlers[CONTACT_HAMMER] = soul_ball_on_hammer;
        obj->state = soul_ball_fly;
        play_sound(SE_ENERGY_CHARGE, -1);
    }
}

void soul_hand_partner_lands(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        gWorld->brosFlags.carrying = 1;
        PLAY_SPRITE(obj, REST_ACTION, OWN_SPRITE);
        obj->sprite->animSpeed = ANIM_SPEED(1);
        obj->state = NULL;
    }
}

/* He is hurt now. When that has finished him, the hand goes home. */
void soul_hand_bro_lands(struct Actor *obj)
{
    struct Actor *hand;

    if (path_step(obj) == 0)
    {
        hand = obj->target;
        obj->state = soul_hand_bro_recovers;
        obj->sprite->animSpeed = ANIM_SPEED(1);

        enemy_attack_hit(hand, obj, FACE_UNKNOWN);
        if (obj->part->hp == 0)
        {
            hand->part->body.state = soul_hand_go_home;
            hand->part->enemyState = 1;
        }

        hand->work.soulHand.busy = 0;
    }
}

void soul_hand_come_home(struct Actor *obj)
{
    if (path_step(obj->child->child) == 0)
    {
        obj->part->enemyState = 0;
        obj->savedState = soul_hand_wait;
        obj->state = soul_hand_wait;
    }
}

void soul_hand_strike_again(struct Actor *obj)
{
    if (obj->child->child->sprite->flags.animDone)
    {
        obj->work.soulHand.strikes -= 1;
        obj->state = (obj->work.soulHand.strikes != 0) ? soul_hand_aim : soul_hand_go_home;
    }
}

void soul_hand_aim(struct Actor *obj)
{
    PLAY(obj->child->child, SOUL_HAND_AIMS);
    obj->timer = 32;
    obj->savedState = soul_hand_strike;
    obj->state = soul_hand_wait;
    play_sound(SE_CHARGE_UP, -1);
}

void soul_hand_arrive(struct Actor *obj)
{
    if (path_step(obj->child->child) == 0)
        obj->state = (obj->work.soulHand.changesBro != 0) ? soul_hand_change_bro : soul_hand_get_ready;
}

void soul_hands_vanish(struct Actor *obj)
{
    struct Actor *arm;

    PLAY_ONCE(obj, HEART_DISMISSES_HANDS);
    arm = &gWorld->slots[SLOT_RIGHT_HAND]->body;
    while (arm->child != NULL)
        actor_release(arm->child);

    arm->sprite->flags.mode = ANIM_HOLD_LAST;
    arm = &gWorld->slots[SLOT_LEFT_HAND]->body;
    while (arm->child != NULL)
        actor_release(arm->child);

    arm->sprite->flags.mode = ANIM_HOLD_LAST;
    obj->state = soul_hands_end;
}

void soul_hands_raise(struct Actor *obj)
{
    PLAY_ONCE(obj, HEART_CALLS_HANDS);
    effect_spawn_at(EFFECT_SOUL_QUAKE, BASE_PX(obj), obj);
    obj->state = soul_hands_appear;
}

/* It flies on, but every bro it hits counts as a hit, too. */
s32 soul_ball_on_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = enemy_attack_hit(obj, partner, FACE_UNKNOWN);

    if (result != 0)
        return result;

    obj->u.dx++;
    if (obj->u.dx >= obj->work.soulBall.lastHit)
    {
        PLAY_ONCE(obj, SOUL_BALL_BURSTS);
        obj->state = soul_ball_burst;
    }

    effect_spawn_at(EFFECT_SOUL_BALL_HITS_HERO, BASE_PX(obj), partner);
    return 0;
}

void soul_ball_burst(struct Actor *obj)
{
    if (path_step(obj) == 0 || obj->sprite->flags.animDone)
    {
        sound_stop_song(SE_ENERGY_CHARGE);
        actor_release(obj);
    }
}

void soul_hand_bro_recovers(struct Actor *obj)
{
    if (!obj->mode.hold)
    {
        obj->state = NULL;
        obj->target->part->enemyState = 0;
    }
}

void soul_hand_get_ready(struct Actor *obj)
{
    soul_hand_aim(obj);
    obj->part->enemyState = 0;
}

void soul_hand_change_bro(struct Actor *obj)
{
    struct Actor *bro;
    struct ActorPart *part;

    obj->state = soul_hand_arrive_at_other;
    obj = obj->child->child;
    bro = &OTHER_HERO(obj->target->part)->body;
    obj->target = bro;
    part = bro->part;
    path_set_end(obj, TO_PIXELS(part->homeX) + 28, TO_PIXELS(part->homeY) + 1, TO_PIXELS(part->homeZ) + 24,
                 FIXED(1));
    path_set_speed(obj, FIXED(2));
}

void soul_hands_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        gWorld->slots[SLOT_RIGHT_HAND]->body.state = NULL;
        gWorld->slots[SLOT_LEFT_HAND]->body.state = NULL;
        ATTACK_OVER(obj);
    }
}

void soul_hand_arrive_at_other(struct Actor *obj)
{
    if (path_step(obj->child->child) == 0)
    {
        sound_stop_song(SE_APPARITION);
        obj->state = soul_hand_get_ready;
        obj->state(obj);
    }
}
