/* Attack of Jojora: her breath freezes the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/jojora.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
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

static void jojora_breath_end(Actor *obj);
static void ice_block_grow(Actor *obj);
static void jojora_breath_inhale(Actor *obj);
static void ice_block_land(Actor *obj);

static void jojora_breath_walk(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 y;

    sprite_set_action(obj, JOJORA_FLOATS_TO_HEROES, SAME_SPRITE, 0);

    if (mario->side != SIDE_HERO)
        y = luigi->baseY / ONE_PIXEL;
    else if (luigi->side != SIDE_HERO)
        y = mario->baseY / ONE_PIXEL;
    else
        y = (mario->baseY + luigi->baseY) / (2 * ONE_PIXEL);

    path_set_end(obj, obj->target->baseX / ONE_PIXEL + 56, y, 0, Q8(1.0));
    path_set_speed(obj, Q8(1.5));
    play_sound(SE_JOJORA_FLOATS, -1);
    obj->state = jojora_breath_inhale;
}

/* Jojora blows its ice breath: when the timer has run out, an ice block grows over each hero. */
static void jojora_breath_blow(Actor *obj)
{
    if (obj->sprite->animDone && obj->sprite->anim == JOJORA_WHIRLS_WAND)
    {
        sprite_set_action(obj, JOJORA_HOLDS_UP_WAND, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
    }

    /* the breath comes once the timer has run out */
    if (--obj->timer <= 0)
    {
        /* every hero who is still in the fight gets an ice block */
        for (s32 slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
        {
            Actor *hero = &gWorld->slots[slot]->body;

            if (hero->side == SIDE_HERO)
            {
                Actor *child = actor_spawn_child(hero, FX_SPRITE_ICE, NULL);

                child->noShadow = 1;
                child->drawDepth = hero->drawDepth - 1;
                child->sprite->scaleY = 2;
                child->state = ice_block_grow;
            }
        }

        /* the rest before the next breath */
        obj->timer = 130;
        obj->state = jojora_breath_end;
    }
}

/* Hurts every hero whose ice has reached its full height. */
static void jojora_breath_end(Actor *obj)
{
    /* the breath waits while the timer runs and a hero's ice is still growing */
    if (--obj->timer > 0)
    {
        Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
        Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

        if (mario->side == SIDE_HERO && mario->child->state != NULL)
            return;
        if (luigi->side == SIDE_HERO && luigi->child->state != NULL)
            return;
    }

    /* Jojora floats back, then each hero is checked */
    sprite_set_action(obj, JOJORA_FLOATS_BACK, SAME_SPRITE, 0);

    for (s32 slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
    {
        Actor *hero = &gWorld->slots[slot]->body;

        if (hero->side == SIDE_HERO)
        {
            hero->hold = 0;

            if (hero->child != NULL)
            {
                /* ice at full height breaks and hurts the hero; smaller ice only chips */
                if (hero->child->sprite->scaleY == Q8(1.0))
                {
                    effect_spawn_at(EFFECT_ICE_BREAKS, hero->child->baseX / ONE_PIXEL,
                                    hero->child->baseY / ONE_PIXEL, hero->child->baseZ / ONE_PIXEL, hero);
                    enemy_attack_hit(obj, hero, FACE_UNKNOWN);
                }
                else
                {
                    effect_spawn_at(EFFECT_ICE_CHIPPED, hero->child->baseX / ONE_PIXEL,
                                    hero->child->baseY / ONE_PIXEL, hero->child->baseZ / ONE_PIXEL, hero);
                }

                if (hero->child != NULL)
                    actor_release(hero->child);
            }
        }
    }

    obj->state = enemy_go_home_when_there;
}

/* Each press of the hero's button takes away 24 of the 256 and makes the hero hop. */
static void ice_block_grow(Actor *obj)
{
    s32 fullScale;

    /* the block moves with its hero, and grows 4 of the 256 each frame */
    obj->pos.x = obj->part->body.pos.x;
    obj->pos.y = obj->part->body.pos.y;
    obj->pos.z = obj->part->body.pos.z;
    obj->sprite->scaleY += 4;
    u16 scale = obj->sprite->scaleY;

    /* at full height the ice is done */
    if (obj->sprite->scaleY > (fullScale = Q8(1.0)))
    {
        obj->sprite->scaleY = fullScale;
        obj->state = NULL;
        return;
    }

    /* the press that breaks the ice: A for Mario, B for Luigi */
    u32 button = (obj->part->id == PART_ID_MARIO) ? A_BUTTON : B_BUTTON;
    if ((gSys.keys[KEY_SLOT_GAME].pressed & button) == 0)
        return;
    if ((obj->part->status & STATUS_NO_TURN) != 0)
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

bool jojora_breath(Actor *obj)
{
    for (s32 slot = SLOT_MARIO; slot <= SLOT_LUIGI; slot++)
    {
        if (gWorld->slots[slot]->body.side == SIDE_HERO)
            gWorld->slots[slot]->body.hold = 1;
    }

    obj->state = jojora_breath_walk;
}

static void jojora_breath_inhale(Actor *obj)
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

static void ice_block_land(Actor *obj)
{
    s32 height = obj->pos.z - 0xCC;

    if (height < 0)
        height = 0;

    ActorPart *part = obj->part;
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
