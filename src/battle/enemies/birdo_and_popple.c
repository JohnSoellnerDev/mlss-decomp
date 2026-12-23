/* Attacks of Birdo (lays an egg, inhales a hero, shoots in an order it has shown before), its Egg (rolls, or
 * hatches a Bob-omb) and Popple (dashes, strikes with a hammer several times, throws things out of his bag). */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/birdo_and_popple.h"
#include "battle/enemies/popple.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "menu/gear.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/part_template.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum BirdoAction
{
    BIRDO_STANDS = 0,
    BIRDO_IS_HIT = 1,
    BIRDO_WALKS = 2,
    BIRDO_INHALES = 3,
    BIRDO_CHEWS = 4,
    BIRDO_TAKES_BREATH = 5,
    BIRDO_SPITS = 6,
    BIRDO_WALKS_HOME = 7,
    BIRDO_TURNS = 8 /* + the step of the turn, BIRDO_TURN_STEPS in all */
};

#define BIRDO_TURN_STEPS 10

enum EggAction
{
    EGG_STANDS = 0,
    EGG_ROLLS = 4, /* the same picture, turned around its middle */
    EGG_BREAKS = 5
};

/* The Bob-omb that hatches from it (SPRITE_EGG_BOB_OMB) */
enum EggBobOmbAction
{
    EGG_BOB_OMB_JUMPS_OUT = 2,
    EGG_BOB_OMB_RUNS = 3,
    EGG_BOB_OMB_BURSTS = 4
};

/* The fire that Birdo's shots leave (SPRITE_BIRDO_FIRE) */
#define BIRDO_FIRE_BURNS 0

enum BirdoAndPoppleSprite
{
    SPRITE_BAG_BOB_OMB = 0x40B2, /* out of Popple's bag */
    SPRITE_EGG = 0x40E3,
    SPRITE_BIRDO_SHOT = 0x40E5,
    SPRITE_BIRDO_FIRE = 0x40E6,
    SPRITE_EGG_BOB_OMB = 0x40E7,
    SPRITE_VOLLEY_MARK = 0x40E8 /* a cross under the hero */
};

enum BirdoAndPoppleEffect
{
    EFFECT_POPPLE_LANDS = 0x2001, /* his hammer glints */
    EFFECT_POPPLE_STRIKES = 0x200A, /* the map shakes */
    EFFECT_POPPLE_HITS = 0x2012, /* stars */
    EFFECT_POPPLE_BAG_FLIES_OFF = 0x201C,
    EFFECT_BIRDO_INHALES = 0x202E, /* specks are drawn in */
    EFFECT_BIRDO_LAYS_EGG = 0x2041, /* drops fly */
    EFFECT_EGG_LANDS = 0x2049, /* the map shakes */
    EFFECT_BIRDO_HEALS = 0x2059, /* a blue flash */
    EFFECT_BIRDO_SHOOTS = 0x2061, /* drops fly */
    EFFECT_BIRDO_SHOT_LANDS = 0x2069, /* the map shakes */
    EFFECT_BIRDO_SHOT_ENDS = 0x2071, /* smoke */
    EFFECT_EGG_BOB_OMB_BURSTS = 0x207A,
    EFFECT_EGG_BREAKS = 0x209E, /* pieces of the shell fly */
    EFFECT_BAG_COIN = 0x2375,
    EFFECT_BAG_BOB_OMB_BURSTS = 0x2381
};

enum BirdoSound
{
    SE_BIRDO_INHALE = 0xD2,
    SE_BIRDO_LAY_EGG = 0x13B
};

/* Popple's invisible hammer in gLightShapePoints */
#define HITBOX_POPPLE_HAMMER 0x17D2

/* What the object of a shot (targetX) and work.sequence.row say about the hero it is for: one more than in
 * gBirdoVolleyOrders */
enum VolleyAim
{
    VOLLEY_AT_BOTH = 0, /* in no order */
    VOLLEY_AT_MARIO = 1,
    VOLLEY_AT_LUIGI = 2
};

/* What Popple finds in his bag */
enum BagItem
{
    BAG_MUSHROOM = 0,
    BAG_COIN = 1,
    BAG_POISON_MUSHROOM = 2,
    BAG_BOB_OMB = 3,
    BAG_FALSE_MUSHROOM = 4, /* looks like the poison mushroom, but bursts like the Bob-omb */
    BAG_BOB_OMB_LOW = 5
};

/* How he throws it: in high hops, each two thirds of the way to the hero, or in low ones of one third. Bit 0
 * is the hero. */
enum BagThrow
{
    THROW_HIGH_MARIO = 0,
    THROW_HIGH_LUIGI = 1,
    THROW_LOW_MARIO = 2,
    THROW_LOW_LUIGI = 3
};

extern u8 gBirdoVolleyRow;
extern u8 gBirdoVolleyStep;
extern const u8 gBirdoVolleyOrders[];

void birdo_lay_egg_spit(struct Actor *obj)
{
    struct Actor *child;
    s32 distX;
    s32 distY;
    s32 frames;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BIRDO_SPITS, 0, 0);
        effect_spawn_at(EFFECT_BIRDO_LAYS_EGG, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, SPRITE_EGG, TO_PIXELS(obj->baseX) - 16, TO_PIXELS(obj->baseY),
                            TO_PIXELS(obj->baseZ), obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->drawGroup = obj->drawGroup;
        child->drawDepth = obj->drawDepth;
        child->showFlags.shadow = obj->showFlags.shadow;
        child->state = birdo_egg_fly;
        child->targetX = obj->work.place.x;
        child->targetY = obj->work.place.y;
        child->targetZ = 0;
        ARC_FROM_POS(child);
        distX = child->targetX - PIXELS(child->u.dx);
        distY = child->targetY - PIXELS(child->dy);
        SQRT(distX * distX + distY * distY);
        frames = 44;
        child->work.arc.curve = -33;
        child->work.arc.frames = frames;
        child->work.arc.dx = distX;
        child->work.arc.dy = distY;
        child->timer = 0;
        play_sound(SE_BIRDO_LAY_EGG, -1);
        obj->state = birdo_lay_egg_end;
    }
}

void birdo_egg_fly(struct Actor *obj)
{
    s32 fromPeak;
    s32 height;
    s32 peakHeight;

    ARC_MOVE(obj, obj);
    fromPeak = obj->timer - obj->work.arc.frames / 2;
    height = (fromPeak * fromPeak) * obj->work.arc.curve;
    peakHeight = PIXELS(obj->dh) + PIXELS(64);
    obj->posZ = height + peakHeight;
    if (obj->posX <= obj->targetX)
        obj->posX = obj->targetX;
    if (obj->targetY > PIXELS(obj->dy))
    {
        if (obj->posY >= obj->targetY)
            obj->posY = obj->targetY;
    }
    else if (obj->posY <= obj->targetY)
    {
        obj->posY = obj->targetY;
    }
    obj->timer++;
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        effect_spawn_at(EFFECT_EGG_LANDS, BASE_PX(obj), obj);
        play_sound(SE_LANDING, -1);
        obj->posZ = 0;
        obj->timer = 32;
        obj->state = birdo_egg_landed;
    }
}

/* A hero who does not hammer in time is drawn in; Birdo heals by 60 % of what the hit would do. */
void birdo_inhale_pull(struct Actor *obj)
{
    struct Actor *target;
    struct ActorPart *part;
    struct ActorPart *targetPart;
    s32 power;
    s32 powScale;
    s32 defense;
    s32 defScale;
    s32 damage;

    s32 heal;
    s32 newHp;
    s32 popupZ;

    if (!obj->target->sprite->flags.hidden)
        obj->target->posX += ONE_PIXEL;
    if (--obj->work.target.count <= 0)
    {
        effect_spawn_at(EFFECT_BIRDO_INHALES, BASE_PX(obj), obj);
        obj->work.target.count = 10;
    }
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        play_sound(SE_APPARITION, -1);
        sprite_set_action(obj, BIRDO_CHEWS, 0, 0);
        effect_spawn_at(EFFECT_BIRDO_HEALS, BASE_PX(obj), obj);
        target = obj->target;
        power = ((const struct EnemyAttack *)obj->attack)->power;
        part = obj->part;
        powScale = part->powScale;
        targetPart = target->part;
        defense = targetPart->def;
        defScale = targetPart->defScale;
        damage = power * 0x66;
        damage = damage * powScale / 0x100 - (defScale * 0x33 * defense / 0x100);
        damage /= 0x100;
        if (damage <= 0)
            damage = 1;
        heal = (damage * 60) / 100;
        newHp = points_restored(part->hp, part->maxHp, heal);
        popupZ = part_height(obj->part);
        heal_popup_spawn(newHp - obj->part->hp, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), popupZ, 1);
        obj->part->hp = newHp;
        obj->state = birdo_inhale_swallow;
    }
}

/* A mark appears under each hero in the order of the shots. */
void birdo_volley_show_hero(struct Actor *obj)
{
    s32 slot = gBirdoVolleyOrders[gBirdoVolleyStep + gBirdoVolleyRow * 6];
    struct Actor *target = &gWorld->slots[slot + SLOT_MARIO]->body;
    struct Actor *child;

    child = actor_spawn(obj->part, SPRITE_VOLLEY_MARK, TO_PIXELS(target->part->homeX),
                        TO_PIXELS(target->part->homeY) + 4, TO_PIXELS(target->part->homeZ),
                        obj->sprite->oam.flipX, 1);
    obj->child = child;
    child->drawGroup = obj->drawGroup;
    child->drawDepth = obj->drawDepth;
    child->flags.noShadow = 1;
    child->state = NULL;
    if (target->part->homeY < PIXELS(104))
        sprite_set_action(obj, BIRDO_TURNS + 2, 0, 0);
    else
        sprite_set_action(obj, BIRDO_TURNS, 0, 0);
    obj->timer = 18;
    obj->state = birdo_volley_show_next;
}

/* Turns twice per shot, through ten pictures; in the second turn it lets go of the egg in the picture that
 * faces the hero. */
void birdo_volley_turn(struct Actor *obj)
{
    struct Actor *child;
    struct ActorPart *home;

    sprite_set_action(obj, BIRDO_TURNS + obj->work.sequence.frame, 0, 0);
    obj->timer = 2;
    obj->state = birdo_volley_turn_wait;
    if (obj->work.sequence.loops != 0)
    {
        s32 hero = 0; /* enum VolleyAim, 0 in all other pictures */

        if (obj->work.sequence.frame == 0)
        {
            if (obj->work.sequence.row == VOLLEY_AT_BOTH || obj->work.sequence.row == VOLLEY_AT_LUIGI)
                hero = VOLLEY_AT_LUIGI;
        }
        else if (obj->work.sequence.frame == 2 && (u32)obj->work.sequence.row <= VOLLEY_AT_MARIO)
        {
            hero = VOLLEY_AT_MARIO;
        }
        if (hero != 0)
        {
            struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
            struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

            child =
                actor_spawn(obj->part, SPRITE_BIRDO_SHOT, TO_PIXELS(obj->baseX) - 8, TO_PIXELS(obj->baseY),
                            TO_PIXELS(obj->baseZ) + 0x18, obj->sprite->oam.flipX, 1);
            obj->child = child;
            child->drawGroup = obj->drawGroup;
            child->drawDepth = obj->drawDepth;
            child->showFlags.shadow = obj->showFlags.shadow;
            child->state = birdo_shot_fly;
            if (hero == VOLLEY_AT_MARIO)
            {
                child->targetX = (home = mario->part)->homeX + PIXELS(8);
                child->targetY = home->homeY + PIXELS(3);
                child->targetZ = home->homeZ;
            }
            else
            {
                child->targetX = (home = luigi->part)->homeX + PIXELS(16);
                child->targetY = home->homeY;
                child->targetZ = home->homeZ;
            }
            ARC_FROM_POS(child);
            START_ARC(child, PIXELS(48), 0x180);
            child->timer = 0;
            child->targetZ = 0;
            child->targetX = hero;
            child->attack = obj->attack;
            effect_spawn_at(EFFECT_BIRDO_SHOOTS, BASE_PX(obj), obj);
            play_sound(SE_ENEMY_SHOOT, -1);
        }
    }
    if (obj->work.sequence.launched == 0)
    {
        if (++obj->work.sequence.frame >= BIRDO_TURN_STEPS)
        {
            obj->work.sequence.frame = 0;
            if (++obj->work.sequence.loops > 1)
                obj->state = birdo_volley_wait;
        }
    }
    else
    {
        if (--obj->work.sequence.frame < 0)
            obj->work.sequence.frame = BIRDO_TURN_STEPS - 1;
        if (obj->work.sequence.frame == 0 && ++obj->work.sequence.loops > 1)
            obj->state = birdo_volley_wait;
    }
}

void birdo_shot_fly(struct Actor *obj)
{
    obj->sprite->rotation = obj->targetZ;
    obj->targetZ += ANGLE_TO_SPIN(4);
    FLY_ARC(obj, PIXELS(48));
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        obj->posZ = 0;
        play_sound(SE_FIRE_BALL, -1);
        effect_spawn_at(EFFECT_BIRDO_SHOT_LANDS, BASE_PX(obj), obj);
        obj->u.dx = 0;
        obj->sprite->rotation = 0;
        sprite_set_action(obj, BIRDO_FIRE_BURNS, SPRITE_BIRDO_FIRE, 0);
        obj->timer = 14;
        obj->state = birdo_shot_burst;
    }
}

/* The explosion hurts whoever stands on the ground. */
void birdo_shot_burst(struct Actor *obj)
{
    struct Actor *hero = &gWorld->slots[SLOT_MARIO + obj->targetX - VOLLEY_AT_MARIO]->body;

    if (hero->posZ == 0 && obj->u.dx == 0)
    {
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);
        obj->u.dx = 1;
    }
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_BIRDO_SHOT_ENDS, BASE_PX(obj), obj);
        actor_release(obj);
    }
}

void egg_roll_start(struct Actor *obj)
{
    struct ActorPart *home;

    obj->u.dx = TO_PIXELS(obj->posX);
    obj->dy = TO_PIXELS(obj->posY);
    obj->work.arc.dx = (home = obj->target->part)->homeX - PIXELS(obj->u.dx);
    obj->work.arc.dy = home->homeY - PIXELS(obj->dy);
    sprite_set_action(obj, EGG_ROLLS, 0, 0);
    obj->posZ = PIXELS(16);
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = egg_roll_touch;
    obj->handlers[CONTACT_HAMMER] = egg_roll_hit_by_hammer;
    play_sound(SE_ENEMY_CHARGE, -1);
    obj->state = egg_roll_left;
}

/* An egg is not round: it rolls faster on its long side. */
void egg_roll_left(struct Actor *obj)
{
    obj->posZ = PIXELS(14) - (gSineTable[(SPIN_TO_ANGLE(obj->targetZ) - 0x40) & 0xFF] / 0x40) * 2;
    if ((u32)(SPIN_TO_ANGLE(obj->targetZ) & 0x7F) <= 0x3F)
    {
        obj->posX -= 0x199;
        obj->targetZ += ANGLE_TO_SPIN(4);
    }
    else
    {
        obj->posX -= 0x133;
        obj->targetZ += ANGLE_TO_SPIN(3);
    }
    obj->posY = obj->work.arc.dy * (obj->posX - PIXELS(obj->u.dx)) / obj->work.arc.dx + PIXELS(obj->dy);
    obj->sprite->rotation = obj->targetZ;
    if (TO_PIXELS(obj->posX) <= -0x20)
    {
        contact_list_remove(obj);
        obj->posX = PIXELS(256);
        obj->posY = obj->part->homeY;
        obj->state = egg_roll_return;
        obj->targetZ = ANGLE_TO_SPIN(240);
    }
}

void egg_roll_return(struct Actor *obj)
{
    obj->posZ = PIXELS(14) - (gSineTable[(SPIN_TO_ANGLE(obj->targetZ) - 0x40) & 0xFF] / 0x40) * 2;
    if ((u32)(SPIN_TO_ANGLE(obj->targetZ) & 0x7F) <= 0x3F)
    {
        obj->posX -= 0x199;
        obj->targetZ += ANGLE_TO_SPIN(4);
    }
    else
    {
        obj->posX -= 0x133;
        obj->targetZ += ANGLE_TO_SPIN(3);
    }
    obj->sprite->rotation = obj->targetZ;
    if (obj->posX <= obj->part->homeX)
    {
        obj->posX = obj->part->homeX;
        obj->state = egg_roll_stop;
    }
}

void egg_roll_stop(struct Actor *obj)
{
    s32 oldAngle = obj->targetZ & 0xFF00;
    s32 sine;

    obj->targetZ += ANGLE_TO_SPIN(4);
    obj->sprite->rotation = obj->targetZ;
    sine = gSineTable[(SPIN_TO_ANGLE(obj->targetZ) - 0x40) & 0xFF];
    obj->posZ = PIXELS(14) - (sine / 0x40) * 2;
    if ((obj->targetZ & 0xFF00) <= oldAngle)
    {
        sprite_set_action(obj, EGG_STANDS, 0, 0);
        obj->posZ = 0;
        obj->sprite->rotation = 0;
        obj->state = NULL;
        sound_stop_song(SE_ENEMY_CHARGE);
    }
}

void egg_roll_back(struct Actor *obj)
{
    obj->posZ = PIXELS(14) - (gSineTable[(SPIN_TO_ANGLE(obj->targetZ) - 0x40) & 0xFF] / 0x40) * 2;
    if ((u32)(SPIN_TO_ANGLE(obj->targetZ) & 0x7F) <= 0x3F)
    {
        obj->posX += PIXELS(6);
        obj->targetZ -= ANGLE_TO_SPIN(12);
    }
    else
    {
        obj->posX += PIXELS(4);
        obj->targetZ -= ANGLE_TO_SPIN(9);
    }
    obj->posY = obj->work.arc.dy * (obj->posX - PIXELS(obj->u.dx)) / obj->work.arc.dx + PIXELS(obj->dy);
    obj->sprite->rotation = obj->targetZ;
    if (obj->posX >= obj->part->homeX)
    {
        obj->posX = obj->part->homeX;
        obj->posY = obj->part->homeY;
        obj->state = egg_roll_back_stop;
    }
}

void egg_roll_back_stop(struct Actor *obj)
{
    s32 oldAngle = obj->targetZ & 0xFF00;
    s32 sine;

    obj->targetZ -= ANGLE_TO_SPIN(12);
    obj->sprite->rotation = obj->targetZ;
    sine = gSineTable[(SPIN_TO_ANGLE(obj->targetZ) - 0x40) & 0xFF];
    obj->posZ = PIXELS(14) - (sine / 0x40) * 2;
    if ((obj->targetZ & 0xFF00) >= oldAngle)
    {
        sprite_set_action(obj, EGG_STANDS, 0, 0);
        obj->posZ = 0;
        obj->sprite->rotation = 0;
        obj->state = NULL;
    }
}

void egg_hatch_land(struct Actor *obj)
{
    struct Actor *mario;
    struct Actor *luigi;

    obj->posZ += obj->work.fall.speed;
    obj->work.fall.speed -= obj->work.fall.gravity;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, EGG_BOB_OMB_RUNS, SPRITE_EGG_BOB_OMB, 0);
        mario = &gWorld->slots[SLOT_MARIO]->body;
        luigi = &gWorld->slots[SLOT_LUIGI]->body;
        if (mt19937_next() & 1)
            obj->targetY = mario->part->homeY;
        else
            obj->targetY = luigi->part->homeY;
        obj->targetX = obj->target->part->homeX + PIXELS(64);
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x280;
        obj->flags.absTarget = 1;
        obj->motionStart = 0;
        start_motion(obj);
        play_sound(SE_DIVE, -1);
        obj->state = egg_hatch_choose_hero;
    }
}

void popple_dash_turn(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if (obj->target->part->id == PART_ID_MARIO)
            sprite_set_action(obj, POPPLE_DASH_AIMS_AT_MARIO, 0, 0);
        else
            sprite_set_action(obj, POPPLE_DASH_AIMS_AT_LUIGI, 0, 0);
        obj->sprite->oam.flipX = 0;
        obj->timer = 60;
        obj->state = popple_dash_set_off;
    }
}

void popple_dash_set_off(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->sprite->oam.flipX = 1;
        play_sound(SE_ENEMY_SCURRY, -1);
        sprite_set_action(obj, POPPLE_DASHES_GRINNING, 0, 0);
        obj->work.drift.x = obj->baseX;
        obj->work.drift.y = obj->baseY;
        obj->work.drift.moved = 0;
        obj->targetX = obj->baseX - obj->target->posX;
        obj->targetY = obj->target->posY - obj->baseY;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = popple_dash_touch;
        obj->handlers[CONTACT_HAMMER] = popple_dash_hit_by_hammer;
        obj->state = popple_dash_run;
    }
}

void popple_blows_jump(struct Actor *obj)
{
    sprite_set_action(obj, POPPLE_HAMMER_JUMPS, 0, 0);
    obj->targetZ = obj->work.blows.left; /* the jump needs its place */
    obj->targetX = PIXELS(112);
    obj->targetY = PIXELS(104);
    ARC_FROM_POS(obj);
    START_ARC(obj, PIXELS(48), 0x280);
    obj->timer = 0;
    obj->state = popple_blows_land;
}

void popple_blows_land(struct Actor *obj)
{
    FLY_ARC(obj, PIXELS(48));
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, POPPLE_HAMMER_LIFTS, 0, 0);
        play_sound(SE_COMES_DOWN, -1);
        effect_spawn_at(EFFECT_POPPLE_LANDS, BASE_PX(obj), obj);
        obj->work.blows.left = obj->targetZ;
        obj->state = popple_blows_start;
    }
}

void popple_blows_hit(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, POPPLE_HAMMER_STRIKES, 0, 0);
        play_sound(SE_SWING, -1);
        effect_spawn_at(EFFECT_POPPLE_STRIKES, BASE_PX(obj), obj);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_POPPLE_HAMMER);
        obj->handlers[CONTACT_BODY] = popple_blows_touch;
        obj->handlers[CONTACT_HAMMER] = popple_blows_hit_by_hammer;
        obj->state = popple_blows_next;
    }
}

void popple_blows_next(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (--obj->work.blows.left <= 0)
        {
            sprite_set_action(obj, POPPLE_WALKS_HOME, 0, 0);
            obj->state = enemy_go_home_when_there;
        }
        else
        {
            sprite_set_action(obj, POPPLE_HAMMER_STEPS_BACK, 0, 0);
            WALK_TO(obj, PIXELS(112), PIXELS(104), obj->baseZ, 0x100);
            obj->state = popple_blows_stepped_back;
        }
    }
}

/* The thing keeps in targetZ what it is (enum BagItem), in targetY the height of its hops. */
void popple_throw_release(struct Actor *obj)
{
    struct Actor *launched;
    struct Actor *target;
    u32 kind;
    u8 way;
    s32 slot;
    u8 roll;
    s32 deltaX;
    s32 deltaY;
    s32 dist;
    s32 frames;
    s32 halfFrames;
    s32 arc;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_BAG_THROWS, 0, 0);
        play_sound(SE_ITEM_THROWN, -1);
        roll = mt19937_next() % 100;
        if (roll < 10)
            kind = BAG_MUSHROOM;
        else if (roll < 70)
            kind = BAG_COIN;
        else if (roll < 75)
            kind = BAG_POISON_MUSHROOM;
        else if (roll < 85)
            kind = BAG_BOB_OMB;
        else if (roll < 90)
            kind = BAG_FALSE_MUSHROOM;
        else
            kind = BAG_BOB_OMB_LOW;

        switch (kind)
        {
        case BAG_MUSHROOM:
            launched = actor_spawn(obj->part, SPRITE_ITEM, BASE_PX(obj), obj->sprite->oam.flipX, 1);
            break;
        case BAG_COIN:
            launched = actor_spawn(obj->part, SPRITE_COIN, BASE_PX(obj), obj->sprite->oam.flipX, 1);
            break;
        case BAG_POISON_MUSHROOM:
        case BAG_FALSE_MUSHROOM:
            launched =
                actor_spawn(obj->part, SPRITE_POISON_MUSHROOM, BASE_PX(obj), obj->sprite->oam.flipX, 1);
            break;
        case BAG_BOB_OMB:
        case BAG_BOB_OMB_LOW:
            launched = actor_spawn(obj->part, SPRITE_BAG_BOB_OMB, BASE_PX(obj), obj->sprite->oam.flipX, 1);
            break;
        }
        launched->drawGroup = obj->drawGroup;
        launched->drawDepth = obj->drawDepth;
        launched->showFlags.shadow = 1;

        if (kind < BAG_FALSE_MUSHROOM)
            way = mt19937_next() % 2;
        else
            way = mt19937_next() % 2 + THROW_LOW_MARIO;

        slot = SLOT_MARIO;
        target = &gWorld->slots[slot | way]->body;
        launched->targetX = target->part->homeX;
        launched->targetY = target->part->homeY;
        ARC_FROM_BASE(launched);
        deltaX = launched->targetX - PIXELS(launched->u.dx);
        deltaY = launched->targetY - PIXELS(launched->dy);
        dist = SQRT(deltaX * deltaX + deltaY * deltaY);

        switch (way)
        {
        case THROW_HIGH_MARIO:
            dist = dist * 2 / 3;
            deltaX = deltaX * 2 / 3;
            deltaY = deltaY * 2 / 3;
            break;
        case THROW_HIGH_LUIGI:
            dist = dist * 2 / 3;
            deltaX = deltaX * 2 / 3;
            deltaY = deltaY * 2 / 3;
            break;
        case THROW_LOW_MARIO:
            dist /= 3;
            deltaX /= 3;
            deltaY /= 3;
            break;
        default: /* THROW_LOW_LUIGI */
            dist /= 3;
            deltaX /= 3;
            deltaY /= 3;
            break;
        }

        frames = dist / 0x233;
        halfFrames = frames / 2;
        switch (way)
        {
        case THROW_HIGH_MARIO:
            arc = PIXELS(64) / (halfFrames * halfFrames);
            launched->targetY = PIXELS(64);
            break;
        case THROW_HIGH_LUIGI:
            arc = PIXELS(64) / (halfFrames * halfFrames);
            launched->targetY = PIXELS(64);
            break;
        case THROW_LOW_MARIO:
            arc = PIXELS(4) / (halfFrames * halfFrames);
            launched->targetY = PIXELS(4);
            break;
        default: /* THROW_LOW_LUIGI */
            arc = PIXELS(4) / (halfFrames * halfFrames);
            launched->targetY = PIXELS(4);
            break;
        }
        SET_ARC(launched, arc, frames, deltaX, deltaY);
        launched->timer = 0;
        launched->targetX = dist;
        launched->targetZ = kind;
        launched->state = popple_item_fly;
        launched->attack = obj->attack;
        launched->onEnd = actor_end_attack;
        launched->touchFlags.hitOnce = 1;
        launched->touchFlags.skipHurt = 0;
        contact_list_add_enemy(launched);
        launched->handlers[CONTACT_JUMP] = launched->handlers[CONTACT_BODY] = popple_item_touch;
        obj->state = popple_throw_recover;
    }
}

void popple_throw_next(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if (--obj->targetZ <= 0)
        {
            sprite_set_action(obj, POPPLE_BAG_DRAGS_HOME, 0, 0);
            WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x180);
            obj->state = popple_throw_home;
        }
        else
        {
            sprite_set_action(obj, POPPLE_BAG_SEARCHES, 0, 0);
            obj->state = popple_throw_release;
        }
    }
}

void popple_item_fly(struct Actor *obj)
{
    FLY_ARC_TO(obj, obj->targetY);
    if (TO_PIXELS(obj->posX) < -32)
    {
        actor_release(obj);
    }
    else if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        obj->posZ = 0;
        obj->timer = 0;
        obj->u.dx = TO_PIXELS(obj->baseX);
        obj->dy = TO_PIXELS(obj->baseY);
    }
}

s32 popple_item_touch(struct Actor *item, struct Actor *unit, s32 face)
{
    s32 itemKind = item->targetZ;
    s32 hp;

    switch (itemKind)
    {
    case BAG_MUSHROOM:
        hp = points_restored(unit->part->hp, unit->part->maxHp, 8);
        heal_popup_spawn(hp - unit->part->hp, TO_PIXELS(unit->baseX), TO_PIXELS(unit->baseY),
                         part_height(unit->part), 1);
        unit->part->hp = hp;
        effect_spawn_at(EFFECT_ITEM_HEALS, BASE_PX(unit), unit);
        break;
    case BAG_COIN:
        gWorld->coinGain = itemKind; /* 1 */
        effect_spawn_at(EFFECT_BAG_COIN, BASE_PX(unit), unit);
        play_sound(SE_COIN, -1);
        break;
    case BAG_POISON_MUSHROOM:
        status_try_poison_short(unit->part, 200);
        effect_spawn_at(EFFECT_ITEM_POISONS, BASE_PX(unit), unit);
        play_sound(SE_SEED, -1);
        break;
    default:
        enemy_attack_hit(item, unit, FACE_UNKNOWN);
        effect_spawn_at(EFFECT_BAG_BOB_OMB_BURSTS, BASE_PX(unit), unit);
        contact_list_remove(item);
        break;
    }
    actor_release(item);
    return -1;
}

void popple_throw_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        /* Nothing in this attack sets work.blows.hero: it is left over from an earlier one. */
        if (obj->work.blows.hero != 0)
            sprite_set_action(obj, POPPLE_BAG_GRINS, 0, 0);
        else
            sprite_set_action(obj, POPPLE_BAG_FUMES, 0, 0);
        obj->state = popple_throw_end;
    }
}

void popple_throw_recover(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_BAG_WAITS, 0, 0);
        obj->timer = 1;
        obj->state = popple_throw_next;
    }
}

s32 popple_blows_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = enemy_hit_by_hammer(obj, partner, face);

    if (missed != 0)
        return missed;
    sprite_set_action(obj, POPPLE_WALKS_HOME, 0, 0);
    WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x180);
    obj->state = popple_blows_end;
    return CONTACT_PARRIED;
}

s32 popple_blows_touch(struct Actor *obj, struct Actor *other, s32 face)
{
    play_sound(SE_HEAVY_BLOW, -1);
    enemy_attack_hit(obj, other, FACE_UNKNOWN);
    effect_spawn_at(EFFECT_POPPLE_HITS, BASE_PX(obj), obj);
    obj->state = popple_blows_next;
    return 0;
}

void popple_blows_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void popple_blows_stepped_back(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->work.blows.hero++;
        obj->state = popple_blows_run;
    }
}

/* The two heroes in turn. */
void popple_blows_run(struct Actor *obj)
{
    struct ActorPart *hero = gWorld->slots[SLOT_MARIO + (obj->work.blows.hero & 1)];

    WALK_TO(obj, hero->body.part->homeX + PIXELS(32), hero->body.part->homeY, obj->baseZ, 0x180);
    play_sound(SE_ENEMY_SCURRY, -1);
    obj->state = popple_blows_arrive;
}

void popple_blows_start(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_HAMMER_RUNS, 0, 0);
        obj->work.blows.hero = mt19937_next() & 1;
        gEffectFollower = NULL;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = popple_blows_hit_by_hammer;
        obj->state = popple_blows_run;
    }
}

s32 popple_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = enemy_hit_by_hammer(obj, partner, face);

    if (missed != 0)
        return missed;
    sound_stop_song(SE_ENEMY_SCURRY);
    WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x280);
    obj->state = popple_dash_home;
    return CONTACT_PARRIED;
}

s32 popple_dash_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    contact_list_remove(obj);
    obj->posX = obj->target->part->homeX;
    sprite_set_action(obj, POPPLE_SEARCHES_POCKETS, 0, 0);
    obj->timer = 2;
    obj->state = popple_dash_stop;
    return 0;
}

void popple_dash_stop(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, POPPLE_WALKS_AWAY, 0, 0);
        obj->state = NULL;
    }
}

void popple_dash_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_FUMES, 0, 0);
        obj->state = popple_dash_end;
    }
}

void popple_dash_run(struct Actor *obj)
{
    obj->work.drift.moved += 0x1CC;
    obj->posX = obj->work.drift.x - obj->work.drift.moved;
    obj->posY = obj->work.drift.y + (obj->targetY * obj->work.drift.moved) / obj->targetX;
    if (TO_PIXELS(obj->posX) <= -0x20)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        obj->posX = PIXELS(300);
        obj->posY = obj->part->homeY;
        obj->state = popple_dash_gone;
    }
}

u32 popple_throw(struct Actor *obj)
{
    obj->state = popple_throw_walk;
    return 1;
}

/* The argument is the number of blows (0: 5). */
u32 popple_blows(struct Actor *obj)
{
    if (obj->work.blows.left == 0)
        obj->work.blows.left = 5;
    obj->state = popple_blows_jump;
    return 1;
}

u32 popple_dash(struct Actor *obj)
{
    obj->state = popple_dash_walk;
    return 1;
}

void egg_hatch_choose_hero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        WALK_TO(obj, obj->target->part->homeX + PIXELS(48), obj->target->part->homeY, obj->baseZ, 0x280);
        obj->state = egg_hatch_run;
    }
}

s32 egg_roll_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    struct ActorPart *home;
    u32 missed = hammer_contact_check(obj, partner, face);

    if (missed != CONTACT_PARRIED)
        return missed;
    contact_list_remove(obj);
    obj->u.dx = TO_PIXELS(obj->posX);
    obj->dy = TO_PIXELS(obj->posY);
    obj->work.arc.dx = (home = obj->part)->homeX - PIXELS(obj->u.dx);
    obj->work.arc.dy = home->homeY - PIXELS(obj->dy);
    obj->targetZ += ANGLE_TO_SPIN(48);
    obj->state = egg_roll_back;
    return CONTACT_PARRIED;
}

s32 egg_roll_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = egg_roll_left;
    return 0;
}

u32 egg_hatch(struct Actor *obj)
{
    obj->state = egg_hatch_start;
    return 1;
}

/* It hops once if it aims at Luigi, twice for Mario. */
u32 egg_roll(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->targetZ = PIXELS(3);
    obj->state = egg_roll_hop;
    return 1;
}

void birdo_volley_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = birdo_volley_next;
}

void birdo_volley_turn_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = birdo_volley_turn;
}

void birdo_volley_next(struct Actor *obj)
{
    gBirdoVolleyStep++;
    if (gBirdoVolleyStep > 3 || gBirdoVolleyOrders[gBirdoVolleyRow * 6 + gBirdoVolleyStep] == 0xFF)
    {
        sprite_set_action(obj, BIRDO_TURNS, 0, 0);
        obj->state = NULL;
    }
    else
    {
        obj->state = birdo_volley_begin_turn;
    }
}

void birdo_volley_begin_turn(struct Actor *obj)
{
    obj->work.sequence.frame = 0;
    obj->work.sequence.loops = 0;
    obj->work.sequence.row = gBirdoVolleyOrders[gBirdoVolleyStep + gBirdoVolleyRow * 6] + VOLLEY_AT_MARIO;
    obj->state = birdo_volley_turn;
    play_sound(SE_APPARITION, -1);
}

void birdo_volley_show_next(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        actor_release(obj->child);
        gBirdoVolleyStep++;
        if (gBirdoVolleyStep > 3 || gBirdoVolleyOrders[gBirdoVolleyRow * 6 + gBirdoVolleyStep] == 0xFF)
        {
            gBirdoVolleyStep = 0;
            obj->state = birdo_volley_begin_turn;
        }
        else
        {
            obj->state = birdo_volley_show_hero;
        }
    }
}

void birdo_inhale_swallow(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BIRDO_TAKES_BREATH, 0, 0);
        obj->state = birdo_inhale_spit_out;
    }
}

void birdo_egg_landed(struct Actor *obj)
{
    if (--obj->timer <= 0)
        actor_release(obj);
}

void birdo_lay_egg_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BIRDO_STANDS, 0, 0);
        obj->state = NULL;
    }
}

/* The argument is the row of the table with the orders. */
u32 birdo_volley(struct Actor *obj)
{
    gBirdoVolleyRow = obj->work.sequence.row;
    gBirdoVolleyStep = 0;
    obj->state = birdo_volley_show_hero;
    return 1;
}

u32 birdo_inhale(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.target.hero, obj);
    obj->state = birdo_inhale_approach;
    return 1;
}

/* The arguments: where the egg lands, in pixels (both 0: somewhere on the right). */
u32 birdo_lay_egg(struct Actor *obj)
{
    if (obj->work.place.x == 0 && obj->work.place.y == 0)
    {
        obj->work.place.x = ((mt19937_next() & 3) << 4) + 0x60;
        obj->work.place.y = ((mt19937_next() & 3) << 4) + 0x60;
    }
    obj->work.place.x <<= 8;
    obj->work.place.y <<= 8;
    obj->state = birdo_lay_egg_start;
    return 1;
}

void popple_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_BAG_KNOCKS_AWAY, 0, 0);
        effect_spawn_at(EFFECT_POPPLE_BAG_FLIES_OFF, BASE_PX(obj), obj);
        obj->state = popple_throw_stand_up;
    }
}

void popple_throw_walk(struct Actor *obj)
{
    sprite_set_action(obj, POPPLE_FETCHES_BAG, 0, 0);
    WALK_TO(obj, PIXELS(280), obj->baseY, obj->baseZ, 0x199);
    obj->state = popple_throw_walk_on;
    play_sound(SE_ENEMY_SCURRY, -1);
}

void popple_blows_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        sprite_set_action(obj, POPPLE_HAMMER_RAISES, 0, 0);
        obj->state = popple_blows_wind_up;
    }
}

void popple_dash_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void popple_dash_gone(struct Actor *obj)
{
    obj->state = NULL;
}

void popple_dash_walk(struct Actor *obj)
{
    sprite_set_action(obj, POPPLE_WALKS_AWAY, 0, 0);
    WALK_TO(obj, PIXELS(120), PIXELS(104), obj->baseZ, 0x100);
    obj->state = popple_dash_arrive;
    play_sound(SE_ENEMY_SCURRY, -1);
}

void egg_hatch_run(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = egg_hatch_touch;
        obj->handlers[CONTACT_JUMP] = egg_hatch_hit_by_jump;
        WALK_TO(obj, -PIXELS(32), obj->target->part->homeY, obj->baseZ, 0x280);
        obj->state = egg_hatch_gone;
    }
}

void egg_hatch_start(struct Actor *obj)
{
    sprite_set_action(obj, EGG_BREAKS, 0, 0);
    play_sound(SE_SWALLOW, -1);
    obj->state = egg_hatch_jump_out;
}

void egg_roll_hop(struct Actor *obj)
{
    obj->posZ += obj->targetZ;
    obj->targetZ -= 0x80;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        obj->work.aim.hero--;
        if (obj->work.aim.hero == 0)
            obj->targetZ = PIXELS(3);
        else
            obj->state = egg_roll_start;
    }
}

void birdo_inhale_spit_out(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BIRDO_SPITS, 0, 0);
        play_sound(SE_ENEMY_SHOOT, -1);
        effect_spawn_at(EFFECT_BIRDO_SHOOTS, BASE_PX(obj), obj);
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
        sprite_show(obj->target->sprite);
        obj->target->state = enemy_go_home_when_there;
        obj->state = birdo_inhale_end;
    }
}

void birdo_inhale_approach(struct Actor *obj)
{
    sprite_set_action(obj, BIRDO_WALKS, 0, 0);
    WALK_TO(obj, obj->target->part->homeX + PIXELS(80), obj->target->part->homeY, obj->baseZ, 0x180);
    play_sound(SE_ENEMY_WALK, -1);
    obj->state = birdo_inhale_start;
}

void birdo_lay_egg_start(struct Actor *obj)
{
    sprite_set_action(obj, BIRDO_TAKES_BREATH, 0, 0);
    obj->state = birdo_lay_egg_spit;
}

void popple_throw_stand_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void popple_throw_walk_on(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_BAG_DRAGS, 0, 0);
        WALK_TO(obj, PIXELS(168), PIXELS(104), obj->baseZ, 0x199);
        obj->state = popple_throw_start;
    }
}

void popple_blows_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_HAMMER_WINDS_UP, 0, 0);
        obj->timer = 5;
        obj->state = popple_blows_hit;
    }
}

void popple_dash_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        sprite_set_action(obj, POPPLE_STANDS_TURNED_AWAY, 0, 0);
        obj->timer = 4;
        obj->state = popple_dash_turn;
    }
}

s32 egg_hatch_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = jump_contact_check(obj, partner, face);

    if (missed != CONTACT_PARRIED)
        return missed;
    sound_stop_song(SE_DIVE);
    sprite_set_action(obj, EGG_BOB_OMB_BURSTS, SPRITE_EGG_BOB_OMB, 0);
    obj->motionLeft = missed;
    obj->state = egg_hatch_explode;
    play_sound(SE_BUMP, -1);
    return CONTACT_PARRIED;
}

s32 egg_hatch_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_DIVE);
    sprite_set_action(obj, EGG_BOB_OMB_BURSTS, SPRITE_EGG_BOB_OMB, 0);
    obj->motionLeft = 0;
    obj->state = egg_hatch_explode;
    play_sound(SE_BUMP, -1);
    return 0;
}

void egg_hatch_gone(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_DIVE);
        contact_list_remove(obj);
        part_release(obj->part);
        part_leave_ring(obj->part);
    }
}

void egg_hatch_jump_out(struct Actor *obj)
{
    effect_spawn_at(EFFECT_EGG_BREAKS, BASE_PX(obj), obj);
    sprite_set_action(obj, EGG_BOB_OMB_JUMPS_OUT, SPRITE_EGG_BOB_OMB, 0);
    obj->work.fall.speed = 0x300;
    obj->work.fall.gravity = 0x33;
    obj->state = egg_hatch_land;
}

void birdo_inhale_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BIRDO_WALKS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
        obj->target->state = NULL;
    }
}

void birdo_inhale_start(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_WALK);
        play_sound(SE_BIRDO_INHALE, -1);
        sprite_set_action(obj, BIRDO_INHALES, 0, 0);
        obj->timer = 10;
        obj->work.target.count = 10;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = birdo_inhale_catch;
        obj->handlers[CONTACT_HAMMER] = birdo_inhale_hit_by_hammer;
        obj->state = birdo_inhale_pull;
    }
}

void popple_throw_start(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        obj->targetZ = 20; /* throws */
        sprite_set_action(obj, POPPLE_BAG_SEARCHES, 0, 0);
        obj->state = popple_throw_release;
    }
}

void egg_hatch_explode(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        effect_spawn_at(EFFECT_EGG_BOB_OMB_BURSTS, BASE_PX(obj), obj);
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
        obj->timer = 5;
        obj->state = egg_hatch_explode_end;
    }
}

s32 birdo_inhale_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = enemy_hit_by_hammer(obj, partner, face);

    if (missed != 0)
        return missed;
    sound_stop_song(SE_BIRDO_INHALE);
    sprite_set_action(obj, BIRDO_IS_HIT, 0, 0);
    obj->targetX = 60; /* a wait, probably: birdo_inhale_hit_wait counts timer */
    obj->state = birdo_inhale_hit_wait;
    obj->target->state = enemy_go_home_when_there;
    return CONTACT_PARRIED;
}

s32 birdo_inhale_catch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_BIRDO_INHALE);
    if (obj->target->onEnd != NULL)
        obj->target->onEnd(obj->target);
    obj->target->state = hero_inhaled_wait;
    sprite_hide(obj->target->sprite);
    obj->state = birdo_inhale_pull;
    return 0;
}

void birdo_inhale_hit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, BIRDO_WALKS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* State of the hero in Birdo's mouth. */
void hero_inhaled_wait(struct Actor *obj)
{
}

void egg_hatch_explode_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        part_release(obj->part);
        part_leave_ring(obj->part);
    }
}
