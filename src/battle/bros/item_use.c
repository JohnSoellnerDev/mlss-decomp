/* The use of an item in battle: drinks and food thrown to one bro or both, and the mushroom that revives a
 * bro. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/item_use.h"
#include "battle/bros/pair_start.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "menu/gear.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* From a picture of Mario to the same one of Luigi */
#define LUIGI_PICTURES (SPRITE_LUIGI_ITEM - SPRITE_MARIO_ITEM)

/* An action of a bro, with the picture as Luigi has it. If the bro is in play, or (BRO_ANSWER) can move,
 * too */
#define BRO_PLAY(bro, action, luigiPicture)     \
    if ((bro)->mode.side == SIDE_HERO)          \
    {                                           \
        s32 picture = luigiPicture;             \
                                                \
        if ((bro) == mario)                     \
            picture -= LUIGI_PICTURES;          \
        PLAY_SPRITE_ONCE(bro, action, picture); \
    }

#define BRO_ANSWER(bro, action, luigiPicture)                                         \
    if (((bro)->part->status & STATUS_NO_TURN) == 0 && (bro)->mode.side == SIDE_HERO) \
    {                                                                                 \
        s32 picture = luigiPicture;                                                   \
                                                                                      \
        if ((bro) == mario)                                                           \
            picture -= LUIGI_PICTURES;                                                \
        PLAY_SPRITE_ONCE(bro, action, picture);                                       \
    }

/* A bro says thanks for something that heals. */
#define BRO_SAY_THANKS(bro)              \
    if (bro->part->id == PART_ID_MARIO)  \
        play_sound(SE_MARIO_THANKS, -1); \
    if (bro->part->id == PART_ID_LUIGI)  \
    {                                    \
        play_sound(SE_LUIGI_THANKS, -1); \
    }

/* A helping for the target, and one for the other bro, too, if the item is for both. The one who is served
 * first comes last in the chain. */
#define ITEM_SERVE(self, target, mario, luigi, picture) \
    for (served = 0; served < 2; served++)              \
    {                                                   \
        food = actor_spawn_child(self, picture, NULL);  \
        food->showFlags.shadow = 1;                     \
        food->posX += FIXED(16);                        \
        food->baseX = food->posX;                       \
        food->baseY = food->posY;                       \
        food->posZ += FIXED(16);                        \
        food->baseZ = food->posZ;                       \
                                                        \
        if (gWorld->usedItem->forBoth == 0)             \
            break;                                      \
                                                        \
        target = (target == mario) ? luigi : mario;     \
        self->target = target;                          \
        if (target->mode.side != SIDE_HERO)             \
            break;                                      \
    }

/* The effect of an item, over the one who got it */
#define ITEM_SPAWN_EFFECT(effect, target)                                         \
    effect_spawn_at(effect, TO_PIXELS(target->posX), TO_PIXELS(target->posY) + 2, \
                    TO_PIXELS(target->posZ) - 2, target)

/* ==========================================================================
 * Using an item
 * ========================================================================== */

/* The food flies on to the head of the one who eats it. */
static inline void food_jump_to(struct Actor *food, struct Actor *eater, struct Actor *target)
{
    s32 aimX = AIM_X(eater) + 4;
    s32 aimY = AIM_Y(eater);
    s32 top;

    path_set_end(food, aimX, aimY, AIM_Z(eater) - 8, -1);
    if (eater == &eater->part->body)
    {
        top = eater->ofsZ;
    }
    else
    {
        actor_load_touch_box(eater, 0);
        top = eater->boxMaxZ;
    }

    top += TO_PIXELS(target->baseZ);
    top += DIV(1600, top * top / 64 + 40);
    food->arcHeight = top;
    path_set_jump_speed(food, FIXED(4.5));
}

/* Food in the air goes on to its eater (Actor.target). */
#define FOOD_FLY_ON(self, food, eater)       \
    if (self == eater)                       \
    {                                        \
        if (ACTOR_ACTIVE(food))              \
            food_jump_to(food, self, eater); \
    }                                        \
    else if (ACTOR_ACTIVE(food))             \
    {                                        \
        food_jump_to(food, eater, eater);    \
    }

u32 item_use_start(struct Actor *self)
{
    START_HERO_ATTACK(self, item_use_bros_go_home);
    return 1;
}

void item_use_bros_go_home(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->mode.side == SIDE_HERO)
    {
        HERO_RETURN_HOME(mario, FIXED(2));
    }

    if (luigi->mode.side == SIDE_HERO)
    {
        HERO_RETURN_HOME(luigi, FIXED(2));
    }

    self->savedState = item_use_get_ready;
}

void item_use_get_ready(struct Actor *self)
{
    HERO_START_PATH(self, 8);
    self->state = item_use_choose;
}

void item_use_choose(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    const struct ItemEntry *item;

    path_advance_flagged(self);
    if (self->flags.arrived)
    {
        item = gWorld->usedItem;
        if (item->kind == ITEM_KIND_REVIVE)
        {
            revive_jump_to_bro(self);
        }
        else if (item->icon == 2)
        {
            item_open_drink(self);
        }
        else
        {
            BRO_PLAY(self, ITEM_HOLD_OUT, SPRITE_LUIGI_ITEM);
            self->state = item_throw_food;
        }
    }
}

/* One helping for the target, or two for both bros, the last one in the chain first */
void item_throw_food(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *food;
    s32 served;
    struct ActorMode *mode;

    if (self->sprite->flags.animDone)
    {
        ITEM_SERVE(self, target, mario, luigi, SPRITE_ITEM + gWorld->usedItem->icon);

        switch (gWorld->usedItem->icon)
        {
        case 13:
        case 14:
            play_sound(SE_ITEM_THROWN, -1);
            break;
        default:
            play_sound(SE_ITEM_THROWN, -1);
            break;
        }

        if (gWorld->usedItem->forBoth != 0)
        {
            BRO_PLAY(self, ITEM_THROW_UP, SPRITE_LUIGI_ITEM);
            target = (self == mario) ? luigi : mario;
            BRO_ANSWER(target, ITEM_OPEN_MOUTH, SPRITE_LUIGI_ITEM);
        }
        else if (self == target)
        {
            BRO_PLAY(self, ITEM_THROW_UP, SPRITE_LUIGI_ITEM);
        }
        else
        {
            BRO_PLAY(self, ITEM_THROW_OVER, SPRITE_LUIGI_ITEM);
            BRO_ANSWER(target, ITEM_OPEN_MOUTH, SPRITE_LUIGI_ITEM);
        }

        mode = &self->mode;
        if (MODE_IS_ACTIVE(*mode))
        {
            START_PATH(self, 8);
        }

        self->state = item_throw_food_fly;
    }
}

void item_throw_food_fly(struct Actor *self)
{
    struct Actor *food;
    struct Actor *eater;
    s32 order;

    path_advance_flagged(self);
    if (self->flags.arrived)
    {
        order = 0;
        for (food = self->child; food != NULL; food = food->child)
        {
            eater = food->target;
            FOOD_FLY_ON(self, food, eater);
            food->motionStart = MATH_ROUTINE(s32 (*)(s32, s32, s32), iwram_div)(
                food->motionStart << 14, PATH_END - order++ * food->motionStart * 18, 1);
            food->state = item_food_arrive;
        }

        self->state = NULL;
    }
}

void item_food_arrive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

    path_step(self);
    if (self->flags.arrived)
    {
        switch (gWorld->usedItem->icon)
        {
        case 13:
        case 14:
            play_sound(SE_ITEM_CAUGHT, -1);
            break;
        default:
            play_sound(SE_ITEM_CAUGHT, -1);
            break;
        }

        sprite_hide(self->sprite);
        BRO_ANSWER(target, ITEM_CHEW, SPRITE_LUIGI_ITEM);
        self->state = item_take_effect;
    }
}

/* The target has eaten: heals it, or whatever else the item does. */
void item_take_effect(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct Actor *user;
    s32 points;

    if (target->sprite->flags.animDone)
    {
        user = &self->part->body;
        HERO_PLAY_LOOP(user, REST_ACTION, OWN_SPRITE);

        if ((target->part->status & STATUS_NO_TURN) == 0)
        {
            switch (gWorld->usedItem->kind)
            {
            case ITEM_KIND_HEAL_HP:
            case ITEM_KIND_HEAL_BP:
            case ITEM_KIND_HEAL_HP_BP:
                BRO_SAY_THANKS(target);
                BRO_PLAY(target, ITEM_FEEL_BETTER, SPRITE_LUIGI_ITEM);
                break;

            case ITEM_KIND_CURE:
                BRO_SAY_THANKS(target);
                break;

            case ITEM_KIND_BATTLE_POW:
            case ITEM_KIND_BATTLE_DEF:
                play_sound(SE_FIRE_BALL, -1);
                BRO_PLAY(target, ITEM_FEEL_STRONG, SPRITE_LUIGI_ITEM);
                break;

            default:
                break;
            }
        }

        ITEM_SPAWN_EFFECT(gItemEffects[gWorld->lastPick[LIST_ITEMS][~gWorld->active->id]], target);

        switch (gWorld->usedItem->kind)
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
            ITEM_SPAWN_EFFECT(EFFECT_PEPPER, target);
            status_change_pow(target->part, gWorld->usedItem->amount + FIXED(1), 200);
            status_try_heavy(target->part, 200);
            break;

        case ITEM_KIND_BATTLE_DEF:
            ITEM_SPAWN_EFFECT(EFFECT_PEPPER, target);
            status_change_def(target->part, gWorld->usedItem->amount + FIXED(1), 200);
            status_try_light(target->part, 200);
            break;

        default:
            actor_release(self);
            break;
        }

        self->state = item_end;
    }
}

/* ==========================================================================
 * Reviving a bro
 * ========================================================================== */

void revive_jump_to_bro(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    BRO_PLAY(self, KO_HURRY_OVER, SPRITE_LUIGI_KO);
    self->sprite->flags.mode = ANIM_HOLD_LAST;
    path_set_end(self, BRO_PLACE_X(target == mario), BRO_PLACE_Y(target == mario), 0, FIXED(1));
    path_set_jump(self, PIXELS(4), 40);
    play_sound(SE_BRO_JUMP, -1);

    self->state = revive_land;
}

void revive_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if (path_step(self) == 0)
    {
        BRO_PLAY(self, REVIVE_LAND, SPRITE_LUIGI_REVIVE);
        PUT_AT_ACTOR(self, target);
        self->timer = 24;
        play_sound(SE_TAKE_HOLD, -1);

        self->state = revive_show_mushroom;
    }
}

void revive_give_mushroom(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->child->sprite->flags.animDone)
    {
        play_sound(SE_ITEM_CAUGHT, -1);
        BRO_PLAY(self, REVIVE_GIVE, SPRITE_LUIGI_REVIVE);
        PLAY_SPRITE_ONCE(self->target, REVIVE_OPEN_MOUTH,
                         self == mario ? SPRITE_LUIGI_REVIVE : SPRITE_MARIO_REVIVE);
        PLAY_SPRITE(self->child, MUSHROOM_DROP, SPRITE_MUSHROOM);

        self->child->state = revive_mushroom_eaten;
        self->state = revive_jump_home;
    }
}

void revive_jump_home(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        BRO_PLAY(self, KO_JUMP_HOME, SPRITE_LUIGI_KO);
        self->posX = (self == mario) ? PIXELS(BRO_PLACE_X(false)) : PIXELS(BRO_PLACE_X(true));
        self->baseX = self->posX;
        self->posY = (self == mario) ? PIXELS(BRO_PLACE_Y(false)) : PIXELS(BRO_PLACE_Y(true));
        self->baseY = self->posY;
        path_set_end(self, BRO_PLACE_X(self == mario), BRO_PLACE_Y(self == mario), 0, FIXED(1));
        path_set_jump(self, PIXELS(4), 40);

        self->state = revive_jump_home_wait;
    }
}

void revive_mushroom_eaten(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if (self->sprite->flags.animDone)
    {
        ITEM_SPAWN_EFFECT(gItemEffects[gWorld->lastPick[LIST_ITEMS][~gWorld->active->id]], target);
        PLAY_SPRITE_ONCE(target, REVIVE_SWALLOW, target == mario ? SPRITE_MARIO_REVIVE : SPRITE_LUIGI_REVIVE);
        actor_release(self);
        target->timer = 24;

        target->state = revive_stand_up;
    }
}

/* The bro takes its slot in the battle again. */
void revive_stand_up(struct Actor *self)
{
    struct Actor *mario;
    struct ActorPart *part;
    s32 hadTurn;
    s32 homeX;
    s32 homeY;
    s32 homeZ;

    mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->timer > 0)
    {
        self->timer--;
        return;
    }

    part = self->part;

    if (gWorld->usedItem->amount == ITEM_AMOUNT_FULL)
    {
        part->hp = points_restored(part->hp, part->maxHp, gWorld->usedItem->amount);
        part->bp = points_restored(part->bp, part->maxBp, gWorld->usedItem->amount);
    }
    else
    {
        part->hp = points_restored(part->hp, part->maxHp, gWorld->usedItem->amount);
    }

    /* place_part_in_slot resets these */
    hadTurn = part->attackFlags.hadTurn;
    homeX = part->homeX;
    homeY = part->homeY;
    homeZ = part->homeZ;
    place_part_in_slot(part->slot, part->id, BASE_PX(self), 0, 1);

    part->homeX = homeX;
    part->homeY = homeY;
    part->homeZ = homeZ;
    part->attackFlags.hadTurn = hadTurn;

    gWorld->ko.state = KO_NONE;
    play_sound(SE_BRO_JUMP, -1);
    PLAY_SPRITE_ONCE(self, HERO_JUMP, OWN_SPRITE);
    path_set_end(self, BRO_PLACE_X(self == mario), BRO_PLACE_Y(self == mario), 0, FIXED(1));
    path_set_jump(self, PIXELS(3), 32);

    self->state = revive_bro_jump;
}

/* ==========================================================================
 * Drinks
 * ========================================================================== */

void item_pour_drink(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *food;
    struct Actor *tail;
    s32 served;

    if (self->sprite->flags.animDone)
    {
        ITEM_SERVE(self, target, mario, luigi, 0);

        tail = self->child;
        while (tail->child != NULL)
            tail = tail->child;

        if (self == target)
        {
            BRO_PLAY(self, ITEM_POUR_UP, SPRITE_LUIGI_ITEM);
            PLAY(tail, DRINK_POUR);
            HERO_START_PATH(self, 24);
        }
        else
        {
            BRO_PLAY(self, ITEM_POUR_OVER, SPRITE_LUIGI_ITEM);
            BRO_ANSWER(target, ITEM_OPEN_MOUTH, SPRITE_LUIGI_ITEM);
            PLAY(tail, DRINK_POUR_OVER);
            HERO_START_PATH(self, 8);
        }

        self->state = item_throw_drink;
    }
}

void item_throw_drink(struct Actor *self)
{
    struct Actor *food;

    path_advance_flagged(self);
    if (self->flags.arrived)
    {
        struct Actor *last = self->child;

        while (last->child != NULL)
            last = last->child;

        actor_release(last);
        play_sound(SE_TAKE_HOLD, -1);

        for (food = self->child; food != NULL; food = food->child)
        {
            struct Actor *eater = food->target;

            HERO_PLAY_ONCE(food, ITEM_PICTURE_DROP_RISES, gWorld->usedItem->icon + SPRITE_ITEM);
            FOOD_FLY_ON(self, food, eater);
            food->state = item_drink_arrive;
        }

        self->state = NULL;
    }
}

void item_drink_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(self);
    if (arc_top_reached(self) && ACTOR_ACTIVE(self))
    {
        PLAY_ONCE(self, ITEM_PICTURE_DROP_FALLS);
    }

    if (self->flags.arrived)
    {
        struct Actor *dataBody;

        play_sound(SE_ITEM_CAUGHT, -1);
        sprite_hide(self->sprite);
        dataBody = &self->part->body;
        HERO_PLAY_LOOP(dataBody, REST_ACTION, OWN_SPRITE);
        BRO_ANSWER(target, ITEM_CHEW, SPRITE_LUIGI_ITEM);

        self->state = item_take_effect;
    }
}

void item_open_drink(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *marker;

    BRO_PLAY(self, ITEM_HOLD_OUT_DRINK, SPRITE_LUIGI_ITEM);
    marker = actor_spawn_child(self, 0, NULL);
    PLAY_SPRITE(marker, DRINK_DRIP, SPRITE_DRINK);
    marker->showFlags.shadow = 1;

    self->state = item_pour_drink;
}

/* ==========================================================================
 * Short steps of the revival
 * ========================================================================== */

void revive_bro_jump(struct Actor *self)
{
    path_step(self);
    if (self->baseZ >= self->posZ)
    {
        PLAY_SPRITE_ONCE(self, HERO_FALL, OWN_SPRITE);
        self->state = revive_bro_land;
    }
}

void revive_jump_home_wait(struct Actor *self)
{
    if (path_step(self) == 0)
    {
        PLAY_SPRITE(self, REST_ACTION, OWN_SPRITE);
        self->state = NULL;
    }
}

void revive_show_mushroom(struct Actor *self)
{
    if (self->timer > 0)
    {
        self->timer--;
    }
    else
    {
        actor_spawn_child(self, SPRITE_MUSHROOM, NULL);
        self->child->drawDepth = self->drawDepth - 1;
        PLAY(self->child, MUSHROOM_SHOW);
        self->state = revive_give_mushroom;
    }
}

void item_end(struct Actor *self)
{
    struct Actor *target = self->target;

    if (target->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(target, REST_ACTION, OWN_SPRITE);
        actor_release(self);
    }
}

void revive_bro_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (path_step(self) == 0)
    {
        PLAY_SPRITE_LOOP(self, HERO_STAND, self == mario ? SPRITE_MARIO_WIN : SPRITE_LUIGI_WIN);
        self->timer = 60;
        self->state = revive_cheer;
    }
}

void revive_cheer(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->timer > 0)
    {
        self->timer--;
    }
    else
    {
        PLAY_SPRITE(mario, KO_TIP_CAP, SPRITE_MARIO_KO);
        PLAY_SPRITE(luigi, KO_TIP_CAP, SPRITE_LUIGI_KO);
        self->sprite->flags.mode = ANIM_HOLD_LAST;
        self->state = revive_cheer_mario;
    }
}

void revive_cheer_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->sprite->flags.animDone)
    {
        play_sound(SE_MARIO_HERE, -1);
        PLAY_SPRITE_ONCE(mario, KO_WINK, SPRITE_MARIO_KO);
        self->state = revive_cheer_luigi;
    }
}

void revive_cheer_luigi(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_LUIGI_REVIVED, -1);
    PLAY_SPRITE_ONCE(luigi, KO_WINK, SPRITE_LUIGI_KO);
    self->state = revive_cheer_end;
}

void revive_cheer_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->sprite->flags.animDone)
    {
        PLAY_SPRITE(mario, REST_ACTION, OWN_SPRITE);
        PLAY_SPRITE(luigi, REST_ACTION, OWN_SPRITE);
        self->state = NULL;
    }
}
