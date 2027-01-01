/* Attacks of Popple: he steals, rushes at a hero, throws things or uses an item. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/bros/hero_moves.h"
#include "battle/damage.h"
#include "battle/enemies/popple.h"
#include "battle/enemies/unpacking.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "menu/gear.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum PoppleSound
{
    SE_POPPLE_SEARCHES = 0x126 /* goes through the hero's pockets, until it is stopped */
};

#define ITEM_COUNT_UNUSABLE 0xFF /* the count of an item that can't be used */

/* What Popple stole, in his enemyState */
#define STOLEN_ITEM 0x80 /* | the item */

#define STOLEN_ITEM_MASK 0x7F
#define STOLEN_NOTHING   0xFF

static void popple_steal_show_loot(Actor *obj);
static void popple_steal_walk_home(Actor *obj);
static s32 popple_steal_touch(Actor *obj, Actor *hit, s32 face);
static void popple_steal_wait(Actor *obj);
static void popple_use_item_take(Actor *obj);
static void popple_use_item_wind_up(Actor *obj);
static void popple_use_item_swing(Actor *obj);
static void popple_use_item_toss(Actor *obj);
static void popple_use_item_end(Actor *obj);

static void actor_toss_used_item(Actor *obj);
static void used_item_fly(Actor *item);
static void popple_throw_item_take(Actor *obj);
static void popple_throw_item_wind_up(Actor *obj);
static void popple_throw_item_swing(Actor *obj);
static void popple_steal_wind_up(Actor *obj);
static s32 popple_steal_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void popple_steal_dash_end(Actor *obj);
static void popple_steal_end(Actor *obj);

static void hero_robbed_sink(Actor *obj);
static void popple_throw_item_end(Actor *obj);
static void thrown_item_start(Actor *obj);
static void thrown_item_fly(Actor *obj);
static s32 thrown_item_caught(Actor *obj, Actor *partner, s32 face);
static void thrown_item_remove(Actor *obj);

static void popple_rush_wait(Actor *obj);
static void popple_rush_walk_up(Actor *obj);
static void popple_rush_wind_up(Actor *obj);
static void popple_rush_dash(Actor *obj);
static void popple_rush_step_back(Actor *obj);
static s32 popple_rush_touch(Actor *obj, Actor *partner, s32 face);
static s32 popple_rush_hit_by_jump(Actor *obj, Actor *partner, s32 face);
static void popple_rush_end(Actor *obj);

/* A place at that distance from the middle between the bros, or from the only one who is there */
static inline void aim_off_bros(Actor *obj, s32 dx, s32 dy, s32 dz)
{
    ActorPart *mario;
    ActorPart *luigi;

    if (obj->target->part->id == PART_ID_MARIO)
    {
        mario = obj->target->part;
        luigi = obj->target->part + 1;
    }
    else
    {
        mario = obj->target->part - 1;
        luigi = obj->target->part;
    }

    if (mario->id != 0)
    {
        if (luigi->id != 0)
        {
            obj->targetX = (mario->homeX + luigi->homeX) / 2;
            obj->targetY = (mario->homeY + luigi->homeY) / 2;
        }
        else
        {
            obj->targetX = mario->homeX;
            obj->targetY = mario->homeY;
        }
    }
    else
    {
        obj->targetX = luigi->homeX;
        obj->targetY = luigi->homeY;
    }

    obj->targetZ = obj->target->part->homeZ;
    obj->targetX += dx;
    obj->targetY += dy;
    obj->targetZ += dz;
}

/* ==========================================================================
 * Popple steals an item from a hero
 * ========================================================================== */

/* Popple walks up to the bros. */
static void popple_steal_walk_up(Actor *obj)
{
    aim_off_bros(obj, 64 * ONE_PIXEL, 0, 0);
    obj->arrived = 1;
    obj->motionSpeed = obj->work[ARG_SPEED] * ONE_PIXEL;
    obj->motionStart = 0;
    start_motion(obj);

    play_sound(SE_ENEMY_SCURRY, -1);
    sprite_set_action(obj, POPPLE_WALKS, SAME_SPRITE, 0);
    obj->state = popple_steal_wind_up;
}

/* Runs through that hero. */
static void popple_steal_dash(Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = popple_steal_touch;
        obj->handlers[CONTACT_HAMMER] = popple_steal_hit_by_hammer;

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x199;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, POPPLE_DASHES, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_SCURRY, -1);
        obj->state = popple_steal_dash_end;
    }
}

/* Goes back a few steps. The picture of what he stole is loaded meanwhile. */
static void popple_steal_step_back(Actor *obj)
{
    if (--obj->timer < 0)
    {
        sound_stop_song(SE_POPPLE_SEARCHES);
        obj->target->state = NULL;
        aim_off_bros(obj, 64 * ONE_PIXEL, 0, 0);
        obj->arrived = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, POPPLE_WALKS, SAME_SPRITE, 0);
        obj->sprite->flipX ^= 1;
        obj->state = popple_steal_show_loot;

        u32 held = obj->part->enemyState;
        if ((held & STOLEN_ITEM) && held != STOLEN_NOTHING)
        {
            /* Loads the picture of the item Popple holds; its id goes to args.spawnId. */
            held &= STOLEN_ITEM_MASK;
            obj->work[ARG_SPAWN_ID] =
                (gItemTable[obj->part->enemyState & STOLEN_ITEM_MASK].icon & 7) + SPRITE_ITEM;
            load_sprite_tiles(obj->work[ARG_SPAWN_ID]);
        }
    }
}

/* Holds up the item he stole, if he got one. */
static void popple_steal_show_loot(Actor *obj)
{
    if (is_unpacking())
        return;
    if (obj->motionLeft != 0)
        return;

    if (obj->part->enemyState == STOLEN_NOTHING)
    {
        obj->part->enemyState = obj->motionLeft; /* 0: he holds nothing any more */
        sprite_set_action(obj, POPPLE_FINDS_NOTHING, SAME_SPRITE, 0);
    }
    else
    {
        Actor *itemSprite;

        sprite_set_action(obj, POPPLE_SHOWS_LOOT, SAME_SPRITE, 0);
        play_sound(SE_COMES_DOWN, -1);
        itemSprite =
            actor_spawn(obj->part, obj->work[ARG_SPAWN_ID], obj->baseX / ONE_PIXEL + 2,
                        obj->baseY / ONE_PIXEL + 1, obj->baseZ / ONE_PIXEL + 39, obj->sprite->flipX, 1);
        obj->child = itemSprite;

        itemSprite->noShadow = 1;
        itemSprite->target = obj->target;
        itemSprite->drawGroup = -1;
        sprite_set_action(itemSprite, ONLY_ACTION, SAME_SPRITE, 0);
    }

    obj->timer = 48;
    obj->state = popple_steal_walk_home;
}

/* Puts the item away and walks home. */
static void popple_steal_walk_home(Actor *obj)
{
    if (--obj->timer < 0)
    {
        if (obj->child != NULL)
        {
            actor_release(obj->child);
            obj->child = NULL;
        }

        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, POPPLE_WALKS, SAME_SPRITE, 0);
        obj->state = popple_steal_end;
    }
}

/* Steals a mushroom, super mushroom or ultra mushroom from the bros, whichever they have, with the odds
 * 70 : 25 : 5. He keeps it in enemyState: STOLEN_ITEM | item, or STOLEN_NOTHING when they have none. */
static s32 popple_steal_touch(Actor *obj, Actor *hit, s32 face)
{
    s32 item = -1;
    u32 totalWeight = 0;
    u8 count = gParty->items[ITEM_MUSHROOM];

    /* a mushroom counts only when the bros have one */
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight = 70;
        if (rand_below(totalWeight, mt19937_next()) < 70)
            item = ITEM_MUSHROOM;
    }

    /* a super mushroom can win over a mushroom, if they have one */
    count = gParty->items[ITEM_SUPER_MUSHROOM];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight += 25;
        if (rand_below(totalWeight, mt19937_next()) < 25)
            item = ITEM_SUPER_MUSHROOM;
    }

    count = gParty->items[ITEM_ULTRA_MUSHROOM];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight += 5;
        if (rand_below(totalWeight, mt19937_next()) < 5)
            item = ITEM_ULTRA_MUSHROOM;
    }

    /* if an item was picked, one of that item is taken from the bros */
    if (item != -1)
    {
        battle_change_item_count(item, -1);
        obj->part->enemyState = item | STOLEN_ITEM;
    }
    else
    {
        obj->part->enemyState = STOLEN_NOTHING;
    }

    if (obj->target->onEnd != NULL)
        obj->target->onEnd(obj->target);

    hit->state = hero_robbed_sink;
    return 1;
}

/* One of his four attacks at random. */
s32 popple_random_attack(Actor *obj)
{
    u32 pick = rand_below(4, mt19937_next());

    switch (pick)
    {
    case 0:
        obj->state = popple_steal_wait;
        break;
    case 1:
        obj->state = popple_use_item_take;
        break;
    case 2:
        obj->state = popple_throw_item_take;
        break;
    case 3:
        obj->state = popple_rush_wait;
        break;
    }

    return 1;
}

/* Popple steals an item. */
bool popple_steal(Actor *obj)
{
    obj->state = popple_steal_wait;
    return true;
}

/* Waits until nothing else is going on in the battle. */
static void popple_steal_wait(Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = popple_steal_walk_up;
}

/* Popple uses the item he stole on himself or his partner. */
bool popple_use_item(Actor *obj)
{
    obj->state = popple_use_item_take;
    return true;
}

/* ==========================================================================
 * Popple uses the item he stole
 * ========================================================================== */

/* Without an item he does nothing. */
static void popple_use_item_take(Actor *obj)
{
    u32 held = obj->part->enemyState;

    if (!(held & STOLEN_ITEM) || held == STOLEN_NOTHING)
    {
        obj->state = NULL;
    }
    else
    {
        held &= STOLEN_ITEM_MASK;
        gWorld->item = held;
        gWorld->usedItem = &gItemTable[held];
        load_item_sprites(held);
        obj->motionSpeed = 0x100;
        obj->state = popple_use_item_wind_up;
    }
}

static void popple_use_item_wind_up(Actor *obj)
{
    sprite_set_action(obj, POPPLE_REACHES_BACK, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = popple_use_item_swing;
}

static void popple_use_item_swing(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, POPPLE_SWINGS_ARM, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(SE_ITEM_THROWN, -1);
        obj->state = popple_use_item_toss;
    }
}

static void popple_use_item_toss(Actor *obj)
{
    if (obj->sprite->animDone && is_unpacking() == 0)
    {
        actor_toss_used_item(obj);
        obj->attack = NULL;
        sprite_set_action(obj, POPPLE_HAS_THROWN, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = popple_use_item_end;
    }
}

static void popple_use_item_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, POPPLE_STANDS, SAME_SPRITE, 0);
        actor_end_attack(obj);
    }
}

/* Tosses the item in use to the actor it is meant for. */
static void actor_toss_used_item(Actor *obj)
{
    World *world = gWorld;
    Actor *receiver = obj->target;
    Actor *itemObj = actor_spawn_child(obj, SPRITE_ITEM + world->usedItem->icon, NULL);

    itemObj->baseZ += obj->ofsZ * ONE_PIXEL;
    itemObj->pos.x = itemObj->baseX;
    itemObj->pos.y = itemObj->baseY;
    itemObj->pos.z = itemObj->baseZ;
    itemObj->shadow = 1;
    itemObj->target = obj->target;
    itemObj->motionSpeed = obj->motionSpeed;

    if (IN_PLAY(itemObj))
    {
        path_set_end(itemObj, receiver->aim_x(), receiver->aim_y(), receiver->aim_z(), -1);
        itemObj->jump_over(receiver, 40);
        path_set_jump_speed(itemObj, 0x480);
    }

    itemObj->state = used_item_fly;
}

/* The item in use lands on its target and does its work. */
static void used_item_fly(Actor *item)
{
    World *world = gWorld; /* not used */
    Actor *target = item->target;
    s32 points;

    /* the item flies along its way */
    path_step(item);

    if (item->arrived)
    {
        /* the item lands: its effect shows on the target */
        effect_spawn_at(gItemEffects[gWorld->item], target->pos.x / ONE_PIXEL, target->pos.y / ONE_PIXEL + 2,
                        target->pos.z / ONE_PIXEL - 2, target);

        /* what the item does depends on its kind */
        switch (gWorld->usedItem->kind)
        {
        /* heals HP, and a number pops up over the target */
        case ITEM_KIND_HEAL_HP:
            points = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->hp, target->baseX / ONE_PIXEL, target->baseY / ONE_PIXEL,
                             target->ofsZ, 1);
            target->part->hp = points;
            break;

        /* a cure ends the bad statuses */
        case ITEM_KIND_CURE:
            status_end_poison(target->part);
            status_end_down(target->part);
            status_end_weight(target->part);
            status_end_pow_down(target->part);
            status_end_def_down(target->part);
            status_end_speed_down(target->part);
            status_end_sealed(target->part);
            break;

        /* restores BP */
        case ITEM_KIND_HEAL_BP:
            points = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->bp, target->baseX / ONE_PIXEL, target->baseY / ONE_PIXEL,
                             target->ofsZ, 1);
            target->part->bp = points;
            break;

        case ITEM_KIND_HEAL_HP_BP:
            points = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->bp, target->baseX / ONE_PIXEL - 12,
                             target->baseY / ONE_PIXEL - 4, target->ofsZ, 1);
            target->part->bp = points;

            points = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->hp, target->baseX / ONE_PIXEL + 12,
                             target->baseY / ONE_PIXEL + 4, target->ofsZ, 1);
            target->part->hp = points;
            break;

        /* pepper: the target's POW goes up for a while */
        case ITEM_KIND_BATTLE_POW:
            effect_spawn_at(EFFECT_PEPPER, target->pos.x / ONE_PIXEL, target->pos.y / ONE_PIXEL + 2,
                            target->pos.z / ONE_PIXEL - 2, target);
            status_change_pow(target->part, gWorld->usedItem->amount + 0x100, 200);
            status_try_heavy(target->part, 200);
            break;

        /* the target's DEF goes up for a while */
        case ITEM_KIND_BATTLE_DEF:
            effect_spawn_at(EFFECT_PEPPER, target->pos.x / ONE_PIXEL, target->pos.y / ONE_PIXEL + 2,
                            target->pos.z / ONE_PIXEL - 2, target);
            status_change_def(target->part, gWorld->usedItem->amount + 0x100, 200);
            status_try_light(target->part, 200);
            break;

        default:
            actor_release(item);
            break;
        }

        actor_release(item);
    }
}

/* ==========================================================================
 * Popple throws the item at a hero
 * ========================================================================== */

/* The item flies from behind his head. If a hero catches it, the bros have it back. */
static void popple_throw_item_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *data = obj->part;

        /* only if he has stolen an item does he throw one */
        if (data->enemyState & STOLEN_ITEM)
        {
            Actor *item;

            item =
                actor_spawn(data, obj->work[ARG_SPAWN_ID], obj->baseX / ONE_PIXEL - 20,
                            obj->baseY / ONE_PIXEL - 1, obj->baseZ / ONE_PIXEL + 20, obj->sprite->flipX, 1);
            obj->child = item;

            item->shadow = 0;
            item->hitOnce = obj->hitOnce;
            item->skipHurt = obj->skipHurt;

            item->state = thrown_item_start;
            item->onEnd = actor_end_attack;
            item->attack = obj->attack;
            item->target = obj->target;
            contact_list_add_enemy(item);
            item->handlers[CONTACT_BODY] = thrown_item_caught;

            /* the item takes over the settings of its flight from Popple */
            item->work[ARG_DELAY] = obj->work[ARG_DELAY];
            item->work[ARG_SPEED] = obj->work[ARG_SPEED];
            item->work[ARG_X] = obj->work[ARG_X];
            item->work[ARG_SPAWN_ID] = obj->work[ARG_SPAWN_ID];
            item->drawGroup = -1;
            sprite_set_action(item, ONLY_ACTION, SAME_SPRITE, 0);
        }

        /* his attack is over; he holds the pose after the throw */
        obj->attack = NULL;
        sprite_set_action(obj, POPPLE_HAS_THROWN, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_end;
    }
}

/* Popple throws the item he stole at a hero. */
bool popple_throw_item(Actor *obj)
{
    obj->state = popple_throw_item_take;
    return true;
}

/* Without an item he does nothing. */
static void popple_throw_item_take(Actor *obj)
{
    u32 held = obj->part->enemyState;

    if (!(held & STOLEN_ITEM) || held == STOLEN_NOTHING)
    {
        obj->state = NULL;
    }
    else
    {
        /* Loads the picture of the item Popple holds; its id goes to args.spawnId. */
        held &= STOLEN_ITEM_MASK;
        obj->work[ARG_SPAWN_ID] =
            (gItemTable[obj->part->enemyState & STOLEN_ITEM_MASK].icon & 7) + SPRITE_ITEM;
        load_sprite_tiles(obj->work[ARG_SPAWN_ID]);
        obj->state = popple_throw_item_wind_up;
    }
}

static void popple_throw_item_wind_up(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, POPPLE_REACHES_BACK, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_swing;
    }
}

static void popple_throw_item_swing(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, POPPLE_SWINGS_ARM, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_release;
    }
}

/* Popple runs into a hero. */
bool popple_rush(Actor *obj)
{
    obj->state = popple_rush_wait;
    return true;
}

/* Turns to the hero he has chosen and waits. */
static void popple_steal_wind_up(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(
            obj, obj->target->part->id != PART_ID_MARIO ? POPPLE_AIMS_AT_LUIGI : POPPLE_AIMS_AT_MARIO,
            SAME_SPRITE, 0);
        sound_stop_song(SE_ENEMY_SCURRY);
        obj->timer = obj->work[ARG_DELAY];
        obj->state = popple_steal_dash;
    }
}

static s32 popple_steal_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_SCURRY);
    return enemy_hit_by_hammer(obj, partner, face);
}

static void popple_steal_dash_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_SEARCHES_POCKETS, SAME_SPRITE, 0);
        play_sound(SE_POPPLE_SEARCHES, -1);
        obj->timer = 48;
        obj->state = popple_steal_step_back;
    }
}

static void popple_steal_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_STANDS, SAME_SPRITE, 0);
        obj->sprite->flipX ^= 1;
        actor_end_attack(obj);
    }
}

/* The robbed hero sinks back to the ground. */
static void hero_robbed_sink(Actor *obj)
{
    if (obj->pos.z > 2 * ONE_PIXEL)
        obj->pos.z -= 2 * ONE_PIXEL;
    else
        obj->pos.z = 0;
}

static void popple_throw_item_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, POPPLE_STANDS, SAME_SPRITE, 0);
        actor_end_attack(obj);
    }
}

/* ==========================================================================
 * The thrown item in the air
 * ========================================================================== */

static void thrown_item_start(Actor *obj)
{
    obj->ground = obj->target->part->homeZ;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->target->part->homeX - obj->baseX,
                                obj->target->part->homeY - obj->baseY, obj->ground - obj->baseZ,
                                40 * ONE_PIXEL, 0x7CC, 0xFD, NULL);
    obj->state = thrown_item_fly;
}

/* The item flies on in an arc, slowed down by the air, until it hits the ground. */
static void thrown_item_fly(Actor *obj)
{
    obj->dx = (obj->dx * 253) / 256;
    obj->dy = (obj->dy * 253) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        actor_release(obj);
    }
}

/* A hero got hold of the item: back into the bros' bag. */
static s32 thrown_item_caught(Actor *obj, Actor *partner, s32 face)
{
    obj->state = thrown_item_remove;

    if (obj->part->enemyState & STOLEN_ITEM)
    {
        battle_change_item_count(obj->part->enemyState & STOLEN_ITEM_MASK, 1);
        obj->part->enemyState = 0;
    }

    return 1;
}

static void thrown_item_remove(Actor *obj)
{
    actor_release(obj);
}

static void popple_rush_wait(Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = popple_rush_walk_up;
}

/* Walks up to the bros. */
static void popple_rush_walk_up(Actor *obj)
{
    aim_off_bros(obj, 64 * ONE_PIXEL, 0, 0);
    obj->arrived = 1;
    obj->motionSpeed = obj->work[ARG_SPEED] * ONE_PIXEL;
    obj->motionStart = 0;
    start_motion(obj);

    play_sound(SE_ENEMY_SCURRY, -1);
    sprite_set_action(obj, POPPLE_RUSH_WALKS, SAME_SPRITE, 0);
    obj->state = popple_rush_wind_up;
}

/* Turns to the hero he has chosen. */
static void popple_rush_wind_up(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        sprite_set_action(obj,
                          obj->target->part->id != PART_ID_MARIO ? POPPLE_RUSH_AIMS_AT_LUIGI
                                                                 : POPPLE_RUSH_AIMS_AT_MARIO,
                          SAME_SPRITE, 0);
        obj->timer = obj->work[ARG_DELAY];
        obj->state = popple_rush_dash;
    }
}

static void popple_rush_dash(Actor *obj)
{
    if (--obj->timer < 0)
    {
        play_sound(SE_ENEMY_ROLL, -1);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = popple_rush_touch;
        obj->handlers[CONTACT_JUMP] = popple_rush_hit_by_jump;

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, POPPLE_RUSHES, SAME_SPRITE, 0);
        obj->timer = 48;
        obj->state = popple_rush_step_back;
    }
}

/* Goes back a few steps after he hit or missed. */
static void popple_rush_step_back(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (--obj->timer < 0)
        {
            sound_stop_song(SE_ENEMY_ROLL);
            contact_list_remove(obj);
            aim_off_bros(obj, 64 * ONE_PIXEL, 0, 0);

            obj->arrived = 1;
            obj->motionSpeed = 0x200;
            obj->motionStart = 0;
            start_motion(obj);
            sprite_set_action(obj, POPPLE_RUSH_WALKS, SAME_SPRITE, 0);
            obj->state = popple_rush_end;
        }
    }
}

static s32 popple_rush_touch(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_ROLL);
    return enemy_attack_hit(obj, partner, face);
}

static s32 popple_rush_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_ROLL);
    return enemy_hit_by_jump(obj, partner, face);
}

static void popple_rush_end(Actor *obj)
{
    if (obj->motionLeft == 0)
        obj->state = enemy_go_home_when_there;
}
