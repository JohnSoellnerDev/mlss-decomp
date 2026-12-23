/* Attacks of Popple: he steals, rushes at a hero, throws things or uses an item. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/popple.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "menu/gear.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/items.h"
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
#define STOLEN_NOTHING 0xFF

/* Loads the picture of the item Popple holds; its id goes to args.spawnId. The byte is read once more here
 * (vu8), although the callers have just looked at it. */
#define LOAD_STOLEN_ITEM_SPRITE(obj)                                                             \
    {                                                                                            \
        u32 itemMask = STOLEN_ITEM_MASK;                                                         \
        s32 *spawnId = &obj->work.args.spawnId;                                                  \
        s32 id = (gItemTable[itemMask & *(vu8 *)&obj->part->enemyState].icon & 7) + SPRITE_ITEM; \
                                                                                                 \
        *spawnId = id;                                                                           \
        load_sprite_tiles(id);                                                                   \
    }

/* Aims (dx, dy, dz) off the bros: from the point between them, or from the one that is still up. */
static inline void aim_off_bros(struct Actor *obj, s32 dx, s32 dy, s32 dz)
{
    struct ActorPart *part = obj->target->part;
    struct ActorPart *mario;
    struct ActorPart *luigi;

    if (part->id == PART_ID_MARIO)
    {
        mario = part;
        luigi = part + 1;
    }
    else
    {
        mario = part - 1;
        luigi = part;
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

/* Popple walks up to the bros. */
void popple_steal_walk_up(struct Actor *obj)
{
    aim_off_bros(obj, PIXELS(64), 0, 0);
    obj->flags.absTarget = 1;
    obj->motionSpeed = PIXELS(obj->work.args.speed);
    obj->motionStart = 0;
    start_motion(obj);
    play_sound(SE_ENEMY_SCURRY, -1);
    sprite_set_action(obj, POPPLE_WALKS, 0, 0);
    obj->state = popple_steal_wind_up;
}

/* Runs through that hero. */
void popple_steal_dash(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = popple_steal_touch;
        obj->handlers[CONTACT_HAMMER] = popple_steal_hit_by_hammer;
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->flags.absTarget = 1;
        obj->motionSpeed = 0x199;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, POPPLE_DASHES, 0, 0);
        play_sound(SE_ENEMY_SCURRY, -1);
        obj->state = popple_steal_dash_end;
    }
}

/* Goes back a few steps. The picture of what he stole is loaded meanwhile. */
void popple_steal_step_back(struct Actor *obj)
{
    u32 code;

    if (--obj->timer < 0)
    {
        sound_stop_song(SE_POPPLE_SEARCHES);
        obj->target->state = NULL;
        aim_off_bros(obj, PIXELS(64), 0, 0);
        obj->flags.absTarget = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, POPPLE_WALKS, 0, 0);
        sprite_toggle_flip_x(obj->sprite);
        obj->state = popple_steal_show_loot;
        code = obj->part->enemyState;
        if ((code & STOLEN_ITEM) && code != STOLEN_NOTHING)
        {
            LOAD_STOLEN_ITEM_SPRITE(obj);
        }
    }
}

/* Holds up the item he stole, if he got one. */
void popple_steal_show_loot(struct Actor *obj)
{
    struct Actor *itemSprite;

    if (is_unpacking())
        return;
    if (obj->motionLeft != 0)
        return;
    if (obj->part->enemyState == STOLEN_NOTHING)
    {
        obj->part->enemyState = obj->motionLeft; /* 0: he holds nothing any more */
        sprite_set_action(obj, POPPLE_FINDS_NOTHING, 0, 0);
    }
    else
    {
        sprite_set_action(obj, POPPLE_SHOWS_LOOT, 0, 0);
        play_sound(SE_COMES_DOWN, -1);
        itemSprite =
            actor_spawn(obj->part, (u16)obj->work.args.spawnId, TO_PIXELS(obj->baseX) + 2,
                        TO_PIXELS(obj->baseY) + 1, TO_PIXELS(obj->baseZ) + 0x27, obj->sprite->oam.flipX, 1);
        obj->child = itemSprite;
        itemSprite->flags.noShadow = 1;
        itemSprite->target = obj->target;
        itemSprite->drawGroup = 0xFF;
        sprite_set_action(itemSprite, ONLY_ACTION, 0, 0);
    }
    obj->timer = 0x30;
    obj->state = popple_steal_walk_home;
}

/* Puts the item away and walks home. */
void popple_steal_walk_home(struct Actor *obj)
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
        obj->flags.absTarget = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, POPPLE_WALKS, 0, 0);
        obj->state = popple_steal_end;
    }
}

/* Steals a mushroom, super mushroom or ultra mushroom from the bros, whichever they have, with the odds
 * 70 : 25 : 5. He keeps it in enemyState: STOLEN_ITEM | item, or STOLEN_NOTHING when they have none. */
s32 popple_steal_touch(struct Actor *obj, struct Actor *hit, s32 kind)
{
    s32 item = -1;
    u32 totalWeight = 0;
    u8 count;

    count = gParty->items[0];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight = 70;
        if ((u32)rand_below(totalWeight, mt19937_next()) < 70)
            item = 0;
    }
    count = gParty->items[1];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight += 25;
        if ((u32)rand_below(totalWeight, mt19937_next()) < 25)
            item = 1;
    }
    count = gParty->items[2];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight += 5;
        if ((u32)rand_below(totalWeight, mt19937_next()) < 5)
            item = 2;
    }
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

/* Tosses the item in use to the actor it is meant for. */
void actor_toss_used_item(struct Actor *obj)
{
    struct World *world = gWorld;
    struct Actor *receiver = obj->target;
    struct Actor *itemObj;
    s32 height;
    s32 heightSq;

    itemObj = actor_spawn_child(obj, SPRITE_ITEM + world->usedItem->icon, NULL);
    itemObj->baseZ += PIXELS(obj->ofsZ);
    itemObj->posX = itemObj->baseX;
    itemObj->posY = itemObj->baseY;
    itemObj->posZ = itemObj->baseZ;
    itemObj->showFlags.shadow = 1;
    itemObj->target = obj->target;
    itemObj->motionSpeed = obj->motionSpeed;
    if (itemObj->mode.side == SIDE_HERO || itemObj->mode.side == SIDE_ENEMY)
    {
        path_set_end(itemObj, TO_PIXELS(receiver->baseX) + receiver->ofsX,
                     TO_PIXELS(receiver->baseY) + receiver->ofsY, TO_PIXELS(receiver->baseZ) + receiver->ofsZ,
                     -1);
        /* a battler's own body knows its height */
        if (receiver == &receiver->part->body)
        {
            height = receiver->ofsZ;
        }
        else
        {
            actor_load_touch_box(receiver, 0);
            height = receiver->boxMaxZ;
        }
        height += TO_PIXELS(receiver->baseZ);
        heightSq = height * height;
        height += DIV(0x640, heightSq / 0x40 + 0x28);
        itemObj->arcHeight = height;
        path_set_jump_speed(itemObj, 0x480);
    }
    itemObj->state = used_item_fly;
}

/* The item in use lands on its target and does its work. */
void used_item_fly(struct Actor *item)
{
    struct World **pw = &gWorld;
    struct Actor *target = item->target;
    s32 points;

    path_step(item);
    if (item->flags.absTarget)
    {
        effect_spawn_at(gItemEffects[(*pw)->item], TO_PIXELS(target->posX), TO_PIXELS(target->posY) + 2,
                        TO_PIXELS(target->posZ) - 2, target);
        switch ((*pw)->usedItem->kind)
        {
        case ITEM_KIND_HEAL_HP:
            points = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->hp, TO_PIXELS(target->baseX), TO_PIXELS(target->baseY),
                             target->ofsZ, 1);
            target->part->hp = points;
            break;
        case ITEM_KIND_CURE:
            status_end_poison(target->part);
            status_end_down(target->part);
            status_end_weight(target->part);
            status_end_pow_down(target->part);
            status_end_def_down(target->part);
            status_end_speed_down(target->part);
            status_end_sealed(target->part);
            break;
        case ITEM_KIND_HEAL_BP:
            points = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->bp, TO_PIXELS(target->baseX), TO_PIXELS(target->baseY),
                             target->ofsZ, 1);
            target->part->bp = points;
            break;
        case ITEM_KIND_HEAL_HP_BP:
            points = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->bp, TO_PIXELS(target->baseX) - 12,
                             TO_PIXELS(target->baseY) - 4, target->ofsZ, 1);
            target->part->bp = points;
            points = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->hp, TO_PIXELS(target->baseX) + 12,
                             TO_PIXELS(target->baseY) + 4, target->ofsZ, 1);
            target->part->hp = points;
            break;
        case ITEM_KIND_BATTLE_POW:
            effect_spawn_at(EFFECT_PEPPER, TO_PIXELS(target->posX), TO_PIXELS(target->posY) + 2,
                            TO_PIXELS(target->posZ) - 2, target);
            status_change_pow(target->part, gWorld->usedItem->amount + 0x100, 200);
            status_try_heavy(target->part, 200);
            break;
        case ITEM_KIND_BATTLE_DEF:
            effect_spawn_at(EFFECT_PEPPER, TO_PIXELS(target->posX), TO_PIXELS(target->posY) + 2,
                            TO_PIXELS(target->posZ) - 2, target);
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

/* The item flies from behind his head. If a hero catches it, the bros have it back. */
void popple_throw_item_release(struct Actor *obj)
{
    struct Sprite *pose = obj->sprite;

    if (pose->flags.animDone)
    {
        struct ActorPart *data = obj->part;

        if (data->enemyState & STOLEN_ITEM)
        {
            struct Actor *item;

            item = actor_spawn(data, (u16)obj->work.args.spawnId, TO_PIXELS(obj->baseX) - 0x14,
                               TO_PIXELS(obj->baseY) - 1, TO_PIXELS(obj->baseZ) + 0x14, pose->oam.flipX, 1);
            obj->child = item;
            item->showFlags.shadow = 0;
            pass_hit_flags(item, obj);
            item->state = thrown_item_start;
            item->onEnd = actor_end_attack;
            item->attack = obj->attack;
            item->target = obj->target;
            contact_list_add_enemy(item);
            item->handlers[CONTACT_BODY] = thrown_item_caught;
            item->work.args.delay = obj->work.args.delay;
            item->work.args.speed = obj->work.args.speed;
            item->work.args.x = obj->work.args.x;
            item->work.args.spawnId = obj->work.args.spawnId;
            item->drawGroup = 0xFF;
            sprite_set_action(item, ONLY_ACTION, 0, 0);
        }
        obj->attack = NULL;
        sprite_set_action(obj, POPPLE_HAS_THROWN, 0, 0);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_end;
    }
}

/* The item flies on in an arc, slowed down by the air, until it hits the ground. */
void thrown_item_fly(struct Actor *obj)
{
    s32 height;

    obj->u.dx = (obj->u.dx * 253) / 0x100;

    obj->dy = (obj->dy * 253) / 0x100;

    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->u.dx;
    obj->posY = obj->baseY + obj->dy;
    height = obj->baseZ + obj->dh;
    obj->posZ = height;
    if (obj->dh <= 0 && height <= obj->ground)
    {
        obj->posZ = obj->ground;
        actor_release(obj);
    }
}

/* Walks up to the bros. */
void popple_rush_walk_up(struct Actor *obj)
{
    aim_off_bros(obj, PIXELS(64), 0, 0);
    obj->flags.absTarget = 1;
    obj->motionSpeed = PIXELS(obj->work.args.speed);
    obj->motionStart = 0;
    start_motion(obj);
    play_sound(SE_ENEMY_SCURRY, -1);
    sprite_set_action(obj, POPPLE_RUSH_WALKS, 0, 0);
    obj->state = popple_rush_wind_up;
}

void popple_rush_dash(struct Actor *obj)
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
        obj->flags.absTarget = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, POPPLE_RUSHES, 0, 0);
        obj->timer = 0x30;
        obj->state = popple_rush_step_back;
    }
}

/* Goes back a few steps after he hit or missed. */
void popple_rush_step_back(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (--obj->timer < 0)
        {
            sound_stop_song(SE_ENEMY_ROLL);
            contact_list_remove(obj);
            aim_off_bros(obj, PIXELS(64), 0, 0);
            obj->flags.absTarget = 1;
            obj->motionSpeed = 0x200;
            obj->motionStart = 0;
            start_motion(obj);
            sprite_set_action(obj, POPPLE_RUSH_WALKS, 0, 0);
            obj->state = popple_rush_end;
        }
    }
}

void popple_rush_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        obj->state = enemy_go_home_when_there;
}

s32 popple_rush_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(SE_ENEMY_ROLL);
    return enemy_hit_by_jump(obj, partner, kind);
}

s32 popple_rush_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(SE_ENEMY_ROLL);
    return enemy_attack_hit(obj, partner, kind);
}

/* Turns to the hero he has chosen. */
void popple_rush_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        sprite_set_action(obj,
                          obj->target->part->id != PART_ID_MARIO ? POPPLE_RUSH_AIMS_AT_LUIGI
                                                                 : POPPLE_RUSH_AIMS_AT_MARIO,
                          0, 0);
        obj->timer = obj->work.args.delay;
        obj->state = popple_rush_dash;
    }
}

/* A hero got hold of the item: back into the bros' bag. */
s32 thrown_item_caught(struct Actor *obj, struct Actor *partner, s32 kind)
{
    obj->state = thrown_item_remove;
    if (obj->part->enemyState & STOLEN_ITEM)
    {
        battle_change_item_count(obj->part->enemyState & STOLEN_ITEM_MASK, 1);
        obj->part->enemyState = 0;
    }
    return 1;
}

void thrown_item_start(struct Actor *obj)
{
    obj->ground = obj->target->part->homeZ;
    obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->target->part->homeX - obj->baseX,
                                obj->target->part->homeY - obj->baseY, obj->ground - obj->baseZ, PIXELS(40),
                                0x7CC, 0xFD, NULL);
    obj->state = thrown_item_fly;
}

void popple_throw_item_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_STANDS, 0, 0);
        actor_end_attack(obj);
    }
}

/* The robbed hero sinks back to the ground. */
void hero_robbed_sink(struct Actor *obj)
{
    if (obj->posZ > PIXELS(2))
        obj->posZ -= PIXELS(2);
    else
        obj->posZ = 0;
}

void popple_steal_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_STANDS, 0, 0);
        sprite_toggle_flip_x(obj->sprite);
        actor_end_attack(obj);
    }
}

void popple_steal_dash_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_SEARCHES_POCKETS, 0, 0);
        play_sound(SE_POPPLE_SEARCHES, -1);
        obj->timer = 0x30;
        obj->state = popple_steal_step_back;
    }
}

s32 popple_steal_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(SE_ENEMY_SCURRY);
    return enemy_hit_by_hammer(obj, partner, kind);
}

/* Turns to the hero he has chosen and waits. */
void popple_steal_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(
            obj, obj->target->part->id != PART_ID_MARIO ? POPPLE_AIMS_AT_LUIGI : POPPLE_AIMS_AT_MARIO, 0, 0);
        sound_stop_song(SE_ENEMY_SCURRY);
        obj->timer = obj->work.args.delay;
        obj->state = popple_steal_dash;
    }
}

/* Popple runs into a hero. */
s32 popple_rush(struct Actor *obj)
{
    obj->state = popple_rush_wait;
    return 1;
}

/* Popple throws the item he stole at a hero. */
s32 popple_throw_item(struct Actor *obj)
{
    obj->state = popple_throw_item_take;
    return 1;
}

/* Popple uses the item he stole on himself or his partner. */
s32 popple_use_item(struct Actor *obj)
{
    obj->state = popple_use_item_take;
    return 1;
}

/* Popple steals an item. */
s32 popple_steal(struct Actor *obj)
{
    obj->state = popple_steal_wait;
    return 1;
}

/* One of his four attacks at random. */
s32 popple_random_attack(struct Actor *obj)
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

void popple_rush_wait(struct Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = popple_rush_walk_up;
}

void thrown_item_remove(struct Actor *obj)
{
    actor_release(obj);
}

/* Without an item he does nothing. */
void popple_throw_item_take(struct Actor *obj)
{
    u32 held = obj->part->enemyState;

    if (!(held & STOLEN_ITEM) || held == STOLEN_NOTHING)
    {
        obj->state = NULL;
    }
    else
    {
        LOAD_STOLEN_ITEM_SPRITE(obj);
        obj->state = popple_throw_item_wind_up;
    }
}

/* Without an item he does nothing. */
void popple_use_item_take(struct Actor *obj)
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

/* Waits until nothing else is going on in the battle. */
void popple_steal_wait(struct Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = popple_steal_walk_up;
}

void popple_throw_item_wind_up(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, POPPLE_REACHES_BACK, 0, 0);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_swing;
    }
}

void popple_use_item_wind_up(struct Actor *obj)
{
    sprite_set_action(obj, POPPLE_REACHES_BACK, 0, 0);
    obj->sprite->flags.mode = ANIM_HOLD_LAST;
    obj->state = popple_use_item_swing;
}

void popple_throw_item_swing(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_SWINGS_ARM, 0, 0);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_release;
    }
}

void popple_use_item_swing(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_SWINGS_ARM, 0, 0);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        play_sound(SE_ITEM_THROWN, -1);
        obj->state = popple_use_item_toss;
    }
}

void popple_use_item_toss(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && is_unpacking() == 0)
    {
        actor_toss_used_item(obj);
        obj->attack = NULL;
        sprite_set_action(obj, POPPLE_HAS_THROWN, 0, 0);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = popple_use_item_end;
    }
}

void popple_use_item_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, POPPLE_STANDS, 0, 0);
        actor_end_attack(obj);
    }
}
