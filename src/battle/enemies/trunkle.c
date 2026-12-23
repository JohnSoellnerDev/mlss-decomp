/* Attacks of Trunkle: he throws his fists at one row or both, or breathes in, which draws things past the heroes.
 * The little Trunkles creep through the ground and punch the heroes again and again, or roll at one. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/trunkle.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "menu/gear.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

/* At whom he throws (u.dx) */
enum TrunkleTarget
{
    TRUNKLE_AT_MARIO = 0,
    TRUNKLE_AT_LUIGI = 1,
    TRUNKLE_AT_BOTH = 2
};

enum TrunkleAction
{
    TRUNKLE_STANDS = 0,
    TRUNKLE_DRAWS_BACK_FOR_MARIO = 2, /* a fist, or both */
    TRUNKLE_WHIRLS_FOR_MARIO = 3,
    TRUNKLE_THROWS_AT_MARIO = 4,
    TRUNKLE_HAS_THROWN_AT_MARIO = 5, /* without the fist, which then comes back */
    TRUNKLE_DRAWS_BACK_FOR_LUIGI = 6,
    TRUNKLE_WHIRLS_FOR_LUIGI = 7,
    TRUNKLE_THROWS_AT_LUIGI = 8,
    TRUNKLE_HAS_THROWN_AT_LUIGI = 9,
    TRUNKLE_DRAWS_BACK_FOR_BOTH = 10,
    TRUNKLE_WHIRLS_FOR_BOTH = 11,
    TRUNKLE_THROWS_AT_BOTH = 12,
    TRUNKLE_HAS_THROWN_AT_BOTH = 13,
    TRUNKLE_OPENS_MOUTH = 14,
    TRUNKLE_INHALES = 15,
    TRUNKLE_CHEWS = 16
};

enum LittleTrunkleAction
{
    LITTLE_TRUNKLE_STANDS = 0,
    LITTLE_TRUNKLE_IS_HURT = 1,
    LITTLE_TRUNKLE_DIGS_IN = 2,
    LITTLE_TRUNKLE_CREEPS = 3, /* only the sprout is seen */
    LITTLE_TRUNKLE_COMES_UP = 4, /* as far as its face */
    LITTLE_TRUNKLE_WAITS = 5,
    LITTLE_TRUNKLE_PUNCHES = 6, /* a fist flies round it */
    LITTLE_TRUNKLE_DIGS_IN_AGAIN = 7,
    LITTLE_TRUNKLE_CREEPS_HOME = 8,
    LITTLE_TRUNKLE_COMES_OUT = 9,
    LITTLE_TRUNKLE_CURLS_UP = 10, /* behind its fists */
    LITTLE_TRUNKLE_ROLLS = 11,
    LITTLE_TRUNKLE_UNCURLS = 12,
    LITTLE_TRUNKLE_WALKS_HOME = 13
};

enum TrunkleSprite
{
    SPRITE_TRUNKLE_FIST_1 = 0x4051, /* flies to Mario */
    SPRITE_TRUNKLE_FIST_2 = 0x4052, /* to Luigi */
    SPRITE_TRUNKLE_ROLLING_FIST_1 = 0x4053, /* the same, on the ground */
    SPRITE_TRUNKLE_ROLLING_FIST_2 = 0x4054,
    SPRITE_INHALED_SHARPEA = 0x4055 /* one picture */
};

enum TrunkleEffect
{
    EFFECT_TRUNKLE_THROWS_AT_MARIO = 0x23A9, /* chips of rock, the map shakes */
    EFFECT_TRUNKLE_THROWS_AT_LUIGI = 0x23B6,
    EFFECT_TRUNKLE_FIST_FLIES = 0x23C3, /* dust behind it */
    EFFECT_TRUNKLE_FIST_ROLLS = 0x23CC, /* the same */
    EFFECT_TRUNKLE_INHALES = 0x23D5, /* brown specks fly to his mouth */
    EFFECT_TRUNKLE_CHEWS = 0x23DE, /* chips of rock, then a blue flash */
    EFFECT_TRUNKLE_FIST_BREAKS = 0x2423, /* chips of rock */
    EFFECT_TRUNKLE_WHIRLS_FOR_MARIO = 0x242B, /* dust to both sides */
    EFFECT_TRUNKLE_WHIRLS_FOR_LUIGI = 0x2434,
    EFFECT_LITTLE_TRUNKLE_DIGS_IN = 0x243D, /* a ring of dust, the map shakes */
    EFFECT_LITTLE_TRUNKLE_CREEPS = 0x244B, /* dust behind it */
    EFFECT_LITTLE_TRUNKLE_COMES_UP = 0x2454,
    EFFECT_LITTLE_TRUNKLE_COMES_OUT = 0x2462,
    EFFECT_LITTLE_TRUNKLE_PUNCHES = 0x2470, /* dust */
    EFFECT_LITTLE_TRUNKLE_DIGS_IN_AGAIN = 0x2479,
    EFFECT_LITTLE_TRUNKLE_CREEPS_HOME = 0x2487,
    EFFECT_LITTLE_TRUNKLE_ROLLS = 0x2490,
    EFFECT_LITTLE_TRUNKLE_ROLLS_BACK = 0x2499
};

enum TrunkleHitbox
{
    HITBOX_LITTLE_TRUNKLE_FIST = 0x183E
};

/* What he breathes in (work.spin.kind) */
enum InhaledItem
{
    INHALED_MUSHROOM,
    INHALED_POISON_MUSHROOM,
    INHALED_SHARPEA
};

void trunkle_shoot_charge(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        if (obj->u.dx == TRUNKLE_AT_MARIO || obj->u.dx == TRUNKLE_AT_BOTH)
            effect_spawn_at(EFFECT_TRUNKLE_WHIRLS_FOR_MARIO, BASE_PX(obj), obj);
        if ((obj->u.dx == TRUNKLE_AT_LUIGI || obj->u.dx == TRUNKLE_AT_BOTH))
            effect_spawn_at(EFFECT_TRUNKLE_WHIRLS_FOR_LUIGI, BASE_PX(obj), obj);
        obj->timer = 8;
    }
    if (obj->sprite->flags.animDone)
    {
        obj->targetX -= 1;
        if (obj->targetX <= 0)
        {
            sound_stop_song(SE_ENEMY_CHARGE);
            switch (obj->u.dx)
            {
            case TRUNKLE_AT_MARIO:
                sprite_set_action(obj, TRUNKLE_THROWS_AT_MARIO, 0, 0);
                break;
            case TRUNKLE_AT_LUIGI:
                sprite_set_action(obj, TRUNKLE_THROWS_AT_LUIGI, 0, 0);
                break;
            default:
                sprite_set_action(obj, TRUNKLE_THROWS_AT_BOTH, 0, 0);
                break;
            }
            obj->state = trunkle_shoot_fire;
        }
    }
}

/* Four of ten shots cross over to the other row on their way (dy); the others fly higher. */
#define TRUNKLE_SHOT_CREATE(obj, child, crossing, straight, x, y, height)             \
    {                                                                                 \
        height = 0;                                                                   \
        if ((obj)->dy != 0)                                                           \
        {                                                                             \
            child = actor_spawn((obj)->part, crossing, x, y, TO_PIXELS((obj)->baseZ), \
                                (obj)->sprite->oam.flipX, 1);                         \
            (child)->work.rowShot.crosses = 1;                                        \
        }                                                                             \
        else                                                                          \
        {                                                                             \
            child = actor_spawn((obj)->part, straight, x, y, TO_PIXELS((obj)->baseZ), \
                                (obj)->sprite->oam.flipX, 1);                         \
            (child)->work.rowShot.crosses = 0;                                        \
            height = PIXELS(12);                                                      \
        }                                                                             \
    }

/* The shot goes to the row of hero first. */
#define TRUNKLE_SHOT_SEND(obj, child, hero, ahead, height)                             \
    {                                                                                  \
        obj_child_flags(obj, child, 1);                                                \
        SEND_SHOT(child, obj);                                                         \
        (child)->handlers[CONTACT_HAMMER] = trunkle_shot_hit_by_hammer;                \
        (child)->work.rowShot.speed = (obj)->work.shoot.speed;                         \
        MOVE_TO(child, (obj)->posX - ahead, (hero)->part->homeY, (obj)->posZ + height, \
                (child)->work.rowShot.speed);                                          \
        (child)->timer = 10;                                                           \
    }

/* A chance of 40 % for shots that change the row in front of the heroes; the others fly straight on. */
void trunkle_shoot_fire(struct Actor *obj)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        switch (obj->u.dx)
        {
        case TRUNKLE_AT_MARIO:
            sprite_set_action(obj, TRUNKLE_HAS_THROWN_AT_MARIO, 0, 0);
            break;
        case TRUNKLE_AT_LUIGI:
            sprite_set_action(obj, TRUNKLE_HAS_THROWN_AT_LUIGI, 0, 0);
            break;
        default:
            sprite_set_action(obj, TRUNKLE_HAS_THROWN_AT_BOTH, 0, 0);
            break;
        }
        play_sound(SE_VANISH, -1);
        if (mt19937_next() % 10 < 4)
            obj->dy = 1;
        else
            obj->dy = 0;
        mario = &gWorld->slots[SLOT_MARIO]->body;
        luigi = &gWorld->slots[SLOT_LUIGI]->body;
        if (obj->u.dx == TRUNKLE_AT_MARIO || obj->u.dx == TRUNKLE_AT_BOTH)
        {
            s32 heightBias;

            effect_spawn_at(EFFECT_TRUNKLE_THROWS_AT_MARIO, BASE_PX(obj), obj);
            TRUNKLE_SHOT_CREATE(obj, child, SPRITE_TRUNKLE_ROLLING_FIST_1, SPRITE_TRUNKLE_FIST_1,
                                TO_PIXELS(obj->baseX) - 29, TO_PIXELS(obj->baseY) - 6, heightBias);
            child->state = trunkle_shot_1_approach;
            obj->child = child;
            TRUNKLE_SHOT_SEND(obj, child, mario, PIXELS(32), heightBias);
        }
        if (obj->u.dx == TRUNKLE_AT_LUIGI || obj->u.dx == TRUNKLE_AT_BOTH)
        {
            s32 heightBias;

            effect_spawn_at(EFFECT_TRUNKLE_THROWS_AT_LUIGI, BASE_PX(obj), obj);
            TRUNKLE_SHOT_CREATE(obj, child, SPRITE_TRUNKLE_ROLLING_FIST_2, SPRITE_TRUNKLE_FIST_2,
                                TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 3, heightBias);
            child->state = trunkle_shot_2_approach;
            child->child = obj->child;
            obj->child = child;
            TRUNKLE_SHOT_SEND(obj, child, luigi, PIXELS(48), heightBias);
        }
        obj->state = trunkle_shoot_end;
        play_sound(SE_QUAKE, -1);
    }
}

/* Dust every 10 frames. The fist that stays in its row flies and spins, the other one rolls. */
#define TRUNKLE_SHOT_TRAIL(obj, spin)                                                                    \
    {                                                                                                    \
        if (obj->work.rowShot.crosses == 0)                                                              \
        {                                                                                                \
            obj->sprite->rotation += spin;                                                               \
        }                                                                                                \
        if (--obj->timer <= 0)                                                                           \
        {                                                                                                \
            if (obj->work.rowShot.crosses == 0)                                                          \
            {                                                                                            \
                effect_spawn_at(EFFECT_TRUNKLE_FIST_FLIES, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), \
                                TO_PIXELS(obj->baseZ) - 12, obj);                                        \
            }                                                                                            \
            else                                                                                         \
            {                                                                                            \
                effect_spawn_at(EFFECT_TRUNKLE_FIST_ROLLS, BASE_PX(obj), obj);                           \
            }                                                                                            \
            obj->timer = 10;                                                                             \
        }                                                                                                \
    }

void trunkle_shot_1_approach(struct Actor *obj)
{
    TRUNKLE_SHOT_TRAIL(obj, ANGLE_TO_SPIN(6));
    if (obj->motionLeft == 0)
    {
        if (obj->work.rowShot.crosses == 0)
        {
            obj->state = trunkle_shot_1_pass;
        }
        else
        {
            struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

            MOVE_TO(obj, obj->target->part->homeX + PIXELS(32), luigiPart->body.part->homeY, obj->posZ,
                    obj->work.rowShot.speed);
            obj->state = trunkle_shot_1_cross;
        }
    }
}

void trunkle_shot_1_pass(struct Actor *obj)
{
    TRUNKLE_SHOT_TRAIL(obj, ANGLE_TO_SPIN(4));
    obj->posX -= obj->work.rowShot.speed;
    if (TO_PIXELS(obj->posX) <= -32)
    {
        sound_stop_song(SE_QUAKE);
        actor_release(obj);
    }
}

void trunkle_shot_2_approach(struct Actor *obj)
{
    TRUNKLE_SHOT_TRAIL(obj, ANGLE_TO_SPIN(6));
    if (obj->motionLeft == 0)
    {
        if (obj->work.rowShot.crosses == 0)
        {
            obj->state = trunkle_shot_2_pass;
        }
        else
        {
            struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

            MOVE_TO(obj, obj->target->part->homeX + PIXELS(32), marioPart->body.part->homeY, obj->posZ,
                    obj->work.rowShot.speed);
            obj->state = trunkle_shot_2_cross;
        }
    }
}

void trunkle_shot_2_pass(struct Actor *obj)
{
    TRUNKLE_SHOT_TRAIL(obj, ANGLE_TO_SPIN(4));
    obj->posX -= obj->work.rowShot.speed;
    if (TO_PIXELS(obj->posX) <= -32)
    {
        actor_release(obj);
        sound_stop_song(SE_QUAKE);
    }
}

/* 30 % mushrooms, 10 % poison mushrooms, 60 % Sharpeas. They come from the left edge, on a line that
 * starts in one of three rows and ends in Trunkle's mouth. */
void trunkle_inhale_add_item(struct Actor *obj)
{
    u8 roll = mt19937_next() % 100;
    s32 kind = INHALED_MUSHROOM;
    struct Actor *child;
    u8 row;
    s32 rowX;
    s32 rowY;
    s32 mouthX;
    s32 mouthY;
    s32 lineX;
    s32 lineY;
    s32 startY;
    s32 startX;

    if (roll < 10)
        kind = INHALED_POISON_MUSHROOM;
    else if (roll < 70)
        kind = INHALED_SHARPEA;

    mouthX = obj->part->homeX - PIXELS(48);
    mouthY = obj->part->homeY + ONE_PIXEL;

    row = mt19937_next() & 3;
    startX = -PIXELS(64);
    switch (row)
    {
    case 0:
    case 1:
        rowX = PIXELS(54);
        rowY = PIXELS(92);
        break;
    case 2:
    case 3:
        rowX = PIXELS(40);
        rowY = PIXELS(124);
        break;
    default:
        rowX = PIXELS(48);
        rowY = PIXELS(108);
        break;
    }

    lineX = mouthX - rowX;
    lineY = mouthY - rowY;
    startY = mouthY + ((mouthX - startX) * lineY) / lineX;

    switch (kind)
    {
    case INHALED_MUSHROOM:
        child = actor_spawn(obj->part, SPRITE_ITEM, TO_PIXELS(startX), TO_PIXELS(startY), 0, 0, 1);
        break;
    case INHALED_POISON_MUSHROOM:
        child = actor_spawn(obj->part, SPRITE_POISON_MUSHROOM, TO_PIXELS(startX), TO_PIXELS(startY), 0, 0, 1);
        break;
    default:
        child = actor_spawn(obj->part, SPRITE_INHALED_SHARPEA, TO_PIXELS(startX), TO_PIXELS(startY), 0, 0, 1);
        break;
    }

    child->showFlags.shadow = 1;
    child->child = obj->child;
    obj->child = child;
    pass_hit_flags(child, obj);
    SEND_SHOT(child, obj);
    child->handlers[CONTACT_BODY] = inhaled_item_touch;
    child->state = inhaled_item_hop;
    child->targetX = lineX;
    child->targetY = lineY;
    child->u.dx = TO_PIXELS(mouthX);
    child->dy = TO_PIXELS(mouthY);
    child->targetZ = PIXELS(2);
    child->work.spin.kind = kind;
    child->sprite->rotation = child->work.spin.rotation = 0;
    child->sprite->scaleX = child->sprite->scaleY = child->work.spin.scale = SPRITE_FULL_SCALE;
}

void inhaled_item_hop(struct Actor *obj)
{
    if (obj->work.spin.kind == INHALED_SHARPEA)
    {
        obj->work.spin.rotation -= ANGLE_TO_SPIN(6);
        obj->sprite->rotation = obj->work.spin.rotation;
    }
    obj->posX += PIXELS(2);
    obj->posY = PIXELS(obj->dy) + ((PIXELS(obj->u.dx) - obj->posX) * obj->targetY) / obj->targetX;
    obj->posZ += obj->targetZ;
    obj->targetZ -= 0x80;
    if (obj->work.spin.kind == INHALED_SHARPEA)
    {
        if (obj->posZ < PIXELS(8))
        {
            obj->targetZ = PIXELS(2);
            obj->posZ = PIXELS(8);
        }
    }
    else if (obj->posZ < 0)
    {
        obj->targetZ = PIXELS(2);
        obj->posZ = 0;
    }
    if (obj->posX > PIXELS(obj->u.dx))
    {
        MOVE_TO(obj, obj->part->homeX, obj->part->homeY + ONE_PIXEL, obj->part->homeZ + PIXELS(32), 0x200);
        obj->state = inhaled_item_vanish;
    }
}

/* Something new comes flying every second as long as no hero is on the move. */
void trunkle_inhale_pull(struct Actor *obj)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (marioPart->body.motionLeft == 0 && luigiPart->body.motionLeft == 0 && --obj->targetZ <= 0)
    {
        trunkle_inhale_add_item(obj);
        obj->targetZ = 60;
    }
    TRAIL_EFFECT(obj, EFFECT_TRUNKLE_INHALES, 16);
    if (obj->sprite->flags.animDone && --obj->targetX <= 0)
    {
        sound_stop_song(SE_HAND_CHARGE);
        obj->state = trunkle_inhale_swallow;
    }
}

void trunkle_inhale_heal(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        s32 newHp = points_restored(obj->part->hp, obj->part->maxHp, 10);

        heal_popup_spawn(newHp - obj->part->hp, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                         part_height(obj->part), 1);
        obj->part->hp = newHp;
        sprite_set_action(obj, TRUNKLE_STANDS, 0, 0);
        obj->state = trunkle_inhale_scroll_out;
        obj->u.count = 32; /* pixels the picture still moves */
    }
}

s32 inhaled_item_touch(struct Actor *obj, struct Actor *owner, s32 face)
{
    s32 newHp;
    s32 popupZ;

    switch (obj->work.spin.kind)
    {
    case INHALED_MUSHROOM:
        newHp = points_restored(owner->part->hp, owner->part->maxHp, 5);
        popupZ = part_height(owner->part);
        heal_popup_spawn(newHp - owner->part->hp, TO_PIXELS(owner->baseX), TO_PIXELS(owner->baseY), popupZ,
                         1);
        owner->part->hp = newHp;
        effect_spawn_at(EFFECT_ITEM_HEALS, BASE_PX(owner), owner);
        actor_release(obj);
        return 1;
    case INHALED_POISON_MUSHROOM:
        status_try_poison_short(owner->part, 0xC8);
        effect_spawn_at(EFFECT_ITEM_POISONS, BASE_PX(owner), owner);
        actor_release(obj);
        return 1;
    default:
        enemy_attack_hit(obj, owner, FACE_UNKNOWN);
        contact_list_remove(obj);
        return 0;
    }
}

void trunkle_punch_set_off(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_CREEPS, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(28), obj->target->part->homeY,
                obj->target->part->homeZ, 0x180);
        obj->timer = 8;
        play_sound(SE_GROUND_WAVE, -1);
        obj->state = trunkle_punch_run;
    }
}

void trunkle_punch_run(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_LITTLE_TRUNKLE_CREEPS, 8);
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_GROUND_WAVE);
        play_sound(SE_HEAVY_BLOW, -1);
        sprite_set_action(obj, LITTLE_TRUNKLE_COMES_UP, 0, 0);
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_COMES_UP, BASE_PX(obj), obj);
        obj->state = trunkle_punch_raise;
    }
}

void trunkle_punch_hit(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_PUNCHES, 0, 0);
        play_sound(SE_SWING, -1);
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_PUNCHES, BASE_PX(obj), obj);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_LITTLE_TRUNKLE_FIST);
        obj->handlers[CONTACT_BODY] = trunkle_punch_touch;
        obj->handlers[CONTACT_HAMMER] = trunkle_punch_hit_by_hammer;
        obj->state = trunkle_punch_turn;
    }
}

void trunkle_punch_leave(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_CREEPS_HOME, 0, 0);
        obj->timer = 8;
        MOVE_HOME(obj, 0x300);
        obj->state = trunkle_punch_run_home;
    }
}

void trunkle_punch_run_home(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_LITTLE_TRUNKLE_CREEPS_HOME, 8);
    if (obj->motionLeft == 0)
    {
        play_sound(SE_HEAVY_BLOW, -1);
        sprite_set_action(obj, LITTLE_TRUNKLE_COMES_OUT, 0, 0);
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_COMES_OUT, BASE_PX(obj), obj);
        obj->state = trunkle_punch_end;
    }
}

/* Whether the hero is out of the battle */
static inline s32 hero_is_down(struct Actor *hero)
{
    if (hero->part->hp != 0)
        return false;
    return true;
}

/* The heroes in turn, as long as they are up. */
void trunkle_punch_next(struct Actor *obj)
{
    struct Actor *target;

    if (--obj->timer <= 0)
    {
        if (--obj->work.blows.left <= 0)
        {
            obj->state = trunkle_punch_turn;
        }
        else
        {
            do
            {
                obj->work.blows.hero = (obj->work.blows.hero + 1) & 1;
                target = &gWorld->slots[SLOT_MARIO + obj->work.blows.hero]->body;
            } while (hero_is_down(target));
            sprite_set_action(obj, LITTLE_TRUNKLE_CREEPS, 0, 0);
            MOVE_TO(obj, target->part->homeX + PIXELS(28), target->part->homeY, target->part->homeZ, 0x180);
            obj->timer = 8;
            obj->state = trunkle_punch_run;
        }
    }
}

void trunkle_roll_start(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->posZ += PIXELS(12);
        sprite_set_action(obj, LITTLE_TRUNKLE_ROLLS, 0, 0);
        play_sound(SE_QUAKE, -1);
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY,
                obj->target->part->homeZ + PIXELS(12), 0x380);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = trunkle_roll_touch;
        obj->handlers[CONTACT_JUMP] = trunkle_roll_hit_by_jump;
        obj->work.tumble.rotation = 0;
        obj->timer = 10;
        obj->state = trunkle_roll_run;
    }
}

void trunkle_roll_run(struct Actor *obj)
{
    obj->work.tumble.rotation += ANGLE_TO_SPIN(16);
    obj->sprite->rotation = obj->work.tumble.rotation;
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_ROLLS, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ) - 12, obj);
        obj->timer = 10;
    }
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_QUAKE);
        obj->timer = 16;
        obj->state = trunkle_roll_turn;
    }
}

void trunkle_roll_turn(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        MOVE_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ + PIXELS(12), 0x280);
        obj->timer = 10;
        obj->state = trunkle_roll_back;
    }
}

void trunkle_roll_back(struct Actor *obj)
{
    obj->work.tumble.rotation -= ANGLE_TO_SPIN(16);
    obj->sprite->rotation = obj->work.tumble.rotation;
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_ROLLS_BACK, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ) - 12, obj);
        obj->timer = 10;
    }
    if (obj->motionLeft == 0)
    {
        obj->posZ = 0;
        obj->sprite->rotation = 0;
        sprite_set_action(obj, LITTLE_TRUNKLE_UNCURLS, 0, 0);
        obj->state = trunkle_roll_end;
    }
}

void trunkle_roll_get_up(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_WALKS_HOME, 0, 0);
        MOVE_HOME(obj, 0x300);
        obj->state = trunkle_roll_walk_home;
    }
}

void trunkle_roll_walk_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_STANDS, 0, 0);
        obj->state = NULL;
    }
}

s32 trunkle_roll_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 slot = enemy_hit_by_jump(obj, partner, face);

    if (slot != 0)
        return slot;
    sound_stop_song(SE_QUAKE);
    obj->posZ = slot;
    obj->sprite->rotation = slot;
    sprite_set_action(obj, LITTLE_TRUNKLE_IS_HURT, 0, 0);
    obj->timer = 30;
    obj->state = trunkle_roll_get_up;
    return CONTACT_PARRIED;
}

s32 trunkle_roll_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_QUAKE);
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    obj->timer = 0;
    obj->state = trunkle_roll_turn;
    return 0;
}

void trunkle_roll_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_STANDS, 0, 0);
        obj->state = NULL;
    }
}

s32 trunkle_punch_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 slot = enemy_hit_by_hammer(obj, partner, face);

    if (slot != 0)
        return slot;
    contact_list_remove(obj);
    sprite_set_action(obj, LITTLE_TRUNKLE_IS_HURT, 0, 0);
    obj->timer = 30;
    obj->state = trunkle_punch_next;
    return CONTACT_PARRIED;
}

s32 trunkle_punch_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    obj->state = trunkle_punch_turn;
    return 0;
}

void trunkle_punch_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void trunkle_punch_turn(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_DIGS_IN_AGAIN, 0, 0);
        play_sound(SE_HEAVY_BLOW, -1);
        effect_spawn_at(EFFECT_LITTLE_TRUNKLE_DIGS_IN_AGAIN, BASE_PX(obj), obj);
        obj->state = trunkle_punch_leave;
    }
}

void trunkle_punch_raise(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LITTLE_TRUNKLE_WAITS, 0, 0);
        obj->timer = 4;
        obj->touchFlags.hitOnce = 0;
        obj->touchFlags.skipHurt = 0;
        obj->onEnd = actor_end_attack;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = trunkle_punch_hit_by_hammer;
        obj->state = trunkle_punch_hit;
    }
}

void trunkle_inhale_scroll_out(struct Actor *obj)
{
    battle_map_move_camera(gWorld->battleMap, 1, 0);
    if (--obj->u.count <= 0)
    {
        battle_map_set_camera(gWorld->battleMap, 0, 0);
        obj->state = NULL;
    }
}

void trunkle_inhale_swallow(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, TRUNKLE_CHEWS, 0, 0);
        obj->state = trunkle_inhale_heal;
        effect_spawn_at(EFFECT_TRUNKLE_CHEWS, BASE_PX(obj), obj);
        play_sound(SE_SWALLOW, -1);
    }
}

void inhaled_item_vanish(struct Actor *obj)
{
    struct Sprite *pose;

    if (obj->work.spin.kind == INHALED_SHARPEA)
    {
        obj->work.spin.rotation -= ANGLE_TO_SPIN(6);
        obj->sprite->rotation = obj->work.spin.rotation;
    }
    if (obj->work.spin.scale > 0)
    {
        obj->work.spin.scale -= 8;
        pose = obj->sprite;
        pose->scaleX = pose->scaleY = obj->work.spin.scale;
    }
    if (obj->motionLeft == 0)
        actor_release(obj);
}

void trunkle_shot_2_cross(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_TRUNKLE_FIST_ROLLS, 10);
    if (obj->motionLeft == 0)
        obj->state = trunkle_shot_2_pass;
}

void trunkle_shot_1_cross(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_TRUNKLE_FIST_ROLLS, 10);
    if (obj->motionLeft == 0)
        obj->state = trunkle_shot_1_pass;
}

s32 trunkle_shot_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = hammer_contact_check(obj, partner, face);

    if (missed != CONTACT_PARRIED)
        return missed;
    effect_spawn_at(EFFECT_TRUNKLE_FIST_BREAKS, BASE_PX(obj), obj);
    actor_release(obj);
    sound_stop_song(SE_QUAKE);
    return CONTACT_PARRIED;
}

void trunkle_shoot_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, TRUNKLE_STANDS, 0, 0);
        obj->state = NULL;
    }
}

s32 trunkle_roll(struct Actor *obj)
{
    obj->state = trunkle_roll_crouch;
    return 1;
}

/* The argument is the number of blows (0: 3). */
s32 trunkle_punch(struct Actor *obj)
{
    if (obj->work.blows.left == 0)
        obj->work.blows.left = 3;
    SET_ATTACKED_HERO(obj->work.blows.hero, obj);
    obj->state = trunkle_punch_start;
    return 1;
}

s32 trunkle_inhale(struct Actor *obj)
{
    obj->state = trunkle_inhale_start;
    return 1;
}

/* The arguments: speed of the shots (0: 256) and how often he whirls his fists before. */
s32 trunkle_shoot_both(struct Actor *obj)
{
    obj->u.dx = TRUNKLE_AT_BOTH;
    obj->state = trunkle_shoot;
    return 1;
}

s32 trunkle_shoot_luigi(struct Actor *obj)
{
    obj->u.dx = TRUNKLE_AT_LUIGI;
    obj->state = trunkle_shoot;
    return 1;
}

s32 trunkle_shoot_mario(struct Actor *obj)
{
    obj->u.dx = TRUNKLE_AT_MARIO;
    obj->state = trunkle_shoot;
    return 1;
}

void trunkle_roll_crouch(struct Actor *obj)
{
    sprite_set_action(obj, LITTLE_TRUNKLE_CURLS_UP, 0, 0);
    obj->state = trunkle_roll_start;
    play_sound(SE_SWING, -1);
}

void trunkle_punch_start(struct Actor *obj)
{
    sprite_set_action(obj, LITTLE_TRUNKLE_DIGS_IN, 0, 0);
    play_sound(SE_HEAVY_BLOW, -1);
    effect_spawn_at(EFFECT_LITTLE_TRUNKLE_DIGS_IN, BASE_PX(obj), obj);
    obj->state = trunkle_punch_set_off;
}

void trunkle_inhale_start(struct Actor *obj)
{
    sprite_set_action(obj, TRUNKLE_OPENS_MOUTH, 0, 0);
    obj->state = trunkle_inhale_open;
}

void trunkle_shoot(struct Actor *obj)
{
    if (obj->work.shoot.speed == 0)
        obj->work.shoot.speed = 0x100;
    switch (obj->u.dx)
    {
    case TRUNKLE_AT_MARIO:
        sprite_set_action(obj, TRUNKLE_DRAWS_BACK_FOR_MARIO, 0, 0);
        break;
    case TRUNKLE_AT_LUIGI:
        sprite_set_action(obj, TRUNKLE_DRAWS_BACK_FOR_LUIGI, 0, 0);
        break;
    default:
        sprite_set_action(obj, TRUNKLE_DRAWS_BACK_FOR_BOTH, 0, 0);
        break;
    }
    obj->state = trunkle_shoot_aim;
}

void trunkle_inhale_open(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        play_sound(SE_HAND_CHARGE, -1);
        sprite_set_action(obj, TRUNKLE_INHALES, 0, 0);
        obj->timer = 16;
        obj->targetX = 50;
        obj->targetZ = 0;
        obj->state = trunkle_inhale_scroll_in;
        obj->u.count = 32; /* pixels the picture still moves */
    }
}

void trunkle_shoot_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        play_sound(SE_ENEMY_CHARGE, -1);
        switch (obj->u.dx)
        {
        case TRUNKLE_AT_MARIO:
            sprite_set_action(obj, TRUNKLE_WHIRLS_FOR_MARIO, 0, 0);
            break;
        case TRUNKLE_AT_LUIGI:
            sprite_set_action(obj, TRUNKLE_WHIRLS_FOR_LUIGI, 0, 0);
            break;
        default:
            sprite_set_action(obj, TRUNKLE_WHIRLS_FOR_BOTH, 0, 0);
            break;
        }
        obj->targetX = obj->work.shoot.loops;
        obj->timer = 8;
        obj->state = trunkle_shoot_charge;
    }
}

void trunkle_inhale_scroll_in(struct Actor *obj)
{
    battle_map_move_camera(gWorld->battleMap, -1, 0);
    if (--obj->u.count <= 0)
        obj->state = trunkle_inhale_pull;
}
