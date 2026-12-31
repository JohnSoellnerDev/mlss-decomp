/* Attack of the Yo Bro: the yo-yo. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/yo_bro.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "system/sound.h"

enum YoBroAction
{
    YO_BRO_THROWS_RED = 4,
    YO_BRO_WAITS_FOR_RED = 5,
    YO_BRO_CATCHES_RED = 6,

    YO_BRO_THROWS_GREEN = 7,
    YO_BRO_WAITS_FOR_GREEN = 8,
    YO_BRO_CATCHES_GREEN = 9,
    YO_BRO_HOLDS_OUT_RED = 10, /* and takes it back */
    YO_BRO_HOLDS_OUT_GREEN = 11,

    YO_BRO_WHIRLS_RED = 15,
    YO_BRO_WHIRLS_GREEN = 16,
    YO_BRO_FEINTS_RED = 17, /* whirls it the other way round */
    YO_BRO_FEINTS_GREEN = 18
};

enum YoyoAction
{
    YOYO_FLIES = 0,
    YOYO_GRINDS = 1 /* spins on the ground, sparks fly */
};

enum YoBroSprite
{
    SPRITE_RED_YOYO = 0x40A7,   /* for Mario */
    SPRITE_GREEN_YOYO = 0x40A8, /* for Luigi */
    SPRITE_YOYO_STRING = 0x40A9 /* one link */
};

enum YoBroEffect
{
    EFFECT_YOYO_GRINDS_AT_MARIO = 0x20CD, /* four white sparks */
    EFFECT_YOYO_GRINDS_AT_LUIGI = 0x20D5
};

enum YoBroSound
{
    SE_YOYO_GRINDS = 0x41 /* until it is stopped */
};

#define YOYO_STRING_NODES 5

static void yo_bro_yoyo_wind_up(struct Actor *obj);
static void yo_bro_yoyo_swing(struct Actor *obj);
static void yo_bro_yoyo_catch(struct Actor *obj);
static void yo_bro_yoyo_end(struct Actor *obj);
static void yo_bro_yoyo_feint(struct Actor *obj);
static void yo_bro_yoyo_feint_end(struct Actor *obj);
static void yoyo_start(struct Actor *obj);
static void yoyo_fly(struct Actor *obj);
static void yoyo_turn(struct Actor *obj);
static void yoyo_return(struct Actor *obj);
static s32 yoyo_on_jump(struct Actor *obj, struct Actor *partner, s32 face);
static void yoyo_string_update(struct Actor *obj);

/* The yo-yo, and the string between it and his hand, which is drawn at several places. */
static void yo_bro_yoyo_throw(struct Actor *obj)
{
    struct Actor *yoyo;
    struct Actor *string;
    struct SpriteNode *tail;
    s32 i;

    if (obj->sprite->animDone)
    {
        sprite_set_action(
            obj, -obj->target->part->id != -PART_ID_MARIO ? YO_BRO_WAITS_FOR_GREEN : YO_BRO_WAITS_FOR_RED,
            SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        yoyo = actor_spawn_child(
            obj, -obj->target->part->id != -PART_ID_MARIO ? SPRITE_GREEN_YOYO : SPRITE_RED_YOYO, NULL);
        yoyo->posX = yoyo->baseX = obj->baseX - 27 * ONE_PIXEL;
        yoyo->posY = yoyo->baseY = obj->baseY + 2 * ONE_PIXEL;
        yoyo->posZ = yoyo->baseZ = obj->baseZ + 15 * ONE_PIXEL;
        yoyo->drawDepth = obj->drawDepth - 1;
        yoyo->state = yoyo_start;
        yoyo->shadow = 1;

        string = actor_spawn(obj->part, SPRITE_YOYO_STRING, obj->baseX / ONE_PIXEL - 14,
                             obj->baseY / ONE_PIXEL - 1, obj->baseZ / ONE_PIXEL + 16, obj->sprite->flipX, 1);
        yoyo->child = string;
        sprite_set_action(string, ONLY_ACTION, SAME_SPRITE, 0);
        string->state = yoyo_string_update;
        string->shadow = 0;

        /* the string itself counts as the node before the first */
        tail = (struct SpriteNode *)&string->nodes;

        string->node = draw_node_take();
        string->node->sprite = string->sprite;
        string->node->chain = (struct SpriteNode *)&string->nodes;

        for (i = 0; i < YOYO_STRING_NODES; i++)
        {
            tail = tail->next = sprite_node_alloc(string->posX, string->posY, string->posZ);
        }

        tail->next = NULL;
        obj->state = yo_bro_yoyo_catch;
    }
}

/* Yo Bro throws his yo-yo at the bro, who has to jump over it. With an argument he only pretends to. */
u32 yo_bro_yoyo_start(struct Actor *obj)
{
    obj->state = obj->work[PICK_VARIANT] != 0 ? yo_bro_yoyo_feint : yo_bro_yoyo_wind_up;
    return 1;
}

static void yo_bro_yoyo_wind_up(struct Actor *obj)
{
    sprite_set_action(obj, -obj->target->part->id != -PART_ID_MARIO ? YO_BRO_WHIRLS_GREEN : YO_BRO_WHIRLS_RED,
                      SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = yo_bro_yoyo_swing;
    play_sound(SE_THROW_RELEASE, -1);
}

static void yo_bro_yoyo_swing(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj,
                          -obj->target->part->id != -PART_ID_MARIO ? YO_BRO_THROWS_GREEN : YO_BRO_THROWS_RED,
                          SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = yo_bro_yoyo_throw;
        sound_stop_song(SE_THROW_RELEASE);
    }
}

/* Waits until the yo-yo is back. */
static void yo_bro_yoyo_catch(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(
            obj, -obj->target->part->id != -PART_ID_MARIO ? YO_BRO_CATCHES_GREEN : YO_BRO_CATCHES_RED,
            SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = yo_bro_yoyo_end;
    }
}

static void yo_bro_yoyo_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}

static void yo_bro_yoyo_feint(struct Actor *obj)
{
    sprite_set_action(obj, -obj->target->part->id != -PART_ID_MARIO ? YO_BRO_FEINTS_GREEN : YO_BRO_FEINTS_RED,
                      SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = yo_bro_yoyo_feint_end;
}

static void yo_bro_yoyo_feint_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(
            obj, -obj->target->part->id != -PART_ID_MARIO ? YO_BRO_HOLDS_OUT_GREEN : YO_BRO_HOLDS_OUT_RED,
            SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = yo_bro_yoyo_end;
    }
}

static void yoyo_start(struct Actor *obj)
{
    struct ActorPart *part = obj->target->part;

    path_set_end(obj, part->homeX / ONE_PIXEL, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL + 4, 0x100);
    path_set_speed(obj, 0x300);
    obj->drawDepth = part->body.drawDepth - 1;
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_JUMP] = yoyo_on_jump;
    obj->state = yoyo_fly;
    play_sound(SE_THROW_RELEASE, -1);
}

static void yoyo_fly(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, YOYO_GRINDS, SAME_SPRITE, 0);
        path_set_frames(obj, 4);
        effect_spawn_at(-obj->target->part->id != -PART_ID_MARIO ? EFFECT_YOYO_GRINDS_AT_LUIGI
                                                                 : EFFECT_YOYO_GRINDS_AT_MARIO,
                        obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj);
        obj->state = yoyo_turn;
        sound_stop_song(SE_THROW_RELEASE);
        play_sound(SE_YOYO_GRINDS, -1);
    }
}

/* At the bro it stays for a moment before it goes back. */
static void yoyo_turn(struct Actor *obj)
{
    struct Actor *src;

    if (!path_advance(obj))
    {
        src = &obj->part->body;
        path_set_end(obj, src->baseX / ONE_PIXEL - 27, src->baseY / ONE_PIXEL + 2,
                     src->baseZ / ONE_PIXEL + 15, 0x100);
        path_set_speed(obj, 0x600);
        sprite_set_action(obj, YOYO_FLIES, SAME_SPRITE, 0);
        obj->state = yoyo_return;
        sound_stop_song(SE_YOYO_GRINDS);
    }
}

static void yoyo_return(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        actor_release(obj->child);
        actor_release(obj);
    }
}

/* A jump does not stop it. */
static s32 yoyo_on_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    return CONTACT_HITS;
}

/* Spreads the pieces of the string evenly between the hand and the yo-yo. */
static void yoyo_string_update(struct Actor *obj)
{
    struct ActorPart *part;
    struct SpriteNode *anchor;
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    s32 targetY;
    s32 stepX;
    s32 stepY;
    s32 stepZ;
    struct SpriteNode *node;
    s32 i;

    part = obj->part;
    node = (struct SpriteNode *)&(&part->body)->nodes;
    anchor = (struct SpriteNode *)&part->body.child->nodes;
    baseX = node->x - 14 * ONE_PIXEL;
    targetY = node->y;
    baseY = targetY - ONE_PIXEL;
    baseZ = node->z + 16 * ONE_PIXEL;
    stepX = anchor->x - baseX;
    targetY += ONE_PIXEL;

    stepY = anchor->y - targetY;
    stepZ = anchor->z - baseZ;
    for (node = (struct SpriteNode *)&obj->nodes, i = 1; node != NULL; node = node->next, i++)
    {
        node->x = (stepX * i) / (YOYO_STRING_NODES + 1) + baseX;
        node->y = (stepY * i) / (YOYO_STRING_NODES + 1) + baseY;
        node->z = (stepZ * i) / (YOYO_STRING_NODES + 1) + baseZ;
    }
}
