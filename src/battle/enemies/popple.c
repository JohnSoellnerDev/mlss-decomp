/* agbcc: -fno-builtin */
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
#include "struct/items.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define ITEM_COUNT_UNUSABLE 0xFF /* the count of an item that can't be used */
#define SPRITE_ITEM 0x4188 /* the first of the item pictures (ItemEntry.icon) */

/* What Popple stole, in his enemyState */
#define STOLEN_ITEM 0x80 /* | the item */
#define STOLEN_NOTHING 0xFF

/* Loads the picture of the item Popple holds; its id goes to args.spawnId. */
#define LOAD_STOLEN_ITEM_SPRITE(obj)                                                              \
    {                                                                                             \
        u32 indexMask = 0x7F;                                                                     \
        s32 *spawnId = &obj->work.args.spawnId;                                                   \
        s32 id = (gItemTable[indexMask & *(vu8 *)&obj->part->enemyState].icon & 7) + SPRITE_ITEM; \
                                                                                                  \
        *spawnId = id;                                                                            \
        load_sprite_tiles(id);                                                                    \
    }

/* Aims 0x40 px in front of the bros: past the point between them, or past the one that is still up. */
static inline void aim_past_bros(struct Actor *obj)
{
    struct ActorPart *part = obj->target->part;
    struct ActorPart *mario;
    struct ActorPart *luigi;

    register s32 *targetX asm("r3");
    s32 *last;
    s32 *targetZ;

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
            targetX = &obj->targetX;
            *targetX = (mario->homeX + luigi->homeX) / 2;
            last = &obj->targetY;
            *last = (mario->homeY + luigi->homeY) / 2;
        }
        else
        {
            last = &obj->targetX;
            *last = mario->homeX;
            obj->targetY = mario->homeY;
            targetX = last;
        }
    }
    else
    {
        last = &obj->targetX;
        *last = luigi->homeX;
        obj->targetY = luigi->homeY;
        targetX = last;
    }
    targetZ = &obj->targetZ;
    *targetZ = obj->target->part->homeZ;
    *targetX += 0x4000;
    if (targetZ == last)
        targetZ = NULL;
}

/* Popple walks up to the bros. */
void popple_steal_walk_up(struct Actor *obj)
{
    aim_past_bros(obj);
    obj->flags.bits.absTarget = 1;
    obj->motionSpeed = obj->work.args.speed << 8;
    obj->motionStart = 0;
    start_motion(obj);
    play_sound(0x11C, -1);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = popple_steal_wind_up;
}

/* Runs through that hero. */
void popple_steal_dash(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[0] = popple_steal_touch;
        obj->handlers[2] = popple_steal_hit_by_hammer;
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x199;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 7, 0, 0);
        play_sound(0x11C, -1);
        obj->state = popple_steal_dash_end;
    }
}

/* Goes back a few steps. The picture of what he stole is loaded meanwhile. */
void popple_steal_step_back(struct Actor *obj)
{
    u32 code;

    if (--obj->timer < 0)
    {
        sound_stop_song(0x126);
        obj->target->state = NULL;
        aim_past_bros(obj);
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        obj->sprite->oam.flip.x ^= 1;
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
        /* index is 0 here: nothing held any more */
        obj->part->enemyState = obj->motionLeft;
        sprite_set_action(obj, 0x13, 0, 0);
    }
    else
    {
        sprite_set_action(obj, 9, 0, 0);
        play_sound(0xA3, -1);
        itemSprite =
            actor_spawn(obj->part, (u16)obj->work.args.spawnId, obj->baseX / 0x100 + 2,
                        obj->baseY / 0x100 + 1, obj->baseZ / 0x100 + 0x27, obj->sprite->oam.bits.flipX, 1);
        obj->child = itemSprite;
        itemSprite->flags.bits.noShadow = 1;
        itemSprite->target = obj->target;
        itemSprite->drawGroup = 0xFF;
        sprite_set_action(itemSprite, 0, 0, 0);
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
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = popple_steal_end;
    }
}

/* Steals a mushroom, super mushroom or ultra mushroom from the bros, whichever they have, with the odds
 * 70 : 25 : 5. He keeps it in enemyState: 0x80 | item, or 0xFF when they have none. */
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
    itemObj->baseZ += obj->ofsZ << 8;
    itemObj->posX = itemObj->baseX;
    itemObj->posY = itemObj->baseY;
    itemObj->posZ = itemObj->baseZ;
    itemObj->showFlags.bits.shadow = 1;
    itemObj->target = obj->target;
    itemObj->motionSpeed = obj->motionSpeed;
    if (itemObj->mode.bits.side == SIDE_HERO || itemObj->mode.bits.side == SIDE_ENEMY)
    {
        path_set_end(itemObj, receiver->baseX / 0x100 + receiver->ofsX,
                     receiver->baseY / 0x100 + receiver->ofsY, receiver->baseZ / 0x100 + receiver->ofsZ, -1);
        /* a hero's own body (embedded at its data + 8) uses its Z offset */
        if (receiver == &receiver->part->body)
        {
            height = receiver->ofsZ;
        }
        else
        {
            actor_load_touch_box(receiver, 0);
            height = receiver->boxMaxZ;
        }
        height += receiver->baseZ / 0x100;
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
    s32 cursor;

    path_step(item);
    if (item->flags.bits.absTarget)
    {
        effect_spawn_at(gItemEffects[(*pw)->item], target->posX / 0x100, target->posY / 0x100 + 2,
                        target->posZ / 0x100 - 2, target);
        switch ((*pw)->usedItem->kind - 1)
        {
        case 0: /* HP */
            cursor = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(cursor - target->part->hp, target->baseX / 0x100, target->baseY / 0x100,
                             target->ofsZ, 1);
            target->part->hp = cursor;
            break;
        case 1: /* cure: clear the status ailments */
            status_end_poison(target->part);
            status_end_down(target->part);
            status_end_weight(target->part);
            status_end_pow_down(target->part);
            status_end_def_down(target->part);
            status_end_speed_down(target->part);
            status_end_sealed(target->part);
            break;
        case 10: /* SP */
            cursor = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(cursor - target->part->bp, target->baseX / 0x100, target->baseY / 0x100,
                             target->ofsZ, 1);
            target->part->bp = cursor;
            break;
        case 11: /* HP and SP */
            cursor = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(cursor - target->part->bp, target->baseX / 0x100 - 0xC,
                             target->baseY / 0x100 - 4, target->ofsZ, 1);
            target->part->bp = cursor;
            cursor = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(cursor - target->part->hp, target->baseX / 0x100 + 0xC,
                             target->baseY / 0x100 + 4, target->ofsZ, 1);
            target->part->hp = cursor;
            break;
        case 12: /* stat boost A */
            effect_spawn_at(0xCB, target->posX / 0x100, target->posY / 0x100 + 2, target->posZ / 0x100 - 2,
                            target);
            status_change_pow(target->part, gWorld->usedItem->amount + 0x100, 0xC8);
            status_try_heavy(target->part, 0xC8);
            break;
        case 13: /* stat boost B */
            effect_spawn_at(0xCB, target->posX / 0x100, target->posY / 0x100 + 2, target->posZ / 0x100 - 2,
                            target);
            status_change_def(target->part, gWorld->usedItem->amount + 0x100, 0xC8);
            status_try_light(target->part, 0xC8);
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

    if (pose->flags.bits.animDone)
    {
        struct ActorPart *data = obj->part;

        if (data->enemyState & STOLEN_ITEM)
        {
            struct Actor *item;

            item = actor_spawn(data, (u16)obj->work.args.spawnId, obj->baseX / 0x100 - 0x14,
                               obj->baseY / 0x100 - 1, obj->baseZ / 0x100 + 0x14, pose->oam.bits.flipX,
                               1); /* bit 6: flipped */
            obj->child = item;
            item->showFlags.bits.shadow = 0;
            pass_hit_flags(item, obj);
            item->state = thrown_item_start;
            item->onEnd = actor_end_attack;
            item->attack = obj->attack;
            item->target = obj->target;
            contact_list_add_enemy(item);
            item->handlers[0] = thrown_item_caught;
            item->work.args.delay = obj->work.args.delay;
            item->work.args.speed = obj->work.args.speed;
            item->work.args.x = obj->work.args.x;
            item->work.args.spawnId = obj->work.args.spawnId;
            item->drawGroup = 0xFF;
            sprite_set_action(item, 0, 0, 0);
        }
        obj->attack = NULL;
        sprite_set_action(obj, 0xC, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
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
    aim_past_bros(obj);
    obj->flags.bits.absTarget = 1;
    obj->motionSpeed = obj->work.args.speed << 8;
    obj->motionStart = 0;
    start_motion(obj);
    play_sound(0x11C, -1);
    sprite_set_action(obj, 0xD, 0, 0);
    obj->state = popple_rush_wind_up;
}

void popple_rush_dash(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        play_sound(0x11A, -1);
        contact_list_add_enemy(obj);
        obj->handlers[0] = popple_rush_touch;
        obj->handlers[1] = popple_rush_hit_by_jump;
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 0x12, 0, 0);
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
            sound_stop_song(0x11A);
            contact_list_remove(obj);
            aim_past_bros(obj);
            obj->flags.bits.absTarget = 1;
            obj->motionSpeed = 0x200;
            obj->motionStart = 0;
            start_motion(obj);
            sprite_set_action(obj, 0xD, 0, 0);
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
    sound_stop_song(0x11A);
    return enemy_hit_by_jump(obj, partner, kind);
}

s32 popple_rush_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x11A);
    return enemy_attack_hit(obj, partner, kind);
}

/* Turns to the hero he has chosen. */
void popple_rush_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11C);
        sprite_set_action(obj, obj->target->part->id != PART_ID_MARIO ? 0x11 : 0xF, 0, 0);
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
        battle_change_item_count(obj->part->enemyState & 0x7F, 1);
        obj->part->enemyState = 0;
    }
    return 1;
}

void thrown_item_start(struct Actor *obj)
{
    obj->ground = obj->target->part->homeZ;
    obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->target->part->homeX - obj->baseX,
                                obj->target->part->homeY - obj->baseY, obj->ground - obj->baseZ, 0x2800,
                                0x7CC, 0xFD, NULL);
    obj->state = thrown_item_fly;
}

void popple_throw_item_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        actor_end_attack(obj);
    }
}

/* The robbed hero sinks back to the ground. */
void hero_robbed_sink(struct Actor *obj)
{
    if (obj->posZ > 0x200)
        obj->posZ -= 0x200;
    else
        obj->posZ = 0;
}

void popple_steal_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->sprite->oam.flip.x ^= 1;
        actor_end_attack(obj);
    }
}

void popple_steal_dash_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        play_sound(0x126, -1);
        obj->timer = 0x30;
        obj->state = popple_steal_step_back;
    }
}

s32 popple_steal_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x11C);
    return enemy_hit_by_hammer(obj, partner, kind);
}

/* Turns to the hero he has chosen and waits. */
void popple_steal_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, obj->target->part->id != PART_ID_MARIO ? 6 : 4, 0, 0);
        sound_stop_song(0x11C);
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
        held &= 0x7F;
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
        sprite_set_action(obj, 0xA, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_swing;
    }
}

void popple_use_item_wind_up(struct Actor *obj)
{
    sprite_set_action(obj, 0xA, 0, 0);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->state = popple_use_item_swing;
}

void popple_throw_item_swing(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = popple_throw_item_release;
    }
}

void popple_use_item_swing(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound(0x128, -1);
        obj->state = popple_use_item_toss;
    }
}

void popple_use_item_toss(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && is_unpacking() == 0)
    {
        actor_toss_used_item(obj);
        obj->attack = NULL;
        sprite_set_action(obj, 0xC, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = popple_use_item_end;
    }
}

void popple_use_item_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        actor_end_attack(obj);
    }
}
