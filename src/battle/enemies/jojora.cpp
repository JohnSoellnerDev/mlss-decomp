/* Attack of Jojora: her breath freezes the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/jojora.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/sound.h"

/* Of the ice around a hero */
enum JojoraEffect
{
    EFFECT_ICE_CHIPPED = 0xDF,
    EFFECT_ICE_BREAKS = 0xE8 /* five times as many drops */
};

static void jojora_breath_end(struct Actor *obj);
static void ice_block_grow(struct Actor *obj);
static void jojora_breath_inhale(struct Actor *obj);
static void ice_block_land(struct Actor *obj);

static void jojora_breath_walk(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 y;

    sprite_set_action(obj, JOJORA_FLOATS_TO_HEROES, SAME_SPRITE, 0);

    if (mario->side != SIDE_HERO)
        y = luigi->baseY / ONE_PIXEL;
    else if (luigi->side != SIDE_HERO)
        y = mario->baseY / ONE_PIXEL;
    else
        y = (mario->baseY + luigi->baseY) / (2 * ONE_PIXEL);

    path_set_end(obj, obj->target->baseX / ONE_PIXEL + 56, y, 0, 0x100);
    path_set_speed(obj, 0x180);
    play_sound(SE_JOJORA_FLOATS, -1);
    obj->state = jojora_breath_inhale;
}

static void jojora_breath_blow(struct Actor *obj)
{
    s32 slot;

    if (obj->sprite->animDone && obj->sprite->anim == JOJORA_WHIRLS_WAND)
    {
        sprite_set_action(obj, JOJORA_HOLDS_UP_WAND, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
    }

    if (--obj->timer <= 0)
    {
        for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
        {
            struct Actor *hero = &gWorld->slots[slot]->body;

            if (hero->side == SIDE_HERO)
            {
                struct Actor *child = actor_spawn_child(hero, FX_SPRITE_ICE, NULL);

                child->noShadow = 1;
                child->drawDepth = hero->drawDepth - 1;
                child->sprite->scaleY = 2;
                child->state = ice_block_grow;
            }
        }

        obj->timer = 130;
        obj->state = jojora_breath_end;
    }
}

/* Hurts every hero whose ice has reached its full height. */
static void jojora_breath_end(struct Actor *obj)
{
    struct Actor *attachment;
    s32 slot;

    if (--obj->timer > 0)
    {
        struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
        struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

        if (mario->side == SIDE_HERO && mario->child->state != NULL)
            return;
        if (luigi->side == SIDE_HERO && luigi->child->state != NULL)
            return;
    }

    sprite_set_action(obj, JOJORA_FLOATS_BACK, SAME_SPRITE, 0);

    for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
    {
        struct Actor *hero = &gWorld->slots[slot]->body;

        if (hero->side == SIDE_HERO)
        {
            hero->hold = 0;
            attachment = hero->child;
            if (attachment != NULL)
            {
                if (attachment->sprite->scaleY == 0x100)
                {
                    effect_spawn_at(EFFECT_ICE_BREAKS, attachment->baseX / ONE_PIXEL,
                                    attachment->baseY / ONE_PIXEL, attachment->baseZ / ONE_PIXEL, hero);
                    enemy_attack_hit(obj, hero, FACE_UNKNOWN);
                }
                else
                {
                    effect_spawn_at(EFFECT_ICE_CHIPPED, attachment->baseX / ONE_PIXEL,
                                    attachment->baseY / ONE_PIXEL, attachment->baseZ / ONE_PIXEL, hero);
                }

                if (hero->child != NULL)
                    actor_release(hero->child);
            }
        }
    }

    obj->state = enemy_go_home_when_there;
}

/* Each press of the hero's button takes away 24 of the 256 and makes the hero hop. */
static void ice_block_grow(struct Actor *obj)
{
    struct ActorPart *hero;
    u16 scale;
    s32 fullScale;
    u32 button;

    obj->pos.x = obj->part->body.pos.x;
    obj->pos.y = obj->part->body.pos.y;
    obj->pos.z = obj->part->body.pos.z;
    obj->sprite->scaleY += 4;
    scale = obj->sprite->scaleY;

    if (obj->sprite->scaleY > (fullScale = 0x100))
    {
        obj->sprite->scaleY = fullScale;
        obj->state = NULL;
        return;
    }

    hero = obj->part;
    button = (hero->id == PART_ID_MARIO) ? A_BUTTON : B_BUTTON;
    if ((gSys.keys[1].pressed & button) == 0)
        return;
    if ((hero->status & STATUS_NO_TURN) != 0)
        return;

    obj->sprite->scaleY = scale - 24;
    if (obj->sprite->scaleY <= 0)
        obj->sprite->scaleY = 2;

    effect_spawn_at(EFFECT_ICE_CHIPPED, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    path_set_end(obj, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL, obj->pos.z / ONE_PIXEL, fullScale);
    obj->part->body.hold = 0;
    sprite_set_action(&obj->part->body, HERO_JUMP, SAME_SPRITE, 0);
    obj->part->body.hold = 1;
    obj->part->body.pos.z = obj->pos.z += 2 * ONE_PIXEL;

    obj->state = ice_block_land;
}

u32 jojora_breath(struct Actor *obj)
{
    s32 slot;

    for (slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
    {
        if (gWorld->slots[slot]->body.side == SIDE_HERO)
            gWorld->slots[slot]->body.hold = 1;
    }

    obj->state = jojora_breath_walk;
}

static void jojora_breath_inhale(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, JOJORA_WHIRLS_WAND, SAME_SPRITE, 0);
        play_sound(SE_CAST, -1);
        play_sound(SE_INHALE, -1);
        effect_spawn_at(EFFECT_JOJORA_INHALES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 150;

        obj->state = jojora_breath_blow;
    }
}

static void ice_block_land(struct Actor *obj)
{
    s32 height = obj->pos.z - 0xCC;
    struct ActorPart *part;

    if (height < 0)
        height = 0;

    part = obj->part;
    obj->pos.z = height;
    part->body.pos.z = height;

    if (height == 0)
    {
        part->body.hold = 0;
        sprite_set_action(&obj->part->body, HERO_STAND, SAME_SPRITE, 0);
        obj->part->body.hold = 1;
        obj->state = ice_block_grow;
    }
}
