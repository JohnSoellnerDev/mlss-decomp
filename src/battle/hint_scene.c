/* The scene in which one bro has found out the advanced form of a bros attack and tells the other. */

#include "global.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_steps.h"
#include "battle/hint_scene.h"
#include "battle/turn.h"
#include "gfx/sprite.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "struct/world.h"
#include "system/sound.h"

struct Actor;

/* Actions of SPRITE_EMOTE; gEmoteDurations has their times */
enum HintEmote
{
    EMOTE_NOTICES = 0,
    EMOTE_ASKS = 1,
    EMOTE_IDEA = 3
};

/* Puts an emote over a bro; it stops at its last picture. */
#define EMOTE_OVER_BRO(emote, bro)                                                  \
    (emote)->x = TO_PIXELS((bro)->baseX);                                           \
    (emote)->y = ((bro)->baseY - (bro)->baseZ) / 0x100 + (bro)->ofsY - (bro)->ofsZ; \
    (emote)->flags.mode = ANIM_HOLD_LAST;

/* The first bro has an idea. */
void hint_scene_notice(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (!(u8)is_unpacking())
    {
        struct ActorPart *hero = gWorld->slots[gWorld->soloCount + SLOT_MARIO];
        struct Actor *pose = &hero->body;
        struct Sprite *emote;

        sprite_set_action(&hero->body, HINT_THINK, gWorld->soloCount ? SPRITE_LUIGI_HINT : SPRITE_MARIO_HINT,
                          0);
        emote = sprite_create(SPRITE_EMOTE, EMOTE_IDEA, 2, 0);
        owner->obj = emote;
        sprite_show(emote);
        EMOTE_OVER_BRO(emote, pose)
        owner->timer = gEmoteDurations[EMOTE_IDEA];
        owner->fn = hint_scene_other_turns;
        play_sound(gWorld->soloCount ? SE_LUIGI_THANKS : SE_MARIO_HAS_IDEA, -1);
    }
}

/* The other bro turns to him. */
void hint_scene_other_turns(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_hide(owner->obj);
        sprite_set_action(&gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body,
                          gWorld->brosCount ? LOOK_BACK_RIGHT : LOOK_FRONT,
                          gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK, 0);
        owner->timer = 0x10;
        enter_task_state(owner, hint_scene_other_asks);
    }
}

/* The other bro asks. */
void hint_scene_other_asks(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct ActorPart *hero = gWorld->slots[gWorld->brosCount + SLOT_MARIO];
        struct Actor *pose = &hero->body;
        struct Sprite *emote = owner->obj;

        sprite_set_anim(emote, EMOTE_ASKS, -1, NULL, 0);
        sprite_show(emote);
        EMOTE_OVER_BRO(emote, pose)
        owner->timer = gEmoteDurations[EMOTE_ASKS];
        owner->fn = hint_scene_asked;
        play_sound(SE_QUESTION, -1);
    }
}

/* The first bro says what he has found out, in a speech bubble of the language */
void hint_scene_tell(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Actor *body = &gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body;
        struct Sprite *emote = owner->obj;

        sprite_set_action(body, HINT_TELL, 0, 0);
        body->sprite->flags.mode = ANIM_HOLD_LAST;
        switch (gSys.lang)
        {
        case LANG_ENGLISH:
            hidden_sprite_set_id(emote, SPRITE_WORD_ADVANCE);
            break;
        case LANG_FRENCH:
            hidden_sprite_set_id(emote, SPRITE_WORD_ADVANCE_FRENCH);
            break;
        case LANG_GERMAN:
            hidden_sprite_set_id(emote, SPRITE_WORD_ADVANCE_GERMAN);
            break;
        case LANG_ITALIAN:
            hidden_sprite_set_id(emote, SPRITE_WORD_ADVANCE_ITALIAN);
            break;
        case LANG_SPANISH:
            hidden_sprite_set_id(emote, SPRITE_WORD_ADVANCE_SPANISH);
            break;
        }
        sprite_set_anim(emote, WORD_ADVANCE_PICTURE, -1, NULL, 0);
        sprite_show(emote);
        EMOTE_OVER_BRO(emote, body)
        play_sound(SE_ADVANCE, -1);
        owner->timer = 0x40;
        enter_task_state(owner, hint_scene_told);
    }
}

/* The other bro does not get it at once. */
void hint_scene_other_wonders(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct ActorPart *hero = gWorld->slots[gWorld->brosCount + SLOT_MARIO];
        struct Actor *pose = &hero->body;
        struct Sprite *emote = owner->obj;

        hidden_sprite_set_id(emote, SPRITE_EMOTE);
        sprite_set_anim(emote, EMOTE_NOTICES, -1, NULL, 0);
        sprite_show(emote);
        EMOTE_OVER_BRO(emote, pose)
        owner->timer = gEmoteDurations[EMOTE_NOTICES];
        owner->fn = hint_scene_other_gets_it;
        play_sound(SE_NOTICE, -1);
    }
}

/* Now he has understood. */
void hint_scene_other_gets_it(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Actor *hero;

        hidden_sprite_release(owner->obj);
        hero = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
        sprite_set_action(hero, HINT_CHEER, gWorld->brosCount ? SPRITE_LUIGI_HINT : SPRITE_MARIO_HINT, 0);
        hero->sprite->flags.mode = ANIM_HOLD_LAST;
        owner->fn = hint_scene_cheer;
        play_sound(gWorld->brosCount ? SE_LUIGI_CHEERS : SE_MARIO_CHEERS, -1);
    }
}

/* Both are happy. */
void hint_scene_cheer(struct TaskNode *owner)
{
    struct Actor *body;

    body = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
    if (body->sprite->flags.animDone)
    {
        sprite_set_action(body, gWorld->brosCount ? LOOK_BACK_RIGHT : LOOK_FRONT,
                          gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK, 0);
        body = &gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body;
        sprite_set_action(body, HINT_CHEER, 0, 0);
        body->sprite->flags.mode = ANIM_HOLD_LAST;
        owner->fn = hint_scene_cheer_end;
        play_sound(SE_BRO_HURRY, -1);
    }
}

/* They go back to their fighting stance, and the next turn starts. */
void hint_scene_end(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_set_action(&gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body, -1, -1, 0);
        sprite_set_action(&gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body, -1, -1, 0);
        gWorld->displayFlags.perfect = 0;
        owner->fn = turn_check_sides;
    }
}
