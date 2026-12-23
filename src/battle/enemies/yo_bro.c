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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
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
    SPRITE_RED_YOYO = 0x40A7, /* for Mario */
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

/* The action (or the sprite) for the bro it attacks. */
#define FOR_BRO(obj, mario, luigi) (-(obj)->target->part->id != -PART_ID_MARIO ? (luigi) : (mario))

#define YOYO_STRING_NODES 5

/* The yo-yo, and the string between it and his hand, which is drawn at several places. */
void yo_bro_yoyo_throw(struct Actor *obj)
{
    struct Actor *yoyo;
    struct Actor *string;
    struct SpriteNode *tail;
    struct SpriteNode *node;
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, FOR_BRO(obj, YO_BRO_WAITS_FOR_RED, YO_BRO_WAITS_FOR_GREEN));
        yoyo = actor_spawn_child(obj, FOR_BRO(obj, SPRITE_RED_YOYO, SPRITE_GREEN_YOYO), NULL);
        yoyo->posX = yoyo->baseX = obj->baseX - PIXELS(27);
        yoyo->posY = yoyo->baseY = obj->baseY + PIXELS(2);
        yoyo->posZ = yoyo->baseZ = obj->baseZ + PIXELS(15);
        yoyo->drawDepth = obj->drawDepth - 1;
        yoyo->state = yoyo_start;
        yoyo->showFlags.shadow = 1;
        string =
            actor_spawn(obj->part, SPRITE_YOYO_STRING, TO_PIXELS(obj->baseX) - 14, TO_PIXELS(obj->baseY) - 1,
                        TO_PIXELS(obj->baseZ) + 16, obj->sprite->oam.flipX, 1);
        yoyo->child = string;
        sprite_set_action(string, ONLY_ACTION, 0, 0);
        string->state = yoyo_string_update;
        string->showFlags.shadow = 0;
        /* the string itself counts as the node before the first */
        tail = ACTOR_NODE(string);
        DRAW_AT_NODES(string);
        for (i = 0; i < YOYO_STRING_NODES; i++)
        {
            node = sprite_node_alloc(string->posX, string->posY, string->posZ);
            tail->next = node;
            tail = node;
        }
        tail->next = NULL;
        obj->state = yo_bro_yoyo_catch;
    }
}

/* Spreads the pieces of the string evenly between the hand and the yo-yo. */
void yoyo_string_update(struct Actor *obj)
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
    node = ACTOR_NODE(&part->body);
    anchor = ACTOR_NODE(part->body.child);
    baseX = node->x - PIXELS(14);
    targetY = node->y;
    baseY = targetY - ONE_PIXEL;
    baseZ = node->z + PIXELS(16);
    stepX = anchor->x - baseX;
    targetY += ONE_PIXEL;
    stepY = anchor->y - targetY;
    stepZ = anchor->z - baseZ;
    for (node = ACTOR_NODE(obj), i = 1; node != NULL; node = node->next, i++)
    {
        node->x = (stepX * i) / (YOYO_STRING_NODES + 1) + baseX;
        node->y = (stepY * i) / (YOYO_STRING_NODES + 1) + baseY;
        node->z = (stepZ * i) / (YOYO_STRING_NODES + 1) + baseZ;
    }
}

void yoyo_start(struct Actor *obj)
{
    struct ActorPart *part = obj->target->part;

    path_set_end(obj, TO_PIXELS(part->homeX), TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ) + 4, 0x100);
    path_set_speed(obj, 0x300);
    obj->drawDepth = part->body.drawDepth - 1;
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_JUMP] = yoyo_on_jump;
    obj->state = yoyo_fly;
    play_sound(SE_THROW_RELEASE, -1);
}

/* Waits until the yo-yo is back. */
void yo_bro_yoyo_catch(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        PLAY_ONCE(obj, FOR_BRO(obj, YO_BRO_CATCHES_RED, YO_BRO_CATCHES_GREEN));
        obj->state = yo_bro_yoyo_end;
    }
}

/* Yo Bro throws his yo-yo at the bro, who has to jump over it. With an argument he only pretends to. */
u32 yo_bro_yoyo_start(struct Actor *obj)
{
    obj->state = obj->work.pick.variant != 0 ? yo_bro_yoyo_feint : yo_bro_yoyo_wind_up;
    return 1;
}

/* A jump does not stop it. */
s32 yoyo_on_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    return CONTACT_HITS;
}

void yoyo_fly(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, YOYO_GRINDS, 0, 0);
        path_set_frames(obj, 4);
        effect_spawn_at(FOR_BRO(obj, EFFECT_YOYO_GRINDS_AT_MARIO, EFFECT_YOYO_GRINDS_AT_LUIGI), BASE_PX(obj),
                        obj);
        obj->state = yoyo_turn;
        sound_stop_song(SE_THROW_RELEASE);
        play_sound(SE_YOYO_GRINDS, -1);
    }
}

void yo_bro_yoyo_feint(struct Actor *obj)
{
    PLAY_ONCE(obj, FOR_BRO(obj, YO_BRO_FEINTS_RED, YO_BRO_FEINTS_GREEN));
    obj->state = yo_bro_yoyo_feint_end;
}

void yo_bro_yoyo_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        ATTACK_OVER(obj);
    }
}

void yo_bro_yoyo_wind_up(struct Actor *obj)
{
    PLAY_ONCE(obj, FOR_BRO(obj, YO_BRO_WHIRLS_RED, YO_BRO_WHIRLS_GREEN));
    obj->state = yo_bro_yoyo_swing;
    play_sound(SE_THROW_RELEASE, -1);
}

/* At the bro it stays for a moment before it goes back. */
void yoyo_turn(struct Actor *obj)
{
    struct Actor *src;

    if (!path_advance(obj))
    {
        src = &obj->part->body;
        path_set_end(obj, TO_PIXELS(src->baseX) - 27, TO_PIXELS(src->baseY) + 2, TO_PIXELS(src->baseZ) + 15,
                     0x100);
        path_set_speed(obj, 0x600);
        sprite_set_action(obj, YOYO_FLIES, 0, 0);
        obj->state = yoyo_return;
        sound_stop_song(SE_YOYO_GRINDS);
    }
}

void yo_bro_yoyo_feint_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, FOR_BRO(obj, YO_BRO_HOLDS_OUT_RED, YO_BRO_HOLDS_OUT_GREEN));
        obj->state = yo_bro_yoyo_end;
    }
}

void yo_bro_yoyo_swing(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, FOR_BRO(obj, YO_BRO_THROWS_RED, YO_BRO_THROWS_GREEN));
        obj->state = yo_bro_yoyo_throw;
        sound_stop_song(SE_THROW_RELEASE);
    }
}

void yoyo_return(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        actor_release(obj->child);
        actor_release(obj);
    }
}
