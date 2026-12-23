/* Attack of Jojora: her breath freezes the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/jojora.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/sound.h"

/* The button of the hero the data belongs to. */
#define HERO_BUTTON(data) (((data)->id == PART_ID_MARIO) ? A_BUTTON : B_BUTTON)

void jojora_breath_walk(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 y;

    sprite_set_action(obj, 8, 0, 0);
    if (mario->mode.bits.side != SIDE_HERO)
        y = luigi->baseY / 0x100;
    else if (luigi->mode.bits.side != SIDE_HERO)
        y = mario->baseY / 0x100;
    else
        y = (mario->baseY + luigi->baseY) / 0x200;
    path_set_end(obj, obj->target->baseX / 0x100 + 0x38, y, 0, 0x100);
    path_set_speed(obj, 0x180);
    play_sound(0x99, -1);
    obj->state = jojora_breath_inhale;
}

void jojora_breath_blow(struct Actor *obj)
{
    s32 slot;

    if (obj->sprite->flags.bits.animDone && obj->sprite->anim == 9)
    {
        PLAY_LOOP(obj, 10);
    }
    if (--obj->timer <= 0)
    {
        for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
        {
            struct Actor *hero = &gWorld->slots[slot]->body;

            if (hero->mode.bits.side == SIDE_HERO)
            {
                struct Actor *child = actor_spawn_child(hero, 0x208E, NULL);

                child->flags.bits.noShadow = 1;
                child->drawDepth = hero->drawDepth - 1;
                child->sprite->scaleY = 2;
                child->state = ice_block_grow;
            }
        }
        obj->timer = 0x82;
        obj->state = jojora_breath_end;
    }
}

/* Hurts every hero whose ice has reached its full height. */
void jojora_breath_end(struct Actor *obj)
{
    struct Actor *attachment;
    s32 slot;

    if (--obj->timer > 0)
    {
        struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
        struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

        if (mario->mode.bits.side == SIDE_HERO && mario->child->state != NULL)
            return;
        if (luigi->mode.bits.side == SIDE_HERO && luigi->child->state != NULL)
            return;
    }
    sprite_set_action(obj, 0xB, 0, 0);
    for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
    {
        struct Actor *hero = &gWorld->slots[slot]->body;

        if (hero->mode.bits.side == SIDE_HERO)
        {
            hero->mode.bits.hold = 0;
            attachment = hero->child;
            if (attachment != NULL)
            {
                if (attachment->sprite->scaleY == 0x100)
                {
                    effect_spawn_at(0xE8, BASE_PX(attachment), hero);
                    enemy_attack_hit(obj, hero, 0xFF);
                }
                else
                {
                    effect_spawn_at(0xDF, BASE_PX(attachment), hero);
                }
                if (hero->child != NULL)
                    actor_release(hero->child);
            }
        }
    }
    obj->state = enemy_go_home_when_there;
}

/* Each press of the hero's button takes away 24 of the 256 and makes the hero hop. */
void ice_block_grow(struct Actor *obj)
{
    struct ActorPart *hero;
    u16 scale;
    s32 fullScale;
    u32 button;

    obj->posX = obj->part->body.posX;
    obj->posY = obj->part->body.posY;
    obj->posZ = obj->part->body.posZ;
    obj->sprite->scaleY += 4;
    scale = obj->sprite->scaleY;
    if (obj->sprite->scaleY > (fullScale = 0x100))
    {
        obj->sprite->scaleY = fullScale;
        obj->state = NULL;
        return;
    }
    hero = obj->part;
    button = HERO_BUTTON(hero);
    if ((gSys.keys[1].pressed & button) == 0)
        return;
    if ((hero->status & STATUS_NO_TURN) != 0)
        return;
    obj->sprite->scaleY = scale - 0x18;
    if (obj->sprite->scaleY <= 0)
        obj->sprite->scaleY = 2;
    effect_spawn_at(0xDF, BASE_PX(obj), obj);
    path_set_end(obj, POS_PX(obj), fullScale);
    obj->part->body.mode.bits.hold = 0;
    sprite_set_action(&obj->part->body, 5, 0, 0);
    obj->part->body.mode.bits.hold = 1;
    obj->part->body.posZ = obj->posZ += 0x200;
    obj->state = ice_block_land;
}

void ice_block_land(struct Actor *obj)
{
    s32 height = obj->posZ - 0xCC;
    struct ActorPart *part;

    if (height < 0)
        height = 0;
    part = obj->part;
    obj->posZ = height;
    part->body.posZ = height;
    if (height == 0)
    {
        part->body.mode.bits.hold = 0;
        sprite_set_action(&obj->part->body, 0, 0, 0);
        obj->part->body.mode.bits.hold = 1;
        obj->state = ice_block_grow;
    }
}

void jojora_breath_inhale(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        play_sound(0x118, -1);
        play_sound(0x127, -1);
        effect_spawn_at(0x1E8A, BASE_PX(obj), obj);
        obj->timer = 0x96;
        obj->state = jojora_breath_blow;
    }
}

u32 jojora_breath(struct Actor *obj)
{
    s32 slot;

    for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
    {
        if (gWorld->slots[slot]->body.mode.bits.side == SIDE_HERO)
            gWorld->slots[slot]->body.mode.bits.hold = 1;
    }
    obj->state = jojora_breath_walk;
}
