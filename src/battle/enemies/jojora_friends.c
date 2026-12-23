/* Attacks of Jojora's friends Chucklissa, Hoohoolia, Oholina and Teeheena (a hug, and a roll that carries the
 * hero away) and of Jojora, who freezes the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/jojora.h"
#include "battle/enemies/jojora_friends.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/hero_sprite.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum SisterAction
{
    SISTER_STANDS = 0,
    SISTER_IS_HIT = 1,
    SISTER_STEPS_BACK = 3,
    SISTER_COMES_CLOSER = 4,
    SISTER_OPENS_ARMS = 5,
    SISTER_HOLDS_OUT_ARMS = 6,
    SISTER_RUSHES_TO_HUG = 7,
    SISTER_WALKS_HOME = 9,
    SISTER_WINKS_AT_MARIO = 10,
    SISTER_WINKS_AT_LUIGI = 11,
    SISTER_WALKS_OFF = 12,
    SISTER_IS_AWAY = 13, /* nothing to see: she curls up beside the screen */
    SISTER_COMES_BACK = 14 /* after she rolled */
};

enum SisterSprite
{
    SPRITE_JOJORA_ICE = 0x4111, /* a peak of ice that comes out of the ground */
    SPRITE_SISTER_0 = 0x4112, /* the blonde ones; by sister.look. The other half hangs on the child */
    SPRITE_SISTER_0_HALF = 0x4113,
    SPRITE_SISTER_1 = 0x4114, /* the ones with pink hair */
    SPRITE_SISTER_1_HALF = 0x4115,
    SPRITE_SISTER_HUGS_MARIO = 0x4116, /* the first of the sets of SISTER_SHOW_CAUGHT */
    SPRITE_SISTER_HUGS_LUIGI = 0x4118,
    SPRITE_SISTER_0_ROLLS_AT_MARIO = 0x4126,
    SPRITE_SISTER_0_ROLLS_AT_LUIGI = 0x4127,
    SPRITE_SISTER_1_ROLLS_AT_MARIO = 0x4128,
    SPRITE_SISTER_1_ROLLS_AT_LUIGI = 0x4129
};

#define SISTER_HOLDS_HERO 0 /* action of the sets of SISTER_SHOW_CAUGHT */

enum SisterEffect
{
    EFFECT_JOJORA_FREEZES = 0x1EC0, /* the map shakes */
    EFFECT_SISTER_HUGS_MARIO = 0x1F5B, /* hearts rise */
    EFFECT_SISTER_HUGS_LUIGI = 0x1F74,
    EFFECT_SISTER_WINKS_AT_MARIO = 0x1F8D, /* a heart */
    EFFECT_SISTER_WINKS_AT_LUIGI = 0x1F95,
    EFFECT_SISTER_CURLS_UP = 0x1FA6, /* the map shakes */
    EFFECT_SISTER_BALL_LANDS = 0x1FC7, /* it shakes, too */
    EFFECT_SISTER_BUMP = 0x1FCF,
    EFFECT_SISTER_BALL_DUST = 0x1FDC
};

/* Rows for actor_spawn_hitbox */
enum SisterHitbox
{
    HITBOX_JOJORA_ICE = 0x173E,
    HITBOX_SISTER_ARMS = 0x178E
};

/* Both halves of a sister */
#define SISTER_ACTION(obj, action)                     \
    {                                                  \
        sprite_set_action(obj, action, 0, 0);          \
        sprite_set_action((obj)->child, action, 0, 0); \
    }

void sister_hug_step_back(struct Actor *obj)
{
    gEffectFollower = NULL;
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    SISTER_ACTION(obj, SISTER_STEPS_BACK);
    WALK_TO(obj, obj->baseX + PIXELS(16), obj->baseY, obj->baseZ, 0x100);
    obj->state = sister_hug_wait;
}

void sister_hug_approach(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        SISTER_ACTION(obj, SISTER_COMES_CLOSER);
        WALK_TO(obj, obj->target->part->homeX + PIXELS(104), obj->target->part->homeY, obj->baseZ, 0x100);
        play_sound(SE_ENEMY_CHARGE, -1);
        obj->state = sister_hug_arrive;
    }
}

void sister_hug_leap(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        SISTER_ACTION(obj, SISTER_RUSHES_TO_HUG);
        obj->touchFlags.hitOnce = 1;
        obj->touchFlags.skipHurt = 1;
        obj->onEnd = actor_end_attack;
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_SISTER_ARMS);
        obj->handlers[CONTACT_BODY] = sister_hug_touch;
        obj->work.sister.caught = 0;
        WALK_TO(obj, obj->target->part->homeX + PIXELS(24), obj->target->part->homeY, obj->baseZ, 0x199);
        obj->state = sister_hug_reach;
    }
}

/* The hero ends up between the sister's two halves. */
void sister_hug_reach(struct Actor *obj)
{
    gEffectFollower->posX = obj->posX;
    gEffectFollower->posY = obj->posY;
    gEffectFollower->posZ = obj->posZ;
    obj->drawDepth = obj->target->drawDepth - 1;
    obj->child->drawDepth = obj->target->drawDepth + 5;
    if (obj->motionLeft == 0)
    {
        obj->drawDepth = obj->target->drawDepth;
        obj->child->drawDepth = obj->target->drawDepth + 1;
        obj->state = sister_hug_grab;
    }
}

/* Both halves show the pictures of the hero she holds; those of the other half are in the next set. */
#define SISTER_ACTION_SET(obj, set)                                       \
    {                                                                     \
        sprite_set_action((obj)->child, SISTER_HOLDS_HERO, (set) + 1, 0); \
        sprite_set_action(obj, SISTER_HOLDS_HERO, set, 0);                \
    }

/* The picture has the hero in it: one set for each look of the sister, and again for a poisoned hero. */
#define SISTER_SHOW_CAUGHT(obj, poisoned, set)     \
    {                                              \
        if ((obj)->work.sister.look == 0)          \
        {                                          \
            if (poisoned != 0)                     \
            {                                      \
                SISTER_ACTION_SET(obj, (set) + 8); \
            }                                      \
            else                                   \
            {                                      \
                SISTER_ACTION_SET(obj, set);       \
            }                                      \
        }                                          \
        else if (poisoned != 0)                    \
        {                                          \
            SISTER_ACTION_SET(obj, (set) + 12);    \
        }                                          \
        else                                       \
        {                                          \
            SISTER_ACTION_SET(obj, (set) + 4);     \
        }                                          \
    }

/* While she holds the hero, one picture for both of them: by hero, sister and state of health. */
void sister_hug_grab(struct Actor *obj)
{
    struct Actor *target;
    u32 poisoned;

    if (obj->work.sister.caught == 0)
    {
        SISTER_ACTION(obj, SISTER_WALKS_HOME);
        WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x300);
        obj->state = sister_hug_home;
        return;
    }
    if (obj->target->onEnd != NULL)
        obj->target->onEnd(obj->target);
    target = obj->target;
    target->state = hero_held_wait;
    poisoned = (target->part->status & STATUS_POISONED) != 0;
    sprite_hide(target->sprite);
    if (obj->work.sister.hero == PARTY_MARIO)
    {
        SISTER_SHOW_CAUGHT(obj, poisoned, SPRITE_SISTER_HUGS_MARIO);
        effect_spawn_at(EFFECT_SISTER_HUGS_MARIO, BASE_PX(obj), obj);
    }
    else
    {
        SISTER_SHOW_CAUGHT(obj, poisoned, SPRITE_SISTER_HUGS_LUIGI);
        effect_spawn_at(EFFECT_SISTER_HUGS_LUIGI, BASE_PX(obj), obj);
    }
    play_sound(SE_TAKE_HOLD, -1);
    obj->state = sister_hug_release;
}

void sister_hug_release(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_show(obj->target->sprite);
        obj->target->state = NULL;
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
        if (obj->work.sister.look == 0)
        {
            sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_0, 0);
            sprite_set_action(obj->child, SISTER_STANDS, SPRITE_SISTER_0_HALF, 0);
            SISTER_ACTION(obj, SISTER_WALKS_HOME);
        }
        else
        {
            sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_1, 0);
            sprite_set_action(obj->child, SISTER_STANDS, SPRITE_SISTER_1_HALF, 0);
            SISTER_ACTION(obj, SISTER_WALKS_HOME);
        }
        WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x300);
        obj->state = sister_hug_home;
    }
}

void sister_roll_start(struct Actor *obj)
{
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth;
    obj->child->drawDepth = obj->target->drawDepth + 1;
    if (obj->work.sister.hero == PARTY_MARIO)
    {
        SISTER_ACTION(obj, SISTER_WINKS_AT_MARIO);
        effect_spawn_at(EFFECT_SISTER_WINKS_AT_MARIO, BASE_PX(obj), obj);
    }
    else
    {
        SISTER_ACTION(obj, SISTER_WINKS_AT_LUIGI);
        effect_spawn_at(EFFECT_SISTER_WINKS_AT_LUIGI, BASE_PX(obj), obj);
    }
    play_sound(SE_WIND_UP, -1);
    obj->state = sister_roll_walk_off;
}

static inline u16 sister_ball_sprite(struct Actor *obj)
{
    if (obj->work.sister.hero == PARTY_MARIO)
    {
        if (obj->work.sister.look == 0)
            return SPRITE_SISTER_0_ROLLS_AT_MARIO;
        return SPRITE_SISTER_1_ROLLS_AT_MARIO;
    }
    if (obj->work.sister.look == 0)
        return SPRITE_SISTER_0_ROLLS_AT_LUIGI;
    return SPRITE_SISTER_1_ROLLS_AT_LUIGI;
}

/* u.dx keeps the shadow for sister_roll_toss_hero; targetZ is the speed she rises or falls at. */
void sister_roll_launch(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_hide(obj->child->sprite);
        obj->child->flags.attached = 0;
        sprite_set_action(obj, ONLY_ACTION, sister_ball_sprite(obj), 0);
        obj->posY = obj->target->part->homeY;
        obj->posZ += PIXELS(48);
        obj->dh = 0;
        obj->targetZ = PIXELS(3);
        obj->u.dx = obj->showFlags.shadow;
        obj->flags.noShadow = 0;
        obj->showFlags.shadow = 3;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = sister_roll_touch;
        obj->handlers[CONTACT_HAMMER] = sister_roll_hit_by_hammer;
        obj->state = sister_roll_fall;
    }
}

void sister_roll_fall(struct Actor *obj)
{
    obj->posX -= PIXELS(3);
    obj->posZ += obj->targetZ;
    obj->targetZ -= 0x33;
    obj->sprite->rotation += 0x100;
    if (obj->posZ <= PIXELS(48))
    {
        play_sound(SE_THUD, -1);
        play_sound(SE_ENEMY_CHARGE, -1);
        effect_spawn_at(EFFECT_SISTER_BALL_LANDS, BASE_PX(obj), obj);
        obj->posZ = PIXELS(48);
        obj->timer = 10;
        obj->state = sister_roll_run;
    }
}

/* Takes the hero along to the left edge. */
void sister_roll_run(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_SISTER_BALL_DUST, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ) - 0x30, obj);
        obj->timer = 10;
    }
    obj->drawDepth = obj->target->drawDepth + 5;
    obj->posX -= PIXELS(3);
    obj->sprite->rotation += 0x100;
    if (obj->target->state == hero_held_wait)
        obj->target->posX -= PIXELS(3);
    if (TO_PIXELS(obj->posX) <= -0x40)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        play_sound(SE_BLAST, -1);
        effect_spawn_at(EFFECT_SISTER_BUMP, 0, TO_PIXELS(obj->child->child->baseY),
                        TO_PIXELS(obj->child->child->baseZ) - 0x30, obj);
        obj->state = sister_roll_toss_hero;
    }
}

/* The hero flies back from there; targetZ keeps sister.look, as the arc takes its place. */
void sister_roll_toss_hero(struct Actor *obj)
{
    obj->showFlags.shadow = obj->u.dx;
    obj->flags.noShadow = 0;
    contact_list_remove(obj);
    obj->targetZ = obj->work.sister.look;
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->u.dx = TO_PIXELS(obj->target->posX);
    obj->dy = TO_PIXELS(obj->target->posY);
    obj->dh = TO_PIXELS(obj->target->posZ);
    START_ARC(obj, PIXELS(48), 0x380);
    obj->timer = 0;
    obj->state = sister_roll_hero_fly;
}

void sister_roll_hero_fly(struct Actor *obj)
{
    struct Actor *hero = obj->target;
    s32 fromApex;
    s32 drop;
    s32 apexH;

    ARC_MOVE(obj, hero);
    fromApex = obj->timer - obj->work.arc.frames / 2;
    drop = (fromApex * fromApex) * obj->work.arc.curve;
    apexH = PIXELS(obj->dh) + PIXELS(48);
    hero->posZ = drop + apexH;
    obj->timer++;
    if (obj->timer >= obj->work.arc.frames / 2)
    {
        struct Actor *landed = obj->target;

        if (landed->posZ <= 0)
        {
            landed->posZ = landed->part->homeZ;
            obj->work.sister.look = obj->targetZ;
            landed->state = NULL;
            enemy_attack_hit(obj, landed, FACE_UNKNOWN);
            sprite_show(obj->child->sprite);
            if (obj->work.sister.look == 0)
            {
                sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_0, 0);
                SISTER_ACTION(obj, SISTER_COMES_BACK);
            }
            else
            {
                sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_1, 0);
                SISTER_ACTION(obj, SISTER_COMES_BACK);
            }
            obj->sprite->rotation = 0;
            obj->posX = PIXELS(300);
            obj->posY = obj->part->homeY;
            obj->posZ = obj->part->homeZ;
            obj->child->posX = PIXELS(300);
            obj->child->posY = obj->posY;
            obj->child->posZ = obj->posZ;
            obj->child->flags.attached = 1;
            obj->drawGroup = obj->target->drawGroup;
            obj->child->drawGroup = obj->target->drawGroup;
            obj->drawDepth = obj->target->drawDepth;
            obj->child->drawDepth = obj->target->drawDepth + 1;
            WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x180);
            obj->state = sister_roll_walk_home;
        }
    }
}

void sister_roll_fly_back(struct Actor *obj)
{
    s32 h;
    s32 peakH;

    ARC_MOVE(obj, obj);
    h = ((obj->timer - obj->work.arc.frames / 2) * (obj->timer - obj->work.arc.frames / 2)) *
        obj->work.arc.curve;
    peakH = PIXELS(obj->dh) + PIXELS(40);
    h += peakH;
    obj->posZ = h;
    obj->child->posX = obj->posX;
    obj->child->posY = obj->posY;
    obj->child->posZ = obj->posZ;
    obj->timer++;
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
        obj->state = enemy_go_home_when_there;
}

void sister_roll_knocked_back(struct Actor *obj)
{
    effect_spawn_at(EFFECT_SISTER_BUMP, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                    TO_PIXELS(obj->baseZ) - 0x30, obj);
    sprite_show(obj->child->sprite);
    obj->child->flags.attached = 1;
    if (obj->work.sister.look == 0)
    {
        sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_0, 0);
        SISTER_ACTION(obj, SISTER_IS_HIT);
    }
    else
    {
        sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_1, 0);
        SISTER_ACTION(obj, SISTER_IS_HIT);
    }
    obj->sprite->rotation = 0;
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth;
    obj->child->drawDepth = obj->target->drawDepth + 1;
    obj->posZ -= PIXELS(48);
    if (obj->posZ < 0)
        obj->posZ = 0;

    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;

    ARC_FROM_POS(obj);
    START_ARC(obj, PIXELS(40), 0x280);
    obj->timer = 0;
    obj->state = sister_roll_fly_back;
}

void jojora_freeze_approach(struct Actor *obj)
{
    obj->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth - 5;
    sprite_set_action(obj, JOJORA_FLOATS_TO_HERO, 0, 0);
    WALK_TO(obj, obj->target->part->homeX + PIXELS(24), obj->target->part->homeY, obj->baseZ, 0x199);
    play_sound(SE_JOJORA_FLOATS, -1);
    obj->state = jojora_freeze_arrive;
}

void jojora_freeze_strike(struct Actor *obj)
{
    struct Actor *ice;

    if (obj->sprite->flags.animDone)
    {
        if (--obj->timer > 0)
            return;
        contact_list_remove(obj);
        if (obj->target->onEnd != NULL)
            obj->target->onEnd(obj->target);
        obj->target->state = hero_held_wait;
        sprite_set_action(obj, JOJORA_LIFTS_WAND, 0, 0);
        effect_spawn_at(EFFECT_JOJORA_FREEZES, HOME_PX(obj->target->part), obj);
        ice =
            actor_spawn(obj->part, SPRITE_JOJORA_ICE, HOME_PX(obj->target->part), obj->sprite->oam.flipX, 1);
        obj->child = ice;
        ice->drawGroup = obj->drawGroup;
        ice->drawDepth = obj->drawDepth;
        ice->flags.noShadow = 1;
        ice->state = jojora_ice_end;
        pass_hit_flags(ice, obj);
        ice->onEnd = actor_end_attack;
        share_attack(ice, obj);
        gEffectFollower = actor_spawn_hitbox(ice, HITBOX_JOJORA_ICE);
        ice->handlers[CONTACT_HAMMER] = NULL;
        WALK_TO(obj, obj->target->part->homeX + PIXELS(64), obj->target->part->homeY, obj->baseZ, 0x199);
        play_sound(SE_JOJORA_FREEZES, -1);
        obj->state = jojora_freeze_end;
    }
}

void jojora_ice_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_release(obj);
}

void jojora_freeze_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->target->state = NULL;
        sprite_set_action(obj, JOJORA_FLOATS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void jojora_freeze_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_JOJORA_FLOATS);
        sprite_set_action(obj, JOJORA_LOWERS_WAND, 0, 0);
        contact_list_add_enemy(obj);
        play_sound(SE_CAST, -1);
        obj->state = jojora_freeze_wind_up;
    }
}

s32 sister_roll_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = hammer_contact_check(obj, partner, face);

    if (missed != CONTACT_PARRIED)
        return missed;
    obj->state = sister_roll_knocked_back;
    sound_stop_song(SE_ENEMY_CHARGE);
    play_sound(SE_BLAST, -1);
    return CONTACT_PARRIED;
}

s32 sister_roll_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    void (*callback)(struct Actor *) = obj->target->onEnd;

    if (callback != NULL)
        callback(obj->target);
    obj->target->state = hero_held_wait;
    obj->state = sister_roll_run;
    return 0;
}

void sister_roll_walk_off(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        SISTER_ACTION(obj, SISTER_WALKS_OFF);
        WALK_TO(obj, obj->baseX + PIXELS(128), obj->baseY, obj->baseZ, 0x200);
        play_sound(SE_ENEMY_CHARGE, -1);
        obj->state = sister_roll_curl_up;
    }
}

s32 sister_hug_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    obj->work.sister.caught = 1;
    obj->motionLeft = 0;
    obj->state = sister_hug_reach;
    return 0;
}

void sister_roll_walk_home(struct Actor *obj)
{
    struct Actor *child = obj->child;

    child->posX = obj->posX;
    child->posY = obj->posY;
    child->posZ = obj->posZ;
    if (obj->motionLeft == 0)
    {
        obj->state = NULL;
        child->state = NULL;
    }
}

void sister_hug_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = NULL;
        obj->child->state = NULL;
    }
}

/* State of a hero whose picture the enemy has taken over. */
void hero_held_wait(struct Actor *obj)
{
}

void sister_hug_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        SISTER_ACTION(obj, SISTER_OPENS_ARMS);
        obj->state = sister_hug_wind_up;
    }
}

void sister_hug_wait(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        obj->state = sister_hug_approach;
    }
}

/* No script starts this one. */
u32 jojora_taunt(struct Actor *obj)
{
    obj->state = jojora_taunt_walk;
    return 1;
}

u32 jojora_freeze(struct Actor *obj)
{
    obj->state = jojora_freeze_approach;
    return 1;
}

u32 sister_roll(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.sister.hero, obj);
    obj->state = sister_roll_start;
    return 1;
}

u32 sister_hug(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.sister.hero, obj);
    obj->state = sister_hug_step_back;
    return 1;
}

void sister_init_look_1(struct Actor *obj)
{
    obj->onHit = sister_add_half_1;
}

void sister_init_look_0(struct Actor *obj)
{
    obj->onHit = sister_add_half_0;
}

void jojora_taunt_walk(struct Actor *obj)
{
    sprite_set_action(obj, JOJORA_FLOATS_TO_HEROES, 0, 0);
    WALK_TO(obj, obj->target->part->homeX + PIXELS(56), obj->target->part->homeY, obj->baseZ, 0x180);
    obj->state = jojora_taunt_arrive;
}

void jojora_freeze_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, JOJORA_WAND_GLOWS, 0, 0);
        obj->timer = 0xA;
        obj->state = jojora_freeze_strike;
    }
}

void sister_roll_curl_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        SISTER_ACTION(obj, SISTER_IS_AWAY);
        sound_stop_song(SE_ENEMY_CHARGE);
        play_sound(SE_QUAKE, -1);
        effect_spawn_at(EFFECT_SISTER_CURLS_UP, BASE_PX(obj), obj);
        obj->state = sister_roll_launch;
    }
}

void sister_hug_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        SISTER_ACTION(obj, SISTER_HOLDS_OUT_ARMS);
        obj->timer = 4;
        obj->state = sister_hug_leap;
    }
}

static inline void sister_add_half(struct Actor *obj, u32 sprite)
{
    struct Actor *child;

    child = actor_spawn_child(obj, sprite, NULL);
    child->flags.noShadow = 1;
    child->flags.attached = 1;
    child->drawDepth = obj->drawDepth + 1;
    sprite_set_action(obj, SISTER_STANDS, 0, 0);
    obj->state = NULL;
}

void sister_add_half_1(struct Actor *obj)
{
    sister_add_half(obj, SPRITE_SISTER_1_HALF);
}

/* A sister consists of two pictures, so that she can hold a hero between them. */
void sister_add_half_0(struct Actor *obj)
{
    sister_add_half(obj, SPRITE_SISTER_0_HALF);
}

void jojora_taunt_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, JOJORA_WHIRLS_WAND, 0, 0);
        effect_spawn_at(EFFECT_JOJORA_INHALES, BASE_PX(obj), obj);
        obj->state = jojora_taunt_wait;
    }
}

void jojora_taunt_wait(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, JOJORA_HOLDS_UP_WAND, 0, 0);
        obj->timer = 0x3C;
        obj->state = jojora_taunt_end;
    }
}

void jojora_taunt_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, JOJORA_FLOATS_BACK, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}
