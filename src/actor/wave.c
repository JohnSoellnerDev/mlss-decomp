/* Attacks of Birdo (lays an egg, inhales a hero, shoots in an order it has shown before), its Egg (rolls, or
 * hatches) and Popple (dashes, hits several times, throws things out of his bag). */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "actor/wave.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "menu/char_menu.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "actor/actor_candidates.h"
#include "battle/battle_display.h"
#include "system/mt19937.h"
#include "globals.h"
#include "actor/actor_inline.h"

extern u8 gBirdoVolleyRow;
extern u8 gBirdoVolleyStep;
extern const u8 gBirdoVolleyOrders[];

void birdo_lay_egg_spit(struct Actor *obj)
{
    struct Actor *child;
    s32 distX;
    s32 distY;
    s32 frames;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        effect_spawn_at(0x2041, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, 0x40E3, obj->baseX / 0x100 - 16, obj->baseY / 0x100,
                            obj->baseZ / 0x100, obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->drawGroup = obj->drawGroup;
        child->drawDepth = obj->drawDepth;
        child->showFlags.bits.shadow = obj->showFlags.bits.shadow;
        child->state = birdo_egg_fly;
        child->targetX = obj->work.place.x;
        child->targetY = obj->work.place.y;
        child->targetZ = 0;
        ARC_FROM_POS(child);
        distX = child->targetX - (child->u.dx << 8);
        distY = child->targetY - (child->dy << 8);
        SQRT(distX * distX + distY * distY);
        frames = 44;
        child->work.arc.curve = -33;
        child->work.arc.frames = frames;
        child->work.arc.dx = distX;
        child->work.arc.dy = distY;
        child->timer = 0;
        play_sound(0x13B, -1);
        obj->state = birdo_lay_egg_end;
    }
}

void birdo_egg_fly(struct Actor *obj)
{
    s32 fromPeak;
    s32 height;
    s32 peakHeight;

    obj->posX = (obj->work.arc.dx * obj->timer) / obj->work.arc.frames + (obj->u.dx << 8);
    obj->posY = (obj->work.arc.dy * obj->timer) / obj->work.arc.frames + (obj->dy << 8);
    fromPeak = obj->timer - obj->work.arc.frames / 2;
    height = fromPeak * fromPeak;
    height *= obj->work.arc.curve;
    peakHeight = (obj->dh << 8) + 0x4000;
    obj->posZ = height + peakHeight;
    if (obj->posX <= obj->targetX)
    {
        obj->posX = obj->targetX;
    }
    if (obj->targetY > (obj->dy << 8))
    {
        if (obj->posY >= obj->targetY)
        {
            obj->posY = obj->targetY;
        }
    }
    else if (obj->posY <= obj->targetY)
    {
        obj->posY = obj->targetY;
    }
    obj->timer++;
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        effect_spawn_at(0x2049, BASE_PX(obj), obj);
        play_sound(0x65, -1);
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

    if (!obj->target->sprite->flags.bits.hidden)
    {
        obj->target->posX += 0x100;
    }
    if (--obj->work.target.count <= 0)
    {
        effect_spawn_at(0x202E, BASE_PX(obj), obj);
        obj->work.target.count = 10;
    }
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        play_sound(0xD5, -1);
        sprite_set_action(obj, 4, 0, 0);
        effect_spawn_at(0x2059, BASE_PX(obj), obj);
        target = obj->target;
        power = ((const struct EnemyAttack *)obj->attack)->power;
        part = obj->part;
        powScale = part->powScale;
        targetPart = target->part;
        defense = targetPart->def;
        defScale = targetPart->defScale;
        damage = power * 0x66;
        damage = damage * powScale / 0x100;
        damage -= defScale * 0x33 * defense / 0x100;
        damage /= 0x100;
        if (damage <= 0)
        {
            damage = 1;
        }
        heal = (damage * 60) / 100;
        newHp = menu_cursor_pos(part->hp, part->maxHp, heal);
        popupZ = part_height(obj->part);
        heal_popup_spawn(newHp - obj->part->hp, obj->baseX / 0x100, obj->baseY / 0x100, popupZ, 1);
        obj->part->hp = newHp;
        obj->state = birdo_inhale_swallow;
    }
}

/* A mark appears under each hero in the order of the shots. */
void birdo_volley_show_hero(struct Actor *obj)
{
    struct Actor *target;
    struct Actor *child;
    s32 slot;

    slot = gBirdoVolleyOrders[gBirdoVolleyStep + gBirdoVolleyRow * 6];
    target = &gWorld->slots[slot + SLOT_MARIO]->body;
    child = actor_spawn(obj->part, 0x40E8, target->part->homeX / 0x100, target->part->homeY / 0x100 + 4,
                        target->part->homeZ / 0x100, obj->sprite->oam.bits.flipX, 1);
    obj->child = child;
    child->drawGroup = obj->drawGroup;
    child->drawDepth = obj->drawDepth;
    child->flags.bits.noShadow = 1;
    child->state = NULL;
    if (target->part->homeY < 0x6800)
    {
        sprite_set_action(obj, 0xA, 0, 0);
    }
    else
    {
        sprite_set_action(obj, 8, 0, 0);
    }
    obj->timer = 18;
    obj->state = birdo_volley_show_next;
}

/* Turns twice per shot, through ten pictures; in the second turn it lets go of the egg in the picture that
 * faces the hero. */
void birdo_volley_turn(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *partner_b;
    struct Actor *partner_a;
    struct ActorPart *src;
    s32 pick;

    sprite_set_action(obj, obj->work.sequence.frame + 8, 0, 0);
    obj->timer = 2;
    obj->state = birdo_volley_turn_wait;
    if (obj->work.sequence.loops != 0)
    {
        pick = 0;
        if (obj->work.sequence.frame == 0)
        {
            if (obj->work.sequence.row == 0 || obj->work.sequence.row == 2)
            {
                pick = 2;
            }
        }
        else if (obj->work.sequence.frame == 2 && (u32)obj->work.sequence.row <= 1)
        {
            pick = 1;
        }
        if (pick != 0)
        {
            partner_a = &gWorld->slots[SLOT_MARIO]->body;
            partner_b = &gWorld->slots[SLOT_LUIGI]->body;
            child = actor_spawn(obj->part, 0x40E5, obj->baseX / 0x100 - 8, obj->baseY / 0x100,
                                obj->baseZ / 0x100 + 0x18, obj->sprite->oam.bits.flipX, 1);
            obj->child = child;
            child->drawGroup = obj->drawGroup;
            child->drawDepth = obj->drawDepth;
            child->showFlags.bits.shadow = obj->showFlags.bits.shadow;
            child->state = birdo_shot_fly;
            if (pick == 1)
            {
                child->targetX = (src = partner_a->part)->homeX + 0x800;
                child->targetY = src->homeY + 0x300;
                child->targetZ = src->homeZ;
            }
            else
            {
                child->targetX = (src = partner_b->part)->homeX + 0x1000;
                child->targetY = src->homeY;
                child->targetZ = src->homeZ;
            }
            ARC_FROM_POS(child);
            START_ARC(child, 0x3000, 0x180);
            child->timer = 0;
            child->targetZ = 0;
            child->targetX = pick;
            child->attack = obj->attack;
            effect_spawn_at(0x2061, BASE_PX(obj), obj);
            play_sound(0x85, -1);
        }
    }
    if (obj->work.sequence.launched == 0)
    {
        if (++obj->work.sequence.frame > 9)
        {
            obj->work.sequence.frame = 0;
            if (++obj->work.sequence.loops > 1)
            {
                obj->state = birdo_volley_wait;
            }
        }
    }
    else
    {
        if (--obj->work.sequence.frame < 0)
        {
            obj->work.sequence.frame = 9;
        }
        if (obj->work.sequence.frame == 0 && ++obj->work.sequence.loops > 1)
        {
            obj->state = birdo_volley_wait;
        }
    }
}

void birdo_shot_fly(struct Actor *obj)
{
    obj->sprite->rotation = obj->targetZ;
    obj->targetZ += 0x400;
    FLY_ARC(obj, 0x3000);
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        obj->posZ = 0;
        play_sound(0x9C, -1);
        effect_spawn_at(0x2069, BASE_PX(obj), obj);
        obj->u.dx = 0;
        obj->sprite->rotation = 0;
        sprite_set_action(obj, 0, 0x40E6, 0);
        obj->timer = 0xE;
        obj->state = birdo_shot_burst;
    }
}

/* The explosion hurts whoever stands on the ground. */
void birdo_shot_burst(struct Actor *obj)
{
    struct Actor *partner = &gWorld->slots[obj->targetX + 5]->body;

    if (partner->posZ == 0 && obj->u.dx == 0)
    {
        partner_link_update(obj, partner, 0xFF);
        obj->u.dx = 1;
    }
    if (--obj->timer <= 0)
    {
        effect_spawn_at(0x2071, BASE_PX(obj), obj);
        actor_release(obj);
    }
}

void egg_roll_start(struct Actor *obj)
{
    struct ActorPart *home;
    obj->u.dx = obj->posX / 0x100;
    obj->dy = obj->posY / 0x100;
    obj->work.arc.dx = (home = obj->target->part)->homeX - (obj->u.dx << 8);
    obj->work.arc.dy = home->homeY - (obj->dy << 8);
    sprite_set_action(obj, 4, 0, 0);
    obj->posZ = 0x1000;
    contact_list_add_enemy(obj);
    obj->handlers[0] = egg_roll_touch;
    obj->handlers[2] = egg_roll_hit_by_hammer;
    play_sound(0x6C, -1);
    obj->state = egg_roll_left;
}

/* An egg is not round: it rolls faster on its long side. */
void egg_roll_left(struct Actor *obj)
{
    obj->posZ = 0xE00 - (gSineTable[((obj->targetZ / 0x100) - 0x40) & 0xFF] / 0x40) * 2;
    if ((u32)((obj->targetZ / 0x100) & 0x7F) <= 0x3F)
    {
        obj->posX -= 0x199;
        obj->targetZ += 0x400;
    }
    else
    {
        obj->posX -= 0x133;
        obj->targetZ += 0x300;
    }
    obj->posY = obj->work.arc.dy * (obj->posX - (obj->u.dx << 8)) / obj->work.arc.dx + (obj->dy << 8);
    obj->sprite->rotation = obj->targetZ;
    if (obj->posX / 0x100 <= -0x20)
    {
        contact_list_remove(obj);
        obj->posX = 0x10000;
        obj->posY = obj->part->homeY;
        obj->state = egg_roll_return;
        obj->targetZ = 0xF000;
    }
}

void egg_roll_return(struct Actor *obj)
{
    obj->posZ = 0xE00 - (gSineTable[((obj->targetZ / 0x100) - 0x40) & 0xFF] / 0x40) * 2;
    if ((u32)((obj->targetZ / 0x100) & 0x7F) <= 0x3F)
    {
        obj->posX -= 0x199;
        obj->targetZ += 0x400;
    }
    else
    {
        obj->posX -= 0x133;
        obj->targetZ += 0x300;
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
    s32 prevHeight = obj->targetZ & 0xFF00;
    s32 sine;

    obj->targetZ += 0x400;
    obj->sprite->rotation = obj->targetZ;
    sine = gSineTable[((obj->targetZ / 0x100) - 0x40) & 0xFF];
    obj->posZ = 0xE00 - (sine / 0x40) * 2;
    if ((obj->targetZ & 0xFF00) <= prevHeight)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->posZ = 0;
        obj->sprite->rotation = 0;
        obj->state = NULL;
        sound_stop_song(0x6C);
    }
}

void egg_roll_back(struct Actor *obj)
{
    obj->posZ = 0xE00 - (gSineTable[((obj->targetZ / 0x100) - 0x40) & 0xFF] / 0x40) * 2;
    if ((u32)((obj->targetZ / 0x100) & 0x7F) <= 0x3F)
    {
        obj->posX += 0x600;
        obj->targetZ -= 0xC00;
    }
    else
    {
        obj->posX += 0x400;
        obj->targetZ -= 0x900;
    }
    obj->posY = obj->work.arc.dy * (obj->posX - (obj->u.dx << 8)) / obj->work.arc.dx + (obj->dy << 8);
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
    s32 prevHeight = obj->targetZ & 0xFF00;
    s32 sine;

    obj->targetZ -= 0xC00;
    obj->sprite->rotation = obj->targetZ;
    sine = gSineTable[((obj->targetZ / 0x100) - 0x40) & 0xFF];
    obj->posZ = 0xE00 - (sine / 0x40) * 2;
    if ((obj->targetZ & 0xFF00) >= prevHeight)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->posZ = 0;
        obj->sprite->rotation = 0;
        obj->state = NULL;
    }
}

void egg_hatch_land(struct Actor *obj)
{
    struct Actor *heroA;
    struct Actor *heroB;

    obj->posZ += obj->work.fall.speed;
    obj->work.fall.speed -= obj->work.fall.gravity;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, 3, 0x40E7, 0);
        heroA = &gWorld->slots[SLOT_MARIO]->body;
        heroB = &gWorld->slots[SLOT_LUIGI]->body;
        if (mt19937_next() & 1)
        {
            obj->targetY = heroA->part->homeY;
        }
        else
        {
            obj->targetY = heroB->part->homeY;
        }
        obj->targetX = obj->target->part->homeX + 0x4000;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = 0x280;
        obj->flags.bits.absTarget = 1;
        obj->motionStart = 0;
        start_motion(obj);
        play_sound(0xA7, -1);
        obj->state = egg_hatch_choose_hero;
    }
}

void popple_dash_turn(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        if (obj->target->part->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, 3, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0x21, 0, 0);
        }
        obj->sprite->oam.bits.flipX = 0;
        obj->timer = 0x3C;
        obj->state = popple_dash_set_off;
    }
}

void popple_dash_set_off(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->sprite->oam.bits.flipX = 1;
        play_sound(0x11C, -1);
        sprite_set_action(obj, 0x17, 0, 0);
        obj->work.drift.x = obj->baseX;
        obj->work.drift.y = obj->baseY;
        obj->work.drift.moved = 0;
        obj->targetX = obj->baseX - obj->target->posX;
        obj->targetY = obj->target->posY - obj->baseY;
        contact_list_add_enemy(obj);
        obj->handlers[0] = popple_dash_touch;
        obj->handlers[2] = popple_dash_hit_by_hammer;
        obj->state = popple_dash_run;
    }
}

void popple_blows_jump(struct Actor *obj)
{
    sprite_set_action(obj, 0x19, 0, 0);
    obj->targetZ = obj->work.blows.left;
    obj->targetX = 0x7000;
    obj->targetY = 0x6800;
    ARC_FROM_POS(obj);
    START_ARC(obj, 0x3000, 0x280);
    obj->timer = 0;
    obj->state = popple_blows_land;
}

void popple_blows_land(struct Actor *obj)
{
    FLY_ARC(obj, 0x3000);
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, 0x1A, 0, 0);
        play_sound(0xA3, -1);
        effect_spawn_at(0x2001, BASE_PX(obj), obj);
        obj->work.blows.left = obj->targetZ;
        obj->state = popple_blows_start;
    }
}

void popple_blows_hit(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 0x1E, 0, 0);
        play_sound(0xAF, -1);
        effect_spawn_at(0x200A, BASE_PX(obj), obj);
        gEffectFollower = actor_spawn_hitbox(obj, 0x17D2);
        obj->handlers[0] = popple_blows_touch;
        obj->handlers[2] = popple_blows_hit_by_hammer;
        obj->state = popple_blows_next;
    }
}

void popple_blows_next(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->work.blows.left <= 0)
        {
            sprite_set_action(obj, 0x20, 0, 0);
            obj->state = enemy_go_home_when_there;
        }
        else
        {
            sprite_set_action(obj, 0x1F, 0, 0);
            WALK_TO(obj, 0x7000, 0x6800, obj->baseZ, 0x100);
            obj->state = popple_blows_stepped_back;
        }
    }
}

/* targetZ of the thing is what it is: 0 a mushroom, 1 a coin, 2 a pepper, from 3 on a trap. Traps mostly fall
 * short. */
void popple_throw_release(struct Actor *obj)
{
    struct Actor *launched;
    struct Actor *target;
    u32 kind;
    u8 side;
    s32 slot;
    u8 roll;
    s32 deltaX;
    s32 deltaY;
    s32 dist;
    s32 frames;
    s32 halfFrames;
    s32 arc;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x26, 0, 0);
        play_sound(0x128, -1);
        roll = mt19937_next() % 100;
        if (roll < 10)
            kind = 0;
        else if (roll < 70)
            kind = 1;
        else if (roll < 75)
            kind = 2;
        else if (roll < 85)
            kind = 3;
        else if (roll < 90)
            kind = 4;
        else
            kind = 5;

        switch (kind)
        {
        case 0:
            launched = actor_spawn(obj->part, 0x4188, BASE_PX(obj), obj->sprite->oam.bits.flipX, 1);
            break;
        case 1:
            launched = actor_spawn(obj->part, 0x2089, BASE_PX(obj), obj->sprite->oam.bits.flipX, 1);
            break;
        case 2:
        case 4:
            launched = actor_spawn(obj->part, 0x40B1, BASE_PX(obj), obj->sprite->oam.bits.flipX, 1);
            break;
        case 3:
        case 5:
            launched = actor_spawn(obj->part, 0x40B2, BASE_PX(obj), obj->sprite->oam.bits.flipX, 1);
            break;
        }
        launched->drawGroup = obj->drawGroup;
        launched->drawDepth = obj->drawDepth;
        launched->showFlags.bits.shadow = 1;

        if (kind < 4)
            side = mt19937_next() % 2;
        else
            side = mt19937_next() % 2 + 2;

        slot = 6;
        target = &gWorld->slots[slot | side]->body;
        launched->targetX = target->part->homeX;
        launched->targetY = target->part->homeY;
        ARC_FROM_BASE(launched);
        deltaX = launched->targetX - (launched->u.dx << 8);
        deltaY = launched->targetY - (launched->dy << 8);
        dist = SQRT(deltaX * deltaX + deltaY * deltaY);

        switch (side)
        {
        case 0:
            dist = dist * 2 / 3;
            deltaX = deltaX * 2 / 3;
            deltaY = deltaY * 2 / 3;
            break;
        case 1:
            dist = dist * 2 / 3;
            deltaX = deltaX * 2 / 3;
            deltaY = deltaY * 2 / 3;
            break;
        case 2:
            dist /= 3;
            deltaX /= 3;
            deltaY /= 3;
            break;
        default:
            dist /= 3;
            deltaX /= 3;
            deltaY /= 3;
            break;
        }

        frames = dist / 0x233;
        halfFrames = frames / 2;
        switch (side)
        {
        case 0:
            arc = 0x4000 / (halfFrames * halfFrames);
            launched->targetY = 0x4000;
            break;
        case 1:
            arc = 0x4000 / (halfFrames * halfFrames);
            launched->targetY = 0x4000;
            break;
        case 2:
            arc = 0x400 / (halfFrames * halfFrames);
            launched->targetY = 0x400;
            break;
        default:
            arc = 0x400 / (halfFrames * halfFrames);
            launched->targetY = 0x400;
            break;
        }
        if (arc == 1)
            arc = 2;
        launched->work.arc.curve = -arc;
        launched->work.arc.frames = frames;
        launched->work.arc.dx = deltaX;
        launched->work.arc.dy = deltaY;
        launched->timer = 0;
        launched->targetX = dist;
        launched->targetZ = kind;
        launched->state = popple_item_fly;
        launched->attack = obj->attack;
        launched->handler68 = actor_end_attack;
        launched->touchFlags.bits.hitOnce = 1;
        launched->touchFlags.bits.skipHurt = 0;
        contact_list_add_enemy(launched);
        launched->handlers[1] = launched->handlers[0] = popple_item_touch;
        obj->state = popple_throw_recover;
    }
}

void popple_throw_next(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        if (--obj->targetZ <= 0)
        {
            sprite_set_action(obj, 0x28, 0, 0);
            WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x180);
            obj->state = popple_throw_home;
        }
        else
        {
            sprite_set_action(obj, 0x25, 0, 0);
            obj->state = popple_throw_release;
        }
    }
}

void popple_item_fly(struct Actor *obj)
{
    FLY_ARC_TO(obj, obj->targetY);
    if (obj->posX / 0x100 < -32)
    {
        actor_release(obj);
    }
    else if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        obj->posZ = 0;
        obj->timer = 0;
        obj->u.dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
    }
}

s32 popple_item_touch(struct Actor *item, struct Actor *unit, s32 kind)
{
    s32 itemKind = item->targetZ;
    s32 hp;

    switch (itemKind)
    {
    case 0:
        hp = menu_cursor_pos(unit->part->hp, unit->part->maxHp, 8);
        heal_popup_spawn(hp - unit->part->hp, unit->baseX / 0x100, unit->baseY / 0x100,
                         part_height(unit->part), 1);
        unit->part->hp = hp;
        effect_spawn_at(0xF93, BASE_PX(unit), unit);
        break;
    case 1:
        gWorld->coinGain = itemKind;
        effect_spawn_at(0x2375, BASE_PX(unit), unit);
        play_sound(0x2C, -1);
        break;
    case 2:
        status_try_poison_short(unit->part, 200);
        effect_spawn_at(0x2396, BASE_PX(unit), unit);
        play_sound(0xA0, -1);
        break;
    default:
        partner_link_update(item, unit, 0xFF);
        effect_spawn_at(0x2381, BASE_PX(unit), unit);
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
        if (obj->work.blows.hero != 0)
        {
            sprite_set_action(obj, 0x29, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0x2A, 0, 0);
        }
        obj->state = popple_throw_end;
    }
}

void popple_throw_recover(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x27, 0, 0);
        obj->timer = 1;
        obj->state = popple_throw_next;
    }
}

s32 popple_blows_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 linkResult = enemy_hit_by_hammer(obj, partner, kind);

    if (linkResult != 0)
    {
        return linkResult;
    }
    sprite_set_action(obj, 0x20, 0, 0);
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->motionSpeed = 0x180;
    obj->flags.bits.absTarget = 1;
    obj->motionStart = linkResult;
    start_motion(obj);
    obj->state = popple_blows_end;
    return 0;
}

s32 popple_blows_touch(struct Actor *obj, struct Actor *other, s32 kind)
{
    play_sound(0x12B, -1);
    partner_link_update(obj, other, 0xFF);
    effect_spawn_at(0x2012, BASE_PX(obj), obj);
    obj->state = popple_blows_next;
    return 0;
}

void popple_blows_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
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
    struct ActorPart *slotObj = gWorld->slots[SLOT_MARIO + (obj->work.blows.hero & 1)];

    WALK_TO(obj, slotObj->body.part->homeX + 0x2000, slotObj->body.part->homeY, obj->baseZ, 0x180);
    play_sound(0x11C, -1);
    obj->state = popple_blows_arrive;
}

void popple_blows_start(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x1B, 0, 0);
        obj->work.blows.hero = mt19937_next() & 1;
        gEffectFollower = NULL;
        contact_list_add_enemy(obj);
        obj->handlers[2] = popple_blows_hit_by_hammer;
        obj->state = popple_blows_run;
    }
}

s32 popple_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = enemy_hit_by_hammer(obj, partner, kind);

    if (result != 0)
    {
        return result;
    }
    sound_stop_song(0x11C);
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->motionSpeed = 0x280;
    obj->flags.bits.absTarget = 1;
    obj->motionStart = result;
    start_motion(obj);
    obj->state = popple_dash_home;
    return 0;
}

s32 popple_dash_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    partner_link_update(obj, partner, 0xFF);
    contact_list_remove(obj);
    obj->posX = obj->target->part->homeX;
    sprite_set_action(obj, 8, 0, 0);
    obj->timer = 2;
    obj->state = popple_dash_stop;
    return 0;
}

void popple_dash_stop(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 0x15, 0, 0);
        obj->state = NULL;
    }
}

void popple_dash_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0x18, 0, 0);
        obj->state = popple_dash_end;
    }
}

void popple_dash_run(struct Actor *obj)
{
    obj->work.drift.moved += 0x1CC;
    obj->posX = obj->work.drift.x - obj->work.drift.moved;
    obj->posY = obj->work.drift.y + (obj->targetY * obj->work.drift.moved) / obj->targetX;
    if ((obj->posX / 0x100) <= -0x20)
    {
        sound_stop_song(0x11C);
        obj->posX = 0x12C00;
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
    {
        obj->work.blows.left = 5;
    }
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
        WALK_TO(obj, obj->target->part->homeX + 0x3000, obj->target->part->homeY, obj->baseZ, 0x280);
        obj->state = egg_hatch_run;
    }
}

s32 egg_roll_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct ActorPart *home;
    u32 slotStatus = hammer_contact_check(obj, partner, kind);

    if (slotStatus != 0)
    {
        return slotStatus;
    }
    contact_list_remove(obj);
    obj->u.dx = obj->posX / 0x100;
    obj->dy = obj->posY / 0x100;
    obj->work.arc.dx = (home = obj->part)->homeX - (obj->u.dx << 8);
    obj->work.arc.dy = home->homeY - (obj->dy << 8);
    obj->targetZ += 0x3000;
    obj->state = egg_roll_back;
    return 0;
}

s32 egg_roll_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    partner_link_update(obj, obj->target, 0xFF);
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
    obj->targetZ = 0x300;
    obj->state = egg_roll_hop;
    return 1;
}

void birdo_volley_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->state = birdo_volley_next;
    }
}

void birdo_volley_turn_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->state = birdo_volley_turn;
    }
}

void birdo_volley_next(struct Actor *obj)
{
    gBirdoVolleyStep++;
    if (gBirdoVolleyStep > 3 || gBirdoVolleyOrders[gBirdoVolleyRow * 6 + gBirdoVolleyStep] == 0xFF)
    {
        sprite_set_action(obj, 8, 0, 0);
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
    obj->work.sequence.row = gBirdoVolleyOrders[gBirdoVolleyStep + gBirdoVolleyRow * 6] + 1;
    obj->state = birdo_volley_turn;
    play_sound(0xD5, -1);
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
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = birdo_inhale_spit_out;
    }
}

void birdo_egg_landed(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        actor_release(obj);
    }
}

void birdo_lay_egg_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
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
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x2B, 0, 0);
        effect_spawn_at(0x201C, BASE_PX(obj), obj);
        obj->state = popple_throw_stand_up;
    }
}

void popple_throw_walk(struct Actor *obj)
{
    sprite_set_action(obj, 0x23, 0, 0);
    WALK_TO(obj, 0x11800, obj->baseY, obj->baseZ, 0x199);
    obj->state = popple_throw_walk_on;
    play_sound(0x11C, -1);
}

void popple_blows_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11C);
        sprite_set_action(obj, 0x1C, 0, 0);
        obj->state = popple_blows_wind_up;
    }
}

void popple_dash_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void popple_dash_gone(struct Actor *obj)
{
    obj->state = NULL;
}

void popple_dash_walk(struct Actor *obj)
{
    sprite_set_action(obj, 0x15, 0, 0);
    WALK_TO(obj, 0x7800, 0x6800, obj->baseZ, 0x100);
    obj->state = popple_dash_arrive;
    play_sound(0x11C, -1);
}

void egg_hatch_run(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[0] = egg_hatch_touch;
        obj->handlers[1] = egg_hatch_hit_by_jump;
        WALK_TO(obj, -0x2000, obj->target->part->homeY, obj->baseZ, 0x280);
        obj->state = egg_hatch_gone;
    }
}

void egg_hatch_start(struct Actor *obj)
{
    sprite_set_action(obj, 5, 0, 0);
    play_sound(0x46, -1);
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
        {
            obj->targetZ = 0x300;
        }
        else
        {
            obj->state = egg_roll_start;
        }
    }
}

void birdo_inhale_spit_out(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        play_sound(0x85, -1);
        effect_spawn_at(0x2061, BASE_PX(obj), obj);
        partner_link_update(obj, obj->target, 0xFF);
        sprite_show(obj->target->sprite);
        obj->target->state = enemy_go_home_when_there;
        obj->state = birdo_inhale_end;
    }
}

void birdo_inhale_approach(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    WALK_TO(obj, obj->target->part->homeX + 0x5000, obj->target->part->homeY, obj->baseZ, 0x180);
    play_sound(0x11B, -1);
    obj->state = birdo_inhale_start;
}

void birdo_lay_egg_start(struct Actor *obj)
{
    sprite_set_action(obj, 5, 0, 0);
    obj->state = birdo_lay_egg_spit;
}

void popple_throw_stand_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void popple_throw_walk_on(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0x24, 0, 0);
        WALK_TO(obj, 0xA800, 0x6800, obj->baseZ, 0x199);
        obj->state = popple_throw_start;
    }
}

void popple_blows_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x1D, 0, 0);
        obj->timer = 5;
        obj->state = popple_blows_hit;
    }
}

void popple_dash_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11C);
        sprite_set_action(obj, 0x16, 0, 0);
        obj->timer = 4;
        obj->state = popple_dash_turn;
    }
}

s32 egg_hatch_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = jump_contact_check(obj);

    if (contact != 0)
    {
        return contact;
    }
    sound_stop_song(0xA7);
    sprite_set_action(obj, 4, 0x40E7, 0);
    obj->motionLeft = contact;
    obj->state = egg_hatch_explode;
    play_sound(0x55, -1);
    return 0;
}

s32 egg_hatch_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0xA7);
    sprite_set_action(obj, 4, 0x40E7, 0);
    obj->motionLeft = 0;
    obj->state = egg_hatch_explode;
    play_sound(0x55, -1);
    return 0;
}

void egg_hatch_gone(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0xA7);
        contact_list_remove(obj);
        part_release(obj->part);
        part_leave_ring(obj->part);
    }
}

void egg_hatch_jump_out(struct Actor *obj)
{
    effect_spawn_at(0x209E, BASE_PX(obj), obj);
    sprite_set_action(obj, 2, 0x40E7, 0);
    obj->work.fall.speed = 0x300;
    obj->work.fall.gravity = 0x33;
    obj->state = egg_hatch_land;
}

void birdo_inhale_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = enemy_go_home_when_there;
        obj->target->state = NULL;
    }
}

void birdo_inhale_start(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11B);
        play_sound(0xD2, -1);
        sprite_set_action(obj, 3, 0, 0);
        obj->timer = 10;
        obj->work.target.count = 10;
        contact_list_add_enemy(obj);
        obj->handlers[0] = birdo_inhale_catch;
        obj->handlers[2] = birdo_inhale_hit_by_hammer;
        obj->state = birdo_inhale_pull;
    }
}

void popple_throw_start(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11C);
        obj->targetZ = 0x14;
        sprite_set_action(obj, 0x25, 0, 0);
        obj->state = popple_throw_release;
    }
}

void egg_hatch_explode(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        effect_spawn_at(0x207A, BASE_PX(obj), obj);
        partner_link_update(obj, obj->target, 0xFF);
        obj->timer = 5;
        obj->state = egg_hatch_explode_end;
    }
}

s32 birdo_inhale_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 slot = enemy_hit_by_hammer(obj, partner, kind);

    if (slot != 0)
    {
        return slot;
    }
    sound_stop_song(0xD2);
    sprite_set_action(obj, 1, 0, 0);
    obj->targetX = 0x3C;
    obj->state = birdo_inhale_hit_wait;
    obj->target->state = enemy_go_home_when_there;
    return 0;
}

s32 birdo_inhale_catch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0xD2);
    if (obj->target->handler68 != NULL)
    {
        obj->target->handler68(obj->target);
    }
    obj->target->state = hero_inhaled_wait;
    sprite_hide(obj->target->sprite);
    obj->state = birdo_inhale_pull;
    return 0;
}

void birdo_inhale_hit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 7, 0, 0);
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
