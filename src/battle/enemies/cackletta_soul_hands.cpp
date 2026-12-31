/* Attacks of Cackletta's soul: the hands that knock a bro down. */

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

/* World.slots */
#define SLOT_HEART 0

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

enum SoulHandEffect
{
    EFFECT_SOUL_HAND_HIT = 0x1B58,     /* an Actor.hitEffect */
    EFFECT_SOUL_HAND_STRIKES = 0x2ABF, /* the map shakes */
    EFFECT_SOUL_BALL_CHARGES = 0x2AE3, /* it gets dark */
    EFFECT_SOUL_BALL_APPEARS = 0x2AED, /* blue lightning, the map shakes */
    EFFECT_SOUL_BALL_HIT = 0x2AFB,
    EFFECT_SOUL_BALL_HITS_HERO = 0x2B03
};

extern const u32 gSoulBallSpeeds[];

#define BALL_LEFT_EDGE -32

static void soul_hand_bro_lands(struct Actor *obj);
static void soul_hand_bro_recovers(struct Actor *obj);
static void soul_hand_partner_lands(struct Actor *obj);
static s32 soul_ball_on_touch(struct Actor *obj, struct Actor *partner, s32 face);
static void soul_hands_raise(struct Actor *obj);
static void soul_hands_vanish(struct Actor *obj);
static void soul_hands_end(struct Actor *obj);
static void soul_hand_wait(struct Actor *obj);
static void soul_hand_arrive(struct Actor *obj);
static void soul_hand_change_bro(struct Actor *obj);
static void soul_hand_arrive_at_other(struct Actor *obj);
static void soul_hand_get_ready(struct Actor *obj);
static void soul_hand_aim(struct Actor *obj);
static void soul_hand_strike_again(struct Actor *obj);
static void soul_hand_come_home(struct Actor *obj);

/* State of the bro who was carried, or who carried the one that was caught. */
void soul_hand_partner_falls(struct Actor *bro)
{
    /* A bro who was caught flies back to his place. */
    sprite_set_action(bro, HERO_FLIP, bro->part->id == PART_ID_MARIO ? SPRITE_MARIO : SPRITE_LUIGI, 0);
    bro->sprite->animSpeed = ANIM_SPEED(-1);

    path_set_end(bro, TO_PIXELS(bro->part->homeX) - 12, TO_PIXELS(bro->part->homeY),
                 TO_PIXELS(bro->part->homeZ), FIXED(1));
    path_set_jump(bro, PIXELS(8), 80);
    bro->state = soul_hand_partner_lands;
}

/* State of the bro who was caught. */
void soul_hand_bro_falls(struct Actor *bro)
{
    /* A bro who was caught flies back to his place. */
    sprite_set_action(bro, HERO_FLIP, bro->part->id == PART_ID_MARIO ? SPRITE_MARIO : SPRITE_LUIGI, 0);
    bro->sprite->animSpeed = ANIM_SPEED(-1);

    path_set_end(bro, TO_PIXELS(bro->part->homeX), TO_PIXELS(bro->part->homeY), TO_PIXELS(bro->part->homeZ),
                 FIXED(1));
    path_set_jump(bro, PIXELS(8), 80);
    bro->state = soul_hand_bro_lands;
}

/* He is hurt now. When that has finished him, the hand goes home. */
static void soul_hand_bro_lands(struct Actor *obj)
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

        hand->work[WORK_SOUL_HAND_BUSY] = 0;
    }
}

static void soul_hand_bro_recovers(struct Actor *obj)
{
    if (!obj->hold)
    {
        obj->state = NULL;
        obj->target->part->enemyState = 0;
    }
}

static void soul_hand_partner_lands(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        gWorld->carrying = 1;
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->sprite->animSpeed = ANIM_SPEED(1);
        obj->state = NULL;
    }
}

void soul_ball_launch(struct Actor *obj)
{
    if (--obj->timer == 0)
    {
        path_set_end(obj, BALL_LEFT_EDGE, TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ), FIXED(1));
        path_set_speed(obj, gSoulBallSpeeds[obj->dx]);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = soul_ball_on_touch;
        obj->handlers[CONTACT_HAMMER] = soul_ball_on_hammer;
        obj->state = soul_ball_fly;
        play_sound(SE_ENERGY_CHARGE, -1);
    }
}

static void soul_ball_burst(struct Actor *obj)
{
    if (path_step(obj) == 0 || obj->sprite->animDone)
    {
        sound_stop_song(SE_ENERGY_CHARGE);
        actor_release(obj);
    }
}

/* It flies on, but every bro it hits counts as a hit, too. */
static s32 soul_ball_on_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = enemy_attack_hit(obj, partner, FACE_UNKNOWN);

    if (result != 0)
        return result;

    obj->dx++;
    if (obj->dx >= obj->work[SOUL_BALL_LAST_HIT])
    {
        sprite_set_action(obj, SOUL_BALL_BURSTS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = soul_ball_burst;
    }

    effect_spawn_at(EFFECT_SOUL_BALL_HITS_HERO, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                    TO_PIXELS(obj->baseZ), partner);
    return 0;
}

/* Picks the bro and lets the heart (the part both arms hang on) raise the hands: enum SoulHands. */
static void soul_hands_start(struct Actor *obj, s32 hands)
{
    struct Actor *bro;
    struct ActorPart *heart;
    if (obj->work[WORK_SOUL_HAND_CHANGES_BRO] != 0)
        bro = &gWorld->heroes[obj->target->part->id + 2]->body;
    else
        bro = obj->target;
    obj->target = bro;
    obj->state = soul_hand_wait;
    heart = gWorld->slots[SLOT_HEART];
    heart->enemyState = hands;
    heart->body.target = obj->target;
    heart->body.work[WORK_SOUL_HAND_CHANGES_BRO] = obj->work[WORK_SOUL_HAND_CHANGES_BRO];
    heart->body.work[WORK_SOUL_HAND_STRIKES] = obj->work[WORK_SOUL_HAND_STRIKES];
    heart->body.work[WORK_SOUL_HAND_UNUSED] = obj->work[WORK_SOUL_HAND_UNUSED];
    heart->body.state = soul_hands_raise;
}

u32 soul_hands_start_both(struct Actor *obj)
{
    soul_hands_start(obj, SOUL_HANDS_BOTH);

    return 1;
}

u32 soul_hands_start_right(struct Actor *obj)
{
    soul_hands_start(obj, SOUL_HAND_RIGHT);

    return 1;
}

u32 soul_hands_start_left(struct Actor *obj)
{
    soul_hands_start(obj, SOUL_HAND_LEFT);

    return 1;
}

static void soul_hands_raise(struct Actor *obj)
{
    sprite_set_action(obj, HEART_CALLS_HANDS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    effect_spawn_at(EFFECT_SOUL_QUAKE, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ),
                    obj);
    obj->state = soul_hands_appear;
}

u32 soul_ball_start(struct Actor *obj)
{
    obj->state = soul_ball_charge;
    return 1;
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

static void soul_hands_vanish(struct Actor *obj)
{
    struct Actor *arm;

    sprite_set_action(obj, HEART_DISMISSES_HANDS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    arm = &gWorld->slots[SLOT_RIGHT_HAND]->body;
    while (arm->child != NULL)
        actor_release(arm->child);

    arm->sprite->endMode = ANIM_HOLD_LAST;
    arm = &gWorld->slots[SLOT_LEFT_HAND]->body;
    while (arm->child != NULL)
        actor_release(arm->child);

    arm->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = soul_hands_end;
}

static void soul_hands_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        gWorld->slots[SLOT_RIGHT_HAND]->body.state = NULL;
        gWorld->slots[SLOT_LEFT_HAND]->body.state = NULL;
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}

static void soul_hand_wait(struct Actor *obj) {}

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

static void soul_hand_arrive(struct Actor *obj)
{
    if (path_step(obj->child->child) == 0)
        obj->state =
            (obj->work[WORK_SOUL_HAND_CHANGES_BRO] != 0) ? soul_hand_change_bro : soul_hand_get_ready;
}

static void soul_hand_change_bro(struct Actor *obj)
{
    struct ActorPart *part;

    obj->state = soul_hand_arrive_at_other;
    obj = obj->child->child;
    obj->target = &gWorld->heroes[obj->target->part->id + 2]->body;
    part = obj->target->part;
    path_set_end(obj, TO_PIXELS(part->homeX) + 28, TO_PIXELS(part->homeY) + 1, TO_PIXELS(part->homeZ) + 24,
                 FIXED(1));
    path_set_speed(obj, FIXED(2));
}

static void soul_hand_arrive_at_other(struct Actor *obj)
{
    if (path_step(obj->child->child) == 0)
    {
        sound_stop_song(SE_APPARITION);
        obj->state = soul_hand_get_ready;
        obj->state(obj);
    }
}

static void soul_hand_get_ready(struct Actor *obj)
{
    soul_hand_aim(obj);
    obj->part->enemyState = 0;
}

static void soul_hand_aim(struct Actor *obj)
{
    sprite_set_action(obj->child->child, SOUL_HAND_AIMS, SAME_SPRITE, 0);
    obj->timer = 32;
    obj->savedState = soul_hand_strike;
    obj->state = soul_hand_wait;
    play_sound(SE_CHARGE_UP, -1);
}

void soul_hand_rest(struct Actor *obj)
{
    obj->part->enemyState = 0;
    obj->savedState = soul_hand_wait;
    obj->state = soul_hand_wait;
}

void soul_hand_strike_over(struct Actor *obj)
{
    struct Actor *hand = obj->child->child;

    if (hand->sprite->animDone)
    {
        sprite_set_action(hand, SOUL_HAND_CLOSES, SAME_SPRITE, 0);
        hand->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = soul_hand_strike_again;
    }
}

static void soul_hand_strike_again(struct Actor *obj)
{
    if (obj->child->child->sprite->animDone)
    {
        obj->work[WORK_SOUL_HAND_STRIKES] -= 1;
        obj->state = (obj->work[WORK_SOUL_HAND_STRIKES] != 0) ? soul_hand_aim : soul_hand_go_home;
    }
}

void soul_hand_go_home(struct Actor *obj)
{
    struct Actor *hand = obj->child->child;

    path_set_end(hand, hand->vx, hand->vy, hand->vz, FIXED(1));
    path_set_speed(hand, FIXED(4));
    sprite_set_action(hand, SOUL_HAND_FLIES_HOME, SAME_SPRITE, 0);
    contact_list_remove(hand);

    obj->state = soul_hand_come_home;
}

static void soul_hand_come_home(struct Actor *obj)
{
    if (path_step(obj->child->child) == 0)
    {
        soul_hand_rest(obj);
    }
}
