/* The use of an item in battle: drinks and food thrown to one bro or both, and the mushroom that revives a
 * bro. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/item_use.h"
#include "struct/party.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "menu/gear.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* From a picture of Mario to the same one of Luigi */
#define LUIGI_PICTURES (SPRITE_LUIGI_ITEM - SPRITE_MARIO_ITEM)

static void item_use_bros_go_home(Actor *self);
static void item_use_get_ready(Actor *self);
static void item_use_choose(Actor *self);
static void item_throw_food(Actor *self);
static void item_throw_food_fly(Actor *self);
static void item_food_arrive(Actor *self);
static void item_take_effect(Actor *self);
static void item_end(Actor *self);

static void revive_jump_to_bro(Actor *self);
static void revive_land(Actor *self);
static void revive_show_mushroom(Actor *self);
static void revive_give_mushroom(Actor *self);
static void revive_jump_home(Actor *self);
static void revive_jump_home_wait(Actor *self);

static void revive_mushroom_eaten(Actor *self);
static void revive_stand_up(Actor *self);
static void revive_bro_jump(Actor *self);
static void revive_bro_land(Actor *self);
static void revive_cheer(Actor *self);
static void revive_cheer_mario(Actor *self);
static void revive_cheer_luigi(Actor *self);
static void revive_cheer_end(Actor *self);

static void item_open_drink(Actor *self);
static void item_pour_drink(Actor *self);
static void item_throw_drink(Actor *self);
static void item_drink_arrive(Actor *self);

/* ==========================================================================
 * Items: the bros get ready and choose one
 * ========================================================================== */

u32 item_use_start(Actor *self)
{
    BroStats *stats = hero_stats(self);

    self->part->damageScale = stats->jumpScale;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    luigi->target = target;

    mario->target = target;
    mario->attack = luigi->attack = self->attack;
    target->savedState = NULL;
    luigi->savedState = NULL;
    mario->savedState = NULL;

    target->motionSpeed = Q8(1.0);
    luigi->motionSpeed = Q8(1.0);
    mario->motionSpeed = Q8(1.0);
    self->state = item_use_bros_go_home;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return 1;
}

static void item_use_bros_go_home(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->side == SIDE_HERO)
    {
        HERO_GO_HOME(mario, Q8(2.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }

    if (luigi->side == SIDE_HERO)
    {
        HERO_GO_HOME(luigi, Q8(2.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }

    self->savedState = item_use_get_ready;
}

static void item_use_get_ready(Actor *self)
{
    self->path_start(8);
    self->state = item_use_choose;
}

/* Once the bro is in place, it uses the chosen item: a revival, a drink, or food to throw. */
static void item_use_choose(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(self);

    if (self->arrived)
    {
        const ItemEntry *item = gWorld->usedItem;

        /* a revive item: this bro jumps to the fallen bro */
        if (item->kind == ITEM_KIND_REVIVE)
        {
            revive_jump_to_bro(self);
        }
        else if (item->icon == 2)
        {
            /* the drink (icon 2) is opened first */
            item_open_drink(self);
        }
        else
        {
            /* a hero holds the item out first */
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_HOLD_OUT, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }

            self->state = item_throw_food;
        }
    }
}

/* The bro who gets something opens his mouth */
static void item_open_mouth(Actor *target, Actor *mario)
{
    if ((target->part->status & STATUS_NO_TURN) == 0 && target->side == SIDE_HERO)
    {
        s32 picture = SPRITE_LUIGI_ITEM;

        if (target == mario)
            picture -= LUIGI_PICTURES;
        sprite_set_action(target, ITEM_OPEN_MOUTH, picture, 0);
        target->sprite->endMode = ANIM_HOLD_LAST;
    }
}

/* ==========================================================================
 * Food: thrown, caught and eaten
 * ========================================================================== */

/* One helping for the target, or two for both bros, the last one in the chain first */
static void item_throw_food(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    /* when the throwing picture is done, the helpings are made */
    if (self->sprite->animDone)
    {
        /* A helping for the target, and one for the other bro, too, if the item is for both. The one who is
         * served first comes last in the chain. */
        for (s32 served = 0; served < 2; served++)
        {
            Actor *food = actor_spawn_child(self, SPRITE_ITEM + gWorld->usedItem->icon, NULL);

            food->shadow = 1;
            food->pos.x += 0x1000;
            food->baseX = food->pos.x;
            food->baseY = food->pos.y;
            food->pos.z += 0x1000;
            food->baseZ = food->pos.z;

            /* an item for one bro gives one helping only */
            if (gWorld->usedItem->forBoth == 0)
                break;

            target = (target == mario) ? luigi : mario;
            self->target = target;
            if (target->side != SIDE_HERO)
                break;
        }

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

        /* an item for both: the bro throws it up, and the other bro opens its mouth */
        if (gWorld->usedItem->forBoth != 0)
        {
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_THROW_UP, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }

            target = (self == mario) ? luigi : mario;
            item_open_mouth(target, mario);
        }
        else if (self == target)
        {
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_THROW_UP, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }
        }
        else
        {
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_THROW_OVER, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }

            item_open_mouth(target, mario);
        }

        /* the bro's own path starts, then the food flies */
        target = self;
        target->path_start(8);
        self->state = item_throw_food_fly;
    }
}

/* The thrown food lands: each helping flies on to the bro who eats it, one after the other. */
static void item_throw_food_fly(Actor *self)
{
    path_advance_flagged(self);

    if (self->arrived)
    {
        s32 order = 0;

        /* every helping in the chain */
        for (Actor *food = self->child; food != NULL; food = food->child)
        {
            Actor *eater = food->target;

            /* Food in the air goes on to its eater (Actor.target). */
            if (self == eater)
            {
                if (IN_PLAY(food))
                {
                    path_set_end(food, self->aim_x() + 4, self->aim_y(), self->aim_z() - 8, -1);
                    food->jump_over(eater, 40);
                    path_set_jump_speed(food, Q8(4.5));
                }
            }
            else if (IN_PLAY(food))
            {
                path_set_end(food, eater->aim_x() + 4, eater->aim_y(), eater->aim_z() - 8, -1);
                food->jump_over(eater, 40);
                path_set_jump_speed(food, Q8(4.5));
            }

            /* the helpings have slightly different speeds, so they do not land together */
            food->motionStart = DIV(food->motionStart << 14, PATH_END - order++ * food->motionStart * 18);
            food->state = item_food_arrive;
        }

        self->state = NULL;
    }
}

/* A helping reaches its eater, which catches it and, if it is a hero that can act, starts to chew. */
static void item_food_arrive(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_step(self);

    if (self->arrived)
    {
        /* every item makes the same catch sound */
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

        /* the helping disappears into the eater */
        sprite_hide(self->sprite);

        /* a hero that can still act starts to chew */
        if ((target->part->status & STATUS_NO_TURN) == 0 && target->side == SIDE_HERO)
        {
            s32 picture = SPRITE_LUIGI_ITEM;

            if (target == mario)
                picture -= LUIGI_PICTURES;
            sprite_set_action(target, ITEM_CHEW, picture, 0);
            target->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = item_take_effect;
    }
}

/* The target has eaten: heals it, or whatever else the item does. */
static void item_take_effect(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    /* when the chewing is over, the item takes effect */
    if (target->sprite->animDone)
    {
        s32 points;
        Actor *user = &self->part->body;

        /* the bro that threw the item goes back to resting */
        HERO_PLAY(user, REST_ACTION, OWN_SPRITE, ANIM_LOOP);

        /* a target that can act thanks the bros and shows its picture */
        if ((target->part->status & STATUS_NO_TURN) == 0)
        {
            switch (gWorld->usedItem->kind)
            {
            /* a healing item: Mario or Luigi says thanks and feels better */
            case ITEM_KIND_HEAL_HP:
            case ITEM_KIND_HEAL_BP:
            case ITEM_KIND_HEAL_HP_BP:
                if (target->part->id == PART_ID_MARIO)
                    play_sound(SE_MARIO_THANKS, -1);

                if (target->part->id == PART_ID_LUIGI)
                {
                    play_sound(SE_LUIGI_THANKS, -1);
                }

                if (target->side == SIDE_HERO)
                {
                    s32 picture = SPRITE_LUIGI_ITEM;

                    if (target == mario)
                        picture -= LUIGI_PICTURES;
                    sprite_set_action(target, ITEM_FEEL_BETTER, picture, 0);
                    target->sprite->endMode = ANIM_HOLD_LAST;
                }

                break;

            case ITEM_KIND_CURE:
                if (target->part->id == PART_ID_MARIO)
                    play_sound(SE_MARIO_THANKS, -1);

                if (target->part->id == PART_ID_LUIGI)
                {
                    play_sound(SE_LUIGI_THANKS, -1);
                }

                break;

            /* a power or defense item: a sound, and a hero feels strong */
            case ITEM_KIND_BATTLE_POW:
            case ITEM_KIND_BATTLE_DEF:
                play_sound(SE_FIRE_BALL, -1);

                if (target->side == SIDE_HERO)
                {
                    s32 picture = SPRITE_LUIGI_ITEM;

                    if (target == mario)
                        picture -= LUIGI_PICTURES;
                    sprite_set_action(target, ITEM_FEEL_STRONG, picture, 0);
                    target->sprite->endMode = ANIM_HOLD_LAST;
                }

                break;

            default:
                break;
            }
        }

        /* the effect of the item appears on the target */
        effect_spawn_at(gItemEffects[gWorld->lastPick[LIST_ITEMS][~gWorld->active->id]],
                        target->pos.x / ONE_PIXEL, target->pos.y / ONE_PIXEL + 2,
                        target->pos.z / ONE_PIXEL - 2, target);

        switch (gWorld->usedItem->kind)
        {
        case ITEM_KIND_HEAL_HP:
            points = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->hp, target->baseX / ONE_PIXEL, target->baseY / ONE_PIXEL,
                             target->ofsZ, 1);
            target->part->hp = points;
            break;

        /* a cure ends all the bad statuses */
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
            heal_popup_spawn(points - target->part->bp, target->baseX / ONE_PIXEL, target->baseY / ONE_PIXEL,
                             target->ofsZ, 1);
            target->part->bp = points;
            break;

        /* hit points and bp both come back, each with its own number */
        case ITEM_KIND_HEAL_HP_BP:
            points = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->bp, target->baseX / ONE_PIXEL - 12,
                             target->baseY / ONE_PIXEL - 4, target->ofsZ, 1);
            target->part->bp = points;

            points = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->hp, target->baseX / ONE_PIXEL + 12,
                             target->baseY / ONE_PIXEL + 4, target->ofsZ, 1);
            target->part->hp = points;
            break;

        /* a pepper cloud shows, and the target's power goes up */
        case ITEM_KIND_BATTLE_POW:
            effect_spawn_at(EFFECT_PEPPER, target->pos.x / ONE_PIXEL, target->pos.y / ONE_PIXEL + 2,
                            target->pos.z / ONE_PIXEL - 2, target);
            status_change_pow(target->part, gWorld->usedItem->amount + Q8(1.0), 200);
            status_try_heavy(target->part, 200);
            break;

        case ITEM_KIND_BATTLE_DEF:
            effect_spawn_at(EFFECT_PEPPER, target->pos.x / ONE_PIXEL, target->pos.y / ONE_PIXEL + 2,
                            target->pos.z / ONE_PIXEL - 2, target);
            status_change_def(target->part, gWorld->usedItem->amount + Q8(1.0), 200);
            status_try_light(target->part, 200);
            break;

        default:
            actor_release(self);
            break;
        }

        self->state = item_end;
    }
}

static void item_end(Actor *self)
{
    Actor *target = self->target;

    if (target->sprite->animDone)
    {
        HERO_PLAY(target, REST_ACTION, OWN_SPRITE, ANIM_LOOP);
        actor_release(self);
    }
}

/* ==========================================================================
 * Reviving a fallen bro: the mushroom and the jump back
 * ========================================================================== */

static void revive_jump_to_bro(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    if (self->side == SIDE_HERO)
    {
        sprite_set_action(self, KO_HURRY_OVER, self == mario ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->sprite->endMode = ANIM_HOLD_LAST;
    path_set_end(self, target == mario ? 54 : 40, target == mario ? 92 : 124, 0, Q8(1.0));
    path_set_jump(self, 4 * ONE_PIXEL, 40);
    play_sound(SE_BRO_JUMP, -1);
    self->state = revive_land;
}

static void revive_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (path_step(self) == 0)
    {
        if (self->side == SIDE_HERO)
        {
            sprite_set_action(self, REVIVE_LAND, self == mario ? SPRITE_MARIO_REVIVE : SPRITE_LUIGI_REVIVE,
                              0);
            self->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->pos.x = target->pos.x;
        self->pos.y = target->pos.y;
        self->pos.z = target->pos.z;
        self->timer = 24;
        play_sound(SE_TAKE_HOLD, -1);
        self->state = revive_show_mushroom;
    }
}

static void revive_show_mushroom(Actor *self)
{
    if (self->timer > 0)
    {
        self->timer--;
    }
    else
    {
        actor_spawn_child(self, SPRITE_MUSHROOM, NULL);
        self->child->drawDepth = self->drawDepth - 1;
        sprite_set_action(self->child, MUSHROOM_SHOW, SAME_SPRITE, 0);
        self->state = revive_give_mushroom;
    }
}

static void revive_give_mushroom(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->child->sprite->animDone)
    {
        play_sound(SE_ITEM_CAUGHT, -1);

        if (self->side == SIDE_HERO)
        {
            s32 picture = SPRITE_LUIGI_REVIVE;

            if (self == mario)
                picture -= LUIGI_PICTURES;
            sprite_set_action(self, REVIVE_GIVE, picture, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
        }

        sprite_set_action(self->target, REVIVE_OPEN_MOUTH,
                          self == mario ? SPRITE_LUIGI_REVIVE : SPRITE_MARIO_REVIVE, 0);
        self->target->sprite->endMode = ANIM_HOLD_LAST;
        sprite_set_action(self->child, MUSHROOM_DROP, SPRITE_MUSHROOM, 0);
        self->child->state = revive_mushroom_eaten;
        self->state = revive_jump_home;
    }
}

/* The revived bro jumps back to its place in the battle. */
static void revive_jump_home(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        /* a hero shows the jump-home picture */
        if (self->side == SIDE_HERO)
        {
            s32 picture = SPRITE_LUIGI_KO;

            if (self == mario)
                picture -= LUIGI_PICTURES;
            sprite_set_action(self, KO_JUMP_HOME, picture, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
        }

        /* the bro is put at one spot, and the jump goes to the other spot */
        self->pos.x = (self == mario) ? 40 * ONE_PIXEL : 54 * ONE_PIXEL;
        self->baseX = self->pos.x;
        self->pos.y = (self == mario) ? 124 * ONE_PIXEL : 92 * ONE_PIXEL;
        self->baseY = self->pos.y;
        path_set_end(self, self == mario ? 54 : 40, self == mario ? 92 : 124, 0, Q8(1.0));
        path_set_jump(self, 4 * ONE_PIXEL, 40);
        self->state = revive_jump_home_wait;
    }
}

static void revive_jump_home_wait(Actor *self)
{
    if (path_step(self) == 0)
    {
        sprite_set_action(self, REST_ACTION, OWN_SPRITE, 0);
        self->state = NULL;
    }
}

static void revive_mushroom_eaten(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    if (self->sprite->animDone)
    {
        effect_spawn_at(gItemEffects[gWorld->lastPick[LIST_ITEMS][~gWorld->active->id]],
                        target->pos.x / ONE_PIXEL, target->pos.y / ONE_PIXEL + 2,
                        target->pos.z / ONE_PIXEL - 2, target);

        sprite_set_action(target, REVIVE_SWALLOW, target == mario ? SPRITE_MARIO_REVIVE : SPRITE_LUIGI_REVIVE,
                          0);
        target->sprite->endMode = ANIM_HOLD_LAST;

        actor_release(self);
        target->timer = 24;
        target->state = revive_stand_up;
    }
}

/* ==========================================================================
 * Reviving: the bro stands up and the bros cheer
 * ========================================================================== */

/* The bro takes its slot in the battle again. */
static void revive_stand_up(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->timer > 0)
    {
        self->timer--;
        return;
    }

    ActorPart *part = self->part;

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
    s32 hadTurn = part->hadTurn;
    s32 homeX = part->homeX;
    s32 homeY = part->homeY;
    s32 homeZ = part->homeZ;

    place_part_in_slot(part->slot, part->id, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                       self->baseZ / ONE_PIXEL, 0, 1);
    part->homeX = homeX;
    part->homeY = homeY;
    part->homeZ = homeZ;
    part->hadTurn = hadTurn;

    gWorld->koState = KO_NONE;
    play_sound(SE_BRO_JUMP, -1);
    sprite_set_action(self, HERO_JUMP, OWN_SPRITE, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    path_set_end(self, self == mario ? 54 : 40, self == mario ? 92 : 124, 0, Q8(1.0));
    path_set_jump(self, 3 * ONE_PIXEL, 32);
    self->state = revive_bro_jump;
}

static void revive_bro_jump(Actor *self)
{
    path_step(self);

    if (self->baseZ >= self->pos.z)
    {
        sprite_set_action(self, HERO_FALL, OWN_SPRITE, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
        self->state = revive_bro_land;
    }
}

static void revive_bro_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (path_step(self) == 0)
    {
        sprite_set_action(self, HERO_STAND, self == mario ? SPRITE_MARIO_WIN : SPRITE_LUIGI_WIN, 0);
        self->sprite->endMode = ANIM_LOOP;
        self->timer = 60;
        self->state = revive_cheer;
    }
}

static void revive_cheer(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->timer > 0)
    {
        self->timer--;
    }
    else
    {
        sprite_set_action(mario, KO_TIP_CAP, SPRITE_MARIO_KO, 0);
        sprite_set_action(luigi, KO_TIP_CAP, SPRITE_LUIGI_KO, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
        self->state = revive_cheer_mario;
    }
}

static void revive_cheer_mario(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->sprite->animDone)
    {
        play_sound(SE_MARIO_HERE, -1);
        sprite_set_action(mario, KO_WINK, SPRITE_MARIO_KO, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
        self->state = revive_cheer_luigi;
    }
}

static void revive_cheer_luigi(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_LUIGI_REVIVED, -1);
    sprite_set_action(luigi, KO_WINK, SPRITE_LUIGI_KO, 0);
    luigi->sprite->endMode = ANIM_HOLD_LAST;
    self->state = revive_cheer_end;
}

static void revive_cheer_end(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->sprite->animDone)
    {
        sprite_set_action(mario, REST_ACTION, OWN_SPRITE, 0);
        sprite_set_action(luigi, REST_ACTION, OWN_SPRITE, 0);
        self->state = NULL;
    }
}

/* ==========================================================================
 * Drinks: poured, thrown and caught
 * ========================================================================== */

static void item_open_drink(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->side == SIDE_HERO)
    {
        s32 picture = SPRITE_LUIGI_ITEM;

        if (self == mario)
            picture -= LUIGI_PICTURES;
        sprite_set_action(self, ITEM_HOLD_OUT_DRINK, picture, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
    }

    Actor *marker = actor_spawn_child(self, 0, NULL);
    sprite_set_action(marker, DRINK_DRIP, SPRITE_DRINK, 0);
    marker->shadow = 1;
    self->state = item_pour_drink;
}

/* The bro pours a drink for itself or over to the other bro, and the drink flies from its hand. */
static void item_pour_drink(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (self->sprite->animDone)
    {
        /* A helping for the target, and one for the other bro, too, if the item is for both. The one who is
         * served first comes last in the chain. */
        for (s32 served = 0; served < 2; served++)
        {
            Actor *food = actor_spawn_child(self, 0, NULL);

            food->shadow = 1;
            food->pos.x += 0x1000;
            food->baseX = food->pos.x;
            food->baseY = food->pos.y;
            food->pos.z += 0x1000;
            food->baseZ = food->pos.z;

            if (gWorld->usedItem->forBoth == 0)
                break;

            target = (target == mario) ? luigi : mario;
            self->target = target;
            if (target->side != SIDE_HERO)
                break;
        }

        /* the last cup in the chain gets the pouring picture */
        Actor *tail = self->child;
        while (tail->child != NULL)
            tail = tail->child;

        /* pouring into its own cup: the bro lifts it up */
        if (self == target)
        {
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_POUR_UP, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }

            sprite_set_action(tail, DRINK_POUR, SAME_SPRITE, 0);
            self->path_start(24);
        }
        else
        {
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_POUR_OVER, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }

            /* the other bro opens its mouth, and the drink is poured over to it */
            item_open_mouth(target, mario);
            sprite_set_action(tail, DRINK_POUR_OVER, SAME_SPRITE, 0);
            self->path_start(8);
        }

        self->state = item_throw_drink;
    }
}

/* The drink flies on: the last cup is removed, and each cup goes on to the bro that drinks from it. */
static void item_throw_drink(Actor *self)
{
    path_advance_flagged(self);

    if (self->arrived)
    {
        /* the last cup in the chain is removed */
        Actor *last = self->child;

        while (last->child != NULL)
            last = last->child;
        actor_release(last);
        play_sound(SE_TAKE_HOLD, -1);

        /* each cup in the chain flies on to its drinker */
        for (Actor *food = self->child; food != NULL; food = food->child)
        {
            Actor *eater = food->target;

            HERO_PLAY(food, ITEM_PICTURE_DROP_RISES, gWorld->usedItem->icon + SPRITE_ITEM, ANIM_HOLD_LAST);

            /* Food in the air goes on to its eater (Actor.target). */
            if (self == eater)
            {
                if (IN_PLAY(food))
                {
                    path_set_end(food, self->aim_x() + 4, self->aim_y(), self->aim_z() - 8, -1);
                    food->jump_over(eater, 40);
                    path_set_jump_speed(food, Q8(4.5));
                }
            }
            else if (IN_PLAY(food))
            {
                path_set_end(food, eater->aim_x() + 4, eater->aim_y(), eater->aim_z() - 8, -1);
                food->jump_over(eater, 40);
                path_set_jump_speed(food, Q8(4.5));
            }

            food->state = item_drink_arrive;
        }

        self->state = NULL;
    }
}

/* A cup of the drink reaches its drinker: the drink is caught, and a hero that can act shows its picture. */
static void item_drink_arrive(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_step(self);

    /* at the top of the jump the cup starts to fall */
    if (self->step_reached_at(parabola_top(self->dhStep, self->ground)) && IN_PLAY(self))
    {
        sprite_set_action(self, ITEM_PICTURE_DROP_FALLS, SAME_SPRITE, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
    }

    /* the cup is caught and hidden; the bro who poured goes back to resting */
    if (self->arrived)
    {
        play_sound(SE_ITEM_CAUGHT, -1);
        sprite_hide(self->sprite);
        Actor *dataBody = &self->part->body;
        HERO_PLAY(dataBody, REST_ACTION, OWN_SPRITE, ANIM_LOOP);

        if ((target->part->status & STATUS_NO_TURN) == 0 && target->side == SIDE_HERO)
        {
            s32 picture = SPRITE_LUIGI_ITEM;

            if (target == mario)
                picture -= LUIGI_PICTURES;
            sprite_set_action(target, ITEM_CHEW, picture, 0);
            target->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = item_take_effect;
    }
}
